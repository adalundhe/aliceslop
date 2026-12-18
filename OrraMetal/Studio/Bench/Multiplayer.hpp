#pragma once

// Offline multiplayer live-ops bench wrapping MultiplayerLiveOpsEngine:
//   1. Proximity VoIP (4-bit IMA-ADPCM / 8-bit G.711 mu-law, VAD, adaptive jitter buffer,
//      pitch-period PLC recovery, and HardwareRtAcoustics spatial routing)
//   2. Spatial-hash AOI with bandwidth budgeting & starvation-free priority accumulator +
//      5-state server-meshing authority handoff with exact single-owner conservation
//   3. Server-side lag-compensated rewind hitbox verifier (head/torso/limb swept-segment bridge)
//   4. Deterministic FIPS 180-4 SHA-256 chain-digest & kinematic plausibility anti-cheat auditor

#include "Bench.hpp"
#include "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class MultiplayerLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return {
			"multiplayer",
			"Multiplayer",
			"MultiplayerVoipAoiAndLagComp proximity VoIP/PLC, starvation-free AOI, server meshing, lag-comp rewind, and SHA-256 anti-cheat.",
			"OrraMetal/Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp",
		};
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice( "voipCodec", voipCodec_, { "adpcm_4bit", "mulaw_8bit" },
					  "VoIP codec: 4-bit IMA-ADPCM (64 kbps) or 8-bit ITU-T G.711 mu-law (128 kbps)." );
		knobs.number( "packetLoss", packetLoss_, 0.0, 0.5,
					  "Fraction of VoIP packets dropped before the jitter buffer to exercise pitch-period PLC." );
		knobs.whole( "clientCount", clientCount_, 2, 24,
					 "Active clients querying AOI (drives 3x crowd entities under the bandwidth cap)." );
		knobs.whole( "bandwidthBudget", bandwidthBudget_, 192, 2048,
					 "Per-client AOI replication byte budget per 50 Hz tick (48 B per entity update)." );
		knobs.number( "entitySpeed", entitySpeed_, 0.0, 24.0,
					  "Target and client lateral speed in m/s (anti-cheat horizontal limit is 14 m/s)." );
		knobs.number( "rewindLatencyMs", rewindLatencyMs_, 0.0, 300.0,
					  "Simulated client RTT in milliseconds for server-side lag-compensated rewind shots." );
		knobs.number( "wallOcclusion", wallOcclusion_, 0.0, 1.0,
					  "Acoustic wall occlusion [0..1] between VoIP talker and listener." );
		knobs.flag( "tamperDigest", tamperDigest_,
					"Flip a byte in the client's SHA-256 anti-cheat chain digest to verify tamper rejection." );
	}

	void changed() override { rebuildAndWarmup(); }

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".step",
			"Advances the 50 Hz multiplayer server simulation (VoIP/PLC, AOI fairness, shard handoff, rewind history, anti-cheat audit).",
			Access::Write,
			schema::object( { { "ticks", from( schema::integer( 1, 60, "Server ticks to advance at 20 ms/tick." ), 10 ),
								false } } ),
			schema::any(),
			[this]( const Json& params, Call& ) {
				const Json* t = params.find( "ticks" );
				const uint32_t count = t ? static_cast<uint32_t>( t->integer() ) : 10u;
				stepTicks( count );
				evaluateRewindShot( lastAimZone_ );
				return remote::ok( state() );
			},
		} );
		methods.add( Method{
			owner + ".shootRewind",
			"Fires a hitscan ray at the moving target's client-perceived position and compares lag-comp rewind ON vs OFF.",
			Access::Write,
			schema::object( { { "aimZone",
								schema::choice( { "head", "torso" }, "Target hitbox zone aimed at by the shooter." )
									.set( "default", "head" ),
								false } } ),
			schema::any(),
			[this]( const Json& params, Call& ) {
				const Json* z = params.find( "aimZone" );
				const std::string zone = z ? std::string( z->string() ) : std::string( "head" );
				lastAimZone_ = zone;
				evaluateRewindShot( zone );
				return remote::ok( state() );
			},
		} );
		methods.add( Method{
			owner + ".reset",
			"Restores default multiplayer settings, resets all arenas, warms up history, and evaluates a baseline rewind shot.",
			Access::Write,
			schema::nothing(),
			schema::any(),
			[this]( const Json&, Call& ) {
				voipCodec_ = "adpcm_4bit";
				packetLoss_ = 0.15;
				clientCount_ = 10;
				bandwidthBudget_ = 480;
				entitySpeed_ = 8.0;
				rewindLatencyMs_ = 120.0;
				wallOcclusion_ = 0.35;
				tamperDigest_ = false;
				lastAimZone_ = "head";
				rebuildAndWarmup();
				return remote::ok( state() );
			},
		} );
	}

	void results( Json& out ) const override {
		out.set( "tick", int64_t( tick_ ) )
			.set( "serverTimeMs", rounded( serverTimeMs_, 100. ) )
			.set( "voipWireBytes", int64_t( voipWireBytes_ ) )
			.set( "voipCompressionRatio", rounded( voipCompressionRatio_, 1000. ) )
			.set( "voipBitrateKbps", rounded( voipBitrateKbps_, 100. ) )
			.set( "voipFramesDecoded", int64_t( voipFramesDecoded_ ) )
			.set( "voipPlcFrames", int64_t( voipPlcFrames_ ) )
			.set( "voipCleanSnrDb", rounded( voipCleanSnrDb_, 100. ) )
			.set( "voipPlcSnrDb", rounded( voipPlcSnrDb_, 100. ) )
			.set( "voipMeanSnrDb", rounded( voipMeanSnrDb_, 100. ) )
			.set( "voipAcousticDirectGain", rounded( voipAcousticDirectGain_, 10000. ) )
			.set( "voipAcousticLpfHz", rounded( voipAcousticLpfHz_, 10. ) )
			.set( "voipIntelligibility01", rounded( voipIntelligibility01_, 10000. ) )
			.set( "aoiEntityCount", int64_t( aoiEntityCount_ ) )
			.set( "aoiSelectedPerTick", int64_t( aoiSelectedPerTick_ ) )
			.set( "aoiDeferredPerTick", int64_t( aoiDeferredPerTick_ ) )
			.set( "aoiBytesUsed", int64_t( aoiBytesUsed_ ) )
			.set( "aoiByteBudget", int64_t( aoiByteBudget_ ) )
			.set( "aoiJainsFairness", rounded( aoiJainsFairness_, 10000. ) )
			.set( "aoiMaxStarvationTicks", int64_t( aoiMaxStarvationTicks_ ) )
			.set( "shardAuthoritativeId", int64_t( shardAuthoritativeId_ ) )
			.set( "shardHandoffState", shardHandoffState_ )
			.set( "shardHandoffCount", int64_t( shardHandoffCount_ ) )
			.set( "shardOwnerConservationOk", shardOwnerConservationOk_ )
			.set( "aimZone", lastAimZone_ )
			.set( "rewindHit", rewindHit_ )
			.set( "noRewindHit", noRewindHit_ )
			.set( "rewindHitZone", rewindHitZone_ )
			.set( "rewindDamageMultiplier", rounded( rewindDamageMultiplier_, 100. ) )
			.set( "rewindRequestedMs", rounded( rewindRequestedMs_, 100. ) )
			.set( "rewindAppliedMs", rounded( rewindAppliedMs_, 100. ) )
			.set( "rewindClamped", rewindClamped_ )
			.set( "rewindUsedInterpolation", rewindUsedInterpolation_ )
			.set( "rewindHitErrorCm", rounded( rewindHitErrorCm_, 100. ) )
			.set( "antiCheatValid", antiCheatValid_ )
			.set( "antiCheatPrimaryViolation", antiCheatPrimaryViolation_ )
			.set( "antiCheatViolationMask", int64_t( antiCheatViolationMask_ ) )
			.set( "antiCheatCumulativeViolations", int64_t( antiCheatCumulativeViolations_ ) )
			.set( "antiCheatKickRecommended", antiCheatKickRecommended_ )
			.set( "antiCheatMeasuredSpeedMps", rounded( antiCheatMeasuredSpeedMps_, 1000. ) )
			.set( "antiCheatMeasuredAccelMps2", rounded( antiCheatMeasuredAccelMps2_, 100. ) )
			.set( "antiCheatChainDigestHex", antiCheatChainDigestHex_ );

		Json charts = Json::array();
		charts.push( chart( "VoIP SNR & PLC packet-loss recovery", "Frame", "SNR (dB) / PLC flag (20)",
							{ Curve{ "Frame SNR (dB)", voipSnrCurve_, "first" },
							  Curve{ "PLC active (20 = lost)", voipPlcCurve_, "third" } } ) );
		charts.push( chart( "AOI starvation ceiling & fairness", "Tick", "Max stale ticks / Jain x10",
							{ Curve{ "Max starvation age (ticks)", aoiStarvationCurve_, "first" },
							  Curve{ "Jain fairness x10", aoiFairnessCurve_, "second" } } ) );
		charts.push( chart( "Lag-comp rewind accuracy vs RTT", "Client RTT (ms)", "Error (cm) / Hit x10",
							{ Curve{ "Rewind error (cm)", rewindErrorCurve_, "third" },
							  Curve{ "Rewind hit (10=hit)", rewindHitCurve_, "first" },
							  Curve{ "No-rewind hit (10=hit)", noRewindHitCurve_, "second" } } ) );
		out.set( "charts", std::move( charts ) );

		Figure fig( "m" );
		fig.box( "ground", { -20.0, -2.0 }, { 0.0, 22.0 }, "Shard 1" );
		fig.box( "quiet", { 0.0, -2.0 }, { 20.0, 22.0 }, "Shard 2" );
		fig.box( "glass", { -4.0, -2.0 }, { 4.0, 22.0 }, "Handoff hysteresis" );
		if ( !targetTrail_.empty() ) {
			fig.line( "second", targetTrail_, "Target path" );
		}
		fig.dot( "solid", { shooterPos_.x, shooterPos_.y }, "Shooter" );
		fig.dot( "first", { rewoundTargetPos_.x, rewoundTargetPos_.y }, "Rewound target" );
		fig.dot( "third", { currentTargetPos_.x, currentTargetPos_.y }, "Live target" );
		fig.line( rewindHit_ ? "first" : "third",
				  { { shooterPos_.x, shooterPos_.y }, { lastRayEnd_.x, lastRayEnd_.y } }, "Shot ray" );
		out.set( "figure", std::move( fig ).json() );
	}

