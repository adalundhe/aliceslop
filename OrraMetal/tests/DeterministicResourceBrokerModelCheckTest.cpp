// Pure C++20 Exhaustive Model-Checking & Live macOS kqueue IPC Verification Suite
// for the Deterministic Multi-Resource Broker:
//   - OrraMetal/Engine/Config/Build/deterministic_resource_broker_config.json
//   - OrraMetal/Engine/Build/DeterministicResourceBroker.h
//   - OrraMetal/Engine/Build/DeterministicResourceBroker.hpp
//
// Suites:
//   Suite 0: Strict mirrored Engine JSON config load, upward overrides, & negative controls.
//   Suite 1: Exhaustive Unreduced Model Check (3 clients, 3 cores, 1 GPU, 4 GiB RAM,
//            Small/Large compiles + QuietMeasurement + Nested + Crash + Cancel + Thermal)
//            — verifies 100% of reachable states across all 9 safety & liveness invariants
//            including Tarjan SCC starvation-freedom, zero-HOL backfill witness, SIGCONT
//            recovery, backward quiescent reachability, and bit-exact double replay.
//   Suite 2: Exhaustive Multi-Resource Multi-Tier Space (4 clients, 3 cores, 1 GPU, 4 GiB,
//            Small/Medium compiles + concurrent GPU workload + QuietMeasurement + Crash +
//            Cancel + Thermal with symmetry reduction) — 0 violations across all invariants.
//   Suite 3: 4 Adversarial Fault-Injection Self-Tests proving the model checker catches:
//            (3a) DisableAgingBound         -> HardStarvationBound + Tarjan SCC StarvationFreedom
//            (3b) ForgetSigcontOnQuietCrash -> QuietSigcontRecovery + DeadlockFreedom
//            (3c) LeakOnCrash               -> ResourceConservation + ZeroResourceLeak + DeadlockFreedom
//            (3d) AllowNestedEscalation     -> NonEscalation (and QuietLeaseIsolation)
//   Suite 4: Live macOS kqueue AF_UNIX BrokerDaemonServer + BrokerClient verification:
//            - Native Mach free RAM, Darwin thermal pressure, & sysctl editor guard probes
//            - Zero global lock concurrent compiles + GPU workload + zero-HOL backfill + aging
//            - Real forked child process group SIGSTOP/SIGCONT + thermal gate + <50ms EV_EOF
//              crash recovery when QuietMeasurement measurer hard-closes mid-lease
//            - Read-only status RPC, nested escalation denial, legacy flock bridge, & MT stress

#include "Engine/Build/DeterministicResourceBroker.hpp"
#include "Engine/Build/MachineLock.hpp"
#include "Engine/Core/Config.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <signal.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::build::broker;
using engine::build::MachineLock;
using engine::build::MachineLockBackend;
using engine::build::MachineLockState;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::ReloadStatus;

void require( bool cond, const std::string& msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] DeterministicResourceBrokerModelCheckTest: %s\n", msg.c_str() );
		throw std::runtime_error( "DeterministicResourceBrokerModelCheckTest FAILED: " + msg );
	}
}

std::filesystem::path findRepoRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) &&
			 cur.filename() == "OrraMetal" ) {
			return cur.parent_path();
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate repository root containing OrraMetal/Engine/Config" );
}

// RAII guard for a real forked child process placed in its own process group
// so Suite 4 can verify genuine kernel SIGSTOP / SIGCONT delivery.
struct ForkedGroupChildGuard {
	pid_t pid = -1;
	int exitWriteFd = -1;

	ForkedGroupChildGuard() = default;
	ForkedGroupChildGuard( const ForkedGroupChildGuard& ) = delete;
	ForkedGroupChildGuard& operator=( const ForkedGroupChildGuard& ) = delete;

	void spawn() {
		int readyPipe[2] = { -1, -1 };
		int exitPipe[2] = { -1, -1 };
		require( ::pipe( readyPipe ) == 0 && ::pipe( exitPipe ) == 0, "pipe() failed for child guard" );

		const pid_t child = ::fork();
		require( child >= 0, "fork() failed for SIGSTOP/SIGCONT test child" );
		if ( child == 0 ) {
			// Child process: async-signal-safe syscalls only.
			(void)::setpgid( 0, 0 );
			::close( readyPipe[0] );
			::close( exitPipe[1] );
			const char readyByte = 'R';
			(void)::write( readyPipe[1], &readyByte, 1u );
			::close( readyPipe[1] );

			char ch = 0;
			for ( ;; ) {
				const ssize_t n = ::read( exitPipe[0], &ch, 1u );
				if ( n > 0 || ( n == 0 ) ) {
					break;
				}
				if ( errno == EINTR ) {
					continue;
				}
				break;
			}
			::close( exitPipe[0] );
			::_exit( 0 );
		}

		// Parent process.
		::close( readyPipe[1] );
		::close( exitPipe[0] );
		char readyByte = 0;
		ssize_t n = 0;
		do {
			n = ::read( readyPipe[0], &readyByte, 1u );
		} while ( n < 0 && errno == EINTR );
		::close( readyPipe[0] );
		require( n == 1 && readyByte == 'R', "forked child failed to signal setpgid readiness" );
		// Ensure child pgid is visible in parent immediately.
		(void)::setpgid( child, child );

		pid = child;
		exitWriteFd = exitPipe[1];
	}

	bool waitForStopped( uint32_t timeoutMs ) const {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		while ( std::chrono::steady_clock::now() < deadline ) {
			int st = 0;
			const pid_t rc = ::waitpid( pid, &st, WNOHANG | WUNTRACED );
			if ( rc == pid && WIFSTOPPED( st ) ) {
				return true;
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
		}
		return false;
	}

	bool waitForContinued( uint32_t timeoutMs ) const {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		while ( std::chrono::steady_clock::now() < deadline ) {
			int st = 0;
			const pid_t rc = ::waitpid( pid, &st, WNOHANG | WCONTINUED );
			if ( rc == pid && WIFCONTINUED( st ) ) {
				return true;
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
		}
		return false;
	}

	void cleanup() noexcept {
		if ( pid > 0 ) {
			// Ensure child is resumed if still stopped before signaling exit.
			(void)::kill( -pid, SIGCONT );
		}
		if ( exitWriteFd >= 0 ) {
			const char done = 'Q';
			(void)::write( exitWriteFd, &done, 1u );
			::close( exitWriteFd );
			exitWriteFd = -1;
		}
		if ( pid > 0 ) {
			int st = 0;
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 1000 );
			bool reaped = false;
			while ( std::chrono::steady_clock::now() < deadline ) {
				const pid_t rc = ::waitpid( pid, &st, WNOHANG );
				if ( rc == pid ) {
					reaped = true;
					break;
				}
				std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
			}
			if ( !reaped ) {
				(void)::kill( -pid, SIGKILL );
				(void)::waitpid( pid, &st, 0 );
			}
			pid = -1;
		}
	}

	~ForkedGroupChildGuard() noexcept { cleanup(); }
};

// ============================================================================
// Suite 0: Mirrored Strict Engine Config Load, Upward Override & Negative Controls
// ============================================================================

DeterministicResourceBrokerConfig runSuite0Config( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 0] Mirrored Engine JSON config, upward overrides & strict negative controls...\n";

