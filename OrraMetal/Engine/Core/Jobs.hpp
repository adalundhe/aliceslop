#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <new>
#include <span>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::jobs {
inline constexpr size_t cacheLine = 128; // Apple Silicon L1/L2 cache line size
inline constexpr int kExternalWorker = -1;
inline constexpr uint32_t kMaxWaveSlotWorkers = 4095u;

// Config-file base defaults for Jobs::Scheduler worker pool, work-stealing deques,
// injector ring, and futex spin parameters. External users can override any capacity
// upward via Engine/Config/Core/jobs_config.json or partial ConfigRegistry overlays.
struct JobsConfig {
	bool operator==( const JobsConfig& ) const = default;
	uint32_t defaultThreadCount = 0u; // 0 = auto-detect all physical hardware cores
	uint32_t maxWorkerThreads = 254u;
	uint32_t localDequeCapacity = 1024u;
	uint32_t injectorQueueCapacity = 4096u;
	uint64_t workerSpinUs = 200ull;
	uint64_t waitSpinUs = 50ull;
	uint64_t workerWaitTimeoutUs = 100ull;
	uint32_t superClusterSliceMultiplier = 6u;
	uint32_t maxNestedParallelForDepth = 8u;

	[[nodiscard]] static engine::core::ConfigResult<JobsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		JobsConfig cfg{};
		cfg.defaultThreadCount = r.requireUintAtLeast( "default_thread_count", 0u, kMaxWaveSlotWorkers );
		cfg.maxWorkerThreads = r.requireUintAtLeast( "max_worker_threads", 1u, kMaxWaveSlotWorkers );
		cfg.localDequeCapacity = r.requirePowerOfTwoUint( "local_deque_capacity", 16u );
		cfg.injectorQueueCapacity = r.requirePowerOfTwoUint( "injector_queue_capacity", 16u );
		cfg.workerSpinUs = static_cast<uint64_t>( r.requireInt64AtLeast( "worker_spin_us", 0 ) );
		cfg.waitSpinUs = static_cast<uint64_t>( r.requireInt64AtLeast( "wait_spin_us", 0 ) );
		cfg.workerWaitTimeoutUs = static_cast<uint64_t>( r.requireInt64AtLeast( "worker_wait_timeout_us", 1 ) );
		cfg.superClusterSliceMultiplier = r.requireUintAtLeast( "super_cluster_slice_multiplier", 1u );
		if ( obj.contains( "max_nested_parallel_for_depth" ) )
			cfg.maxNestedParallelForDepth = r.requireUintAtLeast( "max_nested_parallel_for_depth", 1u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<JobsConfig>( std::move( st ).error() );
		return engine::core::configOk<JobsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const JobsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<JobsConfig>( "Core/Jobs" );
	}
};

class Scheduler;
namespace detail {
inline const JobsConfig& sharedJobSettings() {
	return core::startupSettings<Scheduler, JobsConfig>( nullptr );
}
// Raw barrier clients share the same parent depth as jobs::parallelForNested.
inline thread_local unsigned depth = 0;
inline bool nestedLimitReached() {
	return depth != 0 && depth >= sharedJobSettings().maxNestedParallelForDepth;
}
// Standalone schedulers carry their own cap and locality policy. A free
// synchronous call borrows the process profile without starting another pool.
struct WavePolicy {
	// Zero means resolve from the registered process profile on the first
	// non-empty request, so cancellation cannot seal a default at startup.
	uint32_t workers{}, slicesPerWorker{};
	static WavePolicy process() {
		const auto& cfg = sharedJobSettings();
		return { cfg.defaultThreadCount ? std::min( cfg.maxWorkerThreads, cfg.defaultThreadCount )
										: cfg.maxWorkerThreads,
				 cfg.superClusterSliceMultiplier };
	}
};
inline uint32_t parallelLimit( size_t slices, core::ExecutionTier tier, WavePolicy policy = {} ) {
	if ( !slices )
		return 0u;
	if ( !policy.workers )
		policy = WavePolicy::process();
	auto& team = core::allCoreTeam();
	if ( tier == core::ExecutionTier::Auto )
		tier = team.defaultExecutionTier();
	const uint32_t limit = std::clamp( policy.workers, 1u, team.maxThreads() );
	const uint32_t superMax = std::min( team.superThreads(), limit );
	const bool clustered =
		tier == core::ExecutionTier::SuperCluster ||
		( tier == core::ExecutionTier::Auto && slices <= size_t( superMax ) * policy.slicesPerWorker );
	return clustered ? superMax : limit;
}
} // namespace detail

// Select a request. Only run() knows how many participants it can grant.
inline uint32_t parallelWorkers( size_t slices, core::ExecutionTier tier = core::ExecutionTier::Auto ) {
	return uint32_t( std::min<size_t>( slices, detail::parallelLimit( slices, tier ) ) );
}

// Low-level consumers with an explicit worker limit still share the process
// profile. Zero requests the tier default. This is a ceiling, never a grant.
inline uint32_t workerCeiling( uint32_t requested = 0u, core::ExecutionTier tier = core::ExecutionTier::Auto ) {
	if ( requested == 1u || detail::nestedLimitReached() )
		return 1u;
	const auto available = core::allCoreTeam().resolveThreads( requested, tier );
	return parallelWorkers( available, core::ExecutionTier::AllCores );
}

// Barriered work must amortize the slowest participant at each join.
// In automatic mode keep the same slices-per-worker budget past the
// fast cluster, growing the team gradually as the wave gets wider.
inline uint32_t barrierWorkers( size_t slices ) {
	if ( !slices )
		return 0u;
	const auto& team = core::allCoreTeam();
	const auto slots = parallelWorkers( slices );
	if ( slots <= team.superThreads() || team.defaultExecutionTier() != core::ExecutionTier::Auto )
		return slots;
	const size_t perWorker = std::max( 1u, detail::sharedJobSettings().superClusterSliceMultiplier );
	return uint32_t( std::clamp<size_t>( 1u + ( slices - 1u ) / perWorker, team.superThreads(), slots ) );
}

// A stop source owns one scope. The token borrows it for the duration of a
// synchronous join and may be shared with nested calls in that scope.
class StopToken {
	const std::atomic<bool>* flag = nullptr;
	friend class StopSource;
	explicit StopToken( const std::atomic<bool>& f ) noexcept : flag( &f ) {}

public:
	StopToken() = default;
	bool active() const noexcept { return flag != nullptr; }
	bool stopped() const noexcept { return flag && flag->load( std::memory_order_acquire ); }
};

class StopSource {
	alignas( cacheLine ) std::atomic<bool> flag{ false };

public:
	StopToken token() const& noexcept { return StopToken( flag ); }
	StopToken token() const&& = delete;
	void requestStop() noexcept { flag.store( true, std::memory_order_release ); }
};

struct Counter;

namespace detail {
inline thread_local int tlWorkerIndex = kExternalWorker;
inline thread_local int tlBgIndex = -1;
inline thread_local bool tlIsIoWorker = false;
inline thread_local const void* tlScheduler = nullptr;

struct Scope {
	const unsigned previous;
	explicit Scope( unsigned parent = depth ) noexcept : previous( depth ) { depth = parent + 1; }
	~Scope() noexcept { depth = previous; }
};

struct CallerWorkerGuard {
	int prev;
	explicit CallerWorkerGuard( size_t workerLimit = 0u ) noexcept : prev( tlWorkerIndex ) {
		if ( prev == kExternalWorker || prev < 0 || ( workerLimit > 0u && size_t( prev ) >= workerLimit ) )
			tlWorkerIndex = 0;
	}
	~CallerWorkerGuard() noexcept { tlWorkerIndex = prev; }
};

struct HardwareTopology {
	size_t totalThreads = 1;
	size_t superCores = 1;
};

inline HardwareTopology queryTopology() noexcept {
	const auto& ct = core::cpuTopology();
	const size_t total = std::clamp<size_t>( ct.totalCores, 1, kMaxWaveSlotWorkers );
	const size_t superCount = std::clamp<size_t>( ct.superCores, 1, total );
	return HardwareTopology{ total, superCount };
}

inline uint64_t readCycleCounter() noexcept {
	return core::readHardwareCounter();
}

inline uint64_t counterFrequencyHz() noexcept {
	return core::hardwareCounterFreqHz();
}

inline void cpuPause() noexcept {
	core::cpuPause();
}

inline void applyWorkerQoS( bool superCluster ) noexcept {
#if defined( __APPLE__ )
	(void)pthread_set_qos_class_self_np( superCluster ? QOS_CLASS_USER_INTERACTIVE : QOS_CLASS_USER_INITIATED,
										 0 );
#else
	(void)superCluster;
#endif
}

inline void applyIOQoS() noexcept {
#if defined( __APPLE__ )
	(void)pthread_set_qos_class_self_np( QOS_CLASS_UTILITY, 0 );
#endif
}

// ============================================================================
// Fixed 64-Byte Inline SmallTask (56 B SBO + Cold Heap Fallback)
// ============================================================================
class SmallTask {
	static constexpr size_t kInlineBytes = 56;
	static constexpr size_t kInlineAlign = alignof( void* );
	struct Ops {
		void ( *invokeAndDestroy )( void* storage );
		void ( *moveAndDestroy )( void* dst, void* src ) noexcept;
		void ( *destroy )( void* storage ) noexcept;
	};

