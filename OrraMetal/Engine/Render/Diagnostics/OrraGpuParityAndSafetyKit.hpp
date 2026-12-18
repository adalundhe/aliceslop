#pragma once

// ============================================================================
// OrraGpuParityAndSafetyKit.hpp — Pillars #7 & #8:
//   - Strict Engine-Only Configuration (OrraGpuParityAndSafetyKitConfig)
//   - Component A: OrraGpuDiagnosticBuffer (In-Shader GPU Assert / NaN Trap Ring)
//   - Component B: OrraParityHarness (100%-Element Differential Oracle) +
//                  ScopedThreadLocalAllocCounter (Driver-Thread-Isolated 0-Alloc)
//   - Component C: OrraGpuStagingArena<T> (256B-Aligned MTLSharedEvent Ring)
//   - Component D: OrraBudgetedGpuAllocator (Pre-Allocation Hard VRAM Cap)
//   - Component E: OrraDualQueueSyncScope (Upfront-Validated RAII MTLEvent Epoch)
//   - Component F: OrraSafeBindlessPool (ABA-Safe Atomic Free-List +
//                  Clear-Before-Publish ARC + Optional MTLResidencySet Batching)
//
// Compiles cleanly in BOTH pure C++20 (-x c++ -std=c++20 -Wall -Wextra -Werror)
// AND Objective-C++ (-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror).
// 100% engine-generic.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/Diagnostics/OrraSharedMath.h"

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
#include <iomanip>
#include <iterator>
#include <limits>
#include <memory>
#include <os/lock.h>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::diag {

// ============================================================================
// Strict Engine-Only Configuration Schema
//   Engine/Config/Render/Diagnostics/orra_gpu_parity_and_safety_kit_config.json
// ============================================================================

struct OrraGpuParityAndSafetyKitConfig {
	static constexpr uint32_t kMaxBindlessIndexAbi = 0x00FFFFFFu; // 24-bit handle index ceiling

	bool enabled = true;
	uint32_t diagRingCapacity = 1024u;
	uint32_t defaultVramBudgetMiB = 512u;
	uint32_t stagingRingSlots = 4u;
	uint32_t maxBindlessSlots = 4096u;
	float defaultParityAbsTol = 1.0e-6f;
	float defaultParityRelTol = 1.0e-5f;
	bool failOnNonFinite = true;
	bool enableResidencySet = true;

	[[nodiscard]] bool operator==( const OrraGpuParityAndSafetyKitConfig& ) const noexcept = default;

	[[nodiscard]] constexpr uint64_t defaultVramBudgetBytes() const noexcept {
		return enabled ? ( static_cast<uint64_t>( defaultVramBudgetMiB ) * 1024ull * 1024ull ) : 0ull;
	}

	[[nodiscard]] constexpr size_t diagRingBytes() const noexcept {
		return enabled ? ( sizeof( GpuDiagRingHeader ) +
						   static_cast<size_t>( diagRingCapacity ) * sizeof( GpuDiagEvent ) )
					   : 0u;
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraGpuParityAndSafetyKitConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		OrraGpuParityAndSafetyKitConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.diagRingCapacity = r.requireUint( "diag_ring_capacity", 1u, 1048576u );
		cfg.defaultVramBudgetMiB = r.requireUint( "default_vram_budget_mib", 1u, 1048576u );
		cfg.stagingRingSlots = r.requireUint( "staging_ring_slots", 2u, 64u );
		cfg.maxBindlessSlots = r.requireUint( "max_bindless_slots", 1u, kMaxBindlessIndexAbi );
		cfg.defaultParityAbsTol = r.requireFloat( "default_parity_abs_tol", 0.0f, 1.0f );
		cfg.defaultParityRelTol = r.requireFloat( "default_parity_rel_tol", 0.0f, 1.0f );
		cfg.failOnNonFinite = r.requireBool( "fail_on_non_finite" );
		cfg.enableResidencySet = r.requireBool( "enable_residency_set" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraGpuParityAndSafetyKitConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraGpuParityAndSafetyKitConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraGpuParityAndSafetyKitConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraGpuParityAndSafetyKitConfig>(
			"Render/Diagnostics/OrraGpuParityAndSafetyKit" );
	}
};

// ============================================================================
// Component A: OrraGpuDiagnosticBuffer
//   - Maps fileId -> original source file path
//   - Resets GPU ring header via zero-alloc shared write or GPU blit fill
//   - Drains GPU events into rich formatted diagnostics & strict RFC 8259 JSON
// ============================================================================

namespace detail {

[[nodiscard]] inline std::string escapeJsonString( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() + 8u );
	for ( const unsigned char ch : sv ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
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
				if ( ch < 0x20u ) {
					char buf[8];
					std::snprintf( buf, sizeof( buf ), "\\u%04x", static_cast<unsigned int>( ch ) );
					out.append( buf );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string formatDiagFloatText( float v ) {
	if ( std::isnan( v ) ) {
		return "NaN";
	}
	if ( std::isinf( v ) ) {
		return std::signbit( v ) ? "-Inf" : "+Inf";
	}
	std::ostringstream oss;
	oss << std::setprecision( 7 ) << v;
	return oss.str();
}

[[nodiscard]] inline std::string formatHexU32( uint32_t v ) {
	char buf[16];
	std::snprintf( buf, sizeof( buf ), "0x%08x", v );
	return std::string( buf );
}

[[nodiscard]] inline std::string_view gpuDiagKindTag( GpuDiagKind kind, uint32_t code ) noexcept {
	switch ( kind ) {
		case GpuDiagKind::AssertFailed:
			return "[GPU ASSERT]";
		case GpuDiagKind::NonFiniteFloat:
			if ( code == 2u ) {
				return "[GPU +Inf]";
			}
			if ( code == 3u ) {
				return "[GPU -Inf]";
			}
			return "[GPU NaN]";
		case GpuDiagKind::OutOfBounds:
			return "[GPU OOB]";
		case GpuDiagKind::Trace:
			return "[GPU TRACE]";
	}
	return "[GPU DIAG]";
}

[[nodiscard]] inline std::string_view gpuDiagKindName( GpuDiagKind kind ) noexcept {
	switch ( kind ) {
		case GpuDiagKind::AssertFailed:
			return "AssertFailed";
		case GpuDiagKind::NonFiniteFloat:
			return "NonFiniteFloat";
		case GpuDiagKind::OutOfBounds:
			return "OutOfBounds";
		case GpuDiagKind::Trace:
			return "Trace";
	}
	return "Unknown";
}

} // namespace detail

struct DecodedGpuDiagEvent {
	GpuDiagKind kind = GpuDiagKind::Trace;
	uint32_t fileId = 0u;
	uint32_t line = 0u;
	uint32_t code = 0u;
	uint32_t threadX = 0u;
	uint32_t threadY = 0u;
	uint32_t threadZ = 0u;
	uint32_t frameIndex = 0u;
	float value0 = 0.0f;
	float value1 = 0.0f;
	uint32_t aux0 = 0u;
	uint32_t aux1 = 0u;
	std::string filePath{};
	std::string formatted{};
};

struct GpuDiagDrainReport {
	GpuDiagRingHeader header{};
	uint32_t recordedCount = 0u;
	uint32_t overflowCount = 0u;
	std::vector<DecodedGpuDiagEvent> events{};

	[[nodiscard]] bool hasErrors() const noexcept {
		return header.assertCount > 0u || header.nonFiniteCount > 0u || header.outOfBoundsCount > 0u ||
			   overflowCount > 0u;
	}

	[[nodiscard]] bool hasNonFinite() const noexcept { return header.nonFiniteCount > 0u; }

	[[nodiscard]] std::string toText() const {
		std::ostringstream oss;
		for ( size_t i = 0u; i < events.size(); ++i ) {
			if ( i > 0u ) {
				oss << '\n';
			}
			oss << events[i].formatted;
		}
		if ( overflowCount > 0u ) {
			if ( !events.empty() ) {
				oss << '\n';
			}
			oss << "[GPU DIAG OVERFLOW] dropped=" << overflowCount << " capacity=" << header.capacity;
		}
		return oss.str();
	}

	// Strict RFC 8259 JSON export (never emits raw NaN/Inf JSON tokens!).
	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"frame_index\": " << header.frameIndex << ",\n";
		oss << "  \"enabled\": " << ( header.enabled != 0u ? "true" : "false" ) << ",\n";
		oss << "  \"capacity\": " << header.capacity << ",\n";
		oss << "  \"write_index\": " << header.writeIndex << ",\n";
		oss << "  \"recorded_count\": " << recordedCount << ",\n";
		oss << "  \"overflow_count\": " << overflowCount << ",\n";
		oss << "  \"assert_count\": " << header.assertCount << ",\n";
		oss << "  \"non_finite_count\": " << header.nonFiniteCount << ",\n";
		oss << "  \"out_of_bounds_count\": " << header.outOfBoundsCount << ",\n";
		oss << "  \"events\": [";
		for ( size_t i = 0u; i < events.size(); ++i ) {
			const DecodedGpuDiagEvent& ev = events[i];
			oss << ( i == 0u ? "\n" : ",\n" );
			oss << "    {\n";
			oss << "      \"kind\": \"" << detail::gpuDiagKindName( ev.kind ) << "\",\n";
			oss << "      \"file_id\": " << ev.fileId << ",\n";
			oss << "      \"file\": \"" << detail::escapeJsonString( ev.filePath ) << "\",\n";
			oss << "      \"line\": " << ev.line << ",\n";
			oss << "      \"code\": " << ev.code << ",\n";
			oss << "      \"thread\": [" << ev.threadX << ", " << ev.threadY << ", " << ev.threadZ << "],\n";
			oss << "      \"frame_index\": " << ev.frameIndex << ",\n";
			oss << "      \"val0\": ";
			if ( std::isfinite( ev.value0 ) ) {
				oss << std::setprecision( 7 ) << ev.value0;
			} else {
				oss << "null";
			}
			oss << ",\n";
			oss << "      \"val0_text\": \"" << detail::formatDiagFloatText( ev.value0 ) << "\",\n";
			oss << "      \"val1\": ";
			if ( std::isfinite( ev.value1 ) ) {
				oss << std::setprecision( 7 ) << ev.value1;
			} else {
				oss << "null";
			}
			oss << ",\n";
			oss << "      \"val1_text\": \"" << detail::formatDiagFloatText( ev.value1 ) << "\",\n";
			oss << "      \"aux0_hex\": \"" << detail::formatHexU32( ev.aux0 ) << "\",\n";
			oss << "      \"aux1_hex\": \"" << detail::formatHexU32( ev.aux1 ) << "\",\n";
			oss << "      \"formatted\": \"" << detail::escapeJsonString( ev.formatted ) << "\"\n";
			oss << "    }";
		}
		if ( !events.empty() ) {
			oss << "\n  ";
		}
		oss << "]\n}\n";
		return oss.str();
	}
};

class OrraGpuDiagnosticBuffer {
	OrraGpuParityAndSafetyKitConfig cfg_{};
	bool initialized_ = false;
	uint32_t capacity_ = 0u;
	uint32_t nextAutoFileId_ = 1u;
	std::unordered_map<uint32_t, std::string> fileIdToPath_{};
	std::unordered_map<std::string, uint32_t> pathToFileId_{};

	// Pure C++20 host backing for CPU-side shared-code testing and -x c++ builds.
	GpuDiagRingHeader hostHeader_{};
	std::vector<GpuDiagEvent> hostEvents_{};

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLBuffer> headerBuf_ = nil;
	id<MTLBuffer> eventsBuf_ = nil;
	size_t gpuAllocatedBytes_ = 0u;
#endif

public:
	OrraGpuDiagnosticBuffer() = default;
	OrraGpuDiagnosticBuffer( const OrraGpuDiagnosticBuffer& ) = delete;
	OrraGpuDiagnosticBuffer& operator=( const OrraGpuDiagnosticBuffer& ) = delete;

	uint32_t registerFile( std::string_view filePath ) {
		std::string key( filePath );
		if ( const auto it = pathToFileId_.find( key ); it != pathToFileId_.end() ) {
			return it->second;
		}
		while ( fileIdToPath_.contains( nextAutoFileId_ ) ) {
			++nextAutoFileId_;
		}
		const uint32_t assigned = nextAutoFileId_++;
		fileIdToPath_.emplace( assigned, key );
		pathToFileId_.emplace( std::move( key ), assigned );
		return assigned;
	}

	void registerFileWithId( uint32_t fileId, std::string_view filePath ) {
		std::string pathStr( filePath );
		fileIdToPath_[fileId] = pathStr;
		pathToFileId_[std::move( pathStr )] = fileId;
		if ( fileId >= nextAutoFileId_ ) {
			nextAutoFileId_ = fileId + 1u;
		}
	}

	[[nodiscard]] std::string resolveFilePath( uint32_t fileId ) const {
		if ( const auto it = fileIdToPath_.find( fileId ); it != fileIdToPath_.end() ) {
			return it->second;
		}
		return "<unregistered fileId=" + std::to_string( fileId ) + ">";
	}

	void initialize( const OrraGpuParityAndSafetyKitConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = true;
		hostHeader_ = GpuDiagRingHeader{};
		hostEvents_.clear();
		capacity_ = cfg.enabled ? cfg.diagRingCapacity : 0u;
		if ( cfg.enabled && capacity_ > 0u ) {
			hostEvents_.assign( capacity_, GpuDiagEvent{} );
			resetHost( 0u );
		}
	}