	ConfigRegistry reg( repoRoot / "OrraMetal" );
	auto cfgRes = DeterministicResourceBrokerConfig::loadDefaultConfig( reg );
	require( bool( cfgRes ),
			 "Failed loading Build/DeterministicResourceBroker config: " +
				 ( cfgRes ? "" : cfgRes.error().format() ) );
	const DeterministicResourceBrokerConfig defaults = *cfgRes.value();

	require( defaults.schemaVersion == 1u, "schema_version must be 1" );
	require( defaults.socketPath == "Saved/OrraMetal/ResourceBroker.sock", "default socket_path mismatch" );
	require( defaults.legacyLockPath == "Saved/OrraMetal/MachineJob.lock",
			 "default legacy_lock_path mismatch" );
	require( defaults.maxGpuSlots == 1u, "default max_gpu_slots must be 1" );
	require( defaults.maxSharedCpuSlots == 3u, "default max_shared_cpu_slots must be 3" );
	require( defaults.reservedFreeMemoryMib == 2048u, "default reserved_free_memory_mib must be 2048" );
	require( defaults.maxManagedMemoryMib == 32768u, "default max_managed_memory_mib must be 32768" );
	require( defaults.maxWaitQueueDepth == 128u, "default max_wait_queue_depth must be 128" );
	require( defaults.maxNestedDepth == 16u, "default max_nested_depth must be 16" );
	require( defaults.maxStarvationAge == 4u, "default max_starvation_age must be 4" );
	require( defaults.enableAgingBackfill && defaults.enableExclusiveFifoBarrier &&
				 defaults.enableQuietMeasurementSuspend && defaults.enableThermalNominalGate &&
				 defaults.enableProcessGroupSignals && defaults.enableCrashReapOnEof &&
				 defaults.enableExternalEditorGuard,
			 "default boolean flags must all be true" );
	require( defaults.externalEditorProcesses.size() == 3u &&
				 defaults.externalEditorProcesses[0] == "UnrealEditor" &&
				 defaults.externalEditorProcesses[1] == "UnrealEditor-Cmd" &&
				 defaults.externalEditorProcesses[2] == "UnrealBuildTool",
			 "default external_editor_processes mismatch" );
	require( defaults.modelCheckMaxStates == 250000u && defaults.modelCheckMaxDepth == 64u,
			 "default model_check caps mismatch" );

	// Upward overrides: no artificial ceilings should block valid larger machine capacities.
	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker", R"({
		"max_gpu_slots": 2,
		"max_shared_cpu_slots": 16,
		"max_managed_memory_mib": 131072,
		"max_wait_queue_depth": 512,
		"max_nested_depth": 32,
		"max_starvation_age": 8,
		"model_check_max_states": 500000,
		"model_check_max_depth": 128
	})" );
	auto upReload = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( bool( upReload ) && upReload.value() == ReloadStatus::Reloaded,
			 "Upward config override reload failed: " + ( upReload ? "" : upReload.error().format() ) );
	const auto& upCfg =
		reg.get<DeterministicResourceBrokerConfig>( "Engine/Build/DeterministicResourceBroker" );
	require( upCfg.maxGpuSlots == 2u && upCfg.maxSharedCpuSlots == 16u &&
				 upCfg.maxManagedMemoryMib == 131072u && upCfg.maxWaitQueueDepth == 512u &&
				 upCfg.maxNestedDepth == 32u && upCfg.maxStarvationAge == 8u &&
				 upCfg.modelCheckMaxStates == 500000u && upCfg.modelCheckMaxDepth == 128u,
			 "Upward override values did not propagate to parsed config" );

	// Negative controls: unknown key, range violations, path traversal, overlong sun_path, schema mismatch.
	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker", R"({"unknown_broker_knob": true})" );
	auto neg1 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg1 && neg1.error().code == ConfigErrorCode::UnknownKey,
			 "Unknown key must fail with UnknownKey" );

	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker", R"({"max_gpu_slots": 0})" );
	auto neg2 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg2 && neg2.error().code == ConfigErrorCode::RangeViolation,
			 "max_gpu_slots=0 must fail with RangeViolation" );

	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker", R"({"max_starvation_age": 0})" );
	auto neg3 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg3 && neg3.error().code == ConfigErrorCode::RangeViolation,
			 "max_starvation_age=0 must fail with RangeViolation" );

	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker",
							   R"({"socket_path": "../escape/broker.sock"})" );
	auto neg4 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg4 && neg4.error().code == ConfigErrorCode::RangeViolation,
			 "socket_path with '..' traversal must fail with RangeViolation" );

	const std::string overlongSocket = "/tmp/" + std::string( 110u, 'x' ) + ".sock";
	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker",
							   "{\"socket_path\": \"" + overlongSocket + "\"}" );
	auto neg5 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg5 && neg5.error().code == ConfigErrorCode::RangeViolation,
			 "socket_path exceeding AF_UNIX sun_path bound must fail with RangeViolation" );

	reg.setEngineOverrideJson( "Build/DeterministicResourceBroker", R"({"schema_version": 2})" );
	auto neg6 = reg.reloadIfModified( "Engine/Build/DeterministicResourceBroker" );
	require( !neg6 && neg6.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "schema_version=2 must fail with SchemaVersionMismatch" );

	// Prior valid overridden generation must remain completely intact after rejected reloads.
	const auto& intact =
		reg.get<DeterministicResourceBrokerConfig>( "Engine/Build/DeterministicResourceBroker" );
	require( intact.maxSharedCpuSlots == 16u && intact.maxStarvationAge == 8u,
			 "Rejected overrides must never corrupt prior valid config generation" );

	std::cout << "  [OK] Suite 0 passed (all 20 mirrored keys + upward overrides + 6 negative controls).\n";
	return defaults;
}

