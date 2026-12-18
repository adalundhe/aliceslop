#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_HPP_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_HPP_INCLUDED

// Pure C++20 header-only implementation of OrraMetal's engine-generic
// CaptureProofVerifier, ReplayDeterminismAuditor, and VisualRegressionMetrics.
//
// Uses Engine/Persistence/Frontier/Sha256.hpp (ARM64 SHA-2 hardware accelerated),
// Engine/Core/CoreFile.hpp (ARM64 PMULL+CRC32 hardware accelerated IEEE-802.3 CRC32),
// and Engine/Core/Config.hpp (strict RFC 8259 JSON parser).
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with
// -std=c++20 -Wall -Wextra -Werror.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Diagnostics/CaptureProofAndVisualRegression.h"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace engine::diagnostics {

namespace detail {

[[nodiscard]] inline Sha256HexDigest computeSha256( std::span<const uint8_t> bytes ) noexcept {
	Sha256HexDigest out{};
	out.bytes = engine::persistence::frontier::Sha256::hash( bytes );
	return out;
}

[[nodiscard]] inline uint32_t computeCrc32( std::span<const uint8_t> bytes ) noexcept {
	return engine::core::fastCrc32Update( 0u, bytes.data(), bytes.size() );
}

[[nodiscard]] inline uint32_t computeAdler32( std::span<const uint8_t> bytes ) noexcept {
	constexpr uint32_t kModAdler = 65521u;
	uint32_t a = 1u;
	uint32_t b = 0u;
	size_t idx = 0u;
	while ( idx < bytes.size() ) {
		const size_t chunk = std::min<size_t>( bytes.size() - idx, 5552u );
		for ( size_t k = 0u; k < chunk; ++k ) {
			a += bytes[idx + k];
			b += a;
		}
		a %= kModAdler;
		b %= kModAdler;
		idx += chunk;
	}
	return ( b << 16u ) | a;
}

[[nodiscard]] inline uint32_t readBe32( const uint8_t* p ) noexcept {
	return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
		   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
}

[[nodiscard]] inline uint64_t readBe64( const uint8_t* p ) noexcept {
	return ( static_cast<uint64_t>( readBe32( p ) ) << 32u ) | static_cast<uint64_t>( readBe32( p + 4u ) );
}

inline void appendBe32( std::vector<uint8_t>& dst, uint32_t v ) {
	dst.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
	dst.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	dst.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	dst.push_back( static_cast<uint8_t>( v & 0xFFu ) );
}

[[nodiscard]] inline uint16_t readLe16( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( static_cast<uint16_t>( p[0] ) | ( static_cast<uint16_t>( p[1] ) << 8u ) );
}

[[nodiscard]] inline uint32_t readLe32( const uint8_t* p ) noexcept {
	return static_cast<uint32_t>( p[0] ) | ( static_cast<uint32_t>( p[1] ) << 8u ) |
		   ( static_cast<uint32_t>( p[2] ) << 16u ) | ( static_cast<uint32_t>( p[3] ) << 24u );
}

[[nodiscard]] inline int32_t readLeI32( const uint8_t* p ) noexcept {
	const uint32_t raw = readLe32( p );
	int32_t v = 0;
	std::memcpy( &v, &raw, sizeof( v ) );
	return v;
}

[[nodiscard]] inline uint64_t readLe64( const uint8_t* p ) noexcept {
	return static_cast<uint64_t>( readLe32( p ) ) | ( static_cast<uint64_t>( readLe32( p + 4u ) ) << 32u );
}

inline void writeLe16( uint8_t* dst, uint16_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
}

inline void writeLe32( uint8_t* dst, uint32_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	dst[2] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	dst[3] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
}

inline void writeLeI32( uint8_t* dst, int32_t v ) noexcept {
	uint32_t raw = 0u;
	std::memcpy( &raw, &v, sizeof( raw ) );
	writeLe32( dst, raw );
}

inline void writeLe64( uint8_t* dst, uint64_t v ) noexcept {
	writeLe32( dst, static_cast<uint32_t>( v & 0xFFFFFFFFull ) );
	writeLe32( dst + 4u, static_cast<uint32_t>( v >> 32u ) );
}

struct FileStatStamp {
	uint64_t dev = 0u;
	uint64_t ino = 0u;
	uint64_t size = 0u;
	int64_t mtimeSec = 0;
	int64_t mtimeNsec = 0;
	int64_t ctimeSec = 0;
	int64_t ctimeNsec = 0;

	[[nodiscard]] bool operator==( const FileStatStamp& ) const noexcept = default;
};

[[nodiscard]] inline FileStatStamp extractStamp( const struct stat& st ) noexcept {
	FileStatStamp s{};
	s.dev = static_cast<uint64_t>( st.st_dev );
	s.ino = static_cast<uint64_t>( st.st_ino );
	s.size = static_cast<uint64_t>( st.st_size );
#if defined( __APPLE__ )
	s.mtimeSec = static_cast<int64_t>( st.st_mtimespec.tv_sec );
	s.mtimeNsec = static_cast<int64_t>( st.st_mtimespec.tv_nsec );
	s.ctimeSec = static_cast<int64_t>( st.st_ctimespec.tv_sec );
	s.ctimeNsec = static_cast<int64_t>( st.st_ctimespec.tv_nsec );
#else
	s.mtimeSec = static_cast<int64_t>( st.st_mtim.tv_sec );
	s.mtimeNsec = static_cast<int64_t>( st.st_mtim.tv_nsec );
	s.ctimeSec = static_cast<int64_t>( st.st_ctim.tv_sec );
	s.ctimeNsec = static_cast<int64_t>( st.st_ctim.tv_nsec );
#endif
	return s;
}

[[nodiscard]] inline DiagnosticResult<std::vector<uint8_t>>
readRegularFileChecked( const std::filesystem::path& path, size_t maxBytes,
						std::vector<std::pair<std::filesystem::path, FileStatStamp>>* seenStamps = nullptr ) {
	struct stat before{};
	if ( ::lstat( path.c_str(), &before ) != 0 ) {
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
											  std::string( "lstat failed: " ) + std::strerror( errno ) );
	}
	if ( !S_ISREG( before.st_mode ) ) {
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
											  "path is not a regular file (symlinks and special files rejected)" );
	}
	if ( before.st_size <= 0 || static_cast<size_t>( before.st_size ) > maxBytes ) {
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
											  "file is empty or exceeds maximum allowed size" );
	}
	const int fd = ::open( path.c_str(), O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC );
	if ( fd < 0 ) {
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
											  std::string( "open failed: " ) + std::strerror( errno ) );
	}
	struct stat opened{};
	if ( ::fstat( fd, &opened ) != 0 ) {
		const int err = errno;
		::close( fd );
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
											  std::string( "fstat failed: " ) + std::strerror( err ) );
	}
	const FileStatStamp beforeStamp = extractStamp( before );
	const FileStatStamp openedStamp = extractStamp( opened );
	if ( !( beforeStamp == openedStamp ) ) {
		::close( fd );
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::TamperedDuringVerification, path.string(),
											  "file metadata changed between lstat and open" );
	}

	const size_t total = static_cast<size_t>( before.st_size );
	std::vector<uint8_t> out( total );
	size_t readTotal = 0u;
	while ( readTotal < total ) {
		const ssize_t n = ::read( fd, out.data() + readTotal, total - readTotal );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			const int err = errno;
			::close( fd );
			return diagErr<std::vector<uint8_t>>( DiagnosticStatus::IoError, path.string(),
												  std::string( "read failed: " ) + std::strerror( err ) );
		}
		if ( n == 0 )
			break;
		readTotal += static_cast<size_t>( n );
	}
	::close( fd );
	if ( readTotal != total ) {
		return diagErr<std::vector<uint8_t>>( DiagnosticStatus::TruncatedTrackDetected, path.string(),
											  "incomplete read (file truncated during verification)" );
	}
	if ( seenStamps != nullptr )
		seenStamps->emplace_back( path, beforeStamp );
	return diagOk<std::vector<uint8_t>>( std::move( out ) );
}

inline void appendJsonEscaped( std::ostream& os, std::string_view text ) {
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

[[nodiscard]] inline double finiteJsonNumber( double v ) noexcept {
	return std::isfinite( v ) ? v : 0.0;
}

[[nodiscard]] inline std::string formatFrameFilename( uint32_t frameIndex ) {
	std::ostringstream oss;
	oss << std::setw( 4 ) << std::setfill( '0' ) << frameIndex << ".png";
	return oss.str();
}

[[nodiscard]] inline RectI resolveRoi( uint32_t width, uint32_t height, std::optional<RectI> roi ) noexcept {
	if ( !roi.has_value() )
		return RectI{ 0u, 0u, width, height };
	return *roi;
}

[[nodiscard]] inline bool validateRoi( uint32_t width, uint32_t height, const RectI& roi ) noexcept {
	if ( roi.empty() )
		return false;
	const uint64_t endX = static_cast<uint64_t>( roi.x ) + static_cast<uint64_t>( roi.width );
	const uint64_t endY = static_cast<uint64_t>( roi.y ) + static_cast<uint64_t>( roi.height );
	return endX <= static_cast<uint64_t>( width ) && endY <= static_cast<uint64_t>( height );
}

[[nodiscard]] inline double sampleBilinear( std::span<const double> plane, uint32_t width, uint32_t height,
											double x, double y ) noexcept {
	const double cx = std::clamp( x, 0.0, static_cast<double>( width - 1u ) );
	const double cy = std::clamp( y, 0.0, static_cast<double>( height - 1u ) );
	const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
	const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
	const uint32_t x1 = std::min( x0 + 1u, width - 1u );
	const uint32_t y1 = std::min( y0 + 1u, height - 1u );
	const double fx = cx - static_cast<double>( x0 );
	const double fy = cy - static_cast<double>( y0 );
	const double v00 = plane[static_cast<size_t>( y0 ) * width + x0];
	const double v10 = plane[static_cast<size_t>( y0 ) * width + x1];
	const double v01 = plane[static_cast<size_t>( y1 ) * width + x0];
	const double v11 = plane[static_cast<size_t>( y1 ) * width + x1];
	const double top = v00 + ( v10 - v00 ) * fx;
	const double bot = v01 + ( v11 - v01 ) * fx;
	return top + ( bot - top ) * fy;
}

} // namespace detail

// ============================================================================
// 1. CaptureProofVerifier
//    Cryptographic SHA-256 binding of build/asset/take/frame manifests,
//    MP4 3GPP FullBox description extraction, PNG structural/CRC32/SHA-256
//    validation, swapped-frame & truncated-track rejection, and A/B identity.
// ============================================================================

class CaptureProofVerifier {
	CaptureProofAndVisualRegressionConfig cfg_{};

	[[nodiscard]] DiagnosticResult<engine::core::ConfigValue>
	loadVerifiedJsonRecord( const std::filesystem::path& path, std::string_view expectedPinHex, size_t maxBytes,
							std::vector<std::pair<std::filesystem::path, detail::FileStatStamp>>& seenStamps ) const {
		if ( !Sha256HexDigest::isLowerHex64( expectedPinHex ) ) {
			return diagErr<engine::core::ConfigValue>( DiagnosticStatus::InvalidArgument, path.string(),
													   "expected lowercase 64-hex SHA-256 pin" );
		}
		auto rawRes = detail::readRegularFileChecked( path, maxBytes, &seenStamps );
		if ( !rawRes )
			return diagErr<engine::core::ConfigValue>( std::move( rawRes ).error() );
		const auto actualDigest = detail::computeSha256( rawRes.value() );
		if ( actualDigest.toHex() != expectedPinHex ) {
			return diagErr<engine::core::ConfigValue>(
				DiagnosticStatus::DigestMismatch, path.string(),
				"SHA-256 mismatch: expected " + std::string( expectedPinHex ) + ", got " + actualDigest.toHex() );
		}
		const std::string_view text( reinterpret_cast<const char*>( rawRes.value().data() ),
									 rawRes.value().size() );
		auto parsed = engine::core::parseConfigJson( text, path.string() );
		if ( !parsed ) {
			return diagErr<engine::core::ConfigValue>( DiagnosticStatus::ParseError, path.string(),
													   parsed.error().format() );
		}
		if ( !parsed.value().isObject() ) {
			return diagErr<engine::core::ConfigValue>( DiagnosticStatus::ParseError, path.string(),
													   "record root JSON value must be an object" );
		}
		const engine::core::ConfigValue* verVal = parsed.value().asObject().find( "version" );
		if ( verVal == nullptr || !verVal->isInt() ) {
			return diagErr<engine::core::ConfigValue>( DiagnosticStatus::ParseError, path.string(),
													   "record missing integer 'version' field" );
		}
		return diagOk<engine::core::ConfigValue>( std::move( parsed ).value() );
	}

public:
	CaptureProofVerifier() = default;
	explicit CaptureProofVerifier( CaptureProofAndVisualRegressionConfig cfg ) noexcept
		: cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const CaptureProofAndVisualRegressionConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static Sha256HexDigest sha256Bytes( std::span<const uint8_t> bytes ) noexcept {
		return detail::computeSha256( bytes );
	}

	[[nodiscard]] DiagnosticResult<Sha256HexDigest> sha256File( const std::filesystem::path& path,
																size_t maxBytes ) const {
		auto bytesRes = detail::readRegularFileChecked( path, maxBytes, nullptr );
		if ( !bytesRes )
			return diagErr<Sha256HexDigest>( std::move( bytesRes ).error() );
		return diagOk<Sha256HexDigest>( detail::computeSha256( bytesRes.value() ) );
	}

	[[nodiscard]] DiagnosticResult<CaptureProofReceipt>
	parseReceiptNote( std::string_view note, std::string_view expectedPrefixOverride = {} ) const {
		const std::string_view prefix =
			expectedPrefixOverride.empty() ? std::string_view( cfg_.receiptProductPrefix ) : expectedPrefixOverride;
		const std::string buildMarker = std::string( prefix ) + " build ";
		constexpr std::string_view kShotMarker = " shot ";
		constexpr std::string_view kTakeMarker = " take ";

		const size_t expectedLen = buildMarker.size() + 64u + kShotMarker.size() + 64u + kTakeMarker.size() + 64u;
		if ( note.size() != expectedLen || note.substr( 0u, buildMarker.size() ) != buildMarker ) {
			return diagErr<CaptureProofReceipt>( DiagnosticStatus::ParseError, "receipt",
												 "malformed build/shot/take receipt prefix or length" );
		}
		size_t pos = buildMarker.size();
		const std::string_view buildHex = note.substr( pos, 64u );
		pos += 64u;
		if ( note.substr( pos, kShotMarker.size() ) != kShotMarker ) {
			return diagErr<CaptureProofReceipt>( DiagnosticStatus::ParseError, "receipt",
												 "missing ' shot ' separator in receipt" );
		}
		pos += kShotMarker.size();
		const std::string_view shotHex = note.substr( pos, 64u );
		pos += 64u;
		if ( note.substr( pos, kTakeMarker.size() ) != kTakeMarker ) {
			return diagErr<CaptureProofReceipt>( DiagnosticStatus::ParseError, "receipt",
												 "missing ' take ' separator in receipt" );
		}
		pos += kTakeMarker.size();
		const std::string_view takeHex = note.substr( pos, 64u );

		const auto buildD = Sha256HexDigest::fromLowerHex( buildHex );
		const auto shotD = Sha256HexDigest::fromLowerHex( shotHex );
		const auto takeD = Sha256HexDigest::fromLowerHex( takeHex );
		if ( !buildD || !shotD || !takeD ) {
			return diagErr<CaptureProofReceipt>( DiagnosticStatus::ParseError, "receipt",
												 "non-lowercase or invalid SHA-256 hex in receipt" );
		}

		CaptureProofReceipt out{};
		out.productPrefix = std::string( prefix );
		out.buildDigest = *buildD;
		out.shotDigest = *shotD;
		out.takeDigest = *takeD;
		return diagOk<CaptureProofReceipt>( std::move( out ) );
	}

