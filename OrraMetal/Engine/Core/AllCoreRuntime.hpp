#pragma once

#if defined( __APPLE__ )
#include <Availability.h>
#include <pthread/qos.h>
#include <sys/sysctl.h>
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 140400
#include <os/os_sync_wait_on_address.h>
#define ORRA_HAS_DARWIN_FUTEX 1
#else
#define ORRA_HAS_DARWIN_FUTEX 0
#endif
#else
#define ORRA_HAS_DARWIN_FUTEX 0
#endif

#include "Engine/Core/Config.hpp"
#include "Engine/Core/StartupService.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core {

// ============================================================================
// Engine-Wide Heterogeneous All-Core Concurrency Runtime (Apple Silicon M5 Max)
//
// Exploits ALL physical CPU cores (e.g. 6 Super @ 128 KiB L1D / 16 MiB L2 +
// 12 Performance @ 64 KiB L1D / two 8 MiB L2 clusters on M5 Max) with:
//  - Zero-convoy Darwin kernel futex barriers (`os_sync_wait_on_address`)
//    with calibrated ~20 us hardware-counter spin before instant kernel park
//  - Per-worker futex parking & caller-join futex parking (0 syscalls when hot,
//    0% idle CPU when cold, 0 shared-mutex wakeup contention, 0 preemption convoy)
//  - Tier-aware QoS placement (Super workers USER_INTERACTIVE, Performance
//    workers USER_INITIATED)
//  - Zero-allocation heterogeneous dynamic chunk & task-stealing primitives
//    (`parallelForDynamic`, `parallelForRangesDynamic`, `parallelForDeterministic`,
//    `dispatchWaves`) so faster Super cores naturally absorb more work while
//    preserving 100% bitwise 1T == NT determinism!
// ============================================================================

inline constexpr size_t kAllCoreCacheLine = 128u;

enum class ExecutionTier : uint8_t {
	Auto = 0,		  // Default engine policy: all physical cores (Super + Performance)
	SuperCluster = 1, // Super-core L2 cluster only (e.g. 6 cores sharing 16 MiB L2)
	AllCores = 2,	  // Every physical core across Super + Performance clusters (18 on M5 Max)
};

struct AllCoreRuntimeConfig {
	bool operator==( const AllCoreRuntimeConfig& ) const = default;
	uint64_t workerSpinUs = 200ull;
	uint64_t joinSpinUs = 40ull;
	uint64_t barrierSpinUs = 20ull;
	uint32_t maxTeamThreads = 32u;
	uint32_t dynamicChunkDivisorPerWorker = 4u;
	ExecutionTier defaultExecutionTier = ExecutionTier::Auto;

	[[nodiscard]] static ConfigResult<AllCoreRuntimeConfig> fromConfig( const ConfigObject& obj,
																		std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AllCoreRuntimeConfig cfg{};
		// Bound spin durations to [0, 1e9] us so hardwareCounterFreqHz() * us cannot overflow uint64_t.
		constexpr int64_t kMaxSpinUs = 1'000'000'000ll;
		cfg.workerSpinUs = static_cast<uint64_t>( r.requireInt64( "worker_spin_us", 0, kMaxSpinUs ) );
		cfg.joinSpinUs = static_cast<uint64_t>( r.requireInt64( "join_spin_us", 0, kMaxSpinUs ) );
		cfg.barrierSpinUs = static_cast<uint64_t>( r.requireInt64( "barrier_spin_us", 0, kMaxSpinUs ) );
		cfg.maxTeamThreads = r.requireUintAtLeast( "max_team_threads", 1u );
		cfg.dynamicChunkDivisorPerWorker = r.requireUintAtLeast( "dynamic_chunk_divisor_per_worker", 1u );
		const std::string tierStr = r.requireString( "default_execution_tier" );
		if ( tierStr == "auto" ) {
			cfg.defaultExecutionTier = ExecutionTier::Auto;
		} else if ( tierStr == "super_cluster" ) {
			cfg.defaultExecutionTier = ExecutionTier::SuperCluster;
		} else if ( tierStr == "all_cores" ) {
			cfg.defaultExecutionTier = ExecutionTier::AllCores;
		} else if ( r.ok() ) {
			r.fail( ConfigErrorCode::RangeViolation, "default_execution_tier",
					"expected one of: auto, super_cluster, all_cores" );
		}
		if ( auto st = r.finishStrict(); !st )
			return configErr<AllCoreRuntimeConfig>( std::move( st ).error() );
		return configOk<AllCoreRuntimeConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const AllCoreRuntimeConfig*>
	loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<AllCoreRuntimeConfig>( "Core/AllCoreRuntime" );
	}
};

inline void cpuPause() noexcept {
#if defined( __aarch64__ )
	asm volatile( "yield" ::: "memory" );
#elif defined( __x86_64__ ) || defined( _M_X64 )
	asm volatile( "pause" ::: "memory" );
#else
	std::this_thread::yield();
#endif
}

inline uint64_t readHardwareCounter() noexcept {
#if defined( __aarch64__ )
	uint64_t t = 0;
	asm volatile( "mrs %0, cntvct_el0" : "=r"( t ) );
	return t;
#else
	return uint64_t( std::chrono::steady_clock::now().time_since_epoch().count() );
#endif
}

inline uint64_t hardwareCounterFreqHz() noexcept {
	static const uint64_t freq = []() noexcept -> uint64_t {
#if defined( __aarch64__ )
		uint64_t f = 0;
		asm volatile( "mrs %0, cntfrq_el0" : "=r"( f ) );
		return f ? f : 24000000ull;
#else
		return 1000000000ull;
#endif
	}();
	return freq;
}

