#pragma once

#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core {

inline constexpr size_t kCacheLine = 128;
inline constexpr size_t kStreamBlock64K = 64u * 1024u;
inline constexpr size_t kStreamBlock256K = 256u * 1024u;

inline constexpr size_t alignUp( size_t value, size_t alignment ) noexcept {
	return ( value + alignment - 1 ) & ~( alignment - 1 );
}

// Config-file base defaults for Arena & RelocatableHeap budgets, alignment ceilings,
// and initial metadata pre-reservation. External users can override any field upward
// via Engine/Config/Core/memory_config.json or partial ConfigRegistry overlays.
struct MemoryConfig {
	size_t defaultArenaCapacityBytes = 4u * 1024u * 1024u;
	size_t defaultRelocatableHeapBytes = 64u * 1024u * 1024u;
	uint32_t maxAllocationAlignmentBytes = 16384u; // Apple Silicon 16 KiB VM / Metal no-copy page alignment
	uint32_t initialHeapSlotReserve = 256u;
	uint32_t initialHeapSpanReserve = 512u;
	uint32_t tlsfExactBinProbes = 4u;
	size_t defaultStreamBlockBytes = kStreamBlock64K;

	[[nodiscard]] static ConfigResult<MemoryConfig> fromConfig( const ConfigObject& obj,
																std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MemoryConfig cfg{};
		cfg.defaultArenaCapacityBytes = r.requireSizeAtLeast( "default_arena_capacity_bytes", kCacheLine );
		cfg.defaultRelocatableHeapBytes =
			r.requireSizeAtLeast( "default_relocatable_heap_bytes", kStreamBlock64K );
		cfg.maxAllocationAlignmentBytes = r.requirePowerOfTwoUint( "max_allocation_alignment_bytes", 16u );
		cfg.initialHeapSlotReserve = r.requireUintAtLeast( "initial_heap_slot_reserve", 1u );
		cfg.initialHeapSpanReserve = r.requireUintAtLeast( "initial_heap_span_reserve", 1u );
		cfg.tlsfExactBinProbes = r.requireUintAtLeast( "tlsf_exact_bin_probes", 1u );
		cfg.defaultStreamBlockBytes = r.requireSizeAtLeast( "default_stream_block_bytes", 4096u );
		if ( auto st = r.finishStrict(); !st )
			return configErr<MemoryConfig>( std::move( st ).error() );
		return configOk<MemoryConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const MemoryConfig*> loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<MemoryConfig>( "Core/Memory" );
	}
};

// ============================================================================
// 1. Linear / Frame Scratch Arena
// Zero per-object heap allocations in hot simulation & render-prep loops.
// Backed by one 128-byte aligned contiguous buffer with O(1) scoped rewind.
// ============================================================================
class Arena {
	uint8_t* base = nullptr;
	size_t cap = 0;
	size_t cursor = 0;
	size_t highWater = 0;

	static uint8_t* allocAligned( size_t bytes ) {
		const size_t padded = alignUp( std::max<size_t>( bytes, kCacheLine ), kCacheLine );
		void* p = nullptr;
		if ( posix_memalign( &p, kCacheLine, padded ) != 0 || !p )
			throw std::bad_alloc();
		return static_cast<uint8_t*>( p );
	}

public:
	struct Marker {
		size_t offset = 0;
	};

	explicit Arena( size_t capacityBytes = 4u * 1024u * 1024u ) : cap( alignUp( capacityBytes, kCacheLine ) ) {
		if ( cap )
			base = allocAligned( cap );
	}
	explicit Arena( const MemoryConfig& cfg ) : Arena( cfg.defaultArenaCapacityBytes ) {}
	~Arena() { std::free( base ); }
	Arena( const Arena& ) = delete;
	Arena& operator=( const Arena& ) = delete;
	Arena( Arena&& other ) noexcept
		: base( std::exchange( other.base, nullptr ) ), cap( std::exchange( other.cap, 0 ) ),
		  cursor( std::exchange( other.cursor, 0 ) ), highWater( std::exchange( other.highWater, 0 ) ) {}
	Arena& operator=( Arena&& other ) noexcept {
		if ( this != &other ) {
			std::free( base );
			base = std::exchange( other.base, nullptr );
			cap = std::exchange( other.cap, 0 );
			cursor = std::exchange( other.cursor, 0 );
			highWater = std::exchange( other.highWater, 0 );
		}
		return *this;
	}