	// Exact ISO BMFF / 3GPP FullBox walker for moov -> udta -> dscp (handles
	// 64-bit extended box sizes and EOF size=0 boxes; rejects duplicate boxes).
	[[nodiscard]] static DiagnosticResult<std::string>
	extractMp4Description( std::span<const uint8_t> mp4Bytes ) {
		uint64_t start = 0u;
		uint64_t end = static_cast<uint64_t>( mp4Bytes.size() );
		static constexpr std::array<std::array<uint8_t, 4>, 3> kHierarchy = {
			std::array<uint8_t, 4>{ 'm', 'o', 'o', 'v' },
			std::array<uint8_t, 4>{ 'u', 'd', 't', 'a' },
			std::array<uint8_t, 4>{ 'd', 's', 'c', 'p' },
		};

		for ( const auto& wanted : kHierarchy ) {
			std::optional<std::pair<uint64_t, uint64_t>> found;
			uint64_t cursor = start;
			while ( cursor < end ) {
				if ( cursor + 8u > end ) {
					return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4",
												 "truncated MP4 box header" );
				}
				const uint8_t* hdr = mp4Bytes.data() + cursor;
				uint64_t boxSize = detail::readBe32( hdr );
				uint64_t payloadOffset = cursor + 8u;
				if ( boxSize == 1u ) {
					if ( cursor + 16u > end ) {
						return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4",
													 "truncated 64-bit MP4 box size" );
					}
					boxSize = detail::readBe64( hdr + 8u );
					payloadOffset = cursor + 16u;
				} else if ( boxSize == 0u ) {
					boxSize = end - cursor;
				}
				if ( boxSize < ( payloadOffset - cursor ) || cursor + boxSize > end ) {
					return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4",
												 "invalid MP4 box boundary" );
				}
				const uint64_t nextCursor = cursor + boxSize;
				if ( std::memcmp( hdr + 4u, wanted.data(), 4u ) == 0 ) {
					if ( found.has_value() ) {
						return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4",
													 "ambiguous duplicate MP4 proof box" );
					}
					found = std::make_pair( payloadOffset, nextCursor );
				}
				cursor = nextCursor;
			}
			if ( !found.has_value() ) {
				return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4",
											 "missing required MP4 proof box (" +
												 std::string( reinterpret_cast<const char*>( wanted.data() ), 4u ) +
												 ")" );
			}
			start = found->first;
			end = found->second;
		}

		const uint64_t bodyLen = end - start;
		if ( bodyLen <= 7u || bodyLen > 256u ) {
			return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4.dscp",
										 "invalid 3GPP dscp payload size" );
		}
		const uint8_t* body = mp4Bytes.data() + start;
		if ( body[0] != 0u || body[1] != 0u || body[2] != 0u || body[3] != 0u || body[bodyLen - 1u] != 0u ) {
			return diagErr<std::string>( DiagnosticStatus::Mp4BoxInvalid, "mp4.dscp",
										 "invalid 3GPP FullBox version/flags or missing NUL terminator" );
		}
		return diagOk<std::string>(
			std::string( reinterpret_cast<const char*>( body + 6u ), static_cast<size_t>( bodyLen - 7u ) ) );
	}

	[[nodiscard]] DiagnosticResult<std::string>
	extractMp4DescriptionFromFile( const std::filesystem::path& mp4Path ) const {
		auto rawRes = detail::readRegularFileChecked( mp4Path, static_cast<size_t>( cfg_.maxRecordBytes ) * 64u );
		if ( !rawRes )
			return diagErr<std::string>( std::move( rawRes ).error() );
		return extractMp4Description( rawRes.value() );
	}

	// Builds a minimal valid ISO BMFF container with ftyp + moov(udta(dscp)).
	[[nodiscard]] static std::vector<uint8_t> buildMinimalMp4ProofContainer( std::string_view descriptionUtf8 ) {
		auto wrapBox = []( const char tag[4], const std::vector<uint8_t>& payload ) {
			std::vector<uint8_t> box;
			box.reserve( 8u + payload.size() );
			detail::appendBe32( box, static_cast<uint32_t>( 8u + payload.size() ) );
			box.insert( box.end(), tag, tag + 4 );
			box.insert( box.end(), payload.begin(), payload.end() );
			return box;
		};

		std::vector<uint8_t> dscpPayload;
		dscpPayload.reserve( 6u + descriptionUtf8.size() + 1u );
		dscpPayload.insert( dscpPayload.end(), { 0u, 0u, 0u, 0u, 0x55u, 0xC4u } ); // version/flags=0, lang="und"
		dscpPayload.insert( dscpPayload.end(), descriptionUtf8.begin(), descriptionUtf8.end() );
		dscpPayload.push_back( 0u );

		const auto dscp = wrapBox( "dscp", dscpPayload );
		const auto udta = wrapBox( "udta", dscp );
		const auto moov = wrapBox( "moov", udta );

		std::vector<uint8_t> ftypPayload = { 'i', 's', 'o', 'm', 0u, 0u, 2u, 0u, 'i', 's', 'o', 'm' };
		const auto ftyp = wrapBox( "ftyp", ftypPayload );

		std::vector<uint8_t> mp4;
		mp4.reserve( ftyp.size() + moov.size() );
		mp4.insert( mp4.end(), ftyp.begin(), ftyp.end() );
		mp4.insert( mp4.end(), moov.begin(), moov.end() );
		return mp4;
	}

	// Encodes an uncompressed standards-compliant RGBA8 PNG (RFC 1950/1951 stored blocks).
	[[nodiscard]] static std::vector<uint8_t>
	encodeStoredRgba8Png( uint32_t width, uint32_t height, std::span<const uint8_t> rgbaPixels ) {
		std::vector<uint8_t> png;
		if ( width == 0u || height == 0u ||
			 rgbaPixels.size() != static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u ) {
			return png;
		}
		static constexpr std::array<uint8_t, 8> kSig = { 0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au };
		png.insert( png.end(), kSig.begin(), kSig.end() );

		auto appendChunk = [&]( const char type[4], std::span<const uint8_t> payload ) {
			detail::appendBe32( png, static_cast<uint32_t>( payload.size() ) );
			const size_t crcStart = png.size();
			png.insert( png.end(), type, type + 4 );
			png.insert( png.end(), payload.begin(), payload.end() );
			const uint32_t crc = detail::computeCrc32(
				std::span<const uint8_t>( png.data() + crcStart, 4u + payload.size() ) );
			detail::appendBe32( png, crc );
		};

		std::vector<uint8_t> ihdr;
		ihdr.reserve( 13u );
		detail::appendBe32( ihdr, width );
		detail::appendBe32( ihdr, height );
		ihdr.insert( ihdr.end(), { 8u, 6u, 0u, 0u, 0u } ); // 8-bit RGBA, deflate, adaptive filter, non-interlaced
		appendChunk( "IHDR", ihdr );

		const size_t rowBytes = static_cast<size_t>( width ) * 4u;
		const size_t rawLen = ( rowBytes + 1u ) * static_cast<size_t>( height );
		std::vector<uint8_t> scanlines( rawLen, 0u );
		for ( uint32_t y = 0u; y < height; ++y ) {
			uint8_t* dstRow = scanlines.data() + static_cast<size_t>( y ) * ( rowBytes + 1u );
			dstRow[0] = 0u; // Filter type 0 (None)
			std::memcpy( dstRow + 1u, rgbaPixels.data() + static_cast<size_t>( y ) * rowBytes, rowBytes );
		}

		std::vector<uint8_t> zlibStream;
		zlibStream.reserve( rawLen + 64u );
		zlibStream.push_back( 0x78u ); // CMF: DEFLATE, 32 KiB window
		zlibStream.push_back( 0x01u ); // FLG: no dict, check bits make (0x7801 % 31 == 0)
		size_t offset = 0u;
		while ( offset < scanlines.size() ) {
			const size_t blockLen = std::min<size_t>( scanlines.size() - offset, 65535u );
			const bool isFinal = ( offset + blockLen == scanlines.size() );
			zlibStream.push_back( isFinal ? 0x01u : 0x00u ); // BFINAL | BTYPE=00 (stored)
			const uint16_t len16 = static_cast<uint16_t>( blockLen );
			const uint16_t nlen16 = static_cast<uint16_t>( ~len16 );
			zlibStream.push_back( static_cast<uint8_t>( len16 & 0xFFu ) );
			zlibStream.push_back( static_cast<uint8_t>( ( len16 >> 8u ) & 0xFFu ) );
			zlibStream.push_back( static_cast<uint8_t>( nlen16 & 0xFFu ) );
			zlibStream.push_back( static_cast<uint8_t>( ( nlen16 >> 8u ) & 0xFFu ) );
			zlibStream.insert( zlibStream.end(), scanlines.begin() + static_cast<std::ptrdiff_t>( offset ),
							   scanlines.begin() + static_cast<std::ptrdiff_t>( offset + blockLen ) );
			offset += blockLen;
		}
		detail::appendBe32( zlibStream, detail::computeAdler32( scanlines ) );
		appendChunk( "IDAT", zlibStream );
		appendChunk( "IEND", {} );
		return png;
	}

	// Validates native 8-bit non-interlaced RGBA8 (or optional RGB8) PNG structure,
	// every chunk CRC32, consecutive IDATs, exact IEND EOF, RFC 1950 zlib header,
	// and stored-block scanline filter bytes + Adler-32 when uncompressed.
	[[nodiscard]] DiagnosticResult<Sha256HexDigest>
	verifyPngBytes( std::span<const uint8_t> pngBytes, uint32_t expectedWidth, uint32_t expectedHeight,
					bool allowRgb24 = false ) const {
		static constexpr std::array<uint8_t, 8> kSig = { 0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au };
		if ( pngBytes.size() < 33u || pngBytes.size() > static_cast<size_t>( cfg_.maxPngBytes ) ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
											 "PNG file size out of valid range" );
		}
		if ( std::memcmp( pngBytes.data(), kSig.data(), 8u ) != 0 ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "invalid PNG signature" );
		}
		const uint32_t ihdrLen = detail::readBe32( pngBytes.data() + 8u );
		if ( ihdrLen != 13u || std::memcmp( pngBytes.data() + 12u, "IHDR", 4u ) != 0 ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "missing or malformed IHDR chunk" );
		}
		const uint32_t ihdrCrcExpected = detail::readBe32( pngBytes.data() + 29u );
		const uint32_t ihdrCrcActual =
			detail::computeCrc32( std::span<const uint8_t>( pngBytes.data() + 12u, 17u ) );
		if ( ihdrCrcActual != ihdrCrcExpected ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "bad IHDR CRC32" );
		}

		const uint32_t w = detail::readBe32( pngBytes.data() + 16u );
		const uint32_t h = detail::readBe32( pngBytes.data() + 20u );
		const uint8_t bitDepth = pngBytes[24];
		const uint8_t colorType = pngBytes[25];
		const uint8_t compMethod = pngBytes[26];
		const uint8_t filterMethod = pngBytes[27];
		const uint8_t interlace = pngBytes[28];
		const bool validColor = ( colorType == 6u ) || ( allowRgb24 && colorType == 2u );
		if ( w != expectedWidth || h != expectedHeight || bitDepth != 8u || !validColor || compMethod != 0u ||
			 filterMethod != 0u || interlace != 0u ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
											 "PNG dimensions or pixel format disagree with expected contract" );
		}

		size_t pos = 33u;
		bool seenIdat = false;
		bool idatClosed = false;
		bool seenIend = false;
		uint32_t chunkCount = 1u;
		std::vector<uint8_t> zlibBytes;

		while ( pos < pngBytes.size() ) {
			if ( ++chunkCount > cfg_.maxPngChunks ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
												 "PNG chunk count exceeds configured bound" );
			}
			if ( pos + 12u > pngBytes.size() ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "truncated PNG chunk header" );
			}
			const uint32_t len = detail::readBe32( pngBytes.data() + pos );
			const uint8_t* typePtr = pngBytes.data() + pos + 4u;
			if ( len > cfg_.maxPngBytes || pos + 12u + static_cast<size_t>( len ) > pngBytes.size() ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "truncated PNG chunk payload" );
			}
			const uint32_t crcActual = detail::computeCrc32(
				std::span<const uint8_t>( typePtr, 4u + static_cast<size_t>( len ) ) );
			const uint32_t crcExpected = detail::readBe32( typePtr + 4u + len );
			if ( crcActual != crcExpected ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "PNG chunk CRC32 mismatch" );
			}

			const bool isIdat = ( std::memcmp( typePtr, "IDAT", 4u ) == 0 );
			const bool isIend = ( std::memcmp( typePtr, "IEND", 4u ) == 0 );
			const bool isAllowedAux = ( std::memcmp( typePtr, "sRGB", 4u ) == 0 ) ||
									  ( std::memcmp( typePtr, "eXIf", 4u ) == 0 ) ||
									  ( std::memcmp( typePtr, "gAMA", 4u ) == 0 ) ||
									  ( std::memcmp( typePtr, "cHRM", 4u ) == 0 ) ||
									  ( std::memcmp( typePtr, "pHYs", 4u ) == 0 );
			if ( !isIdat && !isIend && !isAllowedAux ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "unexpected PNG chunk type" );
			}

			if ( isIdat ) {
				if ( idatClosed ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "nonconsecutive IDAT chunks" );
				}
				seenIdat = true;
				zlibBytes.insert( zlibBytes.end(), typePtr + 4u, typePtr + 4u + len );
			} else if ( isIend ) {
				if ( len != 0u || pos + 12u != pngBytes.size() ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "malformed IEND or trailing bytes after PNG end" );
				}
				seenIend = true;
				pos += 12u;
				break;
			} else {
				if ( seenIdat )
					idatClosed = true;
			}
			pos += 12u + static_cast<size_t>( len );
		}

		if ( !seenIdat || !seenIend || zlibBytes.size() < 6u ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
											 "incomplete PNG (missing IDAT or IEND)" );
		}

		// Verify RFC 1950 zlib header checksum and DEFLATE method (CM == 8).
		const uint8_t cmf = zlibBytes[0];
		const uint8_t flg = zlibBytes[1];
		if ( ( cmf & 0x0Fu ) != 8u || ( ( static_cast<uint32_t>( cmf ) * 256u + flg ) % 31u ) != 0u ||
			 ( flg & 0x20u ) != 0u ) {
			return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "invalid RFC 1950 zlib header" );
		}

		// When stored blocks (BTYPE == 00) are used, fully verify scanline count, filter bytes, and Adler-32.
		if ( ( ( zlibBytes[2] >> 1u ) & 0x03u ) == 0u ) {
			const size_t bpp = ( colorType == 6u ) ? 4u : 3u;
			const size_t stride = 1u + static_cast<size_t>( w ) * bpp;
			const size_t expectedRaw = stride * static_cast<size_t>( h );
			std::vector<uint8_t> inflated;
			inflated.reserve( expectedRaw );
			size_t zpos = 2u;
			bool done = false;
			while ( !done ) {
				if ( zpos + 5u > zlibBytes.size() - 4u ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "truncated stored deflate block" );
				}
				const uint8_t hdr = zlibBytes[zpos++];
				if ( ( ( hdr >> 1u ) & 0x03u ) != 0u ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "mixed block type in stored PNG stream" );
				}
				done = ( hdr & 0x01u ) != 0u;
				const uint16_t blen = detail::readLe16( zlibBytes.data() + zpos );
				const uint16_t bnlen = detail::readLe16( zlibBytes.data() + zpos + 2u );
				zpos += 4u;
				if ( static_cast<uint16_t>( blen ^ bnlen ) != 0xFFFFu ||
					 zpos + blen > zlibBytes.size() - 4u || inflated.size() + blen > expectedRaw ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "corrupt stored deflate block length" );
				}
				inflated.insert( inflated.end(), zlibBytes.begin() + static_cast<std::ptrdiff_t>( zpos ),
								 zlibBytes.begin() + static_cast<std::ptrdiff_t>( zpos + blen ) );
				zpos += blen;
			}
			if ( zpos + 4u != zlibBytes.size() || inflated.size() != expectedRaw ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
												 "incomplete inflated PNG pixel buffer" );
			}
			for ( uint32_t row = 0u; row < h; ++row ) {
				if ( inflated[static_cast<size_t>( row ) * stride] > 4u ) {
					return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png",
													 "invalid PNG scanline filter code" );
				}
			}
			const uint32_t expectedAdler = detail::readBe32( zlibBytes.data() + zpos );
			if ( detail::computeAdler32( inflated ) != expectedAdler ) {
				return diagErr<Sha256HexDigest>( DiagnosticStatus::PngCorrupt, "png", "PNG zlib Adler-32 mismatch" );
			}
		}

		return diagOk<Sha256HexDigest>( detail::computeSha256( pngBytes ) );
	}

	// Full capture-proof manifest verifier binding Build, Shot, Take, Assets,
	// Products, every PNG frame, directory completeness, TOCTOU file stamps, and
	// optional swapped-frame negative control.
	[[nodiscard]] DiagnosticResult<VerifiedCaptureSummary> verifyStillManifest(
		const std::filesystem::path& captureDir, std::string_view manifestPinHex,
		const std::filesystem::path& receiptsRoot,
		const std::vector<std::pair<std::string, std::filesystem::path>>& buildProducts,
		const std::vector<std::pair<std::string, std::filesystem::path>>& installedAssets,
		const std::optional<std::filesystem::path>& rejectSwapPngPath = std::nullopt ) const {
		if ( !Sha256HexDigest::isLowerHex64( manifestPinHex ) ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::InvalidArgument, captureDir.string(),
													"manifest pin must be a 64-char lowercase SHA-256 hex digest" );
		}
		std::error_code ec;
		if ( !std::filesystem::is_directory( captureDir, ec ) || std::filesystem::is_symlink( captureDir, ec ) ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::IoError, captureDir.string(),
													"capture path must be a non-symlink directory" );
		}

		std::vector<std::pair<std::filesystem::path, detail::FileStatStamp>> seenStamps;
		const std::filesystem::path manifestPath = captureDir / "frames.json";
		auto manifestValRes =
			loadVerifiedJsonRecord( manifestPath, manifestPinHex, cfg_.maxRecordBytes, seenStamps );
		if ( !manifestValRes )
			return diagErr<VerifiedCaptureSummary>( std::move( manifestValRes ).error() );
		const auto& manifestObj = manifestValRes.value().asObject();

		const auto* manVer = manifestObj.find( "version" );
		const auto* manReceiptVal = manifestObj.find( "receipt" );
		const auto* manSparseVal = manifestObj.find( "sparse" );
		const auto* manFramesVal = manifestObj.find( "frames" );
		if ( manifestObj.size() != 4u || manVer == nullptr || manVer->asInt() != 1 || manReceiptVal == nullptr ||
			 !manReceiptVal->isString() || manSparseVal == nullptr || !manSparseVal->isBool() ||
			 manFramesVal == nullptr || !manFramesVal->isArray() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, manifestPath.string(),
													"malformed frames.json manifest schema" );
		}

		auto receiptRes = parseReceiptNote( manReceiptVal->asString() );
		if ( !receiptRes )
			return diagErr<VerifiedCaptureSummary>( std::move( receiptRes ).error() );
		const CaptureProofReceipt& receipt = receiptRes.value();

		auto buildRes = loadVerifiedJsonRecord( receiptsRoot / "Builds" / ( receipt.buildDigest.toHex() + ".json" ),
												receipt.buildDigest.toHex(), cfg_.maxRecordBytes, seenStamps );
		if ( !buildRes )
			return diagErr<VerifiedCaptureSummary>( std::move( buildRes ).error() );
		auto shotRes = loadVerifiedJsonRecord( receiptsRoot / "Shots" / ( receipt.shotDigest.toHex() + ".json" ),
											   receipt.shotDigest.toHex(), cfg_.maxShotRecordBytes, seenStamps );
		if ( !shotRes )
			return diagErr<VerifiedCaptureSummary>( std::move( shotRes ).error() );
		auto takeRes = loadVerifiedJsonRecord( receiptsRoot / "Takes" / ( receipt.takeDigest.toHex() + ".json" ),
											   receipt.takeDigest.toHex(), cfg_.maxTakeRecordBytes, seenStamps );
		if ( !takeRes )
			return diagErr<VerifiedCaptureSummary>( std::move( takeRes ).error() );

		const auto& buildObj = buildRes.value().asObject();
		const auto& shotObj = shotRes.value().asObject();
		const auto& takeObj = takeRes.value().asObject();

		// Validate build record.
		const auto* buildVer = buildObj.find( "version" );
		const auto* compileSha = buildObj.find( "compile_sha256" );
		const auto* buildShaTable = buildObj.find( "sha256" );
		if ( !buildVer || buildVer->asInt() != 2 || !compileSha || !compileSha->isString() ||
			 !Sha256HexDigest::isLowerHex64( compileSha->asString() ) || !buildShaTable ||
			 !buildShaTable->isObject() || buildShaTable->asObject().empty() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, "build",
													"invalid build receipt record" );
		}

		// Validate shot record.
		const auto* shotVer = shotObj.find( "version" );
		const auto* shotBuild = shotObj.find( "build" );
		const auto* shotGpu = shotObj.find( "gpu" );
		const auto* shotRayMode = shotObj.find( "ray_mode" );
		const auto* shotAssets = shotObj.find( "assets" );
		if ( !shotVer || shotVer->asInt() != 1 || !shotBuild || !shotBuild->isString() ||
			 shotBuild->asString() != receipt.buildDigest.toHex() || !shotGpu || !shotGpu->isString() ||
			 shotGpu->asString().empty() || !shotRayMode || !shotRayMode->isString() || !shotAssets ||
			 !shotAssets->isObject() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, "shot",
													"shot record does not match build or lacks GPU/assets" );
		}
		const std::string& rayMode = shotRayMode->asString();
		if ( rayMode != "off" && rayMode != "software" && rayMode != "hardware" ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, "shot.ray_mode",
													"invalid ray backend mode" );
		}

		// Validate take record.
		const auto* takeVer = takeObj.find( "version" );
		const auto* takeLaunch = takeObj.find( "launch" );
		const auto* takeW = takeObj.find( "width" );
		const auto* takeH = takeObj.find( "height" );
		const auto* takePics = takeObj.find( "pictures" );
		const auto* takeStart = takeObj.find( "start_tick" );
		const auto* takeInputs = takeObj.find( "input_ticks" );
		const auto* takeStamps = takeObj.find( "stamps" );
		const auto* takeRender = takeObj.find( "render" );
		if ( !takeVer || takeVer->asInt() != 2 || !takeLaunch || !takeLaunch->isString() ||
			 takeLaunch->asString() != receipt.formatLaunchPrefix() || !takeW || !takeW->isInt() || !takeH ||
			 !takeH->isInt() || !takePics || !takePics->isInt() || !takeStart || !takeStart->isInt() ||
			 !takeInputs || !takeInputs->isInt() || !takeStamps || !takeStamps->isString() ||
			 !Sha256HexDigest::isLowerHex64( takeStamps->asString() ) || !takeRender || !takeRender->isObject() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, "take",
													"inconsistent take receipt record" );
		}

		const int64_t widthI = takeW->asInt();
		const int64_t heightI = takeH->asInt();
		const int64_t picsI = takePics->asInt();
		if ( widthI < 1 || widthI > 8192 || heightI < 1 || heightI > 8192 || picsI < 1 || picsI > 7200 ||
			 takeStart->asInt() < 0 || takeInputs->asInt() < 0 ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::InvalidArgument, "take",
													"take dimensions, frame count, or tick range out of bounds" );
		}
		const uint32_t width = static_cast<uint32_t>( widthI );
		const uint32_t height = static_cast<uint32_t>( heightI );
		const uint32_t pictures = static_cast<uint32_t>( picsI );

		// Validate render sub-object.
		const auto& renderObj = takeRender->asObject();
		const auto* rSamples = renderObj.find( "samples" );
		const auto* rComp = renderObj.find( "compensation" );
		const auto* rView = renderObj.find( "view" );
		const auto* rUnculled = renderObj.find( "unculled" );
		if ( !rSamples || !rSamples->isInt() || !rComp || !rComp->isNumber() || !rView || !rView->isString() ||
			 rView->asString().empty() || !rUnculled || !rUnculled->isBool() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, "take.render",
													"malformed take render settings" );
		}
		const int64_t samplesI = rSamples->asInt();
		if ( samplesI != 1 && samplesI != 2 && samplesI != 4 && samplesI != 8 ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::InvalidArgument, "take.render.samples",
													"samples must be one of 1, 2, 4, 8" );
		}
		const double compVal = rComp->asNumber();
		if ( !std::isfinite( compVal ) || compVal <= 0.0 ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::InvalidArgument, "take.render.compensation",
													"exposure compensation must be finite and positive" );
		}

		// Parse and validate frame entries + detect truncated/missing/extra files.
		const bool sparse = manSparseVal->asBool();
		const auto& frameArr = manFramesVal->asArray();
		if ( !sparse && frameArr.size() != static_cast<size_t>( pictures ) ) {
			return diagErr<VerifiedCaptureSummary>(
				DiagnosticStatus::TruncatedTrackDetected, manifestPath.string(),
				"frame manifest count (" + std::to_string( frameArr.size() ) + ") disagrees with take pictures (" +
					std::to_string( pictures ) + ")" );
		}
		if ( frameArr.empty() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::TruncatedTrackDetected, manifestPath.string(),
													"frame manifest contains zero frames" );
		}

		std::set<std::string> expectedEntries;
		expectedEntries.insert( "frames.json" );
		std::vector<FrameManifestEntry> parsedFrames;
		parsedFrames.reserve( frameArr.size() );
		uint32_t expectedNextDense = 0u;

		for ( size_t idx = 0u; idx < frameArr.size(); ++idx ) {
			const auto& rowVal = frameArr[idx];
			if ( !rowVal.isArray() || rowVal.asArray().size() != 3u ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, manifestPath.string(),
														"each frame manifest entry must be [index, filename, sha256]" );
			}
			const auto& row = rowVal.asArray();
			if ( !row[0].isInt() || !row[1].isString() || !row[2].isString() ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, manifestPath.string(),
														"frame entry field type mismatch" );
			}
			const int64_t fIdx = row[0].asInt();
			if ( fIdx < 0 || static_cast<uint64_t>( fIdx ) >= static_cast<uint64_t>( pictures ) ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::TruncatedTrackDetected,
														manifestPath.string(), "frame index out of take range" );
			}
			const uint32_t frameNo = static_cast<uint32_t>( fIdx );
			if ( !sparse && frameNo != expectedNextDense ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::TruncatedTrackDetected,
														manifestPath.string(), "non-contiguous dense frame sequence" );
			}
			++expectedNextDense;
			const std::string expectedName = detail::formatFrameFilename( frameNo );
			if ( row[1].asString() != expectedName ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, manifestPath.string(),
														"frame filename does not match canonical index formatting" );
			}
			const auto pinOpt = Sha256HexDigest::fromLowerHex( row[2].asString() );
			if ( !pinOpt ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::ParseError, manifestPath.string(),
														"invalid frame SHA-256 hex digest" );
			}
			expectedEntries.insert( expectedName );
			parsedFrames.push_back( FrameManifestEntry{ frameNo, expectedName, *pinOpt } );
		}

		// Verify exact directory contents (no unexpected or missing files).
		std::set<std::string> remaining = expectedEntries;
		for ( const auto& entry : std::filesystem::directory_iterator( captureDir, ec ) ) {
			if ( ec ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::IoError, captureDir.string(),
														"failed scanning capture directory" );
			}
			const std::string fname = entry.path().filename().string();
			const auto it = remaining.find( fname );
			if ( it == remaining.end() ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::UnexpectedDirectoryEntry,
														entry.path().string(),
														"unexpected file in capture directory" );
			}
			remaining.erase( it );
		}
		if ( !remaining.empty() ) {
			return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::TruncatedTrackDetected, captureDir.string(),
													"missing frame file: " + *remaining.begin() );
		}

		// Verify every PNG structurally and cryptographically, plus optional swapped-frame negative control.
		std::optional<uint32_t> rejectedSwapIdx;
		const size_t swapCheckSlot = std::min<size_t>( 1u, parsedFrames.size() - 1u );
		for ( size_t i = 0u; i < parsedFrames.size(); ++i ) {
			const auto& fe = parsedFrames[i];
			const std::filesystem::path pngPath = captureDir / fe.filename;
			auto pngBytesRes = detail::readRegularFileChecked( pngPath, cfg_.maxPngBytes, &seenStamps );
			if ( !pngBytesRes )
				return diagErr<VerifiedCaptureSummary>( std::move( pngBytesRes ).error() );
			auto pngHashRes = verifyPngBytes( pngBytesRes.value(), width, height, false );
			if ( !pngHashRes )
				return diagErr<VerifiedCaptureSummary>( std::move( pngHashRes ).error() );
			if ( !( pngHashRes.value() == fe.pngSha256 ) ) {
				return diagErr<VerifiedCaptureSummary>(
					DiagnosticStatus::SwappedFrameDetected, pngPath.string(),
					"frame " + std::to_string( fe.frameIndex ) + " PNG SHA-256 mismatch (swapped or modified frame)" );
			}

			if ( rejectSwapPngPath.has_value() && i == swapCheckSlot ) {
				auto swapBytesRes = detail::readRegularFileChecked( *rejectSwapPngPath, cfg_.maxPngBytes, &seenStamps );
				if ( !swapBytesRes ) {
					return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::InvalidArgument,
															rejectSwapPngPath->string(),
															"swap negative-control PNG could not be read" );
				}
				auto swapHashRes = verifyPngBytes( swapBytesRes.value(), width, height, false );
				if ( !swapHashRes ) {
					return diagErr<VerifiedCaptureSummary>(
						DiagnosticStatus::InvalidArgument, rejectSwapPngPath->string(),
						"swap negative-control PNG must itself be a valid matching-size PNG" );
				}
				if ( swapHashRes.value() == fe.pngSha256 ) {
					return diagErr<VerifiedCaptureSummary>(
						DiagnosticStatus::InvalidArgument, rejectSwapPngPath->string(),
						"swap negative-control PNG is identical to target frame; supply a distinct valid PNG" );
				}
				rejectedSwapIdx = fe.frameIndex;
			}
		}

		// Re-hash every declared build product and installed asset against Build and Shot tables.
		auto verifyDigestTable = [&]( const std::vector<std::pair<std::string, std::filesystem::path>>& items,
									  const engine::core::ConfigObject& table,
									  std::string_view label ) -> DiagnosticResult<uint32_t> {
			for ( const auto& [key, diskPath] : items ) {
				const auto* expectedVal = table.find( key );
				if ( expectedVal == nullptr || !expectedVal->isString() ||
					 !Sha256HexDigest::isLowerHex64( expectedVal->asString() ) ) {
					return diagErr<uint32_t>( DiagnosticStatus::DigestMismatch, std::string( label ) + ":" + key,
											  "missing or malformed expected SHA-256 entry" );
				}
				auto rawRes =
					detail::readRegularFileChecked( diskPath, static_cast<size_t>( 512u ) << 20u, &seenStamps );
				if ( !rawRes )
					return diagErr<uint32_t>( std::move( rawRes ).error() );
				const auto actual = detail::computeSha256( rawRes.value() );
				if ( actual.toHex() != expectedVal->asString() ) {
					return diagErr<uint32_t>( DiagnosticStatus::DigestMismatch, diskPath.string(),
											  "input SHA-256 changed since capture for " + key );
				}
			}
			return diagOk<uint32_t>( static_cast<uint32_t>( items.size() ) );
		};

		auto prodCountRes = verifyDigestTable( buildProducts, buildShaTable->asObject(), "build_product" );
		if ( !prodCountRes )
			return diagErr<VerifiedCaptureSummary>( std::move( prodCountRes ).error() );
		auto assetCountRes = verifyDigestTable( installedAssets, shotAssets->asObject(), "asset" );
		if ( !assetCountRes )
			return diagErr<VerifiedCaptureSummary>( std::move( assetCountRes ).error() );

		// Final TOCTOU stamp verification across every touched file.
		for ( const auto& [path, stampBefore] : seenStamps ) {
			struct stat now{};
			if ( ::lstat( path.c_str(), &now ) != 0 || !( detail::extractStamp( now ) == stampBefore ) ) {
				return diagErr<VerifiedCaptureSummary>( DiagnosticStatus::TamperedDuringVerification, path.string(),
														"file changed on disk during capture proof verification" );
			}
		}

		VerifiedCaptureSummary summary{};
		summary.receipt = receipt;
		summary.manifestSha256 = *Sha256HexDigest::fromLowerHex( manifestPinHex );
		summary.gpuName = shotGpu->asString();
		summary.rayMode = rayMode;
		summary.viewMode = rView->asString();
		summary.samples = static_cast<uint32_t>( samplesI );
		summary.exposureCompensation = compVal;
		summary.unculled = rUnculled->asBool();
		summary.sparse = sparse;
		summary.width = width;
		summary.height = height;
		summary.totalPictures = pictures;
		summary.verifiedPngCount = static_cast<uint32_t>( parsedFrames.size() );
		summary.startTick = static_cast<uint64_t>( takeStart->asInt() );
		summary.inputTicks = static_cast<uint32_t>( takeInputs->asInt() );
		summary.verifiedBuildProducts = prodCountRes.value();
		summary.verifiedAssets = assetCountRes.value();
		summary.stampsDigest = *Sha256HexDigest::fromLowerHex( takeStamps->asString() );
		summary.rejectedSwapFrameIndex = rejectedSwapIdx;
		summary.frames = std::move( parsedFrames );
		return diagOk<VerifiedCaptureSummary>( std::move( summary ) );
	}

	// Compares two independent capture folders for bit-exact PNG identity (rejects
	// hardlink/samefile aliasing and verifies every PNG structurally).
	[[nodiscard]] DiagnosticResult<std::vector<std::pair<std::string, Sha256HexDigest>>>
	compareCaptureSetsByteIdentical( const std::filesystem::path& beforeDir, const std::filesystem::path& afterDir,
									 uint32_t expectedWidth, uint32_t expectedHeight,
									 const std::vector<std::string>& frameNames ) const {
		std::vector<std::pair<std::string, Sha256HexDigest>> verified;
		verified.reserve( frameNames.size() );
		for ( const std::string& name : frameNames ) {
			const std::filesystem::path leftPath = beforeDir / name;
			const std::filesystem::path rightPath = afterDir / name;
			std::error_code ec;
			if ( std::filesystem::equivalent( leftPath, rightPath, ec ) && !ec ) {
				return diagErr<std::vector<std::pair<std::string, Sha256HexDigest>>>(
					DiagnosticStatus::InvalidArgument, name, "before and after frame paths alias the same file" );
			}
			auto leftBytes = detail::readRegularFileChecked( leftPath, cfg_.maxPngBytes );
			if ( !leftBytes )
				return diagErr<std::vector<std::pair<std::string, Sha256HexDigest>>>( std::move( leftBytes ).error() );
			auto rightBytes = detail::readRegularFileChecked( rightPath, cfg_.maxPngBytes );
			if ( !rightBytes )
				return diagErr<std::vector<std::pair<std::string, Sha256HexDigest>>>( std::move( rightBytes ).error() );
			if ( leftBytes.value() != rightBytes.value() ) {
				return diagErr<std::vector<std::pair<std::string, Sha256HexDigest>>>(
					DiagnosticStatus::DigestMismatch, name, "PNG bytes differ between before and after captures" );
			}
			auto hashRes = verifyPngBytes( leftBytes.value(), expectedWidth, expectedHeight, false );
			if ( !hashRes )
				return diagErr<std::vector<std::pair<std::string, Sha256HexDigest>>>( std::move( hashRes ).error() );
			verified.emplace_back( name, hashRes.value() );
		}
		return diagOk<std::vector<std::pair<std::string, Sha256HexDigest>>>( std::move( verified ) );
	}

	// Verifies that two launch option vectors differ ONLY in one declared switch
	// flag (e.g. "--rays", "--lighting", "--samples") with distinct values.
	[[nodiscard]] DiagnosticResult<std::pair<std::string, std::string>>
	verifySingleSwitchOptions( const std::vector<std::string>& optionsA, const std::vector<std::string>& optionsB,
							   std::string_view switchFlag ) const {
		auto stripSwitch = [&]( const std::vector<std::string>& opts,
								std::vector<std::string>& stripped ) -> DiagnosticResult<std::string> {
			stripped.clear();
			std::optional<std::string> foundValue;
			for ( size_t i = 0u; i < opts.size(); ++i ) {
				if ( opts[i] == switchFlag ) {
					if ( foundValue.has_value() || i + 1u >= opts.size() ) {
						return diagErr<std::string>( DiagnosticStatus::InvalidArgument, std::string( switchFlag ),
													 "expected exactly one switch flag with value" );
					}
					foundValue = opts[i + 1u];
					++i;
				} else {
					stripped.push_back( opts[i] );
				}
			}
			if ( !foundValue.has_value() ) {
				return diagErr<std::string>( DiagnosticStatus::InvalidArgument, std::string( switchFlag ),
											 "switch flag absent from launch options" );
			}
			return diagOk<std::string>( std::move( *foundValue ) );
		};

		std::vector<std::string> strippedA;
		std::vector<std::string> strippedB;
		auto valA = stripSwitch( optionsA, strippedA );
		if ( !valA )
			return diagErr<std::pair<std::string, std::string>>( std::move( valA ).error() );
		auto valB = stripSwitch( optionsB, strippedB );
		if ( !valB )
			return diagErr<std::pair<std::string, std::string>>( std::move( valB ).error() );
		if ( valA.value() == valB.value() ) {
			return diagErr<std::pair<std::string, std::string>>(
				DiagnosticStatus::InvalidArgument, std::string( switchFlag ),
				"A/B comparison modes are identical (" + valA.value() + ")" );
		}
		if ( strippedA != strippedB ) {
			return diagErr<std::pair<std::string, std::string>>(
				DiagnosticStatus::InvalidArgument, std::string( switchFlag ),
				"captures differ in options other than the selected switch" );
		}
		return diagOk<std::pair<std::string, std::string>>(
			std::make_pair( std::move( valA ).value(), std::move( valB ).value() ) );
	}
};

