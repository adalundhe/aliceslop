#pragma once

#include "Engine/Bridge/DccBridgeEngine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <poll.h>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <zlib.h>

namespace engine::bridge {

// ============================================================================
// Pure C++20 Cryptographic Primitives (SHA-1 for UUIDv5, FIPS 180-4 SHA-256)
// and Canonical UUIDv5 Matching OrraMetal's Shared Namespace
// ============================================================================

namespace detail {

// Canonical OrraMetal UUIDv5 namespace: 7f3b92e1-4c8d-5a12-9e6f-0b3c1d2e4f5a
inline constexpr std::array<uint8_t, 16> kOrraUuidNamespaceBytes = {
	0x7Fu, 0x3Bu, 0x92u, 0xE1u, 0x4Cu, 0x8Du, 0x5Au, 0x12u,
	0x9Eu, 0x6Fu, 0x0Bu, 0x3Cu, 0x1Du, 0x2Eu, 0x4Fu, 0x5Au,
};

inline constexpr uint32_t rotl32( uint32_t x, uint32_t n ) noexcept {
	return ( x << n ) | ( x >> ( 32u - n ) );
}

inline constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
	return ( x >> n ) | ( x << ( 32u - n ) );
}

inline uint16_t readU16LE( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8u ) );
}

inline uint16_t readU16BE( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( ( uint16_t( p[0] ) << 8u ) | uint16_t( p[1] ) );
}

inline uint32_t readU32LE( const uint8_t* p ) noexcept {
	return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8u ) | ( uint32_t( p[2] ) << 16u ) |
		   ( uint32_t( p[3] ) << 24u );
}

inline uint32_t readU32BE( const uint8_t* p ) noexcept {
	return ( uint32_t( p[0] ) << 24u ) | ( uint32_t( p[1] ) << 16u ) | ( uint32_t( p[2] ) << 8u ) |
		   uint32_t( p[3] );
}

inline uint64_t readU64LE( const uint8_t* p ) noexcept {
	return uint64_t( readU32LE( p ) ) | ( uint64_t( readU32LE( p + 4 ) ) << 32u );
}

inline uint64_t readU64BE( const uint8_t* p ) noexcept {
	return ( uint64_t( readU32BE( p ) ) << 32u ) | uint64_t( readU32BE( p + 4 ) );
}

inline float readF32Endian( const uint8_t* p, bool littleEndian ) noexcept {
	const uint32_t bits = littleEndian ? readU32LE( p ) : readU32BE( p );
	float f = 0.f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
}

inline double readF64Endian( const uint8_t* p, bool littleEndian ) noexcept {
	const uint64_t bits = littleEndian ? readU64LE( p ) : readU64BE( p );
	double d = 0.0;
	std::memcpy( &d, &bits, sizeof( d ) );
	return d;
}

inline std::array<uint8_t, 20> sha1Digest( std::span<const uint8_t> data ) {
	uint32_t h0 = 0x67452301u;
	uint32_t h1 = 0xEFCDAB89u;
	uint32_t h2 = 0x98BADCFEu;
	uint32_t h3 = 0x10325476u;
	uint32_t h4 = 0xC3D2E1F0u;

	const uint64_t bitLen = uint64_t( data.size() ) * 8ull;
	const size_t padZeroes = ( 55u - ( data.size() % 64u ) + 64u ) % 64u;
	std::vector<uint8_t> padded;
	padded.reserve( data.size() + 1u + padZeroes + 8u );
	padded.insert( padded.end(), data.begin(), data.end() );
	padded.push_back( 0x80u );
	padded.insert( padded.end(), padZeroes, 0u );
	for ( int i = 7; i >= 0; --i ) {
		padded.push_back( static_cast<uint8_t>( ( bitLen >> ( i * 8 ) ) & 0xFFu ) );
	}

	uint32_t w[80]{};
	for ( size_t off = 0u; off < padded.size(); off += 64u ) {
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = readU32BE( padded.data() + off + i * 4u );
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
	}

	std::array<uint8_t, 20> out{};
	const uint32_t hs[5] = { h0, h1, h2, h3, h4 };
	for ( size_t i = 0u; i < 5u; ++i ) {
		out[i * 4u + 0u] = static_cast<uint8_t>( ( hs[i] >> 24u ) & 0xFFu );
		out[i * 4u + 1u] = static_cast<uint8_t>( ( hs[i] >> 16u ) & 0xFFu );
		out[i * 4u + 2u] = static_cast<uint8_t>( ( hs[i] >> 8u ) & 0xFFu );
		out[i * 4u + 3u] = static_cast<uint8_t>( hs[i] & 0xFFu );
	}
	return out;
}

inline std::array<uint8_t, 32> sha256Digest( std::span<const uint8_t> data ) {
	static constexpr uint32_t kK[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};

	uint32_t h[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
	};

	const uint64_t bitLen = uint64_t( data.size() ) * 8ull;
	const size_t padZeroes = ( 55u - ( data.size() % 64u ) + 64u ) % 64u;
	std::vector<uint8_t> padded;
	padded.reserve( data.size() + 1u + padZeroes + 8u );
	padded.insert( padded.end(), data.begin(), data.end() );
	padded.push_back( 0x80u );
	padded.insert( padded.end(), padZeroes, 0u );
	for ( int i = 7; i >= 0; --i ) {
		padded.push_back( static_cast<uint8_t>( ( bitLen >> ( i * 8 ) ) & 0xFFu ) );
	}

	uint32_t w[64]{};
	for ( size_t off = 0u; off < padded.size(); off += 64u ) {
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = readU32BE( padded.data() + off + i * 4u );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}

		uint32_t a = h[0];
		uint32_t b = h[1];
		uint32_t c = h[2];
		uint32_t d = h[3];
		uint32_t e = h[4];
		uint32_t f = h[5];
		uint32_t g = h[6];
		uint32_t hh = h[7];

		for ( size_t i = 0u; i < 64u; ++i ) {
			const uint32_t s1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = hh + s1 + ch + kK[i] + w[i];
			const uint32_t s0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = s0 + maj;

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
	}

	std::array<uint8_t, 32> out{};
	for ( size_t i = 0u; i < 8u; ++i ) {
		out[i * 4u + 0u] = static_cast<uint8_t>( ( h[i] >> 24u ) & 0xFFu );
		out[i * 4u + 1u] = static_cast<uint8_t>( ( h[i] >> 16u ) & 0xFFu );
		out[i * 4u + 2u] = static_cast<uint8_t>( ( h[i] >> 8u ) & 0xFFu );
		out[i * 4u + 3u] = static_cast<uint8_t>( h[i] & 0xFFu );
	}
	return out;
}

inline std::string toHexLower( std::span<const uint8_t> bytes ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( bytes.size() * 2u );
	for ( uint8_t b : bytes ) {
		out.push_back( kHex[( b >> 4u ) & 0xFu] );
		out.push_back( kHex[b & 0xFu] );
	}
	return out;
}

inline std::string toLowerAscii( std::string_view input ) {
	std::string out;
	out.reserve( input.size() );
	for ( char ch : input ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

inline std::string_view trimAscii( std::string_view s ) noexcept {
	while ( !s.empty() && std::isspace( static_cast<unsigned char>( s.front() ) ) ) {
		s.remove_prefix( 1u );
	}
	while ( !s.empty() && std::isspace( static_cast<unsigned char>( s.back() ) ) ) {
		s.remove_suffix( 1u );
	}
	return s;
}

inline std::string utcNowIso8601() {
	const auto now = std::chrono::system_clock::now();
	const std::time_t tt = std::chrono::system_clock::to_time_t( now );
	std::tm utcTm{};
	::gmtime_r( &tt, &utcTm );
	char buf[32]{};
	std::strftime( buf, sizeof( buf ), "%Y-%m-%dT%H:%M:%SZ", &utcTm );
	return std::string( buf );
}

inline bool parseFiniteFloat( std::string_view tok, float& out ) noexcept {
	tok = trimAscii( tok );
	if ( tok.empty() ) {
		return false;
	}
	std::string tmp( tok );
	char* endPtr = nullptr;
	errno = 0;
	const double v = std::strtod( tmp.c_str(), &endPtr );
	if ( endPtr != tmp.c_str() + tmp.size() || !std::isfinite( v ) ||
		 std::fabs( v ) > double( std::numeric_limits<float>::max() ) ) {
		return false;
	}
	out = static_cast<float>( v );
	return true;
}

inline bool parseInt64Strict( std::string_view tok, int64_t& out ) noexcept {
	tok = trimAscii( tok );
	if ( tok.empty() ) {
		return false;
	}
	int64_t v = 0;
	const auto res = std::from_chars( tok.data(), tok.data() + tok.size(), v );
	if ( res.ec != std::errc{} || res.ptr != tok.data() + tok.size() ) {
		return false;
	}
	out = v;
	return true;
}

inline void appendFiniteFloatJson( std::ostringstream& oss, float val ) {
	if ( !std::isfinite( val ) ) {
		oss << "0.0";
		return;
	}
	if ( val == 0.f ) {
		oss << "0.0";
		return;
	}
	std::array<char, 48> buf{};
	const auto res = std::to_chars( buf.data(), buf.data() + buf.size(), val, std::chars_format::general );
	if ( res.ec == std::errc{} ) {
		oss.write( buf.data(), res.ptr - buf.data() );
	} else {
		oss << "0.0";
	}
}

inline float mayaLinearUnitToCm( std::string_view unitName ) noexcept {
	const std::string lower = toLowerAscii( unitName );
	if ( lower == "mm" || lower == "millimeter" ) {
		return 0.1f;
	}
	if ( lower == "cm" || lower == "centimeter" ) {
		return 1.f;
	}
	if ( lower == "m" || lower == "meter" ) {
		return 100.f;
	}
	if ( lower == "in" || lower == "inch" ) {
		return 2.54f;
	}
	if ( lower == "ft" || lower == "foot" ) {
		return 30.48f;
	}
	if ( lower == "yd" || lower == "yard" ) {
		return 91.44f;
	}
	return 1.f;
}

// Exact right-handed Rx(+90 deg): Maya Y-up (x, y, z) -> Orra Z-up (x, -z, y).
inline BridgeVec3 convertUpAxisPoint( BridgeVec3 pt, bool sourceYUp, float unitScaleToCm ) noexcept {
	const float sx = pt.x * unitScaleToCm;
	const float sy = pt.y * unitScaleToCm;
	const float sz = pt.z * unitScaleToCm;
	if ( sourceYUp ) {
		return BridgeVec3{ sx, -sz, sy };
	}
	return BridgeVec3{ sx, sy, sz };
}

inline BridgeVec3 normalizeVec3( BridgeVec3 v, BridgeVec3 fallback = BridgeVec3{ 0.f, 0.f, 1.f } ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( lenSq > 1e-12f && std::isfinite( lenSq ) ) {
		const float inv = 1.f / std::sqrt( lenSq );
		return BridgeVec3{ v.x * inv, v.y * inv, v.z * inv };
	}
	return fallback;
}

inline BridgeVec3 convertUpAxisDirection( BridgeVec3 dir, bool sourceYUp ) noexcept {
	if ( sourceYUp ) {
		return normalizeVec3( BridgeVec3{ dir.x, -dir.z, dir.y } );
	}
	return normalizeVec3( dir );
}

inline BridgeQuat normalizeQuat( BridgeQuat q ) noexcept {
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( n2 > 1e-12f && std::isfinite( n2 ) ) {
		const float inv = 1.f / std::sqrt( n2 );
		return BridgeQuat{ q.x * inv, q.y * inv, q.z * inv, q.w * inv };
	}
	return BridgeQuat{ 0.f, 0.f, 0.f, 1.f };
}

inline BridgeQuat convertUpAxisQuat( BridgeQuat q, bool sourceYUp ) noexcept {
	if ( sourceYUp ) {
		return normalizeQuat( BridgeQuat{ q.x, -q.z, q.y, q.w } );
	}
	return normalizeQuat( q );
}

inline void populateMissingMeshAttributes( BridgeMesh& mesh ) {
	const size_t vCount = mesh.positions.size();
	if ( mesh.normals.size() != vCount ) {
		mesh.normals.assign( vCount, BridgeVec3{ 0.f, 0.f, 0.f } );
		for ( size_t t = 0u; t + 2u < mesh.indices.size(); t += 3u ) {
			const uint32_t i0 = mesh.indices[t + 0u];
			const uint32_t i1 = mesh.indices[t + 1u];
			const uint32_t i2 = mesh.indices[t + 2u];
			if ( i0 >= vCount || i1 >= vCount || i2 >= vCount ) {
				continue;
			}
			const BridgeVec3& p0 = mesh.positions[i0];
			const BridgeVec3& p1 = mesh.positions[i1];
			const BridgeVec3& p2 = mesh.positions[i2];
			const float e1x = p1.x - p0.x;
			const float e1y = p1.y - p0.y;
			const float e1z = p1.z - p0.z;
			const float e2x = p2.x - p0.x;
			const float e2y = p2.y - p0.y;
			const float e2z = p2.z - p0.z;
			const float nx = e1y * e2z - e1z * e2y;
			const float ny = e1z * e2x - e1x * e2z;
			const float nz = e1x * e2y - e1y * e2x;
			for ( uint32_t vi : { i0, i1, i2 } ) {
				mesh.normals[vi].x += nx;
				mesh.normals[vi].y += ny;
				mesh.normals[vi].z += nz;
			}
		}
		for ( size_t vi = 0u; vi < vCount; ++vi ) {
			mesh.normals[vi] = normalizeVec3( mesh.normals[vi] );
		}
	}
	if ( mesh.uvs.size() != vCount ) {
		mesh.uvs.resize( vCount );
		for ( size_t vi = 0u; vi < vCount; ++vi ) {
			mesh.uvs[vi] = BridgeVec2{ float( vi % 2u ), float( ( vi / 2u ) % 2u ) };
		}
	}
	if ( mesh.tangents.size() != vCount ) {
		mesh.tangents.assign( vCount, BridgeVec4{ 1.f, 0.f, 0.f, 1.f } );
	}
}

inline bool atomicWriteFile( const std::filesystem::path& targetPath, std::span<const uint8_t> bytes,
							 std::string& outError ) {
	std::error_code ec;
	if ( targetPath.has_parent_path() ) {
		std::filesystem::create_directories( targetPath.parent_path(), ec );
		if ( ec ) {
			outError = "Failed to create parent directory: " + ec.message();
			return false;
		}
	}

	static std::atomic<uint64_t> sTmpSeq{ 0u };
	const uint64_t seq = sTmpSeq.fetch_add( 1u, std::memory_order_relaxed );
	const std::filesystem::path tmpPath =
		targetPath.parent_path() / ( "." + targetPath.filename().string() + "." +
									 std::to_string( static_cast<long>( ::getpid() ) ) + "." +
									 std::to_string( seq ) + ".tmp" );

	const int fd = ::open( tmpPath.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0644 );
	if ( fd < 0 ) {
		outError = std::string( "open(tmp) failed: " ) + std::strerror( errno );
		return false;
	}

	size_t written = 0u;
	while ( written < bytes.size() ) {
		const ssize_t n = ::write( fd, bytes.data() + written, bytes.size() - written );
		if ( n < 0 ) {
			if ( errno == EINTR ) {
				continue;
			}
			outError = std::string( "write(tmp) failed: " ) + std::strerror( errno );
			::close( fd );
			::unlink( tmpPath.c_str() );
			return false;
		}
		written += static_cast<size_t>( n );
	}

	if ( ::fsync( fd ) != 0 ) {
		outError = std::string( "fsync(tmp) failed: " ) + std::strerror( errno );
		::close( fd );
		::unlink( tmpPath.c_str() );
		return false;
	}
	if ( ::close( fd ) != 0 ) {
		outError = std::string( "close(tmp) failed: " ) + std::strerror( errno );
		::unlink( tmpPath.c_str() );
		return false;
	}
	if ( ::rename( tmpPath.c_str(), targetPath.c_str() ) != 0 ) {
		outError = std::string( "rename(tmp -> target) failed: " ) + std::strerror( errno );
		::unlink( tmpPath.c_str() );
		return false;
	}
	return true;
}

inline bool atomicWriteTextFile( const std::filesystem::path& targetPath, std::string_view text,
								 std::string& outError ) {
	return atomicWriteFile(
		targetPath, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( text.data() ), text.size() ),
		outError );
}

inline bool readBinaryFileBounded( const std::filesystem::path& filePath, size_t maxBytes,
								   std::vector<uint8_t>& outBytes, BridgeErrorCode& outCode,
								   std::string& outError ) {
	std::error_code ec;
	if ( !std::filesystem::exists( filePath, ec ) ) {
		outCode = BridgeErrorCode::FileNotFound;
		outError = "File not found: " + filePath.string();
		return false;
	}
	if ( ec || !std::filesystem::is_regular_file( filePath, ec ) ) {
		outCode = BridgeErrorCode::IoError;
		outError = "Path is not a regular file: " + filePath.string();
		return false;
	}
	const uint64_t fsize = std::filesystem::file_size( filePath, ec );
	if ( ec ) {
		outCode = BridgeErrorCode::IoError;
		outError = "Failed to stat file size: " + filePath.string();
		return false;
	}
	if ( fsize > uint64_t( maxBytes ) ) {
		outCode = BridgeErrorCode::PayloadTooLarge;
		outError = "File exceeds max_payload_mib limit (" + std::to_string( fsize ) + " > " +
				   std::to_string( maxBytes ) + ")";
		return false;
	}
	std::ifstream ifs( filePath, std::ios::binary );
	if ( !ifs ) {
		outCode = BridgeErrorCode::IoError;
		outError = "Failed to open file for reading: " + filePath.string();
		return false;
	}
	outBytes.resize( static_cast<size_t>( fsize ) );
	if ( fsize > 0u ) {
		ifs.read( reinterpret_cast<char*>( outBytes.data() ), static_cast<std::streamsize>( fsize ) );
		if ( !ifs || static_cast<size_t>( ifs.gcount() ) != outBytes.size() ) {
			outCode = BridgeErrorCode::IoError;
			outError = "Short read on file: " + filePath.string();
			return false;
		}
	}
	return true;
}

inline bool decompressGzipBounded( std::span<const uint8_t> compressed, size_t maxOutBytes,
								   std::vector<uint8_t>& outBytes, std::string& outError ) {
	z_stream zs{};
	std::memset( &zs, 0, sizeof( zs ) );
	if ( inflateInit2( &zs, 16 + MAX_WBITS ) != Z_OK ) {
		outError = "zlib inflateInit2 failed for gzip stream";
		return false;
	}

	outBytes.clear();
	std::array<uint8_t, 32768> chunk{};
	size_t inOffset = 0u;
	int zret = Z_OK;

	while ( zret != Z_STREAM_END ) {
		if ( zs.avail_in == 0u && inOffset < compressed.size() ) {
			const size_t feed = std::min<size_t>( compressed.size() - inOffset, 0x40000000u );
			zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( compressed.data() + inOffset ) );
			zs.avail_in = static_cast<uInt>( feed );
			inOffset += feed;
		}
		zs.next_out = reinterpret_cast<Bytef*>( chunk.data() );
		zs.avail_out = static_cast<uInt>( chunk.size() );
		zret = inflate( &zs, Z_NO_FLUSH );
		if ( zret != Z_OK && zret != Z_STREAM_END ) {
			inflateEnd( &zs );
			outError = "zlib gzip inflate failed (code " + std::to_string( zret ) + ")";
			return false;
		}
		const size_t produced = chunk.size() - static_cast<size_t>( zs.avail_out );
		if ( outBytes.size() + produced > maxOutBytes ) {
			inflateEnd( &zs );
			outError = "Decompressed gzip payload exceeds max_payload_mib limit";
			return false;
		}
		outBytes.insert( outBytes.end(), chunk.data(), chunk.data() + produced );
		if ( zret == Z_OK && zs.avail_in == 0u && inOffset >= compressed.size() && produced == 0u ) {
			inflateEnd( &zs );
			outError = "Truncated gzip stream";
			return false;
		}
	}

	inflateEnd( &zs );
	return true;
}

} // namespace detail

// ============================================================================
// Public Crypto & Deterministic UUIDv5 Helpers
// ============================================================================

[[nodiscard]] inline std::string sha256Hex( std::span<const uint8_t> data ) {
	const auto digest = detail::sha256Digest( data );
	return detail::toHexLower( digest );
}

[[nodiscard]] inline std::string sha256Hex( std::string_view text ) {
	return sha256Hex(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( text.data() ), text.size() ) );
}

[[nodiscard]] inline engine::core::Uuid deriveUuidV5( std::string_view canonicalName ) {
	std::vector<uint8_t> buf;
	buf.reserve( 16u + canonicalName.size() );
	buf.insert( buf.end(), detail::kOrraUuidNamespaceBytes.begin(), detail::kOrraUuidNamespaceBytes.end() );
	buf.insert( buf.end(), reinterpret_cast<const uint8_t*>( canonicalName.data() ),
				reinterpret_cast<const uint8_t*>( canonicalName.data() ) + canonicalName.size() );
	const auto sha1 = detail::sha1Digest( buf );
	engine::core::Uuid uuidVal{};
	for ( size_t i = 0u; i < 16u; ++i ) {
		uuidVal.bytes[i] = sha1[i];
	}
	uuidVal.bytes[6] = static_cast<uint8_t>( ( uuidVal.bytes[6] & 0x0Fu ) | 0x50u );
	uuidVal.bytes[8] = static_cast<uint8_t>( ( uuidVal.bytes[8] & 0x3Fu ) | 0x80u );
	return uuidVal;
}

[[nodiscard]] inline std::string formatUuidString( const engine::core::Uuid& uuidVal ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( 36u );
	for ( size_t i = 0u; i < 16u; ++i ) {
		if ( i == 4u || i == 6u || i == 8u || i == 10u ) {
			out.push_back( '-' );
		}
		out.push_back( kHex[( uuidVal.bytes[i] >> 4u ) & 0xFu] );
		out.push_back( kHex[uuidVal.bytes[i] & 0xFu] );
	}
	return out;
}

[[nodiscard]] inline std::string deriveUuidV5String( std::string_view canonicalName ) {
	return formatUuidString( deriveUuidV5( canonicalName ) );
}

[[nodiscard]] inline std::optional<engine::core::Uuid> parseUuidString( std::string_view text ) noexcept {
	auto hexVal = []( char ch, uint8_t& out ) noexcept -> bool {
		if ( ch >= '0' && ch <= '9' ) {
			out = static_cast<uint8_t>( ch - '0' );
			return true;
		}
		if ( ch >= 'a' && ch <= 'f' ) {
			out = static_cast<uint8_t>( 10 + ( ch - 'a' ) );
			return true;
		}
		if ( ch >= 'A' && ch <= 'F' ) {
			out = static_cast<uint8_t>( 10 + ( ch - 'A' ) );
			return true;
		}
		return false;
	};

	engine::core::Uuid out{};
	size_t byteIdx = 0u;
	size_t pos = 0u;
	while ( pos < text.size() && byteIdx < 16u ) {
		if ( text[pos] == '-' ) {
			++pos;
			continue;
		}
		if ( pos + 1u >= text.size() ) {
			return std::nullopt;
		}
		uint8_t hi = 0u;
		uint8_t lo = 0u;
		if ( !hexVal( text[pos], hi ) || !hexVal( text[pos + 1u], lo ) ) {
			return std::nullopt;
		}
		out.bytes[byteIdx++] = static_cast<uint8_t>( ( hi << 4u ) | lo );
		pos += 2u;
	}
	while ( pos < text.size() && text[pos] == '-' ) {
		++pos;
	}
	if ( byteIdx != 16u || pos != text.size() ) {
		return std::nullopt;
	}
	return out;
}

// ============================================================================
// Strict Recursive OSL Ban Auditor (Unconditional Across All DCC Formats)
// Rejects: ShaderNodeScript, SCRIPT, aiOslShader, oslShader, pxrosl, vrayosl,
//          genosl, .osl, .oso, osl_bytecode (even inside deeply nested groups!)
// ============================================================================

namespace detail {

[[nodiscard]] inline bool isPathBoundary( char ch ) noexcept {
	return ch == '\0' || std::isspace( static_cast<unsigned char>( ch ) ) || ch == '"' || ch == '\'' ||
		   ch == ';' || ch == ',' || ch == ')' || ch == '}' || ch == ']' || ch == '@' || ch == '?' ||
		   ch == '#' || ch == '/' || ch == '\\';
}

[[nodiscard]] inline std::optional<std::string> matchForbiddenOslExtension( std::string_view lower ) {
	static constexpr std::array<std::string_view, 2> kExts = { ".osl", ".oso" };
	for ( std::string_view ext : kExts ) {
		size_t pos = lower.find( ext );
		while ( pos != std::string_view::npos ) {
			const size_t after = pos + ext.size();
			if ( after >= lower.size() || isPathBoundary( lower[after] ) ) {
				return std::string( ext );
			}
			pos = lower.find( ext, pos + 1u );
		}
	}
	return std::nullopt;
}

[[nodiscard]] inline std::optional<std::string> matchForbiddenOslTypeOrToken( std::string_view raw,
																			  bool isNodeTypeField ) {
	const std::string lower = toLowerAscii( trimAscii( raw ) );
	if ( lower.empty() ) {
		return std::nullopt;
	}

	if ( isNodeTypeField ) {
		static constexpr std::array<std::string_view, 12> kExactTypes = {
			"shadernodescript", "script",	"osl",		"oslscriptnode", "aioslshader", "oslshader",
			"pxrosl",			"vrayosl",	"genosl",	"osl_bytecode",	 "oslbytecode", "nd_osl",
		};
		for ( std::string_view tok : kExactTypes ) {
			if ( lower == tok ) {
				return std::string( tok );
			}
		}
	}

	static constexpr std::array<std::string_view, 8> kSubstrings = {
		"shadernodescript", "aioslshader", "oslshader", "pxrosl",
		"vrayosl",			"genosl",	   "osl_bytecode", "oslscriptnode",
	};
	for ( std::string_view tok : kSubstrings ) {
		if ( lower.find( tok ) != std::string::npos ) {
			return std::string( tok );
		}
	}

	if ( auto ext = matchForbiddenOslExtension( lower ) ) {
		return ext;
	}
	return std::nullopt;
}

inline void auditOslNodeRecursive( std::string_view materialName, const BridgeMaterialNode& node,
								   std::string_view parentPath, BridgeOslValidationResult& result ) {
	++result.nodesScanned;
	std::string fullPath;
	if ( !node.groupPath.empty() ) {
		if ( !parentPath.empty() && node.groupPath.find( parentPath ) != 0u ) {
			fullPath = std::string( parentPath ) + "/" + node.groupPath;
		} else {
			fullPath = node.groupPath;
		}
	} else {
		fullPath = std::string( parentPath );
	}

	if ( auto tok = matchForbiddenOslTypeOrToken( node.type, true ) ) {
		result.addFinding( BridgeOslFinding{
			std::string( materialName ),
			node.name,
			node.type,
			fullPath,
			*tok,
			"Forbidden OSL node type '" + node.type + "' matched '" + *tok + "'",
		} );
	}
	if ( auto tok = matchForbiddenOslTypeOrToken( node.shaderAssetPath, false ) ) {
		result.addFinding( BridgeOslFinding{
			std::string( materialName ),
			node.name,
			node.type,
			fullPath,
			*tok,
			"Forbidden OSL shader asset reference '" + node.shaderAssetPath + "' matched '" + *tok + "'",
		} );
	}
	for ( const auto& [paramKey, paramVal] : node.stringParams ) {
		const std::string keyLower = toLowerAscii( paramKey );
		if ( keyLower == "osl_bytecode" || keyLower == "osl_code" || keyLower == "osl_source" ) {
			result.addFinding( BridgeOslFinding{
				std::string( materialName ),
				node.name,
				node.type,
				fullPath,
				keyLower,
				"Forbidden OSL parameter key '" + paramKey + "'",
			} );
		}
		if ( auto tok = matchForbiddenOslTypeOrToken( paramVal, false ) ) {
			result.addFinding( BridgeOslFinding{
				std::string( materialName ),
				node.name,
				node.type,
				fullPath,
				*tok,
				"Forbidden OSL parameter value '" + paramVal + "' on key '" + paramKey + "'",
			} );
		}
	}

	const std::string childParent =
		fullPath.empty() ? node.name : ( fullPath + "/" + ( node.name.empty() ? "group" : node.name ) );
	for ( const auto& child : node.children ) {
		auditOslNodeRecursive( materialName, child, childParent, result );
	}
}

inline void auditOslConfigValueRecursive( const engine::core::ConfigValue& val, std::string_view materialCtx,
										  std::string_view pathCtx, BridgeOslValidationResult& result,
										  uint32_t depth ) {
	if ( depth > 96u ) {
		return;
	}
	if ( val.isString() ) {
		if ( auto tok = matchForbiddenOslTypeOrToken( val.asString(), false ) ) {
			result.addFinding( BridgeOslFinding{
				std::string( materialCtx ),
				std::string( pathCtx ),
				val.asString(),
				std::string( pathCtx ),
				*tok,
				"Forbidden OSL string reference '" + val.asString() + "' at '" + std::string( pathCtx ) + "'",
			} );
		}
		return;
	}
	if ( val.isArray() ) {
		const auto& arr = val.asArray();
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			const std::string elemPath = std::string( pathCtx ) + "[" + std::to_string( i ) + "]";
			auditOslConfigValueRecursive( arr[i], materialCtx, elemPath, result, depth + 1u );
		}
		return;
	}
	if ( !val.isObject() ) {
		return;
	}

	++result.nodesScanned;
	const auto& obj = val.asObject();
	std::string localMat( materialCtx );
	std::string localNodeName{};
	std::string localGroupPath( pathCtx );
	if ( const auto* nameVal = obj.find( "name" ); nameVal != nullptr && nameVal->isString() ) {
		localNodeName = nameVal->asString();
		if ( localMat.empty() && ( obj.contains( "shader_nodes" ) || obj.contains( "nodes" ) ) ) {
			localMat = localNodeName;
		}
	}
	if ( const auto* gpVal = obj.find( "group_path" ); gpVal != nullptr && gpVal->isString() ) {
		if ( !gpVal->asString().empty() ) {
			localGroupPath = gpVal->asString();
		}
	}

	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const auto& member = obj.memberAt( i );
		const std::string keyLower = toLowerAscii( member.key );
		const std::string childPath =
			pathCtx.empty() ? member.key : ( std::string( pathCtx ) + "." + member.key );

		if ( keyLower == "osl_bytecode" || keyLower == "osl_code" || keyLower == "osl_source" ) {
			result.addFinding( BridgeOslFinding{
				localMat,
				localNodeName,
				keyLower,
				localGroupPath,
				keyLower,
				"Forbidden OSL key '" + member.key + "' at '" + childPath + "'",
			} );
		}

		const bool isTypeKey = ( keyLower == "type" || keyLower == "bl_idname" || keyLower == "node_type" ||
								 keyLower == "nodetype" || keyLower == "idname" || keyLower == "shader" ||
								 keyLower == "shader_type" || keyLower == "info:id" || keyLower == "target" );
		if ( member.value.isString() ) {
			if ( auto tok = matchForbiddenOslTypeOrToken( member.value.asString(), isTypeKey ) ) {
				result.addFinding( BridgeOslFinding{
					localMat,
					localNodeName,
					member.value.asString(),
					localGroupPath,
					*tok,
					"Forbidden OSL value '" + member.value.asString() + "' on key '" + member.key + "'",
				} );
			}
		} else if ( member.value.isObject() || member.value.isArray() ) {
			auditOslConfigValueRecursive( member.value, localMat, childPath, result, depth + 1u );
		}
	}
}

} // namespace detail