	void resetHost( uint32_t frameIndex = 0u ) noexcept {
		hostHeader_.writeIndex = 0u;
		hostHeader_.capacity = capacity_;
		hostHeader_.overflowCount = 0u;
		hostHeader_.enabled = ( cfg_.enabled && capacity_ > 0u ) ? 1u : 0u;
		hostHeader_.assertCount = 0u;
		hostHeader_.nonFiniteCount = 0u;
		hostHeader_.outOfBoundsCount = 0u;
		hostHeader_.frameIndex = frameIndex;
	}

	[[nodiscard]] GpuDiagRingHeader* hostHeaderPtr() noexcept { return &hostHeader_; }
	[[nodiscard]] GpuDiagEvent* hostEventsPtr() noexcept {
		return hostEvents_.empty() ? nullptr : hostEvents_.data();
	}

	[[nodiscard]] GpuDiagDrainReport drainFromMemory( const GpuDiagRingHeader& hdr,
													  std::span<const GpuDiagEvent> evSpan ) const {
		GpuDiagDrainReport rep{};
		rep.header = hdr;
		const uint32_t safeCap =
			std::min<uint32_t>( hdr.capacity, static_cast<uint32_t>( evSpan.size() ) );
		rep.recordedCount = std::min<uint32_t>( hdr.writeIndex, safeCap );
		rep.overflowCount = hdr.overflowCount;
		rep.events.reserve( rep.recordedCount );

		for ( uint32_t i = 0u; i < rep.recordedCount; ++i ) {
			const GpuDiagEvent& raw = evSpan[i];
			DecodedGpuDiagEvent dec{};
			dec.kind = static_cast<GpuDiagKind>( raw.kind );
			dec.fileId = raw.fileId;
			dec.line = raw.line;
			dec.code = raw.code;
			dec.threadX = raw.threadX;
			dec.threadY = raw.threadY;
			dec.threadZ = raw.threadZ;
			dec.frameIndex = raw.frameIndex;
			dec.value0 = raw.value0;
			dec.value1 = raw.value1;
			dec.aux0 = raw.aux0;
			dec.aux1 = raw.aux1;
			dec.filePath = resolveFilePath( raw.fileId );

			std::ostringstream oss;
			oss << detail::gpuDiagKindTag( dec.kind, dec.code ) << ' ' << dec.filePath << ':' << dec.line
				<< " thread=(" << dec.threadX << ',' << dec.threadY << ',' << dec.threadZ << ") val0="
				<< detail::formatDiagFloatText( dec.value0 ) << " val1="
				<< detail::formatDiagFloatText( dec.value1 ) << " code=" << dec.code;
			dec.formatted = oss.str();
			rep.events.push_back( std::move( dec ) );
		}
		return rep;
	}

	[[nodiscard]] GpuDiagDrainReport drainHost() const {
		return drainFromMemory( hostHeader_,
								std::span<const GpuDiagEvent>( hostEvents_.data(), hostEvents_.size() ) );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }

#ifdef __OBJC__
	void releaseMetalResources() noexcept {
		device_ = nil;
		headerBuf_ = nil;
		eventsBuf_ = nil;
		gpuAllocatedBytes_ = 0u;
	}

	bool initializeMetal( id<MTLDevice> device, const OrraGpuParityAndSafetyKitConfig& cfg ) {
		releaseMetalResources();
		initialize( cfg );
		if ( !cfg.enabled || device == nil ) {
			return true;
		}
		device_ = device;
		const size_t hdrBytes = sizeof( GpuDiagRingHeader );
		const size_t evBytes = std::max<size_t>( 1u, static_cast<size_t>( capacity_ ) ) * sizeof( GpuDiagEvent );
		headerBuf_ = [device_ newBufferWithLength:hdrBytes options:MTLResourceStorageModeShared];
		eventsBuf_ = [device_ newBufferWithLength:evBytes options:MTLResourceStorageModeShared];
		if ( headerBuf_ == nil || eventsBuf_ == nil ) {
			releaseMetalResources();
			return false;
		}
		headerBuf_.label = @"OrraDiag.RingHeader";
		eventsBuf_.label = @"OrraDiag.RingEvents";
		std::memset( eventsBuf_.contents, 0, evBytes );
		gpuAllocatedBytes_ = hdrBytes + evBytes;
		resetForFrame( 0u );
		return true;
	}

	// Zero-allocation direct shared-memory reset (for idle buffer before dispatch).
	void resetForFrame( uint32_t frameIndex = 0u ) noexcept {
		resetHost( frameIndex );
		if ( headerBuf_ != nil && headerBuf_.contents != nullptr ) {
			std::memcpy( headerBuf_.contents, &hostHeader_, sizeof( GpuDiagRingHeader ) );
		}
	}

	// Zero-allocation GPU-timeline blit reset clearing all atomic counters while preserving
	// capacity (offset 4), enabled (offset 12), and frameIndex (offset 28).
	void encodeResetBlit( id<MTLCommandBuffer> cmd ) noexcept {
		if ( !cfg_.enabled || cmd == nil || headerBuf_ == nil ) {
			return;
		}
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return;
		}
		blit.label = @"OrraDiag.ResetRingCounters";
		[blit fillBuffer:headerBuf_ range:NSMakeRange( 0u, 4u ) value:0u];   // writeIndex
		[blit fillBuffer:headerBuf_ range:NSMakeRange( 8u, 4u ) value:0u];   // overflowCount
		[blit fillBuffer:headerBuf_ range:NSMakeRange( 16u, 12u ) value:0u]; // assert/nonFinite/oob counts
		[blit endEncoding];
	}

	void bindToComputeEncoder( id<MTLComputeCommandEncoder> enc, uint32_t headerBufIdx,
							   uint32_t eventsBufIdx ) const noexcept {
		if ( !cfg_.enabled || enc == nil || headerBuf_ == nil || eventsBuf_ == nil ) {
			return;
		}
		[enc setBuffer:headerBuf_ offset:0u atIndex:headerBufIdx];
		[enc setBuffer:eventsBuf_ offset:0u atIndex:eventsBufIdx];
	}

	[[nodiscard]] GpuDiagDrainReport drainGpu() const {
		if ( !cfg_.enabled || headerBuf_ == nil || eventsBuf_ == nil ) {
			return GpuDiagDrainReport{};
		}
		GpuDiagRingHeader hdr{};
		std::memcpy( &hdr, headerBuf_.contents, sizeof( hdr ) );
		const auto* evPtr = static_cast<const GpuDiagEvent*>( eventsBuf_.contents );
		return drainFromMemory( hdr, std::span<const GpuDiagEvent>( evPtr, capacity_ ) );
	}

	[[nodiscard]] id<MTLBuffer> headerBuffer() const noexcept { return headerBuf_; }
	[[nodiscard]] id<MTLBuffer> eventsBuffer() const noexcept { return eventsBuf_; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
#endif // __OBJC__
};

// ============================================================================
// Component B: OrraParityHarness + ScopedThreadLocalAllocCounter
//   - 100%-element differential verification (NEVER stride-subsamples!)
//   - Immediate failure on ANY NaN/Inf in either CPU or GPU output
//   - Exact maxAbsErr, maxRelErr, rmsErr, maxUlpDiff, firstFailureIndex, passed
//   - Thread-local C++ heap allocation counter immune to background GPU threads
// ============================================================================

struct OrraThreadLocalAllocState {
	bool tracking = false;
	uint64_t allocCount = 0ull;
	uint64_t allocBytes = 0ull;
};

[[nodiscard]] inline OrraThreadLocalAllocState& threadLocalAllocState() noexcept {
	thread_local OrraThreadLocalAllocState state{};
	return state;
}

inline void recordThreadLocalHeapAlloc( std::size_t bytes ) noexcept {
	auto& st = threadLocalAllocState();
	if ( st.tracking ) {
		++st.allocCount;
		st.allocBytes += static_cast<uint64_t>( bytes );
	}
}

class ScopedThreadLocalAllocCounter {
	uint64_t startCount_ = 0ull;
	uint64_t startBytes_ = 0ull;
	bool prevTracking_ = false;
	bool active_ = true;

public:
	ScopedThreadLocalAllocCounter() noexcept {
		auto& st = threadLocalAllocState();
		prevTracking_ = st.tracking;
		startCount_ = st.allocCount;
		startBytes_ = st.allocBytes;
		st.tracking = true;
	}
	ScopedThreadLocalAllocCounter( const ScopedThreadLocalAllocCounter& ) = delete;
	ScopedThreadLocalAllocCounter& operator=( const ScopedThreadLocalAllocCounter& ) = delete;
	~ScopedThreadLocalAllocCounter() noexcept { stop(); }

	void stop() noexcept {
		if ( active_ ) {
			threadLocalAllocState().tracking = prevTracking_;
			active_ = false;
		}
	}

	[[nodiscard]] uint64_t allocCount() const noexcept {
		return threadLocalAllocState().allocCount - startCount_;
	}

	[[nodiscard]] uint64_t allocBytes() const noexcept {
		return threadLocalAllocState().allocBytes - startBytes_;
	}
};

struct ParityTolerance {
	double absTol = 1.0e-6;
	double relTol = 1.0e-5;
	uint64_t maxUlp = 0ull; // 0 = report maxUlpDiff without ULP gating; > 0 = enforce ULP <= maxUlp
	bool failOnNonFinite = true;
};

struct ParityReport {
	bool passed = true;
	bool sizeMismatch = false;
	size_t elementsScanned = 0u;
	size_t failureCount = 0u;
	size_t nonFiniteCount = 0u;
	size_t firstFailureIndex = std::numeric_limits<size_t>::max();
	double maxAbsErr = 0.0;
	double maxRelErr = 0.0;
	double rmsErr = 0.0;
	uint64_t maxUlpDiff = 0ull;
	double firstFailureCpuValue = 0.0;
	double firstFailureGpuValue = 0.0;

	[[nodiscard]] std::string summary( std::string_view label = "parity" ) const {
		std::ostringstream oss;
		oss << "[" << ( passed ? "PASS" : "FAIL" ) << "] " << label << ": scanned=" << elementsScanned
			<< " failures=" << failureCount << " nonFinite=" << nonFiniteCount
			<< " maxAbsErr=" << std::scientific << std::setprecision( 3 ) << maxAbsErr
			<< " maxRelErr=" << maxRelErr << " rmsErr=" << rmsErr << " maxUlp=" << maxUlpDiff;
		if ( !passed && firstFailureIndex != std::numeric_limits<size_t>::max() ) {
			oss << " firstFailIdx=" << firstFailureIndex << " (cpu=" << firstFailureCpuValue
				<< ", gpu=" << firstFailureGpuValue << ")";
		}
		return oss.str();
	}
};

[[nodiscard]] inline uint64_t ulpDistanceFloat( float a, float b ) noexcept {
	if ( !std::isfinite( a ) || !std::isfinite( b ) ) {
		return std::numeric_limits<uint64_t>::max();
	}
	if ( a == b ) {
		return 0ull;
	}
	auto toOrdered = []( float x ) noexcept -> uint32_t {
		const uint32_t bits = std::bit_cast<uint32_t>( x );
		return ( bits & 0x80000000u ) ? ( 0x80000000u - ( bits & 0x7FFFFFFFu ) ) : ( 0x80000000u + bits );
	};
	const uint32_t oa = toOrdered( a );
	const uint32_t ob = toOrdered( b );
	return static_cast<uint64_t>( ( oa >= ob ) ? ( oa - ob ) : ( ob - oa ) );
}

[[nodiscard]] inline uint64_t ulpDistanceDouble( double a, double b ) noexcept {
	if ( !std::isfinite( a ) || !std::isfinite( b ) ) {
		return std::numeric_limits<uint64_t>::max();
	}
	if ( a == b ) {
		return 0ull;
	}
	auto toOrdered = []( double x ) noexcept -> uint64_t {
		const uint64_t bits = std::bit_cast<uint64_t>( x );
		return ( bits & 0x8000000000000000ull ) ? ( 0x8000000000000000ull - ( bits & 0x7FFFFFFFFFFFFFFFull ) )
												: ( 0x8000000000000000ull + bits );
	};
	const uint64_t oa = toOrdered( a );
	const uint64_t ob = toOrdered( b );
	return ( oa >= ob ) ? ( oa - ob ) : ( ob - oa );
}

namespace detail {

template <class T> struct IsConstSpan : std::false_type {};
template <class T> struct IsConstSpan<std::span<const T>> : std::true_type {};

inline void accumulateScalarParity( double a, double b, uint64_t ulp, size_t elemIdx,
									const ParityTolerance& tol, ParityReport& rep, double& sumSqErr,
									size_t& finiteSamples ) noexcept {
	if ( !std::isfinite( a ) || !std::isfinite( b ) ) {
		++rep.nonFiniteCount;
		if ( tol.failOnNonFinite ) {
			if ( rep.firstFailureIndex == std::numeric_limits<size_t>::max() ) {
				rep.firstFailureIndex = elemIdx;
				rep.firstFailureCpuValue = a;
				rep.firstFailureGpuValue = b;
			}
			++rep.failureCount;
			rep.passed = false;
		}
		return;
	}

	const double absErr = std::fabs( a - b );
	const double denom = std::max( std::fabs( a ), std::fabs( b ) );
	const double relErr = ( denom > 0.0 ) ? ( absErr / denom ) : 0.0;

	rep.maxAbsErr = std::max( rep.maxAbsErr, absErr );
	rep.maxRelErr = std::max( rep.maxRelErr, relErr );
	rep.maxUlpDiff = std::max( rep.maxUlpDiff, ulp );
	sumSqErr += absErr * absErr;
	++finiteSamples;

	const double allowed = tol.absTol + tol.relTol * denom;
	const bool withinTol = ( absErr <= allowed ) && ( tol.maxUlp == 0ull || ulp <= tol.maxUlp );
	if ( !withinTol ) {
		if ( rep.firstFailureIndex == std::numeric_limits<size_t>::max() ) {
			rep.firstFailureIndex = elemIdx;
			rep.firstFailureCpuValue = a;
			rep.firstFailureGpuValue = b;
		}
		++rep.failureCount;
		rep.passed = false;
	}
}

} // namespace detail

class OrraParityHarness {
public:
	[[nodiscard]] static ParityTolerance
	toleranceFromConfig( const OrraGpuParityAndSafetyKitConfig& cfg ) noexcept {
		ParityTolerance tol{};
		tol.absTol = static_cast<double>( cfg.defaultParityAbsTol );
		tol.relTol = static_cast<double>( cfg.defaultParityRelTol );
		tol.maxUlp = 0ull;
		tol.failOnNonFinite = cfg.failOnNonFinite;
		return tol;
	}