// ============================================================================
// 2. ReplayDeterminismAuditor
//    Monotonic PTS/DTS, exact 60/24 fps cadence, A/V sync & signal bounds,
//    ORTP v4 input-tape seal & FNV-1a command-stamp verification, and
//    state-trace replay parity with forged-origin negative control.
// ============================================================================

class ReplayDeterminismAuditor {
	CaptureProofAndVisualRegressionConfig cfg_{};

public:
	ReplayDeterminismAuditor() = default;
	explicit ReplayDeterminismAuditor( CaptureProofAndVisualRegressionConfig cfg ) noexcept
		: cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const CaptureProofAndVisualRegressionConfig& config() const noexcept { return cfg_; }

	// Exact presentation-time hold mapping of native 24 fps reference frames
	// alongside 60 fps gameplay frames.
	[[nodiscard]] static constexpr uint32_t map24FpsReferenceFrameAt60Fps( uint32_t frameIndex60 ) noexcept {
		return static_cast<uint32_t>( ( static_cast<uint64_t>( frameIndex60 ) * 24ull ) / 60ull );
	}

	// Audits monotonic PTS/DTS, exact rational frame cadence (60 or 24 fps),
	// zero initial sample offset, and truncated-track rejection.
	[[nodiscard]] TimelineAuditReport auditVideoPackets( std::span<const VideoPacketTiming> packets,
														 uint32_t expectedFrames,
														 uint32_t targetFpsOverride = 0u ) const {
		TimelineAuditReport rep{};
		const uint32_t fps = ( targetFpsOverride > 0u ) ? targetFpsOverride : cfg_.expectedVideoFps;
		rep.expectedVideoFrames = expectedFrames;
		rep.actualVideoFrames = static_cast<uint32_t>( packets.size() );
		rep.targetFps = fps;

		if ( expectedFrames == 0u || fps == 0u ) {
			rep.status = DiagnosticStatus::InvalidArgument;
			rep.detail = "expectedFrames and targetFps must be positive";
			return rep;
		}
		if ( packets.size() != static_cast<size_t>( expectedFrames ) ) {
			rep.truncatedVideo = ( packets.size() < static_cast<size_t>( expectedFrames ) );
			rep.cadenceOk = false;
			rep.status = DiagnosticStatus::TruncatedTrackDetected;
			rep.detail = "video packet count (" + std::to_string( packets.size() ) + ") differs from expected (" +
						 std::to_string( expectedFrames ) + ")";
			return rep;
		}

		// Sort copy by PTS for cadence inspection while validating decode-order DTS monotonicity on raw order.
		for ( size_t i = 0u; i < packets.size(); ++i ) {
			const auto& p = packets[i];
			if ( p.timeBaseNum <= 0 || p.timeBaseDen <= 0 || p.duration <= 0 ) {
				rep.cadenceOk = false;
				rep.firstViolationIndex = static_cast<uint32_t>( i );
				rep.status = DiagnosticStatus::CadenceViolation;
				rep.detail = "non-positive timebase or packet duration at packet " + std::to_string( i );
				return rep;
			}
			if ( p.dts > p.pts ) {
				rep.monotonicDts = false;
				rep.firstViolationIndex = static_cast<uint32_t>( i );
				rep.status = DiagnosticStatus::CadenceViolation;
				rep.detail = "DTS exceeds PTS at packet " + std::to_string( i );
				return rep;
			}
			if ( i > 0u && p.dts <= packets[i - 1u].dts ) {
				rep.monotonicDts = false;
				rep.firstViolationIndex = static_cast<uint32_t>( i );
				rep.status = DiagnosticStatus::CadenceViolation;
				rep.detail = "non-monotonic DTS at packet " + std::to_string( i );
				return rep;
			}
		}

		std::vector<VideoPacketTiming> ordered( packets.begin(), packets.end() );
		std::sort( ordered.begin(), ordered.end(),
				   []( const VideoPacketTiming& a, const VideoPacketTiming& b ) { return a.pts < b.pts; } );

		if ( ordered[0].pts != 0 ) {
			rep.cadenceOk = false;
			rep.firstViolationIndex = 0u;
			rep.status = DiagnosticStatus::CadenceViolation;
			rep.detail = "initial video PTS is non-zero";
			return rep;
		}

		for ( size_t i = 0u; i < ordered.size(); ++i ) {
			const auto& p = ordered[i];
			if ( i > 0u && p.pts <= ordered[i - 1u].pts ) {
				rep.monotonicPts = false;
				rep.cadenceOk = false;
				rep.firstViolationIndex = static_cast<uint32_t>( i );
				rep.status = DiagnosticStatus::CadenceViolation;
				rep.detail = "duplicate or non-monotonic PTS at frame " + std::to_string( i );
				return rep;
			}
			// Exact rational check: pts * (timeBaseNum / timeBaseDen) == i / fps
			// and duration * (timeBaseNum / timeBaseDen) == 1 / fps.
			const __int128 lhsPts = static_cast<__int128>( p.pts ) * static_cast<__int128>( p.timeBaseNum ) *
									static_cast<__int128>( fps );
			const __int128 rhsPts = static_cast<__int128>( i ) * static_cast<__int128>( p.timeBaseDen );
			const __int128 lhsDur = static_cast<__int128>( p.duration ) * static_cast<__int128>( p.timeBaseNum ) *
									static_cast<__int128>( fps );
			const __int128 rhsDur = static_cast<__int128>( p.timeBaseDen );
			if ( lhsPts != rhsPts || lhsDur != rhsDur ) {
				rep.cadenceOk = false;
				rep.firstViolationIndex = static_cast<uint32_t>( i );
				rep.status = DiagnosticStatus::CadenceViolation;
				rep.detail = "frame " + std::to_string( i ) + " violates exact " + std::to_string( fps ) +
							 " fps presentation cadence";
				return rep;
			}
		}

		rep.videoDurationMs = ( 1000.0 * static_cast<double>( expectedFrames ) ) / static_cast<double>( fps );
		rep.passed = true;
		rep.status = DiagnosticStatus::Ok;
		return rep;
	}

