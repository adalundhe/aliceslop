// Verification suite for OrraMetal Breadth Tier 4 Lane 1:
//   - OrraMetal/Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.h
//   - OrraMetal/Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp
//   - OrraMetal/Engine/Config/Network/Frontier/rollback_netcode_cloud_and_portal_streaming_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_seq_cst );
		gTrackAllocs.store( true, std::memory_order_seq_cst );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_seq_cst ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_seq_cst );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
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
using namespace engine::network::frontier;

uint32_t gChecksPassed = 0u;
uint32_t gFailures = 0u;

void check( bool cond, std::string_view msg ) {
	if ( !cond ) {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		std::cerr << "[FAIL] " << msg << "\n";
		++gFailures;
	} else {
		++gChecksPassed;
	}
}

void checkNear( double actual, double expected, double eps, std::string_view msg ) {
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || std::fabs( actual - expected ) > eps ) {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		std::cerr << "[FAIL] " << msg << " (actual=" << actual << ", expected=" << expected << ", eps=" << eps
				  << ")\n";
		++gFailures;
	} else {
		++gChecksPassed;
	}
}

[[nodiscard]] Sha256Digest digestFromHex( std::string_view hex ) {
	Sha256Digest out{};
	auto hexNibble = []( char c ) -> uint8_t {
		if ( c >= '0' && c <= '9' ) {
			return static_cast<uint8_t>( c - '0' );
		}
		if ( c >= 'a' && c <= 'f' ) {
			return static_cast<uint8_t>( 10 + ( c - 'a' ) );
		}
		if ( c >= 'A' && c <= 'F' ) {
			return static_cast<uint8_t>( 10 + ( c - 'A' ) );
		}
		return 0u;
	};
	for ( size_t i = 0u; i < kSha256DigestBytes && ( i * 2u + 1u ) < hex.size(); ++i ) {
		out.bytes[i] =
			static_cast<uint8_t>( ( hexNibble( hex[i * 2u] ) << 4u ) | hexNibble( hex[i * 2u + 1u] ) );
	}
	return out;
}

[[nodiscard]] std::span<const uint8_t> asBytes( std::string_view sv ) noexcept {
	return std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( sv.data() ), sv.size() );
}

// ============================================================================
// 1. Independent Cryptographic & Checksum Oracles (FIPS 180-4, RFC 4231, FNV-1a)
// ============================================================================
void testCryptoOracles() {
	// FIPS 180-4 SHA-256 test vectors.
	{
		const Sha256Digest hEmpty = crypto_rs::sha256( asBytes( "" ) );
		const Sha256Digest expEmpty =
			digestFromHex( "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );
		check( hEmpty.constantTimeEquals( expEmpty ), "SHA-256('') matches FIPS 180-4" );

		const Sha256Digest hAbc = crypto_rs::sha256( asBytes( "abc" ) );
		const Sha256Digest expAbc =
			digestFromHex( "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
		check( hAbc.constantTimeEquals( expAbc ), "SHA-256('abc') matches FIPS 180-4" );

		const Sha256Digest h448 =
			crypto_rs::sha256( asBytes( "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq" ) );
		const Sha256Digest exp448 =
			digestFromHex( "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" );
		check( h448.constantTimeEquals( exp448 ), "SHA-256(448-bit) matches FIPS 180-4" );
	}

	// RFC 4231 HMAC-SHA256 Test Case 1 & Test Case 2.
	{
		std::array<uint8_t, 20> key1{};
		key1.fill( 0x0bu );
		const Sha256Digest mac1 = crypto_rs::hmacSha256( key1, asBytes( "Hi There" ) );
		const Sha256Digest exp1 =
			digestFromHex( "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7" );
		check( mac1.constantTimeEquals( exp1 ), "HMAC-SHA256 RFC 4231 TC1 exact match" );

		const Sha256Digest mac2 =
			crypto_rs::hmacSha256( asBytes( "Jefe" ), asBytes( "what do ya want for nothing?" ) );
		const Sha256Digest exp2 =
			digestFromHex( "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );
		check( mac2.constantTimeEquals( exp2 ), "HMAC-SHA256 RFC 4231 TC2 exact match" );
	}

	// FNV-1a 64-bit reference vectors.
	{
		check( crypto_rs::fnv1a64( asBytes( "" ) ) == 0xcbf29ce484222325ull,
			   "FNV-1a 64('') matches reference" );
		check( crypto_rs::fnv1a64( asBytes( "foobar" ) ) == 0x85944171f73967e8ull,
			   "FNV-1a 64('foobar') matches reference" );
	}
}

// ============================================================================
// 2. Mirrored JSON Config, Upward Overrides, Negative Overrides & Zero-Cost Opt-In
// ============================================================================
RollbackNetcodeCloudAndPortalStreamingConfig testMirroredConfigAndOptInZeroCost() {
	ConfigRegistry reg;
	auto defaultRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( reg );
	check( static_cast<bool>( defaultRes ), "default mirrored config loads cleanly" );
	if ( !defaultRes ) {
		std::cerr << "Config load error: " << defaultRes.error().format() << "\n";
		return RollbackNetcodeCloudAndPortalStreamingConfig{};
	}
	const RollbackNetcodeCloudAndPortalStreamingConfig baseCfg = *defaultRes.value();
	check( baseCfg.enabled, "default config enabled == true" );
	check( baseCfg.rollback.maxRollbackFrames == 16u, "default max_rollback_frames == 16" );
	check( baseCfg.rollback.stateRingCapacity == 64u, "default state_ring_capacity == 64" );
	check( baseCfg.mmoAoi.bandwidthBudgetBytesPerTick == 2048u,
		   "default bandwidth_budget_bytes_per_tick == 2048" );
	check( baseCfg.crdtUgc.requireManifestSignature, "default require_manifest_signature == true" );
	check( baseCfg.portalStreaming.httpChunkRangeBytes == 65536u, "default http_chunk_range_bytes == 65536" );

	// Upward programmatic override reaches parsed config.
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			"Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
			R"({"rollback":{"max_rollback_frames":24,"state_ring_capacity":96},"mmo_aoi":{"bandwidth_budget_bytes_per_tick":4096}})" );
		auto ovRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( ovReg );
		check( static_cast<bool>( ovRes ), "upward override loads cleanly" );
		if ( ovRes ) {
			check( ovRes.value()->rollback.maxRollbackFrames == 24u,
				   "override applied max_rollback_frames == 24" );
			check( ovRes.value()->rollback.stateRingCapacity == 96u,
				   "override applied state_ring_capacity == 96" );
			check( ovRes.value()->mmoAoi.bandwidthBudgetBytesPerTick == 4096u,
				   "override applied bandwidth_budget_bytes_per_tick == 4096" );
		}
	}

	// Negative override 1: unknown/misspelled key rejected by finishStrict().
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"rollback":{"typo_unknown_key":42}})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::UnknownKey,
			   "unknown key rejected with ConfigErrorCode::UnknownKey" );
	}

	// Negative override 2: schema_version mismatch rejected.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"schema_version":2})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::SchemaVersionMismatch,
			   "wrong schema_version rejected with SchemaVersionMismatch" );
	}

	// Negative override 3: cross-field range violations rejected.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"mmo_aoi":{"near_radius_m":150.0,"mid_radius_m":100.0}})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "near_radius_m >= mid_radius_m rejected with RangeViolation" );
	}
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"mmo_aoi":{"hash_table_buckets":3000}})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "non-power-of-two hash_table_buckets rejected with RangeViolation" );
	}
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"rollback":{"max_rollback_frames":64,"state_ring_capacity":64}})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "state_ring_capacity < max_rollback_frames + 2 rejected with RangeViolation" );
	}

	// Negative override 4: missing required key rejected via loadFromMemory.
	{
		ConfigRegistry badReg;
		auto badRes = badReg.loadFromMemory<RollbackNetcodeCloudAndPortalStreamingConfig>(
			"missing_key_case", R"({"schema_version":1,"enabled":true})", "<test-missing>" );
		check( !badRes && badRes.error().code == ConfigErrorCode::MissingRequiredKey,
			   "missing required nested object rejected with MissingRequiredKey" );
	}

	// Negative override 5: non-finite JSON token rejected.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"mmo_aoi":{"cell_size_m":NaN}})" );
		auto badRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::ParseError,
			   "non-finite NaN JSON token rejected with ParseError" );
	}

	// Opt-in zero-cost: enabled == false performs 0 heap allocations and returns Disabled cleanly.
	{
		ConfigRegistry disReg;
		disReg.setEngineOverrideJson( "Network/Frontier/RollbackNetcodeCloudAndPortalStreaming",
									  R"({"enabled":false})" );
		auto disRes = RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( disReg );
		check( static_cast<bool>( disRes ) && !disRes.value()->enabled, "disabled config loads cleanly" );

		struct TinyState {
			int32_t x = 0;
		};
		struct TinyInput {
			int32_t dx = 0;
			bool operator==( const TinyInput& ) const noexcept = default;
		};

		GgpoRollbackEngine<TinyState, TinyInput> rb;
		MmoSpatialAoiGrid aoi;
		EntitySnapshotInterpolator interp;
		LagCompensatedRewindHistory rewind;
		CdnPortalWorldStreamer streamer;

		uint64_t optInAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			check( static_cast<bool>( rb.initialize( *disRes.value(), 0u, 2u, TinyState{} ) ),
				   "disabled rollback initialize succeeds" );
			check( static_cast<bool>( aoi.initialize( *disRes.value() ) ), "disabled AOI initialize succeeds" );
			check( static_cast<bool>( interp.initialize( *disRes.value() ) ),
				   "disabled interp initialize succeeds" );
			check( static_cast<bool>( rewind.initialize( *disRes.value() ) ),
				   "disabled rewind initialize succeeds" );
			check( static_cast<bool>( streamer.initialize( *disRes.value(), 1u ) ),
				   "disabled streamer initialize succeeds" );

			auto subRes = rb.submitLocalInput( TinyInput{ 1 } );
			check( !subRes && subRes.error() == RollbackStreamingError::Disabled,
				   "disabled rollback submit returns Disabled" );
			AoiTickReport rep{};
			std::array<AoiReplicationEntry, 4> entries{};
			auto aoiRes = aoi.buildViewerReplicationSet( AoiViewerState{}, 1ull, entries, rep );
			check( !aoiRes && aoiRes.error() == RollbackStreamingError::Disabled,
				   "disabled AOI tick returns Disabled" );
			std::array<CdnChunkFetchRequest, 4> reqs{};
			auto stRes = streamer.planPrefetch( RsVec3f{}, RsVec3f{}, reqs );
			check( !stRes && stRes.error() == RollbackStreamingError::Disabled,
				   "disabled portal streamer plan returns Disabled" );
			optInAllocs = probe.allocations();
		}
		check( optInAllocs == 0ull, "opt-in disabled subsystems perform 0 heap allocations" );
	}

	return baseCfg;
}

