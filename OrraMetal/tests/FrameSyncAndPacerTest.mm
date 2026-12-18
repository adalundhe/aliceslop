// Live Apple M5 Max CPU + Metal GPU + 18-Core Concurrency Verification Suite for:
//   - OrraMetal/Engine/Render/FrameSyncRing.{h,hpp}
//   - OrraMetal/Engine/Render/FramePacer.hpp
//   - OrraMetal/Engine/Config/Render/frame_sync_ring_config.json
//   - OrraMetal/Engine/Config/Render/frame_pacer_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/FrameSyncRing.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = size == 0u ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	uint64_t startCount = 0u;
	bool prevTracking = false;

	ScopedZeroAllocProbe() noexcept : startCount( gAllocCount ), prevTracking( gTrackAllocs ) {
		gTrackAllocs = true;
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs = prevTracking; }
	[[nodiscard]] uint64_t allocations() const noexcept { return gAllocCount - startCount; }
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

struct SliceMeta {
	uint32_t offsetBytes = 0u;
	uint32_t wordCount = 0u;
	uint32_t frameIndex = 0u;
	uint32_t taskIndex = 0u;
};
static_assert( sizeof( SliceMeta ) == 16 );

struct SliceDigest {
	uint32_t fnvHash = 0u;
	uint32_t sumWords = 0u;
	uint32_t xorWords = 0u;
	uint32_t wordCount = 0u;
};
static_assert( sizeof( SliceDigest ) == 16 );

struct HandoffParams {
	uint32_t frameSeed = 0u;
	uint32_t totalWords = 0u;
	uint32_t wordsPerChunk = 0u;
	uint32_t chunkCount = 0u;
};
static_assert( sizeof( HandoffParams ) == 16 );

struct ChunkVerifyResult {
	uint32_t matchCount = 0u;
	uint32_t mismatchCount = 0u;
	uint32_t foldedHash = 0u;
	uint32_t chunkIndex = 0u;
};
static_assert( sizeof( ChunkVerifyResult ) == 16 );

inline uint32_t patternWord( uint32_t frameSeed, uint32_t index ) noexcept {
	return ( frameSeed * 2654435761u ) ^ ( index * 2246822519u ) ^ 0xA5A55A5Au;
}

id<MTLComputePipelineState> compileInlineKernel( id<MTLDevice> device, const char* source,
												 const char* entryPoint ) {
	NSError* err = nil;
	NSString* src = [NSString stringWithUTF8String:source];
	id<MTLLibrary> lib = [device newLibraryWithSource:src options:nil error:&err];
	if ( lib == nil ) {
		std::cerr << "[FAIL] Metal shader compile error: "
				  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
		++gFailures;
		return nil;
	}
	id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:entryPoint]];
	if ( fn == nil ) {
		std::cerr << "[FAIL] Metal function missing: " << entryPoint << "\n";
		++gFailures;
		return nil;
	}
	id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
	if ( pso == nil ) {
		std::cerr << "[FAIL] Metal PSO compile error: "
				  << ( err ? err.localizedDescription.UTF8String : "unknown" ) << "\n";
		++gFailures;
		return nil;
	}
	return pso;
}

// ----------------------------------------------------------------------------
// 1. Strict Mirrored Config Schemas + Positive & Negative Override Validation
// ----------------------------------------------------------------------------
void testMirroredConfigs() {
	using namespace engine::core;
	using namespace engine::render;

	ConfigRegistry reg;

	// FrameSyncRing default mirrored config
	auto syncRes = FrameSyncRingConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( syncRes ) );
	if ( syncRes ) {
		const FrameSyncRingConfig& cfg = *syncRes.value();
		CHECK( cfg.isValid() );
		CHECK( cfg.maxFramesInFlight == 3u );
		CHECK( cfg.uploadArenaBytesPerFrame == 4194304ull );
		CHECK( cfg.uploadAlignmentBytes == 256u );
		CHECK( cfg.maxOverflowBuffersPerFrame == 8u );
		CHECK( cfg.readbackArenaBytesPerFrame == 262144ull );
		CHECK( cfg.waitTimeoutMs == 5000u );
		CHECK( cfg.enableAsyncComputeQueue == true );
	}

	// Positive override on FrameSyncRing
	reg.setEngineOverrideJson( "Render/FrameSyncRing",
							   R"({"max_frames_in_flight": 4, "upload_alignment_bytes": 512})" );
	auto syncReload = reg.reloadIfModified( "Engine/Render/FrameSyncRing" );
	CHECK( static_cast<bool>( syncReload ) );
	if ( syncReload ) {
		CHECK( syncReload.value() == ReloadStatus::Reloaded );
		const auto& cfg = reg.get<FrameSyncRingConfig>();
		CHECK( cfg.maxFramesInFlight == 4u );
		CHECK( cfg.uploadAlignmentBytes == 512u );
		CHECK( cfg.uploadArenaBytesPerFrame == 4194304ull );
	}

	// Negative invalid overrides on FrameSyncRing (previous valid generation must stay intact)
	const std::pair<const char*, ConfigErrorCode> badSyncPatches[] = {
		{ R"({"max_frames_in_flight": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"max_frames_in_flight": 9})", ConfigErrorCode::RangeViolation },
		{ R"({"upload_alignment_bytes": 192})", ConfigErrorCode::RangeViolation },
		{ R"({"upload_arena_bytes_per_frame": 1024})", ConfigErrorCode::RangeViolation },
		{ R"({"max_overflow_buffers_per_frame": 65})", ConfigErrorCode::RangeViolation },
		{ R"({"wait_timeout_ms": 5})", ConfigErrorCode::RangeViolation },
		{ R"({"enable_async_compute_queue": "yes"})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"typo_field": 1})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badSyncPatches ) {
		reg.setEngineOverrideJson( "Render/FrameSyncRing", patch );
		auto bad = reg.reloadIfModified( "Engine/Render/FrameSyncRing" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<FrameSyncRingConfig>().maxFramesInFlight == 4u );
	}

	// FramePacer default mirrored config
	auto pacerRes = FramePacerConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( pacerRes ) );
	if ( pacerRes ) {
		const FramePacerConfig& cfg = *pacerRes.value();
		CHECK( cfg.isValid() );
		CHECK( cfg.mode == FramePacerMode::FixedLock );
		CHECK_NEAR( cfg.targetFps, 60.0, 1e-9 );
		CHECK_NEAR( cfg.minFps, 30.0, 1e-9 );
		CHECK_NEAR( cfg.maxFps, 120.0, 1e-9 );
		CHECK_NEAR( cfg.maxDtSec, 0.05, 1e-9 );
		CHECK_NEAR( cfg.spinTailUs, 150.0, 1e-9 );
		CHECK( cfg.enableVsyncPhaseLock == true );
		CHECK_NEAR( cfg.captureFps, 60.0, 1e-9 );
		CHECK( cfg.frameHistoryWindow == 120u );
	}

	// Positive overrides exercising all 4 FramePacer modes
	const std::pair<const char*, FramePacerMode> validModes[] = {
		{ R"({"mode": "Unlocked"})", FramePacerMode::Unlocked },
		{ R"({"mode": "ProMotionAdaptive", "min_fps": 24.0, "max_fps": 120.0})",
		  FramePacerMode::ProMotionAdaptive },
		{ R"({"mode": "DeterministicCapture", "capture_fps": 60.0})", FramePacerMode::DeterministicCapture },
		{ R"({"mode": "FixedLock", "target_fps": 120.0})", FramePacerMode::FixedLock },
	};
	for ( const auto& [patch, expectedMode] : validModes ) {
		reg.setEngineOverrideJson( "Render/FramePacer", patch );
		auto ok = reg.reloadIfModified( "Engine/Render/FramePacer" );
		CHECK( static_cast<bool>( ok ) );
		if ( ok ) {
			CHECK( reg.get<FramePacerConfig>().mode == expectedMode );
		}
	}

	// Negative invalid overrides on FramePacer
	const std::pair<const char*, ConfigErrorCode> badPacerPatches[] = {
		{ R"({"mode": "TurboMode"})", ConfigErrorCode::RangeViolation },
		{ R"({"min_fps": 120.0, "max_fps": 60.0})", ConfigErrorCode::RangeViolation },
		{ R"({"target_fps": 500.0})", ConfigErrorCode::RangeViolation },
		{ R"({"spin_tail_us": 2500.0})", ConfigErrorCode::RangeViolation },
		{ R"({"frame_history_window": 4})", ConfigErrorCode::RangeViolation },
		{ R"({"schema_version": 99})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"nonexistent_knob": true})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPacerPatches ) {
		reg.setEngineOverrideJson( "Render/FramePacer", patch );
		auto bad = reg.reloadIfModified( "Engine/Render/FramePacer" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<FramePacerConfig>().mode == FramePacerMode::FixedLock );
	}
}

