#pragma once

#include "Engine/Build/DeterministicResourceBroker.h"
#include "Engine/Build/MachineLock.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <limits>
#include <mutex>
#include <optional>
#include <queue>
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
#include <signal.h>
#include <sys/event.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <libkern/OSThermalNotification.h>
#include <mach/mach.h>
#include <notify.h>
#include <sys/sysctl.h>
#endif

namespace engine::build::broker {

// ============================================================================
// Internal Hashing, JSON Escaping & Canonical State Representation
// ============================================================================

namespace detail {

[[nodiscard]] inline uint64_t splitMix64( uint64_t x ) noexcept {
	x += 0x9e3779b97f4a7c15ull;
	x = ( x ^ ( x >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	x = ( x ^ ( x >> 27u ) ) * 0x94d049bb133111ebull;
	return x ^ ( x >> 31u );
}

inline void hashCombine64( uint64_t& seed, uint64_t value ) noexcept {
	seed ^= splitMix64( value + 0x9e3779b97f4a7c15ull + ( seed << 6u ) + ( seed >> 2u ) );
}

[[nodiscard]] inline std::string toHex64( uint64_t value ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out( 16u, '0' );
	for ( size_t i = 0u; i < 16u; ++i ) {
		out[15u - i] = kHex[value & 0xFu];
		value >>= 4u;
	}
	return out;
}

[[nodiscard]] inline std::string escapeJsonString( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 8u );
	static constexpr char kHex[] = "0123456789abcdef";
	for ( const char ch : input ) {
		const unsigned char u = static_cast<unsigned char>( ch );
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
				if ( u < 0x20u ) {
					out.append( "\\u00" );
					out.push_back( kHex[( u >> 4u ) & 0xFu] );
					out.push_back( kHex[u & 0xFu] );
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	return out;
}

struct NormLease {
	uint32_t normId = 0u;
	uint32_t normRootId = 0u;
	uint32_t normParentId = 0u;
	uint32_t clientId = 0u;
	uint32_t nestedDepth = 0u;
	JobClass jobClass = JobClass::Shared;
	LeaseState leaseState = LeaseState::Running;
	uint32_t chargedGpu = 0u;
	uint32_t chargedCpu = 0u;
	uint64_t chargedMemMib = 0u;
	uint32_t budgetGpu = 0u;
	uint32_t budgetCpu = 0u;
	uint64_t budgetMemMib = 0u;

	[[nodiscard]] constexpr bool operator==( const NormLease& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const NormLease& ) const noexcept = default;
};

struct NormWait {
	uint32_t clientId = 0u;
	JobClass jobClass = JobClass::Shared;
	uint32_t gpuSlots = 0u;
	uint32_t cpuSlots = 0u;
	uint64_t memoryMib = 0u;
	uint32_t age = 0u;

	[[nodiscard]] constexpr bool operator==( const NormWait& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const NormWait& ) const noexcept = default;
};

struct CanonicalBrokerState {
	ThermalState thermalState = ThermalState::Nominal;
	uint32_t usedGpu = 0u;
	uint32_t usedCpu = 0u;
	uint64_t usedMemMib = 0u;
	std::vector<NormLease> leases{};
	std::vector<NormWait> waitQueue{};

	[[nodiscard]] bool operator==( const CanonicalBrokerState& ) const = default;

	[[nodiscard]] uint64_t computeHash() const noexcept {
		uint64_t h = 0x517cc1b727220a95ull;
		hashCombine64( h, static_cast<uint64_t>( thermalState ) );
		hashCombine64( h, usedGpu );
		hashCombine64( h, usedCpu );
		hashCombine64( h, usedMemMib );
		hashCombine64( h, leases.size() );
		for ( const auto& l : leases ) {
			hashCombine64( h, l.normId );
			hashCombine64( h, l.normRootId );
			hashCombine64( h, l.normParentId );
			hashCombine64( h, l.clientId );
			hashCombine64( h, l.nestedDepth );
			hashCombine64( h, ( static_cast<uint64_t>( l.jobClass ) << 8u ) |
								  static_cast<uint64_t>( l.leaseState ) );
			hashCombine64( h, ( static_cast<uint64_t>( l.chargedGpu ) << 32u ) | l.chargedCpu );
			hashCombine64( h, l.chargedMemMib );
			hashCombine64( h, ( static_cast<uint64_t>( l.budgetGpu ) << 32u ) | l.budgetCpu );
			hashCombine64( h, l.budgetMemMib );
		}
		hashCombine64( h, waitQueue.size() );
		for ( const auto& w : waitQueue ) {
			hashCombine64( h, w.clientId );
			hashCombine64( h, static_cast<uint64_t>( w.jobClass ) );
			hashCombine64( h, ( static_cast<uint64_t>( w.gpuSlots ) << 32u ) | w.cpuSlots );
			hashCombine64( h, w.memoryMib );
			hashCombine64( h, w.age );
		}
		return splitMix64( h );
	}
};

struct CanonicalBrokerStateHash {
	[[nodiscard]] size_t operator()( const CanonicalBrokerState& state ) const noexcept {
		return static_cast<size_t>( state.computeHash() );
	}
};

// Client-independent lease tree shape for deterministic canonical ordering under symmetry reduction.
struct LeaseTreeShape {
	JobClass jobClass = JobClass::Shared;
	LeaseState leaseState = LeaseState::Running;
	uint32_t chargedGpu = 0u;
	uint32_t chargedCpu = 0u;
	uint64_t chargedMemMib = 0u;
	uint32_t budgetGpu = 0u;
	uint32_t budgetCpu = 0u;
	uint64_t budgetMemMib = 0u;
	uint32_t fixedClientRank = std::numeric_limits<uint32_t>::max();
	std::vector<LeaseTreeShape> children{};

	[[nodiscard]] bool operator<( const LeaseTreeShape& o ) const {
		if ( fixedClientRank != o.fixedClientRank ) {
			return fixedClientRank < o.fixedClientRank;
		}
		if ( jobClass != o.jobClass ) {
			return jobClass < o.jobClass;
		}
		if ( leaseState != o.leaseState ) {
			return leaseState < o.leaseState;
		}
		if ( chargedGpu != o.chargedGpu ) {
			return chargedGpu < o.chargedGpu;
		}
		if ( chargedCpu != o.chargedCpu ) {
			return chargedCpu < o.chargedCpu;
		}
		if ( chargedMemMib != o.chargedMemMib ) {
			return chargedMemMib < o.chargedMemMib;
		}
		if ( budgetGpu != o.budgetGpu ) {
			return budgetGpu < o.budgetGpu;
		}
		if ( budgetCpu != o.budgetCpu ) {
			return budgetCpu < o.budgetCpu;
		}
		if ( budgetMemMib != o.budgetMemMib ) {
			return budgetMemMib < o.budgetMemMib;
		}
		return children < o.children;
	}
};

[[nodiscard]] inline bool setNonBlockingAndCloexec( int fd ) noexcept {
	const int fdFlags = ::fcntl( fd, F_GETFD );
	if ( fdFlags < 0 || ::fcntl( fd, F_SETFD, fdFlags | FD_CLOEXEC ) != 0 ) {
		return false;
	}
	const int flFlags = ::fcntl( fd, F_GETFL );
	if ( flFlags < 0 || ::fcntl( fd, F_SETFL, flFlags | O_NONBLOCK ) != 0 ) {
		return false;
	}
	return true;
}

inline void disableSigpipe( int fd ) noexcept {
#if defined( SO_NOSIGPIPE )
	const int one = 1;
	(void)::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &one, static_cast<socklen_t>( sizeof( one ) ) );
#else
	(void)fd;
#endif
}

[[nodiscard]] inline bool pollFdWait( int fd, short events, uint32_t timeoutMs ) noexcept {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
	for ( ;; ) {
		const auto now = std::chrono::steady_clock::now();
		if ( now >= deadline ) {
			return false;
		}
		const auto remainMs =
			std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count();
		const int waitMs = static_cast<int>( std::max<int64_t>( 1, std::min<int64_t>( remainMs, 60000 ) ) );
		struct pollfd pfd{};
		pfd.fd = fd;
		pfd.events = events;
		const int rc = ::poll( &pfd, 1u, waitMs );
		if ( rc > 0 ) {
			return true;
		}
		if ( rc < 0 && errno == EINTR ) {
			continue;
		}
		return false;
	}
}

[[nodiscard]] inline bool writeAllWithTimeout( int fd, std::string_view data, uint32_t timeoutMs ) noexcept {
	size_t sent = 0u;
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
	while ( sent < data.size() ) {
		const ssize_t n = ::write( fd, data.data() + sent, data.size() - sent );
		if ( n > 0 ) {
			sent += static_cast<size_t>( n );
			continue;
		}
		if ( n < 0 && errno == EINTR ) {
			continue;
		}
		if ( n < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK ) ) {
			const auto now = std::chrono::steady_clock::now();
			if ( now >= deadline ) {
				return false;
			}
			const auto rem =
				std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count();
			if ( !pollFdWait( fd, POLLOUT, static_cast<uint32_t>( std::max<int64_t>( 1, rem ) ) ) ) {
				return false;
			}
			continue;
		}
		return false;
	}
	return true;
}

} // namespace detail

// ============================================================================
// Native macOS Host Probes (Mach Free RAM, Darwin Thermal Pressure, Editor Guard)
// ============================================================================

[[nodiscard]] inline BrokerResult<HostMemoryInfo> queryHostMemoryInfo() {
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
		return brokerErr<HostMemoryInfo>( BrokerErrorCode::SystemQueryFailed,
										  "Mach host_page_size/host_statistics64 failed" );
	}
	const uint64_t freePages = static_cast<uint64_t>( vmStats.free_count );
	const uint64_t pageBytes = static_cast<uint64_t>( pageSize );
	const uint64_t freeMib = ( freePages * pageBytes ) / ( 1024ull * 1024ull );
	return brokerOk<HostMemoryInfo>( HostMemoryInfo{ freeMib, pageBytes, freePages } );
#else
	return brokerErr<HostMemoryInfo>( BrokerErrorCode::SystemQueryFailed,
									  "Mach host_statistics64 is only supported on macOS" );
#endif
}

// Queries macOS Darwin thermal pressure level (same underlying kernel state read by
// NSProcessInfo.thermalState) in pure C++20 without Objective-C or shell spawns.
[[nodiscard]] inline BrokerResult<HostThermalInfo> queryHostThermalInfo() {
#if defined( __APPLE__ )
	int token = NOTIFY_TOKEN_INVALID;
	const uint32_t regRc = ::notify_register_check( kOSThermalNotificationPressureLevelName, &token );
	if ( regRc != NOTIFY_STATUS_OK || token == NOTIFY_TOKEN_INVALID ) {
		return brokerErr<HostThermalInfo>( BrokerErrorCode::SystemQueryFailed,
										   "notify_register_check(thermalpressurelevel) failed with code " +
											   std::to_string( regRc ) );
	}
	uint64_t level = 0u;
	const uint32_t getRc = ::notify_get_state( token, &level );
	(void)::notify_cancel( token );
	if ( getRc != NOTIFY_STATUS_OK ) {
		return brokerErr<HostThermalInfo>( BrokerErrorCode::SystemQueryFailed,
										   "notify_get_state(thermalpressurelevel) failed with code " +
											   std::to_string( getRc ) );
	}
	const ThermalState st = ( level == static_cast<uint64_t>( kOSThermalPressureLevelNominal ) )
								? ThermalState::Nominal
								: ThermalState::Elevated;
	return brokerOk<HostThermalInfo>( HostThermalInfo{ st, level } );
#else
	return brokerOk<HostThermalInfo>( HostThermalInfo{ ThermalState::Nominal, 0u } );
#endif
}

[[nodiscard]] inline BrokerResult<std::vector<engine::build::RunningProcessInfo>>
findActiveExternalEditors( const std::vector<std::string>& processNames, bool excludeSelf = true ) {
	auto res = engine::build::findActiveProtectedProcesses( processNames, excludeSelf );
	if ( !res ) {
		return brokerErr<std::vector<engine::build::RunningProcessInfo>>( BrokerErrorCode::SystemQueryFailed,
																		  res.error().format() );
	}
	return brokerOk<std::vector<engine::build::RunningProcessInfo>>( std::move( res ).value() );
}

[[nodiscard]] inline BrokerResult<engine::fx::Unit>
checkExternalEditorGuard( const std::vector<std::string>& processNames, bool excludeSelf = true ) {
	auto matches = findActiveExternalEditors( processNames, excludeSelf );
	if ( !matches ) {
		return brokerErr<engine::fx::Unit>( std::move( matches ).error() );
	}
	if ( !matches.value().empty() ) {
		std::ostringstream oss;
		oss << "external editor process active: ";
		for ( size_t i = 0u; i < matches.value().size(); ++i ) {
			if ( i > 0u ) {
				oss << ", ";
			}
			oss << matches.value()[i].name << " (pid " << matches.value()[i].pid << ')';
		}
		return brokerErr<engine::fx::Unit>( BrokerErrorCode::ExternalGuardBlocked, oss.str() );
	}
	return brokerOk<engine::fx::Unit>( engine::fx::Unit{} );
}

// ============================================================================
// Production Deterministic Multi-Resource State Machine
//
// Zero wall-clock dependencies: every transition is a pure deterministic
// function of (state, event) using monotonic sequence counters only.
// ============================================================================

class ResourceBrokerStateMachine {
	DeterministicResourceBrokerConfig config_{};
	FaultInjectionMode faultMode_ = FaultInjectionMode::None;
	uint64_t nextTicketSeq_ = 1u;
	uint64_t nextLeaseId_ = 1u;
	uint32_t usedGpu_ = 0u;
	uint32_t usedCpu_ = 0u;
	uint64_t usedMemMib_ = 0u;
	ThermalState thermalState_ = ThermalState::Nominal;
	std::vector<LeaseRecord> activeLeases_{};
	std::vector<WaitTicket> waitQueue_{};