	alignas( kInlineAlign ) std::byte storage[kInlineBytes]{};
	const Ops* ops = nullptr;

	template <class Fn> static const Ops* inlineOps() noexcept {
		static constexpr Ops kOps{
			[]( void* p ) {
				auto* fn = std::launder( static_cast<Fn*>( p ) );
				struct Guard {
					Fn* target;
					~Guard() noexcept { target->~Fn(); }
				} guard{ fn };
				( *fn )();
			},
			[]( void* dst, void* src ) noexcept {
				auto* fn = std::launder( static_cast<Fn*>( src ) );
				::new ( dst ) Fn( std::move( *fn ) );
				fn->~Fn();
			},
			[]( void* p ) noexcept { std::launder( static_cast<Fn*>( p ) )->~Fn(); },
		};
		return &kOps;
	}

	template <class Fn> static const Ops* heapOps() noexcept {
		static constexpr Ops kOps{
			[]( void* p ) {
				Fn* ptr = nullptr;
				std::memcpy( &ptr, p, sizeof( ptr ) );
				struct Guard {
					Fn* target;
					~Guard() noexcept { delete target; }
				} guard{ ptr };
				( *ptr )();
			},
			[]( void* dst, void* src ) noexcept {
				std::memcpy( dst, src, sizeof( Fn* ) );
				Fn* nullPtr = nullptr;
				std::memcpy( src, &nullPtr, sizeof( Fn* ) );
			},
			[]( void* p ) noexcept {
				Fn* ptr = nullptr;
				std::memcpy( &ptr, p, sizeof( ptr ) );
				delete ptr;
			},
		};
		return &kOps;
	}

public:
	SmallTask() noexcept = default;

	template <class Fn>
		requires( !std::is_same_v<std::remove_cvref_t<Fn>, SmallTask> && std::invocable<std::decay_t<Fn>&> )
	explicit SmallTask( Fn&& fn ) {
		using F = std::decay_t<Fn>;
		if constexpr ( sizeof( F ) <= kInlineBytes && alignof( F ) <= kInlineAlign &&
					   std::is_nothrow_move_constructible_v<F> ) {
			::new ( static_cast<void*>( storage ) ) F( std::forward<Fn>( fn ) );
			ops = inlineOps<F>();
		} else {
			F* ptr = new F( std::forward<Fn>( fn ) );
			std::memcpy( storage, &ptr, sizeof( ptr ) );
			ops = heapOps<F>();
		}
	}

	SmallTask( const SmallTask& ) = delete;
	SmallTask& operator=( const SmallTask& ) = delete;

	SmallTask( SmallTask&& other ) noexcept : ops( other.ops ) {
		if ( ops ) {
			ops->moveAndDestroy( storage, other.storage );
			other.ops = nullptr;
		}
	}

	SmallTask& operator=( SmallTask&& other ) noexcept {
		if ( this != &other ) {
			reset();
			ops = other.ops;
			if ( ops ) {
				ops->moveAndDestroy( storage, other.storage );
				other.ops = nullptr;
			}
		}
		return *this;
	}

	~SmallTask() { reset(); }

	void reset() noexcept {
		if ( ops ) {
			ops->destroy( storage );
			ops = nullptr;
		}
	}

	explicit operator bool() const noexcept { return ops != nullptr; }

	void operator()() {
		const Ops* fnOps = ops;
		if ( !fnOps )
			return;
		ops = nullptr;
		fnOps->invokeAndDestroy( storage );
	}
};
static_assert( sizeof( SmallTask ) == 64 );

struct TaskNode {
	SmallTask task;
	uint32_t slabIdx = UINT32_MAX;

	explicit TaskNode( SmallTask&& t, uint32_t idx = UINT32_MAX ) noexcept
		: task( std::move( t ) ), slabIdx( idx ) {}
};

struct ContinuationNode {
	SmallTask task;
	ContinuationNode* next = nullptr;
	uint32_t slabIdx = UINT32_MAX;
	bool runInline = false;

	explicit ContinuationNode( SmallTask&& t, bool inlineRun, uint32_t idx = UINT32_MAX ) noexcept
		: task( std::move( t ) ), next( nullptr ), slabIdx( idx ), runInline( inlineRun ) {}
};

// Lock-free ABA-safe tagged-index object slab (zero heap allocations on hot path;
// clean heap overflow fallback if concurrently exhausted).
template <class T, uint32_t kCapacity> class FixedObjectSlab {
	static_assert( kCapacity > 0 && kCapacity < 0xFFFFu );
	static constexpr uint64_t kIndexMask = 0xFFFFull;
	static constexpr uint64_t kEmptyIndex = 0xFFFFull;
	static constexpr uint64_t kTagStep = 1ull << 16;

	// Separate parallel nextFree[] array avoids 124 B/slot alignment padding on 128 B-aligned T
	// while remaining 100% lock-free & race-free across concurrent Treiber-stack poppers!
	struct alignas( T ) SlotStorage {
		std::byte bytes[sizeof( T )];
	};

	std::array<SlotStorage, kCapacity> slots{};
	std::array<std::atomic<uint32_t>, kCapacity> nextFree{};
	alignas( cacheLine ) std::atomic<uint64_t> freeHead{ kEmptyIndex };

	void pushFreeSlot( uint32_t slabIdx ) noexcept {
		uint64_t head = freeHead.load( std::memory_order_acquire );
		for ( ;; ) {
			nextFree[slabIdx].store( uint32_t( head & kIndexMask ), std::memory_order_relaxed );
			const uint64_t nextHead = ( ( head + kTagStep ) & ~kIndexMask ) | uint64_t( slabIdx );
			if ( freeHead.compare_exchange_weak( head, nextHead, std::memory_order_acq_rel,
												 std::memory_order_acquire ) )
				return;
		}
	}

public:
	FixedObjectSlab() noexcept {
		for ( uint32_t i = 0; i + 1 < kCapacity; ++i )
			nextFree[i].store( i + 1, std::memory_order_relaxed );
		nextFree[kCapacity - 1].store( uint32_t( kEmptyIndex ), std::memory_order_relaxed );
		freeHead.store( 0ull, std::memory_order_release );
	}

	FixedObjectSlab( const FixedObjectSlab& ) = delete;
	FixedObjectSlab& operator=( const FixedObjectSlab& ) = delete;

	template <class... Args> std::pair<T*, uint32_t> acquire( Args&&... args ) {
		uint64_t head = freeHead.load( std::memory_order_acquire );
		for ( ;; ) {
			const uint32_t idx = uint32_t( head & kIndexMask );
			if ( idx == uint32_t( kEmptyIndex ) ) {
				T* fallback = new T( std::forward<Args>( args )... );
				return { fallback, UINT32_MAX };
			}
			const uint32_t next = nextFree[idx].load( std::memory_order_relaxed );
			const uint64_t nextHead = ( ( head + kTagStep ) & ~kIndexMask ) | uint64_t( next );
			if ( freeHead.compare_exchange_weak( head, nextHead, std::memory_order_acq_rel,
												 std::memory_order_acquire ) ) {
				try {
					T* obj =
						::new ( static_cast<void*>( slots[idx].bytes ) ) T( std::forward<Args>( args )... );
					return { obj, idx };
				} catch ( ... ) {
					pushFreeSlot( idx );
					throw;
				}
			}
		}
	}

	void release( T* ptr, uint32_t slabIdx ) noexcept {
		if ( slabIdx == UINT32_MAX ) {
			delete ptr;
			return;
		}
		ptr->~T();
		pushFreeSlot( slabIdx );
	}
};

inline void releaseCounter( Counter* c ) noexcept;
inline void releaseContinuation( ContinuationNode* n ) noexcept;
} // namespace detail

// Intrusively reference-counted atomic DAG synchronization counter backed by
// pre-allocated lock-free slab storage (zero per-submit make_shared, zero mutexes).
struct alignas( cacheLine ) Counter {
	static constexpr uintptr_t kClosed = 1u;

	alignas( cacheLine ) std::atomic<uint32_t> remaining{ 0 };
	std::atomic<uint32_t> refCount{ 1 };
	std::atomic<uint32_t> waiters{ 0 };
	uint32_t slabIdx = UINT32_MAX;
	std::atomic<uintptr_t> contHead{ 0 };
	std::atomic<bool> hasError{ false };
	std::exception_ptr error{};
#if !ORRA_HAS_DARWIN_FUTEX
	std::mutex waitMutex;
	std::condition_variable waitCv;
#endif

	explicit Counter( uint32_t initialRemaining = 0, uint32_t idx = UINT32_MAX ) noexcept
		: remaining( initialRemaining ), refCount( 1 ), waiters( 0 ), slabIdx( idx ),
		  contHead( initialRemaining == 0 ? kClosed : 0u ), hasError( false ), error{} {}

	~Counter() {
		const uintptr_t list = contHead.exchange( kClosed, std::memory_order_acq_rel );
		if ( list != 0u && list != kClosed ) {
			auto* cur = reinterpret_cast<detail::ContinuationNode*>( list );
			while ( cur ) {
				auto* next = cur->next;
				detail::releaseContinuation( cur );
				cur = next;
			}
		}
	}