// ----------------------------------------------------------------------------
// 2. 18-Core Concurrent Lock-Free Bump Upload + Live GPU CRC/Sum Readback Ring
// ----------------------------------------------------------------------------
void testConcurrent18CoreUploadAndGpuReadback( id<MTLDevice> device ) {
	using namespace engine::core;
	using namespace engine::render;

	static constexpr const char* kSliceVerifyMetal = R"(
		#include <metal_stdlib>
		using namespace metal;

		struct SliceMeta {
			uint offsetBytes;
			uint wordCount;
			uint frameIndex;
			uint taskIndex;
		};

		struct SliceDigest {
			uint fnvHash;
			uint sumWords;
			uint xorWords;
			uint wordCount;
		};

		kernel void verifyUploadSlices(
			device const uint* uploadArena [[buffer(0)]],
			device const SliceMeta* metas [[buffer(1)]],
			device SliceDigest* outDigests [[buffer(2)]],
			constant uint& sliceCount [[buffer(3)]],
			uint gid [[thread_position_in_grid]] )
		{
			if ( gid >= sliceCount ) {
				return;
			}
			const SliceMeta m = metas[gid];
			const uint wordBase = m.offsetBytes >> 2u;
			uint h = 2166136261u;
			uint sum = 0u;
			uint xr = 0u;
			for ( uint i = 0u; i < m.wordCount; ++i ) {
				const uint w = uploadArena[wordBase + i];
				h ^= w;
				h *= 16777619u;
				sum += w;
				xr ^= ( w + i * 2654435761u );
			}
			outDigests[gid] = SliceDigest{ h, sum, xr, m.wordCount };
		}
	)";

	id<MTLComputePipelineState> verifyPso =
		compileInlineKernel( device, kSliceVerifyMetal, "verifyUploadSlices" );
	CHECK( verifyPso != nil );
	if ( verifyPso == nil ) {
		return;
	}

	ConfigRegistry reg;
	auto cfgRes = FrameSyncRingConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );

	FrameSyncRing ring;
	auto initRes = ring.init( device, *cfgRes.value() );
	CHECK( static_cast<bool>( initRes ) );
	if ( !initRes ) {
		return;
	}

	AllCoreTeam team;
	constexpr uint32_t kNumFrames = 12u;
	constexpr uint32_t kSlicesPerFrame = 64u;
	constexpr uint32_t kTotalSlices = kNumFrames * kSlicesPerFrame;

	std::array<std::array<SliceDigest, kSlicesPerFrame>, kNumFrames> expectedDigests{};
	std::array<uint64_t, kNumFrames> frameTickets{};
	std::array<uint64_t, kNumFrames> readbackOffsets{};
	std::array<bool, kNumFrames> frameVerified{};
	uint32_t verifiedSliceCount = 0u;

	auto verifyCompletedFrame = [&]( uint32_t fIdx ) -> bool {
		if ( frameVerified[fIdx] ) {
			return true;
		}
		const CompletedReadback rb = ring.tryReadCompletedReadbackForTicket( frameTickets[fIdx] );
		if ( !rb.valid() ) {
			return false;
		}
		CHECK( rb.frameTicket == frameTickets[fIdx] );
		CHECK( rb.usedBytes >= readbackOffsets[fIdx] + sizeof( SliceDigest ) * kSlicesPerFrame );
		const auto* gpuDigests = reinterpret_cast<const SliceDigest*>(
			static_cast<const uint8_t*>( rb.cpuPtr ) + readbackOffsets[fIdx] );
		for ( uint32_t t = 0u; t < kSlicesPerFrame; ++t ) {
			const SliceDigest& got = gpuDigests[t];
			const SliceDigest& exp = expectedDigests[fIdx][t];
			CHECK( got.fnvHash == exp.fnvHash );
			CHECK( got.sumWords == exp.sumWords );
			CHECK( got.xorWords == exp.xorWords );
			CHECK( got.wordCount == exp.wordCount );
			++verifiedSliceCount;
		}
		frameVerified[fIdx] = true;
		return true;
	};

	uint32_t nextUnverified = 0u;
	for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
		@autoreleasepool {
			// Before reusing a ring slot (f >= maxFramesInFlight), ensure the oldest slot's
			// readback has been checked so slot wraparound never discards an unverified frame.
			if ( f >= cfgRes.value()->maxFramesInFlight ) {
				const uint32_t oldestInSlot = f - cfgRes.value()->maxFramesInFlight;
				if ( !frameVerified[oldestInSlot] ) {
					if ( !verifyCompletedFrame( oldestInSlot ) ) {
						auto wRes = ring.waitForTicket( frameTickets[oldestInSlot] );
						CHECK( static_cast<bool>( wRes ) );
						CHECK( verifyCompletedFrame( oldestInSlot ) );
					}
				}
			}

			auto ctxRes = ring.beginFrame();
			CHECK( static_cast<bool>( ctxRes ) );
			if ( !ctxRes ) {
				break;
			}
			const FrameContext ctx = ctxRes.value();
			CHECK( ctx.frameTicket == static_cast<uint64_t>( f ) + 1ull );
			CHECK( ctx.slotIndex == ( f % cfgRes.value()->maxFramesInFlight ) );

			std::array<SliceMeta, kSlicesPerFrame> frameMetas{};
			std::array<std::pair<uint64_t, uint64_t>, kSlicesPerFrame> intervals{};
			std::atomic<uint32_t> allocFailures{ 0u };
			std::atomic<uint32_t> alignFailures{ 0u };

			// 64 parallel worker allocations across all physical M5 Max CPU cores.
			team.parallelForDeterministic( kSlicesPerFrame, [&]( size_t taskIdx ) {
				const uint32_t t = static_cast<uint32_t>( taskIdx );
				const uint32_t wordCount = 16u + ( ( t * 7u + f * 3u ) % 48u );
				const uint64_t byteSize = static_cast<uint64_t>( wordCount ) * sizeof( uint32_t );

				const FrameSyncAllocation alloc = ring.allocateUpload( byteSize, kFrameSyncUploadAlignment );
				if ( !alloc.valid() || alloc.isOverflow() || alloc.slotIndex != ctx.slotIndex ||
					 alloc.frameTicket != ctx.frameTicket ) {
					allocFailures.fetch_add( 1u, std::memory_order_relaxed );
					return;
				}
				if ( ( alloc.offsetBytes % kFrameSyncUploadAlignment ) != 0ull ) {
					alignFailures.fetch_add( 1u, std::memory_order_relaxed );
					return;
				}

				auto* dst = static_cast<uint32_t*>( alloc.cpuPtr );
				uint32_t h = 2166136261u;
				uint32_t sum = 0u;
				uint32_t xr = 0u;
				for ( uint32_t i = 0u; i < wordCount; ++i ) {
					const uint32_t w = ( ( f + 1u ) * 1664525u ) ^ ( ( t + 1u ) * 1013904223u ) ^
									   ( i * 2246822519u ) ^ 0x5C3A7E19u;
					dst[i] = w;
					h ^= w;
					h *= 16777619u;
					sum += w;
					xr ^= ( w + i * 2654435761u );
				}

				expectedDigests[f][t] = SliceDigest{ h, sum, xr, wordCount };
				frameMetas[t] = SliceMeta{ static_cast<uint32_t>( alloc.offsetBytes ), wordCount, f, t };
				const uint64_t alignedBytes = alignUpPowerOfTwo( byteSize, kFrameSyncUploadAlignment );
				intervals[t] = { alloc.offsetBytes, alloc.offsetBytes + alignedBytes };
			} );

			CHECK( allocFailures.load() == 0u );
			CHECK( alignFailures.load() == 0u );

			// Independent collision oracle: strictly zero overlapping intervals across all 64 parallel slices.
			std::sort( intervals.begin(), intervals.end() );
			for ( uint32_t i = 0u; i + 1u < kSlicesPerFrame; ++i ) {
				CHECK( intervals[i].second <= intervals[i + 1u].first );
			}

			const FrameSyncAllocation metaAlloc =
				ring.allocateUpload( sizeof( SliceMeta ) * kSlicesPerFrame, kFrameSyncUploadAlignment );
			CHECK( metaAlloc.valid() && !metaAlloc.isOverflow() );
			std::memcpy( metaAlloc.cpuPtr, frameMetas.data(), sizeof( SliceMeta ) * kSlicesPerFrame );

			const FrameSyncAllocation rbAlloc =
				ring.allocateReadback( sizeof( SliceDigest ) * kSlicesPerFrame, kFrameSyncUploadAlignment );
			CHECK( rbAlloc.valid() && rbAlloc.isReadback() );
			readbackOffsets[f] = rbAlloc.offsetBytes;

			id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
			CHECK( cmd != nil );
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			CHECK( enc != nil );
			[enc setComputePipelineState:verifyPso];
			[enc setBuffer:ring.activeUploadBuffer() offset:0 atIndex:0];
			[enc setBuffer:metaAlloc.buffer offset:static_cast<NSUInteger>( metaAlloc.offsetBytes ) atIndex:1];
			[enc setBuffer:rbAlloc.buffer offset:static_cast<NSUInteger>( rbAlloc.offsetBytes ) atIndex:2];
			const uint32_t sliceCount = kSlicesPerFrame;
			[enc setBytes:&sliceCount length:sizeof( sliceCount ) atIndex:3];
			const NSUInteger tgWidth = std::min<NSUInteger>( verifyPso.maxTotalThreadsPerThreadgroup, 64u );
			[enc dispatchThreads:MTLSizeMake( kSlicesPerFrame, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( tgWidth, 1, 1 )];
			[enc endEncoding];

			auto endRes = ring.endFrame( cmd );
			CHECK( static_cast<bool>( endRes ) );
			if ( endRes ) {
				frameTickets[f] = endRes.value();
			}
			// Steady-state submission: NEVER calls [cmd waitUntilCompleted].
			[cmd commit];

			// Opportunistic zero-stall readback polling.
			while ( nextUnverified <= f && verifyCompletedFrame( nextUnverified ) ) {
				++nextUnverified;
			}
		}
	}

	auto drainRes = ring.drainAll();
	CHECK( static_cast<bool>( drainRes ) );
	if ( drainRes ) {
		CHECK( drainRes.value() >= static_cast<uint64_t>( kNumFrames ) );
	}
	for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
		CHECK( verifyCompletedFrame( f ) );
	}
	CHECK( verifiedSliceCount == kTotalSlices );

	const FrameSyncStats st = ring.stats();
	CHECK( st.totalFramesBegun == kNumFrames );
	CHECK( st.totalFramesEnded == kNumFrames );
	CHECK( st.completedFrameTicket == kNumFrames );
	CHECK( st.inFlightCount == 0u );
	CHECK( st.overflowCount == 0u );
	CHECK( st.totalWaitTimeouts == 0u );
	CHECK( st.readbackHits >= kNumFrames );

	std::cout << "[PASS] 18-core concurrent lock-free bump arena (" << team.maxThreads()
			  << " cores): " << verifiedSliceCount << "/" << kTotalSlices
			  << " GPU-verified 256B-aligned slices, 0 collisions, "
			  << "peakUpload=" << st.peakFrameUploadBytes << " B, waits=" << st.totalGpuWaits << "\n";
}

