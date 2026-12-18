// OrraMetal Engine — Socket Transport, X25519 ECDH, HKDF-SHA256 & Noise Handshake Proof Test
//
// Pure C++20 (-std=c++20 -Wall -Wextra -Werror), zero third-party crypto or networking libs:
//   1. Strict mirrored JSON config loading ("Network/SocketTransportAndHandshake"),
//      upward overrides without hard-cap clipping, and strict negative controls.
//   2. Official RFC 7748 X25519 Section 5.2 & Section 6.1 test vectors (Test Vector 1,
//      Test Vector 2, 1-iteration & 1,000-iteration iterated vectors, Alice/Bob ECDH)
//      — BIT-EXACT, 0 heap allocations.
//   3. Official RFC 5869 HKDF-SHA256 Test Case 1 (PRK + OKM) — BIT-EXACT, 0 heap allocs.
//   4. Low-order Curve25519 public key rejection (12 canonical + non-canonical points).
//   5. Standalone Noise_XX & Noise_IK handshakes + MITM / 1-bit ciphertext tamper rejection.
//   6. Full live loopback IPv4 (127.0.0.1:0) AND IPv6 ([::1]:0) POSIX BSD UDP + kqueue
//      sessions over real OS kernel sockets:
//        - Stateless HMAC-SHA256 anti-amplification cookie challenge (< 1x amplification)
//          + tampered / wrong-port spoofed / expired cookie rejection
//        - Live Noise_XX 3-way mutual authentication + tampered handshake / MITM pinning rejection
//        - 1,000 bidirectional encrypted payloads (2,000 total datagrams), byte-exact delivery,
//          wire replay rejection, 1-bit tamper rejection, live automatic mid-session Rekey
//          with 0 dropped packets, 0 steady-state heap allocations, forward-secret old-epoch
//          expiry, MTU fragmentation/reassembly, and authenticated CloseNotify
//   7. Automatic Frontier AuthenticatedTransport integration over live Noise-established UDP
//      (0 pre-shared static keys, 0 steady-state heap allocations).
//   8. Direct-steered Event- & Effect-Driven lifecycle (`engine::fx::Effect`, `withSessionBracket`,
//      `SystemScheduler`, `EventBus`, `KqueueReactor`): sleep-when-idle, kqueue wake, coarse
//      per-tick batching (1 event for 12 payloads), scheduled deadline time-rekey, manual
//      `rekeySessionEffect`, authenticated teardown, and 0 steady-state heap allocations.
//   9. Full End-to-End Two-Endpoint Live Loopback Suite (BOTH IPv4 127.0.0.1:0 AND IPv6 [::1]:0)
//      running BOTH Ordinary ECS Delta Replication (`LiveDeltaReplicationBridge`) AND Deterministic
//      GGPO Rollback (`LiveRollbackSessionBridge`) over the SAME live Noise_XX UDP session through
//      a real-UDP impairment proxy (15% loss + jitter/reordering), with live mid-session Rekey,
//      bidirectional identity pinning + rogue unpinned peer rejection, reconnect after drop,
//      authenticated teardown, and 0 steady-state heap allocations!

#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Network/SocketTransportAndHandshake.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Global Heap Allocation Counter (Proves 0 Steady-State Heap Allocations)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz, std::align_val_t al ) {
	return ::operator new( sz, al );
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::network;
using namespace engine::network::crypto;

uint32_t gChecksPassed = 0u;

void require( bool cond, std::string_view msg ) {
	if ( !cond ) {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		throw std::runtime_error( "SocketTransportAndHandshakeTest FAILED: " + std::string( msg ) );
	}
	++gChecksPassed;
}

struct AllocScope {
	AllocScope() noexcept {
		gAllocCount.store( 0u, std::memory_order_seq_cst );
		gTrackAllocs.store( true, std::memory_order_seq_cst );
	}
	~AllocScope() noexcept { gTrackAllocs.store( false, std::memory_order_seq_cst ); }
	[[nodiscard]] uint64_t count() const noexcept { return gAllocCount.load( std::memory_order_seq_cst ); }
};

std::vector<uint8_t> hexToBytes( std::string_view hex ) {
	std::vector<uint8_t> out;
	auto nibble = []( char c ) -> int {
		if ( c >= '0' && c <= '9' )
			return c - '0';
		if ( c >= 'a' && c <= 'f' )
			return 10 + ( c - 'a' );
		if ( c >= 'A' && c <= 'F' )
			return 10 + ( c - 'A' );
		return -1;
	};
	int hi = -1;
	for ( const char ch : hex ) {
		const int v = nibble( ch );
		if ( v < 0 )
			continue;
		if ( hi < 0 ) {
			hi = v;
		} else {
			out.push_back( static_cast<uint8_t>( ( hi << 4 ) | v ) );
			hi = -1;
		}
	}
	return out;
}

std::array<uint8_t, 32> hexToArray32( std::string_view hex ) {
	const auto vec = hexToBytes( hex );
	require( vec.size() == 32u, "hexToArray32 expects exactly 32 bytes" );
	std::array<uint8_t, 32> out{};
	std::memcpy( out.data(), vec.data(), 32u );
	return out;
}

// ============================================================================
// Proof 1: Strict Mirrored JSON Config, Upward Overrides & Negative Controls
// ============================================================================
SocketTransportAndHandshakeConfig testStrictConfigAndOverrides() {
	ConfigRegistry registry;
	auto cfgPtrRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( registry );
	require( bool( cfgPtrRes ),
			 "Load mirrored socket_transport_and_handshake_config.json: " +
				 ( cfgPtrRes ? std::string{} : cfgPtrRes.error().format() ) );

	// Verify universal ConfigBootstrap concept compatibility.
	auto cfgCopyRes = engine::core::loadConfig<SocketTransportAndHandshakeConfig>( registry );
	require( bool( cfgCopyRes ), "ConfigBootstrap loadConfig<SocketTransportAndHandshakeConfig> succeeded" );

	const SocketTransportAndHandshakeConfig& cfg = *cfgPtrRes.value();
	require( cfg.socket.maxDatagramBytes == 1400u, "default max_datagram_bytes == 1400" );
	require( cfg.socket.mtuPayloadBytes == 1200u, "default mtu_payload_bytes == 1200" );
	require( cfg.socket.txRingCapacity == 512u && cfg.socket.rxRingCapacity == 512u, "default rings == 512" );
	require( cfg.fragmentation.maxMessageBytes == 65536u, "default max_message_bytes == 65536" );
	require( cfg.handshake.requireCookieChallenge, "default require_cookie_challenge == true" );
	require( cfg.session.antiReplayWindowBits == 64u, "default anti_replay_window_bits == 64" );

	// Upward overrides (proves zero arbitrary hardcoded ceilings!)
	{
		ConfigRegistry upReg;
		upReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"socket": { "tx_ring_capacity": 2048, "rx_ring_capacity": 2048, "kqueue_max_events": 256 },
			"fragmentation": { "max_message_bytes": 131072, "reassembly_slot_count": 64 },
			"session": { "rekey_after_packets": 128, "max_sessions": 512 }
		})" );
		auto upRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( upReg );
		require( bool( upRes ), "upward override loads cleanly" );
		const auto& up = *upRes.value();
		require( up.socket.txRingCapacity == 2048u && up.socket.rxRingCapacity == 2048u &&
					 up.socket.kqueueMaxEvents == 256u,
				 "upward socket overrides applied verbatim" );
		require( up.fragmentation.maxMessageBytes == 131072u && up.fragmentation.reassemblySlotCount == 64u,
				 "upward fragmentation overrides applied verbatim" );
		require( up.session.rekeyAfterPackets == 128ull && up.session.maxSessions == 512u,
				 "upward session overrides applied verbatim" );
	}

	// Negative control 1: unknown / misspelled key
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"socket": { "tx_ring_capcity": 512 }
		})" );
		auto badRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( badReg );
		require( !badRes && badRes.error().code == ConfigErrorCode::UnknownKey,
				 "misspelled key MUST fail with UnknownKey" );
	}

	// Negative control 2: schema_version mismatch
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"schema_version": 2
		})" );
		auto badRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( badReg );
		require( !badRes && badRes.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "wrong schema_version MUST fail with SchemaVersionMismatch" );
	}

	// Negative control 3: mtu_payload_bytes > max_datagram_bytes
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"socket": { "max_datagram_bytes": 1000, "mtu_payload_bytes": 1200 }
		})" );
		auto badRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( badReg );
		require( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
				 "mtu_payload_bytes > max_datagram_bytes MUST fail with RangeViolation" );
	}

	// Negative control 4: cookie_secret_rotation_ms < cookie_lifetime_ms
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"handshake": { "cookie_lifetime_ms": 20000.0, "cookie_secret_rotation_ms": 5000.0 }
		})" );
		auto badRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( badReg );
		require( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
				 "cookie_secret_rotation_ms < cookie_lifetime_ms MUST fail with RangeViolation" );
	}

	// Negative control 5: anti_replay_window_bits out of [1, 64]
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/SocketTransportAndHandshake", R"({
			"session": { "anti_replay_window_bits": 65 }
		})" );
		auto badRes = SocketTransportAndHandshakeConfig::loadDefaultConfig( badReg );
		require( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
				 "anti_replay_window_bits > 64 MUST fail with RangeViolation" );
	}

	// Negative control 6: missing required object section
	{
		auto parsed = parseConfigJson( R"({ "schema_version": 1 })", "inline_missing_sections.json" );
		require( bool( parsed ), "inline minimal JSON parses" );
		auto badCfg = SocketTransportAndHandshakeConfig::fromConfig( parsed.value().asObject(),
																	 "inline_missing_sections.json" );
		require( !badCfg && badCfg.error().code == ConfigErrorCode::MissingRequiredKey,
				 "missing required sections MUST fail with MissingRequiredKey" );
	}

	std::printf( "[PASS] 1. Strict Mirrored JSON Config, Upward Overrides & Negative Controls\n" );
	return cfg;
}

// ============================================================================
// Proof 2: Official RFC 7748 X25519 Test Vectors & Low-Order Key Rejection
// ============================================================================
void testRfc7748X25519AndLowOrderRejection() {
	// 2A. RFC 7748 §5.2 Test Vector 1
	{
		const auto k = hexToArray32( "a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4" );
		const auto u = hexToArray32( "e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c" );
		const auto expected = hexToArray32( "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552" );
		std::array<uint8_t, 32> actual{};
		{
			AllocScope scope;
			actual = x25519Raw( k, u );
			require( scope.count() == 0u, "x25519Raw performs 0 heap allocations" );
		}
		require( actual == expected, "RFC 7748 §5.2 Test Vector 1 bit-exact match" );
	}

	// 2B. RFC 7748 §5.2 Test Vector 2
	{
		const auto k = hexToArray32( "4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d" );
		const auto u = hexToArray32( "e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493" );
		const auto expected = hexToArray32( "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957" );
		const auto actual = x25519Raw( k, u );
		require( actual == expected, "RFC 7748 §5.2 Test Vector 2 bit-exact match" );
	}

	// 2C. RFC 7748 §5.2 Iterated Test Vectors (1 iteration & 1,000 iterations)
	{
		std::array<uint8_t, 32> k = kX25519BasePoint;
		std::array<uint8_t, 32> u = kX25519BasePoint;
		const auto expected1 = hexToArray32( "422c8e7a6227d7bca1350b3e2bb7279f7897b87bb6854b783c60e80311ae3079" );
		const auto expected1000 = hexToArray32( "684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51" );

		{
			AllocScope scope;
			for ( uint32_t iter = 1u; iter <= 1000u; ++iter ) {
				const auto oldK = k;
				k = x25519Raw( k, u );
				u = oldK;
				if ( iter == 1u )
					require( k == expected1, "RFC 7748 §5.2 1-iteration vector bit-exact match" );
			}
			require( scope.count() == 0u, "1,000 X25519 iterations perform 0 heap allocations" );
		}
		require( k == expected1000, "RFC 7748 §5.2 1,000-iteration vector bit-exact match" );
	}

	// 2D. RFC 7748 §6.1 Diffie-Hellman Test Vector (Alice & Bob)
	{
		const auto alicePriv = hexToArray32( "77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a" );
		const auto expectedAlicePub =
			hexToArray32( "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a" );
		const auto bobPriv = hexToArray32( "5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb" );
		const auto expectedBobPub =
			hexToArray32( "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f" );
		const auto expectedShared =
			hexToArray32( "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742" );

		const auto alicePub = x25519Base( alicePriv );
		const auto bobPub = x25519Base( bobPriv );
		require( alicePub == expectedAlicePub, "RFC 7748 §6.1 Alice public key bit-exact match" );
		require( bobPub == expectedBobPub, "RFC 7748 §6.1 Bob public key bit-exact match" );

		std::array<uint8_t, 32> sharedAB{};
		std::array<uint8_t, 32> sharedBA{};
		require( x25519( alicePriv, bobPub, sharedAB ), "Alice->Bob X25519 succeeded" );
		require( x25519( bobPriv, alicePub, sharedBA ), "Bob->Alice X25519 succeeded" );
		require( sharedAB == expectedShared && sharedBA == expectedShared,
				 "RFC 7748 §6.1 Alice/Bob shared secret bit-exact match" );
	}

	// 2E. Low-Order Curve25519 Public Key Rejection (All 12 small-subgroup / non-canonical points)
	{
		const auto scalar = hexToArray32( "77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a" );
		const std::array<std::string_view, 12> lowOrderHex = {
			"0000000000000000000000000000000000000000000000000000000000000000",
			"0100000000000000000000000000000000000000000000000000000000000000",
			"e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800",
			"5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157",
			"ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
			"edffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
			"eeffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
			"0000000000000000000000000000000000000000000000000000000000000080",
			"0100000000000000000000000000000000000000000000000000000000000080",
			"ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",
			"edffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",
			"eeffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",
		};
		for ( const auto hex : lowOrderHex ) {
			const auto pt = hexToArray32( hex );
			std::array<uint8_t, 32> shared{};
			shared.fill( 0xAAu );
			require( !x25519( scalar, pt, shared ), "Low-order Curve25519 point MUST be rejected" );
			require( constantTimeIsAllZero( shared.data(), shared.size() ),
					 "Rejected low-order X25519 MUST zero output buffer" );
		}
	}

	std::printf( "[PASS] 2. RFC 7748 X25519 Test Vectors (TV1, TV2, 1000-iter, §6.1 DH) + 12 Low-Order Rejections\n" );
}