	void* tryAllocate( size_t bytes, size_t alignment = alignof( std::max_align_t ) ) noexcept {
		if ( !std::has_single_bit( alignment ) )
			return nullptr;
		if ( !base )
			return nullptr;
		const uintptr_t curAddr = reinterpret_cast<uintptr_t>( base ) + cursor;
		const uintptr_t alignMask = uintptr_t( alignment ) - 1u;
		if ( alignMask > std::numeric_limits<uintptr_t>::max() - curAddr )
			return nullptr;
		const uintptr_t alignedAddr = ( curAddr + alignMask ) & ~alignMask;
		const size_t pad = size_t( alignedAddr - curAddr );
		if ( pad > cap - cursor || bytes > cap - cursor - pad )
			return nullptr;
		const size_t start = cursor + pad;
		cursor = start + bytes;
		highWater = std::max( highWater, cursor );
		return base + start;
	}

	void* allocate( size_t bytes, size_t alignment = alignof( std::max_align_t ) ) {
		if ( !std::has_single_bit( alignment ) )
			throw std::invalid_argument( "Arena alignment must be a power of two" );
		if ( !base ) {
			if ( bytes == 0u )
				return nullptr;
			throw std::bad_alloc();
		}
		void* ptr = tryAllocate( bytes, alignment );
		if ( !ptr )
			throw std::bad_alloc();
		return ptr;
	}

	template <class T, class... Args> T* make( Args&&... args ) {
		void* mem = allocate( sizeof( T ), alignof( T ) );
		return ::new ( mem ) T( std::forward<Args>( args )... );
	}

	template <class T> T* allocArray( size_t count ) {
		static_assert( std::is_trivially_destructible_v<T> );
		if ( count > ( std::numeric_limits<size_t>::max() / sizeof( T ) ) )
			throw std::bad_alloc();
		void* mem = allocate( count * sizeof( T ), std::max<size_t>( alignof( T ), 16 ) );
		return static_cast<T*>( mem );
	}

	Marker mark() const noexcept { return { cursor }; }
	void rewind( Marker m ) noexcept {
		if ( m.offset <= cursor )
			cursor = m.offset;
	}
	void reset() noexcept { cursor = 0; }
	size_t used() const noexcept { return cursor; }
	size_t capacity() const noexcept { return cap; }
	size_t peak() const noexcept { return highWater; }
};

class ArenaScope {
	Arena& arena;
	Arena::Marker saved;

public:
	explicit ArenaScope( Arena& a ) noexcept : arena( a ), saved( a.mark() ) {}
	~ArenaScope() { arena.rewind( saved ); }
	ArenaScope( const ArenaScope& ) = delete;
	ArenaScope& operator=( const ArenaScope& ) = delete;
};

// ============================================================================
// 2. Fixed-Size Streaming Block / Slab Allocator
// Pre-reserves aligned 64 KB or 256 KB pages matching sequential disk/DMA I/O
// and OS decompression boundaries. O(1) acquire/release, zero fragmentation.
// ============================================================================
template <size_t BlockBytes = kStreamBlock64K, size_t Alignment = 4096> class SlabPool {
	static_assert( BlockBytes >= sizeof( uint32_t ) && std::has_single_bit( Alignment ) );
	static_assert( ( BlockBytes % Alignment ) == 0 || BlockBytes < Alignment );

	uint8_t* storage = nullptr;
	uint32_t blockCount = 0;
	uint32_t liveCount = 0;
	uint32_t freeHead = UINT32_MAX;
	std::vector<uint32_t> nextFree;
	std::vector<uint64_t> occupiedBits;

public:
	static constexpr size_t blockBytes = BlockBytes;

	explicit SlabPool( uint32_t maxBlocks )
		: blockCount( maxBlocks ), nextFree( maxBlocks, UINT32_MAX ),
		  occupiedBits( ( size_t( maxBlocks ) + 63u ) / 64u, 0ull ) {
		if ( !maxBlocks )
			return;
		const size_t total = size_t( maxBlocks ) * BlockBytes;
		void* p = nullptr;
		if ( posix_memalign( &p, std::max<size_t>( Alignment, kCacheLine ), total ) != 0 || !p )
			throw std::bad_alloc();
		storage = static_cast<uint8_t*>( p );
		for ( uint32_t i = 0; i + 1 < maxBlocks; ++i )
			nextFree[i] = i + 1;
		nextFree[maxBlocks - 1] = UINT32_MAX;
		freeHead = 0;
	}
	~SlabPool() { std::free( storage ); }
	SlabPool( const SlabPool& ) = delete;
	SlabPool& operator=( const SlabPool& ) = delete;

	void* acquire() noexcept {
		if ( freeHead == UINT32_MAX )
			return nullptr;
		const uint32_t idx = freeHead;
		freeHead = nextFree[idx];
		nextFree[idx] = UINT32_MAX;
		occupiedBits[idx >> 6u] |= ( uint64_t( 1u ) << ( idx & 63u ) );
		++liveCount;
		return storage + size_t( idx ) * BlockBytes;
	}

	bool release( void* ptr ) noexcept {
		if ( !ptr || !storage )
			return false;
		const auto* byte = static_cast<const uint8_t*>( ptr );
		if ( byte < storage )
			return false;
		const size_t diff = size_t( byte - storage );
		if ( ( diff % BlockBytes ) != 0 )
			return false;
		const uint32_t idx = uint32_t( diff / BlockBytes );
		if ( idx >= blockCount )
			return false;
		const uint64_t bit = uint64_t( 1u ) << ( idx & 63u );
		if ( ( occupiedBits[idx >> 6u] & bit ) == 0u )
			return false;
		occupiedBits[idx >> 6u] &= ~bit;
		nextFree[idx] = freeHead;
		freeHead = idx;
		--liveCount;
		return true;
	}

	uint32_t usedBlocks() const noexcept { return liveCount; }
	uint32_t capacityBlocks() const noexcept { return blockCount; }
	size_t usedBytes() const noexcept { return size_t( liveCount ) * BlockBytes; }
	size_t capacityBytes() const noexcept { return size_t( blockCount ) * BlockBytes; }
};