[[nodiscard]] inline BridgeOslValidationResult auditOslScene( const BridgeScenePackage& pkg ) {
	BridgeOslValidationResult result{};
	for ( const auto& mat : pkg.materials ) {
		for ( const auto& nd : mat.nodes ) {
			detail::auditOslNodeRecursive( mat.name, nd, "", result );
		}
	}
	return result;
}

[[nodiscard]] inline BridgeOslValidationResult auditOslJson( std::string_view graphJson ) {
	BridgeOslValidationResult result{};
	auto parsed = engine::core::parseConfigJson( graphJson, "<osl_audit>" );
	if ( !parsed ) {
		result.addFinding( BridgeOslFinding{
			"",
			"",
			"parse_error",
			"",
			"invalid_json",
			"Failed to parse JSON for OSL audit: " + parsed.error().format(),
		} );
		return result;
	}
	detail::auditOslConfigValueRecursive( parsed.value(), "", "", result, 0u );
	return result;
}

// ============================================================================
// Canonical `.orra_asset.json` Serializer, Channel Hashing & Deserializer
// ============================================================================

namespace detail {

inline void flattenMaterialNodesForJson( const BridgeMaterialNode& nd, std::string_view parentPath,
										 std::vector<BridgeMaterialNode>& flatOut ) {
	BridgeMaterialNode copy = nd;
	if ( copy.groupPath.empty() ) {
		copy.groupPath = std::string( parentPath );
	} else if ( !parentPath.empty() && copy.groupPath.find( parentPath ) != 0u ) {
		copy.groupPath = std::string( parentPath ) + "/" + copy.groupPath;
	}
	const std::string nextParent =
		copy.groupPath.empty() ? copy.name : ( copy.groupPath + "/" + copy.name );
	copy.children.clear();
	flatOut.push_back( std::move( copy ) );
	for ( const auto& child : nd.children ) {
		flattenMaterialNodesForJson( child, nextParent, flatOut );
	}
}

inline std::string serializeMaterialsChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "[";
	for ( size_t mi = 0u; mi < pkg.materials.size(); ++mi ) {
		const auto& mat = pkg.materials[mi];
		if ( mi > 0u ) {
			oss << ",";
		}
		std::vector<BridgeMaterialNode> flatNodes;
		for ( const auto& nd : mat.nodes ) {
			flattenMaterialNodesForJson( nd, "", flatNodes );
		}
		const std::string matUuid =
			mat.uuidStr.empty() ? deriveUuidV5String( "mat:" + pkg.assetName + ":" + mat.name ) : mat.uuidStr;
		oss << "{\"base_color\":[";
		for ( size_t c = 0u; c < 4u; ++c ) {
			if ( c > 0u ) {
				oss << ",";
			}
			appendFiniteFloatJson( oss, mat.baseColor[c] );
		}
		oss << "],\"flags\":" << mat.flags << ",\"metallic\":";
		appendFiniteFloatJson( oss, mat.metallic );
		oss << ",\"name\":\"";
		appendBridgeJsonEscaped( oss, mat.name );
		oss << "\",\"roughness\":";
		appendFiniteFloatJson( oss, mat.roughness );
		oss << ",\"shader_nodes\":[";
		for ( size_t ni = 0u; ni < flatNodes.size(); ++ni ) {
			const auto& nd = flatNodes[ni];
			if ( ni > 0u ) {
				oss << ",";
			}
			oss << "{\"group_path\":\"";
			appendBridgeJsonEscaped( oss, nd.groupPath );
			oss << "\",\"name\":\"";
			appendBridgeJsonEscaped( oss, nd.name );
			oss << "\",\"type\":\"";
			appendBridgeJsonEscaped( oss, nd.type );
			oss << "\"}";
		}
		oss << "],\"uuid\":\"";
		appendBridgeJsonEscaped( oss, matUuid );
		oss << "\"}";
	}
	oss << "]";
	return oss.str();
}

inline std::string serializeMeshesChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "[";
	for ( size_t mi = 0u; mi < pkg.meshes.size(); ++mi ) {
		const auto& m = pkg.meshes[mi];
		if ( mi > 0u ) {
			oss << ",";
		}
		const std::string meshUuid =
			m.uuidStr.empty() ? deriveUuidV5String( "mesh:" + pkg.assetName + ":" + m.name ) : m.uuidStr;
		oss << "{\"blendshapes\":[";
		for ( size_t bi = 0u; bi < m.blendshapes.size(); ++bi ) {
			const auto& bs = m.blendshapes[bi];
			if ( bi > 0u ) {
				oss << ",";
			}
			oss << "{\"name\":\"";
			appendBridgeJsonEscaped( oss, bs.name );
			oss << "\",\"sparse_deltas\":[";
			for ( size_t di = 0u; di < bs.sparseDeltas.size(); ++di ) {
				const auto& d = bs.sparseDeltas[di];
				if ( di > 0u ) {
					oss << ",";
				}
				oss << "[" << d.vertexIndex << ",";
				appendFiniteFloatJson( oss, d.delta.x );
				oss << ",";
				appendFiniteFloatJson( oss, d.delta.y );
				oss << ",";
				appendFiniteFloatJson( oss, d.delta.z );
				oss << "]";
			}
			oss << "]}";
		}
		oss << "],\"closed\":" << ( m.closed ? "true" : "false" ) << ",\"indices\":[";
		for ( size_t ii = 0u; ii < m.indices.size(); ++ii ) {
			if ( ii > 0u ) {
				oss << ",";
			}
			oss << m.indices[ii];
		}
		oss << "],\"material_slot\":" << m.materialSlot << ",\"name\":\"";
		appendBridgeJsonEscaped( oss, m.name );
		oss << "\",\"normals\":[";
		for ( size_t ni = 0u; ni < m.normals.size(); ++ni ) {
			if ( ni > 0u ) {
				oss << ",";
			}
			oss << "[";
			appendFiniteFloatJson( oss, m.normals[ni].x );
			oss << ",";
			appendFiniteFloatJson( oss, m.normals[ni].y );
			oss << ",";
			appendFiniteFloatJson( oss, m.normals[ni].z );
			oss << "]";
		}
		oss << "],\"positions\":[";
		for ( size_t pi = 0u; pi < m.positions.size(); ++pi ) {
			if ( pi > 0u ) {
				oss << ",";
			}
			oss << "[";
			appendFiniteFloatJson( oss, m.positions[pi].x );
			oss << ",";
			appendFiniteFloatJson( oss, m.positions[pi].y );
			oss << ",";
			appendFiniteFloatJson( oss, m.positions[pi].z );
			oss << "]";
		}
		oss << "],\"skin_weights\":[";
		for ( size_t si = 0u; si < m.skinWeights.size(); ++si ) {
			const auto& sw = m.skinWeights[si];
			if ( si > 0u ) {
				oss << ",";
			}
			oss << "{\"bones\":[";
			for ( size_t k = 0u; k < sw.bones.size(); ++k ) {
				if ( k > 0u ) {
					oss << ",";
				}
				oss << sw.bones[k];
			}
			oss << "],\"weights\":[";
			for ( size_t k = 0u; k < sw.weights.size(); ++k ) {
				if ( k > 0u ) {
					oss << ",";
				}
				appendFiniteFloatJson( oss, sw.weights[k] );
			}
			oss << "]}";
		}
		oss << "],\"skinned\":" << ( m.skinned ? "true" : "false" ) << ",\"tangents\":[";
		for ( size_t ti = 0u; ti < m.tangents.size(); ++ti ) {
			if ( ti > 0u ) {
				oss << ",";
			}
			oss << "[";
			appendFiniteFloatJson( oss, m.tangents[ti].x );
			oss << ",";
			appendFiniteFloatJson( oss, m.tangents[ti].y );
			oss << ",";
			appendFiniteFloatJson( oss, m.tangents[ti].z );
			oss << ",";
			appendFiniteFloatJson( oss, m.tangents[ti].w );
			oss << "]";
		}
		oss << "],\"uuid\":\"";
		appendBridgeJsonEscaped( oss, meshUuid );
		oss << "\",\"uvs\":[";
		for ( size_t ui = 0u; ui < m.uvs.size(); ++ui ) {
			if ( ui > 0u ) {
				oss << ",";
			}
			oss << "[";
			appendFiniteFloatJson( oss, m.uvs[ui].x );
			oss << ",";
			appendFiniteFloatJson( oss, m.uvs[ui].y );
			oss << "]";
		}
		oss << "]}";
	}
	oss << "]";
	return oss.str();
}

inline std::string serializeSkeletonChannelJson( const BridgeScenePackage& pkg ) {
	if ( !pkg.hasSkeleton ) {
		return "null";
	}
	std::ostringstream oss;
	oss << "{\"bones\":[";
	for ( size_t bi = 0u; bi < pkg.skeleton.joints.size(); ++bi ) {
		const auto& j = pkg.skeleton.joints[bi];
		if ( bi > 0u ) {
			oss << ",";
		}
		oss << "{\"bind_pos\":[";
		appendFiniteFloatJson( oss, j.bindPos.x );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindPos.y );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindPos.z );
		oss << "],\"bind_rot\":[";
		appendFiniteFloatJson( oss, j.bindRot.x );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindRot.y );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindRot.z );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindRot.w );
		oss << "],\"bind_scale\":[";
		appendFiniteFloatJson( oss, j.bindScale.x );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindScale.y );
		oss << ",";
		appendFiniteFloatJson( oss, j.bindScale.z );
		oss << "],\"joint_kind\":\"";
		appendBridgeJsonEscaped( oss, j.jointKind );
		oss << "\",\"limits\":{\"hinge_max_rad\":";
		appendFiniteFloatJson( oss, j.limits.hingeMaxRad );
		oss << ",\"hinge_min_rad\":";
		appendFiniteFloatJson( oss, j.limits.hingeMinRad );
		oss << ",\"swing_y_rad\":";
		appendFiniteFloatJson( oss, j.limits.swingYRad );
		oss << ",\"swing_z_rad\":";
		appendFiniteFloatJson( oss, j.limits.swingZRad );
		oss << ",\"twist_max_rad\":";
		appendFiniteFloatJson( oss, j.limits.twistMaxRad );
		oss << ",\"twist_min_rad\":";
		appendFiniteFloatJson( oss, j.limits.twistMinRad );
		oss << "},\"name\":\"";
		appendBridgeJsonEscaped( oss, j.name );
		oss << "\",\"parent\":" << j.parent << "}";
	}
	oss << "]}";
	return oss.str();
}

inline std::string serializeRbfChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "[";
	for ( size_t i = 0u; i < pkg.rbfCorrectives.size(); ++i ) {
		const auto& rbf = pkg.rbfCorrectives[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"driver_bones\":[";
		for ( size_t b = 0u; b < rbf.driverBones.size(); ++b ) {
			if ( b > 0u ) {
				oss << ",";
			}
			oss << "\"";
			appendBridgeJsonEscaped( oss, rbf.driverBones[b] );
			oss << "\"";
		}
		oss << "],\"kernel\":\"";
		appendBridgeJsonEscaped( oss, rbf.kernel );
		oss << "\",\"name\":\"";
		appendBridgeJsonEscaped( oss, rbf.name );
		oss << "\",\"poses\":[";
		for ( size_t pi = 0u; pi < rbf.poses.size(); ++pi ) {
			const auto& p = rbf.poses[pi];
			if ( pi > 0u ) {
				oss << ",";
			}
			oss << "{\"driver_rots\":[";
			for ( size_t ri = 0u; ri < p.driverRots.size(); ++ri ) {
				if ( ri > 0u ) {
					oss << ",";
				}
				oss << "[";
				appendFiniteFloatJson( oss, p.driverRots[ri].x );
				oss << ",";
				appendFiniteFloatJson( oss, p.driverRots[ri].y );
				oss << ",";
				appendFiniteFloatJson( oss, p.driverRots[ri].z );
				oss << ",";
				appendFiniteFloatJson( oss, p.driverRots[ri].w );
				oss << "]";
			}
			oss << "],\"name\":\"";
			appendBridgeJsonEscaped( oss, p.name );
			oss << "\",\"targets\":{";
			for ( size_t ti = 0u; ti < p.targets.size(); ++ti ) {
				if ( ti > 0u ) {
					oss << ",";
				}
				oss << "\"";
				appendBridgeJsonEscaped( oss, p.targets[ti].first );
				oss << "\":";
				appendFiniteFloatJson( oss, p.targets[ti].second );
			}
			oss << "}}";
		}
		oss << "],\"radius\":";
		appendFiniteFloatJson( oss, rbf.radius );
		oss << "}";
	}
	oss << "]";
	return oss.str();
}

inline std::string serializeGroomChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "{\"expected_strand_count\":" << pkg.groom.expectedStrandCount << ",\"strands\":[";
	for ( size_t si = 0u; si < pkg.groom.strands.size(); ++si ) {
		const auto& st = pkg.groom.strands[si];
		if ( si > 0u ) {
			oss << ",";
		}
		oss << "{\"points\":[";
		for ( size_t pi = 0u; pi < st.points.size(); ++pi ) {
			if ( pi > 0u ) {
				oss << ",";
			}
			oss << "[";
			appendFiniteFloatJson( oss, st.points[pi].x );
			oss << ",";
			appendFiniteFloatJson( oss, st.points[pi].y );
			oss << ",";
			appendFiniteFloatJson( oss, st.points[pi].z );
			oss << "]";
		}
		oss << "],\"widths\":[";
		for ( size_t wi = 0u; wi < st.widths.size(); ++wi ) {
			if ( wi > 0u ) {
				oss << ",";
			}
			appendFiniteFloatJson( oss, st.widths[wi] );
		}
		oss << "]}";
	}
	oss << "]}";
	return oss.str();
}

inline std::string serializeSocketsChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "[";
	for ( size_t i = 0u; i < pkg.sockets.size(); ++i ) {
		const auto& s = pkg.sockets[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"local_pos\":[";
		appendFiniteFloatJson( oss, s.localPos.x );
		oss << ",";
		appendFiniteFloatJson( oss, s.localPos.y );
		oss << ",";
		appendFiniteFloatJson( oss, s.localPos.z );
		oss << "],\"local_rot\":[";
		appendFiniteFloatJson( oss, s.localRot.x );
		oss << ",";
		appendFiniteFloatJson( oss, s.localRot.y );
		oss << ",";
		appendFiniteFloatJson( oss, s.localRot.z );
		oss << ",";
		appendFiniteFloatJson( oss, s.localRot.w );
		oss << "],\"name\":\"";
		appendBridgeJsonEscaped( oss, s.name );
		oss << "\",\"parent_bone\":\"";
		appendBridgeJsonEscaped( oss, s.parentBone );
		oss << "\"}";
	}
	oss << "]";
	return oss.str();
}

inline std::string serializeCollidersChannelJson( const BridgeScenePackage& pkg ) {
	std::ostringstream oss;
	oss << "[";
	for ( size_t i = 0u; i < pkg.colliders.size(); ++i ) {
		const auto& c = pkg.colliders[i];
		if ( i > 0u ) {
			oss << ",";
		}
		oss << "{\"bone\":\"";
		appendBridgeJsonEscaped( oss, c.bone );
		oss << "\",\"name\":\"";
		appendBridgeJsonEscaped( oss, c.name );
		oss << "\",\"shape\":\"";
		appendBridgeJsonEscaped( oss, c.shape );
		oss << "\"";
		if ( c.shape == "obb" ) {
			oss << ",\"center\":[";
			appendFiniteFloatJson( oss, c.center.x );
			oss << ",";
			appendFiniteFloatJson( oss, c.center.y );
			oss << ",";
			appendFiniteFloatJson( oss, c.center.z );
			oss << "],\"half_extents\":[";
			appendFiniteFloatJson( oss, c.halfExtents.x );
			oss << ",";
			appendFiniteFloatJson( oss, c.halfExtents.y );
			oss << ",";
			appendFiniteFloatJson( oss, c.halfExtents.z );
			oss << "]";
		} else {
			oss << ",\"point_a\":[";
			appendFiniteFloatJson( oss, c.pointA.x );
			oss << ",";
			appendFiniteFloatJson( oss, c.pointA.y );
			oss << ",";
			appendFiniteFloatJson( oss, c.pointA.z );
			oss << "],\"point_b\":[";
			appendFiniteFloatJson( oss, c.pointB.x );
			oss << ",";
			appendFiniteFloatJson( oss, c.pointB.y );
			oss << ",";
			appendFiniteFloatJson( oss, c.pointB.z );
			oss << "],\"radius\":";
			appendFiniteFloatJson( oss, c.radius );
		}
		oss << "}";
	}
	oss << "]";
	return oss.str();
}

inline bool readJsonFloatArray( const engine::core::ConfigValue& val, float* dst, size_t count ) {
	if ( !val.isArray() ) {
		return false;
	}
	const auto& arr = val.asArray();
	if ( arr.size() < count ) {
		return false;
	}
	for ( size_t i = 0u; i < count; ++i ) {
		if ( !arr[i].isNumber() ) {
			return false;
		}
		const double d = arr[i].asNumber();
		if ( !std::isfinite( d ) ) {
			return false;
		}
		dst[i] = static_cast<float>( d );
	}
	return true;
}

} // namespace detail

[[nodiscard]] inline std::string serializeSceneToOrraAssetJson( const BridgeScenePackage& inputPkg,
																std::string* outContentSha256 = nullptr ) {
	BridgeScenePackage pkg = inputPkg;
	if ( pkg.assetName.empty() ) {
		pkg.assetName = "unnamed";
	}
	if ( pkg.assetUuidStr.empty() ) {
		pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
	}

	const std::string matJson = detail::serializeMaterialsChannelJson( pkg );
	const std::string meshJson = detail::serializeMeshesChannelJson( pkg );
	const std::string skelJson = detail::serializeSkeletonChannelJson( pkg );
	const std::string rbfJson = detail::serializeRbfChannelJson( pkg );
	const std::string groomJson = detail::serializeGroomChannelJson( pkg );
	const std::string sockJson = detail::serializeSocketsChannelJson( pkg );
	const std::string colJson = detail::serializeCollidersChannelJson( pkg );

	// Alphabetically sorted channel_hashes object matching canonical content_sha256 rule.
	const std::array<std::pair<std::string_view, std::string>, 7> sortedHashes = { {
		{ "colliders", sha256Hex( colJson ) },
		{ "groom", sha256Hex( groomJson ) },
		{ "materials", sha256Hex( matJson ) },
		{ "meshes", sha256Hex( meshJson ) },
		{ "rbf_correctives", sha256Hex( rbfJson ) },
		{ "skeleton", sha256Hex( skelJson ) },
		{ "sockets", sha256Hex( sockJson ) },
	} };

	std::ostringstream hashMapStream;
	hashMapStream << "{";
	for ( size_t i = 0u; i < sortedHashes.size(); ++i ) {
		if ( i > 0u ) {
			hashMapStream << ",";
		}
		hashMapStream << "\"" << sortedHashes[i].first << "\":\"" << sortedHashes[i].second << "\"";
	}
	hashMapStream << "}";
	const std::string channelHashesJson = hashMapStream.str();
	const std::string contentHash = sha256Hex( channelHashesJson );
	if ( outContentSha256 != nullptr ) {
		*outContentSha256 = contentHash;
	}

	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"schema_version\": " << kDccBridgeInterchangeSchemaVersion << ",\n";
	oss << "  \"asset_name\": \"";
	appendBridgeJsonEscaped( oss, pkg.assetName );
	oss << "\",\n";
	oss << "  \"asset_uuid\": \"";
	appendBridgeJsonEscaped( oss, pkg.assetUuidStr );
	oss << "\",\n";
	oss << "  \"source_dcc\": \"";
	appendBridgeJsonEscaped( oss, pkg.sourceDcc.empty() ? "native" : pkg.sourceDcc );
	oss << "\",\n";
	oss << "  \"source_file\": \"";
	appendBridgeJsonEscaped( oss, pkg.sourceFile );
	oss << "\",\n";
	oss << "  \"max_bone_influences\": " << pkg.maxBoneInfluences << ",\n";
	oss << "  \"coordinate_system\": {\"up_axis\": \"";
	appendBridgeJsonEscaped( oss, pkg.coordinateSystem.upAxis );
	oss << "\", \"forward_axis\": \"";
	appendBridgeJsonEscaped( oss, pkg.coordinateSystem.forwardAxis );
	oss << "\", \"handedness\": \"";
	appendBridgeJsonEscaped( oss, pkg.coordinateSystem.handedness );
	oss << "\", \"unit\": \"";
	appendBridgeJsonEscaped( oss, pkg.coordinateSystem.unit );
	oss << "\"},\n";
	oss << "  \"materials\": " << matJson << ",\n";
	oss << "  \"meshes\": " << meshJson << ",\n";
	if ( pkg.hasSkeleton ) {
		oss << "  \"skeleton\": " << skelJson << ",\n";
	}
	oss << "  \"rbf_correctives\": " << rbfJson << ",\n";
	oss << "  \"groom\": " << groomJson << ",\n";
	oss << "  \"sockets\": " << sockJson << ",\n";
	oss << "  \"colliders\": " << colJson << ",\n";
	oss << "  \"channel_hashes\": " << channelHashesJson << ",\n";
	oss << "  \"content_sha256\": \"" << contentHash << "\"\n";
	oss << "}\n";
	return oss.str();
}

// ============================================================================
// DccBridgeEngine — Headless Importers, Unified Cooker, Live-Sync & Shims
// ============================================================================

class DccBridgeEngine {
	DccBridgeEngineConfig cfg_{};

	// ------------------------------------------------------------------------
	// Blender .blend Binary SDNA Internal Schema Types
	// ------------------------------------------------------------------------
	struct BlendBlock {
		std::array<char, 4> code{};
		uint32_t size = 0u;
		uint64_t oldPtr = 0u;
		uint32_t sdnaNr = 0u;
		uint32_t count = 0u;
		size_t dataOffset = 0u;
	};

	struct SdnaField {
		std::string name{};
		std::string typeName{};
		uint32_t offset = 0u;
		uint32_t byteSize = 0u;
		uint32_t elemSize = 0u;
		uint32_t arrayLen = 1u;
		bool isPointer = false;
	};

	struct SdnaStruct {
		std::string name{};
		uint32_t byteSize = 0u;
		std::vector<SdnaField> fields{};
	};

	struct SdnaSchema {
		uint32_t pointerSize = 8u;
		bool littleEndian = true;
		std::vector<std::string> names{};
		std::vector<std::string> types{};
		std::vector<uint16_t> typeLengths{};
		std::vector<SdnaStruct> structs{};
		std::unordered_map<std::string, uint32_t> structByName{};
	};

	[[nodiscard]] static std::string cleanBlendCode( const std::array<char, 4>& code ) {
		std::string out;
		for ( char c : code ) {
			if ( c == '\0' ) {
				break;
			}
			out.push_back( c );
		}
		return out;
	}

	[[nodiscard]] static std::string stripBlendIdPrefix( std::string_view rawIdName,
														 std::string_view expectedPrefix ) {
		if ( rawIdName.size() >= 2u && expectedPrefix.size() == 2u && rawIdName[0] == expectedPrefix[0] &&
			 rawIdName[1] == expectedPrefix[1] ) {
			return std::string( rawIdName.substr( 2u ) );
		}
		if ( rawIdName.size() > 2u && std::isupper( static_cast<unsigned char>( rawIdName[0] ) ) &&
			 std::isupper( static_cast<unsigned char>( rawIdName[1] ) ) ) {
			return std::string( rawIdName.substr( 2u ) );
		}
		return std::string( rawIdName );
	}

	[[nodiscard]] static bool parseSdnaBlock( std::span<const uint8_t> dnaBytes, uint32_t pointerSize,
											  bool littleEndian, uint32_t maxStructs, SdnaSchema& out,
											  std::string& outError ) {
		out = SdnaSchema{};
		out.pointerSize = pointerSize;
		out.littleEndian = littleEndian;

		auto readU16 = [&]( size_t off ) noexcept -> uint16_t {
			return littleEndian ? detail::readU16LE( dnaBytes.data() + off )
								: detail::readU16BE( dnaBytes.data() + off );
		};
		auto readU32 = [&]( size_t off ) noexcept -> uint32_t {
			return littleEndian ? detail::readU32LE( dnaBytes.data() + off )
								: detail::readU32BE( dnaBytes.data() + off );
		};
		auto matchTag = [&]( size_t off, const char tag[4] ) noexcept -> bool {
			return off + 4u <= dnaBytes.size() && std::memcmp( dnaBytes.data() + off, tag, 4u ) == 0;
		};
		auto align4 = []( size_t v ) noexcept -> size_t { return ( v + 3u ) & ~size_t( 3u ); };

		size_t cur = 0u;
		if ( !matchTag( cur, "SDNA" ) ) {
			outError = "DNA1 block missing SDNA magic";
			return false;
		}
		cur += 4u;

		if ( !matchTag( cur, "NAME" ) || cur + 8u > dnaBytes.size() ) {
			outError = "DNA1 missing NAME section";
			return false;
		}
		cur += 4u;
		const uint32_t nameCount = readU32( cur );
		cur += 4u;
		if ( nameCount > 262144u ) {
			outError = "DNA1 NAME count exceeds safety limit";
			return false;
		}
		out.names.reserve( nameCount );
		for ( uint32_t i = 0u; i < nameCount; ++i ) {
			const size_t start = cur;
			while ( cur < dnaBytes.size() && dnaBytes[cur] != 0u ) {
				++cur;
			}
			if ( cur >= dnaBytes.size() ) {
				outError = "DNA1 truncated NAME string table";
				return false;
			}
			out.names.emplace_back( reinterpret_cast<const char*>( dnaBytes.data() + start ), cur - start );
			++cur;
		}
		cur = align4( cur );

		if ( !matchTag( cur, "TYPE" ) || cur + 8u > dnaBytes.size() ) {
			outError = "DNA1 missing TYPE section";
			return false;
		}
		cur += 4u;
		const uint32_t typeCount = readU32( cur );
		cur += 4u;
		if ( typeCount > 65536u ) {
			outError = "DNA1 TYPE count exceeds safety limit";
			return false;
		}
		out.types.reserve( typeCount );
		for ( uint32_t i = 0u; i < typeCount; ++i ) {
			const size_t start = cur;
			while ( cur < dnaBytes.size() && dnaBytes[cur] != 0u ) {
				++cur;
			}
			if ( cur >= dnaBytes.size() ) {
				outError = "DNA1 truncated TYPE string table";
				return false;
			}
			out.types.emplace_back( reinterpret_cast<const char*>( dnaBytes.data() + start ), cur - start );
			++cur;
		}
		cur = align4( cur );

		if ( !matchTag( cur, "TLEN" ) || cur + 4u + size_t( typeCount ) * 2u > dnaBytes.size() ) {
			outError = "DNA1 missing or truncated TLEN section";
			return false;
		}
		cur += 4u;
		out.typeLengths.resize( typeCount );
		for ( uint32_t i = 0u; i < typeCount; ++i ) {
			out.typeLengths[i] = readU16( cur );
			cur += 2u;
		}
		cur = align4( cur );

		if ( !matchTag( cur, "STRC" ) || cur + 8u > dnaBytes.size() ) {
			outError = "DNA1 missing STRC section";
			return false;
		}
		cur += 4u;
		const uint32_t structCount = readU32( cur );
		cur += 4u;
		if ( structCount > maxStructs ) {
			outError = "DNA1 STRC count exceeds headless_max_sdna_structs limit";
			return false;
		}

		out.structs.reserve( structCount );
		for ( uint32_t si = 0u; si < structCount; ++si ) {
			if ( cur + 4u > dnaBytes.size() ) {
				outError = "DNA1 truncated STRC entry";
				return false;
			}
			const uint16_t sTypeIdx = readU16( cur );
			const uint16_t fieldCount = readU16( cur + 2u );
			cur += 4u;
			if ( sTypeIdx >= out.types.size() || cur + size_t( fieldCount ) * 4u > dnaBytes.size() ) {
				outError = "DNA1 invalid STRC type index or truncated fields";
				return false;
			}

			SdnaStruct st{};
			st.name = out.types[sTypeIdx];
			st.byteSize = out.typeLengths[sTypeIdx];
			st.fields.reserve( fieldCount );
			uint32_t fieldOffset = 0u;

			for ( uint16_t fi = 0u; fi < fieldCount; ++fi ) {
				const uint16_t fTypeIdx = readU16( cur );
				const uint16_t fNameIdx = readU16( cur + 2u );
				cur += 4u;
				if ( fTypeIdx >= out.types.size() || fNameIdx >= out.names.size() ) {
					outError = "DNA1 field references out-of-range type or name index";
					return false;
				}
				const std::string& rawName = out.names[fNameIdx];
				const bool isPtr = ( !rawName.empty() && rawName[0] == '*' ) ||
								   ( rawName.size() >= 2u && rawName[0] == '(' && rawName[1] == '*' );

				uint32_t arrLen = 1u;
				size_t bpos = rawName.find( '[' );
				while ( bpos != std::string::npos ) {
					const size_t bend = rawName.find( ']', bpos + 1u );
					if ( bend == std::string::npos ) {
						break;
					}
					int64_t dim = 1;
					if ( detail::parseInt64Strict(
							 std::string_view( rawName ).substr( bpos + 1u, bend - bpos - 1u ), dim ) &&
						 dim > 0 && dim <= 65536 ) {
						arrLen *= static_cast<uint32_t>( dim );
					}
					bpos = rawName.find( '[', bend + 1u );
				}

				std::string cleanName = rawName;
				const size_t firstBracket = cleanName.find( '[' );
				if ( firstBracket != std::string::npos ) {
					cleanName.resize( firstBracket );
				}
				while ( !cleanName.empty() &&
						( cleanName.front() == '*' || cleanName.front() == '(' || cleanName.front() == ' ' ) ) {
					cleanName.erase( cleanName.begin() );
				}
				while ( !cleanName.empty() && ( cleanName.back() == ')' || cleanName.back() == ' ' ) ) {
					cleanName.pop_back();
				}

				const uint32_t elemSz = isPtr ? pointerSize : uint32_t( out.typeLengths[fTypeIdx] );
				const uint32_t totalSz = elemSz * arrLen;

				st.fields.push_back( SdnaField{
					std::move( cleanName ),
					out.types[fTypeIdx],
					fieldOffset,
					totalSz,
					elemSz,
					arrLen,
					isPtr,
				} );
				fieldOffset += totalSz;
			}
			if ( st.byteSize == 0u ) {
				st.byteSize = fieldOffset;
			}
			out.structByName[st.name] = si;
			out.structs.push_back( std::move( st ) );
		}
		return true;
	}

	[[nodiscard]] static const SdnaField* findSdnaField( const SdnaStruct& st, std::string_view name ) noexcept {
		for ( const auto& f : st.fields ) {
			if ( f.name == name ) {
				return &f;
			}
		}
		return nullptr;
	}

	[[nodiscard]] static bool readSdnaCString( std::span<const uint8_t> elemBytes, const SdnaField& f,
											   std::string& out ) {
		if ( size_t( f.offset ) + size_t( f.byteSize ) > elemBytes.size() || f.byteSize == 0u ) {
			return false;
		}
		const char* p = reinterpret_cast<const char*>( elemBytes.data() + f.offset );
		size_t len = 0u;
		while ( len < f.byteSize && p[len] != '\0' ) {
			++len;
		}
		out.assign( p, len );
		return true;
	}