	// Exhaustive 100%-element differential scan (ZERO stride-subsampling!).
	template <class T>
	[[nodiscard]] static ParityReport compareSpans( std::span<const T> cpuSpan, std::span<const T> gpuSpan,
													const ParityTolerance& tol = {} ) noexcept {
		ParityReport rep{};
		if ( cpuSpan.size() != gpuSpan.size() ) {
			rep.passed = false;
			rep.sizeMismatch = true;
			rep.elementsScanned = std::min( cpuSpan.size(), gpuSpan.size() );
			rep.firstFailureIndex = rep.elementsScanned;
			rep.failureCount = ( cpuSpan.size() > gpuSpan.size() ) ? ( cpuSpan.size() - gpuSpan.size() )
																   : ( gpuSpan.size() - cpuSpan.size() );
			return rep;
		}

		const size_t n = cpuSpan.size();
		rep.elementsScanned = n;
		double sumSqErr = 0.0;
		size_t finiteSamples = 0u;

		for ( size_t i = 0u; i < n; ++i ) {
			if constexpr ( std::is_same_v<T, float> ) {
				detail::accumulateScalarParity( static_cast<double>( cpuSpan[i] ),
												static_cast<double>( gpuSpan[i] ),
												ulpDistanceFloat( cpuSpan[i], gpuSpan[i] ), i, tol, rep,
												sumSqErr, finiteSamples );
			} else if constexpr ( std::is_same_v<T, double> ) {
				detail::accumulateScalarParity( cpuSpan[i], gpuSpan[i],
												ulpDistanceDouble( cpuSpan[i], gpuSpan[i] ), i, tol, rep,
												sumSqErr, finiteSamples );
			} else if constexpr ( std::is_integral_v<T> ) {
				const double a = static_cast<double>( cpuSpan[i] );
				const double b = static_cast<double>( gpuSpan[i] );
				const uint64_t diff =
					( cpuSpan[i] >= gpuSpan[i] )
						? static_cast<uint64_t>( cpuSpan[i] - gpuSpan[i] )
						: static_cast<uint64_t>( gpuSpan[i] - cpuSpan[i] );
				detail::accumulateScalarParity( a, b, diff, i, tol, rep, sumSqErr, finiteSamples );
			} else if constexpr ( std::is_same_v<T, simd_float2> ) {
				for ( int lane = 0; lane < 2; ++lane ) {
					detail::accumulateScalarParity( static_cast<double>( cpuSpan[i][lane] ),
													static_cast<double>( gpuSpan[i][lane] ),
													ulpDistanceFloat( cpuSpan[i][lane], gpuSpan[i][lane] ), i,
													tol, rep, sumSqErr, finiteSamples );
				}
			} else if constexpr ( std::is_same_v<T, simd_float3> ) {
				for ( int lane = 0; lane < 3; ++lane ) {
					detail::accumulateScalarParity( static_cast<double>( cpuSpan[i][lane] ),
													static_cast<double>( gpuSpan[i][lane] ),
													ulpDistanceFloat( cpuSpan[i][lane], gpuSpan[i][lane] ), i,
													tol, rep, sumSqErr, finiteSamples );
				}
			} else if constexpr ( std::is_same_v<T, simd_float4> ) {
				for ( int lane = 0; lane < 4; ++lane ) {
					detail::accumulateScalarParity( static_cast<double>( cpuSpan[i][lane] ),
													static_cast<double>( gpuSpan[i][lane] ),
													ulpDistanceFloat( cpuSpan[i][lane], gpuSpan[i][lane] ), i,
													tol, rep, sumSqErr, finiteSamples );
				}
			} else {
				static_assert( std::is_floating_point_v<T> || std::is_integral_v<T>,
							   "OrraParityHarness::compareSpans supports float, double, integral, and "
							   "simd_float2/3/4 types" );
			}
		}

		rep.rmsErr = ( finiteSamples > 0u ) ? std::sqrt( sumSqErr / static_cast<double>( finiteSamples ) ) : 0.0;
		return rep;
	}