	// Audits stereo 48 kHz audio track completeness, finiteness, non-silent / non-clipped
	// peak range, and A/V sync duration drift against the video track.
	[[nodiscard]] TimelineAuditReport
	auditAudioAndAvSync( const AudioTrackInfo& audio, std::span<const float> interleavedSamples,
						 uint32_t expectedVideoFrames, uint32_t videoFpsOverride = 0u ) const {
		TimelineAuditReport rep{};
		const uint32_t fps = ( videoFpsOverride > 0u ) ? videoFpsOverride : cfg_.expectedVideoFps;
		rep.expectedVideoFrames = expectedVideoFrames;
		rep.actualVideoFrames = expectedVideoFrames;
		rep.targetFps = fps;

		if ( expectedVideoFrames == 0u || fps == 0u || audio.timeBaseNum <= 0 || audio.timeBaseDen <= 0 ) {
			rep.status = DiagnosticStatus::InvalidArgument;
			rep.detail = "invalid video frame count, fps, or audio timebase";
			return rep;
		}

		rep.videoDurationMs = ( 1000.0 * static_cast<double>( expectedVideoFrames ) ) / static_cast<double>( fps );
		rep.audioDurationMs = ( 1000.0 * static_cast<double>( audio.durationTs ) *
								static_cast<double>( audio.timeBaseNum ) ) /
							  static_cast<double>( audio.timeBaseDen );
		rep.avDriftMs = std::abs( rep.videoDurationMs - rep.audioDurationMs );

		if ( audio.sampleRateHz != cfg_.expectedAudioSampleRateHz ||
			 audio.channels != cfg_.expectedAudioChannels ) {
			rep.audioFormatOk = false;
			rep.status = DiagnosticStatus::AudioSignalViolation;
			rep.detail = "unexpected audio sample rate or channel count";
			return rep;
		}
		if ( audio.startPts != 0 ) {
			rep.avSyncOk = false;
			rep.status = DiagnosticStatus::AvSyncViolation;
			rep.detail = "audio track has non-zero initial start_pts";
			return rep;
		}
		if ( rep.avDriftMs > cfg_.maxAvSyncDriftMs ) {
			rep.avSyncOk = false;
			rep.status = DiagnosticStatus::AvSyncViolation;
			rep.detail = "A/V duration drift (" + std::to_string( rep.avDriftMs ) + " ms) exceeds threshold (" +
						 std::to_string( cfg_.maxAvSyncDriftMs ) + " ms)";
			return rep;
		}

		const uint64_t expectedAudioFrames =
			( static_cast<uint64_t>( expectedVideoFrames ) * static_cast<uint64_t>( audio.sampleRateHz ) ) /
			static_cast<uint64_t>( fps );
		const uint64_t expectedSamples = expectedAudioFrames * static_cast<uint64_t>( audio.channels );
		if ( interleavedSamples.size() < expectedSamples ) {
			rep.truncatedAudio = true;
			rep.audioSignalOk = false;
			rep.status = DiagnosticStatus::TruncatedTrackDetected;
			rep.detail = "truncated audio sample buffer (" + std::to_string( interleavedSamples.size() ) +
						 " < " + std::to_string( expectedSamples ) + ")";
			return rep;
		}

		double peak = 0.0;
		for ( uint64_t i = 0u; i < expectedSamples; ++i ) {
			const float s = interleavedSamples[static_cast<size_t>( i )];
			if ( !std::isfinite( s ) ) {
				++rep.nonFiniteAudioSamples;
			} else {
				peak = std::max( peak, static_cast<double>( std::abs( s ) ) );
			}
		}
		rep.audioPeak = peak;
		if ( rep.nonFiniteAudioSamples > 0u ) {
			rep.audioSignalOk = false;
			rep.status = DiagnosticStatus::AudioSignalViolation;
			rep.detail = "audio track contains NaN or Inf samples";
			return rep;
		}
		if ( !( peak > cfg_.minAudioPeak && peak < cfg_.maxAudioPeak ) ) {
			rep.audioSignalOk = false;
			rep.status = DiagnosticStatus::AudioSignalViolation;
			rep.detail = "audio track is silent or clipped (peak=" + std::to_string( peak ) + ")";
			return rep;
		}

		rep.passed = true;
		rep.status = DiagnosticStatus::Ok;
		return rep;
	}