// ============================================================================
// 3. Deterministic 2-Peer GGPO Rollback (15% Packet Loss, 80 ms Jitter, 0 Allocs)
// ============================================================================
struct FighterState {
	int32_t posX = 0; // Fixed-point millimeters
	int32_t posY = 0;
	int32_t velX = 0;
	int32_t velY = 0;
	int32_t health = 1000;
	int32_t cooldown = 0;
	uint32_t score = 0u;
	uint32_t pad = 0u;

	[[nodiscard]] bool operator==( const FighterState& ) const noexcept = default;
};

struct DuelState {
	int32_t frameCounter = 0;
	uint32_t eventHash = 0x13579BDFu;
	std::array<FighterState, 2> fighters{};

	[[nodiscard]] bool operator==( const DuelState& ) const noexcept = default;
};

struct DuelInput {
	int8_t moveX = 0;
	int8_t moveY = 0;
	uint8_t buttons = 0u;
	uint8_t reserved = 0u;

	[[nodiscard]] bool operator==( const DuelInput& ) const noexcept = default;
};

static_assert( std::is_trivially_copyable_v<DuelState> );
static_assert( std::is_trivially_copyable_v<DuelInput> );

void stepDeterministicDuel( DuelState& st, std::span<const DuelInput> inputs, int32_t frame ) noexcept {
	st.frameCounter = frame + 1;
	for ( size_t p = 0u; p < 2u; ++p ) {
		const DuelInput in = inputs[p];
		FighterState& f = st.fighters[p];
		f.velX = ( f.velX * 7 ) / 8 + static_cast<int32_t>( in.moveX ) * 120;
		f.velY = ( f.velY * 7 ) / 8 + static_cast<int32_t>( in.moveY ) * 120;
		f.posX = std::clamp( f.posX + f.velX, -50000, 50000 );
		f.posY = std::clamp( f.posY + f.velY, -50000, 50000 );
		if ( f.cooldown > 0 ) {
			--f.cooldown;
		}
		if ( ( in.buttons & 1u ) != 0u && f.cooldown == 0 ) {
			const size_t oppIdx = 1u - p;
			FighterState& opp = st.fighters[oppIdx];
			const int64_t dx = static_cast<int64_t>( opp.posX - f.posX );
			const int64_t dy = static_cast<int64_t>( opp.posY - f.posY );
			if ( dx * dx + dy * dy <= 400000000ll ) {
				opp.health = std::max( 0, opp.health - 35 );
				f.score += 10u;
			}
			f.cooldown = 6;
		}
		if ( ( in.buttons & 2u ) != 0u ) {
			f.velX += static_cast<int32_t>( in.moveX ) * 60;
		}
		st.eventHash = ( st.eventHash * 16777619u ) ^ static_cast<uint32_t>( f.posX ) ^
					   ( static_cast<uint32_t>( f.health ) << 11u ) ^ static_cast<uint32_t>( frame );
	}
}

[[nodiscard]] DuelInput syntheticPlayerInput( uint32_t playerIdx, int32_t frame ) noexcept {
	DuelInput in{};
	const uint32_t phase = static_cast<uint32_t>( frame ) * 2654435761u + playerIdx * 97531u;
	const uint32_t dirBucket = ( phase >> 24u ) % 5u;
	in.moveX = ( dirBucket == 0u ) ? -1 : ( ( dirBucket == 1u ) ? 1 : ( ( dirBucket == 2u ) ? 0 : 1 ) );
	in.moveY = ( ( phase >> 16u ) % 3u == 0u ) ? -1 : ( ( ( phase >> 16u ) % 3u == 1u ) ? 1 : 0 );
	in.buttons =
		static_cast<uint8_t>( ( ( frame + static_cast<int32_t>( playerIdx * 3u ) ) % 7 == 0 ) ? 1u : 0u );
	if ( ( frame % 13 ) == static_cast<int32_t>( playerIdx ) ) {
		in.buttons |= 2u;
	}
	return in;
}

DuelInput customRepeatHoldPredictor( uint32_t /*playerIdx*/, int32_t /*targetFrame*/,
									 const DuelInput& lastConfirmed, void* userData ) noexcept {
	if ( userData != nullptr ) {
		++( *static_cast<uint32_t*>( userData ) );
	}
	DuelInput predicted = lastConfirmed;
	predicted.buttons &= static_cast<uint8_t>( ~1u ); // Do not speculatively repeat one-shot attack button.
	return predicted;
}