	template <class CpuRange, class GpuRange>
		requires( !detail::IsConstSpan<std::remove_cvref_t<CpuRange>>::value ||
				  !detail::IsConstSpan<std::remove_cvref_t<GpuRange>>::value ) &&
				requires( const CpuRange& a, const GpuRange& b ) {
					std::data( a );
					std::size( a );
					std::data( b );
					std::size( b );
				}
	[[nodiscard]] static ParityReport compareSpans( const CpuRange& cpuRange, const GpuRange& gpuRange,
													const ParityTolerance& tol = {} ) noexcept {
		using ElemA = std::remove_cv_t<std::remove_pointer_t<decltype( std::data( cpuRange ) )>>;
		using ElemB = std::remove_cv_t<std::remove_pointer_t<decltype( std::data( gpuRange ) )>>;
		static_assert( std::is_same_v<ElemA, ElemB>,
					   "CPU and GPU ranges must have identical element types" );
		return compareSpans<ElemA>( std::span<const ElemA>( std::data( cpuRange ), std::size( cpuRange ) ),
									std::span<const ElemA>( std::data( gpuRange ), std::size( gpuRange ) ),
									tol );
	}
};

// ============================================================================
// Component C: OrraGpuStagingArena<T>
//   - Pre-allocates N 256-byte-aligned ring slices in ONE contiguous buffer
//   - Hardware MTLSharedEvent monotonic 64-bit completion tickets
//   - ZERO addCompletedHandler blocks, ZERO steady-state CPU heap allocations
//   - Immune to back-to-back pre-commit encodes overwriting offset 0
//   - Pure C++20 host ring simulator available for -x c++ builds
// ============================================================================

template <class T> class OrraGpuStagingArena {
	static_assert( std::is_trivially_copyable_v<T>,
				   "OrraGpuStagingArena<T> requires a trivially copyable POD payload type" );

public:
	static constexpr size_t kSliceAlignmentBytes = 256u;

	struct HostSlice {
		T* cpuPtr = nullptr;
		size_t byteOffset = 0u;
		size_t count = 0u;
		uint32_t slotIndex = UINT32_MAX;
		uint64_t ticket = 0ull;
		bool waitedForGpu = false;
		bool valid = false;
	};

#ifdef __OBJC__
	struct MetalSlice {
		id<MTLBuffer> buffer = nil;
		size_t byteOffset = 0u;
		T* cpuPtr = nullptr;
		size_t count = 0u;
		uint32_t slotIndex = UINT32_MAX;
		uint64_t ticket = 0ull;
		bool waitedForGpu = false;
		bool exhaustedInCurrentCommandBuffer = false;
		bool valid = false;
	};
#endif

private:
	static constexpr size_t alignUp256( size_t bytes ) noexcept {
		const size_t minBytes = ( bytes == 0u ) ? kSliceAlignmentBytes : bytes;
		return ( minBytes + ( kSliceAlignmentBytes - 1u ) ) & ~( kSliceAlignmentBytes - 1u );
	}

	bool enabled_ = false;
	bool initialized_ = false;
	uint32_t slotCount_ = 0u;
	size_t maxElementsPerSlice_ = 0u;
	size_t sliceStrideBytes_ = 0u;
	size_t totalBytes_ = 0u;

	uint32_t nextSlot_ = 0u;
	uint64_t nextTicket_ = 1ull;
	uint64_t hostCompletedTicket_ = 0ull;
	uint64_t gpuWaitCount_ = 0ull;
	uint64_t totalAcquires_ = 0ull;

	std::vector<uint64_t> ticketOfSlot_{};
	std::vector<std::byte> hostStorage_{};

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLBuffer> buffer_ = nil;
	id<MTLSharedEvent> sharedEvent_ = nil;
	std::vector<const void*> slotCmdPtr_{};
	std::vector<uint32_t> pendingFenceSlots_{};
	uint32_t pendingFenceCount_ = 0u;
	const void* pendingFenceCmdPtr_ = nullptr;
#endif

public:
	OrraGpuStagingArena() = default;
	OrraGpuStagingArena( const OrraGpuStagingArena& ) = delete;
	OrraGpuStagingArena& operator=( const OrraGpuStagingArena& ) = delete;

	void initializeHost( uint32_t slotCount, size_t maxElementsPerSlice, bool enabled = true ) {
		enabled_ = enabled && slotCount > 0u && maxElementsPerSlice > 0u;
		initialized_ = true;
		slotCount_ = enabled_ ? slotCount : 0u;
		maxElementsPerSlice_ = enabled_ ? maxElementsPerSlice : 0u;
		sliceStrideBytes_ = enabled_ ? alignUp256( maxElementsPerSlice * sizeof( T ) ) : 0u;
		totalBytes_ = static_cast<size_t>( slotCount_ ) * sliceStrideBytes_;
		nextSlot_ = 0u;
		nextTicket_ = 1ull;
		hostCompletedTicket_ = 0ull;
		gpuWaitCount_ = 0ull;
		totalAcquires_ = 0ull;
		ticketOfSlot_.assign( slotCount_, 0ull );
		hostStorage_.assign( totalBytes_, std::byte{ 0 } );
	}

	[[nodiscard]] HostSlice acquireHostSlice( size_t count ) noexcept {
		if ( !initialized_ || !enabled_ || count == 0u || count > maxElementsPerSlice_ || slotCount_ == 0u ) {
			return HostSlice{};
		}
		const uint32_t slot = nextSlot_;
		const uint64_t needed = ticketOfSlot_[slot];
		if ( needed > hostCompletedTicket_ ) {
			return HostSlice{};
		}
		nextSlot_ = ( nextSlot_ + 1u ) % slotCount_;
		const uint64_t ticket = nextTicket_++;
		ticketOfSlot_[slot] = ticket;
		++totalAcquires_;
		const size_t offset = static_cast<size_t>( slot ) * sliceStrideBytes_;
		return HostSlice{
			reinterpret_cast<T*>( hostStorage_.data() + offset ),
			offset,
			count,
			slot,
			ticket,
			false,
			true,
		};
	}

	void simulateGpuCompleteUpTo( uint64_t ticket ) noexcept {
		if ( ticket > hostCompletedTicket_ ) {
			hostCompletedTicket_ = ticket;
		}
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && enabled_; }
	[[nodiscard]] uint32_t slotCount() const noexcept { return slotCount_; }
	[[nodiscard]] size_t maxElementsPerSlice() const noexcept { return maxElementsPerSlice_; }
	[[nodiscard]] size_t sliceStrideBytes() const noexcept { return sliceStrideBytes_; }
	[[nodiscard]] size_t totalBufferBytes() const noexcept { return totalBytes_; }
	[[nodiscard]] uint64_t gpuWaitCount() const noexcept { return gpuWaitCount_; }
	[[nodiscard]] uint64_t totalAcquires() const noexcept { return totalAcquires_; }
	[[nodiscard]] uint64_t lastIssuedTicket() const noexcept { return nextTicket_ - 1ull; }
	[[nodiscard]] uint64_t hostCompletedTicket() const noexcept { return hostCompletedTicket_; }

#ifdef __OBJC__
	void releaseMetalResources() noexcept {
		device_ = nil;
		buffer_ = nil;
		sharedEvent_ = nil;
		slotCmdPtr_.clear();
		pendingFenceSlots_.clear();
		pendingFenceCount_ = 0u;
		pendingFenceCmdPtr_ = nullptr;
		enabled_ = false;
		slotCount_ = 0u;
		maxElementsPerSlice_ = 0u;
		sliceStrideBytes_ = 0u;
		totalBytes_ = 0u;
		ticketOfSlot_.clear();
		hostStorage_.clear();
	}

	bool initializeMetal( id<MTLDevice> device, uint32_t slotCount, size_t maxElementsPerSlice,
						  bool enabled = true ) {
		releaseMetalResources();
		initialized_ = true;
		if ( !enabled || device == nil || slotCount == 0u || maxElementsPerSlice == 0u ) {
			return true;
		}
		device_ = device;
		slotCount_ = slotCount;
		maxElementsPerSlice_ = maxElementsPerSlice;
		sliceStrideBytes_ = alignUp256( maxElementsPerSlice * sizeof( T ) );
		totalBytes_ = static_cast<size_t>( slotCount_ ) * sliceStrideBytes_;

		buffer_ = [device_ newBufferWithLength:totalBytes_ options:MTLResourceStorageModeShared];
		sharedEvent_ = [device_ newSharedEvent];
		if ( buffer_ == nil || sharedEvent_ == nil ) {
			releaseMetalResources();
			return false;
		}
		buffer_.label = @"OrraDiag.StagingArena";
		sharedEvent_.label = @"OrraDiag.StagingArenaEvent";
		sharedEvent_.signaledValue = 0ull;
		std::memset( buffer_.contents, 0, totalBytes_ );

		nextSlot_ = 0u;
		nextTicket_ = 1ull;
		gpuWaitCount_ = 0ull;
		totalAcquires_ = 0ull;
		ticketOfSlot_.assign( slotCount_, 0ull );
		slotCmdPtr_.assign( slotCount_, nullptr );
		pendingFenceSlots_.assign( slotCount_, 0u );
		pendingFenceCount_ = 0u;
		pendingFenceCmdPtr_ = nullptr;
		enabled_ = true;
		return true;
	}

	bool initializeMetal( id<MTLDevice> device, const OrraGpuParityAndSafetyKitConfig& cfg,
						  size_t maxElementsPerSlice ) {
		return initializeMetal( device, cfg.stagingRingSlots, maxElementsPerSlice, cfg.enabled );
	}

	// Zero-allocation ring slice acquire:
	//   - Waits on MTLSharedEvent ONLY when the next ring slot's ticket has not yet completed
	//   - Hands out non-overlapping 256B-aligned (buffer, byteOffset, cpuPtr)
	//   - Encodes [cmdBuf encodeSignalEvent:sharedEvent_ value:ticket] (unless deferSignal=true)
	//   - Call encodeFence(cmdBuf) or encodePostUseSignal(cmdBuf, slice) after ending encoders
	//     to advance the slot's retirement ticket strictly past GPU execution of the pass!
	[[nodiscard]] MetalSlice acquireSlice( id<MTLCommandBuffer> cmdBuf, size_t count,
										   uint32_t timeoutMs = 5000u, bool deferSignal = false ) noexcept {
		if ( !initialized_ || !enabled_ || buffer_ == nil || sharedEvent_ == nil || cmdBuf == nil ||
			 count == 0u || count > maxElementsPerSlice_ || slotCount_ == 0u ) {
			return MetalSlice{};
		}

		const uint32_t slot = nextSlot_;
		const uint64_t neededTicket = ticketOfSlot_[slot];
		const void* rawCmdPtr = ( __bridge const void* )cmdBuf;
		bool waited = false;

		if ( neededTicket > 0ull && sharedEvent_.signaledValue < neededTicket ) {
			// Guard against deadlocking when a single uncommitted command buffer exhausts all N slots.
			if ( slotCmdPtr_[slot] == rawCmdPtr && cmdBuf.status == MTLCommandBufferStatusNotEnqueued ) {
				MetalSlice exhausted{};
				exhausted.exhaustedInCurrentCommandBuffer = true;
				return exhausted;
			}
			waited = true;
			++gpuWaitCount_;
			if ( @available( macOS 12.0, * ) ) {
				const BOOL ok = [sharedEvent_ waitUntilSignaledValue:neededTicket
														   timeoutMS:static_cast<uint64_t>( timeoutMs )];
				if ( !ok && sharedEvent_.signaledValue < neededTicket ) {
					return MetalSlice{};
				}
			} else {
				const auto deadline =
					std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
				while ( sharedEvent_.signaledValue < neededTicket ) {
					if ( std::chrono::steady_clock::now() >= deadline ) {
						return MetalSlice{};
					}
					std::this_thread::yield();
				}
			}
		}

		nextSlot_ = ( nextSlot_ + 1u ) % slotCount_;
		const uint64_t ticket = nextTicket_++;
		ticketOfSlot_[slot] = ticket;
		slotCmdPtr_[slot] = rawCmdPtr;
		++totalAcquires_;

		if ( pendingFenceCmdPtr_ != rawCmdPtr ) {
			pendingFenceCmdPtr_ = rawCmdPtr;
			pendingFenceCount_ = 0u;
		}
		if ( pendingFenceCount_ < slotCount_ ) {
			pendingFenceSlots_[pendingFenceCount_++] = slot;
		}

		if ( !deferSignal ) {
			[cmdBuf encodeSignalEvent:sharedEvent_ value:ticket];
		}

		const size_t byteOffset = static_cast<size_t>( slot ) * sliceStrideBytes_;
		auto* baseBytes = static_cast<std::byte*>( buffer_.contents );
		return MetalSlice{
			buffer_,
			byteOffset,
			reinterpret_cast<T*>( baseBytes + byteOffset ),
			count,
			slot,
			ticket,
			waited,
			false,
			true,
		};
	}

	// Encodes a post-encoder monotonic MTLSharedEvent signal for one slice so slot reuse
	// strictly waits until GPU execution of the reading pass has finished.
	void encodePostUseSignal( id<MTLCommandBuffer> cmdBuf, MetalSlice& slice ) noexcept {
		if ( !enabled_ || cmdBuf == nil || sharedEvent_ == nil || !slice.valid ||
			 slice.slotIndex >= slotCount_ ) {
			return;
		}
		const uint64_t postTicket = nextTicket_++;
		ticketOfSlot_[slice.slotIndex] = postTicket;
		slice.ticket = postTicket;
		[cmdBuf encodeSignalEvent:sharedEvent_ value:postTicket];
	}

	// Encodes ONE post-encoder fence signal for all slices acquired on `cmdBuf` since the last fence.
	void encodeFence( id<MTLCommandBuffer> cmdBuf ) noexcept {
		if ( !enabled_ || cmdBuf == nil || sharedEvent_ == nil || pendingFenceCount_ == 0u ) {
			return;
		}
		const void* rawCmdPtr = ( __bridge const void* )cmdBuf;
		if ( pendingFenceCmdPtr_ != rawCmdPtr ) {
			return;
		}
		const uint64_t fenceTicket = nextTicket_++;
		for ( uint32_t i = 0u; i < pendingFenceCount_; ++i ) {
			const uint32_t slot = pendingFenceSlots_[i];
			if ( slot < slotCount_ ) {
				ticketOfSlot_[slot] = fenceTicket;
			}
		}
		pendingFenceCount_ = 0u;
		pendingFenceCmdPtr_ = nullptr;
		[cmdBuf encodeSignalEvent:sharedEvent_ value:fenceTicket];
	}

	[[nodiscard]] id<MTLBuffer> buffer() const noexcept { return buffer_; }
	[[nodiscard]] id<MTLSharedEvent> sharedEvent() const noexcept { return sharedEvent_; }
	[[nodiscard]] uint64_t completedTicket() const noexcept {
		return sharedEvent_ != nil ? sharedEvent_.signaledValue : 0ull;
	}
#endif // __OBJC__
};

// ============================================================================
// Component D: OrraBudgetedGpuAllocator
//   - Hard pre-allocation VRAM budget enforcement BEFORE calling Metal APIs
//   - Returns engine::fx::Result error with exact requested vs remaining bytes
//     (allocating 0 Metal bytes on rejection!)
//   - Generation-checked live resource handles + exact releaseAll() -> 0 bytes
// ============================================================================

enum class BudgetAllocErrorCode : uint8_t {
	Disabled = 0,
	InvalidArgument,
	DeviceUnavailable,
	BudgetExceeded,
	MetalAllocationFailed,
	InvalidHandle,
};

struct BudgetAllocError {
	BudgetAllocErrorCode code = BudgetAllocErrorCode::InvalidArgument;
	uint64_t requestedBytes = 0ull;
	uint64_t remainingBytes = 0ull;
	uint64_t budgetBytes = 0ull;
	uint64_t liveBytes = 0ull;
	std::string message{};
};

struct GpuAllocHandle {
	uint32_t slot = UINT32_MAX;
	uint32_t generation = 0u;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return slot != UINT32_MAX && generation != 0u;
	}
	[[nodiscard]] constexpr bool operator==( const GpuAllocHandle& ) const noexcept = default;
};

#ifdef __OBJC__
struct BudgetedMetalBuffer {
	GpuAllocHandle handle{};
	id<MTLBuffer> buffer = nil;
	uint64_t trackedBytes = 0ull;
};

struct BudgetedMetalTexture {
	GpuAllocHandle handle{};
	id<MTLTexture> texture = nil;
	uint64_t trackedBytes = 0ull;
};
#endif

class OrraBudgetedGpuAllocator {
	struct AllocationSlot {
		uint64_t bytes = 0ull;
		uint32_t generation = 1u;
		bool live = false;
#ifdef __OBJC__
		id<MTLResource> resource = nil;
#endif
	};

	bool enabled_ = false;
	uint64_t budgetBytes_ = 0ull;
	uint64_t liveBytes_ = 0ull;
	uint64_t peakBytes_ = 0ull;
	uint32_t liveCount_ = 0u;
	uint64_t totalAllocations_ = 0ull;
	uint64_t rejectedAllocations_ = 0ull;
	std::vector<AllocationSlot> slots_{};
	std::vector<uint32_t> freeSlots_{};

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;

	[[nodiscard]] static uint64_t estimateFallbackTextureBytes( MTLTextureDescriptor* desc ) noexcept {
		if ( desc == nil || desc.storageMode == MTLStorageModeMemoryless ) {
			return 0ull;
		}
		uint64_t bpp = 4ull;
		switch ( desc.pixelFormat ) {
			case MTLPixelFormatR8Unorm:
			case MTLPixelFormatR8Snorm:
			case MTLPixelFormatR8Uint:
			case MTLPixelFormatR8Sint:
				bpp = 1ull;
				break;
			case MTLPixelFormatRG8Unorm:
			case MTLPixelFormatR16Float:
			case MTLPixelFormatR16Uint:
			case MTLPixelFormatDepth16Unorm:
				bpp = 2ull;
				break;
			case MTLPixelFormatRGBA8Unorm:
			case MTLPixelFormatRGBA8Unorm_sRGB:
			case MTLPixelFormatBGRA8Unorm:
			case MTLPixelFormatRG16Float:
			case MTLPixelFormatR32Float:
			case MTLPixelFormatR32Uint:
			case MTLPixelFormatDepth32Float:
				bpp = 4ull;
				break;
			case MTLPixelFormatRGBA16Float:
			case MTLPixelFormatRG32Float:
				bpp = 8ull;
				break;
			case MTLPixelFormatRGBA32Float:
			case MTLPixelFormatRGBA32Uint:
				bpp = 16ull;
				break;
			default:
				bpp = 4ull;
				break;
		}
		uint64_t total = 0ull;
		uint64_t w = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.width ) );
		uint64_t h = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.height ) );
		uint64_t d = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.depth ) );
		const uint64_t slices = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.arrayLength ) );
		const uint64_t mips = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.mipmapLevelCount ) );
		const uint64_t samples = std::max<uint64_t>( 1ull, static_cast<uint64_t>( desc.sampleCount ) );
		for ( uint64_t m = 0ull; m < mips; ++m ) {
			total += w * h * d * slices * samples * bpp;
			w = std::max<uint64_t>( 1ull, w >> 1u );
			h = std::max<uint64_t>( 1ull, h >> 1u );
			d = std::max<uint64_t>( 1ull, d >> 1u );
		}
		return total;
	}
#endif

	[[nodiscard]] BudgetAllocError makeError( BudgetAllocErrorCode code, uint64_t reqBytes,
											  std::string_view label, std::string_view detailMsg ) const {
		const uint64_t rem = remainingBytes();
		std::ostringstream oss;
		oss << detailMsg;
		if ( !label.empty() ) {
			oss << " [" << label << "]";
		}
		oss << " (requested=" << reqBytes << " B, remaining=" << rem << " B, live=" << liveBytes_
			<< " B, budget=" << budgetBytes_ << " B)";
		return BudgetAllocError{ code, reqBytes, rem, budgetBytes_, liveBytes_, oss.str() };
	}

	[[nodiscard]] GpuAllocHandle insertSlot( uint64_t bytes
#ifdef __OBJC__
											 ,
											 id<MTLResource> res
#endif
	) {
		uint32_t idx = UINT32_MAX;
		if ( !freeSlots_.empty() ) {
			idx = freeSlots_.back();
			freeSlots_.pop_back();
		} else {
			idx = static_cast<uint32_t>( slots_.size() );
			slots_.push_back( AllocationSlot{} );
		}
		AllocationSlot& s = slots_[idx];
		s.bytes = bytes;
		s.live = true;
		if ( s.generation == 0u ) {
			s.generation = 1u;
		}
#ifdef __OBJC__
		s.resource = res;
#endif
		liveBytes_ += bytes;
		peakBytes_ = std::max( peakBytes_, liveBytes_ );
		++liveCount_;
		++totalAllocations_;
		return GpuAllocHandle{ idx, s.generation };
	}

