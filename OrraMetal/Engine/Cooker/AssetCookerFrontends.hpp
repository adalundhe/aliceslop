#pragma once

#include "Engine/Cooker/AssetCookerFrontends.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <zlib.h>

#if defined( __APPLE__ )
#include <CommonCrypto/CommonDigest.h>
#include <xlocale.h>
#endif

namespace engine::cooker {

namespace cooker_detail {

// ============================================================================
// Pure C++20 RFC 3174 SHA-1 (for RFC 4122 UUIDv5 without deprecated CC_SHA1)
// ============================================================================

inline constexpr uint32_t rotl32( uint32_t v, uint32_t bits ) noexcept {
	return ( v << bits ) | ( v >> ( 32u - bits ) );
}

inline uint32_t loadBe32( const uint8_t* p ) noexcept {
	return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
		   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
}

inline void storeBe32( uint8_t* p, uint32_t v ) noexcept {
	p[0] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
	p[1] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	p[2] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	p[3] = static_cast<uint8_t>( v & 0xFFu );
}

inline uint32_t loadLe32( const uint8_t* p ) noexcept {
	uint32_t v = 0u;
	std::memcpy( &v, p, sizeof( v ) );
	return v;
}

inline std::array<uint8_t, 20> sha1Bytes( std::span<const uint8_t> data ) noexcept {
	uint32_t h0 = 0x67452301u;
	uint32_t h1 = 0xEFCDAB89u;
	uint32_t h2 = 0x98BADCFEu;
	uint32_t h3 = 0x10325476u;
	uint32_t h4 = 0xC3D2E1F0u;

	auto processBlock = [&]( const uint8_t block[64] ) noexcept {
		uint32_t w[80]{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = loadBe32( block + i * 4u );
		}
		for ( size_t i = 16u; i < 80u; ++i ) {
			w[i] = rotl32( w[i - 3u] ^ w[i - 8u] ^ w[i - 14u] ^ w[i - 16u], 1u );
		}
		uint32_t a = h0;
		uint32_t b = h1;
		uint32_t c = h2;
		uint32_t d = h3;
		uint32_t e = h4;
		for ( size_t i = 0u; i < 80u; ++i ) {
			uint32_t f = 0u;
			uint32_t k = 0u;
			if ( i < 20u ) {
				f = ( b & c ) | ( ( ~b ) & d );
				k = 0x5A827999u;
			} else if ( i < 40u ) {
				f = b ^ c ^ d;
				k = 0x6ED9EBA1u;
			} else if ( i < 60u ) {
				f = ( b & c ) | ( b & d ) | ( c & d );
				k = 0x8F1BBCDCu;
			} else {
				f = b ^ c ^ d;
				k = 0xCA62C1D6u;
			}
			const uint32_t temp = rotl32( a, 5u ) + f + e + k + w[i];
			e = d;
			d = c;
			c = rotl32( b, 30u );
			b = a;
			a = temp;
		}
		h0 += a;
		h1 += b;
		h2 += c;
		h3 += d;
		h4 += e;
	};

	size_t offset = 0u;
	while ( offset + 64u <= data.size() ) {
		processBlock( data.data() + offset );
		offset += 64u;
	}

	uint8_t tail[128]{};
	const size_t rem = data.size() - offset;
	if ( rem > 0u ) {
		std::memcpy( tail, data.data() + offset, rem );
	}
	tail[rem] = 0x80u;
	const size_t padBlocks = ( rem + 9u <= 64u ) ? 1u : 2u;
	const uint64_t bitLen = static_cast<uint64_t>( data.size() ) * 8ull;
	const size_t lenOff = padBlocks * 64u - 8u;
	for ( size_t i = 0u; i < 8u; ++i ) {
		tail[lenOff + i] = static_cast<uint8_t>( ( bitLen >> ( ( 7u - i ) * 8u ) ) & 0xFFu );
	}
	processBlock( tail );
	if ( padBlocks == 2u ) {
		processBlock( tail + 64u );
	}

	std::array<uint8_t, 20> digest{};
	storeBe32( digest.data() + 0u, h0 );
	storeBe32( digest.data() + 4u, h1 );
	storeBe32( digest.data() + 8u, h2 );
	storeBe32( digest.data() + 12u, h3 );
	storeBe32( digest.data() + 16u, h4 );
	return digest;
}

// ============================================================================
// Streaming FIPS 180-4 SHA-256 (CommonCrypto HW on macOS + Pure C++20 Fallback)
// ============================================================================

class CookSha256 {
#if defined( __APPLE__ )
	CC_SHA256_CTX ctx_{};
#else
	std::vector<uint8_t> buf_{};
#endif

public:
	CookSha256() noexcept {
#if defined( __APPLE__ )
		::CC_SHA256_Init( &ctx_ );
#endif
	}

	void update( const void* data, size_t len ) {
		if ( data == nullptr || len == 0u ) {
			return;
		}
#if defined( __APPLE__ )
		const auto* p = static_cast<const uint8_t*>( data );
		constexpr size_t kStep = 1u << 30;
		while ( len > 0u ) {
			const size_t n = std::min( len, kStep );
			::CC_SHA256_Update( &ctx_, p, static_cast<CC_LONG>( n ) );
			p += n;
			len -= n;
		}
#else
		const auto* p = static_cast<const uint8_t*>( data );
		buf_.insert( buf_.end(), p, p + len );
#endif
	}

	void update( std::string_view sv ) { update( sv.data(), sv.size() ); }
	void update( std::span<const uint8_t> bytes ) { update( bytes.data(), bytes.size() ); }
	void updateByte( uint8_t b ) { update( &b, 1u ); }

	[[nodiscard]] CookSha256Digest finish() noexcept {
		CookSha256Digest out{};
#if defined( __APPLE__ )
		::CC_SHA256_Final( out.bytes.data(), &ctx_ );
#else
		static constexpr uint32_t kK[64] = {
			0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u,
			0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu,
			0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu,
			0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
			0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
			0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
			0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u,
			0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
			0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u,
			0xc67178f2u,
		};
		auto rotr32 = []( uint32_t v, uint32_t b ) noexcept -> uint32_t {
			return ( v >> b ) | ( v << ( 32u - b ) );
		};
		uint32_t h[8] = { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
						  0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
		auto proc = [&]( const uint8_t blk[64] ) noexcept {
			uint32_t w[64]{};
			for ( size_t i = 0u; i < 16u; ++i ) {
				w[i] = loadBe32( blk + i * 4u );
			}
			for ( size_t i = 16u; i < 64u; ++i ) {
				const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
				const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
				w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
			}
			uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
			uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
			for ( size_t i = 0u; i < 64u; ++i ) {
				const uint32_t S1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
				const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
				const uint32_t t1 = hh + S1 + ch + kK[i] + w[i];
				const uint32_t S0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
				const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
				const uint32_t t2 = S0 + maj;
				hh = g;
				g = f;
				f = e;
				e = d + t1;
				d = c;
				c = b;
				b = a;
				a = t1 + t2;
			}
			h[0] += a;
			h[1] += b;
			h[2] += c;
			h[3] += d;
			h[4] += e;
			h[5] += f;
			h[6] += g;
			h[7] += hh;
		};
		size_t off = 0u;
		while ( off + 64u <= buf_.size() ) {
			proc( buf_.data() + off );
			off += 64u;
		}
		uint8_t tail[128]{};
		const size_t rem = buf_.size() - off;
		if ( rem > 0u ) {
			std::memcpy( tail, buf_.data() + off, rem );
		}
		tail[rem] = 0x80u;
		const size_t pb = ( rem + 9u <= 64u ) ? 1u : 2u;
		const uint64_t bitLen = static_cast<uint64_t>( buf_.size() ) * 8ull;
		const size_t lo = pb * 64u - 8u;
		for ( size_t i = 0u; i < 8u; ++i ) {
			tail[lo + i] = static_cast<uint8_t>( ( bitLen >> ( ( 7u - i ) * 8u ) ) & 0xFFu );
		}
		proc( tail );
		if ( pb == 2u ) {
			proc( tail + 64u );
		}
		for ( size_t i = 0u; i < 8u; ++i ) {
			storeBe32( out.bytes.data() + i * 4u, h[i] );
		}
#endif
		return out;
	}
};

inline CookSha256Digest sha256Bytes( std::span<const uint8_t> bytes ) {
	CookSha256 h;
	h.update( bytes );
	return h.finish();
}

inline CookSha256Digest sha256String( std::string_view sv ) {
	CookSha256 h;
	h.update( sv );
	return h.finish();
}

// ============================================================================
// Low-Level File & JSON Escaping Helpers
// ============================================================================

inline uint64_t nextCookTmpSeq() noexcept {
	static std::atomic<uint64_t> seq{ 1u };
	return seq.fetch_add( 1u, std::memory_order_relaxed );
}

inline CookFrontendResult<std::vector<uint8_t>> readFileBytes( const std::filesystem::path& path ) {
	const int fd = ::open( path.c_str(), O_RDONLY | O_CLOEXEC );
	if ( fd < 0 ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::IoError, path.string(),
													  std::string( "open failed: " ) + std::strerror( errno ) );
	}
	struct stat st{};
	if ( ::fstat( fd, &st ) != 0 || !S_ISREG( st.st_mode ) || st.st_size < 0 ) {
		const int saved = errno;
		::close( fd );
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::IoError, path.string(),
													  std::string( "fstat failed or non-regular file: " ) +
														  std::strerror( saved ) );
	}
	std::vector<uint8_t> out( static_cast<size_t>( st.st_size ) );
	size_t done = 0u;
	while ( done < out.size() ) {
		const ssize_t n = ::read( fd, out.data() + done, out.size() - done );
		if ( n < 0 ) {
			if ( errno == EINTR ) {
				continue;
			}
			const int saved = errno;
			::close( fd );
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::IoError, path.string(),
														  std::string( "read failed: " ) +
															  std::strerror( saved ) );
		}
		if ( n == 0 ) {
			break;
		}
		done += static_cast<size_t>( n );
	}
	::close( fd );
	out.resize( done );
	return cookFrontendOk<std::vector<uint8_t>>( std::move( out ) );
}

inline CookFrontendResult<engine::fx::Unit> atomicWriteFileBytes( const std::filesystem::path& dstPath,
																  std::span<const uint8_t> bytes ) {
	std::error_code ec;
	if ( dstPath.has_parent_path() ) {
		std::filesystem::create_directories( dstPath.parent_path(), ec );
		if ( ec ) {
			return cookFrontendErr<engine::fx::Unit>( CookFrontendErrorCode::IoError, dstPath.string(),
													  "failed creating parent directory: " + ec.message() );
		}
	}
	const std::filesystem::path tmpPath = dstPath.string() + ".cooktmp." + std::to_string( ::getpid() ) + "." +
										  std::to_string( nextCookTmpSeq() );
	const int fd = ::open( tmpPath.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0644 );
	if ( fd < 0 ) {
		return cookFrontendErr<engine::fx::Unit>( CookFrontendErrorCode::IoError, tmpPath.string(),
												  std::string( "open temp file failed: " ) +
													  std::strerror( errno ) );
	}
	size_t written = 0u;
	bool ok = true;
	while ( written < bytes.size() ) {
		const ssize_t n = ::write( fd, bytes.data() + written, bytes.size() - written );
		if ( n < 0 ) {
			if ( errno == EINTR ) {
				continue;
			}
			ok = false;
			break;
		}
		if ( n == 0 ) {
			ok = false;
			break;
		}
		written += static_cast<size_t>( n );
	}
	if ( ok ) {
		ok = ( ::fsync( fd ) == 0 );
	}
	const int closeRc = ::close( fd );
	if ( !ok || closeRc != 0 ) {
		const int saved = errno;
		::unlink( tmpPath.c_str() );
		return cookFrontendErr<engine::fx::Unit>( CookFrontendErrorCode::IoError, tmpPath.string(),
												  std::string( "write/fsync failed: " ) +
													  std::strerror( saved ) );
	}
	if ( ::rename( tmpPath.c_str(), dstPath.c_str() ) != 0 ) {
		const int saved = errno;
		::unlink( tmpPath.c_str() );
		return cookFrontendErr<engine::fx::Unit>( CookFrontendErrorCode::IoError, dstPath.string(),
												  std::string( "rename failed: " ) + std::strerror( saved ) );
	}
	return cookFrontendOk<engine::fx::Unit>( engine::fx::Unit{} );
}

inline void appendJsonString( std::ostream& os, std::string_view text ) {
	static constexpr char kHex[] = "0123456789abcdef";
	os << '"';
	for ( const unsigned char ch : text ) {
		switch ( ch ) {
			case '"':
				os << "\\\"";
				break;
			case '\\':
				os << "\\\\";
				break;
			case '\b':
				os << "\\b";
				break;
			case '\f':
				os << "\\f";
				break;
			case '\n':
				os << "\\n";
				break;
			case '\r':
				os << "\\r";
				break;
			case '\t':
				os << "\\t";
				break;
			default:
				if ( ch < 0x20u ) {
					os << "\\u00" << kHex[( ch >> 4u ) & 0x0Fu] << kHex[ch & 0x0Fu];
				} else {
					os << static_cast<char>( ch );
				}
				break;
		}
	}
	os << '"';
}

// ============================================================================
// Vector & Column-Major 4x4 Matrix Math (Matches glTF 2.0 & cook_assets.py)
// ============================================================================

inline Vec3f v3Add( Vec3f a, Vec3f b ) noexcept {
	return { a.x + b.x, a.y + b.y, a.z + b.z };
}

inline Vec3f v3Sub( Vec3f a, Vec3f b ) noexcept {
	return { a.x - b.x, a.y - b.y, a.z - b.z };
}

inline Vec3f v3Scale( Vec3f a, float s ) noexcept {
	return { a.x * s, a.y * s, a.z * s };
}

inline float v3Dot( Vec3f a, Vec3f b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3f v3Cross( Vec3f a, Vec3f b ) noexcept {
	return {
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x,
	};
}

inline float v3Len( Vec3f a ) noexcept {
	return std::sqrt( v3Dot( a, a ) );
}

inline Vec3f v3Norm( Vec3f a, Vec3f fallback = { 0.0f, 0.0f, 1.0f } ) noexcept {
	const float len = v3Len( a );
	if ( len > 1e-8f && std::isfinite( len ) ) {
		const float inv = 1.0f / len;
		return { a.x * inv, a.y * inv, a.z * inv };
	}
	return fallback;
}

using Mat4f = std::array<float, 16>;

inline Mat4f mat4Identity() noexcept {
	return {
		1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
	};
}

inline Mat4f mat4Mul( const Mat4f& a, const Mat4f& b ) noexcept {
	Mat4f out{};
	for ( size_t col = 0u; col < 4u; ++col ) {
		const float b0 = b[col * 4u + 0u];
		const float b1 = b[col * 4u + 1u];
		const float b2 = b[col * 4u + 2u];
		const float b3 = b[col * 4u + 3u];
		for ( size_t row = 0u; row < 4u; ++row ) {
			out[col * 4u + row] =
				a[0u * 4u + row] * b0 + a[1u * 4u + row] * b1 + a[2u * 4u + row] * b2 + a[3u * 4u + row] * b3;
		}
	}
	return out;
}

inline Mat4f mat4FromTrs( const std::array<float, 3>& t, const std::array<float, 4>& r,
						  const std::array<float, 3>& s ) noexcept {
	float qx = r[0];
	float qy = r[1];
	float qz = r[2];
	float qw = r[3];
	const float qlen = std::sqrt( qx * qx + qy * qy + qz * qz + qw * qw );
	if ( qlen > 1e-8f ) {
		qx /= qlen;
		qy /= qlen;
		qz /= qlen;
		qw /= qlen;
	} else {
		qx = 0.0f;
		qy = 0.0f;
		qz = 0.0f;
		qw = 1.0f;
	}
	const float xx = qx * qx;
	const float yy = qy * qy;
	const float zz = qz * qz;
	const float xy = qx * qy;
	const float xz = qx * qz;
	const float yz = qy * qz;
	const float wx = qw * qx;
	const float wy = qw * qy;
	const float wz = qw * qz;
	const float sx = s[0];
	const float sy = s[1];
	const float sz = s[2];
	return {
		( 1.0f - 2.0f * ( yy + zz ) ) * sx,
		( 2.0f * ( xy + wz ) ) * sx,
		( 2.0f * ( xz - wy ) ) * sx,
		0.0f,
		( 2.0f * ( xy - wz ) ) * sy,
		( 1.0f - 2.0f * ( xx + zz ) ) * sy,
		( 2.0f * ( yz + wx ) ) * sy,
		0.0f,
		( 2.0f * ( xz + wy ) ) * sz,
		( 2.0f * ( yz - wx ) ) * sz,
		( 1.0f - 2.0f * ( xx + yy ) ) * sz,
		0.0f,
		t[0],
		t[1],
		t[2],
		1.0f,
	};
}

inline Vec3f mat4TransformPoint( const Mat4f& m, Vec3f p ) noexcept {
	return {
		m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
		m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
		m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14],
	};
}

inline Vec3f mat4TransformNormal( const Mat4f& m, Vec3f n ) noexcept {
	// Cofactor matrix of upper-left 3x3 handles non-uniform scale accurately.
	const float a00 = m[0], a10 = m[1], a20 = m[2];
	const float a01 = m[4], a11 = m[5], a21 = m[6];
	const float a02 = m[8], a12 = m[9], a22 = m[10];
	const float c00 = a11 * a22 - a12 * a21;
	const float c01 = -( a10 * a22 - a12 * a20 );
	const float c02 = a10 * a21 - a11 * a20;
	const float c10 = -( a01 * a22 - a02 * a21 );
	const float c11 = a00 * a22 - a02 * a20;
	const float c12 = -( a00 * a21 - a01 * a20 );
	const float c20 = a01 * a12 - a02 * a11;
	const float c21 = -( a00 * a12 - a02 * a10 );
	const float c22 = a00 * a11 - a01 * a10;
	return v3Norm( {
		c00 * n.x + c01 * n.y + c02 * n.z,
		c10 * n.x + c11 * n.y + c12 * n.z,
		c20 * n.x + c21 * n.y + c22 * n.z,
	} );
}

// ============================================================================
// Pure C++20 Base64 Decoder (for glTF data: URIs)
// ============================================================================

inline CookFrontendResult<std::vector<uint8_t>> decodeBase64( std::string_view input ) {
	auto decodeChar = []( unsigned char c ) noexcept -> int {
		if ( c >= 'A' && c <= 'Z' ) {
			return static_cast<int>( c - 'A' );
		}
		if ( c >= 'a' && c <= 'z' ) {
			return 26 + static_cast<int>( c - 'a' );
		}
		if ( c >= '0' && c <= '9' ) {
			return 52 + static_cast<int>( c - '0' );
		}
		if ( c == '+' ) {
			return 62;
		}
		if ( c == '/' ) {
			return 63;
		}
		return -1;
	};

	std::vector<uint8_t> out;
	out.reserve( ( input.size() * 3u ) / 4u );
	uint32_t acc = 0u;
	int bits = 0;
	bool sawPad = false;
	for ( const unsigned char c : input ) {
		if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
			continue;
		}
		if ( c == '=' ) {
			sawPad = true;
			continue;
		}
		if ( sawPad ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::ParseError, "base64",
														  "unexpected character after base64 padding" );
		}
		const int v = decodeChar( c );
		if ( v < 0 ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::ParseError, "base64",
														  "invalid base64 character" );
		}
		acc = ( acc << 6u ) | static_cast<uint32_t>( v );
		bits += 6;
		if ( bits >= 8 ) {
			bits -= 8;
			out.push_back( static_cast<uint8_t>( ( acc >> bits ) & 0xFFu ) );
		}
	}
	return cookFrontendOk<std::vector<uint8_t>>( std::move( out ) );
}

// ============================================================================
// zlib Inflate / Deflate Helpers (Pure macOS System -lz)
// ============================================================================

inline CookFrontendResult<std::vector<uint8_t>> zlibInflate( std::span<const uint8_t> compressed,
															 uint64_t maxOutputBytes ) {
	if ( compressed.empty() ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CorruptData, "zlib",
													  "empty compressed stream" );
	}
	z_stream zs{};
	if ( ::inflateInit( &zs ) != Z_OK ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CompressionError, "zlib",
													  "inflateInit failed" );
	}
	struct ZGuard {
		z_stream* s;
		~ZGuard() noexcept { (void)::inflateEnd( s ); }
	} guard{ &zs };

	std::vector<uint8_t> out;
	std::array<uint8_t, 16384> chunk{};
	size_t inCursor = 0u;
	int rc = Z_OK;
	while ( rc != Z_STREAM_END ) {
		if ( zs.avail_in == 0u && inCursor < compressed.size() ) {
			const size_t feed = std::min<size_t>( compressed.size() - inCursor, 1u << 28 );
			zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( compressed.data() + inCursor ) );
			zs.avail_in = static_cast<uInt>( feed );
			inCursor += feed;
		}
		zs.next_out = reinterpret_cast<Bytef*>( chunk.data() );
		zs.avail_out = static_cast<uInt>( chunk.size() );
		rc = ::inflate( &zs, Z_NO_FLUSH );
		if ( rc != Z_OK && rc != Z_STREAM_END ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CorruptData, "zlib",
														  "inflate failed with code " + std::to_string( rc ) );
		}
		const size_t produced = chunk.size() - static_cast<size_t>( zs.avail_out );
		if ( static_cast<uint64_t>( out.size() ) + static_cast<uint64_t>( produced ) > maxOutputBytes ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::LimitExceeded, "zlib",
														  "decompressed PNG exceeds max_png_decompressed_bytes" );
		}
		if ( produced > 0u ) {
			out.insert( out.end(), chunk.data(), chunk.data() + produced );
		} else if ( rc == Z_OK && zs.avail_in == 0u && inCursor >= compressed.size() ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CorruptData, "zlib",
														  "truncated zlib stream before Z_STREAM_END" );
		}
	}
	return cookFrontendOk<std::vector<uint8_t>>( std::move( out ) );
}

inline CookFrontendResult<std::vector<uint8_t>> zlibDeflate( std::span<const uint8_t> raw, int level = 6 ) {
	z_stream zs{};
	if ( ::deflateInit( &zs, level ) != Z_OK ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CompressionError, "zlib",
													  "deflateInit failed" );
	}
	struct ZGuard {
		z_stream* s;
		~ZGuard() noexcept { (void)::deflateEnd( s ); }
	} guard{ &zs };

	std::vector<uint8_t> out;
	std::array<uint8_t, 16384> chunk{};
	size_t inCursor = 0u;
	int rc = Z_OK;
	while ( rc != Z_STREAM_END ) {
		if ( zs.avail_in == 0u && inCursor < raw.size() ) {
			const size_t feed = std::min<size_t>( raw.size() - inCursor, 1u << 28 );
			zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( raw.data() + inCursor ) );
			zs.avail_in = static_cast<uInt>( feed );
			inCursor += feed;
		}
		const int flush = ( inCursor >= raw.size() ) ? Z_FINISH : Z_NO_FLUSH;
		zs.next_out = reinterpret_cast<Bytef*>( chunk.data() );
		zs.avail_out = static_cast<uInt>( chunk.size() );
		rc = ::deflate( &zs, flush );
		if ( rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::CompressionError, "zlib",
														  "deflate failed with code " + std::to_string( rc ) );
		}
		const size_t produced = chunk.size() - static_cast<size_t>( zs.avail_out );
		if ( produced > 0u ) {
			out.insert( out.end(), chunk.data(), chunk.data() + produced );
		}
	}
	return cookFrontendOk<std::vector<uint8_t>>( std::move( out ) );
}

inline bool parseStrictFloatToken( std::string_view tok, float& out ) noexcept {
	if ( tok.empty() ) {
		return false;
	}
	std::array<char, 64> stackBuf{};
	std::string heapBuf;
	const char* cstr = nullptr;
	if ( tok.size() < stackBuf.size() ) {
		std::memcpy( stackBuf.data(), tok.data(), tok.size() );
		stackBuf[tok.size()] = '\0';
		cstr = stackBuf.data();
	} else {
		heapBuf.assign( tok );
		cstr = heapBuf.c_str();
	}
	char* endPtr = nullptr;
	errno = 0;
#if defined( __APPLE__ )
	const double v = ::strtod_l( cstr, &endPtr, LC_C_LOCALE );
#else
	const double v = std::strtod( cstr, &endPtr );
#endif
	if ( endPtr != cstr + tok.size() || !std::isfinite( v ) ) {
		return false;
	}
	out = static_cast<float>( v );
	return std::isfinite( out );
}

} // namespace cooker_detail

// ============================================================================
// Deterministic UUIDv5 & Canonical UUID Formatting / Parsing
// ============================================================================

[[nodiscard]] inline Uuid deriveUuidV5( const Uuid& ns, std::string_view name ) {
	std::vector<uint8_t> msg;
	msg.reserve( 16u + name.size() );
	msg.insert( msg.end(), ns.bytes.begin(), ns.bytes.end() );
	msg.insert( msg.end(), reinterpret_cast<const uint8_t*>( name.data() ),
				reinterpret_cast<const uint8_t*>( name.data() ) + name.size() );
	const auto digest = cooker_detail::sha1Bytes( msg );
	Uuid out{};
	std::memcpy( out.bytes.data(), digest.data(), 16u );
	out.bytes[6] = static_cast<uint8_t>( ( out.bytes[6] & 0x0Fu ) | 0x50u ); // Version 5 (SHA-1)
	out.bytes[8] = static_cast<uint8_t>( ( out.bytes[8] & 0x3Fu ) | 0x80u ); // RFC 4122 variant
	return out;
}

[[nodiscard]] inline Uuid deriveCookUuid( std::string_view canonicalName ) {
	return deriveUuidV5( kOrraCookUuidNamespace, canonicalName );
}

[[nodiscard]] inline std::string formatUuidString( const Uuid& u ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( 36u );
	for ( size_t i = 0u; i < 16u; ++i ) {
		if ( i == 4u || i == 6u || i == 8u || i == 10u ) {
			out.push_back( '-' );
		}
		out.push_back( kHex[( u.bytes[i] >> 4u ) & 0x0Fu] );
		out.push_back( kHex[u.bytes[i] & 0x0Fu] );
	}
	return out;
}

[[nodiscard]] inline std::string uuidToHexCompact( const Uuid& u ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out( 32u, '0' );
	for ( size_t i = 0u; i < 16u; ++i ) {
		out[i * 2u] = kHex[( u.bytes[i] >> 4u ) & 0x0Fu];
		out[i * 2u + 1u] = kHex[u.bytes[i] & 0x0Fu];
	}
	return out;
}

[[nodiscard]] inline std::optional<Uuid> uuidFromHexCompact( std::string_view hex ) noexcept {
	if ( hex.size() != 32u ) {
		return std::nullopt;
	}
	auto nib = []( char c ) noexcept -> int {
		if ( c >= '0' && c <= '9' ) {
			return c - '0';
		}
		if ( c >= 'a' && c <= 'f' ) {
			return 10 + ( c - 'a' );
		}
		if ( c >= 'A' && c <= 'F' ) {
			return 10 + ( c - 'A' );
		}
		return -1;
	};
	Uuid out{};
	for ( size_t i = 0u; i < 16u; ++i ) {
		const int hi = nib( hex[i * 2u] );
		const int lo = nib( hex[i * 2u + 1u] );
		if ( hi < 0 || lo < 0 ) {
			return std::nullopt;
		}
		out.bytes[i] = static_cast<uint8_t>( ( hi << 4 ) | lo );
	}
	return out;
}

[[nodiscard]] inline CookFrontendResult<Uuid> parseUuidString( std::string_view text,
															   bool requireCanonicalRfc4122 = false ) {
	if ( text.size() != 36u || text[8] != '-' || text[13] != '-' || text[18] != '-' || text[23] != '-' ) {
		return cookFrontendErr<Uuid>( CookFrontendErrorCode::ParseError, "uuid",
									  "invalid UUID format: '" + std::string( text ) + "'" );
	}
	auto nib = [&]( char c ) noexcept -> int {
		if ( c >= '0' && c <= '9' ) {
			return c - '0';
		}
		if ( c >= 'a' && c <= 'f' ) {
			return 10 + ( c - 'a' );
		}
		if ( !requireCanonicalRfc4122 && c >= 'A' && c <= 'F' ) {
			return 10 + ( c - 'A' );
		}
		return -1;
	};
	Uuid out{};
	size_t byteIdx = 0u;
	size_t pos = 0u;
	while ( byteIdx < 16u ) {
		if ( pos == 8u || pos == 13u || pos == 18u || pos == 23u ) {
			++pos;
			continue;
		}
		const int hi = nib( text[pos] );
		const int lo = nib( text[pos + 1u] );
		if ( hi < 0 || lo < 0 ) {
			return cookFrontendErr<Uuid>( CookFrontendErrorCode::ParseError, "uuid",
										  "invalid hex digit in UUID: '" + std::string( text ) + "'" );
		}
		out.bytes[byteIdx++] = static_cast<uint8_t>( ( hi << 4 ) | lo );
		pos += 2u;
	}
	if ( requireCanonicalRfc4122 && ( ( out.bytes[8] & 0xC0u ) != 0x80u ) ) {
		return cookFrontendErr<Uuid>( CookFrontendErrorCode::ValidationFailed, "uuid",
									  "UUID is not RFC 4122 variant: '" + std::string( text ) + "'" );
	}
	return cookFrontendOk<Uuid>( out );
}

// ============================================================================
// Mesh Normal/Tangent Synthesis, Ritter Bounding Spheres, Normal Cones &
// <=64v / <=124t Spatial Meshlet Partitioner
// ============================================================================

