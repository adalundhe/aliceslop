#pragma once
#ifndef ORRA_ENGINE_RENDER_FRAME_SYNC_RING_H_INCLUDED
#define ORRA_ENGINE_RENDER_FRAME_SYNC_RING_H_INCLUDED

// Shared C++20 / Metal Shading Language ABI for OrraMetal's lock-free
// multi-frame CPU<->GPU coordinator, UMA upload arena, and async readback ring.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_FS_CONST static constant constexpr
#define ORRA_FS_INIT( x )
#else
#include <cstddef>
#include <cstdint>
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif
#define ORRA_FS_CONST inline constexpr
#define ORRA_FS_INIT( x ) = x
#endif

namespace engine {
namespace render {

// Hardware-derived ABI invariants: Metal macOS constant buffer offset alignment (256 B)
// and Apple Silicon L1/L2 cache line size (128 B).
ORRA_FS_CONST uint32_t kFrameSyncUploadAlignment = 256u;
ORRA_FS_CONST uint32_t kFrameSyncCacheLineBytes = 128u;
ORRA_FS_CONST uint32_t kFrameSyncMaxSlots = 8u;
ORRA_FS_CONST uint32_t kFrameSyncMaxOverflowBuffers = 64u;
ORRA_FS_CONST uint32_t kFrameSyncInvalidSlot = 0xffffffffu;

enum FrameSyncAllocationFlags : uint32_t {
	kFrameSyncFlagNone = 0u,
	kFrameSyncFlagOverflow = 1u << 0u,
	kFrameSyncFlagReadback = 1u << 1u,
};

// GPU-readable descriptor referencing a slice within an upload or readback arena (32 bytes).
struct FrameSyncSliceDesc {
	uint32_t offsetBytes ORRA_FS_INIT( 0u );
	uint32_t sizeBytes ORRA_FS_INIT( 0u );
	uint32_t slotIndex ORRA_FS_INIT( kFrameSyncInvalidSlot );
	uint32_t flags ORRA_FS_INIT( kFrameSyncFlagNone );
	uint64_t frameTicket ORRA_FS_INIT( 0ull );
	uint64_t userTag ORRA_FS_INIT( 0ull );
};
static_assert( sizeof( FrameSyncSliceDesc ) == 32, "FrameSyncSliceDesc ABI must be 32 bytes" );

// Bounded coordinator telemetry snapshot (184 bytes, identical layout on CPU and Metal GPU).
struct FrameSyncStats {
	uint64_t currentFrameTicket ORRA_FS_INIT( 0ull );
	uint64_t lastSubmittedTicket ORRA_FS_INIT( 0ull );
	uint64_t completedFrameTicket ORRA_FS_INIT( 0ull );
	uint64_t currentComputeTicket ORRA_FS_INIT( 0ull );
	uint64_t currentGraphicsReadyTicket ORRA_FS_INIT( 0ull );
	uint64_t totalFramesBegun ORRA_FS_INIT( 0ull );
	uint64_t totalFramesEnded ORRA_FS_INIT( 0ull );
	uint64_t totalGpuWaits ORRA_FS_INIT( 0ull );
	uint64_t totalWaitTimeouts ORRA_FS_INIT( 0ull );
	uint64_t totalWaitTimeNs ORRA_FS_INIT( 0ull );
	uint64_t maxWaitTimeNs ORRA_FS_INIT( 0ull );
	uint64_t totalUploadAllocations ORRA_FS_INIT( 0ull );
	uint64_t totalUploadBytes ORRA_FS_INIT( 0ull );
	uint64_t peakFrameUploadBytes ORRA_FS_INIT( 0ull );
	uint64_t overflowCount ORRA_FS_INIT( 0ull );
	uint64_t overflowRetiredCount ORRA_FS_INIT( 0ull );
	uint64_t overflowRejectedCount ORRA_FS_INIT( 0ull );
	uint64_t totalReadbackAllocations ORRA_FS_INIT( 0ull );
	uint64_t totalReadbackBytes ORRA_FS_INIT( 0ull );
	uint64_t readbackHits ORRA_FS_INIT( 0ull );
	uint64_t readbackPendingMisses ORRA_FS_INIT( 0ull );
	uint32_t activeSlotIndex ORRA_FS_INIT( kFrameSyncInvalidSlot );
	uint32_t maxFramesInFlight ORRA_FS_INIT( 0u );
	uint32_t inFlightCount ORRA_FS_INIT( 0u );
	uint32_t activeOverflowBuffers ORRA_FS_INIT( 0u );
};
static_assert( sizeof( FrameSyncStats ) == 184, "FrameSyncStats ABI must be 184 bytes" );

#if !defined( __METAL_VERSION__ ) && defined( __OBJC__ )

// Host-only UMA allocation handle (Objective-C++ only to preserve strict C++ ODR across .cpp and .mm TUs).
// Only FrameSyncSliceDesc crosses the CPU->GPU ABI boundary.
struct FrameSyncAllocation {
	void* cpuPtr = nullptr;
	uint64_t offsetBytes = 0ull;
	uint64_t sizeBytes = 0ull;
	uint64_t frameTicket = 0ull;
	uint32_t slotIndex = kFrameSyncInvalidSlot;
	uint32_t flags = kFrameSyncFlagNone;
	id<MTLBuffer> buffer = nil;

	[[nodiscard]] bool valid() const noexcept {
		return cpuPtr != nullptr && sizeBytes > 0ull && slotIndex != kFrameSyncInvalidSlot;
	}

	[[nodiscard]] bool isOverflow() const noexcept { return ( flags & kFrameSyncFlagOverflow ) != 0u; }

	[[nodiscard]] bool isReadback() const noexcept { return ( flags & kFrameSyncFlagReadback ) != 0u; }

	[[nodiscard]] FrameSyncSliceDesc toSliceDesc( uint64_t userTag = 0ull ) const noexcept {
		return FrameSyncSliceDesc{
			static_cast<uint32_t>( offsetBytes ),
			static_cast<uint32_t>( sizeBytes ),
			slotIndex,
			flags,
			frameTicket,
			userTag,
		};
	}
};

#endif // !defined( __METAL_VERSION__ ) && defined( __OBJC__ )

} // namespace render
} // namespace engine

#undef ORRA_FS_CONST
#undef ORRA_FS_INIT

#endif // ORRA_ENGINE_RENDER_FRAME_SYNC_RING_H_INCLUDED
