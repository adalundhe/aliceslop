#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace engine::events {

using engine::ecs::Context;
using engine::ecs::Delivery;
using engine::ecs::Entity;

using SimTimeNs = uint64_t;
using DomainId = uint16_t;

inline constexpr SimTimeNs kSecondNs = 1'000'000'000ull;
inline constexpr DomainId kGlobalDomain = 0xFFFFu;
inline constexpr size_t kMaxWakeDomains = 64;
inline constexpr size_t kCacheLineBytes = 128; // Apple Silicon L1/L2 cache line
inline constexpr size_t kMaxConcurrentProducers = 64;
inline constexpr size_t kWorkerLanes = kMaxConcurrentProducers;

// Typed effect errors for the event layer — never silent failures.
enum class EventError : uint8_t {
	StagingOverflow,
	ConsumerOverrun,
	CursorAhead,
	ChannelUnregistered,
	InvalidDomain,
	EntityStale,
	EntityUnhandled,
	HandlerFault,
};

// Causal envelope wrapping every cross-system typed event.
// Trivially copyable for zero-allocation ring transport and deterministic snapshots.
template <class Payload> struct EventEnvelope {
	static_assert( std::is_trivially_copyable_v<Payload>,
				   "Cross-system event payloads must be trivially copyable" );
	SimTimeNs simTimeNs = 0;
	uint64_t sequence = 0;
	DomainId sourceDomain = kGlobalDomain;
	uint16_t localOrder = 0;
	uint32_t flags = 0;
	Entity target{};
	Payload payload{};
};

// Per-consumer multi-rate cursor. Allows slower domains (e.g., 20 Hz AI or
// 2 Hz thermodynamics) to drain events produced by 120 Hz domains across
// arbitrary wraparound cycles with zero loss.
template <class Payload> struct EventCursor {
	uint64_t seen = 0;
};

// Zero-allocation wrap-aware view into a power-of-two ring channel.
template <class Payload, size_t Capacity> class RingSlice {
	const EventEnvelope<Payload>* base = nullptr;
	uint64_t startSerial = 0;
	size_t count = 0;
	size_t mask = Capacity - 1;

public:
	RingSlice() = default;
	RingSlice( const EventEnvelope<Payload>* data, uint64_t start, size_t n,
			   size_t ringMask = Capacity - 1 ) noexcept
		: base( data ), startSerial( start ), count( n ), mask( ringMask ) {}

	size_t size() const noexcept { return count; }
	bool empty() const noexcept { return count == 0; }

	const EventEnvelope<Payload>& operator[]( size_t idx ) const noexcept {
		return base[( startSerial + idx ) & mask];
	}

	template <class Fn> void forEach( Fn&& visit ) const {
		for ( size_t i = 0; i < count; ++i )
			visit( ( *this )[i] );
	}
};

struct FlushWakeup {
	uint64_t domainMask = 0;
	SimTimeNs earliestTimeNs = UINT64_MAX;
	uint32_t committedCount = 0;
	std::span<const DomainId> extraDomains{};

	template <class WakeFn> void forEachWakeDomain( WakeFn&& onWake ) const {
		uint64_t mask = domainMask;
		while ( mask ) {
			const DomainId dom = DomainId( std::countr_zero( mask ) );
			mask &= mask - 1;
			onWake( dom, earliestTimeNs );
		}
		if ( !extraDomains.empty() ) [[unlikely]] {
			for ( DomainId dom : extraDomains )
				onWake( dom, earliestTimeNs );
		}
	}
};

enum class OverflowPolicy : uint8_t {
	StrictFail,		   // Returns EventError / throws on overrun (strict determinism)
	DropOldestCounted, // Tracks dropped counts explicitly without silent loss
};

struct EventBusConfig {
	uint32_t defaultRingCapacity = 256u;
	uint32_t maxWakeDomains = static_cast<uint32_t>( kMaxWakeDomains );
	uint32_t maxConcurrentProducers = static_cast<uint32_t>( kMaxConcurrentProducers );
	uint32_t stagingChunkBytes = 512u;
	uint32_t overflowSlabChunks = 64u;
	uint32_t maxOverflowSlabs = 16u;
	uint32_t minBaseStagingChunks = 32u;
	uint32_t extraBaseStagingChunks = 16u;
	OverflowPolicy defaultOverflowPolicy = OverflowPolicy::StrictFail;

	[[nodiscard]] static engine::core::ConfigResult<EventBusConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EventBusConfig cfg{};
		cfg.defaultRingCapacity = r.requirePowerOfTwoUint( "default_ring_capacity", 2u );
		cfg.maxWakeDomains = r.requireUintAtLeast( "max_wake_domains", 1u, 65535u );
		cfg.maxConcurrentProducers = r.requireUintAtLeast( "max_concurrent_producers", 1u );
		cfg.stagingChunkBytes = r.requireUintAtLeast( "staging_chunk_bytes", 128u );
		cfg.overflowSlabChunks = r.requirePowerOfTwoUint( "overflow_slab_chunks", 1u );
		cfg.maxOverflowSlabs = r.requireUintAtLeast( "max_overflow_slabs", 1u );
		cfg.minBaseStagingChunks = r.requireUintAtLeast( "min_base_staging_chunks", 1u );
		cfg.extraBaseStagingChunks = r.requireUintAtLeast( "extra_base_staging_chunks", 0u );
		const std::string policyStr = r.requireString( "default_overflow_policy" );
		if ( policyStr == "strict_fail" ) {
			cfg.defaultOverflowPolicy = OverflowPolicy::StrictFail;
		} else if ( policyStr == "drop_oldest_counted" ) {
			cfg.defaultOverflowPolicy = OverflowPolicy::DropOldestCounted;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_overflow_policy",
					"expected one of: strict_fail, drop_oldest_counted" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EventBusConfig>( std::move( st ).error() );
		return engine::core::configOk<EventBusConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EventBusConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EventBusConfig>( "Core/EventBus" );
	}
};

namespace detail {

inline constexpr uint32_t kSpillLane = UINT32_MAX;
inline constexpr uint32_t kNoChunk = UINT32_MAX;
inline constexpr size_t kChunkBytes = 512;
inline constexpr size_t kChunkHeaderBytes = 16;
inline constexpr size_t kChunkPayloadBytes = kChunkBytes - kChunkHeaderBytes;
inline constexpr uint32_t kLaneMaskWords = 4u;
inline constexpr uint32_t kMaxFastProducerLanes = kLaneMaskWords * 64u; // 256 lock-free fast lanes + spill

inline std::atomic<size_t> nextEventType{ 0 };

// Lock-free 256-slot (4x64) thread-lane lease pool (Fix Bug B6).
// Word 0 (lanes 0..63) is preferred first for L1 locality; threads beyond an
// EventBus's configured `max_concurrent_producers` (or > 256 simultaneous live
// producers) cleanly use atomic spill fallback with ZERO aliasing or drops.
struct LanePool {
	struct alignas( kCacheLineBytes ) MaskWord {
		std::atomic<uint64_t> freeMask{ ~uint64_t( 0 ) };
	};
	std::array<MaskWord, kLaneMaskWords> words{};
	alignas( kCacheLineBytes ) std::atomic<uint32_t> nextHint{ 0 };

	uint32_t acquire() noexcept {
		const uint32_t start = nextHint.fetch_add( 1, std::memory_order_relaxed ) & 63u;
		for ( uint32_t w = 0u; w < kLaneMaskWords; ++w ) {
			auto& atom = words[w].freeMask;
			uint64_t mask = atom.load( std::memory_order_acquire );
			while ( mask != 0 ) {
				const uint64_t rotated = std::rotr( mask, int( start ) );
				const uint32_t offset = uint32_t( std::countr_zero( rotated ) );
				const uint32_t bitIdx = ( start + offset ) & 63u;
				const uint64_t bit = uint64_t( 1 ) << bitIdx;
				if ( atom.compare_exchange_weak( mask, mask & ~bit, std::memory_order_acq_rel,
												 std::memory_order_acquire ) ) {
					return ( w << 6u ) | bitIdx;
				}
			}
		}
		return kSpillLane;
	}

	void release( uint32_t lane ) noexcept {
		if ( lane < kMaxFastProducerLanes ) {
			words[lane >> 6u].freeMask.fetch_or( uint64_t( 1 ) << ( lane & 63u ), std::memory_order_release );
		}
	}
};

inline LanePool gLanePool{};

struct LaneLease {
	uint32_t index = kSpillLane;
	LaneLease() noexcept : index( gLanePool.acquire() ) {}
	~LaneLease() noexcept { gLanePool.release( index ); }
	LaneLease( const LaneLease& ) = delete;
	LaneLease& operator=( const LaneLease& ) = delete;
};

inline uint32_t currentWorkerLane() noexcept {
	static thread_local LaneLease lease{};
	return lease.index;
}

template <class Payload> size_t eventSlot() noexcept {
	static const size_t id = nextEventType.fetch_add( 1, std::memory_order_relaxed );
	return id;
}

template <class Payload> constexpr size_t defaultCapacity() noexcept {
	if constexpr ( requires { Payload::kRingCapacity; } )
		return Payload::kRingCapacity;
	else
		return 256;
}

// 128B-cache-line-aligned staging chunk shared across all channels on an EventBus.
// Exclusive to one producer lane during a wave; reclaimed in O(1) at flush().
struct alignas( kCacheLineBytes ) RawStagingChunk {
	uint32_t count = 0;
	uint32_t nextChunk = kNoChunk;
	uint32_t cumulativeCount = 0;
	uint32_t ordered = 1;
	alignas( 16 ) std::byte storage[kChunkPayloadBytes];
};
static_assert( sizeof( RawStagingChunk ) == kChunkBytes );
static_assert( alignof( RawStagingChunk ) == kCacheLineBytes );

// Compact 24-byte causal sort key referencing a staged envelope inside chunkPool or largeSpill.
// Shrinks shared merge-sort scratch by 3.7x (90 KiB -> 24 KiB at Cap=512) AND cuts sort bandwidth!
struct SortEntry {
	SimTimeNs simTimeNs = 0;
	uint32_t targetIndex = 0;
	uint32_t targetGen = 0;
	DomainId sourceDomain = 0;
	uint16_t localOrder = 0;
	uint32_t sourceSlot = 0; // (chunkIdx << 8u) | itemIdx  (or largeSpill index)

	static bool causalLess( const SortEntry& a, const SortEntry& b ) noexcept {
		if ( a.simTimeNs != b.simTimeNs )
			return a.simTimeNs < b.simTimeNs;
		if ( a.sourceDomain != b.sourceDomain )
			return a.sourceDomain < b.sourceDomain;
		if ( a.localOrder != b.localOrder )
			return a.localOrder < b.localOrder;
		if ( a.targetIndex != b.targetIndex )
			return a.targetIndex < b.targetIndex;
		return a.targetGen < b.targetGen;
	}
};
static_assert( sizeof( SortEntry ) == 24 );

// Lock-free multi-slab chunk pool: tight Slab 0 pre-allocated during channel registration
// (0 hot-path allocations for full-capacity single-wave bursts!) plus lock-free demand-grown
// overflow slabs whose chunk count & slab ceiling come directly from EventBusConfig.
struct StagingChunkPool {
	uint32_t overflowSlabShift = 6u;
	uint32_t overflowSlabChunks = 64u;
	uint32_t overflowSlabMask = 63u;
	uint32_t maxOverflowSlabs = 16u;
	uint32_t minBaseChunks = 32u;
	uint32_t extraBaseChunks = 16u;
	uint32_t stagingChunkBytesHint = 512u;