void testGgpoRollbackConvergenceAndDesync( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
	constexpr int32_t kTotalFrames = 240;
	constexpr double kTickMs = 1000.0 / 60.0;

	DuelState initial{};
	initial.fighters[0].posX = -4000;
	initial.fighters[1].posX = 4000;

	// Build exact deterministic ground-truth oracle with matching startup input delay frames.
	const int32_t delay = static_cast<int32_t>( cfg.rollback.inputDelayFrames );
	std::vector<DuelInput> scriptP0( static_cast<size_t>( kTotalFrames + delay + 8 ), DuelInput{} );
	std::vector<DuelInput> scriptP1( static_cast<size_t>( kTotalFrames + delay + 8 ), DuelInput{} );
	for ( int32_t f = 0; f < kTotalFrames; ++f ) {
		scriptP0[static_cast<size_t>( f + delay )] = syntheticPlayerInput( 0u, f );
		scriptP1[static_cast<size_t>( f + delay )] = syntheticPlayerInput( 1u, f );
	}

	DuelState oracleState = initial;
	for ( int32_t f = 0; f < kTotalFrames; ++f ) {
		const std::array<DuelInput, 2> stepInputs = { scriptP0[static_cast<size_t>( f )],
													  scriptP1[static_cast<size_t>( f )] };
		stepDeterministicDuel( oracleState, stepInputs, f );
	}
	const Sha256Digest oracleSha = crypto_rs::sha256Pod( oracleState );
	const uint64_t oracleFnv = crypto_rs::fnv1a64Pod( oracleState );

	// 2-peer live loopback rollback test: 15% packet loss, 20 ms base latency, 80 ms jitter.
	GgpoRollbackEngine<DuelState, DuelInput> peer0;
	GgpoRollbackEngine<DuelState, DuelInput> peer1;
	check( static_cast<bool>( peer0.initialize( cfg, 0u, 2u, initial ) ), "peer0 initialize" );
	check( static_cast<bool>( peer1.initialize( cfg, 1u, 2u, initial ) ), "peer1 initialize" );

	using PacketT = GgpoInputPacket<DuelInput, 32u>;
	DeterministicPacketChannel<PacketT> ch0to1;
	DeterministicPacketChannel<PacketT> ch1to0;
	check( static_cast<bool>( ch0to1.initialize( 128u, 0xC0FFEE1234567890ull, 0.15, 20.0, 80.0 ) ),
		   "ch0to1 initialize (15% loss, 80 ms jitter)" );
	check( static_cast<bool>( ch1to0.initialize( 128u, 0xFACEFEED87654321ull, 0.15, 20.0, 80.0 ) ),
		   "ch1to0 initialize (15% loss, 80 ms jitter)" );

	uint64_t rollbackLoopAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;

		double simTimeMs = 0.0;
		PacketT pkt{};
		bool anyError = false;

		for ( int32_t step = 0; step < 1200; ++step ) {
			const bool bothDone =
				( peer0.currentFrame() >= kTotalFrames && peer1.currentFrame() >= kTotalFrames &&
				  peer0.confirmedFrame() >= kTotalFrames - 1 && peer1.confirmedFrame() >= kTotalFrames - 1 );
			if ( bothDone ) {
				break;
			}

			// Deliver ready packets from ch1to0 -> peer0 and ch0to1 -> peer1.
			while ( ch1to0.pollReady( simTimeMs, pkt ) ) {
				if ( !peer0.ingestIncomingPacket( pkt ) ) {
					anyError = true;
				}
			}
			while ( ch0to1.pollReady( simTimeMs, pkt ) ) {
				if ( !peer1.ingestIncomingPacket( pkt ) ) {
					anyError = true;
				}
			}

			if ( !peer0.resimulateIfNeeded( stepDeterministicDuel ) ) {
				anyError = true;
			}
			if ( !peer1.resimulateIfNeeded( stepDeterministicDuel ) ) {
				anyError = true;
			}

			// Peer 0 advances if under frame-advantage / prediction-window threshold.
			if ( peer0.currentFrame() < kTotalFrames && !peer0.mustWaitForRemoteInput() &&
				 peer0.recommendedStallFrames() == 0 ) {
				const int32_t f0 = peer0.currentFrame();
				if ( !peer0.submitLocalInput( syntheticPlayerInput( 0u, f0 ) ) ) {
					anyError = true;
				}
				if ( !peer0.advanceFrame( stepDeterministicDuel ) ) {
					anyError = true;
				}
			}

			// Peer 1 advances if under frame-advantage / prediction-window threshold.
			if ( peer1.currentFrame() < kTotalFrames && !peer1.mustWaitForRemoteInput() &&
				 peer1.recommendedStallFrames() == 0 ) {
				const int32_t f1 = peer1.currentFrame();
				if ( !peer1.submitLocalInput( syntheticPlayerInput( 1u, f1 ) ) ) {
					anyError = true;
				}
				if ( !peer1.advanceFrame( stepDeterministicDuel ) ) {
					anyError = true;
				}
			}

			// Emit redundant input bundles + confirmed state checksums every tick.
			if ( peer0.buildOutgoingPacket( 1u, pkt ) ) {
				if ( !ch0to1.send( simTimeMs, pkt ) ) {
					anyError = true;
				}
			}
			if ( peer1.buildOutgoingPacket( 0u, pkt ) ) {
				if ( !ch1to0.send( simTimeMs, pkt ) ) {
					anyError = true;
				}
			}

			simTimeMs += kTickMs;
		}

		// Final resimulation flush once all frames up to kTotalFrames - 1 are confirmed.
		if ( !peer0.resimulateIfNeeded( stepDeterministicDuel ) ||
			 !peer1.resimulateIfNeeded( stepDeterministicDuel ) ) {
			anyError = true;
		}

		rollbackLoopAllocs = probe.allocations();
		check( !anyError, "2-peer rollback simulation completed with zero protocol errors" );
	}

	check( rollbackLoopAllocs == 0ull, "rollback steady-state loop performed 0 heap allocations" );
	check( peer0.currentFrame() == kTotalFrames && peer1.currentFrame() == kTotalFrames,
		   "both peers reached exact target frame 240" );
	check( peer0.confirmedFrame() >= kTotalFrames - 1 && peer1.confirmedFrame() >= kTotalFrames - 1,
		   "both peers confirmed all inputs through frame 239" );

	// Prove real packet loss, real jitter-induced reordering, and real rollbacks occurred.
	check( ch0to1.stats().droppedPackets > 0ull && ch1to0.stats().droppedPackets > 0ull,
		   "simulated 15% packet loss dropped packets on both links" );
	check( ch0to1.stats().reorderedPackets > 0ull || ch1to0.stats().reorderedPackets > 0ull,
		   "simulated 80 ms jitter reordered packets in flight" );
	check( peer0.telemetry().rollbacksTriggered > 0ull && peer1.telemetry().rollbacksTriggered > 0ull,
		   "both peers performed live rollbacks on remote misprediction" );
	check( peer0.telemetry().totalFramesResimulated > 0ull && peer1.telemetry().totalFramesResimulated > 0ull,
		   "both peers resimulated frames on rollback" );

	// Bit-exact state & checksum convergence across both peers AND independent oracle.
	check( std::memcmp( &peer0.state(), &peer1.state(), sizeof( DuelState ) ) == 0,
		   "peer0 and peer1 converged to BIT-EXACT identical DuelState" );
	check( std::memcmp( &peer0.state(), &oracleState, sizeof( DuelState ) ) == 0,
		   "peer0 converged BIT-EXACT to zero-latency ground-truth oracle" );

	const FrameChecksumRecord c0 = peer0.checksumForFrame( kTotalFrames );
	const FrameChecksumRecord c1 = peer1.checksumForFrame( kTotalFrames );
	check( c0.valid && c1.valid && c0.matches( c1 ), "peer0 and peer1 rolling FNV/SHA-256 checksums match" );
	check( c0.fnv64 == oracleFnv && c0.sha256.constantTimeEquals( oracleSha ),
		   "peer checksums match independent oracle FNV-1a and SHA-256" );
	check( peer0.telemetry().desyncsDetected == 0ull && peer1.telemetry().desyncsDetected == 0ull,
		   "zero desyncs across converged 2-peer session" );
	check( static_cast<bool>( peer0.verifyConfirmedChecksum( c1 ) ),
		   "explicit cross-peer checksum verification passes" );

	// Custom input predictor callback + frame-advantage pacing check.
	{
		GgpoRollbackEngine<DuelState, DuelInput> pCustom;
		check( static_cast<bool>( pCustom.initialize( cfg, 0u, 2u, initial ) ), "custom predictor peer init" );
		uint32_t predictorCalls = 0u;
		pCustom.setCustomPredictor( &customRepeatHoldPredictor, &predictorCalls );
		for ( int32_t f = 0; f < 8; ++f ) {
			(void)pCustom.submitLocalInput( syntheticPlayerInput( 0u, f ) );
			check( static_cast<bool>( pCustom.advanceFrame( stepDeterministicDuel ) ),
				   "custom predictor advance" );
		}
		check( predictorCalls > 0u, "custom input predictor invoked for unreceived remote frames" );
		pCustom.updateRemoteFrameAdvantage( 0 ); // Advantage = 8 > maxFrameAdvantage (4)
		check( pCustom.recommendedStallFrames() == 4,
			   "frame-advantage pacing requests stall when ahead > max" );
	}

	// Adversarial Desync Detector Proof: deliberate 1-bit divergence must trigger DesyncDetected.
	{
		GgpoRollbackEngine<DuelState, DuelInput> cleanPeer;
		GgpoRollbackEngine<DuelState, DuelInput> corruptedPeer;
		check( static_cast<bool>( cleanPeer.initialize( cfg, 0u, 2u, initial ) ),
			   "desync test cleanPeer init" );
		check( static_cast<bool>( corruptedPeer.initialize( cfg, 1u, 2u, initial ) ),
			   "desync test corruptedPeer init" );

		auto corruptedSim = []( DuelState& st, std::span<const DuelInput> inputs, int32_t frame ) noexcept {
			stepDeterministicDuel( st, inputs, frame );
			if ( frame == 10 ) {
				st.fighters[0].posX ^= 1; // Inject 1-bit silent divergence.
			}
		};

		for ( int32_t f = 0; f < 16; ++f ) {
			const DuelInput in0 = syntheticPlayerInput( 0u, f );
			const DuelInput in1 = syntheticPlayerInput( 1u, f );
			(void)cleanPeer.submitLocalInput( in0 );
			(void)corruptedPeer.submitLocalInput( in1 );
			const int32_t schedFrame = f + delay;
			(void)cleanPeer.receiveRemoteInput( 1u, schedFrame, in1 );
			(void)corruptedPeer.receiveRemoteInput( 0u, schedFrame, in0 );
			check( static_cast<bool>( cleanPeer.advanceFrame( stepDeterministicDuel ) ), "cleanPeer step" );
			check( static_cast<bool>( corruptedPeer.advanceFrame( corruptedSim ) ), "corruptedPeer step" );
		}
		const FrameChecksumRecord corruptedRec = corruptedPeer.checksumForFrame( 12 );
		auto desyncRes = cleanPeer.verifyConfirmedChecksum( corruptedRec );
		check( !desyncRes && desyncRes.error() == RollbackStreamingError::DesyncDetected,
			   "1-bit state divergence detected with RollbackStreamingError::DesyncDetected" );
		check( cleanPeer.telemetry().desyncsDetected == 1ull, "desync counter incremented on mismatch" );
	}

	std::printf(
		"[OK] GGPO Rollback: frames=%d, p0_rollbacks=%llu (maxDepth=%u), p1_rollbacks=%llu (maxDepth=%u), "
		"dropped=%llu+%llu, reordered=%llu+%llu, allocs=%llu\n",
		kTotalFrames, static_cast<unsigned long long>( peer0.telemetry().rollbacksTriggered ),
		peer0.telemetry().maxRollbackDepth,
		static_cast<unsigned long long>( peer1.telemetry().rollbacksTriggered ),
		peer1.telemetry().maxRollbackDepth, static_cast<unsigned long long>( ch0to1.stats().droppedPackets ),
		static_cast<unsigned long long>( ch1to0.stats().droppedPackets ),
		static_cast<unsigned long long>( ch0to1.stats().reorderedPackets ),
		static_cast<unsigned long long>( ch1to0.stats().reorderedPackets ),
		static_cast<unsigned long long>( rollbackLoopAllocs ) );
}

