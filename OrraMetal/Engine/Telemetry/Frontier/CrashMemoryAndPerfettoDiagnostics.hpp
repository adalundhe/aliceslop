#pragma once
#ifndef ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_HPP_INCLUDED
#define ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_HPP_INCLUDED

// ============================================================================
// OrraMetal Cutting-Edge Pillar 8 — Crash, Memory & Perfetto Diagnostics
//
// Core Systems (namespace engine::telemetry::frontier):
//   1. UnifiedPerfettoTimeline + ScopedPerfettoZone:
//        Lock-free multi-producer ring buffer recording multi-threaded CPU
//        scopes & Metal GPU pass intervals with zero steady-state heap allocs,
//        exporting strict RFC 8259 Chrome-Trace / Perfetto JSON.
//   2. MemoryAndVramLeakProfiler:
//        Zero-steady-state-alloc open-addressing tracker for CPU heap & Metal
//        MTLHeap/VRAM allocations across domains, Snapshot Marks -> exact
//        Leak Diffs, real external fragmentation over free-block spans, and
//        per-domain budget alarms.
//   3. FlightRecorder & FlightRecorderAndCrashHandler:
//        Wait-free breadcrumb ring + ping-pong active GPU pass state readable
//        from an async-signal-safe POSIX sigaction handler (SIGSEGV, SIGABRT,
//        SIGBUS, SIGFPE, SIGILL) using pre-allocated static storage,
//        backtrace()/backtrace_symbols_fd(), raw open/write/fsync/close/rename,
//        plus deterministic non-fatal simulateCrashBundleDump() for tests.
//
// Pure C++20 (-std=c++20 -Wall -Wextra -Werror) with optional #ifdef __OBJC__
// Metal GPU helpers. Zero Game/ dependencies.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.h"
#include "Engine/Telemetry/Profiler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <mach/mach_time.h>
#endif

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::telemetry::frontier {

static_assert( std::atomic<uint64_t>::is_always_lock_free,
			   "UnifiedPerfettoTimeline & FlightRecorder require lock-free 64-bit atomics" );
static_assert( std::atomic<uint32_t>::is_always_lock_free,
			   "UnifiedPerfettoTimeline & FlightRecorder require lock-free 32-bit atomics" );

namespace detail {

inline void cpuPauseYield() noexcept {
#if defined( __aarch64__ )
	asm volatile( "yield" ::: "memory" );
#elif defined( __x86_64__ ) || defined( _M_X64 )
	asm volatile( "pause" ::: "memory" );
#endif
}

[[nodiscard]] inline uint64_t splitmix64Hash( uint64_t x ) noexcept {
	x += 0x9E3779B97F4A7C15ull;
	x = ( x ^ ( x >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
	x = ( x ^ ( x >> 27u ) ) * 0x94D049BB133111EBull;
	return x ^ ( x >> 31u );
}

[[nodiscard]] inline uint32_t currentThreadIdFast() noexcept {
	static thread_local uint32_t cachedTid = 0u;
	if ( cachedTid == 0u ) {
#if defined( __APPLE__ )
		uint64_t rawTid = 0ull;
		if ( ::pthread_threadid_np( nullptr, &rawTid ) == 0 && rawTid != 0ull ) {
			const uint32_t folded = static_cast<uint32_t>( rawTid ^ ( rawTid >> 32u ) );
			cachedTid = ( folded != 0u ) ? folded : 1u;
		} else {
			const uint64_t ptrVal = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ::pthread_self() ) );
			const uint32_t folded = static_cast<uint32_t>( splitmix64Hash( ptrVal ) );
			cachedTid = ( folded != 0u ) ? folded : 1u;
		}
#else
		const uint64_t ptrVal = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ::pthread_self() ) );
		const uint32_t folded = static_cast<uint32_t>( splitmix64Hash( ptrVal ) );
		cachedTid = ( folded != 0u ) ? folded : 1u;
#endif
	}
	return cachedTid;
}

[[nodiscard]] inline uint32_t currentThreadIdAsyncSignalSafe() noexcept {
	// Avoid TLS lazy initialization inside POSIX signal handlers.
	const uint64_t ptrVal = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ::pthread_self() ) );
	const uint32_t folded = static_cast<uint32_t>( splitmix64Hash( ptrVal ) );
	return ( folded != 0u ) ? folded : 1u;
}

[[nodiscard]] inline uint64_t hostMonotonicTimeNs() noexcept {
#if defined( __APPLE__ )
	static const mach_timebase_info_data_t kTb = []() noexcept {
		mach_timebase_info_data_t tb{ 1u, 1u };
		(void)::mach_timebase_info( &tb );
		if ( tb.denom == 0u ) {
			tb.numer = 1u;
			tb.denom = 1u;
		}
		return tb;
	}();
	const uint64_t raw = ::mach_absolute_time();
	const __uint128_t ns = ( __uint128_t( raw ) * __uint128_t( kTb.numer ) ) / __uint128_t( kTb.denom );
	return static_cast<uint64_t>( ns );
#else
	return engine::telemetry::ticksToNs( engine::telemetry::readHardwareCounter() );
#endif
}

[[nodiscard]] inline uint64_t elapsedNsSince( uint64_t epochTicks ) noexcept {
	const uint64_t nowTicks = engine::telemetry::readHardwareCounter();
	return ( nowTicks >= epochTicks ) ? engine::telemetry::ticksToNs( nowTicks - epochTicks ) : 0ull;
}

inline void appendNsAsUsDecimal( std::string& out, uint64_t ns ) {
	const uint64_t wholeUs = ns / 1000ull;
	const uint64_t fracNs = ns % 1000ull;
	char buf[32]{};
	const int n = std::snprintf( buf, sizeof( buf ), "%llu.%03llu",
								 static_cast<unsigned long long>( wholeUs ),
								 static_cast<unsigned long long>( fracNs ) );
	if ( n > 0 ) {
		out.append( buf, static_cast<size_t>( n ) );
	}
}

inline void appendLocaleIndependentFixed6( std::string& out, double val ) {
	if ( !std::isfinite( val ) ) {
		out.append( "0.000000" );
		return;
	}
	const bool neg = ( val < 0.0 );
	const double mag = std::fabs( val );
	if ( mag < 1.0e12 ) {
		const uint64_t scaled = static_cast<uint64_t>( std::llround( mag * 1'000'000.0 ) );
		const uint64_t whole = scaled / 1'000'000ull;
		const uint64_t frac = scaled % 1'000'000ull;
		char buf[40]{};
		const int n = std::snprintf( buf, sizeof( buf ), "%s%llu.%06llu", ( neg && scaled != 0ull ) ? "-" : "",
									 static_cast<unsigned long long>( whole ),
									 static_cast<unsigned long long>( frac ) );
		if ( n > 0 ) {
			out.append( buf, static_cast<size_t>( n ) );
		}
		return;
	}
	char buf[64]{};
	const int n = std::snprintf( buf, sizeof( buf ), "%.6e", val );
	if ( n > 0 ) {
		for ( int i = 0; i < n; ++i ) {
			if ( buf[i] == ',' ) {
				buf[i] = '.';
			}
		}
		out.append( buf, static_cast<size_t>( n ) );
	} else {
		out.append( "0.000000" );
	}
}

inline void appendJsonEscaped( std::string& out, std::string_view text ) {
	out.push_back( '"' );
	for ( size_t i = 0u; i < text.size(); ) {
		const unsigned char uc = static_cast<unsigned char>( text[i] );
		if ( uc < 0x80u ) {
			const char c = static_cast<char>( uc );
			switch ( c ) {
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
					if ( uc < 0x20u ) {
						char hexBuf[8]{};
						std::snprintf( hexBuf, sizeof( hexBuf ), "\\u%04x", static_cast<unsigned>( uc ) );
						out.append( hexBuf );
					} else {
						out.push_back( c );
					}
					break;
			}
			++i;
			continue;
		}
		// Validate UTF-8 multibyte sequence so output JSON is always strict valid UTF-8.
		size_t seqLen = 0u;
		uint32_t cp = 0u;
		if ( ( uc & 0xE0u ) == 0xC0u && uc >= 0xC2u && ( i + 1u ) < text.size() ) {
			const unsigned char b1 = static_cast<unsigned char>( text[i + 1u] );
			if ( ( b1 & 0xC0u ) == 0x80u ) {
				seqLen = 2u;
				cp = ( static_cast<uint32_t>( uc & 0x1Fu ) << 6u ) | static_cast<uint32_t>( b1 & 0x3Fu );
			}
		} else if ( ( uc & 0xF0u ) == 0xE0u && ( i + 2u ) < text.size() ) {
			const unsigned char b1 = static_cast<unsigned char>( text[i + 1u] );
			const unsigned char b2 = static_cast<unsigned char>( text[i + 2u] );
			if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u ) {
				cp = ( static_cast<uint32_t>( uc & 0x0Fu ) << 12u ) |
					 ( static_cast<uint32_t>( b1 & 0x3Fu ) << 6u ) | static_cast<uint32_t>( b2 & 0x3Fu );
				if ( cp >= 0x800u && !( cp >= 0xD800u && cp <= 0xDFFFu ) ) {
					seqLen = 3u;
				}
			}
		} else if ( ( uc & 0xF8u ) == 0xF0u && uc <= 0xF4u && ( i + 3u ) < text.size() ) {
			const unsigned char b1 = static_cast<unsigned char>( text[i + 1u] );
			const unsigned char b2 = static_cast<unsigned char>( text[i + 2u] );
			const unsigned char b3 = static_cast<unsigned char>( text[i + 3u] );
			if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u && ( b3 & 0xC0u ) == 0x80u ) {
				cp = ( static_cast<uint32_t>( uc & 0x07u ) << 18u ) |
					 ( static_cast<uint32_t>( b1 & 0x3Fu ) << 12u ) |
					 ( static_cast<uint32_t>( b2 & 0x3Fu ) << 6u ) | static_cast<uint32_t>( b3 & 0x3Fu );
				if ( cp >= 0x10000u && cp <= 0x10FFFFu ) {
					seqLen = 4u;
				}
			}
		}
		if ( seqLen > 0u ) {
			out.append( text.data() + i, seqLen );
			i += seqLen;
		} else {
			out.append( "\\ufffd" );
			++i;
		}
	}
	out.push_back( '"' );
}

[[nodiscard]] inline const char* posixSignalNameAsyncSafe( int32_t sig ) noexcept {
	switch ( sig ) {
		case SIGSEGV:
			return "SIGSEGV";
		case SIGABRT:
			return "SIGABRT";
		case SIGBUS:
			return "SIGBUS";
		case SIGFPE:
			return "SIGFPE";
		case SIGILL:
			return "SIGILL";
		case SIGINT:
			return "SIGINT";
		case SIGTERM:
			return "SIGTERM";
		default:
			return "SIGUNKNOWN";
	}
}

[[nodiscard]] inline const char* memoryDomainCStrAsyncSafe( MemoryDomainTag tag ) noexcept {
	switch ( tag ) {
		case kMemRender:
			return "Render";
		case kMemPhysics:
			return "Physics";
		case kMemAudio:
			return "Audio";
		case kMemStreaming:
			return "Streaming";
		case kMemAnimation:
			return "Animation";
		case kMemWeather:
			return "Weather";
		case kMemVramTexture:
			return "VramTexture";
		case kMemVramBuffer:
			return "VramBuffer";
		case kMemGeneral:
			return "General";
	}
	return "Unknown";
}

[[nodiscard]] inline const char* gpuStatusCStrAsyncSafe( uint32_t status ) noexcept {
	switch ( status ) {
		case kGpuCmdStatusNotEnqueued:
			return "NotEnqueued";
		case kGpuCmdStatusEnqueued:
			return "Enqueued";
		case kGpuCmdStatusCommitted:
			return "Committed";
		case kGpuCmdStatusScheduled:
			return "Scheduled";
		case kGpuCmdStatusCompleted:
			return "Completed";
		case kGpuCmdStatusError:
			return "Error";
		default:
			return "Unknown";
	}
}

// Strictly POSIX async-signal-safe buffered writer over a raw file descriptor.
// Zero heap allocations, zero stdio/locale locks, zero snprintf calls.
class AsyncSafeFdWriter {
	int fd_ = -1;
	char* buf_ = nullptr;
	size_t cap_ = 0u;
	size_t len_ = 0u;
	uint64_t totalWritten_ = 0ull;
	bool hadError_ = false;
	int32_t lastErrno_ = 0;

	void writeAllRaw( const char* data, size_t count ) noexcept {
		size_t offset = 0u;
		while ( offset < count ) {
			const ssize_t n = ::write( fd_, data + offset, count - offset );
			if ( n > 0 ) {
				offset += static_cast<size_t>( n );
				totalWritten_ += static_cast<uint64_t>( n );
			} else if ( n < 0 && errno == EINTR ) {
				continue;
			} else {
				hadError_ = true;
				lastErrno_ = ( n < 0 ) ? static_cast<int32_t>( errno ) : EIO;
				return;
			}
		}
	}

public:
	AsyncSafeFdWriter( int fd, char* scratchBuf, size_t scratchCap ) noexcept
		: fd_( fd ), buf_( scratchBuf ), cap_( scratchCap ) {}

	void flush() noexcept {
		if ( len_ == 0u || hadError_ ) {
			len_ = 0u;
			return;
		}
		writeAllRaw( buf_, len_ );
		len_ = 0u;
	}

	void appendBytes( const char* data, size_t count ) noexcept {
		if ( hadError_ || data == nullptr || count == 0u ) {
			return;
		}
		if ( buf_ == nullptr || cap_ == 0u ) {
			writeAllRaw( data, count );
			return;
		}
		if ( count >= cap_ ) {
			flush();
			if ( !hadError_ ) {
				writeAllRaw( data, count );
			}
			return;
		}
		if ( len_ + count > cap_ ) {
			flush();
			if ( hadError_ ) {
				return;
			}
		}
		std::memcpy( buf_ + len_, data, count );
		len_ += count;
	}

