#pragma once

#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <libproc.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#endif

namespace engine::build {

// ============================================================================
// OrraMetal Native Machine Lock & macOS Active-Editor / Memory Guard
//
// Pure C++20 replacement for serialized heavy-job admission:
//   - Advisory flock(2) and POSIX fcntl(F_SETLKW / F_SETLK) lock backends
//     with Exclusive and Shared job classes.
//   - Re-entrant ORRA_JOB_FD / ORRA_JOB_CLASS lock inheritance protocol with
//     fstat/stat (st_dev, st_ino) identity verification and escalation denial.
//   - Process-local (st_dev, st_ino) tracking for POSIX fcntl locks so same-
//     process tryAcquire() / probeLockState() never silently drop an active
//     kernel fcntl lock via close(2).
//   - Zero-shell-spawn macOS active-editor process detection via sysctl
//     (KERN_PROC_ALL) + libproc proc_name, and Mach host_statistics64 free
//     physical memory inspection.
// ============================================================================

inline constexpr std::string_view kDefaultJobFdEnvVar = "ORRA_JOB_FD";
inline constexpr std::string_view kDefaultJobClassEnvVar = "ORRA_JOB_CLASS";

enum class MachineLockBackend : uint8_t {
	Flock = 0,
	Fcntl = 1,
};

enum class MachineLockClass : uint8_t {
	Exclusive = 0,
	Shared = 1,
};

enum class MachineLockState : uint8_t {
	Free = 0,
	Shared = 1,
	Exclusive = 2,
};

[[nodiscard]] constexpr std::string_view machineLockClassName( MachineLockClass lockClass ) noexcept {
	switch ( lockClass ) {
		case MachineLockClass::Exclusive:
			return "exclusive";
		case MachineLockClass::Shared:
			return "shared";
	}
	return "exclusive";
}

[[nodiscard]] constexpr std::string_view machineLockStateName( MachineLockState state ) noexcept {
	switch ( state ) {
		case MachineLockState::Free:
			return "free";
		case MachineLockState::Shared:
			return "shared";
		case MachineLockState::Exclusive:
			return "exclusive";
	}
	return "free";
}

enum class MachineLockErrorCode : uint8_t {
	Ok = 0,
	InvalidArgument,
	IoError,
	AlreadyLocked,
	InheritedFdInvalid,
	InheritedFdMismatch,
	ClassEscalationDenied,
	ProtectedProcessActive,
	InsufficientMemory,
	SystemQueryFailed,
};

[[nodiscard]] constexpr std::string_view machineLockErrorName( MachineLockErrorCode code ) noexcept {
	switch ( code ) {
		case MachineLockErrorCode::Ok:
			return "Ok";
		case MachineLockErrorCode::InvalidArgument:
			return "InvalidArgument";
		case MachineLockErrorCode::IoError:
			return "IoError";
		case MachineLockErrorCode::AlreadyLocked:
			return "AlreadyLocked";
		case MachineLockErrorCode::InheritedFdInvalid:
			return "InheritedFdInvalid";
		case MachineLockErrorCode::InheritedFdMismatch:
			return "InheritedFdMismatch";
		case MachineLockErrorCode::ClassEscalationDenied:
			return "ClassEscalationDenied";
		case MachineLockErrorCode::ProtectedProcessActive:
			return "ProtectedProcessActive";
		case MachineLockErrorCode::InsufficientMemory:
			return "InsufficientMemory";
		case MachineLockErrorCode::SystemQueryFailed:
			return "SystemQueryFailed";
	}
	return "Unknown";
}

struct MachineLockError {
	MachineLockErrorCode code = MachineLockErrorCode::Ok;
	std::string path{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << machineLockErrorName( code ) << ']';
		if ( !path.empty() ) {
			oss << ' ' << path << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using MachineLockResult = engine::fx::Result<T, MachineLockError>;

template <class T> [[nodiscard]] inline MachineLockResult<T> machineLockOk( T value ) {
	return MachineLockResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline MachineLockResult<T> machineLockErr( MachineLockError err ) {
	return MachineLockResult<T>::failure( std::move( err ) );
}

template <class T>
[[nodiscard]] inline MachineLockResult<T> machineLockErr( MachineLockErrorCode code, std::string path,
														  std::string message ) {
	return MachineLockResult<T>::failure( MachineLockError{ code, std::move( path ), std::move( message ) } );
}

struct MachineLockOptions {
	MachineLockBackend backend = MachineLockBackend::Flock;
	MachineLockClass lockClass = MachineLockClass::Exclusive;
	bool allowInheritEnv = true;
	bool makeInheritable = false;
	std::string inheritFdEnvVar = std::string( kDefaultJobFdEnvVar );
	std::string inheritClassEnvVar = std::string( kDefaultJobClassEnvVar );
	std::vector<std::string> protectedProcesses{};
	uint64_t minFreePhysicalGib = 0u;
};

struct RunningProcessInfo {
	int32_t pid = 0;
	std::string name{};
};

// ============================================================================
// macOS Native Process Enumeration (sysctl KERN_PROC_ALL, Zero Shell Spawn)
// & Mach Free Physical RAM Query
// ============================================================================

[[nodiscard]] inline MachineLockResult<std::vector<RunningProcessInfo>> enumerateRunningProcessesSysctl() {
#if defined( __APPLE__ )
	int mib[3] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL };
	for ( int attempt = 0; attempt < 8; ++attempt ) {
		size_t requiredBytes = 0u;
		if ( ::sysctl( mib, 3u, nullptr, &requiredBytes, nullptr, 0u ) != 0 ) {
			return machineLockErr<std::vector<RunningProcessInfo>>(
				MachineLockErrorCode::SystemQueryFailed, {},
				std::string( "sysctl(KERN_PROC_ALL) size query failed: " ) + std::strerror( errno ) );
		}
		if ( requiredBytes == 0u ) {
			return machineLockOk<std::vector<RunningProcessInfo>>( {} );
		}
		const size_t paddedBytes = requiredBytes + ( requiredBytes / 4u ) + sizeof( struct kinfo_proc ) * 16u;
		const size_t capacity =
			( paddedBytes + sizeof( struct kinfo_proc ) - 1u ) / sizeof( struct kinfo_proc );
		std::vector<struct kinfo_proc> buffer( capacity );
		size_t actualBytes = buffer.size() * sizeof( struct kinfo_proc );
		if ( ::sysctl( mib, 3u, buffer.data(), &actualBytes, nullptr, 0u ) != 0 ) {
			if ( errno == ENOMEM ) {
				continue;
			}
			return machineLockErr<std::vector<RunningProcessInfo>>(
				MachineLockErrorCode::SystemQueryFailed, {},
				std::string( "sysctl(KERN_PROC_ALL) read failed: " ) + std::strerror( errno ) );
		}

		const size_t count = actualBytes / sizeof( struct kinfo_proc );
		std::vector<RunningProcessInfo> out;
		out.reserve( count );
		std::array<char, 256> fullNameBuf{};
		for ( size_t i = 0; i < count; ++i ) {
			const pid_t pid = buffer[i].kp_proc.p_pid;
			if ( pid <= 0 ) {
				continue;
			}
			std::string procName;
			fullNameBuf.fill( '\0' );
			const int nameLen =
				::proc_name( pid, fullNameBuf.data(), static_cast<uint32_t>( fullNameBuf.size() ) );
			if ( nameLen > 0 ) {
				const size_t bounded = ::strnlen( fullNameBuf.data(), fullNameBuf.size() - 1u );
				procName.assign( fullNameBuf.data(), bounded );
			} else {
				const char* comm = buffer[i].kp_proc.p_comm;
				const size_t bounded = ::strnlen( comm, sizeof( buffer[i].kp_proc.p_comm ) );
				procName.assign( comm, bounded );
			}
			if ( !procName.empty() ) {
				out.push_back( RunningProcessInfo{ static_cast<int32_t>( pid ), std::move( procName ) } );
			}
		}
		return machineLockOk<std::vector<RunningProcessInfo>>( std::move( out ) );
	}
	return machineLockErr<std::vector<RunningProcessInfo>>(
		MachineLockErrorCode::SystemQueryFailed, {},
		"sysctl(KERN_PROC_ALL) exhausted ENOMEM retries under high process churn" );
#else
	return machineLockErr<std::vector<RunningProcessInfo>>(
		MachineLockErrorCode::SystemQueryFailed, {},
		"sysctl(KERN_PROC_ALL) process enumeration is only supported on macOS" );
#endif
}

[[nodiscard]] inline MachineLockResult<std::vector<RunningProcessInfo>>
findActiveProtectedProcesses( const std::vector<std::string>& protectedNames, bool excludeSelf = true ) {
	if ( protectedNames.empty() ) {
		return machineLockOk<std::vector<RunningProcessInfo>>( {} );
	}
	auto procs = enumerateRunningProcessesSysctl();
	if ( !procs ) {
		return procs;
	}
	const int32_t selfPid = static_cast<int32_t>( ::getpid() );
	std::vector<RunningProcessInfo> matches;
	for ( const auto& proc : procs.value() ) {
		if ( excludeSelf && proc.pid == selfPid ) {
			continue;
		}
		for ( const auto& target : protectedNames ) {
			if ( target.empty() ) {
				continue;
			}
			const std::string_view targetBase = [&]() -> std::string_view {
				const size_t slash = target.find_last_of( '/' );
				if ( slash == std::string::npos ) {
					return std::string_view( target );
				}
				return std::string_view( target ).substr( slash + 1u );
			}();
			if ( proc.name == target || proc.name == targetBase ) {
				matches.push_back( proc );
				break;
			}
		}
	}
	std::sort( matches.begin(), matches.end(),
			   []( const RunningProcessInfo& a, const RunningProcessInfo& b ) {
				   if ( a.name != b.name ) {
					   return a.name < b.name;
				   }
				   return a.pid < b.pid;
			   } );
	return machineLockOk<std::vector<RunningProcessInfo>>( std::move( matches ) );
}

[[nodiscard]] inline MachineLockResult<engine::fx::Unit>
checkNoProtectedProcessesRunning( const std::vector<std::string>& protectedNames, bool excludeSelf = true ) {
	auto matches = findActiveProtectedProcesses( protectedNames, excludeSelf );
	if ( !matches ) {
		return machineLockErr<engine::fx::Unit>( std::move( matches ).error() );
	}
	if ( !matches.value().empty() ) {
		std::ostringstream oss;
		oss << "protected process already running: ";
		for ( size_t i = 0; i < matches.value().size(); ++i ) {
			if ( i > 0u ) {
				oss << ", ";
			}
			oss << matches.value()[i].name << " (pid " << matches.value()[i].pid << ')';
		}
		return machineLockErr<engine::fx::Unit>( MachineLockErrorCode::ProtectedProcessActive, {}, oss.str() );
	}
	return machineLockOk<engine::fx::Unit>( engine::fx::Unit{} );
}

// Conservative free physical RAM query in GiB (counts free pages only, matching serial-unreal.py).
[[nodiscard]] inline MachineLockResult<double> queryFreePhysicalMemoryGib() {
#if defined( __APPLE__ )
	const mach_port_t host = ::mach_host_self();
	vm_size_t pageSize = 0u;
	const kern_return_t pageRc = ::host_page_size( host, &pageSize );
	vm_statistics64_data_t vmStats{};
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	const kern_return_t statRc = ::host_statistics64(
		host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>( &vmStats ), &count );
	(void)::mach_port_deallocate( ::mach_task_self(), host );
	if ( pageRc != KERN_SUCCESS || statRc != KERN_SUCCESS || pageSize == 0u ) {
		return machineLockErr<double>( MachineLockErrorCode::SystemQueryFailed, {},
									   "Mach host_page_size/host_statistics64 failed" );
	}
	const double freeBytes =
		static_cast<double>( vmStats.free_count ) * static_cast<double>( pageSize );
	const double gib = freeBytes / static_cast<double>( 1ull << 30 );
	return machineLockOk<double>( gib );
#else
	return machineLockErr<double>( MachineLockErrorCode::SystemQueryFailed, {},
								   "Mach host_statistics64 is only supported on macOS" );
#endif
}

// ============================================================================
// Internal POSIX fcntl Same-Process Registry & Helpers
// ============================================================================

namespace detail {

struct InodeKey {
	uint64_t dev = 0u;
	uint64_t ino = 0u;
	[[nodiscard]] bool operator==( const InodeKey& ) const noexcept = default;
};

struct InodeKeyHash {
	[[nodiscard]] size_t operator()( const InodeKey& k ) const noexcept {
		uint64_t h = k.dev * 0x9e3779b97f4a7c15ull ^ ( k.ino + 0x517cc1b727220a95ull );
		h ^= h >> 33;
		h *= 0xff51afd7ed558ccdull;
		h ^= h >> 33;
		return static_cast<size_t>( h );
	}
};

struct LocalFcntlEntry {
	uint32_t exclusiveCount = 0u;
	uint32_t sharedCount = 0u;
};

// POSIX fcntl record locks are per-process and dropped whenever ANY fd referring
// to the locked inode is closed. Tracking active in-process fcntl holds by
// (st_dev, st_ino) prevents same-process tryAcquire() or probeLockState() from
// opening/closing a probe fd and silently releasing an existing holder's lock.
class LocalFcntlRegistry {
	std::mutex mu_{};
	std::unordered_map<InodeKey, LocalFcntlEntry, InodeKeyHash> holds_{};

public:
	static LocalFcntlRegistry& instance() noexcept {
		static LocalFcntlRegistry reg;
		return reg;
	}

	[[nodiscard]] MachineLockState localState( const InodeKey& key ) {
		std::lock_guard<std::mutex> lock( mu_ );
		const auto it = holds_.find( key );
		if ( it == holds_.end() ) {
			return MachineLockState::Free;
		}
		if ( it->second.exclusiveCount > 0u ) {
			return MachineLockState::Exclusive;
		}
		if ( it->second.sharedCount > 0u ) {
			return MachineLockState::Shared;
		}
		return MachineLockState::Free;
	}

	[[nodiscard]] bool tryReserve( const InodeKey& key, MachineLockClass lockClass ) {
		std::lock_guard<std::mutex> lock( mu_ );
		auto& entry = holds_[key];
		if ( lockClass == MachineLockClass::Exclusive ) {
			if ( entry.exclusiveCount > 0u || entry.sharedCount > 0u ) {
				return false;
			}
			entry.exclusiveCount = 1u;
			return true;
		}
		if ( entry.exclusiveCount > 0u ) {
			return false;
		}
		++entry.sharedCount;
		return true;
	}

	void release( const InodeKey& key, MachineLockClass lockClass ) noexcept {
		std::lock_guard<std::mutex> lock( mu_ );
		const auto it = holds_.find( key );
		if ( it == holds_.end() ) {
			return;
		}
		if ( lockClass == MachineLockClass::Exclusive ) {
			if ( it->second.exclusiveCount > 0u ) {
				--it->second.exclusiveCount;
			}
		} else {
			if ( it->second.sharedCount > 0u ) {
				--it->second.sharedCount;
			}
		}
		if ( it->second.exclusiveCount == 0u && it->second.sharedCount == 0u ) {
			holds_.erase( it );
		}
	}
};

[[nodiscard]] inline bool sameStat( const struct stat& a, const struct stat& b ) noexcept {
	return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

[[nodiscard]] inline std::optional<int> parseNonNegativeFd( std::string_view text ) noexcept {
	if ( text.empty() ) {
		return std::nullopt;
	}
	int val = -1;
	const char* begin = text.data();
	const char* end = text.data() + text.size();
	const auto [ptr, ec] = std::from_chars( begin, end, val );
	if ( ec != std::errc{} || ptr != end || val < 0 ) {
		return std::nullopt;
	}
	return val;
}

[[nodiscard]] inline std::optional<MachineLockClass> parseLockClass( std::string_view text ) noexcept {
	if ( text == "exclusive" ) {
		return MachineLockClass::Exclusive;
	}
	if ( text == "shared" ) {
		return MachineLockClass::Shared;
	}
	return std::nullopt;
}

[[nodiscard]] inline int lockFlockLoop( int fd, MachineLockClass lockClass, bool nonBlocking ) noexcept {
	int op = ( lockClass == MachineLockClass::Shared ) ? LOCK_SH : LOCK_EX;
	if ( nonBlocking ) {
		op |= LOCK_NB;
	}
	for ( ;; ) {
		if ( ::flock( fd, op ) == 0 ) {
			return 0;
		}
		if ( errno == EINTR ) {
			continue;
		}
		return errno;
	}
}

[[nodiscard]] inline int lockFcntlLoop( int fd, MachineLockClass lockClass, bool nonBlocking ) noexcept {
	struct flock fl{};
	fl.l_type = static_cast<short>( ( lockClass == MachineLockClass::Shared ) ? F_RDLCK : F_WRLCK );
	fl.l_whence = SEEK_SET;
	fl.l_start = 0;
	fl.l_len = 0;
	const int cmd = nonBlocking ? F_SETLK : F_SETLKW;
	for ( ;; ) {
		if ( ::fcntl( fd, cmd, &fl ) == 0 ) {
			return 0;
		}
		if ( errno == EINTR ) {
			continue;
		}
		return errno;
	}
}

inline void unlockFcntlBestEffort( int fd ) noexcept {
	struct flock fl{};
	fl.l_type = F_UNLCK;
	fl.l_whence = SEEK_SET;
	fl.l_start = 0;
	fl.l_len = 0;
	while ( ::fcntl( fd, F_SETLK, &fl ) != 0 && errno == EINTR ) {
	}
}

inline void unlockFlockBestEffort( int fd ) noexcept {
	while ( ::flock( fd, LOCK_UN ) != 0 && errno == EINTR ) {
	}
}

} // namespace detail

// ============================================================================
// RAII Scoped Environment Export for ORRA_JOB_FD / ORRA_JOB_CLASS
// ============================================================================

class ScopedJobFdEnv {
	std::string fdVar_{};
	std::string classVar_{};
	std::optional<std::string> prevFd_{};
	std::optional<std::string> prevClass_{};
	bool active_ = false;

	void restore() noexcept {
		if ( !active_ ) {
			return;
		}
		if ( !fdVar_.empty() ) {
			if ( prevFd_.has_value() ) {
				(void)::setenv( fdVar_.c_str(), prevFd_->c_str(), 1 );
			} else {
				(void)::unsetenv( fdVar_.c_str() );
			}
		}
		if ( !classVar_.empty() ) {
			if ( prevClass_.has_value() ) {
				(void)::setenv( classVar_.c_str(), prevClass_->c_str(), 1 );
			} else {
				(void)::unsetenv( classVar_.c_str() );
			}
		}
		active_ = false;
	}

public:
	ScopedJobFdEnv() = default;
	ScopedJobFdEnv( int fd, MachineLockClass lockClass,
					std::string fdVar = std::string( kDefaultJobFdEnvVar ),
					std::string classVar = std::string( kDefaultJobClassEnvVar ) )
		: fdVar_( std::move( fdVar ) ), classVar_( std::move( classVar ) ), active_( true ) {
		if ( !fdVar_.empty() ) {
			if ( const char* cur = ::getenv( fdVar_.c_str() ); cur != nullptr ) {
				prevFd_ = std::string( cur );
			}
			const std::string fdText = std::to_string( fd );
			(void)::setenv( fdVar_.c_str(), fdText.c_str(), 1 );
		}
		if ( !classVar_.empty() ) {
			if ( const char* cur = ::getenv( classVar_.c_str() ); cur != nullptr ) {
				prevClass_ = std::string( cur );
			}
			const std::string_view cls = machineLockClassName( lockClass );
			(void)::setenv( classVar_.c_str(), std::string( cls ).c_str(), 1 );
		}
	}

	ScopedJobFdEnv( const ScopedJobFdEnv& ) = delete;
	ScopedJobFdEnv& operator=( const ScopedJobFdEnv& ) = delete;

	ScopedJobFdEnv( ScopedJobFdEnv&& other ) noexcept
		: fdVar_( std::move( other.fdVar_ ) ),
		  classVar_( std::move( other.classVar_ ) ),
		  prevFd_( std::move( other.prevFd_ ) ),
		  prevClass_( std::move( other.prevClass_ ) ),
		  active_( other.active_ ) {
		other.active_ = false;
	}

	ScopedJobFdEnv& operator=( ScopedJobFdEnv&& other ) noexcept {
		if ( this != &other ) {
			restore();
			fdVar_ = std::move( other.fdVar_ );
			classVar_ = std::move( other.classVar_ );
			prevFd_ = std::move( other.prevFd_ );
			prevClass_ = std::move( other.prevClass_ );
			active_ = other.active_;
			other.active_ = false;
		}
		return *this;
	}

	~ScopedJobFdEnv() noexcept { restore(); }
};

// ============================================================================
// RAII MachineLock (Move-Only)
// ============================================================================

class MachineLock {
	int fd_ = -1;
	bool ownsFd_ = false;
	bool inherited_ = false;
	bool registeredLocalFcntl_ = false;
	MachineLockBackend backend_ = MachineLockBackend::Flock;
	MachineLockClass lockClass_ = MachineLockClass::Exclusive;
	detail::InodeKey inodeKey_{};
	std::filesystem::path lockPath_{};

	MachineLock( int fd, bool ownsFd, bool inherited, bool registeredLocalFcntl, MachineLockBackend backend,
				 MachineLockClass lockClass, detail::InodeKey inodeKey, std::filesystem::path lockPath )
		: fd_( fd ),
		  ownsFd_( ownsFd ),
		  inherited_( inherited ),
		  registeredLocalFcntl_( registeredLocalFcntl ),
		  backend_( backend ),
		  lockClass_( lockClass ),
		  inodeKey_( inodeKey ),
		  lockPath_( std::move( lockPath ) ) {}

	static MachineLockResult<MachineLock> acquireImpl( const std::filesystem::path& lockPath,
													   const MachineLockOptions& opts, bool nonBlocking ) {
		if ( lockPath.empty() ) {
			return machineLockErr<MachineLock>( MachineLockErrorCode::InvalidArgument, {},
												"lock path must not be empty" );
		}

		// Ensure parent directory exists before opening/statting lock file.
		std::error_code ec;
		if ( lockPath.has_parent_path() && !lockPath.parent_path().empty() ) {
			std::filesystem::create_directories( lockPath.parent_path(), ec );
			if ( ec ) {
				return machineLockErr<MachineLock>( MachineLockErrorCode::IoError, lockPath.string(),
													"failed to create lock directory: " + ec.message() );
			}
		}

		// 1. Check ORRA_JOB_FD re-entrant inheritance BEFORE opening a new fd
		// (crucial for POSIX fcntl so we never close an auxiliary fd to the locked inode).
		if ( opts.allowInheritEnv && !opts.inheritFdEnvVar.empty() ) {
			if ( const char* envVal = ::getenv( opts.inheritFdEnvVar.c_str() );
				 envVal != nullptr && envVal[0] != '\0' ) {
				const auto parsedFd = detail::parseNonNegativeFd( envVal );
				if ( !parsedFd.has_value() ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::InheritedFdInvalid, lockPath.string(),
						opts.inheritFdEnvVar + "='" + std::string( envVal ) +
							"' is not a valid non-negative descriptor" );
				}
				const int inheritedFd = *parsedFd;
				struct stat inheritedSt{};
				if ( ::fstat( inheritedFd, &inheritedSt ) != 0 ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::InheritedFdInvalid, lockPath.string(),
						opts.inheritFdEnvVar + "=" + std::to_string( inheritedFd ) +
							" is not an open descriptor: " + std::strerror( errno ) );
				}

				struct stat targetSt{};
				if ( ::stat( lockPath.c_str(), &targetSt ) != 0 ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::InheritedFdMismatch, lockPath.string(),
						"inherited lock target does not exist on disk: " + std::string( std::strerror( errno ) ) );
				}
				if ( !detail::sameStat( inheritedSt, targetSt ) ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::InheritedFdMismatch, lockPath.string(),
						"inherited " + opts.inheritFdEnvVar + "=" + std::to_string( inheritedFd ) +
							" does not refer to the same inode as lock path" );
				}

				MachineLockClass effectiveClass = MachineLockClass::Exclusive;
				if ( !opts.inheritClassEnvVar.empty() ) {
					if ( const char* clsVal = ::getenv( opts.inheritClassEnvVar.c_str() );
						 clsVal != nullptr && clsVal[0] != '\0' ) {
						const auto parsedClass = detail::parseLockClass( clsVal );
						if ( !parsedClass.has_value() ) {
							return machineLockErr<MachineLock>(
								MachineLockErrorCode::InheritedFdInvalid, lockPath.string(),
								opts.inheritClassEnvVar + "='" + std::string( clsVal ) +
									"' is not 'exclusive' or 'shared'" );
						}
						effectiveClass = *parsedClass;
					}
				}
				if ( opts.lockClass == MachineLockClass::Exclusive &&
					 effectiveClass == MachineLockClass::Shared ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::ClassEscalationDenied, lockPath.string(),
						"a shared inherited job cannot acquire an exclusive lock" );
				}

				// Re-affirm advisory lock on the inherited descriptor in the inherited class
				// (never downgrade an exclusive outer lock when inner asks for shared).
				const int lockErr = ( opts.backend == MachineLockBackend::Flock )
										? detail::lockFlockLoop( inheritedFd, effectiveClass, nonBlocking )
										: detail::lockFcntlLoop( inheritedFd, effectiveClass, nonBlocking );
				if ( lockErr != 0 ) {
					const auto code = ( lockErr == EWOULDBLOCK || lockErr == EAGAIN || lockErr == EACCES )
										  ? MachineLockErrorCode::AlreadyLocked
										  : MachineLockErrorCode::IoError;
					return machineLockErr<MachineLock>(
						code, lockPath.string(),
						std::string( "failed to reaffirm inherited lock: " ) + std::strerror( lockErr ) );
				}

				// Run active-editor and memory guards after reaffirming inheritance.
				if ( auto guard = runAdmissionGuards( opts ); !guard ) {
					return machineLockErr<MachineLock>( std::move( guard ).error() );
				}

				const detail::InodeKey key{ static_cast<uint64_t>( inheritedSt.st_dev ),
											static_cast<uint64_t>( inheritedSt.st_ino ) };
				return machineLockOk<MachineLock>(
					MachineLock( inheritedFd, /*ownsFd=*/false, /*inherited=*/true,
								 /*registeredLocalFcntl=*/false, opts.backend, effectiveClass, key, lockPath ) );
			}
		}