// ============================================================================
// 3. Relocatable Handle Arena & Incremental Background Defragmenter
// Long-lived resource & tile blobs are referenced strictly by generational
// handles, never raw pointers. Idle frame budgets incrementally slide live
// blocks toward the arena base and update the handle table atomically.
// ============================================================================
struct RelocatableHandle {
	uint32_t index = 0;
	uint32_t generation = 0;
	explicit operator bool() const noexcept { return generation != 0; }
	bool operator==( const RelocatableHandle& ) const = default;
};
static_assert( sizeof( RelocatableHandle ) == 8 );

template <class T> struct TypedHandle {
	RelocatableHandle raw{};
	explicit operator bool() const noexcept { return static_cast<bool>( raw ); }
	bool operator==( const TypedHandle& ) const = default;
};

class RelocatableHeap {
	static constexpr uint32_t kNil = UINT32_MAX;
	static constexpr uint32_t kMinShift = 4; // 16-byte minimum granularity
	static constexpr uint32_t kFlCount = 32; // covers 16 B .. 64 GiB
	static constexpr uint32_t kSlBits = 4;	 // 16 linear sub-bins per power-of-two bin
	static constexpr uint32_t kSlCount = 1u << kSlBits;

	struct Slot {
		size_t offset = 0;
		size_t size = 0;
		uint32_t spanIdx = kNil; // direct O(1) back-pointer into `spans`
		uint32_t alignment = 16;
		uint32_t generation = 1;
		uint32_t nextFree = kNil;
		bool alive = false;
		bool pinned = false;
	};
	struct SpanNode {
		size_t offset = 0;
		size_t size = 0;
		uint32_t prev = kNil;		// address-order doubly-linked list
		uint32_t next = kNil;		// address-order doubly-linked list
		uint32_t freePrev = kNil;	// TLSF segregated free-list link
		uint32_t freeNext = kNil;	// TLSF segregated free-list link
		uint32_t handleSlot = kNil; // kNil == free hole, otherwise index into `slots`
		uint8_t fl = 0;
		uint8_t sl = 0;
		bool inFreeList = false;
	};

	uint8_t* memory = nullptr;
	size_t totalBytes = 0;
	size_t liveBytes = 0;
	size_t freeSpanCount = 0;
	uint32_t freeSlotHead = kNil;
	uint32_t freeNodeHead = kNil;
	uint32_t headSpan = kNil;
	uint32_t tailSpan = kNil;
	uint32_t defragCursor = kNil;
	uint32_t maxAllocationAlignment = 16384u;
	uint32_t exactBinProbes = 4u;
	uint32_t flBitmap = 0;
	std::array<uint16_t, kFlCount> slBitmap{};
	std::array<std::array<uint32_t, kSlCount>, kFlCount> freeHeads{};
	std::vector<Slot> slots;
	std::vector<SpanNode> spans;

	static std::pair<uint32_t, uint32_t> mappingInsert( size_t size ) noexcept {
		if ( size < ( size_t( 1 ) << kMinShift ) )
			return { 0u, 0u };
		const uint32_t msb = uint32_t( std::bit_width( size ) - 1u );
		const uint32_t fl = msb - kMinShift;
		if ( fl >= kFlCount )
			return { kFlCount - 1u, kSlCount - 1u };
		const uint32_t sl = uint32_t( ( size >> ( msb - kSlBits ) ) ^ kSlCount );
		return { fl, sl };
	}