public:
	OrraBudgetedGpuAllocator() = default;
	OrraBudgetedGpuAllocator( const OrraBudgetedGpuAllocator& ) = delete;
	OrraBudgetedGpuAllocator& operator=( const OrraBudgetedGpuAllocator& ) = delete;
	~OrraBudgetedGpuAllocator() noexcept { releaseAll(); }

	void initialize( uint64_t budgetBytes, bool enabled = true ) {
		releaseAll();
		enabled_ = enabled && budgetBytes > 0ull;
		budgetBytes_ = enabled_ ? budgetBytes : 0ull;
		peakBytes_ = 0ull;
		totalAllocations_ = 0ull;
		rejectedAllocations_ = 0ull;
	}

	void initialize( const OrraGpuParityAndSafetyKitConfig& cfg ) {
		initialize( cfg.defaultVramBudgetBytes(), cfg.enabled );
	}

	// Pure C++20 byte-accounting reservation (for -x c++ unit testing and CPU budgets).
	[[nodiscard]] engine::fx::Result<GpuAllocHandle, BudgetAllocError>
	reserveBytes( uint64_t bytes, std::string_view label = {} ) {
		if ( !enabled_ ) {
			++rejectedAllocations_;
			return engine::fx::Result<GpuAllocHandle, BudgetAllocError>::failure(
				makeError( BudgetAllocErrorCode::Disabled, bytes, label, "Allocator is disabled" ) );
		}
		if ( bytes == 0ull ) {
			++rejectedAllocations_;
			return engine::fx::Result<GpuAllocHandle, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::InvalidArgument, bytes, label, "Allocation size must be > 0" ) );
		}
		if ( bytes > remainingBytes() ) {
			++rejectedAllocations_;
			return engine::fx::Result<GpuAllocHandle, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::BudgetExceeded, bytes, label, "VRAM budget exceeded prior to allocation" ) );
		}
#ifdef __OBJC__
		return engine::fx::Result<GpuAllocHandle, BudgetAllocError>::success( insertSlot( bytes, nil ) );
#else
		return engine::fx::Result<GpuAllocHandle, BudgetAllocError>::success( insertSlot( bytes ) );
#endif
	}

	bool release( GpuAllocHandle handle ) noexcept {
		if ( !handle.isValid() || handle.slot >= slots_.size() ) {
			return false;
		}
		AllocationSlot& s = slots_[handle.slot];
		if ( !s.live || s.generation != handle.generation ) {
			return false;
		}
		const uint64_t freedBytes = s.bytes;
		s.live = false;
		s.bytes = 0ull;
		s.generation = ( s.generation == UINT32_MAX ) ? 1u : ( s.generation + 1u );
#ifdef __OBJC__
		s.resource = nil;
#endif
		liveBytes_ = ( liveBytes_ >= freedBytes ) ? ( liveBytes_ - freedBytes ) : 0ull;
		if ( liveCount_ > 0u ) {
			--liveCount_;
		}
		freeSlots_.push_back( handle.slot );
		return true;
	}

	void releaseAll() noexcept {
		freeSlots_.clear();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( slots_.size() ); ++i ) {
			AllocationSlot& s = slots_[i];
			if ( s.live ) {
				s.live = false;
				s.bytes = 0ull;
				s.generation = ( s.generation == UINT32_MAX ) ? 1u : ( s.generation + 1u );
			}
#ifdef __OBJC__
			s.resource = nil;
#endif
			freeSlots_.push_back( i );
		}
		liveBytes_ = 0ull;
		liveCount_ = 0u;
	}

	[[nodiscard]] bool isLive( GpuAllocHandle handle ) const noexcept {
		if ( !handle.isValid() || handle.slot >= slots_.size() ) {
			return false;
		}
		const AllocationSlot& s = slots_[handle.slot];
		return s.live && s.generation == handle.generation;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] uint64_t budgetBytes() const noexcept { return budgetBytes_; }
	[[nodiscard]] uint64_t liveAllocatedBytes() const noexcept { return liveBytes_; }
	[[nodiscard]] uint64_t peakAllocatedBytes() const noexcept { return peakBytes_; }
	[[nodiscard]] uint64_t remainingBytes() const noexcept {
		return ( budgetBytes_ > liveBytes_ ) ? ( budgetBytes_ - liveBytes_ ) : 0ull;
	}
	[[nodiscard]] uint32_t liveAllocationCount() const noexcept { return liveCount_; }
	[[nodiscard]] uint64_t totalAllocationCount() const noexcept { return totalAllocations_; }
	[[nodiscard]] uint64_t rejectedAllocationCount() const noexcept { return rejectedAllocations_; }

#ifdef __OBJC__
	void initializeMetal( id<MTLDevice> device, uint64_t budgetBytes, bool enabled = true ) {
		releaseAll();
		device_ = ( enabled && device != nil ) ? device : nil;
		initialize( budgetBytes, enabled && device_ != nil );
	}

	void initializeMetal( id<MTLDevice> device, const OrraGpuParityAndSafetyKitConfig& cfg ) {
		initializeMetal( device, cfg.defaultVramBudgetBytes(), cfg.enabled );
	}

	[[nodiscard]] engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>
	allocateBuffer( size_t lengthBytes, MTLResourceOptions options = MTLResourceStorageModeShared,
					std::string_view label = {} ) {
		if ( !enabled_ ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::Disabled, static_cast<uint64_t>( lengthBytes ), label,
				"OrraBudgetedGpuAllocator is disabled" ) );
		}
		if ( device_ == nil ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::DeviceUnavailable, static_cast<uint64_t>( lengthBytes ), label,
				"MTLDevice unavailable" ) );
		}
		if ( lengthBytes == 0u ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::InvalidArgument, 0ull, label, "Buffer length must be > 0" ) );
		}

		// Compute Metal allocation size STRICTLY BEFORE calling [device newBufferWithLength:].
		const MTLSizeAndAlign sa =
			[device_ heapBufferSizeAndAlignWithLength:static_cast<NSUInteger>( lengthBytes ) options:options];
		const uint64_t reqBytes =
			std::max<uint64_t>( static_cast<uint64_t>( lengthBytes ), static_cast<uint64_t>( sa.size ) );

		if ( reqBytes > remainingBytes() ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::BudgetExceeded, reqBytes, label,
				"Metal buffer allocation rejected: exceeds hard VRAM budget" ) );
		}

		id<MTLBuffer> buf =
			[device_ newBufferWithLength:static_cast<NSUInteger>( lengthBytes ) options:options];
		if ( buf == nil ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::MetalAllocationFailed, reqBytes, label,
				"MTLDevice newBufferWithLength returned nil" ) );
		}
		if ( !label.empty() ) {
			buf.label = [[NSString alloc] initWithBytes:label.data()
												 length:label.size()
											   encoding:NSUTF8StringEncoding];
		}

		const GpuAllocHandle handle = insertSlot( reqBytes, buf );
		return engine::fx::Result<BudgetedMetalBuffer, BudgetAllocError>::success(
			BudgetedMetalBuffer{ handle, buf, reqBytes } );
	}

	[[nodiscard]] engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>
	allocateTexture( MTLTextureDescriptor* desc, std::string_view label = {} ) {
		if ( !enabled_ ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::Disabled, 0ull, label, "OrraBudgetedGpuAllocator is disabled" ) );
		}
		if ( device_ == nil ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::DeviceUnavailable, 0ull, label, "MTLDevice unavailable" ) );
		}
		if ( desc == nil ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::InvalidArgument, 0ull, label, "MTLTextureDescriptor is nil" ) );
		}

		// Compute driver texture size STRICTLY BEFORE calling [device newTextureWithDescriptor:].
		uint64_t reqBytes = 0ull;
		if ( desc.storageMode != MTLStorageModeMemoryless ) {
			const MTLSizeAndAlign sa = [device_ heapTextureSizeAndAlignWithDescriptor:desc];
			reqBytes = static_cast<uint64_t>( sa.size );
			if ( reqBytes == 0ull ) {
				reqBytes = estimateFallbackTextureBytes( desc );
			}
		}

		if ( reqBytes > remainingBytes() ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::BudgetExceeded, reqBytes, label,
				"Metal texture allocation rejected: exceeds hard VRAM budget" ) );
		}

		id<MTLTexture> tex = [device_ newTextureWithDescriptor:desc];
		if ( tex == nil ) {
			++rejectedAllocations_;
			return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::failure( makeError(
				BudgetAllocErrorCode::MetalAllocationFailed, reqBytes, label,
				"MTLDevice newTextureWithDescriptor returned nil" ) );
		}
		if ( !label.empty() ) {
			tex.label = [[NSString alloc] initWithBytes:label.data()
												 length:label.size()
											   encoding:NSUTF8StringEncoding];
		}

		const GpuAllocHandle handle = insertSlot( reqBytes, tex );
		return engine::fx::Result<BudgetedMetalTexture, BudgetAllocError>::success(
			BudgetedMetalTexture{ handle, tex, reqBytes } );
	}
#endif // __OBJC__
};

// ============================================================================
// Component E: OrraDualQueueSyncScope
//   - Validates ALL scheduled passes and MTLEvent dependencies strictly BEFORE
//     encoding or committing pass 0
//   - RAII scope guard ALWAYS drains committed prefix command buffers and
//     advances the monotonic MTLEvent epoch strictly past every signaled value
//     even on mid-sequence failure — making stale event reuse on retry impossible
// ============================================================================

enum class DualQueueKind : uint8_t {
	Graphics = 0,
	AsyncCompute = 1,
};

struct DualQueuePassDesc {
	uint32_t passId = 0u;
	DualQueueKind queue = DualQueueKind::Graphics;
	uint32_t waitEventIndex = UINT32_MAX;   // UINT32_MAX = no wait
	uint64_t waitLocalValue = 0ull;         // relative offset > 0 within current epoch
	uint32_t signalEventIndex = UINT32_MAX; // UINT32_MAX = no signal
	uint64_t signalLocalValue = 0ull;       // relative offset > 0 within current epoch
};

struct DualQueueScopeResult {
	bool succeeded = false;
	uint32_t passesEncoded = 0u;
	uint32_t passesCommitted = 0u;
	uint64_t epochBaseUsed = 0ull;
	uint64_t nextEpochBase = 0ull;
	uint64_t highestSignaledGlobalValue = 0ull;
	std::string errorMessage{};
};

class DualQueueEventTimeline {
	uint32_t eventCount_ = 0u;
	uint64_t epochBase_ = 0ull;
	uint64_t maxSignaledGlobalValue_ = 0ull;
	uint64_t totalScopesExecuted_ = 0ull;
	uint64_t failedScopes_ = 0ull;
	uint64_t totalEpochAdvances_ = 0ull;

#ifdef __OBJC__
	std::vector<id<MTLEvent>> events_{};
#endif

	friend class OrraDualQueueSyncScope;

	void advanceEpochPast( uint64_t maxLocalValUsed, uint64_t highestGlobalSignaled, bool failed ) noexcept {
		++totalScopesExecuted_;
		if ( failed ) {
			++failedScopes_;
		}
		if ( highestGlobalSignaled > maxSignaledGlobalValue_ ) {
			maxSignaledGlobalValue_ = highestGlobalSignaled;
		}
		const uint64_t candidateFromLocal = epochBase_ + maxLocalValUsed + 1ull;
		const uint64_t candidateFromGlobal = maxSignaledGlobalValue_ + 1ull;
		const uint64_t nextBase = std::max( candidateFromLocal, candidateFromGlobal );
		if ( nextBase > epochBase_ ) {
			epochBase_ = nextBase;
			++totalEpochAdvances_;
		}
	}

public:
	DualQueueEventTimeline() = default;
	DualQueueEventTimeline( const DualQueueEventTimeline& ) = delete;
	DualQueueEventTimeline& operator=( const DualQueueEventTimeline& ) = delete;

	void initialize( uint32_t eventCount ) {
		eventCount_ = eventCount;
		epochBase_ = 0ull;
		maxSignaledGlobalValue_ = 0ull;
		totalScopesExecuted_ = 0ull;
		failedScopes_ = 0ull;
		totalEpochAdvances_ = 0ull;
#ifdef __OBJC__
		events_.clear();
#endif
	}

	[[nodiscard]] uint32_t eventCount() const noexcept { return eventCount_; }
	[[nodiscard]] uint64_t currentEpochBase() const noexcept { return epochBase_; }
	[[nodiscard]] uint64_t maxSignaledGlobalValue() const noexcept { return maxSignaledGlobalValue_; }
	[[nodiscard]] uint64_t totalScopesExecuted() const noexcept { return totalScopesExecuted_; }
	[[nodiscard]] uint64_t failedScopes() const noexcept { return failedScopes_; }
	[[nodiscard]] uint64_t totalEpochAdvances() const noexcept { return totalEpochAdvances_; }

#ifdef __OBJC__
	bool initializeMetal( id<MTLDevice> device, uint32_t eventCount ) {
		initialize( 0u );
		if ( device == nil || eventCount == 0u ) {
			return true;
		}
		events_.reserve( eventCount );
		for ( uint32_t i = 0u; i < eventCount; ++i ) {
			id<MTLEvent> ev = [device newEvent];
			if ( ev == nil ) {
				events_.clear();
				return false;
			}
			ev.label = [NSString stringWithFormat:@"OrraDiag.DualQueueEvent.%u", i];
			events_.push_back( ev );
		}
		eventCount_ = eventCount;
		return true;
	}

	[[nodiscard]] id<MTLEvent> eventAt( uint32_t idx ) const noexcept {
		return ( idx < events_.size() ) ? events_[idx] : nil;
	}
#endif // __OBJC__
};