// ============================================================================
// 4. MMO Spatial AOI Grid, Byte Budget, Interpolation & Rewind Hitbox History
// ============================================================================
void testMmoAoiInterpolationAndLagComp( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
	// Configure tight byte budget (384 B/tick) so priority queue & starvation fairness are stressed.
	RollbackNetcodeCloudAndPortalStreamingConfig aoiCfg = cfg;
	aoiCfg.mmoAoi.bandwidthBudgetBytesPerTick = 384u;

	MmoSpatialAoiGrid grid;
	EntitySnapshotInterpolator interp;
	LagCompensatedRewindHistory rewind;
	check( static_cast<bool>( grid.initialize( aoiCfg ) ), "AOI grid init" );
	check( static_cast<bool>( interp.initialize( aoiCfg ) ), "EntitySnapshotInterpolator init" );
	check( static_cast<bool>( rewind.initialize( aoiCfg ) ), "LagCompensatedRewindHistory init" );

	// Populate 40 Near (<=45m), 20 Mid (45..120m), 20 Far (120..260m), 40 Culled (>260m).
	for ( uint32_t i = 0u; i < 40u; ++i ) {
		AoiEntityState e{};
		e.entityId = 100u + i;
		e.position = RsVec3f{
			0.0f, 0.0f, ( i < 20u ) ? ( 5.0f + float( i ) * 1.5f ) : -( 5.0f + float( i - 20u ) * 1.5f ) };
		e.importanceWeight = ( i == 0u ) ? 3.0f : 1.0f;
		check( static_cast<bool>( grid.upsertEntity( e ) ), "upsert near entity" );
	}
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		AoiEntityState e{};
		e.entityId = 200u + i;
		e.position = RsVec3f{ 0.0f, 0.0f, 60.0f + float( i ) * 2.5f };
		check( static_cast<bool>( grid.upsertEntity( e ) ), "upsert mid entity" );
	}
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		AoiEntityState e{};
		e.entityId = 300u + i;
		e.position = RsVec3f{ 0.0f, 0.0f, 140.0f + float( i ) * 5.0f };
		check( static_cast<bool>( grid.upsertEntity( e ) ), "upsert far entity" );
	}
	for ( uint32_t i = 0u; i < 40u; ++i ) {
		AoiEntityState e{};
		e.entityId = 400u + i;
		e.position = RsVec3f{ 0.0f, 0.0f, 320.0f + float( i ) * 15.0f };
		check( static_cast<bool>( grid.upsertEntity( e ) ), "upsert distant culled entity" );
	}
	check( grid.activeEntityCount() == 120u, "120 active AOI entities registered" );

	// Non-finite boundary check.
	{
		AoiEntityState bad{};
		bad.entityId = 9999u;
		bad.position = RsVec3f{ std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f };
		auto badRes = grid.upsertEntity( bad );
		check( !badRes && badRes.error() == RollbackStreamingError::NonFiniteInput,
			   "AOI rejects NaN entity position" );
	}

	const AoiViewerState viewer{ 1u, RsVec3f{ 0.0f, 0.0f, 0.0f }, RsVec3f{ 0.0f, 0.0f, 1.0f }, RsVec3f{} };
	std::array<AoiReplicationEntry, 128> outEntries{};
	std::array<bool, 450> seenEntity{};
	seenEntity.fill( false );

	uint64_t aoiLoopAllocs = 0ull;
	bool budgetAlwaysHonored = true;
	bool distantNeverSent = true;
	bool allFinitePriority = true;
	uint32_t firstTickTopEntityId = 0u;
	uint32_t totalSentOverTicks = 0u;

	{
		ScopedZeroAllocProbe probe;

		for ( uint64_t tick = 1ull; tick <= 120ull; ++tick ) {
			// Move entity 100 slightly each tick to exercise O(1) spatial hash bucket updates.
			AoiEntityState moved{};
			moved.entityId = 100u;
			moved.position = RsVec3f{ 0.0f, 0.0f, 5.0f + 0.1f * static_cast<float>( tick % 10ull ) };
			moved.importanceWeight = 3.0f;
			moved.lastUpdatedTick = tick;
			(void)grid.upsertEntity( moved );

			AoiTickReport rep{};
			auto res = grid.buildViewerReplicationSet( viewer, tick, outEntries, rep );
			if ( !res || rep.bytesUsed > aoiCfg.mmoAoi.bandwidthBudgetBytesPerTick ) {
				budgetAlwaysHonored = false;
			}
			const uint32_t count = res ? res.value() : 0u;
			totalSentOverTicks += count;
			if ( tick == 1ull && count > 0u ) {
				firstTickTopEntityId = outEntries[0].entityId;
			}
			for ( uint32_t i = 0u; i < count; ++i ) {
				if ( outEntries[i].entityId >= 400u ) {
					distantNeverSent = false;
				}
				if ( !std::isfinite( outEntries[i].priorityScore ) ||
					 !std::isfinite( outEntries[i].distanceM ) ) {
					allFinitePriority = false;
				}
				if ( outEntries[i].entityId < seenEntity.size() ) {
					seenEntity[outEntries[i].entityId] = true;
				}
			}
		}

		// Exercise steady-state interpolation + lag-comp rewind inside zero-alloc probe.
		for ( uint32_t t = 0u; t < 30u; ++t ) {
			const double ts = static_cast<double>( t ) / 60.0;
			const float x = 20.0f * static_cast<float>( ts );
			(void)interp.pushSnapshot( 77u, ts, RsVec3f{ x, 1.0f, 0.0f }, RsVec3f{ 20.0f, 0.0f, 0.0f } );
			RewindHitboxSample hb{};
			hb.timestampSec = ts;
			hb.center = RsVec3f{ x, 1.0f, 0.0f };
			hb.halfExtents = RsVec3f{ 0.5f, 1.0f, 0.5f };
			hb.radiusM = 1.0f;
			hb.tick = t;
			(void)rewind.recordHitbox( 77u, hb );
		}

		aoiLoopAllocs = probe.allocations();
	}

	check( aoiLoopAllocs == 0ull,
		   "AOI + interpolation + rewind steady-state loops performed 0 heap allocations" );
	check( budgetAlwaysHonored, "AOI strictly honored per-tick byte budget (<= 384 B) on every tick" );
	check( distantNeverSent, "AOI filtered out all distant (> 260 m) entities" );
	check( allFinitePriority, "AOI emitted zero NaN/Inf priority or distance values" );
	check( firstTickTopEntityId == 100u,
		   "closest high-importance in-cone entity (100) prioritized #1 on tick 1" );
	check( totalSentOverTicks > 0u, "AOI sent replicated entities across ticks" );

	// Starvation check: every Near/Mid/Far entity (100..139, 200..219, 300..319) gets serviced over 120 ticks.
	uint32_t starvedCount = 0u;
	for ( uint32_t id = 100u; id < 140u; ++id ) {
		if ( !seenEntity[id] ) {
			++starvedCount;
		}
	}
	for ( uint32_t id = 200u; id < 220u; ++id ) {
		if ( !seenEntity[id] ) {
			++starvedCount;
		}
	}
	for ( uint32_t id = 300u; id < 320u; ++id ) {
		if ( !seenEntity[id] ) {
			++starvedCount;
		}
	}
	check( starvedCount == 0u, "starvation-free priority aging serviced all 80 in-range AOI entities" );

	// Verify tier update-frequency throttling directly with generous budget.
	{
		MmoSpatialAoiGrid freqGrid;
		check( static_cast<bool>( freqGrid.initialize( cfg ) ), "freqGrid init" );
		auto makeEnt = []( uint32_t id, float z ) {
			AoiEntityState e{};
			e.entityId = id;
			e.position = RsVec3f{ 0.0f, 0.0f, z };
			return e;
		};
		check( static_cast<bool>( freqGrid.upsertEntity( makeEnt( 1u, 20.0f ) ) ), "freqGrid near" );
		check( static_cast<bool>( freqGrid.upsertEntity( makeEnt( 2u, 80.0f ) ) ), "freqGrid mid" );
		check( static_cast<bool>( freqGrid.upsertEntity( makeEnt( 3u, 200.0f ) ) ), "freqGrid far" );
		uint32_t sendsNear = 0u;
		uint32_t sendsMid = 0u;
		uint32_t sendsFar = 0u;
		for ( uint64_t tick = 1ull; tick <= 24ull; ++tick ) {
			AoiTickReport rep{};
			auto res = freqGrid.buildViewerReplicationSet( viewer, tick, outEntries, rep );
			check( static_cast<bool>( res ), "freqGrid tick ok" );
			for ( uint32_t i = 0u; i < res.value(); ++i ) {
				if ( outEntries[i].entityId == 1u ) {
					++sendsNear;
				} else if ( outEntries[i].entityId == 2u ) {
					++sendsMid;
				} else if ( outEntries[i].entityId == 3u ) {
					++sendsFar;
				}
			}
		}
		check( sendsNear == 24u, "near tier replicates every tick (24/24)" );
		check( sendsMid == 8u, "mid tier throttles to every 3 ticks (8/24)" );
		check( sendsFar == 3u, "far tier throttles to every 8 ticks (3/24)" );
	}

	// Verify sub-tick entity snapshot interpolation accuracy (renderTime = 0.370 -> evalTime = 0.310 -> x
	// = 6.2).
	{
		auto sampRes = interp.sampleInterpolated( 77u, 0.370 );
		check( static_cast<bool>( sampRes ), "interpolation sample succeeded" );
		if ( sampRes ) {
			checkNear( sampRes.value().position.x, 6.2, 1e-4, "interpolated x matches exact sub-tick 6.2 m" );
			checkNear( sampRes.value().position.y, 1.0, 1e-4, "interpolated y matches exact 1.0 m" );
		}
	}

	// Verify lag-compensated server rewind finds exact sub-tick historical position & clamps abusive rewind.
	{
		const double serverNowSec = 29.0 / 60.0; // ~0.48333 s (entity at x = 9.667 m)
		const double shotTimeSec = 0.375;		 // 108.33 ms rewind, non-tick-aligned -> exact x = 7.50 m
		auto hitRes = rewind.validateRayHit( 77u, serverNowSec, shotTimeSec, RsVec3f{ 7.5f, 1.0f, -10.0f },
											 RsVec3f{ 0.0f, 0.0f, 1.0f }, 50.0f );
		check( static_cast<bool>( hitRes ), "lag-comp rewind raycast ok" );
		if ( hitRes ) {
			check( hitRes.value().hit, "rewound ray hit exact historical target position" );
			check( !hitRes.value().rewindClamped, "108 ms rewind within 250 ms limit is not clamped" );
			checkNear( hitRes.value().rewoundCenter.x, 7.5, 1e-4, "rewoundCenter.x == 7.50 m exact" );
			checkNear( hitRes.value().rayDistanceM, 9.5, 1e-4, "ray hit front face at 9.5 m" );
		}

		// Aiming at current position (x = 9.667) at historical shot time 0.375 must miss.
		auto missRes = rewind.validateRayHit( 77u, serverNowSec, shotTimeSec, RsVec3f{ 9.67f, 1.0f, -10.0f },
											  RsVec3f{ 0.0f, 0.0f, 1.0f }, 50.0f );
		check( static_cast<bool>( missRes ) && !missRes.value().hit,
			   "shot aimed at present position misses rewound historical hitbox" );

		// Negative control: abusive 450 ms rewind (> 250 ms max) must be clamped to serverNow - 0.250 s.
		auto clampRes =
			rewind.validateRayHit( 77u, serverNowSec, serverNowSec - 0.450, RsVec3f{ 0.0f, 1.0f, -10.0f },
								   RsVec3f{ 0.0f, 0.0f, 1.0f }, 50.0f );
		check( static_cast<bool>( clampRes ), "excessive rewind returns clamped result" );
		if ( clampRes ) {
			check( clampRes.value().rewindClamped, "450 ms rewind flagged as rewindClamped == true" );
			checkNear( clampRes.value().resolvedTimeSec, serverNowSec - 0.250, 1e-6,
					   "clamped resolvedTimeSec == serverNow - max_rewind_ms" );
		}
	}

	std::printf( "[OK] MMO AOI & LagComp: active=120, sent120Ticks=%u, starved=%u, allocs=%llu\n",
				 totalSentOverTicks, starvedCount, static_cast<unsigned long long>( aoiLoopAllocs ) );
}