// ============================================================================
// Suite 1: Exhaustive Unreduced Model Check (Full Multi-Resource + Quiet + Nested)
// ============================================================================

void runSuite1ExhaustiveUnreduced() {
	std::cout << "[Suite 1] Exhaustive UNREDUCED Model Check (3 clients, 3 cores, 1 GPU, 4 GiB, "
				 "Small/Large+Quiet+Nested+Crash+Cancel+Thermal)...\n";

	ModelCheckConfig cfg{};
	cfg.numClients = 3u;
	cfg.maxGpuSlots = 1u;
	cfg.maxSharedCpuSlots = 3u;
	cfg.maxManagedMemoryMib = 4096u;
	cfg.maxWaitQueueDepth = 6u;
	cfg.maxNestedDepth = 1u;
	cfg.maxStarvationAge = 2u;
	cfg.enableAgingBackfill = true;
	cfg.enableExclusiveFifoBarrier = true;
	cfg.enableQuietMeasurementSuspend = true;
	cfg.enableThermalNominalGate = true;
	cfg.jobProfiles = {
		ModelCheckJobProfile{ JobClass::Shared, 0u, 1u, 1024u },           // Small compile
		ModelCheckJobProfile{ JobClass::Shared, 0u, 3u, 4096u },           // Full-machine compile
		ModelCheckJobProfile{ JobClass::QuietMeasurement, 1u, 1u, 1024u }, // Scoped QuietMeasurement
	};
	cfg.enableNestedRequests = true;
	cfg.enableNestedEscalationProbes = true;
	cfg.enableCrashKill = true;
	cfg.enableCancelWaiter = true;
	cfg.enableThermalTransitions = true;
	cfg.enableSymmetryReduction = false; // Full unreduced explicit state space!
	cfg.maxStates = 250000u;
	cfg.maxDepth = 64u;
	cfg.faultInjection = FaultInjectionMode::None;

	const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
	std::cout << "  " << rep.summary() << "\n";
	if ( !rep.passed ) {
		std::cerr << rep.formatCounterexample();
	}

	require( rep.passed, "Suite 1 exhaustive unreduced model check reported invariant violations" );
	require( rep.stateSpaceExhausted, "Suite 1 must exhaust 100% of reachable state space without truncation" );
	require( rep.invariantViolations.empty(), "Suite 1 must have 0 invariant violations" );
	require( rep.statesExplored >= 200u, "Suite 1 state space unexpectedly small" );
	require( rep.transitionsExplored > rep.statesExplored, "Suite 1 transition count unexpectedly low" );
	require( rep.maxQueueDepthObserved >= 2u, "Suite 1 must explore wait queue depth >= 2" );
	require( rep.maxConcurrentSharedObserved == 3u,
			 "Suite 1 must prove 3 concurrent compiles without global lock" );
	require( rep.maxNestedDepthObserved == 1u, "Suite 1 must explore nested leases" );
	require( rep.maxAgeObserved == cfg.maxStarvationAge,
			 "Suite 1 must exercise aging up to exact maxStarvationAge bound" );
	require( rep.zeroHolWitnessFound && rep.backfillEventsObserved > 0u,
			 "Suite 1 must prove Zero-HOL-Blocking backfill witness" );
	require( rep.quietSuspensionWitnessFound && rep.maxSuspendedDuringQuietObserved >= 2u,
			 "Suite 1 must prove QuietMeasurement suspending >= 2 active leases and recovering via SIGCONT" );
	require( rep.sccCount > 0u, "Suite 1 must compute Tarjan SCC decomposition" );
	require( rep.quiescentReachableStates == rep.statesExplored,
			 "Suite 1 must prove 100% of reachable states drain to quiescent idle" );
	require( rep.replayChecksVerified > 0u, "Suite 1 must verify bit-exact trace replays" );

	std::cout << "  Zero-HOL backfill witness (" << rep.zeroHolWitnessTrace.size() << " steps):\n"
			  << ModelCheckReport::formatTrace( rep.zeroHolWitnessTrace );
	std::cout << "  Quiet SIGSTOP suspension witness (" << rep.quietSuspensionWitnessTrace.size() << " steps):\n"
			  << ModelCheckReport::formatTrace( rep.quietSuspensionWitnessTrace );
	std::cout << "  [OK] Suite 1 passed.\n";
}

// ============================================================================
// Suite 2: Exhaustive Multi-Resource Multi-Tier Space (4 Clients, 4 Profiles)
// ============================================================================

void runSuite2ExhaustiveMultiTier() {
	std::cout << "[Suite 2] Exhaustive Multi-Tier Model Check (4 clients, 3 cores, 1 GPU, 4 GiB, "
				 "Small+Medium+ConcurrentGPU+QuietMeasurement, symmetry reduced)...\n";

	ModelCheckConfig cfg{};
	cfg.numClients = 4u;
	cfg.maxGpuSlots = 1u;
	cfg.maxSharedCpuSlots = 3u;
	cfg.maxManagedMemoryMib = 4096u;
	cfg.maxWaitQueueDepth = 8u;
	cfg.maxNestedDepth = 1u;
	cfg.maxStarvationAge = 2u;
	cfg.enableAgingBackfill = true;
	cfg.enableExclusiveFifoBarrier = true;
	cfg.enableQuietMeasurementSuspend = true;
	cfg.enableThermalNominalGate = true;
	cfg.jobProfiles = {
		ModelCheckJobProfile{ JobClass::Shared, 0u, 1u, 1024u },           // Small CPU compile
		ModelCheckJobProfile{ JobClass::Shared, 0u, 2u, 2048u },           // Medium CPU compile
		ModelCheckJobProfile{ JobClass::Shared, 1u, 1u, 2048u },           // Concurrent GPU workload
		ModelCheckJobProfile{ JobClass::QuietMeasurement, 1u, 1u, 1024u }, // Scoped QuietMeasurement
	};
	cfg.enableNestedRequests = false;
	cfg.enableNestedEscalationProbes = false;
	cfg.enableCrashKill = true;
	cfg.enableCancelWaiter = true;
	cfg.enableThermalTransitions = true;
	cfg.enableSymmetryReduction = true;
	cfg.maxStates = 250000u;
	cfg.maxDepth = 64u;
	cfg.faultInjection = FaultInjectionMode::None;

	const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
	std::cout << "  " << rep.summary() << "\n";
	if ( !rep.passed ) {
		std::cerr << rep.formatCounterexample();
	}

	require( rep.passed, "Suite 2 multi-tier model check reported invariant violations" );
	require( rep.stateSpaceExhausted, "Suite 2 must exhaust 100% of canonical reachable states" );
	require( rep.invariantViolations.empty(), "Suite 2 must have 0 invariant violations" );
	require( rep.statesExplored >= 500u, "Suite 2 canonical state space unexpectedly small" );
	require( rep.maxQueueDepthObserved >= 3u, "Suite 2 must reach queue depth >= 3" );
	require( rep.maxConcurrentSharedObserved == 3u,
			 "Suite 2 must prove 3 concurrent multi-resource jobs" );
	require( rep.maxAgeObserved == cfg.maxStarvationAge,
			 "Suite 2 must exercise hard aging bound up to maxStarvationAge" );
	require( rep.zeroHolWitnessFound && rep.backfillEventsObserved > 0u,
			 "Suite 2 must prove zero-HOL backfill in multi-tier resource space" );
	require( rep.quietSuspensionWitnessFound && rep.maxSuspendedDuringQuietObserved >= 2u,
			 "Suite 2 must prove QuietMeasurement suspending multiple active compiles" );
	require( rep.quiescentReachableStates == rep.statesExplored,
			 "Suite 2 must prove 100% backward reachability to quiescent idle" );
	require( rep.replayChecksVerified > 0u, "Suite 2 must verify deterministic trace replay" );

	std::cout << "  [OK] Suite 2 passed.\n";
}

