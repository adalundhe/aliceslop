#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#if defined( __ARM_NEON ) && defined( __ARM_FEATURE_SHA2 )
#include <arm_neon.h>
#define ORRA_HAS_ARM64_SHA256 1
#else
#define ORRA_HAS_ARM64_SHA256 0
#endif

namespace engine::persistence::frontier {
using Sha256Digest = std::array<uint8_t, 32>;

// FIPS 180-4 SHA-256 for authenticated saves and asset fingerprints.
class Sha256 {
	static constexpr std::array<uint32_t, 64> kRoundK = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};

	std::array<uint32_t, 8> state_{};
	std::array<uint8_t, 64> block_{};
	uint64_t totalBytes_ = 0u;
	size_t blockFill_ = 0u;
	bool useHw_ = true;

	static constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
		return ( x >> n ) | ( x << ( 32u - n ) );
	}

	static uint32_t loadBe32( const uint8_t* p ) noexcept {
		return ( uint32_t( p[0] ) << 24u ) | ( uint32_t( p[1] ) << 16u ) | ( uint32_t( p[2] ) << 8u ) |
			   uint32_t( p[3] );
	}

	static void storeBe32( uint8_t* dst, uint32_t v ) noexcept {
		dst[0] = uint8_t( ( v >> 24u ) & 0xFFu );
		dst[1] = uint8_t( ( v >> 16u ) & 0xFFu );
		dst[2] = uint8_t( ( v >> 8u ) & 0xFFu );
		dst[3] = uint8_t( v & 0xFFu );
	}

	static void compressBlockPortable( std::array<uint32_t, 8>& st, const uint8_t* blk ) noexcept {
		uint32_t w[64];
		for ( uint32_t i = 0u; i < 16u; ++i )
			w[i] = loadBe32( blk + i * 4u );
		for ( uint32_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}

		uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
		uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
		for ( uint32_t i = 0u; i < 64u; ++i ) {
			const uint32_t s1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = h + s1 + ch + kRoundK[i] + w[i];
			const uint32_t s0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = s0 + maj;
			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		st[0] += a;
		st[1] += b;
		st[2] += c;
		st[3] += d;
		st[4] += e;
		st[5] += f;
		st[6] += g;
		st[7] += h;
	}

#if ORRA_HAS_ARM64_SHA256
	static void compressBlocksArm64( std::array<uint32_t, 8>& st, const uint8_t* ptr,
									 size_t blockCount ) noexcept {
		uint32x4_t abcd = vld1q_u32( st.data() );
		uint32x4_t efgh = vld1q_u32( st.data() + 4u );

		auto quadRound = [&]( uint32x4_t msg, uint32_t kOffset ) noexcept {
			const uint32x4_t wk = vaddq_u32( msg, vld1q_u32( kRoundK.data() + kOffset ) );
			const uint32x4_t tmp = abcd;
			abcd = vsha256hq_u32( abcd, efgh, wk );
			efgh = vsha256h2q_u32( efgh, tmp, wk );
		};

		for ( size_t blk = 0u; blk < blockCount; ++blk ) {
			const uint32x4_t initAbcd = abcd;
			const uint32x4_t initEfgh = efgh;

			uint32x4_t m0 = vreinterpretq_u32_u8( vrev32q_u8( vld1q_u8( ptr ) ) );
			uint32x4_t m1 = vreinterpretq_u32_u8( vrev32q_u8( vld1q_u8( ptr + 16u ) ) );
			uint32x4_t m2 = vreinterpretq_u32_u8( vrev32q_u8( vld1q_u8( ptr + 32u ) ) );
			uint32x4_t m3 = vreinterpretq_u32_u8( vrev32q_u8( vld1q_u8( ptr + 48u ) ) );
			ptr += 64u;

			quadRound( m0, 0u );
			m0 = vsha256su1q_u32( vsha256su0q_u32( m0, m1 ), m2, m3 );
			quadRound( m1, 4u );
			m1 = vsha256su1q_u32( vsha256su0q_u32( m1, m2 ), m3, m0 );
			quadRound( m2, 8u );
			m2 = vsha256su1q_u32( vsha256su0q_u32( m2, m3 ), m0, m1 );
			quadRound( m3, 12u );
			m3 = vsha256su1q_u32( vsha256su0q_u32( m3, m0 ), m1, m2 );

			quadRound( m0, 16u );
			m0 = vsha256su1q_u32( vsha256su0q_u32( m0, m1 ), m2, m3 );
			quadRound( m1, 20u );
			m1 = vsha256su1q_u32( vsha256su0q_u32( m1, m2 ), m3, m0 );
			quadRound( m2, 24u );
			m2 = vsha256su1q_u32( vsha256su0q_u32( m2, m3 ), m0, m1 );
			quadRound( m3, 28u );
			m3 = vsha256su1q_u32( vsha256su0q_u32( m3, m0 ), m1, m2 );

			quadRound( m0, 32u );
			m0 = vsha256su1q_u32( vsha256su0q_u32( m0, m1 ), m2, m3 );
			quadRound( m1, 36u );
			m1 = vsha256su1q_u32( vsha256su0q_u32( m1, m2 ), m3, m0 );
			quadRound( m2, 40u );
			m2 = vsha256su1q_u32( vsha256su0q_u32( m2, m3 ), m0, m1 );
			quadRound( m3, 44u );
			m3 = vsha256su1q_u32( vsha256su0q_u32( m3, m0 ), m1, m2 );

			quadRound( m0, 48u );
			quadRound( m1, 52u );
			quadRound( m2, 56u );
			quadRound( m3, 60u );

			abcd = vaddq_u32( abcd, initAbcd );
			efgh = vaddq_u32( efgh, initEfgh );
		}

		vst1q_u32( st.data(), abcd );
		vst1q_u32( st.data() + 4u, efgh );
	}
#endif

	void compressBlocks( const uint8_t* ptr, size_t blockCount ) noexcept {
#if ORRA_HAS_ARM64_SHA256
		if ( useHw_ ) {
			compressBlocksArm64( state_, ptr, blockCount );
			return;
		}
#endif
		for ( size_t i = 0u; i < blockCount; ++i )
			compressBlockPortable( state_, ptr + i * 64u );
	}

public:
	explicit Sha256( bool enableHardware = true ) noexcept : useHw_( enableHardware ) { reset(); }

	static constexpr bool hardwareAvailable() noexcept { return ORRA_HAS_ARM64_SHA256 != 0; }

	void reset() noexcept {
		state_ = { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
				   0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
		totalBytes_ = 0u;
		blockFill_ = 0u;
	}

	void update( const void* data, size_t len ) noexcept {
		if ( !data || len == 0u )
			return;
		const auto* p = static_cast<const uint8_t*>( data );
		totalBytes_ += uint64_t( len );

		if ( blockFill_ > 0u ) {
			const size_t take = std::min( size_t( 64u ) - blockFill_, len );
			std::memcpy( block_.data() + blockFill_, p, take );
			blockFill_ += take;
			p += take;
			len -= take;
			if ( blockFill_ == 64u ) {
				compressBlocks( block_.data(), 1u );
				blockFill_ = 0u;
			}
		}

		if ( len >= 64u ) {
			const size_t blocks = len >> 6u;
			compressBlocks( p, blocks );
			p += blocks * 64u;
			len &= 63u;
		}

		if ( len > 0u ) {
			std::memcpy( block_.data(), p, len );
			blockFill_ = len;
		}
	}

	void update( std::span<const uint8_t> bytes ) noexcept { update( bytes.data(), bytes.size() ); }

	[[nodiscard]] Sha256Digest finalize() noexcept {
		const uint64_t totalBits = totalBytes_ * 8ull;
		block_[blockFill_++] = 0x80u;
		if ( blockFill_ > 56u ) {
			std::memset( block_.data() + blockFill_, 0, 64u - blockFill_ );
			compressBlocks( block_.data(), 1u );
			blockFill_ = 0u;
		}
		std::memset( block_.data() + blockFill_, 0, 56u - blockFill_ );
		for ( uint32_t i = 0u; i < 8u; ++i )
			block_[56u + i] = uint8_t( ( totalBits >> ( ( 7u - i ) * 8u ) ) & 0xFFu );
		compressBlocks( block_.data(), 1u );

		Sha256Digest out{};
		for ( uint32_t i = 0u; i < 8u; ++i )
			storeBe32( out.data() + i * 4u, state_[i] );
		return out;
	}

	[[nodiscard]] static Sha256Digest hash( std::span<const uint8_t> data,
											bool enableHardware = true ) noexcept {
		Sha256 ctx( enableHardware );
		ctx.update( data );
		return ctx.finalize();
	}
};
} // namespace engine::persistence::frontier