class OrraDualQueueSyncScope {
	DualQueueEventTimeline& timeline_;
	uint64_t epochBase_ = 0ull;
	uint64_t maxLocalUsed_ = 0ull;
	uint64_t highestSignaledGlobal_ = 0ull;
	bool activeExecution_ = false;
	bool scopeClosed_ = false;
	bool scopeFailed_ = false;

#ifdef __OBJC__
	std::vector<id<MTLCommandBuffer>> committedCmds_{};
#endif

	void finalizeScope() noexcept {
		if ( scopeClosed_ ) {
			return;
		}
		scopeClosed_ = true;
#ifdef __OBJC__
		for ( id<MTLCommandBuffer> cmd : committedCmds_ ) {
			if ( cmd != nil ) {
				[cmd waitUntilCompleted];
			}
		}
#endif
		if ( activeExecution_ ) {
			timeline_.advanceEpochPast( maxLocalUsed_, highestSignaledGlobal_, scopeFailed_ );
		}
	}

public:
	explicit OrraDualQueueSyncScope( DualQueueEventTimeline& timeline ) noexcept
		: timeline_( timeline ), epochBase_( timeline.currentEpochBase() ) {}

	OrraDualQueueSyncScope( const OrraDualQueueSyncScope& ) = delete;
	OrraDualQueueSyncScope& operator=( const OrraDualQueueSyncScope& ) = delete;

	~OrraDualQueueSyncScope() noexcept { finalizeScope(); }

	// Validates EVERY scheduled pass and event dependency strictly BEFORE encoding pass 0.
	[[nodiscard]] static engine::fx::Result<engine::fx::Unit, std::string>
	validateSchedule( std::span<const DualQueuePassDesc> passes, uint32_t eventCount ) {
		if ( passes.empty() ) {
			return engine::fx::Result<engine::fx::Unit, std::string>::failure(
				"Dual-queue schedule is empty" );
		}
		std::unordered_set<uint32_t> seenIds;
		seenIds.reserve( passes.size() );
		std::vector<uint64_t> maxSignaledSoFar( eventCount, 0ull );

		for ( size_t i = 0u; i < passes.size(); ++i ) {
			const DualQueuePassDesc& p = passes[i];
			if ( !seenIds.insert( p.passId ).second ) {
				return engine::fx::Result<engine::fx::Unit, std::string>::failure(
					"Duplicate passId in dual-queue schedule: " + std::to_string( p.passId ) );
			}
			if ( p.waitEventIndex != UINT32_MAX ) {
				if ( p.waitEventIndex >= eventCount ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) + " waitEventIndex out of range" );
				}
				if ( p.waitLocalValue == 0ull ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) + " waitLocalValue must be > 0" );
				}
				if ( maxSignaledSoFar[p.waitEventIndex] < p.waitLocalValue ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) +
						" waits on unsignaled event value (would deadlock GPU)" );
				}
			}
			if ( p.signalEventIndex != UINT32_MAX ) {
				if ( p.signalEventIndex >= eventCount ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) + " signalEventIndex out of range" );
				}
				if ( p.signalLocalValue == 0ull ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) + " signalLocalValue must be > 0" );
				}
				if ( p.signalLocalValue <= maxSignaledSoFar[p.signalEventIndex] ) {
					return engine::fx::Result<engine::fx::Unit, std::string>::failure(
						"Pass " + std::to_string( p.passId ) +
						" signalLocalValue must strictly increase per event" );
				}
				maxSignaledSoFar[p.signalEventIndex] = p.signalLocalValue;
			}
		}
		return engine::fx::Result<engine::fx::Unit, std::string>::success( engine::fx::Unit{} );
	}

	// Pure C++20 host execution simulator (verifies upfront validation + RAII epoch advance on failure).
	template <class PassFn>
	[[nodiscard]] DualQueueScopeResult executeHost( std::span<const DualQueuePassDesc> passes,
													PassFn&& passFn ) {
		DualQueueScopeResult res{};
		res.epochBaseUsed = epochBase_;

		auto valid = validateSchedule( passes, timeline_.eventCount() );
		if ( !valid ) {
			res.errorMessage = std::move( valid ).error();
			res.nextEpochBase = timeline_.currentEpochBase();
			return res;
		}

		activeExecution_ = true;
		scopeFailed_ = true;
		for ( size_t i = 0u; i < passes.size(); ++i ) {
			const DualQueuePassDesc& p = passes[i];
			const uint64_t waitGlobal =
				( p.waitEventIndex != UINT32_MAX ) ? ( epochBase_ + p.waitLocalValue ) : 0ull;
			const uint64_t sigGlobal =
				( p.signalEventIndex != UINT32_MAX ) ? ( epochBase_ + p.signalLocalValue ) : 0ull;
			if ( p.waitEventIndex != UINT32_MAX ) {
				maxLocalUsed_ = std::max( maxLocalUsed_, p.waitLocalValue );
			}
			++res.passesEncoded;
			if ( !passFn( p, waitGlobal, sigGlobal ) ) {
				finalizeScope();
				res.errorMessage = "Dual-queue host pass failed at passId=" + std::to_string( p.passId );
				res.highestSignaledGlobalValue = highestSignaledGlobal_;
				res.nextEpochBase = timeline_.currentEpochBase();
				return res;
			}
			if ( p.signalEventIndex != UINT32_MAX ) {
				maxLocalUsed_ = std::max( maxLocalUsed_, p.signalLocalValue );
				highestSignaledGlobal_ = std::max( highestSignaledGlobal_, sigGlobal );
			}
			++res.passesCommitted;
		}

		scopeFailed_ = false;
		finalizeScope();
		res.succeeded = true;
		res.highestSignaledGlobalValue = highestSignaledGlobal_;
		res.nextEpochBase = timeline_.currentEpochBase();
		return res;
	}

#ifdef __OBJC__
	// Live Apple Silicon dual-queue execution across graphicsQueue + asyncComputeQueue.
	// `encodePassFn(const DualQueuePassDesc& pass, id<MTLCommandBuffer> cmd) -> bool` encodes
	// the pass workload on `cmd` and ends its encoder(s), returning false on mid-sequence failure.
	template <class EncodePassFn>
	[[nodiscard]] DualQueueScopeResult executeMetal( id<MTLCommandQueue> graphicsQueue,
													 id<MTLCommandQueue> asyncComputeQueue,
													 std::span<const DualQueuePassDesc> passes,
													 EncodePassFn&& encodePassFn ) {
		DualQueueScopeResult res{};
		res.epochBaseUsed = epochBase_;

		if ( graphicsQueue == nil || asyncComputeQueue == nil ) {
			res.errorMessage = "Dual-queue execution requires valid graphics and async compute queues";
			res.nextEpochBase = timeline_.currentEpochBase();
			return res;
		}

		auto valid = validateSchedule( passes, timeline_.eventCount() );
		if ( !valid ) {
			res.errorMessage = std::move( valid ).error();
			res.nextEpochBase = timeline_.currentEpochBase();
			return res;
		}

		activeExecution_ = true;
		scopeFailed_ = true;
		committedCmds_.clear();
		committedCmds_.reserve( passes.size() );

		for ( size_t i = 0u; i < passes.size(); ++i ) {
			const DualQueuePassDesc& p = passes[i];
			id<MTLCommandQueue> q =
				( p.queue == DualQueueKind::AsyncCompute ) ? asyncComputeQueue : graphicsQueue;
			id<MTLCommandBuffer> cmd = [q commandBuffer];
			if ( cmd == nil ) {
				finalizeScope();
				res.errorMessage = "Failed creating MTLCommandBuffer at passId=" + std::to_string( p.passId );
				res.highestSignaledGlobalValue = highestSignaledGlobal_;
				res.nextEpochBase = timeline_.currentEpochBase();
				return res;
			}
			cmd.label = [NSString stringWithFormat:@"OrraDiag.DualQueuePass.%u", p.passId];

			if ( p.waitEventIndex != UINT32_MAX ) {
				id<MTLEvent> waitEv = timeline_.eventAt( p.waitEventIndex );
				const uint64_t waitGlobal = epochBase_ + p.waitLocalValue;
				[cmd encodeWaitForEvent:waitEv value:waitGlobal];
				maxLocalUsed_ = std::max( maxLocalUsed_, p.waitLocalValue );
			}

			++res.passesEncoded;
			if ( !encodePassFn( p, cmd ) ) {
				finalizeScope();
				res.errorMessage =
					"Mid-sequence pass encode failed at passId=" + std::to_string( p.passId );
				res.highestSignaledGlobalValue = highestSignaledGlobal_;
				res.nextEpochBase = timeline_.currentEpochBase();
				return res;
			}

			if ( p.signalEventIndex != UINT32_MAX ) {
				id<MTLEvent> sigEv = timeline_.eventAt( p.signalEventIndex );
				const uint64_t sigGlobal = epochBase_ + p.signalLocalValue;
				[cmd encodeSignalEvent:sigEv value:sigGlobal];
				maxLocalUsed_ = std::max( maxLocalUsed_, p.signalLocalValue );
				highestSignaledGlobal_ = std::max( highestSignaledGlobal_, sigGlobal );
			}

			[cmd commit];
			committedCmds_.push_back( cmd );
			++res.passesCommitted;
		}

		// Drain all committed command buffers BEFORE closing the scope so GPU execution errors
		// are accurately counted in failedScopes_ while ALWAYS advancing epochBase past every signal!
		bool allCompleted = true;
		for ( id<MTLCommandBuffer> cmd : committedCmds_ ) {
			if ( cmd != nil ) {
				[cmd waitUntilCompleted];
				if ( cmd.status != MTLCommandBufferStatusCompleted ) {
					allCompleted = false;
				}
			}
		}
		scopeFailed_ = !allCompleted;
		finalizeScope();
		if ( !allCompleted ) {
			res.errorMessage = "One or more dual-queue command buffers failed on GPU";
			res.highestSignaledGlobalValue = highestSignaledGlobal_;
			res.nextEpochBase = timeline_.currentEpochBase();
			return res;
		}

		res.succeeded = true;
		res.highestSignaledGlobalValue = highestSignaledGlobal_;
		res.nextEpochBase = timeline_.currentEpochBase();
		return res;
	}
#endif // __OBJC__
};

// ============================================================================
// Component F: OrraSafeBindlessPool
//   - Generation-checked 64-bit ABA-safe handles
//   - Lock-free Treiber stack with std::atomic<uint32_t> free-list links
//     (zero C++20 data races!)
//   - Clears ARC id<MTLResource> = nil STRICTLY BEFORE publishing index to
//     free-list (eliminates concurrent reclaim clobbering!)
//   - Optional macOS 15+ MTLResidencySet dirty batching with overflow
//     full-resync recovery
// ============================================================================

enum class SafeBindlessKind : uint8_t {
	Invalid = 0u,
	Buffer = 1u,
	Texture = 2u,
};

struct SafeBindlessHandle {
	static constexpr uint32_t kIndexMask = 0x00FFFFFFu;
	static constexpr uint32_t kGenShift = 24u;
	static constexpr uint32_t kGenMask = 0x00FFFFFFu;
	static constexpr uint32_t kKindShift = 48u;
	static constexpr uint32_t kFlagsShift = 56u;

	uint64_t packed = 0ull;

	[[nodiscard]] static constexpr SafeBindlessHandle nullHandle() noexcept {
		return SafeBindlessHandle{ 0ull };
	}

	[[nodiscard]] static constexpr SafeBindlessHandle pack( uint32_t index, uint32_t generation,
															SafeBindlessKind kind,
															uint8_t flags = 0u ) noexcept {
		const uint64_t p = ( static_cast<uint64_t>( index & kIndexMask ) ) |
						   ( static_cast<uint64_t>( generation & kGenMask ) << kGenShift ) |
						   ( static_cast<uint64_t>( static_cast<uint8_t>( kind ) ) << kKindShift ) |
						   ( static_cast<uint64_t>( flags ) << kFlagsShift );
		return SafeBindlessHandle{ p };
	}

	[[nodiscard]] constexpr uint32_t index() const noexcept {
		return static_cast<uint32_t>( packed & kIndexMask );
	}
	[[nodiscard]] constexpr uint32_t generation() const noexcept {
		return static_cast<uint32_t>( ( packed >> kGenShift ) & kGenMask );
	}
	[[nodiscard]] constexpr SafeBindlessKind kind() const noexcept {
		return static_cast<SafeBindlessKind>( ( packed >> kKindShift ) & 0xFFull );
	}
	[[nodiscard]] constexpr uint8_t flags() const noexcept {
		return static_cast<uint8_t>( ( packed >> kFlagsShift ) & 0xFFull );
	}
	[[nodiscard]] constexpr bool isValidFormat() const noexcept {
		return generation() != 0u && kind() != SafeBindlessKind::Invalid;
	}
	[[nodiscard]] constexpr bool operator==( const SafeBindlessHandle& ) const noexcept = default;
};
static_assert( sizeof( SafeBindlessHandle ) == 8u, "SafeBindlessHandle ABI must be 8 bytes" );

struct SafeBindlessEntry {
	uint64_t gpuAddressOrId = 0ull;
	uint64_t sizeBytes = 0ull;
	uint32_t generation = 0u;
	uint32_t strideOrFormat = 0u;
	uint8_t kind = 0u;
	uint8_t flags = 0u;
	uint16_t reserved = 0u;
};

class OrraSafeBindlessPool {
	static constexpr uint32_t kFreeListEnd = 0xFFFFFFFFu;