	// Recomputes the exact state-trace SHA-256 digest over header + every tick row
	// (little-endian uint64_t words preserving IEEE-754 signed-zero float bits).
	[[nodiscard]] static Sha256HexDigest computeStateTraceDigest( const ParsedOrtpTape& tape ) noexcept {
		engine::persistence::frontier::Sha256 ctx{};
		auto feedU64 = [&]( uint64_t word ) noexcept {
			uint8_t buf[8]{};
			detail::writeLe64( buf, word );
			ctx.update( buf, sizeof( buf ) );
		};
		auto feedEncounter = [&]( const uint64_t u64Fields[2], int32_t token, int8_t type, int8_t isolated,
								  uint8_t beat, uint8_t eligible, int32_t victories,
								  const uint32_t scalars[9] ) noexcept {
			feedU64( u64Fields[0] );
			feedU64( u64Fields[1] );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( token ) ) );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( type ) ) );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( isolated ) ) );
			feedU64( static_cast<uint64_t>( beat ) );
			feedU64( static_cast<uint64_t>( eligible ) );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( victories ) ) );
			for ( size_t k = 0u; k < 9u; ++k )
				feedU64( static_cast<uint64_t>( scalars[k] ) );
		};

		for ( size_t i = 0u; i < 4u; ++i )
			feedU64( tape.initialHeaderWords[i] );
		feedEncounter( tape.initialEncounter.u64Fields, tape.initialEncounter.token, tape.initialEncounter.type,
					   tape.initialEncounter.isolated, tape.initialEncounter.beat, tape.initialEncounter.eligible,
					   tape.initialEncounter.victories, tape.initialEncounter.scalars );

		for ( const auto& row : tape.rows ) {
			feedU64( row.commandStamp );
			feedU64( row.motorHash );
			feedU64( row.poseHash );
			feedU64( row.witnessHash );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( row.flags[4] ) ) );
			feedU64( static_cast<uint64_t>( static_cast<int64_t>( row.flags[5] ) ) );
			feedEncounter( row.encounterU64, row.encounterToken, row.encounterType, row.encounterIsolated,
						   row.encounterBeat, row.encounterEligible, row.encounterVictories,
						   row.encounterScalars );
			feedU64( static_cast<uint64_t>( row.inputWords[5] ) ); // level
			for ( size_t k = 0u; k < 4u; ++k ) {
				feedU64( static_cast<uint64_t>( row.rootWords[k] ) );
				feedU64( static_cast<uint64_t>( row.gaitWords[k] ) );
			}
		}

		Sha256HexDigest out{};
		out.bytes = ctx.finalize();
		return out;
	}

	// Serializes a ParsedOrtpTape into the exact binary ORTP v4 layout + 32-byte SHA-256 seal.
	[[nodiscard]] static std::vector<uint8_t> serializeOrtpTape( const ParsedOrtpTape& tape ) {
		const size_t ticks = tape.rows.size();
		const size_t bodyBytes = kOrtpHeaderBytes + ticks * kOrtpRowBytes;
		std::vector<uint8_t> out( bodyBytes + kOrtpSealBytes, 0u );

		// Header [0..16): magic "ORTP", version=4, lane, reserved=0, rate, ticks
		detail::writeLe32( out.data() + 0u, kOrtpMagic );
		out[4] = kOrtpVersion;
		out[5] = tape.lane;
		detail::writeLe16( out.data() + 6u, 0u );
		detail::writeLe32( out.data() + 8u, tape.sampleRateHz );
		detail::writeLe32( out.data() + 12u, static_cast<uint32_t>( ticks ) );

		// Hex digests at [16..80), [80..144), [144..208)
		const std::string buildHex = tape.buildDigest.toHex();
		const std::string shotHex = tape.shotDigest.toHex();
		const std::string assetsHex = tape.assetsJsonDigest.toHex();
		std::memcpy( out.data() + 16u, buildHex.data(), 64u );
		std::memcpy( out.data() + 80u, shotHex.data(), 64u );
		std::memcpy( out.data() + 144u, assetsHex.data(), 64u );

		// Initial 4x u64 at [208..240)
		for ( size_t i = 0u; i < 4u; ++i )
			detail::writeLe64( out.data() + 208u + i * 8u, tape.initialHeaderWords[i] );

		// Initial encounter <QQibbBBi9I> (64 bytes) at [240..304)
		auto packEncounter = []( uint8_t* dst, const uint64_t u64Fields[2], int32_t token, int8_t type,
								 int8_t isolated, uint8_t beat, uint8_t eligible, int32_t victories,
								 const uint32_t scalars[9] ) noexcept {
			detail::writeLe64( dst + 0u, u64Fields[0] );
			detail::writeLe64( dst + 8u, u64Fields[1] );
			detail::writeLeI32( dst + 16u, token );
			dst[20] = static_cast<uint8_t>( type );
			dst[21] = static_cast<uint8_t>( isolated );
			dst[22] = beat;
			dst[23] = eligible;
			detail::writeLeI32( dst + 24u, victories );
			for ( size_t k = 0u; k < 9u; ++k )
				detail::writeLe32( dst + 28u + k * 4u, scalars[k] );
		};
		packEncounter( out.data() + 240u, tape.initialEncounter.u64Fields, tape.initialEncounter.token,
					   tape.initialEncounter.type, tape.initialEncounter.isolated, tape.initialEncounter.beat,
					   tape.initialEncounter.eligible, tape.initialEncounter.victories,
					   tape.initialEncounter.scalars );

		// Tick rows (168 bytes each)
		for ( size_t i = 0u; i < ticks; ++i ) {
			uint8_t* rowPtr = out.data() + kOrtpHeaderBytes + i * kOrtpRowBytes;
			const auto& r = tape.rows[i];
			for ( size_t k = 0u; k < 6u; ++k )
				detail::writeLe32( rowPtr + k * 4u, r.inputWords[k] );
			for ( size_t k = 0u; k < 6u; ++k )
				rowPtr[24u + k] = static_cast<uint8_t>( r.flags[k] );
			detail::writeLeI32( rowPtr + 30u, r.answers );
			for ( size_t k = 0u; k < 4u; ++k )
				detail::writeLe32( rowPtr + 34u + k * 4u, r.rootWords[k] );
			for ( size_t k = 0u; k < 4u; ++k )
				detail::writeLe32( rowPtr + 50u + k * 4u, r.gaitWords[k] );
			detail::writeLe64( rowPtr + 66u, r.motorHash );
			detail::writeLe64( rowPtr + 74u, r.witnessHash );
			detail::writeLe64( rowPtr + 82u, r.commandStamp );
			detail::writeLe64( rowPtr + 90u, r.poseHash );
			packEncounter( rowPtr + 98u, r.encounterU64, r.encounterToken, r.encounterType, r.encounterIsolated,
						   r.encounterBeat, r.encounterEligible, r.encounterVictories, r.encounterScalars );
			rowPtr[162] = r.parryFlag;
			rowPtr[163] = r.focusFlag;
			detail::writeLe32( rowPtr + 164u, r.actionBits );
		}

		// Trailing 32-byte raw SHA-256 seal over [0 .. bodyBytes)
		const auto seal = detail::computeSha256( std::span<const uint8_t>( out.data(), bodyBytes ) );
		std::memcpy( out.data() + bodyBytes, seal.bytes.data(), kOrtpSealBytes );
		return out;
	}

	// Parses and cryptographically verifies a binary ORTP v4 input tape.
	[[nodiscard]] DiagnosticResult<ParsedOrtpTape>
	parseAndVerifyOrtpTape( std::span<const uint8_t> data ) const {
		if ( data.size() < kOrtpHeaderBytes + kOrtpRowBytes + kOrtpSealBytes ) {
			return diagErr<ParsedOrtpTape>( DiagnosticStatus::TapeSealInvalid, "ortp",
											"tape shorter than minimum header+row+seal size" );
		}
		const size_t bodyLen = data.size() - kOrtpSealBytes;
		const auto expectedSeal = detail::computeSha256( data.subspan( 0u, bodyLen ) );
		if ( std::memcmp( expectedSeal.bytes.data(), data.data() + bodyLen, kOrtpSealBytes ) != 0 ) {
			return diagErr<ParsedOrtpTape>( DiagnosticStatus::TapeSealInvalid, "ortp",
											"trailing SHA-256 tape seal mismatch" );
		}

		const uint32_t magic = detail::readLe32( data.data() );
		const uint8_t version = data[4];
		const uint8_t lane = data[5];
		const uint16_t reserved = detail::readLe16( data.data() + 6u );
		const uint32_t rate = detail::readLe32( data.data() + 8u );
		const uint32_t ticks = detail::readLe32( data.data() + 12u );
		if ( magic != kOrtpMagic || version != kOrtpVersion || reserved != 0u || rate != cfg_.tapeSampleRateHz ||
			 ticks == 0u || ticks > cfg_.maxTapeTicks ||
			 data.size() != kOrtpHeaderBytes + static_cast<size_t>( ticks ) * kOrtpRowBytes + kOrtpSealBytes ) {
			return diagErr<ParsedOrtpTape>( DiagnosticStatus::ParseError, "ortp.header",
											"invalid ORTP header fields or byte length" );
		}

		const auto buildOpt = Sha256HexDigest::fromLowerHex(
			std::string_view( reinterpret_cast<const char*>( data.data() + 16u ), 64u ) );
		const auto shotOpt = Sha256HexDigest::fromLowerHex(
			std::string_view( reinterpret_cast<const char*>( data.data() + 80u ), 64u ) );
		const auto assetsOpt = Sha256HexDigest::fromLowerHex(
			std::string_view( reinterpret_cast<const char*>( data.data() + 144u ), 64u ) );
		if ( !buildOpt || !shotOpt || !assetsOpt ) {
			return diagErr<ParsedOrtpTape>( DiagnosticStatus::ParseError, "ortp.header",
											"invalid build, shot, or assets SHA-256 hex in tape header" );
		}

		ParsedOrtpTape tape{};
		tape.lane = lane;
		tape.sampleRateHz = rate;
		tape.tickCount = ticks;
		tape.buildDigest = *buildOpt;
		tape.shotDigest = *shotOpt;
		tape.assetsJsonDigest = *assetsOpt;
		tape.tapeSha256 = detail::computeSha256( data );

		for ( size_t i = 0u; i < 4u; ++i )
			tape.initialHeaderWords[i] = detail::readLe64( data.data() + 208u + i * 8u );

		auto unpackEncounter = []( const uint8_t* src, uint64_t u64Fields[2], int32_t& token, int8_t& type,
								   int8_t& isolated, uint8_t& beat, uint8_t& eligible, int32_t& victories,
								   uint32_t scalars[9] ) noexcept {
			u64Fields[0] = detail::readLe64( src + 0u );
			u64Fields[1] = detail::readLe64( src + 8u );
			token = detail::readLeI32( src + 16u );
			type = static_cast<int8_t>( src[20] );
			isolated = static_cast<int8_t>( src[21] );
			beat = src[22];
			eligible = src[23];
			victories = detail::readLeI32( src + 24u );
			for ( size_t k = 0u; k < 9u; ++k )
				scalars[k] = detail::readLe32( src + 28u + k * 4u );
		};
		unpackEncounter( data.data() + 240u, tape.initialEncounter.u64Fields, tape.initialEncounter.token,
						 tape.initialEncounter.type, tape.initialEncounter.isolated, tape.initialEncounter.beat,
						 tape.initialEncounter.eligible, tape.initialEncounter.victories,
						 tape.initialEncounter.scalars );

		tape.rows.resize( ticks );
		const uint64_t startTick = tape.initialHeaderWords[0];
		for ( uint32_t i = 0u; i < ticks; ++i ) {
			const uint8_t* rowPtr = data.data() + kOrtpHeaderBytes + static_cast<size_t>( i ) * kOrtpRowBytes;
			OrtpTickRow& r = tape.rows[i];
			for ( size_t k = 0u; k < 6u; ++k )
				r.inputWords[k] = detail::readLe32( rowPtr + k * 4u );
			for ( size_t k = 0u; k < 6u; ++k )
				r.flags[k] = static_cast<int8_t>( rowPtr[24u + k] );
			r.answers = detail::readLeI32( rowPtr + 30u );
			for ( size_t k = 0u; k < 4u; ++k )
				r.rootWords[k] = detail::readLe32( rowPtr + 34u + k * 4u );
			for ( size_t k = 0u; k < 4u; ++k )
				r.gaitWords[k] = detail::readLe32( rowPtr + 50u + k * 4u );
			r.motorHash = detail::readLe64( rowPtr + 66u );
			r.witnessHash = detail::readLe64( rowPtr + 74u );
			r.commandStamp = detail::readLe64( rowPtr + 82u );
			r.poseHash = detail::readLe64( rowPtr + 90u );
			unpackEncounter( rowPtr + 98u, r.encounterU64, r.encounterToken, r.encounterType, r.encounterIsolated,
							 r.encounterBeat, r.encounterEligible, r.encounterVictories, r.encounterScalars );
			r.parryFlag = rowPtr[162];
			r.focusFlag = rowPtr[163];
			r.actionBits = detail::readLe32( rowPtr + 164u );

			if ( r.parryFlag > 1u || r.focusFlag > 1u || ( r.actionBits & 0xF000F000u ) != 0u ) {
				return diagErr<ParsedOrtpTape>( DiagnosticStatus::StateTraceParityMismatch, "ortp.row",
												"invalid parry, focus, or action bits at tick " +
													std::to_string( startTick + i ) );
			}
			const uint64_t expectedCmd = r.computeCommandStamp( startTick + i );
			if ( expectedCmd != r.commandStamp ) {
				return diagErr<ParsedOrtpTape>( DiagnosticStatus::StateTraceParityMismatch, "ortp.row",
												"FNV-1a command stamp mismatch at tick " +
													std::to_string( startTick + i ) );
			}
		}

		tape.computedStateTraceDigest = computeStateTraceDigest( tape );
		return diagOk<ParsedOrtpTape>( std::move( tape ) );
	}

	// Binds source capture, replay capture, and ORTP input tape; verifies state-trace
	// digest parity and optionally proves a re-sealed forged shot origin is rejected.
	[[nodiscard]] ReplayParityReport auditReplayParity( std::span<const uint8_t> tapeBytes,
														const ReplayParityDescriptor& source,
														const ReplayParityDescriptor& replay,
														bool runForgedOriginControl = true ) const {
		auto checkBinding = [&]( std::span<const uint8_t> bytes ) -> ReplayParityReport {
			ReplayParityReport rep{};
			auto parsedRes = parseAndVerifyOrtpTape( bytes );
			if ( !parsedRes ) {
				rep.status = parsedRes.error().status;
				rep.detail = parsedRes.error().message;
				return rep;
			}
			const auto& tape = parsedRes.value();
			if ( !( tape.buildDigest == source.buildDigest ) || !( source.buildDigest == replay.buildDigest ) ) {
				rep.status = DiagnosticStatus::DigestMismatch;
				rep.detail = "recording build digest disagrees across tape, source, and replay";
				return rep;
			}
			if ( !( tape.shotDigest == source.shotDigest ) ) {
				rep.status = DiagnosticStatus::TapeOriginMismatch;
				rep.detail = "false recording shot origin in tape header";
				return rep;
			}
			if ( source.shotDigest == replay.shotDigest ) {
				rep.status = DiagnosticStatus::InvalidArgument;
				rep.detail = "source and replay must come from distinct launches";
				return rep;
			}
			if ( !( source.assetsJsonDigest == replay.assetsJsonDigest ) ||
				 !( tape.assetsJsonDigest == source.assetsJsonDigest ) ) {
				rep.status = DiagnosticStatus::DigestMismatch;
				rep.detail = "asset inventory digest differs between tape, source, and replay";
				return rep;
			}
			if ( source.gpuName != replay.gpuName || source.rayMode != replay.rayMode ||
				 source.lightingMode != replay.lightingMode || source.viewMode != replay.viewMode ||
				 source.width != replay.width || source.height != replay.height || source.samples != replay.samples ||
				 source.unculled != replay.unculled ||
				 std::abs( source.exposureCompensation - replay.exposureCompensation ) > 1e-6 ) {
				rep.status = DiagnosticStatus::StateTraceParityMismatch;
				rep.detail = "device, backend, dimensions, or render settings differ between source and replay";
				return rep;
			}
			if ( source.pictures != replay.pictures || source.startTick != replay.startTick ||
				 source.inputTicks != replay.inputTicks || tape.initialHeaderWords[0] != source.startTick ||
				 tape.tickCount != source.inputTicks ) {
				rep.status = DiagnosticStatus::TruncatedTrackDetected;
				rep.detail = "tick range or frame count differs between tape, source, and replay";
				return rep;
			}
			if ( !( source.stampsDigest == replay.stampsDigest ) ||
				 !( tape.computedStateTraceDigest == source.stampsDigest ) ) {
				rep.status = DiagnosticStatus::StateTraceParityMismatch;
				rep.detail = "state-trace SHA-256 digest differs between tape, source, and replay";
				return rep;
			}

			rep.passed = true;
			rep.verifiedTicks = tape.tickCount;
			rep.tapeSha256 = tape.tapeSha256;
			rep.stateTraceDigest = tape.computedStateTraceDigest;
			rep.status = DiagnosticStatus::Ok;
			return rep;
		};

		ReplayParityReport report = checkBinding( tapeBytes );
		if ( !report.passed || !runForgedOriginControl )
			return report;

		// Negative control: overwrite source shot ID with valid replay shot ID and re-seal.
		std::vector<uint8_t> forged( tapeBytes.begin(), tapeBytes.end() );
		const std::string replayShotHex = replay.shotDigest.toHex();
		std::memcpy( forged.data() + 80u, replayShotHex.data(), 64u );
		const size_t bodyLen = forged.size() - kOrtpSealBytes;
		const auto newSeal = detail::computeSha256( std::span<const uint8_t>( forged.data(), bodyLen ) );
		std::memcpy( forged.data() + bodyLen, newSeal.bytes.data(), kOrtpSealBytes );

		const ReplayParityReport forgedRep = checkBinding( forged );
		if ( forgedRep.passed || forgedRep.status != DiagnosticStatus::TapeOriginMismatch ) {
			report.passed = false;
			report.status = DiagnosticStatus::TapeOriginMismatch;
			report.detail = "failed forged-origin negative control";
			return report;
		}
		report.rejectedForgedOrigin = true;
		return report;
	}
};

