#pragma once
#ifndef ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_HPP
#define ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_HPP

// ============================================================================
// OrraMetal Cutting-Edge Pillar 5: LiveLink & Virtual Production Host Engine
//
// Zero-allocation steady-state C++20 implementation of:
//   - OscPacketCodec (strict 4-byte-aligned OSC 1.0 message & #bundle codec)
//   - LoopbackUdpSocket (non-blocking POSIX 127.0.0.1 UDP loopback transport)
//   - AudioToFacsDriver (Hann-windowed Goertzel formant/sibilant + onset FACS)
//   - OcioColorPipeline (.ocio YAML-subset, ASC CDL v1.2, .cube 1D & 3D LUTs
//     with exact 6-tetrahedra barycentric interpolation)
//   - DmxStageProtocol (Art-Net 4 OpDmx 0x5000 & ANSI E1.31 sACN codec +
//     bidirectional LightingTrackAndAutomation & StageCraftLedVolume bridge)
//   - VirtualProductionHub (opt-in zero-cost disabled path; pre-allocated pools)
// ============================================================================

#include "Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.h"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace engine::cinematics::vp {

namespace detail {

[[nodiscard]] inline uint16_t readBe16( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( ( static_cast<uint16_t>( p[0] ) << 8u ) | static_cast<uint16_t>( p[1] ) );
}

[[nodiscard]] inline uint16_t readLe16( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( static_cast<uint16_t>( p[0] ) | ( static_cast<uint16_t>( p[1] ) << 8u ) );
}

[[nodiscard]] inline uint32_t readBe32( const uint8_t* p ) noexcept {
	return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
		   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
}

[[nodiscard]] inline uint64_t readBe64( const uint8_t* p ) noexcept {
	return ( static_cast<uint64_t>( readBe32( p ) ) << 32u ) | static_cast<uint64_t>( readBe32( p + 4u ) );
}

inline void writeBe16( uint8_t* p, uint16_t v ) noexcept {
	p[0] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	p[1] = static_cast<uint8_t>( v & 0xFFu );
}

inline void writeLe16( uint8_t* p, uint16_t v ) noexcept {
	p[0] = static_cast<uint8_t>( v & 0xFFu );
	p[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
}

inline void writeBe32( uint8_t* p, uint32_t v ) noexcept {
	p[0] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
	p[1] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	p[2] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	p[3] = static_cast<uint8_t>( v & 0xFFu );
}

inline void writeBe64( uint8_t* p, uint64_t v ) noexcept {
	writeBe32( p, static_cast<uint32_t>( ( v >> 32u ) & 0xFFFFFFFFull ) );
	writeBe32( p + 4u, static_cast<uint32_t>( v & 0xFFFFFFFFull ) );
}

inline void writeBeFloat32( uint8_t* p, float f ) noexcept {
	uint32_t bits = 0u;
	std::memcpy( &bits, &f, sizeof( bits ) );
	writeBe32( p, bits );
}

[[nodiscard]] inline float readBeFloat32( const uint8_t* p ) noexcept {
	const uint32_t bits = readBe32( p );
	float f = 0.0f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
}

inline void writeBeDouble64( uint8_t* p, double d ) noexcept {
	uint64_t bits = 0ull;
	std::memcpy( &bits, &d, sizeof( bits ) );
	writeBe64( p, bits );
}

[[nodiscard]] inline double readBeDouble64( const uint8_t* p ) noexcept {
	const uint64_t bits = readBe64( p );
	double d = 0.0;
	std::memcpy( &d, &bits, sizeof( d ) );
	return d;
}

[[nodiscard]] constexpr size_t oscPaddedStringBytes( size_t strLen ) noexcept {
	return ( ( strLen / 4u ) + 1u ) * 4u;
}

[[nodiscard]] constexpr size_t alignUp4( size_t len ) noexcept {
	return ( len + 3u ) & ~size_t( 3u );
}

[[nodiscard]] inline float vpSmoothstep( float e0, float e1, float x ) noexcept {
	const float denom = e1 - e0;
	const float t = ( std::fabs( denom ) > 1e-6f ) ? std::clamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline float vpExpFollow( float cur, float target, float dtSec, float attackHz,
										float releaseHz ) noexcept {
	const float rate = ( target > cur ) ? attackHz : releaseHz;
	const float alpha = 1.0f - std::exp( -std::max( 0.0f, rate ) * std::max( 0.0f, dtSec ) );
	return cur + ( target - cur ) * alpha;
}

[[nodiscard]] inline std::string_view trimAscii( std::string_view s ) noexcept {
	size_t a = 0u;
	while ( a < s.size() && ( s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n' ) ) {
		++a;
	}
	size_t b = s.size();
	while ( b > a && ( s[b - 1u] == ' ' || s[b - 1u] == '\t' || s[b - 1u] == '\r' || s[b - 1u] == '\n' ) ) {
		--b;
	}
	return s.substr( a, b - a );
}

[[nodiscard]] inline std::string_view unquoteAscii( std::string_view s ) noexcept {
	s = trimAscii( s );
	if ( s.size() >= 2u &&
		 ( ( s.front() == '"' && s.back() == '"' ) || ( s.front() == '\'' && s.back() == '\'' ) ) ) {
		return s.substr( 1u, s.size() - 2u );
	}
	return s;
}

[[nodiscard]] inline std::string asciiLower( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( const char ch : s ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

[[nodiscard]] inline bool mapOcioNameToEngineColorSpace( std::string_view name,
														 engine::color::ColorSpaceId& outSpace ) {
	const std::string low = asciiLower( trimAscii( name ) );
	if ( engine::color::parseColorSpaceId( low, outSpace ) ) {
		return true;
	}
	if ( low == "acescg" || low.find( "acescg" ) != std::string::npos ||
		 low.find( "ap1" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceAcesCg_Ap1;
		return true;
	}
	if ( low.find( "aces2065" ) != std::string::npos || low.find( "ap0" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceAces2065_1_Ap0;
		return true;
	}
	if ( low.find( "rec.2020" ) != std::string::npos || low.find( "rec2020" ) != std::string::npos ||
		 low.find( "bt.2020" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceRec2020;
		return true;
	}
	if ( low.find( "display p3" ) != std::string::npos || low.find( "p3-d65" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceDisplayP3_D65;
		return true;
	}
	if ( low.find( "dci-p3" ) != std::string::npos || low.find( "p3-d63" ) != std::string::npos ||
		 low.find( "p3-dci" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceDciP3_D63;
		return true;
	}
	if ( low.find( "arri" ) != std::string::npos || low.find( "awg4" ) != std::string::npos ||
		 low.find( "logc4" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceArriWideGamut4;
		return true;
	}
	if ( low.find( "redwidegamut" ) != std::string::npos || low.find( "rwg" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceRedWideGamutRgb;
		return true;
	}
	if ( low.find( "prophoto" ) != std::string::npos || low.find( "romm" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceProPhotoRgb;
		return true;
	}
	if ( low.find( "xyz" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceCieXyz;
		return true;
	}
	if ( low.find( "srgb" ) != std::string::npos || low.find( "rec.709" ) != std::string::npos ||
		 low.find( "rec709" ) != std::string::npos || low.find( "bt.709" ) != std::string::npos ) {
		outSpace = engine::color::kColorSpaceRec709_sRgb;
		return true;
	}
	return false;
}

[[nodiscard]] inline uint8_t quantizeUnitToU8( float v ) noexcept {
	const float c = std::clamp( v, 0.0f, 1.0f );
	return static_cast<uint8_t>( std::lround( static_cast<double>( c ) * 255.0 ) );
}

[[nodiscard]] inline uint16_t quantizeUnitToU16( float v ) noexcept {
	const float c = std::clamp( v, 0.0f, 1.0f );
	return static_cast<uint16_t>( std::lround( static_cast<double>( c ) * 65535.0 ) );
}

[[nodiscard]] inline float dequantizeU8ToUnit( uint8_t b ) noexcept {
	return static_cast<float>( b ) * ( 1.0f / 255.0f );
}

[[nodiscard]] inline float dequantizeU16ToUnit( uint16_t v ) noexcept {
	return static_cast<float>( v ) * ( 1.0f / 65535.0f );
}

} // namespace detail

// ============================================================================
// 1. Strict 4-Byte-Aligned OSC 1.0 Binary Codec & LiveLink Packet Mapping
//    (100% Zero Heap Allocations in Encode & Decode!)
// ============================================================================

class OscPacketCodec {
public:
	static constexpr std::string_view kArKit52Address = "/livelink/arkit52";
	static constexpr std::string_view kBodyPoseAddress = "/livelink/body";
	static constexpr size_t kPackedBoneWireBytes = 48u; // hash(4)+parent(4)+pos(12)+quat(16)+scale(12)
	static constexpr uint32_t kArKit52MessageArgCount = 63u; // subjectId, frame, rateSub, tsBlob, pos3, quat4, 52 weights

	[[nodiscard]] static bool isBundle( std::span<const uint8_t> packet ) noexcept {
		return packet.size() >= 16u && std::memcmp( packet.data(), "#bundle\0", 8u ) == 0;
	}

	[[nodiscard]] static OscCodecStatus encodeMessage( std::string_view address,
													   std::span<const OscArgView> args,
													   std::span<uint8_t> outBuf,
													   size_t& outBytesWritten ) noexcept {
		outBytesWritten = 0u;
		if ( address.empty() || address.front() != '/' || address.find( '\0' ) != std::string_view::npos ) {
			return OscCodecStatus::InvalidAddress;
		}
		const size_t addrPadded = detail::oscPaddedStringBytes( address.size() );
		const size_t tagStrLen = 1u + args.size(); // leading ',' + one char per arg
		const size_t tagPadded = detail::oscPaddedStringBytes( tagStrLen );

		size_t payloadBytes = 0u;
		for ( const OscArgView& arg : args ) {
			switch ( arg.type ) {
				case OscArgType::Int32:
				case OscArgType::Float32:
					payloadBytes += 4u;
					break;
				case OscArgType::String:
					if ( arg.strVal.find( '\0' ) != std::string_view::npos ) {
						return OscCodecStatus::InvalidTypeTag;
					}
					payloadBytes += detail::oscPaddedStringBytes( arg.strVal.size() );
					break;
				case OscArgType::Blob:
					if ( arg.blobVal.size() > static_cast<size_t>( std::numeric_limits<int32_t>::max() ) ) {
						return OscCodecStatus::BufferTooSmall;
					}
					payloadBytes += 4u + detail::alignUp4( arg.blobVal.size() );
					break;
				case OscArgType::True:
				case OscArgType::False:
					break;
			}
		}

		const size_t totalBytes = addrPadded + tagPadded + payloadBytes;
		if ( totalBytes > outBuf.size() ) {
			return OscCodecStatus::BufferTooSmall;
		}

		size_t pos = 0u;
		std::memcpy( outBuf.data() + pos, address.data(), address.size() );
		std::memset( outBuf.data() + pos + address.size(), 0, addrPadded - address.size() );
		pos += addrPadded;

		outBuf[pos] = static_cast<uint8_t>( ',' );
		for ( size_t i = 0u; i < args.size(); ++i ) {
			outBuf[pos + 1u + i] = static_cast<uint8_t>( args[i].type );
		}
		std::memset( outBuf.data() + pos + tagStrLen, 0, tagPadded - tagStrLen );
		pos += tagPadded;

		for ( const OscArgView& arg : args ) {
			switch ( arg.type ) {
				case OscArgType::Int32:
					detail::writeBe32( outBuf.data() + pos, static_cast<uint32_t>( arg.intVal ) );
					pos += 4u;
					break;
				case OscArgType::Float32:
					detail::writeBeFloat32( outBuf.data() + pos, arg.floatVal );
					pos += 4u;
					break;
				case OscArgType::String: {
					const size_t n = arg.strVal.size();
					const size_t padded = detail::oscPaddedStringBytes( n );
					if ( n > 0u ) {
						std::memcpy( outBuf.data() + pos, arg.strVal.data(), n );
					}
					std::memset( outBuf.data() + pos + n, 0, padded - n );
					pos += padded;
					break;
				}
				case OscArgType::Blob: {
					const size_t n = arg.blobVal.size();
					const size_t padded = detail::alignUp4( n );
					detail::writeBe32( outBuf.data() + pos, static_cast<uint32_t>( n ) );
					pos += 4u;
					if ( n > 0u ) {
						std::memcpy( outBuf.data() + pos, arg.blobVal.data(), n );
					}
					if ( padded > n ) {
						std::memset( outBuf.data() + pos + n, 0, padded - n );
					}
					pos += padded;
					break;
				}
				case OscArgType::True:
				case OscArgType::False:
					break;
			}
		}

		outBytesWritten = pos;
		return OscCodecStatus::Ok;
	}

	[[nodiscard]] static OscCodecStatus decodeMessage( std::span<const uint8_t> packet,
													   std::span<OscArgView> outArgsScratch,
													   OscMessageView& outMessage,
													   bool rejectNonFiniteFloats = false ) noexcept {
		outMessage = OscMessageView{};
		if ( packet.size() < 8u || ( packet.size() % 4u ) != 0u ) {
			return OscCodecStatus::InvalidAlignment;
		}

		size_t pos = 0u;
		std::string_view address{};
		if ( const OscCodecStatus st = readOscString( packet, pos, address ); st != OscCodecStatus::Ok ) {
			return st;
		}
		if ( address.empty() || address.front() != '/' ) {
			return OscCodecStatus::InvalidAddress;
		}

		std::string_view typeTags{};
		if ( const OscCodecStatus st = readOscString( packet, pos, typeTags ); st != OscCodecStatus::Ok ) {
			return st;
		}
		if ( typeTags.empty() || typeTags.front() != ',' ) {
			return OscCodecStatus::InvalidTypeTag;
		}

		const size_t argCount = typeTags.size() - 1u;
		if ( argCount > outArgsScratch.size() ) {
			return OscCodecStatus::ArgLimitExceeded;
		}

		for ( size_t i = 0u; i < argCount; ++i ) {
			const char tag = typeTags[1u + i];
			OscArgView& dst = outArgsScratch[i];
			dst = OscArgView{};
			switch ( tag ) {
				case 'i': {
					if ( pos + 4u > packet.size() ) {
						return OscCodecStatus::TruncatedPayload;
					}
					dst.type = OscArgType::Int32;
					dst.intVal = static_cast<int32_t>( detail::readBe32( packet.data() + pos ) );
					pos += 4u;
					break;
				}
				case 'f': {
					if ( pos + 4u > packet.size() ) {
						return OscCodecStatus::TruncatedPayload;
					}
					dst.type = OscArgType::Float32;
					dst.floatVal = detail::readBeFloat32( packet.data() + pos );
					pos += 4u;
					if ( rejectNonFiniteFloats && !std::isfinite( dst.floatVal ) ) {
						return OscCodecStatus::NonFiniteFloat;
					}
					break;
				}
				case 's': {
					std::string_view sv{};
					if ( const OscCodecStatus st = readOscString( packet, pos, sv );
						 st != OscCodecStatus::Ok ) {
						return st;
					}
					dst.type = OscArgType::String;
					dst.strVal = sv;
					break;
				}
				case 'b': {
					if ( pos + 4u > packet.size() ) {
						return OscCodecStatus::TruncatedPayload;
					}
					const int32_t rawLen = static_cast<int32_t>( detail::readBe32( packet.data() + pos ) );
					pos += 4u;
					if ( rawLen < 0 ) {
						return OscCodecStatus::TruncatedPayload;
					}
					const size_t blobLen = static_cast<size_t>( rawLen );
					const size_t paddedLen = detail::alignUp4( blobLen );
					if ( paddedLen > ( packet.size() - pos ) ) {
						return OscCodecStatus::TruncatedPayload;
					}
					for ( size_t pad = blobLen; pad < paddedLen; ++pad ) {
						if ( packet[pos + pad] != 0u ) {
							return OscCodecStatus::NonZeroPadding;
						}
					}
					dst.type = OscArgType::Blob;
					dst.blobVal = packet.subspan( pos, blobLen );
					pos += paddedLen;
					break;
				}
				case 'T':
					dst.type = OscArgType::True;
					break;
				case 'F':
					dst.type = OscArgType::False;
					break;
				default:
					return OscCodecStatus::UnsupportedTypeTag;
			}
		}

		if ( pos != packet.size() ) {
			return OscCodecStatus::TrailingGarbage;
		}
		outMessage.address = address;
		outMessage.args = std::span<const OscArgView>( outArgsScratch.data(), argCount );
		return OscCodecStatus::Ok;
	}

	[[nodiscard]] static OscCodecStatus beginBundle( uint64_t ntpTimetag, std::span<uint8_t> outBuf,
													 size_t& ioOffset ) noexcept {
		ioOffset = 0u;
		if ( outBuf.size() < 16u ) {
			return OscCodecStatus::BufferTooSmall;
		}
		std::memcpy( outBuf.data(), "#bundle\0", 8u );
		detail::writeBe64( outBuf.data() + 8u, ntpTimetag );
		ioOffset = 16u;
		return OscCodecStatus::Ok;
	}

	[[nodiscard]] static OscCodecStatus appendBundleElement( std::span<const uint8_t> elementPacket,
															 std::span<uint8_t> outBuf,
															 size_t& ioOffset ) noexcept {
		if ( elementPacket.empty() || ( elementPacket.size() % 4u ) != 0u ||
			 elementPacket.size() > static_cast<size_t>( std::numeric_limits<int32_t>::max() ) ) {
			return OscCodecStatus::InvalidAlignment;
		}
		if ( ioOffset > outBuf.size() || ( 4u + elementPacket.size() ) > ( outBuf.size() - ioOffset ) ) {
			return OscCodecStatus::BufferTooSmall;
		}
		detail::writeBe32( outBuf.data() + ioOffset, static_cast<uint32_t>( elementPacket.size() ) );
		ioOffset += 4u;
		std::memcpy( outBuf.data() + ioOffset, elementPacket.data(), elementPacket.size() );
		ioOffset += elementPacket.size();
		return OscCodecStatus::Ok;
	}

	template <class OnMessageFn>
	[[nodiscard]] static OscCodecStatus decodePacketOrBundle(
		std::span<const uint8_t> packet, std::span<OscArgView> argsScratch, uint32_t maxBundleElements,
		OnMessageFn&& onMessage, bool rejectNonFiniteFloats = false,
		uint32_t depth = 0u ) noexcept( std::is_nothrow_invocable_v<OnMessageFn&, const OscMessageView&,
																	uint64_t> ) {
		if ( packet.size() < 8u || ( packet.size() % 4u ) != 0u ) {
			return OscCodecStatus::InvalidAlignment;
		}
		if ( depth > kOscMaxBundleDepth ) {
			return OscCodecStatus::BundleLimitExceeded;
		}

		if ( packet[0] == static_cast<uint8_t>( '#' ) ) {
			if ( packet.size() < 16u || std::memcmp( packet.data(), "#bundle\0", 8u ) != 0 ) {
				return OscCodecStatus::InvalidBundleHeader;
			}
			const uint64_t timetag = detail::readBe64( packet.data() + 8u );
			size_t pos = 16u;
			uint32_t elemCount = 0u;
			while ( pos < packet.size() ) {
				if ( elemCount >= maxBundleElements ) {
					return OscCodecStatus::BundleLimitExceeded;
				}
				if ( pos + 4u > packet.size() ) {
					return OscCodecStatus::TruncatedPayload;
				}
				const int32_t rawElemSize = static_cast<int32_t>( detail::readBe32( packet.data() + pos ) );
				pos += 4u;
				if ( rawElemSize <= 0 || ( rawElemSize % 4 ) != 0 ) {
					return OscCodecStatus::InvalidAlignment;
				}
				const size_t elemSize = static_cast<size_t>( rawElemSize );
				if ( elemSize > ( packet.size() - pos ) ) {
					return OscCodecStatus::TruncatedPayload;
				}
				const std::span<const uint8_t> elem = packet.subspan( pos, elemSize );
				pos += elemSize;
				++elemCount;

				if ( elem[0] == static_cast<uint8_t>( '#' ) ) {
					const OscCodecStatus subSt = decodePacketOrBundle(
						elem, argsScratch, maxBundleElements, onMessage, rejectNonFiniteFloats, depth + 1u );
					if ( subSt != OscCodecStatus::Ok ) {
						return subSt;
					}
				} else {
					OscMessageView msg{};
					const OscCodecStatus msgSt =
						decodeMessage( elem, argsScratch, msg, rejectNonFiniteFloats );
					if ( msgSt != OscCodecStatus::Ok ) {
						return msgSt;
					}
					onMessage( msg, timetag );
				}
			}
			return OscCodecStatus::Ok;
		}

		OscMessageView msg{};
		const OscCodecStatus msgSt = decodeMessage( packet, argsScratch, msg, rejectNonFiniteFloats );
		if ( msgSt != OscCodecStatus::Ok ) {
			return msgSt;
		}
		onMessage( msg, 1ull );
		return OscCodecStatus::Ok;
	}

	// Zero-alloc ARKit 52-Blendshape LiveLink OSC packet encoder.
	[[nodiscard]] static OscCodecStatus encodeArKit52Message( const ArKit52FacialFrame& frame,
															  std::span<uint8_t> outBuf,
															  size_t& outBytesWritten ) noexcept {
		outBytesWritten = 0u;
		if ( !frame.isAllFinite() || !frame.timecode.isValid() ) {
			return OscCodecStatus::NonFiniteFloat;
		}
		const int64_t frameNum = frame.timecode.toFrameNumber();
		if ( frameNum < 0LL ) {
			return OscCodecStatus::InvalidTypeTag;
		}

		std::array<uint8_t, 8> tsBytes{};
		detail::writeBeDouble64( tsBytes.data(), frame.timestampSec );

		std::array<OscArgView, kArKit52MessageArgCount> args{};
		args[0] = OscArgView::makeInt( static_cast<int32_t>( frame.subjectId ) );
		args[1] = OscArgView::makeInt( static_cast<int32_t>( frameNum ) );
		const uint32_t rateAndSub = static_cast<uint32_t>( frame.timecode.frameRate ) |
									( static_cast<uint32_t>( frame.timecode.subframe ) << 8u ) |
									( static_cast<uint32_t>( frame.timecode.colorFrameFlag & 1u ) << 16u );
		args[2] = OscArgView::makeInt( static_cast<int32_t>( rateAndSub ) );
		args[3] = OscArgView::makeBlob( tsBytes );
		args[4] = OscArgView::makeFloat( frame.headPositionCm.x );
		args[5] = OscArgView::makeFloat( frame.headPositionCm.y );
		args[6] = OscArgView::makeFloat( frame.headPositionCm.z );
		args[7] = OscArgView::makeFloat( frame.headOrientationQuat.x );
		args[8] = OscArgView::makeFloat( frame.headOrientationQuat.y );
		args[9] = OscArgView::makeFloat( frame.headOrientationQuat.z );
		args[10] = OscArgView::makeFloat( frame.headOrientationQuat.w );
		for ( uint32_t i = 0u; i < kArKitBlendShapeCount; ++i ) {
			args[11u + i] = OscArgView::makeFloat( frame.weights[i] );
		}
		return encodeMessage( kArKit52Address, args, outBuf, outBytesWritten );
	}

	// Zero-alloc ARKit 52-Blendshape LiveLink OSC decoder.
	[[nodiscard]] static OscCodecStatus decodeArKit52Message( const OscMessageView& msg,
															  ArKit52FacialFrame& outFrame ) noexcept {
		if ( msg.address != kArKit52Address ) {
			return OscCodecStatus::InvalidAddress;
		}
		if ( msg.args.size() != kArKit52MessageArgCount ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		if ( msg.args[0].type != OscArgType::Int32 || msg.args[1].type != OscArgType::Int32 ||
			 msg.args[2].type != OscArgType::Int32 || msg.args[3].type != OscArgType::Blob ||
			 msg.args[3].blobVal.size() != 8u ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		for ( size_t i = 4u; i < kArKit52MessageArgCount; ++i ) {
			if ( msg.args[i].type != OscArgType::Float32 ) {
				return OscCodecStatus::InvalidTypeTag;
			}
			if ( !std::isfinite( msg.args[i].floatVal ) ) {
				return OscCodecStatus::NonFiniteFloat;
			}
		}

		const uint32_t rateAndSub = static_cast<uint32_t>( msg.args[2].intVal );
		const uint32_t rateRaw = rateAndSub & 0xFFu;
		const uint32_t subRaw = ( rateAndSub >> 8u ) & 0xFFu;
		if ( rateRaw > static_cast<uint32_t>( SmpteFrameRate::Fps60 ) || subRaw >= kSmpteSubframesPerFrame ||
			 msg.args[1].intVal < 0 ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		const double ts = detail::readBeDouble64( msg.args[3].blobVal.data() );
		if ( !std::isfinite( ts ) ) {
			return OscCodecStatus::NonFiniteFloat;
		}

		ArKit52FacialFrame f{};
		f.subjectId = static_cast<uint32_t>( msg.args[0].intVal );
		f.timestampSec = ts;
		f.timecode = SmpteTimecode::fromFrameNumber(
			static_cast<int64_t>( msg.args[1].intVal ), static_cast<SmpteFrameRate>( rateRaw ),
			static_cast<uint8_t>( subRaw ) );
		f.timecode.colorFrameFlag = static_cast<uint8_t>( ( rateAndSub >> 16u ) & 1u );
		f.headPositionCm = simd_make_float3( msg.args[4].floatVal, msg.args[5].floatVal, msg.args[6].floatVal );
		f.headOrientationQuat = simd_make_float4( msg.args[7].floatVal, msg.args[8].floatVal,
												  msg.args[9].floatVal, msg.args[10].floatVal );
		for ( uint32_t i = 0u; i < kArKitBlendShapeCount; ++i ) {
			f.weights[i] = std::clamp( msg.args[11u + i].floatVal, 0.0f, 1.0f );
		}
		f.confidence01 = 1.0f;
		f.valid = true;
		outFrame = f;
		return OscCodecStatus::Ok;
	}

	// Zero-alloc LiveLink Body Pose OSC encoder (direct single-pass blob write into outBuf).
	[[nodiscard]] static OscCodecStatus encodeBodyPoseMessage( const LiveLinkBodyFrame& frame,
															   std::span<uint8_t> outBuf,
															   size_t& outBytesWritten ) noexcept {
		outBytesWritten = 0u;
		if ( !frame.timecode.isValid() || !std::isfinite( frame.timestampSec ) ) {
			return OscCodecStatus::NonFiniteFloat;
		}
		const int64_t frameNum = frame.timecode.toFrameNumber();
		if ( frameNum < 0LL ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		const uint32_t boneCount =
			static_cast<uint32_t>( std::min<size_t>( frame.activeBoneCount, frame.bones.size() ) );
		const size_t boneBlobBytes = static_cast<size_t>( boneCount ) * kPackedBoneWireBytes;

		const size_t addrPadded = detail::oscPaddedStringBytes( kBodyPoseAddress.size() );
		constexpr std::string_view kTypeTag = ",iiiibb";
		const size_t tagPadded = detail::oscPaddedStringBytes( kTypeTag.size() );
		// 4 int32 (16) + tsBlob (4+8=12) + bonesBlob (4 + boneBlobBytes)
		const size_t totalBytes = addrPadded + tagPadded + 16u + 12u + 4u + boneBlobBytes;
		if ( totalBytes > outBuf.size() ) {
			return OscCodecStatus::BufferTooSmall;
		}

		for ( uint32_t i = 0u; i < boneCount; ++i ) {
			const LiveLinkBoneTransform& b = frame.bones[i];
			if ( !std::isfinite( b.positionCm.x ) || !std::isfinite( b.positionCm.y ) ||
				 !std::isfinite( b.positionCm.z ) || !std::isfinite( b.rotationQuat.x ) ||
				 !std::isfinite( b.rotationQuat.y ) || !std::isfinite( b.rotationQuat.z ) ||
				 !std::isfinite( b.rotationQuat.w ) || !std::isfinite( b.scale.x ) ||
				 !std::isfinite( b.scale.y ) || !std::isfinite( b.scale.z ) ) {
				return OscCodecStatus::NonFiniteFloat;
			}
		}

		size_t pos = 0u;
		std::memcpy( outBuf.data() + pos, kBodyPoseAddress.data(), kBodyPoseAddress.size() );
		std::memset( outBuf.data() + pos + kBodyPoseAddress.size(), 0, addrPadded - kBodyPoseAddress.size() );
		pos += addrPadded;

		std::memcpy( outBuf.data() + pos, kTypeTag.data(), kTypeTag.size() );
		std::memset( outBuf.data() + pos + kTypeTag.size(), 0, tagPadded - kTypeTag.size() );
		pos += tagPadded;

		const uint32_t rateAndSub = static_cast<uint32_t>( frame.timecode.frameRate ) |
									( static_cast<uint32_t>( frame.timecode.subframe ) << 8u ) |
									( static_cast<uint32_t>( frame.timecode.colorFrameFlag & 1u ) << 16u );
		detail::writeBe32( outBuf.data() + pos, frame.subjectId );
		pos += 4u;
		detail::writeBe32( outBuf.data() + pos, static_cast<uint32_t>( frameNum ) );
		pos += 4u;
		detail::writeBe32( outBuf.data() + pos, rateAndSub );
		pos += 4u;
		detail::writeBe32( outBuf.data() + pos, boneCount );
		pos += 4u;

		detail::writeBe32( outBuf.data() + pos, 8u );
		pos += 4u;
		detail::writeBeDouble64( outBuf.data() + pos, frame.timestampSec );
		pos += 8u;

		detail::writeBe32( outBuf.data() + pos, static_cast<uint32_t>( boneBlobBytes ) );
		pos += 4u;
		for ( uint32_t i = 0u; i < boneCount; ++i ) {
			const LiveLinkBoneTransform& b = frame.bones[i];
			detail::writeBe32( outBuf.data() + pos, b.boneHash );
			pos += 4u;
			detail::writeBe32( outBuf.data() + pos, static_cast<uint32_t>( b.parentIndex ) );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.positionCm.x );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.positionCm.y );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.positionCm.z );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.rotationQuat.x );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.rotationQuat.y );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.rotationQuat.z );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.rotationQuat.w );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.scale.x );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.scale.y );
			pos += 4u;
			detail::writeBeFloat32( outBuf.data() + pos, b.scale.z );
			pos += 4u;
		}
		outBytesWritten = pos;
		return OscCodecStatus::Ok;
	}

	// Zero-alloc LiveLink Body Pose OSC decoder into pre-sized outFrame.bones.
	[[nodiscard]] static OscCodecStatus decodeBodyPoseMessage( const OscMessageView& msg,
															   LiveLinkBodyFrame& outFrame,
															   uint32_t maxBonesAllowed ) noexcept {
		if ( msg.address != kBodyPoseAddress ) {
			return OscCodecStatus::InvalidAddress;
		}
		if ( msg.args.size() != 6u ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		if ( msg.args[0].type != OscArgType::Int32 || msg.args[1].type != OscArgType::Int32 ||
			 msg.args[2].type != OscArgType::Int32 || msg.args[3].type != OscArgType::Int32 ||
			 msg.args[4].type != OscArgType::Blob || msg.args[5].type != OscArgType::Blob ||
			 msg.args[4].blobVal.size() != 8u ) {
			return OscCodecStatus::InvalidTypeTag;
		}
		if ( msg.args[1].intVal < 0 || msg.args[3].intVal < 0 ) {
			return OscCodecStatus::InvalidTypeTag;
		}

		const uint32_t rateAndSub = static_cast<uint32_t>( msg.args[2].intVal );
		const uint32_t rateRaw = rateAndSub & 0xFFu;
		const uint32_t subRaw = ( rateAndSub >> 8u ) & 0xFFu;
		if ( rateRaw > static_cast<uint32_t>( SmpteFrameRate::Fps60 ) || subRaw >= kSmpteSubframesPerFrame ) {
			return OscCodecStatus::InvalidTypeTag;
		}

		const uint32_t boneCount = static_cast<uint32_t>( msg.args[3].intVal );
		if ( boneCount > maxBonesAllowed || boneCount > outFrame.bones.size() ) {
			return OscCodecStatus::ArgLimitExceeded;
		}
		const size_t expectedBlobBytes = static_cast<size_t>( boneCount ) * kPackedBoneWireBytes;
		if ( msg.args[5].blobVal.size() != expectedBlobBytes ) {
			return OscCodecStatus::TruncatedPayload;
		}

		const double ts = detail::readBeDouble64( msg.args[4].blobVal.data() );
		if ( !std::isfinite( ts ) ) {
			return OscCodecStatus::NonFiniteFloat;
		}

		// Pass 1: Validate every bone's parentIndex and float finiteness BEFORE mutating outFrame.bones!
		const uint8_t* const blobBase = msg.args[5].blobVal.data();
		for ( uint32_t i = 0u; i < boneCount; ++i ) {
			const uint8_t* bonePtr = blobBase + static_cast<size_t>( i ) * kPackedBoneWireBytes;
			const int32_t parentIndex = static_cast<int32_t>( detail::readBe32( bonePtr + 4u ) );
			if ( parentIndex < -1 || parentIndex >= static_cast<int32_t>( boneCount ) ||
				 parentIndex == static_cast<int32_t>( i ) ) {
				return OscCodecStatus::InvalidTypeTag;
			}
			for ( uint32_t f = 0u; f < 10u; ++f ) {
				const float val = detail::readBeFloat32( bonePtr + 8u + static_cast<size_t>( f ) * 4u );
				if ( !std::isfinite( val ) ) {
					return OscCodecStatus::NonFiniteFloat;
				}
			}
		}

		// Pass 2: Commit validated bones atomically into outFrame (zero allocations).
		const uint8_t* ptr = blobBase;
		for ( uint32_t i = 0u; i < boneCount; ++i ) {
			LiveLinkBoneTransform b{};
			b.boneHash = detail::readBe32( ptr );
			ptr += 4u;
			b.parentIndex = static_cast<int32_t>( detail::readBe32( ptr ) );
			ptr += 4u;
			b.positionCm.x = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.positionCm.y = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.positionCm.z = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.rotationQuat.x = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.rotationQuat.y = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.rotationQuat.z = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.rotationQuat.w = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.scale.x = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.scale.y = detail::readBeFloat32( ptr );
			ptr += 4u;
			b.scale.z = detail::readBeFloat32( ptr );
			ptr += 4u;
			outFrame.bones[i] = b;
		}

		outFrame.subjectId = static_cast<uint32_t>( msg.args[0].intVal );
		outFrame.timestampSec = ts;
		outFrame.timecode = SmpteTimecode::fromFrameNumber(
			static_cast<int64_t>( msg.args[1].intVal ), static_cast<SmpteFrameRate>( rateRaw ),
			static_cast<uint8_t>( subRaw ) );
		outFrame.timecode.colorFrameFlag = static_cast<uint8_t>( ( rateAndSub >> 16u ) & 1u );
		outFrame.activeBoneCount = boneCount;
		outFrame.valid = true;
		return OscCodecStatus::Ok;
	}

private:
	[[nodiscard]] static OscCodecStatus readOscString( std::span<const uint8_t> packet, size_t& ioPos,
													   std::string_view& outStr ) noexcept {
		if ( ioPos >= packet.size() ) {
			return OscCodecStatus::TruncatedPayload;
		}
		size_t nulPos = ioPos;
		while ( nulPos < packet.size() && packet[nulPos] != 0u ) {
			++nulPos;
		}
		if ( nulPos >= packet.size() ) {
			return OscCodecStatus::TruncatedPayload;
		}
		const size_t strLen = nulPos - ioPos;
		const size_t paddedLen = detail::oscPaddedStringBytes( strLen );
		if ( paddedLen > ( packet.size() - ioPos ) ) {
			return OscCodecStatus::TruncatedPayload;
		}
		for ( size_t k = strLen; k < paddedLen; ++k ) {
			if ( packet[ioPos + k] != 0u ) {
				return OscCodecStatus::NonZeroPadding;
			}
		}
		outStr = std::string_view( reinterpret_cast<const char*>( packet.data() + ioPos ), strLen );
		ioPos += paddedLen;
		return OscCodecStatus::Ok;
	}
};

// ============================================================================
// 2. Native Non-Blocking POSIX Loopback UDP Transport (127.0.0.1, Zero-Alloc)
// ============================================================================

class LoopbackUdpSocket {
public:
	LoopbackUdpSocket() = default;
	LoopbackUdpSocket( const LoopbackUdpSocket& ) = delete;
	LoopbackUdpSocket& operator=( const LoopbackUdpSocket& ) = delete;

	LoopbackUdpSocket( LoopbackUdpSocket&& other ) noexcept
		: fd_( std::exchange( other.fd_, -1 ) ), boundPort_( std::exchange( other.boundPort_, 0u ) ) {}

	LoopbackUdpSocket& operator=( LoopbackUdpSocket&& other ) noexcept {
		if ( this != &other ) {
			close();
			fd_ = std::exchange( other.fd_, -1 );
			boundPort_ = std::exchange( other.boundPort_, 0u );
		}
		return *this;
	}

	~LoopbackUdpSocket() noexcept { close(); }

	[[nodiscard]] bool openLoopback( uint16_t requestedPort = 0u, uint32_t recvBufBytes = 65536u ) noexcept {
		close();
		const int s = ::socket( AF_INET, SOCK_DGRAM, 0 );
		if ( s < 0 ) {
			return false;
		}
		const int reuse = 1;
		(void)::setsockopt( s, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof( reuse ) );
		const int bufSz = static_cast<int>( std::min<uint32_t>( recvBufBytes, 1u << 22u ) );
		(void)::setsockopt( s, SOL_SOCKET, SO_RCVBUF, &bufSz, sizeof( bufSz ) );
		(void)::setsockopt( s, SOL_SOCKET, SO_SNDBUF, &bufSz, sizeof( bufSz ) );

		const int flags = ::fcntl( s, F_GETFL, 0 );
		if ( flags < 0 || ::fcntl( s, F_SETFL, flags | O_NONBLOCK ) != 0 ) {
			::close( s );
			return false;
		}

		sockaddr_in addr{};
		addr.sin_family = AF_INET;
		addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
		addr.sin_port = htons( requestedPort );
		if ( ::bind( s, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) ) != 0 ) {
			::close( s );
			return false;
		}

		sockaddr_in bound{};
		socklen_t len = sizeof( bound );
		if ( ::getsockname( s, reinterpret_cast<sockaddr*>( &bound ), &len ) != 0 ) {
			::close( s );
			return false;
		}
		fd_ = s;
		boundPort_ = ntohs( bound.sin_port );
		return true;
	}

	void close() noexcept {
		if ( fd_ >= 0 ) {
			::close( fd_ );
			fd_ = -1;
		}
		boundPort_ = 0u;
	}

	[[nodiscard]] bool isOpen() const noexcept { return fd_ >= 0; }
	[[nodiscard]] uint16_t boundPort() const noexcept { return boundPort_; }

	[[nodiscard]] bool sendToLoopback( uint16_t dstPort, std::span<const uint8_t> payload ) const noexcept {
		if ( fd_ < 0 || dstPort == 0u || payload.empty() ) {
			return false;
		}
		sockaddr_in dst{};
		dst.sin_family = AF_INET;
		dst.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
		dst.sin_port = htons( dstPort );
		const ssize_t sent = ::sendto( fd_, payload.data(), payload.size(), 0,
									   reinterpret_cast<const sockaddr*>( &dst ), sizeof( dst ) );
		return sent == static_cast<ssize_t>( payload.size() );
	}

	[[nodiscard]] size_t receiveNonBlocking( std::span<uint8_t> outBuf ) const noexcept {
		if ( fd_ < 0 || outBuf.empty() ) {
			return 0u;
		}
		const ssize_t got = ::recvfrom( fd_, outBuf.data(), outBuf.size(), 0, nullptr, nullptr );
		return ( got > 0 ) ? static_cast<size_t>( got ) : 0u;
	}

private:
	int fd_ = -1;
	uint16_t boundPort_ = 0u;
};

// ============================================================================
// 3. Real-Time Audio-to-FACS Formant/Sibilant & Onset Driver (Zero-Alloc!)
//    + Seamless Bridge to engine::rigging::frontier::FacialControlInput
// ============================================================================

class AudioToFacsDriver {
public:
	AudioToFacsDriver() = default;

	void configure( const LiveLinkAndVirtualProductionConfig& cfg ) noexcept {
		cfg_ = cfg;
		reset();
	}

	void reset() noexcept {
		envVoice_ = 0.0f;
		prevVoiceRaw_ = 0.0f;
		envOnset_ = 0.0f;
		envJaw_ = 0.0f;
		envFunnel_ = 0.0f;
		envPucker_ = 0.0f;
		envSmile_ = 0.0f;
		envBrow_ = 0.0f;
		envMicroBlink_ = 0.0f;
		blinkCooldownSec_ = 0.0f;
	}

	// Analyzes one PCM frame and updates ARKit 52 blendshapes smoothly with strictly zero allocations.
	[[nodiscard]] AudioToFacsFeatures processFrame( std::span<const float> pcm, float sampleRateHz,
													ArKit52FacialFrame& ioFrame ) noexcept {
		AudioToFacsFeatures out{};
		const size_t n = pcm.size();
		if ( n < 4u || sampleRateHz < 4000.0f ) {
			return out;
		}
		const float dt = static_cast<float>( n ) / sampleRateHz;

		float sqSum = 0.0f;
		uint32_t zeroCrossings = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const float s = std::isfinite( pcm[i] ) ? pcm[i] : 0.0f;
			sqSum += s * s;
			if ( i > 0u ) {
				const float prev = std::isfinite( pcm[i - 1u] ) ? pcm[i - 1u] : 0.0f;
				if ( ( prev >= 0.0f && s < 0.0f ) || ( prev < 0.0f && s >= 0.0f ) ) {
					++zeroCrossings;
				}
			}
		}
		out.broadbandRms = std::sqrt( sqSum / static_cast<float>( n ) );
		out.zeroCrossingRate = static_cast<float>( zeroCrossings ) / static_cast<float>( n - 1u );

		// Pitch / vocal fundamental band (F0)
		constexpr std::array<float, 3> kPitchBinsHz{ 130.0f, 185.0f, 250.0f };
		float pitchBestPower = 0.0f;
		float pitchSum = 0.0f;
		out.pitchHz = 185.0f;
		for ( const float hz : kPitchBinsHz ) {
			const float p = goertzelPower( pcm, hz, sampleRateHz );
			pitchSum += p;
			if ( p > pitchBestPower ) {
				pitchBestPower = p;
				out.pitchHz = hz;
			}
		}

		// Low formant F1 band (vowel openness / jaw drop)
		constexpr uint32_t kNumF1 = 4u;
		float f1Sum = 0.0f;
		float f1Weighted = 0.0f;
		for ( uint32_t k = 0u; k < kNumF1; ++k ) {
			const float frac = static_cast<float>( k ) / static_cast<float>( kNumF1 - 1u );
			const float hz = cfg_.audioToFacsF1LowHz + ( cfg_.audioToFacsF1HighHz - cfg_.audioToFacsF1LowHz ) * frac;
			const float p = goertzelPower( pcm, hz, sampleRateHz );
			f1Sum += p;
			f1Weighted += p * hz;
		}
		out.f1Energy = std::sqrt( f1Sum );
		out.f1CentroidHz = ( f1Sum > 1e-10f ) ? ( f1Weighted / f1Sum )
											  : ( 0.5f * ( cfg_.audioToFacsF1LowHz + cfg_.audioToFacsF1HighHz ) );

		// Mid formant F2 band (lip rounding vs spread)
		constexpr uint32_t kNumF2 = 5u;
		float f2Sum = 0.0f;
		float f2Weighted = 0.0f;
		for ( uint32_t k = 0u; k < kNumF2; ++k ) {
			const float frac = static_cast<float>( k ) / static_cast<float>( kNumF2 - 1u );
			const float hz = cfg_.audioToFacsF2LowHz + ( cfg_.audioToFacsF2HighHz - cfg_.audioToFacsF2LowHz ) * frac;
			const float p = goertzelPower( pcm, hz, sampleRateHz );
			f2Sum += p;
			f2Weighted += p * hz;
		}
		out.f2Energy = std::sqrt( f2Sum );
		out.f2CentroidHz = ( f2Sum > 1e-10f ) ? ( f2Weighted / f2Sum )
											  : ( 0.5f * ( cfg_.audioToFacsF2LowHz + cfg_.audioToFacsF2HighHz ) );

		// High / sibilant fricative band (/s/, /sh/, /f/)
		const float nyquistSafe = 0.45f * sampleRateHz;
		const std::array<float, 3> sibBins{
			std::min( cfg_.audioToFacsSibilantHz * 0.78f, nyquistSafe ),
			std::min( cfg_.audioToFacsSibilantHz, nyquistSafe ),
			std::min( cfg_.audioToFacsSibilantHz * 1.22f, nyquistSafe ),
		};
		float sibSum = 0.0f;
		for ( const float hz : sibBins ) {
			sibSum += goertzelPower( pcm, hz, sampleRateHz );
		}
		out.sibilantEnergy = std::sqrt( sibSum );

		const float rawVoice =
			detail::vpSmoothstep( cfg_.audioToFacsNoiseFloorRms, cfg_.audioToFacsNoiseFloorRms * 6.0f,
								  out.broadbandRms );
		envVoice_ = detail::vpExpFollow( envVoice_, rawVoice, dt, cfg_.audioToFacsAttackHz,
										 cfg_.audioToFacsReleaseHz );
		out.voiceActivity01 = envVoice_;

		const float rawOnset = std::clamp( ( rawVoice - prevVoiceRaw_ ) * 4.0f, 0.0f, 1.0f );
		prevVoiceRaw_ = rawVoice;
		envOnset_ = detail::vpExpFollow( envOnset_, rawOnset, dt, cfg_.audioToFacsAttackHz * 1.5f,
										 cfg_.audioToFacsReleaseHz * 0.8f );
		out.onsetEnvelope01 = envOnset_;

		const float totalBands = out.f1Energy + out.f2Energy + out.sibilantEnergy + 1e-6f;
		const float f1Share = out.f1Energy / totalBands;
		const float f2Share = out.f2Energy / totalBands;
		const float sibShare = out.sibilantEnergy / totalBands;
		const float zcrHigh = detail::vpSmoothstep( 0.16f, 0.42f, out.zeroCrossingRate );
		const float sibilantFactor = std::clamp( 0.78f * sibShare + 0.22f * zcrHigh, 0.0f, 1.0f );

		const float f2Span = std::max( cfg_.audioToFacsF2HighHz - cfg_.audioToFacsF2LowHz, 1.0f );
		const float lowF2Ratio = 1.0f - detail::vpSmoothstep( cfg_.audioToFacsF2LowHz + 0.15f * f2Span,
															  cfg_.audioToFacsF2LowHz + 0.65f * f2Span,
															  out.f2CentroidHz );
		const float highF2Ratio = detail::vpSmoothstep( cfg_.audioToFacsF2LowHz + 0.45f * f2Span,
														cfg_.audioToFacsF2LowHz + 0.85f * f2Span,
														out.f2CentroidHz );

		// Vowel / low-formant drives jawOpen; high-frequency sibilant suppresses jawOpen and narrows lips.
		const float rawJaw = std::clamp(
			rawVoice * ( 0.25f + 0.75f * f1Share ) * ( 1.0f - 0.88f * sibilantFactor ) * cfg_.audioToFacsJawGain,
			0.0f, 1.0f );
		const float rawFunnel = std::clamp(
			rawVoice * ( 0.55f * sibilantFactor + 0.45f * f2Share * lowF2Ratio ) * cfg_.audioToFacsFunnelGain,
			0.0f, 1.0f );
		const float rawPucker = std::clamp(
			rawVoice * ( 0.78f * sibilantFactor + 0.35f * f2Share * lowF2Ratio ) * cfg_.audioToFacsPuckerGain,
			0.0f, 1.0f );
		const float rawSmile = std::clamp(
			rawVoice * ( 0.65f * f2Share * highF2Ratio + 0.22f * sibilantFactor ) * cfg_.audioToFacsSmileGain,
			0.0f, 1.0f );

		const float pitchEmphasis =
			detail::vpSmoothstep( cfg_.audioToFacsNoiseFloorRms * 0.2f, cfg_.audioToFacsNoiseFloorRms * 3.0f,
								  std::sqrt( pitchSum ) );
		const float rawBrow = std::clamp(
			( 0.65f * envOnset_ + 0.35f * rawVoice * ( 0.35f + 0.65f * pitchEmphasis ) ) * cfg_.audioToFacsBrowGain,
			0.0f, 1.0f );

		if ( blinkCooldownSec_ > 0.0f ) {
			blinkCooldownSec_ = std::max( 0.0f, blinkCooldownSec_ - dt );
		}
		float rawMicroBlink = 0.0f;
		if ( rawOnset > 0.35f && blinkCooldownSec_ <= 0.0f ) {
			rawMicroBlink = std::clamp( rawOnset * cfg_.audioToFacsMicroBlinkGain, 0.0f, 1.0f );
			blinkCooldownSec_ = 0.25f;
		}

		envJaw_ = detail::vpExpFollow( envJaw_, rawJaw, dt, cfg_.audioToFacsAttackHz, cfg_.audioToFacsReleaseHz );
		envFunnel_ =
			detail::vpExpFollow( envFunnel_, rawFunnel, dt, cfg_.audioToFacsAttackHz, cfg_.audioToFacsReleaseHz );
		envPucker_ =
			detail::vpExpFollow( envPucker_, rawPucker, dt, cfg_.audioToFacsAttackHz, cfg_.audioToFacsReleaseHz );
		envSmile_ =
			detail::vpExpFollow( envSmile_, rawSmile, dt, cfg_.audioToFacsAttackHz, cfg_.audioToFacsReleaseHz );
		envBrow_ = detail::vpExpFollow( envBrow_, rawBrow, dt, cfg_.audioToFacsAttackHz * 0.65f,
										cfg_.audioToFacsReleaseHz * 0.75f );
		envMicroBlink_ = detail::vpExpFollow( envMicroBlink_, rawMicroBlink, dt, cfg_.audioToFacsAttackHz * 1.4f,
											  cfg_.audioToFacsReleaseHz );

		out.jawOpen = envJaw_;
		out.mouthFunnel = envFunnel_;
		out.mouthPucker = envPucker_;
		out.mouthSmile = envSmile_;
		out.browInnerUp = envBrow_;
		out.microBlink = envMicroBlink_;

		ioFrame.setWeight( ArKitBlendShape::JawOpen, envJaw_ );
		ioFrame.setWeight( ArKitBlendShape::MouthFunnel, envFunnel_ );
		ioFrame.setWeight( ArKitBlendShape::MouthPucker, envPucker_ );
		ioFrame.setWeight( ArKitBlendShape::MouthSmileLeft, envSmile_ );
		ioFrame.setWeight( ArKitBlendShape::MouthSmileRight, envSmile_ );
		ioFrame.setWeight( ArKitBlendShape::BrowInnerUp, envBrow_ );
		ioFrame.setWeight( ArKitBlendShape::EyeBlinkLeft, envMicroBlink_ );
		ioFrame.setWeight( ArKitBlendShape::EyeBlinkRight, envMicroBlink_ );
		ioFrame.valid = true;
		return out;
	}

private:
	[[nodiscard]] static float goertzelPower( std::span<const float> pcm, float targetHz,
											  float sampleRateHz ) noexcept {
		const size_t n = pcm.size();
		if ( n < 2u || sampleRateHz <= 1.0f || targetHz <= 0.0f || targetHz >= 0.49f * sampleRateHz ) {
			return 0.0f;
		}
		const float omega = kVpTwoPi * targetHz / sampleRateHz;
		const float coeff = 2.0f * std::cos( omega );
		const float invNMinus1 = 1.0f / static_cast<float>( n - 1u );
		float s1 = 0.0f;
		float s2 = 0.0f;
		for ( size_t i = 0u; i < n; ++i ) {
			const float u = static_cast<float>( i ) * invNMinus1;
			const float win = 0.5f - 0.5f * std::cos( kVpTwoPi * u );
			const float x = std::isfinite( pcm[i] ) ? pcm[i] : 0.0f;
			const float s0 = x * win + coeff * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		const float pwr = s1 * s1 + s2 * s2 - coeff * s1 * s2;
		const float norm = static_cast<float>( n ) * static_cast<float>( n );
		return std::max( 0.0f, pwr ) / std::max( 1.0f, norm );
	}

	LiveLinkAndVirtualProductionConfig cfg_{};
	float envVoice_ = 0.0f;
	float prevVoiceRaw_ = 0.0f;
	float envOnset_ = 0.0f;
	float envJaw_ = 0.0f;
	float envFunnel_ = 0.0f;
	float envPucker_ = 0.0f;
	float envSmile_ = 0.0f;
	float envBrow_ = 0.0f;
	float envMicroBlink_ = 0.0f;
	float blinkCooldownSec_ = 0.0f;
};

// Seamless zero-allocation adapter from ArKit52FacialFrame -> FacialRigSystem's FacialControlInput.
inline void applyArKit52ToFacialControlInput( const ArKit52FacialFrame& frame,
											  engine::rigging::frontier::FacialControlInput& outInput ) noexcept {
	using Au = engine::rigging::frontier::FacsActionUnit;
	outInput.setSymmetric( Au::AU1_InnerBrowRaiser, frame.weight( ArKitBlendShape::BrowInnerUp ) );
	outInput.setBilateral( Au::AU2_OuterBrowRaiser, frame.weight( ArKitBlendShape::BrowOuterUpLeft ),
						   frame.weight( ArKitBlendShape::BrowOuterUpRight ) );
	outInput.setBilateral( Au::AU4_BrowLowerer, frame.weight( ArKitBlendShape::BrowDownLeft ),
						   frame.weight( ArKitBlendShape::BrowDownRight ) );
	outInput.setBilateral( Au::AU5_UpperLidRaiser, frame.weight( ArKitBlendShape::EyeWideLeft ),
						   frame.weight( ArKitBlendShape::EyeWideRight ) );
	outInput.setBilateral( Au::AU6_CheekRaiser, frame.weight( ArKitBlendShape::CheekSquintLeft ),
						   frame.weight( ArKitBlendShape::CheekSquintRight ) );
	outInput.setBilateral( Au::AU7_LidTightener, frame.weight( ArKitBlendShape::EyeSquintLeft ),
						   frame.weight( ArKitBlendShape::EyeSquintRight ) );
	outInput.setBilateral( Au::AU9_NoseWrinkler, frame.weight( ArKitBlendShape::NoseSneerLeft ),
						   frame.weight( ArKitBlendShape::NoseSneerRight ) );
	outInput.setBilateral( Au::AU10_UpperLipRaiser, frame.weight( ArKitBlendShape::MouthUpperUpLeft ),
						   frame.weight( ArKitBlendShape::MouthUpperUpRight ) );
	outInput.setBilateral( Au::AU12_LipCornerPuller, frame.weight( ArKitBlendShape::MouthSmileLeft ),
						   frame.weight( ArKitBlendShape::MouthSmileRight ) );
	outInput.setSymmetric( Au::AU13_CheekPuffer, frame.weight( ArKitBlendShape::CheekPuff ) );
	outInput.setBilateral( Au::AU14_Dimpler, frame.weight( ArKitBlendShape::MouthDimpleLeft ),
						   frame.weight( ArKitBlendShape::MouthDimpleRight ) );
	outInput.setBilateral( Au::AU15_LipCornerDepressor, frame.weight( ArKitBlendShape::MouthFrownLeft ),
						   frame.weight( ArKitBlendShape::MouthFrownRight ) );
	outInput.setBilateral( Au::AU16_LowerLipDepressor, frame.weight( ArKitBlendShape::MouthLowerDownLeft ),
						   frame.weight( ArKitBlendShape::MouthLowerDownRight ) );
	outInput.setSymmetric( Au::AU18_LipPuckerer, frame.weight( ArKitBlendShape::MouthPucker ) );
	outInput.setBilateral( Au::AU20_LipStretcher, frame.weight( ArKitBlendShape::MouthStretchLeft ),
						   frame.weight( ArKitBlendShape::MouthStretchRight ) );
	outInput.setSymmetric( Au::AU22_LipFunneler, frame.weight( ArKitBlendShape::MouthFunnel ) );
	outInput.setBilateral( Au::AU24_LipPressor, frame.weight( ArKitBlendShape::MouthPressLeft ),
						   frame.weight( ArKitBlendShape::MouthPressRight ) );
	outInput.setSymmetric( Au::AU26_JawDrop, frame.weight( ArKitBlendShape::JawOpen ) );
	outInput.setBilateral( Au::AU45_Blink, frame.weight( ArKitBlendShape::EyeBlinkLeft ),
						   frame.weight( ArKitBlendShape::EyeBlinkRight ) );
	outInput.setSymmetric( Au::JawThrust, frame.weight( ArKitBlendShape::JawForward ) );
	outInput.setSymmetric( Au::TongueTipUp, frame.weight( ArKitBlendShape::TongueOut ) );

	const float yawRad = 0.5f * ( frame.leftEyeYawPitchRad.x + frame.rightEyeYawPitchRad.x );
	const float pitchRad = 0.5f * ( frame.leftEyeYawPitchRad.y + frame.rightEyeYawPitchRad.y );
	outInput.targetGazeYawDeg = yawRad * kVpRadToDeg;
	outInput.targetGazePitchDeg = pitchRad * kVpRadToDeg;
}

// ============================================================================
// 4. OpenColorIO (OCIO v2) Interchange Pipeline: .ocio + ASC CDL + .cube 1D/3D
// ============================================================================

class OcioColorPipeline {
public:
	OcioColorPipeline() = default;

	void clear() {
		doc_ = OcioConfigDocument{};
		cdl_ = AscCdlGrade{};
		lut1d_ = CubeLut1D{};
		lut3d_ = CubeLut3D{};
		colorMatrix_ = engine::color::colorIdentityMat3();
		hasColorMatrix_ = false;
	}

	// Parses OCIO v1/v2 YAML-subset configs (roles, displays/views, colorspaces) bounded by cfg.
	[[nodiscard]] bool parseOcioConfig( std::string_view yamlText,
										const LiveLinkAndVirtualProductionConfig& cfg,
										std::string* errorOut = nullptr ) {
		auto fail = [&]( const std::string& msg ) -> bool {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
			return false;
		};

		OcioConfigDocument parsed{};
		bool sawProfileVersion = false;

		enum class Section : uint8_t { Root, Roles, Displays, Colorspaces, Other };
		Section section = Section::Root;
		int displayIndent = -1;
		int viewBlockIndent = -1;
		int csItemIndent = -1;
		bool inViewBlock = false;
		bool inColorSpaceBlock = false;

		std::istringstream iss{ std::string( yamlText ) };
		std::string rawLine;
		uint32_t lineNo = 0u;

		while ( std::getline( iss, rawLine ) ) {
			++lineNo;
			// Strip comments outside quotes.
			bool inSingle = false;
			bool inDouble = false;
			for ( size_t i = 0u; i < rawLine.size(); ++i ) {
				const char ch = rawLine[i];
				if ( ch == '\'' && !inDouble ) {
					inSingle = !inSingle;
				} else if ( ch == '"' && !inSingle ) {
					inDouble = !inDouble;
				} else if ( ch == '#' && !inSingle && !inDouble ) {
					rawLine.resize( i );
					break;
				}
			}

			size_t indent = 0u;
			while ( indent < rawLine.size() && rawLine[indent] == ' ' ) {
				++indent;
			}
			const std::string_view trimmed = detail::trimAscii( rawLine );
			if ( trimmed.empty() ) {
				continue;
			}

			// Top-level key transition (indent == 0).
			if ( indent == 0u ) {
				inViewBlock = false;
				inColorSpaceBlock = false;
				displayIndent = -1;
				viewBlockIndent = -1;
				csItemIndent = -1;

				const size_t colon = trimmed.find( ':' );
				if ( colon == std::string_view::npos ) {
					return fail( "Malformed top-level OCIO line " + std::to_string( lineNo ) );
				}
				const std::string_view key = detail::trimAscii( trimmed.substr( 0u, colon ) );
				const std::string_view val = detail::unquoteAscii( trimmed.substr( colon + 1u ) );

				if ( key == "ocio_profile_version" ) {
					uint32_t maj = 0u;
					uint32_t minV = 0u;
					const size_t dot = val.find( '.' );
					const std::string_view majPart = ( dot == std::string_view::npos ) ? val : val.substr( 0u, dot );
					const auto majRes =
						std::from_chars( majPart.data(), majPart.data() + majPart.size(), maj );
					if ( majRes.ec != std::errc{} || majRes.ptr != majPart.data() + majPart.size() ) {
						return fail( "Invalid ocio_profile_version at line " + std::to_string( lineNo ) );
					}
					if ( dot != std::string_view::npos ) {
						const std::string_view minPart = val.substr( dot + 1u );
						const auto minRes =
							std::from_chars( minPart.data(), minPart.data() + minPart.size(), minV );
						if ( minRes.ec != std::errc{} || minRes.ptr != minPart.data() + minPart.size() ) {
							return fail( "Invalid ocio_profile_version minor at line " +
										 std::to_string( lineNo ) );
						}
					}
					if ( maj < 1u || maj > 2u ) {
						return fail( "Unsupported ocio_profile_version " + std::to_string( maj ) );
					}
					parsed.majorVersion = maj;
					parsed.minorVersion = minV;
					sawProfileVersion = true;
					section = Section::Root;
				} else if ( key == "description" ) {
					parsed.description = std::string( val );
					section = Section::Root;
				} else if ( key == "roles" ) {
					section = Section::Roles;
				} else if ( key == "displays" ) {
					section = Section::Displays;
				} else if ( key == "colorspaces" ) {
					section = Section::Colorspaces;
				} else {
					section = Section::Other;
				}
				continue;
			}

			if ( section == Section::Roles ) {
				const size_t colon = trimmed.find( ':' );
				if ( colon == std::string_view::npos ) {
					return fail( "Malformed OCIO role entry at line " + std::to_string( lineNo ) );
				}
				const std::string_view rk = detail::unquoteAscii( trimmed.substr( 0u, colon ) );
				const std::string_view rv = detail::unquoteAscii( trimmed.substr( colon + 1u ) );
				if ( rk.empty() || rv.empty() ) {
					return fail( "Empty OCIO role key/value at line " + std::to_string( lineNo ) );
				}
				parsed.roles.push_back( OcioRoleEntry{ std::string( rk ), std::string( rv ) } );
			} else if ( section == Section::Displays ) {
				if ( trimmed.starts_with( "- " ) ) {
					if ( parsed.displays.empty() ) {
						return fail( "OCIO view declared before display at line " + std::to_string( lineNo ) );
					}
					OcioDisplayEntry& curDisp = parsed.displays.back();
					if ( curDisp.views.size() >= cfg.ocioMaxViewsPerDisplay ) {
						return fail( "OCIO view count exceeds configured ocio_max_views_per_display" );
					}
					OcioDisplayView view{};
					const size_t braceL = trimmed.find( '{' );
					const size_t braceR = trimmed.rfind( '}' );
					if ( braceL != std::string_view::npos && braceR != std::string_view::npos && braceR > braceL ) {
						const std::string_view inner = trimmed.substr( braceL + 1u, braceR - braceL - 1u );
						parseInlineFlowMap( inner, [&]( std::string_view k, std::string_view v ) {
							if ( k == "name" ) {
								view.name = std::string( v );
							} else if ( k == "colorspace" || k == "view_transform" ) {
								if ( view.colorspace.empty() || k == "colorspace" ) {
									view.colorspace = std::string( v );
								}
							} else if ( k == "looks" ) {
								view.looks = std::string( v );
							}
						} );
						curDisp.views.push_back( std::move( view ) );
						inViewBlock = false;
					} else {
						curDisp.views.push_back( std::move( view ) );
						inViewBlock = true;
						viewBlockIndent = static_cast<int>( indent );
					}
				} else if ( inViewBlock && static_cast<int>( indent ) > viewBlockIndent ) {
					const size_t colon = trimmed.find( ':' );
					if ( colon != std::string_view::npos && !parsed.displays.empty() &&
						 !parsed.displays.back().views.empty() ) {
						const std::string_view k = detail::trimAscii( trimmed.substr( 0u, colon ) );
						const std::string_view v = detail::unquoteAscii( trimmed.substr( colon + 1u ) );
						OcioDisplayView& curView = parsed.displays.back().views.back();
						if ( k == "name" ) {
							curView.name = std::string( v );
						} else if ( k == "colorspace" ) {
							curView.colorspace = std::string( v );
						} else if ( k == "looks" ) {
							curView.looks = std::string( v );
						}
					}
				} else {
					inViewBlock = false;
					if ( displayIndent < 0 ) {
						displayIndent = static_cast<int>( indent );
					}
					if ( static_cast<int>( indent ) == displayIndent && trimmed.back() == ':' ) {
						if ( parsed.displays.size() >= cfg.ocioMaxDisplays ) {
							return fail( "OCIO display count exceeds configured ocio_max_displays" );
						}
						const std::string_view dispName =
							detail::unquoteAscii( trimmed.substr( 0u, trimmed.size() - 1u ) );
						if ( dispName.empty() ) {
							return fail( "Empty OCIO display name at line " + std::to_string( lineNo ) );
						}
						parsed.displays.push_back( OcioDisplayEntry{ std::string( dispName ), {} } );
					}
				}
			} else if ( section == Section::Colorspaces ) {
				if ( trimmed.starts_with( "- !<ColorSpace>" ) || trimmed == "-" ) {
					if ( parsed.colorspaces.size() >= cfg.ocioMaxColorspaces ) {
						return fail( "OCIO colorspace count exceeds configured ocio_max_colorspaces" );
					}
					parsed.colorspaces.push_back( OcioColorSpaceEntry{} );
					inColorSpaceBlock = true;
					csItemIndent = static_cast<int>( indent );
				} else if ( inColorSpaceBlock && !parsed.colorspaces.empty() &&
							static_cast<int>( indent ) <= csItemIndent + 4 ) {
					const size_t colon = trimmed.find( ':' );
					if ( colon != std::string_view::npos ) {
						const std::string_view k = detail::trimAscii( trimmed.substr( 0u, colon ) );
						const std::string_view v = detail::unquoteAscii( trimmed.substr( colon + 1u ) );
						OcioColorSpaceEntry& cs = parsed.colorspaces.back();
						if ( k == "name" ) {
							cs.name = std::string( v );
							cs.hasEngineSpaceMapping =
								detail::mapOcioNameToEngineColorSpace( cs.name, cs.mappedEngineSpace );
						} else if ( k == "family" ) {
							cs.family = std::string( v );
						} else if ( k == "bitdepth" ) {
							cs.bitdepth = std::string( v );
						} else if ( k == "encoding" ) {
							cs.encoding = std::string( v );
						} else if ( k == "isdata" ) {
							const std::string low = detail::asciiLower( v );
							cs.isData = ( low == "true" || low == "1" || low == "yes" );
						}
					}
				}
			}
		}

		if ( !sawProfileVersion ) {
			return fail( "Missing required ocio_profile_version in OCIO config" );
		}
		for ( const OcioColorSpaceEntry& cs : parsed.colorspaces ) {
			if ( cs.name.empty() ) {
				return fail( "OCIO ColorSpace entry missing required 'name' field" );
			}
		}
		doc_ = std::move( parsed );
		return true;
	}

	[[nodiscard]] bool parseCubeLut1D( std::string_view cubeText,
									   const LiveLinkAndVirtualProductionConfig& cfg,
									   std::string* errorOut = nullptr ) {
		auto fail = [&]( const std::string& msg ) -> bool {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
			return false;
		};

		CubeLut1D out{};
		std::istringstream iss{ std::string( cubeText ) };
		std::string line;
		uint32_t lineNo = 0u;
		while ( std::getline( iss, line ) ) {
			++lineNo;
			const size_t hashPos = line.find( '#' );
			if ( hashPos != std::string::npos ) {
				line.resize( hashPos );
			}
			const std::string_view trimmed = detail::trimAscii( line );
			if ( trimmed.empty() ) {
				continue;
			}
			if ( trimmed.starts_with( "TITLE" ) ) {
				const size_t q0 = trimmed.find( '"' );
				const size_t q1 = trimmed.rfind( '"' );
				if ( q0 != std::string_view::npos && q1 != std::string_view::npos && q1 > q0 ) {
					out.title = std::string( trimmed.substr( q0 + 1u, q1 - q0 - 1u ) );
				}
				continue;
			}
			if ( trimmed.starts_with( "LUT_3D_SIZE" ) ) {
				return fail( "Expected 1D .cube LUT, found LUT_3D_SIZE at line " + std::to_string( lineNo ) );
			}
			if ( trimmed.starts_with( "LUT_1D_SIZE" ) ) {
				if ( out.size != 0u ) {
					return fail( "Duplicate LUT_1D_SIZE at line " + std::to_string( lineNo ) );
				}
				std::istringstream ls{ std::string( trimmed.substr( 11u ) ) };
				uint32_t sz = 0u;
				std::string extra;
				if ( !( ls >> sz ) || ( ls >> extra ) || sz < 2u || sz > cfg.ocioMax1dLutSize ) {
					return fail( "LUT_1D_SIZE out of configured range [2.." +
								 std::to_string( cfg.ocioMax1dLutSize ) + "] at line " +
								 std::to_string( lineNo ) );
				}
				out.size = sz;
				out.table.reserve( sz );
				continue;
			}
			if ( trimmed.starts_with( "DOMAIN_MIN" ) ) {
				std::istringstream ls{ std::string( trimmed.substr( 10u ) ) };
				float r = 0.0f;
				float g = 0.0f;
				float b = 0.0f;
				if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
					return fail( "Malformed DOMAIN_MIN at line " + std::to_string( lineNo ) );
				}
				out.domainMin = simd_make_float3( r, g, b );
				continue;
			}
			if ( trimmed.starts_with( "DOMAIN_MAX" ) ) {
				std::istringstream ls{ std::string( trimmed.substr( 10u ) ) };
				float r = 1.0f;
				float g = 1.0f;
				float b = 1.0f;
				if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
					return fail( "Malformed DOMAIN_MAX at line " + std::to_string( lineNo ) );
				}
				out.domainMax = simd_make_float3( r, g, b );
				continue;
			}
			std::istringstream ls{ std::string( trimmed ) };
			float r = 0.0f;
			float g = 0.0f;
			float b = 0.0f;
			if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
				return fail( "Malformed 1D .cube entry at line " + std::to_string( lineNo ) );
			}
			out.table.push_back( simd_make_float3( r, g, b ) );
		}

		if ( out.size < 2u || out.table.size() != out.size ) {
			return fail( "1D .cube entry count mismatch" );
		}
		if ( out.domainMax.x <= out.domainMin.x || out.domainMax.y <= out.domainMin.y ||
			 out.domainMax.z <= out.domainMin.z ) {
			return fail( "Invalid 1D .cube domain bounds" );
		}
		lut1d_ = std::move( out );
		return true;
	}

	[[nodiscard]] bool parseCubeLut3D( std::string_view cubeText,
									   const LiveLinkAndVirtualProductionConfig& cfg,
									   std::string* errorOut = nullptr ) {
		auto fail = [&]( const std::string& msg ) -> bool {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
			return false;
		};

		CubeLut3D out{};
		std::istringstream iss{ std::string( cubeText ) };
		std::string line;
		uint32_t lineNo = 0u;
		while ( std::getline( iss, line ) ) {
			++lineNo;
			const size_t hashPos = line.find( '#' );
			if ( hashPos != std::string::npos ) {
				line.resize( hashPos );
			}
			const std::string_view trimmed = detail::trimAscii( line );
			if ( trimmed.empty() ) {
				continue;
			}
			if ( trimmed.starts_with( "TITLE" ) ) {
				const size_t q0 = trimmed.find( '"' );
				const size_t q1 = trimmed.rfind( '"' );
				if ( q0 != std::string_view::npos && q1 != std::string_view::npos && q1 > q0 ) {
					out.title = std::string( trimmed.substr( q0 + 1u, q1 - q0 - 1u ) );
				}
				continue;
			}
			if ( trimmed.starts_with( "LUT_1D_SIZE" ) ) {
				return fail( "Expected 3D .cube LUT, found LUT_1D_SIZE at line " + std::to_string( lineNo ) );
			}
			if ( trimmed.starts_with( "LUT_3D_SIZE" ) ) {
				if ( out.edgeDim != 0u ) {
					return fail( "Duplicate LUT_3D_SIZE at line " + std::to_string( lineNo ) );
				}
				std::istringstream ls{ std::string( trimmed.substr( 11u ) ) };
				uint32_t dim = 0u;
				std::string extra;
				if ( !( ls >> dim ) || ( ls >> extra ) || dim < 2u || dim > cfg.ocioMax3dLutEdge ) {
					return fail( "LUT_3D_SIZE out of configured range [2.." +
								 std::to_string( cfg.ocioMax3dLutEdge ) + "] at line " +
								 std::to_string( lineNo ) );
				}
				out.edgeDim = dim;
				out.table.reserve( static_cast<size_t>( dim ) * dim * dim );
				continue;
			}
			if ( trimmed.starts_with( "DOMAIN_MIN" ) ) {
				std::istringstream ls{ std::string( trimmed.substr( 10u ) ) };
				float r = 0.0f;
				float g = 0.0f;
				float b = 0.0f;
				if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
					return fail( "Malformed DOMAIN_MIN at line " + std::to_string( lineNo ) );
				}
				out.domainMin = simd_make_float3( r, g, b );
				continue;
			}
			if ( trimmed.starts_with( "DOMAIN_MAX" ) ) {
				std::istringstream ls{ std::string( trimmed.substr( 10u ) ) };
				float r = 1.0f;
				float g = 1.0f;
				float b = 1.0f;
				if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
					return fail( "Malformed DOMAIN_MAX at line " + std::to_string( lineNo ) );
				}
				out.domainMax = simd_make_float3( r, g, b );
				continue;
			}
			std::istringstream ls{ std::string( trimmed ) };
			float r = 0.0f;
			float g = 0.0f;
			float b = 0.0f;
			if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
				return fail( "Malformed 3D .cube entry at line " + std::to_string( lineNo ) );
			}
			out.table.push_back( simd_make_float3( r, g, b ) );
		}

		if ( out.edgeDim < 2u ) {
			return fail( "Missing LUT_3D_SIZE directive" );
		}
		const size_t expected = static_cast<size_t>( out.edgeDim ) * out.edgeDim * out.edgeDim;
		if ( out.table.size() != expected ) {
			return fail( "3D .cube entry count mismatch" );
		}
		if ( out.domainMax.x <= out.domainMin.x || out.domainMax.y <= out.domainMin.y ||
			 out.domainMax.z <= out.domainMin.z ) {
			return fail( "Invalid 3D .cube domain bounds" );
		}
		lut3d_ = std::move( out );
		return true;
	}

	void setAscCdl( const AscCdlGrade& grade ) noexcept { cdl_ = grade; }

	void setColorSpaceTransform( engine::color::ColorSpaceId srcSpace, engine::color::ColorSpaceId dstSpace,
								 engine::color::ChromaticAdaptationMethod method =
									 engine::color::kAdaptationCat16 ) noexcept {
		const engine::color::ChromaticAdaptationMethod safeMethod =
			( method == engine::color::kAdaptationNone || method == engine::color::kAdaptationBradford ||
			  method == engine::color::kAdaptationCat16 )
				? method
				: engine::color::kAdaptationCat16;
		colorMatrix_ = engine::color::buildColorSpaceConvertMatrix( srcSpace, dstSpace, safeMethod );
		hasColorMatrix_ = ( srcSpace != dstSpace );
	}

	// Zero-allocation evaluation: gamut matrix -> ASC CDL -> 1D shaper LUT -> 3D Tetrahedral LUT.
	[[nodiscard]] simd_float3 evaluate( simd_float3 rgb ) const noexcept {
		simd_float3 c = rgb;
		if ( hasColorMatrix_ ) {
			c = engine::color::colorMulMat3Vec( colorMatrix_, c );
		}
		if ( !cdl_.isIdentity() ) {
			c = cdl_.apply( c );
		}
		if ( lut1d_.valid() ) {
			c = lut1d_.sample( c );
		}
		if ( lut3d_.valid() ) {
			c = lut3d_.sampleTetrahedral( c );
		}
		return c;
	}

	[[nodiscard]] const OcioConfigDocument& document() const noexcept { return doc_; }
	[[nodiscard]] const AscCdlGrade& ascCdl() const noexcept { return cdl_; }
	[[nodiscard]] const CubeLut1D& lut1D() const noexcept { return lut1d_; }
	[[nodiscard]] const CubeLut3D& lut3D() const noexcept { return lut3d_; }

	// Analytic .cube generators for offline baking & exact verification proofs.
	template <class Fn>
	[[nodiscard]] static std::string generateCubeLut3DText( uint32_t edgeDim, std::string_view title, Fn&& fn,
															simd_float3 domMin = { 0.0f, 0.0f, 0.0f },
															simd_float3 domMax = { 1.0f, 1.0f, 1.0f } ) {
		std::ostringstream oss;
		oss.precision( 8 );
		oss << "TITLE \"" << title << "\"\n";
		oss << "LUT_3D_SIZE " << edgeDim << "\n";
		oss << "DOMAIN_MIN " << domMin.x << ' ' << domMin.y << ' ' << domMin.z << "\n";
		oss << "DOMAIN_MAX " << domMax.x << ' ' << domMax.y << ' ' << domMax.z << "\n";
		const float inv = ( edgeDim > 1u ) ? ( 1.0f / static_cast<float>( edgeDim - 1u ) ) : 0.0f;
		for ( uint32_t b = 0u; b < edgeDim; ++b ) {
			const float fb = domMin.z + ( domMax.z - domMin.z ) * ( static_cast<float>( b ) * inv );
			for ( uint32_t g = 0u; g < edgeDim; ++g ) {
				const float fg = domMin.y + ( domMax.y - domMin.y ) * ( static_cast<float>( g ) * inv );
				for ( uint32_t r = 0u; r < edgeDim; ++r ) {
					const float fr = domMin.x + ( domMax.x - domMin.x ) * ( static_cast<float>( r ) * inv );
					const simd_float3 v = fn( simd_make_float3( fr, fg, fb ) );
					oss << v.x << ' ' << v.y << ' ' << v.z << '\n';
				}
			}
		}
		return oss.str();
	}

	template <class Fn>
	[[nodiscard]] static std::string generateCubeLut1DText( uint32_t size, std::string_view title, Fn&& fn,
															simd_float3 domMin = { 0.0f, 0.0f, 0.0f },
															simd_float3 domMax = { 1.0f, 1.0f, 1.0f } ) {
		std::ostringstream oss;
		oss.precision( 8 );
		oss << "TITLE \"" << title << "\"\n";
		oss << "LUT_1D_SIZE " << size << "\n";
		oss << "DOMAIN_MIN " << domMin.x << ' ' << domMin.y << ' ' << domMin.z << "\n";
		oss << "DOMAIN_MAX " << domMax.x << ' ' << domMax.y << ' ' << domMax.z << "\n";
		const float inv = ( size > 1u ) ? ( 1.0f / static_cast<float>( size - 1u ) ) : 0.0f;
		for ( uint32_t i = 0u; i < size; ++i ) {
			const float t = static_cast<float>( i ) * inv;
			const simd_float3 inRgb = simd_make_float3( domMin.x + ( domMax.x - domMin.x ) * t,
														domMin.y + ( domMax.y - domMin.y ) * t,
														domMin.z + ( domMax.z - domMin.z ) * t );
			const simd_float3 v = fn( inRgb );
			oss << v.x << ' ' << v.y << ' ' << v.z << '\n';
		}
		return oss.str();
	}

private:
	template <class Fn>
	static void parseInlineFlowMap( std::string_view inner, Fn&& onPair ) {
		size_t pos = 0u;
		while ( pos < inner.size() ) {
			size_t end = pos;
			bool inSingle = false;
			bool inDouble = false;
			while ( end < inner.size() ) {
				const char ch = inner[end];
				if ( ch == '\'' && !inDouble ) {
					inSingle = !inSingle;
				} else if ( ch == '"' && !inSingle ) {
					inDouble = !inDouble;
				} else if ( ch == ',' && !inSingle && !inDouble ) {
					break;
				}
				++end;
			}
			const std::string_view item = detail::trimAscii( inner.substr( pos, end - pos ) );
			const size_t colon = item.find( ':' );
			if ( colon != std::string_view::npos ) {
				onPair( detail::trimAscii( item.substr( 0u, colon ) ),
						detail::unquoteAscii( item.substr( colon + 1u ) ) );
			}
			pos = ( end < inner.size() ) ? ( end + 1u ) : inner.size();
		}
	}

	OcioConfigDocument doc_{};
	AscCdlGrade cdl_{};
	CubeLut1D lut1d_{};
	CubeLut3D lut3d_{};
	engine::color::ColorMat3 colorMatrix_ = engine::color::colorIdentityMat3();
	bool hasColorMatrix_ = false;
};

// ============================================================================
// 5. Art-Net 4 (OpDmx 0x5000) & ANSI E1.31 sACN DMX512 Codec + Lighting Bridge
//    (100% Zero Heap Allocations!)
// ============================================================================

class DmxStageProtocol {
public:
	// Spec-compliant Art-Net 4 ArtDmx packet encoder (18-byte header + even 2..512 slots).
	[[nodiscard]] static DmxPacketStatus encodeArtNet4( const DmxUniverseFrame& frame,
														std::span<uint8_t> outBuf,
														size_t& outBytesWritten ) noexcept {
		outBytesWritten = 0u;
		if ( frame.universe > 0x7FFFu ) {
			return DmxPacketStatus::InvalidUniverse;
		}
		if ( frame.slotCount < 2u || frame.slotCount > kDmx512SlotCount || ( frame.slotCount % 2u ) != 0u ) {
			return DmxPacketStatus::InvalidLength;
		}
		const size_t totalBytes = kArtNetDmxHeaderBytes + static_cast<size_t>( frame.slotCount );
		if ( totalBytes > outBuf.size() ) {
			return DmxPacketStatus::BufferTooSmall;
		}

		std::memcpy( outBuf.data(), kArtNetMagicHeader.data(), kArtNetMagicHeader.size() );
		detail::writeLe16( outBuf.data() + 8u, kArtNetOpCodeDmx );
		detail::writeBe16( outBuf.data() + 10u, kArtNetProtocolVersion );
		outBuf[12] = frame.sequence;
		outBuf[13] = frame.physicalPort;
		detail::writeLe16( outBuf.data() + 14u, static_cast<uint16_t>( frame.universe & 0x7FFFu ) );
		detail::writeBe16( outBuf.data() + 16u, frame.slotCount );
		std::memcpy( outBuf.data() + kArtNetDmxHeaderBytes, frame.slots.data(), frame.slotCount );

		outBytesWritten = totalBytes;
		return DmxPacketStatus::Ok;
	}

	// Spec-compliant Art-Net 4 ArtDmx decoder with strict magic, opcode, version & bounds validation.
	[[nodiscard]] static DmxPacketStatus decodeArtNet4( std::span<const uint8_t> packet,
														DmxUniverseFrame& outFrame ) noexcept {
		if ( packet.size() < kArtNetDmxHeaderBytes ) {
			return DmxPacketStatus::TruncatedPacket;
		}
		if ( std::memcmp( packet.data(), kArtNetMagicHeader.data(), kArtNetMagicHeader.size() ) != 0 ) {
			return DmxPacketStatus::InvalidMagic;
		}
		const uint16_t opCode = detail::readLe16( packet.data() + 8u );
		if ( opCode != kArtNetOpCodeDmx ) {
			return DmxPacketStatus::InvalidOpCodeOrVector;
		}
		const uint16_t protVer = detail::readBe16( packet.data() + 10u );
		if ( protVer < kArtNetProtocolVersion ) {
			return DmxPacketStatus::UnsupportedVersion;
		}
		if ( ( packet[15] & 0x80u ) != 0u ) {
			return DmxPacketStatus::InvalidUniverse;
		}
		const uint16_t universe = detail::readLe16( packet.data() + 14u );
		const uint16_t slotCount = detail::readBe16( packet.data() + 16u );
		if ( slotCount < 2u || slotCount > kDmx512SlotCount || ( slotCount % 2u ) != 0u ) {
			return DmxPacketStatus::InvalidLength;
		}
		if ( packet.size() < kArtNetDmxHeaderBytes + static_cast<size_t>( slotCount ) ) {
			return DmxPacketStatus::TruncatedPacket;
		}

		DmxUniverseFrame f{};
		f.protocol = DmxProtocolKind::ArtNet4;
		f.universe = universe;
		f.slotCount = slotCount;
		f.sequence = packet[12];
		f.physicalPort = packet[13];
		f.startCode = 0u;
		std::memcpy( f.slots.data(), packet.data() + kArtNetDmxHeaderBytes, slotCount );
		outFrame = f;
		return DmxPacketStatus::Ok;
	}

	// Spec-compliant ANSI E1.31-2018 sACN Data Packet encoder (126-byte header + 0..512 slots).
	[[nodiscard]] static DmxPacketStatus encodeSacnE131( const DmxUniverseFrame& frame,
														 std::span<uint8_t> outBuf,
														 size_t& outBytesWritten ) noexcept {
		outBytesWritten = 0u;
		if ( frame.universe < kSacnMinUniverse || frame.universe > kSacnMaxUniverse ) {
			return DmxPacketStatus::InvalidUniverse;
		}
		if ( frame.priority > kSacnMaxPriority ) {
			return DmxPacketStatus::InvalidPriority;
		}
		if ( frame.slotCount > kDmx512SlotCount ) {
			return DmxPacketStatus::InvalidLength;
		}
		const size_t totalBytes = kSacnDmxHeaderBytes + static_cast<size_t>( frame.slotCount );
		if ( totalBytes > outBuf.size() ) {
			return DmxPacketStatus::BufferTooSmall;
		}

		// --- Root Layer (bytes 0..37) ---
		detail::writeBe16( outBuf.data() + 0u, kSacnPreambleSize );
		detail::writeBe16( outBuf.data() + 2u, kSacnPostambleSize );
		std::memcpy( outBuf.data() + 4u, kSacnAcnPacketIdentifier.data(), kSacnAcnPacketIdentifier.size() );
		const uint16_t rootLen = static_cast<uint16_t>( totalBytes - 16u );
		detail::writeBe16( outBuf.data() + 16u, static_cast<uint16_t>( 0x7000u | ( rootLen & 0x0FFFu ) ) );
		detail::writeBe32( outBuf.data() + 18u, kSacnVectorRootData );
		std::memcpy( outBuf.data() + 22u, frame.cid.data(), 16u );

		// --- Framing Layer (bytes 38..114) ---
		const uint16_t framingLen = static_cast<uint16_t>( totalBytes - 38u );
		detail::writeBe16( outBuf.data() + 38u, static_cast<uint16_t>( 0x7000u | ( framingLen & 0x0FFFu ) ) );
		detail::writeBe32( outBuf.data() + 40u, kSacnVectorFrameData );
		std::memcpy( outBuf.data() + 44u, frame.sourceName.data(), 64u );
		outBuf[107] = 0u; // Guaranteed null termination per ANSI E1.31
		outBuf[108] = frame.priority;
		detail::writeBe16( outBuf.data() + 109u, frame.syncAddress );
		outBuf[111] = frame.sequence;
		outBuf[112] = frame.options;
		detail::writeBe16( outBuf.data() + 113u, frame.universe );

		// --- DMP Layer (bytes 115..125 + DMX slots) ---
		const uint16_t dmpLen = static_cast<uint16_t>( totalBytes - 115u );
		detail::writeBe16( outBuf.data() + 115u, static_cast<uint16_t>( 0x7000u | ( dmpLen & 0x0FFFu ) ) );
		outBuf[117] = kSacnVectorDmpSetProperty;
		outBuf[118] = kSacnDmpAddressTypeDataType;
		detail::writeBe16( outBuf.data() + 119u, 0x0000u ); // First Property Address
		detail::writeBe16( outBuf.data() + 121u, 0x0001u ); // Address Increment
		detail::writeBe16( outBuf.data() + 123u, static_cast<uint16_t>( 1u + frame.slotCount ) );
		outBuf[125] = frame.startCode;
		if ( frame.slotCount > 0u ) {
			std::memcpy( outBuf.data() + kSacnDmxHeaderBytes, frame.slots.data(), frame.slotCount );
		}

		outBytesWritten = totalBytes;
		return DmxPacketStatus::Ok;
	}

	// Spec-compliant ANSI E1.31-2018 sACN Data Packet decoder with bit-exact layer validation.
	[[nodiscard]] static DmxPacketStatus decodeSacnE131( std::span<const uint8_t> packet,
														 DmxUniverseFrame& outFrame ) noexcept {
		if ( packet.size() < kSacnDmxHeaderBytes ) {
			return DmxPacketStatus::TruncatedPacket;
		}
		if ( detail::readBe16( packet.data() + 0u ) != kSacnPreambleSize ||
			 detail::readBe16( packet.data() + 2u ) != kSacnPostambleSize ) {
			return DmxPacketStatus::InvalidMagic;
		}
		if ( std::memcmp( packet.data() + 4u, kSacnAcnPacketIdentifier.data(),
						  kSacnAcnPacketIdentifier.size() ) != 0 ) {
			return DmxPacketStatus::InvalidMagic;
		}

		const uint16_t rootFl = detail::readBe16( packet.data() + 16u );
		if ( ( rootFl & 0xF000u ) != 0x7000u ) {
			return DmxPacketStatus::InvalidLength;
		}
		const size_t rootLen = static_cast<size_t>( rootFl & 0x0FFFu );
		if ( rootLen < 110u || ( 16u + rootLen ) > packet.size() ) {
			return DmxPacketStatus::TruncatedPacket;
		}
		if ( detail::readBe32( packet.data() + 18u ) != kSacnVectorRootData ) {
			return DmxPacketStatus::InvalidOpCodeOrVector;
		}

		const uint16_t frameFl = detail::readBe16( packet.data() + 38u );
		if ( ( frameFl & 0xF000u ) != 0x7000u ) {
			return DmxPacketStatus::InvalidLength;
		}
		const size_t frameLen = static_cast<size_t>( frameFl & 0x0FFFu );
		if ( frameLen != ( rootLen - 22u ) || frameLen < 88u ) {
			return DmxPacketStatus::InvalidLength;
		}
		if ( detail::readBe32( packet.data() + 40u ) != kSacnVectorFrameData ) {
			return DmxPacketStatus::InvalidOpCodeOrVector;
		}

		const uint8_t priority = packet[108];
		if ( priority > kSacnMaxPriority ) {
			return DmxPacketStatus::InvalidPriority;
		}
		const uint16_t universe = detail::readBe16( packet.data() + 113u );
		if ( universe < kSacnMinUniverse || universe > kSacnMaxUniverse ) {
			return DmxPacketStatus::InvalidUniverse;
		}

		const uint16_t dmpFl = detail::readBe16( packet.data() + 115u );
		if ( ( dmpFl & 0xF000u ) != 0x7000u ) {
			return DmxPacketStatus::InvalidLength;
		}
		const size_t dmpLen = static_cast<size_t>( dmpFl & 0x0FFFu );
		if ( dmpLen != ( frameLen - 77u ) || dmpLen < 11u ) {
			return DmxPacketStatus::InvalidLength;
		}
		if ( packet[117] != kSacnVectorDmpSetProperty || packet[118] != kSacnDmpAddressTypeDataType ||
			 detail::readBe16( packet.data() + 119u ) != 0x0000u ||
			 detail::readBe16( packet.data() + 121u ) != 0x0001u ) {
			return DmxPacketStatus::InvalidOpCodeOrVector;
		}

		const uint16_t propValueCount = detail::readBe16( packet.data() + 123u );
		if ( propValueCount < 1u || propValueCount > ( kDmx512SlotCount + 1u ) ) {
			return DmxPacketStatus::InvalidLength;
		}
		if ( dmpLen != ( 10u + static_cast<size_t>( propValueCount ) ) ) {
			return DmxPacketStatus::InvalidLength;
		}
		const uint16_t slotCount = static_cast<uint16_t>( propValueCount - 1u );
		if ( ( kSacnDmxHeaderBytes + static_cast<size_t>( slotCount ) ) > packet.size() ) {
			return DmxPacketStatus::TruncatedPacket;
		}

		DmxUniverseFrame f{};
		f.protocol = DmxProtocolKind::SacnE131;
		f.universe = universe;
		f.slotCount = slotCount;
		f.priority = priority;
		f.syncAddress = detail::readBe16( packet.data() + 109u );
		f.sequence = packet[111];
		f.options = packet[112];
		f.startCode = packet[125];
		std::memcpy( f.cid.data(), packet.data() + 22u, 16u );
		std::memcpy( f.sourceName.data(), packet.data() + 44u, 64u );
		f.sourceName[63] = '\0';
		if ( slotCount > 0u ) {
			std::memcpy( f.slots.data(), packet.data() + kSacnDmxHeaderBytes, slotCount );
		}
		outFrame = f;
		return DmxPacketStatus::Ok;
	}

	// Auto-detect Art-Net 4 vs ANSI E1.31 sACN DMX packet.
	[[nodiscard]] static DmxPacketStatus decodeAny( std::span<const uint8_t> packet,
													DmxUniverseFrame& outFrame ) noexcept {
		if ( packet.size() >= kArtNetMagicHeader.size() &&
			 std::memcmp( packet.data(), kArtNetMagicHeader.data(), kArtNetMagicHeader.size() ) == 0 ) {
			return decodeArtNet4( packet, outFrame );
		}
		if ( packet.size() >= 16u &&
			 std::memcmp( packet.data() + 4u, kSacnAcnPacketIdentifier.data(),
						  kSacnAcnPacketIdentifier.size() ) == 0 ) {
			return decodeSacnE131( packet, outFrame );
		}
		return DmxPacketStatus::InvalidMagic;
	}

	[[nodiscard]] static bool isLiveLevelFrame( const DmxUniverseFrame& univ ) noexcept {
		if ( univ.startCode != kDmxStartCodeNull ) {
			return false;
		}
		if ( univ.protocol == DmxProtocolKind::SacnE131 &&
			 ( univ.options & ( kSacnOptionPreviewData | kSacnOptionStreamTerminated ) ) != 0u ) {
			return false;
		}
		return true;
	}

	// Inbound DMX512 -> LightingTrackAndAutomation AutomatedLightRigState (zero allocations).
	static void applyPatchToRigState( const DmxFixturePatch& patch, const DmxUniverseFrame& univ,
									  engine::render::lighting::tracks::AutomatedLightRigState& ioState ) noexcept {
		if ( !patch.isValid() || univ.universe != patch.universe || !isLiveLevelFrame( univ ) ) {
			return;
		}
		const uint16_t ch = patch.startChannel1Based;
		float dim01 = ioState.dimmerCommand01;
		float cctK = ioState.colorTemperatureK;
		simd_float3 rgbTint = ioState.resolvedLinearColorRgb;
		bool hasCct = false;
		bool hasRgb = false;

		switch ( patch.personality ) {
			case DmxFixturePersonality::DimmerOnly1Ch:
				dim01 = detail::dequantizeU8ToUnit( univ.channel1Based( ch ) );
				break;
			case DmxFixturePersonality::DimmerCct2Ch:
				dim01 = detail::dequantizeU8ToUnit( univ.channel1Based( ch ) );
				cctK = patch.minCctKelvin +
					   ( patch.maxCctKelvin - patch.minCctKelvin ) *
						   detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) );
				hasCct = true;
				break;
			case DmxFixturePersonality::DimmerRgb4Ch:
				dim01 = detail::dequantizeU8ToUnit( univ.channel1Based( ch ) );
				rgbTint = simd_make_float3(
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 2u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 3u ) ) ) );
				hasRgb = true;
				break;
			case DmxFixturePersonality::DimmerCctRgb5Ch:
				dim01 = detail::dequantizeU8ToUnit( univ.channel1Based( ch ) );
				cctK = patch.minCctKelvin +
					   ( patch.maxCctKelvin - patch.minCctKelvin ) *
						   detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) );
				rgbTint = simd_make_float3(
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 2u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 3u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 4u ) ) ) );
				hasCct = true;
				hasRgb = true;
				break;
			case DmxFixturePersonality::CinemaMovingHead8Ch: {
				const uint16_t dim16 = static_cast<uint16_t>(
					( static_cast<uint16_t>( univ.channel1Based( ch ) ) << 8u ) |
					static_cast<uint16_t>( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) ) );
				dim01 = detail::dequantizeU16ToUnit( dim16 );
				cctK = patch.minCctKelvin +
					   ( patch.maxCctKelvin - patch.minCctKelvin ) *
						   detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 2u ) ) );
				rgbTint = simd_make_float3(
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 3u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 4u ) ) ),
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 5u ) ) ) );
				ioState.spotOuterConeDeg =
					patch.minSpotConeDeg +
					( patch.maxSpotConeDeg - patch.minSpotConeDeg ) *
						detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 6u ) ) );
				ioState.strobeRateHz =
					patch.maxStrobeHz *
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 7u ) ) );
				hasCct = true;
				hasRgb = true;
				break;
			}
		}

		ioState.dimmerCommand01 = dim01;
		ioState.intensityScalar = dim01;
		if ( hasCct ) {
			ioState.colorTemperatureK = cctK;
		}
		if ( hasRgb && hasCct ) {
			const simd_float3 planckRgb =
				engine::render::lighting::cinema_frontier::cfKelvinDuvToLinearRgb( cctK, ioState.duvTint );
			ioState.gelTintRgb = rgbTint;
			ioState.resolvedLinearColorRgb = planckRgb * rgbTint;
		} else if ( hasRgb ) {
			ioState.gelTintRgb = rgbTint;
			ioState.resolvedLinearColorRgb = rgbTint;
		} else if ( hasCct ) {
			ioState.resolvedLinearColorRgb =
				engine::render::lighting::cinema_frontier::cfKelvinDuvToLinearRgb( cctK, ioState.duvTint );
		}
	}

	// Outbound LightingTrackAndAutomation AutomatedLightRigState -> DMX512 slots (zero allocations).
	static void encodeRigStateToPatch( const DmxFixturePatch& patch,
									   const engine::render::lighting::tracks::AutomatedLightRigState& state,
									   DmxUniverseFrame& ioUniv ) noexcept {
		if ( !patch.isValid() || ioUniv.universe != patch.universe ) {
			return;
		}
		const uint16_t ch = patch.startChannel1Based;
		const float dim01 = state.enabled ? std::clamp( state.dimmerCommand01, 0.0f, 1.0f ) : 0.0f;
		const float cctNorm = std::clamp(
			( state.colorTemperatureK - patch.minCctKelvin ) /
				std::max( patch.maxCctKelvin - patch.minCctKelvin, 1.0f ),
			0.0f, 1.0f );
		const simd_float3 rgb = state.gelTintRgb;

		switch ( patch.personality ) {
			case DmxFixturePersonality::DimmerOnly1Ch:
				ioUniv.setChannel1Based( ch, detail::quantizeUnitToU8( dim01 ) );
				break;
			case DmxFixturePersonality::DimmerCct2Ch:
				ioUniv.setChannel1Based( ch, detail::quantizeUnitToU8( dim01 ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 1u ), detail::quantizeUnitToU8( cctNorm ) );
				break;
			case DmxFixturePersonality::DimmerRgb4Ch:
				ioUniv.setChannel1Based( ch, detail::quantizeUnitToU8( dim01 ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 1u ), detail::quantizeUnitToU8( rgb.x ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 2u ), detail::quantizeUnitToU8( rgb.y ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 3u ), detail::quantizeUnitToU8( rgb.z ) );
				break;
			case DmxFixturePersonality::DimmerCctRgb5Ch:
				ioUniv.setChannel1Based( ch, detail::quantizeUnitToU8( dim01 ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 1u ), detail::quantizeUnitToU8( cctNorm ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 2u ), detail::quantizeUnitToU8( rgb.x ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 3u ), detail::quantizeUnitToU8( rgb.y ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 4u ), detail::quantizeUnitToU8( rgb.z ) );
				break;
			case DmxFixturePersonality::CinemaMovingHead8Ch: {
				const uint16_t dim16 = detail::quantizeUnitToU16( dim01 );
				ioUniv.setChannel1Based( ch, static_cast<uint8_t>( ( dim16 >> 8u ) & 0xFFu ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 1u ), static_cast<uint8_t>( dim16 & 0xFFu ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 2u ), detail::quantizeUnitToU8( cctNorm ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 3u ), detail::quantizeUnitToU8( rgb.x ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 4u ), detail::quantizeUnitToU8( rgb.y ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 5u ), detail::quantizeUnitToU8( rgb.z ) );
				const float coneNorm = std::clamp(
					( state.spotOuterConeDeg - patch.minSpotConeDeg ) /
						std::max( patch.maxSpotConeDeg - patch.minSpotConeDeg, 1.0f ),
					0.0f, 1.0f );
				const float strobeNorm =
					( patch.maxStrobeHz > 1e-4f ) ? std::clamp( state.strobeRateHz / patch.maxStrobeHz, 0.0f, 1.0f )
												  : 0.0f;
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 6u ), detail::quantizeUnitToU8( coneNorm ) );
				ioUniv.setChannel1Based( static_cast<uint16_t>( ch + 7u ), detail::quantizeUnitToU8( strobeNorm ) );
				break;
			}
		}
	}

	// Creates a LightingTrackAndAutomation DmxRigCueTarget directly from live DMX slots.
	[[nodiscard]] static engine::render::lighting::tracks::DmxRigCueTarget
	toDmxRigCueTarget( const DmxFixturePatch& patch, const DmxUniverseFrame& univ ) noexcept {
		engine::render::lighting::tracks::DmxRigCueTarget tgt{};
		tgt.rigId = patch.rigId;
		if ( !patch.isValid() || univ.universe != patch.universe || !isLiveLevelFrame( univ ) ) {
			return tgt;
		}
		const uint16_t ch = patch.startChannel1Based;
		if ( patch.personality == DmxFixturePersonality::CinemaMovingHead8Ch ) {
			const uint16_t dim16 = static_cast<uint16_t>(
				( static_cast<uint16_t>( univ.channel1Based( ch ) ) << 8u ) |
				static_cast<uint16_t>( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) ) );
			tgt.targetDimmer01 = detail::dequantizeU16ToUnit( dim16 );
			tgt.targetCctK =
				patch.minCctKelvin +
				( patch.maxCctKelvin - patch.minCctKelvin ) *
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 2u ) ) );
			tgt.targetSpotOuterConeDeg =
				patch.minSpotConeDeg +
				( patch.maxSpotConeDeg - patch.minSpotConeDeg ) *
					detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 6u ) ) );
		} else {
			tgt.targetDimmer01 = detail::dequantizeU8ToUnit( univ.channel1Based( ch ) );
			if ( patch.personality == DmxFixturePersonality::DimmerCct2Ch ||
				 patch.personality == DmxFixturePersonality::DimmerCctRgb5Ch ) {
				tgt.targetCctK =
					patch.minCctKelvin +
					( patch.maxCctKelvin - patch.minCctKelvin ) *
						detail::dequantizeU8ToUnit( univ.channel1Based( static_cast<uint16_t>( ch + 1u ) ) );
			}
		}
		return tgt;
	}

	// Bridges live DMX512 dimmer/CCT/RGB straight onto a StageCraftLedVolume virtual gaffer card.
	static void applyPatchToGafferCard( const DmxFixturePatch& patch, const DmxUniverseFrame& univ,
										engine::render::lighting::cinema_frontier::LedGafferCard& ioCard,
										float peakNits = 1000.0f ) noexcept {
		if ( !patch.isValid() || univ.universe != patch.universe || !isLiveLevelFrame( univ ) ) {
			return;
		}
		engine::render::lighting::tracks::AutomatedLightRigState tmp{};
		tmp.colorTemperatureK = ( ioCard.shapingParams.z > 1000.0f ) ? ioCard.shapingParams.z : 5600.0f;
		applyPatchToRigState( patch, univ, tmp );
		ioCard.colorBrightness = simd_make_float4( tmp.resolvedLinearColorRgb.x, tmp.resolvedLinearColorRgb.y,
												   tmp.resolvedLinearColorRgb.z,
												   tmp.dimmerCommand01 * std::max( peakNits, 0.0f ) );
		ioCard.shapingParams.z = tmp.colorTemperatureK;
	}
};