	static std::pair<uint32_t, uint32_t> mappingSearch( size_t size ) noexcept {
		if ( size < ( size_t( 1 ) << kMinShift ) )
			return { 0u, 0u };
		const uint32_t msb = uint32_t( std::bit_width( size ) - 1u );
		const uint32_t shift = msb - kSlBits;
		const size_t round = ( size_t( 1 ) << shift ) - 1u;
		const size_t rounded = ( size <= std::numeric_limits<size_t>::max() - round ) ? ( size + round ) : size;
		return mappingInsert( rounded );
	}

	uint32_t allocSpanNode() {
		if ( freeNodeHead != kNil ) {
			const uint32_t idx = freeNodeHead;
			freeNodeHead = spans[idx].next;
			spans[idx] = {};
			return idx;
		}
		const uint32_t idx = uint32_t( spans.size() );
		spans.emplace_back();
		return idx;
	}

	void recycleSpanNode( uint32_t idx ) noexcept {
		if ( defragCursor == idx )
			defragCursor = kNil;
		auto& node = spans[idx];
		node.offset = 0;
		node.size = 0;
		node.prev = kNil;
		node.next = freeNodeHead;
		node.freePrev = kNil;
		node.freeNext = kNil;
		node.handleSlot = kNil;
		node.fl = 0;
		node.sl = 0;
		node.inFreeList = false;
		freeNodeHead = idx;
	}

	void insertSpanAfter( uint32_t anchor, uint32_t node ) noexcept {
		const uint32_t nxt = spans[anchor].next;
		spans[node].prev = anchor;
		spans[node].next = nxt;
		spans[anchor].next = node;
		if ( nxt != kNil )
			spans[nxt].prev = node;
		else
			tailSpan = node;
	}

	void insertSpanBefore( uint32_t anchor, uint32_t node ) noexcept {
		const uint32_t prv = spans[anchor].prev;
		spans[node].prev = prv;
		spans[node].next = anchor;
		spans[anchor].prev = node;
		if ( prv != kNil )
			spans[prv].next = node;
		else
			headSpan = node;
	}

	void unlinkSpan( uint32_t idx ) noexcept {
		const uint32_t prv = spans[idx].prev;
		const uint32_t nxt = spans[idx].next;
		if ( prv != kNil )
			spans[prv].next = nxt;
		else
			headSpan = nxt;
		if ( nxt != kNil )
			spans[nxt].prev = prv;
		else
			tailSpan = prv;
		spans[idx].prev = kNil;
		spans[idx].next = kNil;
	}

	void insertFreeList( uint32_t idx ) noexcept {
		auto& node = spans[idx];
		const auto [fl, sl] = mappingInsert( node.size );
		const uint32_t oldHead = freeHeads[fl][sl];
		node.fl = uint8_t( fl );
		node.sl = uint8_t( sl );
		node.freePrev = kNil;
		node.freeNext = oldHead;
		node.inFreeList = true;
		if ( oldHead != kNil )
			spans[oldHead].freePrev = idx;
		freeHeads[fl][sl] = idx;
		slBitmap[fl] |= uint16_t( 1u << sl );
		flBitmap |= ( 1u << fl );
		++freeSpanCount;
	}

	void removeFreeList( uint32_t idx ) noexcept {
		auto& node = spans[idx];
		if ( !node.inFreeList )
			return;
		const uint32_t fl = node.fl;
		const uint32_t sl = node.sl;
		const uint32_t prv = node.freePrev;
		const uint32_t nxt = node.freeNext;
		if ( prv != kNil )
			spans[prv].freeNext = nxt;
		else
			freeHeads[fl][sl] = nxt;
		if ( nxt != kNil )
			spans[nxt].freePrev = prv;
		node.freePrev = kNil;
		node.freeNext = kNil;
		node.inFreeList = false;
		if ( freeHeads[fl][sl] == kNil ) {
			slBitmap[fl] &= uint16_t( ~( 1u << sl ) );
			if ( slBitmap[fl] == 0 )
				flBitmap &= ~( 1u << fl );
		}
		--freeSpanCount;
	}

