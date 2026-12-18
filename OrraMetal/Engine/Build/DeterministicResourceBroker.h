#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::build::broker {

// ============================================================================
// OrraMetal Deterministic Multi-Resource Broker & Explicit-State Model Checker
// Pure C++20 Contracts & Mirrored Config Schema
//
// Mirrors:
//   OrraMetal/Engine/Config/Build/deterministic_resource_broker_config.json
//
// Core architectural guarantees:
//   1. No global lock for compiles: jobs declare exact (cores, memoryMib,
//      gpuSlots) tuples and run concurrently whenever resources fit and no
//      QuietMeasurement or Exclusive lease isolates the machine.
//   2. Atomic all-at-once single-step grants -> deadlock-free by construction.
//   3. Zero head-of-line blocking with aging + hard starvation bound:
//      smaller jobs backfill around a blocked larger waiter, incrementing its
//      age until maxStarvationAge enters Aging-Reserved mode.
//   4. Scoped QuietMeasurement lease: parks new admissions, suspends active
//      compile process groups (SIGSTOP), waits for Nominal thermal state,
//      grants exclusive GPU alone, and unconditionally resumes (SIGCONT) all
//      suspended jobs on release, thermal preemption, or measurer crash.
//   5. Non-escalating nested grants inheriting parent budget at 0 extra cost.
//   6. Kernel-held AF_UNIX leases via macOS kqueue (EV_EOF crash reaping).
// ============================================================================

inline constexpr size_t kMaxUnixSocketPathChars = 103u; // macOS sockaddr_un::sun_path (104 - NUL)

// Privilege lattice: Shared (0) < Exclusive (1) < QuietMeasurement (2).
// Nested child requests succeed only if child.jobClass <= parent.jobClass
// and child resource budget <= parent resource budget.
enum class JobClass : uint8_t {
	Shared = 0u,
	Exclusive = 1u,
	QuietMeasurement = 2u,
};

[[nodiscard]] constexpr std::string_view jobClassName( JobClass cls ) noexcept {
	switch ( cls ) {
		case JobClass::Shared:
			return "shared";
		case JobClass::Exclusive:
			return "exclusive";
		case JobClass::QuietMeasurement:
			return "quiet_measurement";
	}
	return "shared";
}

[[nodiscard]] inline std::optional<JobClass> parseJobClass( std::string_view text ) noexcept {
	if ( text == "shared" ) {
		return JobClass::Shared;
	}
	if ( text == "exclusive" ) {
		return JobClass::Exclusive;
	}
	if ( text == "quiet_measurement" || text == "quiet" ) {
		return JobClass::QuietMeasurement;
	}
	return std::nullopt;
}

[[nodiscard]] constexpr bool isAllowedNestedClass( JobClass child, JobClass parent ) noexcept {
	return static_cast<uint8_t>( child ) <= static_cast<uint8_t>( parent );
}

enum class LeaseState : uint8_t {
	Running = 0u,
	Suspended = 1u,
};

[[nodiscard]] constexpr std::string_view leaseStateName( LeaseState state ) noexcept {
	switch ( state ) {
		case LeaseState::Running:
			return "running";
		case LeaseState::Suspended:
			return "suspended";
	}
	return "running";
}

enum class ThermalState : uint8_t {
	Nominal = 0u,
	Elevated = 1u,
};

[[nodiscard]] constexpr std::string_view thermalStateName( ThermalState state ) noexcept {
	switch ( state ) {
		case ThermalState::Nominal:
			return "nominal";
		case ThermalState::Elevated:
			return "elevated";
	}
	return "nominal";
}

[[nodiscard]] inline std::optional<ThermalState> parseThermalState( std::string_view text ) noexcept {
	if ( text == "nominal" ) {
		return ThermalState::Nominal;
	}
	if ( text == "elevated" ) {
		return ThermalState::Elevated;
	}
	return std::nullopt;
}

enum class BrokerStatus : uint8_t {
	Admitted = 0u,
	Queued,
	RejectedInvalid,
	RejectedEscalation,
	RejectedQueueFull,
	RejectedCapacityExceeded,
	RejectedExternalGuard,
	Reaped,
	Released,
	ThermalPreempted,
	NotFound,
};