	[[nodiscard]] static bool readSdnaInt( std::span<const uint8_t> elemBytes, const SdnaField& f,
										   bool littleEndian, int64_t& out ) noexcept {
		if ( size_t( f.offset ) + size_t( f.elemSize ) > elemBytes.size() ) {
			return false;
		}
		const uint8_t* p = elemBytes.data() + f.offset;
		if ( f.elemSize == 1u ) {
			out = static_cast<int8_t>( p[0] );
			return true;
		}
		if ( f.elemSize == 2u ) {
			out = static_cast<int16_t>( littleEndian ? detail::readU16LE( p ) : detail::readU16BE( p ) );
			return true;
		}
		if ( f.elemSize == 4u ) {
			out = static_cast<int32_t>( littleEndian ? detail::readU32LE( p ) : detail::readU32BE( p ) );
			return true;
		}
		if ( f.elemSize == 8u ) {
			out = static_cast<int64_t>( littleEndian ? detail::readU64LE( p ) : detail::readU64BE( p ) );
			return true;
		}
		return false;
	}

	[[nodiscard]] static bool readSdnaPtr( std::span<const uint8_t> elemBytes, const SdnaField& f,
										   uint32_t pointerSize, bool littleEndian, uint64_t& out ) noexcept {
		if ( !f.isPointer || size_t( f.offset ) + size_t( pointerSize ) > elemBytes.size() ) {
			return false;
		}
		const uint8_t* p = elemBytes.data() + f.offset;
		if ( pointerSize == 4u ) {
			out = uint64_t( littleEndian ? detail::readU32LE( p ) : detail::readU32BE( p ) );
			return true;
		}
		out = littleEndian ? detail::readU64LE( p ) : detail::readU64BE( p );
		return true;
	}

	[[nodiscard]] static bool readSdnaFloats( std::span<const uint8_t> elemBytes, const SdnaField& f,
											  bool littleEndian, float* dst, uint32_t count ) noexcept {
		if ( f.elemSize != 4u && f.elemSize != 8u ) {
			return false;
		}
		if ( count > f.arrayLen ||
			 size_t( f.offset ) + size_t( count ) * size_t( f.elemSize ) > elemBytes.size() ) {
			return false;
		}
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint8_t* p = elemBytes.data() + f.offset + size_t( i ) * size_t( f.elemSize );
			const float v = ( f.elemSize == 4u ) ? detail::readF32Endian( p, littleEndian )
												 : static_cast<float>( detail::readF64Endian( p, littleEndian ) );
			if ( !std::isfinite( v ) ) {
				return false;
			}
			dst[i] = v;
		}
		return true;
	}

	[[nodiscard]] static std::string readBlendStructIdName( const SdnaSchema& schema, const SdnaStruct& st,
															std::span<const uint8_t> elemBytes,
															std::string_view expectedPrefix ) {
		if ( const auto* idField = findSdnaField( st, "id" ) ) {
			auto it = schema.structByName.find( idField->typeName );
			if ( it != schema.structByName.end() &&
				 size_t( idField->offset ) + size_t( idField->byteSize ) <= elemBytes.size() ) {
				const auto& idStruct = schema.structs[it->second];
				if ( const auto* nameField = findSdnaField( idStruct, "name" ) ) {
					std::string raw;
					if ( readSdnaCString( elemBytes.subspan( idField->offset, idField->byteSize ), *nameField,
										  raw ) ) {
						return stripBlendIdPrefix( raw, expectedPrefix );
					}
				}
			}
		}
		if ( const auto* directName = findSdnaField( st, "name" ) ) {
			std::string raw;
			if ( readSdnaCString( elemBytes, *directName, raw ) ) {
				return stripBlendIdPrefix( raw, expectedPrefix );
			}
		}
		return {};
	}

	[[nodiscard]] static uint64_t readBlendListBaseFirst( const SdnaSchema& schema, const SdnaStruct& st,
														  std::span<const uint8_t> elemBytes,
														  std::string_view fieldName ) noexcept {
		const auto* lbField = findSdnaField( st, fieldName );
		if ( !lbField || size_t( lbField->offset ) + size_t( lbField->byteSize ) > elemBytes.size() ) {
			return 0u;
		}
		auto it = schema.structByName.find( lbField->typeName );
		if ( it == schema.structByName.end() ) {
			return 0u;
		}
		const auto& lbStruct = schema.structs[it->second];
		const auto* firstField = findSdnaField( lbStruct, "first" );
		if ( !firstField ) {
			return 0u;
		}
		uint64_t ptr = 0u;
		if ( readSdnaPtr( elemBytes.subspan( lbField->offset, lbField->byteSize ), *firstField,
						  schema.pointerSize, schema.littleEndian, ptr ) ) {
			return ptr;
		}
		return 0u;
	}

	static void extractBlendNodeTreeRecursive(
		const SdnaSchema& schema, std::span<const uint8_t> rawBlend, const std::vector<BlendBlock>& blocks,
		const std::unordered_map<uint64_t, size_t>& ptrToBlock, size_t ntBlockIdx, std::string_view groupPath,
		std::unordered_set<uint64_t>& visitedTrees, std::vector<BridgeMaterialNode>& outNodes,
		std::unordered_set<size_t>* consumedNtBlocks = nullptr ) {
		if ( ntBlockIdx >= blocks.size() ) {
			return;
		}
		if ( consumedNtBlocks != nullptr ) {
			consumedNtBlocks->insert( ntBlockIdx );
		}
		const auto& ntBlk = blocks[ntBlockIdx];
		if ( ntBlk.oldPtr != 0u ) {
			if ( !visitedTrees.insert( ntBlk.oldPtr ).second ) {
				return;
			}
		}
		if ( ntBlk.sdnaNr >= schema.structs.size() ) {
			return;
		}
		const auto& ntStruct = schema.structs[ntBlk.sdnaNr];
		const std::span<const uint8_t> ntBytes = rawBlend.subspan( ntBlk.dataOffset, ntBlk.size );

		auto decodeNodeSpan = [&]( std::span<const uint8_t> nodeBytes, const SdnaStruct& nodeStruct,
								   uint64_t& outNextPtr ) {
			outNextPtr = 0u;
			BridgeMaterialNode nd{};
			nd.groupPath = std::string( groupPath );
			if ( const auto* fName = findSdnaField( nodeStruct, "name" ) ) {
				(void)readSdnaCString( nodeBytes, *fName, nd.name );
			}
			if ( const auto* fIdName = findSdnaField( nodeStruct, "idname" ) ) {
				(void)readSdnaCString( nodeBytes, *fIdName, nd.type );
			}
			int64_t typeCode = 0;
			if ( const auto* fType = findSdnaField( nodeStruct, "type" ) ) {
				(void)readSdnaInt( nodeBytes, *fType, schema.littleEndian, typeCode );
			}
			// Blender SH_NODE_SCRIPT == 124 (OSL script node).
			if ( typeCode == 124 ) {
				if ( nd.type.empty() ) {
					nd.type = "ShaderNodeScript";
				}
				nd.stringParams.emplace_back( "blender_sh_node_type", "ShaderNodeScript" );
			}
			if ( const auto* fNext = findSdnaField( nodeStruct, "next" ) ) {
				(void)readSdnaPtr( nodeBytes, *fNext, schema.pointerSize, schema.littleEndian, outNextPtr );
			}
			uint64_t refIdPtr = 0u;
			if ( const auto* fIdPtr = findSdnaField( nodeStruct, "id" ) ) {
				(void)readSdnaPtr( nodeBytes, *fIdPtr, schema.pointerSize, schema.littleEndian, refIdPtr );
			}
			if ( refIdPtr != 0u ) {
				if ( auto itRef = ptrToBlock.find( refIdPtr ); itRef != ptrToBlock.end() ) {
					const auto& refBlk = blocks[itRef->second];
					const std::string refCode = cleanBlendCode( refBlk.code );
					if ( refCode == "NT" ) {
						const std::string subPath =
							groupPath.empty()
								? ( nd.name.empty() ? "NodeGroup" : nd.name )
								: ( std::string( groupPath ) + "/" + ( nd.name.empty() ? "NodeGroup" : nd.name ) );
						extractBlendNodeTreeRecursive( schema, rawBlend, blocks, ptrToBlock, itRef->second,
													   subPath, visitedTrees, nd.children, consumedNtBlocks );
					} else if ( refCode == "TX" && refBlk.sdnaNr < schema.structs.size() ) {
						const auto& txStruct = schema.structs[refBlk.sdnaNr];
						nd.shaderAssetPath = readBlendStructIdName(
							schema, txStruct, rawBlend.subspan( refBlk.dataOffset, refBlk.size ), "TX" );
					}
				}
			}
			outNodes.push_back( std::move( nd ) );
		};

		std::unordered_set<uint64_t> visitedNodes;
		uint64_t curNodePtr = readBlendListBaseFirst( schema, ntStruct, ntBytes, "nodes" );
		while ( curNodePtr != 0u && visitedNodes.insert( curNodePtr ).second ) {
			auto itN = ptrToBlock.find( curNodePtr );
			if ( itN == ptrToBlock.end() ) {
				break;
			}
			const auto& nBlk = blocks[itN->second];
			if ( nBlk.sdnaNr >= schema.structs.size() ) {
				break;
			}
			const auto& nStruct = schema.structs[nBlk.sdnaNr];
			const std::span<const uint8_t> blkBytes = rawBlend.subspan( nBlk.dataOffset, nBlk.size );
			const uint32_t stride = nStruct.byteSize;
			const uint32_t elemCount =
				( stride > 0u ) ? std::min<uint32_t>( nBlk.count, uint32_t( blkBytes.size() / stride ) ) : 0u;
			uint64_t nextPtr = 0u;
			for ( uint32_t ei = 0u; ei < elemCount; ++ei ) {
				uint64_t elemNext = 0u;
				decodeNodeSpan( blkBytes.subspan( size_t( ei ) * size_t( stride ), stride ), nStruct, elemNext );
				if ( ei == 0u ) {
					nextPtr = elemNext;
				}
			}
			curNodePtr = nextPtr;
		}

		// Also inspect trailing DATA blocks of struct type bNode owned by this NT block if unlinked.
		for ( size_t bi = ntBlockIdx + 1u; bi < blocks.size(); ++bi ) {
			const std::string c = cleanBlendCode( blocks[bi].code );
			if ( c != "DATA" ) {
				break;
			}
			if ( blocks[bi].sdnaNr >= schema.structs.size() ) {
				continue;
			}
			const auto& dStruct = schema.structs[blocks[bi].sdnaNr];
			if ( dStruct.name != "bNode" ) {
				continue;
			}
			if ( blocks[bi].oldPtr != 0u && visitedNodes.contains( blocks[bi].oldPtr ) ) {
				continue;
			}
			const std::span<const uint8_t> blkBytes = rawBlend.subspan( blocks[bi].dataOffset, blocks[bi].size );
			const uint32_t stride = dStruct.byteSize;
			const uint32_t elemCount =
				( stride > 0u ) ? std::min<uint32_t>( blocks[bi].count, uint32_t( blkBytes.size() / stride ) )
								: 0u;
			for ( uint32_t ei = 0u; ei < elemCount; ++ei ) {
				uint64_t ignoredNext = 0u;
				decodeNodeSpan( blkBytes.subspan( size_t( ei ) * size_t( stride ), stride ), dStruct,
								ignoredNext );
			}
		}
	}

	static void extractBlendBonesRecursive( const SdnaSchema& schema, std::span<const uint8_t> rawBlend,
											const std::vector<BlendBlock>& blocks,
											const std::unordered_map<uint64_t, size_t>& ptrToBlock,
											uint64_t firstBonePtr, int32_t parentIdx,
											std::unordered_set<uint64_t>& visitedBones,
											std::vector<BridgeJoint>& outJoints ) {
		uint64_t curPtr = firstBonePtr;
		while ( curPtr != 0u && visitedBones.insert( curPtr ).second ) {
			auto it = ptrToBlock.find( curPtr );
			if ( it == ptrToBlock.end() ) {
				break;
			}
			const auto& blk = blocks[it->second];
			if ( blk.sdnaNr >= schema.structs.size() ) {
				break;
			}
			const auto& st = schema.structs[blk.sdnaNr];
			const std::span<const uint8_t> bytes = rawBlend.subspan( blk.dataOffset, blk.size );

			BridgeJoint j{};
			j.parent = parentIdx;
			j.jointKind = ( parentIdx < 0 ) ? "free" : "ball_and_socket";
			if ( const auto* fName = findSdnaField( st, "name" ) ) {
				(void)readSdnaCString( bytes, *fName, j.name );
			}
			if ( j.name.empty() ) {
				j.name = "bone_" + std::to_string( outJoints.size() );
			}
			float head[3]{ 0.f, 0.f, 0.f };
			if ( const auto* fHead = findSdnaField( st, "head" ) ) {
				if ( readSdnaFloats( bytes, *fHead, schema.littleEndian, head, 3u ) ) {
					// Blender meters -> Orra cm (Z-up right-handed preserved).
					j.bindPos = BridgeVec3{ head[0] * 100.f, head[1] * 100.f, head[2] * 100.f };
				}
			}
			const int32_t myIdx = static_cast<int32_t>( outJoints.size() );
			outJoints.push_back( j );

			const uint64_t firstChild = readBlendListBaseFirst( schema, st, bytes, "childbase" );
			if ( firstChild != 0u ) {
				extractBlendBonesRecursive( schema, rawBlend, blocks, ptrToBlock, firstChild, myIdx, visitedBones,
											outJoints );
			}

			uint64_t nextPtr = 0u;
			if ( const auto* fNext = findSdnaField( st, "next" ) ) {
				(void)readSdnaPtr( bytes, *fNext, schema.pointerSize, schema.littleEndian, nextPtr );
			}
			curPtr = nextPtr;
		}
	}

	// ------------------------------------------------------------------------
	// Maya .ma MEL Statement Tokenizer Helper
	// ------------------------------------------------------------------------
	[[nodiscard]] static std::vector<std::vector<std::string>> tokenizeMayaAsciiStatements( std::string_view src ) {
		std::vector<std::vector<std::string>> statements;
		std::vector<std::string> current;
		size_t i = 0u;
		const size_t n = src.size();

		while ( i < n ) {
			const char ch = src[i];
			if ( std::isspace( static_cast<unsigned char>( ch ) ) ) {
				++i;
				continue;
			}
			if ( ch == '/' && i + 1u < n && src[i + 1u] == '/' ) {
				while ( i < n && src[i] != '\n' ) {
					++i;
				}
				continue;
			}
			if ( ch == '/' && i + 1u < n && src[i + 1u] == '*' ) {
				i += 2u;
				while ( i + 1u < n && !( src[i] == '*' && src[i + 1u] == '/' ) ) {
					++i;
				}
				i = std::min( n, i + 2u );
				continue;
			}
			if ( ch == ';' ) {
				if ( !current.empty() ) {
					statements.push_back( std::move( current ) );
					current.clear();
				}
				++i;
				continue;
			}
			if ( ch == '"' ) {
				++i;
				std::string tok;
				while ( i < n && src[i] != '"' ) {
					if ( src[i] == '\\' && i + 1u < n ) {
						++i;
						switch ( src[i] ) {
							case 'n':
								tok.push_back( '\n' );
								break;
							case 't':
								tok.push_back( '\t' );
								break;
							case 'r':
								tok.push_back( '\r' );
								break;
							default:
								tok.push_back( src[i] );
								break;
						}
					} else {
						tok.push_back( src[i] );
					}
					++i;
				}
				if ( i < n && src[i] == '"' ) {
					++i;
				}
				current.push_back( std::move( tok ) );
				continue;
			}
			const size_t start = i;
			while ( i < n && !std::isspace( static_cast<unsigned char>( src[i] ) ) && src[i] != ';' &&
					src[i] != '"' ) {
				++i;
			}
			current.emplace_back( src.substr( start, i - start ) );
		}
		if ( !current.empty() ) {
			statements.push_back( std::move( current ) );
		}
		return statements;
	}

	// ------------------------------------------------------------------------
	// Maya .mb Binary IFF Recursive Chunk Parser Context
	// ------------------------------------------------------------------------
	struct MayaBinaryContext {
		bool sourceYUp = true;
		float unitScaleToCm = 1.f;
		uint32_t chunkCount = 0u;
		uint32_t maxNodes = 262144u;
		std::string currentNodeType{};
		std::string currentNodeName{};
		BridgeScenePackage* pkg = nullptr;
		BridgeOslValidationResult* osl = nullptr;
	};

	static void parseMayaBinaryContainer( std::span<const uint8_t> bytes, std::string_view groupPath,
										  uint32_t depth, MayaBinaryContext& ctx ) {
		if ( depth > 64u ) {
			return;
		}
		size_t cur = 0u;
		while ( cur + 8u <= bytes.size() && ctx.chunkCount < ctx.maxNodes ) {
			const std::string tag( reinterpret_cast<const char*>( bytes.data() + cur ), 4u );
			const bool is64 = ( tag == "FOR8" || tag == "CAT8" || tag == "LIS8" || tag == "PRO8" );
			const bool is32Container = ( tag == "FOR4" || tag == "CAT4" || tag == "LIS4" || tag == "PRO4" );
			uint64_t payloadSize = 0u;
			size_t headerSize = 8u;
			size_t alignBytes = 4u;

			if ( is64 ) {
				if ( cur + 16u > bytes.size() ) {
					break;
				}
				payloadSize = detail::readU64BE( bytes.data() + cur + 8u );
				headerSize = 16u;
				alignBytes = 8u;
			} else {
				payloadSize = uint64_t( detail::readU32BE( bytes.data() + cur + 4u ) );
				headerSize = 8u;
				alignBytes = 4u;
			}

			if ( payloadSize > bytes.size() - ( cur + headerSize ) ) {
				break;
			}
			const std::span<const uint8_t> payload =
				bytes.subspan( cur + headerSize, static_cast<size_t>( payloadSize ) );
			++ctx.chunkCount;

			if ( is32Container || is64 ) {
				const size_t formTypeLen = is64 ? 8u : 4u;
				if ( payload.size() >= formTypeLen ) {
					std::string formType( reinterpret_cast<const char*>( payload.data() ),
										  std::min<size_t>( formTypeLen, 4u ) );
					while ( !formType.empty() && ( formType.back() == ' ' || formType.back() == '\0' ) ) {
						formType.pop_back();
					}
					const std::string nextPath =
						groupPath.empty() ? formType : ( std::string( groupPath ) + "/" + formType );
					ctx.currentNodeType.clear();
					parseMayaBinaryContainer( payload.subspan( formTypeLen ), nextPath, depth + 1u, ctx );
					ctx.currentNodeType.clear();
				}
			} else {
				auto readCStringAt = [&]( size_t off ) -> std::string {
					if ( off >= payload.size() ) {
						return {};
					}
					size_t end = off;
					while ( end < payload.size() && payload[end] != 0u ) {
						++end;
					}
					return std::string( reinterpret_cast<const char*>( payload.data() + off ), end - off );
				};

				if ( tag == "LUNI" ) {
					const std::string unitStr = readCStringAt( 0u );
					if ( !unitStr.empty() ) {
						ctx.unitScaleToCm = detail::mayaLinearUnitToCm( unitStr );
					}
				} else if ( tag == "UPAX" ) {
					const std::string axStr = detail::toLowerAscii( readCStringAt( 0u ) );
					if ( !axStr.empty() ) {
						ctx.sourceYUp = ( axStr[0] != 'z' );
					}
				} else if ( tag == "TYPE" || tag == "NTYP" ) {
					ctx.currentNodeType = readCStringAt( 0u );
					if ( auto tok = detail::matchForbiddenOslTypeOrToken( ctx.currentNodeType, true ) ) {
						ctx.osl->addFinding( BridgeOslFinding{
							ctx.currentNodeName,
							ctx.currentNodeName,
							ctx.currentNodeType,
							std::string( groupPath ),
							*tok,
							"Maya binary (.mb) forbidden OSL node type '" + ctx.currentNodeType + "'",
						} );
					}
				} else if ( tag == "CREA" ) {
					// Maya binary CREA layout: optional flags byte (0x00/0x01) + NUL-terminated name
					// (or packed "type\0name\0").
					size_t off = ( !payload.empty() && payload[0] <= 0x1Fu ) ? 1u : 0u;
					const std::string firstStr = readCStringAt( off );
					const size_t nextOff = off + firstStr.size() + 1u;
					const std::string secondStr = ( nextOff < payload.size() ) ? readCStringAt( nextOff ) : "";
					std::string nodeType = ctx.currentNodeType;
					std::string nodeName = firstStr;
					if ( !secondStr.empty() && nodeType.empty() ) {
						nodeType = firstStr;
						nodeName = secondStr;
					}
					ctx.currentNodeType.clear();
					ctx.currentNodeName = nodeName;
					const std::string typeLower = detail::toLowerAscii( nodeType );

					if ( auto tok = detail::matchForbiddenOslTypeOrToken( nodeType, true ) ) {
						ctx.osl->addFinding( BridgeOslFinding{
							nodeName,
							nodeName,
							nodeType,
							std::string( groupPath ),
							*tok,
							"Maya binary (.mb) CREA forbidden OSL node '" + nodeType + "'",
						} );
					} else if ( typeLower == "mesh" ) {
						BridgeMesh m{};
						m.name = nodeName.empty() ? ( "mb_mesh_" + std::to_string( ctx.pkg->meshes.size() ) )
												  : nodeName;
						ctx.pkg->meshes.push_back( std::move( m ) );
					} else if ( typeLower == "camera" ) {
						BridgeCamera c{};
						c.name = nodeName.empty() ? "mb_camera" : nodeName;
						ctx.pkg->cameras.push_back( std::move( c ) );
					} else if ( typeLower.find( "light" ) != std::string::npos ) {
						BridgeLight l{};
						l.name = nodeName.empty() ? "mb_light" : nodeName;
						ctx.pkg->lights.push_back( std::move( l ) );
					} else if ( typeLower == "standardsurface" || typeLower == "aistandardsurface" ||
								typeLower == "lambert" || typeLower == "blinn" || typeLower == "phong" ) {
						BridgeShaderGraph g{};
						g.name = nodeName.empty() ? ( "mb_mat_" + std::to_string( ctx.pkg->materials.size() ) )
												  : nodeName;
						g.nodes.push_back( BridgeMaterialNode{ g.name, nodeType, std::string( groupPath ), "", {},
															   {} } );
						ctx.pkg->materials.push_back( std::move( g ) );
					} else if ( typeLower == "joint" ) {
						BridgeJoint j{};
						j.name = nodeName.empty()
									 ? ( "mb_joint_" + std::to_string( ctx.pkg->skeleton.joints.size() ) )
									 : nodeName;
						j.parent = ctx.pkg->skeleton.joints.empty()
									   ? -1
									   : static_cast<int32_t>( ctx.pkg->skeleton.joints.size() - 1u );
						ctx.pkg->skeleton.joints.push_back( std::move( j ) );
						ctx.pkg->hasSkeleton = true;
					}
				} else if ( tag == "VT  " && !ctx.pkg->meshes.empty() ) {
					auto& mesh = ctx.pkg->meshes.back();
					const size_t vCount = payload.size() / 12u;
					mesh.positions.reserve( mesh.positions.size() + vCount );
					for ( size_t vi = 0u; vi < vCount; ++vi ) {
						const float x = detail::readF32Endian( payload.data() + vi * 12u + 0u, false );
						const float y = detail::readF32Endian( payload.data() + vi * 12u + 4u, false );
						const float z = detail::readF32Endian( payload.data() + vi * 12u + 8u, false );
						mesh.positions.push_back( detail::convertUpAxisPoint( BridgeVec3{ x, y, z },
																			  ctx.sourceYUp, ctx.unitScaleToCm ) );
					}
				} else if ( tag == "INDX" && !ctx.pkg->meshes.empty() ) {
					auto& mesh = ctx.pkg->meshes.back();
					const size_t iCount = payload.size() / 4u;
					mesh.indices.reserve( mesh.indices.size() + iCount );
					for ( size_t ii = 0u; ii < iCount; ++ii ) {
						mesh.indices.push_back( detail::readU32BE( payload.data() + ii * 4u ) );
					}
				} else if ( tag == "COLR" && !ctx.pkg->materials.empty() && payload.size() >= 12u ) {
					auto& mat = ctx.pkg->materials.back();
					mat.baseColor[0] = detail::readF32Endian( payload.data() + 0u, false );
					mat.baseColor[1] = detail::readF32Endian( payload.data() + 4u, false );
					mat.baseColor[2] = detail::readF32Endian( payload.data() + 8u, false );
					mat.baseColor[3] = 1.f;
				} else if ( tag == "STR " || tag == "ATTR" || tag == "SHAD" || tag == "OSL " || tag == "NODE" ) {
					// Scan NUL-separated strings inside string/attribute/shader chunks for OSL tokens!
					size_t pos = 0u;
					while ( pos < payload.size() ) {
						const std::string s = readCStringAt( pos );
						if ( !s.empty() ) {
							if ( auto tok = detail::matchForbiddenOslTypeOrToken(
									 s, tag == "SHAD" || tag == "OSL " || tag == "NODE" ) ) {
								ctx.osl->addFinding( BridgeOslFinding{
									ctx.currentNodeName,
									tag,
									s,
									std::string( groupPath ),
									*tok,
									"Maya binary (.mb) chunk '" + tag + "' contains forbidden OSL token '" +
										*tok + "'",
								} );
							}
						}
						pos += s.size() + 1u;
					}
				}
			}

			const size_t paddedPayload =
				static_cast<size_t>( ( payloadSize + alignBytes - 1u ) & ~( uint64_t( alignBytes ) - 1u ) );
			if ( headerSize + paddedPayload > bytes.size() - cur ) {
				break;
			}
			cur += headerSize + paddedPayload;
		}
	}