	Counter( const Counter& ) = delete;
	Counter& operator=( const Counter& ) = delete;

	bool done() const noexcept { return remaining.load( std::memory_order_acquire ) == 0; }
};

namespace detail {
struct JobSlabs {
	FixedObjectSlab<Counter, 2048> counters;
	FixedObjectSlab<TaskNode, 4096> tasks;
	FixedObjectSlab<ContinuationNode, 2048> continuations;
};

// Immortal BSS-backed slab storage: zero heap allocation on init and immune to
// static teardown ordering if any JobHandle outlives a Scheduler.
inline JobSlabs& globalSlabs() noexcept {
	alignas( JobSlabs ) static std::byte storage[sizeof( JobSlabs )];
	static JobSlabs* const ptr = ::new ( static_cast<void*>( storage ) ) JobSlabs();
	return *ptr;
}

inline Counter* acquireCounter( uint32_t initialRemaining ) {
	auto [c, idx] = globalSlabs().counters.acquire( initialRemaining, UINT32_MAX );
	c->slabIdx = idx;
	return c;
}

inline void releaseCounter( Counter* c ) noexcept {
	globalSlabs().counters.release( c, c->slabIdx );
}

inline TaskNode* acquireTaskNode( SmallTask&& t ) {
	auto [node, idx] = globalSlabs().tasks.acquire( std::move( t ), UINT32_MAX );
	node->slabIdx = idx;
	return node;
}

inline void releaseTaskNode( TaskNode* node ) noexcept {
	globalSlabs().tasks.release( node, node->slabIdx );
}

inline ContinuationNode* acquireContinuation( SmallTask&& t, bool runInline ) {
	auto [node, idx] = globalSlabs().continuations.acquire( std::move( t ), runInline, UINT32_MAX );
	node->slabIdx = idx;
	return node;
}

inline void releaseContinuation( ContinuationNode* node ) noexcept {
	globalSlabs().continuations.release( node, node->slabIdx );
}

// ============================================================================
// Lock-Free Chase-Lev Work-Stealing Deque (Le et al., PPoPP 2013 ARM64)
// Runtime power-of-two capacity configured once at Scheduler init (0 hot allocs).
// ============================================================================
class ChaseLevDeque {
	size_t capacity = 0;
	size_t mask = 0;

	alignas( cacheLine ) std::atomic<int64_t> top{ 0 };
	alignas( cacheLine ) std::atomic<int64_t> bottom{ 0 };
	alignas( cacheLine ) std::unique_ptr<std::atomic<TaskNode*>[]> buffer{};

public:
	ChaseLevDeque() noexcept = default;
	ChaseLevDeque( const ChaseLevDeque& ) = delete;
	ChaseLevDeque& operator=( const ChaseLevDeque& ) = delete;

	void init( size_t cap ) {
		if ( cap < 2u || ( cap & ( cap - 1u ) ) != 0u )
			throw std::invalid_argument( "ChaseLevDeque capacity must be a power of two >= 2" );
		capacity = cap;
		mask = cap - 1u;
		buffer = std::make_unique<std::atomic<TaskNode*>[]>( cap );
		for ( size_t i = 0; i < cap; ++i )
			buffer[i].store( nullptr, std::memory_order_relaxed );
	}

	size_t capacitySlots() const noexcept { return capacity; }

	bool push( TaskNode* node ) noexcept {
		const int64_t b = bottom.load( std::memory_order_relaxed );
		const int64_t t = top.load( std::memory_order_acquire );
		if ( b - t >= int64_t( capacity ) )
			return false;
		buffer[size_t( b ) & mask].store( node, std::memory_order_relaxed );
		// Direct release store (ARM64 stlr) publishes buffer[] + TaskNode writes under C++20 P0982R1.
		bottom.store( b + 1, std::memory_order_release );
		return true;
	}

	TaskNode* pop() noexcept {
		const int64_t b = bottom.load( std::memory_order_relaxed ) - 1;
		// Release store preserves C++20 P0982R1 synchronization for any thief reading this decremented bottom.
		bottom.store( b, std::memory_order_release );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		int64_t t = top.load( std::memory_order_relaxed );
		if ( t <= b ) {
			TaskNode* node = buffer[size_t( b ) & mask].load( std::memory_order_relaxed );
			if ( t == b ) {
				if ( !top.compare_exchange_strong( t, t + 1, std::memory_order_seq_cst,
												   std::memory_order_relaxed ) )
					node = nullptr;
				bottom.store( b + 1, std::memory_order_relaxed );
			}
			return node;
		}
		bottom.store( b + 1, std::memory_order_relaxed );
		return nullptr;
	}

	TaskNode* steal() noexcept {
		int64_t t = top.load( std::memory_order_acquire );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		const int64_t b = bottom.load( std::memory_order_acquire );
		if ( t >= b )
			return nullptr;
		TaskNode* node = buffer[size_t( t ) & mask].load( std::memory_order_relaxed );
		if ( !top.compare_exchange_strong( t, t + 1, std::memory_order_seq_cst, std::memory_order_relaxed ) )
			return nullptr;
		return node;
	}
};

// ============================================================================
// Lock-Free Bounded MPMC Injector Ring (Vyukov) for External Submissions
// Runtime power-of-two capacity configured once at Scheduler init (0 hot allocs).
// ============================================================================
class InjectorQueue {
	size_t capacity = 4096;
	size_t mask = 4095;

	struct Cell {
		std::atomic<size_t> seq{ 0 };
		TaskNode* data = nullptr;
	};

	std::unique_ptr<Cell[]> cells;
	alignas( cacheLine ) std::atomic<size_t> enqueuePos{ 0 };
	alignas( cacheLine ) std::atomic<size_t> dequeuePos{ 0 };

public:
	explicit InjectorQueue( size_t cap = 4096 ) : capacity( cap ), mask( cap - 1u ) {
		if ( cap < 2u || ( cap & ( cap - 1u ) ) != 0u )
			throw std::invalid_argument( "InjectorQueue capacity must be a power of two >= 2" );
		cells = std::make_unique<Cell[]>( capacity );
		for ( size_t i = 0; i < capacity; ++i )
			cells[i].seq.store( i, std::memory_order_relaxed );
	}
	InjectorQueue( const InjectorQueue& ) = delete;
	InjectorQueue& operator=( const InjectorQueue& ) = delete;

	size_t capacitySlots() const noexcept { return capacity; }

	bool tryPush( TaskNode* node ) noexcept {
		size_t pos = enqueuePos.load( std::memory_order_relaxed );
		for ( ;; ) {
			Cell& cell = cells[pos & mask];
			const size_t seq = cell.seq.load( std::memory_order_acquire );
			const intptr_t diff = intptr_t( seq ) - intptr_t( pos );
			if ( diff == 0 ) {
				if ( enqueuePos.compare_exchange_weak( pos, pos + 1, std::memory_order_relaxed ) ) {
					cell.data = node;
					cell.seq.store( pos + 1, std::memory_order_release );
					return true;
				}
			} else if ( diff < 0 ) {
				return false;
			} else {
				pos = enqueuePos.load( std::memory_order_relaxed );
			}
		}
	}

	TaskNode* tryPop() noexcept {
		size_t pos = dequeuePos.load( std::memory_order_relaxed );
		for ( ;; ) {
			Cell& cell = cells[pos & mask];
			const size_t seq = cell.seq.load( std::memory_order_acquire );
			const intptr_t diff = intptr_t( seq ) - intptr_t( pos + 1 );
			if ( diff == 0 ) {
				if ( dequeuePos.compare_exchange_weak( pos, pos + 1, std::memory_order_relaxed ) ) {
					TaskNode* node = cell.data;
					cell.seq.store( pos + mask + 1, std::memory_order_release );
					return node;
				}
			} else if ( diff < 0 ) {
				return nullptr;
			} else {
				pos = dequeuePos.load( std::memory_order_relaxed );
			}
		}
	}
};

// Per-worker cache-line isolated Darwin futex parking slot (zero lost wakeups).
struct alignas( cacheLine ) WorkerSlot {
	// 0 = Awake/Spinning, 1 = Parked in kernel futex, 2 = WakePending
	std::atomic<uint32_t> parkState{ 0 };
#if !ORRA_HAS_DARWIN_FUTEX
	std::mutex fallbackMutex;
	std::condition_variable fallbackCv;
#endif
};
static_assert( sizeof( std::atomic<uint32_t> ) == sizeof( uint32_t ) && alignof( std::atomic<uint32_t> ) >= 4 &&
			   std::atomic<uint32_t>::is_always_lock_free );

// Inline permanent wave slot for zero-allocation parallelFor dispatch.
struct alignas( cacheLine ) WaveSlot {
	// Bit layout of waveState:
	//   bits  0..11 (12 bits): activeRefs (bg workers currently inside wave, up to 4095)
	//   bit  12     ( 1 bit ): kOpenBit   (1 = open to join, 0 = closed)
	//   bits 13..24 (12 bits): bgLimit    (bg worker index < bgLimit may join, up to 4095)
	//   bits 25..63 (39 bits): generation (monotonic wave ID)
	static constexpr uint64_t kRefMask = 0xFFFull;
	static constexpr uint64_t kOpenBit = 1ull << 12;
	static constexpr unsigned kLimitShift = 13;
	static constexpr uint64_t kLimitMask = 0xFFFull << kLimitShift;
	static constexpr unsigned kGenShift = 25;