	[[nodiscard]] const LeaseRecord* findLeasePtr( uint64_t leaseId ) const noexcept {
		for ( const auto& lease : activeLeases_ ) {
			if ( lease.leaseId == leaseId ) {
				return &lease;
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool hasActiveQuietMeasurementInternal() const noexcept {
		for ( const auto& lease : activeLeases_ ) {
			if ( !lease.isNested() && lease.jobClass == JobClass::QuietMeasurement && lease.isRunning() ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] bool hasActiveExclusiveInternal() const noexcept {
		for ( const auto& lease : activeLeases_ ) {
			if ( !lease.isNested() && lease.jobClass == JobClass::Exclusive && lease.isRunning() ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] bool canAdmitRoot( JobClass jobClass, uint32_t gpuSlots, uint32_t cpuSlots,
									 uint64_t memoryMib ) const noexcept {
		if ( hasActiveQuietMeasurementInternal() || hasActiveExclusiveInternal() ) {
			return false;
		}
		if ( jobClass == JobClass::Exclusive ) {
			if ( !activeLeases_.empty() ) {
				return false;
			}
			return gpuSlots <= config_.maxGpuSlots && cpuSlots <= config_.maxSharedCpuSlots &&
				   memoryMib <= config_.maxManagedMemoryMib;
		}
		if ( jobClass == JobClass::QuietMeasurement ) {
			if ( config_.enableThermalNominalGate && thermalState_ != ThermalState::Nominal ) {
				return false;
			}
			if ( !config_.enableQuietMeasurementSuspend && !activeLeases_.empty() ) {
				return false;
			}
			return ( usedGpu_ + gpuSlots <= config_.maxGpuSlots ) &&
				   ( usedCpu_ + cpuSlots <= config_.maxSharedCpuSlots ) &&
				   ( usedMemMib_ + memoryMib <= config_.maxManagedMemoryMib );
		}
		// JobClass::Shared: multi-resource concurrent admission (no global lock!).
		return ( usedGpu_ + gpuSlots <= config_.maxGpuSlots ) &&
			   ( usedCpu_ + cpuSlots <= config_.maxSharedCpuSlots ) &&
			   ( usedMemMib_ + memoryMib <= config_.maxManagedMemoryMib );
	}

	uint64_t admitRootLeaseInternal( uint64_t ticketSeq, uint32_t clientId, JobClass jobClass,
									 uint32_t gpuSlots, uint32_t cpuSlots, uint64_t memoryMib, int32_t pgid,
									 const std::string& label, std::vector<uint64_t>& suspendedOut ) {
		// Scoped QuietMeasurement atomically suspends all currently Running leases (SIGSTOP).
		if ( jobClass == JobClass::QuietMeasurement && config_.enableQuietMeasurementSuspend ) {
			for ( auto& existing : activeLeases_ ) {
				if ( existing.leaseState == LeaseState::Running ) {
					existing.leaseState = LeaseState::Suspended;
					suspendedOut.push_back( existing.leaseId );
				}
			}
		}

		const uint64_t leaseId = nextLeaseId_++;
		LeaseRecord rec{};
		rec.leaseId = leaseId;
		rec.rootLeaseId = leaseId;
		rec.parentLeaseId = 0u;
		rec.ticketSeq = ticketSeq;
		rec.clientId = clientId;
		rec.nestedDepth = 0u;
		rec.jobClass = jobClass;
		rec.leaseState = LeaseState::Running;
		rec.chargedGpuSlots = gpuSlots;
		rec.chargedCpuSlots = cpuSlots;
		rec.chargedMemoryMib = memoryMib;
		rec.budgetGpuSlots = gpuSlots;
		rec.budgetCpuSlots = cpuSlots;
		rec.budgetMemoryMib = memoryMib;
		rec.pgid = pgid;
		rec.label = label;

		usedGpu_ += gpuSlots;
		usedCpu_ += cpuSlots;
		usedMemMib_ += memoryMib;
		activeLeases_.push_back( std::move( rec ) );
		return leaseId;
	}

	void resumeAllSuspendedInternal( std::vector<uint64_t>& resumedOut ) {
		for ( auto& lease : activeLeases_ ) {
			if ( lease.leaseState == LeaseState::Suspended ) {
				lease.leaseState = LeaseState::Running;
				resumedOut.push_back( lease.leaseId );
			}
		}
	}

	void tryAdmitQueue( std::vector<uint64_t>& admittedOut, std::vector<uint64_t>& suspendedOut,
						uint32_t& backfillBypassCountOut ) {
		while ( !waitQueue_.empty() ) {
			if ( hasActiveQuietMeasurementInternal() || hasActiveExclusiveInternal() ) {
				break;
			}

			bool admittedAny = false;
			const bool agingBackfillEnabled = config_.enableAgingBackfill;
			const bool agingHardBoundEnabled = ( faultMode_ != FaultInjectionMode::DisableAgingBound );

			for ( size_t i = 0u; i < waitQueue_.size(); ++i ) {
				if ( i > 0u ) {
					if ( !agingBackfillEnabled ) {
						if ( config_.enableExclusiveFifoBarrier ) {
							break;
						}
					} else if ( agingHardBoundEnabled ) {
						bool blockedByAgingReservation = false;
						for ( size_t k = 0u; k < i; ++k ) {
							if ( waitQueue_[k].age >= config_.maxStarvationAge ) {
								blockedByAgingReservation = true;
								break;
							}
						}
						if ( blockedByAgingReservation ) {
							break;
						}
					}
				}

				const WaitTicket candidate = waitQueue_[i];
				if ( !canAdmitRoot( candidate.jobClass, candidate.gpuSlots, candidate.cpuSlots,
									candidate.memoryMib ) ) {
					continue;
				}

				if ( i > 0u ) {
					backfillBypassCountOut += static_cast<uint32_t>( i );
					for ( size_t k = 0u; k < i; ++k ) {
						if ( faultMode_ == FaultInjectionMode::DisableAgingBound ) {
							if ( waitQueue_[k].age <= config_.maxStarvationAge ) {
								++waitQueue_[k].age;
							}
						} else {
							++waitQueue_[k].age;
						}
					}
				}

				waitQueue_.erase( waitQueue_.begin() + static_cast<std::ptrdiff_t>( i ) );
				const uint64_t newLeaseId = admitRootLeaseInternal(
					candidate.ticketId, candidate.clientId, candidate.jobClass, candidate.gpuSlots,
					candidate.cpuSlots, candidate.memoryMib, candidate.pgid, candidate.label, suspendedOut );
				admittedOut.push_back( newLeaseId );
				admittedAny = true;
				break;
			}

			if ( !admittedAny ) {
				break;
			}
		}
	}

	BrokerTransitionResult removeLeaseSubtree( uint64_t leaseId, bool isCrashReap ) {
		BrokerTransitionResult res{};
		const LeaseRecord* target = findLeasePtr( leaseId );
		if ( target == nullptr ) {
			res.status = BrokerStatus::NotFound;
			res.detail = "lease not found";
			return res;
		}
		// Note: An in-flight release RPC written right before SIGSTOP delivery (or from a
		// lease without a process group) is safely honored here so completed leases never
		// linger; the formal model checker only enables normal Release on Running leases so
		// missing-SIGCONT faults remain trapped and caught by DeadlockFreedom + QuietSigcontRecovery.

		std::unordered_set<uint64_t> toRemove;
		toRemove.insert( leaseId );
		bool expanded = true;
		while ( expanded ) {
			expanded = false;
			for ( const auto& lease : activeLeases_ ) {
				if ( lease.parentLeaseId != 0u && toRemove.contains( lease.parentLeaseId ) &&
					 !toRemove.contains( lease.leaseId ) ) {
					toRemove.insert( lease.leaseId );
					expanded = true;
				}
			}
		}

		bool removedQuietRoot = false;
		std::vector<LeaseRecord> remaining;
		remaining.reserve( activeLeases_.size() );
		for ( auto& lease : activeLeases_ ) {
			if ( toRemove.contains( lease.leaseId ) ) {
				res.reapedLeaseIds.push_back( lease.leaseId );
				if ( !lease.isNested() && lease.jobClass == JobClass::QuietMeasurement ) {
					removedQuietRoot = true;
				}
				const bool injectLeak = ( isCrashReap && faultMode_ == FaultInjectionMode::LeakOnCrash );
				if ( !injectLeak ) {
					usedGpu_ -= lease.chargedGpuSlots;
					usedCpu_ -= lease.chargedCpuSlots;
					usedMemMib_ -= lease.chargedMemoryMib;
				}
			} else {
				remaining.push_back( std::move( lease ) );
			}
		}
		activeLeases_ = std::move( remaining );

		if ( removedQuietRoot ) {
			const bool injectForgetSigcont =
				( isCrashReap && faultMode_ == FaultInjectionMode::ForgetSigcontOnQuietCrash );
			if ( !injectForgetSigcont ) {
				resumeAllSuspendedInternal( res.resumedLeaseIds );
			}
		}

		tryAdmitQueue( res.admittedLeaseIds, res.suspendedLeaseIds, res.backfillBypassCount );

		res.status = isCrashReap ? BrokerStatus::Reaped : BrokerStatus::Released;
		res.leaseId = leaseId;
		res.detail = isCrashReap ? "reaped lease subtree" : "released lease subtree";
		return res;
	}

public:
	explicit ResourceBrokerStateMachine( DeterministicResourceBrokerConfig config = {},
										 FaultInjectionMode faultMode = FaultInjectionMode::None )
		: config_( std::move( config ) ), faultMode_( faultMode ) {}

	[[nodiscard]] const DeterministicResourceBrokerConfig& config() const noexcept { return config_; }
	[[nodiscard]] FaultInjectionMode faultMode() const noexcept { return faultMode_; }
	[[nodiscard]] uint64_t nextTicketSeq() const noexcept { return nextTicketSeq_; }
	[[nodiscard]] uint64_t nextLeaseId() const noexcept { return nextLeaseId_; }
	[[nodiscard]] uint32_t usedGpuSlots() const noexcept { return usedGpu_; }
	[[nodiscard]] uint32_t usedCpuSlots() const noexcept { return usedCpu_; }
	[[nodiscard]] uint64_t usedMemoryMib() const noexcept { return usedMemMib_; }
	[[nodiscard]] ThermalState thermalState() const noexcept { return thermalState_; }
	[[nodiscard]] const std::vector<LeaseRecord>& activeLeases() const noexcept { return activeLeases_; }
	[[nodiscard]] const std::vector<WaitTicket>& waitQueue() const noexcept { return waitQueue_; }

	[[nodiscard]] bool hasActiveQuietMeasurement() const noexcept {
		return hasActiveQuietMeasurementInternal();
	}
	[[nodiscard]] bool hasActiveExclusive() const noexcept { return hasActiveExclusiveInternal(); }

	[[nodiscard]] size_t activeRootCount() const noexcept {
		size_t n = 0u;
		for ( const auto& l : activeLeases_ ) {
			if ( !l.isNested() ) {
				++n;
			}
		}
		return n;
	}

	[[nodiscard]] size_t suspendedLeaseCount() const noexcept {
		size_t n = 0u;
		for ( const auto& l : activeLeases_ ) {
			if ( l.isSuspended() ) {
				++n;
			}
		}
		return n;
	}

	[[nodiscard]] bool isQuiescentIdle() const noexcept {
		return activeLeases_.empty() && waitQueue_.empty() && usedGpu_ == 0u && usedCpu_ == 0u &&
			   usedMemMib_ == 0u;
	}

	[[nodiscard]] BrokerTransitionResult submit( const ResourceRequest& req ) {
		if ( req.parentLeaseId != 0u ) {
			return submitNested( req );
		}

		BrokerTransitionResult res{};
		uint32_t effectiveGpu = req.gpuSlots;
		const uint32_t effectiveCpu = req.cpuSlots;
		const uint64_t effectiveMem = req.memoryMib;

		if ( req.jobClass == JobClass::QuietMeasurement ) {
			if ( effectiveGpu > config_.maxGpuSlots ) {
				res.status = BrokerStatus::RejectedCapacityExceeded;
				res.detail = "quiet measurement gpu_slots exceeds max_gpu_slots";
				return res;
			}
			// QuietMeasurement always claims exclusive GPU alone (capGpu).
			effectiveGpu = config_.maxGpuSlots;
		} else if ( req.jobClass == JobClass::Exclusive ) {
			if ( effectiveGpu == 0u && effectiveCpu == 0u ) {
				res.status = BrokerStatus::RejectedInvalid;
				res.detail = "exclusive request must declare at least one GPU or CPU slot";
				return res;
			}
		} else {
			if ( effectiveGpu == 0u && effectiveCpu == 0u && effectiveMem == 0u ) {
				res.status = BrokerStatus::RejectedInvalid;
				res.detail = "shared request must declare non-zero resource demand";
				return res;
			}
		}

		if ( effectiveGpu > config_.maxGpuSlots || effectiveCpu > config_.maxSharedCpuSlots ||
			 effectiveMem > config_.maxManagedMemoryMib ) {
			res.status = BrokerStatus::RejectedCapacityExceeded;
			res.detail = "request exceeds broker resource capacity";
			return res;
		}

		if ( waitQueue_.empty() &&
			 canAdmitRoot( req.jobClass, effectiveGpu, effectiveCpu, effectiveMem ) ) {
			const uint64_t ticketSeq = nextTicketSeq_++;
			const uint64_t leaseId =
				admitRootLeaseInternal( ticketSeq, req.clientId, req.jobClass, effectiveGpu, effectiveCpu,
										effectiveMem, req.pgid, req.label, res.suspendedLeaseIds );
			res.status = BrokerStatus::Admitted;
			res.leaseId = leaseId;
			res.ticketId = ticketSeq;
			res.admittedLeaseIds.push_back( leaseId );
			res.detail = "admitted immediately";
			return res;
		}

		if ( waitQueue_.size() >= config_.maxWaitQueueDepth ) {
			res.status = BrokerStatus::RejectedQueueFull;
			res.detail = "wait queue reached max_wait_queue_depth";
			return res;
		}

		const uint64_t ticketId = nextTicketSeq_++;
		WaitTicket ticket{};
		ticket.ticketId = ticketId;
		ticket.clientId = req.clientId;
		ticket.jobClass = req.jobClass;
		ticket.gpuSlots = effectiveGpu;
		ticket.cpuSlots = effectiveCpu;
		ticket.memoryMib = effectiveMem;
		ticket.age = 0u;
		ticket.pgid = req.pgid;
		ticket.label = req.label;
		waitQueue_.push_back( std::move( ticket ) );

		tryAdmitQueue( res.admittedLeaseIds, res.suspendedLeaseIds, res.backfillBypassCount );

		// Check whether this newly submitted ticket was immediately backfilled/admitted.
		for ( const uint64_t admittedId : res.admittedLeaseIds ) {
			if ( const LeaseRecord* lease = findLeasePtr( admittedId );
				 lease != nullptr && lease->ticketSeq == ticketId ) {
				res.status = BrokerStatus::Admitted;
				res.leaseId = admittedId;
				res.ticketId = ticketId;
				res.detail = ( res.backfillBypassCount > 0u ) ? "admitted via zero-HOL backfill"
															  : "admitted from queue";
				return res;
			}
		}

		res.status = BrokerStatus::Queued;
		res.ticketId = ticketId;
		res.detail = "queued awaiting resources or thermal nominal gate";
		return res;
	}

	[[nodiscard]] BrokerTransitionResult submitNested( const ResourceRequest& req ) {
		BrokerTransitionResult res{};
		if ( req.parentLeaseId == 0u ) {
			res.status = BrokerStatus::RejectedInvalid;
			res.detail = "nested request requires non-zero parentLeaseId";
			return res;
		}
		const LeaseRecord* parent = findLeasePtr( req.parentLeaseId );
		if ( parent == nullptr ) {
			res.status = BrokerStatus::NotFound;
			res.detail = "parent lease not found";
			return res;
		}
		if ( parent->isSuspended() ) {
			res.status = BrokerStatus::RejectedInvalid;
			res.detail = "cannot create nested lease while parent lease is suspended";
			return res;
		}
		if ( parent->nestedDepth >= config_.maxNestedDepth ) {
			res.status = BrokerStatus::RejectedCapacityExceeded;
			res.detail = "nested lease depth exceeds max_nested_depth";
			return res;
		}

		const bool enforceNonEscalation = ( faultMode_ != FaultInjectionMode::AllowNestedEscalation );
		if ( enforceNonEscalation ) {
			if ( !isAllowedNestedClass( req.jobClass, parent->jobClass ) ) {
				res.status = BrokerStatus::RejectedEscalation;
				res.detail = "nested child jobClass exceeds parent privilege level";
				return res;
			}
			if ( req.gpuSlots > parent->budgetGpuSlots || req.cpuSlots > parent->budgetCpuSlots ||
				 req.memoryMib > parent->budgetMemoryMib ) {
				res.status = BrokerStatus::RejectedEscalation;
				res.detail = "nested child resource budget exceeds parent lease budget";
				return res;
			}
		}

		const uint64_t leaseId = nextLeaseId_++;
		LeaseRecord child{};
		child.leaseId = leaseId;
		child.rootLeaseId = parent->rootLeaseId;
		child.parentLeaseId = parent->leaseId;
		child.ticketSeq = 0u;
		child.clientId = req.clientId;
		child.nestedDepth = parent->nestedDepth + 1u;
		child.jobClass = req.jobClass;
		child.leaseState = parent->leaseState;
		// Nested leases inherit parent's already-charged capacity at 0 extra slot cost.
		child.chargedGpuSlots = 0u;
		child.chargedCpuSlots = 0u;
		child.chargedMemoryMib = 0u;
		child.budgetGpuSlots = req.gpuSlots;
		child.budgetCpuSlots = req.cpuSlots;
		child.budgetMemoryMib = req.memoryMib;
		child.pgid = req.pgid;
		child.label = req.label;

		activeLeases_.push_back( std::move( child ) );
		res.status = BrokerStatus::Admitted;
		res.leaseId = leaseId;
		res.admittedLeaseIds.push_back( leaseId );
		res.detail = "nested lease admitted at zero extra slot cost";
		return res;
	}

	[[nodiscard]] BrokerTransitionResult release( uint64_t leaseId ) {
		return removeLeaseSubtree( leaseId, /*isCrashReap=*/false );
	}

	[[nodiscard]] BrokerTransitionResult reapHolder( uint64_t leaseId ) {
		return removeLeaseSubtree( leaseId, /*isCrashReap=*/true );
	}

	[[nodiscard]] BrokerTransitionResult cancelWaiter( uint64_t ticketId ) {
		BrokerTransitionResult res{};
		auto it = std::find_if( waitQueue_.begin(), waitQueue_.end(),
								[ticketId]( const WaitTicket& t ) { return t.ticketId == ticketId; } );
		if ( it == waitQueue_.end() ) {
			res.status = BrokerStatus::NotFound;
			res.detail = "wait ticket not found";
			return res;
		}
		waitQueue_.erase( it );
		tryAdmitQueue( res.admittedLeaseIds, res.suspendedLeaseIds, res.backfillBypassCount );
		res.status = BrokerStatus::Reaped;
		res.ticketId = ticketId;
		res.detail = "wait ticket cancelled";
		return res;
	}

	[[nodiscard]] BrokerTransitionResult setThermalState( ThermalState newState ) {
		BrokerTransitionResult res{};
		thermalState_ = newState;

		if ( newState == ThermalState::Elevated && config_.enableThermalNominalGate ) {
			uint64_t runningQuietId = 0u;
			for ( const auto& lease : activeLeases_ ) {
				if ( !lease.isNested() && lease.jobClass == JobClass::QuietMeasurement && lease.isRunning() ) {
					runningQuietId = lease.leaseId;
					break;
				}
			}
			if ( runningQuietId != 0u ) {
				BrokerTransitionResult preempted = removeLeaseSubtree( runningQuietId, /*isCrashReap=*/false );
				preempted.status = BrokerStatus::ThermalPreempted;
				preempted.detail = "quiet measurement preempted due to elevated thermal state; suspended jobs resumed";
				return preempted;
			}
		}

		if ( newState == ThermalState::Nominal ) {
			tryAdmitQueue( res.admittedLeaseIds, res.suspendedLeaseIds, res.backfillBypassCount );
		}

		res.status = BrokerStatus::Released;
		res.detail = std::string( "thermal state set to " ) + std::string( thermalStateName( newState ) );
		return res;
	}

	[[nodiscard]] BrokerTransitionResult applyEvent( const BrokerEvent& ev ) {
		switch ( ev.kind ) {
			case BrokerEventKind::Submit: {
				ResourceRequest req{};
				req.jobClass = ev.jobClass;
				req.gpuSlots = ev.gpuSlots;
				req.cpuSlots = ev.cpuSlots;
				req.memoryMib = ev.memoryMib;
				req.parentLeaseId = 0u;
				req.clientId = ev.clientId;
				req.label = ev.label;
				return submit( req );
			}
			case BrokerEventKind::NestedRequest: {
				ResourceRequest req{};
				req.jobClass = ev.jobClass;
				req.gpuSlots = ev.gpuSlots;
				req.cpuSlots = ev.cpuSlots;
				req.memoryMib = ev.memoryMib;
				req.parentLeaseId = ev.targetId;
				req.clientId = ev.clientId;
				req.label = ev.label;
				return submitNested( req );
			}
			case BrokerEventKind::Release:
				return release( ev.targetId );
			case BrokerEventKind::CrashReap:
				return reapHolder( ev.targetId );
			case BrokerEventKind::CancelWaiter:
				return cancelWaiter( ev.targetId );
			case BrokerEventKind::SetThermalState:
				return setThermalState( ev.thermalState );
		}
		return BrokerTransitionResult{};
	}

	[[nodiscard]] detail::CanonicalBrokerState canonicalize( bool symmetryReduce = false ) const {
		detail::CanonicalBrokerState out{};
		out.thermalState = thermalState_;
		out.usedGpu = usedGpu_;
		out.usedCpu = usedCpu_;
		out.usedMemMib = usedMemMib_;

		std::unordered_map<uint32_t, uint32_t> clientMap;
		uint32_t nextCanonClient = 0u;
		auto mapClient = [&]( uint32_t rawClient ) -> uint32_t {
			if ( !symmetryReduce ) {
				return rawClient;
			}
			auto [it, inserted] = clientMap.emplace( rawClient, nextCanonClient );
			if ( inserted ) {
				++nextCanonClient;
			}
			return it->second;
		};

		// Wait queue is totally ordered in FIFO arrival order; assign canonical client IDs
		// along wait queue first so queued ordering uniquely anchors client ranks.
		out.waitQueue.reserve( waitQueue_.size() );
		for ( const auto& w : waitQueue_ ) {
			detail::NormWait nw{};
			nw.clientId = mapClient( w.clientId );
			nw.jobClass = w.jobClass;
			nw.gpuSlots = w.gpuSlots;
			nw.cpuSlots = w.cpuSlots;
			nw.memoryMib = w.memoryMib;
			nw.age = w.age;
			out.waitQueue.push_back( nw );
		}

		// Build lease parent -> children index over activeLeases_.
		std::unordered_map<uint64_t, size_t> leaseIdToIdx;
		leaseIdToIdx.reserve( activeLeases_.size() );
		for ( size_t i = 0u; i < activeLeases_.size(); ++i ) {
			leaseIdToIdx.emplace( activeLeases_[i].leaseId, i );
		}
		std::vector<std::vector<size_t>> childrenByIdx( activeLeases_.size() );
		std::vector<size_t> rootIndices;
		for ( size_t i = 0u; i < activeLeases_.size(); ++i ) {
			const uint64_t pid = activeLeases_[i].parentLeaseId;
			if ( pid == 0u ) {
				rootIndices.push_back( i );
			} else if ( const auto it = leaseIdToIdx.find( pid ); it != leaseIdToIdx.end() ) {
				childrenByIdx[it->second].push_back( i );
			} else {
				// Orphaned nested lease (possible only under broken implementation): include at top level
				// so canonical state never hides an orphan defect.
				rootIndices.push_back( i );
			}
		}

		// Compute canonical tree shapes bottom-up for deterministic ordering.
		std::vector<detail::LeaseTreeShape> shapes( activeLeases_.size() );
		std::vector<uint8_t> computed( activeLeases_.size(), 0u );
		std::function<void( size_t )> buildShape = [&]( size_t idx ) {
			if ( computed[idx] != 0u ) {
				return;
			}
			computed[idx] = 1u;
			const LeaseRecord& l = activeLeases_[idx];
			detail::LeaseTreeShape s{};
			s.jobClass = l.jobClass;
			s.leaseState = l.leaseState;
			s.chargedGpu = l.chargedGpuSlots;
			s.chargedCpu = l.chargedCpuSlots;
			s.chargedMemMib = l.chargedMemoryMib;
			s.budgetGpu = l.budgetGpuSlots;
			s.budgetCpu = l.budgetCpuSlots;
			s.budgetMemMib = l.budgetMemoryMib;
			if ( !symmetryReduce ) {
				s.fixedClientRank = l.clientId;
			} else if ( const auto it = clientMap.find( l.clientId ); it != clientMap.end() ) {
				s.fixedClientRank = it->second;
			}
			for ( const size_t ch : childrenByIdx[idx] ) {
				buildShape( ch );
			}
			std::sort( childrenByIdx[idx].begin(), childrenByIdx[idx].end(),
					   [&]( size_t a, size_t b ) { return shapes[a] < shapes[b]; } );
			s.children.reserve( childrenByIdx[idx].size() );
			for ( const size_t ch : childrenByIdx[idx] ) {
				s.children.push_back( shapes[ch] );
			}
			shapes[idx] = std::move( s );
		};

		for ( const size_t rIdx : rootIndices ) {
			buildShape( rIdx );
		}
		std::sort( rootIndices.begin(), rootIndices.end(),
				   [&]( size_t a, size_t b ) { return shapes[a] < shapes[b]; } );

		out.leases.reserve( activeLeases_.size() );
		uint32_t nextNormId = 1u;
		std::function<void( size_t, uint32_t, uint32_t )> emitTree = [&]( size_t idx, uint32_t normParent,
																		  uint32_t normRoot ) {
			const LeaseRecord& l = activeLeases_[idx];
			const uint32_t myId = nextNormId++;
			const uint32_t effRoot = ( normRoot == 0u ) ? myId : normRoot;
			detail::NormLease nl{};
			nl.normId = myId;
			nl.normRootId = effRoot;
			nl.normParentId = normParent;
			nl.clientId = mapClient( l.clientId );
			nl.nestedDepth = l.nestedDepth;
			nl.jobClass = l.jobClass;
			nl.leaseState = l.leaseState;
			nl.chargedGpu = l.chargedGpuSlots;
			nl.chargedCpu = l.chargedCpuSlots;
			nl.chargedMemMib = l.chargedMemoryMib;
			nl.budgetGpu = l.budgetGpuSlots;
			nl.budgetCpu = l.budgetCpuSlots;
			nl.budgetMemMib = l.budgetMemoryMib;
			out.leases.push_back( nl );
			for ( const size_t ch : childrenByIdx[idx] ) {
				emitTree( ch, myId, effRoot );
			}
		};

		for ( const size_t rIdx : rootIndices ) {
			emitTree( rIdx, 0u, 0u );
		}

		return out;
	}

	[[nodiscard]] uint64_t canonicalStateHash( bool symmetryReduce = false ) const {
		return canonicalize( symmetryReduce ).computeHash();
	}

	[[nodiscard]] bool operator==( const ResourceBrokerStateMachine& other ) const {
		return canonicalize( false ) == other.canonicalize( false );
	}

	[[nodiscard]] BrokerStateSnapshot snapshot() const {
		BrokerStateSnapshot snap{};
		snap.nextTicketSeq = nextTicketSeq_;
		snap.nextLeaseId = nextLeaseId_;
		snap.usedGpuSlots = usedGpu_;
		snap.usedCpuSlots = usedCpu_;
		snap.usedMemoryMib = usedMemMib_;
		snap.maxGpuSlots = config_.maxGpuSlots;
		snap.maxSharedCpuSlots = config_.maxSharedCpuSlots;
		snap.maxManagedMemoryMib = config_.maxManagedMemoryMib;
		snap.maxStarvationAge = config_.maxStarvationAge;
		snap.thermalState = thermalState_;
		snap.activeLeases = activeLeases_;
		snap.waitQueue = waitQueue_;
		snap.canonicalHash = canonicalStateHash( false );
		return snap;
	}
};

// ============================================================================
// Exhaustive Explicit-State Model Checker (Runs Directly on Production FSM!)
//
// Zero model-vs-implementation gap: executes BFS directly on
// ResourceBrokerStateMachine across all client/resource/nested/crash/cancel/
// thermal interleavings, verifying all 9 safety & liveness invariants
// including Tarjan SCC starvation-freedom, backward quiescent reachability,
// zero-HOL backfill witnesses, SIGCONT recovery, and bit-exact trace replay.
// ============================================================================

class ResourceBrokerModelChecker {
	struct GraphEdge {
		uint32_t to = 0u;
		BrokerEvent event{};
		bool preservesHeadWaiter = false;
		bool completedOrReapedRoot = false;
		bool isReleaseOrThermalCooling = false;
	};

	struct ExploredState {
		ResourceBrokerStateMachine machine;
		uint32_t depth = 0u;
		uint32_t parentState = std::numeric_limits<uint32_t>::max();
		BrokerEvent incomingEvent{};
		uint64_t exactCanonicalHash = 0u;
		bool expanded = false;
		std::vector<GraphEdge> edges{};
	};

	struct SccResult {
		std::vector<std::vector<uint32_t>> components{};
		std::vector<uint32_t> nodeToComp{};
	};

	[[nodiscard]] static std::vector<ModelCheckJobProfile>
	resolveProfiles( const ModelCheckConfig& mcCfg ) {
		if ( !mcCfg.jobProfiles.empty() ) {
			return mcCfg.jobProfiles;
		}
		std::vector<ModelCheckJobProfile> profiles;
		const uint64_t quarterMem = std::max<uint64_t>( 1u, mcCfg.maxManagedMemoryMib / 4u );
		profiles.push_back( ModelCheckJobProfile{ JobClass::Shared, 0u, 1u, quarterMem } );
		profiles.push_back( ModelCheckJobProfile{ JobClass::Shared, 0u, mcCfg.maxSharedCpuSlots,
												  mcCfg.maxManagedMemoryMib } );
		profiles.push_back(
			ModelCheckJobProfile{ JobClass::QuietMeasurement, mcCfg.maxGpuSlots, 1u, quarterMem } );
		return profiles;
	}

	// Iterative Tarjan Strongly Connected Components (stack-safe on 250k+ nodes).
	[[nodiscard]] static SccResult computeTarjanScc( uint32_t nodeCount,
													 const std::vector<std::vector<uint32_t>>& adj,
													 const std::vector<uint8_t>& activeMask ) {
		SccResult result{};
		result.nodeToComp.assign( nodeCount, std::numeric_limits<uint32_t>::max() );

		constexpr uint32_t kUnvisited = std::numeric_limits<uint32_t>::max();
		std::vector<uint32_t> index( nodeCount, kUnvisited );
		std::vector<uint32_t> lowlink( nodeCount, 0u );
		std::vector<uint8_t> onStack( nodeCount, 0u );
		std::vector<uint32_t> tarjanStack;
		tarjanStack.reserve( nodeCount );

		struct Frame {
			uint32_t u = 0u;
			size_t edgeIdx = 0u;
		};
		std::vector<Frame> callStack;
		callStack.reserve( 256u );

		uint32_t nextIndex = 0u;
		for ( uint32_t start = 0u; start < nodeCount; ++start ) {
			if ( activeMask[start] == 0u || index[start] != kUnvisited ) {
				continue;
			}
			index[start] = lowlink[start] = nextIndex++;
			tarjanStack.push_back( start );
			onStack[start] = 1u;
			callStack.push_back( Frame{ start, 0u } );

			while ( !callStack.empty() ) {
				Frame& top = callStack.back();
				const uint32_t u = top.u;
				if ( top.edgeIdx < adj[u].size() ) {
					const uint32_t v = adj[u][top.edgeIdx++];
					if ( activeMask[v] == 0u ) {
						continue;
					}
					if ( index[v] == kUnvisited ) {
						index[v] = lowlink[v] = nextIndex++;
						tarjanStack.push_back( v );
						onStack[v] = 1u;
						callStack.push_back( Frame{ v, 0u } );
					} else if ( onStack[v] != 0u ) {
						lowlink[u] = std::min( lowlink[u], index[v] );
					}
				} else {
					callStack.pop_back();
					if ( !callStack.empty() ) {
						const uint32_t p = callStack.back().u;
						lowlink[p] = std::min( lowlink[p], lowlink[u] );
					}
					if ( lowlink[u] == index[u] ) {
						const uint32_t compId = static_cast<uint32_t>( result.components.size() );
						std::vector<uint32_t> comp;
						for ( ;; ) {
							const uint32_t w = tarjanStack.back();
							tarjanStack.pop_back();
							onStack[w] = 0u;
							result.nodeToComp[w] = compId;
							comp.push_back( w );
							if ( w == u ) {
								break;
							}
						}
						result.components.push_back( std::move( comp ) );
					}
				}
			}
		}
		return result;
	}

	[[nodiscard]] static std::vector<BrokerEvent> reconstructTrace( const std::vector<ExploredState>& states,
																	uint32_t targetIdx ) {
		std::vector<BrokerEvent> trace;
		uint32_t cur = targetIdx;
		while ( cur != 0u && cur != std::numeric_limits<uint32_t>::max() ) {
			trace.push_back( states[cur].incomingEvent );
			cur = states[cur].parentState;
		}
		std::reverse( trace.begin(), trace.end() );
		return trace;
	}

	static void recordViolation( ModelCheckReport& report, BrokerInvariantKind kind, uint64_t stateHash,
								 uint32_t depth, std::string message, std::vector<BrokerEvent> trace ) {
		// Avoid flooding identical invariant kinds once recorded (keep the shortest witness per kind).
		for ( auto& existing : report.invariantViolations ) {
			if ( existing.kind == kind ) {
				if ( trace.size() < existing.counterexampleTrace.size() ) {
					existing.stateHash = stateHash;
					existing.depth = depth;
					existing.message = std::move( message );
					existing.counterexampleTrace = trace;
					if ( report.shortestCounterexampleTrace.empty() ||
						 trace.size() < report.shortestCounterexampleTrace.size() ) {
						report.shortestCounterexampleTrace = std::move( trace );
					}
				}
				return;
			}
		}
		if ( report.shortestCounterexampleTrace.empty() ||
			 trace.size() < report.shortestCounterexampleTrace.size() ) {
			report.shortestCounterexampleTrace = trace;
		}
		report.invariantViolations.push_back( BrokerInvariantViolation{
			kind, stateHash, depth, std::move( message ), std::move( trace ) } );
	}

	static void checkStateInvariants( const ResourceBrokerStateMachine& sm, uint32_t stateIdx,
									  const std::vector<ExploredState>& states, ModelCheckReport& report ) {
		const auto& cfg = sm.config();
		const auto& leases = sm.activeLeases();
		const auto& queue = sm.waitQueue();
		const uint64_t stateHash = sm.canonicalStateHash( false );
		const uint32_t depth = states[stateIdx].depth;

		auto makeTrace = [&]() { return reconstructTrace( states, stateIdx ); };

		std::unordered_map<uint64_t, const LeaseRecord*> byId;
		byId.reserve( leases.size() );
		for ( const auto& l : leases ) {
			byId.emplace( l.leaseId, &l );
		}

		// 1. ResourceConservation: exact sum of active + suspended root leases <= cap, nested charged == 0.
		uint32_t sumGpu = 0u;
		uint32_t sumCpu = 0u;
		uint64_t sumMem = 0u;
		uint32_t runningQuietRoots = 0u;
		uint32_t runningExclusiveRoots = 0u;
		uint32_t totalRoots = 0u;
		uint64_t runningQuietRootId = 0u;
		bool anySuspended = false;

		for ( const auto& l : leases ) {
			if ( l.isSuspended() ) {
				anySuspended = true;
			}
			if ( !l.isNested() ) {
				++totalRoots;
				sumGpu += l.chargedGpuSlots;
				sumCpu += l.chargedCpuSlots;
				sumMem += l.chargedMemoryMib;
				if ( l.chargedGpuSlots != l.budgetGpuSlots || l.chargedCpuSlots != l.budgetCpuSlots ||
					 l.chargedMemoryMib != l.budgetMemoryMib ) {
					recordViolation( report, BrokerInvariantKind::ResourceConservation, stateHash, depth,
									 "root lease was not granted all-at-once atomically", makeTrace() );
				}
				if ( l.jobClass == JobClass::QuietMeasurement && l.isRunning() ) {
					++runningQuietRoots;
					runningQuietRootId = l.leaseId;
				}
				if ( l.jobClass == JobClass::Exclusive && l.isRunning() ) {
					++runningExclusiveRoots;
				}
			} else {
				if ( l.chargedGpuSlots != 0u || l.chargedCpuSlots != 0u || l.chargedMemoryMib != 0u ) {
					recordViolation( report, BrokerInvariantKind::ResourceConservation, stateHash, depth,
									 "nested lease charged non-zero extra resources", makeTrace() );
				}
			}
		}

		if ( sm.usedGpuSlots() != sumGpu || sm.usedCpuSlots() != sumCpu || sm.usedMemoryMib() != sumMem ) {
			std::ostringstream oss;
			oss << "resource accounting drift: used=(" << sm.usedGpuSlots() << ',' << sm.usedCpuSlots() << ','
				<< sm.usedMemoryMib() << ") != sum(active+suspended)=(" << sumGpu << ',' << sumCpu << ','
				<< sumMem << ')';
			recordViolation( report, BrokerInvariantKind::ResourceConservation, stateHash, depth, oss.str(),
							 makeTrace() );
		}
		if ( sm.usedGpuSlots() > cfg.maxGpuSlots || sm.usedCpuSlots() > cfg.maxSharedCpuSlots ||
			 sm.usedMemoryMib() > cfg.maxManagedMemoryMib ) {
			recordViolation( report, BrokerInvariantKind::ResourceConservation, stateHash, depth,
							 "resource usage exceeded configured capacity ceiling", makeTrace() );
		}

		// 2. ZeroResourceLeak: empty active set MUST have zero resource usage; no orphaned nested leases.
		if ( leases.empty() &&
			 ( sm.usedGpuSlots() != 0u || sm.usedCpuSlots() != 0u || sm.usedMemoryMib() != 0u ) ) {
			std::ostringstream oss;
			oss << "leaked resources with zero active leases: used=(" << sm.usedGpuSlots() << ','
				<< sm.usedCpuSlots() << ',' << sm.usedMemoryMib() << ')';
			recordViolation( report, BrokerInvariantKind::ZeroResourceLeak, stateHash, depth, oss.str(),
							 makeTrace() );
		}

		// 3. QuietLeaseIsolation & Exclusive Isolation.
		if ( runningQuietRoots > 1u ) {
			recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
							 "more than one QuietMeasurement running concurrently", makeTrace() );
		}
		if ( runningExclusiveRoots > 1u || ( runningExclusiveRoots > 0u && totalRoots > 1u ) ) {
			recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
							 "Exclusive lease ran concurrently with another root lease", makeTrace() );
		}
		if ( runningQuietRoots == 1u ) {
			if ( sm.usedGpuSlots() != cfg.maxGpuSlots ) {
				recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
								 "QuietMeasurement running without exclusive GPU ownership", makeTrace() );
			}
			if ( cfg.enableThermalNominalGate && sm.thermalState() != ThermalState::Nominal ) {
				recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
								 "QuietMeasurement running while thermalState != Nominal", makeTrace() );
			}
			for ( const auto& l : leases ) {
				if ( l.rootLeaseId != runningQuietRootId && l.isRunning() ) {
					recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
									 "non-quiet job remained Running during active QuietMeasurement",
									 makeTrace() );
					break;
				}
				if ( l.rootLeaseId != runningQuietRootId && l.chargedGpuSlots > 0u ) {
					recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
									 "non-quiet job held GPU slots during active QuietMeasurement",
									 makeTrace() );
					break;
				}
			}
		}

		// 4. QuietSigcontRecovery: zero leases may remain Suspended when no QuietMeasurement is running.
		if ( runningQuietRoots == 0u && anySuspended ) {
			recordViolation( report, BrokerInvariantKind::QuietSigcontRecovery, stateHash, depth,
							 "lease remained Suspended (missing SIGCONT) with no active QuietMeasurement",
							 makeTrace() );
		}
		for ( const auto& l : leases ) {
			if ( !l.isNested() && l.jobClass == JobClass::QuietMeasurement && l.isSuspended() ) {
				recordViolation( report, BrokerInvariantKind::QuietSigcontRecovery, stateHash, depth,
								 "QuietMeasurement lease itself entered Suspended state", makeTrace() );
				break;
			}
		}

		// 5. HardStarvationBound: wait queue age <= maxStarvationAge & monotonic head-to-tail.
		for ( size_t i = 0u; i < queue.size(); ++i ) {
			if ( queue[i].age > cfg.maxStarvationAge ) {
				std::ostringstream oss;
				oss << "waiter ticket " << queue[i].ticketId << " age=" << queue[i].age
					<< " exceeded maxStarvationAge=" << cfg.maxStarvationAge;
				recordViolation( report, BrokerInvariantKind::HardStarvationBound, stateHash, depth,
								 oss.str(), makeTrace() );
				break;
			}
			if ( i > 0u && queue[i].age > queue[i - 1u].age ) {
				recordViolation( report, BrokerInvariantKind::HardStarvationBound, stateHash, depth,
								 "wait queue ages violated head-to-tail monotonicity", makeTrace() );
				break;
			}
		}

		// 6. NonEscalation: nested leases cannot exceed parent/root privilege or budget, and must have live parent.
		for ( const auto& l : leases ) {
			if ( !l.isNested() ) {
				continue;
			}
			const auto pIt = byId.find( l.parentLeaseId );
			const auto rIt = byId.find( l.rootLeaseId );
			if ( pIt == byId.end() || rIt == byId.end() ) {
				recordViolation( report, BrokerInvariantKind::ZeroResourceLeak, stateHash, depth,
								 "orphaned nested lease with missing parent or root", makeTrace() );
				continue;
			}
			const LeaseRecord& parent = *pIt->second;
			const LeaseRecord& root = *rIt->second;
			if ( !isAllowedNestedClass( l.jobClass, parent.jobClass ) ||
				 !isAllowedNestedClass( l.jobClass, root.jobClass ) ) {
				recordViolation( report, BrokerInvariantKind::NonEscalation, stateHash, depth,
								 "nested lease escalated jobClass above parent/root privilege", makeTrace() );
			}
			if ( l.budgetGpuSlots > parent.budgetGpuSlots || l.budgetCpuSlots > parent.budgetCpuSlots ||
				 l.budgetMemoryMib > parent.budgetMemoryMib ) {
				recordViolation( report, BrokerInvariantKind::NonEscalation, stateHash, depth,
								 "nested lease escalated resource budget above parent lease", makeTrace() );
			}
			if ( l.nestedDepth != parent.nestedDepth + 1u || l.nestedDepth > cfg.maxNestedDepth ) {
				recordViolation( report, BrokerInvariantKind::NonEscalation, stateHash, depth,
								 "nested lease depth invariant violated", makeTrace() );
			}
			if ( l.leaseState != root.leaseState ) {
				recordViolation( report, BrokerInvariantKind::QuietSigcontRecovery, stateHash, depth,
								 "nested child leaseState diverged from root leaseState", makeTrace() );
			}
			if ( l.jobClass == JobClass::QuietMeasurement && root.jobClass != JobClass::QuietMeasurement ) {
				recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
								 "non-quiet root escalated to nested QuietMeasurement", makeTrace() );
			}
			if ( l.jobClass == JobClass::Exclusive && root.jobClass == JobClass::Shared && totalRoots > 1u ) {
				recordViolation( report, BrokerInvariantKind::QuietLeaseIsolation, stateHash, depth,
								 "escalated nested Exclusive ran concurrently beside another Shared root",
								 makeTrace() );
			}
		}

		// Check zero-active-holder starvation trap (nobody active & thermal gate not blocking, yet queue non-empty).
		if ( leases.empty() && !queue.empty() ) {
			const WaitTicket& front = queue.front();
			const bool thermallyGated = ( front.jobClass == JobClass::QuietMeasurement &&
										  cfg.enableThermalNominalGate &&
										  sm.thermalState() != ThermalState::Nominal );
			if ( !thermallyGated ) {
				recordViolation( report, BrokerInvariantKind::StarvationFreedom, stateHash, depth,
								 "idle broker failed to admit head-of-queue waiter", makeTrace() );
			}
		}
	}