// ----------------------------------------------------------------------------
// 3. Live MTLSharedEvent Graphics <-> Async Compute Handoff on M5 Max GPU
// ----------------------------------------------------------------------------
void testAsyncComputeGraphicsHandoff( id<MTLDevice> device ) {
	using namespace engine::render;

	static constexpr const char* kHandoffMetal = R"(
		#include <metal_stdlib>
		using namespace metal;

		struct HandoffParams {
			uint frameSeed;
			uint totalWords;
			uint wordsPerChunk;
			uint chunkCount;
		};

		struct ChunkVerifyResult {
			uint matchCount;
			uint mismatchCount;
			uint foldedHash;
			uint chunkIndex;
		};

		inline uint expectedWord( uint frameSeed, uint index ) {
			return ( frameSeed * 2654435761u ) ^ ( index * 2246822519u ) ^ 0xA5A55A5Au;
		}

		kernel void asyncComputeProducer(
			device uint* sharedPayload [[buffer(0)]],
			constant HandoffParams& p [[buffer(1)]],
			uint gid [[thread_position_in_grid]] )
		{
			if ( gid >= p.totalWords ) {
				return;
			}
			sharedPayload[gid] = expectedWord( p.frameSeed, gid );
		}

		kernel void graphicsConsumerVerify(
			device const uint* sharedPayload [[buffer(0)]],
			constant HandoffParams& p [[buffer(1)]],
			device ChunkVerifyResult* outResults [[buffer(2)]],
			uint gid [[thread_position_in_grid]] )
		{
			if ( gid >= p.chunkCount ) {
				return;
			}
			const uint start = gid * p.wordsPerChunk;
			const uint end = min( start + p.wordsPerChunk, p.totalWords );
			uint matches = 0u;
			uint mismatches = 0u;
			uint h = 2166136261u;
			for ( uint i = start; i < end; ++i ) {
				const uint got = sharedPayload[i];
				const uint exp = expectedWord( p.frameSeed, i );
				if ( got == exp ) {
					++matches;
				} else {
					++mismatches;
				}
				h ^= got;
				h *= 16777619u;
			}
			outResults[gid] = ChunkVerifyResult{ matches, mismatches, h, gid };
		}
	)";

	id<MTLComputePipelineState> prodPso = compileInlineKernel( device, kHandoffMetal, "asyncComputeProducer" );
	id<MTLComputePipelineState> consPso =
		compileInlineKernel( device, kHandoffMetal, "graphicsConsumerVerify" );
	CHECK( prodPso != nil && consPso != nil );
	if ( prodPso == nil || consPso == nil ) {
		return;
	}

	FrameSyncRingConfig cfg{};
	cfg.enableAsyncComputeQueue = true;
	cfg.maxFramesInFlight = 3u;
	FrameSyncRing ring;
	auto initRes = ring.init( device, cfg );
	CHECK( static_cast<bool>( initRes ) );
	CHECK( ring.asyncComputeQueue() != nil );
	CHECK( ring.asyncComputeQueue() != ring.graphicsQueue() );

	constexpr uint32_t kNumFrames = 6u;
	constexpr uint32_t kChunkCount = 256u;
	constexpr uint32_t kWordsPerChunk = 256u;
	constexpr uint32_t kTotalWords = kChunkCount * kWordsPerChunk;

	// Single shared private GPU buffer reused every frame — strictly requires BOTH
	// Compute->Graphics and Graphics->Compute MTLSharedEvent barriers to avoid races!
	id<MTLBuffer> sharedPayload = [device newBufferWithLength:kTotalWords * sizeof( uint32_t )
													  options:MTLResourceStorageModePrivate];
	CHECK( sharedPayload != nil );

	std::array<uint64_t, kNumFrames> tickets{};
	std::array<uint64_t, kNumFrames> rbOffsets{};
	std::array<uint32_t, kNumFrames> frameSeeds{};
	std::array<bool, kNumFrames> verified{};

	auto verifyFrame = [&]( uint32_t f ) -> bool {
		if ( verified[f] ) {
			return true;
		}
		const CompletedReadback rb = ring.tryReadCompletedReadbackForTicket( tickets[f] );
		if ( !rb.valid() ) {
			return false;
		}
		const auto* chunks = reinterpret_cast<const ChunkVerifyResult*>(
			static_cast<const uint8_t*>( rb.cpuPtr ) + rbOffsets[f] );
		uint64_t totalMatches = 0ull;
		uint64_t totalMismatches = 0ull;
		for ( uint32_t c = 0u; c < kChunkCount; ++c ) {
			const uint32_t start = c * kWordsPerChunk;
			uint32_t expHash = 2166136261u;
			for ( uint32_t i = start; i < start + kWordsPerChunk; ++i ) {
				expHash ^= patternWord( frameSeeds[f], i );
				expHash *= 16777619u;
			}
			CHECK( chunks[c].chunkIndex == c );
			CHECK( chunks[c].matchCount == kWordsPerChunk );
			CHECK( chunks[c].mismatchCount == 0u );
			CHECK( chunks[c].foldedHash == expHash );
			totalMatches += chunks[c].matchCount;
			totalMismatches += chunks[c].mismatchCount;
		}
		CHECK( totalMatches == kTotalWords );
		CHECK( totalMismatches == 0ull );
		verified[f] = true;
		return true;
	};

	uint64_t prevGraphicsReadyTicket = 0ull;
	for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
		@autoreleasepool {
			if ( f >= cfg.maxFramesInFlight ) {
				const uint32_t oldest = f - cfg.maxFramesInFlight;
				if ( !verified[oldest] ) {
					if ( !verifyFrame( oldest ) ) {
						auto w = ring.waitForTicket( tickets[oldest] );
						CHECK( static_cast<bool>( w ) );
						CHECK( verifyFrame( oldest ) );
					}
				}
			}

			auto ctxRes = ring.beginFrame();
			CHECK( static_cast<bool>( ctxRes ) );

			const uint32_t seed = 0x13579BDFu + f * 7919u;
			frameSeeds[f] = seed;
			const HandoffParams params{ seed, kTotalWords, kWordsPerChunk, kChunkCount };
			const FrameSyncAllocation paramAlloc = ring.uploadPOD( params );
			CHECK( paramAlloc.valid() );
			const FrameSyncAllocation rbAlloc =
				ring.allocateReadback( sizeof( ChunkVerifyResult ) * kChunkCount );
			CHECK( rbAlloc.valid() );
			rbOffsets[f] = rbAlloc.offsetBytes;

			// Queue 1: Async Compute Producer (waits for prior graphics read, writes payload, signals
			// computeEvent_)
			id<MTLCommandBuffer> computeCmd = ring.newAsyncComputeCommandBuffer();
			CHECK( computeCmd != nil );
			if ( prevGraphicsReadyTicket > 0ull ) {
				auto wg = ring.waitGraphicsOnCompute( computeCmd, prevGraphicsReadyTicket );
				CHECK( static_cast<bool>( wg ) );
			}
			id<MTLComputeCommandEncoder> prodEnc = [computeCmd computeCommandEncoder];
			[prodEnc setComputePipelineState:prodPso];
			[prodEnc setBuffer:sharedPayload offset:0 atIndex:0];
			[prodEnc setBuffer:paramAlloc.buffer
						offset:static_cast<NSUInteger>( paramAlloc.offsetBytes )
					   atIndex:1];
			[prodEnc dispatchThreads:MTLSizeMake( kTotalWords, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[prodEnc endEncoding];
			auto compSig = ring.signalComputeReady( computeCmd );
			CHECK( static_cast<bool>( compSig ) );
			[computeCmd commit];

			// Queue 2: Graphics Queue Consumer (waits for computeEvent_, verifies payload into async readback
			// ring)
			id<MTLCommandBuffer> graphicsCmd = ring.newGraphicsCommandBuffer();
			CHECK( graphicsCmd != nil );
			auto wc = ring.waitComputeOnGraphics( graphicsCmd, compSig.value() );
			CHECK( static_cast<bool>( wc ) );
			id<MTLComputeCommandEncoder> consEnc = [graphicsCmd computeCommandEncoder];
			[consEnc setComputePipelineState:consPso];
			[consEnc setBuffer:sharedPayload offset:0 atIndex:0];
			[consEnc setBuffer:paramAlloc.buffer
						offset:static_cast<NSUInteger>( paramAlloc.offsetBytes )
					   atIndex:1];
			[consEnc setBuffer:rbAlloc.buffer offset:static_cast<NSUInteger>( rbAlloc.offsetBytes ) atIndex:2];
			[consEnc dispatchThreads:MTLSizeMake( kChunkCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[consEnc endEncoding];
			auto gfxSig = ring.signalGraphicsReady( graphicsCmd );
			CHECK( static_cast<bool>( gfxSig ) );
			prevGraphicsReadyTicket = gfxSig.value();

			auto endRes = ring.endFrame( graphicsCmd );
			CHECK( static_cast<bool>( endRes ) );
			tickets[f] = endRes.value();
			[graphicsCmd commit];
		}
	}

	auto drainRes = ring.drainAll();
	CHECK( static_cast<bool>( drainRes ) );
	for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
		CHECK( verifyFrame( f ) );
	}
	const FrameSyncStats st = ring.stats();
	CHECK( st.currentComputeTicket == kNumFrames );
	CHECK( st.currentGraphicsReadyTicket == kNumFrames );
	CHECK( st.completedFrameTicket == kNumFrames );
	std::cout << "[PASS] Live MTLSharedEvent Graphics<->AsyncCompute handoff: " << kNumFrames
			  << " pipelined frames x " << kTotalWords << " words, 0 races, 0 waitUntilCompleted calls\n";
}

// ----------------------------------------------------------------------------
// 4. Overflow Buffer Creation + Retirement + Timeout + ScopedZeroAllocProbe
// ----------------------------------------------------------------------------
void testOverflowRetirementTimeoutAndZeroAlloc( id<MTLDevice> device ) {
	using namespace engine::render;

	// A. Overflow creation, cap enforcement, automatic retirement on wrap + drainAll()
	{
		FrameSyncRingConfig cfg{};
		cfg.maxFramesInFlight = 3u;
		cfg.uploadArenaBytesPerFrame = 65536ull;
		cfg.uploadAlignmentBytes = 256u;
		cfg.maxOverflowBuffersPerFrame = 4u;
		cfg.readbackArenaBytesPerFrame = 16384ull;
		cfg.waitTimeoutMs = 2000u;

		FrameSyncRing ring;
		CHECK( static_cast<bool>( ring.init( device, cfg ) ) );

		// Frame 1 (slot 0): verify super-alignment + invalid alignment rejection + fill + 4 overflows + 5th
		// rejected
		auto f1 = ring.beginFrame();
		CHECK( static_cast<bool>( f1 ) );
		CHECK( !ring.allocateUpload( 64u, 300u ).valid() ); // non-power-of-two rejected cleanly
		CHECK( !ring.allocateUpload( 0u, 256u ).valid() );	// zero-byte rejected cleanly

		const FrameSyncAllocation a256 = ring.allocateUpload( 64u, 256u );
		CHECK( a256.valid() && !a256.isOverflow() && a256.offsetBytes == 0u );
		const FrameSyncAllocation a1024 = ring.allocateUpload( 128u, 1024u );
		CHECK( a1024.valid() && !a1024.isOverflow() && a1024.offsetBytes == 1024u );
		const FrameSyncAllocation a4096 = ring.allocateUpload( 128u, 4096u );
		CHECK( a4096.valid() && !a4096.isOverflow() && a4096.offsetBytes == 4096u );

		// Exhaust remaining 64 KiB primary arena cleanly (4096 + 256 = 4352 consumed)
		const FrameSyncAllocation bigPrimary = ring.allocateUpload( 65536u - 4352u, 256u );
		CHECK( bigPrimary.valid() && !bigPrimary.isOverflow() && bigPrimary.offsetBytes == 4352u );

		// Next 4 allocations spill into bounded overflow buffers
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			const FrameSyncAllocation ov = ring.allocateUpload( 32768u, 256u );
			CHECK( ov.valid() && ov.isOverflow() && ov.buffer != nil && ov.offsetBytes == 0u );
			if ( ov.valid() ) {
				std::memset( ov.cpuPtr, static_cast<int>( 0x20u + i ), 32768u );
			}
		}
		// 5th overflow hits max_overflow_buffers_per_frame = 4 cleanly
		const FrameSyncAllocation ovRejected = ring.allocateUpload( 32768u, 256u );
		CHECK( !ovRejected.valid() );

		FrameSyncStats st = ring.stats();
		CHECK( st.overflowCount == 4u );
		CHECK( st.activeOverflowBuffers == 4u );
		CHECK( st.overflowRetiredCount == 0u );
		CHECK( st.overflowRejectedCount == 1u );

		id<MTLCommandBuffer> cmd1 = ring.newGraphicsCommandBuffer();
		CHECK( static_cast<bool>( ring.endFrame( cmd1 ) ) );
		[cmd1 commit];

		// Frames 2 & 3 (slots 1 & 2)
		for ( uint32_t k = 0u; k < 2u; ++k ) {
			CHECK( static_cast<bool>( ring.beginFrame() ) );
			id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
			CHECK( static_cast<bool>( ring.endFrame( cmd ) ) );
			[cmd commit];
		}

		// Frame 4 wraps back to slot 0 -> automatically waits for frame 1 and retires all 4 overflow buffers!
		auto f4 = ring.beginFrame();
		CHECK( static_cast<bool>( f4 ) );
		CHECK( f4.value().slotIndex == 0u );
		st = ring.stats();
		CHECK( st.overflowRetiredCount == 4u );
		CHECK( st.activeOverflowBuffers == 0u );

		// Allocate 2 overflow buffers on frame 4 and verify drainAll() retires them cleanly
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			const FrameSyncAllocation ov = ring.allocateUpload( 131072u, 256u );
			CHECK( ov.valid() && ov.isOverflow() );
		}
		CHECK( ring.stats().activeOverflowBuffers == 2u );
		id<MTLCommandBuffer> cmd4 = ring.newGraphicsCommandBuffer();
		CHECK( static_cast<bool>( ring.endFrame( cmd4 ) ) );
		[cmd4 commit];

		auto drainRes = ring.drainAll();
		CHECK( static_cast<bool>( drainRes ) );
		st = ring.stats();
		CHECK( st.overflowCount == 6u );
		CHECK( st.overflowRetiredCount == 6u );
		CHECK( st.activeOverflowBuffers == 0u );

		// Fault-injection timeout test: waiting on an unsignaled future ticket fails cleanly with WaitTimedOut
		auto timeoutRes = ring.waitForTicket( 999999ull, 20u );
		CHECK( !timeoutRes );
		if ( !timeoutRes ) {
			CHECK( timeoutRes.error() == FrameSyncError::WaitTimedOut );
		}
		CHECK( ring.stats().totalWaitTimeouts == 1u );
	}

	// B. Strictly 0 steady-state C++ heap allocations under ScopedZeroAllocProbe + flat GPU VRAM
	{
		FrameSyncRing ring;
		FrameSyncRingConfig syncCfg{};
		CHECK( static_cast<bool>( ring.init( device, syncCfg ) ) );

		FramePacerConfig pacerCfg{};
		pacerCfg.mode = FramePacerMode::Unlocked;
		FramePacer pacer( pacerCfg );

		// Warm up 3 full ring rotations (9 frames) to stabilize Metal queue pools before measuring.
		for ( uint32_t w = 0u; w < 9u; ++w ) {
			@autoreleasepool {
				CHECK( static_cast<bool>( ring.beginFrame() ) );
				(void)ring.allocateUpload( 512u );
				(void)ring.allocateReadback( 256u );
				id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
				CHECK( static_cast<bool>( ring.endFrame( cmd ) ) );
				[cmd commit];
				(void)pacer.advance();
			}
		}
		CHECK( static_cast<bool>( ring.drainAll() ) );

		const NSUInteger gpuBytesBefore = [device currentAllocatedSize];
		uint64_t steadyAllocs = 0ull;
		uint64_t steadyFramesOk = 0ull;
		for ( uint32_t f = 0u; f < 9u; ++f ) {
			@autoreleasepool {
				// Apple's AGXMetal driver internally invokes global operator new inside
				// [queue commandBuffer] / [cmd encodeSignalEvent:] / [cmd commit]
				// (TroubleshootingAndFailureModes.md Incident 5, ClusterLodDagTest.mm:984).
				// Bracket all FrameSyncRing + FramePacer C++ steady-state paths (including
				// kernel-native MTLSharedEvent waits inside beginFrame()) strictly inside
				// ScopedZeroAllocProbe and verify GPU allocations stay flat via currentAllocatedSize.
				id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
				bool frameOk = false;
				{
					ScopedZeroAllocProbe probe;
					auto ctx = ring.beginFrame();
					if ( ctx ) {
						for ( uint32_t a = 0u; a < 16u; ++a ) {
							const FrameSyncAllocation up = ring.allocateUpload( 512u );
							if ( up.valid() ) {
								*static_cast<uint64_t*>( up.cpuPtr ) = ctx.value().frameTicket + a;
							}
						}
						(void)ring.allocateReadback( 256u );
						(void)ring.tryReadLatestCompletedReadback();
						const FrameStep step = pacer.advance();
						const FramePacerStats pStats = pacer.telemetry();
						const FrameSyncStats sStats = ring.stats();
						frameOk = ( step.frameIndex > 0u && pStats.sampleCount > 0u &&
									sStats.activeSlotIndex == ctx.value().slotIndex );
					}
					steadyAllocs += probe.allocations();
				}
				if ( frameOk ) {
					auto end = ring.endFrame( cmd );
					if ( end ) {
						[cmd commit];
						++steadyFramesOk;
					}
				} else {
					ring.abortFrame();
				}
			}
		}

		// Also verify 0 C++ heap allocations during an active GPU-blocking waitForTicket().
		uint64_t blockingWaitAllocs = 0ull;
		{
			const uint64_t lastTicket = ring.lastSubmittedTicket();
			ScopedZeroAllocProbe waitProbe;
			auto wRes = ring.waitForTicket( lastTicket );
			blockingWaitAllocs = waitProbe.allocations();
			CHECK( static_cast<bool>( wRes ) );
		}

		CHECK( static_cast<bool>( ring.drainAll() ) );
		const NSUInteger gpuBytesAfter = [device currentAllocatedSize];

		CHECK( steadyFramesOk == 9u );
		CHECK( steadyAllocs == 0u );
		CHECK( blockingWaitAllocs == 0u );
		CHECK( ring.stats().overflowCount == 0u );
		CHECK( gpuBytesAfter <= gpuBytesBefore );
		std::cout << "[PASS] Overflow retirement + timeout + ScopedZeroAllocProbe: steadyAllocs="
				  << steadyAllocs << " (waitAllocs=" << blockingWaitAllocs << ", gpuDelta="
				  << ( gpuBytesAfter > gpuBytesBefore ? ( gpuBytesAfter - gpuBytesBefore ) : 0u )
				  << " B) across " << steadyFramesOk << " steady-state GPU frames\n";
	}

	// C. Regression: CAS-only bump allocation never poisons primary upload or readback arenas,
	//    and submittedReadbackBytes reports exact committed bytes (never stale tail).
	{
		for ( uint32_t maxOv : { 0u, 4u } ) {
			FrameSyncRingConfig cfg{};
			cfg.maxFramesInFlight = 2u;
			cfg.uploadArenaBytesPerFrame = 65536ull;
			cfg.uploadAlignmentBytes = 256u;
			cfg.maxOverflowBuffersPerFrame = maxOv;
			cfg.readbackArenaBytesPerFrame = 16384ull;
			cfg.waitTimeoutMs = 2000u;

			FrameSyncRing ring;
			CHECK( static_cast<bool>( ring.init( device, cfg ) ) );
			CHECK( static_cast<bool>( ring.beginFrame() ) );

			// Consume 40 KiB of 64 KiB primary upload arena (24 KiB remains free).
			const FrameSyncAllocation u1 = ring.allocateUpload( 40960u, 256u );
			CHECK( u1.valid() && !u1.isOverflow() && u1.offsetBytes == 0u );

			// Request 32 KiB (exceeds remaining 24 KiB): must NOT advance primary uploadBumpOffset!
			const FrameSyncAllocation uBig = ring.allocateUpload( 32768u, 256u );
			if ( maxOv == 0u ) {
				CHECK( !uBig.valid() );
			} else {
				CHECK( uBig.valid() && uBig.isOverflow() );
			}

			// Immediately allocate 16 x 256 B = 4 KiB: ALL 16 must fit in primary arena with zero extra
			// overflows!
			for ( uint32_t i = 0u; i < 16u; ++i ) {
				const FrameSyncAllocation small = ring.allocateUpload( 256u, 256u );
				CHECK( small.valid() && !small.isOverflow() );
				CHECK( small.offsetBytes == 40960ull + static_cast<uint64_t>( i ) * 256ull );
			}
			CHECK( ring.stats().overflowCount == ( maxOv == 0u ? 0u : 1u ) );

			// Readback arena (16 KiB): allocate 1024 B, fail oversized 16384 B, then allocate 256 B.
			const FrameSyncAllocation r1 = ring.allocateReadback( 1024u, 256u );
			CHECK( r1.valid() && r1.isReadback() && r1.offsetBytes == 0u );
			const FrameSyncAllocation rOversized = ring.allocateReadback( 16384u, 256u );
			CHECK( !rOversized.valid() );
			const FrameSyncAllocation r2 = ring.allocateReadback( 256u, 256u );
			CHECK( r2.valid() && r2.isReadback() && r2.offsetBytes == 1024u );

			id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
			auto endRes = ring.endFrame( cmd );
			CHECK( static_cast<bool>( endRes ) );
			[cmd commit];
			CHECK( static_cast<bool>( ring.drainAll() ) );

			const CompletedReadback rb = ring.tryReadCompletedReadbackForTicket( endRes.value() );
			CHECK( rb.valid() );
			CHECK( rb.usedBytes == 1280ull ); // Exact 1024 + 256, never 16384 stale bytes!
		}
		std::cout << "[PASS] CAS-only bump allocation: 0 arena poisoning, exact submittedReadbackBytes\n";
	}

	// D. Regression: abortFrame() cleanly rolls back uncommitted frame + reclaims overflows,
	//    invalid re-init preserves live ring, and drainAll() waits on standalone computeEvent_.
	{
		FrameSyncRingConfig cfg{};
		cfg.maxFramesInFlight = 3u;
		cfg.uploadArenaBytesPerFrame = 65536ull;
		cfg.maxOverflowBuffersPerFrame = 4u;
		cfg.readbackArenaBytesPerFrame = 16384ull;
		cfg.enableAsyncComputeQueue = true;

		FrameSyncRing ring;
		CHECK( static_cast<bool>( ring.init( device, cfg ) ) );

		// Invalid re-init must NOT destroy an active initialized ring.
		FrameSyncRingConfig badCfg = cfg;
		badCfg.maxFramesInFlight = 0u;
		auto badReinit = ring.init( device, badCfg );
		CHECK( !badReinit && badReinit.error() == FrameSyncError::InvalidConfig );
		CHECK( ring.isInitialized() );
		auto nilReinit = ring.init( nil, cfg );
		CHECK( !nilReinit && nilReinit.error() == FrameSyncError::DeviceUnavailable );
		CHECK( ring.isInitialized() );

		// Commit Frame 1 (ticket 1, slot 0).
		auto f1 = ring.beginFrame();
		CHECK( static_cast<bool>( f1 ) && f1.value().frameTicket == 1ull && f1.value().slotIndex == 0u );
		id<MTLCommandBuffer> cmd1 = ring.newGraphicsCommandBuffer();
		auto e1 = ring.endFrame( cmd1 );
		CHECK( static_cast<bool>( e1 ) && e1.value() == 1ull );
		[cmd1 commit];
		CHECK( static_cast<bool>( ring.drainAll() ) );

		// Begin Frame 2 (ticket 2, slot 1), allocate upload + overflow + readback, then abortFrame().
		auto f2Aborted = ring.beginFrame();
		CHECK( static_cast<bool>( f2Aborted ) && f2Aborted.value().frameTicket == 2ull &&
			   f2Aborted.value().slotIndex == 1u );
		CHECK( ring.allocateUpload( 65536u, 256u ).valid() );
		const FrameSyncAllocation abortedOv = ring.allocateUpload( 4096u, 256u );
		CHECK( abortedOv.valid() && abortedOv.isOverflow() );
		CHECK( ring.allocateReadback( 2048u, 256u ).valid() );
		CHECK( ring.stats().activeOverflowBuffers == 1u );

		ring.abortFrame();
		CHECK( !ring.isFrameActive() );
		CHECK( ring.currentFrameTicket() == 1ull );
		CHECK( ring.lastSubmittedTicket() == 1ull );
		CHECK( ring.stats().activeOverflowBuffers == 0u );
		ring.abortFrame(); // Idempotent no-op when no frame is active.

		// Immediately begin Frame 2 again: reuses exact ticket 2 / slot 1 with clean zeroed cursors.
		auto f2Ok = ring.beginFrame();
		CHECK( static_cast<bool>( f2Ok ) && f2Ok.value().frameTicket == 2ull && f2Ok.value().slotIndex == 1u );
		const FrameSyncAllocation cleanUp = ring.allocateUpload( 256u, 256u );
		CHECK( cleanUp.valid() && !cleanUp.isOverflow() && cleanUp.offsetBytes == 0u );
		const FrameSyncAllocation cleanRb = ring.allocateReadback( 512u, 256u );
		CHECK( cleanRb.valid() && cleanRb.offsetBytes == 0u );
		id<MTLCommandBuffer> cmd2 = ring.newGraphicsCommandBuffer();
		auto e2 = ring.endFrame( cmd2 );
		CHECK( static_cast<bool>( e2 ) && e2.value() == 2ull );
		[cmd2 commit];
		CHECK( static_cast<bool>( ring.drainAll() ) );

		const CompletedReadback rb2 = ring.tryReadCompletedReadbackForTicket( 2ull );
		CHECK( rb2.valid() && rb2.usedBytes == 512ull );

		// Standalone async compute timeline signaled without endFrame() must be drained by drainAll().
		id<MTLCommandBuffer> standaloneCompute = ring.newAsyncComputeCommandBuffer();
		CHECK( standaloneCompute != nil );
		auto compSig = ring.signalComputeReady( standaloneCompute );
		CHECK( static_cast<bool>( compSig ) && compSig.value() == 1ull );
		[standaloneCompute commit];
		CHECK( static_cast<bool>( ring.drainAll() ) );
		CHECK( ring.computeEvent().signaledValue >= compSig.value() );

		std::cout << "[PASS] abortFrame() rollback + live init() guard + multi-timeline drainAll() verified\n";
	}
}

