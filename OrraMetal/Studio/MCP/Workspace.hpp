#pragma once

#include "Json.hpp"
#include "Skills.hpp"
#include "Wire.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <errno.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <libproc.h>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <poll.h>
#include <random>
#include <set>
#include <signal.h>
#include <spawn.h>
#include <sstream>
#include <string.h>
#include <string>
#include <string_view>
#include <sys/event.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <tuple>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Engine/Graph/GraphAuthoringService.hpp"

extern char** environ;

namespace orra::mcp {

// ============================================================================
// String & Time Utilities
// ============================================================================
inline std::string toLower( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() );
	for ( unsigned char c : sv ) out.push_back( static_cast<char>( std::tolower( c ) ) );
	return out;
}

inline std::string trim( std::string_view sv ) {
	size_t s = 0;
	while ( s < sv.size() && std::isspace( static_cast<unsigned char>( sv[s] ) ) ) ++s;
	size_t e = sv.size();
	while ( e > s && std::isspace( static_cast<unsigned char>( sv[e - 1] ) ) ) --e;
	return std::string( sv.substr( s, e - s ) );
}

inline std::vector<std::string> splitChar( std::string_view sv, char delim, bool omitEmpty = true ) {
	std::vector<std::string> out;
	size_t pos = 0;
	while ( pos <= sv.size() ) {
		size_t next = sv.find( delim, pos );
		std::string_view part = ( next == std::string_view::npos ) ? sv.substr( pos ) : sv.substr( pos, next - pos );
		if ( !omitEmpty || !part.empty() ) out.emplace_back( part );
		if ( next == std::string_view::npos ) break;
		pos = next + 1;
	}
	return out;
}

inline bool startsWith( std::string_view s, std::string_view prefix ) noexcept {
	return s.size() >= prefix.size() && s.substr( 0, prefix.size() ) == prefix;
}

inline bool endsWith( std::string_view s, std::string_view suffix ) noexcept {
	return s.size() >= suffix.size() && s.substr( s.size() - suffix.size() ) == suffix;
}

inline double unixSecondsNow() noexcept {
	return std::chrono::duration<double>( std::chrono::system_clock::now().time_since_epoch() ).count();
}

inline std::string iso8601Utc( double epochSeconds ) {
	std::time_t tt = static_cast<std::time_t>( epochSeconds );
	std::tm gmt{};
	gmtime_r( &tt, &gmt );
	char buf[32];
	std::strftime( buf, sizeof( buf ), "%Y-%m-%dT%H:%M:%SZ", &gmt );
	return std::string( buf );
}

inline std::optional<std::string> readTextFile( const std::string& path ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) return std::nullopt;
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

inline std::optional<std::vector<uint8_t>> readBinaryFile( const std::string& path ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) return std::nullopt;
	ifs.seekg( 0, std::ios::end );
	std::streamoff sz = ifs.tellg();
	if ( sz < 0 ) return std::nullopt;
	ifs.seekg( 0, std::ios::beg );
	std::vector<uint8_t> out( static_cast<size_t>( sz ) );
	if ( sz > 0 && !ifs.read( reinterpret_cast<char*>( out.data() ), sz ) ) return std::nullopt;
	return out;
}

inline bool writeFileAtomic( const std::string& path, std::string_view content ) {
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path target( path );
	fs::create_directories( target.parent_path(), ec );
	std::string tmp = path + ".tmp." + std::to_string( getpid() ) + "." +
					  std::to_string( std::chrono::steady_clock::now().time_since_epoch().count() );
	{
		std::ofstream ofs( tmp, std::ios::binary | std::ios::trunc );
		if ( !ofs ) return false;
		ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
		if ( !ofs.good() ) {
			fs::remove( tmp, ec );
			return false;
		}
	}
	if ( ::rename( tmp.c_str(), path.c_str() ) != 0 ) {
		fs::remove( tmp, ec );
		return false;
	}
	return true;
}

inline std::optional<double> fileMtimeSeconds( const std::string& path ) {
	struct stat st{};
	if ( ::stat( path.c_str(), &st ) != 0 ) return std::nullopt;
	return static_cast<double>( st.st_mtimespec.tv_sec ) + static_cast<double>( st.st_mtimespec.tv_nsec ) * 1e-9;
}

inline std::optional<int64_t> fileSizeBytes( const std::string& path ) {
	struct stat st{};
	if ( ::stat( path.c_str(), &st ) != 0 ) return std::nullopt;
	return static_cast<int64_t>( st.st_size );
}

inline bool writeAllFd( int fd, const char* data, size_t len ) noexcept {
	size_t sent = 0;
	while ( sent < len ) {
		ssize_t wrote = ::write( fd, data + sent, len - sent );
		if ( wrote > 0 ) {
			sent += static_cast<size_t>( wrote );
		} else if ( errno != EINTR ) {
			return false;
		}
	}
	return true;
}

inline std::string shellQuote( std::string_view text ) {
	std::string out;
	out.reserve( text.size() + 2 );
	out.push_back( '\'' );
	for ( char c : text ) {
		if ( c == '\'' ) out.append( "'\\''" );
		else out.push_back( c );
	}
	out.push_back( '\'' );
	return out;
}

// ============================================================================
// Blocking POSIX Line Reader
// ============================================================================
class LineReader {
	int fd_ = -1;
	std::string buffer_;
	size_t scanned_ = 0;

public:
	explicit LineReader( int fd ) : fd_( fd ) {}

	std::optional<std::string> next() {
		char chunk[65536];
		while ( true ) {
			size_t nl = buffer_.find( '\n', scanned_ );
			if ( nl != std::string::npos ) {
				std::string line = buffer_.substr( 0, nl );
				buffer_.erase( 0, nl + 1 );
				scanned_ = 0;
				return line;
			}
			scanned_ = buffer_.size();
			ssize_t got = ::read( fd_, chunk, sizeof( chunk ) );
			if ( got > 0 ) {
				buffer_.append( chunk, static_cast<size_t>( got ) );
			} else if ( got == 0 || errno != EINTR ) {
				return std::nullopt;
			}
		}
	}
};

// ============================================================================
// Subprocess Runner (POSIX spawn, safe under multi-threaded MCP server)
// ============================================================================
struct Shell {
	struct Result {
		int status = 127;
		std::string output;
		std::string stderrOutput;
		[[nodiscard]] bool succeeded() const noexcept { return status == 0; }
	};

	static std::map<std::string, std::string> currentEnvironment() {
		std::map<std::string, std::string> out;
		if ( !environ ) return out;
		for ( char** p = environ; *p != nullptr; ++p ) {
			std::string_view entry( *p );
			size_t eq = entry.find( '=' );
			if ( eq != std::string_view::npos ) {
				out[std::string( entry.substr( 0, eq ) )] = std::string( entry.substr( eq + 1 ) );
			}
		}
		return out;
	}

	static Result run(
		const std::string& executable,
		const std::vector<std::string>& args,
		const std::string& directory = "",
		const std::optional<std::map<std::string, std::string>>& env = std::nullopt,
		double timeoutSeconds = 0.0,
		const std::optional<std::string>& stdinData = std::nullopt,
		bool mergeStderr = true ) {
		int outPipe[2] = { -1, -1 };
		int errPipe[2] = { -1, -1 };
		int inPipe[2] = { -1, -1 };
		if ( ::pipe( outPipe ) != 0 ) return Result{ 127, "pipe failed", "" };
		::fcntl( outPipe[0], F_SETFD, FD_CLOEXEC );
		::fcntl( outPipe[1], F_SETFD, FD_CLOEXEC );
		if ( !mergeStderr ) {
			if ( ::pipe( errPipe ) != 0 ) {
				::close( outPipe[0] ); ::close( outPipe[1] );
				return Result{ 127, "pipe failed", "" };
			}
			::fcntl( errPipe[0], F_SETFD, FD_CLOEXEC );
			::fcntl( errPipe[1], F_SETFD, FD_CLOEXEC );
		}
		if ( stdinData.has_value() ) {
			if ( ::pipe( inPipe ) != 0 ) {
				::close( outPipe[0] ); ::close( outPipe[1] );
				if ( !mergeStderr ) { ::close( errPipe[0] ); ::close( errPipe[1] ); }
				return Result{ 127, "pipe failed", "" };
			}
			::fcntl( inPipe[0], F_SETFD, FD_CLOEXEC );
			::fcntl( inPipe[1], F_SETFD, FD_CLOEXEC );
		}

		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init( &actions );
		if ( !directory.empty() ) {
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 260000
			posix_spawn_file_actions_addchdir( &actions, directory.c_str() );
#else
			posix_spawn_file_actions_addchdir_np( &actions, directory.c_str() );
#endif
		}
		if ( stdinData.has_value() ) {
			posix_spawn_file_actions_adddup2( &actions, inPipe[0], 0 );
		} else {
			posix_spawn_file_actions_addopen( &actions, 0, "/dev/null", O_RDONLY, 0 );
		}
		posix_spawn_file_actions_adddup2( &actions, outPipe[1], 1 );
		if ( mergeStderr ) {
			posix_spawn_file_actions_adddup2( &actions, outPipe[1], 2 );
		} else {
			posix_spawn_file_actions_adddup2( &actions, errPipe[1], 2 );
		}

		posix_spawnattr_t attr;
		posix_spawnattr_init( &attr );
		posix_spawnattr_setflags( &attr, static_cast<short>( POSIX_SPAWN_CLOEXEC_DEFAULT ) );

		std::vector<std::string> argvStorage;
		argvStorage.reserve( args.size() + 1 );
		argvStorage.push_back( executable );
		for ( const auto& a : args ) argvStorage.push_back( a );
		std::vector<char*> argv;
		argv.reserve( argvStorage.size() + 1 );
		for ( auto& s : argvStorage ) argv.push_back( s.data() );
		argv.push_back( nullptr );

		std::vector<std::string> envStorage;
		std::vector<char*> envp;
		char** envPtr = environ;
		if ( env.has_value() ) {
			envStorage.reserve( env->size() );
			for ( const auto& [k, v] : *env ) {
				if ( k == "ORRA_JOB_FD" ) continue;
				envStorage.push_back( k + "=" + v );
			}
			envp.reserve( envStorage.size() + 1 );
			for ( auto& s : envStorage ) envp.push_back( s.data() );
			envp.push_back( nullptr );
			envPtr = envp.data();
		} else if ( environ ) {
			// POSIX_SPAWN_CLOEXEC_DEFAULT closes non-stdio FDs, so never leak a stale ORRA_JOB_FD to children.
			for ( char** p = environ; *p != nullptr; ++p ) {
				if ( std::strncmp( *p, "ORRA_JOB_FD=", 12 ) == 0 ) continue;
				envp.push_back( *p );
			}
			envp.push_back( nullptr );
			envPtr = envp.data();
		}

		pid_t pid = 0;
		int rc = ::posix_spawn( &pid, executable.c_str(), &actions, &attr, argv.data(), envPtr );
		posix_spawn_file_actions_destroy( &actions );
		posix_spawnattr_destroy( &attr );
		::close( outPipe[1] );
		if ( !mergeStderr ) ::close( errPipe[1] );
		if ( stdinData.has_value() ) ::close( inPipe[0] );

		if ( rc != 0 ) {
			::close( outPipe[0] );
			if ( !mergeStderr ) ::close( errPipe[0] );
			if ( stdinData.has_value() ) ::close( inPipe[1] );
			return Result{ 127, std::string( "could not start " ) + executable + ": " + std::strerror( rc ), "" };
		}

		std::thread feeder;
		if ( stdinData.has_value() ) {
			int wfd = inPipe[1];
			std::string payload = *stdinData;
			feeder = std::thread( [wfd, payload = std::move( payload )]() {
				(void)writeAllFd( wfd, payload.data(), payload.size() );
				::close( wfd );
			} );
		}

		std::atomic<bool> done{ false };
		std::thread killer;
		if ( timeoutSeconds > 0.0 ) {
			killer = std::thread( [pid, timeoutSeconds, &done]() {
				auto deadline = std::chrono::steady_clock::now() +
								std::chrono::milliseconds( static_cast<int64_t>( timeoutSeconds * 1000.0 ) );
				while ( !done.load( std::memory_order_acquire ) && std::chrono::steady_clock::now() < deadline ) {
					std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
				}
				if ( !done.load( std::memory_order_acquire ) ) {
					::kill( pid, SIGTERM );
					std::this_thread::sleep_for( std::chrono::milliseconds( 500 ) );
					if ( !done.load( std::memory_order_acquire ) ) ::kill( pid, SIGKILL );
				}
			} );
		}

		std::string errOut;
		std::thread errReader;
		if ( !mergeStderr ) {
			int efd = errPipe[0];
			errReader = std::thread( [efd, &errOut]() {
				char buf[16384];
				while ( true ) {
					ssize_t n = ::read( efd, buf, sizeof( buf ) );
					if ( n > 0 ) errOut.append( buf, static_cast<size_t>( n ) );
					else if ( n == 0 || errno != EINTR ) break;
				}
				::close( efd );
			} );
		}

		std::string stdOut;
		char buf[16384];
		while ( true ) {
			ssize_t n = ::read( outPipe[0], buf, sizeof( buf ) );
			if ( n > 0 ) stdOut.append( buf, static_cast<size_t>( n ) );
			else if ( n == 0 || errno != EINTR ) break;
		}
		::close( outPipe[0] );

		if ( errReader.joinable() ) errReader.join();
		if ( feeder.joinable() ) feeder.join();

		int wstatus = 0;
		while ( ::waitpid( pid, &wstatus, 0 ) < 0 && errno == EINTR ) {}
		done.store( true, std::memory_order_release );
		if ( killer.joinable() ) killer.join();

		int exitCode = 127;
		if ( WIFEXITED( wstatus ) ) exitCode = WEXITSTATUS( wstatus );
		else if ( WIFSIGNALED( wstatus ) ) exitCode = 128 + WTERMSIG( wstatus );

		return Result{ exitCode, std::move( stdOut ), std::move( errOut ) };
	}
};

// ============================================================================
// ImageIO / CoreGraphics JPEG Preview Downscaler (pure C macOS frameworks)
// ============================================================================
struct Images {
	static constexpr int kDefaultEdge = 1456;

	struct CfGuard {
		CFTypeRef ref = nullptr;
		explicit CfGuard( CFTypeRef r ) noexcept : ref( r ) {}
		~CfGuard() { if ( ref ) CFRelease( ref ); }
		CfGuard( const CfGuard& ) = delete;
		CfGuard& operator=( const CfGuard& ) = delete;
	};

	static std::optional<ImagePreview> preview( const std::string& path, int maxEdge = kDefaultEdge, double quality = 0.86 ) {
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(
			kCFAllocatorDefault,
			reinterpret_cast<const UInt8*>( path.c_str() ),
			static_cast<CFIndex>( path.size() ),
			false );
		if ( !url ) return std::nullopt;
		CfGuard urlGuard( url );

		CGImageSourceRef source = CGImageSourceCreateWithURL( url, nullptr );
		if ( !source ) return std::nullopt;
		CfGuard srcGuard( source );

		CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex( source, 0, nullptr );
		if ( !props ) return std::nullopt;
		CfGuard propsGuard( props );

		int srcW = 0, srcH = 0;
		CFNumberRef wNum = static_cast<CFNumberRef>( CFDictionaryGetValue( props, kCGImagePropertyPixelWidth ) );
		CFNumberRef hNum = static_cast<CFNumberRef>( CFDictionaryGetValue( props, kCGImagePropertyPixelHeight ) );
		if ( !wNum || !hNum ||
			 !CFNumberGetValue( wNum, kCFNumberIntType, &srcW ) ||
			 !CFNumberGetValue( hNum, kCFNumberIntType, &srcH ) ||
			 srcW <= 0 || srcH <= 0 ) {
			return std::nullopt;
		}

		int targetEdge = std::max( 64, std::min( maxEdge, std::max( srcW, srcH ) ) );
		CFNumberRef maxPx = CFNumberCreate( kCFAllocatorDefault, kCFNumberIntType, &targetEdge );
		CfGuard maxPxGuard( maxPx );

		const void* optKeys[3] = {
			kCGImageSourceCreateThumbnailFromImageAlways,
			kCGImageSourceThumbnailMaxPixelSize,
			kCGImageSourceCreateThumbnailWithTransform,
		};
		const void* optVals[3] = {
			kCFBooleanTrue,
			maxPx,
			kCFBooleanTrue,
		};
		CFDictionaryRef thumbOpts = CFDictionaryCreate(
			kCFAllocatorDefault, optKeys, optVals, 3,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks );
		if ( !thumbOpts ) return std::nullopt;
		CfGuard optsGuard( thumbOpts );

		CGImageRef image = CGImageSourceCreateThumbnailAtIndex( source, 0, thumbOpts );
		if ( !image ) return std::nullopt;
		CfGuard imgGuard( image );

		CFMutableDataRef encoded = CFDataCreateMutable( kCFAllocatorDefault, 0 );
		if ( !encoded ) return std::nullopt;
		CfGuard dataGuard( encoded );

		CGImageDestinationRef dest = CGImageDestinationCreateWithData( encoded, CFSTR( "public.jpeg" ), 1, nullptr );
		if ( !dest ) return std::nullopt;
		CfGuard destGuard( dest );

		CFNumberRef qualNum = CFNumberCreate( kCFAllocatorDefault, kCFNumberDoubleType, &quality );
		CfGuard qualGuard( qualNum );
		const void* destKeys[1] = { kCGImageDestinationLossyCompressionQuality };
		const void* destVals[1] = { qualNum };
		CFDictionaryRef destOpts = CFDictionaryCreate(
			kCFAllocatorDefault, destKeys, destVals, 1,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks );
		CfGuard destOptsGuard( destOpts );

		CGImageDestinationAddImage( dest, image, destOpts );
		if ( !CGImageDestinationFinalize( dest ) ) return std::nullopt;

		const UInt8* ptr = CFDataGetBytePtr( encoded );
		CFIndex len = CFDataGetLength( encoded );
		if ( !ptr || len <= 0 ) return std::nullopt;

		ImagePreview out;
		out.data.assign( ptr, ptr + len );
		out.mimeType = "image/jpeg";
		out.width = static_cast<int>( CGImageGetWidth( image ) );
		out.height = static_cast<int>( CGImageGetHeight( image ) );
		out.sourceWidth = srcW;
		out.sourceHeight = srcH;
		return out;
	}
};

// ============================================================================
// Launch Options (100% parity with OrraKit/Workspace.swift)
// ============================================================================
struct LaunchOptions {
	bool review = true;
	std::optional<int> width;
	std::optional<int> samples;
	std::optional<std::string> rays;
	std::optional<std::string> lighting;
	std::optional<int> site;
	std::optional<std::string> inspect;
	std::optional<int> climate;
	bool studio = false;

	static std::vector<std::string> rayModes() { return { "auto", "off", "software", "hardware" }; }
	static std::vector<std::string> lightingModes() { return { "hybrid", "dynamic" }; }
	static std::vector<int> sampleCounts() { return { 1, 2, 4, 8 }; }

	static std::optional<std::string> malformedOption( const Json& json ) {
		const auto* obj = json.objectPtr();
		if ( !obj ) return "expected launch options";
		for ( const auto& m : obj->members() ) {
			const auto& field = m.key;
			const auto& v = m.value();
			if ( field == "session" ) {
				auto s = v.stringValue();
				if ( !s || ( *s != "review" && *s != "campaign" ) ) return "session must be review or campaign";
			} else if ( field == "width" || field == "samples" || field == "site" || field == "climate" ) {
				if ( !v.intValue().has_value() ) return field + " must be an integer";
			} else if ( field == "rays" || field == "lighting" || field == "inspect" ) {
				if ( !v.stringValue().has_value() ) return field + " must be a name";
			} else if ( field == "studio" ) {
				if ( !v.boolValue().has_value() ) return "studio must be true or false";
			} else if ( field == "wait_seconds" ) {
				// Validated separately by CoreTools.
			} else {
				return "unknown launch option " + field;
			}
		}
		return std::nullopt;
	}