// ============================================================================
// 6. VirtualProductionHub: Unified Real-Time VP Engine
//    (Opt-In Zero-Cost When Disabled; Zero Steady-State Allocations When Enabled)
// ============================================================================

class VirtualProductionHub {
public:
	VirtualProductionHub() = default;

	void initialize( const LiveLinkAndVirtualProductionConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			enabled_ = false;
			return;
		}

		enabled_ = true;
		genlock_.configure( cfg_, cfg_.defaultTimecodeRate, 0LL );
		audioDriver_.configure( cfg_ );

		subjects_.resize( cfg_.maxLiveLinkSubjects );
		for ( SubjectSlot& slot : subjects_ ) {
			slot.body.reserveCapacity( cfg_.maxBonesPerSubject );
			slot.audioDriver.configure( cfg_ );
		}
		activeSubjectCount_ = 0u;

		oscScratchArgs_.assign( cfg_.oscMaxArgsPerMessage, OscArgView{} );
		oscScratchPacket_.assign( cfg_.oscUdpBufferBytes, 0u );

		scheduledOscEntries_.resize( std::max<uint32_t>( cfg_.oscMaxBundleElements, 16u ) );
		for ( ScheduledOscEntry& entry : scheduledOscEntries_ ) {
			entry.occupied = false;
			entry.body.reserveCapacity( cfg_.maxBonesPerSubject );
		}
		scheduledOscOrderSeq_ = 0ull;
		useManualOscClock_ = false;
		manualOscTimetag_ = 0ull;