	alignas( kCacheLineBytes ) std::atomic<uint32_t> nextFree{ 0 };
	std::vector<RawStagingChunk> slab0{};
	std::unique_ptr<std::atomic<RawStagingChunk*>[]> overflowSlabs{};
	size_t maxBaseChunks = 0;
	uint64_t totalChunkCap = 0;

	void updateTotalChunkCap() noexcept {
		totalChunkCap =
			uint64_t( slab0.size() ) + uint64_t( maxOverflowSlabs ) * uint64_t( overflowSlabChunks );
	}

	explicit StagingChunkPool( const EventBusConfig& cfg = {} ) {
		const uint32_t slabChunks =
			( cfg.overflowSlabChunks >= 1u && std::has_single_bit( cfg.overflowSlabChunks ) )
				? cfg.overflowSlabChunks
				: 64u;
		overflowSlabChunks = slabChunks;
		overflowSlabShift = uint32_t( std::countr_zero( slabChunks ) );
		overflowSlabMask = slabChunks - 1u;
		maxOverflowSlabs = std::max<uint32_t>( cfg.maxOverflowSlabs, 1u );
		minBaseChunks = std::max<uint32_t>( cfg.minBaseStagingChunks, 1u );
		extraBaseChunks = cfg.extraBaseStagingChunks;
		stagingChunkBytesHint = std::max<uint32_t>( cfg.stagingChunkBytes, uint32_t( kChunkBytes ) );
		overflowSlabs = std::make_unique<std::atomic<RawStagingChunk*>[]>( maxOverflowSlabs );
		for ( uint32_t i = 0u; i < maxOverflowSlabs; ++i )
			overflowSlabs[i].store( nullptr, std::memory_order_relaxed );
		updateTotalChunkCap();
	}
	StagingChunkPool( const StagingChunkPool& ) = delete;
	StagingChunkPool& operator=( const StagingChunkPool& ) = delete;
	~StagingChunkPool() {
		if ( overflowSlabs ) {
			for ( uint32_t i = 0u; i < maxOverflowSlabs; ++i ) {
				RawStagingChunk* p = overflowSlabs[i].load( std::memory_order_relaxed );
				delete[] p;
			}
		}
	}

	void reserveForChannel( size_t capacity, size_t itemsPerChunk ) {
		if ( itemsPerChunk == 0 )
			return;
		const size_t base = ( capacity + itemsPerChunk - 1 ) / itemsPerChunk;
		if ( base > maxBaseChunks )
			maxBaseChunks = base;
		const size_t minFromHint =
			( size_t( minBaseChunks ) * size_t( stagingChunkBytesHint ) + kChunkBytes - 1u ) / kChunkBytes;
		const size_t desired = std::max<size_t>( maxBaseChunks + size_t( extraBaseChunks ), minFromHint );
		if ( slab0.size() < desired ) {
			slab0.resize( desired );
			updateTotalChunkCap();
		}
	}

	uint32_t allocChunk() noexcept {
		// Prevent uint32_t wraparound back into active slab0 slots under sustained overflow bursts.
		if ( uint64_t( nextFree.load( std::memory_order_relaxed ) ) >= totalChunkCap ) [[unlikely]]
			return kNoChunk;
		const uint32_t idx = nextFree.fetch_add( 1, std::memory_order_relaxed );
		const uint32_t baseSize = uint32_t( slab0.size() );
		if ( idx < baseSize ) [[likely]]
			return idx;
		const uint32_t rem = idx - baseSize;
		const uint32_t s = rem >> overflowSlabShift;
		if ( s >= maxOverflowSlabs ) [[unlikely]]
			return kNoChunk;
		if ( !overflowSlabs[s].load( std::memory_order_acquire ) ) {
			auto* fresh = new ( std::nothrow ) RawStagingChunk[overflowSlabChunks]();
			if ( !fresh )
				return kNoChunk;
			RawStagingChunk* expected = nullptr;
			if ( !overflowSlabs[s].compare_exchange_strong( expected, fresh, std::memory_order_acq_rel,
															std::memory_order_acquire ) ) {
				delete[] fresh;
			}
		}
		return idx;
	}

	RawStagingChunk& chunkAt( uint32_t idx ) noexcept {
		const uint32_t baseSize = uint32_t( slab0.size() );
		if ( idx < baseSize ) [[likely]]
			return slab0[idx];
		const uint32_t rem = idx - baseSize;
		return overflowSlabs[rem >> overflowSlabShift].load(
			std::memory_order_acquire )[rem & overflowSlabMask];
	}

	const RawStagingChunk& chunkAt( uint32_t idx ) const noexcept {
		const uint32_t baseSize = uint32_t( slab0.size() );
		if ( idx < baseSize ) [[likely]]
			return slab0[idx];
		const uint32_t rem = idx - baseSize;
		return overflowSlabs[rem >> overflowSlabShift].load(
			std::memory_order_acquire )[rem & overflowSlabMask];
	}

	void reset() noexcept { nextFree.store( 0, std::memory_order_release ); }

	size_t capacityBytes() const noexcept {
		size_t total = slab0.size() * sizeof( RawStagingChunk ) +
					   size_t( maxOverflowSlabs ) * sizeof( std::atomic<RawStagingChunk*> );
		if ( overflowSlabs ) {
			for ( uint32_t i = 0u; i < maxOverflowSlabs; ++i ) {
				if ( overflowSlabs[i].load( std::memory_order_acquire ) != nullptr )
					total += size_t( overflowSlabChunks ) * sizeof( RawStagingChunk );
			}
		}
		return total;
	}
};

struct alignas( kCacheLineBytes ) ProducerCache {
	uint64_t epoch = 0;
	uint32_t channelId = UINT32_MAX;
	uint32_t lastChunk = kNoChunk;
};

struct LaneList {
	uint32_t firstChunk = kNoChunk;
	uint32_t lastChunk = kNoChunk;
};

struct BusSharedState {
	alignas( kCacheLineBytes ) std::atomic<uint64_t> dirtyChannels{ 0 };
	std::atomic<bool> dirtyOverflow{ false };
	alignas( kCacheLineBytes ) std::atomic<uint64_t> flushEpoch{ 1 };
	EventBusConfig config{};
	uint32_t activeProducerLanes = static_cast<uint32_t>( kMaxConcurrentProducers );
	uint32_t activeMaskWords = 1u;
	StagingChunkPool chunkPool{};
	std::unique_ptr<ProducerCache[]> producerCache{};
	std::vector<SortEntry> sortScratch{};

	explicit BusSharedState( const EventBusConfig& cfg = {} )
		: config( cfg ),
		  activeProducerLanes( std::clamp<uint32_t>( cfg.maxConcurrentProducers, 1u, kMaxFastProducerLanes ) ),
		  activeMaskWords( ( activeProducerLanes + 63u ) >> 6u ), chunkPool( cfg ),
		  producerCache( std::make_unique<ProducerCache[]>( activeProducerLanes ) ) {}

	void reserveForChannel( size_t capacity, size_t /*envelopeBytes*/, size_t /*envelopeAlign*/,
							size_t itemsPerChunk ) {
		chunkPool.reserveForChannel( capacity, itemsPerChunk );
		const size_t scratchNeed = 2u * capacity;
		if ( sortScratch.size() < scratchNeed )
			sortScratch.resize( scratchNeed );
	}

	size_t memoryBytes() const noexcept {
		return sizeof( BusSharedState ) + size_t( activeProducerLanes ) * sizeof( ProducerCache ) +
			   chunkPool.capacityBytes() + sortScratch.capacity() * sizeof( SortEntry );
	}
};

struct ChannelBase;

struct ChannelSnapshotHeader {
	uint32_t channelIndex = 0;
	uint32_t envelopeSize = 0;
	uint32_t ringCapacity = 0;
	uint32_t committedCount = 0;
	uint32_t stagedCount = 0;
	uint32_t extraWakeDomainCount = 0;
	uint32_t dataOffset = 0;
	uint64_t committedSerial = 0;
	uint64_t droppedCount = 0;
	uint64_t wakeDomains = 0;
	OverflowPolicy policy = OverflowPolicy::StrictFail;
	std::unique_ptr<ChannelBase> ( *createEmpty )( OverflowPolicy, BusSharedState*, size_t, size_t ) = nullptr;
	void ( *reserveOnBus )( BusSharedState&, size_t ) = nullptr;
};

struct ChannelBase {
	virtual ~ChannelBase() = default;
	virtual std::unique_ptr<ChannelBase> clone() const = 0;
	virtual FlushWakeup flush( uint64_t& globalSequence ) = 0;
	virtual void reset() noexcept = 0;
	virtual void addWakeDomain( DomainId domain ) = 0;
	virtual void removeWakeDomain( DomainId domain ) noexcept = 0;
	virtual uint64_t wakeMask() const noexcept = 0;
	virtual std::span<const DomainId> extraWakeDomainList() const noexcept = 0;
	virtual size_t capacity() const noexcept = 0;
	virtual uint64_t writeSerial() const noexcept = 0;
	virtual uint64_t droppedEvents() const noexcept = 0;
	virtual uint64_t mixDigest( uint64_t hash ) const noexcept = 0;
	virtual void writeSnapshot( ChannelSnapshotHeader& hdr, std::vector<std::byte>& outBytes ) const = 0;
	virtual void restoreSnapshot( const ChannelSnapshotHeader& hdr, const std::byte* data ) = 0;
	virtual size_t channelMemoryBytes() const noexcept = 0;
};

struct EmptyStorage {};

} // namespace detail

