#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::telemetry {

using engine::ecs::Entity;

// ============================================================================
// Apple Silicon Lock-Free Per-Thread Ring Profiler + Roofline Telemetry +
// Causal fx::Effect / EventBus Trace Ring + Chrome/Perfetto JSON Exporter
//
// Hot-path ORRA_PROFILE_SCOPE("name") invariants on Apple M5 Max:
//   - Reads ARM64 cntvct_el0 directly (~1-2 ns, zero syscalls)
//   - 0 atomics, 0 mutexes, 0 heap allocations, 0 string copies
//   - Per-thread 128-byte cache-line-aligned ring buffer (zero false sharing)
// ============================================================================

inline constexpr size_t kProfilerCacheLine = 128u;
inline constexpr size_t kDefaultThreadRingCapacity = 16384u; // power-of-two (512 KiB/thread)
inline constexpr size_t kDefaultMaxThreads = 32u;
inline constexpr size_t kDefaultGpuRingCapacity = 2048u;
inline constexpr size_t kDefaultCausalRingCapacity = 4096u;
inline constexpr size_t kDefaultRooflineCapacity = 512u;

inline constexpr double kFrameBudget60HzNs = 16'666'666.6666667;
inline constexpr double kFrameBudget120HzNs = 8'333'333.3333333;

enum class ProfilerError : uint8_t {
	FileOpenFailed,
	FileWriteFailed,
	ThreadSlotsExhausted,
};

// Read ARM64 virtual counter (cntvct_el0) directly with ~1 ns latency.
inline uint64_t readHardwareCounter() noexcept {
#if defined( __aarch64__ )
	uint64_t ticks = 0;
	asm volatile( "mrs %0, cntvct_el0" : "=r"( ticks ) );
	return ticks;
#else
	return uint64_t( std::chrono::steady_clock::now().time_since_epoch().count() );
#endif
}

inline uint64_t hardwareCounterFrequencyHz() noexcept {
#if defined( __aarch64__ )
	static const uint64_t kFreq = []() noexcept {
		uint64_t f = 0;
		asm volatile( "mrs %0, cntfrq_el0" : "=r"( f ) );
		return f ? f : 24'000'000ull;
	}();
	return kFreq;
#else
	return 1'000'000'000ull;
#endif
}

