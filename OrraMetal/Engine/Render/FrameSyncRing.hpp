#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/FrameSyncRing.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

#if defined( __APPLE__ )
#include <Availability.h>
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 140400
#include <os/clock.h>
#include <os/os_sync_wait_on_address.h>
#define ORRA_FRAMESYNC_HAS_DARWIN_FUTEX 1
#else
#define ORRA_FRAMESYNC_HAS_DARWIN_FUTEX 0
#endif
#else
#define ORRA_FRAMESYNC_HAS_DARWIN_FUTEX 0
#endif

#ifdef __OBJC__
#include <dispatch/dispatch.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render {

enum class FrameSyncError : uint8_t {
	DeviceUnavailable = 0,
	InvalidConfig,
	QueueCreationFailed,
	EventCreationFailed,
	BufferAllocationFailed,
	NotInitialized,
	FrameAlreadyActive,
	NoActiveFrame,
	WaitTimedOut,
	InvalidCommandBuffer,
	AllocationTooLarge,
	OverflowLimitReached,
};

[[nodiscard]] constexpr std::string_view frameSyncErrorName( FrameSyncError err ) noexcept {
	switch ( err ) {
		case FrameSyncError::DeviceUnavailable:
			return "DeviceUnavailable";
		case FrameSyncError::InvalidConfig:
			return "InvalidConfig";
		case FrameSyncError::QueueCreationFailed:
			return "QueueCreationFailed";
		case FrameSyncError::EventCreationFailed:
			return "EventCreationFailed";
		case FrameSyncError::BufferAllocationFailed:
			return "BufferAllocationFailed";
		case FrameSyncError::NotInitialized:
			return "NotInitialized";
		case FrameSyncError::FrameAlreadyActive:
			return "FrameAlreadyActive";
		case FrameSyncError::NoActiveFrame:
			return "NoActiveFrame";
		case FrameSyncError::WaitTimedOut:
			return "WaitTimedOut";
		case FrameSyncError::InvalidCommandBuffer:
			return "InvalidCommandBuffer";
		case FrameSyncError::AllocationTooLarge:
			return "AllocationTooLarge";
		case FrameSyncError::OverflowLimitReached:
			return "OverflowLimitReached";
	}
	return "Unknown";
}

struct FrameSyncRingConfig {
	uint32_t maxFramesInFlight = 3u;
	uint64_t uploadArenaBytesPerFrame = 4194304ull;
	uint32_t uploadAlignmentBytes = kFrameSyncUploadAlignment;
	uint32_t maxOverflowBuffersPerFrame = 8u;
	uint64_t readbackArenaBytesPerFrame = 262144ull;
	uint32_t waitTimeoutMs = 5000u;
	bool enableAsyncComputeQueue = true;

	[[nodiscard]] bool operator==( const FrameSyncRingConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		if ( maxFramesInFlight < 1u || maxFramesInFlight > kFrameSyncMaxSlots ) {
			return false;
		}
		if ( uploadArenaBytesPerFrame < 65536ull || uploadArenaBytesPerFrame > 268435456ull ) {
			return false;
		}
		if ( uploadAlignmentBytes < 16u || uploadAlignmentBytes > 4096u ||
			 !std::has_single_bit( uploadAlignmentBytes ) ) {
			return false;
		}
		if ( maxOverflowBuffersPerFrame > kFrameSyncMaxOverflowBuffers ) {
			return false;
		}
		if ( readbackArenaBytesPerFrame < 4096ull || readbackArenaBytesPerFrame > 67108864ull ) {
			return false;
		}
		if ( waitTimeoutMs < 10u || waitTimeoutMs > 60000u ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] static engine::core::ConfigResult<FrameSyncRingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FrameSyncRingConfig cfg{};
		cfg.maxFramesInFlight = r.requireUint( "max_frames_in_flight", 1u, kFrameSyncMaxSlots );
		cfg.uploadArenaBytesPerFrame =
			static_cast<uint64_t>( r.requireInt64( "upload_arena_bytes_per_frame", 65536ll, 268435456ll ) );
		cfg.uploadAlignmentBytes = r.requirePowerOfTwoUint( "upload_alignment_bytes", 16u, 4096u );
		cfg.maxOverflowBuffersPerFrame =
			r.requireUint( "max_overflow_buffers_per_frame", 0u, kFrameSyncMaxOverflowBuffers );
		cfg.readbackArenaBytesPerFrame =
			static_cast<uint64_t>( r.requireInt64( "readback_arena_bytes_per_frame", 4096ll, 67108864ll ) );
		cfg.waitTimeoutMs = r.requireUint( "wait_timeout_ms", 10u, 60000u );
		cfg.enableAsyncComputeQueue = r.requireBool( "enable_async_compute_queue" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FrameSyncRingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<FrameSyncRingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FrameSyncRingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FrameSyncRingConfig>( "Render/FrameSyncRing" );
	}
};

struct FrameContext {
	uint64_t frameTicket = 0ull;
	uint32_t slotIndex = kFrameSyncInvalidSlot;
	uint32_t maxFramesInFlight = 0u;
	uint64_t completedTicket = 0ull;
	uint64_t waitDurationNs = 0ull;
	bool waitedForGpu = false;
};

struct CompletedReadback {
	const void* cpuPtr = nullptr;
	uint64_t usedBytes = 0ull;
	uint64_t capacityBytes = 0ull;
	uint64_t frameTicket = 0ull;
	uint32_t slotIndex = kFrameSyncInvalidSlot;