[[nodiscard]] inline std::vector<CookVertex> computeNormalsAndTangents( std::span<const Vec3f> positions,
																		std::span<const Vec3f> normalsIn,
																		std::span<const Vec2f> uvsIn,
																		std::span<const Vec4f> tangentsIn,
																		std::span<const uint32_t> indices ) {
	const size_t nVerts = positions.size();
	std::vector<Vec2f> uvs( nVerts, Vec2f{ 0.0f, 0.0f } );
	if ( uvsIn.size() == nVerts ) {
		std::copy( uvsIn.begin(), uvsIn.end(), uvs.begin() );
	}

	std::vector<Vec3f> normals( nVerts );
	if ( normalsIn.size() == nVerts ) {
		std::copy( normalsIn.begin(), normalsIn.end(), normals.begin() );
	} else {
		std::vector<std::array<double, 3>> acc( nVerts, { 0.0, 0.0, 0.0 } );
		for ( size_t t = 0u; t + 2u < indices.size(); t += 3u ) {
			const uint32_t i0 = indices[t + 0u];
			const uint32_t i1 = indices[t + 1u];
			const uint32_t i2 = indices[t + 2u];
			if ( i0 >= nVerts || i1 >= nVerts || i2 >= nVerts ) {
				continue;
			}
			const Vec3f e1 = cooker_detail::v3Sub( positions[i1], positions[i0] );
			const Vec3f e2 = cooker_detail::v3Sub( positions[i2], positions[i0] );
			const Vec3f fn = cooker_detail::v3Cross( e1, e2 );
			for ( const uint32_t idx : { i0, i1, i2 } ) {
				acc[idx][0] += static_cast<double>( fn.x );
				acc[idx][1] += static_cast<double>( fn.y );
				acc[idx][2] += static_cast<double>( fn.z );
			}
		}
		for ( size_t i = 0u; i < nVerts; ++i ) {
			normals[i] = cooker_detail::v3Norm( Vec3f{ static_cast<float>( acc[i][0] ),
													   static_cast<float>( acc[i][1] ),
													   static_cast<float>( acc[i][2] ) } );
		}
	}

	std::vector<Vec4f> tangents( nVerts );
	if ( tangentsIn.size() == nVerts ) {
		std::copy( tangentsIn.begin(), tangentsIn.end(), tangents.begin() );
	} else {
		std::vector<std::array<double, 3>> tan1( nVerts, { 0.0, 0.0, 0.0 } );
		std::vector<std::array<double, 3>> tan2( nVerts, { 0.0, 0.0, 0.0 } );
		for ( size_t t = 0u; t + 2u < indices.size(); t += 3u ) {
			const uint32_t i0 = indices[t + 0u];
			const uint32_t i1 = indices[t + 1u];
			const uint32_t i2 = indices[t + 2u];
			if ( i0 >= nVerts || i1 >= nVerts || i2 >= nVerts ) {
				continue;
			}
			const Vec3f p0 = positions[i0];
			const Vec3f p1 = positions[i1];
			const Vec3f p2 = positions[i2];
			const Vec2f w0 = uvs[i0];
			const Vec2f w1 = uvs[i1];
			const Vec2f w2 = uvs[i2];
			const double x1 = static_cast<double>( p1.x - p0.x );
			const double y1 = static_cast<double>( p1.y - p0.y );
			const double z1 = static_cast<double>( p1.z - p0.z );
			const double x2 = static_cast<double>( p2.x - p0.x );
			const double y2 = static_cast<double>( p2.y - p0.y );
			const double z2 = static_cast<double>( p2.z - p0.z );
			const double s1 = static_cast<double>( w1.x - w0.x );
			const double t1 = static_cast<double>( w1.y - w0.y );
			const double s2 = static_cast<double>( w2.x - w0.x );
			const double t2 = static_cast<double>( w2.y - w0.y );
			const double denom = s1 * t2 - s2 * t1;
			if ( std::abs( denom ) > 1e-8 ) {
				const double r = 1.0 / denom;
				const std::array<double, 3> sdir{ ( t2 * x1 - t1 * x2 ) * r, ( t2 * y1 - t1 * y2 ) * r,
												  ( t2 * z1 - t1 * z2 ) * r };
				const std::array<double, 3> tdir{ ( s1 * x2 - s2 * x1 ) * r, ( s1 * y2 - s2 * y1 ) * r,
												  ( s1 * z2 - s2 * z1 ) * r };
				for ( const uint32_t idx : { i0, i1, i2 } ) {
					for ( size_t a = 0u; a < 3u; ++a ) {
						tan1[idx][a] += sdir[a];
						tan2[idx][a] += tdir[a];
					}
				}
			}
		}
		for ( size_t i = 0u; i < nVerts; ++i ) {
			const Vec3f n = normals[i];
			const Vec3f t1{ static_cast<float>( tan1[i][0] ), static_cast<float>( tan1[i][1] ),
							static_cast<float>( tan1[i][2] ) };
			const Vec3f t2{ static_cast<float>( tan2[i][0] ), static_cast<float>( tan2[i][1] ),
							static_cast<float>( tan2[i][2] ) };
			const float ndott = cooker_detail::v3Dot( n, t1 );
			const Vec3f ortho = cooker_detail::v3Sub( t1, cooker_detail::v3Scale( n, ndott ) );
			if ( cooker_detail::v3Len( ortho ) > 1e-7f ) {
				const Vec3f tUnit = cooker_detail::v3Norm( ortho );
				const float w = ( cooker_detail::v3Dot( cooker_detail::v3Cross( n, t1 ), t2 ) < 0.0f ) ? -1.0f
																									   : 1.0f;
				tangents[i] = Vec4f{ tUnit.x, tUnit.y, tUnit.z, w };
			} else {
				const Vec3f up = ( std::fabs( n.z ) < 0.9f ) ? Vec3f{ 0.0f, 0.0f, 1.0f }
															 : Vec3f{ 1.0f, 0.0f, 0.0f };
				const Vec3f tUnit = cooker_detail::v3Norm( cooker_detail::v3Cross( up, n ),
														   Vec3f{ 1.0f, 0.0f, 0.0f } );
				tangents[i] = Vec4f{ tUnit.x, tUnit.y, tUnit.z, 1.0f };
			}
		}
	}

	std::vector<CookVertex> out( nVerts );
	for ( size_t i = 0u; i < nVerts; ++i ) {
		out[i] = CookVertex{
			positions[i].x, positions[i].y, positions[i].z, normals[i].x, normals[i].y, normals[i].z,
			tangents[i].x,  tangents[i].y,  tangents[i].z,  tangents[i].w, uvs[i].x,     uvs[i].y,
		};
	}
	return out;
}

[[nodiscard]] inline std::pair<std::array<float, 3>, float>
computeBoundingSphere( std::span<const Vec3f> points ) noexcept {
	if ( points.empty() ) {
		return { { 0.0f, 0.0f, 0.0f }, 0.0f };
	}
	if ( points.size() == 1u ) {
		return { { points[0].x, points[0].y, points[0].z }, 0.0f };
	}
	auto coord = []( Vec3f p, size_t a ) noexcept -> float {
		return ( a == 0u ) ? p.x : ( ( a == 1u ) ? p.y : p.z );
	};
	std::array<Vec3f, 3> minPts{ points[0], points[0], points[0] };
	std::array<Vec3f, 3> maxPts{ points[0], points[0], points[0] };
	for ( size_t i = 1u; i < points.size(); ++i ) {
		const Vec3f p = points[i];
		for ( size_t a = 0u; a < 3u; ++a ) {
			if ( coord( p, a ) < coord( minPts[a], a ) ) {
				minPts[a] = p;
			}
			if ( coord( p, a ) > coord( maxPts[a], a ) ) {
				maxPts[a] = p;
			}
		}
	}
	Vec3f bestA = minPts[0];
	Vec3f bestB = maxPts[0];
	double bestD2 = -1.0;
	for ( size_t a = 0u; a < 3u; ++a ) {
		const double dx = static_cast<double>( maxPts[a].x ) - static_cast<double>( minPts[a].x );
		const double dy = static_cast<double>( maxPts[a].y ) - static_cast<double>( minPts[a].y );
		const double dz = static_cast<double>( maxPts[a].z ) - static_cast<double>( minPts[a].z );
		const double d2 = dx * dx + dy * dy + dz * dz;
		if ( d2 > bestD2 ) {
			bestD2 = d2;
			bestA = minPts[a];
			bestB = maxPts[a];
		}
	}
	double cx = 0.5 * ( static_cast<double>( bestA.x ) + static_cast<double>( bestB.x ) );
	double cy = 0.5 * ( static_cast<double>( bestA.y ) + static_cast<double>( bestB.y ) );
	double cz = 0.5 * ( static_cast<double>( bestA.z ) + static_cast<double>( bestB.z ) );
	double radius = 0.5 * std::sqrt( std::max( bestD2, 0.0 ) );
	for ( const Vec3f p : points ) {
		const double dx = static_cast<double>( p.x ) - cx;
		const double dy = static_cast<double>( p.y ) - cy;
		const double dz = static_cast<double>( p.z ) - cz;
		const double dist2 = dx * dx + dy * dy + dz * dz;
		if ( dist2 > radius * radius ) {
			const double dist = std::sqrt( dist2 );
			const double newR = 0.5 * ( radius + dist );
			const double k = ( dist > 1e-12 ) ? ( ( newR - radius ) / dist ) : 0.0;
			cx += dx * k;
			cy += dy * k;
			cz += dz * k;
			radius = newR;
		}
	}
	const float fcx = static_cast<float>( cx );
	const float fcy = static_cast<float>( cy );
	const float fcz = static_cast<float>( cz );
	float maxR = static_cast<float>( radius );
	for ( const Vec3f p : points ) {
		const float dx = p.x - fcx;
		const float dy = p.y - fcy;
		const float dz = p.z - fcz;
		const float d = std::sqrt( dx * dx + dy * dy + dz * dz );
		if ( d > maxR ) {
			maxR = d;
		}
	}
	return { { fcx, fcy, fcz }, maxR };
}

struct NormalConeResult {
	std::array<float, 3> apex{ 0.0f, 0.0f, 0.0f };
	std::array<float, 3> axis{ 0.0f, 0.0f, 1.0f };
	float cutoff = 1.0f;
};

[[nodiscard]] inline NormalConeResult computeNormalCone( std::span<const Vec3f> positions,
														 std::span<const uint32_t> localVerts,
														 std::span<const uint8_t> primBytes, uint32_t triCount,
														 const std::array<float, 3>& boundCenter ) noexcept {
	std::vector<Vec3f> faceNormals;
	faceNormals.reserve( triCount );
	double avgX = 0.0;
	double avgY = 0.0;
	double avgZ = 0.0;
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		const Vec3f v0 = positions[localVerts[primBytes[size_t( t ) * 3u + 0u]]];
		const Vec3f v1 = positions[localVerts[primBytes[size_t( t ) * 3u + 1u]]];
		const Vec3f v2 = positions[localVerts[primBytes[size_t( t ) * 3u + 2u]]];
		const Vec3f cr = cooker_detail::v3Cross( cooker_detail::v3Sub( v1, v0 ), cooker_detail::v3Sub( v2, v0 ) );
		const float clen = cooker_detail::v3Len( cr );
		if ( clen > 1e-10f ) {
			const Vec3f fn{ cr.x / clen, cr.y / clen, cr.z / clen };
			faceNormals.push_back( fn );
			avgX += static_cast<double>( fn.x );
			avgY += static_cast<double>( fn.y );
			avgZ += static_cast<double>( fn.z );
		}
	}
	const double axisLen = std::sqrt( avgX * avgX + avgY * avgY + avgZ * avgZ );
	if ( faceNormals.empty() || axisLen <= 1e-8 ) {
		return NormalConeResult{ boundCenter, { 0.0f, 0.0f, 1.0f }, 1.0f };
	}
	const Vec3f axis{ static_cast<float>( avgX / axisLen ), static_cast<float>( avgY / axisLen ),
					  static_cast<float>( avgZ / axisLen ) };
	float minDot = 1.0f;
	for ( const Vec3f fn : faceNormals ) {
		const float d = cooker_detail::v3Dot( fn, axis );
		if ( d < minDot ) {
			minDot = d;
		}
	}
	if ( minDot <= 0.01f ) {
		return NormalConeResult{ boundCenter, { axis.x, axis.y, axis.z }, 1.0f };
	}
	const double halfAngle = std::acos( std::clamp( static_cast<double>( minDot ), -1.0, 1.0 ) );
	const float cutoff = std::min( 1.0f, static_cast<float>( std::sin( halfAngle ) ) );
	const Vec3f bc{ boundCenter[0], boundCenter[1], boundCenter[2] };
	float maxT = 0.0f;
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		const Vec3f v0 = positions[localVerts[primBytes[size_t( t ) * 3u + 0u]]];
		const Vec3f v1 = positions[localVerts[primBytes[size_t( t ) * 3u + 1u]]];
		const Vec3f v2 = positions[localVerts[primBytes[size_t( t ) * 3u + 2u]]];
		const Vec3f cr = cooker_detail::v3Cross( cooker_detail::v3Sub( v1, v0 ), cooker_detail::v3Sub( v2, v0 ) );
		const float clen = cooker_detail::v3Len( cr );
		if ( clen <= 1e-10f ) {
			continue;
		}
		const Vec3f fn{ cr.x / clen, cr.y / clen, cr.z / clen };
		const float denom = cooker_detail::v3Dot( fn, axis );
		if ( denom <= 1e-5f ) {
			continue;
		}
		for ( const Vec3f vp : { v0, v1, v2 } ) {
			const float tProj = cooker_detail::v3Dot( cooker_detail::v3Sub( bc, vp ), fn ) / denom;
			if ( tProj > maxT ) {
				maxT = tProj;
			}
		}
	}
	const Vec3f apex = cooker_detail::v3Sub( bc, cooker_detail::v3Scale( axis, maxT ) );
	return NormalConeResult{ { apex.x, apex.y, apex.z }, { axis.x, axis.y, axis.z }, cutoff };
}

[[nodiscard]] inline std::vector<CookedMeshletData>
buildMeshlets( std::span<const Vec3f> positions, std::span<const uint32_t> indices, uint32_t materialIndex = 0u,
			   uint32_t maxVerts = kMeshletDefaultMaxVertices, uint32_t maxTris = kMeshletDefaultMaxTriangles,
			   uint32_t islandProbeLimit = 64u ) {
	const uint32_t triCount = static_cast<uint32_t>( indices.size() / 3u );
	if ( triCount == 0u || positions.empty() ) {
		return {};
	}
	const uint32_t effMaxVerts = std::clamp<uint32_t>( maxVerts, 3u, kMeshletFormatMaxVertices );
	const uint32_t effMaxTris = std::max<uint32_t>( maxTris, 1u );

	std::vector<std::array<uint32_t, 3>> triangles( triCount );
	std::vector<Vec3f> centroids( triCount );
	std::vector<std::vector<uint32_t>> vertToTris( positions.size() );
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		const uint32_t i0 = indices[size_t( t ) * 3u + 0u];
		const uint32_t i1 = indices[size_t( t ) * 3u + 1u];
		const uint32_t i2 = indices[size_t( t ) * 3u + 2u];
		triangles[t] = { i0, i1, i2 };
		const Vec3f p0 = positions[i0];
		const Vec3f p1 = positions[i1];
		const Vec3f p2 = positions[i2];
		centroids[t] = { ( p0.x + p1.x + p2.x ) / 3.0f, ( p0.y + p1.y + p2.y ) / 3.0f,
						 ( p0.z + p1.z + p2.z ) / 3.0f };
		vertToTris[i0].push_back( t );
		vertToTris[i1].push_back( t );
		vertToTris[i2].push_back( t );
	}

	std::vector<uint32_t> seedOrder( triCount );
	std::iota( seedOrder.begin(), seedOrder.end(), 0u );
	std::sort( seedOrder.begin(), seedOrder.end(), [&]( uint32_t a, uint32_t b ) noexcept {
		if ( centroids[a].x != centroids[b].x ) {
			return centroids[a].x < centroids[b].x;
		}
		if ( centroids[a].y != centroids[b].y ) {
			return centroids[a].y < centroids[b].y;
		}
		if ( centroids[a].z != centroids[b].z ) {
			return centroids[a].z < centroids[b].z;
		}
		return a < b;
	} );

	std::vector<uint8_t> used( triCount, 0u );
	std::vector<uint32_t> vertEpoch( positions.size(), 0u );
	std::vector<uint8_t> localIdxByVert( positions.size(), 0u );
	std::vector<uint32_t> frontierEpoch( triCount, 0u );
	uint32_t curEpoch = 0u;
	uint32_t seedCursor = 0u;

	std::vector<CookedMeshletData> meshlets;
	std::vector<uint32_t> frontier;
	std::vector<uint32_t> aliveFrontier;
	std::vector<Vec3f> mPoints;

	while ( true ) {
		while ( seedCursor < triCount && used[seedOrder[seedCursor]] != 0u ) {
			++seedCursor;
		}
		if ( seedCursor >= triCount ) {
			break;
		}
		++curEpoch;
		const uint32_t seedTri = seedOrder[seedCursor];
		std::vector<uint32_t> localVerts;
		localVerts.reserve( effMaxVerts );
		std::vector<uint8_t> primList;
		primList.reserve( size_t( effMaxTris ) * 3u );
		uint32_t mTris = 0u;
		double cAccX = 0.0;
		double cAccY = 0.0;
		double cAccZ = 0.0;
		frontier.clear();

		auto addTriangle = [&]( uint32_t ti ) {
			used[ti] = 1u;
			for ( const uint32_t vi : triangles[ti] ) {
				uint8_t li = 0u;
				if ( vertEpoch[vi] != curEpoch ) {
					li = static_cast<uint8_t>( localVerts.size() );
					vertEpoch[vi] = curEpoch;
					localIdxByVert[vi] = li;
					localVerts.push_back( vi );
					for ( const uint32_t nb : vertToTris[vi] ) {
						if ( used[nb] == 0u && frontierEpoch[nb] != curEpoch ) {
							frontierEpoch[nb] = curEpoch;
							frontier.push_back( nb );
						}
					}
				} else {
					li = localIdxByVert[vi];
				}
				primList.push_back( li );
			}
			++mTris;
			cAccX += static_cast<double>( centroids[ti].x );
			cAccY += static_cast<double>( centroids[ti].y );
			cAccZ += static_cast<double>( centroids[ti].z );
		};

		addTriangle( seedTri );

		while ( mTris < effMaxTris ) {
			const double invN = 1.0 / static_cast<double>( mTris );
			const double mcx = cAccX * invN;
			const double mcy = cAccY * invN;
			const double mcz = cAccZ * invN;

			int64_t bestTri = -1;
			uint32_t bestAdded = 999u;
			double bestDist2 = std::numeric_limits<double>::infinity();
			uint32_t bestTie = std::numeric_limits<uint32_t>::max();

			aliveFrontier.clear();
			for ( const uint32_t cand : frontier ) {
				if ( used[cand] != 0u ) {
					continue;
				}
				aliveFrontier.push_back( cand );
				const auto& tv = triangles[cand];
				const uint32_t added = ( vertEpoch[tv[0]] == curEpoch ? 0u : 1u ) +
									   ( vertEpoch[tv[1]] == curEpoch ? 0u : 1u ) +
									   ( vertEpoch[tv[2]] == curEpoch ? 0u : 1u );
				if ( localVerts.size() + added > effMaxVerts ) {
					continue;
				}
				const double dx = static_cast<double>( centroids[cand].x ) - mcx;
				const double dy = static_cast<double>( centroids[cand].y ) - mcy;
				const double dz = static_cast<double>( centroids[cand].z ) - mcz;
				const double d2 = dx * dx + dy * dy + dz * dz;
				if ( added < bestAdded || ( added == bestAdded && d2 < bestDist2 ) ||
					 ( added == bestAdded && d2 == bestDist2 && cand < bestTie ) ) {
					bestAdded = added;
					bestDist2 = d2;
					bestTie = cand;
					bestTri = static_cast<int64_t>( cand );
				}
			}
			frontier.swap( aliveFrontier );

			if ( bestTri < 0 ) {
				if ( localVerts.size() + 3u <= effMaxVerts ) {
					uint32_t probe = seedCursor;
					uint32_t checked = 0u;
					while ( probe < triCount && checked < islandProbeLimit ) {
						const uint32_t cand = seedOrder[probe++];
						if ( used[cand] != 0u ) {
							continue;
						}
						++checked;
						const double dx = static_cast<double>( centroids[cand].x ) - mcx;
						const double dy = static_cast<double>( centroids[cand].y ) - mcy;
						const double dz = static_cast<double>( centroids[cand].z ) - mcz;
						const double d2 = dx * dx + dy * dy + dz * dz;
						if ( 3u < bestAdded || ( 3u == bestAdded && d2 < bestDist2 ) ||
							 ( 3u == bestAdded && d2 == bestDist2 && cand < bestTie ) ) {
							bestAdded = 3u;
							bestDist2 = d2;
							bestTie = cand;
							bestTri = static_cast<int64_t>( cand );
						}
					}
				}
				if ( bestTri < 0 ) {
					break;
				}
			}
			addTriangle( static_cast<uint32_t>( bestTri ) );
		}

		mPoints.clear();
		mPoints.reserve( localVerts.size() );
		for ( const uint32_t vi : localVerts ) {
			mPoints.push_back( positions[vi] );
		}
		const auto [bCenter, bRadius] = computeBoundingSphere( mPoints );
		const NormalConeResult cone = computeNormalCone( positions, localVerts, primList, mTris, bCenter );

		CookedMeshletData ml{};
		ml.vertexIndices = std::move( localVerts );
		ml.primitiveIndices = std::move( primList );
		ml.triangleCount = mTris;
		ml.boundCenter = bCenter;
		ml.boundRadius = bRadius;
		ml.coneApex = cone.apex;
		ml.coneAxis = cone.axis;
		ml.coneCutoff = cone.cutoff;
		ml.materialIndex = materialIndex;
		meshlets.push_back( std::move( ml ) );
	}
	return meshlets;
}

// ============================================================================
// Pure C++20 PNG (-lz), PPM (P3/P6) & RAW Texture Decoders + PNG Encoder +
// sRGB Box / Kaiser-Windowed Sinc Mip Pyramid Generator
// ============================================================================

namespace cooker_detail {

inline uint8_t paethPredictor( int a, int b, int c ) noexcept {
	const int p = a + b - c;
	const int pa = std::abs( p - a );
	const int pb = std::abs( p - b );
	const int pc = std::abs( p - c );
	if ( pa <= pb && pa <= pc ) {
		return static_cast<uint8_t>( a );
	}
	if ( pb <= pc ) {
		return static_cast<uint8_t>( b );
	}
	return static_cast<uint8_t>( c );
}

inline const std::array<double, 256>& srgbToLinearTable() noexcept {
	static const std::array<double, 256> kTbl = []() {
		std::array<double, 256> t{};
		for ( size_t i = 0u; i < 256u; ++i ) {
			const double s = static_cast<double>( i ) / 255.0;
			t[i] = ( s <= 0.04045 ) ? ( s / 12.92 ) : std::pow( ( s + 0.055 ) / 1.055, 2.4 );
		}
		return t;
	}();
	return kTbl;
}

inline uint8_t linearToSrgbU8( double v ) noexcept {
	v = std::clamp( v, 0.0, 1.0 );
	const double s = ( v <= 0.0031308 ) ? ( 12.92 * v ) : ( 1.055 * std::pow( v, 1.0 / 2.4 ) - 0.055 );
	return static_cast<uint8_t>( std::clamp( std::lround( s * 255.0 ), 0L, 255L ) );
}

inline double besselI0( double x ) noexcept {
	const double halfX = 0.5 * x;
	double term = 1.0;
	double acc = 1.0;
	for ( int k = 1; k < 20; ++k ) {
		const double r = halfX / static_cast<double>( k );
		term *= r * r;
		acc += term;
		if ( term < 1e-12 * acc ) {
			break;
		}
	}
	return acc;
}

inline std::vector<double> computeKaiserSincWeights( uint32_t radius, double beta ) {
	const int r = std::max<int>( 1, static_cast<int>( radius ) );
	const double invI0 = 1.0 / besselI0( beta );
	constexpr double kPi = 3.14159265358979323846;
	std::vector<double> taps;
	taps.reserve( static_cast<size_t>( r ) * 2u );
	double total = 0.0;
	for ( int k = -r; k < r; ++k ) {
		const double t = static_cast<double>( k ) + 0.5;
		const double u = t / static_cast<double>( r );
		double w = 0.0;
		if ( std::abs( u ) < 1.0 ) {
			const double x = t * 0.5;
			const double sinc = ( std::abs( x ) < 1e-8 ) ? 1.0 : ( std::sin( kPi * x ) / ( kPi * x ) );
			const double win = besselI0( beta * std::sqrt( std::max( 0.0, 1.0 - u * u ) ) ) * invI0;
			w = sinc * win;
		}
		taps.push_back( w );
		total += w;
	}
	if ( std::abs( total ) > 1e-8 ) {
		for ( double& w : taps ) {
			w /= total;
		}
	} else {
		const double uniform = 1.0 / static_cast<double>( taps.size() );
		std::fill( taps.begin(), taps.end(), uniform );
	}
	return taps;
}

} // namespace cooker_detail

[[nodiscard]] inline CookFrontendResult<DecodedImageRgba>
decodePngRgba( std::span<const uint8_t> raw, const AssetCookerFrontendsConfig& cfg = {} ) {
	static constexpr uint8_t kPngSig[8] = { 0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au };
	if ( raw.size() < 33u || std::memcmp( raw.data(), kPngSig, 8u ) != 0 ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::ParseError, "png",
												  "invalid PNG signature" );
	}
	size_t pos = 8u;
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint8_t bitDepth = 0u;
	uint8_t colorType = 255u;
	bool sawIhdr = false;
	std::vector<uint8_t> idatStream;

	while ( pos + 8u <= raw.size() ) {
		const uint32_t chunkLen = cooker_detail::loadBe32( raw.data() + pos );
		const uint8_t* chunkType = raw.data() + pos + 4u;
		pos += 8u;
		if ( static_cast<uint64_t>( pos ) + static_cast<uint64_t>( chunkLen ) + 4ull > raw.size() ) {
			return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "png",
													  "truncated PNG chunk payload or CRC" );
		}
		const uint8_t* chunkData = raw.data() + pos;
		pos += chunkLen;
		const uint32_t storedCrc = cooker_detail::loadBe32( raw.data() + pos );
		pos += 4u;

		uint32_t calcCrc = engine::core::resources::checksumUpdate( 0u, chunkType, 4u );
		calcCrc = engine::core::resources::checksumUpdate( calcCrc, chunkData, chunkLen );
		if ( storedCrc != calcCrc ) {
			return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::ChecksumMismatch, "png",
													  "corrupt PNG chunk CRC32" );
		}

		if ( std::memcmp( chunkType, "IHDR", 4u ) == 0 ) {
			if ( chunkLen != 13u ) {
				return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "png",
														  "invalid IHDR chunk length" );
			}
			width = cooker_detail::loadBe32( chunkData + 0u );
			height = cooker_detail::loadBe32( chunkData + 4u );
			bitDepth = chunkData[8];
			colorType = chunkData[9];
			const uint8_t comp = chunkData[10];
			const uint8_t filt = chunkData[11];
			const uint8_t interlace = chunkData[12];
			if ( bitDepth != 8u || comp != 0u || filt != 0u || interlace != 0u ) {
				return cookFrontendErr<DecodedImageRgba>(
					CookFrontendErrorCode::UnsupportedFormat, "png",
					"unsupported PNG format (only 8-bit non-interlaced supported)" );
			}
			sawIhdr = true;
		} else if ( std::memcmp( chunkType, "IDAT", 4u ) == 0 ) {
			idatStream.insert( idatStream.end(), chunkData, chunkData + chunkLen );
		} else if ( std::memcmp( chunkType, "IEND", 4u ) == 0 ) {
			break;
		}
	}

	if ( !sawIhdr || width == 0u || height == 0u || width > cfg.maxPngDimension ||
		 height > cfg.maxPngDimension ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, "png",
												  "invalid or oversized PNG dimensions" );
	}
	uint32_t bpp = 0u;
	switch ( colorType ) {
		case 0u:
			bpp = 1u;
			break;
		case 2u:
			bpp = 3u;
			break;
		case 4u:
			bpp = 2u;
			break;
		case 6u:
			bpp = 4u;
			break;
		default:
			return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, "png",
													  "unsupported PNG color_type" );
	}
	const uint64_t stride64 = static_cast<uint64_t>( width ) * static_cast<uint64_t>( bpp );
	const uint64_t expectedLen64 = static_cast<uint64_t>( height ) * ( 1ull + stride64 );
	if ( expectedLen64 > cfg.maxPngDecompressedBytes ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::LimitExceeded, "png",
												  "PNG image exceeds max_png_decompressed_bytes" );
	}

	auto inflated = cooker_detail::zlibInflate( idatStream, cfg.maxPngDecompressedBytes );
	if ( !inflated ) {
		return cookFrontendErr<DecodedImageRgba>( std::move( inflated ).error() );
	}
	const auto& decomp = inflated.value();
	if ( decomp.size() != static_cast<size_t>( expectedLen64 ) ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "png",
												  "unexpected PNG decompressed byte length" );
	}

	const size_t stride = static_cast<size_t>( stride64 );
	std::vector<uint8_t> prev( stride, 0u );
	std::vector<uint8_t> row( stride, 0u );
	DecodedImageRgba img{};
	img.width = width;
	img.height = height;
	img.rgba.resize( static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u );

	size_t src = 0u;
	size_t dst = 0u;
	for ( uint32_t y = 0u; y < height; ++y ) {
		const uint8_t ftype = decomp[src++];
		std::memcpy( row.data(), decomp.data() + src, stride );
		src += stride;
		switch ( ftype ) {
			case 0u:
				break;
			case 1u:
				for ( size_t i = bpp; i < stride; ++i ) {
					row[i] = static_cast<uint8_t>( ( row[i] + row[i - bpp] ) & 0xFFu );
				}
				break;
			case 2u:
				for ( size_t i = 0u; i < stride; ++i ) {
					row[i] = static_cast<uint8_t>( ( row[i] + prev[i] ) & 0xFFu );
				}
				break;
			case 3u:
				for ( size_t i = 0u; i < stride; ++i ) {
					const uint32_t left = ( i >= bpp ) ? row[i - bpp] : 0u;
					row[i] = static_cast<uint8_t>( ( row[i] + ( ( left + prev[i] ) >> 1u ) ) & 0xFFu );
				}
				break;
			case 4u:
				for ( size_t i = 0u; i < stride; ++i ) {
					const int left = ( i >= bpp ) ? static_cast<int>( row[i - bpp] ) : 0;
					const int up = static_cast<int>( prev[i] );
					const int upLeft = ( i >= bpp ) ? static_cast<int>( prev[i - bpp] ) : 0;
					row[i] = static_cast<uint8_t>(
						( static_cast<int>( row[i] ) + cooker_detail::paethPredictor( left, up, upLeft ) ) & 0xFF );
				}
				break;
			default:
				return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, "png",
														  "unsupported PNG scanline filter type" );
		}

		if ( colorType == 6u ) {
			std::memcpy( img.rgba.data() + dst, row.data(), stride );
			dst += stride;
		} else if ( colorType == 2u ) {
			for ( uint32_t x = 0u; x < width; ++x ) {
				const size_t si = size_t( x ) * 3u;
				img.rgba[dst + 0u] = row[si + 0u];
				img.rgba[dst + 1u] = row[si + 1u];
				img.rgba[dst + 2u] = row[si + 2u];
				img.rgba[dst + 3u] = 255u;
				dst += 4u;
			}
		} else if ( colorType == 0u ) {
			for ( uint32_t x = 0u; x < width; ++x ) {
				const uint8_t g = row[x];
				img.rgba[dst + 0u] = g;
				img.rgba[dst + 1u] = g;
				img.rgba[dst + 2u] = g;
				img.rgba[dst + 3u] = 255u;
				dst += 4u;
			}
		} else if ( colorType == 4u ) {
			for ( uint32_t x = 0u; x < width; ++x ) {
				const uint8_t g = row[size_t( x ) * 2u + 0u];
				const uint8_t a = row[size_t( x ) * 2u + 1u];
				img.rgba[dst + 0u] = g;
				img.rgba[dst + 1u] = g;
				img.rgba[dst + 2u] = g;
				img.rgba[dst + 3u] = a;
				dst += 4u;
			}
		}
		prev.swap( row );
	}
	return cookFrontendOk<DecodedImageRgba>( std::move( img ) );
}