public:
	DccBridgeEngine() = default;
	explicit DccBridgeEngine( DccBridgeEngineConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const DccBridgeEngineConfig& config() const noexcept { return cfg_; }
	void setConfig( DccBridgeEngineConfig cfg ) noexcept { cfg_ = std::move( cfg ); }

	// ------------------------------------------------------------------------
	// 1. Canonical `.orra_asset.json` Importer
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importOrraAssetJson( std::string_view jsonText,
														  std::string_view sourceLabel = "<memory>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::OrraAssetJson;
		if ( jsonText.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "JSON interchange payload exceeds max_payload_mib limit";
			return res;
		}

		auto parsed = engine::core::parseConfigJson( jsonText, sourceLabel );
		if ( !parsed ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = parsed.error().format();
			return res;
		}
		if ( !parsed.value().isObject() ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Canonical .orra_asset.json root must be a JSON object";
			return res;
		}

		// Always run strict recursive OSL audit across the full JSON document first!
		detail::auditOslConfigValueRecursive( parsed.value(), "", "", res.oslAudit, 0u );
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected .orra_asset.json (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		const auto& root = parsed.value().asObject();
		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::OrraAssetJson;
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;

		if ( const auto* v = root.find( "schema_version" ); v && v->isInt() ) {
			pkg.schemaVersion = static_cast<uint32_t>( v->asInt() );
		}
		if ( const auto* v = root.find( "asset_name" ); v && v->isString() ) {
			pkg.assetName = v->asString();
		}
		if ( const auto* v = root.find( "asset_uuid" ); v && v->isString() ) {
			pkg.assetUuidStr = v->asString();
		} else {
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}
		if ( const auto* v = root.find( "source_dcc" ); v && v->isString() ) {
			pkg.sourceDcc = v->asString();
		}
		if ( const auto* v = root.find( "source_file" ); v && v->isString() ) {
			pkg.sourceFile = v->asString();
		}
		if ( const auto* v = root.find( "max_bone_influences" ); v && v->isInt() && v->asInt() > 0 ) {
			pkg.maxBoneInfluences = static_cast<uint32_t>( v->asInt() );
		}
		if ( const auto* cs = root.find( "coordinate_system" ); cs && cs->isObject() ) {
			const auto& cso = cs->asObject();
			if ( const auto* v = cso.find( "up_axis" ); v && v->isString() ) {
				pkg.coordinateSystem.upAxis = v->asString();
			}
			if ( const auto* v = cso.find( "forward_axis" ); v && v->isString() ) {
				pkg.coordinateSystem.forwardAxis = v->asString();
			}
			if ( const auto* v = cso.find( "handedness" ); v && v->isString() ) {
				pkg.coordinateSystem.handedness = v->asString();
			}
			if ( const auto* v = cso.find( "unit" ); v && v->isString() ) {
				pkg.coordinateSystem.unit = v->asString();
			}
		}

		// Parse materials & recursive shader nodes.
		if ( const auto* matsVal = root.find( "materials" ); matsVal && matsVal->isArray() ) {
			const auto& arr = matsVal->asArray();
			for ( size_t mi = 0u; mi < arr.size(); ++mi ) {
				if ( !arr[mi].isObject() ) {
					continue;
				}
				const auto& mo = arr[mi].asObject();
				BridgeShaderGraph g{};
				g.name = "mat_" + std::to_string( mi );
				if ( const auto* v = mo.find( "name" ); v && v->isString() ) {
					g.name = v->asString();
				}
				if ( const auto* v = mo.find( "uuid" ); v && v->isString() ) {
					g.uuidStr = v->asString();
				} else {
					g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + g.name );
				}
				if ( const auto* v = mo.find( "base_color" ); v ) {
					(void)detail::readJsonFloatArray( *v, g.baseColor.data(), 4u );
				}
				if ( const auto* v = mo.find( "roughness" ); v && v->isNumber() ) {
					g.roughness = static_cast<float>( v->asNumber() );
				}
				if ( const auto* v = mo.find( "metallic" ); v && v->isNumber() ) {
					g.metallic = static_cast<float>( v->asNumber() );
				}
				if ( const auto* v = mo.find( "flags" ); v && v->isInt() ) {
					g.flags = static_cast<uint32_t>( v->asInt() );
				}
				auto parseNodeList = []( auto&& self, const engine::core::ConfigArray& nodeArr,
										 std::vector<BridgeMaterialNode>& dst ) -> void {
					for ( size_t ni = 0u; ni < nodeArr.size(); ++ni ) {
						if ( !nodeArr[ni].isObject() ) {
							continue;
						}
						const auto& no = nodeArr[ni].asObject();
						BridgeMaterialNode nd{};
						if ( const auto* v = no.find( "name" ); v && v->isString() ) {
							nd.name = v->asString();
						}
						if ( const auto* v = no.find( "type" ); v && v->isString() ) {
							nd.type = v->asString();
						}
						if ( const auto* v = no.find( "group_path" ); v && v->isString() ) {
							nd.groupPath = v->asString();
						}
						if ( const auto* v = no.find( "shader_asset_path" ); v && v->isString() ) {
							nd.shaderAssetPath = v->asString();
						}
						if ( const auto* v = no.find( "children" ); v && v->isArray() ) {
							self( self, v->asArray(), nd.children );
						}
						dst.push_back( std::move( nd ) );
					}
				};
				if ( const auto* v = mo.find( "shader_nodes" ); v && v->isArray() ) {
					parseNodeList( parseNodeList, v->asArray(), g.nodes );
				}
				pkg.materials.push_back( std::move( g ) );
			}
		}

		// Parse meshes.
		if ( const auto* meshesVal = root.find( "meshes" ); meshesVal && meshesVal->isArray() ) {
			const auto& arr = meshesVal->asArray();
			for ( size_t mi = 0u; mi < arr.size(); ++mi ) {
				if ( !arr[mi].isObject() ) {
					continue;
				}
				const auto& mo = arr[mi].asObject();
				BridgeMesh m{};
				m.name = "mesh_" + std::to_string( mi );
				if ( const auto* v = mo.find( "name" ); v && v->isString() ) {
					m.name = v->asString();
				}
				if ( const auto* v = mo.find( "uuid" ); v && v->isString() ) {
					m.uuidStr = v->asString();
				} else {
					m.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + m.name );
				}
				if ( const auto* v = mo.find( "material_slot" ); v && v->isInt() && v->asInt() >= 0 ) {
					m.materialSlot = static_cast<uint32_t>( v->asInt() );
				}
				if ( const auto* v = mo.find( "skinned" ); v && v->isBool() ) {
					m.skinned = v->asBool();
				}
				if ( const auto* v = mo.find( "closed" ); v && v->isBool() ) {
					m.closed = v->asBool();
				}
				if ( const auto* v = mo.find( "positions" ); v && v->isArray() ) {
					const auto& pa = v->asArray();
					if ( pa.size() > cfg_.headlessMaxMeshVertices ) {
						res.errorCode = BridgeErrorCode::PayloadTooLarge;
						res.errorMessage = "Mesh vertex count exceeds headless_max_mesh_vertices";
						return res;
					}
					m.positions.reserve( pa.size() );
					for ( size_t k = 0u; k < pa.size(); ++k ) {
						float xyz[3]{};
						if ( !detail::readJsonFloatArray( pa[k], xyz, 3u ) ) {
							res.errorCode = BridgeErrorCode::ParseError;
							res.errorMessage = "Invalid position triplet in mesh '" + m.name + "'";
							return res;
						}
						m.positions.push_back( BridgeVec3{ xyz[0], xyz[1], xyz[2] } );
					}
				}
				if ( const auto* v = mo.find( "normals" ); v && v->isArray() ) {
					const auto& na = v->asArray();
					m.normals.reserve( na.size() );
					for ( size_t k = 0u; k < na.size(); ++k ) {
						float xyz[3]{};
						if ( !detail::readJsonFloatArray( na[k], xyz, 3u ) ) {
							res.errorCode = BridgeErrorCode::ParseError;
							res.errorMessage = "Invalid normal triplet in mesh '" + m.name + "'";
							return res;
						}
						m.normals.push_back( BridgeVec3{ xyz[0], xyz[1], xyz[2] } );
					}
				}
				if ( const auto* v = mo.find( "tangents" ); v && v->isArray() ) {
					const auto& ta = v->asArray();
					m.tangents.reserve( ta.size() );
					for ( size_t k = 0u; k < ta.size(); ++k ) {
						float xyzw[4]{ 1.f, 0.f, 0.f, 1.f };
						if ( detail::readJsonFloatArray( ta[k], xyzw, 4u ) ) {
							m.tangents.push_back( BridgeVec4{ xyzw[0], xyzw[1], xyzw[2], xyzw[3] } );
						}
					}
				}
				if ( const auto* v = mo.find( "uvs" ); v && v->isArray() ) {
					const auto& ua = v->asArray();
					m.uvs.reserve( ua.size() );
					for ( size_t k = 0u; k < ua.size(); ++k ) {
						float uv[2]{};
						if ( detail::readJsonFloatArray( ua[k], uv, 2u ) ) {
							m.uvs.push_back( BridgeVec2{ uv[0], uv[1] } );
						}
					}
				}
				if ( const auto* v = mo.find( "indices" ); v && v->isArray() ) {
					const auto& ia = v->asArray();
					if ( ia.size() / 3u > cfg_.headlessMaxMeshTriangles ) {
						res.errorCode = BridgeErrorCode::PayloadTooLarge;
						res.errorMessage = "Mesh triangle count exceeds headless_max_mesh_triangles";
						return res;
					}
					m.indices.reserve( ia.size() );
					for ( size_t k = 0u; k < ia.size(); ++k ) {
						if ( !ia[k].isInt() || ia[k].asInt() < 0 ) {
							res.errorCode = BridgeErrorCode::ParseError;
							res.errorMessage = "Invalid negative or non-integer index in mesh '" + m.name + "'";
							return res;
						}
						m.indices.push_back( static_cast<uint32_t>( ia[k].asInt() ) );
					}
				}
				if ( const auto* v = mo.find( "skin_weights" ); v && v->isArray() ) {
					const auto& sa = v->asArray();
					m.skinWeights.reserve( sa.size() );
					for ( size_t k = 0u; k < sa.size(); ++k ) {
						BridgeVertexSkinWeights sw{};
						if ( sa[k].isObject() ) {
							const auto& swo = sa[k].asObject();
							if ( const auto* bv = swo.find( "bones" ); bv && bv->isArray() ) {
								for ( size_t bi = 0u; bi < bv->asArray().size(); ++bi ) {
									if ( bv->asArray()[bi].isInt() && bv->asArray()[bi].asInt() >= 0 ) {
										sw.bones.push_back( static_cast<uint16_t>( bv->asArray()[bi].asInt() ) );
									}
								}
							}
							if ( const auto* wv = swo.find( "weights" ); wv && wv->isArray() ) {
								for ( size_t wi = 0u; wi < wv->asArray().size(); ++wi ) {
									if ( wv->asArray()[wi].isNumber() ) {
										sw.weights.push_back(
											static_cast<float>( wv->asArray()[wi].asNumber() ) );
									}
								}
							}
						}
						m.skinWeights.push_back( std::move( sw ) );
					}
				}
				if ( const auto* v = mo.find( "blendshapes" ); v && v->isArray() ) {
					const auto& ba = v->asArray();
					for ( size_t bi = 0u; bi < ba.size(); ++bi ) {
						if ( !ba[bi].isObject() ) {
							continue;
						}
						const auto& bso = ba[bi].asObject();
						BridgeBlendShape bs{};
						if ( const auto* bn = bso.find( "name" ); bn && bn->isString() ) {
							bs.name = bn->asString();
						}
						if ( const auto* sd = bso.find( "sparse_deltas" ); sd && sd->isArray() ) {
							const auto& da = sd->asArray();
							for ( size_t di = 0u; di < da.size(); ++di ) {
								if ( da[di].isArray() && da[di].asArray().size() >= 4u ) {
									const auto& item = da[di].asArray();
									if ( item[0].isInt() && item[0].asInt() >= 0 && item[1].isNumber() &&
										 item[2].isNumber() && item[3].isNumber() ) {
										bs.sparseDeltas.push_back( BridgeBlendShapeDelta{
											static_cast<uint32_t>( item[0].asInt() ),
											BridgeVec3{
												static_cast<float>( item[1].asNumber() ),
												static_cast<float>( item[2].asNumber() ),
												static_cast<float>( item[3].asNumber() ),
											},
										} );
									}
								}
							}
						}
						m.blendshapes.push_back( std::move( bs ) );
					}
				}
				pkg.meshes.push_back( std::move( m ) );
			}
		}

		// Parse skeleton.
		if ( const auto* skVal = root.find( "skeleton" ); skVal && skVal->isObject() ) {
			pkg.hasSkeleton = true;
			const auto& sko = skVal->asObject();
			if ( const auto* bonesVal = sko.find( "bones" ); bonesVal && bonesVal->isArray() ) {
				const auto& ba = bonesVal->asArray();
				pkg.skeleton.joints.reserve( ba.size() );
				for ( size_t bi = 0u; bi < ba.size(); ++bi ) {
					if ( !ba[bi].isObject() ) {
						continue;
					}
					const auto& bo = ba[bi].asObject();
					BridgeJoint j{};
					if ( const auto* v = bo.find( "name" ); v && v->isString() ) {
						j.name = v->asString();
					}
					if ( const auto* v = bo.find( "parent" ); v && v->isInt() ) {
						j.parent = static_cast<int32_t>( v->asInt() );
					}
					if ( const auto* v = bo.find( "bind_pos" ); v ) {
						float p[3]{};
						if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
							j.bindPos = BridgeVec3{ p[0], p[1], p[2] };
						}
					}
					if ( const auto* v = bo.find( "bind_rot" ); v ) {
						float q[4]{ 0.f, 0.f, 0.f, 1.f };
						if ( detail::readJsonFloatArray( *v, q, 4u ) ) {
							j.bindRot = BridgeQuat{ q[0], q[1], q[2], q[3] };
						}
					}
					if ( const auto* v = bo.find( "bind_scale" ); v ) {
						float s[3]{ 1.f, 1.f, 1.f };
						if ( detail::readJsonFloatArray( *v, s, 3u ) ) {
							j.bindScale = BridgeVec3{ s[0], s[1], s[2] };
						}
					}
					if ( const auto* v = bo.find( "joint_kind" ); v && v->isString() ) {
						j.jointKind = v->asString();
					}
					if ( const auto* v = bo.find( "limits" ); v && v->isObject() ) {
						const auto& lo = v->asObject();
						if ( const auto* x = lo.find( "swing_y_rad" ); x && x->isNumber() ) {
							j.limits.swingYRad = static_cast<float>( x->asNumber() );
						}
						if ( const auto* x = lo.find( "swing_z_rad" ); x && x->isNumber() ) {
							j.limits.swingZRad = static_cast<float>( x->asNumber() );
						}
						if ( const auto* x = lo.find( "twist_min_rad" ); x && x->isNumber() ) {
							j.limits.twistMinRad = static_cast<float>( x->asNumber() );
						}
						if ( const auto* x = lo.find( "twist_max_rad" ); x && x->isNumber() ) {
							j.limits.twistMaxRad = static_cast<float>( x->asNumber() );
						}
						if ( const auto* x = lo.find( "hinge_min_rad" ); x && x->isNumber() ) {
							j.limits.hingeMinRad = static_cast<float>( x->asNumber() );
						}
						if ( const auto* x = lo.find( "hinge_max_rad" ); x && x->isNumber() ) {
							j.limits.hingeMaxRad = static_cast<float>( x->asNumber() );
						}
					}
					pkg.skeleton.joints.push_back( std::move( j ) );
				}
			}
		}

		// Parse rbf_correctives, groom, sockets, colliders.
		if ( const auto* rbfVal = root.find( "rbf_correctives" ); rbfVal && rbfVal->isArray() ) {
			const auto& ra = rbfVal->asArray();
			for ( size_t i = 0u; i < ra.size(); ++i ) {
				if ( !ra[i].isObject() ) {
					continue;
				}
				const auto& ro = ra[i].asObject();
				BridgeRbfSolver rbf{};
				if ( const auto* v = ro.find( "name" ); v && v->isString() ) {
					rbf.name = v->asString();
				}
				if ( const auto* v = ro.find( "kernel" ); v && v->isString() ) {
					rbf.kernel = v->asString();
				}
				if ( const auto* v = ro.find( "radius" ); v && v->isNumber() ) {
					rbf.radius = static_cast<float>( v->asNumber() );
				}
				if ( const auto* v = ro.find( "driver_bones" ); v && v->isArray() ) {
					for ( size_t b = 0u; b < v->asArray().size(); ++b ) {
						if ( v->asArray()[b].isString() ) {
							rbf.driverBones.push_back( v->asArray()[b].asString() );
						}
					}
				}
				if ( const auto* v = ro.find( "poses" ); v && v->isArray() ) {
					for ( size_t pi = 0u; pi < v->asArray().size(); ++pi ) {
						if ( !v->asArray()[pi].isObject() ) {
							continue;
						}
						const auto& po = v->asArray()[pi].asObject();
						BridgeRbfPose pose{};
						if ( const auto* pn = po.find( "name" ); pn && pn->isString() ) {
							pose.name = pn->asString();
						}
						if ( const auto* dr = po.find( "driver_rots" ); dr && dr->isArray() ) {
							for ( size_t ri = 0u; ri < dr->asArray().size(); ++ri ) {
								float q[4]{ 0.f, 0.f, 0.f, 1.f };
								if ( detail::readJsonFloatArray( dr->asArray()[ri], q, 4u ) ) {
									pose.driverRots.push_back( BridgeQuat{ q[0], q[1], q[2], q[3] } );
								}
							}
						}
						if ( const auto* tg = po.find( "targets" ); tg && tg->isObject() ) {
							const auto& to = tg->asObject();
							for ( size_t ti = 0u; ti < to.size(); ++ti ) {
								const auto& mem = to.memberAt( ti );
								if ( mem.value.isNumber() ) {
									pose.targets.emplace_back( mem.key,
															   static_cast<float>( mem.value.asNumber() ) );
								}
							}
						}
						rbf.poses.push_back( std::move( pose ) );
					}
				}
				pkg.rbfCorrectives.push_back( std::move( rbf ) );
			}
		}

		if ( const auto* gv = root.find( "groom" ); gv && gv->isObject() ) {
			const auto& go = gv->asObject();
			if ( const auto* ec = go.find( "expected_strand_count" ); ec && ec->isInt() && ec->asInt() >= 0 ) {
				pkg.groom.expectedStrandCount = static_cast<uint32_t>( ec->asInt() );
			}
			if ( const auto* sv = go.find( "strands" ); sv && sv->isArray() ) {
				for ( size_t si = 0u; si < sv->asArray().size(); ++si ) {
					if ( !sv->asArray()[si].isObject() ) {
						continue;
					}
					const auto& so = sv->asArray()[si].asObject();
					BridgeGroomStrand strand{};
					if ( const auto* pv = so.find( "points" ); pv && pv->isArray() ) {
						for ( size_t pi = 0u; pi < pv->asArray().size(); ++pi ) {
							float p[3]{};
							if ( detail::readJsonFloatArray( pv->asArray()[pi], p, 3u ) ) {
								strand.points.push_back( BridgeVec3{ p[0], p[1], p[2] } );
							}
						}
					}
					if ( const auto* wv = so.find( "widths" ); wv && wv->isArray() ) {
						for ( size_t wi = 0u; wi < wv->asArray().size(); ++wi ) {
							if ( wv->asArray()[wi].isNumber() ) {
								strand.widths.push_back( static_cast<float>( wv->asArray()[wi].asNumber() ) );
							}
						}
					}
					pkg.groom.strands.push_back( std::move( strand ) );
				}
			}
		}

		if ( const auto* sv = root.find( "sockets" ); sv && sv->isArray() ) {
			for ( size_t i = 0u; i < sv->asArray().size(); ++i ) {
				if ( !sv->asArray()[i].isObject() ) {
					continue;
				}
				const auto& so = sv->asArray()[i].asObject();
				BridgeSocket sock{};
				if ( const auto* v = so.find( "name" ); v && v->isString() ) {
					sock.name = v->asString();
				}
				if ( const auto* v = so.find( "parent_bone" ); v && v->isString() ) {
					sock.parentBone = v->asString();
				}
				if ( const auto* v = so.find( "local_pos" ); v ) {
					float p[3]{};
					if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
						sock.localPos = BridgeVec3{ p[0], p[1], p[2] };
					}
				}
				if ( const auto* v = so.find( "local_rot" ); v ) {
					float q[4]{ 0.f, 0.f, 0.f, 1.f };
					if ( detail::readJsonFloatArray( *v, q, 4u ) ) {
						sock.localRot = BridgeQuat{ q[0], q[1], q[2], q[3] };
					}
				}
				pkg.sockets.push_back( std::move( sock ) );
			}
		}

		if ( const auto* cv = root.find( "colliders" ); cv && cv->isArray() ) {
			for ( size_t i = 0u; i < cv->asArray().size(); ++i ) {
				if ( !cv->asArray()[i].isObject() ) {
					continue;
				}
				const auto& co = cv->asArray()[i].asObject();
				BridgeCollider col{};
				if ( const auto* v = co.find( "name" ); v && v->isString() ) {
					col.name = v->asString();
				}
				if ( const auto* v = co.find( "bone" ); v && v->isString() ) {
					col.bone = v->asString();
				}
				if ( const auto* v = co.find( "shape" ); v && v->isString() ) {
					col.shape = v->asString();
				}
				if ( const auto* v = co.find( "point_a" ); v ) {
					float p[3]{};
					if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
						col.pointA = BridgeVec3{ p[0], p[1], p[2] };
					}
				}
				if ( const auto* v = co.find( "point_b" ); v ) {
					float p[3]{};
					if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
						col.pointB = BridgeVec3{ p[0], p[1], p[2] };
					}
				}
				if ( const auto* v = co.find( "radius" ); v && v->isNumber() ) {
					col.radius = static_cast<float>( v->asNumber() );
				}
				if ( const auto* v = co.find( "center" ); v ) {
					float p[3]{};
					if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
						col.center = BridgeVec3{ p[0], p[1], p[2] };
					}
				}
				if ( const auto* v = co.find( "half_extents" ); v ) {
					float p[3]{};
					if ( detail::readJsonFloatArray( *v, p, 3u ) ) {
						col.halfExtents = BridgeVec3{ p[0], p[1], p[2] };
					}
				}
				pkg.colliders.push_back( std::move( col ) );
			}
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 2. Native Headless Blender `.blend` Binary SDNA Importer
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importBlendBinary( std::span<const uint8_t> rawInput,
														std::string_view sourceLabel = "<memory.blend>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::BlenderBlend;
		if ( rawInput.size() < 12u ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = ".blend buffer smaller than 12-byte header";
			return res;
		}
		if ( rawInput.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = ".blend input exceeds max_payload_mib limit";
			return res;
		}

		// Detect optional gzip (0x1F 0x8B) or zstd (0x28 0xB5 0x2F 0xFD) outer wrapper.
		std::vector<uint8_t> inflated;
		std::span<const uint8_t> blendBytes = rawInput;
		if ( rawInput[0] == 0x1Fu && rawInput[1] == 0x8Bu ) {
			std::string zErr;
			if ( !detail::decompressGzipBounded( rawInput, cfg_.maxPayloadBytes(), inflated, zErr ) ) {
				res.errorCode = BridgeErrorCode::CompressedStreamError;
				res.errorMessage = "Failed to inflate gzip-compressed .blend: " + zErr;
				return res;
			}
			blendBytes = inflated;
		} else if ( rawInput.size() >= 4u && rawInput[0] == 0x28u && rawInput[1] == 0xB5u &&
					rawInput[2] == 0x2Fu && rawInput[3] == 0xFDu ) {
			res.errorCode = BridgeErrorCode::CompressedStreamError;
			res.errorMessage =
				"zstd-compressed .blend detected; save uncompressed or gzip-compressed for headless SDNA import";
			return res;
		}

		if ( blendBytes.size() < 12u || std::memcmp( blendBytes.data(), "BLENDER", 7u ) != 0 ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Missing 12-byte 'BLENDER' header magic";
			return res;
		}

		const char ptrChar = static_cast<char>( blendBytes[7] );
		const char endChar = static_cast<char>( blendBytes[8] );
		if ( ptrChar != '_' && ptrChar != '-' ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Invalid .blend pointer-size header marker (expected '_' or '-')";
			return res;
		}
		if ( endChar != 'v' && endChar != 'V' ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Invalid .blend endianness header marker (expected 'v' or 'V')";
			return res;
		}
		const uint32_t ptrSize = ( ptrChar == '-' ) ? 8u : 4u;
		const bool littleEndian = ( endChar == 'v' );
		res.blendVersionString.assign( reinterpret_cast<const char*>( blendBytes.data() + 9u ), 3u );

		const size_t bheadSize = ( ptrSize == 8u ) ? 24u : 20u;
		std::vector<BlendBlock> blocks;
		std::unordered_map<uint64_t, size_t> ptrToBlock;
		size_t dnaBlockIdx = std::numeric_limits<size_t>::max();
		size_t cursor = 12u;

		while ( cursor + bheadSize <= blendBytes.size() ) {
			if ( blocks.size() >= cfg_.headlessMaxBlendBlocks ) {
				res.errorCode = BridgeErrorCode::PayloadTooLarge;
				res.errorMessage = ".blend block count exceeds headless_max_blend_blocks";
				return res;
			}
			BlendBlock blk{};
			std::memcpy( blk.code.data(), blendBytes.data() + cursor, 4u );
			const uint8_t* h = blendBytes.data() + cursor;
			blk.size = littleEndian ? detail::readU32LE( h + 4u ) : detail::readU32BE( h + 4u );
			if ( ptrSize == 8u ) {
				blk.oldPtr = littleEndian ? detail::readU64LE( h + 8u ) : detail::readU64BE( h + 8u );
				blk.sdnaNr = littleEndian ? detail::readU32LE( h + 16u ) : detail::readU32BE( h + 16u );
				blk.count = littleEndian ? detail::readU32LE( h + 20u ) : detail::readU32BE( h + 20u );
			} else {
				blk.oldPtr = uint64_t( littleEndian ? detail::readU32LE( h + 8u ) : detail::readU32BE( h + 8u ) );
				blk.sdnaNr = littleEndian ? detail::readU32LE( h + 12u ) : detail::readU32BE( h + 12u );
				blk.count = littleEndian ? detail::readU32LE( h + 16u ) : detail::readU32BE( h + 16u );
			}
			blk.dataOffset = cursor + bheadSize;
			if ( blk.dataOffset + blk.size > blendBytes.size() ) {
				res.errorCode = BridgeErrorCode::ParseError;
				res.errorMessage = "Truncated .blend BHead block payload";
				return res;
			}

			const std::string codeStr = cleanBlendCode( blk.code );
			const size_t myIdx = blocks.size();
			if ( codeStr == "DNA1" ) {
				dnaBlockIdx = myIdx;
			}
			if ( blk.oldPtr != 0u ) {
				ptrToBlock[blk.oldPtr] = myIdx;
			}
			blocks.push_back( blk );
			cursor = blk.dataOffset + blk.size;
			if ( codeStr == "ENDB" ) {
				break;
			}
		}

		res.parsedBlockCount = static_cast<uint32_t>( blocks.size() );
		if ( dnaBlockIdx == std::numeric_limits<size_t>::max() ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = ".blend file missing required DNA1 SDNA schema block";
			return res;
		}

		SdnaSchema schema{};
		std::string dnaErr;
		const auto& dnaBlk = blocks[dnaBlockIdx];
		if ( !parseSdnaBlock( blendBytes.subspan( dnaBlk.dataOffset, dnaBlk.size ), ptrSize, littleEndian,
							  cfg_.headlessMaxSdnaStructs, schema, dnaErr ) ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Failed to decode DNA1 SDNA schema: " + dnaErr;
			return res;
		}
		res.parsedSdnaStructCount = static_cast<uint32_t>( schema.structs.size() );

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::BlenderBlend;
		pkg.sourceDcc = "blender";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "blend_scene" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		// Map oldPtr -> resolved datablock name for Object.data / Material lookups.
		std::unordered_map<uint64_t, std::string> ptrToBlockName;
		std::unordered_map<uint64_t, uint32_t> matPtrToSlot;
		std::unordered_set<size_t> consumedNtBlocks;

		// Pass 2A: Decode Materials (MA) + attached NodeTrees (NT).
		for ( size_t bi = 0u; bi < blocks.size(); ++bi ) {
			const auto& blk = blocks[bi];
			const std::string codeStr = cleanBlendCode( blk.code );
			if ( codeStr != "MA" || blk.sdnaNr >= schema.structs.size() ) {
				continue;
			}
			const auto& st = schema.structs[blk.sdnaNr];
			const std::span<const uint8_t> bytes = blendBytes.subspan( blk.dataOffset, blk.size );
			BridgeShaderGraph mat{};
			mat.name = readBlendStructIdName( schema, st, bytes, "MA" );
			if ( mat.name.empty() ) {
				mat.name = "blend_mat_" + std::to_string( pkg.materials.size() );
			}
			mat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + mat.name );
			float r = 0.8f, g = 0.8f, b = 0.8f, a = 1.f;
			if ( const auto* f = findSdnaField( st, "r" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &r, 1u );
			}
			if ( const auto* f = findSdnaField( st, "g" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &g, 1u );
			}
			if ( const auto* f = findSdnaField( st, "b" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &b, 1u );
			}
			if ( const auto* f = findSdnaField( st, "a" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &a, 1u );
			}
			mat.baseColor = { r, g, b, a };
			if ( const auto* f = findSdnaField( st, "roughness" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &mat.roughness, 1u );
			}
			if ( const auto* f = findSdnaField( st, "metallic" ) ) {
				(void)readSdnaFloats( bytes, *f, littleEndian, &mat.metallic, 1u );
			}

			uint64_t ntPtr = 0u;
			if ( const auto* fNt = findSdnaField( st, "nodetree" ) ) {
				(void)readSdnaPtr( bytes, *fNt, ptrSize, littleEndian, ntPtr );
			}
			if ( ntPtr != 0u ) {
				if ( auto itNt = ptrToBlock.find( ntPtr ); itNt != ptrToBlock.end() ) {
					std::unordered_set<uint64_t> visitedTrees;
					consumedNtBlocks.insert( itNt->second );
					extractBlendNodeTreeRecursive( schema, blendBytes, blocks, ptrToBlock, itNt->second, "",
												   visitedTrees, mat.nodes, &consumedNtBlocks );
				}
			}

			const uint32_t slot = static_cast<uint32_t>( pkg.materials.size() );
			if ( blk.oldPtr != 0u ) {
				matPtrToSlot[blk.oldPtr] = slot;
				ptrToBlockName[blk.oldPtr] = mat.name;
			}
			pkg.materials.push_back( std::move( mat ) );
		}

		// Pass 2B: Audit ALL standalone / unreferenced NT (bNodeTree) blocks so hidden OSL groups can NEVER slip by!
		for ( size_t bi = 0u; bi < blocks.size(); ++bi ) {
			const auto& blk = blocks[bi];
			if ( cleanBlendCode( blk.code ) != "NT" || consumedNtBlocks.contains( bi ) ||
				 blk.sdnaNr >= schema.structs.size() ) {
				continue;
			}
			const auto& st = schema.structs[blk.sdnaNr];
			const std::span<const uint8_t> bytes = blendBytes.subspan( blk.dataOffset, blk.size );
			BridgeShaderGraph ntGraph{};
			ntGraph.name = readBlendStructIdName( schema, st, bytes, "NT" );
			if ( ntGraph.name.empty() ) {
				ntGraph.name = "nodetree_" + std::to_string( bi );
			}
			ntGraph.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + ntGraph.name );
			std::unordered_set<uint64_t> visitedTrees;
			extractBlendNodeTreeRecursive( schema, blendBytes, blocks, ptrToBlock, bi, ntGraph.name,
										   visitedTrees, ntGraph.nodes, &consumedNtBlocks );
			if ( !ntGraph.nodes.empty() ) {
				// Audit standalone node trees; attach as material graph if no materials exist yet.
				for ( const auto& nd : ntGraph.nodes ) {
					detail::auditOslNodeRecursive( ntGraph.name, nd, ntGraph.name, res.oslAudit );
				}
				if ( pkg.materials.empty() ) {
					pkg.materials.push_back( std::move( ntGraph ) );
				}
			}
		}

		// Pass 2C: Decode Meshes (ME), Cameras (CA), Lights (LA), Armatures (AR).
		for ( size_t bi = 0u; bi < blocks.size(); ++bi ) {
			const auto& blk = blocks[bi];
			const std::string codeStr = cleanBlendCode( blk.code );
			if ( blk.sdnaNr >= schema.structs.size() ) {
				continue;
			}
			const auto& st = schema.structs[blk.sdnaNr];
			const std::span<const uint8_t> bytes = blendBytes.subspan( blk.dataOffset, blk.size );

			if ( codeStr == "ME" ) {
				BridgeMesh mesh{};
				mesh.name = readBlendStructIdName( schema, st, bytes, "ME" );
				if ( mesh.name.empty() ) {
					mesh.name = "blend_mesh_" + std::to_string( pkg.meshes.size() );
				}
				mesh.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + mesh.name );
				mesh.closed = true;

				// Resolve optional Material** mat pointer array -> materialSlot.
				uint64_t matArrPtr = 0u;
				if ( const auto* fMat = findSdnaField( st, "mat" ) ) {
					(void)readSdnaPtr( bytes, *fMat, ptrSize, littleEndian, matArrPtr );
				}
				if ( matArrPtr != 0u ) {
					if ( auto itSlotDirect = matPtrToSlot.find( matArrPtr );
						 itSlotDirect != matPtrToSlot.end() ) {
						mesh.materialSlot = itSlotDirect->second;
					} else if ( auto itArr = ptrToBlock.find( matArrPtr ); itArr != ptrToBlock.end() ) {
						const auto& arrBlk = blocks[itArr->second];
						if ( arrBlk.size >= ptrSize ) {
							const uint8_t* p = blendBytes.data() + arrBlk.dataOffset;
							const uint64_t firstMatPtr =
								( ptrSize == 8u )
									? ( littleEndian ? detail::readU64LE( p ) : detail::readU64BE( p ) )
									: uint64_t( littleEndian ? detail::readU32LE( p ) : detail::readU32BE( p ) );
							if ( auto itSlot = matPtrToSlot.find( firstMatPtr ); itSlot != matPtrToSlot.end() ) {
								mesh.materialSlot = itSlot->second;
							}
						}
					}
				}

				// Extract vertex array (*mvert -> MVert.co[3], optional MVert.no[3]).
				uint64_t mvertPtr = 0u;
				if ( const auto* f = findSdnaField( st, "mvert" ) ) {
					(void)readSdnaPtr( bytes, *f, ptrSize, littleEndian, mvertPtr );
				}
				if ( mvertPtr != 0u ) {
					if ( auto itV = ptrToBlock.find( mvertPtr ); itV != ptrToBlock.end() ) {
						const auto& vBlk = blocks[itV->second];
						if ( vBlk.sdnaNr < schema.structs.size() ) {
							const auto& vSt = schema.structs[vBlk.sdnaNr];
							const std::span<const uint8_t> vBytes =
								blendBytes.subspan( vBlk.dataOffset, vBlk.size );
							const auto* fCo = findSdnaField( vSt, "co" );
							const auto* fNo = findSdnaField( vSt, "no" );
							const uint32_t stride = vSt.byteSize;
							const uint32_t vCount =
								( stride > 0u )
									? std::min<uint32_t>( vBlk.count, uint32_t( vBytes.size() / stride ) )
									: 0u;
							if ( vCount > cfg_.headlessMaxMeshVertices ) {
								res.errorCode = BridgeErrorCode::PayloadTooLarge;
								res.errorMessage = ".blend mesh vertex count exceeds limit";
								return res;
							}
							if ( fCo != nullptr ) {
								mesh.positions.reserve( vCount );
								for ( uint32_t vi = 0u; vi < vCount; ++vi ) {
									const auto elem = vBytes.subspan( size_t( vi ) * size_t( stride ), stride );
									float co[3]{ 0.f, 0.f, 0.f };
									if ( readSdnaFloats( elem, *fCo, littleEndian, co, 3u ) ) {
										// Blender Z-up meters -> Orra Z-up cm.
										mesh.positions.push_back(
											BridgeVec3{ co[0] * 100.f, co[1] * 100.f, co[2] * 100.f } );
									}
									if ( fNo != nullptr && fNo->elemSize == 2u && fNo->arrayLen >= 3u &&
										 size_t( fNo->offset ) + 6u <= elem.size() ) {
										const uint8_t* np = elem.data() + fNo->offset;
										const int16_t nx = static_cast<int16_t>(
											littleEndian ? detail::readU16LE( np ) : detail::readU16BE( np ) );
										const int16_t ny = static_cast<int16_t>(
											littleEndian ? detail::readU16LE( np + 2u )
														 : detail::readU16BE( np + 2u ) );
										const int16_t nz = static_cast<int16_t>(
											littleEndian ? detail::readU16LE( np + 4u )
														 : detail::readU16BE( np + 4u ) );
										if ( nx != 0 || ny != 0 || nz != 0 ) {
											mesh.normals.push_back( detail::normalizeVec3(
												BridgeVec3{ float( nx ), float( ny ), float( nz ) } ) );
										}
									}
								}
							}
						}
					}
				}

				// Extract polygon + loop indices (*mpoly + *mloop).
				uint64_t mpolyPtr = 0u;
				uint64_t mloopPtr = 0u;
				if ( const auto* f = findSdnaField( st, "mpoly" ) ) {
					(void)readSdnaPtr( bytes, *f, ptrSize, littleEndian, mpolyPtr );
				}
				if ( const auto* f = findSdnaField( st, "mloop" ) ) {
					(void)readSdnaPtr( bytes, *f, ptrSize, littleEndian, mloopPtr );
				}
				if ( mpolyPtr != 0u && mloopPtr != 0u ) {
					auto itP = ptrToBlock.find( mpolyPtr );
					auto itL = ptrToBlock.find( mloopPtr );
					if ( itP != ptrToBlock.end() && itL != ptrToBlock.end() ) {
						const auto& pBlk = blocks[itP->second];
						const auto& lBlk = blocks[itL->second];
						if ( pBlk.sdnaNr < schema.structs.size() && lBlk.sdnaNr < schema.structs.size() ) {
							const auto& pSt = schema.structs[pBlk.sdnaNr];
							const auto& lSt = schema.structs[lBlk.sdnaNr];
							const auto pBytes = blendBytes.subspan( pBlk.dataOffset, pBlk.size );
							const auto lBytes = blendBytes.subspan( lBlk.dataOffset, lBlk.size );
							const auto* fLoopStart = findSdnaField( pSt, "loopstart" );
							const auto* fTotLoop = findSdnaField( pSt, "totloop" );
							const auto* fLoopV = findSdnaField( lSt, "v" );

							std::vector<uint32_t> loopVerts;
							if ( fLoopV != nullptr && lSt.byteSize > 0u ) {
								const uint32_t lCount =
									std::min<uint32_t>( lBlk.count, uint32_t( lBytes.size() / lSt.byteSize ) );
								loopVerts.reserve( lCount );
								for ( uint32_t li = 0u; li < lCount; ++li ) {
									int64_t vi = 0;
									const auto elem =
										lBytes.subspan( size_t( li ) * size_t( lSt.byteSize ), lSt.byteSize );
									if ( readSdnaInt( elem, *fLoopV, littleEndian, vi ) && vi >= 0 ) {
										loopVerts.push_back( static_cast<uint32_t>( vi ) );
									}
								}
							}
							if ( fLoopStart != nullptr && fTotLoop != nullptr && pSt.byteSize > 0u ) {
								const uint32_t pCount =
									std::min<uint32_t>( pBlk.count, uint32_t( pBytes.size() / pSt.byteSize ) );
								for ( uint32_t pi = 0u; pi < pCount; ++pi ) {
									const auto elem =
										pBytes.subspan( size_t( pi ) * size_t( pSt.byteSize ), pSt.byteSize );
									int64_t ls = 0;
									int64_t tl = 0;
									if ( !readSdnaInt( elem, *fLoopStart, littleEndian, ls ) ||
										 !readSdnaInt( elem, *fTotLoop, littleEndian, tl ) || ls < 0 || tl < 3 ) {
										continue;
									}
									const size_t start = static_cast<size_t>( ls );
									const size_t count = static_cast<size_t>( tl );
									if ( start + count > loopVerts.size() ) {
										continue;
									}
									// Fan triangulation preserving outward winding.
									for ( size_t k = 1u; k + 1u < count; ++k ) {
										mesh.indices.push_back( loopVerts[start] );
										mesh.indices.push_back( loopVerts[start + k] );
										mesh.indices.push_back( loopVerts[start + k + 1u] );
									}
								}
							}
						}
					}
				}

				if ( !mesh.positions.empty() ) {
					detail::populateMissingMeshAttributes( mesh );
				}
				if ( blk.oldPtr != 0u ) {
					ptrToBlockName[blk.oldPtr] = mesh.name;
				}
				pkg.meshes.push_back( std::move( mesh ) );
			} else if ( codeStr == "CA" ) {
				BridgeCamera cam{};
				cam.name = readBlendStructIdName( schema, st, bytes, "CA" );
				if ( cam.name.empty() ) {
					cam.name = "blend_camera_" + std::to_string( pkg.cameras.size() );
				}
				if ( const auto* f = findSdnaField( st, "lens" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &cam.focalLengthMm, 1u );
				}
				if ( const auto* f = findSdnaField( st, "sensor_x" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &cam.sensorWidthMm, 1u );
				}
				if ( const auto* f = findSdnaField( st, "clip_start" ) ) {
					float mClip = 0.01f;
					if ( readSdnaFloats( bytes, *f, littleEndian, &mClip, 1u ) ) {
						cam.nearClipCm = mClip * 100.f;
					}
				}
				if ( const auto* f = findSdnaField( st, "clip_end" ) ) {
					float mClip = 1000.f;
					if ( readSdnaFloats( bytes, *f, littleEndian, &mClip, 1u ) ) {
						cam.farClipCm = mClip * 100.f;
					}
				}
				if ( const auto* f = findSdnaField( st, "type" ) ) {
					int64_t t = 0;
					if ( readSdnaInt( bytes, *f, littleEndian, t ) ) {
						cam.orthographic = ( t == 1 );
					}
				}
				if ( blk.oldPtr != 0u ) {
					ptrToBlockName[blk.oldPtr] = cam.name;
				}
				pkg.cameras.push_back( std::move( cam ) );
			} else if ( codeStr == "LA" ) {
				BridgeLight lgt{};
				lgt.name = readBlendStructIdName( schema, st, bytes, "LA" );
				if ( lgt.name.empty() ) {
					lgt.name = "blend_light_" + std::to_string( pkg.lights.size() );
				}
				if ( const auto* f = findSdnaField( st, "r" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &lgt.color[0], 1u );
				}
				if ( const auto* f = findSdnaField( st, "g" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &lgt.color[1], 1u );
				}
				if ( const auto* f = findSdnaField( st, "b" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &lgt.color[2], 1u );
				}
				if ( const auto* f = findSdnaField( st, "energy" ) ) {
					(void)readSdnaFloats( bytes, *f, littleEndian, &lgt.intensity, 1u );
				}
				if ( const auto* f = findSdnaField( st, "type" ) ) {
					int64_t t = 0;
					if ( readSdnaInt( bytes, *f, littleEndian, t ) ) {
						switch ( t ) {
							case 1:
								lgt.kind = "directional";
								break;
							case 2:
								lgt.kind = "spot";
								break;
							case 4:
								lgt.kind = "area";
								break;
							default:
								lgt.kind = "point";
								break;
						}
					}
				}
				if ( blk.oldPtr != 0u ) {
					ptrToBlockName[blk.oldPtr] = lgt.name;
				}
				pkg.lights.push_back( std::move( lgt ) );
			} else if ( codeStr == "AR" ) {
				pkg.skeleton.name = readBlendStructIdName( schema, st, bytes, "AR" );
				if ( pkg.skeleton.name.empty() ) {
					pkg.skeleton.name = "blend_armature";
				}
				const uint64_t firstBonePtr = readBlendListBaseFirst( schema, st, bytes, "bonebase" );
				if ( firstBonePtr != 0u ) {
					std::unordered_set<uint64_t> visitedBones;
					extractBlendBonesRecursive( schema, blendBytes, blocks, ptrToBlock, firstBonePtr, -1,
												visitedBones, pkg.skeleton.joints );
					if ( !pkg.skeleton.joints.empty() ) {
						pkg.hasSkeleton = true;
					}
				}
				if ( blk.oldPtr != 0u ) {
					ptrToBlockName[blk.oldPtr] = pkg.skeleton.name;
				}
			}
		}

		// Pass 2D: Decode Objects (OB) linking transforms to datablocks.
		for ( size_t bi = 0u; bi < blocks.size(); ++bi ) {
			const auto& blk = blocks[bi];
			if ( cleanBlendCode( blk.code ) != "OB" || blk.sdnaNr >= schema.structs.size() ) {
				continue;
			}
			const auto& st = schema.structs[blk.sdnaNr];
			const std::span<const uint8_t> bytes = blendBytes.subspan( blk.dataOffset, blk.size );
			BridgeSceneObject obj{};
			obj.name = readBlendStructIdName( schema, st, bytes, "OB" );
			if ( obj.name.empty() ) {
				obj.name = "blend_obj_" + std::to_string( pkg.objects.size() );
			}
			if ( const auto* f = findSdnaField( st, "type" ) ) {
				int64_t t = 0;
				if ( readSdnaInt( bytes, *f, littleEndian, t ) ) {
					switch ( t ) {
						case 1:
							obj.kind = "MESH";
							break;
						case 10:
							obj.kind = "LIGHT";
							break;
						case 11:
							obj.kind = "CAMERA";
							break;
						case 25:
							obj.kind = "ARMATURE";
							break;
						case 4:
						case 28:
							obj.kind = "CURVES";
							break;
						default:
							obj.kind = "EMPTY";
							break;
					}
				}
			}
			float loc[3]{ 0.f, 0.f, 0.f };
			if ( const auto* f = findSdnaField( st, "loc" ) ) {
				if ( readSdnaFloats( bytes, *f, littleEndian, loc, 3u ) ) {
					obj.location = BridgeVec3{ loc[0] * 100.f, loc[1] * 100.f, loc[2] * 100.f };
				}
			}
			float scl[3]{ 1.f, 1.f, 1.f };
			if ( const auto* f = findSdnaField( st, "scale" ) ) {
				if ( readSdnaFloats( bytes, *f, littleEndian, scl, 3u ) ) {
					obj.scale = BridgeVec3{ scl[0], scl[1], scl[2] };
				}
			}
			uint64_t dataPtr = 0u;
			if ( const auto* f = findSdnaField( st, "data" ) ) {
				(void)readSdnaPtr( bytes, *f, ptrSize, littleEndian, dataPtr );
			}
			if ( dataPtr != 0u ) {
				if ( auto itName = ptrToBlockName.find( dataPtr ); itName != ptrToBlockName.end() ) {
					obj.dataName = itName->second;
				}
			}
			pkg.objects.push_back( std::move( obj ) );
		}

		if ( pkg.materials.empty() && !pkg.meshes.empty() ) {
			BridgeShaderGraph defMat{};
			defMat.name = "default_material";
			defMat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":default_material" );
			pkg.materials.push_back( std::move( defMat ) );
		}

		// Final strict recursive OSL audit across ALL materials & node trees.
		const auto sceneAudit = auditOslScene( pkg );
		res.oslAudit.nodesScanned += sceneAudit.nodesScanned;
		for ( const auto& f : sceneAudit.findings ) {
			res.oslAudit.addFinding( f );
		}
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected .blend file (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	[[nodiscard]] BridgeImportResult importBlendFile( const std::filesystem::path& filePath ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::BlenderBlend;
		std::vector<uint8_t> bytes;
		if ( !detail::readBinaryFileBounded( filePath, cfg_.maxPayloadBytes(), bytes, res.errorCode,
											 res.errorMessage ) ) {
			return res;
		}
		return importBlendBinary( bytes, filePath.string() );
	}

	// ------------------------------------------------------------------------
	// 3. Native Headless Maya `.ma` (ASCII) Importer
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importMayaAscii( std::string_view maText,
													  std::string_view sourceLabel = "<memory.ma>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::MayaAscii;
		if ( maText.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "Maya ASCII (.ma) payload exceeds max_payload_mib limit";
			return res;
		}

		const auto stmts = tokenizeMayaAsciiStatements( maText );
		if ( stmts.empty() ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Maya ASCII (.ma) input contains no MEL statements";
			return res;
		}

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::MayaAscii;
		pkg.sourceDcc = "maya";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "maya_scene" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		bool sourceYUp = true;
		float unitScaleToCm = 1.f;

		struct MayaRawNode {
			std::string type{};
			std::string name{};
			std::string parent{};
			std::vector<BridgeVec3> vertices{};
			std::vector<std::pair<int32_t, int32_t>> edges{};
			std::vector<std::vector<int32_t>> faceEdgeLoops{};
			std::vector<uint32_t> explicitIndices{};
			BridgeVec3 translate{};
			BridgeVec3 scale{ 1.f, 1.f, 1.f };
			std::array<float, 4> baseColor{ 0.8f, 0.8f, 0.8f, 1.f };
			float roughness = 0.5f;
			float metallic = 0.f;
			float focalLengthMm = 35.f;
			float sensorWidthMm = 36.f;
			float nearClip = 1.f;
			float farClip = 100000.f;
			bool orthographic = false;
			float intensity = 1.f;
			float coneAngleDeg = 45.f;
			std::vector<std::pair<std::string, std::string>> stringAttrs{};
		};

		std::vector<MayaRawNode> nodes;
		std::unordered_map<std::string, size_t> nodeByName;
		std::vector<std::pair<std::string, std::string>> connections;
		size_t activeNodeIdx = std::numeric_limits<size_t>::max();

		for ( const auto& stmt : stmts ) {
			if ( stmt.empty() ) {
				continue;
			}
			const std::string& cmd = stmt[0];

			if ( cmd == "currentUnit" ) {
				for ( size_t k = 1u; k + 1u < stmt.size(); ++k ) {
					if ( stmt[k] == "-l" || stmt[k] == "-linear" ) {
						unitScaleToCm = detail::mayaLinearUnitToCm( stmt[k + 1u] );
						++k;
					}
				}
			} else if ( cmd == "upAxis" ) {
				for ( size_t k = 1u; k + 1u < stmt.size(); ++k ) {
					if ( stmt[k] == "-ax" || stmt[k] == "-axis" ) {
						sourceYUp = ( detail::toLowerAscii( stmt[k + 1u] ) != "z" );
						++k;
					}
				}
			} else if ( cmd == "select" ) {
				for ( size_t k = 1u; k < stmt.size(); ++k ) {
					if ( stmt[k].starts_with( "-" ) ) {
						continue;
					}
					if ( auto it = nodeByName.find( stmt[k] ); it != nodeByName.end() ) {
						activeNodeIdx = it->second;
					}
				}
			} else if ( cmd == "createNode" ) {
				if ( nodes.size() >= cfg_.headlessMaxMayaNodes ) {
					res.errorCode = BridgeErrorCode::PayloadTooLarge;
					res.errorMessage = "Maya ASCII node count exceeds headless_max_maya_nodes";
					return res;
				}
				MayaRawNode nd{};
				for ( size_t k = 1u; k < stmt.size(); ++k ) {
					const std::string& tok = stmt[k];
					if ( tok == "-s" || tok == "-shared" || tok == "-ss" || tok == "-skipSelect" ||
						 tok == "-r" || tok == "-rename" ) {
						continue;
					}
					if ( ( tok == "-n" || tok == "-name" ) && k + 1u < stmt.size() ) {
						nd.name = stmt[++k];
						continue;
					}
					if ( ( tok == "-p" || tok == "-parent" ) && k + 1u < stmt.size() ) {
						nd.parent = stmt[++k];
						continue;
					}
					if ( ( tok == "-u" || tok == "-uid" ) && k + 1u < stmt.size() ) {
						++k;
						continue;
					}
					if ( tok.starts_with( "-" ) ) {
						continue;
					}
					if ( nd.type.empty() ) {
						nd.type = tok;
					}
				}
				if ( nd.type.empty() ) {
					continue;
				}
				if ( nd.name.empty() ) {
					nd.name = nd.type + "_" + std::to_string( nodes.size() );
				}

				// Immediate OSL audit on created Maya node type!
				if ( auto tok = detail::matchForbiddenOslTypeOrToken( nd.type, true ) ) {
					res.oslAudit.addFinding( BridgeOslFinding{
						nd.name,
						nd.name,
						nd.type,
						nd.parent,
						*tok,
						"Maya ASCII createNode forbidden OSL type '" + nd.type + "'",
					} );
				}

				activeNodeIdx = nodes.size();
				nodeByName[nd.name] = activeNodeIdx;
				nodes.push_back( std::move( nd ) );
			} else if ( cmd == "connectAttr" && stmt.size() >= 3u ) {
				std::vector<std::string> args;
				for ( size_t k = 1u; k < stmt.size(); ++k ) {
					if ( stmt[k].starts_with( "-" ) ) {
						continue;
					}
					args.push_back( stmt[k] );
				}
				if ( args.size() >= 2u ) {
					connections.emplace_back( args[0], args[1] );
				}
			} else if ( cmd == "setAttr" && activeNodeIdx < nodes.size() ) {
				auto& nd = nodes[activeNodeIdx];
				std::string attrName{};
				std::string attrType{};
				std::vector<std::string> values;
				for ( size_t k = 1u; k < stmt.size(); ++k ) {
					const std::string& tok = stmt[k];
					if ( ( tok == "-type" || tok == "-typ" ) && k + 1u < stmt.size() ) {
						attrType = stmt[++k];
						continue;
					}
					if ( ( tok == "-s" || tok == "-size" || tok == "-ch" || tok == "-capacityHint" ) &&
						 k + 1u < stmt.size() ) {
						++k;
						continue;
					}
					if ( tok == "-k" || tok == "-keyable" || tok == "-cb" || tok == "-channelBox" ||
						 tok == "-l" || tok == "-lock" || tok == "-av" || tok == "-alteredValue" ) {
						if ( k + 1u < stmt.size() && ( stmt[k + 1u] == "on" || stmt[k + 1u] == "off" ||
													   stmt[k + 1u] == "yes" || stmt[k + 1u] == "no" ) ) {
							++k;
						}
						continue;
					}
					if ( attrName.empty() && tok.starts_with( "." ) ) {
						attrName = tok;
						continue;
					}
					if ( !attrName.empty() ) {
						values.push_back( tok );
					}
				}

				const std::string baseAttr = [&]() -> std::string {
					std::string a = attrName;
					if ( !a.empty() && a[0] == '.' ) {
						a.erase( a.begin() );
					}
					const size_t br = a.find( '[' );
					if ( br != std::string::npos ) {
						a.resize( br );
					}
					return a;
				}();

				// Check any string attribute values for embedded OSL paths/bytecode!
				for ( const auto& valStr : values ) {
					if ( auto tok = detail::matchForbiddenOslTypeOrToken( valStr, false ) ) {
						res.oslAudit.addFinding( BridgeOslFinding{
							nd.name,
							nd.name + "." + baseAttr,
							nd.type,
							nd.parent,
							*tok,
							"Maya ASCII setAttr '." + baseAttr + "' references forbidden OSL token '" + *tok +
								"'",
						} );
					}
				}
				if ( attrType == "string" && !values.empty() ) {
					nd.stringAttrs.emplace_back( baseAttr, values[0] );
				}

				if ( baseAttr == "vt" ) {
					for ( size_t k = 0u; k + 2u < values.size(); k += 3u ) {
						float x = 0.f, y = 0.f, z = 0.f;
						if ( detail::parseFiniteFloat( values[k], x ) &&
							 detail::parseFiniteFloat( values[k + 1u], y ) &&
							 detail::parseFiniteFloat( values[k + 2u], z ) ) {
							nd.vertices.push_back( BridgeVec3{ x, y, z } );
						}
					}
				} else if ( baseAttr == "ed" ) {
					for ( size_t k = 0u; k + 2u < values.size(); k += 3u ) {
						int64_t a = 0, b = 0;
						if ( detail::parseInt64Strict( values[k], a ) &&
							 detail::parseInt64Strict( values[k + 1u], b ) ) {
							nd.edges.emplace_back( static_cast<int32_t>( a ), static_cast<int32_t>( b ) );
						}
					}
				} else if ( baseAttr == "fc" && attrType == "polyFaces" ) {
					for ( size_t k = 0u; k < values.size(); ) {
						if ( values[k] == "f" && k + 1u < values.size() ) {
							int64_t cnt = 0;
							if ( detail::parseInt64Strict( values[k + 1u], cnt ) && cnt >= 3 &&
								 k + 2u + static_cast<size_t>( cnt ) <= values.size() ) {
								std::vector<int32_t> loop;
								loop.reserve( static_cast<size_t>( cnt ) );
								for ( int64_t e = 0; e < cnt; ++e ) {
									int64_t eIdx = 0;
									if ( detail::parseInt64Strict( values[k + 2u + static_cast<size_t>( e )],
																   eIdx ) ) {
										loop.push_back( static_cast<int32_t>( eIdx ) );
									}
								}
								nd.faceEdgeLoops.push_back( std::move( loop ) );
								k += 2u + static_cast<size_t>( cnt );
								continue;
							}
						}
						++k;
					}
				} else if ( baseAttr == "t" && values.size() >= 3u ) {
					(void)detail::parseFiniteFloat( values[0], nd.translate.x );
					(void)detail::parseFiniteFloat( values[1], nd.translate.y );
					(void)detail::parseFiniteFloat( values[2], nd.translate.z );
				} else if ( baseAttr == "s" && values.size() >= 3u ) {
					(void)detail::parseFiniteFloat( values[0], nd.scale.x );
					(void)detail::parseFiniteFloat( values[1], nd.scale.y );
					(void)detail::parseFiniteFloat( values[2], nd.scale.z );
				} else if ( ( baseAttr == "baseColor" || baseAttr == "color" || baseAttr == "cl" ) &&
							values.size() >= 3u ) {
					(void)detail::parseFiniteFloat( values[0], nd.baseColor[0] );
					(void)detail::parseFiniteFloat( values[1], nd.baseColor[1] );
					(void)detail::parseFiniteFloat( values[2], nd.baseColor[2] );
					nd.baseColor[3] = 1.f;
				} else if ( ( baseAttr == "specularRoughness" || baseAttr == "roughness" ) && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.roughness );
				} else if ( ( baseAttr == "metalness" || baseAttr == "metallic" ) && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.metallic );
				} else if ( baseAttr == "fl" && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.focalLengthMm );
				} else if ( baseAttr == "hfa" && !values.empty() ) {
					float inches = 1.41732f;
					if ( detail::parseFiniteFloat( values[0], inches ) ) {
						nd.sensorWidthMm = inches * 25.4f;
					}
				} else if ( baseAttr == "ncp" && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.nearClip );
				} else if ( baseAttr == "fcp" && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.farClip );
				} else if ( baseAttr == "o" && !values.empty() ) {
					nd.orthographic = ( values[0] == "yes" || values[0] == "1" || values[0] == "true" );
				} else if ( ( baseAttr == "in" || baseAttr == "intensity" ) && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.intensity );
				} else if ( ( baseAttr == "ca" || baseAttr == "coneAngle" ) && !values.empty() ) {
					(void)detail::parseFiniteFloat( values[0], nd.coneAngleDeg );
				}
			}
		}

		res.parsedBlockCount = static_cast<uint32_t>( nodes.size() );

		// Build canonical materials, meshes, cameras, lights, skeleton & objects.
		std::unordered_map<std::string, int32_t> jointNameToIdx;
		for ( const auto& nd : nodes ) {
			const std::string tLower = detail::toLowerAscii( nd.type );
			if ( tLower == "standardsurface" || tLower == "aistandardsurface" || tLower == "lambert" ||
				 tLower == "blinn" || tLower == "phong" || tLower == "openpbrsurface" ||
				 tLower == "shadingengine" || tLower == "dagcontainer" || tLower == "container" ) {
				BridgeShaderGraph mat{};
				mat.name = nd.name;
				mat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + mat.name );
				mat.baseColor = nd.baseColor;
				mat.roughness = nd.roughness;
				mat.metallic = nd.metallic;
				BridgeMaterialNode mnode{};
				mnode.name = nd.name;
				mnode.type = nd.type;
				mnode.groupPath = nd.parent;
				mnode.stringParams = nd.stringAttrs;
				mat.nodes.push_back( std::move( mnode ) );
				pkg.materials.push_back( std::move( mat ) );
			} else if ( tLower == "mesh" ) {
				BridgeMesh mesh{};
				mesh.name = nd.name;
				mesh.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + mesh.name );
				mesh.closed = true;

				BridgeVec3 parentOffset{};
				if ( !nd.parent.empty() ) {
					if ( auto itP = nodeByName.find( nd.parent ); itP != nodeByName.end() ) {
						parentOffset = nodes[itP->second].translate;
					}
				}
				mesh.positions.reserve( nd.vertices.size() );
				for ( const auto& v : nd.vertices ) {
					const BridgeVec3 worldMaya{ v.x + parentOffset.x, v.y + parentOffset.y,
												v.z + parentOffset.z };
					mesh.positions.push_back(
						detail::convertUpAxisPoint( worldMaya, sourceYUp, unitScaleToCm ) );
				}

				// Reconstruct face vertex loops from Maya .ed + .fc polyFaces edge indices.
				for ( const auto& edgeLoop : nd.faceEdgeLoops ) {
					std::vector<uint32_t> polyVerts;
					polyVerts.reserve( edgeLoop.size() );
					for ( int32_t signedEdge : edgeLoop ) {
						const bool reversed = ( signedEdge < 0 );
						const int32_t edgeIdx = reversed ? ( -signedEdge - 1 ) : signedEdge;
						if ( edgeIdx < 0 || static_cast<size_t>( edgeIdx ) >= nd.edges.size() ) {
							continue;
						}
						const auto [va, vb] = nd.edges[static_cast<size_t>( edgeIdx )];
						const int32_t startV = reversed ? vb : va;
						if ( startV >= 0 && static_cast<size_t>( startV ) < mesh.positions.size() ) {
							polyVerts.push_back( static_cast<uint32_t>( startV ) );
						}
					}
					for ( size_t k = 1u; k + 1u < polyVerts.size(); ++k ) {
						mesh.indices.push_back( polyVerts[0] );
						mesh.indices.push_back( polyVerts[k] );
						mesh.indices.push_back( polyVerts[k + 1u] );
					}
				}

				if ( !mesh.positions.empty() ) {
					detail::populateMissingMeshAttributes( mesh );
				}
				pkg.meshes.push_back( std::move( mesh ) );
			} else if ( tLower == "camera" ) {
				BridgeCamera cam{};
				cam.name = nd.name;
				cam.position = detail::convertUpAxisPoint( nd.translate, sourceYUp, unitScaleToCm );
				cam.focalLengthMm = nd.focalLengthMm;
				cam.sensorWidthMm = nd.sensorWidthMm;
				cam.nearClipCm = nd.nearClip * unitScaleToCm;
				cam.farClipCm = nd.farClip * unitScaleToCm;
				cam.orthographic = nd.orthographic;
				pkg.cameras.push_back( std::move( cam ) );
			} else if ( tLower == "pointlight" || tLower == "directionallight" || tLower == "spotlight" ||
						tLower == "arealight" ) {
				BridgeLight lgt{};
				lgt.name = nd.name;
				if ( tLower == "directionallight" ) {
					lgt.kind = "directional";
				} else if ( tLower == "spotlight" ) {
					lgt.kind = "spot";
				} else if ( tLower == "arealight" ) {
					lgt.kind = "area";
				} else {
					lgt.kind = "point";
				}
				lgt.position = detail::convertUpAxisPoint( nd.translate, sourceYUp, unitScaleToCm );
				lgt.color = { nd.baseColor[0], nd.baseColor[1], nd.baseColor[2] };
				lgt.intensity = nd.intensity;
				lgt.spotConeRad = nd.coneAngleDeg * ( 3.14159265f / 180.f );
				pkg.lights.push_back( std::move( lgt ) );
			} else if ( tLower == "joint" ) {
				BridgeJoint j{};
				j.name = nd.name;
				j.parent = -1;
				if ( !nd.parent.empty() ) {
					if ( auto itP = jointNameToIdx.find( nd.parent ); itP != jointNameToIdx.end() ) {
						j.parent = itP->second;
					}
				}
				j.jointKind = ( j.parent < 0 ) ? "free" : "ball_and_socket";
				j.bindPos = detail::convertUpAxisPoint( nd.translate, sourceYUp, unitScaleToCm );
				j.bindScale =
					sourceYUp ? BridgeVec3{ nd.scale.x, nd.scale.z, nd.scale.y } : nd.scale;
				jointNameToIdx[j.name] = static_cast<int32_t>( pkg.skeleton.joints.size() );
				pkg.skeleton.joints.push_back( std::move( j ) );
				pkg.hasSkeleton = true;
			} else if ( tLower == "transform" ) {
				BridgeSceneObject obj{};
				obj.name = nd.name;
				obj.kind = "TRANSFORM";
				obj.location = detail::convertUpAxisPoint( nd.translate, sourceYUp, unitScaleToCm );
				obj.scale = sourceYUp ? BridgeVec3{ nd.scale.x, nd.scale.z, nd.scale.y } : nd.scale;
				pkg.objects.push_back( std::move( obj ) );
			}
		}

		// Attach MEL connectAttr links into first material graph for provenance.
		if ( !connections.empty() && !pkg.materials.empty() ) {
			for ( const auto& [srcPlug, dstPlug] : connections ) {
				const size_t sDot = srcPlug.find( '.' );
				const size_t dDot = dstPlug.find( '.' );
				BridgeMaterialLink lnk{};
				lnk.fromNode = ( sDot == std::string::npos ) ? srcPlug : srcPlug.substr( 0u, sDot );
				lnk.fromSocket = ( sDot == std::string::npos ) ? "" : srcPlug.substr( sDot + 1u );
				lnk.toNode = ( dDot == std::string::npos ) ? dstPlug : dstPlug.substr( 0u, dDot );
				lnk.toSocket = ( dDot == std::string::npos ) ? "" : dstPlug.substr( dDot + 1u );
				pkg.materials[0].links.push_back( std::move( lnk ) );
			}
		}

		if ( pkg.materials.empty() && !pkg.meshes.empty() ) {
			BridgeShaderGraph defMat{};
			defMat.name = "default_material";
			defMat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":default_material" );
			pkg.materials.push_back( std::move( defMat ) );
		}

		const auto sceneAudit = auditOslScene( pkg );
		res.oslAudit.nodesScanned += sceneAudit.nodesScanned;
		for ( const auto& f : sceneAudit.findings ) {
			res.oslAudit.addFinding( f );
		}
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected Maya ASCII (.ma) (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 4. Native Headless Maya `.mb` (IFF Binary FOR4/FOR8) Importer
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importMayaBinary( std::span<const uint8_t> mbBytes,
													   std::string_view sourceLabel = "<memory.mb>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::MayaBinary;
		if ( mbBytes.size() < 12u ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Maya binary (.mb) buffer smaller than IFF FORM header";
			return res;
		}
		if ( mbBytes.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "Maya binary (.mb) payload exceeds max_payload_mib limit";
			return res;
		}
		const std::string_view topTag( reinterpret_cast<const char*>( mbBytes.data() ), 4u );
		if ( topTag != "FOR4" && topTag != "FOR8" ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Maya binary (.mb) missing top-level FOR4/FOR8 IFF magic";
			return res;
		}

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::MayaBinary;
		pkg.sourceDcc = "maya";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "maya_binary_scene" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		MayaBinaryContext ctx{};
		ctx.maxNodes = cfg_.headlessMaxMayaNodes;
		ctx.pkg = &pkg;
		ctx.osl = &res.oslAudit;
		parseMayaBinaryContainer( mbBytes, "", 0u, ctx );
		res.parsedBlockCount = ctx.chunkCount;

		for ( auto& mesh : pkg.meshes ) {
			if ( !mesh.positions.empty() ) {
				detail::populateMissingMeshAttributes( mesh );
			}
		}
		if ( pkg.materials.empty() && !pkg.meshes.empty() ) {
			BridgeShaderGraph defMat{};
			defMat.name = "default_material";
			defMat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":default_material" );
			pkg.materials.push_back( std::move( defMat ) );
		}

		const auto sceneAudit = auditOslScene( pkg );
		res.oslAudit.nodesScanned += sceneAudit.nodesScanned;
		for ( const auto& f : sceneAudit.findings ) {
			res.oslAudit.addFinding( f );
		}
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected Maya binary (.mb) (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 5. Native Headless OpenUSD `.usda` Importer (with UsdShade OSL Ban)
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importUsdShadeUsda( std::string_view usdaText,
														 std::string_view sourceLabel = "<memory.usda>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::UsdShadeUsda;
		if ( usdaText.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "USDA payload exceeds max_payload_mib limit";
			return res;
		}
		if ( usdaText.find( "#usda" ) == std::string_view::npos &&
			 usdaText.find( "def " ) == std::string_view::npos ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Input is not a valid OpenUSD ASCII (.usda) document";
			return res;
		}

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::UsdShadeUsda;
		pkg.sourceDcc = "openusd";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "usda_scene" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		bool sourceYUp = true;
		float unitScaleToCm = 1.f; // USD default metersPerUnit = 0.01 (1 cm)

		auto extractQuoted = []( std::string_view line, char delim ) -> std::string {
			const size_t a = line.find( delim );
			if ( a == std::string_view::npos ) {
				return {};
			}
			const size_t b = line.find( delim, a + 1u );
			if ( b == std::string_view::npos ) {
				return {};
			}
			return std::string( line.substr( a + 1u, b - a - 1u ) );
		};

		auto extractFloatsInRange = []( std::string_view text ) -> std::vector<float> {
			std::vector<float> vals;
			size_t i = 0u;
			while ( i < text.size() ) {
				const char ch = text[i];
				if ( ch == '-' || ch == '+' || ch == '.' || std::isdigit( static_cast<unsigned char>( ch ) ) ) {
					const size_t start = i;
					++i;
					while ( i < text.size() ) {
						const char c = text[i];
						if ( std::isdigit( static_cast<unsigned char>( c ) ) || c == '.' || c == 'e' ||
							 c == 'E' || c == '+' || c == '-' ) {
							++i;
						} else {
							break;
						}
					}
					float f = 0.f;
					if ( detail::parseFiniteFloat( text.substr( start, i - start ), f ) ) {
						vals.push_back( f );
					}
				} else {
					++i;
				}
			}
			return vals;
		};

		auto extractIntsInRange = []( std::string_view text ) -> std::vector<int32_t> {
			std::vector<int32_t> vals;
			size_t i = 0u;
			while ( i < text.size() ) {
				if ( text[i] == '-' || std::isdigit( static_cast<unsigned char>( text[i] ) ) ) {
					const size_t start = i;
					++i;
					while ( i < text.size() && std::isdigit( static_cast<unsigned char>( text[i] ) ) ) {
						++i;
					}
					int64_t v = 0;
					if ( detail::parseInt64Strict( text.substr( start, i - start ), v ) ) {
						vals.push_back( static_cast<int32_t>( v ) );
					}
				} else {
					++i;
				}
			}
			return vals;
		};

		std::istringstream iss{ std::string( usdaText ) };
		std::string line;
		std::vector<std::pair<std::string, std::string>> scopeStack; // (kind, name)
		std::vector<int32_t> pendingFaceCounts;
		std::vector<int32_t> pendingFaceIndices;
		bool inMesh = false;
		bool inMaterial = false;
		bool inShader = false;
		bool inCamera = false;
		bool inLight = false;

		auto flushPendingMeshFaces = [&]() {
			if ( pkg.meshes.empty() || pendingFaceCounts.empty() || pendingFaceIndices.empty() ) {
				pendingFaceCounts.clear();
				pendingFaceIndices.clear();
				return;
			}
			auto& m = pkg.meshes.back();
			size_t idxCur = 0u;
			for ( int32_t fc : pendingFaceCounts ) {
				if ( fc < 3 || idxCur + static_cast<size_t>( fc ) > pendingFaceIndices.size() ) {
					break;
				}
				for ( int32_t k = 1; k + 1 < fc; ++k ) {
					const int32_t i0 = pendingFaceIndices[idxCur];
					const int32_t i1 = pendingFaceIndices[idxCur + static_cast<size_t>( k )];
					const int32_t i2 = pendingFaceIndices[idxCur + static_cast<size_t>( k + 1 )];
					if ( i0 >= 0 && i1 >= 0 && i2 >= 0 ) {
						m.indices.push_back( static_cast<uint32_t>( i0 ) );
						m.indices.push_back( static_cast<uint32_t>( i1 ) );
						m.indices.push_back( static_cast<uint32_t>( i2 ) );
					}
				}
				idxCur += static_cast<size_t>( fc );
			}
			pendingFaceCounts.clear();
			pendingFaceIndices.clear();
		};

		while ( std::getline( iss, line ) ) {
			const std::string_view trimmed = detail::trimAscii( line );
			if ( trimmed.empty() || trimmed[0] == '#' ) {
				continue;
			}
			if ( trimmed.find( "upAxis" ) != std::string_view::npos &&
				 trimmed.find( '=' ) != std::string_view::npos ) {
				const std::string ax = detail::toLowerAscii( extractQuoted( trimmed, '"' ) );
				if ( !ax.empty() ) {
					sourceYUp = ( ax != "z" );
				}
			} else if ( trimmed.find( "metersPerUnit" ) != std::string_view::npos &&
						trimmed.find( '=' ) != std::string_view::npos ) {
				const auto eq = trimmed.find( '=' );
				float mpu = 0.01f;
				if ( detail::parseFiniteFloat( trimmed.substr( eq + 1u ), mpu ) && mpu > 0.f ) {
					unitScaleToCm = mpu * 100.f;
				}
			} else if ( trimmed.starts_with( "def " ) ) {
				flushPendingMeshFaces();
				std::istringstream hdr{ std::string( trimmed ) };
				std::string defKw, primType;
				hdr >> defKw >> primType;
				const std::string primName = extractQuoted( trimmed, '"' );
				scopeStack.emplace_back( primType, primName );
				++res.parsedBlockCount;

				inMesh = ( primType == "Mesh" );
				inMaterial = ( primType == "Material" );
				inShader = ( primType == "Shader" );
				inCamera = ( primType == "Camera" );
				inLight = ( primType.find( "Light" ) != std::string::npos );

				if ( inMesh ) {
					BridgeMesh m{};
					m.name = primName.empty() ? ( "usd_mesh_" + std::to_string( pkg.meshes.size() ) ) : primName;
					m.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + m.name );
					m.closed = true;
					pkg.meshes.push_back( std::move( m ) );
				} else if ( inMaterial ) {
					BridgeShaderGraph g{};
					g.name = primName.empty() ? ( "usd_mat_" + std::to_string( pkg.materials.size() ) )
											  : primName;
					g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + g.name );
					pkg.materials.push_back( std::move( g ) );
				} else if ( inShader ) {
					if ( pkg.materials.empty() ) {
						BridgeShaderGraph g{};
						g.name = "usd_default_material";
						g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + g.name );
						pkg.materials.push_back( std::move( g ) );
					}
					std::string gpath;
					for ( size_t s = 0u; s + 1u < scopeStack.size(); ++s ) {
						if ( !gpath.empty() ) {
							gpath.push_back( '/' );
						}
						gpath += scopeStack[s].second;
					}
					pkg.materials.back().nodes.push_back(
						BridgeMaterialNode{ primName, "", std::move( gpath ), "", {}, {} } );
				} else if ( inCamera ) {
					BridgeCamera c{};
					c.name = primName.empty() ? "usd_camera" : primName;
					pkg.cameras.push_back( std::move( c ) );
				} else if ( inLight ) {
					BridgeLight l{};
					l.name = primName.empty() ? "usd_light" : primName;
					l.kind = ( primType == "DistantLight" ) ? "directional"
															: ( ( primType == "RectLight" ) ? "area" : "point" );
					pkg.lights.push_back( std::move( l ) );
				}
			} else if ( trimmed == "}" ) {
				flushPendingMeshFaces();
				if ( !scopeStack.empty() ) {
					scopeStack.pop_back();
				}
				inMesh = ( !scopeStack.empty() && scopeStack.back().first == "Mesh" );
				inMaterial = ( !scopeStack.empty() && scopeStack.back().first == "Material" );
				inShader = ( !scopeStack.empty() && scopeStack.back().first == "Shader" );
				inCamera = ( !scopeStack.empty() && scopeStack.back().first == "Camera" );
				inLight = ( !scopeStack.empty() && scopeStack.back().first.find( "Light" ) != std::string::npos );
			} else if ( inMesh && !pkg.meshes.empty() ) {
				auto& m = pkg.meshes.back();
				const size_t eq = trimmed.find( '=' );
				if ( eq != std::string_view::npos ) {
					const std::string_view lhs = trimmed.substr( 0u, eq );
					const std::string_view rhs = trimmed.substr( eq + 1u );
					if ( lhs.find( "points" ) != std::string_view::npos ) {
						const auto vals = extractFloatsInRange( rhs );
						for ( size_t k = 0u; k + 2u < vals.size(); k += 3u ) {
							m.positions.push_back( detail::convertUpAxisPoint(
								BridgeVec3{ vals[k], vals[k + 1u], vals[k + 2u] }, sourceYUp, unitScaleToCm ) );
						}
					} else if ( lhs.find( "normals" ) != std::string_view::npos ) {
						const auto vals = extractFloatsInRange( rhs );
						for ( size_t k = 0u; k + 2u < vals.size(); k += 3u ) {
							m.normals.push_back( detail::convertUpAxisDirection(
								BridgeVec3{ vals[k], vals[k + 1u], vals[k + 2u] }, sourceYUp ) );
						}
					} else if ( lhs.find( "faceVertexCounts" ) != std::string_view::npos ) {
						pendingFaceCounts = extractIntsInRange( rhs );
					} else if ( lhs.find( "faceVertexIndices" ) != std::string_view::npos ) {
						pendingFaceIndices = extractIntsInRange( rhs );
					}
				}
			} else if ( inShader && !pkg.materials.empty() && !pkg.materials.back().nodes.empty() ) {
				auto& mat = pkg.materials.back();
				auto& sh = mat.nodes.back();
				const size_t eq = trimmed.find( '=' );
				if ( eq != std::string_view::npos ) {
					const std::string_view lhs = trimmed.substr( 0u, eq );
					const std::string_view rhs = trimmed.substr( eq + 1u );
					if ( lhs.find( "info:id" ) != std::string_view::npos ) {
						sh.type = extractQuoted( rhs, '"' );
					} else if ( lhs.find( "info:sourceAsset" ) != std::string_view::npos ) {
						sh.shaderAssetPath = extractQuoted( rhs, '@' );
						if ( sh.shaderAssetPath.empty() ) {
							sh.shaderAssetPath = extractQuoted( rhs, '"' );
						}
					} else if ( lhs.find( "inputs:diffuseColor" ) != std::string_view::npos ) {
						const auto vals = extractFloatsInRange( rhs );
						if ( vals.size() >= 3u ) {
							mat.baseColor = { vals[0], vals[1], vals[2], 1.f };
						}
					} else if ( lhs.find( "inputs:roughness" ) != std::string_view::npos ) {
						const auto vals = extractFloatsInRange( rhs );
						if ( !vals.empty() ) {
							mat.roughness = vals[0];
						}
					} else if ( lhs.find( "inputs:metallic" ) != std::string_view::npos ) {
						const auto vals = extractFloatsInRange( rhs );
						if ( !vals.empty() ) {
							mat.metallic = vals[0];
						}
					} else {
						const std::string qAsset = extractQuoted( rhs, '@' );
						if ( !qAsset.empty() ) {
							sh.stringParams.emplace_back( std::string( detail::trimAscii( lhs ) ), qAsset );
						}
						const std::string qStr = extractQuoted( rhs, '"' );
						if ( !qStr.empty() ) {
							sh.stringParams.emplace_back( std::string( detail::trimAscii( lhs ) ), qStr );
						}
					}
				}
			} else if ( inCamera && !pkg.cameras.empty() ) {
				const size_t eq = trimmed.find( '=' );
				if ( eq != std::string_view::npos && trimmed.find( "focalLength" ) != std::string_view::npos ) {
					const auto vals = extractFloatsInRange( trimmed.substr( eq + 1u ) );
					if ( !vals.empty() ) {
						pkg.cameras.back().focalLengthMm = vals[0];
					}
				}
			} else if ( inLight && !pkg.lights.empty() ) {
				const size_t eq = trimmed.find( '=' );
				if ( eq != std::string_view::npos && trimmed.find( "intensity" ) != std::string_view::npos ) {
					const auto vals = extractFloatsInRange( trimmed.substr( eq + 1u ) );
					if ( !vals.empty() ) {
						pkg.lights.back().intensity = vals[0];
					}
				}
			}
		}
		flushPendingMeshFaces();

		for ( auto& mesh : pkg.meshes ) {
			if ( !mesh.positions.empty() ) {
				detail::populateMissingMeshAttributes( mesh );
			}
		}
		if ( pkg.materials.empty() && !pkg.meshes.empty() ) {
			BridgeShaderGraph defMat{};
			defMat.name = "default_material";
			defMat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":default_material" );
			pkg.materials.push_back( std::move( defMat ) );
		}

		res.oslAudit = auditOslScene( pkg );
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected OpenUSD (.usda) (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 6. Native Headless MaterialX `.mtlx` XML Importer (with genosl / OSL Ban)
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importMaterialX( std::string_view mtlxXml,
													  std::string_view sourceLabel = "<memory.mtlx>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::MaterialX;
		if ( mtlxXml.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "MaterialX payload exceeds max_payload_mib limit";
			return res;
		}
		if ( mtlxXml.find( "<materialx" ) == std::string_view::npos ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "Input is missing <materialx> root element";
			return res;
		}

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::MaterialX;
		pkg.sourceDcc = "materialx";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "materialx_look" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		auto ensureMat = [&]() -> BridgeShaderGraph& {
			if ( pkg.materials.empty() ) {
				BridgeShaderGraph g{};
				g.name = pkg.assetName;
				g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + g.name );
				pkg.materials.push_back( std::move( g ) );
			}
			return pkg.materials.back();
		};

		std::vector<std::string> groupStack;
		size_t pos = 0u;
		while ( pos < mtlxXml.size() ) {
			const size_t lt = mtlxXml.find( '<', pos );
			if ( lt == std::string_view::npos ) {
				break;
			}
			if ( mtlxXml.substr( lt, 4u ) == "<!--" ) {
				const size_t endC = mtlxXml.find( "-->", lt + 4u );
				pos = ( endC == std::string_view::npos ) ? mtlxXml.size() : ( endC + 3u );
				continue;
			}
			const size_t gt = mtlxXml.find( '>', lt + 1u );
			if ( gt == std::string_view::npos ) {
				break;
			}
			const std::string_view inner = detail::trimAscii( mtlxXml.substr( lt + 1u, gt - lt - 1u ) );
			pos = gt + 1u;
			if ( inner.empty() || inner[0] == '?' || inner[0] == '!' ) {
				continue;
			}
			if ( inner[0] == '/' ) {
				const std::string_view closeTag = detail::trimAscii( inner.substr( 1u ) );
				if ( closeTag == "nodegraph" && !groupStack.empty() ) {
					groupStack.pop_back();
				}
				continue;
			}
			const bool selfClosing = ( inner.back() == '/' );
			std::string_view body = selfClosing ? inner.substr( 0u, inner.size() - 1u ) : inner;

			size_t sp = 0u;
			while ( sp < body.size() && !std::isspace( static_cast<unsigned char>( body[sp] ) ) ) {
				++sp;
			}
			const std::string tagName( body.substr( 0u, sp ) );
			++res.parsedBlockCount;

			// Parse XML attributes key="value".
			std::vector<std::pair<std::string, std::string>> attrs;
			size_t ai = sp;
			while ( ai < body.size() ) {
				while ( ai < body.size() && std::isspace( static_cast<unsigned char>( body[ai] ) ) ) {
					++ai;
				}
				const size_t kStart = ai;
				while ( ai < body.size() && body[ai] != '=' &&
						!std::isspace( static_cast<unsigned char>( body[ai] ) ) ) {
					++ai;
				}
				const std::string key( body.substr( kStart, ai - kStart ) );
				while ( ai < body.size() && ( std::isspace( static_cast<unsigned char>( body[ai] ) ) ||
											  body[ai] == '=' ) ) {
					++ai;
				}
				if ( ai >= body.size() || ( body[ai] != '"' && body[ai] != '\'' ) ) {
					break;
				}
				const char q = body[ai++];
				const size_t vStart = ai;
				while ( ai < body.size() && body[ai] != q ) {
					++ai;
				}
				const std::string val( body.substr( vStart, ai - vStart ) );
				if ( ai < body.size() ) {
					++ai;
				}
				if ( !key.empty() ) {
					attrs.emplace_back( key, val );
				}
			}

			auto getAttr = [&]( std::string_view k ) -> std::string {
				for ( const auto& [ak, av] : attrs ) {
					if ( ak == k ) {
						return av;
					}
				}
				return {};
			};

			std::string currentGroupPath;
			for ( size_t g = 0u; g < groupStack.size(); ++g ) {
				if ( g > 0u ) {
					currentGroupPath.push_back( '/' );
				}
				currentGroupPath += groupStack[g];
			}

			if ( tagName == "surfacematerial" ) {
				BridgeShaderGraph g{};
				g.name = getAttr( "name" );
				if ( g.name.empty() ) {
					g.name = "mtlx_mat_" + std::to_string( pkg.materials.size() );
				}
				g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + g.name );
				pkg.materials.push_back( std::move( g ) );
			} else if ( tagName == "nodegraph" ) {
				if ( !selfClosing ) {
					const std::string ngName = getAttr( "name" );
					groupStack.push_back( ngName.empty() ? "nodegraph" : ngName );
				}
			} else if ( tagName == "input" ) {
				auto& mat = ensureMat();
				const std::string inName = detail::toLowerAscii( getAttr( "name" ) );
				const std::string inVal = getAttr( "value" );
				if ( !inVal.empty() ) {
					if ( inName == "base_color" || inName == "diffusecolor" ) {
						std::vector<float> rgb;
						std::istringstream cs( inVal );
						std::string part;
						while ( std::getline( cs, part, ',' ) ) {
							float f = 0.f;
							if ( detail::parseFiniteFloat( part, f ) ) {
								rgb.push_back( f );
							}
						}
						if ( rgb.size() >= 3u ) {
							mat.baseColor = { rgb[0], rgb[1], rgb[2], 1.f };
						}
					} else if ( inName == "specular_roughness" || inName == "roughness" ) {
						(void)detail::parseFiniteFloat( inVal, mat.roughness );
					} else if ( inName == "metalness" || inName == "metallic" ) {
						(void)detail::parseFiniteFloat( inVal, mat.metallic );
					}
				}
				for ( const auto& [ak, av] : attrs ) {
					if ( auto tok = detail::matchForbiddenOslTypeOrToken( av, false ) ) {
						res.oslAudit.addFinding( BridgeOslFinding{
							mat.name,
							inName,
							av,
							currentGroupPath,
							*tok,
							"MaterialX <input> attribute '" + ak + "' references forbidden OSL token '" + *tok +
								"'",
						} );
					}
				}
			} else if ( tagName != "materialx" && tagName != "output" ) {
				auto& mat = ensureMat();
				BridgeMaterialNode nd{};
				nd.name = getAttr( "name" );
				if ( nd.name.empty() ) {
					nd.name = tagName;
				}
				nd.type = tagName;
				nd.groupPath = currentGroupPath;
				nd.shaderAssetPath = getAttr( "file" );
				nd.stringParams = attrs;
				const std::string targetAttr = getAttr( "target" );
				if ( !targetAttr.empty() ) {
					nd.stringParams.emplace_back( "target", targetAttr );
				}
				mat.nodes.push_back( std::move( nd ) );
			}
		}

		const auto sceneAudit = auditOslScene( pkg );
		res.oslAudit.nodesScanned += sceneAudit.nodesScanned;
		for ( const auto& f : sceneAudit.findings ) {
			res.oslAudit.addFinding( f );
		}
		if ( !res.oslAudit.passed ) {
			res.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			res.errorMessage = "Strict recursive OSL ban rejected MaterialX (.mtlx) (" +
							   std::to_string( res.oslAudit.findings.size() ) + " finding(s))";
			return res;
		}

		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 7. Native Headless Wavefront `.obj` Importer
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importWavefrontObj( std::string_view objText,
														 std::string_view sourceLabel = "<memory.obj>" ) const {
		BridgeImportResult res{};
		res.detectedFormat = BridgeSourceFormat::WavefrontObj;
		if ( objText.size() > cfg_.maxPayloadBytes() ) {
			res.errorCode = BridgeErrorCode::PayloadTooLarge;
			res.errorMessage = "OBJ payload exceeds max_payload_mib limit";
			return res;
		}

		BridgeScenePackage pkg{};
		pkg.sourceFormat = BridgeSourceFormat::WavefrontObj;
		pkg.sourceDcc = "wavefront_obj";
		pkg.sourceFile = std::string( sourceLabel );
		pkg.maxBoneInfluences = cfg_.maxBoneInfluences;
		{
			std::filesystem::path p( sourceLabel );
			pkg.assetName = p.stem().empty() ? "obj_mesh" : p.stem().string();
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		std::vector<BridgeVec3> rawPos;
		std::vector<BridgeVec3> rawNorm;
		std::vector<BridgeVec2> rawUv;
		std::unordered_map<std::string, uint32_t> matNameToSlot;

		auto getOrCreateMat = [&]( const std::string& mname ) -> uint32_t {
			if ( auto it = matNameToSlot.find( mname ); it != matNameToSlot.end() ) {
				return it->second;
			}
			const uint32_t slot = static_cast<uint32_t>( pkg.materials.size() );
			matNameToSlot[mname] = slot;
			BridgeShaderGraph g{};
			g.name = mname;
			g.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":" + mname );
			pkg.materials.push_back( std::move( g ) );
			return slot;
		};

		BridgeMesh curMesh{};
		curMesh.name = pkg.assetName;
		curMesh.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + curMesh.name );
		curMesh.closed = true;
		std::map<std::tuple<int32_t, int32_t, int32_t>, uint32_t> cornerMap;

		auto flushMesh = [&]() {
			if ( curMesh.positions.empty() || curMesh.indices.empty() ) {
				return;
			}
			detail::populateMissingMeshAttributes( curMesh );
			pkg.meshes.push_back( std::move( curMesh ) );
			curMesh = BridgeMesh{};
			curMesh.closed = true;
			cornerMap.clear();
		};

		auto resolveObjIdx = []( int64_t idx, size_t count ) -> int32_t {
			if ( idx > 0 && static_cast<size_t>( idx ) <= count ) {
				return static_cast<int32_t>( idx - 1 );
			}
			if ( idx < 0 && static_cast<size_t>( -idx ) <= count ) {
				return static_cast<int32_t>( int64_t( count ) + idx );
			}
			return -1;
		};

		std::istringstream iss{ std::string( objText ) };
		std::string line;
		while ( std::getline( iss, line ) ) {
			const std::string_view t = detail::trimAscii( line );
			if ( t.empty() || t[0] == '#' ) {
				continue;
			}
			std::istringstream ls{ std::string( t ) };
			std::string kw;
			ls >> kw;
			if ( kw == "v" ) {
				float x = 0.f, y = 0.f, z = 0.f;
				if ( ls >> x >> y >> z ) {
					rawPos.push_back( BridgeVec3{ x, y, z } );
				}
			} else if ( kw == "vn" ) {
				float x = 0.f, y = 0.f, z = 1.f;
				if ( ls >> x >> y >> z ) {
					rawNorm.push_back( detail::normalizeVec3( BridgeVec3{ x, y, z } ) );
				}
			} else if ( kw == "vt" ) {
				float u = 0.f, v = 0.f;
				if ( ls >> u >> v ) {
					rawUv.push_back( BridgeVec2{ u, v } );
				}
			} else if ( kw == "o" || kw == "g" ) {
				std::string name;
				ls >> name;
				if ( !curMesh.indices.empty() ) {
					flushMesh();
				}
				if ( !name.empty() ) {
					curMesh.name = name;
					curMesh.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":" + name );
				}
			} else if ( kw == "usemtl" ) {
				std::string mname;
				ls >> mname;
				if ( !mname.empty() ) {
					curMesh.materialSlot = getOrCreateMat( mname );
				}
			} else if ( kw == "f" ) {
				std::vector<uint32_t> faceVerts;
				std::string tok;
				while ( ls >> tok ) {
					int64_t vi = 0, ti = 0, ni = 0;
					const size_t s1 = tok.find( '/' );
					if ( s1 == std::string::npos ) {
						(void)detail::parseInt64Strict( tok, vi );
					} else {
						(void)detail::parseInt64Strict( std::string_view( tok ).substr( 0u, s1 ), vi );
						const size_t s2 = tok.find( '/', s1 + 1u );
						if ( s2 == std::string::npos ) {
							(void)detail::parseInt64Strict( std::string_view( tok ).substr( s1 + 1u ), ti );
						} else {
							(void)detail::parseInt64Strict(
								std::string_view( tok ).substr( s1 + 1u, s2 - s1 - 1u ), ti );
							(void)detail::parseInt64Strict( std::string_view( tok ).substr( s2 + 1u ), ni );
						}
					}
					const int32_t rPos = resolveObjIdx( vi, rawPos.size() );
					if ( rPos < 0 ) {
						continue;
					}
					const int32_t rUv = resolveObjIdx( ti, rawUv.size() );
					const int32_t rNorm = resolveObjIdx( ni, rawNorm.size() );
					const auto key = std::make_tuple( rPos, rUv, rNorm );
					auto it = cornerMap.find( key );
					if ( it != cornerMap.end() ) {
						faceVerts.push_back( it->second );
					} else {
						const uint32_t outIdx = static_cast<uint32_t>( curMesh.positions.size() );
						cornerMap[key] = outIdx;
						curMesh.positions.push_back( rawPos[static_cast<size_t>( rPos )] );
						if ( rNorm >= 0 ) {
							curMesh.normals.push_back( rawNorm[static_cast<size_t>( rNorm )] );
						}
						if ( rUv >= 0 ) {
							curMesh.uvs.push_back( rawUv[static_cast<size_t>( rUv )] );
						}
						faceVerts.push_back( outIdx );
					}
				}
				for ( size_t k = 1u; k + 1u < faceVerts.size(); ++k ) {
					curMesh.indices.push_back( faceVerts[0] );
					curMesh.indices.push_back( faceVerts[k] );
					curMesh.indices.push_back( faceVerts[k + 1u] );
				}
			}
		}
		flushMesh();

		if ( pkg.meshes.empty() ) {
			res.errorCode = BridgeErrorCode::ParseError;
			res.errorMessage = "OBJ input contained no valid triangulated faces";
			return res;
		}
		if ( pkg.materials.empty() ) {
			(void)getOrCreateMat( "default_material" );
		}

		res.parsedBlockCount = static_cast<uint32_t>( pkg.meshes.size() );
		res.ok = true;
		res.package = std::move( pkg );
		return res;
	}

	// ------------------------------------------------------------------------
	// 8. Auto-Detecting File Importer (Extension + Magic-Byte Sniffing)
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeImportResult importFile( const std::filesystem::path& filePath ) const {
		BridgeImportResult res{};
		std::vector<uint8_t> bytes;
		if ( !detail::readBinaryFileBounded( filePath, cfg_.maxPayloadBytes(), bytes, res.errorCode,
											 res.errorMessage ) ) {
			return res;
		}

		const std::string ext = detail::toLowerAscii( filePath.extension().string() );
		const std::string textView( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
		const std::string pathStr = filePath.string();

		if ( ext == ".blend" ||
			 ( bytes.size() >= 7u && std::memcmp( bytes.data(), "BLENDER", 7u ) == 0 ) ||
			 ( bytes.size() >= 2u && bytes[0] == 0x1Fu && bytes[1] == 0x8Bu ) ) {
			return importBlendBinary( bytes, pathStr );
		}
		if ( ext == ".mb" ||
			 ( bytes.size() >= 4u &&
			   ( std::memcmp( bytes.data(), "FOR4", 4u ) == 0 || std::memcmp( bytes.data(), "FOR8", 4u ) == 0 ) ) ) {
			return importMayaBinary( bytes, pathStr );
		}
		if ( ext == ".ma" ) {
			return importMayaAscii( textView, pathStr );
		}
		if ( ext == ".usda" || ext == ".usd" ) {
			return importUsdShadeUsda( textView, pathStr );
		}
		if ( ext == ".mtlx" ) {
			return importMaterialX( textView, pathStr );
		}
		if ( ext == ".obj" ) {
			return importWavefrontObj( textView, pathStr );
		}
		if ( ext == ".json" ) {
			return importOrraAssetJson( textView, pathStr );
		}

		const std::string_view trimmed = detail::trimAscii( textView );
		if ( !trimmed.empty() && trimmed[0] == '{' ) {
			return importOrraAssetJson( textView, pathStr );
		}
		if ( trimmed.starts_with( "#usda" ) ) {
			return importUsdShadeUsda( textView, pathStr );
		}
		if ( trimmed.find( "<materialx" ) != std::string_view::npos ) {
			return importMaterialX( textView, pathStr );
		}

		res.errorCode = BridgeErrorCode::UnsupportedFormat;
		res.errorMessage = "Unsupported scene format for file: " + pathStr;
		return res;
	}

	// ------------------------------------------------------------------------
	// 9. Unified Cook & Serialize Pipeline (Validation + Meshlets + ORCK + JSON)
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeCookReport cookAndPack( const BridgeScenePackage& inputPkg,
												bool runCanaries = false ) const {
		BridgeCookReport report{};
		BridgeScenePackage pkg = inputPkg;
		if ( pkg.assetName.empty() ) {
			pkg.assetName = "unnamed";
		}
		if ( pkg.assetUuidStr.empty() ) {
			pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
		}

		// Step 1: Unconditional strict recursive OSL audit.
		report.oslAudit = auditOslScene( pkg );
		if ( !report.oslAudit.passed ) {
			report.errorCode = BridgeErrorCode::ForbiddenOslDetected;
			report.errorMessage = "Strict recursive OSL ban rejected scene during cook (" +
								  std::to_string( report.oslAudit.findings.size() ) + " finding(s))";
			return report;
		}

		// Step 2: Assemble engine::cooker::AssetPackage preserving raw data (zero silent drops!).
		engine::cooker::AssetValidatorConfig valCfg{};
		valCfg.maxMeshletVertices = cfg_.maxMeshletVertices;
		valCfg.maxMeshletTriangles = cfg_.maxMeshletTriangles;
		valCfg.maxBoneInfluences =
			( pkg.maxBoneInfluences > 0u ) ? pkg.maxBoneInfluences : cfg_.maxBoneInfluences;
		valCfg.rejectOslShaderNodes = true;

		engine::cooker::AssetPackage assetPkg{};
		assetPkg.packageName = pkg.assetName;

		for ( const auto& mat : pkg.materials ) {
			engine::cooker::MaterialAuditRecord mrec{};
			mrec.name = mat.name;
			std::vector<BridgeMaterialNode> flat;
			for ( const auto& nd : mat.nodes ) {
				detail::flattenMaterialNodesForJson( nd, "", flat );
			}
			for ( const auto& nd : flat ) {
				mrec.nodes.push_back( engine::cooker::ShaderNodeAuditRecord{ nd.name, nd.type, nd.groupPath } );
			}
			assetPkg.materials.push_back( std::move( mrec ) );
		}

		if ( pkg.hasSkeleton ) {
			assetPkg.hasSkeleton = true;
			const size_t nBones = pkg.skeleton.joints.size();
			assetPkg.skeleton.parentIndex.reserve( nBones );
			assetPkg.skeleton.bindPos.reserve( nBones );
			assetPkg.skeleton.bindRot.reserve( nBones );
			assetPkg.skeleton.bindScale.reserve( nBones );
			for ( size_t bi = 0u; bi < nBones; ++bi ) {
				const auto& j = pkg.skeleton.joints[bi];
				assetPkg.skeleton.parentIndex.push_back( static_cast<int16_t>( j.parent ) );
				assetPkg.skeleton.bindPos.push_back( engine::core::V3{ j.bindPos.x, j.bindPos.y, j.bindPos.z } );
				assetPkg.skeleton.bindRot.push_back(
					engine::animation::Quat{ j.bindRot.x, j.bindRot.y, j.bindRot.z, j.bindRot.w } );
				assetPkg.skeleton.bindScale.push_back(
					engine::core::V3{ j.bindScale.x, j.bindScale.y, j.bindScale.z } );

				engine::rigging::JointConstraint jc{};
				jc.boneIndex = static_cast<uint32_t>( bi );
				const std::string jk = detail::toLowerAscii( j.jointKind );
				if ( jk == "free" ) {
					jc.kind = engine::rigging::JointKind::Free;
				} else if ( jk == "hinge" ) {
					jc.kind = engine::rigging::JointKind::Hinge;
				} else if ( jk == "pivot" ) {
					jc.kind = engine::rigging::JointKind::Pivot;
				} else if ( jk == "coupled" ) {
					jc.kind = engine::rigging::JointKind::Coupled;
				} else if ( jk == "fixed" ) {
					jc.kind = engine::rigging::JointKind::Fixed;
				} else {
					jc.kind = engine::rigging::JointKind::BallAndSocket;
				}
				jc.swingLimitYRad = j.limits.swingYRad;
				jc.swingLimitZRad = j.limits.swingZRad;
				jc.twistMinRad = j.limits.twistMinRad;
				jc.twistMaxRad = j.limits.twistMaxRad;
				jc.hingeMinRad = j.limits.hingeMinRad;
				jc.hingeMaxRad = j.limits.hingeMaxRad;
				if ( jc.kind != engine::rigging::JointKind::Free ) {
					assetPkg.jointConstraints.push_back( jc );
				}
			}
		}

		// Step 3: Build EditableMesh records, enforce non-empty normals, and partition GPU meshlets.
		engine::geometry::MeshProcessorConfig meshCfg{};
		meshCfg.maxMeshletVertices = cfg_.maxMeshletVertices;
		meshCfg.maxMeshletTriangles = cfg_.maxMeshletTriangles;
		meshCfg.maxBoneInfluences = valCfg.maxBoneInfluences;

		engine::cooker::AssetCookerConfig cookerCfg{};
		cookerCfg.maxMeshletVertices = cfg_.maxMeshletVertices;
		cookerCfg.maxMeshletTriangles = cfg_.maxMeshletTriangles;
		cookerCfg.verifyChecksumOnOpen = true;

		const engine::core::Uuid bundleUuid = deriveUuidV5( "bundle:" + pkg.assetName );
		engine::cooker::CookBundleBuilder builder( bundleUuid, cookerCfg );

		std::vector<engine::core::Uuid> matUuids;
		matUuids.reserve( pkg.materials.size() );
		for ( size_t mi = 0u; mi < pkg.materials.size(); ++mi ) {
			const auto& mat = pkg.materials[mi];
			engine::core::Uuid muuid{};
			if ( auto parsed = parseUuidString( mat.uuidStr ) ) {
				muuid = *parsed;
			} else {
				muuid = deriveUuidV5( "mat:" + pkg.assetName + ":" + mat.name );
			}
			matUuids.push_back( muuid );
			(void)builder.addMaterial( mat.name, muuid, engine::core::Uuid{}, engine::core::Uuid{},
									   mat.baseColor, mat.roughness, mat.metallic, mat.flags );
		}

		std::vector<bool> matReferenced( pkg.materials.size(), false );
		uint32_t totalVertices = 0u;
		uint32_t totalMeshlets = 0u;
		uint32_t maxObsVerts = 0u;
		uint32_t maxObsTris = 0u;

		for ( size_t mi = 0u; mi < pkg.meshes.size(); ++mi ) {
			const auto& bm = pkg.meshes[mi];
			engine::cooker::MeshAuditRecord rec{};
			rec.name = bm.name;
			rec.expectClosedManifold = bm.closed;
			rec.skinned = bm.skinned;

			const size_t vCount = bm.positions.size();
			if ( bm.normals.size() != vCount ) {
				report.validationReport.addIssue(
					engine::cooker::ValidationErrorCode::ZeroLengthNormal,
					engine::cooker::ValidationSeverity::Error, bm.name,
					"Mesh normals array missing or size mismatch (" + std::to_string( bm.normals.size() ) +
						" vs " + std::to_string( vCount ) + " vertices)",
					static_cast<uint32_t>( mi ) );
			}

			rec.mesh.vertices.resize( vCount );
			rec.extraInfluenceCounts.resize( vCount, 0u );
			for ( size_t vi = 0u; vi < vCount; ++vi ) {
				auto& sv = rec.mesh.vertices[vi];
				sv.pos = engine::core::V3{ bm.positions[vi].x, bm.positions[vi].y, bm.positions[vi].z };
				if ( vi < bm.normals.size() ) {
					sv.normal = engine::core::V3{ bm.normals[vi].x, bm.normals[vi].y, bm.normals[vi].z };
				} else {
					sv.normal = engine::core::V3{ 0.f, 0.f, 0.f };
				}
				if ( vi < bm.tangents.size() ) {
					sv.tangent = engine::core::V4{ bm.tangents[vi].x, bm.tangents[vi].y, bm.tangents[vi].z,
												   bm.tangents[vi].w };
				} else {
					sv.tangent = engine::core::V4{ 1.f, 0.f, 0.f, 1.f };
				}
				if ( vi < bm.uvs.size() ) {
					sv.uv = engine::core::V2{ bm.uvs[vi].x, bm.uvs[vi].y };
				} else {
					sv.uv = engine::core::V2{ 0.f, 0.f };
				}
				sv.materialSlot = bm.materialSlot;
				sv.clearInfluences();

				if ( bm.skinned ) {
					if ( vi < bm.skinWeights.size() ) {
						const auto& sw = bm.skinWeights[vi];
						const size_t infCount = std::min( sw.bones.size(), sw.weights.size() );
						uint32_t activeNonZero = 0u;
						for ( size_t k = 0u; k < infCount; ++k ) {
							sv.addRawInfluence( sw.bones[k], sw.weights[k] );
							if ( std::isfinite( sw.weights[k] ) && sw.weights[k] > 0.f ) {
								++activeNonZero;
							}
						}
						rec.extraInfluenceCounts[vi] = activeNonZero;
					}
				} else {
					sv.boneIndices[0] = 0u;
					sv.boneWeights[0] = 1.f;
				}
			}

			rec.mesh.indices = bm.indices;

			// Record blendshapes as corrective targets for AssetValidator cross-check.
			for ( const auto& bs : bm.blendshapes ) {
				assetPkg.correctiveTargets.push_back( engine::cooker::CorrectiveTargetRecord{
					bs.name,
					static_cast<uint32_t>( mi ),
					static_cast<uint32_t>( vCount ),
					static_cast<uint32_t>( bs.sparseDeltas.size() ),
				} );
			}

			// Partition into <= 64v / <= 124t GPU meshlets if indices are in range & non-empty.
			bool indicesInRange = !rec.mesh.vertices.empty() && !rec.mesh.indices.empty() &&
								  ( rec.mesh.indices.size() % 3u ) == 0u;
			if ( indicesInRange ) {
				for ( uint32_t idx : rec.mesh.indices ) {
					if ( idx >= rec.mesh.vertices.size() ) {
						indicesInRange = false;
						break;
					}
				}
			}
			if ( indicesInRange ) {
				auto mlRes = engine::geometry::buildMeshlets( rec.mesh, meshCfg );
				if ( mlRes ) {
					rec.meshlets = std::move( mlRes.value().meshlets );
					rec.meshletVertexIndices = std::move( mlRes.value().vertexIndices );
					rec.meshletPrimitiveIndices = std::move( mlRes.value().primitiveIndices );
					for ( const auto& ml : rec.meshlets ) {
						maxObsVerts = std::max( maxObsVerts, ml.vertexCount );
						maxObsTris = std::max( maxObsTris, ml.triangleCount );
					}
					totalMeshlets += static_cast<uint32_t>( rec.meshlets.size() );
				}
			}

			// Add mesh to ORCK bundle if material slot is valid and meshlets built.
			if ( !rec.meshlets.empty() && bm.materialSlot < matUuids.size() ) {
				engine::core::Uuid meshUuid{};
				if ( auto parsed = parseUuidString( bm.uuidStr ) ) {
					meshUuid = *parsed;
				} else {
					meshUuid = deriveUuidV5( "mesh:" + pkg.assetName + ":" + bm.name );
				}
				const auto cookVerts = rec.mesh.toCookVertices();
				(void)builder.addMesh( bm.name, meshUuid, cookVerts, rec.meshlets, rec.meshletVertexIndices,
									   rec.meshletPrimitiveIndices, bm.materialSlot );
				builder.addDependency( meshUuid, matUuids[bm.materialSlot],
									   engine::cooker::CookDependencyKind::Material );
				matReferenced[bm.materialSlot] = true;
				assetPkg.rootBundleAssetUuids.push_back( meshUuid );
				totalVertices += static_cast<uint32_t>( cookVerts.size() );
			}

			assetPkg.meshes.push_back( std::move( rec ) );
		}

		// Collect required corrective target names from RBF poses.
		std::unordered_set<std::string> reqTargetSeen;
		for ( const auto& rbf : pkg.rbfCorrectives ) {
			for ( const auto& p : rbf.poses ) {
				for ( const auto& [tName, tWeight] : p.targets ) {
					(void)tWeight;
					if ( reqTargetSeen.insert( tName ).second ) {
						assetPkg.requiredCorrectiveTargets.push_back( tName );
					}
				}
			}
		}

		// Groom strands.
		assetPkg.expectedGroomStrandCount = pkg.groom.expectedStrandCount;
		for ( const auto& st : pkg.groom.strands ) {
			engine::cooker::GroomStrandRecord gs{};
			gs.controlPoints.reserve( st.points.size() );
			for ( const auto& pt : st.points ) {
				gs.controlPoints.push_back( engine::core::V3{ pt.x, pt.y, pt.z } );
			}
			assetPkg.groomStrands.push_back( std::move( gs ) );
		}

		// Any standalone look materials without meshes stay reachable roots in look-only bundles.
		for ( size_t mi = 0u; mi < matUuids.size(); ++mi ) {
			if ( !matReferenced[mi] ) {
				assetPkg.rootBundleAssetUuids.push_back( matUuids[mi] );
			}
		}

		// Step 4: Build ORCK binary blob (16-byte aligned sections + IEEE-802.3 CRC32).
		assetPkg.cookedBundleBytes = builder.build();

		// Step 5: Full AssetValidator integrity check + CookBundleView::open verification!
		engine::cooker::AssetValidator validator( valCfg );
		auto pkgValReport = validator.validatePackage( assetPkg );
		for ( const auto& iss : pkgValReport.issues ) {
			report.validationReport.addIssue( iss.code, iss.severity, iss.assetName, iss.detail,
											  iss.elementIndex );
		}

		if ( !report.validationReport.passed ) {
			report.errorCode = BridgeErrorCode::ValidationFailed;
			report.errorMessage = "Asset validation failed with " +
								  std::to_string( report.validationReport.errorCount ) + " error(s)";
			return report;
		}

		if ( cfg_.verifyOrckAfterCook ) {
			auto opened = engine::cooker::CookBundleView::open( assetPkg.cookedBundleBytes, cookerCfg );
			if ( !opened ) {
				report.errorCode = BridgeErrorCode::CookFailed;
				report.errorMessage = "CookBundleView::open failed verification on freshly packed ORCK blob";
				return report;
			}
			report.crc32 = opened.value().header().crc32;
		} else if ( assetPkg.cookedBundleBytes.size() >= sizeof( engine::cooker::CookBundleHeader ) ) {
			report.crc32 = engine::cooker::CookBundleView::computeBundleCrc32( assetPkg.cookedBundleBytes );
		}

		if ( runCanaries || cfg_.runOmissionCanariesOnCook ) {
			const auto canarySuite = validator.runOmissionCanarySuite( assetPkg );
			report.canaryTotalCount = canarySuite.totalCanaries;
			report.canaryCaughtCount = canarySuite.caughtCanaries;
		}

		// Step 6: Emit canonical .orra_asset.json and SHA-256 content digest.
		std::string digestHex;
		report.canonicalInterchangeJson = serializeSceneToOrraAssetJson( pkg, &digestHex );
		report.contentSha256 = std::move( digestHex );
		report.orckBytes = std::move( assetPkg.cookedBundleBytes );
		report.orckByteSize = report.orckBytes.size();
		report.meshCount = static_cast<uint32_t>( pkg.meshes.size() );
		report.materialCount = static_cast<uint32_t>( pkg.materials.size() );
		report.vertexCount = totalVertices;
		report.meshletCount = totalMeshlets;
		report.maxObservedMeshletVertices = maxObsVerts;
		report.maxObservedMeshletTriangles = maxObsTris;
		report.ok = true;
		return report;
	}

	// ------------------------------------------------------------------------
	// 10. Engine-Owned Thin Host Adapter Generator & Installer
	//     ZERO cooking / validation / packing logic inside any generated shim!
	// ------------------------------------------------------------------------
	[[nodiscard]] BridgeShimArtifact generateHostShim( BridgeHostTarget target,
													   std::string_view dylibPathOverride = {} ) const {
		BridgeShimArtifact art{};
		art.target = target;
		art.abiVersion = kDccBridgeAbiVersion;
		art.defaultFilename = std::string( bridgeHostTargetFilename( target ) );
		const std::string dylibPath =
			dylibPathOverride.empty() ? cfg_.dylibDefaultPath : std::string( dylibPathOverride );

		std::ostringstream oss;
		switch ( target ) {
			case BridgeHostTarget::BlenderPython: {
				oss << "#!/usr/bin/env python3\n"
					<< "\"\"\"OrraMetal Engine-Owned Thin Blender Host Shim (ABI v" << kDccBridgeAbiVersion
					<< ").\n"
					<< "Pure bpy scene collector + N-panel UI forwarding directly to liborra_bridge.dylib.\n"
					<< "Zero cooking, validation, or binary packing logic lives in this shim.\n"
					<< "\"\"\"\n\n"
					<< "import ctypes\n"
					<< "import json\n"
					<< "import os\n"
					<< "import time\n\n"
					<< "try:\n"
					<< "    import bpy  # type: ignore\n"
					<< "except ImportError:\n"
					<< "    bpy = None\n\n"
					<< "bl_info = {\n"
					<< "    \"name\": \"OrraMetal Thin Host Bridge\",\n"
					<< "    \"author\": \"OrraMetal Engine\",\n"
					<< "    \"version\": (" << kDccBridgeAbiVersion << ", 0, 0),\n"
					<< "    \"blender\": (4, 0, 0),\n"
					<< "    \"location\": \"View3D > Sidebar > Orra\",\n"
					<< "    \"category\": \"Import-Export\",\n"
					<< "}\n\n"
					<< "ORRA_BRIDGE_ABI_VERSION = " << kDccBridgeAbiVersion << "\n"
					<< "DEFAULT_DYLIB_PATH = \"" << dylibPath << "\"\n"
					<< "DEFAULT_ENDPOINT = \"" << cfg_.socketPath << "\"\n\n"
					<< "class _NativeBridge:\n"
					<< "    def __init__(self, dylib_path: str = DEFAULT_DYLIB_PATH) -> None:\n"
					<< "        resolved = os.environ.get(\"ORRA_BRIDGE_DYLIB\", dylib_path)\n"
					<< "        self._lib = ctypes.CDLL(resolved)\n"
					<< "        self._lib.orra_bridge_abi_version.restype = ctypes.c_uint32\n"
					<< "        got_abi = int(self._lib.orra_bridge_abi_version())\n"
					<< "        if got_abi != ORRA_BRIDGE_ABI_VERSION:\n"
					<< "            raise RuntimeError(f\"ABI mismatch: expected {ORRA_BRIDGE_ABI_VERSION}, got {got_abi}\")\n"
					<< "        self._lib.orra_bridge_create.restype = ctypes.c_void_p\n"
					<< "        self._lib.orra_bridge_destroy.argtypes = [ctypes.c_void_p]\n"
					<< "        self._lib.orra_bridge_free_string.argtypes = [ctypes.c_void_p]\n"
					<< "        self._lib.orra_bridge_validate_and_cook_json.argtypes = [\n"
					<< "            ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p,\n"
					<< "            ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_size_t),\n"
					<< "        ]\n"
					<< "        self._lib.orra_bridge_validate_and_cook_json.restype = ctypes.c_int32\n"
					<< "        self._lib.orra_bridge_push_live_sync.argtypes = [\n"
					<< "            ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p,\n"
					<< "            ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_size_t),\n"
					<< "        ]\n"
					<< "        self._lib.orra_bridge_push_live_sync.restype = ctypes.c_int32\n"
					<< "        self._handle = self._lib.orra_bridge_create()\n\n"
					<< "    def close(self) -> None:\n"
					<< "        if getattr(self, \"_handle\", None):\n"
					<< "            self._lib.orra_bridge_destroy(self._handle)\n"
					<< "            self._handle = None\n\n"
					<< "    def _consume_str(self, ptr: ctypes.c_void_p, length: ctypes.c_size_t) -> str:\n"
					<< "        if not ptr.value:\n"
					<< "            return \"{}\"\n"
					<< "        try:\n"
					<< "            return ctypes.string_at(ptr.value, int(length.value)).decode(\"utf-8\")\n"
					<< "        finally:\n"
					<< "            self._lib.orra_bridge_free_string(ptr)\n\n"
					<< "    def cook_and_sync(self, payload_json: str, out_path: str, endpoint: str) -> dict:\n"
					<< "        rep_ptr, rep_len = ctypes.c_void_p(), ctypes.c_size_t()\n"
					<< "        rc = self._lib.orra_bridge_validate_and_cook_json(\n"
					<< "            self._handle, payload_json.encode(\"utf-8\"), out_path.encode(\"utf-8\"),\n"
					<< "            ctypes.byref(rep_ptr), ctypes.byref(rep_len),\n"
					<< "        )\n"
					<< "        report = json.loads(self._consume_str(rep_ptr, rep_len))\n"
					<< "        if rc != 0:\n"
					<< "            raise RuntimeError(report.get(\"error_message\", f\"Bridge cook failed ({rc})\"))\n"
					<< "        if endpoint:\n"
					<< "            s_ptr, s_len = ctypes.c_void_p(), ctypes.c_size_t()\n"
					<< "            self._lib.orra_bridge_push_live_sync(\n"
					<< "                self._handle, endpoint.encode(\"utf-8\"), json.dumps(report).encode(\"utf-8\"),\n"
					<< "                ctypes.byref(s_ptr), ctypes.byref(s_len),\n"
					<< "            )\n"
					<< "            self._consume_str(s_ptr, s_len)\n"
					<< "        return report\n\n"
					<< "def _collect_nodes(tree, prefix: str, out: list) -> None:\n"
					<< "    if tree is None:\n"
					<< "        return\n"
					<< "    for nd in tree.nodes:\n"
					<< "        out.append({\"name\": nd.name, \"type\": nd.bl_idname, \"group_path\": prefix})\n"
					<< "        if nd.bl_idname == \"ShaderNodeGroup\" and getattr(nd, \"node_tree\", None):\n"
					<< "            _collect_nodes(nd.node_tree, f\"{prefix}/{nd.name}\" if prefix else nd.name, out)\n\n"
					<< "def collect_scene_payload(asset_name: str) -> str:\n"
					<< "    deps = bpy.context.evaluated_depsgraph_get()\n"
					<< "    mats, meshes = [], []\n"
					<< "    for mat in bpy.data.materials:\n"
					<< "        nodes = []\n"
					<< "        if mat.use_nodes and mat.node_tree:\n"
					<< "            _collect_nodes(mat.node_tree, \"\", nodes)\n"
					<< "        mats.append({\"name\": mat.name, \"base_color\": [0.8, 0.8, 0.8, 1.0], \"roughness\": 0.5, \"metallic\": 0.0, \"shader_nodes\": nodes})\n"
					<< "    for obj in bpy.context.scene.objects:\n"
					<< "        if obj.type != \"MESH\":\n"
					<< "            continue\n"
					<< "        ev = obj.evaluated_get(deps)\n"
					<< "        me = ev.to_mesh()\n"
					<< "        try:\n"
					<< "            me.calc_loop_triangles()\n"
					<< "            pos = [[v.co.x * 100.0, v.co.y * 100.0, v.co.z * 100.0] for v in me.vertices]\n"
					<< "            nrm = [[v.normal.x, v.normal.y, v.normal.z] for v in me.vertices]\n"
					<< "            idx = [int(i) for t in me.loop_triangles for i in t.vertices]\n"
					<< "            meshes.append({\"name\": obj.name, \"material_slot\": 0, \"skinned\": False, \"closed\": True, \"positions\": pos, \"normals\": nrm, \"indices\": idx})\n"
					<< "        finally:\n"
					<< "            ev.to_mesh_clear()\n"
					<< "    return json.dumps({\"schema_version\": 1, \"asset_name\": asset_name, \"source_dcc\": \"blender\", \"materials\": mats, \"meshes\": meshes})\n\n"
					<< "_SYNC_ON = False\n"
					<< "_LAST_PUSH = 0.0\n\n"
					<< "if bpy is not None:\n"
					<< "    def _on_depsgraph_post(scene, _depsgraph) -> None:\n"
					<< "        global _LAST_PUSH\n"
					<< "        if not _SYNC_ON or (time.monotonic() - _LAST_PUSH) < 0.25:\n"
					<< "            return\n"
					<< "        _LAST_PUSH = time.monotonic()\n"
					<< "        st = scene.orra_thin_bridge\n"
					<< "        br = _NativeBridge(st.dylib_path)\n"
					<< "        try:\n"
					<< "            br.cook_and_sync(collect_scene_payload(st.asset_name), st.out_bundle, st.endpoint)\n"
					<< "        finally:\n"
					<< "            br.close()\n\n"
					<< "    class ORRA_PG_thin_bridge(bpy.types.PropertyGroup):\n"
					<< "        asset_name: bpy.props.StringProperty(name=\"Asset\", default=\"scene_asset\")\n"
					<< "        dylib_path: bpy.props.StringProperty(name=\"Bridge Dylib\", default=DEFAULT_DYLIB_PATH)\n"
					<< "        out_bundle: bpy.props.StringProperty(name=\"Output Bundle\", default=\"Saved/scene.orracook\")\n"
					<< "        endpoint: bpy.props.StringProperty(name=\"Live Endpoint\", default=DEFAULT_ENDPOINT)\n\n"
					<< "    class ORRA_OT_push_now(bpy.types.Operator):\n"
					<< "        bl_idname = \"orra.thin_push_now\"\n"
					<< "        bl_label = \"Cook & Push via Native Bridge\"\n"
					<< "        def execute(self, context):\n"
					<< "            st = context.scene.orra_thin_bridge\n"
					<< "            br = _NativeBridge(st.dylib_path)\n"
					<< "            try:\n"
					<< "                br.cook_and_sync(collect_scene_payload(st.asset_name), st.out_bundle, st.endpoint)\n"
					<< "            finally:\n"
					<< "                br.close()\n"
					<< "            return {\"FINISHED\"}\n\n"
					<< "    class ORRA_OT_toggle_sync(bpy.types.Operator):\n"
					<< "        bl_idname = \"orra.thin_toggle_sync\"\n"
					<< "        bl_label = \"Toggle Live-Sync\"\n"
					<< "        def execute(self, _context):\n"
					<< "            global _SYNC_ON\n"
					<< "            _SYNC_ON = not _SYNC_ON\n"
					<< "            handlers = bpy.app.handlers.depsgraph_update_post\n"
					<< "            if _SYNC_ON and _on_depsgraph_post not in handlers:\n"
					<< "                handlers.append(_on_depsgraph_post)\n"
					<< "            elif not _SYNC_ON and _on_depsgraph_post in handlers:\n"
					<< "                handlers.remove(_on_depsgraph_post)\n"
					<< "            return {\"FINISHED\"}\n\n"
					<< "    class ORRA_PT_thin_panel(bpy.types.Panel):\n"
					<< "        bl_label = \"OrraMetal Native Bridge\"\n"
					<< "        bl_idname = \"ORRA_PT_thin_panel\"\n"
					<< "        bl_space_type = \"VIEW_3D\"\n"
					<< "        bl_region_type = \"UI\"\n"
					<< "        bl_category = \"Orra\"\n"
					<< "        def draw(self, context):\n"
					<< "            st = context.scene.orra_thin_bridge\n"
					<< "            for prop in (\"asset_name\", \"dylib_path\", \"out_bundle\", \"endpoint\"):\n"
					<< "                self.layout.prop(st, prop)\n"
					<< "            self.layout.operator(\"orra.thin_push_now\")\n"
					<< "            self.layout.operator(\"orra.thin_toggle_sync\")\n\n"
					<< "    def register() -> None:\n"
					<< "        for cls in (ORRA_PG_thin_bridge, ORRA_OT_push_now, ORRA_OT_toggle_sync, ORRA_PT_thin_panel):\n"
					<< "            bpy.utils.register_class(cls)\n"
					<< "        bpy.types.Scene.orra_thin_bridge = bpy.props.PointerProperty(type=ORRA_PG_thin_bridge)\n\n"
					<< "    def unregister() -> None:\n"
					<< "        if _on_depsgraph_post in bpy.app.handlers.depsgraph_update_post:\n"
					<< "            bpy.app.handlers.depsgraph_update_post.remove(_on_depsgraph_post)\n"
					<< "        del bpy.types.Scene.orra_thin_bridge\n"
					<< "        for cls in (ORRA_PT_thin_panel, ORRA_OT_toggle_sync, ORRA_OT_push_now, ORRA_PG_thin_bridge):\n"
					<< "            bpy.utils.unregister_class(cls)\n";
				break;
			}
			case BridgeHostTarget::MayaPython: {
				oss << "#!/usr/bin/env python3\n"
					<< "\"\"\"OrraMetal Engine-Owned Thin Maya Python Host Shim (ABI v" << kDccBridgeAbiVersion
					<< ").\n"
					<< "Pure maya.cmds / OpenMaya shelf + scriptJob forwarding directly to liborra_bridge.dylib.\n"
					<< "Zero cooking, validation, or binary packing logic lives in this shim.\n"
					<< "\"\"\"\n\n"
					<< "import ctypes\n"
					<< "import json\n"
					<< "import os\n\n"
					<< "try:\n"
					<< "    import maya.cmds as cmds  # type: ignore\n"
					<< "    import maya.api.OpenMaya as om2  # type: ignore\n"
					<< "except ImportError:\n"
					<< "    cmds = None\n"
					<< "    om2 = None\n\n"
					<< "ORRA_BRIDGE_ABI_VERSION = " << kDccBridgeAbiVersion << "\n"
					<< "DEFAULT_DYLIB_PATH = \"" << dylibPath << "\"\n"
					<< "DEFAULT_ENDPOINT = \"" << cfg_.socketPath << "\"\n"
					<< "_JOB_IDS = []\n\n"
					<< "class _NativeMayaBridge:\n"
					<< "    def __init__(self, dylib_path: str = DEFAULT_DYLIB_PATH) -> None:\n"
					<< "        resolved = os.environ.get(\"ORRA_BRIDGE_DYLIB\", dylib_path)\n"
					<< "        self._lib = ctypes.CDLL(resolved)\n"
					<< "        self._lib.orra_bridge_abi_version.restype = ctypes.c_uint32\n"
					<< "        got_abi = int(self._lib.orra_bridge_abi_version())\n"
					<< "        if got_abi != ORRA_BRIDGE_ABI_VERSION:\n"
					<< "            raise RuntimeError(f\"ABI mismatch: expected {ORRA_BRIDGE_ABI_VERSION}, got {got_abi}\")\n"
					<< "        self._lib.orra_bridge_create.restype = ctypes.c_void_p\n"
					<< "        self._lib.orra_bridge_destroy.argtypes = [ctypes.c_void_p]\n"
					<< "        self._lib.orra_bridge_free_string.argtypes = [ctypes.c_void_p]\n"
					<< "        self._lib.orra_bridge_validate_and_cook_json.argtypes = [\n"
					<< "            ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p,\n"
					<< "            ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_size_t),\n"
					<< "        ]\n"
					<< "        self._lib.orra_bridge_validate_and_cook_json.restype = ctypes.c_int32\n"
					<< "        self._lib.orra_bridge_push_live_sync.argtypes = [\n"
					<< "            ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p,\n"
					<< "            ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_size_t),\n"
					<< "        ]\n"
					<< "        self._lib.orra_bridge_push_live_sync.restype = ctypes.c_int32\n"
					<< "        self._handle = self._lib.orra_bridge_create()\n\n"
					<< "    def close(self) -> None:\n"
					<< "        if getattr(self, \"_handle\", None):\n"
					<< "            self._lib.orra_bridge_destroy(self._handle)\n"
					<< "            self._handle = None\n\n"
					<< "    def _consume_str(self, ptr: ctypes.c_void_p, length: ctypes.c_size_t) -> str:\n"
					<< "        if not ptr.value:\n"
					<< "            return \"{}\"\n"
					<< "        try:\n"
					<< "            return ctypes.string_at(ptr.value, int(length.value)).decode(\"utf-8\")\n"
					<< "        finally:\n"
					<< "            self._lib.orra_bridge_free_string(ptr)\n\n"
					<< "    def cook_and_sync(self, payload_json: str, out_path: str, endpoint: str) -> dict:\n"
					<< "        rep_ptr, rep_len = ctypes.c_void_p(), ctypes.c_size_t()\n"
					<< "        rc = self._lib.orra_bridge_validate_and_cook_json(\n"
					<< "            self._handle, payload_json.encode(\"utf-8\"), out_path.encode(\"utf-8\"),\n"
					<< "            ctypes.byref(rep_ptr), ctypes.byref(rep_len),\n"
					<< "        )\n"
					<< "        report = json.loads(self._consume_str(rep_ptr, rep_len))\n"
					<< "        if rc != 0:\n"
					<< "            raise RuntimeError(report.get(\"error_message\", f\"Bridge cook failed ({rc})\"))\n"
					<< "        if endpoint:\n"
					<< "            s_ptr, s_len = ctypes.c_void_p(), ctypes.c_size_t()\n"
					<< "            self._lib.orra_bridge_push_live_sync(\n"
					<< "                self._handle, endpoint.encode(\"utf-8\"), json.dumps(report).encode(\"utf-8\"),\n"
					<< "                ctypes.byref(s_ptr), ctypes.byref(s_len),\n"
					<< "            )\n"
					<< "            self._consume_str(s_ptr, s_len)\n"
					<< "        return report\n\n"
					<< "def collect_maya_payload(asset_name: str) -> str:\n"
					<< "    mats, meshes = [], []\n"
					<< "    for sh in cmds.ls(materials=True) or []:\n"
					<< "        mats.append({\"name\": sh, \"base_color\": [0.8, 0.8, 0.8, 1.0], \"roughness\": 0.5, \"metallic\": 0.0,\n"
					<< "                     \"shader_nodes\": [{\"name\": sh, \"type\": str(cmds.nodeType(sh)), \"group_path\": \"\"}]})\n"
					<< "    for shape in cmds.ls(type=\"mesh\", noIntermediate=True, long=True) or []:\n"
					<< "        sel = om2.MSelectionList()\n"
					<< "        sel.add(shape)\n"
					<< "        fn = om2.MFnMesh(sel.getDagPath(0))\n"
					<< "        pts = fn.getPoints(om2.MSpace.kWorld)\n"
					<< "        pos = [[float(p.x), float(-p.z), float(p.y)] for p in pts]\n"
					<< "        nrm = [[float(n.x), float(-n.z), float(n.y)] for n in (fn.getVertexNormal(i, True, om2.MSpace.kWorld) for i in range(len(pts)))]\n"
					<< "        _, tri_v = fn.getTriangles()\n"
					<< "        meshes.append({\"name\": shape.split(\"|\")[-1], \"material_slot\": 0, \"skinned\": False, \"closed\": True,\n"
					<< "                       \"positions\": pos, \"normals\": nrm, \"indices\": [int(i) for i in tri_v]})\n"
					<< "    return json.dumps({\"schema_version\": 1, \"asset_name\": asset_name, \"source_dcc\": \"maya\", \"materials\": mats, \"meshes\": meshes})\n\n"
					<< "def push_current_scene(asset_name: str = \"maya_asset\", out_path: str = \"Saved/maya.orracook\", endpoint: str = DEFAULT_ENDPOINT) -> dict:\n"
					<< "    br = _NativeMayaBridge()\n"
					<< "    try:\n"
					<< "        return br.cook_and_sync(collect_maya_payload(asset_name), out_path, endpoint)\n"
					<< "    finally:\n"
					<< "        br.close()\n\n"
					<< "def stop_live_sync() -> None:\n"
					<< "    for jid in list(_JOB_IDS):\n"
					<< "        if cmds and cmds.scriptJob(exists=jid):\n"
					<< "            cmds.scriptJob(kill=jid, force=True)\n"
					<< "    _JOB_IDS.clear()\n\n"
					<< "def start_live_sync(asset_name: str = \"maya_asset\", out_path: str = \"Saved/maya.orracook\", endpoint: str = DEFAULT_ENDPOINT) -> None:\n"
					<< "    stop_live_sync()\n"
					<< "    cb = lambda *_a: push_current_scene(asset_name, out_path, endpoint)\n"
					<< "    for ev in (\"DagObjectCreated\", \"SelectionChanged\", \"NameChanged\"):\n"
					<< "        _JOB_IDS.append(int(cmds.scriptJob(event=[ev, cb], protected=False)))\n"
					<< "    cb()\n\n"
					<< "def show_shelf_ui() -> None:\n"
					<< "    win = \"OrraThinMayaBridgeWin\"\n"
					<< "    if cmds.window(win, exists=True):\n"
					<< "        cmds.deleteUI(win)\n"
					<< "    cmds.window(win, title=\"OrraMetal Native Bridge\", widthHeight=(340, 140))\n"
					<< "    cmds.columnLayout(adjustableColumn=True, rowSpacing=6)\n"
					<< "    name_f = cmds.textFieldGrp(label=\"Asset\", text=\"maya_asset\")\n"
					<< "    end_f = cmds.textFieldGrp(label=\"Endpoint\", text=DEFAULT_ENDPOINT)\n"
					<< "    cmds.button(label=\"Cook & Push\", command=lambda *_: push_current_scene(cmds.textFieldGrp(name_f, q=True, text=True), \"Saved/maya.orracook\", cmds.textFieldGrp(end_f, q=True, text=True)))\n"
					<< "    cmds.button(label=\"Toggle scriptJob Live-Sync\", command=lambda *_: stop_live_sync() if _JOB_IDS else start_live_sync(cmds.textFieldGrp(name_f, q=True, text=True), \"Saved/maya.orracook\", cmds.textFieldGrp(end_f, q=True, text=True)))\n"
					<< "    cmds.showWindow(win)\n";
				break;
			}
			case BridgeHostTarget::MayaCppPlugin: {
				oss << "// OrraMetal Engine-Owned Native Maya C++ MPxCommand Plugin (ABI v" << kDccBridgeAbiVersion
					<< ").\n"
					<< "// Compiles into OrraMayaPlugin.bundle and links directly against liborra_bridge.dylib.\n"
					<< "// Zero cooking, validation, or binary packing logic lives in this plugin.\n\n"
					<< "#include \"Engine/Bridge/OrraDccBridgeCapi.h\"\n\n"
					<< "#include <maya/MArgList.h>\n"
					<< "#include <maya/MFnPlugin.h>\n"
					<< "#include <maya/MGlobal.h>\n"
					<< "#include <maya/MPxCommand.h>\n"
					<< "#include <maya/MStatus.h>\n"
					<< "#include <maya/MString.h>\n\n"
					<< "#include <cstddef>\n"
					<< "#include <cstdint>\n"
					<< "#include <string>\n\n"
					<< "namespace {\n\n"
					<< "constexpr uint32_t kOrraBridgeAbiVersion = " << kDccBridgeAbiVersion << "u;\n"
					<< "constexpr const char* kDefaultLiveEndpoint = \"" << cfg_.socketPath << "\";\n\n"
					<< "class OrraBridgeSyncCmd final : public MPxCommand {\n"
					<< "public:\n"
					<< "    static void* creator() { return new OrraBridgeSyncCmd(); }\n\n"
					<< "    MStatus doIt( const MArgList& args ) override {\n"
					<< "        const uint32_t abi = orra_bridge_abi_version();\n"
					<< "        if ( abi != kOrraBridgeAbiVersion ) {\n"
					<< "            MGlobal::displayError( \"OrraBridge ABI version mismatch\" );\n"
					<< "            return MS::kFailure;\n"
					<< "        }\n"
					<< "        if ( args.length() < 1u ) {\n"
					<< "            MGlobal::displayError( \"Usage: orraBridgeSync <scenePath> [outBundle] [endpoint]\" );\n"
					<< "            return MS::kInvalidParameter;\n"
					<< "        }\n"
					<< "        const std::string srcPath = args.asString( 0u ).asChar();\n"
					<< "        const std::string outPath =\n"
					<< "            ( args.length() >= 2u ) ? args.asString( 1u ).asChar() : \"Saved/maya_cpp.orracook\";\n"
					<< "        const std::string endpoint =\n"
					<< "            ( args.length() >= 3u ) ? args.asString( 2u ).asChar() : kDefaultLiveEndpoint;\n\n"
					<< "        OrraBridgeHandle* handle = orra_bridge_create();\n"
					<< "        if ( handle == nullptr ) {\n"
					<< "            MGlobal::displayError( \"orra_bridge_create() failed\" );\n"
					<< "            return MS::kFailure;\n"
					<< "        }\n\n"
					<< "        char* importedJson = nullptr;\n"
					<< "        size_t importedLen = 0u;\n"
					<< "        const int32_t impRc = orra_bridge_import_file( handle, srcPath.c_str(), &importedJson, &importedLen );\n"
					<< "        if ( impRc != ORRA_BRIDGE_OK || importedJson == nullptr ) {\n"
					<< "            MGlobal::displayError( importedJson ? importedJson : \"orra_bridge_import_file failed\" );\n"
					<< "            orra_bridge_free_string( importedJson );\n"
					<< "            orra_bridge_destroy( handle );\n"
					<< "            return MS::kFailure;\n"
					<< "        }\n\n"
					<< "        char* cookReport = nullptr;\n"
					<< "        size_t cookLen = 0u;\n"
					<< "        const int32_t cookRc = orra_bridge_validate_and_cook_json(\n"
					<< "            handle, importedJson, outPath.c_str(), &cookReport, &cookLen );\n"
					<< "        orra_bridge_free_string( importedJson );\n"
					<< "        if ( cookRc != ORRA_BRIDGE_OK ) {\n"
					<< "            MGlobal::displayError( cookReport ? cookReport : \"orra_bridge_validate_and_cook_json failed\" );\n"
					<< "            orra_bridge_free_string( cookReport );\n"
					<< "            orra_bridge_destroy( handle );\n"
					<< "            return MS::kFailure;\n"
					<< "        }\n\n"
					<< "        char* syncReport = nullptr;\n"
					<< "        size_t syncLen = 0u;\n"
					<< "        const int32_t syncRc = orra_bridge_push_live_sync(\n"
					<< "            handle, endpoint.c_str(), cookReport ? cookReport : \"{}\", &syncReport, &syncLen );\n"
					<< "        if ( cookReport != nullptr ) {\n"
					<< "            setResult( MString( cookReport ) );\n"
					<< "        }\n"
					<< "        orra_bridge_free_string( cookReport );\n"
					<< "        orra_bridge_free_string( syncReport );\n"
					<< "        orra_bridge_destroy( handle );\n"
					<< "        return ( syncRc == ORRA_BRIDGE_OK ) ? MS::kSuccess : MS::kFailure;\n"
					<< "    }\n"
					<< "};\n\n"
					<< "class OrraBridgeCheckOslCmd final : public MPxCommand {\n"
					<< "public:\n"
					<< "    static void* creator() { return new OrraBridgeCheckOslCmd(); }\n\n"
					<< "    MStatus doIt( const MArgList& args ) override {\n"
					<< "        if ( orra_bridge_abi_version() != kOrraBridgeAbiVersion || args.length() < 1u ) {\n"
					<< "            return MS::kInvalidParameter;\n"
					<< "        }\n"
					<< "        OrraBridgeHandle* handle = orra_bridge_create();\n"
					<< "        if ( handle == nullptr ) {\n"
					<< "            return MS::kFailure;\n"
					<< "        }\n"
					<< "        const std::string graphJson = args.asString( 0u ).asChar();\n"
					<< "        char* reportJson = nullptr;\n"
					<< "        size_t reportLen = 0u;\n"
					<< "        const int32_t rc = orra_bridge_check_osl_json( handle, graphJson.c_str(), &reportJson, &reportLen );\n"
					<< "        if ( reportJson != nullptr ) {\n"
					<< "            setResult( MString( reportJson ) );\n"
					<< "            orra_bridge_free_string( reportJson );\n"
					<< "        }\n"
					<< "        orra_bridge_destroy( handle );\n"
					<< "        return ( rc == ORRA_BRIDGE_OK ) ? MS::kSuccess : MS::kFailure;\n"
					<< "    }\n"
					<< "};\n\n"
					<< "} // namespace\n\n"
					<< "MStatus initializePlugin( MObject obj ) {\n"
					<< "    if ( orra_bridge_abi_version() != kOrraBridgeAbiVersion ) {\n"
					<< "        return MS::kFailure;\n"
					<< "    }\n"
					<< "    MFnPlugin plugin( obj, \"OrraMetal Engine\", \"" << kDccBridgeAbiVersion
					<< ".0\", \"Any\" );\n"
					<< "    MStatus st = plugin.registerCommand( \"orraBridgeSync\", OrraBridgeSyncCmd::creator );\n"
					<< "    if ( !st ) {\n"
					<< "        return st;\n"
					<< "    }\n"
					<< "    return plugin.registerCommand( \"orraBridgeCheckOsl\", OrraBridgeCheckOslCmd::creator );\n"
					<< "}\n\n"
					<< "MStatus uninitializePlugin( MObject obj ) {\n"
					<< "    MFnPlugin plugin( obj );\n"
					<< "    (void)plugin.deregisterCommand( \"orraBridgeCheckOsl\" );\n"
					<< "    return plugin.deregisterCommand( \"orraBridgeSync\" );\n"
					<< "}\n";
				break;
			}
		}

		art.sourceCode = oss.str();
		art.contentSha256 = sha256Hex( art.sourceCode );
		return art;
	}

	[[nodiscard]] BridgeShimInstallResult installHostShim( BridgeHostTarget target,
														   const std::filesystem::path& destDir,
														   std::string_view dylibPathOverride = {} ) const {
		BridgeShimInstallResult res{};
		res.target = target;
		if ( destDir.empty() ) {
			res.errorCode = BridgeErrorCode::InvalidArgument;
			res.errorMessage = "Destination directory for host shim install must not be empty";
			return res;
		}
		const auto artifact = generateHostShim( target, dylibPathOverride );
		if ( artifact.defaultFilename.empty() ) {
			res.errorCode = BridgeErrorCode::InvalidArgument;
			res.errorMessage = "Unsupported BridgeHostTarget";
			return res;
		}
		const std::filesystem::path targetFile = destDir / artifact.defaultFilename;
		std::string ioErr;
		if ( !detail::atomicWriteTextFile( targetFile, artifact.sourceCode, ioErr ) ) {
			res.errorCode = BridgeErrorCode::IoError;
			res.errorMessage = "Failed to install host shim: " + ioErr;
			return res;
		}
		res.ok = true;
		res.installedPath = targetFile.string();
		res.contentSha256 = artifact.contentSha256;
		return res;
	}
};