// Compact per-channel commit ring + bus-pooled 128B-isolated producer chunk staging.
// Parallel worker jobs on all 18 M5 Max cores publish into exclusively-leased
// thread-local lanes with ZERO cross-core contention and ZERO heap allocations!
// At wave barriers, flush() commits single ordered lanes directly into ring (Fast Path 1),
// insertion-sorts n <= 32 in-place (Fast Path 2), or bottom-up stable merge-sorts using
// the bus's pre-reserved scratch buffer with ZERO heap allocations (Fix Bug B5).
namespace detail {

// Payload-typed event channel whose ring capacity is runtime-sized (power of two >= 2).
// Storing one canonical TypedEventChannel<Payload> per event slot eliminates any
// mismatched-Capacity static_cast UB when callers register with an explicit Capacity
// (e.g. registerEvent<Ev, 4>) and later publish/drain with the default template parameter.
template <class Payload> class TypedEventChannel : public ChannelBase {
	using Envelope = EventEnvelope<Payload>;
	static_assert( std::is_trivially_copyable_v<Envelope>, "EventEnvelope must be trivially copyable" );
	static_assert( std::is_trivially_destructible_v<Envelope>, "EventEnvelope must be trivially destructible" );

	static constexpr bool kFitsInChunk =
		( sizeof( Envelope ) <= detail::kChunkPayloadBytes ) && ( alignof( Envelope ) <= 16 );
	static constexpr size_t kItemsPerChunk =
		kFitsInChunk ? ( detail::kChunkPayloadBytes / sizeof( Envelope ) ) : 0;
	static_assert( !kFitsInChunk || kItemsPerChunk <= 256u,
				   "EventChannel sourceSlot packs item index into low 8 bits" );
	using LargeSpillStorage = std::conditional_t<kFitsInChunk, detail::EmptyStorage, std::vector<Envelope>>;

	std::unique_ptr<Envelope[]> ring{};
	size_t ringCap = detail::defaultCapacity<Payload>();
	size_t ringMask = detail::defaultCapacity<Payload>() - 1u;
	uint32_t maxWakeDom = static_cast<uint32_t>( kMaxWakeDomains );
	uint32_t activeProducerLanes = static_cast<uint32_t>( kMaxConcurrentProducers );
	uint32_t activeMaskWords = 1u;
	std::unique_ptr<detail::LaneList[]> laneHeads{};
	std::unique_ptr<detail::BusSharedState> ownedShared{};
	detail::BusSharedState* shared = nullptr;
	size_t channelId = 0;
	std::array<std::atomic<uint64_t>, detail::kLaneMaskWords> activeLaneMasks{};
	uint64_t committedSerial = 0;
	uint64_t wakeDomains = 0;
	std::vector<DomainId> extraWakeDomains{};
	std::atomic<uint64_t> droppedCount{ 0 };
	uint32_t spillFirstChunk = detail::kNoChunk;
	uint32_t spillLastChunk = detail::kNoChunk;
	uint32_t spillCount = 0;
	std::atomic<bool> spillActive{ false };
	std::atomic_flag spillLock{};
	OverflowPolicy policy = OverflowPolicy::StrictFail;
	[[no_unique_address]] LargeSpillStorage largeSpill{};

	static size_t validateRingCapacity( size_t cap ) {
		if ( cap < 2u || ( cap & ( cap - 1u ) ) != 0u )
			throw std::invalid_argument( "EventChannel ring capacity must be a power of two >= 2" );
		return cap;
	}

	void initChannelStorage( size_t cap ) {
		ringCap = validateRingCapacity( cap );
		ringMask = ringCap - 1u;
		ring = std::make_unique<Envelope[]>( ringCap );
		if ( shared ) {
			maxWakeDom = std::max<uint32_t>( shared->config.maxWakeDomains, 1u );
			activeProducerLanes = shared->activeProducerLanes;
			activeMaskWords = shared->activeMaskWords;
		}
		laneHeads = std::make_unique<detail::LaneList[]>( activeProducerLanes );
		for ( auto& m : activeLaneMasks )
			m.store( 0u, std::memory_order_relaxed );
		if constexpr ( !kFitsInChunk )
			largeSpill.resize( ringCap );
	}

	static bool causalLess( const Envelope& a, const Envelope& b ) noexcept {
		if ( a.simTimeNs != b.simTimeNs )
			return a.simTimeNs < b.simTimeNs;
		if ( a.sourceDomain != b.sourceDomain )
			return a.sourceDomain < b.sourceDomain;
		if ( a.localOrder != b.localOrder )
			return a.localOrder < b.localOrder;
		if ( a.target.index != b.target.index )
			return a.target.index < b.target.index;
		return a.target.generation < b.target.generation;
	}

	static void writeChunkItem( detail::RawStagingChunk& chunk, uint32_t idx, const Envelope& env ) noexcept {
		std::memcpy( chunk.storage + size_t( idx ) * sizeof( Envelope ), &env, sizeof( Envelope ) );
	}

	static Envelope readChunkItem( const detail::RawStagingChunk& chunk, uint32_t idx ) noexcept {
		Envelope out{};
		std::memcpy( &out, chunk.storage + size_t( idx ) * sizeof( Envelope ), sizeof( Envelope ) );
		return out;
	}

	static void stableInsertionSort( detail::SortEntry* data, uint32_t n ) noexcept {
		for ( uint32_t i = 1; i < n; ++i ) {
			const detail::SortEntry key = data[i];
			uint32_t j = i;
			while ( j > 0 && detail::SortEntry::causalLess( key, data[j - 1] ) ) {
				data[j] = data[j - 1];
				--j;
			}
			data[j] = key;
		}
	}

	// Zero-allocation bottom-up stable merge sort over compact 24 B SortEntry keys.
	static detail::SortEntry* stableBottomUpMergeSort( detail::SortEntry* a, detail::SortEntry* b,
													   uint32_t n ) noexcept {
		constexpr size_t kRun = 16;
		const size_t total = size_t( n );
		for ( size_t start = 0; start < total; start += kRun ) {
			const uint32_t len = uint32_t( std::min( kRun, total - start ) );
			stableInsertionSort( a + start, len );
		}
		detail::SortEntry* src = a;
		detail::SortEntry* dst = b;
		for ( size_t width = kRun; width < total; width <<= 1 ) {
			const size_t step = width << 1;
			for ( size_t left = 0; left < total; left += step ) {
				const size_t mid = std::min( left + width, total );
				const size_t right = std::min( left + step, total );
				if ( mid >= right || !detail::SortEntry::causalLess( src[mid], src[mid - 1] ) ) {
					std::memcpy( dst + left, src + left, ( right - left ) * sizeof( detail::SortEntry ) );
					continue;
				}
				size_t i = left;
				size_t j = mid;
				size_t k = left;
				while ( i < mid && j < right ) {
					if ( detail::SortEntry::causalLess( src[j], src[i] ) ) {
						dst[k++] = src[j++];
					} else {
						dst[k++] = src[i++];
					}
				}
				if ( i < mid ) {
					std::memcpy( dst + k, src + i, ( mid - i ) * sizeof( detail::SortEntry ) );
				} else if ( j < right ) {
					std::memcpy( dst + k, src + j, ( right - j ) * sizeof( detail::SortEntry ) );
				}
			}
			std::swap( src, dst );
		}
		return src;
	}

	static detail::SortEntry makeSortEntry( const Envelope& env, uint32_t sourceSlot ) noexcept {
		return detail::SortEntry{ env.simTimeNs,	env.target.index, env.target.generation,
								  env.sourceDomain, env.localOrder,	  sourceSlot };
	}

	void markBusDirty() noexcept {
		if ( !shared )
			return;
		if ( channelId < 64 ) {
			shared->dirtyChannels.fetch_or( uint64_t( 1 ) << channelId, std::memory_order_release );
		} else {
			shared->dirtyOverflow.store( true, std::memory_order_release );
		}
	}

	fx::Result<fx::Unit, EventError> handleStagingOverflow() noexcept {
		if ( policy == OverflowPolicy::StrictFail )
			return fx::Result<fx::Unit, EventError>::failure( EventError::StagingOverflow );
		droppedCount.fetch_add( 1, std::memory_order_relaxed );
		return fx::Result<fx::Unit, EventError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, EventError> tryStageSpill( const Envelope& env ) noexcept {
		// TTAS spinlock keeps waiting ARM64 cores in Shared cache state instead of storming Exclusive lines.
		while ( spillLock.test_and_set( std::memory_order_acquire ) ) {
			while ( spillLock.test( std::memory_order_relaxed ) ) {
#if defined( __aarch64__ )
				asm volatile( "yield" ::: "memory" );
#elif defined( __x86_64__ ) || defined( _M_X64 )
				asm volatile( "pause" ::: "memory" );
#endif
			}
		}
		if ( policy == OverflowPolicy::StrictFail && spillCount >= ringCap ) {
			spillLock.clear( std::memory_order_release );
			return handleStagingOverflow();
		}
		if constexpr ( kFitsInChunk ) {
			uint32_t c = spillLastChunk;
			if ( c == detail::kNoChunk || shared->chunkPool.chunkAt( c ).count >= kItemsPerChunk ) {
				const uint32_t nextC = shared->chunkPool.allocChunk();
				if ( nextC == detail::kNoChunk ) {
					spillLock.clear( std::memory_order_release );
					return handleStagingOverflow();
				}
				auto& nc = shared->chunkPool.chunkAt( nextC );
				nc.count = 0;
				nc.nextChunk = detail::kNoChunk;
				nc.cumulativeCount = spillCount;
				nc.ordered = 1;
				if ( c != detail::kNoChunk )
					shared->chunkPool.chunkAt( c ).nextChunk = nextC;
				else
					spillFirstChunk = nextC;
				spillLastChunk = nextC;
				c = nextC;
			}
			auto& chunk = shared->chunkPool.chunkAt( c );
			writeChunkItem( chunk, chunk.count, env );
			++chunk.count;
			++spillCount;
			chunk.cumulativeCount = spillCount;
		} else {
			if ( spillCount >= largeSpill.size() ) {
				try {
					largeSpill.resize( std::max<size_t>( largeSpill.size() * 2u, size_t( spillCount ) + 1u ) );
				} catch ( ... ) {
					spillLock.clear( std::memory_order_release );
					return handleStagingOverflow();
				}
			}
			largeSpill[spillCount++] = env;
		}
		const bool wasEmpty = !spillActive.exchange( true, std::memory_order_release );
		if ( wasEmpty )
			markBusDirty();
		spillLock.clear( std::memory_order_release );
		return fx::Result<fx::Unit, EventError>::success( fx::Unit{} );
	}

	void resetStaging() noexcept {
		for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
			uint64_t dirty = activeLaneMasks[w].exchange( 0, std::memory_order_acq_rel );
			while ( dirty ) {
				const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
				dirty &= dirty - 1;
				laneHeads[laneIdx] = {};
			}
		}
		spillActive.store( false, std::memory_order_release );
		spillFirstChunk = detail::kNoChunk;
		spillLastChunk = detail::kNoChunk;
		spillCount = 0;
	}

	std::pair<detail::SortEntry*, detail::SortEntry*> acquireScratchPair( size_t minCount = 0u ) {
		const size_t half = std::max( ringCap, minCount );
		const size_t required = 2u * half;
		if ( shared->sortScratch.size() < required ) [[unlikely]]
			shared->sortScratch.resize( required );
		detail::SortEntry* base = shared->sortScratch.data();
		return { base, base + half };
	}

public:
	static void reserveOnBus( detail::BusSharedState& state,
							  size_t runtimeCapacity = detail::defaultCapacity<Payload>() ) {
		state.reserveForChannel( runtimeCapacity, sizeof( Envelope ), alignof( Envelope ), kItemsPerChunk );
	}

	static std::unique_ptr<detail::ChannelBase>
	createEmpty( OverflowPolicy overflowPolicy, detail::BusSharedState* busShared, size_t id,
				 size_t runtimeCapacity = detail::defaultCapacity<Payload>() ) {
		return std::make_unique<TypedEventChannel>( overflowPolicy, busShared, id, runtimeCapacity );
	}

	explicit TypedEventChannel( OverflowPolicy overflowPolicy = OverflowPolicy::StrictFail,
								size_t runtimeCapacity = detail::defaultCapacity<Payload>() )
		: ownedShared( std::make_unique<detail::BusSharedState>() ), shared( ownedShared.get() ),
		  channelId( 0 ), policy( overflowPolicy ) {
		initChannelStorage( runtimeCapacity );
		reserveOnBus( *shared, ringCap );
	}

	TypedEventChannel( OverflowPolicy overflowPolicy, detail::BusSharedState* busShared, size_t id,
					   size_t runtimeCapacity = detail::defaultCapacity<Payload>() )
		: shared( busShared ), channelId( id ), policy( overflowPolicy ) {
		initChannelStorage( runtimeCapacity );
	}

	TypedEventChannel( const TypedEventChannel& src )
		: ownedShared(
			  std::make_unique<detail::BusSharedState>( src.shared ? src.shared->config : EventBusConfig{} ) ),
		  shared( ownedShared.get() ), channelId( src.channelId ), policy( src.policy ) {
		initChannelStorage( src.ringCap );
		reserveOnBus( *shared, ringCap );
		detail::ChannelSnapshotHeader hdr{};
		std::vector<std::byte> bytes{};
		src.writeSnapshot( hdr, bytes );
		restoreSnapshot( hdr, bytes.data() );
	}

	std::unique_ptr<detail::ChannelBase> clone() const override {
		return std::make_unique<TypedEventChannel>( *this );
	}

	void setOverflowPolicy( OverflowPolicy p ) noexcept { policy = p; }
	OverflowPolicy overflowPolicy() const noexcept { return policy; }

	// Wait-free per-worker staging publish: zero cross-core cache-line bouncing, zero heap allocs!
	fx::Result<fx::Unit, EventError> tryStage( SimTimeNs simTimeNs, DomainId sourceDomain, Entity target,
											   const Payload& payload, uint16_t localOrder = 0,
											   uint32_t flags = 0 ) noexcept {
		const Envelope env{ simTimeNs, 0, sourceDomain, localOrder, flags, target, payload };
		if constexpr ( !kFitsInChunk ) {
			return tryStageSpill( env );
		} else {
			const uint32_t laneIdx = detail::currentWorkerLane();
			if ( laneIdx >= activeProducerLanes ) [[unlikely]]
				return tryStageSpill( env );

			auto& cache = shared->producerCache[laneIdx];
			const uint64_t epoch = shared->flushEpoch.load( std::memory_order_acquire );
			uint32_t tailChunk = detail::kNoChunk;
			if ( cache.epoch == epoch && cache.channelId == uint32_t( channelId ) ) [[likely]] {
				tailChunk = cache.lastChunk;
			} else {
				tailChunk = laneHeads[laneIdx].lastChunk;
			}

			if ( tailChunk != detail::kNoChunk ) {
				auto& chunk = shared->chunkPool.chunkAt( tailChunk );
				if ( policy == OverflowPolicy::StrictFail && chunk.cumulativeCount >= ringCap ) [[unlikely]]
					return handleStagingOverflow();
				if ( chunk.count < kItemsPerChunk ) [[likely]] {
					if ( chunk.ordered && chunk.count > 0 ) {
						const Envelope prev = readChunkItem( chunk, chunk.count - 1 );
						if ( causalLess( env, prev ) )
							chunk.ordered = 0;
					}
					writeChunkItem( chunk, chunk.count, env );
					++chunk.count;
					++chunk.cumulativeCount;
					cache.epoch = epoch;
					cache.channelId = uint32_t( channelId );
					cache.lastChunk = tailChunk;
					return fx::Result<fx::Unit, EventError>::success( fx::Unit{} );
				}

				const uint32_t newChunk = shared->chunkPool.allocChunk();
				if ( newChunk == detail::kNoChunk ) [[unlikely]]
					return handleStagingOverflow();
				auto& nc = shared->chunkPool.chunkAt( newChunk );
				nc.count = 1;
				nc.nextChunk = detail::kNoChunk;
				nc.cumulativeCount = chunk.cumulativeCount + 1;
				nc.ordered =
					( chunk.count > 0 && causalLess( env, readChunkItem( chunk, chunk.count - 1 ) ) ) ? 0u : 1u;
				writeChunkItem( nc, 0, env );
				chunk.nextChunk = newChunk;
				laneHeads[laneIdx].lastChunk = newChunk;
				cache.epoch = epoch;
				cache.channelId = uint32_t( channelId );
				cache.lastChunk = newChunk;
				return fx::Result<fx::Unit, EventError>::success( fx::Unit{} );
			}

			const uint32_t newChunk = shared->chunkPool.allocChunk();
			if ( newChunk == detail::kNoChunk ) [[unlikely]]
				return handleStagingOverflow();
			auto& nc = shared->chunkPool.chunkAt( newChunk );
			nc.count = 1;
			nc.nextChunk = detail::kNoChunk;
			nc.cumulativeCount = 1;
			nc.ordered = 1;
			writeChunkItem( nc, 0, env );
			laneHeads[laneIdx].firstChunk = newChunk;
			laneHeads[laneIdx].lastChunk = newChunk;
			cache.epoch = epoch;
			cache.channelId = uint32_t( channelId );
			cache.lastChunk = newChunk;
			const uint32_t wordIdx = laneIdx >> 6u;
			const uint64_t prevActive = activeLaneMasks[wordIdx].fetch_or( uint64_t( 1 ) << ( laneIdx & 63u ),
																		   std::memory_order_release );
			if ( prevActive == 0 )
				markBusDirty();
			return fx::Result<fx::Unit, EventError>::success( fx::Unit{} );
		}
	}

	void stage( SimTimeNs simTimeNs, DomainId sourceDomain, Entity target, const Payload& payload,
				uint16_t localOrder = 0, uint32_t flags = 0 ) {
		auto r = tryStage( simTimeNs, sourceDomain, target, payload, localOrder, flags );
		if ( !r )
			throw std::length_error( "EventChannel worker staging lane exhausted" );
	}

	// Single-threaded immediate commit (bypasses waiting for a wave barrier).
	uint64_t commitImmediate( SimTimeNs simTimeNs, DomainId sourceDomain, Entity target, const Payload& payload,
							  uint64_t& globalSequence, uint32_t flags = 0 ) noexcept {
		const uint64_t seq = ++globalSequence;
		ring[committedSerial & ringMask] = Envelope{ simTimeNs, seq, sourceDomain, 0, flags, target, payload };
		++committedSerial;
		return seq;
	}

	FlushWakeup flush( uint64_t& globalSequence ) override {
		std::array<uint64_t, detail::kLaneMaskWords> dirtyWords{};
		uint64_t anyDirty = 0u;
		uint32_t totalActiveLanes = 0u;
		uint32_t singleLaneIdx = 0u;
		for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
			const uint64_t d = activeLaneMasks[w].exchange( 0, std::memory_order_acq_rel );
			dirtyWords[w] = d;
			anyDirty |= d;
			if ( d != 0u ) {
				const uint32_t bits = uint32_t( std::popcount( d ) );
				if ( bits == 1u && totalActiveLanes == 0u )
					singleLaneIdx = ( w << 6u ) | uint32_t( std::countr_zero( d ) );
				totalActiveLanes += bits;
			}
		}
		const bool hasSpill = spillActive.exchange( false, std::memory_order_acq_rel );
		if ( anyDirty == 0u && !hasSpill )
			return {};

		auto finishStandalone = [&]() noexcept {
			if ( ownedShared ) {
				ownedShared->dirtyChannels.store( 0, std::memory_order_release );
				ownedShared->dirtyOverflow.store( false, std::memory_order_release );
				ownedShared->chunkPool.reset();
				ownedShared->flushEpoch.fetch_add( 1, std::memory_order_release );
			}
		};

		// Fast Path 1: single active producer lane already monotonically ordered -> direct commit to ring!
		if constexpr ( kFitsInChunk ) {
			if ( !hasSpill && totalActiveLanes == 1u ) {
				const uint32_t laneIdx = singleLaneIdx;
				const detail::LaneList lane = laneHeads[laneIdx];
				laneHeads[laneIdx] = {};
				if ( lane.firstChunk == detail::kNoChunk ) {
					finishStandalone();
					return {};
				}

				uint32_t total = 0;
				bool allOrdered = true;
				for ( uint32_t c = lane.firstChunk; c != detail::kNoChunk; ) {
					const auto& chunk = shared->chunkPool.chunkAt( c );
					total += chunk.count;
					if ( chunk.ordered == 0 )
						allOrdered = false;
					c = chunk.nextChunk;
				}
				if ( total == 0 ) {
					finishStandalone();
					return {};
				}

				if ( allOrdered && total <= ringCap ) {
					const Envelope firstEnv = readChunkItem( shared->chunkPool.chunkAt( lane.firstChunk ), 0 );
					const SimTimeNs earliest = firstEnv.simTimeNs;
					for ( uint32_t c = lane.firstChunk; c != detail::kNoChunk; ) {
						const auto& chunk = shared->chunkPool.chunkAt( c );
						const uint32_t n = chunk.count;
						for ( uint32_t i = 0; i < n; ++i ) {
							Envelope& dst = ring[committedSerial & ringMask];
							std::memcpy( &dst, chunk.storage + size_t( i ) * sizeof( Envelope ),
										 sizeof( Envelope ) );
							dst.sequence = ++globalSequence;
							++committedSerial;
						}
						c = chunk.nextChunk;
					}
					finishStandalone();
					return FlushWakeup{ wakeDomains, earliest, total, extraWakeDomainList() };
				}

				// Single lane unsorted or oversized: collect all staged events, causally sort first,
				// then drop oldest prefix under DropOldestCounted (or throw under StrictFail).
				if ( total > ringCap && policy == OverflowPolicy::StrictFail ) {
					droppedCount.fetch_add( total - ringCap, std::memory_order_relaxed );
					finishStandalone();
					throw std::length_error( "EventChannel merge buffer exhausted" );
				}
				auto [bufA, bufB] = acquireScratchPair( total );
				uint32_t copied = 0;
				for ( uint32_t c = lane.firstChunk; c != detail::kNoChunk; ) {
					const auto& chunk = shared->chunkPool.chunkAt( c );
					const uint32_t n = chunk.count;
					for ( uint32_t i = 0; i < n; ++i ) {
						const Envelope env = readChunkItem( chunk, i );
						bufA[copied++] = makeSortEntry( env, ( c << 8u ) | i );
					}
					c = chunk.nextChunk;
				}
				if ( copied == 0 ) {
					finishStandalone();
					return {};
				}
				detail::SortEntry* sorted = bufA;
				if ( !allOrdered && copied > 1 ) {
					if ( copied <= 32 )
						stableInsertionSort( bufA, copied );
					else
						sorted = stableBottomUpMergeSort( bufA, bufB, copied );
				}
				const uint32_t dropN = ( copied > ringCap ) ? uint32_t( copied - ringCap ) : 0u;
				if ( dropN > 0u )
					droppedCount.fetch_add( dropN, std::memory_order_relaxed );
				const uint32_t keepN = copied - dropN;
				const SimTimeNs earliest = sorted[dropN].simTimeNs;
				for ( uint32_t i = dropN; i < copied; ++i ) {
					const uint32_t slot = sorted[i].sourceSlot;
					const auto& chunk = shared->chunkPool.chunkAt( slot >> 8u );
					Envelope& dst = ring[committedSerial & ringMask];
					std::memcpy( &dst, chunk.storage + size_t( slot & 0xFFu ) * sizeof( Envelope ),
								 sizeof( Envelope ) );
					dst.sequence = ++globalSequence;
					++committedSerial;
				}
				finishStandalone();
				return FlushWakeup{ wakeDomains, earliest, keepN, extraWakeDomainList() };
			}
		}

		// General path: multiple active lanes and/or spill buffer.
		// Pass 1: count all staged items across lanes + spill without dropping prematurely.
		uint32_t totalStaged = 0;
		if constexpr ( kFitsInChunk ) {
			for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
				uint64_t dirty = dirtyWords[w];
				while ( dirty ) {
					const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
					dirty &= dirty - 1;
					for ( uint32_t c = laneHeads[laneIdx].firstChunk; c != detail::kNoChunk; ) {
						const auto& chunk = shared->chunkPool.chunkAt( c );
						totalStaged += chunk.count;
						c = chunk.nextChunk;
					}
				}
			}
			if ( hasSpill ) {
				for ( uint32_t c = spillFirstChunk; c != detail::kNoChunk; ) {
					const auto& chunk = shared->chunkPool.chunkAt( c );
					totalStaged += chunk.count;
					c = chunk.nextChunk;
				}
			}
		} else if ( hasSpill ) {
			totalStaged = spillCount;
		}