		// 2. For POSIX fcntl backend, check same-process contention via stat() BEFORE ::open()
		// so we never open and immediately close an fd to an already-locked inode.
		detail::InodeKey reservedKey{};
		bool reservedLocal = false;
		if ( opts.backend == MachineLockBackend::Fcntl ) {
			struct stat preSt{};
			if ( ::stat( lockPath.c_str(), &preSt ) == 0 ) {
				const detail::InodeKey preKey{ static_cast<uint64_t>( preSt.st_dev ),
											   static_cast<uint64_t>( preSt.st_ino ) };
				if ( !detail::LocalFcntlRegistry::instance().tryReserve( preKey, opts.lockClass ) ) {
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::AlreadyLocked, lockPath.string(),
						"lock is already held in this process via POSIX fcntl" );
				}
				reservedKey = preKey;
				reservedLocal = true;
			}
		}

		// 3. Open lock file (O_RDWR | O_CREAT | O_CLOEXEC).
		const int openFlags = O_RDWR | O_CREAT | O_CLOEXEC;
		const int fd = ::open( lockPath.c_str(), openFlags, 0644 );
		if ( fd < 0 ) {
			if ( reservedLocal ) {
				detail::LocalFcntlRegistry::instance().release( reservedKey, opts.lockClass );
			}
			return machineLockErr<MachineLock>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "open() failed: " ) + std::strerror( errno ) );
		}

		struct stat openedSt{};
		if ( ::fstat( fd, &openedSt ) != 0 ) {
			const int err = errno;
			::close( fd );
			if ( reservedLocal ) {
				detail::LocalFcntlRegistry::instance().release( reservedKey, opts.lockClass );
			}
			return machineLockErr<MachineLock>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "fstat() failed: " ) + std::strerror( err ) );
		}
		const detail::InodeKey openedKey{ static_cast<uint64_t>( openedSt.st_dev ),
										  static_cast<uint64_t>( openedSt.st_ino ) };

		// If the lock file was just created (didn't exist at pre-stat), reserve its inode now.
		if ( opts.backend == MachineLockBackend::Fcntl ) {
			if ( !reservedLocal ) {
				if ( !detail::LocalFcntlRegistry::instance().tryReserve( openedKey, opts.lockClass ) ) {
					::close( fd );
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::AlreadyLocked, lockPath.string(),
						"lock is already held in this process via POSIX fcntl" );
				}
				reservedKey = openedKey;
				reservedLocal = true;
			} else if ( !( reservedKey == openedKey ) ) {
				// File was replaced between pre-stat and open; switch reservation safely.
				detail::LocalFcntlRegistry::instance().release( reservedKey, opts.lockClass );
				if ( !detail::LocalFcntlRegistry::instance().tryReserve( openedKey, opts.lockClass ) ) {
					::close( fd );
					return machineLockErr<MachineLock>(
						MachineLockErrorCode::AlreadyLocked, lockPath.string(),
						"lock is already held in this process via POSIX fcntl" );
				}
				reservedKey = openedKey;
			}
		}

		// 4. Acquire kernel advisory lock.
		const int lockErr = ( opts.backend == MachineLockBackend::Flock )
								? detail::lockFlockLoop( fd, opts.lockClass, nonBlocking )
								: detail::lockFcntlLoop( fd, opts.lockClass, nonBlocking );
		if ( lockErr != 0 ) {
			::close( fd );
			if ( reservedLocal ) {
				detail::LocalFcntlRegistry::instance().release( reservedKey, opts.lockClass );
			}
			const auto code = ( lockErr == EWOULDBLOCK || lockErr == EAGAIN || lockErr == EACCES )
								  ? MachineLockErrorCode::AlreadyLocked
								  : MachineLockErrorCode::IoError;
			return machineLockErr<MachineLock>(
				code, lockPath.string(),
				std::string( ( opts.backend == MachineLockBackend::Flock ) ? "flock() failed: "
																		   : "fcntl() lock failed: " ) +
					std::strerror( lockErr ) );
		}

		// 5. Run active-editor and memory admission guards while holding the lock.
		if ( auto guard = runAdmissionGuards( opts ); !guard ) {
			if ( opts.backend == MachineLockBackend::Flock ) {
				detail::unlockFlockBestEffort( fd );
			} else {
				detail::unlockFcntlBestEffort( fd );
			}
			::close( fd );
			if ( reservedLocal ) {
				detail::LocalFcntlRegistry::instance().release( reservedKey, opts.lockClass );
			}
			return machineLockErr<MachineLock>( std::move( guard ).error() );
		}

		MachineLock lock( fd, /*ownsFd=*/true, /*inherited=*/false, reservedLocal, opts.backend,
						  opts.lockClass, openedKey, lockPath );
		if ( opts.makeInheritable ) {
			if ( auto inh = lock.setInheritable( true ); !inh ) {
				return machineLockErr<MachineLock>( std::move( inh ).error() );
			}
		}
		return machineLockOk<MachineLock>( std::move( lock ) );
	}

	static MachineLockResult<engine::fx::Unit> runAdmissionGuards( const MachineLockOptions& opts ) {
		if ( !opts.protectedProcesses.empty() ) {
			if ( auto procGuard = checkNoProtectedProcessesRunning( opts.protectedProcesses ); !procGuard ) {
				return procGuard;
			}
		}
		if ( opts.minFreePhysicalGib > 0u ) {
			auto freeGib = queryFreePhysicalMemoryGib();
			if ( !freeGib ) {
				return machineLockErr<engine::fx::Unit>( std::move( freeGib ).error() );
			}
			if ( freeGib.value() < static_cast<double>( opts.minFreePhysicalGib ) ) {
				std::ostringstream oss;
				oss << "only " << freeGib.value() << " GiB free physical RAM; require at least "
					<< opts.minFreePhysicalGib << " GiB";
				return machineLockErr<engine::fx::Unit>( MachineLockErrorCode::InsufficientMemory, {},
														 oss.str() );
			}
		}
		return machineLockOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	MachineLock() = default;
	MachineLock( const MachineLock& ) = delete;
	MachineLock& operator=( const MachineLock& ) = delete;

	MachineLock( MachineLock&& other ) noexcept
		: fd_( other.fd_ ),
		  ownsFd_( other.ownsFd_ ),
		  inherited_( other.inherited_ ),
		  registeredLocalFcntl_( other.registeredLocalFcntl_ ),
		  backend_( other.backend_ ),
		  lockClass_( other.lockClass_ ),
		  inodeKey_( other.inodeKey_ ),
		  lockPath_( std::move( other.lockPath_ ) ) {
		other.fd_ = -1;
		other.ownsFd_ = false;
		other.inherited_ = false;
		other.registeredLocalFcntl_ = false;
	}

	MachineLock& operator=( MachineLock&& other ) noexcept {
		if ( this != &other ) {
			release();
			fd_ = other.fd_;
			ownsFd_ = other.ownsFd_;
			inherited_ = other.inherited_;
			registeredLocalFcntl_ = other.registeredLocalFcntl_;
			backend_ = other.backend_;
			lockClass_ = other.lockClass_;
			inodeKey_ = other.inodeKey_;
			lockPath_ = std::move( other.lockPath_ );
			other.fd_ = -1;
			other.ownsFd_ = false;
			other.inherited_ = false;
			other.registeredLocalFcntl_ = false;
		}
		return *this;
	}

	~MachineLock() noexcept { release(); }

	[[nodiscard]] static MachineLockResult<MachineLock> acquire( const std::filesystem::path& lockPath,
																 const MachineLockOptions& opts = {} ) {
		return acquireImpl( lockPath, opts, /*nonBlocking=*/false );
	}

	[[nodiscard]] static MachineLockResult<MachineLock> tryAcquire( const std::filesystem::path& lockPath,
																	const MachineLockOptions& opts = {} ) {
		return acquireImpl( lockPath, opts, /*nonBlocking=*/true );
	}

	// Non-blocking inspection of current lock state without disturbing active in-process locks.
	[[nodiscard]] static MachineLockResult<MachineLockState>
	probeLockState( const std::filesystem::path& lockPath,
					MachineLockBackend backend = MachineLockBackend::Flock ) {
		struct stat st{};
		if ( ::stat( lockPath.c_str(), &st ) != 0 ) {
			if ( errno == ENOENT ) {
				return machineLockOk<MachineLockState>( MachineLockState::Free );
			}
			return machineLockErr<MachineLockState>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "stat() failed: " ) + std::strerror( errno ) );
		}
		if ( backend == MachineLockBackend::Fcntl ) {
			const detail::InodeKey key{ static_cast<uint64_t>( st.st_dev ),
										static_cast<uint64_t>( st.st_ino ) };
			const MachineLockState local = detail::LocalFcntlRegistry::instance().localState( key );
			if ( local != MachineLockState::Free ) {
				return machineLockOk<MachineLockState>( local );
			}
			const int probeFd = ::open( lockPath.c_str(), O_RDWR | O_CLOEXEC );
			if ( probeFd < 0 ) {
				return machineLockErr<MachineLockState>(
					MachineLockErrorCode::IoError, lockPath.string(),
					std::string( "open() failed during probe: " ) + std::strerror( errno ) );
			}
			struct flock fl{};
			fl.l_type = F_WRLCK;
			fl.l_whence = SEEK_SET;
			fl.l_start = 0;
			fl.l_len = 0;
			const int rc = ::fcntl( probeFd, F_GETLK, &fl );
			const int savedErr = errno;
			::close( probeFd );
			if ( rc != 0 ) {
				return machineLockErr<MachineLockState>(
					MachineLockErrorCode::IoError, lockPath.string(),
					std::string( "fcntl(F_GETLK) failed: " ) + std::strerror( savedErr ) );
			}
			if ( fl.l_type == F_UNLCK ) {
				return machineLockOk<MachineLockState>( MachineLockState::Free );
			}
			if ( fl.l_type == F_RDLCK ) {
				return machineLockOk<MachineLockState>( MachineLockState::Shared );
			}
			return machineLockOk<MachineLockState>( MachineLockState::Exclusive );
		}

		// Flock backend probe (mirrors Tools/serial-unreal.py held()).
		const int probeFd = ::open( lockPath.c_str(), O_RDWR | O_CLOEXEC );
		if ( probeFd < 0 ) {
			return machineLockErr<MachineLockState>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "open() failed during probe: " ) + std::strerror( errno ) );
		}
		if ( ::flock( probeFd, LOCK_SH | LOCK_NB ) != 0 ) {
			const int err = errno;
			::close( probeFd );
			if ( err == EWOULDBLOCK || err == EAGAIN ) {
				return machineLockOk<MachineLockState>( MachineLockState::Exclusive );
			}
			return machineLockErr<MachineLockState>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "flock(LOCK_SH|LOCK_NB) failed: " ) + std::strerror( err ) );
		}
		if ( ::flock( probeFd, LOCK_EX | LOCK_NB ) != 0 ) {
			const int err = errno;
			detail::unlockFlockBestEffort( probeFd );
			::close( probeFd );
			if ( err == EWOULDBLOCK || err == EAGAIN ) {
				return machineLockOk<MachineLockState>( MachineLockState::Shared );
			}
			return machineLockErr<MachineLockState>(
				MachineLockErrorCode::IoError, lockPath.string(),
				std::string( "flock(LOCK_EX|LOCK_NB) failed: " ) + std::strerror( err ) );
		}
		detail::unlockFlockBestEffort( probeFd );
		::close( probeFd );
		return machineLockOk<MachineLockState>( MachineLockState::Free );
	}

	[[nodiscard]] MachineLockResult<engine::fx::Unit> setInheritable( bool inheritable ) {
		if ( fd_ < 0 ) {
			return machineLockErr<engine::fx::Unit>( MachineLockErrorCode::InvalidArgument,
													 lockPath_.string(), "lock is not held" );
		}
		const int flags = ::fcntl( fd_, F_GETFD );
		if ( flags < 0 ) {
			return machineLockErr<engine::fx::Unit>(
				MachineLockErrorCode::IoError, lockPath_.string(),
				std::string( "fcntl(F_GETFD) failed: " ) + std::strerror( errno ) );
		}
		const int newFlags = inheritable ? ( flags & ~FD_CLOEXEC ) : ( flags | FD_CLOEXEC );
		if ( ::fcntl( fd_, F_SETFD, newFlags ) != 0 ) {
			return machineLockErr<engine::fx::Unit>(
				MachineLockErrorCode::IoError, lockPath_.string(),
				std::string( "fcntl(F_SETFD) failed: " ) + std::strerror( errno ) );
		}
		return machineLockOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] ScopedJobFdEnv exportJobFdEnv(
		std::string fdVar = std::string( kDefaultJobFdEnvVar ),
		std::string classVar = std::string( kDefaultJobClassEnvVar ) ) const {
		if ( fd_ < 0 ) {
			return ScopedJobFdEnv{};
		}
		return ScopedJobFdEnv( fd_, lockClass_, std::move( fdVar ), std::move( classVar ) );
	}

	void release() noexcept {
		if ( fd_ >= 0 && ownsFd_ ) {
			if ( backend_ == MachineLockBackend::Flock ) {
				detail::unlockFlockBestEffort( fd_ );
			} else {
				detail::unlockFcntlBestEffort( fd_ );
			}
			::close( fd_ );
		}
		if ( registeredLocalFcntl_ ) {
			detail::LocalFcntlRegistry::instance().release( inodeKey_, lockClass_ );
		}
		fd_ = -1;
		ownsFd_ = false;
		inherited_ = false;
		registeredLocalFcntl_ = false;
	}

	[[nodiscard]] bool isHeld() const noexcept { return fd_ >= 0; }
	[[nodiscard]] bool isInherited() const noexcept { return inherited_; }
	[[nodiscard]] bool ownsDescriptor() const noexcept { return ownsFd_; }
	[[nodiscard]] int rawFd() const noexcept { return fd_; }
	[[nodiscard]] MachineLockBackend backend() const noexcept { return backend_; }
	[[nodiscard]] MachineLockClass lockClass() const noexcept { return lockClass_; }
	[[nodiscard]] const std::filesystem::path& lockPath() const noexcept { return lockPath_; }
};

} // namespace engine::build
