#pragma once
#ifndef ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_H
#define ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_H

// ============================================================================
// OrraMetal Cutting-Edge Pillar 5: LiveLink & Virtual Production
// Shared Pure C++20 Domain Types, Strict Mirrored Config Schema & Protocol ABI
//
// Capabilities:
//   1. SMPTE 12M LTC / VITC Timecode (23.976..60 fps, exact DF/NDF bijection)
//      + Genlock Phase-Locked Loop (PLL) cadence synchronization
//   2. Apple ARKit 52-Blendshape Facial Frame & LiveLink Skeletal Body Mocap
//   3. OSC 1.0 Strict 4-Byte-Aligned Binary Message & #bundle Codec Types
//   4. Zero-Alloc Real-Time Audio-to-FACS Spectral Formant & Onset Features
//   5. OpenColorIO (OCIO v2) Config, ASC CDL v1.2, 1D & 3D .cube LUT Types
//   6. Art-Net 4 (OpDmx 0x5000) & ANSI E1.31 sACN DMX512 Stage Lighting ABI
//      + Bidirectional LightingTrackAndAutomation / StageCraft Bridge
//   7. Zero-Copy Frame-Exchange Descriptor (IOSurfaceID / Syphon + optional
//      #ifdef __OBJC__ Metal Texture Descriptor bridge)
//
// Invariants:
//   - 100% engine-generic (zero game/project dependencies)
//   - Pure C++20 (-std=c++20 -Wall -Wextra -Werror) + optional __OBJC__ Metal
//   - Zero hardcoded policy limits: every cap & gain loads from mirrored JSON
// ============================================================================

#include "Engine/Color/ColorManagement.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.h"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::cinematics::vp {

inline constexpr float kVpPi = 3.14159265358979323846f;
inline constexpr float kVpTwoPi = 6.28318530717958647692f;
inline constexpr float kVpRadToDeg = 57.2957795130823208768f;
inline constexpr float kVpDegToRad = 0.01745329251994329577f;

// Wire-protocol immutable specifications (RFC / SMPTE / Artistic Licence / ANSI E1.31 / Apple ARKit).
inline constexpr uint32_t kArKitBlendShapeCount = 52u;
inline constexpr uint32_t kSmpteSubframesPerFrame = 80u;
inline constexpr uint16_t kSmpteLtcSyncWord = 0xBFFCu;
inline constexpr uint32_t kDmx512SlotCount = 512u;
inline constexpr uint16_t kArtNetOpCodeDmx = 0x5000u;
inline constexpr uint16_t kArtNetProtocolVersion = 14u;
inline constexpr size_t kArtNetDmxHeaderBytes = 18u;
inline constexpr size_t kArtNetDmxMaxPacketBytes = kArtNetDmxHeaderBytes + kDmx512SlotCount;
inline constexpr uint16_t kSacnPreambleSize = 0x0010u;
inline constexpr uint16_t kSacnPostambleSize = 0x0000u;
inline constexpr uint32_t kSacnVectorRootData = 0x00000004u;
inline constexpr uint32_t kSacnVectorFrameData = 0x00000002u;
inline constexpr uint8_t kSacnVectorDmpSetProperty = 0x02u;
inline constexpr uint8_t kSacnDmpAddressTypeDataType = 0xA1u;
inline constexpr uint16_t kSacnMinUniverse = 1u;
inline constexpr uint16_t kSacnMaxUniverse = 63999u;
inline constexpr uint8_t kSacnMaxPriority = 200u;
inline constexpr uint8_t kDmxStartCodeNull = 0x00u;
inline constexpr uint8_t kSacnStartCodePerAddressPriority = 0xDDu;
inline constexpr uint8_t kSacnOptionPreviewData = 0x80u;
inline constexpr uint8_t kSacnOptionStreamTerminated = 0x40u;
inline constexpr uint8_t kSacnOptionForceSync = 0x20u;
inline constexpr size_t kSacnDmxHeaderBytes = 126u;
inline constexpr size_t kSacnDmxMaxPacketBytes = kSacnDmxHeaderBytes + kDmx512SlotCount;
inline constexpr uint32_t kOscMaxBundleDepth = 8u;

inline constexpr std::array<uint8_t, 8> kArtNetMagicHeader = {
	{ 'A', 'r', 't', '-', 'N', 'e', 't', '\0' },
};

inline constexpr std::array<uint8_t, 12> kSacnAcnPacketIdentifier = {
	{ 0x41u, 0x53u, 0x43u, 0x2du, 0x45u, 0x31u, 0x2eu, 0x31u, 0x37u, 0x00u, 0x00u, 0x00u },
};

// Compile-time FNV-1a 32-bit & 64-bit hashes for zero-alloc bone/subject/server IDs.
[[nodiscard]] constexpr uint32_t hashVpId32( std::string_view text ) noexcept {
	uint32_t h = 2166136261u;
	for ( const char ch : text ) {
		h ^= static_cast<uint32_t>( static_cast<unsigned char>( ch ) );
		h *= 16777619u;
	}
	return ( h == 0u ) ? 1u : h;
}

[[nodiscard]] constexpr uint64_t hashVpId64( std::string_view text ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( const char ch : text ) {
		h ^= static_cast<uint64_t>( static_cast<unsigned char>( ch ) );
		h *= 1099511628211ull;
	}
	return ( h == 0ull ) ? 1ull : h;
}

// ============================================================================
// 1. SMPTE 12M Timecode & Frame Rate Specification
// ============================================================================

enum class SmpteFrameRate : uint8_t {
	Fps23_976 = 0u,
	Fps24 = 1u,
	Fps25 = 2u,
	Fps29_97_DF = 3u,
	Fps30 = 4u,
	Fps50 = 5u,
	Fps59_94_DF = 6u,
	Fps60 = 7u,
};

struct SmpteRateInfo {
	uint32_t numerator = 24u;
	uint32_t denominator = 1u;
	uint32_t nominalFps = 24u;
	uint32_t dropFramesPerMinute = 0u;
	bool dropFrame = false;

	[[nodiscard]] constexpr double framesPerSecond() const noexcept {
		return static_cast<double>( numerator ) / static_cast<double>( denominator );
	}

	[[nodiscard]] constexpr double frameDurationSec() const noexcept {
		return static_cast<double>( denominator ) / static_cast<double>( numerator );
	}
};

[[nodiscard]] constexpr SmpteRateInfo smpteRateInfo( SmpteFrameRate rate ) noexcept {
	switch ( rate ) {
		case SmpteFrameRate::Fps23_976:
			return SmpteRateInfo{ 24000u, 1001u, 24u, 0u, false };
		case SmpteFrameRate::Fps24:
			return SmpteRateInfo{ 24u, 1u, 24u, 0u, false };
		case SmpteFrameRate::Fps25:
			return SmpteRateInfo{ 25u, 1u, 25u, 0u, false };
		case SmpteFrameRate::Fps29_97_DF:
			return SmpteRateInfo{ 30000u, 1001u, 30u, 2u, true };
		case SmpteFrameRate::Fps30:
			return SmpteRateInfo{ 30u, 1u, 30u, 0u, false };
		case SmpteFrameRate::Fps50:
			return SmpteRateInfo{ 50u, 1u, 50u, 0u, false };
		case SmpteFrameRate::Fps59_94_DF:
			return SmpteRateInfo{ 60000u, 1001u, 60u, 4u, true };
		case SmpteFrameRate::Fps60:
			return SmpteRateInfo{ 60u, 1u, 60u, 0u, false };
	}
	return SmpteRateInfo{ 24u, 1u, 24u, 0u, false };
}

[[nodiscard]] constexpr bool parseSmpteFrameRate( std::string_view name, SmpteFrameRate& out ) noexcept {
	if ( name == "fps_23_976" ) {
		out = SmpteFrameRate::Fps23_976;
		return true;
	}
	if ( name == "fps_24" ) {
		out = SmpteFrameRate::Fps24;
		return true;
	}
	if ( name == "fps_25" ) {
		out = SmpteFrameRate::Fps25;
		return true;
	}
	if ( name == "fps_29_97_df" ) {
		out = SmpteFrameRate::Fps29_97_DF;
		return true;
	}
	if ( name == "fps_30" ) {
		out = SmpteFrameRate::Fps30;
		return true;
	}
	if ( name == "fps_50" ) {
		out = SmpteFrameRate::Fps50;
		return true;
	}
	if ( name == "fps_59_94_df" ) {
		out = SmpteFrameRate::Fps59_94_DF;
		return true;
	}
	if ( name == "fps_60" ) {
		out = SmpteFrameRate::Fps60;
		return true;
	}
	return false;
}

[[nodiscard]] constexpr int64_t smpteFramesPer10Minutes( SmpteFrameRate rate ) noexcept {
	const SmpteRateInfo info = smpteRateInfo( rate );
	return static_cast<int64_t>( 10u * 60u * info.nominalFps ) -
		   static_cast<int64_t>( 9u * info.dropFramesPerMinute );
}

[[nodiscard]] constexpr int64_t smpteFramesPer24Hours( SmpteFrameRate rate ) noexcept {
	return smpteFramesPer10Minutes( rate ) * 6LL * 24LL;
}