	[[nodiscard]] static constexpr uint64_t packHead( uint32_t tag, uint32_t idx ) noexcept {
		return ( static_cast<uint64_t>( tag ) << 32u ) | static_cast<uint64_t>( idx );
	}
	[[nodiscard]] static constexpr uint32_t unpackIdx( uint64_t head ) noexcept {
		return static_cast<uint32_t>( head & 0xFFFFFFFFull );
	}
	[[nodiscard]] static constexpr uint32_t unpackTag( uint64_t head ) noexcept {
		return static_cast<uint32_t>( head >> 32u );
	}

	struct ScopedUnfairLock {
		os_unfair_lock* lock_ = nullptr;
		explicit ScopedUnfairLock( os_unfair_lock& lock ) noexcept : lock_( &lock ) {
			os_unfair_lock_lock( lock_ );
		}
		~ScopedUnfairLock() noexcept {
			if ( lock_ != nullptr ) {
				os_unfair_lock_unlock( lock_ );
			}
		}
		ScopedUnfairLock( const ScopedUnfairLock& ) = delete;
		ScopedUnfairLock& operator=( const ScopedUnfairLock& ) = delete;
	};

	OrraGpuParityAndSafetyKitConfig cfg_{};
	bool initialized_ = false;
	uint32_t capacity_ = 0u;
	std::atomic<uint64_t> freeHead_{ packHead( 0u, kFreeListEnd ) };
	std::atomic<uint32_t> activeCount_{ 0u };

	std::vector<SafeBindlessEntry> entries_{};
	std::unique_ptr<std::atomic<uint32_t>[]> generations_{};
	std::unique_ptr<std::atomic<uint32_t>[]> nextFree_{};
	std::unique_ptr<std::atomic<uint8_t>[]> occupied_{};

	// Zero-allocation unfair lock synchronizing slot table publish/release,
	// pending residency add/remove queues, and ARC slotResources_ mutations/drains.
	mutable os_unfair_lock residencyLock_ = OS_UNFAIR_LOCK_INIT;

#ifdef __OBJC__
	// Outer lock serializing commitResidency(), queue attach/detach, and teardown
	// so drain buffers and MTLResidencySet are never raced while Metal calls and
	// ARC dealloc remain outside residencyLock_. Lock order: commitLock_ -> residencyLock_.
	mutable os_unfair_lock commitLock_ = OS_UNFAIR_LOCK_INIT;

	id<MTLDevice> device_ = nil;
	id residencySetObj_ = nil;
	bool usesNativeResidencySet_ = false;
	bool attachedToQueue_ = false;
	std::atomic<uint64_t> residencyCommitCount_{ 0ull };
	std::atomic<uint64_t> fullResyncCount_{ 0ull };
	std::atomic<uint32_t> residencySetAllocationCount_{ 0u };

	std::vector<id<MTLResource>> slotResources_{};
	std::vector<uint32_t> pendingAddSlots_{};
	uint32_t pendingAddCount_ = 0u;
	std::vector<id<MTLResource>> pendingRemoveResources_{};
	uint32_t pendingRemoveCount_ = 0u;
	bool needsFullResync_ = false;
	std::vector<id<MTLResource>> drainAddResources_{};
	std::vector<id<MTLResource>> drainRemoveResources_{};
#endif

	// Caller MUST hold residencyLock_.
	bool claimSlotForReleaseLocked( SafeBindlessHandle handle, uint32_t& outIdx ) noexcept {
		if ( !initialized_ || !cfg_.enabled || !handle.isValidFormat() ) {
			return false;
		}
		const uint32_t idx = handle.index();
		if ( idx >= capacity_ ) {
			return false;
		}
		if ( occupied_[idx].load( std::memory_order_acquire ) == 0u ) {
			return false;
		}
		if ( entries_[idx].kind != static_cast<uint8_t>( handle.kind() ) ) {
			return false;
		}
		uint32_t expectedGen = handle.generation();
		const uint32_t nextGen = ( expectedGen >= SafeBindlessHandle::kGenMask ) ? 1u : ( expectedGen + 1u );
		if ( !generations_[idx].compare_exchange_strong( expectedGen, nextGen, std::memory_order_acq_rel,
														 std::memory_order_acquire ) ) {
			return false;
		}
		occupied_[idx].store( 0u, std::memory_order_release );
		entries_[idx] = SafeBindlessEntry{};
		entries_[idx].generation = nextGen;
		activeCount_.fetch_sub( 1u, std::memory_order_release );
		outIdx = idx;
		return true;
	}

	void publishSlotToFreeList( uint32_t idx ) noexcept {
		uint64_t cur = freeHead_.load( std::memory_order_acquire );
		for ( ;; ) {
			nextFree_[idx].store( unpackIdx( cur ), std::memory_order_release );
			const uint64_t desired = packHead( unpackTag( cur ) + 1u, idx );
			if ( freeHead_.compare_exchange_weak( cur, desired, std::memory_order_acq_rel,
												  std::memory_order_acquire ) ) {
				break;
			}
		}
	}

	[[nodiscard]] uint32_t popSlotFromFreeList() noexcept {
		uint64_t cur = freeHead_.load( std::memory_order_acquire );
		for ( ;; ) {
			const uint32_t idx = unpackIdx( cur );
			if ( idx == kFreeListEnd ) {
				return kFreeListEnd;
			}
			const uint32_t next = nextFree_[idx].load( std::memory_order_acquire );
			const uint64_t desired = packHead( unpackTag( cur ) + 1u, next );
			if ( freeHead_.compare_exchange_weak( cur, desired, std::memory_order_acq_rel,
												  std::memory_order_acquire ) ) {
				return idx;
			}
		}
	}

public:
	OrraSafeBindlessPool() = default;
	OrraSafeBindlessPool( const OrraSafeBindlessPool& ) = delete;
	OrraSafeBindlessPool& operator=( const OrraSafeBindlessPool& ) = delete;

	void initialize( const OrraGpuParityAndSafetyKitConfig& cfg ) {
		ScopedUnfairLock guard( residencyLock_ );
		cfg_ = cfg;
		initialized_ = true;
		capacity_ = cfg.enabled ? std::min( cfg.maxBindlessSlots, SafeBindlessHandle::kIndexMask ) : 0u;
		activeCount_.store( 0u, std::memory_order_relaxed );
		entries_.clear();
		generations_.reset();
		nextFree_.reset();
		occupied_.reset();

		if ( capacity_ == 0u ) {
			freeHead_.store( packHead( 0u, kFreeListEnd ), std::memory_order_release );
			return;
		}

		entries_.assign( capacity_, SafeBindlessEntry{} );
		generations_ = std::make_unique<std::atomic<uint32_t>[]>( capacity_ );
		nextFree_ = std::make_unique<std::atomic<uint32_t>[]>( capacity_ );
		occupied_ = std::make_unique<std::atomic<uint8_t>[]>( capacity_ );

		for ( uint32_t i = 0u; i < capacity_; ++i ) {
			generations_[i].store( 1u, std::memory_order_relaxed );
			occupied_[i].store( 0u, std::memory_order_relaxed );
			nextFree_[i].store( ( i + 1u < capacity_ ) ? ( i + 1u ) : kFreeListEnd,
								std::memory_order_relaxed );
		}
		freeHead_.store( packHead( 1u, 0u ), std::memory_order_release );
	}

	[[nodiscard]] SafeBindlessHandle allocateSlot( uint64_t gpuAddressOrId, uint64_t sizeBytes,
												   SafeBindlessKind kind, uint32_t strideOrFormat = 0u,
												   uint8_t flags = 0u ) noexcept {
		if ( !initialized_ || !cfg_.enabled || capacity_ == 0u || kind == SafeBindlessKind::Invalid ) {
			return SafeBindlessHandle::nullHandle();
		}
		const uint32_t idx = popSlotFromFreeList();
		if ( idx == kFreeListEnd ) {
			return SafeBindlessHandle::nullHandle();
		}
		const uint32_t gen = generations_[idx].load( std::memory_order_acquire );
		SafeBindlessEntry& e = entries_[idx];
		e.gpuAddressOrId = gpuAddressOrId;
		e.sizeBytes = sizeBytes;
		e.generation = gen;
		e.strideOrFormat = strideOrFormat;
		e.kind = static_cast<uint8_t>( kind );
		e.flags = flags;
#ifdef __OBJC__
		id<MTLResource> prevResource = nil;
#endif
		{
			ScopedUnfairLock guard( residencyLock_ );
#ifdef __OBJC__
			if ( idx < slotResources_.size() ) {
				prevResource = slotResources_[idx];
				slotResources_[idx] = nil;
			}
#endif
			occupied_[idx].store( 1u, std::memory_order_release );
			activeCount_.fetch_add( 1u, std::memory_order_release );
		}
#ifdef __OBJC__
		prevResource = nil;
		(void)prevResource;
#endif
		return SafeBindlessHandle::pack( idx, gen, kind, flags );
	}

	bool releaseSlot( SafeBindlessHandle handle ) noexcept {
		uint32_t idx = 0u;
#ifdef __OBJC__
		id<MTLResource> overflowResource = nil;
#endif
		{
			ScopedUnfairLock guard( residencyLock_ );
			if ( !claimSlotForReleaseLocked( handle, idx ) ) {
				return false;
			}
#ifdef __OBJC__
			id<MTLResource> detached = nil;
			if ( idx < slotResources_.size() ) {
				detached = slotResources_[idx];
				slotResources_[idx] = nil; // Clear-Before-Publish invariant!
			}
			if ( detached != nil ) {
				if ( pendingRemoveCount_ < static_cast<uint32_t>( pendingRemoveResources_.size() ) ) {
					pendingRemoveResources_[pendingRemoveCount_++] = detached;
				} else {
					overflowResource = detached;
					needsFullResync_ = true;
				}
			}
#endif
		}
#ifdef __OBJC__
		overflowResource = nil; // Release outside os_unfair_lock so ARC dealloc never runs under lock.
		(void)overflowResource;
#endif
		publishSlotToFreeList( idx );
		return true;
	}

	[[nodiscard]] bool isValid( SafeBindlessHandle handle ) const noexcept {
		if ( !initialized_ || !cfg_.enabled || !handle.isValidFormat() ) {
			return false;
		}
		const uint32_t idx = handle.index();
		if ( idx >= capacity_ ) {
			return false;
		}
		if ( occupied_[idx].load( std::memory_order_acquire ) == 0u ) {
			return false;
		}
		if ( generations_[idx].load( std::memory_order_acquire ) != handle.generation() ) {
			return false;
		}
		return entries_[idx].kind == static_cast<uint8_t>( handle.kind() );
	}

	[[nodiscard]] const SafeBindlessEntry* lookup( SafeBindlessHandle handle ) const noexcept {
		return isValid( handle ) ? &entries_[handle.index()] : nullptr;
	}

	[[nodiscard]] uint32_t slotGeneration( uint32_t idx ) const noexcept {
		return ( idx < capacity_ && generations_ ) ? generations_[idx].load( std::memory_order_acquire ) : 0u;
	}
	[[nodiscard]] uint32_t activeCount() const noexcept {
		return activeCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }

#ifdef __OBJC__
private:
	[[nodiscard]] SafeBindlessHandle registerMetalResource( id<MTLResource> resource, uint64_t gpuAddressOrId,
															uint64_t sizeBytes, SafeBindlessKind kind,
															uint32_t strideOrFormat, uint8_t flags ) noexcept {
		if ( !initialized_ || !cfg_.enabled || capacity_ == 0u || kind == SafeBindlessKind::Invalid ||
			 resource == nil ) {
			return SafeBindlessHandle::nullHandle();
		}
		const uint32_t idx = popSlotFromFreeList();
		if ( idx == kFreeListEnd ) {
			return SafeBindlessHandle::nullHandle();
		}
		const uint32_t gen = generations_[idx].load( std::memory_order_acquire );
		SafeBindlessEntry& e = entries_[idx];
		e.gpuAddressOrId = gpuAddressOrId;
		e.sizeBytes = sizeBytes;
		e.generation = gen;
		e.strideOrFormat = strideOrFormat;
		e.kind = static_cast<uint8_t>( kind );
		e.flags = flags;

		id<MTLResource> prevResource = nil;
		bool committed = false;
		{
			ScopedUnfairLock guard( residencyLock_ );
			if ( idx < slotResources_.size() ) {
				// Store ARC slotResources_[idx] STRICTLY BEFORE publishing occupied_[idx] = 1
				// so commitResidency() full-resync or incremental drains never observe an
				// occupied slot with a nil or torn id<MTLResource>.
				prevResource = slotResources_[idx];
				slotResources_[idx] = resource;
				occupied_[idx].store( 1u, std::memory_order_release );
				activeCount_.fetch_add( 1u, std::memory_order_release );
				if ( pendingAddCount_ < static_cast<uint32_t>( pendingAddSlots_.size() ) ) {
					pendingAddSlots_[pendingAddCount_++] = idx;
				} else {
					needsFullResync_ = true;
				}
				committed = true;
			}
		}
		prevResource = nil; // Release outside os_unfair_lock so ARC dealloc never runs under lock.
		(void)prevResource;
		if ( !committed ) {
			entries_[idx] = SafeBindlessEntry{};
			entries_[idx].generation = gen;
			publishSlotToFreeList( idx );
			return SafeBindlessHandle::nullHandle();
		}
		return SafeBindlessHandle::pack( idx, gen, kind, flags );
	}

public:
	void releaseMetalResources() noexcept {
		id<MTLDevice> oldDevice = nil;
		id oldResidencySet = nil;
		std::vector<id<MTLResource>> oldSlotResources;
		std::vector<id<MTLResource>> oldPendingRemove;
		std::vector<id<MTLResource>> oldDrainAdd;
		std::vector<id<MTLResource>> oldDrainRemove;
		{
			ScopedUnfairLock commitGuard( commitLock_ );
			ScopedUnfairLock guard( residencyLock_ );
			oldDevice = device_;
			device_ = nil;
			oldResidencySet = residencySetObj_;
			residencySetObj_ = nil;
			usesNativeResidencySet_ = false;
			attachedToQueue_ = false;
			residencyCommitCount_.store( 0ull, std::memory_order_release );
			fullResyncCount_.store( 0ull, std::memory_order_release );
			residencySetAllocationCount_.store( 0u, std::memory_order_release );
			oldSlotResources.swap( slotResources_ );
			pendingAddSlots_.clear();
			pendingAddCount_ = 0u;
			oldPendingRemove.swap( pendingRemoveResources_ );
			pendingRemoveCount_ = 0u;
			needsFullResync_ = false;
			oldDrainAdd.swap( drainAddResources_ );
			oldDrainRemove.swap( drainRemoveResources_ );
		}
		oldSlotResources.clear();
		oldPendingRemove.clear();
		oldDrainAdd.clear();
		oldDrainRemove.clear();
		oldResidencySet = nil;
		oldDevice = nil;
		(void)oldResidencySet;
		(void)oldDevice;
	}

