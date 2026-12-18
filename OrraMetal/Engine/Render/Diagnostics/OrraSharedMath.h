#pragma once
#ifndef ORRA_SHARED_MATH_H_INCLUDED
#define ORRA_SHARED_MATH_H_INCLUDED

// ============================================================================
// OrraSharedMath.h — Dual C++20 / Objective-C++ / Metal 3.1 Shared Math &
// In-Shader GPU Diagnostic Ring Buffer ABI
//
// Compiles cleanly under:
//   - C++20:       -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:   -std=metal3.1 -Wall -Werror
//
// Provides:
//   1. Canonical FMA-safe 2D edge function (crack-free shared diagonals)
//   2. Portable precise math wrappers (metal::precise::* <-> std::*)
//   3. Branch-free Duff et al. 2017 Pixar orthonormal basis (CPU == GPU)
//   4. Lock-free 64-bit carry-propagating atomic add over two atomic_uint words
//   5. In-shader GPU diagnostic ring buffer PODs (GpuDiagRingHeader 32B,
//      GpuDiagEvent 48B) + thread-safe assertion & NaN/Inf trap helpers
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_DIAG_FLOAT2 metal::float2
#define ORRA_DIAG_FLOAT3 metal::float3
#define ORRA_DIAG_FLOAT4 metal::float4
#define ORRA_DIAG_UINT3 metal::uint3
#define ORRA_DIAG_INLINE inline
#define ORRA_DIAG_NODISCARD
#define ORRA_DIAG_THREAD thread
#define ORRA_DIAG_DEVICE device
#else
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_DIAG_FLOAT2 simd_float2
#define ORRA_DIAG_FLOAT3 simd_float3
#define ORRA_DIAG_FLOAT4 simd_float4
#define ORRA_DIAG_UINT3 simd_uint3
#define ORRA_DIAG_INLINE inline
#define ORRA_DIAG_NODISCARD [[nodiscard]]
#define ORRA_DIAG_THREAD
#define ORRA_DIAG_DEVICE
#endif