// ============================================================================
// Proof 3: Official RFC 5869 HKDF-SHA256 Test Case 1 (BIT-EXACT)
// ============================================================================
void testRfc5869HkdfSha256() {
	const auto ikm = hexToBytes( "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b" );
	const auto salt = hexToBytes( "000102030405060708090a0b0c" );
	const auto info = hexToBytes( "f0f1f2f3f4f5f6f7f8f9" );
	const auto expectedPrk = hexToArray32( "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5" );
	const auto expectedOkm = hexToBytes( "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf"
										 "34007208d5b887185865" );
	require( expectedOkm.size() == 42u, "RFC 5869 Test Case 1 OKM length == 42" );

	std::array<uint8_t, 32> prk{};
	std::array<uint8_t, 42> okm{};
	bool expandOk = false;
	{
		AllocScope scope;
		prk = hkdfExtract( salt, ikm );
		expandOk = hkdfExpand( prk, info, okm );
		require( scope.count() == 0u, "HKDF-SHA256 extract+expand performs 0 heap allocations" );
	}
	require( prk == expectedPrk, "RFC 5869 Appendix A.1 PRK bit-exact match" );
	require( expandOk, "RFC 5869 Appendix A.1 hkdfExpand succeeded" );
	require( std::memcmp( okm.data(), expectedOkm.data(), 42u ) == 0,
			 "RFC 5869 Appendix A.1 OKM bit-exact match" );

	// Negative control: L > 255 * 32 MUST be rejected cleanly.
	std::vector<uint8_t> oversize( 255u * 32u + 1u, 0u );
	require( !hkdfExpand( prk, info, oversize ), "HKDF-Expand rejects output > 255*HashLen" );

	// Empty salt equivalence check (RFC 5869 §2.2: empty salt == 32 zero bytes).
	std::array<uint8_t, 32> zeroSalt{};
	require( hkdfExtract( {}, ikm ) == hkdfExtract( zeroSalt, ikm ),
			 "RFC 5869 §2.2 empty salt equals HashLen zeros" );

	std::printf( "[PASS] 3. RFC 5869 HKDF-SHA256 Test Case 1 (PRK + 42-byte OKM bit-exact, 0 allocs)\n" );
}

// ============================================================================
// Proof 4: Standalone Noise_XX & Noise_IK + MITM / Tamper Rejection
// ============================================================================
void testStandaloneNoisePatterns() {
	const auto initStatic = generateX25519Keypair();
	const auto respStatic = generateX25519Keypair();
	const uint8_t prologue[] = { 'O', 'R', 'R', 'A', '-', 'N', 'O', 'I', 'S', 'E', '-', 'T', 'E', 'S', 'T' };

	// 4A. Noise_XX full 3-message handshake (0 heap allocations)
	{
		NoiseHandshakeState initiator;
		NoiseHandshakeState responder;
		std::array<uint8_t, 256> msgBuf{};
		std::array<uint8_t, 128> plainBuf{};
		const uint8_t p0[] = { 1, 2, 3, 4 };
		const uint8_t p1[] = { 5, 6, 7, 8, 9 };
		const uint8_t p2[] = { 10, 11, 12 };

		NoiseTransportKeys initKeys{};
		NoiseTransportKeys respKeys{};
		{
			AllocScope scope;
			require( bool( initiator.initialize( NoisePattern::XX, NoiseRole::Initiator, initStatic, prologue ) ),
					 "init Noise_XX initiator" );
			require( bool( responder.initialize( NoisePattern::XX, NoiseRole::Responder, respStatic, prologue ) ),
					 "init Noise_XX responder" );

			auto m0 = initiator.writeMessage( p0, msgBuf );
			require( bool( m0 ), "Noise_XX write msg 0" );
			auto r0 = responder.readMessage( std::span<const uint8_t>( msgBuf.data(), m0.value() ), plainBuf );
			require( bool( r0 ) && r0.value() == sizeof( p0 ) &&
						 std::memcmp( plainBuf.data(), p0, sizeof( p0 ) ) == 0,
					 "Noise_XX read msg 0" );

			auto m1 = responder.writeMessage( p1, msgBuf );
			require( bool( m1 ), "Noise_XX write msg 1" );
			auto r1 = initiator.readMessage( std::span<const uint8_t>( msgBuf.data(), m1.value() ), plainBuf );
			require( bool( r1 ) && r1.value() == sizeof( p1 ) &&
						 std::memcmp( plainBuf.data(), p1, sizeof( p1 ) ) == 0,
					 "Noise_XX read msg 1" );

			auto m2 = initiator.writeMessage( p2, msgBuf );
			require( bool( m2 ), "Noise_XX write msg 2" );
			auto r2 = responder.readMessage( std::span<const uint8_t>( msgBuf.data(), m2.value() ), plainBuf );
			require( bool( r2 ) && r2.value() == sizeof( p2 ) &&
						 std::memcmp( plainBuf.data(), p2, sizeof( p2 ) ) == 0,
					 "Noise_XX read msg 2" );

			auto sInit = initiator.split();
			auto sResp = responder.split();
			require( bool( sInit ) && bool( sResp ), "Noise_XX split" );
			initKeys = sInit.value();
			respKeys = sResp.value();
			require( scope.count() == 0u, "Full Noise_XX handshake performs 0 heap allocations" );
		}

		require( initKeys.txKey == respKeys.rxKey && initKeys.rxKey == respKeys.txKey,
				 "Noise_XX derived directional keys match symmetrically" );
		require( initKeys.txKey != initKeys.rxKey, "Noise_XX txKey != rxKey" );
		require( initKeys.handshakeHash == respKeys.handshakeHash, "Noise_XX handshake hash identical" );
		require( initKeys.hasRemoteStatic && initKeys.remoteStaticPublicKey == respStatic.publicKey,
				 "Noise_XX initiator authenticated responder static key" );
		require( respKeys.hasRemoteStatic && respKeys.remoteStaticPublicKey == initStatic.publicKey,
				 "Noise_XX responder authenticated initiator static key" );
	}

	// 4B. Noise_IK 2-message handshake + wrong responder static rejection
	{
		NoiseHandshakeState initiator;
		NoiseHandshakeState responder;
		std::array<uint8_t, 256> msgBuf{};
		std::array<uint8_t, 128> plainBuf{};
		const uint8_t p0[] = { 'I', 'K', '0' };
		const uint8_t p1[] = { 'I', 'K', '1' };

		require( bool( initiator.initialize( NoisePattern::IK, NoiseRole::Initiator, initStatic, prologue,
											 respStatic.publicKey ) ),
				 "init Noise_IK initiator" );
		require( bool( responder.initialize( NoisePattern::IK, NoiseRole::Responder, respStatic, prologue ) ),
				 "init Noise_IK responder" );

		auto m0 = initiator.writeMessage( p0, msgBuf );
		require( bool( m0 ), "Noise_IK write msg 0" );
		auto r0 = responder.readMessage( std::span<const uint8_t>( msgBuf.data(), m0.value() ), plainBuf );
		require( bool( r0 ) && r0.value() == sizeof( p0 ), "Noise_IK read msg 0" );

		auto m1 = responder.writeMessage( p1, msgBuf );
		require( bool( m1 ), "Noise_IK write msg 1" );
		auto r1 = initiator.readMessage( std::span<const uint8_t>( msgBuf.data(), m1.value() ), plainBuf );
		require( bool( r1 ) && r1.value() == sizeof( p1 ), "Noise_IK read msg 1" );

		auto sInit = initiator.split();
		auto sResp = responder.split();
		require( bool( sInit ) && bool( sResp ), "Noise_IK split" );
		require( sInit.value().txKey == sResp.value().rxKey && sInit.value().rxKey == sResp.value().txKey &&
					 sInit.value().handshakeHash == sResp.value().handshakeHash,
				 "Noise_IK directional keys and transcript hash match" );

		// Wrong responder static key -> Msg 0 MUST fail AEAD on responder!
		const auto wrongRespStatic = generateX25519Keypair();
		NoiseHandshakeState badInit;
		NoiseHandshakeState realResp;
		require( bool( badInit.initialize( NoisePattern::IK, NoiseRole::Initiator, initStatic, prologue,
										   wrongRespStatic.publicKey ) ),
				 "init Noise_IK wrong responder static" );
		require( bool( realResp.initialize( NoisePattern::IK, NoiseRole::Responder, respStatic, prologue ) ),
				 "init Noise_IK real responder" );
		auto badM0 = badInit.writeMessage( p0, msgBuf );
		require( bool( badM0 ), "Noise_IK bad msg 0 built" );
		auto badR0 = realResp.readMessage( std::span<const uint8_t>( msgBuf.data(), badM0.value() ), plainBuf );
		require( !badR0 && badR0.error() == NetSocketError::AuthTagMismatch,
				 "Noise_IK rejects mismatched responder static key" );
	}

	// 4C. Tampered Noise_XX ciphertext & MITM ephemeral substitution rejection
	{
		NoiseHandshakeState initiator;
		NoiseHandshakeState responder;
		std::array<uint8_t, 256> msgBuf{};
		std::array<uint8_t, 128> plainBuf{};
		require( bool( initiator.initialize( NoisePattern::XX, NoiseRole::Initiator, initStatic, prologue ) ),
				 "init tamper XX initiator" );
		require( bool( responder.initialize( NoisePattern::XX, NoiseRole::Responder, respStatic, prologue ) ),
				 "init tamper XX responder" );

		auto m0 = initiator.writeMessage( {}, msgBuf );
		require( bool( m0 ), "tamper XX msg 0" );
		require( bool( responder.readMessage( std::span<const uint8_t>( msgBuf.data(), m0.value() ), plainBuf ) ),
				 "tamper XX read msg 0" );

		auto m1 = responder.writeMessage( {}, msgBuf );
		require( bool( m1 ), "tamper XX msg 1" );

		// Flip 1 bit in encrypted responder static key -> MUST fail & leave initiator state intact!
		msgBuf[40] ^= 0x01u;
		auto badR1 = initiator.readMessage( std::span<const uint8_t>( msgBuf.data(), m1.value() ), plainBuf );
		require( !badR1 && badR1.error() == NetSocketError::AuthTagMismatch,
				 "Noise_XX rejects 1-bit tampered Msg 1 ciphertext" );
		// Restore bit -> initiator MUST still accept authentic Msg 1 (atomic rollback proven!).
		msgBuf[40] ^= 0x01u;
		require( bool( initiator.readMessage( std::span<const uint8_t>( msgBuf.data(), m1.value() ), plainBuf ) ),
				 "Noise_XX initiator recovers cleanly after rejected tampered Msg 1" );

		auto m2 = initiator.writeMessage( {}, msgBuf );
		require( bool( m2 ), "tamper XX msg 2" );
		msgBuf[m2.value() - 1u] ^= 0x80u;
		auto badR2 = responder.readMessage( std::span<const uint8_t>( msgBuf.data(), m2.value() ), plainBuf );
		require( !badR2 && badR2.error() == NetSocketError::AuthTagMismatch,
				 "Noise_XX rejects 1-bit tampered Msg 2 tag" );

		// Low-order ephemeral key in Msg 0 MUST be rejected!
		NoiseHandshakeState lowResp;
		require( bool( lowResp.initialize( NoisePattern::XX, NoiseRole::Responder, respStatic, prologue ) ),
				 "init low-order responder" );
		std::array<uint8_t, 32> zeroEph{};
		auto lowRes = lowResp.readMessage( zeroEph, plainBuf );
		require( !lowRes && lowRes.error() == NetSocketError::LowOrderPublicKey,
				 "Noise_XX rejects all-zero ephemeral key in Msg 0" );

		// Noise §4.2 CipherState::rekey() deterministic rotation & round-trip verification
		NoiseCipherState csA;
		NoiseCipherState csB;
		const auto baseKey = hexToArray32( "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef" );
		csA.initializeKey( baseKey );
		csB.initializeKey( baseKey );
		csA.rekey();
		csB.rekey();
		require( csA.key() == csB.key() && csA.key() != baseKey,
				 "NoiseCipherState::rekey() rotates deterministically away from previous key" );

		// SocketAddress IPv4 & IPv6 parser + invalid address negative control
		auto parsedV4 = SocketAddress::parse( "127.0.0.1", 7777u );
		auto parsedV6 = SocketAddress::parse( "::1", 7778u );
		auto parsedBad = SocketAddress::parse( "not-a-valid-ip", 7779u );
		require( bool( parsedV4 ) && parsedV4.value() == SocketAddress::loopbackV4( 7777u ),
				 "SocketAddress::parse IPv4 loopback exact" );
		require( bool( parsedV6 ) && parsedV6.value() == SocketAddress::loopbackV6( 7778u ),
				 "SocketAddress::parse IPv6 loopback exact" );
		require( !parsedBad && parsedBad.error() == NetSocketError::InvalidAddress,
				 "SocketAddress::parse rejects malformed IP string" );
	}

	std::printf( "[PASS] 4. Standalone Noise_XX & Noise_IK Handshakes + Tamper / MITM / Low-Order Rejections\n" );
}