[[nodiscard]] constexpr std::string_view brokerStatusName( BrokerStatus status ) noexcept {
	switch ( status ) {
		case BrokerStatus::Admitted:
			return "admitted";
		case BrokerStatus::Queued:
			return "queued";
		case BrokerStatus::RejectedInvalid:
			return "rejected_invalid";
		case BrokerStatus::RejectedEscalation:
			return "rejected_escalation";
		case BrokerStatus::RejectedQueueFull:
			return "rejected_queue_full";
		case BrokerStatus::RejectedCapacityExceeded:
			return "rejected_capacity_exceeded";
		case BrokerStatus::RejectedExternalGuard:
			return "rejected_external_guard";
		case BrokerStatus::Reaped:
			return "reaped";
		case BrokerStatus::Released:
			return "released";
		case BrokerStatus::ThermalPreempted:
			return "thermal_preempted";
		case BrokerStatus::NotFound:
			return "not_found";
	}
	return "rejected_invalid";
}

[[nodiscard]] inline std::optional<BrokerStatus> parseBrokerStatus( std::string_view text ) noexcept {
	if ( text == "admitted" ) {
		return BrokerStatus::Admitted;
	}
	if ( text == "queued" ) {
		return BrokerStatus::Queued;
	}
	if ( text == "rejected_invalid" ) {
		return BrokerStatus::RejectedInvalid;
	}
	if ( text == "rejected_escalation" ) {
		return BrokerStatus::RejectedEscalation;
	}
	if ( text == "rejected_queue_full" ) {
		return BrokerStatus::RejectedQueueFull;
	}
	if ( text == "rejected_capacity_exceeded" ) {
		return BrokerStatus::RejectedCapacityExceeded;
	}
	if ( text == "rejected_external_guard" ) {
		return BrokerStatus::RejectedExternalGuard;
	}
	if ( text == "reaped" ) {
		return BrokerStatus::Reaped;
	}
	if ( text == "released" ) {
		return BrokerStatus::Released;
	}
	if ( text == "thermal_preempted" ) {
		return BrokerStatus::ThermalPreempted;
	}
	if ( text == "not_found" ) {
		return BrokerStatus::NotFound;
	}
	return std::nullopt;
}

enum class BrokerErrorCode : uint8_t {
	Ok = 0u,
	InvalidArgument,
	IoError,
	ProtocolError,
	Timeout,
	ExternalGuardBlocked,
	InsufficientMemory,
	SystemQueryFailed,
};

[[nodiscard]] constexpr std::string_view brokerErrorCodeName( BrokerErrorCode code ) noexcept {
	switch ( code ) {
		case BrokerErrorCode::Ok:
			return "Ok";
		case BrokerErrorCode::InvalidArgument:
			return "InvalidArgument";
		case BrokerErrorCode::IoError:
			return "IoError";
		case BrokerErrorCode::ProtocolError:
			return "ProtocolError";
		case BrokerErrorCode::Timeout:
			return "Timeout";
		case BrokerErrorCode::ExternalGuardBlocked:
			return "ExternalGuardBlocked";
		case BrokerErrorCode::InsufficientMemory:
			return "InsufficientMemory";
		case BrokerErrorCode::SystemQueryFailed:
			return "SystemQueryFailed";
	}
	return "Unknown";
}

struct BrokerError {
	BrokerErrorCode code = BrokerErrorCode::Ok;
	std::string detail{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << brokerErrorCodeName( code ) << ']';
		if ( !detail.empty() ) {
			oss << ' ' << detail;
		}
		return oss.str();
	}
};

template <class T> using BrokerResult = engine::fx::Result<T, BrokerError>;