	uint32_t coalesceFreeSpan( uint32_t idx ) noexcept {
		const uint32_t nxt = spans[idx].next;
		if ( nxt != kNil && spans[nxt].handleSlot == kNil ) {
			removeFreeList( nxt );
			spans[idx].size += spans[nxt].size;
			if ( defragCursor == nxt )
				defragCursor = idx;
			unlinkSpan( nxt );
			recycleSpanNode( nxt );
		}
		const uint32_t prv = spans[idx].prev;
		if ( prv != kNil && spans[prv].handleSlot == kNil ) {
			removeFreeList( prv );
			spans[prv].size += spans[idx].size;
			if ( defragCursor == idx )
				defragCursor = prv;
			unlinkSpan( idx );
			recycleSpanNode( idx );
			idx = prv;
		}
		insertFreeList( idx );
		return idx;
	}

	uint32_t findFreeSpan( size_t padded, uint32_t alignment ) const noexcept {
		if ( flBitmap == 0 )
			return kNil;

		// Fast Path 1: O(1) exact-bin head check for immediate reuse of matching freed blocks.
		const auto [fl0, sl0] = mappingInsert( padded );
		if ( ( slBitmap[fl0] & uint16_t( 1u << sl0 ) ) != 0 ) {
			uint32_t cur = freeHeads[fl0][sl0];
			for ( uint32_t probes = 0; cur != kNil && probes < exactBinProbes;
				  ++probes, cur = spans[cur].freeNext ) {
				const size_t start = spans[cur].offset;
				const size_t aligned = alignUp( start, alignment );
				if ( aligned + padded <= start + spans[cur].size )
					return cur;
			}
		}

		// Fast Path 2: O(1) TLSF guaranteed-fit lookup via countr_zero bitmaps.
		// All spans start on 16-byte boundaries, so worst-case alignment slack is (alignment - 16).
		const size_t alignSlack = alignment > 16u ? size_t( alignment - 16u ) : 0u;
		const size_t guaranteedNeed =
			( padded <= std::numeric_limits<size_t>::max() - alignSlack ) ? ( padded + alignSlack ) : padded;
		const auto [flNeed, slNeed] = mappingSearch( guaranteedNeed );

		const uint32_t slMap = uint32_t( slBitmap[flNeed] ) & ( ~0u << slNeed );
		if ( slMap != 0 ) {
			const uint32_t foundSl = uint32_t( std::countr_zero( slMap ) );
			const uint32_t idx = freeHeads[flNeed][foundSl];
			if ( idx != kNil ) {
				const size_t start = spans[idx].offset;
				const size_t aligned = alignUp( start, alignment );
				if ( aligned + padded <= start + spans[idx].size )
					return idx;
			}
		}
		if ( flNeed + 1u < kFlCount ) {
			const uint32_t flMap = flBitmap & ( ~0u << ( flNeed + 1u ) );
			if ( flMap != 0 ) {
				const uint32_t foundFl = uint32_t( std::countr_zero( flMap ) );
				const uint32_t sub = uint32_t( slBitmap[foundFl] );
				if ( sub != 0 ) {
					const uint32_t foundSl = uint32_t( std::countr_zero( sub ) );
					const uint32_t idx = freeHeads[foundFl][foundSl];
					if ( idx != kNil ) {
						const size_t start = spans[idx].offset;
						const size_t aligned = alignUp( start, alignment );
						if ( aligned + padded <= start + spans[idx].size )
							return idx;
					}
				}
			}
		}

		// Fallback Path 3 (near-OOM only): inspect bins in [(fl0, sl0) .. (flNeed, slNeed)]
		// so no valid aligned hole is ever rejected with a false OOM.
		const uint32_t flEnd = ( flNeed == kFlCount - 1u ) ? ( kFlCount - 1u ) : flNeed;
		uint32_t flScan = flBitmap & ( ~0u << fl0 );
		while ( flScan != 0 ) {
			const uint32_t fl = uint32_t( std::countr_zero( flScan ) );
			if ( fl > flEnd )
				break;
			flScan &= flScan - 1u;
			uint32_t sub = uint32_t( slBitmap[fl] );
			if ( fl == fl0 )
				sub &= ( ~0u << sl0 );
			while ( sub != 0 ) {
				const uint32_t sl = uint32_t( std::countr_zero( sub ) );
				sub &= sub - 1u;
				if ( fl == flNeed && sl > slNeed && flNeed != kFlCount - 1u )
					break;
				for ( uint32_t idx = freeHeads[fl][sl]; idx != kNil; idx = spans[idx].freeNext ) {
					const size_t start = spans[idx].offset;
					const size_t aligned = alignUp( start, alignment );
					if ( aligned + padded <= start + spans[idx].size )
						return idx;
				}
			}
		}
		return kNil;
	}