	static LaunchOptions fromJson( const Json& json ) {
		LaunchOptions o;
		if ( auto s = json["session"].stringValue() ) o.review = ( *s != "campaign" );
		if ( auto v = json["width"].intValue() ) o.width = static_cast<int>( *v );
		if ( auto v = json["samples"].intValue() ) o.samples = static_cast<int>( *v );
		if ( auto s = json["rays"].stringValue() ) o.rays = *s;
		if ( auto s = json["lighting"].stringValue() ) o.lighting = *s;
		if ( auto v = json["site"].intValue() ) o.site = static_cast<int>( *v );
		if ( auto s = json["inspect"].stringValue() ) o.inspect = *s;
		if ( auto v = json["climate"].intValue() ) o.climate = static_cast<int>( *v );
		if ( auto b = json["studio"].boolValue() ) o.studio = *b;
		return o;
	}

	[[nodiscard]] std::optional<std::string> problem() const {
		if ( width && ( *width < 320 || *width > 8192 ) ) return "width must be 320 to 8192";
		if ( samples ) {
			auto allowed = sampleCounts();
			if ( std::find( allowed.begin(), allowed.end(), *samples ) == allowed.end() ) return "samples must be 1, 2, 4 or 8";
		}
		if ( rays ) {
			auto allowed = rayModes();
			if ( std::find( allowed.begin(), allowed.end(), *rays ) == allowed.end() ) {
				return "rays must be one of: auto, off, software, hardware";
			}
		}
		if ( lighting ) {
			auto allowed = lightingModes();
			if ( std::find( allowed.begin(), allowed.end(), *lighting ) == allowed.end() ) {
				return "lighting must be one of: hybrid, dynamic";
			}
		}
		if ( climate && ( *climate < 0 || *climate > 4319 ) ) return "climate must be 0 to 4319 seconds";
		if ( site && *site < 0 ) return "site must be a nonnegative place number";
		if ( inspect ) {
			bool ok = !inspect->empty();
			for ( unsigned char c : *inspect ) {
				if ( !( std::isalpha( c ) || c == '-' ) ) { ok = false; break; }
			}
			if ( !ok ) return "inspect must be a view name";
		}
		if ( !review && ( site.has_value() || inspect.has_value() || climate.has_value() ) ) {
			return "site, inspect and climate need a review session";
		}
		return std::nullopt;
	}

	[[nodiscard]] std::vector<std::string> arguments() const {
		std::vector<std::string> out;
		if ( review ) out.push_back( "--review" );
		if ( width ) { out.push_back( "--width" ); out.push_back( std::to_string( *width ) ); }
		if ( samples ) { out.push_back( "--samples" ); out.push_back( std::to_string( *samples ) ); }
		if ( rays ) { out.push_back( "--rays" ); out.push_back( *rays ); }
		if ( lighting ) { out.push_back( "--lighting" ); out.push_back( *lighting ); }
		if ( site ) { out.push_back( "--site" ); out.push_back( std::to_string( *site ) ); }
		if ( inspect ) { out.push_back( "--inspect" ); out.push_back( *inspect ); }
		if ( climate ) { out.push_back( "--climate" ); out.push_back( std::to_string( *climate ) ); }
		return out;
	}
};

// ============================================================================
// Workspace Discovery & Repository Catalogs
// ============================================================================
class Workspace {
	std::string root_;

	static bool isRoot( const std::filesystem::path& dir ) {
		std::error_code ec;
		return ( std::filesystem::exists( dir / "OrraMetal/Makefile", ec ) &&
				 std::filesystem::exists( dir / "Tools/orra", ec ) ) ||
			   std::filesystem::exists( dir / "OrraMetal/Studio/Package.swift", ec );
	}

public:
	explicit Workspace( std::string root ) : root_( std::move( root ) ) {
		while ( root_.size() > 1 && root_.back() == '/' ) root_.pop_back();
	}

	[[nodiscard]] static Workspace discover( const std::string& executablePath = "" ) {
		namespace fs = std::filesystem;
		std::vector<fs::path> candidates;
		for ( const char* var : { "ORRA_ROOT", "CLAUDE_PROJECT_DIR" } ) {
			if ( const char* val = std::getenv( var ); val && *val ) {
				candidates.emplace_back( val );
			}
		}
		std::error_code ec;
		if ( !executablePath.empty() ) {
			fs::path p = fs::weakly_canonical( fs::path( executablePath ), ec );
			candidates.push_back( ec ? fs::path( executablePath ).parent_path() : p.parent_path() );
		}
		fs::path cwd = fs::current_path( ec );
		if ( !ec ) candidates.push_back( cwd );

		for ( const auto& cand : candidates ) {
			fs::path cur = fs::weakly_canonical( cand, ec );
			if ( ec ) cur = cand;
			for ( int depth = 0; depth < 16; ++depth ) {
				if ( isRoot( cur ) ) return Workspace( cur.string() );
				fs::path parent = cur.parent_path();
				if ( parent == cur ) break;
				cur = parent;
			}
		}
		return Workspace( cwd.empty() ? "." : cwd.string() );
	}

	[[nodiscard]] const std::string& root() const noexcept { return root_; }

	[[nodiscard]] std::string path( std::string_view relative ) const {
		if ( relative.empty() ) return root_;
		if ( relative.front() == '/' ) return std::string( relative );
		return root_ + "/" + std::string( relative );
	}

	[[nodiscard]] std::string engineDirectory() const { return path( "OrraMetal" ); }
	[[nodiscard]] std::string outputDirectory() const { return path( "Saved/OrraMetal" ); }
	[[nodiscard]] std::string gameBinary() const { return path( "Saved/OrraMetal/SaintOrra" ); }
	[[nodiscard]] std::string orraBinary() const { return path( "Saved/OrraMetal/orra" ); }
	[[nodiscard]] bool hasNativeOrra() const { return ::access( orraBinary().c_str(), X_OK ) == 0; }
	[[nodiscard]] std::string orraLauncher() const { return hasNativeOrra() ? orraBinary() : path( "Tools/orra" ); }
	[[nodiscard]] std::string graphsDirectory() const { return path( "OrraMetal/Game/Graphs" ); }
	[[nodiscard]] std::string studioHome() const { return path( "Saved/OrraMetal/Studio" ); }
	[[nodiscard]] std::string jobsDirectory() const { return path( "Saved/OrraMetal/Studio/Jobs" ); }
	[[nodiscard]] std::string capturesDirectory() const { return path( "Saved/OrraMetal/Remote/Captures" ); }
	[[nodiscard]] std::string overlayLibrary() const { return path( "Saved/OrraMetal/Studio/libOrraStudioOverlay.dylib" ); }
	[[nodiscard]] std::string lockFile() const { return path( "Saved/OrraMetal/MachineJob.lock" ); }
	[[nodiscard]] std::string lockScript() const { return path( "Tools/orra" ); }
	[[nodiscard]] std::vector<std::string> skillDirectories() const {
		return { path( "OrraMetal/Studio/Skills" ), path( "Tools/Skills" ) };
	}

	// Resolves the default C++ outer namespace for authored graphs in this workspace.
	[[nodiscard]] std::string resolveGraphNamespace() const {
		if ( const char* env = std::getenv( "ORRA_GRAPH_NAMESPACE" ); env && *env ) {
			std::string trimmedEnv = trim( env );
			if ( !trimmedEnv.empty() ) return trimmedEnv;
		}
		namespace fs = std::filesystem;
		const fs::path rootDir( graphsDirectory() );
		if ( auto manifestText = readTextFile( ( rootDir / "graph_project.json" ).string() ) ) {
			if ( auto parsed = Json::tryParse( *manifestText ); parsed && parsed->isObject() ) {
				if ( auto ns = ( *parsed )["namespace"].stringValue() ) {
					std::string trimmedNs = trim( *ns );
					if ( !trimmedNs.empty() ) return trimmedNs;
				}
			}
		}
		std::error_code ec;
		const fs::path genDir = rootDir / "Generated";
		if ( fs::is_directory( genDir, ec ) && !ec ) {
			std::vector<fs::path> headers;
			for ( const auto& entry : fs::directory_iterator( genDir, ec ) ) {
				if ( entry.path().extension() != ".hpp" ) continue;
				std::error_code fileEc;
				if ( fs::is_symlink( entry.path(), fileEc ) || fileEc ) continue;
				if ( !fs::is_regular_file( entry.path(), fileEc ) || fileEc ) continue;
				headers.push_back( entry.path() );
			}
			std::sort( headers.begin(), headers.end() );
			for ( const auto& hdr : headers ) {
				auto text = readTextFile( hdr.string() );
				if ( !text ) continue;
				size_t lineCount = 0;
				for ( const auto& line : splitChar( *text, '\n', false ) ) {
					if ( ++lineCount > 40 ) break;
					const std::string t = trim( line );
					if ( !startsWith( t, "namespace " ) ) continue;
					std::vector<std::string> parts;
					size_t pos = 0;
					while ( pos < t.size() ) {
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) ) ++pos;
						if ( !startsWith( std::string_view( t ).substr( pos ), "namespace" ) ) {
							parts.clear();
							break;
						}
						pos += 9;
						if ( pos >= t.size() || !std::isspace( static_cast<unsigned char>( t[pos] ) ) ) {
							parts.clear();
							break;
						}
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) ) ++pos;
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
						while ( pos < t.size() && std::isspace( static_cast<unsigned char>( t[pos] ) ) ) ++pos;
						if ( pos >= t.size() || t[pos] != '{' ) {
							parts.clear();
							break;
						}
						++pos;
						parts.push_back( std::move( ident ) );
					}
					if ( parts.size() >= 2 ) {
						parts.pop_back();
						std::string joined;
						for ( size_t i = 0; i < parts.size(); ++i ) {
							if ( i > 0 ) joined += "::";
							joined += parts[i];
						}
						return joined;
					}
				}
				break;
			}
		}
		return "engine::graph";
	}

	[[nodiscard]] std::string socketPath() const {
		if ( const char* env = std::getenv( "ORRA_REMOTE" ); env && env[0] == '/' ) {
			return std::string( env );
		}
		return path( "Saved/OrraMetal/Remote/engine.sock" );
	}

	[[nodiscard]] std::string lockState() const {
		int fd = ::open( lockFile().c_str(), O_RDWR );
		if ( fd < 0 ) return errno == ENOENT ? "free" : "unknown";
		int rc = ::flock( fd, LOCK_EX | LOCK_NB );
		if ( rc == 0 ) {
			::flock( fd, LOCK_UN );
			::close( fd );
			return "free";
		}
		int err = errno;
		::close( fd );
		return err == EWOULDBLOCK ? "held" : "unknown";
	}

	[[nodiscard]] int lockWaiters() const {
		auto res = Shell::run( "/bin/ps", { "-Ao", "command=" }, "", std::nullopt, 5.0 );
		int count = 0;
		for ( const auto& line : splitChar( res.output, '\n' ) ) {
			auto trimmed = trim( line );
			if ( trimmed.empty() ) continue;
			size_t sp = trimmed.find( ' ' );
			std::string prog = ( sp == std::string::npos ) ? trimmed : trimmed.substr( 0, sp );
			size_t sl = prog.rfind( '/' );
			std::string base = toLower( sl == std::string::npos ? prog : prog.substr( sl + 1 ) );
			const bool isOrraLock =
				( base == "orra" || ( ( base == "bash" || base == "sh" ) && trimmed.find( "Tools/orra" ) != std::string::npos ) ) &&
				trimmed.find( " lock " ) != std::string::npos &&
				trimmed.find( "--status" ) == std::string::npos;
			if ( isOrraLock ) {
				++count;
			}
		}
		return count;
	}

	// Whether the game on disk is what the tree would build now, as the build's own record answers: it knows
	// every input of every product, the compiled graphs and shaders among them, which make cannot answer for.
	// Nothing when the record could not say, such as while a file was being saved.
	[[nodiscard]] std::optional<bool> gameIsCurrent() const {
		if ( ::access( gameBinary().c_str(), X_OK ) != 0 ) return std::nullopt;
		auto res = Shell::run( orraLauncher(), { "provenance", "--id" }, root(), std::nullopt, 30.0 );
		if ( res.status == 0 ) return true;
		std::string last;
		for ( const auto& line : splitChar( res.output, '\n' ) )
			if ( !trim( line ).empty() ) last = trim( line );
		const std::string dash = " \xe2\x80\x94 ";
		const size_t at = last.find( dash );
		const std::string reason = at == std::string::npos ? last : last.substr( at + dash.size() );
		// Its two words for a product that is not what its inputs would make. Anything else is about the asking.
		if ( startsWith( reason, "stale " ) || startsWith( reason, "unverified " ) ) return false;
		return std::nullopt;
	}

	static bool isValidTestName( std::string_view name ) noexcept {
		if ( name.empty() ) return false;
		for ( unsigned char c : name ) {
			if ( !( std::isalnum( c ) || c == '_' ) ) return false;
		}
		return true;
	}

	[[nodiscard]] std::string buildScript() const { return "exec /bin/bash OrraMetal/build.sh"; }

	// The class Tools/orra lock admits a test in. A test may run beside other light jobs when it is
	// plain C++ and never reads a clock: nothing it reports can then depend on what else the machine is doing.
	// Anything that draws, or times itself, runs alone.
	[[nodiscard]] std::string testJobClass( const std::string& name ) const {
		if ( !isValidTestName( name ) || name == "BootContact" ) return "exclusive";
		auto source = readTextFile( path( "OrraMetal/tests/" + name + ".cpp" ) );
		if ( !source ) return "exclusive";
		for ( const char* clock : { "<chrono>", "steady_clock", "system_clock", "high_resolution_clock",
									"mach_absolute_time", "clock_gettime", "Profiler" } ) {
			if ( source->find( clock ) != std::string::npos ) return "exclusive";
		}
		return "shared";
	}

	// Several tests in one job run alone as soon as one of them must.
	[[nodiscard]] std::string testJobClass( const std::vector<std::string>& names ) const {
		for ( const auto& name : names ) {
			if ( testJobClass( name ) != "shared" ) return "exclusive";
		}
		return names.empty() ? "exclusive" : "shared";
	}

	[[nodiscard]] std::string testScript( const std::string& name ) const {
		if ( !isValidTestName( name ) ) return "echo 'Invalid test name' >&2 && exit 2";
		if ( name == "BootContact" ) return "python3 -B OrraMetal/tests/boot_contact.py";
		std::string target = shellQuote( "Saved/OrraMetal/" + name );
		return "/bin/bash OrraMetal/build.sh " + target + " && " + target;
	}

	[[nodiscard]] std::string launchScript( const LaunchOptions& options ) const {
		std::string cmd = "exec /bin/bash " + shellQuote( "Play Saint Orra Metal.command" );
		for ( const auto& arg : options.arguments() ) {
			cmd += " " + shellQuote( arg );
		}
		return cmd;
	}

	[[nodiscard]] std::map<std::string, std::string> launchEnvironment( const LaunchOptions& options ) const {
		std::map<std::string, std::string> out;
		out["ORRA_REMOTE"] = "1";
		if ( const char* sock = std::getenv( "ORRA_REMOTE" ); sock && sock[0] == '/' ) {
			out["ORRA_REMOTE"] = sock;
		}
		if ( options.studio ) out["ORRA_STUDIO"] = "1";
		return out;
	}

	[[nodiscard]] std::vector<std::string> testNames() const {
		namespace fs = std::filesystem;
		std::set<std::string> names;
		std::error_code ec;
		std::string base = path( "OrraMetal/tests" );
		if ( fs::is_directory( base, ec ) ) {
			for ( const auto& entry : fs::directory_iterator( base, ec ) ) {
				if ( ec ) break;
				std::string fn = entry.path().filename().string();
				if ( endsWith( fn, ".cpp" ) || endsWith( fn, ".mm" ) ) {
					std::string stem = entry.path().stem().string();
					if ( isValidTestName( stem ) ) names.insert( std::move( stem ) );
				}
			}
		}
		return std::vector<std::string>( names.begin(), names.end() );
	}

	[[nodiscard]] std::unordered_set<std::string> testsWithRules() const {
		std::unordered_set<std::string> tokens;
		auto text = readTextFile( path( "OrraMetal/Makefile" ) );
		if ( !text ) return tokens;
		std::string cur;
		for ( unsigned char c : *text ) {
			if ( std::isalnum( c ) || c == '_' ) {
				cur.push_back( static_cast<char>( c ) );
			} else if ( !cur.empty() ) {
				tokens.insert( cur );
				cur.clear();
			}
		}
		if ( !cur.empty() ) tokens.insert( cur );
		return tokens;
	}

	struct ConfigFile {
		std::string layer;
		std::string module;
		std::string path;
		int keys = 0;
	};

	[[nodiscard]] std::vector<ConfigFile> configFiles() const {
		namespace fs = std::filesystem;
		std::vector<ConfigFile> out;
		for ( const char* layer : { "Engine", "Game" } ) {
			std::string base = path( std::string( "OrraMetal/" ) + layer + "/Config" );
			std::error_code ec;
			if ( !fs::is_directory( base, ec ) ) continue;
			for ( fs::recursive_directory_iterator it( base, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) ) continue;
				std::string rel = fs::relative( it->path(), base, ec ).generic_string();
				if ( ec || !endsWith( rel, "_config.json" ) ) continue;
				int keys = 0;
				if ( auto txt = readTextFile( it->path().string() ) ) {
					if ( auto j = Json::tryParse( *txt ); j && j->objectPtr() ) {
						keys = static_cast<int>( j->objectPtr()->size() );
					}
				}
				out.push_back( ConfigFile{
					layer,
					rel.substr( 0, rel.size() - std::strlen( "_config.json" ) ),
					std::string( "OrraMetal/" ) + layer + "/Config/" + rel,
					keys,
				} );
			}
		}
		std::sort( out.begin(), out.end(), []( const ConfigFile& a, const ConfigFile& b ) { return a.path < b.path; } );
		return out;
	}

	struct ResourceTable {
		std::string name;
		std::string path;
		std::vector<std::string> fields;
		int records = 0;
	};

	[[nodiscard]] std::vector<ResourceTable> resourceTables() const {
		namespace fs = std::filesystem;
		std::vector<ResourceTable> out;
		std::string base = path( "OrraMetal/Resources" );
		std::error_code ec;
		if ( !fs::is_directory( base, ec ) ) return out;
		std::vector<std::string> files;
		for ( const auto& entry : fs::directory_iterator( base, ec ) ) {
			if ( ec ) break;
			std::string fn = entry.path().filename().string();
			if ( endsWith( fn, ".json" ) ) files.push_back( std::move( fn ) );
		}
		std::sort( files.begin(), files.end() );
		for ( const auto& fn : files ) {
			auto txt = readTextFile( base + "/" + fn );
			if ( !txt ) continue;
			auto doc = Json::tryParse( *txt );
			if ( !doc ) continue;
			ResourceTable t;
			t.name = ( *doc )["name"].stringValue().value_or( fn.substr( 0, fn.size() - 5 ) );
			t.path = "OrraMetal/Resources/" + fn;
			if ( const auto* fObj = ( *doc )["fields"].objectPtr() ) t.fields = fObj->keys();
			if ( const auto* recs = ( *doc )["resources"].arrayPtr() ) t.records = static_cast<int>( recs->size() );
			out.push_back( std::move( t ) );
		}
		return out;
	}

	struct GraphFile {
		std::string name;
		std::string domain;
		int nodes = 0;
		std::string path;
	};

	[[nodiscard]] std::vector<GraphFile> graphFiles() const {
		namespace fs = std::filesystem;
		std::vector<GraphFile> out;
		std::string base = path( "OrraMetal/Game/Graphs" );
		std::error_code ec;
		if ( !fs::is_directory( base, ec ) ) return out;
		std::vector<std::string> files;
		for ( const auto& entry : fs::directory_iterator( base, ec ) ) {
			if ( ec ) break;
			std::string fn = entry.path().filename().string();
			if ( endsWith( fn, ".json" ) ) files.push_back( std::move( fn ) );
		}
		std::sort( files.begin(), files.end() );
		for ( const auto& fn : files ) {
			auto txt = readTextFile( base + "/" + fn );
			if ( !txt ) continue;
			auto doc = Json::tryParse( *txt );
			if ( !doc ) continue;
			GraphFile g;
			g.name = ( *doc )["name"].stringValue().value_or( fn.substr( 0, fn.size() - 5 ) );
			g.domain = ( *doc )["domain"].stringValue().value_or( "" );
			if ( const auto* arr = ( *doc )["nodes"].arrayPtr() ) g.nodes = static_cast<int>( arr->size() );
			g.path = "OrraMetal/Game/Graphs/" + fn;
			out.push_back( std::move( g ) );
		}
		return out;
	}
};