inline uint64_t microsecondsToTicks( uint64_t us ) noexcept {
	if ( us == 0ull )
		return 0ull;
	const __uint128_t ticks =
		( static_cast<__uint128_t>( hardwareCounterFreqHz() ) * static_cast<__uint128_t>( us ) ) / 1000000ull;
	if ( ticks == 0u )
		return 1ull;
	if ( ticks > static_cast<__uint128_t>( std::numeric_limits<uint64_t>::max() ) )
		return std::numeric_limits<uint64_t>::max();
	return static_cast<uint64_t>( ticks );
}

// Hardware topology auto-detected once via macOS sysctl (zero steady-state overhead).
struct CpuTopology {
	uint32_t totalCores = 1u;
	uint32_t superCores = 1u;
	uint32_t perfCores = 0u;
	uint32_t cacheLineBytes = 128u;
	uint32_t superL1DBytes = 131072u;
	uint32_t perfL1DBytes = 65536u;
	uint32_t superL2Bytes = 16777216u;
	uint32_t perfL2Bytes = 8388608u;
	uint64_t counterFreqHz = 24000000ull;
	bool hasDarwinFutex = ( ORRA_HAS_DARWIN_FUTEX != 0 );

	bool isHeterogeneous() const noexcept { return superCores > 0u && perfCores > 0u; }

	static CpuTopology detect() noexcept {
		CpuTopology t{};
		t.counterFreqHz = hardwareCounterFreqHz();
		const uint32_t hwFallback = std::max<uint32_t>( 1u, std::thread::hardware_concurrency() );
		t.totalCores = hwFallback;
		t.superCores = hwFallback;
		t.perfCores = 0u;

#if defined( __APPLE__ )
		auto readSysctlU64 = []( const char* name, uint64_t& out ) noexcept -> bool {
			uint64_t v64 = 0;
			size_t sz = sizeof( v64 );
			if ( sysctlbyname( name, &v64, &sz, nullptr, 0 ) == 0 && sz == sizeof( v64 ) ) {
				out = v64;
				return true;
			}
			uint32_t v32 = 0;
			sz = sizeof( v32 );
			if ( sysctlbyname( name, &v32, &sz, nullptr, 0 ) == 0 && sz == sizeof( v32 ) ) {
				out = v32;
				return true;
			}
			return false;
		};

		uint64_t val = 0;
		if ( readSysctlU64( "hw.ncpu", val ) && val > 0 )
			t.totalCores = uint32_t( val );
		if ( readSysctlU64( "hw.cachelinesize", val ) && val >= 32 )
			t.cacheLineBytes = uint32_t( val );

		uint64_t p0 = 0, p1 = 0;
		const bool hasP0 = readSysctlU64( "hw.perflevel0.physicalcpu", p0 ) && p0 > 0;
		const bool hasP1 = readSysctlU64( "hw.perflevel1.physicalcpu", p1 ) && p1 > 0;
		if ( hasP0 ) {
			t.superCores = std::min<uint32_t>( uint32_t( p0 ), t.totalCores );
			t.perfCores = hasP1 ? std::min<uint32_t>( uint32_t( p1 ), t.totalCores - t.superCores )
								: ( t.totalCores - t.superCores );
		} else {
			t.superCores = t.totalCores;
		}

		if ( readSysctlU64( "hw.perflevel0.l1dcachesize", val ) && val > 0 )
			t.superL1DBytes = uint32_t( val );
		if ( readSysctlU64( "hw.perflevel1.l1dcachesize", val ) && val > 0 )
			t.perfL1DBytes = uint32_t( val );
		else
			t.perfL1DBytes = t.superL1DBytes;
		if ( readSysctlU64( "hw.perflevel0.l2cachesize", val ) && val > 0 )
			t.superL2Bytes = uint32_t( val );
		if ( readSysctlU64( "hw.perflevel1.l2cachesize", val ) && val > 0 )
			t.perfL2Bytes = uint32_t( val );
		else
			t.perfL2Bytes = t.superL2Bytes;
#endif
		if ( t.superCores == 0u )
			t.superCores = 1u;
		if ( t.totalCores < t.superCores )
			t.totalCores = t.superCores;
		if ( t.superCores + t.perfCores != t.totalCores )
			t.perfCores = t.totalCores - t.superCores;
		return t;
	}
};

inline const CpuTopology& cpuTopology() noexcept {
	static const CpuTopology topo = CpuTopology::detect();
	return topo;
}

namespace detail {

inline bool& managedWorkerThreadFlag() noexcept {
	thread_local bool isManagedWorker = false;
	return isManagedWorker;
}

static_assert( sizeof( std::atomic<uint32_t> ) == sizeof( uint32_t ) &&
			   alignof( std::atomic<uint32_t> ) >= alignof( uint32_t ) );

inline void futexWait32( std::atomic<uint32_t>& atom, uint32_t expected ) noexcept {
#if ORRA_HAS_DARWIN_FUTEX
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
	(void)os_sync_wait_on_address( static_cast<void*>( &atom ), uint64_t( expected ), sizeof( uint32_t ),
								   OS_SYNC_WAIT_ON_ADDRESS_NONE );
#else
	if ( __builtin_available( macOS 14.4, * ) ) {
		(void)os_sync_wait_on_address( static_cast<void*>( &atom ), uint64_t( expected ), sizeof( uint32_t ),
									   OS_SYNC_WAIT_ON_ADDRESS_NONE );
	} else {
		atom.wait( expected, std::memory_order_acquire );
	}
#endif
#else
	atom.wait( expected, std::memory_order_acquire );
#endif
}

inline void futexWakeOne32( std::atomic<uint32_t>& atom ) noexcept {
#if ORRA_HAS_DARWIN_FUTEX
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
	(void)os_sync_wake_by_address_any( static_cast<void*>( &atom ), sizeof( uint32_t ),
									   OS_SYNC_WAKE_BY_ADDRESS_NONE );
#else
	if ( __builtin_available( macOS 14.4, * ) ) {
		(void)os_sync_wake_by_address_any( static_cast<void*>( &atom ), sizeof( uint32_t ),
										   OS_SYNC_WAKE_BY_ADDRESS_NONE );
	} else {
		atom.notify_one();
	}
#endif
#else
	atom.notify_one();
#endif
}

inline void futexWakeAll32( std::atomic<uint32_t>& atom ) noexcept {
#if ORRA_HAS_DARWIN_FUTEX
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
	(void)os_sync_wake_by_address_all( static_cast<void*>( &atom ), sizeof( uint32_t ),
									   OS_SYNC_WAKE_BY_ADDRESS_NONE );
#else
	if ( __builtin_available( macOS 14.4, * ) ) {
		(void)os_sync_wake_by_address_all( static_cast<void*>( &atom ), sizeof( uint32_t ),
										   OS_SYNC_WAKE_BY_ADDRESS_NONE );
	} else {
		atom.notify_all();
	}
#endif
#else
	atom.notify_all();
#endif
}

} // namespace detail