	[[nodiscard]] constexpr bool valid() const noexcept {
		return cpuPtr != nullptr && frameTicket > 0ull && slotIndex != kFrameSyncInvalidSlot;
	}
};

[[nodiscard]] constexpr uint64_t alignUpPowerOfTwo( uint64_t value, uint64_t alignment ) noexcept {
	const uint64_t mask = alignment - 1ull;
	return ( value + mask ) & ~mask;
}

[[nodiscard]] constexpr uint32_t frameSlotForTicket( uint64_t frameTicket,
													 uint32_t maxFramesInFlight ) noexcept {
	if ( frameTicket == 0ull || maxFramesInFlight == 0u ) {
		return kFrameSyncInvalidSlot;
	}
	return static_cast<uint32_t>( ( frameTicket - 1ull ) % static_cast<uint64_t>( maxFramesInFlight ) );
}

namespace detail {

[[nodiscard]] inline uint64_t frameSyncSteadyNowNs() noexcept {
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>(
									  std::chrono::steady_clock::now().time_since_epoch() )
									  .count() );
}

#ifdef __OBJC__
static_assert( sizeof( std::atomic<uint32_t> ) == sizeof( uint32_t ) &&
			   alignof( std::atomic<uint32_t> ) >= alignof( uint32_t ) );

inline void frameSyncWakeAll( std::atomic<uint32_t>& epoch, dispatch_semaphore_t fallbackSem ) noexcept {
#if ORRA_FRAMESYNC_HAS_DARWIN_FUTEX
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
	(void)fallbackSem;
	(void)os_sync_wake_by_address_all( static_cast<void*>( &epoch ), sizeof( uint32_t ),
									   OS_SYNC_WAKE_BY_ADDRESS_NONE );
#else
	if ( __builtin_available( macOS 14.4, * ) ) {
		(void)os_sync_wake_by_address_all( static_cast<void*>( &epoch ), sizeof( uint32_t ),
										   OS_SYNC_WAKE_BY_ADDRESS_NONE );
	} else if ( fallbackSem != nullptr ) {
		dispatch_semaphore_signal( fallbackSem );
	}
#endif
#else
	(void)epoch;
	if ( fallbackSem != nullptr ) {
		dispatch_semaphore_signal( fallbackSem );
	}
#endif
}

inline void frameSyncWaitTimed( std::atomic<uint32_t>& epoch, uint32_t expectedEpoch, uint64_t timeoutNs,
								dispatch_semaphore_t fallbackSem ) noexcept {
	const uint64_t clampedNs = std::max<uint64_t>( 1ull, timeoutNs );
#if ORRA_FRAMESYNC_HAS_DARWIN_FUTEX
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED ) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 140400
	(void)fallbackSem;
	(void)os_sync_wait_on_address_with_timeout(
		static_cast<void*>( &epoch ), static_cast<uint64_t>( expectedEpoch ), sizeof( uint32_t ),
		OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, clampedNs );
#else
	if ( __builtin_available( macOS 14.4, * ) ) {
		(void)os_sync_wait_on_address_with_timeout(
			static_cast<void*>( &epoch ), static_cast<uint64_t>( expectedEpoch ), sizeof( uint32_t ),
			OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, clampedNs );
	} else if ( fallbackSem != nullptr ) {
		const uint64_t maxI64 = static_cast<uint64_t>( std::numeric_limits<int64_t>::max() );
		const int64_t deltaNs = static_cast<int64_t>( std::min<uint64_t>( clampedNs, maxI64 ) );
		(void)dispatch_semaphore_wait( fallbackSem, dispatch_time( DISPATCH_TIME_NOW, deltaNs ) );
	}
#endif
#else
	(void)epoch;
	(void)expectedEpoch;
	if ( fallbackSem != nullptr ) {
		const uint64_t maxI64 = static_cast<uint64_t>( std::numeric_limits<int64_t>::max() );
		const int64_t deltaNs = static_cast<int64_t>( std::min<uint64_t>( clampedNs, maxI64 ) );
		(void)dispatch_semaphore_wait( fallbackSem, dispatch_time( DISPATCH_TIME_NOW, deltaNs ) );
	}
#endif
}
#endif // __OBJC__

} // namespace detail

#ifdef __OBJC__

// Lock-free multi-frame CPU<->GPU coordinator built on monotonic 64-bit MTLSharedEvent
// timelines, per-frame UMA linear bump upload arenas, bounded overflow retirement,
// zero-stall async GPU->CPU readback rings, and Graphics<->AsyncCompute handoffs.
class FrameSyncRing {
	static constexpr uint64_t kMaxSingleAllocationBytes = 1ull << 30u;

	struct WaitBridge {
		alignas( kFrameSyncCacheLineBytes ) std::atomic<uint32_t> wakeEpoch{ 0u };
		dispatch_semaphore_t fallbackSem = nullptr;
	};

	struct alignas( kFrameSyncCacheLineBytes ) FrameSlot {
		alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> uploadBumpOffset{ 0ull };
		alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> readbackBumpOffset{ 0ull };
		alignas( kFrameSyncCacheLineBytes ) std::atomic<uint32_t> overflowCount{ 0u };
		std::atomic<uint64_t> frameUploadBytes{ 0ull };
		std::atomic<uint64_t> frameUploadAllocs{ 0ull };
		std::atomic<uint64_t> frameReadbackAllocs{ 0ull };
		uint64_t activeTicket = 0ull;
		uint64_t lastSubmittedTicket = 0ull;
		uint64_t submittedReadbackBytes = 0ull;
		id<MTLBuffer> uploadBuffer = nil;
		void* uploadCpuBase = nullptr;
		id<MTLBuffer> readbackBuffer = nil;
		void* readbackCpuBase = nullptr;
		std::array<id<MTLBuffer>, kFrameSyncMaxOverflowBuffers> overflowBuffers{};
	};

	FrameSyncRingConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> graphicsQueue_ = nil;
	id<MTLCommandQueue> asyncComputeQueue_ = nil;
	id<MTLSharedEvent> sharedEvent_ = nil;
	id<MTLSharedEvent> computeEvent_ = nil;
	id<MTLSharedEvent> graphicsReadyEvent_ = nil;
	dispatch_queue_t listenerQueue_ = nullptr;
	MTLSharedEventListener* eventListener_ = nil;
	std::shared_ptr<WaitBridge> waitBridge_{};

	std::array<FrameSlot, kFrameSyncMaxSlots> slots_{};

