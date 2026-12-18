// Verification suite for OrraMetal Cutting-Edge Pillar 9:
//   - OrraMetal/Engine/Network/Services/MultiplayerVoipAoiAndLagComp.h
//   - OrraMetal/Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp
//   - OrraMetal/Engine/Config/Network/Services/multiplayer_voip_aoi_and_lag_comp_config.json
//
// Suites:
//   Suite 0: ABI, Mirrored JSON Config Load, Upward Overrides, 5+ Negative Controls, Zero-Cost Disabled Path
//   Suite 1: Spatialized Proximity VoIP Codec + VAD + Out-of-Order Jitter Buffer + PLC + Acoustic Routing
//   Suite 2: Dynamic 1,000-Entity AOI Priority Bandwidth Cap & Seamless Server-Meshing Authority Handoff
//   Suite 3: Server-Side Lag-Compensated Rewind Hitbox Verification & Spoofed-Latency Clamping
//   Suite 4: Deterministic Anti-Cheat SHA-256 Chain Digest & Kinematic Tamper Audit (0 Steady-State Allocs)

#import <Foundation/Foundation.h>

#include "Engine/Audio/Frontier/HardwareRtAcoustics.h"
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <span>
#include <string>
#include <string_view>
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
using namespace engine::network::services;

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

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists(
				 cur / "OrraMetal/Engine/Network/Services/MultiplayerVoipAoiAndLagComp.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) {
		return {};
	}
	return std::string( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
}

double computeSnrDb( std::span<const float> ref, std::span<const float> decoded ) noexcept {
	const size_t n = std::min( ref.size(), decoded.size() );
	double sigPow = 0.0;
	double errPow = 0.0;
	for ( size_t i = 0u; i < n; ++i ) {
		const double s = static_cast<double>( ref[i] );
		const double e = s - static_cast<double>( decoded[i] );
		sigPow += s * s;
		errPow += e * e;
	}
	if ( sigPow <= 1.0e-15 ) {
		return 0.0;
	}
	if ( errPow <= 1.0e-15 ) {
		return 120.0;
	}
	return 10.0 * std::log10( sigPow / errPow );
}

// ============================================================================
// Suite 0: ABI, Mirrored Configs, Upward Overrides, 5 Negative Controls & Zero-Cost
// ============================================================================
MultiplayerVoipAoiAndLagCompConfig testSuite0ConfigOverridesAndDisabled() {
	static_assert( sizeof( VoipPacketHeader ) == 20u );
	static_assert( std::is_trivially_copyable_v<VoipPacketHeader> );
	static_assert( std::is_trivially_copyable_v<AoiEntityState> );
	static_assert( std::is_trivially_copyable_v<HitboxPrimitive> );
	static_assert( std::is_trivially_copyable_v<AntiCheatClientFrame> );

	const std::filesystem::path root = resolveOrraRoot();
	const std::filesystem::path engCfgPath =
		root / "Engine/Config/Network/Services/multiplayer_voip_aoi_and_lag_comp_config.json";
	const std::string engBytes = readFileBytes( engCfgPath );
	check( !engBytes.empty(), "Engine mirrored config file exists and is non-empty" );

	ConfigRegistry reg( root );
	auto defRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( reg );
	check( static_cast<bool>( defRes ), "default Engine config loads cleanly" );
	if ( !defRes ) {
		std::cerr << "Config error: " << defRes.error().format() << "\n";
		return MultiplayerVoipAoiAndLagCompConfig{};
	}

	const MultiplayerVoipAoiAndLagCompConfig baseCfg = *defRes.value();
	check( baseCfg.enabled, "default enabled == true" );
	check( baseCfg.voip.sampleRateHz == 16000u, "default voip.sample_rate_hz == 16000" );
	check( baseCfg.voip.frameSamples == 320u, "default voip.frame_samples == 320" );
	check( baseCfg.voip.quantizationBits == 4u, "default voip.quantization_bits == 4" );
	check( baseCfg.voip.jitterBufferSlots == 16u, "default voip.jitter_buffer_slots == 16" );
	checkNear( baseCfg.voip.vadThresholdDb, -38.0, 1e-4, "default voip.vad_threshold_db == -38" );
	checkNear( baseCfg.aoiAndMeshing.cellSizeM, 32.0, 1e-4, "default aoi.cell_size_m == 32" );
	check( baseCfg.aoiAndMeshing.maxReplicatedEntitiesPerClient == 64u,
		   "default aoi.max_replicated_entities_per_client == 64" );
	checkNear( baseCfg.aoiAndMeshing.handoffMarginM, 4.0, 1e-4, "default aoi.handoff_margin_m == 4" );
	checkNear( baseCfg.lagCompensation.rewindHistoryMs, 300.0, 1e-4, "default lag_comp.rewind_history_ms == 300" );
	checkNear( baseCfg.lagCompensation.maxRewindMs, 250.0, 1e-4, "default lag_comp.max_rewind_ms == 250" );
	check( baseCfg.lagCompensation.maxRewindCapsulesPerEntity == 8u,
		   "default lag_comp.max_rewind_capsules_per_entity == 8" );
	checkNear( baseCfg.antiCheat.maxHorizontalSpeedMps, 14.0, 1e-4,
			   "default anti_cheat.max_horizontal_speed_mps == 14" );
	checkNear( baseCfg.antiCheat.teleportDistanceToleranceM, 2.5, 1e-4,
			   "default anti_cheat.teleport_distance_tolerance_m == 2.5" );

	// Upward overrides reach every subsystem without hitting any hard-coded ceiling!
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"Network/Services/MultiplayerVoipAoiAndLagComp",
			R"({
				"voip": { "frame_samples": 640, "jitter_buffer_slots": 32, "vad_threshold_db": -45.0 },
				"aoi_and_meshing": { "max_replicated_entities_per_client": 128, "bandwidth_budget_bytes_per_tick": 8192, "handoff_margin_m": 6.5 },
				"lag_compensation": { "rewind_history_ms": 500.0, "max_rewind_ms": 400.0, "max_rewind_capsules_per_entity": 16 },
				"anti_cheat": { "max_horizontal_speed_mps": 24.0, "teleport_distance_tolerance_m": 4.0 }
			})" );
		auto ovRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( ovReg );
		check( static_cast<bool>( ovRes ), "upward config overrides parse cleanly" );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			check( ov.voip.frameSamples == 640u, "override voip.frame_samples == 640" );
			check( ov.voip.jitterBufferSlots == 32u, "override voip.jitter_buffer_slots == 32" );
			check( ov.aoiAndMeshing.maxReplicatedEntitiesPerClient == 128u,
				   "override max_replicated_entities_per_client == 128" );
			checkNear( ov.aoiAndMeshing.handoffMarginM, 6.5, 1e-4, "override handoff_margin_m == 6.5" );
			checkNear( ov.lagCompensation.maxRewindMs, 400.0, 1e-4, "override max_rewind_ms == 400" );
			check( ov.lagCompensation.maxRewindCapsulesPerEntity == 16u,
				   "override max_rewind_capsules_per_entity == 16" );
			checkNear( ov.antiCheat.maxHorizontalSpeedMps, 24.0, 1e-4,
					   "override max_horizontal_speed_mps == 24" );

			// Exercise engine consumer with overridden caps (640-sample VoIP frame & 12 hitboxes > default 8).
			MultiplayerLiveOpsEngine ovEngine;
			check( static_cast<bool>( ovEngine.initialize( ov ) ), "upward-overridden engine initializes" );

			std::vector<float> pcm640( 640u, 0.0f );
			for ( size_t i = 0u; i < pcm640.size(); ++i ) {
				pcm640[i] = 0.5f * std::sin( 2.0f * 3.14159265f * 440.0f * static_cast<float>( i ) / 16000.0f );
			}
			VoipEncodedPacket pkt{};
			check( static_cast<bool>( ovEngine.encodeVoipFrame( 0u, 1u, 0u, pcm640, pkt ) ),
				   "overridden 640-sample VoIP frame encodes" );
			check( pkt.header.payloadBytes == 320u, "640-sample 4-bit frame encodes to 320 B payload" );

			std::array<HitboxPrimitive, 12> caps12{};
			for ( size_t i = 0u; i < caps12.size(); ++i ) {
				caps12[i] = HitboxPrimitive{ Vec3f{ 0.0f, 0.0f, static_cast<float>( i ) * 0.15f },
											 Vec3f{ 0.0f, 0.0f, static_cast<float>( i + 1u ) * 0.15f }, 0.12f,
											 HitboxZone::Limb, HitboxShapeKind::Capsule,
											 static_cast<uint16_t>( i ) };
			}
			LagCompSnapshot snap{ 99u, 1u, 100.0, Vec3f{}, Vec3f{}, 12u };
			check( static_cast<bool>( ovEngine.recordLagCompSnapshot( snap, caps12 ) ),
				   "overridden 12-capsule snapshot accepted (> default 8)" );
		}
	}

	// Negative Control 1: unknown/misspelled key rejected by finishStrict().
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"voip":{"unknown_typo_limit":99}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::UnknownKey,
			   "NegControl 1: unknown key rejected with UnknownKey" );
	}

	// Negative Control 2: schema_version mismatch rejected.
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp", R"({"schema_version":2})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::SchemaVersionMismatch,
			   "NegControl 2: schema_version != 1 rejected with SchemaVersionMismatch" );
	}

	// Negative Control 3: cross-field range violations rejected.
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"lag_compensation":{"rewind_history_ms":100.0,"max_rewind_ms":250.0}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "NegControl 3a: max_rewind_ms > rewind_history_ms rejected with RangeViolation" );
	}
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"voip":{"frame_samples":321}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "NegControl 3b: odd frame_samples rejected with RangeViolation" );
	}
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"voip":{"frame_samples":65536}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "NegControl 3b2: frame_samples > 65534 (uint16 wire overflow) rejected with RangeViolation" );
	}
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"aoi_and_meshing":{"hash_table_buckets":3000}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			   "NegControl 3c: non-power-of-two hash_table_buckets rejected with RangeViolation" );
	}

	// Negative Control 4: missing required nested objects rejected.
	{
		ConfigRegistry badReg( root );
		auto badRes = badReg.loadFromMemory<MultiplayerVoipAoiAndLagCompConfig>(
			"missing_nested", R"({"schema_version":1,"enabled":true})", "<test-missing>" );
		check( !badRes && badRes.error().code == ConfigErrorCode::MissingRequiredKey,
			   "NegControl 4: missing nested section rejected with MissingRequiredKey" );
	}

	// Negative Control 5: non-finite NaN token rejected by strict RFC 8259 parser.
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp",
									  R"({"aoi_and_meshing":{"cell_size_m":NaN}})" );
		auto badRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( badReg );
		check( !badRes && badRes.error().code == ConfigErrorCode::ParseError,
			   "NegControl 5: NaN JSON token rejected with ParseError" );
	}

	// Zero-cost disabled path: 0 heap allocations and clean Disabled errors across every subsystem.
	{
		ConfigRegistry disReg( root );
		disReg.setEngineOverrideJson( "Network/Services/MultiplayerVoipAoiAndLagComp", R"({"enabled":false})" );
		auto disRes = MultiplayerVoipAoiAndLagCompConfig::loadDefaultConfig( disReg );
		check( static_cast<bool>( disRes ) && !disRes.value()->enabled, "disabled config loads cleanly" );

		MultiplayerLiveOpsEngine disEngine;
		std::array<float, 320> pcm{};
		VoipEncodedPacket pkt{};
		VoipDecodeFrameInfo decInfo{};
		VoipAcousticQuery acQ{};
		VoipAcousticRoutingParams acOut{};
		std::array<AoiSelectedEntity, 8> sel{};
		AoiQueryStats aoiStats{};
		HandoffStepResult handoffOut{};
		LagCompHitResult lagOut{};
		AntiCheatAuditResult acAudit{};

		uint64_t disabledAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			check( static_cast<bool>( disEngine.initialize( *disRes.value() ) ),
				   "disabled engine initialize succeeds" );
			check( !disEngine.isEnabled(), "disabled engine reports isEnabled() == false" );

			auto rVoip = disEngine.encodeVoipFrame( 0u, 1u, 0u, pcm, pkt );
			check( !rVoip && rVoip.error() == MultiplayerServiceError::Disabled,
				   "disabled encodeVoipFrame returns Disabled" );
			auto rPop = disEngine.popVoipJitterFrame( 0u, pcm, decInfo );
			check( !rPop && rPop.error() == MultiplayerServiceError::Disabled,
				   "disabled popVoipJitterFrame returns Disabled" );
			auto rAc = disEngine.computeVoipAcousticRouting( acQ, acOut );
			check( !rAc && rAc.error() == MultiplayerServiceError::Disabled,
				   "disabled computeVoipAcousticRouting returns Disabled" );
			auto rAoi = disEngine.queryAoiForClient( AoiClientViewer{}, 1ull, sel, aoiStats );
			check( !rAoi && rAoi.error() == MultiplayerServiceError::Disabled,
				   "disabled queryAoiForClient returns Disabled" );
			auto rHandoff = disEngine.stepEntityAuthorityHandoff( 1u, Vec3f{}, 1ull, handoffOut );
			check( !rHandoff && rHandoff.error() == MultiplayerServiceError::Disabled,
				   "disabled stepEntityAuthorityHandoff returns Disabled" );
			auto rLag = disEngine.verifyLagCompRayHit( LagCompRayQuery{}, lagOut );
			check( !rLag && rLag.error() == MultiplayerServiceError::Disabled,
				   "disabled verifyLagCompRayHit returns Disabled" );
			auto rCheat = disEngine.auditAntiCheatFrame( AntiCheatClientFrame{}, acAudit );
			check( !rCheat && rCheat.error() == MultiplayerServiceError::Disabled,
				   "disabled auditAntiCheatFrame returns Disabled" );

			disabledAllocs = probe.allocations();
		}
		check( disabledAllocs == 0ull, "disabled path allocates 0 bytes on heap" );
	}

	std::cout << "[Suite 0] Mirrored Config, Upward Overrides, 5 Negative Controls & Zero-Cost Disabled: OK\n";
	return baseCfg;
}