// ============================================================================
// Proof 5: Live Loopback IPv4 & IPv6 POSIX UDP + kqueue + Cookie + Noise + Rekey
// ============================================================================
void runLiveLoopbackSessionSuite( const SocketTransportAndHandshakeConfig& baseCfg, bool useIpv6 ) {
	const char* familyLabel = useIpv6 ? "IPv6 [::1]:0" : "IPv4 127.0.0.1:0";
	auto makeBindAddr = [&]() noexcept -> SocketAddress {
		return useIpv6 ? SocketAddress::loopbackV6( 0u ) : SocketAddress::loopbackV4( 0u );
	};

	// Configure realistic live rekey threshold so 1,000 bidirectional packets trigger multiple live rekeys!
	SocketTransportAndHandshakeConfig cfg = baseCfg;
	cfg.session.rekeyAfterPackets = 200ull;
	cfg.session.previousEpochGraceMs = 500.0;
	cfg.handshake.requireCookieChallenge = true;

	const auto serverStatic = generateX25519Keypair();
	const auto clientStatic = generateX25519Keypair();
	const uint8_t prologue[] = { 'O', 'R', 'R', 'A', '-', 'U', 'D', 'P', '-', 'V', '1' };

	double nowMs = 1000.0;

	NetSessionEndpoint server;
	require( bool( server.init( cfg, NoiseRole::Responder, serverStatic, NoisePattern::XX, prologue, nowMs ) ),
			 "init live server endpoint" );
	auto srvAddrRes = server.bind( makeBindAddr() );
	require( bool( srvAddrRes ), "bind live server UDP socket" );
	const SocketAddress serverAddr = srvAddrRes.value();
	require( serverAddr.port() != 0u && ( useIpv6 ? serverAddr.isIpv6() : serverAddr.isIpv4() ),
			 "server bound to real OS ephemeral loopback port with exact address family" );

	// 5A. Anti-Amplification Stateless Cookie Challenge + Spoofed / Tampered / Expired Cookie Rejection
	{
		UdpSocket rogue1;
		auto r1Bind = rogue1.openAndBind( makeBindAddr(), cfg.socket );
		require( bool( r1Bind ), "bind rogue1 UDP socket" );
		UdpSocket rogue2;
		auto r2Bind = rogue2.openAndBind( makeBindAddr(), cfg.socket );
		require( bool( r2Bind ), "bind rogue2 UDP socket" );

		// Build un-cookied HandshakeInit (16 + 40 + 32 = 88 bytes).
		const uint32_t rogueSid = 0x13572468u;
		const auto rogueEph = generateX25519Keypair();
		std::array<uint8_t, kCommonHeaderBytes + kCookieWireBytes + kX25519KeyBytes> initPkt{};
		engine::network::frontier::crypto::storeLe16( initPkt.data() + 0u, kSocketWireMagic );
		initPkt[2] = kSocketWireVersion;
		initPkt[3] = static_cast<uint8_t>( WireMsgType::HandshakeInit );
		initPkt[4] = 0u; // no cookie
		engine::network::frontier::crypto::storeLe16( initPkt.data() + 6u,
													  static_cast<uint16_t>( kCookieWireBytes + kX25519KeyBytes ) );
		engine::network::frontier::crypto::storeLe32( initPkt.data() + 8u, 0u );
		engine::network::frontier::crypto::storeLe32( initPkt.data() + 12u, rogueSid );
		std::memcpy( initPkt.data() + kCommonHeaderBytes + kCookieWireBytes, rogueEph.publicKey.data(), 32u );

		require( bool( rogue1.sendTo( initPkt, serverAddr ) ), "rogue1 sends un-cookied ClientHello" );
		require( bool( server.pollIo( nowMs, 20u ) ), "server polls kqueue for ClientHello" );
		require( server.telemetry().cookieChallengesSent == 1ull, "server issued stateless CookieChallenge" );
		require( server.state() == SessionState::Disconnected,
				 "stateless CookieChallenge MUST allocate 0 session state" );

		// Receive CookieChallenge on rogue1 and verify anti-amplification (< ClientHello size!).
		std::array<uint8_t, 256> challengeBuf{};
		SocketAddress challengeFrom{};
		size_t challengeLen = 0u;
		for ( int attempt = 0; attempt < 20; ++attempt ) {
			auto rx = rogue1.recvFrom( challengeBuf, challengeFrom );
			if ( rx ) {
				challengeLen = rx.value();
				break;
			}
			(void)server.pollIo( nowMs, 1u );
		}
		require( challengeLen == kCommonHeaderBytes + kCookieWireBytes, "CookieChallenge is 56 bytes" );
		require( challengeFrom == serverAddr, "CookieChallenge originated from live server address" );
		require( challengeLen < initPkt.size(),
				 "Anti-amplification invariant: CookieChallenge (56 B) < ClientHello (88 B)" );
		require( challengeBuf[3] == static_cast<uint8_t>( WireMsgType::CookieChallenge ),
				 "received CookieChallenge wire type" );

		// 1-bit tampered cookie MAC -> MUST reject!
		auto badCookieInit = initPkt;
		badCookieInit[4] = kWireFlagHasCookie;
		std::memcpy( badCookieInit.data() + kCommonHeaderBytes, challengeBuf.data() + kCommonHeaderBytes,
					 kCookieWireBytes );
		badCookieInit[kCommonHeaderBytes + 20u] ^= 0x01u;
		require( bool( rogue1.sendTo( badCookieInit, serverAddr ) ), "rogue1 sends 1-bit tampered cookie" );
		require( bool( server.pollIo( nowMs, 20u ) ), "server polls tampered cookie" );
		require( server.telemetry().cookieRejects == 1ull && server.state() == SessionState::Disconnected,
				 "server MUST reject 1-bit tampered cookie" );

		// Spoofed-port replay: send UNMODIFIED valid cookie from rogue2 (different source port!) -> MUST reject!
		auto spoofedPortInit = initPkt;
		spoofedPortInit[4] = kWireFlagHasCookie;
		std::memcpy( spoofedPortInit.data() + kCommonHeaderBytes, challengeBuf.data() + kCommonHeaderBytes,
					 kCookieWireBytes );
		require( bool( rogue2.sendTo( spoofedPortInit, serverAddr ) ), "rogue2 replays cookie from spoofed port" );
		require( bool( server.pollIo( nowMs, 20u ) ), "server polls spoofed-port cookie" );
		require( server.telemetry().cookieRejects == 2ull && server.state() == SessionState::Disconnected,
				 "server MUST reject valid cookie replayed from different IP/port" );

		// Expired cookie timestamp -> MUST reject!
		auto expiredInit = spoofedPortInit;
		engine::network::frontier::crypto::storeLe64( expiredInit.data() + kCommonHeaderBytes, 1ull );
		require( bool( rogue1.sendTo( expiredInit, serverAddr ) ), "rogue1 sends expired cookie" );
		require( bool( server.pollIo( nowMs, 20u ) ), "server polls expired cookie" );
		require( server.telemetry().cookieRejects == 3ull && server.state() == SessionState::Disconnected,
				 "server MUST reject expired cookie" );
	}

	// 5B. Live MITM Static Key-Substitution Rejection over Real Loopback UDP
	{
		const auto mitmStatic = generateX25519Keypair();
		NetSessionEndpoint mitmServer;
		NetSessionEndpoint pinnedClient;
		require( bool( mitmServer.init( cfg, NoiseRole::Responder, mitmStatic, NoisePattern::XX, prologue, nowMs ) ),
				 "init MITM server" );
		auto mitmAddrRes = mitmServer.bind( makeBindAddr() );
		require( bool( mitmAddrRes ), "bind MITM server" );

		require( bool( pinnedClient.init( cfg, NoiseRole::Initiator, clientStatic, NoisePattern::XX, prologue,
										  nowMs ) ),
				 "init pinned client" );
		require( bool( pinnedClient.bind( makeBindAddr() ) ), "bind pinned client" );
		// Client pins the authentic server's static public key, NOT mitmStatic!
		require( bool( pinnedClient.connect( mitmAddrRes.value(), nowMs, {}, serverStatic.publicKey ) ),
				 "pinnedClient connects to MITM server" );

		for ( int step = 0; step < 8; ++step ) {
			(void)mitmServer.pollIo( nowMs, 5u );
			(void)pinnedClient.pollIo( nowMs, 5u );
		}
		require( pinnedClient.telemetry().handshakeAuthFailures >= 1ull,
				 "pinned client MUST reject MITM server with mismatched static public key" );
		require( pinnedClient.state() != SessionState::Established,
				 "MITM connection MUST NOT reach Established state" );
	}

	// 5C. Live Tampered HandshakeResp Injection + Atomic Recovery into Authentic Noise_XX Establishment
	NetSessionEndpoint client;
	require( bool( client.init( cfg, NoiseRole::Initiator, clientStatic, NoisePattern::XX, prologue, nowMs ) ),
			 "init live client endpoint" );
	auto cliAddrRes = client.bind( makeBindAddr() );
	require( bool( cliAddrRes ), "bind live client UDP socket" );

	const uint8_t hsHello[] = { 'O', 'R', 'R', 'A', '-', 'H', 'E', 'L', 'L', 'O' };
	require( bool( client.connect( serverAddr, nowMs, hsHello, serverStatic.publicKey ) ),
			 "client initiates Noise_XX handshake with pinned server static key" );
	require( client.state() == SessionState::CookieWait, "client enters CookieWait" );

	// Step 1: Server receives ClientHello -> issues CookieChallenge
	require( bool( server.pollIo( nowMs, 20u ) ), "server handles ClientHello" );
	require( server.telemetry().cookieChallengesSent == 2ull, "server sent CookieChallenge to real client" );

	// Step 2: Client receives CookieChallenge -> sends ClientHello+Cookie, transitions to Handshaking
	require( bool( client.pollIo( nowMs, 20u ) ), "client handles CookieChallenge" );
	require( client.state() == SessionState::Handshaking, "client transitioned CookieWait -> Handshaking" );

	// Step 3: Inject a 1-bit-tampered HandshakeResp directly from server's socket BEFORE authentic response!
	{
		std::array<uint8_t, kCommonHeaderBytes + 96u> forgedResp{};
		engine::network::frontier::crypto::storeLe16( forgedResp.data() + 0u, kSocketWireMagic );
		forgedResp[2] = kSocketWireVersion;
		forgedResp[3] = static_cast<uint8_t>( WireMsgType::HandshakeResp );
		forgedResp[4] = 0u;
		engine::network::frontier::crypto::storeLe16( forgedResp.data() + 6u, 96u );
		engine::network::frontier::crypto::storeLe32( forgedResp.data() + 8u, client.localSessionId() );
		engine::network::frontier::crypto::storeLe32( forgedResp.data() + 12u, 0xCAFEBABEu );
		for ( size_t i = kCommonHeaderBytes; i < forgedResp.size(); ++i )
			forgedResp[i] = static_cast<uint8_t>( i * 13u + 7u );

		require( bool( server.rawSocket().sendTo( forgedResp, client.localAddress() ) ),
				 "inject forged HandshakeResp over real UDP" );
		require( bool( client.pollIo( nowMs, 20u ) ), "client polls forged HandshakeResp" );
		require( client.telemetry().handshakeAuthFailures == 1ull,
				 "client MUST reject tampered HandshakeResp ciphertext" );
		require( client.state() == SessionState::Handshaking,
				 "client remains cleanly in Handshaking after tampered HandshakeResp" );
	}

	// Step 4: Complete authentic Noise_XX 3-way handshake!
	for ( int step = 0; step < 12; ++step ) {
		if ( client.state() == SessionState::Established && server.state() == SessionState::Established )
			break;
		(void)server.pollIo( nowMs, 10u );
		(void)client.pollIo( nowMs, 10u );
	}
	require( client.state() == SessionState::Established && server.state() == SessionState::Established,
			 "both client and server reached Established via Noise_XX over real UDP + kqueue" );
	require( server.telemetry().cookiesAccepted == 1ull, "server accepted valid cookie" );
	require( client.handshakeHash() == server.handshakeHash(), "client and server share identical handshakeHash" );
	require( client.txKey() == server.rxKey() && client.rxKey() == server.txKey(),
			 "client and server share symmetric directional ChaCha20-Poly1305 keys" );
	require( client.txKey() != client.rxKey(), "directional sendKey != recvKey" );
	require( client.hasRemoteStaticPublicKey() && client.remoteStaticPublicKey() == serverStatic.publicKey,
			 "client verified server static identity" );
	require( server.hasRemoteStaticPublicKey() && server.remoteStaticPublicKey() == clientStatic.publicKey,
			 "server verified client static identity" );
	require( server.receivedHandshakePayload().size() == sizeof( hsHello ) &&
				 std::memcmp( server.receivedHandshakePayload().data(), hsHello, sizeof( hsHello ) ) == 0,
			 "server received authentic handshake payload" );

	const auto initialClientTxKey = client.txKey();
	const auto initialClientRxKey = client.rxKey();

	// 5D. 1,000 Bidirectional Encrypted Payloads + Replay Rejection + 1-Bit Tamper Rejection +
	//     Live Mid-Session Automatic Rekey (0 Dropped Packets, 0 Steady-State Heap Allocations!)
	constexpr uint32_t kPacketsPerDir = 1000u;
	constexpr size_t kPayloadBytes = 96u;
	std::array<uint8_t, kPayloadBytes> txBufC2S{};
	std::array<uint8_t, kPayloadBytes> txBufS2C{};
	std::array<uint8_t, 256> rxBuf{};
	std::array<uint8_t, 1400> capturedEpoch0Wire{};
	size_t capturedEpoch0Len = 0u;
	std::vector<uint8_t> seenC2S( kPacketsPerDir, 0u );
	std::vector<uint8_t> seenS2C( kPacketsPerDir, 0u );
	uint32_t recvCountC2S = 0u;
	uint32_t recvCountS2C = 0u;

	auto fillTaggedPayload = []( std::span<uint8_t> dst, uint32_t dirMagic, uint32_t seq ) noexcept {
		engine::network::frontier::crypto::storeLe32( dst.data() + 0u, dirMagic );
		engine::network::frontier::crypto::storeLe32( dst.data() + 4u, seq );
		for ( size_t i = 8u; i < dst.size(); ++i )
			dst[i] = static_cast<uint8_t>( ( seq * 37u + i * 17u + dirMagic ) & 0xFFu );
	};

	auto verifyTaggedPayload = []( std::span<const uint8_t> pkt, uint32_t expectedDirMagic,
								   std::vector<uint8_t>& seen, uint32_t& recvCount ) noexcept -> bool {
		if ( pkt.size() != kPayloadBytes )
			return false;
		const uint32_t magic = engine::network::frontier::crypto::loadLe32( pkt.data() + 0u );
		const uint32_t seq = engine::network::frontier::crypto::loadLe32( pkt.data() + 4u );
		if ( magic != expectedDirMagic || seq >= kPacketsPerDir )
			return false;
		for ( size_t i = 8u; i < kPayloadBytes; ++i ) {
			const uint8_t exp = static_cast<uint8_t>( ( seq * 37u + i * 17u + expectedDirMagic ) & 0xFFu );
			if ( pkt[i] != exp )
				return false;
		}
		if ( seen[seq] != 0u )
			return false;
		seen[seq] = 1u;
		++recvCount;
		return true;
	};

	{
		AllocScope scope; // ZERO heap allocations for entire 2,000-packet encrypted + rekeyed exchange!

		constexpr uint32_t kBatchSize = 4u;
		uint32_t sentC2S = 0u;
		uint32_t sentS2C = 0u;

		while ( sentC2S < kPacketsPerDir || sentS2C < kPacketsPerDir ) {
			for ( uint32_t b = 0u; b < kBatchSize && sentC2S < kPacketsPerDir; ++b ) {
				fillTaggedPayload( txBufC2S, 0xC2500001u, sentC2S );
				require( bool( client.sendPayload( txBufC2S, nowMs ) ), "client send encrypted payload" );
				// Capture packet #50 (epoch 0) on the wire for live replay & tamper attack verification!
				if ( sentC2S == 50u ) {
					const auto wire = client.lastSentDatagram();
					require( wire.size() == kTransportOverheadBytes + kPayloadBytes,
							 "captured encrypted datagram exact wire size" );
					std::memcpy( capturedEpoch0Wire.data(), wire.data(), wire.size() );
					capturedEpoch0Len = wire.size();
				}
				++sentC2S;
			}
			for ( uint32_t b = 0u; b < kBatchSize && sentS2C < kPacketsPerDir; ++b ) {
				fillTaggedPayload( txBufS2C, 0x52C00002u, sentS2C );
				require( bool( server.sendPayload( txBufS2C, nowMs ) ), "server send encrypted payload" );
				++sentS2C;
			}

			// Poll both sides via kqueue and drain delivered decrypted payloads.
			require( bool( server.pollIo( nowMs, 2u ) ), "server kqueue pollIo" );
			require( bool( client.pollIo( nowMs, 2u ) ), "client kqueue pollIo" );

			size_t outLen = 0u;
			while ( server.pollReceivedPayload( rxBuf, outLen ) ) {
				require( verifyTaggedPayload( std::span<const uint8_t>( rxBuf.data(), outLen ), 0xC2500001u, seenC2S,
											  recvCountC2S ),
						 "server delivered byte-exact C2S payload" );
			}
			while ( client.pollReceivedPayload( rxBuf, outLen ) ) {
				require( verifyTaggedPayload( std::span<const uint8_t>( rxBuf.data(), outLen ), 0x52C00002u, seenS2C,
											  recvCountS2C ),
						 "client delivered byte-exact S2C payload" );
			}

			// Immediately after packet #50 is delivered, launch live wire Replay + 1-bit Tamper attacks!
			if ( sentC2S == 52u && capturedEpoch0Len > 0u ) {
				const uint64_t replaysBefore = server.telemetry().replayRejects;
				const uint64_t authFailsBefore = server.telemetry().authFailures;

				// Attack 1: Exact replay of encrypted wire datagram #50 over real OS UDP socket!
				require( bool( client.rawSocket().sendTo(
							 std::span<const uint8_t>( capturedEpoch0Wire.data(), capturedEpoch0Len ), serverAddr ) ),
						 "inject replayed wire datagram over real UDP" );

				// Attack 2: 1-bit ciphertext tamper of wire datagram #50!
				std::array<uint8_t, 1400> tamperedWire{};
				std::memcpy( tamperedWire.data(), capturedEpoch0Wire.data(), capturedEpoch0Len );
				// Use a fresh unreceived nonce so it reaches AEAD authentication rather than anti-replay.
				engine::network::frontier::crypto::storeLe64( tamperedWire.data() + 20u, 999999ull );
				tamperedWire[kTransportHeaderBytes + 10u] ^= 0x01u;
				require( bool( client.rawSocket().sendTo(
							 std::span<const uint8_t>( tamperedWire.data(), capturedEpoch0Len ), serverAddr ) ),
						 "inject 1-bit tampered wire datagram over real UDP" );

				// Drain both kernel loopback datagrams via kqueue (Darwin netisr may deliver them across 2 wakeups).
				for ( int p = 0; p < 16 && ( server.telemetry().replayRejects == replaysBefore ||
											 server.telemetry().authFailures == authFailsBefore );
					  ++p ) {
					require( bool( server.pollIo( nowMs, 5u ) ), "server polls replay & tamper datagrams" );
				}
				require( server.telemetry().replayRejects == replaysBefore + 1ull,
						 "server rejected live wire replay attack" );
				require( server.telemetry().authFailures == authFailsBefore + 1ull,
						 "server rejected live 1-bit tampered AEAD datagram" );
			}

			nowMs += 1.0;
		}

		// Final drain pass for any trailing datagrams / rekey ACKs in kernel buffers.
		for ( int drain = 0; drain < 40; ++drain ) {
			if ( recvCountC2S == kPacketsPerDir && recvCountS2C == kPacketsPerDir &&
				 client.state() == SessionState::Established && server.state() == SessionState::Established ) {
				break;
			}
			(void)server.pollIo( nowMs, 2u );
			(void)client.pollIo( nowMs, 2u );
			size_t outLen = 0u;
			while ( server.pollReceivedPayload( rxBuf, outLen ) ) {
				require( verifyTaggedPayload( std::span<const uint8_t>( rxBuf.data(), outLen ), 0xC2500001u, seenC2S,
											  recvCountC2S ),
						 "server drain delivered byte-exact C2S payload" );
			}
			while ( client.pollReceivedPayload( rxBuf, outLen ) ) {
				require( verifyTaggedPayload( std::span<const uint8_t>( rxBuf.data(), outLen ), 0x52C00002u, seenS2C,
											  recvCountS2C ),
						 "client drain delivered byte-exact S2C payload" );
			}
			nowMs += 1.0;
		}

		// Also verify explicit asymmetric manual rekey on top of automatic rekeys (0 allocs!).
		const uint32_t epochBeforeManual = client.txEpoch();
		require( bool( client.initiateRekey( nowMs ) ), "manual mid-session initiateRekey succeeded" );
		require( client.state() == SessionState::Rekeying, "client transitioned to Rekeying" );
		fillTaggedPayload( txBufC2S, 0xA5A5A5A5u, 42u );
		require( bool( client.sendPayload( txBufC2S, nowMs ) ), "send post-manual-rekey payload" );
		for ( int step = 0; step < 12; ++step ) {
			(void)server.pollIo( nowMs, 2u );
			(void)client.pollIo( nowMs, 2u );
			if ( client.state() == SessionState::Established && server.rxEpoch() == epochBeforeManual + 1u )
				break;
			nowMs += 1.0;
		}
		size_t manualLen = 0u;
		require( server.pollReceivedPayload( rxBuf, manualLen ) && manualLen == kPayloadBytes &&
					 std::memcmp( rxBuf.data(), txBufC2S.data(), kPayloadBytes ) == 0,
				 "post-manual-rekey payload delivered intact" );
		require( client.txEpoch() == epochBeforeManual + 1u && server.rxEpoch() == epochBeforeManual + 1u &&
					 server.txEpoch() == epochBeforeManual + 1u && client.rxEpoch() == epochBeforeManual + 1u,
				 "both peers converged symmetrically on new epoch after manual rekey" );

		require( scope.count() == 0u,
				 "2,000 bidirectional UDP encrypted packets + kqueue + live Rekey MUST perform 0 heap allocations" );
	}

	require( recvCountC2S == kPacketsPerDir, "1,000/1,000 Client->Server packets delivered (0 drops across live Rekey)" );
	require( recvCountS2C == kPacketsPerDir, "1,000/1,000 Server->Client packets delivered (0 drops across live Rekey)" );
	require( client.txEpoch() >= 4u && server.rxEpoch() >= 4u,
			 "multiple live mid-session automatic + manual Rekeys occurred" );
	require( client.telemetry().rekeysCompleted >= 4ull && server.telemetry().rekeysCompleted >= 4ull,
			 "rekeysCompleted tracked on both endpoints" );
	require( client.txKey() != initialClientTxKey && client.rxKey() != initialClientRxKey,
			 "session ChaCha20 keys rotated away from initial handshake keys" );
	require( client.txKey() == server.rxKey() && client.rxKey() == server.txKey(),
			 "post-rekey directional keys remain synchronized" );
	require( client.telemetry().kqueueWakeups > 0ull && server.telemetry().kqueueWakeups > 0ull,
			 "real kqueue event-driven wakeups verified" );

	// 5E. Forward-Secrecy Old-Epoch Grace Expiry Negative Control
	nowMs += cfg.session.previousEpochGraceMs + 50.0;
	server.tick( nowMs );
	require( !server.hasPreviousRxKey(), "previous RX epoch key wiped after grace period (forward secrecy)" );
	const uint64_t invalidEpochBefore = server.telemetry().invalidEpochRejects;
	require( bool( client.rawSocket().sendTo( std::span<const uint8_t>( capturedEpoch0Wire.data(), capturedEpoch0Len ),
											  serverAddr ) ),
			 "send stale epoch-0 datagram after grace expiry" );
	require( bool( server.pollIo( nowMs, 10u ) ), "server polls stale epoch-0 datagram" );
	require( server.telemetry().invalidEpochRejects == invalidEpochBefore + 1ull,
			 "server rejects expired old-epoch datagram with InvalidEpoch" );

	// 5F. MTU-Aware Fragmentation & Reassembly over Live UDP (0 Steady-State Allocs)
	{
		constexpr size_t kBigBytes = 12000u;
		std::vector<uint8_t> bigTx( kBigBytes, 0u );
		std::vector<uint8_t> bigRx( kBigBytes, 0u );
		for ( size_t i = 0u; i < kBigBytes; ++i )
			bigTx[i] = static_cast<uint8_t>( ( i * 29u + 0x5Au ) & 0xFFu );

		size_t gotLen = 0u;
		{
			AllocScope scope;
			require( bool( client.sendPayload( bigTx, nowMs ) ), "send fragmented 12 KB payload" );
			for ( int step = 0; step < 30; ++step ) {
				(void)client.pollIo( nowMs, 2u );
				(void)server.pollIo( nowMs, 2u );
				if ( server.pollReceivedPayload( bigRx, gotLen ) )
					break;
				nowMs += 2.0;
			}
			require( scope.count() == 0u, "12 KB MTU fragmentation & reassembly performs 0 heap allocations" );
		}
		require( gotLen == kBigBytes && std::memcmp( bigTx.data(), bigRx.data(), kBigBytes ) == 0,
				 "12 KB fragmented payload reassembled bit-exact over live UDP" );
		require( client.telemetry().fragmentsSent >= 10ull && server.telemetry().messagesReassembled == 1ull,
				 "fragmentation & reassembly telemetry recorded" );
	}

	// 5G. Authenticated CloseNotify clean disconnect
	require( bool( client.close( nowMs ) ), "client sends authenticated CloseNotify and closes" );
	require( bool( server.pollIo( nowMs, 20u ) ), "server polls authenticated CloseNotify" );
	require( client.state() == SessionState::Closed && server.state() == SessionState::Closed,
			 "both endpoints cleanly transitioned to Closed" );

	std::printf( "[PASS] 5. Live Loopback %s UDP + kqueue + Cookie + Noise_XX + 2,000 Encrypted Pkts + Live Rekey "
				 "(epochs=%u, kqueueWakeups=%llu/%llu, 0 drops, 0 allocs)\n",
				 familyLabel, unsigned( client.txEpoch() ),
				 static_cast<unsigned long long>( client.telemetry().kqueueWakeups ),
				 static_cast<unsigned long long>( server.telemetry().kqueueWakeups ) );
}