	uint64_t frameTicket_ = 0ull;
	uint64_t lastSubmittedTicket_ = 0ull;
	uint32_t activeSlotIndex_ = kFrameSyncInvalidSlot;
	bool initialized_ = false;
	bool frameActive_ = false;

	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> computeTicket_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> graphicsReadyTicket_{ 0ull };

	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalUploadAllocations_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalUploadBytes_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalOverflowCreated_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalOverflowRetired_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalOverflowRejected_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalReadbackAllocations_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalReadbackBytes_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) mutable std::atomic<uint64_t> readbackHits_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) mutable std::atomic<uint64_t> readbackPendingMisses_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalGpuWaits_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalWaitTimeouts_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> totalWaitTimeNs_{ 0ull };
	alignas( kFrameSyncCacheLineBytes ) std::atomic<uint64_t> maxWaitTimeNs_{ 0ull };

	uint64_t totalFramesBegun_ = 0ull;
	uint64_t totalFramesEnded_ = 0ull;
	uint64_t peakFrameUploadBytes_ = 0ull;

	void recordWaitDuration( uint64_t waitNs ) noexcept {
		totalWaitTimeNs_.fetch_add( waitNs, std::memory_order_relaxed );
		uint64_t prevMax = maxWaitTimeNs_.load( std::memory_order_relaxed );
		while ( waitNs > prevMax &&
				!maxWaitTimeNs_.compare_exchange_weak( prevMax, waitNs, std::memory_order_relaxed,
													   std::memory_order_relaxed ) ) {
		}
	}

	void reclaimSlotOverflows( FrameSlot& slot ) noexcept {
		const uint32_t count = slot.overflowCount.exchange( 0u, std::memory_order_acq_rel );
		const uint32_t limit = std::min<uint32_t>( count, kFrameSyncMaxOverflowBuffers );
		uint64_t retired = 0ull;
		for ( uint32_t i = 0u; i < limit; ++i ) {
			if ( slot.overflowBuffers[i] != nil ) {
				slot.overflowBuffers[i] = nil;
				++retired;
			}
		}
		if ( retired > 0ull ) {
			totalOverflowRetired_.fetch_add( retired, std::memory_order_relaxed );
		}
	}

	// Event-driven kernel wait on any MTLSharedEvent timeline (zero CPU spin, zero ObjC block
	// or C++ heap allocation on macOS 12+ via waitUntilSignaledValue:timeoutMS:).
	[[nodiscard]] bool waitForEventValue( id<MTLSharedEvent> event, uint64_t targetValue, uint32_t timeoutMs,
										  bool& outWaited, uint64_t& outWaitNs ) noexcept {
		outWaited = false;
		outWaitNs = 0ull;
		if ( targetValue == 0ull || event == nil ) {
			return true;
		}
		if ( event.signaledValue >= targetValue ) {
			return true;
		}

		outWaited = true;
		totalGpuWaits_.fetch_add( 1ull, std::memory_order_relaxed );
		const uint64_t startNs = detail::frameSyncSteadyNowNs();

		if ( @available( macOS 12.0, * ) ) {
			const BOOL signaled =
				[event waitUntilSignaledValue:targetValue timeoutMS:static_cast<uint64_t>( timeoutMs )];
			outWaitNs = detail::frameSyncSteadyNowNs() - startNs;
			recordWaitDuration( outWaitNs );
			const uint64_t finalSig = event.signaledValue;
			return signaled == YES || finalSig >= targetValue;
		}

		const uint64_t deadlineNs = startNs + static_cast<uint64_t>( timeoutMs ) * 1000000ull;
		if ( eventListener_ != nil && waitBridge_ ) {
			std::shared_ptr<WaitBridge> bridge = waitBridge_;
			[event notifyListener:eventListener_
						  atValue:targetValue
							block:^( id<MTLSharedEvent> ev, uint64_t signaledVal ) {
							  (void)ev;
							  (void)signaledVal;
							  bridge->wakeEpoch.fetch_add( 1u, std::memory_order_seq_cst );
							  detail::frameSyncWakeAll( bridge->wakeEpoch, bridge->fallbackSem );
							}];

			for ( ;; ) {
				const uint32_t observedEpoch = waitBridge_->wakeEpoch.load( std::memory_order_seq_cst );
				if ( event.signaledValue >= targetValue ) {
					outWaitNs = detail::frameSyncSteadyNowNs() - startNs;
					recordWaitDuration( outWaitNs );
					return true;
				}
				const uint64_t nowNs = detail::frameSyncSteadyNowNs();
				if ( nowNs >= deadlineNs ) {
					outWaitNs = nowNs - startNs;
					recordWaitDuration( outWaitNs );
					return event.signaledValue >= targetValue;
				}
				const uint64_t remNs = deadlineNs - nowNs;
				detail::frameSyncWaitTimed( waitBridge_->wakeEpoch, observedEpoch, remNs,
											waitBridge_->fallbackSem );
			}
		}

		outWaitNs = detail::frameSyncSteadyNowNs() - startNs;
		recordWaitDuration( outWaitNs );
		return event.signaledValue >= targetValue;
	}

	[[nodiscard]] bool waitAllTimelines( uint32_t timeoutMs ) noexcept {
		const uint64_t startNs = detail::frameSyncSteadyNowNs();
		const uint64_t totalBudgetNs = static_cast<uint64_t>( timeoutMs ) * 1000000ull;

		auto remainingTimeoutMs = [&]() noexcept -> uint32_t {
			const uint64_t elapsedNs = detail::frameSyncSteadyNowNs() - startNs;
			if ( elapsedNs >= totalBudgetNs ) {
				return 1u;
			}
			const uint64_t remNs = totalBudgetNs - elapsedNs;
			return static_cast<uint32_t>( std::max<uint64_t>( 1ull, ( remNs + 999999ull ) / 1000000ull ) );
		};

		bool waited = false;
		uint64_t waitNs = 0ull;
		if ( lastSubmittedTicket_ > 0ull && sharedEvent_ != nil ) {
			if ( !waitForEventValue( sharedEvent_, lastSubmittedTicket_, remainingTimeoutMs(), waited,
									 waitNs ) ) {
				return false;
			}
		}
		const uint64_t compTarget = computeTicket_.load( std::memory_order_acquire );
		if ( compTarget > 0ull && computeEvent_ != nil ) {
			if ( !waitForEventValue( computeEvent_, compTarget, remainingTimeoutMs(), waited, waitNs ) ) {
				return false;
			}
		}
		const uint64_t gfxReadyTarget = graphicsReadyTicket_.load( std::memory_order_acquire );
		if ( gfxReadyTarget > 0ull && graphicsReadyEvent_ != nil ) {
			if ( !waitForEventValue( graphicsReadyEvent_, gfxReadyTarget, remainingTimeoutMs(), waited,
									 waitNs ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] FrameSyncAllocation allocateOverflowUpload( FrameSlot& slot, uint64_t bytes,
															  uint64_t effAlign ) noexcept {
		const uint32_t cap = cfg_.maxOverflowBuffersPerFrame;
		uint32_t ovIdx = slot.overflowCount.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( ovIdx >= cap ) {
				totalOverflowRejected_.fetch_add( 1u, std::memory_order_relaxed );
				return FrameSyncAllocation{};
			}
			if ( slot.overflowCount.compare_exchange_weak( ovIdx, ovIdx + 1u, std::memory_order_acq_rel,
														   std::memory_order_relaxed ) ) {
				break;
			}
		}

		const uint64_t allocLen = alignUpPowerOfTwo( bytes, effAlign );
		id<MTLBuffer> ovBuf = [device_ newBufferWithLength:static_cast<NSUInteger>( allocLen )
												   options:MTLResourceStorageModeShared];
		if ( ovBuf == nil || ovBuf.contents == nullptr ) {
			totalOverflowRejected_.fetch_add( 1u, std::memory_order_relaxed );
			return FrameSyncAllocation{};
		}

		slot.overflowBuffers[ovIdx] = ovBuf;
		totalOverflowCreated_.fetch_add( 1u, std::memory_order_relaxed );
		slot.frameUploadBytes.fetch_add( allocLen, std::memory_order_relaxed );
		slot.frameUploadAllocs.fetch_add( 1u, std::memory_order_relaxed );
		totalUploadAllocations_.fetch_add( 1u, std::memory_order_relaxed );
		totalUploadBytes_.fetch_add( allocLen, std::memory_order_relaxed );

		FrameSyncAllocation out{};
		out.cpuPtr = ovBuf.contents;
		out.offsetBytes = 0ull;
		out.sizeBytes = bytes;
		out.frameTicket = frameTicket_;
		out.slotIndex = activeSlotIndex_;
		out.flags = kFrameSyncFlagOverflow;
		out.buffer = ovBuf;
		return out;
	}

public:
	FrameSyncRing() noexcept = default;
	FrameSyncRing( const FrameSyncRing& ) = delete;
	FrameSyncRing& operator=( const FrameSyncRing& ) = delete;
	FrameSyncRing( FrameSyncRing&& ) = delete;
	FrameSyncRing& operator=( FrameSyncRing&& ) = delete;

	~FrameSyncRing() noexcept { shutdown(); }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrameSyncError>
	init( id<MTLDevice> device, const FrameSyncRingConfig& cfg = FrameSyncRingConfig{},
		  id<MTLCommandQueue> externalGraphicsQueue = nil ) {
		if ( device == nil ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::DeviceUnavailable );
		}
		if ( !cfg.isValid() ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::InvalidConfig );
		}
		if ( externalGraphicsQueue != nil && externalGraphicsQueue.device != device &&
			 ![externalGraphicsQueue.device isEqual:device] ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::InvalidConfig );
		}
		if ( initialized_ ) {
			shutdown();
		}

		cfg_ = cfg;
		device_ = device;

		graphicsQueue_ = ( externalGraphicsQueue != nil ) ? externalGraphicsQueue : [device_ newCommandQueue];
		if ( graphicsQueue_ == nil ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::QueueCreationFailed );
		}

		if ( cfg_.enableAsyncComputeQueue ) {
			asyncComputeQueue_ = [device_ newCommandQueue];
			if ( asyncComputeQueue_ == nil ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
					FrameSyncError::QueueCreationFailed );
			}
			asyncComputeQueue_.label = @"OrraMetal.FrameSync.AsyncCompute";
		}

		sharedEvent_ = [device_ newSharedEvent];
		computeEvent_ = [device_ newSharedEvent];
		graphicsReadyEvent_ = [device_ newSharedEvent];
		if ( sharedEvent_ == nil || computeEvent_ == nil || graphicsReadyEvent_ == nil ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::EventCreationFailed );
		}
		sharedEvent_.label = @"OrraMetal.FrameSync.Timeline";
		computeEvent_.label = @"OrraMetal.FrameSync.ComputeReady";
		graphicsReadyEvent_.label = @"OrraMetal.FrameSync.GraphicsReady";
		sharedEvent_.signaledValue = 0ull;
		computeEvent_.signaledValue = 0ull;
		graphicsReadyEvent_.signaledValue = 0ull;

		if ( @available( macOS 12.0, * ) ) {
			// macOS 12+ waits directly in-kernel via waitUntilSignaledValue:timeoutMS:.
		} else {
			dispatch_queue_attr_t attr =
				dispatch_queue_attr_make_with_qos_class( DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0 );
			listenerQueue_ = dispatch_queue_create( "com.orrametal.framesync.listener", attr );
			if ( listenerQueue_ == nullptr ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
					FrameSyncError::EventCreationFailed );
			}
			eventListener_ = [[MTLSharedEventListener alloc] initWithDispatchQueue:listenerQueue_];
			if ( eventListener_ == nil ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
					FrameSyncError::EventCreationFailed );
			}

			waitBridge_ = std::make_shared<WaitBridge>();
			waitBridge_->fallbackSem = dispatch_semaphore_create( 0 );
			if ( waitBridge_->fallbackSem == nullptr ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
					FrameSyncError::EventCreationFailed );
			}
		}

		for ( uint32_t i = 0u; i < cfg_.maxFramesInFlight; ++i ) {
			FrameSlot& slot = slots_[i];
			slot.uploadBuffer =
				[device_ newBufferWithLength:static_cast<NSUInteger>( cfg_.uploadArenaBytesPerFrame )
									 options:MTLResourceStorageModeShared];
			slot.readbackBuffer =
				[device_ newBufferWithLength:static_cast<NSUInteger>( cfg_.readbackArenaBytesPerFrame )
									 options:MTLResourceStorageModeShared];
			if ( slot.uploadBuffer == nil || slot.uploadBuffer.contents == nullptr ||
				 slot.readbackBuffer == nil || slot.readbackBuffer.contents == nullptr ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
					FrameSyncError::BufferAllocationFailed );
			}
			slot.uploadBuffer.label = [NSString stringWithFormat:@"OrraMetal.FrameSync.Upload[%u]", i];
			slot.readbackBuffer.label = [NSString stringWithFormat:@"OrraMetal.FrameSync.Readback[%u]", i];
			slot.uploadCpuBase = slot.uploadBuffer.contents;
			slot.readbackCpuBase = slot.readbackBuffer.contents;
			slot.uploadBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.readbackBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.overflowCount.store( 0u, std::memory_order_relaxed );
			slot.frameUploadBytes.store( 0ull, std::memory_order_relaxed );
			slot.frameUploadAllocs.store( 0ull, std::memory_order_relaxed );
			slot.frameReadbackAllocs.store( 0ull, std::memory_order_relaxed );
			slot.activeTicket = 0ull;
			slot.lastSubmittedTicket = 0ull;
			slot.submittedReadbackBytes = 0ull;
		}

		frameTicket_ = 0ull;
		lastSubmittedTicket_ = 0ull;
		activeSlotIndex_ = kFrameSyncInvalidSlot;
		frameActive_ = false;
		computeTicket_.store( 0ull, std::memory_order_relaxed );
		graphicsReadyTicket_.store( 0ull, std::memory_order_relaxed );
		totalUploadAllocations_.store( 0ull, std::memory_order_relaxed );
		totalUploadBytes_.store( 0ull, std::memory_order_relaxed );
		totalOverflowCreated_.store( 0ull, std::memory_order_relaxed );
		totalOverflowRetired_.store( 0ull, std::memory_order_relaxed );
		totalOverflowRejected_.store( 0ull, std::memory_order_relaxed );
		totalReadbackAllocations_.store( 0ull, std::memory_order_relaxed );
		totalReadbackBytes_.store( 0ull, std::memory_order_relaxed );
		readbackHits_.store( 0ull, std::memory_order_relaxed );
		readbackPendingMisses_.store( 0ull, std::memory_order_relaxed );
		totalGpuWaits_.store( 0ull, std::memory_order_relaxed );
		totalWaitTimeouts_.store( 0ull, std::memory_order_relaxed );
		totalWaitTimeNs_.store( 0ull, std::memory_order_relaxed );
		maxWaitTimeNs_.store( 0ull, std::memory_order_relaxed );
		totalFramesBegun_ = 0ull;
		totalFramesEnded_ = 0ull;
		peakFrameUploadBytes_ = 0ull;
		initialized_ = true;

		return engine::fx::Result<engine::fx::Unit, FrameSyncError>::success( engine::fx::Unit{} );
	}

	void shutdown() noexcept {
		if ( initialized_ ) {
			(void)waitAllTimelines( cfg_.waitTimeoutMs );
		}
		for ( uint32_t i = 0u; i < kFrameSyncMaxSlots; ++i ) {
			FrameSlot& slot = slots_[i];
			reclaimSlotOverflows( slot );
			slot.uploadBuffer = nil;
			slot.uploadCpuBase = nullptr;
			slot.readbackBuffer = nil;
			slot.readbackCpuBase = nullptr;
			slot.uploadBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.readbackBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.activeTicket = 0ull;
			slot.lastSubmittedTicket = 0ull;
			slot.submittedReadbackBytes = 0ull;
		}
		eventListener_ = nil;
		listenerQueue_ = nullptr;
		waitBridge_.reset();
		sharedEvent_ = nil;
		computeEvent_ = nil;
		graphicsReadyEvent_ = nil;
		asyncComputeQueue_ = nil;
		graphicsQueue_ = nil;
		device_ = nil;
		frameTicket_ = 0ull;
		lastSubmittedTicket_ = 0ull;
		computeTicket_.store( 0ull, std::memory_order_relaxed );
		graphicsReadyTicket_.store( 0ull, std::memory_order_relaxed );
		frameActive_ = false;
		activeSlotIndex_ = kFrameSyncInvalidSlot;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool isFrameActive() const noexcept { return frameActive_; }
	[[nodiscard]] const FrameSyncRingConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] id<MTLDevice> device() const noexcept { return device_; }
	[[nodiscard]] id<MTLCommandQueue> graphicsQueue() const noexcept { return graphicsQueue_; }
	[[nodiscard]] id<MTLCommandQueue> asyncComputeQueue() const noexcept { return asyncComputeQueue_; }
	[[nodiscard]] id<MTLCommandQueue> effectiveComputeQueue() const noexcept {
		return asyncComputeQueue_ != nil ? asyncComputeQueue_ : graphicsQueue_;
	}
	[[nodiscard]] id<MTLSharedEvent> sharedEvent() const noexcept { return sharedEvent_; }
	[[nodiscard]] id<MTLSharedEvent> computeEvent() const noexcept { return computeEvent_; }
	[[nodiscard]] id<MTLSharedEvent> graphicsReadyEvent() const noexcept { return graphicsReadyEvent_; }

	[[nodiscard]] id<MTLCommandBuffer> newGraphicsCommandBuffer() const noexcept {
		return graphicsQueue_ != nil ? [graphicsQueue_ commandBuffer] : nil;
	}

	[[nodiscard]] id<MTLCommandBuffer> newAsyncComputeCommandBuffer() const noexcept {
		id<MTLCommandQueue> q = effectiveComputeQueue();
		return q != nil ? [q commandBuffer] : nil;
	}

	[[nodiscard]] uint64_t currentFrameTicket() const noexcept { return frameTicket_; }
	[[nodiscard]] uint64_t lastSubmittedTicket() const noexcept { return lastSubmittedTicket_; }
	[[nodiscard]] uint32_t activeSlotIndex() const noexcept { return activeSlotIndex_; }

	[[nodiscard]] uint64_t completedTicket() const noexcept {
		return sharedEvent_ != nil ? sharedEvent_.signaledValue : 0ull;
	}

	[[nodiscard]] id<MTLBuffer> activeUploadBuffer() const noexcept {
		if ( !initialized_ || !frameActive_ || activeSlotIndex_ >= cfg_.maxFramesInFlight ) {
			return nil;
		}
		return slots_[activeSlotIndex_].uploadBuffer;
	}

	[[nodiscard]] id<MTLBuffer> activeReadbackBuffer() const noexcept {
		if ( !initialized_ || !frameActive_ || activeSlotIndex_ >= cfg_.maxFramesInFlight ) {
			return nil;
		}
		return slots_[activeSlotIndex_].readbackBuffer;
	}

	[[nodiscard]] id<MTLBuffer> uploadBufferForSlot( uint32_t slotIndex ) const noexcept {
		if ( !initialized_ || slotIndex >= cfg_.maxFramesInFlight ) {
			return nil;
		}
		return slots_[slotIndex].uploadBuffer;
	}

	[[nodiscard]] id<MTLBuffer> readbackBufferForSlot( uint32_t slotIndex ) const noexcept {
		if ( !initialized_ || slotIndex >= cfg_.maxFramesInFlight ) {
			return nil;
		}
		return slots_[slotIndex].readbackBuffer;
	}

	// Advances the monotonic 64-bit timeline, waits via MTLSharedEvent ONLY if the target ring
	// slot's prior graphics submission has not completed, reclaims retired overflow buffers, and
	// resets the slot's lock-free upload & readback bump cursors to 0.
	// Contract: async-compute passes reading a slot's arenas must either be ordered before that
	// frame's graphics command buffer via waitComputeOnGraphics() or drained before slot reuse.
	[[nodiscard]] engine::fx::Result<FrameContext, FrameSyncError> beginFrame() noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<FrameContext, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		if ( frameActive_ ) {
			return engine::fx::Result<FrameContext, FrameSyncError>::failure(
				FrameSyncError::FrameAlreadyActive );
		}

		const uint64_t nextTicket = frameTicket_ + 1ull;
		const uint32_t slotIdx = frameSlotForTicket( nextTicket, cfg_.maxFramesInFlight );
		FrameSlot& slot = slots_[slotIdx];

		bool waited = false;
		uint64_t waitNs = 0ull;
		if ( slot.lastSubmittedTicket > 0ull ) {
			if ( !waitForEventValue( sharedEvent_, slot.lastSubmittedTicket, cfg_.waitTimeoutMs, waited,
									 waitNs ) ) {
				totalWaitTimeouts_.fetch_add( 1ull, std::memory_order_relaxed );
				return engine::fx::Result<FrameContext, FrameSyncError>::failure(
					FrameSyncError::WaitTimedOut );
			}
		}

		reclaimSlotOverflows( slot );

		slot.uploadBumpOffset.store( 0ull, std::memory_order_relaxed );
		slot.readbackBumpOffset.store( 0ull, std::memory_order_relaxed );
		slot.frameUploadBytes.store( 0ull, std::memory_order_relaxed );
		slot.frameUploadAllocs.store( 0ull, std::memory_order_relaxed );
		slot.frameReadbackAllocs.store( 0ull, std::memory_order_relaxed );
		slot.activeTicket = nextTicket;

		frameTicket_ = nextTicket;
		activeSlotIndex_ = slotIdx;
		frameActive_ = true;
		++totalFramesBegun_;

		FrameContext ctx{};
		ctx.frameTicket = frameTicket_;
		ctx.slotIndex = slotIdx;
		ctx.maxFramesInFlight = cfg_.maxFramesInFlight;
		ctx.completedTicket = completedTicket();
		ctx.waitDurationNs = waitNs;
		ctx.waitedForGpu = waited;
		return engine::fx::Result<FrameContext, FrameSyncError>::success( ctx );
	}

	// Rolls back an active uncommitted frame (e.g. on pre-commit compile or command-buffer failure)
	// without advancing the GPU timeline, reclaiming active-slot overflows and resetting bump cursors.
	void abortFrame() noexcept {
		if ( !initialized_ || !frameActive_ ) {
			return;
		}
		if ( activeSlotIndex_ < cfg_.maxFramesInFlight ) {
			FrameSlot& slot = slots_[activeSlotIndex_];
			reclaimSlotOverflows( slot );
			slot.uploadBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.readbackBumpOffset.store( 0ull, std::memory_order_relaxed );
			slot.frameUploadBytes.store( 0ull, std::memory_order_relaxed );
			slot.frameUploadAllocs.store( 0ull, std::memory_order_relaxed );
			slot.frameReadbackAllocs.store( 0ull, std::memory_order_relaxed );
			slot.activeTicket = 0ull;
		}
		if ( frameTicket_ > lastSubmittedTicket_ ) {
			--frameTicket_;
		}
		activeSlotIndex_ = kFrameSyncInvalidSlot;
		frameActive_ = false;
	}

	// Encodes the monotonic timeline signal on graphicsCmd (must be called before [graphicsCmd commit]).
	[[nodiscard]] engine::fx::Result<uint64_t, FrameSyncError>
	endFrame( id<MTLCommandBuffer> graphicsCmd ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		if ( !frameActive_ || activeSlotIndex_ >= cfg_.maxFramesInFlight ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NoActiveFrame );
		}
		if ( graphicsCmd == nil ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure(
				FrameSyncError::InvalidCommandBuffer );
		}

		FrameSlot& slot = slots_[activeSlotIndex_];
		const uint64_t ticket = frameTicket_;
		[graphicsCmd encodeSignalEvent:sharedEvent_ value:ticket];

		const uint64_t frameBytes = slot.frameUploadBytes.load( std::memory_order_acquire );
		peakFrameUploadBytes_ = std::max( peakFrameUploadBytes_, frameBytes );

		slot.submittedReadbackBytes = slot.readbackBumpOffset.load( std::memory_order_acquire );
		slot.lastSubmittedTicket = ticket;

		lastSubmittedTicket_ = ticket;
		++totalFramesEnded_;
		frameActive_ = false;
		return engine::fx::Result<uint64_t, FrameSyncError>::success( ticket );
	}

	// Encodes a monotonic compute-completion event on computeCmd for downstream graphics overlap.
	// Contract: command buffers must be committed in monotonic ticket order on the compute queue.
	[[nodiscard]] engine::fx::Result<uint64_t, FrameSyncError>
	signalComputeReady( id<MTLCommandBuffer> computeCmd ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		if ( computeCmd == nil ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure(
				FrameSyncError::InvalidCommandBuffer );
		}
		const uint64_t ticket = computeTicket_.fetch_add( 1ull, std::memory_order_acq_rel ) + 1ull;
		[computeCmd encodeSignalEvent:computeEvent_ value:ticket];
		return engine::fx::Result<uint64_t, FrameSyncError>::success( ticket );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrameSyncError>
	waitComputeOnGraphics( id<MTLCommandBuffer> graphicsCmd, uint64_t computeTicket ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::NotInitialized );
		}
		if ( graphicsCmd == nil ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::InvalidCommandBuffer );
		}
		if ( computeTicket > 0ull ) {
			[graphicsCmd encodeWaitForEvent:computeEvent_ value:computeTicket];
		}
		return engine::fx::Result<engine::fx::Unit, FrameSyncError>::success( engine::fx::Unit{} );
	}

	// Encodes a monotonic graphics-completion event on graphicsCmd for downstream async-compute reuse.
	// Contract: command buffers must be committed in monotonic ticket order on the graphics queue.
	[[nodiscard]] engine::fx::Result<uint64_t, FrameSyncError>
	signalGraphicsReady( id<MTLCommandBuffer> graphicsCmd ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		if ( graphicsCmd == nil ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure(
				FrameSyncError::InvalidCommandBuffer );
		}
		const uint64_t ticket = graphicsReadyTicket_.fetch_add( 1ull, std::memory_order_acq_rel ) + 1ull;
		[graphicsCmd encodeSignalEvent:graphicsReadyEvent_ value:ticket];
		return engine::fx::Result<uint64_t, FrameSyncError>::success( ticket );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FrameSyncError>
	waitGraphicsOnCompute( id<MTLCommandBuffer> computeCmd, uint64_t graphicsTicket ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::NotInitialized );
		}
		if ( computeCmd == nil ) {
			return engine::fx::Result<engine::fx::Unit, FrameSyncError>::failure(
				FrameSyncError::InvalidCommandBuffer );
		}
		if ( graphicsTicket > 0ull ) {
			[computeCmd encodeWaitForEvent:graphicsReadyEvent_ value:graphicsTicket];
		}
		return engine::fx::Result<engine::fx::Unit, FrameSyncError>::success( engine::fx::Unit{} );
	}

	// Lock-free CAS linear bump UMA upload allocation (safe across all concurrent CPU threads).
	// Falls back to bounded per-frame overflow buffers when a request does not fit remaining capacity,
	// without advancing or poisoning the primary arena bump cursor.
	[[nodiscard]] FrameSyncAllocation allocateUpload( uint64_t bytes, uint64_t alignment = 0ull ) noexcept {
		if ( !initialized_ || !frameActive_ || activeSlotIndex_ >= cfg_.maxFramesInFlight || bytes == 0ull ||
			 bytes > kMaxSingleAllocationBytes ) {
			return FrameSyncAllocation{};
		}
		const uint64_t baseAlign = static_cast<uint64_t>( cfg_.uploadAlignmentBytes );
		uint64_t effAlign = baseAlign;
		if ( alignment != 0ull ) {
			if ( !std::has_single_bit( alignment ) || alignment > 4096ull ) {
				return FrameSyncAllocation{};
			}
			effAlign = std::max<uint64_t>( alignment, baseAlign );
		}

		FrameSlot& slot = slots_[activeSlotIndex_];
		const uint64_t capacity = cfg_.uploadArenaBytesPerFrame;
		const uint64_t alignedSize = alignUpPowerOfTwo( bytes, baseAlign );

		if ( alignedSize > capacity ) {
			return allocateOverflowUpload( slot, bytes, effAlign );
		}

		uint64_t offset = 0ull;
		uint64_t reservedBytes = 0ull;
		uint64_t cur = slot.uploadBumpOffset.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( cur > capacity ) {
				return allocateOverflowUpload( slot, bytes, effAlign );
			}
			const uint64_t alignedOff = alignUpPowerOfTwo( cur, effAlign );
			if ( alignedOff < cur || alignedOff > capacity || bytes > capacity - alignedOff ) {
				return allocateOverflowUpload( slot, bytes, effAlign );
			}
			const uint64_t nextOff = alignUpPowerOfTwo( alignedOff + bytes, baseAlign );
			if ( nextOff < alignedOff || nextOff > capacity ) {
				return allocateOverflowUpload( slot, bytes, effAlign );
			}
			if ( slot.uploadBumpOffset.compare_exchange_weak( cur, nextOff, std::memory_order_relaxed,
															  std::memory_order_relaxed ) ) {
				offset = alignedOff;
				reservedBytes = nextOff - cur;
				break;
			}
		}

		slot.frameUploadBytes.fetch_add( reservedBytes, std::memory_order_relaxed );
		slot.frameUploadAllocs.fetch_add( 1u, std::memory_order_relaxed );
		totalUploadAllocations_.fetch_add( 1u, std::memory_order_relaxed );
		totalUploadBytes_.fetch_add( reservedBytes, std::memory_order_relaxed );

		FrameSyncAllocation out{};
		out.cpuPtr = static_cast<uint8_t*>( slot.uploadCpuBase ) + offset;
		out.offsetBytes = offset;
		out.sizeBytes = bytes;
		out.frameTicket = frameTicket_;
		out.slotIndex = activeSlotIndex_;
		out.flags = kFrameSyncFlagNone;
		out.buffer = slot.uploadBuffer;
		return out;
	}

	template <class T>
		requires std::is_trivially_copyable_v<T>
	[[nodiscard]] FrameSyncAllocation uploadPOD( const T& value, uint64_t alignment = 0ull ) noexcept {
		FrameSyncAllocation alloc = allocateUpload( sizeof( T ), alignment );
		if ( alloc.valid() ) {
			std::memcpy( alloc.cpuPtr, &value, sizeof( T ) );
		}
		return alloc;
	}

	// Lock-free CAS bump allocation inside the active frame slot's GPU->CPU readback ring.
	// Failed or oversized requests never advance readbackBumpOffset or inflate submittedReadbackBytes.
	[[nodiscard]] FrameSyncAllocation allocateReadback( uint64_t bytes, uint64_t alignment = 0ull ) noexcept {
		if ( !initialized_ || !frameActive_ || activeSlotIndex_ >= cfg_.maxFramesInFlight || bytes == 0ull ||
			 bytes > cfg_.readbackArenaBytesPerFrame ) {
			return FrameSyncAllocation{};
		}
		const uint64_t baseAlign = static_cast<uint64_t>( cfg_.uploadAlignmentBytes );
		uint64_t effAlign = baseAlign;
		if ( alignment != 0ull ) {
			if ( !std::has_single_bit( alignment ) || alignment > 4096ull ) {
				return FrameSyncAllocation{};
			}
			effAlign = std::max<uint64_t>( alignment, baseAlign );
		}

		FrameSlot& slot = slots_[activeSlotIndex_];
		const uint64_t capacity = cfg_.readbackArenaBytesPerFrame;
		const uint64_t alignedSize = alignUpPowerOfTwo( bytes, baseAlign );
		if ( alignedSize > capacity ) {
			return FrameSyncAllocation{};
		}

		uint64_t offset = 0ull;
		uint64_t reservedBytes = 0ull;
		uint64_t cur = slot.readbackBumpOffset.load( std::memory_order_relaxed );
		for ( ;; ) {
			if ( cur > capacity ) {
				return FrameSyncAllocation{};
			}
			const uint64_t alignedOff = alignUpPowerOfTwo( cur, effAlign );
			if ( alignedOff < cur || alignedOff > capacity || bytes > capacity - alignedOff ) {
				return FrameSyncAllocation{};
			}
			const uint64_t nextOff = alignUpPowerOfTwo( alignedOff + bytes, baseAlign );
			if ( nextOff < alignedOff || nextOff > capacity ) {
				return FrameSyncAllocation{};
			}
			if ( slot.readbackBumpOffset.compare_exchange_weak( cur, nextOff, std::memory_order_relaxed,
																std::memory_order_relaxed ) ) {
				offset = alignedOff;
				reservedBytes = nextOff - cur;
				break;
			}
		}

		slot.frameReadbackAllocs.fetch_add( 1u, std::memory_order_relaxed );
		totalReadbackAllocations_.fetch_add( 1u, std::memory_order_relaxed );
		totalReadbackBytes_.fetch_add( reservedBytes, std::memory_order_relaxed );

		FrameSyncAllocation out{};
		out.cpuPtr = static_cast<uint8_t*>( slot.readbackCpuBase ) + offset;
		out.offsetBytes = offset;
		out.sizeBytes = bytes;
		out.frameTicket = frameTicket_;
		out.slotIndex = activeSlotIndex_;
		out.flags = kFrameSyncFlagReadback;
		out.buffer = slot.readbackBuffer;
		return out;
	}

	// Non-blocking zero-stall readback query for a specific ring slot.
	[[nodiscard]] CompletedReadback tryReadCompletedReadback( uint32_t slotIndex ) const noexcept {
		if ( !initialized_ || slotIndex >= cfg_.maxFramesInFlight ) {
			return CompletedReadback{};
		}
		if ( frameActive_ && slotIndex == activeSlotIndex_ ) {
			readbackPendingMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return CompletedReadback{};
		}
		const FrameSlot& slot = slots_[slotIndex];
		if ( slot.lastSubmittedTicket == 0ull || completedTicket() < slot.lastSubmittedTicket ) {
			readbackPendingMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return CompletedReadback{};
		}
		readbackHits_.fetch_add( 1u, std::memory_order_relaxed );
		return CompletedReadback{
			slot.readbackCpuBase,
			slot.submittedReadbackBytes,
			cfg_.readbackArenaBytesPerFrame,
			slot.lastSubmittedTicket,
			slotIndex,
		};
	}

	// Non-blocking zero-stall query returning the exact readback ring view for a specific ticket.
	[[nodiscard]] CompletedReadback tryReadCompletedReadbackForTicket( uint64_t ticket ) const noexcept {
		if ( !initialized_ || ticket == 0ull ) {
			return CompletedReadback{};
		}
		const uint32_t slotIdx = frameSlotForTicket( ticket, cfg_.maxFramesInFlight );
		if ( slotIdx >= cfg_.maxFramesInFlight || ( frameActive_ && slotIdx == activeSlotIndex_ ) ) {
			readbackPendingMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return CompletedReadback{};
		}
		const FrameSlot& slot = slots_[slotIdx];
		if ( slot.lastSubmittedTicket != ticket || completedTicket() < ticket ) {
			readbackPendingMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return CompletedReadback{};
		}
		readbackHits_.fetch_add( 1u, std::memory_order_relaxed );
		return CompletedReadback{
			slot.readbackCpuBase, slot.submittedReadbackBytes, cfg_.readbackArenaBytesPerFrame, ticket, slotIdx,
		};
	}

	// Non-blocking zero-stall query returning the most recent GPU-completed readback slot.
	[[nodiscard]] CompletedReadback tryReadLatestCompletedReadback() const noexcept {
		if ( !initialized_ ) {
			return CompletedReadback{};
		}
		const uint64_t done = completedTicket();
		uint64_t bestTicket = 0ull;
		uint32_t bestSlot = kFrameSyncInvalidSlot;
		for ( uint32_t i = 0u; i < cfg_.maxFramesInFlight; ++i ) {
			if ( frameActive_ && i == activeSlotIndex_ ) {
				continue;
			}
			const uint64_t t = slots_[i].lastSubmittedTicket;
			if ( t > bestTicket && t <= done ) {
				bestTicket = t;
				bestSlot = i;
			}
		}
		if ( bestSlot == kFrameSyncInvalidSlot ) {
			readbackPendingMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return CompletedReadback{};
		}
		readbackHits_.fetch_add( 1u, std::memory_order_relaxed );
		return CompletedReadback{
			slots_[bestSlot].readbackCpuBase,
			slots_[bestSlot].submittedReadbackBytes,
			cfg_.readbackArenaBytesPerFrame,
			bestTicket,
			bestSlot,
		};
	}

	// Event-driven kernel wait for a specific timeline ticket (zero CPU spin).
	[[nodiscard]] engine::fx::Result<uint64_t, FrameSyncError>
	waitForTicket( uint64_t targetTicket, uint32_t timeoutMsOverride = 0u ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		if ( targetTicket == 0ull ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::success( completedTicket() );
		}
		const uint32_t timeoutMs = timeoutMsOverride > 0u ? timeoutMsOverride : cfg_.waitTimeoutMs;
		bool waited = false;
		uint64_t waitNs = 0ull;
		if ( !waitForEventValue( sharedEvent_, targetTicket, timeoutMs, waited, waitNs ) ) {
			totalWaitTimeouts_.fetch_add( 1ull, std::memory_order_relaxed );
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::WaitTimedOut );
		}
		return engine::fx::Result<uint64_t, FrameSyncError>::success( completedTicket() );
	}

	// Deterministic capture / shutdown barrier waiting on all signaled timelines
	// (sharedEvent_, computeEvent_, and graphicsReadyEvent_).
	[[nodiscard]] engine::fx::Result<uint64_t, FrameSyncError>
	drainAll( uint32_t timeoutMsOverride = 0u ) noexcept {
		if ( !initialized_ ) {
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::NotInitialized );
		}
		const uint32_t timeoutMs = timeoutMsOverride > 0u ? timeoutMsOverride : cfg_.waitTimeoutMs;
		if ( !waitAllTimelines( timeoutMs ) ) {
			totalWaitTimeouts_.fetch_add( 1ull, std::memory_order_relaxed );
			return engine::fx::Result<uint64_t, FrameSyncError>::failure( FrameSyncError::WaitTimedOut );
		}
		for ( uint32_t i = 0u; i < cfg_.maxFramesInFlight; ++i ) {
			if ( !frameActive_ || i != activeSlotIndex_ ) {
				reclaimSlotOverflows( slots_[i] );
			}
		}
		return engine::fx::Result<uint64_t, FrameSyncError>::success( completedTicket() );
	}

	[[nodiscard]] FrameSyncStats stats() const noexcept {
		FrameSyncStats s{};
		const uint64_t done = completedTicket();
		const uint64_t ovCreated = totalOverflowCreated_.load( std::memory_order_relaxed );
		const uint64_t ovRetired = totalOverflowRetired_.load( std::memory_order_relaxed );
		s.currentFrameTicket = frameTicket_;
		s.lastSubmittedTicket = lastSubmittedTicket_;
		s.completedFrameTicket = done;
		s.currentComputeTicket = computeTicket_.load( std::memory_order_relaxed );
		s.currentGraphicsReadyTicket = graphicsReadyTicket_.load( std::memory_order_relaxed );
		s.totalFramesBegun = totalFramesBegun_;
		s.totalFramesEnded = totalFramesEnded_;
		s.totalGpuWaits = totalGpuWaits_.load( std::memory_order_relaxed );
		s.totalWaitTimeouts = totalWaitTimeouts_.load( std::memory_order_relaxed );
		s.totalWaitTimeNs = totalWaitTimeNs_.load( std::memory_order_relaxed );
		s.maxWaitTimeNs = maxWaitTimeNs_.load( std::memory_order_relaxed );
		s.totalUploadAllocations = totalUploadAllocations_.load( std::memory_order_relaxed );
		s.totalUploadBytes = totalUploadBytes_.load( std::memory_order_relaxed );
		s.peakFrameUploadBytes = peakFrameUploadBytes_;
		s.overflowCount = ovCreated;
		s.overflowRetiredCount = ovRetired;
		s.overflowRejectedCount = totalOverflowRejected_.load( std::memory_order_relaxed );
		s.totalReadbackAllocations = totalReadbackAllocations_.load( std::memory_order_relaxed );
		s.totalReadbackBytes = totalReadbackBytes_.load( std::memory_order_relaxed );
		s.readbackHits = readbackHits_.load( std::memory_order_relaxed );
		s.readbackPendingMisses = readbackPendingMisses_.load( std::memory_order_relaxed );
		s.activeSlotIndex = activeSlotIndex_;
		s.maxFramesInFlight = cfg_.maxFramesInFlight;
		s.inFlightCount =
			lastSubmittedTicket_ > done ? static_cast<uint32_t>( lastSubmittedTicket_ - done ) : 0u;
		s.activeOverflowBuffers = ovCreated > ovRetired ? static_cast<uint32_t>( ovCreated - ovRetired ) : 0u;
		return s;
	}
};

#endif // __OBJC__

} // namespace engine::render