[[nodiscard]] inline CookFrontendResult<std::vector<uint8_t>>
encodePngRgba( uint32_t width, uint32_t height, std::span<const uint8_t> rgba, uint8_t filterType = 0u ) {
	if ( width == 0u || height == 0u || filterType > 4u ||
		 rgba.size() != static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::InvalidArgument, "png",
													  "invalid RGBA buffer size or filter type for PNG encode" );
	}
	const size_t stride = static_cast<size_t>( width ) * 4u;
	std::vector<uint8_t> filtered;
	filtered.reserve( static_cast<size_t>( height ) * ( 1u + stride ) );
	std::vector<uint8_t> prev( stride, 0u );

	for ( uint32_t y = 0u; y < height; ++y ) {
		const uint8_t* row = rgba.data() + static_cast<size_t>( y ) * stride;
		filtered.push_back( filterType );
		for ( size_t i = 0u; i < stride; ++i ) {
			const int cur = static_cast<int>( row[i] );
			const int left = ( i >= 4u ) ? static_cast<int>( row[i - 4u] ) : 0;
			const int up = static_cast<int>( prev[i] );
			const int upLeft = ( i >= 4u ) ? static_cast<int>( prev[i - 4u] ) : 0;
			int pred = 0;
			switch ( filterType ) {
				case 0u:
					pred = 0;
					break;
				case 1u:
					pred = left;
					break;
				case 2u:
					pred = up;
					break;
				case 3u:
					pred = ( left + up ) >> 1;
					break;
				case 4u:
					pred = static_cast<int>( cooker_detail::paethPredictor( left, up, upLeft ) );
					break;
				default:
					break;
			}
			filtered.push_back( static_cast<uint8_t>( ( cur - pred ) & 0xFF ) );
		}
		std::memcpy( prev.data(), row, stride );
	}

	auto compressed = cooker_detail::zlibDeflate( filtered, 6 );
	if ( !compressed ) {
		return compressed;
	}

	std::vector<uint8_t> png;
	static constexpr uint8_t kSig[8] = { 0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au };
	png.insert( png.end(), kSig, kSig + 8u );

	auto appendChunk = [&]( const char tag[4], std::span<const uint8_t> payload ) {
		uint8_t hdr[8]{};
		cooker_detail::storeBe32( hdr, static_cast<uint32_t>( payload.size() ) );
		std::memcpy( hdr + 4u, tag, 4u );
		png.insert( png.end(), hdr, hdr + 8u );
		png.insert( png.end(), payload.begin(), payload.end() );
		uint32_t crc = engine::core::resources::checksumUpdate( 0u, tag, 4u );
		crc = engine::core::resources::checksumUpdate( crc, payload.data(), payload.size() );
		uint8_t crcBuf[4]{};
		cooker_detail::storeBe32( crcBuf, crc );
		png.insert( png.end(), crcBuf, crcBuf + 4u );
	};

	std::array<uint8_t, 13> ihdr{};
	cooker_detail::storeBe32( ihdr.data() + 0u, width );
	cooker_detail::storeBe32( ihdr.data() + 4u, height );
	ihdr[8] = 8u;
	ihdr[9] = 6u; // RGBA8
	ihdr[10] = 0u;
	ihdr[11] = 0u;
	ihdr[12] = 0u;
	appendChunk( "IHDR", ihdr );
	appendChunk( "IDAT", compressed.value() );
	appendChunk( "IEND", {} );
	return cookFrontendOk<std::vector<uint8_t>>( std::move( png ) );
}

[[nodiscard]] inline CookFrontendResult<DecodedImageRgba> decodePpmRgba( std::span<const uint8_t> raw,
																		 uint32_t maxDim = 16384u ) {
	size_t idx = 0u;
	const size_t n = raw.size();
	auto isWs = []( uint8_t c ) noexcept { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
	auto nextToken = [&]() -> std::string {
		while ( idx < n ) {
			if ( raw[idx] == '#' ) {
				while ( idx < n && raw[idx] != '\n' ) {
					++idx;
				}
			} else if ( isWs( raw[idx] ) ) {
				++idx;
			} else {
				break;
			}
		}
		const size_t start = idx;
		while ( idx < n && !isWs( raw[idx] ) && raw[idx] != '#' ) {
			++idx;
		}
		return std::string( reinterpret_cast<const char*>( raw.data() + start ), idx - start );
	};
	auto parseU32 = []( const std::string& tok, uint32_t& out ) noexcept -> bool {
		if ( tok.empty() ) {
			return false;
		}
		const auto [p, ec] = std::from_chars( tok.data(), tok.data() + tok.size(), out );
		return ec == std::errc{} && p == tok.data() + tok.size();
	};

	const std::string magic = nextToken();
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t maxval = 0u;
	if ( !parseU32( nextToken(), width ) || !parseU32( nextToken(), height ) || !parseU32( nextToken(), maxval ) ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::ParseError, "ppm",
												  "malformed PPM header" );
	}
	if ( width == 0u || height == 0u || width > maxDim || height > maxDim || maxval == 0u || maxval > 255u ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, "ppm",
												  "unsupported PPM dimensions or maxval" );
	}

	DecodedImageRgba img{};
	img.width = width;
	img.height = height;
	const size_t pixels = static_cast<size_t>( width ) * static_cast<size_t>( height );
	img.rgba.resize( pixels * 4u );

	if ( magic == "P6" ) {
		if ( idx < n && isWs( raw[idx] ) ) {
			++idx;
		}
		if ( idx + pixels * 3u > n ) {
			return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "ppm",
													  "truncated P6 PPM payload" );
		}
		for ( size_t i = 0u; i < pixels; ++i ) {
			img.rgba[i * 4u + 0u] = raw[idx + i * 3u + 0u];
			img.rgba[i * 4u + 1u] = raw[idx + i * 3u + 1u];
			img.rgba[i * 4u + 2u] = raw[idx + i * 3u + 2u];
			img.rgba[i * 4u + 3u] = 255u;
		}
	} else if ( magic == "P3" ) {
		for ( size_t i = 0u; i < pixels; ++i ) {
			uint32_t r = 0u;
			uint32_t g = 0u;
			uint32_t b = 0u;
			if ( !parseU32( nextToken(), r ) || !parseU32( nextToken(), g ) || !parseU32( nextToken(), b ) ||
				 r > 255u || g > 255u || b > 255u ) {
				return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "ppm",
														  "malformed or truncated P3 PPM pixel" );
			}
			img.rgba[i * 4u + 0u] = static_cast<uint8_t>( r );
			img.rgba[i * 4u + 1u] = static_cast<uint8_t>( g );
			img.rgba[i * 4u + 2u] = static_cast<uint8_t>( b );
			img.rgba[i * 4u + 3u] = 255u;
		}
	} else {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, "ppm",
												  "unsupported PPM magic: '" + magic + "'" );
	}
	return cookFrontendOk<DecodedImageRgba>( std::move( img ) );
}

[[nodiscard]] inline CookFrontendResult<DecodedImageRgba> decodeRawRgba( std::span<const uint8_t> raw,
																		 uint32_t widthHint = 0u,
																		 uint32_t heightHint = 0u ) {
	uint32_t w = widthHint;
	uint32_t h = heightHint;
	if ( w == 0u || h == 0u ) {
		const uint32_t side = static_cast<uint32_t>( std::llround( std::sqrt( static_cast<double>( raw.size() / 4u ) ) ) );
		w = side;
		h = side;
	}
	if ( w == 0u || h == 0u || static_cast<uint64_t>( w ) * static_cast<uint64_t>( h ) * 4ull != raw.size() ) {
		return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::CorruptData, "raw",
												  "RAW RGBA byte length mismatch" );
	}
	DecodedImageRgba img{};
	img.width = w;
	img.height = h;
	img.rgba.assign( raw.begin(), raw.end() );
	return cookFrontendOk<DecodedImageRgba>( std::move( img ) );
}

[[nodiscard]] inline CookFrontendResult<DecodedImageRgba>
decodeTextureFile( const std::filesystem::path& path, const AssetCookerFrontendsConfig& cfg = {},
				   uint32_t rawWidthHint = 0u, uint32_t rawHeightHint = 0u ) {
	auto rawRes = cooker_detail::readFileBytes( path );
	if ( !rawRes ) {
		return cookFrontendErr<DecodedImageRgba>( std::move( rawRes ).error() );
	}
	std::string ext = path.extension().string();
	std::transform( ext.begin(), ext.end(), ext.begin(),
					[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
	if ( ext == ".png" ) {
		return decodePngRgba( rawRes.value(), cfg );
	}
	if ( ext == ".ppm" ) {
		return decodePpmRgba( rawRes.value(), cfg.maxPngDimension );
	}
	if ( ext == ".raw" || ext == ".rgba" ) {
		return decodeRawRgba( rawRes.value(), rawWidthHint, rawHeightHint );
	}
	return cookFrontendErr<DecodedImageRgba>( CookFrontendErrorCode::UnsupportedFormat, path.string(),
											  "unsupported texture extension: " + ext );
}

[[nodiscard]] inline CookFrontendResult<std::vector<CookedMipData>>
generateMipPyramid( uint32_t width, uint32_t height, std::span<const uint8_t> rgba,
					CookMipFilter filter = CookMipFilter::Kaiser, bool srgb = true, uint32_t kaiserRadius = 3u,
					double kaiserBeta = 4.0 ) {
	if ( width == 0u || height == 0u ||
		 rgba.size() != static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u ) {
		return cookFrontendErr<std::vector<CookedMipData>>( CookFrontendErrorCode::InvalidArgument, "mips",
															"invalid base texture dimensions or RGBA buffer" );
	}

	std::vector<CookedMipData> mips;
	mips.push_back( CookedMipData{ width, height, std::vector<uint8_t>( rgba.begin(), rgba.end() ) } );

	const auto& srgbLut = cooker_detail::srgbToLinearTable();
	const auto kaiserTaps = cooker_detail::computeKaiserSincWeights( kaiserRadius, kaiserBeta );
	const int halfK = static_cast<int>( kaiserTaps.size() / 2u );

	uint32_t curW = width;
	uint32_t curH = height;
	std::vector<double> curLin( static_cast<size_t>( curW ) * static_cast<size_t>( curH ) * 4u, 0.0 );
	for ( size_t i = 0u; i < static_cast<size_t>( curW ) * static_cast<size_t>( curH ); ++i ) {
		const size_t b = i * 4u;
		if ( srgb ) {
			curLin[b + 0u] = srgbLut[rgba[b + 0u]];
			curLin[b + 1u] = srgbLut[rgba[b + 1u]];
			curLin[b + 2u] = srgbLut[rgba[b + 2u]];
		} else {
			curLin[b + 0u] = static_cast<double>( rgba[b + 0u] ) / 255.0;
			curLin[b + 1u] = static_cast<double>( rgba[b + 1u] ) / 255.0;
			curLin[b + 2u] = static_cast<double>( rgba[b + 2u] ) / 255.0;
		}
		curLin[b + 3u] = static_cast<double>( rgba[b + 3u] ) / 255.0;
	}

	while ( curW > 1u || curH > 1u ) {
		const uint32_t nextW = std::max<uint32_t>( 1u, curW / 2u );
		const uint32_t nextH = std::max<uint32_t>( 1u, curH / 2u );
		std::vector<double> nextLin( static_cast<size_t>( nextW ) * static_cast<size_t>( nextH ) * 4u, 0.0 );

		if ( filter == CookMipFilter::Kaiser && curW >= 4u && curH >= 4u ) {
			std::vector<double> tmp( static_cast<size_t>( nextW ) * static_cast<size_t>( curH ) * 4u, 0.0 );
			for ( uint32_t y = 0u; y < curH; ++y ) {
				const size_t rowSrc = static_cast<size_t>( y ) * curW;
				const size_t rowDst = static_cast<size_t>( y ) * nextW;
				for ( uint32_t x = 0u; x < nextW; ++x ) {
					const int baseX = static_cast<int>( x ) * 2;
					double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
					for ( size_t ti = 0u; ti < kaiserTaps.size(); ++ti ) {
						const int sx =
							std::clamp( baseX + static_cast<int>( ti ) - halfK + 1, 0, static_cast<int>( curW ) - 1 );
						const size_t si = ( rowSrc + static_cast<size_t>( sx ) ) * 4u;
						const double w = kaiserTaps[ti];
						r += curLin[si + 0u] * w;
						g += curLin[si + 1u] * w;
						b += curLin[si + 2u] * w;
						a += curLin[si + 3u] * w;
					}
					const size_t di = ( rowDst + x ) * 4u;
					tmp[di + 0u] = std::clamp( r, 0.0, 1.0 );
					tmp[di + 1u] = std::clamp( g, 0.0, 1.0 );
					tmp[di + 2u] = std::clamp( b, 0.0, 1.0 );
					tmp[di + 3u] = std::clamp( a, 0.0, 1.0 );
				}
			}
			for ( uint32_t y = 0u; y < nextH; ++y ) {
				const int baseY = static_cast<int>( y ) * 2;
				for ( uint32_t x = 0u; x < nextW; ++x ) {
					double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
					for ( size_t ti = 0u; ti < kaiserTaps.size(); ++ti ) {
						const int sy =
							std::clamp( baseY + static_cast<int>( ti ) - halfK + 1, 0, static_cast<int>( curH ) - 1 );
						const size_t si = ( static_cast<size_t>( sy ) * nextW + x ) * 4u;
						const double w = kaiserTaps[ti];
						r += tmp[si + 0u] * w;
						g += tmp[si + 1u] * w;
						b += tmp[si + 2u] * w;
						a += tmp[si + 3u] * w;
					}
					const size_t di = ( static_cast<size_t>( y ) * nextW + x ) * 4u;
					nextLin[di + 0u] = std::clamp( r, 0.0, 1.0 );
					nextLin[di + 1u] = std::clamp( g, 0.0, 1.0 );
					nextLin[di + 2u] = std::clamp( b, 0.0, 1.0 );
					nextLin[di + 3u] = std::clamp( a, 0.0, 1.0 );
				}
			}
		} else {
			for ( uint32_t y = 0u; y < nextH; ++y ) {
				const uint32_t y0 = std::min( curH - 1u, y * 2u );
				const uint32_t y1 = std::min( curH - 1u, y * 2u + 1u );
				for ( uint32_t x = 0u; x < nextW; ++x ) {
					const uint32_t x0 = std::min( curW - 1u, x * 2u );
					const uint32_t x1 = std::min( curW - 1u, x * 2u + 1u );
					const size_t i00 = ( static_cast<size_t>( y0 ) * curW + x0 ) * 4u;
					const size_t i10 = ( static_cast<size_t>( y0 ) * curW + x1 ) * 4u;
					const size_t i01 = ( static_cast<size_t>( y1 ) * curW + x0 ) * 4u;
					const size_t i11 = ( static_cast<size_t>( y1 ) * curW + x1 ) * 4u;
					const size_t di = ( static_cast<size_t>( y ) * nextW + x ) * 4u;
					for ( size_t c = 0u; c < 4u; ++c ) {
						nextLin[di + c] = 0.25 * ( curLin[i00 + c] + curLin[i10 + c] + curLin[i01 + c] +
												   curLin[i11 + c] );
					}
				}
			}
		}

		std::vector<uint8_t> outBytes( static_cast<size_t>( nextW ) * static_cast<size_t>( nextH ) * 4u );
		for ( size_t i = 0u; i < static_cast<size_t>( nextW ) * static_cast<size_t>( nextH ); ++i ) {
			const size_t bi = i * 4u;
			if ( srgb ) {
				outBytes[bi + 0u] = cooker_detail::linearToSrgbU8( nextLin[bi + 0u] );
				outBytes[bi + 1u] = cooker_detail::linearToSrgbU8( nextLin[bi + 1u] );
				outBytes[bi + 2u] = cooker_detail::linearToSrgbU8( nextLin[bi + 2u] );
			} else {
				outBytes[bi + 0u] =
					static_cast<uint8_t>( std::clamp( std::lround( nextLin[bi + 0u] * 255.0 ), 0L, 255L ) );
				outBytes[bi + 1u] =
					static_cast<uint8_t>( std::clamp( std::lround( nextLin[bi + 1u] * 255.0 ), 0L, 255L ) );
				outBytes[bi + 2u] =
					static_cast<uint8_t>( std::clamp( std::lround( nextLin[bi + 2u] * 255.0 ), 0L, 255L ) );
			}
			outBytes[bi + 3u] =
				static_cast<uint8_t>( std::clamp( std::lround( nextLin[bi + 3u] * 255.0 ), 0L, 255L ) );
		}
		mips.push_back( CookedMipData{ nextW, nextH, std::move( outBytes ) } );
		curW = nextW;
		curH = nextH;
		curLin.swap( nextLin );
	}
	return cookFrontendOk<std::vector<CookedMipData>>( std::move( mips ) );
}

// ============================================================================
// Wavefront OBJ (.obj) Parser
// ============================================================================

[[nodiscard]] inline CookFrontendResult<RawMeshInput> parseObjText( std::string_view text,
																	std::string_view meshName ) {
	std::vector<Vec3f> rawV;
	std::vector<Vec2f> rawVt;
	std::vector<Vec3f> rawVn;

	struct ObjKey {
		int32_t v = -1;
		int32_t t = -1;
		int32_t n = -1;
		bool operator==( const ObjKey& ) const noexcept = default;
	};
	struct ObjKeyHash {
		size_t operator()( const ObjKey& k ) const noexcept {
			uint64_t h = static_cast<uint64_t>( static_cast<uint32_t>( k.v ) );
			h = ( h * 0x9e3779b97f4a7c15ull ) ^ static_cast<uint64_t>( static_cast<uint32_t>( k.t ) );
			h = ( h * 0xbf58476d1ce4e5b9ull ) ^ static_cast<uint64_t>( static_cast<uint32_t>( k.n ) );
			return static_cast<size_t>( h ^ ( h >> 31u ) );
		}
	};

	std::unordered_map<ObjKey, uint32_t, ObjKeyHash> vertMap;
	RawMeshInput out{};
	out.name = std::string( meshName );
	bool hasNormals = false;

	auto resolveIdx = []( std::string_view tok, size_t len, int32_t& resolved ) noexcept -> bool {
		if ( tok.empty() ) {
			resolved = -1;
			return true;
		}
		int64_t v = 0;
		const auto [ptr, ec] = std::from_chars( tok.data(), tok.data() + tok.size(), v );
		if ( ec != std::errc{} || ptr != tok.data() + tok.size() || v == 0 ) {
			return false;
		}
		const int64_t idx = ( v > 0 ) ? ( v - 1 ) : ( static_cast<int64_t>( len ) + v );
		if ( idx < 0 || static_cast<size_t>( idx ) >= len ) {
			return false;
		}
		resolved = static_cast<int32_t>( idx );
		return true;
	};

	size_t pos = 0u;
	std::vector<std::string_view> tokens;
	std::vector<uint32_t> faceVerts;

	while ( pos < text.size() ) {
		const size_t eol = text.find( '\n', pos );
		std::string_view line =
			( eol == std::string_view::npos ) ? text.substr( pos ) : text.substr( pos, eol - pos );
		pos = ( eol == std::string_view::npos ) ? text.size() : ( eol + 1u );
		if ( !line.empty() && line.back() == '\r' ) {
			line.remove_suffix( 1u );
		}
		while ( !line.empty() && ( line.front() == ' ' || line.front() == '\t' ) ) {
			line.remove_prefix( 1u );
		}
		if ( line.empty() || line.front() == '#' ) {
			continue;
		}

		tokens.clear();
		size_t cur = 0u;
		while ( cur < line.size() ) {
			while ( cur < line.size() && ( line[cur] == ' ' || line[cur] == '\t' ) ) {
				++cur;
			}
			const size_t s = cur;
			while ( cur < line.size() && line[cur] != ' ' && line[cur] != '\t' ) {
				++cur;
			}
			if ( cur > s ) {
				tokens.push_back( line.substr( s, cur - s ) );
			}
		}
		if ( tokens.empty() ) {
			continue;
		}
		const std::string_view tag = tokens[0];
		if ( tag == "v" && tokens.size() >= 4u ) {
			float x = 0.0f, y = 0.0f, z = 0.0f;
			if ( !cooker_detail::parseStrictFloatToken( tokens[1], x ) ||
				 !cooker_detail::parseStrictFloatToken( tokens[2], y ) ||
				 !cooker_detail::parseStrictFloatToken( tokens[3], z ) ) {
				return cookFrontendErr<RawMeshInput>( CookFrontendErrorCode::ParseError, out.name,
													  "invalid OBJ vertex position" );
			}
			rawV.push_back( Vec3f{ x, y, z } );
		} else if ( tag == "vt" && tokens.size() >= 3u ) {
			float u = 0.0f, v = 0.0f;
			if ( !cooker_detail::parseStrictFloatToken( tokens[1], u ) ||
				 !cooker_detail::parseStrictFloatToken( tokens[2], v ) ) {
				return cookFrontendErr<RawMeshInput>( CookFrontendErrorCode::ParseError, out.name,
													  "invalid OBJ texture coordinate" );
			}
			rawVt.push_back( Vec2f{ u, v } );
		} else if ( tag == "vn" && tokens.size() >= 4u ) {
			float nx = 0.0f, ny = 0.0f, nz = 0.0f;
			if ( !cooker_detail::parseStrictFloatToken( tokens[1], nx ) ||
				 !cooker_detail::parseStrictFloatToken( tokens[2], ny ) ||
				 !cooker_detail::parseStrictFloatToken( tokens[3], nz ) ) {
				return cookFrontendErr<RawMeshInput>( CookFrontendErrorCode::ParseError, out.name,
													  "invalid OBJ vertex normal" );
			}
			rawVn.push_back( cooker_detail::v3Norm( Vec3f{ nx, ny, nz } ) );
		} else if ( tag == "f" && tokens.size() >= 4u ) {
			faceVerts.clear();
			for ( size_t ti = 1u; ti < tokens.size(); ++ti ) {
				const std::string_view tok = tokens[ti];
				const size_t s1 = tok.find( '/' );
				const std::string_view vTok = ( s1 == std::string_view::npos ) ? tok : tok.substr( 0u, s1 );
				std::string_view tTok{};
				std::string_view nTok{};
				if ( s1 != std::string_view::npos ) {
					const size_t s2 = tok.find( '/', s1 + 1u );
					if ( s2 == std::string_view::npos ) {
						tTok = tok.substr( s1 + 1u );
					} else {
						tTok = tok.substr( s1 + 1u, s2 - s1 - 1u );
						nTok = tok.substr( s2 + 1u );
					}
				}
				int32_t vi = -1, uvi = -1, ni = -1;
				if ( vTok.empty() || !resolveIdx( vTok, rawV.size(), vi ) || !resolveIdx( tTok, rawVt.size(), uvi ) ||
					 !resolveIdx( nTok, rawVn.size(), ni ) || vi < 0 ) {
					return cookFrontendErr<RawMeshInput>( CookFrontendErrorCode::ParseError, out.name,
														  "OBJ face index out of range: '" + std::string( tok ) + "'" );
				}
				const ObjKey key{ vi, uvi, ni };
				auto it = vertMap.find( key );
				uint32_t outIdx = 0u;
				if ( it == vertMap.end() ) {
					outIdx = static_cast<uint32_t>( out.positions.size() );
					vertMap.emplace( key, outIdx );
					out.positions.push_back( rawV[static_cast<size_t>( vi )] );
					out.uvs.push_back( uvi >= 0 ? rawVt[static_cast<size_t>( uvi )] : Vec2f{ 0.0f, 0.0f } );
					if ( ni >= 0 ) {
						out.normals.push_back( rawVn[static_cast<size_t>( ni )] );
						hasNormals = true;
					} else {
						out.normals.push_back( Vec3f{ 0.0f, 0.0f, 1.0f } );
					}
				} else {
					outIdx = it->second;
				}
				faceVerts.push_back( outIdx );
			}
			for ( size_t k = 1u; k + 1u < faceVerts.size(); ++k ) {
				out.indices.push_back( faceVerts[0] );
				out.indices.push_back( faceVerts[k] );
				out.indices.push_back( faceVerts[k + 1u] );
			}
		}
	}

	if ( !hasNormals ) {
		out.normals.clear();
	}
	return cookFrontendOk<RawMeshInput>( std::move( out ) );
}

[[nodiscard]] inline CookFrontendResult<RawMeshInput> parseObjFile( const std::filesystem::path& path ) {
	auto rawRes = cooker_detail::readFileBytes( path );
	if ( !rawRes ) {
		return cookFrontendErr<RawMeshInput>( std::move( rawRes ).error() );
	}
	const std::string_view text( reinterpret_cast<const char*>( rawRes.value().data() ), rawRes.value().size() );
	return parseObjText( text, path.stem().string() );
}

// ============================================================================
// glTF 2.0 (.gltf / .glb) Parser (Strict RFC 8259 JSON + Binary Buffers)
// ============================================================================

namespace cooker_detail {

inline CookFrontendResult<std::vector<std::array<double, 4>>>
readGltfAccessor( const engine::core::ConfigObject& gltf, const std::vector<std::vector<uint8_t>>& buffers,
				  size_t accIndex, bool allowNormalized = true ) {
	const auto* accArrVal = gltf.find( "accessors" );
	const auto* bvArrVal = gltf.find( "bufferViews" );
	if ( !accArrVal || !accArrVal->isArray() || accIndex >= accArrVal->asArray().size() || !bvArrVal ||
		 !bvArrVal->isArray() ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::ParseError, "gltf",
																	"accessor index out of bounds" );
	}
	if ( !accArrVal->asArray()[accIndex].isObject() ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::ParseError, "gltf",
																	"glTF accessor entry is not an object" );
	}
	const auto& accObj = accArrVal->asArray()[accIndex].asObject();
	const auto* bvIdxVal = accObj.find( "bufferView" );
	const auto* compVal = accObj.find( "componentType" );
	const auto* typeVal = accObj.find( "type" );
	const auto* countVal = accObj.find( "count" );
	if ( !bvIdxVal || !bvIdxVal->isInt() || bvIdxVal->asInt() < 0 || !compVal || !compVal->isInt() || !typeVal ||
		 !typeVal->isString() || !countVal || !countVal->isInt() || countVal->asInt() < 0 ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::ParseError, "gltf",
																	"malformed glTF accessor definition" );
	}
	const size_t bvIdx = static_cast<size_t>( bvIdxVal->asInt() );
	if ( bvIdx >= bvArrVal->asArray().size() || !bvArrVal->asArray()[bvIdx].isObject() ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::ParseError, "gltf",
																	"bufferView index out of bounds" );
	}
	const auto& bvObj = bvArrVal->asArray()[bvIdx].asObject();
	const auto* bufIdxVal = bvObj.find( "buffer" );
	if ( !bufIdxVal || !bufIdxVal->isInt() || bufIdxVal->asInt() < 0 ||
		 static_cast<size_t>( bufIdxVal->asInt() ) >= buffers.size() ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::ParseError, "gltf",
																	"buffer index out of bounds" );
	}
	const auto& buf = buffers[static_cast<size_t>( bufIdxVal->asInt() )];
	const int64_t compType = compVal->asInt();
	size_t compBytes = 0u;
	switch ( compType ) {
		case 5120:
		case 5121:
			compBytes = 1u;
			break;
		case 5122:
		case 5123:
			compBytes = 2u;
			break;
		case 5125:
		case 5126:
			compBytes = 4u;
			break;
		default:
			return cookFrontendErr<std::vector<std::array<double, 4>>>(
				CookFrontendErrorCode::UnsupportedFormat, "gltf",
				"unsupported glTF componentType " + std::to_string( compType ) );
	}
	const std::string& typeStr = typeVal->asString();
	size_t numComps = 0u;
	if ( typeStr == "SCALAR" ) {
		numComps = 1u;
	} else if ( typeStr == "VEC2" ) {
		numComps = 2u;
	} else if ( typeStr == "VEC3" ) {
		numComps = 3u;
	} else if ( typeStr == "VEC4" ) {
		numComps = 4u;
	} else {
		return cookFrontendErr<std::vector<std::array<double, 4>>>(
			CookFrontendErrorCode::UnsupportedFormat, "gltf", "unsupported glTF accessor type " + typeStr );
	}

	const size_t count = static_cast<size_t>( countVal->asInt() );
	const size_t bvOff = ( bvObj.find( "byteOffset" ) && bvObj.find( "byteOffset" )->isInt() &&
						   bvObj.find( "byteOffset" )->asInt() >= 0 )
							 ? static_cast<size_t>( bvObj.find( "byteOffset" )->asInt() )
							 : 0u;
	const size_t accOff = ( accObj.find( "byteOffset" ) && accObj.find( "byteOffset" )->isInt() &&
							accObj.find( "byteOffset" )->asInt() >= 0 )
							  ? static_cast<size_t>( accObj.find( "byteOffset" )->asInt() )
							  : 0u;
	const size_t elemBytes = compBytes * numComps;
	const size_t stride = ( bvObj.find( "byteStride" ) && bvObj.find( "byteStride" )->isInt() &&
							bvObj.find( "byteStride" )->asInt() > 0 )
							  ? static_cast<size_t>( bvObj.find( "byteStride" )->asInt() )
							  : elemBytes;
	if ( stride < elemBytes ) {
		return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::CorruptData, "gltf",
																	"glTF bufferView byteStride < element size" );
	}
	const bool normalized = allowNormalized && accObj.find( "normalized" ) && accObj.find( "normalized" )->isBool() &&
							accObj.find( "normalized" )->asBool();

	std::vector<std::array<double, 4>> out;
	out.reserve( count );
	for ( size_t i = 0u; i < count; ++i ) {
		const size_t off = bvOff + accOff + i * stride;
		if ( off + elemBytes > buf.size() ) {
			return cookFrontendErr<std::vector<std::array<double, 4>>>( CookFrontendErrorCode::CorruptData, "gltf",
																		"glTF accessor read exceeds buffer size" );
		}
		std::array<double, 4> item{ 0.0, 0.0, 0.0, 0.0 };
		for ( size_t c = 0u; c < numComps; ++c ) {
			const uint8_t* ptr = buf.data() + off + c * compBytes;
			double val = 0.0;
			switch ( compType ) {
				case 5120: {
					int8_t v = 0;
					std::memcpy( &v, ptr, 1u );
					val = normalized ? std::max( static_cast<double>( v ) / 127.0, -1.0 ) : static_cast<double>( v );
					break;
				}
				case 5121: {
					uint8_t v = 0u;
					std::memcpy( &v, ptr, 1u );
					val = normalized ? ( static_cast<double>( v ) / 255.0 ) : static_cast<double>( v );
					break;
				}
				case 5122: {
					int16_t v = 0;
					std::memcpy( &v, ptr, 2u );
					val = normalized ? std::max( static_cast<double>( v ) / 32767.0, -1.0 ) : static_cast<double>( v );
					break;
				}
				case 5123: {
					uint16_t v = 0u;
					std::memcpy( &v, ptr, 2u );
					val = normalized ? ( static_cast<double>( v ) / 65535.0 ) : static_cast<double>( v );
					break;
				}
				case 5125: {
					uint32_t v = 0u;
					std::memcpy( &v, ptr, 4u );
					val = static_cast<double>( v );
					break;
				}
				case 5126: {
					float v = 0.0f;
					std::memcpy( &v, ptr, 4u );
					val = static_cast<double>( v );
					break;
				}
				default:
					break;
			}
			item[c] = val;
		}
		out.push_back( item );
	}
	return cookFrontendOk<std::vector<std::array<double, 4>>>( std::move( out ) );
}

} // namespace cooker_detail