	using TrampolineFn = void ( * )( const void*, size_t, size_t, StopToken, WaveSlot& ) noexcept;

	// Read-only wave metadata (populated before releasing waveState):
	TrampolineFn trampoline = nullptr;
	const void* fnPtr = nullptr;
	size_t count = 0;
	size_t grain = 1;
	size_t staticEnd = 0;
	size_t workerTarget = 1;
	StopToken token{};
	bool hasStop = false;

	// Synchronized dynamic state on distinct 128-byte cache lines:
	alignas( cacheLine ) std::atomic<uint64_t> waveState{ 0 };
	alignas( cacheLine ) std::atomic<size_t> nextSlot{ 0 };
	alignas( cacheLine ) std::atomic<size_t> tailCursor{ 0 };
	alignas( cacheLine ) std::atomic<bool> failed{ false };
	std::exception_ptr defect{};
};

// Zero-alloc parallelFor backed directly by the engine-wide unified AllCoreTeam.
// Small slice counts stay on the shared-L2 Super cluster (e.g. 6 cores on M5 Max)
// to avoid cross-cluster L2 migration on tiny waves like 31 hair blocks; large waves
// fan out across all physical cores with zero competing thread pool!
//
// Nesting semantics:
//  - Legacy `AllowNested == false` (`jobs::parallelFor`): preserves the inline-on-reentrancy
//    contract (`depth > 0u`) required by existing callers/tests (`EntityTest`, `StrandTest`,
//    `RoofDripTest`), while still immediately leasing returned AllCoreTeam workers whenever
//    called from `AllCoreTeam::run`/`runWithBarrier`, `SystemScheduler`, or `Scheduler::submit`
//    (where `depth == 0u`).
//  - Explicit `AllowNested == true` (`jobs::parallelForNested`): allows true recursive parallel
//    fan-out up to the configured call depth, immediately leasing any workers released
//    by early-finishing sibling tasks (falling back to inline in ~2 ns if all cores are busy).

template <bool HasStop, bool AllowNested = false, class Fn>
inline bool parallelForAllCore( size_t count, size_t grain, const Fn& fn, StopToken token,
								core::ExecutionTier tier = core::ExecutionTier::Auto, WavePolicy policy = {},
								uint32_t* grant = nullptr ) {
	if constexpr ( HasStop ) {
		if ( token.stopped() )
			return false;
	} else {
		(void)token;
	}
	if ( !count )
		return true;
	if ( !grain )
		grain = 1;

	auto& team = core::allCoreTeam();
	const size_t totalSlices = 1 + ( count - 1 ) / grain;
	const uint32_t capThreads = parallelLimit( totalSlices, tier, policy );
	const uint32_t requestedWorkers = uint32_t( std::min<size_t>( totalSlices, capThreads ) );
	const bool depthCapped = AllowNested ? nestedLimitReached() : ( depth > 0u );
	const bool inlineOnly = ( count <= grain ) || ( requestedWorkers <= 1u ) || depthCapped;
	if ( inlineOnly ) {
		if ( grant )
			*grant = 1u;
		Scope scope;
		// A counted batch publishes a dense range [0, grant). Even a
		// high-numbered parent owns lane zero during an inline child.
		CallerWorkerGuard wGuard{ grant ? 1u : static_cast<size_t>( capThreads ) };
		if constexpr ( HasStop ) {
			for ( size_t i = 0; i != count; ++i ) {
				if ( token.stopped() )
					return false;
				fn( i );
			}
			return !token.stopped();
		} else {
			for ( size_t i = 0; i != count; ++i )
				fn( i );
			return true;
		}
	}

	size_t staticEnd = count;
	if ( totalSlices > 2u * size_t( requestedWorkers ) ) {
		if ( grain >= 4u ) {
			const size_t staticSlices = ( totalSlices * 3u ) / 4u;
			staticEnd = std::min( count, staticSlices * grain );
		} else {
			staticEnd = std::min( count, size_t( requestedWorkers ) * grain );
		}
	}

	alignas( cacheLine ) std::atomic<size_t> nextSlot{ 1u };
	alignas( cacheLine ) std::atomic<size_t> tailCursor{ staticEnd };
	alignas( cacheLine ) std::atomic<bool> failed{ false };

	auto runRange = [&]( size_t first, size_t last ) {
		if constexpr ( HasStop ) {
			if ( token.stopped() )
				return;
			for ( size_t i = first; i != last; ++i ) {
				if ( ( i & 7u ) == 0u && token.stopped() )
					return;
				fn( i );
			}
		} else {
			for ( size_t i = first; i != last; ++i )
				fn( i );
		}
	};

	// A borrowed lane starts with its own TLS. Inherit the logical
	// parent depth so moving work cannot reset the recursion budget.
	const auto parentDepth = depth;
	const auto participants = team.run(
		requestedWorkers,
		[&]( uint32_t workerId, uint32_t active ) {
			Scope scope( parentDepth );
			const int prevIdx = tlWorkerIndex;
			tlWorkerIndex = int( workerId );
			struct WorkerIdxReset {
				int prev;
				~WorkerIdxReset() noexcept { tlWorkerIndex = prev; }
			} idxGuard{ prevIdx };

			try {
				const size_t w = size_t( active );
				const size_t base = staticEnd / w;
				const size_t rem = staticEnd % w;
				if ( workerId == 0u ) {
					const size_t last = base + ( rem > 0u ? 1u : 0u );
					if ( last > 0u )
						runRange( 0u, last );
				}
				for ( ;; ) {
					if ( failed.load( std::memory_order_relaxed ) )
						return;
					if constexpr ( HasStop ) {
						if ( token.stopped() )
							return;
					}
					const size_t slotIdx = nextSlot.fetch_add( 1u, std::memory_order_relaxed );
					if ( slotIdx >= w )
						break;
					const size_t first = slotIdx * base + std::min( slotIdx, rem );
					const size_t last = first + base + ( slotIdx < rem ? 1u : 0u );
					if ( first < last )
						runRange( first, last );
				}
				if ( staticEnd < count ) {
					for ( ;; ) {
						if ( failed.load( std::memory_order_relaxed ) )
							return;
						if constexpr ( HasStop ) {
							if ( token.stopped() )
								return;
						}
						const size_t first = tailCursor.fetch_add( grain, std::memory_order_relaxed );
						if ( first >= count )
							break;
						const size_t last = first + std::min( grain, count - first );
						runRange( first, last );
					}
				}
			} catch ( ... ) {
				failed.store( true, std::memory_order_relaxed );
				throw;
			}
		},
		tier );
	if ( grant )
		*grant = participants;

	if constexpr ( HasStop )
		return !token.stopped();
	else
		return true;
}

} // namespace detail

// Lightweight 8-byte intrusive smart handle backed by the lock-free Counter slab.
class JobHandle {
	Counter* ptr = nullptr;

	friend class Scheduler;
	explicit JobHandle( Counter* p ) noexcept : ptr( p ) {}

public:
	JobHandle() noexcept = default;
	JobHandle( std::nullptr_t ) noexcept : ptr( nullptr ) {}

	JobHandle( const JobHandle& other ) noexcept : ptr( other.ptr ) {
		if ( ptr )
			ptr->refCount.fetch_add( 1, std::memory_order_relaxed );
	}
	JobHandle( JobHandle&& other ) noexcept : ptr( std::exchange( other.ptr, nullptr ) ) {}

	JobHandle& operator=( const JobHandle& other ) noexcept {
		if ( ptr != other.ptr ) {
			reset();
			ptr = other.ptr;
			if ( ptr )
				ptr->refCount.fetch_add( 1, std::memory_order_relaxed );
		}
		return *this;
	}
	JobHandle& operator=( JobHandle&& other ) noexcept {
		if ( this != &other ) {
			reset();
			ptr = std::exchange( other.ptr, nullptr );
		}
		return *this;
	}

	~JobHandle() { reset(); }

	void reset() noexcept {
		if ( ptr ) {
			Counter* p = std::exchange( ptr, nullptr );
			if ( p->refCount.fetch_sub( 1, std::memory_order_acq_rel ) == 1 )
				detail::releaseCounter( p );
		}
	}

	explicit operator bool() const noexcept { return ptr != nullptr; }
	const Counter* operator->() const noexcept { return ptr; }
	Counter* get() const noexcept { return ptr; }
	bool operator==( const JobHandle& ) const noexcept = default;
};
static_assert( sizeof( JobHandle ) == sizeof( void* ) );

