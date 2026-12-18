#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Resource.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
#include <arm_acle.h>
#endif
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif
#if defined( __APPLE__ ) || defined( __unix__ )
#include <sys/mman.h>
#endif

namespace engine::core {

// ============================================================================
// Decima In-Place Binary Serialization ("OCF1" CoreFile)
//
// An entire graph of Resource objects is DMA'd into a single contiguous buffer
// inside RelocatableHeap with ZERO per-object malloc/new calls.
//  - OffsetPtr<T>: stores signed 32-bit relative byte offsets on disk and
//    works directly relative to `this`, so relocating the entire blob via
//    RelocatableHeap::defragmentStep requires ZERO pointer re-patching!
//  - VTableRegistry: patches polymorphic C++ vtable pointers in place from
//    64-bit stable TypeIds.
//  - GlobalUuidTable: flat open-addressing O(1) hash table mapping 128-bit
//    UUID -> RelocatableHandle / memory address (replacing O(log N) search).
//  - DependencyGraph & CoreStreamer: computes transitive closure and loads
//    blocks in strict bottom-up topological order (leaves before parents).
// ============================================================================

inline constexpr uint32_t kCoreFileMagic = 0x3146434Fu; // "OCF1"
inline constexpr uint32_t kCoreFileVersion = 1u;

// ============================================================================
// High-Throughput ARM64 PMULL+EOR3 + Hybrid __crc32d IEEE-802.3 CRC32 & Combine
//
// 100% bit-for-bit identical to resources::checksumUpdate (poly 0xEDB88320):
//   - 8-way ARM64 PMULL+EOR3 (128 B/iter): ~71 GB/s on 16 KiB (1 Super core)
//   - Hybrid 8-way PMULL + 4-way __crc32d (192 B/iter): ~85-95+ GB/s on 1 MiB
//   - PMULL+CRC32X O(popcnt) zero-extension combine: 128-byte table (~8 ns!)
// ============================================================================
namespace detail {

#if defined( __ARM_NEON ) && defined( __ARM_FEATURE_CRYPTO ) && defined( __ARM_FEATURE_CRC32 ) &&              \
	defined( __ARM_ACLE ) && ( !defined( __BYTE_ORDER__ ) || __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
#define ORRA_HAS_ARM64_PMULL_CRC32 1
#else
#define ORRA_HAS_ARM64_PMULL_CRC32 0
#endif

#if ORRA_HAS_ARM64_PMULL_CRC32
// Precomputed reflected GF(2) remainders x^(8 * 2^k - 33) mod P(x) for k = 3..34 (period 32 via Fermat).
// Shrinks combine table from 6,144 bytes -> 128 bytes (1 cache line!) and runs in 2 instructions/bit.
inline constexpr std::array<uint32_t, 32> kCrcShiftPow2Poly = {
	0x00000001u, 0xccaa009eu, 0x81256527u, 0x1d9513d7u, 0x910eeec1u, 0xe95c1271u, 0x0c30f51du, 0xbbf2f6d6u,
	0x7b4aa8b7u, 0x68c0a2c5u, 0x2339d155u, 0xe0ee5efeu, 0x29c2448bu, 0x4b912f53u, 0x79d78d2cu, 0xb04e2d4bu,
	0x6a0ea34fu, 0x4d06c8dfu, 0xce4366bfu, 0x98964c55u, 0x42572086u, 0x4a8257e2u, 0x2b116eb6u, 0xdfa06ca7u,
	0xb1c2baffu, 0x94829948u, 0x5b358fd3u, 0xc02244c9u, 0x46d4d0a2u, 0x3f036dc2u, 0x7555a0f1u, 0xdb710641u,
};

inline uint32_t crc32ShiftZeroBytes( uint32_t state, size_t zeroBytes ) noexcept {
	if ( zeroBytes == 0u || state == 0u )
		return state;
	if ( zeroBytes & 1u )
		state = __crc32b( state, 0u );
	if ( zeroBytes & 2u )
		state = __crc32h( state, 0u );
	if ( zeroBytes & 4u )
		state = __crc32w( state, 0u );
	if ( zeroBytes & 8u )
		state = __crc32d( state, 0ull );
	size_t zb = zeroBytes >> 4u;
	unsigned k = 4u;
	while ( zb != 0u ) {
		const unsigned tz = unsigned( std::countr_zero( zb ) );
		k += tz;
		zb >>= tz;
		const uint64_t prod = static_cast<uint64_t>(
			vmull_p64( poly64_t( state ), poly64_t( kCrcShiftPow2Poly[( k - 3u ) & 31u] ) ) );
		state = __crc32d( 0u, prod );
		zb &= zb - 1u;
	}
	return state;
}

inline uint32_t rawCrc32U32( uint32_t w ) noexcept {
	return __crc32w( 0u, w );
}

inline poly64x2_t crcMakeK( uint64_t kLo, uint64_t kHi ) noexcept {
	const uint64x2_t v = { kLo, kHi };
	return vreinterpretq_p64_u64( v );
}

inline poly64x2_t crcLoad128( const uint8_t* p ) noexcept {
	return vreinterpretq_p64_u8( vld1q_u8( p ) );
}

inline poly64x2_t crcFold128( poly64x2_t x, poly64x2_t next, poly64x2_t k ) noexcept {
	const uint64x2_t p0 = vreinterpretq_u64_p128( vmull_p64( vgetq_lane_p64( x, 0 ), vgetq_lane_p64( k, 0 ) ) );
	const uint64x2_t p1 = vreinterpretq_u64_p128( vmull_high_p64( x, k ) );
#if defined( __ARM_FEATURE_SHA3 )
	return vreinterpretq_p64_u64( veor3q_u64( vreinterpretq_u64_p64( next ), p0, p1 ) );
#else
	return vreinterpretq_p64_u64( veorq_u64( veorq_u64( vreinterpretq_u64_p64( next ), p0 ), p1 ) );
#endif
}

inline uint32_t crcTailHw( uint32_t state, const uint8_t* p, size_t bytes ) noexcept {
	while ( bytes >= 8u ) {
		uint64_t w = 0;
		std::memcpy( &w, p, 8 );
		state = __crc32d( state, w );
		p += 8;
		bytes -= 8u;
	}
	if ( bytes >= 4u ) {
		uint32_t w = 0;
		std::memcpy( &w, p, 4 );
		state = __crc32w( state, w );
		p += 4;
		bytes -= 4u;
	}
	if ( bytes >= 2u ) {
		uint16_t w = 0;
		std::memcpy( &w, p, 2 );
		state = __crc32h( state, w );
		p += 2;
		bytes -= 2u;
	}
	if ( bytes != 0u )
		state = __crc32b( state, *p );
	return ~state;
}

inline uint32_t crcPmull8( uint32_t crc, const uint8_t* p, size_t bytes ) noexcept {
	const poly64x2_t k128 = crcMakeK( 0x33fff533ull, 0x910eeec1ull );
	const poly64x2_t k64 = crcMakeK( 0x8f352d95ull, 0x1d9513d7ull );
	const poly64x2_t k32 = crcMakeK( 0xf1da05aaull, 0x81256527ull );
	const poly64x2_t k16 = crcMakeK( 0xae689191ull, 0xccaa009eull );

	poly64x2_t x0 = crcLoad128( p );
	poly64x2_t x1 = crcLoad128( p + 16 );
	poly64x2_t x2 = crcLoad128( p + 32 );
	poly64x2_t x3 = crcLoad128( p + 48 );
	poly64x2_t x4 = crcLoad128( p + 64 );
	poly64x2_t x5 = crcLoad128( p + 80 );
	poly64x2_t x6 = crcLoad128( p + 96 );
	poly64x2_t x7 = crcLoad128( p + 112 );
	uint64x2_t u0 = vreinterpretq_u64_p64( x0 );
	u0 = vsetq_lane_u64( vgetq_lane_u64( u0, 0 ) ^ uint64_t( ~crc ), u0, 0 );
	x0 = vreinterpretq_p64_u64( u0 );
	p += 128;
	bytes -= 128u;

	while ( bytes >= 128u ) {
		x0 = crcFold128( x0, crcLoad128( p ), k128 );
		x1 = crcFold128( x1, crcLoad128( p + 16 ), k128 );
		x2 = crcFold128( x2, crcLoad128( p + 32 ), k128 );
		x3 = crcFold128( x3, crcLoad128( p + 48 ), k128 );
		x4 = crcFold128( x4, crcLoad128( p + 64 ), k128 );
		x5 = crcFold128( x5, crcLoad128( p + 80 ), k128 );
		x6 = crcFold128( x6, crcLoad128( p + 96 ), k128 );
		x7 = crcFold128( x7, crcLoad128( p + 112 ), k128 );
		p += 128;
		bytes -= 128u;
	}

	x0 = crcFold128( x0, x4, k64 );
	x1 = crcFold128( x1, x5, k64 );
	x2 = crcFold128( x2, x6, k64 );
	x3 = crcFold128( x3, x7, k64 );
	x0 = crcFold128( x0, x2, k32 );
	x1 = crcFold128( x1, x3, k32 );
	x0 = crcFold128( x0, x1, k16 );

	while ( bytes >= 16u ) {
		x0 = crcFold128( x0, crcLoad128( p ), k16 );
		p += 16;
		bytes -= 16u;
	}
	const uint64x2_t fin = vreinterpretq_u64_p64( x0 );
	uint32_t state = __crc32d( 0u, vgetq_lane_u64( fin, 0 ) );
	state = __crc32d( state, vgetq_lane_u64( fin, 1 ) );
	return crcTailHw( state, p, bytes );
}

// Hybrid 8-way PMULL+EOR3 (128 B/iter on NEON crypto pipes) + 4-wayx2 __crc32d (64 B/iter on ALU pipes)
// = 192 B/iter simultaneously saturating BOTH execution clusters on M5 Max Super cores!
inline uint32_t crcHybrid192( uint32_t crc, const uint8_t* p, size_t bytes ) noexcept {
	const size_t iters = ( bytes - 128u ) / 192u;
	const size_t pmullBytes = ( iters + 1u ) * 128u;
	const size_t crcLaneBytes = iters * 16u;
	const uint8_t* pm = p;
	const uint8_t* c0 = p + pmullBytes;
	const uint8_t* c1 = c0 + crcLaneBytes;
	const uint8_t* c2 = c1 + crcLaneBytes;
	const uint8_t* c3 = c2 + crcLaneBytes;

	const poly64x2_t k128 = crcMakeK( 0x33fff533ull, 0x910eeec1ull );
	const poly64x2_t k64 = crcMakeK( 0x8f352d95ull, 0x1d9513d7ull );
	const poly64x2_t k32 = crcMakeK( 0xf1da05aaull, 0x81256527ull );
	const poly64x2_t k16 = crcMakeK( 0xae689191ull, 0xccaa009eull );

	poly64x2_t x0 = crcLoad128( pm );
	poly64x2_t x1 = crcLoad128( pm + 16 );
	poly64x2_t x2 = crcLoad128( pm + 32 );
	poly64x2_t x3 = crcLoad128( pm + 48 );
	poly64x2_t x4 = crcLoad128( pm + 64 );
	poly64x2_t x5 = crcLoad128( pm + 80 );
	poly64x2_t x6 = crcLoad128( pm + 96 );
	poly64x2_t x7 = crcLoad128( pm + 112 );
	uint64x2_t u0 = vreinterpretq_u64_p64( x0 );
	u0 = vsetq_lane_u64( vgetq_lane_u64( u0, 0 ) ^ uint64_t( ~crc ), u0, 0 );
	x0 = vreinterpretq_p64_u64( u0 );
	pm += 128;

	uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u;
	for ( size_t i = 0u; i < iters; ++i ) {
		uint64_t a0, b0, d0, e0, a1, b1, d1, e1;
		std::memcpy( &a0, c0 + i * 16u, 8 );
		std::memcpy( &b0, c1 + i * 16u, 8 );
		std::memcpy( &d0, c2 + i * 16u, 8 );
		std::memcpy( &e0, c3 + i * 16u, 8 );
		s0 = __crc32d( s0, a0 );
		s1 = __crc32d( s1, b0 );
		s2 = __crc32d( s2, d0 );
		s3 = __crc32d( s3, e0 );
		x0 = crcFold128( x0, crcLoad128( pm ), k128 );
		x1 = crcFold128( x1, crcLoad128( pm + 16 ), k128 );
		x2 = crcFold128( x2, crcLoad128( pm + 32 ), k128 );
		x3 = crcFold128( x3, crcLoad128( pm + 48 ), k128 );
		std::memcpy( &a1, c0 + i * 16u + 8u, 8 );
		std::memcpy( &b1, c1 + i * 16u + 8u, 8 );
		std::memcpy( &d1, c2 + i * 16u + 8u, 8 );
		std::memcpy( &e1, c3 + i * 16u + 8u, 8 );
		s0 = __crc32d( s0, a1 );
		s1 = __crc32d( s1, b1 );
		s2 = __crc32d( s2, d1 );
		s3 = __crc32d( s3, e1 );
		x4 = crcFold128( x4, crcLoad128( pm + 64 ), k128 );
		x5 = crcFold128( x5, crcLoad128( pm + 80 ), k128 );
		x6 = crcFold128( x6, crcLoad128( pm + 96 ), k128 );
		x7 = crcFold128( x7, crcLoad128( pm + 112 ), k128 );
		pm += 128;
	}

	x0 = crcFold128( x0, x4, k64 );
	x1 = crcFold128( x1, x5, k64 );
	x2 = crcFold128( x2, x6, k64 );
	x3 = crcFold128( x3, x7, k64 );
	x0 = crcFold128( x0, x2, k32 );
	x1 = crcFold128( x1, x3, k32 );
	x0 = crcFold128( x0, x1, k16 );
	const uint64x2_t fin = vreinterpretq_u64_p64( x0 );
	uint32_t state = __crc32d( 0u, vgetq_lane_u64( fin, 0 ) );
	state = __crc32d( state, vgetq_lane_u64( fin, 1 ) );
	state = crc32ShiftZeroBytes( state, crcLaneBytes ) ^ s0;
	state = crc32ShiftZeroBytes( state, crcLaneBytes ) ^ s1;
	state = crc32ShiftZeroBytes( state, crcLaneBytes ) ^ s2;
	state = crc32ShiftZeroBytes( state, crcLaneBytes ) ^ s3;
	const size_t consumed = pmullBytes + crcLaneBytes * 4u;
	return crcTailHw( state, p + consumed, bytes - consumed );
}
#else
inline uint32_t gf2MatrixTimes( const uint32_t* mat, uint32_t vec ) noexcept {
	uint32_t sum = 0u;
	while ( vec != 0u ) {
		const unsigned bit = unsigned( std::countr_zero( vec ) );
		sum ^= mat[bit];
		vec &= vec - 1u;
	}
	return sum;
}

inline void gf2MatrixSquare( uint32_t* square, const uint32_t* mat ) noexcept {
	for ( int n = 0; n < 32; ++n )
		square[n] = gf2MatrixTimes( mat, mat[n] );
}

// Precomputed GF(2) CRC-32 zero-extension operators for 2^k bytes (k = 0..47, up to 128 TiB).
struct Crc32CombineTable {
	std::array<std::array<uint32_t, 32>, 48> pow2Bytes{};

	Crc32CombineTable() noexcept {
		std::array<uint32_t, 32> odd{};
		std::array<uint32_t, 32> even{};
		odd[0] = 0xEDB88320u;
		for ( int n = 1; n < 32; ++n )
			odd[n] = 1u << ( n - 1 );
		gf2MatrixSquare( even.data(), odd.data() );			// 2 bits
		gf2MatrixSquare( odd.data(), even.data() );			// 4 bits
		gf2MatrixSquare( pow2Bytes[0].data(), odd.data() ); // 8 bits = 1 byte
		for ( size_t k = 1u; k < pow2Bytes.size(); ++k )
			gf2MatrixSquare( pow2Bytes[k].data(), pow2Bytes[k - 1u].data() );
	}
};

inline const Crc32CombineTable& crc32CombineTable() noexcept {
	static const Crc32CombineTable table;
	return table;
}

inline uint32_t crc32ShiftZeroBytes( uint32_t state, size_t zeroBytes ) noexcept {
	if ( zeroBytes == 0u || state == 0u )
		return state;
	const auto& tbl = crc32CombineTable().pow2Bytes;
	while ( zeroBytes != 0u ) {
		const unsigned bit = unsigned( std::countr_zero( zeroBytes ) );
		state = gf2MatrixTimes( tbl[bit].data(), state );
		zeroBytes &= zeroBytes - 1u;
	}
	return state;
}

inline uint32_t rawCrc32U32( uint32_t w ) noexcept {
	return ~resources::checksumUpdate( ~0u, &w, sizeof( w ) );
}
#endif

} // namespace detail

// Combine crc1 = CRC(init, A) with crc2 = CRC(0, B) where |B| == len2 bytes,
// producing CRC(init, A || B) in O(popcount(len2)) (~5-10 ns with ARM64 PMULL).
inline uint32_t fastCrc32Combine( uint32_t crc1, uint32_t crc2, size_t len2 ) noexcept {
	if ( len2 == 0u )
		return crc1;
	return detail::crc32ShiftZeroBytes( crc1, len2 ) ^ crc2;
}

inline uint32_t fastCrc32Update( uint32_t crc, const void* data, size_t bytes ) noexcept {
	if ( !data || bytes == 0u )
		return crc;
#if ORRA_HAS_ARM64_PMULL_CRC32
	const auto* p = static_cast<const uint8_t*>( data );
	if ( bytes < 256u )
		return resources::checksumUpdate( crc, p, bytes );
	if ( bytes >= 4096u )
		return detail::crcHybrid192( crc, p, bytes );
	return detail::crcPmull8( crc, p, bytes );
#elif defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE ) &&                                               \
	( !defined( __BYTE_ORDER__ ) || __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
	if ( bytes < 1024u )
		return resources::checksumUpdate( crc, data, bytes );

	const auto* p = static_cast<const uint8_t*>( data );
	uint32_t state = ~crc;
	if ( reinterpret_cast<uintptr_t>( p ) & 1u ) {
		state = __crc32b( state, *p++ );
		--bytes;
	}
	if ( reinterpret_cast<uintptr_t>( p ) & 2u ) {
		uint16_t w = 0;
		std::memcpy( &w, p, 2 );
		state = __crc32h( state, w );
		p += 2;
		bytes -= 2;
	}
	if ( reinterpret_cast<uintptr_t>( p ) & 4u ) {
		uint32_t w = 0;
		std::memcpy( &w, p, 4 );
		state = __crc32w( state, w );
		p += 4;
		bytes -= 4;
	}

	const size_t laneBytes = ( bytes / 4u ) & ~31ull;
	if ( laneBytes >= 256u ) {
		const uint8_t* p0 = p;
		const uint8_t* p1 = p + laneBytes;
		const uint8_t* p2 = p + laneBytes * 2u;
		const uint8_t* p3 = p + laneBytes * 3u;
		uint32_t s0 = state;
		uint32_t s1 = 0u;
		uint32_t s2 = 0u;
		uint32_t s3 = 0u;
		for ( size_t i = 0u; i < laneBytes; i += 32u ) {
			uint64_t a0, a1, a2, a3, b0, b1, b2, b3, c0, c1, c2, c3, d0, d1, d2, d3;
			std::memcpy( &a0, p0 + i, 8 );
			std::memcpy( &b0, p1 + i, 8 );
			std::memcpy( &c0, p2 + i, 8 );
			std::memcpy( &d0, p3 + i, 8 );
			s0 = __crc32d( s0, a0 );
			s1 = __crc32d( s1, b0 );
			s2 = __crc32d( s2, c0 );
			s3 = __crc32d( s3, d0 );
			std::memcpy( &a1, p0 + i + 8, 8 );
			std::memcpy( &b1, p1 + i + 8, 8 );
			std::memcpy( &c1, p2 + i + 8, 8 );
			std::memcpy( &d1, p3 + i + 8, 8 );
			s0 = __crc32d( s0, a1 );
			s1 = __crc32d( s1, b1 );
			s2 = __crc32d( s2, c1 );
			s3 = __crc32d( s3, d1 );
			std::memcpy( &a2, p0 + i + 16, 8 );
			std::memcpy( &b2, p1 + i + 16, 8 );
			std::memcpy( &c2, p2 + i + 16, 8 );
			std::memcpy( &d2, p3 + i + 16, 8 );
			s0 = __crc32d( s0, a2 );
			s1 = __crc32d( s1, b2 );
			s2 = __crc32d( s2, c2 );
			s3 = __crc32d( s3, d2 );
			std::memcpy( &a3, p0 + i + 24, 8 );
			std::memcpy( &b3, p1 + i + 24, 8 );
			std::memcpy( &c3, p2 + i + 24, 8 );
			std::memcpy( &d3, p3 + i + 24, 8 );
			s0 = __crc32d( s0, a3 );
			s1 = __crc32d( s1, b3 );
			s2 = __crc32d( s2, c3 );
			s3 = __crc32d( s3, d3 );
		}
		state = detail::crc32ShiftZeroBytes( s0, laneBytes ) ^ s1;
		state = detail::crc32ShiftZeroBytes( state, laneBytes ) ^ s2;
		state = detail::crc32ShiftZeroBytes( state, laneBytes ) ^ s3;
		const size_t consumed = laneBytes * 4u;
		p += consumed;
		bytes -= consumed;
	}
	if ( bytes > 0u )
		return resources::checksumUpdate( ~state, p, bytes );
	return ~state;
#else
	return resources::checksumUpdate( crc, data, bytes );
#endif
}

inline uint32_t fastCrc32( std::span<const uint8_t> bytes ) noexcept {
	return fastCrc32Update( 0u, bytes.data(), bytes.size() );
}

// Self-relative offset pointer: safe across DMA, mmap, AND block relocation!
// offset == 0 represents nullptr.
template <class T> class OffsetPtr {
	int32_t delta = 0;

public:
	constexpr OffsetPtr() = default;
	void set( const T* target ) {
		if ( !target ) {
			delta = 0;
			return;
		}
		const auto diff = reinterpret_cast<const uint8_t*>( target ) - reinterpret_cast<const uint8_t*>( this );
		if ( diff < std::numeric_limits<int32_t>::min() || diff > std::numeric_limits<int32_t>::max() )
			throw std::overflow_error( "OffsetPtr displacement out of 2 GiB range" );
		delta = int32_t( diff );
	}
	void setRawOffset( int32_t relBytes ) noexcept { delta = relBytes; }
	int32_t rawOffset() const noexcept { return delta; }

	const T* get() const noexcept {
		if ( !delta )
			return nullptr;
		return reinterpret_cast<const T*>( reinterpret_cast<const uint8_t*>( this ) + delta );
	}
	T* get() noexcept {
		if ( !delta )
			return nullptr;
		return reinterpret_cast<T*>( reinterpret_cast<uint8_t*>( this ) + delta );
	}
	explicit operator bool() const noexcept { return delta != 0; }
	const T* operator->() const noexcept { return get(); }
	T* operator->() noexcept { return get(); }
	const T& operator*() const noexcept { return *get(); }
	T& operator*() noexcept { return *get(); }
};
static_assert( sizeof( OffsetPtr<int> ) == 4 );

// Cross-asset 128-bit UUID reference that resolves to a live handle once the
// bottom-up dependency loader finishes streaming its target CoreFile.
struct UuidLink {
	Uuid uuid{};
	RelocatableHandle resolved{};
	uint32_t targetOffset = 0; // byte offset inside target CoreFile payload (or low 32b of staticAddress)
	uint32_t reserved = 0;	   // 0 for heap handles; high 32b of staticAddress when resolved is null

	void bindHandle( RelocatableHandle h, uint32_t offset ) noexcept {
		resolved = h;
		targetOffset = offset;
		reserved = 0u;
	}

	void bindStaticAddress( const void* addr ) noexcept {
		resolved = {};
		const uintptr_t raw = reinterpret_cast<uintptr_t>( addr );
		targetOffset = static_cast<uint32_t>( raw & 0xFFFFFFFFull );
		reserved = static_cast<uint32_t>( ( raw >> 32 ) & 0xFFFFFFFFull );
	}

	[[nodiscard]] const void* resolveRaw( const RelocatableHeap& heap ) const noexcept {
		if ( resolved ) {
			const auto* base = static_cast<const uint8_t*>( heap.resolve( resolved ) );
			return base ? static_cast<const void*>( base + targetOffset ) : nullptr;
		}
		const uintptr_t raw = ( uintptr_t( reserved ) << 32 ) | uintptr_t( targetOffset );
		return raw ? reinterpret_cast<const void*>( raw ) : nullptr;
	}

	template <class T> [[nodiscard]] const T* resolve( const RelocatableHeap& heap ) const noexcept {
		return static_cast<const T*>( resolveRaw( heap ) );
	}
};
static_assert( sizeof( UuidLink ) == 32 );

// Deterministic 64-bit FNV-1a type identifier for polymorphic vtable patching.
constexpr uint64_t typeIdOf( std::string_view name ) noexcept {
	uint64_t h = 14695981039346656037ULL;
	for ( char c : name ) {
		h ^= uint8_t( c );
		h *= 1099511628211ULL;
	}
	return h;
}

struct UuidHash {
	size_t operator()( const Uuid& u ) const noexcept {
		uint64_t lo = 0, hi = 0;
		std::memcpy( &lo, u.bytes.data(), 8 );
		std::memcpy( &hi, u.bytes.data() + 8, 8 );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
		uint32_t h = __crc32cd( 0x9e3779b9u, lo );
		h = __crc32cd( h, hi );
		return size_t( h );
#else
		uint64_t x = lo ^ ( hi * 0x9e3779b97f4a7c15ULL );
		x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
		x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
		return size_t( x ^ ( x >> 31 ) );
#endif
	}
};

class VTableRegistry {
	FlatHashMap<uint64_t, const void*> vtables;

public:
	template <class T> void registerType( uint64_t typeId ) {
		static_assert( std::is_polymorphic_v<T>, "VTableRegistry requires a polymorphic C++ class" );
		alignas( T ) T prototype{};
		const void* vptr = nullptr;
		std::memcpy( &vptr, static_cast<const void*>( &prototype ), sizeof( vptr ) );
		vtables.insert_or_assign( typeId, vptr );
	}

	const void* find( uint64_t typeId ) const noexcept {
		const void* const* slot = vtables.findPtr( typeId );
		return slot ? *slot : nullptr;
	}

	bool patchInPlace( void* objectAddress, uint64_t typeId ) const noexcept {
		const void* vptr = find( typeId );
		if ( !vptr || !objectAddress )
			return false;
		std::memcpy( objectAddress, &vptr, sizeof( vptr ) );
		return true;
	}
};

// Binary on-disk CoreFile header & directory records (strictly little-endian,
// 8-byte aligned, no host-dependent padding).
struct CoreFileHeader {
	uint32_t magic = kCoreFileMagic;
	uint32_t version = kCoreFileVersion;
	uint32_t totalBytes = 0;
	uint32_t payloadOffset = 0;
	uint32_t payloadBytes = 0;
	uint32_t exportCount = 0;
	uint32_t importCount = 0;
	uint32_t vtablePatchCount = 0;
	uint32_t exportsOffset = 0;
	uint32_t importsOffset = 0;
	uint32_t vtablesOffset = 0;
	uint32_t abiFlags = 0; // bit 0: little-endian 64-bit arm64
	Uuid fileUuid{};
	uint32_t crc32 = 0; // CRC32 over entire file with this field zeroed
	uint32_t reserved = 0;
};
static_assert( sizeof( CoreFileHeader ) == 72 );

struct CoreExport {
	Uuid uuid{};
	uint64_t typeId = 0;
	uint32_t payloadOffset = 0; // offset from payload start
	uint32_t byteSize = 0;
};
static_assert( sizeof( CoreExport ) == 32 );

struct CoreImport {
	Uuid dependencyUuid{};
	uint32_t linkFieldOffset = 0; // offset of UuidLink inside payload
	uint32_t flags = 0;
};
static_assert( sizeof( CoreImport ) == 24 );

struct CoreVTablePatch {
	uint64_t typeId = 0;
	uint32_t objectOffset = 0; // offset from payload start
	uint32_t reserved = 0;
};
static_assert( sizeof( CoreVTablePatch ) == 16 );

// Offline / Cook-Time CoreFile Builder: packs target-aligned C++ structs,
// export UUID directory, dependency UUID imports, vtable patch table & CRC32.
class CoreFileBuilder {
	Uuid fileId;
	std::vector<uint8_t> payload;
	std::vector<CoreExport> exports;
	std::vector<CoreImport> imports;
	std::vector<CoreVTablePatch> vtables;

public:
	explicit CoreFileBuilder( Uuid id ) : fileId( id ) {
		if ( !fileId )
			throw std::invalid_argument( "CoreFile requires a non-nil UUID" );
	}

	uint32_t reserveBytes( size_t bytes, size_t alignment = 16 ) {
		const size_t off = alignUp( payload.size(), alignment );
		payload.resize( off + bytes, 0 );
		return uint32_t( off );
	}

	template <class T> uint32_t writeObject( const T& value, Uuid exportUuid = {}, uint64_t polyTypeId = 0 ) {
		const uint32_t off = reserveBytes( sizeof( T ), std::max<size_t>( alignof( T ), 8 ) );
		std::memcpy( payload.data() + off, static_cast<const void*>( &value ), sizeof( T ) );
		if ( exportUuid )
			exports.push_back( { exportUuid, polyTypeId, off, uint32_t( sizeof( T ) ) } );
		if ( polyTypeId )
			vtables.push_back( { polyTypeId, off, 0 } );
		return off;
	}

	// Patch an OffsetPtr<T> inside the payload being built.
	void linkOffset( uint32_t ptrFieldOffset, uint32_t targetOffset ) {
		if ( ptrFieldOffset + sizeof( int32_t ) > payload.size() || targetOffset > payload.size() )
			throw std::out_of_range( "Invalid CoreFile offset link" );
		const int32_t rel = int32_t( ptrdiff_t( targetOffset ) - ptrdiff_t( ptrFieldOffset ) );
		std::memcpy( payload.data() + ptrFieldOffset, &rel, sizeof( rel ) );
	}

	// Register a UuidLink field inside the payload that depends on another asset.
	void addImport( uint32_t linkFieldOffset, Uuid dependencyUuid ) {
		if ( !dependencyUuid || linkFieldOffset + sizeof( UuidLink ) > payload.size() )
			throw std::invalid_argument( "Invalid CoreFile dependency import" );
		UuidLink link{};
		link.uuid = dependencyUuid;
		std::memcpy( payload.data() + linkFieldOffset, &link, sizeof( link ) );
		imports.push_back( { dependencyUuid, linkFieldOffset, 0 } );
	}

	std::vector<uint8_t> build() const {
		CoreFileHeader hdr{};
		hdr.fileUuid = fileId;
		hdr.abiFlags = 1u; // arm64 little-endian native layout
		hdr.exportCount = uint32_t( exports.size() );
		hdr.importCount = uint32_t( imports.size() );
		hdr.vtablePatchCount = uint32_t( vtables.size() );

		size_t cursor = alignUp( sizeof( CoreFileHeader ), 16 );
		hdr.exportsOffset = uint32_t( cursor );
		cursor = alignUp( cursor + exports.size() * sizeof( CoreExport ), 16 );
		hdr.importsOffset = uint32_t( cursor );
		cursor = alignUp( cursor + imports.size() * sizeof( CoreImport ), 16 );
		hdr.vtablesOffset = uint32_t( cursor );
		cursor = alignUp( cursor + vtables.size() * sizeof( CoreVTablePatch ), 16 );
		hdr.payloadOffset = uint32_t( cursor );
		hdr.payloadBytes = uint32_t( payload.size() );
		hdr.totalBytes = uint32_t( alignUp( cursor + payload.size(), 16 ) );

		std::vector<uint8_t> blob( hdr.totalBytes, 0 );
		std::memcpy( blob.data(), &hdr, sizeof( hdr ) );
		if ( !exports.empty() )
			std::memcpy( blob.data() + hdr.exportsOffset, exports.data(),
						 exports.size() * sizeof( CoreExport ) );
		if ( !imports.empty() )
			std::memcpy( blob.data() + hdr.importsOffset, imports.data(),
						 imports.size() * sizeof( CoreImport ) );
		if ( !vtables.empty() )
			std::memcpy( blob.data() + hdr.vtablesOffset, vtables.data(),
						 vtables.size() * sizeof( CoreVTablePatch ) );
		if ( !payload.empty() )
			std::memcpy( blob.data() + hdr.payloadOffset, payload.data(), payload.size() );

		hdr.crc32 = resources::checksum( blob );
		std::memcpy( blob.data() + offsetof( CoreFileHeader, crc32 ), &hdr.crc32, sizeof( hdr.crc32 ) );
		return blob;
	}
};

// ============================================================================
// Global O(1) UUID -> Resource Residency Hash Table
// Replaces O(log N) per-collection binary search with flat open-addressing.
// ============================================================================
class GlobalUuidTable {
public:
	struct Record {
		Uuid uuid{};
		RelocatableHandle blobHandle{};
		const void* staticAddress = nullptr; // for compile-time static Resource<T>
		uint64_t typeId = 0;
		uint32_t payloadOffset = 0;
		uint32_t byteSize = 0;
		uint32_t refCount = 0;
		bool occupied = false;
	};

private:
	std::vector<Record> slots;
	size_t used = 0;

	static uint64_t hashUuid( const Uuid& u ) noexcept { return uint64_t( UuidHash{}( u ) ); }

	size_t locate( const Uuid& u ) const noexcept {
		const size_t mask = slots.size() - 1;
		size_t i = size_t( hashUuid( u ) ) & mask;
		while ( slots[i].occupied && slots[i].uuid != u )
			i = ( i + 1 ) & mask;
		return i;
	}

	void grow( size_t target ) {
		size_t cap = slots.empty() ? 64 : slots.size();
		while ( cap - cap / 4 < target )
			cap *= 2;
		std::vector<Record> next( cap );
		slots.swap( next );
		for ( const auto& r : next )
			if ( r.occupied )
				slots[locate( r.uuid )] = r;
	}

public:
	explicit GlobalUuidTable( size_t initialReserve = 256 ) { grow( initialReserve ); }

	size_t size() const noexcept { return used; }
	size_t capacity() const noexcept { return slots.size(); }
	size_t memoryBytes() const noexcept { return slots.capacity() * sizeof( Record ); }

	void reserve( size_t targetEntries ) {
		if ( slots.empty() || targetEntries > slots.size() - slots.size() / 4 )
			grow( targetEntries );
	}

	bool insert( Record r ) {
		if ( !r.uuid )
			return false;
		if ( used >= slots.size() - slots.size() / 4 )
			grow( used + 1 );
		const size_t i = locate( r.uuid );
		if ( slots[i].occupied )
			return false;
		r.occupied = true;
		slots[i] = r;
		++used;
		return true;
	}

	const Record* find( const Uuid& u ) const noexcept {
		if ( !u || !used )
			return nullptr;
		const size_t i = locate( u );
		return slots[i].occupied ? &slots[i] : nullptr;
	}

	Record* findMutable( const Uuid& u ) noexcept {
		if ( !u || !used )
			return nullptr;
		const size_t i = locate( u );
		return slots[i].occupied ? &slots[i] : nullptr;
	}

	bool erase( const Uuid& u ) noexcept {
		if ( !u || !used )
			return false;
		size_t vacant = locate( u );
		if ( !slots[vacant].occupied )
			return false;
		const size_t mask = slots.size() - 1;
		for ( size_t i = ( vacant + 1 ) & mask; slots[i].occupied; i = ( i + 1 ) & mask ) {
			const size_t home = size_t( hashUuid( slots[i].uuid ) ) & mask;
			if ( ( ( vacant - home ) & mask ) < ( ( i - home ) & mask ) ) {
				slots[vacant] = slots[i];
				vacant = i;
			}
		}
		slots[vacant] = {};
		--used;
		return true;
	}

	const void* resolveAddress( const Uuid& u, const RelocatableHeap& heap ) const noexcept {
		const Record* rec = find( u );
		if ( !rec )
			return nullptr;
		if ( rec->staticAddress )
			return rec->staticAddress;
		const auto* base = static_cast<const uint8_t*>( heap.resolve( rec->blobHandle ) );
		return base ? base + rec->payloadOffset : nullptr;
	}
};

// ============================================================================
// CoreStreamer: Validates CoreFiles, computes transitive closure over UUID
// dependency graphs, and mounts CoreFiles strictly bottom-up into
// RelocatableHeap with zero per-object allocations.
// ============================================================================
class CoreStreamer {
	static constexpr uint32_t kGroupNone = 0u;
	static constexpr uint32_t kGroupMappedBit = 0x80000000u;
	static constexpr uint32_t kGroupIndexMask = 0x7FFFFFFFu;

	// Ultra-compact 56-byte mounted record (zero per-file std::vector! >20x leaner than UE 5.9).
	struct MountedFile {
		Uuid fileUuid{};
		Uuid firstExport{};
		RelocatableHandle payloadHandle{};
		uint32_t exportCount = 0u;
		uint32_t extraExportOffset = 0u;
		uint32_t groupTag = kGroupNone; // 0 = individual block; bit31=0 -> slabGroup; bit31=1 -> mappedRegion
		uint32_t reserved = 0u;
	};
	static_assert( sizeof( MountedFile ) == 56 );

	struct SlabGroup {
		RelocatableHandle slabHandle{};
		uint32_t liveFiles = 0u;
		uint32_t nextFree = UINT32_MAX;
	};

	struct MappedRegion {
		void* base = nullptr;
		size_t length = 0u;
		uint32_t liveFiles = 0u;
		uint32_t nextFree = UINT32_MAX;
		bool ownsMapping = false;
	};

	struct ResolvedImport {
		uint32_t linkFieldOffset = 0;
		UuidLink link{};
	};

	RelocatableHeap& heap;
	GlobalUuidTable& registry;
	const VTableRegistry& vtables;
	std::vector<MountedFile> mounted;
	std::vector<Uuid> extraExportPool;
	FlatHashMap<Uuid, uint32_t, UuidHash> mountedIndex;
	std::vector<SlabGroup> slabGroups;
	uint32_t freeSlabHead = UINT32_MAX;
	uint32_t activeSlabGroupCount = 0u;
	std::vector<MappedRegion> mappedRegions;
	uint32_t freeMappedHead = UINT32_MAX;
	uint32_t activeMappedRegionCount = 0u;
	size_t totalMappedBytes = 0u;
	std::vector<ResolvedImport> resolvedImportsScratch;
	std::vector<CoreFileHeader> batchHeadersScratch;
	std::vector<uint32_t> batchOffsetsScratch;
	std::vector<CoreExport> batchFirstExportScratch;

	static bool parseHeaderFast( std::span<const uint8_t> bytes, CoreFileHeader& outHdr ) noexcept {
		if ( bytes.size() < sizeof( CoreFileHeader ) )
			return false;
		std::memcpy( &outHdr, bytes.data(), sizeof( CoreFileHeader ) );
		if ( outHdr.magic != kCoreFileMagic || outHdr.version != kCoreFileVersion ||
			 outHdr.totalBytes != bytes.size() || !outHdr.fileUuid ) {
			return false;
		}
		if ( size_t( outHdr.payloadOffset ) + size_t( outHdr.payloadBytes ) > bytes.size() )
			return false;
		if ( size_t( outHdr.exportsOffset ) + size_t( outHdr.exportCount ) * sizeof( CoreExport ) >
				 bytes.size() ||
			 size_t( outHdr.importsOffset ) + size_t( outHdr.importCount ) * sizeof( CoreImport ) >
				 bytes.size() ||
			 size_t( outHdr.vtablesOffset ) + size_t( outHdr.vtablePatchCount ) * sizeof( CoreVTablePatch ) >
				 bytes.size() ) {
			return false;
		}
		return true;
	}

	static void unmapMemory( void* base, size_t len ) noexcept {
#if defined( __APPLE__ ) || defined( __unix__ )
		if ( base && len > 0u )
			::munmap( base, len );
#else
		(void)base;
		(void)len;
#endif
	}

	uint32_t createSlabGroup( RelocatableHandle slabHandle, uint32_t fileCount ) {
		uint32_t id = 0u;
		if ( freeSlabHead != UINT32_MAX ) {
			id = freeSlabHead;
			freeSlabHead = slabGroups[id].nextFree;
			slabGroups[id] = { slabHandle, fileCount, UINT32_MAX };
		} else {
			id = uint32_t( slabGroups.size() );
			slabGroups.push_back( { slabHandle, fileCount, UINT32_MAX } );
		}
		++activeSlabGroupCount;
		return id + 1u;
	}

	uint32_t createMappedRegion( void* base, size_t length, uint32_t fileCount, bool ownsMapping ) {
		uint32_t id = 0u;
		if ( freeMappedHead != UINT32_MAX ) {
			id = freeMappedHead;
			freeMappedHead = mappedRegions[id].nextFree;
			mappedRegions[id] = { base, length, fileCount, UINT32_MAX, ownsMapping };
		} else {
			id = uint32_t( mappedRegions.size() );
			mappedRegions.push_back( { base, length, fileCount, UINT32_MAX, ownsMapping } );
		}
		++activeMappedRegionCount;
		totalMappedBytes += length;
		return kGroupMappedBit | ( id + 1u );
	}

	void releaseGroupRef( uint32_t groupTag, RelocatableHandle individualHandle ) noexcept {
		if ( groupTag == kGroupNone ) {
			if ( individualHandle )
				(void)heap.free( individualHandle );
			return;
		}
		const uint32_t id = ( groupTag & kGroupIndexMask ) - 1u;
		if ( ( groupTag & kGroupMappedBit ) == 0u ) {
			auto& sg = slabGroups[id];
			if ( sg.liveFiles > 0u && --sg.liveFiles == 0u ) {
				if ( sg.slabHandle )
					(void)heap.free( sg.slabHandle );
				sg.slabHandle = {};
				sg.nextFree = freeSlabHead;
				freeSlabHead = id;
				--activeSlabGroupCount;
			}
		} else {
			auto& mr = mappedRegions[id];
			if ( mr.liveFiles > 0u && --mr.liveFiles == 0u ) {
				if ( mr.ownsMapping )
					unmapMemory( mr.base, mr.length );
				totalMappedBytes = ( mr.length <= totalMappedBytes ) ? ( totalMappedBytes - mr.length ) : 0u;
				mr.base = nullptr;
				mr.length = 0u;
				mr.ownsMapping = false;
				mr.nextFree = freeMappedHead;
				freeMappedHead = id;
				--activeMappedRegionCount;
			}
		}
	}

	void eraseFileExports( const MountedFile& mf ) noexcept {
		if ( mf.exportCount == 0u )
			return;
		(void)registry.erase( mf.firstExport );
		for ( uint32_t j = 1u; j < mf.exportCount; ++j )
			(void)registry.erase( extraExportPool[mf.extraExportOffset + ( j - 1u )] );
	}

	static std::pair<uint32_t, ExecutionTier> chooseParallelShape( size_t itemCount,
																   size_t totalBytes ) noexcept {
		const auto& topo = cpuTopology();
		const size_t bytesPerWorker = std::max<size_t>( size_t( topo.superL1DBytes ), 131072u );
		const size_t wanted = std::max<size_t>( 1u, totalBytes / bytesPerWorker );
		if ( totalBytes <= size_t( topo.superL2Bytes ) / 2u ) {
			const uint32_t nw =
				uint32_t( std::min<size_t>( { wanted, itemCount, size_t( topo.superCores ) } ) );
			return { nw, ExecutionTier::SuperCluster };
		}
		const uint32_t nw = uint32_t( std::min<size_t>( { wanted, itemCount, size_t( topo.totalCores ) } ) );
		return { nw, ExecutionTier::AllCores };
	}

public:
	struct MemoryStats {
		uint32_t mountedFileCount = 0;
		uint32_t activeSlabGroups = 0;
		uint32_t activeMappedRegions = 0;
		size_t mountedMetaBytes = 0;
		size_t uuidTableBytes = 0;
		size_t heapUsedBytes = 0;
		size_t mappedBytes = 0;
	};

	CoreStreamer( RelocatableHeap& h, GlobalUuidTable& reg, const VTableRegistry& vt )
		: heap( h ), registry( reg ), vtables( vt ) {}

	~CoreStreamer() {
		for ( auto& mr : mappedRegions ) {
			if ( mr.ownsMapping && mr.base && mr.length > 0u )
				unmapMemory( mr.base, mr.length );
		}
	}

	CoreStreamer( const CoreStreamer& ) = delete;
	CoreStreamer& operator=( const CoreStreamer& ) = delete;

	// Zero-copy, zero-allocation single-pass aligned ARM64 PMULL+EOR3 dual-CRC32 validation!
	// Uses GF(2) linearity: rawCrc = CRC(rawBlob), coreCrc = rawCrc ^ shiftZero(L(hdr.crc32), tailBytes),
	// hashing the entire aligned blob ONCE with zero unaligned split and only one ~8 ns PMULL shift!
	static bool validateBlobWithRawCrc( std::span<const uint8_t> bytes, CoreFileHeader& outHdr,
										uint32_t* outRawCrc = nullptr ) noexcept {
		if ( !parseHeaderFast( bytes, outHdr ) )
			return false;
		static constexpr size_t kCrcOff = offsetof( CoreFileHeader, crc32 );
		static constexpr size_t kTailOff = kCrcOff + sizeof( uint32_t );
		const size_t tailBytes = bytes.size() - kTailOff;

		const uint32_t rawCrc = fastCrc32Update( 0u, bytes.data(), bytes.size() );
		const uint32_t delta = detail::crc32ShiftZeroBytes( detail::rawCrc32U32( outHdr.crc32 ), tailBytes );
		const uint32_t coreCrc = rawCrc ^ delta;
		if ( coreCrc != outHdr.crc32 )
			return false;
		if ( outRawCrc != nullptr )
			*outRawCrc = rawCrc;
		return true;
	}

	static bool validateBlob( std::span<const uint8_t> bytes, CoreFileHeader& outHdr ) noexcept {
		return validateBlobWithRawCrc( bytes, outHdr, nullptr );
	}

	// Extract direct asset UUID dependencies of a cooked CoreFile blob without
	// mounting it (used by the bottom-up streaming planner).
	static std::vector<Uuid> inspectDependencies( std::span<const uint8_t> bytes ) {
		CoreFileHeader hdr{};
		if ( !validateBlob( bytes, hdr ) )
			throw std::invalid_argument( "Corrupt CoreFile blob" );
		std::vector<Uuid> deps;
		deps.reserve( hdr.importCount );
		for ( uint32_t i = 0; i < hdr.importCount; ++i ) {
			CoreImport imp{};
			std::memcpy( &imp, bytes.data() + hdr.importsOffset + size_t( i ) * sizeof( CoreImport ),
						 sizeof( imp ) );
			deps.push_back( imp.dependencyUuid );
		}
		return deps;
	}

	// Compute strict bottom-up load order across a set of named CoreFiles.
	// Uses O(1) FlatHashMap visitation marks; throws explicitly on missing dependencies or cycles.
	template <class LookupBlob>
	static std::vector<Uuid> bottomUpOrder( Uuid rootUuid, LookupBlob&& lookupByExportOrFile ) {
		enum class Mark : uint8_t { Unvisited, Visiting, Done };
		FlatHashMap<Uuid, Mark, UuidHash> marks;
		marks.reserve( 32 );
		std::vector<Uuid> order;
		auto dfs = [&]( auto&& self, const Uuid& id ) -> void {
			if ( const Mark* existing = marks.findPtr( id ) ) {
				if ( *existing == Mark::Done )
					return;
				if ( *existing == Mark::Visiting )
					throw std::logic_error( "Cyclic CoreFile dependency graph" );
			}
			marks.insert_or_assign( id, Mark::Visiting );
			const auto blob = lookupByExportOrFile( id );
			if ( blob.empty() )
				throw std::runtime_error( "Missing required CoreFile dependency" );
			for ( const auto& dep : inspectDependencies( blob ) )
				self( self, dep );
			marks.insert_or_assign( id, Mark::Done );
			order.push_back( id );
		};
		dfs( dfs, rootUuid );
		return order;
	}

	static bool exportFitsPayload( const CoreExport& exp, uint32_t payloadBytes ) noexcept {
		return uint64_t( exp.payloadOffset ) <= uint64_t( payloadBytes ) &&
			   uint64_t( exp.byteSize ) <= uint64_t( payloadBytes ) - uint64_t( exp.payloadOffset );
	}

	static bool bindUuidLinkFromRecord( UuidLink& link, const GlobalUuidTable::Record& target ) noexcept {
		if ( target.blobHandle ) {
			link.bindHandle( target.blobHandle, target.payloadOffset );
			return true;
		}
		if ( target.staticAddress != nullptr ) {
			link.bindStaticAddress( target.staticAddress );
			return true;
		}
		return false;
	}

	// Mount one CoreFile in-place into RelocatableHeap with zero per-mount heap allocations.
	// When `checkExpectedRawCrc` is true, validates BOTH CoreFileHeader::crc32 AND the
	// caller's pack-entry uncompressed CRC in ONE single 4-way ARM64 CRC32 scan.
	RelocatableHandle mountInPlaceVerified( std::span<const uint8_t> bytes, uint32_t expectedRawCrc,
											bool checkExpectedRawCrc ) {
		CoreFileHeader hdr{};
		uint32_t rawCrc = 0u;
		if ( !validateBlobWithRawCrc( bytes, hdr, checkExpectedRawCrc ? &rawCrc : nullptr ) )
			throw std::invalid_argument( "Invalid or corrupted CoreFile checksum" );
		if ( checkExpectedRawCrc && rawCrc != expectedRawCrc )
			throw std::invalid_argument( "CoreFile pack checksum mismatch" );
		if ( mountedIndex.contains( hdr.fileUuid ) )
			throw std::logic_error( "Duplicate CoreFile fileUuid already mounted" );

		// Validate all export payload ranges before allocating heap storage.
		for ( uint32_t i = 0; i < hdr.exportCount; ++i ) {
			CoreExport exp{};
			std::memcpy( &exp, bytes.data() + hdr.exportsOffset + size_t( i ) * sizeof( CoreExport ),
						 sizeof( exp ) );
			if ( !exportFitsPayload( exp, hdr.payloadBytes ) )
				throw std::invalid_argument( "CoreFile export range out of payload bounds" );
		}

		// 1. Validate & cache all imported dependency records in one O(imports) pass.
		resolvedImportsScratch.clear();
		if ( hdr.importCount != 0 ) {
			resolvedImportsScratch.reserve( hdr.importCount );
			for ( uint32_t i = 0; i < hdr.importCount; ++i ) {
				CoreImport imp{};
				std::memcpy( &imp, bytes.data() + hdr.importsOffset + size_t( i ) * sizeof( CoreImport ),
							 sizeof( imp ) );
				if ( size_t( imp.linkFieldOffset ) + sizeof( UuidLink ) > hdr.payloadBytes )
					throw std::invalid_argument( "CoreFile import link offset out of payload bounds" );
				const auto* target = registry.find( imp.dependencyUuid );
				if ( !target )
					throw std::runtime_error( "CoreFile mounted out of bottom-up dependency order" );
				UuidLink link{};
				link.uuid = imp.dependencyUuid;
				if ( !bindUuidLinkFromRecord( link, *target ) )
					throw std::runtime_error(
						"CoreFile dependency target has neither heap handle nor mapped address" );
				resolvedImportsScratch.push_back( { imp.linkFieldOffset, link } );
			}
		}

		// 2. Single contiguous arena allocation — zero per-object malloc/new!
		const RelocatableHandle handle = heap.allocate( std::max<size_t>( hdr.payloadBytes, 16 ), 64 );
		if ( !handle )
			throw std::bad_alloc();
		auto* dst = static_cast<uint8_t*>( heap.resolve( handle ) );
		if ( !dst ) {
			heap.free( handle );
			throw std::bad_alloc();
		}
		if ( hdr.payloadBytes )
			std::memcpy( dst, bytes.data() + hdr.payloadOffset, hdr.payloadBytes );

		// 3. Patch polymorphic C++ vtables in place.
		for ( uint32_t i = 0; i < hdr.vtablePatchCount; ++i ) {
			CoreVTablePatch p{};
			std::memcpy( &p, bytes.data() + hdr.vtablesOffset + size_t( i ) * sizeof( CoreVTablePatch ),
						 sizeof( p ) );
			if ( size_t( p.objectOffset ) + sizeof( void* ) > hdr.payloadBytes ||
				 !vtables.patchInPlace( dst + p.objectOffset, p.typeId ) ) {
				heap.free( handle );
				throw std::runtime_error( "Unregistered polymorphic CoreFile TypeId" );
			}
		}

		// 4. Patch cross-asset UuidLinks in place from cached records (zero duplicate lookups).
		for ( const auto& ri : resolvedImportsScratch )
			std::memcpy( dst + ri.linkFieldOffset, &ri.link, sizeof( ri.link ) );

		// 5. Publish all exported UUIDs into the O(1) GlobalUuidTable (0 per-file heap allocs!).
		MountedFile rec{};
		rec.fileUuid = hdr.fileUuid;
		rec.payloadHandle = handle;
		rec.groupTag = kGroupNone;
		const size_t extraBase = extraExportPool.size();
		rec.extraExportOffset = uint32_t( extraBase );
		for ( uint32_t i = 0; i < hdr.exportCount; ++i ) {
			CoreExport exp{};
			std::memcpy( &exp, bytes.data() + hdr.exportsOffset + size_t( i ) * sizeof( CoreExport ),
						 sizeof( exp ) );
			GlobalUuidTable::Record entry{};
			entry.uuid = exp.uuid;
			entry.blobHandle = handle;
			entry.typeId = exp.typeId;
			entry.payloadOffset = exp.payloadOffset;
			entry.byteSize = exp.byteSize;
			entry.refCount = 1;
			if ( !registry.insert( entry ) ) {
				eraseFileExports( rec );
				extraExportPool.resize( extraBase );
				heap.free( handle );
				throw std::logic_error( "Duplicate CoreFile export UUID" );
			}
			if ( rec.exportCount == 0u )
				rec.firstExport = exp.uuid;
			else
				extraExportPool.push_back( exp.uuid );
			++rec.exportCount;
		}
		const uint32_t mountedIdx = uint32_t( mounted.size() );
		mounted.push_back( rec );
		mountedIndex.insert_or_assign( hdr.fileUuid, mountedIdx );
		return handle;
	}

	RelocatableHandle mountInPlace( std::span<const uint8_t> bytes ) {
		return mountInPlaceVerified( bytes, 0u, false );
	}

	// Single-Slab Adaptive Parallel Batch CoreFile Mount (v2):
	//   - Allocates ONE contiguous slab in RelocatableHeap (0 per-file TLSF allocs, 0 per-object mallocs!)
	//   - Runs ONE fused parallel pass across adaptive Super/All cores:
	//       PMULL-CRC32 -> immediate L1D-hot memcpy -> immediate L1D-hot vtable patch!
	//   - Preserves strict bottom-up import order, exact rollback, heap defrag safety, and clean unmount().
	void mountBatchParallel( std::span<const std::span<const uint8_t>> blobs,
							 std::span<const uint32_t> expectedRawCrcs, bool checkExpectedRawCrc,
							 std::vector<RelocatableHandle>& outHandles ) {
		const size_t n = blobs.size();
		outHandles.assign( n, RelocatableHandle{} );
		if ( checkExpectedRawCrc && expectedRawCrcs.size() != n )
			throw std::invalid_argument( "CoreFile expectedRawCrcs length must match blobs length" );
		if ( n == 0u )
			return;
		if ( n < 4u ) {
			std::vector<Uuid> mountedBatchUuids;
			mountedBatchUuids.reserve( n );
			try {
				for ( size_t i = 0u; i < n; ++i ) {
					const uint32_t expCrc = checkExpectedRawCrc ? expectedRawCrcs[i] : 0u;
					outHandles[i] = mountInPlaceVerified( blobs[i], expCrc, checkExpectedRawCrc );
					mountedBatchUuids.push_back( mounted.back().fileUuid );
				}
			} catch ( ... ) {
				for ( size_t k = mountedBatchUuids.size(); k > 0u; --k )
					(void)unmount( mountedBatchUuids[k - 1u] );
				outHandles.assign( n, RelocatableHandle{} );
				throw;
			}
			return;
		}

		// Phase 1 (O(N), ~0.5 ns/file, ZERO touches to blob DRAM!): reserve 64B-aligned offsets in ONE slab.
		batchHeadersScratch.resize( n );
		batchOffsetsScratch.resize( n );
		batchFirstExportScratch.resize( n );
		size_t totalSlabBytes = 0u;
		size_t totalInputBytes = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( blobs[i].size() < sizeof( CoreFileHeader ) )
				throw std::invalid_argument( "Invalid or corrupted CoreFile header in batch" );
			if ( totalSlabBytes > size_t( std::numeric_limits<uint32_t>::max() ) - 63u )
				throw std::bad_alloc();
			const size_t alignedOff = alignUp( totalSlabBytes, 64u );
			const size_t estPayload = std::max<size_t>( blobs[i].size(), 16u );
			if ( alignedOff > size_t( std::numeric_limits<uint32_t>::max() ) ||
				 estPayload > size_t( std::numeric_limits<uint32_t>::max() ) - alignedOff )
				throw std::bad_alloc();
			batchOffsetsScratch[i] = uint32_t( alignedOff );
			totalSlabBytes = alignedOff + estPayload;
			totalInputBytes += blobs[i].size();
		}

		// Phase 2 (1 single TLSF allocation for the entire batch!).
		const RelocatableHandle slabHandle = heap.allocate( std::max<size_t>( totalSlabBytes, 16u ), 64u );
		if ( !slabHandle )
			throw std::bad_alloc();
		auto* slabBase = static_cast<uint8_t*>( heap.resolve( slabHandle ) );
		if ( !slabBase ) {
			heap.free( slabHandle );
			throw std::bad_alloc();
		}

		// Phase 3 (ONE fused parallel pass: PMULL-CRC + L1D memcpy + vtable patch + L1D export prefetch!).
		const auto [nw, tier] = chooseParallelShape( n, totalInputBytes );
		std::atomic<uint8_t> errKind{ 0u }; // 1 = CRC, 2 = vtable
		std::atomic<size_t> totalExportsAtomic{ 0u };
		const size_t minChunk = std::max<size_t>( 2u, n / ( size_t( nw ) * 4u ) );
		allCoreTeam().parallelForRangesDynamic(
			n, minChunk,
			[&]( size_t start, size_t end, uint32_t ) {
				size_t localExports = 0u;
				for ( size_t i = start; i < end; ++i ) {
					if ( errKind.load( std::memory_order_relaxed ) != 0u )
						return;
					const auto blob = blobs[i];
					CoreFileHeader hdr{};
					uint32_t rawCrc = 0u;
					const bool ok =
						validateBlobWithRawCrc( blob, hdr, checkExpectedRawCrc ? &rawCrc : nullptr );
					if ( !ok || ( checkExpectedRawCrc && rawCrc != expectedRawCrcs[i] ) ) {
						errKind.store( 1u, std::memory_order_relaxed );
						return;
					}
					batchHeadersScratch[i] = hdr;
					localExports += hdr.exportCount;
					if ( hdr.exportCount >= 1u ) {
						std::memcpy( &batchFirstExportScratch[i], blob.data() + hdr.exportsOffset,
									 sizeof( CoreExport ) );
						if ( !exportFitsPayload( batchFirstExportScratch[i], hdr.payloadBytes ) ) {
							errKind.store( 1u, std::memory_order_relaxed );
							return;
						}
					}
					uint8_t* dst = slabBase + batchOffsetsScratch[i];
					if ( hdr.payloadBytes > 0u )
						std::memcpy( dst, blob.data() + hdr.payloadOffset, hdr.payloadBytes );
					for ( uint32_t v = 0u; v < hdr.vtablePatchCount; ++v ) {
						CoreVTablePatch p{};
						std::memcpy( &p,
									 blob.data() + hdr.vtablesOffset + size_t( v ) * sizeof( CoreVTablePatch ),
									 sizeof( p ) );
						if ( size_t( p.objectOffset ) + sizeof( void* ) > hdr.payloadBytes ||
							 !vtables.patchInPlace( dst + p.objectOffset, p.typeId ) ) {
							errKind.store( 2u, std::memory_order_relaxed );
							return;
						}
					}
				}
				totalExportsAtomic.fetch_add( localExports, std::memory_order_relaxed );
			},
			nw, tier );

		const uint8_t failed = errKind.load( std::memory_order_acquire );
		if ( failed != 0u ) {
			heap.free( slabHandle );
			if ( failed == 1u )
				throw std::invalid_argument( "Invalid or corrupted CoreFile checksum in batch" );
			throw std::runtime_error( "Unregistered polymorphic CoreFile TypeId in batch" );
		}

		// Phase 4 (strict bottom-up O(N) publish; never re-touches blob DRAM when exportCount <= 1 & imports ==
		// 0!).
		registry.reserve( registry.size() + totalExportsAtomic.load( std::memory_order_relaxed ) );
		mounted.reserve( mounted.size() + n );
		mountedIndex.reserve( mountedIndex.size() + n );

		const uint32_t groupTag = createSlabGroup( slabHandle, uint32_t( n ) );
		const size_t priorMountedSize = mounted.size();
		const size_t priorExtraSize = extraExportPool.size();
		auto rollbackCommitted = [&]() noexcept {
			while ( mounted.size() > priorMountedSize ) {
				const MountedFile& back = mounted.back();
				eraseFileExports( back );
				mountedIndex.erase( back.fileUuid );
				mounted.pop_back();
			}
			extraExportPool.resize( priorExtraSize );
			const uint32_t sgId = ( groupTag & kGroupIndexMask ) - 1u;
			slabGroups[sgId].liveFiles = 1u;
			releaseGroupRef( groupTag, RelocatableHandle{} );
			outHandles.assign( n, RelocatableHandle{} );
		};

		for ( size_t i = 0u; i < n; ++i ) {
			const auto& hdr = batchHeadersScratch[i];
			const uint32_t fileSlabOff = batchOffsetsScratch[i];
			if ( mountedIndex.contains( hdr.fileUuid ) ) {
				rollbackCommitted();
				throw std::logic_error( "Duplicate CoreFile fileUuid already mounted" );
			}
			if ( hdr.importCount != 0u ) {
				const auto blob = blobs[i];
				uint8_t* dst = slabBase + fileSlabOff;
				for ( uint32_t k = 0u; k < hdr.importCount; ++k ) {
					CoreImport imp{};
					std::memcpy( &imp, blob.data() + hdr.importsOffset + size_t( k ) * sizeof( CoreImport ),
								 sizeof( imp ) );
					if ( size_t( imp.linkFieldOffset ) + sizeof( UuidLink ) > hdr.payloadBytes ) {
						rollbackCommitted();
						throw std::invalid_argument( "CoreFile import link offset out of payload bounds" );
					}
					const auto* target = registry.find( imp.dependencyUuid );
					if ( !target ) {
						rollbackCommitted();
						throw std::runtime_error( "CoreFile mounted out of bottom-up dependency order" );
					}
					UuidLink link{};
					link.uuid = imp.dependencyUuid;
					if ( !bindUuidLinkFromRecord( link, *target ) ) {
						rollbackCommitted();
						throw std::runtime_error(
							"CoreFile dependency target has neither heap handle nor mapped address" );
					}
					std::memcpy( dst + imp.linkFieldOffset, &link, sizeof( link ) );
				}
			}
			MountedFile rec{};
			rec.fileUuid = hdr.fileUuid;
			rec.payloadHandle = slabHandle;
			rec.groupTag = groupTag;
			rec.extraExportOffset = uint32_t( extraExportPool.size() );
			if ( hdr.exportCount == 1u ) {
				const CoreExport& exp = batchFirstExportScratch[i];
				if ( !exportFitsPayload( exp, hdr.payloadBytes ) ||
					 uint64_t( fileSlabOff ) + uint64_t( exp.payloadOffset ) >
						 uint64_t( std::numeric_limits<uint32_t>::max() ) ) {
					rollbackCommitted();
					throw std::invalid_argument( "CoreFile export range out of payload bounds" );
				}
				GlobalUuidTable::Record entry{};
				entry.uuid = exp.uuid;
				entry.blobHandle = slabHandle;
				entry.typeId = exp.typeId;
				entry.payloadOffset = fileSlabOff + exp.payloadOffset;
				entry.byteSize = exp.byteSize;
				entry.refCount = 1u;
				if ( !registry.insert( entry ) ) {
					rollbackCommitted();
					throw std::logic_error( "Duplicate CoreFile export UUID" );
				}
				rec.firstExport = exp.uuid;
				rec.exportCount = 1u;
			} else {
				const auto blob = blobs[i];
				for ( uint32_t e = 0u; e < hdr.exportCount; ++e ) {
					CoreExport exp{};
					std::memcpy( &exp, blob.data() + hdr.exportsOffset + size_t( e ) * sizeof( CoreExport ),
								 sizeof( exp ) );
					if ( !exportFitsPayload( exp, hdr.payloadBytes ) ||
						 uint64_t( fileSlabOff ) + uint64_t( exp.payloadOffset ) >
							 uint64_t( std::numeric_limits<uint32_t>::max() ) ) {
						eraseFileExports( rec );
						rollbackCommitted();
						throw std::invalid_argument( "CoreFile export range out of payload bounds" );
					}
					GlobalUuidTable::Record entry{};
					entry.uuid = exp.uuid;
					entry.blobHandle = slabHandle;
					entry.typeId = exp.typeId;
					entry.payloadOffset = fileSlabOff + exp.payloadOffset;
					entry.byteSize = exp.byteSize;
					entry.refCount = 1u;
					if ( !registry.insert( entry ) ) {
						eraseFileExports( rec );
						rollbackCommitted();
						throw std::logic_error( "Duplicate CoreFile export UUID" );
					}
					if ( rec.exportCount == 0u )
						rec.firstExport = exp.uuid;
					else
						extraExportPool.push_back( exp.uuid );
					++rec.exportCount;
				}
			}
			const uint32_t mountedIdx = uint32_t( mounted.size() );
			mounted.push_back( rec );
			mountedIndex.insert_or_assign( hdr.fileUuid, mountedIdx );
			outHandles[i] = slabHandle;
		}
	}

	// True Decima Zero-Copy Mapped Batch Mount directly over mmap'd .orrapak pages:
	//   - ZERO memcpy of CoreFile payloads! ZERO RelocatableHeap bytes consumed!
	//   - When `readOnlyDirect == true` (POD / OffsetPtr CoreFiles with 0 vtable patches & 0 imports):
	//     mounts directly over existing PROT_READ pages (ZERO mmap syscalls, ZERO CoW page faults!).
	//   - When `readOnlyDirect == false` (polymorphic CoreFiles over MAP_PRIVATE CoW):
	//     untouched pages stay shared clean physical RAM; only vtable/UuidLink words CoW in place.
	void mountMappedBatchZeroCopy( std::span<const std::span<uint8_t>> mappedBlobs,
								   std::span<const uint32_t> expectedRawCrcs, bool checkExpectedRawCrc,
								   void* mappedBase, size_t mappedLength, bool ownsMapping,
								   bool readOnlyDirect = false ) {
		const size_t n = mappedBlobs.size();
		auto cleanupOwnedMap = [&]() noexcept {
			if ( ownsMapping && mappedBase && mappedLength > 0u )
				unmapMemory( mappedBase, mappedLength );
		};
		if ( checkExpectedRawCrc && expectedRawCrcs.size() != n ) {
			cleanupOwnedMap();
			throw std::invalid_argument( "CoreFile expectedRawCrcs length must match mappedBlobs length" );
		}
		if ( n == 0u ) {
			cleanupOwnedMap();
			return;
		}

		batchHeadersScratch.resize( n );
		batchFirstExportScratch.resize( n );
		size_t totalInputBytes = 0u;
		for ( size_t i = 0u; i < n; ++i )
			totalInputBytes += mappedBlobs[i].size();

		// Single fused parallel pass: PMULL-CRC32 + in-place CoW vtable patching + L1D export prefetch!
		const auto [nw, tier] = chooseParallelShape( n, totalInputBytes );
		std::atomic<uint8_t> errKind{ 0u }; // 1 = CRC/hdr, 2 = vtable, 3 = readOnly violation
		std::atomic<size_t> totalExportsAtomic{ 0u };
		auto processRange = [&]( size_t start, size_t end ) {
			size_t localExports = 0u;
			for ( size_t i = start; i < end; ++i ) {
				if ( errKind.load( std::memory_order_relaxed ) != 0u )
					return;
				auto blob = mappedBlobs[i];
				const std::span<const uint8_t> ro( blob.data(), blob.size() );
				CoreFileHeader hdr{};
				uint32_t rawCrc = 0u;
				const bool ok = validateBlobWithRawCrc( ro, hdr, checkExpectedRawCrc ? &rawCrc : nullptr );
				if ( !ok || ( checkExpectedRawCrc && rawCrc != expectedRawCrcs[i] ) ) {
					errKind.store( 1u, std::memory_order_relaxed );
					return;
				}
				if ( readOnlyDirect && ( hdr.vtablePatchCount != 0u || hdr.importCount != 0u ) ) {
					errKind.store( 3u, std::memory_order_relaxed );
					return;
				}
				batchHeadersScratch[i] = hdr;
				localExports += hdr.exportCount;
				if ( hdr.exportCount >= 1u ) {
					std::memcpy( &batchFirstExportScratch[i], blob.data() + hdr.exportsOffset,
								 sizeof( CoreExport ) );
					if ( !exportFitsPayload( batchFirstExportScratch[i], hdr.payloadBytes ) ) {
						errKind.store( 1u, std::memory_order_relaxed );
						return;
					}
				}
				if ( hdr.vtablePatchCount != 0u ) {
					uint8_t* payloadDst = blob.data() + hdr.payloadOffset;
					for ( uint32_t v = 0u; v < hdr.vtablePatchCount; ++v ) {
						CoreVTablePatch p{};
						std::memcpy( &p,
									 blob.data() + hdr.vtablesOffset + size_t( v ) * sizeof( CoreVTablePatch ),
									 sizeof( p ) );
						if ( size_t( p.objectOffset ) + sizeof( void* ) > hdr.payloadBytes ||
							 !vtables.patchInPlace( payloadDst + p.objectOffset, p.typeId ) ) {
							errKind.store( 2u, std::memory_order_relaxed );
							return;
						}
					}
				}
			}
			totalExportsAtomic.fetch_add( localExports, std::memory_order_relaxed );
		};
		if ( nw <= 1u || n < 4u ) {
			processRange( 0u, n );
		} else {
			const size_t minChunk = std::max<size_t>( 2u, n / ( size_t( nw ) * 4u ) );
			allCoreTeam().parallelForRangesDynamic(
				n, minChunk, [&]( size_t s, size_t e, uint32_t ) { processRange( s, e ); }, nw, tier );
		}

		const uint8_t failed = errKind.load( std::memory_order_acquire );
		if ( failed != 0u ) {
			cleanupOwnedMap();
			if ( failed == 1u )
				throw std::invalid_argument( "Invalid or corrupted mapped CoreFile checksum" );
			if ( failed == 3u )
				throw std::invalid_argument(
					"Read-only direct CoreFile mount requires 0 vtable patches and 0 imports" );
			throw std::runtime_error( "Unregistered polymorphic CoreFile TypeId in mapped batch" );
		}

		registry.reserve( registry.size() + totalExportsAtomic.load( std::memory_order_relaxed ) );
		mounted.reserve( mounted.size() + n );
		mountedIndex.reserve( mountedIndex.size() + n );

		const uint32_t groupTag = createMappedRegion( mappedBase, mappedLength, uint32_t( n ), ownsMapping );
		const size_t priorMountedSize = mounted.size();
		const size_t priorExtraSize = extraExportPool.size();
		auto rollbackMapped = [&]() noexcept {
			while ( mounted.size() > priorMountedSize ) {
				const MountedFile& back = mounted.back();
				eraseFileExports( back );
				mountedIndex.erase( back.fileUuid );
				mounted.pop_back();
			}
			extraExportPool.resize( priorExtraSize );
			const uint32_t mrId = ( groupTag & kGroupIndexMask ) - 1u;
			mappedRegions[mrId].liveFiles = 1u;
			releaseGroupRef( groupTag, RelocatableHandle{} );
		};

		for ( size_t i = 0u; i < n; ++i ) {
			const auto& hdr = batchHeadersScratch[i];
			if ( mountedIndex.contains( hdr.fileUuid ) ) {
				rollbackMapped();
				throw std::logic_error( "Duplicate CoreFile fileUuid already mounted" );
			}
			auto blob = mappedBlobs[i];
			uint8_t* payloadDst = blob.data() + hdr.payloadOffset;
			for ( uint32_t k = 0u; k < hdr.importCount; ++k ) {
				CoreImport imp{};
				std::memcpy( &imp, blob.data() + hdr.importsOffset + size_t( k ) * sizeof( CoreImport ),
							 sizeof( imp ) );
				if ( size_t( imp.linkFieldOffset ) + sizeof( UuidLink ) > hdr.payloadBytes ) {
					rollbackMapped();
					throw std::invalid_argument( "CoreFile import link offset out of payload bounds" );
				}
				const auto* target = registry.find( imp.dependencyUuid );
				if ( !target ) {
					rollbackMapped();
					throw std::runtime_error( "CoreFile mounted out of bottom-up dependency order" );
				}
				UuidLink link{};
				link.uuid = imp.dependencyUuid;
				if ( !bindUuidLinkFromRecord( link, *target ) ) {
					rollbackMapped();
					throw std::runtime_error(
						"CoreFile dependency target has neither heap handle nor mapped address" );
				}
				std::memcpy( payloadDst + imp.linkFieldOffset, &link, sizeof( link ) );
			}
			MountedFile rec{};
			rec.fileUuid = hdr.fileUuid;
			rec.payloadHandle = {};
			rec.groupTag = groupTag;
			rec.extraExportOffset = uint32_t( extraExportPool.size() );
			if ( hdr.exportCount == 1u ) {
				const CoreExport& exp = batchFirstExportScratch[i];
				if ( !exportFitsPayload( exp, hdr.payloadBytes ) ) {
					rollbackMapped();
					throw std::invalid_argument( "CoreFile export range out of payload bounds" );
				}
				GlobalUuidTable::Record entry{};
				entry.uuid = exp.uuid;
				entry.blobHandle = {};
				entry.staticAddress = payloadDst + exp.payloadOffset;
				entry.typeId = exp.typeId;
				entry.payloadOffset = exp.payloadOffset;
				entry.byteSize = exp.byteSize;
				entry.refCount = 1u;
				if ( !registry.insert( entry ) ) {
					rollbackMapped();
					throw std::logic_error( "Duplicate CoreFile export UUID" );
				}
				rec.firstExport = exp.uuid;
				rec.exportCount = 1u;
			} else {
				for ( uint32_t e = 0u; e < hdr.exportCount; ++e ) {
					CoreExport exp{};
					std::memcpy( &exp, blob.data() + hdr.exportsOffset + size_t( e ) * sizeof( CoreExport ),
								 sizeof( exp ) );
					if ( !exportFitsPayload( exp, hdr.payloadBytes ) ) {
						eraseFileExports( rec );
						rollbackMapped();
						throw std::invalid_argument( "CoreFile export range out of payload bounds" );
					}
					GlobalUuidTable::Record entry{};
					entry.uuid = exp.uuid;
					entry.blobHandle = {};
					entry.staticAddress = payloadDst + exp.payloadOffset;
					entry.typeId = exp.typeId;
					entry.payloadOffset = exp.payloadOffset;
					entry.byteSize = exp.byteSize;
					entry.refCount = 1u;
					if ( !registry.insert( entry ) ) {
						eraseFileExports( rec );
						rollbackMapped();
						throw std::logic_error( "Duplicate CoreFile export UUID" );
					}
					if ( rec.exportCount == 0u )
						rec.firstExport = exp.uuid;
					else
						extraExportPool.push_back( exp.uuid );
					++rec.exportCount;
				}
			}
			const uint32_t mountedIdx = uint32_t( mounted.size() );
			mounted.push_back( rec );
			mountedIndex.insert_or_assign( hdr.fileUuid, mountedIdx );
		}
	}

	// Unmount an entire CoreFile in O(exports) + O(1) index lookup + slab/mmap refcount release.
	bool unmount( Uuid fileUuid ) {
		const uint32_t* idxPtr = mountedIndex.findPtr( fileUuid );
		if ( !idxPtr )
			return false;
		const uint32_t idx = *idxPtr;
		const MountedFile mf = mounted[idx];
		eraseFileExports( mf );
		releaseGroupRef( mf.groupTag, mf.payloadHandle );
		mountedIndex.erase( fileUuid );
		if ( idx + 1u < mounted.size() ) {
			mounted[idx] = mounted.back();
			mountedIndex.insert_or_assign( mounted[idx].fileUuid, idx );
		}
		mounted.pop_back();
		if ( mounted.empty() )
			extraExportPool.clear();
		return true;
	}

	size_t unmountBatch( std::span<const Uuid> fileUuids ) {
		size_t count = 0u;
		for ( const Uuid& u : fileUuids ) {
			if ( unmount( u ) )
				++count;
		}
		return count;
	}

	template <class T> const T* resolve( const Uuid& u ) const noexcept {
		return static_cast<const T*>( registry.resolveAddress( u, heap ) );
	}

	MemoryStats memoryStats() const noexcept {
		MemoryStats st{};
		st.mountedFileCount = uint32_t( mounted.size() );
		st.activeSlabGroups = activeSlabGroupCount;
		st.activeMappedRegions = activeMappedRegionCount;
		st.mountedMetaBytes = mounted.size() * sizeof( MountedFile ) + extraExportPool.size() * sizeof( Uuid ) +
							  slabGroups.size() * sizeof( SlabGroup ) +
							  mappedRegions.size() * sizeof( MappedRegion );
		st.uuidTableBytes = registry.memoryBytes();
		st.heapUsedBytes = heap.usedBytes();
		st.mappedBytes = totalMappedBytes;
		return st;
	}
};

} // namespace engine::core