	void appendChar( char c ) noexcept { appendBytes( &c, 1u ); }

	void appendCStr( const char* s ) noexcept {
		if ( s == nullptr ) {
			return;
		}
		size_t n = 0u;
		while ( s[n] != '\0' ) {
			++n;
		}
		appendBytes( s, n );
	}

	void appendFixedCString( const char* s, size_t maxBytes ) noexcept {
		if ( s == nullptr ) {
			return;
		}
		size_t n = 0u;
		while ( n < maxBytes && s[n] != '\0' ) {
			++n;
		}
		appendBytes( s, n );
	}

	void appendUInt64( uint64_t value ) noexcept {
		char tmp[24]{};
		size_t idx = 0u;
		if ( value == 0ull ) {
			tmp[idx++] = '0';
		} else {
			char rev[24]{};
			size_t r = 0u;
			while ( value > 0ull && r < sizeof( rev ) ) {
				rev[r++] = static_cast<char>( '0' + ( value % 10ull ) );
				value /= 10ull;
			}
			while ( r > 0u ) {
				tmp[idx++] = rev[--r];
			}
		}
		appendBytes( tmp, idx );
	}

	void appendInt64( int64_t value ) noexcept {
		if ( value < 0 ) {
			appendChar( '-' );
			const uint64_t mag = static_cast<uint64_t>( -( value + 1 ) ) + 1ull;
			appendUInt64( mag );
		} else {
			appendUInt64( static_cast<uint64_t>( value ) );
		}
	}

	void appendHex64( uint64_t value ) noexcept {
		static constexpr char kHexDigits[16] = {
			'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
		};
		char tmp[18]{};
		tmp[0] = '0';
		tmp[1] = 'x';
		for ( int shift = 60, out = 2; shift >= 0; shift -= 4, ++out ) {
			tmp[out] = kHexDigits[( value >> static_cast<unsigned>( shift ) ) & 0xFull];
		}
		appendBytes( tmp, 18u );
	}

	[[nodiscard]] bool ok() const noexcept { return !hadError_; }
	[[nodiscard]] int32_t lastErrno() const noexcept { return lastErrno_; }
	[[nodiscard]] uint64_t totalWritten() const noexcept { return totalWritten_; }
};

} // namespace detail

// ============================================================================
// 1. UnifiedPerfettoTimeline + ScopedPerfettoZone
//    Lock-Free Multi-Producer CPU + Metal GPU Ring & Chrome-Trace JSON Export
// ============================================================================

class UnifiedPerfettoTimeline {
	struct alignas( 64 ) AtomicTraceSlot {
		std::atomic<uint64_t> state{ 0ull };  // even = idle/published, odd = slot exclusively held
		std::atomic<uint64_t> ticket{ 0ull }; // 1-based monotonic write ticket
		TraceEventRecord record{};

		void acquire() noexcept {
			uint64_t expected = state.load( std::memory_order_acquire );
			for ( ;; ) {
				if ( ( expected & 1ull ) != 0ull ) {
					detail::cpuPauseYield();
					expected = state.load( std::memory_order_acquire );
					continue;
				}
				if ( state.compare_exchange_weak( expected, expected + 1ull, std::memory_order_acq_rel,
												  std::memory_order_acquire ) ) {
					return;
				}
			}
		}

		void release() noexcept {
			const uint64_t cur = state.load( std::memory_order_relaxed );
			state.store( cur + 1ull, std::memory_order_release );
		}
	};

	bool enabled_ = false;
	bool enableCounterEvents_ = true;
	bool enableGpuEvents_ = true;
	uint32_t cpuProcessId_ = 1u;
	uint32_t gpuProcessId_ = 2u;
	uint32_t maxGpuQueues_ = 8u;
	size_t exportReserveBytes_ = 65536u;
	size_t capacity_ = 0u;
	size_t mask_ = 0u;
	std::atomic<uint64_t> epochHostNs_{ 0ull };
	std::unique_ptr<AtomicTraceSlot[]> slots_{};
	alignas( 64 ) std::atomic<uint64_t> writeCursor_{ 0ull };
	alignas( 64 ) std::atomic<uint64_t> resetBaseTicket_{ 0ull };
	alignas( 64 ) std::atomic<uint64_t> gpuEventsWritten_{ 0ull };
	alignas( 64 ) std::atomic<uint64_t> resetBaseGpuEvents_{ 0ull };

public:
	UnifiedPerfettoTimeline() noexcept = default;

	explicit UnifiedPerfettoTimeline( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) { init( cfg ); }

	UnifiedPerfettoTimeline( const UnifiedPerfettoTimeline& ) = delete;
	UnifiedPerfettoTimeline& operator=( const UnifiedPerfettoTimeline& ) = delete;

	void init( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		writeCursor_.store( 0ull, std::memory_order_release );
		resetBaseTicket_.store( 0ull, std::memory_order_release );
		gpuEventsWritten_.store( 0ull, std::memory_order_release );
		resetBaseGpuEvents_.store( 0ull, std::memory_order_release );

		if ( !cfg.enabled || !cfg.perfetto.enabled ) {
			enabled_ = false;
			enableCounterEvents_ = false;
			enableGpuEvents_ = false;
			capacity_ = 0u;
			mask_ = 0u;
			epochHostNs_.store( 0ull, std::memory_order_release );
			slots_.reset();
			return;
		}

		const size_t desiredCap =
			std::bit_ceil( std::max<size_t>( static_cast<size_t>( cfg.perfetto.traceRingCapacity ), 64u ) );
		slots_ = std::make_unique<AtomicTraceSlot[]>( desiredCap );
		capacity_ = desiredCap;
		mask_ = desiredCap - 1u;
		cpuProcessId_ = std::max<uint32_t>( cfg.perfetto.cpuProcessId, 1u );
		gpuProcessId_ =
			( cfg.perfetto.gpuProcessId != cpuProcessId_ && cfg.perfetto.gpuProcessId != 0u )
				? cfg.perfetto.gpuProcessId
				: ( cpuProcessId_ + 1u );
		maxGpuQueues_ = std::max<uint32_t>( cfg.perfetto.maxGpuQueues, 1u );
		exportReserveBytes_ = std::max<size_t>( cfg.perfetto.defaultExportReserveBytes, 1024u );
		enableCounterEvents_ = cfg.perfetto.enableCounterEvents;
		enableGpuEvents_ = cfg.perfetto.enableGpuEvents;
		epochHostNs_.store( detail::hostMonotonicTimeNs(), std::memory_order_release );
		enabled_ = true;
	}