// ============================================================================
// Proof 6: Automatic Frontier AuthenticatedTransport Integration over Live UDP
// ============================================================================
void testFrontierTransportIntegration( const SocketTransportAndHandshakeConfig& sockCfg ) {
	ConfigRegistry registry;
	auto frontierCfgRes = engine::network::frontier::EncryptedDeltaReplicationConfig::loadDefaultConfig( registry );
	require( bool( frontierCfgRes ), "Load frontier encrypted_delta_replication_config.json" );
	const auto& frontierTransportCfg = frontierCfgRes.value()->transport;

	// Use SocketTransportAndHandshake MTU large enough to carry Frontier packets cleanly unfragmented.
	SocketTransportAndHandshakeConfig cfg = sockCfg;
	cfg.socket.maxDatagramBytes = 1500u;
	cfg.socket.mtuPayloadBytes = 1400u;

	const std::array<engine::network::frontier::ChannelMode, 4> modes{
		engine::network::frontier::ChannelMode::ReliableOrdered,
		engine::network::frontier::ChannelMode::ReliableOrdered,
		engine::network::frontier::ChannelMode::UnreliableUnsequenced,
		engine::network::frontier::ChannelMode::UnreliableUnsequenced,
	};

	const auto srvStatic = generateX25519Keypair();
	const auto cliStatic = generateX25519Keypair();
	double nowMs = 5000.0;

	engine::network::frontier::AuthenticatedTransport serverFrontier;
	engine::network::frontier::AuthenticatedTransport clientFrontier;

	NetSessionEndpoint server;
	NetSessionEndpoint client;
	require( bool( server.init( cfg, NoiseRole::Responder, srvStatic, NoisePattern::XX, {}, nowMs ) ),
			 "init frontier-integrated server" );
	require( bool( client.init( cfg, NoiseRole::Initiator, cliStatic, NoisePattern::XX, {}, nowMs ) ),
			 "init frontier-integrated client" );
	require( bool( server.attachFrontierTransport( &serverFrontier, frontierTransportCfg, modes ) ),
			 "attach Frontier AuthenticatedTransport to server" );
	require( bool( client.attachFrontierTransport( &clientFrontier, frontierTransportCfg, modes ) ),
			 "attach Frontier AuthenticatedTransport to client" );

	auto srvAddrRes = server.bind( SocketAddress::loopbackV4( 0u ) );
	require( bool( srvAddrRes ), "bind frontier-integrated server" );
	require( bool( client.bind( SocketAddress::loopbackV4( 0u ) ) ), "bind frontier-integrated client" );

	// Establish via Noise_XX (ZERO pre-shared static keys!) -> auto-initializes both AuthenticatedTransports!
	require( bool( client.connect( srvAddrRes.value(), nowMs ) ), "connect frontier-integrated client" );
	for ( int step = 0; step < 16; ++step ) {
		if ( client.state() == SessionState::Established && server.state() == SessionState::Established )
			break;
		(void)server.pollIo( nowMs, 10u );
		(void)client.pollIo( nowMs, 10u );
		nowMs += 1.0;
	}
	require( client.isFrontierTransportInitialized() && server.isFrontierTransportInitialized(),
			 "Noise handshake automatically initialized both Frontier AuthenticatedTransports with HKDF keys" );

	constexpr uint32_t kNumRel = 64u;
	constexpr uint32_t kNumUnrel = 32u;
	std::array<uint8_t, 64> recvBuf{};
	uint32_t relDelivered = 0u;
	uint32_t unrelDelivered = 0u;

	{
		AllocScope scope;
		for ( uint32_t i = 0u; i < kNumRel; ++i ) {
			uint8_t msg[16]{};
			engine::network::frontier::crypto::storeLe32( msg + 0u, 0xF00D0000u + i );
			engine::network::frontier::crypto::storeLe32( msg + 4u, i );
			engine::network::frontier::crypto::storeLe64( msg + 8u, uint64_t( i ) * 0x10101ull );
			require( bool( clientFrontier.enqueueMessage( 0u, msg ) ), "enqueue Frontier reliable msg" );
			if ( ( i & 1u ) == 0u && ( i / 2u ) < kNumUnrel ) {
				uint8_t uMsg[8]{};
				engine::network::frontier::crypto::storeLe32( uMsg, 0xBEEF0000u + ( i / 2u ) );
				require( bool( clientFrontier.enqueueMessage( 2u, uMsg ) ), "enqueue Frontier unreliable msg" );
			}

			require( bool( client.pumpFrontierTransport( nowMs ) ), "pump client Frontier packets over UDP" );
			require( bool( server.pollIo( nowMs, 2u ) ), "server polls Frontier UDP packets" );
			require( bool( server.pumpFrontierTransport( nowMs ) ), "pump server Frontier SACK packets" );
			require( bool( client.pollIo( nowMs, 2u ) ), "client polls Frontier SACK packets" );

			size_t outLen = 0u;
			while ( serverFrontier.pollDeliveredMessage( 0u, recvBuf, outLen ) ) {
				require( outLen == 16u &&
							 engine::network::frontier::crypto::loadLe32( recvBuf.data() + 4u ) == relDelivered,
						 "Frontier reliable message arrived in exact FIFO order" );
				++relDelivered;
			}
			while ( serverFrontier.pollDeliveredMessage( 2u, recvBuf, outLen ) ) {
				require( outLen == 8u, "Frontier unreliable message delivered" );
				++unrelDelivered;
			}
			nowMs += 2.0;
		}

		for ( int drain = 0; drain < 30 && relDelivered < kNumRel; ++drain ) {
			(void)client.pumpFrontierTransport( nowMs );
			(void)server.pollIo( nowMs, 2u );
			(void)server.pumpFrontierTransport( nowMs );
			(void)client.pollIo( nowMs, 2u );
			size_t outLen = 0u;
			while ( serverFrontier.pollDeliveredMessage( 0u, recvBuf, outLen ) ) {
				require( outLen == 16u &&
							 engine::network::frontier::crypto::loadLe32( recvBuf.data() + 4u ) == relDelivered,
						 "Frontier drain reliable message exact FIFO order" );
				++relDelivered;
			}
			while ( serverFrontier.pollDeliveredMessage( 2u, recvBuf, outLen ) ) {
				++unrelDelivered;
			}
			nowMs += 2.0;
		}

		require( scope.count() == 0u,
				 "Frontier AuthenticatedTransport over live Noise+UDP performs 0 steady-state heap allocations" );
	}

	require( relDelivered == kNumRel, "all 64 Frontier reliable-ordered messages delivered over live Noise UDP" );
	require( unrelDelivered == kNumUnrel, "all 32 Frontier unreliable messages delivered over live Noise UDP" );

	std::printf( "[PASS] 6. Automatic Frontier AuthenticatedTransport Integration over Live Noise_XX UDP "
				 "(64 reliable + 32 unreliable, 0 static keys, 0 allocs)\n" );
}