[[nodiscard]] inline CookFrontendResult<ParsedGltfScene>
parseGltfOrGlbBytes( std::span<const uint8_t> raw, bool isGlb, const std::filesystem::path& baseDir,
					 std::string_view stem ) {
	std::string jsonText;
	std::optional<std::vector<uint8_t>> binChunk;

	if ( isGlb ) {
		if ( raw.size() < 12u || std::memcmp( raw.data(), "glTF", 4u ) != 0 ) {
			return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::ParseError, std::string( stem ),
													 "invalid GLB magic header" );
		}
		const uint32_t version = cooker_detail::loadLe32( raw.data() + 4u );
		const uint32_t totalLen = cooker_detail::loadLe32( raw.data() + 8u );
		if ( version != 2u || totalLen > raw.size() ) {
			return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::UnsupportedFormat, std::string( stem ),
													 "unsupported GLB version or truncated length" );
		}
		size_t cursor = 12u;
		while ( cursor + 8u <= totalLen ) {
			const uint32_t clen = cooker_detail::loadLe32( raw.data() + cursor );
			const uint32_t ctype = cooker_detail::loadLe32( raw.data() + cursor + 4u );
			cursor += 8u;
			if ( cursor + clen > totalLen ) {
				return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::CorruptData, std::string( stem ),
														 "truncated GLB chunk" );
			}
			if ( ctype == 0x4E4F534Au ) {
				jsonText.assign( reinterpret_cast<const char*>( raw.data() + cursor ), clen );
			} else if ( ctype == 0x004E4942u ) {
				binChunk.emplace( raw.data() + cursor, raw.data() + cursor + clen );
			}
			cursor += clen;
		}
		if ( jsonText.empty() ) {
			return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::ParseError, std::string( stem ),
													 "GLB missing JSON chunk" );
		}
	} else {
		jsonText.assign( reinterpret_cast<const char*>( raw.data() ), raw.size() );
	}

	auto parsedVal = engine::core::parseConfigJson( jsonText, std::string( stem ) );
	if ( !parsedVal || !parsedVal.value().isObject() ) {
		return cookFrontendErr<ParsedGltfScene>(
			CookFrontendErrorCode::ParseError, std::string( stem ),
			parsedVal ? "glTF root must be JSON object" : parsedVal.error().format() );
	}
	const auto& gltf = parsedVal.value().asObject();

	ParsedGltfScene scene{};
	std::vector<std::vector<uint8_t>> buffers;
	if ( const auto* bufsVal = gltf.find( "buffers" ); bufsVal && bufsVal->isArray() ) {
		const auto& bufsArr = bufsVal->asArray();
		for ( size_t bIdx = 0u; bIdx < bufsArr.size(); ++bIdx ) {
			const auto& bObj = bufsArr[bIdx].asObject();
			const auto* uriVal = bObj.find( "uri" );
			if ( !uriVal || uriVal->isNull() ) {
				if ( bIdx == 0u && binChunk.has_value() ) {
					buffers.push_back( *binChunk );
				} else {
					return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::ParseError, std::string( stem ),
															 "glTF buffer missing URI and BIN chunk" );
				}
			} else if ( uriVal->isString() ) {
				const std::string& uri = uriVal->asString();
				if ( uri.rfind( "data:", 0u ) == 0u ) {
					const size_t comma = uri.find( ',' );
					if ( comma == std::string::npos ) {
						return cookFrontendErr<ParsedGltfScene>( CookFrontendErrorCode::ParseError, std::string( stem ),
																 "malformed glTF data URI" );
					}
					auto dec = cooker_detail::decodeBase64( std::string_view( uri ).substr( comma + 1u ) );
					if ( !dec ) {
						return cookFrontendErr<ParsedGltfScene>( std::move( dec ).error() );
					}
					buffers.push_back( std::move( dec ).value() );
				} else {
					std::error_code ec;
					const std::filesystem::path bpath = std::filesystem::weakly_canonical( baseDir / uri, ec );
					scene.externalDependencies.push_back( bpath );
					auto bytes = cooker_detail::readFileBytes( bpath );
					if ( !bytes ) {
						return cookFrontendErr<ParsedGltfScene>( std::move( bytes ).error() );
					}
					buffers.push_back( std::move( bytes ).value() );
				}
			}
		}
	}

	const engine::core::ConfigArray* imagesArr =
		( gltf.find( "images" ) && gltf.find( "images" )->isArray() ) ? &gltf.find( "images" )->asArray() : nullptr;
	const engine::core::ConfigArray* texturesArr = ( gltf.find( "textures" ) && gltf.find( "textures" )->isArray() )
													   ? &gltf.find( "textures" )->asArray()
													   : nullptr;

	auto resolveTexPath = [&]( const engine::core::ConfigValue* texInfo ) -> std::optional<std::filesystem::path> {
		if ( !texInfo || !texInfo->isObject() || !texturesArr || !imagesArr ) {
			return std::nullopt;
		}
		const auto* idxVal = texInfo->asObject().find( "index" );
		if ( !idxVal || !idxVal->isInt() ) {
			return std::nullopt;
		}
		const size_t tIdx = static_cast<size_t>( idxVal->asInt() );
		if ( tIdx >= texturesArr->size() ) {
			return std::nullopt;
		}
		const auto* srcVal = ( *texturesArr )[tIdx].asObject().find( "source" );
		if ( !srcVal || !srcVal->isInt() ) {
			return std::nullopt;
		}
		const size_t srcIdx = static_cast<size_t>( srcVal->asInt() );
		if ( srcIdx >= imagesArr->size() ) {
			return std::nullopt;
		}
		const auto* uriVal = ( *imagesArr )[srcIdx].asObject().find( "uri" );
		if ( uriVal && uriVal->isString() && uriVal->asString().rfind( "data:", 0u ) != 0u ) {
			std::error_code ec;
			const std::filesystem::path p = std::filesystem::weakly_canonical( baseDir / uriVal->asString(), ec );
			scene.externalDependencies.push_back( p );
			return p;
		}
		return std::nullopt;
	};

	if ( const auto* matsVal = gltf.find( "materials" ); matsVal && matsVal->isArray() ) {
		const auto& matsArr = matsVal->asArray();
		for ( size_t mIdx = 0u; mIdx < matsArr.size(); ++mIdx ) {
			const auto& mObj = matsArr[mIdx].asObject();
			RawMaterialInput mat{};
			mat.name = ( mObj.find( "name" ) && mObj.find( "name" )->isString() )
						   ? mObj.find( "name" )->asString()
						   : ( std::string( stem ) + "_mat_" + std::to_string( mIdx ) );
			if ( const auto* ds = mObj.find( "doubleSided" ); ds && ds->isBool() && ds->asBool() ) {
				mat.flags |= kMatFlagDoubleSided;
			}
			if ( const auto* am = mObj.find( "alphaMode" ); am && am->isString() && am->asString() == "MASK" ) {
				mat.flags |= kMatFlagAlphaCutout;
			}
			if ( const auto* pbrVal = mObj.find( "pbrMetallicRoughness" ); pbrVal && pbrVal->isObject() ) {
				const auto& pbr = pbrVal->asObject();
				if ( const auto* bcVal = pbr.find( "baseColorFactor" );
					 bcVal && bcVal->isArray() && bcVal->asArray().size() == 4u ) {
					for ( size_t c = 0u; c < 4u; ++c ) {
						mat.baseColor[c] = static_cast<float>( bcVal->asArray()[c].asNumber() );
					}
				}
				if ( const auto* rf = pbr.find( "roughnessFactor" ); rf && rf->isNumber() ) {
					mat.roughness = static_cast<float>( rf->asNumber() );
				}
				if ( const auto* mf = pbr.find( "metallicFactor" ); mf && mf->isNumber() ) {
					mat.metallic = static_cast<float>( mf->asNumber() );
				}
				mat.albedoPath = resolveTexPath( pbr.find( "baseColorTexture" ) );
			}
			mat.normalPath = resolveTexPath( mObj.find( "normalTexture" ) );
			scene.materials.push_back( std::move( mat ) );
		}
	}

	const engine::core::ConfigArray* nodesArr =
		( gltf.find( "nodes" ) && gltf.find( "nodes" )->isArray() ) ? &gltf.find( "nodes" )->asArray() : nullptr;
	std::unordered_map<size_t, cooker_detail::Mat4f> nodeWorld;

	auto walkNode = [&]( auto&& self, size_t nIdx, const cooker_detail::Mat4f& parentM ) -> void {
		if ( !nodesArr || nIdx >= nodesArr->size() ) {
			return;
		}
		const auto& nodeObj = ( *nodesArr )[nIdx].asObject();
		cooker_detail::Mat4f localM = cooker_detail::mat4Identity();
		if ( const auto* matVal = nodeObj.find( "matrix" );
			 matVal && matVal->isArray() && matVal->asArray().size() == 16u ) {
			for ( size_t i = 0u; i < 16u; ++i ) {
				localM[i] = static_cast<float>( matVal->asArray()[i].asNumber() );
			}
		} else {
			std::array<float, 3> t{ 0.0f, 0.0f, 0.0f };
			std::array<float, 4> r{ 0.0f, 0.0f, 0.0f, 1.0f };
			std::array<float, 3> s{ 1.0f, 1.0f, 1.0f };
			if ( const auto* tv = nodeObj.find( "translation" ); tv && tv->isArray() && tv->asArray().size() == 3u ) {
				for ( size_t i = 0u; i < 3u; ++i ) {
					t[i] = static_cast<float>( tv->asArray()[i].asNumber() );
				}
			}
			if ( const auto* rv = nodeObj.find( "rotation" ); rv && rv->isArray() && rv->asArray().size() == 4u ) {
				for ( size_t i = 0u; i < 4u; ++i ) {
					r[i] = static_cast<float>( rv->asArray()[i].asNumber() );
				}
			}
			if ( const auto* sv = nodeObj.find( "scale" ); sv && sv->isArray() && sv->asArray().size() == 3u ) {
				for ( size_t i = 0u; i < 3u; ++i ) {
					s[i] = static_cast<float>( sv->asArray()[i].asNumber() );
				}
			}
			localM = cooker_detail::mat4FromTrs( t, r, s );
		}
		const cooker_detail::Mat4f worldM = cooker_detail::mat4Mul( parentM, localM );
		nodeWorld[nIdx] = worldM;
		if ( const auto* chVal = nodeObj.find( "children" ); chVal && chVal->isArray() ) {
			for ( size_t ci = 0u; ci < chVal->asArray().size(); ++ci ) {
				if ( chVal->asArray()[ci].isInt() ) {
					self( self, static_cast<size_t>( chVal->asArray()[ci].asInt() ), worldM );
				}
			}
		}
	};

	if ( const auto* scenesVal = gltf.find( "scenes" );
		 scenesVal && scenesVal->isArray() && !scenesVal->asArray().empty() ) {
		const size_t scIdx = ( gltf.find( "scene" ) && gltf.find( "scene" )->isInt() )
								 ? static_cast<size_t>( gltf.find( "scene" )->asInt() )
								 : 0u;
		if ( scIdx < scenesVal->asArray().size() ) {
			const auto& scObj = scenesVal->asArray()[scIdx].asObject();
			if ( const auto* rnVal = scObj.find( "nodes" ); rnVal && rnVal->isArray() ) {
				for ( size_t i = 0u; i < rnVal->asArray().size(); ++i ) {
					if ( rnVal->asArray()[i].isInt() ) {
						walkNode( walkNode, static_cast<size_t>( rnVal->asArray()[i].asInt() ),
								  cooker_detail::mat4Identity() );
					}
				}
			}
		}
	} else if ( nodesArr ) {
		for ( size_t i = 0u; i < nodesArr->size(); ++i ) {
			if ( nodeWorld.find( i ) == nodeWorld.end() ) {
				walkNode( walkNode, i, cooker_detail::mat4Identity() );
			}
		}
	}

	std::unordered_map<size_t, std::vector<std::pair<std::string, cooker_detail::Mat4f>>> meshInstances;
	if ( nodesArr ) {
		for ( size_t nIdx = 0u; nIdx < nodesArr->size(); ++nIdx ) {
			const auto& nodeObj = ( *nodesArr )[nIdx].asObject();
			if ( const auto* mVal = nodeObj.find( "mesh" ); mVal && mVal->isInt() ) {
				const size_t meshId = static_cast<size_t>( mVal->asInt() );
				const std::string nodeName = ( nodeObj.find( "name" ) && nodeObj.find( "name" )->isString() )
												 ? nodeObj.find( "name" )->asString()
												 : ( "node_" + std::to_string( nIdx ) );
				const auto it = nodeWorld.find( nIdx );
				meshInstances[meshId].push_back(
					{ nodeName, ( it != nodeWorld.end() ) ? it->second : cooker_detail::mat4Identity() } );
			}
		}
	}

	if ( const auto* meshesVal = gltf.find( "meshes" ); meshesVal && meshesVal->isArray() ) {
		const auto& meshesArr = meshesVal->asArray();
		for ( size_t mIdx = 0u; mIdx < meshesArr.size(); ++mIdx ) {
			const auto& mObj = meshesArr[mIdx].asObject();
			const std::string mName = ( mObj.find( "name" ) && mObj.find( "name" )->isString() )
										  ? mObj.find( "name" )->asString()
										  : ( std::string( stem ) + "_mesh_" + std::to_string( mIdx ) );
			std::vector<std::pair<std::string, cooker_detail::Mat4f>> insts;
			if ( auto it = meshInstances.find( mIdx ); it != meshInstances.end() ) {
				insts = it->second;
			} else {
				insts.push_back( { mName, cooker_detail::mat4Identity() } );
			}
			const auto* primsVal = mObj.find( "primitives" );
			if ( !primsVal || !primsVal->isArray() ) {
				continue;
			}
			const auto& primsArr = primsVal->asArray();
			for ( const auto& [instName, worldM] : insts ) {
				for ( size_t pIdx = 0u; pIdx < primsArr.size(); ++pIdx ) {
					const auto& prim = primsArr[pIdx].asObject();
					const int64_t mode =
						( prim.find( "mode" ) && prim.find( "mode" )->isInt() ) ? prim.find( "mode" )->asInt() : 4;
					if ( mode != 4 ) {
						continue;
					}
					const auto* attrsVal = prim.find( "attributes" );
					if ( !attrsVal || !attrsVal->isObject() ) {
						continue;
					}
					const auto& attrs = attrsVal->asObject();
					const auto* posAcc = attrs.find( "POSITION" );
					if ( !posAcc || !posAcc->isInt() ) {
						continue;
					}
					auto rawPos =
						cooker_detail::readGltfAccessor( gltf, buffers, static_cast<size_t>( posAcc->asInt() ), true );
					if ( !rawPos ) {
						return cookFrontendErr<ParsedGltfScene>( std::move( rawPos ).error() );
					}

					RawMeshInput mesh{};
					const std::string suffix = ( insts.size() == 1u && primsArr.size() == 1u )
												   ? std::string{}
												   : ( "_" + instName + "_p" + std::to_string( pIdx ) );
					mesh.name = mName + suffix;
					mesh.positions.reserve( rawPos.value().size() );
					for ( const auto& p : rawPos.value() ) {
						mesh.positions.push_back( cooker_detail::mat4TransformPoint(
							worldM, Vec3f{ static_cast<float>( p[0] ), static_cast<float>( p[1] ),
										   static_cast<float>( p[2] ) } ) );
					}

					if ( const auto* nAcc = attrs.find( "NORMAL" ); nAcc && nAcc->isInt() ) {
						auto rawN = cooker_detail::readGltfAccessor( gltf, buffers,
																	 static_cast<size_t>( nAcc->asInt() ), true );
						if ( !rawN ) {
							return cookFrontendErr<ParsedGltfScene>( std::move( rawN ).error() );
						}
						mesh.normals.reserve( rawN.value().size() );
						for ( const auto& nv : rawN.value() ) {
							mesh.normals.push_back( cooker_detail::mat4TransformNormal(
								worldM, Vec3f{ static_cast<float>( nv[0] ), static_cast<float>( nv[1] ),
											   static_cast<float>( nv[2] ) } ) );
						}
					}

					if ( const auto* uvAcc = attrs.find( "TEXCOORD_0" ); uvAcc && uvAcc->isInt() ) {
						auto rawUv = cooker_detail::readGltfAccessor( gltf, buffers,
																	  static_cast<size_t>( uvAcc->asInt() ), true );
						if ( !rawUv ) {
							return cookFrontendErr<ParsedGltfScene>( std::move( rawUv ).error() );
						}
						mesh.uvs.reserve( rawUv.value().size() );
						for ( const auto& uv : rawUv.value() ) {
							mesh.uvs.push_back( Vec2f{ static_cast<float>( uv[0] ), static_cast<float>( uv[1] ) } );
						}
					}

					if ( const auto* tgAcc = attrs.find( "TANGENT" ); tgAcc && tgAcc->isInt() ) {
						auto rawTg = cooker_detail::readGltfAccessor( gltf, buffers,
																	  static_cast<size_t>( tgAcc->asInt() ), true );
						if ( !rawTg ) {
							return cookFrontendErr<ParsedGltfScene>( std::move( rawTg ).error() );
						}
						mesh.tangents.reserve( rawTg.value().size() );
						for ( const auto& tg : rawTg.value() ) {
							const Vec3f tn = cooker_detail::mat4TransformNormal(
								worldM, Vec3f{ static_cast<float>( tg[0] ), static_cast<float>( tg[1] ),
											   static_cast<float>( tg[2] ) } );
							mesh.tangents.push_back( Vec4f{ tn.x, tn.y, tn.z, static_cast<float>( tg[3] ) } );
						}
					}

					if ( const auto* idxAcc = prim.find( "indices" ); idxAcc && idxAcc->isInt() ) {
						auto rawIdx = cooker_detail::readGltfAccessor( gltf, buffers,
																	   static_cast<size_t>( idxAcc->asInt() ), false );
						if ( !rawIdx ) {
							return cookFrontendErr<ParsedGltfScene>( std::move( rawIdx ).error() );
						}
						mesh.indices.reserve( rawIdx.value().size() );
						for ( const auto& iv : rawIdx.value() ) {
							mesh.indices.push_back( static_cast<uint32_t>( iv[0] ) );
						}
					} else {
						mesh.indices.resize( mesh.positions.size() );
						std::iota( mesh.indices.begin(), mesh.indices.end(), 0u );
					}

					if ( const auto* matIdx = prim.find( "material" );
						 matIdx && matIdx->isInt() && matIdx->asInt() >= 0 ) {
						mesh.materialIndex = static_cast<uint32_t>( matIdx->asInt() );
					}
					scene.meshes.push_back( std::move( mesh ) );
				}
			}
		}
	}

	return cookFrontendOk<ParsedGltfScene>( std::move( scene ) );
}