// ============================================================================
// 5. CRDT Cloud Save Lattice Proofs & Signed/SHA-256 UGC Mod Verifier
// ============================================================================
void testCrdtAndUgcVerifier( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
	// Shared base save synced across 3 offline devices (Replica 0, 1, 2).
	CrdtCloudSaveDocument baseDoc;
	baseDoc.initialize( cfg );
	check( static_cast<bool>( baseDoc.setIntRegister( "chapter", 1, 100ull, 0u ) ), "base int reg" );
	check( static_cast<bool>( baseDoc.setStringRegister( "checkpoint", "harbor_gate", 100ull, 0u ) ),
		   "base str reg" );
	check( static_cast<bool>( baseDoc.incrementCounter( "currency", 0u, 500ull ) ), "base pn inc" );
	check( static_cast<bool>( baseDoc.addToSet( "inventory", 101ull, 0u ) ), "base add 101" );
	check( static_cast<bool>( baseDoc.addToSet( "inventory", 102ull, 0u ) ), "base add 102" );

	CrdtCloudSaveDocument devA = baseDoc;
	CrdtCloudSaveDocument devB = baseDoc;
	CrdtCloudSaveDocument devC = baseDoc;

	// Concurrent conflicting offline edits on all 3 devices:
	// Device A (replica 0)
	check( static_cast<bool>( devA.setIntRegister( "chapter", 3, 250ull, 0u ) ), "A chapter=3 ts=250" );
	check( static_cast<bool>( devA.setStringRegister( "checkpoint", "bell_tower", 300ull, 0u ) ),
		   "A checkpoint ts=300 rep=0" );
	check( static_cast<bool>( devA.incrementCounter( "currency", 0u, 120ull ) ), "A +120" );
	check( static_cast<bool>( devA.decrementCounter( "currency", 0u, 40ull ) ), "A -40" );
	check( static_cast<bool>( devA.removeFromSet( "inventory", 101ull ) ), "A removes 101" );
	check( static_cast<bool>( devA.removeFromSet( "inventory", 102ull ) ), "A removes 102" );
	check( static_cast<bool>( devA.addToSet( "inventory", 201ull, 0u ) ), "A adds 201" );

	// Device B (replica 1): same timestamp 300 on checkpoint (higher replicaId wins tie!), re-adds 101
	// concurrently!
	check( static_cast<bool>( devB.setIntRegister( "chapter", 4, 280ull, 1u ) ), "B chapter=4 ts=280" );
	check( static_cast<bool>( devB.setStringRegister( "checkpoint", "lantern_pier", 300ull, 1u ) ),
		   "B checkpoint ts=300 rep=1" );
	check( static_cast<bool>( devB.incrementCounter( "currency", 1u, 75ull ) ), "B +75" );
	check( static_cast<bool>( devB.decrementCounter( "currency", 1u, 25ull ) ), "B -25" );
	check( static_cast<bool>( devB.addToSet( "inventory", 101ull, 1u ) ),
		   "B concurrently re-adds 101 (add-wins)" );
	check( static_cast<bool>( devB.addToSet( "inventory", 202ull, 1u ) ), "B adds 202" );

	// Device C (replica 2)
	check( static_cast<bool>( devC.setIntRegister( "chapter", 2, 220ull, 2u ) ), "C chapter=2 ts=220" );
	check( static_cast<bool>( devC.decrementCounter( "currency", 2u, 30ull ) ), "C -30" );
	check( static_cast<bool>( devC.addToSet( "inventory", 203ull, 2u ) ), "C adds 203" );

	// Prove Commutativity: merge(A, B) == merge(B, A)
	const CrdtCloudSaveDocument ab = CrdtCloudSaveDocument::merged( devA, devB );
	const CrdtCloudSaveDocument ba = CrdtCloudSaveDocument::merged( devB, devA );
	check( ab == ba, "CRDT commutativity: merge(A, B) == merge(B, A)" );
	check( ab.stateDigest().constantTimeEquals( ba.stateDigest() ),
		   "CRDT commutativity: SHA-256 digest(merge(A, B)) == digest(merge(B, A))" );

	// Prove Associativity: merge(merge(A, B), C) == merge(A, merge(B, C))
	const CrdtCloudSaveDocument ab_c = CrdtCloudSaveDocument::merged( ab, devC );
	const CrdtCloudSaveDocument bc = CrdtCloudSaveDocument::merged( devB, devC );
	const CrdtCloudSaveDocument a_bc = CrdtCloudSaveDocument::merged( devA, bc );
	check( ab_c == a_bc, "CRDT associativity: merge(merge(A, B), C) == merge(A, merge(B, C))" );
	check( ab_c.stateDigest().constantTimeEquals( a_bc.stateDigest() ),
		   "CRDT associativity: SHA-256 digests match" );

	// Prove all 6 permutations of (A, B, C) converge identically.
	const CrdtCloudSaveDocument ca_b =
		CrdtCloudSaveDocument::merged( CrdtCloudSaveDocument::merged( devC, devA ), devB );
	const CrdtCloudSaveDocument cb_a =
		CrdtCloudSaveDocument::merged( CrdtCloudSaveDocument::merged( devC, devB ), devA );
	check( ca_b == ab_c && cb_a == ab_c, "all merge permutations converge to identical CRDT document" );

	// Prove Idempotency: merge(X, X) == X and merge(merge(A, B), B) == merge(A, B)
	check( CrdtCloudSaveDocument::merged( devA, devA ) == devA, "CRDT idempotency: merge(A, A) == A" );
	check( CrdtCloudSaveDocument::merged( ab, devB ) == ab,
		   "CRDT idempotency: merge(merge(A, B), B) == merge(A, B)" );
	check( CrdtCloudSaveDocument::merged( ab_c, ab_c ) == ab_c, "CRDT idempotency on full 3-way merge" );

	// Verify semantic merge outcomes independently.
	check( ab_c.getIntRegister( "chapter" ) != nullptr && ab_c.getIntRegister( "chapter" )->value() == 4,
		   "LWW int register picked highest timestamp (chapter=4)" );
	check( ab_c.getStringRegister( "checkpoint" ) != nullptr &&
			   ab_c.getStringRegister( "checkpoint" )->value() == "lantern_pier",
		   "LWW string register broke timestamp tie deterministically via replicaId" );
	// Net currency = 500 + (120 - 40) + (75 - 25) - 30 = 600
	check( ab_c.getCounter( "currency" ) != nullptr && ab_c.getCounter( "currency" )->value() == 600,
		   "PN-Counter converged to exact net sum 600" );
	const OrSet* inv = ab_c.getSet( "inventory" );
	check( inv != nullptr, "OR-Set inventory present" );
	if ( inv != nullptr ) {
		check( inv->contains( 101ull ), "OR-Set add-wins preserved concurrently re-added item 101" );
		check( !inv->contains( 102ull ), "OR-Set removed observed item 102" );
		check( inv->contains( 201ull ) && inv->contains( 202ull ) && inv->contains( 203ull ),
			   "OR-Set retained all offline additions 201, 202, 203" );
	}

	// Signed/SHA-256 UGC Mod-Pack Dependency & Conflict Verifier.
	UgcModManifestVerifier verifier;
	verifier.initialize( cfg );

	const std::string keyStr = "orra-trusted-ugc-signing-key-2026";
	const auto trustedKey = asBytes( keyStr );

	std::vector<uint8_t> blobCore = { 0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u };
	std::vector<uint8_t> blobWeather = { 0xAAu, 0xBBu, 0xCCu, 0xDDu };
	std::vector<uint8_t> blobCity = { 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u };

	auto makeLookup = [&]( const std::vector<uint8_t>& bCore, const std::vector<uint8_t>& bWeather,
						   const std::vector<uint8_t>& bCity ) {
		return [&]( std::string_view modId, std::string_view path ) -> std::optional<std::span<const uint8_t>> {
			if ( modId == "core_lib" && path == "pak/core.bin" ) {
				return std::span<const uint8_t>( bCore );
			}
			if ( modId == "weather_pack" && path == "pak/weather.bin" ) {
				return std::span<const uint8_t>( bWeather );
			}
			if ( modId == "city_expansion" && path == "pak/city.bin" ) {
				return std::span<const uint8_t>( bCity );
			}
			return std::nullopt;
		};
	};

	UgcModManifest mCore{};
	mCore.modId = "core_lib";
	mCore.version = SemVer{ 1u, 2u, 0u };
	mCore.authorId = "studio_core";
	mCore.blobs.push_back(
		UgcAssetBlobEntry{ "pak/core.bin", blobCore.size(), crypto_rs::sha256( blobCore ) } );
	mCore.signatureHmacSha256 = UgcModManifestVerifier::signManifest( mCore, trustedKey );

	UgcModManifest mWeather{};
	mWeather.modId = "weather_pack";
	mWeather.version = SemVer{ 2u, 0u, 0u };
	mWeather.authorId = "atmo_author";
	mWeather.blobs.push_back(
		UgcAssetBlobEntry{ "pak/weather.bin", blobWeather.size(), crypto_rs::sha256( blobWeather ) } );
	mWeather.dependencies.push_back(
		UgcModDependency{ "core_lib", SemVerConstraint{ SemVer{ 1u, 0u, 0u }, SemVer{ 2u, 0u, 0u }, true } } );
	mWeather.signatureHmacSha256 = UgcModManifestVerifier::signManifest( mWeather, trustedKey );

	UgcModManifest mCity{};
	mCity.modId = "city_expansion";
	mCity.version = SemVer{ 1u, 0u, 0u };
	mCity.authorId = "world_author";
	mCity.blobs.push_back(
		UgcAssetBlobEntry{ "pak/city.bin", blobCity.size(), crypto_rs::sha256( blobCity ) } );
	mCity.dependencies.push_back( UgcModDependency{
		"weather_pack", SemVerConstraint{ SemVer{ 2u, 0u, 0u }, SemVer{ 3u, 0u, 0u }, true } } );
	mCity.signatureHmacSha256 = UgcModManifestVerifier::signManifest( mCity, trustedKey );

	// Valid mod pack (submitted out of dependency order to verify deterministic topo sort).
	{
		const std::array<UgcModManifest, 3> pack = { mCity, mWeather, mCore };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, blobWeather, blobCity ), trustedKey );
		check( rep.valid && rep.error == RollbackStreamingError::None,
			   "authentic UGC mod pack verifies cleanly" );
		check( rep.resolvedLoadOrder.size() == 3u && rep.resolvedLoadOrder[0] == "core_lib" &&
				   rep.resolvedLoadOrder[1] == "weather_pack" && rep.resolvedLoadOrder[2] == "city_expansion",
			   "deterministic topological load order resolves dependencies first" );
	}

	// Negative 1: tampered 1 bit in content blob -> HashMismatch.
	{
		std::vector<uint8_t> tamperedWeather = blobWeather;
		tamperedWeather[2] ^= 0x01u;
		const std::array<UgcModManifest, 3> pack = { mCity, mWeather, mCore };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, tamperedWeather, blobCity ), trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::HashMismatch &&
				   rep.offendingModId == "weather_pack",
			   "1-bit tampered blob detected with HashMismatch" );
	}

	// Negative 2: tampered manifest signature -> SignatureMismatch.
	{
		UgcModManifest badSig = mCity;
		badSig.signatureHmacSha256.bytes[0] ^= 0x80u;
		const std::array<UgcModManifest, 3> pack = { badSig, mWeather, mCore };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, blobWeather, blobCity ), trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::SignatureMismatch &&
				   rep.offendingModId == "city_expansion",
			   "tampered HMAC-SHA256 manifest signature detected with SignatureMismatch" );
	}

	// Negative 3: missing dependency -> MissingDependency.
	{
		const std::array<UgcModManifest, 2> pack = { mCity, mWeather };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, blobWeather, blobCity ), trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::MissingDependency &&
				   rep.offendingModId == "weather_pack",
			   "missing dependency core_lib detected with MissingDependency" );
	}

	// Negative 4: SemVer mismatch -> VersionMismatch.
	{
		UgcModManifest oldCore = mCore;
		oldCore.version = SemVer{ 0u, 9u, 0u };
		oldCore.signatureHmacSha256 = UgcModManifestVerifier::signManifest( oldCore, trustedKey );
		const std::array<UgcModManifest, 3> pack = { mCity, mWeather, oldCore };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, blobWeather, blobCity ), trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::VersionMismatch,
			   "out-of-range SemVer dependency detected with VersionMismatch" );
	}

	// Negative 5: explicit mod conflict -> ModConflict.
	{
		UgcModManifest conflictingCity = mCity;
		conflictingCity.conflictsWith.push_back( "core_lib" );
		conflictingCity.signatureHmacSha256 =
			UgcModManifestVerifier::signManifest( conflictingCity, trustedKey );
		const std::array<UgcModManifest, 3> pack = { conflictingCity, mWeather, mCore };
		const UgcVerificationReport rep =
			verifier.verifyModPack( pack, makeLookup( blobCore, blobWeather, blobCity ), trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::ModConflict,
			   "explicit conflict detected with ModConflict" );
	}

	// Negative 6: dependency cycle -> DependencyCycle.
	{
		UgcModManifest cycA{};
		cycA.modId = "mod_a";
		cycA.version = SemVer{ 1u, 0u, 0u };
		cycA.dependencies.push_back(
			UgcModDependency{ "mod_b", SemVerConstraint{ SemVer{ 1u, 0u, 0u }, SemVer{ 2u, 0u, 0u }, true } } );
		cycA.signatureHmacSha256 = UgcModManifestVerifier::signManifest( cycA, trustedKey );

		UgcModManifest cycB{};
		cycB.modId = "mod_b";
		cycB.version = SemVer{ 1u, 0u, 0u };
		cycB.dependencies.push_back(
			UgcModDependency{ "mod_a", SemVerConstraint{ SemVer{ 1u, 0u, 0u }, SemVer{ 2u, 0u, 0u }, true } } );
		cycB.signatureHmacSha256 = UgcModManifestVerifier::signManifest( cycB, trustedKey );

		const std::array<UgcModManifest, 2> cycPack = { cycA, cycB };
		auto emptyLookup = []( std::string_view, std::string_view ) -> std::optional<std::span<const uint8_t>> {
			return std::nullopt;
		};
		const UgcVerificationReport rep = verifier.verifyModPack( cycPack, emptyLookup, trustedKey );
		check( !rep.valid && rep.error == RollbackStreamingError::DependencyCycle,
			   "cyclic dependency graph detected with DependencyCycle" );
	}

	std::printf( "[OK] CRDT Cloud Sync & UGC Verifier: commutativity/associativity/idempotency + 6 tamper/DAG "
				 "guards\n" );
}