	void reset() noexcept {
		auto advanceFloor = []( std::atomic<uint64_t>& floor, uint64_t target ) noexcept {
			uint64_t cur = floor.load( std::memory_order_acquire );
			while ( target > cur && !floor.compare_exchange_weak( cur, target, std::memory_order_acq_rel,
																  std::memory_order_acquire ) ) {
			}
		};
		if ( !enabled_ || !slots_ ) {
			advanceFloor( resetBaseTicket_, writeCursor_.load( std::memory_order_acquire ) );
			advanceFloor( resetBaseGpuEvents_, gpuEventsWritten_.load( std::memory_order_acquire ) );
			return;
		}
		epochHostNs_.store( detail::hostMonotonicTimeNs(), std::memory_order_release );
		// Never rewind writeCursor_ while concurrent writers may still hold in-flight tickets:
		// monotonically advance resetBaseTicket_ to the current writeCursor_ floor instead so
		// post-reset tickets are always strictly greater than any stale pre-reset slot ticket.
		advanceFloor( resetBaseTicket_, writeCursor_.load( std::memory_order_acquire ) );
		advanceFloor( resetBaseGpuEvents_, gpuEventsWritten_.load( std::memory_order_acquire ) );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] size_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] uint32_t cpuProcessId() const noexcept { return cpuProcessId_; }
	[[nodiscard]] uint32_t gpuProcessId() const noexcept { return gpuProcessId_; }
	[[nodiscard]] uint32_t maxGpuQueues() const noexcept { return maxGpuQueues_; }
	[[nodiscard]] uint64_t epochHostNs() const noexcept { return epochHostNs_.load( std::memory_order_acquire ); }
	[[nodiscard]] double epochHostSec() const noexcept {
		return static_cast<double>( epochHostNs_.load( std::memory_order_acquire ) ) * 1.0e-9;
	}

	[[nodiscard]] uint64_t nowNs() const noexcept {
		if ( !enabled_ ) {
			return 0ull;
		}
		const uint64_t epochNs = epochHostNs_.load( std::memory_order_acquire );
		const uint64_t curHostNs = detail::hostMonotonicTimeNs();
		return ( curHostNs >= epochNs ) ? ( curHostNs - epochNs ) : 0ull;
	}

	[[nodiscard]] static uint32_t currentThreadId() noexcept { return detail::currentThreadIdFast(); }

	[[nodiscard]] uint64_t totalEventsWritten() const noexcept {
		const uint64_t base = resetBaseTicket_.load( std::memory_order_acquire );
		const uint64_t cur = writeCursor_.load( std::memory_order_acquire );
		return ( cur >= base ) ? ( cur - base ) : 0ull;
	}

	[[nodiscard]] uint64_t gpuEventsWritten() const noexcept {
		const uint64_t base = resetBaseGpuEvents_.load( std::memory_order_acquire );
		const uint64_t cur = gpuEventsWritten_.load( std::memory_order_acquire );
		return ( cur >= base ) ? ( cur - base ) : 0ull;
	}

	[[nodiscard]] uint64_t droppedEvents() const noexcept {
		const uint64_t written = totalEventsWritten();
		return ( capacity_ > 0u && written > static_cast<uint64_t>( capacity_ ) )
				   ? ( written - static_cast<uint64_t>( capacity_ ) )
				   : 0ull;
	}

	// Zero-allocation lock-free event publish into the shared MPSC/MPMC ring.
	void recordEvent( const TraceEventRecord& rec ) noexcept {
		if ( !enabled_ || !slots_ ) {
			return;
		}
		const uint64_t ticket = writeCursor_.fetch_add( 1ull, std::memory_order_acq_rel );
		const uint64_t nextTicket = ticket + 1ull;
		AtomicTraceSlot& slot = slots_[static_cast<size_t>( ticket ) & mask_];
		slot.acquire();
		if ( nextTicket > slot.ticket.load( std::memory_order_relaxed ) ) {
			slot.record = rec;
			slot.ticket.store( nextTicket, std::memory_order_release );
		}
		slot.release();
	}

	void recordComplete( std::string_view name, uint64_t startNs, uint64_t durationNs,
						 uint32_t categoryHash = 0u, uint32_t threadId = 0u,
						 uint16_t flags = kTraceFlagNone ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = startNs;
		rec.durationNs = durationNs;
		rec.threadOrQueueId = ( threadId != 0u ) ? threadId : currentThreadId();
		rec.categoryHash = categoryHash;
		rec.kind = kTraceCompleteX;
		rec.flags = flags;
		rec.setName( name.empty() ? std::string_view( "Scope" ) : name );
		recordEvent( rec );
	}

	void recordBegin( std::string_view name, uint32_t categoryHash = 0u, uint32_t threadId = 0u ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = nowNs();
		rec.threadOrQueueId = ( threadId != 0u ) ? threadId : currentThreadId();
		rec.categoryHash = categoryHash;
		rec.kind = kTraceBeginB;
		rec.setName( name.empty() ? std::string_view( "Begin" ) : name );
		recordEvent( rec );
	}

	void recordEnd( std::string_view name, uint32_t categoryHash = 0u, uint32_t threadId = 0u ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = nowNs();
		rec.threadOrQueueId = ( threadId != 0u ) ? threadId : currentThreadId();
		rec.categoryHash = categoryHash;
		rec.kind = kTraceEndE;
		rec.setName( name.empty() ? std::string_view( "End" ) : name );
		recordEvent( rec );
	}

	void recordInstant( std::string_view name, uint32_t categoryHash = 0u, uint32_t threadId = 0u ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = nowNs();
		rec.threadOrQueueId = ( threadId != 0u ) ? threadId : currentThreadId();
		rec.categoryHash = categoryHash;
		rec.kind = kTraceInstantI;
		rec.setName( name.empty() ? std::string_view( "Instant" ) : name );
		recordEvent( rec );
	}

	void recordCounter( std::string_view name, float value, uint32_t categoryHash = 0u,
						uint32_t threadId = 0u ) noexcept {
		if ( !enabled_ || !enableCounterEvents_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = nowNs();
		rec.threadOrQueueId = ( threadId != 0u ) ? threadId : currentThreadId();
		rec.categoryHash = categoryHash;
		rec.counterValue = std::isfinite( value ) ? value : 0.0f;
		rec.kind = kTraceCounterC;
		rec.flags = kTraceFlagCounterFloat;
		rec.setName( name.empty() ? std::string_view( "Counter" ) : name );
		recordEvent( rec );
	}

	void recordGpuPass( std::string_view passName, uint64_t gpuStartNs, uint64_t gpuEndNs,
						uint32_t queueIdx = 0u, uint32_t categoryHash = 0u ) noexcept {
		if ( !enabled_ || !enableGpuEvents_ ) {
			return;
		}
		TraceEventRecord rec{};
		rec.timestampNs = gpuStartNs;
		rec.durationNs = ( gpuEndNs >= gpuStartNs ) ? ( gpuEndNs - gpuStartNs ) : 0ull;
		rec.threadOrQueueId = ( maxGpuQueues_ > 0u ) ? ( queueIdx % maxGpuQueues_ ) : queueIdx;
		rec.categoryHash = categoryHash;
		rec.kind = kTraceGpuPass;
		rec.flags = kTraceFlagGpu;
		rec.setName( passName.empty() ? std::string_view( "GpuPass" ) : passName );
		recordEvent( rec );
		gpuEventsWritten_.fetch_add( 1ull, std::memory_order_relaxed );
	}

	// Converts host-clock seconds (e.g. Metal GPUStartTime/GPUEndTime or CACurrentMediaTime)
	// into the unified session epoch shared with CPU nowNs().
	void recordHostTimeGpuPass( std::string_view passName, double gpuStartHostSec, double gpuEndHostSec,
								uint32_t queueIdx = 0u, uint32_t categoryHash = 0u ) noexcept {
		if ( !enabled_ || !enableGpuEvents_ ) {
			return;
		}
		if ( !std::isfinite( gpuStartHostSec ) || !std::isfinite( gpuEndHostSec ) || gpuStartHostSec <= 0.0 ||
			 gpuEndHostSec < gpuStartHostSec ) {
			return;
		}
		const uint64_t epochNs = epochHostNs_.load( std::memory_order_acquire );
		const uint64_t rawStartNs = static_cast<uint64_t>( gpuStartHostSec * 1.0e9 );
		const uint64_t rawEndNs = static_cast<uint64_t>( gpuEndHostSec * 1.0e9 );
		const uint64_t relStartNs = ( rawStartNs >= epochNs ) ? ( rawStartNs - epochNs ) : 0ull;
		const uint64_t relEndNs = ( rawEndNs >= epochNs ) ? ( rawEndNs - epochNs ) : relStartNs;
		recordGpuPass( passName, relStartNs, std::max( relEndNs, relStartNs ), queueIdx, categoryHash );
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	void recordMetalCommandBufferPass( std::string_view passName, id<MTLCommandBuffer> cmdBuf,
									   uint32_t queueIdx = 0u, uint32_t categoryHash = 0u ) noexcept {
		if ( !enabled_ || !enableGpuEvents_ || cmdBuf == nil ) {
			return;
		}
		recordHostTimeGpuPass( passName, cmdBuf.GPUStartTime, cmdBuf.GPUEndTime, queueIdx, categoryHash );
	}
#endif

	// Returns retained events in exact monotonic write order since the most recent init()/reset().
	[[nodiscard]] std::vector<TraceEventRecord> snapshotRecords() const {
		std::vector<TraceEventRecord> out;
		if ( !enabled_ || !slots_ || capacity_ == 0u ) {
			return out;
		}
		const uint64_t baseTicket = resetBaseTicket_.load( std::memory_order_acquire );
		const uint64_t cursor = writeCursor_.load( std::memory_order_acquire );
		if ( cursor <= baseTicket ) {
			return out;
		}
		const uint64_t writtenSinceReset = cursor - baseTicket;
		const uint64_t retained = std::min<uint64_t>( writtenSinceReset, static_cast<uint64_t>( capacity_ ) );
		const uint64_t startTicket = cursor - retained;
		out.reserve( static_cast<size_t>( retained ) );

		for ( uint64_t i = 0ull; i < retained; ++i ) {
			const uint64_t expectedTicket = startTicket + i + 1ull;
			AtomicTraceSlot& slot = slots_[static_cast<size_t>( startTicket + i ) & mask_];
			slot.acquire();
			const uint64_t published = slot.ticket.load( std::memory_order_acquire );
			TraceEventRecord copy{};
			const bool valid = ( published == expectedTicket );
			if ( valid ) {
				copy = slot.record;
			}
			slot.release();
			if ( valid ) {
				out.push_back( copy );
			}
		}
		return out;
	}

	// Formats strict RFC 8259 Chrome Trace / Perfetto JSON loadable directly
	// in ui.perfetto.dev and chrome://tracing.
	void formatChromeTraceJson( std::string& out ) const {
		out.clear();
		const auto records = snapshotRecords();
		const size_t estBytes = std::max<size_t>( exportReserveBytes_, records.size() * 160u + 512u );
		out.reserve( estBytes );

		char numBuf[256]{};
		std::snprintf( numBuf, sizeof( numBuf ),
					   "{\"displayTimeUnit\":\"ns\",\"metadata\":{\"exporter\":\"OrraMetal."
					   "UnifiedPerfettoTimeline\",\"totalEventsWritten\":%llu,\"retainedEvents\":%zu,"
					   "\"ringCapacity\":%zu,\"gpuEventsWritten\":%llu},\"traceEvents\":[\n",
					   static_cast<unsigned long long>( totalEventsWritten() ), records.size(), capacity_,
					   static_cast<unsigned long long>( gpuEventsWritten() ) );
		out.append( numBuf );

		bool first = true;
		auto appendComma = [&]() {
			if ( !first ) {
				out.append( ",\n" );
			}
			first = false;
		};

		appendComma();
		std::snprintf( numBuf, sizeof( numBuf ),
					   "{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":%u,\"tid\":0,"
					   "\"args\":{\"name\":\"Engine CPU\"}}",
					   static_cast<unsigned>( cpuProcessId_ ) );
		out.append( numBuf );

		appendComma();
		std::snprintf( numBuf, sizeof( numBuf ),
					   "{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":%u,\"tid\":0,"
					   "\"args\":{\"name\":\"Metal GPU\"}}",
					   static_cast<unsigned>( gpuProcessId_ ) );
		out.append( numBuf );

		for ( const TraceEventRecord& rec : records ) {
			const uint32_t pid = ( rec.kind == kTraceGpuPass ) ? gpuProcessId_ : cpuProcessId_;
			const std::string_view phase = traceEventKindPhase( rec.kind );
			const std::string_view cat = traceEventKindCategory( rec.kind );

			appendComma();
			out.append( "{\"name\":" );
			detail::appendJsonEscaped( out, rec.nameView() );
			out.append( ",\"cat\":\"" );
			out.append( cat );
			out.append( "\",\"ph\":\"" );
			out.append( phase );
			out.append( "\"," );

			if ( rec.kind == kTraceGpuPass ) {
				out.append( "\"ts\":" );
				detail::appendNsAsUsDecimal( out, rec.timestampNs );
				out.append( ",\"dur\":" );
				detail::appendNsAsUsDecimal( out, rec.durationNs );
				std::snprintf( numBuf, sizeof( numBuf ),
							   ",\"pid\":%u,\"tid\":%u,"
							   "\"args\":{\"queue\":%u,\"catHash\":%u,\"flags\":%u}}",
							   static_cast<unsigned>( pid ), static_cast<unsigned>( rec.threadOrQueueId ),
							   static_cast<unsigned>( rec.threadOrQueueId ),
							   static_cast<unsigned>( rec.categoryHash ), static_cast<unsigned>( rec.flags ) );
				out.append( numBuf );
			} else if ( rec.kind == kTraceCompleteX ) {
				out.append( "\"ts\":" );
				detail::appendNsAsUsDecimal( out, rec.timestampNs );
				out.append( ",\"dur\":" );
				detail::appendNsAsUsDecimal( out, rec.durationNs );
				std::snprintf( numBuf, sizeof( numBuf ),
							   ",\"pid\":%u,\"tid\":%u,"
							   "\"args\":{\"catHash\":%u,\"flags\":%u}}",
							   static_cast<unsigned>( pid ), static_cast<unsigned>( rec.threadOrQueueId ),
							   static_cast<unsigned>( rec.categoryHash ), static_cast<unsigned>( rec.flags ) );
				out.append( numBuf );
			} else if ( rec.kind == kTraceCounterC ) {
				const double val =
					std::isfinite( static_cast<double>( rec.counterValue ) )
						? static_cast<double>( rec.counterValue )
						: 0.0;
				out.append( "\"ts\":" );
				detail::appendNsAsUsDecimal( out, rec.timestampNs );
				std::snprintf( numBuf, sizeof( numBuf ), ",\"pid\":%u,\"tid\":%u,\"args\":{\"value\":",
							   static_cast<unsigned>( pid ), static_cast<unsigned>( rec.threadOrQueueId ) );
				out.append( numBuf );
				detail::appendLocaleIndependentFixed6( out, val );
				std::snprintf( numBuf, sizeof( numBuf ), ",\"catHash\":%u}}",
							   static_cast<unsigned>( rec.categoryHash ) );
				out.append( numBuf );
			} else if ( rec.kind == kTraceInstantI ) {
				out.append( "\"s\":\"t\",\"ts\":" );
				detail::appendNsAsUsDecimal( out, rec.timestampNs );
				std::snprintf( numBuf, sizeof( numBuf ),
							   ",\"pid\":%u,\"tid\":%u,"
							   "\"args\":{\"catHash\":%u,\"flags\":%u}}",
							   static_cast<unsigned>( pid ), static_cast<unsigned>( rec.threadOrQueueId ),
							   static_cast<unsigned>( rec.categoryHash ), static_cast<unsigned>( rec.flags ) );
				out.append( numBuf );
			} else {
				out.append( "\"ts\":" );
				detail::appendNsAsUsDecimal( out, rec.timestampNs );
				std::snprintf( numBuf, sizeof( numBuf ),
							   ",\"pid\":%u,\"tid\":%u,"
							   "\"args\":{\"catHash\":%u,\"flags\":%u}}",
							   static_cast<unsigned>( pid ), static_cast<unsigned>( rec.threadOrQueueId ),
							   static_cast<unsigned>( rec.categoryHash ), static_cast<unsigned>( rec.flags ) );
				out.append( numBuf );
			}
		}

		out.append( "\n]}\n" );
	}

	[[nodiscard]] bool exportChromeTraceJsonFile( const std::filesystem::path& path,
												  size_t* bytesWrittenOut = nullptr ) const {
		std::string json;
		formatChromeTraceJson( json );
		std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
		if ( !ofs.is_open() ) {
			return false;
		}
		ofs.write( json.data(), static_cast<std::streamsize>( json.size() ) );
		if ( !ofs.good() ) {
			return false;
		}
		if ( bytesWrittenOut != nullptr ) {
			*bytesWrittenOut = json.size();
		}
		return true;
	}
};

// Zero-allocation RAII CPU scope recorder feeding UnifiedPerfettoTimeline.
// Copies the bounded label into inline storage at construction so temporary strings never dangle.
class ScopedPerfettoZone {
	UnifiedPerfettoTimeline* timeline_ = nullptr;
	uint64_t startNs_ = 0ull;
	uint32_t categoryHash_ = 0u;
	uint32_t threadId_ = 0u;
	char nameBuf_[kTraceEventNameBytes]{};

public:
	ScopedPerfettoZone( UnifiedPerfettoTimeline& timeline, std::string_view name,
						uint32_t categoryHash = 0u ) noexcept
		: timeline_( timeline.isEnabled() ? &timeline : nullptr ),
		  startNs_( timeline_ != nullptr ? timeline_->nowNs() : 0ull ), categoryHash_( categoryHash ),
		  threadId_( timeline_ != nullptr ? UnifiedPerfettoTimeline::currentThreadId() : 0u ) {
		if ( timeline_ != nullptr ) {
			(void)copyFixedCString( nameBuf_, name.empty() ? std::string_view( "Scope" ) : name );
		}
	}

	~ScopedPerfettoZone() noexcept {
		if ( timeline_ != nullptr ) [[likely]] {
			const uint64_t endNs = timeline_->nowNs();
			const uint64_t durNs = ( endNs >= startNs_ ) ? ( endNs - startNs_ ) : 0ull;
			timeline_->recordComplete( viewFixedCString( nameBuf_ ), startNs_, durNs, categoryHash_, threadId_ );
		}
	}

	ScopedPerfettoZone( const ScopedPerfettoZone& ) = delete;
	ScopedPerfettoZone& operator=( const ScopedPerfettoZone& ) = delete;
};

// ============================================================================
// 2. MemoryAndVramLeakProfiler
//    Live Heap & VRAM Tracking, Snapshot Leak Diffs, External Fragmentation &
//    Per-Domain Budget Alarms (Zero Steady-State Heap Allocations)
// ============================================================================

class MemoryAndVramLeakProfiler {
	struct TableSlot {
		bool occupied = false;
		AllocationRecord record{};
	};

public:
	using BudgetAlarmCallback = std::function<void( const BudgetAlarmEvent& )>;
	using RawBudgetAlarmFn = void ( * )( const BudgetAlarmEvent&, void* ) noexcept;

private:
	mutable std::recursive_mutex mutex_{};
	bool enabled_ = false;
	bool enableBudgetAlarms_ = true;
	size_t tableCapacity_ = 0u;
	size_t tableMask_ = 0u;
	size_t maxLiveEntries_ = 0u;
	std::unique_ptr<TableSlot[]> table_{};

	size_t freeSpanCapacity_ = 0u;
	size_t freeSpanCount_ = 0u;
	std::unique_ptr<MemoryFreeSpan[]> freeSpans_{};

	bool arenaConfigured_ = false;
	uint64_t arenaBaseAddress_ = 0ull;
	uint64_t arenaReservedBytes_ = 0ull;
	uint64_t defaultArenaReservedBytes_ = 0ull;
	double fragmentationAlertThreshold01_ = 0.50;

	uint64_t epochTicks_ = 0ull;
	uint64_t liveBytes_ = 0ull;
	uint64_t peakBytes_ = 0ull;
	uint64_t liveVramBytes_ = 0ull;
	uint64_t peakVramBytes_ = 0ull;
	uint64_t droppedTrackingCount_ = 0ull;
	uint64_t unknownFreeCount_ = 0ull;
	uint64_t totalBudgetAlarmCount_ = 0ull;
	uint32_t liveCount_ = 0u;
	uint32_t allocSequence_ = 0u;
	std::array<MemoryDomainStats, kMemoryDomainCount> domainStats_{};

	BudgetAlarmCallback alarmCallback_{};
	RawBudgetAlarmFn rawAlarmFn_ = nullptr;
	void* rawAlarmUserData_ = nullptr;

	[[nodiscard]] size_t findSlotLocked( uint64_t address ) const noexcept {
		if ( !table_ || tableCapacity_ == 0u ) {
			return tableCapacity_;
		}
		size_t idx = static_cast<size_t>( detail::splitmix64Hash( address ) ) & tableMask_;
		for ( size_t probe = 0u; probe < tableCapacity_; ++probe ) {
			const TableSlot& slot = table_[idx];
			if ( !slot.occupied ) {
				return tableCapacity_;
			}
			if ( slot.record.address == address ) {
				return idx;
			}
			idx = ( idx + 1u ) & tableMask_;
		}
		return tableCapacity_;
	}

	void eraseSlotBackwardShiftLocked( size_t hole ) noexcept {
		size_t cur = hole;
		for ( size_t step = 0u; step < tableCapacity_; ++step ) {
			cur = ( cur + 1u ) & tableMask_;
			if ( !table_[cur].occupied ) {
				table_[hole].occupied = false;
				table_[hole].record = AllocationRecord{};
				return;
			}
			const size_t home =
				static_cast<size_t>( detail::splitmix64Hash( table_[cur].record.address ) ) & tableMask_;
			const size_t distCur = ( cur - home ) & tableMask_;
			const size_t distHole = ( cur - hole ) & tableMask_;
			if ( distCur >= distHole ) {
				table_[hole] = table_[cur];
				hole = cur;
			}
		}
		table_[hole].occupied = false;
		table_[hole].record = AllocationRecord{};
	}

	void fillBudgetExceededLocked( MemoryFragmentationReport& report ) const {
		report.budgetExceededDomainMask = 0u;
		report.budgetExceededDomains.clear();
		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			if ( domainStats_[i].budgetExceeded ) {
				report.budgetExceededDomainMask |= ( 1u << static_cast<uint32_t>( i ) );
				report.budgetExceededDomains.push_back( static_cast<MemoryDomainTag>( i ) );
			}
		}
	}

public:
	MemoryAndVramLeakProfiler() noexcept = default;

	explicit MemoryAndVramLeakProfiler( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) { init( cfg ); }

	MemoryAndVramLeakProfiler( const MemoryAndVramLeakProfiler& ) = delete;
	MemoryAndVramLeakProfiler& operator=( const MemoryAndVramLeakProfiler& ) = delete;

	void init( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		liveBytes_ = 0ull;
		peakBytes_ = 0ull;
		liveVramBytes_ = 0ull;
		peakVramBytes_ = 0ull;
		droppedTrackingCount_ = 0ull;
		unknownFreeCount_ = 0ull;
		totalBudgetAlarmCount_ = 0ull;
		liveCount_ = 0u;
		allocSequence_ = 0u;
		freeSpanCount_ = 0u;
		arenaConfigured_ = false;
		arenaBaseAddress_ = 0ull;
		arenaReservedBytes_ = 0ull;

		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			domainStats_[i] = MemoryDomainStats{};
			domainStats_[i].domain = static_cast<MemoryDomainTag>( i );
			domainStats_[i].budgetBytes = cfg.memoryProfiler.domainBudgetBytes[i];
		}

		if ( !cfg.enabled || !cfg.memoryProfiler.enabled ) {
			enabled_ = false;
			enableBudgetAlarms_ = false;
			tableCapacity_ = 0u;
			tableMask_ = 0u;
			maxLiveEntries_ = 0u;
			table_.reset();
			freeSpanCapacity_ = 0u;
			freeSpans_.reset();
			defaultArenaReservedBytes_ = 0ull;
			fragmentationAlertThreshold01_ = cfg.memoryProfiler.fragmentationAlertThreshold01;
			return;
		}

		const size_t cap = std::bit_ceil(
			std::max<size_t>( static_cast<size_t>( cfg.memoryProfiler.trackedAllocationTableCapacity ), 64u ) );
		table_ = std::make_unique<TableSlot[]>( cap );
		tableCapacity_ = cap;
		tableMask_ = cap - 1u;
		maxLiveEntries_ = cap - 1u; // Keep at least 1 empty slot so backward-shift probing always terminates.

		const size_t spanCap = std::max<size_t>( static_cast<size_t>( cfg.memoryProfiler.maxFreeSpans ), 16u );
		freeSpans_ = std::make_unique<MemoryFreeSpan[]>( spanCap );
		freeSpanCapacity_ = spanCap;

		defaultArenaReservedBytes_ = cfg.memoryProfiler.defaultArenaReservedBytes;
		fragmentationAlertThreshold01_ = std::clamp( cfg.memoryProfiler.fragmentationAlertThreshold01, 0.0, 1.0 );
		enableBudgetAlarms_ = cfg.memoryProfiler.enableBudgetAlarms;
		epochTicks_ = engine::telemetry::readHardwareCounter();
		enabled_ = true;
	}

	void reset() noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		liveBytes_ = 0ull;
		peakBytes_ = 0ull;
		liveVramBytes_ = 0ull;
		peakVramBytes_ = 0ull;
		droppedTrackingCount_ = 0ull;
		unknownFreeCount_ = 0ull;
		totalBudgetAlarmCount_ = 0ull;
		liveCount_ = 0u;
		allocSequence_ = 0u;
		freeSpanCount_ = 0u;
		if ( table_ ) {
			for ( size_t i = 0u; i < tableCapacity_; ++i ) {
				table_[i].occupied = false;
				table_[i].record = AllocationRecord{};
			}
		}
		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			const uint64_t budget = domainStats_[i].budgetBytes;
			domainStats_[i] = MemoryDomainStats{};
			domainStats_[i].domain = static_cast<MemoryDomainTag>( i );
			domainStats_[i].budgetBytes = budget;
		}
		epochTicks_ = engine::telemetry::readHardwareCounter();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] size_t tableCapacity() const noexcept { return tableCapacity_; }
	[[nodiscard]] size_t maxFreeSpans() const noexcept { return freeSpanCapacity_; }
	[[nodiscard]] double fragmentationAlertThreshold01() const noexcept {
		return fragmentationAlertThreshold01_;
	}

	void setBudgetAlarmCallback( BudgetAlarmCallback cb ) {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		alarmCallback_ = std::move( cb );
	}

	void setRawBudgetAlarmCallback( RawBudgetAlarmFn fn, void* userData ) noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		rawAlarmFn_ = fn;
		rawAlarmUserData_ = userData;
	}

	void configureArenaRange( uint64_t baseAddress, uint64_t reservedBytes ) noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		if ( !enabled_ || reservedBytes == 0ull ) {
			arenaConfigured_ = false;
			arenaBaseAddress_ = 0ull;
			arenaReservedBytes_ = 0ull;
			return;
		}
		arenaConfigured_ = true;
		arenaBaseAddress_ = baseAddress;
		arenaReservedBytes_ = reservedBytes;
	}

	void clearFreeSpans() noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		freeSpanCount_ = 0u;
	}

	bool addFreeSpan( uint64_t address, uint64_t sizeBytes ) noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		if ( !enabled_ || !freeSpans_ || sizeBytes == 0ull || freeSpanCount_ >= freeSpanCapacity_ ) {
			return false;
		}
		freeSpans_[freeSpanCount_++] = MemoryFreeSpan{ address, sizeBytes };
		return true;
	}

	size_t setFreeSpans( std::span<const MemoryFreeSpan> spans ) noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		if ( !enabled_ || !freeSpans_ ) {
			return 0u;
		}
		freeSpanCount_ = 0u;
		for ( const MemoryFreeSpan& sp : spans ) {
			if ( sp.sizeBytes == 0ull ) {
				continue;
			}
			if ( freeSpanCount_ >= freeSpanCapacity_ ) {
				break;
			}
			freeSpans_[freeSpanCount_++] = sp;
		}
		return freeSpanCount_;
	}

	// Zero-allocation live allocation registration.
	bool recordAllocation( uint64_t address, uint64_t sizeBytes, uint32_t alignment, MemoryDomainTag domain,
						   std::string_view tagStr, uint32_t callsiteHash = 0u, bool isVram = false ) {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		if ( !enabled_ || !table_ || address == 0ull || sizeBytes == 0ull ) {
			return false;
		}
		const MemoryDomainTag safeDomain = isValidMemoryDomain( domain ) ? domain : kMemGeneral;
		const bool effectiveVram = isVram || isDefaultVramDomain( safeDomain );
		if ( liveCount_ >= maxLiveEntries_ ) {
			++droppedTrackingCount_;
			return false;
		}

		size_t idx = static_cast<size_t>( detail::splitmix64Hash( address ) ) & tableMask_;
		for ( size_t probe = 0u; probe < tableCapacity_; ++probe ) {
			TableSlot& slot = table_[idx];
			if ( !slot.occupied ) {
				const uint64_t tsNs = detail::elapsedNsSince( epochTicks_ );
				const uint32_t seq = ++allocSequence_;
				AllocationRecord rec{};
				rec.address = address;
				rec.sizeBytes = sizeBytes;
				rec.timestampNs = tsNs;
				rec.allocSequence = seq;
				rec.callsiteHash =
					( callsiteHash != 0u ) ? callsiteHash : hashDiagnosticsString32( tagStr );
				rec.alignment = ( alignment != 0u ) ? alignment : 16u;
				rec.domain = safeDomain;
				rec.isVram = effectiveVram;
				rec.setTag( tagStr.empty() ? memoryDomainName( safeDomain ) : tagStr );

				slot.occupied = true;
				slot.record = rec;
				++liveCount_;
				liveBytes_ += sizeBytes;
				peakBytes_ = std::max( peakBytes_, liveBytes_ );
				if ( effectiveVram ) {
					liveVramBytes_ += sizeBytes;
					peakVramBytes_ = std::max( peakVramBytes_, liveVramBytes_ );
				}

				MemoryDomainStats& ds = domainStats_[static_cast<size_t>( safeDomain )];
				ds.liveBytes += sizeBytes;
				ds.peakBytes = std::max( ds.peakBytes, ds.liveBytes );
				++ds.totalAllocCount;
				++ds.liveAllocCount;

				const bool exceeded = ( ds.budgetBytes > 0ull && ds.liveBytes > ds.budgetBytes );
				ds.budgetExceeded = exceeded;
				if ( exceeded && enableBudgetAlarms_ ) {
					++ds.budgetAlarmCount;
					++totalBudgetAlarmCount_;
					const BudgetAlarmEvent alarmEv{
						safeDomain, ds.liveBytes, ds.budgetBytes, tsNs, rec.callsiteHash, effectiveVram,
					};
					if ( rawAlarmFn_ != nullptr ) {
						rawAlarmFn_( alarmEv, rawAlarmUserData_ );
					}
					if ( alarmCallback_ ) {
						alarmCallback_( alarmEv );
					}
				}
				return true;
			}
			if ( slot.record.address == address ) {
				// Duplicate live address without intervening free.
				++droppedTrackingCount_;
				return false;
			}
			idx = ( idx + 1u ) & tableMask_;
		}
		++droppedTrackingCount_;
		return false;
	}

	bool recordAllocation( const void* ptr, uint64_t sizeBytes, uint32_t alignment, MemoryDomainTag domain,
						   std::string_view tagStr, uint32_t callsiteHash = 0u, bool isVram = false ) {
		return recordAllocation( static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ptr ) ), sizeBytes,
								 alignment, domain, tagStr, callsiteHash, isVram );
	}

	// Zero-allocation live free registration (Knuth Algorithm R backward-shift erase).
	bool recordFree( uint64_t address ) noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		if ( !enabled_ || !table_ || address == 0ull ) {
			return false;
		}
		const size_t idx = findSlotLocked( address );
		if ( idx >= tableCapacity_ ) {
			++unknownFreeCount_;
			return false;
		}
		const AllocationRecord freed = table_[idx].record;
		eraseSlotBackwardShiftLocked( idx );

		if ( liveCount_ > 0u ) {
			--liveCount_;
		}
		liveBytes_ = ( liveBytes_ >= freed.sizeBytes ) ? ( liveBytes_ - freed.sizeBytes ) : 0ull;
		if ( freed.isVram ) {
			liveVramBytes_ =
				( liveVramBytes_ >= freed.sizeBytes ) ? ( liveVramBytes_ - freed.sizeBytes ) : 0ull;
		}

		MemoryDomainStats& ds = domainStats_[static_cast<size_t>( freed.domain )];
		ds.liveBytes = ( ds.liveBytes >= freed.sizeBytes ) ? ( ds.liveBytes - freed.sizeBytes ) : 0ull;
		++ds.totalFreeCount;
		if ( ds.liveAllocCount > 0u ) {
			--ds.liveAllocCount;
		}
		ds.budgetExceeded = ( ds.budgetBytes > 0ull && ds.liveBytes > ds.budgetBytes );
		return true;
	}

	bool recordFree( const void* ptr ) noexcept {
		return recordFree( static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ptr ) ) );
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] static uint64_t metalBufferAddressKey( id<MTLBuffer> buffer ) noexcept {
		if ( buffer == nil ) {
			return 0ull;
		}
		const uint64_t gpuAddr = static_cast<uint64_t>( buffer.gpuAddress );
		if ( gpuAddr != 0ull ) {
			return gpuAddr;
		}
		return static_cast<uint64_t>( reinterpret_cast<uintptr_t>( ( __bridge const void* )buffer ) );
	}

	bool recordMetalBuffer( id<MTLBuffer> buffer, MemoryDomainTag domain, std::string_view tagStr,
							uint32_t callsiteHash = 0u, uint32_t alignment = 256u ) {
		if ( buffer == nil ) {
			return false;
		}
		return recordAllocation( metalBufferAddressKey( buffer ), static_cast<uint64_t>( buffer.length ),
								 alignment, domain, tagStr, callsiteHash, true );
	}

	bool recordMetalBufferFree( id<MTLBuffer> buffer ) noexcept {
		if ( buffer == nil ) {
			return false;
		}
		return recordFree( metalBufferAddressKey( buffer ) );
	}

	[[nodiscard]] MemoryFragmentationReport
	inspectMetalHeapFragmentation( id<MTLHeap> heap, NSUInteger probeAlignment = 256u ) const {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		MemoryFragmentationReport report{};
		fillBudgetExceededLocked( report );
		if ( !enabled_ || heap == nil ) {
			return report;
		}
		const uint64_t heapSize = static_cast<uint64_t>( heap.size );
		const uint64_t usedSize = static_cast<uint64_t>( heap.usedSize );
		const uint64_t totalFree = ( heapSize > usedSize ) ? ( heapSize - usedSize ) : 0ull;
		const NSUInteger safeAlign = ( probeAlignment == 0u ) ? 256u : probeAlignment;
		const uint64_t maxAvail =
			static_cast<uint64_t>( [heap maxAvailableSizeWithAlignment:safeAlign] );
		const uint64_t largestFree = std::min( maxAvail, totalFree );

		report.liveBytes = usedSize;
		report.peakBytes = std::max( usedSize, static_cast<uint64_t>( heap.currentAllocatedSize ) );
		report.reservedArenaBytes = heapSize;
		report.totalFreeBytes = totalFree;
		report.largestContiguousFreeBytes = largestFree;
		report.liveAllocationCount = liveCount_;
		report.freeSpanCount = ( totalFree > 0ull ) ? ( ( largestFree < totalFree ) ? 2u : 1u ) : 0u;
		report.externalFragmentation01 =
			( totalFree > 0ull )
				? std::clamp( 1.0 - ( static_cast<double>( largestFree ) / static_cast<double>( totalFree ) ),
							  0.0, 1.0 )
				: 0.0;
		report.fragmentationAlertTriggered =
			( totalFree > 0ull && report.externalFragmentation01 >= fragmentationAlertThreshold01_ );
		return report;
	}