	static void checkTransitionInvariants( const ResourceBrokerStateMachine& before,
										   const ResourceBrokerStateMachine& after, const BrokerEvent& ev,
										   const BrokerTransitionResult& transRes, uint32_t beforeIdx,
										   const std::vector<ExploredState>& states,
										   ModelCheckReport& report ) {
		const auto& cfg = before.config();
		// Check Aging-Reserved non-bypass rule on every transition!
		if ( cfg.enableAgingBackfill && !before.waitQueue().empty() ) {
			uint64_t firstReservedTicketId = 0u;
			for ( const auto& w : before.waitQueue() ) {
				if ( w.age >= cfg.maxStarvationAge ) {
					firstReservedTicketId = w.ticketId;
					break;
				}
			}
			if ( firstReservedTicketId != 0u ) {
				bool stillQueued = false;
				for ( const auto& w : after.waitQueue() ) {
					if ( w.ticketId == firstReservedTicketId ) {
						stillQueued = true;
						break;
					}
				}
				if ( stillQueued ) {
					for ( const uint64_t admittedId : transRes.admittedLeaseIds ) {
						for ( const auto& l : after.activeLeases() ) {
							if ( l.leaseId == admittedId && !l.isNested() &&
								 l.ticketSeq > firstReservedTicketId ) {
								auto trace = reconstructTrace( states, beforeIdx );
								trace.push_back( ev );
								recordViolation( report, BrokerInvariantKind::HardStarvationBound,
												 after.canonicalStateHash( false ),
												 states[beforeIdx].depth + 1u,
												 "job bypassed an Aging-Reserved waiter at maxStarvationAge",
												 std::move( trace ) );
								break;
							}
						}
					}
				}
			}
		}
	}

public:
	[[nodiscard]] static ModelCheckReport verify( const ModelCheckConfig& mcCfg ) {
		const auto tStart = std::chrono::steady_clock::now();
		ModelCheckReport report{};
		const DeterministicResourceBrokerConfig brokerCfg = mcCfg.toBrokerConfig();
		const std::vector<ModelCheckJobProfile> profiles = resolveProfiles( mcCfg );

		std::vector<ExploredState> states;
		states.reserve( std::min<size_t>( mcCfg.maxStates, 4096u ) );
		std::unordered_map<detail::CanonicalBrokerState, uint32_t, detail::CanonicalBrokerStateHash> visited;
		visited.reserve( std::min<size_t>( mcCfg.maxStates, 4096u ) );

		ResourceBrokerStateMachine initSm( brokerCfg, mcCfg.faultInjection );
		const detail::CanonicalBrokerState initKey = initSm.canonicalize( mcCfg.enableSymmetryReduction );
		const uint64_t initExactHash = initSm.canonicalStateHash( false );

		visited.emplace( initKey, 0u );
		states.push_back( ExploredState{
			std::move( initSm ), 0u, std::numeric_limits<uint32_t>::max(), BrokerEvent{}, initExactHash,
			false, {} } );

		std::queue<uint32_t> bfsQueue;
		bfsQueue.push( 0u );

		bool truncated = false;
		uint32_t deepestStateIdx = 0u;
		uint32_t maxQueueStateIdx = 0u;
		uint32_t maxSharedStateIdx = 0u;
		uint32_t maxNestedStateIdx = 0u;
		uint32_t maxSuspendedStateIdx = 0u;

		while ( !bfsQueue.empty() ) {
			const uint32_t u = bfsQueue.front();
			bfsQueue.pop();

			const uint32_t uDepth = states[u].depth;
			if ( uDepth > report.maxDepthReached ) {
				report.maxDepthReached = uDepth;
				deepestStateIdx = u;
			}

			// Observe state metrics and verify all state invariants.
			{
				const ResourceBrokerStateMachine& sm = states[u].machine;
				checkStateInvariants( sm, u, states, report );

				const uint32_t qDepth = static_cast<uint32_t>( sm.waitQueue().size() );
				if ( qDepth > report.maxQueueDepthObserved ) {
					report.maxQueueDepthObserved = qDepth;
					maxQueueStateIdx = u;
				}
				uint32_t sharedRoots = 0u;
				uint32_t maxDepthHere = 0u;
				uint32_t suspendedHere = 0u;
				for ( const auto& l : sm.activeLeases() ) {
					if ( !l.isNested() && l.jobClass == JobClass::Shared && l.isRunning() ) {
						++sharedRoots;
					}
					if ( l.nestedDepth > maxDepthHere ) {
						maxDepthHere = l.nestedDepth;
					}
					if ( l.isSuspended() ) {
						++suspendedHere;
					}
				}
				if ( sharedRoots > report.maxConcurrentSharedObserved ) {
					report.maxConcurrentSharedObserved = sharedRoots;
					maxSharedStateIdx = u;
				}
				if ( maxDepthHere > report.maxNestedDepthObserved ) {
					report.maxNestedDepthObserved = maxDepthHere;
					maxNestedStateIdx = u;
				}
				if ( suspendedHere > report.maxSuspendedDuringQuietObserved ) {
					report.maxSuspendedDuringQuietObserved = suspendedHere;
					maxSuspendedStateIdx = u;
					if ( !report.quietSuspensionWitnessFound ) {
						report.quietSuspensionWitnessFound = true;
						report.quietSuspensionWitnessTrace = reconstructTrace( states, u );
					}
				}
				for ( const auto& w : sm.waitQueue() ) {
					if ( w.age > report.maxAgeObserved ) {
						report.maxAgeObserved = w.age;
					}
				}
			}

			if ( mcCfg.stopOnFirstViolation && !report.invariantViolations.empty() ) {
				truncated = true;
				break;
			}
			if ( uDepth >= mcCfg.maxDepth ) {
				truncated = true;
				continue;
			}

			states[u].expanded = true;

			// Enumerate all enabled events from state u!
			std::vector<BrokerEvent> enabledEvents;
			{
				const ResourceBrokerStateMachine& sm = states[u].machine;
				std::vector<uint8_t> clientBusy( mcCfg.numClients, 0u );
				std::unordered_set<uint64_t> hasChild;
				for ( const auto& l : sm.activeLeases() ) {
					if ( !l.isNested() && l.clientId < mcCfg.numClients ) {
						clientBusy[l.clientId] = 1u;
					}
					if ( l.parentLeaseId != 0u ) {
						hasChild.insert( l.parentLeaseId );
					}
				}
				for ( const auto& w : sm.waitQueue() ) {
					if ( w.clientId < mcCfg.numClients ) {
						clientBusy[w.clientId] = 1u;
					}
				}

				// 1. Submit transitions from idle clients.
				// Under symmetry reduction, all idle clients are indistinguishable, so picking the
				// smallest idle client ID preserves 100% of canonical transitions while cutting
				// branching factor dramatically!
				for ( uint32_t cid = 0u; cid < mcCfg.numClients; ++cid ) {
					if ( clientBusy[cid] != 0u ) {
						continue;
					}
					for ( const auto& prof : profiles ) {
						BrokerEvent ev{};
						ev.kind = BrokerEventKind::Submit;
						ev.clientId = cid;
						ev.jobClass = prof.jobClass;
						ev.gpuSlots = prof.gpuSlots;
						ev.cpuSlots = prof.cpuSlots;
						ev.memoryMib = prof.memoryMib;
						enabledEvents.push_back( std::move( ev ) );
					}
					if ( mcCfg.enableSymmetryReduction ) {
						break; // All other idle clients are symmetrically identical.
					}
				}

				// 2. Release, CrashReap, and NestedRequest transitions for active leases.
				for ( const auto& l : sm.activeLeases() ) {
					// Normal Release is enabled only for Running (non-SIGSTOPped) leases.
					if ( l.isRunning() ) {
						BrokerEvent rel{};
						rel.kind = BrokerEventKind::Release;
						rel.clientId = l.clientId;
						rel.targetId = l.leaseId;
						enabledEvents.push_back( std::move( rel ) );
					}

					// CrashReap (kill -9 / EV_EOF) can happen at EVERY state (both Running & Suspended!).
					if ( mcCfg.enableCrashKill ) {
						BrokerEvent crash{};
						crash.kind = BrokerEventKind::CrashReap;
						crash.clientId = l.clientId;
						crash.targetId = l.leaseId;
						enabledEvents.push_back( std::move( crash ) );
					}

					// Nested requests (one chain per parent up to maxNestedDepth to keep space finite).
					if ( mcCfg.enableNestedRequests && l.isRunning() && l.nestedDepth < mcCfg.maxNestedDepth &&
						 !hasChild.contains( l.leaseId ) ) {
						// Valid non-escalating Shared child.
						BrokerEvent nSh{};
						nSh.kind = BrokerEventKind::NestedRequest;
						nSh.clientId = l.clientId;
						nSh.targetId = l.leaseId;
						nSh.jobClass = JobClass::Shared;
						nSh.gpuSlots = 0u;
						nSh.cpuSlots = std::min<uint32_t>( 1u, l.budgetCpuSlots );
						nSh.memoryMib = l.budgetMemoryMib;
						enabledEvents.push_back( std::move( nSh ) );

						// Valid same-class child for Exclusive / QuietMeasurement, OR escalation probe for Shared.
						if ( l.jobClass != JobClass::Shared || mcCfg.enableNestedEscalationProbes ) {
							BrokerEvent nEsc{};
							nEsc.kind = BrokerEventKind::NestedRequest;
							nEsc.clientId = l.clientId;
							nEsc.targetId = l.leaseId;
							nEsc.jobClass = ( l.jobClass == JobClass::QuietMeasurement )
												? JobClass::QuietMeasurement
												: JobClass::Exclusive;
							nEsc.gpuSlots = l.budgetGpuSlots;
							nEsc.cpuSlots = l.budgetCpuSlots;
							nEsc.memoryMib = l.budgetMemoryMib;
							enabledEvents.push_back( std::move( nEsc ) );
						}
					}
				}

				// 3. CancelWaiter transitions for queued tickets.
				if ( mcCfg.enableCancelWaiter ) {
					for ( const auto& w : sm.waitQueue() ) {
						BrokerEvent cancel{};
						cancel.kind = BrokerEventKind::CancelWaiter;
						cancel.clientId = w.clientId;
						cancel.targetId = w.ticketId;
						enabledEvents.push_back( std::move( cancel ) );
					}
				}

				// 4. Environmental ThermalState transitions (Nominal <-> Elevated).
				if ( mcCfg.enableThermalTransitions && brokerCfg.enableThermalNominalGate ) {
					BrokerEvent th{};
					th.kind = BrokerEventKind::SetThermalState;
					th.thermalState = ( sm.thermalState() == ThermalState::Nominal ) ? ThermalState::Elevated
																					 : ThermalState::Nominal;
					enabledEvents.push_back( std::move( th ) );
				}
			}

			// Execute every enabled transition on a copy of the REAL ResourceBrokerStateMachine!
			const uint64_t headTicketBefore =
				states[u].machine.waitQueue().empty() ? 0u : states[u].machine.waitQueue().front().ticketId;

			for ( const auto& ev : enabledEvents ) {
				ResourceBrokerStateMachine nextSm = states[u].machine;
				const BrokerTransitionResult res = nextSm.applyEvent( ev );
				++report.transitionsExplored;

				// Check explicit escalation probe expectation!
				if ( ev.kind == BrokerEventKind::NestedRequest ) {
					const LeaseRecord* parentBefore = nullptr;
					for ( const auto& l : states[u].machine.activeLeases() ) {
						if ( l.leaseId == ev.targetId ) {
							parentBefore = &l;
							break;
						}
					}
					if ( parentBefore != nullptr &&
						 ( !isAllowedNestedClass( ev.jobClass, parentBefore->jobClass ) ||
						   ev.gpuSlots > parentBefore->budgetGpuSlots ||
						   ev.cpuSlots > parentBefore->budgetCpuSlots ||
						   ev.memoryMib > parentBefore->budgetMemoryMib ) ) {
						if ( res.status != BrokerStatus::RejectedEscalation ) {
							auto trace = reconstructTrace( states, u );
							trace.push_back( ev );
							recordViolation( report, BrokerInvariantKind::NonEscalation,
											 nextSm.canonicalStateHash( false ), uDepth + 1u,
											 "escalated nested request was not rejected with RejectedEscalation",
											 std::move( trace ) );
						}
					}
				}

				// Track Zero-HOL-Blocking backfill witnesses!
				if ( res.backfillBypassCount > 0u ) {
					report.backfillEventsObserved += res.backfillBypassCount;
					if ( !report.zeroHolWitnessFound ) {
						report.zeroHolWitnessFound = true;
						auto trace = reconstructTrace( states, u );
						trace.push_back( ev );
						report.zeroHolWitnessTrace = std::move( trace );
					}
				}

				// Check transition-level invariants (e.g. Aging-Reserved non-bypass).
				checkTransitionInvariants( states[u].machine, nextSm, ev, res, u, states, report );

				// Compute edge liveness properties directly on the concrete transition BEFORE canonicalization.
				const bool preservesHeadWaiter =
					( headTicketBefore != 0u && !nextSm.waitQueue().empty() &&
					  nextSm.waitQueue().front().ticketId == headTicketBefore );

				bool completedOrReapedRoot = false;
				if ( ev.kind == BrokerEventKind::Release || ev.kind == BrokerEventKind::CrashReap ) {
					for ( const auto& l : states[u].machine.activeLeases() ) {
						if ( l.leaseId == ev.targetId && !l.isNested() ) {
							completedOrReapedRoot = true;
							break;
						}
					}
				}
				const bool isReleaseOrCooling =
					( ev.kind == BrokerEventKind::Release && res.status == BrokerStatus::Released ) ||
					( ev.kind == BrokerEventKind::SetThermalState &&
					  ev.thermalState == ThermalState::Nominal );

				const detail::CanonicalBrokerState nextKey =
					nextSm.canonicalize( mcCfg.enableSymmetryReduction );
				uint32_t v = 0u;
				const auto found = visited.find( nextKey );
				if ( found != visited.end() ) {
					v = found->second;
				} else {
					if ( states.size() >= mcCfg.maxStates ) {
						truncated = true;
						continue;
					}
					v = static_cast<uint32_t>( states.size() );
					const uint64_t nextExactHash = nextSm.canonicalStateHash( false );
					visited.emplace( nextKey, v );
					states.push_back( ExploredState{ std::move( nextSm ), uDepth + 1u, u, ev, nextExactHash,
													 false, {} } );
					bfsQueue.push( v );
				}

				states[u].edges.push_back(
					GraphEdge{ v, ev, preservesHeadWaiter, completedOrReapedRoot, isReleaseOrCooling } );
			}
		}

		report.statesExplored = states.size();
		report.stateSpaceExhausted = !truncated;

		// ====================================================================
		// Post-Exploration Graph Checks:
		//   1. DeadlockFreedom (terminal check + backward reachability to idle)
		//   2. StarvationFreedom (Tarjan SCC on full graph & preservesHeadWaiter)
		//   3. ReplayDeterminism (bit-exact double replay of witnesses & bugs)
		// ====================================================================

		const uint32_t nStates = static_cast<uint32_t>( states.size() );
		std::vector<std::vector<uint32_t>> fullAdj( nStates );
		std::vector<std::vector<uint32_t>> revReleaseAdj( nStates );
		std::vector<uint8_t> allMask( nStates, 1u );

		for ( uint32_t u = 0u; u < nStates; ++u ) {
			const auto& sm = states[u].machine;
			bool hasProgressEdge = false;
			for ( const auto& e : states[u].edges ) {
				fullAdj[u].push_back( e.to );
				if ( e.isReleaseOrThermalCooling ) {
					revReleaseAdj[e.to].push_back( u );
					hasProgressEdge = true;
				}
				if ( e.event.kind == BrokerEventKind::CrashReap ||
					 e.event.kind == BrokerEventKind::CancelWaiter ) {
					hasProgressEdge = true;
				}
			}
			if ( states[u].expanded && !sm.isQuiescentIdle() && !hasProgressEdge ) {
				recordViolation( report, BrokerInvariantKind::DeadlockFreedom, states[u].exactCanonicalHash,
								 states[u].depth, "non-idle state has zero enabled progress transitions",
								 reconstructTrace( states, u ) );
			}
		}

		// Backward BFS from quiescent idle state (active={}, wait={}, used=0, thermal=Nominal)
		// along Release + SetThermalState(Nominal) edges!
		{
			std::vector<uint8_t> canReachIdle( nStates, 0u );
			std::queue<uint32_t> revQ;
			for ( uint32_t u = 0u; u < nStates; ++u ) {
				if ( states[u].machine.isQuiescentIdle() &&
					 states[u].machine.thermalState() == ThermalState::Nominal ) {
					canReachIdle[u] = 1u;
					revQ.push( u );
				}
			}
			while ( !revQ.empty() ) {
				const uint32_t v = revQ.front();
				revQ.pop();
				for ( const uint32_t u : revReleaseAdj[v] ) {
					if ( canReachIdle[u] == 0u ) {
						canReachIdle[u] = 1u;
						revQ.push( u );
					}
				}
			}
			size_t reachableCount = 0u;
			for ( uint32_t u = 0u; u < nStates; ++u ) {
				if ( canReachIdle[u] != 0u ) {
					++reachableCount;
				} else if ( report.stateSpaceExhausted ) {
					recordViolation(
						report, BrokerInvariantKind::DeadlockFreedom, states[u].exactCanonicalHash,
						states[u].depth,
						"reachable state cannot drain to clean quiescent idle via Release/thermal cooling",
						reconstructTrace( states, u ) );
				}
			}
			report.quiescentReachableStates = reachableCount;
		}

		// Tarjan SCC Pass A: Full transition graph metrics.
		{
			const SccResult fullScc = computeTarjanScc( nStates, fullAdj, allMask );
			report.sccCount = fullScc.components.size();
			size_t nonTrivial = 0u;
			for ( const auto& comp : fullScc.components ) {
				if ( comp.size() > 1u ) {
					++nonTrivial;
				} else if ( comp.size() == 1u ) {
					const uint32_t node = comp[0];
					for ( const uint32_t nxt : fullAdj[node] ) {
						if ( nxt == node ) {
							++nonTrivial;
							break;
						}
					}
				}
			}
			report.nonTrivialSccCount = nonTrivial;
		}

		// Tarjan SCC Pass B: preservesHeadWaiter subgraph for exact StarvationFreedom liveness proof!
		{
			std::vector<uint8_t> waitMask( nStates, 0u );
			std::vector<std::vector<uint32_t>> waitAdj( nStates );
			for ( uint32_t u = 0u; u < nStates; ++u ) {
				if ( !states[u].machine.waitQueue().empty() ) {
					waitMask[u] = 1u;
					for ( const auto& e : states[u].edges ) {
						if ( e.preservesHeadWaiter && !states[e.to].machine.waitQueue().empty() ) {
							waitAdj[u].push_back( e.to );
						}
					}
				}
			}

			const SccResult waitScc = computeTarjanScc( nStates, waitAdj, waitMask );
			for ( size_t c = 0u; c < waitScc.components.size(); ++c ) {
				const auto& comp = waitScc.components[c];
				bool hasCycle = ( comp.size() > 1u );
				if ( !hasCycle && comp.size() == 1u ) {
					const uint32_t u = comp[0];
					for ( const uint32_t v : waitAdj[u] ) {
						if ( v == u ) {
							hasCycle = true;
							break;
						}
					}
				}
				if ( !hasCycle ) {
					continue;
				}
				++report.fairnessCyclesChecked;

				// Check if this head-preserving SCC contains ANY internal edge that completes or
				// crash-reaps an active root lease while waitQueue_[0] stays stuck forever!
				bool foundRootCompletionInCycle = false;
				uint32_t witnessNode = comp[0];
				uint32_t edgeFrom = comp[0];
				uint32_t edgeTo = comp[0];
				BrokerEvent edgeEv{};
				for ( const uint32_t u : comp ) {
					for ( const auto& e : states[u].edges ) {
						if ( e.preservesHeadWaiter && e.completedOrReapedRoot &&
							 waitScc.nodeToComp[e.to] == static_cast<uint32_t>( c ) ) {
							foundRootCompletionInCycle = true;
							witnessNode = u;
							edgeFrom = u;
							edgeTo = e.to;
							edgeEv = e.event;
							break;
						}
					}
					if ( foundRootCompletionInCycle ) {
						break;
					}
				}

				if ( foundRootCompletionInCycle ) {
					// Reconstruct lasso trace: BFS prefix (0 -> edgeFrom) + edgeEv + shortest path in SCC (edgeTo -> edgeFrom).
					auto lasso = reconstructTrace( states, edgeFrom );
					lasso.push_back( edgeEv );
					if ( edgeTo != edgeFrom ) {
						std::unordered_map<uint32_t, std::pair<uint32_t, BrokerEvent>> prevInComp;
						std::queue<uint32_t> q;
						q.push( edgeTo );
						prevInComp.emplace( edgeTo, std::make_pair( edgeTo, BrokerEvent{} ) );
						bool reached = false;
						while ( !q.empty() && !reached ) {
							const uint32_t cur = q.front();
							q.pop();
							for ( const auto& e : states[cur].edges ) {
								if ( !e.preservesHeadWaiter ||
									 waitScc.nodeToComp[e.to] != static_cast<uint32_t>( c ) ) {
									continue;
								}
								if ( !prevInComp.contains( e.to ) ) {
									prevInComp.emplace( e.to, std::make_pair( cur, e.event ) );
									if ( e.to == edgeFrom ) {
										reached = true;
										break;
									}
									q.push( e.to );
								}
							}
						}
						if ( reached ) {
							std::vector<BrokerEvent> closing;
							uint32_t cur = edgeFrom;
							while ( cur != edgeTo ) {
								const auto& [p, ev] = prevInComp.at( cur );
								closing.push_back( ev );
								cur = p;
							}
							std::reverse( closing.begin(), closing.end() );
							lasso.insert( lasso.end(), closing.begin(), closing.end() );
						}
					}
					std::ostringstream oss;
					oss << "Tarjan SCC fair starvation cycle of " << comp.size()
						<< " states: head waiter ticket stays blocked while active root leases rotate";
					recordViolation( report, BrokerInvariantKind::StarvationFreedom,
									 states[witnessNode].exactCanonicalHash, states[witnessNode].depth,
									 oss.str(), std::move( lasso ) );
				}
			}
		}

		// ReplayDeterminism: verify step-by-step exact canonicalStateHash() double replay!
		{
			std::vector<uint32_t> replayTargets;
			auto addTarget = [&]( uint32_t idx ) {
				if ( idx < nStates &&
					 std::find( replayTargets.begin(), replayTargets.end(), idx ) == replayTargets.end() ) {
					replayTargets.push_back( idx );
				}
			};
			addTarget( deepestStateIdx );
			addTarget( maxQueueStateIdx );
			addTarget( maxSharedStateIdx );
			addTarget( maxNestedStateIdx );
			addTarget( maxSuspendedStateIdx );
			const size_t stride = std::max<size_t>( 1u, states.size() / 24u );
			for ( size_t idx = 0u; idx < states.size() && replayTargets.size() < 32u; idx += stride ) {
				addTarget( static_cast<uint32_t>( idx ) );
			}

			for ( const uint32_t targetIdx : replayTargets ) {
				std::vector<uint32_t> pathNodes;
				uint32_t cur = targetIdx;
				while ( cur != 0u && cur != std::numeric_limits<uint32_t>::max() ) {
					pathNodes.push_back( cur );
					cur = states[cur].parentState;
				}
				std::reverse( pathNodes.begin(), pathNodes.end() );

				ResourceBrokerStateMachine r1( brokerCfg, mcCfg.faultInjection );
				ResourceBrokerStateMachine r2( brokerCfg, mcCfg.faultInjection );
				bool ok = ( r1.canonicalStateHash( false ) == states[0].exactCanonicalHash ) &&
						  ( r1 == r2 );
				for ( const uint32_t nodeIdx : pathNodes ) {
					(void)r1.applyEvent( states[nodeIdx].incomingEvent );
					(void)r2.applyEvent( states[nodeIdx].incomingEvent );
					if ( r1.canonicalStateHash( false ) != states[nodeIdx].exactCanonicalHash ||
						 r2.canonicalStateHash( false ) != states[nodeIdx].exactCanonicalHash ||
						 !( r1 == r2 ) || !( r1 == states[nodeIdx].machine ) ) {
						ok = false;
						recordViolation( report, BrokerInvariantKind::ReplayDeterminism,
										 states[nodeIdx].exactCanonicalHash, states[nodeIdx].depth,
										 "deterministic replay diverged from explored state hash",
										 reconstructTrace( states, nodeIdx ) );
						break;
					}
				}
				if ( ok ) {
					++report.replayChecksVerified;
				}
			}

			// Also verify double-replay determinism of every recorded counterexample trace!
			for ( const auto& viol : report.invariantViolations ) {
				if ( viol.counterexampleTrace.empty() ) {
					continue;
				}
				ResourceBrokerStateMachine c1( brokerCfg, mcCfg.faultInjection );
				ResourceBrokerStateMachine c2( brokerCfg, mcCfg.faultInjection );
				bool match = true;
				for ( const auto& ev : viol.counterexampleTrace ) {
					(void)c1.applyEvent( ev );
					(void)c2.applyEvent( ev );
					if ( c1.canonicalStateHash( false ) != c2.canonicalStateHash( false ) || !( c1 == c2 ) ) {
						match = false;
						break;
					}
				}
				if ( match ) {
					++report.replayChecksVerified;
				} else {
					recordViolation( report, BrokerInvariantKind::ReplayDeterminism, viol.stateHash,
									 viol.depth, "counterexample double-replay diverged",
									 viol.counterexampleTrace );
				}
			}
		}

		const auto tEnd = std::chrono::steady_clock::now();
		report.elapsedMs =
			std::chrono::duration<double, std::milli>( tEnd - tStart ).count();
		report.passed = report.invariantViolations.empty();
		return report;
	}
};

// ============================================================================
// Event-Driven macOS kqueue AF_UNIX Broker Daemon Server & Client
//
// Features:
//   - Zero sleep polling: EVFILT_READ + EV_EOF reaps crashed clients in < 1 ms.
//   - Scoped QuietMeasurement SIGSTOP / SIGCONT signaling over process groups
//     (kill(-pgid, SIGSTOP/SIGCONT)) with guaranteed SIGCONT recovery on
//     measurer crash (EV_EOF) and thermal preemption!
//   - 100% read-only `status` RPC (never touches flock LOCK_EX!).
//   - Optional legacy flock dual-lock bridge + Mach free RAM + sysctl editor
//     guard + Darwin thermal pressure notification fd on kqueue!
// ============================================================================

using ProcessSignalHookFn = std::function<bool( int32_t pgid, int sig )>;
using ThermalProbeFn = std::function<ThermalState()>;

class BrokerDaemonServer {
	static constexpr uintptr_t kWakeupUserIdent = 0x4F525241u; // "ORRA"
	static constexpr size_t kMaxClientLineBytes = 65536u;