// ============================================================================
// Shared EventBus Observer & Zero-Alloc Real-UDP Impairment Proxy for Proofs 7 & 8
// ============================================================================
struct NetEventObserverState {
	engine::events::EventCursor<NetPeerConnectedEvent> connectedCursor{};
	engine::events::EventCursor<NetPeerRekeyedEvent> rekeyedCursor{};
	engine::events::EventCursor<NetPayloadBatchReceivedEvent> batchCursor{};
	engine::events::EventCursor<NetPeerDisconnectedEvent> disconnectedCursor{};

	uint32_t connectedCount = 0u;
	uint32_t serverConnectedCount = 0u;
	uint32_t clientConnectedCount = 0u;
	uint32_t rekeyedCount = 0u;
	uint32_t batchEventCount = 0u;
	uint32_t totalAppPayloadsNotified = 0u;
	uint32_t totalFrontierPacketsNotified = 0u;
	uint32_t totalRollbackPacketsNotified = 0u;
	uint32_t maxSingleBatchAppPayloads = 0u;
	uint32_t disconnectedCount = 0u;
	uint32_t observerTicks = 0u;
	uint8_t lastConnectedFamily = 0u;
	std::array<uint8_t, kHashBytes> lastClientHandshakeHash{};
	std::array<uint8_t, kHashBytes> lastServerHandshakeHash{};
	NetDisconnectReason lastClientDisconnectReason = NetDisconnectReason::None;
	NetDisconnectReason lastServerDisconnectReason = NetDisconnectReason::None;
};

void registerNetObserverDomain( engine::tick::SystemScheduler& scheduler, engine::events::DomainId domainId,
								NetEventObserverState* obs ) {
	using namespace engine::tick;
	using namespace engine::events;

	DomainConfig cfg{};
	cfg.id = domainId;
	cfg.name = "NetEventObserver";
	cfg.mode = TickMode::EventDriven;
	cfg.rate = TickRate::eventDriven();
	cfg.maxCatchUpSteps = 16u;
	cfg.priority = 100u;
	cfg.startAsleep = true;
	cfg.parallelSafe = false;

	auto eff = engine::fx::defer<TickOutcome, TickError, TickEnv>(
		[obs]( const TickEnv& env ) -> engine::fx::Result<TickOutcome, TickError> {
			const auto& rt = env.template get<EventRuntime>();
			const auto& clk = env.template get<TickClockView>();
			++obs->observerTicks;

			auto cSlice = drainEffect<NetPeerConnectedEvent>( obs->connectedCursor ).run( rt );
			if ( !cSlice )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( cSlice.error(), clk.domain ) );
			for ( size_t i = 0u; i < cSlice.value().size(); ++i ) {
				const auto& ev = cSlice.value()[i].payload;
				++obs->connectedCount;
				obs->lastConnectedFamily = ev.addressFamily;
				if ( ev.endpointId == 1u ) {
					++obs->serverConnectedCount;
					obs->lastServerHandshakeHash = ev.handshakeHash;
				} else if ( ev.endpointId == 2u ) {
					++obs->clientConnectedCount;
					obs->lastClientHandshakeHash = ev.handshakeHash;
				}
			}

			auto rSlice = drainEffect<NetPeerRekeyedEvent>( obs->rekeyedCursor ).run( rt );
			if ( !rSlice )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( rSlice.error(), clk.domain ) );
			obs->rekeyedCount += static_cast<uint32_t>( rSlice.value().size() );

			auto bSlice = drainEffect<NetPayloadBatchReceivedEvent>( obs->batchCursor ).run( rt );
			if ( !bSlice )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( bSlice.error(), clk.domain ) );
			for ( size_t i = 0u; i < bSlice.value().size(); ++i ) {
				const auto& ev = bSlice.value()[i].payload;
				++obs->batchEventCount;
				obs->totalAppPayloadsNotified += ev.appPayloadCount;
				obs->totalFrontierPacketsNotified += ev.frontierPacketCount;
				obs->totalRollbackPacketsNotified += ev.rollbackPacketCount;
				if ( ev.appPayloadCount > obs->maxSingleBatchAppPayloads )
					obs->maxSingleBatchAppPayloads = ev.appPayloadCount;
			}

			auto dSlice = drainEffect<NetPeerDisconnectedEvent>( obs->disconnectedCursor ).run( rt );
			if ( !dSlice )
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( dSlice.error(), clk.domain ) );
			for ( size_t i = 0u; i < dSlice.value().size(); ++i ) {
				const auto& ev = dSlice.value()[i].payload;
				++obs->disconnectedCount;
				if ( ev.endpointId == 1u )
					obs->lastServerDisconnectReason = static_cast<NetDisconnectReason>( ev.reason );
				else if ( ev.endpointId == 2u )
					obs->lastClientDisconnectReason = static_cast<NetDisconnectReason>( ev.reason );
			}

			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
		} );

	scheduler.registerEffectDomain( cfg, std::move( eff ) );
	scheduler.wakeOnEvent<NetPeerConnectedEvent>( domainId );
	scheduler.wakeOnEvent<NetPeerRekeyedEvent>( domainId );
	scheduler.wakeOnEvent<NetPayloadBatchReceivedEvent>( domainId );
	scheduler.wakeOnEvent<NetPeerDisconnectedEvent>( domainId );
}

// Real OS-socket zero-alloc UDP impairment proxy (IPv4 & IPv6) injecting deterministic
// packet loss and variable delay/reordering across real encrypted kernel UDP datagrams.
class UdpImpairmentProxy {
	struct DelayedSlot {
		bool active = false;
		bool toServer = true;
		uint64_t sendOrder = 0ull;
		double deliverAtMs = 0.0;
		uint16_t len = 0u;
		std::array<uint8_t, 1600> data{};
	};

	UdpSocket clientFace_{};
	UdpSocket serverFace_{};
	SocketAddress serverAddr_{};
	SocketAddress clientAddr_{};
	bool hasClientAddr_ = false;

	std::vector<DelayedSlot> slots_{};
	std::array<uint8_t, 1600> scratch_{};
	uint64_t rngState_ = 0xD1B54A32D192ED03ull;
	double lossRate01_ = 0.0;
	double baseDelayMs_ = 0.0;
	double jitterMs_ = 0.0;

	uint64_t nextOrderC2S_ = 1ull;
	uint64_t nextOrderS2C_ = 1ull;
	uint64_t lastDeliveredC2S_ = 0ull;
	uint64_t lastDeliveredS2C_ = 0ull;

	uint64_t c2sForwarded_ = 0ull;
	uint64_t c2sDropped_ = 0ull;
	uint64_t c2sReordered_ = 0ull;
	uint64_t s2cForwarded_ = 0ull;
	uint64_t s2cDropped_ = 0ull;
	uint64_t s2cReordered_ = 0ull;