// ============================================================================
// 3. VisualRegressionMetrics
//    Rec.709 / ACEScg luma, PSNR, SSIM, P99/max delta, signed side-diff,
//    spatial outlier detection, motion-compensated 2nd-difference temporal
//    flicker mean(|I(t-1)-2I(t)+I(t+1)|)/sqrt(6) + RMS gradient edge energy,
//    and strict RFC 8259 JSON / Markdown A/B scorecards.
// ============================================================================

class VisualRegressionMetrics {
	CaptureProofAndVisualRegressionConfig cfg_{};

	[[nodiscard]] std::vector<double> extractLumaU8( const ImageViewU8& img, const RectI& roi,
													 ColorSpace cs ) const {
		std::vector<double> luma( static_cast<size_t>( roi.width ) * static_cast<size_t>( roi.height ), 0.0 );
		const uint32_t ch = img.channels();
		for ( uint32_t y = 0u; y < roi.height; ++y ) {
			const uint8_t* row = img.data + static_cast<size_t>( roi.y + y ) * img.strideBytes +
								 static_cast<size_t>( roi.x ) * ch;
			double* dst = luma.data() + static_cast<size_t>( y ) * roi.width;
			for ( uint32_t x = 0u; x < roi.width; ++x ) {
				const uint8_t* px = row + static_cast<size_t>( x ) * ch;
				dst[x] = computeLuma( static_cast<double>( px[0] ), static_cast<double>( px[1] ),
									  static_cast<double>( px[2] ), cs );
			}
		}
		return luma;
	}

	[[nodiscard]] double computeWindowedSsim( std::span<const double> refLuma, std::span<const double> candLuma,
											  uint32_t w, uint32_t h, double dynamicRange ) const noexcept {
		if ( w == 0u || h == 0u )
			return 0.0;
		const double c1 = ( cfg_.ssimK1 * dynamicRange ) * ( cfg_.ssimK1 * dynamicRange );
		const double c2 = ( cfg_.ssimK2 * dynamicRange ) * ( cfg_.ssimK2 * dynamicRange );
		const uint32_t radius = cfg_.ssimWindowRadius;

		// Build 2D summed-area tables for O(1) local window mean/variance/covariance.
		const size_t satW = static_cast<size_t>( w ) + 1u;
		const size_t satH = static_cast<size_t>( h ) + 1u;
		const size_t satN = satW * satH;
		std::vector<double> sumA( satN, 0.0 );
		std::vector<double> sumB( satN, 0.0 );
		std::vector<double> sumAA( satN, 0.0 );
		std::vector<double> sumBB( satN, 0.0 );
		std::vector<double> sumAB( satN, 0.0 );

		for ( uint32_t y = 0u; y < h; ++y ) {
			double rowA = 0.0;
			double rowB = 0.0;
			double rowAA = 0.0;
			double rowBB = 0.0;
			double rowAB = 0.0;
			for ( uint32_t x = 0u; x < w; ++x ) {
				const double a = refLuma[static_cast<size_t>( y ) * w + x];
				const double b = candLuma[static_cast<size_t>( y ) * w + x];
				rowA += a;
				rowB += b;
				rowAA += a * a;
				rowBB += b * b;
				rowAB += a * b;
				const size_t dstIdx = static_cast<size_t>( y + 1u ) * satW + ( x + 1u );
				const size_t upIdx = static_cast<size_t>( y ) * satW + ( x + 1u );
				sumA[dstIdx] = sumA[upIdx] + rowA;
				sumB[dstIdx] = sumB[upIdx] + rowB;
				sumAA[dstIdx] = sumAA[upIdx] + rowAA;
				sumBB[dstIdx] = sumBB[upIdx] + rowBB;
				sumAB[dstIdx] = sumAB[upIdx] + rowAB;
			}
		}

		auto rectSum = [&]( const std::vector<double>& sat, uint32_t x0, uint32_t y0, uint32_t x1,
							uint32_t y1 ) noexcept -> double {
			return sat[static_cast<size_t>( y1 ) * satW + x1] - sat[static_cast<size_t>( y0 ) * satW + x1] -
				   sat[static_cast<size_t>( y1 ) * satW + x0] + sat[static_cast<size_t>( y0 ) * satW + x0];
		};

		double ssimTotal = 0.0;
		const uint64_t totalPixels = static_cast<uint64_t>( w ) * static_cast<uint64_t>( h );
		for ( uint32_t y = 0u; y < h; ++y ) {
			const uint32_t y0 = ( y > radius ) ? ( y - radius ) : 0u;
			const uint32_t y1 = std::min( h, y + radius + 1u );
			for ( uint32_t x = 0u; x < w; ++x ) {
				const uint32_t x0 = ( x > radius ) ? ( x - radius ) : 0u;
				const uint32_t x1 = std::min( w, x + radius + 1u );
				const double invN = 1.0 / static_cast<double>( ( x1 - x0 ) * ( y1 - y0 ) );
				const double muA = rectSum( sumA, x0, y0, x1, y1 ) * invN;
				const double muB = rectSum( sumB, x0, y0, x1, y1 ) * invN;
				const double varA = std::max( 0.0, rectSum( sumAA, x0, y0, x1, y1 ) * invN - muA * muA );
				const double varB = std::max( 0.0, rectSum( sumBB, x0, y0, x1, y1 ) * invN - muB * muB );
				const double covAB = rectSum( sumAB, x0, y0, x1, y1 ) * invN - muA * muB;
				const double num = ( 2.0 * muA * muB + c1 ) * ( 2.0 * covAB + c2 );
				const double den = ( muA * muA + muB * muB + c1 ) * ( varA + varB + c2 );
				ssimTotal += ( den > 0.0 ) ? ( num / den ) : 1.0;
			}
		}
		return ssimTotal / static_cast<double>( totalPixels );
	}

public:
	VisualRegressionMetrics() = default;
	explicit VisualRegressionMetrics( CaptureProofAndVisualRegressionConfig cfg ) noexcept
		: cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const CaptureProofAndVisualRegressionConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static constexpr double computeLuma( double r, double g, double b, ColorSpace cs ) noexcept {
		const auto& w = ( cs == ColorSpace::AcesCg ) ? kAcesCgLumaWeights : kRec709LumaWeights;
		return w[0] * r + w[1] * g + w[2] * b;
	}

	// Shared RMS gradient edge energy: sqrt(mean(gx^2 + gy^2)) on luma plane,
	// plus optional mean horizontal |dx| (guards against detail loss via blur).
	[[nodiscard]] static double computeEdgeEnergyRms( std::span<const double> luma, uint32_t width,
													  uint32_t height,
													  double* outMeanHorizGradAbs = nullptr ) noexcept {
		if ( width < 2u || height < 2u || luma.size() < static_cast<size_t>( width ) * height ) {
			if ( outMeanHorizGradAbs != nullptr )
				*outMeanHorizGradAbs = 0.0;
			return 0.0;
		}
		double sumGradSq = 0.0;
		uint64_t gradCount = 0u;
		double sumHorizAbs = 0.0;
		uint64_t horizCount = 0u;

		for ( uint32_t y = 0u; y < height; ++y ) {
			const size_t rowBase = static_cast<size_t>( y ) * width;
			for ( uint32_t x = 0u; x + 1u < width; ++x ) {
				sumHorizAbs += std::abs( luma[rowBase + x + 1u] - luma[rowBase + x] );
				++horizCount;
			}
		}

		if ( width >= 3u && height >= 3u ) {
			for ( uint32_t y = 1u; y + 1u < height; ++y ) {
				const size_t prevRow = static_cast<size_t>( y - 1u ) * width;
				const size_t curRow = static_cast<size_t>( y ) * width;
				const size_t nextRow = static_cast<size_t>( y + 1u ) * width;
				for ( uint32_t x = 1u; x + 1u < width; ++x ) {
					const double gx = 0.5 * ( luma[curRow + x + 1u] - luma[curRow + x - 1u] );
					const double gy = 0.5 * ( luma[nextRow + x] - luma[prevRow + x] );
					sumGradSq += gx * gx + gy * gy;
					++gradCount;
				}
			}
		} else {
			for ( uint32_t y = 0u; y + 1u < height; ++y ) {
				for ( uint32_t x = 0u; x + 1u < width; ++x ) {
					const size_t i = static_cast<size_t>( y ) * width + x;
					const double gx = luma[i + 1u] - luma[i];
					const double gy = luma[i + width] - luma[i];
					sumGradSq += gx * gx + gy * gy;
					++gradCount;
				}
			}
		}

		if ( outMeanHorizGradAbs != nullptr )
			*outMeanHorizGradAbs = ( horizCount > 0u ) ? ( sumHorizAbs / static_cast<double>( horizCount ) ) : 0.0;
		return ( gradCount > 0u ) ? std::sqrt( sumGradSq / static_cast<double>( gradCount ) ) : 0.0;
	}

	// Full 8-bit RGB/RGBA A/B comparison: histogram, signed side-diff, P95/P99/max,
	// MSE/RMSE/PSNR, windowed SSIM, and RMS gradient edge energy ratio.
	[[nodiscard]] DiagnosticResult<VisualMetricsResult>
	compareImages( const ImageViewU8& reference, const ImageViewU8& candidate,
				   std::optional<RectI> roiOpt = std::nullopt,
				   std::optional<ColorSpace> csOverride = std::nullopt ) const {
		if ( !reference.valid() || !candidate.valid() || reference.width != candidate.width ||
			 reference.height != candidate.height ) {
			return diagErr<VisualMetricsResult>( DiagnosticStatus::InvalidArgument, "compareImages",
												 "invalid or mismatched image views" );
		}
		const RectI roi = detail::resolveRoi( reference.width, reference.height, roiOpt );
		if ( !detail::validateRoi( reference.width, reference.height, roi ) ) {
			return diagErr<VisualMetricsResult>( DiagnosticStatus::InvalidArgument, "compareImages",
												 "ROI out of image bounds" );
		}

		const ColorSpace cs = csOverride.value_or( cfg_.defaultColorSpace );
		const uint32_t chRef = reference.channels();
		const uint32_t chCand = candidate.channels();

		std::array<uint64_t, 256> pixelMaxHist{};
		std::array<uint64_t, 256> channelAbsHist{};
		uint64_t totalAbsRgb = 0u;
		int64_t totalSignedRgb = 0;
		double sumSqRgb = 0.0;
		uint32_t peakDelta = 0u;
		uint32_t firstMaxX = roi.x;
		uint32_t firstMaxY = roi.y;

		for ( uint32_t y = 0u; y < roi.height; ++y ) {
			const uint8_t* rowR = reference.data + static_cast<size_t>( roi.y + y ) * reference.strideBytes +
								  static_cast<size_t>( roi.x ) * chRef;
			const uint8_t* rowC = candidate.data + static_cast<size_t>( roi.y + y ) * candidate.strideBytes +
								  static_cast<size_t>( roi.x ) * chCand;
			for ( uint32_t x = 0u; x < roi.width; ++x ) {
				const uint8_t* pR = rowR + static_cast<size_t>( x ) * chRef;
				const uint8_t* pC = rowC + static_cast<size_t>( x ) * chCand;
				uint32_t pixMax = 0u;
				for ( uint32_t c = 0u; c < 3u; ++c ) {
					const int32_t sdiff = static_cast<int32_t>( pC[c] ) - static_cast<int32_t>( pR[c] );
					const uint32_t adiff = static_cast<uint32_t>( sdiff < 0 ? -sdiff : sdiff );
					totalSignedRgb += sdiff;
					totalAbsRgb += adiff;
					sumSqRgb += static_cast<double>( adiff * adiff );
					++channelAbsHist[adiff];
					if ( adiff > pixMax )
						pixMax = adiff;
				}
				++pixelMaxHist[pixMax];
				if ( pixMax > peakDelta ) {
					peakDelta = pixMax;
					firstMaxX = roi.x + x;
					firstMaxY = roi.y + y;
				}
			}
		}

		const uint64_t pixCount = static_cast<uint64_t>( roi.width ) * static_cast<uint64_t>( roi.height );
		const uint64_t chanCount = pixCount * 3u;

		auto percentileFromHist = [&]( double frac ) noexcept -> double {
			const uint64_t target =
				std::min<uint64_t>( chanCount - 1u, static_cast<uint64_t>( frac * static_cast<double>( chanCount ) ) );
			uint64_t acc = 0u;
			for ( uint32_t d = 0u; d < 256u; ++d ) {
				acc += channelAbsHist[d];
				if ( acc > target )
					return static_cast<double>( d );
			}
			return 255.0;
		};

		const auto refLuma = extractLumaU8( reference, roi, cs );
		const auto candLuma = extractLumaU8( candidate, roi, cs );
		double signedLumaSum = 0.0;
		for ( size_t i = 0u; i < refLuma.size(); ++i )
			signedLumaSum += candLuma[i] - refLuma[i];

		VisualMetricsResult res{};
		res.pixelCount = pixCount;
		res.changedPixels = pixCount - pixelMaxHist[0];
		for ( uint32_t d = 2u; d < 256u; ++d )
			res.pixelsAbove1 += pixelMaxHist[d];
		for ( uint32_t d = 5u; d < 256u; ++d )
			res.pixelsAbove4 += pixelMaxHist[d];
		for ( uint32_t d = 17u; d < 256u; ++d )
			res.pixelsAbove16 += pixelMaxHist[d];
		res.meanAbsRgbDelta = static_cast<double>( totalAbsRgb ) / static_cast<double>( chanCount );
		res.meanSignedRgbDelta = static_cast<double>( totalSignedRgb ) / static_cast<double>( chanCount );
		res.meanSignedLumaDelta = signedLumaSum / static_cast<double>( pixCount );
		res.p95ChannelDelta = percentileFromHist( 0.95 );
		res.p99ChannelDelta = percentileFromHist( 0.99 );
		res.maxChannelDelta = static_cast<double>( peakDelta );
		res.firstMaxX = firstMaxX;
		res.firstMaxY = firstMaxY;
		res.mse = sumSqRgb / static_cast<double>( chanCount );
		res.rmse = std::sqrt( res.mse );
		res.psnrDb = ( res.mse <= 1e-18 ) ? kPsnrExactMatchDb : ( 10.0 * std::log10( ( 255.0 * 255.0 ) / res.mse ) );
		res.ssim = computeWindowedSsim( refLuma, candLuma, roi.width, roi.height, 255.0 );
		res.refEdgeEnergyRms = computeEdgeEnergyRms( refLuma, roi.width, roi.height );
		res.candEdgeEnergyRms = computeEdgeEnergyRms( candLuma, roi.width, roi.height );
		res.edgeEnergyRatio = ( res.refEdgeEnergyRms > 1e-9 ) ? ( res.candEdgeEnergyRms / res.refEdgeEnergyRms ) : 1.0;

		res.passed = ( res.psnrDb >= cfg_.psnrPassDb ) && ( res.ssim >= cfg_.ssimPassThreshold ) &&
					 ( res.p99ChannelDelta <= cfg_.maxP99DeltaCode ) &&
					 ( res.maxChannelDelta <= static_cast<double>( cfg_.maxPeakDeltaCode ) ) &&
					 ( res.edgeEnergyRatio >= cfg_.minEdgeEnergyRatio );
		return diagOk<VisualMetricsResult>( res );
	}