// ============================================================================
// Unified Live-Sync IPC Server & Client (AF_UNIX Non-Blocking + Atomic Staging)
// ============================================================================

namespace detail {

[[nodiscard]] inline bool parseLiveSyncPacketJson( std::string_view jsonText, BridgeLiveSyncPacket& outPacket,
												   std::string& outError ) {
	auto parsed = engine::core::parseConfigJson( jsonText, "<live_sync>" );
	if ( !parsed || !parsed.value().isObject() ) {
		outError = parsed ? "Live-sync payload must be a JSON object" : parsed.error().format();
		return false;
	}
	BridgeOslValidationResult osl{};
	auditOslConfigValueRecursive( parsed.value(), "", "", osl, 0u );
	if ( !osl.passed ) {
		outError = "Live-sync payload rejected by strict recursive OSL ban";
		return false;
	}

	const auto& obj = parsed.value().asObject();
	BridgeLiveSyncPacket pkt{};
	pkt.rawPayloadJson = std::string( jsonText );
	if ( const auto* v = obj.find( "schema_version" ); v && v->isInt() ) {
		pkt.schemaVersion = static_cast<uint32_t>( v->asInt() );
	}
	if ( const auto* v = obj.find( "abi_version" ); v && v->isInt() ) {
		pkt.abiVersion = static_cast<uint32_t>( v->asInt() );
	}
	if ( const auto* v = obj.find( "sequence" ); v && v->isInt() && v->asInt() >= 0 ) {
		pkt.sequence = static_cast<uint64_t>( v->asInt() );
	}
	if ( const auto* v = obj.find( "timestamp_utc" ); v && v->isString() ) {
		pkt.timestampUtc = v->asString();
	}
	if ( const auto* v = obj.find( "source_dcc" ); v && v->isString() ) {
		pkt.sourceDcc = v->asString();
	}
	if ( const auto* v = obj.find( "asset_name" ); v && v->isString() ) {
		pkt.assetName = v->asString();
	}
	if ( const auto* v = obj.find( "asset_uuid" ); v && v->isString() ) {
		pkt.assetUuid = v->asString();
	}
	if ( const auto* v = obj.find( "content_sha256" ); v && v->isString() ) {
		pkt.contentSha256 = v->asString();
	}
	if ( const auto* v = obj.find( "interchange_path" ); v && v->isString() ) {
		pkt.interchangePath = v->asString();
	}
	if ( const auto* v = obj.find( "cooked_bundle_path" ); v && v->isString() ) {
		pkt.cookedBundlePath = v->asString();
	}
	if ( const auto* v = obj.find( "skipped_unchanged" ); v && v->isBool() ) {
		pkt.skippedUnchanged = v->asBool();
	}
	if ( const auto* v = obj.find( "channel_hashes" ); v && v->isObject() ) {
		const auto& cho = v->asObject();
		for ( size_t i = 0u; i < cho.size(); ++i ) {
			const auto& mem = cho.memberAt( i );
			if ( mem.value.isString() ) {
				pkt.channelHashes.emplace_back( mem.key, mem.value.asString() );
			}
		}
	}
	if ( const auto* v = obj.find( "changed_channels" ); v && v->isArray() ) {
		const auto& arr = v->asArray();
		for ( size_t i = 0u; i < arr.size(); ++i ) {
			if ( arr[i].isString() ) {
				pkt.changedChannels.push_back( arr[i].asString() );
			}
		}
	}
	outPacket = std::move( pkt );
	return true;
}

inline bool setFdNonBlocking( int fd ) noexcept {
	const int flags = ::fcntl( fd, F_GETFL, 0 );
	if ( flags < 0 ) {
		return false;
	}
	if ( ::fcntl( fd, F_SETFL, flags | O_NONBLOCK ) < 0 ) {
		return false;
	}
	(void)::fcntl( fd, F_SETFD, FD_CLOEXEC );
	return true;
}

} // namespace detail