// ============================================================================
// Unix-Domain Socket JSON-RPC 2.0 Client (engine.sock, bench.sock, stage.sock)
// ============================================================================
class RemoteClient {
	struct PendingCall {
		uint64_t connection = 0;
		std::mutex mutex;
		std::condition_variable cv;
		bool finished = false;
		std::optional<Json> ok;
		std::optional<RemoteError> err;
	};

	std::string path_;
	mutable std::mutex stateMutex_;
	std::mutex writeMutex_;
	int fd_ = -1;
	uint64_t connectionId_ = 0;
	int64_t nextId_ = 1;
	std::unordered_map<int64_t, std::shared_ptr<PendingCall>> pending_;
	std::function<void()> onClose_;
	std::thread reader_;

	void finishPending( int64_t id, std::optional<Json> ok, std::optional<RemoteError> err ) {
		std::shared_ptr<PendingCall> entry;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			auto it = pending_.find( id );
			if ( it == pending_.end() ) return;
			entry = it->second;
			pending_.erase( it );
		}
		{
			std::lock_guard<std::mutex> lock( entry->mutex );
			if ( !entry->finished ) {
				entry->ok = std::move( ok );
				entry->err = std::move( err );
				entry->finished = true;
			}
		}
		entry->cv.notify_all();
	}

	void readLoop( int descriptor, uint64_t connId ) {
		std::string buffer;
		char chunk[65536];
		while ( true ) {
			ssize_t got = ::recv( descriptor, chunk, sizeof( chunk ), 0 );
			if ( got > 0 ) {
				buffer.append( chunk, static_cast<size_t>( got ) );
				size_t nl = 0;
				while ( ( nl = buffer.find( '\n' ) ) != std::string::npos ) {
					std::string line = buffer.substr( 0, nl );
					buffer.erase( 0, nl + 1 );
					if ( line.empty() ) continue;
					auto msg = Json::tryParse( line );
					if ( !msg || !msg->isObject() ) continue;
					if ( ( *msg )["method"].isString() ) continue; // event notification
					auto idOpt = ( *msg )["id"].intValue();
					if ( !idOpt ) continue;
					if ( const auto* errObj = ( *msg )["error"].objectPtr() ) {
						int code = static_cast<int>( errObj->atOrNull( "code" ).intValue().value_or( -32603 ) );
						std::string text = errObj->atOrNull( "message" ).stringValue().value_or( "The engine reported an error." );
						finishPending( *idOpt, std::nullopt, RemoteError( code, text, errObj->atOrNull( "data" ) ) );
					} else {
						finishPending( *idOpt, ( *msg )["result"], std::nullopt );
					}
				}
			} else if ( got < 0 && errno == EINTR ) {
				continue;
			} else {
				break;
			}
		}

		std::vector<std::shared_ptr<PendingCall>> abandoned;
		std::function<void()> closeCb;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( fd_ == descriptor && connectionId_ == connId ) fd_ = -1;
			for ( auto it = pending_.begin(); it != pending_.end(); ) {
				if ( it->second->connection == connId ) {
					abandoned.push_back( it->second );
					it = pending_.erase( it );
				} else {
					++it;
				}
			}
			closeCb = onClose_;
		}
		::shutdown( descriptor, SHUT_RDWR );
		{
			std::lock_guard<std::mutex> wl( writeMutex_ );
		}
		::close( descriptor );
		for ( auto& p : abandoned ) {
			std::lock_guard<std::mutex> lock( p->mutex );
			if ( !p->finished ) {
				p->err = RemoteError( RemoteError::kConnectionLost, "The engine closed the connection." );
				p->finished = true;
			}
			p->cv.notify_all();
		}
		if ( closeCb ) closeCb();
	}

public:
	explicit RemoteClient( std::string path ) : path_( std::move( path ) ) {}

	~RemoteClient() {
		close();
		if ( reader_.joinable() ) reader_.join();
	}

	RemoteClient( const RemoteClient& ) = delete;
	RemoteClient& operator=( const RemoteClient& ) = delete;

	void setOnClose( std::function<void()> cb ) {
		std::lock_guard<std::mutex> lock( stateMutex_ );
		onClose_ = std::move( cb );
	}

	[[nodiscard]] bool isConnected() const {
		std::lock_guard<std::mutex> lock( stateMutex_ );
		return fd_ >= 0;
	}

	static bool listens( const std::string& path ) {
		sockaddr_un addr{};
		addr.sun_family = AF_UNIX;
		if ( path.empty() || path.size() >= sizeof( addr.sun_path ) ) return false;
		std::memcpy( addr.sun_path, path.c_str(), path.size() + 1 );
		int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( fd < 0 ) return false;
		::fcntl( fd, F_SETFD, FD_CLOEXEC );
		int rc = ::connect( fd, reinterpret_cast<sockaddr*>( &addr ), sizeof( addr ) );
		::close( fd );
		return rc == 0;
	}

	void connect() {
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( fd_ >= 0 ) return;
		}
		sockaddr_un addr{};
		addr.sun_family = AF_UNIX;
		if ( path_.empty() || path_.size() >= sizeof( addr.sun_path ) ) {
			throw RemoteError( RemoteError::kNotRunning, "The socket path is too long for a Unix socket: " + path_ );
		}
		std::memcpy( addr.sun_path, path_.c_str(), path_.size() + 1 );
		int descriptor = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( descriptor < 0 ) {
			throw RemoteError( RemoteError::kNotRunning, std::string( "Could not create a socket: " ) + std::strerror( errno ) );
		}
		::fcntl( descriptor, F_SETFD, FD_CLOEXEC );
		int on = 1;
		::setsockopt( descriptor, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof( on ) );
		if ( ::connect( descriptor, reinterpret_cast<sockaddr*>( &addr ), sizeof( addr ) ) != 0 ) {
			::close( descriptor );
			throw RemoteError( RemoteError::kNotRunning,
							   "The engine is not running, or it was launched without remote control (no listener on " + path_ + ")." );
		}
		uint64_t conn = 0;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( fd_ >= 0 ) {
				::close( descriptor );
				return;
			}
			if ( reader_.joinable() ) reader_.detach();
			conn = ++connectionId_;
			fd_ = descriptor;
		}
		reader_ = std::thread( [this, descriptor, conn]() { readLoop( descriptor, conn ); } );
	}

	void close() {
		int descriptor = -1;
		std::vector<std::shared_ptr<PendingCall>> abandoned;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			descriptor = fd_;
			fd_ = -1;
			uint64_t conn = connectionId_;
			for ( auto it = pending_.begin(); it != pending_.end(); ) {
				if ( it->second->connection == conn ) {
					abandoned.push_back( it->second );
					it = pending_.erase( it );
				} else {
					++it;
				}
			}
		}
		if ( descriptor >= 0 ) ::shutdown( descriptor, SHUT_RDWR );
		for ( auto& p : abandoned ) {
			std::lock_guard<std::mutex> lock( p->mutex );
			if ( !p->finished ) {
				p->err = RemoteError( RemoteError::kConnectionLost, "The connection to the engine was closed." );
				p->finished = true;
			}
			p->cv.notify_all();
		}
	}

	Json callSync( const std::string& method, const Json& params = Json::object(), double timeoutSec = 30.0 ) {
		int descriptor = -1;
		int64_t id = 0;
		auto entry = std::make_shared<PendingCall>();
		{
			std::lock_guard<std::mutex> wl( writeMutex_ );
			{
				std::lock_guard<std::mutex> sl( stateMutex_ );
				if ( fd_ < 0 ) {
					throw RemoteError( RemoteError::kNotRunning, "The engine is not running." );
				}
				descriptor = fd_;
				id = nextId_++;
				entry->connection = connectionId_;
				pending_[id] = entry;
			}
			Json req = Json::pairs( {
				{ "jsonrpc", "2.0" },
				{ "id", Json::integer( id ) },
				{ "method", method },
				{ "params", params },
			} );
			std::string line = req.serialize() + "\n";
			size_t sent = 0;
			bool failed = false;
			while ( sent < line.size() ) {
				ssize_t wrote = ::send( descriptor, line.data() + sent, line.size() - sent, 0 );
				if ( wrote > 0 ) sent += static_cast<size_t>( wrote );
				else if ( errno != EINTR ) { failed = true; break; }
			}
			if ( failed ) {
				finishPending( id, std::nullopt, RemoteError( RemoteError::kConnectionLost, "The connection to the engine was lost." ) );
			}
		}

		std::unique_lock<std::mutex> lock( entry->mutex );
		if ( timeoutSec > 0.0 ) {
			auto waitMs = std::chrono::milliseconds( static_cast<int64_t>( timeoutSec * 1000.0 ) );
			if ( !entry->cv.wait_for( lock, waitMs, [&]() { return entry->finished; } ) ) {
				lock.unlock();
				finishPending( id, std::nullopt,
							   RemoteError( RemoteError::kTimedOut,
											method + " did not answer within " + std::to_string( static_cast<int>( timeoutSec ) ) +
											" s. The engine's main loop may be busy or stopped." ) );
				lock.lock();
			}
		} else {
			entry->cv.wait( lock, [&]() { return entry->finished; } );
		}
		if ( entry->err ) throw *entry->err;
		return entry->ok.value_or( Json::null() );
	}
};

// ============================================================================
// Engine Link (game remote socket + saved catalog cache)
// ============================================================================
class EngineLink {
public:
	struct Method {
		std::string name;
		std::string summary;
		std::string access = "write";
		Json params = Json::object();

		[[nodiscard]] std::string toolName() const {
			std::string out = name;
			std::replace( out.begin(), out.end(), '.', '_' );
			return out;
		}
	};

	static constexpr const char* kNotRunning =
		"The game is not running, so there is nothing to call. Start it with the launch tool; status shows when it has come up.";

private:
	const Workspace& workspace_;
	mutable std::mutex stateMutex_;
	mutable std::mutex attachMutex_;
	std::shared_ptr<RemoteClient> client_;
	Json catalog_ = Json::null();
	Json about_ = Json::null();
	std::chrono::steady_clock::time_point lastAttempt_{};
	bool hasAttempted_ = false;
	std::string identity_ = "MCP client";
	std::function<void()> onChange_;

	static Json helloParams( const std::string& name ) {
		return Json::pairs( {
			{ "name", name },
			{ "kind", "agent" },
			{ "version", Wire::kServerVersion },
		} );
	}

	std::string cachePath() const { return workspace_.studioHome() + "/catalog.json"; }

	void remember( const Json& described, const Json& aboutVal ) const {
		JsonObject saved;
		saved.set( "savedAt", iso8601Utc( unixSecondsNow() ) );
		saved.set( "about", aboutVal );
		saved.set( "catalog", described );
		(void)writeFileAtomic( cachePath(), Json::object( std::move( saved ) ).serialize() );
	}

	void dropped( const RemoteClient* gone ) {
		bool wasCurrent = false;
		std::function<void()> cb;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( client_.get() == gone ) {
				client_.reset();
				catalog_ = Json::null();
				wasCurrent = true;
			}
			cb = onChange_;
		}
		if ( wasCurrent && cb ) cb();
	}

	std::pair<std::shared_ptr<RemoteClient>, bool> attachOnce() {
		std::lock_guard<std::mutex> al( attachMutex_ );
		bool stale = false;
		std::string name;
		{
			std::lock_guard<std::mutex> sl( stateMutex_ );
			if ( client_ && client_->isConnected() ) return { client_, false };
			stale = ( client_ != nullptr );
			client_.reset();
			catalog_ = Json::null();
			auto now = std::chrono::steady_clock::now();
			if ( hasAttempted_ && std::chrono::duration<double>( now - lastAttempt_ ).count() < 0.25 ) {
				return { nullptr, stale };
			}
			lastAttempt_ = now;
			hasAttempted_ = true;
			name = identity_;
		}

		auto fresh = std::make_shared<RemoteClient>( workspace_.socketPath() );
		RemoteClient* rawPtr = fresh.get();
		fresh->setOnClose( [this, rawPtr]() { dropped( rawPtr ); } );
		try {
			fresh->connect();
			Json greeting = fresh->callSync( "rpc.hello", helloParams( name ), 5.0 );
			Json described = fresh->callSync( "rpc.describe", Json::object(), 5.0 );
			{
				std::lock_guard<std::mutex> sl( stateMutex_ );
				client_ = fresh;
				catalog_ = described;
				about_ = greeting["about"];
			}
			remember( described, greeting["about"] );
			return { fresh, true };
		} catch ( ... ) {
			fresh->close();
			return { nullptr, stale };
		}
	}

public:
	explicit EngineLink( const Workspace& ws ) : workspace_( ws ) {}

	void setOnChange( std::function<void()> cb ) {
		std::lock_guard<std::mutex> lock( stateMutex_ );
		onChange_ = std::move( cb );
	}

	void identify( std::string_view name ) {
		std::string trimmed( name.substr( 0, 64 ) );
		std::shared_ptr<RemoteClient> cur;
		bool changed = false;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			changed = ( identity_ != trimmed );
			identity_ = trimmed;
			cur = client_;
		}
		if ( changed && cur && cur->isConnected() ) {
			try { (void)cur->callSync( "rpc.hello", helloParams( trimmed ), 5.0 ); } catch ( ... ) {}
		}
	}

	std::shared_ptr<RemoteClient> attach() {
		auto [found, changed] = attachOnce();
		if ( changed ) {
			std::function<void()> cb;
			{
				std::lock_guard<std::mutex> lock( stateMutex_ );
				cb = onChange_;
			}
			if ( cb ) cb();
		}
		return found;
	}

	[[nodiscard]] bool isRunning() { return attach() != nullptr; }
	[[nodiscard]] bool isOpen() { return isRunning() || RemoteClient::listens( workspace_.socketPath() ); }

	[[nodiscard]] Json about() const {
		std::lock_guard<std::mutex> lock( stateMutex_ );
		return about_;
	}

	[[nodiscard]] Json liveCatalog() {
		(void)attach();
		std::lock_guard<std::mutex> lock( stateMutex_ );
		return catalog_;
	}

	[[nodiscard]] static std::vector<Method> methodsIn( const Json& cat ) {
		std::vector<Method> out;
		const auto* arr = cat["methods"].arrayPtr();
		if ( !arr ) return out;
		for ( const auto& entry : *arr ) {
			auto name = entry["name"].stringValue();
			if ( !name ) continue;
			out.push_back( Method{
				*name,
				entry["summary"].stringValue().value_or( "" ),
				entry["access"].stringValue().value_or( "write" ),
				entry["params"],
			} );
		}
		return out;
	}

	[[nodiscard]] std::vector<Method> methods() {
		return methodsIn( liveCatalog() );
	}

	[[nodiscard]] Json remembered() const {
		auto txt = readTextFile( cachePath() );
		if ( !txt ) return Json::null();
		return Json::tryParse( *txt ).value_or( Json::null() );
	}

	struct CallResult {
		std::optional<Json> ok;
		std::optional<RemoteError> err;
	};

	CallResult call( const std::string& method, const Json& params = Json::object(), double timeoutSec = 30.0 ) {
		auto c = attach();
		if ( !c ) return { std::nullopt, RemoteError( RemoteError::kNotRunning, kNotRunning ) };
		try {
			return { c->callSync( method, params, timeoutSec ), std::nullopt };
		} catch ( const RemoteError& e ) {
			return { std::nullopt, e };
		} catch ( const std::exception& e ) {
			return { std::nullopt, RemoteError( RemoteError::kConnectionLost, e.what() ) };
		}
	}
};

// ============================================================================
// Helper Process Attacher (orra-bench, orra-stage)
// ============================================================================
struct HelperProcess {
	static bool isStale( pid_t pid, const std::string& binary ) {
		char pathBuf[4096] = {};
		if ( ::proc_pidpath( pid, pathBuf, sizeof( pathBuf ) ) <= 0 ) return false;
		std::error_code ec;
		auto running = std::filesystem::weakly_canonical( pathBuf, ec );
		auto onDisk = std::filesystem::weakly_canonical( binary, ec );
		if ( running != onDisk ) return false;

		struct kinfo_proc kp{};
		size_t sz = sizeof( kp );
		int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, pid };
		if ( ::sysctl( mib, 4, &kp, &sz, nullptr, 0 ) != 0 || sz == 0 ) return false;
		double started = static_cast<double>( kp.kp_proc.p_starttime.tv_sec ) +
						 static_cast<double>( kp.kp_proc.p_starttime.tv_usec ) * 1e-6;
		auto mtime = fileMtimeSeconds( binary );
		return mtime.has_value() && *mtime > started + 1.0;
	}

	static std::pair<std::shared_ptr<RemoteClient>, std::optional<pid_t>> tryConnect(
		const std::string& socketPath, const std::string& name, const std::string& kind ) {
		auto client = std::make_shared<RemoteClient>( socketPath );
		try {
			client->connect();
			Json told = client->callSync( "rpc.hello", Json::pairs( {
				{ "name", name }, { "kind", kind }, { "version", "1" },
			} ), 5.0 );
			std::optional<pid_t> pid;
			if ( auto p = told["about"]["pid"].intValue() ) pid = static_cast<pid_t>( *p );
			return { client, pid };
		} catch ( ... ) {
			client->close();
			return { nullptr, std::nullopt };
		}
	}

	static std::shared_ptr<RemoteClient> attach(
		const std::string& binary,
		const std::string& socketPath,
		const std::string& logPath,
		const std::string& root,
		const std::string& name,
		const std::string& kind,
		const std::string& called ) {
		if ( auto [existing, pid] = tryConnect( socketPath, name, kind ); existing ) {
			if ( !pid || !isStale( *pid, binary ) ) return existing;
			existing->close();
			::kill( *pid, SIGTERM );
			for ( int i = 0; i < 50 && ::kill( *pid, 0 ) == 0; ++i ) ::usleep( 40000 );
		}
		if ( ::access( binary.c_str(), X_OK ) != 0 ) {
			throw RemoteError( RemoteError::kNotRunning,
							   called + " has not been built. Build Studio with OrraMetal/Studio/build.sh, which makes it." );
		}
		std::error_code ec;
		std::filesystem::create_directories( std::filesystem::path( logPath ).parent_path(), ec );

		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init( &actions );
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 260000
		posix_spawn_file_actions_addchdir( &actions, root.c_str() );
#else
		posix_spawn_file_actions_addchdir_np( &actions, root.c_str() );
#endif
		posix_spawn_file_actions_addopen( &actions, 0, "/dev/null", O_RDONLY, 0 );
		posix_spawn_file_actions_addopen( &actions, 1, logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644 );
		posix_spawn_file_actions_adddup2( &actions, 1, 2 );

		posix_spawnattr_t attr;
		posix_spawnattr_init( &attr );
		posix_spawnattr_setflags( &attr, static_cast<short>( POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT ) );

		std::string binCopy = binary;
		char* argv[2] = { binCopy.data(), nullptr };
		std::vector<char*> helperEnvp;
		if ( environ ) {
			for ( char** p = environ; *p != nullptr; ++p ) {
				if ( std::strncmp( *p, "ORRA_JOB_FD=", 12 ) == 0 ) continue;
				helperEnvp.push_back( *p );
			}
		}
		helperEnvp.push_back( nullptr );
		pid_t pid = 0;
		int rc = ::posix_spawn( &pid, binary.c_str(), &actions, &attr, argv, helperEnvp.data() );
		posix_spawn_file_actions_destroy( &actions );
		posix_spawnattr_destroy( &attr );
		if ( rc != 0 ) {
			throw RemoteError( RemoteError::kNotRunning, called + " did not start: " + std::strerror( rc ) );
		}

		for ( int i = 0; i < 100; ++i ) {
			::usleep( 60000 );
			if ( auto connected = tryConnect( socketPath, name, kind ); connected.first ) return connected.first;
			int st = 0;
			if ( ::waitpid( pid, &st, WNOHANG ) > 0 ) break;
		}
		std::string tail;
		if ( auto txt = readTextFile( logPath ) ) {
			auto lines = splitChar( *txt, '\n' );
			if ( !lines.empty() ) tail = ": " + lines.back();
		}
		throw RemoteError( RemoteError::kNotRunning, called + " did not start" + ( tail.empty() ? "." : tail ) );
	}
};