// SMPTE 12M-1 / ST 12-3 Timecode with exact drop-frame bijection, 80-bit LTC & VITC packing.
struct SmpteTimecode {
	uint8_t hours = 0u;
	uint8_t minutes = 0u;
	uint8_t seconds = 0u;
	uint8_t frames = 0u;
	uint8_t subframe = 0u;
	SmpteFrameRate frameRate = SmpteFrameRate::Fps24;
	uint8_t colorFrameFlag = 0u;
	uint8_t reserved = 0u;

	[[nodiscard]] constexpr bool operator==( const SmpteTimecode& ) const noexcept = default;

	[[nodiscard]] constexpr bool isDropFrame() const noexcept { return smpteRateInfo( frameRate ).dropFrame; }

	[[nodiscard]] constexpr uint32_t nominalFps() const noexcept {
		return smpteRateInfo( frameRate ).nominalFps;
	}

	[[nodiscard]] constexpr bool isValid() const noexcept {
		const SmpteRateInfo info = smpteRateInfo( frameRate );
		if ( hours >= 24u || minutes >= 60u || seconds >= 60u || frames >= info.nominalFps ||
			 subframe >= kSmpteSubframesPerFrame ) {
			return false;
		}
		if ( info.dropFrame && ( minutes % 10u ) != 0u && seconds == 0u && frames < info.dropFramesPerMinute ) {
			return false;
		}
		return true;
	}

	// Exact SMPTE 12M Timecode -> 0-based linear frame number bijection (-1 if invalid).
	[[nodiscard]] constexpr int64_t toFrameNumber() const noexcept {
		if ( !isValid() ) {
			return -1LL;
		}
		const SmpteRateInfo info = smpteRateInfo( frameRate );
		const int64_t n = static_cast<int64_t>( info.nominalFps );
		const int64_t totalMinutes = static_cast<int64_t>( hours ) * 60LL + static_cast<int64_t>( minutes );
		const int64_t nominalFrames =
			( totalMinutes * 60LL + static_cast<int64_t>( seconds ) ) * n + static_cast<int64_t>( frames );
		if ( !info.dropFrame ) {
			return nominalFrames;
		}
		const int64_t d = static_cast<int64_t>( info.dropFramesPerMinute );
		const int64_t droppedIntervals = totalMinutes - ( totalMinutes / 10LL );
		return nominalFrames - d * droppedIntervals;
	}

	// Exact SMPTE 12M linear frame number -> Timecode bijective inverse (wraps cleanly modulo 24h).
	[[nodiscard]] static constexpr SmpteTimecode fromFrameNumber( int64_t frameNumber, SmpteFrameRate rate,
																  uint8_t subframeVal = 0u ) noexcept {
		const SmpteRateInfo info = smpteRateInfo( rate );
		const int64_t dayFrames = smpteFramesPer24Hours( rate );
		int64_t f = frameNumber % dayFrames;
		if ( f < 0LL ) {
			f += dayFrames;
		}

		const int64_t n = static_cast<int64_t>( info.nominalFps );
		int64_t totalNominal = f;
		if ( info.dropFrame ) {
			const int64_t d = static_cast<int64_t>( info.dropFramesPerMinute );
			const int64_t per10Min = smpteFramesPer10Minutes( rate );
			const int64_t perMinDrop = 60LL * n - d;
			const int64_t tenMinBlocks = f / per10Min;
			const int64_t rem = f % per10Min;
			const int64_t extraDropMins = ( rem >= d ) ? ( ( rem - d ) / perMinDrop ) : 0LL;
			totalNominal = f + d * ( 9LL * tenMinBlocks + extraDropMins );
		}

		SmpteTimecode tc{};
		tc.frameRate = rate;
		tc.subframe = static_cast<uint8_t>( subframeVal % kSmpteSubframesPerFrame );
		tc.frames = static_cast<uint8_t>( totalNominal % n );
		const int64_t totalSec = totalNominal / n;
		tc.seconds = static_cast<uint8_t>( totalSec % 60LL );
		const int64_t totalMin = totalSec / 60LL;
		tc.minutes = static_cast<uint8_t>( totalMin % 60LL );
		tc.hours = static_cast<uint8_t>( ( totalMin / 60LL ) % 24LL );
		return tc;
	}

	[[nodiscard]] constexpr double toSeconds() const noexcept {
		const int64_t fn = toFrameNumber();
		if ( fn < 0LL ) {
			return 0.0;
		}
		const double frac = static_cast<double>( subframe ) / static_cast<double>( kSmpteSubframesPerFrame );
		return ( static_cast<double>( fn ) + frac ) * smpteRateInfo( frameRate ).frameDurationSec();
	}

	// Zero-allocation canonical formatting: "HH:MM:SS:FF" (NDF) or "HH:MM:SS;FF" (DF).
	[[nodiscard]] size_t formatToBuffer( std::span<char> outBuf ) const noexcept {
		if ( outBuf.size() < 12u ) {
			return 0u;
		}
		const char sep = isDropFrame() ? ';' : ':';
		outBuf[0] = static_cast<char>( '0' + ( hours / 10u ) );
		outBuf[1] = static_cast<char>( '0' + ( hours % 10u ) );
		outBuf[2] = ':';
		outBuf[3] = static_cast<char>( '0' + ( minutes / 10u ) );
		outBuf[4] = static_cast<char>( '0' + ( minutes % 10u ) );
		outBuf[5] = ':';
		outBuf[6] = static_cast<char>( '0' + ( seconds / 10u ) );
		outBuf[7] = static_cast<char>( '0' + ( seconds % 10u ) );
		outBuf[8] = sep;
		outBuf[9] = static_cast<char>( '0' + ( frames / 10u ) );
		outBuf[10] = static_cast<char>( '0' + ( frames % 10u ) );
		outBuf[11] = '\0';
		return 11u;
	}

	// Pack into exact 80-bit (10-byte) SMPTE 12M LTC BCD frame with 0xBFFC sync word.
	[[nodiscard]] bool packLtc80Bit( std::array<uint8_t, 10>& outBytes ) const noexcept {
		if ( !isValid() ) {
			return false;
		}
		outBytes.fill( 0u );
		const SmpteRateInfo info = smpteRateInfo( frameRate );
		const bool hfr = info.nominalFps > 30u;
		const uint8_t bcdFrame = hfr ? static_cast<uint8_t>( frames / 2u ) : frames;
		const uint8_t fieldLsb = hfr ? static_cast<uint8_t>( frames & 1u ) : 0u;

		outBytes[0] = static_cast<uint8_t>( bcdFrame % 10u );
		outBytes[1] = static_cast<uint8_t>( ( bcdFrame / 10u ) & 0x03u );
		if ( info.dropFrame ) {
			outBytes[1] |= static_cast<uint8_t>( 1u << 2u ); // bit 10 = Drop-Frame flag
		}
		if ( colorFrameFlag != 0u ) {
			outBytes[1] |= static_cast<uint8_t>( 1u << 3u ); // bit 11 = Color-Frame flag
		}
		outBytes[2] = static_cast<uint8_t>( seconds % 10u );
		outBytes[3] = static_cast<uint8_t>( ( seconds / 10u ) & 0x07u );
		outBytes[4] = static_cast<uint8_t>( minutes % 10u );
		outBytes[5] = static_cast<uint8_t>( ( minutes / 10u ) & 0x07u );
		outBytes[6] = static_cast<uint8_t>( hours % 10u );
		outBytes[7] = static_cast<uint8_t>( ( hours / 10u ) & 0x03u );
		if ( fieldLsb != 0u ) {
			outBytes[7] |= static_cast<uint8_t>( 1u << 3u ); // bit 59 = HFR frame-pair LSB (ST 12-3)
		}
		outBytes[8] = static_cast<uint8_t>( kSmpteLtcSyncWord & 0xFFu );
		outBytes[9] = static_cast<uint8_t>( ( kSmpteLtcSyncWord >> 8u ) & 0xFFu );
		return true;
	}