// ============================================================================
// Suite 1: Spatialized Proximity VoIP Codec + VAD + Jitter Buffer + PLC + Acoustics
// ============================================================================
void testSuite1VoipCodecJitterPlcAndAcoustics( const MultiplayerVoipAoiAndLagCompConfig& cfg ) {
	MultiplayerLiveOpsEngine engine;
	check( static_cast<bool>( engine.initialize( cfg ) ), "Suite 1 engine initializes cleanly" );

	constexpr uint32_t kFrameN = 320u;
	constexpr float kSampleRate = 16000.0f;
	constexpr float kTwoPi = 6.28318530717958647692f;

	// 1A. 16 kHz Sine Wave Compression (>= 3.5x wire, 4.0x payload) & SNR >= 25 dB.
	{
		constexpr uint32_t kNumFrames = 8u;
		std::vector<float> origStream( kNumFrames * kFrameN, 0.0f );
		std::vector<float> decStream( kNumFrames * kFrameN, 0.0f );

		for ( uint32_t i = 0u; i < origStream.size(); ++i ) {
			origStream[i] = 0.50f * std::sin( kTwoPi * 440.0f * static_cast<float>( i ) / kSampleRate );
		}

		VoipEncodedPacket pkt{};
		for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
			std::span<const float> inSpan( origStream.data() + f * kFrameN, kFrameN );
			std::span<float> outSpan( decStream.data() + f * kFrameN, kFrameN );
			check( static_cast<bool>( engine.encodeVoipFrame( 0u, 101u, f * 20u, inSpan, pkt ) ),
				   "440 Hz sine frame encodes cleanly" );
			check( pkt.header.sampleCount == kFrameN, "encoded sampleCount == 320" );
			check( pkt.header.payloadBytes == 160u, "4-bit ADPCM payload == 160 B" );
			check( pkt.header.vadActive() && !pkt.header.isDtxSilence(), "sine frame detected as active voice" );
			check( pkt.payloadCompressionRatioVsPcm16() >= 3.99f, "payload compression == 4.0x" );
			check( pkt.compressionRatioVsPcm16() >= 3.50f, "total wire compression >= 3.5x (640/180 = 3.556x)" );
			check( static_cast<bool>( engine.decodeVoipPacketStateless( pkt, outSpan ) ),
				   "sine frame decodes cleanly" );
		}
		const double sineSnrDb = computeSnrDb( origStream, decStream );
		check( sineSnrDb >= 25.0, "16 kHz 440 Hz sine IMA-ADPCM SNR >= 25 dB" );
		std::cout << "  [Suite 1A] 440 Hz Sine: wireRatio=" << pkt.compressionRatioVsPcm16()
				  << "x, payloadRatio=" << pkt.payloadCompressionRatioVsPcm16() << "x, SNR=" << sineSnrDb
				  << " dB\n";
	}

	// 1B. Multi-Harmonic Speech-Like Waveform Compression & SNR >= 25 dB.
	{
		constexpr uint32_t kNumFrames = 8u;
		std::vector<float> origSpeech( kNumFrames * kFrameN, 0.0f );
		std::vector<float> decSpeech( kNumFrames * kFrameN, 0.0f );
		for ( uint32_t i = 0u; i < origSpeech.size(); ++i ) {
			const float t = static_cast<float>( i ) / kSampleRate;
			const float env = 0.65f + 0.35f * std::sin( kTwoPi * 4.5f * t );
			origSpeech[i] =
				env * ( 0.34f * std::sin( kTwoPi * 155.0f * t ) + 0.24f * std::sin( kTwoPi * 310.0f * t ) +
						0.16f * std::sin( kTwoPi * 620.0f * t ) + 0.08f * std::sin( kTwoPi * 1240.0f * t ) );
		}
		VoipEncodedPacket pkt{};
		for ( uint32_t f = 0u; f < kNumFrames; ++f ) {
			std::span<const float> inSpan( origSpeech.data() + f * kFrameN, kFrameN );
			std::span<float> outSpan( decSpeech.data() + f * kFrameN, kFrameN );
			check( static_cast<bool>( engine.encodeVoipFrame( 1u, 102u, f * 20u, inSpan, pkt ) ),
				   "multi-harmonic speech frame encodes cleanly" );
			check( pkt.compressionRatioVsPcm16() >= 3.50f, "speech wire compression >= 3.5x" );
			check( static_cast<bool>( engine.decodeVoipPacketStateless( pkt, outSpan ) ),
				   "multi-harmonic speech frame decodes cleanly" );
		}
		const double speechSnrDb = computeSnrDb( origSpeech, decSpeech );
		check( speechSnrDb >= 25.0, "16 kHz multi-harmonic speech IMA-ADPCM SNR >= 25 dB" );
		std::cout << "  [Suite 1B] Multi-Harmonic Speech: SNR=" << speechSnrDb << " dB\n";
	}

	// 1C. VAD with Hangover & DTX Silence Suppression.
	{
		std::array<float, kFrameN> loudFrame{};
		std::array<float, kFrameN> silentFrame{};
		for ( uint32_t i = 0u; i < kFrameN; ++i ) {
			loudFrame[i] = 0.35f * std::sin( kTwoPi * 300.0f * static_cast<float>( i ) / kSampleRate );
		}

		VoipEncodedPacket pkt{};
		check( static_cast<bool>( engine.encodeVoipFrame( 2u, 103u, 0u, loudFrame, pkt ) ),
			   "VAD speech frame encodes" );
		check( pkt.header.vadActive() && pkt.header.payloadBytes == 160u, "VAD active on speech" );

		// Hangover keeps VAD active for exactly vadHangoverFrames silent frames.
		for ( uint32_t h = 0u; h < cfg.voip.vadHangoverFrames; ++h ) {
			check( static_cast<bool>( engine.encodeVoipFrame( 2u, 103u, ( h + 1u ) * 20u, silentFrame, pkt ) ),
				   "VAD hangover silent frame encodes" );
			check( pkt.header.vadActive(), "VAD remains active during hangover window" );
		}

		// First silent frame past hangover drops into DTX silence (0 payload bytes).
		check( static_cast<bool>( engine.encodeVoipFrame(
				   2u, 103u, ( cfg.voip.vadHangoverFrames + 1u ) * 20u, silentFrame, pkt ) ),
			   "post-hangover DTX frame encodes" );
		check( !pkt.header.vadActive() && pkt.header.isDtxSilence() && pkt.header.payloadBytes == 0u,
			   "VAD enters DTX silence with 0 payload bytes after hangover expires" );
	}

	// 1D. Out-of-Order Jitter Buffer Reassembly + Dropped-Packet PLC Click-Free Continuity (0 Heap Allocs!).
	{
		constexpr uint32_t kTotalFrames = 8u;
		std::array<VoipEncodedPacket, kTotalFrames> txPackets{};
		std::vector<float> txAudio( kTotalFrames * kFrameN, 0.0f );
		std::vector<float> rxAudio( kTotalFrames * kFrameN, 0.0f );

		for ( uint32_t i = 0u; i < txAudio.size(); ++i ) {
			txAudio[i] = 0.50f * std::sin( kTwoPi * 440.0f * static_cast<float>( i ) / kSampleRate );
		}

		std::array<VoipDecodeFrameInfo, kTotalFrames> popInfos{};
		uint64_t voipHotAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t f = 0u; f < kTotalFrames; ++f ) {
				check( static_cast<bool>( engine.encodeVoipFrame(
						   3u, 104u, f * 20u, std::span<const float>( txAudio.data() + f * kFrameN, kFrameN ),
						   txPackets[f] ) ),
					   "jitter test encode succeeds" );
			}

			// Deliver out-of-order (seq 2 before seq 1) and DROP seq 4!
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[0], 0.0 ) ), "push seq 0" );
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[2], 24.0 ) ),
				   "push seq 2 early" );
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[1], 27.0 ) ),
				   "push seq 1 out-of-order" );
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[3], 61.0 ) ), "push seq 3" );
			// seq 4 intentionally dropped to trigger PLC!
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[5], 103.0 ) ), "push seq 5" );
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[6], 121.0 ) ), "push seq 6" );
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[7], 140.0 ) ), "push seq 7" );

			for ( uint32_t f = 0u; f < kTotalFrames; ++f ) {
				std::span<float> dst( rxAudio.data() + f * kFrameN, kFrameN );
				check( static_cast<bool>( engine.popVoipJitterFrame( 3u, dst, popInfos[f] ) ),
					   "pop jitter frame succeeds" );
			}

			// Late packet (seq 0 arriving after already played) counted cleanly without error.
			check( static_cast<bool>( engine.pushVoipJitterPacket( 3u, txPackets[0], 200.0 ) ),
				   "late packet handled cleanly" );
			voipHotAllocs = probe.allocations();
		}
		check( voipHotAllocs == 0ull, "VoIP encode + jitter buffer push/pop + PLC allocates 0 bytes" );

		for ( uint32_t f = 0u; f < kTotalFrames; ++f ) {
			check( popInfos[f].sequence == f, "jitter buffer outputs strictly sequential frames 0..7" );
			check( !popInfos[f].priming, "primed jitter buffer outputs active audio" );
		}
		check( popInfos[7].outOfOrderPackets >= 1u, "out-of-order arrival tracked in jitter telemetry" );
		check( !popInfos[1].plcSynthesized && !popInfos[2].plcSynthesized,
			   "reordered seq 1 and seq 2 decoded cleanly without PLC" );
		check( popInfos[4].plcSynthesized && popInfos[4].consecutivePlcFrames == 1u,
			   "dropped seq 4 synthesized via PLC" );
		check( !popInfos[5].plcSynthesized && popInfos[5].consecutivePlcFrames == 0u,
			   "seq 5 recovers cleanly from PLC" );
		check( popInfos[4].frameRmsDb > -25.0f && popInfos[4].frameRmsDb < popInfos[3].frameRmsDb,
			   "PLC frame preserves signal energy with smooth decay" );

		// Click-free seam verification across PLC entry (seq 3->4), inside PLC, and PLC recovery (seq 4->5).
		const float seamEnterJump = std::fabs( rxAudio[4u * kFrameN] - rxAudio[4u * kFrameN - 1u] );
		const float seamExitJump = std::fabs( rxAudio[5u * kFrameN] - rxAudio[5u * kFrameN - 1u] );
		float maxPlcStep = 0.0f;
		for ( uint32_t i = 4u * kFrameN; i < 5u * kFrameN + 32u; ++i ) {
			maxPlcStep = std::max( maxPlcStep, std::fabs( rxAudio[i] - rxAudio[i - 1u] ) );
		}
		check( seamEnterJump < 0.16f, "PLC entry seam is click-free (jump < 0.16)" );
		check( seamExitJump < 0.16f, "PLC recovery seam is click-free (jump < 0.16)" );
		check( maxPlcStep < 0.18f, "entire PLC frame + recovery transition has zero click discontinuities" );
		std::cout << "  [Suite 1D] Jitter/PLC: seamEnter=" << seamEnterJump << ", seamExit=" << seamExitJump
				  << ", maxPlcStep=" << maxPlcStep << ", hotAllocs=" << voipHotAllocs << "\n";
	}

	// 1E. Acoustically Routed Proximity VoIP & HardwareRtAcoustics Bridge.
	{
		const auto emitterGpu =
			makeVoipAcousticEmitterGpu( Vec3f{ 4.0f, 0.0f, 1.6f }, Vec3f{ -1.0f, 0.0f, 0.0f }, 1.5f, 0.4f );
		checkNear( emitterGpu.posAndRadiusM.x, 4.0, 1e-5, "AcousticEmitterGpu bridge preserves talker X" );
		checkNear( emitterGpu.dirAndDirectivity.x, -1.0, 1e-5, "AcousticEmitterGpu bridge normalizes forward" );

		VoipAcousticRoutingParams rClose{}, rMid{}, rOccluded{}, rDistCalm{}, rDistStorm{}, rCloseStorm{};
		uint64_t routingAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;

			// Clear LOS at 2 m vs 4 m (inverse-square gain check).
			VoipAcousticQuery qClose{};
			qClose.talkerPositionM = Vec3f{ 2.0f, 0.0f, 1.6f };
			qClose.talkerForwardDir = Vec3f{ -1.0f, 0.0f, 0.0f };
			qClose.listenerPositionM = Vec3f{ 0.0f, 0.0f, 1.6f };
			qClose.listenerForwardDir = Vec3f{ 1.0f, 0.0f, 0.0f };
			qClose.listenerRightDir = Vec3f{ 0.0f, 1.0f, 0.0f };
			qClose.roomRt60Sec = 0.20f;
			check( static_cast<bool>( engine.computeVoipAcousticRouting( qClose, rClose ) ),
				   "close clear acoustic routing succeeds" );

			VoipAcousticQuery qMid = qClose;
			qMid.talkerPositionM = Vec3f{ 4.0f, 0.0f, 1.6f };
			check( static_cast<bool>( engine.computeVoipAcousticRouting( qMid, rMid ) ),
				   "mid clear acoustic routing succeeds" );

			// HardwareRtAcoustics trace bridge: heavy stone wall occlusion + reverberant hall RT60.
			engine::audio::frontier::AcousticEmitterTraceOutGpu rtTrace{};
			rtTrace.directOcclusion01 = 0.92f;
			rtTrace.wallThicknessM = 0.45f;
			rtTrace.edgeDiffractionRatio01 = 0.10f;
			rtTrace.directDistanceM = 4.0f;
			rtTrace.directHitCount = 1u;
			check( static_cast<bool>( engine.computeVoipAcousticRoutingFromRtTrace(
					   Vec3f{ 4.0f, 0.0f, 1.6f }, Vec3f{ -1.0f, 0.0f, 0.0f }, Vec3f{ 0.0f, 0.0f, 1.6f },
					   Vec3f{ 1.0f, 0.0f, 0.0f }, Vec3f{ 0.0f, 1.0f, 0.0f }, rtTrace, 2.2f, 0.0f, 0.0f,
					   rOccluded ) ),
				   "HardwareRtAcoustics trace routing succeeds" );

			// Distant talker (20 m): calm vs severe storm & wind masking.
			VoipAcousticQuery qDistCalm = qClose;
			qDistCalm.talkerPositionM = Vec3f{ 20.0f, 0.0f, 1.6f };
			qDistCalm.stormIntensity01 = 0.0f;
			qDistCalm.windSpeedMps = 0.0f;
			check( static_cast<bool>( engine.computeVoipAcousticRouting( qDistCalm, rDistCalm ) ),
				   "distant calm acoustic routing succeeds" );

			VoipAcousticQuery qDistStorm = qDistCalm;
			qDistStorm.stormIntensity01 = 0.95f;
			qDistStorm.windSpeedMps = 28.0f;
			check( static_cast<bool>( engine.computeVoipAcousticRouting( qDistStorm, rDistStorm ) ),
				   "distant storm acoustic routing succeeds" );

			VoipAcousticQuery qCloseStorm = qClose;
			qCloseStorm.stormIntensity01 = 0.95f;
			qCloseStorm.windSpeedMps = 28.0f;
			check( static_cast<bool>( engine.computeVoipAcousticRouting( qCloseStorm, rCloseStorm ) ),
				   "close storm acoustic routing succeeds" );

			routingAllocs = probe.allocations();
		}
		check( routingAllocs == 0ull, "VoIP acoustic routing allocates 0 bytes" );

		// Verify inverse-square scaling: (2m -> 4m) drops gain by ~4x!
		check( rClose.inverseSquareGain > rMid.inverseSquareGain * 3.8f &&
				   rClose.inverseSquareGain < rMid.inverseSquareGain * 4.2f,
			   "inverse-square distance gain drops ~4x when distance doubles (2m -> 4m)" );

		// Verify wall occlusion drops LPF cutoff dramatically & stone hall increases wet reverb send.
		check( rMid.lowPassCutoffHz > 6500.0f, "clear LOS LPF cutoff stays wide (> 6500 Hz)" );
		check( rOccluded.lowPassCutoffHz < 1200.0f, "occluded wall LPF cutoff drops sharply (< 1200 Hz)" );
		check( rOccluded.directGain < rMid.directGain * 0.45f, "wall occlusion attenuates direct gain" );
		check( rOccluded.wetReverbSend01 > rMid.wetReverbSend01 + 0.25f,
			   "reverberant occluded hall raises wet reverb send" );

		// Verify storm masks distant talker while close talker remains audible.
		check( rDistCalm.audible && !rDistCalm.maskedByStorm && rDistCalm.effectiveIntelligibility01 > 0.70f,
			   "distant voice at 20 m is audible in calm weather" );
		check( rDistStorm.maskedByStorm && !rDistStorm.audible && rDistStorm.effectiveIntelligibility01 < 0.15f,
			   "severe storm masks distant voice at 20 m" );
		check( rCloseStorm.audible && !rCloseStorm.maskedByStorm && rCloseStorm.effectiveIntelligibility01 > 0.70f,
			   "close voice at 2 m cuts through severe storm" );

		std::cout << "  [Suite 1E] Acoustics: LPF clear=" << rMid.lowPassCutoffHz
				  << " Hz vs occluded=" << rOccluded.lowPassCutoffHz
				  << " Hz | 20m intelligibility calm=" << rDistCalm.effectiveIntelligibility01
				  << " vs storm=" << rDistStorm.effectiveIntelligibility01 << "\n";
	}

	// 1F. Regression: Malformed mu-law-in-4-bit-session & invalid VoIP jitter packets rejected cleanly (0 allocs).
	{
		VoipEncodedPacket craftedMuLawShort{};
		craftedMuLawShort.header.magic = kVoipPacketMagic16;
		craftedMuLawShort.header.senderId = 200u;
		craftedMuLawShort.header.sequence = 0u;
		craftedMuLawShort.header.sampleCount = static_cast<uint16_t>( kFrameN );
		craftedMuLawShort.header.payloadBytes = static_cast<uint16_t>( kFrameN / 2u ); // 160 B (< 320 B required for 8-bit)
		craftedMuLawShort.header.setFlagsAndBits( 8u, static_cast<uint8_t>( kVoipFlagVadActive | kVoipFlagMuLawCompanded ) );

		VoipEncodedPacket craftedMuLawFull = craftedMuLawShort;
		craftedMuLawFull.header.payloadBytes = static_cast<uint16_t>( kFrameN ); // 320 B (> 160 B 4-bit arena slot)

		VoipEncodedPacket craftedBadBits = craftedMuLawShort;
		craftedBadBits.header.setFlagsAndBits( 3u, kVoipFlagVadActive );

		VoipEncodedPacket craftedShortAdpcm = craftedMuLawShort;
		craftedShortAdpcm.header.setFlagsAndBits( 4u, kVoipFlagVadActive );
		craftedShortAdpcm.header.payloadBytes = static_cast<uint16_t>( kFrameN / 4u ); // 80 B (< 160 B required)

		VoipEncodedPacket craftedBadStepIdx = craftedMuLawShort;
		craftedBadStepIdx.header.setFlagsAndBits( 4u, kVoipFlagVadActive );
		craftedBadStepIdx.header.initialStepIndex = 89u; // >= kImaStepTable.size()

		VoipEncodedPacket validDtx{};
		validDtx.header.magic = kVoipPacketMagic16;
		validDtx.header.senderId = 200u;
		validDtx.header.sequence = 0u;
		validDtx.header.sampleCount = static_cast<uint16_t>( kFrameN );
		validDtx.header.payloadBytes = 0u;
		validDtx.header.setFlagsAndBits( 4u, kVoipFlagDtxSilence );

		uint64_t rejectAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			auto r1 = engine.pushVoipJitterPacket( 4u, craftedMuLawShort, 0.0 );
			auto r2 = engine.pushVoipJitterPacket( 4u, craftedMuLawFull, 20.0 );
			auto r3 = engine.pushVoipJitterPacket( 4u, craftedBadBits, 40.0 );
			auto r4 = engine.pushVoipJitterPacket( 4u, craftedShortAdpcm, 60.0 );
			auto r5 = engine.pushVoipJitterPacket( 4u, craftedBadStepIdx, 80.0 );
			auto rDtx = engine.pushVoipJitterPacket( 4u, validDtx, 100.0 );
			rejectAllocs = probe.allocations();

			check( !r1 && r1.error() == MultiplayerServiceError::InvalidPacket,
				   "crafted mu-law packet with 4-bit-sized payload rejected by pushVoipJitterPacket" );
			check( !r2 && r2.error() == MultiplayerServiceError::InvalidPacket,
				   "crafted mu-law packet exceeding 4-bit session slot rejected by pushVoipJitterPacket" );
			check( !r3 && r3.error() == MultiplayerServiceError::InvalidPacket,
				   "invalid quantizationBits rejected by pushVoipJitterPacket" );
			check( !r4 && r4.error() == MultiplayerServiceError::InvalidPacket,
				   "truncated 4-bit ADPCM payload rejected by pushVoipJitterPacket" );
			check( !r5 && r5.error() == MultiplayerServiceError::InvalidPacket,
				   "out-of-range ADPCM initialStepIndex rejected by pushVoipJitterPacket" );
			check( static_cast<bool>( rDtx ), "valid DTX silence packet still accepted by pushVoipJitterPacket" );
		}
		check( rejectAllocs == 0ull, "malformed VoIP packet rejection performs 0 heap allocations" );
	}
	std::cout << "[Suite 1] Proximity VoIP Codec + VAD + Jitter/PLC + Acoustic Routing: OK\n";
}