	bool initializeMetal( id<MTLDevice> device, const OrraGpuParityAndSafetyKitConfig& cfg,
						  uint32_t dirtyQueueCapacity = 0u ) {
		releaseMetalResources();
		initialize( cfg );
		if ( !cfg.enabled || device == nil || capacity_ == 0u ) {
			return true;
		}
		const uint32_t qCap = ( dirtyQueueCapacity > 0u ) ? dirtyQueueCapacity : capacity_;
		const uint32_t drainAddCap = std::max( capacity_, qCap );
		{
			ScopedUnfairLock commitGuard( commitLock_ );
			ScopedUnfairLock guard( residencyLock_ );
			device_ = device;
			slotResources_.assign( capacity_, nil );
			pendingAddSlots_.assign( qCap, 0u );
			pendingRemoveResources_.assign( qCap, nil );
			drainAddResources_.assign( drainAddCap, nil );
			drainRemoveResources_.assign( qCap, nil );
		}

#if defined( __MAC_15_0 )
		if ( cfg.enableResidencySet ) {
			if ( @available( macOS 15.0, * ) ) {
				MTLResidencySetDescriptor* desc = [MTLResidencySetDescriptor new];
				desc.label = @"OrraDiag.SafeBindlessResidencySet";
				desc.initialCapacity = static_cast<NSUInteger>( std::min( capacity_, 4096u ) );
				NSError* err = nil;
				id<MTLResidencySet> rset = [device newResidencySetWithDescriptor:desc error:&err];
				if ( rset != nil ) {
					ScopedUnfairLock commitGuard( commitLock_ );
					residencySetObj_ = rset;
					usesNativeResidencySet_ = true;
					[rset commit];
					[rset requestResidency];
					residencyCommitCount_.store( 1ull, std::memory_order_release );
					residencySetAllocationCount_.store( static_cast<uint32_t>( rset.allocationCount ),
														std::memory_order_release );
				}
			}
		}
#endif
		return true;
	}

	void attachToCommandQueue( id<MTLCommandQueue> queue ) noexcept {
		if ( !cfg_.enabled || queue == nil ) {
			return;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			ScopedUnfairLock commitGuard( commitLock_ );
			if ( usesNativeResidencySet_ && residencySetObj_ != nil ) {
				id<MTLResidencySet> rset = residencySetObj_;
				[queue addResidencySet:rset];
				attachedToQueue_ = true;
			}
		}
#else
		(void)queue;
#endif
	}

	void detachFromCommandQueue( id<MTLCommandQueue> queue ) noexcept {
		if ( queue == nil ) {
			return;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			ScopedUnfairLock commitGuard( commitLock_ );
			if ( usesNativeResidencySet_ && residencySetObj_ != nil && attachedToQueue_ ) {
				id<MTLResidencySet> rset = residencySetObj_;
				[queue removeResidencySet:rset];
				attachedToQueue_ = false;
			}
		}
#else
		(void)queue;
#endif
	}

	[[nodiscard]] SafeBindlessHandle registerMetalBuffer( id<MTLBuffer> buf, uint32_t stride = 0u,
														  uint8_t flags = 0u ) noexcept {
		if ( !cfg_.enabled || buf == nil ) {
			return SafeBindlessHandle::nullHandle();
		}
		uint64_t gpuAddr = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			gpuAddr = static_cast<uint64_t>( buf.gpuAddress );
		}
		return registerMetalResource( buf, gpuAddr, static_cast<uint64_t>( buf.length ),
									  SafeBindlessKind::Buffer, stride, flags );
	}

	[[nodiscard]] SafeBindlessHandle registerMetalTexture( id<MTLTexture> tex, uint8_t flags = 0u ) noexcept {
		if ( !cfg_.enabled || tex == nil ) {
			return SafeBindlessHandle::nullHandle();
		}
		uint64_t resId = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			const MTLResourceID rid = tex.gpuResourceID;
			std::memcpy( &resId, &rid, sizeof( resId ) );
		}
		return registerMetalResource( tex, resId, static_cast<uint64_t>( tex.allocatedSize ),
									  SafeBindlessKind::Texture, static_cast<uint32_t>( tex.pixelFormat ),
									  flags );
	}

	// Clears ARC id<MTLResource> = nil STRICTLY BEFORE publishing `idx` back onto free-list!
	bool releaseMetal( SafeBindlessHandle handle ) noexcept { return releaseSlot( handle ); }

	void commitResidency() noexcept {
		if ( !cfg_.enabled || capacity_ == 0u ) {
			return;
		}
		ScopedUnfairLock commitGuard( commitLock_ );

		bool fullResync = false;
		uint32_t drainAddCount = 0u;
		uint32_t drainRemCount = 0u;
		bool hadWork = false;

		{
			ScopedUnfairLock guard( residencyLock_ );
			const uint32_t addN = pendingAddCount_;
			const uint32_t remN = pendingRemoveCount_;
			const bool overflowed = ( addN > static_cast<uint32_t>( pendingAddSlots_.size() ) ) ||
									( remN > static_cast<uint32_t>( pendingRemoveResources_.size() ) );
			fullResync = needsFullResync_ || overflowed;
			pendingAddCount_ = 0u;
			pendingRemoveCount_ = 0u;
			needsFullResync_ = false;

			hadWork = ( addN > 0u || remN > 0u || fullResync );
			if ( hadWork ) {
				const uint32_t safeRem = std::min<uint32_t>(
					remN, static_cast<uint32_t>(
							  std::min( pendingRemoveResources_.size(), drainRemoveResources_.size() ) ) );
				for ( uint32_t i = 0u; i < safeRem; ++i ) {
					drainRemoveResources_[i] = pendingRemoveResources_[i];
					pendingRemoveResources_[i] = nil;
				}
				drainRemCount = safeRem;

				if ( fullResync ) {
					const uint32_t slotCap =
						std::min<uint32_t>( capacity_, static_cast<uint32_t>( slotResources_.size() ) );
					const uint32_t drainCap = static_cast<uint32_t>( drainAddResources_.size() );
					for ( uint32_t i = 0u; i < slotCap; ++i ) {
						if ( occupied_[i].load( std::memory_order_acquire ) != 0u ) {
							id<MTLResource> res = slotResources_[i];
							if ( res != nil && drainAddCount < drainCap ) {
								drainAddResources_[drainAddCount++] = res;
							}
						}
					}
				} else {
					const uint32_t safeAdd =
						std::min<uint32_t>( addN, static_cast<uint32_t>( pendingAddSlots_.size() ) );
					const uint32_t slotCap =
						std::min<uint32_t>( capacity_, static_cast<uint32_t>( slotResources_.size() ) );
					const uint32_t drainCap = static_cast<uint32_t>( drainAddResources_.size() );
					for ( uint32_t i = 0u; i < safeAdd && drainAddCount < drainCap; ++i ) {
						const uint32_t slot = pendingAddSlots_[i];
						if ( slot < slotCap && occupied_[slot].load( std::memory_order_acquire ) != 0u ) {
							id<MTLResource> res = slotResources_[slot];
							if ( res != nil ) {
								drainAddResources_[drainAddCount++] = res;
							}
						}
					}
				}
			}
		}

		if ( !hadWork ) {
			return;
		}

		bool committedNative = false;
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			if ( usesNativeResidencySet_ && residencySetObj_ != nil ) {
				id<MTLResidencySet> rset = residencySetObj_;
				if ( fullResync ) {
					[rset removeAllAllocations];
					for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
						id<MTLResource> res = drainAddResources_[i];
						if ( res != nil && [res conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = res;
							[rset addAllocation:alloc];
						}
					}
					fullResyncCount_.fetch_add( 1ull, std::memory_order_acq_rel );
				} else {
					for ( uint32_t i = 0u; i < drainRemCount; ++i ) {
						id<MTLResource> res = drainRemoveResources_[i];
						if ( res != nil && [res conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = res;
							[rset removeAllocation:alloc];
						}
					}
					for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
						id<MTLResource> res = drainAddResources_[i];
						if ( res != nil && [res conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = res;
							[rset addAllocation:alloc];
						}
					}
				}
				[rset commit];
				[rset requestResidency];
				residencyCommitCount_.fetch_add( 1ull, std::memory_order_acq_rel );
				residencySetAllocationCount_.store( static_cast<uint32_t>( rset.allocationCount ),
													std::memory_order_release );
				committedNative = true;
			}
		}
#endif
		// Release drained ARC references outside residencyLock_ so dealloc never runs under it.
		for ( uint32_t i = 0u; i < drainRemCount; ++i ) {
			drainRemoveResources_[i] = nil;
		}
		for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
			drainAddResources_[i] = nil;
		}
		if ( !committedNative ) {
			if ( fullResync ) {
				fullResyncCount_.fetch_add( 1ull, std::memory_order_acq_rel );
			}
			residencyCommitCount_.fetch_add( 1ull, std::memory_order_acq_rel );
		}
	}

	[[nodiscard]] bool isSlotResourceCleared( uint32_t idx ) const noexcept {
		ScopedUnfairLock guard( residencyLock_ );
		return ( idx < slotResources_.size() ) ? ( slotResources_[idx] == nil ) : true;
	}
	[[nodiscard]] bool usesNativeResidencySet() const noexcept {
		ScopedUnfairLock commitGuard( commitLock_ );
		return usesNativeResidencySet_;
	}
	[[nodiscard]] bool isAttachedToQueue() const noexcept {
		ScopedUnfairLock commitGuard( commitLock_ );
		return attachedToQueue_;
	}
	[[nodiscard]] uint64_t residencyCommitCount() const noexcept {
		return residencyCommitCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t fullResyncCount() const noexcept {
		return fullResyncCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint32_t residencySetAllocationCount() const noexcept {
		return residencySetAllocationCount_.load( std::memory_order_acquire );
	}
#endif // __OBJC__
};

// ============================================================================
// Runtime Metal 3.1 Shader Compilation Helper (Preserves Exact Original __LINE__)
// ============================================================================

#ifdef __OBJC__
namespace detail {

[[nodiscard]] inline bool readDiagSourceFile( const char* relPath, std::string& out ) {
	std::ifstream f( relPath, std::ios::binary );
	if ( !f ) {
		f.open( std::string( "OrraMetal/" ) + relPath, std::ios::binary );
	}
	if ( !f ) {
		f.open( std::string( "../" ) + relPath, std::ios::binary );
	}
	if ( !f ) {
		return false;
	}
	out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
	return true;
}

} // namespace detail

[[nodiscard]] inline id<MTLLibrary> compileDiagnosticsMetalLibrary(
	id<MTLDevice> device, std::string& outError,
	const char* headerRelPath = "OrraMetal/Engine/Render/Diagnostics/OrraSharedMath.h",
	const char* metalRelPath = "OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.metal" ) {
	outError.clear();
	if ( device == nil ) {
		outError = "MTLDevice is nil";
		return nil;
	}
	std::string headerSrc;
	std::string metalSrc;
	if ( !detail::readDiagSourceFile( headerRelPath, headerSrc ) ) {
		outError = std::string( "Failed to read shader header: " ) + headerRelPath;
		return nil;
	}
	if ( !detail::readDiagSourceFile( metalRelPath, metalSrc ) ) {
		outError = std::string( "Failed to read metal shader: " ) + metalRelPath;
		return nil;
	}
	if ( headerSrc.starts_with( "#pragma once" ) ) {
		const size_t nl = headerSrc.find( '\n' );
		if ( nl != std::string::npos ) {
			headerSrc.erase( 0u, nl + 1u );
		}
	}
	// Reset preprocessor __LINE__ to 1 immediately before the .metal source so GPU
	// diagnostic traps report exact 1-based line numbers matching the original file!
	const std::string combined = headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSError* err = nil;
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil ) ? err.localizedDescription.UTF8String
																	 : "Unknown Metal compilation error";
	}
	return lib;
}
#endif // __OBJC__

} // namespace engine::render::diag