// ============================================================================
// 6. CDN Chunk Prefetch Planner, HTTP Range Cache Validation & Atomic Portal Swap
// ============================================================================
void testCdnPrefetchAndAtomicPortalSwap( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
	CdnPortalWorldStreamer streamer;
	check( static_cast<bool>( streamer.initialize( cfg, 1u ) ), "portal streamer init in World 1" );
	check( streamer.activeWorldId() == 1u, "initial active world == 1" );

	// Construct deterministic chunk payloads and SHA-256 digests.
	std::vector<uint8_t> dataW1Ahead( 16384u, 0x3Au );
	std::vector<uint8_t> dataW1Behind( 16384u, 0x5Bu );
	std::vector<uint8_t> dataW2ChunkA( 100000u ); // Spans 2 HTTP ranges (65536 + 34464)
	std::vector<uint8_t> dataW2ChunkB( 40000u );
	for ( size_t i = 0u; i < dataW2ChunkA.size(); ++i ) {
		dataW2ChunkA[i] = static_cast<uint8_t>( ( i * 31u + 7u ) & 0xFFu );
	}
	for ( size_t i = 0u; i < dataW2ChunkB.size(); ++i ) {
		dataW2ChunkB[i] = static_cast<uint8_t>( ( i * 17u + 13u ) & 0xFFu );
	}

	check( static_cast<bool>( streamer.registerChunk(
			   WorldChunkDescriptor{ 101ull, 1u, RsVec3f{ 0.0f, 0.0f, 130.0f }, 16.0f, dataW1Ahead.size(),
									 crypto_rs::sha256( dataW1Ahead ) } ) ),
		   "register W1 ahead chunk 101" );
	check( static_cast<bool>( streamer.registerChunk(
			   WorldChunkDescriptor{ 102ull, 1u, RsVec3f{ 0.0f, 0.0f, -150.0f }, 16.0f, dataW1Behind.size(),
									 crypto_rs::sha256( dataW1Behind ) } ) ),
		   "register W1 behind chunk 102" );
	check( static_cast<bool>( streamer.registerChunk(
			   WorldChunkDescriptor{ 201ull, 2u, RsVec3f{ 0.0f, 0.0f, 0.0f }, 32.0f, dataW2ChunkA.size(),
									 crypto_rs::sha256( dataW2ChunkA ) } ) ),
		   "register W2 portal dest chunk 201 (multi-range)" );
	check( static_cast<bool>( streamer.registerChunk(
			   WorldChunkDescriptor{ 202ull, 2u, RsVec3f{ 40.0f, 0.0f, 0.0f }, 32.0f, dataW2ChunkB.size(),
									 crypto_rs::sha256( dataW2ChunkB ) } ) ),
		   "register W2 portal dest chunk 202" );

	const std::array<uint64_t, 2> destChunks = { 201ull, 202ull };
	check( static_cast<bool>( streamer.registerPortal(
			   PortalDescriptor{ 10u, 1u, 2u, RsVec3f{ 0.0f, 0.0f, 60.0f }, RsVec3f{ 0.0f, 0.0f, -1.0f }, 4.0f,
								 RsVec3f{ 0.0f, 0.0f, 0.0f } },
			   destChunks ) ),
		   "register portal 10 (World 1 -> World 2)" );

	// 1. Moving forward toward portal 10 at +Z: destination chunks 201/202 prioritized above W1 ahead chunk
	// 101,
	//    while behind-viewer chunk 102 is excluded from prefetch queue!
	std::array<CdnChunkFetchRequest, 16> reqs{};
	auto planRes = streamer.planPrefetch( RsVec3f{ 0.0f, 0.0f, 0.0f }, RsVec3f{ 0.0f, 0.0f, 25.0f }, reqs );
	check( static_cast<bool>( planRes ) && planRes.value() == 3u,
		   "prefetch planner scheduled 2 portal destination chunks + 1 ahead velocity-cone chunk" );
	if ( planRes && planRes.value() == 3u ) {
		check( reqs[0].portalDestination && reqs[1].portalDestination,
			   "portal destination chunks placed at top of priority queue" );
		check( reqs[2].chunkId == 101ull && !reqs[2].portalDestination,
			   "ahead-in-velocity-cone chunk 101 queued, behind chunk 102 excluded" );
		check( reqs[0].priorityScore > reqs[2].priorityScore, "portal preload outranks regular world chunk" );
	}

	// 2. Premature swap commit must fail cleanly before destination chunks are resident.
	{
		auto prepEarly = streamer.preparePortalSwap( 10u );
		check( static_cast<bool>( prepEarly ) && !prepEarly.value(),
			   "preparePortalSwap returns false while destination chunks are unloaded" );
		auto commitEarly = streamer.commitPortalSwapAtomic( 10u, 5.0 );
		check( !commitEarly && commitEarly.error() == RollbackStreamingError::PortalSwapNotReady,
			   "commitPortalSwapAtomic refuses swap before chunks are resident" );
		check( streamer.activeWorldId() == 1u, "active world unchanged on refused swap" );
	}

	// 3. HTTP byte-range validation negative controls (truncated payload, out-of-bounds, corrupted hash).
	{
		const HttpByteRange badRange{ 0ull, 65536ull, dataW2ChunkA.size() };
		auto truncRes = streamer.ingestHttpRangeResponse(
			201ull, badRange, std::span<const uint8_t>( dataW2ChunkA.data(), 1024u ) );
		check( !truncRes && truncRes.error() == RollbackStreamingError::RangeValidationFailed,
			   "truncated HTTP 206 byte-range rejected with RangeValidationFailed" );

		const HttpByteRange oobRange{ 90000ull, 20000ull, dataW2ChunkA.size() };
		auto oobRes = streamer.ingestHttpRangeResponse(
			201ull, oobRange, std::span<const uint8_t>( dataW2ChunkA.data(), 20000u ) );
		check( !oobRes && oobRes.error() == RollbackStreamingError::RangeValidationFailed,
			   "out-of-bounds HTTP byte-range rejected with RangeValidationFailed" );

		// Corrupt 1 byte of chunk 202 and verify SHA-256 rejection + retry cleanup.
		std::vector<uint8_t> badChunkB = dataW2ChunkB;
		badChunkB[1234] ^= 0xFFu;
		auto hashErr = streamer.ingestHttpRangeResponse(
			202ull, HttpByteRange{ 0ull, badChunkB.size(), badChunkB.size() }, badChunkB );
		check( !hashErr && hashErr.error() == RollbackStreamingError::HashMismatch,
			   "corrupted CDN chunk rejected with HashMismatch" );
		check( streamer.chunkState( 202ull ) == ChunkResidencyState::Failed,
			   "corrupted chunk transitions explicitly to ChunkResidencyState::Failed" );
	}

	// 4. Deliver valid HTTP ranges (chunk 201 in 2 out-of-order ranges + duplicate range idempotency; retry
	// chunk 202).
	{
		const HttpByteRange r1{ 65536ull, dataW2ChunkA.size() - 65536ull, dataW2ChunkA.size() };
		const HttpByteRange r0{ 0ull, 65536ull, dataW2ChunkA.size() };

		auto s1 = streamer.ingestHttpRangeResponse(
			201ull, r1,
			std::span<const uint8_t>( dataW2ChunkA.data() + 65536u, static_cast<size_t>( r1.lengthBytes ) ) );
		check( static_cast<bool>( s1 ) && s1.value() == ChunkResidencyState::Fetching,
			   "out-of-order range 1 accepted into Fetching state" );
		// Idempotent re-delivery of range 1.
		auto s1Dup = streamer.ingestHttpRangeResponse(
			201ull, r1,
			std::span<const uint8_t>( dataW2ChunkA.data() + 65536u, static_cast<size_t>( r1.lengthBytes ) ) );
		check( static_cast<bool>( s1Dup ) && s1Dup.value() == ChunkResidencyState::Fetching,
			   "duplicate HTTP byte-range delivery is idempotent" );

		auto s0 = streamer.ingestHttpRangeResponse(
			201ull, r0,
			std::span<const uint8_t>( dataW2ChunkA.data(), static_cast<size_t>( r0.lengthBytes ) ) );
		check( static_cast<bool>( s0 ) && s0.value() == ChunkResidencyState::VerifiedResident,
			   "chunk 201 completes SHA-256 verification into VerifiedResident" );

		// Retry chunk 202 with authentic bytes.
		auto sB = streamer.ingestHttpRangeResponse(
			202ull, HttpByteRange{ 0ull, dataW2ChunkB.size(), dataW2ChunkB.size() }, dataW2ChunkB );
		check( static_cast<bool>( sB ) && sB.value() == ChunkResidencyState::VerifiedResident,
			   "chunk 202 retry succeeds into VerifiedResident" );
	}

	// 5. Stage destination world into back buffer and commit atomic zero-hitch double-buffered swap (0
	// allocs!).
	uint64_t swapAllocs = 0ull;
	PortalWorldBufferState committed{};
	{
		ScopedZeroAllocProbe probe;
		auto prepOk = streamer.preparePortalSwap( 10u );
		check( static_cast<bool>( prepOk ) && prepOk.value(),
			   "preparePortalSwap succeeds once all destination chunks are VerifiedResident" );
		check( streamer.activeWorldId() == 1u, "active world stays 1 until atomic commit" );

		auto commitRes = streamer.commitPortalSwapAtomic( 10u, 12.5 );
		check( static_cast<bool>( commitRes ), "commitPortalSwapAtomic succeeds" );
		if ( commitRes ) {
			committed = commitRes.value();
		}
		swapAllocs = probe.allocations();
	}

	check( swapAllocs == 0ull, "atomic double-buffered portal swap performed 0 heap allocations" );
	check( streamer.activeWorldId() == 2u, "active world atomically flipped 1 -> 2" );
	check( committed.activeBufferIndex == 1u, "active double-buffer slot flipped 0 -> 1" );
	check( committed.swapGeneration == 1ull, "swapGeneration incremented to 1" );
	check( committed.swapState == PortalSwapState::Swapped, "portal state transitioned to Swapped" );
	check( committed.residentDestChunks == 2u && committed.requiredDestChunks == 2u,
		   "all required destination chunks verified resident at commit" );
	checkNear( committed.lastCommitTimeSec, 12.5, 1e-9, "lastCommitTimeSec recorded accurately" );

	std::printf(
		"[OK] CDN Prefetch & Atomic Portal Swap: world 1 -> %u, gen=%llu, cachedBytes=%llu, swapAllocs=%llu\n",
		streamer.activeWorldId(), static_cast<unsigned long long>( committed.swapGeneration ),
		static_cast<unsigned long long>( streamer.cachedBytesUsed() ),
		static_cast<unsigned long long>( swapAllocs ) );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			testCryptoOracles();
			const RollbackNetcodeCloudAndPortalStreamingConfig cfg = testMirroredConfigAndOptInZeroCost();
			testGgpoRollbackConvergenceAndDesync( cfg );
			testMmoAoiInterpolationAndLagComp( cfg );
			testCrdtAndUgcVerifier( cfg );
			testCdnPrefetchAndAtomicPortalSwap( cfg );

			std::printf( "\nRollbackNetcodeAndStreamingTest: %u checks passed, %u failed\n", gChecksPassed,
						 gFailures );
			return ( gFailures == 0u ) ? 0 : 1;
		} catch ( const std::exception& ex ) {
			gTrackAllocs.store( false, std::memory_order_seq_cst );
			std::fprintf( stderr, "[EXCEPTION] RollbackNetcodeAndStreamingTest: %s\n", ex.what() );
			return 1;
		}
	}
}