// ============================================================================
// Suite 2: Dynamic 1,000-Entity AOI Bandwidth Cap & Seamless Server Meshing
// ============================================================================
void testSuite2AoiBandwidthCapAndServerMeshing( const MultiplayerVoipAoiAndLagCompConfig& cfg ) {
	MultiplayerLiveOpsEngine engine;
	check( static_cast<bool>( engine.initialize( cfg ) ), "Suite 2 engine initializes cleanly" );

	// 2A. 1,000-Entity Spatial-Hash AOI with Starvation-Free Priority Accumulator & Bandwidth Cap.
	{
		constexpr uint32_t kEntityCount = 1000u;
		for ( uint32_t i = 0u; i < kEntityCount; ++i ) {
			const float angle = static_cast<float>( i ) * 2.39996323f;
			const float r = 6.0f + 185.0f * ( static_cast<float>( i ) / static_cast<float>( kEntityCount ) );
			AoiEntityState ent{};
			ent.entityId = 1000u + i;
			ent.ownerShardId = 1u;
			ent.position = Vec3f{ r * std::cos( angle ), r * std::sin( angle ), 0.0f };
			ent.velocity = Vec3f{ ( ( i % 3u ) == 0u ) ? 6.0f : 0.0f, 0.0f, 0.0f };
			ent.boundingRadiusM = 0.6f;
			ent.importanceWeight = ( i < 10u ) ? 2.0f : 1.0f;
			check( static_cast<bool>( engine.upsertAoiEntity( ent ) ), "upsert AOI entity succeeds" );
		}
		check( engine.activeAoiEntityCount() == kEntityCount, "1,000 AOI entities active" );

		AoiClientViewer viewer{};
		viewer.clientId = 1u;
		viewer.position = Vec3f{ 0.0f, 0.0f, 0.0f };
		viewer.forwardDir = Vec3f{ 1.0f, 0.0f, 0.0f };

		std::array<AoiSelectedEntity, 128> selected{};
		std::array<uint32_t, kEntityCount> sendCounts{};
		AoiQueryStats firstTickStats{};
		AoiSelectedEntity topEntityTick1{};

		uint64_t aoiHotAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint64_t tick = 1ull; tick <= 30ull; ++tick ) {
				AoiQueryStats stats{};
				check( static_cast<bool>( engine.queryAoiForClient( viewer, tick, selected, stats ) ),
					   "AOI client query succeeds" );
				check( stats.inRangeCount == kEntityCount, "all 1,000 entities found within far_radius_m" );
				check( stats.selectedCount <= cfg.aoiAndMeshing.maxReplicatedEntitiesPerClient,
					   "selected count obeys max_replicated_entities_per_client cap" );
				check( stats.bytesUsed <= cfg.aoiAndMeshing.bandwidthBudgetBytesPerTick,
					   "bytesUsed obeys bandwidth_budget_bytes_per_tick cap" );
				check( stats.selectedCount + stats.deferredCount == stats.inRangeCount,
					   "selected + deferred == inRangeCount" );

				for ( uint32_t k = 0u; k < stats.selectedCount; ++k ) {
					if ( k > 0u ) {
						check( selected[k - 1u].priorityScore >= selected[k].priorityScore,
							   "selected AOI entities sorted by descending priority" );
					}
					const uint32_t idx = selected[k].entityId - 1000u;
					if ( idx < kEntityCount ) {
						++sendCounts[idx];
					}
				}
				if ( tick == 1ull ) {
					firstTickStats = stats;
					topEntityTick1 = selected[0];
				}
			}
			aoiHotAllocs = probe.allocations();
		}
		check( aoiHotAllocs == 0ull, "30 ticks of 1,000-entity AOI priority queries allocate 0 bytes" );

		uint32_t uniqueReplicated = 0u;
		for ( const uint32_t c : sendCounts ) {
			if ( c > 0u ) {
				++uniqueReplicated;
			}
		}
		check( topEntityTick1.inViewCone && topEntityTick1.distanceM < 30.0f,
			   "tick-1 highest-priority entity is close and inside viewer cone" );
		check( uniqueReplicated == kEntityCount,
			   "starvation-free priority accumulator guarantees all 1,000 entities replicate within 30 ticks" );

		std::cout << "  [Suite 2A] AOI: 1000 inRange -> " << firstTickStats.selectedCount << " selected/tick ("
				  << firstTickStats.bytesUsed << "/" << firstTickStats.byteBudget
				  << " B), uniqueReplicatedOver30Ticks=" << uniqueReplicated << ", hotAllocs=" << aoiHotAllocs
				  << "\n";
	}

	// 2A-2. Regression: Multi-Client AOI Starvation-Freedom (Per-(clientId, entitySlot) State, 0 Allocs!).
	{
		MultiplayerVoipAoiAndLagCompConfig fairCfg = cfg;
		fairCfg.aoiAndMeshing.maxEntities = 32u;
		fairCfg.aoiAndMeshing.maxReplicatedEntitiesPerClient = 1u;
		fairCfg.aoiAndMeshing.bandwidthBudgetBytesPerTick = fairCfg.aoiAndMeshing.bytesPerEntityUpdate;

		MultiplayerLiveOpsEngine fairEngine;
		check( static_cast<bool>( fairEngine.initialize( fairCfg ) ), "2-client AOI fairness engine initializes" );

		AoiEntityState entE{};
		entE.entityId = 5001u;
		entE.ownerShardId = 1u;
		entE.position = Vec3f{ 2.0f, 0.0f, 0.0f };
		entE.importanceWeight = 1.0f;

		AoiEntityState entF{};
		entF.entityId = 5002u;
		entF.ownerShardId = 1u;
		entF.position = Vec3f{ 48.0f, 0.0f, 0.0f };
		entF.importanceWeight = 1.0f;

		check( static_cast<bool>( fairEngine.upsertAoiEntity( entE ) ), "upsert Entity E succeeds" );
		check( static_cast<bool>( fairEngine.upsertAoiEntity( entF ) ), "upsert Entity F succeeds" );

		// Client A stays right next to Entity E (maxQueryRadiusM=10m -> replicates E on EVERY single tick!).
		// Client B sits at x=50m right next to F, observing both F (2m) and E (48m) with entityCap=1.
		AoiClientViewer clientA{};
		clientA.clientId = 101u;
		clientA.position = Vec3f{ 0.0f, 0.0f, 0.0f };
		clientA.forwardDir = Vec3f{ 1.0f, 0.0f, 0.0f };
		clientA.maxQueryRadiusM = 10.0f;

		AoiClientViewer clientB{};
		clientB.clientId = 202u;
		clientB.position = Vec3f{ 50.0f, 0.0f, 0.0f };
		clientB.forwardDir = Vec3f{ -1.0f, 0.0f, 0.0f };
		clientB.maxQueryRadiusM = 100.0f;

		std::array<AoiSelectedEntity, 4> selA{};
		std::array<AoiSelectedEntity, 4> selB{};
		uint32_t clientAGotE = 0u;
		uint32_t clientBGotE = 0u;
		uint32_t clientBGotF = 0u;
		uint64_t fairAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint64_t tick = 1ull; tick <= 100ull; ++tick ) {
				AoiQueryStats stA{};
				AoiQueryStats stB{};
				check( static_cast<bool>( fairEngine.queryAoiForClient( clientA, tick, selA, stA ) ),
					   "Client A AOI query succeeds" );
				check( static_cast<bool>( fairEngine.queryAoiForClient( clientB, tick, selB, stB ) ),
					   "Client B AOI query succeeds" );
				if ( stA.selectedCount == 1u && selA[0].entityId == entE.entityId ) {
					++clientAGotE;
				}
				if ( stB.selectedCount == 1u ) {
					if ( selB[0].entityId == entE.entityId ) {
						++clientBGotE;
					} else if ( selB[0].entityId == entF.entityId ) {
						++clientBGotF;
					}
				}
			}
			fairAllocs = probe.allocations();
		}
		check( fairAllocs == 0ull, "2-client AOI starvation-freedom loop allocates 0 bytes" );
		check( clientAGotE == 100u, "Client A receives Entity E every single tick (100/100)" );
		check( clientBGotE >= 20u,
			   "Client B receives Entity E fairly (>= 20/100 ticks) despite Client A replicating E every tick" );
		check( clientBGotF >= 20u, "Client B continues receiving closer Entity F fairly (>= 20/100 ticks)" );

		// Also test symmetric 2-client cross-starvation where both A and B observe both E and F.
		clientA.maxQueryRadiusM = 100.0f;
		uint32_t symAGotE = 0u, symAGotF = 0u, symBGotE = 0u, symBGotF = 0u;
		for ( uint64_t tick = 101ull; tick <= 200ull; ++tick ) {
			AoiQueryStats stA{};
			AoiQueryStats stB{};
			check( static_cast<bool>( fairEngine.queryAoiForClient( clientA, tick, selA, stA ) ),
				   "symmetric Client A query succeeds" );
			check( static_cast<bool>( fairEngine.queryAoiForClient( clientB, tick, selB, stB ) ),
				   "symmetric Client B query succeeds" );
			if ( stA.selectedCount == 1u ) {
				if ( selA[0].entityId == entE.entityId ) {
					++symAGotE;
				} else if ( selA[0].entityId == entF.entityId ) {
					++symAGotF;
				}
			}
			if ( stB.selectedCount == 1u ) {
				if ( selB[0].entityId == entE.entityId ) {
					++symBGotE;
				} else if ( selB[0].entityId == entF.entityId ) {
					++symBGotF;
				}
			}
		}
		check( symAGotE >= 20u && symAGotF >= 20u, "symmetric Client A receives both E and F without starvation" );
		check( symBGotE >= 20u && symBGotF >= 20u, "symmetric Client B receives both E and F without starvation" );
		std::cout << "  [Suite 2A-2] 2-Client AOI Fairness: A(E)=" << clientAGotE << "/100, B(E)=" << clientBGotE
				  << "/100, B(F)=" << clientBGotF << "/100, symA=(" << symAGotE << "," << symAGotF
				  << "), symB=(" << symBGotE << "," << symBGotF << "), hotAllocs=" << fairAllocs << "\n";
	}

	// 2B. Seamless Server-Meshing Authority Handoff + Hysteresis + Conservation Invariant (sum == 1!).
	{
		MeshShardBounds shardA{ 1u, Vec3f{ 0.0f, -100.0f, -50.0f }, Vec3f{ 100.0f, 100.0f, 50.0f }, true };
		MeshShardBounds shardB{ 2u, Vec3f{ 100.0f, -100.0f, -50.0f }, Vec3f{ 200.0f, 100.0f, 50.0f }, true };
		check( static_cast<bool>( engine.registerMeshShard( shardA ) ), "register shard A" );
		check( static_cast<bool>( engine.registerMeshShard( shardB ) ), "register shard B" );

		constexpr uint32_t kEntityId = 777u;
		check( static_cast<bool>( engine.registerMeshEntity( kEntityId, 1u, Vec3f{ 50.0f, 0.0f, 0.0f } ) ),
			   "register mesh entity on shard 1" );
		check( engine.countAuthoritativeOwners( kEntityId ) == 1u,
			   "initial authoritative owner count == 1" );

		bool sawLocalOwned = false;
		bool sawBorderGhost = false;
		bool sawTransferPrepared = false;
		bool sawAuthorityCommitted = false;
		bool sawRemoteGhost = false;
		bool exactOrderValid = true;
		int lastPhaseRank = -1;

		auto recordPhase = [&]( AuthorityHandoffState st ) noexcept {
			int rank = -1;
			switch ( st ) {
				case AuthorityHandoffState::LocalOwned:
					sawLocalOwned = true;
					rank = 0;
					break;
				case AuthorityHandoffState::BorderGhostMirrored:
					sawBorderGhost = true;
					rank = 1;
					break;
				case AuthorityHandoffState::TransferPrepared:
					sawTransferPrepared = true;
					rank = 2;
					break;
				case AuthorityHandoffState::AuthorityCommitted:
					sawAuthorityCommitted = true;
					rank = 3;
					break;
				case AuthorityHandoffState::RemoteGhost:
					sawRemoteGhost = true;
					rank = 4;
					break;
			}
			// Before RemoteGhost settles back to LocalOwned on the new shard, phases progress monotonically.
			if ( !sawRemoteGhost && rank < lastPhaseRank ) {
				exactOrderValid = false;
			}
			if ( !sawRemoteGhost ) {
				lastPhaseRank = rank;
			}
		};

		uint64_t tick = 1ull;
		HandoffStepResult res{};
		uint64_t handoffHotAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;

			// Phase 1: Hysteresis stress test — oscillate 60 ticks across x = 100.0 within margin [96.5, 103.5]!
			for ( uint32_t i = 0u; i < 60u; ++i ) {
				const float x = ( ( i & 1u ) == 0u ) ? 96.5f : 103.5f;
				check( static_cast<bool>(
						   engine.stepEntityAuthorityHandoff( kEntityId, Vec3f{ x, 0.0f, 0.0f }, tick++, res ) ),
					   "border oscillation step succeeds" );
				check( res.authoritativeOwnerCount == 1u, "owner count == 1 during border oscillation" );
				check( res.authoritativeShardId == 1u, "hysteresis keeps shard 1 authoritative on border jitter" );
				check( res.handoffCount == 0u && !res.authorityTransferred,
					   "zero ping-pong handoffs within hysteresis margin" );
			}

			// Retreat inside shard 1 to reset cleanly to LocalOwned before clean traversal.
			check( static_cast<bool>(
					   engine.stepEntityAuthorityHandoff( kEntityId, Vec3f{ 90.0f, 0.0f, 0.0f }, tick++, res ) ),
				   "retreat to shard 1 interior succeeds" );
			check( res.currentState == AuthorityHandoffState::LocalOwned && res.authoritativeOwnerCount == 1u,
				   "returned cleanly to LocalOwned on shard 1" );

			// Phase 2: Full clean crossing from x = 90 -> x = 120 across x = 100 boundary.
			for ( uint32_t step = 0u; step <= 30u; ++step ) {
				const float x = 90.0f + static_cast<float>( step );
				check( static_cast<bool>(
						   engine.stepEntityAuthorityHandoff( kEntityId, Vec3f{ x, 0.0f, 0.0f }, tick++, res ) ),
					   "shard crossing step succeeds" );
				check( res.authoritativeOwnerCount == 1u && engine.countAuthoritativeOwners( kEntityId ) == 1u,
					   "EXACT ownership conservation sum(isAuthoritative) == 1 on every tick" );
				recordPhase( res.currentState );
				if ( res.authorityTransferred ) {
					check( res.previousAuthoritativeShardId == 1u && res.authoritativeShardId == 2u,
						   "atomic transfer switches authority 1 -> 2" );
					check( res.currentState == AuthorityHandoffState::AuthorityCommitted,
						   "transfer tick is AuthorityCommitted" );
				}
			}

			// Phase 3: Post-handoff border oscillation inside [96.5, 103.5] must NOT ping-pong back to shard 1!
			for ( uint32_t i = 0u; i < 40u; ++i ) {
				const float x = ( ( i & 1u ) == 0u ) ? 103.5f : 96.5f;
				check( static_cast<bool>(
						   engine.stepEntityAuthorityHandoff( kEntityId, Vec3f{ x, 0.0f, 0.0f }, tick++, res ) ),
					   "post-handoff oscillation step succeeds" );
				check( res.authoritativeOwnerCount == 1u, "owner count == 1 during post-handoff oscillation" );
				check( res.authoritativeShardId == 2u && res.handoffCount == 1u,
					   "post-handoff hysteresis prevents reverse ping-pong back to shard 1" );
			}

			handoffHotAllocs = probe.allocations();
		}
		check( handoffHotAllocs == 0ull, "server-meshing handoff machine allocates 0 bytes" );
		check( sawLocalOwned && sawBorderGhost && sawTransferPrepared && sawAuthorityCommitted && sawRemoteGhost,
			   "all 5 handoff states observed (LocalOwned->BorderGhost->TransferPrepared->Committed->RemoteGhost)" );
		check( exactOrderValid, "handoff state machine progressed in strict canonical order" );
		check( engine.isShardAuthoritativeForEntity( kEntityId, 2u ) &&
				   !engine.isShardAuthoritativeForEntity( kEntityId, 1u ),
			   "shard 2 holds exclusive final authority" );

		std::cout << "  [Suite 2B] Server Meshing: 5-state handoff verified, 100 oscillation ticks -> 0 ping-pong, "
					 "sum(isAuthoritative)==1 on all "
				  << ( tick - 1ull ) << " ticks, hotAllocs=" << handoffHotAllocs << "\n";
	}

	// 2B-2. Regression: 3-Shard Handoff Revalidation (A=[0,100], B=[100,108], C=[108,200])
	//       Entity moving past narrow B into C during B's confirmation window MUST retarget & commit C (not B)!
	{
		MultiplayerLiveOpsEngine mesh3;
		check( static_cast<bool>( mesh3.initialize( cfg ) ), "3-shard retarget engine initializes" );
		check( static_cast<bool>( mesh3.registerMeshShard(
				   MeshShardBounds{ 1u, Vec3f{ 0.0f, -100.0f, -50.0f }, Vec3f{ 100.0f, 100.0f, 50.0f }, true } ) ),
			   "register shard A" );
		check( static_cast<bool>( mesh3.registerMeshShard(
				   MeshShardBounds{ 2u, Vec3f{ 100.0f, -100.0f, -50.0f }, Vec3f{ 108.0f, 100.0f, 50.0f }, true } ) ),
			   "register narrow shard B" );
		check( static_cast<bool>( mesh3.registerMeshShard(
				   MeshShardBounds{ 3u, Vec3f{ 108.0f, -100.0f, -50.0f }, Vec3f{ 200.0f, 100.0f, 50.0f }, true } ) ),
			   "register shard C" );
		check( static_cast<bool>( mesh3.registerMeshEntity( 888u, 1u, Vec3f{ 90.0f, 0.0f, 0.0f } ) ),
			   "register fast entity on shard A" );

		HandoffStepResult hr{};
		const std::array<float, 6> xs{ 99.0f, 105.0f, 109.0f, 110.0f, 111.0f, 112.0f };
		for ( size_t i = 0u; i < xs.size(); ++i ) {
			check( static_cast<bool>( mesh3.stepEntityAuthorityHandoff(
					   888u, Vec3f{ xs[i], 0.0f, 0.0f }, static_cast<uint64_t>( i + 1u ), hr ) ),
				   "3-shard handoff step succeeds" );
			check( hr.authoritativeOwnerCount == 1u, "3-shard conservation sum(isAuthoritative)==1" );
			// Never commit narrow Shard B when entity is already inside Shard C (x > 108)!
			if ( xs[i] > 108.0f ) {
				check( hr.authoritativeShardId != 2u,
					   "entity already inside Shard C must NEVER commit stale Shard B" );
			}
		}
		check( mesh3.isShardAuthoritativeForEntity( 888u, 3u ),
			   "fast entity crossing narrow Shard B into C commits authority to Shard C" );
	}
	std::cout << "[Suite 2] Dynamic AOI Priority Bandwidth Cap & Seamless Server Meshing: OK\n";
}

