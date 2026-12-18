// Core: memory that a frame never asks the system for.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/Memory.hpp"

#include <cstring>

namespace core = engine::core;

namespace {

// --- The frame's arena ------------------------------------------------------------------------------------

// The arena's two ways in: one answers with nothing at the budget, the other throws.
enum class ArenaCall { TryAllocate, Allocate };

// What a frame keeps for its whole length, the guide's 4096 floats, and then a function's scratch inside one
// ArenaScope, in blocks a little short of a multiple of the cache line so that the padding shows.
struct Scratchwork {
	uint32_t keptBytes = 16384;
	uint32_t allocations = 48, bytesEach = 60000, alignmentBytes = 128;
	ArenaCall call = ArenaCall::TryAllocate;
};

// What the arena said it had used after one allocation inside the scope, and whether it gave the block.
struct Bump {
	uint64_t usedBytes = 0;
	bool granted = false;
};

struct Spent {
	uint64_t usedInScopeBytes = 0, peakBytes = 0, usedAfterScopeBytes = 0, capacityBytes = 0;
	uint32_t refusedAllocations = 0;
	std::vector<Bump> bumps;
};

// --- The heap of what is streamed -------------------------------------------------------------------------

// The guide's streamed tiles: 32 of 32 KiB on 16 KiB boundaries in 4 MiB, every second one freed again, and
// one pinned as if the GPU were reading it.
struct Tiles {
	uint32_t heapBytes = 4u * 1024u * 1024u;
	uint32_t tiles = 32, tileBytes = 32768, alignmentBytes = 16384;
	uint32_t freeEvery = 2;
	int32_t pinnedTile = 5;
};

// What an idle frame may copy, whether the pin still holds, and a block the game would like to have: more than
// any hole is and less than is free. The guide spends 128 KiB a frame; one tile a frame shows the slide.
struct Idle {
	uint32_t budgetBytes = 32768;
	bool pinned = true;
	uint32_t probeBytes = 3600000;
};

void stamp( void* at, size_t bytes, uint32_t with ) {
	std::memcpy( at, &with, sizeof with );
	std::memcpy( static_cast<uint8_t*>( at ) + bytes - sizeof with, &with, sizeof with );
}

[[nodiscard]] bool stamped( const void* at, size_t bytes, uint32_t with ) {
	uint32_t first = 0, last = 0;
	std::memcpy( &first, at, sizeof first );
	std::memcpy( &last, static_cast<const uint8_t*>( at ) + bytes - sizeof last, sizeof last );
	return first == with && last == with;
}

// The heap with its tiles in it, each written with its own number at both ends.
struct Streamed {
	struct Tile {
		core::RelocatableHandle handle;
		uint32_t number = 0;
	};
	core::RelocatableHeap heap;
	std::vector<Tile> live;
	std::vector<core::RelocatableHandle> freed;
	core::RelocatableHandle pinnedHandle{};
	const void* pinnedAt = nullptr;
	bool pinned = false;
	uint32_t tileBytes = 0, alignmentBytes = 16, refusedTiles = 0;