[[nodiscard]] inline CookFrontendResult<ParsedGltfScene>
parseGltfOrGlbFile( const std::filesystem::path& path ) {
	auto rawRes = cooker_detail::readFileBytes( path );
	if ( !rawRes ) {
		return cookFrontendErr<ParsedGltfScene>( std::move( rawRes ).error() );
	}
	std::string ext = path.extension().string();
	std::transform( ext.begin(), ext.end(), ext.begin(),
					[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
	return parseGltfOrGlbBytes( rawRes.value(), ext == ".glb", path.parent_path(), path.stem().string() );
}

// ============================================================================
// Static Resource Table Compiler (ORR1 Binary + C++20/Metal Header Emitter)
// Full parity with OrraMetal/Resources/compile.py
// ============================================================================

class StaticResourceCompiler {
	static const std::unordered_set<std::string_view>& reservedKeywords() {
		static const std::unordered_set<std::string_view> kSet = {
			"alignas",	"alignof",		"and",		   "and_eq",	  "asm",		   "auto",		 "bitand",
			"bitor",	"bool",			"break",	   "case",		  "catch",		   "char",		 "char8_t",
			"char16_t", "char32_t",		"class",	   "compl",		  "concept",	   "const",		 "consteval",
			"constexpr", "constinit",	"const_cast",  "continue",	  "co_await",	   "co_return",	 "co_yield",
			"decltype", "default",		"delete",	   "do",		  "double",		   "dynamic_cast", "else",
			"enum",		"explicit",		"export",	   "extern",	  "false",		   "float",		 "for",
			"friend",	"goto",			"if",		   "inline",	  "int",		   "long",		 "mutable",
			"namespace", "new",			"noexcept",	   "not",		  "not_eq",		   "nullptr",	 "operator",
			"or",		"or_eq",		"private",	   "protected",	  "public",		   "register",	 "reinterpret_cast",
			"requires", "return",		"short",	   "signed",	  "sizeof",		   "static",	 "static_assert",
			"static_cast", "struct",	"switch",	   "template",	  "this",		   "thread_local", "throw",
			"true",		"try",			"typedef",	   "typeid",	  "typename",	   "union",		 "unsigned",
			"using",	"virtual",		"void",		   "volatile",	  "wchar_t",	   "while",		 "xor",
			"xor_eq",	"all",			"find",		   "records",	  "sortedKeys",	   "schema",	 "Data",
			"Resource", "Uuid",			"Instance",	   "uint32_t",	  "int32_t",	   "float3",	 "simd_float3",
			"YES",		"NO",			"NULL",		   "EOF",
		};
		return kSet;
	}

	static bool isValidIdentifier( std::string_view s ) noexcept {
		if ( s.empty() || s.size() > 63u ) {
			return false;
		}
		if ( !std::isalpha( static_cast<unsigned char>( s[0] ) ) ) {
			return false;
		}
		if ( s.find( "__" ) != std::string_view::npos ) {
			return false;
		}
		for ( const unsigned char ch : s ) {
			if ( !std::isalnum( ch ) && ch != '_' ) {
				return false;
			}
		}
		return reservedKeywords().find( s ) == reservedKeywords().end();
	}

	static std::optional<StaticResourceFieldKind> parseFieldKind( std::string_view s ) noexcept {
		if ( s == "uint" ) {
			return StaticResourceFieldKind::Uint;
		}
		if ( s == "int" ) {
			return StaticResourceFieldKind::Int;
		}
		if ( s == "float" ) {
			return StaticResourceFieldKind::Float;
		}
		if ( s == "bool" ) {
			return StaticResourceFieldKind::Bool;
		}
		if ( s == "uuid" ) {
			return StaticResourceFieldKind::UuidKind;
		}
		if ( s == "float3" ) {
			return StaticResourceFieldKind::Float3;
		}
		return std::nullopt;
	}

	static std::string uuidCppExpr( const Uuid& u ) {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out = "Uuid{{";
		for ( size_t i = 0u; i < 16u; ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			out.append( "0x" );
			out.push_back( kHex[( u.bytes[i] >> 4u ) & 0x0Fu] );
			out.push_back( kHex[u.bytes[i] & 0x0Fu] );
		}
		out.append( "}}" );
		return out;
	}

	static std::string floatCppExpr( float f ) {
		char buf[64]{};
#if defined( __APPLE__ )
		std::snprintf( buf, sizeof( buf ), "%a", static_cast<double>( f ) );
#else
		std::snprintf( buf, sizeof( buf ), "%a", static_cast<double>( f ) );
#endif
		return std::string( buf ) + "f";
	}

	static CookFrontendResult<float> validateScalarFloat( const engine::core::ConfigValue& val,
														  std::string_view ctx ) {
		if ( !val.isNumber() ) {
			return cookFrontendErr<float>( CookFrontendErrorCode::ValidationFailed, std::string( ctx ),
										   "expected finite numeric float" );
		}
		const double d = val.asNumber();
		if ( !std::isfinite( d ) || std::abs( d ) > 3.4028234663852886e38 ) {
			return cookFrontendErr<float>( CookFrontendErrorCode::ValidationFailed, std::string( ctx ),
										   "float out of IEEE-754 single-precision range" );
		}
		const float f = static_cast<float>( d );
		if ( d != 0.0 && f == 0.0f ) {
			return cookFrontendErr<float>( CookFrontendErrorCode::ValidationFailed, std::string( ctx ),
										   "float underflow to zero" );
		}
		return cookFrontendOk<float>( f );
	}

public:
	[[nodiscard]] static CookFrontendResult<CompiledStaticResource>
	compileFromJson( std::string_view jsonText, std::string_view sourceName,
					 std::unordered_map<Uuid, std::string, engine::core::UuidHash>& usedUuids,
					 const AssetCookerFrontendsConfig& cfg = {} ) {
		if ( !cfg.enabled ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::Disabled,
															std::string( sourceName ),
															"asset cooker frontends disabled" );
		}
		auto parsed = engine::core::parseConfigJson( jsonText, sourceName );
		if ( !parsed || !parsed.value().isObject() ) {
			return cookFrontendErr<CompiledStaticResource>(
				CookFrontendErrorCode::ParseError, std::string( sourceName ),
				parsed ? "static resource root must be a JSON object" : parsed.error().format() );
		}
		const auto& root = parsed.value().asObject();

		for ( size_t i = 0u; i < root.size(); ++i ) {
			const auto& k = root.memberAt( i ).key;
			if ( k != "version" && k != "name" && k != "fields" && k != "resources" && k != "portable" &&
				 k != "about" && k != "metal" ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																std::string( sourceName ),
																"unexpected top-level key '" + k + "'" );
			}
		}

		const auto* verVal = root.find( "version" );
		const auto* nameVal = root.find( "name" );
		const auto* fieldsVal = root.find( "fields" );
		const auto* recsVal = root.find( "resources" );
		if ( !verVal || !nameVal || !fieldsVal || !recsVal ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
															std::string( sourceName ),
															"expected version, name, fields and resources" );
		}
		if ( !verVal->isInt() || verVal->asInt() != 1 ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
															std::string( sourceName ), "invalid resource version" );
		}
		if ( !nameVal->isString() || !isValidIdentifier( nameVal->asString() ) ||
			 !std::isupper( static_cast<unsigned char>( nameVal->asString()[0] ) ) ) {
			return cookFrontendErr<CompiledStaticResource>(
				CookFrontendErrorCode::ValidationFailed, std::string( sourceName ),
				"invalid collection name (must start with uppercase ASCII letter and be valid C++ identifier)" );
		}
		const std::string colName = nameVal->asString();

		bool portable = false;
		if ( const auto* pv = root.find( "portable" ) ) {
			if ( !pv->isBool() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"portable must be boolean" );
			}
			portable = pv->asBool();
		}
		bool metal = false;
		if ( const auto* mv = root.find( "metal" ) ) {
			if ( !mv->isBool() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"metal must be boolean" );
			}
			metal = mv->asBool();
		}
		if ( metal && portable ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
															"metal uses native layout and cannot be combined with portable" );
		}

		if ( !fieldsVal->isObject() || fieldsVal->asObject().empty() ||
			 fieldsVal->asObject().size() > cfg.maxStaticResourceFields ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
															"invalid field table" );
		}
		const auto& fieldsObj = fieldsVal->asObject();
		std::vector<StaticResourceFieldDef> fields;
		fields.reserve( fieldsObj.size() );
		uint32_t stride = 16u;
		bool usesFloat3 = false;

		std::ostringstream schemaDesc;
		schemaDesc << "[\"" << colName << "\",[";
		for ( size_t i = 0u; i < fieldsObj.size(); ++i ) {
			const auto& mem = fieldsObj.memberAt( i );
			if ( !isValidIdentifier( mem.key ) || !mem.value.isString() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"invalid field name or kind '" + mem.key + "'" );
			}
			auto kind = parseFieldKind( mem.value.asString() );
			if ( !kind.has_value() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"unsupported field kind '" + mem.value.asString() + "'" );
			}
			if ( portable && *kind == StaticResourceFieldKind::Float3 ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"portable records must use separate float axes" );
			}
			if ( metal && *kind != StaticResourceFieldKind::Float && *kind != StaticResourceFieldKind::Float3 ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"Metal constants require float or float3 fields" );
			}
			if ( *kind == StaticResourceFieldKind::Float3 ) {
				usesFloat3 = true;
			}
			fields.push_back( StaticResourceFieldDef{ mem.key, *kind } );
			stride += static_cast<uint32_t>( staticResourceFieldByteSize( *kind ) );
			if ( i > 0u ) {
				schemaDesc << ',';
			}
			schemaDesc << "[\"" << mem.key << "\",\"" << mem.value.asString() << "\"]";
		}
		schemaDesc << "]]";
		const Uuid schemaUuid = deriveUuidV5( kStaticResourceFamilyUuid, schemaDesc.str() );

		if ( !recsVal->isArray() || recsVal->asArray().empty() ||
			 recsVal->asArray().size() > cfg.maxStaticResourceRecords ) {
			return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
															"invalid static resource record count" );
		}
		const auto& recsArr = recsVal->asArray();

		std::vector<uint8_t> payload;
		payload.reserve( kStaticResourceHeaderBytes + recsArr.size() * stride + 4u );
		StaticResourceHeader hdr{};
		hdr.magic = kStaticResourceMagic;
		hdr.count = static_cast<uint32_t>( recsArr.size() );
		hdr.stride = stride;
		hdr.version = kStaticResourceVersion;
		hdr.schema = schemaUuid;
		payload.resize( sizeof( hdr ) );
		std::memcpy( payload.data(), &hdr, sizeof( hdr ) );

		std::unordered_set<std::string> seenRecordNames;
		std::vector<std::pair<std::string, Uuid>> records;
		records.reserve( recsArr.size() );

		auto appendRaw = [&]( const void* ptr, size_t bytes ) {
			const size_t off = payload.size();
			payload.resize( off + bytes );
			std::memcpy( payload.data() + off, ptr, bytes );
		};

		for ( size_t ri = 0u; ri < recsArr.size(); ++ri ) {
			if ( !recsArr[ri].isObject() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"resource record must be an object" );
			}
			const auto& recObj = recsArr[ri].asObject();
			for ( size_t mi = 0u; mi < recObj.size(); ++mi ) {
				const auto& k = recObj.memberAt( mi ).key;
				if ( k != "id" && k != "uuid" && k != "values" && k != "note" ) {
					return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																	"unexpected record key '" + k + "'" );
				}
			}
			const auto* idVal = recObj.find( "id" );
			const auto* uuidVal = recObj.find( "uuid" );
			const auto* valuesVal = recObj.find( "values" );
			if ( !idVal || !idVal->isString() || !isValidIdentifier( idVal->asString() ) || !uuidVal ||
				 !uuidVal->isString() || !valuesVal || !valuesVal->isObject() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"invalid record id, uuid, or values" );
			}
			const std::string& recId = idVal->asString();
			if ( !seenRecordNames.insert( recId ).second ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"duplicate record '" + recId + "'" );
			}
			auto uidRes = parseUuidString( uuidVal->asString(), true );
			if ( !uidRes ) {
				return cookFrontendErr<CompiledStaticResource>( std::move( uidRes ).error() );
			}
			const Uuid uid = uidRes.value();
			if ( auto it = usedUuids.find( uid ); it != usedUuids.end() ) {
				return cookFrontendErr<CompiledStaticResource>(
					CookFrontendErrorCode::ValidationFailed, colName,
					"UUID for '" + recId + "' repeated from '" + it->second + "'" );
			}
			usedUuids.emplace( uid, colName + "." + recId );
			records.emplace_back( recId, uid );

			const auto& valsObj = valuesVal->asObject();
			if ( valsObj.size() != fields.size() ) {
				return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed, colName,
																"field count mismatch in record '" + recId + "'" );
			}
			appendRaw( uid.bytes.data(), 16u );

			for ( const auto& fdef : fields ) {
				const auto* fv = valsObj.find( fdef.name );
				if ( !fv ) {
					return cookFrontendErr<CompiledStaticResource>(
						CookFrontendErrorCode::ValidationFailed, colName,
						"missing field '" + fdef.name + "' in record '" + recId + "'" );
				}
				const std::string fieldCtx = recId + "." + fdef.name;
				switch ( fdef.kind ) {
					case StaticResourceFieldKind::Uint: {
						if ( !fv->isInt() || fv->asInt() < 0 || fv->asInt() > 0xFFFFFFFFll ) {
							return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																			fieldCtx, "invalid uint value" );
						}
						const uint32_t v = static_cast<uint32_t>( fv->asInt() );
						appendRaw( &v, sizeof( v ) );
						break;
					}
					case StaticResourceFieldKind::Int: {
						if ( !fv->isInt() || fv->asInt() < std::numeric_limits<int32_t>::min() ||
							 fv->asInt() > std::numeric_limits<int32_t>::max() ) {
							return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																			fieldCtx, "invalid int value" );
						}
						const int32_t v = static_cast<int32_t>( fv->asInt() );
						appendRaw( &v, sizeof( v ) );
						break;
					}
					case StaticResourceFieldKind::Float: {
						auto fRes = validateScalarFloat( *fv, fieldCtx );
						if ( !fRes ) {
							return cookFrontendErr<CompiledStaticResource>( std::move( fRes ).error() );
						}
						const float v = fRes.value();
						appendRaw( &v, sizeof( v ) );
						break;
					}
					case StaticResourceFieldKind::Bool: {
						if ( !fv->isBool() ) {
							return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																			fieldCtx, "expected boolean value" );
						}
						const uint8_t b = fv->asBool() ? 1u : 0u;
						appendRaw( &b, 1u );
						break;
					}
					case StaticResourceFieldKind::UuidKind: {
						if ( !fv->isString() ) {
							return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																			fieldCtx, "expected UUID string" );
						}
						auto uRes = parseUuidString( fv->asString(), true );
						if ( !uRes ) {
							return cookFrontendErr<CompiledStaticResource>( std::move( uRes ).error() );
						}
						appendRaw( uRes.value().bytes.data(), 16u );
						break;
					}
					case StaticResourceFieldKind::Float3: {
						if ( !fv->isArray() || fv->asArray().size() != 3u ) {
							return cookFrontendErr<CompiledStaticResource>( CookFrontendErrorCode::ValidationFailed,
																			fieldCtx, "expected [x, y, z] float3 array" );
						}
						float v[3]{};
						for ( size_t c = 0u; c < 3u; ++c ) {
							auto fRes = validateScalarFloat( fv->asArray()[c], fieldCtx );
							if ( !fRes ) {
								return cookFrontendErr<CompiledStaticResource>( std::move( fRes ).error() );
							}
							v[c] = fRes.value();
						}
						appendRaw( v, sizeof( v ) );
						break;
					}
				}
			}
		}

		const uint32_t crc = engine::core::resources::checksumUpdate( 0u, payload.data(), payload.size() );
		appendRaw( &crc, sizeof( crc ) );

		// Decode back from the exact packed binary to emit native C++20/Metal header!
		auto hdrRes = emitCppHeaderFromBinary( colName, portable, metal, usesFloat3, fields, records, payload );
		if ( !hdrRes ) {
			return cookFrontendErr<CompiledStaticResource>( std::move( hdrRes ).error() );
		}

		CompiledStaticResource compiled{};
		compiled.collectionName = colName;
		compiled.portable = portable;
		compiled.metal = metal;
		compiled.recordCount = static_cast<uint32_t>( records.size() );
		compiled.recordStride = stride;
		compiled.schemaUuid = schemaUuid;
		compiled.fields = std::move( fields );
		compiled.records = std::move( records );
		compiled.binaryOrr = std::move( payload );
		compiled.generatedHeader = std::move( hdrRes ).value();
		return cookFrontendOk<CompiledStaticResource>( std::move( compiled ) );
	}

	[[nodiscard]] static CookFrontendResult<std::string>
	emitCppHeaderFromBinary( std::string_view colName, bool portable, bool metal, bool usesFloat3,
							 std::span<const StaticResourceFieldDef> fields,
							 std::span<const std::pair<std::string, Uuid>> records,
							 std::span<const uint8_t> binaryOrr ) {
		if ( binaryOrr.size() < sizeof( StaticResourceHeader ) + 4u ) {
			return cookFrontendErr<std::string>( CookFrontendErrorCode::CorruptData, std::string( colName ),
												 "truncated ORR1 binary" );
		}
		StaticResourceHeader hdr{};
		std::memcpy( &hdr, binaryOrr.data(), sizeof( hdr ) );
		uint32_t storedCrc = 0u;
		std::memcpy( &storedCrc, binaryOrr.data() + binaryOrr.size() - 4u, 4u );
		const uint32_t calcCrc =
			engine::core::resources::checksumUpdate( 0u, binaryOrr.data(), binaryOrr.size() - 4u );
		if ( hdr.magic != kStaticResourceMagic || hdr.version != kStaticResourceVersion ||
			 hdr.count != records.size() ||
			 binaryOrr.size() != sizeof( StaticResourceHeader ) + size_t( hdr.stride ) * size_t( hdr.count ) + 4u ||
			 storedCrc != calcCrc ) {
			return cookFrontendErr<std::string>( CookFrontendErrorCode::ChecksumMismatch, std::string( colName ),
												 "broken compiled ORR1 collection" );
		}

		const std::string shaHex = cooker_detail::sha256Bytes( binaryOrr ).toHex();
		std::ostringstream metalOut;
		std::ostringstream cppOut;

		cppOut << "#pragma once\n";
		cppOut << "// Compiled " << colName << ".orr  " << shaHex << "\n";
		if ( metal ) {
			metalOut << "#ifdef __METAL_VERSION__\n";
			metalOut << "namespace orra { namespace resources {\n";
			metalOut << "namespace " << colName << " {\n";
			metalOut << "struct Data {\n";
			for ( const auto& f : fields ) {
				metalOut << "    " << staticResourceFieldKindName( f.kind ) << " " << f.name << ";\n";
			}
			metalOut << "};\n";
			metalOut << "struct Entry { Data data; };\n";
		}

		std::ostringstream bodyOut;
		bodyOut << ( portable ? "#include \"OrraResource.h\"\n" : "#include \"Engine/Core/Resource.hpp\"\n" );
		if ( usesFloat3 ) {
			bodyOut << "#include <simd/simd.h>\n";
		}
		bodyOut << "namespace orra::resources::" << colName << " {\n";
		bodyOut << "struct Data {\n";
		for ( const auto& f : fields ) {
			bodyOut << "    " << staticResourceFieldCppType( f.kind ) << " " << f.name << ";\n";
		}
		bodyOut << "};\n";
		bodyOut << "inline constexpr Uuid schema = " << uuidCppExpr( hdr.schema ) << ";\n";
		bodyOut << "inline constexpr std::array<Resource<Data>, " << hdr.count << "> all{{\n";

		size_t pos = sizeof( StaticResourceHeader );
		for ( size_t ri = 0u; ri < records.size(); ++ri ) {
			const auto& [recName, expectedUid] = records[ri];
			Uuid decodedUid{};
			std::memcpy( decodedUid.bytes.data(), binaryOrr.data() + pos, 16u );
			if ( decodedUid != expectedUid ) {
				return cookFrontendErr<std::string>( CookFrontendErrorCode::CorruptData, std::string( colName ),
													 "bad resource UUID address in binary for " + recName );
			}
			pos += 16u;
			std::vector<std::string> fieldExprs;
			fieldExprs.reserve( fields.size() );
			for ( const auto& f : fields ) {
				switch ( f.kind ) {
					case StaticResourceFieldKind::Uint: {
						uint32_t v = 0u;
						std::memcpy( &v, binaryOrr.data() + pos, 4u );
						pos += 4u;
						fieldExprs.push_back( std::to_string( v ) + "u" );
						break;
					}
					case StaticResourceFieldKind::Int: {
						int32_t v = 0;
						std::memcpy( &v, binaryOrr.data() + pos, 4u );
						pos += 4u;
						fieldExprs.push_back( std::to_string( v ) );
						break;
					}
					case StaticResourceFieldKind::Float: {
						float v = 0.0f;
						std::memcpy( &v, binaryOrr.data() + pos, 4u );
						pos += 4u;
						fieldExprs.push_back( floatCppExpr( v ) );
						break;
					}
					case StaticResourceFieldKind::Bool: {
						const bool v = binaryOrr[pos] != 0u;
						pos += 1u;
						fieldExprs.push_back( v ? "true" : "false" );
						break;
					}
					case StaticResourceFieldKind::UuidKind: {
						Uuid u{};
						std::memcpy( u.bytes.data(), binaryOrr.data() + pos, 16u );
						pos += 16u;
						fieldExprs.push_back( uuidCppExpr( u ) );
						break;
					}
					case StaticResourceFieldKind::Float3: {
						float v[3]{};
						std::memcpy( v, binaryOrr.data() + pos, 12u );
						pos += 12u;
						fieldExprs.push_back( "simd_float3{" + floatCppExpr( v[0] ) + ", " + floatCppExpr( v[1] ) +
											  ", " + floatCppExpr( v[2] ) + "}" );
						break;
					}
				}
			}
			std::string joined;
			for ( size_t fi = 0u; fi < fieldExprs.size(); ++fi ) {
				if ( fi > 0u ) {
					joined.append( ", " );
				}
				joined.append( fieldExprs[fi] );
			}
			bodyOut << "    {" << uuidCppExpr( decodedUid ) << ", Data{" << joined << "}},\n";
			if ( metal ) {
				std::string metalVals = joined;
				size_t p = 0u;
				while ( ( p = metalVals.find( "simd_float3", p ) ) != std::string::npos ) {
					metalVals.replace( p, 11u, "float3" );
					p += 6u;
				}
				metalOut << "constant Entry " << recName << " = {Data{" << metalVals << "}};\n";
			}
		}
		bodyOut << "}};\n";

		for ( size_t i = 0u; i < records.size(); ++i ) {
			bodyOut << "inline constexpr const Resource<Data>& " << records[i].first << " = all[" << i << "];\n";
		}

		std::vector<uint16_t> order( records.size() );
		std::iota( order.begin(), order.end(), uint16_t( 0u ) );
		std::sort( order.begin(), order.end(), [&]( uint16_t a, uint16_t b ) noexcept {
			return records[a].second < records[b].second;
		} );
		bodyOut << "inline constexpr std::array<uint16_t, " << hdr.count << "> sortedKeys{";
		for ( size_t i = 0u; i < order.size(); ++i ) {
			if ( i > 0u ) {
				bodyOut << ", ";
			}
			bodyOut << order[i];
		}
		bodyOut << "};\n";
		bodyOut << "constexpr const Resource<Data>* find(Uuid id) {\n"
				<< "    size_t lo=0, hi=all.size();\n"
				<< "    while(lo < hi) {\n"
				<< "        const auto mid=lo+(hi-lo)/2;\n"
				<< "        const auto& item=all[sortedKeys[mid]];\n"
				<< "        if(id==item.uuid) return &item;\n"
				<< "        if(id<item.uuid) hi=mid; else lo=mid+1;\n"
				<< "    }\n"
				<< "    return nullptr;\n"
				<< "}\n"
				<< "}\n";

		if ( metal ) {
			cppOut << metalOut.str() << "} } }\n#else\n" << bodyOut.str() << "#endif\n";
		} else {
			cppOut << bodyOut.str();
		}
		return cookFrontendOk<std::string>( cppOut.str() );
	}
};

// ============================================================================
// Byte-Exact ORCK (.orracook / .orrapak) DAG Validator, Writer & Reader
// ============================================================================

[[nodiscard]] inline CookFrontendResult<std::vector<Uuid>>
validateDependencyDag( std::span<const CookDependencyInput> edges ) {
	std::unordered_map<Uuid, std::vector<Uuid>, engine::core::UuidHash> adj;
	std::vector<Uuid> nodes;
	std::unordered_set<Uuid, engine::core::UuidHash> nodeSet;
	for ( const auto& e : edges ) {
		if ( nodeSet.insert( e.fromUuid ).second ) {
			nodes.push_back( e.fromUuid );
		}
		if ( nodeSet.insert( e.toUuid ).second ) {
			nodes.push_back( e.toUuid );
		}
		adj[e.fromUuid].push_back( e.toUuid );
	}
	std::sort( nodes.begin(), nodes.end() );
	std::unordered_map<Uuid, uint8_t, engine::core::UuidHash> color;
	std::vector<Uuid> topo;
	topo.reserve( nodes.size() );
	bool hasCycle = false;
	Uuid cycleNode{};

	auto dfs = [&]( auto&& self, const Uuid& u ) -> void {
		color[u] = 1u;
		if ( auto it = adj.find( u ); it != adj.end() ) {
			for ( const Uuid& v : it->second ) {
				const uint8_t st = color[v];
				if ( st == 1u ) {
					hasCycle = true;
					cycleNode = v;
					return;
				}
				if ( st == 0u ) {
					self( self, v );
					if ( hasCycle ) {
						return;
					}
				}
			}
		}
		color[u] = 2u;
		topo.push_back( u );
	};

	for ( const Uuid& u : nodes ) {
		if ( color[u] == 0u ) {
			dfs( dfs, u );
			if ( hasCycle ) {
				return cookFrontendErr<std::vector<Uuid>>(
					CookFrontendErrorCode::CyclicDependency, "orck",
					"cyclic asset dependency detected involving " + formatUuidString( cycleNode ) );
			}
		}
	}
	return cookFrontendOk<std::vector<Uuid>>( std::move( topo ) );
}

[[nodiscard]] inline CookFrontendResult<std::vector<uint8_t>>
emitOrckBundle( std::string_view bundleName, std::span<const CookedMeshData> meshes,
				std::span<const CookedTextureData> textures, std::span<const CookedMaterialData> materials,
				std::span<const CookDependencyInput> depEdges, const AssetCookerFrontendsConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::Disabled, std::string( bundleName ),
													  "asset cooker frontends disabled" );
	}
	auto dagRes = validateDependencyDag( depEdges );
	if ( !dagRes ) {
		return cookFrontendErr<std::vector<uint8_t>>( std::move( dagRes ).error() );
	}

	const size_t align = ( cfg.sectionAlignmentBytes >= 16u &&
						   ( cfg.sectionAlignmentBytes & ( cfg.sectionAlignmentBytes - 1u ) ) == 0u )
							 ? static_cast<size_t>( cfg.sectionAlignmentBytes )
							 : 16u;

	std::vector<uint8_t> stringTable{ 0u };
	std::unordered_map<std::string, uint32_t> stringOffsets;
	stringOffsets.emplace( std::string{}, 0u );
	auto addString = [&]( std::string_view s ) -> std::pair<uint32_t, uint32_t> {
		const std::string key( s );
		if ( auto it = stringOffsets.find( key ); it != stringOffsets.end() ) {
			return { it->second, static_cast<uint32_t>( s.size() ) };
		}
		const uint32_t off = static_cast<uint32_t>( stringTable.size() );
		stringTable.insert( stringTable.end(), s.begin(), s.end() );
		stringTable.push_back( 0u );
		stringOffsets.emplace( key, off );
		return { off, static_cast<uint32_t>( s.size() ) };
	};

	std::vector<CookAssetRecord> assetRecs;
	std::vector<CookMeshDesc> meshDescs;
	std::vector<CookMeshletDesc> meshletDescs;
	std::vector<CookVertex> vertices;
	std::vector<uint32_t> vertexIndices;
	std::vector<uint8_t> primIndices;
	std::vector<CookTextureDesc> texDescs;
	std::vector<CookMipDesc> mipDescs;
	std::vector<uint8_t> texelData;
	std::vector<CookMaterialDesc> matDescs;
	std::vector<CookDependencyEdge> deps;

	for ( size_t mi = 0u; mi < meshes.size(); ++mi ) {
		const auto& m = meshes[mi];
		const auto [nameOff, nameLen] = addString( m.name );
		CookAssetRecord rec{};
		rec.assetUuid = m.assetUuid;
		std::memcpy( &rec.contentHashLo, m.contentHash.bytes.data(), 8u );
		std::memcpy( &rec.contentHashHi, m.contentHash.bytes.data() + 8u, 8u );
		rec.kind = static_cast<uint32_t>( CookAssetKind::Mesh );
		rec.payloadIndex = static_cast<uint32_t>( mi );
		rec.nameOffset = nameOff;
		rec.nameLength = nameLen;
		assetRecs.push_back( rec );

		const uint32_t firstMeshlet = static_cast<uint32_t>( meshletDescs.size() );
		const uint32_t firstVertex = static_cast<uint32_t>( vertices.size() );
		vertices.insert( vertices.end(), m.vertices.begin(), m.vertices.end() );

		for ( const auto& ml : m.meshlets ) {
			const uint32_t vOff = static_cast<uint32_t>( vertexIndices.size() );
			for ( const uint32_t vi : ml.vertexIndices ) {
				vertexIndices.push_back( firstVertex + vi );
			}
			const uint32_t pOff = static_cast<uint32_t>( primIndices.size() );
			primIndices.insert( primIndices.end(), ml.primitiveIndices.begin(), ml.primitiveIndices.end() );
			CookMeshletDesc md{};
			md.vertexOffset = vOff;
			md.vertexCount = static_cast<uint32_t>( ml.vertexIndices.size() );
			md.primitiveOffset = pOff;
			md.triangleCount = ml.triangleCount;
			std::memcpy( md.boundCenter, ml.boundCenter.data(), sizeof( md.boundCenter ) );
			md.boundRadius = ml.boundRadius;
			std::memcpy( md.coneApex, ml.coneApex.data(), sizeof( md.coneApex ) );
			md.coneCutoff = ml.coneCutoff;
			std::memcpy( md.coneAxis, ml.coneAxis.data(), sizeof( md.coneAxis ) );
			md.materialIndex = ml.materialIndex;
			meshletDescs.push_back( md );
		}

		CookMeshDesc desc{};
		desc.assetUuid = m.assetUuid;
		desc.firstMeshlet = firstMeshlet;
		desc.meshletCount = static_cast<uint32_t>( m.meshlets.size() );
		desc.firstVertex = firstVertex;
		desc.vertexCount = static_cast<uint32_t>( m.vertices.size() );
		std::memcpy( desc.boundsMin, m.boundsMin.data(), sizeof( desc.boundsMin ) );
		std::memcpy( desc.boundsMax, m.boundsMax.data(), sizeof( desc.boundsMax ) );
		desc.materialIndex = m.materialIndex;
		desc.nameOffset = nameOff;
		meshDescs.push_back( desc );
	}

	for ( size_t ti = 0u; ti < textures.size(); ++ti ) {
		const auto& tex = textures[ti];
		const auto [nameOff, nameLen] = addString( tex.name );
		CookAssetRecord rec{};
		rec.assetUuid = tex.assetUuid;
		std::memcpy( &rec.contentHashLo, tex.contentHash.bytes.data(), 8u );
		std::memcpy( &rec.contentHashHi, tex.contentHash.bytes.data() + 8u, 8u );
		rec.kind = static_cast<uint32_t>( CookAssetKind::Texture );
		rec.payloadIndex = static_cast<uint32_t>( ti );
		rec.nameOffset = nameOff;
		rec.nameLength = nameLen;
		assetRecs.push_back( rec );

		const uint32_t firstMip = static_cast<uint32_t>( mipDescs.size() );
		for ( const auto& mp : tex.mips ) {
			const size_t alignedOff = engine::core::alignUp( texelData.size(), align );
			texelData.resize( alignedOff, 0u );
			CookMipDesc md{};
			md.width = mp.width;
			md.height = mp.height;
			md.rowPitchBytes = mp.width * 4u;
			md.byteSize = static_cast<uint32_t>( mp.rgba.size() );
			md.dataOffset = static_cast<uint32_t>( alignedOff );
			md.reserved = 0u;
			mipDescs.push_back( md );
			texelData.insert( texelData.end(), mp.rgba.begin(), mp.rgba.end() );
		}

		CookTextureDesc td{};
		td.assetUuid = tex.assetUuid;
		td.width = tex.width;
		td.height = tex.height;
		td.mipCount = static_cast<uint32_t>( tex.mips.size() );
		td.firstMip = firstMip;
		td.format = static_cast<uint32_t>( tex.format );
		td.filterKind = static_cast<uint32_t>( tex.filterKind );
		td.nameOffset = nameOff;
		td.reserved = 0u;
		texDescs.push_back( td );
	}

	for ( size_t mi = 0u; mi < materials.size(); ++mi ) {
		const auto& mat = materials[mi];
		const auto [nameOff, nameLen] = addString( mat.name );
		CookAssetRecord rec{};
		rec.assetUuid = mat.assetUuid;
		std::memcpy( &rec.contentHashLo, mat.contentHash.bytes.data(), 8u );
		std::memcpy( &rec.contentHashHi, mat.contentHash.bytes.data() + 8u, 8u );
		rec.kind = static_cast<uint32_t>( CookAssetKind::Material );
		rec.payloadIndex = static_cast<uint32_t>( mi );
		rec.nameOffset = nameOff;
		rec.nameLength = nameLen;
		assetRecs.push_back( rec );

		CookMaterialDesc md{};
		md.assetUuid = mat.assetUuid;
		md.albedoTexUuid = mat.albedoTexUuid;
		md.normalTexUuid = mat.normalTexUuid;
		std::memcpy( md.baseColor, mat.baseColor.data(), sizeof( md.baseColor ) );
		md.roughness = mat.roughness;
		md.metallic = mat.metallic;
		md.flags = mat.flags;
		md.nameOffset = nameOff;
		matDescs.push_back( md );
	}

	deps.reserve( depEdges.size() );
	for ( const auto& e : depEdges ) {
		deps.push_back( CookDependencyEdge{ e.fromUuid, e.toUuid, static_cast<uint32_t>( e.kind ), 0u } );
	}

	CookBundleHeader h{};
	h.magic = kOrraCookMagic;
	h.version = kOrraCookVersion;
	h.schemaVersion = kOrraCookSchemaVersion;
	h.flags = kOrraCookFlagLittleEndianArm64;
	h.bundleUuid = deriveCookUuid( "bundle:" + std::string( bundleName ) );
	h.assetCount = static_cast<uint32_t>( assetRecs.size() );
	h.dependencyCount = static_cast<uint32_t>( deps.size() );
	h.meshCount = static_cast<uint32_t>( meshDescs.size() );
	h.meshletCount = static_cast<uint32_t>( meshletDescs.size() );
	h.vertexCount = static_cast<uint32_t>( vertices.size() );
	h.vertexIndexCount = static_cast<uint32_t>( vertexIndices.size() );
	h.primitiveIndexBytes = static_cast<uint32_t>( primIndices.size() );
	h.textureCount = static_cast<uint32_t>( texDescs.size() );
	h.mipLevelCount = static_cast<uint32_t>( mipDescs.size() );
	h.texelDataBytes = static_cast<uint32_t>( texelData.size() );
	h.materialCount = static_cast<uint32_t>( matDescs.size() );
	h.stringTableBytes = static_cast<uint32_t>( stringTable.size() );

	size_t cursor = engine::core::alignUp( sizeof( CookBundleHeader ), align );
	auto place = [&]( size_t bytes ) -> uint32_t {
		const uint32_t off = static_cast<uint32_t>( cursor );
		cursor = engine::core::alignUp( cursor + bytes, align );
		return off;
	};
	h.assetsOffset = place( assetRecs.size() * sizeof( CookAssetRecord ) );
	h.dependenciesOffset = place( deps.size() * sizeof( CookDependencyEdge ) );
	h.meshesOffset = place( meshDescs.size() * sizeof( CookMeshDesc ) );
	h.meshletsOffset = place( meshletDescs.size() * sizeof( CookMeshletDesc ) );
	h.verticesOffset = place( vertices.size() * sizeof( CookVertex ) );
	h.vertexIndicesOffset = place( vertexIndices.size() * sizeof( uint32_t ) );
	h.primitiveIndicesOffset = place( primIndices.size() );
	h.texturesOffset = place( texDescs.size() * sizeof( CookTextureDesc ) );
	h.mipLevelsOffset = place( mipDescs.size() * sizeof( CookMipDesc ) );
	h.texelDataOffset = place( texelData.size() );
	h.materialsOffset = place( matDescs.size() * sizeof( CookMaterialDesc ) );
	h.stringTableOffset = place( stringTable.size() );
	h.totalBytes = cursor;
	h.crc32 = 0u;
	h.reserved = 0u;

	std::vector<uint8_t> blob( cursor, 0u );
	std::memcpy( blob.data(), &h, sizeof( h ) );
	auto copySec = [&]( uint32_t off, const void* src, size_t bytes ) {
		if ( bytes > 0u ) {
			std::memcpy( blob.data() + off, src, bytes );
		}
	};
	copySec( h.assetsOffset, assetRecs.data(), assetRecs.size() * sizeof( CookAssetRecord ) );
	copySec( h.dependenciesOffset, deps.data(), deps.size() * sizeof( CookDependencyEdge ) );
	copySec( h.meshesOffset, meshDescs.data(), meshDescs.size() * sizeof( CookMeshDesc ) );
	copySec( h.meshletsOffset, meshletDescs.data(), meshletDescs.size() * sizeof( CookMeshletDesc ) );
	copySec( h.verticesOffset, vertices.data(), vertices.size() * sizeof( CookVertex ) );
	copySec( h.vertexIndicesOffset, vertexIndices.data(), vertexIndices.size() * sizeof( uint32_t ) );
	copySec( h.primitiveIndicesOffset, primIndices.data(), primIndices.size() );
	copySec( h.texturesOffset, texDescs.data(), texDescs.size() * sizeof( CookTextureDesc ) );
	copySec( h.mipLevelsOffset, mipDescs.data(), mipDescs.size() * sizeof( CookMipDesc ) );
	copySec( h.texelDataOffset, texelData.data(), texelData.size() );
	copySec( h.materialsOffset, matDescs.data(), matDescs.size() * sizeof( CookMaterialDesc ) );
	copySec( h.stringTableOffset, stringTable.data(), stringTable.size() );

	const uint32_t crc = CookBundleView::computeBundleCrc32( blob );
	std::memcpy( blob.data() + kOrckCrc32FieldOffset, &crc, sizeof( crc ) );

	if ( cfg.verifyBundleAfterEmit ) {
		auto opened = CookBundleView::open( blob, cfg.toCookerConfig() );
		if ( !opened ) {
			return cookFrontendErr<std::vector<uint8_t>>( CookFrontendErrorCode::ValidationFailed,
														  std::string( bundleName ),
														  "emitted ORCK bundle failed CookBundleView::open" );
		}
	}
	return cookFrontendOk<std::vector<uint8_t>>( std::move( blob ) );
}