class DccLiveSyncServer {
	struct ClientConn {
		int fd = -1;
		std::string readBuf{};
	};

	DccBridgeEngineConfig cfg_{};
	int listenFd_ = -1;
	std::string socketPath_{};
	std::filesystem::path stagingDir_{};
	std::vector<ClientConn> clients_{};
	std::deque<BridgeLiveSyncPacket> queue_{};
	std::string lastStagingDigest_{};
	uint64_t lastStagingSequence_ = 0u;
	uint64_t rejectedPacketCount_ = 0u;

	void enqueueJsonLine( std::string_view line ) {
		const std::string_view trimmed = detail::trimAscii( line );
		if ( trimmed.empty() ) {
			return;
		}
		BridgeLiveSyncPacket pkt{};
		std::string err;
		if ( !detail::parseLiveSyncPacketJson( trimmed, pkt, err ) ) {
			++rejectedPacketCount_;
			return;
		}
		if ( queue_.size() >= cfg_.liveSyncMaxPendingPackets ) {
			queue_.pop_front();
		}
		queue_.push_back( std::move( pkt ) );
	}

	void pollStagingManifest() {
		if ( stagingDir_.empty() ) {
			return;
		}
		const std::filesystem::path manifestPath = stagingDir_ / "orra_live_sync.json";
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( manifestPath, ec ) || ec ) {
			return;
		}
		std::vector<uint8_t> bytes;
		BridgeErrorCode code = BridgeErrorCode::None;
		std::string err;
		if ( !detail::readBinaryFileBounded( manifestPath, cfg_.maxPayloadBytes(), bytes, code, err ) ) {
			return;
		}
		const std::string digest = sha256Hex( bytes );
		if ( digest == lastStagingDigest_ ) {
			return;
		}
		const std::string_view text( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
		BridgeLiveSyncPacket pkt{};
		if ( !detail::parseLiveSyncPacketJson( text, pkt, err ) ) {
			++rejectedPacketCount_;
			lastStagingDigest_ = digest;
			return;
		}
		lastStagingDigest_ = digest;
		if ( pkt.sequence == 0u || pkt.sequence > lastStagingSequence_ ||
			 pkt.contentSha256.empty() ) {
			if ( pkt.sequence > lastStagingSequence_ ) {
				lastStagingSequence_ = pkt.sequence;
			}
			if ( queue_.size() >= cfg_.liveSyncMaxPendingPackets ) {
				queue_.pop_front();
			}
			queue_.push_back( std::move( pkt ) );
		}
	}

public:
	DccLiveSyncServer() = default;
	explicit DccLiveSyncServer( DccBridgeEngineConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	DccLiveSyncServer( const DccLiveSyncServer& ) = delete;
	DccLiveSyncServer& operator=( const DccLiveSyncServer& ) = delete;

	DccLiveSyncServer( DccLiveSyncServer&& other ) noexcept
		: cfg_( std::move( other.cfg_ ) ),
		  listenFd_( std::exchange( other.listenFd_, -1 ) ),
		  socketPath_( std::move( other.socketPath_ ) ),
		  stagingDir_( std::move( other.stagingDir_ ) ),
		  clients_( std::move( other.clients_ ) ),
		  queue_( std::move( other.queue_ ) ),
		  lastStagingDigest_( std::move( other.lastStagingDigest_ ) ),
		  lastStagingSequence_( other.lastStagingSequence_ ),
		  rejectedPacketCount_( other.rejectedPacketCount_ ) {}

	DccLiveSyncServer& operator=( DccLiveSyncServer&& other ) noexcept {
		if ( this != &other ) {
			stop();
			cfg_ = std::move( other.cfg_ );
			listenFd_ = std::exchange( other.listenFd_, -1 );
			socketPath_ = std::move( other.socketPath_ );
			stagingDir_ = std::move( other.stagingDir_ );
			clients_ = std::move( other.clients_ );
			queue_ = std::move( other.queue_ );
			lastStagingDigest_ = std::move( other.lastStagingDigest_ );
			lastStagingSequence_ = other.lastStagingSequence_;
			rejectedPacketCount_ = other.rejectedPacketCount_;
		}
		return *this;
	}

	~DccLiveSyncServer() noexcept { stop(); }

	[[nodiscard]] bool start( const std::string& socketPath, const std::filesystem::path& stagingDir,
							  std::string& outError ) {
		stop();
		stagingDir_ = stagingDir;
		if ( !stagingDir_.empty() ) {
			std::error_code ec;
			std::filesystem::create_directories( stagingDir_, ec );
		}

		if ( socketPath.empty() ) {
			return true;
		}
		sockaddr_un addr{};
		if ( socketPath.size() >= sizeof( addr.sun_path ) ) {
			outError = "Unix domain socket path exceeds sun_path capacity";
			return false;
		}

		const std::filesystem::path sp( socketPath );
		if ( sp.has_parent_path() ) {
			std::error_code ec;
			std::filesystem::create_directories( sp.parent_path(), ec );
		}
		::unlink( socketPath.c_str() );

		const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( fd < 0 ) {
			outError = std::string( "socket(AF_UNIX) failed: " ) + std::strerror( errno );
			return false;
		}
		if ( !detail::setFdNonBlocking( fd ) ) {
			outError = "fcntl(O_NONBLOCK) failed on listen socket";
			::close( fd );
			return false;
		}

		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, socketPath.data(), socketPath.size() );
		addr.sun_path[socketPath.size()] = '\0';

		if ( ::bind( fd, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) ) != 0 ) {
			outError = std::string( "bind(AF_UNIX) failed: " ) + std::strerror( errno );
			::close( fd );
			return false;
		}
		if ( ::listen( fd, 16 ) != 0 ) {
			outError = std::string( "listen(AF_UNIX) failed: " ) + std::strerror( errno );
			::close( fd );
			::unlink( socketPath.c_str() );
			return false;
		}

