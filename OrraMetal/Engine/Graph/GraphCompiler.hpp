#pragma once

#include "Engine/Graph/GraphCompiler.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::graph {

namespace compiler_detail {

// ============================================================================
// Pure C++20 FIPS 180-4 SHA-256 & RFC 3174 SHA-1 (UUIDv5) — Zero External Libs
// ============================================================================

inline constexpr std::array<uint32_t, 64> kSha256K = {
	0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
	0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
	0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
	0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
	0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
	0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
	0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
	0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

[[nodiscard]] inline uint32_t loadBe32( const uint8_t* p ) noexcept {
	return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
		   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
}

inline void storeBe32( uint8_t* p, uint32_t v ) noexcept {
	p[0] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
	p[1] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	p[2] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	p[3] = static_cast<uint8_t>( v & 0xFFu );
}

[[nodiscard]] inline std::array<uint8_t, 32> sha256Bytes( const uint8_t* data, size_t len ) {
	uint32_t h0 = 0x6a09e667u;
	uint32_t h1 = 0xbb67ae85u;
	uint32_t h2 = 0x3c6ef372u;
	uint32_t h3 = 0xa54ff53au;
	uint32_t h4 = 0x510e527fu;
	uint32_t h5 = 0x9b05688cu;
	uint32_t h6 = 0x1f83d9abu;
	uint32_t h7 = 0x5be0cd19u;

	auto compressBlock = [&]( const uint8_t* block ) noexcept {
		std::array<uint32_t, 64> w{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = loadBe32( block + i * 4u );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = std::rotr( w[i - 15u], 7 ) ^ std::rotr( w[i - 15u], 18 ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = std::rotr( w[i - 2u], 17 ) ^ std::rotr( w[i - 2u], 19 ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}
		uint32_t a = h0;
		uint32_t b = h1;
		uint32_t c = h2;
		uint32_t d = h3;
		uint32_t e = h4;
		uint32_t f = h5;
		uint32_t g = h6;
		uint32_t h = h7;
		for ( size_t i = 0u; i < 64u; ++i ) {
			const uint32_t S1 = std::rotr( e, 6 ) ^ std::rotr( e, 11 ) ^ std::rotr( e, 25 );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = h + S1 + ch + kSha256K[i] + w[i];
			const uint32_t S0 = std::rotr( a, 2 ) ^ std::rotr( a, 13 ) ^ std::rotr( a, 22 );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = S0 + maj;
			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		h0 += a;
		h1 += b;
		h2 += c;
		h3 += d;
		h4 += e;
		h5 += f;
		h6 += g;
		h7 += h;
	};

	size_t offset = 0u;
	while ( offset + 64u <= len ) {
		compressBlock( data + offset );
		offset += 64u;
	}
	std::array<uint8_t, 128> tail{};
	const size_t rem = len - offset;
	if ( rem > 0u ) {
		std::memcpy( tail.data(), data + offset, rem );
	}
	tail[rem] = 0x80u;
	const size_t paddedLen = ( rem + 1u + 8u <= 64u ) ? 64u : 128u;
	const uint64_t bitLen = static_cast<uint64_t>( len ) * 8ull;
	for ( size_t i = 0u; i < 8u; ++i ) {
		tail[paddedLen - 8u + i] = static_cast<uint8_t>( ( bitLen >> ( 56u - i * 8u ) ) & 0xFFu );
	}
	compressBlock( tail.data() );
	if ( paddedLen == 128u ) {
		compressBlock( tail.data() + 64u );
	}

	std::array<uint8_t, 32> digest{};
	storeBe32( digest.data() + 0u, h0 );
	storeBe32( digest.data() + 4u, h1 );
	storeBe32( digest.data() + 8u, h2 );
	storeBe32( digest.data() + 12u, h3 );
	storeBe32( digest.data() + 16u, h4 );
	storeBe32( digest.data() + 20u, h5 );
	storeBe32( digest.data() + 24u, h6 );
	storeBe32( digest.data() + 28u, h7 );
	return digest;
}

[[nodiscard]] inline std::string bytesToHexLower( std::span<const uint8_t> bytes ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( bytes.size() * 2u );
	for ( const uint8_t b : bytes ) {
		out.push_back( kHex[( b >> 4u ) & 0xFu] );
		out.push_back( kHex[b & 0xFu] );
	}
	return out;
}

[[nodiscard]] inline std::string sha256Hex( std::string_view text ) {
	const auto d = sha256Bytes( reinterpret_cast<const uint8_t*>( text.data() ), text.size() );
	return bytesToHexLower( d );
}

[[nodiscard]] inline std::array<uint8_t, 20> sha1Bytes( const uint8_t* data, size_t len ) {
	uint32_t h0 = 0x67452301u;
	uint32_t h1 = 0xEFCDAB89u;
	uint32_t h2 = 0x98BADCFEu;
	uint32_t h3 = 0x10325476u;
	uint32_t h4 = 0xC3D2E1F0u;

	auto compressBlock = [&]( const uint8_t* block ) noexcept {
		std::array<uint32_t, 80> w{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = loadBe32( block + i * 4u );
		}
		for ( size_t i = 16u; i < 80u; ++i ) {
			w[i] = std::rotl( w[i - 3u] ^ w[i - 8u] ^ w[i - 14u] ^ w[i - 16u], 1 );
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
			const uint32_t temp = std::rotl( a, 5 ) + f + e + k + w[i];
			e = d;
			d = c;
			c = std::rotl( b, 30 );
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
	while ( offset + 64u <= len ) {
		compressBlock( data + offset );
		offset += 64u;
	}
	std::array<uint8_t, 128> tail{};
	const size_t rem = len - offset;
	if ( rem > 0u ) {
		std::memcpy( tail.data(), data + offset, rem );
	}
	tail[rem] = 0x80u;
	const size_t paddedLen = ( rem + 1u + 8u <= 64u ) ? 64u : 128u;
	const uint64_t bitLen = static_cast<uint64_t>( len ) * 8ull;
	for ( size_t i = 0u; i < 8u; ++i ) {
		tail[paddedLen - 8u + i] = static_cast<uint8_t>( ( bitLen >> ( 56u - i * 8u ) ) & 0xFFu );
	}
	compressBlock( tail.data() );
	if ( paddedLen == 128u ) {
		compressBlock( tail.data() + 64u );
	}

	std::array<uint8_t, 20> out{};
	storeBe32( out.data() + 0u, h0 );
	storeBe32( out.data() + 4u, h1 );
	storeBe32( out.data() + 8u, h2 );
	storeBe32( out.data() + 12u, h3 );
	storeBe32( out.data() + 16u, h4 );
	return out;
}

[[nodiscard]] inline engine::core::Uuid makeUuidV5( const std::array<uint8_t, 16>& nsBytes,
													std::string_view name ) {
	std::vector<uint8_t> buf;
	buf.reserve( 16u + name.size() );
	buf.insert( buf.end(), nsBytes.begin(), nsBytes.end() );
	buf.insert( buf.end(), reinterpret_cast<const uint8_t*>( name.data() ),
				reinterpret_cast<const uint8_t*>( name.data() ) + name.size() );
	const auto hash = sha1Bytes( buf.data(), buf.size() );
	engine::core::Uuid out{};
	std::memcpy( out.bytes.data(), hash.data(), 16u );
	out.bytes[6] = static_cast<uint8_t>( ( out.bytes[6] & 0x0Fu ) | 0x50u );
	out.bytes[8] = static_cast<uint8_t>( ( out.bytes[8] & 0x3Fu ) | 0x80u );
	return out;
}

[[nodiscard]] inline std::string formatUuid( const engine::core::Uuid& u ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve( 36u );
	for ( size_t i = 0u; i < 16u; ++i ) {
		if ( i == 4u || i == 6u || i == 8u || i == 10u )
			out.push_back( '-' );
		const uint8_t b = u.bytes[i];
		out.push_back( kHex[( b >> 4u ) & 0xFu] );
		out.push_back( kHex[b & 0xFu] );
	}
	return out;
}

[[nodiscard]] inline std::optional<engine::core::Uuid> parseStrictUuid( std::string_view text ) noexcept {
	if ( text.size() != 36u )
		return std::nullopt;
	auto hexNibble = []( char ch ) noexcept -> int {
		if ( ch >= '0' && ch <= '9' )
			return ch - '0';
		if ( ch >= 'a' && ch <= 'f' )
			return 10 + ( ch - 'a' );
		return -1; // canonical lowercase required
	};
	engine::core::Uuid out{};
	size_t byteIdx = 0u;
	for ( size_t i = 0u; i < 36u; ) {
		if ( i == 8u || i == 13u || i == 18u || i == 23u ) {
			if ( text[i] != '-' )
				return std::nullopt;
			++i;
			continue;
		}
		if ( i + 1u >= 36u || byteIdx >= 16u )
			return std::nullopt;
		const int hi = hexNibble( text[i] );
		const int lo = hexNibble( text[i + 1u] );
		if ( hi < 0 || lo < 0 )
			return std::nullopt;
		out.bytes[byteIdx++] = static_cast<uint8_t>( ( hi << 4 ) | lo );
		i += 2u;
	}
	if ( byteIdx != 16u )
		return std::nullopt;
	// Require RFC 4122 variant (10xxxxxx).
	if ( ( out.bytes[8] & 0xC0u ) != 0x80u )
		return std::nullopt;
	return out;
}

[[nodiscard]] inline bool uuidEquals( const engine::core::Uuid& a, const engine::core::Uuid& b ) noexcept {
	return std::memcmp( a.bytes.data(), b.bytes.data(), 16u ) == 0;
}

// ============================================================================
// Identifier, Namespace & Host-Code Injection Security Validation
// ============================================================================

[[nodiscard]] inline const std::unordered_set<std::string_view>& reservedNamespaceKeywords() {
	static const std::unordered_set<std::string_view> kKeywords = {
		"alignas",	  "alignof",	  "and",		"and_eq",		"asm",		   "auto",
		"bitand",	  "bitor",		  "bool",		"break",		"case",		   "catch",
		"char",		  "char8_t",	  "char16_t",	"char32_t",		"class",	   "compl",
		"concept",	  "const",		  "consteval",	"constexpr",	"constinit",   "const_cast",
		"continue",	  "co_await",	  "co_return",	"co_yield",		"decltype",	   "default",
		"delete",	  "do",			  "double",		"dynamic_cast", "else",		   "enum",
		"explicit",	  "export",		  "extern",		"false",		"float",	   "for",
		"friend",	  "goto",		  "if",			"inline",		"int",		   "long",
		"mutable",	  "namespace",	  "new",		"noexcept",		"not",		   "not_eq",
		"nullptr",	  "operator",	  "or",			"or_eq",		"private",	   "protected",
		"public",	  "register",	  "reinterpret_cast", "requires", "return",	   "short",
		"signed",	  "sizeof",		  "static",		"static_assert", "static_cast", "struct",
		"switch",	  "template",	  "this",		"thread_local", "throw",	   "true",
		"try",		  "typedef",	  "typeid",		"typename",		"union",	   "unsigned",
		"using",	  "virtual",	  "void",		"volatile",		"wchar_t",	   "while",
		"xor",		  "xor_eq",
	};
	return kKeywords;
}

[[nodiscard]] inline const std::unordered_set<std::string_view>& reservedGraphIdentifiers() {
	static const std::unordered_set<std::string_view> kReserved = [] {
		std::unordered_set<std::string_view> s = reservedNamespaceKeywords();
		static constexpr std::array<std::string_view, 55> kExtra = {
			"atomic_bool",	 "constant",	  "device",		   "thread",		 "threadgroup",
			"kernel",		 "fragment",	  "vertex",		   "sampler",		 "metal",
			"packed_float3", "half",		  "half2",		   "half3",			 "int2",
			"int3",			 "int4",		  "uint2",		   "uint3",			 "uint4",
			"uint",			 "float2",		  "float3",		   "float4",		 "bool2",
			"bool3",		 "bool4",		  "simd_float3",   "Inputs",		 "Outputs",
			"Trace",		 "Active",		  "State",		   "Transition",	 "graph",
			"orra",			 "evaluate",	  "inspect",	   "detail",		 "NAN",
			"INFINITY",		 "NULL",		  "YES",		   "NO",			 "EOF",
			"DualInputs",	 "DualOutputs",	  "evaluateDual",  "AdjointInputs",	 "AdjointOutputs",
			"evaluateReverseAd", "InputsSoA", "OutputsSoA",	   "evaluateBatch",	 "evaluateBatchSoA",
		};
		for ( const auto tok : kExtra )
			s.insert( tok );
		return s;
	}();
	return kReserved;
}

[[nodiscard]] inline bool containsHostCodeInjection( std::string_view s ) noexcept {
	for ( const char ch : s ) {
		const unsigned char u = static_cast<unsigned char>( ch );
		if ( u < 0x20u || u == 0x7Fu )
			return true;
		switch ( ch ) {
			case ';':
			case '(':
			case ')':
			case '{':
			case '}':
			case '[':
			case ']':
			case '#':
			case '/':
			case '\\':
			case '"':
			case '\'':
			case '<':
			case '>':
			case '`':
			case '$':
			case '=':
			case '+':
			case '-':
			case '*':
			case '!':
			case '&':
			case '|':
			case ',':
			case ' ':
			case '\t':
				return true;
			default:
				break;
		}
	}
	if ( s.find( "::" ) != std::string_view::npos )
		return true;
	return false;
}

[[nodiscard]] inline CompileErrorCode validateGraphIdentifier( std::string_view name, uint32_t maxLen,
															   bool requireUpperStart = false ) noexcept {
	if ( name.empty() )
		return CompileErrorCode::InvalidIdentifier;
	if ( containsHostCodeInjection( name ) )
		return CompileErrorCode::HostCodeInjection;
	if ( name.size() > static_cast<size_t>( maxLen ) )
		return CompileErrorCode::InvalidIdentifier;
	const unsigned char first = static_cast<unsigned char>( name[0] );
	if ( !std::isalpha( first ) )
		return CompileErrorCode::InvalidIdentifier;
	if ( requireUpperStart && !std::isupper( first ) )
		return CompileErrorCode::InvalidIdentifier;
	for ( size_t i = 1u; i < name.size(); ++i ) {
		const unsigned char u = static_cast<unsigned char>( name[i] );
		if ( !std::isalnum( u ) && u != '_' )
			return CompileErrorCode::InvalidIdentifier;
	}
	if ( name.find( "__" ) != std::string_view::npos )
		return CompileErrorCode::ReservedIdentifier;
	if ( reservedGraphIdentifiers().contains( name ) )
		return CompileErrorCode::ReservedIdentifier;
	return CompileErrorCode::None;
}

[[nodiscard]] inline CompileErrorCode validateGameplaySymbol( std::string_view name, uint32_t maxLen ) noexcept {
	if ( name.empty() )
		return CompileErrorCode::InvalidIdentifier;
	if ( containsHostCodeInjection( name ) )
		return CompileErrorCode::HostCodeInjection;
	if ( name.size() > static_cast<size_t>( maxLen ) )
		return CompileErrorCode::InvalidIdentifier;
	const unsigned char first = static_cast<unsigned char>( name[0] );
	if ( !std::isalpha( first ) && first != '_' )
		return CompileErrorCode::InvalidIdentifier;
	for ( size_t i = 1u; i < name.size(); ++i ) {
		const unsigned char u = static_cast<unsigned char>( name[i] );
		if ( !std::isalnum( u ) && u != '_' )
			return CompileErrorCode::InvalidIdentifier;
	}
	if ( name.find( "__" ) != std::string_view::npos )
		return CompileErrorCode::ReservedIdentifier;
	return CompileErrorCode::None;
}

[[nodiscard]] inline GraphResult<std::vector<std::string>> parseNamespaceString( std::string_view ns,
																				 uint32_t maxLen ) {
	if ( ns.empty() ) {
		return graphErr<std::vector<std::string>>(
			CompileError::make( CompileErrorCode::InvalidIdentifier, "namespace must not be empty" ) );
	}
	std::vector<std::string> parts;
	size_t pos = 0u;
	while ( pos <= ns.size() ) {
		const size_t sep = ns.find( "::", pos );
		const std::string_view part =
			( sep == std::string_view::npos ) ? ns.substr( pos ) : ns.substr( pos, sep - pos );
		if ( part.empty() ) {
			return graphErr<std::vector<std::string>>( CompileError::make(
				CompileErrorCode::InvalidIdentifier, "empty namespace segment in '" + std::string( ns ) + "'" ) );
		}
		if ( containsHostCodeInjection( part ) ) {
			return graphErr<std::vector<std::string>>( CompileError::make(
				CompileErrorCode::HostCodeInjection,
				"host code injection rejected in namespace segment '" + std::string( part ) + "'" ) );
		}
		if ( part.size() > static_cast<size_t>( maxLen ) || !std::isalpha( static_cast<unsigned char>( part[0] ) ) ||
			 part.find( "__" ) != std::string_view::npos || reservedNamespaceKeywords().contains( part ) ) {
			return graphErr<std::vector<std::string>>( CompileError::make(
				CompileErrorCode::InvalidIdentifier,
				"invalid namespace identifier '" + std::string( part ) + "'" ) );
		}
		for ( size_t i = 1u; i < part.size(); ++i ) {
			const unsigned char u = static_cast<unsigned char>( part[i] );
			if ( !std::isalnum( u ) && u != '_' ) {
				return graphErr<std::vector<std::string>>( CompileError::make(
					CompileErrorCode::InvalidIdentifier,
					"invalid namespace identifier '" + std::string( part ) + "'" ) );
			}
		}
		parts.emplace_back( part );
		if ( sep == std::string_view::npos )
			break;
		pos = sep + 2u;
	}
	if ( parts.empty() ) {
		return graphErr<std::vector<std::string>>( CompileError::make(
			CompileErrorCode::InvalidIdentifier, "namespace must contain at least one identifier" ) );
	}
	return graphOk<std::vector<std::string>>( std::move( parts ) );
}

// ============================================================================
// Exact IEEE-754 Binary32 Helpers & JSON Canonical Serialization
// ============================================================================

[[nodiscard]] inline std::optional<float> strictToF32( double v, bool rejectUnderflow = true ) noexcept {
	if ( !std::isfinite( v ) )
		return std::nullopt;
	constexpr double kFltMax = static_cast<double>( std::numeric_limits<float>::max() );
	if ( std::abs( v ) > kFltMax )
		return std::nullopt;
	const float single = static_cast<float>( v );
	if ( !std::isfinite( single ) )
		return std::nullopt;
	if ( rejectUnderflow && v != 0.0 && single == 0.0f )
		return std::nullopt;
	return ( single == 0.0f ) ? 0.0f : single;
}

[[nodiscard]] inline std::optional<float> f32Checked( float v ) noexcept {
	if ( !std::isfinite( v ) )
		return std::nullopt;
	return ( v == 0.0f ) ? 0.0f : v;
}

[[nodiscard]] inline std::string fmtF32( float v ) {
	const float clean = ( v == 0.0f ) ? 0.0f : v;
	char buf[48];
	std::snprintf( buf, sizeof( buf ), "%.9g", static_cast<double>( clean ) );
	std::string s( buf );
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s += ".0";
	}
	s.push_back( 'f' );
	return s;
}

inline void appendEscapedJsonString( std::string& out, std::string_view s, bool ensureAscii = false ) {
	out.push_back( '"' );
	for ( const unsigned char ch : s ) {
		switch ( ch ) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\b':
				out += "\\b";
				break;
			case '\f':
				out += "\\f";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if ( ch < 0x20u || ( ensureAscii && ch >= 0x80u ) ) {
					char hex[8];
					std::snprintf( hex, sizeof( hex ), "\\u%04x", static_cast<unsigned int>( ch ) );
					out += hex;
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

inline void appendJsonDouble( std::string& out, double d ) {
	if ( !std::isfinite( d ) ) {
		out += "0.0";
		return;
	}
	if ( d == 0.0 )
		d = 0.0;
	char buf[64];
	const auto [ptr, ec] = std::to_chars( buf, buf + sizeof( buf ), d, std::chars_format::general );
	std::string token;
	if ( ec == std::errc{} ) {
		token.assign( buf, ptr );
	} else {
		std::snprintf( buf, sizeof( buf ), "%.17g", d );
		token = buf;
	}
	if ( token.find( '.' ) == std::string::npos && token.find( 'e' ) == std::string::npos &&
		 token.find( 'E' ) == std::string::npos ) {
		token += ".0";
	}
	out += token;
}

inline void serializeConfigValueImpl( const engine::core::ConfigValue& val, std::string& out, bool pretty,
									  int indent, bool ensureAscii, bool stripCodeMeta, int depth,
									  std::string_view parentArrayKey ) {
	auto addIndent = [&]( int level ) {
		if ( !pretty )
			return;
		out.append( static_cast<size_t>( level ) * 2u, ' ' );
	};

	switch ( val.kind() ) {
		case engine::core::ConfigValueKind::Null:
			out += "null";
			return;
		case engine::core::ConfigValueKind::Bool:
			out += val.asBool() ? "true" : "false";
			return;
		case engine::core::ConfigValueKind::Int:
			out += std::to_string( val.asInt() );
			return;
		case engine::core::ConfigValueKind::Double:
			appendJsonDouble( out, val.asNumber() );
			return;
		case engine::core::ConfigValueKind::String:
			appendEscapedJsonString( out, val.asString(), ensureAscii );
			return;
		case engine::core::ConfigValueKind::Array: {
			const auto& arr = val.asArray();
			if ( arr.empty() ) {
				out += "[]";
				return;
			}
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				if ( pretty ) {
					out.push_back( '\n' );
					addIndent( indent + 1 );
				}
				serializeConfigValueImpl( arr[i], out, pretty, indent + 1, ensureAscii, stripCodeMeta, depth + 1,
										  parentArrayKey );
			}
			if ( pretty ) {
				out.push_back( '\n' );
				addIndent( indent );
			}
			out.push_back( ']' );
			return;
		}
		case engine::core::ConfigValueKind::Object: {
			const auto& obj = val.asObject();
			const bool stripRoot = stripCodeMeta && depth == 0;
			const bool stripItem =
				stripCodeMeta && depth == 2 &&
				( parentArrayKey == "nodes" || parentArrayKey == "states" || parentArrayKey == "springs" ||
				  parentArrayKey == "events" );

			std::vector<size_t> kept;
			kept.reserve( obj.size() );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const auto& k = obj.memberAt( i ).key;
				if ( stripRoot && ( k == "layout" || k == "examples" || k == "about" ) )
					continue;
				if ( stripItem && ( k == "xy" || k == "note" ) )
					continue;
				kept.push_back( i );
			}
			if ( kept.empty() ) {
				out += "{}";
				return;
			}
			out.push_back( '{' );
			for ( size_t idxPos = 0u; idxPos < kept.size(); ++idxPos ) {
				const auto& m = obj.memberAt( kept[idxPos] );
				if ( idxPos > 0u )
					out.push_back( ',' );
				if ( pretty ) {
					out.push_back( '\n' );
					addIndent( indent + 1 );
				}
				appendEscapedJsonString( out, m.key, ensureAscii );
				out += pretty ? ": " : ":";
				const std::string_view nextArrKey = ( depth == 0 ) ? std::string_view( m.key ) : std::string_view{};
				serializeConfigValueImpl( m.value, out, pretty, indent + 1, ensureAscii, stripCodeMeta, depth + 1,
										  nextArrKey );
			}
			if ( pretty ) {
				out.push_back( '\n' );
				addIndent( indent );
			}
			out.push_back( '}' );
			return;
		}
	}
}

[[nodiscard]] inline std::string serializeCanonicalCodeJson( const engine::core::ConfigValue& root ) {
	std::string out;
	out.reserve( 4096u );
	serializeConfigValueImpl( root, out, false, 0, true, true, 0, {} );
	return out;
}

[[nodiscard]] inline std::string serializePrettyJson( const engine::core::ConfigValue& root ) {
	std::string out;
	out.reserve( 4096u );
	serializeConfigValueImpl( root, out, true, 0, false, false, 0, {} );
	return out;
}

// ============================================================================
// Type Inference, Constant Folding & Partial Constant Precomputation
// ============================================================================

[[nodiscard]] inline GraphResult<ValueType> inferResultType( NodeOp op, const std::vector<ValueType>& args,
															 std::string_view label ) {
	auto fail = [&]( std::string_view expected ) {
		std::string got;
		for ( size_t i = 0u; i < args.size(); ++i ) {
			if ( i > 0u )
				got += ", ";
			got += valueTypeName( args[i] );
		}
		return graphErr<ValueType>( CompileError::make(
			CompileErrorCode::TypeMismatch,
			std::string( label ) + " (" + std::string( nodeOpName( op ) ) + ") needs " + std::string( expected ) +
				", got " + got,
			std::string( label ) ) );
	};

	if ( isGameplayNodeOp( op ) ) {
		switch ( op ) {
			case NodeOp::Branch:
				if ( args.size() == 2u ) {
					if ( args[0] != ValueType::Bool || args[1] != ValueType::Bool )
						return fail( "bool, bool" );
					return graphOk<ValueType>( ValueType::Bool );
				}
				if ( args.size() == 3u ) {
					if ( args[0] != ValueType::Bool || args[1] != args[2] )
						return fail( "bool, T, T" );
					return graphOk<ValueType>( args[1] );
				}
				return fail( "2 or 3 arguments" );
			case NodeOp::Sequence:
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::ForLoop:
				if ( args.size() == 3u ) {
					if ( args[0] != ValueType::Bool || args[1] != ValueType::Uint || args[2] != ValueType::Float )
						return fail( "bool, uint, float" );
					return graphOk<ValueType>( ValueType::Float );
				}
				if ( args.size() == 4u ) {
					if ( args[0] != ValueType::Bool || args[1] != ValueType::Uint || args[2] != ValueType::Float ||
						 args[3] != ValueType::Float )
						return fail( "bool, uint, float, float" );
					return graphOk<ValueType>( ValueType::Float );
				}
				return fail( "bool, uint, float[, float]" );
			case NodeOp::Gate:
				if ( args.size() != 3u || args[0] != ValueType::Bool || args[1] != ValueType::Bool ||
					 args[2] != ValueType::Bool )
					return fail( "bool, bool, bool" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::DoOnce:
				if ( args.size() != 2u || args[0] != ValueType::Bool || args[1] != ValueType::Bool )
					return fail( "bool, bool" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::Delay:
				if ( args.size() != 3u || args[0] != ValueType::Bool || args[1] != ValueType::Float ||
					 args[2] != ValueType::Float )
					return fail( "bool, float, float" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::Counter:
				if ( args.size() == 2u ) {
					if ( args[0] != ValueType::Bool || args[1] != ValueType::Bool )
						return fail( "bool, bool" );
					return graphOk<ValueType>( ValueType::Uint );
				}
				if ( args.size() == 3u ) {
					if ( args[0] != ValueType::Bool || args[1] != ValueType::Bool || args[2] != ValueType::Uint )
						return fail( "bool, bool, uint" );
					return graphOk<ValueType>( ValueType::Uint );
				}
				return fail( "bool, bool[, uint]" );
			case NodeOp::GetComponent:
				if ( args.size() != 1u || args[0] != ValueType::Uint )
					return fail( "uint" );
				return graphOk<ValueType>( ValueType::Float );
			case NodeOp::SetComponent:
			case NodeOp::EmitEvent:
			case NodeOp::PlayAnimTrigger:
				if ( args.size() != 3u || args[0] != ValueType::Bool || args[1] != ValueType::Uint ||
					 args[2] != ValueType::Float )
					return fail( "bool, uint, float" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::ApplyImpulse:
				if ( args.size() != 3u || args[0] != ValueType::Bool || args[1] != ValueType::Uint ||
					 args[2] != ValueType::Float3 )
					return fail( "bool, uint, float3" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::RaycastQuery:
				if ( args.size() != 3u || args[0] != ValueType::Float3 || args[1] != ValueType::Float3 ||
					 args[2] != ValueType::Float )
					return fail( "float3, float3, float" );
				return graphOk<ValueType>( ValueType::Bool );
			case NodeOp::CallScript:
				if ( args.empty() || args[0] != ValueType::Bool )
					return fail( "bool[, float|uint|bool...]" );
				for ( size_t i = 1u; i < args.size(); ++i ) {
					if ( args[i] != ValueType::Float && args[i] != ValueType::Uint && args[i] != ValueType::Bool )
						return fail( "bool, scalar arguments (float|uint|bool)" );
				}
				return graphOk<ValueType>( ValueType::Float );
			default:
				break;
		}
	}

	if ( op == NodeOp::And || op == NodeOp::Or || op == NodeOp::Not ) {
		for ( const ValueType t : args ) {
			if ( t != ValueType::Bool )
				return fail( "booleans" );
		}
		return graphOk<ValueType>( ValueType::Bool );
	}
	if ( op == NodeOp::Lt || op == NodeOp::Le || op == NodeOp::Gt || op == NodeOp::Ge || op == NodeOp::Eq ||
		 op == NodeOp::Ne ) {
		const bool okScalar = ( args[0] == args[1] ) &&
							  ( args[0] == ValueType::Float || args[0] == ValueType::Uint ||
								( ( op == NodeOp::Eq || op == NodeOp::Ne ) && args[0] == ValueType::Bool ) );
		if ( !okScalar )
			return fail( "matching scalars" );
		return graphOk<ValueType>( ValueType::Bool );
	}
	if ( op == NodeOp::Select ) {
		if ( args[0] != ValueType::Bool || args[1] != args[2] )
			return fail( "bool, T, T" );
		return graphOk<ValueType>( args[1] );
	}
	if ( op == NodeOp::Dot || op == NodeOp::X || op == NodeOp::Y || op == NodeOp::Z ) {
		for ( const ValueType t : args ) {
			if ( t != ValueType::Float3 )
				return fail( "vectors" );
		}
		return graphOk<ValueType>( ValueType::Float );
	}
	if ( op == NodeOp::Vec3 ) {
		for ( const ValueType t : args ) {
			if ( t != ValueType::Float )
				return fail( "three scalars" );
		}
		return graphOk<ValueType>( ValueType::Float3 );
	}
	if ( op == NodeOp::Add || op == NodeOp::Sub || op == NodeOp::Mul || op == NodeOp::Min || op == NodeOp::Max ||
		 op == NodeOp::Clamp ) {
		bool allUint = true;
		for ( const ValueType t : args ) {
			if ( t != ValueType::Uint ) {
				allUint = false;
				break;
			}
		}
		if ( allUint )
			return graphOk<ValueType>( ValueType::Uint );
	}
	bool hasVec3 = false;
	for ( const ValueType t : args ) {
		if ( t != ValueType::Float && t != ValueType::Float3 )
			return fail( "floats or float3" );
		if ( t == ValueType::Float3 )
			hasVec3 = true;
	}
	return graphOk<ValueType>( hasVec3 ? ValueType::Float3 : ValueType::Float );
}

[[nodiscard]] inline bool isZeroConst( const IrVal& v ) noexcept {
	if ( v.kind != IrValKind::Const )
		return false;
	switch ( v.type ) {
		case ValueType::Float:
			return v.constVal.f32 == 0.0f;
		case ValueType::Float3:
			return v.constVal.f32x3[0] == 0.0f && v.constVal.f32x3[1] == 0.0f && v.constVal.f32x3[2] == 0.0f;
		case ValueType::Uint:
			return v.constVal.u32 == 0u;
		case ValueType::Bool:
			return false;
	}
	return false;
}

[[nodiscard]] inline bool isOneConst( const IrVal& v ) noexcept {
	if ( v.kind != IrValKind::Const )
		return false;
	switch ( v.type ) {
		case ValueType::Float:
			return v.constVal.f32 == 1.0f;
		case ValueType::Float3:
			return v.constVal.f32x3[0] == 1.0f && v.constVal.f32x3[1] == 1.0f && v.constVal.f32x3[2] == 1.0f;
		case ValueType::Uint:
			return v.constVal.u32 == 1u;
		case ValueType::Bool:
			return false;
	}
	return false;
}

[[nodiscard]] inline bool isNegOneConst( const IrVal& v ) noexcept {
	if ( v.kind != IrValKind::Const )
		return false;
	switch ( v.type ) {
		case ValueType::Float:
			return v.constVal.f32 == -1.0f;
		case ValueType::Float3:
			return v.constVal.f32x3[0] == -1.0f && v.constVal.f32x3[1] == -1.0f && v.constVal.f32x3[2] == -1.0f;
		case ValueType::Uint:
		case ValueType::Bool:
			return false;
	}
	return false;
}

[[nodiscard]] inline IrVal makeZeroConst( ValueType t ) noexcept {
	switch ( t ) {
		case ValueType::Float:
			return IrVal::makeConst( LiteralValue::makeFloat( 0.0f ) );
		case ValueType::Float3:
			return IrVal::makeConst( LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f ) );
		case ValueType::Uint:
			return IrVal::makeConst( LiteralValue::makeUint( 0u ) );
		case ValueType::Bool:
			return IrVal::makeConst( LiteralValue::makeBool( false ) );
	}
	return IrVal::makeConst( LiteralValue::makeFloat( 0.0f ) );
}

[[nodiscard]] inline IrVal makeOneConst( ValueType t ) noexcept {
	switch ( t ) {
		case ValueType::Float:
			return IrVal::makeConst( LiteralValue::makeFloat( 1.0f ) );
		case ValueType::Float3:
			return IrVal::makeConst( LiteralValue::makeFloat3( 1.0f, 1.0f, 1.0f ) );
		case ValueType::Uint:
			return IrVal::makeConst( LiteralValue::makeUint( 1u ) );
		case ValueType::Bool:
			return IrVal::makeConst( LiteralValue::makeBool( true ) );
	}
	return IrVal::makeConst( LiteralValue::makeFloat( 1.0f ) );
}

[[nodiscard]] inline std::optional<IrVal> negateConst( const IrVal& v ) noexcept {
	if ( v.kind != IrValKind::Const )
		return std::nullopt;
	if ( v.type == ValueType::Float )
		return IrVal::makeConst( LiteralValue::makeFloat( -v.constVal.f32 ) );
	if ( v.type == ValueType::Float3 )
		return IrVal::makeConst(
			LiteralValue::makeFloat3( -v.constVal.f32x3[0], -v.constVal.f32x3[1], -v.constVal.f32x3[2] ) );
	return std::nullopt;
}

[[nodiscard]] inline float laneF32( const LiteralValue& lv, size_t lane ) noexcept {
	return ( lv.type == ValueType::Float3 ) ? lv.f32x3[lane] : lv.f32;
}

[[nodiscard]] inline std::optional<IrVal> safeReciprocalConst( const IrVal& v ) noexcept {
	if ( v.kind != IrValKind::Const )
		return std::nullopt;
	if ( v.type == ValueType::Float ) {
		const float c = v.constVal.f32;
		if ( std::fabs( c ) < 1e-30f || std::fabs( c ) > 1e30f )
			return std::nullopt;
		const float inv = 1.0f / c;
		if ( !std::isfinite( inv ) || inv == 0.0f )
			return std::nullopt;
		return IrVal::makeConst( LiteralValue::makeFloat( inv ) );
	}
	if ( v.type == ValueType::Float3 ) {
		std::array<float, 3> inv{};
		for ( size_t i = 0u; i < 3u; ++i ) {
			const float c = v.constVal.f32x3[i];
			if ( std::fabs( c ) < 1e-30f || std::fabs( c ) > 1e30f )
				return std::nullopt;
			inv[i] = 1.0f / c;
			if ( !std::isfinite( inv[i] ) || inv[i] == 0.0f )
				return std::nullopt;
		}
		return IrVal::makeConst( LiteralValue::makeFloat3( inv[0], inv[1], inv[2] ) );
	}
	return std::nullopt;
}

[[nodiscard]] inline std::optional<std::pair<IrVal, IrVal>>
constDifference( const IrVal& a, const IrVal& b, ValueType rtype ) noexcept {
	if ( a.kind != IrValKind::Const || b.kind != IrValKind::Const )
		return std::nullopt;
	if ( rtype == ValueType::Float ) {
		const float fa = a.constVal.f32;
		const float fb = b.constVal.f32;
		const float d = fb - fa;
		if ( !std::isfinite( d ) )
			return std::nullopt;
		return std::make_pair( IrVal::makeConst( LiteralValue::makeFloat( fa ) ),
							   IrVal::makeConst( LiteralValue::makeFloat( d ) ) );
	}
	std::array<float, 3> la{};
	std::array<float, 3> diff{};
	for ( size_t i = 0u; i < 3u; ++i ) {
		la[i] = laneF32( a.constVal, i );
		const float lb = laneF32( b.constVal, i );
		diff[i] = lb - la[i];
		if ( !std::isfinite( diff[i] ) )
			return std::nullopt;
	}
	return std::make_pair( IrVal::makeConst( LiteralValue::makeFloat3( la[0], la[1], la[2] ) ),
						   IrVal::makeConst( LiteralValue::makeFloat3( diff[0], diff[1], diff[2] ) ) );
}

[[nodiscard]] inline std::optional<std::pair<IrVal, IrVal>>
constInvSpan( const IrVal& lo, const IrVal& hi, ValueType rtype ) noexcept {
	if ( lo.kind != IrValKind::Const || hi.kind != IrValKind::Const )
		return std::nullopt;
	if ( rtype == ValueType::Float ) {
		const float fl = lo.constVal.f32;
		const float fh = hi.constVal.f32;
		const float span = fh - fl;
		if ( !std::isfinite( span ) || std::fabs( span ) < 1e-30f || std::fabs( span ) > 1e30f )
			return std::nullopt;
		const float inv = 1.0f / span;
		if ( !std::isfinite( inv ) || inv == 0.0f )
			return std::nullopt;
		return std::make_pair( IrVal::makeConst( LiteralValue::makeFloat( fl ) ),
							   IrVal::makeConst( LiteralValue::makeFloat( inv ) ) );
	}
	std::array<float, 3> ll{};
	std::array<float, 3> invs{};
	for ( size_t i = 0u; i < 3u; ++i ) {
		ll[i] = laneF32( lo.constVal, i );
		const float lh = laneF32( hi.constVal, i );
		const float span = lh - ll[i];
		if ( !std::isfinite( span ) || std::fabs( span ) < 1e-30f || std::fabs( span ) > 1e30f )
			return std::nullopt;
		invs[i] = 1.0f / span;
		if ( !std::isfinite( invs[i] ) || invs[i] == 0.0f )
			return std::nullopt;
	}
	return std::make_pair( IrVal::makeConst( LiteralValue::makeFloat3( ll[0], ll[1], ll[2] ) ),
						   IrVal::makeConst( LiteralValue::makeFloat3( invs[0], invs[1], invs[2] ) ) );
}

[[nodiscard]] inline std::optional<IrVal> foldConstantOp( NodeOp op, ValueType rtype,
														  const std::vector<IrVal>& args ) noexcept {
	if ( isGameplayNodeOp( op ) )
		return std::nullopt;
	if ( op == NodeOp::Select ) {
		if ( args[0].kind == IrValKind::Const )
			return args[0].constVal.b ? args[1] : args[2];
		return std::nullopt;
	}
	for ( const auto& a : args ) {
		if ( a.kind != IrValKind::Const )
			return std::nullopt;
	}

	if ( op == NodeOp::Vec3 ) {
		return IrVal::makeConst(
			LiteralValue::makeFloat3( args[0].constVal.f32, args[1].constVal.f32, args[2].constVal.f32 ) );
	}
	if ( op == NodeOp::X )
		return IrVal::makeConst( LiteralValue::makeFloat( args[0].constVal.f32x3[0] ) );
	if ( op == NodeOp::Y )
		return IrVal::makeConst( LiteralValue::makeFloat( args[0].constVal.f32x3[1] ) );
	if ( op == NodeOp::Z )
		return IrVal::makeConst( LiteralValue::makeFloat( args[0].constVal.f32x3[2] ) );
	if ( op == NodeOp::Dot ) {
		const auto& a = args[0].constVal.f32x3;
		const auto& b = args[1].constVal.f32x3;
		const float p0 = a[0] * b[0];
		const float p1 = a[1] * b[1];
		const float p2 = a[2] * b[2];
		const float s = ( p0 + p1 ) + p2;
		if ( !std::isfinite( s ) )
			return std::nullopt;
		return IrVal::makeConst( LiteralValue::makeFloat( s ) );
	}
	if ( op == NodeOp::Not )
		return IrVal::makeConst( LiteralValue::makeBool( !args[0].constVal.b ) );
	if ( op == NodeOp::And )
		return IrVal::makeConst( LiteralValue::makeBool( args[0].constVal.b && args[1].constVal.b ) );
	if ( op == NodeOp::Or )
		return IrVal::makeConst( LiteralValue::makeBool( args[0].constVal.b || args[1].constVal.b ) );

	if ( op == NodeOp::Lt || op == NodeOp::Le || op == NodeOp::Gt || op == NodeOp::Ge || op == NodeOp::Eq ||
		 op == NodeOp::Ne ) {
		auto cmpVals = [&]( auto a, auto b ) noexcept -> bool {
			switch ( op ) {
				case NodeOp::Lt:
					return a < b;
				case NodeOp::Le:
					return a <= b;
				case NodeOp::Gt:
					return a > b;
				case NodeOp::Ge:
					return a >= b;
				case NodeOp::Eq:
					return a == b;
				case NodeOp::Ne:
					return a != b;
				default:
					return false;
			}
		};
		if ( args[0].type == ValueType::Float )
			return IrVal::makeConst( LiteralValue::makeBool( cmpVals( args[0].constVal.f32, args[1].constVal.f32 ) ) );
		if ( args[0].type == ValueType::Uint )
			return IrVal::makeConst( LiteralValue::makeBool( cmpVals( args[0].constVal.u32, args[1].constVal.u32 ) ) );
		return IrVal::makeConst( LiteralValue::makeBool( cmpVals( args[0].constVal.b, args[1].constVal.b ) ) );
	}

	if ( rtype == ValueType::Uint ) {
		const uint32_t a = args[0].constVal.u32;
		const uint32_t b = args[1].constVal.u32;
		switch ( op ) {
			case NodeOp::Add:
				return IrVal::makeConst( LiteralValue::makeUint( static_cast<uint32_t>( a + b ) ) );
			case NodeOp::Sub:
				return IrVal::makeConst( LiteralValue::makeUint( static_cast<uint32_t>( a - b ) ) );
			case NodeOp::Mul:
				return IrVal::makeConst( LiteralValue::makeUint( static_cast<uint32_t>( a * b ) ) );
			case NodeOp::Min:
				return IrVal::makeConst( LiteralValue::makeUint( std::min( a, b ) ) );
			case NodeOp::Max:
				return IrVal::makeConst( LiteralValue::makeUint( std::max( a, b ) ) );
			case NodeOp::Clamp:
				return IrVal::makeConst(
					LiteralValue::makeUint( std::min( std::max( a, b ), args[2].constVal.u32 ) ) );
			default:
				return std::nullopt;
		}
	}

	const size_t width = ( rtype == ValueType::Float3 ) ? 3u : 1u;
	std::array<float, 3> out{ 0.0f, 0.0f, 0.0f };
	for ( size_t lane = 0u; lane < width; ++lane ) {
		const float a0 = laneF32( args[0].constVal, lane );
		const float a1 = ( args.size() > 1u ) ? laneF32( args[1].constVal, lane ) : 0.0f;
		const float a2 = ( args.size() > 2u ) ? laneF32( args[2].constVal, lane ) : 0.0f;
		float res = 0.0f;
		switch ( op ) {
			case NodeOp::Add:
				res = a0 + a1;
				break;
			case NodeOp::Sub:
				res = a0 - a1;
				break;
			case NodeOp::Mul:
				res = a0 * a1;
				break;
			case NodeOp::Div:
				if ( a1 == 0.0f )
					return std::nullopt;
				res = a0 / a1;
				break;
			case NodeOp::Neg:
				res = -a0;
				break;
			case NodeOp::Abs:
				res = std::fabs( a0 );
				break;
			case NodeOp::Min:
				res = std::fminf( a0, a1 );
				break;
			case NodeOp::Max:
				res = std::fmaxf( a0, a1 );
				break;
			case NodeOp::Clamp:
				res = std::fminf( std::fmaxf( a0, a1 ), a2 );
				break;
			case NodeOp::Sat:
				res = std::fminf( std::fmaxf( a0, 0.0f ), 1.0f );
				break;
			case NodeOp::Mix: {
				const float d = a1 - a0;
				if ( !std::isfinite( d ) )
					return std::nullopt;
				res = std::fmaf( d, a2, a0 );
				break;
			}
			case NodeOp::MixConst:
				res = std::fmaf( a1, a2, a0 );
				break;
			case NodeOp::Fma:
				res = std::fmaf( a0, a1, a2 );
				break;
			case NodeOp::Fms:
				res = std::fmaf( a0, a1, -a2 );
				break;
			case NodeOp::Fnma:
				res = std::fmaf( -a0, a1, a2 );
				break;
			case NodeOp::Smoothstep: {
				const float span = a1 - a0;
				if ( !std::isfinite( span ) || span == 0.0f )
					return std::nullopt;
				const float diff = a2 - a0;
				if ( !std::isfinite( diff ) )
					return std::nullopt;
				const float rawT = diff / span;
				if ( !std::isfinite( rawT ) )
					return std::nullopt;
				const float t = std::fminf( std::fmaxf( rawT, 0.0f ), 1.0f );
				res = ( t * t ) * std::fmaf( -2.0f, t, 3.0f );
				break;
			}
			case NodeOp::SmoothstepConst: {
				const float diff = a2 - a0;
				if ( !std::isfinite( diff ) )
					return std::nullopt;
				const float rawT = diff * a1;
				if ( !std::isfinite( rawT ) )
					return std::nullopt;
				const float t = std::fminf( std::fmaxf( rawT, 0.0f ), 1.0f );
				res = ( t * t ) * std::fmaf( -2.0f, t, 3.0f );
				break;
			}
			case NodeOp::Sqrt:
				if ( a0 < 0.0f )
					return std::nullopt;
				res = std::sqrtf( a0 );
				break;
			case NodeOp::Exp:
				res = std::expf( a0 );
				break;
			case NodeOp::Log:
				if ( a0 <= 0.0f )
					return std::nullopt;
				res = std::logf( a0 );
				break;
			case NodeOp::Sin:
				res = std::sinf( a0 );
				break;
			case NodeOp::Cos:
				res = std::cosf( a0 );
				break;
			case NodeOp::Floor:
				res = std::floorf( a0 );
				break;
			case NodeOp::Ceil:
				res = std::ceilf( a0 );
				break;
			case NodeOp::Round:
				res = std::roundf( a0 );
				break;
			case NodeOp::Pow:
				if ( a0 < 0.0f && a1 != std::truncf( a1 ) )
					return std::nullopt;
				if ( a0 == 0.0f && a1 <= 0.0f )
					return std::nullopt;
				res = std::powf( a0, a1 );
				break;
			default:
				return std::nullopt;
		}
		if ( !std::isfinite( res ) )
			return std::nullopt;
		out[lane] = ( res == 0.0f ) ? 0.0f : res;
	}
	if ( rtype == ValueType::Float3 )
		return IrVal::makeConst( LiteralValue::makeFloat3( out[0], out[1], out[2] ) );
	return IrVal::makeConst( LiteralValue::makeFloat( out[0] ) );
}

// ============================================================================
// Deterministic CSE Key Ordering & Batch Dead-Vector Pruner
// ============================================================================

struct CseKey {
	NodeOp op = NodeOp::Add;
	ValueType type = ValueType::Float;
	std::vector<IrVal> canonArgs{};

	[[nodiscard]] bool operator<( const CseKey& o ) const noexcept {
		if ( op != o.op )
			return static_cast<uint8_t>( op ) < static_cast<uint8_t>( o.op );
		if ( type != o.type )
			return static_cast<uint8_t>( type ) < static_cast<uint8_t>( o.type );
		if ( canonArgs.size() != o.canonArgs.size() )
			return canonArgs.size() < o.canonArgs.size();
		for ( size_t i = 0u; i < canonArgs.size(); ++i ) {
			if ( canonArgs[i].keyLess( o.canonArgs[i] ) )
				return true;
			if ( o.canonArgs[i].keyLess( canonArgs[i] ) )
				return false;
		}
		return false;
	}
};

struct IrValLess {
	[[nodiscard]] bool operator()( const IrVal& a, const IrVal& b ) const noexcept { return a.keyLess( b ); }
};

[[nodiscard]] inline bool isIdentStartChar( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalpha( u ) != 0 || ch == '_';
}

[[nodiscard]] inline bool isIdentBodyChar( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalnum( u ) != 0 || ch == '_';
}

// Equivalent to compile.py::_without_unread: removes unused local `const <type> <name> = ...;`
// declarations in NEON/SIMD batch bodies in a single reverse pass.
[[nodiscard]] inline std::vector<std::string> pruneUnreadBatchLines( const std::vector<std::string>& body ) {
	std::unordered_set<std::string> read;
	std::vector<std::string> kept;
	kept.reserve( body.size() );

	auto scanTokens = [&]( std::string_view slice ) {
		const size_t n = slice.size();
		size_t i = 0u;
		while ( i < n ) {
			if ( isIdentStartChar( slice[i] ) ) {
				const bool precededByDotOrWord =
					( i > 0u ) && ( slice[i - 1u] == '.' || isIdentBodyChar( slice[i - 1u] ) );
				size_t j = i + 1u;
				while ( j < n && isIdentBodyChar( slice[j] ) )
					++j;
				if ( !precededByDotOrWord )
					read.emplace( slice.substr( i, j - i ) );
				i = j;
			} else {
				++i;
			}
		}
	};

	for ( auto it = body.rbegin(); it != body.rend(); ++it ) {
		const std::string_view row( *it );
		size_t p = 0u;
		while ( p < row.size() && row[p] == ' ' )
			++p;
		std::string_view declaredVar;
		size_t rhsStart = 0u;
		if ( row.substr( p ).starts_with( "const " ) ) {
			size_t q = p + 6u;
			const size_t typeStart = q;
			while ( q < row.size() && isIdentBodyChar( row[q] ) )
				++q;
			if ( q > typeStart && q < row.size() && row[q] == ' ' ) {
				++q;
				const size_t nameStart = q;
				while ( q < row.size() && isIdentBodyChar( row[q] ) )
					++q;
				if ( q > nameStart ) {
					const std::string_view candidate = row.substr( nameStart, q - nameStart );
					if ( q < row.size() && row[q] == '[' ) {
						++q;
						while ( q < row.size() && std::isdigit( static_cast<unsigned char>( row[q] ) ) )
							++q;
						if ( q < row.size() && row[q] == ']' )
							++q;
					}
					if ( row.substr( q ).starts_with( " = " ) ) {
						declaredVar = candidate;
						rhsStart = q + 3u;
					}
				}
			}
		}

		if ( !declaredVar.empty() ) {
			const std::string varKey( declaredVar );
			if ( !read.contains( varKey ) )
				continue;
			read.erase( varKey );
			scanTokens( row.substr( rhsStart ) );
			kept.push_back( *it );
		} else {
			scanTokens( row );
			kept.push_back( *it );
		}
	}
	std::reverse( kept.begin(), kept.end() );
	return kept;
}

[[nodiscard]] inline std::string normalizeUnitToken( std::string_view raw ) {
	if ( raw.empty() || raw == "dimensionless" || raw == "unitless" || raw == "1" )
		return "1";
	return std::string( raw );
}

[[nodiscard]] inline bool isValidUnitToken( std::string_view raw ) noexcept {
	if ( raw.empty() || raw.size() > 32u )
		return false;
	for ( const char ch : raw ) {
		const unsigned char u = static_cast<unsigned char>( ch );
		if ( std::isalnum( u ) || ch == '_' || ch == '/' || ch == '*' || ch == '^' || ch == '-' )
			continue;
		return false;
	}
	return true;
}

} // namespace compiler_detail

// ============================================================================
// Pure C++20 GraphCompiler
// ============================================================================

class GraphCompiler {
	GraphCompilerConfig cfg_{};

	// --- Parse & Validate Port Argument ---
	[[nodiscard]] GraphResult<PortArg> parsePortArg( const engine::core::ConfigValue& val,
													 std::string_view context ) const {
		PortArg out{};
		if ( val.isString() ) {
			const std::string& s = val.asString();
			const auto idErr = compiler_detail::validateGraphIdentifier( s, cfg_.maxIdentifierLength );
			if ( idErr != CompileErrorCode::None ) {
				return graphErr<PortArg>( CompileError::make(
					idErr,
					"invalid port reference '" + s + "' in " + std::string( context ),
					std::string( context ),
					std::string( context ),
					val.line(),
					val.column() ) );
			}
			out.isPortRef = true;
			out.portName = s;
			return graphOk<PortArg>( std::move( out ) );
		}
		if ( val.isBool() ) {
			out.literal = LiteralValue::makeBool( val.asBool() );
			return graphOk<PortArg>( std::move( out ) );
		}
		if ( val.isObject() ) {
			const auto& obj = val.asObject();
			const auto* uintVal = obj.find( "uint" );
			if ( obj.size() != 1u || uintVal == nullptr || !uintVal->isInt() ) {
				return graphErr<PortArg>( CompileError::make(
					CompileErrorCode::SchemaError,
					"invalid uint literal object in " + std::string( context ),
					std::string( context ),
					std::string( context ),
					val.line(),
					val.column() ) );
			}
			const int64_t raw = uintVal->asInt();
			if ( raw < 0 || raw > static_cast<int64_t>( std::numeric_limits<uint32_t>::max() ) ) {
				return graphErr<PortArg>( CompileError::make(
					CompileErrorCode::InvalidRange,
					"uint literal out of [0, 2^32-1] range in " + std::string( context ),
					std::string( context ),
					std::string( context ),
					uintVal->line(),
					uintVal->column() ) );
			}
			out.literal = LiteralValue::makeUint( static_cast<uint32_t>( raw ) );
			return graphOk<PortArg>( std::move( out ) );
		}
		if ( val.isNumber() ) {
			const double raw = val.asNumber();
			const auto fOpt = compiler_detail::strictToF32( raw, true );
			if ( !fOpt.has_value() ) {
				return graphErr<PortArg>( CompileError::make(
					CompileErrorCode::FloatOverflowOrUnderflow,
					"float literal overflow, underflow, or non-finite in " + std::string( context ),
					std::string( context ),
					std::string( context ),
					val.line(),
					val.column() ) );
			}
			out.literal = LiteralValue::makeFloat( *fOpt );
			out.rawNumericValue = raw;
			out.isNumericLiteral = true;
			return graphOk<PortArg>( std::move( out ) );
		}
		return graphErr<PortArg>( CompileError::make(
			CompileErrorCode::TypeMismatch,
			"expected port identifier or literal value in " + std::string( context ),
			std::string( context ),
			std::string( context ),
			val.line(),
			val.column() ) );
	}

	// --- Recursive Topological Resolver, Cycle Detector & Type Checker ---
	[[nodiscard]] GraphResult<ValueType> resolvePortArg( const PortArg& arg, GraphAst& ast,
														 std::vector<std::string>& stack ) const {
		if ( !arg.isPortRef )
			return graphOk<ValueType>( arg.literal.type );

		const std::string& port = arg.portName;
		if ( const auto it = ast.allPortTypes.find( port ); it != ast.allPortTypes.end() )
			return graphOk<ValueType>( it->second );

		const auto nodeIt = ast.nodeIndexById.find( port );
		if ( nodeIt == ast.nodeIndexById.end() ) {
			const std::string consumer = stack.empty() ? std::string( "output" ) : stack.back();
			return graphErr<ValueType>( CompileError::make(
				CompileErrorCode::MissingSource,
				"missing source '" + port + "' for " + consumer,
				consumer ) );
		}
		if ( std::find( stack.begin(), stack.end(), port ) != stack.end() ) {
			std::string cyclePath;
			for ( const auto& s : stack ) {
				cyclePath += s;
				cyclePath += " -> ";
			}
			cyclePath += port;
			return graphErr<ValueType>( CompileError::make(
				CompileErrorCode::CycleDetected,
				"cycle " + cyclePath,
				port ) );
		}
		if ( stack.size() >= cfg_.maxDependencyDepth ) {
			return graphErr<ValueType>( CompileError::make(
				CompileErrorCode::DependencyDepthExceeded,
				"dependency chain too long at " + port,
				port ) );
		}

		const NodeDecl& node = ast.nodes[nodeIt->second];
		stack.push_back( port );
		std::vector<ValueType> argTypes;
		argTypes.reserve( node.args.size() );
		uint32_t maxArgDepth = 0u;
		for ( const auto& childArg : node.args ) {
			auto res = resolvePortArg( childArg, ast, stack );
			if ( !res )
				return res;
			argTypes.push_back( res.value() );
			if ( childArg.isPortRef ) {
				if ( const auto dit = ast.depth.find( childArg.portName ); dit != ast.depth.end() )
					maxArgDepth = std::max( maxArgDepth, dit->second );
			}
		}
		stack.pop_back();

		auto inferred = compiler_detail::inferResultType( node.op, argTypes, port );
		if ( !inferred )
			return inferred;

		if ( node.op == NodeOp::Smoothstep || node.op == NodeOp::Clamp ) {
			const PortArg& lowerArg = ( node.op == NodeOp::Smoothstep ) ? node.args[0] : node.args[1];
			const PortArg& upperArg = ( node.op == NodeOp::Smoothstep ) ? node.args[1] : node.args[2];
			if ( lowerArg.isNumericLiteral && upperArg.isNumericLiteral ) {
				const bool validRange = ( node.op == NodeOp::Smoothstep )
											? ( lowerArg.rawNumericValue < upperArg.rawNumericValue )
											: ( lowerArg.rawNumericValue <= upperArg.rawNumericValue );
				if ( !validRange ) {
					return graphErr<ValueType>( CompileError::make(
						CompileErrorCode::InvalidRange,
						port + " invalid range",
						port,
						{},
						node.line,
						node.column ) );
				}
			}
		}
		if ( node.op == NodeOp::Div && node.args[1].isNumericLiteral && node.args[1].rawNumericValue == 0.0 ) {
			return graphErr<ValueType>( CompileError::make(
				CompileErrorCode::ZeroDivisor,
				port + " zero divisor",
				port,
				{},
				node.line,
				node.column ) );
		}

		ast.allPortTypes.emplace( port, inferred.value() );
		ast.depth.emplace( port, 1u + maxArgDepth );
		ast.topologicalOrder.push_back( port );
		return inferred;
	}

	// --- Optional Physical Unit Dimensional Validation ---
	[[nodiscard]] GraphResult<engine::fx::Unit> validateUnits( GraphAst& ast ) const {
		if ( ast.portUnits.empty() )
			return graphOk<engine::fx::Unit>( engine::fx::Unit{} );

		std::unordered_set<std::string> knownNames;
		for ( const auto& [k, _] : ast.inputs )
			knownNames.insert( k );
		for ( const auto& s : ast.states )
			knownNames.insert( s.id );
		for ( const auto& s : ast.springs )
			knownNames.insert( s.id );
		for ( const auto& n : ast.nodes )
			knownNames.insert( n.id );
		for ( const auto& [k, _] : ast.outputs )
			knownNames.insert( k );

		for ( const auto& [k, unit] : ast.portUnits ) {
			if ( !knownNames.contains( k ) ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::UnitMismatch,
					"unit declared for unknown port '" + k + "'",
					k ) );
			}
			if ( !compiler_detail::isValidUnitToken( unit ) ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::UnitMismatch,
					"invalid unit token '" + unit + "' at '" + k + "'",
					k ) );
			}
		}

		std::unordered_map<std::string, std::string> inferredUnits;
		for ( const auto& [k, u] : ast.portUnits )
			inferredUnits[k] = compiler_detail::normalizeUnitToken( u );

		auto argUnit = [&]( const PortArg& a ) -> std::string {
			if ( !a.isPortRef )
				return "1";
			if ( const auto it = inferredUnits.find( a.portName ); it != inferredUnits.end() )
				return it->second;
			return "1";
		};

		for ( const auto& nid : ast.topologicalOrder ) {
			const NodeDecl& node = ast.nodes[ast.nodeIndexById.at( nid )];
			std::vector<std::string> au;
			au.reserve( node.args.size() );
			for ( const auto& a : node.args )
				au.push_back( argUnit( a ) );

			std::string resultUnit = "1";
			auto requireSameDim = [&]( const std::string& u1, const std::string& u2,
									   std::string_view what ) -> GraphResult<std::string> {
				if ( u1 != "1" && u2 != "1" && u1 != u2 ) {
					return graphErr<std::string>( CompileError::make(
						CompileErrorCode::UnitMismatch,
						nid + " (" + std::string( nodeOpName( node.op ) ) + ") " + std::string( what ) +
							" unit mismatch: '" + u1 + "' vs '" + u2 + "'",
						nid,
						{},
						node.line,
						node.column ) );
				}
				return graphOk<std::string>( u1 != "1" ? u1 : u2 );
			};

			switch ( node.op ) {
				case NodeOp::Add:
				case NodeOp::Sub:
				case NodeOp::Min:
				case NodeOp::Max: {
					auto u = requireSameDim( au[0], au[1], "operands" );
					if ( !u )
						return graphErr<engine::fx::Unit>( std::move( u ).error() );
					resultUnit = u.value();
					break;
				}
				case NodeOp::Lt:
				case NodeOp::Le:
				case NodeOp::Gt:
				case NodeOp::Ge:
				case NodeOp::Eq:
				case NodeOp::Ne: {
					auto u = requireSameDim( au[0], au[1], "comparison" );
					if ( !u )
						return graphErr<engine::fx::Unit>( std::move( u ).error() );
					resultUnit = "1";
					break;
				}
				case NodeOp::Select: {
					auto u = requireSameDim( au[1], au[2], "branches" );
					if ( !u )
						return graphErr<engine::fx::Unit>( std::move( u ).error() );
					resultUnit = u.value();
					break;
				}
				case NodeOp::Clamp: {
					auto u01 = requireSameDim( au[0], au[1], "bounds" );
					if ( !u01 )
						return graphErr<engine::fx::Unit>( std::move( u01 ).error() );
					auto u02 = requireSameDim( u01.value(), au[2], "bounds" );
					if ( !u02 )
						return graphErr<engine::fx::Unit>( std::move( u02 ).error() );
					resultUnit = u02.value();
					break;
				}
				case NodeOp::Mix: {
					auto u = requireSameDim( au[0], au[1], "endpoints" );
					if ( !u )
						return graphErr<engine::fx::Unit>( std::move( u ).error() );
					if ( au[2] != "1" ) {
						return graphErr<engine::fx::Unit>( CompileError::make(
							CompileErrorCode::UnitMismatch,
							nid + " (mix) blend weight must be dimensionless, got '" + au[2] + "'",
							nid,
							{},
							node.line,
							node.column ) );
					}
					resultUnit = u.value();
					break;
				}
				case NodeOp::Smoothstep: {
					auto u01 = requireSameDim( au[0], au[1], "edges" );
					if ( !u01 )
						return graphErr<engine::fx::Unit>( std::move( u01 ).error() );
					auto u02 = requireSameDim( u01.value(), au[2], "value" );
					if ( !u02 )
						return graphErr<engine::fx::Unit>( std::move( u02 ).error() );
					resultUnit = "1";
					break;
				}
				case NodeOp::Sin:
				case NodeOp::Cos: {
					if ( au[0] != "1" && au[0] != "rad" ) {
						return graphErr<engine::fx::Unit>( CompileError::make(
							CompileErrorCode::UnitMismatch,
							nid + " (" + std::string( nodeOpName( node.op ) ) +
								") expects 'rad' or dimensionless input, got '" + au[0] + "'",
							nid,
							{},
							node.line,
							node.column ) );
					}
					resultUnit = "1";
					break;
				}
				case NodeOp::Exp:
				case NodeOp::Log: {
					if ( au[0] != "1" ) {
						return graphErr<engine::fx::Unit>( CompileError::make(
							CompileErrorCode::UnitMismatch,
							nid + " (" + std::string( nodeOpName( node.op ) ) +
								") expects dimensionless input, got '" + au[0] + "'",
							nid,
							{},
							node.line,
							node.column ) );
					}
					resultUnit = "1";
					break;
				}
				case NodeOp::Vec3: {
					auto u01 = requireSameDim( au[0], au[1], "components" );
					if ( !u01 )
						return graphErr<engine::fx::Unit>( std::move( u01 ).error() );
					auto u02 = requireSameDim( u01.value(), au[2], "components" );
					if ( !u02 )
						return graphErr<engine::fx::Unit>( std::move( u02 ).error() );
					resultUnit = u02.value();
					break;
				}
				case NodeOp::Abs:
				case NodeOp::Neg:
				case NodeOp::Floor:
				case NodeOp::Ceil:
				case NodeOp::Round:
				case NodeOp::X:
				case NodeOp::Y:
				case NodeOp::Z:
					resultUnit = au[0];
					break;
				case NodeOp::Div:
					if ( au[0] != "1" && au[0] == au[1] )
						resultUnit = "1";
					else if ( au[1] == "1" )
						resultUnit = au[0];
					break;
				case NodeOp::Mul:
					if ( au[0] == "1" )
						resultUnit = au[1];
					else if ( au[1] == "1" )
						resultUnit = au[0];
					break;
				default:
					resultUnit = "1";
					break;
			}

			if ( const auto declIt = ast.portUnits.find( nid ); declIt != ast.portUnits.end() ) {
				const std::string declared = compiler_detail::normalizeUnitToken( declIt->second );
				if ( resultUnit != "1" && declared != "1" && resultUnit != declared ) {
					return graphErr<engine::fx::Unit>( CompileError::make(
						CompileErrorCode::UnitMismatch,
						nid + " declared unit '" + declared + "' conflicts with inferred unit '" + resultUnit + "'",
						nid,
						{},
						node.line,
						node.column ) );
				}
				inferredUnits[nid] = declared;
			} else {
				inferredUnits[nid] = resultUnit;
			}
		}

		for ( const auto& [ok, ov] : ast.outputs ) {
			if ( const auto declIt = ast.portUnits.find( ok ); declIt != ast.portUnits.end() ) {
				const std::string declared = compiler_detail::normalizeUnitToken( declIt->second );
				const std::string actual = argUnit( ov );
				if ( declared != "1" && actual != "1" && declared != actual ) {
					return graphErr<engine::fx::Unit>( CompileError::make(
						CompileErrorCode::UnitMismatch,
						"output '" + ok + "' declared unit '" + declared + "' conflicts with source unit '" + actual +
							"'",
						ok ) );
				}
			}
		}

		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// ========================================================================
	// Multi-Pass SSA IR Lowering & Optimization Engine
	// ========================================================================

	[[nodiscard]] SsaProgram buildAndOptimizeIr( const GraphAst& ast ) const {
		SsaProgram ssa{};
		ssa.hasGameplayExecNodes = ast.hasGameplayExecNodes;
		std::unordered_map<std::string, int32_t> inputIndex;
		for ( size_t i = 0u; i < ast.inputs.size(); ++i )
			inputIndex.emplace( ast.inputs[i].first, static_cast<int32_t>( i ) );
		std::unordered_map<std::string, int32_t> stateIndex;
		for ( size_t i = 0u; i < ast.states.size(); ++i )
			stateIndex.emplace( ast.states[i].id, static_cast<int32_t>( i ) );
		std::unordered_map<std::string, int32_t> springIndex;
		for ( size_t i = 0u; i < ast.springs.size(); ++i )
			springIndex.emplace( ast.springs[i].id, static_cast<int32_t>( i ) );

		std::unordered_map<std::string, IrVal> origin;
		auto argToIrVal = [&]( const PortArg& arg ) -> IrVal {
			if ( !arg.isPortRef )
				return IrVal::makeConst( arg.literal );
			if ( const auto it = inputIndex.find( arg.portName ); it != inputIndex.end() )
				return IrVal::makePort( IrPortKind::Input, arg.portName, ast.inputs[static_cast<size_t>( it->second )].second,
										it->second );
			if ( const auto it = stateIndex.find( arg.portName ); it != stateIndex.end() )
				return IrVal::makePort( IrPortKind::State, arg.portName, ValueType::Float, it->second );
			if ( const auto it = springIndex.find( arg.portName ); it != springIndex.end() )
				return IrVal::makePort( IrPortKind::Spring, arg.portName, ValueType::Float, it->second );
			return origin.at( arg.portName );
		};

		std::vector<uint32_t> irOrder;
		irOrder.reserve( ast.topologicalOrder.size() );
		ssa.nodes.reserve( ast.topologicalOrder.size() + 16u );

		for ( size_t idx = 0u; idx < ast.topologicalOrder.size(); ++idx ) {
			const std::string& k = ast.topologicalOrder[idx];
			const NodeDecl& nd = ast.nodes[ast.nodeIndexById.at( k )];
			IrNode irn{};
			irn.irId = static_cast<uint32_t>( idx );
			irn.name = k;
			irn.op = nd.op;
			irn.type = ast.allPortTypes.at( k );
			irn.params = nd.params;
			if ( isStatefulGameplayOp( nd.op ) ) {
				irn.hasGameplayState = true;
				irn.gameplayStateIndex = ssa.gameplayStateCount++;
			}
			irn.args.reserve( nd.args.size() );
			for ( const auto& a : nd.args )
				irn.args.push_back( argToIrVal( a ) );
			ssa.nodes.push_back( std::move( irn ) );
			irOrder.push_back( static_cast<uint32_t>( idx ) );
			origin.emplace( k, IrVal::makeRef( static_cast<uint32_t>( idx ), ast.allPortTypes.at( k ) ) );
		}

		ssa.outputs.reserve( ast.outputs.size() );
		for ( const auto& [ok, ov] : ast.outputs )
			ssa.outputs.emplace_back( ok, argToIrVal( ov ) );

		ssa.events.reserve( ast.events.size() );
		for ( const auto& ev : ast.events ) {
			IrEvent iev{};
			iev.id = ev.id;
			iev.typeName = ev.typeName;
			iev.when = argToIrVal( ev.when );
			iev.fields.reserve( ev.fields.size() );
			for ( const auto& [fk, fv] : ev.fields )
				iev.fields.emplace_back( fk, argToIrVal( fv ) );
			ssa.events.push_back( std::move( iev ) );
		}

		IrOptStats& stats = ssa.stats;
		stats.originalNodes = static_cast<uint32_t>( ast.topologicalOrder.size() );

		auto resolveVal = []( IrVal v, const std::unordered_map<uint32_t, IrVal>& repl ) -> IrVal {
			while ( v.kind == IrValKind::Ref ) {
				const auto it = repl.find( v.irId );
				if ( it == repl.end() )
					break;
				v = it->second;
			}
			return v;
		};

		enum class SimplifyKind : uint8_t { None, Replace, Rewrite };
		struct SimplifyAction {
			SimplifyKind kind = SimplifyKind::None;
			IrVal replacement{};
			NodeOp newOp = NodeOp::Add;
			std::vector<IrVal> newArgs{};
		};

		auto simplifyNode = [&]( const IrNode& node ) -> SimplifyAction {
			const NodeOp op = node.op;
			if ( isGameplayNodeOp( op ) )
				return SimplifyAction{};
			const ValueType rtype = node.type;
			const auto& args = node.args;

			if ( cfg_.enableConstantFolding ) {
				if ( auto folded = compiler_detail::foldConstantOp( op, rtype, args ) ) {
					++stats.folded;
					return SimplifyAction{ SimplifyKind::Replace, std::move( *folded ), NodeOp::Add, {} };
				}
			}

			if ( !cfg_.enableAlgebraicSimplification )
				return SimplifyAction{};

			auto replaceWith = [&]( IrVal v ) {
				++stats.simplified;
				return SimplifyAction{ SimplifyKind::Replace, std::move( v ), NodeOp::Add, {} };
			};
			auto rewriteAs = [&]( NodeOp newOp, std::vector<IrVal> newArgs, bool countAsFold = false ) {
				if ( countAsFold )
					++stats.folded;
				else
					++stats.simplified;
				return SimplifyAction{ SimplifyKind::Rewrite, {}, newOp, std::move( newArgs ) };
			};

			switch ( op ) {
				case NodeOp::Add: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( compiler_detail::isZeroConst( a ) && b.type == rtype )
						return replaceWith( b );
					if ( compiler_detail::isZeroConst( b ) && a.type == rtype )
						return replaceWith( a );
					break;
				}
				case NodeOp::Sub: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( compiler_detail::isZeroConst( b ) && a.type == rtype )
						return replaceWith( a );
					if ( compiler_detail::isZeroConst( a ) &&
						 ( rtype == ValueType::Float || rtype == ValueType::Float3 ) && b.type == rtype )
						return rewriteAs( NodeOp::Neg, { b } );
					if ( a.keyEquals( b ) )
						return replaceWith( compiler_detail::makeZeroConst( rtype ) );
					break;
				}
				case NodeOp::Mul: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( compiler_detail::isZeroConst( a ) || compiler_detail::isZeroConst( b ) )
						return replaceWith( compiler_detail::makeZeroConst( rtype ) );
					if ( compiler_detail::isOneConst( a ) && b.type == rtype )
						return replaceWith( b );
					if ( compiler_detail::isOneConst( b ) && a.type == rtype )
						return replaceWith( a );
					if ( compiler_detail::isNegOneConst( a ) &&
						 ( rtype == ValueType::Float || rtype == ValueType::Float3 ) && b.type == rtype )
						return rewriteAs( NodeOp::Neg, { b } );
					if ( compiler_detail::isNegOneConst( b ) &&
						 ( rtype == ValueType::Float || rtype == ValueType::Float3 ) && a.type == rtype )
						return rewriteAs( NodeOp::Neg, { a } );
					break;
				}
				case NodeOp::Div: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( compiler_detail::isOneConst( b ) && a.type == rtype )
						return replaceWith( a );
					if ( compiler_detail::isNegOneConst( b ) &&
						 ( rtype == ValueType::Float || rtype == ValueType::Float3 ) && a.type == rtype )
						return rewriteAs( NodeOp::Neg, { a } );
					if ( auto inv = compiler_detail::safeReciprocalConst( b ) )
						return rewriteAs( NodeOp::Mul, { a, *inv } );
					break;
				}
				case NodeOp::Neg: {
					const auto& a = args[0];
					if ( a.kind == IrValKind::Ref && ssa.nodes[a.irId].op == NodeOp::Neg )
						return replaceWith( ssa.nodes[a.irId].args[0] );
					break;
				}
				case NodeOp::Not: {
					const auto& a = args[0];
					if ( a.kind == IrValKind::Ref && ssa.nodes[a.irId].op == NodeOp::Not )
						return replaceWith( ssa.nodes[a.irId].args[0] );
					break;
				}
				case NodeOp::Select: {
					const auto& c = args[0];
					const auto& a = args[1];
					const auto& b = args[2];
					if ( c.kind == IrValKind::Const )
						return replaceWith( c.constVal.b ? a : b );
					if ( a.keyEquals( b ) )
						return replaceWith( a );
					break;
				}
				case NodeOp::And: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( a.kind == IrValKind::Const )
						return replaceWith( a.constVal.b ? b : IrVal::makeConst( LiteralValue::makeBool( false ) ) );
					if ( b.kind == IrValKind::Const )
						return replaceWith( b.constVal.b ? a : IrVal::makeConst( LiteralValue::makeBool( false ) ) );
					if ( a.keyEquals( b ) )
						return replaceWith( a );
					break;
				}
				case NodeOp::Or: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( a.kind == IrValKind::Const )
						return replaceWith( a.constVal.b ? IrVal::makeConst( LiteralValue::makeBool( true ) ) : b );
					if ( b.kind == IrValKind::Const )
						return replaceWith( b.constVal.b ? IrVal::makeConst( LiteralValue::makeBool( true ) ) : a );
					if ( a.keyEquals( b ) )
						return replaceWith( a );
					break;
				}
				case NodeOp::Min:
				case NodeOp::Max: {
					const auto& a = args[0];
					const auto& b = args[1];
					if ( a.keyEquals( b ) && a.type == rtype )
						return replaceWith( a );
					break;
				}
				case NodeOp::Clamp: {
					const auto& lo = args[1];
					const auto& hi = args[2];
					if ( lo.keyEquals( hi ) && lo.kind == IrValKind::Const && lo.type == rtype )
						return replaceWith( lo );
					break;
				}
				case NodeOp::Sat: {
					const auto& a = args[0];
					if ( a.kind == IrValKind::Ref && ssa.nodes[a.irId].op == NodeOp::Sat )
						return replaceWith( a );
					break;
				}
				case NodeOp::X:
				case NodeOp::Y:
				case NodeOp::Z: {
					const auto& a = args[0];
					if ( a.kind == IrValKind::Ref && ssa.nodes[a.irId].op == NodeOp::Vec3 ) {
						const size_t laneIdx = ( op == NodeOp::X ) ? 0u : ( ( op == NodeOp::Y ) ? 1u : 2u );
						return replaceWith( ssa.nodes[a.irId].args[laneIdx] );
					}
					break;
				}
				case NodeOp::Mix: {
					const auto& a = args[0];
					const auto& b = args[1];
					const auto& t = args[2];
					if ( a.keyEquals( b ) && a.type == rtype )
						return replaceWith( a );
					if ( compiler_detail::isZeroConst( t ) && a.type == rtype )
						return replaceWith( a );
					if ( compiler_detail::isOneConst( t ) && b.type == rtype )
						return replaceWith( b );
					if ( a.kind == IrValKind::Const && b.kind == IrValKind::Const ) {
						if ( auto diffPair = compiler_detail::constDifference( a, b, rtype ) ) {
							const auto& [aTyped, delta] = *diffPair;
							if ( compiler_detail::isZeroConst( delta ) ) {
								++stats.folded;
								return SimplifyAction{ SimplifyKind::Replace, aTyped, NodeOp::Add, {} };
							}
							if ( compiler_detail::isZeroConst( aTyped ) )
								return rewriteAs( NodeOp::Mul, { delta, t }, true );
							return rewriteAs( NodeOp::MixConst, { aTyped, delta, t }, true );
						}
					}
					break;
				}
				case NodeOp::MixConst: {
					const auto& aTyped = args[0];
					const auto& delta = args[1];
					const auto& t = args[2];
					if ( compiler_detail::isZeroConst( t ) || compiler_detail::isZeroConst( delta ) )
						return replaceWith( aTyped );
					break;
				}
				case NodeOp::Smoothstep: {
					const auto& lo = args[0];
					const auto& hi = args[1];
					const auto& x = args[2];
					if ( lo.kind == IrValKind::Const && hi.kind == IrValKind::Const ) {
						if ( auto invPair = compiler_detail::constInvSpan( lo, hi, rtype ) )
							return rewriteAs( NodeOp::SmoothstepConst, { invPair->first, invPair->second, x }, true );
					}
					break;
				}
				default:
					break;
			}
			return SimplifyAction{};
		};

		// Fixed-point pass: Constant Folding + Algebraic Simplification + Structural CSE
		for ( uint32_t iter = 0u; iter < cfg_.maxOptimizerIterations; ++iter ) {
			bool changed = false;
			std::unordered_map<uint32_t, IrVal> repl;
			std::map<compiler_detail::CseKey, uint32_t> cseTable;
			std::vector<uint32_t> newOrder;
			newOrder.reserve( irOrder.size() );

			for ( const uint32_t irId : irOrder ) {
				IrNode& node = ssa.nodes[irId];
				for ( auto& a : node.args ) {
					const IrVal next = resolveVal( a, repl );
					if ( !next.keyEquals( a ) ) {
						a = next;
						changed = true;
					}
				}

				const SimplifyAction action = simplifyNode( node );
				if ( action.kind == SimplifyKind::Replace ) {
					changed = true;
					repl.emplace( irId, resolveVal( action.replacement, repl ) );
					continue;
				}
				if ( action.kind == SimplifyKind::Rewrite ) {
					changed = true;
					node.op = action.newOp;
					node.args.clear();
					node.args.reserve( action.newArgs.size() );
					for ( const auto& a : action.newArgs )
						node.args.push_back( resolveVal( a, repl ) );
					if ( cfg_.enableConstantFolding ) {
						if ( auto folded = compiler_detail::foldConstantOp( node.op, node.type, node.args ) ) {
							++stats.folded;
							repl.emplace( irId, std::move( *folded ) );
							continue;
						}
					}
				}

				if ( cfg_.enableCse && !isGameplayNodeOp( node.op ) ) {
					compiler_detail::CseKey key{ node.op, node.type, node.args };
					if ( isCommutativeOp( node.op ) )
						std::sort( key.canonArgs.begin(), key.canonArgs.end(), compiler_detail::IrValLess{} );
					if ( const auto prevIt = cseTable.find( key ); prevIt != cseTable.end() ) {
						++stats.cseEliminated;
						repl.emplace( irId, IrVal::makeRef( prevIt->second, node.type ) );
						changed = true;
						continue;
					}
					cseTable.emplace( std::move( key ), irId );
				}
				newOrder.push_back( irId );
			}

			if ( !repl.empty() ) {
				for ( auto& [_, v] : origin )
					v = resolveVal( v, repl );
				for ( auto& [_, v] : ssa.outputs )
					v = resolveVal( v, repl );
				for ( auto& ev : ssa.events ) {
					ev.when = resolveVal( ev.when, repl );
					for ( auto& [_, fv] : ev.fields )
						fv = resolveVal( fv, repl );
				}
			}
			irOrder = std::move( newOrder );
			if ( !changed )
				break;
		}

		auto markReachable = [&]( const std::vector<IrVal>& roots ) -> std::unordered_set<uint32_t> {
			std::unordered_set<uint32_t> live;
			std::vector<uint32_t> work;
			for ( const auto& v : roots ) {
				if ( v.kind == IrValKind::Ref )
					work.push_back( v.irId );
			}
			while ( !work.empty() ) {
				const uint32_t nid = work.back();
				work.pop_back();
				if ( !live.insert( nid ).second )
					continue;
				for ( const auto& a : ssa.nodes[nid].args ) {
					if ( a.kind == IrValKind::Ref && !live.contains( a.irId ) )
						work.push_back( a.irId );
				}
			}
			return live;
		};

		auto outputRoots = [&]() {
			std::vector<IrVal> roots;
			roots.reserve( ssa.outputs.size() );
			for ( const auto& [_, v] : ssa.outputs )
				roots.push_back( v );
			return roots;
		};

		// Pass 3a: Shared-Divisor Reciprocal CSE (a/d, b/d -> inv = 1/d; a*inv; b*inv)
		if ( cfg_.enableReciprocalCse ) {
			const auto livePre = markReachable( outputRoots() );
			std::map<IrVal, std::vector<uint32_t>, compiler_detail::IrValLess> allDivGroups;
			std::map<IrVal, std::vector<uint32_t>, compiler_detail::IrValLess> liveDivGroups;
			for ( const uint32_t nid : irOrder ) {
				const IrNode& node = ssa.nodes[nid];
				if ( node.op == NodeOp::Div &&
					 ( node.type == ValueType::Float || node.type == ValueType::Float3 ) &&
					 node.args[1].kind != IrValKind::Const &&
					 ( node.args[1].type == ValueType::Float || node.args[1].type == ValueType::Float3 ) ) {
					allDivGroups[node.args[1]].push_back( nid );
					if ( livePre.contains( nid ) )
						liveDivGroups[node.args[1]].push_back( nid );
				}
			}

			std::map<IrVal, IrVal, compiler_detail::IrValLess> divRcpRef;
			std::unordered_map<uint32_t, std::vector<std::pair<uint32_t, IrVal>>> insertBefore;
			std::unordered_set<std::string> usedNames;
			for ( const auto& n : ssa.nodes )
				usedNames.insert( n.name );
			for ( const auto& [k, _] : ast.allPortTypes )
				usedNames.insert( k );
			for ( const auto& [k, _] : ast.outputs )
				usedNames.insert( k );

			for ( const auto& [divisor, liveNids] : liveDivGroups ) {
				if ( liveNids.size() < 2u )
					continue;
				const uint32_t firstNid = allDivGroups.at( divisor ).front();
				const uint32_t invId = static_cast<uint32_t>( ssa.nodes.size() );
				uint32_t nameSuffix = invId;
				std::string invName = "rcp" + std::to_string( nameSuffix );
				while ( usedNames.contains( invName ) ) {
					++nameSuffix;
					invName = "rcp" + std::to_string( nameSuffix );
				}
				usedNames.insert( invName );

				IrNode invNode{};
				invNode.irId = invId;
				invNode.name = std::move( invName );
				invNode.op = NodeOp::Div;
				invNode.type = divisor.type;
				invNode.args = { compiler_detail::makeOneConst( divisor.type ), divisor };
				ssa.nodes.push_back( std::move( invNode ) );

				divRcpRef.emplace( divisor, IrVal::makeRef( invId, divisor.type ) );
				insertBefore[firstNid].emplace_back( invId, divisor );
				stats.rcpCse += static_cast<uint32_t>( liveNids.size() - 1u );
			}

			if ( !divRcpRef.empty() ) {
				std::vector<uint32_t> rebuilt;
				rebuilt.reserve( irOrder.size() + divRcpRef.size() );
				std::set<IrVal, compiler_detail::IrValLess> definedRcps;
				for ( const uint32_t nid : irOrder ) {
					if ( const auto insIt = insertBefore.find( nid ); insIt != insertBefore.end() ) {
						for ( const auto& [invId, divKey] : insIt->second ) {
							rebuilt.push_back( invId );
							definedRcps.insert( divKey );
						}
					}
					IrNode& node = ssa.nodes[nid];
					if ( node.op == NodeOp::Div &&
						 ( node.type == ValueType::Float || node.type == ValueType::Float3 ) &&
						 node.args[1].kind != IrValKind::Const && definedRcps.contains( node.args[1] ) ) {
						node.op = NodeOp::Mul;
						node.args[1] = divRcpRef.at( node.args[1] );
					}
					rebuilt.push_back( nid );
				}
				irOrder = std::move( rebuilt );
			}
		}

		// Pass 3b: FMA / FMS / FNMA Fusion
		if ( cfg_.enableFmaFusion ) {
			const auto livePre = markReachable( outputRoots() );
			std::unordered_map<uint32_t, uint32_t> evalUses;
			for ( const uint32_t nid : livePre ) {
				for ( const auto& a : ssa.nodes[nid].args ) {
					if ( a.kind == IrValKind::Ref )
						++evalUses[a.irId];
				}
			}
			for ( const auto& [_, v] : ssa.outputs ) {
				if ( v.kind == IrValKind::Ref )
					++evalUses[v.irId];
			}

			auto isFloatMulRef = [&]( const IrVal& v ) noexcept -> bool {
				return v.kind == IrValKind::Ref && ssa.nodes[v.irId].op == NodeOp::Mul &&
					   ( ssa.nodes[v.irId].type == ValueType::Float || ssa.nodes[v.irId].type == ValueType::Float3 );
			};
			auto useCount = [&]( uint32_t id ) noexcept -> uint32_t {
				const auto it = evalUses.find( id );
				return it == evalUses.end() ? 0u : it->second;
			};

			for ( const uint32_t nid : irOrder ) {
				IrNode& node = ssa.nodes[nid];
				if ( node.type != ValueType::Float && node.type != ValueType::Float3 )
					continue;
				if ( node.op == NodeOp::Add ) {
					const IrVal a = node.args[0];
					const IrVal b = node.args[1];
					const bool am = isFloatMulRef( a );
					const bool bm = isFloatMulRef( b );
					if ( !am && !bm )
						continue;
					const bool pickB = ( am && bm ) ? ( useCount( b.irId ) < useCount( a.irId ) ) : bm;
					const IrVal mulArg = pickB ? b : a;
					const IrVal other = pickB ? a : b;
					const auto& mArgs = ssa.nodes[mulArg.irId].args;
					node.op = NodeOp::Fma;
					node.args = { mArgs[0], mArgs[1], other };
					++stats.fused;
				} else if ( node.op == NodeOp::Sub ) {
					const IrVal a = node.args[0];
					const IrVal b = node.args[1];
					const bool am = isFloatMulRef( a );
					const bool bm = isFloatMulRef( b );
					if ( bm && ( !am || useCount( b.irId ) <= useCount( a.irId ) ) ) {
						const auto& mArgs = ssa.nodes[b.irId].args;
						node.op = NodeOp::Fnma;
						node.args = { mArgs[0], mArgs[1], a };
						++stats.fused;
					} else if ( am ) {
						const auto& mArgs = ssa.nodes[a.irId].args;
						if ( auto negB = compiler_detail::negateConst( b ) ) {
							node.op = NodeOp::Fma;
							node.args = { mArgs[0], mArgs[1], *negB };
						} else {
							node.op = NodeOp::Fms;
							node.args = { mArgs[0], mArgs[1], b };
						}
						++stats.fused;
					}
				}
			}
		}

		// Post-fusion CSE for newly identical FMA/FMS/FNMA/mul nodes
		if ( cfg_.enableCse ) {
			std::unordered_map<uint32_t, IrVal> repl;
			std::map<compiler_detail::CseKey, uint32_t> cseTable;
			std::vector<uint32_t> newOrder;
			newOrder.reserve( irOrder.size() );
			for ( const uint32_t irId : irOrder ) {
				IrNode& node = ssa.nodes[irId];
				for ( auto& a : node.args )
					a = resolveVal( a, repl );
				if ( !isGameplayNodeOp( node.op ) ) {
					compiler_detail::CseKey key{ node.op, node.type, node.args };
					if ( isCommutativeOp( node.op ) ) {
						std::sort( key.canonArgs.begin(), key.canonArgs.end(), compiler_detail::IrValLess{} );
					} else if ( node.op == NodeOp::Fma || node.op == NodeOp::Fms || node.op == NodeOp::Fnma ) {
						if ( key.canonArgs.size() == 3u && key.canonArgs[1].keyLess( key.canonArgs[0] ) )
							std::swap( key.canonArgs[0], key.canonArgs[1] );
					}
					if ( const auto prevIt = cseTable.find( key ); prevIt != cseTable.end() ) {
						++stats.cseEliminated;
						repl.emplace( irId, IrVal::makeRef( prevIt->second, node.type ) );
						continue;
					}
					cseTable.emplace( std::move( key ), irId );
				}
				newOrder.push_back( irId );
			}
			if ( !repl.empty() ) {
				for ( auto& [_, v] : origin )
					v = resolveVal( v, repl );
				for ( auto& [_, v] : ssa.outputs )
					v = resolveVal( v, repl );
				for ( auto& ev : ssa.events ) {
					ev.when = resolveVal( ev.when, repl );
					for ( auto& [_, fv] : ev.fields )
						fv = resolveVal( fv, repl );
				}
			}
			irOrder = std::move( newOrder );
		}

		// Pass 4: Dead-Code Elimination (separate eval vs event vs trace liveness)
		std::vector<IrVal> evalRoots = outputRoots();
		std::vector<IrVal> eventRoots = evalRoots;
		for ( const auto& ev : ssa.events ) {
			eventRoots.push_back( ev.when );
			for ( const auto& [_, fv] : ev.fields )
				eventRoots.push_back( fv );
		}
		std::vector<IrVal> traceRoots = eventRoots;
		for ( const auto& k : ast.topologicalOrder )
			traceRoots.push_back( origin.at( k ) );

		const auto liveEval = cfg_.enableDce ? markReachable( evalRoots )
											 : std::unordered_set<uint32_t>( irOrder.begin(), irOrder.end() );
		const auto liveEvents = cfg_.enableDce ? markReachable( eventRoots ) : liveEval;
		const auto liveTrace = cfg_.enableDce ? markReachable( traceRoots ) : liveEval;

		for ( const uint32_t nid : irOrder ) {
			if ( liveEval.contains( nid ) )
				ssa.evalOrder.push_back( nid );
			if ( liveEvents.contains( nid ) )
				ssa.eventOrder.push_back( nid );
			if ( liveTrace.contains( nid ) && !liveEval.contains( nid ) )
				ssa.traceOnlyOrder.push_back( nid );
		}

		ssa.origin.wireOrder.reserve( ast.topologicalOrder.size() );
		for ( const auto& k : ast.topologicalOrder ) {
			const IrVal& v = origin.at( k );
			ssa.origin.wireOrder.emplace_back( k, v );
			ssa.origin.byNodeName.emplace( k, v );
		}

		stats.dceEliminated = static_cast<uint32_t>( irOrder.size() - liveEval.size() );
		stats.liveEvalNodes = static_cast<uint32_t>( liveEval.size() );
		stats.liveTraceNodes = static_cast<uint32_t>( liveTrace.size() );

		// Pass 5 (Gameplay Execution Graphs): Compute branch-arm side-effect guards.
		// Nodes whose consumers lie exclusively inside one arm of a Branch node inherit
		// that arm's condition guard so untaken branch actions never execute.
		if ( ssa.hasGameplayExecNodes ) {
			ssa.branchGuards.assign( ssa.nodes.size(), GameplayBranchGuard{} );
			std::unordered_map<uint32_t, size_t> evalPos;
			evalPos.reserve( ssa.evalOrder.size() );
			for ( size_t idx = 0u; idx < ssa.evalOrder.size(); ++idx )
				evalPos.emplace( ssa.evalOrder[idx], idx );

			std::unordered_set<uint32_t> unconditionalRoots;
			for ( const auto& [_, ov] : ssa.outputs ) {
				if ( ov.kind == IrValKind::Ref )
					unconditionalRoots.insert( ov.irId );
			}
			for ( const auto& ev : ssa.events ) {
				if ( ev.when.kind == IrValKind::Ref )
					unconditionalRoots.insert( ev.when.irId );
				for ( const auto& [_, fv] : ev.fields ) {
					if ( fv.kind == IrValKind::Ref )
						unconditionalRoots.insert( fv.irId );
				}
			}

			struct ConsumerEdge {
				uint32_t consumerId = 0u;
				size_t argIdx = 0u;
			};
			std::unordered_map<uint32_t, std::vector<ConsumerEdge>> consumers;
			consumers.reserve( ssa.evalOrder.size() );
			for ( const uint32_t cid : ssa.evalOrder ) {
				const IrNode& cnode = ssa.nodes[cid];
				for ( size_t ai = 0u; ai < cnode.args.size(); ++ai ) {
					if ( cnode.args[ai].kind == IrValKind::Ref )
						consumers[cnode.args[ai].irId].push_back( ConsumerEdge{ cid, ai } );
				}
			}

			auto guardsEqual = []( const GameplayBranchGuard& a, const GameplayBranchGuard& b ) noexcept -> bool {
				return a.hasGuard == b.hasGuard && a.expectTrue == b.expectTrue && a.parentNodeId == b.parentNodeId &&
					   a.condVal.keyEquals( b.condVal );
			};

			auto guardDefinedBefore = [&]( const GameplayBranchGuard& g, size_t targetPos ) noexcept -> bool {
				const GameplayBranchGuard* cur = &g;
				uint32_t hops = 0u;
				while ( cur != nullptr && cur->hasGuard ) {
					if ( ++hops > 64u )
						return false;
					if ( cur->condVal.kind == IrValKind::Ref ) {
						const auto it = evalPos.find( cur->condVal.irId );
						if ( it == evalPos.end() || it->second >= targetPos )
							return false;
					}
					if ( cur->parentNodeId >= 0 )
						cur = &ssa.branchGuards[static_cast<size_t>( cur->parentNodeId )];
					else
						cur = nullptr;
				}
				return true;
			};

			for ( auto rit = ssa.evalOrder.rbegin(); rit != ssa.evalOrder.rend(); ++rit ) {
				const uint32_t nid = *rit;
				if ( unconditionalRoots.contains( nid ) )
					continue;
				const auto cit = consumers.find( nid );
				if ( cit == consumers.end() || cit->second.empty() )
					continue;

				GameplayBranchGuard common{};
				bool validCommon = true;
				for ( size_t ei = 0u; ei < cit->second.size(); ++ei ) {
					const ConsumerEdge& edge = cit->second[ei];
					const IrNode& cnode = ssa.nodes[edge.consumerId];
					GameplayBranchGuard edgeGuard{};
					if ( cnode.op == NodeOp::Branch && ( edge.argIdx == 1u || edge.argIdx == 2u ) ) {
						edgeGuard.hasGuard = true;
						edgeGuard.expectTrue = ( edge.argIdx == 1u );
						edgeGuard.condVal = cnode.args[0];
						if ( ssa.branchGuards[edge.consumerId].hasGuard )
							edgeGuard.parentNodeId = static_cast<int32_t>( edge.consumerId );
					} else {
						edgeGuard = ssa.branchGuards[edge.consumerId];
					}

					if ( !edgeGuard.hasGuard ) {
						validCommon = false;
						break;
					}
					if ( ei == 0u ) {
						common = edgeGuard;
					} else if ( !guardsEqual( common, edgeGuard ) ) {
						validCommon = false;
						break;
					}
				}

				if ( validCommon && common.hasGuard && guardDefinedBefore( common, evalPos.at( nid ) ) )
					ssa.branchGuards[nid] = common;
			}
		}

		return ssa;
	}

	// ========================================================================
	// Code Generation Helpers (Scalar C++20, Metal 3.1 MSL, NEON, SoA, AD)
	// ========================================================================

	[[nodiscard]] static std::string emitConst( const IrVal& c, bool gpu ) {
		switch ( c.type ) {
			case ValueType::Bool:
				return c.constVal.b ? "true" : "false";
			case ValueType::Uint:
				return std::to_string( c.constVal.u32 ) + "u";
			case ValueType::Float:
				return compiler_detail::fmtF32( c.constVal.f32 );
			case ValueType::Float3: {
				const std::string p = compiler_detail::fmtF32( c.constVal.f32x3[0] ) + ", " +
									  compiler_detail::fmtF32( c.constVal.f32x3[1] ) + ", " +
									  compiler_detail::fmtF32( c.constVal.f32x3[2] );
				return gpu ? ( "float3(" + p + ")" ) : ( "simd_float3{" + p + "}" );
			}
		}
		return "0.0f";
	}

	[[nodiscard]] static std::string emitVal( const SsaProgram& ssa, const IrVal& v, bool gpu,
											  bool stateHoist ) {
		if ( v.kind == IrValKind::Const )
			return emitConst( v, gpu );
		if ( v.kind == IrValKind::Port ) {
			if ( v.portKind == IrPortKind::Input )
				return "source." + v.portName;
			if ( v.portKind == IrPortKind::State ) {
				return stateHoist ? ( "st_" + std::to_string( v.portIndex ) )
								  : ( "state.levels.weight<" + std::to_string( v.portIndex ) + ">()" );
			}
			return stateHoist ? ( "sp_" + std::to_string( v.portIndex ) )
							  : ( "state.springs.value<" + std::to_string( v.portIndex ) + ">()" );
		}
		return "v_" + ssa.nodes[v.irId].name;
	}

	[[nodiscard]] static std::string emitVec3Arg( const SsaProgram& ssa, const IrVal& v, bool gpu,
												  bool stateHoist ) {
		if ( v.type == ValueType::Float3 )
			return emitVal( ssa, v, gpu, stateHoist );
		if ( v.kind == IrValKind::Const ) {
			const std::string s = compiler_detail::fmtF32( v.constVal.f32 );
			return gpu ? ( "float3(" + s + ")" ) : ( "simd_float3{" + s + ", " + s + ", " + s + "}" );
		}
		const std::string e = emitVal( ssa, v, gpu, stateHoist );
		return gpu ? ( "float3(" + e + ")" ) : ( "detail::splat3(" + e + ")" );
	}

	[[nodiscard]] static std::string emitExpr( const SsaProgram& ssa, const IrNode& node, bool gpu,
											   bool stateHoist ) {
		const NodeOp op = node.op;
		const ValueType rtype = node.type;
		const auto& args = node.args;
		const std::string prefix = gpu ? "metal::" : "std::";
		const bool isVec = ( rtype == ValueType::Float3 );
		const bool isUint = ( rtype == ValueType::Uint );

		auto val = [&]( const IrVal& v ) { return emitVal( ssa, v, gpu, stateHoist ); };
		auto v3 = [&]( const IrVal& v ) { return emitVec3Arg( ssa, v, gpu, stateHoist ); };

		if ( op == NodeOp::Dot ) {
			return gpu ? ( "metal::dot(" + val( args[0] ) + ", " + val( args[1] ) + ")" )
					   : ( "simd_dot(" + val( args[0] ) + ", " + val( args[1] ) + ")" );
		}
		if ( op == NodeOp::X || op == NodeOp::Y || op == NodeOp::Z )
			return val( args[0] ) + "." + std::string( nodeOpName( op ) );
		if ( op == NodeOp::Vec3 ) {
			const std::string parts = val( args[0] ) + ", " + val( args[1] ) + ", " + val( args[2] );
			return gpu ? ( "float3(" + parts + ")" ) : ( "simd_float3{" + parts + "}" );
		}

		auto binSign = []( NodeOp o ) noexcept -> std::string_view {
			switch ( o ) {
				case NodeOp::Add:
					return "+";
				case NodeOp::Sub:
					return "-";
				case NodeOp::Mul:
					return "*";
				case NodeOp::Div:
					return "/";
				case NodeOp::Gt:
					return ">";
				case NodeOp::Lt:
					return "<";
				case NodeOp::Le:
					return "<=";
				case NodeOp::Ge:
					return ">=";
				case NodeOp::Eq:
					return "==";
				case NodeOp::Ne:
					return "!=";
				case NodeOp::And:
					return "&&";
				case NodeOp::Or:
					return "||";
				default:
					return {};
			}
		};
		if ( const auto sign = binSign( op ); !sign.empty() )
			return "(" + val( args[0] ) + " " + std::string( sign ) + " " + val( args[1] ) + ")";
		if ( op == NodeOp::Neg )
			return "-(" + val( args[0] ) + ")";
		if ( op == NodeOp::Not )
			return "!(" + val( args[0] ) + ")";
		if ( op == NodeOp::Select )
			return "(" + val( args[0] ) + " ? " + val( args[1] ) + " : " + val( args[2] ) + ")";

		if ( isVec ) {
			const std::string fmaFn = gpu ? "metal::fma" : "simd::fma";
			switch ( op ) {
				case NodeOp::Fma:
					return fmaFn + "(" + v3( args[0] ) + ", " + v3( args[1] ) + ", " + v3( args[2] ) + ")";
				case NodeOp::Fms:
					return fmaFn + "(" + v3( args[0] ) + ", " + v3( args[1] ) + ", -(" + v3( args[2] ) + "))";
				case NodeOp::Fnma:
					return fmaFn + "(-(" + v3( args[0] ) + "), " + v3( args[1] ) + ", " + v3( args[2] ) + ")";
				case NodeOp::Min:
					return std::string( gpu ? "metal::min" : "simd_min" ) + "(" + v3( args[0] ) + ", " +
						   v3( args[1] ) + ")";
				case NodeOp::Max:
					return std::string( gpu ? "metal::max" : "simd_max" ) + "(" + v3( args[0] ) + ", " +
						   v3( args[1] ) + ")";
				case NodeOp::Clamp:
					return std::string( gpu ? "metal::clamp" : "simd_clamp" ) + "(" + v3( args[0] ) + ", " +
						   v3( args[1] ) + ", " + v3( args[2] ) + ")";
				case NodeOp::Sat:
					return gpu ? ( "metal::clamp(" + v3( args[0] ) + ", float3(0.0f), float3(1.0f))" )
							   : ( "simd_clamp(" + v3( args[0] ) +
								   ", simd_float3{0.0f, 0.0f, 0.0f}, simd_float3{1.0f, 1.0f, 1.0f})" );
				case NodeOp::Mix:
					return std::string( gpu ? "metal::mix" : "simd_mix" ) + "(" + v3( args[0] ) + ", " +
						   v3( args[1] ) + ", " + v3( args[2] ) + ")";
				case NodeOp::MixConst:
					return fmaFn + "(" + v3( args[1] ) + ", " + v3( args[2] ) + ", " + v3( args[0] ) + ")";
				case NodeOp::Smoothstep:
					return "detail::curve3((" + v3( args[2] ) + " - " + v3( args[0] ) + ") / (" + v3( args[1] ) +
						   " - " + v3( args[0] ) + "))";
				case NodeOp::SmoothstepConst: {
					const std::string xe = v3( args[2] );
					const std::string shifted =
						compiler_detail::isZeroConst( args[0] ) ? xe : ( "(" + xe + " - " + v3( args[0] ) + ")" );
					const std::string scaled =
						compiler_detail::isOneConst( args[1] ) ? shifted : ( "(" + shifted + " * " + v3( args[1] ) + ")" );
					return "detail::curve3(" + scaled + ")";
				}
				case NodeOp::Abs:
					return std::string( gpu ? "metal::abs" : "simd_abs" ) + "(" + v3( args[0] ) + ")";
				case NodeOp::Pow:
					return std::string( gpu ? "metal::pow" : "simd::pow" ) + "(" + v3( args[0] ) + ", " +
						   v3( args[1] ) + ")";
				default:
					return std::string( gpu ? "metal::" : "simd::" ) + std::string( nodeOpName( op ) ) + "(" +
						   v3( args[0] ) + ")";
			}
		}

		const std::string sfma = gpu ? "metal::fma" : "std::fmaf";
		auto bound = [&]( std::string_view fn, const std::string& a, const std::string& b ) -> std::string {
			if ( isUint ) {
				return "((" + a + ") " + std::string( fn == "min" ? "<" : ">" ) + " (" + b + ") ? (" + a + ") : (" +
					   b + "))";
			}
			return prefix + "f" + std::string( fn ) + "(" + a + ", " + b + ")";
		};

		switch ( op ) {
			case NodeOp::Fma:
				return sfma + "(" + val( args[0] ) + ", " + val( args[1] ) + ", " + val( args[2] ) + ")";
			case NodeOp::Fms:
				return sfma + "(" + val( args[0] ) + ", " + val( args[1] ) + ", -(" + val( args[2] ) + "))";
			case NodeOp::Fnma:
				return sfma + "(-(" + val( args[0] ) + "), " + val( args[1] ) + ", " + val( args[2] ) + ")";
			case NodeOp::Min:
				return bound( "min", val( args[0] ), val( args[1] ) );
			case NodeOp::Max:
				return bound( "max", val( args[0] ), val( args[1] ) );
			case NodeOp::Clamp:
				return bound( "min", bound( "max", val( args[0] ), val( args[1] ) ), val( args[2] ) );
			case NodeOp::Sat:
				return bound( "min", bound( "max", val( args[0] ), "0.0f" ), "1.0f" );
			case NodeOp::Mix:
				return sfma + "((" + val( args[1] ) + " - (" + val( args[0] ) + ")), (" + val( args[2] ) + "), " +
					   val( args[0] ) + ")";
			case NodeOp::MixConst:
				return sfma + "(" + val( args[1] ) + ", " + val( args[2] ) + ", " + val( args[0] ) + ")";
			case NodeOp::Smoothstep:
				return "detail::curve((" + val( args[2] ) + " - (" + val( args[0] ) + ")) / (" + val( args[1] ) +
					   " - (" + val( args[0] ) + ")))";
			case NodeOp::SmoothstepConst: {
				const std::string xe = val( args[2] );
				const std::string shifted =
					compiler_detail::isZeroConst( args[0] ) ? xe : ( "(" + xe + " - " + val( args[0] ) + ")" );
				const std::string scaled = compiler_detail::isOneConst( args[1] )
											   ? shifted
											   : ( "(" + shifted + " * " + val( args[1] ) + ")" );
				return "detail::curve(" + scaled + ")";
			}
			case NodeOp::Abs:
				return prefix + "fabs(" + val( args[0] ) + ")";
			default: {
				std::string call = prefix + std::string( nodeOpName( op ) ) + "(";
				for ( size_t i = 0u; i < args.size(); ++i ) {
					if ( i > 0u )
						call += ", ";
					call += val( args[i] );
				}
				call.push_back( ')' );
				return call;
			}
		}
	}

	struct EvalPortUsage {
		std::unordered_set<std::string> inputs{};
		std::set<int32_t> states{};
		std::set<int32_t> springs{};
	};

	[[nodiscard]] static EvalPortUsage collectEvalPorts( const SsaProgram& ssa ) {
		EvalPortUsage u{};
		auto scan = [&]( const IrVal& v ) {
			if ( v.kind != IrValKind::Port )
				return;
			if ( v.portKind == IrPortKind::Input )
				u.inputs.insert( v.portName );
			else if ( v.portKind == IrPortKind::State )
				u.states.insert( v.portIndex );
			else
				u.springs.insert( v.portIndex );
		};
		for ( const uint32_t nid : ssa.evalOrder ) {
			for ( const auto& a : ssa.nodes[nid].args )
				scan( a );
		}
		for ( const auto& [_, v] : ssa.outputs )
			scan( v );
		return u;
	}

	struct PackedLayout {
		bool isFloat3 = false;
		size_t lanes = 0u;
		std::vector<std::string> keys{};
	};

	[[nodiscard]] static std::optional<PackedLayout>
	detectPackedLayout( const std::vector<std::pair<std::string, ValueType>>& ports ) {
		if ( !ports.empty() && ports.size() <= 4u ) {
			bool allFloat = true;
			std::vector<std::string> keys;
			keys.reserve( ports.size() );
			for ( const auto& [k, t] : ports ) {
				if ( t != ValueType::Float )
					allFloat = false;
				keys.push_back( k );
			}
			if ( allFloat )
				return PackedLayout{ false, ports.size(), std::move( keys ) };
		}
		if ( ports.size() == 1u && ports[0].second == ValueType::Float3 )
			return PackedLayout{ true, 4u, { ports[0].first } };
		return std::nullopt;
	}

	// --- NEON 4-Wide / 8-Wide AoS & SoA Batch Codegen ---
	static void emitNeonBody( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows,
							  std::string_view stateMode, const EvalPortUsage& used, bool soa ) {
		if ( stateMode == "ref" ) {
			for ( const int32_t idx : used.states ) {
				rows.push_back( "    const float st_s_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
				rows.push_back( "    const float32x4_t st_" + std::to_string( idx ) + " = vdupq_n_f32(st_s_" +
								std::to_string( idx ) + ");" );
			}
			for ( const int32_t idx : used.springs ) {
				rows.push_back( "    const float sp_s_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
				rows.push_back( "    const float32x4_t sp_" + std::to_string( idx ) + " = vdupq_n_f32(sp_s_" +
								std::to_string( idx ) + ");" );
			}
		}

		std::unordered_map<uint32_t, std::pair<std::string, std::string>> constF;
		std::vector<uint32_t> constFOrder;
		std::unordered_map<uint32_t, std::string> constU;
		std::vector<uint32_t> constUOrder;

		auto getKf = [&]( float val ) -> std::string {
			const uint32_t bits = LiteralValue::floatBitsNormalized( val );
			if ( const auto it = constF.find( bits ); it != constF.end() )
				return it->second.first;
			std::string name = "k_f" + std::to_string( constF.size() );
			constF.emplace( bits, std::make_pair( name, compiler_detail::fmtF32( val ) ) );
			constFOrder.push_back( bits );
			return name;
		};
		auto getKu = [&]( uint32_t val ) -> std::string {
			if ( const auto it = constU.find( val ); it != constU.end() )
				return it->second;
			std::string name = "k_u" + std::to_string( constU.size() );
			constU.emplace( val, name );
			constUOrder.push_back( val );
			return name;
		};

		const auto inLayout = soa ? std::nullopt : detectPackedLayout( ast.inputs );
		const auto outLayout = soa ? std::nullopt : detectPackedLayout( ast.outputTypes );
		if ( !soa ) {
			if ( inLayout.has_value() ) {
				rows.push_back( "    static_assert(sizeof(Inputs) == " + std::to_string( inLayout->lanes ) +
								"u * sizeof(float));" );
			}
			if ( outLayout.has_value() ) {
				rows.push_back( "    static_assert(sizeof(Outputs) == " + std::to_string( outLayout->lanes ) +
								"u * sizeof(float));" );
			}
		}

		std::vector<std::string> body;

		auto emitLoop = [&]( size_t unroll ) {
			const size_t step = 4u * unroll;
			body.push_back( "    for (; i + " + std::to_string( step ) + " <= count; i += " + std::to_string( step ) +
							") {" );

			// 1. Load inputs
			if ( soa ) {
				for ( const auto& [k, t] : ast.inputs ) {
					if ( !used.inputs.contains( k ) )
						continue;
					if ( t == ValueType::Float ) {
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
							body.push_back( "        const float32x4_t in_" + k + "_" + std::to_string( u ) +
											" = vld1q_f32(in." + k + " + " + idxE + ");" );
						}
					} else if ( t == ValueType::Uint ) {
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
							body.push_back( "        const uint32x4_t in_" + k + "_" + std::to_string( u ) +
											" = vld1q_u32(in." + k + " + " + idxE + ");" );
						}
					} else if ( t == ValueType::Bool ) {
						if ( unroll == 2u ) {
							body.push_back( "        const uint8x8_t in_" + k + "_raw = vld1_u8(in." + k + " + i);" );
							body.push_back( "        const int16x8_t in_" + k +
											"_w16 = vmovl_s8(vreinterpret_s8_u8(vtst_u8(in_" + k + "_raw, in_" + k +
											"_raw)));" );
							body.push_back( "        const uint32x4_t in_" + k +
											"_0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(in_" + k + "_w16)));" );
							body.push_back( "        const uint32x4_t in_" + k +
											"_1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(in_" + k + "_w16)));" );
						} else {
							body.push_back( "        uint32_t in_" + k + "_raw = 0u;" );
							body.push_back( "        std::memcpy(&in_" + k + "_raw, in." + k + " + i, 4u);" );
							body.push_back( "        const uint8x8_t in_" + k +
											"_b = vreinterpret_u8_u32(vdup_n_u32(in_" + k + "_raw));" );
							body.push_back( "        const int16x8_t in_" + k +
											"_w16 = vmovl_s8(vreinterpret_s8_u8(vtst_u8(in_" + k + "_b, in_" + k +
											"_b)));" );
							body.push_back( "        const uint32x4_t in_" + k +
											"_0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(in_" + k + "_w16)));" );
						}
					} else if ( t == ValueType::Float3 ) {
						for ( const char c : std::string_view( "xyz" ) ) {
							for ( size_t u = 0u; u < unroll; ++u ) {
								const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
								body.push_back( "        const float32x4_t in_" + k + "_" + c + "_" +
												std::to_string( u ) + " = vld1q_f32(in." + k + "_" + c + " + " + idxE +
												");" );
							}
						}
					}
				}
			} else {
				bool anyLayoutUsed = false;
				if ( inLayout.has_value() ) {
					for ( const auto& k : inLayout->keys ) {
						if ( used.inputs.contains( k ) )
							anyLayoutUsed = true;
					}
				}
				if ( inLayout.has_value() && anyLayoutUsed ) {
					if ( !inLayout->isFloat3 ) {
						const std::string& k0 = inLayout->keys[0];
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string ptr = ( u == 0u )
														? ( "&in[i]." + k0 )
														: ( "&in[i + " + std::to_string( u * 4u ) + "]." + k0 );
							if ( inLayout->lanes == 1u ) {
								body.push_back( "        const float32x4_t in_" + k0 + "_" + std::to_string( u ) +
												" = vld1q_f32(" + ptr + ");" );
							} else {
								body.push_back( "        const float32x4x" + std::to_string( inLayout->lanes ) +
												"_t ld_in_" + std::to_string( u ) + " = vld" +
												std::to_string( inLayout->lanes ) + "q_f32(" + ptr + ");" );
								for ( size_t li = 0u; li < inLayout->keys.size(); ++li ) {
									const std::string& kk = inLayout->keys[li];
									if ( used.inputs.contains( kk ) ) {
										body.push_back( "        const float32x4_t in_" + kk + "_" +
														std::to_string( u ) + " = ld_in_" + std::to_string( u ) +
														".val[" + std::to_string( li ) + "];" );
									}
								}
							}
						}
					} else {
						const std::string& k0 = inLayout->keys[0];
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string ptr =
								( u == 0u )
									? "reinterpret_cast<const float*>(&in[i])"
									: ( "reinterpret_cast<const float*>(&in[i + " + std::to_string( u * 4u ) + "])" );
							body.push_back( "        const float32x4x4_t ld_in_" + std::to_string( u ) +
											" = vld4q_f32(" + ptr + ");" );
							static constexpr std::array<char, 3> kAxes = { 'x', 'y', 'z' };
							for ( size_t li = 0u; li < 3u; ++li ) {
								body.push_back( "        const float32x4_t in_" + k0 + "_" + kAxes[li] + "_" +
												std::to_string( u ) + " = ld_in_" + std::to_string( u ) + ".val[" +
												std::to_string( li ) + "];" );
							}
						}
					}
				} else {
					for ( const auto& [k, t] : ast.inputs ) {
						if ( !used.inputs.contains( k ) )
							continue;
						for ( size_t u = 0u; u < unroll; ++u ) {
							const size_t off = u * 4u;
							if ( t == ValueType::Float ) {
								body.push_back( "        const float in_" + k + "_" + std::to_string( u ) +
												"_a[4] = {in[i + " + std::to_string( off ) + "]." + k + ", in[i + " +
												std::to_string( off + 1u ) + "]." + k + ", in[i + " +
												std::to_string( off + 2u ) + "]." + k + ", in[i + " +
												std::to_string( off + 3u ) + "]." + k + "};" );
								body.push_back( "        const float32x4_t in_" + k + "_" + std::to_string( u ) +
												" = vld1q_f32(in_" + k + "_" + std::to_string( u ) + "_a);" );
							} else if ( t == ValueType::Uint ) {
								body.push_back( "        const uint32_t in_" + k + "_" + std::to_string( u ) +
												"_a[4] = {in[i + " + std::to_string( off ) + "]." + k + ", in[i + " +
												std::to_string( off + 1u ) + "]." + k + ", in[i + " +
												std::to_string( off + 2u ) + "]." + k + ", in[i + " +
												std::to_string( off + 3u ) + "]." + k + "};" );
								body.push_back( "        const uint32x4_t in_" + k + "_" + std::to_string( u ) +
												" = vld1q_u32(in_" + k + "_" + std::to_string( u ) + "_a);" );
							} else if ( t == ValueType::Bool ) {
								body.push_back( "        const uint32_t in_" + k + "_" + std::to_string( u ) +
												"_a[4] = {in[i + " + std::to_string( off ) + "]." + k +
												" ? 0xFFFFFFFFu : 0u, in[i + " + std::to_string( off + 1u ) + "]." + k +
												" ? 0xFFFFFFFFu : 0u, in[i + " + std::to_string( off + 2u ) + "]." + k +
												" ? 0xFFFFFFFFu : 0u, in[i + " + std::to_string( off + 3u ) + "]." + k +
												" ? 0xFFFFFFFFu : 0u};" );
								body.push_back( "        const uint32x4_t in_" + k + "_" + std::to_string( u ) +
												" = vld1q_u32(in_" + k + "_" + std::to_string( u ) + "_a);" );
							} else {
								for ( const char c : std::string_view( "xyz" ) ) {
									body.push_back( "        const float in_" + k + "_" + c + "_" +
													std::to_string( u ) + "_a[4] = {in[i + " + std::to_string( off ) +
													"]." + k + "." + c + ", in[i + " + std::to_string( off + 1u ) +
													"]." + k + "." + c + ", in[i + " + std::to_string( off + 2u ) +
													"]." + k + "." + c + ", in[i + " + std::to_string( off + 3u ) +
													"]." + k + "." + c + "};" );
									body.push_back( "        const float32x4_t in_" + k + "_" + c + "_" +
													std::to_string( u ) + " = vld1q_f32(in_" + k + "_" + c + "_" +
													std::to_string( u ) + "_a);" );
								}
							}
						}
					}
				}
			}

			// 2. Per-entity state loads
			if ( stateMode == "ptr" ) {
				for ( const int32_t idx : used.states ) {
					for ( size_t u = 0u; u < unroll; ++u ) {
						const size_t off = u * 4u;
						const std::string sIdx = std::to_string( idx );
						body.push_back( "        const float st_" + sIdx + "_" + std::to_string( u ) +
										"_a[4] = {states[i + " + std::to_string( off ) + "].levels.weight<" + sIdx +
										">(), states[i + " + std::to_string( off + 1u ) + "].levels.weight<" + sIdx +
										">(), states[i + " + std::to_string( off + 2u ) + "].levels.weight<" + sIdx +
										">(), states[i + " + std::to_string( off + 3u ) + "].levels.weight<" + sIdx +
										">()};" );
						body.push_back( "        const float32x4_t st_" + sIdx + "_" + std::to_string( u ) +
										" = vld1q_f32(st_" + sIdx + "_" + std::to_string( u ) + "_a);" );
					}
				}
				for ( const int32_t idx : used.springs ) {
					for ( size_t u = 0u; u < unroll; ++u ) {
						const size_t off = u * 4u;
						const std::string sIdx = std::to_string( idx );
						body.push_back( "        const float sp_" + sIdx + "_" + std::to_string( u ) +
										"_a[4] = {states[i + " + std::to_string( off ) + "].springs.value<" + sIdx +
										">(), states[i + " + std::to_string( off + 1u ) + "].springs.value<" + sIdx +
										">(), states[i + " + std::to_string( off + 2u ) + "].springs.value<" + sIdx +
										">(), states[i + " + std::to_string( off + 3u ) + "].springs.value<" + sIdx +
										">()};" );
						body.push_back( "        const float32x4_t sp_" + sIdx + "_" + std::to_string( u ) +
										" = vld1q_f32(sp_" + sIdx + "_" + std::to_string( u ) + "_a);" );
					}
				}
			}

			auto nval = [&]( const IrVal& v, size_t u, char comp = '\0' ) -> std::string {
				if ( v.kind == IrValKind::Const ) {
					if ( v.type == ValueType::Bool )
						return getKu( v.constVal.b ? 0xFFFFFFFFu : 0u );
					if ( v.type == ValueType::Uint )
						return getKu( v.constVal.u32 );
					if ( v.type == ValueType::Float )
						return getKf( v.constVal.f32 );
					const size_t li = ( comp == 'x' ) ? 0u : ( ( comp == 'y' ) ? 1u : 2u );
					return getKf( v.constVal.f32x3[li] );
				}
				if ( v.kind == IrValKind::Port ) {
					if ( v.portKind == IrPortKind::Input ) {
						return ( v.type == ValueType::Float3 )
								   ? ( "in_" + v.portName + "_" + comp + "_" + std::to_string( u ) )
								   : ( "in_" + v.portName + "_" + std::to_string( u ) );
					}
					if ( v.portKind == IrPortKind::State ) {
						return ( stateMode == "ref" )
								   ? ( "st_" + std::to_string( v.portIndex ) )
								   : ( "st_" + std::to_string( v.portIndex ) + "_" + std::to_string( u ) );
					}
					return ( stateMode == "ref" )
							   ? ( "sp_" + std::to_string( v.portIndex ) )
							   : ( "sp_" + std::to_string( v.portIndex ) + "_" + std::to_string( u ) );
				}
				const std::string& nm = ssa.nodes[v.irId].name;
				return ( v.type == ValueType::Float3 ) ? ( "b_" + nm + "_" + comp + "_" + std::to_string( u ) )
													   : ( "b_" + nm + "_" + std::to_string( u ) );
			};

			auto nexpr = [&]( NodeOp op, ValueType rtype, const std::vector<IrVal>& args, size_t u,
							  char comp = '\0' ) -> std::string {
				if ( op == NodeOp::And )
					return "vandq_u32(" + nval( args[0], u ) + ", " + nval( args[1], u ) + ")";
				if ( op == NodeOp::Or )
					return "vorrq_u32(" + nval( args[0], u ) + ", " + nval( args[1], u ) + ")";
				if ( op == NodeOp::Not )
					return "vmvnq_u32(" + nval( args[0], u ) + ")";
				if ( op == NodeOp::Lt || op == NodeOp::Le || op == NodeOp::Gt || op == NodeOp::Ge || op == NodeOp::Eq ||
					 op == NodeOp::Ne ) {
					const std::string suf = ( args[0].type == ValueType::Float ) ? "f32" : "u32";
					const std::string a = nval( args[0], u, comp );
					const std::string b = nval( args[1], u, comp );
					if ( op == NodeOp::Ne )
						return "vmvnq_u32(vceqq_" + suf + "(" + a + ", " + b + "))";
					const char* intrin = "vceqq";
					if ( op == NodeOp::Lt )
						intrin = "vcltq";
					else if ( op == NodeOp::Le )
						intrin = "vcleq";
					else if ( op == NodeOp::Gt )
						intrin = "vcgtq";
					else if ( op == NodeOp::Ge )
						intrin = "vcgeq";
					return std::string( intrin ) + "_" + suf + "(" + a + ", " + b + ")";
				}
				if ( op == NodeOp::Select ) {
					const char* fn = ( rtype == ValueType::Float ) ? "vbslq_f32" : "vbslq_u32";
					return std::string( fn ) + "(" + nval( args[0], u ) + ", " + nval( args[1], u, comp ) + ", " +
						   nval( args[2], u, comp ) + ")";
				}
				if ( rtype == ValueType::Uint ) {
					const std::string a = nval( args[0], u );
					const std::string b = nval( args[1], u );
					switch ( op ) {
						case NodeOp::Add:
							return "vaddq_u32(" + a + ", " + b + ")";
						case NodeOp::Sub:
							return "vsubq_u32(" + a + ", " + b + ")";
						case NodeOp::Mul:
							return "vmulq_u32(" + a + ", " + b + ")";
						case NodeOp::Min:
							return "vminq_u32(" + a + ", " + b + ")";
						case NodeOp::Max:
							return "vmaxq_u32(" + a + ", " + b + ")";
						case NodeOp::Clamp:
							return "vminq_u32(vmaxq_u32(" + a + ", " + b + "), " + nval( args[2], u ) + ")";
						default:
							break;
					}
				}
				switch ( op ) {
					case NodeOp::Fma:
						return "vfmaq_f32(" + nval( args[2], u, comp ) + ", " + nval( args[0], u, comp ) + ", " +
							   nval( args[1], u, comp ) + ")";
					case NodeOp::Fnma:
						return "vfmsq_f32(" + nval( args[2], u, comp ) + ", " + nval( args[0], u, comp ) + ", " +
							   nval( args[1], u, comp ) + ")";
					case NodeOp::Fms:
						return "vfmaq_f32(vnegq_f32(" + nval( args[2], u, comp ) + "), " + nval( args[0], u, comp ) +
							   ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Add:
						return "vaddq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Sub:
						return "vsubq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Mul:
						return "vmulq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Div:
						return "vdivq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Neg:
						return "vnegq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Abs:
						return "vabsq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Sqrt:
						return "vsqrtq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Floor:
						return "vrndmq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Ceil:
						return "vrndpq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Round:
						return "vrndaq_f32(" + nval( args[0], u, comp ) + ")";
					case NodeOp::Min:
						return "vminnmq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Max:
						return "vmaxnmq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					case NodeOp::Clamp:
						return "vminnmq_f32(vmaxnmq_f32(" + nval( args[0], u, comp ) + ", " +
							   nval( args[1], u, comp ) + "), " + nval( args[2], u, comp ) + ")";
					case NodeOp::Sat:
						return "vminnmq_f32(vmaxnmq_f32(" + nval( args[0], u, comp ) + ", " + getKf( 0.0f ) + "), " +
							   getKf( 1.0f ) + ")";
					case NodeOp::Mix: {
						const std::string a = nval( args[0], u, comp );
						const std::string b = nval( args[1], u, comp );
						const std::string t = nval( args[2], u, comp );
						return "vfmaq_f32(" + a + ", vsubq_f32(" + b + ", " + a + "), " + t + ")";
					}
					case NodeOp::MixConst:
						return "vfmaq_f32(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ", " +
							   nval( args[2], u, comp ) + ")";
					case NodeOp::Smoothstep: {
						const std::string l = nval( args[0], u, comp );
						const std::string h = nval( args[1], u, comp );
						const std::string x = nval( args[2], u, comp );
						return "detail::curveNeon(vdivq_f32(vsubq_f32(" + x + ", " + l + "), vsubq_f32(" + h + ", " +
							   l + ")))";
					}
					case NodeOp::SmoothstepConst: {
						const auto& lo = args[0];
						const auto& invSpan = args[1];
						const auto& x = args[2];
						const std::string xe = nval( x, u, comp );
						const size_t li = ( comp == 'x' ) ? 0u : ( ( comp == 'y' ) ? 1u : 2u );
						const bool loZero =
							( lo.type == ValueType::Float )
								? compiler_detail::isZeroConst( lo )
								: ( lo.kind == IrValKind::Const && lo.constVal.f32x3[li] == 0.0f );
						const bool invOne =
							( invSpan.type == ValueType::Float )
								? compiler_detail::isOneConst( invSpan )
								: ( invSpan.kind == IrValKind::Const && invSpan.constVal.f32x3[li] == 1.0f );
						const std::string shifted =
							loZero ? xe : ( "vsubq_f32(" + xe + ", " + nval( lo, u, comp ) + ")" );
						const std::string scaled =
							invOne ? shifted : ( "vmulq_f32(" + shifted + ", " + nval( invSpan, u, comp ) + ")" );
						return "detail::curveNeon(" + scaled + ")";
					}
					case NodeOp::Dot:
						return "vfmaq_f32(vfmaq_f32(vmulq_f32(" + nval( args[0], u, 'x' ) + ", " +
							   nval( args[1], u, 'x' ) + "), " + nval( args[0], u, 'y' ) + ", " +
							   nval( args[1], u, 'y' ) + "), " + nval( args[0], u, 'z' ) + ", " +
							   nval( args[1], u, 'z' ) + ")";
					case NodeOp::X:
						return nval( args[0], u, 'x' );
					case NodeOp::Y:
						return nval( args[0], u, 'y' );
					case NodeOp::Z:
						return nval( args[0], u, 'z' );
					case NodeOp::Pow:
						return "detail::neonPow(" + nval( args[0], u, comp ) + ", " + nval( args[1], u, comp ) + ")";
					default:
						return "detail::neon_" + std::string( nodeOpName( op ) ) + "(" + nval( args[0], u, comp ) + ")";
				}
			};

			// 3. Compute IR nodes
			for ( const uint32_t nid : ssa.evalOrder ) {
				const IrNode& node = ssa.nodes[nid];
				if ( node.type == ValueType::Float3 ) {
					static constexpr std::array<char, 3> kAxes = { 'x', 'y', 'z' };
					if ( node.op == NodeOp::Vec3 ) {
						for ( size_t li = 0u; li < 3u; ++li ) {
							for ( size_t u = 0u; u < unroll; ++u ) {
								body.push_back( "        const float32x4_t b_" + node.name + "_" + kAxes[li] + "_" +
												std::to_string( u ) + " = " + nval( node.args[li], u ) + ";" );
							}
						}
					} else {
						for ( const char c : kAxes ) {
							for ( size_t u = 0u; u < unroll; ++u ) {
								body.push_back( "        const float32x4_t b_" + node.name + "_" + c + "_" +
												std::to_string( u ) + " = " +
												nexpr( node.op, ValueType::Float, node.args, u, c ) + ";" );
							}
						}
					}
				} else {
					const char* nt = ( node.type == ValueType::Float ) ? "float32x4_t" : "uint32x4_t";
					for ( size_t u = 0u; u < unroll; ++u ) {
						body.push_back( "        const " + std::string( nt ) + " b_" + node.name + "_" +
										std::to_string( u ) + " = " + nexpr( node.op, node.type, node.args, u ) + ";" );
					}
				}
			}

			// 4. Store outputs
			if ( soa ) {
				for ( size_t oi = 0u; oi < ssa.outputs.size(); ++oi ) {
					const auto& [ok, ov] = ssa.outputs[oi];
					const ValueType ot = ast.outputTypes[oi].second;
					if ( ot == ValueType::Float ) {
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
							body.push_back( "        vst1q_f32(out." + ok + " + " + idxE + ", " + nval( ov, u ) + ");" );
						}
					} else if ( ot == ValueType::Uint ) {
						for ( size_t u = 0u; u < unroll; ++u ) {
							const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
							body.push_back( "        vst1q_u32(out." + ok + " + " + idxE + ", " + nval( ov, u ) + ");" );
						}
					} else if ( ot == ValueType::Float3 ) {
						for ( const char c : std::string_view( "xyz" ) ) {
							for ( size_t u = 0u; u < unroll; ++u ) {
								const std::string idxE = ( u == 0u ) ? "i" : ( "i + " + std::to_string( u * 4u ) );
								body.push_back( "        vst1q_f32(out." + ok + "_" + c + " + " + idxE + ", " +
												nval( ov, u, c ) + ");" );
							}
						}
					} else {
						const std::string ku1 = getKu( 1u );
						if ( unroll == 2u ) {
							body.push_back( "        const uint16x4_t out_" + ok + "_n0 = vmovn_u32(vandq_u32(" +
											nval( ov, 0u ) + ", " + ku1 + "));" );
							body.push_back( "        const uint16x4_t out_" + ok + "_n1 = vmovn_u32(vandq_u32(" +
											nval( ov, 1u ) + ", " + ku1 + "));" );
							body.push_back( "        vst1_u8(out." + ok + " + i, vmovn_u16(vcombine_u16(out_" + ok +
											"_n0, out_" + ok + "_n1)));" );
						} else {
							body.push_back( "        const uint16x4_t out_" + ok + "_n0 = vmovn_u32(vandq_u32(" +
											nval( ov, 0u ) + ", " + ku1 + "));" );
							body.push_back( "        const uint8x8_t out_" + ok + "_b = vmovn_u16(vcombine_u16(out_" +
											ok + "_n0, out_" + ok + "_n0));" );
							body.push_back( "        const uint32_t out_" + ok +
											"_p = vget_lane_u32(vreinterpret_u32_u8(out_" + ok + "_b), 0);" );
							body.push_back( "        std::memcpy(out." + ok + " + i, &out_" + ok + "_p, 4u);" );
						}
					}
				}
			} else if ( outLayout.has_value() ) {
				if ( !outLayout->isFloat3 ) {
					const std::string& k0 = outLayout->keys[0];
					for ( size_t u = 0u; u < unroll; ++u ) {
						const std::string ptr = ( u == 0u ) ? ( "&out[i]." + k0 )
															: ( "&out[i + " + std::to_string( u * 4u ) + "]." + k0 );
						if ( outLayout->lanes == 1u ) {
							body.push_back( "        vst1q_f32(" + ptr + ", " + nval( ssa.outputs[0].second, u ) + ");" );
						} else {
							std::string argsS;
							for ( size_t oi = 0u; oi < ssa.outputs.size(); ++oi ) {
								if ( oi > 0u )
									argsS += ", ";
								argsS += nval( ssa.outputs[oi].second, u );
							}
							body.push_back( "        const float32x4x" + std::to_string( outLayout->lanes ) +
											"_t st_out_" + std::to_string( u ) + " = {{" + argsS + "}};" );
							body.push_back( "        vst" + std::to_string( outLayout->lanes ) + "q_f32(" + ptr +
											", st_out_" + std::to_string( u ) + ");" );
						}
					}
				} else {
					const IrVal& ov = ssa.outputs[0].second;
					const std::string kz = getKf( 0.0f );
					for ( size_t u = 0u; u < unroll; ++u ) {
						const std::string ptr =
							( u == 0u ) ? "reinterpret_cast<float*>(&out[i])"
										: ( "reinterpret_cast<float*>(&out[i + " + std::to_string( u * 4u ) + "])" );
						body.push_back( "        const float32x4x4_t st_out_" + std::to_string( u ) + " = {{" +
										nval( ov, u, 'x' ) + ", " + nval( ov, u, 'y' ) + ", " + nval( ov, u, 'z' ) +
										", " + kz + "}};" );
						body.push_back( "        vst4q_f32(" + ptr + ", st_out_" + std::to_string( u ) + ");" );
					}
				}
			} else {
				auto extractNeon = [&]( const IrVal& v, size_t u, size_t lane ) -> std::string {
					const size_t off = u * 4u + lane;
					if ( v.kind == IrValKind::Const )
						return emitConst( v, false );
					if ( v.kind == IrValKind::Port ) {
						if ( v.portKind == IrPortKind::Input )
							return "in[i + " + std::to_string( off ) + "]." + v.portName;
						if ( v.portKind == IrPortKind::State ) {
							return ( stateMode == "ref" )
									   ? ( "st_s_" + std::to_string( v.portIndex ) )
									   : ( "vgetq_lane_f32(st_" + std::to_string( v.portIndex ) + "_" +
										   std::to_string( u ) + ", " + std::to_string( lane ) + ")" );
						}
						return ( stateMode == "ref" )
								   ? ( "sp_s_" + std::to_string( v.portIndex ) )
								   : ( "vgetq_lane_f32(sp_" + std::to_string( v.portIndex ) + "_" +
									   std::to_string( u ) + ", " + std::to_string( lane ) + ")" );
					}
					const std::string& nm = ssa.nodes[v.irId].name;
					if ( v.type == ValueType::Float3 ) {
						return "simd_float3{vgetq_lane_f32(b_" + nm + "_x_" + std::to_string( u ) + ", " +
							   std::to_string( lane ) + "), vgetq_lane_f32(b_" + nm + "_y_" + std::to_string( u ) +
							   ", " + std::to_string( lane ) + "), vgetq_lane_f32(b_" + nm + "_z_" +
							   std::to_string( u ) + ", " + std::to_string( lane ) + ")}";
					}
					if ( v.type == ValueType::Bool ) {
						return "(vgetq_lane_u32(b_" + nm + "_" + std::to_string( u ) + ", " + std::to_string( lane ) +
							   ") != 0u)";
					}
					if ( v.type == ValueType::Uint ) {
						return "vgetq_lane_u32(b_" + nm + "_" + std::to_string( u ) + ", " + std::to_string( lane ) +
							   ")";
					}
					return "vgetq_lane_f32(b_" + nm + "_" + std::to_string( u ) + ", " + std::to_string( lane ) + ")";
				};
				for ( size_t u = 0u; u < unroll; ++u ) {
					for ( size_t lane = 0u; lane < 4u; ++lane ) {
						std::string fields;
						for ( size_t oi = 0u; oi < ssa.outputs.size(); ++oi ) {
							if ( oi > 0u )
								fields += ", ";
							fields += extractNeon( ssa.outputs[oi].second, u, lane );
						}
						body.push_back( "        out[i + " + std::to_string( u * 4u + lane ) + "] = Outputs{" + fields +
										"};" );
					}
				}
			}
			body.push_back( "    }" );
		};

		if ( soa || ( inLayout.has_value() && outLayout.has_value() ) ) {
			emitLoop( 2u );
			emitLoop( 1u );
		} else {
			emitLoop( 1u );
		}

		for ( const uint32_t bits : constFOrder ) {
			const auto& [name, lit] = constF.at( bits );
			rows.push_back( "    const float32x4_t " + name + " = vdupq_n_f32(" + lit + ");" );
		}
		for ( const uint32_t u : constUOrder ) {
			rows.push_back( "    const uint32x4_t " + constU.at( u ) + " = vdupq_n_u32(" + std::to_string( u ) + "u);" );
		}
		rows.insert( rows.end(), body.begin(), body.end() );
	}

	// --- Portable 4-Wide simd_float4 Batch Codegen ---
	static void emitBatchBodySimd( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows,
								   std::string_view stateMode, const EvalPortUsage& used ) {
		if ( stateMode == "ref" ) {
			for ( const int32_t idx : used.states ) {
				const std::string si = std::to_string( idx );
				rows.push_back( "    const float st_s_" + si + " = state.levels.weight<" + si + ">();" );
				rows.push_back( "    const simd_float4 st_" + si + " = simd_float4{st_s_" + si + ", st_s_" + si +
								", st_s_" + si + ", st_s_" + si + "};" );
			}
			for ( const int32_t idx : used.springs ) {
				const std::string si = std::to_string( idx );
				rows.push_back( "    const float sp_s_" + si + " = state.springs.value<" + si + ">();" );
				rows.push_back( "    const simd_float4 sp_" + si + " = simd_float4{sp_s_" + si + ", sp_s_" + si +
								", sp_s_" + si + ", sp_s_" + si + "};" );
			}
		}

		rows.push_back( "    for (; i + 4 <= count; i += 4) {" );
		for ( const auto& [k, t] : ast.inputs ) {
			if ( !used.inputs.contains( k ) )
				continue;
			if ( t == ValueType::Float ) {
				rows.push_back( "        const simd_float4 in_" + k + " = simd_float4{in[i + 0]." + k + ", in[i + 1]." +
								k + ", in[i + 2]." + k + ", in[i + 3]." + k + "};" );
			} else if ( t == ValueType::Uint ) {
				rows.push_back( "        const simd_uint4 in_" + k + " = simd_uint4{in[i + 0]." + k + ", in[i + 1]." +
								k + ", in[i + 2]." + k + ", in[i + 3]." + k + "};" );
			} else if ( t == ValueType::Bool ) {
				rows.push_back( "        const simd_int4 in_" + k + " = simd_int4{in[i + 0]." + k +
								" ? -1 : 0, in[i + 1]." + k + " ? -1 : 0, in[i + 2]." + k + " ? -1 : 0, in[i + 3]." +
								k + " ? -1 : 0};" );
			} else {
				for ( const char c : std::string_view( "xyz" ) ) {
					rows.push_back( "        const simd_float4 in_" + k + "_" + c + " = simd_float4{in[i + 0]." + k +
									"." + c + ", in[i + 1]." + k + "." + c + ", in[i + 2]." + k + "." + c +
									", in[i + 3]." + k + "." + c + "};" );
				}
			}
		}
		if ( stateMode == "ptr" ) {
			for ( const int32_t idx : used.states ) {
				const std::string si = std::to_string( idx );
				rows.push_back( "        const simd_float4 st_" + si + " = simd_float4{states[i + 0].levels.weight<" +
								si + ">(), states[i + 1].levels.weight<" + si + ">(), states[i + 2].levels.weight<" +
								si + ">(), states[i + 3].levels.weight<" + si + ">()};" );
			}
			for ( const int32_t idx : used.springs ) {
				const std::string si = std::to_string( idx );
				rows.push_back( "        const simd_float4 sp_" + si + " = simd_float4{states[i + 0].springs.value<" +
								si + ">(), states[i + 1].springs.value<" + si + ">(), states[i + 2].springs.value<" +
								si + ">(), states[i + 3].springs.value<" + si + ">()};" );
			}
		}

		auto bval = [&]( const IrVal& v, char comp = '\0' ) -> std::string {
			if ( v.kind == IrValKind::Const ) {
				if ( v.type == ValueType::Bool ) {
					const char* m = v.constVal.b ? "-1" : "0";
					return std::string( "simd_int4{" ) + m + ", " + m + ", " + m + ", " + m + "}";
				}
				if ( v.type == ValueType::Uint ) {
					const std::string s = std::to_string( v.constVal.u32 ) + "u";
					return "simd_uint4{" + s + ", " + s + ", " + s + ", " + s + "}";
				}
				if ( v.type == ValueType::Float ) {
					const std::string s = compiler_detail::fmtF32( v.constVal.f32 );
					return "simd_float4{" + s + ", " + s + ", " + s + ", " + s + "}";
				}
				const size_t li = ( comp == 'x' ) ? 0u : ( ( comp == 'y' ) ? 1u : 2u );
				const std::string s = compiler_detail::fmtF32( v.constVal.f32x3[li] );
				return "simd_float4{" + s + ", " + s + ", " + s + ", " + s + "}";
			}
			if ( v.kind == IrValKind::Port ) {
				if ( v.portKind == IrPortKind::Input )
					return ( v.type == ValueType::Float3 ) ? ( "in_" + v.portName + "_" + comp ) : ( "in_" + v.portName );
				if ( v.portKind == IrPortKind::State )
					return "st_" + std::to_string( v.portIndex );
				return "sp_" + std::to_string( v.portIndex );
			}
			const std::string& nm = ssa.nodes[v.irId].name;
			return ( v.type == ValueType::Float3 ) ? ( "b_" + nm + "_" + comp ) : ( "b_" + nm );
		};

		auto bexpr = [&]( NodeOp op, const std::vector<IrVal>& args, char comp = '\0' ) -> std::string {
			switch ( op ) {
				case NodeOp::Add:
					return "(" + bval( args[0], comp ) + " + " + bval( args[1], comp ) + ")";
				case NodeOp::Sub:
					return "(" + bval( args[0], comp ) + " - " + bval( args[1], comp ) + ")";
				case NodeOp::Mul:
					return "(" + bval( args[0], comp ) + " * " + bval( args[1], comp ) + ")";
				case NodeOp::Div:
					return "(" + bval( args[0], comp ) + " / " + bval( args[1], comp ) + ")";
				case NodeOp::Gt:
					return "(" + bval( args[0], comp ) + " > " + bval( args[1], comp ) + ")";
				case NodeOp::Lt:
					return "(" + bval( args[0], comp ) + " < " + bval( args[1], comp ) + ")";
				case NodeOp::Le:
					return "(" + bval( args[0], comp ) + " <= " + bval( args[1], comp ) + ")";
				case NodeOp::Ge:
					return "(" + bval( args[0], comp ) + " >= " + bval( args[1], comp ) + ")";
				case NodeOp::Eq:
					return "(" + bval( args[0], comp ) + " == " + bval( args[1], comp ) + ")";
				case NodeOp::Ne:
					return "(" + bval( args[0], comp ) + " != " + bval( args[1], comp ) + ")";
				case NodeOp::Fma:
					return "simd::fma(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ", " +
						   bval( args[2], comp ) + ")";
				case NodeOp::Fms:
					return "simd::fma(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ", -(" +
						   bval( args[2], comp ) + "))";
				case NodeOp::Fnma:
					return "simd::fma(-(" + bval( args[0], comp ) + "), " + bval( args[1], comp ) + ", " +
						   bval( args[2], comp ) + ")";
				case NodeOp::And:
					return "(" + bval( args[0] ) + " & " + bval( args[1] ) + ")";
				case NodeOp::Or:
					return "(" + bval( args[0] ) + " | " + bval( args[1] ) + ")";
				case NodeOp::Not:
					return "(~(" + bval( args[0] ) + "))";
				case NodeOp::Neg:
					return "(-(" + bval( args[0], comp ) + "))";
				case NodeOp::Select:
					return "simd_bitselect(" + bval( args[2], comp ) + ", " + bval( args[1], comp ) + ", " +
						   bval( args[0] ) + ")";
				case NodeOp::Min:
					return "simd_min(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ")";
				case NodeOp::Max:
					return "simd_max(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ")";
				case NodeOp::Clamp:
					return "simd_clamp(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ", " +
						   bval( args[2], comp ) + ")";
				case NodeOp::Sat:
					return "simd_clamp(" + bval( args[0], comp ) +
						   ", simd_float4{0.0f, 0.0f, 0.0f, 0.0f}, simd_float4{1.0f, 1.0f, 1.0f, 1.0f})";
				case NodeOp::Mix:
					return "simd_mix(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ", " +
						   bval( args[2], comp ) + ")";
				case NodeOp::MixConst:
					return "simd::fma(" + bval( args[1], comp ) + ", " + bval( args[2], comp ) + ", " +
						   bval( args[0], comp ) + ")";
				case NodeOp::Smoothstep:
					return "detail::curve4((" + bval( args[2], comp ) + " - " + bval( args[0], comp ) + ") / (" +
						   bval( args[1], comp ) + " - " + bval( args[0], comp ) + "))";
				case NodeOp::SmoothstepConst: {
					const auto& lo = args[0];
					const auto& invSpan = args[1];
					const std::string xe = bval( args[2], comp );
					const size_t li = ( comp == 'x' ) ? 0u : ( ( comp == 'y' ) ? 1u : 2u );
					const bool loZero =
						( lo.type == ValueType::Float )
							? compiler_detail::isZeroConst( lo )
							: ( lo.kind == IrValKind::Const && lo.constVal.f32x3[li] == 0.0f );
					const bool invOne =
						( invSpan.type == ValueType::Float )
							? compiler_detail::isOneConst( invSpan )
							: ( invSpan.kind == IrValKind::Const && invSpan.constVal.f32x3[li] == 1.0f );
					const std::string shifted = loZero ? xe : ( "(" + xe + " - " + bval( lo, comp ) + ")" );
					const std::string scaled = invOne ? shifted : ( "(" + shifted + " * " + bval( invSpan, comp ) + ")" );
					return "detail::curve4(" + scaled + ")";
				}
				case NodeOp::Abs:
					return "simd_abs(" + bval( args[0], comp ) + ")";
				case NodeOp::Dot:
					return "((" + bval( args[0], 'x' ) + " * " + bval( args[1], 'x' ) + ") + (" + bval( args[0], 'y' ) +
						   " * " + bval( args[1], 'y' ) + ") + (" + bval( args[0], 'z' ) + " * " +
						   bval( args[1], 'z' ) + "))";
				case NodeOp::X:
					return bval( args[0], 'x' );
				case NodeOp::Y:
					return bval( args[0], 'y' );
				case NodeOp::Z:
					return bval( args[0], 'z' );
				case NodeOp::Pow:
					return "simd::pow(" + bval( args[0], comp ) + ", " + bval( args[1], comp ) + ")";
				default:
					return "simd::" + std::string( nodeOpName( op ) ) + "(" + bval( args[0], comp ) + ")";
			}
		};

		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			if ( node.type == ValueType::Float3 ) {
				static constexpr std::array<char, 3> kAxes = { 'x', 'y', 'z' };
				if ( node.op == NodeOp::Vec3 ) {
					for ( size_t li = 0u; li < 3u; ++li ) {
						rows.push_back( "        const simd_float4 b_" + node.name + "_" + kAxes[li] + " = " +
										bval( node.args[li] ) + ";" );
					}
				} else {
					for ( const char c : kAxes ) {
						rows.push_back( "        const simd_float4 b_" + node.name + "_" + c + " = " +
										bexpr( node.op, node.args, c ) + ";" );
					}
				}
			} else {
				const char* bt = ( node.type == ValueType::Float )
									 ? "simd_float4"
									 : ( ( node.type == ValueType::Uint ) ? "simd_uint4" : "simd_int4" );
				rows.push_back( "        const " + std::string( bt ) + " b_" + node.name + " = " +
								bexpr( node.op, node.args ) + ";" );
			}
		}

		auto extractLane = [&]( const IrVal& v, size_t lane ) -> std::string {
			if ( v.kind == IrValKind::Const )
				return emitConst( v, false );
			if ( v.kind == IrValKind::Port ) {
				if ( v.portKind == IrPortKind::Input )
					return "in[i + " + std::to_string( lane ) + "]." + v.portName;
				if ( v.portKind == IrPortKind::State ) {
					return ( stateMode == "ref" )
							   ? ( "st_s_" + std::to_string( v.portIndex ) )
							   : ( "st_" + std::to_string( v.portIndex ) + "[" + std::to_string( lane ) + "]" );
				}
				return ( stateMode == "ref" )
						   ? ( "sp_s_" + std::to_string( v.portIndex ) )
						   : ( "sp_" + std::to_string( v.portIndex ) + "[" + std::to_string( lane ) + "]" );
			}
			const std::string& nm = ssa.nodes[v.irId].name;
			if ( v.type == ValueType::Float3 ) {
				return "simd_float3{b_" + nm + "_x[" + std::to_string( lane ) + "], b_" + nm + "_y[" +
					   std::to_string( lane ) + "], b_" + nm + "_z[" + std::to_string( lane ) + "]}";
			}
			if ( v.type == ValueType::Bool )
				return "(b_" + nm + "[" + std::to_string( lane ) + "] != 0)";
			return "b_" + nm + "[" + std::to_string( lane ) + "]";
		};

		for ( size_t lane = 0u; lane < 4u; ++lane ) {
			std::string fields;
			for ( size_t oi = 0u; oi < ssa.outputs.size(); ++oi ) {
				if ( oi > 0u )
					fields += ", ";
				fields += extractLane( ssa.outputs[oi].second, lane );
			}
			rows.push_back( "        out[i + " + std::to_string( lane ) + "] = Outputs{" + fields + "};" );
		}
		rows.push_back( "    }" );
	}

	static void emitBatch( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows,
						   std::string_view stateMode ) {
		std::string sig;
		std::string scalarTail;
		if ( stateMode.empty() ) {
			sig = "inline void evaluateBatch(const Inputs* in, Outputs* out, size_t count) noexcept {";
			scalarTail = "out[i] = evaluate(in[i]);";
		} else if ( stateMode == "ref" ) {
			sig = "inline void evaluateBatch(const Inputs* in, const State& state, Outputs* out, size_t count) noexcept {";
			scalarTail = "out[i] = evaluate(in[i], state);";
		} else {
			sig = "inline void evaluateBatch(const Inputs* in, const State* states, Outputs* out, size_t count) noexcept {";
			scalarTail = "out[i] = evaluate(in[i], states[i]);";
		}
		const EvalPortUsage used = collectEvalPorts( ssa );
		rows.push_back( sig );
		rows.push_back( "    (void)in;" );
		if ( stateMode == "ref" )
			rows.push_back( "    (void)state;" );
		else if ( stateMode == "ptr" )
			rows.push_back( "    (void)states;" );
		rows.push_back( "    size_t i = 0;" );

		std::vector<std::string> neon;
		std::vector<std::string> simd;
		emitNeonBody( ast, ssa, neon, stateMode, used, false );
		emitBatchBodySimd( ast, ssa, simd, stateMode, used );
		neon = compiler_detail::pruneUnreadBatchLines( neon );
		simd = compiler_detail::pruneUnreadBatchLines( simd );

		rows.push_back( "#if defined(__ARM_NEON) && defined(__aarch64__)" );
		rows.insert( rows.end(), neon.begin(), neon.end() );
		rows.push_back( "#else" );
		rows.insert( rows.end(), simd.begin(), simd.end() );
		rows.push_back( "#endif" );
		rows.push_back( "    for (; i < count; ++i) {" );
		rows.push_back( "        " + scalarTail );
		rows.push_back( "    }" );
		rows.push_back( "}" );
	}

	static void emitSoaStructs( const GraphAst& ast, std::vector<std::string>& rows ) {
		rows.push_back( "struct InputsSoA {" );
		for ( const auto& [k, t] : ast.inputs ) {
			if ( t == ValueType::Float )
				rows.push_back( "    const float* " + k + " = nullptr;" );
			else if ( t == ValueType::Float3 ) {
				for ( const char c : std::string_view( "xyz" ) )
					rows.push_back( "    const float* " + k + "_" + c + " = nullptr;" );
			} else if ( t == ValueType::Uint )
				rows.push_back( "    const uint32_t* " + k + " = nullptr;" );
			else
				rows.push_back( "    const uint8_t* " + k + " = nullptr;" );
		}
		rows.push_back( "};" );
		rows.push_back( "struct OutputsSoA {" );
		for ( const auto& [k, t] : ast.outputTypes ) {
			if ( t == ValueType::Float )
				rows.push_back( "    float* " + k + " = nullptr;" );
			else if ( t == ValueType::Float3 ) {
				for ( const char c : std::string_view( "xyz" ) )
					rows.push_back( "    float* " + k + "_" + c + " = nullptr;" );
			} else if ( t == ValueType::Uint )
				rows.push_back( "    uint32_t* " + k + " = nullptr;" );
			else
				rows.push_back( "    uint8_t* " + k + " = nullptr;" );
		}
		rows.push_back( "};" );
	}

	static void emitBatchSoa( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows,
							  std::string_view stateMode ) {
		std::string sig;
		std::string evalCall;
		if ( stateMode.empty() ) {
			sig = "inline void evaluateBatchSoA(const InputsSoA& in, OutputsSoA& out, size_t count) noexcept {";
			evalCall = "evaluate(sIn)";
		} else if ( stateMode == "ref" ) {
			sig = "inline void evaluateBatchSoA(const InputsSoA& in, const State& state, OutputsSoA& out, size_t count) noexcept {";
			evalCall = "evaluate(sIn, state)";
		} else {
			sig = "inline void evaluateBatchSoA(const InputsSoA& in, const State* states, OutputsSoA& out, size_t count) noexcept {";
			evalCall = "evaluate(sIn, states[i])";
		}
		const EvalPortUsage used = collectEvalPorts( ssa );
		rows.push_back( sig );
		rows.push_back( "    (void)in;" );
		if ( stateMode == "ref" )
			rows.push_back( "    (void)state;" );
		else if ( stateMode == "ptr" )
			rows.push_back( "    (void)states;" );
		rows.push_back( "    size_t i = 0;" );

		std::vector<std::string> neon;
		emitNeonBody( ast, ssa, neon, stateMode, used, true );
		neon = compiler_detail::pruneUnreadBatchLines( neon );
		rows.push_back( "#if defined(__ARM_NEON) && defined(__aarch64__)" );
		rows.insert( rows.end(), neon.begin(), neon.end() );
		rows.push_back( "#endif" );

		rows.push_back( "    for (; i < count; ++i) {" );
		std::string inInits;
		for ( size_t ii = 0u; ii < ast.inputs.size(); ++ii ) {
			if ( ii > 0u )
				inInits += ", ";
			const auto& [k, t] = ast.inputs[ii];
			if ( !used.inputs.contains( k ) ) {
				if ( t == ValueType::Float )
					inInits += "0.0f";
				else if ( t == ValueType::Float3 )
					inInits += "simd_float3{0.0f, 0.0f, 0.0f}";
				else if ( t == ValueType::Uint )
					inInits += "0u";
				else
					inInits += "false";
			} else if ( t == ValueType::Float ) {
				inInits += "in." + k + "[i]";
			} else if ( t == ValueType::Float3 ) {
				inInits += "simd_float3{in." + k + "_x[i], in." + k + "_y[i], in." + k + "_z[i]}";
			} else if ( t == ValueType::Uint ) {
				inInits += "in." + k + "[i]";
			} else {
				inInits += "(in." + k + "[i] != 0u)";
			}
		}
		rows.push_back( "        const Inputs sIn{" + inInits + "};" );
		rows.push_back( "        const Outputs sOut = " + evalCall + ";" );
		for ( const auto& [ok, ot] : ast.outputTypes ) {
			if ( ot == ValueType::Float )
				rows.push_back( "        out." + ok + "[i] = sOut." + ok + ";" );
			else if ( ot == ValueType::Float3 ) {
				for ( const char c : std::string_view( "xyz" ) )
					rows.push_back( "        out." + ok + "_" + c + "[i] = sOut." + ok + "." + c + ";" );
			} else if ( ot == ValueType::Uint )
				rows.push_back( "        out." + ok + "[i] = sOut." + ok + ";" );
			else
				rows.push_back( "        out." + ok + "[i] = sOut." + ok + " ? 1u : 0u;" );
		}
		rows.push_back( "    }" );
		rows.push_back( "}" );
	}

	// --- Forward-Mode Automatic Differentiation (Dual<float> / Dual3) ---
	static void emitDual( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows ) {
		auto dualType = []( ValueType t ) noexcept -> std::string_view {
			switch ( t ) {
				case ValueType::Float:
					return "::engine::graph::Dual<float>";
				case ValueType::Float3:
					return "::engine::graph::Dual3";
				case ValueType::Uint:
					return "uint32_t";
				case ValueType::Bool:
					return "bool";
			}
			return "float";
		};

		rows.push_back( "struct DualInputs {" );
		for ( const auto& [k, t] : ast.inputs )
			rows.push_back( "    " + std::string( dualType( t ) ) + " " + k + ";" );
		rows.push_back( "    static DualInputs fromPrimal(const Inputs& in) noexcept {" );
		rows.push_back( "        (void)in;" );
		std::string initParts;
		for ( size_t i = 0u; i < ast.inputs.size(); ++i ) {
			if ( i > 0u )
				initParts += ", ";
			const auto& [k, t] = ast.inputs[i];
			if ( t == ValueType::Float )
				initParts += "::engine::graph::Dual<float>{in." + k + ", 0.0f}";
			else if ( t == ValueType::Float3 )
				initParts += "::engine::graph::Dual3{in." + k + ", simd_float3{0.0f, 0.0f, 0.0f}}";
			else
				initParts += "in." + k;
		}
		rows.push_back( "        return DualInputs{" + initParts + "};" );
		rows.push_back( "    }" );
		rows.push_back( "};" );

		rows.push_back( "struct DualOutputs {" );
		for ( const auto& [k, t] : ast.outputTypes )
			rows.push_back( "    " + std::string( dualType( t ) ) + " " + k + ";" );
		rows.push_back( "};" );

		const EvalPortUsage used = collectEvalPorts( ssa );

		auto dscalar = [&]( const IrVal& v ) -> std::string {
			if ( v.kind == IrValKind::Const )
				return emitConst( v, false );
			if ( v.kind == IrValKind::Port ) {
				if ( v.portKind == IrPortKind::Input )
					return "source." + v.portName;
				if ( v.portKind == IrPortKind::State )
					return "st_" + std::to_string( v.portIndex );
				return "sp_" + std::to_string( v.portIndex );
			}
			return "d_" + ssa.nodes[v.irId].name;
		};
		auto dval = [&]( const IrVal& v ) -> std::string {
			if ( v.kind == IrValKind::Const ) {
				if ( v.type == ValueType::Float )
					return "::engine::graph::Dual<float>{" + compiler_detail::fmtF32( v.constVal.f32 ) + ", 0.0f}";
				if ( v.type == ValueType::Float3 ) {
					return "::engine::graph::Dual3{simd_float3{" + compiler_detail::fmtF32( v.constVal.f32x3[0] ) +
						   ", " + compiler_detail::fmtF32( v.constVal.f32x3[1] ) + ", " +
						   compiler_detail::fmtF32( v.constVal.f32x3[2] ) + "}, simd_float3{0.0f, 0.0f, 0.0f}}";
				}
				return emitConst( v, false );
			}
			if ( v.kind == IrValKind::Port ) {
				if ( v.portKind == IrPortKind::Input )
					return "source." + v.portName;
				if ( v.portKind == IrPortKind::State )
					return "::engine::graph::Dual<float>{st_" + std::to_string( v.portIndex ) + ", 0.0f}";
				return "::engine::graph::Dual<float>{sp_" + std::to_string( v.portIndex ) + ", 0.0f}";
			}
			return "d_" + ssa.nodes[v.irId].name;
		};
		auto dvec3 = [&]( const IrVal& v ) -> std::string {
			return ( v.type == ValueType::Float3 ) ? dval( v ) : ( "::engine::graph::Dual3::splat(" + dval( v ) + ")" );
		};

		auto dexpr = [&]( const IrNode& node ) -> std::string {
			const NodeOp op = node.op;
			const ValueType rtype = node.type;
			const auto& args = node.args;
			const bool isVec = ( rtype == ValueType::Float3 );
			const bool isUint = ( rtype == ValueType::Uint );

			if ( op == NodeOp::Dot )
				return "::engine::graph::ad::dot(" + dscalar( args[0] ) + ", " + dscalar( args[1] ) + ")";
			if ( op == NodeOp::X || op == NodeOp::Y || op == NodeOp::Z )
				return dval( args[0] ) + "." + std::string( nodeOpName( op ) ) + "()";
			if ( op == NodeOp::Vec3 )
				return "::engine::graph::Dual3{" + dval( args[0] ) + ", " + dval( args[1] ) + ", " + dval( args[2] ) +
					   "}";
			if ( op == NodeOp::Fma )
				return "((" + dscalar( args[0] ) + " * " + dscalar( args[1] ) + ") + " + dscalar( args[2] ) + ")";
			if ( op == NodeOp::Fms )
				return "((" + dscalar( args[0] ) + " * " + dscalar( args[1] ) + ") - " + dscalar( args[2] ) + ")";
			if ( op == NodeOp::Fnma )
				return "(" + dscalar( args[2] ) + " - (" + dscalar( args[0] ) + " * " + dscalar( args[1] ) + "))";
			if ( op == NodeOp::Add || op == NodeOp::Sub || op == NodeOp::Mul || op == NodeOp::Div ) {
				const char s = ( op == NodeOp::Add ) ? '+' : ( ( op == NodeOp::Sub ) ? '-' : ( ( op == NodeOp::Mul ) ? '*' : '/' ) );
				return "(" + dscalar( args[0] ) + " " + s + " " + dscalar( args[1] ) + ")";
			}
			if ( op == NodeOp::Lt || op == NodeOp::Le || op == NodeOp::Gt || op == NodeOp::Ge || op == NodeOp::Eq ||
				 op == NodeOp::Ne || op == NodeOp::And || op == NodeOp::Or ) {
				const char* sym = "==";
				if ( op == NodeOp::Lt )
					sym = "<";
				else if ( op == NodeOp::Le )
					sym = "<=";
				else if ( op == NodeOp::Gt )
					sym = ">";
				else if ( op == NodeOp::Ge )
					sym = ">=";
				else if ( op == NodeOp::Ne )
					sym = "!=";
				else if ( op == NodeOp::And )
					sym = "&&";
				else if ( op == NodeOp::Or )
					sym = "||";
				return "(" + dval( args[0] ) + " " + sym + " " + dval( args[1] ) + ")";
			}
			if ( op == NodeOp::Neg )
				return "-(" + dscalar( args[0] ) + ")";
			if ( op == NodeOp::Not )
				return "!(" + dscalar( args[0] ) + ")";
			if ( op == NodeOp::Select )
				return "(" + dscalar( args[0] ) + " ? " + dval( args[1] ) + " : " + dval( args[2] ) + ")";
			if ( isUint ) {
				const std::string a = dscalar( args[0] );
				const std::string b = dscalar( args[1] );
				if ( op == NodeOp::Min )
					return "((" + a + ") < (" + b + ") ? (" + a + ") : (" + b + "))";
				if ( op == NodeOp::Max )
					return "((" + a + ") > (" + b + ") ? (" + a + ") : (" + b + "))";
				if ( op == NodeOp::Clamp ) {
					const std::string mx = "((" + a + ") > (" + b + ") ? (" + a + ") : (" + b + "))";
					return "((" + mx + ") < (" + dscalar( args[2] ) + ") ? (" + mx + ") : (" + dscalar( args[2] ) + "))";
				}
			}
			if ( op == NodeOp::MixConst )
				return "(" + dscalar( args[0] ) + " + (" + dscalar( args[1] ) + " * " + dscalar( args[2] ) + "))";
			if ( op == NodeOp::Smoothstep ) {
				const char* cfn = isVec ? "curve3" : "curve";
				const std::string xe = isVec ? dvec3( args[2] ) : dscalar( args[2] );
				return std::string( "::engine::graph::ad::" ) + cfn + "((" + xe + " - " + dscalar( args[0] ) +
					   ") / (" + dscalar( args[1] ) + " - " + dscalar( args[0] ) + "))";
			}
			if ( op == NodeOp::SmoothstepConst ) {
				const char* cfn = isVec ? "curve3" : "curve";
				const std::string xe = isVec ? dvec3( args[2] ) : dscalar( args[2] );
				const std::string shifted =
					compiler_detail::isZeroConst( args[0] ) ? xe : ( "(" + xe + " - " + dscalar( args[0] ) + ")" );
				const std::string scaled = compiler_detail::isOneConst( args[1] )
											   ? shifted
											   : ( "(" + shifted + " * " + dscalar( args[1] ) + ")" );
				return std::string( "::engine::graph::ad::" ) + cfn + "(" + scaled + ")";
			}
			std::string call = "::engine::graph::ad::" + std::string( nodeOpName( op ) ) + "(";
			for ( size_t i = 0u; i < args.size(); ++i ) {
				if ( i > 0u )
					call += ", ";
				call += isVec ? dvec3( args[i] ) : dval( args[i] );
			}
			call.push_back( ')' );
			return call;
		};

		const std::string extra = ast.hasState() ? ", const State& state" : "";
		rows.push_back( "inline DualOutputs evaluateDual(const DualInputs& source" + extra + ") noexcept {" );
		rows.push_back( "    (void)source;" );
		if ( ast.hasState() ) {
			rows.push_back( "    (void)state;" );
			for ( const int32_t idx : used.states ) {
				rows.push_back( "    const float st_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const int32_t idx : used.springs ) {
				rows.push_back( "    const float sp_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
			}
		}
		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			rows.push_back( "    const " + std::string( dualType( node.type ) ) + " d_" + node.name + " = " +
							dexpr( node ) + ";" );
		}
		std::string outs;
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			if ( i > 0u )
				outs += ", ";
			outs += dval( ssa.outputs[i].second );
		}
		rows.push_back( "    return DualOutputs{" + outs + "};" );
		rows.push_back( "}" );
	}

	// --- Reverse-Mode Automatic Differentiation (Backpropagation / VJP) ---
	static void emitReverseAd( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows ) {
		auto isDiffType = []( ValueType t ) noexcept -> bool {
			return t == ValueType::Float || t == ValueType::Float3;
		};

		rows.push_back( "struct AdjointInputs {" );
		bool anyDiffIn = false;
		for ( const auto& [k, t] : ast.inputs ) {
			if ( t == ValueType::Float ) {
				rows.push_back( "    float " + k + " = 0.0f;" );
				anyDiffIn = true;
			} else if ( t == ValueType::Float3 ) {
				rows.push_back( "    simd_float3 " + k + "{0.0f, 0.0f, 0.0f};" );
				anyDiffIn = true;
			}
		}
		if ( !anyDiffIn )
			rows.push_back( "    uint8_t unused = 0u;" );
		rows.push_back( "};" );

		rows.push_back( "struct AdjointOutputs {" );
		bool anyDiffOut = false;
		for ( const auto& [k, t] : ast.outputTypes ) {
			if ( t == ValueType::Float ) {
				rows.push_back( "    float " + k + " = 0.0f;" );
				anyDiffOut = true;
			} else if ( t == ValueType::Float3 ) {
				rows.push_back( "    simd_float3 " + k + "{0.0f, 0.0f, 0.0f};" );
				anyDiffOut = true;
			}
		}
		if ( !anyDiffOut )
			rows.push_back( "    uint8_t unused = 0u;" );
		rows.push_back( "};" );

		const EvalPortUsage used = collectEvalPorts( ssa );
		const std::string extra = ast.hasState() ? ", const State& state" : "";
		rows.push_back( "inline AdjointInputs evaluateReverseAd(const Inputs& source" + extra +
						", const AdjointOutputs& outGrads, Outputs* primalOut = nullptr) noexcept {" );
		rows.push_back( "    (void)source;" );
		rows.push_back( "    (void)outGrads;" );
		if ( ast.hasState() ) {
			rows.push_back( "    (void)state;" );
			for ( const int32_t idx : used.states ) {
				rows.push_back( "    const float st_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const int32_t idx : used.springs ) {
				rows.push_back( "    const float sp_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
			}
		}

		// Forward primal sweep
		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			rows.push_back( "    const " + std::string( cppTypeName( node.type ) ) + " v_" + node.name + " = " +
							emitExpr( ssa, node, false, ast.hasState() ) + ";" );
		}
		std::string outExprs;
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			if ( i > 0u )
				outExprs += ", ";
			outExprs += emitVal( ssa, ssa.outputs[i].second, false, ast.hasState() );
		}
		rows.push_back( "    if (primalOut) *primalOut = Outputs{" + outExprs + "};" );

		// Adjoint storage initialization
		rows.push_back( "    AdjointInputs gradIn{};" );
		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			if ( node.type == ValueType::Float )
				rows.push_back( "    float adj_" + node.name + " = 0.0f;" );
			else if ( node.type == ValueType::Float3 )
				rows.push_back( "    simd_float3 adj_" + node.name + "{0.0f, 0.0f, 0.0f};" );
		}

		auto canAccumTarget = [&]( const IrVal& v ) noexcept -> bool {
			if ( !isDiffType( v.type ) )
				return false;
			if ( v.kind == IrValKind::Ref )
				return true;
			return v.kind == IrValKind::Port && v.portKind == IrPortKind::Input;
		};
		auto adjTarget = [&]( const IrVal& v ) -> std::string {
			if ( v.kind == IrValKind::Ref )
				return "adj_" + ssa.nodes[v.irId].name;
			return "gradIn." + v.portName;
		};
		auto emitAccum = [&]( const IrVal& target, const std::string& gradExpr, ValueType gradType,
							  std::string_view indent = "    " ) {
			if ( !canAccumTarget( target ) )
				return;
			if ( target.type == ValueType::Float && gradType == ValueType::Float3 ) {
				rows.push_back( std::string( indent ) + adjTarget( target ) + " += detail::sum3(" + gradExpr + ");" );
			} else {
				rows.push_back( std::string( indent ) + adjTarget( target ) + " += " + gradExpr + ";" );
			}
		};

		// Seed output adjoints
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			const auto& [ok, ov] = ssa.outputs[i];
			const ValueType ot = ast.outputTypes[i].second;
			if ( isDiffType( ot ) )
				emitAccum( ov, "outGrads." + ok, ot );
		}

		auto val = [&]( const IrVal& v ) { return emitVal( ssa, v, false, ast.hasState() ); };
		auto v3 = [&]( const IrVal& v ) { return emitVec3Arg( ssa, v, false, ast.hasState() ); };

		// Reverse sweep over SSA nodes
		for ( auto it = ssa.evalOrder.rbegin(); it != ssa.evalOrder.rend(); ++it ) {
			const IrNode& node = ssa.nodes[*it];
			if ( !isDiffType( node.type ) )
				continue;
			const std::string g = "adj_" + node.name;
			const std::string vn = "v_" + node.name;
			const ValueType rt = node.type;
			const bool isVec = ( rt == ValueType::Float3 );
			auto argExpr = [&]( const IrVal& a ) { return isVec ? v3( a ) : val( a ); };

			switch ( node.op ) {
				case NodeOp::Add:
					emitAccum( node.args[0], g, rt );
					emitAccum( node.args[1], g, rt );
					break;
				case NodeOp::Sub:
					emitAccum( node.args[0], g, rt );
					emitAccum( node.args[1], "-(" + g + ")", rt );
					break;
				case NodeOp::Mul:
					emitAccum( node.args[0], "(" + g + " * " + argExpr( node.args[1] ) + ")", rt );
					emitAccum( node.args[1], "(" + g + " * " + argExpr( node.args[0] ) + ")", rt );
					break;
				case NodeOp::Div: {
					const std::string b = argExpr( node.args[1] );
					emitAccum( node.args[0], "(" + g + " / " + b + ")", rt );
					emitAccum( node.args[1], "(-(" + g + ") * (" + vn + " / " + b + "))", rt );
					break;
				}
				case NodeOp::Fma:
					emitAccum( node.args[0], "(" + g + " * " + argExpr( node.args[1] ) + ")", rt );
					emitAccum( node.args[1], "(" + g + " * " + argExpr( node.args[0] ) + ")", rt );
					emitAccum( node.args[2], g, rt );
					break;
				case NodeOp::Fms:
					emitAccum( node.args[0], "(" + g + " * " + argExpr( node.args[1] ) + ")", rt );
					emitAccum( node.args[1], "(" + g + " * " + argExpr( node.args[0] ) + ")", rt );
					emitAccum( node.args[2], "-(" + g + ")", rt );
					break;
				case NodeOp::Fnma:
					emitAccum( node.args[0], "(-(" + g + ") * " + argExpr( node.args[1] ) + ")", rt );
					emitAccum( node.args[1], "(-(" + g + ") * " + argExpr( node.args[0] ) + ")", rt );
					emitAccum( node.args[2], g, rt );
					break;
				case NodeOp::Neg:
					emitAccum( node.args[0], "-(" + g + ")", rt );
					break;
				case NodeOp::Abs: {
					if ( !canAccumTarget( node.args[0] ) )
						break;
					if ( !isVec ) {
						const std::string a = val( node.args[0] );
						emitAccum( node.args[0], "(" + a + " > 0.0f ? " + g + " : (" + a + " < 0.0f ? -(" + g +
													 ") : 0.0f))",
								   ValueType::Float );
					} else {
						const std::string a = v3( node.args[0] );
						rows.push_back( "    { const simd_float3 _a = " + a +
										"; const simd_float3 _dg{_a.x > 0.0f ? " + g + ".x : (_a.x < 0.0f ? -" + g +
										".x : 0.0f), _a.y > 0.0f ? " + g + ".y : (_a.y < 0.0f ? -" + g +
										".y : 0.0f), _a.z > 0.0f ? " + g + ".z : (_a.z < 0.0f ? -" + g + ".z : 0.0f)};" );
						emitAccum( node.args[0], "_dg", ValueType::Float3, "      " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Sqrt: {
					if ( !canAccumTarget( node.args[0] ) )
						break;
					if ( !isVec ) {
						emitAccum( node.args[0], "(" + vn + " > 0.0f ? (0.5f * " + g + " / " + vn + ") : 0.0f)",
								   ValueType::Float );
					} else {
						rows.push_back( "    { const simd_float3 _dg{" + vn + ".x > 0.0f ? (0.5f * " + g + ".x / " + vn +
										".x) : 0.0f, " + vn + ".y > 0.0f ? (0.5f * " + g + ".y / " + vn +
										".y) : 0.0f, " + vn + ".z > 0.0f ? (0.5f * " + g + ".z / " + vn +
										".z) : 0.0f};" );
						emitAccum( node.args[0], "_dg", ValueType::Float3, "      " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Exp:
					emitAccum( node.args[0], "(" + g + " * " + vn + ")", rt );
					break;
				case NodeOp::Log:
					emitAccum( node.args[0], "(" + g + " / " + argExpr( node.args[0] ) + ")", rt );
					break;
				case NodeOp::Sin:
					emitAccum( node.args[0],
							   "(" + g + " * " + ( isVec ? "simd::cos(" : "std::cos(" ) + argExpr( node.args[0] ) + "))",
							   rt );
					break;
				case NodeOp::Cos:
					emitAccum( node.args[0],
							   "(-(" + g + ") * " + ( isVec ? "simd::sin(" : "std::sin(" ) + argExpr( node.args[0] ) +
								   "))",
							   rt );
					break;
				case NodeOp::Pow: {
					const bool needA = canAccumTarget( node.args[0] );
					const bool needB = canAccumTarget( node.args[1] );
					if ( !needA && !needB )
						break;
					if ( !isVec ) {
						const std::string a = val( node.args[0] );
						const std::string b = val( node.args[1] );
						if ( needA ) {
							emitAccum( node.args[0],
									   "(" + b + " != 0.0f ? (" + g + " * " + b + " * std::pow(" + a + ", " + b +
										   " - 1.0f)) : 0.0f)",
									   ValueType::Float );
						}
						if ( needB ) {
							emitAccum( node.args[1],
									   "(" + a + " > 0.0f ? (" + g + " * " + vn + " * std::log(" + a + ")) : 0.0f)",
									   ValueType::Float );
						}
					} else {
						rows.push_back( "    { const simd_float3 _a = " + v3( node.args[0] ) +
										"; const simd_float3 _b = " + v3( node.args[1] ) + "; (void)_a; (void)_b;" );
						if ( needA ) {
							rows.push_back( "      const simd_float3 _da{_b.x != 0.0f ? (" + g +
											".x * _b.x * std::pow(_a.x, _b.x - 1.0f)) : 0.0f, _b.y != 0.0f ? (" + g +
											".y * _b.y * std::pow(_a.y, _b.y - 1.0f)) : 0.0f, _b.z != 0.0f ? (" + g +
											".z * _b.z * std::pow(_a.z, _b.z - 1.0f)) : 0.0f};" );
							emitAccum( node.args[0], "_da", ValueType::Float3, "      " );
						}
						if ( needB ) {
							rows.push_back( "      const simd_float3 _db{_a.x > 0.0f ? (" + g + ".x * " + vn +
											".x * std::log(_a.x)) : 0.0f, _a.y > 0.0f ? (" + g + ".y * " + vn +
											".y * std::log(_a.y)) : 0.0f, _a.z > 0.0f ? (" + g + ".z * " + vn +
											".z * std::log(_a.z)) : 0.0f};" );
							emitAccum( node.args[1], "_db", ValueType::Float3, "      " );
						}
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Min:
				case NodeOp::Max: {
					const bool needA = canAccumTarget( node.args[0] );
					const bool needB = canAccumTarget( node.args[1] );
					if ( !needA && !needB )
						break;
					const char* cmp = ( node.op == NodeOp::Min ) ? "<=" : ">=";
					if ( !isVec ) {
						const std::string a = val( node.args[0] );
						const std::string b = val( node.args[1] );
						if ( needA )
							emitAccum( node.args[0], "(" + a + " " + cmp + " " + b + " ? " + g + " : 0.0f)",
									   ValueType::Float );
						if ( needB )
							emitAccum( node.args[1], "(" + a + " " + cmp + " " + b + " ? 0.0f : " + g + ")",
									   ValueType::Float );
					} else {
						rows.push_back( "    { const simd_float3 _a = " + v3( node.args[0] ) +
										"; const simd_float3 _b = " + v3( node.args[1] ) + "; (void)_a; (void)_b;" );
						if ( needA ) {
							rows.push_back( "      const simd_float3 _da{_a.x " + std::string( cmp ) + " _b.x ? " + g +
											".x : 0.0f, _a.y " + std::string( cmp ) + " _b.y ? " + g +
											".y : 0.0f, _a.z " + std::string( cmp ) + " _b.z ? " + g + ".z : 0.0f};" );
							emitAccum( node.args[0], "_da", ValueType::Float3, "      " );
						}
						if ( needB ) {
							rows.push_back( "      const simd_float3 _db{_a.x " + std::string( cmp ) + " _b.x ? 0.0f : " +
											g + ".x, _a.y " + std::string( cmp ) + " _b.y ? 0.0f : " + g + ".y, _a.z " +
											std::string( cmp ) + " _b.z ? 0.0f : " + g + ".z};" );
							emitAccum( node.args[1], "_db", ValueType::Float3, "      " );
						}
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Sat: {
					if ( !canAccumTarget( node.args[0] ) )
						break;
					if ( !isVec ) {
						const std::string x = val( node.args[0] );
						emitAccum( node.args[0], "((" + x + " > 0.0f && " + x + " < 1.0f) ? " + g + " : 0.0f)",
								   ValueType::Float );
					} else {
						rows.push_back( "    { const simd_float3 _x = " + v3( node.args[0] ) +
										"; const simd_float3 _dx{(_x.x > 0.0f && _x.x < 1.0f) ? " + g +
										".x : 0.0f, (_x.y > 0.0f && _x.y < 1.0f) ? " + g +
										".y : 0.0f, (_x.z > 0.0f && _x.z < 1.0f) ? " + g + ".z : 0.0f};" );
						emitAccum( node.args[0], "_dx", ValueType::Float3, "      " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Clamp: {
					const bool needX = canAccumTarget( node.args[0] );
					const bool needLo = canAccumTarget( node.args[1] );
					const bool needHi = canAccumTarget( node.args[2] );
					if ( !needX && !needLo && !needHi )
						break;
					if ( !isVec ) {
						rows.push_back( "    { const float _x = " + val( node.args[0] ) + "; const float _lo = " +
										val( node.args[1] ) + "; const float _hi = " + val( node.args[2] ) +
										"; const float _m = (_x >= _lo) ? _x : _lo;" );
						if ( needX )
							emitAccum( node.args[0], "((_m <= _hi && _x >= _lo) ? " + g + " : 0.0f)", ValueType::Float,
									   "      " );
						if ( needLo )
							emitAccum( node.args[1], "((_m <= _hi && _x < _lo) ? " + g + " : 0.0f)", ValueType::Float,
									   "      " );
						if ( needHi )
							emitAccum( node.args[2], "((_m > _hi) ? " + g + " : 0.0f)", ValueType::Float, "      " );
						rows.push_back( "    }" );
					} else {
						rows.push_back( "    { const simd_float3 _x = " + v3( node.args[0] ) +
										"; const simd_float3 _lo = " + v3( node.args[1] ) +
										"; const simd_float3 _hi = " + v3( node.args[2] ) +
										"; const simd_float3 _m{(_x.x >= _lo.x) ? _x.x : _lo.x, (_x.y >= _lo.y) ? _x.y : _lo.y, (_x.z >= _lo.z) ? _x.z : _lo.z};" );
						if ( needX ) {
							rows.push_back( "      const simd_float3 _dx{(_m.x <= _hi.x && _x.x >= _lo.x) ? " + g +
											".x : 0.0f, (_m.y <= _hi.y && _x.y >= _lo.y) ? " + g +
											".y : 0.0f, (_m.z <= _hi.z && _x.z >= _lo.z) ? " + g + ".z : 0.0f};" );
							emitAccum( node.args[0], "_dx", ValueType::Float3, "      " );
						}
						if ( needLo ) {
							rows.push_back( "      const simd_float3 _dlo{(_m.x <= _hi.x && _x.x < _lo.x) ? " + g +
											".x : 0.0f, (_m.y <= _hi.y && _x.y < _lo.y) ? " + g +
											".y : 0.0f, (_m.z <= _hi.z && _x.z < _lo.z) ? " + g + ".z : 0.0f};" );
							emitAccum( node.args[1], "_dlo", ValueType::Float3, "      " );
						}
						if ( needHi ) {
							rows.push_back( "      const simd_float3 _dhi{(_m.x > _hi.x) ? " + g +
											".x : 0.0f, (_m.y > _hi.y) ? " + g + ".y : 0.0f, (_m.z > _hi.z) ? " + g +
											".z : 0.0f};" );
							emitAccum( node.args[2], "_dhi", ValueType::Float3, "      " );
						}
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Mix: {
					const std::string a = argExpr( node.args[0] );
					const std::string b = argExpr( node.args[1] );
					const std::string t = argExpr( node.args[2] );
					const std::string one = isVec ? "simd_float3{1.0f, 1.0f, 1.0f}" : "1.0f";
					emitAccum( node.args[0], "(" + g + " * (" + one + " - " + t + "))", rt );
					emitAccum( node.args[1], "(" + g + " * " + t + ")", rt );
					emitAccum( node.args[2], "(" + g + " * (" + b + " - " + a + "))", rt );
					break;
				}
				case NodeOp::MixConst: {
					emitAccum( node.args[0], g, rt );
					emitAccum( node.args[1], "(" + g + " * " + argExpr( node.args[2] ) + ")", rt );
					emitAccum( node.args[2], "(" + g + " * " + argExpr( node.args[1] ) + ")", rt );
					break;
				}
				case NodeOp::Smoothstep: {
					const bool needLo = canAccumTarget( node.args[0] );
					const bool needHi = canAccumTarget( node.args[1] );
					const bool needX = canAccumTarget( node.args[2] );
					if ( !needLo && !needHi && !needX )
						break;
					if ( !isVec ) {
						rows.push_back( "    { const float _lo = " + val( node.args[0] ) + "; const float _hi = " +
										val( node.args[1] ) + "; const float _x = " + val( node.args[2] ) +
										"; const float _inv = 1.0f / (_hi - _lo); const float _u = (_x - _lo) * _inv;" );
						rows.push_back( "      const float _du = (_u > 0.0f && _u < 1.0f) ? (" + g +
										" * 6.0f * _u * (1.0f - _u)) : 0.0f;" );
						if ( needX )
							emitAccum( node.args[2], "(_du * _inv)", ValueType::Float, "      " );
						if ( needLo )
							emitAccum( node.args[0], "(_du * (_u - 1.0f) * _inv)", ValueType::Float, "      " );
						if ( needHi )
							emitAccum( node.args[1], "(-_du * _u * _inv)", ValueType::Float, "      " );
						rows.push_back( "    }" );
					} else {
						rows.push_back( "    { const simd_float3 _lo = " + v3( node.args[0] ) +
										"; const simd_float3 _hi = " + v3( node.args[1] ) +
										"; const simd_float3 _x = " + v3( node.args[2] ) +
										"; const simd_float3 _inv = simd_float3{1.0f, 1.0f, 1.0f} / (_hi - _lo);" );
						rows.push_back( "      const simd_float3 _u = (_x - _lo) * _inv;" );
						rows.push_back( "      const simd_float3 _du{(_u.x > 0.0f && _u.x < 1.0f) ? (" + g +
										".x * 6.0f * _u.x * (1.0f - _u.x)) : 0.0f, (_u.y > 0.0f && _u.y < 1.0f) ? (" +
										g + ".y * 6.0f * _u.y * (1.0f - _u.y)) : 0.0f, (_u.z > 0.0f && _u.z < 1.0f) ? (" +
										g + ".z * 6.0f * _u.z * (1.0f - _u.z)) : 0.0f};" );
						if ( needX )
							emitAccum( node.args[2], "(_du * _inv)", ValueType::Float3, "      " );
						if ( needLo )
							emitAccum( node.args[0], "(_du * (_u - simd_float3{1.0f, 1.0f, 1.0f}) * _inv)",
									   ValueType::Float3, "      " );
						if ( needHi )
							emitAccum( node.args[1], "(-_du * _u * _inv)", ValueType::Float3, "      " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::SmoothstepConst: {
					const bool needX = canAccumTarget( node.args[2] );
					if ( !needX )
						break;
					if ( !isVec ) {
						rows.push_back( "    { const float _lo = " + val( node.args[0] ) + "; const float _inv = " +
										val( node.args[1] ) + "; const float _u = (" + val( node.args[2] ) +
										" - _lo) * _inv;" );
						rows.push_back( "      const float _du = (_u > 0.0f && _u < 1.0f) ? (" + g +
										" * 6.0f * _u * (1.0f - _u)) : 0.0f;" );
						emitAccum( node.args[2], "(_du * _inv)", ValueType::Float, "      " );
						rows.push_back( "    }" );
					} else {
						rows.push_back( "    { const simd_float3 _lo = " + v3( node.args[0] ) +
										"; const simd_float3 _inv = " + v3( node.args[1] ) +
										"; const simd_float3 _u = (" + v3( node.args[2] ) + " - _lo) * _inv;" );
						rows.push_back( "      const simd_float3 _du{(_u.x > 0.0f && _u.x < 1.0f) ? (" + g +
										".x * 6.0f * _u.x * (1.0f - _u.x)) : 0.0f, (_u.y > 0.0f && _u.y < 1.0f) ? (" +
										g + ".y * 6.0f * _u.y * (1.0f - _u.y)) : 0.0f, (_u.z > 0.0f && _u.z < 1.0f) ? (" +
										g + ".z * 6.0f * _u.z * (1.0f - _u.z)) : 0.0f};" );
						emitAccum( node.args[2], "(_du * _inv)", ValueType::Float3, "      " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Select: {
					const std::string c = val( node.args[0] );
					if ( canAccumTarget( node.args[1] ) || canAccumTarget( node.args[2] ) ) {
						rows.push_back( "    if (" + c + ") {" );
						emitAccum( node.args[1], g, rt, "        " );
						rows.push_back( "    } else {" );
						emitAccum( node.args[2], g, rt, "        " );
						rows.push_back( "    }" );
					}
					break;
				}
				case NodeOp::Dot:
					emitAccum( node.args[0], "(" + val( node.args[1] ) + " * " + g + ")", ValueType::Float3 );
					emitAccum( node.args[1], "(" + val( node.args[0] ) + " * " + g + ")", ValueType::Float3 );
					break;
				case NodeOp::Vec3:
					emitAccum( node.args[0], g + ".x", ValueType::Float );
					emitAccum( node.args[1], g + ".y", ValueType::Float );
					emitAccum( node.args[2], g + ".z", ValueType::Float );
					break;
				case NodeOp::X:
					emitAccum( node.args[0], "simd_float3{" + g + ", 0.0f, 0.0f}", ValueType::Float3 );
					break;
				case NodeOp::Y:
					emitAccum( node.args[0], "simd_float3{0.0f, " + g + ", 0.0f}", ValueType::Float3 );
					break;
				case NodeOp::Z:
					emitAccum( node.args[0], "simd_float3{0.0f, 0.0f, " + g + "}", ValueType::Float3 );
					break;
				case NodeOp::Floor:
				case NodeOp::Ceil:
				case NodeOp::Round:
				default:
					break;
			}
		}

		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			if ( isDiffType( node.type ) )
				rows.push_back( "    (void)adj_" + node.name + ";" );
		}
		rows.push_back( "    return gradIn;" );
		rows.push_back( "}" );
	}

	// --- Typed EventBus + fx::Effect Emission Bridge ---
	static void emitEventEmitters( const GraphAst& ast, const SsaProgram& ssa, std::vector<std::string>& rows ) {
		const std::string extra = ast.hasState() ? ", const State& state" : "";
		const std::string names = ast.hasState() ? ", state" : "";
		rows.push_back( "struct EventEmitServices {" );
		rows.push_back( "    ::engine::events::EventBus* bus = nullptr;" );
		rows.push_back( "    ::engine::events::SimTimeNs simTimeNs = 0;" );
		rows.push_back( "    ::engine::events::DomainId sourceDomain = ::engine::events::kGlobalDomain;" );
		rows.push_back( "    ::engine::ecs::Entity target{};" );
		rows.push_back( "};" );
		rows.push_back( "inline uint32_t emitEvents(const Inputs& source" + extra +
						", ::engine::events::EventBus& bus, ::engine::events::SimTimeNs simTimeNs, "
						"::engine::events::DomainId sourceDomain, ::engine::ecs::Entity target = {}, "
						"Outputs* outOpt = nullptr) {" );
		rows.push_back( "    (void)source;" );

		std::set<int32_t> evStates;
		std::set<int32_t> evSprings;
		auto scanPort = [&]( const IrVal& v ) {
			if ( v.kind != IrValKind::Port )
				return;
			if ( v.portKind == IrPortKind::State )
				evStates.insert( v.portIndex );
			else if ( v.portKind == IrPortKind::Spring )
				evSprings.insert( v.portIndex );
		};
		for ( const uint32_t nid : ssa.eventOrder ) {
			for ( const auto& a : ssa.nodes[nid].args )
				scanPort( a );
		}
		for ( const auto& [_, v] : ssa.outputs )
			scanPort( v );
		for ( const auto& ev : ssa.events ) {
			scanPort( ev.when );
			for ( const auto& [_, fv] : ev.fields )
				scanPort( fv );
		}
		if ( ast.hasState() ) {
			rows.push_back( "    (void)state;" );
			for ( const int32_t idx : evStates ) {
				rows.push_back( "    const float st_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const int32_t idx : evSprings ) {
				rows.push_back( "    const float sp_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
			}
		}
		for ( const uint32_t nid : ssa.eventOrder ) {
			const IrNode& node = ssa.nodes[nid];
			rows.push_back( "    const " + std::string( cppTypeName( node.type ) ) + " v_" + node.name + " = " +
							emitExpr( ssa, node, false, true ) + ";" );
		}
		std::string outExprs;
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			if ( i > 0u )
				outExprs += ", ";
			outExprs += emitVal( ssa, ssa.outputs[i].second, false, true );
		}
		rows.push_back( "    if (outOpt) *outOpt = Outputs{" + outExprs + "};" );
		rows.push_back( "    uint32_t emitted = 0;" );
		for ( size_t idx = 0u; idx < ssa.events.size(); ++idx ) {
			const IrEvent& ev = ssa.events[idx];
			const EventTypeSchema* schema = findEventSchema( ev.typeName );
			const std::string whenExpr = emitVal( ssa, ev.when, false, true );
			rows.push_back( "    if (" + whenExpr + ") {" );
			rows.push_back( "        ::engine::events::" + ev.typeName + " ev_" + std::to_string( idx ) + "{};" );
			for ( const auto& [fk, fv] : ev.fields ) {
				const EventFieldSchema* fs = schema ? findEventFieldSchema( *schema, fk ) : nullptr;
				const std::string_view cKind = fs ? fs->cStorageKind : std::string_view( "float" );
				const std::string valExpr = emitVal( ssa, fv, false, true );
				if ( cKind == "float3_arr" ) {
					rows.push_back( "        { const simd_float3 tmp_" + std::to_string( idx ) + "_" + fk + " = " +
									valExpr + "; ev_" + std::to_string( idx ) + "." + fk + "[0] = tmp_" +
									std::to_string( idx ) + "_" + fk + ".x; ev_" + std::to_string( idx ) + "." + fk +
									"[1] = tmp_" + std::to_string( idx ) + "_" + fk + ".y; ev_" +
									std::to_string( idx ) + "." + fk + "[2] = tmp_" + std::to_string( idx ) + "_" +
									fk + ".z; }" );
				} else if ( cKind == "uint8_t" && fv.type == ValueType::Bool ) {
					rows.push_back( "        ev_" + std::to_string( idx ) + "." + fk + " = (" + valExpr +
									") ? 1u : 0u;" );
				} else if ( cKind != "float" ) {
					rows.push_back( "        ev_" + std::to_string( idx ) + "." + fk + " = static_cast<" +
									std::string( cKind ) + ">(" + valExpr + ");" );
				} else {
					rows.push_back( "        ev_" + std::to_string( idx ) + "." + fk + " = " + valExpr + ";" );
				}
			}
			rows.push_back( "        bus.publish(simTimeNs, sourceDomain, ev_" + std::to_string( idx ) +
							", target, static_cast<uint16_t>(emitted));" );
			rows.push_back( "        ++emitted;" );
			rows.push_back( "    }" );
		}
		rows.push_back( "    return emitted;" );
		rows.push_back( "}" );

		const std::string cap = ast.hasState() ? "source, state" : "source";
		rows.push_back( "inline auto asEventEffect(Inputs source" + extra + ") {" );
		rows.push_back( "    return ::engine::fx::defer<Outputs, ::engine::fx::Unit, EventEmitServices>([" + cap +
						"](const EventEmitServices& svc) {" );
		rows.push_back( "        Outputs out{};" );
		rows.push_back( "        if (svc.bus) emitEvents(source" + names +
						", *svc.bus, svc.simTimeNs, svc.sourceDomain, svc.target, &out);" );
		rows.push_back( "        else out = evaluate(source" + names + ");" );
		rows.push_back( "        return ::engine::fx::Result<Outputs, ::engine::fx::Unit>::success(out);" );
		rows.push_back( "    });" );
		rows.push_back( "}" );
	}

	// --- Gameplay Control-Flow & Action Node C++20 Helpers ---
	[[nodiscard]] static std::string emitGameplayGuardExpr( const SsaProgram& ssa, uint32_t nid, bool stateHoist ) {
		std::vector<const GameplayBranchGuard*> chain;
		int32_t curId = static_cast<int32_t>( nid );
		uint32_t hops = 0u;
		while ( curId >= 0 && static_cast<size_t>( curId ) < ssa.branchGuards.size() && ++hops <= 64u ) {
			const GameplayBranchGuard& g = ssa.branchGuards[static_cast<size_t>( curId )];
			if ( !g.hasGuard )
				break;
			chain.push_back( &g );
			curId = g.parentNodeId;
		}
		if ( chain.empty() )
			return "true";
		std::reverse( chain.begin(), chain.end() );
		std::string expr;
		for ( size_t i = 0u; i < chain.size(); ++i ) {
			if ( i > 0u )
				expr += " && ";
			const std::string cv = emitVal( ssa, chain[i]->condVal, false, stateHoist );
			expr += chain[i]->expectTrue ? ( "(" + cv + ")" ) : ( "!(" + cv + ")" );
		}
		return expr;
	}

	static void emitGameplayNodeBody( const SsaProgram& ssa, const IrNode& node, bool stateHoist,
									  std::vector<std::string>& rows, std::string_view indent ) {
		const std::string ind( indent );
		const std::string target = "v_" + node.name;
		const auto& args = node.args;
		auto val = [&]( const IrVal& v ) { return emitVal( ssa, v, false, stateHoist ); };

		switch ( node.op ) {
			case NodeOp::Branch: {
				if ( args.size() == 2u ) {
					rows.push_back( ind + target + " = (" + val( args[0] ) + " ? " + val( args[1] ) + " : false);" );
				} else {
					rows.push_back( ind + target + " = (" + val( args[0] ) + " ? " + val( args[1] ) + " : " +
									val( args[2] ) + ");" );
				}
				break;
			}
			case NodeOp::Sequence: {
				std::string condExpr;
				for ( const auto& a : args ) {
					if ( a.type == ValueType::Bool ) {
						if ( !condExpr.empty() )
							condExpr += " && ";
						condExpr += "(" + val( a ) + ")";
					} else {
						rows.push_back( ind + "(void)" + val( a ) + ";" );
					}
				}
				rows.push_back( ind + target + " = " + ( condExpr.empty() ? std::string( "true" ) : condExpr ) + ";" );
				break;
			}
			case NodeOp::ForLoop: {
				const std::string initExpr = ( args.size() == 4u ) ? val( args[2] ) : std::string( "0.0f" );
				const std::string stepExpr = ( args.size() == 4u ) ? val( args[3] ) : val( args[2] );
				rows.push_back( ind + "float _acc = " + initExpr + ";" );
				rows.push_back( ind + "if (" + val( args[0] ) + ") {" );
				rows.push_back( ind + "    const uint32_t _cnt = " + val( args[1] ) + ";" );
				rows.push_back( ind + "    const uint32_t _lim = (_cnt < " +
								std::to_string( node.params.maxIterations ) + "u) ? _cnt : " +
								std::to_string( node.params.maxIterations ) + "u;" );
				rows.push_back( ind + "    const float _step = " + stepExpr + ";" );
				rows.push_back( ind + "    for (uint32_t _i = 0u; _i < _lim; ++_i) {" );
				if ( !node.params.functionName.empty() ) {
					rows.push_back( ind + "        if (host.callScript != nullptr) {" );
					rows.push_back( ind + "            const float _ca[3] = {static_cast<float>(_i), _acc, _step};" );
					rows.push_back( ind + "            float _next = _acc;" );
					rows.push_back( ind + "            if (host.callScript(host.userData, std::string_view(\"" +
									node.params.functionName + "\"), _ca, 3u, _next)) _acc = _next;" );
					rows.push_back( ind + "        } else {" );
					rows.push_back( ind + "            _acc += _step;" );
					rows.push_back( ind + "        }" );
				} else {
					rows.push_back( ind + "        _acc += _step;" );
				}
				rows.push_back( ind + "    }" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _acc;" );
				break;
			}
			case NodeOp::Gate: {
				rows.push_back( ind + "auto& _st = gpState.nodes[" + std::to_string( node.gameplayStateIndex ) + "u];" );
				rows.push_back( ind + "if (" + val( args[1] ) + ") _st.gateOpen = true;" );
				rows.push_back( ind + "if (" + val( args[2] ) + ") _st.gateOpen = false;" );
				rows.push_back( ind + target + " = (" + val( args[0] ) + ") && _st.gateOpen;" );
				break;
			}
			case NodeOp::DoOnce: {
				rows.push_back( ind + "auto& _st = gpState.nodes[" + std::to_string( node.gameplayStateIndex ) + "u];" );
				rows.push_back( ind + "if (" + val( args[1] ) + ") _st.doOnceFired = false;" );
				rows.push_back( ind + "bool _fired = false;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && !_st.doOnceFired) {" );
				rows.push_back( ind + "    _st.doOnceFired = true;" );
				rows.push_back( ind + "    _fired = true;" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _fired;" );
				break;
			}
			case NodeOp::Delay: {
				rows.push_back( ind + "auto& _st = gpState.nodes[" + std::to_string( node.gameplayStateIndex ) + "u];" );
				rows.push_back( ind + "bool _done = false;" );
				rows.push_back( ind + "const double _dur = static_cast<double>(" + val( args[1] ) + ");" );
				rows.push_back( ind + "const double _dtRaw = static_cast<double>(" + val( args[2] ) + ");" );
				rows.push_back( ind + "const double _stepDt = (_dtRaw > 0.0) ? _dtRaw : 0.0;" );
				rows.push_back( ind + "const bool _trig = (" + val( args[0] ) + ");" );
				rows.push_back( ind + "if (_trig && !_st.delayActive) {" );
				rows.push_back( ind + "    if (_dur <= 0.0) {" );
				rows.push_back( ind + "        _done = true;" );
				rows.push_back( ind + "    } else {" );
				rows.push_back( ind + "        _st.delayActive = true;" );
				rows.push_back( ind + "        _st.delayElapsedSec = _st.delayResidualSec;" );
				rows.push_back( ind + "        _st.delayResidualSec = 0.0;" );
				rows.push_back( ind + "        _st.delayTargetSec = _dur;" );
				rows.push_back( ind + "    }" );
				rows.push_back( ind + "} else if (!_trig && !_st.delayActive) {" );
				rows.push_back( ind + "    _st.delayResidualSec = 0.0;" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + "if (_st.delayActive) {" );
				rows.push_back( ind + "    _st.delayElapsedSec += _stepDt;" );
				rows.push_back( ind + "    if (_st.delayElapsedSec + 1e-7 >= _st.delayTargetSec) {" );
				rows.push_back( ind + "        const double _over = _st.delayElapsedSec - _st.delayTargetSec;" );
				rows.push_back( ind + "        _st.delayResidualSec = (_over > 0.0) ? _over : 0.0;" );
				rows.push_back( ind + "        _st.delayActive = false;" );
				rows.push_back( ind + "        _st.delayElapsedSec = 0.0;" );
				rows.push_back( ind + "        _done = true;" );
				rows.push_back( ind + "    }" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _done;" );
				break;
			}
			case NodeOp::Counter: {
				const std::string stepExpr = ( args.size() == 3u ) ? val( args[2] ) : std::string( "1u" );
				rows.push_back( ind + "auto& _st = gpState.nodes[" + std::to_string( node.gameplayStateIndex ) + "u];" );
				rows.push_back( ind + "if (" + val( args[1] ) + ") _st.counterValue = 0u;" );
				rows.push_back( ind + "if (" + val( args[0] ) + ") _st.counterValue += " + stepExpr + ";" );
				rows.push_back( ind + target + " = _st.counterValue;" );
				break;
			}
			case NodeOp::GetComponent: {
				rows.push_back( ind + "float _val = 0.0f;" );
				rows.push_back( ind + "if (host.getComponent != nullptr) {" );
				rows.push_back( ind + "    (void)host.getComponent(host.userData, " + val( args[0] ) +
								", std::string_view(\"" + node.params.component + "\"), std::string_view(\"" +
								node.params.field + "\"), _val);" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _val;" );
				break;
			}
			case NodeOp::SetComponent: {
				rows.push_back( ind + "bool _ok = false;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && host.setComponent != nullptr) {" );
				rows.push_back( ind + "    _ok = host.setComponent(host.userData, " + val( args[1] ) +
								", std::string_view(\"" + node.params.component + "\"), std::string_view(\"" +
								node.params.field + "\"), " + val( args[2] ) + ");" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _ok;" );
				break;
			}
			case NodeOp::EmitEvent: {
				rows.push_back( ind + "bool _ok = false;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && host.emitEvent != nullptr) {" );
				rows.push_back( ind + "    _ok = host.emitEvent(host.userData, std::string_view(\"" +
								node.params.eventName + "\"), " + val( args[1] ) + ", " + val( args[2] ) + ");" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _ok;" );
				break;
			}
			case NodeOp::ApplyImpulse: {
				rows.push_back( ind + "bool _ok = false;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && host.applyImpulse != nullptr) {" );
				rows.push_back( ind + "    const simd_float3 _imp = " + val( args[2] ) + ";" );
				rows.push_back( ind + "    _ok = host.applyImpulse(host.userData, " + val( args[1] ) +
								", _imp.x, _imp.y, _imp.z);" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _ok;" );
				break;
			}
			case NodeOp::RaycastQuery: {
				rows.push_back( ind + "auto& _st = gpState.nodes[" + std::to_string( node.gameplayStateIndex ) + "u];" );
				rows.push_back( ind + "const simd_float3 _ro = " + val( args[0] ) + ";" );
				rows.push_back( ind + "const simd_float3 _rd = " + val( args[1] ) + ";" );
				rows.push_back( ind + "const float _maxD = " + val( args[2] ) + ";" );
				rows.push_back( ind + "float _hitD = _maxD;" );
				rows.push_back( ind + "uint32_t _hitE = 0u;" );
				rows.push_back( ind + "bool _hit = false;" );
				rows.push_back( ind + "if (host.raycastQuery != nullptr) {" );
				rows.push_back( ind + "    _hit = host.raycastQuery(host.userData, _ro.x, _ro.y, _ro.z, _rd.x, _rd.y, _rd.z, _maxD, _hitD, _hitE);" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + "_st.lastRayHitDist = _hit ? _hitD : _maxD;" );
				rows.push_back( ind + "_st.lastRayHitEntity = _hit ? _hitE : 0u;" );
				rows.push_back( ind + target + " = _hit;" );
				break;
			}
			case NodeOp::PlayAnimTrigger: {
				rows.push_back( ind + "bool _ok = false;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && host.playAnimTrigger != nullptr) {" );
				rows.push_back( ind + "    _ok = host.playAnimTrigger(host.userData, " + val( args[1] ) +
								", std::string_view(\"" + node.params.triggerName + "\"), " + val( args[2] ) + ");" );
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _ok;" );
				break;
			}
			case NodeOp::CallScript: {
				rows.push_back( ind + "float _res = 0.0f;" );
				rows.push_back( ind + "if ((" + val( args[0] ) + ") && host.callScript != nullptr) {" );
				if ( args.size() == 1u ) {
					rows.push_back( ind + "    (void)host.callScript(host.userData, std::string_view(\"" +
									node.params.functionName + "\"), nullptr, 0u, _res);" );
				} else {
					std::string argInit;
					for ( size_t i = 1u; i < args.size(); ++i ) {
						if ( i > 1u )
							argInit += ", ";
						if ( args[i].type == ValueType::Float )
							argInit += val( args[i] );
						else if ( args[i].type == ValueType::Uint )
							argInit += "static_cast<float>(" + val( args[i] ) + ")";
						else
							argInit += "(" + val( args[i] ) + " ? 1.0f : 0.0f)";
					}
					const size_t nArgs = args.size() - 1u;
					rows.push_back( ind + "    const float _sa[" + std::to_string( nArgs ) + "] = {" + argInit + "};" );
					rows.push_back( ind + "    (void)host.callScript(host.userData, std::string_view(\"" +
									node.params.functionName + "\"), _sa, " + std::to_string( nArgs ) + "u, _res);" );
				}
				rows.push_back( ind + "}" );
				rows.push_back( ind + target + " = _res;" );
				break;
			}
			default:
				break;
		}
	}

public:
	explicit GraphCompiler( GraphCompilerConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	void configure( GraphCompilerConfig cfg ) { cfg_ = std::move( cfg ); }
	[[nodiscard]] const GraphCompilerConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static std::string sha256Hex( std::string_view text ) { return compiler_detail::sha256Hex( text ); }

	[[nodiscard]] static engine::core::Uuid makeDefaultUuid( std::string_view graphName ) {
		return compiler_detail::makeUuidV5( kGraphFamilyUuidBytes, graphName );
	}

	[[nodiscard]] static std::string formatUuid( const engine::core::Uuid& u ) {
		return compiler_detail::formatUuid( u );
	}

	// ========================================================================
	// Parse, Validate, Lower to SSA IR, Optimize, and Emit Targets
	// ========================================================================

	[[nodiscard]] GraphResult<CompiledGraph> compileFromJson( std::string_view jsonText,
															  const CompileOptions& opts = {} ) const {
		if ( !cfg_.enabled ) {
			return graphErr<CompiledGraph>(
				CompileError::make( CompileErrorCode::Disabled, "GraphCompiler is disabled by configuration" ) );
		}
		if ( jsonText.size() > cfg_.maxGraphBytes ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::InputTooLarge,
				"graph exceeds maximum byte limit (" + std::to_string( cfg_.maxGraphBytes ) + " bytes)" ) );
		}

		auto parsed = engine::core::parseConfigJson( jsonText, "<graph.json>" );
		if ( !parsed ) {
			const auto& ce = parsed.error();
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::JsonParseError,
				ce.format(),
				{},
				ce.keyPath,
				ce.line,
				ce.column ) );
		}
		return compileFromConfigValue( parsed.value(), opts );
	}

	// Composable typed Effect wrapper for JSON graph compilation.
	[[nodiscard]] auto compileEffect( std::string jsonText, CompileOptions opts = {} ) const {
		return engine::fx::defer<CompiledGraph, CompileError, engine::fx::Unit>(
			[this, text = std::move( jsonText ), options = std::move( opts )](
				const engine::fx::Unit& ) -> GraphResult<CompiledGraph> {
				return this->compileFromJson( text, options );
			} );
	}

	[[nodiscard]] GraphResult<CompiledGraph> compileFromConfigValue( const engine::core::ConfigValue& rootVal,
																	 const CompileOptions& opts = {} ) const {
		if ( !cfg_.enabled ) {
			return graphErr<CompiledGraph>(
				CompileError::make( CompileErrorCode::Disabled, "GraphCompiler is disabled by configuration" ) );
		}
		if ( !rootVal.isObject() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError,
				"expected a graph JSON object",
				{},
				{},
				rootVal.line(),
				rootVal.column() ) );
		}
		const auto& obj = rootVal.asObject();

		static const std::unordered_set<std::string_view> kRequiredKeys = {
			"name", "version", "domain", "inputs", "outputs", "nodes",
		};
		static const std::unordered_set<std::string_view> kAllowedKeys = {
			"name",	  "version", "domain", "inputs",  "outputs", "nodes", "states",
			"springs", "events", "gpu",	   "about",	  "layout",	 "examples", "uuid",
			"units",
		};

		for ( const auto req : kRequiredKeys ) {
			if ( !obj.contains( req ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError,
					"graph fields must include version, name, domain, inputs, nodes, outputs (missing '" +
						std::string( req ) + "')" ) );
			}
		}
		for ( size_t i = 0u; i < obj.size(); ++i ) {
			const auto& m = obj.memberAt( i );
			if ( !kAllowedKeys.contains( m.key ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError,
					"unknown graph field '" + m.key + "'",
					{},
					m.key,
					m.keyLine,
					m.keyColumn ) );
			}
		}

		GraphAst ast{};

		// Namespace
		const std::string nsStr =
			opts.namespaceOverride.has_value() ? *opts.namespaceOverride : cfg_.defaultNamespace;
		auto nsRes = compiler_detail::parseNamespaceString( nsStr, cfg_.maxIdentifierLength );
		if ( !nsRes )
			return graphErr<CompiledGraph>( std::move( nsRes ).error() );
		ast.namespaceParts = std::move( nsRes ).value();

		// Version
		const auto* verVal = obj.find( "version" );
		if ( !verVal || !verVal->isInt() || verVal->asInt() != 1 ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError,
				"unsupported graph version (expected integer 1)",
				{},
				"version",
				verVal ? verVal->line() : 0u,
				verVal ? verVal->column() : 0u ) );
		}
		ast.version = 1;

		// Name
		const auto* nameVal = obj.find( "name" );
		if ( !nameVal || !nameVal->isString() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError, "graph name must be a string", {}, "name" ) );
		}
		{
			const auto& nm = nameVal->asString();
			const auto idErr = compiler_detail::validateGraphIdentifier( nm, cfg_.maxIdentifierLength, false );
			if ( idErr != CompileErrorCode::None ) {
				return graphErr<CompiledGraph>( CompileError::make(
					idErr,
					"invalid or reserved graph name '" + nm + "'",
					nm,
					"name",
					nameVal->line(),
					nameVal->column() ) );
			}
			if ( !std::isupper( static_cast<unsigned char>( nm[0] ) ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::InvalidIdentifier,
					"graph name must begin with a capital letter: '" + nm + "'",
					nm,
					"name",
					nameVal->line(),
					nameVal->column() ) );
			}
			ast.name = nm;
		}

		// UUID (explicit or deterministic RFC 4122 UUIDv5)
		if ( const auto* uuidVal = obj.find( "uuid" ); uuidVal != nullptr ) {
			if ( !uuidVal->isString() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::InvalidUuid,
					"expected a graph UUID string",
					{},
					"uuid",
					uuidVal->line(),
					uuidVal->column() ) );
			}
			const auto parsedUuid = compiler_detail::parseStrictUuid( uuidVal->asString() );
			if ( !parsedUuid.has_value() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::InvalidUuid,
					"invalid graph UUID '" + uuidVal->asString() + "'",
					{},
					"uuid",
					uuidVal->line(),
					uuidVal->column() ) );
			}
			ast.uuid = *parsedUuid;
			ast.uuidString = uuidVal->asString();
		} else {
			ast.uuid = makeDefaultUuid( ast.name );
			ast.uuidString = formatUuid( ast.uuid );
		}

		// Domain & GPU target
		const auto* domVal = obj.find( "domain" );
		if ( !domVal || !domVal->isString() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::UnknownDomain, "domain must be a string", {}, "domain" ) );
		}
		if ( compiler_detail::containsHostCodeInjection( domVal->asString() ) ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::HostCodeInjection,
				"host code injection rejected in domain",
				{},
				"domain",
				domVal->line(),
				domVal->column() ) );
		}
		const auto domOpt = parseGraphDomain( domVal->asString() );
		if ( !domOpt.has_value() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::UnknownDomain,
				"unknown domain '" + domVal->asString() + "'",
				{},
				"domain",
				domVal->line(),
				domVal->column() ) );
		}
		ast.domain = *domOpt;

		if ( const auto* gpuVal = obj.find( "gpu" ); gpuVal != nullptr ) {
			if ( !gpuVal->isBool() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::TypeMismatch,
					"gpu flag must be boolean",
					{},
					"gpu",
					gpuVal->line(),
					gpuVal->column() ) );
			}
			ast.gpuFlag = gpuVal->asBool();
			if ( ast.gpuFlag && !isDefaultGpuDomain( ast.domain ) && !isGpuOptInDomain( ast.domain ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::GpuNotSupported,
					"domain '" + std::string( graphDomainName( ast.domain ) ) + "' does not support GPU opt-in",
					{},
					"gpu",
					gpuVal->line(),
					gpuVal->column() ) );
			}
		}
		ast.gpuEnabled = isDefaultGpuDomain( ast.domain ) || ast.gpuFlag;

		// Optional about string (never emitted as code)
		if ( const auto* aboutVal = obj.find( "about" ); aboutVal != nullptr ) {
			if ( !aboutVal->isString() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::TypeMismatch, "about field must be a string", {}, "about" ) );
			}
			ast.about = aboutVal->asString();
		}

		// Inputs
		const auto* inVal = obj.find( "inputs" );
		if ( !inVal || !inVal->isObject() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError, "inputs must be an object", {}, "inputs" ) );
		}
		const auto& inObj = inVal->asObject();
		if ( inObj.size() > cfg_.maxInputs ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::LimitExceeded, "input count exceeds limit", {}, "inputs" ) );
		}
		ast.inputs.reserve( inObj.size() );
		for ( size_t i = 0u; i < inObj.size(); ++i ) {
			const auto& m = inObj.memberAt( i );
			const auto idErr = compiler_detail::validateGraphIdentifier( m.key, cfg_.maxIdentifierLength );
			if ( idErr != CompileErrorCode::None ) {
				return graphErr<CompiledGraph>( CompileError::make(
					idErr,
					"invalid or reserved input name '" + m.key + "'",
					m.key,
					"inputs." + m.key,
					m.keyLine,
					m.keyColumn ) );
			}
			if ( !m.value.isString() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::InvalidType,
					"input type must be a string at '" + m.key + "'",
					m.key,
					"inputs." + m.key,
					m.value.line(),
					m.value.column() ) );
			}
			const auto tOpt = parseValueType( m.value.asString() );
			if ( !tOpt.has_value() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::InvalidType,
					"unknown input type '" + m.value.asString() + "' at '" + m.key + "'",
					m.key,
					"inputs." + m.key,
					m.value.line(),
					m.value.column() ) );
			}
			ast.inputs.emplace_back( m.key, *tOpt );
			ast.allPortTypes.emplace( m.key, *tOpt );
		}

		// Optional States (Blend layers)
		if ( const auto* stVal = obj.find( "states" ); stVal != nullptr ) {
			if ( !stVal->isArray() || stVal->asArray().size() > cfg_.maxStates ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid state list", {}, "states" ) );
			}
			for ( size_t i = 0u; i < stVal->asArray().size(); ++i ) {
				const auto& item = stVal->asArray()[i];
				if ( !item.isObject() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, "state entry must be an object", {}, "states" ) );
				}
				const auto& sObj = item.asObject();
				for ( size_t j = 0u; j < sObj.size(); ++j ) {
					const auto& mk = sObj.memberAt( j ).key;
					if ( mk != "id" && mk != "enter" && mk != "exit" && mk != "initial" && mk != "xy" ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::SchemaError, "unknown state field '" + mk + "'", {}, "states" ) );
					}
				}
				const auto* idV = sObj.find( "id" );
				const auto* enterV = sObj.find( "enter" );
				const auto* exitV = sObj.find( "exit" );
				if ( !idV || !idV->isString() || !enterV || !enterV->isNumber() || !exitV || !exitV->isNumber() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, "invalid state declaration", {}, "states" ) );
				}
				const std::string& sid = idV->asString();
				const auto idErr = compiler_detail::validateGraphIdentifier( sid, cfg_.maxIdentifierLength );
				if ( idErr != CompileErrorCode::None ) {
					return graphErr<CompiledGraph>( CompileError::make(
						idErr, "invalid state identifier '" + sid + "'", sid, "states" ) );
				}
				if ( ast.allPortTypes.contains( sid ) ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::DuplicatePort, "duplicate state '" + sid + "'", sid, "states" ) );
				}
				const auto enterF = compiler_detail::strictToF32( enterV->asNumber(), true );
				const auto exitF = compiler_detail::strictToF32( exitV->asNumber(), true );
				if ( !enterF || !exitF || *enterF < 0.0f || *enterF > 60.0f || *exitF < 0.0f || *exitF > 60.0f ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidRange, sid + " transition must be 0 to 60 seconds", sid, "states" ) );
				}
				bool initial = false;
				if ( const auto* initV = sObj.find( "initial" ); initV != nullptr ) {
					if ( !initV->isBool() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::TypeMismatch, sid + " initial must be boolean", sid, "states" ) );
					}
					initial = initV->asBool();
				}
				StateDecl sd{};
				sd.id = sid;
				sd.enterSec = *enterF;
				sd.exitSec = *exitF;
				sd.initial = initial;
				if ( const auto* xyV = sObj.find( "xy" ); xyV != nullptr ) {
					if ( !xyV->isArray() || xyV->asArray().size() != 2u || !xyV->asArray()[0].isNumber() ||
						 !xyV->asArray()[1].isNumber() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::SchemaError, sid + " invalid xy position", sid, "states" ) );
					}
					const auto xF = compiler_detail::strictToF32( xyV->asArray()[0].asNumber(), true );
					const auto yF = compiler_detail::strictToF32( xyV->asArray()[1].asNumber(), true );
					if ( !xF || !yF ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::FloatOverflowOrUnderflow, sid + " invalid xy float", sid, "states" ) );
					}
					sd.xy = std::array<float, 2>{ *xF, *yF };
				}
				ast.allPortTypes.emplace( sid, ValueType::Float );
				ast.states.push_back( std::move( sd ) );
			}
		}

		// Optional Springs (Second-order spring-dampers)
		if ( const auto* spVal = obj.find( "springs" ); spVal != nullptr ) {
			if ( !spVal->isArray() || spVal->asArray().size() > cfg_.maxSprings ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid spring list", {}, "springs" ) );
			}
			for ( size_t i = 0u; i < spVal->asArray().size(); ++i ) {
				const auto& item = spVal->asArray()[i];
				if ( !item.isObject() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, "spring entry must be an object", {}, "springs" ) );
				}
				const auto& sObj = item.asObject();
				for ( size_t j = 0u; j < sObj.size(); ++j ) {
					const auto& mk = sObj.memberAt( j ).key;
					if ( mk != "id" && mk != "omega" && mk != "zeta" && mk != "initial" && mk != "xy" ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::SchemaError, "unknown spring field '" + mk + "'", {}, "springs" ) );
					}
				}
				const auto* idV = sObj.find( "id" );
				const auto* omegaV = sObj.find( "omega" );
				const auto* zetaV = sObj.find( "zeta" );
				if ( !idV || !idV->isString() || !omegaV || !omegaV->isNumber() || !zetaV || !zetaV->isNumber() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, "invalid spring declaration", {}, "springs" ) );
				}
				const std::string& sid = idV->asString();
				const auto idErr = compiler_detail::validateGraphIdentifier( sid, cfg_.maxIdentifierLength );
				if ( idErr != CompileErrorCode::None ) {
					return graphErr<CompiledGraph>( CompileError::make(
						idErr, "invalid spring identifier '" + sid + "'", sid, "springs" ) );
				}
				if ( ast.allPortTypes.contains( sid ) ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::DuplicatePort, "duplicate spring '" + sid + "'", sid, "springs" ) );
				}
				const auto omegaF = compiler_detail::strictToF32( omegaV->asNumber(), true );
				const auto zetaF = compiler_detail::strictToF32( zetaV->asNumber(), true );
				if ( !omegaF || *omegaF <= 0.0f ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidRange, sid + " spring omega must be positive", sid, "springs" ) );
				}
				if ( !zetaF || *zetaF < 0.0f ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidRange, sid + " spring zeta must be non-negative", sid, "springs" ) );
				}
				float initial = 0.0f;
				if ( const auto* initV = sObj.find( "initial" ); initV != nullptr ) {
					if ( !initV->isNumber() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::TypeMismatch, sid + " spring initial must be a number", sid, "springs" ) );
					}
					const auto initF = compiler_detail::strictToF32( initV->asNumber(), true );
					if ( !initF ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::FloatOverflowOrUnderflow, sid + " invalid spring initial", sid,
							"springs" ) );
					}
					initial = *initF;
				}
				SpringDecl sd{};
				sd.id = sid;
				sd.omega = *omegaF;
				sd.zeta = *zetaF;
				sd.initial = initial;
				if ( const auto* xyV = sObj.find( "xy" ); xyV != nullptr ) {
					if ( !xyV->isArray() || xyV->asArray().size() != 2u || !xyV->asArray()[0].isNumber() ||
						 !xyV->asArray()[1].isNumber() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::SchemaError, sid + " invalid xy position", sid, "springs" ) );
					}
					const auto xF = compiler_detail::strictToF32( xyV->asArray()[0].asNumber(), true );
					const auto yF = compiler_detail::strictToF32( xyV->asArray()[1].asNumber(), true );
					if ( !xF || !yF ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::FloatOverflowOrUnderflow, sid + " invalid xy float", sid, "springs" ) );
					}
					sd.xy = std::array<float, 2>{ *xF, *yF };
				}
				ast.allPortTypes.emplace( sid, ValueType::Float );
				ast.springs.push_back( std::move( sd ) );
			}
		}

		if ( ast.hasState() && ast.gpuEnabled ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::GpuNotSupported, "GPU graphs use explicit weights and cannot declare states/springs" ) );
		}

		// Nodes
		const auto* nodesVal = obj.find( "nodes" );
		if ( !nodesVal || !nodesVal->isArray() || nodesVal->asArray().size() > cfg_.maxNodes ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError, "invalid node list", {}, "nodes" ) );
		}
		ast.nodes.reserve( nodesVal->asArray().size() );
		for ( size_t i = 0u; i < nodesVal->asArray().size(); ++i ) {
			const auto& item = nodesVal->asArray()[i];
			if ( !item.isObject() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError, "node entry must be an object", {}, "nodes" ) );
			}
			const auto& nObj = item.asObject();
			for ( size_t j = 0u; j < nObj.size(); ++j ) {
				const auto& mk = nObj.memberAt( j ).key;
				if ( mk != "id" && mk != "op" && mk != "args" && mk != "params" && mk != "xy" && mk != "note" ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, "unknown node field '" + mk + "'", {}, "nodes" ) );
				}
			}
			const auto* idV = nObj.find( "id" );
			const auto* opV = nObj.find( "op" );
			const auto* argsV = nObj.find( "args" );
			if ( !idV || !idV->isString() || !opV || !opV->isString() || !argsV || !argsV->isArray() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError,
					"invalid node declaration",
					{},
					"nodes",
					item.line(),
					item.column() ) );
			}
			const std::string& nid = idV->asString();
			const auto idErr = compiler_detail::validateGraphIdentifier( nid, cfg_.maxIdentifierLength );
			if ( idErr != CompileErrorCode::None ) {
				return graphErr<CompiledGraph>( CompileError::make(
					idErr,
					"invalid or reserved node id '" + nid + "'",
					nid,
					"nodes." + nid,
					idV->line(),
					idV->column() ) );
			}
			if ( ast.nodeIndexById.contains( nid ) || ast.allPortTypes.contains( nid ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::DuplicatePort,
					"duplicate port '" + nid + "'",
					nid,
					"nodes." + nid,
					idV->line(),
					idV->column() ) );
			}
			const std::string& opStr = opV->asString();
			if ( compiler_detail::containsHostCodeInjection( opStr ) ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::HostCodeInjection,
					"host code injection rejected in operator '" + opStr + "'",
					nid,
					"nodes." + nid + ".op",
					opV->line(),
					opV->column() ) );
			}
			const auto opOpt = parseAuthoredNodeOp( opStr );
			if ( !opOpt.has_value() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::UnknownOperator,
					nid + " unknown operator '" + opStr + "'",
					nid,
					"nodes." + nid + ".op",
					opV->line(),
					opV->column() ) );
			}
			const uint8_t minArity = nodeOpMinArity( *opOpt );
			const uint8_t maxArity = nodeOpMaxArity( *opOpt );
			const size_t gotArgs = argsV->asArray().size();
			if ( gotArgs < static_cast<size_t>( minArity ) || gotArgs > static_cast<size_t>( maxArity ) ) {
				const std::string expectedStr =
					( minArity == maxArity )
						? std::to_string( minArity )
						: ( std::to_string( minArity ) + ".." + std::to_string( maxArity ) );
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::ArityMismatch,
					nid + " needs " + expectedStr + " inputs",
					nid,
					"nodes." + nid + ".args",
					argsV->line(),
					argsV->column() ) );
			}

			const auto* paramsV = nObj.find( "params" );
			if ( !isGameplayNodeOp( *opOpt ) && paramsV != nullptr ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError,
					nid + " params field is only supported on gameplay execution operators",
					nid,
					"nodes." + nid + ".params",
					paramsV->line(),
					paramsV->column() ) );
			}

			NodeDecl nd{};
			nd.id = nid;
			nd.op = *opOpt;
			nd.line = item.line();
			nd.column = item.column();

			if ( isGameplayNodeOp( *opOpt ) ) {
				if ( ast.gpuEnabled ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::GpuNotSupported,
						nid + " gameplay operator '" + opStr + "' is CPU-only and unsupported on GPU",
						nid,
						"nodes." + nid + ".op",
						opV->line(),
						opV->column() ) );
				}
				if ( !isGameplayExecDomain( ast.domain ) ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError,
						nid + " gameplay operator '" + opStr + "' requires domain 'gameplay' or 'behavior'",
						nid,
						"nodes." + nid + ".op",
						opV->line(),
						opV->column() ) );
				}
				ast.hasGameplayExecNodes = true;

				if ( paramsV != nullptr ) {
					if ( !paramsV->isObject() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::SchemaError,
							nid + " params must be an object",
							nid,
							"nodes." + nid + ".params",
							paramsV->line(),
							paramsV->column() ) );
					}
					nd.hasParams = true;
					const auto& pObj = paramsV->asObject();
					auto parseSymbolParam = [&]( const engine::core::ConfigValue& pv, std::string_view key,
												 std::string& dst ) -> GraphResult<engine::fx::Unit> {
						if ( !pv.isString() ) {
							return graphErr<engine::fx::Unit>( CompileError::make(
								CompileErrorCode::TypeMismatch,
								nid + ".params." + std::string( key ) + " must be a string",
								nid,
								"nodes." + nid + ".params." + std::string( key ),
								pv.line(),
								pv.column() ) );
						}
						const auto symErr =
							compiler_detail::validateGameplaySymbol( pv.asString(), cfg_.maxIdentifierLength );
						if ( symErr != CompileErrorCode::None ) {
							return graphErr<engine::fx::Unit>( CompileError::make(
								symErr,
								nid + ".params." + std::string( key ) + " invalid symbol '" + pv.asString() + "'",
								nid,
								"nodes." + nid + ".params." + std::string( key ),
								pv.line(),
								pv.column() ) );
						}
						dst = pv.asString();
						return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
					};

					for ( size_t pi = 0u; pi < pObj.size(); ++pi ) {
						const auto& pm = pObj.memberAt( pi );
						if ( pm.key == "component" &&
							 ( *opOpt == NodeOp::GetComponent || *opOpt == NodeOp::SetComponent ) ) {
							if ( auto r = parseSymbolParam( pm.value, "component", nd.params.component ); !r )
								return graphErr<CompiledGraph>( std::move( r ).error() );
						} else if ( pm.key == "field" &&
									( *opOpt == NodeOp::GetComponent || *opOpt == NodeOp::SetComponent ) ) {
							if ( auto r = parseSymbolParam( pm.value, "field", nd.params.field ); !r )
								return graphErr<CompiledGraph>( std::move( r ).error() );
						} else if ( pm.key == "event" && *opOpt == NodeOp::EmitEvent ) {
							if ( auto r = parseSymbolParam( pm.value, "event", nd.params.eventName ); !r )
								return graphErr<CompiledGraph>( std::move( r ).error() );
						} else if ( pm.key == "trigger" && *opOpt == NodeOp::PlayAnimTrigger ) {
							if ( auto r = parseSymbolParam( pm.value, "trigger", nd.params.triggerName ); !r )
								return graphErr<CompiledGraph>( std::move( r ).error() );
						} else if ( pm.key == "function" &&
									( *opOpt == NodeOp::CallScript || *opOpt == NodeOp::ForLoop ) ) {
							if ( auto r = parseSymbolParam( pm.value, "function", nd.params.functionName ); !r )
								return graphErr<CompiledGraph>( std::move( r ).error() );
						} else if ( pm.key == "max_iterations" && *opOpt == NodeOp::ForLoop ) {
							if ( !pm.value.isInt() ) {
								return graphErr<CompiledGraph>( CompileError::make(
									CompileErrorCode::TypeMismatch,
									nid + ".params.max_iterations must be an integer",
									nid,
									"nodes." + nid + ".params.max_iterations",
									pm.value.line(),
									pm.value.column() ) );
							}
							const int64_t rawMax = pm.value.asInt();
							if ( rawMax < 1 || rawMax > 1000000 ) {
								return graphErr<CompiledGraph>( CompileError::make(
									CompileErrorCode::InvalidRange,
									nid + ".params.max_iterations must be in [1, 1000000]",
									nid,
									"nodes." + nid + ".params.max_iterations",
									pm.value.line(),
									pm.value.column() ) );
							}
							nd.params.maxIterations = static_cast<uint32_t>( rawMax );
						} else if ( pm.key == "start_open" && *opOpt == NodeOp::Gate ) {
							if ( !pm.value.isBool() ) {
								return graphErr<CompiledGraph>( CompileError::make(
									CompileErrorCode::TypeMismatch,
									nid + ".params.start_open must be a boolean",
									nid,
									"nodes." + nid + ".params.start_open",
									pm.value.line(),
									pm.value.column() ) );
							}
							nd.params.startOpen = pm.value.asBool();
						} else if ( pm.key == "start_closed" && *opOpt == NodeOp::DoOnce ) {
							if ( !pm.value.isBool() ) {
								return graphErr<CompiledGraph>( CompileError::make(
									CompileErrorCode::TypeMismatch,
									nid + ".params.start_closed must be a boolean",
									nid,
									"nodes." + nid + ".params.start_closed",
									pm.value.line(),
									pm.value.column() ) );
							}
							nd.params.startClosed = pm.value.asBool();
						} else {
							return graphErr<CompiledGraph>( CompileError::make(
								CompileErrorCode::SchemaError,
								nid + " unknown or unsupported param '" + pm.key + "' for operator '" + opStr + "'",
								nid,
								"nodes." + nid + ".params." + pm.key,
								pm.keyLine,
								pm.keyColumn ) );
						}
					}
				}

				if ( ( *opOpt == NodeOp::GetComponent || *opOpt == NodeOp::SetComponent ) &&
					 nd.params.component.empty() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError,
						nid + " requires params.component",
						nid,
						"nodes." + nid + ".params",
						item.line(),
						item.column() ) );
				}
				if ( *opOpt == NodeOp::EmitEvent && nd.params.eventName.empty() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError,
						nid + " requires params.event",
						nid,
						"nodes." + nid + ".params",
						item.line(),
						item.column() ) );
				}
				if ( *opOpt == NodeOp::PlayAnimTrigger && nd.params.triggerName.empty() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError,
						nid + " requires params.trigger",
						nid,
						"nodes." + nid + ".params",
						item.line(),
						item.column() ) );
				}
				if ( *opOpt == NodeOp::CallScript && nd.params.functionName.empty() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError,
						nid + " requires params.function",
						nid,
						"nodes." + nid + ".params",
						item.line(),
						item.column() ) );
				}
			}

			nd.args.reserve( gotArgs );
			for ( size_t ai = 0u; ai < argsV->asArray().size(); ++ai ) {
				auto argRes = parsePortArg( argsV->asArray()[ai], nid );
				if ( !argRes )
					return graphErr<CompiledGraph>( std::move( argRes ).error() );
				nd.args.push_back( std::move( argRes ).value() );
			}
			if ( const auto* xyV = nObj.find( "xy" ); xyV != nullptr ) {
				if ( !xyV->isArray() || xyV->asArray().size() != 2u || !xyV->asArray()[0].isNumber() ||
					 !xyV->asArray()[1].isNumber() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::SchemaError, nid + " invalid position", nid, "nodes." + nid + ".xy" ) );
				}
				const auto xF = compiler_detail::strictToF32( xyV->asArray()[0].asNumber(), true );
				const auto yF = compiler_detail::strictToF32( xyV->asArray()[1].asNumber(), true );
				if ( !xF || !yF ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::FloatOverflowOrUnderflow, nid + " invalid xy float", nid ) );
				}
				nd.xy = std::array<float, 2>{ *xF, *yF };
			}
			if ( const auto* noteV = nObj.find( "note" ); noteV != nullptr ) {
				if ( !noteV->isString() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::TypeMismatch, nid + " note must be a string", nid ) );
				}
				nd.note = noteV->asString();
			}
			ast.nodeIndexById.emplace( nid, ast.nodes.size() );
			ast.nodes.push_back( std::move( nd ) );
		}

		// Outputs
		const auto* outVal = obj.find( "outputs" );
		if ( !outVal || !outVal->isObject() ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError, "outputs must be an object", {}, "outputs" ) );
		}
		const auto& outObj = outVal->asObject();
		if ( outObj.empty() || outObj.size() > cfg_.maxOutputs ) {
			return graphErr<CompiledGraph>( CompileError::make(
				CompileErrorCode::SchemaError, "outputs must contain 1 to max_outputs entries", {}, "outputs" ) );
		}
		ast.outputs.reserve( outObj.size() );
		ast.outputTypes.reserve( outObj.size() );
		for ( size_t i = 0u; i < outObj.size(); ++i ) {
			const auto& m = outObj.memberAt( i );
			const auto idErr = compiler_detail::validateGraphIdentifier( m.key, cfg_.maxIdentifierLength );
			if ( idErr != CompileErrorCode::None ) {
				return graphErr<CompiledGraph>( CompileError::make(
					idErr,
					"invalid or reserved output name '" + m.key + "'",
					m.key,
					"outputs." + m.key,
					m.keyLine,
					m.keyColumn ) );
			}
			auto argRes = parsePortArg( m.value, "output " + m.key );
			if ( !argRes )
				return graphErr<CompiledGraph>( std::move( argRes ).error() );
			std::vector<std::string> stack;
			auto typeRes = resolvePortArg( argRes.value(), ast, stack );
			if ( !typeRes )
				return graphErr<CompiledGraph>( std::move( typeRes ).error() );
			ast.outputs.emplace_back( m.key, std::move( argRes ).value() );
			ast.outputTypes.emplace_back( m.key, typeRes.value() );
		}

		// Optional Declarative Typed EventBus Events
		if ( const auto* evVal = obj.find( "events" ); evVal != nullptr ) {
			if ( !evVal->isArray() || evVal->asArray().size() > cfg_.maxEvents ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid event list", {}, "events" ) );
			}
			std::unordered_set<std::string> seenEvents;
			for ( size_t i = 0u; i < evVal->asArray().size(); ++i ) {
				const auto& item = evVal->asArray()[i];
				if ( !item.isObject() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidEventSchema, "event entry must be an object", {}, "events" ) );
				}
				const auto& eObj = item.asObject();
				for ( size_t j = 0u; j < eObj.size(); ++j ) {
					const auto& mk = eObj.memberAt( j ).key;
					if ( mk != "id" && mk != "type" && mk != "when" && mk != "fields" && mk != "note" ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::InvalidEventSchema, "unknown event field '" + mk + "'", {}, "events" ) );
					}
				}
				const auto* idV = eObj.find( "id" );
				const auto* typeV = eObj.find( "type" );
				const auto* whenV = eObj.find( "when" );
				const auto* fieldsV = eObj.find( "fields" );
				if ( !idV || !idV->isString() || !typeV || !typeV->isString() || !whenV || !fieldsV ||
					 !fieldsV->isObject() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidEventSchema, "invalid event output declaration", {}, "events" ) );
				}
				const std::string& eid = idV->asString();
				const auto idErr = compiler_detail::validateGraphIdentifier( eid, cfg_.maxIdentifierLength );
				if ( idErr != CompileErrorCode::None ) {
					return graphErr<CompiledGraph>( CompileError::make(
						idErr, "invalid event id '" + eid + "'", eid, "events" ) );
				}
				if ( !seenEvents.insert( eid ).second ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::DuplicatePort, "duplicate event id '" + eid + "'", eid, "events" ) );
				}
				const std::string& etype = typeV->asString();
				if ( compiler_detail::containsHostCodeInjection( etype ) ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::HostCodeInjection, "host code injection rejected in event type", eid,
						"events" ) );
				}
				const EventTypeSchema* schema = findEventSchema( etype );
				if ( schema == nullptr ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::InvalidEventSchema, "unknown event type '" + etype + "'", eid, "events" ) );
				}
				auto whenArg = parsePortArg( *whenV, "event " + eid + ".when" );
				if ( !whenArg )
					return graphErr<CompiledGraph>( std::move( whenArg ).error() );
				std::vector<std::string> stack;
				auto whenType = resolvePortArg( whenArg.value(), ast, stack );
				if ( !whenType )
					return graphErr<CompiledGraph>( std::move( whenType ).error() );
				if ( whenType.value() != ValueType::Bool ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::TypeMismatch,
						"event " + eid + " when condition must be bool",
						eid,
						"events." + eid + ".when" ) );
				}

				EventDecl ed{};
				ed.id = eid;
				ed.typeName = etype;
				ed.when = std::move( whenArg ).value();
				const auto& fObj = fieldsV->asObject();
				ed.fields.reserve( fObj.size() );
				for ( size_t fi = 0u; fi < fObj.size(); ++fi ) {
					const auto& fm = fObj.memberAt( fi );
					const EventFieldSchema* fs = findEventFieldSchema( *schema, fm.key );
					if ( fs == nullptr ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::InvalidEventSchema,
							"event " + eid + " unknown field '" + fm.key + "' for " + etype,
							eid,
							"events." + eid + ".fields." + fm.key ) );
					}
					auto fArg = parsePortArg( fm.value, "event " + eid + "." + fm.key );
					if ( !fArg )
						return graphErr<CompiledGraph>( std::move( fArg ).error() );
					stack.clear();
					auto fType = resolvePortArg( fArg.value(), ast, stack );
					if ( !fType )
						return graphErr<CompiledGraph>( std::move( fType ).error() );
					if ( fType.value() != fs->graphType ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::TypeMismatch,
							"event " + eid + "." + fm.key + " needs " + std::string( valueTypeName( fs->graphType ) ) +
								", got " + std::string( valueTypeName( fType.value() ) ),
							eid,
							"events." + eid + ".fields." + fm.key ) );
					}
					ed.fields.emplace_back( fm.key, std::move( fArg ).value() );
				}
				if ( const auto* noteV = eObj.find( "note" ); noteV != nullptr ) {
					if ( !noteV->isString() ) {
						return graphErr<CompiledGraph>( CompileError::make(
							CompileErrorCode::TypeMismatch, "event note must be a string", eid ) );
					}
					ed.note = noteV->asString();
				}
				ast.events.push_back( std::move( ed ) );
			}
		}

		// Reject unconnected authored nodes
		{
			std::unordered_set<std::string> reached( ast.topologicalOrder.begin(), ast.topologicalOrder.end() );
			std::vector<std::string> unused;
			for ( const auto& nd : ast.nodes ) {
				if ( !reached.contains( nd.id ) )
					unused.push_back( nd.id );
			}
			if ( !unused.empty() ) {
				std::sort( unused.begin(), unused.end() );
				std::string joined;
				for ( size_t i = 0u; i < unused.size(); ++i ) {
					if ( i > 0u )
						joined += ", ";
					joined += unused[i];
				}
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::UnconnectedNode,
					"unconnected nodes " + joined,
					unused.front() ) );
			}
		}

		// Optional physical unit annotations
		if ( const auto* unitsVal = obj.find( "units" ); unitsVal != nullptr ) {
			if ( !unitsVal->isObject() ) {
				return graphErr<CompiledGraph>( CompileError::make(
					CompileErrorCode::SchemaError, "units must be an object mapping port name to unit string", {},
					"units" ) );
			}
			const auto& uObj = unitsVal->asObject();
			for ( size_t i = 0u; i < uObj.size(); ++i ) {
				const auto& m = uObj.memberAt( i );
				if ( !m.value.isString() ) {
					return graphErr<CompiledGraph>( CompileError::make(
						CompileErrorCode::TypeMismatch, "unit value must be a string at '" + m.key + "'", m.key,
						"units." + m.key ) );
				}
				ast.portUnits.emplace( m.key, m.value.asString() );
			}
			if ( auto unitStatus = validateUnits( ast ); !unitStatus )
				return graphErr<CompiledGraph>( std::move( unitStatus ).error() );
		}

		// Content SHA-256 Digest & Schema Hash (64-bit FNV-1a)
		const std::string canonicalCode = compiler_detail::serializeCanonicalCodeJson( rootVal );
		ast.contentDigestSha256 = compiler_detail::sha256Hex( canonicalCode );
		ast.canonicalPrettyJson = compiler_detail::serializePrettyJson( rootVal );

		{
			std::string sig = "in:";
			for ( size_t i = 0u; i < ast.inputs.size(); ++i ) {
				if ( i > 0u )
					sig.push_back( ',' );
				sig += ast.inputs[i].first;
				sig.push_back( ':' );
				sig += valueTypeName( ast.inputs[i].second );
			}
			sig += "|out:";
			for ( size_t i = 0u; i < ast.outputTypes.size(); ++i ) {
				if ( i > 0u )
					sig.push_back( ',' );
				sig += ast.outputTypes[i].first;
				sig.push_back( ':' );
				sig += valueTypeName( ast.outputTypes[i].second );
			}
			sig += "|st:" + std::to_string( ast.states.size() ) + "|sp:" + std::to_string( ast.springs.size() );
			if ( ast.hasGameplayExecNodes )
				sig += "|gp:1";
			ast.schemaHash = fnv1a64( sig );
		}

		// Lower & Optimize SSA IR
		CompiledGraph compiled{};
		compiled.ssa = buildAndOptimizeIr( ast );
		compiled.ast = std::move( ast );

		if ( compiled.ast.hasGameplayExecNodes ) {
			compiled.gameplayVmProgram = emitGameplayVmProgram( compiled.ast, compiled.ssa, compiled.gameplayVmLayout );
		}

		if ( opts.emitCode ) {
			compiled.codegen.contentDigestSha256 = compiled.ast.contentDigestSha256;
			compiled.codegen.schemaHash = compiled.ast.schemaHash;
			compiled.codegen.cppHeader = emitNative( compiled.ast, compiled.ssa, false );
			if ( compiled.ast.gpuEnabled )
				compiled.codegen.metalSource = emitNative( compiled.ast, compiled.ssa, true );
			if ( opts.emitDylibWrapper && cfg_.emitDylibAbi )
				compiled.codegen.dylibWrapperCpp = emitDylibWrapper( compiled.ast, compiled.ssa );
			if ( opts.emitPreviewDriver )
				compiled.codegen.previewDriverCpp = emitPreviewDriver( compiled.ast, compiled.ssa );
		}

		return graphOk<CompiledGraph>( std::move( compiled ) );
	}

	// ========================================================================
	// Unified SandboxedScriptVm Bytecode Emitter for Gameplay NodeGraphs
	// ========================================================================

	[[nodiscard]] static engine::core::extensibility::VmProgram
	emitGameplayVmProgram( const GraphAst& ast, const SsaProgram& ssa, GameplayVmLayout& outLayout ) {
		using namespace engine::core::extensibility;

		outLayout = GameplayVmLayout{};
		outLayout.stateCount = ssa.gameplayStateCount;
		outLayout.nodeNamesById.resize( ssa.nodes.size() );
		for ( size_t i = 0u; i < ssa.nodes.size(); ++i ) {
			outLayout.nodeNamesById[i] = ssa.nodes[i].name;
		}

		// 1. Pack read-only symbol strings into initialData
		std::vector<uint8_t> initialData;
		std::unordered_map<std::string, uint64_t> strCache;
		auto internSym = [&]( const std::string& s ) -> uint64_t {
			if ( s.empty() ) {
				return 0ull;
			}
			if ( const auto it = strCache.find( s ); it != strCache.end() ) {
				return it->second;
			}
			const uint32_t off = static_cast<uint32_t>( initialData.size() );
			const uint32_t len = static_cast<uint32_t>( s.size() );
			initialData.insert( initialData.end(), reinterpret_cast<const uint8_t*>( s.data() ),
								reinterpret_cast<const uint8_t*>( s.data() ) + len );
			const uint64_t slice = ( static_cast<uint64_t>( off ) << 32u ) | static_cast<uint64_t>( len );
			strCache.emplace( s, slice );
			return slice;
		};

		// Pre-intern all gameplay node symbols so roDataEnd is fixed before statesBase
		for ( const auto& n : ssa.nodes ) {
			(void)internSym( n.params.component );
			(void)internSym( n.params.field );
			(void)internSym( n.params.eventName );
			(void)internSym( n.params.triggerName );
			(void)internSym( n.params.functionName );
		}
		while ( ( initialData.size() & 7u ) != 0u ) {
			initialData.push_back( 0u );
		}
		outLayout.roDataEnd = static_cast<uint32_t>( initialData.size() );

		// 2. Place initial GameplayNodeState array right inside initialData at statesBase
		outLayout.statesBase = outLayout.roDataEnd;
		const size_t stateBytes = static_cast<size_t>( ssa.gameplayStateCount ) * sizeof( GameplayNodeState );
		initialData.resize( initialData.size() + stateBytes, 0u );
		for ( const auto& n : ssa.nodes ) {
			if ( !n.hasGameplayState || n.gameplayStateIndex >= ssa.gameplayStateCount ) {
				continue;
			}
			GameplayNodeState st{};
			if ( n.op == NodeOp::Gate ) {
				st.gateOpen = n.params.startOpen;
			} else if ( n.op == NodeOp::DoOnce ) {
				st.doOnceFired = n.params.startClosed;
			}
			std::memcpy( initialData.data() + outLayout.statesBase +
							 static_cast<size_t>( n.gameplayStateIndex ) * sizeof( GameplayNodeState ),
						 &st, sizeof( GameplayNodeState ) );
			outLayout.stateNodeNames.push_back( n.name );
			outLayout.stateNodeIndices.push_back( n.gameplayStateIndex );
			outLayout.stateNodeOps.push_back( n.op );
		}

		auto slotWidthBytes = []( ValueType t ) noexcept -> uint32_t {
			return ( t == ValueType::Float3 ) ? 24u : 8u;
		};

		uint32_t cursor = static_cast<uint32_t>( initialData.size() );
		outLayout.inputsBase = cursor;
		std::unordered_map<std::string, uint32_t> portByteOff;
		outLayout.inputs.reserve( ast.inputs.size() );
		for ( const auto& [k, t] : ast.inputs ) {
			outLayout.inputs.push_back( GameplayVmPortSlot{ k, t, cursor } );
			portByteOff.emplace( k, cursor );
			cursor += slotWidthBytes( t );
		}

		outLayout.blendSpringBase = cursor;
		for ( const auto& st : ast.states ) {
			outLayout.blendSprings.push_back( GameplayVmPortSlot{ st.id, ValueType::Float, cursor } );
			portByteOff.emplace( st.id, cursor );
			cursor += 8u;
		}
		for ( const auto& sp : ast.springs ) {
			outLayout.blendSprings.push_back( GameplayVmPortSlot{ sp.id, ValueType::Float, cursor } );
			portByteOff.emplace( sp.id, cursor );
			cursor += 8u;
		}

		outLayout.slotsBase = cursor;
		std::vector<uint32_t> nodeByteOff( ssa.nodes.size(), 0u );
		std::vector<uint8_t> nodeHasSlot( ssa.nodes.size(), 0u );
		for ( const uint32_t nid : ssa.evalOrder ) {
			nodeByteOff[nid] = cursor;
			nodeHasSlot[nid] = 1u;
			cursor += slotWidthBytes( ssa.nodes[nid].type );
		}
		for ( const uint32_t nid : ssa.traceOnlyOrder ) {
			if ( nodeHasSlot[nid] == 0u ) {
				nodeByteOff[nid] = cursor;
				nodeHasSlot[nid] = 1u;
				cursor += slotWidthBytes( ssa.nodes[nid].type );
			}
		}

		outLayout.outputsBase = cursor;
		outLayout.outputs.reserve( ssa.outputs.size() );
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			const ValueType ot = ast.outputTypes[i].second;
			outLayout.outputs.push_back( GameplayVmPortSlot{ ssa.outputs[i].first, ot, cursor } );
			cursor += slotWidthBytes( ot );
		}

		outLayout.scratchBase = cursor;
		cursor += 256u; // CallScript / ForLoop argument scratch
		outLayout.requiredMemoryBytes = std::max<uint32_t>( 65536u, cursor );

		// Wire lookup table for inspect/trace
		for ( const auto& [wName, wVal] : ssa.origin.wireOrder ) {
			if ( wVal.kind == IrValKind::Port ) {
				if ( const auto it = portByteOff.find( wVal.portName ); it != portByteOff.end() ) {
					outLayout.wires.push_back( GameplayVmPortSlot{ wName, wVal.type, it->second } );
				}
			} else if ( wVal.kind == IrValKind::Ref && wVal.irId < nodeHasSlot.size() && nodeHasSlot[wVal.irId] != 0u ) {
				outLayout.wires.push_back( GameplayVmPortSlot{ wName, wVal.type, nodeByteOff[wVal.irId] } );
			}
		}

		// 3. Emit SandboxedScriptVm bytecode
		BytecodeBuilder b;
		constexpr uint8_t kZeroReg = 14u; // holds 0 throughout execution as linear-memory base!
		uint32_t activeNodeId = std::numeric_limits<uint32_t>::max();
		auto trackNodePcs = [&]( uint32_t beforePc ) {
			const uint32_t afterPc = b.currentPc();
			for ( uint32_t p = beforePc; p < afterPc; ++p ) {
				outLayout.vmPcToNodeId.push_back( activeNodeId );
			}
		};

		{
			const uint32_t before = b.currentPc();
			b.emitLoadImmI64( kZeroReg, 0 );
			trackNodePcs( before );
		}

		auto emitLoadScalar = [&]( const IrVal& v, uint8_t dstReg ) {
			if ( v.kind == IrValKind::Const ) {
				if ( v.type == ValueType::Float ) {
					b.emitLoadImmF64( dstReg, static_cast<double>( v.constVal.f32 ) );
				} else if ( v.type == ValueType::Uint ) {
					b.emitLoadImmI64( dstReg, static_cast<int64_t>( v.constVal.u32 ) );
				} else {
					b.emitLoadImmI64( dstReg, v.constVal.b ? 1 : 0 );
				}
				return;
			}
			const uint32_t off =
				( v.kind == IrValKind::Port ) ? portByteOff.at( v.portName ) : nodeByteOff[v.irId];
			if ( v.type == ValueType::Float ) {
				b.emitMem( VmOpcode::LoadF64, dstReg, kZeroReg, static_cast<int64_t>( off ) );
			} else {
				b.emitMem( VmOpcode::LoadI64, dstReg, kZeroReg, static_cast<int64_t>( off ) );
			}
		};

		auto emitLoadVec3 = [&]( const IrVal& v, uint8_t rx, uint8_t ry, uint8_t rz ) {
			if ( v.type == ValueType::Float ) {
				emitLoadScalar( v, rx );
				b.emitMov( ry, rx );
				b.emitMov( rz, rx );
				return;
			}
			if ( v.kind == IrValKind::Const ) {
				b.emitLoadImmF64( rx, static_cast<double>( v.constVal.f32x3[0] ) );
				b.emitLoadImmF64( ry, static_cast<double>( v.constVal.f32x3[1] ) );
				b.emitLoadImmF64( rz, static_cast<double>( v.constVal.f32x3[2] ) );
				return;
			}
			const uint32_t off =
				( v.kind == IrValKind::Port ) ? portByteOff.at( v.portName ) : nodeByteOff[v.irId];
			b.emitMem( VmOpcode::LoadF64, rx, kZeroReg, static_cast<int64_t>( off ) );
			b.emitMem( VmOpcode::LoadF64, ry, kZeroReg, static_cast<int64_t>( off ) + 8 );
			b.emitMem( VmOpcode::LoadF64, rz, kZeroReg, static_cast<int64_t>( off ) + 16 );
		};

		auto emitStoreZero = [&]( uint32_t off, ValueType t ) {
			if ( t == ValueType::Float3 ) {
				b.emitLoadImmF64( 13u, 0.0 );
				b.emitMem( VmOpcode::StoreF64, 13u, kZeroReg, static_cast<int64_t>( off ) );
				b.emitMem( VmOpcode::StoreF64, 13u, kZeroReg, static_cast<int64_t>( off ) + 8 );
				b.emitMem( VmOpcode::StoreF64, 13u, kZeroReg, static_cast<int64_t>( off ) + 16 );
			} else if ( t == ValueType::Float ) {
				b.emitLoadImmF64( 13u, 0.0 );
				b.emitMem( VmOpcode::StoreF64, 13u, kZeroReg, static_cast<int64_t>( off ) );
			} else {
				b.emitLoadImmI64( 13u, 0 );
				b.emitMem( VmOpcode::StoreI64, 13u, kZeroReg, static_cast<int64_t>( off ) );
			}
		};

		auto emitFloatOp = [&]( NodeOp op, uint8_t dst, uint8_t a, uint8_t bReg, uint8_t cReg, uint8_t tmp ) {
			switch ( op ) {
				case NodeOp::Add:
					b.emitAlu( VmOpcode::AddF64, dst, a, bReg );
					break;
				case NodeOp::Sub:
					b.emitAlu( VmOpcode::SubF64, dst, a, bReg );
					break;
				case NodeOp::Mul:
					b.emitAlu( VmOpcode::MulF64, dst, a, bReg );
					break;
				case NodeOp::Div:
					b.emitAlu( VmOpcode::DivF64, dst, a, bReg );
					break;
				case NodeOp::Neg:
					b.emitAlu( VmOpcode::NegF64, dst, a );
					break;
				case NodeOp::Abs:
					b.emitAlu( VmOpcode::AbsF64, dst, a );
					break;
				case NodeOp::Min:
					b.emitAlu( VmOpcode::MinF64, dst, a, bReg );
					break;
				case NodeOp::Max:
					b.emitAlu( VmOpcode::MaxF64, dst, a, bReg );
					break;
				case NodeOp::Clamp:
					b.emitAlu( VmOpcode::MaxF64, dst, a, bReg );
					b.emitAlu( VmOpcode::MinF64, dst, dst, cReg );
					break;
				case NodeOp::Sat:
					b.emitLoadImmF64( tmp, 0.0 );
					b.emitAlu( VmOpcode::MaxF64, dst, a, tmp );
					b.emitLoadImmF64( tmp, 1.0 );
					b.emitAlu( VmOpcode::MinF64, dst, dst, tmp );
					break;
				case NodeOp::Mix:
					b.emitAlu( VmOpcode::SubF64, tmp, bReg, a );
					b.emitAlu( VmOpcode::FmaF64, dst, tmp, cReg, a );
					break;
				case NodeOp::MixConst:
					b.emitAlu( VmOpcode::FmaF64, dst, bReg, cReg, a );
					break;
				case NodeOp::Fma:
					b.emitAlu( VmOpcode::FmaF64, dst, a, bReg, cReg );
					break;
				case NodeOp::Fms:
					b.emitAlu( VmOpcode::NegF64, tmp, cReg );
					b.emitAlu( VmOpcode::FmaF64, dst, a, bReg, tmp );
					break;
				case NodeOp::Fnma:
					b.emitAlu( VmOpcode::NegF64, tmp, a );
					b.emitAlu( VmOpcode::FmaF64, dst, tmp, bReg, cReg );
					break;
				case NodeOp::Smoothstep:
					b.emitAlu( VmOpcode::SubF64, tmp, bReg, a );
					b.emitAlu( VmOpcode::SubF64, dst, cReg, a );
					b.emitAlu( VmOpcode::DivF64, dst, dst, tmp );
					b.emitLoadImmF64( tmp, 0.0 );
					b.emitAlu( VmOpcode::MaxF64, dst, dst, tmp );
					b.emitLoadImmF64( tmp, 1.0 );
					b.emitAlu( VmOpcode::MinF64, dst, dst, tmp );
					b.emitLoadImmF64( tmp, -2.0 );
					b.emitAlu( VmOpcode::MulF64, tmp, tmp, dst );
					b.emitLoadImmF64( 11u, 3.0 );
					b.emitAlu( VmOpcode::AddF64, tmp, tmp, 11u );
					b.emitAlu( VmOpcode::MulF64, dst, dst, dst );
					b.emitAlu( VmOpcode::MulF64, dst, dst, tmp );
					break;
				case NodeOp::SmoothstepConst:
					b.emitAlu( VmOpcode::SubF64, dst, cReg, a );
					b.emitAlu( VmOpcode::MulF64, dst, dst, bReg );
					b.emitLoadImmF64( tmp, 0.0 );
					b.emitAlu( VmOpcode::MaxF64, dst, dst, tmp );
					b.emitLoadImmF64( tmp, 1.0 );
					b.emitAlu( VmOpcode::MinF64, dst, dst, tmp );
					b.emitLoadImmF64( tmp, -2.0 );
					b.emitAlu( VmOpcode::MulF64, tmp, tmp, dst );
					b.emitLoadImmF64( 11u, 3.0 );
					b.emitAlu( VmOpcode::AddF64, tmp, tmp, 11u );
					b.emitAlu( VmOpcode::MulF64, dst, dst, dst );
					b.emitAlu( VmOpcode::MulF64, dst, dst, tmp );
					break;
				case NodeOp::Sqrt:
					b.emitAlu( VmOpcode::SqrtF64, dst, a );
					break;
				case NodeOp::Exp:
					b.emitAlu( VmOpcode::ExpF64, dst, a );
					break;
				case NodeOp::Log:
					b.emitAlu( VmOpcode::LogF64, dst, a );
					break;
				case NodeOp::Sin:
					b.emitAlu( VmOpcode::SinF64, dst, a );
					break;
				case NodeOp::Cos:
					b.emitAlu( VmOpcode::CosF64, dst, a );
					break;
				case NodeOp::Floor:
					b.emitAlu( VmOpcode::FloorF64, dst, a );
					break;
				case NodeOp::Ceil:
					b.emitAlu( VmOpcode::CeilF64, dst, a );
					break;
				case NodeOp::Round:
					b.emitAlu( VmOpcode::RoundF64, dst, a );
					break;
				case NodeOp::Pow:
					b.emitAlu( VmOpcode::PowF64, dst, a, bReg );
					break;
				default:
					b.emitLoadImmF64( dst, 0.0 );
					break;
			}
		};

		auto emitNode = [&]( uint32_t nid ) {
			activeNodeId = nid;
			const uint32_t beforeNode = b.currentPc();
			const IrNode& node = ssa.nodes[nid];
			const uint32_t outOff = nodeByteOff[nid];

			// Branch-arm guard check (outermost to innermost)
			const bool hasGuard = ( nid < ssa.branchGuards.size() && ssa.branchGuards[nid].hasGuard );
			const auto skipLbl = b.createLabel();
			const auto endNodeLbl = b.createLabel();
			if ( hasGuard ) {
				std::vector<const GameplayBranchGuard*> chain;
				int32_t cur = static_cast<int32_t>( nid );
				uint32_t hops = 0u;
				while ( cur >= 0 && static_cast<size_t>( cur ) < ssa.branchGuards.size() && ++hops <= 64u ) {
					const GameplayBranchGuard& g = ssa.branchGuards[static_cast<size_t>( cur )];
					if ( !g.hasGuard ) {
						break;
					}
					chain.push_back( &g );
					cur = g.parentNodeId;
				}
				std::reverse( chain.begin(), chain.end() );
				for ( const GameplayBranchGuard* gp : chain ) {
					emitLoadScalar( gp->condVal, 10u );
					if ( gp->expectTrue ) {
						b.emitJumpIfZero( 10u, skipLbl );
					} else {
						b.emitJumpIfNonZero( 10u, skipLbl );
					}
				}
			}

			if ( !isGameplayNodeOp( node.op ) ) {
				if ( node.type == ValueType::Bool ) {
					switch ( node.op ) {
						case NodeOp::Not:
							emitLoadScalar( node.args[0], 0u );
							b.emitLoadImmI64( 1u, 0 );
							b.emitAlu( VmOpcode::CmpEqI64, 0u, 0u, 1u );
							break;
						case NodeOp::And:
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::AndI64, 0u, 0u, 1u );
							break;
						case NodeOp::Or:
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::OrI64, 0u, 0u, 1u );
							break;
						case NodeOp::Select: {
							const auto fLbl = b.createLabel();
							const auto dLbl = b.createLabel();
							emitLoadScalar( node.args[0], 2u );
							b.emitJumpIfZero( 2u, fLbl );
							emitLoadScalar( node.args[1], 0u );
							b.emitJump( dLbl );
							b.bindLabel( fLbl );
							emitLoadScalar( node.args[2], 0u );
							b.bindLabel( dLbl );
							break;
						}
						case NodeOp::Lt:
						case NodeOp::Le:
						case NodeOp::Gt:
						case NodeOp::Ge:
						case NodeOp::Eq:
						case NodeOp::Ne: {
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							if ( node.args[0].type == ValueType::Float ) {
								if ( node.op == NodeOp::Ne ) {
									b.emitAlu( VmOpcode::CmpEqF64, 0u, 0u, 1u );
									b.emitLoadImmI64( 2u, 1 );
									b.emitAlu( VmOpcode::XorI64, 0u, 0u, 2u );
								} else {
									VmOpcode cop = VmOpcode::CmpEqF64;
									if ( node.op == NodeOp::Lt )
										cop = VmOpcode::CmpLtF64;
									else if ( node.op == NodeOp::Le )
										cop = VmOpcode::CmpLeF64;
									else if ( node.op == NodeOp::Gt )
										cop = VmOpcode::CmpGtF64;
									else if ( node.op == NodeOp::Ge )
										cop = VmOpcode::CmpGeF64;
									b.emitAlu( cop, 0u, 0u, 1u );
								}
							} else {
								VmOpcode cop = VmOpcode::CmpEqI64;
								if ( node.op == NodeOp::Lt )
									cop = VmOpcode::CmpLtI64;
								else if ( node.op == NodeOp::Le )
									cop = VmOpcode::CmpLeI64;
								else if ( node.op == NodeOp::Gt )
									cop = VmOpcode::CmpGtI64;
								else if ( node.op == NodeOp::Ge )
									cop = VmOpcode::CmpGeI64;
								else if ( node.op == NodeOp::Ne )
									cop = VmOpcode::CmpNeI64;
								b.emitAlu( cop, 0u, 0u, 1u );
							}
							break;
						}
						default:
							b.emitLoadImmI64( 0u, 0 );
							break;
					}
					b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
				} else if ( node.type == ValueType::Uint ) {
					switch ( node.op ) {
						case NodeOp::Add:
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::AddI64, 0u, 0u, 1u );
							break;
						case NodeOp::Sub:
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::SubI64, 0u, 0u, 1u );
							break;
						case NodeOp::Mul:
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::MulI64, 0u, 0u, 1u );
							break;
						case NodeOp::Min: {
							const auto keepA = b.createLabel();
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::CmpLeI64, 2u, 0u, 1u );
							b.emitJumpIfNonZero( 2u, keepA );
							b.emitMov( 0u, 1u );
							b.bindLabel( keepA );
							break;
						}
						case NodeOp::Max: {
							const auto keepA = b.createLabel();
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							b.emitAlu( VmOpcode::CmpGeI64, 2u, 0u, 1u );
							b.emitJumpIfNonZero( 2u, keepA );
							b.emitMov( 0u, 1u );
							b.bindLabel( keepA );
							break;
						}
						case NodeOp::Clamp: {
							const auto l1 = b.createLabel();
							const auto l2 = b.createLabel();
							emitLoadScalar( node.args[0], 0u );
							emitLoadScalar( node.args[1], 1u );
							emitLoadScalar( node.args[2], 2u );
							b.emitAlu( VmOpcode::CmpGeI64, 3u, 0u, 1u );
							b.emitJumpIfNonZero( 3u, l1 );
							b.emitMov( 0u, 1u );
							b.bindLabel( l1 );
							b.emitAlu( VmOpcode::CmpLeI64, 3u, 0u, 2u );
							b.emitJumpIfNonZero( 3u, l2 );
							b.emitMov( 0u, 2u );
							b.bindLabel( l2 );
							break;
						}
						case NodeOp::Select: {
							const auto fLbl = b.createLabel();
							const auto dLbl = b.createLabel();
							emitLoadScalar( node.args[0], 2u );
							b.emitJumpIfZero( 2u, fLbl );
							emitLoadScalar( node.args[1], 0u );
							b.emitJump( dLbl );
							b.bindLabel( fLbl );
							emitLoadScalar( node.args[2], 0u );
							b.bindLabel( dLbl );
							break;
						}
						default:
							b.emitLoadImmI64( 0u, 0 );
							break;
					}
					// Clamp to uint32 range cleanly
					b.emitLoadImmI64( 3u, static_cast<int64_t>( 0xFFFFFFFFull ) );
					b.emitAlu( VmOpcode::AndI64, 0u, 0u, 3u );
					b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
				} else if ( node.type == ValueType::Float ) {
					if ( node.op == NodeOp::X || node.op == NodeOp::Y || node.op == NodeOp::Z ) {
						emitLoadVec3( node.args[0], 0u, 1u, 2u );
						const uint8_t src = ( node.op == NodeOp::X ) ? 0u : ( ( node.op == NodeOp::Y ) ? 1u : 2u );
						b.emitMem( VmOpcode::StoreF64, src, kZeroReg, static_cast<int64_t>( outOff ) );
					} else if ( node.op == NodeOp::Dot ) {
						emitLoadVec3( node.args[0], 0u, 1u, 2u );
						emitLoadVec3( node.args[1], 3u, 4u, 5u );
						b.emitAlu( VmOpcode::MulF64, 0u, 0u, 3u );
						b.emitAlu( VmOpcode::MulF64, 1u, 1u, 4u );
						b.emitAlu( VmOpcode::AddF64, 0u, 0u, 1u );
						b.emitAlu( VmOpcode::MulF64, 2u, 2u, 5u );
						b.emitAlu( VmOpcode::AddF64, 0u, 0u, 2u );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
					} else if ( node.op == NodeOp::Select ) {
						const auto fLbl = b.createLabel();
						const auto dLbl = b.createLabel();
						emitLoadScalar( node.args[0], 2u );
						b.emitJumpIfZero( 2u, fLbl );
						emitLoadScalar( node.args[1], 0u );
						b.emitJump( dLbl );
						b.bindLabel( fLbl );
						emitLoadScalar( node.args[2], 0u );
						b.bindLabel( dLbl );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
					} else {
						emitLoadScalar( node.args[0], 0u );
						if ( node.args.size() > 1u ) {
							emitLoadScalar( node.args[1], 1u );
						}
						if ( node.args.size() > 2u ) {
							emitLoadScalar( node.args[2], 2u );
						}
						emitFloatOp( node.op, 4u, 0u, 1u, 2u, 3u );
						b.emitMem( VmOpcode::StoreF64, 4u, kZeroReg, static_cast<int64_t>( outOff ) );
					}
				} else {
					// ValueType::Float3
					if ( node.op == NodeOp::Vec3 ) {
						emitLoadScalar( node.args[0], 0u );
						emitLoadScalar( node.args[1], 1u );
						emitLoadScalar( node.args[2], 2u );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, static_cast<int64_t>( outOff ) + 8 );
						b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, static_cast<int64_t>( outOff ) + 16 );
					} else if ( node.op == NodeOp::Select ) {
						const auto fLbl = b.createLabel();
						const auto dLbl = b.createLabel();
						emitLoadScalar( node.args[0], 10u );
						b.emitJumpIfZero( 10u, fLbl );
						emitLoadVec3( node.args[1], 0u, 1u, 2u );
						b.emitJump( dLbl );
						b.bindLabel( fLbl );
						emitLoadVec3( node.args[2], 0u, 1u, 2u );
						b.bindLabel( dLbl );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, static_cast<int64_t>( outOff ) + 8 );
						b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, static_cast<int64_t>( outOff ) + 16 );
					} else {
						emitLoadVec3( node.args[0], 0u, 1u, 2u );
						if ( node.args.size() > 1u ) {
							emitLoadVec3( node.args[1], 3u, 4u, 5u );
						}
						if ( node.args.size() > 2u ) {
							emitLoadVec3( node.args[2], 6u, 7u, 8u );
						}
						for ( uint8_t lane = 0u; lane < 3u; ++lane ) {
							emitFloatOp( node.op, 9u, lane, static_cast<uint8_t>( 3u + lane ),
										 static_cast<uint8_t>( 6u + lane ), 10u );
							b.emitMem( VmOpcode::StoreF64, 9u, kZeroReg,
									   static_cast<int64_t>( outOff ) + static_cast<int64_t>( lane ) * 8 );
						}
					}
				}
			} else {
				// Gameplay Control-Flow, Stateful & ECS/Engine Action Nodes
				const int64_t stBase = static_cast<int64_t>( outLayout.statesBase ) +
									   static_cast<int64_t>( node.gameplayStateIndex ) *
										   static_cast<int64_t>( sizeof( GameplayNodeState ) );
				switch ( node.op ) {
					case NodeOp::Branch: {
						const auto fLbl = b.createLabel();
						const auto dLbl = b.createLabel();
						emitLoadScalar( node.args[0], 10u );
						b.emitJumpIfZero( 10u, fLbl );
						if ( node.type == ValueType::Float3 ) {
							emitLoadVec3( node.args[1], 0u, 1u, 2u );
							b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
							b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, static_cast<int64_t>( outOff ) + 8 );
							b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, static_cast<int64_t>( outOff ) + 16 );
						} else {
							emitLoadScalar( node.args[1], 0u );
							b.emitMem( node.type == ValueType::Float ? VmOpcode::StoreF64 : VmOpcode::StoreI64, 0u,
									   kZeroReg, static_cast<int64_t>( outOff ) );
						}
						b.emitJump( dLbl );
						b.bindLabel( fLbl );
						if ( node.args.size() == 2u ) {
							emitStoreZero( outOff, node.type );
						} else if ( node.type == ValueType::Float3 ) {
							emitLoadVec3( node.args[2], 0u, 1u, 2u );
							b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
							b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, static_cast<int64_t>( outOff ) + 8 );
							b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, static_cast<int64_t>( outOff ) + 16 );
						} else {
							emitLoadScalar( node.args[2], 0u );
							b.emitMem( node.type == ValueType::Float ? VmOpcode::StoreF64 : VmOpcode::StoreI64, 0u,
									   kZeroReg, static_cast<int64_t>( outOff ) );
						}
						b.bindLabel( dLbl );
						break;
					}
					case NodeOp::Sequence: {
						b.emitLoadImmI64( 0u, 1 );
						for ( const auto& a : node.args ) {
							if ( a.type == ValueType::Bool ) {
								emitLoadScalar( a, 1u );
								b.emitAlu( VmOpcode::AndI64, 0u, 0u, 1u );
							}
						}
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::ForLoop: {
						const auto loopHdr = b.createLabel();
						const auto doneLoop = b.createLabel();
						const auto useMax = b.createLabel();
						if ( node.args.size() == 4u ) {
							emitLoadScalar( node.args[2], 9u ); // acc
							emitLoadScalar( node.args[3], 11u ); // stepDelta
						} else {
							b.emitLoadImmF64( 9u, 0.0 );
							emitLoadScalar( node.args[2], 11u );
						}
						emitLoadScalar( node.args[0], 10u ); // exec
						b.emitJumpIfZero( 10u, doneLoop );
						emitLoadScalar( node.args[1], 10u ); // count
						b.emitLoadImmI64( 12u, static_cast<int64_t>( node.params.maxIterations ) );
						b.emitAlu( VmOpcode::CmpLtI64, 13u, 10u, 12u );
						b.emitJumpIfNonZero( 13u, useMax );
						b.emitMov( 10u, 12u );
						b.bindLabel( useMax );
						b.emitLoadImmI64( 8u, 0 ); // i = 0
						const uint64_t fnSlice = internSym( node.params.functionName );
						b.bindLabel( loopHdr );
						b.emitAlu( VmOpcode::CmpLtI64, 13u, 8u, 10u );
						b.emitJumpIfZero( 13u, doneLoop );
						if ( fnSlice != 0ull ) {
							b.emitAlu( VmOpcode::I64ToF64, 0u, 8u );
							b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outLayout.scratchBase ) );
							b.emitMem( VmOpcode::StoreF64, 9u, kZeroReg,
									   static_cast<int64_t>( outLayout.scratchBase ) + 8 );
							b.emitMem( VmOpcode::StoreF64, 11u, kZeroReg,
									   static_cast<int64_t>( outLayout.scratchBase ) + 16 );
							b.emitAlu( VmOpcode::AddF64, 3u, 9u, 11u ); // fallback if no script host
							b.emitLoadImmI64( 0u, static_cast<int64_t>( fnSlice ) );
							b.emitLoadImmI64( 1u, 3 );
							b.emitLoadImmI64( 2u, static_cast<int64_t>( outLayout.scratchBase ) );
							b.emitSyscall( gameplaySyscallId( GameplaySyscallId::CallScript ), 0u, 0u );
							b.emitMov( 9u, 0u );
						} else {
							b.emitAlu( VmOpcode::AddF64, 9u, 9u, 11u );
						}
						b.emitLoadImmI64( 13u, 1 );
						b.emitAlu( VmOpcode::AddI64, 8u, 8u, 13u );
						b.emitJump( loopHdr );
						b.bindLabel( doneLoop );
						b.emitMem( VmOpcode::StoreF64, 9u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::Gate: {
						const int64_t offOpen = stBase + static_cast<int64_t>( offsetof( GameplayNodeState, gateOpen ) );
						const auto skipOpen = b.createLabel();
						const auto skipClose = b.createLabel();
						emitLoadScalar( node.args[1], 1u );
						b.emitJumpIfZero( 1u, skipOpen );
						b.emitLoadImmI64( 2u, 1 );
						b.emitMem( VmOpcode::StoreU8, 2u, kZeroReg, offOpen );
						b.bindLabel( skipOpen );
						emitLoadScalar( node.args[2], 1u );
						b.emitJumpIfZero( 1u, skipClose );
						b.emitLoadImmI64( 2u, 0 );
						b.emitMem( VmOpcode::StoreU8, 2u, kZeroReg, offOpen );
						b.bindLabel( skipClose );
						b.emitMem( VmOpcode::LoadU8, 2u, kZeroReg, offOpen );
						emitLoadScalar( node.args[0], 0u );
						b.emitAlu( VmOpcode::AndI64, 0u, 0u, 2u );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::DoOnce: {
						const int64_t offFired =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, doOnceFired ) );
						const auto skipReset = b.createLabel();
						const auto doneDoOnce = b.createLabel();
						emitLoadScalar( node.args[1], 1u );
						b.emitJumpIfZero( 1u, skipReset );
						b.emitLoadImmI64( 2u, 0 );
						b.emitMem( VmOpcode::StoreU8, 2u, kZeroReg, offFired );
						b.bindLabel( skipReset );
						b.emitLoadImmI64( 0u, 0 ); // fired = false
						emitLoadScalar( node.args[0], 1u );
						b.emitJumpIfZero( 1u, doneDoOnce );
						b.emitMem( VmOpcode::LoadU8, 2u, kZeroReg, offFired );
						b.emitJumpIfNonZero( 2u, doneDoOnce );
						b.emitLoadImmI64( 0u, 1 );
						b.emitMem( VmOpcode::StoreU8, 0u, kZeroReg, offFired );
						b.bindLabel( doneDoOnce );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::Delay: {
						const int64_t offAct =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, delayActive ) );
						const int64_t offEl =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, delayElapsedSec ) );
						const int64_t offTgt =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, delayTargetSec ) );
						const int64_t offRes =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, delayResidualSec ) );

						const auto checkActiveLbl = b.createLabel();
						const auto idleNotTrigLbl = b.createLabel();
						const auto instantDoneLbl = b.createLabel();
						const auto storeElapsedLbl = b.createLabel();
						const auto doneDelayLbl = b.createLabel();

						b.emitLoadImmI64( 9u, 0 );			// done = 0
						emitLoadScalar( node.args[0], 8u ); // trigger
						emitLoadScalar( node.args[1], 11u ); // dur
						emitLoadScalar( node.args[2], 12u ); // dt
						b.emitLoadImmF64( 13u, 0.0 );
						b.emitAlu( VmOpcode::MaxF64, 12u, 12u, 13u ); // stepDt = max(dt, 0.0)

						b.emitMem( VmOpcode::LoadU8, 10u, kZeroReg, offAct );
						b.emitJumpIfNonZero( 10u, checkActiveLbl );

						// !delayActive
						b.emitJumpIfZero( 8u, idleNotTrigLbl );
						// trigger && !delayActive
						b.emitLoadImmF64( 13u, 0.0 );
						b.emitAlu( VmOpcode::CmpLeF64, 0u, 11u, 13u );
						b.emitJumpIfNonZero( 0u, instantDoneLbl );
						b.emitLoadImmI64( 0u, 1 );
						b.emitMem( VmOpcode::StoreU8, 0u, kZeroReg, offAct );
						b.emitMem( VmOpcode::LoadF64, 0u, kZeroReg, offRes );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, offEl );
						b.emitLoadImmF64( 0u, 0.0 );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, offRes );
						b.emitMem( VmOpcode::StoreF64, 11u, kZeroReg, offTgt );
						b.emitJump( checkActiveLbl );

						b.bindLabel( instantDoneLbl );
						b.emitLoadImmI64( 9u, 1 );
						b.emitJump( doneDelayLbl );

						b.bindLabel( idleNotTrigLbl );
						b.emitLoadImmF64( 0u, 0.0 );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, offRes );
						b.emitJump( doneDelayLbl );

						b.bindLabel( checkActiveLbl );
						b.emitMem( VmOpcode::LoadU8, 0u, kZeroReg, offAct );
						b.emitJumpIfZero( 0u, doneDelayLbl );
						b.emitMem( VmOpcode::LoadF64, 0u, kZeroReg, offEl );
						b.emitAlu( VmOpcode::AddF64, 0u, 0u, 12u ); // elapsed += stepDt
						b.emitMem( VmOpcode::LoadF64, 1u, kZeroReg, offTgt );
						b.emitLoadImmF64( 2u, 1e-7 );
						b.emitAlu( VmOpcode::AddF64, 3u, 0u, 2u );
						b.emitAlu( VmOpcode::CmpGeF64, 4u, 3u, 1u );
						b.emitJumpIfZero( 4u, storeElapsedLbl );
						// Completed: preserve exact residual (elapsed - target)
						b.emitAlu( VmOpcode::SubF64, 2u, 0u, 1u );
						b.emitLoadImmF64( 3u, 0.0 );
						b.emitAlu( VmOpcode::MaxF64, 2u, 2u, 3u );
						b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, offRes );
						b.emitLoadImmI64( 3u, 0 );
						b.emitMem( VmOpcode::StoreU8, 3u, kZeroReg, offAct );
						b.emitLoadImmF64( 3u, 0.0 );
						b.emitMem( VmOpcode::StoreF64, 3u, kZeroReg, offEl );
						b.emitLoadImmI64( 9u, 1 );
						b.emitJump( doneDelayLbl );

						b.bindLabel( storeElapsedLbl );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, offEl );

						b.bindLabel( doneDelayLbl );
						b.emitMem( VmOpcode::StoreI64, 9u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::Counter: {
						const int64_t offCnt =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, counterValue ) );
						const auto skipRst = b.createLabel();
						const auto skipInc = b.createLabel();
						b.emitMem( VmOpcode::LoadI32, 0u, kZeroReg, offCnt );
						b.emitLoadImmI64( 3u, static_cast<int64_t>( 0xFFFFFFFFull ) );
						b.emitAlu( VmOpcode::AndI64, 0u, 0u, 3u );
						emitLoadScalar( node.args[1], 1u );
						b.emitJumpIfZero( 1u, skipRst );
						b.emitLoadImmI64( 0u, 0 );
						b.bindLabel( skipRst );
						emitLoadScalar( node.args[0], 1u );
						b.emitJumpIfZero( 1u, skipInc );
						if ( node.args.size() == 3u ) {
							emitLoadScalar( node.args[2], 2u );
						} else {
							b.emitLoadImmI64( 2u, 1 );
						}
						b.emitAlu( VmOpcode::AddI64, 0u, 0u, 2u );
						b.emitAlu( VmOpcode::AndI64, 0u, 0u, 3u );
						b.bindLabel( skipInc );
						b.emitMem( VmOpcode::StoreI32, 0u, kZeroReg, offCnt );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::GetComponent: {
						emitLoadScalar( node.args[0], 0u );
						b.emitLoadImmI64( 1u, static_cast<int64_t>( internSym( node.params.component ) ) );
						b.emitLoadImmI64( 2u, static_cast<int64_t>( internSym( node.params.field ) ) );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EcsGet ), 0u, 0u );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::SetComponent: {
						const auto skipSet = b.createLabel();
						b.emitLoadImmI64( 0u, 0 );
						emitLoadScalar( node.args[0], 8u );
						b.emitJumpIfZero( 8u, skipSet );
						emitLoadScalar( node.args[1], 0u );
						b.emitLoadImmI64( 1u, static_cast<int64_t>( internSym( node.params.component ) ) );
						b.emitLoadImmI64( 2u, static_cast<int64_t>( internSym( node.params.field ) ) );
						emitLoadScalar( node.args[2], 3u );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EcsSet ), 0u, 0u );
						b.bindLabel( skipSet );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::EmitEvent: {
						const auto skipEmit = b.createLabel();
						b.emitLoadImmI64( 0u, 0 );
						emitLoadScalar( node.args[0], 8u );
						b.emitJumpIfZero( 8u, skipEmit );
						b.emitLoadImmI64( 0u, static_cast<int64_t>( internSym( node.params.eventName ) ) );
						emitLoadScalar( node.args[1], 1u );
						emitLoadScalar( node.args[2], 2u );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EventEmit ), 0u, 0u );
						b.bindLabel( skipEmit );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::ApplyImpulse: {
						const auto skipImp = b.createLabel();
						b.emitLoadImmI64( 0u, 0 );
						emitLoadScalar( node.args[0], 8u );
						b.emitJumpIfZero( 8u, skipImp );
						emitLoadScalar( node.args[1], 0u );
						emitLoadVec3( node.args[2], 1u, 2u, 3u );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::ApplyImpulse ), 0u, 0u );
						b.bindLabel( skipImp );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::RaycastQuery: {
						const int64_t offDist =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, lastRayHitDist ) );
						const int64_t offEnt =
							stBase + static_cast<int64_t>( offsetof( GameplayNodeState, lastRayHitEntity ) );
						emitLoadVec3( node.args[0], 0u, 1u, 2u );
						emitLoadVec3( node.args[1], 3u, 4u, 5u );
						emitLoadScalar( node.args[2], 6u );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::RaycastQuery ), 0u, 0u );
						b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, offDist );
						b.emitMem( VmOpcode::StoreI32, 2u, kZeroReg, offEnt );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::PlayAnimTrigger: {
						const auto skipAnim = b.createLabel();
						b.emitLoadImmI64( 0u, 0 );
						emitLoadScalar( node.args[0], 8u );
						b.emitJumpIfZero( 8u, skipAnim );
						emitLoadScalar( node.args[1], 0u );
						b.emitLoadImmI64( 1u, static_cast<int64_t>( internSym( node.params.triggerName ) ) );
						emitLoadScalar( node.args[2], 2u );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::PlayAnimTrigger ), 0u, 0u );
						b.bindLabel( skipAnim );
						b.emitMem( VmOpcode::StoreI64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					case NodeOp::CallScript: {
						const auto skipCall = b.createLabel();
						b.emitLoadImmF64( 0u, 0.0 );
						emitLoadScalar( node.args[0], 8u );
						b.emitJumpIfZero( 8u, skipCall );
						const uint32_t nArgs =
							( node.args.size() > 1u ) ? static_cast<uint32_t>( node.args.size() - 1u ) : 0u;
						for ( uint32_t i = 0u; i < nArgs && i < 16u; ++i ) {
							const IrVal& av = node.args[i + 1u];
							emitLoadScalar( av, 10u );
							if ( av.type != ValueType::Float ) {
								b.emitAlu( VmOpcode::I64ToF64, 10u, 10u );
							}
							b.emitMem( VmOpcode::StoreF64, 10u, kZeroReg,
									   static_cast<int64_t>( outLayout.scratchBase ) + static_cast<int64_t>( i ) * 8 );
						}
						b.emitLoadImmF64( 3u, 0.0 );
						b.emitLoadImmI64( 0u, static_cast<int64_t>( internSym( node.params.functionName ) ) );
						b.emitLoadImmI64( 1u, static_cast<int64_t>( nArgs ) );
						b.emitLoadImmI64( 2u, static_cast<int64_t>( outLayout.scratchBase ) );
						b.emitSyscall( gameplaySyscallId( GameplaySyscallId::CallScript ), 0u, 0u );
						b.bindLabel( skipCall );
						b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( outOff ) );
						break;
					}
					default:
						emitStoreZero( outOff, node.type );
						break;
				}
			}

			if ( hasGuard ) {
				b.emitJump( endNodeLbl );
				b.bindLabel( skipLbl );
				emitStoreZero( outOff, node.type );
				b.bindLabel( endNodeLbl );
			}
			trackNodePcs( beforeNode );
		};

		for ( const uint32_t nid : ssa.evalOrder ) {
			emitNode( nid );
		}

		// Copy graph outputs into outLayout.outputsBase
		activeNodeId = std::numeric_limits<uint32_t>::max();
		{
			const uint32_t beforeOut = b.currentPc();
			for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
				const IrVal& ov = ssa.outputs[i].second;
				const uint32_t dstOff = outLayout.outputs[i].byteOffset;
				if ( ov.type == ValueType::Float3 ) {
					emitLoadVec3( ov, 0u, 1u, 2u );
					b.emitMem( VmOpcode::StoreF64, 0u, kZeroReg, static_cast<int64_t>( dstOff ) );
					b.emitMem( VmOpcode::StoreF64, 1u, kZeroReg, static_cast<int64_t>( dstOff ) + 8 );
					b.emitMem( VmOpcode::StoreF64, 2u, kZeroReg, static_cast<int64_t>( dstOff ) + 16 );
				} else {
					emitLoadScalar( ov, 0u );
					b.emitMem( ov.type == ValueType::Float ? VmOpcode::StoreF64 : VmOpcode::StoreI64, 0u, kZeroReg,
							   static_cast<int64_t>( dstOff ) );
				}
			}
			b.emitHalt();
			trackNodePcs( beforeOut );
		}

		auto progOpt = b.finish( 0u, std::move( initialData ) );
		if ( !progOpt.has_value() ) {
			return VmProgram{};
		}
		outLayout.valid = true;
		return std::move( *progOpt );
	}

	// ========================================================================
	// Deterministic Native C++20 & Metal 3.1 MSL Emitters
	// ========================================================================

	[[nodiscard]] std::string emitNative( const GraphAst& ast, const SsaProgram& ssa, bool gpu = false ) const {
		const std::string prefix = gpu ? "metal::" : "std::";
		auto typeOf = [gpu]( ValueType t ) noexcept -> std::string_view {
			return gpu ? metalTypeName( t ) : cppTypeName( t );
		};

		std::vector<std::string> rows;
		rows.reserve( 256u );
		rows.push_back( "// Generated by Engine/Graph/GraphCompiler.hpp from " + ast.name + ".json  " +
						ast.contentDigestSha256 );
		if ( gpu ) {
			rows.push_back( "#include <metal_stdlib>" );
			rows.push_back( "using namespace metal;" );
		} else {
			rows.push_back( "#pragma once" );
			rows.push_back( "#include <array>" );
			rows.push_back( "#include <cmath>" );
			rows.push_back( "#include <cstddef>" );
			rows.push_back( "#include <cstdint>" );
			rows.push_back( "#include <cstring>" );
			rows.push_back( "#include <simd/simd.h>" );
			rows.push_back( "#if defined(__ARM_NEON) && defined(__aarch64__)" );
			rows.push_back( "#include <arm_neon.h>" );
			rows.push_back( "#endif" );
			rows.push_back( "#include \"Engine/Core/Effect.hpp\"" );
			rows.push_back( "#include \"Engine/Graph/Program.hpp\"" );
			rows.push_back( "#include \"Engine/Graph/Spring.hpp\"" );
			if ( !ast.states.empty() )
				rows.push_back( "#include \"Engine/Graph/Blend.hpp\"" );
			if ( !ssa.events.empty() )
				rows.push_back( "#include \"Engine/Core/EventBus.hpp\"" );
			if ( ast.hasGameplayExecNodes ) {
				rows.push_back( "#include <string_view>" );
				rows.push_back( "#include \"Engine/Graph/GraphCompiler.h\"" );
			}
		}

		std::string nsOpen;
		for ( const auto& part : ast.namespaceParts )
			nsOpen += "namespace " + part + " { ";
		rows.push_back( nsOpen + "namespace " + ast.name + " {" );

		if ( !gpu ) {
			std::string key;
			for ( size_t i = 0u; i < 16u; ++i ) {
				if ( i > 0u )
					key += ", ";
				char hx[8];
				std::snprintf( hx, sizeof( hx ), "0x%02x", static_cast<unsigned int>( ast.uuid.bytes[i] ) );
				key += hx;
			}
			rows.push_back( "inline constexpr ::engine::core::Resource<::engine::graph::Program> resource{" );
			rows.push_back( "    ::engine::core::Uuid{{" + key + "}}," );
			rows.push_back( "    ::engine::graph::Program{\"" + ast.name + "\", \"" +
							std::string( graphDomainName( ast.domain ) ) + "\", " + std::to_string( ast.inputs.size() ) +
							", " + std::to_string( ast.nodes.size() ) + ", " + std::to_string( ast.outputs.size() ) +
							", " + std::to_string( ast.states.size() + ast.springs.size() ) + "}};" );
			char shBuf[32];
			std::snprintf( shBuf, sizeof( shBuf ), "0x%016llxULL",
						   static_cast<unsigned long long>( ast.schemaHash ) );
			rows.push_back( std::string( "inline constexpr uint64_t schemaHash = " ) + shBuf + ";" );
		}

		auto emitStruct = [&]( std::string_view sName, const std::vector<std::pair<std::string, ValueType>>& ports ) {
			rows.push_back( "struct " + std::string( sName ) + " {" );
			for ( const auto& [k, t] : ports )
				rows.push_back( "    " + std::string( typeOf( t ) ) + " " + k + ";" );
			rows.push_back( "};" );
		};

		emitStruct( "Inputs", ast.inputs );
		emitStruct( "Outputs", ast.outputTypes );
		if ( !gpu ) {
			std::vector<std::pair<std::string, ValueType>> traceFields;
			traceFields.reserve( ast.topologicalOrder.size() );
			for ( const auto& k : ast.topologicalOrder )
				traceFields.emplace_back( k, ast.allPortTypes.at( k ) );
			emitStruct( "Trace", traceFields );
		}

		// Stateful Blend + SpringBank State struct with snapshot migration ABI
		if ( ast.hasState() && !gpu ) {
			if ( !ast.states.empty() ) {
				std::string evs;
				for ( size_t i = 0u; i < ast.states.size(); ++i ) {
					if ( i > 0u )
						evs += ", ";
					evs += ast.states[i].id;
				}
				rows.push_back( "enum class Event : uint8_t { " + evs + " };" );
			}
			if ( !ast.springs.empty() ) {
				std::string spvs;
				for ( size_t i = 0u; i < ast.springs.size(); ++i ) {
					if ( i > 0u )
						spvs += ", ";
					spvs += ast.springs[i].id;
				}
				rows.push_back( "enum class SpringEvent : uint8_t { " + spvs + " };" );
			}
			rows.push_back( "struct State {" );
			if ( !ast.states.empty() ) {
				std::string hashes;
				for ( size_t i = 0u; i < ast.states.size(); ++i ) {
					if ( i > 0u )
						hashes += ", ";
					char hbuf[32];
					std::snprintf( hbuf, sizeof( hbuf ), "0x%016llxULL",
								   static_cast<unsigned long long>( fnv1a64( ast.states[i].id ) ) );
					hashes += hbuf;
				}
				rows.push_back( "    static constexpr std::array<uint64_t, " + std::to_string( ast.states.size() ) +
								"> kBlendHashes{{" + hashes + "}};" );
				rows.push_back( "    ::engine::graph::Blend<" + std::to_string( ast.states.size() ) + "> levels{{{" );
				for ( const auto& s : ast.states ) {
					rows.push_back( "        {" + compiler_detail::fmtF32( s.enterSec ) + ", " +
									compiler_detail::fmtF32( s.exitSec ) + ", " + ( s.initial ? "true" : "false" ) +
									"}," );
				}
				rows.push_back( "    }}};" );
			}
			if ( !ast.springs.empty() ) {
				std::string hashes;
				for ( size_t i = 0u; i < ast.springs.size(); ++i ) {
					if ( i > 0u )
						hashes += ", ";
					char hbuf[32];
					std::snprintf( hbuf, sizeof( hbuf ), "0x%016llxULL",
								   static_cast<unsigned long long>( fnv1a64( ast.springs[i].id ) ) );
					hashes += hbuf;
				}
				rows.push_back( "    static constexpr std::array<uint64_t, " + std::to_string( ast.springs.size() ) +
								"> kSpringHashes{{" + hashes + "}};" );
				rows.push_back( "    ::engine::graph::SpringBank<" + std::to_string( ast.springs.size() ) +
								"> springs{{{" );
				for ( const auto& s : ast.springs ) {
					rows.push_back( "        {" + compiler_detail::fmtF32( s.omega ) + ", " +
									compiler_detail::fmtF32( s.zeta ) + ", " + compiler_detail::fmtF32( s.initial ) +
									"}," );
				}
				rows.push_back( "    }}};" );
			}
			if ( !ast.states.empty() )
				rows.push_back( "    bool set(Event event, float weight) {return levels.set(uint8_t(event),weight);}" );
			if ( !ast.springs.empty() ) {
				rows.push_back(
					"    bool set(SpringEvent spring, float target) {return springs.set(uint8_t(spring),target);}" );
				rows.push_back(
					"    void impulse(SpringEvent spring, float deltaVel) {springs.impulse(uint8_t(spring),deltaVel);}" );
				rows.push_back( "    void snap(SpringEvent spring, float value) {springs.snap(uint8_t(spring),value);}" );
			}
			if ( !ast.states.empty() && !ast.springs.empty() ) {
				rows.push_back(
					"    bool advance(float dt) {const bool a=levels.advance(dt); const bool b=springs.advance(dt); return a||b;}" );
				rows.push_back( "    bool moving() const {return levels.moving()||springs.moving();}" );
			} else if ( !ast.states.empty() ) {
				rows.push_back( "    bool advance(float dt) {return levels.advance(dt);}" );
				rows.push_back( "    bool moving() const {return levels.moving();}" );
			} else {
				rows.push_back( "    bool advance(float dt) {return springs.advance(dt);}" );
				rows.push_back( "    bool moving() const {return springs.moving();}" );
			}

			rows.push_back( "    void exportSnapshot(::engine::graph::StateSnapshot& out) const noexcept {" );
			rows.push_back( "        out = ::engine::graph::StateSnapshot{};" );
			if ( !ast.states.empty() ) {
				rows.push_back( "        out.blendCount = " + std::to_string( ast.states.size() ) + "u;" );
				rows.push_back( "        size_t idx = 0;" );
				rows.push_back( "        size_t field = 0;" );
				rows.push_back( "        levels.visit([&](float v) {" );
				rows.push_back( "            auto& rec = out.blends[idx];" );
				rows.push_back( "            if (field == 0) { rec.idHash = kBlendHashes[idx]; rec.from = v; }" );
				rows.push_back( "            else if (field == 1) rec.target = v;" );
				rows.push_back( "            else if (field == 2) rec.value = v;" );
				rows.push_back( "            else if (field == 3) rec.elapsed = v;" );
				rows.push_back( "            else { rec.duration = v; ++idx; }" );
				rows.push_back( "            field = (field + 1u) % 5u;" );
				rows.push_back( "        });" );
			}
			if ( !ast.springs.empty() )
				rows.push_back( "        springs.exportSnapshot(kSpringHashes, out);" );
			rows.push_back( "    }" );

			rows.push_back( "    size_t importSnapshot(const ::engine::graph::StateSnapshot& in) noexcept {" );
			rows.push_back( "        if (!in.valid()) return 0;" );
			rows.push_back( "        size_t migrated = 0;" );
			if ( !ast.states.empty() ) {
				rows.push_back( "        for (size_t i = 0; i < " + std::to_string( ast.states.size() ) + "u; ++i) {" );
				rows.push_back( "            for (uint32_t j = 0; j < in.blendCount; ++j) {" );
				rows.push_back( "                if (in.blends[j].idHash == kBlendHashes[i]) {" );
				rows.push_back( "                    const auto& rec = in.blends[j];" );
				rows.push_back(
					"                    if (std::isfinite(rec.from) && rec.from >= 0.0f && rec.from <= 1.0f &&" );
				rows.push_back(
					"                        std::isfinite(rec.target) && rec.target >= 0.0f && rec.target <= 1.0f &&" );
				rows.push_back(
					"                        std::isfinite(rec.value) && rec.value >= 0.0f && rec.value <= 1.0f &&" );
				rows.push_back( "                        std::isfinite(rec.elapsed) && rec.elapsed >= 0.0f &&" );
				rows.push_back( "                        std::isfinite(rec.duration) && rec.duration >= 0.0f) {" );
				rows.push_back(
					"                        levels.restore(i, rec.from, rec.target, rec.value, rec.elapsed, rec.duration);" );
				rows.push_back( "                        ++migrated;" );
				rows.push_back( "                    }" );
				rows.push_back( "                    break;" );
				rows.push_back( "                }" );
				rows.push_back( "            }" );
				rows.push_back( "        }" );
			}
			if ( !ast.springs.empty() )
				rows.push_back( "        migrated += springs.importSnapshot(kSpringHashes, in);" );
			rows.push_back( "        return migrated;" );
			rows.push_back( "    }" );
			rows.push_back( "};" );
		}

		if ( ast.hasGameplayExecNodes && !gpu ) {
			const uint32_t stateCount = ( ssa.gameplayStateCount > 0u ) ? ssa.gameplayStateCount : 1u;
			rows.push_back( "struct GameplayState {" );
			rows.push_back( "    static constexpr size_t kNodeStateCount = " + std::to_string( stateCount ) + "u;" );
			rows.push_back( "    std::array<::engine::graph::GameplayNodeState, kNodeStateCount> nodes{};" );
			rows.push_back( "    GameplayState() noexcept { reset(); }" );
			rows.push_back( "    void reset() noexcept {" );
			rows.push_back( "        nodes.fill(::engine::graph::GameplayNodeState{});" );
			for ( const auto& n : ssa.nodes ) {
				if ( !n.hasGameplayState )
					continue;
				if ( n.op == NodeOp::Gate && n.params.startOpen ) {
					rows.push_back( "        nodes[" + std::to_string( n.gameplayStateIndex ) +
									"u].gateOpen = true;" );
				} else if ( n.op == NodeOp::DoOnce && n.params.startClosed ) {
					rows.push_back( "        nodes[" + std::to_string( n.gameplayStateIndex ) +
									"u].doOnceFired = true;" );
				}
			}
			rows.push_back( "    }" );
			rows.push_back( "};" );
		}

		// Emit only required detail helpers
		std::vector<uint32_t> activeIds = ssa.evalOrder;
		if ( !gpu )
			activeIds.insert( activeIds.end(), ssa.traceOnlyOrder.begin(), ssa.traceOnlyOrder.end() );

		bool needCurve = false;
		bool needCurve3 = false;
		bool needCurve4 = false;
		bool needSplat3 = false;
		bool needSum3 = false;
		bool needNeonExp = false;
		bool needNeonLog = false;
		bool needNeonSin = false;
		bool needNeonCos = false;
		bool needNeonPow = false;

		for ( const uint32_t nid : activeIds ) {
			const IrNode& n = ssa.nodes[nid];
			if ( ( n.op == NodeOp::Smoothstep || n.op == NodeOp::SmoothstepConst ) && n.type == ValueType::Float )
				needCurve = true;
			if ( ( n.op == NodeOp::Smoothstep || n.op == NodeOp::SmoothstepConst ) && n.type == ValueType::Float3 )
				needCurve3 = true;
			if ( !gpu && n.type == ValueType::Float3 )
				needSplat3 = true;
		}
		if ( !gpu && !ast.hasGameplayExecNodes ) {
			for ( const uint32_t nid : ssa.evalOrder ) {
				const IrNode& n = ssa.nodes[nid];
				if ( n.op == NodeOp::Smoothstep || n.op == NodeOp::SmoothstepConst )
					needCurve4 = true;
				if ( cfg_.emitReverseAd && n.type == ValueType::Float3 ) {
					for ( const auto& a : n.args ) {
						if ( a.type == ValueType::Float )
							needSum3 = true;
					}
				}
				if ( cfg_.emitNeonBatch || cfg_.emitSoaBatch ) {
					if ( n.op == NodeOp::Exp )
						needNeonExp = true;
					else if ( n.op == NodeOp::Log )
						needNeonLog = true;
					else if ( n.op == NodeOp::Sin )
						needNeonSin = true;
					else if ( n.op == NodeOp::Cos )
						needNeonCos = true;
					else if ( n.op == NodeOp::Pow ) {
						needNeonPow = true;
						needNeonExp = true;
						needNeonLog = true;
					}
				}
			}
		}

		const bool anyNeonTrans = needNeonExp || needNeonLog || needNeonSin || needNeonCos || needNeonPow;
		const std::string noex = gpu ? "" : " noexcept";

		if ( needCurve || needCurve3 || needCurve4 || needSplat3 || needSum3 || anyNeonTrans ) {
			rows.push_back( "namespace detail {" );
			if ( needSplat3 )
				rows.push_back( "inline simd_float3 splat3(float s) noexcept { return simd_float3{s, s, s}; }" );
			if ( needSum3 )
				rows.push_back( "inline float sum3(simd_float3 v) noexcept { return v.x + v.y + v.z; }" );
			if ( needCurve ) {
				const std::string cfma = gpu ? "metal::fma" : "std::fmaf";
				rows.push_back( "inline float curve(float t)" + noex + " {" );
				rows.push_back( "    t = " + prefix + "fmin(1.0f, " + prefix + "fmax(0.0f, t));" );
				rows.push_back( "    return t * t * " + cfma + "(-2.0f, t, 3.0f);" );
				rows.push_back( "}" );
			}
			if ( needCurve3 ) {
				if ( gpu ) {
					rows.push_back( "inline float3 curve3(float3 t) {" );
					rows.push_back( "    t = metal::clamp(t, float3(0.0f), float3(1.0f));" );
					rows.push_back( "    return t * t * metal::fma(float3(-2.0f), t, float3(3.0f));" );
					rows.push_back( "}" );
				} else {
					rows.push_back( "inline simd_float3 curve3(simd_float3 t) noexcept {" );
					rows.push_back(
						"    t = simd_clamp(t, simd_float3{0.0f, 0.0f, 0.0f}, simd_float3{1.0f, 1.0f, 1.0f});" );
					rows.push_back(
						"    return t * t * simd::fma(simd_float3{-2.0f, -2.0f, -2.0f}, t, simd_float3{3.0f, 3.0f, 3.0f});" );
					rows.push_back( "}" );
				}
			}
			if ( needCurve4 && ( cfg_.emitNeonBatch || cfg_.emitSoaBatch ) ) {
				rows.push_back( "#if defined(__ARM_NEON) && defined(__aarch64__)" );
				rows.push_back( "inline float32x4_t curveNeon(float32x4_t t) noexcept {" );
				rows.push_back( "    t = vminnmq_f32(vmaxnmq_f32(t, vdupq_n_f32(0.0f)), vdupq_n_f32(1.0f));" );
				rows.push_back(
					"    return vmulq_f32(vmulq_f32(t, t), vfmaq_f32(vdupq_n_f32(3.0f), vdupq_n_f32(-2.0f), t));" );
				rows.push_back( "}" );
				rows.push_back( "#else" );
				rows.push_back( "inline simd_float4 curve4(simd_float4 t) noexcept {" );
				rows.push_back(
					"    t = simd_clamp(t, simd_float4{0.0f, 0.0f, 0.0f, 0.0f}, simd_float4{1.0f, 1.0f, 1.0f, 1.0f});" );
				rows.push_back(
					"    return t * t * simd::fma(simd_float4{-2.0f, -2.0f, -2.0f, -2.0f}, t, simd_float4{3.0f, 3.0f, 3.0f, 3.0f});" );
				rows.push_back( "}" );
				rows.push_back( "#endif" );
			}
			if ( anyNeonTrans ) {
				rows.push_back( "#if defined(__ARM_NEON) && defined(__aarch64__)" );
				if ( needNeonExp ) {
					rows.push_back( "inline float32x4_t neon_exp(float32x4_t x) noexcept {" );
					rows.push_back( "    const uint32x4_t under = vcltq_f32(x, vdupq_n_f32(-87.336544f));" );
					rows.push_back(
						"    const float32x4_t xc = vminnmq_f32(vmaxnmq_f32(x, vdupq_n_f32(-87.336544f)), vdupq_n_f32(88.37626266f));" );
					rows.push_back( "    const float32x4_t z = vmulq_f32(xc, vdupq_n_f32(1.44269504088896341f));" );
					rows.push_back( "    const float32x4_t nf = vrndnq_f32(z);" );
					rows.push_back( "    const int32x4_t ni = vcvtnq_s32_f32(z);" );
					rows.push_back( "    float32x4_t r = vfmsq_f32(xc, nf, vdupq_n_f32(0.693145751953125f));" );
					rows.push_back( "    r = vfmsq_f32(r, nf, vdupq_n_f32(1.428606765330187e-6f));" );
					rows.push_back( "    const float32x4_t r2 = vmulq_f32(r, r);" );
					rows.push_back( "    const float32x4_t r4 = vmulq_f32(r2, r2);" );
					rows.push_back( "    const float32x4_t p01 = vaddq_f32(vdupq_n_f32(1.0f), r);" );
					rows.push_back( "    const float32x4_t p23 = vfmaq_f32(vdupq_n_f32(0.5f), vdupq_n_f32(0.166666672f), r);" );
					rows.push_back(
						"    const float32x4_t p45 = vfmaq_f32(vdupq_n_f32(0.0416666679f), vdupq_n_f32(0.00833333377f), r);" );
					rows.push_back( "    const float32x4_t p03 = vfmaq_f32(p01, p23, r2);" );
					rows.push_back( "    const float32x4_t p46 = vfmaq_f32(p45, vdupq_n_f32(0.00138888892f), r2);" );
					rows.push_back( "    const float32x4_t poly = vfmaq_f32(p03, p46, r4);" );
					rows.push_back(
						"    const float32x4_t scale = vreinterpretq_f32_s32(vshlq_n_s32(vaddq_s32(ni, vdupq_n_s32(127)), 23));" );
					rows.push_back( "    return vbslq_f32(under, vdupq_n_f32(0.0f), vmulq_f32(poly, scale));" );
					rows.push_back( "}" );
				}
				if ( needNeonLog ) {
					rows.push_back( "inline float32x4_t neon_log(float32x4_t x) noexcept {" );
					rows.push_back( "    const int32x4_t xi = vreinterpretq_s32_f32(x);" );
					rows.push_back( "    const int32x4_t e = vsubq_s32(xi, vdupq_n_s32(0x3f3504f3));" );
					rows.push_back( "    const int32x4_t n = vshrq_n_s32(e, 23);" );
					rows.push_back(
						"    const int32x4_t mb = vaddq_s32(vandq_s32(e, vdupq_n_s32(0x007fffff)), vdupq_n_s32(0x3f3504f3));" );
					rows.push_back( "    const float32x4_t f = vsubq_f32(vreinterpretq_f32_s32(mb), vdupq_n_f32(1.0f));" );
					rows.push_back( "    const float32x4_t f2 = vmulq_f32(f, f);" );
					rows.push_back( "    const float32x4_t f4 = vmulq_f32(f2, f2);" );
					rows.push_back( "    const float32x4_t f8 = vmulq_f32(f4, f4);" );
					rows.push_back(
						"    const float32x4_t p01 = vfmaq_f32(vdupq_n_f32(3.3333331174e-1f), vdupq_n_f32(-2.4999993993e-1f), f);" );
					rows.push_back(
						"    const float32x4_t p23 = vfmaq_f32(vdupq_n_f32(2.0000714765e-1f), vdupq_n_f32(-1.6668057665e-1f), f);" );
					rows.push_back(
						"    const float32x4_t p45 = vfmaq_f32(vdupq_n_f32(1.4249322787e-1f), vdupq_n_f32(-1.2420140846e-1f), f);" );
					rows.push_back(
						"    const float32x4_t p67 = vfmaq_f32(vdupq_n_f32(1.1676998740e-1f), vdupq_n_f32(-1.1514610310e-1f), f);" );
					rows.push_back( "    const float32x4_t p03 = vfmaq_f32(p01, p23, f2);" );
					rows.push_back( "    const float32x4_t p47 = vfmaq_f32(p45, p67, f2);" );
					rows.push_back(
						"    const float32x4_t p = vfmaq_f32(vfmaq_f32(p03, p47, f4), vdupq_n_f32(7.0376836292e-2f), f8);" );
					rows.push_back(
						"    const float32x4_t y = vfmaq_f32(vfmaq_f32(f, vdupq_n_f32(-0.5f), f2), vmulq_f32(f, f2), p);" );
					rows.push_back( "    const float32x4_t nf = vcvtq_f32_s32(n);" );
					rows.push_back(
						"    return vfmaq_f32(vfmaq_f32(y, nf, vdupq_n_f32(1.428606765330187e-6f)), nf, vdupq_n_f32(0.693145751953125f));" );
					rows.push_back( "}" );
				}
				if ( needNeonSin || needNeonCos ) {
					rows.push_back( "inline float32x4_t neonTrig(float32x4_t x, int32_t quadOffset) noexcept {" );
					rows.push_back( "    const float32x4_t z = vmulq_f32(x, vdupq_n_f32(0.636619772367581343f));" );
					rows.push_back( "    const float32x4_t q = vrndnq_f32(z);" );
					rows.push_back( "    const int32x4_t qi = vaddq_s32(vcvtnq_s32_f32(z), vdupq_n_s32(quadOffset));" );
					rows.push_back( "    float32x4_t r = vfmsq_f32(x, q, vdupq_n_f32(1.57080078125f));" );
					rows.push_back( "    r = vfmsq_f32(r, q, vdupq_n_f32(-4.410743713378906e-6f));" );
					rows.push_back( "    r = vfmsq_f32(r, q, vdupq_n_f32(-4.371138828673793e-8f));" );
					rows.push_back( "    const float32x4_t r2 = vmulq_f32(r, r);" );
					rows.push_back(
						"    float32x4_t sp = vfmaq_f32(vdupq_n_f32(8.33216087e-3f), vdupq_n_f32(-1.95152959e-4f), r2);" );
					rows.push_back( "    sp = vfmaq_f32(vdupq_n_f32(-1.66666546e-1f), sp, r2);" );
					rows.push_back( "    const float32x4_t sinR = vfmaq_f32(r, vmulq_f32(r, r2), sp);" );
					rows.push_back(
						"    float32x4_t cp = vfmaq_f32(vdupq_n_f32(-1.38873163e-3f), vdupq_n_f32(2.44331571e-5f), r2);" );
					rows.push_back( "    cp = vfmaq_f32(vdupq_n_f32(4.16666457e-2f), cp, r2);" );
					rows.push_back( "    cp = vfmaq_f32(vdupq_n_f32(-0.5f), cp, r2);" );
					rows.push_back( "    const float32x4_t cosR = vfmaq_f32(vdupq_n_f32(1.0f), cp, r2);" );
					rows.push_back( "    const uint32x4_t qu = vreinterpretq_u32_s32(qi);" );
					rows.push_back( "    const uint32x4_t useCos = vtstq_u32(qu, vdupq_n_u32(1u));" );
					rows.push_back( "    const uint32x4_t signFlip = vshlq_n_u32(vandq_u32(qu, vdupq_n_u32(2u)), 30);" );
					rows.push_back( "    const float32x4_t val = vbslq_f32(useCos, cosR, sinR);" );
					rows.push_back( "    return vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(val), signFlip));" );
					rows.push_back( "}" );
					if ( needNeonSin )
						rows.push_back( "inline float32x4_t neon_sin(float32x4_t x) noexcept { return neonTrig(x, 0); }" );
					if ( needNeonCos )
						rows.push_back( "inline float32x4_t neon_cos(float32x4_t x) noexcept { return neonTrig(x, 1); }" );
				}
				if ( needNeonPow ) {
					rows.push_back( "inline float32x4_t neonPow(float32x4_t x, float32x4_t y) noexcept {" );
					rows.push_back( "    const uint32x4_t xZero = vcleq_f32(x, vdupq_n_f32(0.0f));" );
					rows.push_back( "    const uint32x4_t yZero = vceqq_f32(y, vdupq_n_f32(0.0f));" );
					rows.push_back( "    const float32x4_t safeX = vmaxnmq_f32(x, vdupq_n_f32(1.17549435e-38f));" );
					rows.push_back( "    float32x4_t res = neon_exp(vmulq_f32(y, neon_log(safeX)));" );
					rows.push_back( "    res = vbslq_f32(xZero, vdupq_n_f32(0.0f), res);" );
					rows.push_back( "    return vbslq_f32(yZero, vdupq_n_f32(1.0f), res);" );
					rows.push_back( "}" );
				}
				rows.push_back( "#endif" );
			}
			rows.push_back( "}" );
		}

		const std::string extra = ast.hasState() ? ", const State& state" : "";
		const std::string names = ast.hasState() ? ", state" : "";
		const std::string gpParam =
			( !gpu && ast.hasGameplayExecNodes )
				? ", GameplayState& gpState, const ::engine::graph::GameplayHostBridge& host"
				: "";
		const std::string gpArgs = ( !gpu && ast.hasGameplayExecNodes ) ? ", gpState, host" : "";
		if ( gpu ) {
			rows.push_back( "inline Outputs evaluate(Inputs source) {" );
		} else {
			rows.push_back( "template<bool Inspect> inline Outputs compute(const Inputs& source" + extra + gpParam +
							", Trace* trace) noexcept {" );
			rows.push_back( "    (void)trace;" );
		}
		rows.push_back( "    (void)source;" );
		if ( !gpu && ast.hasGameplayExecNodes ) {
			rows.push_back( "    (void)gpState;" );
			rows.push_back( "    (void)host;" );
		}

		std::set<int32_t> traceStates;
		std::set<int32_t> traceSprings;
		if ( ast.hasState() && !gpu ) {
			rows.push_back( "    (void)state;" );
			const EvalPortUsage evalUsed = collectEvalPorts( ssa );
			for ( const int32_t idx : evalUsed.states ) {
				rows.push_back( "    const float st_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const int32_t idx : evalUsed.springs ) {
				rows.push_back( "    const float sp_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const uint32_t nid : ssa.traceOnlyOrder ) {
				for ( const auto& a : ssa.nodes[nid].args ) {
					if ( a.kind == IrValKind::Port ) {
						if ( a.portKind == IrPortKind::State && !evalUsed.states.contains( a.portIndex ) )
							traceStates.insert( a.portIndex );
						else if ( a.portKind == IrPortKind::Spring && !evalUsed.springs.contains( a.portIndex ) )
							traceSprings.insert( a.portIndex );
					}
				}
			}
			for ( const auto& [_, v] : ssa.origin.wireOrder ) {
				if ( v.kind == IrValKind::Port ) {
					if ( v.portKind == IrPortKind::State && !evalUsed.states.contains( v.portIndex ) )
						traceStates.insert( v.portIndex );
					else if ( v.portKind == IrPortKind::Spring && !evalUsed.springs.contains( v.portIndex ) )
						traceSprings.insert( v.portIndex );
				}
			}
		}

		const bool hoist = ( !gpu ) && ast.hasState();
		auto emitNodeDecl = [&]( uint32_t nid, std::string_view baseIndent ) {
			const IrNode& node = ssa.nodes[nid];
			const std::string ind( baseIndent );
			const bool hasGuard =
				( !gpu && ast.hasGameplayExecNodes && nid < ssa.branchGuards.size() && ssa.branchGuards[nid].hasGuard );
			if ( !hasGuard && !isGameplayNodeOp( node.op ) ) {
				rows.push_back( ind + "const " + std::string( typeOf( node.type ) ) + " v_" + node.name + " = " +
								emitExpr( ssa, node, gpu, hoist ) + ";" );
				return;
			}
			rows.push_back( ind + std::string( typeOf( node.type ) ) + " v_" + node.name + "{};" );
			if ( hasGuard ) {
				rows.push_back( ind + "if (" + emitGameplayGuardExpr( ssa, nid, hoist ) + ") {" );
			} else {
				rows.push_back( ind + "{" );
			}
			const std::string innerInd = ind + "    ";
			if ( isGameplayNodeOp( node.op ) ) {
				emitGameplayNodeBody( ssa, node, hoist, rows, innerInd );
			} else {
				rows.push_back( innerInd + "v_" + node.name + " = " + emitExpr( ssa, node, gpu, hoist ) + ";" );
			}
			rows.push_back( ind + "}" );
		};

		for ( const uint32_t nid : ssa.evalOrder )
			emitNodeDecl( nid, "    " );

		if ( !gpu ) {
			rows.push_back( "    if constexpr (Inspect) {" );
			for ( const int32_t idx : traceStates ) {
				rows.push_back( "        const float st_" + std::to_string( idx ) + " = state.levels.weight<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const int32_t idx : traceSprings ) {
				rows.push_back( "        const float sp_" + std::to_string( idx ) + " = state.springs.value<" +
								std::to_string( idx ) + ">();" );
			}
			for ( const uint32_t nid : ssa.traceOnlyOrder )
				emitNodeDecl( nid, "        " );
			for ( const auto& [wireName, wireVal] : ssa.origin.wireOrder ) {
				rows.push_back( "        trace->" + wireName + " = " + emitVal( ssa, wireVal, false, hoist ) + ";" );
			}
			rows.push_back( "    }" );
		}

		std::string outExprs;
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			if ( i > 0u )
				outExprs += ", ";
			outExprs += emitVal( ssa, ssa.outputs[i].second, gpu, hoist );
		}
		rows.push_back( "    return Outputs{" + outExprs + "};" );
		rows.push_back( "}" );

		if ( !gpu ) {
			rows.push_back( "inline Outputs evaluate(const Inputs& source" + extra + gpParam + ") noexcept {" );
			rows.push_back( "    return compute<false>(source" + names + gpArgs + ", nullptr);" );
			rows.push_back( "}" );
			rows.push_back( "inline Outputs inspect(const Inputs& source" + extra + gpParam + ", Trace& trace) noexcept {" );
			rows.push_back( "    return compute<true>(source" + names + gpArgs + ", &trace);" );
			rows.push_back( "}" );

			if ( !ast.hasGameplayExecNodes ) {
				const std::string cap = ast.hasState() ? "source, state" : "source";
				rows.push_back( "template<class Error = ::engine::fx::Unit, class Services = ::engine::fx::Unit>" );
				rows.push_back( "inline auto asEffect(Inputs source" + extra + ") {" );
				rows.push_back( "    return ::engine::fx::defer<Outputs, Error, Services>([" + cap + "](const Services&) {" );
				rows.push_back( "        return ::engine::fx::Result<Outputs, Error>::success(evaluate(source" + names +
								"));" );
				rows.push_back( "    });" );
				rows.push_back( "}" );

				if ( cfg_.emitNeonBatch ) {
					if ( ast.hasState() ) {
						emitBatch( ast, ssa, rows, "ref" );
						emitBatch( ast, ssa, rows, "ptr" );
					} else {
						emitBatch( ast, ssa, rows, {} );
					}
				}
				if ( cfg_.emitSoaBatch ) {
					emitSoaStructs( ast, rows );
					if ( ast.hasState() ) {
						emitBatchSoa( ast, ssa, rows, "ref" );
						emitBatchSoa( ast, ssa, rows, "ptr" );
					} else {
						emitBatchSoa( ast, ssa, rows, {} );
					}
				}
				if ( cfg_.emitForwardAd )
					emitDual( ast, ssa, rows );
				if ( cfg_.emitReverseAd )
					emitReverseAd( ast, ssa, rows );
				if ( !ssa.events.empty() )
					emitEventEmitters( ast, ssa, rows );
			}
		}

		rows.push_back( std::string( ast.namespaceParts.size() + 1u, '}' ) );
		std::string result;
		size_t totalBytes = 0u;
		for ( const auto& r : rows )
			totalBytes += r.size() + 1u;
		result.reserve( totalBytes );
		for ( const auto& r : rows ) {
			result += r;
			result.push_back( '\n' );
		}
		return result;
	}

	// --- Hot-Reload Dylib Wrapper C ABI Emitter ---
	[[nodiscard]] std::string emitDylibWrapper( const GraphAst& ast, const SsaProgram& ssa ) const {
		const std::string ns = "::" + ast.namespacePrefix() + "::" + ast.name;
		const std::string stateSize = ast.hasState() ? ( "sizeof(" + ns + "::State)" ) : "0";
		const std::string stateCast =
			ast.hasState() ? ( "const auto* st = static_cast<const " + ns + "::State*>(state);" ) : "(void)state;";
		const std::string evalCall = ast.hasState() ? ( ns + "::evaluate(*in, *st)" ) : ( ns + "::evaluate(*in)" );
		const std::string batchCall = ast.hasState() ? ( ns + "::evaluateBatch(in, *st, out, count)" )
													 : ( ns + "::evaluateBatch(in, out, count)" );

		std::string header = emitNative( ast, ssa, false );
		// Strip `#pragma once` line for single-TU compilation
		std::ostringstream filteredHeader;
		size_t pos = 0u;
		while ( pos < header.size() ) {
			const size_t nl = header.find( '\n', pos );
			const std::string_view line = ( nl == std::string::npos )
											  ? std::string_view( header ).substr( pos )
											  : std::string_view( header ).substr( pos, nl - pos );
			if ( line != "#pragma once" )
				filteredHeader << line << '\n';
			if ( nl == std::string::npos )
				break;
			pos = nl + 1u;
		}

		std::ostringstream oss;
		oss << "// Auto-generated hot-reload dylib wrapper for " << ast.name << "\n";
		oss << filteredHeader.str() << "\n";
		oss << "extern \"C\" {\n";
		char magicHex[24];
		std::snprintf( magicHex, sizeof( magicHex ), "0x%08xu", kCompilerDylibAbiMagic );
		oss << "__attribute__((visibility(\"default\"))) uint32_t orra_graph_abi_magic(void) {\n"
			<< "    return " << magicHex << ";\n}\n";
		oss << "__attribute__((visibility(\"default\"))) uint32_t orra_graph_abi_version(void) {\n"
			<< "    return " << kCompilerDylibAbiVersion << "u;\n}\n";
		oss << "__attribute__((visibility(\"default\"))) const uint8_t* orra_graph_uuid(void) {\n"
			<< "    return " << ns << "::resource.uuid.bytes.data();\n}\n";
		oss << "__attribute__((visibility(\"default\"))) uint64_t orra_graph_schema_hash(void) {\n"
			<< "    return " << ns << "::schemaHash;\n}\n";
		oss << "__attribute__((visibility(\"default\"))) void orra_graph_sizes(size_t* inBytes, size_t* outBytes, size_t* stateBytes) {\n"
			<< "    if (inBytes) *inBytes = sizeof(" << ns << "::Inputs);\n"
			<< "    if (outBytes) *outBytes = sizeof(" << ns << "::Outputs);\n"
			<< "    if (stateBytes) *stateBytes = " << stateSize << ";\n}\n";
		oss << "__attribute__((visibility(\"default\"))) void orra_graph_eval(const void* inputs, const void* state, void* outputs) {\n"
			<< "    " << stateCast << "\n"
			<< "    const auto* in = static_cast<const " << ns << "::Inputs*>(inputs);\n"
			<< "    auto* out = static_cast<" << ns << "::Outputs*>(outputs);\n"
			<< "    *out = " << evalCall << ";\n}\n";
		oss << "__attribute__((visibility(\"default\"))) void orra_graph_eval_batch(const void* inputs, const void* state, void* outputs, size_t count) {\n"
			<< "    " << stateCast << "\n"
			<< "    const auto* in = static_cast<const " << ns << "::Inputs*>(inputs);\n"
			<< "    auto* out = static_cast<" << ns << "::Outputs*>(outputs);\n"
			<< "    " << batchCall << ";\n}\n";
		oss << "__attribute__((visibility(\"default\"))) bool orra_graph_export_state(const void* state, void* outSnapshot) {\n";
		if ( ast.hasState() ) {
			oss << "    if (!state || !outSnapshot) return false;\n"
				<< "    static_cast<const " << ns
				<< "::State*>(state)->exportSnapshot(*static_cast<::engine::graph::StateSnapshot*>(outSnapshot));\n"
				<< "    return true;\n";
		} else {
			oss << "    (void)state; (void)outSnapshot; return false;\n";
		}
		oss << "}\n";
		oss << "__attribute__((visibility(\"default\"))) bool orra_graph_import_state(void* state, const void* snapshot) {\n";
		if ( ast.hasState() ) {
			oss << "    if (!state || !snapshot) return false;\n"
				<< "    auto* dst = static_cast<" << ns << "::State*>(state);\n"
				<< "    *dst = " << ns << "::State{};\n"
				<< "    (void)dst->importSnapshot(*static_cast<const ::engine::graph::StateSnapshot*>(snapshot));\n"
				<< "    return true;\n";
		} else {
			oss << "    (void)state; (void)snapshot; return false;\n";
		}
		oss << "}\n}\n";
		return oss.str();
	}

	// --- Native Preview Driver Emitter (Replaces preview.py::runner) ---
	[[nodiscard]] std::string emitPreviewDriver( const GraphAst& ast, const SsaProgram& ssa ) const {
		std::vector<std::string> rows;
		rows.push_back( "#include \"Draft.hpp\"" );
		rows.push_back( "#include <iostream>" );
		rows.push_back( "#include <iomanip>" );

		bool hasFloatSin = false;
		bool hasFloatCos = false;
		for ( const auto& n : ssa.nodes ) {
			if ( n.type == ValueType::Float ) {
				if ( n.op == NodeOp::Sin )
					hasFloatSin = true;
				if ( n.op == NodeOp::Cos )
					hasFloatCos = true;
			}
		}
		if ( hasFloatSin && hasFloatCos ) {
			rows.push_back( "extern \"C\" float sineAlone(float) __asm__(\"_sinf\");" );
			rows.push_back( "extern \"C\" float cosineAlone(float) __asm__(\"_cosf\");" );
			rows.push_back( "extern \"C\" __float2 __sincosf_stret(float angle) {" );
			rows.push_back( "    return {sineAlone(angle), cosineAlone(angle)};" );
			rows.push_back( "}" );
		}

		rows.push_back( "int main() {" );
		rows.push_back( "    std::ios::sync_with_stdio(false);" );
		rows.push_back( "    std::cin.tie(nullptr);" );
		rows.push_back( "    using namespace " + ast.namespacePrefix() + "::" + ast.name + ";" );
		rows.push_back( "    std::cout << std::setprecision(9);" );
		const std::string stateArg = ast.hasState() ? ", state" : "";
		if ( ast.hasState() )
			rows.push_back( "    State state;" );
		rows.push_back( "    for (int sample = 0; sample < " + std::to_string( cfg_.previewSampleCount ) +
						"; ++sample) {" );
		rows.push_back( "        Inputs in{};" );
		for ( const auto& [k, t] : ast.inputs ) {
			if ( t == ValueType::Float3 )
				rows.push_back( "        { float x, y, z; if (!(std::cin >> x >> y >> z)) return 1; in." + k +
								" = {x, y, z}; }" );
			else
				rows.push_back( "        if (!(std::cin >> in." + k + ")) return 1;" );
		}
		if ( ast.hasState() ) {
			const float dt =
				1.0f / static_cast<float>( cfg_.stateSubstepsPerSample * cfg_.previewSampleHz );
			rows.push_back( "        if (sample && state.moving()) {" );
			for ( uint32_t s = 0u; s < cfg_.stateSubstepsPerSample; ++s )
				rows.push_back( "            state.advance(" + compiler_detail::fmtF32( dt ) + ");" );
			rows.push_back( "        }" );
			for ( const auto& st : ast.states )
				rows.push_back( "        { float v; if (!(std::cin >> v)) return 1; state.set(Event::" + st.id +
								", v); }" );
			for ( const auto& sp : ast.springs )
				rows.push_back( "        { float v; if (!(std::cin >> v)) return 1; state.set(SpringEvent::" + sp.id +
								", v); }" );
		}
		rows.push_back( "        Trace trace{};" );
		rows.push_back( "        auto out = inspect(in" + stateArg + ", trace);" );
		rows.push_back( "        auto live = evaluate(in" + stateArg + ");" );
		for ( const auto& [ok, ot] : ast.outputTypes ) {
			if ( ot == ValueType::Float3 ) {
				for ( const char c : std::string_view( "xyz" ) ) {
					const std::string nm = ok + "." + c;
					rows.push_back( "        if (!(out." + nm + " == live." + nm + " || (std::isnan(double(out." + nm +
									")) && std::isnan(double(live." + nm + "))))) return 2;" );
				}
			} else {
				rows.push_back( "        if (!(out." + ok + " == live." + ok + " || (std::isnan(double(out." + ok +
								")) && std::isnan(double(live." + ok + "))))) return 2;" );
			}
		}

		auto printCol = [&]( ValueType t, const std::string& expr ) {
			if ( t == ValueType::Float3 ) {
				for ( const char c : std::string_view( "xyz" ) )
					rows.push_back( "        std::cout << " + expr + "." + c + " << ' ';" );
			} else {
				rows.push_back( "        std::cout << " + expr + " << ' ';" );
			}
		};
		for ( const auto& [k, t] : ast.inputs )
			printCol( t, "in." + k );
		for ( size_t i = 0u; i < ast.states.size(); ++i )
			printCol( ValueType::Float, "state.levels.weight(" + std::to_string( i ) + ")" );
		for ( size_t i = 0u; i < ast.springs.size(); ++i )
			printCol( ValueType::Float, "state.springs.value(" + std::to_string( i ) + ")" );
		for ( const auto& k : ast.topologicalOrder )
			printCol( ast.allPortTypes.at( k ), "trace." + k );
		for ( const auto& [k, t] : ast.outputTypes )
			printCol( t, "out." + k );
		rows.push_back( "        std::cout << '\\n';" );
		rows.push_back( "    }" );
		rows.push_back( "    return 0;" );
		rows.push_back( "}" );

		std::string out;
		for ( const auto& r : rows ) {
			out += r;
			out.push_back( '\n' );
		}
		return out;
	}
};

} // namespace engine::graph