[[nodiscard]] inline CookFrontendResult<CookBundleSummary>
validateOrckBundleSummary( std::span<const uint8_t> blob, const AssetCookerFrontendsConfig& cfg = {} ) {
	auto opened = CookBundleView::open( blob, cfg.toCookerConfig() );
	if ( !opened ) {
		const CookFrontendErrorCode ec = ( opened.error() == CookError::CorruptChecksum )
											 ? CookFrontendErrorCode::ChecksumMismatch
											 : CookFrontendErrorCode::CorruptData;
		return cookFrontendErr<CookBundleSummary>( ec, "orck", "ORCK bundle validation failed" );
	}
	const CookBundleHeader& h = opened.value().header();
	CookBundleSummary s{};
	s.bundleUuid = h.bundleUuid;
	s.schemaVersion = h.schemaVersion;
	s.totalBytes = h.totalBytes;
	s.crc32 = h.crc32;
	s.assets = h.assetCount;
	s.dependencies = h.dependencyCount;
	s.meshes = h.meshCount;
	s.meshlets = h.meshletCount;
	s.vertices = h.vertexCount;
	s.textures = h.textureCount;
	s.mips = h.mipLevelCount;
	s.materials = h.materialCount;
	return cookFrontendOk<CookBundleSummary>( s );
}

[[nodiscard]] inline CookFrontendResult<engine::fx::Unit>
writeOrckBundleAtomic( const std::filesystem::path& outPath, std::span<const uint8_t> blob ) {
	return cooker_detail::atomicWriteFileBytes( outPath, blob );
}

[[nodiscard]] inline CookFrontendResult<std::vector<uint8_t>>
readAndValidateOrckFile( const std::filesystem::path& path, const AssetCookerFrontendsConfig& cfg = {} ) {
	auto bytes = cooker_detail::readFileBytes( path );
	if ( !bytes ) {
		return bytes;
	}
	auto summary = validateOrckBundleSummary( bytes.value(), cfg );
	if ( !summary ) {
		return cookFrontendErr<std::vector<uint8_t>>( std::move( summary ).error() );
	}
	return bytes;
}

// ============================================================================
// Incremental SHA-256 Content-Addressed Build Cache & Directory Cooker
// ============================================================================

class CookIncrementalCache {
	struct TrackedFileSig {
		int64_t mtimeNs = 0;
		uint64_t sizeBytes = 0u;
	};
	struct IndexEntry {
		std::string digestHex{};
		std::string optionsCanonical{};
		std::map<std::string, TrackedFileSig> files{};
	};

	std::filesystem::path cacheDir_{};
	std::filesystem::path objectsDir_{};
	std::filesystem::path indexPath_{};
	std::map<std::string, IndexEntry> index_{};

	static bool statFileSig( const std::filesystem::path& p, TrackedFileSig& out ) noexcept {
		struct stat st{};
		if ( ::stat( p.c_str(), &st ) != 0 || !S_ISREG( st.st_mode ) || st.st_size < 0 ) {
			return false;
		}
#if defined( __APPLE__ )
		out.mtimeNs = static_cast<int64_t>( st.st_mtimespec.tv_sec ) * 1'000'000'000ll +
					  static_cast<int64_t>( st.st_mtimespec.tv_nsec );
#else
		out.mtimeNs = static_cast<int64_t>( st.st_mtim.tv_sec ) * 1'000'000'000ll +
					  static_cast<int64_t>( st.st_mtim.tv_nsec );
#endif
		out.sizeBytes = static_cast<uint64_t>( st.st_size );
		return true;
	}

public:
	explicit CookIncrementalCache( std::filesystem::path cacheDir )
		: cacheDir_( std::move( cacheDir ) ), objectsDir_( cacheDir_ / "objects" ),
		  indexPath_( cacheDir_ / "cache_index.json" ) {
		std::error_code ec;
		std::filesystem::create_directories( objectsDir_, ec );
		if ( std::filesystem::is_regular_file( indexPath_, ec ) ) {
			auto raw = cooker_detail::readFileBytes( indexPath_ );
			if ( raw ) {
				const std::string_view txt( reinterpret_cast<const char*>( raw.value().data() ),
											raw.value().size() );
				auto doc = engine::core::parseConfigJson( txt, indexPath_.string() );
				if ( doc && doc.value().isObject() ) {
					const auto& root = doc.value().asObject();
					const auto* sv = root.find( "schema_version" );
					const auto* ents = root.find( "entries" );
					if ( sv && sv->isInt() && sv->asInt() == static_cast<int64_t>( kOrraCookSchemaVersion ) && ents &&
						 ents->isObject() ) {
						const auto& entsObj = ents->asObject();
						for ( size_t i = 0u; i < entsObj.size(); ++i ) {
							const auto& m = entsObj.memberAt( i );
							if ( !m.value.isObject() ) {
								continue;
							}
							const auto& eo = m.value.asObject();
							const auto* dVal = eo.find( "digest" );
							const auto* oVal = eo.find( "options" );
							const auto* fVal = eo.find( "files" );
							if ( !dVal || !dVal->isString() || !oVal || !oVal->isString() || !fVal ||
								 !fVal->isObject() ) {
								continue;
							}
							IndexEntry ie{};
							ie.digestHex = dVal->asString();
							ie.optionsCanonical = oVal->asString();
							const auto& fo = fVal->asObject();
							for ( size_t fi = 0u; fi < fo.size(); ++fi ) {
								const auto& fm = fo.memberAt( fi );
								if ( fm.value.isArray() && fm.value.asArray().size() == 2u &&
									 fm.value.asArray()[0].isInt() && fm.value.asArray()[1].isInt() ) {
									ie.files[fm.key] = TrackedFileSig{
										fm.value.asArray()[0].asInt(),
										static_cast<uint64_t>( fm.value.asArray()[1].asInt() ),
									};
								}
							}
							index_.emplace( m.key, std::move( ie ) );
						}
					}
				}
			}
		}
	}

	[[nodiscard]] CookFrontendResult<CookSha256Digest>
	computeContentHash( const std::filesystem::path& primaryPath,
						std::span<const std::filesystem::path> depPaths, std::string_view optionsCanonical,
						std::string_view assetKey = {} ) const {
		cooker_detail::CookSha256 h;
		h.update( "ORRA_COOK_V" + std::to_string( kOrraCookVersion ) + "_S" +
				  std::to_string( kOrraCookSchemaVersion ) );
		h.updateByte( 0u );
		if ( !assetKey.empty() ) {
			h.update( assetKey );
			h.updateByte( 0u );
		}
		h.update( optionsCanonical );

		std::error_code ec;
		std::vector<std::filesystem::path> allPaths;
		allPaths.push_back( std::filesystem::weakly_canonical( primaryPath, ec ) );
		std::set<std::filesystem::path> uniqueDeps;
		for ( const auto& dp : depPaths ) {
			if ( std::filesystem::exists( dp, ec ) ) {
				uniqueDeps.insert( std::filesystem::weakly_canonical( dp, ec ) );
			}
		}
		for ( const auto& dp : uniqueDeps ) {
			allPaths.push_back( dp );
		}

		for ( const auto& p : allPaths ) {
			const std::string fname = p.filename().string();
			h.update( fname );
			h.updateByte( 0u );
			auto bytes = cooker_detail::readFileBytes( p );
			if ( !bytes ) {
				return cookFrontendErr<CookSha256Digest>( std::move( bytes ).error() );
			}
			h.update( bytes.value() );
			h.updateByte( 0u );
		}
		return cookFrontendOk<CookSha256Digest>( h.finish() );
	}

	[[nodiscard]] std::optional<std::string> tryFastDigest( const std::string& key,
															const std::filesystem::path& primaryPath,
															std::string_view optionsCanonical ) const {
		auto it = index_.find( key );
		if ( it == index_.end() || it->second.optionsCanonical != optionsCanonical ) {
			return std::nullopt;
		}
		std::error_code ec;
		const std::string canonPrimary = std::filesystem::weakly_canonical( primaryPath, ec ).string();
		if ( it->second.files.find( canonPrimary ) == it->second.files.end() ) {
			return std::nullopt;
		}
		for ( const auto& [pStr, expectedSig] : it->second.files ) {
			TrackedFileSig curSig{};
			if ( !statFileSig( std::filesystem::path( pStr ), curSig ) || curSig.mtimeNs != expectedSig.mtimeNs ||
				 curSig.sizeBytes != expectedSig.sizeBytes ) {
				return std::nullopt;
			}
		}
		if ( it->second.digestHex.empty() ||
			 !std::filesystem::is_regular_file( objectsDir_ / ( it->second.digestHex + ".bin" ), ec ) ) {
			return std::nullopt;
		}
		return it->second.digestHex;
	}

	[[nodiscard]] std::optional<std::vector<uint8_t>> loadObjectBytes( std::string_view digestHex ) const {
		const std::filesystem::path binPath = objectsDir_ / ( std::string( digestHex ) + ".bin" );
		auto res = cooker_detail::readFileBytes( binPath );
		if ( !res ) {
			return std::nullopt;
		}
		return std::move( res ).value();
	}

	[[nodiscard]] CookFrontendResult<engine::fx::Unit>
	storeObjectBytes( const std::string& key, const std::string& digestHex,
					  std::span<const std::filesystem::path> trackedFiles, std::string optionsCanonical,
					  std::span<const uint8_t> blob ) {
		auto wr = cooker_detail::atomicWriteFileBytes( objectsDir_ / ( digestHex + ".bin" ), blob );
		if ( !wr ) {
			return wr;
		}
		IndexEntry ie{};
		ie.digestHex = digestHex;
		ie.optionsCanonical = std::move( optionsCanonical );
		std::error_code ec;
		for ( const auto& p : trackedFiles ) {
			const std::filesystem::path cp = std::filesystem::weakly_canonical( p, ec );
			TrackedFileSig sig{};
			if ( statFileSig( cp, sig ) ) {
				ie.files[cp.string()] = sig;
			}
		}
		index_[key] = std::move( ie );
		return cookFrontendOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] CookFrontendResult<engine::fx::Unit> saveIndex() const {
		std::ostringstream oss;
		oss << "{\n  \"schema_version\": " << kOrraCookSchemaVersion << ",\n  \"entries\": {\n";
		size_t idx = 0u;
		for ( const auto& [k, ie] : index_ ) {
			if ( idx++ > 0u ) {
				oss << ",\n";
			}
			oss << "    ";
			cooker_detail::appendJsonString( oss, k );
			oss << ": {\"digest\": ";
			cooker_detail::appendJsonString( oss, ie.digestHex );
			oss << ", \"options\": ";
			cooker_detail::appendJsonString( oss, ie.optionsCanonical );
			oss << ", \"files\": {";
			size_t fi = 0u;
			for ( const auto& [fp, sig] : ie.files ) {
				if ( fi++ > 0u ) {
					oss << ", ";
				}
				cooker_detail::appendJsonString( oss, fp );
				oss << ": [" << sig.mtimeNs << ", " << sig.sizeBytes << "]";
			}
			oss << "}}";
		}
		oss << "\n  }\n}\n";
		const std::string text = oss.str();
		return cooker_detail::atomicWriteFileBytes(
			indexPath_, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( text.data() ), text.size() ) );
	}
};

namespace cooker_detail {

inline void pushU32( std::vector<uint8_t>& buf, uint32_t v ) {
	const size_t off = buf.size();
	buf.resize( off + 4u );
	std::memcpy( buf.data() + off, &v, 4u );
}

inline void pushStr( std::vector<uint8_t>& buf, std::string_view s ) {
	pushU32( buf, static_cast<uint32_t>( s.size() ) );
	buf.insert( buf.end(), s.begin(), s.end() );
}

template <class T> inline void pushPod( std::vector<uint8_t>& buf, const T& v ) {
	const size_t off = buf.size();
	buf.resize( off + sizeof( T ) );
	std::memcpy( buf.data() + off, &v, sizeof( T ) );
}

class CacheBinReader {
	std::span<const uint8_t> data_{};
	size_t pos_ = 0u;

public:
	explicit CacheBinReader( std::span<const uint8_t> d ) noexcept : data_( d ) {}

	template <class T> bool readPod( T& out ) noexcept {
		if ( pos_ + sizeof( T ) > data_.size() ) {
			return false;
		}
		std::memcpy( &out, data_.data() + pos_, sizeof( T ) );
		pos_ += sizeof( T );
		return true;
	}
	bool readU32( uint32_t& out ) noexcept { return readPod( out ); }
	bool readStr( std::string& out ) {
		uint32_t len = 0u;
		if ( !readU32( len ) || pos_ + len > data_.size() ) {
			return false;
		}
		out.assign( reinterpret_cast<const char*>( data_.data() + pos_ ), len );
		pos_ += len;
		return true;
	}
	bool readBytes( std::vector<uint8_t>& out, size_t n ) {
		if ( pos_ + n > data_.size() ) {
			return false;
		}
		out.assign( data_.data() + pos_, data_.data() + pos_ + n );
		pos_ += n;
		return true;
	}
};

inline std::vector<uint8_t> serializeCachedTexture( const CookedTextureData& t ) {
	std::vector<uint8_t> buf;
	pushStr( buf, t.name );
	pushPod( buf, t.assetUuid );
	pushPod( buf, t.contentHash );
	pushU32( buf, t.width );
	pushU32( buf, t.height );
	pushU32( buf, static_cast<uint32_t>( t.format ) );
	pushU32( buf, static_cast<uint32_t>( t.filterKind ) );
	pushU32( buf, static_cast<uint32_t>( t.mips.size() ) );
	for ( const auto& mp : t.mips ) {
		pushU32( buf, mp.width );
		pushU32( buf, mp.height );
		pushU32( buf, static_cast<uint32_t>( mp.rgba.size() ) );
		buf.insert( buf.end(), mp.rgba.begin(), mp.rgba.end() );
	}
	return buf;
}

inline std::optional<CookedTextureData> deserializeCachedTexture( std::span<const uint8_t> data ) {
	CacheBinReader r( data );
	CookedTextureData t{};
	uint32_t fmt = 0u, flt = 0u, mipCount = 0u;
	if ( !r.readStr( t.name ) || !r.readPod( t.assetUuid ) || !r.readPod( t.contentHash ) || !r.readU32( t.width ) ||
		 !r.readU32( t.height ) || !r.readU32( fmt ) || !r.readU32( flt ) || !r.readU32( mipCount ) ) {
		return std::nullopt;
	}
	t.format = static_cast<CookTextureFormat>( fmt );
	t.filterKind = static_cast<CookMipFilter>( flt );
	t.mips.reserve( mipCount );
	for ( uint32_t i = 0u; i < mipCount; ++i ) {
		CookedMipData mp{};
		uint32_t len = 0u;
		if ( !r.readU32( mp.width ) || !r.readU32( mp.height ) || !r.readU32( len ) || !r.readBytes( mp.rgba, len ) ) {
			return std::nullopt;
		}
		t.mips.push_back( std::move( mp ) );
	}
	return t;
}

inline std::vector<uint8_t> serializeCachedMeshGroup( std::span<const CookedMeshData> meshes,
													  std::span<const CookedMaterialData> mats,
													  std::span<const CookDependencyInput> deps ) {
	std::vector<uint8_t> buf;
	pushU32( buf, static_cast<uint32_t>( meshes.size() ) );
	for ( const auto& m : meshes ) {
		pushStr( buf, m.name );
		pushPod( buf, m.assetUuid );
		pushPod( buf, m.contentHash );
		pushPod( buf, m.boundsMin );
		pushPod( buf, m.boundsMax );
		pushStr( buf, m.materialName );
		pushU32( buf, m.materialIndex );
		pushU32( buf, static_cast<uint32_t>( m.vertices.size() ) );
		for ( const auto& v : m.vertices ) {
			pushPod( buf, v );
		}
		pushU32( buf, static_cast<uint32_t>( m.meshlets.size() ) );
		for ( const auto& ml : m.meshlets ) {
			pushU32( buf, static_cast<uint32_t>( ml.vertexIndices.size() ) );
			for ( const uint32_t vi : ml.vertexIndices ) {
				pushU32( buf, vi );
			}
			pushU32( buf, static_cast<uint32_t>( ml.primitiveIndices.size() ) );
			buf.insert( buf.end(), ml.primitiveIndices.begin(), ml.primitiveIndices.end() );
			pushU32( buf, ml.triangleCount );
			pushPod( buf, ml.boundCenter );
			pushPod( buf, ml.boundRadius );
			pushPod( buf, ml.coneApex );
			pushPod( buf, ml.coneAxis );
			pushPod( buf, ml.coneCutoff );
			pushU32( buf, ml.materialIndex );
		}
	}
	pushU32( buf, static_cast<uint32_t>( mats.size() ) );
	for ( const auto& mt : mats ) {
		pushStr( buf, mt.name );
		pushPod( buf, mt.assetUuid );
		pushPod( buf, mt.contentHash );
		pushPod( buf, mt.albedoTexUuid );
		pushPod( buf, mt.normalTexUuid );
		pushPod( buf, mt.baseColor );
		pushPod( buf, mt.roughness );
		pushPod( buf, mt.metallic );
		pushU32( buf, mt.flags );
	}
	pushU32( buf, static_cast<uint32_t>( deps.size() ) );
	for ( const auto& d : deps ) {
		pushPod( buf, d.fromUuid );
		pushPod( buf, d.toUuid );
		pushU32( buf, static_cast<uint32_t>( d.kind ) );
	}
	return buf;
}

inline bool deserializeCachedMeshGroup( std::span<const uint8_t> data, std::vector<CookedMeshData>& outMeshes,
										std::vector<CookedMaterialData>& outMats,
										std::vector<CookDependencyInput>& outDeps ) {
	CacheBinReader r( data );
	uint32_t mc = 0u;
	if ( !r.readU32( mc ) ) {
		return false;
	}
	outMeshes.clear();
	outMeshes.reserve( mc );
	for ( uint32_t i = 0u; i < mc; ++i ) {
		CookedMeshData m{};
		uint32_t vc = 0u, mlc = 0u;
		if ( !r.readStr( m.name ) || !r.readPod( m.assetUuid ) || !r.readPod( m.contentHash ) ||
			 !r.readPod( m.boundsMin ) || !r.readPod( m.boundsMax ) || !r.readStr( m.materialName ) ||
			 !r.readU32( m.materialIndex ) || !r.readU32( vc ) ) {
			return false;
		}
		m.vertices.resize( vc );
		for ( uint32_t vi = 0u; vi < vc; ++vi ) {
			if ( !r.readPod( m.vertices[vi] ) ) {
				return false;
			}
		}
		if ( !r.readU32( mlc ) ) {
			return false;
		}
		m.meshlets.reserve( mlc );
		for ( uint32_t li = 0u; li < mlc; ++li ) {
			CookedMeshletData ml{};
			uint32_t vic = 0u, pic = 0u;
			if ( !r.readU32( vic ) ) {
				return false;
			}
			ml.vertexIndices.resize( vic );
			for ( uint32_t k = 0u; k < vic; ++k ) {
				if ( !r.readU32( ml.vertexIndices[k] ) ) {
					return false;
				}
			}
			if ( !r.readU32( pic ) || !r.readBytes( ml.primitiveIndices, pic ) || !r.readU32( ml.triangleCount ) ||
				 !r.readPod( ml.boundCenter ) || !r.readPod( ml.boundRadius ) || !r.readPod( ml.coneApex ) ||
				 !r.readPod( ml.coneAxis ) || !r.readPod( ml.coneCutoff ) || !r.readU32( ml.materialIndex ) ) {
				return false;
			}
			m.meshlets.push_back( std::move( ml ) );
		}
		outMeshes.push_back( std::move( m ) );
	}
	uint32_t mtc = 0u;
	if ( !r.readU32( mtc ) ) {
		return false;
	}
	outMats.clear();
	outMats.reserve( mtc );
	for ( uint32_t i = 0u; i < mtc; ++i ) {
		CookedMaterialData mt{};
		if ( !r.readStr( mt.name ) || !r.readPod( mt.assetUuid ) || !r.readPod( mt.contentHash ) ||
			 !r.readPod( mt.albedoTexUuid ) || !r.readPod( mt.normalTexUuid ) || !r.readPod( mt.baseColor ) ||
			 !r.readPod( mt.roughness ) || !r.readPod( mt.metallic ) || !r.readU32( mt.flags ) ) {
			return false;
		}
		outMats.push_back( std::move( mt ) );
	}
	uint32_t dc = 0u;
	if ( !r.readU32( dc ) ) {
		return false;
	}
	outDeps.clear();
	outDeps.reserve( dc );
	for ( uint32_t i = 0u; i < dc; ++i ) {
		CookDependencyInput d{};
		uint32_t k = 0u;
		if ( !r.readPod( d.fromUuid ) || !r.readPod( d.toUuid ) || !r.readU32( k ) ) {
			return false;
		}
		d.kind = static_cast<CookDependencyKind>( k );
		outDeps.push_back( d );
	}
	return true;
}

} // namespace cooker_detail