// ============================================================================
// Zero-Convoy Abort-Safe & Resettable Darwin Futex Barrier
//
// Fast path (healthy all-core arrival within ~20 us):
//   0 syscalls, 0 waiter-counter writes, ~0.3-1.0 us latency.
// Preemption path (macOS preempts a sibling thread):
//   Waiting threads park into `os_sync_wait_on_address` after ~20 us,
//   immediately returning their cores to the OS scheduler so the preempted
//   sibling finishes in microseconds instead of stalling a 4 ms spin convoy!
// Abort path (sibling worker throws an exception):
//   `abort()` sets kAbortBit atomically in `epoch` and wakes all parked waiters
//   immediately (< 10 us), guaranteeing ZERO barrier hangs on worker exceptions!
// ============================================================================
struct alignas( kAllCoreCacheLine ) FutexBarrier {
	static constexpr uint32_t kAbortBit = 0x80000000u;
	static constexpr uint32_t kEpochMask = 0x7FFFFFFFu;

	uint32_t total = 1u;
	uint64_t spinTicks = 0u;
	alignas( kAllCoreCacheLine ) std::atomic<uint32_t> arrived{ 0u };
	alignas( kAllCoreCacheLine ) std::atomic<uint32_t> epoch{ 0u };
	alignas( kAllCoreCacheLine ) std::atomic<uint32_t> waiters{ 0u };

	FutexBarrier() noexcept : total( 1u ), spinTicks( microsecondsToTicks( 20ull ) ) {}

	explicit FutexBarrier( uint32_t n, uint64_t spinUs = 20ull ) noexcept
		: total( n ), spinTicks( microsecondsToTicks( spinUs ) ) {}

	FutexBarrier( const FutexBarrier& ) = delete;
	FutexBarrier& operator=( const FutexBarrier& ) = delete;

	// Pre-run reset for binding exact granted worker count (call only when quiescent).
	void reset( uint32_t actualN ) noexcept {
		total = actualN;
		arrived.store( 0u, std::memory_order_relaxed );
		waiters.store( 0u, std::memory_order_relaxed );
		epoch.store( 0u, std::memory_order_release );
	}

	void reset( uint32_t actualN, uint64_t spinUs ) noexcept {
		spinTicks = microsecondsToTicks( spinUs );
		reset( actualN );
	}

	uint32_t participantCount() const noexcept { return total; }

	bool isAborted() const noexcept { return ( epoch.load( std::memory_order_acquire ) & kAbortBit ) != 0u; }

	// Wait-free, idempotent abort: immediately releases all current and future waiters.
	void abort() noexcept {
		const uint32_t prev = epoch.fetch_or( kAbortBit, std::memory_order_seq_cst );
		if ( ( prev & kAbortBit ) == 0u ) {
			if ( waiters.load( std::memory_order_seq_cst ) != 0u )
				detail::futexWakeAll32( epoch );
		}
	}

	// Returns true on normal rendezvous, false immediately if aborted.
	// Intentionally not [[nodiscard]] so existing `barrier.wait(epoch);` callers compile under -Werror.
	bool wait( uint32_t& localEpoch ) noexcept {
		if ( total <= 1u )
			return ( epoch.load( std::memory_order_acquire ) & kAbortBit ) == 0u;
		const uint32_t oldEpoch = localEpoch & kEpochMask;
		const uint32_t target = ( oldEpoch + 1u ) & kEpochMask;
		if ( arrived.fetch_add( 1u, std::memory_order_acq_rel ) + 1u == total ) {
			arrived.store( 0u, std::memory_order_relaxed );
			// CAS preserves kAbortBit if a sibling called abort() concurrently!
			// Dekker protocol: seq_cst CAS(epoch) before seq_cst load(waiters)
			// pairs with waiter's seq_cst fetch_add(waiters) before seq_cst load(epoch).
			uint32_t expected = oldEpoch;
			if ( !epoch.compare_exchange_strong( expected, target, std::memory_order_seq_cst,
												 std::memory_order_acquire ) )
				return false;
			if ( waiters.load( std::memory_order_seq_cst ) != 0u )
				detail::futexWakeAll32( epoch );
			localEpoch = target;
			return true;
		}
		uint32_t observed = epoch.load( std::memory_order_acquire );
		if ( observed == oldEpoch ) {
			const uint64_t tStart = readHardwareCounter();
			for ( ;; ) {
				for ( uint32_t i = 0u; i < 32u; ++i ) {
					observed = epoch.load( std::memory_order_acquire );
					if ( observed != oldEpoch )
						break;
					cpuPause();
				}
				if ( observed != oldEpoch || ( readHardwareCounter() - tStart ) >= spinTicks )
					break;
			}
			if ( observed == oldEpoch ) {
				waiters.fetch_add( 1u, std::memory_order_seq_cst );
				observed = epoch.load( std::memory_order_seq_cst );
				while ( observed == oldEpoch ) {
					detail::futexWait32( epoch, oldEpoch );
					observed = epoch.load( std::memory_order_acquire );
				}
				waiters.fetch_sub( 1u, std::memory_order_release );
			}
		}
		if ( ( observed & kAbortBit ) != 0u )
			return false;
		localEpoch = target;
		return true;
	}
};