	uint32_t acquireSlot() {
		if ( freeSlotHead != kNil ) {
			const uint32_t idx = freeSlotHead;
			freeSlotHead = slots[idx].nextFree;
			slots[idx].nextFree = kNil;
			return idx;
		}
		const uint32_t idx = uint32_t( slots.size() );
		slots.emplace_back();
		return idx;
	}

	void initStorage( size_t capacityBytes, uint32_t maxAlignBytes, size_t slotReserve, size_t spanReserve,
					  uint32_t binProbes ) {
		if ( !std::has_single_bit( maxAlignBytes ) || maxAlignBytes < 16u )
			throw std::invalid_argument(
				"RelocatableHeap maxAllocationAlignmentBytes must be power of two >= 16" );
		maxAllocationAlignment = maxAlignBytes;
		exactBinProbes = std::max<uint32_t>( binProbes, 1u );
		const size_t baseAlign = std::max<size_t>( size_t( maxAllocationAlignment ), 4096u );
		totalBytes = alignUp( std::max<size_t>( capacityBytes, kStreamBlock64K ), baseAlign );
		void* p = nullptr;
		if ( posix_memalign( &p, baseAlign, totalBytes ) != 0 || !p )
			throw std::bad_alloc();
		memory = static_cast<uint8_t*>( p );
		for ( auto& row : freeHeads )
			row.fill( kNil );
		slots.reserve( std::max<size_t>( slotReserve, 1u ) );
		spans.reserve( std::max<size_t>( spanReserve, 2u ) );
		const uint32_t root = allocSpanNode();
		spans[root].offset = 0;
		spans[root].size = totalBytes;
		spans[root].handleSlot = kNil;
		headSpan = root;
		tailSpan = root;
		defragCursor = root;
		insertFreeList( root );
	}

public:
	struct Stats {
		size_t totalBytes = 0;
		size_t liveBytes = 0;
		size_t largestFreeBlock = 0;
		size_t freeHoleCount = 0;
		double fragmentationRatio = 0.0;
	};

	explicit RelocatableHeap( size_t capacityBytes = 64u * 1024u * 1024u ) {
		const size_t effective = alignUp( std::max<size_t>( capacityBytes, kStreamBlock64K ), 16384u );
		const size_t slotReserve = std::min<size_t>( std::max<size_t>( effective / 16384u, 64u ), 256u );
		const size_t spanReserve = std::min<size_t>( std::max<size_t>( effective / 8192u, 128u ), 512u );
		initStorage( capacityBytes, 16384u, slotReserve, spanReserve, 4u );
	}
	RelocatableHeap( size_t capacityBytes, const MemoryConfig& cfg ) {
		initStorage( capacityBytes, cfg.maxAllocationAlignmentBytes, cfg.initialHeapSlotReserve,
					 cfg.initialHeapSpanReserve, cfg.tlsfExactBinProbes );
	}
	explicit RelocatableHeap( const MemoryConfig& cfg )
		: RelocatableHeap( cfg.defaultRelocatableHeapBytes, cfg ) {}
	~RelocatableHeap() { std::free( memory ); }
	RelocatableHeap( const RelocatableHeap& ) = delete;
	RelocatableHeap& operator=( const RelocatableHeap& ) = delete;

	bool valid( RelocatableHandle h ) const noexcept {
		return h.generation != 0 && h.index < slots.size() && slots[h.index].alive &&
			   slots[h.index].generation == h.generation;
	}

