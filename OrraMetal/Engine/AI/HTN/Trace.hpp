#pragma once
#include "Engine/Core/Config.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::ai::htn {

struct TraceConfig {
	bool defaultEnabled = true;
	uint32_t ringCapacity = 1024u;
	uint32_t formatBufferBytes = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<TraceConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		TraceConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultEnabled = r.requireBool( "default_enabled" );
		cfg.ringCapacity = r.requireUint( "ring_capacity", 16u, 65536u );
		cfg.formatBufferBytes = r.requireUint( "format_buffer_bytes", 256u, 65536u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<TraceConfig>( std::move( status ).error() );
		return engine::core::configOk<TraceConfig>( cfg );
	}
};

// Classic Prolog / Decima Byrd-Box execution trace ports.
enum class Port : uint8_t {
	Call = 0, // Entered compound task, method, or primitive
	Exit = 1, // Succeeded and committed plan steps
	Redo = 2, // Downstream failure rewound plan and advanced query cursor
	Fail = 3, // Exhausted all bindings/methods and failed out
};

inline constexpr const char* portName( Port p ) noexcept {
	switch ( p ) {
		case Port::Call:
			return "CALL";
		case Port::Exit:
			return "EXIT";
		case Port::Redo:
			return "REDO";
		case Port::Fail:
			return "FAIL";
	}
	return "????";
}

enum class TraceKind : uint8_t {
	Compound = 0,
	Method = 1,
	Primitive = 2,
	Repair = 3,
};

struct TraceEvent {
	Port port = Port::Call;
	TraceKind kind = TraceKind::Compound;
	uint8_t arity = 0;
	uint8_t reserved = 0;
	uint16_t taskId = 0;
	uint16_t methodIndex = 0;
	uint16_t depth = 0;
	uint16_t planSize = 0;
	const char* label = "";
	std::array<uint32_t, 4> args{ 0u, 0u, 0u, 0u };
};

// Fixed-capacity, zero-heap-allocation ring buffer recording Decima Byrd-box
// HTN decomposition & backtracking traces. Branch-predicted with zero overhead
// when disabled or passed as nullptr.
template <size_t Capacity = 1024u> class ByrdTraceBuffer {
	static_assert( Capacity > 0 && ( Capacity & ( Capacity - 1u ) ) == 0u,
				   "ByrdTraceBuffer capacity must be a power of two" );
	static constexpr size_t kMask = Capacity - 1u;

	std::array<TraceEvent, Capacity> ring_{};
	uint32_t totalWritten_ = 0;
	bool enabled_ = true;

public:
	constexpr ByrdTraceBuffer() noexcept = default;
	explicit constexpr ByrdTraceBuffer( bool enabled ) noexcept : enabled_( enabled ) {}

	void setEnabled( bool enabled ) noexcept { enabled_ = enabled; }
	bool enabled() const noexcept { return enabled_; }
	void clear() noexcept { totalWritten_ = 0; }

	size_t size() const noexcept { return totalWritten_ < Capacity ? size_t( totalWritten_ ) : Capacity; }
	uint32_t totalEvents() const noexcept { return totalWritten_; }
	bool empty() const noexcept { return totalWritten_ == 0; }
	bool overflowed() const noexcept { return totalWritten_ > Capacity; }
	static constexpr size_t capacity() noexcept { return Capacity; }

	void record( Port port, TraceKind kind, uint16_t taskId, uint16_t methodIndex, uint16_t depth,
				 uint16_t planSize, const char* label, std::array<uint32_t, 4> args = { 0u, 0u, 0u, 0u },
				 uint8_t arity = 0u ) noexcept {
		if ( !enabled_ )
			return;
		ring_[totalWritten_ & kMask] =
			TraceEvent{ port, kind, arity, 0u, taskId, methodIndex, depth, planSize, label, args };
		++totalWritten_;
	}

	const TraceEvent& at( size_t logicalIndex ) const noexcept {
		const uint32_t oldest = ( totalWritten_ > Capacity ) ? ( totalWritten_ - uint32_t( Capacity ) ) : 0u;
		return ring_[( oldest + uint32_t( logicalIndex ) ) & kMask];
	}

	size_t countPort( Port port ) const noexcept {
		const size_t n = size();
		size_t hits = 0;
		for ( size_t i = 0; i < n; ++i )
			if ( at( i ).port == port )
				++hits;
		return hits;
	}

	// Zero-allocation ASCII Byrd-box tree formatter writing into a caller buffer.
	// Returns number of bytes written (excluding null terminator).
	size_t format( char* dst, size_t dstCap ) const noexcept {
		if ( !dst || dstCap == 0 )
			return 0;
		size_t pos = 0;
		dst[0] = '\0';
		const size_t n = size();
		for ( size_t i = 0; i < n && pos + 1 < dstCap; ++i ) {
			const auto& e = at( i );
			const size_t indent = size_t( e.depth ) * 2u;
			int written = std::snprintf( dst + pos, dstCap - pos, "[%03zu] %-4s (step=%u) ", i,
										 portName( e.port ), unsigned( e.planSize ) );
			if ( written <= 0 )
				break;
			pos += ( size_t( written ) < dstCap - pos ) ? size_t( written ) : ( dstCap - pos - 1 );
			for ( size_t s = 0; s < indent && pos + 1 < dstCap; ++s )
				dst[pos++] = ' ';
			if ( pos + 1 >= dstCap )
				break;
			if ( e.kind == TraceKind::Method ) {
				written = std::snprintf( dst + pos, dstCap - pos, "M[%u]:%s(", unsigned( e.methodIndex ),
										 e.label ? e.label : "" );
			} else if ( e.kind == TraceKind::Primitive ) {
				written = std::snprintf( dst + pos, dstCap - pos, "!%s(", e.label ? e.label : "" );
			} else if ( e.kind == TraceKind::Repair ) {
				written = std::snprintf( dst + pos, dstCap - pos, "~REPAIR:%s(", e.label ? e.label : "" );
			} else {
				written = std::snprintf( dst + pos, dstCap - pos, "%s(", e.label ? e.label : "" );
			}
			if ( written <= 0 )
				break;
			pos += ( size_t( written ) < dstCap - pos ) ? size_t( written ) : ( dstCap - pos - 1 );
			for ( uint8_t a = 0; a < e.arity && a < 4u && pos + 1 < dstCap; ++a ) {
				written =
					std::snprintf( dst + pos, dstCap - pos, "%s%u", a ? ", " : "", unsigned( e.args[a] ) );
				if ( written <= 0 )
					break;
				pos += ( size_t( written ) < dstCap - pos ) ? size_t( written ) : ( dstCap - pos - 1 );
			}
			if ( pos + 2 < dstCap ) {
				dst[pos++] = ')';
				dst[pos++] = '\n';
				dst[pos] = '\0';
			}
		}
		dst[pos < dstCap ? pos : dstCap - 1] = '\0';
		return pos;
	}

	std::string formatString() const {
		std::array<char, 4096> buf{};
		const size_t n = format( buf.data(), buf.size() );
		return std::string( buf.data(), n );
	}
};

using ByrdTrace = ByrdTraceBuffer<1024u>;

// Compile-time no-op trace sink for zero-overhead non-instrumented builds.
struct NullTrace {
	static constexpr bool enabled() noexcept { return false; }
	static constexpr void record( Port, TraceKind, uint16_t, uint16_t, uint16_t, uint16_t, const char*,
								  std::array<uint32_t, 4> = {}, uint8_t = 0u ) noexcept {}
};

} // namespace engine::ai::htn