	enum class LegacyLockMode : uint8_t {
		None = 0u,
		Shared,
		Exclusive,
	};

	struct ClientConnection {
		int fd = -1;
		uint32_t clientId = 0u;
		std::string readBuf{};
		std::string writeBuf{};
		std::vector<uint64_t> ownedLeaseIds{};
		std::vector<uint64_t> ownedTicketIds{};
		bool writeRegistered = false;
	};

	DeterministicResourceBrokerConfig config_{};
	ResourceBrokerStateMachine stateMachine_;
	ProcessSignalHookFn signalHook_{};
	ThermalProbeFn thermalProbe_{};

	int listenFd_ = -1;
	int kqFd_ = -1;
	int legacyLockFd_ = -1;
	LegacyLockMode legacyLockMode_ = LegacyLockMode::None;
	int thermalNotifyFd_ = -1;
	int thermalNotifyToken_ = -1;
	bool ownsSocketFile_ = false;
	uint32_t nextClientId_ = 1u;

	std::unordered_map<int, ClientConnection> connections_{};
	std::unordered_map<uint64_t, int> ticketOwnerFd_{};
	std::unordered_map<uint64_t, int> leaseOwnerFd_{};

	std::atomic<bool> running_{ false };
	std::atomic<bool> stopRequested_{ false };
	std::atomic<uint64_t> totalCrashReaps_{ 0u };
	std::atomic<uint64_t> totalRequestsProcessed_{ 0u };
	std::atomic<uint64_t> sigstopSignalsSent_{ 0u };
	std::atomic<uint64_t> sigcontSignalsSent_{ 0u };
	std::thread serverThread_{};