template <class T> [[nodiscard]] inline BrokerResult<T> brokerOk( T value ) {
	return BrokerResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline BrokerResult<T> brokerErr( BrokerError err ) {
	return BrokerResult<T>::failure( std::move( err ) );
}

template <class T> [[nodiscard]] inline BrokerResult<T> brokerErr( BrokerErrorCode code, std::string detail ) {
	return BrokerResult<T>::failure( BrokerError{ code, std::move( detail ) } );
}

enum class BrokerEventKind : uint8_t {
	Submit = 0u,
	NestedRequest,
	Release,
	CrashReap,
	CancelWaiter,
	SetThermalState,
};

[[nodiscard]] constexpr std::string_view brokerEventKindName( BrokerEventKind kind ) noexcept {
	switch ( kind ) {
		case BrokerEventKind::Submit:
			return "Submit";
		case BrokerEventKind::NestedRequest:
			return "NestedRequest";
		case BrokerEventKind::Release:
			return "Release";
		case BrokerEventKind::CrashReap:
			return "CrashReap";
		case BrokerEventKind::CancelWaiter:
			return "CancelWaiter";
		case BrokerEventKind::SetThermalState:
			return "SetThermalState";
	}
	return "Unknown";
}

enum class BrokerInvariantKind : uint8_t {
	ResourceConservation = 0u,
	ZeroResourceLeak,
	QuietLeaseIsolation,
	QuietSigcontRecovery,
	HardStarvationBound,
	NonEscalation,
	DeadlockFreedom,
	StarvationFreedom,
	ReplayDeterminism,
};

[[nodiscard]] constexpr std::string_view brokerInvariantKindName( BrokerInvariantKind kind ) noexcept {
	switch ( kind ) {
		case BrokerInvariantKind::ResourceConservation:
			return "ResourceConservation";
		case BrokerInvariantKind::ZeroResourceLeak:
			return "ZeroResourceLeak";
		case BrokerInvariantKind::QuietLeaseIsolation:
			return "QuietLeaseIsolation";
		case BrokerInvariantKind::QuietSigcontRecovery:
			return "QuietSigcontRecovery";
		case BrokerInvariantKind::HardStarvationBound:
			return "HardStarvationBound";
		case BrokerInvariantKind::NonEscalation:
			return "NonEscalation";
		case BrokerInvariantKind::DeadlockFreedom:
			return "DeadlockFreedom";
		case BrokerInvariantKind::StarvationFreedom:
			return "StarvationFreedom";
		case BrokerInvariantKind::ReplayDeterminism:
			return "ReplayDeterminism";
	}
	return "Unknown";
}

enum class FaultInjectionMode : uint8_t {
	None = 0u,
	DisableAgingBound,
	ForgetSigcontOnQuietCrash,
	LeakOnCrash,
	AllowNestedEscalation,
};

[[nodiscard]] constexpr std::string_view faultInjectionModeName( FaultInjectionMode mode ) noexcept {
	switch ( mode ) {
		case FaultInjectionMode::None:
			return "None";
		case FaultInjectionMode::DisableAgingBound:
			return "DisableAgingBound";
		case FaultInjectionMode::ForgetSigcontOnQuietCrash:
			return "ForgetSigcontOnQuietCrash";
		case FaultInjectionMode::LeakOnCrash:
			return "LeakOnCrash";
		case FaultInjectionMode::AllowNestedEscalation:
			return "AllowNestedEscalation";
	}
	return "Unknown";
}

// ============================================================================
// Strict Mirrored Config Schema
// ============================================================================

struct DeterministicResourceBrokerConfig {
	uint32_t schemaVersion = 1u;
	std::string socketPath = "Saved/OrraMetal/ResourceBroker.sock";
	std::string legacyLockPath = "Saved/OrraMetal/MachineJob.lock";
	uint32_t maxGpuSlots = 1u;
	uint32_t maxSharedCpuSlots = 3u;
	uint64_t reservedFreeMemoryMib = 2048u;
	uint64_t maxManagedMemoryMib = 32768u;
	uint32_t maxWaitQueueDepth = 128u;
	uint32_t maxNestedDepth = 16u;
	uint32_t maxStarvationAge = 4u;
	bool enableAgingBackfill = true;
	bool enableExclusiveFifoBarrier = true;
	bool enableQuietMeasurementSuspend = true;
	bool enableThermalNominalGate = true;
	bool enableProcessGroupSignals = true;
	bool enableCrashReapOnEof = true;
	bool enableExternalEditorGuard = true;
	std::vector<std::string> externalEditorProcesses{ "UnrealEditor", "UnrealEditor-Cmd", "UnrealBuildTool" };
	size_t modelCheckMaxStates = 250000u;
	uint32_t modelCheckMaxDepth = 64u;

	[[nodiscard]] bool operator==( const DeterministicResourceBrokerConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<DeterministicResourceBrokerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		DeterministicResourceBrokerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.socketPath = r.requireString( "socket_path", false );
		cfg.legacyLockPath = r.requireString( "legacy_lock_path", true );
		cfg.maxGpuSlots = r.requireUintAtLeast( "max_gpu_slots", 1u );
		cfg.maxSharedCpuSlots = r.requireUintAtLeast( "max_shared_cpu_slots", 1u );
		cfg.reservedFreeMemoryMib =
			static_cast<uint64_t>( r.requireInt64AtLeast( "reserved_free_memory_mib", 0ll ) );
		cfg.maxManagedMemoryMib =
			static_cast<uint64_t>( r.requireInt64AtLeast( "max_managed_memory_mib", 1ll ) );
		cfg.maxWaitQueueDepth = r.requireUintAtLeast( "max_wait_queue_depth", 1u );
		cfg.maxNestedDepth = r.requireUintAtLeast( "max_nested_depth", 1u );
		cfg.maxStarvationAge = r.requireUintAtLeast( "max_starvation_age", 1u );
		cfg.enableAgingBackfill = r.requireBool( "enable_aging_backfill" );
		cfg.enableExclusiveFifoBarrier = r.requireBool( "enable_exclusive_fifo_barrier" );
		cfg.enableQuietMeasurementSuspend = r.requireBool( "enable_quiet_measurement_suspend" );
		cfg.enableThermalNominalGate = r.requireBool( "enable_thermal_nominal_gate" );
		cfg.enableProcessGroupSignals = r.requireBool( "enable_process_group_signals" );
		cfg.enableCrashReapOnEof = r.requireBool( "enable_crash_reap_on_eof" );
		cfg.enableExternalEditorGuard = r.requireBool( "enable_external_editor_guard" );
		cfg.externalEditorProcesses =
			r.requireStringVector( "external_editor_processes", 0u, 256u, false );
		cfg.modelCheckMaxStates = r.requireSizeAtLeast( "model_check_max_states", 1u );
		cfg.modelCheckMaxDepth = r.requireUintAtLeast( "model_check_max_depth", 1u );

		auto validateSafePath = [&]( std::string_view key, const std::string& p, bool allowEmpty,
									 size_t maxBytes ) {
			if ( !r.ok() ) {
				return;
			}
			if ( p.empty() ) {
				if ( !allowEmpty ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
							"path must not be empty" );
				}
				return;
			}
			if ( p.find( '\0' ) != std::string::npos ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
						"path must not contain embedded NUL byte" );
				return;
			}
			if ( maxBytes > 0u && p.size() > maxBytes ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
						"path length " + std::to_string( p.size() ) + " exceeds OS limit " +
							std::to_string( maxBytes ) );
				return;
			}
			size_t pos = 0u;
			while ( pos <= p.size() ) {
				const size_t sep = p.find_first_of( "/\\", pos );
				const std::string_view comp = ( sep == std::string_view::npos )
												  ? std::string_view( p ).substr( pos )
												  : std::string_view( p ).substr( pos, sep - pos );
				if ( comp == ".." ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
							"path must not contain '..' traversal" );
					return;
				}
				if ( sep == std::string_view::npos ) {
					break;
				}
				pos = sep + 1u;
			}
		};

		validateSafePath( "socket_path", cfg.socketPath, false, kMaxUnixSocketPathChars );
		validateSafePath( "legacy_lock_path", cfg.legacyLockPath, true, 0u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<DeterministicResourceBrokerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<DeterministicResourceBrokerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DeterministicResourceBrokerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DeterministicResourceBrokerConfig>( "Build/DeterministicResourceBroker" );
	}
};