#endif

	// Zero-allocation snapshot mark capture.
	[[nodiscard]] MemorySnapshotMark captureMark() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		MemorySnapshotMark mark{};
		if ( !enabled_ ) {
			return mark;
		}
		mark.sequenceMark = allocSequence_;
		mark.liveAllocationCountAtMark = liveCount_;
		mark.liveBytesAtMark = liveBytes_;
		mark.timestampNs = detail::elapsedNsSince( epochTicks_ );
		mark.valid = true;
		return mark;
	}

	// Exact leak diff: every allocation allocated after `mark` that remains live.
	[[nodiscard]] MemoryLeakDiffReport diffLeaksSince( const MemorySnapshotMark& mark ) const {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		MemoryLeakDiffReport diff{};
		diff.mark = mark;
		if ( !enabled_ || !table_ || !mark.valid ) {
			return diff;
		}
		for ( size_t i = 0u; i < tableCapacity_; ++i ) {
			if ( !table_[i].occupied ) {
				continue;
			}
			const AllocationRecord& rec = table_[i].record;
			if ( rec.allocSequence > mark.sequenceMark ) {
				diff.leakedAllocations.push_back( rec );
				diff.leakedBytes += rec.sizeBytes;
				if ( rec.isVram ) {
					diff.leakedVramBytes += rec.sizeBytes;
				} else {
					diff.leakedCpuBytes += rec.sizeBytes;
				}
			}
		}
		std::sort( diff.leakedAllocations.begin(), diff.leakedAllocations.end(),
				   []( const AllocationRecord& a, const AllocationRecord& b ) {
					   return a.allocSequence < b.allocSequence;
				   } );
		diff.leakedAllocationCount = static_cast<uint32_t>( diff.leakedAllocations.size() );
		return diff;
	}

	// Pure external fragmentation computation over arbitrary free-block spans.
	[[nodiscard]] static MemoryFragmentationReport
	computeFragmentationFromFreeSpans( uint64_t reservedArenaBytes, uint64_t liveBytes, uint64_t peakBytes,
									   uint32_t liveAllocCount, std::span<const MemoryFreeSpan> freeSpans,
									   double alertThreshold01, uint32_t budgetExceededMask = 0u ) {
		MemoryFragmentationReport report{};
		report.liveBytes = liveBytes;
		report.peakBytes = std::max( peakBytes, liveBytes );
		report.reservedArenaBytes = reservedArenaBytes;
		report.liveAllocationCount = liveAllocCount;
		report.budgetExceededDomainMask = budgetExceededMask;
		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			if ( ( budgetExceededMask & ( 1u << static_cast<uint32_t>( i ) ) ) != 0u ) {
				report.budgetExceededDomains.push_back( static_cast<MemoryDomainTag>( i ) );
			}
		}

		std::vector<MemoryFreeSpan> sorted;
		sorted.reserve( freeSpans.size() );
		for ( const MemoryFreeSpan& sp : freeSpans ) {
			if ( sp.sizeBytes > 0ull ) {
				sorted.push_back( sp );
			}
		}
		if ( sorted.empty() ) {
			report.totalFreeBytes = 0ull;
			report.largestContiguousFreeBytes = 0ull;
			report.freeSpanCount = 0u;
			report.externalFragmentation01 = 0.0;
			report.fragmentationAlertTriggered = false;
			return report;
		}

		std::sort( sorted.begin(), sorted.end(), []( const MemoryFreeSpan& a, const MemoryFreeSpan& b ) {
			return ( a.address != b.address ) ? ( a.address < b.address ) : ( a.sizeBytes < b.sizeBytes );
		} );

		auto safeEnd = []( uint64_t addr, uint64_t size ) noexcept -> uint64_t {
			return ( size <= std::numeric_limits<uint64_t>::max() - addr )
					   ? ( addr + size )
					   : std::numeric_limits<uint64_t>::max();
		};

		// Coalesce adjacent or overlapping free spans before measuring external fragmentation.
		uint64_t curStart = sorted[0].address;
		uint64_t curEnd = safeEnd( curStart, sorted[0].sizeBytes );
		uint64_t totalFree = 0ull;
		uint64_t largestFree = 0ull;
		uint32_t spanCount = 0u;

		auto commitSpan = [&]( uint64_t s, uint64_t e ) {
			if ( e <= s ) {
				return;
			}
			const uint64_t len = e - s;
			totalFree += len;
			largestFree = std::max( largestFree, len );
			++spanCount;
		};

		for ( size_t i = 1u; i < sorted.size(); ++i ) {
			const uint64_t s = sorted[i].address;
			const uint64_t e = safeEnd( s, sorted[i].sizeBytes );
			if ( s <= curEnd ) {
				curEnd = std::max( curEnd, e );
			} else {
				commitSpan( curStart, curEnd );
				curStart = s;
				curEnd = e;
			}
		}
		commitSpan( curStart, curEnd );

		report.totalFreeBytes = totalFree;
		report.largestContiguousFreeBytes = largestFree;
		report.freeSpanCount = spanCount;
		report.externalFragmentation01 =
			( totalFree > 0ull )
				? std::clamp( 1.0 - ( static_cast<double>( largestFree ) / static_cast<double>( totalFree ) ),
							  0.0, 1.0 )
				: 0.0;
		const double clampedThreshold = std::clamp( alertThreshold01, 0.0, 1.0 );
		report.fragmentationAlertTriggered =
			( totalFree > 0ull && report.externalFragmentation01 >= clampedThreshold );
		return report;
	}

	[[nodiscard]] MemoryFragmentationReport computeFragmentationReport() const {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		MemoryFragmentationReport report{};
		if ( !enabled_ ) {
			return report;
		}

		uint32_t exceededMask = 0u;
		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			if ( domainStats_[i].budgetExceeded ) {
				exceededMask |= ( 1u << static_cast<uint32_t>( i ) );
			}
		}

		// Mode 1: Explicit free spans registered by caller / allocator bridge.
		if ( freeSpanCount_ > 0u && freeSpans_ ) {
			const uint64_t reserved =
				arenaConfigured_ ? arenaReservedBytes_ : std::max( defaultArenaReservedBytes_, liveBytes_ );
			report = computeFragmentationFromFreeSpans(
				reserved, liveBytes_, peakBytes_, liveCount_,
				std::span<const MemoryFreeSpan>( freeSpans_.get(), freeSpanCount_ ),
				fragmentationAlertThreshold01_, exceededMask );
			report.reservedArenaBytes =
				std::max( report.reservedArenaBytes, report.liveBytes + report.totalFreeBytes );
			return report;
		}

		// Mode 2: Automatically derive complementary free spans across configured arena range.
		if ( arenaConfigured_ && arenaReservedBytes_ > 0ull && table_ ) {
			const uint64_t arenaStart = arenaBaseAddress_;
			const uint64_t arenaEnd =
				( arenaReservedBytes_ <= std::numeric_limits<uint64_t>::max() - arenaBaseAddress_ )
					? ( arenaBaseAddress_ + arenaReservedBytes_ )
					: std::numeric_limits<uint64_t>::max();
			std::vector<std::pair<uint64_t, uint64_t>> occupied;
			occupied.reserve( liveCount_ );
			for ( size_t i = 0u; i < tableCapacity_; ++i ) {
				if ( !table_[i].occupied ) {
					continue;
				}
				const AllocationRecord& rec = table_[i].record;
				const uint64_t s = rec.address;
				const uint64_t e = ( rec.sizeBytes <= std::numeric_limits<uint64_t>::max() - s )
									   ? ( s + rec.sizeBytes )
									   : std::numeric_limits<uint64_t>::max();
				if ( e <= arenaStart || s >= arenaEnd ) {
					continue;
				}
				occupied.emplace_back( std::max( s, arenaStart ), std::min( e, arenaEnd ) );
			}
			std::sort( occupied.begin(), occupied.end() );

			std::vector<MemoryFreeSpan> gaps;
			uint64_t cursor = arenaStart;
			for ( const auto& [s, e] : occupied ) {
				if ( s > cursor ) {
					gaps.push_back( MemoryFreeSpan{ cursor, s - cursor } );
				}
				if ( e > cursor ) {
					cursor = e;
				}
			}
			if ( arenaEnd > cursor ) {
				gaps.push_back( MemoryFreeSpan{ cursor, arenaEnd - cursor } );
			}

			return computeFragmentationFromFreeSpans( arenaReservedBytes_, liveBytes_, peakBytes_, liveCount_,
													  gaps, fragmentationAlertThreshold01_, exceededMask );
		}

		// Mode 3: Single unfragmented tail against default arena reservation.
		report.liveBytes = liveBytes_;
		report.peakBytes = peakBytes_;
		report.reservedArenaBytes = std::max( defaultArenaReservedBytes_, liveBytes_ );
		report.totalFreeBytes = report.reservedArenaBytes - report.liveBytes;
		report.largestContiguousFreeBytes = report.totalFreeBytes;
		report.freeSpanCount = ( report.totalFreeBytes > 0ull ) ? 1u : 0u;
		report.externalFragmentation01 = 0.0;
		report.liveAllocationCount = liveCount_;
		report.fragmentationAlertTriggered = false;
		fillBudgetExceededLocked( report );
		return report;
	}

	// Composes cleanly with engine::core::RelocatableHeap from Engine/Core/Memory.hpp.
	[[nodiscard]] MemoryFragmentationReport
	computeRelocatableHeapReport( const engine::core::RelocatableHeap& heap ) const {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		MemoryFragmentationReport report{};
		fillBudgetExceededLocked( report );
		if ( !enabled_ ) {
			return report;
		}
		const engine::core::RelocatableHeap::Stats st = heap.stats();
		report.liveBytes = static_cast<uint64_t>( st.liveBytes );
		report.peakBytes = std::max( peakBytes_, report.liveBytes );
		report.reservedArenaBytes = static_cast<uint64_t>( st.totalBytes );
		report.totalFreeBytes =
			( st.totalBytes >= st.liveBytes ) ? static_cast<uint64_t>( st.totalBytes - st.liveBytes ) : 0ull;
		report.largestContiguousFreeBytes = static_cast<uint64_t>( st.largestFreeBlock );
		report.freeSpanCount = static_cast<uint32_t>( st.freeHoleCount );
		report.externalFragmentation01 = std::clamp( st.fragmentationRatio, 0.0, 1.0 );
		report.liveAllocationCount = liveCount_;
		report.fragmentationAlertTriggered =
			( report.totalFreeBytes > 0ull &&
			  report.externalFragmentation01 >= fragmentationAlertThreshold01_ );
		return report;
	}

	[[nodiscard]] MemoryDomainStats domainStats( MemoryDomainTag domain ) const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		const size_t idx = isValidMemoryDomain( domain ) ? static_cast<size_t>( domain ) : kMemGeneral;
		return domainStats_[idx];
	}

	[[nodiscard]] uint32_t budgetExceededDomainMask() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		uint32_t mask = 0u;
		for ( size_t i = 0u; i < kMemoryDomainCount; ++i ) {
			if ( domainStats_[i].budgetExceeded ) {
				mask |= ( 1u << static_cast<uint32_t>( i ) );
			}
		}
		return mask;
	}

	[[nodiscard]] uint64_t liveBytes() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return liveBytes_;
	}

	[[nodiscard]] uint64_t peakBytes() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return peakBytes_;
	}

	[[nodiscard]] uint64_t liveVramBytes() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return liveVramBytes_;
	}

	[[nodiscard]] uint32_t liveAllocationCount() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return liveCount_;
	}

	[[nodiscard]] uint64_t totalBudgetAlarmCount() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return totalBudgetAlarmCount_;
	}

	[[nodiscard]] uint64_t droppedTrackingCount() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return droppedTrackingCount_;
	}

	[[nodiscard]] uint64_t unknownFreeCount() const noexcept {
		std::lock_guard<std::recursive_mutex> lock( mutex_ );
		return unknownFreeCount_;
	}
};