// ============================================================================
// Suite 3: Server-Side Lag-Compensated Rewind Hitbox Verification
// ============================================================================
void testSuite3LagCompensatedRewindHitboxes( const MultiplayerVoipAoiAndLagCompConfig& cfg ) {
	MultiplayerLiveOpsEngine engine;
	check( static_cast<bool>( engine.initialize( cfg ) ), "Suite 3 engine initializes cleanly" );

	constexpr uint32_t kShooterId = 1001u;
	constexpr uint32_t kTargetId = 2001u;
	constexpr float kTargetSpeedX = 10.0f; // 10 m/s along +X => x(tMs) = tMs * 0.01 m

	auto makeAnatomicalHitboxes = []( float rootX ) noexcept {
		std::array<HitboxPrimitive, 3> prims{};
		// Head sphere centered at (rootX, 0, 1.72), radius 0.12 m.
		prims[0] = HitboxPrimitive{ Vec3f{ rootX, 0.0f, 1.72f }, Vec3f{ rootX, 0.0f, 1.72f }, 0.12f,
									HitboxZone::Head, HitboxShapeKind::Sphere, 1u };
		// Torso capsule from z = 0.90 to z = 1.52, radius 0.22 m.
		prims[1] = HitboxPrimitive{ Vec3f{ rootX, 0.0f, 0.90f }, Vec3f{ rootX, 0.0f, 1.52f }, 0.22f,
									HitboxZone::Torso, HitboxShapeKind::Capsule, 2u };
		// Lower limb capsule from z = 0.10 to z = 0.84, radius 0.11 m.
		prims[2] = HitboxPrimitive{ Vec3f{ rootX, 0.0f, 0.10f }, Vec3f{ rootX, 0.0f, 0.84f }, 0.11f,
									HitboxZone::Limb, HitboxShapeKind::Capsule, 3u };
		return prims;
	};

	LagCompHitResult unrewoundRes{}, headRes{}, torsoRes{}, limbRes{}, spoofMissRes{}, spoofClampedHitRes{};
	uint64_t rewindHotAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;

		// Record 32 snapshots at 16 ms cadence: t = 504 ms .. 1000 ms (496 ms span > 300 ms history).
		for ( uint32_t k = 0u; k < 32u; ++k ) {
			const double tMs = 504.0 + static_cast<double>( k ) * 16.0;
			const float xM = static_cast<float>( tMs * 0.001 ) * kTargetSpeedX;
			const auto prims = makeAnatomicalHitboxes( xM );
			const LagCompSnapshot snap{ kTargetId, k + 1u, tMs, Vec3f{ xM, 0.0f, 0.0f },
										Vec3f{ kTargetSpeedX, 0.0f, 0.0f }, 3u };
			check( static_cast<bool>( engine.recordLagCompSnapshot( snap, prims ) ),
				   "record lag-comp snapshot succeeds" );
		}

		// Shot fired at server time 1000 ms with 100 ms RTT & 16 ms interp => rewind = 66 ms => t = 934 ms (x = 9.34 m).
		// Target's current unrewound X at 1000 ms is 10.00 m!
		LagCompRayQuery qUnrewound{};
		qUnrewound.shooterEntityId = kShooterId;
		qUnrewound.targetEntityId = kTargetId;
		qUnrewound.shotServerTimeMs = 1000.0;
		qUnrewound.clientRttMs = 100.0;
		qUnrewound.interpDelayMs = 16.0;
		qUnrewound.rayOriginM = Vec3f{ 9.34f, -20.0f, 1.72f };
		qUnrewound.rayDir = Vec3f{ 0.0f, 1.0f, 0.0f };
		qUnrewound.maxRayDistanceM = 100.0f;
		qUnrewound.enableLagCompensation = false;
		check( static_cast<bool>( engine.verifyLagCompRayHit( qUnrewound, unrewoundRes ) ),
			   "unrewound ray query succeeds" );

		// Same exact ray WITH lag compensation enabled -> hits historical interpolated Head at x = 9.34 m!
		LagCompRayQuery qHead = qUnrewound;
		qHead.enableLagCompensation = true;
		check( static_cast<bool>( engine.verifyLagCompRayHit( qHead, headRes ) ),
			   "rewound head ray query succeeds" );

		// Rewound Torso capsule query at (9.34, -20.0, 1.20).
		LagCompRayQuery qTorso = qHead;
		qTorso.rayOriginM = Vec3f{ 9.34f, -20.0f, 1.20f };
		check( static_cast<bool>( engine.verifyLagCompRayHit( qTorso, torsoRes ) ),
			   "rewound torso ray query succeeds" );

		// Rewound Limb capsule query at (9.34, -20.0, 0.45).
		LagCompRayQuery qLimb = qHead;
		qLimb.rayOriginM = Vec3f{ 9.34f, -20.0f, 0.45f };
		check( static_cast<bool>( engine.verifyLagCompRayHit( qLimb, limbRes ) ),
			   "rewound limb ray query succeeds" );

		// Spoofed latency attack: client claims 1,000 ms RTT (500 ms half-RTT + 16 ms = 516 ms > maxRewindMs 250 ms!).
		LagCompRayQuery qSpoofMiss = qHead;
		qSpoofMiss.clientRttMs = 1000.0;
		qSpoofMiss.rayOriginM = Vec3f{ 5.00f, -20.0f, 1.72f }; // 500 ms ago position -> MUST MISS after clamp!
		check( static_cast<bool>( engine.verifyLagCompRayHit( qSpoofMiss, spoofMissRes ) ),
			   "spoofed 500ms rewind query executes" );

		// Same clamped rewind tested against clamped 250 ms-ago position (t = 750 ms -> x = 7.50 m) -> HITS!
		LagCompRayQuery qSpoofClampHit = qSpoofMiss;
		qSpoofClampHit.rayOriginM = Vec3f{ 7.50f, -20.0f, 1.72f };
		check( static_cast<bool>( engine.verifyLagCompRayHit( qSpoofClampHit, spoofClampedHitRes ) ),
			   "clamped 250ms rewind ray query executes" );

		rewindHotAllocs = probe.allocations();
	}
	check( rewindHotAllocs == 0ull, "lag-comp snapshot recording & rewind ray verification allocate 0 bytes" );

	check( !unrewoundRes.hit, "unrewound ray misses moving target's current x=10.0m position" );
	check( headRes.hit && headRes.hitEntityId == kTargetId && headRes.hitZone == HitboxZone::Head,
		   "lag-compensated rewind hits exact historical Head sphere" );
	check( headRes.usedInterpolation && !headRes.rewindClamped,
		   "100ms RTT rewind linearly interpolated between ticks without clamping" );
	checkNear( headRes.appliedRewindMs, 66.0, 1e-6, "appliedRewindMs == 100*0.5 + 16 == 66 ms" );
	checkNear( headRes.resolvedTimeMs, 934.0, 1e-6, "resolvedTimeMs == 934 ms" );
	checkNear( headRes.rewoundRootPosM.x, 9.34, 1e-4, "interpolated rewound root X == 9.34 m" );
	checkNear( headRes.damageMultiplier, cfg.lagCompensation.headDamageMultiplier, 1e-5,
			   "head hit returns configured head damage multiplier" );

	check( torsoRes.hit && torsoRes.hitZone == HitboxZone::Torso, "rewound ray hits exact historical Torso capsule" );
	checkNear( torsoRes.damageMultiplier, cfg.lagCompensation.torsoDamageMultiplier, 1e-5,
			   "torso hit returns configured torso damage multiplier" );
	check( limbRes.hit && limbRes.hitZone == HitboxZone::Limb, "rewound ray hits exact historical Limb capsule" );
	checkNear( limbRes.damageMultiplier, cfg.lagCompensation.limbDamageMultiplier, 1e-5,
			   "limb hit returns configured limb damage multiplier" );

	check( !spoofMissRes.hit && spoofMissRes.rewindClamped,
		   "spoofed 500ms latency clamped by maxRewindMs so 500ms-old target position misses" );
	checkNear( spoofMissRes.appliedRewindMs, cfg.lagCompensation.maxRewindMs, 1e-6,
			   "spoofed rewind strictly clamped to max_rewind_ms (250 ms)" );
	checkNear( spoofMissRes.resolvedTimeMs, 750.0, 1e-6, "clamped resolvedTimeMs == 750 ms" );
	check( spoofClampedHitRes.hit && spoofClampedHitRes.rewindClamped &&
			   spoofClampedHitRes.hitZone == HitboxZone::Head,
		   "clamped 250ms historical position at x=7.50m hits cleanly" );

	std::cout << "  [Suite 3] Lag-Comp Rewind: unrewound=MISS, rewound(66ms)=HIT(" << hitboxZoneName( headRes.hitZone )
			  << " @" << headRes.rewoundRootPosM.x << "m), spoof(516ms)->clamped(" << spoofMissRes.appliedRewindMs
			  << "ms), hotAllocs=" << rewindHotAllocs << "\n";

	// 3B. Regression: Reordered hitbox primitive arrays matched by stable partId (zero phantom mid-air hits!).
	{
		MultiplayerLiveOpsEngine partEngine;
		check( static_cast<bool>( partEngine.initialize( cfg ) ), "partId lag-comp engine initializes" );
		const HitboxPrimitive limb11{ Vec3f{ 5.0f, -1.0f, 1.0f }, Vec3f{ 5.0f, -1.0f, 1.0f }, 0.10f,
									  HitboxZone::Limb, HitboxShapeKind::Sphere, 11u };
		const HitboxPrimitive limb12{ Vec3f{ 5.0f, 1.0f, 1.0f }, Vec3f{ 5.0f, 1.0f, 1.0f }, 0.10f,
									  HitboxZone::Limb, HitboxShapeKind::Sphere, 12u };
		const std::array<HitboxPrimitive, 2> orderA{ limb11, limb12 };
		const std::array<HitboxPrimitive, 2> orderB{ limb12, limb11 }; // Swapped order!

		check( static_cast<bool>( partEngine.recordLagCompSnapshot(
				   LagCompSnapshot{ 3001u, 1u, 100.0, Vec3f{ 5.0f, 0.0f, 0.0f }, Vec3f{}, 2u }, orderA ) ),
			   "record snapshot A (11,12)" );
		check( static_cast<bool>( partEngine.recordLagCompSnapshot(
				   LagCompSnapshot{ 3001u, 2u, 120.0, Vec3f{ 5.0f, 0.0f, 0.0f }, Vec3f{}, 2u }, orderB ) ),
			   "record snapshot B (12,11)" );

		// Ray along y=0.0 at midpoint t=110ms MUST MISS (index-lerp would invent a phantom sphere at y=0.0!).
		LagCompRayQuery qMid{};
		qMid.shooterEntityId = 999u;
		qMid.targetEntityId = 3001u;
		qMid.shotServerTimeMs = 120.0;
		qMid.clientRttMs = 20.0;
		qMid.interpDelayMs = 0.0; // resolvedTimeMs = 110.0 (alpha = 0.5)
		qMid.rayOriginM = Vec3f{ 0.0f, 0.0f, 1.0f };
		qMid.rayDir = Vec3f{ 1.0f, 0.0f, 0.0f };
		qMid.maxRayDistanceM = 20.0f;
		qMid.enableLagCompensation = true;
		LagCompHitResult midRes{};
		check( static_cast<bool>( partEngine.verifyLagCompRayHit( qMid, midRes ) ), "midpoint partId ray executes" );
		check( !midRes.hit, "reordered hitbox arrays matched by partId must NOT invent phantom mid-air hit at y=0" );

		// Actual stationary limbs at y=-1.0 (part 11) and y=+1.0 (part 12) STILL hit!
		LagCompRayQuery q11 = qMid;
		q11.rayOriginM = Vec3f{ 0.0f, -1.0f, 1.0f };
		LagCompHitResult hit11{};
		check( static_cast<bool>( partEngine.verifyLagCompRayHit( q11, hit11 ) ) && hit11.hit &&
				   hit11.hitPartId == 11u,
			   "stationary limb partId=11 hits at y=-1.0 across reordered snapshots" );

		LagCompRayQuery q12 = qMid;
		q12.rayOriginM = Vec3f{ 0.0f, 1.0f, 1.0f };
		LagCompHitResult hit12{};
		check( static_cast<bool>( partEngine.verifyLagCompRayHit( q12, hit12 ) ) && hit12.hit &&
				   hit12.hitPartId == 12u,
			   "stationary limb partId=12 hits at y=+1.0 across reordered snapshots" );
	}
	std::cout << "[Suite 3] Server-Side Lag-Compensated Rewind Hitbox Verification: OK\n";
}