		listenFd_ = fd;
		socketPath_ = socketPath;
		return true;
	}

	void stop() noexcept {
		for ( auto& cl : clients_ ) {
			if ( cl.fd >= 0 ) {
				::close( cl.fd );
				cl.fd = -1;
			}
		}
		clients_.clear();
		if ( listenFd_ >= 0 ) {
			::close( listenFd_ );
			listenFd_ = -1;
		}
		if ( !socketPath_.empty() ) {
			::unlink( socketPath_.c_str() );
			socketPath_.clear();
		}
	}

	[[nodiscard]] bool isListening() const noexcept { return listenFd_ >= 0; }
	[[nodiscard]] size_t pendingCount() const noexcept { return queue_.size(); }
	[[nodiscard]] uint64_t rejectedCount() const noexcept { return rejectedPacketCount_; }

	size_t poll( uint32_t timeoutMs = 0u ) {
		const size_t before = queue_.size();

		if ( listenFd_ >= 0 ) {
			std::vector<pollfd> pfds;
			pfds.reserve( 1u + clients_.size() );
			pfds.push_back( pollfd{ listenFd_, POLLIN, 0 } );
			for ( const auto& cl : clients_ ) {
				pfds.push_back( pollfd{ cl.fd, POLLIN, 0 } );
			}

			const int ready = ::poll( pfds.data(), static_cast<nfds_t>( pfds.size() ), int( timeoutMs ) );
			if ( ready > 0 ) {
				const size_t prevClientCount = clients_.size();
				if ( ( pfds[0].revents & POLLIN ) != 0 ) {
					while ( true ) {
						const int cfd = ::accept( listenFd_, nullptr, nullptr );
						if ( cfd < 0 ) {
							break;
						}
						if ( !detail::setFdNonBlocking( cfd ) ) {
							::close( cfd );
							continue;
						}
						clients_.push_back( ClientConn{ cfd, {} } );
					}
				}

				auto drainClient = [&]( ClientConn& cl ) {
					std::array<char, 8192> buf{};
					bool closed = false;
					while ( true ) {
						const ssize_t n = ::read( cl.fd, buf.data(), buf.size() );
						if ( n > 0 ) {
							if ( cl.readBuf.size() + static_cast<size_t>( n ) > cfg_.maxPayloadBytes() ) {
								++rejectedPacketCount_;
								closed = true;
								break;
							}
							cl.readBuf.append( buf.data(), static_cast<size_t>( n ) );
						} else if ( n == 0 ) {
							closed = true;
							break;
						} else {
							if ( errno == EAGAIN || errno == EWOULDBLOCK ) {
								break;
							}
							if ( errno == EINTR ) {
								continue;
							}
							closed = true;
							break;
						}
					}

					size_t nl = cl.readBuf.find( '\n' );
					while ( nl != std::string::npos ) {
						enqueueJsonLine( std::string_view( cl.readBuf ).substr( 0u, nl ) );
						cl.readBuf.erase( 0u, nl + 1u );
						nl = cl.readBuf.find( '\n' );
					}
					if ( closed ) {
						if ( !cl.readBuf.empty() ) {
							enqueueJsonLine( cl.readBuf );
							cl.readBuf.clear();
						}
						::close( cl.fd );
						cl.fd = -1;
					}
				};

				const size_t polledClients = pfds.size() - 1u;
				for ( size_t ci = 0u; ci < polledClients; ++ci ) {
					if ( ( pfds[ci + 1u].revents & ( POLLIN | POLLHUP | POLLERR ) ) == 0 ) {
						continue;
					}
					drainClient( clients_[ci] );
				}
				// Immediately attempt a non-blocking read on freshly accepted connections.
				for ( size_t ci = prevClientCount; ci < clients_.size(); ++ci ) {
					pollfd npfd{ clients_[ci].fd, POLLIN, 0 };
					if ( ::poll( &npfd, 1, 5 ) > 0 ) {
						drainClient( clients_[ci] );
					}
				}

				// Compact closed clients.
				clients_.erase(
					std::remove_if( clients_.begin(), clients_.end(),
									[]( const ClientConn& c ) { return c.fd < 0; } ),
					clients_.end() );
			}
		}

		pollStagingManifest();
		return ( queue_.size() >= before ) ? ( queue_.size() - before ) : 0u;
	}

	[[nodiscard]] bool popPacket( BridgeLiveSyncPacket& out ) {
		if ( queue_.empty() ) {
			return false;
		}
		out = std::move( queue_.front() );
		queue_.pop_front();
		return true;
	}

	[[nodiscard]] std::vector<BridgeLiveSyncPacket> drainPackets() {
		std::vector<BridgeLiveSyncPacket> out;
		out.reserve( queue_.size() );
		while ( !queue_.empty() ) {
			out.push_back( std::move( queue_.front() ) );
			queue_.pop_front();
		}
		return out;
	}
};