// ============================================================================
// Exact Deterministic State-Machine Value Contracts
// ============================================================================

struct ResourceRequest {
	JobClass jobClass = JobClass::Shared;
	uint32_t gpuSlots = 0u;
	uint32_t cpuSlots = 1u;
	uint64_t memoryMib = 0u;
	uint64_t parentLeaseId = 0u;
	uint32_t clientId = 0u;
	int32_t pgid = 0;
	std::string label{};

	[[nodiscard]] bool operator==( const ResourceRequest& ) const = default;
};

struct LeaseRecord {
	uint64_t leaseId = 0u;
	uint64_t rootLeaseId = 0u;
	uint64_t parentLeaseId = 0u;
	uint64_t ticketSeq = 0u;
	uint32_t clientId = 0u;
	uint32_t nestedDepth = 0u;
	JobClass jobClass = JobClass::Shared;
	LeaseState leaseState = LeaseState::Running;
	uint32_t chargedGpuSlots = 0u;
	uint32_t chargedCpuSlots = 0u;
	uint64_t chargedMemoryMib = 0u;
	uint32_t budgetGpuSlots = 0u;
	uint32_t budgetCpuSlots = 0u;
	uint64_t budgetMemoryMib = 0u;
	int32_t pgid = 0;
	std::string label{};