class HelperLink {
	const Workspace& workspace_;
	std::string binaryRel_;
	std::string socketRel_;
	std::string logRel_;
	std::string called_;
	double timeoutSec_;
	std::mutex mutex_;
	std::shared_ptr<RemoteClient> client_;

public:
	HelperLink( const Workspace& ws, std::string binRel, std::string sockRel, std::string logRel, std::string called, double timeoutSec )
		: workspace_( ws )
		, binaryRel_( std::move( binRel ) )
		, socketRel_( std::move( sockRel ) )
		, logRel_( std::move( logRel ) )
		, called_( std::move( called ) )
		, timeoutSec_( timeoutSec ) {}

	EngineLink::CallResult call( const std::string& method, const Json& params = Json::object() ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		try {
			if ( !client_ || !client_->isConnected() ) {
				client_ = HelperProcess::attach(
					workspace_.path( binaryRel_ ),
					workspace_.path( socketRel_ ),
					workspace_.path( logRel_ ),
					workspace_.root(),
					"MCP client",
					"agent",
					called_ );
			}
			return { client_->callSync( method, params, timeoutSec_ ), std::nullopt };
		} catch ( const RemoteError& e ) {
			return { std::nullopt, e };
		} catch ( const std::exception& e ) {
			return { std::nullopt, RemoteError( RemoteError::kConnectionLost, e.what() ) };
		}
	}
};

// ============================================================================
// Job Store (100% byte-compatible with OrraKit/Jobs.swift & Orra Studio GUI)
// ============================================================================
struct Job {
	enum class State { Queued, Running, Succeeded, Failed, Cancelled };

	std::string id;
	std::string kind;
	std::string title;
	double createdAt = 0.0;
	std::string directory;
	pid_t pid = 0;
	State state = State::Queued;
	std::optional<int> exitCode;
	std::optional<double> startedAt;
	std::optional<double> finishedAt;

	[[nodiscard]] std::string logPath() const { return directory + "/log.txt"; }
	[[nodiscard]] bool isFinished() const noexcept {
		return state == State::Succeeded || state == State::Failed || state == State::Cancelled;
	}
	[[nodiscard]] const char* stateName() const noexcept {
		switch ( state ) {
			case State::Queued: return "queued";
			case State::Running: return "running";
			case State::Succeeded: return "succeeded";
			case State::Failed: return "failed";
			case State::Cancelled: return "cancelled";
		}
		return "queued";
	}
	[[nodiscard]] Json toJson() const {
		JsonObject out;
		out.set( "job", id );
		out.set( "kind", kind );
		out.set( "title", title );
		out.set( "state", stateName() );
		if ( exitCode ) out.set( "exitCode", Json::integer( *exitCode ) );
		out.set( "createdAt", iso8601Utc( createdAt ) );
		if ( startedAt ) out.set( "startedAt", iso8601Utc( *startedAt ) );
		if ( finishedAt ) out.set( "finishedAt", iso8601Utc( *finishedAt ) );
		out.set( "log", logPath() );
		return Json::object( std::move( out ) );
	}
};

struct JobProblem {
	std::string kind; // setting, source, changed, other
	std::string file;
	std::optional<int> line;
	std::optional<std::string> key;
	std::string message;

	[[nodiscard]] Json toJson() const {
		JsonObject out;
		out.set( "kind", kind );
		if ( !file.empty() ) out.set( "file", file );
		if ( line ) out.set( "line", Json::integer( *line ) );
		if ( key ) out.set( "key", *key );
		out.set( "message", message );
		return Json::object( std::move( out ) );
	}

	static std::vector<JobProblem> find( std::string_view log, const std::string& root, size_t limit = 12 ) {
		std::vector<JobProblem> causes;
		std::vector<JobProblem> echoes;
		std::unordered_set<std::string> seen;

		std::string top = root;
		if ( !top.empty() && top.back() != '/' ) top.push_back( '/' );
		auto relative = [&]( const std::string& p ) -> std::string {
			if ( !top.empty() && startsWith( p, top ) ) return p.substr( top.size() );
			return p;
		};
		auto add = [&]( JobProblem p, bool echo = false ) {
			std::string id = p.file + ":" + std::to_string( p.line.value_or( 0 ) ) + ":" + p.message;
			if ( !seen.insert( id ).second ) return;
			if ( echo ) echoes.push_back( std::move( p ) );
			else if ( causes.size() < limit ) causes.push_back( std::move( p ) );
		};

		struct Place { std::string file; int line; std::string rest; };
		auto parsePlace = []( std::string_view sv ) -> std::optional<Place> {
			size_t c1 = sv.find( ':' );
			if ( c1 == std::string_view::npos ) return std::nullopt;
			std::string_view file = sv.substr( 0, c1 );
			if ( file.find( '.' ) == std::string_view::npos ) return std::nullopt;
			size_t c2 = sv.find( ':', c1 + 1 );
			if ( c2 == std::string_view::npos ) return std::nullopt;
			int ln = 0;
			auto lnStr = sv.substr( c1 + 1, c2 - c1 - 1 );
			auto [ptr, ec] = std::from_chars( lnStr.data(), lnStr.data() + lnStr.size(), ln );
			if ( ec != std::errc() || ptr != lnStr.data() + lnStr.size() ) return std::nullopt;
			std::string_view after = sv.substr( c2 + 1 );
			size_t c3 = after.find( ':' );
			if ( c3 != std::string_view::npos ) {
				int col = 0;
				auto colStr = after.substr( 0, c3 );
				auto [p2, ec2] = std::from_chars( colStr.data(), colStr.data() + colStr.size(), col );
				if ( ec2 == std::errc() && p2 == colStr.data() + colStr.size() ) {
					return Place{ std::string( file ), ln, trim( after.substr( c3 + 1 ) ) };
				}
			}
			return Place{ std::string( file ), ln, trim( after ) };
		};

		size_t pos = 0;
		while ( pos <= log.size() ) {
			size_t nl = log.find( '\n', pos );
			std::string_view raw = ( nl == std::string_view::npos ) ? log.substr( pos ) : log.substr( pos, nl - pos );
			if ( !raw.empty() && raw.back() == '\r' ) raw.remove_suffix( 1 );
			std::string line = trim( raw );
			if ( nl == std::string_view::npos ) pos = log.size() + 1;
			else pos = nl + 1;
			if ( line.empty() ) continue;

			std::optional<Place> setting;
			size_t from = 0;
			while ( !setting ) {
				size_t open = line.find( '[', from );
				if ( open == std::string::npos ) break;
				size_t close = line.find( "] ", open + 1 );
				if ( close == std::string::npos ) break;
				auto pl = parsePlace( std::string_view( line ).substr( close + 2 ) );
				if ( pl && endsWith( pl->file, ".json" ) ) setting = std::move( pl );
				from = close + 2;
			}

			size_t errMark = line.find( ": error: " );
			size_t errMarkLen = 9;
			if ( errMark == std::string::npos ) {
				errMark = line.find( ": fatal error: " );
				errMarkLen = 15;
			}
			std::optional<Place> srcPlace;
			if ( errMark != std::string::npos ) {
				std::string_view before = std::string_view( line ).substr( 0, errMark );
				size_t sp = before.rfind( ' ' );
				std::string tok( sp == std::string_view::npos ? before : before.substr( sp + 1 ) );
				srcPlace = parsePlace( tok + ": " );
			}

			if ( setting ) {
				std::optional<std::string> key;
				size_t ks = setting->rest.find( "key '" );
				if ( ks != std::string::npos ) {
					size_t ke = setting->rest.find( '\'', ks + 5 );
					if ( ke != std::string::npos ) key = setting->rest.substr( ks + 5, ke - ( ks + 5 ) );
				}
				std::string msg = setting->rest;
				if ( key ) {
					std::string pref = "key '" + *key + "': ";
					if ( startsWith( msg, pref ) ) msg = msg.substr( pref.size() );
				}
				add( JobProblem{ "setting", relative( setting->file ), setting->line, key, msg } );
			} else if ( errMark != std::string::npos && srcPlace ) {
				add( JobProblem{ "source", relative( srcPlace->file ), srcPlace->line, std::nullopt, line.substr( errMark + errMarkLen ) } );
			} else if ( startsWith( line, "Saint Orra build rejected \xE2\x80\x94 " ) || startsWith( line, "Saint Orra package failed: " ) ) {
				size_t plen = startsWith( line, "Saint Orra build rejected \xE2\x80\x94 " )
					? std::strlen( "Saint Orra build rejected \xE2\x80\x94 " )
					: std::strlen( "Saint Orra package failed: " );
				std::string reason = line.substr( plen );
				std::string file;
				size_t ins = reason.find( "input " );
				if ( ins != std::string::npos ) {
					size_t ch = reason.find( " changed", ins + 6 );
					if ( ch != std::string::npos ) file = reason.substr( ins + 6, ch - ( ins + 6 ) );
				}
				bool again = endsWith( reason, ", retry" ) ||
							 reason.find( "changed during" ) != std::string::npos ||
							 reason.find( "Unstable build inputs" ) != std::string::npos;
				if ( endsWith( reason, ", retry" ) ) reason.resize( reason.size() - 7 );
				add( JobProblem{ again ? "changed" : "other", relative( file ), std::nullopt, std::nullopt, reason.substr( 0, 400 ) } );
			} else if ( startsWith( line, "ValueError: " ) && line.find( "changed during" ) != std::string::npos ) {
				add( JobProblem{ "changed", "", std::nullopt, std::nullopt, line.substr( 12, 400 ) } );
			} else if ( ( startsWith( line, "OrraDag " ) || startsWith( line, "build failed: " ) ||
						  startsWith( line, "validate failed: " ) || startsWith( line, "orra-dag config error" ) ||
						  startsWith( line, "shaders failed: " ) || startsWith( line, "cook failed: " ) ||
						  startsWith( line, "bake failed: " ) ) && line.find( '[' ) != std::string::npos ) {
				add( JobProblem{ "other", "", std::nullopt, std::nullopt, line.substr( 0, 400 ) } );
			} else if ( startsWith( line, "make: ***" ) || startsWith( line, "make[" ) ) {
				add( JobProblem{ "other", "", std::nullopt, std::nullopt, line }, true );
			} else if ( startsWith( line, "ModuleNotFoundError:" ) || startsWith( line, "FileNotFoundError:" ) ||
						startsWith( line, "RuntimeError:" ) || startsWith( line, "ValueError:" ) ||
						startsWith( line, "AssertionError" ) || startsWith( line, "SystemExit:" ) ||
						startsWith( line, "Refus" ) || startsWith( line, "ld: " ) ||
						startsWith( line, "Undefined symbols" ) || startsWith( line, "Assertion failed:" ) ||
						startsWith( line, "libc++abi: " ) || line.find( ": CHECK FAILED" ) != std::string::npos ||
						line.find( "Fatal error:" ) != std::string::npos ) {
				add( JobProblem{ "other", "", std::nullopt, std::nullopt, line.substr( 0, 400 ) } );
			} else if ( startsWith( line, "Saint Orra: " ) ) {
				add( JobProblem{ "other", "", std::nullopt, std::nullopt, line.substr( 12, 400 ) }, true );
			}
		}
		if ( !causes.empty() ) return causes;
		if ( echoes.size() > 3 ) echoes.erase( echoes.begin(), echoes.end() - 3 );
		return echoes;
	}
};

class JobStore {
	const Workspace& workspace_;

	static std::pair<std::string, std::string> logEdges( const std::string& path ) {
		std::ifstream ifs( path, std::ios::binary );
		if ( !ifs ) return { "", "" };
		char headBuf[1200];
		ifs.read( headBuf, sizeof( headBuf ) );
		std::string head( headBuf, static_cast<size_t>( ifs.gcount() ) );
		ifs.clear();
		ifs.seekg( 0, std::ios::end );
		std::streamoff sz = ifs.tellg();
		if ( sz <= 1200 ) return { head, head };
		ifs.seekg( sz - 300, std::ios::beg );
		char endBuf[300];
		ifs.read( endBuf, sizeof( endBuf ) );
		return { std::move( head ), std::string( endBuf, static_cast<size_t>( ifs.gcount() ) ) };
	}

	static std::optional<double> parseMarker( const std::string& prefix, const std::string& log ) {
		size_t pos = log.find( prefix );
		if ( pos == std::string::npos ) return std::nullopt;
		pos += prefix.size();
		size_t end = pos;
		while ( end < log.size() && std::isdigit( static_cast<unsigned char>( log[end] ) ) ) ++end;
		if ( end == pos ) return std::nullopt;
		return std::strtod( log.substr( pos, end - pos ).c_str(), nullptr );
	}

	static pid_t spawnDetached( const std::vector<std::string>& args,
								const std::map<std::string, std::string>& env,
								const std::string& logPath ) {
		posix_spawnattr_t attr;
		posix_spawnattr_init( &attr );
		posix_spawnattr_setflags( &attr, static_cast<short>( POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT ) );
		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init( &actions );
		posix_spawn_file_actions_addopen( &actions, 0, "/dev/null", O_RDONLY, 0 );
		posix_spawn_file_actions_addopen( &actions, 1, logPath.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644 );
		posix_spawn_file_actions_adddup2( &actions, 1, 2 );

		std::vector<std::string> argvStorage = args;
		std::vector<char*> argv;
		argv.reserve( argvStorage.size() + 1 );
		for ( auto& s : argvStorage ) argv.push_back( s.data() );
		argv.push_back( nullptr );

		std::vector<std::string> envStorage;
		envStorage.reserve( env.size() );
		for ( const auto& [k, v] : env ) envStorage.push_back( k + "=" + v );
		std::vector<char*> envp;
		envp.reserve( envStorage.size() + 1 );
		for ( auto& s : envStorage ) envp.push_back( s.data() );
		envp.push_back( nullptr );

		pid_t pid = 0;
		int rc = ::posix_spawn( &pid, args[0].c_str(), &actions, &attr, argv.data(), envp.data() );
		posix_spawn_file_actions_destroy( &actions );
		posix_spawnattr_destroy( &attr );
		if ( rc != 0 ) {
			throw std::runtime_error( std::string( "could not start the job: " ) + std::strerror( rc ) );
		}
		return pid;
	}

	void prune( size_t keep ) const {
		auto all = jobs();
		size_t finishedSeen = 0;
		std::error_code ec;
		for ( const auto& j : all ) {
			if ( !j.isFinished() ) continue;
			if ( ++finishedSeen > keep ) std::filesystem::remove_all( j.directory, ec );
		}
	}

public:
	explicit JobStore( const Workspace& ws ) : workspace_( ws ) {}

	Job start( const std::string& kind, const std::string& title, const std::string& script,
			   const std::map<std::string, std::string>& envOverrides = {},
			   const std::string& jobClass = "exclusive" ) const {
		if ( jobClass != "exclusive" && jobClass != "shared" ) {
			throw std::runtime_error( "A job is exclusive or shared, not " + jobClass );
		}
		namespace fs = std::filesystem;
		std::error_code ec;
		fs::create_directories( workspace_.jobsDirectory(), ec );

		int lockFd = -1;
		struct FdCloser {
			int& fd;
			~FdCloser() { if ( fd >= 0 ) ::close( fd ); }
		} closer{ lockFd };

		if ( kind == "launch" ) {
			std::string lockPath = workspace_.jobsDirectory() + "/launch.lock";
			lockFd = ::open( lockPath.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600 );
			if ( lockFd < 0 || ::flock( lockFd, LOCK_EX ) != 0 ) {
				throw std::runtime_error( "Could not reserve the game session" );
			}
			if ( auto existing = active( "launch" ) ) return *existing;
			if ( RemoteClient::listens( workspace_.socketPath() ) ) {
				throw std::runtime_error(
					"A game is already open, though it is not answering just now, so nothing was started. "
					"It may be loading or waiting for a device; try again in a minute." );
			}
		}

		uint32_t ts = static_cast<uint32_t>( static_cast<uint64_t>( unixSecondsNow() ) & 0xFFFFFFFFu );
		std::random_device rd;
		uint16_t rnd = static_cast<uint16_t>( rd() & 0xFFFFu );
		char hexBuf[32];
		std::snprintf( hexBuf, sizeof( hexBuf ), "%x%x", ts, static_cast<unsigned>( rnd ) );
		std::string id = kind + "-" + hexBuf;
		std::string dir = workspace_.jobsDirectory() + "/" + id;
		fs::create_directories( dir, ec );

		std::string runSh =
			"#!/bin/bash\n"
			"cd " + shellQuote( workspace_.root() ) + " || exit 2\n"
			"echo \"[job] started $(date +%s)\"\n" +
			script + "\n";
		std::string wrapSh =
			"#!/bin/bash\n"
			"cd " + shellQuote( workspace_.root() ) + " || exit 2\n"
			"echo \"[job] queued $(date +%s)\"\n"
			"Tools/orra lock --class " + jobClass + " -- /bin/bash " + shellQuote( dir + "/run.sh" ) + "\n"
			"code=$?\n"
			"echo \"[job] exit $code $(date +%s)\"\n"
			"echo $code > " + shellQuote( dir + "/exit.tmp" ) + " && mv " +
			shellQuote( dir + "/exit.tmp" ) + " " + shellQuote( dir + "/exit" ) + "\n";

		if ( !writeFileAtomic( dir + "/run.sh", runSh ) || !writeFileAtomic( dir + "/wrap.sh", wrapSh ) ) {
			throw std::runtime_error( "Could not write job scripts in " + dir );
		}

		auto env = Shell::currentEnvironment();
		if ( kind == "launch" ) env.erase( "ORRA_STUDIO" );
		for ( const auto& [k, v] : envOverrides ) env[k] = v;
		env.erase( "ORRA_JOB_FD" );
		env.erase( "ORRA_JOB_CLASS" );
		env.erase( "ORRA_COMPILE_HELD" );

		pid_t pid = spawnDetached( { "/bin/bash", dir + "/wrap.sh" }, env, dir + "/log.txt" );
		double created = unixSecondsNow();
		Json record = Json::pairs( {
			{ "id", id },
			{ "kind", kind },
			{ "title", title },
			{ "createdAt", Json::number( created ) },
			{ "pid", Json::integer( pid ) },
		} );
		(void)writeFileAtomic( dir + "/job.json", record.serialize() );
		prune( 40 );

		Job j;
		j.id = id;
		j.kind = kind;
		j.title = title;
		j.createdAt = created;
		j.directory = dir;
		j.pid = pid;
		j.state = Job::State::Queued;
		return j;
	}

