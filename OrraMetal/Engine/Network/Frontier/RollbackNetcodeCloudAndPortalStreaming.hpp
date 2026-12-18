#pragma once
#ifndef ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_HPP
#define ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_HPP

// OrraMetal Breadth Tier 4 Lane 1 (Pure C++20, Zero Objective-C, Zero Game/ Includes):
//   1. Deterministic GGPO Rollback Netcode Engine + Redundant Input Bundling +
//      FNV-1a/SHA-256 Desync Detection + Seeded Jitter/Packet-Loss Loopback Harness
//   2. MMO Multi-Tier Spatial Hash AOI + Strict Byte-Budget Priority Packing +
//      Entity Snapshot Interpolation + Server-Side Lag-Compensated Rewind Hitbox History
//   3. Mathematically Convergent CRDT Cloud Save Sync (LWW-Element-Register, PN-Counter,
//      Add-Wins OR-Set) + HMAC-SHA256 / SHA-256 UGC Mod-Pack Dependency & Conflict Verifier
//   4. Predictive Velocity-Cone & Portal-Destination CDN Prefetch Planner +
//      HTTP Byte-Range Cache Validation + Atomic Zero-Hitch Double-Buffered Portal Swap

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::network::frontier {

template <class T> using RollbackStreamResult = engine::fx::Result<T, RollbackStreamingError>;

template <class T> [[nodiscard]] inline RollbackStreamResult<T> rsOk( T value ) {
	return RollbackStreamResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline RollbackStreamResult<T> rsErr( RollbackStreamingError err ) {
	return RollbackStreamResult<T>::failure( err );
}

[[nodiscard]] inline RollbackStreamResult<engine::fx::Unit> rsOkUnit() noexcept {
	return RollbackStreamResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

[[nodiscard]] inline RollbackStreamResult<engine::fx::Unit> rsErrUnit( RollbackStreamingError err ) noexcept {
	return RollbackStreamResult<engine::fx::Unit>::failure( err );
}

// Strict mirrored config schema for:
//   OrraMetal/Engine/Config/Network/Frontier/rollback_netcode_cloud_and_portal_streaming_config.json
struct RollbackNetcodeCloudAndPortalStreamingConfig {
	bool enabled = true;

	struct RollbackConfig {
		uint32_t maxPlayers = 4u;
		uint32_t maxRollbackFrames = 16u;
		uint32_t stateRingCapacity = 64u;
		uint32_t inputDelayFrames = 2u;
		uint32_t maxFrameAdvantage = 4u;
		uint32_t checksumHistoryFrames = 64u;
		uint32_t checksumIntervalFrames = 1u;
		double tickRateHz = 60.0;
		bool enableSha256Checksum = true;
	} rollback{};

	struct MmoAoiConfig {
		uint32_t maxEntities = 2048u;
		uint32_t hashTableBuckets = 4096u;
		float cellSizeM = 32.0f;
		float nearRadiusM = 45.0f;
		float midRadiusM = 120.0f;
		float farRadiusM = 260.0f;
		uint32_t nearIntervalTicks = 1u;
		uint32_t midIntervalTicks = 3u;
		uint32_t farIntervalTicks = 8u;
		uint32_t bytesPerEntityNear = 48u;
		uint32_t bytesPerEntityMid = 32u;
		uint32_t bytesPerEntityFar = 16u;
		uint32_t bandwidthBudgetBytesPerTick = 2048u;
		float viewConeCosHalfAngle = 0.5f;
		float viewConePriorityBoost = 2.5f;
		float starvationAgeWeight = 0.75f;
		uint32_t interpolationBufferSnapshots = 16u;
		double interpolationDelayMs = 60.0;
		uint32_t rewindHistorySamples = 64u;
		double maxRewindMs = 250.0;
	} mmoAoi{};

	struct CrdtUgcConfig {
		uint32_t maxReplicas = 16u;
		uint32_t maxCrdtKeys = 512u;
		uint32_t maxOrSetTagsPerElement = 32u;
		uint32_t maxUgcMods = 256u;
		uint32_t maxDependenciesPerMod = 32u;
		uint32_t maxConflictsPerMod = 32u;
		bool requireManifestSignature = true;
		bool enforceStrictSemver = true;
	} crdtUgc{};

	struct PortalStreamingConfig {
		uint32_t maxChunks = 1024u;
		uint32_t maxPortals = 64u;
		uint32_t maxPrefetchQueue = 128u;
		uint32_t httpChunkRangeBytes = 65536u;
		float velocityLookaheadSec = 3.0f;
		float velocityConeCosHalfAngle = 0.7f;
		float velocityConeRadiusM = 96.0f;
		float portalPreloadDistanceM = 80.0f;
		float portalPriorityBoost = 10.0f;
		uint32_t maxConcurrentFetches = 8u;
		uint32_t maxChunkRetries = 3u;
		uint64_t cacheBudgetBytes = 67108864ull;
	} portalStreaming{};

	[[nodiscard]] static engine::core::ConfigResult<RollbackNetcodeCloudAndPortalStreamingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RollbackNetcodeCloudAndPortalStreamingConfig c{};
		c.enabled = r.requireBool( "enabled" );

		r.requireObject( "rollback", [&]( engine::core::ConfigReader& rb ) {
			c.rollback.maxPlayers = rb.requireUint( "max_players", 1u, 64u );
			c.rollback.maxRollbackFrames = rb.requireUint( "max_rollback_frames", 1u, 512u );
			c.rollback.stateRingCapacity = rb.requireUint( "state_ring_capacity", 4u, 4096u );
			c.rollback.inputDelayFrames = rb.requireUint( "input_delay_frames", 0u, 32u );
			c.rollback.maxFrameAdvantage = rb.requireUint( "max_frame_advantage", 1u, 64u );
			c.rollback.checksumHistoryFrames = rb.requireUint( "checksum_history_frames", 4u, 4096u );
			c.rollback.checksumIntervalFrames = rb.requireUint( "checksum_interval_frames", 1u, 64u );
			c.rollback.tickRateHz = rb.requireDouble( "tick_rate_hz", 1.0, 1000.0 );
			c.rollback.enableSha256Checksum = rb.requireBool( "enable_sha256_checksum" );
			if ( rb.ok() && c.rollback.stateRingCapacity <
								c.rollback.maxRollbackFrames + c.rollback.inputDelayFrames + 2u ) {
				rb.fail( engine::core::ConfigErrorCode::RangeViolation, "state_ring_capacity",
						 "state_ring_capacity must be >= max_rollback_frames + input_delay_frames + 2" );
			}
			if ( rb.ok() && c.rollback.checksumHistoryFrames < c.rollback.maxRollbackFrames + 2u ) {
				rb.fail( engine::core::ConfigErrorCode::RangeViolation, "checksum_history_frames",
						 "checksum_history_frames must be >= max_rollback_frames + 2" );
			}
		} );

		r.requireObject( "mmo_aoi", [&]( engine::core::ConfigReader& aoi ) {
			c.mmoAoi.maxEntities = aoi.requireUintAtLeast( "max_entities", 1u );
			c.mmoAoi.hashTableBuckets = aoi.requirePowerOfTwoUint( "hash_table_buckets", 16u, 1u << 24u );
			c.mmoAoi.cellSizeM = aoi.requireFloatAtLeast( "cell_size_m", 0.5f );
			c.mmoAoi.nearRadiusM = aoi.requireFloatAtLeast( "near_radius_m", 0.5f );
			c.mmoAoi.midRadiusM = aoi.requireFloatAtLeast( "mid_radius_m", 1.0f );
			c.mmoAoi.farRadiusM = aoi.requireFloatAtLeast( "far_radius_m", 1.5f );
			c.mmoAoi.nearIntervalTicks = aoi.requireUintAtLeast( "near_interval_ticks", 1u );
			c.mmoAoi.midIntervalTicks = aoi.requireUintAtLeast( "mid_interval_ticks", 1u );
			c.mmoAoi.farIntervalTicks = aoi.requireUintAtLeast( "far_interval_ticks", 1u );
			c.mmoAoi.bytesPerEntityNear = aoi.requireUint( "bytes_per_entity_near", 4u, 65535u );
			c.mmoAoi.bytesPerEntityMid = aoi.requireUint( "bytes_per_entity_mid", 4u, 65535u );
			c.mmoAoi.bytesPerEntityFar = aoi.requireUint( "bytes_per_entity_far", 4u, 65535u );
			c.mmoAoi.bandwidthBudgetBytesPerTick =
				aoi.requireUintAtLeast( "bandwidth_budget_bytes_per_tick", 16u );
			c.mmoAoi.viewConeCosHalfAngle = aoi.requireFloat( "view_cone_cos_half_angle", -1.0f, 1.0f );
			c.mmoAoi.viewConePriorityBoost = aoi.requireFloatAtLeast( "view_cone_priority_boost", 1.0f );
			c.mmoAoi.starvationAgeWeight = aoi.requireFloatAtLeast( "starvation_age_weight", 0.0f );
			c.mmoAoi.interpolationBufferSnapshots =
				aoi.requireUint( "interpolation_buffer_snapshots", 2u, 512u );
			c.mmoAoi.interpolationDelayMs = aoi.requireDouble( "interpolation_delay_ms", 0.0, 2000.0 );
			c.mmoAoi.rewindHistorySamples = aoi.requireUint( "rewind_history_samples", 2u, 1024u );
			c.mmoAoi.maxRewindMs = aoi.requireDouble( "max_rewind_ms", 0.0, 2000.0 );

			if ( aoi.ok() && !( c.mmoAoi.nearRadiusM < c.mmoAoi.midRadiusM &&
								c.mmoAoi.midRadiusM < c.mmoAoi.farRadiusM ) ) {
				aoi.fail( engine::core::ConfigErrorCode::RangeViolation, "mid_radius_m",
						  "radii must satisfy near_radius_m < mid_radius_m < far_radius_m" );
			}
			if ( aoi.ok() && !( c.mmoAoi.nearIntervalTicks <= c.mmoAoi.midIntervalTicks &&
								c.mmoAoi.midIntervalTicks <= c.mmoAoi.farIntervalTicks ) ) {
				aoi.fail( engine::core::ConfigErrorCode::RangeViolation, "mid_interval_ticks",
						  "intervals must satisfy near <= mid <= far" );
			}
			if ( aoi.ok() && !( c.mmoAoi.bytesPerEntityNear >= c.mmoAoi.bytesPerEntityMid &&
								c.mmoAoi.bytesPerEntityMid >= c.mmoAoi.bytesPerEntityFar ) ) {
				aoi.fail( engine::core::ConfigErrorCode::RangeViolation, "bytes_per_entity_mid",
						  "serialized entity bytes must satisfy near >= mid >= far" );
			}
			if ( aoi.ok() && c.mmoAoi.bandwidthBudgetBytesPerTick < c.mmoAoi.bytesPerEntityFar ) {
				aoi.fail( engine::core::ConfigErrorCode::RangeViolation, "bandwidth_budget_bytes_per_tick",
						  "bandwidth_budget_bytes_per_tick must be >= bytes_per_entity_far" );
			}
		} );

		r.requireObject( "crdt_ugc", [&]( engine::core::ConfigReader& cu ) {
			c.crdtUgc.maxReplicas = cu.requireUint( "max_replicas", 1u, 1024u );
			c.crdtUgc.maxCrdtKeys = cu.requireUintAtLeast( "max_crdt_keys", 1u );
			c.crdtUgc.maxOrSetTagsPerElement = cu.requireUintAtLeast( "max_or_set_tags_per_element", 1u );
			c.crdtUgc.maxUgcMods = cu.requireUintAtLeast( "max_ugc_mods", 1u );
			c.crdtUgc.maxDependenciesPerMod = cu.requireUintAtLeast( "max_dependencies_per_mod", 1u );
			c.crdtUgc.maxConflictsPerMod = cu.requireUintAtLeast( "max_conflicts_per_mod", 1u );
			c.crdtUgc.requireManifestSignature = cu.requireBool( "require_manifest_signature" );
			c.crdtUgc.enforceStrictSemver = cu.requireBool( "enforce_strict_semver" );
		} );

		r.requireObject( "portal_streaming", [&]( engine::core::ConfigReader& ps ) {
			c.portalStreaming.maxChunks = ps.requireUintAtLeast( "max_chunks", 1u );
			c.portalStreaming.maxPortals = ps.requireUintAtLeast( "max_portals", 1u );
			c.portalStreaming.maxPrefetchQueue = ps.requireUintAtLeast( "max_prefetch_queue", 1u );
			c.portalStreaming.httpChunkRangeBytes = ps.requireUintAtLeast( "http_chunk_range_bytes", 256u );
			c.portalStreaming.velocityLookaheadSec = ps.requireFloatAtLeast( "velocity_lookahead_sec", 0.0f );
			c.portalStreaming.velocityConeCosHalfAngle =
				ps.requireFloat( "velocity_cone_cos_half_angle", -1.0f, 1.0f );
			c.portalStreaming.velocityConeRadiusM = ps.requireFloatAtLeast( "velocity_cone_radius_m", 1.0f );
			c.portalStreaming.portalPreloadDistanceM =
				ps.requireFloatAtLeast( "portal_preload_distance_m", 1.0f );
			c.portalStreaming.portalPriorityBoost = ps.requireFloatAtLeast( "portal_priority_boost", 1.0f );
			c.portalStreaming.maxConcurrentFetches = ps.requireUintAtLeast( "max_concurrent_fetches", 1u );
			c.portalStreaming.maxChunkRetries = ps.requireUint( "max_chunk_retries", 0u, 32u );
			c.portalStreaming.cacheBudgetBytes =
				static_cast<uint64_t>( ps.requireInt64AtLeast( "cache_budget_bytes", 1024 ) );
			if ( ps.ok() && c.portalStreaming.cacheBudgetBytes <
								static_cast<uint64_t>( c.portalStreaming.httpChunkRangeBytes ) ) {
				ps.fail( engine::core::ConfigErrorCode::RangeViolation, "cache_budget_bytes",
						 "cache_budget_bytes must be >= http_chunk_range_bytes" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<RollbackNetcodeCloudAndPortalStreamingConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<RollbackNetcodeCloudAndPortalStreamingConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RollbackNetcodeCloudAndPortalStreamingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RollbackNetcodeCloudAndPortalStreamingConfig>(
			"Network/Frontier/RollbackNetcodeCloudAndPortalStreaming" );
	}
};

// 1. Deterministic GGPO Rollback Netcode Engine & Simulated Jitter/Loss Loopback Harness

template <class InputT, size_t MaxBundle = 32u> struct GgpoInputPacket {
	static_assert( std::is_trivially_copyable_v<InputT>, "InputT must be trivially copyable" );
	static_assert( MaxBundle >= 1u, "MaxBundle must be >= 1" );

	uint32_t senderPlayer = 0u;
	int32_t senderCurrentFrame = 0;
	int32_t ackRemoteFrame = kInvalidRollbackFrame;
	int32_t firstInputFrame = kInvalidRollbackFrame;
	uint16_t inputCount = 0u;
	uint16_t reserved = 0u;
	std::array<InputT, MaxBundle> inputs{};
	FrameChecksumRecord latestConfirmedChecksum{};
};

struct LoopbackChannelStats {
	uint64_t sentPackets = 0ull;
	uint64_t droppedPackets = 0ull;
	uint64_t deliveredPackets = 0ull;
	uint64_t reorderedPackets = 0ull;
	uint32_t peakInFlight = 0u;
};

template <class PayloadT> class DeterministicPacketChannel {
	static_assert( std::is_trivially_copyable_v<PayloadT>, "PayloadT must be trivially copyable" );

	struct Slot {
		bool active = false;
		uint64_t sendOrder = 0ull;
		double deliverAtMs = 0.0;
		PayloadT payload{};
	};

	std::vector<Slot> slots_{};
	uint64_t rngState_ = 0x9e3779b97f4a7c15ull;
	double packetLossRate01_ = 0.0;
	double baseLatencyMs_ = 0.0;
	double jitterMs_ = 0.0;
	uint64_t nextSendOrder_ = 0ull;
	uint64_t lastDeliveredOrder_ = 0ull;
	uint32_t activeCount_ = 0u;
	LoopbackChannelStats stats_{};

	[[nodiscard]] uint64_t nextRandU64() noexcept {
		uint64_t z = ( rngState_ += 0x9e3779b97f4a7c15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
		return z ^ ( z >> 31u );
	}

	[[nodiscard]] double nextUnitDouble() noexcept {
		return static_cast<double>( nextRandU64() >> 11u ) * ( 1.0 / 9007199254740992.0 );
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> initialize( uint32_t maxInFlight, uint64_t seed,
																	 double packetLossRate01,
																	 double baseLatencyMs, double jitterMs ) {
		if ( maxInFlight == 0u || !rsIsFinite( packetLossRate01 ) || !rsIsFinite( baseLatencyMs ) ||
			 !rsIsFinite( jitterMs ) || packetLossRate01 < 0.0 || packetLossRate01 > 1.0 ||
			 baseLatencyMs < 0.0 || jitterMs < 0.0 ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		slots_.assign( maxInFlight, Slot{} );
		rngState_ = ( seed == 0ull ) ? 0x9e3779b97f4a7c15ull : seed;
		packetLossRate01_ = packetLossRate01;
		baseLatencyMs_ = baseLatencyMs;
		jitterMs_ = jitterMs;
		nextSendOrder_ = 1ull;
		lastDeliveredOrder_ = 0ull;
		activeCount_ = 0u;
		stats_ = LoopbackChannelStats{};
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<bool> send( double nowMs, const PayloadT& payload ) noexcept {
		if ( slots_.empty() ) {
			return rsErr<bool>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( nowMs ) || nowMs < 0.0 ) {
			return rsErr<bool>( RollbackStreamingError::NonFiniteInput );
		}
		++stats_.sentPackets;
		const double lossRoll = nextUnitDouble();
		if ( lossRoll < packetLossRate01_ ) {
			++stats_.droppedPackets;
			return rsOk<bool>( false );
		}
		for ( Slot& slot : slots_ ) {
			if ( !slot.active ) {
				const double delay = baseLatencyMs_ + nextUnitDouble() * jitterMs_;
				slot.active = true;
				slot.sendOrder = nextSendOrder_++;
				slot.deliverAtMs = nowMs + delay;
				slot.payload = payload;
				++activeCount_;
				stats_.peakInFlight = std::max( stats_.peakInFlight, activeCount_ );
				return rsOk<bool>( true );
			}
		}
		return rsErr<bool>( RollbackStreamingError::CapacityExceeded );
	}

	[[nodiscard]] bool pollReady( double nowMs, PayloadT& outPayload ) noexcept {
		if ( !rsIsFinite( nowMs ) || activeCount_ == 0u ) {
			return false;
		}
		size_t bestIdx = slots_.size();
		double bestTime = std::numeric_limits<double>::infinity();
		for ( size_t i = 0; i < slots_.size(); ++i ) {
			if ( slots_[i].active && slots_[i].deliverAtMs <= nowMs ) {
				if ( slots_[i].deliverAtMs < bestTime ) {
					bestTime = slots_[i].deliverAtMs;
					bestIdx = i;
				}
			}
		}
		if ( bestIdx == slots_.size() ) {
			return false;
		}
		Slot& chosen = slots_[bestIdx];
		outPayload = chosen.payload;
		if ( chosen.sendOrder < lastDeliveredOrder_ ) {
			++stats_.reorderedPackets;
		} else {
			lastDeliveredOrder_ = chosen.sendOrder;
		}
		chosen.active = false;
		--activeCount_;
		++stats_.deliveredPackets;
		return true;
	}

	[[nodiscard]] uint32_t inFlightCount() const noexcept { return activeCount_; }
	[[nodiscard]] const LoopbackChannelStats& stats() const noexcept { return stats_; }
};

template <class T>
concept HasDeterministicHash64 = requires( const T& state ) {
	{ state.deterministicHash64() } -> std::convertible_to<uint64_t>;
};

template <class T>
concept HasDeterministicSha256 = requires( const T& state ) {
	{ state.deterministicSha256() } -> std::same_as<Sha256Digest>;
};

// Customizable deterministic state hashing traits for GGPO rollback desync detection.
//   - If StateT provides `uint64_t deterministicHash64() const noexcept` (and optionally
//     `Sha256Digest deterministicSha256() const noexcept`), those canonical hashes are used directly.
//   - Else if `std::has_unique_object_representations_v<StateT>` is true (zero padding bytes),
//     hashes the exact raw object representation bytes via FNV-1a / SHA-256.
//   - Else (structs containing alignment padding or IEEE-754 floats): copies via `std::memcpy`
//     into a zero-initialized byte buffer (preventing dead-store elimination of `memset`) and
//     recommends specializing `StateHashTraits<StateT>` or adding `deterministicHash64()` to
//     guarantee zero padding-byte desyncs across compilers and ABIs.
template <class StateT>
struct StateHashTraits {
	[[nodiscard]] static uint64_t hash64( const StateT& state ) noexcept {
		if constexpr ( HasDeterministicHash64<StateT> ) {
			return static_cast<uint64_t>( state.deterministicHash64() );
		} else if constexpr ( std::has_unique_object_representations_v<StateT> ) {
			return crypto_rs::fnv1a64Pod( state );
		} else {
			std::array<uint8_t, sizeof( StateT )> canonicalBytes{};
			std::memcpy( canonicalBytes.data(), &state, sizeof( StateT ) );
			return crypto_rs::fnv1a64( canonicalBytes );
		}
	}

	[[nodiscard]] static Sha256Digest sha256( const StateT& state ) noexcept {
		if constexpr ( HasDeterministicSha256<StateT> ) {
			return state.deterministicSha256();
		} else if constexpr ( HasDeterministicHash64<StateT> ) {
			const uint64_t h = static_cast<uint64_t>( state.deterministicHash64() );
			std::array<uint8_t, 8u> leBytes{};
			for ( size_t i = 0u; i < 8u; ++i ) {
				leBytes[i] = static_cast<uint8_t>( ( h >> ( i * 8u ) ) & 0xFFull );
			}
			return crypto_rs::sha256( leBytes );
		} else if constexpr ( std::has_unique_object_representations_v<StateT> ) {
			return crypto_rs::sha256Pod( state );
		} else {
			std::array<uint8_t, sizeof( StateT )> canonicalBytes{};
			std::memcpy( canonicalBytes.data(), &state, sizeof( StateT ) );
			return crypto_rs::sha256( canonicalBytes );
		}
	}
};

template <class StateT, class InputT> class GgpoRollbackEngine {
	static_assert( std::is_trivially_copyable_v<StateT>, "StateT must be trivially copyable" );
	static_assert( std::is_trivially_copyable_v<InputT>, "InputT must be trivially copyable" );

public:
	using InputPredictorFn = InputT ( * )( uint32_t playerIdx, int32_t targetFrame, const InputT& lastConfirmed,
										   void* userData ) noexcept;

private:
	struct StateSlot {
		int32_t frame = kInvalidRollbackFrame;
		bool valid = false;
		StateT state{};
	};

	struct InputSlot {
		int32_t frame = kInvalidRollbackFrame;
		RollbackInputStatus status = RollbackInputStatus::Unreceived;
		InputT input{};
	};

	RollbackNetcodeCloudAndPortalStreamingConfig::RollbackConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint32_t localPlayer_ = 0u;
	uint32_t playerCount_ = 0u;
	int32_t currentFrame_ = 0;
	int32_t confirmedFrame_ = kInvalidRollbackFrame;
	int32_t earliestMispredictedFrame_ = std::numeric_limits<int32_t>::max();
	StateT workingState_{};

	std::vector<StateSlot> stateRing_{};
	std::vector<InputSlot> inputRing_{};
	std::vector<FrameChecksumRecord> checksumRing_{};
	std::vector<FrameChecksumRecord> pendingRemoteChecksums_{};
	std::vector<InputT> frameInputs_{};
	std::vector<InputT> lastConfirmedInput_{};
	std::vector<int32_t> confirmedFramePerPlayer_{};
	std::vector<int32_t> remoteAckedLocalFramePerPeer_{};
	std::vector<int32_t> remoteCurrentFramePerPeer_{};

	InputPredictorFn customPredictor_ = nullptr;
	void* predictorUserData_ = nullptr;
	RollbackTelemetry telemetry_{};

	[[nodiscard]] size_t inputSlotIndex( uint32_t playerIdx, int32_t frame ) const noexcept {
		const size_t ringIdx = static_cast<size_t>( frame ) % static_cast<size_t>( cfg_.stateRingCapacity );
		return ringIdx * static_cast<size_t>( playerCount_ ) + static_cast<size_t>( playerIdx );
	}

	[[nodiscard]] InputT predictInputFor( uint32_t playerIdx, int32_t targetFrame ) const noexcept {
		if ( customPredictor_ != nullptr ) {
			return customPredictor_( playerIdx, targetFrame, lastConfirmedInput_[playerIdx],
									 predictorUserData_ );
		}
		return lastConfirmedInput_[playerIdx];
	}

	// Computes deterministic FNV-1a (and optional SHA-256) checksums via StateHashTraits<StateT>.
	// Supports optional `state.deterministicHash64()` / `StateHashTraits<StateT>` specializations
	// when `std::has_unique_object_representations_v<StateT>` is false (eliminates padding-byte desyncs).
	[[nodiscard]] FrameChecksumRecord computeStateChecksum( int32_t frame, const StateT& st ) const noexcept {
		FrameChecksumRecord rec{};
		rec.frame = frame;
		rec.fnv64 = StateHashTraits<StateT>::hash64( st );
		if ( cfg_.enableSha256Checksum ) {
			rec.sha256 = StateHashTraits<StateT>::sha256( st );
			rec.hasSha256 = true;
		}
		rec.valid = true;
		return rec;
	}

	void storeStateAndChecksum( int32_t frame, const StateT& st ) noexcept {
		const size_t sIdx = static_cast<size_t>( frame ) % static_cast<size_t>( cfg_.stateRingCapacity );
		stateRing_[sIdx].frame = frame;
		stateRing_[sIdx].valid = true;
		// Copy raw object representation via std::memcpy rather than memset + assignment (prevents
		// compiler dead-store elimination of memset before trivial assignment).
		std::memcpy( &stateRing_[sIdx].state, &st, sizeof( StateT ) );

		if ( static_cast<uint32_t>( frame ) % cfg_.checksumIntervalFrames == 0u ) {
			const size_t cIdx =
				static_cast<size_t>( frame ) % static_cast<size_t>( cfg_.checksumHistoryFrames );
			checksumRing_[cIdx] = computeStateChecksum( frame, stateRing_[sIdx].state );
		}
	}

	void recomputeRemoteFrameAdvantage() noexcept {
		int32_t minRemoteFrame = std::numeric_limits<int32_t>::max();
		bool anyRemote = false;
		for ( uint32_t p = 0u; p < playerCount_; ++p ) {
			if ( p == localPlayer_ ) {
				continue;
			}
			if ( remoteCurrentFramePerPeer_[p] >= 0 ) {
				minRemoteFrame = std::min( minRemoteFrame, remoteCurrentFramePerPeer_[p] );
				anyRemote = true;
			}
		}
		if ( anyRemote ) {
			updateRemoteFrameAdvantage( minRemoteFrame );
		}
	}

	void recomputeGlobalConfirmedFrame() noexcept {
		int32_t minConfirmed = confirmedFramePerPlayer_[0];
		for ( uint32_t p = 1u; p < playerCount_; ++p ) {
			minConfirmed = std::min( minConfirmed, confirmedFramePerPlayer_[p] );
		}
		confirmedFrame_ = minConfirmed;
		telemetry_.confirmedFrame = confirmedFrame_;
	}

	void advanceContiguousConfirmedFor( uint32_t playerIdx ) noexcept {
		int32_t nextFrame = confirmedFramePerPlayer_[playerIdx] + 1;
		for ( uint32_t step = 0u; step < cfg_.stateRingCapacity; ++step ) {
			const InputSlot& slot = inputRing_[inputSlotIndex( playerIdx, nextFrame )];
			if ( slot.frame == nextFrame && slot.status == RollbackInputStatus::Confirmed ) {
				confirmedFramePerPlayer_[playerIdx] = nextFrame;
				lastConfirmedInput_[playerIdx] = slot.input;
				++nextFrame;
			} else {
				break;
			}
		}
	}

	[[nodiscard]] RollbackStreamingError verifyPendingRemoteChecksums() noexcept {
		const int32_t maxSafeStateFrame =
			std::min( currentFrame_, std::min( confirmedFrame_ + 1, earliestMispredictedFrame_ ) );
		for ( FrameChecksumRecord& pending : pendingRemoteChecksums_ ) {
			if ( !pending.valid || pending.frame > maxSafeStateFrame ) {
				continue;
			}
			const FrameChecksumRecord localRec = checksumForFrame( pending.frame );
			const FrameChecksumRecord copy = pending;
			pending.valid = false;
			if ( !localRec.valid ) {
				continue;
			}
			if ( !localRec.matches( copy ) ) {
				++telemetry_.desyncsDetected;
				return RollbackStreamingError::DesyncDetected;
			}
		}
		return RollbackStreamingError::None;
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg, uint32_t localPlayerIdx,
				uint32_t playerCount, const StateT& initialState ) {
		cfg_ = cfg.rollback;
		enabled_ = cfg.enabled;
		initialized_ = false;
		customPredictor_ = nullptr;
		predictorUserData_ = nullptr;
		telemetry_ = RollbackTelemetry{};

		if ( !enabled_ ) {
			stateRing_.clear();
			inputRing_.clear();
			checksumRing_.clear();
			pendingRemoteChecksums_.clear();
			frameInputs_.clear();
			lastConfirmedInput_.clear();
			confirmedFramePerPlayer_.clear();
			remoteAckedLocalFramePerPeer_.clear();
			remoteCurrentFramePerPeer_.clear();
			return rsOkUnit();
		}

		const uint64_t minStateRing = static_cast<uint64_t>( cfg_.maxRollbackFrames ) +
									  static_cast<uint64_t>( cfg_.inputDelayFrames ) + 2ull;
		const uint64_t minChecksumHistory = static_cast<uint64_t>( cfg_.maxRollbackFrames ) + 2ull;
		if ( playerCount == 0u || playerCount > cfg_.maxPlayers || localPlayerIdx >= playerCount ||
			 cfg_.checksumIntervalFrames == 0u ||
			 static_cast<uint64_t>( cfg_.stateRingCapacity ) < minStateRing ||
			 static_cast<uint64_t>( cfg_.checksumHistoryFrames ) < minChecksumHistory ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}

		localPlayer_ = localPlayerIdx;
		playerCount_ = playerCount;
		currentFrame_ = 0;
		confirmedFrame_ = kInvalidRollbackFrame;
		earliestMispredictedFrame_ = std::numeric_limits<int32_t>::max();
		workingState_ = StateT{};
		std::memcpy( &workingState_, &initialState, sizeof( StateT ) );

		stateRing_.resize( cfg_.stateRingCapacity );
		for ( StateSlot& slot : stateRing_ ) {
			slot.frame = kInvalidRollbackFrame;
			slot.valid = false;
			slot.state = StateT{};
		}
		inputRing_.assign( static_cast<size_t>( cfg_.stateRingCapacity ) * static_cast<size_t>( playerCount_ ),
						   InputSlot{} );
		checksumRing_.assign( cfg_.checksumHistoryFrames, FrameChecksumRecord{} );
		pendingRemoteChecksums_.assign( cfg_.checksumHistoryFrames, FrameChecksumRecord{} );
		frameInputs_.assign( playerCount_, InputT{} );
		lastConfirmedInput_.assign( playerCount_, InputT{} );
		confirmedFramePerPlayer_.assign( playerCount_, kInvalidRollbackFrame );
		remoteAckedLocalFramePerPeer_.assign( cfg_.maxPlayers, kInvalidRollbackFrame );
		remoteCurrentFramePerPeer_.assign( cfg_.maxPlayers, kInvalidRollbackFrame );

		storeStateAndChecksum( 0, workingState_ );

		// Seed neutral confirmed inputs across the startup input-delay window so peers align at frame 0.
		for ( uint32_t d = 0u; d < cfg_.inputDelayFrames; ++d ) {
			const int32_t f = static_cast<int32_t>( d );
			for ( uint32_t p = 0u; p < playerCount_; ++p ) {
				InputSlot& slot = inputRing_[inputSlotIndex( p, f )];
				slot.frame = f;
				slot.status = RollbackInputStatus::Confirmed;
				slot.input = InputT{};
				confirmedFramePerPlayer_[p] = f;
			}
		}
		recomputeGlobalConfirmedFrame();
		telemetry_.localFrame = currentFrame_;
		initialized_ = true;
		return rsOkUnit();
	}

	void setCustomPredictor( InputPredictorFn fn, void* userData = nullptr ) noexcept {
		customPredictor_ = fn;
		predictorUserData_ = userData;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] int32_t currentFrame() const noexcept { return currentFrame_; }
	[[nodiscard]] int32_t confirmedFrame() const noexcept { return confirmedFrame_; }
	[[nodiscard]] int32_t confirmedFrameForPlayer( uint32_t playerIdx ) const noexcept {
		return ( playerIdx < playerCount_ ) ? confirmedFramePerPlayer_[playerIdx] : kInvalidRollbackFrame;
	}
	[[nodiscard]] const StateT& state() const noexcept { return workingState_; }
	[[nodiscard]] const RollbackTelemetry& telemetry() const noexcept { return telemetry_; }

	[[nodiscard]] int32_t recommendedStallFrames() const noexcept {
		if ( !enabled_ || !initialized_ ) {
			return 0;
		}
		const int32_t maxAdv = static_cast<int32_t>( cfg_.maxFrameAdvantage );
		return ( telemetry_.frameAdvantage > maxAdv ) ? ( telemetry_.frameAdvantage - maxAdv ) : 0;
	}

	[[nodiscard]] bool mustWaitForRemoteInput() const noexcept {
		if ( !enabled_ || !initialized_ || playerCount_ <= 1u ) {
			return false;
		}
		return ( currentFrame_ - confirmedFrame_ ) >= static_cast<int32_t>( cfg_.maxRollbackFrames );
	}

	void updateRemoteFrameAdvantage( int32_t remoteCurrentFrame ) noexcept {
		telemetry_.frameAdvantage = currentFrame_ - remoteCurrentFrame;
	}

	[[nodiscard]] RollbackStreamResult<int32_t> submitLocalInput( const InputT& rawInput ) noexcept {
		if ( !enabled_ ) {
			return rsErr<int32_t>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<int32_t>( RollbackStreamingError::NotInitialized );
		}
		const int32_t targetFrame = currentFrame_ + static_cast<int32_t>( cfg_.inputDelayFrames );
		InputSlot& slot = inputRing_[inputSlotIndex( localPlayer_, targetFrame )];
		slot.frame = targetFrame;
		slot.status = RollbackInputStatus::Confirmed;
		slot.input = rawInput;
		advanceContiguousConfirmedFor( localPlayer_ );
		recomputeGlobalConfirmedFrame();
		return rsOk<int32_t>( targetFrame );
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	receiveRemoteInput( uint32_t playerIdx, int32_t frame, const InputT& confirmedInput ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( playerIdx >= playerCount_ || playerIdx == localPlayer_ || frame < 0 ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}

		// Redundant packets frequently re-deliver already-confirmed historical frames; treat idempotently.
		if ( frame <= confirmedFramePerPlayer_[playerIdx] ) {
			const InputSlot& existing = inputRing_[inputSlotIndex( playerIdx, frame )];
			if ( existing.frame == frame && existing.status == RollbackInputStatus::Confirmed &&
				 !( existing.input == confirmedInput ) ) {
				return rsErrUnit( RollbackStreamingError::InvalidArgument );
			}
			return rsOkUnit();
		}

		const int32_t minAllowedFrame = currentFrame_ - static_cast<int32_t>( cfg_.maxRollbackFrames );
		if ( frame < minAllowedFrame ) {
			return rsErrUnit( RollbackStreamingError::FrameOutOfWindow );
		}

		const int32_t maxAllowedFrame = currentFrame_ + static_cast<int32_t>( cfg_.stateRingCapacity ) -
										static_cast<int32_t>( cfg_.maxRollbackFrames ) - 1;
		if ( frame > maxAllowedFrame ) {
			return rsErrUnit( RollbackStreamingError::FrameOutOfWindow );
		}

		InputSlot& slot = inputRing_[inputSlotIndex( playerIdx, frame )];
		if ( slot.frame == frame && slot.status == RollbackInputStatus::Confirmed ) {
			if ( !( slot.input == confirmedInput ) ) {
				return rsErrUnit( RollbackStreamingError::InvalidArgument );
			}
			return rsOkUnit();
		}

		if ( slot.frame == frame && slot.status == RollbackInputStatus::Predicted &&
			 !( slot.input == confirmedInput ) ) {
			earliestMispredictedFrame_ = std::min( earliestMispredictedFrame_, frame );
			++telemetry_.mispredictionsDetected;
		}

		slot.frame = frame;
		slot.status = RollbackInputStatus::Confirmed;
		slot.input = confirmedInput;

		advanceContiguousConfirmedFor( playerIdx );

		// Re-check any later already-simulated predicted frames whose prediction may have changed.
		for ( int32_t f = frame + 1; f < currentFrame_; ++f ) {
			const InputSlot& later = inputRing_[inputSlotIndex( playerIdx, f )];
			if ( later.frame == f && later.status == RollbackInputStatus::Predicted ) {
				const InputT refreshed = predictInputFor( playerIdx, f );
				if ( !( refreshed == later.input ) ) {
					earliestMispredictedFrame_ = std::min( earliestMispredictedFrame_, f );
					break;
				}
			}
		}

		recomputeGlobalConfirmedFrame();
		return rsOkUnit();
	}

	template <size_t MaxBundle>
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	buildOutgoingPacket( uint32_t targetPeerIdx,
						 GgpoInputPacket<InputT, MaxBundle>& outPacket ) const noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( targetPeerIdx >= playerCount_ || targetPeerIdx == localPlayer_ ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}

		outPacket = GgpoInputPacket<InputT, MaxBundle>{};
		outPacket.senderPlayer = localPlayer_;
		outPacket.senderCurrentFrame = currentFrame_;
		outPacket.ackRemoteFrame = confirmedFramePerPlayer_[targetPeerIdx];

		const int32_t latestLocal = confirmedFramePerPlayer_[localPlayer_];
		if ( latestLocal >= 0 ) {
			const int32_t startFrame = std::max( 0, remoteAckedLocalFramePerPeer_[targetPeerIdx] + 1 );
			if ( startFrame <= latestLocal ) {
				outPacket.firstInputFrame = startFrame;
				uint16_t count = 0u;
				for ( int32_t f = startFrame; f <= latestLocal && static_cast<size_t>( count ) < MaxBundle;
					  ++f ) {
					const InputSlot& slot = inputRing_[inputSlotIndex( localPlayer_, f )];
					if ( slot.frame == f && slot.status == RollbackInputStatus::Confirmed ) {
						outPacket.inputs[count++] = slot.input;
					} else {
						break;
					}
				}
				outPacket.inputCount = count;
			}
		}

		if ( confirmedFrame_ >= 0 ) {
			// Emit checksum only for a confirmed, post-resimulation state frame aligned to
			// checksumIntervalFrames.
			const int32_t safeConfirmedStateFrame =
				std::min( currentFrame_, std::min( confirmedFrame_ + 1, earliestMispredictedFrame_ ) );
			if ( safeConfirmedStateFrame >= 0 ) {
				const int32_t interval =
					static_cast<int32_t>( std::max<uint32_t>( 1u, cfg_.checksumIntervalFrames ) );
				const int32_t alignedChecksumFrame = ( safeConfirmedStateFrame / interval ) * interval;
				outPacket.latestConfirmedChecksum = checksumForFrame( alignedChecksumFrame );
			}
		}
		return rsOkUnit();
	}

	template <size_t MaxBundle>
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	ingestIncomingPacket( const GgpoInputPacket<InputT, MaxBundle>& pkt ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( pkt.senderPlayer >= playerCount_ || pkt.senderPlayer == localPlayer_ ||
			 static_cast<size_t>( pkt.inputCount ) > MaxBundle ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( pkt.inputCount > 0u ) {
			if ( pkt.firstInputFrame < 0 ||
				 static_cast<int64_t>( pkt.firstInputFrame ) + static_cast<int64_t>( pkt.inputCount ) >
					 static_cast<int64_t>( std::numeric_limits<int32_t>::max() ) ) {
				return rsErrUnit( RollbackStreamingError::InvalidArgument );
			}
		}

		if ( pkt.ackRemoteFrame > remoteAckedLocalFramePerPeer_[pkt.senderPlayer] ) {
			remoteAckedLocalFramePerPeer_[pkt.senderPlayer] = pkt.ackRemoteFrame;
		}
		if ( pkt.senderCurrentFrame > remoteCurrentFramePerPeer_[pkt.senderPlayer] ) {
			remoteCurrentFramePerPeer_[pkt.senderPlayer] = pkt.senderCurrentFrame;
		}
		recomputeRemoteFrameAdvantage();

		for ( uint16_t i = 0u; i < pkt.inputCount; ++i ) {
			const int32_t f = pkt.firstInputFrame + static_cast<int32_t>( i );
			auto st = receiveRemoteInput( pkt.senderPlayer, f, pkt.inputs[i] );
			if ( !st ) {
				return st;
			}
		}

		if ( pkt.latestConfirmedChecksum.valid && pkt.latestConfirmedChecksum.frame >= 0 ) {
			const size_t pIdx =
				static_cast<size_t>( pkt.latestConfirmedChecksum.frame ) % pendingRemoteChecksums_.size();
			pendingRemoteChecksums_[pIdx] = pkt.latestConfirmedChecksum;
		}

		return rsOkUnit();
	}

	template <class SimStepFn>
	[[nodiscard]] RollbackStreamResult<uint32_t> resimulateIfNeeded( SimStepFn&& simStep ) {
		if ( !enabled_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::NotInitialized );
		}
		uint32_t resimulated = 0u;
		if ( earliestMispredictedFrame_ < currentFrame_ ) {
			const int32_t rbFrame = earliestMispredictedFrame_;
			const size_t restoreIdx =
				static_cast<size_t>( rbFrame ) % static_cast<size_t>( cfg_.stateRingCapacity );
			const StateSlot& snap = stateRing_[restoreIdx];
			if ( !snap.valid || snap.frame != rbFrame ) {
				return rsErr<uint32_t>( RollbackStreamingError::SnapshotMissing );
			}

			workingState_ = snap.state;
			const uint32_t depth = static_cast<uint32_t>( currentFrame_ - rbFrame );
			for ( int32_t f = rbFrame; f < currentFrame_; ++f ) {
				for ( uint32_t p = 0u; p < playerCount_; ++p ) {
					InputSlot& slot = inputRing_[inputSlotIndex( p, f )];
					if ( slot.frame == f && slot.status == RollbackInputStatus::Confirmed ) {
						frameInputs_[p] = slot.input;
					} else {
						const InputT pred = predictInputFor( p, f );
						slot.frame = f;
						slot.status = RollbackInputStatus::Predicted;
						slot.input = pred;
						frameInputs_[p] = pred;
					}
				}
				simStep( workingState_, std::span<const InputT>( frameInputs_.data(), frameInputs_.size() ),
						 f );
				storeStateAndChecksum( f + 1, workingState_ );
				++resimulated;
			}

			++telemetry_.rollbacksTriggered;
			telemetry_.totalFramesResimulated += static_cast<uint64_t>( depth );
			telemetry_.maxRollbackDepth = std::max( telemetry_.maxRollbackDepth, depth );
			earliestMispredictedFrame_ = std::numeric_limits<int32_t>::max();
		}

		const RollbackStreamingError checkErr = verifyPendingRemoteChecksums();
		if ( checkErr != RollbackStreamingError::None ) {
			return rsErr<uint32_t>( checkErr );
		}
		return rsOk<uint32_t>( resimulated );
	}

	template <class SimStepFn>
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> advanceFrame( SimStepFn&& simStep ) {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}

		auto rbRes = resimulateIfNeeded( simStep );
		if ( !rbRes ) {
			return rsErrUnit( rbRes.error() );
		}

		// Ensure pre-frame snapshot for currentFrame_ is preserved before stepping.
		storeStateAndChecksum( currentFrame_, workingState_ );

		for ( uint32_t p = 0u; p < playerCount_; ++p ) {
			InputSlot& slot = inputRing_[inputSlotIndex( p, currentFrame_ )];
			if ( slot.frame == currentFrame_ && slot.status == RollbackInputStatus::Confirmed ) {
				frameInputs_[p] = slot.input;
			} else {
				const InputT pred = predictInputFor( p, currentFrame_ );
				slot.frame = currentFrame_;
				slot.status = RollbackInputStatus::Predicted;
				slot.input = pred;
				frameInputs_[p] = pred;
			}
		}

		simStep( workingState_, std::span<const InputT>( frameInputs_.data(), frameInputs_.size() ),
				 currentFrame_ );
		++currentFrame_;
		storeStateAndChecksum( currentFrame_, workingState_ );
		++telemetry_.framesSimulated;
		telemetry_.localFrame = currentFrame_;
		recomputeRemoteFrameAdvantage();

		const RollbackStreamingError checkErr = verifyPendingRemoteChecksums();
		if ( checkErr != RollbackStreamingError::None ) {
			return rsErrUnit( checkErr );
		}
		return rsOkUnit();
	}

	[[nodiscard]] FrameChecksumRecord checksumForFrame( int32_t stateFrame ) const noexcept {
		if ( !enabled_ || !initialized_ || stateFrame < 0 || checksumRing_.empty() ) {
			return FrameChecksumRecord{};
		}
		const size_t idx = static_cast<size_t>( stateFrame ) % checksumRing_.size();
		const FrameChecksumRecord& rec = checksumRing_[idx];
		return ( rec.valid && rec.frame == stateFrame ) ? rec : FrameChecksumRecord{};
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	verifyConfirmedChecksum( const FrameChecksumRecord& remote ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( !remote.valid || remote.frame < 0 ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		const int32_t maxConfirmedStateFrame = std::min( currentFrame_, confirmedFrame_ + 1 );
		if ( remote.frame > maxConfirmedStateFrame ) {
			return rsErrUnit( RollbackStreamingError::FrameOutOfWindow );
		}
		const FrameChecksumRecord localRec = checksumForFrame( remote.frame );
		if ( !localRec.valid ) {
			return rsErrUnit( RollbackStreamingError::SnapshotMissing );
		}
		if ( !localRec.matches( remote ) ) {
			++telemetry_.desyncsDetected;
			return rsErrUnit( RollbackStreamingError::DesyncDetected );
		}
		return rsOkUnit();
	}
};

// 2. MMO Spatial Interest Management (AOI Grid), Snapshot Interpolation & Lag-Comp Rewind

class MmoSpatialAoiGrid {
	struct Candidate {
		uint32_t slot = kInvalidAoiSlotSentinel;
		AoiReplicationEntry entry{};
	};

	static constexpr uint32_t kMapEmptyKey = 0u;
	static constexpr uint32_t kMapTombstoneKey = std::numeric_limits<uint32_t>::max();

	RollbackNetcodeCloudAndPortalStreamingConfig::MmoAoiConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint32_t activeCount_ = 0u;
	uint32_t queryGeneration_ = 0u;

	std::vector<AoiEntityState> entities_{};
	std::vector<uint8_t> activeFlags_{};
	std::vector<uint32_t> bucketOfSlot_{};
	std::vector<uint32_t> prevInBucket_{};
	std::vector<uint32_t> nextInBucket_{};
	std::vector<uint64_t> lastSentTick_{};
	std::vector<uint8_t> everSent_{};
	std::vector<uint32_t> freeStack_{};

	std::vector<uint32_t> bucketHeads_{};
	std::vector<uint32_t> bucketVisitedGen_{};

	std::vector<uint32_t> idMapKeys_{};
	std::vector<uint32_t> idMapSlots_{};
	uint32_t idMapMask_ = 0u;
	uint32_t idMapTombstones_ = 0u;

	std::vector<Candidate> candidates_{};

	static constexpr double kSafeAoiCoordLimit = 1.0e9;

	[[nodiscard]] static int32_t safeFloorCellCoord( double scaledCoord ) noexcept {
		if ( !std::isfinite( scaledCoord ) ) {
			return 0;
		}
		const double clamped = std::clamp( scaledCoord, -kSafeAoiCoordLimit, kSafeAoiCoordLimit );
		return static_cast<int32_t>( std::floor( clamped ) );
	}

	[[nodiscard]] static uint32_t nextPowerOfTwoU32( uint32_t v ) noexcept {
		uint32_t p = 1u;
		while ( p < v && p < ( 1u << 30u ) ) {
			p <<= 1u;
		}
		return p;
	}

	[[nodiscard]] static uint32_t hashEntityId( uint32_t id ) noexcept {
		uint32_t x = id;
		x ^= x >> 16u;
		x *= 0x7feb352du;
		x ^= x >> 15u;
		x *= 0x846ca68bu;
		x ^= x >> 16u;
		return x;
	}

	[[nodiscard]] uint32_t spatialBucketForCell( int32_t cx, int32_t cy, int32_t cz ) const noexcept {
		const uint64_t ux = static_cast<uint64_t>( static_cast<uint32_t>( cx ) );
		const uint64_t uy = static_cast<uint64_t>( static_cast<uint32_t>( cy ) );
		const uint64_t uz = static_cast<uint64_t>( static_cast<uint32_t>( cz ) );
		const uint64_t h = ( ux * 73856093ull ) ^ ( uy * 19349663ull ) ^ ( uz * 83492791ull );
		return static_cast<uint32_t>( h ) & ( cfg_.hashTableBuckets - 1u );
	}

	[[nodiscard]] uint32_t spatialBucketForPos( const RsVec3f& p ) const noexcept {
		const double invCell = 1.0 / static_cast<double>( cfg_.cellSizeM );
		const int32_t cx = safeFloorCellCoord( static_cast<double>( p.x ) * invCell );
		const int32_t cy = safeFloorCellCoord( static_cast<double>( p.y ) * invCell );
		const int32_t cz = safeFloorCellCoord( static_cast<double>( p.z ) * invCell );
		return spatialBucketForCell( cx, cy, cz );
	}

	[[nodiscard]] uint32_t findSlotById( uint32_t entityId ) const noexcept {
		if ( idMapKeys_.empty() || entityId == kMapEmptyKey || entityId == kMapTombstoneKey ) {
			return kInvalidAoiSlotSentinel;
		}
		uint32_t idx = hashEntityId( entityId ) & idMapMask_;
		for ( uint32_t probe = 0u; probe <= idMapMask_; ++probe ) {
			const uint32_t k = idMapKeys_[idx];
			if ( k == entityId ) {
				return idMapSlots_[idx];
			}
			if ( k == kMapEmptyKey ) {
				return kInvalidAoiSlotSentinel;
			}
			idx = ( idx + 1u ) & idMapMask_;
		}
		return kInvalidAoiSlotSentinel;
	}

	void insertIdMap( uint32_t entityId, uint32_t slot ) noexcept {
		uint32_t idx = hashEntityId( entityId ) & idMapMask_;
		uint32_t firstTombstone = kInvalidAoiSlotSentinel;
		for ( uint32_t probe = 0u; probe <= idMapMask_; ++probe ) {
			const uint32_t k = idMapKeys_[idx];
			if ( k == entityId ) {
				idMapSlots_[idx] = slot;
				return;
			}
			if ( k == kMapTombstoneKey && firstTombstone == kInvalidAoiSlotSentinel ) {
				firstTombstone = idx;
			}
			if ( k == kMapEmptyKey ) {
				if ( firstTombstone != kInvalidAoiSlotSentinel ) {
					idMapKeys_[firstTombstone] = entityId;
					idMapSlots_[firstTombstone] = slot;
					if ( idMapTombstones_ > 0u ) {
						--idMapTombstones_;
					}
				} else {
					idMapKeys_[idx] = entityId;
					idMapSlots_[idx] = slot;
				}
				return;
			}
			idx = ( idx + 1u ) & idMapMask_;
		}
		if ( firstTombstone != kInvalidAoiSlotSentinel ) {
			idMapKeys_[firstTombstone] = entityId;
			idMapSlots_[firstTombstone] = slot;
			if ( idMapTombstones_ > 0u ) {
				--idMapTombstones_;
			}
		}
	}

	void eraseIdMap( uint32_t entityId ) noexcept {
		uint32_t idx = hashEntityId( entityId ) & idMapMask_;
		for ( uint32_t probe = 0u; probe <= idMapMask_; ++probe ) {
			const uint32_t k = idMapKeys_[idx];
			if ( k == entityId ) {
				idMapKeys_[idx] = kMapTombstoneKey;
				idMapSlots_[idx] = kInvalidAoiSlotSentinel;
				++idMapTombstones_;
				return;
			}
			if ( k == kMapEmptyKey ) {
				return;
			}
			idx = ( idx + 1u ) & idMapMask_;
		}
	}

	// Zero-allocation in-place compaction clearing tombstones so open-addressing probes stay O(1).
	void rehashIdMap() noexcept {
		std::fill( idMapKeys_.begin(), idMapKeys_.end(), kMapEmptyKey );
		std::fill( idMapSlots_.begin(), idMapSlots_.end(), kInvalidAoiSlotSentinel );
		idMapTombstones_ = 0u;
		for ( uint32_t slot = 0u; slot < cfg_.maxEntities; ++slot ) {
			if ( activeFlags_[slot] != 0u ) {
				const uint32_t eid = entities_[slot].entityId;
				uint32_t idx = hashEntityId( eid ) & idMapMask_;
				for ( uint32_t probe = 0u; probe <= idMapMask_; ++probe ) {
					if ( idMapKeys_[idx] == kMapEmptyKey ) {
						idMapKeys_[idx] = eid;
						idMapSlots_[idx] = slot;
						break;
					}
					idx = ( idx + 1u ) & idMapMask_;
				}
			}
		}
	}

	void linkToBucket( uint32_t slot, uint32_t bucket ) noexcept {
		const uint32_t oldHead = bucketHeads_[bucket];
		prevInBucket_[slot] = kInvalidAoiSlotSentinel;
		nextInBucket_[slot] = oldHead;
		if ( oldHead != kInvalidAoiSlotSentinel ) {
			prevInBucket_[oldHead] = slot;
		}
		bucketHeads_[bucket] = slot;
		bucketOfSlot_[slot] = bucket;
	}

	void unlinkFromBucket( uint32_t slot ) noexcept {
		const uint32_t bucket = bucketOfSlot_[slot];
		if ( bucket >= bucketHeads_.size() ) {
			return;
		}
		const uint32_t prev = prevInBucket_[slot];
		const uint32_t next = nextInBucket_[slot];
		if ( prev != kInvalidAoiSlotSentinel ) {
			nextInBucket_[prev] = next;
		} else {
			bucketHeads_[bucket] = next;
		}
		if ( next != kInvalidAoiSlotSentinel ) {
			prevInBucket_[next] = prev;
		}
		prevInBucket_[slot] = kInvalidAoiSlotSentinel;
		nextInBucket_[slot] = kInvalidAoiSlotSentinel;
		bucketOfSlot_[slot] = kInvalidAoiSlotSentinel;
	}

	void evaluateSlot( uint32_t slot, const AoiViewerState& viewer, const RsVec3f& fwdNorm,
					   uint64_t currentTick, AoiTickReport& report ) noexcept {
		++report.candidatesScanned;
		const AoiEntityState& ent = entities_[slot];
		const RsVec3f delta = ent.position - viewer.position;
		const float dist = rsLength3( delta );

		AoiTier tier = AoiTier::Culled;
		uint32_t intervalTicks = 1u;
		uint16_t serializedBytes = 0u;
		float tierMultiplier = 1.0f;

		if ( dist <= cfg_.nearRadiusM ) {
			tier = AoiTier::Near;
			intervalTicks = cfg_.nearIntervalTicks;
			serializedBytes = static_cast<uint16_t>( cfg_.bytesPerEntityNear );
			tierMultiplier = 4.0f;
			++report.nearCount;
		} else if ( dist <= cfg_.midRadiusM ) {
			tier = AoiTier::Mid;
			intervalTicks = cfg_.midIntervalTicks;
			serializedBytes = static_cast<uint16_t>( cfg_.bytesPerEntityMid );
			tierMultiplier = 2.0f;
			++report.midCount;
		} else if ( dist <= cfg_.farRadiusM ) {
			tier = AoiTier::Far;
			intervalTicks = cfg_.farIntervalTicks;
			serializedBytes = static_cast<uint16_t>( cfg_.bytesPerEntityFar );
			tierMultiplier = 1.0f;
			++report.farCount;
		} else {
			++report.culledCount;
			return;
		}

		const bool neverSent = ( everSent_[slot] == 0u );
		const uint64_t ticksSince =
			neverSent
				? std::max<uint64_t>( static_cast<uint64_t>( intervalTicks ), currentTick )
				: ( ( currentTick >= lastSentTick_[slot] ) ? ( currentTick - lastSentTick_[slot] ) : 0ull );
		if ( !neverSent && ticksSince < static_cast<uint64_t>( intervalTicks ) ) {
			return;
		}
		++report.dueCount;

		const float invNear = 1.0f / std::max( cfg_.nearRadiusM, 1e-3f );
		const float distScore = 1.0f / ( 1.0f + dist * invNear );
		float coneBoost = 1.0f;
		if ( dist > kRsDirectionEpsilon && rsLengthSq3( fwdNorm ) > kRsDirectionEpsilon ) {
			const float cosAngle = rsDot3( delta * ( 1.0f / dist ), fwdNorm );
			if ( cosAngle >= cfg_.viewConeCosHalfAngle ) {
				coneBoost = cfg_.viewConePriorityBoost;
			}
		} else {
			coneBoost = cfg_.viewConePriorityBoost;
		}
		const uint64_t overdueTicks = neverSent ? ( ( currentTick > 0ull ) ? ( currentTick - 1ull ) : 0ull )
												: ( ticksSince - static_cast<uint64_t>( intervalTicks ) );
		const float importance = std::max( 0.01f, ent.importanceWeight );
		const float basePriority = distScore * tierMultiplier * coneBoost * importance;
		const float priority = basePriority + cfg_.starvationAgeWeight * static_cast<float>( overdueTicks );

		Candidate cand{};
		cand.slot = slot;
		cand.entry.entityId = ent.entityId;
		cand.entry.tier = tier;
		cand.entry.serializedBytes = serializedBytes;
		cand.entry.distanceM = dist;
		cand.entry.priorityScore = std::isfinite( priority ) ? priority : 0.0f;
		cand.entry.lastSentTick = lastSentTick_[slot];
		candidates_.push_back( cand );
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
		cfg_ = cfg.mmoAoi;
		enabled_ = cfg.enabled;
		initialized_ = false;
		activeCount_ = 0u;
		queryGeneration_ = 0u;

		if ( !enabled_ ) {
			entities_.clear();
			activeFlags_.clear();
			bucketOfSlot_.clear();
			prevInBucket_.clear();
			nextInBucket_.clear();
			lastSentTick_.clear();
			everSent_.clear();
			freeStack_.clear();
			bucketHeads_.clear();
			bucketVisitedGen_.clear();
			idMapKeys_.clear();
			idMapSlots_.clear();
			candidates_.clear();
			return rsOkUnit();
		}

		if ( cfg_.maxEntities == 0u || cfg_.hashTableBuckets < 16u ||
			 ( cfg_.hashTableBuckets & ( cfg_.hashTableBuckets - 1u ) ) != 0u || cfg_.cellSizeM <= 0.0f ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}

		entities_.assign( cfg_.maxEntities, AoiEntityState{} );
		activeFlags_.assign( cfg_.maxEntities, 0u );
		bucketOfSlot_.assign( cfg_.maxEntities, kInvalidAoiSlotSentinel );
		prevInBucket_.assign( cfg_.maxEntities, kInvalidAoiSlotSentinel );
		nextInBucket_.assign( cfg_.maxEntities, kInvalidAoiSlotSentinel );
		lastSentTick_.assign( cfg_.maxEntities, 0ull );
		everSent_.assign( cfg_.maxEntities, 0u );

		freeStack_.resize( cfg_.maxEntities );
		for ( uint32_t i = 0u; i < cfg_.maxEntities; ++i ) {
			freeStack_[i] = cfg_.maxEntities - 1u - i;
		}

		bucketHeads_.assign( cfg_.hashTableBuckets, kInvalidAoiSlotSentinel );
		bucketVisitedGen_.assign( cfg_.hashTableBuckets, 0u );

		const uint32_t mapCap = nextPowerOfTwoU32( std::max<uint32_t>( 32u, cfg_.maxEntities * 2u ) );
		idMapKeys_.assign( mapCap, kMapEmptyKey );
		idMapSlots_.assign( mapCap, kInvalidAoiSlotSentinel );
		idMapMask_ = mapCap - 1u;
		idMapTombstones_ = 0u;

		candidates_.clear();
		candidates_.reserve( cfg_.maxEntities );

		initialized_ = true;
		return rsOkUnit();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t activeEntityCount() const noexcept { return activeCount_; }

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> upsertEntity( const AoiEntityState& entity ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( entity.entityId == kMapEmptyKey || entity.entityId == kMapTombstoneKey ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( !rsIsFinite( entity.position ) || !rsIsFinite( entity.velocity ) ||
			 !rsIsFinite( entity.boundingRadiusM ) || !rsIsFinite( entity.importanceWeight ) ||
			 entity.boundingRadiusM < 0.0f || entity.importanceWeight < 0.0f ) {
			return rsErrUnit( RollbackStreamingError::NonFiniteInput );
		}

		const uint32_t newBucket = spatialBucketForPos( entity.position );
		uint32_t slot = findSlotById( entity.entityId );
		if ( slot != kInvalidAoiSlotSentinel ) {
			const uint32_t oldBucket = bucketOfSlot_[slot];
			entities_[slot] = entity;
			if ( oldBucket != newBucket ) {
				unlinkFromBucket( slot );
				linkToBucket( slot, newBucket );
			}
			return rsOkUnit();
		}

		if ( freeStack_.empty() ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		slot = freeStack_.back();
		freeStack_.pop_back();
		entities_[slot] = entity;
		activeFlags_[slot] = 1u;
		lastSentTick_[slot] = 0ull;
		everSent_[slot] = 0u;
		insertIdMap( entity.entityId, slot );
		linkToBucket( slot, newBucket );
		++activeCount_;
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> removeEntity( uint32_t entityId ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		const uint32_t slot = findSlotById( entityId );
		if ( slot == kInvalidAoiSlotSentinel ) {
			return rsErrUnit( RollbackStreamingError::EntityNotFound );
		}
		unlinkFromBucket( slot );
		eraseIdMap( entityId );
		activeFlags_[slot] = 0u;
		entities_[slot] = AoiEntityState{};
		freeStack_.push_back( slot );
		--activeCount_;
		if ( idMapTombstones_ >= ( ( idMapMask_ + 1u ) >> 2u ) ) {
			rehashIdMap();
		}
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<uint32_t>
	buildViewerReplicationSet( const AoiViewerState& viewer, uint64_t currentTick,
							   std::span<AoiReplicationEntry> outEntries, AoiTickReport& outReport ) noexcept {
		outReport = AoiTickReport{};
		outReport.byteBudget = cfg_.bandwidthBudgetBytesPerTick;

		if ( !enabled_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( viewer.position ) || !rsIsFinite( viewer.forwardDir ) ||
			 !rsIsFinite( viewer.velocity ) ) {
			return rsErr<uint32_t>( RollbackStreamingError::NonFiniteInput );
		}

		candidates_.clear();
		const RsVec3f fwdNorm = rsNormalizeOrZero( viewer.forwardDir );

		const double invCell = 1.0 / static_cast<double>( cfg_.cellSizeM );
		const double farR = static_cast<double>( cfg_.farRadiusM );
		const int32_t minCx =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.x ) - farR ) * invCell );
		const int32_t maxCx =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.x ) + farR ) * invCell );
		const int32_t minCy =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.y ) - farR ) * invCell );
		const int32_t maxCy =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.y ) + farR ) * invCell );
		const int32_t minCz =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.z ) - farR ) * invCell );
		const int32_t maxCz =
			safeFloorCellCoord( ( static_cast<double>( viewer.position.z ) + farR ) * invCell );

		const uint64_t spanX =
			static_cast<uint64_t>( std::max<int64_t>( 1, int64_t( maxCx ) - int64_t( minCx ) + 1 ) );
		const uint64_t spanY =
			static_cast<uint64_t>( std::max<int64_t>( 1, int64_t( maxCy ) - int64_t( minCy ) + 1 ) );
		const uint64_t spanZ =
			static_cast<uint64_t>( std::max<int64_t>( 1, int64_t( maxCz ) - int64_t( minCz ) + 1 ) );
		const bool useSpatialGridScan =
			( spanX <= 64ull && spanY <= 64ull && spanZ <= 64ull ) &&
			( spanX * spanY * spanZ <= static_cast<uint64_t>( cfg_.hashTableBuckets ) );

		if ( useSpatialGridScan ) {
			++queryGeneration_;
			if ( queryGeneration_ == 0u ) {
				std::fill( bucketVisitedGen_.begin(), bucketVisitedGen_.end(), 0u );
				queryGeneration_ = 1u;
			}
			for ( int32_t cz = minCz; cz <= maxCz; ++cz ) {
				for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
					for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
						const uint32_t bucket = spatialBucketForCell( cx, cy, cz );
						if ( bucketVisitedGen_[bucket] == queryGeneration_ ) {
							continue;
						}
						bucketVisitedGen_[bucket] = queryGeneration_;
						uint32_t slot = bucketHeads_[bucket];
						while ( slot != kInvalidAoiSlotSentinel ) {
							evaluateSlot( slot, viewer, fwdNorm, currentTick, outReport );
							slot = nextInBucket_[slot];
						}
					}
				}
			}
		} else {
			for ( uint32_t slot = 0u; slot < cfg_.maxEntities; ++slot ) {
				if ( activeFlags_[slot] != 0u ) {
					evaluateSlot( slot, viewer, fwdNorm, currentTick, outReport );
				}
			}
		}

		std::sort( candidates_.begin(), candidates_.end(),
				   []( const Candidate& a, const Candidate& b ) noexcept {
					   if ( a.entry.priorityScore != b.entry.priorityScore ) {
						   return a.entry.priorityScore > b.entry.priorityScore;
					   }
					   return a.entry.entityId < b.entry.entityId;
				   } );

		uint32_t written = 0u;
		for ( const Candidate& cand : candidates_ ) {
			const uint32_t cost = static_cast<uint32_t>( cand.entry.serializedBytes );
			if ( written < static_cast<uint32_t>( outEntries.size() ) &&
				 outReport.bytesUsed + cost <= cfg_.bandwidthBudgetBytesPerTick ) {
				outEntries[written] = cand.entry;
				outReport.bytesUsed += cost;
				lastSentTick_[cand.slot] = currentTick;
				everSent_[cand.slot] = 1u;
				++written;
				++outReport.sentCount;
			} else {
				++outReport.deferredCount;
			}
		}
		return rsOk<uint32_t>( written );
	}
};