	RelocatableHandle allocate( size_t bytes, uint32_t alignment = 16 ) {
		if ( !bytes || !std::has_single_bit( alignment ) || alignment > maxAllocationAlignment )
			throw std::invalid_argument( "Invalid relocatable allocation request" );
		if ( bytes > totalBytes )
			return {};
		const size_t padded = alignUp( bytes, 16 );
		if ( padded > totalBytes - liveBytes )
			return {};

		const uint32_t freeIdx = findFreeSpan( padded, alignment );
		if ( freeIdx == kNil )
			return {};

		const size_t spanStart = spans[freeIdx].offset;
		const size_t spanEnd = spanStart + spans[freeIdx].size;
		const size_t alignedStart = alignUp( spanStart, alignment );
		const size_t leadGap = alignedStart - spanStart;
		const size_t trailGap = spanEnd - ( alignedStart + padded );
		const size_t extraSpansNeeded = ( leadGap ? 1u : 0u ) + ( trailGap ? 1u : 0u );

		// Reserve slot & split-span storage before detaching `freeIdx` from the TLSF free list.
		if ( freeSlotHead == kNil && slots.size() == slots.capacity() )
			slots.reserve( slots.size() + 1u );
		if ( extraSpansNeeded > 0u && spans.capacity() - spans.size() < extraSpansNeeded )
			spans.reserve( spans.size() + extraSpansNeeded );

		const bool wasCursor = ( defragCursor == freeIdx );
		removeFreeList( freeIdx );

		const uint32_t slotIdx = acquireSlot();
		spans[freeIdx].offset = alignedStart;
		spans[freeIdx].size = padded;
		spans[freeIdx].handleSlot = slotIdx;

		uint32_t leadIdx = kNil;
		if ( leadGap != 0 ) {
			leadIdx = allocSpanNode();
			spans[leadIdx].offset = spanStart;
			spans[leadIdx].size = leadGap;
			spans[leadIdx].handleSlot = kNil;
			insertSpanBefore( freeIdx, leadIdx );
			insertFreeList( leadIdx );
		}
		uint32_t trailIdx = kNil;
		if ( trailGap != 0 ) {
			trailIdx = allocSpanNode();
			spans[trailIdx].offset = alignedStart + padded;
			spans[trailIdx].size = trailGap;
			spans[trailIdx].handleSlot = kNil;
			insertSpanAfter( freeIdx, trailIdx );
			insertFreeList( trailIdx );
		}
		if ( wasCursor )
			defragCursor = ( leadIdx != kNil ) ? leadIdx : ( ( trailIdx != kNil ) ? trailIdx : kNil );

		auto& s = slots[slotIdx];
		s.offset = alignedStart;
		s.size = padded;
		s.spanIdx = freeIdx;
		s.alignment = alignment;
		s.alive = true;
		s.pinned = false;
		liveBytes += padded;
		return { slotIdx, s.generation };
	}

	bool free( RelocatableHandle h ) noexcept {
		if ( !valid( h ) )
			return false;
		auto& s = slots[h.index];
		const uint32_t spanIdx = s.spanIdx;
		if ( spanIdx == kNil || spanIdx >= spans.size() || spans[spanIdx].handleSlot != h.index )
			return false;
		liveBytes -= s.size;
		spans[spanIdx].handleSlot = kNil;
		const uint32_t coalesced = coalesceFreeSpan( spanIdx );
		if ( defragCursor == kNil || spans[coalesced].offset < spans[defragCursor].offset )
			defragCursor = coalesced;
		s.alive = false;
		s.pinned = false;
		s.size = 0;
		s.spanIdx = kNil;
		if ( ++s.generation == 0 )
			++s.generation;
		s.nextFree = freeSlotHead;
		freeSlotHead = h.index;
		return true;
	}

	void pin( RelocatableHandle h, bool pinned = true ) noexcept {
		if ( valid( h ) ) {
			slots[h.index].pinned = pinned;
			if ( !pinned )
				defragCursor = kNil;
		}
	}

	void* resolve( RelocatableHandle h ) noexcept {
		return valid( h ) ? memory + slots[h.index].offset : nullptr;
	}
	const void* resolve( RelocatableHandle h ) const noexcept {
		return valid( h ) ? memory + slots[h.index].offset : nullptr;
	}
	template <class T> T* resolveAs( TypedHandle<T> h ) noexcept { return static_cast<T*>( resolve( h.raw ) ); }
	template <class T> const T* resolveAs( TypedHandle<T> h ) const noexcept {
		return static_cast<const T*>( resolve( h.raw ) );
	}
	size_t sizeOf( RelocatableHandle h ) const noexcept { return valid( h ) ? slots[h.index].size : 0; }
	size_t usedBytes() const noexcept { return liveBytes; }
	size_t freeBytes() const noexcept { return totalBytes - liveBytes; }
	size_t capacityBytes() const noexcept { return totalBytes; }
	size_t fragmentCount() const noexcept { return freeSpanCount; }
	uint32_t maxAllocationAlignmentBytes() const noexcept { return maxAllocationAlignment; }
	size_t slotCapacity() const noexcept { return slots.capacity(); }
	size_t spanCapacity() const noexcept { return spans.capacity(); }