	[[nodiscard]] std::optional<Job> job( const std::string& id ) const {
		if ( id.empty() || id.find( '/' ) != std::string::npos || id.find( ".." ) != std::string::npos ) {
			return std::nullopt;
		}
		std::string dir = workspace_.jobsDirectory() + "/" + id;
		auto txt = readTextFile( dir + "/job.json" );
		if ( !txt ) return std::nullopt;
		auto rec = Json::tryParse( *txt );
		if ( !rec || !rec->isObject() ) return std::nullopt;

		Job j;
		j.id = id;
		j.kind = ( *rec )["kind"].stringValue().value_or( "job" );
		j.title = ( *rec )["title"].stringValue().value_or( id );
		j.createdAt = ( *rec )["createdAt"].doubleValue().value_or( 0.0 );
		j.directory = dir;
		j.pid = static_cast<pid_t>( ( *rec )["pid"].intValue().value_or( 0 ) );

		auto [head, end] = logEdges( j.logPath() );
		j.startedAt = parseMarker( "[job] started ", head );
		std::error_code ec;
		bool hasCancelled = std::filesystem::exists( dir + "/cancelled", ec );

		if ( auto exitTxt = readTextFile( dir + "/exit" ) ) {
			auto trimmed = trim( *exitTxt );
			int code = 0;
			auto [ptr, perr] = std::from_chars( trimmed.data(), trimmed.data() + trimmed.size(), code );
			if ( perr == std::errc() && ptr == trimmed.data() + trimmed.size() ) {
				j.exitCode = code;
				j.finishedAt = parseMarker( "[job] exit " + std::to_string( code ) + " ", end );
				j.state = hasCancelled ? Job::State::Cancelled : ( code == 0 ? Job::State::Succeeded : Job::State::Failed );
				return j;
			}
		}
		if ( j.pid > 0 && ( ::kill( j.pid, 0 ) == 0 || errno == EPERM ) ) {
			j.state = j.startedAt.has_value() ? Job::State::Running : Job::State::Queued;
		} else {
			j.state = hasCancelled ? Job::State::Cancelled : Job::State::Failed;
		}
		return j;
	}

	[[nodiscard]] std::vector<Job> jobs() const {
		namespace fs = std::filesystem;
		std::vector<Job> out;
		std::error_code ec;
		if ( !fs::is_directory( workspace_.jobsDirectory(), ec ) ) return out;
		for ( const auto& entry : fs::directory_iterator( workspace_.jobsDirectory(), ec ) ) {
			if ( ec ) break;
			if ( auto j = job( entry.path().filename().string() ) ) out.push_back( std::move( *j ) );
		}
		std::sort( out.begin(), out.end(), []( const Job& a, const Job& b ) { return a.createdAt > b.createdAt; } );
		return out;
	}

	[[nodiscard]] std::optional<Job> active( const std::string& kind ) const {
		for ( const auto& j : jobs() ) {
			if ( j.kind == kind && !j.isFinished() ) return j;
		}
		return std::nullopt;
	}

	[[nodiscard]] std::string tail( const std::string& id, size_t maxBytes = 4000 ) const {
		auto j = job( id );
		if ( !j ) return "";
		std::ifstream ifs( j->logPath(), std::ios::binary );
		if ( !ifs ) return "";
		ifs.seekg( 0, std::ios::end );
		std::streamoff sz = ifs.tellg();
		if ( sz <= 0 ) return "";
		size_t start = ( static_cast<size_t>( sz ) > maxBytes ) ? ( static_cast<size_t>( sz ) - maxBytes ) : 0;
		ifs.seekg( static_cast<std::streamoff>( start ), std::ios::beg );
		std::string buf( static_cast<size_t>( sz ) - start, '\0' );
		ifs.read( buf.data(), static_cast<std::streamsize>( buf.size() ) );
		if ( start > 0 ) {
			size_t nl = buf.find( '\n' );
			if ( nl != std::string::npos ) buf.erase( 0, nl + 1 );
		}
		return buf;
	}

	bool cancel( const std::string& id ) const {
		auto j = job( id );
		if ( !j || j->isFinished() || j->pid <= 1 ) return false;
		(void)writeFileAtomic( j->directory + "/cancelled", "" );
		::kill( -j->pid, SIGTERM );
		return true;
	}
};

// ============================================================================
// Usage, Systems, Presets & Settings Catalogs (100% parity with OrraKit)
// ============================================================================
struct GameUsage {
	std::set<std::string> configs;
	int sessions = 0;

	[[nodiscard]] std::optional<bool> reads( const std::optional<std::string>& config ) const {
		if ( sessions <= 0 || !config ) return std::nullopt;
		return configs.count( *config ) > 0;
	}
};

struct UsageCatalog {
	static GameUsage read( const Workspace& ws, int maxSessions = 40 ) {
		namespace fs = std::filesystem;
		std::string dir = ws.path( "Saved/OrraMetal/Shots" );
		std::error_code ec;
		if ( !fs::is_directory( dir, ec ) ) return {};
		std::vector<std::pair<double, std::string>> dated;
		for ( const auto& entry : fs::directory_iterator( dir, ec ) ) {
			if ( ec ) break;
			std::string p = entry.path().string();
			if ( !endsWith( p, ".json" ) ) continue;
			dated.emplace_back( fileMtimeSeconds( p ).value_or( 0.0 ), std::move( p ) );
		}
		std::sort( dated.begin(), dated.end(), []( const auto& a, const auto& b ) { return a.first > b.first; } );
		GameUsage out;
		size_t limit = std::min( dated.size(), static_cast<size_t>( maxSessions * 2 ) );
		for ( size_t i = 0; i < limit && out.sessions < maxSessions; ++i ) {
			auto txt = readTextFile( dated[i].second );
			if ( !txt ) continue;
			auto j = Json::tryParse( *txt );
			if ( !j ) continue;
			const auto* assets = ( *j )["assets"].objectPtr();
			if ( !assets ) continue;
			bool any = false;
			for ( const auto& m : assets->members() ) {
				size_t hash = m.key.find( '#' );
				std::string p = ( hash == std::string::npos ) ? m.key : m.key.substr( 0, hash );
				if ( endsWith( p, "_config.json" ) && p.find( "/Config/" ) != std::string::npos ) {
					out.configs.insert( std::move( p ) );
					any = true;
				}
			}
			if ( any ) ++out.sessions;
		}
		return out;
	}

	static std::unordered_set<std::string> shaders( const Workspace& ws ) {
		std::unordered_set<std::string> out;
		auto txt = readTextFile( ws.path( "OrraMetal/Makefile" ) );
		if ( !txt ) return out;
		std::string joined;
		joined.reserve( txt->size() );
		for ( size_t i = 0; i < txt->size(); ++i ) {
			if ( ( *txt )[i] == '\\' && i + 1 < txt->size() && ( *txt )[i + 1] == '\n' ) {
				joined.push_back( ' ' );
				++i;
			} else {
				joined.push_back( ( *txt )[i] );
			}
		}
		namespace fs = std::filesystem;
		for ( const auto& line : splitChar( joined, '\n' ) ) {
			if ( line.empty() || line[0] == '\t' ) continue;
			size_t colon = line.find( ':' );
			if ( colon == std::string::npos ) continue;
			if ( line.substr( 0, colon ).find( ".metallib" ) == std::string::npos ) continue;
			std::string rest = line.substr( colon + 1 );
			size_t open = 0;
			while ( ( open = rest.find( "$(wildcard " ) ) != std::string::npos ) {
				size_t close = rest.find( ')', open );
				if ( close == std::string::npos ) break;
				std::string pattern = rest.substr( open + 11, close - ( open + 11 ) );
				fs::path pat( pattern );
				std::string dir = pat.parent_path().string();
				std::string ext = pat.extension().string();
				std::error_code ec;
				if ( fs::is_directory( ws.path( dir ), ec ) ) {
					for ( const auto& entry : fs::directory_iterator( ws.path( dir ), ec ) ) {
						std::string fn = entry.path().filename().string();
						if ( !ext.empty() && endsWith( fn, ext ) ) out.insert( dir + "/" + fn );
					}
				}
				rest.erase( open, close - open + 1 );
			}
			for ( const auto& tok : splitChar( rest, ' ' ) ) {
				if ( startsWith( tok, "OrraMetal/" ) ) out.insert( tok );
			}
		}
		return out;
	}
};

struct SystemModule {
	std::string path;
	std::string layer;
	std::string directory;
	std::string name;
	std::vector<std::string> files;
	int lines = 0;
	std::string purpose;
	std::optional<std::string> config;
	std::vector<std::string> tests;
	bool live = false;
	bool read = false;
};

struct SystemsCatalog {
	static std::string snake( std::string_view name ) {
		std::string out;
		out.reserve( name.size() + 4 );
		for ( size_t i = 0; i < name.size(); ++i ) {
			unsigned char c = static_cast<unsigned char>( name[i] );
			if ( std::isupper( c ) && i > 0 ) {
				unsigned char before = static_cast<unsigned char>( name[i - 1] );
				unsigned char after = ( i + 1 < name.size() ) ? static_cast<unsigned char>( name[i + 1] ) : ' ';
				if ( std::islower( before ) || std::isdigit( before ) || ( std::isupper( before ) && std::islower( after ) ) ) {
					out.push_back( '_' );
				}
			}
			out.push_back( static_cast<char>( std::tolower( c ) ) );
		}
		return out;
	}

	static std::string purposeOf( std::string_view text ) {
		std::vector<std::string> title;
		std::vector<std::string> rest;
		bool collecting = false;
		bool inBlock = false;
		bool pastTitle = false;
		bool listed = false;

		auto isBannerChars = []( std::string_view s ) {
			for ( char c : s ) {
				if ( std::string_view( "=-*/#~" ).find( c ) == std::string_view::npos ) return false;
			}
			return true;
		};
		auto add = [&]( std::string_view raw ) {
			std::string line = trim( raw );
			if ( line.empty() ) {
				if ( !title.empty() ) pastTitle = true;
			} else if ( !isBannerChars( line ) ) {
				bool bullet = startsWith( line, "- " ) || startsWith( line, "* " ) ||
							  startsWith( line, "\xE2\x80\xA2 " ) || startsWith( line, "\xC2\xB7 " ) ||
							  ( line.size() >= 3 && std::isdigit( static_cast<unsigned char>( line[0] ) ) && line[1] == '.' && line[2] == ' ' );
				if ( bullet || listed ) listed = true;
				else if ( line.back() == ':' ) listed = true;
				else if ( pastTitle ) rest.push_back( std::move( line ) );
				else title.push_back( std::move( line ) );
			}
		};
		auto join = []( const std::vector<std::string>& v ) {
			std::string s;
			for ( size_t i = 0; i < v.size(); ++i ) {
				if ( i > 0 ) s.push_back( ' ' );
				s += v[i];
			}
			return s;
		};
		auto finished = [&]() -> std::optional<std::string> {
			std::vector<std::string> both = title;
			both.insert( both.end(), rest.begin(), rest.end() );
			std::string all = join( both );
			if ( all.empty() || all.find( "Copyright" ) != std::string::npos || all.find( "SPDX-" ) != std::string::npos ||
				 startsWith( all, "NOLINT" ) || startsWith( all, "clang-format" ) ) {
				title.clear(); rest.clear(); pastTitle = false; listed = false;
				return std::nullopt;
			}
			std::string head = join( title );
			std::string tail = join( rest );
			if ( !tail.empty() ) {
				bool endsPunct = !head.empty() && std::string_view( ".:!?" ).find( head.back() ) != std::string_view::npos;
				head += endsPunct ? ( " " + tail ) : ( " \xE2\x80\x94 " + tail );
			}
			if ( head.size() > 240 ) {
				std::string cut = head.substr( 0, 240 );
				size_t sp = cut.rfind( ' ' );
				if ( sp != std::string::npos ) cut.resize( sp );
				head = cut + "\xE2\x80\xA6";
			}
			return head;
		};

		size_t pos = 0;
		int lineCount = 0;
		while ( pos <= text.size() && lineCount < 220 ) {
			size_t nl = text.find( '\n', pos );
			std::string_view raw = ( nl == std::string_view::npos ) ? text.substr( pos ) : text.substr( pos, nl - pos );
			if ( !raw.empty() && raw.back() == '\r' ) raw.remove_suffix( 1 );
			pos = ( nl == std::string_view::npos ) ? ( text.size() + 1 ) : ( nl + 1 );
			++lineCount;

			if ( inBlock ) {
				size_t end = raw.find( "*/" );
				if ( end != std::string_view::npos ) {
					add( raw.substr( 0, end ) );
					inBlock = false;
					collecting = false;
					if ( auto f = finished() ) return *f;
				} else {
					std::string l = trim( raw );
					if ( !l.empty() && l[0] == '*' ) l.erase( 0, 1 );
					add( l );
				}
			} else if ( startsWith( raw, "//" ) ) {
				collecting = true;
				size_t i = 0;
				while ( i < raw.size() && ( raw[i] == '/' || raw[i] == '!' || raw[i] == '<' ) ) ++i;
				add( raw.substr( i ) );
			} else if ( startsWith( raw, "/*" ) ) {
				collecting = true;
				size_t i = 2;
				while ( i < raw.size() && ( raw[i] == '*' || raw[i] == '!' ) ) ++i;
				std::string_view body = raw.substr( i );
				size_t end = body.find( "*/" );
				if ( end != std::string_view::npos ) {
					add( body.substr( 0, end ) );
					collecting = false;
					if ( auto f = finished() ) return *f;
				} else {
					add( body );
					inBlock = true;
				}
			} else if ( collecting ) {
				collecting = false;
				if ( auto f = finished() ) return *f;
			}
		}
		return finished().value_or( "" );
	}

	static std::unordered_set<std::string> compiledIn( const Workspace& ws ) {
		namespace fs = std::filesystem;
		std::unordered_set<std::string> out;
		auto built = fileMtimeSeconds( ws.gameBinary() );
		if ( !built ) return out;
		std::error_code ec;
		if ( !fs::is_directory( ws.outputDirectory(), ec ) ) return out;
		// Only the game's own objects say what is in the game. Tools built into the same folder, such as the
		// build engine's command line and the packager, read engine headers the game never does.
		std::unordered_set<std::string> gameObjects;
		if ( auto rules = readTextFile( ws.path( "OrraMetal/Makefile" ) ) ) {
			const std::string opening = "OBJECTS := $(addprefix $(OUT)/,";
			if ( size_t at = rules->find( opening ); at != std::string::npos ) {
				size_t from = at + opening.size();
				size_t to = rules->find( ')', from );
				if ( to != std::string::npos ) {
					for ( const auto& word : splitChar( rules->substr( from, to - from ), ' ' ) ) {
						auto name = trim( word );
						if ( endsWith( name, ".o" ) ) gameObjects.insert( name.substr( 0, name.size() - 2 ) + ".d" );
					}
				}
			}
		}
		for ( const auto& entry : fs::directory_iterator( ws.outputDirectory(), ec ) ) {
			if ( ec ) break;
			std::string fn = entry.path().filename().string();
			if ( !endsWith( fn, ".d" ) || startsWith( fn, "tests-" ) ) continue;
			if ( !gameObjects.empty() && gameObjects.count( fn ) == 0 ) continue;
			auto written = fileMtimeSeconds( entry.path().string() );
			if ( !written || *written > *built + 60.0 ) continue;
			auto txt = readTextFile( entry.path().string() );
			if ( !txt ) continue;
			std::string tok;
			for ( char c : *txt ) {
				if ( c == ' ' || c == '\n' || c == '\r' || c == '\\' || c == ':' || c == '\t' ) {
					if ( startsWith( tok, "OrraMetal/" ) ) out.insert( tok );
					tok.clear();
				} else {
					tok.push_back( c );
				}
			}
			if ( startsWith( tok, "OrraMetal/" ) ) out.insert( tok );
		}
		return out;
	}

	static std::unordered_map<std::string, std::vector<std::string>> testsByInclude( const Workspace& ws ) {
		namespace fs = std::filesystem;
		std::unordered_map<std::string, std::vector<std::string>> out;
		std::string base = ws.path( "OrraMetal/tests" );
		std::error_code ec;
		if ( !fs::is_directory( base, ec ) ) return out;
		std::vector<std::string> files;
		for ( const auto& entry : fs::directory_iterator( base, ec ) ) {
			std::string fn = entry.path().filename().string();
			if ( endsWith( fn, ".cpp" ) || endsWith( fn, ".mm" ) ) files.push_back( std::move( fn ) );
		}
		std::sort( files.begin(), files.end() );
		for ( const auto& fn : files ) {
			auto txt = readTextFile( base + "/" + fn );
			if ( !txt ) continue;
			std::string test = fn.substr( 0, fn.rfind( '.' ) );
			size_t pos = 0;
			for ( int ln = 0; ln < 200 && pos < txt->size(); ++ln ) {
				size_t nl = txt->find( '\n', pos );
				std::string_view line = ( nl == std::string::npos ) ? std::string_view( *txt ).substr( pos )
																	: std::string_view( *txt ).substr( pos, nl - pos );
				pos = ( nl == std::string::npos ) ? txt->size() : nl + 1;
				if ( startsWith( line, "#include \"" ) ) {
					size_t q = line.find( '"', 10 );
					if ( q != std::string_view::npos ) {
						std::string inc( line.substr( 10, q - 10 ) );
						if ( startsWith( inc, "Engine/" ) || startsWith( inc, "Game/" ) ) {
							out[inc].push_back( test );
						}
					}
				}
			}
		}
		return out;
	}

	static std::vector<SystemModule> scan( const Workspace& ws ) {
		namespace fs = std::filesystem;
		static const std::unordered_set<std::string> kSources = { "hpp", "h", "inl", "mm", "cpp", "metal" };
		auto extRank = []( const std::string& ext ) -> int {
			if ( ext == "hpp" ) return 0;
			if ( ext == "h" ) return 1;
			if ( ext == "mm" ) return 2;
			if ( ext == "cpp" ) return 3;
			if ( ext == "inl" ) return 4;
			if ( ext == "metal" ) return 5;
			return 9;
		};

		auto live = compiledIn( ws );
		for ( const auto& s : UsageCatalog::shaders( ws ) ) live.insert( s );
		auto usage = UsageCatalog::read( ws );
		auto tests = testsByInclude( ws );

		std::unordered_map<std::string, std::string> configsBySnake;
		for ( const auto& c : ws.configFiles() ) {
			configsBySnake[c.layer + "/" + c.module] = c.path;
		}

		struct FileInfo {
			std::string path;
			std::string ext;
			int lines;
			std::string purpose;
			std::vector<std::string> tests;
			bool live;
		};

		std::vector<SystemModule> out;
		for ( const char* layer : { "Engine", "Game" } ) {
			std::string base = ws.path( std::string( "OrraMetal/" ) + layer );
			std::error_code ec;
			if ( !fs::is_directory( base, ec ) ) continue;
			std::vector<std::string> order;
			std::unordered_map<std::string, std::vector<FileInfo>> grouped;

			for ( fs::recursive_directory_iterator it( base, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) ) continue;
				std::string rel = fs::relative( it->path(), base, ec ).generic_string();
				if ( ec ) continue;
				auto parts = splitChar( rel, '/' );
				if ( parts.empty() ) continue;
				if ( parts[0] == "Config" || parts[0] == "Compat" || parts[0] == "Docs" ) continue;
				if ( std::find( parts.begin(), parts.end(), "Generated" ) != parts.end() ) continue;
				std::string fn = parts.back();
				size_t dot = fn.rfind( '.' );
				if ( dot == std::string::npos ) continue;
				std::string ext = fn.substr( dot + 1 );
				if ( kSources.count( ext ) == 0 ) continue;
				auto txt = readTextFile( it->path().string() );
				if ( !txt ) continue;
				std::string key = rel.substr( 0, rel.size() - ext.size() - 1 );
				if ( grouped.find( key ) == grouped.end() ) order.push_back( key );
				int lineCnt = static_cast<int>( std::count( txt->begin(), txt->end(), '\n' ) );
				std::string fullRel = std::string( "OrraMetal/" ) + layer + "/" + rel;
				std::string incKey = std::string( layer ) + "/" + rel;
				auto tit = tests.find( incKey );
				grouped[key].push_back( FileInfo{
					fullRel,
					ext,
					lineCnt,
					purposeOf( *txt ),
					tit != tests.end() ? tit->second : std::vector<std::string>{},
					live.count( fullRel ) > 0,
				} );
			}

			for ( const auto& key : order ) {
				auto& files = grouped[key];
				std::sort( files.begin(), files.end(), [&]( const FileInfo& a, const FileInfo& b ) {
					return extRank( a.ext ) < extRank( b.ext );
				} );
				if ( files.empty() ) continue;
				size_t sl = key.rfind( '/' );
				std::string dir = ( sl == std::string::npos ) ? "" : key.substr( 0, sl );
				std::string name = ( sl == std::string::npos ) ? key : key.substr( sl + 1 );
				std::string cfgKey = std::string( layer ) + "/" + ( dir.empty() ? "" : dir + "/" ) + snake( name );
				std::optional<std::string> cfg;
				if ( auto cit = configsBySnake.find( cfgKey ); cit != configsBySnake.end() ) cfg = cit->second;

				SystemModule m;
				m.path = files.front().path;
				m.layer = layer;
				m.directory = dir;
				m.name = name;
				std::unordered_set<std::string> seenTests;
				for ( const auto& f : files ) {
					m.files.push_back( f.path );
					m.lines += f.lines;
					if ( m.purpose.empty() && !f.purpose.empty() ) m.purpose = f.purpose;
					if ( f.live ) m.live = true;
					for ( const auto& t : f.tests ) {
						if ( seenTests.insert( t ).second ) m.tests.push_back( t );
					}
				}
				m.config = cfg;
				m.read = usage.reads( cfg ).value_or( false );
				out.push_back( std::move( m ) );
			}
		}
		std::sort( out.begin(), out.end(), []( const SystemModule& a, const SystemModule& b ) {
			return std::tie( a.layer, a.directory, a.name ) < std::tie( b.layer, b.directory, b.name );
		} );
		return out;
	}
};