		dmxUniverses_.assign( cfg_.dmxMaxUniverses, UniverseSlot{} );
		activeUniverseCount_ = 0u;

		dmxFixtures_.reserve( cfg_.dmxMaxFixtures );
		dmxFixtures_.clear();
	}

	void shutdown() noexcept {
		enabled_ = false;
		activeSubjectCount_ = 0u;
		activeUniverseCount_ = 0u;
		subjects_.clear();
		oscScratchArgs_.clear();
		oscScratchPacket_.clear();
		scheduledOscEntries_.clear();
		scheduledOscOrderSeq_ = 0ull;
		useManualOscClock_ = false;
		manualOscTimetag_ = 0ull;
		dmxUniverses_.clear();
		dmxFixtures_.clear();
		ocio_.clear();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] const LiveLinkAndVirtualProductionConfig& config() const noexcept { return cfg_; }

	// --- Genlock & SMPTE 12M Timecode ---
	[[nodiscard]] GenlockClock& genlock() noexcept { return genlock_; }
	[[nodiscard]] const GenlockClock& genlock() const noexcept { return genlock_; }

	[[nodiscard]] bool stepGenlock( double houseSyncTimeSec, GenlockSample& outSample ) noexcept {
		if ( !enabled_ || !std::isfinite( houseSyncTimeSec ) ) {
			return false;
		}
		outSample = genlock_.stepWithHouseSync( houseSyncTimeSec );
		return true;
	}

	// --- OSC 1.0 Bundle Timetag Clock & Scheduled Delivery (Zero Steady-State Allocations) ---
	[[nodiscard]] static uint64_t currentSystemNtpTimetag() noexcept {
		constexpr uint64_t kNtpUnixEpochDeltaSec = 2208988800ull; // Seconds between 1900-01-01 and 1970-01-01
		const auto now = std::chrono::system_clock::now().time_since_epoch();
		const auto secs = std::chrono::duration_cast<std::chrono::seconds>( now );
		const auto nsecs = std::chrono::duration_cast<std::chrono::nanoseconds>( now - secs ).count();
		const uint64_t ntpSec =
			( secs.count() >= 0 ) ? ( static_cast<uint64_t>( secs.count() ) + kNtpUnixEpochDeltaSec ) : 0ull;
		const uint64_t clampedNs = ( nsecs > 0 ) ? static_cast<uint64_t>( nsecs ) : 0ull;
		const uint64_t frac = ( clampedNs << 32u ) / 1'000'000'000ull;
		return ( ntpSec << 32u ) | ( frac & 0xFFFFFFFFull );
	}

	void setOscClockTimetag( uint64_t ntpTimetag ) noexcept {
		useManualOscClock_ = true;
		manualOscTimetag_ = ntpTimetag;
	}

	void useSystemOscClock() noexcept { useManualOscClock_ = false; }

	[[nodiscard]] uint64_t currentOscTimetag() const noexcept {
		return useManualOscClock_ ? manualOscTimetag_ : currentSystemNtpTimetag();
	}

	[[nodiscard]] uint32_t pendingScheduledOscCount() const noexcept {
		uint32_t count = 0u;
		for ( const ScheduledOscEntry& e : scheduledOscEntries_ ) {
			if ( e.occupied ) {
				++count;
			}
		}
		return count;
	}

	// Dispatches all queued future OSC bundle elements whose timetag <= nowTimetag in chronological order.
	uint32_t flushScheduledOscBundles( uint64_t nowTimetag ) noexcept {
		if ( !enabled_ ) {
			return 0u;
		}
		if ( useManualOscClock_ && nowTimetag > manualOscTimetag_ ) {
			manualOscTimetag_ = nowTimetag;
		}
		uint32_t flushed = 0u;
		for ( ;; ) {
			size_t bestIdx = scheduledOscEntries_.size();
			for ( size_t i = 0u; i < scheduledOscEntries_.size(); ++i ) {
				const ScheduledOscEntry& e = scheduledOscEntries_[i];
				if ( !e.occupied || e.timetag > nowTimetag ) {
					continue;
				}
				if ( bestIdx == scheduledOscEntries_.size() || e.timetag < scheduledOscEntries_[bestIdx].timetag ||
					 ( e.timetag == scheduledOscEntries_[bestIdx].timetag &&
					   e.orderSeq < scheduledOscEntries_[bestIdx].orderSeq ) ) {
					bestIdx = i;
				}
			}
			if ( bestIdx == scheduledOscEntries_.size() ) {
				break;
			}
			ScheduledOscEntry& entry = scheduledOscEntries_[bestIdx];
			if ( entry.isFacial ) {
				if ( SubjectSlot* slot = findOrCreateSubject( entry.facial.subjectId ); slot != nullptr ) {
					slot->facial = entry.facial;
				}
			} else {
				if ( SubjectSlot* slot = findOrCreateSubject( entry.body.subjectId ); slot != nullptr ) {
					copyBodyFrameNoAlloc( entry.body, slot->body );
				}
			}
			entry.occupied = false;
			++flushed;
		}
		return flushed;
	}

	uint32_t advanceOscClock( uint64_t nowTimetag ) noexcept {
		setOscClockTimetag( nowTimetag );
		return flushScheduledOscBundles( nowTimetag );
	}

	// --- LiveLink OSC Ingestion & Emission (Zero Steady-State Allocations) ---
	[[nodiscard]] bool ingestOscPacket( std::span<const uint8_t> packet,
										OscCodecStatus* outStatus = nullptr ) noexcept {
		return ingestOscPacketAt( packet, currentOscTimetag(), outStatus );
	}

	[[nodiscard]] bool ingestOscPacketAt( std::span<const uint8_t> packet, uint64_t nowTimetag,
										  OscCodecStatus* outStatus = nullptr ) noexcept {
		if ( !enabled_ ) {
			if ( outStatus != nullptr ) {
				*outStatus = OscCodecStatus::Ok;
			}
			return false;
		}
		if ( packet.size() > cfg_.oscUdpBufferBytes ) {
			if ( outStatus != nullptr ) {
				*outStatus = OscCodecStatus::BufferTooSmall;
			}
			return false;
		}
		(void)flushScheduledOscBundles( nowTimetag );

		bool anyAccepted = false;
		OscCodecStatus dispatchErr = OscCodecStatus::Ok;
		const OscCodecStatus st = OscPacketCodec::decodePacketOrBundle(
			packet, oscScratchArgs_, cfg_.oscMaxBundleElements,
			[&]( const OscMessageView& msg, uint64_t timetag ) noexcept {
				// OSC 1.0 temporal semantics: timetag == 1 means immediate; timetag > now defers delivery!
				const bool isDueNow = ( timetag <= 1ull ) || ( timetag <= nowTimetag );
				if ( msg.address == OscPacketCodec::kArKit52Address ) {
					ArKit52FacialFrame decoded{};
					const OscCodecStatus dstSt = OscPacketCodec::decodeArKit52Message( msg, decoded );
					if ( dstSt != OscCodecStatus::Ok ) {
						dispatchErr = dstSt;
						return;
					}
					if ( isDueNow ) {
						SubjectSlot* slot = findOrCreateSubject( decoded.subjectId );
						if ( slot == nullptr ) {
							dispatchErr = OscCodecStatus::ArgLimitExceeded;
							return;
						}
						slot->facial = decoded;
					} else {
						ScheduledOscEntry* qSlot = acquireScheduledOscSlot();
						if ( qSlot == nullptr ) {
							dispatchErr = OscCodecStatus::ArgLimitExceeded;
							return;
						}
						qSlot->occupied = true;
						qSlot->isFacial = true;
						qSlot->timetag = timetag;
						qSlot->orderSeq = ++scheduledOscOrderSeq_;
						qSlot->facial = decoded;
					}
					anyAccepted = true;
				} else if ( msg.address == OscPacketCodec::kBodyPoseAddress ) {
					if ( msg.args.empty() || msg.args[0].type != OscArgType::Int32 ) {
						dispatchErr = OscCodecStatus::InvalidTypeTag;
						return;
					}
					const uint32_t subjId = static_cast<uint32_t>( msg.args[0].intVal );
					if ( isDueNow ) {
						SubjectSlot* slot = findOrCreateSubject( subjId );
						if ( slot == nullptr ) {
							dispatchErr = OscCodecStatus::ArgLimitExceeded;
							return;
						}
						const OscCodecStatus dstSt =
							OscPacketCodec::decodeBodyPoseMessage( msg, slot->body, cfg_.maxBonesPerSubject );
						if ( dstSt != OscCodecStatus::Ok ) {
							dispatchErr = dstSt;
							return;
						}
					} else {
						ScheduledOscEntry* qSlot = acquireScheduledOscSlot();
						if ( qSlot == nullptr ) {
							dispatchErr = OscCodecStatus::ArgLimitExceeded;
							return;
						}
						const OscCodecStatus dstSt =
							OscPacketCodec::decodeBodyPoseMessage( msg, qSlot->body, cfg_.maxBonesPerSubject );
						if ( dstSt != OscCodecStatus::Ok ) {
							dispatchErr = dstSt;
							return;
						}
						qSlot->occupied = true;
						qSlot->isFacial = false;
						qSlot->timetag = timetag;
						qSlot->orderSeq = ++scheduledOscOrderSeq_;
					}
					anyAccepted = true;
				}
			},
			true );

		const OscCodecStatus finalSt = ( st != OscCodecStatus::Ok ) ? st : dispatchErr;
		if ( outStatus != nullptr ) {
			*outStatus = finalSt;
		}
		return finalSt == OscCodecStatus::Ok && anyAccepted;
	}

	[[nodiscard]] OscCodecStatus emitArKit52Packet( const ArKit52FacialFrame& frame,
													std::span<uint8_t> outBuf,
													size_t& outBytesWritten ) const noexcept {
		outBytesWritten = 0u;
		if ( !enabled_ ) {
			return OscCodecStatus::Ok;
		}
		return OscPacketCodec::encodeArKit52Message( frame, outBuf, outBytesWritten );
	}

	[[nodiscard]] OscCodecStatus emitBodyPosePacket( const LiveLinkBodyFrame& frame,
													 std::span<uint8_t> outBuf,
													 size_t& outBytesWritten ) const noexcept {
		outBytesWritten = 0u;
		if ( !enabled_ ) {
			return OscCodecStatus::Ok;
		}
		if ( frame.activeBoneCount > cfg_.maxBonesPerSubject ) {
			return OscCodecStatus::ArgLimitExceeded;
		}
		return OscPacketCodec::encodeBodyPoseMessage( frame, outBuf, outBytesWritten );
	}

	[[nodiscard]] const ArKit52FacialFrame* findFacialSubject( uint32_t subjectId ) const noexcept {
		if ( !enabled_ ) {
			return nullptr;
		}
		for ( uint32_t i = 0u; i < activeSubjectCount_; ++i ) {
			if ( subjects_[i].subjectId == subjectId && subjects_[i].facial.valid ) {
				return &subjects_[i].facial;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const LiveLinkBodyFrame* findBodySubject( uint32_t subjectId ) const noexcept {
		if ( !enabled_ ) {
			return nullptr;
		}
		for ( uint32_t i = 0u; i < activeSubjectCount_; ++i ) {
			if ( subjects_[i].subjectId == subjectId && subjects_[i].body.valid ) {
				return &subjects_[i].body;
			}
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t activeSubjectCount() const noexcept { return activeSubjectCount_; }

	// --- Real-Time Audio-to-FACS Driving (Per-Subject Filter History, Zero Steady-State Allocs) ---
	[[nodiscard]] bool ingestAudioBlock( uint32_t subjectId, std::span<const float> pcm, float sampleRateHz,
										 AudioToFacsFeatures* outFeatures = nullptr ) noexcept {
		if ( !enabled_ ) {
			return false;
		}
		SubjectSlot* slot = findOrCreateSubject( subjectId );
		if ( slot == nullptr ) {
			return false;
		}
		slot->facial.subjectId = subjectId;
		const AudioToFacsFeatures feat = slot->audioDriver.processFrame( pcm, sampleRateHz, slot->facial );
		if ( outFeatures != nullptr ) {
			*outFeatures = feat;
		}
		return true;
	}

	[[nodiscard]] AudioToFacsDriver& audioDriver() noexcept { return audioDriver_; }

	// --- OpenColorIO v2 Color Pipeline ---
	[[nodiscard]] OcioColorPipeline& ocio() noexcept { return ocio_; }
	[[nodiscard]] const OcioColorPipeline& ocio() const noexcept { return ocio_; }

	[[nodiscard]] simd_float3 evaluateColor( simd_float3 rgb ) const noexcept {
		if ( !enabled_ ) {
			return rgb;
		}
		return ocio_.evaluate( rgb );
	}

	// --- Art-Net 4 & ANSI E1.31 sACN DMX512 Stage Lighting I/O ---
	[[nodiscard]] bool registerDmxFixture( const DmxFixturePatch& patch ) noexcept {
		if ( !enabled_ || !patch.isValid() || dmxFixtures_.size() >= cfg_.dmxMaxFixtures ) {
			return false;
		}
		dmxFixtures_.push_back( patch );
		return true;
	}

	[[nodiscard]] bool ingestDmxPacket( std::span<const uint8_t> packet,
										DmxPacketStatus* outStatus = nullptr ) noexcept {
		if ( !enabled_ ) {
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::Ok;
			}
			return false;
		}
		DmxUniverseFrame decoded{};
		const DmxPacketStatus st = DmxStageProtocol::decodeAny( packet, decoded );
		if ( st != DmxPacketStatus::Ok ) {
			if ( outStatus != nullptr ) {
				*outStatus = st;
			}
			return false;
		}

		if ( decoded.protocol == DmxProtocolKind::SacnE131 ) {
			// ANSI E1.31-2018 §6.2.6: Preview_Data (0x80) packets must not drive live stage dimmers.
			if ( ( decoded.options & kSacnOptionPreviewData ) != 0u ) {
				if ( outStatus != nullptr ) {
					*outStatus = DmxPacketStatus::Ok;
				}
				return false;
			}
			// ANSI E1.31-2018 §6.2.6: Stream_Terminated (0x40) releases active source ownership without applying slots.
			if ( ( decoded.options & kSacnOptionStreamTerminated ) != 0u ) {
				if ( UniverseSlot* existing = findExistingUniverse( decoded.universe ); existing != nullptr ) {
					bool deactivated = false;
					for ( SacnSourceSlot& src : existing->sacnSources ) {
						if ( src.active && src.cid == decoded.cid ) {
							src.active = false;
							deactivated = true;
							break;
						}
					}
					if ( deactivated ) {
						(void)recomputeResolvedSacnFrame( *existing );
					}
				}
				if ( outStatus != nullptr ) {
					*outStatus = DmxPacketStatus::Ok;
				}
				return false;
			}
			// ANSI E1.31-2018 §6.2 / §7: Only NULL START code (0x00) drives DMX512 dimmer levels;
			// ignore 0xDD per-address priority and other alternate START codes for dimmer levels.
			if ( decoded.startCode != kDmxStartCodeNull ) {
				if ( outStatus != nullptr ) {
					*outStatus = DmxPacketStatus::InvalidStartCode;
				}
				return false;
			}

			UniverseSlot* slot = findOrCreateUniverse( decoded.universe );
			if ( slot == nullptr ) {
				if ( outStatus != nullptr ) {
					*outStatus = DmxPacketStatus::UniverseLimitExceeded;
				}
				return false;
			}

			// Track sACN sources independently by (CID, universe) with per-CID sequence check
			// and ANSI E1.31-2018 §6.2.3 priority arbitration + equal-priority HTP merge.
			SacnSourceSlot* matchingSrc = nullptr;
			SacnSourceSlot* freeSrc = nullptr;
			SacnSourceSlot* lowestPrioSrc = nullptr;
			uint8_t maxOtherPriority = 0u;
			bool hasOtherActiveSource = false;

			for ( SacnSourceSlot& src : slot->sacnSources ) {
				if ( src.active ) {
					if ( src.cid == decoded.cid ) {
						matchingSrc = &src;
					} else {
						if ( !hasOtherActiveSource || src.priority > maxOtherPriority ) {
							maxOtherPriority = src.priority;
							hasOtherActiveSource = true;
						}
						if ( lowestPrioSrc == nullptr || src.priority < lowestPrioSrc->priority ) {
							lowestPrioSrc = &src;
						}
					}
				} else if ( freeSrc == nullptr ) {
					freeSrc = &src;
				}
			}

			if ( matchingSrc != nullptr ) {
				// ANSI E1.31-2018 §6.7.2: Discard out-of-sequence packets where (seq - last) in (-20, 0].
				const int8_t seqDiff = static_cast<int8_t>(
					static_cast<uint8_t>( decoded.sequence - matchingSrc->lastSequence ) );
				if ( seqDiff <= 0 && seqDiff > -20 ) {
					if ( outStatus != nullptr ) {
						*outStatus = DmxPacketStatus::Ok;
					}
					return false;
				}
				matchingSrc->priority = decoded.priority;
				matchingSrc->lastSequence = decoded.sequence;
				matchingSrc->frame = decoded;
			} else {
				SacnSourceSlot* dstSrc = freeSrc;
				if ( dstSrc == nullptr && lowestPrioSrc != nullptr &&
					 decoded.priority >= lowestPrioSrc->priority ) {
					dstSrc = lowestPrioSrc;
				}
				if ( dstSrc != nullptr ) {
					dstSrc->active = true;
					dstSrc->cid = decoded.cid;
					dstSrc->priority = decoded.priority;
					dstSrc->lastSequence = decoded.sequence;
					dstSrc->frame = decoded;
				}
			}

			(void)recomputeResolvedSacnFrame( *slot );
			const bool winsLiveOutput = !hasOtherActiveSource || ( decoded.priority >= maxOtherPriority );
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::Ok;
			}
			return winsLiveOutput;
		}

		// Art-Net 4 path: only NULL START code (0x00) drives DMX512 dimmer levels.
		if ( decoded.startCode != kDmxStartCodeNull ) {
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::InvalidStartCode;
			}
			return false;
		}
		UniverseSlot* slot = findOrCreateUniverse( decoded.universe );
		if ( slot == nullptr ) {
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::UniverseLimitExceeded;
			}
			return false;
		}
		slot->frame = decoded;
		slot->hasLevelFrame = true;
		if ( outStatus != nullptr ) {
			*outStatus = DmxPacketStatus::Ok;
		}
		return true;
	}

	[[nodiscard]] const DmxUniverseFrame* findUniverse( uint16_t universe ) const noexcept {
		if ( !enabled_ ) {
			return nullptr;
		}
		for ( uint32_t i = 0u; i < activeUniverseCount_; ++i ) {
			if ( dmxUniverses_[i].occupied && dmxUniverses_[i].hasLevelFrame &&
				 dmxUniverses_[i].universe == universe ) {
				return &dmxUniverses_[i].frame;
			}
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t syncDmxToRigStates(
		std::span<engine::render::lighting::tracks::AutomatedLightRigState> rigStates ) const noexcept {
		if ( !enabled_ ) {
			return 0u;
		}
		uint32_t updated = 0u;
		for ( const DmxFixturePatch& patch : dmxFixtures_ ) {
			const DmxUniverseFrame* univ = findUniverse( patch.universe );
			if ( univ == nullptr || !DmxStageProtocol::isLiveLevelFrame( *univ ) ) {
				continue;
			}
			for ( engine::render::lighting::tracks::AutomatedLightRigState& s : rigStates ) {
				if ( s.rigId == patch.rigId ) {
					DmxStageProtocol::applyPatchToRigState( patch, *univ, s );
					++updated;
					break;
				}
			}
		}
		return updated;
	}

	[[nodiscard]] uint32_t syncRigStatesToDmx(
		std::span<const engine::render::lighting::tracks::AutomatedLightRigState> rigStates ) noexcept {
		if ( !enabled_ ) {
			return 0u;
		}
		uint32_t written = 0u;
		for ( const DmxFixturePatch& patch : dmxFixtures_ ) {
			for ( const engine::render::lighting::tracks::AutomatedLightRigState& s : rigStates ) {
				if ( s.rigId == patch.rigId ) {
					UniverseSlot* slot = findOrCreateUniverse( patch.universe );
					if ( slot != nullptr ) {
						slot->frame.universe = patch.universe;
						slot->frame.priority = cfg_.dmxDefaultPriority;
						slot->frame.startCode = kDmxStartCodeNull;
						slot->frame.options = 0u;
						slot->hasLevelFrame = true;
						DmxStageProtocol::encodeRigStateToPatch( patch, s, slot->frame );
						++written;
					}
					break;
				}
			}
		}
		return written;
	}

	[[nodiscard]] DmxPacketStatus emitUniversePacket( uint16_t universe, DmxProtocolKind protocol,
													  std::span<uint8_t> outBuf,
													  size_t& outBytesWritten ) const noexcept {
		outBytesWritten = 0u;
		if ( !enabled_ ) {
			return DmxPacketStatus::Ok;
		}
		const UniverseSlot* slot = findExistingUniverseConst( universe );
		if ( slot == nullptr || !slot->hasLevelFrame ) {
			return DmxPacketStatus::InvalidUniverse;
		}
		// Auto-increment per-universe TX sequence number (1..255) on every emitted packet (ANSI E1.31 §6.2.5).
		DmxUniverseFrame txFrame = slot->frame;
		const uint8_t nextSeq =
			( slot->outboundTxSequence == 255u ) ? 1u
												 : static_cast<uint8_t>( slot->outboundTxSequence + 1u );
		slot->outboundTxSequence = nextSeq;
		txFrame.sequence = nextSeq;
		return ( protocol == DmxProtocolKind::ArtNet4 )
				   ? DmxStageProtocol::encodeArtNet4( txFrame, outBuf, outBytesWritten )
				   : DmxStageProtocol::encodeSacnE131( txFrame, outBuf, outBytesWritten );
	}

	// Polls one non-blocking UDP datagram into the pre-allocated OSC scratch buffer (zero allocations).
	[[nodiscard]] bool pollOscUdpSocket( const LoopbackUdpSocket& sock,
										 OscCodecStatus* outStatus = nullptr ) noexcept {
		if ( !enabled_ || oscScratchPacket_.empty() ) {
			if ( outStatus != nullptr ) {
				*outStatus = OscCodecStatus::Ok;
			}
			return false;
		}
		const size_t n = sock.receiveNonBlocking( oscScratchPacket_ );
		if ( n == 0u ) {
			if ( outStatus != nullptr ) {
				*outStatus = OscCodecStatus::Ok;
			}
			return false;
		}
		return ingestOscPacket( std::span<const uint8_t>( oscScratchPacket_.data(), n ), outStatus );
	}

	// Polls one non-blocking UDP datagram into the pre-allocated buffer and decodes Art-Net 4 / sACN.
	[[nodiscard]] bool pollDmxUdpSocket( const LoopbackUdpSocket& sock,
										 DmxPacketStatus* outStatus = nullptr ) noexcept {
		if ( !enabled_ || oscScratchPacket_.empty() ) {
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::Ok;
			}
			return false;
		}
		const size_t n = sock.receiveNonBlocking( oscScratchPacket_ );
		if ( n == 0u ) {
			if ( outStatus != nullptr ) {
				*outStatus = DmxPacketStatus::Ok;
			}
			return false;
		}
		return ingestDmxPacket( std::span<const uint8_t>( oscScratchPacket_.data(), n ), outStatus );
	}

	// --- Zero-Copy Video Frame Exchange Validation ---
	[[nodiscard]] bool validateVideoFrame( const LiveVideoFrameDescriptor& desc ) const noexcept {
		return enabled_ && desc.isValidForConfig( cfg_ );
	}

private:
	struct SubjectSlot {
		uint32_t subjectId = 0u;
		bool occupied = false;
		ArKit52FacialFrame facial{};
		LiveLinkBodyFrame body{};
		AudioToFacsDriver audioDriver{};
	};

	struct ScheduledOscEntry {
		uint64_t timetag = 0ull;
		uint64_t orderSeq = 0ull;
		bool occupied = false;
		bool isFacial = true;
		ArKit52FacialFrame facial{};
		LiveLinkBodyFrame body{};
	};

	static constexpr uint32_t kMaxSacnSourcesPerUniverse = 4u;

	struct SacnSourceSlot {
		bool active = false;
		uint8_t priority = 0u;
		uint8_t lastSequence = 0u;
		std::array<uint8_t, 16> cid{};
		DmxUniverseFrame frame{};
	};

	struct UniverseSlot {
		uint16_t universe = 0u;
		bool occupied = false;
		bool hasLevelFrame = false;
		mutable uint8_t outboundTxSequence = 0u;
		std::array<SacnSourceSlot, kMaxSacnSourcesPerUniverse> sacnSources{};
		DmxUniverseFrame frame{};
	};

	static void copyBodyFrameNoAlloc( const LiveLinkBodyFrame& src, LiveLinkBodyFrame& dst ) noexcept {
		dst.subjectId = src.subjectId;
		dst.timestampSec = src.timestampSec;
		dst.timecode = src.timecode;
		const uint32_t count =
			std::min<uint32_t>( src.activeBoneCount, static_cast<uint32_t>( dst.bones.size() ) );
		if ( count > 0u ) {
			std::memcpy( dst.bones.data(), src.bones.data(),
						 static_cast<size_t>( count ) * sizeof( LiveLinkBoneTransform ) );
		}
		dst.activeBoneCount = count;
		dst.valid = src.valid;
	}

	[[nodiscard]] ScheduledOscEntry* acquireScheduledOscSlot() noexcept {
		for ( ScheduledOscEntry& entry : scheduledOscEntries_ ) {
			if ( !entry.occupied ) {
				return &entry;
			}
		}
		return nullptr;
	}

	[[nodiscard]] static bool recomputeResolvedSacnFrame( UniverseSlot& slot ) noexcept {
		uint8_t bestPriority = 0u;
		uint32_t winnerCount = 0u;
		const SacnSourceSlot* firstWinner = nullptr;
		for ( const SacnSourceSlot& src : slot.sacnSources ) {
			if ( !src.active ) {
				continue;
			}
			if ( winnerCount == 0u || src.priority > bestPriority ) {
				bestPriority = src.priority;
				firstWinner = &src;
				winnerCount = 1u;
			} else if ( src.priority == bestPriority ) {
				++winnerCount;
			}
		}
		if ( firstWinner == nullptr ) {
			return false;
		}
		DmxUniverseFrame merged = firstWinner->frame;
		if ( winnerCount > 1u ) {
			// ANSI E1.31-2018 §6.2.3.3: Equal-priority sources merge via Highest Takes Precedence (HTP).
			for ( const SacnSourceSlot& src : slot.sacnSources ) {
				if ( !src.active || src.priority != bestPriority || &src == firstWinner ) {
					continue;
				}
				const uint16_t maxSlots = std::max( merged.slotCount, src.frame.slotCount );
				for ( uint16_t s = 0u; s < maxSlots && s < kDmx512SlotCount; ++s ) {
					const uint8_t a = ( s < merged.slotCount ) ? merged.slots[s] : 0u;
					const uint8_t b = ( s < src.frame.slotCount ) ? src.frame.slots[s] : 0u;
					merged.slots[s] = std::max( a, b );
				}
				merged.slotCount = maxSlots;
			}
		}
		slot.frame = merged;
		slot.hasLevelFrame = true;
		return true;
	}

	[[nodiscard]] UniverseSlot* findExistingUniverse( uint16_t universe ) noexcept {
		for ( uint32_t i = 0u; i < activeUniverseCount_; ++i ) {
			if ( dmxUniverses_[i].occupied && dmxUniverses_[i].universe == universe ) {
				return &dmxUniverses_[i];
			}
		}
		return nullptr;
	}

	[[nodiscard]] const UniverseSlot* findExistingUniverseConst( uint16_t universe ) const noexcept {
		for ( uint32_t i = 0u; i < activeUniverseCount_; ++i ) {
			if ( dmxUniverses_[i].occupied && dmxUniverses_[i].universe == universe ) {
				return &dmxUniverses_[i];
			}
		}
		return nullptr;
	}

	[[nodiscard]] SubjectSlot* findOrCreateSubject( uint32_t subjectId ) noexcept {
		for ( uint32_t i = 0u; i < activeSubjectCount_; ++i ) {
			if ( subjects_[i].occupied && subjects_[i].subjectId == subjectId ) {
				return &subjects_[i];
			}
		}
		if ( activeSubjectCount_ >= subjects_.size() ) {
			return nullptr;
		}
		SubjectSlot& slot = subjects_[activeSubjectCount_++];
		slot.subjectId = subjectId;
		slot.occupied = true;
		slot.facial = ArKit52FacialFrame{};
		slot.facial.subjectId = subjectId;
		slot.body.subjectId = subjectId;
		slot.body.activeBoneCount = 0u;
		slot.body.valid = false;
		slot.audioDriver.reset();
		return &slot;
	}

	[[nodiscard]] UniverseSlot* findOrCreateUniverse( uint16_t universe ) noexcept {
		if ( UniverseSlot* existing = findExistingUniverse( universe ); existing != nullptr ) {
			return existing;
		}
		if ( activeUniverseCount_ >= dmxUniverses_.size() ) {
			return nullptr;
		}
		UniverseSlot& slot = dmxUniverses_[activeUniverseCount_++];
		slot = UniverseSlot{};
		slot.universe = universe;
		slot.occupied = true;
		slot.frame.universe = universe;
		slot.frame.priority = cfg_.dmxDefaultPriority;
		return &slot;
	}

	LiveLinkAndVirtualProductionConfig cfg_{};
	bool enabled_ = false;
	GenlockClock genlock_{};
	AudioToFacsDriver audioDriver_{};
	OcioColorPipeline ocio_{};

	std::vector<SubjectSlot> subjects_{};
	uint32_t activeSubjectCount_ = 0u;
	std::vector<OscArgView> oscScratchArgs_{};
	std::vector<uint8_t> oscScratchPacket_{};
	std::vector<ScheduledOscEntry> scheduledOscEntries_{};
	uint64_t scheduledOscOrderSeq_ = 0ull;
	bool useManualOscClock_ = false;
	uint64_t manualOscTimetag_ = 0ull;

	std::vector<UniverseSlot> dmxUniverses_{};
	uint32_t activeUniverseCount_ = 0u;
	std::vector<DmxFixturePatch> dmxFixtures_{};
};

} // namespace engine::cinematics::vp

#endif // ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_HPP