	[[nodiscard]] uint64_t nextRandU64() noexcept {
		uint64_t z = ( rngState_ += 0x9E3779B97F4A7C15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
		return z ^ ( z >> 31u );
	}

	[[nodiscard]] double nextUnit() noexcept {
		return static_cast<double>( nextRandU64() >> 11u ) * ( 1.0 / 9007199254740992.0 );
	}

	void enqueuePacket( bool toServer, std::span<const uint8_t> bytes, double nowMs ) noexcept {
		if ( bytes.size() > scratch_.size() )
			return;
		if ( lossRate01_ > 0.0 && nextUnit() < lossRate01_ ) {
			if ( toServer )
				++c2sDropped_;
			else
				++s2cDropped_;
			return;
		}
		for ( DelayedSlot& s : slots_ ) {
			if ( !s.active ) {
				s.active = true;
				s.toServer = toServer;
				s.sendOrder = toServer ? nextOrderC2S_++ : nextOrderS2C_++;
				s.deliverAtMs = nowMs + baseDelayMs_ + nextUnit() * jitterMs_;
				s.len = static_cast<uint16_t>( bytes.size() );
				if ( !bytes.empty() )
					std::memcpy( s.data.data(), bytes.data(), bytes.size() );
				return;
			}
		}
		if ( toServer )
			++c2sDropped_;
		else
			++s2cDropped_;
	}

public:
	void init( const SocketTransportAndHandshakeConfig::SocketConfig& sockCfg, const SocketAddress& serverAddr,
			   bool useIpv6, size_t queueCap, uint64_t seed ) {
		const SocketAddress bindAddr = useIpv6 ? SocketAddress::loopbackV6( 0u ) : SocketAddress::loopbackV4( 0u );
		require( bool( clientFace_.openAndBind( bindAddr, sockCfg ) ), "proxy bind client-facing UDP socket" );
		require( bool( serverFace_.openAndBind( bindAddr, sockCfg ) ), "proxy bind server-facing UDP socket" );
		serverAddr_ = serverAddr;
		hasClientAddr_ = false;
		slots_.assign( queueCap, DelayedSlot{} );
		rngState_ = ( seed == 0ull ) ? 0xD1B54A32D192ED03ull : seed;
	}

	void setImpairment( double lossRate01, double baseDelayMs, double jitterMs ) noexcept {
		lossRate01_ = lossRate01;
		baseDelayMs_ = baseDelayMs;
		jitterMs_ = jitterMs;
	}

	void clearQueue() noexcept {
		for ( DelayedSlot& s : slots_ )
			s.active = false;
	}

	void pump( double nowMs ) noexcept {
		SocketAddress from{};
		for ( int i = 0; i < 64; ++i ) {
			auto rx = clientFace_.recvFrom( scratch_, from );
			if ( !rx )
				break;
			clientAddr_ = from;
			hasClientAddr_ = true;
			enqueuePacket( true, std::span<const uint8_t>( scratch_.data(), rx.value() ), nowMs );
		}
		for ( int i = 0; i < 64; ++i ) {
			auto rx = serverFace_.recvFrom( scratch_, from );
			if ( !rx )
				break;
			if ( !( from == serverAddr_ ) || !hasClientAddr_ )
				continue;
			enqueuePacket( false, std::span<const uint8_t>( scratch_.data(), rx.value() ), nowMs );
		}

		// Deliver all due datagrams in earliest-arrival order over real kernel UDP sockets.
		for ( ;; ) {
			size_t bestIdx = slots_.size();
			double bestTime = std::numeric_limits<double>::infinity();
			for ( size_t i = 0u; i < slots_.size(); ++i ) {
				if ( slots_[i].active && slots_[i].deliverAtMs <= nowMs && slots_[i].deliverAtMs < bestTime ) {
					bestTime = slots_[i].deliverAtMs;
					bestIdx = i;
				}
			}
			if ( bestIdx == slots_.size() )
				break;
			DelayedSlot& chosen = slots_[bestIdx];
			const std::span<const uint8_t> pkt( chosen.data.data(), chosen.len );
			if ( chosen.toServer ) {
				(void)serverFace_.sendTo( pkt, serverAddr_ );
				if ( chosen.sendOrder < lastDeliveredC2S_ )
					++c2sReordered_;
				else
					lastDeliveredC2S_ = chosen.sendOrder;
				++c2sForwarded_;
			} else if ( hasClientAddr_ ) {
				(void)clientFace_.sendTo( pkt, clientAddr_ );
				if ( chosen.sendOrder < lastDeliveredS2C_ )
					++s2cReordered_;
				else
					lastDeliveredS2C_ = chosen.sendOrder;
				++s2cForwarded_;
			}
			chosen.active = false;
		}
	}

	[[nodiscard]] const SocketAddress& clientFaceAddress() const noexcept { return clientFace_.localAddress(); }
	[[nodiscard]] uint64_t totalDropped() const noexcept { return c2sDropped_ + s2cDropped_; }
	[[nodiscard]] uint64_t totalReordered() const noexcept { return c2sReordered_ + s2cReordered_; }
	[[nodiscard]] uint64_t totalForwarded() const noexcept { return c2sForwarded_ + s2cForwarded_; }
};

// ============================================================================
// Proof 7: engine::fx Composable Effects + SystemScheduler / EventBus / kqueue
//          Sleep-When-Idle, Event Wakeup, Coarse Batching & Scheduled Rekey
// ============================================================================
void testFxEffectsAndSchedulerEventLifecycle( const SocketTransportAndHandshakeConfig& baseCfg ) {
	SocketTransportAndHandshakeConfig cfg = baseCfg;
	cfg.session.rekeyAfterMs = 120.0;
	cfg.session.rekeyAfterPackets = 100000u;
	cfg.session.keepaliveIntervalMs = 5000.0;
	cfg.session.idleTimeoutMs = 30000.0;

	static_assert( !std::is_void_v<NetSessionEventContract::Emitted> );
	const auto srvStatic = generateX25519Keypair();
	const auto cliStatic = generateX25519Keypair();

	// 7A. Negative control + stepHandshakePollEffect + Deterministic withSessionBracket teardown on inner failure!
	{
		NetSessionEndpoint bracketEp;
		require( bool( bracketEp.init( cfg, NoiseRole::Initiator, cliStatic, NoisePattern::XX, {}, 10.0 ) ),
				 "init bracket test endpoint" );
		const NetSessionService svc{ &bracketEp, 10.0 };

		// Monadic short-circuit: all-zero pinned static key fails BEFORE bind executes.
		std::array<uint8_t, kX25519KeyBytes> zeroKey{};
		auto badChain = pinRemoteIdentityEffect( zeroKey ).andThen( []( const engine::fx::Unit& ) {
			return bindSocketEffect( SocketAddress::loopbackV4( 0u ) );
		} );
		auto badRes = badChain.run( svc );
		require( !badRes && badRes.error() == NetSocketError::LowOrderPublicKey,
				 "pinRemoteIdentityEffect rejects all-zero key and short-circuits bind" );
		require( !bracketEp.rawSocket().isOpen(), "short-circuited bind did not open socket" );

		// withSessionBracket guarantees socket teardown even when the use-effect fails!
		auto bracketEff = withSessionBracket(
			pinRemoteIdentityEffect( srvStatic.publicKey ).andThen( []( const engine::fx::Unit& ) {
				return bindSocketEffect( SocketAddress::loopbackV4( 0u ) );
			} ),
			[]( const SocketAddress& boundAddr ) {
				return stepHandshakePollEffect( 0u ).andThen( [boundAddr]( SessionState polledState ) {
					return engine::fx::defer<int, NetSocketError, NetSessionService>(
						[boundAddr, polledState]( const NetSessionService& inner ) -> NetSocketResult<int> {
							require( boundAddr.isIpv4() && boundAddr.port() != 0u,
									 "withSessionBracket acquired live bound socket" );
							require( polledState == SessionState::Disconnected,
									 "stepHandshakePollEffect polled bound idle endpoint cleanly" );
							require( inner.endpoint->rawSocket().isOpen(), "socket open inside bracket use scope" );
							return sockErr<int>( NetSocketError::InvalidState );
						} );
				} );
			},
			/*keepSocketOpen=*/false );
		auto brRes = bracketEff.run( svc );
		require( !brRes && brRes.error() == NetSocketError::InvalidState,
				 "withSessionBracket propagates inner use error" );
		require( bracketEp.state() == SessionState::Closed && !bracketEp.rawSocket().isOpen(),
				 "withSessionBracket deterministically closed endpoint & socket on failure" );
	}

	// 7B. Full EventDriven SystemScheduler + EventBus + kqueue lifecycle (0 steady-state allocs)
	engine::events::EventBus bus;
	engine::tick::SystemScheduler scheduler( bus, /*enableParallel=*/false );

	NetSessionEndpoint server;
	NetSessionEndpoint client;
	require( bool( server.init( cfg, NoiseRole::Responder, srvStatic, NoisePattern::XX, {}, 0.0 ) ),
			 "init scheduler server endpoint" );
	require( bool( client.init( cfg, NoiseRole::Initiator, cliStatic, NoisePattern::XX, {}, 0.0 ) ),
			 "init scheduler client endpoint" );

	NetSessionSchedulerDriver serverDriver;
	NetSessionSchedulerDriver clientDriver;
	serverDriver.registerWithScheduler( scheduler, bus, 1u, 1u, &server, "NetServerIO", 20u );
	clientDriver.registerWithScheduler( scheduler, bus, 2u, 2u, &client, "NetClientIO", 21u );

	NetEventObserverState obs{};
	registerNetObserverDomain( scheduler, 3u, &obs );

	// Proof: Sleep-when-idle executes ZERO ticks when Disconnected!
	const auto idleSummary = scheduler.advanceBy( 100'000'000ull ); // 100 ms
	require( idleSummary.totalTicks == 0u, "idle Disconnected network domains execute 0 scheduler ticks" );
	require( scheduler.stats( 1u ).ticksExecuted == 0ull && scheduler.stats( 2u ).ticksExecuted == 0ull &&
				 obs.observerTicks == 0u,
			 "sleep-when-idle verified across server, client, and event observer" );

	// Composable engine::fx bind + identity pin + Noise_XX connect!
	const double connectNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
	const NetSessionService srvSvc{ &server, connectNowMs };
	const NetSessionService cliSvc{ &client, connectNowMs };

	auto srvBindRes = pinRemoteIdentityEffect( cliStatic.publicKey )
						  .andThen( []( const engine::fx::Unit& ) {
							  return bindSocketEffect( SocketAddress::loopbackV4( 0u ) );
						  } )
						  .run( srvSvc );
	require( bool( srvBindRes ), "fx pin+bind server succeeded" );
	const SocketAddress srvAddr = srvBindRes.value();

	// Pin server key first, then bind+connect with nullopt pin -> verifies pin preservation!
	auto cliConnRes = pinRemoteIdentityEffect( srvStatic.publicKey )
						  .andThen( [srvAddr]( const engine::fx::Unit& ) {
							  return bindAndConnectNoiseEffect( SocketAddress::loopbackV4( 0u ), srvAddr );
						  } )
						  .run( cliSvc );
	require( bool( cliConnRes ) && cliConnRes.value() == SessionState::CookieWait,
			 "fx pin+bind+connectNoiseEffect transitioned client into CookieWait" );

	// Drive Noise_XX handshake purely via kqueue readiness wakeups + SystemScheduler!
	for ( int step = 0; step < 24; ++step ) {
		if ( server.state() == SessionState::Established && client.state() == SessionState::Established &&
			 obs.connectedCount >= 2u ) {
			break;
		}
		(void)serverDriver.wakeIfSocketReady( scheduler, 5u );
		(void)clientDriver.wakeIfSocketReady( scheduler, 5u );
		(void)scheduler.advanceBy( 1'000'000ull );
	}
	require( server.state() == SessionState::Established && client.state() == SessionState::Established,
			 "kqueue + SystemScheduler completed Noise_XX handshake" );
	require( obs.connectedCount == 2u && obs.serverConnectedCount == 1u && obs.clientConnectedCount == 1u,
			 "EventBus delivered NetPeerConnectedEvent for both server and client" );
	require( obs.lastConnectedFamily == 4u && obs.lastClientHandshakeHash == obs.lastServerHandshakeHash &&
				 obs.lastClientHandshakeHash == client.handshakeHash(),
			 "NetPeerConnectedEvent carried matching handshakeHash and IPv4 family" );
	require( serverDriver.kqueueWakes() > 0ull && clientDriver.kqueueWakes() > 0ull,
			 "handshake woke domains via real OS kqueue readiness" );

	// Steady-state hot-path: Coarse batching + scheduled deadline time-rekey + manual rekeySessionEffect +
	// authenticated teardown + return to sleep — ALL WITH 0 HEAP ALLOCATIONS!
	std::array<uint8_t, 32> appTx{};
	std::array<uint8_t, 64> appRx{};
	uint32_t batchPayloadsVerified = 0u;

	{
		AllocScope scope;

		// 1. Send 12 payloads in one burst -> server wakes ONCE via kqueue and emits AT MOST 1 coarse batch event!
		const uint32_t batchEventsBefore = obs.batchEventCount;
		const double burstNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		for ( uint32_t i = 0u; i < 12u; ++i ) {
			engine::network::frontier::crypto::storeLe32( appTx.data(), 0xBADC0000u + i );
			require( bool( client.sendPayload( appTx, burstNowMs ) ), "send burst payload" );
		}
		require( serverDriver.wakeIfSocketReady( scheduler, 10u ), "kqueue detected incoming 12-packet burst" );
		(void)scheduler.advanceBy( 1'000'000ull );

		size_t rxLen = 0u;
		while ( server.pollReceivedPayload( appRx, rxLen ) ) {
			require( rxLen == appTx.size() &&
						 engine::network::frontier::crypto::loadLe32( appRx.data() ) ==
							 ( 0xBADC0000u + batchPayloadsVerified ),
					 "burst payload delivered byte-exact" );
			++batchPayloadsVerified;
		}
		require( batchPayloadsVerified == 12u, "all 12 burst payloads delivered in one kqueue wake" );
		require( obs.batchEventCount == batchEventsBefore + 1u,
				 "coarse batching emitted EXACTLY 1 NetPayloadBatchReceivedEvent for 12 payloads (NEVER 1/packet!)" );
		require( obs.maxSingleBatchAppPayloads == 12u && obs.totalAppPayloadsNotified == 12u,
				 "coarse batch event reported exact appPayloadCount == 12" );

		// 2. Scheduled deadline wake (rekeyAfterMs = 120ms): advance scheduler WITHOUT manual wakes!
		const uint64_t deadlineTicksBefore = clientDriver.deadlineTicks() + serverDriver.deadlineTicks();
		const uint32_t rekeysBefore = obs.rekeyedCount;
		(void)scheduler.advanceBy( 130'000'000ull ); // 130 ms -> fires scheduled rekeyAfterMs deadline!
		// Deliver the epoch-1 Keepalive / ACK triggered by deadline rekey via kqueue!
		for ( int step = 0; step < 12; ++step ) {
			if ( client.txEpoch() >= 1u && server.txEpoch() >= 1u && client.rxEpoch() >= 1u &&
				 server.rxEpoch() >= 1u && obs.rekeyedCount >= rekeysBefore + 2u ) {
				break;
			}
			(void)serverDriver.wakeIfSocketReady( scheduler, 5u );
			(void)clientDriver.wakeIfSocketReady( scheduler, 5u );
			(void)scheduler.advanceBy( 1'000'000ull );
		}
		require( ( clientDriver.deadlineTicks() + serverDriver.deadlineTicks() ) > deadlineTicksBefore,
				 "SystemScheduler woke network domain on scheduled rekeyAfterMs deadline" );
		require( client.txEpoch() == 1u && server.rxEpoch() == 1u && server.txEpoch() == 1u && client.rxEpoch() == 1u,
				 "scheduled deadline time-rekey rotated both peers to epoch 1" );
		require( obs.rekeyedCount >= rekeysBefore + 2u,
				 "EventBus emitted NetPeerRekeyedEvent on both peers after scheduled rekey" );

		// 3. Explicit manual rekeySessionEffect() -> epoch 2
		const double rekeyNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		const NetSessionService cliRekeySvc{ &client, rekeyNowMs };
		auto manualRekeyRes = rekeySessionEffect().run( cliRekeySvc );
		require( bool( manualRekeyRes ) && manualRekeyRes.value() == 2u,
				 "rekeySessionEffect advanced client txEpoch to 2" );
		require( bool( client.sendPayload( appTx, rekeyNowMs ) ), "send payload on epoch 2" );
		for ( int step = 0; step < 12; ++step ) {
			if ( client.state() == SessionState::Established && server.rxEpoch() == 2u && client.rxEpoch() == 2u )
				break;
			(void)serverDriver.wakeIfSocketReady( scheduler, 5u );
			(void)clientDriver.wakeIfSocketReady( scheduler, 5u );
			(void)scheduler.advanceBy( 1'000'000ull );
		}
		require( server.pollReceivedPayload( appRx, rxLen ) && rxLen == appTx.size(),
				 "epoch-2 payload delivered cleanly" );
		require( client.txEpoch() == 2u && server.txEpoch() == 2u && client.rxEpoch() == 2u && server.rxEpoch() == 2u,
				 "both peers converged on epoch 2 via rekeySessionEffect" );

		// 4. Clean authenticated teardown via teardownSessionEffect + return to sleepUntilEvent!
		const double closeNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		const NetSessionService cliCloseSvc{ &client, closeNowMs };
		require( bool( teardownSessionEffect( /*keepSocketOpen=*/false ).run( cliCloseSvc ) ),
				 "teardownSessionEffect closed client cleanly" );
		require( serverDriver.wakeIfSocketReady( scheduler, 10u ), "kqueue woke server for CloseNotify" );
		clientDriver.wakeNow( scheduler );
		(void)scheduler.advanceBy( 1'000'000ull );
		require( client.state() == SessionState::Closed && server.state() == SessionState::Closed,
				 "both endpoints transitioned to Closed via teardownSessionEffect" );
		require( obs.disconnectedCount == 2u, "EventBus emitted NetPeerDisconnectedEvent on both peers" );
		require( obs.lastClientDisconnectReason == NetDisconnectReason::LocalClose &&
					 obs.lastServerDisconnectReason == NetDisconnectReason::RemoteCloseNotify,
				 "NetPeerDisconnectedEvent reported exact LocalClose & RemoteCloseNotify reasons" );

		// 5. Verify both domains cleanly sleep (0 ticks executed over 200ms idle advance!).
		const auto postCloseIdle = scheduler.advanceBy( 200'000'000ull );
		require( postCloseIdle.totalTicks == 0u,
				 "closed network domains returned TickOutcome::sleepUntilEvent() and executed 0 idle ticks" );
		require( clientDriver.sleepReturns() >= 1ull && serverDriver.sleepReturns() >= 1ull,
				 "sleepReturns telemetry recorded on both drivers" );

		require( scope.count() == 0u,
				 "fx lifecycle + kqueue + SystemScheduler + EventBus + coarse batch + deadline rekey + teardown MUST "
				 "perform 0 heap allocations" );
	}

	std::printf( "[PASS] 7. engine::fx Effects + SystemScheduler / EventBus / kqueue Event-Driven Lifecycle "
				 "(0 idle ticks, 12-pkt coarse batch=1 event, deadline+fx rekey epoch=2, 0 allocs)\n" );
}

// ============================================================================
// Proof 8: End-to-End Two-Endpoint Live Loopback Suite (IPv4 & IPv6):
//          Ordinary Delta Replication + Deterministic GGPO Rollback +
//          15% UDP Loss & Reordering + Live Rekey + Bidirectional Pinning +
//          Rogue Peer Rejection + Reconnect After Drop (0 Steady-State Allocs)
// ============================================================================
struct RollbackPlayerInput {
	int16_t moveX = 0;
	int16_t moveY = 0;
	uint16_t buttons = 0u;
	uint16_t pad = 0u;