// ============================================================================
// AllCoreTeam: Lock-Free Sub-Team Leasing 18-Core Heterogeneous Runtime
//
// Multiple concurrent or nested callers atomically lease disjoint subsets of
// idle physical workers via a single 64-bit `idleWorkerMask` (Super cores
// preferred first!). Only when all background workers are saturated does a
// nested/concurrent caller fall back cleanly to `active == 1` on its own
// thread — zero blocking wait on busy workers = mathematically deadlock-free!
// ============================================================================
class AllCoreTeam {
public:
	static constexpr uint32_t kMaxTeamThreads = 32u;

private:
	static constexpr uint32_t kMaxMaskThreads = 64u;
	static constexpr uint32_t kJoinSleepingBit = 0x80000000u;
	static constexpr uint32_t kJoinCountMask = 0x7FFFFFFFu;

	using FnPtr = void ( * )( void*, uint32_t, uint32_t );

	struct alignas( kAllCoreCacheLine ) DispatchRun {
		FnPtr fn = nullptr;
		void* ctx = nullptr;
		FutexBarrier* barrier = nullptr;
		uint32_t activeWorkers = 1u;
		alignas( kAllCoreCacheLine ) std::atomic<uint32_t> joinState{ 0u };
		alignas( kAllCoreCacheLine ) std::atomic<bool> failed{ false };
		std::exception_ptr error{};
	};

	struct alignas( kAllCoreCacheLine ) WorkerSlot {
		std::atomic<uint32_t> gen{ 0u };
		uint32_t localWorkerId = 0u;
		DispatchRun* run = nullptr;
	};

	CpuTopology topo{};
	uint32_t totalThreads = 1u;
	uint32_t superThreadCount = 1u;
	uint64_t workerSpinTicks = 0u;
	uint64_t joinSpinTicks = 0u;
	uint64_t barrierSpinUs = 20ull;
	uint32_t dynamicChunkDivisor = 4u;
	ExecutionTier defaultTier = ExecutionTier::Auto;
	std::vector<std::thread> workers;

	alignas( kAllCoreCacheLine ) std::atomic<bool> shutdownFlag{ false };
	alignas( kAllCoreCacheLine ) std::atomic<uint64_t> idleWorkerMask{ 0ull };
	alignas( kAllCoreCacheLine ) std::atomic<uint64_t> sleepingWorkerMask{ 0ull };

	std::unique_ptr<WorkerSlot[]> slots{};