class EntitySnapshotInterpolator {
	struct EntityTrack {
		uint32_t entityId = kInvalidAoiEntityId;
		uint32_t count = 0u;
		uint32_t writeIndex = 0u;
	};

	RollbackNetcodeCloudAndPortalStreamingConfig::MmoAoiConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint32_t trackCount_ = 0u;
	std::vector<EntityTrack> tracks_{};
	std::vector<EntityInterpolationSample> ringSamples_{};

	[[nodiscard]] uint32_t findTrack( uint32_t entityId ) const noexcept {
		for ( uint32_t i = 0u; i < trackCount_; ++i ) {
			if ( tracks_[i].entityId == entityId ) {
				return i;
			}
		}
		return kInvalidAoiSlotSentinel;
	}

	[[nodiscard]] const EntityInterpolationSample& sampleAtAge( uint32_t trackIdx,
																uint32_t chronoIdx ) const noexcept {
		const EntityTrack& tr = tracks_[trackIdx];
		const uint32_t cap = cfg_.interpolationBufferSnapshots;
		const uint32_t oldest = ( tr.count == cap ) ? tr.writeIndex : 0u;
		const uint32_t ringIdx = ( oldest + chronoIdx ) % cap;
		return ringSamples_[static_cast<size_t>( trackIdx ) * static_cast<size_t>( cap ) +
							static_cast<size_t>( ringIdx )];
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
		cfg_ = cfg.mmoAoi;
		enabled_ = cfg.enabled;
		initialized_ = false;
		trackCount_ = 0u;
		if ( !enabled_ ) {
			tracks_.clear();
			ringSamples_.clear();
			return rsOkUnit();
		}
		if ( cfg_.maxEntities == 0u || cfg_.interpolationBufferSnapshots < 2u ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		tracks_.assign( cfg_.maxEntities, EntityTrack{} );
		ringSamples_.assign( static_cast<size_t>( cfg_.maxEntities ) *
								 static_cast<size_t>( cfg_.interpolationBufferSnapshots ),
							 EntityInterpolationSample{} );
		initialized_ = true;
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> pushSnapshot( uint32_t entityId, double timestampSec,
																	   const RsVec3f& position,
																	   const RsVec3f& velocity ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( entityId == kInvalidAoiEntityId ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( !rsIsFinite( timestampSec ) || !rsIsFinite( position ) || !rsIsFinite( velocity ) ) {
			return rsErrUnit( RollbackStreamingError::NonFiniteInput );
		}

		uint32_t idx = findTrack( entityId );
		if ( idx == kInvalidAoiSlotSentinel ) {
			if ( trackCount_ >= cfg_.maxEntities ) {
				return rsErrUnit( RollbackStreamingError::CapacityExceeded );
			}
			idx = trackCount_++;
			tracks_[idx].entityId = entityId;
			tracks_[idx].count = 0u;
			tracks_[idx].writeIndex = 0u;
		}

		EntityTrack& tr = tracks_[idx];
		if ( tr.count > 0u ) {
			const EntityInterpolationSample& latest = sampleAtAge( idx, tr.count - 1u );
			if ( timestampSec < latest.timestampSec ) {
				return rsErrUnit( RollbackStreamingError::InvalidTimestamp );
			}
		}

		const uint32_t cap = cfg_.interpolationBufferSnapshots;
		EntityInterpolationSample& dst = ringSamples_[static_cast<size_t>( idx ) * static_cast<size_t>( cap ) +
													  static_cast<size_t>( tr.writeIndex )];
		dst.timestampSec = timestampSec;
		dst.position = position;
		dst.velocity = velocity;
		tr.writeIndex = ( tr.writeIndex + 1u ) % cap;
		if ( tr.count < cap ) {
			++tr.count;
		}
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<EntityInterpolationSample>
	sampleInterpolated( uint32_t entityId, double renderTimeSec ) const noexcept {
		if ( !enabled_ ) {
			return rsErr<EntityInterpolationSample>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<EntityInterpolationSample>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( renderTimeSec ) ) {
			return rsErr<EntityInterpolationSample>( RollbackStreamingError::NonFiniteInput );
		}
		const uint32_t idx = findTrack( entityId );
		if ( idx == kInvalidAoiSlotSentinel ) {
			return rsErr<EntityInterpolationSample>( RollbackStreamingError::EntityNotFound );
		}
		const EntityTrack& tr = tracks_[idx];
		if ( tr.count == 0u ) {
			return rsErr<EntityInterpolationSample>( RollbackStreamingError::HistoryEmpty );
		}

		const double evalTime = renderTimeSec - ( cfg_.interpolationDelayMs * 0.001 );
		const EntityInterpolationSample& first = sampleAtAge( idx, 0u );
		const EntityInterpolationSample& last = sampleAtAge( idx, tr.count - 1u );
		if ( tr.count == 1u || evalTime <= first.timestampSec ) {
			return rsOk<EntityInterpolationSample>( first );
		}
		if ( evalTime >= last.timestampSec ) {
			return rsOk<EntityInterpolationSample>( last );
		}

		for ( uint32_t i = 0u; i + 1u < tr.count; ++i ) {
			const EntityInterpolationSample& a = sampleAtAge( idx, i );
			const EntityInterpolationSample& b = sampleAtAge( idx, i + 1u );
			if ( evalTime >= a.timestampSec && evalTime <= b.timestampSec ) {
				const double dt = b.timestampSec - a.timestampSec;
				if ( dt <= 1e-9 ) {
					return rsOk<EntityInterpolationSample>( b );
				}
				const float t =
					static_cast<float>( std::clamp( ( evalTime - a.timestampSec ) / dt, 0.0, 1.0 ) );
				const float dtF = static_cast<float>( dt );
				const float t2 = t * t;
				const float t3 = t2 * t;
				const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
				const float h10 = t3 - 2.0f * t2 + t;
				const float h01 = -2.0f * t3 + 3.0f * t2;
				const float h11 = t3 - t2;

				EntityInterpolationSample out{};
				out.timestampSec = evalTime;
				out.position = a.position * h00 + a.velocity * ( h10 * dtF ) + b.position * h01 +
							   b.velocity * ( h11 * dtF );
				out.velocity = rsLerp3( a.velocity, b.velocity, t );
				return rsOk<EntityInterpolationSample>( out );
			}
		}
		return rsOk<EntityInterpolationSample>( last );
	}
};

class LagCompensatedRewindHistory {
	struct EntityRing {
		uint32_t entityId = kInvalidAoiEntityId;
		uint32_t count = 0u;
		uint32_t writeIndex = 0u;
	};

	RollbackNetcodeCloudAndPortalStreamingConfig::MmoAoiConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint32_t entityCount_ = 0u;
	std::vector<EntityRing> rings_{};
	std::vector<RewindHitboxSample> samples_{};

	[[nodiscard]] uint32_t findEntity( uint32_t entityId ) const noexcept {
		for ( uint32_t i = 0u; i < entityCount_; ++i ) {
			if ( rings_[i].entityId == entityId ) {
				return i;
			}
		}
		return kInvalidAoiSlotSentinel;
	}

	[[nodiscard]] const RewindHitboxSample& sampleAtChrono( uint32_t idx, uint32_t chronoIdx ) const noexcept {
		const EntityRing& r = rings_[idx];
		const uint32_t cap = cfg_.rewindHistorySamples;
		const uint32_t oldest = ( r.count == cap ) ? r.writeIndex : 0u;
		const uint32_t slot = ( oldest + chronoIdx ) % cap;
		return samples_[static_cast<size_t>( idx ) * static_cast<size_t>( cap ) + static_cast<size_t>( slot )];
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
		cfg_ = cfg.mmoAoi;
		enabled_ = cfg.enabled;
		initialized_ = false;
		entityCount_ = 0u;
		if ( !enabled_ ) {
			rings_.clear();
			samples_.clear();
			return rsOkUnit();
		}
		if ( cfg_.maxEntities == 0u || cfg_.rewindHistorySamples < 2u ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		rings_.assign( cfg_.maxEntities, EntityRing{} );
		samples_.assign( static_cast<size_t>( cfg_.maxEntities ) *
							 static_cast<size_t>( cfg_.rewindHistorySamples ),
						 RewindHitboxSample{} );
		initialized_ = true;
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	recordHitbox( uint32_t entityId, const RewindHitboxSample& sample ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( entityId == kInvalidAoiEntityId ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( !rsIsFinite( sample.timestampSec ) || !rsIsFinite( sample.center ) ||
			 !rsIsFinite( sample.halfExtents ) || !rsIsFinite( sample.radiusM ) ||
			 sample.halfExtents.x < 0.0f || sample.halfExtents.y < 0.0f || sample.halfExtents.z < 0.0f ||
			 sample.radiusM < 0.0f ) {
			return rsErrUnit( RollbackStreamingError::NonFiniteInput );
		}

		uint32_t idx = findEntity( entityId );
		if ( idx == kInvalidAoiSlotSentinel ) {
			if ( entityCount_ >= cfg_.maxEntities ) {
				return rsErrUnit( RollbackStreamingError::CapacityExceeded );
			}
			idx = entityCount_++;
			rings_[idx].entityId = entityId;
			rings_[idx].count = 0u;
			rings_[idx].writeIndex = 0u;
		}

		EntityRing& r = rings_[idx];
		if ( r.count > 0u && sample.timestampSec < sampleAtChrono( idx, r.count - 1u ).timestampSec ) {
			return rsErrUnit( RollbackStreamingError::InvalidTimestamp );
		}

		const uint32_t cap = cfg_.rewindHistorySamples;
		samples_[static_cast<size_t>( idx ) * static_cast<size_t>( cap ) +
				 static_cast<size_t>( r.writeIndex )] = sample;
		r.writeIndex = ( r.writeIndex + 1u ) % cap;
		if ( r.count < cap ) {
			++r.count;
		}
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<RewindHitboxSample>
	queryRewoundHitbox( uint32_t entityId, double serverNowSec, double clientShotTimeSec,
						bool& outRewindClamped ) const noexcept {
		outRewindClamped = false;
		if ( !enabled_ ) {
			return rsErr<RewindHitboxSample>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<RewindHitboxSample>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( serverNowSec ) || !rsIsFinite( clientShotTimeSec ) ) {
			return rsErr<RewindHitboxSample>( RollbackStreamingError::NonFiniteInput );
		}
		const uint32_t idx = findEntity( entityId );
		if ( idx == kInvalidAoiSlotSentinel ) {
			return rsErr<RewindHitboxSample>( RollbackStreamingError::EntityNotFound );
		}
		const EntityRing& r = rings_[idx];
		if ( r.count == 0u ) {
			return rsErr<RewindHitboxSample>( RollbackStreamingError::HistoryEmpty );
		}

		double resolvedTime = clientShotTimeSec;
		if ( resolvedTime > serverNowSec ) {
			resolvedTime = serverNowSec;
		}
		const double minAllowedTime = serverNowSec - ( cfg_.maxRewindMs * 0.001 );
		if ( resolvedTime < minAllowedTime ) {
			resolvedTime = minAllowedTime;
			outRewindClamped = true;
		}

		const RewindHitboxSample& oldest = sampleAtChrono( idx, 0u );
		const RewindHitboxSample& newest = sampleAtChrono( idx, r.count - 1u );
		if ( r.count == 1u || resolvedTime <= oldest.timestampSec ) {
			return rsOk<RewindHitboxSample>( oldest );
		}
		if ( resolvedTime >= newest.timestampSec ) {
			return rsOk<RewindHitboxSample>( newest );
		}

		for ( uint32_t i = 0u; i + 1u < r.count; ++i ) {
			const RewindHitboxSample& a = sampleAtChrono( idx, i );
			const RewindHitboxSample& b = sampleAtChrono( idx, i + 1u );
			if ( resolvedTime >= a.timestampSec && resolvedTime <= b.timestampSec ) {
				const double dt = b.timestampSec - a.timestampSec;
				const float t =
					( dt > 1e-9 )
						? static_cast<float>( std::clamp( ( resolvedTime - a.timestampSec ) / dt, 0.0, 1.0 ) )
						: 1.0f;
				RewindHitboxSample out{};
				out.timestampSec = resolvedTime;
				out.center = rsLerp3( a.center, b.center, t );
				out.halfExtents = rsLerp3( a.halfExtents, b.halfExtents, t );
				out.radiusM = a.radiusM + ( b.radiusM - a.radiusM ) * t;
				out.tick = ( t < 0.5f ) ? a.tick : b.tick;
				return rsOk<RewindHitboxSample>( out );
			}
		}
		return rsOk<RewindHitboxSample>( newest );
	}

	[[nodiscard]] RollbackStreamResult<RewindHitValidationResult>
	validateRayHit( uint32_t entityId, double serverNowSec, double clientShotTimeSec, const RsVec3f& rayOrigin,
					const RsVec3f& rayDir, float maxRayDistM ) const noexcept {
		if ( !rsIsFinite( rayOrigin ) || !rsIsFinite( rayDir ) || !rsIsFinite( maxRayDistM ) ||
			 maxRayDistM < 0.0f ) {
			return rsErr<RewindHitValidationResult>( RollbackStreamingError::NonFiniteInput );
		}
		const RsVec3f dirNorm = rsNormalizeOrZero( rayDir );
		if ( rsLengthSq3( dirNorm ) <= kRsDirectionEpsilon ) {
			return rsErr<RewindHitValidationResult>( RollbackStreamingError::InvalidArgument );
		}

		bool clamped = false;
		auto rewoundRes = queryRewoundHitbox( entityId, serverNowSec, clientShotTimeSec, clamped );
		if ( !rewoundRes ) {
			return rsErr<RewindHitValidationResult>( rewoundRes.error() );
		}
		const RewindHitboxSample& hb = rewoundRes.value();

		RsAabb3f box{};
		box.min = hb.center - hb.halfExtents;
		box.max = hb.center + hb.halfExtents;

		float hitT = 0.0f;
		const bool hit = box.rayIntersect( rayOrigin, dirNorm, maxRayDistM, hitT );

		RewindHitValidationResult out{};
		out.hit = hit;
		out.rewindClamped = clamped;
		out.entityId = entityId;
		out.queriedTimeSec = clientShotTimeSec;
		out.resolvedTimeSec = hb.timestampSec;
		out.rewoundCenter = hb.center;
		out.rayDistanceM = hit ? hitT : 0.0f;
		return rsOk<RewindHitValidationResult>( out );
	}
};

// 3. Conflict-Free CRDT Cloud Save Containers & Signed/SHA-256 UGC Mod Verifier
// Semilattice merge guarantees commutativity, associativity, and idempotency
// (Shapiro et al., "A comprehensive study of Convergent and Commutative Replicated Data Types", 2011).

template <class ValueT> class LwwElementRegister {
	ValueT value_{};
	uint64_t timestamp_ = 0ull;
	uint32_t replicaId_ = 0u;
	bool hasValue_ = false;

	[[nodiscard]] static bool winsOver( bool lhsHas, uint64_t lhsTs, uint32_t lhsRep, const ValueT& lhsVal,
										bool rhsHas, uint64_t rhsTs, uint32_t rhsRep,
										const ValueT& rhsVal ) noexcept {
		if ( lhsHas != rhsHas ) {
			return lhsHas;
		}
		if ( !lhsHas ) {
			return false;
		}
		if ( lhsTs != rhsTs ) {
			return lhsTs > rhsTs;
		}
		if ( lhsRep != rhsRep ) {
			return lhsRep > rhsRep;
		}
		return lhsVal > rhsVal;
	}

public:
	void assign( ValueT value, uint64_t timestamp, uint32_t replicaId ) {
		if ( !hasValue_ || timestamp > timestamp_ || ( timestamp == timestamp_ && replicaId >= replicaId_ ) ) {
			value_ = std::move( value );
			timestamp_ = timestamp;
			replicaId_ = replicaId;
			hasValue_ = true;
		}
	}

	void merge( const LwwElementRegister& other ) {
		if ( winsOver( other.hasValue_, other.timestamp_, other.replicaId_, other.value_, hasValue_, timestamp_,
					   replicaId_, value_ ) ) {
			value_ = other.value_;
			timestamp_ = other.timestamp_;
			replicaId_ = other.replicaId_;
			hasValue_ = other.hasValue_;
		}
	}

	[[nodiscard]] static LwwElementRegister merged( const LwwElementRegister& a, const LwwElementRegister& b ) {
		LwwElementRegister out = a;
		out.merge( b );
		return out;
	}

	[[nodiscard]] bool hasValue() const noexcept { return hasValue_; }
	[[nodiscard]] const ValueT& value() const noexcept { return value_; }
	[[nodiscard]] uint64_t timestamp() const noexcept { return timestamp_; }
	[[nodiscard]] uint32_t replicaId() const noexcept { return replicaId_; }

	[[nodiscard]] bool operator==( const LwwElementRegister& rhs ) const noexcept {
		return hasValue_ == rhs.hasValue_ && timestamp_ == rhs.timestamp_ && replicaId_ == rhs.replicaId_ &&
			   value_ == rhs.value_;
	}
};

class PnCounter {
	std::vector<uint64_t> pos_{};
	std::vector<uint64_t> neg_{};

	[[nodiscard]] static uint64_t saturatingAdd( uint64_t a, uint64_t b ) noexcept {
		return ( std::numeric_limits<uint64_t>::max() - a < b ) ? std::numeric_limits<uint64_t>::max()
																: ( a + b );
	}

public:
	PnCounter() = default;
	explicit PnCounter( uint32_t maxReplicas ) : pos_( maxReplicas, 0ull ), neg_( maxReplicas, 0ull ) {}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> initialize( uint32_t maxReplicas ) {
		if ( maxReplicas == 0u ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		pos_.assign( maxReplicas, 0ull );
		neg_.assign( maxReplicas, 0ull );
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> increment( uint32_t replicaId,
																	uint64_t delta ) noexcept {
		if ( replicaId >= pos_.size() ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		pos_[replicaId] = saturatingAdd( pos_[replicaId], delta );
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> decrement( uint32_t replicaId,
																	uint64_t delta ) noexcept {
		if ( replicaId >= neg_.size() ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		neg_[replicaId] = saturatingAdd( neg_[replicaId], delta );
		return rsOkUnit();
	}

	void merge( const PnCounter& other ) {
		const size_t newSize = std::max( pos_.size(), other.pos_.size() );
		if ( pos_.size() < newSize ) {
			pos_.resize( newSize, 0ull );
			neg_.resize( newSize, 0ull );
		}
		for ( size_t i = 0u; i < other.pos_.size(); ++i ) {
			pos_[i] = std::max( pos_[i], other.pos_[i] );
			neg_[i] = std::max( neg_[i], other.neg_[i] );
		}
	}

	[[nodiscard]] static PnCounter merged( const PnCounter& a, const PnCounter& b ) {
		PnCounter out = a;
		out.merge( b );
		return out;
	}

	[[nodiscard]] int64_t value() const noexcept {
		uint64_t pSum = 0ull;
		uint64_t nSum = 0ull;
		for ( size_t i = 0u; i < pos_.size(); ++i ) {
			pSum = saturatingAdd( pSum, pos_[i] );
			nSum = saturatingAdd( nSum, neg_[i] );
		}
		if ( pSum >= nSum ) {
			const uint64_t diff = pSum - nSum;
			return ( diff > static_cast<uint64_t>( std::numeric_limits<int64_t>::max() ) )
					   ? std::numeric_limits<int64_t>::max()
					   : static_cast<int64_t>( diff );
		}
		const uint64_t diff = nSum - pSum;
		if ( diff >= static_cast<uint64_t>( std::numeric_limits<int64_t>::max() ) ) {
			return std::numeric_limits<int64_t>::min();
		}
		return -static_cast<int64_t>( diff );
	}

	[[nodiscard]] std::span<const uint64_t> positiveSlots() const noexcept { return pos_; }
	[[nodiscard]] std::span<const uint64_t> negativeSlots() const noexcept { return neg_; }

	[[nodiscard]] bool operator==( const PnCounter& rhs ) const noexcept {
		const size_t n = std::max( pos_.size(), rhs.pos_.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			const uint64_t lp = ( i < pos_.size() ) ? pos_[i] : 0ull;
			const uint64_t rp = ( i < rhs.pos_.size() ) ? rhs.pos_[i] : 0ull;
			const uint64_t ln = ( i < neg_.size() ) ? neg_[i] : 0ull;
			const uint64_t rn = ( i < rhs.neg_.size() ) ? rhs.neg_[i] : 0ull;
			if ( lp != rp || ln != rn ) {
				return false;
			}
		}
		return true;
	}
};

class OrSet {
public:
	struct Entry {
		uint64_t elementId = 0ull;
		std::vector<CrdtDot> addedDots{};
		std::vector<CrdtDot> removedDots{};

		[[nodiscard]] bool operator==( const Entry& ) const noexcept = default;
	};

private:
	uint32_t maxReplicas_ = 16u;
	uint32_t maxTagsPerElement_ = 32u;
	std::vector<uint64_t> replicaSeq_{};
	std::vector<Entry> entries_{};

	static void insertDotSortedUnique( std::vector<CrdtDot>& dots, CrdtDot dot ) {
		auto it = std::lower_bound( dots.begin(), dots.end(), dot );
		if ( it == dots.end() || !( *it == dot ) ) {
			dots.insert( it, dot );
		}
	}

	static void unionDotsInPlace( std::vector<CrdtDot>& dst, const std::vector<CrdtDot>& src ) {
		if ( src.empty() ) {
			return;
		}
		std::vector<CrdtDot> merged;
		merged.reserve( dst.size() + src.size() );
		std::set_union( dst.begin(), dst.end(), src.begin(), src.end(), std::back_inserter( merged ) );
		dst.swap( merged );
	}

	[[nodiscard]] Entry* findEntry( uint64_t elementId ) noexcept {
		auto it = std::lower_bound( entries_.begin(), entries_.end(), elementId,
									[]( const Entry& e, uint64_t id ) noexcept { return e.elementId < id; } );
		return ( it != entries_.end() && it->elementId == elementId ) ? &( *it ) : nullptr;
	}

	[[nodiscard]] const Entry* findEntry( uint64_t elementId ) const noexcept {
		auto it = std::lower_bound( entries_.begin(), entries_.end(), elementId,
									[]( const Entry& e, uint64_t id ) noexcept { return e.elementId < id; } );
		return ( it != entries_.end() && it->elementId == elementId ) ? &( *it ) : nullptr;
	}

	[[nodiscard]] Entry& findOrInsertEntry( uint64_t elementId ) {
		auto it = std::lower_bound( entries_.begin(), entries_.end(), elementId,
									[]( const Entry& e, uint64_t id ) noexcept { return e.elementId < id; } );
		if ( it != entries_.end() && it->elementId == elementId ) {
			return *it;
		}
		return *entries_.insert( it, Entry{ elementId, {}, {} } );
	}

public:
	OrSet() : replicaSeq_( maxReplicas_, 0ull ) {}

	explicit OrSet( uint32_t maxReplicas, uint32_t maxTagsPerElement )
		: maxReplicas_( std::max( 1u, maxReplicas ) ), maxTagsPerElement_( std::max( 1u, maxTagsPerElement ) ),
		  replicaSeq_( maxReplicas_, 0ull ) {}

	[[nodiscard]] RollbackStreamResult<CrdtDot> add( uint64_t elementId, uint32_t replicaId ) {
		if ( replicaId >= maxReplicas_ ) {
			return rsErr<CrdtDot>( RollbackStreamingError::CapacityExceeded );
		}
		Entry& e = findOrInsertEntry( elementId );
		if ( e.addedDots.size() >= static_cast<size_t>( maxTagsPerElement_ ) ) {
			return rsErr<CrdtDot>( RollbackStreamingError::CapacityExceeded );
		}
		const CrdtDot dot{ replicaId, ++replicaSeq_[replicaId] };
		insertDotSortedUnique( e.addedDots, dot );
		return rsOk<CrdtDot>( dot );
	}

	void remove( uint64_t elementId ) {
		Entry* e = findEntry( elementId );
		if ( e == nullptr ) {
			return;
		}
		unionDotsInPlace( e->removedDots, e->addedDots );
	}

	[[nodiscard]] bool contains( uint64_t elementId ) const noexcept {
		const Entry* e = findEntry( elementId );
		if ( e == nullptr ) {
			return false;
		}
		for ( const CrdtDot& dot : e->addedDots ) {
			if ( !std::binary_search( e->removedDots.begin(), e->removedDots.end(), dot ) ) {
				return true;
			}
		}
		return false;
	}

	void activeElements( std::vector<uint64_t>& out ) const {
		out.clear();
		for ( const Entry& e : entries_ ) {
			for ( const CrdtDot& dot : e.addedDots ) {
				if ( !std::binary_search( e.removedDots.begin(), e.removedDots.end(), dot ) ) {
					out.push_back( e.elementId );
					break;
				}
			}
		}
	}

	void merge( const OrSet& other ) {
		const size_t newRepSize = std::max( replicaSeq_.size(), other.replicaSeq_.size() );
		if ( replicaSeq_.size() < newRepSize ) {
			replicaSeq_.resize( newRepSize, 0ull );
			maxReplicas_ = static_cast<uint32_t>( newRepSize );
		}
		for ( size_t i = 0u; i < other.replicaSeq_.size(); ++i ) {
			replicaSeq_[i] = std::max( replicaSeq_[i], other.replicaSeq_[i] );
		}
		maxTagsPerElement_ = std::max( maxTagsPerElement_, other.maxTagsPerElement_ );

		for ( const Entry& otherEntry : other.entries_ ) {
			Entry& dst = findOrInsertEntry( otherEntry.elementId );
			unionDotsInPlace( dst.addedDots, otherEntry.addedDots );
			unionDotsInPlace( dst.removedDots, otherEntry.removedDots );
		}
	}

	[[nodiscard]] static OrSet merged( const OrSet& a, const OrSet& b ) {
		OrSet out = a;
		out.merge( b );
		return out;
	}

	[[nodiscard]] const std::vector<Entry>& entries() const noexcept { return entries_; }

	[[nodiscard]] bool operator==( const OrSet& rhs ) const noexcept {
		if ( entries_ != rhs.entries_ ) {
			return false;
		}
		const size_t n = std::max( replicaSeq_.size(), rhs.replicaSeq_.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			const uint64_t l = ( i < replicaSeq_.size() ) ? replicaSeq_[i] : 0ull;
			const uint64_t r = ( i < rhs.replicaSeq_.size() ) ? rhs.replicaSeq_[i] : 0ull;
			if ( l != r ) {
				return false;
			}
		}
		return true;
	}
};

class CrdtCloudSaveDocument {
	template <class T> struct Keyed {
		std::string key{};
		T value{};

		[[nodiscard]] bool operator==( const Keyed& ) const noexcept = default;
	};

	RollbackNetcodeCloudAndPortalStreamingConfig::CrdtUgcConfig cfg_{};
	bool enabled_ = true;
	std::vector<Keyed<LwwElementRegister<int64_t>>> intRegisters_{};
	std::vector<Keyed<LwwElementRegister<std::string>>> stringRegisters_{};
	std::vector<Keyed<PnCounter>> counters_{};
	std::vector<Keyed<OrSet>> sets_{};

	[[nodiscard]] size_t totalKeyCount() const noexcept {
		return intRegisters_.size() + stringRegisters_.size() + counters_.size() + sets_.size();
	}

	template <class T> static T* findByKey( std::vector<Keyed<T>>& vec, std::string_view key ) noexcept {
		auto it = std::lower_bound(
			vec.begin(), vec.end(), key,
			[]( const Keyed<T>& item, std::string_view k ) noexcept { return item.key < k; } );
		return ( it != vec.end() && it->key == key ) ? &it->value : nullptr;
	}

	template <class T>
	static const T* findByKey( const std::vector<Keyed<T>>& vec, std::string_view key ) noexcept {
		auto it = std::lower_bound(
			vec.begin(), vec.end(), key,
			[]( const Keyed<T>& item, std::string_view k ) noexcept { return item.key < k; } );
		return ( it != vec.end() && it->key == key ) ? &it->value : nullptr;
	}

	template <class T, class MakeFn>
	RollbackStreamResult<T*> getOrCreate( std::vector<Keyed<T>>& vec, std::string_view key,
										  MakeFn&& makeDefault ) {
		if ( !enabled_ ) {
			return rsErr<T*>( RollbackStreamingError::Disabled );
		}
		if ( key.empty() ) {
			return rsErr<T*>( RollbackStreamingError::InvalidArgument );
		}
		auto it = std::lower_bound(
			vec.begin(), vec.end(), key,
			[]( const Keyed<T>& item, std::string_view k ) noexcept { return item.key < k; } );
		if ( it != vec.end() && it->key == key ) {
			return rsOk<T*>( &it->value );
		}
		if ( totalKeyCount() >= static_cast<size_t>( cfg_.maxCrdtKeys ) ) {
			return rsErr<T*>( RollbackStreamingError::CapacityExceeded );
		}
		auto inserted = vec.insert( it, Keyed<T>{ std::string( key ), makeDefault() } );
		return rsOk<T*>( &inserted->value );
	}

	template <class T> void mergeKeyedMap( std::vector<Keyed<T>>& dst, const std::vector<Keyed<T>>& src ) {
		for ( const Keyed<T>& item : src ) {
			auto it = std::lower_bound(
				dst.begin(), dst.end(), item.key,
				[]( const Keyed<T>& existing, const std::string& k ) noexcept { return existing.key < k; } );
			if ( it != dst.end() && it->key == item.key ) {
				it->value.merge( item.value );
			} else if ( totalKeyCount() < static_cast<size_t>( cfg_.maxCrdtKeys ) ) {
				dst.insert( it, item );
			}
		}
	}

public:
	void initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) {
		cfg_ = cfg.crdtUgc;
		enabled_ = cfg.enabled;
		intRegisters_.clear();
		stringRegisters_.clear();
		counters_.clear();
		sets_.clear();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	setIntRegister( std::string_view key, int64_t value, uint64_t timestamp, uint32_t replicaId ) {
		if ( replicaId >= cfg_.maxReplicas ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		auto res = getOrCreate( intRegisters_, key, []() { return LwwElementRegister<int64_t>{}; } );
		if ( !res ) {
			return rsErrUnit( res.error() );
		}
		res.value()->assign( value, timestamp, replicaId );
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	setStringRegister( std::string_view key, std::string value, uint64_t timestamp, uint32_t replicaId ) {
		if ( replicaId >= cfg_.maxReplicas ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		auto res = getOrCreate( stringRegisters_, key, []() { return LwwElementRegister<std::string>{}; } );
		if ( !res ) {
			return rsErrUnit( res.error() );
		}
		res.value()->assign( std::move( value ), timestamp, replicaId );
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	incrementCounter( std::string_view key, uint32_t replicaId, uint64_t delta ) {
		auto res = getOrCreate( counters_, key, [&]() { return PnCounter( cfg_.maxReplicas ); } );
		if ( !res ) {
			return rsErrUnit( res.error() );
		}
		return res.value()->increment( replicaId, delta );
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	decrementCounter( std::string_view key, uint32_t replicaId, uint64_t delta ) {
		auto res = getOrCreate( counters_, key, [&]() { return PnCounter( cfg_.maxReplicas ); } );
		if ( !res ) {
			return rsErrUnit( res.error() );
		}
		return res.value()->decrement( replicaId, delta );
	}

	[[nodiscard]] RollbackStreamResult<CrdtDot> addToSet( std::string_view key, uint64_t elementId,
														  uint32_t replicaId ) {
		auto res =
			getOrCreate( sets_, key, [&]() { return OrSet( cfg_.maxReplicas, cfg_.maxOrSetTagsPerElement ); } );
		if ( !res ) {
			return rsErr<CrdtDot>( res.error() );
		}
		return res.value()->add( elementId, replicaId );
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> removeFromSet( std::string_view key,
																		uint64_t elementId ) {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		OrSet* setPtr = findByKey( sets_, key );
		if ( setPtr != nullptr ) {
			setPtr->remove( elementId );
		}
		return rsOkUnit();
	}

	void merge( const CrdtCloudSaveDocument& other ) {
		if ( !enabled_ ) {
			return;
		}
		mergeKeyedMap( intRegisters_, other.intRegisters_ );
		mergeKeyedMap( stringRegisters_, other.stringRegisters_ );
		mergeKeyedMap( counters_, other.counters_ );
		mergeKeyedMap( sets_, other.sets_ );
	}

	[[nodiscard]] static CrdtCloudSaveDocument merged( const CrdtCloudSaveDocument& a,
													   const CrdtCloudSaveDocument& b ) {
		CrdtCloudSaveDocument out = a;
		out.merge( b );
		return out;
	}

	[[nodiscard]] const LwwElementRegister<int64_t>* getIntRegister( std::string_view key ) const noexcept {
		return findByKey( intRegisters_, key );
	}

	[[nodiscard]] const LwwElementRegister<std::string>*
	getStringRegister( std::string_view key ) const noexcept {
		return findByKey( stringRegisters_, key );
	}

	[[nodiscard]] const PnCounter* getCounter( std::string_view key ) const noexcept {
		return findByKey( counters_, key );
	}

	[[nodiscard]] const OrSet* getSet( std::string_view key ) const noexcept { return findByKey( sets_, key ); }

	[[nodiscard]] Sha256Digest stateDigest() const noexcept {
		crypto_rs::Sha256Hasher h;
		h.updateU32Le( static_cast<uint32_t>( intRegisters_.size() ) );
		for ( const auto& item : intRegisters_ ) {
			h.updateU32Le( static_cast<uint32_t>( item.key.size() ) );
			h.updateString( item.key );
			h.updateU32Le( item.value.hasValue() ? 1u : 0u );
			h.updateU64Le( static_cast<uint64_t>( item.value.value() ) );
			h.updateU64Le( item.value.timestamp() );
			h.updateU32Le( item.value.replicaId() );
		}
		h.updateU32Le( static_cast<uint32_t>( stringRegisters_.size() ) );
		for ( const auto& item : stringRegisters_ ) {
			h.updateU32Le( static_cast<uint32_t>( item.key.size() ) );
			h.updateString( item.key );
			h.updateU32Le( item.value.hasValue() ? 1u : 0u );
			h.updateU32Le( static_cast<uint32_t>( item.value.value().size() ) );
			h.updateString( item.value.value() );
			h.updateU64Le( item.value.timestamp() );
			h.updateU32Le( item.value.replicaId() );
		}
		h.updateU32Le( static_cast<uint32_t>( counters_.size() ) );
		for ( const auto& item : counters_ ) {
			h.updateU32Le( static_cast<uint32_t>( item.key.size() ) );
			h.updateString( item.key );
			const auto pSlots = item.value.positiveSlots();
			const auto nSlots = item.value.negativeSlots();
			size_t activeSlots = pSlots.size();
			while ( activeSlots > 0u && pSlots[activeSlots - 1u] == 0ull && nSlots[activeSlots - 1u] == 0ull ) {
				--activeSlots;
			}
			h.updateU32Le( static_cast<uint32_t>( activeSlots ) );
			for ( size_t i = 0u; i < activeSlots; ++i ) {
				h.updateU64Le( pSlots[i] );
				h.updateU64Le( nSlots[i] );
			}
		}
		h.updateU32Le( static_cast<uint32_t>( sets_.size() ) );
		for ( const auto& item : sets_ ) {
			h.updateU32Le( static_cast<uint32_t>( item.key.size() ) );
			h.updateString( item.key );
			h.updateU32Le( static_cast<uint32_t>( item.value.entries().size() ) );
			for ( const OrSet::Entry& e : item.value.entries() ) {
				h.updateU64Le( e.elementId );
				h.updateU32Le( static_cast<uint32_t>( e.addedDots.size() ) );
				for ( const CrdtDot& d : e.addedDots ) {
					h.updateU32Le( d.replicaId );
					h.updateU64Le( d.sequence );
				}
				h.updateU32Le( static_cast<uint32_t>( e.removedDots.size() ) );
				for ( const CrdtDot& d : e.removedDots ) {
					h.updateU32Le( d.replicaId );
					h.updateU64Le( d.sequence );
				}
			}
		}
		return h.finalize();
	}

	[[nodiscard]] bool operator==( const CrdtCloudSaveDocument& rhs ) const noexcept {
		return intRegisters_ == rhs.intRegisters_ && stringRegisters_ == rhs.stringRegisters_ &&
			   counters_ == rhs.counters_ && sets_ == rhs.sets_;
	}
};

struct UgcAssetBlobEntry {
	std::string relativePath{};
	uint64_t byteSize = 0ull;
	Sha256Digest expectedSha256{};
};

struct UgcModDependency {
	std::string modId{};
	SemVerConstraint versionRange{};
};

struct UgcModManifest {
	std::string modId{};
	SemVer version{};
	std::string authorId{};
	std::vector<UgcAssetBlobEntry> blobs{};
	std::vector<UgcModDependency> dependencies{};
	std::vector<std::string> conflictsWith{};
	Sha256Digest signatureHmacSha256{};
};

struct UgcVerificationReport {
	bool valid = false;
	RollbackStreamingError error = RollbackStreamingError::None;
	std::string offendingModId{};
	std::string detail{};
	std::vector<std::string> resolvedLoadOrder{};
};

class UgcModManifestVerifier {
	RollbackNetcodeCloudAndPortalStreamingConfig::CrdtUgcConfig cfg_{};
	bool enabled_ = true;

public:
	void initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg ) noexcept {
		cfg_ = cfg.crdtUgc;
		enabled_ = cfg.enabled;
	}

	[[nodiscard]] static Sha256Digest computeManifestPayloadHash( const UgcModManifest& m ) {
		crypto_rs::Sha256Hasher h;
		h.updateU32Le( kUgcManifestMagic );
		h.updateU32Le( static_cast<uint32_t>( m.modId.size() ) );
		h.updateString( m.modId );
		h.updateU32Le( m.version.major );
		h.updateU32Le( m.version.minor );
		h.updateU32Le( m.version.patch );
		h.updateU32Le( static_cast<uint32_t>( m.authorId.size() ) );
		h.updateString( m.authorId );

		std::vector<size_t> blobOrder( m.blobs.size() );
		for ( size_t i = 0u; i < blobOrder.size(); ++i ) {
			blobOrder[i] = i;
		}
		std::sort( blobOrder.begin(), blobOrder.end(),
				   [&]( size_t a, size_t b ) { return m.blobs[a].relativePath < m.blobs[b].relativePath; } );
		h.updateU32Le( static_cast<uint32_t>( blobOrder.size() ) );
		for ( const size_t idx : blobOrder ) {
			const UgcAssetBlobEntry& blob = m.blobs[idx];
			h.updateU32Le( static_cast<uint32_t>( blob.relativePath.size() ) );
			h.updateString( blob.relativePath );
			h.updateU64Le( blob.byteSize );
			h.update( blob.expectedSha256.bytes );
		}

		std::vector<size_t> depOrder( m.dependencies.size() );
		for ( size_t i = 0u; i < depOrder.size(); ++i ) {
			depOrder[i] = i;
		}
		std::sort( depOrder.begin(), depOrder.end(),
				   [&]( size_t a, size_t b ) { return m.dependencies[a].modId < m.dependencies[b].modId; } );
		h.updateU32Le( static_cast<uint32_t>( depOrder.size() ) );
		for ( const size_t idx : depOrder ) {
			const UgcModDependency& dep = m.dependencies[idx];
			h.updateU32Le( static_cast<uint32_t>( dep.modId.size() ) );
			h.updateString( dep.modId );
			h.updateU32Le( dep.versionRange.minInclusive.major );
			h.updateU32Le( dep.versionRange.minInclusive.minor );
			h.updateU32Le( dep.versionRange.minInclusive.patch );
			h.updateU32Le( dep.versionRange.hasMaxExclusive ? 1u : 0u );
			h.updateU32Le( dep.versionRange.maxExclusive.major );
			h.updateU32Le( dep.versionRange.maxExclusive.minor );
			h.updateU32Le( dep.versionRange.maxExclusive.patch );
		}

		std::vector<std::string_view> conflicts;
		conflicts.reserve( m.conflictsWith.size() );
		for ( const std::string& c : m.conflictsWith ) {
			conflicts.push_back( c );
		}
		std::sort( conflicts.begin(), conflicts.end() );
		h.updateU32Le( static_cast<uint32_t>( conflicts.size() ) );
		for ( const std::string_view c : conflicts ) {
			h.updateU32Le( static_cast<uint32_t>( c.size() ) );
			h.updateString( c );
		}
		return h.finalize();
	}

	[[nodiscard]] static Sha256Digest signManifest( const UgcModManifest& m,
													std::span<const uint8_t> secretKey ) {
		const Sha256Digest payloadHash = computeManifestPayloadHash( m );
		return crypto_rs::hmacSha256( secretKey, payloadHash.bytes );
	}

	template <class BlobLookupFn>
	[[nodiscard]] UgcVerificationReport verifyModPack( std::span<const UgcModManifest> manifests,
													   BlobLookupFn&& blobLookup,
													   std::span<const uint8_t> trustedKey ) const {
		UgcVerificationReport rep{};
		if ( !enabled_ ) {
			rep.error = RollbackStreamingError::Disabled;
			rep.detail = "UGC verifier disabled by config";
			return rep;
		}
		if ( manifests.size() > static_cast<size_t>( cfg_.maxUgcMods ) ) {
			rep.error = RollbackStreamingError::CapacityExceeded;
			rep.detail = "mod pack exceeds max_ugc_mods";
			return rep;
		}

		// 1. Validate uniqueness, structural limits, signatures, and content-addressed blob SHA-256 digests.
		std::vector<std::pair<std::string_view, size_t>> idIndex;
		idIndex.reserve( manifests.size() );
		for ( size_t i = 0u; i < manifests.size(); ++i ) {
			const UgcModManifest& m = manifests[i];
			if ( m.modId.empty() ) {
				rep.error = RollbackStreamingError::InvalidArgument;
				rep.detail = "empty mod_id";
				return rep;
			}
			if ( m.dependencies.size() > static_cast<size_t>( cfg_.maxDependenciesPerMod ) ||
				 m.conflictsWith.size() > static_cast<size_t>( cfg_.maxConflictsPerMod ) ) {
				rep.error = RollbackStreamingError::CapacityExceeded;
				rep.offendingModId = m.modId;
				rep.detail = "mod exceeds configured dependency or conflict limit";
				return rep;
			}
			idIndex.emplace_back( m.modId, i );
		}
		std::sort( idIndex.begin(), idIndex.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );
		for ( size_t i = 1u; i < idIndex.size(); ++i ) {
			if ( idIndex[i].first == idIndex[i - 1u].first ) {
				rep.error = RollbackStreamingError::DuplicateIdentifier;
				rep.offendingModId = std::string( idIndex[i].first );
				rep.detail = "duplicate mod_id in pack";
				return rep;
			}
		}

		auto findModIndex = [&]( std::string_view modId ) -> std::optional<size_t> {
			auto it =
				std::lower_bound( idIndex.begin(), idIndex.end(), modId,
								  []( const auto& entry, std::string_view id ) { return entry.first < id; } );
			if ( it != idIndex.end() && it->first == modId ) {
				return it->second;
			}
			return std::nullopt;
		};

		for ( const UgcModManifest& m : manifests ) {
			if ( cfg_.requireManifestSignature ) {
				const Sha256Digest expectedSig = signManifest( m, trustedKey );
				if ( !expectedSig.constantTimeEquals( m.signatureHmacSha256 ) ) {
					rep.error = RollbackStreamingError::SignatureMismatch;
					rep.offendingModId = m.modId;
					rep.detail = "HMAC-SHA256 manifest signature verification failed";
					return rep;
				}
			}

			for ( const UgcAssetBlobEntry& blob : m.blobs ) {
				const std::optional<std::span<const uint8_t>> rawOpt = blobLookup( m.modId, blob.relativePath );
				if ( !rawOpt.has_value() || static_cast<uint64_t>( rawOpt->size() ) != blob.byteSize ) {
					rep.error = RollbackStreamingError::HashMismatch;
					rep.offendingModId = m.modId;
					rep.detail = "missing or size-mismatched content blob: " + blob.relativePath;
					return rep;
				}
				const Sha256Digest actual = crypto_rs::sha256( *rawOpt );
				if ( !actual.constantTimeEquals( blob.expectedSha256 ) ) {
					rep.error = RollbackStreamingError::HashMismatch;
					rep.offendingModId = m.modId;
					rep.detail = "SHA-256 content mismatch on blob: " + blob.relativePath;
					return rep;
				}
			}
		}

		// 2. Check dependencies, SemVer constraints, conflicts, and build deterministic DAG.
		const size_t n = manifests.size();
		std::vector<std::vector<size_t>> dependents( n );
		std::vector<uint32_t> inDegree( n, 0u );

		for ( size_t i = 0u; i < n; ++i ) {
			const UgcModManifest& m = manifests[i];
			for ( const std::string& conflictId : m.conflictsWith ) {
				if ( findModIndex( conflictId ).has_value() ) {
					rep.error = RollbackStreamingError::ModConflict;
					rep.offendingModId = m.modId;
					rep.detail = "explicit conflict with present mod: " + conflictId;
					return rep;
				}
			}

			for ( const UgcModDependency& dep : m.dependencies ) {
				const auto depIdxOpt = findModIndex( dep.modId );
				if ( !depIdxOpt.has_value() ) {
					rep.error = RollbackStreamingError::MissingDependency;
					rep.offendingModId = m.modId;
					rep.detail = "missing required dependency: " + dep.modId;
					return rep;
				}
				const size_t depIdx = *depIdxOpt;
				if ( depIdx == i ) {
					rep.error = RollbackStreamingError::DependencyCycle;
					rep.offendingModId = m.modId;
					rep.detail = "self-referential dependency cycle";
					return rep;
				}
				if ( cfg_.enforceStrictSemver && !dep.versionRange.satisfiedBy( manifests[depIdx].version ) ) {
					rep.error = RollbackStreamingError::VersionMismatch;
					rep.offendingModId = m.modId;
					rep.detail = "dependency version out of SemVer range: " + dep.modId;
					return rep;
				}
				dependents[depIdx].push_back( i );
				++inDegree[i];
			}
		}

		// 3. Deterministic Kahn topological sort with lexicographic tie-breaking on modId.
		std::vector<size_t> ready;
		ready.reserve( n );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( inDegree[i] == 0u ) {
				ready.push_back( i );
			}
		}
		auto byModIdAsc = [&]( size_t a, size_t b ) { return manifests[a].modId < manifests[b].modId; };

		rep.resolvedLoadOrder.reserve( n );
		while ( !ready.empty() ) {
			std::sort( ready.begin(), ready.end(), byModIdAsc );
			const size_t cur = ready.front();
			ready.erase( ready.begin() );
			rep.resolvedLoadOrder.push_back( manifests[cur].modId );
			for ( const size_t next : dependents[cur] ) {
				--inDegree[next];
				if ( inDegree[next] == 0u ) {
					ready.push_back( next );
				}
			}
		}

		if ( rep.resolvedLoadOrder.size() != n ) {
			rep.resolvedLoadOrder.clear();
			rep.error = RollbackStreamingError::DependencyCycle;
			for ( size_t i = 0u; i < n; ++i ) {
				if ( inDegree[i] > 0u ) {
					rep.offendingModId = manifests[i].modId;
					break;
				}
			}
			rep.detail = "cyclic dependency graph detected";
			return rep;
		}

		rep.valid = true;
		rep.error = RollbackStreamingError::None;
		return rep;
	}
};

// 4. CDN Chunk Prefetch Planner & Seamless Atomic Double-Buffered Portal World-Swap Streaming

class CdnPortalWorldStreamer {
	struct ChunkRecord {
		WorldChunkDescriptor desc{};
		ChunkResidencyState state = ChunkResidencyState::Unloaded;
		uint32_t retryCount = 0u;
		uint64_t uniqueReceivedBytes = 0ull;
		uint64_t lastTouchTick = 0ull;
		uint64_t plannedGen = 0ull;
		uint32_t plannedScratchIdx = 0u;
		float lastPriority = 0.0f;
		std::vector<uint8_t> cacheBytes{};
		std::vector<uint8_t> receivedByteFlags{};
	};

	struct PortalRecord {
		PortalDescriptor desc{};
		PortalSwapState swapState = PortalSwapState::Idle;
		uint32_t destChunkOffset = 0u;
		uint32_t destChunkCount = 0u;
	};

	struct WorldBufferSlot {
		uint32_t worldId = 0u;
		uint32_t residentChunkCount = 0u;
		uint64_t generation = 0ull;
	};

	struct PrefetchCandidate {
		size_t chunkIndex = 0u;
		float priority = 0.0f;
		bool portalDestination = false;
	};

	RollbackNetcodeCloudAndPortalStreamingConfig::PortalStreamingConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint64_t planTick_ = 0ull;
	uint64_t cachedBytesUsed_ = 0ull;
	uint64_t swapGeneration_ = 0ull;
	double lastCommitTimeSec_ = 0.0;
	uint32_t stagedPortalId_ = kInvalidPortalId;

	std::array<WorldBufferSlot, 2> worldBuffers_{};
	std::atomic<uint32_t> activeBufferIndex_{ 0u };

	std::vector<ChunkRecord> chunks_{};
	std::vector<PortalRecord> portals_{};
	std::vector<uint64_t> portalDestChunkIds_{};
	std::vector<PrefetchCandidate> prefetchScratch_{};

	[[nodiscard]] std::optional<size_t> findChunkIndex( uint64_t chunkId ) const noexcept {
		for ( size_t i = 0u; i < chunks_.size(); ++i ) {
			if ( chunks_[i].desc.chunkId == chunkId ) {
				return i;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<size_t> findPortalIndex( uint32_t portalId ) const noexcept {
		for ( size_t i = 0u; i < portals_.size(); ++i ) {
			if ( portals_[i].desc.portalId == portalId ) {
				return i;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] bool isProtectedDestinationChunk( uint64_t chunkId ) const noexcept {
		for ( const PortalRecord& p : portals_ ) {
			if ( p.swapState == PortalSwapState::Preloading || p.swapState == PortalSwapState::ReadyToCommit ) {
				for ( uint32_t i = 0u; i < p.destChunkCount; ++i ) {
					if ( portalDestChunkIds_[p.destChunkOffset + i] == chunkId ) {
						return true;
					}
				}
			}
		}
		return false;
	}

	[[nodiscard]] static uint64_t bitsetBytesFor( uint64_t totalBytes ) noexcept {
		return ( totalBytes >> 3u ) + ( ( totalBytes & 7ull ) != 0ull ? 1ull : 0ull );
	}

	[[nodiscard]] static bool chunkFootprintBytes( uint64_t totalBytes, uint64_t& outBytes ) noexcept {
		const uint64_t flagBytes = bitsetBytesFor( totalBytes );
		if ( totalBytes > std::numeric_limits<uint64_t>::max() - flagBytes ) {
			return false;
		}
		outBytes = totalBytes + flagBytes;
		return true;
	}

	[[nodiscard]] static bool isByteReceived( const ChunkRecord& rec, uint64_t byteIdx ) noexcept {
		const size_t idx = static_cast<size_t>( byteIdx >> 3u );
		if ( idx >= rec.receivedByteFlags.size() ) {
			return false;
		}
		return ( rec.receivedByteFlags[idx] & static_cast<uint8_t>( 1u << ( byteIdx & 7u ) ) ) != 0u;
	}

	static bool markByteReceived( ChunkRecord& rec, uint64_t byteIdx ) noexcept {
		const size_t idx = static_cast<size_t>( byteIdx >> 3u );
		const uint8_t mask = static_cast<uint8_t>( 1u << ( byteIdx & 7u ) );
		if ( ( rec.receivedByteFlags[idx] & mask ) == 0u ) {
			rec.receivedByteFlags[idx] |= mask;
			return true;
		}
		return false;
	}

	void releaseChunkCache( ChunkRecord& rec ) noexcept {
		const uint64_t released = static_cast<uint64_t>( rec.cacheBytes.size() ) +
								  static_cast<uint64_t>( rec.receivedByteFlags.size() );
		cachedBytesUsed_ = ( released <= cachedBytesUsed_ ) ? ( cachedBytesUsed_ - released ) : 0ull;
		rec.cacheBytes.clear();
		rec.cacheBytes.shrink_to_fit();
		rec.receivedByteFlags.clear();
		rec.receivedByteFlags.shrink_to_fit();
		rec.uniqueReceivedBytes = 0ull;
	}

	[[nodiscard]] bool ensureCacheBudgetFor( size_t targetChunkIdx, uint64_t additionalBytes ) noexcept {
		if ( additionalBytes > cfg_.cacheBudgetBytes ) {
			return false;
		}
		if ( cachedBytesUsed_ <= cfg_.cacheBudgetBytes &&
			 additionalBytes <= ( cfg_.cacheBudgetBytes - cachedBytesUsed_ ) ) {
			return true;
		}
		while ( cachedBytesUsed_ > cfg_.cacheBudgetBytes ||
				additionalBytes > ( cfg_.cacheBudgetBytes - cachedBytesUsed_ ) ) {
			size_t victimIdx = chunks_.size();
			uint64_t oldestTouch = std::numeric_limits<uint64_t>::max();
			for ( size_t i = 0u; i < chunks_.size(); ++i ) {
				if ( i == targetChunkIdx ||
					 ( chunks_[i].cacheBytes.empty() && chunks_[i].receivedByteFlags.empty() ) ) {
					continue;
				}
				if ( isProtectedDestinationChunk( chunks_[i].desc.chunkId ) ) {
					continue;
				}
				if ( chunks_[i].lastTouchTick < oldestTouch ) {
					oldestTouch = chunks_[i].lastTouchTick;
					victimIdx = i;
				}
			}
			if ( victimIdx == chunks_.size() ) {
				return false;
			}
			releaseChunkCache( chunks_[victimIdx] );
			chunks_[victimIdx].state = ChunkResidencyState::Unloaded;
		}
		return true;
	}

	[[nodiscard]] HttpByteRange nextMissingRange( const ChunkRecord& rec ) const noexcept {
		const uint64_t total = rec.desc.totalBytes;
		uint64_t offset = 0ull;
		if ( !rec.receivedByteFlags.empty() ) {
			while ( offset < total && ( offset & 7ull ) == 0ull && ( offset + 8ull ) <= total &&
					rec.receivedByteFlags[static_cast<size_t>( offset >> 3u )] == 0xFFu ) {
				offset += 8ull;
			}
			while ( offset < total && isByteReceived( rec, offset ) ) {
				++offset;
			}
		}
		if ( offset >= total ) {
			return HttpByteRange{};
		}
		const uint64_t remaining = total - offset;
		const uint64_t sliceLen =
			std::min<uint64_t>( remaining, static_cast<uint64_t>( cfg_.httpChunkRangeBytes ) );
		return HttpByteRange{ offset, sliceLen, total };
	}

	[[nodiscard]] uint32_t countResidentDestChunks( const PortalRecord& p ) const noexcept {
		uint32_t resident = 0u;
		for ( uint32_t i = 0u; i < p.destChunkCount; ++i ) {
			const auto cIdxOpt = findChunkIndex( portalDestChunkIds_[p.destChunkOffset + i] );
			if ( cIdxOpt.has_value() && chunks_[*cIdxOpt].state == ChunkResidencyState::VerifiedResident ) {
				++resident;
			}
		}
		return resident;
	}

public:
	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	initialize( const RollbackNetcodeCloudAndPortalStreamingConfig& cfg, uint32_t initialWorldId ) {
		cfg_ = cfg.portalStreaming;
		enabled_ = cfg.enabled;
		initialized_ = false;
		planTick_ = 0ull;
		cachedBytesUsed_ = 0ull;
		swapGeneration_ = 0ull;
		lastCommitTimeSec_ = 0.0;
		stagedPortalId_ = kInvalidPortalId;
		activeBufferIndex_.store( 0u, std::memory_order_release );
		worldBuffers_[0] = WorldBufferSlot{ initialWorldId, 0u, 0ull };
		worldBuffers_[1] = WorldBufferSlot{ 0u, 0u, 0ull };
		chunks_.clear();
		portals_.clear();
		portalDestChunkIds_.clear();
		prefetchScratch_.clear();

		if ( !enabled_ ) {
			return rsOkUnit();
		}
		if ( cfg_.maxChunks == 0u || cfg_.maxPortals == 0u || cfg_.maxPrefetchQueue == 0u ||
			 cfg_.httpChunkRangeBytes == 0u ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}

		chunks_.reserve( cfg_.maxChunks );
		portals_.reserve( cfg_.maxPortals );
		prefetchScratch_.reserve( cfg_.maxChunks );
		initialized_ = true;
		return rsOkUnit();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint64_t cachedBytesUsed() const noexcept { return cachedBytesUsed_; }

	[[nodiscard]] uint32_t activeWorldId() const noexcept {
		return worldBuffers_[activeBufferIndex_.load( std::memory_order_acquire )].worldId;
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> registerChunk( const WorldChunkDescriptor& desc ) {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( desc.chunkId == kInvalidChunkId || desc.totalBytes == 0ull ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( !rsIsFinite( desc.centerM ) || !rsIsFinite( desc.radiusM ) || desc.radiusM <= 0.0f ) {
			return rsErrUnit( RollbackStreamingError::NonFiniteInput );
		}
		if ( findChunkIndex( desc.chunkId ).has_value() ) {
			return rsErrUnit( RollbackStreamingError::DuplicateIdentifier );
		}
		if ( chunks_.size() >= static_cast<size_t>( cfg_.maxChunks ) ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		ChunkRecord rec{};
		rec.desc = desc;
		rec.state = ChunkResidencyState::Unloaded;
		chunks_.push_back( std::move( rec ) );
		return rsOkUnit();
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit>
	registerPortal( const PortalDescriptor& desc, std::span<const uint64_t> destinationChunkIds ) {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		if ( desc.portalId == kInvalidPortalId || desc.sourceWorldId == desc.destinationWorldId ||
			 destinationChunkIds.empty() ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		if ( !rsIsFinite( desc.entryPositionM ) || !rsIsFinite( desc.entryNormal ) ||
			 !rsIsFinite( desc.triggerRadiusM ) || !rsIsFinite( desc.destinationSpawnM ) ||
			 desc.triggerRadiusM <= 0.0f ) {
			return rsErrUnit( RollbackStreamingError::NonFiniteInput );
		}
		if ( findPortalIndex( desc.portalId ).has_value() ) {
			return rsErrUnit( RollbackStreamingError::DuplicateIdentifier );
		}
		if ( portals_.size() >= static_cast<size_t>( cfg_.maxPortals ) ) {
			return rsErrUnit( RollbackStreamingError::CapacityExceeded );
		}
		for ( const uint64_t cid : destinationChunkIds ) {
			const auto cIdxOpt = findChunkIndex( cid );
			if ( !cIdxOpt.has_value() || chunks_[*cIdxOpt].desc.worldId != desc.destinationWorldId ) {
				return rsErrUnit( RollbackStreamingError::ChunkNotFound );
			}
		}

		PortalRecord rec{};
		rec.desc = desc;
		rec.swapState = PortalSwapState::Idle;
		rec.destChunkOffset = static_cast<uint32_t>( portalDestChunkIds_.size() );
		rec.destChunkCount = static_cast<uint32_t>( destinationChunkIds.size() );
		for ( const uint64_t cid : destinationChunkIds ) {
			portalDestChunkIds_.push_back( cid );
		}
		portals_.push_back( rec );
		return rsOkUnit();
	}

	[[nodiscard]] ChunkResidencyState chunkState( uint64_t chunkId ) const noexcept {
		const auto idxOpt = findChunkIndex( chunkId );
		return idxOpt.has_value() ? chunks_[*idxOpt].state : ChunkResidencyState::Unloaded;
	}

	[[nodiscard]] RollbackStreamResult<uint32_t>
	planPrefetch( const RsVec3f& viewerPos, const RsVec3f& viewerVel,
				  std::span<CdnChunkFetchRequest> outRequests ) noexcept {
		if ( !enabled_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<uint32_t>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( viewerPos ) || !rsIsFinite( viewerVel ) ) {
			return rsErr<uint32_t>( RollbackStreamingError::NonFiniteInput );
		}

		++planTick_;
		prefetchScratch_.clear();

		const uint32_t curWorld = activeWorldId();
		const float speed = rsLength3( viewerVel );
		const RsVec3f velDir = rsNormalizeOrZero( viewerVel );
		const RsVec3f lookaheadPos = viewerPos + viewerVel * cfg_.velocityLookaheadSec;
		const float coneReach = cfg_.velocityConeRadiusM + speed * cfg_.velocityLookaheadSec;

		auto addOrBoostCandidate = [&]( size_t chunkIdx, float priority, bool isPortalDest ) noexcept {
			ChunkRecord& c = chunks_[chunkIdx];
			if ( c.plannedGen == planTick_ ) {
				PrefetchCandidate& existing = prefetchScratch_[c.plannedScratchIdx];
				existing.priority = std::max( existing.priority, priority );
				existing.portalDestination = existing.portalDestination || isPortalDest;
				return;
			}
			c.plannedGen = planTick_;
			c.plannedScratchIdx = static_cast<uint32_t>( prefetchScratch_.size() );
			prefetchScratch_.push_back( PrefetchCandidate{ chunkIdx, priority, isPortalDest } );
		};

		// 1. Evaluate active-world portals for destination preload priority.
		for ( PortalRecord& portal : portals_ ) {
			if ( portal.desc.sourceWorldId != curWorld ) {
				continue;
			}
			const float distNow = rsLength3( portal.desc.entryPositionM - viewerPos );
			const float distLookahead = rsLength3( portal.desc.entryPositionM - lookaheadPos );
			const float minDist = std::min( distNow, distLookahead );
			if ( minDist <= cfg_.portalPreloadDistanceM ) {
				if ( portal.swapState == PortalSwapState::Idle ||
					 portal.swapState == PortalSwapState::Aborted ) {
					portal.swapState = PortalSwapState::Preloading;
				}
				const float proximity =
					1.0f / ( 1.0f + minDist / std::max( cfg_.portalPreloadDistanceM, 1.0f ) );
				const float portalPrio = cfg_.portalPriorityBoost * ( 1.0f + proximity );
				for ( uint32_t i = 0u; i < portal.destChunkCount; ++i ) {
					const auto cIdxOpt = findChunkIndex( portalDestChunkIds_[portal.destChunkOffset + i] );
					if ( !cIdxOpt.has_value() ) {
						continue;
					}
					ChunkRecord& chunk = chunks_[*cIdxOpt];
					chunk.lastTouchTick = planTick_;
					if ( chunk.state == ChunkResidencyState::VerifiedResident ) {
						continue;
					}
					if ( chunk.state == ChunkResidencyState::Failed &&
						 chunk.retryCount >= cfg_.maxChunkRetries ) {
						continue;
					}
					addOrBoostCandidate( *cIdxOpt, portalPrio, true );
				}
			}
		}

		// 2. Evaluate active-world chunks inside proximity sphere or forward velocity cone.
		for ( size_t i = 0u; i < chunks_.size(); ++i ) {
			ChunkRecord& chunk = chunks_[i];
			if ( chunk.desc.worldId != curWorld ) {
				continue;
			}
			if ( chunk.state == ChunkResidencyState::VerifiedResident ) {
				chunk.lastTouchTick = planTick_;
				continue;
			}
			if ( chunk.state == ChunkResidencyState::Failed && chunk.retryCount >= cfg_.maxChunkRetries ) {
				continue;
			}

			const RsVec3f toChunk = chunk.desc.centerM - viewerPos;
			const float dist = rsLength3( toChunk );
			const bool inImmediate = ( dist <= cfg_.velocityConeRadiusM + chunk.desc.radiusM );
			bool inCone = false;
			float alignment = 0.0f;
			if ( speed > kRsDirectionEpsilon && dist <= coneReach + chunk.desc.radiusM ) {
				const RsVec3f dirToChunk = rsNormalizeOrZero( toChunk );
				alignment = rsDot3( dirToChunk, velDir );
				inCone = ( alignment >= cfg_.velocityConeCosHalfAngle );
			}
			if ( !inImmediate && !inCone ) {
				continue;
			}

			const float distWeight = 1.0f / ( 1.0f + dist / std::max( cfg_.velocityConeRadiusM, 1.0f ) );
			const float coneWeight =
				inCone ? ( 1.0f + std::max( 0.0f, alignment ) * ( 1.0f + speed * 0.05f ) ) : 1.0f;
			const float priority = distWeight * coneWeight;
			chunk.lastTouchTick = planTick_;
			chunk.lastPriority = std::isfinite( priority ) ? priority : 0.0f;
			addOrBoostCandidate( i, chunk.lastPriority, false );
		}

		std::sort( prefetchScratch_.begin(), prefetchScratch_.end(),
				   [&]( const PrefetchCandidate& a, const PrefetchCandidate& b ) noexcept {
					   if ( a.priority != b.priority ) {
						   return a.priority > b.priority;
					   }
					   return chunks_[a.chunkIndex].desc.chunkId < chunks_[b.chunkIndex].desc.chunkId;
				   } );

		const uint32_t limit =
			std::min<uint32_t>( static_cast<uint32_t>( outRequests.size() ),
								std::min<uint32_t>( cfg_.maxPrefetchQueue, cfg_.maxConcurrentFetches ) );

		uint32_t emitted = 0u;
		for ( const PrefetchCandidate& cand : prefetchScratch_ ) {
			if ( emitted >= limit ) {
				break;
			}
			ChunkRecord& chunk = chunks_[cand.chunkIndex];
			const HttpByteRange range = nextMissingRange( chunk );
			if ( !range.isValid() ) {
				continue;
			}
			chunk.state = ChunkResidencyState::Queued;
			CdnChunkFetchRequest req{};
			req.chunkId = chunk.desc.chunkId;
			req.worldId = chunk.desc.worldId;
			req.range = range;
			req.priorityScore = cand.priority;
			req.retryAttempt = chunk.retryCount;
			req.portalDestination = cand.portalDestination;
			outRequests[emitted++] = req;
		}
		return rsOk<uint32_t>( emitted );
	}

	[[nodiscard]] RollbackStreamResult<ChunkResidencyState>
	ingestHttpRangeResponse( uint64_t chunkId, const HttpByteRange& range, std::span<const uint8_t> payload ) {
		if ( !enabled_ ) {
			return rsErr<ChunkResidencyState>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<ChunkResidencyState>( RollbackStreamingError::NotInitialized );
		}
		const auto idxOpt = findChunkIndex( chunkId );
		if ( !idxOpt.has_value() ) {
			return rsErr<ChunkResidencyState>( RollbackStreamingError::ChunkNotFound );
		}
		ChunkRecord& chunk = chunks_[*idxOpt];
		if ( chunk.state == ChunkResidencyState::Failed && chunk.retryCount >= cfg_.maxChunkRetries ) {
			return rsErr<ChunkResidencyState>( RollbackStreamingError::RetryBudgetExhausted );
		}
		if ( !range.isValid() || range.totalResourceBytes != chunk.desc.totalBytes ||
			 static_cast<uint64_t>( payload.size() ) != range.lengthBytes ) {
			return rsErr<ChunkResidencyState>( RollbackStreamingError::RangeValidationFailed );
		}

		if ( chunk.state == ChunkResidencyState::VerifiedResident ) {
			chunk.lastTouchTick = ++planTick_;
			return rsOk<ChunkResidencyState>( ChunkResidencyState::VerifiedResident );
		}

		if ( chunk.cacheBytes.empty() ) {
			uint64_t neededBytes = 0ull;
			if ( !chunkFootprintBytes( chunk.desc.totalBytes, neededBytes ) ||
				 neededBytes > static_cast<uint64_t>( std::numeric_limits<size_t>::max() ) ) {
				return rsErr<ChunkResidencyState>( RollbackStreamingError::CacheBudgetExceeded );
			}
			if ( !ensureCacheBudgetFor( *idxOpt, neededBytes ) ) {
				return rsErr<ChunkResidencyState>( RollbackStreamingError::CacheBudgetExceeded );
			}
			const uint64_t bitsetBytes = bitsetBytesFor( chunk.desc.totalBytes );
			chunk.cacheBytes.assign( static_cast<size_t>( chunk.desc.totalBytes ), 0u );
			chunk.receivedByteFlags.assign( static_cast<size_t>( bitsetBytes ), 0u );
			chunk.uniqueReceivedBytes = 0ull;
			cachedBytesUsed_ += neededBytes;
		}

		chunk.state = ChunkResidencyState::Fetching;
		chunk.lastTouchTick = ++planTick_;
		std::memcpy( chunk.cacheBytes.data() + static_cast<size_t>( range.offsetBytes ), payload.data(),
					 payload.size() );
		for ( uint64_t i = 0ull; i < range.lengthBytes; ++i ) {
			if ( markByteReceived( chunk, range.offsetBytes + i ) ) {
				++chunk.uniqueReceivedBytes;
			}
		}

		if ( chunk.uniqueReceivedBytes == chunk.desc.totalBytes ) {
			const Sha256Digest actual = crypto_rs::sha256( chunk.cacheBytes );
			if ( !actual.constantTimeEquals( chunk.desc.expectedSha256 ) ) {
				releaseChunkCache( chunk );
				++chunk.retryCount;
				chunk.state = ChunkResidencyState::Failed;
				return rsErr<ChunkResidencyState>( RollbackStreamingError::HashMismatch );
			}
			// Verification passed: reclaim transient bitset bytes from memory and cache accounting.
			const uint64_t flagBytes = static_cast<uint64_t>( chunk.receivedByteFlags.size() );
			cachedBytesUsed_ = ( flagBytes <= cachedBytesUsed_ ) ? ( cachedBytesUsed_ - flagBytes ) : 0ull;
			chunk.receivedByteFlags.clear();
			chunk.receivedByteFlags.shrink_to_fit();
			chunk.state = ChunkResidencyState::VerifiedResident;
		}
		return rsOk<ChunkResidencyState>( chunk.state );
	}

	[[nodiscard]] RollbackStreamResult<bool> preparePortalSwap( uint32_t portalId ) noexcept {
		if ( !enabled_ ) {
			return rsErr<bool>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<bool>( RollbackStreamingError::NotInitialized );
		}
		const auto pIdxOpt = findPortalIndex( portalId );
		if ( !pIdxOpt.has_value() ) {
			return rsErr<bool>( RollbackStreamingError::InvalidArgument );
		}
		PortalRecord& portal = portals_[*pIdxOpt];
		if ( portal.desc.sourceWorldId != activeWorldId() ) {
			return rsErr<bool>( RollbackStreamingError::InvalidPortalState );
		}

		const uint32_t resident = countResidentDestChunks( portal );
		if ( resident < portal.destChunkCount ) {
			portal.swapState = PortalSwapState::Preloading;
			return rsOk<bool>( false );
		}

		// Stage destination world in the inactive back buffer ready for zero-hitch atomic flip.
		const uint32_t backIdx = 1u - activeBufferIndex_.load( std::memory_order_acquire );
		worldBuffers_[backIdx] =
			WorldBufferSlot{ portal.desc.destinationWorldId, resident, swapGeneration_ + 1ull };
		portal.swapState = PortalSwapState::ReadyToCommit;
		stagedPortalId_ = portal.desc.portalId;
		return rsOk<bool>( true );
	}

	[[nodiscard]] RollbackStreamResult<PortalWorldBufferState>
	commitPortalSwapAtomic( uint32_t portalId, double nowSec ) noexcept {
		if ( !enabled_ ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::NotInitialized );
		}
		if ( !rsIsFinite( nowSec ) || nowSec < 0.0 ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::NonFiniteInput );
		}
		const auto pIdxOpt = findPortalIndex( portalId );
		if ( !pIdxOpt.has_value() ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::InvalidArgument );
		}
		PortalRecord& portal = portals_[*pIdxOpt];
		if ( portal.swapState != PortalSwapState::ReadyToCommit || stagedPortalId_ != portalId ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::PortalSwapNotReady );
		}

		const uint32_t resident = countResidentDestChunks( portal );
		if ( resident < portal.destChunkCount ) {
			portal.swapState = PortalSwapState::Preloading;
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::ChunkNotResident );
		}

		const uint32_t curIdx = activeBufferIndex_.load( std::memory_order_acquire );
		const uint32_t nextIdx = 1u - curIdx;
		if ( worldBuffers_[nextIdx].worldId != portal.desc.destinationWorldId ) {
			return rsErr<PortalWorldBufferState>( RollbackStreamingError::InvalidPortalState );
		}

		// Single atomic index publish flips live world with zero locks and zero heap allocations.
		activeBufferIndex_.store( nextIdx, std::memory_order_release );
		++swapGeneration_;
		lastCommitTimeSec_ = nowSec;
		portal.swapState = PortalSwapState::Swapped;
		stagedPortalId_ = kInvalidPortalId;

		return rsOk<PortalWorldBufferState>( bufferStateForPortal( portalId ) );
	}

	[[nodiscard]] RollbackStreamResult<engine::fx::Unit> abortPortalPreload( uint32_t portalId ) noexcept {
		if ( !enabled_ ) {
			return rsErrUnit( RollbackStreamingError::Disabled );
		}
		if ( !initialized_ ) {
			return rsErrUnit( RollbackStreamingError::NotInitialized );
		}
		const auto pIdxOpt = findPortalIndex( portalId );
		if ( !pIdxOpt.has_value() ) {
			return rsErrUnit( RollbackStreamingError::InvalidArgument );
		}
		portals_[*pIdxOpt].swapState = PortalSwapState::Aborted;
		if ( stagedPortalId_ == portalId ) {
			stagedPortalId_ = kInvalidPortalId;
		}
		return rsOkUnit();
	}

	[[nodiscard]] PortalWorldBufferState bufferStateForPortal( uint32_t portalId ) const noexcept {
		PortalWorldBufferState st{};
		const uint32_t activeIdx = activeBufferIndex_.load( std::memory_order_acquire );
		st.activeBufferIndex = activeIdx;
		st.activeWorldId = worldBuffers_[activeIdx].worldId;
		st.stagedWorldId = worldBuffers_[1u - activeIdx].worldId;
		st.swapGeneration = swapGeneration_;
		st.lastCommitTimeSec = lastCommitTimeSec_;
		const auto pIdxOpt = findPortalIndex( portalId );
		if ( pIdxOpt.has_value() ) {
			const PortalRecord& p = portals_[*pIdxOpt];
			st.swapState = p.swapState;
			st.residentDestChunks = countResidentDestChunks( p );
			st.requiredDestChunks = p.destChunkCount;
		}
		return st;
	}
};

} // namespace engine::network::frontier

#endif // ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_HPP