// ============================================================================
// Settings Rules, Presets & ProjectSettings (100% parity with OrraKit/Settings)
// ============================================================================
struct SettingRule {
	enum class Kind { Real, Whole, Toggle, Text, Vector, List };
	Kind kind = Kind::Real;
	std::optional<double> least;
	std::optional<double> most;

	bool operator==( const SettingRule& o ) const noexcept {
		return kind == o.kind && least == o.least && most == o.most;
	}
	bool operator!=( const SettingRule& o ) const noexcept { return !( *this == o ); }
};

struct SettingsCatalog {
	static std::vector<std::string> splitCallArgs( std::string_view source, size_t start ) {
		std::vector<std::string> out;
		int depth = 0;
		std::string cur;
		bool quoted = false;
		int steps = 0;
		for ( size_t i = start; i < source.size() && steps < 600; ++i, ++steps ) {
			char c = source[i];
			if ( quoted ) {
				cur.push_back( c );
				if ( c == '"' ) quoted = false;
			} else if ( c == '"' ) {
				quoted = true;
				cur.push_back( c );
			} else if ( c == '(' || c == '{' || c == '[' ) {
				++depth;
				cur.push_back( c );
			} else if ( c == ')' || c == '}' || c == ']' ) {
				if ( depth == 0 ) {
					if ( c == ')' ) {
						out.push_back( trim( cur ) );
						return out;
					}
				} else {
					--depth;
				}
				cur.push_back( c );
			} else if ( c == ',' && depth == 0 ) {
				out.push_back( trim( cur ) );
				cur.clear();
			} else {
				cur.push_back( c );
			}
		}
		return {};
	}

	static std::optional<double> parseNumberExpr( std::string_view text ) {
		if ( size_t sh = text.find( "<<" ); sh != std::string_view::npos && text.find( "<<", sh + 2 ) == std::string_view::npos ) {
			auto a = parseNumberExpr( text.substr( 0, sh ) );
			auto b = parseNumberExpr( text.substr( sh + 2 ) );
			if ( a && b ) return *a * std::pow( 2.0, *b );
		}
		if ( size_t mul = text.find( '*' ); mul != std::string_view::npos && text.find( '*', mul + 1 ) == std::string_view::npos ) {
			auto a = parseNumberExpr( text.substr( 0, mul ) );
			auto b = parseNumberExpr( text.substr( mul + 1 ) );
			if ( a && b ) return *a * *b;
		}
		std::string lit;
		for ( char c : trim( text ) ) {
			if ( c != '\'' ) lit.push_back( c );
		}
		while ( lit.size() > 1 && std::string_view( "fFuUlL" ).find( lit.back() ) != std::string_view::npos &&
				!( lit.size() >= 2 && lit[0] == '0' && ( lit[1] == 'x' || lit[1] == 'X' ) ) ) {
			lit.pop_back();
		}
		if ( !lit.empty() && lit.back() == '.' ) lit.push_back( '0' );
		if ( lit.empty() ) return std::nullopt;
		for ( unsigned char c : lit ) {
			if ( !( std::isdigit( c ) || c == '+' || c == '-' || c == '.' || c == 'e' || c == 'E' ) ) return std::nullopt;
		}
		char* end = nullptr;
		double val = std::strtod( lit.c_str(), &end );
		if ( end != lit.c_str() + lit.size() || !std::isfinite( val ) ) return std::nullopt;
		return val;
	}

	static std::unordered_map<std::string, SettingRule> rules( std::string_view source ) {
		static const std::vector<std::pair<std::string_view, SettingRule::Kind>> kKinds = {
			{ "PowerOfTwoUint", SettingRule::Kind::Whole }, { "FloatArray", SettingRule::Kind::List },
			{ "FloatVector", SettingRule::Kind::List }, { "IntVector", SettingRule::Kind::List },
			{ "StringVector", SettingRule::Kind::List }, { "Array", SettingRule::Kind::List },
			{ "Vec3", SettingRule::Kind::Vector }, { "Float", SettingRule::Kind::Real },
			{ "Double", SettingRule::Kind::Real }, { "Int", SettingRule::Kind::Whole },
			{ "Uint", SettingRule::Kind::Whole }, { "Size", SettingRule::Kind::Whole },
			{ "Bool", SettingRule::Kind::Toggle }, { "String", SettingRule::Kind::Text },
		};
		std::unordered_map<std::string, SettingRule> out;
		std::unordered_set<std::string> clashed;
		size_t pos = 0;
		while ( ( pos = source.find( "require", pos ) ) != std::string_view::npos ) {
			pos += 7;
			std::string_view rest = source.substr( pos );
			const std::pair<std::string_view, SettingRule::Kind>* matched = nullptr;
			for ( const auto& entry : kKinds ) {
				if ( startsWith( rest, entry.first ) ) { matched = &entry; break; }
			}
			if ( !matched ) continue;
			size_t afterPref = pos + matched->first.size();
			size_t cur = afterPref;
			while ( cur < source.size() ) {
				unsigned char c = static_cast<unsigned char>( source[cur] );
				if ( std::isalnum( c ) || c == '<' || c == '>' || c == ':' || c == '_' ) ++cur;
				else break;
			}
			std::string_view suffix = source.substr( afterPref, cur - afterPref );
			if ( cur >= source.size() || source[cur] != '(' ) continue;
			auto args = splitCallArgs( source, cur + 1 );
			if ( args.empty() || args[0].size() <= 2 || args[0].front() != '"' || args[0].back() != '"' ) continue;
			std::string key = args[0].substr( 1, args[0].size() - 2 );
			bool validKey = true;
			for ( unsigned char c : key ) {
				if ( !( std::isalnum( c ) || c == '_' ) ) { validKey = false; break; }
			}
			if ( !validKey ) continue;
			SettingRule rule{ matched->second, std::nullopt, std::nullopt };
			if ( rule.kind == SettingRule::Kind::Real || rule.kind == SettingRule::Kind::Whole || rule.kind == SettingRule::Kind::Vector ) {
				if ( args.size() > 1 ) rule.least = parseNumberExpr( args[1] );
				if ( args.size() > 2 ) rule.most = parseNumberExpr( args[2] );
				if ( !rule.least && ( matched->first.find( "Uint" ) != std::string_view::npos || matched->first == "Size" ) &&
					 ( suffix.find( "AtLeast" ) == std::string_view::npos || args.size() < 2 ) ) {
					rule.least = 0.0;
				}
			}
			if ( auto it = out.find( key ); it != out.end() ) {
				if ( it->second != rule ) {
					clashed.insert( key );
					it->second = SettingRule{ it->second.kind, std::nullopt, std::nullopt };
				}
			} else if ( clashed.count( key ) == 0 ) {
				out[key] = rule;
			}
		}
		return out;
	}

	static std::unordered_map<std::string, std::string> fixed( std::string_view source ) {
		std::unordered_map<std::string, std::string> out;
		size_t pos = 0;
		while ( pos < source.size() ) {
			size_t f1 = source.find( "= [&]( bool ", pos );
			size_t f2 = source.find( "= [&](bool ", pos );
			size_t found = std::min( f1, f2 );
			if ( found == std::string_view::npos ) break;
			size_t after = found + ( found == f1 ? 12 : 11 );
			pos = after;
			size_t nameEnd = found;
			while ( nameEnd > 0 && source[nameEnd - 1] == ' ' ) --nameEnd;
			size_t nameStart = nameEnd;
			while ( nameStart > 0 ) {
				unsigned char c = static_cast<unsigned char>( source[nameStart - 1] );
				if ( std::isalnum( c ) || c == '_' ) --nameStart;
				else break;
			}
			std::string name( source.substr( nameStart, nameEnd - nameStart ) );
			if ( name.empty() ) continue;
			size_t end = source.find( "};", after );
			if ( end == std::string_view::npos ) continue;
			std::string_view body = source.substr( after, end - after );
			if ( body.find( ".fail(" ) == std::string_view::npos ) continue;
			std::string reason;
			size_t q = 0;
			int quoteCount = 0;
			while ( ( q = body.find( '"', q ) ) != std::string_view::npos ) {
				size_t q2 = body.find( '"', q + 1 );
				if ( q2 == std::string_view::npos ) break;
				reason += body.substr( q + 1, q2 - q - 1 );
				++quoteCount;
				q = q2 + 1;
			}
			if ( quoteCount == 0 ) continue;
			size_t at = end + 2;
			while ( ( at = source.find( name, at ) ) != std::string_view::npos ) {
				size_t callEnd = at + name.size();
				bool okBefore = ( at == 0 );
				if ( !okBefore ) {
					unsigned char b = static_cast<unsigned char>( source[at - 1] );
					okBefore = !( std::isalnum( b ) || b == '_' || b == '.' );
				}
				if ( okBefore && callEnd < source.size() && source[callEnd] == '(' ) {
					auto args = splitCallArgs( source, callEnd + 1 );
					if ( args.size() == 2 && args[0].find( "==" ) != std::string::npos &&
						 args[1].size() >= 2 && args[1].front() == '"' && args[1].back() == '"' ) {
						out[args[1].substr( 1, args[1].size() - 2 )] = reason;
					}
				}
				at = callEnd;
			}
		}
		return out;
	}

	static std::vector<std::vector<std::string>> choices( std::string_view source ) {
		std::vector<std::vector<std::string>> out;
		std::string lastName;
		size_t lastEnd = 0;
		bool hasLast = false;
		size_t pos = 0;
		while ( ( pos = source.find( "== \"", pos ) ) != std::string_view::npos ) {
			size_t wordStart = pos + 4;
			size_t close = source.find( '"', wordStart );
			if ( close == std::string_view::npos ) break;
			std::string word( source.substr( wordStart, close - wordStart ) );
			size_t nameEnd = pos;
			while ( nameEnd > 0 && source[nameEnd - 1] == ' ' ) --nameEnd;
			size_t nameStart = nameEnd;
			while ( nameStart > 0 ) {
				unsigned char c = static_cast<unsigned char>( source[nameStart - 1] );
				if ( std::isalnum( c ) || c == '_' || c == '.' ) --nameStart;
				else break;
			}
			std::string name( source.substr( nameStart, nameEnd - nameStart ) );
			size_t nextPos = close + 1;
			if ( !name.empty() && !word.empty() && word.find( '\n' ) == std::string::npos ) {
				bool sameGroup = hasLast && lastName == name &&
								 source.substr( lastEnd, pos - lastEnd ).find( "require" ) == std::string_view::npos;
				if ( sameGroup && !out.empty() ) {
					auto& group = out.back();
					if ( std::find( group.begin(), group.end(), word ) == group.end() ) group.push_back( word );
				} else {
					out.push_back( { word } );
				}
				lastName = name;
				lastEnd = nextPos;
				hasLast = true;
			}
			pos = nextPos;
		}
		std::vector<std::vector<std::string>> filtered;
		for ( auto& g : out ) {
			if ( g.size() > 1 ) filtered.push_back( std::move( g ) );
		}
		return filtered;
	}
};

struct Preset {
	std::string id;
	std::string path;
	std::string manifest;
	std::optional<JsonObject> catalogOverrides;
	std::string category;
	std::string domain;
	std::string title;
	std::string summary;
	int layer = 0;
	std::vector<std::string> tags;
	std::vector<std::string> modules;
	JsonObject tradeoffs;

	[[nodiscard]] std::optional<std::string> refusal( const std::string& library ) const {
		if ( endsWith( path, ".json" ) ) return std::nullopt;
		std::string expected = library + "/" + id;
		if ( path == expected ) return std::nullopt;
		return "The game would not start: it looks for this preset in " + expected + ", and it is in " + path + ".";
	}
};

struct SettingOrigin {
	enum class Kind { Standard, Preset, Project } kind = Kind::Standard;
	std::string presetTitle;

	[[nodiscard]] std::string displayName() const {
		if ( kind == Kind::Project ) return "project";
		if ( kind == Kind::Preset ) return "preset: " + presetTitle;
		return "default";
	}
};

struct SettingOverlap {
	struct Claim {
		std::optional<std::string> preset;
		Json value;
	};
	std::string config;
	std::vector<std::string> path;
	std::vector<Claim> claims;

	[[nodiscard]] bool differs() const {
		for ( size_t i = 1; i < claims.size(); ++i ) {
			if ( claims[i].value != claims[0].value ) return true;
		}
		return false;
	}
};

class ProjectSettings {
public:
	static constexpr const char* kRoot = "OrraMetal/Game/Overrides";
	static constexpr const char* kSelection = "OrraMetal/Game/Config/Runtime/studio_profiles_config.json";
	static constexpr const char* kLibrary = "OrraMetal/Engine/Config/Core/preset_library_config.json";

private:
	const Workspace& workspace_;

	Json readObject( const std::string& relPath ) const {
		auto txt = readTextFile( workspace_.path( relPath ) );
		if ( !txt ) throw std::runtime_error( "Could not read config " + relPath );
		Json val = Json::parse( *txt );
		if ( !val.isObject() ) throw std::runtime_error( "Expected a config object in " + relPath );
		return val;
	}

	static std::vector<std::string> layers( const std::string& config, const std::string& dir ) {
		auto parts = splitChar( config, '/' );
		if ( parts.size() < 4 || parts[0] != "OrraMetal" || ( parts[1] != "Engine" && parts[1] != "Game" ) || parts[2] != "Config" ) {
			return {};
		}
		std::string mod;
		for ( size_t i = 3; i < parts.size(); ++i ) {
			if ( i > 3 ) mod.push_back( '/' );
			mod += parts[i];
		}
		return {
			dir + "/" + mod,
			dir + "/" + parts[1] + "/" + mod,
			dir + "/" + parts[1] + "/Config/" + mod,
		};
	}

	Json merged( const std::vector<std::string>& files, const Json& initial = Json::object() ) const {
		Json value = initial;
		std::error_code ec;
		for ( const auto& f : files ) {
			if ( std::filesystem::exists( workspace_.path( f ), ec ) ) {
				value = merge( value, readObject( f ) );
			}
		}
		return value;
	}

	static JsonObject setNested( JsonObject obj, const std::vector<std::string>& path, size_t idx, const Json& val ) {
		if ( idx >= path.size() ) return obj;
		if ( idx + 1 == path.size() ) {
			obj.set( path[idx], val );
		} else {
			JsonObject inner;
			if ( const auto* existing = obj.findPtr( path[idx] ); existing && existing->objectPtr() ) {
				inner = *existing->objectPtr();
			}
			obj.set( path[idx], Json::object( setNested( std::move( inner ), path, idx + 1, val ) ) );
		}
		return obj;
	}

	static JsonObject removeNested( JsonObject obj, const std::vector<std::string>& path, size_t idx ) {
		if ( idx >= path.size() ) return obj;
		if ( idx + 1 == path.size() ) {
			obj.erase( path[idx] );
		} else if ( const auto* existing = obj.findPtr( path[idx] ); existing && existing->objectPtr() ) {
			JsonObject left = removeNested( *existing->objectPtr(), path, idx + 1 );
			if ( left.empty() ) obj.erase( path[idx] );
			else obj.set( path[idx], Json::object( std::move( left ) ) );
		}
		return obj;
	}

	void pruneEmptyDirs( std::string dir ) const {
		namespace fs = std::filesystem;
		std::string top = workspace_.path( kRoot );
		std::error_code ec;
		while ( startsWith( dir, top ) && fs::is_directory( dir, ec ) && fs::is_empty( dir, ec ) ) {
			fs::remove( dir, ec );
			if ( dir == top ) break;
			dir = fs::path( dir ).parent_path().string();
		}
	}

public:
	explicit ProjectSettings( const Workspace& ws ) : workspace_( ws ) {}

	static Json merge( const Json& under, const Json& over ) {
		if ( !under.isObject() || !over.isObject() ) return over;
		JsonObject base = *under.objectPtr();
		for ( const auto& m : over.objectPtr()->members() ) {
			if ( const auto* existing = base.findPtr( m.key ); existing && existing->isObject() && m.value().isObject() ) {
				base.set( m.key, merge( *existing, m.value() ) );
			} else {
				base.set( m.key, m.value() );
			}
		}
		return Json::object( std::move( base ) );
	}

	static std::string moduleOf( const std::string& config ) {
		auto parts = splitChar( config, '/' );
		if ( parts.size() < 4 || parts[2] != "Config" ) return config;
		std::string out;
		for ( size_t i = 3; i < parts.size(); ++i ) {
			if ( i > 3 ) out.push_back( '/' );
			out += parts[i];
		}
		return out;
	}

	struct Leaf {
		std::vector<std::string> path;
		Json value;
	};

	static void collectLeaves( const Json& value, std::vector<std::string>& cur, std::vector<Leaf>& out ) {
		if ( const auto* obj = value.objectPtr() ) {
			for ( const auto& m : obj->members() ) {
				if ( cur.empty() && m.key == "schema_version" ) continue;
				cur.push_back( m.key );
				collectLeaves( m.value(), cur, out );
				cur.pop_back();
			}
		} else {
			out.push_back( Leaf{ cur, value } );
		}
	}

	static std::vector<Leaf> leaves( const Json& value ) {
		std::vector<Leaf> out;
		std::vector<std::string> cur;
		collectLeaves( value, cur, out );
		return out;
	}

	Json projectConfig( const std::string& config, bool includingLocal = true ) const {
		auto files = layers( config, kRoot );
		if ( !includingLocal && !files.empty() ) files.pop_back();
		return merged( files, readObject( config ) );
	}

	std::optional<std::string> presetRoot() const {
		try {
			Json lib = projectConfig( kLibrary );
			if ( auto dir = lib["default_presets_relative_dir"].stringValue() ) return "OrraMetal/" + *dir;
		} catch ( ... ) {}
		return std::nullopt;
	}