		if ( totalStaged == 0 ) {
			if constexpr ( kFitsInChunk ) {
				for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
					uint64_t dirty = dirtyWords[w];
					while ( dirty ) {
						const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
						dirty &= dirty - 1;
						laneHeads[laneIdx] = {};
					}
				}
			}
			if ( hasSpill ) {
				spillFirstChunk = detail::kNoChunk;
				spillLastChunk = detail::kNoChunk;
				spillCount = 0;
			}
			finishStandalone();
			return {};
		}

		if ( totalStaged > ringCap && policy == OverflowPolicy::StrictFail ) {
			if constexpr ( kFitsInChunk ) {
				for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
					uint64_t dirty = dirtyWords[w];
					while ( dirty ) {
						const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
						dirty &= dirty - 1;
						laneHeads[laneIdx] = {};
					}
				}
			}
			if ( hasSpill ) {
				spillFirstChunk = detail::kNoChunk;
				spillLastChunk = detail::kNoChunk;
				spillCount = 0;
			}
			droppedCount.fetch_add( totalStaged - ringCap, std::memory_order_relaxed );
			finishStandalone();
			throw std::length_error( "EventChannel merge buffer exhausted" );
		}

		// Pass 2: collect ALL staged events into sort scratch, causally sort, then drop oldest prefix.
		auto [bufA, bufB] = acquireScratchPair( totalStaged );
		uint32_t total = 0;

		if constexpr ( kFitsInChunk ) {
			for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
				uint64_t dirty = dirtyWords[w];
				while ( dirty ) {
					const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
					dirty &= dirty - 1;
					const detail::LaneList lane = laneHeads[laneIdx];
					laneHeads[laneIdx] = {};
					for ( uint32_t c = lane.firstChunk; c != detail::kNoChunk; ) {
						const auto& chunk = shared->chunkPool.chunkAt( c );
						const uint32_t n = chunk.count;
						for ( uint32_t i = 0; i < n; ++i ) {
							const Envelope env = readChunkItem( chunk, i );
							bufA[total++] = makeSortEntry( env, ( c << 8u ) | i );
						}
						c = chunk.nextChunk;
					}
				}
			}
		}

		if ( hasSpill ) {
			if constexpr ( kFitsInChunk ) {
				const uint32_t firstSpill = spillFirstChunk;
				spillFirstChunk = detail::kNoChunk;
				spillLastChunk = detail::kNoChunk;
				spillCount = 0;
				for ( uint32_t c = firstSpill; c != detail::kNoChunk; ) {
					const auto& chunk = shared->chunkPool.chunkAt( c );
					const uint32_t n = chunk.count;
					for ( uint32_t i = 0; i < n; ++i ) {
						const Envelope env = readChunkItem( chunk, i );
						bufA[total++] = makeSortEntry( env, ( c << 8u ) | i );
					}
					c = chunk.nextChunk;
				}
			} else {
				const uint32_t n = spillCount;
				spillCount = 0;
				for ( uint32_t i = 0; i < n; ++i ) {
					bufA[total++] = makeSortEntry( largeSpill[i], i );
				}
			}
		}

		detail::SortEntry* sorted = bufA;
		if ( total > 1 ) {
			if ( total <= 32 )
				stableInsertionSort( bufA, total );
			else
				sorted = stableBottomUpMergeSort( bufA, bufB, total );
		}

		const uint32_t dropN = ( total > ringCap ) ? uint32_t( total - ringCap ) : 0u;
		if ( dropN > 0u )
			droppedCount.fetch_add( dropN, std::memory_order_relaxed );
		const uint32_t keepN = total - dropN;
		const SimTimeNs earliest = sorted[dropN].simTimeNs;
		for ( uint32_t i = dropN; i < total; ++i ) {
			Envelope& dst = ring[committedSerial & ringMask];
			if constexpr ( kFitsInChunk ) {
				const uint32_t slot = sorted[i].sourceSlot;
				const auto& chunk = shared->chunkPool.chunkAt( slot >> 8u );
				std::memcpy( &dst, chunk.storage + size_t( slot & 0xFFu ) * sizeof( Envelope ),
							 sizeof( Envelope ) );
			} else {
				dst = largeSpill[sorted[i].sourceSlot];
			}
			dst.sequence = ++globalSequence;
			++committedSerial;
		}
		finishStandalone();
		return FlushWakeup{ wakeDomains, earliest, keepN, extraWakeDomainList() };
	}

	void reset() noexcept override {
		resetStaging();
		committedSerial = 0;
		droppedCount.store( 0, std::memory_order_release );
		if ( ownedShared ) {
			ownedShared->dirtyChannels.store( 0, std::memory_order_release );
			ownedShared->dirtyOverflow.store( false, std::memory_order_release );
			ownedShared->chunkPool.reset();
			ownedShared->flushEpoch.fetch_add( 1, std::memory_order_release );
		}
	}

	void addWakeDomain( DomainId domain ) override {
		if ( domain >= maxWakeDom )
			throw std::out_of_range( "EventChannel wake domain exceeds configured max_wake_domains" );
		if ( domain < 64u ) {
			wakeDomains |= ( uint64_t( 1 ) << domain );
		} else {
			if ( std::find( extraWakeDomains.begin(), extraWakeDomains.end(), domain ) ==
				 extraWakeDomains.end() )
				extraWakeDomains.push_back( domain );
		}
	}

	void removeWakeDomain( DomainId domain ) noexcept override {
		if ( domain < 64u ) {
			wakeDomains &= ~( uint64_t( 1 ) << domain );
		} else {
			auto it = std::find( extraWakeDomains.begin(), extraWakeDomains.end(), domain );
			if ( it != extraWakeDomains.end() ) {
				extraWakeDomains.erase( it );
			}
		}
	}

	uint64_t wakeMask() const noexcept override { return wakeDomains; }
	std::span<const DomainId> extraWakeDomainList() const noexcept override { return extraWakeDomains; }
	size_t capacity() const noexcept override { return ringCap; }
	uint64_t writeSerial() const noexcept override { return committedSerial; }
	uint64_t droppedEvents() const noexcept override { return droppedCount.load( std::memory_order_acquire ); }

	EventCursor<Payload> subscribe() const noexcept { return { committedSerial }; }

	template <size_t Capacity = detail::defaultCapacity<Payload>()>
	fx::Result<RingSlice<Payload, Capacity>, EventError>
	tryPeekSlice( const EventCursor<Payload>& cursor ) const noexcept {
		using Slice = RingSlice<Payload, Capacity>;
		if ( cursor.seen == committedSerial )
			return fx::Result<Slice, EventError>::success( Slice{} );
		if ( cursor.seen > committedSerial )
			return fx::Result<Slice, EventError>::failure( EventError::CursorAhead );
		uint64_t available = committedSerial - cursor.seen;
		uint64_t start = cursor.seen;
		if ( available > ringCap ) {
			if ( policy == OverflowPolicy::StrictFail )
				return fx::Result<Slice, EventError>::failure( EventError::ConsumerOverrun );
			start = committedSerial - ringCap;
			available = ringCap;
		}
		return fx::Result<Slice, EventError>::success(
			Slice( ring.get(), start, size_t( available ), ringMask ) );
	}

	template <size_t Capacity = detail::defaultCapacity<Payload>()>
	RingSlice<Payload, Capacity> peekSlice( const EventCursor<Payload>& cursor ) const {
		auto r = tryPeekSlice<Capacity>( cursor );
		if ( !r )
			throw std::logic_error( r.error() == EventError::CursorAhead
										? "EventChannel cursor ahead of committed serial"
										: "EventChannel multi-rate consumer overrun" );
		return r.value();
	}

	template <size_t Capacity = detail::defaultCapacity<Payload>()>
	fx::Result<RingSlice<Payload, Capacity>, EventError>
	tryDrainSlice( EventCursor<Payload>& cursor ) noexcept {
		using Slice = RingSlice<Payload, Capacity>;
		if ( cursor.seen == committedSerial )
			return fx::Result<Slice, EventError>::success( Slice{} );
		if ( cursor.seen > committedSerial )
			return fx::Result<Slice, EventError>::failure( EventError::CursorAhead );
		uint64_t available = committedSerial - cursor.seen;
		if ( available > ringCap ) {
			if ( policy == OverflowPolicy::StrictFail )
				return fx::Result<Slice, EventError>::failure( EventError::ConsumerOverrun );
			droppedCount.fetch_add( available - ringCap, std::memory_order_relaxed );
			cursor.seen = committedSerial - ringCap;
			available = ringCap;
		}
		const uint64_t start = cursor.seen;
		cursor.seen = committedSerial;
		return fx::Result<Slice, EventError>::success(
			Slice( ring.get(), start, size_t( available ), ringMask ) );
	}

	template <size_t Capacity = detail::defaultCapacity<Payload>()>
	RingSlice<Payload, Capacity> drainSlice( EventCursor<Payload>& cursor ) {
		auto r = tryDrainSlice<Capacity>( cursor );
		if ( !r )
			throw std::logic_error( r.error() == EventError::CursorAhead
										? "EventChannel cursor ahead of committed serial"
										: "EventChannel multi-rate consumer overrun" );
		return r.value();
	}

	uint64_t mixDigest( uint64_t hash ) const noexcept override {
		auto mix = [&]( uint64_t v ) { hash = ( hash ^ v ) * 1099511628211ull; };
		mix( committedSerial );
		mix( droppedCount.load( std::memory_order_acquire ) );
		mix( wakeDomains );
		for ( DomainId d : extraWakeDomains )
			mix( uint64_t( d ) );
		return hash;
	}

	// O(live) snapshot: copies ONLY the live committed [oldest..committedSerial) range
	// plus any unflushed staged envelopes (0 bytes when idle/flushed!).
	void writeSnapshot( detail::ChannelSnapshotHeader& hdr, std::vector<std::byte>& outBytes ) const override {
		hdr.channelIndex = uint32_t( channelId );
		hdr.envelopeSize = uint32_t( sizeof( Envelope ) );
		hdr.ringCapacity = uint32_t( ringCap );
		hdr.committedSerial = committedSerial;
		hdr.droppedCount = droppedCount.load( std::memory_order_acquire );
		hdr.wakeDomains = wakeDomains;
		hdr.extraWakeDomainCount = uint32_t( extraWakeDomains.size() );
		hdr.policy = policy;
		hdr.createEmpty = &TypedEventChannel::createEmpty;
		hdr.reserveOnBus = &TypedEventChannel::reserveOnBus;
		hdr.dataOffset = uint32_t( outBytes.size() );

		const uint64_t liveCommitted = std::min<uint64_t>( committedSerial, uint64_t( ringCap ) );
		hdr.committedCount = uint32_t( liveCommitted );
		hdr.stagedCount = 0;

		if ( liveCommitted > 0 ) {
			const uint64_t startSerial = committedSerial - liveCommitted;
			const size_t startIdx = size_t( startSerial & ringMask );
			const size_t firstChunk = std::min( size_t( liveCommitted ), ringCap - startIdx );
			const size_t secondChunk = size_t( liveCommitted ) - firstChunk;
			const size_t oldSize = outBytes.size();
			outBytes.resize( oldSize + size_t( liveCommitted ) * sizeof( Envelope ) );
			std::memcpy( outBytes.data() + oldSize, ring.get() + startIdx, firstChunk * sizeof( Envelope ) );
			if ( secondChunk > 0 ) {
				std::memcpy( outBytes.data() + oldSize + firstChunk * sizeof( Envelope ), ring.get(),
							 secondChunk * sizeof( Envelope ) );
			}
		}

		auto appendBytes = [&]( const void* src, size_t nBytes ) {
			const size_t off = outBytes.size();
			outBytes.resize( off + nBytes );
			std::memcpy( outBytes.data() + off, src, nBytes );
		};

		// Preserve any pending unflushed staged events in deterministic lane order.
		const bool hasSpill = spillActive.load( std::memory_order_acquire );
		if constexpr ( kFitsInChunk ) {
			for ( uint32_t w = 0u; w < activeMaskWords; ++w ) {
				uint64_t dirty = activeLaneMasks[w].load( std::memory_order_acquire );
				while ( dirty ) {
					const uint32_t laneIdx = ( w << 6u ) | uint32_t( std::countr_zero( dirty ) );
					dirty &= dirty - 1;
					for ( uint32_t c = laneHeads[laneIdx].firstChunk; c != detail::kNoChunk; ) {
						const auto& chunk = shared->chunkPool.chunkAt( c );
						if ( chunk.count > 0 ) {
							appendBytes( chunk.storage, size_t( chunk.count ) * sizeof( Envelope ) );
							hdr.stagedCount += chunk.count;
						}
						c = chunk.nextChunk;
					}
				}
			}
		}

		if ( hasSpill ) {
			if constexpr ( kFitsInChunk ) {
				for ( uint32_t c = spillFirstChunk; c != detail::kNoChunk; ) {
					const auto& chunk = shared->chunkPool.chunkAt( c );
					if ( chunk.count > 0 ) {
						appendBytes( chunk.storage, size_t( chunk.count ) * sizeof( Envelope ) );
						hdr.stagedCount += chunk.count;
					}
					c = chunk.nextChunk;
				}
			} else if ( spillCount > 0 ) {
				appendBytes( largeSpill.data(), size_t( spillCount ) * sizeof( Envelope ) );
				hdr.stagedCount += spillCount;
			}
		}

		if ( !extraWakeDomains.empty() )
			appendBytes( extraWakeDomains.data(), extraWakeDomains.size() * sizeof( DomainId ) );
	}

	// O(live) in-place restore: writes ONLY live committed + live staged envelopes, zero allocations!
	void restoreSnapshot( const detail::ChannelSnapshotHeader& hdr, const std::byte* data ) override {
		resetStaging();
		if ( hdr.ringCapacity != 0u && size_t( hdr.ringCapacity ) != ringCap ) {
			initChannelStorage( size_t( hdr.ringCapacity ) );
			if ( shared )
				reserveOnBus( *shared, ringCap );
		}
		committedSerial = hdr.committedSerial;
		droppedCount.store( hdr.droppedCount, std::memory_order_release );
		wakeDomains = hdr.wakeDomains;
		policy = hdr.policy;
		extraWakeDomains.clear();

		if ( hdr.committedCount > 0 && data != nullptr ) {
			const uint64_t startSerial = hdr.committedSerial - uint64_t( hdr.committedCount );
			const size_t startIdx = size_t( startSerial & ringMask );
			const size_t firstChunk = std::min( size_t( hdr.committedCount ), ringCap - startIdx );
			const size_t secondChunk = size_t( hdr.committedCount ) - firstChunk;
			const std::byte* src = data + hdr.dataOffset;
			std::memcpy( ring.get() + startIdx, src, firstChunk * sizeof( Envelope ) );
			if ( secondChunk > 0 ) {
				std::memcpy( ring.get(), src + firstChunk * sizeof( Envelope ),
							 secondChunk * sizeof( Envelope ) );
			}
		}

		if ( hdr.stagedCount > 0 && data != nullptr ) {
			const std::byte* stagedSrc =
				data + hdr.dataOffset + size_t( hdr.committedCount ) * sizeof( Envelope );
			for ( uint32_t i = 0; i < hdr.stagedCount; ++i ) {
				Envelope env{};
				std::memcpy( &env, stagedSrc + size_t( i ) * sizeof( Envelope ), sizeof( Envelope ) );
				(void)tryStageSpill( env );
			}
		}

		if ( hdr.extraWakeDomainCount > 0u && data != nullptr ) {
			const std::byte* wakeSrc =
				data + hdr.dataOffset +
				( size_t( hdr.committedCount ) + size_t( hdr.stagedCount ) ) * sizeof( Envelope );
			extraWakeDomains.resize( hdr.extraWakeDomainCount );
			std::memcpy( extraWakeDomains.data(), wakeSrc,
						 size_t( hdr.extraWakeDomainCount ) * sizeof( DomainId ) );
		}
	}

	size_t channelMemoryBytes() const noexcept override {
		size_t bytes = sizeof( TypedEventChannel ) + ringCap * sizeof( Envelope ) +
					   size_t( activeProducerLanes ) * sizeof( detail::LaneList ) +
					   extraWakeDomains.capacity() * sizeof( DomainId );
		if constexpr ( !kFitsInChunk )
			bytes += largeSpill.capacity() * sizeof( Envelope );
		if ( ownedShared )
			bytes += ownedShared->memoryBytes();
		return bytes;
	}
};

} // namespace detail

