#pragma once
#ifndef ORRA_ENGINE_NETWORK_SOCKET_TRANSPORT_AND_HANDSHAKE_HPP
#define ORRA_ENGINE_NETWORK_SOCKET_TRANSPORT_AND_HANDSHAKE_HPP

// ============================================================================
// OrraMetal Engine — Socket Transport, X25519 ECDH, HKDF-SHA256 & Noise Handshake
//
// Pure C++20 (-std=c++20 -Wall -Wextra -Werror), zero third-party crypto or
// networking dependencies, zero locks on hot paths, zero steady-state heap
// allocations, zero arbitrary hardcoded ceilings (100% mirrored JSON config):
//   1. Constant-Time Curve25519 / X25519 ECDH (RFC 7748) in radix-2^51 5-limb
//      arithmetic with RFC 7748 scalar clamping & low-order zero rejection.
//   2. RFC 2104 HMAC-SHA256 & RFC 5869 HKDF-SHA256 reusing OrraMetal Frontier's
//      FIPS 180-4 SHA-256 primitive (`engine::network::frontier::crypto_rs`).
//   3. Noise_XX_25519_ChaChaPoly_SHA256 & Noise_IK_25519_ChaChaPoly_SHA256
//      authenticated key-exchange state machine reusing OrraMetal Frontier's
//      RFC 8439 ChaCha20-Poly1305 AEAD (`engine::network::frontier::crypto`).
//   4. Stateless HMAC-SHA256 Anti-Amplification Cookie Authority (<= 0.64x
//      response ratio, dual-secret rotation, IP+port+session binding).
//   5. Non-Blocking POSIX BSD UDP Socket (IPv4 & IPv6) + kqueue Event Reactor,
//      zero-alloc pre-allocated packet rings, MTU fragmentation/reassembly,
//      token-bucket pacing, zero-downtime live epoch Rekey, and automatic
//      integration hook into `engine::network::frontier::AuthenticatedTransport`.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.h"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/event.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

namespace engine::network {

// ============================================================================
// Wire Protocol Constants & Typed Error Taxonomy
// ============================================================================

inline constexpr uint16_t kSocketWireMagic = 0x4F53u; // 'OS'
inline constexpr uint8_t kSocketWireVersion = 1u;
inline constexpr size_t kX25519KeyBytes = 32u;
inline constexpr size_t kHashBytes = 32u;
inline constexpr size_t kCookieMacBytes = 32u;
inline constexpr size_t kCookieWireBytes = 8u + kCookieMacBytes; // 40 bytes
inline constexpr size_t kCommonHeaderBytes = 16u;
inline constexpr size_t kTransportHeaderBytes = 28u;
inline constexpr size_t kTransportAeadTagBytes = engine::network::frontier::kPoly1305TagBytes;
inline constexpr size_t kTransportOverheadBytes = kTransportHeaderBytes + kTransportAeadTagBytes; // 44 bytes
inline constexpr size_t kFragmentSubHeaderBytes = 12u;
inline constexpr size_t kNoiseProtocolNameBytes = 32u;

inline constexpr uint8_t kWireFlagHasCookie = 1u << 0u;
inline constexpr uint8_t kWireFlagNoiseIK = 1u << 1u;
inline constexpr uint8_t kWireFlagFragmented = 1u << 2u;
inline constexpr uint8_t kWireFlagFrontierPayload = 1u << 3u;
inline constexpr uint8_t kWireFlagRekeyTrigger = 1u << 4u;
inline constexpr uint8_t kWireFlagRekeyAck = 1u << 5u;
inline constexpr uint8_t kWireFlagRollbackPayload = 1u << 6u;

enum class WireMsgType : uint8_t {
	HandshakeInit = 1,
	CookieChallenge = 2,
	HandshakeResp = 3,
	HandshakeFinish = 4,
	TransportData = 5,
	Keepalive = 6,
	CloseNotify = 7,
};

enum class NetSocketError : uint8_t {
	None = 0,
	NotInitialized = 1,
	AlreadyOpen = 2,
	InvalidArgument = 3,
	InvalidAddress = 4,
	InvalidState = 5,
	SocketCreateFailed = 6,
	SocketOptionFailed = 7,
	SocketBindFailed = 8,
	SocketSendFailed = 9,
	SocketRecvFailed = 10,
	KqueueCreateFailed = 11,
	KqueueControlFailed = 12,
	KqueuePollFailed = 13,
	WouldBlock = 14,
	BufferTooSmall = 15,
	BufferUnderflow = 16,
	MessageTooLarge = 17,
	QueueFull = 18,
	InvalidHeader = 19,
	InvalidCookie = 20,
	LowOrderPublicKey = 21,
	AuthTagMismatch = 22,
	NonceExhausted = 23,
	ReplayDuplicate = 24,
	ReplayOutsideWindow = 25,
	InvalidEpoch = 26,
	HandshakeTimeout = 27,
	FragmentInvalid = 28,
	ReassemblyFull = 29,
	FrontierInitFailed = 30,
};

[[nodiscard]] constexpr std::string_view netSocketErrorName( NetSocketError err ) noexcept {
	switch ( err ) {
		case NetSocketError::None:
			return "None";
		case NetSocketError::NotInitialized:
			return "NotInitialized";
		case NetSocketError::AlreadyOpen:
			return "AlreadyOpen";
		case NetSocketError::InvalidArgument:
			return "InvalidArgument";
		case NetSocketError::InvalidAddress:
			return "InvalidAddress";
		case NetSocketError::InvalidState:
			return "InvalidState";
		case NetSocketError::SocketCreateFailed:
			return "SocketCreateFailed";
		case NetSocketError::SocketOptionFailed:
			return "SocketOptionFailed";
		case NetSocketError::SocketBindFailed:
			return "SocketBindFailed";
		case NetSocketError::SocketSendFailed:
			return "SocketSendFailed";
		case NetSocketError::SocketRecvFailed:
			return "SocketRecvFailed";
		case NetSocketError::KqueueCreateFailed:
			return "KqueueCreateFailed";
		case NetSocketError::KqueueControlFailed:
			return "KqueueControlFailed";
		case NetSocketError::KqueuePollFailed:
			return "KqueuePollFailed";
		case NetSocketError::WouldBlock:
			return "WouldBlock";
		case NetSocketError::BufferTooSmall:
			return "BufferTooSmall";
		case NetSocketError::BufferUnderflow:
			return "BufferUnderflow";
		case NetSocketError::MessageTooLarge:
			return "MessageTooLarge";
		case NetSocketError::QueueFull:
			return "QueueFull";
		case NetSocketError::InvalidHeader:
			return "InvalidHeader";
		case NetSocketError::InvalidCookie:
			return "InvalidCookie";
		case NetSocketError::LowOrderPublicKey:
			return "LowOrderPublicKey";
		case NetSocketError::AuthTagMismatch:
			return "AuthTagMismatch";
		case NetSocketError::NonceExhausted:
			return "NonceExhausted";
		case NetSocketError::ReplayDuplicate:
			return "ReplayDuplicate";
		case NetSocketError::ReplayOutsideWindow:
			return "ReplayOutsideWindow";
		case NetSocketError::InvalidEpoch:
			return "InvalidEpoch";
		case NetSocketError::HandshakeTimeout:
			return "HandshakeTimeout";
		case NetSocketError::FragmentInvalid:
			return "FragmentInvalid";
		case NetSocketError::ReassemblyFull:
			return "ReassemblyFull";
		case NetSocketError::FrontierInitFailed:
			return "FrontierInitFailed";
	}
	return "Unknown";
}

template <class T> using NetSocketResult = engine::fx::Result<T, NetSocketError>;

template <class T> [[nodiscard]] inline NetSocketResult<T> sockOk( T value ) {
	return NetSocketResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline NetSocketResult<T> sockErr( NetSocketError err ) {
	return NetSocketResult<T>::failure( err );
}

[[nodiscard]] inline NetSocketResult<engine::fx::Unit> sockOkUnit() noexcept {
	return NetSocketResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

[[nodiscard]] inline NetSocketResult<engine::fx::Unit> sockErrUnit( NetSocketError err ) noexcept {
	return NetSocketResult<engine::fx::Unit>::failure( err );
}

// ============================================================================
// Strict Mirrored JSON Config Schema ("Network/SocketTransportAndHandshake")
// ============================================================================

struct SocketTransportAndHandshakeConfig {
	struct SocketConfig {
		uint32_t sendBufferBytes = 262144u;
		uint32_t recvBufferBytes = 262144u;
		uint32_t maxDatagramBytes = 1400u;
		uint32_t mtuPayloadBytes = 1200u;
		uint32_t txRingCapacity = 512u;
		uint32_t rxRingCapacity = 512u;
		uint32_t kqueueMaxEvents = 64u;
		uint32_t defaultPollTimeoutMs = 1u;
		bool enableReuseAddr = true;
		bool ipv6Only = false;
		uint32_t maxBatchRecvPerPoll = 64u;
		uint32_t maxBatchSendPerPoll = 64u;
	} socket{};

	struct FragmentationConfig {
		uint32_t maxMessageBytes = 65536u;
		uint32_t maxFragmentsPerMessage = 64u;
		uint32_t reassemblySlotCount = 32u;
		double reassemblyTimeoutMs = 2000.0;
	} fragmentation{};

	struct PacingConfig {
		double bytesPerSecond = 4194304.0;
		double maxBurstBytes = 65536.0;
		bool enabled = true;
	} pacing{};

	struct HandshakeConfig {
		bool requireCookieChallenge = true;
		double cookieLifetimeMs = 30000.0;
		double cookieSecretRotationMs = 60000.0;
		double handshakeTimeoutMs = 5000.0;
		double retransmitIntervalMs = 250.0;
		uint32_t maxHandshakeRetries = 8u;
		uint32_t maxPendingHandshakes = 128u;
		uint32_t maxHandshakePayloadBytes = 256u;
	} handshake{};

	struct SessionConfig {
		uint64_t rekeyAfterPackets = 1000000ull;
		double rekeyAfterMs = 120000.0;
		double previousEpochGraceMs = 5000.0;
		uint32_t antiReplayWindowBits = 64u;
		double idleTimeoutMs = 30000.0;
		double keepaliveIntervalMs = 5000.0;
		uint32_t maxSessions = 64u;
	} session{};

	[[nodiscard]] static engine::core::ConfigResult<SocketTransportAndHandshakeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SocketTransportAndHandshakeConfig c{};

		r.requireObject( "socket", [&]( engine::core::ConfigReader& s ) {
			c.socket.sendBufferBytes = s.requireUintAtLeast( "send_buffer_bytes", 4096u );
			c.socket.recvBufferBytes = s.requireUintAtLeast( "recv_buffer_bytes", 4096u );
			c.socket.maxDatagramBytes = s.requireUint( "max_datagram_bytes", 256u, 65507u );
			c.socket.mtuPayloadBytes = s.requireUint( "mtu_payload_bytes", 128u, 65507u );
			c.socket.txRingCapacity = s.requireUintAtLeast( "tx_ring_capacity", 4u );
			c.socket.rxRingCapacity = s.requireUintAtLeast( "rx_ring_capacity", 4u );
			c.socket.kqueueMaxEvents = s.requireUintAtLeast( "kqueue_max_events", 1u );
			c.socket.defaultPollTimeoutMs = s.requireUint( "default_poll_timeout_ms", 0u, 60000u );
			c.socket.enableReuseAddr = s.requireBool( "enable_reuse_addr" );
			c.socket.ipv6Only = s.requireBool( "ipv6_only" );
			c.socket.maxBatchRecvPerPoll = s.requireUintAtLeast( "max_batch_recv_per_poll", 1u );
			c.socket.maxBatchSendPerPoll = s.requireUintAtLeast( "max_batch_send_per_poll", 1u );
			if ( s.ok() && c.socket.mtuPayloadBytes > c.socket.maxDatagramBytes ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "mtu_payload_bytes",
						"mtu_payload_bytes must be <= max_datagram_bytes" );
			}
		} );

		r.requireObject( "fragmentation", [&]( engine::core::ConfigReader& f ) {
			c.fragmentation.maxMessageBytes = f.requireUintAtLeast( "max_message_bytes", 128u );
			c.fragmentation.maxFragmentsPerMessage = f.requireUint( "max_fragments_per_message", 1u, 255u );
			c.fragmentation.reassemblySlotCount = f.requireUintAtLeast( "reassembly_slot_count", 1u );
			c.fragmentation.reassemblyTimeoutMs = f.requireDoubleAtLeast( "reassembly_timeout_ms", 1.0 );
		} );

		r.requireObject( "pacing", [&]( engine::core::ConfigReader& p ) {
			c.pacing.bytesPerSecond = p.requireDoubleAtLeast( "bytes_per_second", 1024.0 );
			c.pacing.maxBurstBytes = p.requireDoubleAtLeast( "max_burst_bytes", 256.0 );
			c.pacing.enabled = p.requireBool( "enabled" );
		} );

		r.requireObject( "handshake", [&]( engine::core::ConfigReader& h ) {
			c.handshake.requireCookieChallenge = h.requireBool( "require_cookie_challenge" );
			c.handshake.cookieLifetimeMs = h.requireDoubleAtLeast( "cookie_lifetime_ms", 100.0 );
			c.handshake.cookieSecretRotationMs = h.requireDoubleAtLeast( "cookie_secret_rotation_ms", 100.0 );
			c.handshake.handshakeTimeoutMs = h.requireDoubleAtLeast( "handshake_timeout_ms", 50.0 );
			c.handshake.retransmitIntervalMs = h.requireDoubleAtLeast( "retransmit_interval_ms", 1.0 );
			c.handshake.maxHandshakeRetries = h.requireUintAtLeast( "max_handshake_retries", 1u );
			c.handshake.maxPendingHandshakes = h.requireUintAtLeast( "max_pending_handshakes", 1u );
			c.handshake.maxHandshakePayloadBytes = h.requireUint( "max_handshake_payload_bytes", 0u, 1024u );
			if ( h.ok() && c.handshake.cookieSecretRotationMs < c.handshake.cookieLifetimeMs ) {
				h.fail( engine::core::ConfigErrorCode::RangeViolation, "cookie_secret_rotation_ms",
						"cookie_secret_rotation_ms must be >= cookie_lifetime_ms" );
			}
			if ( h.ok() && c.handshake.retransmitIntervalMs > c.handshake.handshakeTimeoutMs ) {
				h.fail( engine::core::ConfigErrorCode::RangeViolation, "retransmit_interval_ms",
						"retransmit_interval_ms must be <= handshake_timeout_ms" );
			}
		} );

		r.requireObject( "session", [&]( engine::core::ConfigReader& ses ) {
			const int64_t rekeyPkts = ses.requireInt64AtLeast( "rekey_after_packets", 1 );
			c.session.rekeyAfterPackets = static_cast<uint64_t>( rekeyPkts );
			c.session.rekeyAfterMs = ses.requireDoubleAtLeast( "rekey_after_ms", 10.0 );
			c.session.previousEpochGraceMs = ses.requireDoubleAtLeast( "previous_epoch_grace_ms", 10.0 );
			c.session.antiReplayWindowBits = ses.requireUint( "anti_replay_window_bits", 1u, 64u );
			c.session.idleTimeoutMs = ses.requireDoubleAtLeast( "idle_timeout_ms", 100.0 );
			c.session.keepaliveIntervalMs = ses.requireDoubleAtLeast( "keepalive_interval_ms", 10.0 );
			c.session.maxSessions = ses.requireUintAtLeast( "max_sessions", 1u );
			if ( ses.ok() && c.session.keepaliveIntervalMs > c.session.idleTimeoutMs ) {
				ses.fail( engine::core::ConfigErrorCode::RangeViolation, "keepalive_interval_ms",
						  "keepalive_interval_ms must be <= idle_timeout_ms" );
			}
		} );

		if ( r.ok() ) {
			// Ensure maximum handshake message fits inside max_datagram_bytes.
			const size_t minHandshakeDatagram =
				kCommonHeaderBytes + kCookieWireBytes + 96u + size_t( c.handshake.maxHandshakePayloadBytes );
			if ( minHandshakeDatagram > size_t( c.socket.maxDatagramBytes ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "handshake.max_handshake_payload_bytes",
						"max_handshake_payload_bytes exceeds socket.max_datagram_bytes overhead budget" );
			}
		}

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SocketTransportAndHandshakeConfig>( std::move( st ).error() );
		return engine::core::configOk<SocketTransportAndHandshakeConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SocketTransportAndHandshakeConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SocketTransportAndHandshakeConfig>( "Network/SocketTransportAndHandshake" );
	}
};

// ============================================================================
// 1. Cryptographic Primitives: Constant-Time X25519 (RFC 7748) & HKDF-SHA256
//    (RFC 5869), seamlessly reusing Frontier SHA-256 & ChaCha20-Poly1305 AEAD
// ============================================================================

namespace crypto {

inline void secureZero( void* ptr, size_t len ) noexcept {
	if ( !ptr || len == 0u )
		return;
	volatile uint8_t* p = static_cast<volatile uint8_t*>( ptr );
	for ( size_t i = 0u; i < len; ++i )
		p[i] = 0u;
	std::atomic_signal_fence( std::memory_order_seq_cst );
}

[[nodiscard]] inline bool constantTimeEqual( const uint8_t* a, const uint8_t* b, size_t len ) noexcept {
	volatile uint8_t diff = 0u;
	for ( size_t i = 0u; i < len; ++i )
		diff = static_cast<uint8_t>( diff | static_cast<uint8_t>( a[i] ^ b[i] ) );
	std::atomic_signal_fence( std::memory_order_seq_cst );
	return diff == 0u;
}

[[nodiscard]] inline bool constantTimeIsAllZero( const uint8_t* data, size_t len ) noexcept {
	volatile uint8_t acc = 0u;
	for ( size_t i = 0u; i < len; ++i )
		acc = static_cast<uint8_t>( acc | data[i] );
	std::atomic_signal_fence( std::memory_order_seq_cst );
	return acc == 0u;
}

inline void fillRandomBytes( std::span<uint8_t> out ) noexcept {
	if ( out.empty() )
		return;
#if defined( __APPLE__ ) || defined( __FreeBSD__ ) || defined( __OpenBSD__ ) || defined( __NetBSD__ )
	::arc4random_buf( out.data(), out.size() );
#else
	// Fallback deterministic POSIX /dev/urandom read for non-BSD POSIX hosts.
	const int fd = ::open( "/dev/urandom", O_RDONLY );
	if ( fd >= 0 ) {
		size_t filled = 0u;
		while ( filled < out.size() ) {
			const ssize_t n = ::read( fd, out.data() + filled, out.size() - filled );
			if ( n <= 0 ) {
				if ( n < 0 && errno == EINTR )
					continue;
				break;
			}
			filled += static_cast<size_t>( n );
		}
		::close( fd );
	}
#endif
}

[[nodiscard]] inline uint32_t randomNonZeroU32() noexcept {
	uint32_t v = 0u;
	uint8_t buf[4]{};
	do {
		fillRandomBytes( buf );
		v = engine::network::frontier::crypto::loadLe32( buf );
	} while ( v == 0u );
	return v;
}

// ----------------------------------------------------------------------------
// Constant-Time GF(2^255 - 19) Arithmetic (Radix-2^51, 5 Limbs, __uint128_t)
// Zero secret-dependent branches and zero secret-dependent memory accesses.
// ----------------------------------------------------------------------------

namespace detail {

using Fe25519 = std::array<uint64_t, 5>;
inline constexpr uint64_t kMask51 = ( 1ull << 51u ) - 1ull;

inline void feFromBytes( Fe25519& out, const uint8_t in[kX25519KeyBytes] ) noexcept {
	using engine::network::frontier::crypto::loadLe64;
	// RFC 7748 §5 decodeUCoordinate: bit 255 is masked off via `& kMask51` on limb 4.
	out[0] = loadLe64( in + 0u ) & kMask51;
	out[1] = ( loadLe64( in + 6u ) >> 3u ) & kMask51;
	out[2] = ( loadLe64( in + 12u ) >> 6u ) & kMask51;
	out[3] = ( loadLe64( in + 19u ) >> 1u ) & kMask51;
	out[4] = ( loadLe64( in + 24u ) >> 12u ) & kMask51;
}

inline void feAdd( Fe25519& out, const Fe25519& a, const Fe25519& b ) noexcept {
	out[0] = a[0] + b[0];
	out[1] = a[1] + b[1];
	out[2] = a[2] + b[2];
	out[3] = a[3] + b[3];
	out[4] = a[4] + b[4];
}

inline void feSub( Fe25519& out, const Fe25519& a, const Fe25519& b ) noexcept {
	// Add 4*p = 4*(2^255 - 19) so every limb stays strictly non-negative and < 2^54.
	constexpr uint64_t k4P0 = ( 4ull << 51u ) - 76ull;
	constexpr uint64_t k4Pi = ( 4ull << 51u ) - 4ull;
	out[0] = ( a[0] + k4P0 ) - b[0];
	out[1] = ( a[1] + k4Pi ) - b[1];
	out[2] = ( a[2] + k4Pi ) - b[2];
	out[3] = ( a[3] + k4Pi ) - b[3];
	out[4] = ( a[4] + k4Pi ) - b[4];
}

inline void feCarry128( Fe25519& out, __uint128_t t0, __uint128_t t1, __uint128_t t2, __uint128_t t3,
						__uint128_t t4 ) noexcept {
	uint64_t r0 = static_cast<uint64_t>( t0 ) & kMask51;
	__uint128_t c = t0 >> 51u;
	t1 += c;

	uint64_t r1 = static_cast<uint64_t>( t1 ) & kMask51;
	c = t1 >> 51u;
	t2 += c;

	uint64_t r2 = static_cast<uint64_t>( t2 ) & kMask51;
	c = t2 >> 51u;
	t3 += c;

	uint64_t r3 = static_cast<uint64_t>( t3 ) & kMask51;
	c = t3 >> 51u;
	t4 += c;

	uint64_t r4 = static_cast<uint64_t>( t4 ) & kMask51;
	c = t4 >> 51u;

	const __uint128_t r0Wrap = static_cast<__uint128_t>( r0 ) + c * 19u;
	r0 = static_cast<uint64_t>( r0Wrap ) & kMask51;
	uint64_t c64 = static_cast<uint64_t>( r0Wrap >> 51u );
	r1 += c64;
	c64 = r1 >> 51u;
	r1 &= kMask51;
	r2 += c64;

	out[0] = r0;
	out[1] = r1;
	out[2] = r2;
	out[3] = r3;
	out[4] = r4;
}

inline void feMul( Fe25519& out, const Fe25519& a, const Fe25519& b ) noexcept {
	const uint64_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4];
	const uint64_t b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3], b4 = b[4];
	const uint64_t b1_19 = b1 * 19ull;
	const uint64_t b2_19 = b2 * 19ull;
	const uint64_t b3_19 = b3 * 19ull;
	const uint64_t b4_19 = b4 * 19ull;

	const __uint128_t t0 = static_cast<__uint128_t>( a0 ) * b0 + static_cast<__uint128_t>( a1 ) * b4_19 +
						   static_cast<__uint128_t>( a2 ) * b3_19 + static_cast<__uint128_t>( a3 ) * b2_19 +
						   static_cast<__uint128_t>( a4 ) * b1_19;
	const __uint128_t t1 = static_cast<__uint128_t>( a0 ) * b1 + static_cast<__uint128_t>( a1 ) * b0 +
						   static_cast<__uint128_t>( a2 ) * b4_19 + static_cast<__uint128_t>( a3 ) * b3_19 +
						   static_cast<__uint128_t>( a4 ) * b2_19;
	const __uint128_t t2 = static_cast<__uint128_t>( a0 ) * b2 + static_cast<__uint128_t>( a1 ) * b1 +
						   static_cast<__uint128_t>( a2 ) * b0 + static_cast<__uint128_t>( a3 ) * b4_19 +
						   static_cast<__uint128_t>( a4 ) * b3_19;
	const __uint128_t t3 = static_cast<__uint128_t>( a0 ) * b3 + static_cast<__uint128_t>( a1 ) * b2 +
						   static_cast<__uint128_t>( a2 ) * b1 + static_cast<__uint128_t>( a3 ) * b0 +
						   static_cast<__uint128_t>( a4 ) * b4_19;
	const __uint128_t t4 = static_cast<__uint128_t>( a0 ) * b4 + static_cast<__uint128_t>( a1 ) * b3 +
						   static_cast<__uint128_t>( a2 ) * b2 + static_cast<__uint128_t>( a3 ) * b1 +
						   static_cast<__uint128_t>( a4 ) * b0;

	feCarry128( out, t0, t1, t2, t3, t4 );
}

inline void feSq( Fe25519& out, const Fe25519& a ) noexcept {
	const uint64_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4];
	const uint64_t a0_2 = a0 * 2ull;
	const uint64_t a1_2 = a1 * 2ull;
	const uint64_t a1_38 = a1 * 38ull;
	const uint64_t a2_38 = a2 * 38ull;
	const uint64_t a3_19 = a3 * 19ull;
	const uint64_t a3_38 = a3 * 38ull;
	const uint64_t a4_19 = a4 * 19ull;

	const __uint128_t t0 = static_cast<__uint128_t>( a0 ) * a0 + static_cast<__uint128_t>( a1_38 ) * a4 +
						   static_cast<__uint128_t>( a2_38 ) * a3;
	const __uint128_t t1 = static_cast<__uint128_t>( a0_2 ) * a1 + static_cast<__uint128_t>( a2_38 ) * a4 +
						   static_cast<__uint128_t>( a3_19 ) * a3;
	const __uint128_t t2 = static_cast<__uint128_t>( a0_2 ) * a2 + static_cast<__uint128_t>( a1 ) * a1 +
						   static_cast<__uint128_t>( a3_38 ) * a4;
	const __uint128_t t3 = static_cast<__uint128_t>( a0_2 ) * a3 + static_cast<__uint128_t>( a1_2 ) * a2 +
						   static_cast<__uint128_t>( a4_19 ) * a4;
	const __uint128_t t4 = static_cast<__uint128_t>( a0_2 ) * a4 + static_cast<__uint128_t>( a1_2 ) * a3 +
						   static_cast<__uint128_t>( a2 ) * a2;

	feCarry128( out, t0, t1, t2, t3, t4 );
}

inline void feSqN( Fe25519& out, const Fe25519& a, uint32_t count ) noexcept {
	feSq( out, a );
	for ( uint32_t i = 1u; i < count; ++i )
		feSq( out, out );
}

inline void feMul121665( Fe25519& out, const Fe25519& a ) noexcept {
	constexpr uint64_t kA24 = 121665ull; // (486662 - 2) / 4 per RFC 7748 §5
	feCarry128( out, static_cast<__uint128_t>( a[0] ) * kA24, static_cast<__uint128_t>( a[1] ) * kA24,
				static_cast<__uint128_t>( a[2] ) * kA24, static_cast<__uint128_t>( a[3] ) * kA24,
				static_cast<__uint128_t>( a[4] ) * kA24 );
}

inline void feCswap( Fe25519& a, Fe25519& b, uint64_t swap ) noexcept {
	const uint64_t mask = 0ull - ( swap & 1ull );
	for ( size_t i = 0u; i < 5u; ++i ) {
		const uint64_t t = mask & ( a[i] ^ b[i] );
		a[i] ^= t;
		b[i] ^= t;
	}
}