// ============================================================================
// 3. Wait-Free FlightRecorder + Async-Signal-Safe Crash Handler
// ============================================================================

class FlightRecorder {
	struct alignas( 64 ) FlightRecorderSlot {
		static constexpr size_t kWordCount = sizeof( FlightBreadcrumb ) / sizeof( uint64_t );
		static_assert( sizeof( FlightBreadcrumb ) == kWordCount * sizeof( uint64_t ),
					   "FlightBreadcrumb must be an exact multiple of 64-bit atomic words" );

		// 0 = empty; odd = writer in progress; even (seq << 1) = committed sequence `seq`.
		std::atomic<uint64_t> committedState{ 0ull };
		// Atomic word-wise payload storage eliminates C++ data races with concurrent async-signal readers.
		std::array<std::atomic<uint64_t>, kWordCount> payloadWords{};
	};

	struct alignas( 64 ) ActiveGpuPassSlot {
		static constexpr size_t kNameWordCount = kCrashActiveGpuPassBytes / sizeof( uint64_t );
		static_assert( kCrashActiveGpuPassBytes == kNameWordCount * sizeof( uint64_t ),
					   "kCrashActiveGpuPassBytes must be an exact multiple of 64-bit atomic words" );

		// Even = stable/committed; odd = writer in progress (Boehm atomic-word seqlock).
		std::atomic<uint64_t> seq{ 0ull };
		std::array<std::atomic<uint64_t>, kNameWordCount> passNameWords{};
		std::atomic<uint32_t> status{ kGpuCmdStatusNotEnqueued };
	};