	std::vector<Preset> scanPresets() const {
		namespace fs = std::filesystem;
		std::vector<Preset> out;
		try {
			Json lib = projectConfig( kLibrary );
			auto dir = lib["default_presets_relative_dir"].stringValue();
			auto manifestName = lib["manifest_filename"].stringValue();
			auto maxDepth = lib["max_discovery_depth"].intValue();
			if ( !dir || !manifestName || !maxDepth ) return out;
			std::string root = "OrraMetal/" + *dir;
			std::string base = workspace_.path( root );
			std::error_code ec;
			if ( !fs::is_directory( base, ec ) ) return out;
			for ( fs::recursive_directory_iterator it( base, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) ) continue;
				std::string rel = fs::relative( it->path(), base, ec ).generic_string();
				if ( ec ) continue;
				auto parts = splitChar( rel, '/' );
				if ( parts.empty() ) continue;
				std::string fn = parts.back();
				bool isCat = endsWith( fn, ".preset_catalog.json" );
				bool hidden = false;
				for ( const auto& p : parts ) if ( !p.empty() && p[0] == '.' ) hidden = true;
				if ( hidden || ( fn != *manifestName && !isCat ) || static_cast<int64_t>( parts.size() ) - 1 > *maxDepth ) continue;
				std::string file = root + "/" + rel;
				auto txt = readTextFile( it->path().string() );
				if ( !txt ) continue;
				auto src = Json::tryParse( *txt );
				if ( !src ) continue;
				std::vector<Json> entries;
				if ( isCat ) {
					if ( const auto* arr = ( *src )["presets"].arrayPtr() ) entries = *arr;
				} else {
					entries.push_back( *src );
				}
				for ( const auto& manifest : entries ) {
					auto id = manifest["id"].stringValue();
					if ( !id ) continue;
					std::optional<JsonObject> patches;
					if ( isCat ) {
						const auto* ov = manifest["overrides"].objectPtr();
						if ( !ov ) continue;
						patches = *ov;
					}
					Preset p;
					p.id = *id;
					p.path = isCat ? file : fs::path( file ).parent_path().generic_string();
					p.manifest = file;
					p.catalogOverrides = patches;
					p.category = ( *src )["category"].stringValue().value_or( manifest["category"].stringValue().value_or( "" ) );
					p.domain = ( *src )["domain"].stringValue().value_or( manifest["domain"].stringValue().value_or( "" ) );
					size_t sl = p.id.rfind( '/' );
					p.title = manifest["title"].stringValue().value_or( sl == std::string::npos ? p.id : p.id.substr( sl + 1 ) );
					p.summary = manifest["summary"].stringValue().value_or( "" );
					p.layer = static_cast<int>( manifest["recommended_stack_layer"].intValue().value_or( 0 ) );
					if ( const auto* tArr = manifest["tags"].arrayPtr() ) {
						for ( const auto& t : *tArr ) if ( auto s = t.stringValue() ) p.tags.push_back( *s );
					}
					if ( patches ) {
						p.modules = patches->keys();
					} else if ( const auto* mArr = manifest["overridden_modules"].arrayPtr() ) {
						for ( const auto& m : *mArr ) if ( auto s = m.stringValue() ) p.modules.push_back( *s );
					}
					if ( const auto* tr = manifest["tradeoffs"].objectPtr() ) p.tradeoffs = *tr;
					out.push_back( std::move( p ) );
				}
			}
		} catch ( ... ) {}
		std::sort( out.begin(), out.end(), []( const Preset& a, const Preset& b ) {
			return std::tie( a.category, a.domain, a.title ) < std::tie( b.category, b.domain, b.title );
		} );
		return out;
	}

	void validateStack( const std::vector<std::string>& ids ) const {
		Json lib = projectConfig( kLibrary );
		auto limit = lib["max_stack_depth"].intValue();
		if ( !limit || static_cast<int64_t>( ids.size() ) > *limit ) {
			throw std::runtime_error( "Preset selection exceeds the engine stack limit" );
		}
		std::unordered_set<std::string> seen;
		for ( const auto& id : ids ) {
			auto parts = splitChar( id, '/', false );
			bool bad = id.empty() || !seen.insert( id ).second;
			for ( const auto& p : parts ) {
				if ( p.empty() || p == "." || p == ".." ) bad = true;
			}
			if ( bad ) throw std::runtime_error( "Invalid or repeated preset ID " + id );
		}
	}

	std::vector<std::string> readStack( bool includingLocal = true ) const {
		Json file = projectConfig( kSelection, includingLocal );
		const auto* items = file["presets"].arrayPtr();
		if ( file["schema_version"].intValue().value_or( 0 ) != 1 || !items ) {
			throw std::runtime_error( std::string( "Expected an ordered list of preset IDs in " ) + kSelection );
		}
		std::vector<std::string> ids;
		for ( const auto& it : *items ) {
			auto s = it.stringValue();
			if ( !s ) throw std::runtime_error( std::string( "Expected an ordered list of preset IDs in " ) + kSelection );
			ids.push_back( *s );
		}
		validateStack( ids );
		return ids;
	}

	std::vector<std::string> stack() const {
		try { return readStack(); } catch ( ... ) { return {}; }
	}

	void setStack( const std::vector<std::string>& ids ) const {
		(void)readStack();
		validateStack( ids );
		if ( ids == readStack( false ) ) {
			reset( kSelection, { "presets" } );
		} else {
			set( kSelection, { "presets" }, Json::stringArray( ids ), Json::integer( 1 ) );
		}
	}

	std::vector<Preset> applied( const std::vector<Preset>& presets ) const {
		std::vector<Preset> out;
		for ( const auto& id : stack() ) {
			for ( const auto& p : presets ) {
				if ( p.id == id ) { out.push_back( p ); break; }
			}
		}
		return out;
	}

	std::optional<std::string> overridePath( const std::string& config ) const {
		auto l = layers( config, kRoot );
		if ( l.empty() ) return std::nullopt;
		return l.back();
	}

	Json overrideFor( const std::string& config ) const {
		try { return merged( layers( config, kRoot ) ); } catch ( ... ) { return Json::object(); }
	}

	std::optional<Json> patchOf( const Preset& preset, const std::string& config ) const {
		try {
			if ( preset.catalogOverrides ) {
				if ( !startsWith( config, "OrraMetal/Engine/Config/" ) ) return std::nullopt;
				const Json* found = preset.catalogOverrides->findPtr( moduleOf( config ) );
				return found ? std::optional<Json>( *found ) : std::nullopt;
			}
			auto paths = layers( config, preset.path );
			std::error_code ec;
			bool exists = false;
			for ( const auto& p : paths ) if ( std::filesystem::exists( workspace_.path( p ), ec ) ) exists = true;
			if ( !exists ) return std::nullopt;
			return merged( paths );
		} catch ( ... ) {
			return std::nullopt;
		}
	}

	Json resolvedValues( const std::string& config, const Json& standard, const std::vector<Preset>& presets ) const {
		Json values = standard;
		for ( const auto& p : applied( presets ) ) {
			if ( auto patch = patchOf( p, config ) ) values = merge( values, *patch );
		}
		return merge( values, overrideFor( config ) );
	}

	std::unordered_map<std::string, SettingOrigin> sources(
		const std::string& config, const Json& standard, const std::vector<Preset>& presets ) const {
		Json values = standard;
		std::unordered_map<std::string, SettingOrigin> out;
		auto lay = [&]( const Json& patch, SettingOrigin origin, bool always ) {
			for ( const auto& leaf : leaves( patch ) ) {
				const Json* before = &values;
				for ( const auto& k : leaf.path ) before = &( *before )[k];
				if ( always || *before != leaf.value ) {
					std::string key;
					for ( size_t i = 0; i < leaf.path.size(); ++i ) {
						if ( i > 0 ) key.push_back( '/' );
						key += leaf.path[i];
					}
					out[key] = origin;
				}
			}
			values = merge( values, patch );
		};
		for ( const auto& p : applied( presets ) ) {
			if ( auto patch = patchOf( p, config ) ) lay( *patch, SettingOrigin{ SettingOrigin::Kind::Preset, p.title }, false );
		}
		lay( overrideFor( config ), SettingOrigin{ SettingOrigin::Kind::Project, "" }, true );
		return out;
	}

	std::vector<std::string> overrideDirectories( const std::vector<Preset>& presets ) const {
		namespace fs = std::filesystem;
		std::vector<std::string> out;
		for ( const auto& p : applied( presets ) ) {
			if ( !p.catalogOverrides ) out.push_back( workspace_.path( p.path ) );
		}
		std::string mine = workspace_.path( kRoot );
		std::error_code ec;
		if ( fs::is_directory( mine, ec ) ) {
			for ( fs::recursive_directory_iterator it( mine, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( endsWith( it->path().filename().string(), "_config.json" ) ) {
					out.push_back( mine );
					break;
				}
			}
		}
		return out;
	}

	std::vector<SettingOverlap> overlaps( const std::vector<Preset>& chosen ) const {
		std::vector<std::string> order;
		struct FileClaims {
			std::vector<std::pair<std::vector<std::string>, std::vector<SettingOverlap::Claim>>> entries;
		};
		std::unordered_map<std::string, FileClaims> claims;
		auto findConfig = [&]( const std::string& entry ) -> std::optional<std::string> {
			std::error_code ec;
			for ( const char* layer : { "Engine", "Game" } ) {
				std::string p = std::string( "OrraMetal/" ) + layer + "/Config/" + entry;
				if ( std::filesystem::exists( workspace_.path( p ), ec ) ) return p;
			}
			return std::nullopt;
		};
		auto addClaim = [&]( const std::string& file, const Json& patch, std::optional<std::string> presetId ) {
			if ( claims.find( file ) == claims.end() ) order.push_back( file );
			auto& fc = claims[file];
			for ( const auto& leaf : leaves( patch ) ) {
				SettingOverlap::Claim c{ presetId, leaf.value };
				bool found = false;
				for ( auto& e : fc.entries ) {
					if ( e.first == leaf.path ) {
						e.second.push_back( std::move( c ) );
						found = true;
						break;
					}
				}
				if ( !found ) fc.entries.push_back( { leaf.path, { std::move( c ) } } );
			}
		};
		for ( const auto& p : chosen ) {
			for ( const auto& entry : p.modules ) {
				auto file = findConfig( entry );
				if ( !file ) continue;
				if ( auto patch = patchOf( p, *file ) ) addClaim( *file, *patch, p.id );
			}
		}
		for ( const auto& file : order ) {
			addClaim( file, overrideFor( file ), std::nullopt );
		}
		std::vector<SettingOverlap> out;
		for ( const auto& file : order ) {
			for ( const auto& e : claims[file].entries ) {
				if ( e.second.size() > 1 ) {
					out.push_back( SettingOverlap{ file, e.first, e.second } );
				}
			}
		}
		return out;
	}

	void set( const std::string& config, const std::vector<std::string>& path, const Json& value, const Json& schemaVersion ) const {
		auto target = overridePath( config );
		if ( !target || path.empty() ) throw std::runtime_error( "Not a config file: " + config );
		Json existing = merged( { *target } );
		JsonObject patch = existing.objectPtr() ? *existing.objectPtr() : JsonObject{};
		if ( !patch.contains( "schema_version" ) && !schemaVersion.isNull() ) patch.set( "schema_version", schemaVersion );
		patch = setNested( std::move( patch ), path, 0, value );
		if ( !writeFileAtomic( workspace_.path( *target ), Json::object( std::move( patch ) ).pretty() + "\n" ) ) {
			throw std::runtime_error( "Could not write " + *target );
		}
	}

	void reset( const std::string& config, const std::vector<std::string>& path ) const {
		namespace fs = std::filesystem;
		auto target = overridePath( config );
		if ( !target || path.empty() ) return;
		std::string full = workspace_.path( *target );
		std::error_code ec;
		if ( !fs::exists( full, ec ) ) return;
		Json existing = readObject( *target );
		JsonObject patch = existing.objectPtr() ? *existing.objectPtr() : JsonObject{};
		patch = removeNested( std::move( patch ), path, 0 );
		bool onlySchema = true;
		for ( const auto& m : patch.members() ) {
			if ( m.key != "schema_version" ) { onlySchema = false; break; }
		}
		if ( onlySchema ) {
			fs::remove( full, ec );
			pruneEmptyDirs( fs::path( full ).parent_path().string() );
		} else {
			if ( !writeFileAtomic( full, Json::object( std::move( patch ) ).pretty() + "\n" ) ) {
				throw std::runtime_error( "Could not write " + *target );
			}
		}
	}
};

// ============================================================================
// Guide Library (100% parity with OrraKit/Guides.swift & GuideLibrary.swift)
// ============================================================================
struct Guide {
	struct Heading {
		int level = 1;
		std::string text;
		int line = 0;
	};
	std::string path;
	std::string title;
	std::string group;
	std::vector<Heading> headings;

	[[nodiscard]] bool isManual() const { return startsWith( path, "OrraMetal/Engine/Docs/" ); }
};

class GuideLibrary {
public:
	static constexpr const char* kRoot = "OrraMetal/Engine/Docs";
	static constexpr const char* kIndex = "OrraMetal/Engine/Docs/README.md";

	struct Passage {
		std::string path;
		std::string guide;
		std::string section;
		int line = 0;
		std::string text;
		int score = 0;
	};

	struct Reading {
		Guide guide;
		std::optional<Guide::Heading> heading;
		std::string text;
		bool cut = false;
		std::vector<Guide::Heading> parts;
	};

private:
	struct Volume {
		Guide guide;
		double modified = 0.0;
		std::string bytes;
		std::string lower;
		std::vector<size_t> lines;
	};

	const Workspace& workspace_;
	mutable std::mutex mutex_;
	mutable std::unordered_map<std::string, Volume> volumes_;
	mutable std::vector<Guide> shelf_;
	mutable std::chrono::steady_clock::time_point checked_{};
	mutable bool checkedOnce_ = false;

	static std::string plain( std::string_view text ) {
		std::string out = trim( text );
		while ( !out.empty() && out.back() == '#' ) out.pop_back();
		for ( const char* mark : { "**", "__", "`" } ) {
			std::string m( mark );
			size_t p = 0;
			while ( ( p = out.find( m, p ) ) != std::string::npos ) out.erase( p, m.size() );
		}
		return trim( out );
	}

	static std::string anchor( std::string_view heading ) {
		std::string out;
		for ( unsigned char c : toLower( heading ) ) {
			if ( std::isalnum( c ) || c == '-' || c == '_' ) out.push_back( static_cast<char>( c ) );
			else if ( c == ' ' ) out.push_back( '-' );
		}
		return out;
	}

	static std::vector<Guide::Heading> parseHeadings( std::string_view text ) {
		std::vector<Guide::Heading> out;
		std::string fence;
		size_t pos = 0;
		int idx = 0;
		while ( pos <= text.size() ) {
			size_t nl = text.find( '\n', pos );
			std::string_view raw = ( nl == std::string_view::npos ) ? text.substr( pos ) : text.substr( pos, nl - pos );
			if ( !raw.empty() && raw.back() == '\r' ) raw.remove_suffix( 1 );
			pos = ( nl == std::string_view::npos ) ? ( text.size() + 1 ) : ( nl + 1 );

			size_t sp = 0;
			while ( sp < raw.size() && raw[sp] == ' ' ) ++sp;
			std::string_view start = raw.substr( sp );
			if ( !fence.empty() ) {
				if ( startsWith( start, fence ) ) fence.clear();
				++idx;
				continue;
			}
			if ( startsWith( start, "```" ) || startsWith( start, "~~~" ) ) {
				fence = std::string( start.substr( 0, 3 ) );
				++idx;
				continue;
			}
			if ( !raw.empty() && raw[0] == '#' ) {
				int level = 0;
				while ( level < static_cast<int>( raw.size() ) && raw[static_cast<size_t>( level )] == '#' ) ++level;
				if ( level <= 6 && static_cast<size_t>( level ) < raw.size() && raw[static_cast<size_t>( level )] == ' ' ) {
					out.push_back( Guide::Heading{ level, plain( raw.substr( static_cast<size_t>( level ) ) ), idx } );
				}
			}
			++idx;
		}
		return out;
	}

	static std::string groupOf( std::string_view path ) {
		auto parts = splitChar( path, '/' );
		if ( !parts.empty() ) parts.pop_back(); // remove filename
		if ( startsWith( path, std::string( kRoot ) + "/" ) ) {
			size_t rootParts = 3; // OrraMetal, Engine, Docs
			if ( parts.size() <= rootParts ) return "Manual";
			std::string out;
			for ( size_t i = rootParts; i < parts.size(); ++i ) {
				if ( i > rootParts ) out.push_back( '/' );
				out += parts[i];
			}
			return out;
		}
		std::vector<std::string> about;
		for ( size_t i = 1; i < parts.size() && about.size() < 2; ++i ) {
			if ( parts[i] != "Docs" && parts[i] != "Research" ) about.push_back( parts[i] );
		}
		if ( about.empty() ) return "Project";
		std::string out;
		for ( size_t i = 0; i < about.size(); ++i ) {
			if ( i > 0 ) out += " \xC2\xB7 ";
			out += about[i];
		}
		return out;
	}

	static std::string resolveLink( std::string_view link, std::string_view doc ) {
		if ( !link.empty() && link[0] == '/' ) return std::string( link );
		auto parts = splitChar( doc, '/' );
		if ( !parts.empty() ) parts.pop_back();
		for ( const auto& p : splitChar( link, '/' ) ) {
			if ( p == "." ) continue;
			if ( p == ".." && !parts.empty() && parts.back() != ".." ) parts.pop_back();
			else parts.push_back( p );
		}
		std::string out = ( !doc.empty() && doc[0] == '/' ) ? "/" : "";
		for ( size_t i = 0; i < parts.size(); ++i ) {
			if ( i > 0 ) out.push_back( '/' );
			out += parts[i];
		}
		return out;
	}

	static std::vector<std::string> markdownLinks( std::string_view text, std::string_view doc ) {
		std::vector<std::string> out;
		size_t pos = 0;
		while ( ( pos = text.find( "](", pos ) ) != std::string_view::npos ) {
			pos += 2;
			size_t end = pos;
			while ( end < text.size() && text[end] != ')' && text[end] != '#' && text[end] != ' ' && text[end] != '\n' ) ++end;
			std::string_view link = text.substr( pos, end - pos );
			if ( endsWith( link, ".md" ) ) out.push_back( resolveLink( link, doc ) );
			pos = end;
		}
		return out;
	}

	static Volume makeVolume( const std::string& path, std::string bytes, double modified ) {
		Volume v;
		v.modified = modified;
		v.bytes = std::move( bytes );
		v.lower.resize( v.bytes.size() );
		for ( size_t i = 0; i < v.bytes.size(); ++i ) {
			unsigned char c = static_cast<unsigned char>( v.bytes[i] );
			v.lower[i] = ( c >= 'A' && c <= 'Z' ) ? static_cast<char>( c + 32 ) : static_cast<char>( c );
		}
		v.lines.push_back( 0 );
		for ( size_t i = 0; i < v.bytes.size(); ++i ) {
			if ( v.bytes[i] == '\n' ) v.lines.push_back( i + 1 );
		}
		v.lines.push_back( v.bytes.size() );
		auto headings = parseHeadings( v.bytes );
		std::string stem = std::filesystem::path( path ).stem().string();
		std::string title = stem;
		for ( const auto& h : headings ) {
			if ( h.level == 1 ) { title = h.text; break; }
		}
		v.guide = Guide{ path, std::move( title ), groupOf( path ), std::move( headings ) };
		return v;
	}

	static int countOccurrences( std::string_view needle, const std::string& hay, size_t start, size_t end, int most ) {
		if ( needle.empty() || end <= start || end - start < needle.size() ) return 0;
		int times = 0;
		size_t at = start;
		while ( times < most && at + needle.size() <= end ) {
			const void* hit = ::memmem( hay.data() + at, end - at, needle.data(), needle.size() );
			if ( !hit ) break;
			++times;
			at = static_cast<size_t>( static_cast<const char*>( hit ) - hay.data() ) + needle.size();
		}
		return times;
	}