[[nodiscard]] inline CookFrontendResult<CookDirectoryReport>
cookDirectory( const std::filesystem::path& inputDir, const std::filesystem::path& outputBundle,
			   const std::filesystem::path& cacheDirIn = {}, const std::filesystem::path& manifestOut = {},
			   const AssetCookerFrontendsConfig& cfg = {} ) {
	if ( !cfg.enabled ) {
		return cookFrontendErr<CookDirectoryReport>( CookFrontendErrorCode::Disabled, inputDir.string(),
													 "asset cooker frontends disabled" );
	}
	const auto t0 = std::chrono::steady_clock::now();
	std::error_code ec;
	const std::filesystem::path inRoot = std::filesystem::weakly_canonical( inputDir, ec );
	const std::filesystem::path outPath = std::filesystem::weakly_canonical( outputBundle, ec );
	if ( outPath.has_parent_path() ) {
		std::filesystem::create_directories( outPath.parent_path(), ec );
	}
	const std::filesystem::path cacheDir = cacheDirIn.empty() ? ( outPath.parent_path() / ".orracache" ) : cacheDirIn;
	CookIncrementalCache cache( cacheDir );
	const CookMipFilter filterKind = cfg.resolvedMipFilter();

	std::vector<std::filesystem::path> texFiles;
	std::vector<std::filesystem::path> matFiles;
	std::vector<std::filesystem::path> meshFiles;
	for ( std::filesystem::recursive_directory_iterator it( inRoot, ec );
		  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
		if ( !it->is_regular_file( ec ) || ec ) {
			continue;
		}
		const std::filesystem::path p = it->path();
		const std::string fname = p.filename().string();
		if ( fname.empty() || fname[0] == '.' ) {
			continue;
		}
		std::string ext = p.extension().string();
		std::transform( ext.begin(), ext.end(), ext.begin(),
						[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
		if ( ext == ".png" || ext == ".ppm" || ext == ".raw" || ext == ".rgba" ) {
			texFiles.push_back( p );
		} else if ( fname.ends_with( ".mat.json" ) || fname.ends_with( ".material.json" ) ) {
			matFiles.push_back( p );
		} else if ( ext == ".gltf" || ext == ".glb" || ext == ".obj" ) {
			meshFiles.push_back( p );
		}
	}
	std::sort( texFiles.begin(), texFiles.end() );
	std::sort( matFiles.begin(), matFiles.end() );
	std::sort( meshFiles.begin(), meshFiles.end() );

	uint32_t cookedCount = 0u;
	uint32_t cacheHits = 0u;
	std::vector<CookedTextureData> textures;
	std::map<std::filesystem::path, Uuid> texUuidByPath;
	std::vector<CookedMaterialData> materials;
	std::vector<CookedMeshData> meshes;
	std::vector<CookDependencyInput> depEdges;

	// 1. Cook textures
	for ( const auto& tp : texFiles ) {
		const std::string rel = std::filesystem::relative( tp, inRoot, ec ).generic_string();
		std::string stemLower = tp.stem().string();
		std::transform( stemLower.begin(), stemLower.end(), stemLower.begin(),
						[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
		const bool srgb = ( stemLower.find( "normal" ) == std::string::npos &&
							stemLower.find( "rough" ) == std::string::npos &&
							stemLower.find( "metal" ) == std::string::npos &&
							stemLower.find( "mask" ) == std::string::npos &&
							stemLower.find( "orm" ) == std::string::npos );
		const std::string opts = "tex|" + rel + "|" + std::to_string( static_cast<uint32_t>( filterKind ) ) + "|" +
								 ( srgb ? "1" : "0" ) + "|" + std::to_string( cfg.kaiserRadius );

		std::optional<CookedTextureData> cachedTex;
		if ( cfg.enableIncrementalCache ) {
			if ( auto fastHex = cache.tryFastDigest( rel, tp, opts ); fastHex.has_value() ) {
				if ( auto blob = cache.loadObjectBytes( *fastHex ); blob.has_value() ) {
					cachedTex = cooker_detail::deserializeCachedTexture( *blob );
				}
			}
		}
		if ( cachedTex.has_value() ) {
			++cacheHits;
			texUuidByPath[std::filesystem::weakly_canonical( tp, ec )] = cachedTex->assetUuid;
			textures.push_back( std::move( *cachedTex ) );
			continue;
		}

		auto digRes = cache.computeContentHash( tp, {}, opts, rel );
		if ( !digRes ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( digRes ).error() );
		}
		const std::string digHex = digRes.value().toHex();
		if ( cfg.enableIncrementalCache ) {
			if ( auto blob = cache.loadObjectBytes( digHex ); blob.has_value() ) {
				cachedTex = cooker_detail::deserializeCachedTexture( *blob );
			}
		}
		if ( cachedTex.has_value() ) {
			++cacheHits;
			texUuidByPath[std::filesystem::weakly_canonical( tp, ec )] = cachedTex->assetUuid;
			textures.push_back( std::move( *cachedTex ) );
			continue;
		}

		auto dec = decodeTextureFile( tp, cfg );
		if ( !dec ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( dec ).error() );
		}
		auto mipsRes = generateMipPyramid( dec.value().width, dec.value().height, dec.value().rgba, filterKind, srgb,
										   cfg.kaiserRadius, cfg.kaiserBeta );
		if ( !mipsRes ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( mipsRes ).error() );
		}
		CookedTextureData tex{};
		tex.name = rel;
		tex.assetUuid = deriveCookUuid( "tex:" + rel );
		tex.contentHash = digRes.value();
		tex.width = dec.value().width;
		tex.height = dec.value().height;
		tex.format = srgb ? CookTextureFormat::Rgba8Srgb : CookTextureFormat::Rgba8Unorm;
		tex.filterKind = filterKind;
		tex.mips = std::move( mipsRes ).value();
		if ( cfg.enableIncrementalCache ) {
			const auto ser = cooker_detail::serializeCachedTexture( tex );
			const std::array<std::filesystem::path, 1> tracked{ tp };
			auto stRes = cache.storeObjectBytes( rel, digHex, tracked, opts, ser );
			if ( !stRes ) {
				return cookFrontendErr<CookDirectoryReport>( std::move( stRes ).error() );
			}
		}
		++cookedCount;
		texUuidByPath[std::filesystem::weakly_canonical( tp, ec )] = tex.assetUuid;
		textures.push_back( std::move( tex ) );
	}

	// 2. Cook standalone material manifests (.mat.json / .material.json)
	for ( const auto& mp : matFiles ) {
		const std::string rel = std::filesystem::relative( mp, inRoot, ec ).generic_string();
		const std::string opts = "mat|" + rel;
		auto rawMat = cooker_detail::readFileBytes( mp );
		if ( !rawMat ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( rawMat ).error() );
		}
		const std::string_view mtxt( reinterpret_cast<const char*>( rawMat.value().data() ), rawMat.value().size() );
		auto mdoc = engine::core::parseConfigJson( mtxt, mp.string() );
		if ( !mdoc || !mdoc.value().isObject() ) {
			return cookFrontendErr<CookDirectoryReport>( CookFrontendErrorCode::ParseError, mp.string(),
														 "invalid material JSON" );
		}
		const auto& mo = mdoc.value().asObject();
		std::vector<std::filesystem::path> depPaths;
		Uuid albedoU{};
		Uuid normalU{};
		if ( const auto* av = mo.find( "albedoTexture" ); av && av->isString() && !av->asString().empty() ) {
			const auto ap = std::filesystem::weakly_canonical( mp.parent_path() / av->asString(), ec );
			depPaths.push_back( ap );
			if ( auto it = texUuidByPath.find( ap ); it != texUuidByPath.end() ) {
				albedoU = it->second;
			}
		}
		if ( const auto* nv = mo.find( "normalTexture" ); nv && nv->isString() && !nv->asString().empty() ) {
			const auto np = std::filesystem::weakly_canonical( mp.parent_path() / nv->asString(), ec );
			depPaths.push_back( np );
			if ( auto it = texUuidByPath.find( np ); it != texUuidByPath.end() ) {
				normalU = it->second;
			}
		}

		bool matHit = false;
		if ( cfg.enableIncrementalCache && cache.tryFastDigest( rel, mp, opts ).has_value() ) {
			matHit = true;
		}
		auto digRes = cache.computeContentHash( mp, depPaths, opts, rel );
		if ( !digRes ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( digRes ).error() );
		}
		CookedMaterialData mat{};
		mat.name = ( mo.find( "name" ) && mo.find( "name" )->isString() ) ? mo.find( "name" )->asString() : rel;
		mat.assetUuid = deriveCookUuid( "mat:" + rel );
		mat.contentHash = digRes.value();
		mat.albedoTexUuid = albedoU;
		mat.normalTexUuid = normalU;
		mat.roughness = ( mo.find( "roughness" ) && mo.find( "roughness" )->isNumber() )
							? static_cast<float>( mo.find( "roughness" )->asNumber() )
							: cfg.defaultRoughness;
		mat.metallic = ( mo.find( "metallic" ) && mo.find( "metallic" )->isNumber() )
						   ? static_cast<float>( mo.find( "metallic" )->asNumber() )
						   : cfg.defaultMetallic;
		if ( const auto* bcv = mo.find( "baseColor" ); bcv && bcv->isArray() && bcv->asArray().size() == 4u ) {
			for ( size_t c = 0u; c < 4u; ++c ) {
				mat.baseColor[c] = static_cast<float>( bcv->asArray()[c].asNumber() );
			}
		}
		if ( const auto* ds = mo.find( "doubleSided" ); ds && ds->isBool() && ds->asBool() ) {
			mat.flags |= kMatFlagDoubleSided;
		}
		if ( const auto* ac = mo.find( "alphaCutout" ); ac && ac->isBool() && ac->asBool() ) {
			mat.flags |= kMatFlagAlphaCutout;
		}
		if ( const auto* cd = mo.find( "conductive" ); cd && cd->isBool() && cd->asBool() ) {
			mat.flags |= kMatFlagConductive;
		}
		if ( albedoU ) {
			depEdges.push_back( CookDependencyInput{ mat.assetUuid, albedoU, CookDependencyKind::Texture } );
		}
		if ( normalU ) {
			depEdges.push_back( CookDependencyInput{ mat.assetUuid, normalU, CookDependencyKind::Texture } );
		}
		if ( matHit ) {
			++cacheHits;
		} else {
			if ( cfg.enableIncrementalCache ) {
				std::vector<std::filesystem::path> tracked{ mp };
				tracked.insert( tracked.end(), depPaths.begin(), depPaths.end() );
				const std::array<uint8_t, 1> marker{ 1u };
				(void)cache.storeObjectBytes( rel, digRes.value().toHex(), tracked, opts, marker );
			}
			++cookedCount;
		}
		materials.push_back( std::move( mat ) );
	}

	// 3. Cook meshes (.gltf / .glb / .obj)
	for ( const auto& fp : meshFiles ) {
		const std::string rel = std::filesystem::relative( fp, inRoot, ec ).generic_string();
		const std::string opts = "mesh|" + rel + "|" + std::to_string( cfg.maxMeshletVertices ) + "|" +
								 std::to_string( cfg.maxMeshletTriangles );

		std::vector<CookedMeshData> gMeshes;
		std::vector<CookedMaterialData> gMats;
		std::vector<CookDependencyInput> gDeps;
		bool loadedFromCache = false;

		if ( cfg.enableIncrementalCache ) {
			if ( auto fastHex = cache.tryFastDigest( rel, fp, opts ); fastHex.has_value() ) {
				if ( auto blob = cache.loadObjectBytes( *fastHex ); blob.has_value() ) {
					loadedFromCache = cooker_detail::deserializeCachedMeshGroup( *blob, gMeshes, gMats, gDeps );
				}
			}
		}

		if ( !loadedFromCache ) {
			std::string ext = fp.extension().string();
			std::transform( ext.begin(), ext.end(), ext.begin(),
							[]( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
			ParsedGltfScene parsed{};
			if ( ext == ".gltf" || ext == ".glb" ) {
				auto gltfRes = parseGltfOrGlbFile( fp );
				if ( !gltfRes ) {
					return cookFrontendErr<CookDirectoryReport>( std::move( gltfRes ).error() );
				}
				parsed = std::move( gltfRes ).value();
			} else {
				auto objRes = parseObjFile( fp );
				if ( !objRes ) {
					return cookFrontendErr<CookDirectoryReport>( std::move( objRes ).error() );
				}
				parsed.meshes.push_back( std::move( objRes ).value() );
			}

			auto digRes = cache.computeContentHash( fp, parsed.externalDependencies, opts, rel );
			if ( !digRes ) {
				return cookFrontendErr<CookDirectoryReport>( std::move( digRes ).error() );
			}
			const std::string digHex = digRes.value().toHex();

			if ( cfg.enableIncrementalCache ) {
				if ( auto blob = cache.loadObjectBytes( digHex ); blob.has_value() ) {
					loadedFromCache = cooker_detail::deserializeCachedMeshGroup( *blob, gMeshes, gMats, gDeps );
				}
			}

			if ( !loadedFromCache ) {
				for ( size_t rmi = 0u; rmi < parsed.materials.size(); ++rmi ) {
					const auto& rm = parsed.materials[rmi];
					CookedMaterialData cm{};
					cm.name = rm.name;
					cm.assetUuid = deriveCookUuid( "mat:" + rel + ":" + std::to_string( rmi ) + ":" + rm.name );
					cm.contentHash = digRes.value();
					if ( rm.albedoPath.has_value() ) {
						if ( auto it = texUuidByPath.find( *rm.albedoPath ); it != texUuidByPath.end() ) {
							cm.albedoTexUuid = it->second;
						}
					}
					if ( rm.normalPath.has_value() ) {
						if ( auto it = texUuidByPath.find( *rm.normalPath ); it != texUuidByPath.end() ) {
							cm.normalTexUuid = it->second;
						}
					}
					cm.baseColor = rm.baseColor;
					cm.roughness = rm.roughness;
					cm.metallic = rm.metallic;
					cm.flags = rm.flags;
					if ( cm.albedoTexUuid ) {
						gDeps.push_back(
							CookDependencyInput{ cm.assetUuid, cm.albedoTexUuid, CookDependencyKind::Texture } );
					}
					if ( cm.normalTexUuid ) {
						gDeps.push_back(
							CookDependencyInput{ cm.assetUuid, cm.normalTexUuid, CookDependencyKind::Texture } );
					}
					gMats.push_back( std::move( cm ) );
				}

				for ( size_t mi = 0u; mi < parsed.meshes.size(); ++mi ) {
					const auto& rm = parsed.meshes[mi];
					if ( rm.positions.empty() || rm.indices.size() < 3u ) {
						continue;
					}
					auto verts = computeNormalsAndTangents( rm.positions, rm.normals, rm.uvs, rm.tangents, rm.indices );
					const uint32_t localMatIdx = rm.materialIndex.value_or( 0u );
					auto mls = buildMeshlets( rm.positions, rm.indices, localMatIdx, cfg.maxMeshletVertices,
											  cfg.maxMeshletTriangles, cfg.meshletIslandProbeLimit );
					std::array<float, 3> bmin{ rm.positions[0].x, rm.positions[0].y, rm.positions[0].z };
					std::array<float, 3> bmax = bmin;
					for ( const auto& p : rm.positions ) {
						bmin[0] = std::min( bmin[0], p.x );
						bmin[1] = std::min( bmin[1], p.y );
						bmin[2] = std::min( bmin[2], p.z );
						bmax[0] = std::max( bmax[0], p.x );
						bmax[1] = std::max( bmax[1], p.y );
						bmax[2] = std::max( bmax[2], p.z );
					}
					const Uuid meshUuid = deriveCookUuid( "mesh:" + rel + ":" + std::to_string( mi ) + ":" + rm.name );
					if ( rm.materialIndex.has_value() && *rm.materialIndex < gMats.size() ) {
						gDeps.push_back( CookDependencyInput{ meshUuid, gMats[*rm.materialIndex].assetUuid,
															  CookDependencyKind::Material } );
					}
					CookedMeshData cm{};
					cm.name = rel + "#" + rm.name;
					cm.assetUuid = meshUuid;
					cm.contentHash = digRes.value();
					cm.vertices = std::move( verts );
					cm.meshlets = std::move( mls );
					cm.boundsMin = bmin;
					cm.boundsMax = bmax;
					if ( localMatIdx < gMats.size() ) {
						cm.materialName = gMats[localMatIdx].name;
					}
					cm.materialIndex = localMatIdx;
					gMeshes.push_back( std::move( cm ) );
				}

				if ( cfg.enableIncrementalCache ) {
					const auto ser = cooker_detail::serializeCachedMeshGroup( gMeshes, gMats, gDeps );
					std::vector<std::filesystem::path> tracked{ fp };
					tracked.insert( tracked.end(), parsed.externalDependencies.begin(),
									parsed.externalDependencies.end() );
					auto stRes = cache.storeObjectBytes( rel, digHex, tracked, opts, ser );
					if ( !stRes ) {
						return cookFrontendErr<CookDirectoryReport>( std::move( stRes ).error() );
					}
				}
				++cookedCount;
			} else {
				++cacheHits;
			}
		} else {
			++cacheHits;
		}

		const uint32_t matBase = static_cast<uint32_t>( materials.size() );
		for ( auto& mt : gMats ) {
			materials.push_back( std::move( mt ) );
		}
		for ( auto& gm : gMeshes ) {
			if ( !gMats.empty() ) {
				gm.materialIndex += matBase;
				for ( auto& ml : gm.meshlets ) {
					ml.materialIndex = gm.materialIndex;
				}
			}
			meshes.push_back( std::move( gm ) );
		}
		depEdges.insert( depEdges.end(), gDeps.begin(), gDeps.end() );
	}

	if ( cfg.enableIncrementalCache ) {
		auto saveRes = cache.saveIndex();
		if ( !saveRes ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( saveRes ).error() );
		}
	}

	cooker_detail::CookSha256 sigHasher;
	for ( const auto& m : meshes ) {
		sigHasher.update( m.contentHash.bytes );
	}
	for ( const auto& t : textures ) {
		sigHasher.update( t.contentHash.bytes );
	}
	for ( const auto& mt : materials ) {
		sigHasher.update( mt.contentHash.bytes );
	}
	const std::string bundleSig = sigHasher.finish().toHex();
	const std::filesystem::path sigPath = cacheDir / ( outPath.filename().string() + ".sig" );

	bool reusedBundle = false;
	std::vector<uint8_t> bundleBytes;
	if ( cfg.enableIncrementalCache && cookedCount == 0u && std::filesystem::is_regular_file( outPath, ec ) &&
		 std::filesystem::is_regular_file( sigPath, ec ) ) {
		auto prevSigRes = cooker_detail::readFileBytes( sigPath );
		if ( prevSigRes ) {
			std::string prevSig( reinterpret_cast<const char*>( prevSigRes.value().data() ),
								 prevSigRes.value().size() );
			while ( !prevSig.empty() && ( prevSig.back() == '\n' || prevSig.back() == '\r' || prevSig.back() == ' ' ) ) {
				prevSig.pop_back();
			}
			if ( prevSig == bundleSig ) {
				auto prevBundle = cooker_detail::readFileBytes( outPath );
				if ( prevBundle ) {
					bundleBytes = std::move( prevBundle ).value();
					reusedBundle = true;
				}
			}
		}
	}

	if ( !reusedBundle ) {
		auto emitRes = emitOrckBundle( outPath.stem().string(), meshes, textures, materials, depEdges, cfg );
		if ( !emitRes ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( emitRes ).error() );
		}
		bundleBytes = std::move( emitRes ).value();
		auto wr = writeOrckBundleAtomic( outPath, bundleBytes );
		if ( !wr ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( wr ).error() );
		}
		if ( cfg.enableIncrementalCache ) {
			(void)cooker_detail::atomicWriteFileBytes(
				sigPath,
				std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( bundleSig.data() ), bundleSig.size() ) );
		}
	}

	auto sumRes = validateOrckBundleSummary( bundleBytes, cfg );
	if ( !sumRes ) {
		return cookFrontendErr<CookDirectoryReport>( std::move( sumRes ).error() );
	}
	const double elapsedMs =
		std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();

	if ( !manifestOut.empty() ) {
		std::ostringstream oss;
		oss << "{\n"
			<< "  \"bundle_path\": ";
		cooker_detail::appendJsonString( oss, outPath.string() );
		oss << ",\n  \"bundle_uuid\": \"" << formatUuidString( sumRes.value().bundleUuid ) << "\",\n"
			<< "  \"total_bytes\": " << sumRes.value().totalBytes << ",\n"
			<< "  \"cooked_count\": " << cookedCount << ",\n"
			<< "  \"cache_hits\": " << cacheHits << ",\n"
			<< "  \"reused_bundle\": " << ( reusedBundle ? "true" : "false" ) << ",\n"
			<< "  \"counts\": {\"assets\": " << sumRes.value().assets << ", \"meshes\": " << sumRes.value().meshes
			<< ", \"meshlets\": " << sumRes.value().meshlets << ", \"vertices\": " << sumRes.value().vertices
			<< ", \"textures\": " << sumRes.value().textures << ", \"mip_levels\": " << sumRes.value().mips
			<< ", \"materials\": " << sumRes.value().materials << ", \"dependencies\": " << sumRes.value().dependencies
			<< "}\n}\n";
		const std::string mtext = oss.str();
		auto wr = cooker_detail::atomicWriteFileBytes(
			manifestOut, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( mtext.data() ), mtext.size() ) );
		if ( !wr ) {
			return cookFrontendErr<CookDirectoryReport>( std::move( wr ).error() );
		}
	}

	CookDirectoryReport rep{};
	rep.bundlePath = outPath;
	rep.summary = sumRes.value();
	rep.cookedCount = cookedCount;
	rep.cacheHits = cacheHits;
	rep.reusedBundle = reusedBundle;
	rep.elapsedMs = elapsedMs;
	return cookFrontendOk<CookDirectoryReport>( std::move( rep ) );
}

// ============================================================================
// CookCanaryValidator — Full Interchange + ORCK Auditor & All 18 Canaries
// Full parity with Tools/validate-cooked-assets.py
// ============================================================================

class CookCanaryValidator {
	AssetCookerFrontendsConfig cfg_{};
	AssetValidator baseValidator_{};

	static bool isForbiddenOslNodeType( std::string_view t ) noexcept {
		return t == "ShaderNodeScript" || t == "OSL" || t == "OslScriptNode" || t == "aiOslShader" ||
			   t == "OSLShader" || t == "oslShader";
	}

	static bool isFinite3Arr( const float v[3] ) noexcept {
		return std::isfinite( v[0] ) && std::isfinite( v[1] ) && std::isfinite( v[2] );
	}

public:
	CookCanaryValidator() : cfg_{}, baseValidator_( cfg_.toValidatorConfig() ) {}
	explicit CookCanaryValidator( AssetCookerFrontendsConfig cfg )
		: cfg_( std::move( cfg ) ), baseValidator_( cfg_.toValidatorConfig() ) {}

	[[nodiscard]] const AssetCookerFrontendsConfig& config() const noexcept { return cfg_; }

	// Recompute IEEE-802.3 CRC32 of an ORCK bundle in-place.
	static void recomputeOrckCrcInPlace( std::vector<uint8_t>& blob ) noexcept {
		if ( blob.size() < sizeof( CookBundleHeader ) ) {
			return;
		}
		constexpr uint32_t kZero = 0u;
		std::memcpy( blob.data() + kOrckCrc32FieldOffset, &kZero, sizeof( kZero ) );
		const uint32_t crc = CookBundleView::computeBundleCrc32( blob );
		std::memcpy( blob.data() + kOrckCrc32FieldOffset, &crc, sizeof( crc ) );
	}

	// Rebuild a valid ORCK bundle with an explicit 2-edge cycle (mesh -> mat -> mesh) + valid CRC32.
	[[nodiscard]] static std::vector<uint8_t> injectOrckDependencyCycle( std::span<const uint8_t> blob ) {
		if ( blob.size() < sizeof( CookBundleHeader ) ) {
			return std::vector<uint8_t>( blob.begin(), blob.end() );
		}
		CookBundleHeader h{};
		std::memcpy( &h, blob.data(), sizeof( h ) );
		if ( h.dependencyCount == 0u || h.dependenciesOffset + sizeof( CookDependencyEdge ) > blob.size() ) {
			return std::vector<uint8_t>( blob.begin(), blob.end() );
		}
		CookDependencyEdge first{};
		std::memcpy( &first, blob.data() + h.dependenciesOffset, sizeof( first ) );
		std::array<CookDependencyEdge, 2> cyclicDeps{
			CookDependencyEdge{ first.fromUuid, first.toUuid, first.kind, 0u },
			CookDependencyEdge{ first.toUuid, first.fromUuid, first.kind, 0u },
		};

		auto sliceOf = [&]( uint32_t off, size_t bytes ) -> std::vector<uint8_t> {
			if ( bytes == 0u || off + bytes > blob.size() ) {
				return {};
			}
			return std::vector<uint8_t>( blob.data() + off, blob.data() + off + bytes );
		};

		std::array<std::vector<uint8_t>, 12> secs = {
			sliceOf( h.assetsOffset, size_t( h.assetCount ) * sizeof( CookAssetRecord ) ),
			std::vector<uint8_t>( reinterpret_cast<const uint8_t*>( cyclicDeps.data() ),
								  reinterpret_cast<const uint8_t*>( cyclicDeps.data() ) + sizeof( cyclicDeps ) ),
			sliceOf( h.meshesOffset, size_t( h.meshCount ) * sizeof( CookMeshDesc ) ),
			sliceOf( h.meshletsOffset, size_t( h.meshletCount ) * sizeof( CookMeshletDesc ) ),
			sliceOf( h.verticesOffset, size_t( h.vertexCount ) * sizeof( CookVertex ) ),
			sliceOf( h.vertexIndicesOffset, size_t( h.vertexIndexCount ) * sizeof( uint32_t ) ),
			sliceOf( h.primitiveIndicesOffset, h.primitiveIndexBytes ),
			sliceOf( h.texturesOffset, size_t( h.textureCount ) * sizeof( CookTextureDesc ) ),
			sliceOf( h.mipLevelsOffset, size_t( h.mipLevelCount ) * sizeof( CookMipDesc ) ),
			sliceOf( h.texelDataOffset, h.texelDataBytes ),
			sliceOf( h.materialsOffset, size_t( h.materialCount ) * sizeof( CookMaterialDesc ) ),
			sliceOf( h.stringTableOffset, h.stringTableBytes ),
		};

		size_t cursor = engine::core::alignUp( sizeof( CookBundleHeader ), 16u );
		std::array<uint32_t, 12> newOffs{};
		for ( size_t i = 0u; i < 12u; ++i ) {
			newOffs[i] = static_cast<uint32_t>( cursor );
			cursor = engine::core::alignUp( cursor + secs[i].size(), 16u );
		}
		h.totalBytes = cursor;
		h.dependencyCount = 2u;
		h.assetsOffset = newOffs[0];
		h.dependenciesOffset = newOffs[1];
		h.meshesOffset = newOffs[2];
		h.meshletsOffset = newOffs[3];
		h.verticesOffset = newOffs[4];
		h.vertexIndicesOffset = newOffs[5];
		h.primitiveIndicesOffset = newOffs[6];
		h.texturesOffset = newOffs[7];
		h.mipLevelsOffset = newOffs[8];
		h.texelDataOffset = newOffs[9];
		h.materialsOffset = newOffs[10];
		h.stringTableOffset = newOffs[11];
		h.crc32 = 0u;

		std::vector<uint8_t> out( cursor, 0u );
		std::memcpy( out.data(), &h, sizeof( h ) );
		for ( size_t i = 0u; i < 12u; ++i ) {
			if ( !secs[i].empty() ) {
				std::memcpy( out.data() + newOffs[i], secs[i].data(), secs[i].size() );
			}
		}
		recomputeOrckCrcInPlace( out );
		return out;
	}