// ============================================================================
// Unified 18-Core Apple Silicon WorkerTeam & Lock-Free Task DAG Scheduler
// ============================================================================
// Serves BOTH zero-alloc parallelFor waves AND persistent work-stealing DAG
// tasks (submit / after / whenAll / wait) on one unified OS thread team:
//   - Utilizes ALL `hw` OS threads (6 Super @ 16 MiB shared L2 + 12 Performance
//     on M5 Max) with caller acting as worker 0 during parallelFor.
//   - Small waves wake only Super-cluster workers (USER_INTERACTIVE), staying
//     inside the 16 MiB shared L2; large waves fan out across all 18 cores.
//   - Darwin kernel futex (os_sync_wait_on_address) + exact seq_cst Dekker
//     handshake + 200 us cntvct_el0 adaptive spin -> ~1 us wake, 0% idle CPU,
//     zero lost wakeups.
class Scheduler {
	size_t totalWorkers = 1;
	size_t superThreads = 1;
	size_t bgWorkerCount = 1;
	size_t superBgCount = 1;
	uint64_t workerSpinUs = 200ull;
	uint64_t waitSpinUs = 50ull;
	uint64_t workerWaitTimeoutUs = 100ull;
	uint32_t superClusterSliceMultiplier = 6u;
	size_t localDequeCap = 1024u;
	bool delegateParallelForToAllCore = false;

	std::unique_ptr<detail::WorkerSlot[]> slots;
	std::unique_ptr<detail::ChaseLevDeque[]> localDeques;
	detail::InjectorQueue injector;

	// Cold overflow queue only used if >4096 concurrent external submissions occur.
	std::mutex overflowMutex;
	std::deque<detail::TaskNode*> overflowQueue;
	alignas( cacheLine ) std::atomic<size_t> overflowCount{ 0 };

	alignas( cacheLine ) detail::WaveSlot waveSlot{};
	alignas( cacheLine ) std::atomic<bool> parallelForBusy{ false };
	alignas( cacheLine ) std::atomic<int64_t> pendingTasks{ 0 };
	alignas( cacheLine ) std::atomic<uint32_t> sleepingWorkers{ 0 };
	alignas( cacheLine ) std::atomic<bool> shuttingDown{ false };

	std::vector<std::thread> workers;

	// Dedicated low-priority async I/O lane (tile loading, CoreFile DMA, checkpoint fsync).
	std::mutex ioMutex;
	std::condition_variable ioCv;
	std::deque<detail::TaskNode*> ioQueue;
	std::atomic<size_t> pendingIoTasks{ 0 };
	std::thread ioThread;

	// Producer MUST have published work + executed seq_cst fence before calling.
	static bool wakeWorkerIfSleeping( detail::WorkerSlot& slot ) noexcept {
		if ( slot.parkState.load( std::memory_order_relaxed ) == 1u ) {
			if ( slot.parkState.exchange( 2u, std::memory_order_acq_rel ) == 1u ) {
#if ORRA_HAS_DARWIN_FUTEX
				core::detail::futexWakeOne32( slot.parkState );
#else
				{
					std::lock_guard lock( slot.fallbackMutex );
				}
				slot.fallbackCv.notify_one();
#endif
				return true;
			}
		}
		return false;
	}

	static void wakeWorkerUnconditional( detail::WorkerSlot& slot ) noexcept {
		if ( slot.parkState.exchange( 2u, std::memory_order_seq_cst ) == 1u ) {
#if ORRA_HAS_DARWIN_FUTEX
			core::detail::futexWakeOne32( slot.parkState );
#else
			{
				std::lock_guard lock( slot.fallbackMutex );
			}
			slot.fallbackCv.notify_one();
#endif
		}
	}

	template <class Pred> void parkWorker( detail::WorkerSlot& slot, Pred&& hasWork ) noexcept {
		sleepingWorkers.fetch_add( 1, std::memory_order_relaxed );
		for ( ;; ) {
			slot.parkState.store( 1u, std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_seq_cst );
			if ( hasWork() ) {
				slot.parkState.store( 0u, std::memory_order_relaxed );
				sleepingWorkers.fetch_sub( 1, std::memory_order_relaxed );
				return;
			}
#if ORRA_HAS_DARWIN_FUTEX
			core::detail::futexWait32( slot.parkState, 1u );
			if ( slot.parkState.load( std::memory_order_acquire ) != 1u || hasWork() )
				break;
#else
			{
				std::unique_lock lock( slot.fallbackMutex );
				slot.fallbackCv.wait(
					lock, [&] { return slot.parkState.load( std::memory_order_acquire ) != 1u || hasWork(); } );
			}
			break;
#endif
		}
		slot.parkState.store( 0u, std::memory_order_relaxed );
		sleepingWorkers.fetch_sub( 1, std::memory_order_relaxed );
	}

	void wakeOneSleepingWorker() noexcept {
		// seq_cst fence establishes Dekker total order against parkWorker's parkState = 1.
		std::atomic_thread_fence( std::memory_order_seq_cst );
		if ( sleepingWorkers.load( std::memory_order_relaxed ) == 0u )
			return;
		for ( size_t w = 0; w < bgWorkerCount; ++w ) {
			if ( wakeWorkerIfSleeping( slots[w] ) )
				return;
		}
	}

	detail::TaskNode* popOverflow() noexcept {
		if ( overflowCount.load( std::memory_order_acquire ) == 0 )
			return nullptr;
		std::lock_guard lock( overflowMutex );
		if ( overflowQueue.empty() )
			return nullptr;
		detail::TaskNode* node = overflowQueue.front();
		overflowQueue.pop_front();
		overflowCount.fetch_sub( 1, std::memory_order_relaxed );
		return node;
	}

	void pushOverflow( detail::TaskNode* node ) {
		{
			std::lock_guard lock( overflowMutex );
			overflowQueue.push_back( node );
		}
		overflowCount.fetch_add( 1, std::memory_order_release );
	}

	detail::TaskNode* stealFromAny( size_t startIdx ) noexcept {
		for ( size_t k = 0; k < bgWorkerCount; ++k ) {
			const size_t victim = ( startIdx + k ) % bgWorkerCount;
			if ( auto* node = localDeques[victim].steal() )
				return node;
		}
		return nullptr;
	}

	bool runOneTaskWorker( size_t selfBg ) noexcept {
		detail::TaskNode* node = localDeques[selfBg].pop();
		if ( !node )
			node = injector.tryPop();
		if ( !node )
			node = popOverflow();
		if ( !node && bgWorkerCount > 1 ) {
			thread_local uint32_t stealRotate = 0u;
			const size_t base = 1u + ( size_t( stealRotate++ ) % ( bgWorkerCount - 1u ) );
			for ( size_t k = 0; k < bgWorkerCount - 1u; ++k ) {
				const size_t offset = 1u + ( ( base - 1u + k ) % ( bgWorkerCount - 1u ) );
				const size_t victim = ( selfBg + offset ) % bgWorkerCount;
				node = localDeques[victim].steal();
				if ( node )
					break;
			}
		}
		if ( !node )
			return false;
		pendingTasks.fetch_sub( 1, std::memory_order_relaxed );
		detail::SmallTask task = std::move( node->task );
		detail::releaseTaskNode( node );
		detail::CallerWorkerGuard callerGuard( totalWorkers );
		task();
		return true;
	}

	bool runOneTaskExternal() noexcept {
		detail::TaskNode* node = injector.tryPop();
		if ( !node )
			node = popOverflow();
		if ( !node && bgWorkerCount > 0 ) {
			thread_local uint32_t extStealCursor = 0u;
			node = stealFromAny( size_t( extStealCursor++ ) % bgWorkerCount );
		}
		if ( !node )
			return false;
		pendingTasks.fetch_sub( 1, std::memory_order_relaxed );
		detail::SmallTask task = std::move( node->task );
		detail::releaseTaskNode( node );
		detail::CallerWorkerGuard callerGuard( totalWorkers );
		task();
		return true;
	}

	void executeStaticSlot( size_t slotIdx ) noexcept {
		const size_t w = waveSlot.workerTarget;
		const size_t total = waveSlot.staticEnd;
		const size_t base = total / w;
		const size_t rem = total % w;
		const size_t first = slotIdx * base + std::min( slotIdx, rem );
		const size_t last = first + base + ( slotIdx < rem ? 1 : 0 );
		if ( first < last )
			waveSlot.trampoline( waveSlot.fnPtr, first, last, waveSlot.token, waveSlot );
	}

	void executeWaveWork( bool runInitialSlotZero ) noexcept {
		const size_t w = waveSlot.workerTarget;
		if ( runInitialSlotZero )
			executeStaticSlot( 0 );

		// Claim any remaining unclaimed static chunks (1 atomic per worker in balanced waves).
		for ( ;; ) {
			if ( waveSlot.failed.load( std::memory_order_relaxed ) ||
				 ( waveSlot.hasStop && waveSlot.token.stopped() ) )
				return;
			const size_t slotIdx = waveSlot.nextSlot.fetch_add( 1, std::memory_order_relaxed );
			if ( slotIdx >= w )
				break;
			executeStaticSlot( slotIdx );
		}

		// Dynamic tail stealing for unbalanced / high-slice-count workloads.
		if ( waveSlot.staticEnd < waveSlot.count ) {
			const size_t count = waveSlot.count;
			const size_t grain = waveSlot.grain;
			for ( ;; ) {
				if ( waveSlot.failed.load( std::memory_order_relaxed ) ||
					 ( waveSlot.hasStop && waveSlot.token.stopped() ) )
					return;
				const size_t first = waveSlot.tailCursor.fetch_add( grain, std::memory_order_relaxed );
				if ( first >= count )
					break;
				const size_t last = first + std::min( grain, count - first );
				waveSlot.trampoline( waveSlot.fnPtr, first, last, waveSlot.token, waveSlot );
			}
		}
	}