	[[nodiscard]] constexpr bool isNested() const noexcept { return parentLeaseId != 0u; }
	[[nodiscard]] constexpr bool isRunning() const noexcept { return leaseState == LeaseState::Running; }
	[[nodiscard]] constexpr bool isSuspended() const noexcept { return leaseState == LeaseState::Suspended; }
	[[nodiscard]] bool operator==( const LeaseRecord& ) const = default;
};

struct WaitTicket {
	uint64_t ticketId = 0u;
	uint32_t clientId = 0u;
	JobClass jobClass = JobClass::Shared;
	uint32_t gpuSlots = 0u;
	uint32_t cpuSlots = 1u;
	uint64_t memoryMib = 0u;
	uint32_t age = 0u;
	int32_t pgid = 0;
	std::string label{};

	[[nodiscard]] bool operator==( const WaitTicket& ) const = default;
};

struct BrokerEvent {
	BrokerEventKind kind = BrokerEventKind::Submit;
	uint32_t clientId = 0u;
	JobClass jobClass = JobClass::Shared;
	uint32_t gpuSlots = 0u;
	uint32_t cpuSlots = 1u;
	uint64_t memoryMib = 0u;
	uint64_t targetId = 0u;
	ThermalState thermalState = ThermalState::Nominal;
	std::string label{};

	[[nodiscard]] bool operator==( const BrokerEvent& ) const = default;

	[[nodiscard]] std::string describe() const {
		std::ostringstream oss;
		oss << brokerEventKindName( kind ) << '(';
		switch ( kind ) {
			case BrokerEventKind::Submit:
				oss << "client=" << clientId << ", class=" << jobClassName( jobClass )
					<< ", cores=" << cpuSlots << ", mem=" << memoryMib << "MiB, gpu=" << gpuSlots;
				break;
			case BrokerEventKind::NestedRequest:
				oss << "client=" << clientId << ", parent=" << targetId
					<< ", class=" << jobClassName( jobClass ) << ", cores=" << cpuSlots
					<< ", mem=" << memoryMib << "MiB, gpu=" << gpuSlots;
				break;
			case BrokerEventKind::Release:
			case BrokerEventKind::CrashReap:
				oss << "client=" << clientId << ", lease=" << targetId;
				break;
			case BrokerEventKind::CancelWaiter:
				oss << "client=" << clientId << ", ticket=" << targetId;
				break;
			case BrokerEventKind::SetThermalState:
				oss << "thermal=" << thermalStateName( thermalState );
				break;
		}
		if ( !label.empty() ) {
			oss << ", label=\"" << label << '"';
		}
		oss << ')';
		return oss.str();
	}
};

struct BrokerTransitionResult {
	BrokerStatus status = BrokerStatus::RejectedInvalid;
	uint64_t leaseId = 0u;
	uint64_t ticketId = 0u;
	std::vector<uint64_t> admittedLeaseIds{};
	std::vector<uint64_t> reapedLeaseIds{};
	std::vector<uint64_t> suspendedLeaseIds{};
	std::vector<uint64_t> resumedLeaseIds{};
	uint32_t backfillBypassCount = 0u;
	std::string detail{};

	[[nodiscard]] bool operator==( const BrokerTransitionResult& ) const = default;
};

struct BrokerStateSnapshot {
	uint64_t nextTicketSeq = 1u;
	uint64_t nextLeaseId = 1u;
	uint32_t usedGpuSlots = 0u;
	uint32_t usedCpuSlots = 0u;
	uint64_t usedMemoryMib = 0u;
	uint32_t maxGpuSlots = 1u;
	uint32_t maxSharedCpuSlots = 3u;
	uint64_t maxManagedMemoryMib = 32768u;
	uint32_t maxStarvationAge = 4u;
	ThermalState thermalState = ThermalState::Nominal;
	std::vector<LeaseRecord> activeLeases{};
	std::vector<WaitTicket> waitQueue{};
	uint64_t canonicalHash = 0u;