	bool sendGroupSignal( int32_t pgid, int sig ) noexcept {
		if ( pgid <= 0 ) {
			return false;
		}
		if ( signalHook_ ) {
			const bool ok = signalHook_( pgid, sig );
			if ( ok ) {
				if ( sig == SIGSTOP ) {
					sigstopSignalsSent_.fetch_add( 1u, std::memory_order_relaxed );
				} else if ( sig == SIGCONT ) {
					sigcontSignalsSent_.fetch_add( 1u, std::memory_order_relaxed );
				}
			}
			return ok;
		}
		if ( !config_.enableProcessGroupSignals ) {
			return false;
		}
		// Never SIGSTOP our own process group!
		const pid_t selfPgrp = ::getpgrp();
		if ( static_cast<pid_t>( pgid ) == selfPgrp ) {
			return false;
		}
		if ( ::kill( -static_cast<pid_t>( pgid ), sig ) == 0 ) {
			if ( sig == SIGSTOP ) {
				sigstopSignalsSent_.fetch_add( 1u, std::memory_order_relaxed );
			} else if ( sig == SIGCONT ) {
				sigcontSignalsSent_.fetch_add( 1u, std::memory_order_relaxed );
			}
			return true;
		}
		return false;
	}

	void dispatchLeaseSignals( const BrokerTransitionResult& res ) noexcept {
		// If a lease was resumed and immediately re-suspended in the same atomic step
		// (back-to-back QuietMeasurement), keep it cleanly stopped without signal jitter.
		std::unordered_set<uint64_t> resumedSet( res.resumedLeaseIds.begin(), res.resumedLeaseIds.end() );
		std::unordered_set<uint64_t> suspendedSet( res.suspendedLeaseIds.begin(), res.suspendedLeaseIds.end() );

		// 1. Send SIGCONT first for leases that transitioned Suspended -> Running.
		if ( !res.resumedLeaseIds.empty() ) {
			std::unordered_set<int32_t> signaledPgids;
			for ( const uint64_t lid : res.resumedLeaseIds ) {
				if ( suspendedSet.contains( lid ) ) {
					continue;
				}
				for ( const auto& l : stateMachine_.activeLeases() ) {
					if ( l.leaseId == lid && l.isRunning() && l.pgid > 0 &&
						 signaledPgids.insert( l.pgid ).second ) {
						(void)sendGroupSignal( l.pgid, SIGCONT );
					}
				}
			}
		}

		// 2. Send SIGSTOP second for leases that transitioned Running -> Suspended.
		if ( !res.suspendedLeaseIds.empty() ) {
			std::unordered_set<int32_t> signaledPgids;
			for ( const uint64_t lid : res.suspendedLeaseIds ) {
				if ( resumedSet.contains( lid ) ) {
					continue;
				}
				for ( const auto& l : stateMachine_.activeLeases() ) {
					if ( l.leaseId == lid && l.isSuspended() && l.pgid > 0 &&
						 signaledPgids.insert( l.pgid ).second ) {
						(void)sendGroupSignal( l.pgid, SIGSTOP );
					}
				}
			}
		}
	}