	bool tryJoinWave( size_t selfBg, uint64_t& lastWaveGen ) noexcept {
		uint64_t st = waveSlot.waveState.load( std::memory_order_acquire );
		for ( ;; ) {
			if ( !( st & detail::WaveSlot::kOpenBit ) )
				return false;
			const uint64_t gen = st >> detail::WaveSlot::kGenShift;
			const size_t limit =
				size_t( ( st & detail::WaveSlot::kLimitMask ) >> detail::WaveSlot::kLimitShift );
			if ( gen == lastWaveGen || selfBg >= limit )
				return false;
			if ( waveSlot.waveState.compare_exchange_weak( st, st + 1, std::memory_order_acq_rel,
														   std::memory_order_acquire ) ) {
				lastWaveGen = gen;
				break;
			}
		}
		{
			detail::Scope scope;
			executeWaveWork( false );
		}
		waveSlot.waveState.fetch_sub( 1, std::memory_order_release );
		return true;
	}

	void workerLoop( size_t selfBg ) noexcept {
		core::detail::managedWorkerThreadFlag() = true;
		detail::tlWorkerIndex = ( selfBg + 1u < totalWorkers ) ? int( selfBg + 1u ) : 0;
		detail::tlBgIndex = int( selfBg );
		detail::tlScheduler = this;
		detail::applyWorkerQoS( selfBg < superBgCount );

		const uint64_t spinTicks = core::microsecondsToTicks( workerSpinUs );
		uint64_t lastWaveGen = 0;

		auto hasWave = [&]() noexcept -> bool {
			const uint64_t st = waveSlot.waveState.load( std::memory_order_acquire );
			if ( !( st & detail::WaveSlot::kOpenBit ) )
				return false;
			const uint64_t gen = st >> detail::WaveSlot::kGenShift;
			const size_t limit =
				size_t( ( st & detail::WaveSlot::kLimitMask ) >> detail::WaveSlot::kLimitShift );
			return gen != lastWaveGen && selfBg < limit;
		};
		auto hasWork = [&]() noexcept -> bool {
			return hasWave() || pendingTasks.load( std::memory_order_acquire ) > 0 ||
				   shuttingDown.load( std::memory_order_acquire );
		};

		for ( ;; ) {
			if ( tryJoinWave( selfBg, lastWaveGen ) )
				continue;
			if ( runOneTaskWorker( selfBg ) )
				continue;
			if ( shuttingDown.load( std::memory_order_acquire ) )
				return;

			const uint64_t spinStart = detail::readCycleCounter();
			bool found = false;
			while ( ( detail::readCycleCounter() - spinStart ) < spinTicks ) {
				if ( hasWork() ) {
					found = true;
					break;
				}
				detail::cpuPause();
			}
			if ( found )
				continue;

			parkWorker( slots[selfBg], hasWork );
		}
	}

	bool runOneTaskIO() noexcept {
		detail::TaskNode* node = nullptr;
		{
			std::lock_guard lock( ioMutex );
			if ( ioQueue.empty() )
				return false;
			node = ioQueue.front();
			ioQueue.pop_front();
			pendingIoTasks.fetch_sub( 1, std::memory_order_relaxed );
		}
		detail::SmallTask task = std::move( node->task );
		detail::releaseTaskNode( node );
		task();
		return true;
	}

	void ioLoop() noexcept {
		core::detail::managedWorkerThreadFlag() = true;
		detail::tlScheduler = this;
		detail::tlIsIoWorker = true;
		detail::applyIOQoS();
		for ( ;; ) {
			detail::TaskNode* node = nullptr;
			{
				std::unique_lock lock( ioMutex );
				ioCv.wait( lock,
						   [&] { return shuttingDown.load( std::memory_order_acquire ) || !ioQueue.empty(); } );
				if ( ioQueue.empty() )
					return;
				node = ioQueue.front();
				ioQueue.pop_front();
				pendingIoTasks.fetch_sub( 1, std::memory_order_relaxed );
			}
			detail::SmallTask task = std::move( node->task );
			detail::releaseTaskNode( node );
			task();
		}
	}

	void enqueueTask( detail::SmallTask&& task ) {
		detail::TaskNode* node = detail::acquireTaskNode( std::move( task ) );
		// Increment pendingTasks strictly BEFORE publishing so concurrent steals never drive it negative
		// and parking workers always observe pending work cleanly.
		pendingTasks.fetch_add( 1, std::memory_order_release );
		bool pushed = false;
		try {
			if ( detail::tlScheduler == this && detail::tlBgIndex >= 0 )
				pushed = localDeques[size_t( detail::tlBgIndex )].push( node );
			if ( !pushed )
				pushed = injector.tryPush( node );
			if ( !pushed )
				pushOverflow( node );
		} catch ( ... ) {
			pendingTasks.fetch_sub( 1, std::memory_order_relaxed );
			detail::releaseTaskNode( node );
			throw;
		}
		wakeOneSleepingWorker();
	}

	static bool tryAttachContinuation( Counter* dep, detail::SmallTask& task, bool runInline ) {
		uintptr_t head = dep->contHead.load( std::memory_order_acquire );
		if ( head == Counter::kClosed )
			return false;
		detail::ContinuationNode* node = detail::acquireContinuation( std::move( task ), runInline );
		for ( ;; ) {
			if ( head == Counter::kClosed ) {
				task = std::move( node->task );
				detail::releaseContinuation( node );
				return false;
			}
			node->next = reinterpret_cast<detail::ContinuationNode*>( head );
			if ( dep->contHead.compare_exchange_weak( head, reinterpret_cast<uintptr_t>( node ),
													  std::memory_order_acq_rel, std::memory_order_acquire ) )
				return true;
		}
	}

	void wakeCounterWaiters( Counter* c ) noexcept {
		std::atomic_thread_fence( std::memory_order_seq_cst );
		if ( c->waiters.load( std::memory_order_relaxed ) == 0u )
			return;
#if ORRA_HAS_DARWIN_FUTEX
		core::detail::futexWakeAll32( c->remaining );
#else
		{
			std::lock_guard lock( c->waitMutex );
		}
		c->waitCv.notify_all();
#endif
	}

	void completeCounter( Counter* c ) noexcept {
		if ( c->remaining.fetch_sub( 1, std::memory_order_acq_rel ) == 1u ) {
			const uintptr_t list = c->contHead.exchange( Counter::kClosed, std::memory_order_acq_rel );
			wakeCounterWaiters( c );
			if ( list != 0u && list != Counter::kClosed ) {
				auto* cur = reinterpret_cast<detail::ContinuationNode*>( list );
				while ( cur ) {
					auto* next = cur->next;
					const bool runInline = cur->runInline;
					detail::SmallTask t = std::move( cur->task );
					detail::releaseContinuation( cur );
					if ( runInline )
						t();
					else
						enqueueTask( std::move( t ) );
					cur = next;
				}
			}
		}
	}

	template <class Fn> detail::SmallTask wrap( Fn&& body, JobHandle h ) {
		struct Runner {
			Scheduler* sched;
			JobHandle handle;
			std::decay_t<Fn> fn;

			void operator()() noexcept {
				try {
					fn();
				} catch ( ... ) {
					Counter* c = handle.get();
					if ( !c->hasError.exchange( true, std::memory_order_acq_rel ) )
						c->error = std::current_exception();
				}
				sched->completeCounter( handle.get() );
			}
		};
		return detail::SmallTask( Runner{ this, std::move( h ), std::forward<Fn>( body ) } );
	}

	template <bool HasStop, class Fn>
	static void waveTrampoline( const void* fnPtr, size_t first, size_t last, StopToken token,
								detail::WaveSlot& wave ) noexcept {
		const Fn& fn = *static_cast<const Fn*>( fnPtr );
		try {
			if constexpr ( HasStop ) {
				if ( token.stopped() )
					return;
				for ( size_t i = first; i != last; ++i ) {
					if ( ( i & 7u ) == 0u && token.stopped() )
						return;
					fn( i );
				}
			} else {
				(void)token;
				for ( size_t i = first; i != last; ++i )
					fn( i );
			}
		} catch ( ... ) {
			if ( !wave.failed.exchange( true, std::memory_order_acq_rel ) )
				wave.defect = std::current_exception();
		}
	}