	// Incremental sliding defragmentation bounded by `budgetBytes` per frame.
	// Moves unpinned live blocks down into preceding holes in O(1) per block
	// (zero vector shifts; pre-acquires any spare span node before memmove so
	// allocation failure can never leak postHole or corrupt live memory),
	// updates handle offsets atomically in place, and returns bytes relocated.
	// Optional `onRelocate(RelocatableHandle, void* newAddr, ptrdiff_t delta)`
	// lets callers patch any self-relative internal metadata if needed.
	template <class OnRelocate> size_t defragmentStep( size_t budgetBytes, OnRelocate&& onRelocate ) {
		if ( budgetBytes == 0 || freeSpanCount == 0 )
			return 0;
		if ( freeSpanCount == 1 && tailSpan != kNil && spans[tailSpan].handleSlot == kNil )
			return 0;

		size_t moved = 0;
		auto runFrom = [&]( uint32_t startCur ) {
			uint32_t cur = startCur;
			while ( cur != kNil && moved < budgetBytes ) {
				if ( spans[cur].handleSlot != kNil ) {
					cur = spans[cur].next;
					continue;
				}
				const uint32_t liveIdx = spans[cur].next;
				if ( liveIdx == kNil ) {
					defragCursor = cur;
					break;
				}
				if ( spans[liveIdx].handleSlot == kNil ) {
					cur = liveIdx;
					continue;
				}
				const uint32_t slotIdx = spans[liveIdx].handleSlot;
				auto& s = slots[slotIdx];
				if ( s.pinned ) {
					cur = spans[liveIdx].next;
					continue;
				}
				const size_t holeStart = spans[cur].offset;
				const size_t dstOffset = alignUp( holeStart, s.alignment );
				if ( dstOffset >= s.offset ) {
					cur = spans[liveIdx].next;
					continue;
				}
				const size_t blockSize = s.size;
				if ( moved > 0 && moved + blockSize > budgetBytes ) {
					defragCursor = cur;
					break;
				}

				const size_t oldOffset = s.offset;
				const uint32_t generation = s.generation;
				const ptrdiff_t delta = ptrdiff_t( dstOffset ) - ptrdiff_t( oldOffset );
				const size_t preGap = dstOffset - holeStart;
				const size_t postHole = oldOffset - dstOffset;

				// Acquire spare span node BEFORE memmove and metadata mutation so an allocation
				// failure leaves live memory, handles, and free spans 100% untouched.
				uint32_t postIdx = kNil;
				if ( preGap != 0 )
					postIdx = allocSpanNode();

				std::memmove( memory + dstOffset, memory + oldOffset, blockSize );
				s.offset = dstOffset;

				removeFreeList( cur );
				uint32_t mergedHole = kNil;
				if ( preGap == 0 ) {
					unlinkSpan( cur );
					spans[liveIdx].offset = dstOffset;
					spans[cur].offset = dstOffset + blockSize;
					spans[cur].size = postHole;
					spans[cur].handleSlot = kNil;
					insertSpanAfter( liveIdx, cur );
					mergedHole = coalesceFreeSpan( cur );
				} else {
					spans[cur].offset = holeStart;
					spans[cur].size = preGap;
					spans[cur].handleSlot = kNil;
					insertFreeList( cur );
					spans[liveIdx].offset = dstOffset;
					spans[postIdx].offset = dstOffset + blockSize;
					spans[postIdx].size = postHole;
					spans[postIdx].handleSlot = kNil;
					insertSpanAfter( liveIdx, postIdx );
					mergedHole = coalesceFreeSpan( postIdx );
				}

				moved += blockSize;
				cur = mergedHole;
				defragCursor = mergedHole;
				onRelocate( RelocatableHandle{ slotIdx, generation }, memory + dstOffset, delta );
			}
		};

		const bool usedCursor = ( defragCursor != kNil && defragCursor != headSpan );
		runFrom( defragCursor != kNil ? defragCursor : headSpan );
		if ( moved == 0 && usedCursor ) {
			defragCursor = headSpan;
			runFrom( headSpan );
		}
		return moved;
	}

	size_t defragmentStep( size_t budgetBytes ) {
		return defragmentStep( budgetBytes, []( RelocatableHandle, void*, ptrdiff_t ) {} );
	}

	Stats stats() const noexcept {
		Stats out{};
		out.totalBytes = totalBytes;
		out.liveBytes = liveBytes;
		out.freeHoleCount = freeSpanCount;
		if ( flBitmap != 0 ) {
			const uint32_t maxFl = uint32_t( std::bit_width( flBitmap ) - 1u );
			const uint32_t sub = uint32_t( slBitmap[maxFl] );
			if ( sub != 0 ) {
				const uint32_t maxSl = uint32_t( std::bit_width( sub ) - 1u );
				for ( uint32_t idx = freeHeads[maxFl][maxSl]; idx != kNil; idx = spans[idx].freeNext )
					out.largestFreeBlock = std::max( out.largestFreeBlock, spans[idx].size );
			}
		}
		const size_t freeTotal = totalBytes - liveBytes;
		if ( freeTotal > 0 )
			out.fragmentationRatio = 1.0 - double( out.largestFreeBlock ) / double( freeTotal );
		return out;
	}
};

} // namespace engine::core