	Streamed( const Tiles& in, const core::MemoryConfig& config )
		: heap( in.heapBytes, config ), tileBytes( in.tileBytes ), alignmentBytes( in.alignmentBytes ) {
		std::vector<Tile> all;
		for ( uint32_t i = 0; i < in.tiles; ++i ) {
			const core::RelocatableHandle handle = heap.allocate( in.tileBytes, in.alignmentBytes );
			if ( !handle ) {
				++refusedTiles;
				continue;
			}
			stamp( heap.resolve( handle ), in.tileBytes, i );
			all.push_back( { handle, i } );
		}
		for ( const Tile& tile : all ) {
			if ( int32_t( tile.number ) == in.pinnedTile ) {
				heap.pin( tile.handle, true );
				pinnedHandle = tile.handle;
				pinned = true;
			}
		}
		for ( const Tile& tile : all ) {
			if ( in.freeEvery && tile.number % in.freeEvery == 0 && heap.free( tile.handle ) )
				freed.push_back( tile.handle );
			else
				live.push_back( tile );
		}
		pinnedAt = heap.resolve( pinnedHandle );
	}
};

struct Compacted {
	double fragmentationRatio = 0.;
	uint64_t freeHoleCount = 0, largestFreeBlockBytes = 0, liveBytes = 0, totalBytes = 0;
	uint64_t movedBytes = 0;
	uint32_t relocatedBlocks = 0;
	bool probeFits = false, pinnedTileMoved = false;
	uint32_t survivorsIntact = 0, survivorsAligned = 0, freedStillValid = 0, refusedTiles = 0;
};

const orra::bench::Bound memory{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/Memory.hpp", "Frame arena bump allocation, scoped rewind and budget" )
		.config<core::MemoryConfig>()
		.input<Scratchwork>()
		.limit( "keptBytes", 0, 1 << 26 )
		.limit( "allocations", 0, 4096 )
		.limit( "bytesEach", 0, 1 << 26 )
		.limit( "alignmentBytes", 0, 128 )
		.answer( []( const Scratchwork& in, const core::MemoryConfig& config ) {
			core::Arena arena( config );
			const auto take = [&]( size_t bytes ) {
				return in.call == ArenaCall::Allocate ? arena.allocate( bytes, in.alignmentBytes )
													  : arena.tryAllocate( bytes, in.alignmentBytes );
			};
			Spent out;
			out.capacityBytes = arena.capacity();
			out.refusedAllocations += !take( in.keptBytes );
			{
				const core::ArenaScope scope( arena );
				for ( uint32_t i = 0; i < in.allocations; ++i ) {
					const bool granted = take( in.bytesEach ) != nullptr;
					out.refusedAllocations += !granted;
					out.bumps.push_back( { arena.used(), granted } );
				}
				out.usedInScopeBytes = arena.used();
			}
			out.usedAfterScopeBytes = arena.used();
			out.peakBytes = arena.peak();
			return out;
		} )
		.sweep( "allocations", 0, 96 );

	bind.at( "OrraMetal/Engine/Core/Memory.hpp", "Relocatable heap fragmentation, pinning and incremental compaction",
			 "Relocatable heap" )
		.config<core::MemoryConfig>()
		.input<Tiles>()
		.input<Idle>()
		.limit( "heapBytes", 65536, 1 << 26 )
		.limit( "tiles", 1, 512 )
		.limit( "tileBytes", 16, 1 << 22 )
		.limit( "alignmentBytes", 1, 1 << 20 )
		.limit( "freeEvery", 0, 16 )
		.limit( "pinnedTile", -1, 511 )
		.limit( "budgetBytes", 0, 1 << 22 )
		.limit( "probeBytes", 0, 1 << 26 )
		.make( []( const Tiles& in, const core::MemoryConfig& config ) { return Streamed( in, config ); } )
		.step( []( Streamed& made, const Idle& in ) {
			if ( made.pinnedHandle && in.pinned != made.pinned ) {
				made.heap.pin( made.pinnedHandle, in.pinned );
				made.pinned = in.pinned;
			}
			Compacted out;
			out.movedBytes = made.heap.defragmentStep(
				in.budgetBytes, [&]( core::RelocatableHandle, void*, ptrdiff_t ) { ++out.relocatedBlocks; } );
			const core::RelocatableHeap::Stats stats = made.heap.stats();
			out.fragmentationRatio = stats.fragmentationRatio;
			out.freeHoleCount = stats.freeHoleCount;
			out.largestFreeBlockBytes = stats.largestFreeBlock;
			out.liveBytes = stats.liveBytes;
			out.totalBytes = stats.totalBytes;
			if ( in.probeBytes ) {
				const core::RelocatableHandle probe = made.heap.allocate( in.probeBytes, made.alignmentBytes );
				out.probeFits = bool( probe );
				made.heap.free( probe );
			}
			for ( const Streamed::Tile& tile : made.live ) {
				const void* at = made.heap.resolve( tile.handle );
				out.survivorsIntact += at && stamped( at, made.tileBytes, tile.number );
				out.survivorsAligned += at && reinterpret_cast<uintptr_t>( at ) % made.alignmentBytes == 0;
			}
			for ( const core::RelocatableHandle handle : made.freed )
				out.freedStillValid += made.heap.valid( handle );
			out.pinnedTileMoved = made.heap.resolve( made.pinnedHandle ) != made.pinnedAt;
			out.refusedTiles = made.refusedTiles;
			return out;
		} )
		.over( "budgetBytes", { { 0., 0. }, { .2, 0. }, { .2, 32768. } } )
		.over( "pinned", { { 0., 1. }, { .8, 0. } } )
		.during( 1.5, 30. );
} };

} // namespace