// ============================================================================
// Suite 3: 4 Adversarial Fault-Injection Self-Tests (Proving Bug Detection!)
// ============================================================================

void runSuite3FaultInjectionSelfTests() {
	std::cout << "[Suite 3] 4 Adversarial Fault-Injection Self-Tests (proving model checker catches bugs)...\n";

	auto makeBaseCfg = []( FaultInjectionMode fault ) {
		ModelCheckConfig cfg{};
		cfg.numClients = 3u;
		cfg.maxGpuSlots = 1u;
		cfg.maxSharedCpuSlots = 3u;
		cfg.maxManagedMemoryMib = 4096u;
		cfg.maxWaitQueueDepth = 6u;
		cfg.maxNestedDepth = 1u;
		cfg.maxStarvationAge = 2u;
		cfg.enableAgingBackfill = true;
		cfg.enableExclusiveFifoBarrier = true;
		cfg.enableQuietMeasurementSuspend = true;
		cfg.enableThermalNominalGate = true;
		cfg.jobProfiles = {
			ModelCheckJobProfile{ JobClass::Shared, 0u, 1u, 1024u },
			ModelCheckJobProfile{ JobClass::Shared, 0u, 3u, 4096u },
			ModelCheckJobProfile{ JobClass::QuietMeasurement, 1u, 1u, 1024u },
		};
		cfg.enableNestedRequests = ( fault == FaultInjectionMode::AllowNestedEscalation );
		cfg.enableNestedEscalationProbes = ( fault == FaultInjectionMode::AllowNestedEscalation );
		cfg.enableCrashKill = true;
		cfg.enableCancelWaiter = true;
		cfg.enableThermalTransitions = false;
		cfg.enableSymmetryReduction = true;
		cfg.stopOnFirstViolation = false;
		cfg.maxStates = 100000u;
		cfg.maxDepth = 32u;
		cfg.faultInjection = fault;
		return cfg;
	};

	// 3a: DisableAgingBound -> must catch HardStarvationBound AND Tarjan SCC StarvationFreedom!
	{
		const auto cfg = makeBaseCfg( FaultInjectionMode::DisableAgingBound );
		const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
		std::cout << "  [3a DisableAgingBound] " << rep.summary() << "\n";
		require( !rep.passed, "DisableAgingBound MUST fail model check" );
		require( rep.hasViolation( BrokerInvariantKind::HardStarvationBound ),
				 "DisableAgingBound MUST trigger HardStarvationBound violation" );
		require( rep.hasViolation( BrokerInvariantKind::StarvationFreedom ),
				 "DisableAgingBound MUST trigger Tarjan SCC StarvationFreedom violation" );
		require( !rep.shortestCounterexampleTrace.empty(),
				 "DisableAgingBound must produce non-empty shortest counterexample" );

		// Replay shortest counterexample on faulty vs clean state machine!
		ResourceBrokerStateMachine faulty( cfg.toBrokerConfig(), FaultInjectionMode::DisableAgingBound );
		ResourceBrokerStateMachine clean( cfg.toBrokerConfig(), FaultInjectionMode::None );
		uint32_t faultyMaxAge = 0u;
		uint32_t cleanMaxAge = 0u;
		for ( const auto& ev : rep.shortestCounterexampleTrace ) {
			(void)faulty.applyEvent( ev );
			(void)clean.applyEvent( ev );
			for ( const auto& w : faulty.waitQueue() ) {
				faultyMaxAge = std::max( faultyMaxAge, w.age );
			}
			for ( const auto& w : clean.waitQueue() ) {
				cleanMaxAge = std::max( cleanMaxAge, w.age );
			}
		}
		require( faultyMaxAge > cfg.maxStarvationAge,
				 "Counterexample replay on faulty machine must exceed maxStarvationAge" );
		require( cleanMaxAge <= cfg.maxStarvationAge,
				 "Counterexample replay on clean machine must respect maxStarvationAge" );
	}

	// 3b: ForgetSigcontOnQuietCrash -> must catch QuietSigcontRecovery AND DeadlockFreedom!
	{
		const auto cfg = makeBaseCfg( FaultInjectionMode::ForgetSigcontOnQuietCrash );
		const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
		std::cout << "  [3b ForgetSigcontOnQuietCrash] " << rep.summary() << "\n";
		require( !rep.passed, "ForgetSigcontOnQuietCrash MUST fail model check" );
		require( rep.hasViolation( BrokerInvariantKind::QuietSigcontRecovery ),
				 "ForgetSigcontOnQuietCrash MUST trigger QuietSigcontRecovery violation" );
		require( rep.hasViolation( BrokerInvariantKind::DeadlockFreedom ),
				 "ForgetSigcontOnQuietCrash MUST trigger DeadlockFreedom violation (stuck SIGSTOPped job)" );
		require( !rep.shortestCounterexampleTrace.empty(),
				 "ForgetSigcontOnQuietCrash must produce non-empty counterexample" );

		ResourceBrokerStateMachine faulty( cfg.toBrokerConfig(),
										   FaultInjectionMode::ForgetSigcontOnQuietCrash );
		ResourceBrokerStateMachine clean( cfg.toBrokerConfig(), FaultInjectionMode::None );
		for ( const auto& ev : rep.shortestCounterexampleTrace ) {
			(void)faulty.applyEvent( ev );
			(void)clean.applyEvent( ev );
		}
		require( !faulty.hasActiveQuietMeasurement() && faulty.suspendedLeaseCount() > 0u,
				 "Faulty replay must leave suspended compile job behind after QuietMeasurement crash" );
		require( clean.suspendedLeaseCount() == 0u,
				 "Clean replay must resume all suspended compile jobs on QuietMeasurement crash" );
	}

	// 3c: LeakOnCrash -> must catch ResourceConservation, ZeroResourceLeak, AND DeadlockFreedom!
	{
		const auto cfg = makeBaseCfg( FaultInjectionMode::LeakOnCrash );
		const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
		std::cout << "  [3c LeakOnCrash] " << rep.summary() << "\n";
		require( !rep.passed, "LeakOnCrash MUST fail model check" );
		require( rep.hasViolation( BrokerInvariantKind::ResourceConservation ),
				 "LeakOnCrash MUST trigger ResourceConservation violation" );
		require( rep.hasViolation( BrokerInvariantKind::ZeroResourceLeak ),
				 "LeakOnCrash MUST trigger ZeroResourceLeak violation" );
		require( rep.hasViolation( BrokerInvariantKind::DeadlockFreedom ),
				 "LeakOnCrash MUST trigger DeadlockFreedom violation" );
		require( !rep.shortestCounterexampleTrace.empty(),
				 "LeakOnCrash must produce non-empty counterexample" );

		ResourceBrokerStateMachine faulty( cfg.toBrokerConfig(), FaultInjectionMode::LeakOnCrash );
		ResourceBrokerStateMachine clean( cfg.toBrokerConfig(), FaultInjectionMode::None );
		for ( const auto& ev : rep.shortestCounterexampleTrace ) {
			(void)faulty.applyEvent( ev );
			(void)clean.applyEvent( ev );
		}
		require( faulty.usedCpuSlots() > 0u || faulty.usedGpuSlots() > 0u || faulty.usedMemoryMib() > 0u,
				 "Faulty replay must exhibit leaked resources" );
		require( clean.isQuiescentIdle(),
				 "Clean replay must return to exact zero-leak quiescent idle" );
	}

	// 3d: AllowNestedEscalation -> must catch NonEscalation!
	{
		const auto cfg = makeBaseCfg( FaultInjectionMode::AllowNestedEscalation );
		const ModelCheckReport rep = ResourceBrokerModelChecker::verify( cfg );
		std::cout << "  [3d AllowNestedEscalation] " << rep.summary() << "\n";
		require( !rep.passed, "AllowNestedEscalation MUST fail model check" );
		require( rep.hasViolation( BrokerInvariantKind::NonEscalation ),
				 "AllowNestedEscalation MUST trigger NonEscalation violation" );
		require( !rep.shortestCounterexampleTrace.empty(),
				 "AllowNestedEscalation must produce non-empty counterexample" );

		ResourceBrokerStateMachine faulty( cfg.toBrokerConfig(), FaultInjectionMode::AllowNestedEscalation );
		ResourceBrokerStateMachine clean( cfg.toBrokerConfig(), FaultInjectionMode::None );
		BrokerTransitionResult lastClean{};
		for ( const auto& ev : rep.shortestCounterexampleTrace ) {
			(void)faulty.applyEvent( ev );
			lastClean = clean.applyEvent( ev );
		}
		bool sawIllegalNested = false;
		for ( const auto& l : faulty.activeLeases() ) {
			if ( l.isNested() && l.jobClass != JobClass::Shared ) {
				sawIllegalNested = true;
			}
		}
		require( sawIllegalNested, "Faulty replay must admit escalated nested lease" );
		require( lastClean.status == BrokerStatus::RejectedEscalation,
				 "Clean replay must deterministically reject escalated nested lease" );
	}

	std::cout << "  [OK] Suite 3 passed (all 4 fault injections caught with replayable minimal traces).\n";
}