template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
class EventChannel final : public detail::TypedEventChannel<Payload> {
	static_assert( Capacity >= 2 && ( ( Capacity & ( Capacity - 1 ) ) == 0 ),
				   "EventChannel capacity must be a power of two >= 2" );
	using Base = detail::TypedEventChannel<Payload>;

public:
	static void reserveOnBus( detail::BusSharedState& state, size_t runtimeCapacity = Capacity ) {
		Base::reserveOnBus( state, runtimeCapacity );
	}

	static std::unique_ptr<detail::ChannelBase> createEmpty( OverflowPolicy overflowPolicy,
															 detail::BusSharedState* busShared, size_t id,
															 size_t runtimeCapacity = Capacity ) {
		return Base::createEmpty( overflowPolicy, busShared, id, runtimeCapacity );
	}

	explicit EventChannel( OverflowPolicy overflowPolicy = OverflowPolicy::StrictFail,
						   size_t runtimeCapacity = Capacity )
		: Base( overflowPolicy, runtimeCapacity ) {}

	EventChannel( OverflowPolicy overflowPolicy, detail::BusSharedState* busShared, size_t id,
				  size_t runtimeCapacity = Capacity )
		: Base( overflowPolicy, busShared, id, runtimeCapacity ) {}

	EventChannel( const EventChannel& src ) : Base( src ) {}