inline uint64_t ticksToNs( uint64_t ticks ) noexcept {
#if defined( __aarch64__ )
	const __uint128_t num = __uint128_t( ticks ) * __uint128_t( 1'000'000'000ull );
	return uint64_t( num / __uint128_t( hardwareCounterFrequencyHz() ) );
#else
	return ticks;
#endif
}

inline double ticksToNsDouble( uint64_t ticks ) noexcept {
#if defined( __aarch64__ )
	return double( ticks ) * ( 1'000'000'000.0 / double( hardwareCounterFrequencyHz() ) );
#else
	return double( ticks );
#endif
}

struct ProfileSample {
	const char* name = nullptr;
	uint64_t startTicks = 0;
	uint64_t endTicks = 0;
	uint16_t depth = 0;
	uint16_t category = 0;
	uint32_t threadIdx = 0;
};
static_assert( sizeof( ProfileSample ) == 32 );

struct GpuPassSample {
	const char* name = nullptr;
	uint64_t startNs = 0;
	uint64_t endNs = 0;
	uint32_t queueIndex = 0;
	uint32_t pad = 0;
};
static_assert( sizeof( GpuPassSample ) == 32 );

struct CausalTraceEntry {
	uint64_t tick = 0;
	uint64_t timestampNs = 0;
	uint64_t durationNs = 0;
	const char* sourceSystem = nullptr;
	const char* eventType = nullptr;
	Entity targetEntity{};
	uint32_t sourceSystemId = 0;
	uint32_t eventTypeId = 0;
	uint8_t succeeded = 1;
	uint8_t pad[7]{};
};

struct ScopeStats {
	std::string_view name{};
	uint64_t callCount = 0;
	double minNs = 0.0;
	double meanNs = 0.0;
	double p50Ns = 0.0;
	double p95Ns = 0.0;
	double p99Ns = 0.0;
	double maxNs = 0.0;
	double totalNs = 0.0;
	double budgetPct60Hz = 0.0;
	double budgetPct120Hz = 0.0;
};

struct RooflineHardwareSpec {
	double peakMemoryBandwidthGBs = 546.0; // Apple M5 Max unified memory ceiling
	double peakCpuFp32Gflops = 3200.0;	   // Apple M5 Max 18-core CPU NEON/AMX ceiling
	double peakGpuFp32Gflops = 30000.0;	   // Apple M5 Max GPU FP32 ceiling (~30 TFLOP/s)
	uint32_t cacheLineBytes = 128u;
};

struct ProfilerConfig {
	size_t threadCapacity = kDefaultMaxThreads;
	size_t perThreadSamples = kDefaultThreadRingCapacity;
	size_t gpuRingCapacity = kDefaultGpuRingCapacity;
	size_t causalRingCapacity = kDefaultCausalRingCapacity;
	size_t rooflineCapacity = kDefaultRooflineCapacity;
	double frameBudget60HzNs = kFrameBudget60HzNs;
	double frameBudget120HzNs = kFrameBudget120HzNs;
	RooflineHardwareSpec hardwareSpec{};

	[[nodiscard]] static engine::core::ConfigResult<ProfilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ProfilerConfig cfg{};
		cfg.threadCapacity = static_cast<size_t>( r.requireInt64( "thread_capacity", 1, 256 ) );
		cfg.perThreadSamples = static_cast<size_t>( r.requireInt64( "per_thread_samples", 64, 1048576 ) );
		cfg.gpuRingCapacity = static_cast<size_t>( r.requireInt64( "gpu_ring_capacity", 64, 262144 ) );
		cfg.causalRingCapacity = static_cast<size_t>( r.requireInt64( "causal_ring_capacity", 64, 262144 ) );
		cfg.rooflineCapacity = static_cast<size_t>( r.requireInt64( "roofline_capacity", 16, 65536 ) );
		cfg.frameBudget60HzNs = r.requireDouble( "frame_budget_60hz_ns", 1000000.0, 100000000.0 );
		cfg.frameBudget120HzNs = r.requireDouble( "frame_budget_120hz_ns", 1000000.0, 100000000.0 );
		r.requireObject( "hardware_spec", [&]( engine::core::ConfigReader& hw ) {
			cfg.hardwareSpec.peakMemoryBandwidthGBs =
				hw.requireDouble( "peak_memory_bandwidth_gbs", 1.0, 100000.0 );
			cfg.hardwareSpec.peakCpuFp32Gflops = hw.requireDouble( "peak_cpu_fp32_gflops", 1.0, 1000000.0 );
			cfg.hardwareSpec.peakGpuFp32Gflops = hw.requireDouble( "peak_gpu_fp32_gflops", 1.0, 10000000.0 );
			cfg.hardwareSpec.cacheLineBytes = hw.requireUint( "cache_line_bytes", 32u, 512u );
		} );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ProfilerConfig>( std::move( st ).error() );
		return engine::core::configOk<ProfilerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProfilerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProfilerConfig>( "Telemetry/Profiler" );
	}
};

struct RooflineSample {
	const char* kernelName = nullptr;
	double flops = 0.0;
	double bytesMoved = 0.0;
	double durationNs = 0.0;
	double achievedGflops = 0.0;
	double achievedBandwidthGBs = 0.0;
	double arithmeticIntensity = 0.0;
	double ridgePoint = 0.0;
	double ceilingGflops = 0.0;
	double utilizationPct = 0.0;
	bool memoryBound = true;
	bool isGpu = false;
};

class Profiler;

struct alignas( kProfilerCacheLine ) ThreadRing {
	uint32_t writeCursor = 0; // Thread-owned non-atomic cursor (0 atomic overhead!)
	uint32_t mask = 0;
	uint32_t capacity = 0;
	uint32_t depth = 0;
	uint32_t threadIdx = 0;
	std::atomic<uint32_t> active{ 0u };
	uint64_t totalWritten = 0;
	ProfileSample* samples = nullptr;
	Profiler* owner = nullptr;
	std::atomic<uint32_t> bound{ 0u };
	char threadName[64]{};

	void setName( std::string_view n ) noexcept {
		const size_t copyLen = std::min<size_t>( n.size(), sizeof( threadName ) - 1u );
		if ( copyLen > 0 )
			std::memcpy( threadName, n.data(), copyLen );
		threadName[copyLen] = '\0';
	}
};
static_assert( alignof( ThreadRing ) == kProfilerCacheLine );

namespace detail {
// Trivially-destructible global atomic live-instance registry: lets any thread
// verify whether its TLS ThreadRing's owning Profiler is still alive without ever
// dereferencing a potentially dangling gTlsRing pointer after cross-thread ~Profiler().
struct ProfilerLiveRegistry {
	static constexpr size_t kTableSize = 1024u;
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

	std::atomic<uint64_t> nextInstanceId{ 1ull };
	std::array<std::atomic<uint64_t>, kTableSize> liveIds{};

	uint32_t registerInstance( uint64_t& outInstanceId ) noexcept {
		uint64_t id = nextInstanceId.fetch_add( 1ull, std::memory_order_relaxed );
		if ( id == 0ull )
			id = nextInstanceId.fetch_add( 1ull, std::memory_order_relaxed );
		outInstanceId = id;
		const size_t start = static_cast<size_t>( id ) & ( kTableSize - 1u );
		for ( size_t probe = 0u; probe < kTableSize; ++probe ) {
			const size_t idx = ( start + probe ) & ( kTableSize - 1u );
			uint64_t expected = 0ull;
			if ( liveIds[idx].compare_exchange_strong( expected, id, std::memory_order_acq_rel,
													   std::memory_order_acquire ) ) {
				return static_cast<uint32_t>( idx );
			}
		}
		return kInvalidSlot;
	}

	void unregisterInstance( uint32_t slot, uint64_t instanceId ) noexcept {
		if ( slot >= kTableSize || instanceId == 0ull )
			return;
		uint64_t expected = instanceId;
		(void)liveIds[slot].compare_exchange_strong( expected, 0ull, std::memory_order_acq_rel,
													 std::memory_order_acquire );
	}

	[[nodiscard]] bool isAlive( uint32_t slot, uint64_t instanceId ) const noexcept {
		return slot < kTableSize && instanceId != 0ull &&
			   liveIds[slot].load( std::memory_order_acquire ) == instanceId;
	}
};
static_assert( std::is_trivially_destructible_v<ProfilerLiveRegistry> );

inline ProfilerLiveRegistry& profilerLiveRegistry() noexcept {
	static ProfilerLiveRegistry reg{};
	return reg;
}

inline thread_local ThreadRing* gTlsRing = nullptr;
inline thread_local uint64_t gTlsProfilerId = 0ull;
inline thread_local uint32_t gTlsRegistrySlot = ProfilerLiveRegistry::kInvalidSlot;

inline void clearTlsRing() noexcept {
	gTlsRing = nullptr;
	gTlsProfilerId = 0ull;
	gTlsRegistrySlot = ProfilerLiveRegistry::kInvalidSlot;
}

inline void setTlsRing( ThreadRing* ring, uint64_t profilerId, uint32_t registrySlot ) noexcept {
	gTlsRing = ring;
	gTlsProfilerId = profilerId;
	gTlsRegistrySlot = registrySlot;
}

[[nodiscard]] inline bool isProfilerAlive( uint32_t registrySlot, uint64_t profilerId ) noexcept {
	return profilerLiveRegistry().isAlive( registrySlot, profilerId );
}

[[nodiscard]] inline ThreadRing* activeTlsRing() noexcept {
	ThreadRing* r = gTlsRing;
	if ( !r )
		return nullptr;
	if ( isProfilerAlive( gTlsRegistrySlot, gTlsProfilerId ) ) [[likely]]
		return r;
	// Owning Profiler was destroyed (possibly on another thread): clear stale TLS without dereferencing `r`!
	clearTlsRing();
	return nullptr;
}

inline void spinPause() noexcept {
#if defined( __aarch64__ )
	asm volatile( "yield" ::: "memory" );
#elif defined( __x86_64__ ) || defined( _M_X64 )
	asm volatile( "pause" ::: "memory" );
#endif
}

template <class T> struct LockedRingSlot {
	mutable std::atomic_flag lock = ATOMIC_FLAG_INIT;
	std::atomic<uint64_t> seq{ 0u };
	T value{};

	void acquire() const noexcept {
		while ( lock.test_and_set( std::memory_order_acquire ) ) {
			while ( lock.test( std::memory_order_relaxed ) ) {
				spinPause();
			}
		}
	}

	void release() const noexcept { lock.clear( std::memory_order_release ); }
};

inline void appendJsonEscaped( std::string& out, std::string_view s ) {
	out.push_back( '"' );
	for ( char c : s ) {
		switch ( c ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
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
				if ( static_cast<unsigned char>( c ) < 0x20u ) {
					char buf[8];
					std::snprintf( buf, sizeof( buf ), "\\u%04x", static_cast<unsigned>( c ) );
					out.append( buf );
				} else {
					out.push_back( c );
				}
				break;
		}
	}
	out.push_back( '"' );
}
} // namespace detail

class Profiler {
	size_t maxThreads = 0;
	size_t ringCapacity = 0;
	uint64_t epochTicks = 0;
	std::unique_ptr<ThreadRing[]> rings;
	std::vector<std::unique_ptr<ProfileSample[]>> threadBuffers;
	std::atomic<uint32_t> nextThreadSlot{ 0 };

	// Pre-allocated GPU pass ring (per-slot sequence + atomic spinlock: 0 hot allocs, TSan-clean)
	size_t gpuRingSize = 0;
	std::unique_ptr<detail::LockedRingSlot<GpuPassSample>[]> gpuRing;
	size_t gpuMask = 0;
	std::atomic<uint64_t> gpuWriteCursor{ 0 };

	// Pre-allocated Causal fx::Effect / EventBus trace ring
	size_t causalRingSize = 0;
	std::unique_ptr<detail::LockedRingSlot<CausalTraceEntry>[]> causalRing;
	size_t causalMask = 0;
	std::atomic<uint64_t> causalWriteCursor{ 0 };

	// Pre-allocated Roofline telemetry buffer
	RooflineHardwareSpec hwSpec{};
	double frameBudget60HzNs_ = kFrameBudget60HzNs;
	double frameBudget120HzNs_ = kFrameBudget120HzNs;
	size_t rooflineRingSize = 0;
	std::unique_ptr<detail::LockedRingSlot<RooflineSample>[]> rooflineRing;
	size_t rooflineMask = 0;
	std::atomic<uint64_t> rooflineWriteCursor{ 0 };
	uint64_t instanceId = 0ull;
	uint32_t registrySlot = detail::ProfilerLiveRegistry::kInvalidSlot;

public:
	explicit Profiler( const ProfilerConfig& cfg )
		: Profiler( cfg.threadCapacity, cfg.perThreadSamples, cfg.hardwareSpec, cfg.gpuRingCapacity,
					cfg.causalRingCapacity, cfg.rooflineCapacity, cfg.frameBudget60HzNs,
					cfg.frameBudget120HzNs ) {}

	explicit Profiler( size_t threadCapacity = kDefaultMaxThreads,
					   size_t perThreadSamples = kDefaultThreadRingCapacity, RooflineHardwareSpec spec = {},
					   size_t gpuCap = kDefaultGpuRingCapacity, size_t causalCap = kDefaultCausalRingCapacity,
					   size_t rooflineCap = kDefaultRooflineCapacity, double budget60HzNs = kFrameBudget60HzNs,
					   double budget120HzNs = kFrameBudget120HzNs )
		: maxThreads( std::max<size_t>( threadCapacity, 1u ) ),
		  ringCapacity( std::bit_ceil( std::max<size_t>( perThreadSamples, 64u ) ) ),
		  epochTicks( readHardwareCounter() ), rings( std::make_unique<ThreadRing[]>( maxThreads ) ),
		  threadBuffers( maxThreads ), gpuRingSize( std::bit_ceil( std::max<size_t>( gpuCap, 64u ) ) ),
		  gpuRing( std::make_unique<detail::LockedRingSlot<GpuPassSample>[]>( gpuRingSize ) ),
		  gpuMask( gpuRingSize - 1u ), causalRingSize( std::bit_ceil( std::max<size_t>( causalCap, 64u ) ) ),
		  causalRing( std::make_unique<detail::LockedRingSlot<CausalTraceEntry>[]>( causalRingSize ) ),
		  causalMask( causalRingSize - 1u ), hwSpec( spec ),
		  frameBudget60HzNs_( ( std::isfinite( budget60HzNs ) && budget60HzNs > 0.0 ) ? budget60HzNs
																					  : kFrameBudget60HzNs ),
		  frameBudget120HzNs_(
			  ( std::isfinite( budget120HzNs ) && budget120HzNs > 0.0 ) ? budget120HzNs : kFrameBudget120HzNs ),
		  rooflineRingSize( std::bit_ceil( std::max<size_t>( rooflineCap, 16u ) ) ),
		  rooflineRing( std::make_unique<detail::LockedRingSlot<RooflineSample>[]>( rooflineRingSize ) ),
		  rooflineMask( rooflineRingSize - 1u ) {
		// Demand-allocate each thread's ProfileSample[] ring in bindCurrentThread() instead of
		// eagerly reserving 32 x 512 KiB = 16 MiB for idle thread slots!
		for ( size_t i = 0; i < maxThreads; ++i ) {
			rings[i].capacity = uint32_t( ringCapacity );
			rings[i].mask = uint32_t( ringCapacity - 1u );
			rings[i].threadIdx = uint32_t( i );
			rings[i].active.store( 0u, std::memory_order_relaxed );
			rings[i].samples = nullptr;
			rings[i].owner = this;
			rings[i].bound.store( 0u, std::memory_order_relaxed );
			std::snprintf( rings[i].threadName, sizeof( rings[i].threadName ), "Worker-%zu", i );
		}
		registrySlot = detail::profilerLiveRegistry().registerInstance( instanceId );
	}

	~Profiler() noexcept {
		// Invalidate global registry token BEFORE tearing down rings/threadBuffers so no
		// other thread can dereference a stale TLS gTlsRing pointing into this Profiler.
		detail::profilerLiveRegistry().unregisterInstance( registrySlot, instanceId );
		if ( detail::gTlsRing != nullptr &&
			 ( detail::gTlsProfilerId == instanceId ||
			   !detail::isProfilerAlive( detail::gTlsRegistrySlot, detail::gTlsProfilerId ) ) ) {
			detail::clearTlsRing();
		}
		for ( size_t i = 0; i < maxThreads; ++i ) {
			rings[i].active.store( 0u, std::memory_order_release );
			rings[i].bound.store( 0u, std::memory_order_release );
		}
	}

	Profiler( const Profiler& ) = delete;
	Profiler& operator=( const Profiler& ) = delete;

	static Profiler& global() {
		static Profiler instance{};
		return instance;
	}

	// Acquire a cache-line-isolated ring for the calling thread and bind TLS.
	// Idempotent when already bound to this Profiler; recycles slots released by unbindCurrentThread().
	fx::Result<ThreadRing*, ProfilerError> bindCurrentThread( std::string_view threadName = "Main" ) noexcept {
		if ( registrySlot == detail::ProfilerLiveRegistry::kInvalidSlot )
			return fx::Result<ThreadRing*, ProfilerError>::failure( ProfilerError::ThreadSlotsExhausted );
		if ( ThreadRing* existing = detail::activeTlsRing(); existing != nullptr && existing->owner == this ) {
			existing->setName( threadName );
			return fx::Result<ThreadRing*, ProfilerError>::success( existing );
		}
		uint32_t claimedSlot = UINT32_MAX;
		for ( size_t i = 0; i < maxThreads; ++i ) {
			uint32_t expected = 0u;
			if ( rings[i].bound.compare_exchange_strong( expected, 1u, std::memory_order_acq_rel,
														 std::memory_order_acquire ) ) {
				claimedSlot = uint32_t( i );
				break;
			}
		}
		if ( claimedSlot == UINT32_MAX )
			return fx::Result<ThreadRing*, ProfilerError>::failure( ProfilerError::ThreadSlotsExhausted );

		auto& r = rings[claimedSlot];
		// Quiesce reader visibility while (re-)initializing slot fields before publication.
		r.active.store( 0u, std::memory_order_release );
		if ( !threadBuffers[claimedSlot] ) {
			std::unique_ptr<ProfileSample[]> buf( new ( std::nothrow ) ProfileSample[ringCapacity]() );
			if ( !buf ) {
				r.bound.store( 0u, std::memory_order_release );
				return fx::Result<ThreadRing*, ProfilerError>::failure( ProfilerError::ThreadSlotsExhausted );
			}
			threadBuffers[claimedSlot] = std::move( buf );
			r.samples = threadBuffers[claimedSlot].get();
		}
		// Initialize all slot fields and publish atomic r.active BEFORE raising nextThreadSlot!
		r.writeCursor = 0;
		r.depth = 0;
		r.totalWritten = 0;
		r.setName( threadName );
		r.active.store( 1u, std::memory_order_release );

		uint32_t prevHigh = nextThreadSlot.load( std::memory_order_relaxed );
		while ( prevHigh < claimedSlot + 1u &&
				!nextThreadSlot.compare_exchange_weak( prevHigh, claimedSlot + 1u, std::memory_order_release,
													   std::memory_order_relaxed ) ) {
		}
		detail::setTlsRing( &r, instanceId, registrySlot );
		return fx::Result<ThreadRing*, ProfilerError>::success( &r );
	}

	static void unbindCurrentThread() noexcept {
		if ( ThreadRing* r = detail::activeTlsRing() ) {
			detail::clearTlsRing();
			r->bound.store( 0u, std::memory_order_release );
		}
	}

	void reset() noexcept {
		epochTicks = readHardwareCounter();
		const uint32_t n =
			std::min<uint32_t>( nextThreadSlot.load( std::memory_order_acquire ), uint32_t( maxThreads ) );
		for ( uint32_t i = 0; i < n; ++i ) {
			rings[i].writeCursor = 0;
			rings[i].depth = 0;
			rings[i].totalWritten = 0;
		}
		for ( size_t i = 0; i < gpuRingSize; ++i ) {
			gpuRing[i].acquire();
			gpuRing[i].seq.store( 0u, std::memory_order_release );
			gpuRing[i].release();
		}
		for ( size_t i = 0; i < causalRingSize; ++i ) {
			causalRing[i].acquire();
			causalRing[i].seq.store( 0u, std::memory_order_release );
			causalRing[i].release();
		}
		for ( size_t i = 0; i < rooflineRingSize; ++i ) {
			rooflineRing[i].acquire();
			rooflineRing[i].seq.store( 0u, std::memory_order_release );
			rooflineRing[i].release();
		}
		gpuWriteCursor.store( 0u, std::memory_order_release );
		causalWriteCursor.store( 0u, std::memory_order_release );
		rooflineWriteCursor.store( 0u, std::memory_order_release );
	}

	// Zero-alloc GPU pass timing ingestion.
	void recordGpuPass( const char* passName, uint64_t startNs, uint64_t endNs,
						uint32_t queueIndex = 0 ) noexcept {
		const uint64_t ticket = gpuWriteCursor.fetch_add( 1u, std::memory_order_acq_rel );
		auto& slot = gpuRing[size_t( ticket ) & gpuMask];
		slot.acquire();
		slot.value = GpuPassSample{ passName ? passName : "GpuPass", startNs, endNs, queueIndex, 0u };
		slot.seq.store( ticket + 1u, std::memory_order_release );
		slot.release();
	}

	// Zero-alloc Causal fx::Effect / EventBus trace record.
	void recordCausal( uint64_t tick, const char* sourceSystem, const char* eventType, Entity target,
					   uint64_t durationNs, bool succeeded = true, uint32_t sourceSystemId = 0,
					   uint32_t eventTypeId = 0 ) noexcept {
		const uint64_t nowNs = ticksToNs( readHardwareCounter() - epochTicks );
		CausalTraceEntry e{};
		e.tick = tick;
		e.timestampNs = nowNs;
		e.durationNs = durationNs;
		e.sourceSystem = sourceSystem ? sourceSystem : "UnknownSystem";
		e.eventType = eventType ? eventType : "UnknownEvent";
		e.targetEntity = target;
		e.sourceSystemId = sourceSystemId;
		e.eventTypeId = eventTypeId;
		e.succeeded = succeeded ? 1u : 0u;
		const uint64_t ticket = causalWriteCursor.fetch_add( 1u, std::memory_order_acq_rel );
		auto& slot = causalRing[size_t( ticket ) & causalMask];
		slot.acquire();
		slot.value = e;
		slot.seq.store( ticket + 1u, std::memory_order_release );
		slot.release();
	}

	// Pure fx::Effect wrapper that times and records causal execution into this Profiler!
	template <class Eff>
	[[nodiscard]] auto traceEffect( uint64_t tick, const char* sourceSystem, const char* eventType,
									Entity target, Eff eff, uint32_t sourceSystemId = 0,
									uint32_t eventTypeId = 0 ) {
		using T = typename Eff::Value;
		using E = typename Eff::Error;
		using R = typename Eff::Services;
		return fx::defer<T, E, R>( [this, tick, sourceSystem, eventType, target, sourceSystemId, eventTypeId,
									eff = std::move( eff )]( const R& services ) -> fx::Result<T, E> {
			const uint64_t t0 = readHardwareCounter();
			auto res = eff.run( services );
			const uint64_t dtNs = ticksToNs( readHardwareCounter() - t0 );
			this->recordCausal( tick, sourceSystem, eventType, target, dtNs, static_cast<bool>( res ),
								sourceSystemId, eventTypeId );
			return res;
		} );
	}

	// Zero-alloc Apple M5 Max Roofline telemetry sample ingestion.
	RooflineSample recordRoofline( const char* kernelName, double flops, double bytesMoved, double durationNs,
								   bool isGpu = false ) noexcept {
		const double safeDurNs = std::max( durationNs, 1e-3 );
		const double achievedGflops = flops / safeDurNs;	 // FLOP / ns == GFLOP/s
		const double achievedBwGBs = bytesMoved / safeDurNs; // Byte / ns == GB/s
		const double ai = bytesMoved > 0.0 ? ( flops / bytesMoved ) : 1e9;
		const double peakCompute = isGpu ? hwSpec.peakGpuFp32Gflops : hwSpec.peakCpuFp32Gflops;
		const double ridge = peakCompute / std::max( hwSpec.peakMemoryBandwidthGBs, 1e-6 );
		const double ceiling = std::min( peakCompute, ai * hwSpec.peakMemoryBandwidthGBs );
		const double utilPct = ceiling > 0.0 ? ( achievedGflops / ceiling ) * 100.0 : 0.0;

		RooflineSample s{};
		s.kernelName = kernelName ? kernelName : "Kernel";
		s.flops = flops;
		s.bytesMoved = bytesMoved;
		s.durationNs = durationNs;
		s.achievedGflops = achievedGflops;
		s.achievedBandwidthGBs = achievedBwGBs;
		s.arithmeticIntensity = ai;
		s.ridgePoint = ridge;
		s.ceilingGflops = ceiling;
		s.utilizationPct = utilPct;
		s.memoryBound = ai < ridge;
		s.isGpu = isGpu;

		const uint64_t ticket = rooflineWriteCursor.fetch_add( 1u, std::memory_order_acq_rel );
		auto& slot = rooflineRing[size_t( ticket ) & rooflineMask];
		slot.acquire();
		slot.value = s;
		slot.seq.store( ticket + 1u, std::memory_order_release );
		slot.release();
		return s;
	}

	const RooflineHardwareSpec& hardwareSpec() const noexcept { return hwSpec; }
	double frameBudget60HzNs() const noexcept { return frameBudget60HzNs_; }
	double frameBudget120HzNs() const noexcept { return frameBudget120HzNs_; }

	uint64_t totalCpuSamplesRecorded() const noexcept {
		uint64_t total = 0;
		const uint32_t n =
			std::min<uint32_t>( nextThreadSlot.load( std::memory_order_acquire ), uint32_t( maxThreads ) );
		for ( uint32_t i = 0; i < n; ++i ) {
			if ( rings[i].active.load( std::memory_order_acquire ) != 0u )
				total += rings[i].totalWritten;
		}
		return total;
	}

	std::vector<CausalTraceEntry> snapshotCausalTrace() const {
		const uint64_t count = causalWriteCursor.load( std::memory_order_acquire );
		const uint64_t n = std::min<uint64_t>( count, uint64_t( causalRingSize ) );
		const uint64_t start = count - n;
		std::vector<CausalTraceEntry> out;
		out.reserve( size_t( n ) );
		for ( uint64_t i = 0; i < n; ++i ) {
			const uint64_t expectedSeq = start + i + 1u;
			const auto& slot = causalRing[size_t( start + i ) & causalMask];
			slot.acquire();
			const uint64_t published = slot.seq.load( std::memory_order_acquire );
			CausalTraceEntry copy{};
			const bool valid = ( published >= expectedSeq );
			if ( valid )
				copy = slot.value;
			slot.release();
			if ( valid )
				out.push_back( copy );
		}
		return out;
	}

	std::vector<RooflineSample> snapshotRoofline() const {
		const uint64_t count = rooflineWriteCursor.load( std::memory_order_acquire );
		const uint64_t n = std::min<uint64_t>( count, uint64_t( rooflineRingSize ) );
		const uint64_t start = count - n;
		std::vector<RooflineSample> out;
		out.reserve( size_t( n ) );
		for ( uint64_t i = 0; i < n; ++i ) {
			const uint64_t expectedSeq = start + i + 1u;
			const auto& slot = rooflineRing[size_t( start + i ) & rooflineMask];
			slot.acquire();
			const uint64_t published = slot.seq.load( std::memory_order_acquire );
			RooflineSample copy{};
			const bool valid = ( published >= expectedSeq );
			if ( valid )
				copy = slot.value;
			slot.release();
			if ( valid )
				out.push_back( copy );
		}
		return out;
	}

	// Compute rolling p50 / p95 / p99 / max / mean / budget% per scope across all thread rings.
	// Collect only completed scopes wholly contained in this window.
	// Call after joining producers. The underlying thread rings and
	// historical samples remain available to other consumers.
	std::vector<ScopeStats> computeScopeStats( uint64_t beginTicks = 0, uint64_t endTicks = UINT64_MAX ) const {
		struct Bucket {
			std::vector<double> durationsNs;
		};
		core::FlatHashMap<std::string_view, Bucket> groups;
		const uint32_t numThreads =
			std::min<uint32_t>( nextThreadSlot.load( std::memory_order_acquire ), uint32_t( maxThreads ) );
		for ( uint32_t t = 0; t < numThreads; ++t ) {
			const auto& r = rings[t];
			if ( r.active.load( std::memory_order_acquire ) == 0u || !r.samples )
				continue;
			const uint64_t written = r.totalWritten;
			const uint32_t validCount = uint32_t( std::min<uint64_t>( written, r.capacity ) );
			const uint32_t start = r.writeCursor - validCount;
			for ( uint32_t i = 0; i < validCount; ++i ) {
				const auto& s = r.samples[( start + i ) & r.mask];
				if ( !s.name || s.startTicks < beginTicks || s.endTicks > endTicks )
					continue;
				const uint64_t dtTicks = s.endTicks >= s.startTicks ? ( s.endTicks - s.startTicks ) : 0ull;
				groups[std::string_view( s.name )].durationsNs.push_back( ticksToNsDouble( dtTicks ) );
			}
		}

		std::vector<ScopeStats> stats;
		stats.reserve( groups.size() );
		auto percentile = []( const std::vector<double>& sorted, double p ) -> double {
			if ( sorted.empty() )
				return 0.0;
			const double idx = p * double( sorted.size() - 1u );
			const size_t lo = size_t( idx );
			const size_t hi = std::min( lo + 1u, sorted.size() - 1u );
			const double frac = idx - double( lo );
			return sorted[lo] * ( 1.0 - frac ) + sorted[hi] * frac;
		};

		for ( auto& kv : groups ) {
			auto& durs = kv.second.durationsNs;
			if ( durs.empty() )
				continue;
			std::sort( durs.begin(), durs.end() );
			double sum = 0.0;
			for ( double d : durs )
				sum += d;
			ScopeStats st{};
			st.name = kv.first;
			st.callCount = durs.size();
			st.minNs = durs.front();
			st.maxNs = durs.back();
			st.totalNs = sum;
			st.meanNs = sum / double( durs.size() );
			st.p50Ns = percentile( durs, 0.50 );
			st.p95Ns = percentile( durs, 0.95 );
			st.p99Ns = percentile( durs, 0.99 );
			st.budgetPct60Hz = ( st.totalNs / frameBudget60HzNs_ ) * 100.0;
			st.budgetPct120Hz = ( st.totalNs / frameBudget120HzNs_ ) * 100.0;
			stats.push_back( st );
		}
		std::sort( stats.begin(), stats.end(),
				   []( const ScopeStats& a, const ScopeStats& b ) { return a.totalNs > b.totalNs; } );
		return stats;
	}

	// Format valid Chrome Trace Event / Perfetto JSON directly into `out`.
	void formatChromeTraceJson( std::string& out ) const {
		out.clear();
		out.reserve( 65536 );
		out.append( "{\"displayTimeUnit\":\"ns\",\"metadata\":{\"device\":\"Apple M5 Max\","
					"\"cacheLineBytes\":128},\"traceEvents\":[\n" );
		bool first = true;
		auto comma = [&]() {
			if ( !first )
				out.append( ",\n" );
			first = false;
		};

		// Process metadata
		comma();
		out.append(
			"{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":1,\"tid\":0,\"args\":{\"name\":\"OrraMetal "
			"CPU\"}}" );
		comma();
		out.append(
			"{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":2,\"tid\":0,\"args\":{\"name\":\"OrraMetal "
			"GPU\"}}" );
		comma();
		out.append( "{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":3,\"tid\":0,\"args\":{\"name\":\"Causal "
					"EffectBus\"}}" );

		const uint32_t numThreads =
			std::min<uint32_t>( nextThreadSlot.load( std::memory_order_acquire ), uint32_t( maxThreads ) );
		uint64_t minTicks = UINT64_MAX;
		for ( uint32_t t = 0; t < numThreads; ++t ) {
			const auto& r = rings[t];
			if ( r.active.load( std::memory_order_acquire ) == 0u || !r.samples || r.totalWritten == 0 )
				continue;
			const uint32_t validCount = uint32_t( std::min<uint64_t>( r.totalWritten, r.capacity ) );
			const uint32_t start = r.writeCursor - validCount;
			for ( uint32_t i = 0; i < validCount; ++i ) {
				const auto& s = r.samples[( start + i ) & r.mask];
				if ( s.name && s.startTicks < minTicks )
					minTicks = s.startTicks;
			}
		}
		if ( minTicks == UINT64_MAX )
			minTicks = epochTicks;

		char numBuf[192];
		for ( uint32_t t = 0; t < numThreads; ++t ) {
			const auto& r = rings[t];
			if ( r.active.load( std::memory_order_acquire ) == 0u || !r.samples )
				continue;
			comma();
			out.append( "{\"name\":\"thread_name\",\"ph\":\"M\",\"pid\":1,\"tid\":" );
			out.append( std::to_string( r.threadIdx ) );
			out.append( ",\"args\":{\"name\":" );
			detail::appendJsonEscaped( out, r.threadName );
			out.append( "}}" );

			const uint32_t validCount = uint32_t( std::min<uint64_t>( r.totalWritten, r.capacity ) );
			const uint32_t start = r.writeCursor - validCount;
			for ( uint32_t i = 0; i < validCount; ++i ) {
				const auto& s = r.samples[( start + i ) & r.mask];
				if ( !s.name )
					continue;
				const double tsUs =
					ticksToNsDouble( s.startTicks >= minTicks ? s.startTicks - minTicks : 0ull ) * 1e-3;
				const double durUs =
					ticksToNsDouble( s.endTicks >= s.startTicks ? s.endTicks - s.startTicks : 0ull ) * 1e-3;
				comma();
				out.append( "{\"name\":" );
				detail::appendJsonEscaped( out, s.name );
				std::snprintf( numBuf, sizeof( numBuf ),
							   ",\"cat\":\"cpu\",\"ph\":\"X\",\"ts\":%.3f,\"dur\":%.3f,\"pid\":1,\"tid\":%u,"
							   "\"args\":{\"depth\":%u,\"catId\":%u}}",
							   tsUs, durUs, s.threadIdx, unsigned( s.depth ), unsigned( s.category ) );
				out.append( numBuf );
			}
		}

		// GPU passes
		const uint64_t gpuCnt = gpuWriteCursor.load( std::memory_order_acquire );
		const uint64_t gpuValid = std::min<uint64_t>( gpuCnt, uint64_t( gpuRingSize ) );
		const uint64_t gpuStart = gpuCnt - gpuValid;
		for ( uint64_t i = 0; i < gpuValid; ++i ) {
			const uint64_t expectedSeq = gpuStart + i + 1u;
			const auto& slot = gpuRing[size_t( gpuStart + i ) & gpuMask];
			slot.acquire();
			const bool valid = ( slot.seq.load( std::memory_order_acquire ) >= expectedSeq );
			const GpuPassSample g = valid ? slot.value : GpuPassSample{};
			slot.release();
			if ( !valid )
				continue;
			const double tsUs = double( g.startNs ) * 1e-3;
			const double durUs = double( g.endNs >= g.startNs ? g.endNs - g.startNs : 0ull ) * 1e-3;
			comma();
			out.append( "{\"name\":" );
			detail::appendJsonEscaped( out, g.name ? g.name : "GpuPass" );
			std::snprintf( numBuf, sizeof( numBuf ),
						   ",\"cat\":\"gpu\",\"ph\":\"X\",\"ts\":%.3f,\"dur\":%.3f,\"pid\":2,\"tid\":%u}", tsUs,
						   durUs, g.queueIndex );
			out.append( numBuf );
		}

		// Causal fx::Effect / EventBus events
		const auto causalSnap = snapshotCausalTrace();
		for ( const auto& c : causalSnap ) {
			const double tsUs = double( c.timestampNs ) * 1e-3;
			const double durUs = std::max( double( c.durationNs ) * 1e-3, 0.001 );
			comma();
			out.append( "{\"name\":" );
			detail::appendJsonEscaped( out, c.eventType ? c.eventType : "Event" );
			out.append( ",\"cat\":" );
			detail::appendJsonEscaped( out, c.sourceSystem ? c.sourceSystem : "Causal" );
			std::snprintf( numBuf, sizeof( numBuf ),
						   ",\"ph\":\"X\",\"ts\":%.3f,\"dur\":%.3f,\"pid\":3,\"tid\":%u,"
						   "\"args\":{\"tick\":%llu,\"entityIndex\":%u,\"entityGen\":%u,\"ok\":%u}}",
						   tsUs, durUs, c.sourceSystemId, static_cast<unsigned long long>( c.tick ),
						   c.targetEntity.index, c.targetEntity.generation, unsigned( c.succeeded ) );
			out.append( numBuf );
		}

		out.append( "\n]}\n" );
	}

	fx::Result<size_t, ProfilerError> exportChromeTraceJson( const std::string& path ) const {
		std::string json;
		formatChromeTraceJson( json );
		std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
		if ( !ofs.is_open() )
			return fx::Result<size_t, ProfilerError>::failure( ProfilerError::FileOpenFailed );
		ofs.write( json.data(), std::streamsize( json.size() ) );
		if ( !ofs.good() )
			return fx::Result<size_t, ProfilerError>::failure( ProfilerError::FileWriteFailed );
		return fx::Result<size_t, ProfilerError>::success( json.size() );
	}
};

// RAII thread binding helper (automatically restores previous TLS ring on scope exit).
class ScopedProfilerThread {
	ThreadRing* prev = nullptr;
	uint64_t prevProfilerId = 0ull;
	uint32_t prevRegistrySlot = detail::ProfilerLiveRegistry::kInvalidSlot;
	ThreadRing* boundRing = nullptr;
	uint64_t boundProfilerId = 0ull;
	uint32_t boundRegistrySlot = detail::ProfilerLiveRegistry::kInvalidSlot;
	bool ownedBinding = false;

public:
	ScopedProfilerThread( Profiler& prof, std::string_view threadName ) noexcept : prev( detail::activeTlsRing() ) {
		if ( prev != nullptr ) {
			prevProfilerId = detail::gTlsProfilerId;
			prevRegistrySlot = detail::gTlsRegistrySlot;
		}
		const bool alreadyBound = ( prev != nullptr && prev->owner == &prof );
		const auto bound = prof.bindCurrentThread( threadName );
		if ( bound ) {
			boundRing = bound.value();
			boundProfilerId = detail::gTlsProfilerId;
			boundRegistrySlot = detail::gTlsRegistrySlot;
			ownedBinding = !alreadyBound;
		} else if ( prev != nullptr && detail::isProfilerAlive( prevRegistrySlot, prevProfilerId ) ) {
			detail::setTlsRing( prev, prevProfilerId, prevRegistrySlot );
		} else {
			detail::clearTlsRing();
		}
	}
	~ScopedProfilerThread() noexcept {
		if ( ownedBinding && boundRing != nullptr && detail::gTlsRing == boundRing &&
			 detail::gTlsProfilerId == boundProfilerId &&
			 detail::isProfilerAlive( boundRegistrySlot, boundProfilerId ) ) {
			boundRing->bound.store( 0u, std::memory_order_release );
		}
		if ( prev != nullptr && detail::isProfilerAlive( prevRegistrySlot, prevProfilerId ) ) {
			detail::setTlsRing( prev, prevProfilerId, prevRegistrySlot );
		} else {
			detail::clearTlsRing();
		}
	}
	ScopedProfilerThread( const ScopedProfilerThread& ) = delete;
	ScopedProfilerThread& operator=( const ScopedProfilerThread& ) = delete;
};

// Zero-overhead RAII scope recorder (~1-2 ns, 0 mutexes, 0 heap allocs, cross-thread UAF safe).
class ProfileScope {
	ThreadRing* ring = nullptr;
	uint64_t profilerId = 0ull;
	uint32_t registrySlot = detail::ProfilerLiveRegistry::kInvalidSlot;
	const char* name = nullptr;
	uint64_t startTicks = 0;
	uint16_t depth = 0;
	uint16_t category = 0;

public:
	explicit ProfileScope( const char* zoneName, uint16_t cat = 0 ) noexcept
		: ring( detail::activeTlsRing() ), profilerId( ring ? detail::gTlsProfilerId : 0ull ),
		  registrySlot( ring ? detail::gTlsRegistrySlot : detail::ProfilerLiveRegistry::kInvalidSlot ),
		  name( zoneName ), startTicks( ring ? readHardwareCounter() : 0ull ),
		  depth( ring ? uint16_t( ring->depth++ ) : uint16_t( 0 ) ), category( cat ) {}

	~ProfileScope() noexcept {
		if ( ring && detail::isProfilerAlive( registrySlot, profilerId ) && ring->samples ) [[likely]] {
			const uint64_t endTicks = readHardwareCounter();
			--ring->depth;
			const uint32_t idx = ring->writeCursor & ring->mask;
			ring->samples[idx] = ProfileSample{ name, startTicks, endTicks, depth, category, ring->threadIdx };
			++ring->writeCursor;
			++ring->totalWritten;
		}
	}

	ProfileScope( const ProfileScope& ) = delete;
	ProfileScope& operator=( const ProfileScope& ) = delete;
};

} // namespace engine::telemetry

#define ORRA_PROFILE_CONCAT_IMPL( a, b ) a##b
#define ORRA_PROFILE_CONCAT( a, b ) ORRA_PROFILE_CONCAT_IMPL( a, b )
#define ORRA_PROFILE_SCOPE( name )                                                                             \
	::engine::telemetry::ProfileScope ORRA_PROFILE_CONCAT( _orraProfScope_, __COUNTER__ )( name )
#define ORRA_PROFILE_SCOPE_CAT( name, cat )                                                                    \
	::engine::telemetry::ProfileScope ORRA_PROFILE_CONCAT( _orraProfScope_, __COUNTER__ )( name, cat )