	void syncLegacyFlock() noexcept {
		if ( legacyLockFd_ < 0 ) {
			return;
		}
		LegacyLockMode desired = LegacyLockMode::None;
		if ( !stateMachine_.activeLeases().empty() ) {
			if ( stateMachine_.hasActiveQuietMeasurement() || stateMachine_.hasActiveExclusive() ) {
				desired = LegacyLockMode::Exclusive;
			} else {
				desired = LegacyLockMode::Shared;
			}
		}
		if ( desired == legacyLockMode_ ) {
			return;
		}
		if ( desired == LegacyLockMode::None ) {
			while ( ::flock( legacyLockFd_, LOCK_UN ) != 0 && errno == EINTR ) {
			}
			legacyLockMode_ = LegacyLockMode::None;
			return;
		}
		const int op = ( desired == LegacyLockMode::Exclusive ) ? ( LOCK_EX | LOCK_NB ) : ( LOCK_SH | LOCK_NB );
		for ( ;; ) {
			if ( ::flock( legacyLockFd_, op ) == 0 ) {
				legacyLockMode_ = desired;
				return;
			}
			if ( errno == EINTR ) {
				continue;
			}
			return;
		}
	}

	void setWriteFilter( ClientConnection& conn, bool enable ) noexcept {
		if ( conn.writeRegistered == enable ) {
			return;
		}
		struct kevent ev{};
		const uint16_t flags = enable ? static_cast<uint16_t>( EV_ADD | EV_ENABLE )
									  : static_cast<uint16_t>( EV_DELETE );
		EV_SET( &ev, static_cast<uintptr_t>( conn.fd ), EVFILT_WRITE, flags, 0u, 0, nullptr );
		(void)::kevent( kqFd_, &ev, 1, nullptr, 0, nullptr );
		conn.writeRegistered = enable;
	}

	bool enqueueWrite( int fd, std::string_view jsonLine ) {
		const auto it = connections_.find( fd );
		if ( it == connections_.end() ) {
			return false;
		}
		ClientConnection& conn = it->second;
		conn.writeBuf.append( jsonLine );
		conn.writeBuf.push_back( '\n' );
		return flushWriteBuffer( fd );
	}

	bool flushWriteBuffer( int fd ) {
		const auto it = connections_.find( fd );
		if ( it == connections_.end() ) {
			return false;
		}
		ClientConnection& conn = it->second;
		while ( !conn.writeBuf.empty() ) {
			const ssize_t n = ::write( conn.fd, conn.writeBuf.data(), conn.writeBuf.size() );
			if ( n > 0 ) {
				conn.writeBuf.erase( 0u, static_cast<size_t>( n ) );
				continue;
			}
			if ( n < 0 && errno == EINTR ) {
				continue;
			}
			if ( n < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK ) ) {
				setWriteFilter( conn, true );
				return true;
			}
			handleClientDisconnect( fd );
			return false;
		}
		setWriteFilter( conn, false );
		return true;
	}

	[[nodiscard]] static std::string formatReplyJson( bool ok, BrokerStatus status, uint64_t leaseId,
													  uint64_t ticketId, size_t reapedCount,
													  size_t admittedCount, size_t suspendedCount,
													  size_t resumedCount, std::string_view detail ) {
		std::ostringstream oss;
		oss << "{\"ok\":" << ( ok ? "true" : "false" ) << ",\"status\":\"" << brokerStatusName( status )
			<< "\",\"lease_id\":" << leaseId << ",\"ticket_id\":" << ticketId
			<< ",\"reaped_count\":" << reapedCount << ",\"admitted_count\":" << admittedCount
			<< ",\"suspended_count\":" << suspendedCount << ",\"resumed_count\":" << resumedCount
			<< ",\"detail\":\"" << detail::escapeJsonString( detail ) << "\"}";
		return oss.str();
	}

	[[nodiscard]] std::string formatStatusJson() const {
		const BrokerStateSnapshot snap = stateMachine_.snapshot();
		std::ostringstream oss;
		oss << "{\"ok\":true,\"status\":\"ok\""
			<< ",\"used_gpu\":" << snap.usedGpuSlots
			<< ",\"used_cpu\":" << snap.usedCpuSlots
			<< ",\"used_mem_mib\":" << snap.usedMemoryMib
			<< ",\"max_gpu\":" << snap.maxGpuSlots
			<< ",\"max_cpu\":" << snap.maxSharedCpuSlots
			<< ",\"max_mem_mib\":" << snap.maxManagedMemoryMib
			<< ",\"max_starvation_age\":" << snap.maxStarvationAge
			<< ",\"thermal\":\"" << thermalStateName( snap.thermalState ) << '"'
			<< ",\"active_count\":" << snap.activeLeases.size()
			<< ",\"suspended_count\":" << stateMachine_.suspendedLeaseCount()
			<< ",\"wait_count\":" << snap.waitQueue.size()
			<< ",\"crash_reaps\":" << totalCrashReaps_.load( std::memory_order_relaxed )
			<< ",\"sigstop_sent\":" << sigstopSignalsSent_.load( std::memory_order_relaxed )
			<< ",\"sigcont_sent\":" << sigcontSignalsSent_.load( std::memory_order_relaxed )
			<< ",\"canonical_hash\":\"" << detail::toHex64( snap.canonicalHash ) << '"'
			<< ",\"active\":[";
		for ( size_t i = 0u; i < snap.activeLeases.size(); ++i ) {
			const auto& l = snap.activeLeases[i];
			if ( i > 0u ) {
				oss << ',';
			}
			oss << "{\"lease_id\":" << l.leaseId << ",\"root_id\":" << l.rootLeaseId
				<< ",\"parent_id\":" << l.parentLeaseId << ",\"client_id\":" << l.clientId
				<< ",\"depth\":" << l.nestedDepth << ",\"class\":\"" << jobClassName( l.jobClass )
				<< "\",\"state\":\"" << leaseStateName( l.leaseState ) << "\",\"gpu\":" << l.chargedGpuSlots
				<< ",\"cpu\":" << l.chargedCpuSlots << ",\"mem\":" << l.chargedMemoryMib
				<< ",\"pgid\":" << l.pgid << ",\"label\":\"" << detail::escapeJsonString( l.label ) << "\"}";
		}
		oss << "],\"waiting\":[";
		for ( size_t i = 0u; i < snap.waitQueue.size(); ++i ) {
			const auto& w = snap.waitQueue[i];
			if ( i > 0u ) {
				oss << ',';
			}
			oss << "{\"ticket_id\":" << w.ticketId << ",\"client_id\":" << w.clientId << ",\"class\":\""
				<< jobClassName( w.jobClass ) << "\",\"gpu\":" << w.gpuSlots << ",\"cpu\":" << w.cpuSlots
				<< ",\"mem\":" << w.memoryMib << ",\"age\":" << w.age << ",\"pgid\":" << w.pgid
				<< ",\"label\":\"" << detail::escapeJsonString( w.label ) << "\"}";
		}
		oss << "]}";
		return oss.str();
	}

	void notifyPromotedWaiters( const BrokerTransitionResult& res, uint64_t skipLeaseId = 0u ) {
		for ( const uint64_t newLeaseId : res.admittedLeaseIds ) {
			if ( newLeaseId == skipLeaseId ) {
				continue;
			}
			const LeaseRecord* lease = nullptr;
			for ( const auto& l : stateMachine_.activeLeases() ) {
				if ( l.leaseId == newLeaseId ) {
					lease = &l;
					break;
				}
			}
			if ( lease == nullptr || lease->ticketSeq == 0u ) {
				continue;
			}
			const auto ownerIt = ticketOwnerFd_.find( lease->ticketSeq );
			if ( ownerIt == ticketOwnerFd_.end() ) {
				continue;
			}
			const int ownerFd = ownerIt->second;
			ticketOwnerFd_.erase( ownerIt );

			const auto connIt = connections_.find( ownerFd );
			if ( connIt != connections_.end() ) {
				auto& tickets = connIt->second.ownedTicketIds;
				tickets.erase( std::remove( tickets.begin(), tickets.end(), lease->ticketSeq ),
							   tickets.end() );
				connIt->second.ownedLeaseIds.push_back( newLeaseId );
				leaseOwnerFd_[newLeaseId] = ownerFd;
				const std::string msg =
					formatReplyJson( true, BrokerStatus::Admitted, newLeaseId, lease->ticketSeq, 0u, 1u,
									 res.suspendedLeaseIds.size(), res.resumedLeaseIds.size(),
									 "promoted_from_queue" );
				(void)enqueueWrite( ownerFd, msg );
			}
		}
	}

	void cleanupReapedOwnership( const std::vector<uint64_t>& reapedIds ) {
		for ( const uint64_t lid : reapedIds ) {
			const auto it = leaseOwnerFd_.find( lid );
			if ( it == leaseOwnerFd_.end() ) {
				continue;
			}
			const int ownerFd = it->second;
			leaseOwnerFd_.erase( it );
			if ( const auto cIt = connections_.find( ownerFd ); cIt != connections_.end() ) {
				auto& owned = cIt->second.ownedLeaseIds;
				owned.erase( std::remove( owned.begin(), owned.end(), lid ), owned.end() );
			}
		}
	}

	void handleClientDisconnect( int fd ) {
		const auto it = connections_.find( fd );
		if ( it == connections_.end() ) {
			return;
		}
		std::vector<uint64_t> ownedTickets = std::move( it->second.ownedTicketIds );
		std::vector<uint64_t> ownedLeases = std::move( it->second.ownedLeaseIds );
		connections_.erase( it );
		::close( fd );

		if ( config_.enableCrashReapOnEof ) {
			for ( const uint64_t tid : ownedTickets ) {
				ticketOwnerFd_.erase( tid );
				const BrokerTransitionResult res = stateMachine_.cancelWaiter( tid );
				if ( res.status == BrokerStatus::Reaped ) {
					dispatchLeaseSignals( res );
					notifyPromotedWaiters( res );
				}
			}
			for ( const uint64_t lid : ownedLeases ) {
				leaseOwnerFd_.erase( lid );
				const BrokerTransitionResult res = stateMachine_.reapHolder( lid );
				if ( res.status == BrokerStatus::Reaped ) {
					totalCrashReaps_.fetch_add( 1u, std::memory_order_relaxed );
					cleanupReapedOwnership( res.reapedLeaseIds );
					dispatchLeaseSignals( res );
					notifyPromotedWaiters( res );
				}
			}
			syncLegacyFlock();
		} else {
			for ( const uint64_t tid : ownedTickets ) {
				ticketOwnerFd_.erase( tid );
			}
			for ( const uint64_t lid : ownedLeases ) {
				leaseOwnerFd_.erase( lid );
			}
		}
	}

	[[nodiscard]] std::optional<std::string> checkAdmissionExternalGuards() const {
		if ( config_.enableExternalEditorGuard && !config_.externalEditorProcesses.empty() ) {
			auto guard = checkExternalEditorGuard( config_.externalEditorProcesses, /*excludeSelf=*/true );
			if ( !guard ) {
				return guard.error().format();
			}
		}
		if ( config_.reservedFreeMemoryMib > 0u ) {
			auto mem = queryHostMemoryInfo();
			if ( !mem ) {
				return mem.error().format();
			}
			if ( mem.value().freeMemoryMib < config_.reservedFreeMemoryMib ) {
				std::ostringstream oss;
				oss << "only " << mem.value().freeMemoryMib << " MiB free physical RAM; require "
					<< config_.reservedFreeMemoryMib << " MiB";
				return oss.str();
			}
		}
		return std::nullopt;
	}

	void refreshHostThermalStateIfConfigured() {
		if ( !config_.enableThermalNominalGate ) {
			return;
		}
		ThermalState observed = stateMachine_.thermalState();
		if ( thermalProbe_ ) {
			observed = thermalProbe_();
		} else if ( thermalNotifyToken_ >= 0 ) {
#if defined( __APPLE__ )
			uint64_t level = 0u;
			if ( ::notify_get_state( thermalNotifyToken_, &level ) == NOTIFY_STATUS_OK ) {
				observed = ( level == static_cast<uint64_t>( kOSThermalPressureLevelNominal ) )
							   ? ThermalState::Nominal
							   : ThermalState::Elevated;
			}
#endif
		}
		if ( observed != stateMachine_.thermalState() ) {
			const BrokerTransitionResult res = stateMachine_.setThermalState( observed );
			cleanupReapedOwnership( res.reapedLeaseIds );
			dispatchLeaseSignals( res );
			notifyPromotedWaiters( res );
			syncLegacyFlock();
		}
	}