	fx::Result<RingSlice<Payload, Capacity>, EventError>
	tryPeek( const EventCursor<Payload>& cursor ) const noexcept {
		return this->template tryPeekSlice<Capacity>( cursor );
	}

	RingSlice<Payload, Capacity> peek( const EventCursor<Payload>& cursor ) const {
		return this->template peekSlice<Capacity>( cursor );
	}

	fx::Result<RingSlice<Payload, Capacity>, EventError> tryDrain( EventCursor<Payload>& cursor ) noexcept {
		return this->template tryDrainSlice<Capacity>( cursor );
	}

	RingSlice<Payload, Capacity> drain( EventCursor<Payload>& cursor ) {
		return this->template drainSlice<Capacity>( cursor );
	}
};

struct DeliverySummary {
	uint32_t delivered = 0;
	uint32_t stale = 0;
	uint32_t unhandled = 0;
	uint32_t filteredOut = 0;
	uint32_t failed = 0;
};

// Engine-wide typed EventBus connecting independent tick domains and Decima
// Entity/Component typed Effects with zero per-tick heap allocations.
class EventBus {
	EventBusConfig config_{};
	bool hasExplicitConfig_ = false;
	std::vector<std::unique_ptr<detail::ChannelBase>> channels{};
	std::unique_ptr<detail::BusSharedState> shared{};
	uint64_t globalSequence = 0;

	detail::BusSharedState& ensureShared() {
		if ( !shared )
			shared = std::make_unique<detail::BusSharedState>( config_ );
		return *shared;
	}