	// Unpack and validate an 80-bit (10-byte) SMPTE 12M LTC BCD frame.
	[[nodiscard]] static bool unpackLtc80Bit( std::span<const uint8_t> bytes, SmpteFrameRate rate,
											  SmpteTimecode& outTc ) noexcept {
		if ( bytes.size() != 10u ) {
			return false;
		}
		const uint16_t syncWord =
			static_cast<uint16_t>( bytes[8] ) | ( static_cast<uint16_t>( bytes[9] ) << 8u );
		if ( syncWord != kSmpteLtcSyncWord ) {
			return false;
		}
		const SmpteRateInfo info = smpteRateInfo( rate );
		const bool dropBit = ( ( bytes[1] >> 2u ) & 0x01u ) != 0u;
		if ( dropBit != info.dropFrame ) {
			return false;
		}
		const uint8_t fUnits = static_cast<uint8_t>( bytes[0] & 0x0Fu );
		const uint8_t fTens = static_cast<uint8_t>( bytes[1] & 0x03u );
		const uint8_t sUnits = static_cast<uint8_t>( bytes[2] & 0x0Fu );
		const uint8_t sTens = static_cast<uint8_t>( bytes[3] & 0x07u );
		const uint8_t mUnits = static_cast<uint8_t>( bytes[4] & 0x0Fu );
		const uint8_t mTens = static_cast<uint8_t>( bytes[5] & 0x07u );
		const uint8_t hUnits = static_cast<uint8_t>( bytes[6] & 0x0Fu );
		const uint8_t hTens = static_cast<uint8_t>( bytes[7] & 0x03u );
		if ( fUnits > 9u || sUnits > 9u || mUnits > 9u || hUnits > 9u ) {
			return false;
		}
		const uint8_t bcdFrame = static_cast<uint8_t>( fTens * 10u + fUnits );
		const bool hfr = info.nominalFps > 30u;
		const uint8_t fieldLsb = ( ( bytes[7] >> 3u ) & 0x01u );

		SmpteTimecode tc{};
		tc.frameRate = rate;
		tc.hours = static_cast<uint8_t>( hTens * 10u + hUnits );
		tc.minutes = static_cast<uint8_t>( mTens * 10u + mUnits );
		tc.seconds = static_cast<uint8_t>( sTens * 10u + sUnits );
		tc.frames = hfr ? static_cast<uint8_t>( bcdFrame * 2u + fieldLsb ) : bcdFrame;
		tc.colorFrameFlag = static_cast<uint8_t>( ( bytes[1] >> 3u ) & 0x01u );
		if ( !tc.isValid() ) {
			return false;
		}
		outTc = tc;
		return true;
	}
};
static_assert( std::is_trivially_copyable_v<SmpteTimecode>, "SmpteTimecode must be trivially copyable" );

// SMPTE 12M Vertical Interval Timecode (VITC) scanline packet with 8-bit CRC (x^8 + 1)
// computed over the full 90-bit VITC word including all nine [1, 0] sync bit pairs (SMPTE ST 12-1 §10.2.6).
struct VitcTimecodePacket {
	uint16_t videoLineNumber = 14u;
	uint8_t fieldMark = 0u;
	uint8_t crc8 = 0u;
	SmpteTimecode timecode{};
	std::array<uint8_t, 8> payloadBytes{};

	[[nodiscard]] static uint8_t computeVitcCrc8( std::span<const uint8_t> data ) noexcept {
		// 90-bit VITC stream: 8 groups of (sync[1,0] + 8 LSB-first payload bits) + sync[1,0] + 8 LSB-first CRC bits.
		// Under G(x) = x^8 + 1, bits in each mod-8 residue class across all 90 bits must XOR to 0.
		uint8_t parity = 0u;
		uint32_t bitPos = 0u;
		for ( const uint8_t b : data ) {
			parity ^= static_cast<uint8_t>( 1u << ( bitPos & 7u ) ); // sync bit 1 at bitPos (bitPos+1 is 0)
			bitPos += 2u;
			for ( uint32_t k = 0u; k < 8u; ++k ) {
				if ( ( ( b >> k ) & 1u ) != 0u ) {
					parity ^= static_cast<uint8_t>( 1u << ( bitPos & 7u ) );
				}
				++bitPos;
			}
		}
		// Final 2-bit sync pair [1, 0] immediately preceding the 8-bit CRC (bits 80..81 for 8-byte payload).
		parity ^= static_cast<uint8_t>( 1u << ( bitPos & 7u ) );
		bitPos += 2u;

		uint8_t crc = 0u;
		for ( uint32_t k = 0u; k < 8u; ++k ) {
			if ( ( ( parity >> ( ( bitPos + k ) & 7u ) ) & 1u ) != 0u ) {
				crc |= static_cast<uint8_t>( 1u << k );
			}
		}
		return crc;
	}

	[[nodiscard]] static uint8_t computeVitc90BitRemainder( std::span<const uint8_t> data,
															uint8_t crcByte ) noexcept {
		uint8_t reg = 0u;
		auto shiftBit = [&]( uint8_t bit ) noexcept {
			const uint8_t out = static_cast<uint8_t>( ( reg >> 7u ) & 1u );
			reg = static_cast<uint8_t>( ( ( reg << 1u ) & 0xFFu ) | ( ( bit & 1u ) ^ out ) );
		};
		for ( const uint8_t b : data ) {
			shiftBit( 1u );
			shiftBit( 0u );
			for ( uint32_t k = 0u; k < 8u; ++k ) {
				shiftBit( static_cast<uint8_t>( ( b >> k ) & 1u ) );
			}
		}
		shiftBit( 1u );
		shiftBit( 0u );
		for ( uint32_t k = 0u; k < 8u; ++k ) {
			shiftBit( static_cast<uint8_t>( ( crcByte >> k ) & 1u ) );
		}
		return reg;
	}

	[[nodiscard]] static bool encode( const SmpteTimecode& tc, uint16_t lineNum, uint8_t field,
									  VitcTimecodePacket& outPkt ) noexcept {
		std::array<uint8_t, 10> ltc{};
		if ( !tc.packLtc80Bit( ltc ) ) {
			return false;
		}
		outPkt.videoLineNumber = lineNum;
		outPkt.fieldMark = static_cast<uint8_t>( field & 1u );
		outPkt.timecode = tc;
		std::memcpy( outPkt.payloadBytes.data(), ltc.data(), 8u );
		outPkt.crc8 = computeVitcCrc8( outPkt.payloadBytes );
		return true;
	}

	[[nodiscard]] bool verifyIntegrity() const noexcept {
		return timecode.isValid() && ( computeVitc90BitRemainder( payloadBytes, crc8 ) == 0u );
	}
};
static_assert( std::is_trivially_copyable_v<VitcTimecodePacket>,
			   "VitcTimecodePacket must be trivially copyable" );

// ============================================================================
// 2. Strict Mirrored Configuration Schema (Zero Hardcoded Policy Limits)
// ============================================================================

struct LiveLinkAndVirtualProductionConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	SmpteFrameRate defaultTimecodeRate = SmpteFrameRate::Fps24;

	// LiveLink subject & skeleton capacities (overridable upward without arbitrary ceiling).
	uint32_t maxLiveLinkSubjects = 32u;
	uint32_t maxBonesPerSubject = 128u;

	// OSC 1.0 UDP & packet caps.
	uint32_t oscUdpBufferBytes = 65536u;
	uint32_t oscMaxArgsPerMessage = 64u;
	uint32_t oscMaxBundleElements = 64u;
	uint16_t oscDefaultListenPort = 11111u;

	// Art-Net 4 / ANSI E1.31 sACN DMX512 caps.
	uint32_t dmxMaxUniverses = 16u;
	uint32_t dmxMaxFixtures = 256u;
	uint16_t dmxArtNetPort = 6454u;
	uint16_t dmxSacnPort = 5568u;
	uint8_t dmxDefaultPriority = 100u;

	// OpenColorIO v2 & .cube LUT caps.
	uint32_t ocioMaxColorspaces = 64u;
	uint32_t ocioMaxDisplays = 16u;
	uint32_t ocioMaxViewsPerDisplay = 16u;
	uint32_t ocioMax1dLutSize = 65536u;
	uint32_t ocioMax3dLutEdge = 65u;

	// Genlock PLL parameters.
	double genlockDriftClampMs = 2.5;
	double genlockKp = 0.25;
	double genlockKi = 0.03;
	double genlockLockThresholdMs = 0.15;
	double genlockUnlockThresholdMs = 1.0;

	// Audio-to-FACS spectral formant & onset driver parameters.
	float audioToFacsNoiseFloorRms = 0.015f;
	float audioToFacsAttackHz = 42.0f;
	float audioToFacsReleaseHz = 12.0f;
	float audioToFacsJawGain = 1.15f;
	float audioToFacsFunnelGain = 0.95f;
	float audioToFacsPuckerGain = 0.90f;
	float audioToFacsSmileGain = 0.85f;
	float audioToFacsBrowGain = 0.55f;
	float audioToFacsMicroBlinkGain = 0.45f;
	float audioToFacsF1LowHz = 300.0f;
	float audioToFacsF1HighHz = 850.0f;
	float audioToFacsF2LowHz = 900.0f;
	float audioToFacsF2HighHz = 2500.0f;
	float audioToFacsSibilantHz = 5500.0f;

	// Zero-copy IOSurface / Syphon video exchange limits.
	uint32_t videoExchangeMaxWidth = 8192u;
	uint32_t videoExchangeMaxHeight = 4320u;

	[[nodiscard]] bool operator==( const LiveLinkAndVirtualProductionConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<LiveLinkAndVirtualProductionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		LiveLinkAndVirtualProductionConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		const std::string tcRateStr = r.requireString( "default_timecode_rate" );
		if ( !parseSmpteFrameRate( tcRateStr, cfg.defaultTimecodeRate ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_timecode_rate",
					"expected one of: fps_23_976, fps_24, fps_25, fps_29_97_df, fps_30, fps_50, "
					"fps_59_94_df, fps_60" );
		}

		cfg.maxLiveLinkSubjects = r.requireUintAtLeast( "max_livelink_subjects", 1u );
		cfg.maxBonesPerSubject = r.requireUintAtLeast( "max_bones_per_subject", 1u );

		cfg.oscUdpBufferBytes = r.requireUintAtLeast( "osc_udp_buffer_bytes", 256u );
		cfg.oscMaxArgsPerMessage = r.requireUintAtLeast( "osc_max_args_per_message", 1u );
		cfg.oscMaxBundleElements = r.requireUintAtLeast( "osc_max_bundle_elements", 1u );
		cfg.oscDefaultListenPort = static_cast<uint16_t>( r.requireUint( "osc_default_listen_port", 1u, 65535u ) );

		cfg.dmxMaxUniverses = r.requireUint( "dmx_max_universes", 1u, kSacnMaxUniverse );
		cfg.dmxMaxFixtures = r.requireUintAtLeast( "dmx_max_fixtures", 1u );
		cfg.dmxArtNetPort = static_cast<uint16_t>( r.requireUint( "dmx_artnet_port", 1u, 65535u ) );
		cfg.dmxSacnPort = static_cast<uint16_t>( r.requireUint( "dmx_sacn_port", 1u, 65535u ) );
		cfg.dmxDefaultPriority = static_cast<uint8_t>( r.requireUint( "dmx_default_priority", 0u, kSacnMaxPriority ) );

		cfg.ocioMaxColorspaces = r.requireUintAtLeast( "ocio_max_colorspaces", 1u );
		cfg.ocioMaxDisplays = r.requireUintAtLeast( "ocio_max_displays", 1u );
		cfg.ocioMaxViewsPerDisplay = r.requireUintAtLeast( "ocio_max_views_per_display", 1u );
		cfg.ocioMax1dLutSize = r.requireUintAtLeast( "ocio_max_1d_lut_size", 2u );
		cfg.ocioMax3dLutEdge = r.requireUintAtLeast( "ocio_max_3d_lut_edge", 2u );

		cfg.genlockDriftClampMs = r.requireDouble( "genlock_drift_clamp_ms", 0.05, 100.0 );
		cfg.genlockKp = r.requireDouble( "genlock_kp", 0.001, 1.5 );
		cfg.genlockKi = r.requireDouble( "genlock_ki", 0.0, 0.5 );
		cfg.genlockLockThresholdMs = r.requireDouble( "genlock_lock_threshold_ms", 0.001, 50.0 );
		cfg.genlockUnlockThresholdMs = r.requireDouble( "genlock_unlock_threshold_ms", 0.002, 100.0 );

		cfg.audioToFacsNoiseFloorRms = r.requireFloat( "audio_to_facs_noise_floor_rms", 1e-5f, 0.5f );
		cfg.audioToFacsAttackHz = r.requireFloat( "audio_to_facs_attack_hz", 1.0f, 500.0f );
		cfg.audioToFacsReleaseHz = r.requireFloat( "audio_to_facs_release_hz", 0.5f, 250.0f );
		cfg.audioToFacsJawGain = r.requireFloat( "audio_to_facs_jaw_gain", 0.0f, 8.0f );
		cfg.audioToFacsFunnelGain = r.requireFloat( "audio_to_facs_funnel_gain", 0.0f, 8.0f );
		cfg.audioToFacsPuckerGain = r.requireFloat( "audio_to_facs_pucker_gain", 0.0f, 8.0f );
		cfg.audioToFacsSmileGain = r.requireFloat( "audio_to_facs_smile_gain", 0.0f, 8.0f );
		cfg.audioToFacsBrowGain = r.requireFloat( "audio_to_facs_brow_gain", 0.0f, 8.0f );
		cfg.audioToFacsMicroBlinkGain = r.requireFloat( "audio_to_facs_micro_blink_gain", 0.0f, 8.0f );
		cfg.audioToFacsF1LowHz = r.requireFloat( "audio_to_facs_f1_low_hz", 80.0f, 1500.0f );
		cfg.audioToFacsF1HighHz = r.requireFloat( "audio_to_facs_f1_high_hz", 150.0f, 3000.0f );
		cfg.audioToFacsF2LowHz = r.requireFloat( "audio_to_facs_f2_low_hz", 400.0f, 4000.0f );
		cfg.audioToFacsF2HighHz = r.requireFloat( "audio_to_facs_f2_high_hz", 800.0f, 8000.0f );
		cfg.audioToFacsSibilantHz = r.requireFloat( "audio_to_facs_sibilant_hz", 2000.0f, 18000.0f );

		cfg.videoExchangeMaxWidth = r.requireUintAtLeast( "video_exchange_max_width", 16u );
		cfg.videoExchangeMaxHeight = r.requireUintAtLeast( "video_exchange_max_height", 16u );

		// Cross-field physical & control-loop invariant validation.
		if ( r.ok() && cfg.genlockLockThresholdMs >= cfg.genlockUnlockThresholdMs ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "genlock_lock_threshold_ms",
					"genlock_lock_threshold_ms must be strictly less than genlock_unlock_threshold_ms" );
		}
		if ( r.ok() && cfg.genlockUnlockThresholdMs > cfg.genlockDriftClampMs ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "genlock_unlock_threshold_ms",
					"genlock_unlock_threshold_ms must be <= genlock_drift_clamp_ms" );
		}
		if ( r.ok() && cfg.audioToFacsF1LowHz >= cfg.audioToFacsF1HighHz ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "audio_to_facs_f1_low_hz",
					"audio_to_facs_f1_low_hz must be strictly less than audio_to_facs_f1_high_hz" );
		}
		if ( r.ok() && cfg.audioToFacsF2LowHz >= cfg.audioToFacsF2HighHz ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "audio_to_facs_f2_low_hz",
					"audio_to_facs_f2_low_hz must be strictly less than audio_to_facs_f2_high_hz" );
		}
		if ( r.ok() && cfg.audioToFacsF2HighHz >= cfg.audioToFacsSibilantHz ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "audio_to_facs_sibilant_hz",
					"audio_to_facs_sibilant_hz must exceed audio_to_facs_f2_high_hz" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LiveLinkAndVirtualProductionConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<LiveLinkAndVirtualProductionConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<LiveLinkAndVirtualProductionConfig>
	fromJsonString( std::string_view jsonText, std::string_view virtualPath = "<memory>" ) {
		auto doc = engine::core::parseConfigJson( jsonText, virtualPath );
		if ( !doc ) {
			return engine::core::configErr<LiveLinkAndVirtualProductionConfig>( std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<LiveLinkAndVirtualProductionConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::TypeMismatch,
				std::string( virtualPath ),
				{},
				doc.value().line(),
				doc.value().column(),
				"config root JSON value must be an object",
			} );
		}
		return fromConfig( doc.value().asObject(), virtualPath );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LiveLinkAndVirtualProductionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LiveLinkAndVirtualProductionConfig>(
			"Cinematics/VirtualProduction/LiveLinkAndVirtualProduction" );
	}
};

// ============================================================================
// 3. Genlock Phase-Locked Loop (PLL) Clock
// ============================================================================

struct GenlockSample {
	double localTimeSec = 0.0;
	double houseSyncTimeSec = 0.0;
	double phaseErrorMs = 0.0;
	double nextFrameDurationSec = 1.0 / 24.0;
	double rateMultiplier = 1.0;
	uint64_t frameIndex = 0ull;
	SmpteTimecode timecode{};
	bool locked = false;
};
static_assert( std::is_trivially_copyable_v<GenlockSample>, "GenlockSample must be trivially copyable" );

class GenlockClock {
public:
	GenlockClock() = default;

	void configure( const LiveLinkAndVirtualProductionConfig& cfg, SmpteFrameRate rate,
					int64_t startFrameOffset = 0LL ) noexcept {
		kp_ = cfg.genlockKp;
		ki_ = cfg.genlockKi;
		driftClampSec_ = cfg.genlockDriftClampMs * 0.001;
		lockThresholdMs_ = cfg.genlockLockThresholdMs;
		unlockThresholdMs_ = cfg.genlockUnlockThresholdMs;
		rate_ = rate;
		nominalPeriodSec_ = smpteRateInfo( rate ).frameDurationSec();
		startFrameOffset_ = startFrameOffset;
		reset( 0.0 );
	}

	void reset( double initialLocalTimeSec = 0.0 ) noexcept {
		localTimeSec_ = std::isfinite( initialLocalTimeSec ) ? initialLocalTimeSec : 0.0;
		integratorSec_ = 0.0;
		lastPhaseErrorMs_ = 0.0;
		nextDurationSec_ = nominalPeriodSec_;
		frameIndex_ = 0ull;
		lockedStreak_ = 0u;
		locked_ = false;
		initialized_ = false;
	}

	// Set an explicit initial phase offset before stepping against external house sync pulses.
	void seedLocalClock( double localTimeSec ) noexcept {
		if ( !std::isfinite( localTimeSec ) ) {
			return;
		}
		localTimeSec_ = localTimeSec;
		initialized_ = true;
	}