	bool enabled_ = false;
	size_t capacity_ = 0u;
	size_t mask_ = 0u;
	uint64_t epochTicks_ = 0ull;
	std::unique_ptr<FlightRecorderSlot[]> slots_{};
	alignas( 64 ) std::atomic<uint64_t> writeSeq_{ 0ull };

	// Atomic-word Boehm seqlock active GPU pass state readable without locks inside a POSIX signal handler.
	ActiveGpuPassSlot activeGpuPass_{};

	void writeActiveGpuPassLocked( const std::array<uint64_t, ActiveGpuPassSlot::kNameWordCount>& words,
								   uint32_t status ) noexcept {
		uint64_t cur = activeGpuPass_.seq.load( std::memory_order_acquire );
		for ( ;; ) {
			if ( ( cur & 1ull ) != 0ull ) {
				detail::cpuPauseYield();
				cur = activeGpuPass_.seq.load( std::memory_order_acquire );
				continue;
			}
			const uint64_t odd = cur + 1ull;
			if ( activeGpuPass_.seq.compare_exchange_weak( cur, odd, std::memory_order_acq_rel,
														   std::memory_order_acquire ) ) {
				// Release fence prevents payload stores from hoisting ahead of odd seq marker on ARM64.
				std::atomic_thread_fence( std::memory_order_release );
				for ( size_t w = 0u; w < ActiveGpuPassSlot::kNameWordCount; ++w ) {
					activeGpuPass_.passNameWords[w].store( words[w], std::memory_order_relaxed );
				}
				activeGpuPass_.status.store( status, std::memory_order_relaxed );
				activeGpuPass_.seq.store( odd + 1ull, std::memory_order_release );
				return;
			}
		}
	}

public:
	FlightRecorder() noexcept = default;

	explicit FlightRecorder( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) { init( cfg ); }

	FlightRecorder( const FlightRecorder& ) = delete;
	FlightRecorder& operator=( const FlightRecorder& ) = delete;

	void init( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		writeSeq_.store( 0ull, std::memory_order_release );
		std::array<uint64_t, ActiveGpuPassSlot::kNameWordCount> zeroWords{};
		writeActiveGpuPassLocked( zeroWords, kGpuCmdStatusNotEnqueued );

		if ( !cfg.enabled || !cfg.flightRecorder.enabled ) {
			enabled_ = false;
			capacity_ = 0u;
			mask_ = 0u;
			slots_.reset();
			return;
		}

		const size_t cap = std::bit_ceil(
			std::max<size_t>( static_cast<size_t>( cfg.flightRecorder.breadcrumbRingCapacity ), 16u ) );
		slots_ = std::make_unique<FlightRecorderSlot[]>( cap );
		capacity_ = cap;
		mask_ = cap - 1u;
		epochTicks_ = engine::telemetry::readHardwareCounter();
		enabled_ = true;
	}

	void reset() noexcept {
		writeSeq_.store( 0ull, std::memory_order_release );
		std::array<uint64_t, ActiveGpuPassSlot::kNameWordCount> zeroWords{};
		writeActiveGpuPassLocked( zeroWords, kGpuCmdStatusNotEnqueued );
		if ( slots_ ) {
			for ( size_t i = 0u; i < capacity_; ++i ) {
				slots_[i].committedState.store( 0ull, std::memory_order_release );
				for ( auto& word : slots_[i].payloadWords ) {
					word.store( 0ull, std::memory_order_relaxed );
				}
			}
		}
		epochTicks_ = engine::telemetry::readHardwareCounter();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] size_t capacity() const noexcept { return capacity_; }

	[[nodiscard]] uint64_t totalBreadcrumbsRecorded() const noexcept {
		return writeSeq_.load( std::memory_order_acquire );
	}

	// Zero-allocation monotonic seqlock breadcrumb publish (0 locks, 0 heap allocs,
	// atomic word-wise payload prevents C++ data races & stale wraparound erasures).
	uint64_t recordBreadcrumb( MemoryDomainTag domain, std::string_view message,
							   uint8_t flags = kBreadcrumbFlagNone ) noexcept {
		if ( !enabled_ || !slots_ ) {
			return 0ull;
		}
		const uint64_t seq = writeSeq_.fetch_add( 1ull, std::memory_order_relaxed ) + 1ull;
		FlightRecorderSlot& slot = slots_[static_cast<size_t>( seq - 1ull ) & mask_];
		const uint64_t oddState = ( seq << 1ull ) - 1ull;
		const uint64_t evenState = seq << 1ull;

		// Build payload locally before claiming the slot so the odd critical window is minimal (~8 stores).
		FlightBreadcrumb crumb{};
		crumb.timestampNs = detail::elapsedNsSince( epochTicks_ );
		crumb.sequence = seq;
		crumb.threadId = detail::currentThreadIdFast();
		crumb.domain = isValidMemoryDomain( domain ) ? domain : kMemGeneral;
		crumb.flags = flags;
		crumb.setMessage( message.empty() ? std::string_view( "Breadcrumb" ) : message );
		std::array<uint64_t, FlightRecorderSlot::kWordCount> words{};
		std::memcpy( words.data(), &crumb, sizeof( crumb ) );

		// Claim slot monotonically: if a newer wrapped generation already owns or committed this slot,
		// drop this stale write so we NEVER erase newer breadcrumbs on wraparound!
		uint64_t cur = slot.committedState.load( std::memory_order_acquire );
		for ( ;; ) {
			if ( cur >= oddState ) {
				return seq;
			}
			if ( ( cur & 1ull ) != 0ull ) {
				detail::cpuPauseYield();
				cur = slot.committedState.load( std::memory_order_acquire );
				continue;
			}
			if ( slot.committedState.compare_exchange_weak( cur, oddState, std::memory_order_acq_rel,
															std::memory_order_acquire ) ) {
				break;
			}
		}
		// Trailing release fence prevents payload stores from hoisting ahead of odd marker on ARM64.
		std::atomic_thread_fence( std::memory_order_release );

		for ( size_t w = 0u; w < FlightRecorderSlot::kWordCount; ++w ) {
			slot.payloadWords[w].store( words[w], std::memory_order_relaxed );
		}

		// Publish even committed sequence state.
		slot.committedState.store( evenState, std::memory_order_release );
		return seq;
	}

	void setActiveGpuPass( std::string_view passName,
						   GpuCommandBufferStatusCode status = kGpuCmdStatusCommitted,
						   bool alsoRecordBreadcrumb = true ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		char localName[kCrashActiveGpuPassBytes]{};
		(void)copyFixedCString( localName, passName );
		std::array<uint64_t, ActiveGpuPassSlot::kNameWordCount> words{};
		std::memcpy( words.data(), localName, kCrashActiveGpuPassBytes );
		writeActiveGpuPassLocked( words, static_cast<uint32_t>( status ) );
		if ( alsoRecordBreadcrumb ) {
			(void)recordBreadcrumb( kMemRender, passName.empty() ? std::string_view( "GpuPass" ) : passName,
									kBreadcrumbFlagGpuPass );
		}
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] static GpuCommandBufferStatusCode
	fromMetalCommandBufferStatus( MTLCommandBufferStatus status ) noexcept {
		switch ( status ) {
			case MTLCommandBufferStatusNotEnqueued:
				return kGpuCmdStatusNotEnqueued;
			case MTLCommandBufferStatusEnqueued:
				return kGpuCmdStatusEnqueued;
			case MTLCommandBufferStatusCommitted:
				return kGpuCmdStatusCommitted;
			case MTLCommandBufferStatusScheduled:
				return kGpuCmdStatusScheduled;
			case MTLCommandBufferStatusCompleted:
				return kGpuCmdStatusCompleted;
			case MTLCommandBufferStatusError:
				return kGpuCmdStatusError;
		}
		return kGpuCmdStatusUnknown;
	}

	void attachMetalCommandBufferBreadcrumb( std::string_view passName, id<MTLCommandBuffer> cmdBuf,
											 bool alsoRecordBreadcrumb = true ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		const GpuCommandBufferStatusCode status =
			( cmdBuf != nil ) ? fromMetalCommandBufferStatus( cmdBuf.status ) : kGpuCmdStatusNotEnqueued;
		setActiveGpuPass( passName, status, alsoRecordBreadcrumb );
	}
#endif

	void readActiveGpuPassAsyncSignalSafe( char ( &outPassName )[kCrashActiveGpuPassBytes],
										   uint32_t& outStatus ) const noexcept {
		std::memset( outPassName, 0, sizeof( outPassName ) );
		if ( !enabled_ ) {
			outStatus = kGpuCmdStatusNotEnqueued;
			return;
		}
		constexpr uint32_t kMaxSeqlockRetries = 32u;
		for ( uint32_t attempt = 0u; attempt < kMaxSeqlockRetries; ++attempt ) {
			const uint64_t s0 = activeGpuPass_.seq.load( std::memory_order_acquire );
			if ( ( s0 & 1ull ) != 0ull ) {
				detail::cpuPauseYield();
				continue;
			}
			std::array<uint64_t, ActiveGpuPassSlot::kNameWordCount> words{};
			for ( size_t w = 0u; w < ActiveGpuPassSlot::kNameWordCount; ++w ) {
				words[w] = activeGpuPass_.passNameWords[w].load( std::memory_order_relaxed );
			}
			const uint32_t status = activeGpuPass_.status.load( std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_acquire );
			const uint64_t s1 = activeGpuPass_.seq.load( std::memory_order_acquire );
			if ( s1 == s0 ) {
				std::memcpy( outPassName, words.data(), kCrashActiveGpuPassBytes );
				outPassName[kCrashActiveGpuPassBytes - 1u] = '\0';
				outStatus = status;
				return;
			}
		}
		outPassName[0] = '\0';
		outStatus = kGpuCmdStatusUnknown;
	}

	// Strictly async-signal-safe read of the most recent valid breadcrumbs in chronological order.
	// Never spins on any lock; skips any slot caught mid-write at crash instant.
	[[nodiscard]] size_t readRecentAsyncSignalSafe( FlightBreadcrumb* outBuf, size_t maxCount,
													uint32_t* totalAvailableOut = nullptr ) const noexcept {
		if ( totalAvailableOut != nullptr ) {
			*totalAvailableOut = 0u;
		}
		if ( !enabled_ || !slots_ || capacity_ == 0u || outBuf == nullptr || maxCount == 0u ) {
			return 0u;
		}
		const uint64_t latestSeq = writeSeq_.load( std::memory_order_acquire );
		if ( latestSeq == 0ull ) {
			return 0u;
		}
		const uint64_t avail = std::min<uint64_t>( latestSeq, static_cast<uint64_t>( capacity_ ) );
		if ( totalAvailableOut != nullptr ) {
			*totalAvailableOut = static_cast<uint32_t>(
				std::min<uint64_t>( avail, static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) );
		}
		const uint64_t countToRead = std::min<uint64_t>( avail, static_cast<uint64_t>( maxCount ) );
		const uint64_t startSeq = latestSeq - countToRead + 1ull;

		size_t written = 0u;
		for ( uint64_t i = 0ull; i < countToRead; ++i ) {
			const uint64_t expectedSeq = startSeq + i;
			const FlightRecorderSlot& slot = slots_[static_cast<size_t>( expectedSeq - 1ull ) & mask_];
			const uint64_t s0 = slot.committedState.load( std::memory_order_acquire );
			if ( ( s0 & 1ull ) != 0ull || ( s0 >> 1ull ) != expectedSeq ) {
				continue;
			}
			std::array<uint64_t, FlightRecorderSlot::kWordCount> words{};
			for ( size_t w = 0u; w < FlightRecorderSlot::kWordCount; ++w ) {
				words[w] = slot.payloadWords[w].load( std::memory_order_relaxed );
			}
			std::atomic_thread_fence( std::memory_order_acquire );
			const uint64_t s1 = slot.committedState.load( std::memory_order_acquire );
			if ( s1 == s0 ) {
				FlightBreadcrumb copy{};
				std::memcpy( &copy, words.data(), sizeof( copy ) );
				outBuf[written++] = copy;
			}
		}
		return written;
	}

	// Streams up to `maxCount` recent breadcrumbs directly through `visit(const FlightBreadcrumb&)`
	// without allocating any heap memory (safe for arbitrary config sizes inside signal handlers).
	template <class VisitFn>
	uint32_t streamRecentAsyncSignalSafe( size_t maxCount, VisitFn&& visit ) const noexcept {
		if ( !enabled_ || !slots_ || capacity_ == 0u || maxCount == 0u ) {
			return 0u;
		}
		const uint64_t latestSeq = writeSeq_.load( std::memory_order_acquire );
		if ( latestSeq == 0ull ) {
			return 0u;
		}
		const uint64_t avail = std::min<uint64_t>( latestSeq, static_cast<uint64_t>( capacity_ ) );
		const uint64_t countToRead = std::min<uint64_t>( avail, static_cast<uint64_t>( maxCount ) );
		const uint64_t startSeq = latestSeq - countToRead + 1ull;

		uint32_t emitted = 0u;
		for ( uint64_t i = 0ull; i < countToRead; ++i ) {
			const uint64_t expectedSeq = startSeq + i;
			const FlightRecorderSlot& slot = slots_[static_cast<size_t>( expectedSeq - 1ull ) & mask_];
			const uint64_t s0 = slot.committedState.load( std::memory_order_acquire );
			if ( ( s0 & 1ull ) != 0ull || ( s0 >> 1ull ) != expectedSeq ) {
				continue;
			}
			std::array<uint64_t, FlightRecorderSlot::kWordCount> words{};
			for ( size_t w = 0u; w < FlightRecorderSlot::kWordCount; ++w ) {
				words[w] = slot.payloadWords[w].load( std::memory_order_relaxed );
			}
			std::atomic_thread_fence( std::memory_order_acquire );
			const uint64_t s1 = slot.committedState.load( std::memory_order_acquire );
			if ( s1 == s0 ) {
				FlightBreadcrumb copy{};
				std::memcpy( &copy, words.data(), sizeof( copy ) );
				visit( copy );
				++emitted;
			}
		}
		return emitted;
	}