	// Linear HDR float32 RGB comparison (Rec.709 or ACEScg luma).
	[[nodiscard]] DiagnosticResult<VisualMetricsResult>
	compareImagesF32( const ImageViewF32& reference, const ImageViewF32& candidate,
					  std::optional<RectI> roiOpt = std::nullopt,
					  std::optional<ColorSpace> csOverride = std::nullopt, double peakValue = 1.0 ) const {
		if ( !reference.valid() || !candidate.valid() || reference.width != candidate.width ||
			 reference.height != candidate.height || !std::isfinite( peakValue ) || peakValue <= 0.0 ) {
			return diagErr<VisualMetricsResult>( DiagnosticStatus::InvalidArgument, "compareImagesF32",
												 "invalid float32 image views or peakValue" );
		}
		const RectI roi = detail::resolveRoi( reference.width, reference.height, roiOpt );
		if ( !detail::validateRoi( reference.width, reference.height, roi ) ) {
			return diagErr<VisualMetricsResult>( DiagnosticStatus::InvalidArgument, "compareImagesF32",
												 "ROI out of bounds" );
		}
		const ColorSpace cs = csOverride.value_or( cfg_.defaultColorSpace );
		const uint64_t pixCount = static_cast<uint64_t>( roi.width ) * static_cast<uint64_t>( roi.height );
		std::vector<double> refLuma( static_cast<size_t>( pixCount ), 0.0 );
		std::vector<double> candLuma( static_cast<size_t>( pixCount ), 0.0 );
		std::vector<double> chanDeltas;
		chanDeltas.reserve( static_cast<size_t>( pixCount * 3u ) );

		double sumAbs = 0.0;
		double sumSigned = 0.0;
		double sumSignedLuma = 0.0;
		double sumSq = 0.0;
		double peakDelta = 0.0;
		uint64_t changed = 0u;
		uint32_t firstMaxX = roi.x;
		uint32_t firstMaxY = roi.y;

		for ( uint32_t y = 0u; y < roi.height; ++y ) {
			const float* rowR = reference.data + static_cast<size_t>( roi.y + y ) * reference.strideFloats +
								static_cast<size_t>( roi.x ) * 3u;
			const float* rowC = candidate.data + static_cast<size_t>( roi.y + y ) * candidate.strideFloats +
								static_cast<size_t>( roi.x ) * 3u;
			for ( uint32_t x = 0u; x < roi.width; ++x ) {
				const float* pR = rowR + static_cast<size_t>( x ) * 3u;
				const float* pC = rowC + static_cast<size_t>( x ) * 3u;
				double pixMax = 0.0;
				for ( uint32_t c = 0u; c < 3u; ++c ) {
					if ( !std::isfinite( pR[c] ) || !std::isfinite( pC[c] ) ) {
						return diagErr<VisualMetricsResult>( DiagnosticStatus::InvalidArgument, "compareImagesF32",
															 "non-finite pixel value encountered" );
					}
					const double sdiff = static_cast<double>( pC[c] ) - static_cast<double>( pR[c] );
					const double adiff = std::abs( sdiff );
					sumSigned += sdiff;
					sumAbs += adiff;
					sumSq += adiff * adiff;
					chanDeltas.push_back( adiff );
					if ( adiff > pixMax )
						pixMax = adiff;
				}
				if ( pixMax > 0.0 )
					++changed;
				if ( pixMax > peakDelta ) {
					peakDelta = pixMax;
					firstMaxX = roi.x + x;
					firstMaxY = roi.y + y;
				}
				const size_t idx = static_cast<size_t>( y ) * roi.width + x;
				refLuma[idx] = computeLuma( pR[0], pR[1], pR[2], cs );
				candLuma[idx] = computeLuma( pC[0], pC[1], pC[2], cs );
				sumSignedLuma += candLuma[idx] - refLuma[idx];
			}
		}

		std::sort( chanDeltas.begin(), chanDeltas.end() );
		const size_t nChan = chanDeltas.size();
		VisualMetricsResult res{};
		res.pixelCount = pixCount;
		res.changedPixels = changed;
		res.meanAbsRgbDelta = sumAbs / static_cast<double>( nChan );
		res.meanSignedRgbDelta = sumSigned / static_cast<double>( nChan );
		res.meanSignedLumaDelta = sumSignedLuma / static_cast<double>( pixCount );
		res.p95ChannelDelta = chanDeltas[std::min( nChan - 1u, static_cast<size_t>( 0.95 * double( nChan ) ) )];
		res.p99ChannelDelta = chanDeltas[std::min( nChan - 1u, static_cast<size_t>( 0.99 * double( nChan ) ) )];
		res.maxChannelDelta = peakDelta;
		res.firstMaxX = firstMaxX;
		res.firstMaxY = firstMaxY;
		res.mse = sumSq / static_cast<double>( nChan );
		res.rmse = std::sqrt( res.mse );
		res.psnrDb = ( res.mse <= 1e-18 ) ? kPsnrExactMatchDb
										  : ( 10.0 * std::log10( ( peakValue * peakValue ) / res.mse ) );
		res.ssim = computeWindowedSsim( refLuma, candLuma, roi.width, roi.height, peakValue );
		res.refEdgeEnergyRms = computeEdgeEnergyRms( refLuma, roi.width, roi.height );
		res.candEdgeEnergyRms = computeEdgeEnergyRms( candLuma, roi.width, roi.height );
		res.edgeEnergyRatio = ( res.refEdgeEnergyRms > 1e-9 ) ? ( res.candEdgeEnergyRms / res.refEdgeEnergyRms ) : 1.0;
		res.passed = ( res.psnrDb >= cfg_.psnrPassDb ) && ( res.ssim >= cfg_.ssimPassThreshold ) &&
					 ( res.edgeEnergyRatio >= cfg_.minEdgeEnergyRatio );
		return diagOk<VisualMetricsResult>( res );
	}

	// Spatial isolated bright-impulse / firefly outlier detector across a sequence.
	// Detects pixels where min(r,g,b) >= outlierMinChannelCode while the 4-connected
	// neighbor average < outlierMaxNeighborLumaCode (retaining broad lit surfaces).
	[[nodiscard]] DiagnosticResult<SpatialOutlierReport>
	detectSpatialOutliers( std::span<const ImageViewU8> frames, std::optional<RectI> roiOpt = std::nullopt,
						   uint64_t minDarkSupportPerFrame = 0u,
						   uint64_t minChromaticSupportPerFrame = 0u ) const {
		if ( frames.empty() ) {
			return diagErr<SpatialOutlierReport>( DiagnosticStatus::InvalidArgument, "detectSpatialOutliers",
												  "empty frame sequence" );
		}
		const uint32_t w0 = frames[0].width;
		const uint32_t h0 = frames[0].height;
		const RectI roi = detail::resolveRoi( w0, h0, roiOpt );
		if ( !detail::validateRoi( w0, h0, roi ) || roi.width < 3u || roi.height < 3u ) {
			return diagErr<SpatialOutlierReport>( DiagnosticStatus::InvalidArgument, "detectSpatialOutliers",
												  "ROI must be at least 3x3 within frame bounds" );
		}

		SpatialOutlierReport report{};
		report.perFrameOutliers.resize( frames.size(), 0u );

		for ( size_t f = 0u; f < frames.size(); ++f ) {
			const auto& img = frames[f];
			if ( !img.valid() || img.width != w0 || img.height != h0 ) {
				return diagErr<SpatialOutlierReport>( DiagnosticStatus::InvalidArgument, "detectSpatialOutliers",
													  "mismatched frame dimensions at index " + std::to_string( f ) );
			}
			const uint32_t ch = img.channels();
			uint64_t frameHits = 0u;
			uint64_t frameDark = 0u;
			uint64_t frameChroma = 0u;

			for ( uint32_t y = 1u; y + 1u < roi.height; ++y ) {
				const uint32_t gy = roi.y + y;
				const uint8_t* prevRow = img.data + static_cast<size_t>( gy - 1u ) * img.strideBytes;
				const uint8_t* curRow = img.data + static_cast<size_t>( gy ) * img.strideBytes;
				const uint8_t* nextRow = img.data + static_cast<size_t>( gy + 1u ) * img.strideBytes;

				for ( uint32_t x = 1u; x + 1u < roi.width; ++x ) {
					const uint32_t gx = roi.x + x;
					const uint8_t* p = curRow + static_cast<size_t>( gx ) * ch;
					const uint8_t r = p[0];
					const uint8_t g = p[1];
					const uint8_t b = p[2];
					++report.evaluatedPixels;

					const uint8_t maxC = std::max( { r, g, b } );
					const uint8_t minC = std::min( { r, g, b } );
					if ( maxC < 48u )
						++frameDark;
					if ( r > 35u && static_cast<uint32_t>( r ) > 2u * static_cast<uint32_t>( std::max( g, b ) ) )
						++frameChroma;
					if ( static_cast<uint32_t>( minC ) < cfg_.outlierMinChannelCode )
						continue;

					const uint8_t* pL = curRow + static_cast<size_t>( gx - 1u ) * ch;
					const uint8_t* pR = curRow + static_cast<size_t>( gx + 1u ) * ch;
					const uint8_t* pU = prevRow + static_cast<size_t>( gx ) * ch;
					const uint8_t* pD = nextRow + static_cast<size_t>( gx ) * ch;
					const double localMean =
						static_cast<double>( static_cast<uint32_t>( pL[0] ) + pL[1] + pL[2] + pR[0] + pR[1] + pR[2] +
											 pU[0] + pU[1] + pU[2] + pD[0] + pD[1] + pD[2] ) /
						12.0;
					if ( localMean >= cfg_.outlierMaxNeighborLumaCode )
						continue;

					++frameHits;
					const double selfMean = static_cast<double>( static_cast<uint32_t>( r ) + g + b ) / 3.0;
					const double contrast = selfMean - localMean;
					if ( !report.hasWorst || contrast > report.worst.contrastOverNeighbors ) {
						report.hasWorst = true;
						report.worst = SpatialOutlierSample{ contrast, static_cast<uint32_t>( f ), gx, gy,
															 { r, g, b } };
					}
				}
			}

			if ( frameDark < minDarkSupportPerFrame || frameChroma < minChromaticSupportPerFrame ) {
				return diagErr<SpatialOutlierReport>( DiagnosticStatus::EmptyOrBlankRegion, "detectSpatialOutliers",
													  "frame " + std::to_string( f ) +
														  " failed minimum scene support check" );
			}
			report.darkSupportPixels += frameDark;
			report.chromaticSupportPixels += frameChroma;
			report.perFrameOutliers[f] = frameHits;
			report.outlierCount += frameHits;
		}
		return diagOk<SpatialOutlierReport>( std::move( report ) );
	}

	// Motion-compensated 2nd-difference temporal flicker:
	//   flicker = mean( |I_comp(t-1) - 2*I(t) + I_comp(t+1)| ) / sqrt(6)
	// Paired with RMS gradient edge energy so blurring cannot masquerade as stability.
	// Uses explicit per-pixel motion vectors when provided, or block-matched motion
	// compensation within +/- flickerMotionSearchRadius otherwise.
	[[nodiscard]] DiagnosticResult<TemporalFlickerReport>
	computeTemporalFlicker( std::span<const ImageViewU8> frames,
							std::span<const std::span<const MotionVector2f>> prevFlows = {},
							std::span<const std::span<const MotionVector2f>> nextFlows = {},
							std::optional<RectI> roiOpt = std::nullopt,
							std::optional<ColorSpace> csOverride = std::nullopt ) const {
		if ( frames.size() < 3u ) {
			return diagErr<TemporalFlickerReport>( DiagnosticStatus::InvalidArgument, "computeTemporalFlicker",
												   "at least 3 consecutive frames are required" );
		}
		const uint32_t w0 = frames[0].width;
		const uint32_t h0 = frames[0].height;
		const RectI roi = detail::resolveRoi( w0, h0, roiOpt );
		if ( !detail::validateRoi( w0, h0, roi ) ) {
			return diagErr<TemporalFlickerReport>( DiagnosticStatus::InvalidArgument, "computeTemporalFlicker",
												   "ROI out of bounds" );
		}
		const ColorSpace cs = csOverride.value_or( cfg_.defaultColorSpace );
		const uint32_t rw = roi.width;
		const uint32_t rh = roi.height;
		const size_t fullPix = static_cast<size_t>( w0 ) * static_cast<size_t>( h0 );

		std::vector<std::vector<double>> lumaFrames( frames.size() );
		double edgeEnergySum = 0.0;
		double horizGradSum = 0.0;
		for ( size_t f = 0u; f < frames.size(); ++f ) {
			if ( !frames[f].valid() || frames[f].width != w0 || frames[f].height != h0 ) {
				return diagErr<TemporalFlickerReport>( DiagnosticStatus::InvalidArgument, "computeTemporalFlicker",
													   "mismatched frame dimensions at index " + std::to_string( f ) );
			}
			lumaFrames[f] = extractLumaU8( frames[f], roi, cs );
			double hGrad = 0.0;
			edgeEnergySum += computeEdgeEnergyRms( lumaFrames[f], rw, rh, &hGrad );
			horizGradSum += hGrad;
		}

		const bool useExplicitFlow = !prevFlows.empty() && !nextFlows.empty();
		if ( useExplicitFlow && ( prevFlows.size() != frames.size() || nextFlows.size() != frames.size() ) ) {
			return diagErr<TemporalFlickerReport>( DiagnosticStatus::InvalidArgument, "computeTemporalFlicker",
												   "flow vector array length must match frame count" );
		}

		const int32_t searchR = static_cast<int32_t>( cfg_.flickerMotionSearchRadius );
		std::vector<double> secondDiffs;
		secondDiffs.reserve( ( frames.size() - 2u ) * static_cast<size_t>( rw ) * static_cast<size_t>( rh ) );
		double sumAbs = 0.0;
		double sumSq = 0.0;
		double maxDiff = 0.0;

		for ( size_t t = 1u; t + 1u < frames.size(); ++t ) {
			const auto& prevL = lumaFrames[t - 1u];
			const auto& curL = lumaFrames[t];
			const auto& nextL = lumaFrames[t + 1u];

			if ( useExplicitFlow ) {
				const auto flowP = prevFlows[t];
				const auto flowN = nextFlows[t];
				if ( flowP.size() != fullPix || flowN.size() != fullPix ) {
					return diagErr<TemporalFlickerReport>( DiagnosticStatus::InvalidArgument,
														   "computeTemporalFlicker",
														   "motion vector buffer size mismatch" );
				}
				for ( uint32_t y = 0u; y < rh; ++y ) {
					for ( uint32_t x = 0u; x < rw; ++x ) {
						const size_t fullIdx = static_cast<size_t>( roi.y + y ) * w0 + ( roi.x + x );
						const double px = static_cast<double>( x ) + static_cast<double>( flowP[fullIdx].dx );
						const double py = static_cast<double>( y ) + static_cast<double>( flowP[fullIdx].dy );
						const double nx = static_cast<double>( x ) + static_cast<double>( flowN[fullIdx].dx );
						const double ny = static_cast<double>( y ) + static_cast<double>( flowN[fullIdx].dy );
						if ( px < 0.0 || py < 0.0 || px > static_cast<double>( rw - 1u ) ||
							 py > static_cast<double>( rh - 1u ) || nx < 0.0 || ny < 0.0 ||
							 nx > static_cast<double>( rw - 1u ) || ny > static_cast<double>( rh - 1u ) ) {
							continue;
						}
						const double iPrev = detail::sampleBilinear( prevL, rw, rh, px, py );
						const double iCur = curL[static_cast<size_t>( y ) * rw + x];
						const double iNext = detail::sampleBilinear( nextL, rw, rh, nx, ny );
						const double d2 = std::abs( iPrev - 2.0 * iCur + iNext );
						secondDiffs.push_back( d2 );
						sumAbs += d2;
						sumSq += d2 * d2;
						if ( d2 > maxDiff )
							maxDiff = d2;
					}
				}
			} else {
				// Automatic constant-velocity block-matched motion compensation within +/- searchR.
				// Finds translation (vx, vy) minimizing 3x3 SAD between prev(x - vx, y - vy) and
				// cur(x, y), then evaluates I_prev(x - vx, y - vy) - 2*I_cur(x, y) + I_next(x + vx, y + vy).
				const uint32_t margin = static_cast<uint32_t>( searchR + 1 );
				if ( rw <= 2u * margin || rh <= 2u * margin ) {
					for ( uint32_t y = 0u; y < rh; ++y ) {
						for ( uint32_t x = 0u; x < rw; ++x ) {
							const size_t idx = static_cast<size_t>( y ) * rw + x;
							const double d2 = std::abs( prevL[idx] - 2.0 * curL[idx] + nextL[idx] );
							secondDiffs.push_back( d2 );
							sumAbs += d2;
							sumSq += d2 * d2;
							if ( d2 > maxDiff )
								maxDiff = d2;
						}
					}
				} else {
					for ( uint32_t y = margin; y + margin < rh; ++y ) {
						for ( uint32_t x = margin; x + margin < rw; ++x ) {
							int32_t bestVx = 0;
							int32_t bestVy = 0;
							double bestCost = std::numeric_limits<double>::max();
							for ( int32_t vy = -searchR; vy <= searchR; ++vy ) {
								for ( int32_t vx = -searchR; vx <= searchR; ++vx ) {
									double cost = 0.0;
									for ( int32_t ky = -1; ky <= 1; ++ky ) {
										const size_t cy = static_cast<size_t>( static_cast<int32_t>( y ) + ky );
										const size_t py = static_cast<size_t>( static_cast<int32_t>( y ) + ky - vy );
										const size_t ny = static_cast<size_t>( static_cast<int32_t>( y ) + ky + vy );
										for ( int32_t kx = -1; kx <= 1; ++kx ) {
											const size_t cx = static_cast<size_t>( static_cast<int32_t>( x ) + kx );
											const size_t px =
												static_cast<size_t>( static_cast<int32_t>( x ) + kx - vx );
											const size_t nx =
												static_cast<size_t>( static_cast<int32_t>( x ) + kx + vx );
											const double cVal = curL[cy * rw + cx];
											cost += std::abs( prevL[py * rw + px] - cVal ) +
													std::abs( nextL[ny * rw + nx] - cVal );
										}
									}
									if ( cost < bestCost ) {
										bestCost = cost;
										bestVx = vx;
										bestVy = vy;
									}
								}
							}
							const size_t pIdx = static_cast<size_t>( static_cast<int32_t>( y ) - bestVy ) * rw +
												static_cast<size_t>( static_cast<int32_t>( x ) - bestVx );
							const size_t cIdx = static_cast<size_t>( y ) * rw + x;
							const size_t nIdx = static_cast<size_t>( static_cast<int32_t>( y ) + bestVy ) * rw +
												static_cast<size_t>( static_cast<int32_t>( x ) + bestVx );
							const double d2 = std::abs( prevL[pIdx] - 2.0 * curL[cIdx] + nextL[nIdx] );
							secondDiffs.push_back( d2 );
							sumAbs += d2;
							sumSq += d2 * d2;
							if ( d2 > maxDiff )
								maxDiff = d2;
						}
					}
				}
			}
		}

		TemporalFlickerReport rep{};
		rep.frameCount = static_cast<uint32_t>( frames.size() );
		rep.evaluatedTriplets = static_cast<uint32_t>( frames.size() - 2u );
		rep.validPixelSamples = static_cast<uint64_t>( secondDiffs.size() );
		rep.usedExplicitMotionVectors = useExplicitFlow;
		rep.meanEdgeEnergyRms = edgeEnergySum / static_cast<double>( frames.size() );
		rep.meanHorizontalGradAbs = horizGradSum / static_cast<double>( frames.size() );
		if ( !secondDiffs.empty() ) {
			std::sort( secondDiffs.begin(), secondDiffs.end() );
			rep.meanAbsSecondDiff = sumAbs / static_cast<double>( secondDiffs.size() );
			rep.normalizedFlickerIndex = rep.meanAbsSecondDiff / std::sqrt( 6.0 );
			rep.rmsSecondDiff = std::sqrt( sumSq / static_cast<double>( secondDiffs.size() ) );
			rep.p99SecondDiff = secondDiffs[std::min( secondDiffs.size() - 1u,
													  static_cast<size_t>( 0.99 * double( secondDiffs.size() ) ) )];
			rep.maxSecondDiff = maxDiff;
		}
		return diagOk<TemporalFlickerReport>( rep );
	}