	// Advance the PI Phase-Locked Loop by one external house sync pulse (zero allocations).
	// Rejects non-finite timestamps BEFORE altering any PLL integrator or clock state.
	[[nodiscard]] GenlockSample stepWithHouseSync( double houseSyncTimeSec ) noexcept {
		if ( !std::isfinite( houseSyncTimeSec ) ) {
			GenlockSample unchanged{};
			unchanged.localTimeSec = localTimeSec_;
			unchanged.houseSyncTimeSec = localTimeSec_;
			unchanged.phaseErrorMs = lastPhaseErrorMs_;
			unchanged.nextFrameDurationSec = nextDurationSec_;
			unchanged.rateMultiplier =
				( nominalPeriodSec_ > 1e-12 ) ? ( nextDurationSec_ / nominalPeriodSec_ ) : 1.0;
			unchanged.frameIndex = frameIndex_;
			unchanged.timecode = SmpteTimecode::fromFrameNumber(
				startFrameOffset_ + static_cast<int64_t>( frameIndex_ ), rate_ );
			unchanged.locked = locked_;
			return unchanged;
		}
		if ( !initialized_ ) {
			localTimeSec_ = houseSyncTimeSec;
			initialized_ = true;
		}

		const double phaseErrorSec = houseSyncTimeSec - localTimeSec_;
		const double phaseErrorMs = phaseErrorSec * 1000.0;
		lastPhaseErrorMs_ = phaseErrorMs;

		const double clampedErrSec = std::clamp( phaseErrorSec, -driftClampSec_, driftClampSec_ );
		const double maxIntSec = ( ki_ > 1e-9 ) ? ( driftClampSec_ / ki_ ) : driftClampSec_;
		integratorSec_ = std::clamp( integratorSec_ + clampedErrSec, -maxIntSec, maxIntSec );

		const double correctionSec =
			std::clamp( kp_ * clampedErrSec + ki_ * integratorSec_, -driftClampSec_, driftClampSec_ );
		nextDurationSec_ = std::max( nominalPeriodSec_ * 0.5, nominalPeriodSec_ + correctionSec );

		const double absErrMs = std::fabs( phaseErrorMs );
		if ( !locked_ ) {
			if ( absErrMs <= lockThresholdMs_ ) {
				++lockedStreak_;
				if ( lockedStreak_ >= 4u ) {
					locked_ = true;
				}
			} else {
				lockedStreak_ = 0u;
			}
		} else if ( absErrMs > unlockThresholdMs_ ) {
			locked_ = false;
			lockedStreak_ = 0u;
		}

		GenlockSample sample{};
		sample.localTimeSec = localTimeSec_;
		sample.houseSyncTimeSec = houseSyncTimeSec;
		sample.phaseErrorMs = phaseErrorMs;
		sample.nextFrameDurationSec = nextDurationSec_;
		sample.rateMultiplier =
			( nominalPeriodSec_ > 1e-12 ) ? ( nextDurationSec_ / nominalPeriodSec_ ) : 1.0;
		sample.frameIndex = frameIndex_;
		sample.timecode = SmpteTimecode::fromFrameNumber(
			startFrameOffset_ + static_cast<int64_t>( frameIndex_ ), rate_ );
		sample.locked = locked_;

		// Advance local clock to predicted timestamp of the next frame edge.
		localTimeSec_ += nextDurationSec_;
		++frameIndex_;
		return sample;
	}

	[[nodiscard]] bool isLocked() const noexcept { return locked_; }
	[[nodiscard]] double lastPhaseErrorMs() const noexcept { return lastPhaseErrorMs_; }
	[[nodiscard]] double localTimeSec() const noexcept { return localTimeSec_; }
	[[nodiscard]] uint64_t frameIndex() const noexcept { return frameIndex_; }
	[[nodiscard]] SmpteFrameRate frameRate() const noexcept { return rate_; }

private:
	double kp_ = 0.25;
	double ki_ = 0.03;
	double driftClampSec_ = 0.0025;
	double lockThresholdMs_ = 0.15;
	double unlockThresholdMs_ = 1.0;
	double nominalPeriodSec_ = 1.0 / 24.0;
	SmpteFrameRate rate_ = SmpteFrameRate::Fps24;
	int64_t startFrameOffset_ = 0LL;

	double localTimeSec_ = 0.0;
	double integratorSec_ = 0.0;
	double lastPhaseErrorMs_ = 0.0;
	double nextDurationSec_ = 1.0 / 24.0;
	uint64_t frameIndex_ = 0ull;
	uint32_t lockedStreak_ = 0u;
	bool locked_ = false;
	bool initialized_ = false;
};

// ============================================================================
// 4. Apple ARKit 52-Blendshape Facial Frame & LiveLink Skeletal Mocap Frame
// ============================================================================

enum class ArKitBlendShape : uint8_t {
	EyeBlinkLeft = 0u,
	EyeLookDownLeft = 1u,
	EyeLookInLeft = 2u,
	EyeLookOutLeft = 3u,
	EyeLookUpLeft = 4u,
	EyeSquintLeft = 5u,
	EyeWideLeft = 6u,
	EyeBlinkRight = 7u,
	EyeLookDownRight = 8u,
	EyeLookInRight = 9u,
	EyeLookOutRight = 10u,
	EyeLookUpRight = 11u,
	EyeSquintRight = 12u,
	EyeWideRight = 13u,
	JawForward = 14u,
	JawLeft = 15u,
	JawRight = 16u,
	JawOpen = 17u,
	MouthClose = 18u,
	MouthFunnel = 19u,
	MouthPucker = 20u,
	MouthLeft = 21u,
	MouthRight = 22u,
	MouthSmileLeft = 23u,
	MouthSmileRight = 24u,
	MouthFrownLeft = 25u,
	MouthFrownRight = 26u,
	MouthDimpleLeft = 27u,
	MouthDimpleRight = 28u,
	MouthStretchLeft = 29u,
	MouthStretchRight = 30u,
	MouthRollLower = 31u,
	MouthRollUpper = 32u,
	MouthShrugLower = 33u,
	MouthShrugUpper = 34u,
	MouthPressLeft = 35u,
	MouthPressRight = 36u,
	MouthLowerDownLeft = 37u,
	MouthLowerDownRight = 38u,
	MouthUpperUpLeft = 39u,
	MouthUpperUpRight = 40u,
	BrowDownLeft = 41u,
	BrowDownRight = 42u,
	BrowInnerUp = 43u,
	BrowOuterUpLeft = 44u,
	BrowOuterUpRight = 45u,
	CheekPuff = 46u,
	CheekSquintLeft = 47u,
	CheekSquintRight = 48u,
	NoseSneerLeft = 49u,
	NoseSneerRight = 50u,
	TongueOut = 51u,
};

inline constexpr std::array<std::string_view, kArKitBlendShapeCount> kArKitBlendShapeNames = { {
	"eyeBlinkLeft",
	"eyeLookDownLeft",
	"eyeLookInLeft",
	"eyeLookOutLeft",
	"eyeLookUpLeft",
	"eyeSquintLeft",
	"eyeWideLeft",
	"eyeBlinkRight",
	"eyeLookDownRight",
	"eyeLookInRight",
	"eyeLookOutRight",
	"eyeLookUpRight",
	"eyeSquintRight",
	"eyeWideRight",
	"jawForward",
	"jawLeft",
	"jawRight",
	"jawOpen",
	"mouthClose",
	"mouthFunnel",
	"mouthPucker",
	"mouthLeft",
	"mouthRight",
	"mouthSmileLeft",
	"mouthSmileRight",
	"mouthFrownLeft",
	"mouthFrownRight",
	"mouthDimpleLeft",
	"mouthDimpleRight",
	"mouthStretchLeft",
	"mouthStretchRight",
	"mouthRollLower",
	"mouthRollUpper",
	"mouthShrugLower",
	"mouthShrugUpper",
	"mouthPressLeft",
	"mouthPressRight",
	"mouthLowerDownLeft",
	"mouthLowerDownRight",
	"mouthUpperUpLeft",
	"mouthUpperUpRight",
	"browDownLeft",
	"browDownRight",
	"browInnerUp",
	"browOuterUpLeft",
	"browOuterUpRight",
	"cheekPuff",
	"cheekSquintLeft",
	"cheekSquintRight",
	"noseSneerLeft",
	"noseSneerRight",
	"tongueOut",
} };

[[nodiscard]] constexpr std::optional<ArKitBlendShape>
findArKitBlendShapeByName( std::string_view name ) noexcept {
	for ( uint32_t i = 0u; i < kArKitBlendShapeCount; ++i ) {
		if ( kArKitBlendShapeNames[i] == name ) {
			return static_cast<ArKitBlendShape>( i );
		}
	}
	return std::nullopt;
}

struct ArKit52FacialFrame {
	uint32_t subjectId = 0u;
	double timestampSec = 0.0;
	SmpteTimecode timecode{};
	simd_float4 headOrientationQuat{ 0.0f, 0.0f, 0.0f, 1.0f }; // (x, y, z, w)
	simd_float3 headPositionCm{ 0.0f, 0.0f, 0.0f };
	simd_float2 leftEyeYawPitchRad{ 0.0f, 0.0f };
	simd_float2 rightEyeYawPitchRad{ 0.0f, 0.0f };
	std::array<float, kArKitBlendShapeCount> weights{};
	float confidence01 = 1.0f;
	bool valid = false;