	[[nodiscard]] std::vector<FlightBreadcrumb> snapshotRecent( size_t maxCount = 0u ) const {
		std::vector<FlightBreadcrumb> out;
		if ( !enabled_ || capacity_ == 0u ) {
			return out;
		}
		const size_t limit = ( maxCount == 0u ) ? capacity_ : std::min<size_t>( maxCount, capacity_ );
		out.resize( limit );
		const size_t n = readRecentAsyncSignalSafe( out.data(), limit );
		out.resize( n );
		return out;
	}
};

class FlightRecorderAndCrashHandler {
	static constexpr size_t kHandledSignalCount = 5u;
	static constexpr std::array<int, kHandledSignalCount> kHandledSignals = {
		SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL,
	};
	static constexpr size_t kStaticPathBytes = 512u;
	static constexpr size_t kStaticScratchBytes = 4096u;
	static constexpr size_t kAltSignalStackBytes =
		( static_cast<size_t>( SIGSTKSZ ) > 65536u ) ? static_cast<size_t>( SIGSTKSZ ) : 65536u;

	struct StaticCrashState {
		std::atomic<FlightRecorderAndCrashHandler*> activeHandler{ nullptr };
		std::atomic<uint32_t> inSignalHandler{ 0u };
		std::array<struct sigaction, kHandledSignalCount> previousActions{};
		std::array<bool, kHandledSignalCount> signalInstalled{};
		alignas( 16 ) uint8_t altStackStorage[kAltSignalStackBytes]{};
		stack_t previousAltStack{};
		bool altStackInstalled = false;
		char outputFilePath[kStaticPathBytes]{};
		char tempFilePath[kStaticPathBytes]{};
		CrashContextSnapshot signalSnapshot{};
		void* signalBacktracePtrs[kCrashMaxStackFrames]{};
		char signalWriteScratch[kStaticScratchBytes]{};
	};

	static void restoreAltStack( StaticCrashState& st ) noexcept {
		if ( !st.altStackInstalled ) {
			return;
		}
		if ( ( st.previousAltStack.ss_flags & SS_DISABLE ) != 0 ) {
			stack_t disableStack{};
			disableStack.ss_sp = nullptr;
			disableStack.ss_size = 0u;
			disableStack.ss_flags = SS_DISABLE;
			(void)::sigaltstack( &disableStack, nullptr );
		} else {
			(void)::sigaltstack( &st.previousAltStack, nullptr );
		}
		st.altStackInstalled = false;
	}

	static void reraiseDefaultDispositionAsyncSafe( int sig ) noexcept {
		struct sigaction dfl{};
		dfl.sa_handler = SIG_DFL;
		(void)sigemptyset( &dfl.sa_mask );
		dfl.sa_flags = 0;
		(void)::sigaction( sig, &dfl, nullptr );

		sigset_t unblockSet{};
		(void)sigemptyset( &unblockSet );
		(void)sigaddset( &unblockSet, sig );
		(void)::sigprocmask( SIG_UNBLOCK, &unblockSet, nullptr );

		(void)::raise( sig );
		::_exit( 128 + ( ( sig > 0 && sig < 128 ) ? sig : 1 ) );
	}

	static StaticCrashState& staticState() noexcept {
		static StaticCrashState state{};
		return state;
	}

	FlightRecorder recorder_{};
	bool enabled_ = false;
	bool installPosixSignalHandlers_ = true;
	bool fsyncCrashBundle_ = true;
	bool handlersInstalled_ = false;
	uint32_t maxStackFrames_ = 24u;
	uint32_t recentBreadcrumbsInCrashReport_ = 64u;
	uint64_t epochTicks_ = 0ull;
	char crashReportPrefix_[64]{};
	// Instance-local staged crash destination paths; published to global staticState() ONLY
	// after this instance wins the atomic handler-ownership CAS in installSignalHandlers().
	char stagedOutputFilePath_[kStaticPathBytes]{};
	char stagedTempFilePath_[kStaticPathBytes]{};

	static void posixSignalHandler( int sig, siginfo_t* info, void* ) noexcept {
		StaticCrashState& st = staticState();
		if ( st.inSignalHandler.exchange( 1u, std::memory_order_acq_rel ) != 0u ) {
			reraiseDefaultDispositionAsyncSafe( sig );
		}

		FlightRecorderAndCrashHandler* handler = st.activeHandler.load( std::memory_order_acquire );
		if ( handler != nullptr && st.outputFilePath[0] != '\0' ) {
			const uint64_t faultAddr =
				( info != nullptr ) ? static_cast<uint64_t>( reinterpret_cast<uintptr_t>( info->si_addr ) )
									: 0ull;
			const char* tmpPtr = ( st.tempFilePath[0] != '\0' ) ? st.tempFilePath : nullptr;
			uint64_t bytesWritten = 0ull;
			int32_t errOut = 0;
			// Strictly omit backtrace_symbols_fd() (which acquires dyld loader locks via dladdr)
			// inside a live POSIX signal handler; dump raw hex PC addresses + flight breadcrumbs only.
			(void)handler->dumpCrashBundleAsyncSignalSafe(
				st.outputFilePath, tmpPtr, static_cast<int32_t>( sig ), faultAddr, st.signalSnapshot,
				st.signalBacktracePtrs, st.signalWriteScratch, sizeof( st.signalWriteScratch ), &bytesWritten,
				&errOut, /*includeBacktraceSymbols=*/false );
		}

		// Restore OS default disposition, unblock `sig`, and re-raise so the process genuinely
		// dies by signal (WIFSIGNALED) for parent waitpid() & macOS ReportCrash.
		reraiseDefaultDispositionAsyncSafe( sig );
	}

public:
	FlightRecorderAndCrashHandler() noexcept = default;

	explicit FlightRecorderAndCrashHandler( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) { init( cfg ); }

	~FlightRecorderAndCrashHandler() noexcept { uninstallSignalHandlers(); }

	FlightRecorderAndCrashHandler( const FlightRecorderAndCrashHandler& ) = delete;
	FlightRecorderAndCrashHandler& operator=( const FlightRecorderAndCrashHandler& ) = delete;