// Constant-time inversion z^(p-2) = z^(2^255 - 21) mod (2^255 - 19).
inline void feInvert( Fe25519& out, const Fe25519& z ) noexcept {
	Fe25519 t0{}, t1{}, t2{}, t3{};
	feSq( t0, z );			   // z^2
	feSq( t1, t0 );			   // z^4
	feSq( t1, t1 );			   // z^8
	feMul( t1, t1, z );		   // z^9
	feMul( t0, t0, t1 );	   // z^11
	feSq( t2, t0 );			   // z^22
	feMul( t1, t1, t2 );	   // z^(2^5 - 1)
	feSqN( t2, t1, 5u );	   // z^(2^10 - 2^5)
	feMul( t1, t2, t1 );	   // z^(2^10 - 1)
	feSqN( t2, t1, 10u );	   // z^(2^20 - 2^10)
	feMul( t2, t2, t1 );	   // z^(2^20 - 1)
	feSqN( t3, t2, 20u );	   // z^(2^40 - 2^20)
	feMul( t2, t3, t2 );	   // z^(2^40 - 1)
	feSqN( t2, t2, 10u );	   // z^(2^50 - 2^10)
	feMul( t1, t2, t1 );	   // z^(2^50 - 1)
	feSqN( t2, t1, 50u );	   // z^(2^100 - 2^50)
	feMul( t2, t2, t1 );	   // z^(2^100 - 1)
	feSqN( t3, t2, 100u );	   // z^(2^200 - 2^100)
	feMul( t2, t3, t2 );	   // z^(2^200 - 1)
	feSqN( t2, t2, 50u );	   // z^(2^250 - 2^50)
	feMul( t1, t2, t1 );	   // z^(2^250 - 1)
	feSqN( t1, t1, 5u );	   // z^(2^255 - 32)
	feMul( out, t1, t0 );	   // z^(2^255 - 21) = z^(p - 2)
}

inline void feToBytes( uint8_t out[kX25519KeyBytes], const Fe25519& in ) noexcept {
	using engine::network::frontier::crypto::storeLe64;
	uint64_t h0 = in[0], h1 = in[1], h2 = in[2], h3 = in[3], h4 = in[4];
	uint64_t c = 0ull;

	// Two full carry passes reduce h into [0, 2^255).
	for ( int pass = 0; pass < 2; ++pass ) {
		c = h0 >> 51u;
		h0 &= kMask51;
		h1 += c;
		c = h1 >> 51u;
		h1 &= kMask51;
		h2 += c;
		c = h2 >> 51u;
		h2 &= kMask51;
		h3 += c;
		c = h3 >> 51u;
		h3 &= kMask51;
		h4 += c;
		c = h4 >> 51u;
		h4 &= kMask51;
		h0 += c * 19ull;
	}

	// Constant-time conditional subtraction of p = 2^255 - 19 if h >= p.
	uint64_t q = ( h0 + 19ull ) >> 51u;
	q = ( h1 + q ) >> 51u;
	q = ( h2 + q ) >> 51u;
	q = ( h3 + q ) >> 51u;
	q = ( h4 + q ) >> 51u;

	h0 += 19ull * q;
	c = h0 >> 51u;
	h0 &= kMask51;
	h1 += c;
	c = h1 >> 51u;
	h1 &= kMask51;
	h2 += c;
	c = h2 >> 51u;
	h2 &= kMask51;
	h3 += c;
	c = h3 >> 51u;
	h3 &= kMask51;
	h4 = ( h4 + c ) & kMask51;

	const uint64_t w0 = h0 | ( h1 << 51u );
	const uint64_t w1 = ( h1 >> 13u ) | ( h2 << 38u );
	const uint64_t w2 = ( h2 >> 26u ) | ( h3 << 25u );
	const uint64_t w3 = ( h3 >> 39u ) | ( h4 << 12u );
	storeLe64( out + 0u, w0 );
	storeLe64( out + 8u, w1 );
	storeLe64( out + 16u, w2 );
	storeLe64( out + 24u, w3 );
}

} // namespace detail

struct X25519Keypair {
	std::array<uint8_t, kX25519KeyBytes> secretKey{};
	std::array<uint8_t, kX25519KeyBytes> publicKey{};

	void wipe() noexcept {
		secureZero( secretKey.data(), secretKey.size() );
		secureZero( publicKey.data(), publicKey.size() );
	}
};

inline constexpr std::array<uint8_t, kX25519KeyBytes> kX25519BasePoint = {
	9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
	0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

// Raw RFC 7748 X25519 scalar multiplication (clamps scalar internally, does NOT reject all-zero output).
[[nodiscard]] inline std::array<uint8_t, kX25519KeyBytes>
x25519Raw( std::span<const uint8_t, kX25519KeyBytes> scalar,
		   std::span<const uint8_t, kX25519KeyBytes> uCoord ) noexcept {
	using namespace detail;
	uint8_t k[kX25519KeyBytes];
	std::memcpy( k, scalar.data(), kX25519KeyBytes );
	// RFC 7748 §5 decodeScalar25519 clamping
	k[0] &= 248u;
	k[31] &= 127u;
	k[31] |= 64u;

	Fe25519 x1{};
	feFromBytes( x1, uCoord.data() );
	Fe25519 x2{ 1ull, 0ull, 0ull, 0ull, 0ull };
	Fe25519 z2{ 0ull, 0ull, 0ull, 0ull, 0ull };
	Fe25519 x3 = x1;
	Fe25519 z3{ 1ull, 0ull, 0ull, 0ull, 0ull };
	uint64_t swap = 0ull;

	Fe25519 A{}, AA{}, B{}, BB{}, E{}, C{}, D{}, DA{}, CB{}, tmp1{}, tmp2{};
	for ( int t = 254; t >= 0; --t ) {
		const uint64_t kt = static_cast<uint64_t>( ( k[static_cast<size_t>( t >> 3 )] >> ( t & 7 ) ) & 1u );
		swap ^= kt;
		feCswap( x2, x3, swap );
		feCswap( z2, z3, swap );
		swap = kt;

		feAdd( A, x2, z2 );
		feSq( AA, A );
		feSub( B, x2, z2 );
		feSq( BB, B );
		feSub( E, AA, BB );
		feAdd( C, x3, z3 );
		feSub( D, x3, z3 );
		feMul( DA, D, A );
		feMul( CB, C, B );
		feAdd( tmp1, DA, CB );
		feSq( x3, tmp1 );
		feSub( tmp2, DA, CB );
		feSq( tmp1, tmp2 );
		feMul( z3, x1, tmp1 );
		feMul( x2, AA, BB );
		feMul121665( tmp1, E );
		feAdd( tmp2, AA, tmp1 );
		feMul( z2, E, tmp2 );
	}

	feCswap( x2, x3, swap );
	feCswap( z2, z3, swap );

	Fe25519 z2Inv{}, res{};
	feInvert( z2Inv, z2 );
	feMul( res, x2, z2Inv );

	std::array<uint8_t, kX25519KeyBytes> out{};
	feToBytes( out.data(), res );

	secureZero( k, sizeof( k ) );
	secureZero( x2.data(), sizeof( x2 ) );
	secureZero( z2.data(), sizeof( z2 ) );
	secureZero( x3.data(), sizeof( x3 ) );
	secureZero( z3.data(), sizeof( z3 ) );
	return out;
}

// RFC 7748 §6.1 X25519 ECDH with mandatory constant-time all-zero low-order shared-secret rejection.
[[nodiscard]] inline bool x25519( std::span<const uint8_t, kX25519KeyBytes> scalar,
								  std::span<const uint8_t, kX25519KeyBytes> peerPublicKey,
								  std::array<uint8_t, kX25519KeyBytes>& sharedOut ) noexcept {
	sharedOut = x25519Raw( scalar, peerPublicKey );
	if ( constantTimeIsAllZero( sharedOut.data(), sharedOut.size() ) ) {
		secureZero( sharedOut.data(), sharedOut.size() );
		return false;
	}
	return true;
}

[[nodiscard]] inline std::array<uint8_t, kX25519KeyBytes>
x25519Base( std::span<const uint8_t, kX25519KeyBytes> scalar ) noexcept {
	return x25519Raw( scalar, kX25519BasePoint );
}

[[nodiscard]] inline X25519Keypair generateX25519Keypair() noexcept {
	X25519Keypair kp{};
	fillRandomBytes( kp.secretKey );
	kp.secretKey[0] &= 248u;
	kp.secretKey[31] &= 127u;
	kp.secretKey[31] |= 64u;
	kp.publicKey = x25519Base( kp.secretKey );
	return kp;
}

[[nodiscard]] inline X25519Keypair
keypairFromSecret( std::span<const uint8_t, kX25519KeyBytes> secret ) noexcept {
	X25519Keypair kp{};
	std::memcpy( kp.secretKey.data(), secret.data(), kX25519KeyBytes );
	kp.publicKey = x25519Base( kp.secretKey );
	return kp;
}

// ----------------------------------------------------------------------------
// RFC 2104 Streaming HMAC-SHA256 & RFC 5869 HKDF-SHA256
// Reuses `engine::network::frontier::crypto_rs::Sha256Hasher` & `sha256`.
// ----------------------------------------------------------------------------

class HmacSha256 {
	engine::network::frontier::crypto_rs::Sha256Hasher inner_{};
	std::array<uint8_t, engine::network::frontier::kSha256BlockBytes> oPad_{};

public:
	HmacSha256() noexcept = default;
	HmacSha256( const HmacSha256& ) = delete;
	HmacSha256& operator=( const HmacSha256& ) = delete;
	HmacSha256( HmacSha256&& ) = delete;
	HmacSha256& operator=( HmacSha256&& ) = delete;
	~HmacSha256() noexcept { secureZero( oPad_.data(), oPad_.size() ); }

	void init( std::span<const uint8_t> key ) noexcept {
		using engine::network::frontier::kSha256BlockBytes;
		using engine::network::frontier::kSha256DigestBytes;
		std::array<uint8_t, kSha256BlockBytes> kBlock{};
		if ( key.size() > kSha256BlockBytes ) {
			const auto kh = engine::network::frontier::crypto_rs::sha256( key );
			std::memcpy( kBlock.data(), kh.bytes.data(), kSha256DigestBytes );
		} else if ( !key.empty() ) {
			std::memcpy( kBlock.data(), key.data(), key.size() );
		}

		std::array<uint8_t, kSha256BlockBytes> iPad{};
		for ( size_t i = 0u; i < kSha256BlockBytes; ++i ) {
			iPad[i] = static_cast<uint8_t>( kBlock[i] ^ 0x36u );
			oPad_[i] = static_cast<uint8_t>( kBlock[i] ^ 0x5cu );
		}

		inner_.reset();
		inner_.update( iPad );
		secureZero( kBlock.data(), kBlock.size() );
		secureZero( iPad.data(), iPad.size() );
	}

	void update( std::span<const uint8_t> data ) noexcept {
		if ( !data.empty() )
			inner_.update( data );
	}

	void updateByte( uint8_t b ) noexcept { inner_.update( std::span<const uint8_t>( &b, 1u ) ); }

	[[nodiscard]] std::array<uint8_t, kHashBytes> finalize() noexcept {
		const auto innerHash = inner_.finalize();
		engine::network::frontier::crypto_rs::Sha256Hasher outer;
		outer.update( oPad_ );
		outer.update( innerHash.bytes );
		const auto digest = outer.finalize();
		secureZero( oPad_.data(), oPad_.size() );
		return digest.bytes;
	}
};

[[nodiscard]] inline std::array<uint8_t, kHashBytes> hmacSha256( std::span<const uint8_t> key,
																 std::span<const uint8_t> message ) noexcept {
	HmacSha256 ctx;
	ctx.init( key );
	ctx.update( message );
	return ctx.finalize();
}

// RFC 5869 §2.2: HKDF-Extract(salt, IKM) -> PRK (32 bytes).
[[nodiscard]] inline std::array<uint8_t, kHashBytes> hkdfExtract( std::span<const uint8_t> salt,
																  std::span<const uint8_t> ikm ) noexcept {
	static constexpr std::array<uint8_t, kHashBytes> kZeroSalt{};
	const std::span<const uint8_t> effSalt = salt.empty() ? std::span<const uint8_t>( kZeroSalt ) : salt;
	return hmacSha256( effSalt, ikm );
}

// RFC 5869 §2.3: HKDF-Expand(PRK, info, L) -> OKM (0..8160 bytes, 0 heap allocs).
[[nodiscard]] inline bool hkdfExpand( std::span<const uint8_t, kHashBytes> prk, std::span<const uint8_t> info,
									  std::span<uint8_t> okmOut ) noexcept {
	constexpr size_t kMaxOkmBytes = 255u * kHashBytes;
	if ( okmOut.size() > kMaxOkmBytes )
		return false;
	if ( okmOut.empty() )
		return true;

	std::array<uint8_t, kHashBytes> tPrev{};
	size_t written = 0u;
	uint8_t counter = 1u;
	while ( written < okmOut.size() ) {
		HmacSha256 mac;
		mac.init( prk );
		if ( counter > 1u )
			mac.update( tPrev );
		if ( !info.empty() )
			mac.update( info );
		mac.updateByte( counter );
		tPrev = mac.finalize();

		const size_t take = std::min<size_t>( kHashBytes, okmOut.size() - written );
		std::memcpy( okmOut.data() + written, tPrev.data(), take );
		written += take;
		++counter;
	}
	secureZero( tPrev.data(), tPrev.size() );
	return true;
}

// One-way forward-secret epoch key ratchet bound to the Noise handshake transcript hash.
[[nodiscard]] inline std::array<uint8_t, kHashBytes>
ratchetEpochKey( const std::array<uint8_t, kHashBytes>& currentKey,
				 const std::array<uint8_t, kHashBytes>& handshakeHash, uint32_t nextEpoch ) noexcept {
	uint8_t info[20]{};
	static constexpr char kLabel[16] = {
		'O', 'R', 'R', 'A', '-', 'R', 'E', 'K', 'E', 'Y', '-', 'E', 'P', 'O', 'C', 'H'
	};
	std::memcpy( info, kLabel, 16u );
	engine::network::frontier::crypto::storeLe32( info + 16u, nextEpoch );
	auto prk = hkdfExtract( currentKey, handshakeHash );
	std::array<uint8_t, kHashBytes> nextKey{};
	(void)hkdfExpand( prk, info, nextKey );
	secureZero( prk.data(), prk.size() );
	return nextKey;
}

} // namespace crypto

// ============================================================================
// 2. Noise Protocol Framework (Rev. 34): Noise_XX & Noise_IK
//    CipherSuite: 25519_ChaChaPoly_SHA256
// ============================================================================

enum class NoisePattern : uint8_t {
	XX = 0, // -> e, <- e, ee, s, es, -> s, se  (3-way mutual auth)
	IK = 1, // <- s (pre), -> e, es, s, ss, <- e, ee, se (2-way known responder static)
};

enum class NoiseRole : uint8_t {
	Initiator = 0,
	Responder = 1,
};

class NoiseCipherState {
	std::array<uint8_t, engine::network::frontier::kChaChaKeyBytes> key_{};
	uint64_t nonce_ = 0ull;
	bool hasKey_ = false;

	static void encodeNoiseNonce( uint64_t n, uint8_t out[engine::network::frontier::kChaChaNonceBytes] ) noexcept {
		out[0] = 0u;
		out[1] = 0u;
		out[2] = 0u;
		out[3] = 0u;
		engine::network::frontier::crypto::storeLe64( out + 4u, n );
	}

public:
	NoiseCipherState() noexcept = default;
	NoiseCipherState( const NoiseCipherState& ) noexcept = default;
	NoiseCipherState& operator=( const NoiseCipherState& ) noexcept = default;
	NoiseCipherState( NoiseCipherState&& ) noexcept = default;
	NoiseCipherState& operator=( NoiseCipherState&& ) noexcept = default;
	~NoiseCipherState() noexcept { clearKey(); }

	void initializeKey( std::span<const uint8_t, engine::network::frontier::kChaChaKeyBytes> key ) noexcept {
		std::memcpy( key_.data(), key.data(), key_.size() );
		nonce_ = 0ull;
		hasKey_ = true;
	}

	void clearKey() noexcept {
		crypto::secureZero( key_.data(), key_.size() );
		nonce_ = 0ull;
		hasKey_ = false;
	}

	[[nodiscard]] bool hasKey() const noexcept { return hasKey_; }
	[[nodiscard]] uint64_t nonce() const noexcept { return nonce_; }
	[[nodiscard]] const std::array<uint8_t, engine::network::frontier::kChaChaKeyBytes>& key() const noexcept {
		return key_;
	}

	// Noise spec §4.2 REKEY(k) = ENCRYPT(k, maxnonce, zerolen, zeros_32)[0..31]
	void rekey() noexcept {
		if ( !hasKey_ )
			return;
		static constexpr std::array<uint8_t, 32> kZeros{};
		uint8_t maxNonce[engine::network::frontier::kChaChaNonceBytes]{};
		encodeNoiseNonce( std::numeric_limits<uint64_t>::max(), maxNonce );
		std::array<uint8_t, 32> newKey{};
		uint8_t dummyTag[kTransportAeadTagBytes]{};
		engine::network::frontier::crypto::aeadEncrypt( key_.data(), maxNonce, {}, kZeros, newKey, dummyTag );
		std::memcpy( key_.data(), newKey.data(), key_.size() );
		crypto::secureZero( newKey.data(), newKey.size() );
		crypto::secureZero( dummyTag, sizeof( dummyTag ) );
	}

	[[nodiscard]] NetSocketResult<size_t> encryptWithAd( std::span<const uint8_t> ad,
														 std::span<const uint8_t> plaintext,
														 std::span<uint8_t> outBuf ) noexcept {
		if ( !hasKey_ ) {
			if ( outBuf.size() < plaintext.size() )
				return sockErr<size_t>( NetSocketError::BufferTooSmall );
			if ( !plaintext.empty() )
				std::memcpy( outBuf.data(), plaintext.data(), plaintext.size() );
			return sockOk<size_t>( plaintext.size() );
		}
		if ( nonce_ == std::numeric_limits<uint64_t>::max() )
			return sockErr<size_t>( NetSocketError::NonceExhausted );
		const size_t total = plaintext.size() + kTransportAeadTagBytes;
		if ( outBuf.size() < total )
			return sockErr<size_t>( NetSocketError::BufferTooSmall );

		uint8_t nonceBytes[engine::network::frontier::kChaChaNonceBytes]{};
		encodeNoiseNonce( nonce_, nonceBytes );
		engine::network::frontier::crypto::aeadEncrypt( key_.data(), nonceBytes, ad, plaintext,
														outBuf.subspan( 0u, plaintext.size() ),
														outBuf.data() + plaintext.size() );
		++nonce_;
		return sockOk<size_t>( total );
	}

	[[nodiscard]] NetSocketResult<size_t> decryptWithAd( std::span<const uint8_t> ad,
														 std::span<const uint8_t> ciphertext,
														 std::span<uint8_t> outBuf ) noexcept {
		if ( !hasKey_ ) {
			if ( outBuf.size() < ciphertext.size() )
				return sockErr<size_t>( NetSocketError::BufferTooSmall );
			if ( !ciphertext.empty() )
				std::memcpy( outBuf.data(), ciphertext.data(), ciphertext.size() );
			return sockOk<size_t>( ciphertext.size() );
		}
		if ( nonce_ == std::numeric_limits<uint64_t>::max() )
			return sockErr<size_t>( NetSocketError::NonceExhausted );
		if ( ciphertext.size() < kTransportAeadTagBytes )
			return sockErr<size_t>( NetSocketError::BufferUnderflow );
		const size_t plainLen = ciphertext.size() - kTransportAeadTagBytes;
		if ( outBuf.size() < plainLen )
			return sockErr<size_t>( NetSocketError::BufferTooSmall );

		uint8_t nonceBytes[engine::network::frontier::kChaChaNonceBytes]{};
		encodeNoiseNonce( nonce_, nonceBytes );
		const bool ok = engine::network::frontier::crypto::aeadDecrypt(
			key_.data(), nonceBytes, ad, ciphertext.subspan( 0u, plainLen ), ciphertext.data() + plainLen,
			outBuf.subspan( 0u, plainLen ) );
		if ( !ok )
			return sockErr<size_t>( NetSocketError::AuthTagMismatch );
		++nonce_;
		return sockOk<size_t>( plainLen );
	}
};

struct NoiseSymmetricState {
	NoiseCipherState cipher{};
	std::array<uint8_t, kHashBytes> ck{};
	std::array<uint8_t, kHashBytes> h{};

	NoiseSymmetricState() noexcept = default;
	NoiseSymmetricState( const NoiseSymmetricState& ) noexcept = default;
	NoiseSymmetricState& operator=( const NoiseSymmetricState& ) noexcept = default;
	NoiseSymmetricState( NoiseSymmetricState&& ) noexcept = default;
	NoiseSymmetricState& operator=( NoiseSymmetricState&& ) noexcept = default;
	~NoiseSymmetricState() noexcept { wipe(); }

	void wipe() noexcept {
		cipher.clearKey();
		crypto::secureZero( ck.data(), ck.size() );
		crypto::secureZero( h.data(), h.size() );
	}

	void initializeSymmetric( std::string_view protocolName ) noexcept {
		h.fill( 0u );
		if ( protocolName.size() <= kHashBytes ) {
			std::memcpy( h.data(), protocolName.data(), protocolName.size() );
		} else {
			const auto d = engine::network::frontier::crypto_rs::sha256(
				std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( protocolName.data() ),
										  protocolName.size() ) );
			h = d.bytes;
		}
		ck = h;
		cipher.clearKey();
	}

	void mixKey( std::span<const uint8_t> ikm ) noexcept {
		auto prk = crypto::hkdfExtract( ck, ikm );
		std::array<uint8_t, 64> okm{};
		(void)crypto::hkdfExpand( prk, {}, okm );
		std::memcpy( ck.data(), okm.data(), 32u );
		cipher.initializeKey( std::span<const uint8_t, 32>( okm.data() + 32u, 32u ) );
		crypto::secureZero( prk.data(), prk.size() );
		crypto::secureZero( okm.data(), okm.size() );
	}

	void mixHash( std::span<const uint8_t> data ) noexcept {
		engine::network::frontier::crypto_rs::Sha256Hasher hasher;
		hasher.update( h );
		if ( !data.empty() )
			hasher.update( data );
		h = hasher.finalize().bytes;
	}

	[[nodiscard]] NetSocketResult<size_t> encryptAndHash( std::span<const uint8_t> plaintext,
														  std::span<uint8_t> outBuf ) noexcept {
		auto res = cipher.encryptWithAd( h, plaintext, outBuf );
		if ( !res )
			return res;
		mixHash( outBuf.subspan( 0u, res.value() ) );
		return res;
	}

	[[nodiscard]] NetSocketResult<size_t> decryptAndHash( std::span<const uint8_t> ciphertext,
														  std::span<uint8_t> outBuf ) noexcept {
		auto res = cipher.decryptWithAd( h, ciphertext, outBuf );
		if ( !res )
			return res;
		mixHash( ciphertext );
		return res;
	}

	void split( std::array<uint8_t, kHashBytes>& c1KeyOut, std::array<uint8_t, kHashBytes>& c2KeyOut,
				std::array<uint8_t, kHashBytes>& handshakeHashOut ) noexcept {
		auto prk = crypto::hkdfExtract( ck, {} );
		std::array<uint8_t, 64> okm{};
		(void)crypto::hkdfExpand( prk, {}, okm );
		std::memcpy( c1KeyOut.data(), okm.data(), 32u );
		std::memcpy( c2KeyOut.data(), okm.data() + 32u, 32u );
		handshakeHashOut = h;
		crypto::secureZero( prk.data(), prk.size() );
		crypto::secureZero( okm.data(), okm.size() );
		wipe();
	}
};

struct NoiseTransportKeys {
	std::array<uint8_t, kHashBytes> txKey{};
	std::array<uint8_t, kHashBytes> rxKey{};
	std::array<uint8_t, kHashBytes> handshakeHash{};
	std::array<uint8_t, kX25519KeyBytes> remoteStaticPublicKey{};
	bool hasRemoteStatic = false;

	void wipe() noexcept {
		crypto::secureZero( txKey.data(), txKey.size() );
		crypto::secureZero( rxKey.data(), rxKey.size() );
		crypto::secureZero( handshakeHash.data(), handshakeHash.size() );
	}
};

class NoiseHandshakeState {
	NoisePattern pattern_ = NoisePattern::XX;
	NoiseRole role_ = NoiseRole::Initiator;
	NoiseSymmetricState sym_{};
	crypto::X25519Keypair s_{};
	crypto::X25519Keypair e_{};
	std::array<uint8_t, kX25519KeyBytes> rs_{};
	std::array<uint8_t, kX25519KeyBytes> re_{};
	bool hasE_ = false;
	bool hasRs_ = false;
	bool hasRe_ = false;
	bool initialized_ = false;
	bool complete_ = false;
	uint8_t msgIndex_ = 0u;
	uint8_t totalMessages_ = 3u;
	std::optional<crypto::X25519Keypair> deterministicEphemeral_{};

	[[nodiscard]] bool isMyTurnToWrite() const noexcept {
		const bool initiatorTurn = ( ( msgIndex_ & 1u ) == 0u );
		return ( role_ == NoiseRole::Initiator ) ? initiatorTurn : !initiatorTurn;
	}

	void ensureEphemeral() noexcept {
		if ( deterministicEphemeral_.has_value() ) {
			e_ = *deterministicEphemeral_;
			deterministicEphemeral_->wipe();
			deterministicEphemeral_.reset();
		} else {
			e_ = crypto::generateX25519Keypair();
		}
		hasE_ = true;
	}

	[[nodiscard]] static NetSocketResult<engine::fx::Unit>
	mixDh( NoiseSymmetricState& st, const std::array<uint8_t, kX25519KeyBytes>& secret,
		   const std::array<uint8_t, kX25519KeyBytes>& pub ) noexcept {
		std::array<uint8_t, kX25519KeyBytes> dh{};
		if ( !crypto::x25519( secret, pub, dh ) ) {
			crypto::secureZero( dh.data(), dh.size() );
			return sockErrUnit( NetSocketError::LowOrderPublicKey );
		}
		st.mixKey( dh );
		crypto::secureZero( dh.data(), dh.size() );
		return sockOkUnit();
	}

public:
	NoiseHandshakeState() noexcept = default;
	NoiseHandshakeState( const NoiseHandshakeState& ) noexcept = default;
	NoiseHandshakeState& operator=( const NoiseHandshakeState& ) noexcept = default;
	NoiseHandshakeState( NoiseHandshakeState&& ) noexcept = default;
	NoiseHandshakeState& operator=( NoiseHandshakeState&& ) noexcept = default;
	~NoiseHandshakeState() noexcept { wipe(); }