	struct ScopedCallerQoS {
#if defined( __APPLE__ )
		qos_class_t prevQos = QOS_CLASS_UNSPECIFIED;
		int prevRelPrio = 0;
		bool promoted = false;
		ScopedCallerQoS() noexcept {
			// Never mutate QoS of stratified AllCoreTeam/Scheduler worker or I/O threads, nor
			// threads with an explicit non-default QoS class (e.g., UTILITY/BACKGROUND).
			if ( detail::managedWorkerThreadFlag() )
				return;
			if ( pthread_get_qos_class_np( pthread_self(), &prevQos, &prevRelPrio ) == 0 ) {
				if ( prevQos == QOS_CLASS_DEFAULT || prevQos == QOS_CLASS_UNSPECIFIED ) {
					if ( pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 ) == 0 )
						promoted = true;
				}
			}
		}
		~ScopedCallerQoS() noexcept {
			if ( promoted )
				(void)pthread_set_qos_class_self_np( prevQos, prevRelPrio );
		}
#endif
	};

	// Lock-free atomic sub-team lease: prefers lowest physical worker IDs (Super cores first!).
	// Never blocks waiting for busy workers -> mathematically deadlock-free under arbitrary
	// concurrency/nesting.
	uint64_t leaseWorkers( uint32_t wantBg, ExecutionTier tier ) noexcept {
		if ( wantBg == 0u )
			return 0ull;
		if ( tier == ExecutionTier::Auto )
			tier = defaultTier;
		const uint64_t eligible = tier == ExecutionTier::SuperCluster && superThreadCount < 64u
									  ? ( uint64_t( 1 ) << superThreadCount ) - 1u
									  : ~uint64_t( 0 );
		uint64_t idle = idleWorkerMask.load( std::memory_order_acquire );
		while ( const auto avail = idle & eligible ) {
			uint64_t grant = 0ull;
			const uint32_t availCount = uint32_t( std::popcount( avail ) );
			if ( availCount <= wantBg ) {
				grant = avail;
			} else {
				uint64_t rem = avail;
				for ( uint32_t k = 0u; k < wantBg; ++k ) {
					const uint64_t lowBit = rem & ( uint64_t( 0u ) - rem );
					grant |= lowBit;
					rem ^= lowBit;
				}
			}
			if ( idleWorkerMask.compare_exchange_weak( idle, idle & ~grant, std::memory_order_acq_rel,
													   std::memory_order_acquire ) )
				return grant;
		}
		return 0ull;
	}

	void releaseWorkers( uint64_t leasedMask ) noexcept {
		if ( leasedMask != 0ull )
			idleWorkerMask.fetch_or( leasedMask, std::memory_order_release );
	}

	// Single-atomic join protocol: 0 syscalls & 0 CAS retries when hot (single LSE fetch_sub!),
	// kernel futex park on preemption, and kJoinSleepingBit handshake guarantees zero stack UAF on DispatchRun!
	void waitForRun( DispatchRun& r ) const noexcept {
		uint32_t st = r.joinState.load( std::memory_order_acquire );
		if ( st == 0u )
			return;
		const uint64_t tStart = readHardwareCounter();
		for ( ;; ) {
			for ( uint32_t i = 0u; i < 32u; ++i ) {
				cpuPause();
				st = r.joinState.load( std::memory_order_acquire );
				if ( st == 0u )
					return;
			}
			if ( ( readHardwareCounter() - tStart ) >= joinSpinTicks )
				break;
		}
		while ( ( st & kJoinCountMask ) != 0u ) {
			if ( ( st & kJoinSleepingBit ) == 0u ) {
				if ( !r.joinState.compare_exchange_weak( st, st | kJoinSleepingBit, std::memory_order_acq_rel,
														 std::memory_order_acquire ) )
					continue;
				st |= kJoinSleepingBit;
			}
			detail::futexWait32( r.joinState, st );
			st = r.joinState.load( std::memory_order_acquire );
		}
		// If kJoinSleepingBit was set, wait until the last worker finishes futexWakeAll32 and stores 0.
		while ( st != 0u ) {
			std::this_thread::yield();
			st = r.joinState.load( std::memory_order_acquire );
		}
	}

	static void completeWorkerRun( DispatchRun* r ) noexcept {
		// Single hardware ARM64 LSE ldaddal instruction — zero CAS retry loops under 18-core join!
		const uint32_t prev = r->joinState.fetch_sub( 1u, std::memory_order_acq_rel );
		if ( prev == ( kJoinSleepingBit | 1u ) ) [[unlikely]] {
			// r->joinState is now exactly kJoinSleepingBit (non-zero), keeping r live on caller stack
			// until we finish futexWakeAll32 and release it by storing 0u below.
			detail::futexWakeAll32( r->joinState );
			r->joinState.store( 0u, std::memory_order_release );
		}
	}

	void workerLoop( uint32_t workerId ) noexcept {
		detail::managedWorkerThreadFlag() = true;
#if defined( __APPLE__ )
		// Stratify QoS to match Apple Silicon cluster topology so XNU never pins all
		// 18 threads onto the 6 Super cores (3x oversubscription):
		//   - Workers 1..superThreadCount-1 -> USER_INTERACTIVE (Super cluster)
		//   - Workers superThreadCount..totalThreads-1 -> USER_INITIATED (Performance clusters)
		(void)pthread_set_qos_class_self_np(
			workerId < superThreadCount ? QOS_CLASS_USER_INTERACTIVE : QOS_CLASS_USER_INITIATED, 0 );
#endif
		uint32_t seenGen = 0u;
		auto& slot = slots[workerId];
		for ( ;; ) {
			uint32_t gen = slot.gen.load( std::memory_order_acquire );
			if ( gen == seenGen ) {
				const uint64_t tStart = readHardwareCounter();
				for ( ;; ) {
					for ( uint32_t i = 0u; i < 32u; ++i ) {
						gen = slot.gen.load( std::memory_order_acquire );
						if ( gen != seenGen )
							break;
						cpuPause();
					}
					if ( gen != seenGen || ( readHardwareCounter() - tStart ) >= workerSpinTicks )
						break;
					if ( shutdownFlag.load( std::memory_order_relaxed ) )
						return;
				}
			}
			if ( gen == seenGen ) {
				if ( shutdownFlag.load( std::memory_order_acquire ) )
					return;
				// Per-worker ARM64 Dekker futex park via sleepingWorkerMask (0 hot-path slot re-reads!).
				const uint64_t selfBit = uint64_t( 1u ) << workerId;
				sleepingWorkerMask.fetch_or( selfBit, std::memory_order_relaxed );
				std::atomic_thread_fence( std::memory_order_seq_cst );
				gen = slot.gen.load( std::memory_order_acquire );
				while ( gen == seenGen && !shutdownFlag.load( std::memory_order_acquire ) ) {
					detail::futexWait32( slot.gen, seenGen );
					gen = slot.gen.load( std::memory_order_acquire );
				}
				sleepingWorkerMask.fetch_and( ~selfBit, std::memory_order_relaxed );
				if ( shutdownFlag.load( std::memory_order_acquire ) )
					return;
				if ( gen == seenGen )
					continue;
			}
			seenGen = gen;
			if ( shutdownFlag.load( std::memory_order_acquire ) )
				return;
			// Capture run metadata and clear slot.run strictly BEFORE self-releasing this worker's
			// bit into idleWorkerMask so a concurrent/nested caller can safely reuse this slot immediately.
			DispatchRun* const r = slot.run;
			const uint32_t localId = slot.localWorkerId;
			slot.run = nullptr;
			if ( !r ) {
				idleWorkerMask.fetch_or( uint64_t( 1u ) << workerId, std::memory_order_release );
				continue;
			}
			try {
				r->fn( r->ctx, localId, r->activeWorkers );
			} catch ( ... ) {
				if ( r->barrier )
					r->barrier->abort();
				if ( !r->failed.exchange( true, std::memory_order_acq_rel ) )
					r->error = std::current_exception();
			}
			// Immediate per-worker self-release (normal OR exception!):
			// Release THIS worker's bit BEFORE completeWorkerRun(r) so:
			//   1. Idle/concurrent/nested callers can lease this core immediately while straggler
			//      siblings are still executing inside the parent job.
			//   2. Because fetch_or(release) is sequenced-before completeWorkerRun(acq_rel) which
			//      synchronizes-with parent waitForRun(acquire), back-to-back waves are guaranteed
			//      to see 100% of workers already returned to idleWorkerMask.
			idleWorkerMask.fetch_or( uint64_t( 1u ) << workerId, std::memory_order_release );
			completeWorkerRun( r );
		}
	}

	template <class CallerStep>
	void executeLeased( uint64_t leasedMask, DispatchRun& run, CallerStep&& callerStep ) {
		const uint32_t leasedCount = uint32_t( std::popcount( leasedMask ) );
		const uint32_t active = 1u + leasedCount;
		run.activeWorkers = active;
		run.joinState.store( leasedCount, std::memory_order_relaxed );
		run.failed.store( false, std::memory_order_relaxed );
		run.error = nullptr;

		struct JoinGuard {
			AllCoreTeam& team;
			DispatchRun& r;
			uint64_t unlaunchedMask;
			bool launched = false;
			~JoinGuard() noexcept {
				if ( launched ) {
					if ( r.barrier && std::uncaught_exceptions() > 0 )
						r.barrier->abort();
					team.waitForRun( r );
				}
				// Launched workers self-release their own bits the instant their task ends;
				// NEVER double-release launched bits here! Only release unlaunched bits.
				if ( unlaunchedMask != 0ull )
					team.releaseWorkers( unlaunchedMask );
			}
		} guard{ *this, run, leasedMask, false };

		uint32_t localId = 1u;
		uint64_t m = leasedMask;
		while ( m != 0ull ) {
			const uint32_t physId = uint32_t( std::countr_zero( m ) );
			const uint64_t bit = uint64_t( 1u ) << physId;
			m &= m - 1ull;
			auto& slot = slots[physId];
			slot.run = &run;
			slot.localWorkerId = localId;
			guard.unlaunchedMask &= ~bit;
			guard.launched = true;
			slot.gen.store( slot.gen.load( std::memory_order_relaxed ) + 1u, std::memory_order_release );
			++localId;
		}
		// One ARM64 Dekker seq_cst fence + single L1-hot sleepingWorkerMask load (0 slot re-reads when hot!).
		std::atomic_thread_fence( std::memory_order_seq_cst );
		uint64_t wakeMask = sleepingWorkerMask.load( std::memory_order_relaxed ) & leasedMask;
		while ( wakeMask != 0ull ) {
			const uint32_t physId = uint32_t( std::countr_zero( wakeMask ) );
			wakeMask &= wakeMask - 1ull;
			detail::futexWakeOne32( slots[physId].gen );
		}

		std::exception_ptr callerErr{};
		try {
			callerStep( active );
		} catch ( ... ) {
			if ( run.barrier )
				run.barrier->abort();
			callerErr = std::current_exception();
		}

		waitForRun( run );
		guard.launched = false;

		if ( callerErr )
			std::rethrow_exception( callerErr );
		if ( run.failed.load( std::memory_order_acquire ) && run.error ) {
			std::exception_ptr err = std::exchange( run.error, nullptr );
			std::rethrow_exception( err );
		}
	}