	template <class Payload, size_t Capacity> size_t resolveChannelCapacity( size_t runtimeCapacity ) const {
		static_assert( Capacity >= 2 && ( ( Capacity & ( Capacity - 1 ) ) == 0 ),
					   "EventChannel capacity must be a power of two >= 2" );
		if ( runtimeCapacity > 0u ) {
			if ( runtimeCapacity < 2u || ( runtimeCapacity & ( runtimeCapacity - 1u ) ) != 0u )
				throw std::invalid_argument( "EventBus channel runtimeCapacity must be a power of two >= 2" );
			return runtimeCapacity;
		}
		if ( hasExplicitConfig_ && Capacity == detail::defaultCapacity<Payload>() ) {
			if constexpr ( requires { Payload::kRingCapacity; } )
				return std::max<size_t>( Capacity, size_t( config_.defaultRingCapacity ) );
			else
				return size_t( config_.defaultRingCapacity );
		}
		return Capacity;
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	detail::TypedEventChannel<Payload>& ensureChannel( OverflowPolicy policy, size_t runtimeCapacity = 0u ) {
		auto& st = ensureShared();
		const size_t id = detail::eventSlot<Payload>();
		if ( channels.size() <= id )
			channels.resize( id + 1 );
		if ( !channels[id] ) {
			const size_t effCap = resolveChannelCapacity<Payload, Capacity>( runtimeCapacity );
			detail::TypedEventChannel<Payload>::reserveOnBus( st, effCap );
			channels[id] = std::make_unique<detail::TypedEventChannel<Payload>>( policy, &st, id, effCap );
		}
		return *static_cast<detail::TypedEventChannel<Payload>*>( channels[id].get() );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	detail::TypedEventChannel<Payload>& ensureChannel() {
		return ensureChannel<Payload, Capacity>( config_.defaultOverflowPolicy, 0u );
	}

	template <class Payload> detail::TypedEventChannel<Payload>* findChannel() noexcept {
		const size_t id = detail::eventSlot<Payload>();
		if ( id >= channels.size() || !channels[id] )
			return nullptr;
		return static_cast<detail::TypedEventChannel<Payload>*>( channels[id].get() );
	}

	template <class Payload> const detail::TypedEventChannel<Payload>* findChannel() const noexcept {
		const size_t id = detail::eventSlot<Payload>();
		if ( id >= channels.size() || !channels[id] )
			return nullptr;
		return static_cast<const detail::TypedEventChannel<Payload>*>( channels[id].get() );
	}

public:
	// Compact O(live) EventBus snapshot storing ONLY live committed + staged envelopes.
	struct Snapshot {
		uint64_t globalSequence = 0;
		uint32_t channelCount = 0;
		std::vector<detail::ChannelSnapshotHeader> headers{};
		std::vector<std::byte> payloadBytes{};

		void clear() noexcept {
			globalSequence = 0;
			channelCount = 0;
			headers.clear();
			payloadBytes.clear();
		}

		size_t byteSize() const noexcept {
			return headers.size() * sizeof( detail::ChannelSnapshotHeader ) + payloadBytes.size();
		}
	};

	EventBus() = default;
	explicit EventBus( const EventBusConfig& cfg ) : config_( cfg ), hasExplicitConfig_( true ) {}
	EventBus( const EventBus& src ) : config_( src.config_ ), hasExplicitConfig_( src.hasExplicitConfig_ ) {
		if ( !src.channels.empty() ) {
			restore( src.snapshot() );
		} else {
			globalSequence = src.globalSequence;
		}
	}
	EventBus& operator=( const EventBus& src ) {
		if ( this != &src ) {
			config_ = src.config_;
			hasExplicitConfig_ = src.hasExplicitConfig_;
			if ( src.channels.empty() ) {
				channels.clear();
				shared.reset();
				globalSequence = src.globalSequence;
			} else {
				const Snapshot snap = src.snapshot();
				if ( channels.size() > snap.channelCount )
					channels.resize( snap.channelCount );
				restore( snap );
			}
		}
		return *this;
	}
	EventBus( EventBus&& ) noexcept = default;
	EventBus& operator=( EventBus&& ) noexcept = default;

	const EventBusConfig& config() const noexcept { return config_; }

	// Pre-register channel at initialization so runtime ticks perform 0 heap allocs.
	// Idempotent: never overwrites an already-registered channel's explicit OverflowPolicy.
	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()> void registerEvent() {
		(void)ensureChannel<Payload, Capacity>( config_.defaultOverflowPolicy, 0u );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	void registerEvent( OverflowPolicy policy, size_t runtimeRingCapacity = 0u ) {
		auto& ch = ensureChannel<Payload, Capacity>( policy, runtimeRingCapacity );
		ch.setOverflowPolicy( policy );
	}

	template <class Payload> size_t channelCapacity() const noexcept {
		const size_t id = detail::eventSlot<Payload>();
		return ( id < channels.size() && channels[id] ) ? channels[id]->capacity() : 0u;
	}

	// Register a DomainId to be woken immediately whenever Payload events commit.
	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	void wakeDomainOn( DomainId domain ) {
		ensureChannel<Payload, Capacity>().addWakeDomain( domain );
	}

	template <class Payload> void unwakeDomainOn( DomainId domain ) noexcept {
		if ( auto* ch = findChannel<Payload>() ) {
			ch->removeWakeDomain( domain );
		}
	}

	// Removes a DomainId from every channel's wake set (called on domain teardown / replacement).
	void clearDomainWakes( DomainId domain ) noexcept {
		for ( auto& ch : channels ) {
			if ( ch ) {
				ch->removeWakeDomain( domain );
			}
		}
	}

	// Non-throwing typed-effect staging publish (safe from parallel worker threads).
	// Channels should be pre-registered via registerEvent<Payload>() before parallel waves.
	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	fx::Result<fx::Unit, EventError> tryPublish( SimTimeNs simTimeNs, DomainId sourceDomain,
												 const Payload& payload, Entity target = {},
												 uint16_t localOrder = 0, uint32_t flags = 0 ) noexcept {
		auto* ch = findChannel<Payload>();
		if ( !ch )
			return fx::Result<fx::Unit, EventError>::failure( EventError::ChannelUnregistered );
		return ch->tryStage( simTimeNs, sourceDomain, target, payload, localOrder, flags );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	void publish( SimTimeNs simTimeNs, DomainId sourceDomain, const Payload& payload, Entity target = {},
				  uint16_t localOrder = 0, uint32_t flags = 0 ) {
		auto* ch = findChannel<Payload>();
		if ( !ch ) [[unlikely]]
			ch = &ensureChannel<Payload, Capacity>();
		ch->stage( simTimeNs, sourceDomain, target, payload, localOrder, flags );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	FlushWakeup publishImmediate( SimTimeNs simTimeNs, DomainId sourceDomain, const Payload& payload,
								  Entity target = {}, uint32_t flags = 0 ) {
		auto& ch = ensureChannel<Payload, Capacity>();
		ch.commitImmediate( simTimeNs, sourceDomain, target, payload, globalSequence, flags );
		return FlushWakeup{ ch.wakeMask(), simTimeNs, 1, ch.extraWakeDomainList() };
	}

	// Immediate commit with ordered wake callback covering all subscribed domains (both < 64 and >= 64).
	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>(), class WakeFn>
	uint32_t publishImmediateWithWake( SimTimeNs simTimeNs, DomainId sourceDomain, const Payload& payload,
									   WakeFn&& onWake, Entity target = {}, uint32_t flags = 0 ) {
		const FlushWakeup w = publishImmediate<Payload, Capacity>( simTimeNs, sourceDomain, payload, target, flags );
		w.forEachWakeDomain( onWake );
		return w.committedCount;
	}

	// O(dirty) wave-barrier flush: single load returns 0 in ~1 ns on empty waves!
	template <class WakeFn> uint32_t flush( WakeFn&& onWake ) {
		if ( !shared ) [[unlikely]]
			return 0;
		const uint64_t dirtyPeek = shared->dirtyChannels.load( std::memory_order_acquire );
		const bool overflowPeek = shared->dirtyOverflow.load( std::memory_order_acquire );
		if ( dirtyPeek == 0 && !overflowPeek ) [[likely]]
			return 0;

		uint64_t dirty = dirtyPeek ? shared->dirtyChannels.exchange( 0, std::memory_order_acq_rel ) : 0;
		const bool overflow =
			overflowPeek ? shared->dirtyOverflow.exchange( false, std::memory_order_acq_rel ) : false;

		uint32_t total = 0;
		auto flushOne = [&]( detail::ChannelBase& ch ) {
			const FlushWakeup w = ch.flush( globalSequence );
			if ( w.committedCount == 0 )
				return;
			total += w.committedCount;
			w.forEachWakeDomain( onWake );
		};

		try {
			while ( dirty ) {
				const size_t idx = size_t( std::countr_zero( dirty ) );
				dirty &= dirty - 1;
				if ( idx < channels.size() && channels[idx] )
					flushOne( *channels[idx] );
			}
			if ( overflow ) [[unlikely]] {
				for ( size_t idx = 64; idx < channels.size(); ++idx ) {
					if ( channels[idx] )
						flushOne( *channels[idx] );
				}
			}
		} catch ( ... ) {
			if ( dirty )
				shared->dirtyChannels.fetch_or( dirty, std::memory_order_release );
			if ( overflow )
				shared->dirtyOverflow.store( true, std::memory_order_release );
			shared->flushEpoch.fetch_add( 1, std::memory_order_release );
			throw;
		}

		if ( shared->dirtyChannels.load( std::memory_order_acquire ) == 0 &&
			 !shared->dirtyOverflow.load( std::memory_order_acquire ) ) {
			shared->chunkPool.reset();
		}
		shared->flushEpoch.fetch_add( 1, std::memory_order_release );
		return total;
	}

	uint32_t flush() {
		return flush( []( DomainId, SimTimeNs ) {} );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	EventCursor<Payload> subscribe() {
		return ensureChannel<Payload, Capacity>().subscribe();
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	fx::Result<RingSlice<Payload, Capacity>, EventError>
	tryPeek( const EventCursor<Payload>& cursor ) const noexcept {
		auto* ch = findChannel<Payload>();
		if ( !ch )
			return fx::Result<RingSlice<Payload, Capacity>, EventError>::success(
				RingSlice<Payload, Capacity>{} );
		return ch->template tryPeekSlice<Capacity>( cursor );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	RingSlice<Payload, Capacity> peek( const EventCursor<Payload>& cursor ) const {
		auto* ch = findChannel<Payload>();
		if ( !ch )
			return {};
		return ch->template peekSlice<Capacity>( cursor );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	fx::Result<RingSlice<Payload, Capacity>, EventError> tryDrain( EventCursor<Payload>& cursor ) noexcept {
		auto* ch = findChannel<Payload>();
		if ( !ch )
			return fx::Result<RingSlice<Payload, Capacity>, EventError>::success(
				RingSlice<Payload, Capacity>{} );
		return ch->template tryDrainSlice<Capacity>( cursor );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
	RingSlice<Payload, Capacity> drain( EventCursor<Payload>& cursor ) {
		auto* ch = findChannel<Payload>();
		if ( !ch )
			return {};
		return ch->template drainSlice<Capacity>( cursor );
	}

	template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>(), class Fn>
	size_t drainEach( EventCursor<Payload>& cursor, Fn&& visit ) {
		const auto slice = drain<Payload, Capacity>( cursor );
		slice.forEach( std::forward<Fn>( visit ) );
		return slice.size();
	}

	// Capture ONLY live committed + live staged events into a reusable Snapshot (0 allocs on reuse!).
	void snapshotInto( Snapshot& out ) const {
		out.globalSequence = globalSequence;
		out.channelCount = uint32_t( channels.size() );
		out.headers.clear();
		out.payloadBytes.clear();
		for ( size_t i = 0; i < channels.size(); ++i ) {
			if ( !channels[i] )
				continue;
			detail::ChannelSnapshotHeader hdr{};
			channels[i]->writeSnapshot( hdr, out.payloadBytes );
			out.headers.push_back( hdr );
		}
	}

	Snapshot snapshot() const {
		Snapshot out{};
		snapshotInto( out );
		return out;
	}

	// Restore in-place into existing channels (0 allocs when channel topology matches!).
	void restore( const Snapshot& snap ) {
		globalSequence = snap.globalSequence;
		if ( shared ) {
			shared->dirtyChannels.store( 0, std::memory_order_release );
			shared->dirtyOverflow.store( false, std::memory_order_release );
			shared->chunkPool.reset();
			shared->flushEpoch.fetch_add( 1, std::memory_order_release );
		}
		if ( snap.headers.empty() ) {
			for ( auto& ch : channels )
				if ( ch )
					ch->reset();
			return;
		}
		auto& st = ensureShared();
		if ( channels.size() < snap.channelCount )
			channels.resize( snap.channelCount );

		size_t hIdx = 0;
		for ( size_t i = 0; i < channels.size(); ++i ) {
			if ( hIdx < snap.headers.size() && snap.headers[hIdx].channelIndex == uint32_t( i ) ) {
				const auto& hdr = snap.headers[hIdx++];
				if ( !channels[i] ) {
					const size_t cap = hdr.ringCapacity ? size_t( hdr.ringCapacity ) : 256u;
					if ( hdr.reserveOnBus )
						hdr.reserveOnBus( st, cap );
					if ( hdr.createEmpty )
						channels[i] = hdr.createEmpty( hdr.policy, &st, i, cap );
				}
				if ( channels[i] )
					channels[i]->restoreSnapshot( hdr, snap.payloadBytes.data() );
			} else if ( channels[i] ) {
				channels[i]->reset();
			}
		}
	}

	void resetAll() noexcept {
		globalSequence = 0;
		if ( shared ) {
			shared->dirtyChannels.store( 0, std::memory_order_release );
			shared->dirtyOverflow.store( false, std::memory_order_release );
			shared->chunkPool.reset();
			shared->flushEpoch.fetch_add( 1, std::memory_order_release );
		}
		for ( auto& ch : channels )
			if ( ch )
				ch->reset();
	}

	uint64_t sequence() const noexcept { return globalSequence; }

	size_t memoryFootprintBytes() const noexcept {
		size_t total =
			sizeof( EventBus ) + channels.capacity() * sizeof( std::unique_ptr<detail::ChannelBase> );
		if ( shared )
			total += shared->memoryBytes();
		for ( const auto& ch : channels )
			if ( ch )
				total += ch->channelMemoryBytes();
		return total;
	}

	uint64_t digest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		h = ( h ^ globalSequence ) * 1099511628211ull;
		for ( const auto& ch : channels )
			if ( ch )
				h = ch->mixDigest( h );
		return h;
	}
};

// ============================================================================
// First-Class Typed Effect Layer Over EventBus & Decima Entity Routing
// ============================================================================
// EventRuntime is the pure capability service interpreted at effect run() time.
// Every emission, multi-rate drain, trait-gated entity dispatch, and cascading
// event reaction is a composable, zero-allocation fx::Effect!
struct EventRuntime {
	EventBus* bus = nullptr;
	SimTimeNs simTimeNs = 0;
	DomainId sourceDomain = kGlobalDomain;
	mutable uint16_t localOrder = 0;

	uint16_t nextOrder() const noexcept { return localOrder++; }
};

// Pure Effect: emit one typed event into EventBus at the active domain's causal timestamp.
template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
[[nodiscard]] auto emit( Payload payload, Entity target = {}, uint32_t flags = 0 ) {
	return fx::defer<fx::Unit, EventError, EventRuntime>(
		[payload = std::move( payload ), target, flags]( const EventRuntime& rt ) {
			return rt.bus->template tryPublish<Payload, Capacity>( rt.simTimeNs, rt.sourceDomain, payload,
																   target, rt.nextOrder(), flags );
		} );
}

// Pure Effect: conditionally emit a typed event (no-op success when false).
template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
[[nodiscard]] auto emitIf( bool condition, Payload payload, Entity target = {}, uint32_t flags = 0 ) {
	return fx::when( condition, emit<Payload, Capacity>( std::move( payload ), target, flags ) );
}

// Pure Effect: drain all uncommitted events since cursor as a zero-alloc RingSlice.
template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>()>
[[nodiscard]] auto drainEffect( EventCursor<Payload>& cursor ) {
	return fx::defer<RingSlice<Payload, Capacity>, EventError, EventRuntime>(
		[&cursor]( const EventRuntime& rt ) {
			return rt.bus->template tryDrain<Payload, Capacity>( cursor );
		} );
}

// Pure Effect: drain a multi-rate event stream and run a typed Effect per event,
// short-circuiting on error and returning the count of events processed.
template <class Payload, size_t Capacity = detail::defaultCapacity<Payload>(), class HandlerFn>
[[nodiscard]] auto forEachEvent( EventCursor<Payload>& cursor, HandlerFn handler ) {
	return drainEffect<Payload, Capacity>( cursor ).flatMap(
		[handler = std::move( handler )]( const RingSlice<Payload, Capacity>& slice ) {
			return fx::defer<uint32_t, EventError, EventRuntime>(
				[slice, handler]( const EventRuntime& rt ) -> fx::Result<uint32_t, EventError> {
					uint32_t processed = 0;
					for ( size_t i = 0; i < slice.size(); ++i ) {
						auto step = handler( slice[i] ).run( rt );
						if ( !step )
							return fx::Result<uint32_t, EventError>::failure( std::move( step ).error() );
						++processed;
					}
					return fx::Result<uint32_t, EventError>::success( processed );
				} );
		} );
}

// Combined capability environment for routing EventBus events directly into
// Decima Entity::dispatch / Entity::send Effects and chaining follow-up Event Effects!
template <class EntityServices> using EntityEventEnv = fx::Env<EventRuntime, Context<EntityServices>>;

// Pure Effect Pipeline:
//   EventBus drain<Payload>
//     -> alive(env.target) check
//     -> O(1) TraitTag bitmask filter (if TraitTag != void)
//     -> Decima Entity::dispatch(Message) Effect (open component handler table)
//     -> Follow-up Event Effect `onReplyEffect(env, reply)` (e.g. emit<MemberDetachedEvent>)!
template <class Payload, class Message, class TraitTag = void,
		  size_t Capacity = detail::defaultCapacity<Payload>(), class TransformFn, class OnReplyEffectFn>
[[nodiscard]] auto routeEventToEntityOpen( EventCursor<Payload>& cursor, TransformFn toMessage,
										   OnReplyEffectFn onReplyEffect ) {
	using Svc = typename Message::Services;
	using EnvT = EntityEventEnv<Svc>;
	return drainEffect<Payload, Capacity>( cursor ).template lift<EnvT>().flatMap(
		[toMessage = std::move( toMessage ),
		 onReplyEffect = std::move( onReplyEffect )]( const RingSlice<Payload, Capacity>& slice ) {
			return fx::defer<DeliverySummary, EventError, EnvT>(
				[slice, toMessage,
				 onReplyEffect]( const EnvT& env ) -> fx::Result<DeliverySummary, EventError> {
					const auto& rt = env.template get<EventRuntime>();
					const auto& entityCtx = env.template get<Context<Svc>>();
					DeliverySummary summary{};
					for ( size_t i = 0; i < slice.size(); ++i ) {
						const auto& ev = slice[i];
						if ( !ev.target || !entityCtx.world.alive( ev.target ) ) {
							++summary.stale;
							continue;
						}
						if constexpr ( !std::is_void_v<TraitTag> ) {
							if ( !entityCtx.world.template hasTrait<TraitTag>( ev.target ) ) {
								++summary.filteredOut;
								continue;
							}
						}
						Message msg = toMessage( ev );
						auto reply = ev.target.dispatch( std::move( msg ) ).run( entityCtx );
						if ( reply ) {
							++summary.delivered;
							auto followUp = onReplyEffect( ev, reply.value() ).run( rt );
							if ( !followUp )
								return fx::Result<DeliverySummary, EventError>::failure(
									std::move( followUp ).error() );
						} else if ( reply.error().index() == 0 ) {
							const Delivery d = std::get<0>( reply.error() );
							if ( d == Delivery::Stale )
								++summary.stale;
							else
								++summary.unhandled;
						} else {
							++summary.failed;
						}
					}
					return fx::Result<DeliverySummary, EventError>::success( summary );
				} );
		} );
}

// Same pure typed Effect pipeline targeting closed-receiver Entity::send messages.
template <class Payload, class Request, class TraitTag = void,
		  size_t Capacity = detail::defaultCapacity<Payload>(), class TransformFn, class OnReplyEffectFn>
[[nodiscard]] auto routeEventToEntitySend( EventCursor<Payload>& cursor, TransformFn toRequest,
										   OnReplyEffectFn onReplyEffect ) {
	using Svc = typename Request::Services;
	using EnvT = EntityEventEnv<Svc>;
	return drainEffect<Payload, Capacity>( cursor ).template lift<EnvT>().flatMap(
		[toRequest = std::move( toRequest ),
		 onReplyEffect = std::move( onReplyEffect )]( const RingSlice<Payload, Capacity>& slice ) {
			return fx::defer<DeliverySummary, EventError, EnvT>(
				[slice, toRequest,
				 onReplyEffect]( const EnvT& env ) -> fx::Result<DeliverySummary, EventError> {
					const auto& rt = env.template get<EventRuntime>();
					const auto& entityCtx = env.template get<Context<Svc>>();
					DeliverySummary summary{};
					for ( size_t i = 0; i < slice.size(); ++i ) {
						const auto& ev = slice[i];
						if ( !ev.target || !entityCtx.world.alive( ev.target ) ) {
							++summary.stale;
							continue;
						}
						if constexpr ( !std::is_void_v<TraitTag> ) {
							if ( !entityCtx.world.template hasTrait<TraitTag>( ev.target ) ) {
								++summary.filteredOut;
								continue;
							}
						}
						Request req = toRequest( ev );
						auto reply = ev.target.send( std::move( req ) ).run( entityCtx );
						if ( reply ) {
							++summary.delivered;
							auto followUp = onReplyEffect( ev, reply.value() ).run( rt );
							if ( !followUp )
								return fx::Result<DeliverySummary, EventError>::failure(
									std::move( followUp ).error() );
						} else if ( reply.error().index() == 0 ) {
							const Delivery d = std::get<0>( reply.error() );
							if ( d == Delivery::Stale )
								++summary.stale;
							else
								++summary.unhandled;
						} else {
							++summary.failed;
						}
					}
					return fx::Result<DeliverySummary, EventError>::success( summary );
				} );
		} );
}

// ============================================================================
// Canonical Cross-System Typed Events for Orra's Decima Architecture
// ============================================================================

struct CombatImpactEvent {
	static constexpr size_t kRingCapacity = 256;
	Entity attacker{};
	float worldPosCm[3]{};
	float normal[3]{};
	float impulseNs = 0.f;
	float energyJ = 0.f;
	uint16_t materialId = 0;
	uint8_t parried = 0;
	uint8_t hitZone = 0;
	uint8_t modality = 2u; // Maps to combat::HitModality (default 2 = Blunt)
	uint8_t pad_[3]{};
};

struct RigidContactEvent {
	static constexpr size_t kRingCapacity = 512;
	uint64_t bodyA = 0;
	uint64_t bodyB = 0;
	float worldPosCm[3]{};
	float normal[3]{};
	float impulseNs = 0.f;
	float energyJ = 0.f;
	uint16_t materialA = 0;
	uint16_t materialB = 0;
};

struct MemberDetachedEvent {
	static constexpr size_t kRingCapacity = 128;
	Entity parentEntity{};
	uint32_t boneIndex = 0;
	uint32_t detachedBodyId = 0;
	float worldPosCm[3]{};
	float linearVelMps[3]{};
	float angularVelRadS[3]{};
	float massKg = 0.f;
};

struct FootstepContactEvent {
	static constexpr size_t kRingCapacity = 256;
	float worldPosCm[3]{};
	float normal[3]{};
	float loadN = 0.f;
	float slipMps = 0.f;
	uint16_t surfaceMaterialId = 0;
	uint8_t footSide = 0;
	uint8_t wetSurface = 0;
};

struct WeatherTransitionEvent {
	static constexpr size_t kRingCapacity = 64;
	float rainIntensity = 0.f;
	float windMps[3]{};
	float airTempC = 10.f;
	float humidity = 0.5f;
	float timeOfDayHours = 12.f;
	uint8_t lightningFlash = 0;
	uint8_t stormActive = 0;
	uint16_t padding = 0;
};

struct CellBoundaryCrossedEvent {
	static constexpr size_t kRingCapacity = 64;
	int32_t cellX = 0;
	int32_t cellY = 0;
	float worldPosCm[3]{};
	float speedMps = 0.f;
};

struct HtnAlertEvent {
	static constexpr size_t kRingCapacity = 256;
	Entity sourceEntity{};
	float alertPosCm[3]{};
	float threatLevel = 0.f;
	uint16_t alertKind = 0;
	uint16_t groupId = 0;
};

struct CheckpointDirtyEvent {
	static constexpr size_t kRingCapacity = 64;
	uint32_t reasonFlags = 0;
	float playerPosCm[3]{};
};

} // namespace engine::events