private:
	static constexpr double kTickDtMs = 20.0; // 50 Hz server tick (matches 320 samples @ 16 kHz)
	static constexpr uint32_t kFrameSamples = 320u;
	static constexpr uint32_t kSampleRateHz = 16000u;
	static constexpr uint32_t kHeroTargetEntityId = 1001u;
	static constexpr uint32_t kShooterEntityId = 9001u;
	static constexpr uint32_t kAntiCheatClientId = 1u;
	static constexpr uint64_t kSessionSalt = 0x5A17C0DE20260401ull;
	static constexpr uint32_t kShardLeftId = 1u;
	static constexpr uint32_t kShardRightId = 2u;

	[[nodiscard]] static double computeSnrDb( std::span<const float> ref, std::span<const float> test ) noexcept {
		const size_t n = std::min( ref.size(), test.size() );
		double sig = 0.0;
		double err = 0.0;
		for ( size_t i = 0u; i < n; ++i ) {
			const double r = double( ref[i] );
			const double d = double( test[i] ) - r;
			sig += r * r;
			err += d * d;
		}
		if ( sig <= 1e-12 ) {
			return 0.0;
		}
		if ( err <= 1e-12 ) {
			return 60.0;
		}
		return std::clamp( 10.0 * std::log10( sig / err ), -10.0, 60.0 );
	}

	[[nodiscard]] static std::string digestPrefixHex( const engine::network::services::Sha256Digest& d ) {
		char buf[17]{};
		for ( size_t i = 0u; i < 8u; ++i ) {
			std::snprintf( buf + i * 2u, 3u, "%02x", unsigned( d.bytes[i] ) );
		}
		return std::string( buf, 16u );
	}

	static void synthesizeVoicedFrame( uint32_t seq, std::span<float> outPcm ) noexcept {
		// Periodic voiced vowel-like signal (F0 = 160 Hz => exact 100-sample period at 16 kHz)
		// so autocorrelation PLC locks cleanly onto the fundamental pitch lag.
		const double baseSample = double( seq ) * double( outPcm.size() );
		constexpr double kTwoPi = 6.28318530717958647692;
		for ( size_t i = 0u; i < outPcm.size(); ++i ) {
			const double t = ( baseSample + double( i ) ) / double( kSampleRateHz );
			const double s = 0.36 * std::sin( kTwoPi * 160.0 * t ) +
							 0.16 * std::sin( kTwoPi * 320.0 * t + 0.4 ) +
							 0.08 * std::sin( kTwoPi * 480.0 * t + 0.9 );
			outPcm[i] = static_cast<float>( std::clamp( s, -0.95, 0.95 ) );
		}
	}

	[[nodiscard]] engine::network::services::Vec3f targetPositionAtMs( double timeMs ) const noexcept {
		// Smooth horizontal patrol across the shard seam x = 0 at y = 16 m.
		const double speed = std::clamp( entitySpeed_, 0.0, 24.0 );
		const double span = 14.0;
		const double omega = ( speed > 1e-4 ) ? ( speed / span ) : 0.0;
		const double tSec = timeMs * 0.001;
		// Linearly traverse across x = 0 with gentle turnaround so speed matches entitySpeed_ cleanly.
		const double x = ( omega > 0.0 ) ? ( span * std::sin( omega * tSec - 0.65 ) ) : -2.0;
		return engine::network::services::Vec3f{ float( x ), 16.0f, 0.0f };
	}

	[[nodiscard]] engine::network::services::Vec3f targetVelocityAtMs( double timeMs ) const noexcept {
		const double speed = std::clamp( entitySpeed_, 0.0, 24.0 );
		const double span = 14.0;
		const double omega = ( speed > 1e-4 ) ? ( speed / span ) : 0.0;
		const double tSec = timeMs * 0.001;
		const double vx = ( omega > 0.0 ) ? ( span * omega * std::cos( omega * tSec - 0.65 ) ) : 0.0;
		return engine::network::services::Vec3f{ float( vx ), 0.0f, 0.0f };
	}

	static std::array<engine::network::services::HitboxPrimitive, 3>
	makeHumanoidHitboxes( const engine::network::services::Vec3f& root ) noexcept {
		using namespace engine::network::services;
		return {
			HitboxPrimitive{ Vec3f{ root.x, root.y, root.z + 1.62f }, Vec3f{ root.x, root.y, root.z + 1.62f },
							 0.14f, HitboxZone::Head, HitboxShapeKind::Sphere, 1u },
			HitboxPrimitive{ Vec3f{ root.x, root.y, root.z + 0.88f }, Vec3f{ root.x, root.y, root.z + 1.44f },
							 0.22f, HitboxZone::Torso, HitboxShapeKind::Capsule, 2u },
			HitboxPrimitive{ Vec3f{ root.x, root.y, root.z + 0.12f }, Vec3f{ root.x, root.y, root.z + 0.84f },
							 0.18f, HitboxZone::Limb, HitboxShapeKind::Capsule, 3u },
		};
	}

	void rebuildAndWarmup() {
		using namespace engine::network::services;
		MultiplayerVoipAoiAndLagCompConfig cfg{};
		cfg.enabled = true;
		cfg.voip.sampleRateHz = kSampleRateHz;
		cfg.voip.frameSamples = kFrameSamples;
		cfg.voip.quantizationBits = ( voipCodec_ == "mulaw_8bit" ) ? 8u : 4u;
		cfg.voip.targetBitrateBps = ( cfg.voip.quantizationBits == 8u ) ? 128000u : 64000u;
		cfg.voip.maxChannels = 4u;
		cfg.voip.jitterBufferSlots = 16u;
		cfg.voip.targetJitterDelayFrames = 2u;
		cfg.voip.maxPlcConsecutiveFrames = 8u;

		const uint32_t clients = static_cast<uint32_t>( std::clamp<int64_t>( clientCount_, 2, 24 ) );
		const uint32_t crowdCount = clients * 3u;
		cfg.aoiAndMeshing.maxEntities = std::max<uint32_t>( 96u, crowdCount + 8u );
		cfg.aoiAndMeshing.hashTableBuckets = 256u;
		cfg.aoiAndMeshing.cellSizeM = 32.0f;
		cfg.aoiAndMeshing.nearRadiusM = 30.0f;
		cfg.aoiAndMeshing.farRadiusM = 180.0f;
		cfg.aoiAndMeshing.maxReplicatedEntitiesPerClient = 64u;
		cfg.aoiAndMeshing.bandwidthBudgetBytesPerTick =
			static_cast<uint32_t>( std::clamp<int64_t>( bandwidthBudget_, 192, 2048 ) );
		cfg.aoiAndMeshing.bytesPerEntityUpdate = 48u;
		cfg.aoiAndMeshing.maxShards = 4u;
		cfg.aoiAndMeshing.handoffMarginM = 4.0f;
		cfg.aoiAndMeshing.handoffPrepareConfirmTicks = 2u;
		cfg.aoiAndMeshing.handoffCooldownTicks = 4u;

		cfg.lagCompensation.maxTrackedEntities = 16u;
		cfg.lagCompensation.rewindHistoryMs = 300.0;
		cfg.lagCompensation.maxRewindMs = 250.0;
		cfg.lagCompensation.rewindHistorySamples = 48u;
		cfg.lagCompensation.maxRewindCapsulesPerEntity = 4u;
		cfg.lagCompensation.defaultInterpDelayMs = 16.0;

		cfg.antiCheat.maxTrackedClients = std::max<uint32_t>( 32u, clients + 4u );
		cfg.antiCheat.maxHorizontalSpeedMps = 14.0f;
		cfg.antiCheat.maxVerticalSpeedMps = 22.0f;
		cfg.antiCheat.maxAccelerationMps2 = 85.0f;
		cfg.antiCheat.teleportDistanceToleranceM = 2.5f;
		cfg.antiCheat.maxViolationsBeforeKick = 3u;
		cfg.antiCheat.requireSha256Chain = true;

		(void)engine_.initialize( cfg );

		// Register two adjacent server-mesh shards split along X = 0.
		(void)engine_.registerMeshShard(
			MeshShardBounds{ kShardLeftId, Vec3f{ -120.0f, -120.0f, -20.0f }, Vec3f{ 0.0f, 120.0f, 80.0f }, true } );
		(void)engine_.registerMeshShard(
			MeshShardBounds{ kShardRightId, Vec3f{ 0.0f, -120.0f, -20.0f }, Vec3f{ 120.0f, 120.0f, 80.0f }, true } );

		tick_ = 0u;
		serverTimeMs_ = 0.0;
		voipTxSeq_ = 0u;
		voipFramesDecoded_ = 0u;
		voipPlcFrames_ = 0u;
		voipSnrSum_ = 0.0;
		voipCleanSnrSum_ = 0.0;
		voipCleanCount_ = 0u;
		voipPlcSnrSum_ = 0.0;
		voipPlcCount_ = 0u;
		voipRefRing_.assign( 32u, std::vector<float>( kFrameSamples, 0.0f ) );
		voipSnrCurve_.clear();
		voipPlcCurve_.clear();
		aoiStarvationCurve_.clear();
		aoiFairnessCurve_.clear();
		targetTrail_.clear();

		aoiEntityCount_ = crowdCount;
		aoiReplicateCounts_.assign( crowdCount, 0u );
		aoiLastSentTick_.assign( crowdCount, 0u );
		aoiByteBudget_ = cfg.aoiAndMeshing.bandwidthBudgetBytesPerTick;

		const Vec3f initTarget = targetPositionAtMs( 0.0 );
		const uint32_t initShard = ( initTarget.x < 0.0f ) ? kShardLeftId : kShardRightId;
		(void)engine_.registerMeshEntity( kHeroTargetEntityId, initShard, initTarget );
		shardAuthoritativeId_ = initShard;
		shardHandoffState_ = "LocalOwned";
		shardHandoffCount_ = 0u;
		shardOwnerConservationOk_ = true;

		// Populate AOI crowd entities around the origin.
		for ( uint32_t i = 0u; i < crowdCount; ++i ) {
			const float angle = float( i ) * ( 6.2831853f / float( crowdCount ) );
			const float rad = 10.0f + float( ( i * 17u ) % 70u );
			AoiEntityState es{};
			es.entityId = 2000u + i;
			es.ownerShardId = ( std::cos( angle ) < 0.0f ) ? kShardLeftId : kShardRightId;
			es.position = Vec3f{ rad * std::cos( angle ), rad * std::sin( angle ), 0.0f };
			es.velocity = Vec3f{ -std::sin( angle ) * 3.0f, std::cos( angle ) * 3.0f, 0.0f };
			es.boundingRadiusM = 0.6f;
			es.importanceWeight = 1.0f + 0.4f * float( i % 3u );
			es.lastUpdatedTick = 0u;
			(void)engine_.upsertAoiEntity( es );
		}
		// Register hero target in AOI as well so handoff updates it automatically.
		AoiEntityState heroAoi{};
		heroAoi.entityId = kHeroTargetEntityId;
		heroAoi.ownerShardId = initShard;
		heroAoi.position = initTarget;
		heroAoi.velocity = targetVelocityAtMs( 0.0 );
		heroAoi.importanceWeight = 2.0f;
		(void)engine_.upsertAoiEntity( heroAoi );

		// Register Anti-Cheat client starting at x = 0 with current speed velocity vector.
		acLastPos_ = Vec3f{ 0.0f, 4.0f, 0.0f };
		acLastVel_ = Vec3f{ float( std::clamp( entitySpeed_, 0.0, 24.0 ) ), 0.0f, 0.0f };
		acLastAcceptedTimeMs_ = 0.0;
		acSeq_ = 0u;
		antiCheatValid_ = true;
		antiCheatPrimaryViolation_ = "None";
		antiCheatViolationMask_ = 0u;
		antiCheatCumulativeViolations_ = 0u;
		antiCheatKickRecommended_ = false;
		(void)engine_.registerAntiCheatClient( kAntiCheatClientId, kSessionSalt, acLastPos_, 0.0, acLastVel_ );

		// Seed initial rewind snapshot at t = 0 ms, then warm up 25 ticks (500 ms history).
		const auto initBoxes = makeHumanoidHitboxes( initTarget );
		(void)engine_.recordLagCompSnapshot(
			LagCompSnapshot{ kHeroTargetEntityId, 0u, 0.0, initTarget, targetVelocityAtMs( 0.0 ),
							 static_cast<uint32_t>( initBoxes.size() ) },
			initBoxes );

		stepTicks( 25u );
		evaluateRewindShot( lastAimZone_ );
	}

	void stepTicks( uint32_t count ) {
		using namespace engine::network::services;
		const uint32_t clients = static_cast<uint32_t>( std::clamp<int64_t>( clientCount_, 2, 24 ) );
		std::vector<float> txPcm( kFrameSamples, 0.0f );
		std::vector<float> rxPcm( kFrameSamples, 0.0f );
		std::vector<AoiSelectedEntity> selectedBuf( 64u );

		for ( uint32_t step = 0u; step < count; ++step ) {
			++tick_;
			serverTimeMs_ = double( tick_ ) * kTickDtMs;

			// 1. Proximity VoIP encode -> deterministic loss schedule -> jitter push & pop -> SNR/PLC.
			const uint32_t seq = voipTxSeq_++;
			synthesizeVoicedFrame( seq, txPcm );
			voipRefRing_[seq % voipRefRing_.size()] = txPcm;

			VoipEncodedPacket pkt{};
			if ( engine_.encodeVoipFrame( 0u, 1u, static_cast<uint32_t>( serverTimeMs_ ), txPcm, pkt ) ) {
				voipWireBytes_ = pkt.totalWireBytes();
				voipCompressionRatio_ = double( pkt.compressionRatioVsPcm16() );
				voipBitrateKbps_ = ( double( pkt.totalWireBytes() ) * 8.0 ) / ( kTickDtMs );

				// Deterministic loss decision (first 3 frames always arrive so jitter buffer primes cleanly).
				const uint32_t hash = ( seq * 2654435761u ) ^ 0x9E3779B9u;
				const double u01 = double( hash & 0xFFFFu ) / 65536.0;
				const bool dropped = ( seq >= 3u ) && ( u01 < packetLoss_ );
				if ( !dropped ) {
					const double jitterMs = ( double( ( hash >> 16u ) & 15u ) - 7.5 ) * 0.6;
					(void)engine_.pushVoipJitterPacket( 0u, pkt, serverTimeMs_ + jitterMs );
				}
			}

			if ( seq >= 2u ) {
				VoipDecodeFrameInfo info{};
				if ( engine_.popVoipJitterFrame( 0u, rxPcm, info ) && !info.priming ) {
					const auto& ref = voipRefRing_[info.sequence % voipRefRing_.size()];
					const double snr = computeSnrDb( ref, rxPcm );
					++voipFramesDecoded_;
					voipSnrSum_ += snr;
					if ( info.plcSynthesized ) {
						++voipPlcFrames_;
						voipPlcSnrSum_ += snr;
						++voipPlcCount_;
					} else {
						voipCleanSnrSum_ += snr;
						++voipCleanCount_;
					}
					voipMeanSnrDb_ = voipSnrSum_ / double( voipFramesDecoded_ );
					voipCleanSnrDb_ =
						( voipCleanCount_ > 0u ) ? ( voipCleanSnrSum_ / double( voipCleanCount_ ) ) : voipMeanSnrDb_;
					voipPlcSnrDb_ =
						( voipPlcCount_ > 0u ) ? ( voipPlcSnrSum_ / double( voipPlcCount_ ) ) : voipCleanSnrDb_;
					voipSnrCurve_.push_back( { double( info.sequence ), snr } );
					voipPlcCurve_.push_back( { double( info.sequence ), info.plcSynthesized ? 20.0 : 0.0 } );
					if ( voipSnrCurve_.size() > 60u ) {
						voipSnrCurve_.erase( voipSnrCurve_.begin() );
						voipPlcCurve_.erase( voipPlcCurve_.begin() );
					}
				}
			}

			// 2. Move hero target across shard border & step 5-state server-meshing handoff.
			currentTargetPos_ = targetPositionAtMs( serverTimeMs_ );
			const Vec3f targetVel = targetVelocityAtMs( serverTimeMs_ );
			HandoffStepResult handoff{};
			if ( engine_.stepEntityAuthorityHandoff( kHeroTargetEntityId, currentTargetPos_, tick_, handoff ) ) {
				shardAuthoritativeId_ = handoff.authoritativeShardId;
				shardHandoffState_ = std::string( authorityHandoffStateName( handoff.currentState ) );
				shardHandoffCount_ = handoff.handoffCount;
				shardOwnerConservationOk_ =
					shardOwnerConservationOk_ && ( handoff.authoritativeOwnerCount == 1u );
			}
			targetTrail_.push_back( { double( currentTargetPos_.x ), double( currentTargetPos_.y ) } );
			if ( targetTrail_.size() > 48u ) {
				targetTrail_.erase( targetTrail_.begin() );
			}

			// 3. Advance AOI crowd positions & run starvation-free AOI queries across all clients.
			const float tSec = float( serverTimeMs_ * 0.001 );
			for ( uint32_t i = 0u; i < aoiEntityCount_; ++i ) {
				const float baseAng = float( i ) * ( 6.2831853f / float( aoiEntityCount_ ) );
				const float rad = 10.0f + float( ( i * 17u ) % 70u );
				const float ang = baseAng + tSec * ( 0.08f + 0.01f * float( i % 5u ) );
				AoiEntityState es{};
				es.entityId = 2000u + i;
				es.ownerShardId = ( std::cos( ang ) < 0.0f ) ? kShardLeftId : kShardRightId;
				es.position = Vec3f{ rad * std::cos( ang ), rad * std::sin( ang ), 0.0f };
				es.velocity = Vec3f{ -std::sin( ang ) * 3.5f, std::cos( ang ) * 3.5f, 0.0f };
				es.boundingRadiusM = 0.6f;
				es.importanceWeight = 1.0f + 0.4f * float( i % 3u );
				es.lastUpdatedTick = tick_;
				(void)engine_.upsertAoiEntity( es );
			}

			// Query client 1 (tracked in detail for fairness & starvation ceiling) plus peer clients.
			for ( uint32_t c = 1u; c <= clients; ++c ) {
				const float cAng = float( c - 1u ) * ( 6.2831853f / float( clients ) );
				AoiClientViewer viewer{};
				viewer.clientId = c;
				viewer.position = ( c == 1u ) ? Vec3f{ 0.0f, 0.0f, 0.0f }
											  : Vec3f{ 8.0f * std::cos( cAng ), 8.0f * std::sin( cAng ), 0.0f };
				viewer.forwardDir = Vec3f{ std::cos( cAng + tSec * 0.25f ), std::sin( cAng + tSec * 0.25f ), 0.0f };
				viewer.velocity = Vec3f{ 0.0f, 0.0f, 0.0f };
				viewer.maxQueryRadiusM = 150.0f;

				AoiQueryStats qStats{};
				if ( engine_.queryAoiForClient( viewer, tick_, selectedBuf, qStats ) && c == 1u ) {
					aoiSelectedPerTick_ = qStats.selectedCount;
					aoiDeferredPerTick_ = qStats.deferredCount;
					aoiBytesUsed_ = qStats.bytesUsed;
					aoiByteBudget_ = qStats.byteBudget;
					for ( uint32_t s = 0u; s < qStats.selectedCount; ++s ) {
						const uint32_t eid = selectedBuf[s].entityId;
						if ( eid >= 2000u && eid < 2000u + aoiEntityCount_ ) {
							const uint32_t idx = eid - 2000u;
							++aoiReplicateCounts_[idx];
							aoiLastSentTick_[idx] = tick_;
						}
					}
				}
			}

			// Compute Jain's Fairness Index and max starvation age across all crowd entities for client 1.
			double sumR = 0.0;
			double sumR2 = 0.0;
			uint32_t maxStale = 0u;
			for ( uint32_t i = 0u; i < aoiEntityCount_; ++i ) {
				const double r = double( aoiReplicateCounts_[i] );
				sumR += r;
				sumR2 += r * r;
				const uint32_t age = static_cast<uint32_t>( tick_ - aoiLastSentTick_[i] );
				maxStale = std::max( maxStale, age );
			}
			aoiJainsFairness_ =
				( sumR2 > 1e-12 && aoiEntityCount_ > 0u )
					? std::clamp( ( sumR * sumR ) / ( double( aoiEntityCount_ ) * sumR2 ), 0.0, 1.0 )
					: 1.0;
			aoiMaxStarvationTicks_ = maxStale;
			aoiStarvationCurve_.push_back( { double( tick_ ), double( maxStale ) } );
			aoiFairnessCurve_.push_back( { double( tick_ ), aoiJainsFairness_ * 10.0 } );
			if ( aoiStarvationCurve_.size() > 60u ) {
				aoiStarvationCurve_.erase( aoiStarvationCurve_.begin() );
				aoiFairnessCurve_.erase( aoiFairnessCurve_.begin() );
			}

			// 4. Record lag-compensation snapshot for the hero target at this 50 Hz tick.
			const auto boxes = makeHumanoidHitboxes( currentTargetPos_ );
			(void)engine_.recordLagCompSnapshot(
				LagCompSnapshot{ kHeroTargetEntityId, static_cast<uint32_t>( tick_ ), serverTimeMs_,
								 currentTargetPos_, targetVel, static_cast<uint32_t>( boxes.size() ) },
				boxes );

			// 5. Audit client frame via deterministic SHA-256 chain & kinematic plausibility checks.
			if ( serverTimeMs_ - acLastAcceptedTimeMs_ > 200.0 ) {
				(void)engine_.resyncAntiCheatClientBaseline(
					kAntiCheatClientId, acSeq_, serverTimeMs_ - kTickDtMs, acLastPos_, acLastVel_, nullptr, false );
				acLastAcceptedTimeMs_ = serverTimeMs_ - kTickDtMs;
			}
			Sha256Digest prevDigest{};
			(void)engine_.getAntiCheatLastDigest( kAntiCheatClientId, prevDigest );

			const float dtSec = float( kTickDtMs * 0.001 );
			const float cmdSpeed = static_cast<float>( std::clamp( entitySpeed_, 0.0, 24.0 ) );
			const Vec3f nextVel{ cmdSpeed, 0.0f, 0.0f };
			const Vec3f nextPos{ acLastPos_.x + nextVel.x * dtSec, acLastPos_.y, acLastPos_.z };

			AntiCheatClientFrame frame{};
			frame.clientId = kAntiCheatClientId;
			frame.sequence = ++acSeq_;
			frame.clientTimeMs = serverTimeMs_;
			frame.positionM = nextPos;
			frame.velocityMps = nextVel;
			frame.inputBits = 0x1u;
			frame.moveScale = 1.0f;
			frame.claimedChainDigest = computeAntiCheatChainDigest( prevDigest, frame, kSessionSalt );
			if ( tamperDigest_ ) {
				frame.claimedChainDigest.bytes[0] ^= 0xFFu;
			}

			AntiCheatAuditResult audit{};
			if ( engine_.auditAntiCheatFrame( frame, audit ) ) {
				antiCheatValid_ = audit.valid;
				antiCheatPrimaryViolation_ = std::string( antiCheatViolationName( audit.primaryViolation ) );
				antiCheatViolationMask_ = audit.violationMask;
				antiCheatCumulativeViolations_ = audit.cumulativeViolations;
				antiCheatKickRecommended_ = audit.kickRecommended;
				antiCheatMeasuredSpeedMps_ = double( audit.measuredHorizontalSpeedMps );
				antiCheatMeasuredAccelMps2_ = double( audit.measuredAccelerationMps2 );
				antiCheatChainDigestHex_ = digestPrefixHex( audit.expectedChainDigest );
				if ( audit.valid ) {
					acLastPos_ = nextPos;
					acLastVel_ = nextVel;
					acLastAcceptedTimeMs_ = serverTimeMs_;
				}
			}
		}

		// Evaluate spatialized VoIP acoustic routing at the latest positions.
		VoipAcousticQuery aq{};
		aq.talkerPositionM = currentTargetPos_;
		aq.talkerForwardDir = Vec3f{ 0.0f, -1.0f, 0.0f };
		aq.listenerPositionM = shooterPos_;
		aq.listenerForwardDir = Vec3f{ 0.0f, 1.0f, 0.0f };
		aq.listenerRightDir = Vec3f{ 1.0f, 0.0f, 0.0f };
		aq.wallOcclusion01 = static_cast<float>( std::clamp( wallOcclusion_, 0.0, 1.0 ) );
		aq.wallThicknessM = static_cast<float>( wallOcclusion_ * 0.45 );
		aq.edgeDiffractionRatio01 = 0.25f;
		aq.roomRt60Sec = 0.55f;
		aq.stormIntensity01 = 0.15f;
		aq.windSpeedMps = 6.0f;
		VoipAcousticRoutingParams ap{};
		if ( engine_.computeVoipAcousticRouting( aq, ap ) ) {
			voipAcousticDirectGain_ = double( ap.directGain );
			voipAcousticLpfHz_ = double( ap.lowPassCutoffHz );
			voipIntelligibility01_ = double( ap.effectiveIntelligibility01 );
		}
	}

	void evaluateRewindShot( const std::string& aimZone ) {
		using namespace engine::network::services;
		const double interpMs = engine_.config().lagCompensation.defaultInterpDelayMs;
		const double rttMs = std::clamp( rewindLatencyMs_, 0.0, 300.0 );
		const double aimZ = ( aimZone == "torso" ) ? 1.16 : 1.62;

		const auto aimPointForRtt = [&]( double queryRttMs ) noexcept -> Vec3f {
			const double perceivedTimeMs = std::max( 0.0, serverTimeMs_ - ( queryRttMs * 0.5 + interpMs ) );
			const Vec3f p = targetPositionAtMs( perceivedTimeMs );
			return Vec3f{ p.x, p.y, p.z + float( aimZ ) };
		};

		const Vec3f rayOrigin{ shooterPos_.x, shooterPos_.y, float( aimZ ) };
		const Vec3f aimPt = aimPointForRtt( rttMs );
		const Vec3f rayDir = aimPt - rayOrigin;
		lastRayEnd_ = aimPt;

		LagCompRayQuery qOn{};
		qOn.shooterEntityId = kShooterEntityId;
		qOn.targetEntityId = kHeroTargetEntityId;
		qOn.shotServerTimeMs = serverTimeMs_;
		qOn.clientRttMs = rttMs;
		qOn.interpDelayMs = interpMs;
		qOn.rayOriginM = rayOrigin;
		qOn.rayDir = rayDir;
		qOn.maxRayDistanceM = 80.0f;
		qOn.enableLagCompensation = true;

		LagCompHitResult resOn{};
		if ( engine_.verifyLagCompRayHit( qOn, resOn ) ) {
			rewindHit_ = resOn.hit;
			rewindHitZone_ = std::string( hitboxZoneName( resOn.hitZone ) );
			rewindDamageMultiplier_ = double( resOn.damageMultiplier );
			rewindRequestedMs_ = resOn.requestedRewindMs;
			rewindAppliedMs_ = resOn.appliedRewindMs;
			rewindClamped_ = resOn.rewindClamped;
			rewindUsedInterpolation_ = resOn.usedInterpolation;
			rewoundTargetPos_ = resOn.rewoundRootPosM;
			const Vec3f errVec = resOn.rewoundRootPosM - Vec3f{ aimPt.x, aimPt.y, 0.0f };
			rewindHitErrorCm_ = double( engine::network::frontier::rsLength3( errVec ) ) * 100.0;
		}

		LagCompRayQuery qOff = qOn;
		qOff.enableLagCompensation = false;
		LagCompHitResult resOff{};
		if ( engine_.verifyLagCompRayHit( qOff, resOff ) ) {
			noRewindHit_ = resOff.hit;
		}

		// Sweep RTT 0..300 ms across the live rewind ring buffer to chart accuracy & clamp behavior.
		rewindErrorCurve_.clear();
		rewindHitCurve_.clear();
		noRewindHitCurve_.clear();
		for ( int i = 0; i <= 15; ++i ) {
			const double sampleRtt = double( i ) * 20.0;
			const Vec3f sampleAim = aimPointForRtt( sampleRtt );
			LagCompRayQuery sq = qOn;
			sq.clientRttMs = sampleRtt;
			sq.rayDir = sampleAim - rayOrigin;
			sq.enableLagCompensation = true;
			LagCompHitResult srOn{};
			(void)engine_.verifyLagCompRayHit( sq, srOn );

			sq.enableLagCompensation = false;
			LagCompHitResult srOff{};
			(void)engine_.verifyLagCompRayHit( sq, srOff );

			const Vec3f diff = srOn.rewoundRootPosM - Vec3f{ sampleAim.x, sampleAim.y, 0.0f };
			const double errCm = double( engine::network::frontier::rsLength3( diff ) ) * 100.0;
			rewindErrorCurve_.push_back( { sampleRtt, errCm } );
			rewindHitCurve_.push_back( { sampleRtt, srOn.hit ? 10.0 : 0.0 } );
			noRewindHitCurve_.push_back( { sampleRtt, srOff.hit ? 10.0 : 0.0 } );
		}
	}

	engine::network::services::MultiplayerLiveOpsEngine engine_;

	// Settings
	std::string voipCodec_ = "adpcm_4bit";
	double packetLoss_ = 0.15;
	int64_t clientCount_ = 10;
	int64_t bandwidthBudget_ = 480;
	double entitySpeed_ = 8.0;
	double rewindLatencyMs_ = 120.0;
	double wallOcclusion_ = 0.35;
	bool tamperDigest_ = false;
	std::string lastAimZone_ = "head";

	// Live simulation state
	uint64_t tick_ = 0u;
	double serverTimeMs_ = 0.0;
	uint32_t voipTxSeq_ = 0u;
	std::vector<std::vector<float>> voipRefRing_;
	std::vector<uint32_t> aoiReplicateCounts_;
	std::vector<uint64_t> aoiLastSentTick_;

	engine::network::services::Vec3f shooterPos_{ 0.0f, 0.0f, 0.0f };
	engine::network::services::Vec3f currentTargetPos_{ 0.0f, 16.0f, 0.0f };
	engine::network::services::Vec3f rewoundTargetPos_{ 0.0f, 16.0f, 0.0f };
	engine::network::services::Vec3f lastRayEnd_{ 0.0f, 16.0f, 1.62f };

	engine::network::services::Vec3f acLastPos_{ 0.0f, 4.0f, 0.0f };
	engine::network::services::Vec3f acLastVel_{ 8.0f, 0.0f, 0.0f };
	double acLastAcceptedTimeMs_ = 0.0;
	uint32_t acSeq_ = 0u;

	// Telemetry
	size_t voipWireBytes_ = 0u;
	double voipCompressionRatio_ = 0.0;
	double voipBitrateKbps_ = 0.0;
	uint64_t voipFramesDecoded_ = 0u;
	uint64_t voipPlcFrames_ = 0u;
	double voipSnrSum_ = 0.0;
	double voipCleanSnrSum_ = 0.0;
	uint64_t voipCleanCount_ = 0u;
	double voipPlcSnrSum_ = 0.0;
	uint64_t voipPlcCount_ = 0u;
	double voipCleanSnrDb_ = 0.0;
	double voipPlcSnrDb_ = 0.0;
	double voipMeanSnrDb_ = 0.0;
	double voipAcousticDirectGain_ = 0.0;
	double voipAcousticLpfHz_ = 0.0;
	double voipIntelligibility01_ = 0.0;

	uint32_t aoiEntityCount_ = 0u;
	uint32_t aoiSelectedPerTick_ = 0u;
	uint32_t aoiDeferredPerTick_ = 0u;
	uint32_t aoiBytesUsed_ = 0u;
	uint32_t aoiByteBudget_ = 0u;
	double aoiJainsFairness_ = 1.0;
	uint32_t aoiMaxStarvationTicks_ = 0u;

	uint32_t shardAuthoritativeId_ = 1u;
	std::string shardHandoffState_ = "LocalOwned";
	uint32_t shardHandoffCount_ = 0u;
	bool shardOwnerConservationOk_ = true;

	bool rewindHit_ = false;
	bool noRewindHit_ = false;
	std::string rewindHitZone_ = "None";
	double rewindDamageMultiplier_ = 0.0;
	double rewindRequestedMs_ = 0.0;
	double rewindAppliedMs_ = 0.0;
	bool rewindClamped_ = false;
	bool rewindUsedInterpolation_ = false;
	double rewindHitErrorCm_ = 0.0;

	bool antiCheatValid_ = true;
	std::string antiCheatPrimaryViolation_ = "None";
	uint32_t antiCheatViolationMask_ = 0u;
	uint32_t antiCheatCumulativeViolations_ = 0u;
	bool antiCheatKickRecommended_ = false;
	double antiCheatMeasuredSpeedMps_ = 0.0;
	double antiCheatMeasuredAccelMps2_ = 0.0;
	std::string antiCheatChainDigestHex_{};

	// Charts & Figure traces
	std::vector<Point> voipSnrCurve_;
	std::vector<Point> voipPlcCurve_;
	std::vector<Point> aoiStarvationCurve_;
	std::vector<Point> aoiFairnessCurve_;
	std::vector<Point> rewindErrorCurve_;
	std::vector<Point> rewindHitCurve_;
	std::vector<Point> noRewindHitCurve_;
	std::vector<Point> targetTrail_;
};

} // namespace orra::bench