	[[nodiscard]] bool operator==( const BrokerStateSnapshot& ) const = default;
};

struct BrokerInvariantViolation {
	BrokerInvariantKind kind = BrokerInvariantKind::ResourceConservation;
	uint64_t stateHash = 0u;
	uint32_t depth = 0u;
	std::string message{};
	std::vector<BrokerEvent> counterexampleTrace{};

	[[nodiscard]] bool operator==( const BrokerInvariantViolation& ) const = default;
};

// ============================================================================
// Explicit-State Model Checker Configuration & Report Contracts
// ============================================================================

struct ModelCheckJobProfile {
	JobClass jobClass = JobClass::Shared;
	uint32_t gpuSlots = 0u;
	uint32_t cpuSlots = 1u;
	uint64_t memoryMib = 1024u;

	[[nodiscard]] bool operator==( const ModelCheckJobProfile& ) const = default;
};

struct ModelCheckConfig {
	uint32_t numClients = 3u;
	uint32_t maxGpuSlots = 1u;
	uint32_t maxSharedCpuSlots = 3u;
	uint64_t maxManagedMemoryMib = 4096u;
	uint32_t maxWaitQueueDepth = 8u;
	uint32_t maxNestedDepth = 2u;
	uint32_t maxStarvationAge = 2u;
	bool enableAgingBackfill = true;
	bool enableExclusiveFifoBarrier = true;
	bool enableQuietMeasurementSuspend = true;
	bool enableThermalNominalGate = true;
	std::vector<ModelCheckJobProfile> jobProfiles{};
	bool enableNestedRequests = true;
	bool enableNestedEscalationProbes = true;
	bool enableCrashKill = true;
	bool enableCancelWaiter = true;
	bool enableThermalTransitions = true;
	bool enableSymmetryReduction = true;
	bool stopOnFirstViolation = false;
	size_t maxStates = 250000u;
	uint32_t maxDepth = 64u;
	FaultInjectionMode faultInjection = FaultInjectionMode::None;

	[[nodiscard]] DeterministicResourceBrokerConfig toBrokerConfig() const {
		DeterministicResourceBrokerConfig cfg{};
		cfg.maxGpuSlots = maxGpuSlots;
		cfg.maxSharedCpuSlots = maxSharedCpuSlots;
		cfg.maxManagedMemoryMib = maxManagedMemoryMib;
		cfg.maxWaitQueueDepth = maxWaitQueueDepth;
		cfg.maxNestedDepth = maxNestedDepth;
		cfg.maxStarvationAge = maxStarvationAge;
		cfg.enableAgingBackfill = enableAgingBackfill;
		cfg.enableExclusiveFifoBarrier = enableExclusiveFifoBarrier;
		cfg.enableQuietMeasurementSuspend = enableQuietMeasurementSuspend;
		cfg.enableThermalNominalGate = enableThermalNominalGate;
		cfg.modelCheckMaxStates = maxStates;
		cfg.modelCheckMaxDepth = maxDepth;
		return cfg;
	}
};

struct ModelCheckReport {
	bool passed = false;
	bool stateSpaceExhausted = false;
	size_t statesExplored = 0u;
	size_t transitionsExplored = 0u;
	uint32_t maxDepthReached = 0u;
	uint32_t maxQueueDepthObserved = 0u;
	uint32_t maxConcurrentSharedObserved = 0u;
	uint32_t maxNestedDepthObserved = 0u;
	uint32_t maxAgeObserved = 0u;
	uint32_t maxSuspendedDuringQuietObserved = 0u;
	size_t backfillEventsObserved = 0u;
	bool zeroHolWitnessFound = false;
	bool quietSuspensionWitnessFound = false;
	size_t sccCount = 0u;
	size_t nonTrivialSccCount = 0u;
	size_t fairnessCyclesChecked = 0u;
	size_t quiescentReachableStates = 0u;
	size_t replayChecksVerified = 0u;
	std::vector<BrokerInvariantViolation> invariantViolations{};
	std::vector<BrokerEvent> shortestCounterexampleTrace{};
	std::vector<BrokerEvent> zeroHolWitnessTrace{};
	std::vector<BrokerEvent> quietSuspensionWitnessTrace{};
	double elapsedMs = 0.0;