	[[nodiscard]] float weight( ArKitBlendShape shape ) const noexcept {
		return weights[static_cast<size_t>( shape )];
	}

	void setWeight( ArKitBlendShape shape, float val ) noexcept {
		weights[static_cast<size_t>( shape )] = std::clamp( val, 0.0f, 1.0f );
	}

	void clearWeights() noexcept { weights.fill( 0.0f ); }

	[[nodiscard]] bool isAllFinite() const noexcept {
		if ( !std::isfinite( timestampSec ) || !std::isfinite( confidence01 ) ) {
			return false;
		}
		if ( !std::isfinite( headOrientationQuat.x ) || !std::isfinite( headOrientationQuat.y ) ||
			 !std::isfinite( headOrientationQuat.z ) || !std::isfinite( headOrientationQuat.w ) ) {
			return false;
		}
		if ( !std::isfinite( headPositionCm.x ) || !std::isfinite( headPositionCm.y ) ||
			 !std::isfinite( headPositionCm.z ) ) {
			return false;
		}
		for ( const float w : weights ) {
			if ( !std::isfinite( w ) ) {
				return false;
			}
		}
		return true;
	}
};
static_assert( std::is_trivially_copyable_v<ArKit52FacialFrame>,
			   "ArKit52FacialFrame must be trivially copyable" );

struct LiveLinkBoneTransform {
	uint32_t boneHash = 0u;
	int32_t parentIndex = -1;
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_float4 rotationQuat{ 0.0f, 0.0f, 0.0f, 1.0f }; // (x, y, z, w)
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };
};
static_assert( std::is_trivially_copyable_v<LiveLinkBoneTransform>,
			   "LiveLinkBoneTransform must be trivially copyable" );

// Pre-sized skeletal body mocap pose (zero steady-state heap allocations once reserved).
struct LiveLinkBodyFrame {
	uint32_t subjectId = 0u;
	double timestampSec = 0.0;
	SmpteTimecode timecode{};
	uint32_t activeBoneCount = 0u;
	std::vector<LiveLinkBoneTransform> bones{};
	bool valid = false;

	void reserveCapacity( uint32_t maxBones ) {
		bones.assign( maxBones, LiveLinkBoneTransform{} );
		activeBoneCount = 0u;
		valid = false;
	}

	[[nodiscard]] std::span<const LiveLinkBoneTransform> activeBones() const noexcept {
		const size_t n = std::min<size_t>( activeBoneCount, bones.size() );
		return std::span<const LiveLinkBoneTransform>( bones.data(), n );
	}
};

// ============================================================================
// 5. OSC 1.0 Strict Binary Message & #bundle Types (Zero-Copy Views)
// ============================================================================

enum class OscArgType : char {
	Int32 = 'i',
	Float32 = 'f',
	String = 's',
	Blob = 'b',
	True = 'T',
	False = 'F',
};

struct OscArgView {
	OscArgType type = OscArgType::Int32;
	int32_t intVal = 0;
	float floatVal = 0.0f;
	std::string_view strVal{};
	std::span<const uint8_t> blobVal{};

	[[nodiscard]] static constexpr OscArgView makeInt( int32_t v ) noexcept {
		OscArgView a{};
		a.type = OscArgType::Int32;
		a.intVal = v;
		return a;
	}

	[[nodiscard]] static constexpr OscArgView makeFloat( float v ) noexcept {
		OscArgView a{};
		a.type = OscArgType::Float32;
		a.floatVal = v;
		return a;
	}

	[[nodiscard]] static constexpr OscArgView makeString( std::string_view s ) noexcept {
		OscArgView a{};
		a.type = OscArgType::String;
		a.strVal = s;
		return a;
	}

	[[nodiscard]] static constexpr OscArgView makeBlob( std::span<const uint8_t> b ) noexcept {
		OscArgView a{};
		a.type = OscArgType::Blob;
		a.blobVal = b;
		return a;
	}
};

struct OscMessageView {
	std::string_view address{};
	std::span<const OscArgView> args{};
};

enum class OscCodecStatus : uint8_t {
	Ok = 0u,
	BufferTooSmall = 1u,
	InvalidAlignment = 2u,
	InvalidAddress = 3u,
	InvalidTypeTag = 4u,
	UnsupportedTypeTag = 5u,
	TruncatedPayload = 6u,
	NonZeroPadding = 7u,
	ArgLimitExceeded = 8u,
	BundleLimitExceeded = 9u,
	InvalidBundleHeader = 10u,
	TrailingGarbage = 11u,
	NonFiniteFloat = 12u,
};

// ============================================================================
// 6. Audio-to-FACS Spectral Formant & Onset Diagnostics
// ============================================================================

struct AudioToFacsFeatures {
	float broadbandRms = 0.0f;
	float voiceActivity01 = 0.0f;
	float f1Energy = 0.0f;
	float f2Energy = 0.0f;
	float sibilantEnergy = 0.0f;
	float f1CentroidHz = 500.0f;
	float f2CentroidHz = 1500.0f;
	float pitchHz = 185.0f;
	float zeroCrossingRate = 0.0f;
	float onsetEnvelope01 = 0.0f;
	float jawOpen = 0.0f;
	float mouthFunnel = 0.0f;
	float mouthPucker = 0.0f;
	float mouthSmile = 0.0f;
	float browInnerUp = 0.0f;
	float microBlink = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AudioToFacsFeatures>,
			   "AudioToFacsFeatures must be trivially copyable" );

// ============================================================================
// 7. OpenColorIO (OCIO v2) Config, ASC CDL v1.2 & .cube 1D/3D LUT Types
// ============================================================================

struct AscCdlGrade {
	simd_float3 slope{ 1.0f, 1.0f, 1.0f };
	simd_float3 offset{ 0.0f, 0.0f, 0.0f };
	simd_float3 power{ 1.0f, 1.0f, 1.0f };
	float saturation = 1.0f;
	simd_float3 lumaWeights{ 0.2126f, 0.7152f, 0.0722f }; // Standard ASC CDL v1.2 Rec.709 weights

	[[nodiscard]] bool isIdentity() const noexcept {
		return std::fabs( slope.x - 1.0f ) < 1e-6f && std::fabs( slope.y - 1.0f ) < 1e-6f &&
			   std::fabs( slope.z - 1.0f ) < 1e-6f && std::fabs( offset.x ) < 1e-6f &&
			   std::fabs( offset.y ) < 1e-6f && std::fabs( offset.z ) < 1e-6f &&
			   std::fabs( power.x - 1.0f ) < 1e-6f && std::fabs( power.y - 1.0f ) < 1e-6f &&
			   std::fabs( power.z - 1.0f ) < 1e-6f && std::fabs( saturation - 1.0f ) < 1e-6f;
	}

	[[nodiscard]] simd_float3 apply( simd_float3 rgb ) const noexcept {
		const float rx = std::max( rgb.x * slope.x + offset.x, 0.0f );
		const float ry = std::max( rgb.y * slope.y + offset.y, 0.0f );
		const float rz = std::max( rgb.z * slope.z + offset.z, 0.0f );
		const float px = ( std::fabs( power.x - 1.0f ) < 1e-7f ) ? rx : std::pow( rx, power.x );
		const float py = ( std::fabs( power.y - 1.0f ) < 1e-7f ) ? ry : std::pow( ry, power.y );
		const float pz = ( std::fabs( power.z - 1.0f ) < 1e-7f ) ? rz : std::pow( rz, power.z );
		const float luma = lumaWeights.x * px + lumaWeights.y * py + lumaWeights.z * pz;
		return simd_make_float3( luma + saturation * ( px - luma ), luma + saturation * ( py - luma ),
								 luma + saturation * ( pz - luma ) );
	}
};
static_assert( std::is_trivially_copyable_v<AscCdlGrade>, "AscCdlGrade must be trivially copyable" );

struct OcioRoleEntry {
	std::string role{};
	std::string colorspace{};
};

struct OcioDisplayView {
	std::string name{};
	std::string colorspace{};
	std::string looks{};
};

struct OcioDisplayEntry {
	std::string name{};
	std::vector<OcioDisplayView> views{};
};

struct OcioColorSpaceEntry {
	std::string name{};
	std::string family{};
	std::string bitdepth{};
	std::string encoding{};
	bool isData = false;
	engine::color::ColorSpaceId mappedEngineSpace = engine::color::kColorSpaceRec709_sRgb;
	bool hasEngineSpaceMapping = false;
};

struct OcioConfigDocument {
	uint32_t majorVersion = 2u;
	uint32_t minorVersion = 0u;
	std::string description{};
	std::vector<OcioRoleEntry> roles{};
	std::vector<OcioDisplayEntry> displays{};
	std::vector<OcioColorSpaceEntry> colorspaces{};

	[[nodiscard]] std::string_view findRole( std::string_view roleName ) const noexcept {
		for ( const OcioRoleEntry& r : roles ) {
			if ( r.role == roleName ) {
				return r.colorspace;
			}
		}
		return {};
	}