class DccLiveSyncClient {
	DccBridgeEngineConfig cfg_{};

public:
	DccLiveSyncClient() = default;
	explicit DccLiveSyncClient( DccBridgeEngineConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] bool pushUnixSocket( const std::string& socketPath, std::string_view payloadJson,
									   std::string& outError, uint32_t timeoutMs = 500u ) const {
		if ( payloadJson.size() > cfg_.maxPayloadBytes() ) {
			outError = "Live-sync payload exceeds max_payload_mib limit";
			return false;
		}
		const auto osl = auditOslJson( payloadJson );
		if ( !osl.passed ) {
			outError = "Live-sync payload rejected by strict recursive OSL ban";
			return false;
		}

		sockaddr_un addr{};
		if ( socketPath.empty() || socketPath.size() >= sizeof( addr.sun_path ) ) {
			outError = "Invalid Unix domain socket path length";
			return false;
		}

		const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( fd < 0 ) {
			outError = std::string( "socket(AF_UNIX) failed: " ) + std::strerror( errno );
			return false;
		}
#if defined( SO_NOSIGPIPE )
		const int one = 1;
		(void)::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof( one ) );
#endif
		if ( !detail::setFdNonBlocking( fd ) ) {
			outError = "fcntl(O_NONBLOCK) failed on client socket";
			::close( fd );
			return false;
		}

		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, socketPath.data(), socketPath.size() );
		addr.sun_path[socketPath.size()] = '\0';

		int rc = ::connect( fd, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) );
		if ( rc != 0 && errno != EINPROGRESS ) {
			outError = std::string( "connect(AF_UNIX) failed: " ) + std::strerror( errno );
			::close( fd );
			return false;
		}
		if ( rc != 0 ) {
			pollfd pfd{ fd, POLLOUT, 0 };
			if ( ::poll( &pfd, 1, int( timeoutMs ) ) <= 0 ) {
				outError = "connect(AF_UNIX) timed out";
				::close( fd );
				return false;
			}
			int soErr = 0;
			socklen_t soLen = sizeof( soErr );
			if ( ::getsockopt( fd, SOL_SOCKET, SO_ERROR, &soErr, &soLen ) != 0 || soErr != 0 ) {
				outError = std::string( "connect(AF_UNIX) async error: " ) + std::strerror( soErr );
				::close( fd );
				return false;
			}
		}

		std::string framed( payloadJson );
		if ( framed.empty() || framed.back() != '\n' ) {
			framed.push_back( '\n' );
		}

		size_t sent = 0u;
		while ( sent < framed.size() ) {
			pollfd pfd{ fd, POLLOUT, 0 };
			const int pr = ::poll( &pfd, 1, int( timeoutMs ) );
			if ( pr <= 0 ) {
				outError = "write(AF_UNIX) timed out";
				::close( fd );
				return false;
			}
			const ssize_t n = ::send( fd, framed.data() + sent, framed.size() - sent, 0 );
			if ( n > 0 ) {
				sent += static_cast<size_t>( n );
			} else if ( n < 0 && ( errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK ) ) {
				continue;
			} else {
				outError = std::string( "send(AF_UNIX) failed: " ) + std::strerror( errno );
				::close( fd );
				return false;
			}
		}

		::close( fd );
		return true;
	}

	[[nodiscard]] bool pushStagingDir( const std::filesystem::path& stagingDir, std::string_view payloadJson,
									   std::string& outError ) const {
		if ( payloadJson.size() > cfg_.maxPayloadBytes() ) {
			outError = "Live-sync staging payload exceeds max_payload_mib limit";
			return false;
		}
		const auto osl = auditOslJson( payloadJson );
		if ( !osl.passed ) {
			outError = "Live-sync staging payload rejected by strict recursive OSL ban";
			return false;
		}
		return detail::atomicWriteTextFile( stagingDir / "orra_live_sync.json", payloadJson, outError );
	}

	// Unified live-sync push: routes unix:// or *.sock / S_ISSOCK endpoints to AF_UNIX IPC,
	// and directory paths to atomic write-tmp -> fsync -> rename staging manifest!
	[[nodiscard]] bool pushUnified( std::string_view endpointOrDir, std::string_view payloadJson,
									std::string& outError ) const {
		if ( endpointOrDir.empty() ) {
			outError = "Empty live-sync endpoint or staging directory";
			return false;
		}
		std::string ep( endpointOrDir );
		bool isSocket = false;
		if ( ep.starts_with( "unix://" ) ) {
			ep.erase( 0u, 7u );
			isSocket = true;
		} else if ( ep.ends_with( ".sock" ) ) {
			isSocket = true;
		} else {
			struct stat st{};
			if ( ::stat( ep.c_str(), &st ) == 0 && S_ISSOCK( st.st_mode ) ) {
				isSocket = true;
			}
		}
		if ( isSocket ) {
			return pushUnixSocket( ep, payloadJson, outError );
		}
		return pushStagingDir( std::filesystem::path( ep ), payloadJson, outError );
	}
};

} // namespace engine::bridge