	void refreshLocked() const {
		namespace fs = std::filesystem;
		auto now = std::chrono::steady_clock::now();
		if ( checkedOnce_ && std::chrono::duration<double>( now - checked_ ).count() <= 3.0 ) return;
		checked_ = now;
		checkedOnce_ = true;

		static const std::vector<std::string> kRoots = {
			kRoot,
			"OrraMetal/ARCHITECTURE.md",
			"OrraMetal/Game",
			"OrraMetal/Lighting",
			"OrraMetal/Studio/README.md",
		};
		std::vector<std::string> paths;
		std::error_code ec;
		for ( const auto& place : kRoots ) {
			std::string full = workspace_.path( place );
			if ( endsWith( place, ".md" ) ) {
				if ( fs::exists( full, ec ) ) paths.push_back( place );
			} else if ( fs::is_directory( full, ec ) ) {
				for ( fs::recursive_directory_iterator it( full, ec ), end; !ec && it != end; it.increment( ec ) ) {
					if ( !it->is_regular_file( ec ) ) continue;
					std::string rel = fs::relative( it->path(), full, ec ).generic_string();
					if ( !ec && endsWith( rel, ".md" ) ) paths.push_back( place + "/" + rel );
				}
			}
		}

		std::unordered_map<std::string, Volume> found;
		for ( const auto& p : paths ) {
			std::string full = workspace_.path( p );
			double mod = fileMtimeSeconds( full ).value_or( 0.0 );
			if ( auto it = volumes_.find( p ); it != volumes_.end() && it->second.modified == mod ) {
				found.emplace( p, std::move( it->second ) );
			} else if ( auto txt = readTextFile( full ) ) {
				found.emplace( p, makeVolume( p, std::move( *txt ), mod ) );
			}
		}

		std::string indexText;
		if ( auto it = found.find( kIndex ); it != found.end() ) indexText = it->second.bytes;

		std::unordered_map<std::string, int> places;
		places[kIndex] = -1;
		int linkIdx = 0;
		for ( const auto& p : markdownLinks( indexText, kIndex ) ) {
			if ( places.find( p ) == places.end() ) places[p] = linkIdx++;
		}
		std::unordered_map<std::string, int> groupRank;
		std::vector<Guide> guidesList;
		guidesList.reserve( found.size() );
		for ( const auto& entry : found ) {
			const Volume& vol = entry.second;
			guidesList.push_back( vol.guide );
			int pRank = places.count( vol.guide.path ) ? places[vol.guide.path] : std::numeric_limits<int>::max();
			auto git = groupRank.find( vol.guide.group );
			if ( git == groupRank.end() ) groupRank[vol.guide.group] = pRank;
			else git->second = std::min( git->second, pRank );
		}

		auto rankOf = [&]( const Guide& g ) {
			int shelf = ( g.path == kIndex ) ? 0 : ( g.isManual() ? 1 : ( g.group == "Project" ? 2 : 3 ) );
			int gRank = ( g.group == "Manual" ) ? -1 : groupRank[g.group];
			int pRank = places.count( g.path ) ? places[g.path] : std::numeric_limits<int>::max();
			return std::make_tuple( shelf, gRank, g.group, pRank, g.title );
		};
		std::sort( guidesList.begin(), guidesList.end(), [&]( const Guide& a, const Guide& b ) {
			return rankOf( a ) < rankOf( b );
		} );
		shelf_ = std::move( guidesList );
		volumes_ = std::move( found );
	}

	static std::string bestLine( const Volume& vol, int from, int to, const std::vector<std::string>& words ) {
		int best = from;
		int most = -1;
		int limit = std::max( to, from + 1 );
		for ( int line = from; line < limit && static_cast<size_t>( line + 1 ) < vol.lines.size(); ++line ) {
			size_t s = vol.lines[static_cast<size_t>( line )];
			size_t e = vol.lines[static_cast<size_t>( line + 1 )];
			int held = ( line == from ? -1 : 0 );
			for ( const auto& w : words ) {
				if ( countOccurrences( w, vol.lower, s, e, 1 ) > 0 ) held += 2;
			}
			if ( held > most ) { best = line; most = held; }
		}
		if ( static_cast<size_t>( best + 1 ) >= vol.lines.size() ) return "";
		std::string raw = vol.bytes.substr( vol.lines[static_cast<size_t>( best )],
											vol.lines[static_cast<size_t>( best + 1 )] - vol.lines[static_cast<size_t>( best )] );
		size_t s = 0;
		while ( s < raw.size() && std::string_view( " \t\r\n#>-*|" ).find( raw[s] ) != std::string_view::npos ) ++s;
		size_t e = raw.size();
		while ( e > s && std::string_view( " \t\r\n#>-*|" ).find( raw[e - 1] ) != std::string_view::npos ) --e;
		std::string out = plain( std::string_view( raw ).substr( s, e - s ) );
		if ( out.size() <= 240 ) return out;
		std::string lowered = toLower( out );
		size_t foundPos = out.size();
		for ( const auto& w : words ) {
			size_t p = lowered.find( w );
			if ( p != std::string::npos ) foundPos = std::min( foundPos, p );
		}
		size_t start = ( foundPos < out.size() && foundPos > 60 ) ? std::min( foundPos - 60, out.size() - 240 ) : 0;
		// Snap to UTF-8 lead byte.
		while ( start > 0 && ( static_cast<unsigned char>( out[start] ) & 0xC0u ) == 0x80u ) --start;
		size_t cutEnd = std::min( out.size(), start + 240 );
		while ( cutEnd < out.size() && ( static_cast<unsigned char>( out[cutEnd] ) & 0xC0u ) == 0x80u ) ++cutEnd;
		return ( start > 0 ? "\xE2\x80\xA6" : "" ) + out.substr( start, cutEnd - start ) + ( cutEnd < out.size() ? "\xE2\x80\xA6" : "" );
	}

public:
	explicit GuideLibrary( const Workspace& ws ) : workspace_( ws ) {}

	[[nodiscard]] std::vector<Guide> guides() const {
		std::lock_guard<std::mutex> lock( mutex_ );
		refreshLocked();
		return shelf_;
	}

	[[nodiscard]] std::optional<std::string> textOf( const std::string& path ) const {
		std::lock_guard<std::mutex> lock( mutex_ );
		refreshLocked();
		auto it = volumes_.find( path );
		if ( it == volumes_.end() ) return std::nullopt;
		return it->second.bytes;
	}

	[[nodiscard]] std::vector<Passage> find( const std::string& query, const std::optional<std::string>& within = std::nullopt, int limit = 12 ) const {
		std::string phrase = toLower( trim( query ) );
		std::vector<std::string> words;
		{
			std::string cur;
			for ( unsigned char c : toLower( query ) ) {
				if ( std::isspace( c ) ) {
					if ( !cur.empty() ) { words.push_back( cur ); cur.clear(); }
				} else {
					cur.push_back( static_cast<char>( c ) );
				}
			}
			if ( !cur.empty() ) words.push_back( cur );
		}
		if ( words.empty() ) return {};

		std::lock_guard<std::mutex> lock( mutex_ );
		refreshLocked();
		std::optional<std::string> wanted = within ? std::optional<std::string>( toLower( *within ) ) : std::nullopt;

		struct Ranked {
			size_t order;
			Passage passage;
		};
		std::vector<Ranked> collected;

		for ( size_t order = 0; order < shelf_.size(); ++order ) {
			auto vit = volumes_.find( shelf_[order].path );
			if ( vit == volumes_.end() ) continue;
			const Volume& vol = vit->second;
			if ( wanted && toLower( vol.guide.path ).find( *wanted ) == std::string::npos &&
				 toLower( vol.guide.title ).find( *wanted ) == std::string::npos ) {
				continue;
			}
			bool allInDoc = true;
			for ( const auto& w : words ) {
				if ( countOccurrences( w, vol.lower, 0, vol.lower.size(), 1 ) == 0 ) { allInDoc = false; break; }
			}
			if ( !allInDoc ) continue;

			const auto& headings = vol.guide.headings;
			std::string titleLow = toLower( vol.guide.title );
			std::vector<std::pair<int, std::string>> above;
			for ( size_t i = 0; i < headings.size(); ++i ) {
				const auto& h = headings[i];
				while ( !above.empty() && above.back().first >= h.level ) above.pop_back();
				int lastLine = ( i + 1 < headings.size() ) ? headings[i + 1].line : static_cast<int>( vol.lines.size() ) - 1;
				size_t rStart = vol.lines[static_cast<size_t>( h.line )];
				size_t rEnd = vol.lines[static_cast<size_t>( std::min( lastLine, static_cast<int>( vol.lines.size() ) - 1 ) )];
				std::string own = toLower( h.text );

				int score = 0;
				int inside = 0;
				bool complete = true;
				for ( const auto& w : words ) {
					int times = countOccurrences( w, vol.lower, rStart, rEnd, 6 );
					if ( times > 0 ) {
						++inside;
						score += times;
						if ( own.find( w ) != std::string::npos ) score += 12;
					} else {
						bool inContext = titleLow.find( w ) != std::string::npos;
						if ( !inContext ) {
							for ( const auto& ab : above ) {
								if ( ab.second.find( w ) != std::string::npos ) { inContext = true; break; }
							}
						}
						if ( inContext ) score += 3;
						else { complete = false; break; }
					}
				}
				above.emplace_back( h.level, own );
				if ( !complete || inside == 0 ) continue;
				if ( words.size() > 1 && countOccurrences( phrase, vol.lower, rStart, rEnd, 1 ) > 0 ) score += 20;
				collected.push_back( Ranked{
					order,
					Passage{ vol.guide.path, vol.guide.title, h.text, h.line, bestLine( vol, h.line, lastLine, words ), score },
				} );
			}
		}

		std::sort( collected.begin(), collected.end(), []( const Ranked& a, const Ranked& b ) {
			if ( a.passage.score != b.passage.score ) return a.passage.score > b.passage.score;
			return std::tie( a.order, a.passage.line ) < std::tie( b.order, b.passage.line );
		} );
		std::vector<Passage> out;
		size_t take = std::min( collected.size(), static_cast<size_t>( std::max( 0, limit ) ) );
		out.reserve( take );
		for ( size_t i = 0; i < take; ++i ) out.push_back( std::move( collected[i].passage ) );
		return out;
	}

	[[nodiscard]] std::optional<Guide> guideNamed( const std::string& name ) const {
		auto all = guides();
		std::string wanted = toLower( name );
		for ( const auto& g : all ) if ( toLower( g.path ) == wanted ) return g;
		std::string tail = "/" + ( endsWith( wanted, ".md" ) ? wanted : ( wanted + ".md" ) );
		for ( const auto& g : all ) if ( endsWith( toLower( g.path ), tail ) ) return g;
		for ( const auto& g : all ) if ( toLower( g.title ) == wanted ) return g;
		for ( const auto& g : all ) if ( toLower( g.title ).find( wanted ) != std::string::npos ) return g;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<Reading> read(
		const Guide& guide,
		const std::optional<std::string>& section = std::nullopt,
		const std::optional<int>& line = std::nullopt,
		int limit = 12000 ) const {
		std::lock_guard<std::mutex> lock( mutex_ );
		refreshLocked();
		auto vit = volumes_.find( guide.path );
		if ( vit == volumes_.end() ) return std::nullopt;
		const Volume& vol = vit->second;
		const auto& headings = vol.guide.headings;

		std::optional<size_t> chosen;
		if ( line ) {
			for ( size_t i = 0; i < headings.size(); ++i ) {
				if ( headings[i].line <= *line ) chosen = i;
			}
		} else if ( section ) {
			std::string wanted = toLower( *section );
			for ( size_t i = 0; i < headings.size(); ++i ) {
				if ( toLower( headings[i].text ) == wanted ) { chosen = i; break; }
			}
			if ( !chosen ) {
				for ( size_t i = 0; i < headings.size(); ++i ) {
					if ( anchor( headings[i].text ) == wanted ) { chosen = i; break; }
				}
			}
			if ( !chosen ) {
				for ( size_t i = 0; i < headings.size(); ++i ) {
					if ( toLower( headings[i].text ).find( wanted ) != std::string::npos ) { chosen = i; break; }
				}
			}
			if ( !chosen ) return std::nullopt;
		}

		int start = 0;
		int end = static_cast<int>( vol.lines.size() ) - 1;
		std::vector<Guide::Heading> parts;
		if ( chosen ) {
			const auto& h = headings[*chosen];
			size_t nextIdx = headings.size();
			for ( size_t i = *chosen + 1; i < headings.size(); ++i ) {
				if ( headings[i].level <= h.level ) { nextIdx = i; break; }
			}
			start = h.line;
			end = ( nextIdx < headings.size() ) ? headings[nextIdx].line : static_cast<int>( vol.lines.size() ) - 1;
			for ( size_t i = *chosen + 1; i < nextIdx; ++i ) parts.push_back( headings[i] );
		} else {
			start = 0;
			for ( const auto& h : headings ) {
				if ( h.level == 2 ) { end = h.line; break; }
			}
			for ( const auto& h : headings ) {
				if ( h.level == 2 || h.level == 3 ) parts.push_back( h );
			}
		}

		int stop = start;
		while ( stop < end && static_cast<int>( vol.lines[static_cast<size_t>( stop + 1 )] - vol.lines[static_cast<size_t>( start )] ) <= limit ) {
			++stop;
		}
		if ( stop == start ) stop = std::min( start + 1, end );
		std::string slice = vol.bytes.substr(
			vol.lines[static_cast<size_t>( start )],
			vol.lines[static_cast<size_t>( stop )] - vol.lines[static_cast<size_t>( start )] );
		while ( !slice.empty() && ( slice.front() == '\n' || slice.front() == '\r' ) ) slice.erase( 0, 1 );
		while ( !slice.empty() && ( slice.back() == '\n' || slice.back() == '\r' ) ) slice.pop_back();

		return Reading{
			vol.guide,
			chosen ? std::optional<Guide::Heading>( headings[*chosen] ) : std::nullopt,
			std::move( slice ),
			stop < end,
			std::move( parts ),
		};
	}
};

// ============================================================================
// Native macOS kqueue (EVFILT_VNODE) Directory Watcher
// ============================================================================
class DirectoryWatcher {
	static constexpr uintptr_t kWakeIdent = 1u;
	int kq_ = -1;
	std::vector<int> dirFds_;
	std::atomic<bool> stop_{ false };
	std::thread thread_;

public:
	DirectoryWatcher() = default;
	~DirectoryWatcher() { stop(); }

	DirectoryWatcher( const DirectoryWatcher& ) = delete;
	DirectoryWatcher& operator=( const DirectoryWatcher& ) = delete;

	void start( const std::vector<std::string>& directories, std::function<void()> onTick, int pollIntervalMs = 2000 ) {
		if ( thread_.joinable() ) return;
		kq_ = ::kqueue();
		if ( kq_ >= 0 ) {
			::fcntl( kq_, F_SETFD, FD_CLOEXEC );
			struct kevent wakeEv{};
			EV_SET( &wakeEv, kWakeIdent, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, nullptr );
			::kevent( kq_, &wakeEv, 1, nullptr, 0, nullptr );
			for ( const auto& dir : directories ) {
				int fd = ::open( dir.c_str(), O_EVTONLY | O_CLOEXEC );
				if ( fd >= 0 ) {
					dirFds_.push_back( fd );
					struct kevent ev{};
					EV_SET( &ev, static_cast<uintptr_t>( fd ), EVFILT_VNODE, EV_ADD | EV_CLEAR,
							NOTE_WRITE | NOTE_RENAME | NOTE_DELETE | NOTE_EXTEND | NOTE_ATTRIB, 0, nullptr );
					::kevent( kq_, &ev, 1, nullptr, 0, nullptr );
				}
			}
		}
		stop_.store( false, std::memory_order_release );
		const int kq = kq_;
		thread_ = std::thread( [this, kq, onTick = std::move( onTick ), pollIntervalMs]() {
			while ( !stop_.load( std::memory_order_acquire ) ) {
				if ( kq >= 0 ) {
					struct kevent events[8];
					struct timespec ts{};
					ts.tv_sec = pollIntervalMs / 1000;
					ts.tv_nsec = ( pollIntervalMs % 1000 ) * 1000000L;
					int n = ::kevent( kq, nullptr, 0, events, 8, &ts );
					(void)n;
				} else {
					std::this_thread::sleep_for( std::chrono::milliseconds( pollIntervalMs ) );
				}
				if ( !stop_.load( std::memory_order_acquire ) && onTick ) {
					onTick();
				}
			}
		} );
	}

	void stop() {
		stop_.store( true, std::memory_order_release );
		if ( kq_ >= 0 ) {
			struct kevent wakeEv{};
			EV_SET( &wakeEv, kWakeIdent, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr );
			::kevent( kq_, &wakeEv, 1, nullptr, 0, nullptr );
		}
		if ( thread_.joinable() ) thread_.join();
		if ( kq_ >= 0 ) {
			::close( kq_ );
			kq_ = -1;
		}
		for ( int fd : dirFds_ ) ::close( fd );
		dirFds_.clear();
	}
};

// ============================================================================
// In-Process C++20 Graph Authoring Service (Zero Python Subprocess)
//
// Wraps `engine::graph::GraphAuthoringService` with workspace configuration
// (Engine/Config/Graph/graph_compiler_config.json, resolved graph namespace,
// LRU trace cache) and mutex synchronization for concurrent MCP tool calls.
// ============================================================================
class NativeGraphService {
	mutable std::mutex mutex_;
	mutable std::string configuredRoot_;
	mutable std::unique_ptr<engine::graph::GraphAuthoringService> service_;

	engine::graph::GraphAuthoringService& ensureService( const Workspace& ws ) const {
		if ( !service_ || configuredRoot_ != ws.root() ) {
			engine::graph::GraphAuthoringServiceOptions opts{};
			opts.graphsRoot = ws.graphsDirectory();
			opts.resourcesRoot = ws.path( "OrraMetal/Resources" );
			opts.repoRoot = ws.root();
			opts.orraRoot = ws.engineDirectory();
			opts.orraDagBinary = ws.path( "Saved/OrraMetal/orra-dag" );
			opts.lockPath = ws.lockFile();
			opts.defaultNamespace = ws.resolveGraphNamespace();
			opts.validateShadersOnPublish = true;
			opts.enableCompiledTrace = true;
			opts.protectedPaths = { "OrraMetal/Resources/CoverGlass.json" };
			try {
				engine::core::ConfigRegistry reg( std::filesystem::path( ws.path( "OrraMetal" ) ) );
				auto cfgRes = engine::graph::GraphCompilerConfig::loadDefaultConfig( reg );
				if ( cfgRes && cfgRes.value() != nullptr ) {
					opts.compilerConfig = *cfgRes.value();
				}
			} catch ( ... ) {}
			service_ = std::make_unique<engine::graph::GraphAuthoringService>( std::move( opts ) );
			configuredRoot_ = ws.root();
		}
		return *service_;
	}

public:
	NativeGraphService() = default;
	NativeGraphService( const NativeGraphService& ) = delete;
	NativeGraphService& operator=( const NativeGraphService& ) = delete;

	[[nodiscard]] std::string handleJsonLine( const Workspace& ws, std::string_view requestLine ) const {
		std::lock_guard<std::mutex> lock( mutex_ );
		return ensureService( ws ).handleJsonLine( requestLine );
	}

	[[nodiscard]] std::optional<Json> call( const Workspace& ws, const Json& request ) const {
		const std::string replyLine = handleJsonLine( ws, request.serialize() );
		return Json::tryParse( trim( replyLine ) );
	}
};

} // namespace orra::mcp