	void wipe() noexcept {
		sym_.wipe();
		s_.wipe();
		e_.wipe();
		crypto::secureZero( rs_.data(), rs_.size() );
		crypto::secureZero( re_.data(), re_.size() );
		if ( deterministicEphemeral_.has_value() ) {
			deterministicEphemeral_->wipe();
			deterministicEphemeral_.reset();
		}
		hasE_ = false;
		hasRs_ = false;
		hasRe_ = false;
		initialized_ = false;
		complete_ = false;
		msgIndex_ = 0u;
	}

	void setDeterministicEphemeralForTesting( const crypto::X25519Keypair& eph ) noexcept {
		deterministicEphemeral_ = eph;
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	initialize( NoisePattern pattern, NoiseRole role, const crypto::X25519Keypair& localStatic,
				std::span<const uint8_t> prologue = {},
				const std::optional<std::array<uint8_t, kX25519KeyBytes>>& remoteStatic = std::nullopt ) noexcept {
		if ( crypto::constantTimeIsAllZero( localStatic.publicKey.data(), localStatic.publicKey.size() ) )
			return sockErrUnit( NetSocketError::LowOrderPublicKey );

		pattern_ = pattern;
		role_ = role;
		s_ = localStatic;
		e_.wipe();
		rs_.fill( 0u );
		re_.fill( 0u );
		hasE_ = false;
		hasRs_ = false;
		hasRe_ = false;
		complete_ = false;
		msgIndex_ = 0u;
		totalMessages_ = ( pattern_ == NoisePattern::XX ) ? 3u : 2u;

		const std::string_view protoName = ( pattern_ == NoisePattern::XX )
											   ? std::string_view( "Noise_XX_25519_ChaChaPoly_SHA256" )
											   : std::string_view( "Noise_IK_25519_ChaChaPoly_SHA256" );
		sym_.initializeSymmetric( protoName );
		sym_.mixHash( prologue );

		if ( pattern_ == NoisePattern::IK ) {
			// Pre-message: <- s
			if ( role_ == NoiseRole::Initiator ) {
				if ( !remoteStatic.has_value() )
					return sockErrUnit( NetSocketError::InvalidArgument );
				if ( crypto::constantTimeIsAllZero( remoteStatic->data(), remoteStatic->size() ) )
					return sockErrUnit( NetSocketError::LowOrderPublicKey );
				rs_ = *remoteStatic;
				hasRs_ = true;
				sym_.mixHash( rs_ );
			} else {
				sym_.mixHash( s_.publicKey );
			}
		}

		initialized_ = true;
		return sockOkUnit();
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool isComplete() const noexcept { return complete_; }
	[[nodiscard]] uint8_t messageIndex() const noexcept { return msgIndex_; }
	[[nodiscard]] NoisePattern pattern() const noexcept { return pattern_; }
	[[nodiscard]] NoiseRole role() const noexcept { return role_; }
	[[nodiscard]] bool hasLocalEphemeral() const noexcept { return hasE_; }
	[[nodiscard]] bool hasRemoteEphemeral() const noexcept { return hasRe_; }
	[[nodiscard]] bool hasRemoteStatic() const noexcept { return hasRs_; }
	[[nodiscard]] const std::array<uint8_t, kX25519KeyBytes>& remoteStaticPublicKey() const noexcept {
		return rs_;
	}

	[[nodiscard]] NetSocketResult<size_t> writeMessage( std::span<const uint8_t> payload,
														std::span<uint8_t> outMsg ) noexcept {
		if ( !initialized_ || complete_ || !isMyTurnToWrite() )
			return sockErr<size_t>( NetSocketError::InvalidState );

		NoiseSymmetricState st = sym_;
		size_t off = 0u;

		auto emitBytes = [&]( std::span<const uint8_t> src ) noexcept -> bool {
			if ( outMsg.size() - off < src.size() )
				return false;
			std::memcpy( outMsg.data() + off, src.data(), src.size() );
			off += src.size();
			return true;
		};

		if ( pattern_ == NoisePattern::XX ) {
			if ( msgIndex_ == 0u ) {
				// -> e
				ensureEphemeral();
				if ( !emitBytes( e_.publicKey ) )
					return sockErr<size_t>( NetSocketError::BufferTooSmall );
				st.mixHash( e_.publicKey );
			} else if ( msgIndex_ == 1u ) {
				// <- e, ee, s, es
				ensureEphemeral();
				if ( !emitBytes( e_.publicKey ) )
					return sockErr<size_t>( NetSocketError::BufferTooSmall );
				st.mixHash( e_.publicKey );

				if ( auto dhRes = mixDh( st, e_.secretKey, re_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				auto encS = st.encryptAndHash( s_.publicKey, outMsg.subspan( off ) );
				if ( !encS )
					return sockErr<size_t>( encS.error() );
				off += encS.value();

				if ( auto dhRes = mixDh( st, s_.secretKey, re_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else if ( msgIndex_ == 2u ) {
				// -> s, se
				auto encS = st.encryptAndHash( s_.publicKey, outMsg.subspan( off ) );
				if ( !encS )
					return sockErr<size_t>( encS.error() );
				off += encS.value();

				if ( auto dhRes = mixDh( st, s_.secretKey, re_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else {
				return sockErr<size_t>( NetSocketError::InvalidState );
			}
		} else {
			// Noise_IK
			if ( msgIndex_ == 0u ) {
				// -> e, es, s, ss
				ensureEphemeral();
				if ( !emitBytes( e_.publicKey ) )
					return sockErr<size_t>( NetSocketError::BufferTooSmall );
				st.mixHash( e_.publicKey );

				if ( auto dhRes = mixDh( st, e_.secretKey, rs_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				auto encS = st.encryptAndHash( s_.publicKey, outMsg.subspan( off ) );
				if ( !encS )
					return sockErr<size_t>( encS.error() );
				off += encS.value();

				if ( auto dhRes = mixDh( st, s_.secretKey, rs_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else if ( msgIndex_ == 1u ) {
				// <- e, ee, se
				ensureEphemeral();
				if ( !emitBytes( e_.publicKey ) )
					return sockErr<size_t>( NetSocketError::BufferTooSmall );
				st.mixHash( e_.publicKey );

				if ( auto dhRes = mixDh( st, e_.secretKey, re_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				if ( auto dhRes = mixDh( st, e_.secretKey, rs_ ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else {
				return sockErr<size_t>( NetSocketError::InvalidState );
			}
		}

		auto encPayload = st.encryptAndHash( payload, outMsg.subspan( off ) );
		if ( !encPayload )
			return sockErr<size_t>( encPayload.error() );
		off += encPayload.value();

		sym_ = st;
		st.wipe();
		++msgIndex_;
		if ( msgIndex_ >= totalMessages_ )
			complete_ = true;
		return sockOk<size_t>( off );
	}

	// Atomic read: validates & authenticates against a working copy before mutating state.
	[[nodiscard]] NetSocketResult<size_t> readMessage( std::span<const uint8_t> inMsg,
													   std::span<uint8_t> outPayload ) noexcept {
		if ( !initialized_ || complete_ || isMyTurnToWrite() )
			return sockErr<size_t>( NetSocketError::InvalidState );

		NoiseSymmetricState st = sym_;
		std::array<uint8_t, kX25519KeyBytes> candRe = re_;
		std::array<uint8_t, kX25519KeyBytes> candRs = rs_;
		bool candHasRe = hasRe_;
		bool candHasRs = hasRs_;
		size_t off = 0u;

		auto readKey32 = [&]( std::array<uint8_t, kX25519KeyBytes>& dst ) noexcept -> bool {
			if ( inMsg.size() - off < kX25519KeyBytes )
				return false;
			std::memcpy( dst.data(), inMsg.data() + off, kX25519KeyBytes );
			off += kX25519KeyBytes;
			return true;
		};

		auto decryptStaticKey = [&]( std::array<uint8_t, kX25519KeyBytes>& dst ) noexcept
			-> NetSocketResult<engine::fx::Unit> {
			const size_t wireLen = st.cipher.hasKey() ? ( kX25519KeyBytes + kTransportAeadTagBytes ) : kX25519KeyBytes;
			if ( inMsg.size() - off < wireLen )
				return sockErrUnit( NetSocketError::BufferUnderflow );
			auto dec = st.decryptAndHash( inMsg.subspan( off, wireLen ), dst );
			if ( !dec )
				return sockErrUnit( dec.error() );
			off += wireLen;
			if ( crypto::constantTimeIsAllZero( dst.data(), dst.size() ) )
				return sockErrUnit( NetSocketError::LowOrderPublicKey );
			return sockOkUnit();
		};

		if ( pattern_ == NoisePattern::XX ) {
			if ( msgIndex_ == 0u ) {
				// -> e
				if ( !readKey32( candRe ) )
					return sockErr<size_t>( NetSocketError::BufferUnderflow );
				if ( crypto::constantTimeIsAllZero( candRe.data(), candRe.size() ) )
					return sockErr<size_t>( NetSocketError::LowOrderPublicKey );
				candHasRe = true;
				st.mixHash( candRe );
			} else if ( msgIndex_ == 1u ) {
				// <- e, ee, s, es
				if ( !readKey32( candRe ) )
					return sockErr<size_t>( NetSocketError::BufferUnderflow );
				candHasRe = true;
				st.mixHash( candRe );

				if ( auto dhRes = mixDh( st, e_.secretKey, candRe ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				if ( auto sRes = decryptStaticKey( candRs ); !sRes )
					return sockErr<size_t>( sRes.error() );
				candHasRs = true;

				if ( auto dhRes = mixDh( st, e_.secretKey, candRs ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else if ( msgIndex_ == 2u ) {
				// -> s, se
				if ( auto sRes = decryptStaticKey( candRs ); !sRes )
					return sockErr<size_t>( sRes.error() );
				candHasRs = true;

				if ( auto dhRes = mixDh( st, e_.secretKey, candRs ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else {
				return sockErr<size_t>( NetSocketError::InvalidState );
			}
		} else {
			// Noise_IK
			if ( msgIndex_ == 0u ) {
				// -> e, es, s, ss
				if ( !readKey32( candRe ) )
					return sockErr<size_t>( NetSocketError::BufferUnderflow );
				candHasRe = true;
				st.mixHash( candRe );

				if ( auto dhRes = mixDh( st, s_.secretKey, candRe ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				if ( auto sRes = decryptStaticKey( candRs ); !sRes )
					return sockErr<size_t>( sRes.error() );
				candHasRs = true;

				if ( auto dhRes = mixDh( st, s_.secretKey, candRs ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else if ( msgIndex_ == 1u ) {
				// <- e, ee, se
				if ( !readKey32( candRe ) )
					return sockErr<size_t>( NetSocketError::BufferUnderflow );
				candHasRe = true;
				st.mixHash( candRe );

				if ( auto dhRes = mixDh( st, e_.secretKey, candRe ); !dhRes )
					return sockErr<size_t>( dhRes.error() );

				if ( auto dhRes = mixDh( st, s_.secretKey, candRe ); !dhRes )
					return sockErr<size_t>( dhRes.error() );
			} else {
				return sockErr<size_t>( NetSocketError::InvalidState );
			}
		}

		auto decPayload = st.decryptAndHash( inMsg.subspan( off ), outPayload );
		if ( !decPayload ) {
			st.wipe();
			return sockErr<size_t>( decPayload.error() );
		}

		// Commit atomically ONLY after full authentication succeeds.
		sym_ = st;
		st.wipe();
		re_ = candRe;
		rs_ = candRs;
		hasRe_ = candHasRe;
		hasRs_ = candHasRs;
		++msgIndex_;
		if ( msgIndex_ >= totalMessages_ )
			complete_ = true;
		return decPayload;
	}

	[[nodiscard]] NetSocketResult<NoiseTransportKeys> split() noexcept {
		if ( !initialized_ || !complete_ )
			return sockErr<NoiseTransportKeys>( NetSocketError::InvalidState );

		std::array<uint8_t, kHashBytes> c1{};
		std::array<uint8_t, kHashBytes> c2{};
		std::array<uint8_t, kHashBytes> h{};
		sym_.split( c1, c2, h );

		NoiseTransportKeys out{};
		if ( role_ == NoiseRole::Initiator ) {
			out.txKey = c1;
			out.rxKey = c2;
		} else {
			out.txKey = c2;
			out.rxKey = c1;
		}
		out.handshakeHash = h;
		out.remoteStaticPublicKey = rs_;
		out.hasRemoteStatic = hasRs_;

		crypto::secureZero( c1.data(), c1.size() );
		crypto::secureZero( c2.data(), c2.size() );
		e_.wipe();
		hasE_ = false;
		initialized_ = false;
		return sockOk<NoiseTransportKeys>( out );
	}
};

// ============================================================================
// 3. IPv4 & IPv6 SocketAddress (Zero-Alloc POD) + Stateless Cookie Authority
// ============================================================================

class SocketAddress {
	sockaddr_storage storage_{};
	socklen_t len_ = 0;

public:
	SocketAddress() noexcept = default;

	[[nodiscard]] static SocketAddress loopbackV4( uint16_t port = 0u ) noexcept {
		SocketAddress addr;
		sockaddr_in sin{};
		sin.sin_family = AF_INET;
		sin.sin_port = htons( port );
		sin.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
		std::memcpy( &addr.storage_, &sin, sizeof( sin ) );
		addr.len_ = static_cast<socklen_t>( sizeof( sin ) );
		return addr;
	}

	[[nodiscard]] static SocketAddress anyV4( uint16_t port = 0u ) noexcept {
		SocketAddress addr;
		sockaddr_in sin{};
		sin.sin_family = AF_INET;
		sin.sin_port = htons( port );
		sin.sin_addr.s_addr = htonl( INADDR_ANY );
		std::memcpy( &addr.storage_, &sin, sizeof( sin ) );
		addr.len_ = static_cast<socklen_t>( sizeof( sin ) );
		return addr;
	}

	[[nodiscard]] static SocketAddress loopbackV6( uint16_t port = 0u ) noexcept {
		SocketAddress addr;
		sockaddr_in6 sin6{};
		sin6.sin6_family = AF_INET6;
		sin6.sin6_port = htons( port );
		sin6.sin6_addr.s6_addr[15] = 1u; // ::1
		std::memcpy( &addr.storage_, &sin6, sizeof( sin6 ) );
		addr.len_ = static_cast<socklen_t>( sizeof( sin6 ) );
		return addr;
	}

	[[nodiscard]] static SocketAddress anyV6( uint16_t port = 0u ) noexcept {
		SocketAddress addr;
		sockaddr_in6 sin6{};
		sin6.sin6_family = AF_INET6;
		sin6.sin6_port = htons( port );
		std::memcpy( &addr.storage_, &sin6, sizeof( sin6 ) );
		addr.len_ = static_cast<socklen_t>( sizeof( sin6 ) );
		return addr;
	}

	[[nodiscard]] static NetSocketResult<SocketAddress> parse( std::string_view ipText, uint16_t port ) noexcept {
		if ( ipText.empty() || ipText.size() >= INET6_ADDRSTRLEN )
			return sockErr<SocketAddress>( NetSocketError::InvalidAddress );

		char buf[INET6_ADDRSTRLEN]{};
		std::memcpy( buf, ipText.data(), ipText.size() );
		buf[ipText.size()] = '\0';

		sockaddr_in sin{};
		if ( ::inet_pton( AF_INET, buf, &sin.sin_addr ) == 1 ) {
			SocketAddress addr;
			sin.sin_family = AF_INET;
			sin.sin_port = htons( port );
			std::memcpy( &addr.storage_, &sin, sizeof( sin ) );
			addr.len_ = static_cast<socklen_t>( sizeof( sin ) );
			return sockOk<SocketAddress>( addr );
		}

		sockaddr_in6 sin6{};
		if ( ::inet_pton( AF_INET6, buf, &sin6.sin6_addr ) == 1 ) {
			SocketAddress addr;
			sin6.sin6_family = AF_INET6;
			sin6.sin6_port = htons( port );
			std::memcpy( &addr.storage_, &sin6, sizeof( sin6 ) );
			addr.len_ = static_cast<socklen_t>( sizeof( sin6 ) );
			return sockOk<SocketAddress>( addr );
		}

		return sockErr<SocketAddress>( NetSocketError::InvalidAddress );
	}

	[[nodiscard]] int family() const noexcept { return static_cast<int>( storage_.ss_family ); }
	[[nodiscard]] bool isIpv4() const noexcept { return storage_.ss_family == AF_INET && len_ >= sizeof( sockaddr_in ); }
	[[nodiscard]] bool isIpv6() const noexcept {
		return storage_.ss_family == AF_INET6 && len_ >= sizeof( sockaddr_in6 );
	}
	[[nodiscard]] bool isValid() const noexcept { return isIpv4() || isIpv6(); }

	[[nodiscard]] uint16_t port() const noexcept {
		if ( isIpv4() ) {
			sockaddr_in sin{};
			std::memcpy( &sin, &storage_, sizeof( sin ) );
			return static_cast<uint16_t>( ntohs( sin.sin_port ) );
		}
		if ( isIpv6() ) {
			sockaddr_in6 sin6{};
			std::memcpy( &sin6, &storage_, sizeof( sin6 ) );
			return static_cast<uint16_t>( ntohs( sin6.sin6_port ) );
		}
		return 0u;
	}

	[[nodiscard]] const sockaddr* raw() const noexcept { return reinterpret_cast<const sockaddr*>( &storage_ ); }
	[[nodiscard]] sockaddr* rawMutable() noexcept { return reinterpret_cast<sockaddr*>( &storage_ ); }
	[[nodiscard]] socklen_t length() const noexcept { return len_; }
	[[nodiscard]] socklen_t capacity() const noexcept { return static_cast<socklen_t>( sizeof( storage_ ) ); }
	void setLength( socklen_t len ) noexcept { len_ = len; }

	[[nodiscard]] bool operator==( const SocketAddress& rhs ) const noexcept {
		if ( storage_.ss_family != rhs.storage_.ss_family )
			return false;
		if ( isIpv4() && rhs.isIpv4() ) {
			sockaddr_in a{}, b{};
			std::memcpy( &a, &storage_, sizeof( a ) );
			std::memcpy( &b, &rhs.storage_, sizeof( b ) );
			return a.sin_port == b.sin_port && a.sin_addr.s_addr == b.sin_addr.s_addr;
		}
		if ( isIpv6() && rhs.isIpv6() ) {
			sockaddr_in6 a{}, b{};
			std::memcpy( &a, &storage_, sizeof( a ) );
			std::memcpy( &b, &rhs.storage_, sizeof( b ) );
			return a.sin6_port == b.sin6_port && a.sin6_scope_id == b.sin6_scope_id &&
				   std::memcmp( a.sin6_addr.s6_addr, b.sin6_addr.s6_addr, 16u ) == 0;
		}
		return !isValid() && !rhs.isValid();
	}

	void feedToMac( crypto::HmacSha256& mac ) const noexcept {
		if ( isIpv4() ) {
			sockaddr_in sin{};
			std::memcpy( &sin, &storage_, sizeof( sin ) );
			uint8_t canonical[7]{};
			canonical[0] = 4u;
			std::memcpy( canonical + 1u, &sin.sin_port, 2u );
			std::memcpy( canonical + 3u, &sin.sin_addr.s_addr, 4u );
			mac.update( canonical );
		} else if ( isIpv6() ) {
			sockaddr_in6 sin6{};
			std::memcpy( &sin6, &storage_, sizeof( sin6 ) );
			uint8_t canonical[23]{};
			canonical[0] = 6u;
			std::memcpy( canonical + 1u, &sin6.sin6_port, 2u );
			std::memcpy( canonical + 3u, sin6.sin6_addr.s6_addr, 16u );
			engine::network::frontier::crypto::storeLe32( canonical + 19u, sin6.sin6_scope_id );
			mac.update( canonical );
		}
	}

	[[nodiscard]] std::string toString() const {
		char ipBuf[INET6_ADDRSTRLEN]{};
		char outBuf[INET6_ADDRSTRLEN + 16]{};
		if ( isIpv4() ) {
			sockaddr_in sin{};
			std::memcpy( &sin, &storage_, sizeof( sin ) );
			if ( ::inet_ntop( AF_INET, &sin.sin_addr, ipBuf, sizeof( ipBuf ) ) ) {
				std::snprintf( outBuf, sizeof( outBuf ), "%s:%u", ipBuf, unsigned( ntohs( sin.sin_port ) ) );
				return std::string( outBuf );
			}
		} else if ( isIpv6() ) {
			sockaddr_in6 sin6{};
			std::memcpy( &sin6, &storage_, sizeof( sin6 ) );
			if ( ::inet_ntop( AF_INET6, &sin6.sin6_addr, ipBuf, sizeof( ipBuf ) ) ) {
				std::snprintf( outBuf, sizeof( outBuf ), "[%s]:%u", ipBuf, unsigned( ntohs( sin6.sin6_port ) ) );
				return std::string( outBuf );
			}
		}
		return "<invalid>";
	}
};

// Stateless HMAC-SHA256 anti-amplification cookie authority.
// Dual secret rotation ensures in-flight cookies remain valid across rotation boundaries.
class StatelessCookieAuthority {
	std::array<uint8_t, kHashBytes> currentSecret_{};
	std::array<uint8_t, kHashBytes> previousSecret_{};
	double lastRotationMs_ = 0.0;
	double cookieLifetimeMs_ = 30000.0;
	double rotationIntervalMs_ = 60000.0;
	bool hasPrevious_ = false;
	bool initialized_ = false;

	[[nodiscard]] static std::array<uint8_t, kCookieMacBytes>
	computeMac( const std::array<uint8_t, kHashBytes>& secret, const SocketAddress& peer, uint32_t clientSessionId,
				uint64_t issuedAtMs ) noexcept {
		static constexpr uint8_t kDomain[14] = {
			'O', 'R', 'R', 'A', '-', 'C', 'O', 'O', 'K', 'I', 'E', '-', 'V', '1'
		};
		uint8_t meta[12]{};
		engine::network::frontier::crypto::storeLe32( meta + 0u, clientSessionId );
		engine::network::frontier::crypto::storeLe64( meta + 4u, issuedAtMs );

		crypto::HmacSha256 mac;
		mac.init( secret );
		mac.update( kDomain );
		peer.feedToMac( mac );
		mac.update( meta );
		return mac.finalize();
	}

public:
	StatelessCookieAuthority() noexcept = default;
	StatelessCookieAuthority( const StatelessCookieAuthority& ) = delete;
	StatelessCookieAuthority& operator=( const StatelessCookieAuthority& ) = delete;
	StatelessCookieAuthority( StatelessCookieAuthority&& ) = delete;
	StatelessCookieAuthority& operator=( StatelessCookieAuthority&& ) = delete;
	~StatelessCookieAuthority() noexcept { wipe(); }

	void wipe() noexcept {
		crypto::secureZero( currentSecret_.data(), currentSecret_.size() );
		crypto::secureZero( previousSecret_.data(), previousSecret_.size() );
		hasPrevious_ = false;
		initialized_ = false;
	}

	void init( double nowMs, double cookieLifetimeMs, double rotationIntervalMs ) noexcept {
		cookieLifetimeMs_ = cookieLifetimeMs;
		rotationIntervalMs_ = rotationIntervalMs;
		crypto::fillRandomBytes( currentSecret_ );
		previousSecret_.fill( 0u );
		hasPrevious_ = false;
		lastRotationMs_ = nowMs;
		initialized_ = true;
	}

	void maybeRotate( double nowMs ) noexcept {
		if ( !initialized_ )
			return;
		if ( nowMs - lastRotationMs_ >= rotationIntervalMs_ ) {
			previousSecret_ = currentSecret_;
			crypto::fillRandomBytes( currentSecret_ );
			hasPrevious_ = true;
			lastRotationMs_ = nowMs;
		}
	}

	void issueCookie( const SocketAddress& peer, uint32_t clientSessionId, double nowMs,
					  uint8_t outCookie[kCookieWireBytes] ) noexcept {
		maybeRotate( nowMs );
		const uint64_t issuedMs = ( nowMs >= 0.0 ) ? static_cast<uint64_t>( nowMs ) : 0ull;
		engine::network::frontier::crypto::storeLe64( outCookie, issuedMs );
		const auto mac = computeMac( currentSecret_, peer, clientSessionId, issuedMs );
		std::memcpy( outCookie + 8u, mac.data(), kCookieMacBytes );
	}

	[[nodiscard]] bool verifyCookie( const SocketAddress& peer, uint32_t clientSessionId, double nowMs,
									 const uint8_t inCookie[kCookieWireBytes] ) noexcept {
		if ( !initialized_ )
			return false;
		maybeRotate( nowMs );
		const uint64_t issuedMs = engine::network::frontier::crypto::loadLe64( inCookie );
		const uint64_t currentMs = ( nowMs >= 0.0 ) ? static_cast<uint64_t>( nowMs ) : 0ull;
		if ( currentMs < issuedMs )
			return false;
		if ( static_cast<double>( currentMs - issuedMs ) > cookieLifetimeMs_ )
			return false;

		const auto expectedCurr = computeMac( currentSecret_, peer, clientSessionId, issuedMs );
		if ( crypto::constantTimeEqual( expectedCurr.data(), inCookie + 8u, kCookieMacBytes ) )
			return true;

		if ( hasPrevious_ ) {
			const auto expectedPrev = computeMac( previousSecret_, peer, clientSessionId, issuedMs );
			if ( crypto::constantTimeEqual( expectedPrev.data(), inCookie + 8u, kCookieMacBytes ) )
				return true;
		}
		return false;
	}
};

// ============================================================================
// 4. Non-Blocking POSIX BSD UDP Socket (IPv4 & IPv6) + kqueue Event Reactor
// ============================================================================

class UdpSocket {
	int fd_ = -1;
	SocketAddress localAddr_{};

public:
	UdpSocket() noexcept = default;
	UdpSocket( const UdpSocket& ) = delete;
	UdpSocket& operator=( const UdpSocket& ) = delete;

	UdpSocket( UdpSocket&& rhs ) noexcept : fd_( rhs.fd_ ), localAddr_( rhs.localAddr_ ) {
		rhs.fd_ = -1;
		rhs.localAddr_ = SocketAddress{};
	}

	UdpSocket& operator=( UdpSocket&& rhs ) noexcept {
		if ( this != &rhs ) {
			close();
			fd_ = rhs.fd_;
			localAddr_ = rhs.localAddr_;
			rhs.fd_ = -1;
			rhs.localAddr_ = SocketAddress{};
		}
		return *this;
	}

	~UdpSocket() noexcept { close(); }

	void close() noexcept {
		if ( fd_ >= 0 ) {
			::close( fd_ );
			fd_ = -1;
		}
		localAddr_ = SocketAddress{};
	}

	[[nodiscard]] bool isOpen() const noexcept { return fd_ >= 0; }
	[[nodiscard]] int fd() const noexcept { return fd_; }
	[[nodiscard]] const SocketAddress& localAddress() const noexcept { return localAddr_; }

	[[nodiscard]] NetSocketResult<SocketAddress>
	openAndBind( const SocketAddress& bindAddr,
				 const SocketTransportAndHandshakeConfig::SocketConfig& cfg ) noexcept {
		if ( fd_ >= 0 )
			return sockErr<SocketAddress>( NetSocketError::AlreadyOpen );
		if ( !bindAddr.isValid() )
			return sockErr<SocketAddress>( NetSocketError::InvalidAddress );

		const int fd = ::socket( bindAddr.family(), SOCK_DGRAM, IPPROTO_UDP );
		if ( fd < 0 )
			return sockErr<SocketAddress>( NetSocketError::SocketCreateFailed );

		auto failClose = [&]( NetSocketError err ) noexcept -> NetSocketResult<SocketAddress> {
			::close( fd );
			return sockErr<SocketAddress>( err );
		};

		// Set O_NONBLOCK and FD_CLOEXEC
		const int flags = ::fcntl( fd, F_GETFL, 0 );
		if ( flags < 0 || ::fcntl( fd, F_SETFL, flags | O_NONBLOCK ) < 0 )
			return failClose( NetSocketError::SocketOptionFailed );
		const int fdFlags = ::fcntl( fd, F_GETFD, 0 );
		if ( fdFlags >= 0 )
			(void)::fcntl( fd, F_SETFD, fdFlags | FD_CLOEXEC );

		if ( cfg.enableReuseAddr ) {
			const int one = 1;
			if ( ::setsockopt( fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof( one ) ) < 0 )
				return failClose( NetSocketError::SocketOptionFailed );
		}

		if ( bindAddr.isIpv6() ) {
			const int v6Only = cfg.ipv6Only ? 1 : 0;
			if ( ::setsockopt( fd, IPPROTO_IPV6, IPV6_V6ONLY, &v6Only, sizeof( v6Only ) ) < 0 )
				return failClose( NetSocketError::SocketOptionFailed );
		}

		// Configure OS socket buffer sizes (clamp gracefully if OS enforces a lower sysctl cap).
		const int sndBuf = static_cast<int>( std::min<uint32_t>( cfg.sendBufferBytes, 16u * 1024u * 1024u ) );
		const int rcvBuf = static_cast<int>( std::min<uint32_t>( cfg.recvBufferBytes, 16u * 1024u * 1024u ) );
		(void)::setsockopt( fd, SOL_SOCKET, SO_SNDBUF, &sndBuf, sizeof( sndBuf ) );
		(void)::setsockopt( fd, SOL_SOCKET, SO_RCVBUF, &rcvBuf, sizeof( rcvBuf ) );

		if ( ::bind( fd, bindAddr.raw(), bindAddr.length() ) < 0 )
			return failClose( NetSocketError::SocketBindFailed );

		SocketAddress actual{};
		socklen_t actualLen = actual.capacity();
		if ( ::getsockname( fd, actual.rawMutable(), &actualLen ) < 0 )
			return failClose( NetSocketError::SocketBindFailed );
		actual.setLength( actualLen );

		fd_ = fd;
		localAddr_ = actual;
		return sockOk<SocketAddress>( localAddr_ );
	}

	[[nodiscard]] NetSocketResult<size_t> sendTo( std::span<const uint8_t> datagram,
												  const SocketAddress& dst ) const noexcept {
		if ( fd_ < 0 )
			return sockErr<size_t>( NetSocketError::NotInitialized );
		if ( !dst.isValid() )
			return sockErr<size_t>( NetSocketError::InvalidAddress );

		for ( ;; ) {
			const ssize_t n = ::sendto( fd_, datagram.data(), datagram.size(), 0, dst.raw(), dst.length() );
			if ( n >= 0 )
				return sockOk<size_t>( static_cast<size_t>( n ) );
			if ( errno == EINTR )
				continue;
			if ( errno == EAGAIN || errno == EWOULDBLOCK )
				return sockErr<size_t>( NetSocketError::WouldBlock );
			return sockErr<size_t>( NetSocketError::SocketSendFailed );
		}
	}

	[[nodiscard]] NetSocketResult<size_t> recvFrom( std::span<uint8_t> dstBuf,
													SocketAddress& fromOut ) const noexcept {
		if ( fd_ < 0 )
			return sockErr<size_t>( NetSocketError::NotInitialized );

		for ( ;; ) {
			socklen_t fromLen = fromOut.capacity();
			const ssize_t n = ::recvfrom( fd_, dstBuf.data(), dstBuf.size(), 0, fromOut.rawMutable(), &fromLen );
			if ( n >= 0 ) {
				fromOut.setLength( fromLen );
				return sockOk<size_t>( static_cast<size_t>( n ) );
			}
			if ( errno == EINTR )
				continue;
			if ( errno == EAGAIN || errno == EWOULDBLOCK )
				return sockErr<size_t>( NetSocketError::WouldBlock );
			return sockErr<size_t>( NetSocketError::SocketRecvFailed );
		}
	}
};

struct ReactorEvent {
	int fd = -1;
	bool readable = false;
	bool writable = false;
	bool hasError = false;
	void* userData = nullptr;
};

class KqueueReactor {
	using Kevent = struct kevent;
	int kqFd_ = -1;
	std::vector<Kevent> rawEvents_{};

public:
	KqueueReactor() noexcept = default;
	KqueueReactor( const KqueueReactor& ) = delete;
	KqueueReactor& operator=( const KqueueReactor& ) = delete;

	KqueueReactor( KqueueReactor&& rhs ) noexcept
		: kqFd_( rhs.kqFd_ ), rawEvents_( std::move( rhs.rawEvents_ ) ) {
		rhs.kqFd_ = -1;
	}

	KqueueReactor& operator=( KqueueReactor&& rhs ) noexcept {
		if ( this != &rhs ) {
			close();
			kqFd_ = rhs.kqFd_;
			rawEvents_ = std::move( rhs.rawEvents_ );
			rhs.kqFd_ = -1;
		}
		return *this;
	}

	~KqueueReactor() noexcept { close(); }

	void close() noexcept {
		if ( kqFd_ >= 0 ) {
			::close( kqFd_ );
			kqFd_ = -1;
		}
	}

	[[nodiscard]] bool isOpen() const noexcept { return kqFd_ >= 0; }
	[[nodiscard]] int fd() const noexcept { return kqFd_; }

	[[nodiscard]] NetSocketResult<engine::fx::Unit> init( uint32_t maxEvents ) {
		if ( maxEvents == 0u )
			return sockErrUnit( NetSocketError::InvalidArgument );
		close();
		const int fd = ::kqueue();
		if ( fd < 0 )
			return sockErrUnit( NetSocketError::KqueueCreateFailed );
		const int fdFlags = ::fcntl( fd, F_GETFD, 0 );
		if ( fdFlags >= 0 )
			(void)::fcntl( fd, F_SETFD, fdFlags | FD_CLOEXEC );
		kqFd_ = fd;
		rawEvents_.assign( maxEvents, Kevent{} );
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> registerSocket( int sockFd, bool enableRead, bool enableWrite,
																	void* userData = nullptr ) noexcept {
		if ( kqFd_ < 0 || sockFd < 0 )
			return sockErrUnit( NetSocketError::NotInitialized );

		struct kevent changes[2]{};
		EV_SET( &changes[0], static_cast<uintptr_t>( sockFd ), EVFILT_READ,
				static_cast<uint16_t>( EV_ADD | ( enableRead ? EV_ENABLE : EV_DISABLE ) ), 0u, 0, userData );
		EV_SET( &changes[1], static_cast<uintptr_t>( sockFd ), EVFILT_WRITE,
				static_cast<uint16_t>( EV_ADD | ( enableWrite ? EV_ENABLE : EV_DISABLE ) ), 0u, 0, userData );

		if ( ::kevent( kqFd_, changes, 2, nullptr, 0, nullptr ) < 0 )
			return sockErrUnit( NetSocketError::KqueueControlFailed );
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> setWriteInterest( int sockFd, bool enable,
																	  void* userData = nullptr ) noexcept {
		if ( kqFd_ < 0 || sockFd < 0 )
			return sockErrUnit( NetSocketError::NotInitialized );

		struct kevent change{};
		EV_SET( &change, static_cast<uintptr_t>( sockFd ), EVFILT_WRITE,
				static_cast<uint16_t>( enable ? EV_ENABLE : EV_DISABLE ), 0u, 0, userData );
		if ( ::kevent( kqFd_, &change, 1, nullptr, 0, nullptr ) < 0 )
			return sockErrUnit( NetSocketError::KqueueControlFailed );
		return sockOkUnit();
	}

	void unregisterSocket( int sockFd ) noexcept {
		if ( kqFd_ < 0 || sockFd < 0 )
			return;
		struct kevent changes[2]{};
		EV_SET( &changes[0], static_cast<uintptr_t>( sockFd ), EVFILT_READ, EV_DELETE, 0u, 0, nullptr );
		EV_SET( &changes[1], static_cast<uintptr_t>( sockFd ), EVFILT_WRITE, EV_DELETE, 0u, 0, nullptr );
		(void)::kevent( kqFd_, changes, 2, nullptr, 0, nullptr );
	}

	// Event-driven wait (0 busy-wait polling, 0 heap allocations).
	[[nodiscard]] NetSocketResult<size_t> poll( uint32_t timeoutMs, std::span<ReactorEvent> outEvents ) noexcept {
		if ( kqFd_ < 0 )
			return sockErr<size_t>( NetSocketError::NotInitialized );
		const int cap = static_cast<int>( std::min( rawEvents_.size(), outEvents.size() ) );
		if ( cap <= 0 )
			return sockOk<size_t>( 0u );

		struct timespec ts{};
		ts.tv_sec = static_cast<time_t>( timeoutMs / 1000u );
		ts.tv_nsec = static_cast<long>( ( timeoutMs % 1000u ) * 1000000u );

		const int n = ::kevent( kqFd_, nullptr, 0, rawEvents_.data(), cap, &ts );
		if ( n < 0 ) {
			if ( errno == EINTR )
				return sockOk<size_t>( 0u );
			return sockErr<size_t>( NetSocketError::KqueuePollFailed );
		}

		for ( int i = 0; i < n; ++i ) {
			const struct kevent& kev = rawEvents_[static_cast<size_t>( i )];
			ReactorEvent ev{};
			ev.fd = static_cast<int>( kev.ident );
			ev.readable = ( kev.filter == EVFILT_READ );
			ev.writable = ( kev.filter == EVFILT_WRITE );
			ev.hasError = ( ( kev.flags & EV_ERROR ) != 0u ) || ( ( kev.flags & EV_EOF ) != 0u );
			ev.userData = kev.udata;
			outEvents[static_cast<size_t>( i )] = ev;
		}
		return sockOk<size_t>( static_cast<size_t>( n ) );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept { return rawEvents_.capacity() * sizeof( struct kevent ); }
};

// ============================================================================
// 5. Zero-Alloc Packet Ring, Token-Bucket Pacer & MTU Message Reassembler
// ============================================================================

class FixedDatagramRing {
	struct SlotMeta {
		SocketAddress peer{};
		uint32_t length = 0u;
		uint8_t flags = 0u;
	};

	std::vector<uint8_t> storage_{};
	std::vector<SlotMeta> meta_{};
	uint32_t capacity_ = 0u;
	uint32_t strideBytes_ = 0u;
	uint32_t head_ = 0u;
	uint32_t tail_ = 0u;
	uint32_t count_ = 0u;

public:
	void init( uint32_t capacity, uint32_t maxSlotBytes ) {
		capacity_ = std::max<uint32_t>( 1u, capacity );
		strideBytes_ = std::max<uint32_t>( 1u, maxSlotBytes );
		storage_.assign( size_t( capacity_ ) * size_t( strideBytes_ ), 0u );
		meta_.assign( capacity_, SlotMeta{} );
		head_ = 0u;
		tail_ = 0u;
		count_ = 0u;
	}

	void clear() noexcept {
		head_ = 0u;
		tail_ = 0u;
		count_ = 0u;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] uint32_t freeSlots() const noexcept { return capacity_ - count_; }
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }

	[[nodiscard]] bool push( const SocketAddress& peer, std::span<const uint8_t> data,
							 uint8_t flags = 0u ) noexcept {
		if ( count_ >= capacity_ || data.size() > strideBytes_ )
			return false;
		uint8_t* dst = storage_.data() + size_t( tail_ ) * size_t( strideBytes_ );
		if ( !data.empty() )
			std::memcpy( dst, data.data(), data.size() );
		meta_[tail_] = SlotMeta{ peer, static_cast<uint32_t>( data.size() ), flags };
		tail_ = ( tail_ + 1u ) % capacity_;
		++count_;
		return true;
	}

	[[nodiscard]] bool pushReserve( const SocketAddress& peer, uint32_t length, uint8_t flags,
									std::span<uint8_t>& outSlice ) noexcept {
		if ( count_ >= capacity_ || length > strideBytes_ )
			return false;
		uint8_t* dst = storage_.data() + size_t( tail_ ) * size_t( strideBytes_ );
		meta_[tail_] = SlotMeta{ peer, length, flags };
		outSlice = std::span<uint8_t>( dst, length );
		tail_ = ( tail_ + 1u ) % capacity_;
		++count_;
		return true;
	}

	[[nodiscard]] std::span<const uint8_t> frontData() const noexcept {
		const uint8_t* src = storage_.data() + size_t( head_ ) * size_t( strideBytes_ );
		return std::span<const uint8_t>( src, meta_[head_].length );
	}

	[[nodiscard]] const SocketAddress& frontPeer() const noexcept { return meta_[head_].peer; }
	[[nodiscard]] uint8_t frontFlags() const noexcept { return meta_[head_].flags; }

	void pop() noexcept {
		if ( count_ == 0u )
			return;
		head_ = ( head_ + 1u ) % capacity_;
		--count_;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return storage_.capacity() * sizeof( uint8_t ) + meta_.capacity() * sizeof( SlotMeta );
	}
};

class TokenBucketPacer {
	double rateBytesPerSec_ = 4194304.0;
	double maxBurstBytes_ = 65536.0;
	double tokensBytes_ = 65536.0;
	double lastTimeMs_ = 0.0;
	bool enabled_ = true;
	bool hasTime_ = false;

public:
	void init( const SocketTransportAndHandshakeConfig::PacingConfig& cfg ) noexcept {
		rateBytesPerSec_ = cfg.bytesPerSecond;
		maxBurstBytes_ = cfg.maxBurstBytes;
		tokensBytes_ = cfg.maxBurstBytes;
		enabled_ = cfg.enabled;
		hasTime_ = false;
		lastTimeMs_ = 0.0;
	}

	void update( double nowMs ) noexcept {
		if ( !enabled_ )
			return;
		if ( !hasTime_ ) {
			hasTime_ = true;
			lastTimeMs_ = nowMs;
			tokensBytes_ = maxBurstBytes_;
			return;
		}
		const double dtSec = std::max( 0.0, ( nowMs - lastTimeMs_ ) * 0.001 );
		lastTimeMs_ = nowMs;
		tokensBytes_ = std::min( maxBurstBytes_, tokensBytes_ + dtSec * rateBytesPerSec_ );
	}

	[[nodiscard]] bool canSend( size_t packetBytes ) const noexcept {
		if ( !enabled_ )
			return true;
		// Always allow a single MTU datagram when tokens are positive or full burst is smaller than packet.
		return tokensBytes_ >= static_cast<double>( packetBytes ) ||
			   ( static_cast<double>( packetBytes ) > maxBurstBytes_ && tokensBytes_ >= maxBurstBytes_ );
	}

	void consume( size_t packetBytes ) noexcept {
		if ( !enabled_ )
			return;
		tokensBytes_ = std::max( 0.0, tokensBytes_ - static_cast<double>( packetBytes ) );
	}
};

class MessageReassembler {
	struct Slot {
		uint32_t messageId = 0u;
		uint32_t totalBytes = 0u;
		uint16_t fragStride = 0u;
		uint8_t fragCount = 0u;
		uint8_t receivedCount = 0u;
		uint8_t flags = 0u;
		double firstSeenMs = 0.0;
		std::array<uint64_t, 4> receivedMask{}; // 256-bit mask covering up to 255 fragments
		bool active = false;
		bool completed = false;
	};

	std::vector<uint8_t> storage_{};
	std::vector<Slot> slots_{};
	uint32_t maxMessageBytes_ = 65536u;
	uint32_t maxFragments_ = 64u;
	double timeoutMs_ = 2000.0;

	[[nodiscard]] static bool testBit( const std::array<uint64_t, 4>& mask, uint8_t idx ) noexcept {
		return ( mask[idx >> 6u] & ( 1ull << ( idx & 63u ) ) ) != 0ull;
	}

	static void setBit( std::array<uint64_t, 4>& mask, uint8_t idx ) noexcept {
		mask[idx >> 6u] |= ( 1ull << ( idx & 63u ) );
	}

public:
	void init( const SocketTransportAndHandshakeConfig::FragmentationConfig& cfg ) {
		maxMessageBytes_ = cfg.maxMessageBytes;
		maxFragments_ = cfg.maxFragmentsPerMessage;
		timeoutMs_ = cfg.reassemblyTimeoutMs;
		slots_.assign( cfg.reassemblySlotCount, Slot{} );
		storage_.assign( size_t( cfg.reassemblySlotCount ) * size_t( maxMessageBytes_ ), 0u );
	}

	void reset() noexcept {
		for ( Slot& s : slots_ )
			s = Slot{};
	}

	void expireStale( double nowMs ) noexcept {
		for ( Slot& s : slots_ ) {
			if ( s.active && !s.completed && ( nowMs - s.firstSeenMs ) >= timeoutMs_ )
				s = Slot{};
		}
	}

	// Returns completed slot index (or invalid sentinel if still waiting for remaining fragments).
	[[nodiscard]] NetSocketResult<uint32_t> ingestFragment( std::span<const uint8_t> fragPacket, uint8_t wireFlags,
															double nowMs ) noexcept {
		using engine::network::frontier::crypto::loadLe16;
		using engine::network::frontier::crypto::loadLe32;

		if ( fragPacket.size() < kFragmentSubHeaderBytes )
			return sockErr<uint32_t>( NetSocketError::FragmentInvalid );

		const uint32_t msgId = loadLe32( fragPacket.data() + 0u );
		const uint8_t fragIdx = fragPacket[4];
		const uint8_t fragCount = fragPacket[5];
		const uint16_t fragStride = loadLe16( fragPacket.data() + 6u );
		const uint32_t totalBytes = loadLe32( fragPacket.data() + 8u );
		const std::span<const uint8_t> chunk = fragPacket.subspan( kFragmentSubHeaderBytes );

		if ( fragCount < 2u || fragCount > maxFragments_ || fragIdx >= fragCount || fragStride == 0u ||
			 totalBytes == 0u || totalBytes > maxMessageBytes_ ) {
			return sockErr<uint32_t>( NetSocketError::FragmentInvalid );
		}

		const size_t offset = size_t( fragIdx ) * size_t( fragStride );
		if ( offset >= size_t( totalBytes ) || chunk.empty() || offset + chunk.size() > size_t( totalBytes ) )
			return sockErr<uint32_t>( NetSocketError::FragmentInvalid );

		// Non-final fragments must equal fragStride; final fragment must reach exact totalBytes.
		if ( fragIdx + 1u < fragCount && chunk.size() != size_t( fragStride ) )
			return sockErr<uint32_t>( NetSocketError::FragmentInvalid );
		if ( fragIdx + 1u == fragCount && offset + chunk.size() != size_t( totalBytes ) )
			return sockErr<uint32_t>( NetSocketError::FragmentInvalid );

		// Find existing slot or claim a free slot.
		uint32_t slotIdx = std::numeric_limits<uint32_t>::max();
		uint32_t freeIdx = std::numeric_limits<uint32_t>::max();
		for ( uint32_t i = 0u; i < slots_.size(); ++i ) {
			if ( slots_[i].active && !slots_[i].completed && slots_[i].messageId == msgId ) {
				slotIdx = i;
				break;
			}
			if ( !slots_[i].active && freeIdx == std::numeric_limits<uint32_t>::max() )
				freeIdx = i;
		}

		if ( slotIdx == std::numeric_limits<uint32_t>::max() ) {
			if ( freeIdx == std::numeric_limits<uint32_t>::max() )
				return sockErr<uint32_t>( NetSocketError::ReassemblyFull );
			slotIdx = freeIdx;
			Slot& s = slots_[slotIdx];
			s = Slot{};
			s.messageId = msgId;
			s.totalBytes = totalBytes;
			s.fragStride = fragStride;
			s.fragCount = fragCount;
			s.flags = wireFlags;
			s.firstSeenMs = nowMs;
			s.active = true;
		} else {
			const Slot& s = slots_[slotIdx];
			if ( s.totalBytes != totalBytes || s.fragStride != fragStride || s.fragCount != fragCount )
				return sockErr<uint32_t>( NetSocketError::FragmentInvalid );
		}

		Slot& s = slots_[slotIdx];
		if ( !testBit( s.receivedMask, fragIdx ) ) {
			uint8_t* dst = storage_.data() + size_t( slotIdx ) * size_t( maxMessageBytes_ ) + offset;
			std::memcpy( dst, chunk.data(), chunk.size() );
			setBit( s.receivedMask, fragIdx );
			++s.receivedCount;
		}

		if ( s.receivedCount == s.fragCount ) {
			s.completed = true;
			return sockOk<uint32_t>( slotIdx );
		}
		return sockOk<uint32_t>( std::numeric_limits<uint32_t>::max() );
	}

	[[nodiscard]] std::span<const uint8_t> completedData( uint32_t slotIdx ) const noexcept {
		const Slot& s = slots_[slotIdx];
		const uint8_t* src = storage_.data() + size_t( slotIdx ) * size_t( maxMessageBytes_ );
		return std::span<const uint8_t>( src, s.totalBytes );
	}

	[[nodiscard]] uint8_t completedFlags( uint32_t slotIdx ) const noexcept { return slots_[slotIdx].flags; }

	void releaseSlot( uint32_t slotIdx ) noexcept {
		if ( slotIdx < slots_.size() )
			slots_[slotIdx] = Slot{};
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return storage_.capacity() * sizeof( uint8_t ) + slots_.capacity() * sizeof( Slot );
	}
};

// ============================================================================
// 6. NetSessionEndpoint: Full UDP + kqueue + Noise + AEAD + Rekey + Frontier Hook
// ============================================================================

enum class SessionState : uint8_t {
	Disconnected = 0,
	CookieWait = 1,
	Handshaking = 2,
	Established = 3,
	Rekeying = 4,
	Closed = 5,
};

enum class NetDisconnectReason : uint8_t {
	None = 0,
	LocalClose = 1,
	RemoteCloseNotify = 2,
	IdleTimeout = 3,
	HandshakeTimeout = 4,
	ReconnectReset = 5,
};

struct SessionTelemetry {
	uint64_t datagramsSent = 0ull;
	uint64_t datagramsReceived = 0ull;
	uint64_t bytesSent = 0ull;
	uint64_t bytesReceived = 0ull;
	uint64_t payloadsSent = 0ull;
	uint64_t payloadsDelivered = 0ull;
	uint64_t appPayloadsDelivered = 0ull;
	uint64_t frontierPacketsDelivered = 0ull;
	uint64_t rollbackPacketsDelivered = 0ull;
	uint64_t rxRingDrops = 0ull;
	uint64_t fragmentsSent = 0ull;
	uint64_t messagesReassembled = 0ull;
	uint64_t cookieChallengesSent = 0ull;
	uint64_t cookiesAccepted = 0ull;
	uint64_t cookieRejects = 0ull;
	uint64_t handshakeAuthFailures = 0ull;
	uint64_t handshakeRetransmits = 0ull;
	uint64_t authFailures = 0ull;
	uint64_t replayRejects = 0ull;
	uint64_t invalidEpochRejects = 0ull;
	uint64_t rekeysInitiated = 0ull;
	uint64_t rekeysCompleted = 0ull;
	uint64_t reconnectsCompleted = 0ull;
	uint64_t kqueueWakeups = 0ull;
};

class NetSessionEndpoint {
	struct DeliveryQueueEntry {
		uint32_t slotIdx = 0u;
		bool isReassembled = false;
	};

	SocketTransportAndHandshakeConfig cfg_{};
	NoiseRole role_ = NoiseRole::Initiator;
	NoisePattern pattern_ = NoisePattern::XX;
	SessionState state_ = SessionState::Disconnected;
	bool initialized_ = false;

	crypto::X25519Keypair localStatic_{};
	std::vector<uint8_t> prologue_{};

	UdpSocket socket_{};
	KqueueReactor reactor_{};
	std::vector<ReactorEvent> reactorEvents_{};
	bool writeInterestEnabled_ = false;

	SocketAddress peerAddr_{};
	uint32_t localSessionId_ = 0u;
	uint32_t remoteSessionId_ = 0u;

	StatelessCookieAuthority cookieAuthority_{};
	NoiseHandshakeState handshake_{};

	// Pre-allocated handshake retransmission caches (zero steady-state allocs)
	std::vector<uint8_t> cachedInitNoise_{};
	size_t cachedInitNoiseLen_ = 0u;
	std::vector<uint8_t> cachedRespWire_{};
	size_t cachedRespWireLen_ = 0u;
	std::vector<uint8_t> cachedFinishWire_{};
	size_t cachedFinishWireLen_ = 0u;
	std::vector<uint8_t> receivedHandshakePayload_{};
	size_t receivedHandshakePayloadLen_ = 0u;
	std::array<uint8_t, kCookieWireBytes> clientCookie_{};
	bool clientHasCookie_ = false;
	double handshakeStartMs_ = 0.0;
	double lastHandshakeSendMs_ = 0.0;
	uint32_t handshakeRetries_ = 0u;

	// Directional transport AEAD keys & zero-downtime live epoch rotation state
	std::array<uint8_t, kHashBytes> handshakeHash_{};
	std::array<uint8_t, kX25519KeyBytes> remoteStaticPub_{};
	bool hasRemoteStatic_ = false;
	std::array<uint8_t, kX25519KeyBytes> expectedRemoteStaticPub_{};
	bool hasExpectedRemoteStatic_ = false;

	uint32_t txEpoch_ = 0u;
	std::array<uint8_t, kHashBytes> txKey_{};
	uint64_t txNonce_ = 1ull;
	uint64_t txPacketsInEpoch_ = 0ull;
	double txEpochStartMs_ = 0.0;

	uint32_t rxEpoch_ = 0u;
	std::array<uint8_t, kHashBytes> rxKey_{};
	uint64_t rxHighestNonce_ = 0ull;
	uint64_t rxReplayMask_ = 0ull;

	bool prevRxValid_ = false;
	uint32_t prevRxEpoch_ = 0u;
	std::array<uint8_t, kHashBytes> prevRxKey_{};
	uint64_t prevRxHighestNonce_ = 0ull;
	uint64_t prevRxReplayMask_ = 0ull;
	double prevRxExpireMs_ = 0.0;

	bool pendingRekeyAck_ = false;
	bool hasConnectedOnce_ = false;
	NetDisconnectReason lastDisconnectReason_ = NetDisconnectReason::None;
	double lastActivityMs_ = 0.0;
	double lastSendMs_ = 0.0;

	// Zero-alloc packet rings, reassembler, pacer, and scratch buffers
	FixedDatagramRing txRing_{};
	FixedDatagramRing rxRing_{};
	FixedDatagramRing rollbackRxRing_{};
	MessageReassembler reassembler_{};
	std::vector<DeliveryQueueEntry> deliveryRing_{};
	uint32_t deliveryHead_ = 0u;
	uint32_t deliveryTail_ = 0u;
	uint32_t deliveryCount_ = 0u;
	uint32_t nextFragmentMsgId_ = 1u;

	TokenBucketPacer pacer_{};
	std::vector<uint8_t> scratchRecv_{};
	std::vector<uint8_t> scratchWire_{};
	std::vector<uint8_t> scratchPlain_{};
	std::vector<uint8_t> scratchNoise_{};
	std::vector<uint8_t> lastSentWire_{};
	size_t lastSentWireLen_ = 0u;

	// Optional automatic integration hook for Frontier AuthenticatedTransport
	engine::network::frontier::AuthenticatedTransport* frontierTransport_ = nullptr;
	engine::network::frontier::EncryptedDeltaReplicationConfig::TransportConfig frontierCfg_{};
	std::vector<engine::network::frontier::ChannelMode> frontierModes_{};
	std::vector<uint8_t> frontierScratchPkt_{};
	bool frontierInitialized_ = false;

	SessionTelemetry telemetry_{};

	static void makeTransportNonce( uint32_t epoch, uint64_t packetNonce,
									uint8_t out[engine::network::frontier::kChaChaNonceBytes] ) noexcept {
		engine::network::frontier::crypto::storeLe32( out + 0u, epoch );
		engine::network::frontier::crypto::storeLe64( out + 4u, packetNonce );
	}

	static void writeCommonHeader( uint8_t* dst, WireMsgType type, uint8_t flags, uint16_t bodyLen,
								   uint32_t receiverSessionId, uint32_t senderSessionId ) noexcept {
		using engine::network::frontier::crypto::storeLe16;
		using engine::network::frontier::crypto::storeLe32;
		storeLe16( dst + 0u, kSocketWireMagic );
		dst[2] = kSocketWireVersion;
		dst[3] = static_cast<uint8_t>( type );
		dst[4] = flags;
		dst[5] = 0u;
		storeLe16( dst + 6u, bodyLen );
		storeLe32( dst + 8u, receiverSessionId );
		storeLe32( dst + 12u, senderSessionId );
	}

	[[nodiscard]] NetSocketError checkAntiReplay( uint64_t pktNonce, uint64_t highest, uint64_t mask ) const noexcept {
		if ( pktNonce == 0ull )
			return NetSocketError::InvalidHeader;
		if ( highest > 0ull && pktNonce <= highest ) {
			const uint64_t delta = highest - pktNonce;
			if ( delta >= uint64_t( cfg_.session.antiReplayWindowBits ) )
				return NetSocketError::ReplayOutsideWindow;
			if ( ( mask & ( 1ull << delta ) ) != 0ull )
				return NetSocketError::ReplayDuplicate;
		}
		return NetSocketError::None;
	}

	void commitAntiReplay( uint64_t pktNonce, uint64_t& highest, uint64_t& mask ) const noexcept {
		const uint32_t winBits = cfg_.session.antiReplayWindowBits;
		if ( pktNonce > highest ) {
			const uint64_t shift = pktNonce - highest;
			mask = ( shift >= 64u ) ? 1ull : ( ( mask << shift ) | 1ull );
			if ( winBits < 64u )
				mask &= ( ( 1ull << winBits ) - 1ull );
			highest = pktNonce;
		} else {
			const uint64_t delta = highest - pktNonce;
			mask |= ( 1ull << delta );
		}
	}

	void expirePrevRxKey() noexcept {
		if ( prevRxValid_ ) {
			crypto::secureZero( prevRxKey_.data(), prevRxKey_.size() );
			prevRxValid_ = false;
			prevRxEpoch_ = 0u;
			prevRxHighestNonce_ = 0ull;
			prevRxReplayMask_ = 0ull;
			prevRxExpireMs_ = 0.0;
		}
	}

	void updateWriteInterest() noexcept {
		if ( !socket_.isOpen() || !reactor_.isOpen() )
			return;
		const bool wantWrite = !txRing_.empty() && pacer_.canSend( txRing_.frontData().size() );
		if ( wantWrite != writeInterestEnabled_ ) {
			if ( reactor_.setWriteInterest( socket_.fd(), wantWrite ) )
				writeInterestEnabled_ = wantWrite;
		}
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> sendDatagramDirect( const SocketAddress& dst,
																		std::span<const uint8_t> wire,
																		double nowMs ) noexcept {
		auto sentRes = socket_.sendTo( wire, dst );
		if ( !sentRes )
			return sockErrUnit( sentRes.error() );

		++telemetry_.datagramsSent;
		telemetry_.bytesSent += sentRes.value();
		lastSendMs_ = nowMs;
		if ( wire.size() <= lastSentWire_.size() ) {
			std::memcpy( lastSentWire_.data(), wire.data(), wire.size() );
			lastSentWireLen_ = wire.size();
		}
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> queueOrSendWire( const SocketAddress& dst,
																	 std::span<const uint8_t> wire,
																	 double nowMs ) noexcept {
		pacer_.update( nowMs );
		if ( txRing_.empty() && pacer_.canSend( wire.size() ) ) {
			auto res = sendDatagramDirect( dst, wire, nowMs );
			if ( res ) {
				pacer_.consume( wire.size() );
				return sockOkUnit();
			}
			if ( res.error() != NetSocketError::WouldBlock )
				return res;
		}
		if ( !txRing_.push( dst, wire ) )
			return sockErrUnit( NetSocketError::QueueFull );
		updateWriteInterest();
		return sockOkUnit();
	}

	void flushTx( double nowMs ) noexcept {
		pacer_.update( nowMs );
		uint32_t sentCount = 0u;
		while ( !txRing_.empty() && sentCount < cfg_.socket.maxBatchSendPerPoll ) {
			const auto wire = txRing_.frontData();
			if ( !pacer_.canSend( wire.size() ) )
				break;
			auto res = sendDatagramDirect( txRing_.frontPeer(), wire, nowMs );
			if ( !res ) {
				if ( res.error() == NetSocketError::WouldBlock )
					break;
				txRing_.pop();
				continue;
			}
			pacer_.consume( wire.size() );
			txRing_.pop();
			++sentCount;
		}
		updateWriteInterest();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> sendHandshakeInitWire( double nowMs ) noexcept {
		const size_t totalLen = kCommonHeaderBytes + kCookieWireBytes + cachedInitNoiseLen_;
		if ( totalLen > scratchWire_.size() )
			return sockErrUnit( NetSocketError::BufferTooSmall );

		uint8_t flags = ( pattern_ == NoisePattern::IK ) ? kWireFlagNoiseIK : 0u;
		if ( clientHasCookie_ )
			flags |= kWireFlagHasCookie;

		writeCommonHeader( scratchWire_.data(), WireMsgType::HandshakeInit, flags,
						   static_cast<uint16_t>( kCookieWireBytes + cachedInitNoiseLen_ ), 0u, localSessionId_ );
		if ( clientHasCookie_ ) {
			std::memcpy( scratchWire_.data() + kCommonHeaderBytes, clientCookie_.data(), kCookieWireBytes );
		} else {
			std::memset( scratchWire_.data() + kCommonHeaderBytes, 0, kCookieWireBytes );
		}
		std::memcpy( scratchWire_.data() + kCommonHeaderBytes + kCookieWireBytes, cachedInitNoise_.data(),
					 cachedInitNoiseLen_ );

		lastHandshakeSendMs_ = nowMs;
		return queueOrSendWire( peerAddr_, std::span<const uint8_t>( scratchWire_.data(), totalLen ), nowMs );
	}

	void installEstablishedSession( const NoiseTransportKeys& keys, double nowMs ) noexcept {
		txEpoch_ = 0u;
		txKey_ = keys.txKey;
		txNonce_ = 1ull;
		txPacketsInEpoch_ = 0ull;
		txEpochStartMs_ = nowMs;

		rxEpoch_ = 0u;
		rxKey_ = keys.rxKey;
		rxHighestNonce_ = 0ull;
		rxReplayMask_ = 0ull;
		expirePrevRxKey();

		handshakeHash_ = keys.handshakeHash;
		remoteStaticPub_ = keys.remoteStaticPublicKey;
		hasRemoteStatic_ = keys.hasRemoteStatic;
		pendingRekeyAck_ = false;
		lastDisconnectReason_ = NetDisconnectReason::None;
		lastActivityMs_ = nowMs;
		state_ = SessionState::Established;
		if ( hasConnectedOnce_ )
			++telemetry_.reconnectsCompleted;
		hasConnectedOnce_ = true;

		// Automatic Frontier AuthenticatedTransport hook: derive forward-secret key+salt from Noise session.
		if ( frontierTransport_ != nullptr && !frontierModes_.empty() ) {
			static constexpr uint8_t kFrontierInfo[26] = {
				'O', 'R', 'R', 'A', '-', 'F', 'R', 'O', 'N', 'T', 'I', 'E', 'R',
				'-', 'T', 'R', 'A', 'N', 'S', 'P', 'O', 'R', 'T', '-', 'V', '1'
			};
			// Combine directional keys in canonical Initiator||Responder order so both peers derive identical key+salt.
			std::array<uint8_t, 64> ikm{};
			if ( role_ == NoiseRole::Initiator ) {
				std::memcpy( ikm.data(), keys.txKey.data(), 32u );
				std::memcpy( ikm.data() + 32u, keys.rxKey.data(), 32u );
			} else {
				std::memcpy( ikm.data(), keys.rxKey.data(), 32u );
				std::memcpy( ikm.data() + 32u, keys.txKey.data(), 32u );
			}
			auto prk = crypto::hkdfExtract( keys.handshakeHash, ikm );
			std::array<uint8_t, 36> material{};
			(void)crypto::hkdfExpand( prk, kFrontierInfo, material );
			crypto::secureZero( ikm.data(), ikm.size() );
			crypto::secureZero( prk.data(), prk.size() );

			std::array<uint8_t, engine::network::frontier::kChaChaKeyBytes> fKey{};
			std::array<uint8_t, 4> fSalt{};
			std::memcpy( fKey.data(), material.data(), 32u );
			std::memcpy( fSalt.data(), material.data() + 32u, 4u );
			crypto::secureZero( material.data(), material.size() );

			const auto fRole = ( role_ == NoiseRole::Initiator ) ? engine::network::frontier::PeerRole::Client
																 : engine::network::frontier::PeerRole::Server;
			auto initRes = frontierTransport_->init( frontierCfg_, fKey, fSalt, frontierModes_, fRole );
			frontierInitialized_ = bool( initRes );
			crypto::secureZero( fKey.data(), fKey.size() );
			crypto::secureZero( fSalt.data(), fSalt.size() );
		}
	}

	void rotateTxEpoch( double nowMs ) noexcept {
		auto nextKey = crypto::ratchetEpochKey( txKey_, handshakeHash_, txEpoch_ + 1u );
		crypto::secureZero( txKey_.data(), txKey_.size() );
		txKey_ = nextKey;
		crypto::secureZero( nextKey.data(), nextKey.size() );
		++txEpoch_;
		txNonce_ = 1ull;
		txPacketsInEpoch_ = 0ull;
		txEpochStartMs_ = nowMs;
		state_ = SessionState::Rekeying;
		++telemetry_.rekeysInitiated;
	}

	void checkAutoRekey( double nowMs, bool checkPacketThreshold ) noexcept {
		if ( state_ != SessionState::Established )
			return;
		if ( txEpoch_ != rxEpoch_ )
			return;
		const bool byPackets = checkPacketThreshold && ( txPacketsInEpoch_ >= cfg_.session.rekeyAfterPackets );
		const bool byTime = ( ( nowMs - txEpochStartMs_ ) >= cfg_.session.rekeyAfterMs );
		if ( byPackets || byTime )
			rotateTxEpoch( nowMs );
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	encryptAndQueueTransport( WireMsgType type, uint8_t extraFlags, std::span<const uint8_t> plaintext,
							  double nowMs ) noexcept {
		if ( state_ != SessionState::Established && state_ != SessionState::Rekeying )
			return sockErrUnit( NetSocketError::InvalidState );

		if ( type == WireMsgType::TransportData )
			checkAutoRekey( nowMs, /*checkPacketThreshold=*/true );

		if ( txNonce_ == std::numeric_limits<uint64_t>::max() )
			return sockErrUnit( NetSocketError::NonceExhausted );

		const size_t totalWire = kTransportOverheadBytes + plaintext.size();
		if ( totalWire > scratchWire_.size() || plaintext.size() > 65535u )
			return sockErrUnit( NetSocketError::BufferTooSmall );

		uint8_t flags = extraFlags;
		if ( state_ == SessionState::Rekeying )
			flags |= kWireFlagRekeyTrigger;
		if ( pendingRekeyAck_ ) {
			flags |= kWireFlagRekeyAck;
			pendingRekeyAck_ = false;
		}

		const uint32_t epoch = txEpoch_;
		const uint64_t pktNonce = txNonce_++;
		++txPacketsInEpoch_;

		uint8_t* hdr = scratchWire_.data();
		writeCommonHeader( hdr, type, flags, static_cast<uint16_t>( plaintext.size() ), remoteSessionId_,
						   localSessionId_ );
		engine::network::frontier::crypto::storeLe32( hdr + 16u, epoch );
		engine::network::frontier::crypto::storeLe64( hdr + 20u, pktNonce );

		uint8_t aeadNonce[engine::network::frontier::kChaChaNonceBytes]{};
		makeTransportNonce( epoch, pktNonce, aeadNonce );

		engine::network::frontier::crypto::aeadEncrypt(
			txKey_.data(), aeadNonce, std::span<const uint8_t>( hdr, kTransportHeaderBytes ), plaintext,
			std::span<uint8_t>( hdr + kTransportHeaderBytes, plaintext.size() ),
			hdr + kTransportHeaderBytes + plaintext.size() );

		return queueOrSendWire( peerAddr_, std::span<const uint8_t>( hdr, totalWire ), nowMs );
	}

	bool pushDelivery( DeliveryQueueEntry entry ) noexcept {
		if ( deliveryCount_ >= deliveryRing_.size() )
			return false;
		deliveryRing_[deliveryTail_] = entry;
		deliveryTail_ = static_cast<uint32_t>( ( deliveryTail_ + 1u ) % deliveryRing_.size() );
		++deliveryCount_;
		return true;
	}

	void handleHandshakeInit( const SocketAddress& from, uint8_t flags, uint32_t senderSid,
							  std::span<const uint8_t> body, double nowMs ) noexcept {
		if ( role_ != NoiseRole::Responder )
			return;
		if ( body.size() < kCookieWireBytes + kX25519KeyBytes )
			return;

		const NoisePattern reqPattern = ( ( flags & kWireFlagNoiseIK ) != 0u ) ? NoisePattern::IK : NoisePattern::XX;
		if ( reqPattern != pattern_ )
			return;

		const bool hasCookie = ( flags & kWireFlagHasCookie ) != 0u;
		if ( cfg_.handshake.requireCookieChallenge ) {
			if ( !hasCookie ) {
				// Stateless anti-amplification challenge (56 B < >=88 B ClientHello => < 1x amplification!).
				uint8_t challenge[kCommonHeaderBytes + kCookieWireBytes]{};
				writeCommonHeader( challenge, WireMsgType::CookieChallenge, 0u,
								   static_cast<uint16_t>( kCookieWireBytes ), senderSid, 0u );
				cookieAuthority_.issueCookie( from, senderSid, nowMs, challenge + kCommonHeaderBytes );
				++telemetry_.cookieChallengesSent;
				(void)queueOrSendWire( from, challenge, nowMs );
				return;
			}
			if ( !cookieAuthority_.verifyCookie( from, senderSid, nowMs, body.data() ) ) {
				++telemetry_.cookieRejects;
				return;
			}
			++telemetry_.cookiesAccepted;
		}

		// Idempotent retransmission handling if this peer already initiated handshake.
		if ( state_ == SessionState::Handshaking && peerAddr_ == from && remoteSessionId_ == senderSid &&
			 cachedRespWireLen_ > 0u ) {
			++telemetry_.handshakeRetransmits;
			(void)queueOrSendWire( from, std::span<const uint8_t>( cachedRespWire_.data(), cachedRespWireLen_ ),
								   nowMs );
			return;
		}

		if ( state_ != SessionState::Disconnected )
			return;

		const std::span<const uint8_t> noiseMsg0 = body.subspan( kCookieWireBytes );
		NoiseHandshakeState candHandshake;
		if ( !candHandshake.initialize( pattern_, NoiseRole::Responder, localStatic_, prologue_ ) )
			return;

		auto dec0 = candHandshake.readMessage( noiseMsg0, scratchPlain_ );
		if ( !dec0 ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		if ( hasExpectedRemoteStatic_ && candHandshake.hasRemoteStatic() &&
			 !crypto::constantTimeEqual( candHandshake.remoteStaticPublicKey().data(), expectedRemoteStaticPub_.data(),
										 kX25519KeyBytes ) ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}

		const size_t recvPayloadLen = dec0.value();
		if ( recvPayloadLen > receivedHandshakePayload_.size() )
			return;
		if ( recvPayloadLen > 0u )
			std::memcpy( receivedHandshakePayload_.data(), scratchPlain_.data(), recvPayloadLen );
		receivedHandshakePayloadLen_ = recvPayloadLen;

		auto enc1 = candHandshake.writeMessage( {}, scratchNoise_ );
		if ( !enc1 ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		const size_t msg1Len = enc1.value();
		if ( kCommonHeaderBytes + msg1Len > cachedRespWire_.size() )
			return;

		localSessionId_ = crypto::randomNonZeroU32();
		remoteSessionId_ = senderSid;
		peerAddr_ = from;
		handshakeStartMs_ = nowMs;
		lastActivityMs_ = nowMs;

		const uint8_t respFlags = ( pattern_ == NoisePattern::IK ) ? kWireFlagNoiseIK : 0u;
		writeCommonHeader( cachedRespWire_.data(), WireMsgType::HandshakeResp, respFlags,
						   static_cast<uint16_t>( msg1Len ), remoteSessionId_, localSessionId_ );
		std::memcpy( cachedRespWire_.data() + kCommonHeaderBytes, scratchNoise_.data(), msg1Len );
		cachedRespWireLen_ = kCommonHeaderBytes + msg1Len;

		if ( candHandshake.isComplete() ) {
			// Noise_IK completes after 2 messages!
			auto splitRes = candHandshake.split();
			if ( !splitRes ) {
				++telemetry_.handshakeAuthFailures;
				return;
			}
			installEstablishedSession( splitRes.value(), nowMs );
		} else {
			handshake_ = std::move( candHandshake );
			state_ = SessionState::Handshaking;
		}

		(void)queueOrSendWire( peerAddr_, std::span<const uint8_t>( cachedRespWire_.data(), cachedRespWireLen_ ),
							   nowMs );
	}

	void handleCookieChallenge( const SocketAddress& from, uint32_t receiverSid, std::span<const uint8_t> body,
								double nowMs ) noexcept {
		if ( role_ != NoiseRole::Initiator )
			return;
		if ( state_ != SessionState::CookieWait && state_ != SessionState::Handshaking )
			return;
		if ( !( from == peerAddr_ ) || receiverSid != localSessionId_ || body.size() != kCookieWireBytes )
			return;

		std::memcpy( clientCookie_.data(), body.data(), kCookieWireBytes );
		clientHasCookie_ = true;
		state_ = SessionState::Handshaking;
		lastActivityMs_ = nowMs;
		(void)sendHandshakeInitWire( nowMs );
	}

	void handleHandshakeResp( const SocketAddress& from, uint32_t receiverSid, uint32_t senderSid,
							  std::span<const uint8_t> body, double nowMs ) noexcept {
		if ( role_ != NoiseRole::Initiator )
			return;
		if ( !( from == peerAddr_ ) || receiverSid != localSessionId_ || senderSid == 0u )
			return;

		// If already established (server missed our HandshakeFinish and retransmitted HandshakeResp), resend Finish.
		if ( ( state_ == SessionState::Established || state_ == SessionState::Rekeying ) &&
			 senderSid == remoteSessionId_ && cachedFinishWireLen_ > 0u ) {
			++telemetry_.handshakeRetransmits;
			(void)queueOrSendWire( peerAddr_,
								   std::span<const uint8_t>( cachedFinishWire_.data(), cachedFinishWireLen_ ),
								   nowMs );
			return;
		}

		if ( state_ != SessionState::CookieWait && state_ != SessionState::Handshaking )
			return;

		NoiseHandshakeState candHandshake = handshake_;
		auto dec1 = candHandshake.readMessage( body, scratchPlain_ );
		if ( !dec1 ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		if ( hasExpectedRemoteStatic_ && candHandshake.hasRemoteStatic() &&
			 !crypto::constantTimeEqual( candHandshake.remoteStaticPublicKey().data(), expectedRemoteStaticPub_.data(),
										 kX25519KeyBytes ) ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		if ( dec1.value() <= receivedHandshakePayload_.size() ) {
			if ( dec1.value() > 0u )
				std::memcpy( receivedHandshakePayload_.data(), scratchPlain_.data(), dec1.value() );
			receivedHandshakePayloadLen_ = dec1.value();
		}

		remoteSessionId_ = senderSid;

		if ( !candHandshake.isComplete() ) {
			// Noise_XX Message 2: -> s, se
			auto enc2 = candHandshake.writeMessage( {}, scratchNoise_ );
			if ( !enc2 ) {
				++telemetry_.handshakeAuthFailures;
				return;
			}
			const size_t msg2Len = enc2.value();
			if ( kCommonHeaderBytes + msg2Len > cachedFinishWire_.size() )
				return;

			writeCommonHeader( cachedFinishWire_.data(), WireMsgType::HandshakeFinish, 0u,
							   static_cast<uint16_t>( msg2Len ), remoteSessionId_, localSessionId_ );
			std::memcpy( cachedFinishWire_.data() + kCommonHeaderBytes, scratchNoise_.data(), msg2Len );
			cachedFinishWireLen_ = kCommonHeaderBytes + msg2Len;
		}

		auto splitRes = candHandshake.split();
		if ( !splitRes ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		handshake_.wipe();
		installEstablishedSession( splitRes.value(), nowMs );

		if ( cachedFinishWireLen_ > 0u ) {
			(void)queueOrSendWire( peerAddr_,
								   std::span<const uint8_t>( cachedFinishWire_.data(), cachedFinishWireLen_ ),
								   nowMs );
		}
	}

	void handleHandshakeFinish( const SocketAddress& from, uint32_t receiverSid, uint32_t senderSid,
								std::span<const uint8_t> body, double nowMs ) noexcept {
		if ( role_ != NoiseRole::Responder || state_ != SessionState::Handshaking )
			return;
		if ( !( from == peerAddr_ ) || receiverSid != localSessionId_ || senderSid != remoteSessionId_ )
			return;

		NoiseHandshakeState candHandshake = handshake_;
		auto dec2 = candHandshake.readMessage( body, scratchPlain_ );
		if ( !dec2 ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		if ( hasExpectedRemoteStatic_ && candHandshake.hasRemoteStatic() &&
			 !crypto::constantTimeEqual( candHandshake.remoteStaticPublicKey().data(), expectedRemoteStaticPub_.data(),
										 kX25519KeyBytes ) ) {
			++telemetry_.handshakeAuthFailures;
			// Authenticated peer identity does not match pinned static key: reset listener immediately.
			handshake_.wipe();
			cachedRespWireLen_ = 0u;
			localSessionId_ = 0u;
			remoteSessionId_ = 0u;
			peerAddr_ = SocketAddress{};
			state_ = SessionState::Disconnected;
			return;
		}
		auto splitRes = candHandshake.split();
		if ( !splitRes ) {
			++telemetry_.handshakeAuthFailures;
			return;
		}
		handshake_.wipe();
		installEstablishedSession( splitRes.value(), nowMs );
	}

	void handleTransportDatagram( const SocketAddress& from, WireMsgType type, uint8_t flags, uint16_t bodyLen,
								  uint32_t receiverSid, uint32_t senderSid, std::span<const uint8_t> datagram,
								  double nowMs ) noexcept {
		if ( state_ != SessionState::Established && state_ != SessionState::Rekeying )
			return;
		if ( !( from == peerAddr_ ) || receiverSid != localSessionId_ || senderSid != remoteSessionId_ )
			return;
		if ( datagram.size() != kTransportHeaderBytes + size_t( bodyLen ) + kTransportAeadTagBytes )
			return;
		if ( size_t( bodyLen ) > scratchPlain_.size() )
			return;

		const uint32_t pktEpoch = engine::network::frontier::crypto::loadLe32( datagram.data() + 16u );
		const uint64_t pktNonce = engine::network::frontier::crypto::loadLe64( datagram.data() + 20u );

		uint8_t aeadNonce[engine::network::frontier::kChaChaNonceBytes]{};
		makeTransportNonce( pktEpoch, pktNonce, aeadNonce );

		const auto aad = datagram.subspan( 0u, kTransportHeaderBytes );
		const auto ct = datagram.subspan( kTransportHeaderBytes, bodyLen );
		const uint8_t* tag = datagram.data() + kTransportHeaderBytes + bodyLen;
		const auto plainOut = std::span<uint8_t>( scratchPlain_.data(), bodyLen );

		bool sendRekeyKeepalive = false;

		if ( pktEpoch == rxEpoch_ ) {
			const NetSocketError repErr = checkAntiReplay( pktNonce, rxHighestNonce_, rxReplayMask_ );
			if ( repErr != NetSocketError::None ) {
				++telemetry_.replayRejects;
				return;
			}
			if ( !engine::network::frontier::crypto::aeadDecrypt( rxKey_.data(), aeadNonce, aad, ct, tag,
																  plainOut ) ) {
				++telemetry_.authFailures;
				return;
			}
			commitAntiReplay( pktNonce, rxHighestNonce_, rxReplayMask_ );
		} else if ( pktEpoch == rxEpoch_ + 1u ) {
			if ( pktNonce == 0ull ) {
				++telemetry_.authFailures;
				return;
			}
			auto candKey = crypto::ratchetEpochKey( rxKey_, handshakeHash_, pktEpoch );
			const bool ok =
				engine::network::frontier::crypto::aeadDecrypt( candKey.data(), aeadNonce, aad, ct, tag, plainOut );
			if ( !ok ) {
				crypto::secureZero( candKey.data(), candKey.size() );
				++telemetry_.authFailures;
				return;
			}

			// Authenticated epoch transition! Preserve previous RX epoch for grace window (0 dropped packets).
			prevRxValid_ = true;
			prevRxEpoch_ = rxEpoch_;
			prevRxKey_ = rxKey_;
			prevRxHighestNonce_ = rxHighestNonce_;
			prevRxReplayMask_ = rxReplayMask_;
			prevRxExpireMs_ = nowMs + cfg_.session.previousEpochGraceMs;

			rxEpoch_ = pktEpoch;
			rxKey_ = candKey;
			crypto::secureZero( candKey.data(), candKey.size() );
			rxHighestNonce_ = pktNonce;
			rxReplayMask_ = 1ull;

			if ( txEpoch_ < rxEpoch_ ) {
				auto nextTx = crypto::ratchetEpochKey( txKey_, handshakeHash_, rxEpoch_ );
				crypto::secureZero( txKey_.data(), txKey_.size() );
				txKey_ = nextTx;
				crypto::secureZero( nextTx.data(), nextTx.size() );
				txEpoch_ = rxEpoch_;
				txNonce_ = 1ull;
				txPacketsInEpoch_ = 0ull;
				txEpochStartMs_ = nowMs;
				pendingRekeyAck_ = true;
				state_ = SessionState::Established;
				++telemetry_.rekeysCompleted;
				if ( txRing_.empty() )
					sendRekeyKeepalive = true;
			} else if ( txEpoch_ == rxEpoch_ && state_ == SessionState::Rekeying ) {
				state_ = SessionState::Established;
				++telemetry_.rekeysCompleted;
			}
		} else if ( prevRxValid_ && pktEpoch == prevRxEpoch_ ) {
			if ( nowMs > prevRxExpireMs_ ) {
				expirePrevRxKey();
				++telemetry_.invalidEpochRejects;
				return;
			}
			const NetSocketError repErr = checkAntiReplay( pktNonce, prevRxHighestNonce_, prevRxReplayMask_ );
			if ( repErr != NetSocketError::None ) {
				++telemetry_.replayRejects;
				return;
			}
			if ( !engine::network::frontier::crypto::aeadDecrypt( prevRxKey_.data(), aeadNonce, aad, ct, tag,
																  plainOut ) ) {
				++telemetry_.authFailures;
				return;
			}
			commitAntiReplay( pktNonce, prevRxHighestNonce_, prevRxReplayMask_ );
		} else {
			++telemetry_.invalidEpochRejects;
			return;
		}

		lastActivityMs_ = nowMs;

		if ( type == WireMsgType::CloseNotify ) {
			wipeSessionKeys();
			lastDisconnectReason_ = NetDisconnectReason::RemoteCloseNotify;
			state_ = SessionState::Closed;
			return;
		}

		if ( type == WireMsgType::TransportData ) {
			const bool isFrag = ( flags & kWireFlagFragmented ) != 0u;
			const bool isFrontier = ( flags & kWireFlagFrontierPayload ) != 0u;
			const bool isRollback = ( flags & kWireFlagRollbackPayload ) != 0u;

			if ( !isFrag ) {
				if ( isRollback ) {
					if ( rollbackRxRing_.push( from, plainOut, flags ) ) {
						++telemetry_.rollbackPacketsDelivered;
						++telemetry_.payloadsDelivered;
					} else {
						++telemetry_.rxRingDrops;
					}
				} else if ( isFrontier && frontierTransport_ != nullptr && frontierInitialized_ ) {
					(void)frontierTransport_->receivePacket( nowMs, plainOut );
					++telemetry_.frontierPacketsDelivered;
					++telemetry_.payloadsDelivered;
				} else if ( deliveryCount_ < deliveryRing_.size() && rxRing_.push( from, plainOut, flags ) ) {
					(void)pushDelivery( DeliveryQueueEntry{ 0u, false } );
					++telemetry_.appPayloadsDelivered;
					++telemetry_.payloadsDelivered;
				} else {
					++telemetry_.rxRingDrops;
				}
			} else {
				auto slotRes = reassembler_.ingestFragment( plainOut, flags, nowMs );
				if ( slotRes && slotRes.value() != std::numeric_limits<uint32_t>::max() ) {
					const uint32_t slotIdx = slotRes.value();
					++telemetry_.messagesReassembled;
					const auto completed = reassembler_.completedData( slotIdx );
					if ( isRollback ) {
						if ( rollbackRxRing_.push( from, completed, flags ) ) {
							++telemetry_.rollbackPacketsDelivered;
							++telemetry_.payloadsDelivered;
						} else {
							++telemetry_.rxRingDrops;
						}
						reassembler_.releaseSlot( slotIdx );
					} else if ( isFrontier && frontierTransport_ != nullptr && frontierInitialized_ ) {
						(void)frontierTransport_->receivePacket( nowMs, completed );
						reassembler_.releaseSlot( slotIdx );
						++telemetry_.frontierPacketsDelivered;
						++telemetry_.payloadsDelivered;
					} else if ( pushDelivery( DeliveryQueueEntry{ slotIdx, true } ) ) {
						++telemetry_.appPayloadsDelivered;
						++telemetry_.payloadsDelivered;
					} else {
						reassembler_.releaseSlot( slotIdx );
						++telemetry_.rxRingDrops;
					}
				}
			}
		}

		if ( sendRekeyKeepalive )
			(void)encryptAndQueueTransport( WireMsgType::Keepalive, 0u, {}, nowMs );
	}

	void processIncomingDatagram( const SocketAddress& from, std::span<const uint8_t> datagram,
								  double nowMs ) noexcept {
		++telemetry_.datagramsReceived;
		telemetry_.bytesReceived += datagram.size();

		if ( datagram.size() < kCommonHeaderBytes )
			return;
		const uint16_t magic = engine::network::frontier::crypto::loadLe16( datagram.data() + 0u );
		if ( magic != kSocketWireMagic || datagram[2] != kSocketWireVersion )
			return;

		const auto type = static_cast<WireMsgType>( datagram[3] );
		const uint8_t flags = datagram[4];
		const uint16_t bodyLen = engine::network::frontier::crypto::loadLe16( datagram.data() + 6u );
		const uint32_t receiverSid = engine::network::frontier::crypto::loadLe32( datagram.data() + 8u );
		const uint32_t senderSid = engine::network::frontier::crypto::loadLe32( datagram.data() + 12u );

		switch ( type ) {
			case WireMsgType::HandshakeInit:
				if ( datagram.size() == kCommonHeaderBytes + size_t( bodyLen ) )
					handleHandshakeInit( from, flags, senderSid, datagram.subspan( kCommonHeaderBytes ), nowMs );
				break;
			case WireMsgType::CookieChallenge:
				if ( datagram.size() == kCommonHeaderBytes + size_t( bodyLen ) )
					handleCookieChallenge( from, receiverSid, datagram.subspan( kCommonHeaderBytes ), nowMs );
				break;
			case WireMsgType::HandshakeResp:
				if ( datagram.size() == kCommonHeaderBytes + size_t( bodyLen ) )
					handleHandshakeResp( from, receiverSid, senderSid, datagram.subspan( kCommonHeaderBytes ), nowMs );
				break;
			case WireMsgType::HandshakeFinish:
				if ( datagram.size() == kCommonHeaderBytes + size_t( bodyLen ) )
					handleHandshakeFinish( from, receiverSid, senderSid, datagram.subspan( kCommonHeaderBytes ),
										   nowMs );
				break;
			case WireMsgType::TransportData:
			case WireMsgType::Keepalive:
			case WireMsgType::CloseNotify:
				handleTransportDatagram( from, type, flags, bodyLen, receiverSid, senderSid, datagram, nowMs );
				break;
		}
	}

	void wipeSessionKeys() noexcept {
		crypto::secureZero( txKey_.data(), txKey_.size() );
		crypto::secureZero( rxKey_.data(), rxKey_.size() );
		expirePrevRxKey();
		crypto::secureZero( handshakeHash_.data(), handshakeHash_.size() );
		handshake_.wipe();
		frontierInitialized_ = false;
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> sendPayloadInternal( std::span<const uint8_t> payload,
																		 uint8_t extraFlags, double nowMs ) noexcept {
		if ( !initialized_ || !socket_.isOpen() )
			return sockErrUnit( NetSocketError::NotInitialized );
		if ( state_ != SessionState::Established && state_ != SessionState::Rekeying )
			return sockErrUnit( NetSocketError::InvalidState );
		if ( payload.size() > cfg_.fragmentation.maxMessageBytes )
			return sockErrUnit( NetSocketError::MessageTooLarge );

		const size_t maxSingle = maxUnfragmentedPayloadBytes();
		if ( payload.size() <= maxSingle ) {
			auto res = encryptAndQueueTransport( WireMsgType::TransportData, extraFlags, payload, nowMs );
			if ( !res )
				return res;
			++telemetry_.payloadsSent;
			return sockOkUnit();
		}

		// MTU-aware fragmentation
		const size_t stride = maxFragmentChunkBytes();
		if ( stride == 0u )
			return sockErrUnit( NetSocketError::BufferTooSmall );
		const size_t fragCount = ( payload.size() + stride - 1u ) / stride;
		if ( fragCount > cfg_.fragmentation.maxFragmentsPerMessage || fragCount > 255u )
			return sockErrUnit( NetSocketError::MessageTooLarge );
		if ( txRing_.freeSlots() < fragCount )
			return sockErrUnit( NetSocketError::QueueFull );

		const uint32_t msgId = nextFragmentMsgId_++;
		for ( size_t i = 0u; i < fragCount; ++i ) {
			const size_t offset = i * stride;
			const size_t chunkLen = std::min( stride, payload.size() - offset );
			engine::network::frontier::crypto::storeLe32( scratchPlain_.data() + 0u, msgId );
			scratchPlain_[4] = static_cast<uint8_t>( i );
			scratchPlain_[5] = static_cast<uint8_t>( fragCount );
			engine::network::frontier::crypto::storeLe16( scratchPlain_.data() + 6u, static_cast<uint16_t>( stride ) );
			engine::network::frontier::crypto::storeLe32( scratchPlain_.data() + 8u,
														  static_cast<uint32_t>( payload.size() ) );
			std::memcpy( scratchPlain_.data() + kFragmentSubHeaderBytes, payload.data() + offset, chunkLen );

			auto res = encryptAndQueueTransport(
				WireMsgType::TransportData, static_cast<uint8_t>( extraFlags | kWireFlagFragmented ),
				std::span<const uint8_t>( scratchPlain_.data(), kFragmentSubHeaderBytes + chunkLen ), nowMs );
			if ( !res )
				return res;
			++telemetry_.fragmentsSent;
		}
		++telemetry_.payloadsSent;
		return sockOkUnit();
	}

public:
	NetSessionEndpoint() noexcept = default;
	NetSessionEndpoint( const NetSessionEndpoint& ) = delete;
	NetSessionEndpoint& operator=( const NetSessionEndpoint& ) = delete;

	~NetSessionEndpoint() noexcept {
		wipeSessionKeys();
		localStatic_.wipe();
		cookieAuthority_.wipe();
		if ( socket_.isOpen() && reactor_.isOpen() )
			reactor_.unregisterSocket( socket_.fd() );
		socket_.close();
		reactor_.close();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	init( const SocketTransportAndHandshakeConfig& cfg, NoiseRole role, const crypto::X25519Keypair& localStatic,
		  NoisePattern pattern = NoisePattern::XX, std::span<const uint8_t> prologue = {},
		  double nowMs = 0.0 ) {
		if ( cfg.socket.mtuPayloadBytes <= kTransportOverheadBytes + kFragmentSubHeaderBytes + 8u ||
			 cfg.socket.mtuPayloadBytes > cfg.socket.maxDatagramBytes ) {
			return sockErrUnit( NetSocketError::InvalidArgument );
		}
		if ( crypto::constantTimeIsAllZero( localStatic.publicKey.data(), localStatic.publicKey.size() ) )
			return sockErrUnit( NetSocketError::LowOrderPublicKey );

		cfg_ = cfg;
		role_ = role;
		pattern_ = pattern;
		localStatic_ = localStatic;
		prologue_.assign( prologue.begin(), prologue.end() );
		state_ = SessionState::Disconnected;
		telemetry_ = SessionTelemetry{};
		wipeSessionKeys();

		cookieAuthority_.init( nowMs, cfg_.handshake.cookieLifetimeMs, cfg_.handshake.cookieSecretRotationMs );

		txRing_.init( cfg_.socket.txRingCapacity, cfg_.socket.maxDatagramBytes );
		rxRing_.init( cfg_.socket.rxRingCapacity, cfg_.socket.maxDatagramBytes );
		rollbackRxRing_.init( cfg_.socket.rxRingCapacity, cfg_.socket.maxDatagramBytes );
		reassembler_.init( cfg_.fragmentation );

		const size_t deliveryCap =
			size_t( cfg_.socket.rxRingCapacity ) + size_t( cfg_.fragmentation.reassemblySlotCount );
		deliveryRing_.assign( deliveryCap, DeliveryQueueEntry{} );
		deliveryHead_ = 0u;
		deliveryTail_ = 0u;
		deliveryCount_ = 0u;

		pacer_.init( cfg_.pacing );
		reactorEvents_.assign( cfg_.socket.kqueueMaxEvents, ReactorEvent{} );

		scratchRecv_.assign( cfg_.socket.maxDatagramBytes, 0u );
		scratchWire_.assign( cfg_.socket.maxDatagramBytes, 0u );
		scratchPlain_.assign( cfg_.socket.maxDatagramBytes, 0u );
		scratchNoise_.assign( cfg_.socket.maxDatagramBytes, 0u );
		lastSentWire_.assign( cfg_.socket.maxDatagramBytes, 0u );
		lastSentWireLen_ = 0u;

		cachedInitNoise_.assign( cfg_.socket.maxDatagramBytes, 0u );
		cachedInitNoiseLen_ = 0u;
		cachedRespWire_.assign( cfg_.socket.maxDatagramBytes, 0u );
		cachedRespWireLen_ = 0u;
		cachedFinishWire_.assign( cfg_.socket.maxDatagramBytes, 0u );
		cachedFinishWireLen_ = 0u;
		receivedHandshakePayload_.assign( std::max<uint32_t>( 1u, cfg_.handshake.maxHandshakePayloadBytes ), 0u );
		receivedHandshakePayloadLen_ = 0u;

		localSessionId_ = 0u;
		remoteSessionId_ = 0u;
		clientHasCookie_ = false;
		hasRemoteStatic_ = false;
		remoteStaticPub_.fill( 0u );
		hasExpectedRemoteStatic_ = false;
		expectedRemoteStaticPub_.fill( 0u );
		hasConnectedOnce_ = false;
		lastDisconnectReason_ = NetDisconnectReason::None;
		writeInterestEnabled_ = false;

		initialized_ = true;
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<SocketAddress> bind( const SocketAddress& bindAddr ) {
		if ( !initialized_ )
			return sockErr<SocketAddress>( NetSocketError::NotInitialized );
		if ( socket_.isOpen() )
			return sockErr<SocketAddress>( NetSocketError::AlreadyOpen );

		auto rInit = reactor_.init( cfg_.socket.kqueueMaxEvents );
		if ( !rInit )
			return sockErr<SocketAddress>( rInit.error() );

		auto boundRes = socket_.openAndBind( bindAddr, cfg_.socket );
		if ( !boundRes ) {
			reactor_.close();
			return boundRes;
		}

		auto regRes = reactor_.registerSocket( socket_.fd(), true, false, this );
		if ( !regRes ) {
			socket_.close();
			reactor_.close();
			return sockErr<SocketAddress>( regRes.error() );
		}
		writeInterestEnabled_ = false;
		return boundRes;
	}

	// Attaches an existing Frontier AuthenticatedTransport so Noise handshake completion
	// automatically initializes it with forward-secret HKDF-derived keys (zero static keys).
	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	attachFrontierTransport( engine::network::frontier::AuthenticatedTransport* transport,
							 const engine::network::frontier::EncryptedDeltaReplicationConfig::TransportConfig& cfg,
							 std::span<const engine::network::frontier::ChannelMode> channelModes ) {
		if ( !initialized_ || transport == nullptr || channelModes.size() != cfg.channelCount )
			return sockErrUnit( NetSocketError::InvalidArgument );
		frontierTransport_ = transport;
		frontierCfg_ = cfg;
		frontierModes_.assign( channelModes.begin(), channelModes.end() );
		frontierScratchPkt_.assign( cfg.maxPacketBytes, 0u );
		frontierInitialized_ = false;
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	connect( const SocketAddress& remoteAddr, double nowMs, std::span<const uint8_t> handshakePayload = {},
			 const std::optional<std::array<uint8_t, kX25519KeyBytes>>& expectedRemoteStatic = std::nullopt ) noexcept {
		if ( !initialized_ || !socket_.isOpen() )
			return sockErrUnit( NetSocketError::NotInitialized );
		if ( role_ != NoiseRole::Initiator )
			return sockErrUnit( NetSocketError::InvalidState );
		if ( !remoteAddr.isValid() )
			return sockErrUnit( NetSocketError::InvalidAddress );
		if ( handshakePayload.size() > cfg_.handshake.maxHandshakePayloadBytes )
			return sockErrUnit( NetSocketError::MessageTooLarge );

		const std::optional<std::array<uint8_t, kX25519KeyBytes>> effectivePin =
			expectedRemoteStatic.has_value()
				? expectedRemoteStatic
				: ( hasExpectedRemoteStatic_
						? std::optional<std::array<uint8_t, kX25519KeyBytes>>( expectedRemoteStaticPub_ )
						: std::nullopt );

		if ( auto initH = handshake_.initialize( pattern_, NoiseRole::Initiator, localStatic_, prologue_,
												 effectivePin );
			 !initH ) {
			return initH;
		}

		auto msg0 = handshake_.writeMessage( handshakePayload, cachedInitNoise_ );
		if ( !msg0 )
			return sockErrUnit( msg0.error() );
		cachedInitNoiseLen_ = msg0.value();
		cachedFinishWireLen_ = 0u;

		peerAddr_ = remoteAddr;
		localSessionId_ = crypto::randomNonZeroU32();
		remoteSessionId_ = 0u;
		clientHasCookie_ = false;
		clientCookie_.fill( 0u );
		if ( expectedRemoteStatic.has_value() ) {
			expectedRemoteStaticPub_ = *expectedRemoteStatic;
			hasExpectedRemoteStatic_ = true;
		}
		handshakeStartMs_ = nowMs;
		handshakeRetries_ = 0u;
		lastActivityMs_ = nowMs;
		state_ = cfg_.handshake.requireCookieChallenge ? SessionState::CookieWait : SessionState::Handshaking;

		return sendHandshakeInitWire( nowMs );
	}

	void setExpectedRemoteStaticKey( const std::array<uint8_t, kX25519KeyBytes>& peerStaticPub ) noexcept {
		expectedRemoteStaticPub_ = peerStaticPub;
		hasExpectedRemoteStatic_ = true;
	}

	void clearExpectedRemoteStaticKey() noexcept {
		expectedRemoteStaticPub_.fill( 0u );
		hasExpectedRemoteStatic_ = false;
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> sendPayload( std::span<const uint8_t> payload,
																 double nowMs ) noexcept {
		return sendPayloadInternal( payload, 0u, nowMs );
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> sendRollbackPayload( std::span<const uint8_t> payload,
																		 double nowMs ) noexcept {
		return sendPayloadInternal( payload, kWireFlagRollbackPayload, nowMs );
	}

	[[nodiscard]] bool pollRollbackPayload( std::span<uint8_t> outBuf, size_t& outLen ) noexcept {
		outLen = 0u;
		if ( rollbackRxRing_.empty() )
			return false;
		const auto data = rollbackRxRing_.frontData();
		if ( outBuf.size() < data.size() )
			return false;
		if ( !data.empty() )
			std::memcpy( outBuf.data(), data.data(), data.size() );
		outLen = data.size();
		rollbackRxRing_.pop();
		return true;
	}

	// Non-blocking / bounded-wait kqueue readiness probe (0 steady-state allocs, 0 busy-wait).
	[[nodiscard]] NetSocketResult<bool> waitKqueueReadiness( uint32_t timeoutMs ) noexcept {
		if ( !initialized_ || !socket_.isOpen() || !reactor_.isOpen() )
			return sockErr<bool>( NetSocketError::NotInitialized );
		updateWriteInterest();
		auto evCountRes = reactor_.poll( timeoutMs, reactorEvents_ );
		if ( !evCountRes )
			return sockErr<bool>( evCountRes.error() );
		if ( evCountRes.value() > 0u ) {
			++telemetry_.kqueueWakeups;
			return sockOk<bool>( true );
		}
		return sockOk<bool>( false );
	}

	// Computes exact next scheduled deadline (retransmit, time-rekey, keepalive, grace expiry, idle timeout)
	// or kNeverNs when completely idle/asleep so SystemScheduler executes 0 wasted ticks.
	[[nodiscard]] engine::tick::SimTimeNs nextScheduledDeadlineNs( engine::tick::SimTimeNs nowNs ) const noexcept {
		if ( !initialized_ || state_ == SessionState::Disconnected || state_ == SessionState::Closed )
			return engine::tick::kNeverNs;

		double earliestMs = std::numeric_limits<double>::infinity();
		auto considerMs = [&]( double ms ) noexcept {
			if ( std::isfinite( ms ) && ms < earliestMs )
				earliestMs = ms;
		};

		if ( state_ == SessionState::CookieWait || state_ == SessionState::Handshaking ) {
			considerMs( handshakeStartMs_ + cfg_.handshake.handshakeTimeoutMs );
			if ( role_ == NoiseRole::Initiator )
				considerMs( lastHandshakeSendMs_ + cfg_.handshake.retransmitIntervalMs );
		} else if ( state_ == SessionState::Established || state_ == SessionState::Rekeying ) {
			considerMs( txEpochStartMs_ + cfg_.session.rekeyAfterMs );
			considerMs( lastSendMs_ + cfg_.session.keepaliveIntervalMs );
			considerMs( lastActivityMs_ + cfg_.session.idleTimeoutMs );
			if ( prevRxValid_ )
				considerMs( prevRxExpireMs_ );
			if ( frontierTransport_ != nullptr && frontierInitialized_ &&
				 frontierTransport_->telemetry().bytesInFlight > 0u ) {
				const double nowMs = static_cast<double>( nowNs ) * 1e-6;
				const double rtoWakeMs = std::clamp( frontierTransport_->telemetry().rtoMs * 0.5, 2.0, 100.0 );
				considerMs( nowMs + rtoWakeMs );
			}
			if ( !txRing_.empty() ) {
				const double nowMs = static_cast<double>( nowNs ) * 1e-6;
				considerMs( nowMs + 1.0 );
			}
		}

		if ( !std::isfinite( earliestMs ) )
			return engine::tick::kNeverNs;
		if ( earliestMs <= 0.0 )
			return nowNs + 1ull;
		const double targetNsD = std::ceil( earliestMs * 1e6 );
		if ( targetNsD >= static_cast<double>( engine::tick::kNeverNs - 1ull ) )
			return engine::tick::kNeverNs;
		auto targetNs = static_cast<engine::tick::SimTimeNs>( targetNsD );
		if ( static_cast<double>( targetNs ) * 1e-6 < earliestMs && targetNs < engine::tick::kNeverNs - 1ull )
			++targetNs;
		return ( targetNs > nowNs ) ? targetNs : ( nowNs + 1ull );
	}

	// Pumps outgoing encrypted reliable/unreliable packets from attached Frontier AuthenticatedTransport.
	[[nodiscard]] NetSocketResult<uint32_t> pumpFrontierTransport( double nowMs ) noexcept {
		if ( frontierTransport_ == nullptr || !frontierInitialized_ )
			return sockErr<uint32_t>( NetSocketError::NotInitialized );
		if ( state_ != SessionState::Established && state_ != SessionState::Rekeying )
			return sockErr<uint32_t>( NetSocketError::InvalidState );

		uint32_t pumped = 0u;
		while ( pumped < cfg_.socket.maxBatchSendPerPoll ) {
			auto built = frontierTransport_->buildOutgoingPacket( nowMs, frontierScratchPkt_ );
			if ( !built )
				return sockErr<uint32_t>( NetSocketError::FrontierInitFailed );
			if ( built.value() == 0u )
				break;
			auto sendRes = sendPayloadInternal( std::span<const uint8_t>( frontierScratchPkt_.data(), built.value() ),
												kWireFlagFrontierPayload, nowMs );
			if ( !sendRes )
				return sockErr<uint32_t>( sendRes.error() );
			++pumped;
		}
		return sockOk<uint32_t>( pumped );
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> initiateRekey( double nowMs ) noexcept {
		if ( state_ != SessionState::Established )
			return sockErrUnit( NetSocketError::InvalidState );
		if ( txEpoch_ != rxEpoch_ )
			return sockErrUnit( NetSocketError::InvalidState );
		rotateTxEpoch( nowMs );
		return sockOkUnit();
	}

	// Event-driven kqueue poll + batched non-blocking UDP recv/send + timer tick (0 steady-state allocs).
	[[nodiscard]] NetSocketResult<uint32_t> pollIo( double nowMs, uint32_t timeoutMs ) noexcept {
		if ( !initialized_ || !socket_.isOpen() || !reactor_.isOpen() )
			return sockErr<uint32_t>( NetSocketError::NotInitialized );

		// Flush any queued packets immediately before sleeping in kqueue.
		flushTx( nowMs );
		updateWriteInterest();

		auto evCountRes = reactor_.poll( timeoutMs, reactorEvents_ );
		if ( !evCountRes )
			return sockErr<uint32_t>( evCountRes.error() );

		uint32_t processed = 0u;
		bool canRead = false;
		bool canWrite = false;
		const size_t nEvents = evCountRes.value();
		if ( nEvents > 0u )
			++telemetry_.kqueueWakeups;

		for ( size_t i = 0u; i < nEvents; ++i ) {
			if ( reactorEvents_[i].fd == socket_.fd() ) {
				if ( reactorEvents_[i].readable )
					canRead = true;
				if ( reactorEvents_[i].writable )
					canWrite = true;
			}
		}

		if ( canRead ) {
			for ( uint32_t i = 0u; i < cfg_.socket.maxBatchRecvPerPoll; ++i ) {
				SocketAddress from{};
				auto rxRes = socket_.recvFrom( scratchRecv_, from );
				if ( !rxRes ) {
					if ( rxRes.error() == NetSocketError::WouldBlock )
						break;
					break;
				}
				processIncomingDatagram( from, std::span<const uint8_t>( scratchRecv_.data(), rxRes.value() ), nowMs );
				++processed;
			}
		}

		tick( nowMs );

		if ( canWrite || !txRing_.empty() )
			flushTx( nowMs );
		updateWriteInterest();

		return sockOk<uint32_t>( processed );
	}

	void tick( double nowMs ) noexcept {
		if ( !initialized_ )
			return;

		cookieAuthority_.maybeRotate( nowMs );
		reassembler_.expireStale( nowMs );

		if ( prevRxValid_ && nowMs > prevRxExpireMs_ )
			expirePrevRxKey();

		if ( role_ == NoiseRole::Responder && state_ == SessionState::Handshaking ) {
			if ( ( nowMs - handshakeStartMs_ ) >= cfg_.handshake.handshakeTimeoutMs ) {
				wipeSessionKeys();
				cachedRespWireLen_ = 0u;
				state_ = SessionState::Disconnected;
				return;
			}
		}

		if ( role_ == NoiseRole::Initiator &&
			 ( state_ == SessionState::CookieWait || state_ == SessionState::Handshaking ) ) {
			if ( ( nowMs - handshakeStartMs_ ) >= cfg_.handshake.handshakeTimeoutMs ||
				 handshakeRetries_ >= cfg_.handshake.maxHandshakeRetries ) {
				wipeSessionKeys();
				lastDisconnectReason_ = NetDisconnectReason::HandshakeTimeout;
				state_ = SessionState::Closed;
				return;
			}
			if ( ( nowMs - lastHandshakeSendMs_ ) >= cfg_.handshake.retransmitIntervalMs ) {
				++handshakeRetries_;
				++telemetry_.handshakeRetransmits;
				(void)sendHandshakeInitWire( nowMs );
			}
		}

		if ( state_ == SessionState::Established || state_ == SessionState::Rekeying ) {
			const uint32_t prevTxEpoch = txEpoch_;
			checkAutoRekey( nowMs, /*checkPacketThreshold=*/false );
			if ( txEpoch_ != prevTxEpoch && txRing_.empty() )
				(void)encryptAndQueueTransport( WireMsgType::Keepalive, 0u, {}, nowMs );
			if ( ( nowMs - lastActivityMs_ ) >= cfg_.session.idleTimeoutMs ) {
				wipeSessionKeys();
				lastDisconnectReason_ = NetDisconnectReason::IdleTimeout;
				state_ = SessionState::Closed;
				return;
			}
			if ( ( nowMs - lastSendMs_ ) >= cfg_.session.keepaliveIntervalMs ) {
				(void)encryptAndQueueTransport( WireMsgType::Keepalive, 0u, {}, nowMs );
			}
		}
	}

	[[nodiscard]] bool pollReceivedPayload( std::span<uint8_t> outBuf, size_t& outLen ) noexcept {
		outLen = 0u;
		if ( deliveryCount_ == 0u )
			return false;
		const DeliveryQueueEntry entry = deliveryRing_[deliveryHead_];
		if ( !entry.isReassembled ) {
			if ( rxRing_.empty() )
				return false;
			const auto data = rxRing_.frontData();
			if ( outBuf.size() < data.size() )
				return false;
			if ( !data.empty() )
				std::memcpy( outBuf.data(), data.data(), data.size() );
			outLen = data.size();
			rxRing_.pop();
		} else {
			const auto data = reassembler_.completedData( entry.slotIdx );
			if ( outBuf.size() < data.size() )
				return false;
			if ( !data.empty() )
				std::memcpy( outBuf.data(), data.data(), data.size() );
			outLen = data.size();
			reassembler_.releaseSlot( entry.slotIdx );
		}
		deliveryHead_ = static_cast<uint32_t>( ( deliveryHead_ + 1u ) % deliveryRing_.size() );
		--deliveryCount_;
		return true;
	}

	// Sends authenticated CloseNotify, wipes all session keys, and leaves bound socket + kqueue open
	// for clean reconnect on the same endpoint without recreating OS descriptors.
	[[nodiscard]] NetSocketResult<engine::fx::Unit> disconnectAndKeepSocket( double nowMs ) noexcept {
		if ( state_ == SessionState::Established || state_ == SessionState::Rekeying ) {
			(void)encryptAndQueueTransport( WireMsgType::CloseNotify, 0u, {}, nowMs );
			flushTx( nowMs );
		}
		wipeSessionKeys();
		txRing_.clear();
		rxRing_.clear();
		rollbackRxRing_.clear();
		reassembler_.reset();
		deliveryHead_ = 0u;
		deliveryTail_ = 0u;
		deliveryCount_ = 0u;
		lastDisconnectReason_ = NetDisconnectReason::LocalClose;
		state_ = SessionState::Closed;
		updateWriteInterest();
		return sockOkUnit();
	}

	// Resets a closed/dropped endpoint back to Disconnected while preserving its bound UDP socket,
	// kqueue reactor, cookie authority, Frontier attachment, and pinned remote static identity.
	[[nodiscard]] NetSocketResult<engine::fx::Unit> prepareForReconnect( double nowMs ) noexcept {
		if ( !initialized_ || !socket_.isOpen() || !reactor_.isOpen() )
			return sockErrUnit( NetSocketError::NotInitialized );
		wipeSessionKeys();
		txRing_.clear();
		rxRing_.clear();
		rollbackRxRing_.clear();
		reassembler_.reset();
		deliveryHead_ = 0u;
		deliveryTail_ = 0u;
		deliveryCount_ = 0u;
		localSessionId_ = 0u;
		remoteSessionId_ = 0u;
		peerAddr_ = SocketAddress{};
		cachedInitNoiseLen_ = 0u;
		cachedRespWireLen_ = 0u;
		cachedFinishWireLen_ = 0u;
		receivedHandshakePayloadLen_ = 0u;
		clientHasCookie_ = false;
		clientCookie_.fill( 0u );
		hasRemoteStatic_ = false;
		remoteStaticPub_.fill( 0u );
		cookieAuthority_.maybeRotate( nowMs );
		lastDisconnectReason_ = NetDisconnectReason::ReconnectReset;
		state_ = SessionState::Disconnected;
		updateWriteInterest();
		return sockOkUnit();
	}

	// Initiates a fresh CookieChallenge + Noise handshake after a drop/disconnect (reusing bound socket if open).
	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	reconnect( const SocketAddress& remoteAddr, double nowMs, std::span<const uint8_t> handshakePayload = {},
			   const std::optional<std::array<uint8_t, kX25519KeyBytes>>& expectedRemoteStatic = std::nullopt ) {
		if ( !initialized_ )
			return sockErrUnit( NetSocketError::NotInitialized );
		if ( role_ != NoiseRole::Initiator )
			return sockErrUnit( NetSocketError::InvalidState );
		if ( !remoteAddr.isValid() )
			return sockErrUnit( NetSocketError::InvalidAddress );

		if ( state_ == SessionState::Established || state_ == SessionState::Rekeying )
			(void)disconnectAndKeepSocket( nowMs );

		if ( !socket_.isOpen() ) {
			const SocketAddress rebindAddr =
				remoteAddr.isIpv6() ? SocketAddress::loopbackV6( 0u ) : SocketAddress::loopbackV4( 0u );
			auto bRes = bind( rebindAddr );
			if ( !bRes )
				return sockErrUnit( bRes.error() );
		}

		if ( auto prep = prepareForReconnect( nowMs ); !prep )
			return prep;

		const auto effectivePin = expectedRemoteStatic.has_value()
									  ? expectedRemoteStatic
									  : ( hasExpectedRemoteStatic_
											  ? std::optional<std::array<uint8_t, kX25519KeyBytes>>(
													expectedRemoteStaticPub_ )
											  : std::nullopt );
		return connect( remoteAddr, nowMs, handshakePayload, effectivePin );
	}

	[[nodiscard]] NetSocketResult<engine::fx::Unit> close( double nowMs ) noexcept {
		if ( state_ == SessionState::Established || state_ == SessionState::Rekeying ) {
			(void)encryptAndQueueTransport( WireMsgType::CloseNotify, 0u, {}, nowMs );
			flushTx( nowMs );
		}
		wipeSessionKeys();
		txRing_.clear();
		rxRing_.clear();
		rollbackRxRing_.clear();
		reassembler_.reset();
		deliveryHead_ = 0u;
		deliveryTail_ = 0u;
		deliveryCount_ = 0u;
		lastDisconnectReason_ = NetDisconnectReason::LocalClose;
		state_ = SessionState::Closed;
		if ( socket_.isOpen() && reactor_.isOpen() )
			reactor_.unregisterSocket( socket_.fd() );
		socket_.close();
		reactor_.close();
		writeInterestEnabled_ = false;
		return sockOkUnit();
	}

	[[nodiscard]] SessionState state() const noexcept { return state_; }
	[[nodiscard]] NetDisconnectReason lastDisconnectReason() const noexcept { return lastDisconnectReason_; }
	[[nodiscard]] NoiseRole role() const noexcept { return role_; }
	[[nodiscard]] NoisePattern pattern() const noexcept { return pattern_; }
	[[nodiscard]] const SocketAddress& localAddress() const noexcept { return socket_.localAddress(); }
	[[nodiscard]] const SocketAddress& peerAddress() const noexcept { return peerAddr_; }
	[[nodiscard]] uint32_t localSessionId() const noexcept { return localSessionId_; }
	[[nodiscard]] uint32_t remoteSessionId() const noexcept { return remoteSessionId_; }
	[[nodiscard]] uint32_t txEpoch() const noexcept { return txEpoch_; }
	[[nodiscard]] uint32_t rxEpoch() const noexcept { return rxEpoch_; }
	[[nodiscard]] bool hasPreviousRxKey() const noexcept { return prevRxValid_; }
	[[nodiscard]] bool hasRemoteStaticPublicKey() const noexcept { return hasRemoteStatic_; }
	[[nodiscard]] const std::array<uint8_t, kX25519KeyBytes>& remoteStaticPublicKey() const noexcept {
		return remoteStaticPub_;
	}
	[[nodiscard]] const std::array<uint8_t, kHashBytes>& handshakeHash() const noexcept { return handshakeHash_; }
	[[nodiscard]] const std::array<uint8_t, kHashBytes>& txKey() const noexcept { return txKey_; }
	[[nodiscard]] const std::array<uint8_t, kHashBytes>& rxKey() const noexcept { return rxKey_; }
	[[nodiscard]] std::span<const uint8_t> lastSentDatagram() const noexcept {
		return std::span<const uint8_t>( lastSentWire_.data(), lastSentWireLen_ );
	}
	[[nodiscard]] std::span<const uint8_t> receivedHandshakePayload() const noexcept {
		return std::span<const uint8_t>( receivedHandshakePayload_.data(), receivedHandshakePayloadLen_ );
	}
	[[nodiscard]] const SessionTelemetry& telemetry() const noexcept { return telemetry_; }
	[[nodiscard]] bool isFrontierTransportInitialized() const noexcept { return frontierInitialized_; }
	[[nodiscard]] UdpSocket& rawSocket() noexcept { return socket_; }
	[[nodiscard]] const UdpSocket& rawSocket() const noexcept { return socket_; }

	[[nodiscard]] size_t maxUnfragmentedPayloadBytes() const noexcept {
		return ( cfg_.socket.mtuPayloadBytes > kTransportOverheadBytes )
				   ? ( size_t( cfg_.socket.mtuPayloadBytes ) - kTransportOverheadBytes )
				   : 0u;
	}

	[[nodiscard]] size_t maxFragmentChunkBytes() const noexcept {
		const size_t single = maxUnfragmentedPayloadBytes();
		return ( single > kFragmentSubHeaderBytes ) ? ( single - kFragmentSubHeaderBytes ) : 0u;
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + txRing_.memoryBytes() + rxRing_.memoryBytes() + rollbackRxRing_.memoryBytes() +
			   reassembler_.memoryBytes() + reactor_.memoryBytes() +
			   reactorEvents_.capacity() * sizeof( ReactorEvent ) +
			   deliveryRing_.capacity() * sizeof( DeliveryQueueEntry ) + scratchRecv_.capacity() +
			   scratchWire_.capacity() + scratchPlain_.capacity() + scratchNoise_.capacity() +
			   lastSentWire_.capacity() + cachedInitNoise_.capacity() + cachedRespWire_.capacity() +
			   cachedFinishWire_.capacity() + receivedHandshakePayload_.capacity() + frontierScratchPkt_.capacity();
	}
};

// ============================================================================
// 7. Composable engine::fx::Effect Lifecycle Layer (Zero Steady-State Allocs)
//    Composes fallible socket bind/connect, peer-identity pinning, Noise_XX
//    handshake steps, live key rotation/rekey, reconnect, and bracket teardown.
// ============================================================================

struct NetSessionService {
	NetSessionEndpoint* endpoint = nullptr;
	double nowMs = 0.0;
};

[[nodiscard]] inline auto bindSocketEffect( SocketAddress bindAddr ) {
	return engine::fx::defer<SocketAddress, NetSocketError, NetSessionService>(
		[bindAddr]( const NetSessionService& svc ) -> NetSocketResult<SocketAddress> {
			if ( svc.endpoint == nullptr )
				return sockErr<SocketAddress>( NetSocketError::NotInitialized );
			return svc.endpoint->bind( bindAddr );
		} );
}

[[nodiscard]] inline auto pinRemoteIdentityEffect( std::array<uint8_t, kX25519KeyBytes> expectedRemoteStatic ) {
	return engine::fx::defer<engine::fx::Unit, NetSocketError, NetSessionService>(
		[expectedRemoteStatic]( const NetSessionService& svc ) -> NetSocketResult<engine::fx::Unit> {
			if ( svc.endpoint == nullptr )
				return sockErrUnit( NetSocketError::NotInitialized );
			if ( crypto::constantTimeIsAllZero( expectedRemoteStatic.data(), expectedRemoteStatic.size() ) )
				return sockErrUnit( NetSocketError::LowOrderPublicKey );
			svc.endpoint->setExpectedRemoteStaticKey( expectedRemoteStatic );
			return sockOkUnit();
		} );
}

[[nodiscard]] inline auto
connectNoiseEffect( SocketAddress remoteAddr,
					std::optional<std::array<uint8_t, kX25519KeyBytes>> pinnedRemoteStatic = std::nullopt ) {
	return engine::fx::defer<SessionState, NetSocketError, NetSessionService>(
		[remoteAddr, pinnedRemoteStatic]( const NetSessionService& svc ) -> NetSocketResult<SessionState> {
			if ( svc.endpoint == nullptr )
				return sockErr<SessionState>( NetSocketError::NotInitialized );
			auto res = svc.endpoint->connect( remoteAddr, svc.nowMs, {}, pinnedRemoteStatic );
			if ( !res )
				return sockErr<SessionState>( res.error() );
			return sockOk<SessionState>( svc.endpoint->state() );
		} );
}

// Monadic bind -> Noise_XX/IK connect composition using engine::fx::Effect::andThen.
[[nodiscard]] inline auto
bindAndConnectNoiseEffect( SocketAddress bindAddr, SocketAddress remoteAddr,
						   std::optional<std::array<uint8_t, kX25519KeyBytes>> pinnedRemoteStatic = std::nullopt ) {
	return bindSocketEffect( bindAddr ).andThen( [remoteAddr, pinnedRemoteStatic]( const SocketAddress& ) {
		return connectNoiseEffect( remoteAddr, pinnedRemoteStatic );
	} );
}

[[nodiscard]] inline auto stepHandshakePollEffect( uint32_t kqueueTimeoutMs = 0u ) {
	return engine::fx::defer<SessionState, NetSocketError, NetSessionService>(
		[kqueueTimeoutMs]( const NetSessionService& svc ) -> NetSocketResult<SessionState> {
			if ( svc.endpoint == nullptr )
				return sockErr<SessionState>( NetSocketError::NotInitialized );
			auto polled = svc.endpoint->pollIo( svc.nowMs, kqueueTimeoutMs );
			if ( !polled )
				return sockErr<SessionState>( polled.error() );
			const SessionState st = svc.endpoint->state();
			if ( st == SessionState::Closed )
				return sockErr<SessionState>( NetSocketError::HandshakeTimeout );
			return sockOk<SessionState>( st );
		} );
}

[[nodiscard]] inline auto rekeySessionEffect() {
	return engine::fx::defer<uint32_t, NetSocketError, NetSessionService>(
		[]( const NetSessionService& svc ) -> NetSocketResult<uint32_t> {
			if ( svc.endpoint == nullptr )
				return sockErr<uint32_t>( NetSocketError::NotInitialized );
			auto res = svc.endpoint->initiateRekey( svc.nowMs );
			if ( !res )
				return sockErr<uint32_t>( res.error() );
			return sockOk<uint32_t>( svc.endpoint->txEpoch() );
		} );
}

[[nodiscard]] inline auto prepareReconnectEffect() {
	return engine::fx::defer<SessionState, NetSocketError, NetSessionService>(
		[]( const NetSessionService& svc ) -> NetSocketResult<SessionState> {
			if ( svc.endpoint == nullptr )
				return sockErr<SessionState>( NetSocketError::NotInitialized );
			auto res = svc.endpoint->prepareForReconnect( svc.nowMs );
			if ( !res )
				return sockErr<SessionState>( res.error() );
			return sockOk<SessionState>( svc.endpoint->state() );
		} );
}

[[nodiscard]] inline auto
reconnectNoiseEffect( SocketAddress remoteAddr,
					  std::optional<std::array<uint8_t, kX25519KeyBytes>> pinnedRemoteStatic = std::nullopt ) {
	return prepareReconnectEffect().andThen( [remoteAddr, pinnedRemoteStatic]( const SessionState& ) {
		return connectNoiseEffect( remoteAddr, pinnedRemoteStatic );
	} );
}

[[nodiscard]] inline auto teardownSessionEffect( bool keepSocketOpen = false ) {
	return engine::fx::defer<engine::fx::Unit, NetSocketError, NetSessionService>(
		[keepSocketOpen]( const NetSessionService& svc ) -> NetSocketResult<engine::fx::Unit> {
			if ( svc.endpoint == nullptr )
				return sockErrUnit( NetSocketError::NotInitialized );
			return keepSocketOpen ? svc.endpoint->disconnectAndKeepSocket( svc.nowMs )
								  : svc.endpoint->close( svc.nowMs );
		} );
}

// Resource-safe deterministic bracket: acquire -> use -> guaranteed authenticated teardown.
template <class AcqEffect, class UseFn>
[[nodiscard]] inline auto withSessionBracket( AcqEffect acquire, UseFn useFn, bool keepSocketOpen = false ) {
	return engine::fx::bracket(
		std::move( acquire ), std::move( useFn ),
		[keepSocketOpen]( const typename AcqEffect::Value&, const NetSessionService& svc ) {
			(void)teardownSessionEffect( keepSocketOpen ).run( svc );
		} );
}

// ============================================================================
// 8. Coarse Typed EventBus Events & SystemScheduler / kqueue Event-Driven Driver
//    (Never 1 event per byte/sample; wakes on kqueue readiness or exact deadline,
//     sleeps cleanly via TickOutcome::sleepUntilEvent() when idle, 0 hot allocs)
// ============================================================================

struct NetPeerConnectedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t endpointId = 0u;
	uint32_t localSessionId = 0u;
	uint32_t remoteSessionId = 0u;
	uint32_t keyEpoch = 0u;
	uint16_t remotePort = 0u;
	uint8_t addressFamily = 0u; // 4 = IPv4, 6 = IPv6
	uint8_t pattern = 0u;		// 0 = XX, 1 = IK
	std::array<uint8_t, kX25519KeyBytes> remoteStaticPublicKey{};
	std::array<uint8_t, kHashBytes> handshakeHash{};
};
static_assert( std::is_trivially_copyable_v<NetPeerConnectedEvent> );

struct NetPeerRekeyedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t endpointId = 0u;
	uint32_t localSessionId = 0u;
	uint32_t previousEpoch = 0u;
	uint32_t currentEpoch = 0u;
	uint64_t rekeysCompleted = 0ull;
};
static_assert( std::is_trivially_copyable_v<NetPeerRekeyedEvent> );

// Coarse per-tick batch delivery notification (AT MOST 1 event per tick per endpoint).
struct NetPayloadBatchReceivedEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t endpointId = 0u;
	uint32_t localSessionId = 0u;
	uint32_t appPayloadCount = 0u;
	uint32_t frontierPacketCount = 0u;
	uint32_t rollbackPacketCount = 0u;
	uint32_t totalBytesReceived = 0u;
	uint32_t keyEpoch = 0u;
	uint32_t reserved = 0u;
};
static_assert( std::is_trivially_copyable_v<NetPayloadBatchReceivedEvent> );

struct NetPeerDisconnectedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t endpointId = 0u;
	uint32_t localSessionId = 0u;
	uint32_t remoteSessionId = 0u;
	uint8_t reason = 0u; // NetDisconnectReason
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<NetPeerDisconnectedEvent> );

using NetSessionEventContract = engine::tick::DomainContract<
	engine::tick::Emits<NetPeerConnectedEvent, NetPeerRekeyedEvent, NetPayloadBatchReceivedEvent,
						NetPeerDisconnectedEvent>,
	engine::tick::Consumes<>>;

class NetSessionSchedulerDriver {
	NetSessionEndpoint* endpoint_ = nullptr;
	uint32_t endpointId_ = 0u;
	engine::events::DomainId domainId_ = 0u;

	SessionState lastObservedState_ = SessionState::Disconnected;
	bool wasEstablished_ = false;
	uint32_t lastObservedEpoch_ = 0u;
	uint64_t lastObservedRekeys_ = 0ull;
	uint64_t lastObservedAppDelivered_ = 0ull;
	uint64_t lastObservedFrontierDelivered_ = 0ull;
	uint64_t lastObservedRollbackDelivered_ = 0ull;
	uint64_t lastObservedBytesRecv_ = 0ull;
	uint32_t lastObservedLocalSid_ = 0u;
	uint32_t lastObservedRemoteSid_ = 0u;

	uint64_t kqueueWakes_ = 0ull;
	uint64_t deadlineTicks_ = 0ull;
	uint64_t sleepReturns_ = 0ull;

	[[nodiscard]] engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	executeScheduledTick( const engine::tick::TickEnv& env ) noexcept {
		using namespace engine::tick;
		const auto& clock = env.template get<TickClockView>();
		const auto& eventRt = env.template get<engine::events::EventRuntime>();
		if ( endpoint_ == nullptr )
			return engine::fx::Result<TickOutcome, TickError>::failure(
				TickError::domainFault( clock.domain, uint32_t( NetSocketError::NotInitialized ) ) );

		if ( !clock.wokenByEvent )
			++deadlineTicks_;

		const double nowMs = static_cast<double>( clock.simTimeNs ) * 1e-6;
		if ( endpoint_->rawSocket().isOpen() ) {
			auto polled = endpoint_->pollIo( nowMs, 0u );
			if ( !polled )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::domainFault( clock.domain, uint32_t( polled.error() ) ) );
			if ( endpoint_->isFrontierTransportInitialized() &&
				 ( endpoint_->state() == SessionState::Established ||
				   endpoint_->state() == SessionState::Rekeying ) ) {
				(void)endpoint_->pumpFrontierTransport( nowMs );
			}
		} else {
			endpoint_->tick( nowMs );
		}

		const SessionState currState = endpoint_->state();
		const auto& tel = endpoint_->telemetry();
		const bool isNowEstablished = ( currState == SessionState::Established || currState == SessionState::Rekeying );
		const bool sessionReplaced = wasEstablished_ && isNowEstablished &&
									 ( endpoint_->localSessionId() != lastObservedLocalSid_ ||
									   endpoint_->remoteSessionId() != lastObservedRemoteSid_ );

		// 1. Emit NetPeerDisconnectedEvent on drop, close, or session replacement.
		if ( sessionReplaced || ( wasEstablished_ && !isNowEstablished ) ||
			 ( lastObservedState_ != SessionState::Closed && currState == SessionState::Closed ) ) {
			NetPeerDisconnectedEvent ev{};
			ev.endpointId = endpointId_;
			ev.localSessionId = lastObservedLocalSid_;
			ev.remoteSessionId = lastObservedRemoteSid_;
			ev.reason = static_cast<uint8_t>( endpoint_->lastDisconnectReason() );
			auto emitRes = engine::events::emit<NetPeerDisconnectedEvent>( ev ).run( eventRt );
			if ( !emitRes )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( emitRes.error(), clock.domain ) );
			wasEstablished_ = false;
		}

		// 2. Emit NetPeerConnectedEvent on transition into Established.
		if ( !wasEstablished_ && isNowEstablished ) {
			NetPeerConnectedEvent ev{};
			ev.endpointId = endpointId_;
			ev.localSessionId = endpoint_->localSessionId();
			ev.remoteSessionId = endpoint_->remoteSessionId();
			ev.keyEpoch = endpoint_->txEpoch();
			ev.remotePort = endpoint_->peerAddress().port();
			ev.addressFamily = endpoint_->peerAddress().isIpv6() ? 6u : ( endpoint_->peerAddress().isIpv4() ? 4u : 0u );
			ev.pattern = static_cast<uint8_t>( endpoint_->pattern() );
			ev.remoteStaticPublicKey = endpoint_->remoteStaticPublicKey();
			ev.handshakeHash = endpoint_->handshakeHash();
			auto emitRes = engine::events::emit<NetPeerConnectedEvent>( ev ).run( eventRt );
			if ( !emitRes )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( emitRes.error(), clock.domain ) );
			wasEstablished_ = true;
			lastObservedEpoch_ = endpoint_->txEpoch();
			lastObservedRekeys_ = tel.rekeysCompleted;
			lastObservedLocalSid_ = endpoint_->localSessionId();
			lastObservedRemoteSid_ = endpoint_->remoteSessionId();
		}

		// 3. Emit NetPeerRekeyedEvent whenever live key rotation completes.
		if ( tel.rekeysCompleted > lastObservedRekeys_ ) {
			NetPeerRekeyedEvent ev{};
			ev.endpointId = endpointId_;
			ev.localSessionId = endpoint_->localSessionId();
			ev.previousEpoch = lastObservedEpoch_;
			ev.currentEpoch = endpoint_->txEpoch();
			ev.rekeysCompleted = tel.rekeysCompleted;
			auto emitRes = engine::events::emit<NetPeerRekeyedEvent>( ev ).run( eventRt );
			if ( !emitRes )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( emitRes.error(), clock.domain ) );
			lastObservedEpoch_ = endpoint_->txEpoch();
			lastObservedRekeys_ = tel.rekeysCompleted;
		}

		// 4. Emit AT MOST ONE coarse NetPayloadBatchReceivedEvent per tick.
		const uint64_t deltaApp =
			( tel.appPayloadsDelivered >= lastObservedAppDelivered_ )
				? ( tel.appPayloadsDelivered - lastObservedAppDelivered_ )
				: tel.appPayloadsDelivered;
		const uint64_t deltaFrontier =
			( tel.frontierPacketsDelivered >= lastObservedFrontierDelivered_ )
				? ( tel.frontierPacketsDelivered - lastObservedFrontierDelivered_ )
				: tel.frontierPacketsDelivered;
		const uint64_t deltaRollback =
			( tel.rollbackPacketsDelivered >= lastObservedRollbackDelivered_ )
				? ( tel.rollbackPacketsDelivered - lastObservedRollbackDelivered_ )
				: tel.rollbackPacketsDelivered;
		const uint64_t deltaBytes =
			( tel.bytesReceived >= lastObservedBytesRecv_ )
				? ( tel.bytesReceived - lastObservedBytesRecv_ )
				: tel.bytesReceived;
		if ( deltaApp > 0ull || deltaFrontier > 0ull || deltaRollback > 0ull ) {
			NetPayloadBatchReceivedEvent ev{};
			ev.endpointId = endpointId_;
			ev.localSessionId = endpoint_->localSessionId();
			ev.appPayloadCount = static_cast<uint32_t>( deltaApp );
			ev.frontierPacketCount = static_cast<uint32_t>( deltaFrontier );
			ev.rollbackPacketCount = static_cast<uint32_t>( deltaRollback );
			ev.totalBytesReceived = static_cast<uint32_t>( deltaBytes );
			ev.keyEpoch = endpoint_->rxEpoch();
			auto emitRes = engine::events::emit<NetPayloadBatchReceivedEvent>( ev ).run( eventRt );
			if ( !emitRes )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( emitRes.error(), clock.domain ) );
			lastObservedAppDelivered_ = tel.appPayloadsDelivered;
			lastObservedFrontierDelivered_ = tel.frontierPacketsDelivered;
			lastObservedRollbackDelivered_ = tel.rollbackPacketsDelivered;
			lastObservedBytesRecv_ = tel.bytesReceived;
		}

		lastObservedState_ = currState;

		const SimTimeNs nextNs = endpoint_->nextScheduledDeadlineNs( clock.simTimeNs );
		if ( nextNs == kNeverNs ) {
			++sleepReturns_;
			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
		}
		return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::wakeAt( nextNs ) );
	}

public:
	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<NetPeerConnectedEvent>();
		bus.registerEvent<NetPeerRekeyedEvent>();
		bus.registerEvent<NetPayloadBatchReceivedEvent>();
		bus.registerEvent<NetPeerDisconnectedEvent>();
	}

	void registerWithScheduler( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
								engine::events::DomainId domainId, uint32_t endpointId, NetSessionEndpoint* endpoint,
								std::string_view domainName = "NetSessionIO", uint16_t priority = 50u ) {
		domainId = scheduler.resolveApplicationDomain( domainName, domainId );
		endpoint_ = endpoint;
		endpointId_ = endpointId;
		domainId_ = domainId;
		syncObservedBaseline();
		kqueueWakes_ = 0ull;
		deadlineTicks_ = 0ull;
		sleepReturns_ = 0ull;

		registerEvents( bus );

		engine::tick::DomainConfig cfg{};
		cfg.id = domainId;
		cfg.name = domainName;
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.maxCatchUpSteps = 8u;
		cfg.priority = priority;
		cfg.startAsleep = true;
		cfg.parallelSafe = false;
		scheduler.registerEffectDomain( cfg, makeTickEffect() );
	}

	void syncObservedBaseline() noexcept {
		if ( endpoint_ == nullptr )
			return;
		const auto& tel = endpoint_->telemetry();
		lastObservedState_ = endpoint_->state();
		wasEstablished_ =
			( lastObservedState_ == SessionState::Established || lastObservedState_ == SessionState::Rekeying );
		lastObservedEpoch_ = endpoint_->txEpoch();
		lastObservedRekeys_ = tel.rekeysCompleted;
		lastObservedAppDelivered_ = tel.appPayloadsDelivered;
		lastObservedFrontierDelivered_ = tel.frontierPacketsDelivered;
		lastObservedRollbackDelivered_ = tel.rollbackPacketsDelivered;
		lastObservedBytesRecv_ = tel.bytesReceived;
		lastObservedLocalSid_ = endpoint_->localSessionId();
		lastObservedRemoteSid_ = endpoint_->remoteSessionId();
	}

	[[nodiscard]] engine::tick::TickEffect makeTickEffect() {
		return engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
			[this]( const engine::tick::TickEnv& env )
				-> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
				return executeScheduledTick( env );
			} );
	}

	// Sleeps in OS kernel kqueue up to `kqueueTimeoutMs` and wakes the scheduler domain ONLY when
	// socket readiness arrives (zero busy-wait polling, zero steady-state allocs).
	[[nodiscard]] bool wakeIfSocketReady( engine::tick::SystemScheduler& scheduler, uint32_t kqueueTimeoutMs ) {
		if ( endpoint_ == nullptr || !endpoint_->rawSocket().isOpen() )
			return false;
		auto ready = endpoint_->waitKqueueReadiness( kqueueTimeoutMs );
		if ( ready && ready.value() ) {
			++kqueueWakes_;
			scheduler.wake( domainId_, scheduler.nowNs() );
			return true;
		}
		return false;
	}

	void wakeNow( engine::tick::SystemScheduler& scheduler ) { scheduler.wake( domainId_, scheduler.nowNs() ); }

	[[nodiscard]] engine::events::DomainId domainId() const noexcept { return domainId_; }
	[[nodiscard]] uint64_t kqueueWakes() const noexcept { return kqueueWakes_; }
	[[nodiscard]] uint64_t deadlineTicks() const noexcept { return deadlineTicks_; }
	[[nodiscard]] uint64_t sleepReturns() const noexcept { return sleepReturns_; }
};

// ============================================================================
// 9. Direct Live Bridges for Ordinary ECS Delta Replication & GGPO Rollback
//    over Live IPv4/IPv6 Noise_XX UDP (0 Pre-Shared Keys, 0 Steady-State Allocs)
// ============================================================================

struct LiveDeltaReplicationTelemetry {
	uint64_t snapshotsSent = 0ull;
	uint64_t snapshotsDecoded = 0ull;
	uint64_t baselineAcksSent = 0ull;
	uint64_t baselineAcksReceived = 0ull;
	uint64_t keyframeFallbacks = 0ull;
	uint64_t unknownBaselineDrops = 0ull;
	uint64_t staleSnapshotsIgnored = 0ull;
	uint64_t unreliableQueueDrops = 0ull;
	uint64_t totalSnapshotBytesSent = 0ull;
};

// Connects NetSessionEndpoint directly to engine::network::frontier::EncryptedDeltaReplication
// (AuthenticatedTransport + DeltaSnapshotQuantizer + SpatialRelevancyLod) over live UDP.
class LiveDeltaReplicationBridge {
	static constexpr uint8_t kChannelKeyframeReliable = 0u;
	static constexpr uint8_t kChannelBaselineAckReliable = 1u;
	static constexpr uint8_t kChannelDeltaUnreliable = 2u;

	engine::network::frontier::EncryptedDeltaReplicationConfig cfg_{};
	engine::network::frontier::AuthenticatedTransport transport_{};
	engine::network::frontier::DeltaSnapshotQuantizer quantizer_{};
	engine::network::frontier::SpatialRelevancyLod relevancy_{};
	NetSessionEndpoint* endpoint_ = nullptr;

	std::vector<uint8_t> dirtyMasks_{};
	std::vector<uint32_t> encodedSlots_{};
	std::vector<uint8_t> snapshotScratch_{};
	std::array<uint8_t, 8> ackScratch_{};

	uint32_t lastAckedBaselineTick_ = 0u;
	bool hasAckedBaseline_ = false;
	uint32_t lastDecodedTick_ = 0u;
	bool hasDecodedSnapshot_ = false;
	double lastReliableKeyframeMs_ = -1e18;
	bool initialized_ = false;

	LiveDeltaReplicationTelemetry telemetry_{};

public:
	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	init( const engine::network::frontier::EncryptedDeltaReplicationConfig& cfg, NetSessionEndpoint* endpoint ) {
		using namespace engine::network::frontier;
		if ( endpoint == nullptr || cfg.transport.channelCount < 3u )
			return sockErrUnit( NetSocketError::InvalidArgument );

		cfg_ = cfg;
		endpoint_ = endpoint;
		if ( !quantizer_.init( cfg.quantization, cfg.replication ) )
			return sockErrUnit( NetSocketError::FrontierInitFailed );
		if ( !relevancy_.init( cfg.replication ) )
			return sockErrUnit( NetSocketError::FrontierInitFailed );

		std::vector<ChannelMode> modes( cfg.transport.channelCount, ChannelMode::UnreliableUnsequenced );
		modes[kChannelKeyframeReliable] = ChannelMode::ReliableOrdered;
		modes[kChannelBaselineAckReliable] = ChannelMode::ReliableOrdered;
		modes[kChannelDeltaUnreliable] = ChannelMode::UnreliableUnsequenced;

		if ( auto attachRes = endpoint_->attachFrontierTransport( &transport_, cfg.transport, modes ); !attachRes )
			return attachRes;

		dirtyMasks_.assign( cfg.replication.maxEntities, 0u );
		encodedSlots_.assign( cfg.replication.maxEntities, 0u );
		snapshotScratch_.assign( cfg.transport.maxPacketBytes, 0u );
		resetBaselineTracking();
		telemetry_ = LiveDeltaReplicationTelemetry{};
		initialized_ = true;
		return sockOkUnit();
	}

	// Zero-allocation baseline reset for clean reconnects (triggers fresh keyframe on next tick).
	void resetBaselineTracking() noexcept {
		lastAckedBaselineTick_ = 0u;
		hasAckedBaseline_ = false;
		lastDecodedTick_ = 0u;
		hasDecodedSnapshot_ = false;
		lastReliableKeyframeMs_ = -1e18;
	}

	void pollBaselineAcks() noexcept {
		if ( !initialized_ || !endpoint_->isFrontierTransportInitialized() )
			return;
		size_t outLen = 0u;
		while ( transport_.pollDeliveredMessage( kChannelBaselineAckReliable, ackScratch_, outLen ) ) {
			if ( outLen == 4u ) {
				const uint32_t ackTick = engine::network::frontier::crypto::loadLe32( ackScratch_.data() );
				if ( !hasAckedBaseline_ || ackTick > lastAckedBaselineTick_ ) {
					lastAckedBaselineTick_ = ackTick;
					hasAckedBaseline_ = true;
				}
				++telemetry_.baselineAcksReceived;
			}
		}
	}

	// Server-side: encodes prioritized delta (or automatic keyframe fallback under loss/reconnect)
	// and transmits over live Noise_XX UDP (0 steady-state heap allocations).
	[[nodiscard]] NetSocketResult<engine::network::frontier::SnapshotEncodeResult>
	sendEntityDeltaTick( double nowMs, uint32_t currentTick, const engine::network::frontier::RelevancyViewer& viewer,
						 std::span<const engine::network::frontier::ReplicatedEntityState> entities,
						 size_t maxBytesOverride = 0u, bool forceReliableKeyframe = false ) noexcept {
		using namespace engine::network::frontier;
		if ( !initialized_ || !endpoint_->isFrontierTransportInitialized() )
			return sockErr<SnapshotEncodeResult>( NetSocketError::NotInitialized );

		pollBaselineAcks();

		bool useBaseline = !forceReliableKeyframe && hasAckedBaseline_;
		if ( useBaseline && ( currentTick <= lastAckedBaselineTick_ ||
							  ( currentTick - lastAckedBaselineTick_ ) >= cfg_.replication.baselineHistoryTicks ) ) {
			useBaseline = false;
			++telemetry_.keyframeFallbacks;
		}

		const size_t maxTransportMsg = transport_.maxMessagePayloadBytes();
		const size_t desiredMax =
			( maxBytesOverride > 0u ) ? maxBytesOverride : size_t( cfg_.replication.bandwidthBudgetBytesPerTick );
		const size_t budgetBytes = std::min( desiredMax, std::min( maxTransportMsg, snapshotScratch_.size() ) );
		if ( budgetBytes < 16u )
			return sockErr<SnapshotEncodeResult>( NetSocketError::BufferTooSmall );

		const size_t count = std::min( entities.size(), dirtyMasks_.size() );
		quantizer_.computeAllDirtyMasks( lastAckedBaselineTick_, useBaseline, entities.subspan( 0u, count ),
										 std::span<uint8_t>( dirtyMasks_.data(), count ) );
		const auto ranked = relevancy_.accumulateAndRank( viewer, entities.subspan( 0u, count ),
														  std::span<const uint8_t>( dirtyMasks_.data(), count ) );

		auto encRes = quantizer_.encodeDeltaSnapshot( currentTick, lastAckedBaselineTick_, useBaseline,
													  entities.subspan( 0u, count ), ranked, budgetBytes,
													  snapshotScratch_, encodedSlots_ );
		if ( !encRes )
			return sockErr<SnapshotEncodeResult>( NetSocketError::FrontierInitFailed );

		const SnapshotEncodeResult res = encRes.value();
		if ( res.entitiesEncoded > 0u ) {
			relevancy_.markSent( std::span<const uint32_t>( encodedSlots_.data(), res.entitiesEncoded ), currentTick );
		}

		// Send at most 1 reliable ordered keyframe per 250ms while awaiting baseline ACK; use
		// unreliable channel for intermediate snapshots so reliable send windows stay bounded under loss.
		const bool sendReliable =
			!useBaseline && ( forceReliableKeyframe || ( nowMs - lastReliableKeyframeMs_ ) >= 250.0 );
		const uint8_t channel = sendReliable ? kChannelKeyframeReliable : kChannelDeltaUnreliable;
		const auto payloadSpan = std::span<const uint8_t>( snapshotScratch_.data(), res.bytesWritten );
		auto enq = transport_.enqueueMessage( channel, payloadSpan );
		if ( enq ) {
			if ( sendReliable )
				lastReliableKeyframeMs_ = nowMs;
		} else if ( sendReliable ) {
			if ( !transport_.enqueueMessage( kChannelDeltaUnreliable, payloadSpan ) )
				++telemetry_.unreliableQueueDrops;
		} else {
			++telemetry_.unreliableQueueDrops;
		}

		auto pumped = endpoint_->pumpFrontierTransport( nowMs );
		if ( !pumped )
			return sockErr<SnapshotEncodeResult>( pumped.error() );

		++telemetry_.snapshotsSent;
		telemetry_.totalSnapshotBytesSent += res.bytesWritten;
		return sockOk<SnapshotEncodeResult>( res );
	}

	// Client-side: drains keyframes & deltas from live UDP, decodes into ioEntities (ignoring stale
	// reordered snapshots so entity states never regress backwards), and emits baseline ACKs.
	[[nodiscard]] NetSocketResult<uint32_t>
	pollAndApplyDeltas( double nowMs, std::span<engine::network::frontier::ReplicatedEntityState> ioEntities ) noexcept {
		if ( !initialized_ || !endpoint_->isFrontierTransportInitialized() )
			return sockErr<uint32_t>( NetSocketError::NotInitialized );

		uint32_t applied = 0u;
		bool sendAck = false;

		auto drainChannel = [&]( uint8_t ch ) noexcept {
			size_t outLen = 0u;
			while ( transport_.pollDeliveredMessage( ch, snapshotScratch_, outLen ) ) {
				if ( outLen >= 4u ) {
					const uint32_t pktTick = engine::network::frontier::crypto::loadLe32( snapshotScratch_.data() );
					if ( hasDecodedSnapshot_ && pktTick <= lastDecodedTick_ ) {
						++telemetry_.staleSnapshotsIgnored;
						continue;
					}
				}
				auto decRes = quantizer_.decodeDeltaSnapshot(
					std::span<const uint8_t>( snapshotScratch_.data(), outLen ), ioEntities );
				if ( decRes ) {
					lastDecodedTick_ = decRes.value().tick;
					hasDecodedSnapshot_ = true;
					sendAck = true;
					++telemetry_.snapshotsDecoded;
					++applied;
				} else if ( decRes.error() == engine::network::frontier::NetFrontierError::UnknownBaselineTick ) {
					++telemetry_.unknownBaselineDrops;
				}
			}
		};

		drainChannel( kChannelKeyframeReliable );
		drainChannel( kChannelDeltaUnreliable );

		if ( sendAck ) {
			engine::network::frontier::crypto::storeLe32( ackScratch_.data(), lastDecodedTick_ );
			if ( transport_.enqueueMessage( kChannelBaselineAckReliable,
											std::span<const uint8_t>( ackScratch_.data(), 4u ) ) ) {
				++telemetry_.baselineAcksSent;
			}
		}
		// Always pump Frontier transport so SACK ACKs flow back promptly under packet loss.
		(void)endpoint_->pumpFrontierTransport( nowMs );
		return sockOk<uint32_t>( applied );
	}

	[[nodiscard]] engine::network::frontier::AuthenticatedTransport& transport() noexcept { return transport_; }
	[[nodiscard]] const engine::network::frontier::AuthenticatedTransport& transport() const noexcept {
		return transport_;
	}
	[[nodiscard]] uint32_t lastAckedBaselineTick() const noexcept { return lastAckedBaselineTick_; }
	[[nodiscard]] bool hasAckedBaseline() const noexcept { return hasAckedBaseline_; }
	[[nodiscard]] uint32_t lastDecodedTick() const noexcept { return lastDecodedTick_; }
	[[nodiscard]] const LiveDeltaReplicationTelemetry& telemetry() const noexcept { return telemetry_; }
};

struct LiveRollbackBridgeTelemetry {
	uint64_t packetsSent = 0ull;
	uint64_t packetsIngested = 0ull;
	uint64_t malformedPacketsRejected = 0ull;
	uint64_t outOfWindowPacketsIgnored = 0ull;
	uint64_t desyncErrors = 0ull;
};

// Connects NetSessionEndpoint directly to engine::network::frontier::GgpoRollbackEngine
// over live encrypted IPv4/IPv6 Noise_XX UDP with compact zero-alloc wire framing.
template <class StateT, class InputT, size_t MaxBundle = 32u> class LiveRollbackSessionBridge {
	static_assert( std::is_trivially_copyable_v<StateT>, "StateT must be trivially copyable" );
	static_assert( std::is_trivially_copyable_v<InputT>, "InputT must be trivially copyable" );
	static constexpr size_t kWireHeaderBytes = 64u;
	static constexpr size_t kMaxWireBytes = kWireHeaderBytes + MaxBundle * sizeof( InputT );

	engine::network::frontier::GgpoRollbackEngine<StateT, InputT> engine_{};
	NetSessionEndpoint* endpoint_ = nullptr;
	engine::network::frontier::GgpoInputPacket<InputT, MaxBundle> scratchOutPkt_{};
	engine::network::frontier::GgpoInputPacket<InputT, MaxBundle> scratchInPkt_{};
	std::array<uint8_t, kMaxWireBytes> scratchWireTx_{};
	std::array<uint8_t, kMaxWireBytes> scratchWireRx_{};
	LiveRollbackBridgeTelemetry telemetry_{};
	bool initialized_ = false;

	[[nodiscard]] static size_t
	serializePacket( const engine::network::frontier::GgpoInputPacket<InputT, MaxBundle>& pkt,
					 std::span<uint8_t> outBuf ) noexcept {
		using engine::network::frontier::crypto::storeLe16;
		using engine::network::frontier::crypto::storeLe32;
		using engine::network::frontier::crypto::storeLe64;
		const size_t bodyBytes = size_t( pkt.inputCount ) * sizeof( InputT );
		const size_t totalBytes = kWireHeaderBytes + bodyBytes;
		if ( pkt.inputCount > MaxBundle || totalBytes > outBuf.size() )
			return 0u;

		storeLe32( outBuf.data() + 0u, pkt.senderPlayer );
		storeLe32( outBuf.data() + 4u, static_cast<uint32_t>( pkt.senderCurrentFrame ) );
		storeLe32( outBuf.data() + 8u, static_cast<uint32_t>( pkt.ackRemoteFrame ) );
		storeLe32( outBuf.data() + 12u, static_cast<uint32_t>( pkt.firstInputFrame ) );
		storeLe16( outBuf.data() + 16u, pkt.inputCount );
		outBuf[18] = pkt.latestConfirmedChecksum.valid ? 1u : 0u;
		outBuf[19] = pkt.latestConfirmedChecksum.hasSha256 ? 1u : 0u;
		storeLe32( outBuf.data() + 20u, static_cast<uint32_t>( pkt.latestConfirmedChecksum.frame ) );
		storeLe64( outBuf.data() + 24u, pkt.latestConfirmedChecksum.fnv64 );
		std::memcpy( outBuf.data() + 32u, pkt.latestConfirmedChecksum.sha256.bytes.data(), 32u );
		if ( bodyBytes > 0u )
			std::memcpy( outBuf.data() + kWireHeaderBytes, pkt.inputs.data(), bodyBytes );
		return totalBytes;
	}

	[[nodiscard]] static bool
	deserializePacket( std::span<const uint8_t> wire,
					   engine::network::frontier::GgpoInputPacket<InputT, MaxBundle>& outPkt ) noexcept {
		using engine::network::frontier::crypto::loadLe16;
		using engine::network::frontier::crypto::loadLe32;
		using engine::network::frontier::crypto::loadLe64;
		if ( wire.size() < kWireHeaderBytes )
			return false;

		outPkt = engine::network::frontier::GgpoInputPacket<InputT, MaxBundle>{};
		outPkt.senderPlayer = loadLe32( wire.data() + 0u );
		outPkt.senderCurrentFrame = static_cast<int32_t>( loadLe32( wire.data() + 4u ) );
		outPkt.ackRemoteFrame = static_cast<int32_t>( loadLe32( wire.data() + 8u ) );
		outPkt.firstInputFrame = static_cast<int32_t>( loadLe32( wire.data() + 12u ) );
		outPkt.inputCount = loadLe16( wire.data() + 16u );
		const uint8_t chkValid = wire[18];
		const uint8_t chkHasSha = wire[19];
		if ( outPkt.inputCount > MaxBundle || chkValid > 1u || chkHasSha > 1u )
			return false;

		const size_t expectedBytes = kWireHeaderBytes + size_t( outPkt.inputCount ) * sizeof( InputT );
		if ( wire.size() != expectedBytes )
			return false;

		outPkt.latestConfirmedChecksum.valid = ( chkValid != 0u );
		outPkt.latestConfirmedChecksum.hasSha256 = ( chkHasSha != 0u );
		outPkt.latestConfirmedChecksum.frame = static_cast<int32_t>( loadLe32( wire.data() + 20u ) );
		outPkt.latestConfirmedChecksum.fnv64 = loadLe64( wire.data() + 24u );
		std::memcpy( outPkt.latestConfirmedChecksum.sha256.bytes.data(), wire.data() + 32u, 32u );
		if ( outPkt.inputCount > 0u )
			std::memcpy( outPkt.inputs.data(), wire.data() + kWireHeaderBytes,
						 size_t( outPkt.inputCount ) * sizeof( InputT ) );
		return true;
	}

public:
	[[nodiscard]] NetSocketResult<engine::fx::Unit>
	init( const engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig& cfg, uint32_t localPlayerIdx,
		  uint32_t playerCount, const StateT& initialState, NetSessionEndpoint* endpoint ) {
		if ( endpoint == nullptr )
			return sockErrUnit( NetSocketError::InvalidArgument );
		auto res = engine_.initialize( cfg, localPlayerIdx, playerCount, initialState );
		if ( !res )
			return sockErrUnit( NetSocketError::FrontierInitFailed );
		endpoint_ = endpoint;
		telemetry_ = LiveRollbackBridgeTelemetry{};
		initialized_ = true;
		return sockOkUnit();
	}

	[[nodiscard]] NetSocketResult<size_t> sendInputBundle( uint32_t targetPeerIdx, double nowMs ) noexcept {
		if ( !initialized_ || endpoint_ == nullptr )
			return sockErr<size_t>( NetSocketError::NotInitialized );
		auto built = engine_.template buildOutgoingPacket<MaxBundle>( targetPeerIdx, scratchOutPkt_ );
		if ( !built )
			return sockErr<size_t>( NetSocketError::FrontierInitFailed );
		const size_t wireLen = serializePacket( scratchOutPkt_, scratchWireTx_ );
		if ( wireLen == 0u )
			return sockErr<size_t>( NetSocketError::BufferTooSmall );
		auto sent = endpoint_->sendRollbackPayload( std::span<const uint8_t>( scratchWireTx_.data(), wireLen ), nowMs );
		if ( !sent )
			return sockErr<size_t>( sent.error() );
		++telemetry_.packetsSent;
		return sockOk<size_t>( wireLen );
	}

	[[nodiscard]] NetSocketResult<uint32_t> pollAndIngestPackets() noexcept {
		if ( !initialized_ || endpoint_ == nullptr )
			return sockErr<uint32_t>( NetSocketError::NotInitialized );
		uint32_t ingested = 0u;
		size_t rxLen = 0u;
		while ( endpoint_->pollRollbackPayload( scratchWireRx_, rxLen ) ) {
			if ( !deserializePacket( std::span<const uint8_t>( scratchWireRx_.data(), rxLen ), scratchInPkt_ ) ) {
				++telemetry_.malformedPacketsRejected;
				continue;
			}
			auto st = engine_.template ingestIncomingPacket<MaxBundle>( scratchInPkt_ );
			if ( st ) {
				++telemetry_.packetsIngested;
				++ingested;
			} else if ( st.error() == engine::network::frontier::RollbackStreamingError::FrameOutOfWindow ) {
				++telemetry_.outOfWindowPacketsIgnored;
			} else if ( st.error() == engine::network::frontier::RollbackStreamingError::DesyncDetected ) {
				++telemetry_.desyncErrors;
				return sockErr<uint32_t>( NetSocketError::FrontierInitFailed );
			}
		}
		return sockOk<uint32_t>( ingested );
	}

	// Submits local input, ingests received remote bundles, runs deterministic rollback/resimulation
	// if needed, and sends the updated redundant input bundle + checksum over live Noise_XX UDP.
	template <class SimStepFn>
	[[nodiscard]] NetSocketResult<bool> stepAndSyncFrame( const InputT& localInput, uint32_t targetPeerIdx,
														  double nowMs, SimStepFn&& simStep ) {
		if ( !initialized_ || endpoint_ == nullptr )
			return sockErr<bool>( NetSocketError::NotInitialized );

		if ( auto ing = pollAndIngestPackets(); !ing )
			return sockErr<bool>( ing.error() );

		// Respect GGPO rollback window bound under heavy loss: keep sending bundles while waiting.
		if ( engine_.mustWaitForRemoteInput() ) {
			auto rb = engine_.resimulateIfNeeded( simStep );
			if ( !rb ) {
				if ( rb.error() == engine::network::frontier::RollbackStreamingError::DesyncDetected )
					++telemetry_.desyncErrors;
				return sockErr<bool>( NetSocketError::FrontierInitFailed );
			}
			(void)sendInputBundle( targetPeerIdx, nowMs );
			return sockOk<bool>( false );
		}

		if ( !engine_.submitLocalInput( localInput ) )
			return sockErr<bool>( NetSocketError::FrontierInitFailed );

		auto adv = engine_.advanceFrame( std::forward<SimStepFn>( simStep ) );
		if ( !adv ) {
			if ( adv.error() == engine::network::frontier::RollbackStreamingError::DesyncDetected )
				++telemetry_.desyncErrors;
			return sockErr<bool>( NetSocketError::FrontierInitFailed );
		}

		if ( auto sent = sendInputBundle( targetPeerIdx, nowMs ); !sent )
			return sockErr<bool>( sent.error() );

		return sockOk<bool>( true );
	}

	// Ingests any trailing remote input bundles and runs resimulation + checksum verification
	// without advancing local frame (useful for clean convergence after final simulated frame).
	template <class SimStepFn> [[nodiscard]] NetSocketResult<uint32_t> flushResimulation( SimStepFn&& simStep ) {
		if ( !initialized_ || endpoint_ == nullptr )
			return sockErr<uint32_t>( NetSocketError::NotInitialized );
		if ( auto ing = pollAndIngestPackets(); !ing )
			return sockErr<uint32_t>( ing.error() );
		auto rb = engine_.resimulateIfNeeded( std::forward<SimStepFn>( simStep ) );
		if ( !rb ) {
			if ( rb.error() == engine::network::frontier::RollbackStreamingError::DesyncDetected )
				++telemetry_.desyncErrors;
			return sockErr<uint32_t>( NetSocketError::FrontierInitFailed );
		}
		return sockOk<uint32_t>( rb.value() );
	}

	[[nodiscard]] engine::network::frontier::GgpoRollbackEngine<StateT, InputT>& engine() noexcept { return engine_; }
	[[nodiscard]] const engine::network::frontier::GgpoRollbackEngine<StateT, InputT>& engine() const noexcept {
		return engine_;
	}
	[[nodiscard]] const LiveRollbackBridgeTelemetry& telemetry() const noexcept { return telemetry_; }
};

} // namespace engine::network

#endif // ORRA_ENGINE_NETWORK_SOCKET_TRANSPORT_AND_HANDSHAKE_HPP