	void init( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		uninstallSignalHandlers();
		recorder_.init( cfg );
		std::memset( crashReportPrefix_, 0, sizeof( crashReportPrefix_ ) );
		std::memset( stagedOutputFilePath_, 0, sizeof( stagedOutputFilePath_ ) );
		std::memset( stagedTempFilePath_, 0, sizeof( stagedTempFilePath_ ) );

		if ( !cfg.enabled || !cfg.flightRecorder.enabled ) {
			enabled_ = false;
			installPosixSignalHandlers_ = false;
			fsyncCrashBundle_ = false;
			maxStackFrames_ = 0u;
			recentBreadcrumbsInCrashReport_ = 0u;
			return;
		}

		maxStackFrames_ =
			std::clamp<uint32_t>( cfg.flightRecorder.maxStackFrames, 1u, kCrashMaxStackFrames );
		recentBreadcrumbsInCrashReport_ = std::min<uint32_t>(
			std::max<uint32_t>( cfg.flightRecorder.recentBreadcrumbsInCrashReport, 1u ),
			static_cast<uint32_t>( recorder_.capacity() ) );
		installPosixSignalHandlers_ = cfg.flightRecorder.installPosixSignalHandlers;
		fsyncCrashBundle_ = cfg.flightRecorder.fsyncCrashBundle;
		(void)copyFixedCString( crashReportPrefix_, cfg.flightRecorder.crashReportPrefix );
		epochTicks_ = engine::telemetry::readHardwareCounter();
		enabled_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool areSignalHandlersInstalled() const noexcept { return handlersInstalled_; }
	[[nodiscard]] uint32_t maxStackFrames() const noexcept { return maxStackFrames_; }
	[[nodiscard]] uint32_t recentBreadcrumbsInCrashReport() const noexcept {
		return recentBreadcrumbsInCrashReport_;
	}
	[[nodiscard]] std::string_view crashReportPrefix() const noexcept {
		return viewFixedCString( crashReportPrefix_ );
	}

	[[nodiscard]] FlightRecorder& flightRecorder() noexcept { return recorder_; }
	[[nodiscard]] const FlightRecorder& flightRecorder() const noexcept { return recorder_; }

	uint64_t recordBreadcrumb( MemoryDomainTag domain, std::string_view message,
							   uint8_t flags = kBreadcrumbFlagNone ) noexcept {
		return recorder_.recordBreadcrumb( domain, message, flags );
	}

	void setActiveGpuPass( std::string_view passName,
						   GpuCommandBufferStatusCode status = kGpuCmdStatusCommitted,
						   bool alsoRecordBreadcrumb = true ) noexcept {
		recorder_.setActiveGpuPass( passName, status, alsoRecordBreadcrumb );
	}

#if defined( __OBJC__ ) && defined( __APPLE__ )
	void attachMetalCommandBufferBreadcrumb( std::string_view passName, id<MTLCommandBuffer> cmdBuf,
											 bool alsoRecordBreadcrumb = true ) noexcept {
		recorder_.attachMetalCommandBufferBreadcrumb( passName, cmdBuf, alsoRecordBreadcrumb );
	}
#endif

	// Pre-registers the atomic crash destination path per instance (zero signal-time allocation).
	// Global static destination is ONLY updated when this instance owns the active signal handler!
	bool setCrashOutputFilePath( const std::filesystem::path& filePath ) noexcept {
		const std::string& native = filePath.native();
		if ( native.empty() || native.size() + 5u >= kStaticPathBytes ) {
			return false;
		}
		std::memcpy( stagedOutputFilePath_, native.data(), native.size() );
		stagedOutputFilePath_[native.size()] = '\0';
		std::memcpy( stagedTempFilePath_, native.data(), native.size() );
		std::memcpy( stagedTempFilePath_ + native.size(), ".tmp", 5u );

		StaticCrashState& st = staticState();
		if ( handlersInstalled_ && st.activeHandler.load( std::memory_order_acquire ) == this ) {
			std::memcpy( st.outputFilePath, stagedOutputFilePath_, kStaticPathBytes );
			std::memcpy( st.tempFilePath, stagedTempFilePath_, kStaticPathBytes );
		}
		return true;
	}

	bool setCrashOutputDirectory( const std::filesystem::path& directory ) {
		if ( directory.empty() ) {
			return false;
		}
		const std::string fileName =
			std::string( crashReportPrefix() ) + std::to_string( static_cast<long long>( ::getpid() ) ) +
			".crash.txt";
		return setCrashOutputFilePath( directory / fileName );
	}

	// Installs POSIX sigaction handlers for SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL.
	bool installSignalHandlers() noexcept {
		if ( !enabled_ || !installPosixSignalHandlers_ ) {
			return false;
		}
		if ( handlersInstalled_ ) {
			return true;
		}

		// Pre-warm backtrace() so dyld lazy symbols are bound before any signal arrives.
		void* warmupFrames[4]{};
		(void)::backtrace( warmupFrames, 4 );

		StaticCrashState& st = staticState();
		FlightRecorderAndCrashHandler* expectedNull = nullptr;
		if ( !st.activeHandler.compare_exchange_strong( expectedNull, this, std::memory_order_acq_rel,
														std::memory_order_acquire ) ) {
			return false;
		}
		st.inSignalHandler.store( 0u, std::memory_order_release );
		// Publish this instance's staged crash destination paths ONLY after winning ownership CAS!
		std::memcpy( st.outputFilePath, stagedOutputFilePath_, kStaticPathBytes );
		std::memcpy( st.tempFilePath, stagedTempFilePath_, kStaticPathBytes );

		// Register static alternate signal stack so stack-overflow SIGSEGV can still run the handler.
		stack_t altStack{};
		altStack.ss_sp = st.altStackStorage;
		altStack.ss_size = sizeof( st.altStackStorage );
		altStack.ss_flags = 0;
		st.altStackInstalled = ( ::sigaltstack( &altStack, &st.previousAltStack ) == 0 );

		struct sigaction sa{};
		sa.sa_sigaction = &FlightRecorderAndCrashHandler::posixSignalHandler;
		(void)sigemptyset( &sa.sa_mask );
		sa.sa_flags = SA_SIGINFO | SA_ONSTACK;

		for ( size_t i = 0u; i < kHandledSignalCount; ++i ) {
			st.signalInstalled[i] = false;
			if ( ::sigaction( kHandledSignals[i], &sa, &st.previousActions[i] ) == 0 ) {
				st.signalInstalled[i] = true;
			} else {
				for ( size_t j = 0u; j < i; ++j ) {
					if ( st.signalInstalled[j] ) {
						(void)::sigaction( kHandledSignals[j], &st.previousActions[j], nullptr );
						st.signalInstalled[j] = false;
					}
				}
				restoreAltStack( st );
				st.outputFilePath[0] = '\0';
				st.tempFilePath[0] = '\0';
				st.activeHandler.store( nullptr, std::memory_order_release );
				return false;
			}
		}
		handlersInstalled_ = true;
		return true;
	}

	void uninstallSignalHandlers() noexcept {
		if ( !handlersInstalled_ ) {
			return;
		}
		StaticCrashState& st = staticState();
		for ( size_t i = 0u; i < kHandledSignalCount; ++i ) {
			if ( st.signalInstalled[i] ) {
				(void)::sigaction( kHandledSignals[i], &st.previousActions[i], nullptr );
				st.signalInstalled[i] = false;
			}
		}
		restoreAltStack( st );
		st.outputFilePath[0] = '\0';
		st.tempFilePath[0] = '\0';
		FlightRecorderAndCrashHandler* expectedSelf = this;
		(void)st.activeHandler.compare_exchange_strong( expectedSelf, nullptr, std::memory_order_acq_rel,
														std::memory_order_acquire );
		handlersInstalled_ = false;
	}

	// Strictly async-signal-safe crash capture & atomic file writer (0 heap allocations, 0 locks).
	// `includeBacktraceSymbols` MUST stay false inside live signal handlers (backtrace_symbols_fd
	// invokes dladdr/dyld loader locks); non-fatal post-mortem / simulation callers may enable it.
	[[nodiscard]] bool dumpCrashBundleAsyncSignalSafe( const char* finalPath, const char* tmpPath,
													   int32_t signalNumber, uint64_t faultAddress,
													   CrashContextSnapshot& outSnapshot, void** backtraceBuf,
													   char* writeScratch, size_t writeScratchCap,
													   uint64_t* bytesWrittenOut = nullptr,
													   int32_t* errnoOut = nullptr,
													   bool includeBacktraceSymbols = false ) const noexcept {
		outSnapshot = CrashContextSnapshot{};
		if ( bytesWrittenOut != nullptr ) {
			*bytesWrittenOut = 0ull;
		}
		if ( errnoOut != nullptr ) {
			*errnoOut = 0;
		}
		if ( !enabled_ || finalPath == nullptr || finalPath[0] == '\0' || backtraceBuf == nullptr ) {
			return false;
		}

		outSnapshot.signalNumber = signalNumber;
		outSnapshot.faultAddress = faultAddress;
		outSnapshot.crashTimestampNs = detail::elapsedNsSince( epochTicks_ );
		outSnapshot.crashingThreadId = detail::currentThreadIdAsyncSignalSafe();
		recorder_.readActiveGpuPassAsyncSignalSafe( outSnapshot.activeGpuPassName,
													outSnapshot.gpuCommandBufferStatus );

		const uint32_t maxFrames = std::min<uint32_t>( maxStackFrames_, kCrashMaxStackFrames );
		int captured = ::backtrace( backtraceBuf, static_cast<int>( maxFrames ) );
		if ( captured < 0 ) {
			captured = 0;
		}
		const uint32_t frameCount = std::min<uint32_t>( static_cast<uint32_t>( captured ), maxFrames );
		outSnapshot.stackFrameCount = frameCount;
		for ( uint32_t i = 0u; i < frameCount; ++i ) {
			outSnapshot.stackAddresses[i] =
				static_cast<uint64_t>( reinterpret_cast<uintptr_t>( backtraceBuf[i] ) );
		}

		const size_t inlineMax =
			std::min<size_t>( static_cast<size_t>( recentBreadcrumbsInCrashReport_ ), kCrashMaxInlineBreadcrumbs );
		uint32_t totalAvail = 0u;
		const size_t inlineCount =
			recorder_.readRecentAsyncSignalSafe( outSnapshot.recentBreadcrumbs, inlineMax, &totalAvail );
		outSnapshot.recentBreadcrumbCount = static_cast<uint32_t>( inlineCount );
		const uint32_t fileReportTarget =
			std::min<uint32_t>( totalAvail, recentBreadcrumbsInCrashReport_ );
		outSnapshot.truncatedBreadcrumbCount =
			( fileReportTarget > outSnapshot.recentBreadcrumbCount )
				? ( fileReportTarget - outSnapshot.recentBreadcrumbCount )
				: 0u;

		const char* openPath = ( tmpPath != nullptr && tmpPath[0] != '\0' ) ? tmpPath : finalPath;
		const int fd = ::open( openPath, O_WRONLY | O_CREAT | O_TRUNC, 0644 );
		if ( fd < 0 ) {
			if ( errnoOut != nullptr ) {
				*errnoOut = static_cast<int32_t>( errno );
			}
			return false;
		}

		detail::AsyncSafeFdWriter w( fd, writeScratch, writeScratchCap );
		w.appendCStr( "=== ORRAMETAL CRASH DIAGNOSTICS BUNDLE ===\n" );
		w.appendCStr( "schema_version: 1\n" );
		w.appendCStr( "signal: " );
		w.appendInt64( static_cast<int64_t>( outSnapshot.signalNumber ) );
		w.appendCStr( " (" );
		w.appendCStr( detail::posixSignalNameAsyncSafe( outSnapshot.signalNumber ) );
		w.appendCStr( ")\n" );
		w.appendCStr( "fault_address: " );
		w.appendHex64( outSnapshot.faultAddress );
		w.appendChar( '\n' );
		w.appendCStr( "timestamp_ns: " );
		w.appendUInt64( outSnapshot.crashTimestampNs );
		w.appendChar( '\n' );
		w.appendCStr( "thread_id: " );
		w.appendUInt64( static_cast<uint64_t>( outSnapshot.crashingThreadId ) );
		w.appendChar( '\n' );
		w.appendCStr( "active_gpu_pass: " );
		if ( outSnapshot.activeGpuPassName[0] != '\0' ) {
			w.appendFixedCString( outSnapshot.activeGpuPassName, kCrashActiveGpuPassBytes );
		} else {
			w.appendCStr( "<none>" );
		}
		w.appendChar( '\n' );
		w.appendCStr( "gpu_command_buffer_status: " );
		w.appendUInt64( static_cast<uint64_t>( outSnapshot.gpuCommandBufferStatus ) );
		w.appendCStr( " (" );
		w.appendCStr( detail::gpuStatusCStrAsyncSafe( outSnapshot.gpuCommandBufferStatus ) );
		w.appendCStr( ")\n" );
		w.appendCStr( "stack_frame_count: " );
		w.appendUInt64( static_cast<uint64_t>( frameCount ) );
		w.appendChar( '\n' );

		w.appendCStr( "--- STACK_ADDRESSES ---\n" );
		for ( uint32_t i = 0u; i < frameCount; ++i ) {
			w.appendChar( '#' );
			w.appendUInt64( static_cast<uint64_t>( i ) );
			w.appendChar( ' ' );
			w.appendHex64( outSnapshot.stackAddresses[i] );
			w.appendChar( '\n' );
		}

		if ( includeBacktraceSymbols ) {
			w.appendCStr( "--- BACKTRACE_SYMBOLS ---\n" );
			w.flush();
			if ( w.ok() && frameCount > 0u ) {
				::backtrace_symbols_fd( backtraceBuf, static_cast<int>( frameCount ), fd );
			}
		}

		w.appendCStr( "--- FLIGHT_BREADCRUMBS (count=" );
		w.appendUInt64( static_cast<uint64_t>( fileReportTarget ) );
		w.appendCStr( ") ---\n" );
		auto writeBreadcrumbLine = [&]( const FlightBreadcrumb& bc ) noexcept {
			w.appendCStr( "[seq=" );
			w.appendUInt64( bc.sequence );
			w.appendCStr( " ts_ns=" );
			w.appendUInt64( bc.timestampNs );
			w.appendCStr( " tid=" );
			w.appendUInt64( static_cast<uint64_t>( bc.threadId ) );
			w.appendCStr( " domain=" );
			w.appendCStr( detail::memoryDomainCStrAsyncSafe( bc.domain ) );
			w.appendCStr( " flags=" );
			w.appendUInt64( static_cast<uint64_t>( bc.flags ) );
			w.appendCStr( "] " );
			w.appendFixedCString( bc.message, kFlightBreadcrumbMessageBytes );
			w.appendChar( '\n' );
		};

		if ( recentBreadcrumbsInCrashReport_ <= kCrashMaxInlineBreadcrumbs ) {
			for ( uint32_t i = 0u; i < outSnapshot.recentBreadcrumbCount; ++i ) {
				writeBreadcrumbLine( outSnapshot.recentBreadcrumbs[i] );
			}
		} else {
			(void)recorder_.streamRecentAsyncSignalSafe(
				static_cast<size_t>( recentBreadcrumbsInCrashReport_ ), writeBreadcrumbLine );
		}

		w.appendCStr( "=== END CRASH DIAGNOSTICS BUNDLE ===\n" );
		w.flush();

		bool ok = w.ok();
		int32_t errCode = w.lastErrno();
		const off_t endPos = ::lseek( fd, 0, SEEK_CUR );
		const uint64_t totalBytes =
			( endPos >= 0 ) ? static_cast<uint64_t>( endPos ) : w.totalWritten();

		if ( ok && fsyncCrashBundle_ ) {
			if ( ::fsync( fd ) != 0 ) {
				ok = false;
				errCode = static_cast<int32_t>( errno );
			}
		}
		if ( ::close( fd ) != 0 && ok ) {
			ok = false;
			errCode = static_cast<int32_t>( errno );
		}

		if ( ok && tmpPath != nullptr && tmpPath[0] != '\0' ) {
			if ( ::rename( tmpPath, finalPath ) != 0 ) {
				ok = false;
				errCode = static_cast<int32_t>( errno );
				(void)::unlink( tmpPath );
			}
		} else if ( !ok && tmpPath != nullptr && tmpPath[0] != '\0' ) {
			(void)::unlink( tmpPath );
		}

		if ( bytesWrittenOut != nullptr ) {
			*bytesWrittenOut = ok ? totalBytes : 0ull;
		}
		if ( errnoOut != nullptr ) {
			*errnoOut = errCode;
		}
		return ok;
	}

	// Deterministic non-fatal crash bundle dump exercising the exact same async-signal-safe path
	// (0 heap allocations, real live backtrace(), atomic temp+fsync+rename write).
	[[nodiscard]] CrashBundleDumpResult
	simulateCrashBundleDump( const std::filesystem::path& outputPath, int32_t simulatedSignalNumber = SIGSEGV,
							 uint64_t simulatedFaultAddress = 0xDEADBEEFull ) const noexcept {
		CrashBundleDumpResult result{};
		if ( !enabled_ ) {
			return result;
		}
		const std::string& native = outputPath.native();
		if ( native.empty() || native.size() + 5u >= kStaticPathBytes ) {
			result.errnoCode = ENAMETOOLONG;
			return result;
		}
		char tmpPathBuf[kStaticPathBytes]{};
		std::memcpy( tmpPathBuf, native.data(), native.size() );
		std::memcpy( tmpPathBuf + native.size(), ".tmp", 5u );

		void* btPtrs[kCrashMaxStackFrames]{};
		char scratchBuf[kStaticScratchBytes]{};
		result.succeeded = dumpCrashBundleAsyncSignalSafe(
			native.c_str(), tmpPathBuf, simulatedSignalNumber, simulatedFaultAddress, result.snapshot, btPtrs,
			scratchBuf, sizeof( scratchBuf ), &result.bytesWritten, &result.errnoCode,
			/*includeBacktraceSymbols=*/true );
		return result;
	}
};

// ============================================================================
// 4. Unified Pillar 8 Diagnostics Session Facade
// ============================================================================

class CrashMemoryAndPerfettoDiagnostics {
	bool enabled_ = false;
	UnifiedPerfettoTimeline timeline_{};
	MemoryAndVramLeakProfiler memoryProfiler_{};
	FlightRecorderAndCrashHandler crashHandler_{};

public:
	CrashMemoryAndPerfettoDiagnostics() noexcept = default;

	explicit CrashMemoryAndPerfettoDiagnostics( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		init( cfg );
	}

	CrashMemoryAndPerfettoDiagnostics( const CrashMemoryAndPerfettoDiagnostics& ) = delete;
	CrashMemoryAndPerfettoDiagnostics& operator=( const CrashMemoryAndPerfettoDiagnostics& ) = delete;

	void init( const CrashMemoryAndPerfettoDiagnosticsConfig& cfg ) {
		enabled_ = cfg.enabled;
		timeline_.init( cfg );
		memoryProfiler_.init( cfg );
		crashHandler_.init( cfg );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] UnifiedPerfettoTimeline& timeline() noexcept { return timeline_; }
	[[nodiscard]] const UnifiedPerfettoTimeline& timeline() const noexcept { return timeline_; }
	[[nodiscard]] MemoryAndVramLeakProfiler& memoryProfiler() noexcept { return memoryProfiler_; }
	[[nodiscard]] const MemoryAndVramLeakProfiler& memoryProfiler() const noexcept { return memoryProfiler_; }
	[[nodiscard]] FlightRecorderAndCrashHandler& crashHandler() noexcept { return crashHandler_; }
	[[nodiscard]] const FlightRecorderAndCrashHandler& crashHandler() const noexcept { return crashHandler_; }

	void recordGpuPassWithBreadcrumb( std::string_view passName, uint64_t gpuStartNs, uint64_t gpuEndNs,
									  uint32_t queueIdx = 0u,
									  GpuCommandBufferStatusCode status = kGpuCmdStatusCompleted ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		crashHandler_.setActiveGpuPass( passName, status, true );
		timeline_.recordGpuPass( passName, gpuStartNs, gpuEndNs, queueIdx );
	}

	void publishMemoryCountersToPerfetto() noexcept {
		if ( !enabled_ || !timeline_.isEnabled() || !memoryProfiler_.isEnabled() ) {
			return;
		}
		timeline_.recordCounter( "LiveTotalBytes", static_cast<float>( memoryProfiler_.liveBytes() ) );
		timeline_.recordCounter( "LiveVramBytes", static_cast<float>( memoryProfiler_.liveVramBytes() ) );
		timeline_.recordCounter( "LiveAllocCount",
								 static_cast<float>( memoryProfiler_.liveAllocationCount() ) );
	}
};

} // namespace engine::telemetry::frontier

#define ORRA_PERFETTO_CONCAT_IMPL( a, b ) a##b
#define ORRA_PERFETTO_CONCAT( a, b ) ORRA_PERFETTO_CONCAT_IMPL( a, b )
#define ORRA_PERFETTO_ZONE( timeline, name )                                                                   \
	::engine::telemetry::frontier::ScopedPerfettoZone ORRA_PERFETTO_CONCAT( _orraPerfettoZone_,                \
																			__COUNTER__ )( timeline, name )

#endif // ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_HPP_INCLUDED