	[[nodiscard]] constexpr bool operator==( const RollbackPlayerInput& ) const noexcept = default;
};
static_assert( sizeof( RollbackPlayerInput ) == 8u );
static_assert( std::has_unique_object_representations_v<RollbackPlayerInput> );

struct RollbackArenaState {
	int32_t posX[2]{ 0, 0 };
	int32_t posY[2]{ 0, 0 };
	int32_t velX[2]{ 0, 0 };
	int32_t velY[2]{ 0, 0 };
	uint32_t score[2]{ 0u, 0u };
	uint32_t frameHash = 0u;
	uint32_t tickCount = 0u;
};
static_assert( sizeof( RollbackArenaState ) == 48u );
static_assert( std::has_unique_object_representations_v<RollbackArenaState> );

[[nodiscard]] RollbackPlayerInput deterministicRollbackInput( uint32_t playerIdx, int32_t frame ) noexcept {
	const uint32_t u = static_cast<uint32_t>( frame ) * 2654435761u + ( playerIdx + 1u ) * 0x9E3779B9u;
	RollbackPlayerInput in{};
	in.moveX = static_cast<int16_t>( static_cast<int32_t>( ( u >> 4u ) % 9u ) - 4 );
	in.moveY = static_cast<int16_t>( static_cast<int32_t>( ( u >> 12u ) % 9u ) - 4 );
	in.buttons = static_cast<uint16_t>( ( u >> 20u ) & 0x0Fu );
	return in;
}

void stepRollbackArena( RollbackArenaState& st, std::span<const RollbackPlayerInput> inputs, int32_t frame ) noexcept {
	for ( size_t p = 0u; p < 2u && p < inputs.size(); ++p ) {
		st.velX[p] = ( st.velX[p] * 7 ) / 8 + int32_t( inputs[p].moveX ) * 16;
		st.velY[p] = ( st.velY[p] * 7 ) / 8 + int32_t( inputs[p].moveY ) * 16;
		st.posX[p] += st.velX[p];
		st.posY[p] += st.velY[p];
		if ( ( inputs[p].buttons & 1u ) != 0u )
			st.score[p] += 3u;
	}
	// Nonlinear two-player coupling (64-bit intermediate, zero signed overflow UB) so any remote
	// input misprediction guarantees rollback correction.
	const int64_t dx = int64_t( st.posX[0] ) - int64_t( st.posX[1] );
	const int64_t dy = int64_t( st.posY[0] ) - int64_t( st.posY[1] );
	const uint32_t distMix = static_cast<uint32_t>( ( dx * dx + dy * dy ) & 0xFFFFll );
	if ( ( distMix & 0x1Fu ) == 0u ) {
		st.score[0] += 1u;
		st.score[1] += 1u;
	}
	st.frameHash = ( st.frameHash * 16777619u ) ^ distMix ^ static_cast<uint32_t>( frame ) ^
				   static_cast<uint32_t>( st.posX[0] ^ st.posY[1] );
	++st.tickCount;
}

void runEndToEndReplicationAndRollbackSuite( const SocketTransportAndHandshakeConfig& baseCfg, bool useIpv6 ) {
	const char* familyLabel = useIpv6 ? "IPv6" : "IPv4";
	const SocketAddress bindAny = useIpv6 ? SocketAddress::loopbackV6( 0u ) : SocketAddress::loopbackV4( 0u );

	ConfigRegistry registry;
	auto edrCfgRes = engine::network::frontier::EncryptedDeltaReplicationConfig::loadDefaultConfig( registry );
	require( bool( edrCfgRes ), "load EncryptedDeltaReplicationConfig" );
	auto rbCfgRes =
		engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( registry );
	require( bool( rbCfgRes ), "load RollbackNetcodeCloudAndPortalStreamingConfig" );

	SocketTransportAndHandshakeConfig sockCfg = baseCfg;
	sockCfg.socket.maxDatagramBytes = 1500u;
	sockCfg.socket.mtuPayloadBytes = 1400u;
	sockCfg.session.rekeyAfterPackets = 45u;
	sockCfg.session.rekeyAfterMs = 60000.0;
	sockCfg.session.previousEpochGraceMs = 5000.0;

	const auto srvStatic = generateX25519Keypair();
	const auto cliStatic = generateX25519Keypair();

	engine::events::EventBus bus;
	engine::tick::SystemScheduler scheduler( bus, /*enableParallel=*/false );

	NetSessionEndpoint server;
	NetSessionEndpoint client;
	require( bool( server.init( sockCfg, NoiseRole::Responder, srvStatic, NoisePattern::XX, {}, 0.0 ) ),
			 "init e2e server endpoint" );
	require( bool( client.init( sockCfg, NoiseRole::Initiator, cliStatic, NoisePattern::XX, {}, 0.0 ) ),
			 "init e2e client endpoint" );

	// Attach LiveDeltaReplicationBridge on BOTH peers (0 pre-shared keys!)
	LiveDeltaReplicationBridge serverRepl;
	LiveDeltaReplicationBridge clientRepl;
	require( bool( serverRepl.init( *edrCfgRes.value(), &server ) ), "init server LiveDeltaReplicationBridge" );
	require( bool( clientRepl.init( *edrCfgRes.value(), &client ) ), "init client LiveDeltaReplicationBridge" );

	// Attach LiveRollbackSessionBridge on BOTH peers over the SAME live Noise_XX UDP socket!
	RollbackArenaState initArena{};
	initArena.posX[0] = -1000;
	initArena.posX[1] = 1000;
	LiveRollbackSessionBridge<RollbackArenaState, RollbackPlayerInput> serverRb;
	LiveRollbackSessionBridge<RollbackArenaState, RollbackPlayerInput> clientRb;
	require( bool( serverRb.init( *rbCfgRes.value(), 0u, 2u, initArena, &server ) ),
			 "init server LiveRollbackSessionBridge" );
	require( bool( clientRb.init( *rbCfgRes.value(), 1u, 2u, initArena, &client ) ),
			 "init client LiveRollbackSessionBridge" );

	// Wire Event-Driven SystemScheduler drivers + EventBus observer
	NetSessionSchedulerDriver serverDriver;
	NetSessionSchedulerDriver clientDriver;
	serverDriver.registerWithScheduler( scheduler, bus, 1u, 1u, &server, "E2EServerNet", 20u );
	clientDriver.registerWithScheduler( scheduler, bus, 2u, 2u, &client, "E2EClientNet", 21u );
	NetEventObserverState obs{};
	registerNetObserverDomain( scheduler, 3u, &obs );

	// Bind server via engine::fx + pin client static key
	const NetSessionService srvInitSvc{ &server, 0.0 };
	auto srvBindRes = pinRemoteIdentityEffect( cliStatic.publicKey )
						  .andThen( [bindAny]( const engine::fx::Unit& ) { return bindSocketEffect( bindAny ); } )
						  .run( srvInitSvc );
	require( bool( srvBindRes ), "fx pin+bind e2e server" );
	const SocketAddress srvAddr = srvBindRes.value();

	// Wire real-UDP impairment proxy between client and server (both IPv4 & IPv6!)
	UdpImpairmentProxy proxy;
	proxy.init( sockCfg.socket, srvAddr, useIpv6, 256u, useIpv6 ? 0x600DCAFE12345678ull : 0x400DFACE87654321ull );
	proxy.setImpairment( 0.0, 0.0, 0.0 );

	// Bind & connect client via engine::fx (with pinned server static key!)
	const NetSessionService cliInitSvc{ &client, 0.0 };
	auto cliConnRes = pinRemoteIdentityEffect( srvStatic.publicKey )
						  .andThen( [bindAny, proxyAddr = proxy.clientFaceAddress()]( const engine::fx::Unit& ) {
							  return bindAndConnectNoiseEffect( bindAny, proxyAddr );
						  } )
						  .run( cliInitSvc );
	require( bool( cliConnRes ), "fx pin+bind+connect e2e client through real UDP proxy" );

	auto pumpAll = [&]( uint64_t advanceNs ) {
		const double tMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		proxy.pump( tMs );
		(void)serverDriver.wakeIfSocketReady( scheduler, 0u );
		(void)clientDriver.wakeIfSocketReady( scheduler, 0u );
		(void)scheduler.advanceBy( advanceNs );
		const double tAfterMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		proxy.pump( tAfterMs );
		if ( serverDriver.wakeIfSocketReady( scheduler, 0u ) || clientDriver.wakeIfSocketReady( scheduler, 0u ) )
			(void)scheduler.advanceBy( 500'000ull );
	};

	for ( int i = 0; i < 32; ++i ) {
		if ( server.state() == SessionState::Established && client.state() == SessionState::Established &&
			 obs.connectedCount >= 2u ) {
			break;
		}
		pumpAll( 1'000'000ull );
	}
	require( server.state() == SessionState::Established && client.state() == SessionState::Established,
			 "e2e Noise_XX handshake established through real UDP proxy" );
	require( server.isFrontierTransportInitialized() && client.isFrontierTransportInitialized(),
			 "e2e Frontier transport auto-initialized via Noise HKDF keys" );
	require( obs.connectedCount == 2u && obs.lastConnectedFamily == ( useIpv6 ? 6u : 4u ),
			 "e2e NetPeerConnectedEvent verified for IPv4/IPv6" );
	const auto firstHandshakeHash = client.handshakeHash();

	// Prepare 24 dynamic ECS entities for live ordinary delta replication
	constexpr size_t kEntityCount = 24u;
	std::vector<engine::network::frontier::ReplicatedEntityState> serverEntities( kEntityCount );
	std::vector<engine::network::frontier::ReplicatedEntityState> clientEntities( kEntityCount );
	for ( size_t i = 0u; i < kEntityCount; ++i ) {
		serverEntities[i].entityId = static_cast<uint32_t>( 1000u + i );
		serverEntities[i].pos = { static_cast<float>( i ) * 2.5f - 25.0f, 1.0f, static_cast<float>( i % 6u ) * 3.0f };
		serverEntities[i].vel = { 1.5f, 0.0f, -0.5f };
		serverEntities[i].rot = { 0.0f, 0.0f, 0.0f, 1.0f };
		serverEntities[i].ownerPeerId = ( i == 0u ) ? 1u : 0u;
		serverEntities[i].stateFlags = static_cast<uint16_t>( 0x0100u + i );
		serverEntities[i].customPayload = static_cast<uint16_t>( i * 7u );
		clientEntities[i].ownerPeerId = serverEntities[i].ownerPeerId;
	}
	const engine::network::frontier::RelevancyViewer viewer{ 1u, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };

	// Enable real 15% UDP packet loss + 18..44ms variable delay/reordering (guaranteed rollback + reorder)!
	proxy.setImpairment( 0.15, 18.0, 26.0 );

	constexpr int32_t kTargetRollbackFrames = 84;
	uint32_t replTick = 0u;

	{
		AllocScope scope; // PROVE 0 STEADY-STATE HEAP ALLOCATIONS across dual Replication + Rollback + Rekey + Loss!

		for ( int iter = 0; iter < 160; ++iter ) {
			const double nowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;

			// 1. Advance & replicate 24 ECS entities for first 60 ticks under 15% loss & reordering
			if ( replTick < 60u ) {
				++replTick;
				const float t = static_cast<float>( replTick ) * 0.05f;
				for ( size_t i = 0u; i < kEntityCount; ++i ) {
					const float fi = static_cast<float>( i );
					serverEntities[i].pos.x += 0.25f * std::cos( t + fi * 0.2f );
					serverEntities[i].pos.y = 1.0f + 0.5f * std::sin( t + fi * 0.3f );
					serverEntities[i].pos.z += 0.15f * std::sin( t * 0.7f + fi * 0.15f );
					serverEntities[i].vel.x = 2.0f * std::cos( t + fi * 0.2f );
					serverEntities[i].vel.z = 1.5f * std::sin( t * 0.7f + fi * 0.15f );
					const float halfA = 0.25f * ( t + fi * 0.1f );
					serverEntities[i].rot = { 0.0f, std::sin( halfA ), 0.0f, std::cos( halfA ) };
					serverEntities[i].customPayload = static_cast<uint16_t>( ( replTick * 13u + i ) & 0xFFFFu );
				}
				require( bool( serverRepl.sendEntityDeltaTick( nowMs, replTick, viewer, serverEntities ) ),
						 "server sendEntityDeltaTick over impaired Noise_XX UDP" );
			} else {
				serverRepl.pollBaselineAcks();
			}

			// 2. Step BOTH GGPO rollback peers over the SAME live Noise_XX UDP session under 15% loss & reordering!
			if ( serverRb.engine().currentFrame() < kTargetRollbackFrames ) {
				const auto p0In = deterministicRollbackInput( 0u, serverRb.engine().currentFrame() );
				require( bool( serverRb.stepAndSyncFrame( p0In, 1u, nowMs, stepRollbackArena ) ),
						 "server rollback stepAndSyncFrame succeeded without desync" );
			} else {
				require( bool( serverRb.flushResimulation( stepRollbackArena ) ), "server rollback flush" );
				(void)serverRb.sendInputBundle( 1u, nowMs );
			}

			if ( clientRb.engine().currentFrame() < kTargetRollbackFrames ) {
				const auto p1In = deterministicRollbackInput( 1u, clientRb.engine().currentFrame() );
				require( bool( clientRb.stepAndSyncFrame( p1In, 0u, nowMs, stepRollbackArena ) ),
						 "client rollback stepAndSyncFrame succeeded without desync" );
			} else {
				require( bool( clientRb.flushResimulation( stepRollbackArena ) ), "client rollback flush" );
				(void)clientRb.sendInputBundle( 0u, nowMs );
			}

			// 3. Pump real-UDP impairment proxy + kqueue wakes + SystemScheduler (16 ms frame step)
			pumpAll( 8'000'000ull );
			const double midMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
			require( bool( clientRepl.pollAndApplyDeltas( midMs, clientEntities ) ),
					 "client pollAndApplyDeltas under loss/reorder" );
			serverRepl.pollBaselineAcks();
			pumpAll( 8'000'000ull );

			if ( replTick >= 60u && serverRb.engine().currentFrame() >= kTargetRollbackFrames &&
				 clientRb.engine().currentFrame() >= kTargetRollbackFrames ) {
				break;
			}
		}

		// Final convergence drain (0% loss, 0ms delay) so both peers exchange final bundles, checksums & snapshot!
		proxy.setImpairment( 0.0, 0.0, 0.0 );
		for ( int drain = 0; drain < 48; ++drain ) {
			const double nowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
			if ( drain == 0 ) {
				++replTick;
				require( bool( serverRepl.sendEntityDeltaTick( nowMs, replTick, viewer, serverEntities, 0u,
															   /*forceReliableKeyframe=*/true ) ),
						 "server final convergence reliable keyframe" );
			}
			if ( serverRb.engine().currentFrame() < kTargetRollbackFrames ) {
				const auto p0In = deterministicRollbackInput( 0u, serverRb.engine().currentFrame() );
				require( bool( serverRb.stepAndSyncFrame( p0In, 1u, nowMs, stepRollbackArena ) ),
						 "server drain rollback step" );
			} else {
				require( bool( serverRb.flushResimulation( stepRollbackArena ) ), "server drain flushResimulation" );
				(void)serverRb.sendInputBundle( 1u, nowMs );
			}
			if ( clientRb.engine().currentFrame() < kTargetRollbackFrames ) {
				const auto p1In = deterministicRollbackInput( 1u, clientRb.engine().currentFrame() );
				require( bool( clientRb.stepAndSyncFrame( p1In, 0u, nowMs, stepRollbackArena ) ),
						 "client drain rollback step" );
			} else {
				require( bool( clientRb.flushResimulation( stepRollbackArena ) ), "client drain flushResimulation" );
				(void)clientRb.sendInputBundle( 0u, nowMs );
			}

			pumpAll( 8'000'000ull );
			const double afterMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
			require( bool( clientRepl.pollAndApplyDeltas( afterMs, clientEntities ) ), "client drain apply deltas" );
			serverRepl.pollBaselineAcks();

			if ( serverRb.engine().currentFrame() == kTargetRollbackFrames &&
				 clientRb.engine().currentFrame() == kTargetRollbackFrames &&
				 serverRb.engine().confirmedFrame() >= kTargetRollbackFrames - 1 &&
				 clientRb.engine().confirmedFrame() >= kTargetRollbackFrames - 1 &&
				 clientRepl.lastDecodedTick() == replTick &&
				 server.state() == SessionState::Established && client.state() == SessionState::Established ) {
				break;
			}
		}

		require( scope.count() == 0u,
				 "End-to-end live IPv4/IPv6 Replication + Rollback + Loss/Reorder + Rekey + Scheduler MUST perform 0 "
				 "steady-state heap allocations" );
	}

	// Verify impairment actually exercised real UDP drops & reordering!
	require( proxy.totalDropped() > 0ull && proxy.totalReordered() > 0ull,
			 "real-UDP impairment proxy genuinely dropped and reordered encrypted datagrams" );

	// Verify Ordinary ECS Delta Replication convergence!
	require( serverRepl.telemetry().snapshotsSent >= 60ull && clientRepl.telemetry().snapshotsDecoded >= 15ull &&
				 serverRepl.telemetry().baselineAcksReceived >= 5ull,
			 "delta replication delivered snapshots & baseline ACKs under 15% UDP loss & reordering" );
	require( clientRepl.lastDecodedTick() == replTick, "client converged to server's latest replicated tick" );
	for ( size_t i = 0u; i < kEntityCount; ++i ) {
		const auto& se = serverEntities[i];
		const auto& ce = clientEntities[i];
		require( ce.entityId == se.entityId && ce.stateFlags == se.stateFlags &&
					 ce.customPayload == se.customPayload,
				 "replicated entity ID, flags, and customPayload match exactly" );
		require( std::fabs( ce.pos.x - se.pos.x ) < 0.05f && std::fabs( ce.pos.y - se.pos.y ) < 0.05f &&
					 std::fabs( ce.pos.z - se.pos.z ) < 0.05f,
				 "replicated entity position converged within quantization tolerance" );
		require( std::fabs( ce.vel.x - se.vel.x ) < 0.15f && std::fabs( ce.vel.z - se.vel.z ) < 0.15f,
				 "replicated entity velocity converged within quantization tolerance" );
	}

	// Verify Deterministic GGPO Rollback convergence & bit-exact SHA-256 checksum agreement!
	require( serverRb.engine().currentFrame() == kTargetRollbackFrames &&
				 clientRb.engine().currentFrame() == kTargetRollbackFrames,
			 "both GGPO rollback peers reached target frame over impaired live UDP" );
	require( ( serverRb.engine().telemetry().rollbacksTriggered + clientRb.engine().telemetry().rollbacksTriggered ) >
				 0ull &&
				 ( serverRb.engine().telemetry().mispredictionsDetected +
				   clientRb.engine().telemetry().mispredictionsDetected ) > 0ull,
			 "genuine GGPO mispredictions & rollbacks triggered and recovered over live impaired UDP" );
	require( serverRb.engine().telemetry().desyncsDetected == 0ull &&
				 clientRb.engine().telemetry().desyncsDetected == 0ull && serverRb.telemetry().desyncErrors == 0ull &&
				 clientRb.telemetry().desyncErrors == 0ull,
			 "0 GGPO desyncs across impaired live Noise_XX UDP session" );
	require( std::memcmp( &serverRb.engine().state(), &clientRb.engine().state(), sizeof( RollbackArenaState ) ) == 0,
			 "server and client GGPO final simulation state is BIT-EXACT identical!" );
	const auto srvChk = serverRb.engine().checksumForFrame( kTargetRollbackFrames );
	const auto cliChk = clientRb.engine().checksumForFrame( kTargetRollbackFrames );
	require( srvChk.valid && cliChk.valid && srvChk.hasSha256 && cliChk.hasSha256 && srvChk.matches( cliChk ),
			 "server and client final FNV-1a + SHA-256 state checksums match bit-exact" );

	// Verify Live Mid-Session Key Rotation occurred during active replication + rollback!
	require( client.txEpoch() >= 2u && server.rxEpoch() >= 2u && server.txEpoch() >= 2u && client.rxEpoch() >= 2u,
			 "live mid-session Rekey rotated keys multiple epochs during active replication + rollback" );
	require( obs.rekeyedCount >= 2u && obs.totalFrontierPacketsNotified > 0u && obs.totalRollbackPacketsNotified > 0u,
			 "EventBus observer received NetPeerRekeyedEvent + Frontier & Rollback batch notifications" );

	// ========================================================================
	// Drop -> Rogue Unpinned Client Rejection -> Authentic Reconnect -> Post-Reconnect Replication -> Teardown
	// ========================================================================
	const uint32_t disconnectsBefore = obs.disconnectedCount;
	const double dropNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
	const NetSessionService cliDropSvc{ &client, dropNowMs };
	require( bool( teardownSessionEffect( /*keepSocketOpen=*/true ).run( cliDropSvc ) ),
			 "client disconnected cleanly keeping socket open for reconnect" );
	for ( int i = 0; i < 10; ++i ) {
		if ( server.state() == SessionState::Closed && obs.disconnectedCount >= disconnectsBefore + 2u )
			break;
		clientDriver.wakeNow( scheduler );
		pumpAll( 1'000'000ull );
	}
	require( client.state() == SessionState::Closed && server.state() == SessionState::Closed,
			 "both peers reached Closed after drop" );
	require( obs.disconnectedCount >= disconnectsBefore + 2u,
			 "NetPeerDisconnectedEvent fired for both peers on drop" );
	proxy.clearQueue();

	// Prepare server to accept reconnect on the SAME bound socket (preserving pinned cliStatic.publicKey!).
	const double prepNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
	const NetSessionService srvPrepSvc{ &server, prepNowMs };
	require( bool( prepareReconnectEffect().run( srvPrepSvc ) ),
			 "server prepareReconnectEffect reset cleanly to Disconnected preserving identity pin" );
	require( server.state() == SessionState::Disconnected, "server ready in Disconnected for reconnect" );

	// Negative control: Rogue client with unpinned static identity MUST be rejected by server!
	{
		const auto rogueStatic = generateX25519Keypair();
		NetSessionEndpoint rogue;
		require( bool( rogue.init( sockCfg, NoiseRole::Initiator, rogueStatic, NoisePattern::XX, {}, prepNowMs ) ),
				 "init rogue unpinned client" );
		require( bool( rogue.bind( bindAny ) ), "bind rogue client" );
		require( bool( rogue.connect( srvAddr, prepNowMs ) ), "rogue initiates Noise_XX against pinned server" );
		const uint64_t authFailsBefore = server.telemetry().handshakeAuthFailures;
		for ( int i = 0; i < 12; ++i ) {
			(void)server.pollIo( prepNowMs + double( i ), 5u );
			(void)rogue.pollIo( prepNowMs + double( i ), 5u );
			if ( server.telemetry().handshakeAuthFailures > authFailsBefore )
				break;
		}
		require( server.telemetry().handshakeAuthFailures > authFailsBefore,
				 "pinned server rejected unpinned rogue client static identity!" );
		require( server.state() == SessionState::Disconnected,
				 "server automatically returned to Disconnected after rejecting rogue peer" );
		(void)rogue.close( prepNowMs );
	}

	// Authentic client reconnects via reconnectNoiseEffect (preserving its pinned server key!)
	const uint32_t connectsBeforeReconnect = obs.connectedCount;
	const double reconnNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
	const NetSessionService cliReconnSvc{ &client, reconnNowMs };
	auto reconnRes = reconnectNoiseEffect( proxy.clientFaceAddress() ).run( cliReconnSvc );
	require( bool( reconnRes ), "authentic client reconnectNoiseEffect initiated fresh Noise_XX handshake" );
	for ( int i = 0; i < 32; ++i ) {
		if ( server.state() == SessionState::Established && client.state() == SessionState::Established &&
			 obs.connectedCount >= connectsBeforeReconnect + 2u ) {
			break;
		}
		pumpAll( 1'000'000ull );
	}
	require( server.state() == SessionState::Established && client.state() == SessionState::Established,
			 "authentic client reconnected cleanly after drop over live UDP" );
	require( client.handshakeHash() == server.handshakeHash() && client.handshakeHash() != firstHandshakeHash,
			 "reconnected session established brand-new forward-secret handshakeHash" );
	require( client.telemetry().reconnectsCompleted >= 1ull && server.telemetry().reconnectsCompleted >= 1ull,
			 "reconnectsCompleted telemetry recorded on both peers" );
	require( obs.connectedCount >= connectsBeforeReconnect + 2u,
			 "EventBus emitted fresh NetPeerConnectedEvent on both peers after reconnect" );

	// Verify ordinary delta replication resumes seamlessly post-reconnect!
	serverRepl.resetBaselineTracking();
	clientRepl.resetBaselineTracking();
	for ( size_t i = 0u; i < kEntityCount; ++i ) {
		serverEntities[i].pos.x += 12.5f;
		serverEntities[i].customPayload = static_cast<uint16_t>( 0x9000u + i );
	}
	for ( int post = 0; post < 10; ++post ) {
		const double nowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
		if ( post < 3 ) {
			++replTick;
			require( bool( serverRepl.sendEntityDeltaTick( nowMs, replTick, viewer, serverEntities ) ),
					 "post-reconnect server delta snapshot" );
		}
		pumpAll( 4'000'000ull );
		require( bool( clientRepl.pollAndApplyDeltas( static_cast<double>( scheduler.nowNs() ) * 1e-6, clientEntities ) ),
				 "post-reconnect client apply delta" );
		if ( clientRepl.lastDecodedTick() == replTick && post >= 2 )
			break;
	}
	for ( size_t i = 0u; i < kEntityCount; ++i ) {
		require( clientEntities[i].customPayload == static_cast<uint16_t>( 0x9000u + i ) &&
					 std::fabs( clientEntities[i].pos.x - serverEntities[i].pos.x ) < 0.05f,
				 "post-reconnect ECS replication converged cleanly" );
	}

	// Final clean authenticated teardown via teardownSessionEffect
	const double finalNowMs = static_cast<double>( scheduler.nowNs() ) * 1e-6;
	const NetSessionService cliFinalSvc{ &client, finalNowMs };
	require( bool( teardownSessionEffect( /*keepSocketOpen=*/false ).run( cliFinalSvc ) ),
			 "final authenticated teardown closed client" );
	for ( int i = 0; i < 10; ++i ) {
		if ( server.state() == SessionState::Closed )
			break;
		clientDriver.wakeNow( scheduler );
		pumpAll( 1'000'000ull );
	}
	require( client.state() == SessionState::Closed && server.state() == SessionState::Closed,
			 "final authenticated teardown closed both peers cleanly" );

	std::printf( "[PASS] 8. E2E Live %s UDP: Delta Replication + GGPO Rollback + 15%% Loss/Reorder "
				 "(dropped=%llu, reordered=%llu, rollbacks=%llu+%llu, desyncs=0, epochs=%u, reconnect=OK, 0 allocs)\n",
				 familyLabel, static_cast<unsigned long long>( proxy.totalDropped() ),
				 static_cast<unsigned long long>( proxy.totalReordered() ),
				 static_cast<unsigned long long>( serverRb.engine().telemetry().rollbacksTriggered ),
				 static_cast<unsigned long long>( clientRb.engine().telemetry().rollbacksTriggered ),
				 unsigned( client.txEpoch() ) );
}

} // namespace

int main() {
	try {
		std::printf( "=== OrraMetal Socket Transport, X25519 ECDH, HKDF-SHA256 & Noise Handshake Verification ===\n" );
		const SocketTransportAndHandshakeConfig cfg = testStrictConfigAndOverrides();
		testRfc7748X25519AndLowOrderRejection();
		testRfc5869HkdfSha256();
		testStandaloneNoisePatterns();
		runLiveLoopbackSessionSuite( cfg, /*useIpv6=*/false );
		runLiveLoopbackSessionSuite( cfg, /*useIpv6=*/true );
		testFrontierTransportIntegration( cfg );
		testFxEffectsAndSchedulerEventLifecycle( cfg );
		runEndToEndReplicationAndRollbackSuite( cfg, /*useIpv6=*/false );
		runEndToEndReplicationAndRollbackSuite( cfg, /*useIpv6=*/true );

		std::printf( "ALL %u SOCKET TRANSPORT & HANDSHAKE CHECKS PASSED!\n", gChecksPassed );
		return 0;
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "ERROR: %s\n", ex.what() );
		return 1;
	}
}