	[[nodiscard]] const OcioColorSpaceEntry* findColorSpace( std::string_view name ) const noexcept {
		for ( const OcioColorSpaceEntry& cs : colorspaces ) {
			if ( cs.name == name ) {
				return &cs;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const OcioDisplayView* findDisplayView( std::string_view displayName,
														  std::string_view viewName ) const noexcept {
		for ( const OcioDisplayEntry& d : displays ) {
			if ( d.name == displayName ) {
				for ( const OcioDisplayView& v : d.views ) {
					if ( v.name == viewName ) {
						return &v;
					}
				}
			}
		}
		return nullptr;
	}
};

struct CubeLut1D {
	std::string title{};
	uint32_t size = 0u;
	simd_float3 domainMin{ 0.0f, 0.0f, 0.0f };
	simd_float3 domainMax{ 1.0f, 1.0f, 1.0f };
	std::vector<simd_float3> table{};

	[[nodiscard]] bool valid() const noexcept { return size >= 2u && table.size() == size; }

	[[nodiscard]] simd_float3 sample( simd_float3 rgb ) const noexcept {
		if ( !valid() ) {
			return rgb;
		}
		const float scale = static_cast<float>( size - 1u );
		auto evalChan = [&]( float val, float dMin, float dMax, int lane ) noexcept -> float {
			const float invRange = 1.0f / std::max( dMax - dMin, 1e-7f );
			const float u = std::clamp( ( val - dMin ) * invRange, 0.0f, 1.0f ) * scale;
			const uint32_t i0 = std::min<uint32_t>( static_cast<uint32_t>( u ), size - 1u );
			const uint32_t i1 = std::min<uint32_t>( i0 + 1u, size - 1u );
			const float frac = u - static_cast<float>( i0 );
			const float v0 = ( lane == 0 ) ? table[i0].x : ( ( lane == 1 ) ? table[i0].y : table[i0].z );
			const float v1 = ( lane == 0 ) ? table[i1].x : ( ( lane == 1 ) ? table[i1].y : table[i1].z );
			return v0 + ( v1 - v0 ) * frac;
		};
		return simd_make_float3( evalChan( rgb.x, domainMin.x, domainMax.x, 0 ),
								 evalChan( rgb.y, domainMin.y, domainMax.y, 1 ),
								 evalChan( rgb.z, domainMin.z, domainMax.z, 2 ) );
	}
};

struct CubeLut3D {
	std::string title{};
	uint32_t edgeDim = 0u;
	simd_float3 domainMin{ 0.0f, 0.0f, 0.0f };
	simd_float3 domainMax{ 1.0f, 1.0f, 1.0f };
	std::vector<simd_float3> table{}; // Adobe .cube order: R fastest (x), G (y), B slowest (z)

	[[nodiscard]] bool valid() const noexcept {
		return edgeDim >= 2u && table.size() == static_cast<size_t>( edgeDim ) * edgeDim * edgeDim;
	}

	[[nodiscard]] simd_float3 at( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return table[( static_cast<size_t>( z ) * edgeDim + y ) * edgeDim + x];
	}

	// Exact 6-tetrahedra barycentric interpolation (preserves neutral diagonal & saturated hues).
	[[nodiscard]] simd_float3 sampleTetrahedral( simd_float3 rgb ) const noexcept {
		if ( !valid() ) {
			return rgb;
		}
		const float scale = static_cast<float>( edgeDim - 1u );
		const float rx = std::clamp( ( rgb.x - domainMin.x ) / std::max( domainMax.x - domainMin.x, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;
		const float gy = std::clamp( ( rgb.y - domainMin.y ) / std::max( domainMax.y - domainMin.y, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;
		const float bz = std::clamp( ( rgb.z - domainMin.z ) / std::max( domainMax.z - domainMin.z, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;

		const uint32_t x0 = std::min<uint32_t>( static_cast<uint32_t>( rx ), edgeDim - 1u );
		const uint32_t y0 = std::min<uint32_t>( static_cast<uint32_t>( gy ), edgeDim - 1u );
		const uint32_t z0 = std::min<uint32_t>( static_cast<uint32_t>( bz ), edgeDim - 1u );
		const uint32_t x1 = std::min<uint32_t>( x0 + 1u, edgeDim - 1u );
		const uint32_t y1 = std::min<uint32_t>( y0 + 1u, edgeDim - 1u );
		const uint32_t z1 = std::min<uint32_t>( z0 + 1u, edgeDim - 1u );

		const float fx = rx - static_cast<float>( x0 );
		const float fy = gy - static_cast<float>( y0 );
		const float fz = bz - static_cast<float>( z0 );

		const simd_float3 c000 = at( x0, y0, z0 );
		const simd_float3 c111 = at( x1, y1, z1 );
		simd_float3 cA{};
		simd_float3 cB{};
		float wA = 0.0f;
		float wB = 0.0f;
		float wC = 0.0f;

		if ( fx >= fy ) {
			if ( fy >= fz ) {
				cA = at( x1, y0, z0 );
				cB = at( x1, y1, z0 );
				wA = fx;
				wB = fy;
				wC = fz;
			} else if ( fx >= fz ) {
				cA = at( x1, y0, z0 );
				cB = at( x1, y0, z1 );
				wA = fx;
				wB = fz;
				wC = fy;
			} else {
				cA = at( x0, y0, z1 );
				cB = at( x1, y0, z1 );
				wA = fz;
				wB = fx;
				wC = fy;
			}
		} else {
			if ( fz > fy ) {
				cA = at( x0, y0, z1 );
				cB = at( x0, y1, z1 );
				wA = fz;
				wB = fy;
				wC = fx;
			} else if ( fz > fx ) {
				cA = at( x0, y1, z0 );
				cB = at( x0, y1, z1 );
				wA = fy;
				wB = fz;
				wC = fx;
			} else {
				cA = at( x0, y1, z0 );
				cB = at( x1, y1, z0 );
				wA = fy;
				wB = fx;
				wC = fz;
			}
		}

		return c000 + wA * ( cA - c000 ) + wB * ( cB - cA ) + wC * ( c111 - cB );
	}

	// Reference trilinear lookup for comparative diagnostics.
	[[nodiscard]] simd_float3 sampleTrilinear( simd_float3 rgb ) const noexcept {
		if ( !valid() ) {
			return rgb;
		}
		const float scale = static_cast<float>( edgeDim - 1u );
		const float rx = std::clamp( ( rgb.x - domainMin.x ) / std::max( domainMax.x - domainMin.x, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;
		const float gy = std::clamp( ( rgb.y - domainMin.y ) / std::max( domainMax.y - domainMin.y, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;
		const float bz = std::clamp( ( rgb.z - domainMin.z ) / std::max( domainMax.z - domainMin.z, 1e-7f ),
									 0.0f, 1.0f ) *
						 scale;

		const uint32_t x0 = std::min<uint32_t>( static_cast<uint32_t>( rx ), edgeDim - 1u );
		const uint32_t y0 = std::min<uint32_t>( static_cast<uint32_t>( gy ), edgeDim - 1u );
		const uint32_t z0 = std::min<uint32_t>( static_cast<uint32_t>( bz ), edgeDim - 1u );
		const uint32_t x1 = std::min<uint32_t>( x0 + 1u, edgeDim - 1u );
		const uint32_t y1 = std::min<uint32_t>( y0 + 1u, edgeDim - 1u );
		const uint32_t z1 = std::min<uint32_t>( z0 + 1u, edgeDim - 1u );

		const float fx = rx - static_cast<float>( x0 );
		const float fy = gy - static_cast<float>( y0 );
		const float fz = bz - static_cast<float>( z0 );

		const simd_float3 c00 = at( x0, y0, z0 ) * ( 1.0f - fx ) + at( x1, y0, z0 ) * fx;
		const simd_float3 c10 = at( x0, y1, z0 ) * ( 1.0f - fx ) + at( x1, y1, z0 ) * fx;
		const simd_float3 c01 = at( x0, y0, z1 ) * ( 1.0f - fx ) + at( x1, y0, z1 ) * fx;
		const simd_float3 c11 = at( x0, y1, z1 ) * ( 1.0f - fx ) + at( x1, y1, z1 ) * fx;
		const simd_float3 c0 = c00 * ( 1.0f - fy ) + c10 * fy;
		const simd_float3 c1 = c01 * ( 1.0f - fy ) + c11 * fy;
		return c0 * ( 1.0f - fz ) + c1 * fz;
	}
};

// ============================================================================
// 8. Art-Net 4 & ANSI E1.31 sACN DMX512 Stage Lighting ABI
// ============================================================================

enum class DmxProtocolKind : uint8_t {
	ArtNet4 = 0u,
	SacnE131 = 1u,
};

enum class DmxPacketStatus : uint8_t {
	Ok = 0u,
	BufferTooSmall = 1u,
	InvalidMagic = 2u,
	InvalidOpCodeOrVector = 3u,
	UnsupportedVersion = 4u,
	InvalidUniverse = 5u,
	InvalidLength = 6u,
	InvalidPriority = 7u,
	InvalidStartCode = 8u,
	TruncatedPacket = 9u,
	UniverseLimitExceeded = 10u,
};

struct DmxUniverseFrame {
	DmxProtocolKind protocol = DmxProtocolKind::ArtNet4;
	uint16_t universe = 1u;
	uint16_t slotCount = static_cast<uint16_t>( kDmx512SlotCount );
	uint8_t sequence = 0u;
	uint8_t physicalPort = 0u;
	uint8_t priority = 100u;
	uint8_t options = 0u;
	uint8_t startCode = 0u;
	uint16_t syncAddress = 0u;
	std::array<uint8_t, 16> cid{};
	std::array<char, 64> sourceName{};
	std::array<uint8_t, kDmx512SlotCount> slots{};

	void setSourceName( std::string_view name ) noexcept {
		sourceName.fill( '\0' );
		const size_t n = std::min<size_t>( name.size(), sourceName.size() - 1u );
		if ( n > 0u ) {
			std::memcpy( sourceName.data(), name.data(), n );
		}
	}

	[[nodiscard]] std::string_view sourceNameView() const noexcept {
		size_t n = 0u;
		while ( n < sourceName.size() && sourceName[n] != '\0' ) {
			++n;
		}
		return std::string_view( sourceName.data(), n );
	}

	[[nodiscard]] uint8_t channel1Based( uint16_t ch1 ) const noexcept {
		if ( ch1 == 0u || ch1 > slotCount || ch1 > kDmx512SlotCount ) {
			return 0u;
		}
		return slots[ch1 - 1u];
	}

	void setChannel1Based( uint16_t ch1, uint8_t val ) noexcept {
		if ( ch1 >= 1u && ch1 <= kDmx512SlotCount ) {
			slots[ch1 - 1u] = val;
		}
	}
};
static_assert( std::is_trivially_copyable_v<DmxUniverseFrame>,
			   "DmxUniverseFrame must be trivially copyable" );

enum class DmxFixturePersonality : uint8_t {
	DimmerOnly1Ch = 0u,		 // [0]=Dimmer
	DimmerCct2Ch = 1u,		 // [0]=Dimmer, [1]=CCT
	DimmerRgb4Ch = 2u,		 // [0]=Dimmer, [1]=R, [2]=G, [3]=B
	DimmerCctRgb5Ch = 3u,	 // [0]=Dimmer, [1]=CCT, [2]=R, [3]=G, [4]=B
	CinemaMovingHead8Ch = 4u // [0]=DimHi, [1]=DimLo, [2]=CCT, [3]=R, [4]=G, [5]=B, [6]=Cone, [7]=Strobe
};

[[nodiscard]] constexpr uint16_t dmxFixtureFootprintChannels( DmxFixturePersonality p ) noexcept {
	switch ( p ) {
		case DmxFixturePersonality::DimmerOnly1Ch:
			return 1u;
		case DmxFixturePersonality::DimmerCct2Ch:
			return 2u;
		case DmxFixturePersonality::DimmerRgb4Ch:
			return 4u;
		case DmxFixturePersonality::DimmerCctRgb5Ch:
			return 5u;
		case DmxFixturePersonality::CinemaMovingHead8Ch:
			return 8u;
	}
	return 1u;
}

// Maps a LightingTrackAndAutomation rigId (or StageCraft LedGafferCard slot) to a DMX512 address.
struct DmxFixturePatch {
	uint32_t rigId = 0u;
	uint16_t universe = 1u;
	uint16_t startChannel1Based = 1u; // 1..512
	DmxFixturePersonality personality = DmxFixturePersonality::DimmerCctRgb5Ch;
	float minCctKelvin = 2000.0f;
	float maxCctKelvin = 10000.0f;
	float minSpotConeDeg = 10.0f;
	float maxSpotConeDeg = 70.0f;
	float maxStrobeHz = 25.0f;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		const uint32_t footprint = dmxFixtureFootprintChannels( personality );
		return startChannel1Based >= 1u &&
			   ( static_cast<uint32_t>( startChannel1Based ) + footprint - 1u ) <= kDmx512SlotCount &&
			   minCctKelvin > 100.0f && maxCctKelvin > minCctKelvin && maxSpotConeDeg > minSpotConeDeg &&
			   maxStrobeHz >= 0.0f;
	}
};
static_assert( std::is_trivially_copyable_v<DmxFixturePatch>,
			   "DmxFixturePatch must be trivially copyable" );

// ============================================================================
// 9. Zero-Copy Frame-Exchange Descriptor (IOSurfaceID / Syphon + Timecode)
// ============================================================================

enum class LiveVideoPixelFormat : uint8_t {
	Unknown = 0u,
	BGRA8Unorm = 1u,
	RGBA8Unorm = 2u,
	RGBA16Float = 3u,
	RGB10A2Unorm = 4u,
	YUV422_2vuy = 5u,
	NV12_420v = 6u,
};

enum class LiveVideoTransferKind : uint8_t {
	Linear = 0u,
	Srgb = 1u,
	PqSt2084 = 2u,
	HlgBt2100 = 3u,
	AcesCct = 4u,
};

[[nodiscard]] constexpr uint32_t liveVideoBytesPerPixel( LiveVideoPixelFormat fmt ) noexcept {
	switch ( fmt ) {
		case LiveVideoPixelFormat::BGRA8Unorm:
		case LiveVideoPixelFormat::RGBA8Unorm:
		case LiveVideoPixelFormat::RGB10A2Unorm:
			return 4u;
		case LiveVideoPixelFormat::RGBA16Float:
			return 8u;
		case LiveVideoPixelFormat::YUV422_2vuy:
			return 2u;
		case LiveVideoPixelFormat::NV12_420v:
			return 1u; // Luma plane stride basis
		case LiveVideoPixelFormat::Unknown:
			return 0u;
	}
	return 0u;
}

struct LiveVideoFrameDescriptor {
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t bytesPerRow = 0u;
	uint32_t planeCount = 1u;
	uint32_t planeIndex = 0u;
	LiveVideoPixelFormat pixelFormat = LiveVideoPixelFormat::BGRA8Unorm;
	LiveVideoTransferKind transfer = LiveVideoTransferKind::Linear;
	engine::color::ColorSpaceId colorSpace = engine::color::kColorSpaceRec709_sRgb;
	uint32_t ioSurfaceId = 0u;		// Cross-process Mach IOSurfaceID (0 = local/unshared)
	uint64_t syphonServerHash = 0u; // Syphon server identifier hash
	uint64_t frameSequenceId = 0u;
	SmpteTimecode timecode{};
	bool isTopLeftOrigin = true;

	[[nodiscard]] bool isValidForConfig( const LiveLinkAndVirtualProductionConfig& cfg ) const noexcept {
		const uint32_t bpp = liveVideoBytesPerPixel( pixelFormat );
		if ( bpp == 0u || width == 0u || height == 0u || width > cfg.videoExchangeMaxWidth ||
			 height > cfg.videoExchangeMaxHeight ) {
			return false;
		}
		const uint64_t minStride = static_cast<uint64_t>( width ) * static_cast<uint64_t>( bpp );
		if ( static_cast<uint64_t>( bytesPerRow ) < minStride ) {
			return false;
		}
		if ( planeCount == 0u || planeIndex >= planeCount || !timecode.isValid() ) {
			return false;
		}
		return true;
	}
};
static_assert( std::is_trivially_copyable_v<LiveVideoFrameDescriptor>,
			   "LiveVideoFrameDescriptor must be trivially copyable" );

#ifdef __OBJC__
// Optional zero-copy Metal texture descriptor helper compatible with IOSurface & Syphon import
// (header-only Foundation/Metal bridge; requires zero extra framework links beyond Metal).
[[nodiscard]] inline MTLPixelFormat toMetalPixelFormat( LiveVideoPixelFormat fmt ) noexcept {
	switch ( fmt ) {
		case LiveVideoPixelFormat::BGRA8Unorm:
			return MTLPixelFormatBGRA8Unorm;
		case LiveVideoPixelFormat::RGBA8Unorm:
			return MTLPixelFormatRGBA8Unorm;
		case LiveVideoPixelFormat::RGBA16Float:
			return MTLPixelFormatRGBA16Float;
		case LiveVideoPixelFormat::RGB10A2Unorm:
			return MTLPixelFormatRGB10A2Unorm;
		case LiveVideoPixelFormat::YUV422_2vuy:
			return MTLPixelFormatGBGR422;
		case LiveVideoPixelFormat::NV12_420v:
			return MTLPixelFormatR8Unorm;
		case LiveVideoPixelFormat::Unknown:
			return MTLPixelFormatInvalid;
	}
	return MTLPixelFormatInvalid;
}

[[nodiscard]] inline MTLTextureDescriptor*
makeZeroCopyMetalTextureDescriptor( const LiveVideoFrameDescriptor& desc ) {
	const MTLPixelFormat mtlFmt = toMetalPixelFormat( desc.pixelFormat );
	if ( mtlFmt == MTLPixelFormatInvalid || desc.width == 0u || desc.height == 0u ) {
		return nil;
	}
	MTLTextureDescriptor* td =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mtlFmt
														   width:desc.width
														  height:desc.height
													   mipmapped:NO];
	td.storageMode = MTLStorageModeShared;
	td.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
	return td;
}
#endif

} // namespace engine::cinematics::vp

#endif // ORRA_ENGINE_CINEMATICS_VIRTUAL_PRODUCTION_LIVE_LINK_AND_VP_H