	// Full parity with validate-cooked-assets.py::validate_orck_bundle (including per-vertex finiteness,
	// section bounds checks, DAG 3-color cycle detection, strict orphan reachability, & meshlet checks).
	void validateOrckBundle( std::span<const uint8_t> blob, ValidationReport& report,
							 std::span<const Uuid> rootAssets = {},
							 std::optional<bool> strictOrphansOverride = std::nullopt ) const {
		const bool strictOrphans = strictOrphansOverride.value_or( cfg_.strictOrphanCheck );
		constexpr size_t kHdrSize = sizeof( CookBundleHeader );
		if ( blob.size() < kHdrSize ) {
			report.addIssue( ValidationErrorCode::BundleHeaderCorrupt, ValidationSeverity::Error, "ORCK",
							 "Truncated bundle header" );
			return;
		}
		CookBundleHeader h{};
		std::memcpy( &h, blob.data(), kHdrSize );
		if ( h.magic != kOrraCookMagic ) {
			report.addIssue( ValidationErrorCode::BundleHeaderCorrupt, ValidationSeverity::Error, "ORCK",
							 "Invalid ORCK magic" );
			return;
		}
		if ( h.version != kOrraCookVersion ) {
			report.addIssue( ValidationErrorCode::BundleHeaderCorrupt, ValidationSeverity::Error, "ORCK",
							 "Unsupported ORCK version" );
			return;
		}
		if ( h.totalBytes != blob.size() ) {
			report.addIssue( ValidationErrorCode::BundleHeaderCorrupt, ValidationSeverity::Error, "ORCK",
							 "ORCK totalBytes mismatch" );
			return;
		}
		const uint32_t calcCrc = CookBundleView::computeBundleCrc32( blob );
		if ( h.crc32 != calcCrc ) {
			report.addIssue( ValidationErrorCode::BundleCrcMismatch, ValidationSeverity::Error, "ORCK",
							 "ORCK CRC32 mismatch" );
			return;
		}

		struct SecSpec {
			const char* name;
			uint32_t off;
			uint32_t cnt;
			size_t stride;
		};
		const std::array<SecSpec, 12> secs = { {
			{ "assets", h.assetsOffset, h.assetCount, sizeof( CookAssetRecord ) },
			{ "deps", h.dependenciesOffset, h.dependencyCount, sizeof( CookDependencyEdge ) },
			{ "meshes", h.meshesOffset, h.meshCount, sizeof( CookMeshDesc ) },
			{ "meshlets", h.meshletsOffset, h.meshletCount, sizeof( CookMeshletDesc ) },
			{ "vertices", h.verticesOffset, h.vertexCount, sizeof( CookVertex ) },
			{ "vertex_indices", h.vertexIndicesOffset, h.vertexIndexCount, sizeof( uint32_t ) },
			{ "primitive_indices", h.primitiveIndicesOffset, h.primitiveIndexBytes, 1u },
			{ "textures", h.texturesOffset, h.textureCount, sizeof( CookTextureDesc ) },
			{ "mip_levels", h.mipLevelsOffset, h.mipLevelCount, sizeof( CookMipDesc ) },
			{ "texel_data", h.texelDataOffset, h.texelDataBytes, 1u },
			{ "materials", h.materialsOffset, h.materialCount, sizeof( CookMaterialDesc ) },
			{ "strings", h.stringTableOffset, h.stringTableBytes, 1u },
		} };
		bool boundsOk = true;
		for ( const auto& s : secs ) {
			const uint64_t byteLen = static_cast<uint64_t>( s.cnt ) * static_cast<uint64_t>( s.stride );
			if ( s.off > blob.size() || ( s.cnt > 0u && ( s.off < kHdrSize || byteLen > blob.size() - s.off ) ) ) {
				report.addIssue( ValidationErrorCode::BundleHeaderCorrupt, ValidationSeverity::Error, "ORCK",
								 std::string( "Section '" ) + s.name + "' exceeds bundle bounds" );
				boundsOk = false;
			}
		}
		if ( !boundsOk ) {
			return;
		}

		// Parse asset records & dependency DAG.
		std::vector<Uuid> assetUuids( h.assetCount );
		std::vector<uint32_t> assetKinds( h.assetCount );
		std::unordered_map<Uuid, uint32_t, engine::core::UuidHash> uuidToIdx;
		uuidToIdx.reserve( h.assetCount );
		for ( uint32_t i = 0u; i < h.assetCount; ++i ) {
			CookAssetRecord rec{};
			std::memcpy( &rec, blob.data() + h.assetsOffset + size_t( i ) * sizeof( CookAssetRecord ), sizeof( rec ) );
			assetUuids[i] = rec.assetUuid;
			assetKinds[i] = rec.kind;
			uuidToIdx[rec.assetUuid] = i;
		}

		std::vector<std::vector<uint32_t>> adj( h.assetCount );
		for ( uint32_t e = 0u; e < h.dependencyCount; ++e ) {
			CookDependencyEdge edge{};
			std::memcpy( &edge, blob.data() + h.dependenciesOffset + size_t( e ) * sizeof( CookDependencyEdge ),
						 sizeof( edge ) );
			const auto itFrom = uuidToIdx.find( edge.fromUuid );
			const auto itTo = uuidToIdx.find( edge.toUuid );
			if ( itFrom == uuidToIdx.end() || itTo == uuidToIdx.end() ) {
				report.addIssue( ValidationErrorCode::BundleMissingDependency, ValidationSeverity::Error, "ORCK",
								 "Dependency edge references missing UUID", e );
				continue;
			}
			adj[itFrom->second].push_back( itTo->second );
		}

		// 3-color DFS cycle detection.
		std::vector<uint8_t> color( h.assetCount, 0u );
		bool cycleFound = false;
		auto dfs = [&]( auto&& self, uint32_t u ) -> void {
			color[u] = 1u;
			for ( const uint32_t v : adj[u] ) {
				if ( color[v] == 1u ) {
					cycleFound = true;
				} else if ( color[v] == 0u ) {
					self( self, v );
				}
			}
			color[u] = 2u;
		};
		for ( uint32_t i = 0u; i < h.assetCount; ++i ) {
			if ( color[i] == 0u ) {
				dfs( dfs, i );
			}
		}
		if ( cycleFound ) {
			report.addIssue( ValidationErrorCode::BundleDependencyCycle, ValidationSeverity::Error, "ORCK",
							 "Cyclic dependency detected in ORCK bundle DAG" );
		}

		// Strict orphan check.
		if ( strictOrphans && h.assetCount > 0u ) {
			std::vector<Uuid> roots;
			if ( !rootAssets.empty() ) {
				roots.assign( rootAssets.begin(), rootAssets.end() );
			} else {
				for ( uint32_t i = 0u; i < h.assetCount; ++i ) {
					if ( assetKinds[i] == static_cast<uint32_t>( CookAssetKind::Mesh ) ) {
						roots.push_back( assetUuids[i] );
					}
				}
			}
			if ( !roots.empty() ) {
				std::vector<uint8_t> reachable( h.assetCount, 0u );
				std::vector<uint32_t> stack;
				for ( const Uuid& ru : roots ) {
					if ( auto it = uuidToIdx.find( ru ); it != uuidToIdx.end() ) {
						if ( !reachable[it->second] ) {
							reachable[it->second] = 1u;
							stack.push_back( it->second );
						}
					} else {
						report.addIssue( ValidationErrorCode::BundleMissingDependency, ValidationSeverity::Error,
										 "ORCK", "Root asset UUID missing from ORCK directory" );
					}
				}
				while ( !stack.empty() ) {
					const uint32_t u = stack.back();
					stack.pop_back();
					for ( const uint32_t v : adj[u] ) {
						if ( !reachable[v] ) {
							reachable[v] = 1u;
							stack.push_back( v );
						}
					}
				}
				for ( uint32_t i = 0u; i < h.assetCount; ++i ) {
					if ( !reachable[i] ) {
						report.addIssue( ValidationErrorCode::BundleOrphanAsset, ValidationSeverity::Error, "ORCK",
										 "Unreferenced orphan asset in ORCK bundle", i );
					}
				}
			}
		}

		// Per-vertex finiteness validation (catches Canary #18 corrupt_orck_vertex_position_nan!).
		std::vector<CookVertex> verts( h.vertexCount );
		if ( h.vertexCount > 0u ) {
			std::memcpy( verts.data(), blob.data() + h.verticesOffset, size_t( h.vertexCount ) * sizeof( CookVertex ) );
		}
		for ( uint32_t vi = 0u; vi < h.vertexCount; ++vi ) {
			const auto& v = verts[vi];
			if ( !std::isfinite( v.px ) || !std::isfinite( v.py ) || !std::isfinite( v.pz ) ) {
				report.addIssue( ValidationErrorCode::NonFinitePosition, ValidationSeverity::Error, "ORCK",
								 "ORCK vertex has non-finite position", vi );
			}
			if ( !std::isfinite( v.nx ) || !std::isfinite( v.ny ) || !std::isfinite( v.nz ) ) {
				report.addIssue( ValidationErrorCode::NonFiniteNormal, ValidationSeverity::Error, "ORCK",
								 "ORCK vertex has non-finite normal", vi );
			}
			if ( !std::isfinite( v.u ) || !std::isfinite( v.v ) ) {
				report.addIssue( ValidationErrorCode::NonFiniteUv, ValidationSeverity::Error, "ORCK",
								 "ORCK vertex has non-finite UV", vi );
			}
		}

		std::vector<uint32_t> vIndices( h.vertexIndexCount );
		if ( h.vertexIndexCount > 0u ) {
			std::memcpy( vIndices.data(), blob.data() + h.vertexIndicesOffset,
						 size_t( h.vertexIndexCount ) * sizeof( uint32_t ) );
		}
		const uint8_t* pIndices = blob.data() + h.primitiveIndicesOffset;

		for ( uint32_t mi = 0u; mi < h.meshletCount; ++mi ) {
			CookMeshletDesc ml{};
			std::memcpy( &ml, blob.data() + h.meshletsOffset + size_t( mi ) * sizeof( CookMeshletDesc ), sizeof( ml ) );
			if ( ml.vertexCount == 0u || ml.vertexCount > cfg_.maxMeshletVertices ) {
				report.addIssue( ValidationErrorCode::MeshletVertexCapExceeded, ValidationSeverity::Error, "ORCK",
								 "Meshlet vertexCount exceeds cap", mi );
			}
			if ( ml.triangleCount == 0u || ml.triangleCount > cfg_.maxMeshletTriangles ) {
				report.addIssue( ValidationErrorCode::MeshletTriangleCapExceeded, ValidationSeverity::Error, "ORCK",
								 "Meshlet triangleCount exceeds cap", mi );
			}
			if ( h.materialCount > 0u && ml.materialIndex >= h.materialCount ) {
				report.addIssue( ValidationErrorCode::UnboundMaterialSlot, ValidationSeverity::Error, "ORCK",
								 "Meshlet materialIndex out of range", mi );
			}
			if ( !isFinite3Arr( ml.boundCenter ) || !std::isfinite( ml.boundRadius ) || ml.boundRadius < 0.0f ) {
				report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed, ValidationSeverity::Error, "ORCK",
								 "Meshlet bounds non-finite", mi );
				continue;
			}
			for ( uint32_t k = 0u; k < ml.vertexCount; ++k ) {
				if ( ml.vertexOffset + k >= h.vertexIndexCount ) {
					report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, "ORCK",
									 "Meshlet vertexOffset out of range", mi );
					break;
				}
				const uint32_t gvi = vIndices[ml.vertexOffset + k];
				if ( gvi >= h.vertexCount ) {
					report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, "ORCK",
									 "Meshlet vertex index out of range", mi );
					break;
				}
				const auto& gv = verts[gvi];
				if ( !std::isfinite( gv.px ) || !std::isfinite( gv.py ) || !std::isfinite( gv.pz ) ) {
					report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed, ValidationSeverity::Error,
									 "ORCK", "Meshlet vertex position non-finite", mi );
					break;
				}
				const float dx = gv.px - ml.boundCenter[0];
				const float dy = gv.py - ml.boundCenter[1];
				const float dz = gv.pz - ml.boundCenter[2];
				const float d = std::sqrt( dx * dx + dy * dy + dz * dz );
				if ( !std::isfinite( d ) || d > ml.boundRadius + cfg_.meshletBoundsToleranceCm ) {
					report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed, ValidationSeverity::Error,
									 "ORCK", "Meshlet vertex escapes bounding sphere", mi );
					break;
				}
			}
			for ( uint32_t k = 0u; k < ml.triangleCount * 3u; ++k ) {
				if ( ml.primitiveOffset + k >= h.primitiveIndexBytes || pIndices[ml.primitiveOffset + k] >= ml.vertexCount ) {
					report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, "ORCK",
									 "Meshlet primitive index out of bounds", mi );
					break;
				}
			}
		}
	}

	// Validate canonical `.orra_asset.json` interchange object (parity with validate-cooked-assets.py).
	void validateInterchangeJson( const engine::core::ConfigObject& asset, ValidationReport& report ) const {
		const std::string assetName = ( asset.find( "asset_name" ) && asset.find( "asset_name" )->isString() )
										  ? asset.find( "asset_name" )->asString()
										  : "unnamed";
		// 1. Materials & unconditional nested OSL shader node audit
		uint32_t matCount = 0u;
		if ( const auto* matsVal = asset.find( "materials" ); matsVal && matsVal->isArray() ) {
			const auto& matsArr = matsVal->asArray();
			matCount = static_cast<uint32_t>( matsArr.size() );
			for ( size_t mi = 0u; mi < matsArr.size(); ++mi ) {
				if ( !matsArr[mi].isObject() ) {
					continue;
				}
				const auto& mo = matsArr[mi].asObject();
				const std::string mname = ( mo.find( "name" ) && mo.find( "name" )->isString() )
											  ? mo.find( "name" )->asString()
											  : ( "mat_" + std::to_string( mi ) );
				if ( const auto* ndsVal = mo.find( "shader_nodes" ); ndsVal && ndsVal->isArray() ) {
					for ( size_t ni = 0u; ni < ndsVal->asArray().size(); ++ni ) {
						if ( !ndsVal->asArray()[ni].isObject() ) {
							continue;
						}
						const auto& nd = ndsVal->asArray()[ni].asObject();
						const std::string nt = ( nd.find( "type" ) && nd.find( "type" )->isString() )
												   ? nd.find( "type" )->asString()
												   : "";
						if ( isForbiddenOslNodeType( nt ) ) {
							report.addIssue( ValidationErrorCode::ForbiddenOslShaderNode, ValidationSeverity::Error,
											 mname, "Forbidden OSL shader node '" + nt + "'",
											 static_cast<uint32_t>( ni ) );
						}
					}
				}
			}
		}

		// 2. Skeleton hierarchy, cycles, bone length, joint limit inversion
		const auto* skelVal = asset.find( "skeleton" );
		const bool hasSkel = ( skelVal != nullptr && !skelVal->isNull() && skelVal->isObject() );
		uint32_t boneCount = 0u;
		if ( hasSkel ) {
			const auto* bonesVal = skelVal->asObject().find( "bones" );
			if ( !bonesVal || !bonesVal->isArray() || bonesVal->asArray().empty() ) {
				report.addIssue( ValidationErrorCode::EmptySkeleton, ValidationSeverity::Error, assetName,
								 "Skeleton has zero bones" );
			} else {
				const auto& bones = bonesVal->asArray();
				boneCount = static_cast<uint32_t>( bones.size() );
				std::vector<int32_t> parents( boneCount, -1 );
				for ( uint32_t bi = 0u; bi < boneCount; ++bi ) {
					if ( bones[bi].isObject() ) {
						const auto* pv = bones[bi].asObject().find( "parent" );
						parents[bi] = ( pv && pv->isInt() ) ? static_cast<int32_t>( pv->asInt() ) : -1;
					}
				}
				for ( uint32_t bi = 0u; bi < boneCount; ++bi ) {
					const int32_t p = parents[bi];
					if ( bi == 0u && p != -1 ) {
						report.addIssue( ValidationErrorCode::InvalidBoneParent, ValidationSeverity::Error, assetName,
										 "Root bone parent must be -1", bi );
					} else if ( bi > 0u && ( p < 0 || static_cast<uint32_t>( p ) >= boneCount ) ) {
						report.addIssue( ValidationErrorCode::InvalidBoneParent, ValidationSeverity::Error, assetName,
										 "Parent index out of range", bi );
					}
					int32_t cur = p;
					uint32_t hops = 0u;
					while ( cur >= 0 && static_cast<uint32_t>( cur ) < boneCount && hops <= boneCount ) {
						if ( static_cast<uint32_t>( cur ) == bi ) {
							report.addIssue( ValidationErrorCode::BoneHierarchyCycle, ValidationSeverity::Error,
											 assetName, "Bone hierarchy cycle", bi );
							break;
						}
						cur = parents[static_cast<size_t>( cur )];
						++hops;
					}
					if ( bones[bi].isObject() ) {
						const auto& bo = bones[bi].asObject();
						const auto* bp = bo.find( "bind_pos" ) ? bo.find( "bind_pos" ) : bo.find( "bind_position" );
						if ( bi > 0u && bp && bp->isArray() && bp->asArray().size() >= 3u ) {
							const double x = bp->asArray()[0].asNumber();
							const double y = bp->asArray()[1].asNumber();
							const double z = bp->asArray()[2].asNumber();
							if ( std::hypot( x, y, z ) < cfg_.minBoneLengthCm ) {
								report.addIssue( ValidationErrorCode::ZeroLengthBone, ValidationSeverity::Error,
												 assetName, "Bone shorter than min_bone_length_cm", bi );
							}
						}
						if ( const auto* limVal = bo.find( "limits" ); limVal && limVal->isObject() ) {
							const auto& lo = limVal->asObject();
							const double tMin = ( lo.find( "twist_min_rad" ) && lo.find( "twist_min_rad" )->isNumber() )
													? lo.find( "twist_min_rad" )->asNumber()
													: -1.0;
							const double tMax = ( lo.find( "twist_max_rad" ) && lo.find( "twist_max_rad" )->isNumber() )
													? lo.find( "twist_max_rad" )->asNumber()
													: 1.0;
							if ( tMin > tMax ) {
								report.addIssue( ValidationErrorCode::JointLimitInverted, ValidationSeverity::Error,
												 assetName, "Twist min > max", bi );
							}
						}
					}
				}
			}
		}

		// 3. Meshes & Blendshapes
		std::unordered_set<std::string> allBlendshapes;
		if ( const auto* meshesVal = asset.find( "meshes" ); meshesVal && meshesVal->isArray() ) {
			const auto& meshesArr = meshesVal->asArray();
			for ( uint32_t mi = 0u; mi < meshesArr.size(); ++mi ) {
				if ( !meshesArr[mi].isObject() ) {
					continue;
				}
				const auto& mo = meshesArr[mi].asObject();
				const std::string mname = ( mo.find( "name" ) && mo.find( "name" )->isString() )
											  ? mo.find( "name" )->asString()
											  : ( "mesh_" + std::to_string( mi ) );
				const int64_t matSlot =
					( mo.find( "material_slot" ) && mo.find( "material_slot" )->isInt() ) ? mo.find( "material_slot" )->asInt() : 0;
				if ( matSlot < 0 || static_cast<uint64_t>( matSlot ) >= matCount ) {
					report.addIssue( ValidationErrorCode::UnboundMaterialSlot, ValidationSeverity::Error, mname,
									 "Material slot out of range", mi );
				}
				if ( const auto* bsVal = mo.find( "blendshapes" ); bsVal && bsVal->isArray() ) {
					for ( size_t bsi = 0u; bsi < bsVal->asArray().size(); ++bsi ) {
						if ( bsVal->asArray()[bsi].isObject() ) {
							const auto* bn = bsVal->asArray()[bsi].asObject().find( "name" );
							if ( bn && bn->isString() ) {
								allBlendshapes.insert( bn->asString() );
							}
						}
					}
				}
			}
		}

		// 4. RBF Corrective targets
		if ( const auto* rbfVal = asset.find( "rbf_correctives" ); rbfVal && rbfVal->isArray() ) {
			for ( size_t ri = 0u; ri < rbfVal->asArray().size(); ++ri ) {
				if ( !rbfVal->asArray()[ri].isObject() ) {
					continue;
				}
				const auto& ro = rbfVal->asArray()[ri].asObject();
				const std::string rname = ( ro.find( "name" ) && ro.find( "name" )->isString() )
											  ? ro.find( "name" )->asString()
											  : "rbf";
				if ( const auto* posesVal = ro.find( "poses" ); posesVal && posesVal->isArray() ) {
					for ( size_t pi = 0u; pi < posesVal->asArray().size(); ++pi ) {
						if ( !posesVal->asArray()[pi].isObject() ) {
							continue;
						}
						const auto* tVal = posesVal->asArray()[pi].asObject().find( "targets" );
						if ( tVal && tVal->isObject() ) {
							for ( size_t ti = 0u; ti < tVal->asObject().size(); ++ti ) {
								const std::string& tname = tVal->asObject().memberAt( ti ).key;
								if ( allBlendshapes.find( tname ) == allBlendshapes.end() ) {
									report.addIssue( ValidationErrorCode::MissingCorrectiveTarget,
													 ValidationSeverity::Error, rname,
													 "Missing RBF corrective target '" + tname + "'" );
								}
							}
						}
					}
				}
			}
		}

		// 5. Groom strands
		if ( const auto* groomVal = asset.find( "groom" ); groomVal && groomVal->isObject() ) {
			const auto& go = groomVal->asObject();
			const int64_t expectedStrands =
				( go.find( "expected_strand_count" ) && go.find( "expected_strand_count" )->isInt() )
					? go.find( "expected_strand_count" )->asInt()
					: 0;
			const auto* stVal = go.find( "strands" );
			const size_t foundStrands = ( stVal && stVal->isArray() ) ? stVal->asArray().size() : 0u;
			if ( expectedStrands > 0 && foundStrands < static_cast<size_t>( expectedStrands ) ) {
				report.addIssue( ValidationErrorCode::DroppedGroomStrands, ValidationSeverity::Error, assetName,
								 "Dropped groom strands", static_cast<uint32_t>( foundStrands ) );
			}
		}
	}

	// Complete AssetPackage validation combining AssetValidator + extended OSL node types + full ORCK audit.
	[[nodiscard]] ValidationReport validatePackageFull( const AssetPackage& pkg ) const {
		ValidationReport report{};
		// Unconditional OSL shader audit including Maya/Arnold OSL node types.
		for ( const auto& mat : pkg.materials ) {
			for ( size_t n = 0u; n < mat.nodes.size(); ++n ) {
				if ( isForbiddenOslNodeType( mat.nodes[n].nodeType ) ) {
					report.addIssue( ValidationErrorCode::ForbiddenOslShaderNode, ValidationSeverity::Error, mat.name,
									 "Forbidden OSL node '" + mat.nodes[n].nodeName + "' in group '" +
										 mat.nodes[n].groupPath + "'",
									 static_cast<uint32_t>( n ) );
				}
			}
		}
		const uint32_t matCount = static_cast<uint32_t>( pkg.materials.size() );
		const uint32_t boneCount = pkg.hasSkeleton ? pkg.skeleton.boneCount() : 0u;
		if ( pkg.hasSkeleton ) {
			baseValidator_.validateSkeleton( pkg.skeleton, pkg.jointConstraints, pkg.packageName, report );
		}
		for ( const auto& m : pkg.meshes ) {
			baseValidator_.validateMesh( m, matCount, boneCount, report );
		}
		baseValidator_.validateCorrectivesAndGroom( pkg, report );
		if ( !pkg.cookedBundleBytes.empty() ) {
			validateOrckBundle( pkg.cookedBundleBytes, report, pkg.rootBundleAssetUuids );
		}
		return report;
	}

	// Constructs a 100% valid standalone character/rig AssetPackage + cooked ORCK bundle for canary tests.
	[[nodiscard]] AssetPackage buildStandaloneBaselinePackage() const {
		AssetPackage pkg{};
		pkg.packageName = "canary_rig";

		// 1. Native material (no OSL nodes).
		MaterialAuditRecord mat{};
		mat.name = "canary_surface";
		mat.nodes.push_back( ShaderNodeAuditRecord{ "PrincipledBSDF", "ShaderNodeBsdfPrincipled", "Root" } );
		pkg.materials.push_back( std::move( mat ) );

		// 2. 3-bone valid skeleton + joint constraint.
		pkg.hasSkeleton = true;
		pkg.skeleton.parentIndex = { -1, 0, 1 };
		pkg.skeleton.bindPos = { V3{ 0.f, 0.f, 0.f }, V3{ 0.f, 0.f, 15.f }, V3{ 0.f, 0.f, 15.f } };
		pkg.skeleton.bindRot = { engine::animation::Quat::identity(), engine::animation::Quat::identity(),
								 engine::animation::Quat::identity() };
		pkg.skeleton.bindScale = { V3{ 1.f, 1.f, 1.f }, V3{ 1.f, 1.f, 1.f }, V3{ 1.f, 1.f, 1.f } };
		pkg.skeleton.computeInverseBindPose();

		JointConstraint jc{};
		jc.boneIndex = 1u;
		jc.kind = JointKind::BallAndSocket;
		jc.swingLimitYRad = 1.0f;
		jc.swingLimitZRad = 1.0f;
		jc.twistMinRad = -0.8f;
		jc.twistMaxRad = 0.8f;
		pkg.jointConstraints.push_back( jc );

		// 3. Watertight outward-wound 8-vertex / 12-triangle closed cube mesh with normalized skin weights.
		MeshAuditRecord meshRec{};
		meshRec.name = "canary_body";
		meshRec.expectClosedManifold = true;
		meshRec.skinned = true;

		static constexpr std::array<Vec3f, 8> kCubePos = { {
			{ -10.f, -10.f, -10.f },
			{ +10.f, -10.f, -10.f },
			{ +10.f, +10.f, -10.f },
			{ -10.f, +10.f, -10.f },
			{ -10.f, -10.f, +10.f },
			{ +10.f, -10.f, +10.f },
			{ +10.f, +10.f, +10.f },
			{ -10.f, +10.f, +10.f },
		} };
		static constexpr std::array<uint32_t, 36> kCubeIdx = {
			4, 5, 6, 4, 6, 7, // +Z
			0, 2, 1, 0, 3, 2, // -Z
			1, 2, 6, 1, 6, 5, // +X
			0, 4, 7, 0, 7, 3, // -X
			3, 7, 6, 3, 6, 2, // +Y
			0, 1, 5, 0, 5, 4, // -Y
		};

		meshRec.mesh.vertices.reserve( kCubePos.size() );
		std::vector<Vec3f> rawPos( kCubePos.begin(), kCubePos.end() );
		for ( size_t i = 0u; i < kCubePos.size(); ++i ) {
			engine::geometry::SkinnedVertex sv{};
			sv.pos = V3{ kCubePos[i].x, kCubePos[i].y, kCubePos[i].z };
			const Vec3f n = cooker_detail::v3Norm( kCubePos[i] );
			sv.normal = V3{ n.x, n.y, n.z };
			sv.uv = engine::core::V2{ ( i & 1u ) ? 1.f : 0.f, ( i & 2u ) ? 1.f : 0.f };
			sv.materialSlot = 0u;
			sv.clearInfluences();
			sv.addRawInfluence( 0u, 0.6f );
			sv.addRawInfluence( 1u, 0.4f );
			meshRec.mesh.vertices.push_back( std::move( sv ) );
		}
		meshRec.mesh.indices.assign( kCubeIdx.begin(), kCubeIdx.end() );

		// Build meshlets matching the cube geometry.
		const auto cookedMls = buildMeshlets( rawPos, meshRec.mesh.indices, 0u, cfg_.maxMeshletVertices,
											  cfg_.maxMeshletTriangles, cfg_.meshletIslandProbeLimit );
		for ( const auto& ml : cookedMls ) {
			CookMeshletDesc d{};
			d.vertexOffset = static_cast<uint32_t>( meshRec.meshletVertexIndices.size() );
			d.vertexCount = static_cast<uint32_t>( ml.vertexIndices.size() );
			d.primitiveOffset = static_cast<uint32_t>( meshRec.meshletPrimitiveIndices.size() );
			d.triangleCount = ml.triangleCount;
			std::memcpy( d.boundCenter, ml.boundCenter.data(), sizeof( d.boundCenter ) );
			d.boundRadius = ml.boundRadius;
			std::memcpy( d.coneApex, ml.coneApex.data(), sizeof( d.coneApex ) );
			d.coneCutoff = ml.coneCutoff;
			std::memcpy( d.coneAxis, ml.coneAxis.data(), sizeof( d.coneAxis ) );
			d.materialIndex = 0u;
			meshRec.meshletVertexIndices.insert( meshRec.meshletVertexIndices.end(), ml.vertexIndices.begin(),
												 ml.vertexIndices.end() );
			meshRec.meshletPrimitiveIndices.insert( meshRec.meshletPrimitiveIndices.end(), ml.primitiveIndices.begin(),
													ml.primitiveIndices.end() );
			meshRec.meshlets.push_back( d );
		}
		pkg.meshes.push_back( std::move( meshRec ) );

		// 4. Corrective target & Groom strands.
		pkg.requiredCorrectiveTargets.push_back( "shoulder_raise_L" );
		pkg.correctiveTargets.push_back( CorrectiveTargetRecord{ "shoulder_raise_L", 0u, 8u, 4u } );
		pkg.expectedGroomStrandCount = 4u;
		for ( uint32_t s = 0u; s < 4u; ++s ) {
			GroomStrandRecord st{};
			st.controlPoints = { V3{ float( s ), 0.f, 10.f }, V3{ float( s ), 0.f, 12.f }, V3{ float( s ), 0.f, 14.f } };
			pkg.groomStrands.push_back( std::move( st ) );
		}

		// 5. Cooked binary ORCK bundle with Mesh -> Material dependency edge.
		const Uuid matUuid = deriveCookUuid( "mat:canary_surface" );
		const Uuid meshUuid = deriveCookUuid( "mesh:canary_body" );
		CookedMaterialData cMat{};
		cMat.name = "canary_surface";
		cMat.assetUuid = matUuid;
		cMat.contentHash = cooker_detail::sha256String( "canary_surface" );
		cMat.roughness = 0.5f;

		CookedMeshData cMesh{};
		cMesh.name = "canary_body";
		cMesh.assetUuid = meshUuid;
		cMesh.contentHash = cooker_detail::sha256String( "canary_body" );
		cMesh.vertices = pkg.meshes[0].mesh.toCookVertices();
		cMesh.meshlets = cookedMls;
		cMesh.boundsMin = { -10.f, -10.f, -10.f };
		cMesh.boundsMax = { +10.f, +10.f, +10.f };
		cMesh.materialName = "canary_surface";
		cMesh.materialIndex = 0u;

		const std::array<CookedMeshData, 1> meshesArr{ cMesh };
		const std::array<CookedMaterialData, 1> matsArr{ cMat };
		const std::array<CookDependencyInput, 1> depsArr{
			CookDependencyInput{ meshUuid, matUuid, CookDependencyKind::Material }
		};
		auto orckRes = emitOrckBundle( "canary_rig", meshesArr, {}, matsArr, depsArr, cfg_ );
		if ( orckRes ) {
			pkg.cookedBundleBytes = std::move( orckRes ).value();
			pkg.rootBundleAssetUuids = { meshUuid };
		}
		return pkg;
	}

	// Execute ALL 18 deliberate-omission canaries matching Tools/validate-cooked-assets.py!
	[[nodiscard]] CanarySuiteReport runAll18Canaries( const AssetPackage& validBaseline ) const {
		CanarySuiteReport suite{};
		const auto baseRep = validatePackageFull( validBaseline );
		suite.baselineValid = baseRep.passed;
		if ( !suite.baselineValid ) {
			return suite;
		}

		auto runOne = [&]( std::string name, ValidationErrorCode expected, auto&& mutator ) {
			AssetPackage mutated = validBaseline;
			mutator( mutated );
			const auto rep = validatePackageFull( mutated );
			const bool caught = ( !rep.passed ) && rep.hasError( expected );
			suite.results.push_back( CanaryCheckResult{ std::move( name ), expected, caught, rep.errorCount } );
			++suite.totalCanaries;
			if ( caught ) {
				++suite.caughtCanaries;
			}
		};

		// 1. strip_skin_weights
		runOne( "strip_skin_weights", ValidationErrorCode::SkinWeightUnnormalized,
				[]( AssetPackage& p ) { p.meshes[0].mesh.vertices[0].clearInfluences(); } );

		// 2. overflow_skin_influences
		const uint32_t overflowCount = cfg_.maxBoneInfluences + 1u;
		runOne( "overflow_skin_influences", ValidationErrorCode::SkinInfluenceOverflow,
				[overflowCount]( AssetPackage& p ) {
					auto& v = p.meshes[0].mesh.vertices[0];
					v.clearInfluences();
					const uint32_t bCount = std::max<uint32_t>( 1u, p.skeleton.boneCount() );
					const float eachW = 1.0f / static_cast<float>( overflowCount );
					for ( uint32_t k = 0u; k < overflowCount; ++k ) {
						v.addRawInfluence( static_cast<uint16_t>( k % bCount ), eachW );
					}
				} );

		// 3. drop_rbf_corrective_target
		runOne( "drop_rbf_corrective_target", ValidationErrorCode::MissingCorrectiveTarget,
				[]( AssetPackage& p ) { p.correctiveTargets.clear(); } );

		// 4. unbind_material_slot
		runOne( "unbind_material_slot", ValidationErrorCode::UnboundMaterialSlot, []( AssetPackage& p ) {
			for ( auto& v : p.meshes[0].mesh.vertices ) {
				v.materialSlot = 99u;
			}
		} );

		// 5. corrupt_vertex_normal_nan
		runOne( "corrupt_vertex_normal_nan", ValidationErrorCode::NonFiniteNormal, []( AssetPackage& p ) {
			p.meshes[0].mesh.vertices[0].normal.x = std::numeric_limits<float>::quiet_NaN();
		} );

		// 6. invert_joint_limit
		runOne( "invert_joint_limit", ValidationErrorCode::JointLimitInverted, []( AssetPackage& p ) {
			p.jointConstraints[0].twistMinRad = 1.2f;
			p.jointConstraints[0].twistMaxRad = -1.2f;
		} );

		// 7. drop_groom_strands
		runOne( "drop_groom_strands", ValidationErrorCode::DroppedGroomStrands,
				[]( AssetPackage& p ) { p.groomStrands.pop_back(); } );

		// 8. inject_nested_osl_shader_node
		runOne( "inject_nested_osl_shader_node", ValidationErrorCode::ForbiddenOslShaderNode,
				[]( AssetPackage& p ) {
					p.materials[0].nodes.push_back(
						ShaderNodeAuditRecord{ "OSL_Script", "ShaderNodeScript", "SkinGroup/NestedSubGroup" } );
				} );

		// 9. invert_mesh_winding
		runOne( "invert_mesh_winding", ValidationErrorCode::InvertedWinding, []( AssetPackage& p ) {
			auto& idx = p.meshes[0].mesh.indices;
			for ( size_t t = 0u; t + 2u < idx.size(); t += 3u ) {
				std::swap( idx[t + 1u], idx[t + 2u] );
			}
		} );

		// 10. bone_hierarchy_cycle
		runOne( "bone_hierarchy_cycle", ValidationErrorCode::BoneHierarchyCycle,
				[]( AssetPackage& p ) { p.skeleton.parentIndex[1] = 2; } );

		// 11. corrupt_orck_bundle_crc
		runOne( "corrupt_orck_bundle_crc", ValidationErrorCode::BundleCrcMismatch,
				[]( AssetPackage& p ) { p.cookedBundleBytes.back() ^= 0x5Au; } );

		// 12. inject_orck_dependency_cycle
		runOne( "inject_orck_dependency_cycle", ValidationErrorCode::BundleDependencyCycle, []( AssetPackage& p ) {
			p.cookedBundleBytes = injectOrckDependencyCycle( p.cookedBundleBytes );
		} );

		// 13. strip_all_skin_weights
		runOne( "strip_all_skin_weights", ValidationErrorCode::SkinWeightUnnormalized, []( AssetPackage& p ) {
			for ( auto& v : p.meshes[0].mesh.vertices ) {
				v.clearInfluences();
			}
		} );

		// 14. strip_skeleton_from_skinned
		runOne( "strip_skeleton_from_skinned", ValidationErrorCode::EmptySkeleton, []( AssetPackage& p ) {
			p.hasSkeleton = false;
			p.skeleton = SkeletonData{};
		} );

		// 15. strip_all_materials
		runOne( "strip_all_materials", ValidationErrorCode::UnboundMaterialSlot,
				[]( AssetPackage& p ) { p.materials.clear(); } );

		// 16. corrupt_orck_assets_offset_oob (with valid recomputed CRC)
		runOne( "corrupt_orck_assets_offset_oob", ValidationErrorCode::BundleHeaderCorrupt, []( AssetPackage& p ) {
			CookBundleHeader h{};
			std::memcpy( &h, p.cookedBundleBytes.data(), sizeof( h ) );
			h.assetsOffset = static_cast<uint32_t>( p.cookedBundleBytes.size() + 4096u );
			std::memcpy( p.cookedBundleBytes.data(), &h, sizeof( h ) );
			recomputeOrckCrcInPlace( p.cookedBundleBytes );
		} );

		// 17. corrupt_orck_pidx_offset_oob (with valid recomputed CRC)
		runOne( "corrupt_orck_pidx_offset_oob", ValidationErrorCode::BundleHeaderCorrupt, []( AssetPackage& p ) {
			CookBundleHeader h{};
			std::memcpy( &h, p.cookedBundleBytes.data(), sizeof( h ) );
			h.primitiveIndicesOffset = static_cast<uint32_t>( p.cookedBundleBytes.size() + 128u );
			std::memcpy( p.cookedBundleBytes.data(), &h, sizeof( h ) );
			recomputeOrckCrcInPlace( p.cookedBundleBytes );
		} );

		// 18. corrupt_orck_vertex_position_nan (with valid recomputed CRC)
		runOne( "corrupt_orck_vertex_position_nan", ValidationErrorCode::NonFinitePosition, []( AssetPackage& p ) {
			CookBundleHeader h{};
			std::memcpy( &h, p.cookedBundleBytes.data(), sizeof( h ) );
			const float nanVal = std::numeric_limits<float>::quiet_NaN();
			std::memcpy( p.cookedBundleBytes.data() + h.verticesOffset, &nanVal, sizeof( nanVal ) );
			recomputeOrckCrcInPlace( p.cookedBundleBytes );
		} );

		return suite;
	}

	[[nodiscard]] CanarySuiteReport runAll18Canaries() const {
		return runAll18Canaries( buildStandaloneBaselinePackage() );
	}
};

} // namespace engine::cooker