namespace engine {
namespace render {
namespace diag {

// ============================================================================
// Portable Vector Constructors & IEEE-754 Bit Helpers
// ============================================================================

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE ORRA_DIAG_FLOAT2 orraMakeFloat2( float x, float y ) {
#ifdef __METAL_VERSION__
	return metal::float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE ORRA_DIAG_FLOAT3 orraMakeFloat3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE ORRA_DIAG_FLOAT4 orraMakeFloat4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE ORRA_DIAG_UINT3 orraMakeUint3( uint32_t x, uint32_t y, uint32_t z ) {
#ifdef __METAL_VERSION__
	return metal::uint3( x, y, z );
#else
	return simd_make_uint3( x, y, z );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE uint32_t orraFloatToBits( float x ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraBitsToFloat( uint32_t bits ) {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	float val = 0.0f;
	std::memcpy( &val, &bits, sizeof( val ) );
	return val;
#endif
}

// IEEE-754 bit-level finiteness test immune to fast-math optimization.
ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE bool orraIsFiniteFloat( float x ) {
	return ( orraFloatToBits( x ) & 0x7F800000u ) != 0x7F800000u;
}

// NaN-preserving clamp: finite inputs outside [lo, hi] clamp cleanly; NaN propagates unchanged.
ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraClampPreserveNan( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE uint64_t orraCombineU64( uint32_t lo, uint32_t hi ) {
	return ( static_cast<uint64_t>( hi ) << 32u ) | static_cast<uint64_t>( lo );
}

// ============================================================================
// 1. Canonical FMA-Safe 2D Edge Function
//    Canonicalizes undirected edge (a, b) by lexicographic (x, y) order and
//    negates when swapped so shared triangle diagonals are 100% sign-antisymmetric
//    and crack-free under any Apple Silicon FMA contraction.
// ============================================================================

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraEdgeFuncCanonical2D( ORRA_DIAG_FLOAT2 a,
																	ORRA_DIAG_FLOAT2 b,
																	ORRA_DIAG_FLOAT2 p ) {
	const bool swapOrder = ( b.x < a.x ) || ( ( b.x == a.x ) && ( b.y < a.y ) );
	const ORRA_DIAG_FLOAT2 v0 = swapOrder ? b : a;
	const ORRA_DIAG_FLOAT2 v1 = swapOrder ? a : b;
	const float dx = v1.x - v0.x;
	const float dy = v1.y - v0.y;
	const float px = p.x - v0.x;
	const float py = p.y - v0.y;
#ifdef __METAL_VERSION__
	const float det = metal::precise::fma( dx, py, -( dy * px ) );
#else
	const float det = std::fma( dx, py, -( dy * px ) );
#endif
	return swapOrder ? -det : det;
}

// ============================================================================
// 2. Portable Precise Math Wrappers (metal::precise::* <-> std::*)
// ============================================================================

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseFma( float a, float b, float c ) {
#ifdef __METAL_VERSION__
	return metal::precise::fma( a, b, c );
#else
	return std::fma( a, b, c );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseDivide( float num, float den ) {
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseExp( float x ) {
	const float cx = orraClampPreserveNan( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseLog( float x ) {
	const float cx = ( x < 1.0e-30f ) ? 1.0e-30f : x;
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseSqrt( float x ) {
	const float cx = ( x < 0.0f ) ? 0.0f : x;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseAcos( float x ) {
	const float cx = orraClampPreserveNan( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::acos( cx );
#else
	return std::acos( cx );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPreciseAtan2( float y, float x ) {
	if ( y == 0.0f && x == 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE float orraPrecisePow( float base, float exponent ) {
	if ( base <= 0.0f ) {
		if ( exponent > 0.0f ) {
			return 0.0f;
		}
		if ( exponent == 0.0f ) {
			return 1.0f;
		}
		base = 1.0e-30f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

// ============================================================================
// 3. Branch-Free Orthonormal Basis (Duff et al., JCGT 2017, Pixar)
//    Assumes unit normal `n`. Identical branchless formulas on CPU and GPU.
// ============================================================================

ORRA_DIAG_INLINE void orraBuildOrthonormalBasis( ORRA_DIAG_FLOAT3 n,
												 ORRA_DIAG_THREAD ORRA_DIAG_FLOAT3& outT,
												 ORRA_DIAG_THREAD ORRA_DIAG_FLOAT3& outB ) {
#ifdef __METAL_VERSION__
	const float sign = metal::copysign( 1.0f, n.z );
	const float a = -metal::precise::divide( 1.0f, sign + n.z );
#else
	const float sign = std::copysign( 1.0f, n.z );
	const float a = -1.0f / ( sign + n.z );
#endif
	const float b = n.x * n.y * a;
	outT = orraMakeFloat3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outB = orraMakeFloat3( b, sign + n.y * n.y * a, -n.y );
}

// ============================================================================
// 4. Lock-Free 64-Bit Carry-Propagating Atomic Add (Two 32-Bit Words)
//    Detects wrap on low 32-bit word (`oldLo > newLo`) and propagates exact
//    carry into `hi`, guaranteeing 4K+ telemetry sums never wrap at 2^32.
// ============================================================================

#ifdef __METAL_VERSION__
ORRA_DIAG_INLINE void orraAtomicAddU64( device metal::atomic_uint* lo,
										device metal::atomic_uint* hi,
										uint64_t delta ) {
	const uint32_t dLo = static_cast<uint32_t>( delta & 0xFFFFFFFFull );
	const uint32_t dHi = static_cast<uint32_t>( delta >> 32u );
	uint32_t carry = 0u;
	if ( dLo != 0u ) {
		const uint32_t oldLo = metal::atomic_fetch_add_explicit( lo, dLo, metal::memory_order_relaxed );
		const uint32_t newLo = oldLo + dLo;
		if ( oldLo > newLo ) {
			carry = 1u;
		}
	}
	const uint32_t totalHi = dHi + carry;
	if ( totalHi != 0u ) {
		metal::atomic_fetch_add_explicit( hi, totalHi, metal::memory_order_relaxed );
	}
}
#else
ORRA_DIAG_INLINE void orraAtomicAddU64( std::atomic<uint32_t>* lo,
										std::atomic<uint32_t>* hi,
										uint64_t delta ) noexcept {
	const uint32_t dLo = static_cast<uint32_t>( delta & 0xFFFFFFFFull );
	const uint32_t dHi = static_cast<uint32_t>( delta >> 32u );
	uint32_t carry = 0u;
	if ( dLo != 0u ) {
		const uint32_t oldLo = lo->fetch_add( dLo, std::memory_order_relaxed );
		const uint32_t newLo = oldLo + dLo;
		if ( oldLo > newLo ) {
			carry = 1u;
		}
	}
	const uint32_t totalHi = dHi + carry;
	if ( totalHi != 0u ) {
		hi->fetch_add( totalHi, std::memory_order_relaxed );
	}
}

ORRA_DIAG_INLINE void orraAtomicAddU64( uint32_t* lo, uint32_t* hi, uint64_t delta ) noexcept {
	const uint32_t dLo = static_cast<uint32_t>( delta & 0xFFFFFFFFull );
	const uint32_t dHi = static_cast<uint32_t>( delta >> 32u );
	uint32_t carry = 0u;
	if ( dLo != 0u ) {
		const uint32_t oldLo = std::atomic_ref<uint32_t>( *lo ).fetch_add( dLo, std::memory_order_relaxed );
		const uint32_t newLo = oldLo + dLo;
		if ( oldLo > newLo ) {
			carry = 1u;
		}
	}
	const uint32_t totalHi = dHi + carry;
	if ( totalHi != 0u ) {
		std::atomic_ref<uint32_t>( *hi ).fetch_add( totalHi, std::memory_order_relaxed );
	}
}
#endif

// ============================================================================
// 5. In-Shader GPU Diagnostic Ring Buffer PODs & Thread-Safe Helpers
// ============================================================================

enum class GpuDiagKind : uint32_t {
	AssertFailed = 1u,
	NonFiniteFloat = 2u,
	OutOfBounds = 3u,
	Trace = 4u,
};

// 32-Byte GPU Diagnostic Ring Buffer Header (exact CPU <-> GPU ABI).
struct alignas( 8 ) GpuDiagRingHeader {
	uint32_t writeIndex;       // offset  0: monotonic claim counter (atomic on GPU)
	uint32_t capacity;         // offset  4: max GpuDiagEvent slots allocated
	uint32_t overflowCount;    // offset  8: count of dropped events when writeIndex >= capacity
	uint32_t enabled;          // offset 12: 0 = disabled (no-op), 1 = enabled
	uint32_t assertCount;      // offset 16: count of AssertFailed events
	uint32_t nonFiniteCount;   // offset 20: count of NonFiniteFloat events
	uint32_t outOfBoundsCount; // offset 24: count of OutOfBounds events
	uint32_t frameIndex;       // offset 28: host-stamped frame identifier
};
static_assert( sizeof( GpuDiagRingHeader ) == 32, "GpuDiagRingHeader ABI must be exactly 32 bytes" );
static_assert( alignof( GpuDiagRingHeader ) == 8, "GpuDiagRingHeader ABI must be 8-byte aligned" );

#ifdef __METAL_VERSION__
// Atomic-typed GPU mirror of GpuDiagRingHeader for direct legal Metal 3.1 buffer binding.
struct alignas( 8 ) GpuDiagRingHeaderGpu {
	metal::atomic_uint writeIndex;
	uint32_t capacity;
	metal::atomic_uint overflowCount;
	uint32_t enabled;
	metal::atomic_uint assertCount;
	metal::atomic_uint nonFiniteCount;
	metal::atomic_uint outOfBoundsCount;
	uint32_t frameIndex;
};
static_assert( sizeof( GpuDiagRingHeaderGpu ) == 32,
			   "GpuDiagRingHeaderGpu ABI must match GpuDiagRingHeader (32 bytes)" );
static_assert( alignof( GpuDiagRingHeaderGpu ) == 8,
			   "GpuDiagRingHeaderGpu ABI must be 8-byte aligned" );
using GpuDiagRingHeaderAtomic = GpuDiagRingHeaderGpu;
#else
static_assert( std::is_trivially_copyable_v<GpuDiagRingHeader>,
			   "GpuDiagRingHeader must be trivially copyable" );
static_assert( offsetof( GpuDiagRingHeader, writeIndex ) == 0u, "writeIndex offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, capacity ) == 4u, "capacity offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, overflowCount ) == 8u, "overflowCount offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, enabled ) == 12u, "enabled offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, assertCount ) == 16u, "assertCount offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, nonFiniteCount ) == 20u, "nonFiniteCount offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, outOfBoundsCount ) == 24u, "outOfBoundsCount offset mismatch" );
static_assert( offsetof( GpuDiagRingHeader, frameIndex ) == 28u, "frameIndex offset mismatch" );
using GpuDiagRingHeaderAtomic = GpuDiagRingHeader;
#endif

// 48-Byte GPU Diagnostic Event Payload (exact CPU <-> GPU ABI).
struct alignas( 8 ) GpuDiagEvent {
	uint32_t kind;       // offset  0: GpuDiagKind
	uint32_t fileId;     // offset  4: host-registered source file ID
	uint32_t line;       // offset  8: __LINE__ in shader or shared header
	uint32_t code;       // offset 12: assertion code or non-finite subtype (1=NaN, 2=+Inf, 3=-Inf)
	uint32_t threadX;    // offset 16: thread_position_in_grid.x
	uint32_t threadY;    // offset 20: thread_position_in_grid.y
	uint32_t threadZ;    // offset 24: thread_position_in_grid.z
	uint32_t frameIndex; // offset 28: header frameIndex snapshot
	float value0;        // offset 32: primary diagnostic float value
	float value1;        // offset 36: secondary diagnostic float value
	uint32_t aux0;       // offset 40: raw IEEE-754 bits of value0 or offending index
	uint32_t aux1;       // offset 44: raw IEEE-754 bits of value1 or buffer limit
};
static_assert( sizeof( GpuDiagEvent ) == 48, "GpuDiagEvent ABI must be exactly 48 bytes" );
static_assert( alignof( GpuDiagEvent ) == 8, "GpuDiagEvent ABI must be 8-byte aligned" );
#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<GpuDiagEvent>, "GpuDiagEvent must be trivially copyable" );
#endif

namespace detail {
#ifdef __METAL_VERSION__
ORRA_DIAG_INLINE uint32_t diagAtomicFetchAdd( device metal::atomic_uint* dst, uint32_t delta ) {
	return metal::atomic_fetch_add_explicit( dst, delta, metal::memory_order_relaxed );
}
#else
ORRA_DIAG_INLINE uint32_t diagAtomicFetchAdd( uint32_t* dst, uint32_t delta ) noexcept {
	return std::atomic_ref<uint32_t>( *dst ).fetch_add( delta, std::memory_order_relaxed );
}
#endif
} // namespace detail

ORRA_DIAG_INLINE void orraGpuRecordDiag( ORRA_DIAG_DEVICE GpuDiagRingHeaderAtomic* hdr,
										 ORRA_DIAG_DEVICE GpuDiagEvent* events,
										 GpuDiagKind kind,
										 uint32_t fileId,
										 uint32_t line,
										 uint32_t code,
										 ORRA_DIAG_UINT3 tid,
										 float v0,
										 float v1,
										 uint32_t aux0 = 0u,
										 uint32_t aux1 = 0u ) {
	if ( hdr == nullptr || hdr->enabled == 0u ) {
		return;
	}
	if ( kind == GpuDiagKind::AssertFailed ) {
		detail::diagAtomicFetchAdd( &hdr->assertCount, 1u );
	} else if ( kind == GpuDiagKind::NonFiniteFloat ) {
		detail::diagAtomicFetchAdd( &hdr->nonFiniteCount, 1u );
	} else if ( kind == GpuDiagKind::OutOfBounds ) {
		detail::diagAtomicFetchAdd( &hdr->outOfBoundsCount, 1u );
	}

	const uint32_t slot = detail::diagAtomicFetchAdd( &hdr->writeIndex, 1u );
	if ( events == nullptr || slot >= hdr->capacity ) {
		detail::diagAtomicFetchAdd( &hdr->overflowCount, 1u );
		return;
	}

	GpuDiagEvent ev;
	ev.kind = static_cast<uint32_t>( kind );
	ev.fileId = fileId;
	ev.line = line;
	ev.code = code;
	ev.threadX = tid.x;
	ev.threadY = tid.y;
	ev.threadZ = tid.z;
	ev.frameIndex = hdr->frameIndex;
	ev.value0 = v0;
	ev.value1 = v1;
	ev.aux0 = aux0;
	ev.aux1 = aux1;
	events[slot] = ev;
}

ORRA_DIAG_INLINE bool orraGpuAssert( ORRA_DIAG_DEVICE GpuDiagRingHeaderAtomic* hdr,
									 ORRA_DIAG_DEVICE GpuDiagEvent* events,
									 bool cond,
									 uint32_t fileId,
									 uint32_t line,
									 uint32_t code,
									 ORRA_DIAG_UINT3 tid,
									 float v0,
									 float v1 ) {
	if ( !cond ) {
		orraGpuRecordDiag( hdr, events, GpuDiagKind::AssertFailed, fileId, line, code, tid, v0, v1,
						   orraFloatToBits( v0 ), orraFloatToBits( v1 ) );
		return false;
	}
	return true;
}

ORRA_DIAG_INLINE bool orraGpuCheckFinite( ORRA_DIAG_DEVICE GpuDiagRingHeaderAtomic* hdr,
										  ORRA_DIAG_DEVICE GpuDiagEvent* events,
										  float val,
										  uint32_t fileId,
										  uint32_t line,
										  ORRA_DIAG_UINT3 tid ) {
	const uint32_t bits = orraFloatToBits( val );
	if ( ( bits & 0x7F800000u ) == 0x7F800000u ) {
		const uint32_t mantissa = bits & 0x007FFFFFu;
		const uint32_t signBit = bits >> 31u;
		const uint32_t subtype = ( mantissa != 0u ) ? 1u : ( ( signBit == 0u ) ? 2u : 3u );
		orraGpuRecordDiag( hdr, events, GpuDiagKind::NonFiniteFloat, fileId, line, subtype, tid, val, 0.0f,
						   bits, 0u );
		return false;
	}
	return true;
}

ORRA_DIAG_INLINE bool orraGpuCheckBounds( ORRA_DIAG_DEVICE GpuDiagRingHeaderAtomic* hdr,
										  ORRA_DIAG_DEVICE GpuDiagEvent* events,
										  uint32_t index,
										  uint32_t limit,
										  uint32_t fileId,
										  uint32_t line,
										  ORRA_DIAG_UINT3 tid ) {
	if ( index >= limit ) {
		orraGpuRecordDiag( hdr, events, GpuDiagKind::OutOfBounds, fileId, line, index, tid,
						   static_cast<float>( index ), static_cast<float>( limit ), index, limit );
		return false;
	}
	return true;
}

// ============================================================================
// 6. Shared Verification Kernel PODs (Exact CPU <-> GPU ABI)
// ============================================================================

struct alignas( 8 ) GpuAtomicU64Result {
	uint32_t lo;
	uint32_t hi;
};
static_assert( sizeof( GpuAtomicU64Result ) == 8, "GpuAtomicU64Result ABI must be exactly 8 bytes" );
static_assert( alignof( GpuAtomicU64Result ) == 8, "GpuAtomicU64Result ABI must be 8-byte aligned" );

#ifdef __METAL_VERSION__
struct alignas( 8 ) GpuAtomicU64ResultGpu {
	metal::atomic_uint lo;
	metal::atomic_uint hi;
};
static_assert( sizeof( GpuAtomicU64ResultGpu ) == 8, "GpuAtomicU64ResultGpu ABI must be 8 bytes" );
static_assert( alignof( GpuAtomicU64ResultGpu ) == 8, "GpuAtomicU64ResultGpu ABI must be 8-byte aligned" );
#endif

struct alignas( 16 ) SharedMathParityInput {
	ORRA_DIAG_FLOAT4 edgeAB;     // offset  0: xy = a, zw = b
	ORRA_DIAG_FLOAT4 sampleTrig; // offset 16: xy = p, z = trigArg, w = expArg
	ORRA_DIAG_FLOAT4 normalPow;  // offset 32: xyz = unit normal, w = powBase
	float acosArg;               // offset 48
	float atanY;                 // offset 52
	float atanX;                 // offset 56
	uint32_t atomicDelta;        // offset 60
};
static_assert( sizeof( SharedMathParityInput ) == 64, "SharedMathParityInput ABI must be exactly 64 bytes" );
static_assert( alignof( SharedMathParityInput ) == 16, "SharedMathParityInput ABI must be 16-byte aligned" );

struct alignas( 16 ) SharedMathParityOutput {
	float edgeAB;                  // offset  0
	float edgeBA;                  // offset  4
	float sinVal;                  // offset  8
	float cosVal;                  // offset 12
	float expVal;                  // offset 16
	float logVal;                  // offset 20
	float sqrtVal;                 // offset 24
	float acosVal;                 // offset 28
	float atan2Val;                // offset 32
	float powVal;                  // offset 36
	uint32_t pad0;                 // offset 40
	uint32_t pad1;                 // offset 44
	ORRA_DIAG_FLOAT4 tangentPad;   // offset 48: xyz = outT, w = 0
	ORRA_DIAG_FLOAT4 bitangentPad; // offset 64: xyz = outB, w = 0
};
static_assert( sizeof( SharedMathParityOutput ) == 80, "SharedMathParityOutput ABI must be exactly 80 bytes" );
static_assert( alignof( SharedMathParityOutput ) == 16, "SharedMathParityOutput ABI must be 16-byte aligned" );

struct alignas( 8 ) GpuDiagTrapUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t nanThreadX;
	uint32_t nanThreadY;
	uint32_t assertThreadX;
	uint32_t assertThreadY;
	uint32_t fileId;
	uint32_t bufferLimit;
};
static_assert( sizeof( GpuDiagTrapUniforms ) == 32, "GpuDiagTrapUniforms ABI must be exactly 32 bytes" );
static_assert( alignof( GpuDiagTrapUniforms ) == 8, "GpuDiagTrapUniforms ABI must be 8-byte aligned" );

struct alignas( 16 ) StagingArenaSamplePayload {
	float stampedValue;
	uint32_t batchId;
	uint32_t elementCount;
	uint32_t reserved;
};
static_assert( sizeof( StagingArenaSamplePayload ) == 16,
			   "StagingArenaSamplePayload ABI must be exactly 16 bytes" );
static_assert( alignof( StagingArenaSamplePayload ) == 16,
			   "StagingArenaSamplePayload ABI must be 16-byte aligned" );

struct alignas( 16 ) DualQueueOpUniforms {
	uint32_t count;
	float scale;
	float bias;
	uint32_t reserved;
};
static_assert( sizeof( DualQueueOpUniforms ) == 16, "DualQueueOpUniforms ABI must be exactly 16 bytes" );
static_assert( alignof( DualQueueOpUniforms ) == 16, "DualQueueOpUniforms ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<GpuAtomicU64Result>, "GpuAtomicU64Result must be POD" );
static_assert( std::is_trivially_copyable_v<SharedMathParityInput>, "SharedMathParityInput must be POD" );
static_assert( std::is_trivially_copyable_v<SharedMathParityOutput>, "SharedMathParityOutput must be POD" );
static_assert( std::is_trivially_copyable_v<GpuDiagTrapUniforms>, "GpuDiagTrapUniforms must be POD" );
static_assert( std::is_trivially_copyable_v<StagingArenaSamplePayload>,
			   "StagingArenaSamplePayload must be POD" );
static_assert( std::is_trivially_copyable_v<DualQueueOpUniforms>, "DualQueueOpUniforms must be POD" );
#endif

ORRA_DIAG_NODISCARD ORRA_DIAG_INLINE SharedMathParityOutput
orraEvalSharedMathParity( SharedMathParityInput in ) {
	SharedMathParityOutput out;
	const ORRA_DIAG_FLOAT2 a = orraMakeFloat2( in.edgeAB.x, in.edgeAB.y );
	const ORRA_DIAG_FLOAT2 b = orraMakeFloat2( in.edgeAB.z, in.edgeAB.w );
	const ORRA_DIAG_FLOAT2 p = orraMakeFloat2( in.sampleTrig.x, in.sampleTrig.y );
	out.edgeAB = orraEdgeFuncCanonical2D( a, b, p );
	out.edgeBA = orraEdgeFuncCanonical2D( b, a, p );
	out.sinVal = orraPreciseSin( in.sampleTrig.z );
	out.cosVal = orraPreciseCos( in.sampleTrig.z );
	out.expVal = orraPreciseExp( in.sampleTrig.w );
	out.logVal = orraPreciseLog( in.normalPow.w );
	out.sqrtVal = orraPreciseSqrt( in.normalPow.w );
	out.acosVal = orraPreciseAcos( in.acosArg );
	out.atan2Val = orraPreciseAtan2( in.atanY, in.atanX );
	out.powVal = orraPrecisePow( in.normalPow.w, 1.5f );
	out.pad0 = 0u;
	out.pad1 = 0u;
	const ORRA_DIAG_FLOAT3 n = orraMakeFloat3( in.normalPow.x, in.normalPow.y, in.normalPow.z );
	ORRA_DIAG_FLOAT3 t = orraMakeFloat3( 0.0f, 0.0f, 0.0f );
	ORRA_DIAG_FLOAT3 bt = orraMakeFloat3( 0.0f, 0.0f, 0.0f );
	orraBuildOrthonormalBasis( n, t, bt );
	out.tangentPad = orraMakeFloat4( t.x, t.y, t.z, 0.0f );
	out.bitangentPad = orraMakeFloat4( bt.x, bt.y, bt.z, 0.0f );
	return out;
}

} // namespace diag
} // namespace render
} // namespace engine

// ============================================================================
// Portable Source-Location Diagnostic Macros (Capture exact __LINE__ in MSL/C++)
// ============================================================================

#define ORRA_GPU_ASSERT( hdr, events, cond, fileId, code, tid, v0, v1 )                                        \
	::engine::render::diag::orraGpuAssert( ( hdr ), ( events ), ( cond ), ( fileId ),                          \
										   static_cast<uint32_t>( __LINE__ ), ( code ), ( tid ), ( v0 ),       \
										   ( v1 ) )

#define ORRA_GPU_CHECK_FINITE( hdr, events, val, fileId, tid )                                                 \
	::engine::render::diag::orraGpuCheckFinite( ( hdr ), ( events ), ( val ), ( fileId ),                      \
												static_cast<uint32_t>( __LINE__ ), ( tid ) )

#define ORRA_GPU_CHECK_BOUNDS( hdr, events, idx, lim, fileId, tid )                                            \
	::engine::render::diag::orraGpuCheckBounds( ( hdr ), ( events ), ( idx ), ( lim ), ( fileId ),             \
												static_cast<uint32_t>( __LINE__ ), ( tid ) )

#endif // ORRA_SHARED_MATH_H_INCLUDED