	template <bool HasStop, class Fn>
	bool parallelForImpl( size_t count, size_t grain, const Fn& fn, StopToken token ) {
		if ( delegateParallelForToAllCore && detail::tlScheduler != this )
			return detail::parallelForAllCore<HasStop>(
				count, grain, fn, token, core::ExecutionTier::Auto,
				{ uint32_t( totalWorkers ), superClusterSliceMultiplier } );
		if constexpr ( HasStop ) {
			if ( token.stopped() )
				return false;
		}
		if ( !count )
			return true;
		if ( !grain )
			grain = 1;

		const size_t totalSlices = 1 + ( count - 1 ) / grain;
		const size_t capWorkers = ( totalSlices <= superThreads * size_t( superClusterSliceMultiplier ) )
									  ? std::min( superThreads, totalWorkers )
									  : totalWorkers;
		const size_t requestedWorkers = std::min( totalSlices, capWorkers );
		const bool inlineOnly = ( count <= grain ) || ( requestedWorkers <= 1 ) || ( detail::depth > 0 );
		if ( inlineOnly || parallelForBusy.exchange( true, std::memory_order_acquire ) ) {
			detail::Scope scope;
			detail::CallerWorkerGuard wGuard( totalWorkers );
			if constexpr ( HasStop ) {
				for ( size_t i = 0; i != count; ++i ) {
					if ( token.stopped() )
						return false;
					fn( i );
				}
				return !token.stopped();
			} else {
				for ( size_t i = 0; i != count; ++i )
					fn( i );
				return true;
			}
		}

		struct BusyGuard {
			std::atomic<bool>& flag;
			~BusyGuard() noexcept { flag.store( false, std::memory_order_release ); }
		} busyGuard{ parallelForBusy };

		// Partition into static contiguous chunk-first [0, staticEnd) + dynamic tail [staticEnd, count).
		// Balanced loops (totalSlices <= 2*W) run 100% static contiguous with 0 per-chunk atomics!
		size_t staticEnd = count;
		if ( totalSlices > 2 * requestedWorkers ) {
			if ( grain >= 4 ) {
				const size_t staticSlices = ( totalSlices * 3 ) / 4;
				staticEnd = std::min( count, staticSlices * grain );
			} else {
				staticEnd = std::min( count, requestedWorkers * grain );
			}
		}

		const size_t bgToWake = std::min( requestedWorkers - 1, bgWorkerCount );

		waveSlot.trampoline = &waveTrampoline<HasStop, Fn>;
		waveSlot.fnPtr = static_cast<const void*>( &fn );
		waveSlot.count = count;
		waveSlot.grain = grain;
		waveSlot.staticEnd = staticEnd;
		waveSlot.workerTarget = requestedWorkers;
		waveSlot.token = token;
		waveSlot.hasStop = HasStop;
		waveSlot.nextSlot.store( 1, std::memory_order_relaxed );
		waveSlot.tailCursor.store( staticEnd, std::memory_order_relaxed );
		waveSlot.failed.store( false, std::memory_order_relaxed );
		waveSlot.defect = nullptr;

		// Publish wave open state with release; activeRefs is guaranteed 0 from previous close.
		const uint64_t nextGen =
			( waveSlot.waveState.load( std::memory_order_relaxed ) >> detail::WaveSlot::kGenShift ) + 1;
		const uint64_t openState = ( nextGen << detail::WaveSlot::kGenShift ) |
								   ( uint64_t( bgToWake ) << detail::WaveSlot::kLimitShift ) |
								   detail::WaveSlot::kOpenBit;
		waveSlot.waveState.store( openState, std::memory_order_release );

		// Dekker fence before reading worker parkState, waking ONLY bgToWake workers (Super cores first).
		std::atomic_thread_fence( std::memory_order_seq_cst );
		if ( sleepingWorkers.load( std::memory_order_relaxed ) > 0u ) {
			for ( size_t w = 0; w < bgToWake; ++w )
				wakeWorkerIfSleeping( slots[w] );
		}

		// Caller executes as worker 0 inside re-entrancy scope.
		{
			detail::Scope scope;
			detail::CallerWorkerGuard wGuard( totalWorkers );
			executeWaveWork( true );
		}

		// Close wave atomically and wait until all participating bg workers release their ref.
		// Bounded spin before yielding prevents preemption spin convoys on explicit Scheduler(N) pools.
		uint64_t st = waveSlot.waveState.fetch_and( ~detail::WaveSlot::kOpenBit, std::memory_order_acq_rel );
		if ( ( st & detail::WaveSlot::kRefMask ) != 0 ) {
			const uint64_t closeSpinTicks = core::microsecondsToTicks( waitSpinUs );
			const uint64_t tStart = detail::readCycleCounter();
			while ( ( st & detail::WaveSlot::kRefMask ) != 0 ) {
				if ( ( detail::readCycleCounter() - tStart ) < closeSpinTicks )
					detail::cpuPause();
				else
					std::this_thread::yield();
				st = waveSlot.waveState.load( std::memory_order_acquire );
			}
		}

		std::exception_ptr ex = std::move( waveSlot.defect );
		waveSlot.defect = nullptr;

		if ( ex )
			std::rethrow_exception( ex );
		if constexpr ( HasStop )
			return !token.stopped();
		else
			return true;
	}

	void initScheduler( size_t threadCount, const JobsConfig& cfg ) {
		// Initialize engine-wide AllCoreTeam FIRST so ~Scheduler() always runs BEFORE ~AllCoreTeam()
		// during static teardown (preventing worker tasks from using a destroyed AllCoreTeam).
		(void)core::allCoreTeam();
		const auto topo = detail::queryTopology();
		superThreads = topo.superCores;
		workerSpinUs = cfg.workerSpinUs;
		waitSpinUs = cfg.waitSpinUs;
		workerWaitTimeoutUs = std::max<uint64_t>( cfg.workerWaitTimeoutUs, 1ull );
		superClusterSliceMultiplier = std::max<uint32_t>( cfg.superClusterSliceMultiplier, 1u );
		localDequeCap = cfg.localDequeCapacity;
		const size_t maxAllowed =
			std::clamp<size_t>( size_t( cfg.maxWorkerThreads ), 1u, size_t( kMaxWaveSlotWorkers ) );

		if ( threadCount == 0 ) {
			// Default unified team: ALL hw OS threads (caller = worker 0 + hw - 1 bg workers).
			totalWorkers = std::min( topo.totalThreads, maxAllowed );
			bgWorkerCount = totalWorkers > 1 ? ( totalWorkers - 1 ) : 1;
			superBgCount = topo.superCores > 1 ? std::min( topo.superCores - 1, bgWorkerCount ) : 0;
			delegateParallelForToAllCore = true;
		} else {
			const size_t clamped = std::clamp<size_t>( threadCount, 1u, maxAllowed );
			totalWorkers = clamped;
			bgWorkerCount = clamped;
			superBgCount = std::min<size_t>( clamped, topo.superCores > 1 ? ( topo.superCores - 1 ) : 1 );
		}

		// Warm slab storage once during team construction so hot paths allocate 0 bytes.
		(void)detail::globalSlabs();

		slots = std::make_unique<detail::WorkerSlot[]>( bgWorkerCount );
		localDeques = std::make_unique<detail::ChaseLevDeque[]>( bgWorkerCount );
		for ( size_t i = 0; i < bgWorkerCount; ++i )
			localDeques[i].init( localDequeCap );
		workers.reserve( bgWorkerCount );
		struct SpawnCleanupGuard {
			Scheduler& sched;
			bool committed = false;
			~SpawnCleanupGuard() noexcept {
				if ( committed )
					return;
				sched.shuttingDown.store( true, std::memory_order_release );
				std::atomic_thread_fence( std::memory_order_seq_cst );
				for ( size_t w = 0; w < sched.bgWorkerCount; ++w )
					wakeWorkerUnconditional( sched.slots[w] );
				{
					std::lock_guard lock( sched.ioMutex );
				}
				sched.ioCv.notify_all();
				for ( auto& t : sched.workers )
					if ( t.joinable() )
						t.join();
				if ( sched.ioThread.joinable() )
					sched.ioThread.join();
			}
		} spawnGuard{ *this, false };
		for ( size_t i = 0; i < bgWorkerCount; ++i )
			workers.emplace_back( &Scheduler::workerLoop, this, i );
		ioThread = std::thread( &Scheduler::ioLoop, this );
		spawnGuard.committed = true;
	}

public:
	explicit Scheduler( size_t threadCount = 0 ) : injector( 4096u ) {
		JobsConfig cfg{};
		initScheduler( threadCount, cfg );
	}

	explicit Scheduler( const JobsConfig& cfg ) : injector( cfg.injectorQueueCapacity ) {
		initScheduler( cfg.defaultThreadCount, cfg );
	}

	~Scheduler() {
		shuttingDown.store( true, std::memory_order_release );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		for ( size_t w = 0; w < bgWorkerCount; ++w )
			wakeWorkerUnconditional( slots[w] );
		{
			std::lock_guard lock( ioMutex );
		}
		ioCv.notify_all();
		for ( auto& t : workers )
			if ( t.joinable() )
				t.join();
		if ( ioThread.joinable() )
			ioThread.join();

		// Drain any unexecuted tasks cleanly.
		while ( auto* node = injector.tryPop() )
			detail::releaseTaskNode( node );
		while ( auto* node = popOverflow() )
			detail::releaseTaskNode( node );
		for ( size_t w = 0; w < bgWorkerCount; ++w )
			while ( auto* node = localDeques[w].pop() )
				detail::releaseTaskNode( node );
		while ( !ioQueue.empty() ) {
			detail::releaseTaskNode( ioQueue.front() );
			ioQueue.pop_front();
		}
		pendingIoTasks.store( 0, std::memory_order_relaxed );
	}

	Scheduler( const Scheduler& ) = delete;
	Scheduler& operator=( const Scheduler& ) = delete;