// ============================================================================
// Suite 4: Live macOS kqueue AF_UNIX BrokerDaemonServer + BrokerClient Stress,
//          Zero-HOL Backfill, Real SIGSTOP/SIGCONT Child & <50ms EV_EOF Recovery
// ============================================================================

void runSuite4LiveKqueueDaemon() {
	std::cout << "[Suite 4] Live macOS kqueue AF_UNIX BrokerDaemonServer + BrokerClient, "
				 "Zero-HOL backfill, real SIGSTOP/SIGCONT child, & <50ms EV_EOF crash recovery...\n";

	// 4a: Native macOS system probes (Mach free RAM, Darwin thermal pressure, sysctl editor guard).
	{
		auto mem = queryHostMemoryInfo();
		require( bool( mem ), "queryHostMemoryInfo() failed: " + ( mem ? "" : mem.error().format() ) );
		require( mem.value().pageSizeBytes >= 4096u, "Mach page size must be >= 4096 bytes" );

		auto th = queryHostThermalInfo();
		require( bool( th ), "queryHostThermalInfo() failed: " + ( th ? "" : th.error().format() ) );

		auto editors =
			findActiveExternalEditors( { "__orra_nonexistent_editor_guard_sentinel__" }, /*excludeSelf=*/true );
		require( bool( editors ) && editors.value().empty(),
				 "Non-existent editor probe must succeed with empty match list" );
		std::cout << "  [4a Host Probes] freeRamMib=" << mem.value().freeMemoryMib
				  << " pageBytes=" << mem.value().pageSizeBytes
				  << " thermal=" << thermalStateName( th.value().state )
				  << " (rawLevel=" << th.value().rawPressureLevel << ")\n";
	}

	// Fork the real child process group BEFORE starting daemon threads (POSIX multi-thread fork hygiene!).
	ForkedGroupChildGuard compileChild;
	compileChild.spawn();

	const std::string tag = std::to_string( static_cast<long long>( ::getpid() ) );
	const std::filesystem::path sockPath = "/tmp/orra_rb_" + tag + ".sock";
	const std::filesystem::path lockPath = "/tmp/orra_rb_" + tag + ".lock";
	std::error_code rmEc;
	std::filesystem::remove( sockPath, rmEc );
	std::filesystem::remove( lockPath, rmEc );

	DeterministicResourceBrokerConfig dCfg{};
	dCfg.socketPath = sockPath.string();
	dCfg.legacyLockPath = lockPath.string();
	dCfg.maxGpuSlots = 1u;
	dCfg.maxSharedCpuSlots = 3u;
	dCfg.reservedFreeMemoryMib = 0u; // Deterministic regardless of macOS file-cache pressure.
	dCfg.maxManagedMemoryMib = 4096u;
	dCfg.maxWaitQueueDepth = 64u;
	dCfg.maxNestedDepth = 4u;
	dCfg.maxStarvationAge = 2u;
	dCfg.enableAgingBackfill = true;
	dCfg.enableExclusiveFifoBarrier = true;
	dCfg.enableQuietMeasurementSuspend = true;
	dCfg.enableThermalNominalGate = true;
	dCfg.enableProcessGroupSignals = true;
	dCfg.enableCrashReapOnEof = true;
	dCfg.enableExternalEditorGuard = false; // Do not depend on whether user left an editor open!

	// Pin initial thermal probe to Nominal; Suite 4c drives Elevated -> Nominal deterministically via RPC.
	BrokerDaemonServer daemon( dCfg, {}, []() { return ThermalState::Nominal; } );
	auto startRes = daemon.start();
	require( bool( startRes ), "BrokerDaemonServer::start() failed: " +
								   ( startRes ? "" : startRes.error().format() ) );

	auto connectClient = [&]() -> BrokerClient {
		auto c = BrokerClient::connect( sockPath, 2000u );
		require( bool( c ), "BrokerClient::connect() failed: " + ( c ? "" : c.error().format() ) );
		return std::move( c ).value();
	};

	// 4b: Concurrent Compile + GPU (NO global lock), read-only status, nested grants, Zero-HOL backfill & aging!
	{
		BrokerClient cCompile = connectClient();
		BrokerClient cGpu = connectClient();
		BrokerClient cStatus = connectClient();
		BrokerClient cLarge = connectClient();
		BrokerClient cBackfill1 = connectClient();
		BrokerClient cBackfill2 = connectClient();
		BrokerClient cBlocked = connectClient();

		// 1. Concurrent compile (1 core, 1024 MiB, 0 GPU) + GPU workload (1 core, 2048 MiB, 1 GPU).
		auto rCompile = cCompile.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, 0, "compile_1" } );
		require( bool( rCompile ) && rCompile.value().status == BrokerStatus::Admitted,
				 "Compile job must admit immediately" );

		auto rGpu = cGpu.submitAcquire(
			ResourceRequest{ JobClass::Shared, 1u, 1u, 2048u, 0u, 0u, 0, "gpu_compute" } );
		require( bool( rGpu ) && rGpu.value().status == BrokerStatus::Admitted,
				 "GPU workload must admit concurrently alongside CPU compile (NO global lock!)" );

		// 2. Read-only status RPC completes rapidly and reflects exact state + legacy flock bridge = Shared.
		const auto stT0 = std::chrono::steady_clock::now();
		auto st1 = cStatus.status();
		const auto stElapsedMs =
			std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - stT0 ).count();
		require( bool( st1 ), "status() RPC failed" );
		require( stElapsedMs < 50.0, "read-only status() must not block" );
		require( st1.value().usedCpuSlots == 2u && st1.value().usedGpuSlots == 1u &&
					 st1.value().usedMemoryMib == 3072u && st1.value().activeCount == 2u,
				 "status() resource totals mismatch during concurrent compile + GPU" );
		auto probeShared = MachineLock::probeLockState( lockPath, MachineLockBackend::Flock );
		require( bool( probeShared ) && probeShared.value() == MachineLockState::Shared,
				 "Legacy flock dual-lock bridge must observe Shared while Shared jobs run" );

		// 3. Non-escalating nested grant at 0 extra slot cost + deterministic escalation rejection.
		auto rNestedOk = cCompile.acquireNested(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 512u, rCompile.value().leaseId, 0u, 0, "sub_cc" } );
		require( bool( rNestedOk ) && rNestedOk.value().status == BrokerStatus::Admitted,
				 "Nested Shared under Shared must admit at 0 extra cost" );
		auto rNestedEsc1 = cCompile.acquireNested(
			ResourceRequest{ JobClass::Exclusive, 0u, 1u, 512u, rCompile.value().leaseId, 0u, 0, "bad_esc" } );
		require( bool( rNestedEsc1 ) && rNestedEsc1.value().status == BrokerStatus::RejectedEscalation,
				 "Nested Exclusive under Shared MUST be rejected with RejectedEscalation" );
		auto rNestedEsc2 = cCompile.acquireNested( ResourceRequest{
			JobClass::QuietMeasurement, 1u, 1u, 512u, rCompile.value().leaseId, 0u, 0, "bad_quiet_esc" } );
		require( bool( rNestedEsc2 ) && rNestedEsc2.value().status == BrokerStatus::RejectedEscalation,
				 "Nested QuietMeasurement under Shared MUST be rejected with RejectedEscalation" );
		auto stNested = cStatus.status();
		require( bool( stNested ) && stNested.value().usedCpuSlots == 2u &&
					 stNested.value().usedMemoryMib == 3072u && stNested.value().activeCount == 3u,
				 "Nested lease must charge 0 extra slots" );

		// 4. Zero-HOL Backfill + Aging-Reserved Mode!
		auto rLarge = cLarge.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 3u, 4096u, 0u, 0u, 0, "large_link" } );
		require( bool( rLarge ) && rLarge.value().status == BrokerStatus::Queued,
				 "Large 3-core/4GiB job must queue while 2 cores/3GiB are busy" );

		auto rBf1 = cBackfill1.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, 0, "small_bf_1" } );
		require( bool( rBf1 ) && rBf1.value().status == BrokerStatus::Admitted,
				 "Small job #1 must immediately backfill around Large waiter (zero HOL blocking!)" );
		auto stBf1 = cStatus.status();
		require( bool( stBf1 ) && stBf1.value().waitCount == 1u &&
					 stBf1.value().waitQueue[0].age == 1u,
				 "Large waiter age must increment to 1 after backfill #1" );
		require( bool( cBackfill1.release( rBf1.value().leaseId ) ), "release backfill #1 failed" );

		auto rBf2 = cBackfill2.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, 0, "small_bf_2" } );
		require( bool( rBf2 ) && rBf2.value().status == BrokerStatus::Admitted,
				 "Small job #2 must backfill (age 1 -> 2 == maxStarvationAge)" );
		auto stBf2 = cStatus.status();
		require( bool( stBf2 ) && stBf2.value().waitCount == 1u &&
					 stBf2.value().waitQueue[0].age == 2u,
				 "Large waiter must reach Aging-Reserved age=2" );
		require( bool( cBackfill2.release( rBf2.value().leaseId ) ), "release backfill #2 failed" );

		// Now Large waiter is Aging-Reserved (age == 2): next small job MUST NOT bypass it!
		auto rBlk = cBlocked.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, 0, "small_blocked" } );
		require( bool( rBlk ) && rBlk.value().status == BrokerStatus::Queued,
				 "Small job MUST queue behind Aging-Reserved waiter at maxStarvationAge" );

		// Release Compile (reaping its nested child too!) and GPU -> Large must admit immediately!
		require( bool( cCompile.release( rCompile.value().leaseId ) ), "release compile_1 failed" );
		require( bool( cGpu.release( rGpu.value().leaseId ) ), "release gpu_compute failed" );

		auto largeAdmitted = cLarge.waitForQueuedAdmission( 2000u );
		require( bool( largeAdmitted ) && largeAdmitted.value().status == BrokerStatus::Admitted,
				 "Aging-Reserved Large waiter must admit as soon as active jobs drain" );
		require( bool( cLarge.release( largeAdmitted.value().leaseId ) ), "release large_link failed" );

		auto blkAdmitted = cBlocked.waitForQueuedAdmission( 2000u );
		require( bool( blkAdmitted ) && blkAdmitted.value().status == BrokerStatus::Admitted,
				 "Trailing small job must admit once Large finishes" );
		require( bool( cBlocked.release( blkAdmitted.value().leaseId ) ), "release small_blocked failed" );

		auto stIdle = cStatus.status();
		require( bool( stIdle ) && stIdle.value().activeCount == 0u && stIdle.value().waitCount == 0u &&
					 stIdle.value().usedCpuSlots == 0u && stIdle.value().usedGpuSlots == 0u &&
					 stIdle.value().usedMemoryMib == 0u,
				 "Broker must return to exact zero-leak idle after Suite 4b" );
		auto probeFree = MachineLock::probeLockState( lockPath, MachineLockBackend::Flock );
		require( bool( probeFree ) && probeFree.value() == MachineLockState::Free,
				 "Legacy flock dual-lock bridge must return to Free at idle" );
		std::cout << "  [4b Backfill/Aging/Nested] PASSED (status RPC=" << std::fixed << std::setprecision( 2 )
				  << stElapsedMs << " ms).\n";
	}

	// 4c: Real kernel SIGSTOP / SIGCONT on forked child + thermal gate + <50ms EV_EOF measurer crash recovery!
	{
		BrokerClient cControl = connectClient();
		BrokerClient cCompile = connectClient();
		BrokerClient cQuiet = connectClient();
		BrokerClient cAfterQuiet = connectClient();

		// 1. Acquire compile lease bound to the real forked child's process group!
		auto rComp = cCompile.submitAcquire( ResourceRequest{
			JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, static_cast<int32_t>( compileChild.pid ),
			"real_pgid_compile" } );
		require( bool( rComp ) && rComp.value().status == BrokerStatus::Admitted,
				 "Real-pgid compile lease failed to admit" );

		// 2. Elevate thermal state -> QuietMeasurement must queue without suspending compile child!
		auto rElev = cControl.setThermalState( ThermalState::Elevated );
		require( bool( rElev ) && rElev.value().ok, "set_thermal(elevated) failed" );

		auto rQuietQ = cQuiet.submitAcquire( ResourceRequest{
			JobClass::QuietMeasurement, 1u, 1u, 1024u, 0u, 0u, 0, "gpu_benchmark" } );
		require( bool( rQuietQ ) && rQuietQ.value().status == BrokerStatus::Queued,
				 "QuietMeasurement MUST wait while thermal state is Elevated" );
		auto stHot = cControl.status();
		require( bool( stHot ) && stHot.value().suspendedCount == 0u &&
					 stHot.value().thermalState == ThermalState::Elevated,
				 "Compile job must NOT be suspended before QuietMeasurement enters on Nominal thermal" );

		// 3. Cool back to Nominal -> QuietMeasurement admits & kernel-SIGSTOPs the compile child process group!
		auto rNom = cControl.setThermalState( ThermalState::Nominal );
		require( bool( rNom ) && rNom.value().ok, "set_thermal(nominal) failed" );

		auto rQuietAdm = cQuiet.waitForQueuedAdmission( 2000u );
		require( bool( rQuietAdm ) && rQuietAdm.value().status == BrokerStatus::Admitted,
				 "QuietMeasurement must admit immediately once thermal returns to Nominal" );

		// Verify kernel actually delivered SIGSTOP to the forked child!
		require( compileChild.waitForStopped( 1000u ),
				 "Kernel waitpid(WUNTRACED) did not observe SIGSTOP on forked compile child!" );

		auto stQuiet = cControl.status();
		require( bool( stQuiet ) && stQuiet.value().activeCount == 2u &&
					 stQuiet.value().suspendedCount == 1u && stQuiet.value().usedGpuSlots == 1u &&
					 stQuiet.value().sigstopSignalsSent >= 1u,
				 "QuietMeasurement active state/SIGSTOP count mismatch" );
		auto probeExcl = MachineLock::probeLockState( lockPath, MachineLockBackend::Flock );
		require( bool( probeExcl ) && probeExcl.value() == MachineLockState::Exclusive,
				 "Legacy flock bridge must hold Exclusive during QuietMeasurement" );

		// Queue another compile waiter behind QuietMeasurement so we can measure exact crash-to-admit latency!
		auto rAfterQ = cAfterQuiet.submitAcquire(
			ResourceRequest{ JobClass::Shared, 0u, 1u, 1024u, 0u, 0u, 0, "post_quiet_waiter" } );
		require( bool( rAfterQ ) && rAfterQ.value().status == BrokerStatus::Queued,
				 "Post-quiet compile must queue while QuietMeasurement isolates the machine" );

		// 4. HARD-CLOSE the QuietMeasurement socket mid-lease (simulating kill -9 on measurer)!
		const auto tCrash0 = std::chrono::steady_clock::now();
		cQuiet.simulateCrashHardClose();

		auto rAfterAdm = cAfterQuiet.waitForQueuedAdmission( 2000u );
		const auto tCrash1 = std::chrono::steady_clock::now();
		const double reapLatencyMs = std::chrono::duration<double, std::milli>( tCrash1 - tCrash0 ).count();
		require( bool( rAfterAdm ) && rAfterAdm.value().status == BrokerStatus::Admitted,
				 "Queued waiter must admit immediately after QuietMeasurement EV_EOF crash" );
		require( reapLatencyMs < 50.0,
				 "kqueue EV_EOF crash reap + admission latency exceeded 50 ms: " +
					 std::to_string( reapLatencyMs ) + " ms" );

		// Verify kernel actually delivered SIGCONT and resumed the forked compile child!
		require( compileChild.waitForContinued( 1000u ),
				 "Kernel waitpid(WCONTINUED) did not observe SIGCONT recovery after measurer crash!" );

		auto stAfterCrash = cControl.status();
		require( bool( stAfterCrash ) && stAfterCrash.value().suspendedCount == 0u &&
					 stAfterCrash.value().crashReaps >= 1u &&
					 stAfterCrash.value().sigcontSignalsSent == stAfterCrash.value().sigstopSignalsSent,
				 "SIGCONT recovery or crashReaps accounting mismatch after measurer crash" );

		require( bool( cCompile.release( rComp.value().leaseId ) ), "release compile after SIGCONT failed" );
		require( bool( cAfterQuiet.release( rAfterAdm.value().leaseId ) ), "release post_quiet_waiter failed" );
		compileChild.cleanup();

		std::cout << "  [4c Real SIGSTOP/SIGCONT + EV_EOF Crash Recovery] PASSED (reap+SIGCONT+admit="
				  << std::fixed << std::setprecision( 2 ) << reapLatencyMs << " ms < 50 ms).\n";
	}

	// 4d: Multi-Threaded Concurrent IPC Stress Storm (including mid-lease hard-closes).
	{
		constexpr int kThreads = 6;
		constexpr int kItersPerThread = 12;
		std::atomic<uint64_t> completedOps{ 0u };
		std::atomic<bool> failed{ false };
		std::vector<std::thread> workers;
		workers.reserve( static_cast<size_t>( kThreads ) );

		for ( int t = 0; t < kThreads; ++t ) {
			workers.emplace_back( [&, t]() {
				for ( int iter = 0; iter < kItersPerThread; ++iter ) {
					auto cRes = BrokerClient::connect( sockPath, 3000u );
					if ( !cRes ) {
						failed.store( true, std::memory_order_relaxed );
						return;
					}
					BrokerClient client = std::move( cRes ).value();
					ResourceRequest req{};
					const int mode = ( t + iter ) % 4;
					if ( mode == 0 ) {
						req.jobClass = JobClass::Shared;
						req.gpuSlots = 0u;
						req.cpuSlots = 1u;
						req.memoryMib = 1024u;
					} else if ( mode == 1 ) {
						req.jobClass = JobClass::Shared;
						req.gpuSlots = 1u;
						req.cpuSlots = 1u;
						req.memoryMib = 2048u;
					} else if ( mode == 2 ) {
						req.jobClass = JobClass::Exclusive;
						req.gpuSlots = 1u;
						req.cpuSlots = 1u;
						req.memoryMib = 1024u;
					} else {
						req.jobClass = JobClass::QuietMeasurement;
						req.gpuSlots = 1u;
						req.cpuSlots = 1u;
						req.memoryMib = 1024u;
					}
					req.label = "stress_" + std::to_string( t ) + "_" + std::to_string( iter );

					auto acq = client.acquireBlocking( req, 5000u );
					if ( !acq || acq.value().status != BrokerStatus::Admitted ) {
						failed.store( true, std::memory_order_relaxed );
						return;
					}
					if ( ( iter % 3 ) == 0 ) {
						auto st = client.status( 3000u );
						if ( !st ) {
							failed.store( true, std::memory_order_relaxed );
							return;
						}
					}
					// Every 4th iteration hard-closes mid-lease to stress kqueue EV_EOF reaping under concurrency.
					if ( ( iter % 4 ) == 3 ) {
						client.simulateCrashHardClose();
					} else {
						auto rel = client.release( acq.value().leaseId, 3000u );
						if ( !rel || !rel.value().ok ) {
							failed.store( true, std::memory_order_relaxed );
							return;
						}
					}
					completedOps.fetch_add( 1u, std::memory_order_relaxed );
				}
			} );
		}
		for ( auto& th : workers ) {
			th.join();
		}
		require( !failed.load( std::memory_order_relaxed ), "Multi-threaded IPC stress worker failed" );
		require( completedOps.load( std::memory_order_relaxed ) ==
					 static_cast<uint64_t>( kThreads * kItersPerThread ),
				 "Not all stress iterations completed" );

		// Wait briefly for final kernel EV_EOF notifications from the last hard-closed workers.
		BrokerClient cCheck = connectClient();
		bool cleanIdle = false;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 1000 );
		BrokerDaemonStatus finalSt{};
		while ( std::chrono::steady_clock::now() < deadline ) {
			auto st = cCheck.status( 2000u );
			require( bool( st ), "Final status() check failed" );
			finalSt = st.value();
			if ( finalSt.activeCount == 0u && finalSt.suspendedCount == 0u && finalSt.waitCount == 0u &&
				 finalSt.usedGpuSlots == 0u && finalSt.usedCpuSlots == 0u && finalSt.usedMemoryMib == 0u ) {
				cleanIdle = true;
				break;
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
		}
		require( cleanIdle, "Broker failed to drain to exact zero-leak idle after MT crash storm" );
		std::cout << "  [4d MT Stress + Crash Storm] PASSED (" << completedOps.load()
				  << " ops, totalCrashReaps=" << finalSt.crashReaps << ", zero leaks).\n";
	}

	daemon.stop();
	std::filesystem::remove( sockPath, rmEc );
	std::filesystem::remove( lockPath, rmEc );
	std::cout << "  [OK] Suite 4 passed.\n";
}

} // namespace

int main() {
	try {
		const std::filesystem::path repoRoot = findRepoRoot();
		(void)runSuite0Config( repoRoot );
		runSuite1ExhaustiveUnreduced();
		runSuite2ExhaustiveMultiTier();
		runSuite3FaultInjectionSelfTests();
		runSuite4LiveKqueueDaemon();
		std::cout << "\nALL SUITES PASSED: DeterministicResourceBrokerModelCheckTest (Suites 0-4).\n";
		return 0;
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "UNHANDLED EXCEPTION: %s\n", ex.what() );
		return 1;
	}
}