	// Produces a complete A/B visual regression scorecard across global frame,
	// named ROIs, optional temporal flicker sequences, and candidate outliers.
	[[nodiscard]] DiagnosticResult<AbVisualScorecard>
	buildAbScorecard( std::string baselineLabel, std::string candidateLabel, const ImageViewU8& baseline,
					  const ImageViewU8& candidate,
					  const std::vector<std::pair<std::string, RectI>>& namedRois = {},
					  std::span<const ImageViewU8> baselineSequence = {},
					  std::span<const ImageViewU8> candidateSequence = {},
					  std::optional<ColorSpace> csOverride = std::nullopt ) const {
		const ColorSpace cs = csOverride.value_or( cfg_.defaultColorSpace );
		auto globalRes = compareImages( baseline, candidate, std::nullopt, cs );
		if ( !globalRes )
			return diagErr<AbVisualScorecard>( std::move( globalRes ).error() );

		AbVisualScorecard card{};
		card.baselineLabel = std::move( baselineLabel );
		card.candidateLabel = std::move( candidateLabel );
		card.colorSpace = cs;
		card.globalMetrics = globalRes.value();
		card.allPassed = card.globalMetrics.passed;
		if ( !card.globalMetrics.passed ) {
			card.failureReasons.push_back( "global image metrics exceeded configured regression thresholds" );
		}

		for ( const auto& [roiName, roiRect] : namedRois ) {
			auto roiRes = compareImages( baseline, candidate, roiRect, cs );
			if ( !roiRes )
				return diagErr<AbVisualScorecard>( std::move( roiRes ).error() );
			if ( !roiRes.value().passed ) {
				card.allPassed = false;
				card.failureReasons.push_back( "ROI '" + roiName + "' exceeded visual regression thresholds" );
			}
			card.regions.push_back( RegionScorecardEntry{ roiName, roiRect, roiRes.value() } );
		}

		if ( baselineSequence.size() >= 3u ) {
			auto baseTemp = computeTemporalFlicker( baselineSequence, {}, {}, std::nullopt, cs );
			if ( !baseTemp )
				return diagErr<AbVisualScorecard>( std::move( baseTemp ).error() );
			card.baselineTemporal = baseTemp.value();
		}
		if ( candidateSequence.size() >= 3u ) {
			auto candTemp = computeTemporalFlicker( candidateSequence, {}, {}, std::nullopt, cs );
			if ( !candTemp )
				return diagErr<AbVisualScorecard>( std::move( candTemp ).error() );
			card.candidateTemporal = candTemp.value();
			if ( candTemp.value().normalizedFlickerIndex > cfg_.maxTemporalFlickerIndex ) {
				card.allPassed = false;
				card.failureReasons.push_back( "candidate temporal flicker index exceeded threshold" );
			}
			if ( card.baselineTemporal.has_value() && card.baselineTemporal->meanEdgeEnergyRms > 1e-9 ) {
				const double ratio =
					candTemp.value().meanEdgeEnergyRms / card.baselineTemporal->meanEdgeEnergyRms;
				if ( ratio < cfg_.minEdgeEnergyRatio ) {
					card.allPassed = false;
					card.failureReasons.push_back( "candidate sequence edge energy dropped below minimum ratio" );
				}
			}
			auto outRes = detectSpatialOutliers( candidateSequence );
			if ( !outRes )
				return diagErr<AbVisualScorecard>( std::move( outRes ).error() );
			card.candidateOutliers = outRes.value();
			card.globalMetrics.outlierCount = outRes.value().outlierCount;
			if ( outRes.value().outlierCount > 0u ) {
				card.allPassed = false;
				card.failureReasons.push_back( "isolated spatial outlier impulses detected in candidate sequence" );
			}
		}

		return diagOk<AbVisualScorecard>( std::move( card ) );
	}
};

// ============================================================================
// AbVisualScorecard RFC 8259 JSON & Markdown Serialization
// ============================================================================

inline std::string AbVisualScorecard::toJson() const {
	std::ostringstream os;
	os << std::fixed << std::setprecision( 6 );
	auto emitMetrics = [&]( const VisualMetricsResult& m ) {
		os << '{' << "\"pixel_count\":" << m.pixelCount << ",\"changed_pixels\":" << m.changedPixels
		   << ",\"pixels_above_1\":" << m.pixelsAbove1 << ",\"pixels_above_4\":" << m.pixelsAbove4
		   << ",\"pixels_above_16\":" << m.pixelsAbove16
		   << ",\"mean_abs_rgb_delta\":" << detail::finiteJsonNumber( m.meanAbsRgbDelta )
		   << ",\"mean_signed_rgb_delta\":" << detail::finiteJsonNumber( m.meanSignedRgbDelta )
		   << ",\"mean_signed_luma_delta\":" << detail::finiteJsonNumber( m.meanSignedLumaDelta )
		   << ",\"p95_channel_delta\":" << detail::finiteJsonNumber( m.p95ChannelDelta )
		   << ",\"p99_channel_delta\":" << detail::finiteJsonNumber( m.p99ChannelDelta )
		   << ",\"max_channel_delta\":" << detail::finiteJsonNumber( m.maxChannelDelta )
		   << ",\"first_max_xy\":[" << m.firstMaxX << ',' << m.firstMaxY << ']'
		   << ",\"mse\":" << detail::finiteJsonNumber( m.mse )
		   << ",\"rmse\":" << detail::finiteJsonNumber( m.rmse )
		   << ",\"psnr_db\":" << detail::finiteJsonNumber( m.psnrDb )
		   << ",\"ssim\":" << detail::finiteJsonNumber( m.ssim )
		   << ",\"ref_edge_energy_rms\":" << detail::finiteJsonNumber( m.refEdgeEnergyRms )
		   << ",\"cand_edge_energy_rms\":" << detail::finiteJsonNumber( m.candEdgeEnergyRms )
		   << ",\"edge_energy_ratio\":" << detail::finiteJsonNumber( m.edgeEnergyRatio )
		   << ",\"outlier_count\":" << m.outlierCount << ",\"passed\":" << ( m.passed ? "true" : "false" ) << '}';
	};
	auto emitTemporal = [&]( const TemporalFlickerReport& t ) {
		os << '{' << "\"frame_count\":" << t.frameCount << ",\"evaluated_triplets\":" << t.evaluatedTriplets
		   << ",\"valid_pixel_samples\":" << t.validPixelSamples
		   << ",\"mean_abs_second_diff\":" << detail::finiteJsonNumber( t.meanAbsSecondDiff )
		   << ",\"normalized_flicker_index\":" << detail::finiteJsonNumber( t.normalizedFlickerIndex )
		   << ",\"rms_second_diff\":" << detail::finiteJsonNumber( t.rmsSecondDiff )
		   << ",\"p99_second_diff\":" << detail::finiteJsonNumber( t.p99SecondDiff )
		   << ",\"max_second_diff\":" << detail::finiteJsonNumber( t.maxSecondDiff )
		   << ",\"mean_edge_energy_rms\":" << detail::finiteJsonNumber( t.meanEdgeEnergyRms )
		   << ",\"mean_horizontal_grad_abs\":" << detail::finiteJsonNumber( t.meanHorizontalGradAbs ) << '}';
	};

	os << "{\"schema_version\":1,\"baseline\":";
	detail::appendJsonEscaped( os, baselineLabel );
	os << ",\"candidate\":";
	detail::appendJsonEscaped( os, candidateLabel );
	os << ",\"color_space\":";
	detail::appendJsonEscaped( os, colorSpaceName( colorSpace ) );
	os << ",\"all_passed\":" << ( allPassed ? "true" : "false" ) << ",\"global\":";
	emitMetrics( globalMetrics );
	os << ",\"regions\":[";
	for ( size_t i = 0u; i < regions.size(); ++i ) {
		if ( i > 0u )
			os << ',';
		os << "{\"name\":";
		detail::appendJsonEscaped( os, regions[i].name );
		os << ",\"roi\":[" << regions[i].roi.x << ',' << regions[i].roi.y << ',' << regions[i].roi.width << ','
		   << regions[i].roi.height << "],\"metrics\":";
		emitMetrics( regions[i].metrics );
		os << '}';
	}
	os << ']';
	if ( baselineTemporal.has_value() ) {
		os << ",\"baseline_temporal\":";
		emitTemporal( *baselineTemporal );
	}
	if ( candidateTemporal.has_value() ) {
		os << ",\"candidate_temporal\":";
		emitTemporal( *candidateTemporal );
	}
	os << ",\"failure_reasons\":[";
	for ( size_t i = 0u; i < failureReasons.size(); ++i ) {
		if ( i > 0u )
			os << ',';
		detail::appendJsonEscaped( os, failureReasons[i] );
	}
	os << "]}";
	return os.str();
}

inline std::string AbVisualScorecard::toMarkdown() const {
	std::ostringstream os;
	os << std::fixed << std::setprecision( 4 );
	os << "# Visual Regression A/B Scorecard\n\n";
	os << "- **Baseline:** `" << baselineLabel << "`\n";
	os << "- **Candidate:** `" << candidateLabel << "`\n";
	os << "- **Color Space:** `" << colorSpaceName( colorSpace ) << "`\n";
	os << "- **Verdict:** **" << ( allPassed ? "PASS" : "FAIL" ) << "**\n\n";
	os << "| Region | PSNR (dB) | SSIM | Mean Abs | Signed Luma | P99 | Max | Edge Ratio | Verdict |\n";
	os << "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |\n";

	auto emitRow = [&]( std::string_view name, const VisualMetricsResult& m ) {
		os << "| " << name << " | " << m.psnrDb << " | " << m.ssim << " | " << m.meanAbsRgbDelta << " | "
		   << m.meanSignedLumaDelta << " | " << m.p99ChannelDelta << " | " << m.maxChannelDelta << " | "
		   << m.edgeEnergyRatio << " | " << ( m.passed ? "PASS" : "FAIL" ) << " |\n";
	};
	emitRow( "Global", globalMetrics );
	for ( const auto& r : regions )
		emitRow( r.name, r.metrics );

	if ( baselineTemporal.has_value() || candidateTemporal.has_value() ) {
		os << "\n## Temporal Stability & Edge Energy\n\n";
		os << "| Sequence | Flicker (|d2|/sqrt(6)) | P99 |d2| | Max |d2| | Edge RMS | Horiz |dx| |\n";
		os << "| --- | ---: | ---: | ---: | ---: | ---: |\n";
		if ( baselineTemporal.has_value() ) {
			const auto& t = *baselineTemporal;
			os << "| " << baselineLabel << " | " << t.normalizedFlickerIndex << " | " << t.p99SecondDiff << " | "
			   << t.maxSecondDiff << " | " << t.meanEdgeEnergyRms << " | " << t.meanHorizontalGradAbs << " |\n";
		}
		if ( candidateTemporal.has_value() ) {
			const auto& t = *candidateTemporal;
			os << "| " << candidateLabel << " | " << t.normalizedFlickerIndex << " | " << t.p99SecondDiff << " | "
			   << t.maxSecondDiff << " | " << t.meanEdgeEnergyRms << " | " << t.meanHorizontalGradAbs << " |\n";
		}
	}
	if ( !failureReasons.empty() ) {
		os << "\n## Failure Reasons\n\n";
		for ( const auto& reason : failureReasons )
			os << "- " << reason << "\n";
	}
	return os.str();
}

} // namespace engine::diagnostics

#endif // ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_HPP_INCLUDED