	void handleJsonRequest( int fd, std::string_view line ) {
		totalRequestsProcessed_.fetch_add( 1u, std::memory_order_relaxed );
		auto parsed = engine::core::parseConfigJson( line, "<ipc>" );
		if ( !parsed || !parsed.value().isObject() ) {
			(void)enqueueWrite(
				fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
									 "malformed JSON request" ) );
			return;
		}
		const auto& obj = parsed.value().asObject();
		const auto* opVal = obj.find( "op" );
		if ( opVal == nullptr || !opVal->isString() ) {
			(void)enqueueWrite(
				fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
									 "missing string 'op' field" ) );
			return;
		}
		const std::string& op = opVal->asString();

		// 100% read-only status (NEVER acquires flock LOCK_EX or mutates state!).
		if ( op == "status" ) {
			(void)enqueueWrite( fd, formatStatusJson() );
			return;
		}

		const auto connIt = connections_.find( fd );
		if ( connIt == connections_.end() ) {
			return;
		}
		const uint32_t connClientId = connIt->second.clientId;

		auto readUintField = [&]( std::string_view key, uint64_t defaultVal ) -> std::optional<uint64_t> {
			const auto* v = obj.find( key );
			if ( v == nullptr ) {
				return defaultVal;
			}
			if ( !v->isInt() || v->asInt() < 0 ) {
				return std::nullopt;
			}
			return static_cast<uint64_t>( v->asInt() );
		};

		auto readIntField = [&]( std::string_view key, int64_t defaultVal ) -> std::optional<int64_t> {
			const auto* v = obj.find( key );
			if ( v == nullptr ) {
				return defaultVal;
			}
			if ( !v->isInt() ) {
				return std::nullopt;
			}
			return v->asInt();
		};

		if ( op == "acquire" || op == "nested" ) {
			if ( op == "acquire" ) {
				if ( const auto guardErr = checkAdmissionExternalGuards(); guardErr.has_value() ) {
					(void)enqueueWrite(
						fd, formatReplyJson( false, BrokerStatus::RejectedExternalGuard, 0u, 0u, 0u, 0u, 0u,
											 0u, *guardErr ) );
					return;
				}
			}

			JobClass jobClass = JobClass::Shared;
			if ( const auto* clsVal = obj.find( "class" ); clsVal != nullptr ) {
				if ( !clsVal->isString() ) {
					(void)enqueueWrite(
						fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
											 "'class' must be a string" ) );
					return;
				}
				const auto parsedCls = parseJobClass( clsVal->asString() );
				if ( !parsedCls.has_value() ) {
					(void)enqueueWrite(
						fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
											 "unknown job class" ) );
					return;
				}
				jobClass = *parsedCls;
			}

			const auto gpuOpt = readUintField( "gpu", 0u );
			const auto cpuOpt = readUintField( "cpu", 1u );
			const auto memOpt = readUintField( "mem", 0u );
			const auto parentOpt = readUintField( "parent_lease_id", 0u );
			const auto pgidOpt = readIntField( "pgid", 0 );
			if ( !gpuOpt || !cpuOpt || !memOpt || !parentOpt || !pgidOpt ) {
				(void)enqueueWrite(
					fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
										 "invalid numeric resource field" ) );
				return;
			}

			ResourceRequest req{};
			req.jobClass = jobClass;
			req.gpuSlots = static_cast<uint32_t>( *gpuOpt );
			req.cpuSlots = static_cast<uint32_t>( *cpuOpt );
			req.memoryMib = *memOpt;
			req.parentLeaseId = ( op == "nested" ) ? *parentOpt : 0u;
			req.clientId = connClientId;
			req.pgid = static_cast<int32_t>( *pgidOpt );
			if ( const auto* lblVal = obj.find( "label" ); lblVal != nullptr && lblVal->isString() ) {
				req.label = lblVal->asString();
			}

			const BrokerTransitionResult res =
				( op == "nested" ) ? stateMachine_.submitNested( req ) : stateMachine_.submit( req );

			if ( res.status == BrokerStatus::Admitted ) {
				connections_[fd].ownedLeaseIds.push_back( res.leaseId );
				leaseOwnerFd_[res.leaseId] = fd;
				dispatchLeaseSignals( res );
				notifyPromotedWaiters( res, /*skipLeaseId=*/res.leaseId );
				syncLegacyFlock();
			} else if ( res.status == BrokerStatus::Queued ) {
				connections_[fd].ownedTicketIds.push_back( res.ticketId );
				ticketOwnerFd_[res.ticketId] = fd;
				dispatchLeaseSignals( res );
				notifyPromotedWaiters( res );
				syncLegacyFlock();
			}

			const bool isOk = ( res.status == BrokerStatus::Admitted || res.status == BrokerStatus::Queued );
			(void)enqueueWrite(
				fd, formatReplyJson( isOk, res.status, res.leaseId, res.ticketId, res.reapedLeaseIds.size(),
									 res.admittedLeaseIds.size(), res.suspendedLeaseIds.size(),
									 res.resumedLeaseIds.size(), res.detail ) );
			return;
		}

		if ( op == "release" ) {
			const auto lidOpt = readUintField( "lease_id", 0u );
			if ( !lidOpt || *lidOpt == 0u ) {
				(void)enqueueWrite(
					fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
										 "missing valid lease_id" ) );
				return;
			}
			const BrokerTransitionResult res = stateMachine_.release( *lidOpt );
			if ( res.status == BrokerStatus::Released ) {
				cleanupReapedOwnership( res.reapedLeaseIds );
				dispatchLeaseSignals( res );
				notifyPromotedWaiters( res );
				syncLegacyFlock();
			}
			const bool isOk = ( res.status == BrokerStatus::Released );
			(void)enqueueWrite(
				fd, formatReplyJson( isOk, res.status, res.leaseId, 0u, res.reapedLeaseIds.size(),
									 res.admittedLeaseIds.size(), res.suspendedLeaseIds.size(),
									 res.resumedLeaseIds.size(), res.detail ) );
			return;
		}

		if ( op == "cancel" ) {
			const auto tidOpt = readUintField( "ticket_id", 0u );
			if ( !tidOpt || *tidOpt == 0u ) {
				(void)enqueueWrite(
					fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
										 "missing valid ticket_id" ) );
				return;
			}
			const BrokerTransitionResult res = stateMachine_.cancelWaiter( *tidOpt );
			if ( res.status == BrokerStatus::Reaped ) {
				ticketOwnerFd_.erase( *tidOpt );
				if ( const auto cIt = connections_.find( fd ); cIt != connections_.end() ) {
					auto& tvec = cIt->second.ownedTicketIds;
					tvec.erase( std::remove( tvec.begin(), tvec.end(), *tidOpt ), tvec.end() );
				}
				dispatchLeaseSignals( res );
				notifyPromotedWaiters( res );
				syncLegacyFlock();
			}
			const bool isOk = ( res.status == BrokerStatus::Reaped );
			(void)enqueueWrite(
				fd, formatReplyJson( isOk, res.status, 0u, *tidOpt, 0u, res.admittedLeaseIds.size(),
									 res.suspendedLeaseIds.size(), res.resumedLeaseIds.size(), res.detail ) );
			return;
		}

		if ( op == "set_thermal" ) {
			const auto* stVal = obj.find( "state" );
			if ( stVal == nullptr || !stVal->isString() ) {
				(void)enqueueWrite(
					fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
										 "missing string 'state' ('nominal' or 'elevated')" ) );
				return;
			}
			const auto parsedSt = parseThermalState( stVal->asString() );
			if ( !parsedSt.has_value() ) {
				(void)enqueueWrite(
					fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
										 "invalid thermal state" ) );
				return;
			}
			const BrokerTransitionResult res = stateMachine_.setThermalState( *parsedSt );
			cleanupReapedOwnership( res.reapedLeaseIds );
			dispatchLeaseSignals( res );
			notifyPromotedWaiters( res );
			syncLegacyFlock();
			(void)enqueueWrite(
				fd, formatReplyJson( true, res.status, res.leaseId, 0u, res.reapedLeaseIds.size(),
									 res.admittedLeaseIds.size(), res.suspendedLeaseIds.size(),
									 res.resumedLeaseIds.size(), res.detail ) );
			return;
		}

		(void)enqueueWrite(
			fd, formatReplyJson( false, BrokerStatus::RejectedInvalid, 0u, 0u, 0u, 0u, 0u, 0u,
								 "unknown op: " + op ) );
	}

	void acceptPendingClients() {
		for ( ;; ) {
			const int clientFd = ::accept( listenFd_, nullptr, nullptr );
			if ( clientFd < 0 ) {
				if ( errno == EINTR ) {
					continue;
				}
				break;
			}
			if ( !detail::setNonBlockingAndCloexec( clientFd ) ) {
				::close( clientFd );
				continue;
			}
			detail::disableSigpipe( clientFd );

			ClientConnection conn{};
			conn.fd = clientFd;
			conn.clientId = nextClientId_++;
			connections_.emplace( clientFd, std::move( conn ) );

			struct kevent ev{};
			EV_SET( &ev, static_cast<uintptr_t>( clientFd ), EVFILT_READ, EV_ADD | EV_ENABLE, 0u, 0, nullptr );
			if ( ::kevent( kqFd_, &ev, 1, nullptr, 0, nullptr ) != 0 ) {
				connections_.erase( clientFd );
				::close( clientFd );
			}
		}
	}

	void handleClientReadable( int fd, bool sawKqueueEof ) {
		std::array<char, 4096> buf{};
		bool eofOrError = false;
		for ( ;; ) {
			const ssize_t n = ::read( fd, buf.data(), buf.size() );
			if ( n > 0 ) {
				const auto it = connections_.find( fd );
				if ( it == connections_.end() ) {
					return;
				}
				it->second.readBuf.append( buf.data(), static_cast<size_t>( n ) );
				if ( it->second.readBuf.size() > kMaxClientLineBytes ) {
					handleClientDisconnect( fd );
					return;
				}
				continue;
			}
			if ( n == 0 ) {
				eofOrError = true;
				break;
			}
			if ( errno == EINTR ) {
				continue;
			}
			if ( errno == EAGAIN || errno == EWOULDBLOCK ) {
				break;
			}
			eofOrError = true;
			break;
		}

		// Process all complete newline-delimited JSON requests before handling EOF.
		for ( ;; ) {
			const auto it = connections_.find( fd );
			if ( it == connections_.end() ) {
				return;
			}
			const size_t nl = it->second.readBuf.find( '\n' );
			if ( nl == std::string::npos ) {
				break;
			}
			std::string line = it->second.readBuf.substr( 0u, nl );
			if ( !line.empty() && line.back() == '\r' ) {
				line.pop_back();
			}
			it->second.readBuf.erase( 0u, nl + 1u );
			if ( !line.empty() ) {
				handleJsonRequest( fd, line );
			}
		}

		if ( eofOrError || sawKqueueEof ) {
			handleClientDisconnect( fd );
		}
	}

	void eventLoop() {
		std::array<struct kevent, 64> events{};
		struct timespec timeout{};
		timeout.tv_sec = 0;
		timeout.tv_nsec = 200000000L; // 200 ms safety fallback (EVFILT_USER wakes immediately!)

		while ( !stopRequested_.load( std::memory_order_acquire ) ) {
			const int n = ::kevent( kqFd_, nullptr, 0, events.data(), static_cast<int>( events.size() ),
									&timeout );
			if ( n < 0 ) {
				if ( errno == EINTR ) {
					continue;
				}
				break;
			}
			for ( int i = 0; i < n; ++i ) {
				const struct kevent& ev = events[static_cast<size_t>( i )];
				if ( ev.filter == EVFILT_USER && ev.ident == kWakeupUserIdent ) {
					continue;
				}
				const int fd = static_cast<int>( ev.ident );
				if ( fd == listenFd_ && ev.filter == EVFILT_READ ) {
					acceptPendingClients();
					continue;
				}
				if ( thermalNotifyFd_ >= 0 && fd == thermalNotifyFd_ && ev.filter == EVFILT_READ ) {
					int tokenDrain = 0;
					while ( ::read( thermalNotifyFd_, &tokenDrain, sizeof( tokenDrain ) ) > 0 ) {
					}
					refreshHostThermalStateIfConfigured();
					continue;
				}
				if ( ev.filter == EVFILT_READ ) {
					const bool sawEof = ( ( ev.flags & EV_EOF ) != 0u );
					handleClientReadable( fd, sawEof );
				} else if ( ev.filter == EVFILT_WRITE ) {
					(void)flushWriteBuffer( fd );
				}
			}
		}

		// On clean daemon shutdown, unconditionally resume any SIGSTOPped process groups!
		std::vector<uint64_t> activeIds;
		for ( const auto& l : stateMachine_.activeLeases() ) {
			if ( !l.isNested() ) {
				activeIds.push_back( l.leaseId );
			}
		}
		for ( const uint64_t lid : activeIds ) {
			const BrokerTransitionResult res = stateMachine_.reapHolder( lid );
			dispatchLeaseSignals( res );
		}
		syncLegacyFlock();

		for ( auto& [cfd, conn] : connections_ ) {
			(void)conn;
			::close( cfd );
		}
		connections_.clear();
		ticketOwnerFd_.clear();
		leaseOwnerFd_.clear();
		running_.store( false, std::memory_order_release );
	}

public:
	explicit BrokerDaemonServer( DeterministicResourceBrokerConfig config,
								 ProcessSignalHookFn signalHook = {},
								 ThermalProbeFn thermalProbe = {} )
		: config_( std::move( config ) ),
		  stateMachine_( config_, FaultInjectionMode::None ),
		  signalHook_( std::move( signalHook ) ),
		  thermalProbe_( std::move( thermalProbe ) ) {}

	BrokerDaemonServer( const BrokerDaemonServer& ) = delete;
	BrokerDaemonServer& operator=( const BrokerDaemonServer& ) = delete;

	~BrokerDaemonServer() noexcept { stop(); }

	[[nodiscard]] BrokerResult<engine::fx::Unit> start() {
		if ( running_.load( std::memory_order_acquire ) ) {
			return brokerOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		if ( config_.socketPath.empty() || config_.socketPath.size() > kMaxUnixSocketPathChars ) {
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::InvalidArgument,
												"socket_path must be 1.." +
													std::to_string( kMaxUnixSocketPathChars ) + " bytes" );
		}

		const std::filesystem::path sockPath( config_.socketPath );
		std::error_code ec;
		if ( sockPath.has_parent_path() && !sockPath.parent_path().empty() ) {
			std::filesystem::create_directories( sockPath.parent_path(), ec );
			if ( ec ) {
				return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
													"failed to create socket directory: " + ec.message() );
			}
		}
		(void)::unlink( config_.socketPath.c_str() );

		listenFd_ = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( listenFd_ < 0 ) {
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												std::string( "socket(AF_UNIX) failed: " ) +
													std::strerror( errno ) );
		}
		if ( !detail::setNonBlockingAndCloexec( listenFd_ ) ) {
			::close( listenFd_ );
			listenFd_ = -1;
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												"failed to set O_NONBLOCK/FD_CLOEXEC on listen socket" );
		}

		struct sockaddr_un addr{};
		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, config_.socketPath.data(), config_.socketPath.size() );
		addr.sun_path[config_.socketPath.size()] = '\0';
		const socklen_t addrLen =
			static_cast<socklen_t>( offsetof( struct sockaddr_un, sun_path ) + config_.socketPath.size() + 1u );

		if ( ::bind( listenFd_, reinterpret_cast<struct sockaddr*>( &addr ), addrLen ) != 0 ) {
			const int err = errno;
			::close( listenFd_ );
			listenFd_ = -1;
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												std::string( "bind() failed on " ) + config_.socketPath + ": " +
													std::strerror( err ) );
		}
		ownsSocketFile_ = true;

		if ( ::listen( listenFd_, 128 ) != 0 ) {
			const int err = errno;
			::close( listenFd_ );
			listenFd_ = -1;
			(void)::unlink( config_.socketPath.c_str() );
			ownsSocketFile_ = false;
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												std::string( "listen() failed: " ) + std::strerror( err ) );
		}

		kqFd_ = ::kqueue();
		if ( kqFd_ < 0 ) {
			const int err = errno;
			::close( listenFd_ );
			listenFd_ = -1;
			(void)::unlink( config_.socketPath.c_str() );
			ownsSocketFile_ = false;
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												std::string( "kqueue() failed: " ) + std::strerror( err ) );
		}
		(void)::fcntl( kqFd_, F_SETFD, FD_CLOEXEC );

		std::array<struct kevent, 2> initEvents{};
		EV_SET( &initEvents[0], static_cast<uintptr_t>( listenFd_ ), EVFILT_READ, EV_ADD | EV_ENABLE, 0u, 0,
				nullptr );
		EV_SET( &initEvents[1], kWakeupUserIdent, EVFILT_USER, EV_ADD | EV_CLEAR, 0u, 0, nullptr );
		if ( ::kevent( kqFd_, initEvents.data(), static_cast<int>( initEvents.size() ), nullptr, 0,
					   nullptr ) != 0 ) {
			const int err = errno;
			::close( kqFd_ );
			kqFd_ = -1;
			::close( listenFd_ );
			listenFd_ = -1;
			(void)::unlink( config_.socketPath.c_str() );
			ownsSocketFile_ = false;
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												std::string( "kevent() init failed: " ) + std::strerror( err ) );
		}

		// Optional legacy flock dual-lock bridge.
		if ( !config_.legacyLockPath.empty() ) {
			const std::filesystem::path lp( config_.legacyLockPath );
			if ( lp.has_parent_path() && !lp.parent_path().empty() ) {
				std::filesystem::create_directories( lp.parent_path(), ec );
			}
			legacyLockFd_ = ::open( config_.legacyLockPath.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644 );
		}

		// Optional Darwin kqueue thermal notification registration (only when no custom probe overrides).
#if defined( __APPLE__ )
		if ( config_.enableThermalNominalGate && !thermalProbe_ ) {
			int nfd = -1;
			int tok = NOTIFY_TOKEN_INVALID;
			if ( ::notify_register_file_descriptor( kOSThermalNotificationPressureLevelName, &nfd, 0, &tok ) ==
					 NOTIFY_STATUS_OK &&
				 nfd >= 0 ) {
				if ( detail::setNonBlockingAndCloexec( nfd ) ) {
					thermalNotifyFd_ = nfd;
					thermalNotifyToken_ = tok;
					struct kevent tev{};
					EV_SET( &tev, static_cast<uintptr_t>( thermalNotifyFd_ ), EVFILT_READ, EV_ADD | EV_ENABLE,
							0u, 0, nullptr );
					(void)::kevent( kqFd_, &tev, 1, nullptr, 0, nullptr );
				} else {
					(void)::notify_cancel( tok );
				}
			}
		}