// ----------------------------------------------------------------------------
// 5. FramePacer Modes, Deterministic Capture (0 Drift), Adaptive & Percentiles
// ----------------------------------------------------------------------------
void testFramePacerModesAndTelemetry( id<MTLDevice> device ) {
	using namespace engine::render;

	// A. DeterministicCapture: exact constant 1/60 s step across 240 frames with 0.0 drift & 0 allocs
	{
		FramePacerConfig cfg{};
		cfg.mode = FramePacerMode::DeterministicCapture;
		cfg.captureFps = 60.0;
		cfg.frameHistoryWindow = 120u;
		FramePacer pacer( cfg );

		CHECK( pacer.requiresDeterministicDrain() == true );
		CHECK_NEAR( pacer.effectiveTargetFps(), 60.0, 1e-12 );

		uint64_t captureAllocs = 0ull;
		bool captureChecksOk = true;
		FrameStep lastStep{};
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t i = 0u; i < 240u; ++i ) {
				const FrameStep step = pacer.advance();
				if ( step.frameIndex != static_cast<uint64_t>( i ) + 1ull || step.dtSec != ( 1.0 / 60.0 ) ||
					 !step.requiresDeterministicDrain || step.overBudget || pacer.paceToNextFrame() != 0ull ) {
					captureChecksOk = false;
				}
				lastStep = step;
			}
			(void)pacer.telemetry();
			captureAllocs = probe.allocations();
		}

		CHECK( captureChecksOk );
		CHECK( captureAllocs == 0u );
		CHECK( lastStep.elapsedSec == 4.0 ); // Exact integer-frame division -> 0.0 drift!
		const FramePacerStats st = pacer.telemetry();
		CHECK( st.frameIndex == 240u );
		CHECK( st.sampleCount == 120u );
		CHECK( st.overBudgetCount == 0u );
		CHECK_NEAR( st.p50Ms, 1000.0 / 60.0, 1e-9 );
		CHECK_NEAR( st.p95Ms, 1000.0 / 60.0, 1e-9 );
		CHECK_NEAR( st.p99Ms, 1000.0 / 60.0, 1e-9 );
		CHECK_NEAR( st.jitterMs, 0.0, 1e-12 );
		CHECK_NEAR( st.effectiveFps, 60.0, 1e-9 );

		// Deterministic capture paired with live FrameSyncRing deterministic drain
		FrameSyncRing ring;
		CHECK( static_cast<bool>( ring.init( device ) ) );
		for ( uint32_t f = 0u; f < 4u; ++f ) {
			const FrameStep step = pacer.advance();
			CHECK( static_cast<bool>( ring.beginFrame() ) );
			id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
			CHECK( static_cast<bool>( ring.endFrame( cmd ) ) );
			[cmd commit];
			if ( step.requiresDeterministicDrain ) {
				auto d = ring.drainAll();
				CHECK( static_cast<bool>( d ) );
				CHECK( ring.stats().inFlightCount == 0u );
			}
		}
	}

	// B. Independent-oracle rolling p50/p95/p99/jitter & maxDtSec clamping on synthetic monotonic timestamps
	{
		FramePacerConfig cfg{};
		cfg.mode = FramePacerMode::FixedLock;
		cfg.targetFps = 60.0;
		cfg.maxDtSec = 0.05;
		cfg.frameHistoryWindow = 100u;
		FramePacer pacer( cfg );

		std::vector<double> expectedMs;
		expectedMs.reserve( 100u );

		uint64_t tNs = 1000000000ull;
		// Frame 1 (nominal 16.666667 ms)
		const FrameStep s0 = pacer.advanceAt( tNs );
		CHECK( !s0.overBudget );
		expectedMs.push_back( 1000.0 / 60.0 );

		uint64_t expectedOverBudget = 0ull;
		// Frames 2..100: 99 explicit deltas including a 200 ms hitch
		for ( uint32_t i = 1u; i < 100u; ++i ) {
			const double ms = ( i == 99u ) ? 200.0 : ( 10.0 + static_cast<double>( i % 10u ) );
			const uint64_t deltaNs = static_cast<uint64_t>( std::llround( ms * 1000000.0 ) );
			tNs += deltaNs;
			const FrameStep step = pacer.advanceAt( tNs );
			expectedMs.push_back( static_cast<double>( deltaNs ) / 1000000.0 );
			if ( i == 99u ) {
				CHECK_NEAR( step.unclampedDtSec, 0.20, 1e-9 );
				CHECK_NEAR( step.dtSec, 0.05, 1e-9 ); // Clamped cleanly to maxDtSec!
				CHECK( step.overBudget == true );
			}
			if ( deltaNs > pacer.targetFramePeriodNs() ) {
				++expectedOverBudget;
			}
		}

		std::vector<double> sorted = expectedMs;
		std::sort( sorted.begin(), sorted.end() );
		auto oraclePct = [&]( double q ) -> double {
			const double pos = q * static_cast<double>( sorted.size() - 1u );
			const size_t lo = static_cast<size_t>( pos );
			const size_t hi = std::min( lo + 1u, sorted.size() - 1u );
			return sorted[lo] + ( sorted[hi] - sorted[lo] ) * ( pos - static_cast<double>( lo ) );
		};
		double mean = 0.0;
		for ( double v : sorted ) {
			mean += v;
		}
		mean /= static_cast<double>( sorted.size() );
		double varSum = 0.0;
		for ( double v : sorted ) {
			const double d = v - mean;
			varSum += d * d;
		}
		const double oracleJitter = std::sqrt( varSum / static_cast<double>( sorted.size() ) );

		const FramePacerStats st = pacer.telemetry();
		CHECK( st.sampleCount == 100u );
		CHECK( st.overBudgetCount == expectedOverBudget );
		CHECK_NEAR( st.minMs, sorted.front(), 1e-9 );
		CHECK_NEAR( st.maxMs, sorted.back(), 1e-9 );
		CHECK_NEAR( st.p50Ms, oraclePct( 0.50 ), 1e-9 );
		CHECK_NEAR( st.p95Ms, oraclePct( 0.95 ), 1e-9 );
		CHECK_NEAR( st.p99Ms, oraclePct( 0.99 ), 1e-9 );
		CHECK_NEAR( st.jitterMs, oracleJitter, 1e-9 );
	}

	// C. ProMotionAdaptive clamping + load downshift + headroom recovery
	{
		FramePacerConfig cfg{};
		cfg.mode = FramePacerMode::ProMotionAdaptive;
		cfg.targetFps = 240.0; // Above maxFps -> must clamp to 120.0
		cfg.minFps = 30.0;
		cfg.maxFps = 120.0;
		cfg.frameHistoryWindow = 64u;
		FramePacer pacer( cfg );

		CHECK( !pacer.requiresDeterministicDrain() );
		CHECK_NEAR( pacer.effectiveTargetFps(), 120.0, 1e-9 );

		pacer.setAdaptiveTargetFps( 500.0 );
		CHECK_NEAR( pacer.effectiveTargetFps(), 120.0, 1e-9 );
		pacer.setAdaptiveTargetFps( 5.0 );
		CHECK_NEAR( pacer.effectiveTargetFps(), 30.0, 1e-9 );
		pacer.setAdaptiveTargetFps( 120.0 );

		uint64_t tNs = 1000000000ull;
		(void)pacer.advanceAt( tNs );
		// Heavy 25 ms frames force downshift while staying >= minFps (30 Hz)
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			tNs += 25000000ull;
			(void)pacer.advanceAt( tNs );
			CHECK( pacer.effectiveTargetFps() >= cfg.minFps );
			CHECK( pacer.effectiveTargetFps() <= cfg.maxFps );
		}
		const double loweredFps = pacer.effectiveTargetFps();
		CHECK( loweredFps < 100.0 );

		// Sustained fast 4 ms frames recover upward smoothly while staying <= maxFps (120 Hz)
		for ( uint32_t i = 0u; i < 24u; ++i ) {
			tNs += 4000000ull;
			(void)pacer.advanceAt( tNs );
			CHECK( pacer.effectiveTargetFps() >= cfg.minFps );
			CHECK( pacer.effectiveTargetFps() <= cfg.maxFps );
		}
		CHECK( pacer.effectiveTargetFps() > loweredFps );
	}

	// D. Unlocked mode
	{
		FramePacerConfig cfg{};
		cfg.mode = FramePacerMode::Unlocked;
		FramePacer pacer( cfg );
		CHECK_NEAR( pacer.effectiveTargetFps(), 0.0, 1e-12 );
		CHECK( pacer.paceToNextFrame() == 0ull );
		CHECK( !pacer.requiresDeterministicDrain() );
		const FrameStep s = pacer.advanceAt( 1000000000ull );
		CHECK( !s.overBudget );
	}

	// E. Live FixedLock monotonic pacing at 120 Hz and 60 Hz
	{
		FramePacerConfig cfg120{};
		cfg120.mode = FramePacerMode::FixedLock;
		cfg120.targetFps = 120.0;
		cfg120.spinTailUs = 150.0;
		cfg120.enableVsyncPhaseLock = true;
		FramePacer pacer120( cfg120 );

		for ( uint32_t i = 0u; i < 12u; ++i ) {
			(void)pacer120.advance();
			(void)pacer120.paceToNextFrame();
		}
		const FramePacerStats st120 = pacer120.telemetry();
		CHECK( st120.p50Ms >= 7.0 && st120.p50Ms <= 11.5 );

		FramePacerConfig cfg60 = cfg120;
		cfg60.targetFps = 60.0;
		FramePacer pacer60( cfg60 );
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			(void)pacer60.advance();
			(void)pacer60.paceToNextFrame();
		}
		const FramePacerStats st60 = pacer60.telemetry();
		CHECK( st60.p50Ms >= 14.5 && st60.p50Ms <= 22.0 );

		std::cout << "[PASS] FramePacer live pacing: 120Hz p50=" << st120.p50Ms << " ms (p95=" << st120.p95Ms
				  << " ms, jitter=" << st120.jitterMs << " ms), 60Hz p50=" << st60.p50Ms
				  << " ms (p95=" << st60.p95Ms << " ms, jitter=" << st60.jitterMs << " ms)\n";
	}

	// F. Regression: FramePacer::configure() rejects invalid configs without mutating live config/state
	{
		FramePacerConfig good{};
		good.mode = FramePacerMode::FixedLock;
		good.targetFps = 90.0;
		good.captureFps = 60.0;
		good.frameHistoryWindow = 64u;
		FramePacer pacer( good );
		(void)pacer.advanceAt( 1000000000ull );
		(void)pacer.advanceAt( 1011111111ull );
		(void)pacer.advanceAt( 1022222222ull );
		CHECK( pacer.frameIndex() == 3u );

		FramePacerConfig badCapture = good;
		badCapture.captureFps = 0.0;
		CHECK( !pacer.configure( badCapture ) );

		FramePacerConfig badTarget = good;
		badTarget.targetFps = 0.0;
		CHECK( !pacer.configure( badTarget ) );

		FramePacerConfig badMaxDt = good;
		badMaxDt.maxDtSec = -0.1;
		CHECK( !pacer.configure( badMaxDt ) );

		FramePacerConfig badSpin = good;
		badSpin.spinTailUs = -5.0;
		CHECK( !pacer.configure( badSpin ) );

		FramePacerConfig badBounds = good;
		badBounds.minFps = 120.0;
		badBounds.maxFps = 60.0;
		CHECK( !pacer.configure( badBounds ) );

		FramePacerConfig badNan = good;
		badNan.targetFps = std::numeric_limits<double>::quiet_NaN();
		CHECK( !pacer.configure( badNan ) );

		// Live config and frame counter must remain completely intact!
		CHECK( pacer.config() == good );
		CHECK( pacer.frameIndex() == 3u );
		CHECK_NEAR( pacer.effectiveTargetFps(), 90.0, 1e-12 );
	}

	// G. Regression: Deterministic paced ProMotionAdaptive (no downward ratchet, full recovery),
	//    oversleep overBudget accounting, phase re-anchoring, and concurrent const telemetry() readers.
	{
		// G1: 60 Hz ProMotionAdaptive with 0.5 ms light work & 0 jitter stays locked at exact 60.0 Hz.
		FramePacerConfig cfg60{};
		cfg60.mode = FramePacerMode::ProMotionAdaptive;
		cfg60.targetFps = 60.0;
		cfg60.minFps = 30.0;
		cfg60.maxFps = 120.0;
		cfg60.enableVsyncPhaseLock = true;
		FramePacer p60( cfg60 );
		uint64_t tNs = 1000000000ull;
		for ( uint32_t i = 0u; i < 60u; ++i ) {
			(void)p60.advanceAt( tNs );
			tNs += 500000ull; // 0.5 ms busy work
			tNs += p60.paceAt( tNs, 0ull );
		}
		CHECK_NEAR( p60.effectiveTargetFps(), 60.0, 1e-9 );

		// G2: 120 Hz ProMotionAdaptive after heavy 25 ms hitch + 200 light 1 ms frames with 1-5 us jitter
		//     must recover all the way back to 120.0 Hz (never trapped at lowered FPS!).
		FramePacerConfig cfg120{};
		cfg120.mode = FramePacerMode::ProMotionAdaptive;
		cfg120.targetFps = 120.0;
		cfg120.minFps = 30.0;
		cfg120.maxFps = 120.0;
		cfg120.enableVsyncPhaseLock = true;
		cfg120.frameHistoryWindow = 64u;
		FramePacer p120( cfg120 );
		tNs = 1000000000ull;
		(void)p120.advanceAt( tNs );
		for ( uint32_t h = 0u; h < 6u; ++h ) {
			tNs += 25000000ull; // 25 ms heavy hitch
			tNs += p120.paceAt( tNs, 0ull );
			(void)p120.advanceAt( tNs );
		}
		const double droppedFps = p120.effectiveTargetFps();
		CHECK( droppedFps <= 65.0 && droppedFps >= 30.0 );
		for ( uint32_t f = 0u; f < 120u; ++f ) {
			tNs += 1000000ull; // 1.0 ms light work
			const uint64_t jitterNs = ( ( f & 1u ) == 0u ) ? 5000ull : 1000ull;
			tNs += p120.paceAt( tNs, jitterNs );
			(void)p120.advanceAt( tNs );
		}
		CHECK_NEAR( p120.effectiveTargetFps(), 120.0, 1e-6 );

		// G3: Oversleep by 40 ms past deadline in FixedLock must report overBudget == true & count == 1.
		FramePacerConfig cfgOver{};
		cfgOver.mode = FramePacerMode::FixedLock;
		cfgOver.targetFps = 60.0;
		cfgOver.enableVsyncPhaseLock = true;
		FramePacer pOver( cfgOver );
		tNs = 1000000000ull;
		(void)pOver.advanceAt( tNs );
		tNs += 2000000ull;						 // 2 ms work (under budget)
		tNs += pOver.paceAt( tNs, 40000000ull ); // OS scheduler oversleeps 40 ms!
		const FrameStep afterOversleep = pOver.advanceAt( tNs );
		CHECK( afterOversleep.overBudget == true );
		CHECK( pOver.telemetry().overBudgetCount == 1u );

		// G4: Phase re-anchoring on adaptive downshift at t = 10 s must not truncate the next period.
		FramePacer pPhase( cfg120 );
		tNs = 0ull;
		(void)pPhase.advanceAt( tNs );
		for ( uint32_t i = 0u; i < 1200u; ++i ) {
			tNs += 1000000ull;
			tNs += pPhase.paceAt( tNs, 0ull );
			(void)pPhase.advanceAt( tNs );
		}
		const uint64_t tOver = tNs + 15000000ull; // 15 ms overrun at ~10 s uptime
		(void)pPhase.advanceAt( tOver );
		const uint64_t newPeriodNs = pPhase.targetFramePeriodNs();
		const uint64_t waitedNs = pPhase.paceAt( tOver, 0ull );
		CHECK( waitedNs == newPeriodNs );

		// G5: Concurrent const telemetry() readers (no mutable scratchSort_ race).
		const FramePacerStats expectedStats = p120.telemetry();
		std::array<std::thread, 4> readers{};
		std::atomic<uint32_t> readerMismatches{ 0u };
		for ( uint32_t r = 0u; r < 4u; ++r ) {
			readers[r] = std::thread( [&]() {
				for ( uint32_t k = 0u; k < 200u; ++k ) {
					const FramePacerStats got = p120.telemetry();
					if ( std::fabs( got.p50Ms - expectedStats.p50Ms ) > 1e-12 ||
						 std::fabs( got.p95Ms - expectedStats.p95Ms ) > 1e-12 ||
						 std::fabs( got.p99Ms - expectedStats.p99Ms ) > 1e-12 ) {
						readerMismatches.fetch_add( 1u, std::memory_order_relaxed );
					}
				}
			} );
		}
		for ( auto& th : readers ) {
			th.join();
		}
		CHECK( readerMismatches.load() == 0u );
	}

	// H. Regression: Live wall-clock ProMotionAdaptive (advance() + paceToNextFrame()) recovers
	//    cleanly from ~60 Hz back up to ~120 Hz once heavy load subsides!
	{
		FramePacerConfig cfgLive{};
		cfgLive.mode = FramePacerMode::ProMotionAdaptive;
		cfgLive.targetFps = 120.0;
		cfgLive.minFps = 30.0;
		cfgLive.maxFps = 120.0;
		cfgLive.spinTailUs = 150.0;
		cfgLive.enableVsyncPhaseLock = true;
		cfgLive.frameHistoryWindow = 32u; // recoverFrames = 4
		FramePacer pLive( cfgLive );

		// Heavy phase: ~18 ms simulated busy work drives ProMotion down near ~60 Hz.
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			(void)pLive.advance();
			std::this_thread::sleep_for( std::chrono::milliseconds( 18 ) );
			(void)pLive.paceToNextFrame();
		}
		const double loweredLiveFps = pLive.effectiveTargetFps();
		CHECK( loweredLiveFps <= 75.0 && loweredLiveFps >= 30.0 );

		// Light phase: near-zero busy work under live paceToNextFrame() recovers back to ~120 Hz.
		for ( uint32_t i = 0u; i < 48u; ++i ) {
			(void)pLive.advance();
			(void)pLive.paceToNextFrame();
		}
		const double recoveredLiveFps = pLive.effectiveTargetFps();
		CHECK( recoveredLiveFps > loweredLiveFps + 30.0 );
		CHECK( recoveredLiveFps >= 115.0 && recoveredLiveFps <= 120.0 );

		std::cout << "[PASS] Live-paced ProMotionAdaptive recovery: lowered=" << loweredLiveFps
				  << " Hz -> recovered=" << recoveredLiveFps << " Hz (0 downward ratchet)\n";
	}

	// Regression: GPU-bound workload where GPU wait happens BEFORE advance() (e.g. beginFrame() stall).
	// ProMotionAdaptive MUST downshift cleanly to ~40 Hz under 25 ms GPU frames (1 ms CPU encode)
	// and recover back to 120 Hz once GPU load drops!
	{
		FramePacerConfig gpuCfg{};
		gpuCfg.mode = FramePacerMode::ProMotionAdaptive;
		gpuCfg.targetFps = 120.0;
		gpuCfg.minFps = 30.0;
		gpuCfg.maxFps = 120.0;
		gpuCfg.frameHistoryWindow = 32u;
		FramePacer pGpu( gpuCfg );

		uint64_t t = 1000000000ull;
		// First frame: 1 ms CPU work
		(void)pGpu.advanceAt( t );
		t += 1000000ull;
		t += pGpu.paceAt( t, 0ull );

		// 40 GPU-bound frames: 24 ms GPU wait BEFORE advanceAt() + 1 ms CPU encode
		for ( uint32_t i = 0u; i < 40u; ++i ) {
			t += 24000000ull; // GPU stall in beginFrame() before advanceAt()
			(void)pGpu.advanceAt( t );
			t += 1000000ull; // 1 ms CPU encode
			t += pGpu.paceAt( t, 0ull );
		}
		const double gpuDownFps = pGpu.effectiveTargetFps();
		CHECK( gpuDownFps <= 45.0 && gpuDownFps >= 35.0 );

		// 64 light frames: 0 ms GPU wait + 1 ms CPU encode -> must recover cleanly to 120 Hz
		for ( uint32_t i = 0u; i < 64u; ++i ) {
			(void)pGpu.advanceAt( t );
			t += 1000000ull;
			t += pGpu.paceAt( t, 0ull );
		}
		const double gpuUpFps = pGpu.effectiveTargetFps();
		CHECK( gpuUpFps >= 119.5 && gpuUpFps <= 120.0 );

		std::cout << "[PASS] GPU-bound ProMotionAdaptive (pre-advance GPU stall): 120 Hz -> " << gpuDownFps
				  << " Hz (25 ms GPU) -> " << gpuUpFps << " Hz recovery\n";
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testMirroredConfigs();

		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device != nil ) {
			std::cout << "[INFO] Running live Metal GPU suite on: " << device.name.UTF8String << "\n";
			testConcurrent18CoreUploadAndGpuReadback( device );
			testAsyncComputeGraphicsHandoff( device );
			testOverflowRetirementTimeoutAndZeroAlloc( device );
			testFramePacerModesAndTelemetry( device );
		}

		if ( gFailures != 0 ) {
			std::cerr << "[FAIL] FrameSyncAndPacerTest finished with " << gFailures << " failure(s)\n";
			return 1;
		}
		std::cout << "[PASS] All FrameSyncAndPacerTest checks passed!\n";
		return 0;
	}
}