// ============================================================================
// Suite 4: Deterministic Anti-Cheat Kinematic & State-Digest Tamper Proof
// ============================================================================
void testSuite4AntiCheatIntegrityAndKinematics( const MultiplayerVoipAoiAndLagCompConfig& cfg ) {
	MultiplayerLiveOpsEngine engine;
	check( static_cast<bool>( engine.initialize( cfg ) ), "Suite 4 engine initializes cleanly" );

	constexpr uint32_t kClientId = 42u;
	constexpr uint64_t kSalt = 0x5A17CAFEBEEF0042ull;
	const Vec3f initPos{ 0.0f, 0.0f, 0.0f };
	const Vec3f cruiseVel{ 8.0f, 0.0f, 0.0f }; // Well below max_horizontal_speed_mps (14 m/s)
	check( static_cast<bool>( engine.registerAntiCheatClient( kClientId, kSalt, initPos, 0.0, cruiseVel ) ),
		   "register anti-cheat client succeeds" );

	Sha256Digest chainDigest{};
	AntiCheatAuditResult teleportRes{}, digestTamperRes{}, replayRes{}, paramTamperRes{}, recoveryRes{};
	uint64_t antiCheatHotAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;

		// 4A. 30 consecutive legitimate movement frames @ 16 ms cadence pass cleanly.
		Vec3f curPos = initPos;
		double curTimeMs = 0.0;
		for ( uint32_t seq = 1u; seq <= 30u; ++seq ) {
			curTimeMs += 16.0;
			curPos.x += cruiseVel.x * 0.016f;
			AntiCheatClientFrame frame{};
			frame.clientId = kClientId;
			frame.sequence = seq;
			frame.clientTimeMs = curTimeMs;
			frame.positionM = curPos;
			frame.velocityMps = cruiseVel;
			frame.inputBits = 0x01u;
			frame.moveScale = 1.0f;
			frame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, frame, kSalt );

			AntiCheatAuditResult res{};
			check( static_cast<bool>( engine.auditAntiCheatFrame( frame, res ) ),
				   "legitimate anti-cheat audit executes" );
			check( res.valid && res.violationMask == 0u &&
					   res.primaryViolation == AntiCheatViolationCode::None && !res.kickRecommended,
				   "legitimate movement frame passes anti-cheat cleanly" );
			chainDigest = frame.claimedChainDigest;
		}

		// 4B. Speed-Hack / Teleport burst (even with a validly computed SHA-256 chain digest!).
		{
			AntiCheatClientFrame cheatFrame{};
			cheatFrame.clientId = kClientId;
			cheatFrame.sequence = 31u;
			cheatFrame.clientTimeMs = curTimeMs + 16.0;
			cheatFrame.positionM = Vec3f{ curPos.x + 50.0f, 0.0f, 0.0f }; // 50 m in 16 ms = 3125 m/s!
			cheatFrame.velocityMps = Vec3f{ 3125.0f, 0.0f, 0.0f };
			cheatFrame.inputBits = 0x01u;
			cheatFrame.moveScale = 1.0f;
			cheatFrame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, cheatFrame, kSalt );
			check( static_cast<bool>( engine.auditAntiCheatFrame( cheatFrame, teleportRes ) ),
				   "teleport cheat audit executes" );
		}

		// 4C. Tampered SHA-256 chain digest (legitimate kinematics, 1-bit flipped in digest).
		{
			AntiCheatClientFrame tamperFrame{};
			tamperFrame.clientId = kClientId;
			tamperFrame.sequence = 31u;
			tamperFrame.clientTimeMs = curTimeMs + 16.0;
			tamperFrame.positionM = Vec3f{ curPos.x + cruiseVel.x * 0.016f, 0.0f, 0.0f };
			tamperFrame.velocityMps = cruiseVel;
			tamperFrame.inputBits = 0x01u;
			tamperFrame.moveScale = 1.0f;
			tamperFrame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, tamperFrame, kSalt );
			tamperFrame.claimedChainDigest.bytes[0] ^= 0x01u; // Flip single bit!
			check( static_cast<bool>( engine.auditAntiCheatFrame( tamperFrame, digestTamperRes ) ),
				   "tampered digest audit executes" );
		}

		// 4D. Sequence replay forgery (replaying already-accepted sequence 30).
		{
			AntiCheatClientFrame replayFrame{};
			replayFrame.clientId = kClientId;
			replayFrame.sequence = 30u; // Replay!
			replayFrame.clientTimeMs = curTimeMs + 16.0;
			replayFrame.positionM = Vec3f{ curPos.x + cruiseVel.x * 0.016f, 0.0f, 0.0f };
			replayFrame.velocityMps = cruiseVel;
			replayFrame.inputBits = 0x01u;
			replayFrame.moveScale = 1.0f;
			replayFrame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, replayFrame, kSalt );
			check( static_cast<bool>( engine.auditAntiCheatFrame( replayFrame, replayRes ) ),
				   "sequence replay audit executes" );
		}

		// 4E. Out-of-bounds parameter tampering (moveScale = 4.5 > 1.0).
		{
			AntiCheatClientFrame paramFrame{};
			paramFrame.clientId = kClientId;
			paramFrame.sequence = 31u;
			paramFrame.clientTimeMs = curTimeMs + 16.0;
			paramFrame.positionM = Vec3f{ curPos.x + cruiseVel.x * 0.016f, 0.0f, 0.0f };
			paramFrame.velocityMps = cruiseVel;
			paramFrame.inputBits = 0x01u;
			paramFrame.moveScale = 4.5f; // Tampered moveScale!
			paramFrame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, paramFrame, kSalt );
			check( static_cast<bool>( engine.auditAntiCheatFrame( paramFrame, paramTamperRes ) ),
				   "parameter tamper audit executes" );
		}

		// 4F. Authoritative chain remained unpoisoned — honest seq 31 still verifies cleanly!
		{
			AntiCheatClientFrame honestFrame{};
			honestFrame.clientId = kClientId;
			honestFrame.sequence = 31u;
			honestFrame.clientTimeMs = curTimeMs + 16.0;
			honestFrame.positionM = Vec3f{ curPos.x + cruiseVel.x * 0.016f, 0.0f, 0.0f };
			honestFrame.velocityMps = cruiseVel;
			honestFrame.inputBits = 0x01u;
			honestFrame.moveScale = 1.0f;
			honestFrame.claimedChainDigest = computeAntiCheatChainDigest( chainDigest, honestFrame, kSalt );
			check( static_cast<bool>( engine.auditAntiCheatFrame( honestFrame, recoveryRes ) ),
				   "post-attack honest frame audit executes" );
		}

		antiCheatHotAllocs = probe.allocations();
	}
	check( antiCheatHotAllocs == 0ull, "anti-cheat SHA-256 chain & kinematic audits allocate 0 bytes" );

	check( !teleportRes.valid && hasViolation( teleportRes.violationMask, AntiCheatViolationCode::TeleportDetected ) &&
			   hasViolation( teleportRes.violationMask, AntiCheatViolationCode::HorizontalSpeedExceeded ) &&
			   teleportRes.primaryViolation == AntiCheatViolationCode::TeleportDetected,
		   "teleport speed-hack flagged with TeleportDetected + HorizontalSpeedExceeded" );

	check( !digestTamperRes.valid &&
			   hasViolation( digestTamperRes.violationMask, AntiCheatViolationCode::DigestChainMismatch ) &&
			   digestTamperRes.primaryViolation == AntiCheatViolationCode::DigestChainMismatch,
		   "1-bit tampered digest flagged with DigestChainMismatch" );

	check( !replayRes.valid && hasViolation( replayRes.violationMask, AntiCheatViolationCode::SequenceReplay ) &&
			   replayRes.primaryViolation == AntiCheatViolationCode::SequenceReplay && replayRes.kickRecommended,
		   "sequence replay flagged with SequenceReplay & kickRecommended at violation threshold (3)" );

	check( !paramTamperRes.valid &&
			   hasViolation( paramTamperRes.violationMask, AntiCheatViolationCode::OutOfBoundsParameter ) &&
			   paramTamperRes.primaryViolation == AntiCheatViolationCode::OutOfBoundsParameter,
		   "out-of-bounds moveScale flagged with OutOfBoundsParameter" );

	check( recoveryRes.valid && recoveryRes.violationMask == 0u,
		   "rejected tampered frames did not poison authoritative SHA-256 chain" );

	std::cout << "  [Suite 4] Anti-Cheat: teleport=" << antiCheatViolationName( teleportRes.primaryViolation )
			  << ", digestTamper=" << antiCheatViolationName( digestTamperRes.primaryViolation )
			  << ", replay=" << antiCheatViolationName( replayRes.primaryViolation )
			  << ", paramTamper=" << antiCheatViolationName( paramTamperRes.primaryViolation )
			  << ", hotAllocs=" << antiCheatHotAllocs << "\n";

	// 4G. Regression: Server-authorized baseline resync after pause/stall + unregisterClient slot churn > 256!
	{
		MultiplayerLiveOpsEngine churnEngine;
		check( static_cast<bool>( churnEngine.initialize( cfg ) ), "Suite 4G churn engine initializes" );

		// Pause/stall recovery via resyncAntiCheatClientBaseline.
		constexpr uint32_t kPauseClient = 9001u;
		constexpr uint64_t kPauseSalt = 0x123456789ABCDEF0ull;
		Sha256Digest pauseDigest{};
		check( static_cast<bool>(
				   churnEngine.registerAntiCheatClient( kPauseClient, kPauseSalt, Vec3f{}, 1000.0, Vec3f{} ) ),
			   "register pause client succeeds" );

		AntiCheatClientFrame stalledFrame{};
		stalledFrame.clientId = kPauseClient;
		stalledFrame.sequence = 1u;
		stalledFrame.clientTimeMs = 1300.0; // 300ms pause > maxClientDtMs (250ms)
		stalledFrame.positionM = Vec3f{};
		stalledFrame.velocityMps = Vec3f{};
		stalledFrame.moveScale = 1.0f;
		stalledFrame.claimedChainDigest = computeAntiCheatChainDigest( pauseDigest, stalledFrame, kPauseSalt );
		AntiCheatAuditResult stallAudit{};
		check( static_cast<bool>( churnEngine.auditAntiCheatFrame( stalledFrame, stallAudit ) ),
			   "stalled frame audits" );
		check( !stallAudit.valid &&
				   hasViolation( stallAudit.violationMask, AntiCheatViolationCode::InvalidDeltaTime ),
			   "300ms stall flagged with InvalidDeltaTime before resync" );

		// Server authorizes baseline resync after legitimate pause -> subsequent 16ms frames pass cleanly!
		check( static_cast<bool>( churnEngine.resyncAntiCheatClientBaseline(
				   kPauseClient, 1u, 1300.0, Vec3f{}, Vec3f{}, &stalledFrame.claimedChainDigest, true ) ),
			   "server-authorized baseline resync succeeds" );
		pauseDigest = stalledFrame.claimedChainDigest;

		for ( uint32_t s = 2u; s <= 5u; ++s ) {
			AntiCheatClientFrame resumed{};
			resumed.clientId = kPauseClient;
			resumed.sequence = s;
			resumed.clientTimeMs = 1300.0 + static_cast<double>( s - 1u ) * 16.0;
			resumed.positionM = Vec3f{};
			resumed.velocityMps = Vec3f{};
			resumed.moveScale = 1.0f;
			resumed.claimedChainDigest = computeAntiCheatChainDigest( pauseDigest, resumed, kPauseSalt );
			AntiCheatAuditResult r{};
			check( static_cast<bool>( churnEngine.auditAntiCheatFrame( resumed, r ) ) && r.valid &&
					   !r.kickRecommended,
				   "post-resync 16ms frame passes cleanly without false kick" );
			pauseDigest = resumed.claimedChainDigest;
		}
		check( static_cast<bool>( churnEngine.unregisterClient( kPauseClient ) ),
			   "unregisterClient reclaims pause client slot" );

		// Churn 300 distinct clients (> maxTrackedClients=256) with 0 heap allocations!
		uint64_t churnAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( uint32_t c = 1u; c <= 300u; ++c ) {
				const uint32_t cid = 10000u + c;
				check( static_cast<bool>( churnEngine.registerAntiCheatClient( cid, kPauseSalt + c, Vec3f{}, 0.0 ) ),
					   "churn registerAntiCheatClient succeeds beyond maxTrackedClients via slot reuse" );
				check( static_cast<bool>( churnEngine.unregisterClient( cid ) ),
					   "churn unregisterClient reclaims slot cleanly" );
			}
			churnAllocs = probe.allocations();
		}
		check( churnAllocs == 0ull, "300-client connect/disconnect churn performs 0 heap allocations" );
		check( churnEngine.activeAntiCheatClientCount() == 0u,
			   "all 300 churned clients cleanly reclaimed (activeCount == 0)" );
	}
	std::cout << "[Suite 4] Anti-Cheat Kinematic & State-Digest Tamper Proof: OK\n";
}

} // namespace

int main() {
	@autoreleasepool {
		std::cout << "=== OrraMetal Pillar 9: MultiplayerVoipAoiAndLagComp Verification ===\n";
		const MultiplayerVoipAoiAndLagCompConfig baseCfg = testSuite0ConfigOverridesAndDisabled();
		testSuite1VoipCodecJitterPlcAndAcoustics( baseCfg );
		testSuite2AoiBandwidthCapAndServerMeshing( baseCfg );
		testSuite3LagCompensatedRewindHitboxes( baseCfg );
		testSuite4AntiCheatIntegrityAndKinematics( baseCfg );

		std::cout << "=== Summary: checksPassed=" << gChecksPassed << ", failures=" << gFailures << " ===\n";
		return ( gFailures == 0u ) ? 0 : 1;
	}
}