#endif

		stopRequested_.store( false, std::memory_order_release );
		running_.store( true, std::memory_order_release );
		serverThread_ = std::thread( [this]() { eventLoop(); } );
		return brokerOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void stop() noexcept {
		stopRequested_.store( true, std::memory_order_release );
		if ( kqFd_ >= 0 ) {
			struct kevent ev{};
			EV_SET( &ev, kWakeupUserIdent, EVFILT_USER, 0u, NOTE_TRIGGER, 0, nullptr );
			(void)::kevent( kqFd_, &ev, 1, nullptr, 0, nullptr );
		}
		if ( serverThread_.joinable() ) {
			serverThread_.join();
		}
#if defined( __APPLE__ )
		if ( thermalNotifyToken_ >= 0 ) {
			(void)::notify_cancel( thermalNotifyToken_ );
			thermalNotifyToken_ = -1;
			thermalNotifyFd_ = -1;
		}
#endif
		if ( kqFd_ >= 0 ) {
			::close( kqFd_ );
			kqFd_ = -1;
		}
		if ( listenFd_ >= 0 ) {
			::close( listenFd_ );
			listenFd_ = -1;
		}
		if ( legacyLockFd_ >= 0 ) {
			if ( legacyLockMode_ != LegacyLockMode::None ) {
				while ( ::flock( legacyLockFd_, LOCK_UN ) != 0 && errno == EINTR ) {
				}
				legacyLockMode_ = LegacyLockMode::None;
			}
			::close( legacyLockFd_ );
			legacyLockFd_ = -1;
		}
		if ( ownsSocketFile_ ) {
			(void)::unlink( config_.socketPath.c_str() );
			ownsSocketFile_ = false;
		}
		running_.store( false, std::memory_order_release );
	}

	[[nodiscard]] bool isRunning() const noexcept { return running_.load( std::memory_order_acquire ); }
	[[nodiscard]] uint64_t totalCrashReaps() const noexcept {
		return totalCrashReaps_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] uint64_t totalRequestsProcessed() const noexcept {
		return totalRequestsProcessed_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] uint64_t sigstopSignalsSent() const noexcept {
		return sigstopSignalsSent_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] uint64_t sigcontSignalsSent() const noexcept {
		return sigcontSignalsSent_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] const std::string& socketPath() const noexcept { return config_.socketPath; }
};

// ============================================================================
// Move-Only RAII BrokerClient (AF_UNIX JSON-Line IPC)
// ============================================================================

class BrokerClient {
	int fd_ = -1;
	std::string readBuf_{};

	explicit BrokerClient( int fd ) noexcept : fd_( fd ) {}

	[[nodiscard]] BrokerResult<std::string> readLine( uint32_t timeoutMs ) {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		for ( ;; ) {
			const size_t nl = readBuf_.find( '\n' );
			if ( nl != std::string::npos ) {
				std::string line = readBuf_.substr( 0u, nl );
				if ( !line.empty() && line.back() == '\r' ) {
					line.pop_back();
				}
				readBuf_.erase( 0u, nl + 1u );
				return brokerOk<std::string>( std::move( line ) );
			}

			std::array<char, 4096> buf{};
			const ssize_t n = ::read( fd_, buf.data(), buf.size() );
			if ( n > 0 ) {
				readBuf_.append( buf.data(), static_cast<size_t>( n ) );
				continue;
			}
			if ( n == 0 ) {
				return brokerErr<std::string>( BrokerErrorCode::IoError, "broker closed connection (EOF)" );
			}
			if ( errno == EINTR ) {
				continue;
			}
			if ( errno == EAGAIN || errno == EWOULDBLOCK ) {
				const auto now = std::chrono::steady_clock::now();
				if ( now >= deadline ) {
					return brokerErr<std::string>( BrokerErrorCode::Timeout,
												   "timed out waiting for broker response" );
				}
				const auto rem =
					std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count();
				if ( !detail::pollFdWait( fd_, POLLIN,
										  static_cast<uint32_t>( std::max<int64_t>( 1, rem ) ) ) ) {
					return brokerErr<std::string>( BrokerErrorCode::Timeout,
												   "timed out polling broker socket" );
				}
				continue;
			}
			return brokerErr<std::string>( BrokerErrorCode::IoError,
										   std::string( "read() failed: " ) + std::strerror( errno ) );
		}
	}

	[[nodiscard]] BrokerResult<engine::fx::Unit> sendJsonLine( std::string_view json, uint32_t timeoutMs ) {
		if ( fd_ < 0 ) {
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError, "client is not connected" );
		}
		std::string framed;
		framed.reserve( json.size() + 1u );
		framed.append( json );
		framed.push_back( '\n' );
		if ( !detail::writeAllWithTimeout( fd_, framed, timeoutMs ) ) {
			return brokerErr<engine::fx::Unit>( BrokerErrorCode::IoError,
												"failed to write request to broker socket" );
		}
		return brokerOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] static BrokerResult<BrokerClientReply> parseReplyLine( std::string_view line ) {
		auto parsed = engine::core::parseConfigJson( line, "<broker_reply>" );
		if ( !parsed || !parsed.value().isObject() ) {
			return brokerErr<BrokerClientReply>( BrokerErrorCode::ProtocolError,
												 "malformed JSON reply from broker" );
		}
		const auto& obj = parsed.value().asObject();
		BrokerClientReply rep{};
		if ( const auto* v = obj.find( "ok" ); v != nullptr && v->isBool() ) {
			rep.ok = v->asBool();
		}
		if ( const auto* v = obj.find( "status" ); v != nullptr && v->isString() ) {
			if ( const auto st = parseBrokerStatus( v->asString() ); st.has_value() ) {
				rep.status = *st;
			}
		}
		if ( const auto* v = obj.find( "lease_id" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.leaseId = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "ticket_id" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.ticketId = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "reaped_count" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.reapedCount = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "admitted_count" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.admittedCount = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "suspended_count" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.suspendedCount = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "resumed_count" ); v != nullptr && v->isInt() && v->asInt() >= 0 ) {
			rep.resumedCount = static_cast<uint64_t>( v->asInt() );
		}
		if ( const auto* v = obj.find( "detail" ); v != nullptr && v->isString() ) {
			rep.detail = v->asString();
		}
		return brokerOk<BrokerClientReply>( std::move( rep ) );
	}

public:
	BrokerClient() = default;
	BrokerClient( const BrokerClient& ) = delete;
	BrokerClient& operator=( const BrokerClient& ) = delete;

	BrokerClient( BrokerClient&& other ) noexcept
		: fd_( std::exchange( other.fd_, -1 ) ), readBuf_( std::move( other.readBuf_ ) ) {}

	BrokerClient& operator=( BrokerClient&& other ) noexcept {
		if ( this != &other ) {
			close();
			fd_ = std::exchange( other.fd_, -1 );
			readBuf_ = std::move( other.readBuf_ );
		}
		return *this;
	}

	~BrokerClient() noexcept { close(); }

	[[nodiscard]] static BrokerResult<BrokerClient> connect( const std::filesystem::path& socketPath,
															 uint32_t timeoutMs = 5000u ) {
		const std::string pathStr = socketPath.string();
		if ( pathStr.empty() || pathStr.size() > kMaxUnixSocketPathChars ) {
			return brokerErr<BrokerClient>( BrokerErrorCode::InvalidArgument,
											"socket path length invalid for AF_UNIX" );
		}
		const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( fd < 0 ) {
			return brokerErr<BrokerClient>( BrokerErrorCode::IoError,
											std::string( "socket() failed: " ) + std::strerror( errno ) );
		}
		if ( !detail::setNonBlockingAndCloexec( fd ) ) {
			::close( fd );
			return brokerErr<BrokerClient>( BrokerErrorCode::IoError, "failed setting socket flags" );
		}
		detail::disableSigpipe( fd );

		struct sockaddr_un addr{};
		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, pathStr.data(), pathStr.size() );
		addr.sun_path[pathStr.size()] = '\0';
		const socklen_t addrLen =
			static_cast<socklen_t>( offsetof( struct sockaddr_un, sun_path ) + pathStr.size() + 1u );

		for ( ;; ) {
			if ( ::connect( fd, reinterpret_cast<struct sockaddr*>( &addr ), addrLen ) == 0 ) {
				break;
			}
			if ( errno == EINTR ) {
				continue;
			}
			if ( errno == EINPROGRESS || errno == EAGAIN ) {
				if ( !detail::pollFdWait( fd, POLLOUT, timeoutMs ) ) {
					::close( fd );
					return brokerErr<BrokerClient>( BrokerErrorCode::Timeout, "connect() timed out" );
				}
				int soErr = 0;
				socklen_t soLen = static_cast<socklen_t>( sizeof( soErr ) );
				if ( ::getsockopt( fd, SOL_SOCKET, SO_ERROR, &soErr, &soLen ) != 0 || soErr != 0 ) {
					::close( fd );
					return brokerErr<BrokerClient>( BrokerErrorCode::IoError,
													std::string( "connect() failed: " ) +
														std::strerror( soErr != 0 ? soErr : errno ) );
				}
				break;
			}
			const int err = errno;
			::close( fd );
			return brokerErr<BrokerClient>( BrokerErrorCode::IoError,
											std::string( "connect() failed on " ) + pathStr + ": " +
												std::strerror( err ) );
		}
		return brokerOk<BrokerClient>( BrokerClient( fd ) );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> submitAcquire( const ResourceRequest& req,
																 uint32_t timeoutMs = 5000u ) {
		std::ostringstream oss;
		oss << "{\"op\":\"acquire\",\"class\":\"" << jobClassName( req.jobClass )
			<< "\",\"gpu\":" << req.gpuSlots << ",\"cpu\":" << req.cpuSlots
			<< ",\"mem\":" << req.memoryMib << ",\"pgid\":" << req.pgid << ",\"label\":\""
			<< detail::escapeJsonString( req.label ) << "\"}";
		if ( auto st = sendJsonLine( oss.str(), timeoutMs ); !st ) {
			return brokerErr<BrokerClientReply>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> waitForQueuedAdmission( uint32_t timeoutMs = 5000u ) {
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> acquireBlocking( const ResourceRequest& req,
																   uint32_t timeoutMs = 5000u ) {
		auto rep = submitAcquire( req, timeoutMs );
		if ( !rep ) {
			return rep;
		}
		if ( rep.value().status == BrokerStatus::Queued ) {
			return waitForQueuedAdmission( timeoutMs );
		}
		return rep;
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> acquireNested( const ResourceRequest& req,
																 uint32_t timeoutMs = 5000u ) {
		std::ostringstream oss;
		oss << "{\"op\":\"nested\",\"parent_lease_id\":" << req.parentLeaseId << ",\"class\":\""
			<< jobClassName( req.jobClass ) << "\",\"gpu\":" << req.gpuSlots << ",\"cpu\":" << req.cpuSlots
			<< ",\"mem\":" << req.memoryMib << ",\"pgid\":" << req.pgid << ",\"label\":\""
			<< detail::escapeJsonString( req.label ) << "\"}";
		if ( auto st = sendJsonLine( oss.str(), timeoutMs ); !st ) {
			return brokerErr<BrokerClientReply>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> release( uint64_t leaseId, uint32_t timeoutMs = 5000u ) {
		const std::string payload = "{\"op\":\"release\",\"lease_id\":" + std::to_string( leaseId ) + "}";
		if ( auto st = sendJsonLine( payload, timeoutMs ); !st ) {
			return brokerErr<BrokerClientReply>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> cancelWaiter( uint64_t ticketId,
																uint32_t timeoutMs = 5000u ) {
		const std::string payload = "{\"op\":\"cancel\",\"ticket_id\":" + std::to_string( ticketId ) + "}";
		if ( auto st = sendJsonLine( payload, timeoutMs ); !st ) {
			return brokerErr<BrokerClientReply>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerClientReply> setThermalState( ThermalState state,
																   uint32_t timeoutMs = 5000u ) {
		const std::string payload = std::string( "{\"op\":\"set_thermal\",\"state\":\"" ) +
									std::string( thermalStateName( state ) ) + "\"}";
		if ( auto st = sendJsonLine( payload, timeoutMs ); !st ) {
			return brokerErr<BrokerClientReply>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerClientReply>( std::move( line ).error() );
		}
		return parseReplyLine( line.value() );
	}

	[[nodiscard]] BrokerResult<BrokerDaemonStatus> status( uint32_t timeoutMs = 5000u ) {
		if ( auto st = sendJsonLine( "{\"op\":\"status\"}", timeoutMs ); !st ) {
			return brokerErr<BrokerDaemonStatus>( std::move( st ).error() );
		}
		auto line = readLine( timeoutMs );
		if ( !line ) {
			return brokerErr<BrokerDaemonStatus>( std::move( line ).error() );
		}
		auto parsed = engine::core::parseConfigJson( line.value(), "<broker_status>" );
		if ( !parsed || !parsed.value().isObject() ) {
			return brokerErr<BrokerDaemonStatus>( BrokerErrorCode::ProtocolError,
												  "malformed status JSON from broker" );
		}
		const auto& obj = parsed.value().asObject();
		BrokerDaemonStatus out{};
		auto getU64 = [&]( std::string_view key ) -> uint64_t {
			const auto* v = obj.find( key );
			return ( v != nullptr && v->isInt() && v->asInt() >= 0 ) ? static_cast<uint64_t>( v->asInt() )
																	 : 0u;
		};
		out.usedGpuSlots = static_cast<uint32_t>( getU64( "used_gpu" ) );
		out.usedCpuSlots = static_cast<uint32_t>( getU64( "used_cpu" ) );
		out.usedMemoryMib = getU64( "used_mem_mib" );
		out.maxGpuSlots = static_cast<uint32_t>( getU64( "max_gpu" ) );
		out.maxSharedCpuSlots = static_cast<uint32_t>( getU64( "max_cpu" ) );
		out.maxManagedMemoryMib = getU64( "max_mem_mib" );
		out.maxStarvationAge = static_cast<uint32_t>( getU64( "max_starvation_age" ) );
		out.activeCount = getU64( "active_count" );
		out.suspendedCount = getU64( "suspended_count" );
		out.waitCount = getU64( "wait_count" );
		out.crashReaps = getU64( "crash_reaps" );
		out.sigstopSignalsSent = getU64( "sigstop_sent" );
		out.sigcontSignalsSent = getU64( "sigcont_sent" );
		if ( const auto* v = obj.find( "thermal" ); v != nullptr && v->isString() ) {
			if ( const auto ts = parseThermalState( v->asString() ); ts.has_value() ) {
				out.thermalState = *ts;
			}
		}
		if ( const auto* v = obj.find( "canonical_hash" ); v != nullptr && v->isString() ) {
			out.canonicalHashHex = v->asString();
		}
		if ( const auto* arr = obj.find( "active" ); arr != nullptr && arr->isArray() ) {
			for ( size_t i = 0u; i < arr->asArray().size(); ++i ) {
				const auto& item = arr->asArray()[i];
				if ( !item.isObject() ) {
					continue;
				}
				const auto& o = item.asObject();
				LeaseRecord lr{};
				if ( const auto* f = o.find( "lease_id" ); f != nullptr && f->isInt() ) {
					lr.leaseId = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "root_id" ); f != nullptr && f->isInt() ) {
					lr.rootLeaseId = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "parent_id" ); f != nullptr && f->isInt() ) {
					lr.parentLeaseId = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "client_id" ); f != nullptr && f->isInt() ) {
					lr.clientId = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "depth" ); f != nullptr && f->isInt() ) {
					lr.nestedDepth = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "class" ); f != nullptr && f->isString() ) {
					if ( const auto c = parseJobClass( f->asString() ); c.has_value() ) {
						lr.jobClass = *c;
					}
				}
				if ( const auto* f = o.find( "state" ); f != nullptr && f->isString() ) {
					lr.leaseState = ( f->asString() == "suspended" ) ? LeaseState::Suspended
																	 : LeaseState::Running;
				}
				if ( const auto* f = o.find( "gpu" ); f != nullptr && f->isInt() ) {
					lr.chargedGpuSlots = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "cpu" ); f != nullptr && f->isInt() ) {
					lr.chargedCpuSlots = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "mem" ); f != nullptr && f->isInt() ) {
					lr.chargedMemoryMib = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "pgid" ); f != nullptr && f->isInt() ) {
					lr.pgid = static_cast<int32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "label" ); f != nullptr && f->isString() ) {
					lr.label = f->asString();
				}
				out.activeLeases.push_back( std::move( lr ) );
			}
		}
		if ( const auto* arr = obj.find( "waiting" ); arr != nullptr && arr->isArray() ) {
			for ( size_t i = 0u; i < arr->asArray().size(); ++i ) {
				const auto& item = arr->asArray()[i];
				if ( !item.isObject() ) {
					continue;
				}
				const auto& o = item.asObject();
				WaitTicket wt{};
				if ( const auto* f = o.find( "ticket_id" ); f != nullptr && f->isInt() ) {
					wt.ticketId = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "client_id" ); f != nullptr && f->isInt() ) {
					wt.clientId = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "class" ); f != nullptr && f->isString() ) {
					if ( const auto c = parseJobClass( f->asString() ); c.has_value() ) {
						wt.jobClass = *c;
					}
				}
				if ( const auto* f = o.find( "gpu" ); f != nullptr && f->isInt() ) {
					wt.gpuSlots = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "cpu" ); f != nullptr && f->isInt() ) {
					wt.cpuSlots = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "mem" ); f != nullptr && f->isInt() ) {
					wt.memoryMib = static_cast<uint64_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "age" ); f != nullptr && f->isInt() ) {
					wt.age = static_cast<uint32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "pgid" ); f != nullptr && f->isInt() ) {
					wt.pgid = static_cast<int32_t>( f->asInt() );
				}
				if ( const auto* f = o.find( "label" ); f != nullptr && f->isString() ) {
					wt.label = f->asString();
				}
				out.waitQueue.push_back( std::move( wt ) );
			}
		}
		return brokerOk<BrokerDaemonStatus>( std::move( out ) );
	}

	// Hard-closes the underlying kernel descriptor without sending a release RPC,
	// simulating SIGKILL / process crash to verify instant kqueue EV_EOF reaping.
	void simulateCrashHardClose() noexcept {
		if ( fd_ >= 0 ) {
			::close( fd_ );
			fd_ = -1;
		}
		readBuf_.clear();
	}

	void close() noexcept { simulateCrashHardClose(); }

	[[nodiscard]] bool isConnected() const noexcept { return fd_ >= 0; }
	[[nodiscard]] int rawFd() const noexcept { return fd_; }
};

} // namespace engine::build::broker