	[[nodiscard]] bool hasViolation( BrokerInvariantKind kind ) const noexcept {
		for ( const auto& v : invariantViolations ) {
			if ( v.kind == kind ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] static std::string formatTrace( const std::vector<BrokerEvent>& trace ) {
		std::ostringstream oss;
		for ( size_t i = 0u; i < trace.size(); ++i ) {
			oss << "  [" << i << "] " << trace[i].describe() << '\n';
		}
		return oss.str();
	}

	[[nodiscard]] std::string formatCounterexample() const {
		if ( invariantViolations.empty() ) {
			return "No invariant violations.\n";
		}
		std::ostringstream oss;
		oss << "Violations (" << invariantViolations.size() << "):\n";
		for ( const auto& v : invariantViolations ) {
			oss << " - [" << brokerInvariantKindName( v.kind ) << "] depth=" << v.depth << " hash=0x"
				<< std::hex << std::setw( 16 ) << std::setfill( '0' ) << v.stateHash << std::dec << ": "
				<< v.message << '\n';
		}
		if ( !shortestCounterexampleTrace.empty() ) {
			oss << "Shortest counterexample (" << shortestCounterexampleTrace.size() << " steps):\n";
			oss << formatTrace( shortestCounterexampleTrace );
		}
		return oss.str();
	}

	[[nodiscard]] std::string summary() const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 2 );
		oss << "ModelCheck[" << ( passed ? "PASS" : "FAIL" )
			<< ", exhausted=" << ( stateSpaceExhausted ? "true" : "false" )
			<< "] states=" << statesExplored << " transitions=" << transitionsExplored
			<< " maxDepth=" << maxDepthReached << " maxQueue=" << maxQueueDepthObserved
			<< " maxShared=" << maxConcurrentSharedObserved << " maxNested=" << maxNestedDepthObserved
			<< " maxAge=" << maxAgeObserved << " backfills=" << backfillEventsObserved
			<< " maxSuspended=" << maxSuspendedDuringQuietObserved << " sccs=" << sccCount
			<< " fairnessCycles=" << fairnessCyclesChecked
			<< " quiescentReachable=" << quiescentReachableStates << "/" << statesExplored
			<< " replays=" << replayChecksVerified << " violations=" << invariantViolations.size()
			<< " elapsedMs=" << elapsedMs;
		return oss.str();
	}
};

// ============================================================================
// Daemon / Client Wire Reply & Status Contracts
// ============================================================================

struct BrokerClientReply {
	bool ok = false;
	BrokerStatus status = BrokerStatus::RejectedInvalid;
	uint64_t leaseId = 0u;
	uint64_t ticketId = 0u;
	uint64_t reapedCount = 0u;
	uint64_t admittedCount = 0u;
	uint64_t suspendedCount = 0u;
	uint64_t resumedCount = 0u;
	std::string detail{};
};

struct BrokerDaemonStatus {
	uint32_t usedGpuSlots = 0u;
	uint32_t usedCpuSlots = 0u;
	uint64_t usedMemoryMib = 0u;
	uint32_t maxGpuSlots = 1u;
	uint32_t maxSharedCpuSlots = 3u;
	uint64_t maxManagedMemoryMib = 32768u;
	uint32_t maxStarvationAge = 4u;
	ThermalState thermalState = ThermalState::Nominal;
	uint64_t activeCount = 0u;
	uint64_t suspendedCount = 0u;
	uint64_t waitCount = 0u;
	uint64_t crashReaps = 0u;
	uint64_t sigstopSignalsSent = 0u;
	uint64_t sigcontSignalsSent = 0u;
	std::string canonicalHashHex{};
	std::vector<LeaseRecord> activeLeases{};
	std::vector<WaitTicket> waitQueue{};
};

struct HostThermalInfo {
	ThermalState state = ThermalState::Nominal;
	uint64_t rawPressureLevel = 0u;
};

struct HostMemoryInfo {
	uint64_t freeMemoryMib = 0u;
	uint64_t pageSizeBytes = 0u;
	uint64_t freePageCount = 0u;
};

} // namespace engine::build::broker