	size_t threadCount() const noexcept { return totalWorkers; }
	size_t workerCount() const noexcept { return totalWorkers; }
	size_t superCoreCount() const noexcept { return superThreads; }
	size_t localDequeCapacity() const noexcept { return localDequeCap; }
	size_t injectorQueueCapacity() const noexcept { return injector.capacitySlots(); }

	template <class Fn> bool parallelFor( size_t count, size_t grain, const Fn& fn ) {
		return parallelForImpl<false>( count, grain, fn, StopToken{} );
	}

	template <class Fn> bool parallelFor( size_t count, size_t grain, const Fn& fn, StopToken token ) {
		if ( !token.active() )
			return parallelForImpl<false>( count, grain, fn, StopToken{} );
		return parallelForImpl<true>( count, grain, fn, token );
	}

	template <class Fn>
		requires std::invocable<std::decay_t<Fn>&>
	JobHandle submit( Fn&& fn ) {
		JobHandle h( detail::acquireCounter( 1u ) );
		enqueueTask( wrap( std::forward<Fn>( fn ), h ) );
		return h;
	}

	// Schedule `fn` strictly after `dependency` finishes. Never blocks caller.
	template <class Fn>
		requires std::invocable<std::decay_t<Fn>&>
	JobHandle after( const JobHandle& dependency, Fn&& fn ) {
		JobHandle h( detail::acquireCounter( 1u ) );
		detail::SmallTask wrapped = wrap( std::forward<Fn>( fn ), h );
		if ( !dependency || dependency->done() || !tryAttachContinuation( dependency.get(), wrapped, false ) )
			enqueueTask( std::move( wrapped ) );
		return h;
	}

	// Zero-allocation fan-in handle for an arbitrary fan-out set of dependencies.
	JobHandle whenAll( std::span<const JobHandle> deps ) {
		uint32_t live = 0;
		for ( const auto& d : deps )
			if ( d )
				++live;
		JobHandle joined( detail::acquireCounter( live ) );
		if ( !live )
			return joined;
		for ( const auto& d : deps ) {
			if ( !d )
				continue;
			if ( d->done() ) {
				completeCounter( joined.get() );
				continue;
			}
			detail::SmallTask notify( [this, joined]() noexcept { completeCounter( joined.get() ); } );
			if ( !tryAttachContinuation( d.get(), notify, true ) )
				completeCounter( joined.get() );
		}
		return joined;
	}

	// Submit non-blocking I/O work (CoreFile streaming, async checkpoint save).
	template <class Fn>
		requires std::invocable<std::decay_t<Fn>&>
	JobHandle submitIO( Fn&& fn ) {
		JobHandle h( detail::acquireCounter( 1u ) );
		detail::TaskNode* node = detail::acquireTaskNode( wrap( std::forward<Fn>( fn ), h ) );
		{
			std::lock_guard lock( ioMutex );
			ioQueue.push_back( node );
			pendingIoTasks.fetch_add( 1, std::memory_order_release );
		}
		ioCv.notify_one();
		return h;
	}

	// Help execute tasks while waiting to prevent worker thread starvation on
	// nested fan-outs (true nested parallelism) and park cleanly on Counter futex.
	void wait( const JobHandle& h ) {
		if ( !h )
			return;
		Counter* c = h.get();
		const bool isOwnWorker = ( detail::tlScheduler == this && detail::tlBgIndex >= 0 );
		const bool isOwnIoWorker = ( detail::tlScheduler == this && detail::tlIsIoWorker );
		const uint64_t spinTicks = core::microsecondsToTicks( waitSpinUs );
		const uint64_t timeoutNs = workerWaitTimeoutUs * 1000ull;

		uint32_t emptySpinRounds = 0u;
		while ( !c->done() ) {
			if ( isOwnIoWorker ) {
				if ( runOneTaskIO() || runOneTaskExternal() ) {
					emptySpinRounds = 0u;
					continue;
				}
			} else if ( isOwnWorker ? runOneTaskWorker( size_t( detail::tlBgIndex ) ) : runOneTaskExternal() ) {
				emptySpinRounds = 0u;
				continue;
			}

			const uint64_t spinStart = detail::readCycleCounter();
			bool retryHelp = false;
			do {
				if ( c->done() )
					break;
				if ( pendingTasks.load( std::memory_order_acquire ) > 0 ||
					 ( isOwnIoWorker && pendingIoTasks.load( std::memory_order_acquire ) > 0 ) ) {
					retryHelp = true;
					break;
				}
				detail::cpuPause();
			} while ( ( detail::readCycleCounter() - spinStart ) < spinTicks );
			if ( c->done() )
				break;
			if ( retryHelp && ++emptySpinRounds < 64u ) {
				detail::cpuPause();
				continue;
			}
			emptySpinRounds = 0u;

			// Park directly on Counter::remaining via Darwin futex with Dekker handshake.
			c->waiters.fetch_add( 1, std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_seq_cst );
			if ( isOwnIoWorker && pendingIoTasks.load( std::memory_order_acquire ) > 0 ) {
				c->waiters.fetch_sub( 1, std::memory_order_relaxed );
				continue;
			}
			const uint32_t rem = c->remaining.load( std::memory_order_acquire );
			if ( rem != 0u ) {
#if ORRA_HAS_DARWIN_FUTEX
				if ( isOwnWorker || isOwnIoWorker ) {
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
					(void)os_sync_wait_on_address_with_timeout(
						static_cast<void*>( &c->remaining ), uint64_t( rem ), sizeof( uint32_t ),
						OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, timeoutNs );
#else
					if ( __builtin_available( macOS 14.4, * ) ) {
						(void)os_sync_wait_on_address_with_timeout(
							static_cast<void*>( &c->remaining ), uint64_t( rem ), sizeof( uint32_t ),
							OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, timeoutNs );
					} else {
						std::this_thread::yield();
					}
#endif
				} else {
					core::detail::futexWait32( c->remaining, rem );
				}
#else
				(void)timeoutNs;
				std::unique_lock lock( c->waitMutex );
				if ( isOwnWorker || isOwnIoWorker ) {
					c->waitCv.wait_for( lock, std::chrono::microseconds( workerWaitTimeoutUs ),
										[&] { return c->done(); } );
				} else {
					c->waitCv.wait( lock, [&] { return c->done(); } );
				}
#endif
			}
			c->waiters.fetch_sub( 1, std::memory_order_relaxed );
		}

		if ( c->hasError.load( std::memory_order_acquire ) && c->error )
			std::rethrow_exception( c->error );
	}
};

inline Scheduler& globalScheduler( const JobsConfig* startup = nullptr ) {
	return core::startupService<Scheduler>( startup );
}

inline size_t workerCount() noexcept {
	return detail::queryTopology().totalThreads;
}

inline size_t superCoreCount() noexcept {
	return detail::queryTopology().superCores;
}

// Returns 0..workerCount()-1 on team workers (and caller inside parallelFor),
// or kExternalWorker (-1) on external threads outside a parallel region.
inline int currentWorkerIndex() noexcept {
	return detail::tlWorkerIndex;
}

// Each job writes only its numbered slot. Delegates directly to the engine-wide
// unified AllCoreTeam (zero redundant competing worker pool!) with Super-cluster
// shared-L2 locality for small waves and full all-core fan-out for large waves.
// Returns only after all workers have left scope.
template <class Fn> bool parallelFor( size_t count, size_t grain, const Fn& fn ) {
	return detail::parallelForAllCore<false, false>( count, grain, fn, StopToken{} );
}

template <class Fn> bool parallelFor( size_t count, size_t grain, const Fn& fn, StopToken token ) {
	if ( !token.active() )
		return detail::parallelForAllCore<false, false>( count, grain, fn, StopToken{} );
	return detail::parallelForAllCore<true, false>( count, grain, fn, token );
}

// Nested, synchronous batch with a tighter caller limit. The return
// value counts all participating lanes, including the caller. An empty
// range neither requests a worker nor fixes the session configuration.
template <class Fn>
uint32_t parallelForGranted( size_t count, size_t grain, uint32_t maxWorkers, const Fn& fn ) {
	if ( !count )
		return 0u;
	auto policy = detail::WavePolicy::process();
	if ( maxWorkers )
		policy.workers = std::min( policy.workers, maxWorkers );
	uint32_t grant = 0u;
	detail::parallelForAllCore<false, true>( count, grain, fn, StopToken{}, core::ExecutionTier::Auto, policy,
											 &grant );
	return grant;
}

// Nested-capable parallelFor: thread-safe inner lambdas may call this inside an outer
// `jobs::parallelFor` (up to the configured depth) to immediately lease idle or early-released workers!
template <class Fn> bool parallelForNested( size_t count, size_t grain, const Fn& fn ) {
	return detail::parallelForAllCore<false, true>( count, grain, fn, StopToken{} );
}

template <class Fn> bool parallelForNested( size_t count, size_t grain, const Fn& fn, StopToken token ) {
	if ( !token.active() )
		return detail::parallelForAllCore<false, true>( count, grain, fn, StopToken{} );
	return detail::parallelForAllCore<true, true>( count, grain, fn, token );
}

} // namespace engine::jobs