public:
	AllCoreTeam() : AllCoreTeam( AllCoreRuntimeConfig{} ) {}

	explicit AllCoreTeam( const AllCoreRuntimeConfig& cfg ) {
		topo = cpuTopology();
		const uint32_t maxCap = std::clamp<uint32_t>( cfg.maxTeamThreads, 1u, kMaxMaskThreads );
		totalThreads = std::clamp<uint32_t>( topo.totalCores, 1u, maxCap );
		superThreadCount = std::clamp<uint32_t>( topo.superCores, 1u, totalThreads );
		// 200 us worker spin bridges consecutive sub-ms waves at < 1 us latency and 0% idle CPU when cold.
		workerSpinTicks = microsecondsToTicks( cfg.workerSpinUs );
		// 40 us caller join spin absorbs heterogeneous Super-vs-Perf skew with 0 syscalls, parks on preemption.
		joinSpinTicks = microsecondsToTicks( cfg.joinSpinUs );
		barrierSpinUs = cfg.barrierSpinUs;
		dynamicChunkDivisor = std::max<uint32_t>( cfg.dynamicChunkDivisorPerWorker, 1u );
		defaultTier = cfg.defaultExecutionTier;
		slots = std::make_unique<WorkerSlot[]>( totalThreads );
		uint64_t initMask = 0ull;
		for ( uint32_t id = 1u; id < totalThreads; ++id )
			initMask |= ( uint64_t( 1u ) << id );
		idleWorkerMask.store( initMask, std::memory_order_release );
		workers.reserve( totalThreads > 1u ? size_t( totalThreads - 1u ) : 0u );
		struct SpawnCleanupGuard {
			AllCoreTeam& team;
			bool committed = false;
			~SpawnCleanupGuard() noexcept {
				if ( committed )
					return;
				team.shutdownFlag.store( true, std::memory_order_release );
				for ( uint32_t id = 1u; id < team.totalThreads; ++id )
					team.slots[id].gen.fetch_add( 1u, std::memory_order_release );
				std::atomic_thread_fence( std::memory_order_seq_cst );
				for ( uint32_t id = 1u; id < team.totalThreads; ++id )
					detail::futexWakeAll32( team.slots[id].gen );
				for ( auto& t : team.workers ) {
					if ( t.joinable() )
						t.join();
				}
			}
		} spawnGuard{ *this, false };
		for ( uint32_t id = 1u; id < totalThreads; ++id )
			workers.emplace_back( [this, id] { workerLoop( id ); } );
		spawnGuard.committed = true;
	}

	~AllCoreTeam() {
		shutdownFlag.store( true, std::memory_order_release );
		for ( uint32_t id = 1u; id < totalThreads; ++id )
			slots[id].gen.fetch_add( 1u, std::memory_order_release );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		for ( uint32_t id = 1u; id < totalThreads; ++id )
			detail::futexWakeAll32( slots[id].gen );
		for ( auto& t : workers ) {
			if ( t.joinable() )
				t.join();
		}
	}

	AllCoreTeam( const AllCoreTeam& ) = delete;
	AllCoreTeam& operator=( const AllCoreTeam& ) = delete;

	const CpuTopology& topology() const noexcept { return topo; }
	uint32_t maxThreads() const noexcept { return totalThreads; }
	uint32_t superThreads() const noexcept { return superThreadCount; }
	uint32_t perfThreads() const noexcept { return totalThreads - superThreadCount; }
	uint32_t idleWorkers() const noexcept {
		return uint32_t( std::popcount( idleWorkerMask.load( std::memory_order_relaxed ) ) );
	}
	uint64_t barrierSpinUsValue() const noexcept { return barrierSpinUs; }
	uint32_t dynamicChunkDivisorPerWorker() const noexcept { return dynamicChunkDivisor; }
	ExecutionTier defaultExecutionTier() const noexcept { return defaultTier; }

	uint32_t resolveThreads( uint32_t requested, ExecutionTier tier = ExecutionTier::Auto ) const noexcept {
		const ExecutionTier effTier = ( tier == ExecutionTier::Auto ) ? defaultTier : tier;
		const uint32_t tierMax = ( effTier == ExecutionTier::SuperCluster ) ? superThreadCount : totalThreads;
		if ( requested > 0u )
			return std::clamp<uint32_t>( requested, 1u, tierMax );
		return tierMax;
	}

	// Execute `fn(workerId, actualActive)` synchronously across lock-free leased `actualActive in
	// [1..requested]`. `workerId` is ALWAYS dense 0-based `[0..actualActive-1]` with caller == 0. Concurrent
	// and nested callers lease disjoint idle workers in parallel (0 heap allocs, 0 deadlock).
	template <class Fn>
	uint32_t run( uint32_t requestedThreads, Fn&& fn, ExecutionTier tier = ExecutionTier::Auto ) {
		const uint32_t num = std::clamp<uint32_t>( requestedThreads, 1u, totalThreads );
		if ( num <= 1u ) {
			fn( 0u, 1u );
			return 1u;
		}
		ScopedCallerQoS qosGuard;
		const uint64_t leasedMask = leaseWorkers( num - 1u, tier );
		if ( leasedMask == 0ull ) {
			fn( 0u, 1u );
			return 1u;
		}

		using Decayed = std::remove_reference_t<Fn>;
		DispatchRun dispatch{};
		dispatch.fn = []( void* ctx, uint32_t id, uint32_t n ) { ( *static_cast<Decayed*>( ctx ) )( id, n ); };
		dispatch.ctx = const_cast<void*>( static_cast<const void*>( std::addressof( fn ) ) );
		dispatch.barrier = nullptr;

		executeLeased( leasedMask, dispatch, [&]( uint32_t active ) { fn( 0u, active ); } );
		return dispatch.activeWorkers;
	}

	template <class Fn> void runFlexible( uint32_t requestedThreads, Fn&& fn ) {
		run( requestedThreads, std::forward<Fn>( fn ) );
	}

	// A successful barriered dispatch returns its grant, including the caller.
	// Acquires exact granted worker count `actualActive` FIRST, sizes `FutexBarrier` to `actualActive`
	// BEFORE waking any worker, invokes `fn(workerId, actualActive, barrier)`, and automatically calls
	// `barrier.abort()` if ANY worker or caller throws — making pre-sized barrier mismatches and
	// exception hangs structurally impossible!
	template <class Fn>
	uint32_t runWithBarrier( uint32_t requestedThreads, Fn&& fn, uint64_t spinUsOverride = 0ull,
							 ExecutionTier tier = ExecutionTier::Auto ) {
		const uint64_t effSpinUs = spinUsOverride > 0ull ? spinUsOverride : barrierSpinUs;
		const uint32_t num = std::clamp<uint32_t>( requestedThreads, 1u, totalThreads );
		if ( num <= 1u ) {
			FutexBarrier barrier( 1u, effSpinUs );
			fn( 0u, 1u, barrier );
			return 1u;
		}
		ScopedCallerQoS qosGuard;
		const uint64_t leasedMask = leaseWorkers( num - 1u, tier );
		if ( leasedMask == 0ull ) {
			FutexBarrier barrier( 1u, effSpinUs );
			fn( 0u, 1u, barrier );
			return 1u;
		}

		const uint32_t active = 1u + uint32_t( std::popcount( leasedMask ) );
		FutexBarrier barrier( active, effSpinUs );

		using Decayed = std::remove_reference_t<Fn>;
		struct BarrierCtx {
			Decayed* fn;
			FutexBarrier* barrier;
		} bctx{ std::addressof( fn ), &barrier };

		DispatchRun dispatch{};
		dispatch.fn = []( void* raw, uint32_t id, uint32_t n ) {
			auto* c = static_cast<BarrierCtx*>( raw );
			( *( c->fn ) )( id, n, *( c->barrier ) );
		};
		dispatch.ctx = &bctx;
		dispatch.barrier = &barrier;

		executeLeased( leasedMask, dispatch,
					   [&]( uint32_t actualActive ) { fn( 0u, actualActive, barrier ); } );
		return active;
	}

	// Heterogeneous guided dynamic chunk stealing over [0, count):
	// Faster Super cores automatically process ~1.4x more chunks than Performance cores
	// with zero straggler tail and zero heap allocations.
	// Report the actual grant, including the caller. Empty ranges have no participants.
	template <class Fn>
	uint32_t parallelForRangesDynamic( size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0u,
									   ExecutionTier tier = ExecutionTier::Auto ) {
		if ( count == 0u )
			return 0u;
		const size_t floorChunk = std::max<size_t>( 1u, minChunk );
		const uint32_t target = resolveThreads( maxThreads, tier );
		const size_t maxUseful = ( count + floorChunk - 1u ) / floorChunk;
		const uint32_t nw = uint32_t( std::min<size_t>( size_t( target ), std::max<size_t>( 1u, maxUseful ) ) );
		if ( nw <= 1u ) {
			fn( size_t( 0u ), count, 0u );
			return 1u;
		}
		alignas( kAllCoreCacheLine ) std::atomic<size_t> nextIdx{ 0u };
		alignas( kAllCoreCacheLine ) std::atomic<bool> failed{ false };
		return run(
			nw,
			[&]( uint32_t workerId, uint32_t active ) {
				const size_t divisor = size_t( active ) * size_t( dynamicChunkDivisor );
				for ( ;; ) {
					if ( failed.load( std::memory_order_relaxed ) )
						return;
					const size_t cur = nextIdx.load( std::memory_order_relaxed );
					if ( cur >= count )
						break;
					const size_t rem = count - cur;
					const size_t chunk = std::max<size_t>( floorChunk, rem / divisor );
					const size_t start = nextIdx.fetch_add( chunk, std::memory_order_relaxed );
					if ( start >= count )
						break;
					const size_t end = ( count - start > chunk ) ? ( start + chunk ) : count;
					try {
						fn( start, end, workerId );
					} catch ( ... ) {
						failed.store( true, std::memory_order_relaxed );
						throw;
					}
				}
			},
			tier );
	}

	template <class Fn>
	uint32_t parallelForDynamic( size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0u,
								 ExecutionTier tier = ExecutionTier::Auto ) {
		return parallelForRangesDynamic(
			count, minChunk,
			[&]( size_t start, size_t end, uint32_t ) {
				for ( size_t i = start; i < end; ++i )
					fn( i );
			},
			maxThreads, tier );
	}

	// Dynamic task stealing over fixed logical tasks 0..numTasks-1.
	// When each task `t` writes only to its own disjoint output slot, results are
	// 100% bitwise identical across 1T..18T while perfectly balancing Super + Perf cores!
	template <class Fn>
	void parallelForDeterministic( size_t numTasks, Fn&& fn, uint32_t maxThreads = 0u,
								   ExecutionTier tier = ExecutionTier::Auto ) {
		if ( numTasks == 0u )
			return;
		const uint32_t target = resolveThreads( maxThreads, tier );
		const uint32_t nw = uint32_t( std::min<size_t>( size_t( target ), numTasks ) );
		if ( nw <= 1u ) {
			for ( size_t t = 0u; t < numTasks; ++t )
				fn( t );
			return;
		}
		alignas( kAllCoreCacheLine ) std::atomic<size_t> nextTask{ 0u };
		alignas( kAllCoreCacheLine ) std::atomic<bool> failed{ false };
		run(
			nw,
			[&]( uint32_t, uint32_t ) {
				for ( ;; ) {
					if ( failed.load( std::memory_order_relaxed ) )
						return;
					const size_t t = nextTask.fetch_add( 1u, std::memory_order_relaxed );
					if ( t >= numTasks )
						break;
					try {
						fn( t );
					} catch ( ... ) {
						failed.store( true, std::memory_order_relaxed );
						throw;
					}
				}
			},
			tier );
	}

	// Return the shared grant for all waves, or zero if all are empty.
	// Execute `numWaves` barrier-separated waves inside ONE worker launch using
	// ping-pong atomic task cursors + abort-safe `runWithBarrier` (0 heap allocs!).
	// Invokes `fn(waveIdx, taskIdx, workerId)` for every `taskIdx in [0, waveTaskCounts[w])`.
	template <class Fn>
	uint32_t dispatchWaves( uint32_t numWaves, const uint32_t* waveTaskCounts, Fn&& fn,
							uint32_t maxThreads = 0u, ExecutionTier tier = ExecutionTier::Auto ) {
		if ( numWaves == 0u || !waveTaskCounts )
			return 0u;
		uint32_t maxWaveTasks = 0u;
		uint32_t lastNonEmptyWave = 0u;
		for ( uint32_t w = 0u; w < numWaves; ++w ) {
			if ( waveTaskCounts[w] > 0u ) {
				maxWaveTasks = std::max( maxWaveTasks, waveTaskCounts[w] );
				lastNonEmptyWave = w;
			}
		}
		if ( maxWaveTasks == 0u )
			return 0u;
		const uint32_t target = resolveThreads( maxThreads, tier );
		const uint32_t nw = std::min( target, maxWaveTasks );
		if ( nw <= 1u ) {
			for ( uint32_t w = 0u; w < numWaves; ++w ) {
				const uint32_t n = waveTaskCounts[w];
				for ( uint32_t t = 0u; t < n; ++t )
					fn( w, t, 0u );
			}
			return 1u;
		}
		struct alignas( kAllCoreCacheLine ) AlignedCursor {
			std::atomic<uint32_t> val{ 0u };
		};
		AlignedCursor cursors[2]{};
		return runWithBarrier(
			nw,
			[&]( uint32_t workerId, uint32_t active, FutexBarrier& barrier ) {
				uint32_t localEpoch = 0u;
				uint32_t slot = 0u;
				for ( uint32_t w = 0u; w < numWaves; ++w ) {
					const uint32_t n = waveTaskCounts[w];
					if ( n == 0u )
						continue;
					const uint32_t nextSlot = slot ^ 1u;
					if ( workerId == 0u )
						cursors[nextSlot].val.store( 0u, std::memory_order_relaxed );
					if ( !barrier.isAborted() ) {
						for ( ;; ) {
							const uint32_t t = cursors[slot].val.fetch_add( 1u, std::memory_order_relaxed );
							if ( t >= n || barrier.isAborted() )
								break;
							fn( w, t, workerId );
						}
					}
					if ( active > 1u && w < lastNonEmptyWave ) {
						if ( !barrier.wait( localEpoch ) )
							return;
					}
					slot = nextSlot;
				}
			},
			0ull, tier );
	}
};

inline AllCoreTeam& allCoreTeam( const AllCoreRuntimeConfig* startup = nullptr ) {
	return startupService<AllCoreTeam>( startup );
}

} // namespace engine::core
