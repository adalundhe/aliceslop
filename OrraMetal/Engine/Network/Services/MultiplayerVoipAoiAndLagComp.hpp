#pragma once
#ifndef ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_HPP
#define ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_HPP

// OrraMetal Cutting-Edge Pillar 9 (Pure C++20, Zero Objective-C, Zero Steady-State Allocs):
//   MultiplayerLiveOpsEngine:
//     1. Acoustically Routed Spatialized Proximity VoIP (IMA-ADPCM 4-bit / G.711 mu-law,
//        VAD + hangover, adaptive jitter buffer + pitch-repeat/decay/crossfade PLC,
//        HardwareRtAcoustics routing bridge)
//     2. Dynamic Spatial-Hash AOI (starvation-free priority accumulator + bandwidth cap)
//        & Seamless Server-Meshing Authority Handoff (5-state hysteresis machine with
//        exact ownership conservation sum(isAuthoritative) == 1 on every tick)
//     3. Server-Side Lag-Compensated Rewind Hitbox Verifier (ring-buffered capsule/sphere
//        history + linear pose interpolation + BallisticsAndFirearms ray-capsule bridge)
//     4. Deterministic Anti-Cheat FIPS 180-4 SHA-256 Chain Digest & Kinematic Validator

#include "Engine/Core/Effect.hpp"
#include "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace engine::network::services {

template <class T> using MultiplayerResult = engine::fx::Result<T, MultiplayerServiceError>;

template <class T> [[nodiscard]] inline MultiplayerResult<T> mpOk( T value ) {
	return MultiplayerResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline MultiplayerResult<T> mpErr( MultiplayerServiceError err ) {
	return MultiplayerResult<T>::failure( err );
}

[[nodiscard]] inline MultiplayerResult<engine::fx::Unit> mpOkUnit() noexcept {
	return MultiplayerResult<engine::fx::Unit>::success( engine::fx::Unit{} );
}

[[nodiscard]] inline MultiplayerResult<engine::fx::Unit> mpErrUnit( MultiplayerServiceError err ) noexcept {
	return MultiplayerResult<engine::fx::Unit>::failure( err );
}

namespace detail {

[[nodiscard]] inline uint32_t nextPowerOfTwoU32( uint32_t v ) noexcept {
	if ( v <= 16u ) {
		return 16u;
	}
	uint32_t p = 16u;
	while ( p < v && p < ( 1u << 30u ) ) {
		p <<= 1u;
	}
	return p;
}

[[nodiscard]] inline uint32_t mixU32( uint32_t x ) noexcept {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

[[nodiscard]] inline uint32_t hashCellCoords( int32_t cx, int32_t cy, int32_t cz, uint32_t bucketMask ) noexcept {
	uint32_t h = static_cast<uint32_t>( cx ) * 73856093u;
	h ^= static_cast<uint32_t>( cy ) * 19349663u;
	h ^= static_cast<uint32_t>( cz ) * 83492791u;
	return mixU32( h ) & bucketMask;
}

[[nodiscard]] inline int32_t cellCoordFor( float posM, float invCellSize ) noexcept {
	return static_cast<int32_t>( std::floor( posM * invCellSize ) );
}

// Pre-allocated open-addressing map (uint32_t -> uint32_t) with backward-shift
// deletion: O(1) lookup/insert/erase, zero tombstone buildup, zero steady-state allocs.
class FlatUint32IndexMap {
	struct Bucket {
		uint32_t key = 0u;
		uint32_t value = kInvalidSlotSentinel;
		bool occupied = false;
	};

	std::vector<Bucket> table_{};
	uint32_t mask_ = 0u;
	uint32_t count_ = 0u;
	uint32_t maxEntries_ = 0u;

public:
	void clearDeallocate() noexcept {
		table_.clear();
		mask_ = 0u;
		count_ = 0u;
		maxEntries_ = 0u;
	}

	void resetCapacity( uint32_t maxEntries ) {
		maxEntries_ = maxEntries;
		count_ = 0u;
		const uint32_t tableCap = nextPowerOfTwoU32(
			( maxEntries > ( std::numeric_limits<uint32_t>::max() / 2u ) ) ? ( 1u << 30u ) : ( maxEntries * 2u ) );
		table_.assign( static_cast<size_t>( tableCap ), Bucket{} );
		mask_ = tableCap - 1u;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }

	[[nodiscard]] uint32_t find( uint32_t key ) const noexcept {
		if ( table_.empty() ) {
			return kInvalidSlotSentinel;
		}
		uint32_t idx = mixU32( key ) & mask_;
		for ( uint32_t probes = 0u; probes <= mask_; ++probes ) {
			const Bucket& b = table_[static_cast<size_t>( idx )];
			if ( !b.occupied ) {
				return kInvalidSlotSentinel;
			}
			if ( b.key == key ) {
				return b.value;
			}
			idx = ( idx + 1u ) & mask_;
		}
		return kInvalidSlotSentinel;
	}

	[[nodiscard]] bool insertOrAssign( uint32_t key, uint32_t value ) noexcept {
		if ( table_.empty() ) {
			return false;
		}
		uint32_t idx = mixU32( key ) & mask_;
		for ( uint32_t probes = 0u; probes <= mask_; ++probes ) {
			Bucket& b = table_[static_cast<size_t>( idx )];
			if ( !b.occupied ) {
				if ( count_ >= maxEntries_ ) {
					return false;
				}
				b.key = key;
				b.value = value;
				b.occupied = true;
				++count_;
				return true;
			}
			if ( b.key == key ) {
				b.value = value;
				return true;
			}
			idx = ( idx + 1u ) & mask_;
		}
		return false;
	}

	bool erase( uint32_t key ) noexcept {
		if ( table_.empty() || count_ == 0u ) {
			return false;
		}
		uint32_t idx = mixU32( key ) & mask_;
		uint32_t hole = kInvalidSlotSentinel;
		for ( uint32_t probes = 0u; probes <= mask_; ++probes ) {
			const Bucket& b = table_[static_cast<size_t>( idx )];
			if ( !b.occupied ) {
				return false;
			}
			if ( b.key == key ) {
				hole = idx;
				break;
			}
			idx = ( idx + 1u ) & mask_;
		}
		if ( hole == kInvalidSlotSentinel ) {
			return false;
		}

		table_[static_cast<size_t>( hole )] = Bucket{};
		--count_;

		uint32_t cur = ( hole + 1u ) & mask_;
		while ( table_[static_cast<size_t>( cur )].occupied ) {
			const uint32_t ideal = mixU32( table_[static_cast<size_t>( cur )].key ) & mask_;
			const uint32_t distHole = ( hole - ideal ) & mask_;
			const uint32_t distCur = ( cur - ideal ) & mask_;
			if ( distHole < distCur ) {
				table_[static_cast<size_t>( hole )] = table_[static_cast<size_t>( cur )];
				table_[static_cast<size_t>( cur )] = Bucket{};
				hole = cur;
			}
			cur = ( cur + 1u ) & mask_;
		}
		return true;
	}
};

[[nodiscard]] inline uint32_t hitboxZonePriority( HitboxZone zone ) noexcept {
	switch ( zone ) {
		case HitboxZone::Head:
			return 3u;
		case HitboxZone::Torso:
			return 2u;
		case HitboxZone::Limb:
			return 1u;
		case HitboxZone::None:
			return 0u;
	}
	return 0u;
}

[[nodiscard]] inline AntiCheatViolationCode selectPrimaryViolation( uint32_t mask ) noexcept {
	constexpr std::array<AntiCheatViolationCode, 10> kPriorityOrder = {
		AntiCheatViolationCode::NonFiniteState,
		AntiCheatViolationCode::DigestChainMismatch,
		AntiCheatViolationCode::SequenceReplay,
		AntiCheatViolationCode::TeleportDetected,
		AntiCheatViolationCode::OutOfBoundsParameter,
		AntiCheatViolationCode::HorizontalSpeedExceeded,
		AntiCheatViolationCode::VerticalSpeedExceeded,
		AntiCheatViolationCode::AccelerationExceeded,
		AntiCheatViolationCode::InvalidDeltaTime,
		AntiCheatViolationCode::SequenceGapExceeded,
	};
	for ( const AntiCheatViolationCode code : kPriorityOrder ) {
		if ( hasViolation( mask, code ) ) {
			return code;
		}
	}
	return AntiCheatViolationCode::None;
}

} // namespace detail

// ============================================================================
// Unified Host C++20 Engine: MultiplayerLiveOpsEngine
// ============================================================================

class MultiplayerLiveOpsEngine {
	struct VoipJitterSlotMeta {
		VoipPacketHeader header{};
		bool occupied = false;
	};

	struct VoipChannelState {
		// Encoder state
		uint32_t txSequence = 0u;
		int16_t encPredictor = 0;
		uint8_t encStepIndex = 0u;
		bool encPrimed = false;
		float noiseFloorDb = -90.0f;
		uint32_t vadHangoverRemaining = 0u;
		bool vadActive = false;

		// Decoder / Jitter / PLC state
		bool rxInitialized = false;
		bool priming = true;
		bool hasHighestSeq = false;
		bool hasPrevOutput = false;
		uint32_t nextPlaySeq = 0u;
		uint32_t highestReceivedSeq = 0u;
		uint32_t bufferedCount = 0u;
		uint32_t effectiveTargetDelayFrames = 1u;
		uint32_t consecutivePlcFrames = 0u;
		uint32_t outOfOrderPackets = 0u;
		uint32_t latePacketsDropped = 0u;
		double lastArrivalTimeMs = 0.0;
		uint32_t lastArrivalSeq = 0u;
		float estimatedJitterFrames = 0.0f;
		float lastDecodedSample = 0.0f;
	};

	struct AoiSlot {
		AoiEntityState state{};
		int32_t cellX = 0;
		int32_t cellY = 0;
		int32_t cellZ = 0;
		uint32_t hashBucket = 0u;
		uint32_t nextInBucket = kInvalidSlotSentinel;
		uint32_t generation = 0u;
		bool active = false;
	};

	struct AoiClientSlot {
		uint32_t clientId = 0u;
		uint64_t lastQueryTick = 0ull;
		bool active = false;
		bool dirty = false;
	};

	struct AoiClientEntityState {
		uint64_t lastReplicatedTick = 0ull;
		float starvationAccumulator = 0.0f;
		uint32_t entityGeneration = 0u;
	};

	struct AoiCandidate {
		uint32_t slotIdx = 0u;
		uint32_t entityId = kInvalidEntityId;
		uint32_t ownerShardId = kInvalidShardId;
		float distanceM = 0.0f;
		float priorityScore = 0.0f;
		float basePriority = 0.0f;
		uint32_t ticksSinceLastSent = 0u;
		bool inViewCone = false;
	};

	struct MeshEntityRecord {
		uint32_t entityId = kInvalidEntityId;
		uint32_t authoritativeShardId = kInvalidShardId;
		uint32_t sourceShardId = kInvalidShardId;
		uint32_t targetShardId = kInvalidShardId;
		AuthorityHandoffState handoffState = AuthorityHandoffState::LocalOwned;
		uint32_t prepareConfirmTicks = 0u;
		uint32_t cooldownTicksRemaining = 0u;
		uint32_t handoffCount = 0u;
		uint64_t epoch = 1ull;
		uint64_t lastStepTick = 0ull;
		Vec3f lastPositionM{};
		bool active = false;
	};

	struct RewindSnapshotMeta {
		uint32_t tick = 0u;
		double serverTimeMs = 0.0;
		Vec3f rootPositionM{};
		Vec3f velocityMps{};
		uint32_t hitboxCount = 0u;
		bool valid = false;
	};

	struct RewindEntityTrack {
		uint32_t entityId = kInvalidEntityId;
		uint32_t writeCursor = 0u;
		uint32_t validCount = 0u;
		double lastServerTimeMs = -std::numeric_limits<double>::infinity();
		bool active = false;
	};

	struct AntiCheatClientState {
		uint32_t clientId = 0u;
		uint64_t sessionSalt = 0ull;
		uint32_t lastSequence = 0u;
		double lastClientTimeMs = 0.0;
		Vec3f lastPositionM{};
		Vec3f lastVelocityMps{};
		Sha256Digest lastAcceptedDigest{};
		uint32_t violationCount = 0u;
		bool hasAcceptedFrame = false;
		bool active = false;
	};

	MultiplayerVoipAoiAndLagCompConfig config_{};
	bool initialized_ = false;

	// 1. Pre-allocated VoIP arenas
	uint32_t voipMaxPayloadBytes_ = 0u;
	std::vector<VoipChannelState> voipChannels_{};
	std::vector<VoipJitterSlotMeta> voipJitterMeta_{};
	std::vector<uint8_t> voipJitterPayloads_{};
	std::vector<float> voipLastDecodedPcm_{};
	std::vector<float> voipScratchPcm_{};

	// 2. Pre-allocated AOI + Server-Meshing arenas
	uint32_t aoiBucketMask_ = 0u;
	float aoiInvCellSize_ = 1.0f;
	uint32_t aoiActiveCount_ = 0u;
	uint32_t aoiQueryVisitStamp_ = 0u;
	uint32_t aoiMaxClients_ = 0u;
	uint32_t aoiNextEntityGeneration_ = 1u;
	std::vector<AoiSlot> aoiSlots_{};
	std::vector<uint32_t> aoiFreeStack_{};
	std::vector<uint32_t> aoiHashBuckets_{};
	std::vector<uint32_t> aoiVisitedStamp_{};
	std::vector<AoiCandidate> aoiCandidates_{};
	detail::FlatUint32IndexMap aoiIdToSlot_{};
	std::vector<AoiClientSlot> aoiClients_{};
	std::vector<uint32_t> aoiClientFreeStack_{};
	detail::FlatUint32IndexMap aoiClientIdToSlot_{};
	std::vector<AoiClientEntityState> aoiClientEntityStates_{};

	uint32_t shardActiveCount_ = 0u;
	std::vector<MeshShardBounds> shards_{};
	detail::FlatUint32IndexMap shardIdToSlot_{};

	uint32_t meshActiveCount_ = 0u;
	std::vector<MeshEntityRecord> meshRecords_{};
	std::vector<uint32_t> meshFreeStack_{};
	detail::FlatUint32IndexMap meshIdToSlot_{};

	// 3. Pre-allocated Lag-Comp Rewind arenas
	uint32_t rewindActiveCount_ = 0u;
	std::vector<RewindEntityTrack> rewindTracks_{};
	std::vector<RewindSnapshotMeta> rewindSnapMeta_{};
	std::vector<HitboxPrimitive> rewindHitboxArena_{};
	detail::FlatUint32IndexMap rewindIdToSlot_{};

	// 4. Pre-allocated Anti-Cheat arenas
	uint32_t antiCheatActiveCount_ = 0u;
	std::vector<AntiCheatClientState> antiCheatClients_{};
	std::vector<uint32_t> antiCheatFreeStack_{};
	detail::FlatUint32IndexMap antiCheatIdToSlot_{};

	[[nodiscard]] MultiplayerServiceError checkActive() const noexcept {
		if ( !initialized_ ) {
			return MultiplayerServiceError::NotInitialized;
		}
		if ( !config_.enabled ) {
			return MultiplayerServiceError::Disabled;
		}
		return MultiplayerServiceError::None;
	}

	void releaseAllArenas() noexcept {
		voipMaxPayloadBytes_ = 0u;
		voipChannels_.clear();
		voipJitterMeta_.clear();
		voipJitterPayloads_.clear();
		voipLastDecodedPcm_.clear();
		voipScratchPcm_.clear();

		aoiBucketMask_ = 0u;
		aoiInvCellSize_ = 1.0f;
		aoiActiveCount_ = 0u;
		aoiQueryVisitStamp_ = 0u;
		aoiMaxClients_ = 0u;
		aoiNextEntityGeneration_ = 1u;
		aoiSlots_.clear();
		aoiFreeStack_.clear();
		aoiHashBuckets_.clear();
		aoiVisitedStamp_.clear();
		aoiCandidates_.clear();
		aoiIdToSlot_.clearDeallocate();
		aoiClients_.clear();
		aoiClientFreeStack_.clear();
		aoiClientIdToSlot_.clearDeallocate();
		aoiClientEntityStates_.clear();

		shardActiveCount_ = 0u;
		shards_.clear();
		shardIdToSlot_.clearDeallocate();

		meshActiveCount_ = 0u;
		meshRecords_.clear();
		meshFreeStack_.clear();
		meshIdToSlot_.clearDeallocate();

		rewindActiveCount_ = 0u;
		rewindTracks_.clear();
		rewindSnapMeta_.clear();
		rewindHitboxArena_.clear();
		rewindIdToSlot_.clearDeallocate();

		antiCheatActiveCount_ = 0u;
		antiCheatClients_.clear();
		antiCheatFreeStack_.clear();
		antiCheatIdToSlot_.clearDeallocate();
	}

	// Unlinks an AOI slot from its spatial hash bucket chain (O(bucket length), 0 allocs).
	void unlinkAoiSlotFromBucket( uint32_t slotIdx ) noexcept {
		const uint32_t bucket = aoiSlots_[static_cast<size_t>( slotIdx )].hashBucket;
		uint32_t cur = aoiHashBuckets_[static_cast<size_t>( bucket )];
		uint32_t prev = kInvalidSlotSentinel;
		while ( cur != kInvalidSlotSentinel ) {
			if ( cur == slotIdx ) {
				const uint32_t next = aoiSlots_[static_cast<size_t>( cur )].nextInBucket;
				if ( prev == kInvalidSlotSentinel ) {
					aoiHashBuckets_[static_cast<size_t>( bucket )] = next;
				} else {
					aoiSlots_[static_cast<size_t>( prev )].nextInBucket = next;
				}
				aoiSlots_[static_cast<size_t>( cur )].nextInBucket = kInvalidSlotSentinel;
				return;
			}
			prev = cur;
			cur = aoiSlots_[static_cast<size_t>( cur )].nextInBucket;
		}
	}

	void linkAoiSlotToBucket( uint32_t slotIdx, int32_t cx, int32_t cy, int32_t cz ) noexcept {
		const uint32_t bucket = detail::hashCellCoords( cx, cy, cz, aoiBucketMask_ );
		AoiSlot& slot = aoiSlots_[static_cast<size_t>( slotIdx )];
		slot.cellX = cx;
		slot.cellY = cy;
		slot.cellZ = cz;
		slot.hashBucket = bucket;
		slot.nextInBucket = aoiHashBuckets_[static_cast<size_t>( bucket )];
		aoiHashBuckets_[static_cast<size_t>( bucket )] = slotIdx;
	}

	[[nodiscard]] uint32_t nextAoiEntityGeneration() noexcept {
		uint32_t gen = aoiNextEntityGeneration_++;
		if ( gen == 0u ) {
			std::fill( aoiClientEntityStates_.begin(), aoiClientEntityStates_.end(), AoiClientEntityState{} );
			gen = 1u;
			aoiNextEntityGeneration_ = 2u;
		}
		return gen;
	}

	void clearAoiClientRow( uint32_t clientSlot ) noexcept {
		const size_t stride = static_cast<size_t>( config_.aoiAndMeshing.maxEntities );
		const size_t base = static_cast<size_t>( clientSlot ) * stride;
		std::fill( aoiClientEntityStates_.begin() + static_cast<ptrdiff_t>( base ),
				   aoiClientEntityStates_.begin() + static_cast<ptrdiff_t>( base + stride ),
				   AoiClientEntityState{} );
	}

	[[nodiscard]] uint32_t findOrAcquireAoiClientSlot( uint32_t clientId, uint64_t currentTick ) noexcept {
		const uint32_t existing = aoiClientIdToSlot_.find( clientId );
		if ( existing != kInvalidSlotSentinel ) {
			aoiClients_[static_cast<size_t>( existing )].lastQueryTick = currentTick;
			return existing;
		}
		if ( !aoiClientFreeStack_.empty() ) {
			const uint32_t slot = aoiClientFreeStack_.back();
			aoiClientFreeStack_.pop_back();
			(void)aoiClientIdToSlot_.insertOrAssign( clientId, slot );
			AoiClientSlot& cs = aoiClients_[static_cast<size_t>( slot )];
			if ( cs.dirty ) {
				clearAoiClientRow( slot );
			}
			cs.clientId = clientId;
			cs.lastQueryTick = currentTick;
			cs.active = true;
			cs.dirty = true;
			return slot;
		}
		// All pre-allocated client slots occupied: deterministically evict LRU client slot (0 allocs).
		uint32_t lruSlot = 0u;
		uint64_t minTick = aoiClients_[0].lastQueryTick;
		for ( uint32_t i = 1u; i < aoiMaxClients_; ++i ) {
			if ( aoiClients_[static_cast<size_t>( i )].lastQueryTick < minTick ) {
				minTick = aoiClients_[static_cast<size_t>( i )].lastQueryTick;
				lruSlot = i;
			}
		}
		AoiClientSlot& cs = aoiClients_[static_cast<size_t>( lruSlot )];
		(void)aoiClientIdToSlot_.erase( cs.clientId );
		(void)aoiClientIdToSlot_.insertOrAssign( clientId, lruSlot );
		clearAoiClientRow( lruSlot );
		cs.clientId = clientId;
		cs.lastQueryTick = currentTick;
		cs.active = true;
		cs.dirty = true;
		return lruSlot;
	}

	[[nodiscard]] const MeshShardBounds* findShardById( uint32_t shardId ) const noexcept {
		const uint32_t slot = shardIdToSlot_.find( shardId );
		if ( slot == kInvalidSlotSentinel || !shards_[static_cast<size_t>( slot )].active ) {
			return nullptr;
		}
		return &shards_[static_cast<size_t>( slot )];
	}

	[[nodiscard]] uint32_t findBestNeighborShard( uint32_t excludeShardId, const Vec3f& posM,
												  float maxSignedDistOutside ) const noexcept {
		uint32_t bestShardId = kInvalidShardId;
		float bestDist = maxSignedDistOutside;
		for ( uint32_t i = 0u; i < shardActiveCount_; ++i ) {
			const MeshShardBounds& s = shards_[static_cast<size_t>( i )];
			if ( !s.active || s.shardId == excludeShardId ) {
				continue;
			}
			const float d = s.signedDistanceOutside( posM );
			if ( d <= bestDist ) {
				if ( bestShardId == kInvalidShardId || d < bestDist || s.shardId < bestShardId ) {
					bestDist = d;
					bestShardId = s.shardId;
				}
			}
		}
		return bestShardId;
	}

	[[nodiscard]] size_t voipJitterSlotIndex( uint32_t channelId, uint32_t ringSlot ) const noexcept {
		return static_cast<size_t>( channelId ) * static_cast<size_t>( config_.voip.jitterBufferSlots ) +
			   static_cast<size_t>( ringSlot );
	}

	[[nodiscard]] size_t rewindSnapMetaIndex( uint32_t entitySlot, uint32_t ringSlot ) const noexcept {
		return static_cast<size_t>( entitySlot ) *
				   static_cast<size_t>( config_.lagCompensation.rewindHistorySamples ) +
			   static_cast<size_t>( ringSlot );
	}

	[[nodiscard]] size_t rewindHitboxBaseIndex( uint32_t entitySlot, uint32_t ringSlot ) const noexcept {
		return rewindSnapMetaIndex( entitySlot, ringSlot ) *
			   static_cast<size_t>( config_.lagCompensation.maxRewindCapsulesPerEntity );
	}

	[[nodiscard]] float damageMultiplierForZone( HitboxZone zone ) const noexcept {
		switch ( zone ) {
			case HitboxZone::Head:
				return config_.lagCompensation.headDamageMultiplier;
			case HitboxZone::Torso:
				return config_.lagCompensation.torsoDamageMultiplier;
			case HitboxZone::Limb:
				return config_.lagCompensation.limbDamageMultiplier;
			case HitboxZone::None:
				return 0.0f;
		}
		return 0.0f;
	}

	static void decodeImaAdpcm4( const VoipPacketHeader& hdr, std::span<const uint8_t> payload,
								 std::span<float> outPcm ) noexcept {
		int32_t predictor = static_cast<int32_t>( hdr.initialPredictor );
		int32_t stepIndex = std::clamp<int32_t>( static_cast<int32_t>( hdr.initialStepIndex ), 0, 88 );
		const size_t n = static_cast<size_t>( hdr.sampleCount );
		for ( size_t i = 0u; i < n; ++i ) {
			const uint8_t packed = payload[i >> 1u];
			const uint8_t nibble = ( ( i & 1u ) == 0u ) ? static_cast<uint8_t>( packed & 0x0Fu )
														: static_cast<uint8_t>( ( packed >> 4u ) & 0x0Fu );
			const int32_t step = kImaStepTable[static_cast<size_t>( stepIndex )];
			int32_t delta = step >> 3;
			if ( ( nibble & 4u ) != 0u ) {
				delta += step;
			}
			if ( ( nibble & 2u ) != 0u ) {
				delta += ( step >> 1 );
			}
			if ( ( nibble & 1u ) != 0u ) {
				delta += ( step >> 2 );
			}
			if ( ( nibble & 8u ) != 0u ) {
				predictor -= delta;
			} else {
				predictor += delta;
			}
			predictor = std::clamp( predictor, -32768, 32767 );
			stepIndex = std::clamp( stepIndex + static_cast<int32_t>( kImaIndexTable[nibble] ), 0, 88 );
			outPcm[i] = pcm16ToFloatSample( static_cast<int16_t>( predictor ) );
		}
	}

	static void decodeMuLaw8( const VoipPacketHeader& hdr, std::span<const uint8_t> payload,
							  std::span<float> outPcm ) noexcept {
		const size_t n = static_cast<size_t>( hdr.sampleCount );
		for ( size_t i = 0u; i < n; ++i ) {
			outPcm[i] = pcm16ToFloatSample( muLawDecodeToPcm16( payload[i] ) );
		}
	}

	void synthesizePlcFrame( const VoipChannelState& ch, std::span<const float> prevFrame,
							 std::span<float> outFrame ) const noexcept {
		const uint32_t n = config_.voip.frameSamples;
		const uint32_t xf = std::min<uint32_t>( config_.voip.plcCrossfadeSamples, n );
		if ( !ch.hasPrevOutput || ch.consecutivePlcFrames > config_.voip.maxPlcConsecutiveFrames ) {
			for ( uint32_t i = 0u; i < n; ++i ) {
				if ( i < xf ) {
					const float t = static_cast<float>( i + 1u ) / static_cast<float>( xf + 1u );
					outFrame[i] = ch.lastDecodedSample * ( 1.0f - t );
				} else {
					outFrame[i] = 0.0f;
				}
			}
			return;
		}

		// Estimate fundamental pitch lag via normalized autocorrelation on tail of prevFrame.
		const uint32_t minLag = std::min<uint32_t>( config_.voip.plcMinPitchLagSamples, n / 2u );
		const uint32_t maxLag =
			std::min<uint32_t>( config_.voip.plcMaxPitchLagSamples, ( n > 2u ) ? ( n - 2u ) : 1u );
		uint32_t bestLag = std::max<uint32_t>( 1u, minLag );
		float bestCorr = -2.0f;

		for ( uint32_t lag = minLag; lag <= maxLag; ++lag ) {
			const uint32_t winLen = std::min<uint32_t>( lag, n - lag );
			if ( winLen < 4u ) {
				continue;
			}
			float dot = 0.0f;
			float eA = 0.0f;
			float eB = 0.0f;
			const uint32_t baseA = n - winLen;
			const uint32_t baseB = n - lag - winLen;
			for ( uint32_t k = 0u; k < winLen; ++k ) {
				const float a = prevFrame[baseA + k];
				const float b = prevFrame[baseB + k];
				dot += a * b;
				eA += a * a;
				eB += b * b;
			}
			const float denom = std::sqrt( eA * eB ) + 1.0e-9f;
			const float corr = dot / denom;
			if ( corr > bestCorr ) {
				bestCorr = corr;
				bestLag = lag;
			}
		}

		// Continuous-boundary pitch-period repeat with decaying DC seam correction & smooth frame decay.
		const float decayEnd = config_.voip.plcDecayPerFrame;
		const uint32_t prevBeforeLagIdx = ( n > bestLag + 1u ) ? ( n - bestLag - 1u ) : 0u;
		const float seamOffset = prevFrame[n - 1u] - prevFrame[prevBeforeLagIdx];
		const uint32_t periodStart = n - bestLag;
		const uint32_t wrapXf = std::min<uint32_t>( xf, bestLag );

		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t r = i % bestLag;
			const float repeated = prevFrame[periodStart + r];
			float corrSample = repeated;
			if ( r < wrapXf ) {
				const float fade = 1.0f - static_cast<float>( r + 1u ) / static_cast<float>( wrapXf + 1u );
				corrSample += seamOffset * fade;
			}
			const float frac = static_cast<float>( i + 1u ) / static_cast<float>( n );
			const float env = 1.0f - ( 1.0f - decayEnd ) * frac;
			outFrame[i] = std::clamp( corrSample * env, -1.0f, 1.0f );
		}
	}

public:
	MultiplayerLiveOpsEngine() = default;

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && config_.enabled; }
	[[nodiscard]] const MultiplayerVoipAoiAndLagCompConfig& config() const noexcept { return config_; }
	[[nodiscard]] uint32_t activeAoiEntityCount() const noexcept { return aoiActiveCount_; }
	[[nodiscard]] uint32_t activeShardCount() const noexcept { return shardActiveCount_; }
	[[nodiscard]] uint32_t activeMeshEntityCount() const noexcept { return meshActiveCount_; }
	[[nodiscard]] uint32_t activeRewindTrackCount() const noexcept { return rewindActiveCount_; }
	[[nodiscard]] uint32_t activeAntiCheatClientCount() const noexcept { return antiCheatActiveCount_; }

	// One-time initialization allocating all arenas from strict mirrored JSON config.
	// Zero bytes allocated when config.enabled == false.
	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	initialize( const MultiplayerVoipAoiAndLagCompConfig& cfg ) {
		releaseAllArenas();
		config_ = cfg;
		initialized_ = true;

		if ( !cfg.enabled ) {
			return mpOkUnit();
		}

		// 1. Pre-allocate VoIP arenas
		voipMaxPayloadBytes_ = ( cfg.voip.quantizationBits == 4u ) ? ( ( cfg.voip.frameSamples + 1u ) / 2u )
																   : cfg.voip.frameSamples;
		voipChannels_.assign( static_cast<size_t>( cfg.voip.maxChannels ), VoipChannelState{} );
		for ( auto& ch : voipChannels_ ) {
			ch.effectiveTargetDelayFrames = cfg.voip.targetJitterDelayFrames;
		}
		const size_t totalJitterSlots =
			static_cast<size_t>( cfg.voip.maxChannels ) * static_cast<size_t>( cfg.voip.jitterBufferSlots );
		voipJitterMeta_.assign( totalJitterSlots, VoipJitterSlotMeta{} );
		voipJitterPayloads_.assign( totalJitterSlots * static_cast<size_t>( voipMaxPayloadBytes_ ), 0u );
		voipLastDecodedPcm_.assign(
			static_cast<size_t>( cfg.voip.maxChannels ) * static_cast<size_t>( cfg.voip.frameSamples ), 0.0f );
		voipScratchPcm_.assign( static_cast<size_t>( cfg.voip.frameSamples ), 0.0f );

		// 2. Pre-allocate AOI & Server-Meshing arenas
		aoiBucketMask_ = cfg.aoiAndMeshing.hashTableBuckets - 1u;
		aoiInvCellSize_ = 1.0f / cfg.aoiAndMeshing.cellSizeM;
		aoiSlots_.assign( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ), AoiSlot{} );
		aoiFreeStack_.resize( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ) );
		for ( uint32_t i = 0u; i < cfg.aoiAndMeshing.maxEntities; ++i ) {
			aoiFreeStack_[static_cast<size_t>( i )] = cfg.aoiAndMeshing.maxEntities - 1u - i;
		}
		aoiHashBuckets_.assign( static_cast<size_t>( cfg.aoiAndMeshing.hashTableBuckets ), kInvalidSlotSentinel );
		aoiVisitedStamp_.assign( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ), 0u );
		aoiCandidates_.reserve( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ) );
		aoiIdToSlot_.resetCapacity( cfg.aoiAndMeshing.maxEntities );

		aoiMaxClients_ = std::max<uint32_t>( 1u, cfg.antiCheat.maxTrackedClients );
		aoiNextEntityGeneration_ = 1u;
		aoiClients_.assign( static_cast<size_t>( aoiMaxClients_ ), AoiClientSlot{} );
		aoiClientFreeStack_.resize( static_cast<size_t>( aoiMaxClients_ ) );
		for ( uint32_t i = 0u; i < aoiMaxClients_; ++i ) {
			aoiClientFreeStack_[static_cast<size_t>( i )] = aoiMaxClients_ - 1u - i;
		}
		aoiClientIdToSlot_.resetCapacity( aoiMaxClients_ );
		aoiClientEntityStates_.assign(
			static_cast<size_t>( aoiMaxClients_ ) * static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ),
			AoiClientEntityState{} );

		shards_.assign( static_cast<size_t>( cfg.aoiAndMeshing.maxShards ), MeshShardBounds{} );
		shardIdToSlot_.resetCapacity( cfg.aoiAndMeshing.maxShards );

		meshRecords_.assign( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ), MeshEntityRecord{} );
		meshFreeStack_.resize( static_cast<size_t>( cfg.aoiAndMeshing.maxEntities ) );
		for ( uint32_t i = 0u; i < cfg.aoiAndMeshing.maxEntities; ++i ) {
			meshFreeStack_[static_cast<size_t>( i )] = cfg.aoiAndMeshing.maxEntities - 1u - i;
		}
		meshIdToSlot_.resetCapacity( cfg.aoiAndMeshing.maxEntities );

		// 3. Pre-allocate Lag-Comp Rewind arenas
		const size_t maxTracked = static_cast<size_t>( cfg.lagCompensation.maxTrackedEntities );
		const size_t histSamples = static_cast<size_t>( cfg.lagCompensation.rewindHistorySamples );
		const size_t maxCaps = static_cast<size_t>( cfg.lagCompensation.maxRewindCapsulesPerEntity );
		rewindTracks_.assign( maxTracked, RewindEntityTrack{} );
		rewindSnapMeta_.assign( maxTracked * histSamples, RewindSnapshotMeta{} );
		rewindHitboxArena_.assign( maxTracked * histSamples * maxCaps, HitboxPrimitive{} );
		rewindIdToSlot_.resetCapacity( cfg.lagCompensation.maxTrackedEntities );

		// 4. Pre-allocated Anti-Cheat arenas
		antiCheatClients_.assign( static_cast<size_t>( cfg.antiCheat.maxTrackedClients ), AntiCheatClientState{} );
		antiCheatFreeStack_.resize( static_cast<size_t>( cfg.antiCheat.maxTrackedClients ) );
		for ( uint32_t i = 0u; i < cfg.antiCheat.maxTrackedClients; ++i ) {
			antiCheatFreeStack_[static_cast<size_t>( i )] = cfg.antiCheat.maxTrackedClients - 1u - i;
		}
		antiCheatIdToSlot_.resetCapacity( cfg.antiCheat.maxTrackedClients );

		return mpOkUnit();
	}

	// ========================================================================
	// 1. Proximity VoIP Codec + VAD + Jitter Buffer + PLC + Acoustic Routing
	// ========================================================================

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> encodeVoipFrame( uint32_t channelId, uint16_t senderId,
																	   uint32_t timestampMs,
																	   std::span<const float> pcmIn,
																	   VoipEncodedPacket& outPacket ) {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( channelId >= config_.voip.maxChannels || pcmIn.size() != config_.voip.frameSamples ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}

		// Compute RMS energy & verify finite samples.
		double sumSq = 0.0;
		for ( const float s : pcmIn ) {
			if ( !std::isfinite( s ) ) {
				return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
			}
			sumSq += static_cast<double>( s ) * static_cast<double>( s );
		}
		const float rms = static_cast<float>( std::sqrt( sumSq / static_cast<double>( pcmIn.size() ) ) );
		const float frameDb = 20.0f * std::log10( std::max( rms, 1.0e-7f ) );

		VoipChannelState& ch = voipChannels_[static_cast<size_t>( channelId )];

		// VAD with hangover & adaptive background noise floor.
		if ( frameDb >= config_.voip.vadThresholdDb ) {
			ch.vadActive = true;
			ch.vadHangoverRemaining = config_.voip.vadHangoverFrames;
		} else {
			ch.noiseFloorDb = ch.noiseFloorDb + config_.voip.vadNoiseFloorAlpha * ( frameDb - ch.noiseFloorDb );
			if ( ch.vadHangoverRemaining > 0u ) {
				ch.vadActive = true;
				--ch.vadHangoverRemaining;
			} else {
				ch.vadActive = false;
			}
		}

		VoipPacketHeader hdr{};
		hdr.magic = kVoipPacketMagic16;
		hdr.senderId = senderId;
		hdr.sequence = ch.txSequence++;
		hdr.timestampMs = timestampMs;
		hdr.sampleCount = static_cast<uint16_t>( config_.voip.frameSamples );

		if ( !ch.vadActive ) {
			hdr.payloadBytes = 0u;
			hdr.initialPredictor = 0;
			hdr.initialStepIndex = 0u;
			hdr.setFlagsAndBits( static_cast<uint8_t>( config_.voip.quantizationBits ), kVoipFlagDtxSilence );
			outPacket.header = hdr;
			outPacket.overflowPayload.clear();
			ch.encPrimed = false;
			return mpOkUnit();
		}

		if ( config_.voip.quantizationBits == 4u ) {
			if ( !ch.encPrimed ) {
				ch.encPredictor = floatSampleToPcm16( pcmIn[0] );
				int32_t maxInitDiff = 0;
				const size_t probeCount = std::min<size_t>( pcmIn.size(), 8u );
				for ( size_t i = 1u; i < probeCount; ++i ) {
					const int32_t d =
						std::abs( static_cast<int32_t>( floatSampleToPcm16( pcmIn[i] ) ) -
								  static_cast<int32_t>( floatSampleToPcm16( pcmIn[i - 1u] ) ) );
					maxInitDiff = std::max( maxInitDiff, d );
				}
				ch.encStepIndex = imaNearestStepIndex( maxInitDiff / 2 );
				ch.encPrimed = true;
			}

			hdr.initialPredictor = ch.encPredictor;
			hdr.initialStepIndex = ch.encStepIndex;

			const size_t payloadBytes = static_cast<size_t>( config_.voip.frameSamples ) / 2u;
			hdr.payloadBytes = static_cast<uint16_t>( payloadBytes );
			hdr.setFlagsAndBits( 4u, static_cast<uint8_t>( kVoipFlagVadActive | kVoipFlagKeyframe ) );

			std::span<uint8_t> dst = outPacket.preparePayloadStorage( payloadBytes );
			std::memset( dst.data(), 0, payloadBytes );

			int32_t predictor = static_cast<int32_t>( ch.encPredictor );
			int32_t stepIndex = static_cast<int32_t>( ch.encStepIndex );
			for ( size_t i = 0u; i < pcmIn.size(); ++i ) {
				const int32_t sample = static_cast<int32_t>( floatSampleToPcm16( pcmIn[i] ) );
				const int32_t step = kImaStepTable[static_cast<size_t>( stepIndex )];
				int32_t diff = sample - predictor;
				uint8_t nibble = 0u;
				if ( diff < 0 ) {
					nibble = 8u;
					diff = -diff;
				}
				int32_t delta = step >> 3;
				if ( diff >= step ) {
					nibble |= 4u;
					diff -= step;
					delta += step;
				}
				if ( diff >= ( step >> 1 ) ) {
					nibble |= 2u;
					diff -= ( step >> 1 );
					delta += ( step >> 1 );
				}
				if ( diff >= ( step >> 2 ) ) {
					nibble |= 1u;
					delta += ( step >> 2 );
				}
				if ( ( nibble & 8u ) != 0u ) {
					predictor -= delta;
				} else {
					predictor += delta;
				}
				predictor = std::clamp( predictor, -32768, 32767 );
				stepIndex = std::clamp( stepIndex + static_cast<int32_t>( kImaIndexTable[nibble] ), 0, 88 );

				if ( ( i & 1u ) == 0u ) {
					dst[i >> 1u] = nibble;
				} else {
					dst[i >> 1u] |= static_cast<uint8_t>( nibble << 4u );
				}
			}
			ch.encPredictor = static_cast<int16_t>( predictor );
			ch.encStepIndex = static_cast<uint8_t>( stepIndex );
			outPacket.header = hdr;
			return mpOkUnit();
		}

		// 8-bit ITU-T G.711 mu-law mode (when quantization_bits == 8).
		const size_t payloadBytes = static_cast<size_t>( config_.voip.frameSamples );
		hdr.payloadBytes = static_cast<uint16_t>( payloadBytes );
		hdr.initialPredictor = 0;
		hdr.initialStepIndex = 0u;
		hdr.setFlagsAndBits( 8u, static_cast<uint8_t>( kVoipFlagVadActive | kVoipFlagMuLawCompanded ) );

		std::span<uint8_t> dst = outPacket.preparePayloadStorage( payloadBytes );
		for ( size_t i = 0u; i < pcmIn.size(); ++i ) {
			dst[i] = muLawEncodePcm16( floatSampleToPcm16( pcmIn[i] ) );
		}
		outPacket.header = hdr;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	decodeVoipPacketStateless( const VoipEncodedPacket& packet, std::span<float> outPcm ) const noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const VoipPacketHeader& hdr = packet.header;
		if ( hdr.magic != kVoipPacketMagic16 || hdr.sampleCount == 0u ) {
			return mpErrUnit( MultiplayerServiceError::InvalidPacket );
		}
		if ( outPcm.size() < static_cast<size_t>( hdr.sampleCount ) ) {
			return mpErrUnit( MultiplayerServiceError::BufferTooSmall );
		}
		if ( hdr.isDtxSilence() || hdr.payloadBytes == 0u ) {
			std::fill( outPcm.begin(), outPcm.begin() + static_cast<ptrdiff_t>( hdr.sampleCount ), 0.0f );
			return mpOkUnit();
		}
		const std::span<const uint8_t> payload = packet.payloadView();
		if ( hdr.quantizationBits() == 4u ) {
			const size_t expectedBytes = ( static_cast<size_t>( hdr.sampleCount ) + 1u ) / 2u;
			if ( payload.size() < expectedBytes || hdr.initialStepIndex >= kImaStepTable.size() ) {
				return mpErrUnit( MultiplayerServiceError::InvalidPacket );
			}
			decodeImaAdpcm4( hdr, payload, outPcm );
			return mpOkUnit();
		}
		if ( hdr.quantizationBits() == 8u ) {
			if ( payload.size() < static_cast<size_t>( hdr.sampleCount ) ) {
				return mpErrUnit( MultiplayerServiceError::InvalidPacket );
			}
			decodeMuLaw8( hdr, payload, outPcm );
			return mpOkUnit();
		}
		return mpErrUnit( MultiplayerServiceError::InvalidPacket );
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	pushVoipJitterPacket( uint32_t channelId, const VoipEncodedPacket& packet, double arrivalTimeMs ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !std::isfinite( arrivalTimeMs ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		if ( channelId >= config_.voip.maxChannels ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		const VoipPacketHeader& hdr = packet.header;
		if ( hdr.magic != kVoipPacketMagic16 || hdr.sampleCount != config_.voip.frameSamples ||
			 hdr.payloadBytes > voipMaxPayloadBytes_ ) {
			return mpErrUnit( MultiplayerServiceError::InvalidPacket );
		}
		const uint8_t quantBits = hdr.quantizationBits();
		if ( quantBits != 4u && quantBits != 8u ) {
			return mpErrUnit( MultiplayerServiceError::InvalidPacket );
		}
		if ( hdr.isDtxSilence() ) {
			if ( hdr.payloadBytes != 0u ) {
				return mpErrUnit( MultiplayerServiceError::InvalidPacket );
			}
		} else {
			const size_t minRequiredBytes =
				( quantBits == 4u ) ? ( ( static_cast<size_t>( hdr.sampleCount ) + 1u ) / 2u )
									: static_cast<size_t>( hdr.sampleCount );
			if ( static_cast<size_t>( hdr.payloadBytes ) < minRequiredBytes ||
				 static_cast<size_t>( hdr.payloadBytes ) > static_cast<size_t>( voipMaxPayloadBytes_ ) ) {
				return mpErrUnit( MultiplayerServiceError::InvalidPacket );
			}
			if ( quantBits == 4u && hdr.initialStepIndex >= kImaStepTable.size() ) {
				return mpErrUnit( MultiplayerServiceError::InvalidPacket );
			}
		}
		const std::span<const uint8_t> payload = packet.payloadView();
		if ( payload.size() < static_cast<size_t>( hdr.payloadBytes ) ) {
			return mpErrUnit( MultiplayerServiceError::InvalidPacket );
		}

		VoipChannelState& ch = voipChannels_[static_cast<size_t>( channelId )];
		const uint32_t slots = config_.voip.jitterBufferSlots;

		if ( !ch.rxInitialized ) {
			ch.rxInitialized = true;
			ch.priming = true;
			ch.nextPlaySeq = hdr.sequence;
			ch.highestReceivedSeq = hdr.sequence;
			ch.hasHighestSeq = true;
			ch.lastArrivalTimeMs = arrivalTimeMs;
			ch.lastArrivalSeq = hdr.sequence;
		} else {
			// RFC 3550 EWMA jitter estimation in frame units.
			const double frameDurationMs = 1000.0 * static_cast<double>( config_.voip.frameSamples ) /
										   static_cast<double>( config_.voip.sampleRateHz );
			const int32_t seqDelta = static_cast<int32_t>( hdr.sequence - ch.lastArrivalSeq );
			const double expectedDeltaMs = static_cast<double>( seqDelta ) * frameDurationMs;
			const double actualDeltaMs = arrivalTimeMs - ch.lastArrivalTimeMs;
			const float transitJitterFrames =
				static_cast<float>( std::fabs( actualDeltaMs - expectedDeltaMs ) / std::max( 1.0, frameDurationMs ) );
			ch.estimatedJitterFrames += ( transitJitterFrames - ch.estimatedJitterFrames ) * ( 1.0f / 16.0f );
			ch.lastArrivalTimeMs = arrivalTimeMs;
			ch.lastArrivalSeq = hdr.sequence;

			const uint32_t adaptiveDelay =
				static_cast<uint32_t>( std::ceil( ch.estimatedJitterFrames * 1.5f ) );
			const uint32_t maxSafeDelay = std::max<uint32_t>( 1u, slots / 2u );
			ch.effectiveTargetDelayFrames =
				std::clamp( std::max( config_.voip.targetJitterDelayFrames, adaptiveDelay ), 1u, maxSafeDelay );

			if ( static_cast<int32_t>( hdr.sequence - ch.highestReceivedSeq ) < 0 ) {
				++ch.outOfOrderPackets;
			} else {
				ch.highestReceivedSeq = hdr.sequence;
			}
		}

		const int32_t rel = static_cast<int32_t>( hdr.sequence - ch.nextPlaySeq );
		if ( rel < 0 ) {
			++ch.latePacketsDropped;
			return mpOkUnit();
		}
		if ( static_cast<uint32_t>( rel ) >= slots ) {
			// Resynchronize playhead forward while dropping stale buffered slots cleanly.
			const uint32_t newPlaySeq = hdr.sequence - ( slots - 1u );
			for ( uint32_t s = 0u; s < slots; ++s ) {
				VoipJitterSlotMeta& meta = voipJitterMeta_[voipJitterSlotIndex( channelId, s )];
				if ( meta.occupied && static_cast<int32_t>( meta.header.sequence - newPlaySeq ) < 0 ) {
					meta.occupied = false;
					if ( ch.bufferedCount > 0u ) {
						--ch.bufferedCount;
					}
				}
			}
			ch.nextPlaySeq = newPlaySeq;
		}

		const uint32_t ringSlot = hdr.sequence % slots;
		const size_t flatSlot = voipJitterSlotIndex( channelId, ringSlot );
		VoipJitterSlotMeta& meta = voipJitterMeta_[flatSlot];
		if ( !meta.occupied ) {
			++ch.bufferedCount;
		}
		meta.header = hdr;
		meta.occupied = true;

		if ( hdr.payloadBytes > 0u ) {
			uint8_t* dstPayload =
				voipJitterPayloads_.data() + flatSlot * static_cast<size_t>( voipMaxPayloadBytes_ );
			std::memcpy( dstPayload, payload.data(), static_cast<size_t>( hdr.payloadBytes ) );
		}
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	popVoipJitterFrame( uint32_t channelId, std::span<float> outPcm, VoipDecodeFrameInfo& outInfo ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( channelId >= config_.voip.maxChannels ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		const uint32_t n = config_.voip.frameSamples;
		if ( outPcm.size() < static_cast<size_t>( n ) ) {
			return mpErrUnit( MultiplayerServiceError::BufferTooSmall );
		}

		VoipChannelState& ch = voipChannels_[static_cast<size_t>( channelId )];
		outInfo = VoipDecodeFrameInfo{};
		outInfo.samplesWritten = n;
		outInfo.bufferedFrames = ch.bufferedCount;
		outInfo.effectiveTargetDelayFrames = ch.effectiveTargetDelayFrames;
		outInfo.estimatedJitterFrames = ch.estimatedJitterFrames;
		outInfo.outOfOrderPackets = ch.outOfOrderPackets;
		outInfo.latePacketsDropped = ch.latePacketsDropped;

		if ( !ch.rxInitialized ) {
			std::fill( outPcm.begin(), outPcm.begin() + static_cast<ptrdiff_t>( n ), 0.0f );
			outInfo.priming = true;
			return mpOkUnit();
		}

		if ( ch.priming ) {
			if ( ch.bufferedCount < ch.effectiveTargetDelayFrames ) {
				std::fill( outPcm.begin(), outPcm.begin() + static_cast<ptrdiff_t>( n ), 0.0f );
				outInfo.priming = true;
				outInfo.sequence = ch.nextPlaySeq;
				return mpOkUnit();
			}
			ch.priming = false;
		}

		const uint32_t seq = ch.nextPlaySeq;
		const uint32_t ringSlot = seq % config_.voip.jitterBufferSlots;
		const size_t flatSlot = voipJitterSlotIndex( channelId, ringSlot );
		VoipJitterSlotMeta& meta = voipJitterMeta_[flatSlot];
		std::span<float> lastFrame(
			voipLastDecodedPcm_.data() + static_cast<size_t>( channelId ) * static_cast<size_t>( n ),
			static_cast<size_t>( n ) );

		outInfo.sequence = seq;

		if ( meta.occupied && meta.header.sequence == seq ) {
			// Packet arrived on time (possibly reassembled from out-of-order arrival).
			const VoipPacketHeader hdr = meta.header;
			const uint8_t* srcPayload =
				voipJitterPayloads_.data() + flatSlot * static_cast<size_t>( voipMaxPayloadBytes_ );
			const size_t safePayloadBytes = std::min<size_t>( static_cast<size_t>( hdr.payloadBytes ),
															  static_cast<size_t>( voipMaxPayloadBytes_ ) );
			const size_t adpcmRequiredBytes = ( static_cast<size_t>( n ) + 1u ) / 2u;
			bool decodedValidPacket = true;

			if ( hdr.isDtxSilence() || hdr.payloadBytes == 0u ) {
				std::fill( voipScratchPcm_.begin(), voipScratchPcm_.end(), 0.0f );
				outInfo.dtxSilence = true;
				outInfo.vadActive = false;
			} else if ( hdr.quantizationBits() == 4u && safePayloadBytes >= adpcmRequiredBytes &&
						hdr.initialStepIndex < kImaStepTable.size() ) {
				decodeImaAdpcm4( hdr, std::span<const uint8_t>( srcPayload, safePayloadBytes ), voipScratchPcm_ );
				outInfo.vadActive = hdr.vadActive();
			} else if ( hdr.quantizationBits() == 8u && safePayloadBytes >= static_cast<size_t>( n ) ) {
				decodeMuLaw8( hdr, std::span<const uint8_t>( srcPayload, safePayloadBytes ), voipScratchPcm_ );
				outInfo.vadActive = hdr.vadActive();
			} else {
				// Defense-in-depth: never over-read payload buffer; fall back to PLC/silence safely.
				decodedValidPacket = false;
				++ch.consecutivePlcFrames;
				synthesizePlcFrame( ch, lastFrame, voipScratchPcm_ );
				outInfo.plcSynthesized = true;
				outInfo.consecutivePlcFrames = ch.consecutivePlcFrames;
				outInfo.vadActive = false;
			}

			// Click-free recovery crossfade when transitioning back from PLC or into DTX silence.
			if ( decodedValidPacket && ch.hasPrevOutput &&
				 ( ch.consecutivePlcFrames > 0u || outInfo.dtxSilence ) ) {
				const uint32_t xf = std::min<uint32_t>( config_.voip.plcCrossfadeSamples, n );
				const float seamDelta = ch.lastDecodedSample - voipScratchPcm_[0];
				for ( uint32_t i = 0u; i < xf; ++i ) {
					const float t = static_cast<float>( i + 1u ) / static_cast<float>( xf + 1u );
					const float w = 0.5f * ( 1.0f + std::cos( engine::audio::frontier::kAcousticPi * t ) );
					voipScratchPcm_[i] = std::clamp( voipScratchPcm_[i] + seamDelta * w, -1.0f, 1.0f );
				}
			}

			std::memcpy( outPcm.data(), voipScratchPcm_.data(), static_cast<size_t>( n ) * sizeof( float ) );
			std::memcpy( lastFrame.data(), voipScratchPcm_.data(), static_cast<size_t>( n ) * sizeof( float ) );
			ch.lastDecodedSample = voipScratchPcm_[static_cast<size_t>( n - 1u )];
			if ( decodedValidPacket ) {
				ch.hasPrevOutput = true;
				ch.consecutivePlcFrames = 0u;
				outInfo.plcSynthesized = false;
			}

			meta.occupied = false;
			if ( ch.bufferedCount > 0u ) {
				--ch.bufferedCount;
			}
			++ch.nextPlaySeq;
			outInfo.bufferedFrames = ch.bufferedCount;
		} else {
			// Packet lost -> engage smooth pitch-repeat + decay + seam-corrected PLC!
			++ch.consecutivePlcFrames;
			synthesizePlcFrame( ch, lastFrame, voipScratchPcm_ );
			std::memcpy( outPcm.data(), voipScratchPcm_.data(), static_cast<size_t>( n ) * sizeof( float ) );
			std::memcpy( lastFrame.data(), voipScratchPcm_.data(), static_cast<size_t>( n ) * sizeof( float ) );
			ch.lastDecodedSample = voipScratchPcm_[static_cast<size_t>( n - 1u )];
			++ch.nextPlaySeq;

			outInfo.plcSynthesized = true;
			outInfo.consecutivePlcFrames = ch.consecutivePlcFrames;
			outInfo.vadActive = ch.consecutivePlcFrames <= config_.voip.maxPlcConsecutiveFrames;
		}

		double sumSq = 0.0;
		for ( uint32_t i = 0u; i < n; ++i ) {
			sumSq += static_cast<double>( outPcm[i] ) * static_cast<double>( outPcm[i] );
		}
		const float rms = static_cast<float>( std::sqrt( sumSq / static_cast<double>( n ) ) );
		outInfo.frameRmsDb = 20.0f * std::log10( std::max( rms, 1.0e-7f ) );
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	computeVoipAcousticRouting( const VoipAcousticQuery& query,
								VoipAcousticRoutingParams& outParams ) const noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !engine::network::frontier::rsIsFinite( query.talkerPositionM ) ||
			 !engine::network::frontier::rsIsFinite( query.talkerForwardDir ) ||
			 !engine::network::frontier::rsIsFinite( query.listenerPositionM ) ||
			 !engine::network::frontier::rsIsFinite( query.listenerForwardDir ) ||
			 !engine::network::frontier::rsIsFinite( query.listenerRightDir ) ||
			 !std::isfinite( query.wallOcclusion01 ) || !std::isfinite( query.wallThicknessM ) ||
			 !std::isfinite( query.edgeDiffractionRatio01 ) || !std::isfinite( query.roomRt60Sec ) ||
			 !std::isfinite( query.stormIntensity01 ) || !std::isfinite( query.windSpeedMps ) ||
			 !std::isfinite( query.talkerDirectivity01 ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}

		outParams = VoipAcousticRoutingParams{};
		const Vec3f toTalker = query.talkerPositionM - query.listenerPositionM;
		const float distM = engine::network::frontier::rsLength3( toTalker );
		outParams.distanceM = distM;

		const float dRef = config_.voip.referenceDistanceM;
		const float dMax = config_.voip.maxAudibleDistanceM;
		const float dEff = std::max( distM, dRef );

		float distWindow = 0.0f;
		if ( distM < dMax ) {
			const float u = distM / dMax;
			const float u2 = u * u;
			distWindow = std::max( 0.0f, 1.0f - u2 * u2 );
		}
		outParams.inverseSquareGain =
			std::clamp( std::pow( dRef / dEff, config_.voip.rolloffExponent ), 0.0f, 1.0f ) * distWindow;

		// Talker radiation directivity (cardioid-omni blend).
		const Vec3f talkerFwd = engine::network::frontier::rsNormalizeOrZero( query.talkerForwardDir );
		const Vec3f toTalkerDir = engine::network::frontier::rsNormalizeOrZero( toTalker );
		const Vec3f toListenerDir{ -toTalkerDir.x, -toTalkerDir.y, -toTalkerDir.z };
		const float directivity01 = std::clamp( query.talkerDirectivity01, 0.0f, 1.0f );
		const float cosFace =
			( distM > kDirectionEpsilon && engine::network::frontier::rsLengthSq3( talkerFwd ) > kDirectionEpsilon )
				? std::clamp( engine::network::frontier::rsDot3( talkerFwd, toListenerDir ), -1.0f, 1.0f )
				: 1.0f;
		const float directivityGain = ( 1.0f - directivity01 ) + directivity01 * ( 0.5f + 0.5f * cosFace );

		// Wall occlusion & UTD diffraction low-pass cutoff (octave-log interpolation).
		const float occ01 = std::clamp( query.wallOcclusion01, 0.0f, 1.0f );
		const float diffRelief = 0.35f * std::clamp( query.edgeDiffractionRatio01, 0.0f, 1.0f );
		const float thickFactor = 1.0f - std::exp( -std::max( 0.0f, query.wallThicknessM ) * 1.25f );
		const float occEff = std::clamp( occ01 * ( 1.0f - diffRelief ) + 0.25f * thickFactor * ( 1.0f - occ01 ),
										 0.0f, 1.0f );

		const float lpfRatio = config_.voip.occludedMinLpfHz / config_.voip.unoccludedLpfHz;
		const float lpfPower = std::clamp( occEff * config_.voip.wallOcclusionLpfStrength, 0.0f, 1.0f );
		const float lpfWall = config_.voip.unoccludedLpfHz * std::pow( lpfRatio, lpfPower );

		// High-frequency air absorption from ISO 9613-1 helper in HardwareRtAcoustics.h (4 kHz band 5).
		const float air4kEnergy =
			engine::audio::frontier::rt_detail::airEnergyAttenuation( distM, 5u, config_.voip.airHumidity01 );
		const float airDarkening = 0.65f + 0.35f * std::clamp( air4kEnergy, 0.0f, 1.0f );
		outParams.lowPassCutoffHz =
			std::clamp( lpfWall * airDarkening, config_.voip.occludedMinLpfHz, config_.voip.unoccludedLpfHz );

		// 8-band octave transmission gain bridging directly to HardwareRtAcoustics.
		for ( uint32_t b = 0u; b < engine::audio::frontier::kAcousticBandCount; ++b ) {
			const float freqHz = engine::audio::frontier::kAcousticBandCenterHz[b];
			const float fRatio = freqHz / std::max( 1.0f, outParams.lowPassCutoffHz );
			const float lpfMag = 1.0f / std::sqrt( 1.0f + fRatio * fRatio );
			const float airAmp = std::sqrt( std::max(
				0.0f, engine::audio::frontier::rt_detail::airEnergyAttenuation( distM, b, config_.voip.airHumidity01 ) ) );
			outParams.bandTransmissionGain[b] =
				std::clamp( lpfMag * airAmp * ( 1.0f - 0.65f * occEff ), 0.0f, 1.0f );
		}

		const float occAmplitude = 1.0f - 0.78f * occEff;
		outParams.directGain = std::clamp( outParams.inverseSquareGain * directivityGain * occAmplitude, 0.0f, 1.0f );

		// Storm & wind environmental masking floor.
		const float storm01 = std::clamp( query.stormIntensity01, 0.0f, 1.0f );
		const float wind01 =
			std::clamp( std::max( 0.0f, query.windSpeedMps ) / config_.voip.windMaskingMaxMps, 0.0f, 1.0f );
		const float envNoiseIndex =
			std::clamp( ( 0.60f * storm01 + 0.50f * wind01 ) * config_.voip.stormMaskingGain, 0.0f, 1.0f );
		outParams.stormMaskingFloor01 = envNoiseIndex * 0.08f;
		outParams.maskedByStorm = ( outParams.stormMaskingFloor01 > 0.0f ) &&
								  ( outParams.directGain < outParams.stormMaskingFloor01 );
		outParams.effectiveIntelligibility01 =
			outParams.directGain / ( outParams.directGain + outParams.stormMaskingFloor01 + 5.0e-4f );

		// Wet reverb send driven by distance, HardwareRtAcoustics RT60, and wall occlusion.
		const float distReverbFrac = 1.0f - std::exp( -distM / config_.voip.reverbDistanceScaleM );
		const float rt60Norm = std::clamp( std::max( 0.0f, query.roomRt60Sec ) / 2.5f, 0.0f, 1.0f );
		const float sendBlend = std::clamp( 0.45f * distReverbFrac + 0.45f * rt60Norm + 0.30f * occEff, 0.0f, 1.0f );
		outParams.wetReverbSend01 =
			std::clamp( config_.voip.baseReverbSend +
							( config_.voip.maxReverbSend - config_.voip.baseReverbSend ) * sendBlend,
						config_.voip.baseReverbSend, config_.voip.maxReverbSend );

		// Stereo azimuth pan relative to listener right vector.
		const Vec3f rightDir = engine::network::frontier::rsNormalizeOrZero( query.listenerRightDir );
		outParams.stereoPanNeg1To1 =
			( distM > kDirectionEpsilon && engine::network::frontier::rsLengthSq3( rightDir ) > kDirectionEpsilon )
				? std::clamp( engine::network::frontier::rsDot3( toTalkerDir, rightDir ), -1.0f, 1.0f )
				: 0.0f;

		outParams.audible = ( distM < dMax ) && ( outParams.directGain > 1.0e-5f ) && !outParams.maskedByStorm;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> computeVoipAcousticRoutingFromRtTrace(
		const Vec3f& talkerPosM, const Vec3f& talkerForwardDir, const Vec3f& listenerPosM,
		const Vec3f& listenerForwardDir, const Vec3f& listenerRightDir,
		const engine::audio::frontier::AcousticEmitterTraceOutGpu& rtTrace, float roomRt60Sec,
		float stormIntensity01, float windSpeedMps, VoipAcousticRoutingParams& outParams ) const noexcept {
		const VoipAcousticQuery q = makeVoipAcousticQueryFromRtTrace(
			talkerPosM, talkerForwardDir, listenerPosM, listenerForwardDir, listenerRightDir, rtTrace,
			roomRt60Sec, stormIntensity01, windSpeedMps );
		return computeVoipAcousticRouting( q, outParams );
	}

	// ========================================================================
	// 2A. Dynamic Spatial-Hash AOI with Starvation-Free Priority Accumulator
	// ========================================================================

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> upsertAoiEntity( const AoiEntityState& entity ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( entity.entityId == kInvalidEntityId ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		if ( !engine::network::frontier::rsIsFinite( entity.position ) ||
			 !engine::network::frontier::rsIsFinite( entity.velocity ) ||
			 !std::isfinite( entity.boundingRadiusM ) || !std::isfinite( entity.importanceWeight ) ||
			 entity.boundingRadiusM < 0.0f || entity.importanceWeight < 0.0f ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}

		const int32_t cx = detail::cellCoordFor( entity.position.x, aoiInvCellSize_ );
		const int32_t cy = detail::cellCoordFor( entity.position.y, aoiInvCellSize_ );
		const int32_t cz = detail::cellCoordFor( entity.position.z, aoiInvCellSize_ );

		const uint32_t existing = aoiIdToSlot_.find( entity.entityId );
		if ( existing != kInvalidSlotSentinel ) {
			AoiSlot& slot = aoiSlots_[static_cast<size_t>( existing )];
			const bool cellChanged = ( slot.cellX != cx || slot.cellY != cy || slot.cellZ != cz );
			slot.state = entity;
			if ( cellChanged ) {
				unlinkAoiSlotFromBucket( existing );
				linkAoiSlotToBucket( existing, cx, cy, cz );
			}
			return mpOkUnit();
		}

		if ( aoiFreeStack_.empty() ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}
		const uint32_t slotIdx = aoiFreeStack_.back();
		aoiFreeStack_.pop_back();
		if ( !aoiIdToSlot_.insertOrAssign( entity.entityId, slotIdx ) ) {
			aoiFreeStack_.push_back( slotIdx );
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}

		AoiSlot& slot = aoiSlots_[static_cast<size_t>( slotIdx )];
		slot = AoiSlot{};
		slot.state = entity;
		slot.generation = nextAoiEntityGeneration();
		slot.active = true;
		linkAoiSlotToBucket( slotIdx, cx, cy, cz );
		++aoiActiveCount_;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> removeAoiClient( uint32_t clientId ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const uint32_t clientSlot = aoiClientIdToSlot_.find( clientId );
		if ( clientSlot == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		(void)aoiClientIdToSlot_.erase( clientId );
		aoiClients_[static_cast<size_t>( clientSlot )].active = false;
		aoiClients_[static_cast<size_t>( clientSlot )].clientId = 0u;
		aoiClients_[static_cast<size_t>( clientSlot )].lastQueryTick = 0ull;
		aoiClientFreeStack_.push_back( clientSlot );
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> removeAoiEntity( uint32_t entityId ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const uint32_t slotIdx = aoiIdToSlot_.find( entityId );
		if ( slotIdx == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		unlinkAoiSlotFromBucket( slotIdx );
		aoiSlots_[static_cast<size_t>( slotIdx )] = AoiSlot{};
		(void)aoiIdToSlot_.erase( entityId );
		aoiFreeStack_.push_back( slotIdx );
		if ( aoiActiveCount_ > 0u ) {
			--aoiActiveCount_;
		}
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	queryAoiForClient( const AoiClientViewer& viewer, uint64_t currentTick,
					   std::span<AoiSelectedEntity> outSelected, AoiQueryStats& outStats ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !engine::network::frontier::rsIsFinite( viewer.position ) ||
			 !engine::network::frontier::rsIsFinite( viewer.forwardDir ) ||
			 !engine::network::frontier::rsIsFinite( viewer.velocity ) ||
			 !std::isfinite( viewer.maxQueryRadiusM ) || viewer.maxQueryRadiusM < 0.0f ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}

		const float radiusM =
			( viewer.maxQueryRadiusM > 0.0f ) ? viewer.maxQueryRadiusM : config_.aoiAndMeshing.farRadiusM;
		const float radiusSq = radiusM * radiusM;
		const Vec3f fwd = engine::network::frontier::rsNormalizeOrZero( viewer.forwardDir );
		const bool hasFwd = engine::network::frontier::rsLengthSq3( fwd ) > kDirectionEpsilon;

		outStats = AoiQueryStats{};
		outStats.byteBudget = config_.aoiAndMeshing.bandwidthBudgetBytesPerTick;
		outStats.entityCap = config_.aoiAndMeshing.maxReplicatedEntitiesPerClient;

		const uint32_t clientSlot = findOrAcquireAoiClientSlot( viewer.clientId, currentTick );
		const size_t clientRowBase =
			static_cast<size_t>( clientSlot ) * static_cast<size_t>( config_.aoiAndMeshing.maxEntities );

		aoiCandidates_.clear();

		++aoiQueryVisitStamp_;
		if ( aoiQueryVisitStamp_ == 0u ) {
			std::fill( aoiVisitedStamp_.begin(), aoiVisitedStamp_.end(), 0u );
			aoiQueryVisitStamp_ = 1u;
		}
		const uint32_t stamp = aoiQueryVisitStamp_;

		auto considerSlot = [&]( uint32_t slotIdx ) noexcept {
			if ( aoiVisitedStamp_[static_cast<size_t>( slotIdx )] == stamp ) {
				return;
			}
			aoiVisitedStamp_[static_cast<size_t>( slotIdx )] = stamp;
			++outStats.totalEntitiesScanned;

			const AoiSlot& slot = aoiSlots_[static_cast<size_t>( slotIdx )];
			if ( !slot.active ) {
				return;
			}
			const Vec3f delta = slot.state.position - viewer.position;
			const float distSq = engine::network::frontier::rsLengthSq3( delta );
			if ( distSq > radiusSq ) {
				return;
			}

			++outStats.inRangeCount;
			const float distM = std::sqrt( distSq );
			const float distFactor =
				1.0f / ( 1.0f + distM / std::max( 1.0f, config_.aoiAndMeshing.nearRadiusM ) );
			const float speedMps = engine::network::frontier::rsLength3( slot.state.velocity );
			const float velFactor =
				config_.aoiAndMeshing.velocityPriorityWeight * ( speedMps / ( 1.0f + speedMps ) );

			bool inViewCone = true;
			if ( hasFwd && distM > kDirectionEpsilon ) {
				const float invD = 1.0f / distM;
				const float cosAngle = ( delta.x * fwd.x + delta.y * fwd.y + delta.z * fwd.z ) * invD;
				inViewCone = ( cosAngle >= config_.aoiAndMeshing.viewConeCosHalfAngle );
			}
			const float visBoost = inViewCone ? config_.aoiAndMeshing.visibilityPriorityBoost : 1.0f;
			const AoiClientEntityState& ce =
				aoiClientEntityStates_[clientRowBase + static_cast<size_t>( slotIdx )];
			const bool hasClientState = ( ce.entityGeneration == slot.generation );
			const uint64_t lastRepTick = hasClientState ? ce.lastReplicatedTick : 0ull;
			const float starvationAcc = hasClientState ? ce.starvationAccumulator : 0.0f;
			const uint64_t staleU64 = ( currentTick > lastRepTick ) ? ( currentTick - lastRepTick ) : 0ull;
			const uint32_t staleTicks =
				static_cast<uint32_t>( std::min<uint64_t>( staleU64, std::numeric_limits<uint32_t>::max() ) );

			const float basePriority =
				slot.state.importanceWeight *
				( config_.aoiAndMeshing.distancePriorityWeight * distFactor + velFactor ) * visBoost;
			const float effectivePriority =
				basePriority + starvationAcc +
				config_.aoiAndMeshing.stalenessPriorityWeight * static_cast<float>( staleTicks );

			aoiCandidates_.push_back( AoiCandidate{
				slotIdx,
				slot.state.entityId,
				slot.state.ownerShardId,
				distM,
				effectivePriority,
				basePriority,
				staleTicks,
				inViewCone,
			} );
		};

		// Choose between spatial-hash cell sweep and active-slot scan based on query cell volume.
		const int32_t minCx = detail::cellCoordFor( viewer.position.x - radiusM, aoiInvCellSize_ );
		const int32_t maxCx = detail::cellCoordFor( viewer.position.x + radiusM, aoiInvCellSize_ );
		const int32_t minCy = detail::cellCoordFor( viewer.position.y - radiusM, aoiInvCellSize_ );
		const int32_t maxCy = detail::cellCoordFor( viewer.position.y + radiusM, aoiInvCellSize_ );
		const int32_t minCz = detail::cellCoordFor( viewer.position.z - radiusM, aoiInvCellSize_ );
		const int32_t maxCz = detail::cellCoordFor( viewer.position.z + radiusM, aoiInvCellSize_ );

		const int64_t spanX = static_cast<int64_t>( maxCx ) - static_cast<int64_t>( minCx ) + 1ll;
		const int64_t spanY = static_cast<int64_t>( maxCy ) - static_cast<int64_t>( minCy ) + 1ll;
		const int64_t spanZ = static_cast<int64_t>( maxCz ) - static_cast<int64_t>( minCz ) + 1ll;
		const bool useCellSweep =
			( spanX > 0 && spanY > 0 && spanZ > 0 && spanX <= 32 && spanY <= 32 && spanZ <= 32 &&
			  ( spanX * spanY * spanZ ) <= static_cast<int64_t>( aoiSlots_.size() ) );

		if ( useCellSweep ) {
			for ( int32_t cz = minCz; cz <= maxCz; ++cz ) {
				for ( int32_t cy = minCy; cy <= maxCy; ++cy ) {
					for ( int32_t cx = minCx; cx <= maxCx; ++cx ) {
						const uint32_t bucket = detail::hashCellCoords( cx, cy, cz, aoiBucketMask_ );
						uint32_t slotIdx = aoiHashBuckets_[static_cast<size_t>( bucket )];
						while ( slotIdx != kInvalidSlotSentinel ) {
							const AoiSlot& slot = aoiSlots_[static_cast<size_t>( slotIdx )];
							if ( slot.cellX == cx && slot.cellY == cy && slot.cellZ == cz ) {
								considerSlot( slotIdx );
							}
							slotIdx = slot.nextInBucket;
						}
					}
				}
			}
		} else {
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( aoiSlots_.size() ); ++i ) {
				if ( aoiSlots_[static_cast<size_t>( i )].active ) {
					considerSlot( i );
				}
			}
		}

		const uint32_t bytesPerUpdate = config_.aoiAndMeshing.bytesPerEntityUpdate;
		const uint32_t budgetEntityCap = config_.aoiAndMeshing.bandwidthBudgetBytesPerTick / bytesPerUpdate;
		const size_t maxSelect = std::min<size_t>(
			{ aoiCandidates_.size(), outSelected.size(),
			  static_cast<size_t>( config_.aoiAndMeshing.maxReplicatedEntitiesPerClient ),
			  static_cast<size_t>( budgetEntityCap ) } );

		auto candOrder = []( const AoiCandidate& a, const AoiCandidate& b ) noexcept {
			if ( a.priorityScore != b.priorityScore ) {
				return a.priorityScore > b.priorityScore;
			}
			return a.entityId < b.entityId;
		};

		if ( maxSelect > 0u ) {
			std::partial_sort( aoiCandidates_.begin(),
							   aoiCandidates_.begin() + static_cast<ptrdiff_t>( maxSelect ),
							   aoiCandidates_.end(), candOrder );
		}

		// Commit selected top-K entities and accumulate per-client starvation priority for deferred ones!
		for ( size_t i = 0u; i < maxSelect; ++i ) {
			const AoiCandidate& c = aoiCandidates_[i];
			const AoiSlot& slot = aoiSlots_[static_cast<size_t>( c.slotIdx )];
			AoiClientEntityState& ce =
				aoiClientEntityStates_[clientRowBase + static_cast<size_t>( c.slotIdx )];
			ce.entityGeneration = slot.generation;
			ce.lastReplicatedTick = currentTick;
			ce.starvationAccumulator = 0.0f;

			outSelected[i] = AoiSelectedEntity{
				c.entityId,
				c.ownerShardId,
				c.distanceM,
				c.priorityScore,
				c.ticksSinceLastSent,
				static_cast<uint16_t>( bytesPerUpdate ),
				c.inViewCone,
			};
			++outStats.selectedCount;
			outStats.bytesUsed += bytesPerUpdate;
		}

		for ( size_t i = maxSelect; i < aoiCandidates_.size(); ++i ) {
			const AoiCandidate& c = aoiCandidates_[i];
			const AoiSlot& slot = aoiSlots_[static_cast<size_t>( c.slotIdx )];
			AoiClientEntityState& ce =
				aoiClientEntityStates_[clientRowBase + static_cast<size_t>( c.slotIdx )];
			if ( ce.entityGeneration != slot.generation ) {
				ce.entityGeneration = slot.generation;
				ce.lastReplicatedTick = 0ull;
				ce.starvationAccumulator = 0.0f;
			}
			ce.starvationAccumulator +=
				c.basePriority * 0.25f + config_.aoiAndMeshing.stalenessPriorityWeight;
			++outStats.deferredCount;
		}

		return mpOkUnit();
	}

	// ========================================================================
	// 2B. Seamless Server-Meshing Authority Handoff State Machine
	// ========================================================================

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	registerMeshShard( const MeshShardBounds& bounds ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !bounds.isValid() ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		if ( shardIdToSlot_.find( bounds.shardId ) != kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::DuplicateIdentifier );
		}
		if ( shardActiveCount_ >= config_.aoiAndMeshing.maxShards ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}

		const uint32_t slotIdx = shardActiveCount_;
		if ( !shardIdToSlot_.insertOrAssign( bounds.shardId, slotIdx ) ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}
		MeshShardBounds stored = bounds;
		stored.active = true;
		shards_[static_cast<size_t>( slotIdx )] = stored;
		++shardActiveCount_;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	registerMeshEntity( uint32_t entityId, uint32_t initialOwnerShardId,
						const Vec3f& initialPositionM ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( entityId == kInvalidEntityId || initialOwnerShardId == kInvalidShardId ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		if ( !engine::network::frontier::rsIsFinite( initialPositionM ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		if ( findShardById( initialOwnerShardId ) == nullptr ) {
			return mpErrUnit( MultiplayerServiceError::ShardNotFound );
		}
		if ( meshIdToSlot_.find( entityId ) != kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::DuplicateIdentifier );
		}
		if ( meshFreeStack_.empty() ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}

		const uint32_t slotIdx = meshFreeStack_.back();
		meshFreeStack_.pop_back();
		if ( !meshIdToSlot_.insertOrAssign( entityId, slotIdx ) ) {
			meshFreeStack_.push_back( slotIdx );
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}

		MeshEntityRecord& rec = meshRecords_[static_cast<size_t>( slotIdx )];
		rec = MeshEntityRecord{};
		rec.entityId = entityId;
		rec.authoritativeShardId = initialOwnerShardId;
		rec.sourceShardId = initialOwnerShardId;
		rec.targetShardId = kInvalidShardId;
		rec.handoffState = AuthorityHandoffState::LocalOwned;
		rec.epoch = 1ull;
		rec.lastPositionM = initialPositionM;
		rec.active = true;
		++meshActiveCount_;
		return mpOkUnit();
	}

	[[nodiscard]] bool isShardAuthoritativeForEntity( uint32_t entityId, uint32_t shardId ) const noexcept {
		if ( !isEnabled() || shardId == kInvalidShardId ) {
			return false;
		}
		const uint32_t slot = meshIdToSlot_.find( entityId );
		if ( slot == kInvalidSlotSentinel ) {
			return false;
		}
		const MeshEntityRecord& rec = meshRecords_[static_cast<size_t>( slot )];
		return rec.active && rec.authoritativeShardId == shardId;
	}

	[[nodiscard]] uint32_t countAuthoritativeOwners( uint32_t entityId ) const noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		uint32_t total = 0u;
		for ( uint32_t i = 0u; i < shardActiveCount_; ++i ) {
			if ( shards_[static_cast<size_t>( i )].active &&
				 isShardAuthoritativeForEntity( entityId, shards_[static_cast<size_t>( i )].shardId ) ) {
				++total;
			}
		}
		return total;
	}

	[[nodiscard]] AuthorityHandoffState getShardEntityState( uint32_t entityId,
															 uint32_t shardId ) const noexcept {
		if ( !isEnabled() || shardId == kInvalidShardId ) {
			return AuthorityHandoffState::RemoteGhost;
		}
		const uint32_t slot = meshIdToSlot_.find( entityId );
		if ( slot == kInvalidSlotSentinel ) {
			return AuthorityHandoffState::RemoteGhost;
		}
		const MeshEntityRecord& rec = meshRecords_[static_cast<size_t>( slot )];
		if ( !rec.active ) {
			return AuthorityHandoffState::RemoteGhost;
		}
		if ( rec.sourceShardId == shardId ) {
			return rec.handoffState;
		}
		if ( rec.authoritativeShardId == shardId ) {
			return AuthorityHandoffState::LocalOwned;
		}
		return AuthorityHandoffState::RemoteGhost;
	}

	// Advances the 5-state hysteresis handoff machine:
	//   LocalOwned -> BorderGhostMirrored -> TransferPrepared -> AuthorityCommitted -> RemoteGhost
	// Guaranteeing exact conservation: countAuthoritativeOwners(entityId) == 1 on EVERY tick!
	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	stepEntityAuthorityHandoff( uint32_t entityId, const Vec3f& newPositionM, uint64_t currentTick,
								HandoffStepResult& outResult ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !engine::network::frontier::rsIsFinite( newPositionM ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		const uint32_t slot = meshIdToSlot_.find( entityId );
		if ( slot == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}

		MeshEntityRecord& rec = meshRecords_[static_cast<size_t>( slot )];
		const MeshShardBounds* ownerShard = findShardById( rec.authoritativeShardId );
		if ( ownerShard == nullptr ) {
			return mpErrUnit( MultiplayerServiceError::ShardNotFound );
		}

		const AuthorityHandoffState prevState = rec.handoffState;
		const uint32_t prevOwner = rec.authoritativeShardId;
		const float marginM = config_.aoiAndMeshing.handoffMarginM;
		bool transferred = false;

		if ( rec.cooldownTicksRemaining > 0u ) {
			--rec.cooldownTicksRemaining;
		}

		const float distOutOwner = ownerShard->signedDistanceOutside( newPositionM );

		switch ( rec.handoffState ) {
			case AuthorityHandoffState::LocalOwned: {
				if ( distOutOwner >= -marginM ) {
					const uint32_t neighbor =
						findBestNeighborShard( rec.authoritativeShardId, newPositionM, marginM );
					if ( neighbor != kInvalidShardId ) {
						rec.sourceShardId = rec.authoritativeShardId;
						rec.targetShardId = neighbor;
						rec.handoffState = AuthorityHandoffState::BorderGhostMirrored;
					}
				}
				break;
			}

			case AuthorityHandoffState::BorderGhostMirrored: {
				if ( distOutOwner < -marginM ) {
					// Entity retreated safely inside owner shard: release ghost mirror.
					rec.targetShardId = kInvalidShardId;
					rec.handoffState = AuthorityHandoffState::LocalOwned;
				} else if ( rec.cooldownTicksRemaining == 0u && distOutOwner >= marginM ) {
					// Crossed strictly past hysteresis margin into neighbor shard!
					const uint32_t candidateTarget =
						findBestNeighborShard( rec.authoritativeShardId, newPositionM, 0.0f );
					if ( candidateTarget != kInvalidShardId ) {
						rec.targetShardId = candidateTarget;
						rec.prepareConfirmTicks = 0u;
						rec.handoffState = AuthorityHandoffState::TransferPrepared;
					}
				} else {
					// Update mirror target if entity slid along a corner toward another neighbor.
					const uint32_t neighbor =
						findBestNeighborShard( rec.authoritativeShardId, newPositionM, marginM );
					if ( neighbor != kInvalidShardId ) {
						rec.targetShardId = neighbor;
					}
				}
				break;
			}

			case AuthorityHandoffState::TransferPrepared: {
				const MeshShardBounds* targetShard = findShardById( rec.targetShardId );
				if ( targetShard == nullptr || distOutOwner < -marginM ) {
					// Entity pulled deep back inside source shard before commit: abort cleanly.
					rec.targetShardId = kInvalidShardId;
					rec.prepareConfirmTicks = 0u;
					rec.handoffState = AuthorityHandoffState::LocalOwned;
				} else {
					// Revalidate target shard on EVERY confirmation tick so a fast entity moving
					// through a narrow Shard B straight into Shard C retargets to C instead of committing B!
					const float distOutTarget = targetShard->signedDistanceOutside( newPositionM );
					const uint32_t currentBestTarget =
						findBestNeighborShard( rec.authoritativeShardId, newPositionM, 0.0f );
					if ( distOutTarget > 0.0f ||
						 ( currentBestTarget != kInvalidShardId && currentBestTarget != rec.targetShardId ) ) {
						rec.prepareConfirmTicks = 0u;
						if ( currentBestTarget != kInvalidShardId && distOutOwner >= marginM ) {
							rec.targetShardId = currentBestTarget;
						} else {
							const uint32_t nearestNeighbor =
								findBestNeighborShard( rec.authoritativeShardId, newPositionM, marginM );
							if ( nearestNeighbor != kInvalidShardId ) {
								rec.targetShardId = nearestNeighbor;
								rec.handoffState = AuthorityHandoffState::BorderGhostMirrored;
							} else {
								rec.targetShardId = kInvalidShardId;
								rec.handoffState = AuthorityHandoffState::LocalOwned;
							}
						}
					} else {
						++rec.prepareConfirmTicks;
						if ( rec.prepareConfirmTicks >= config_.aoiAndMeshing.handoffPrepareConfirmTicks ) {
							// Single atomic authority switch: sum(isAuthoritative) remains strictly 1!
							rec.authoritativeShardId = rec.targetShardId;
							rec.handoffState = AuthorityHandoffState::AuthorityCommitted;
							rec.prepareConfirmTicks = 0u;
							rec.cooldownTicksRemaining = config_.aoiAndMeshing.handoffCooldownTicks;
							++rec.handoffCount;
							++rec.epoch;
							transferred = true;
						}
					}
				}
				break;
			}

			case AuthorityHandoffState::AuthorityCommitted: {
				// Outgoing source shard transitions cleanly to RemoteGhost on the next tick.
				rec.handoffState = AuthorityHandoffState::RemoteGhost;
				break;
			}

			case AuthorityHandoffState::RemoteGhost: {
				// Outgoing shard retired; promote new authoritative owner into active local lifecycle.
				rec.sourceShardId = rec.authoritativeShardId;
				const MeshShardBounds* newOwner = findShardById( rec.authoritativeShardId );
				const float distOutNewOwner = ( newOwner != nullptr ) ? newOwner->signedDistanceOutside( newPositionM )
																	  : -marginM - 1.0f;
				if ( distOutNewOwner >= -marginM ) {
					const uint32_t neighbor =
						findBestNeighborShard( rec.authoritativeShardId, newPositionM, marginM );
					if ( neighbor != kInvalidShardId ) {
						rec.targetShardId = neighbor;
						rec.handoffState = AuthorityHandoffState::BorderGhostMirrored;
					} else {
						rec.targetShardId = kInvalidShardId;
						rec.handoffState = AuthorityHandoffState::LocalOwned;
					}
				} else {
					rec.targetShardId = kInvalidShardId;
					rec.handoffState = AuthorityHandoffState::LocalOwned;
				}
				break;
			}
		}

		rec.lastPositionM = newPositionM;
		rec.lastStepTick = currentTick;

		// Synchronize AOI entity position & authoritative shard if entity is also tracked in AOI.
		const uint32_t aoiSlotIdx = aoiIdToSlot_.find( entityId );
		if ( aoiSlotIdx != kInvalidSlotSentinel ) {
			AoiEntityState updated = aoiSlots_[static_cast<size_t>( aoiSlotIdx )].state;
			updated.position = newPositionM;
			updated.ownerShardId = rec.authoritativeShardId;
			updated.lastUpdatedTick = currentTick;
			(void)upsertAoiEntity( updated );
		}

		const uint32_t ownerCount = countAuthoritativeOwners( entityId );
		outResult = HandoffStepResult{
			entityId,
			rec.authoritativeShardId,
			prevOwner,
			rec.targetShardId,
			prevState,
			rec.handoffState,
			ownerCount,
			rec.handoffCount,
			rec.epoch,
			rec.handoffState != prevState,
			transferred,
		};

		if ( ownerCount != 1u ) {
			return mpErrUnit( MultiplayerServiceError::OwnershipInvariantViolated );
		}
		return mpOkUnit();
	}

	// ========================================================================
	// 3. Server-Side Lag-Compensated Rewind Hitbox Verifier
	// ========================================================================

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	recordLagCompSnapshot( const LagCompSnapshot& snapshot,
						   std::span<const HitboxPrimitive> hitboxes ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( snapshot.entityId == kInvalidEntityId ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		if ( !std::isfinite( snapshot.serverTimeMs ) ||
			 !engine::network::frontier::rsIsFinite( snapshot.rootPositionM ) ||
			 !engine::network::frontier::rsIsFinite( snapshot.velocityMps ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		if ( hitboxes.size() > static_cast<size_t>( config_.lagCompensation.maxRewindCapsulesPerEntity ) ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}
		for ( const HitboxPrimitive& prim : hitboxes ) {
			if ( !engine::network::frontier::rsIsFinite( prim.segmentA ) ||
				 !engine::network::frontier::rsIsFinite( prim.segmentB ) || !std::isfinite( prim.radiusM ) ||
				 prim.radiusM <= 0.0f ) {
				return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
			}
		}

		uint32_t entitySlot = rewindIdToSlot_.find( snapshot.entityId );
		if ( entitySlot == kInvalidSlotSentinel ) {
			if ( rewindActiveCount_ >= config_.lagCompensation.maxTrackedEntities ) {
				return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
			}
			entitySlot = rewindActiveCount_;
			if ( !rewindIdToSlot_.insertOrAssign( snapshot.entityId, entitySlot ) ) {
				return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
			}
			RewindEntityTrack& newTrack = rewindTracks_[static_cast<size_t>( entitySlot )];
			newTrack = RewindEntityTrack{};
			newTrack.entityId = snapshot.entityId;
			newTrack.active = true;
			++rewindActiveCount_;
		}

		RewindEntityTrack& track = rewindTracks_[static_cast<size_t>( entitySlot )];
		if ( track.validCount > 0u && snapshot.serverTimeMs < track.lastServerTimeMs ) {
			return mpErrUnit( MultiplayerServiceError::InvalidTimestamp );
		}

		const uint32_t histCap = config_.lagCompensation.rewindHistorySamples;
		const uint32_t ringSlot = track.writeCursor % histCap;
		RewindSnapshotMeta& meta = rewindSnapMeta_[rewindSnapMetaIndex( entitySlot, ringSlot )];
		meta.tick = snapshot.tick;
		meta.serverTimeMs = snapshot.serverTimeMs;
		meta.rootPositionM = snapshot.rootPositionM;
		meta.velocityMps = snapshot.velocityMps;
		meta.hitboxCount = static_cast<uint32_t>( hitboxes.size() );
		meta.valid = true;

		const size_t baseIdx = rewindHitboxBaseIndex( entitySlot, ringSlot );
		for ( size_t i = 0u; i < hitboxes.size(); ++i ) {
			rewindHitboxArena_[baseIdx + i] = hitboxes[i];
		}

		track.writeCursor = ( track.writeCursor + 1u ) % histCap;
		track.validCount = std::min<uint32_t>( track.validCount + 1u, histCap );
		track.lastServerTimeMs = snapshot.serverTimeMs;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	verifyLagCompRayHit( const LagCompRayQuery& query, LagCompHitResult& outResult ) const noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !std::isfinite( query.shotServerTimeMs ) || !std::isfinite( query.clientRttMs ) ||
			 !std::isfinite( query.interpDelayMs ) || !engine::network::frontier::rsIsFinite( query.rayOriginM ) ||
			 !engine::network::frontier::rsIsFinite( query.rayDir ) || !std::isfinite( query.maxRayDistanceM ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		if ( query.clientRttMs < 0.0 || query.maxRayDistanceM <= 0.0f ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		const Vec3f normDir = engine::network::frontier::rsNormalizeOrZero( query.rayDir );
		if ( engine::network::frontier::rsLengthSq3( normDir ) <= kDirectionEpsilon ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}

		outResult = LagCompHitResult{};
		const double effectiveInterpMs =
			( query.interpDelayMs >= 0.0 ) ? query.interpDelayMs : config_.lagCompensation.defaultInterpDelayMs;
		if ( query.enableLagCompensation ) {
			outResult.requestedRewindMs = query.clientRttMs * 0.5 + effectiveInterpMs;
			if ( outResult.requestedRewindMs > config_.lagCompensation.maxRewindMs ) {
				outResult.appliedRewindMs = config_.lagCompensation.maxRewindMs;
				outResult.rewindClamped = true;
			} else {
				outResult.appliedRewindMs = outResult.requestedRewindMs;
				outResult.rewindClamped = false;
			}
			outResult.resolvedTimeMs = query.shotServerTimeMs - outResult.appliedRewindMs;
		} else {
			outResult.requestedRewindMs = 0.0;
			outResult.appliedRewindMs = 0.0;
			outResult.rewindClamped = false;
			outResult.resolvedTimeMs = query.shotServerTimeMs;
		}

		const Vec3f p0 = query.rayOriginM;
		const Vec3f p1 = p0 + normDir * query.maxRayDistanceM;
		const uint32_t histCap = config_.lagCompensation.rewindHistorySamples;
		const double oldestAllowedMs = query.shotServerTimeMs - config_.lagCompensation.rewindHistoryMs;

		float bestT = 2.0f;
		uint32_t bestZonePriority = 0u;
		bool anyHistoryFound = false;

		auto testEntitySlot = [&]( uint32_t entitySlot ) noexcept {
			const RewindEntityTrack& track = rewindTracks_[static_cast<size_t>( entitySlot )];
			if ( !track.active || track.validCount == 0u || track.entityId == query.shooterEntityId ) {
				return;
			}
			anyHistoryFound = true;

			// Locate bounding historical snapshots bracketing resolvedTimeMs.
			uint32_t idxBefore = kInvalidSlotSentinel;
			double timeBefore = -std::numeric_limits<double>::infinity();
			uint32_t idxAfter = kInvalidSlotSentinel;
			double timeAfter = std::numeric_limits<double>::infinity();
			uint32_t idxOldest = kInvalidSlotSentinel;
			double timeOldest = std::numeric_limits<double>::infinity();
			uint32_t idxNewest = kInvalidSlotSentinel;
			double timeNewest = -std::numeric_limits<double>::infinity();

			for ( uint32_t k = 0u; k < track.validCount; ++k ) {
				const uint32_t ringSlot = ( track.writeCursor + histCap - 1u - k ) % histCap;
				const RewindSnapshotMeta& m = rewindSnapMeta_[rewindSnapMetaIndex( entitySlot, ringSlot )];
				if ( !m.valid ) {
					continue;
				}
				if ( m.serverTimeMs < oldestAllowedMs - 1.0e-6 ) {
					continue;
				}
				if ( m.serverTimeMs < timeOldest ) {
					timeOldest = m.serverTimeMs;
					idxOldest = ringSlot;
				}
				if ( m.serverTimeMs > timeNewest ) {
					timeNewest = m.serverTimeMs;
					idxNewest = ringSlot;
				}
				if ( m.serverTimeMs <= outResult.resolvedTimeMs && m.serverTimeMs > timeBefore ) {
					timeBefore = m.serverTimeMs;
					idxBefore = ringSlot;
				}
				if ( m.serverTimeMs >= outResult.resolvedTimeMs && m.serverTimeMs < timeAfter ) {
					timeAfter = m.serverTimeMs;
					idxAfter = ringSlot;
				}
			}

			if ( idxNewest == kInvalidSlotSentinel ) {
				return;
			}

			uint32_t snapA = idxBefore;
			uint32_t snapB = idxAfter;
			float alpha = 0.0f;
			bool interpolated = false;

			if ( !query.enableLagCompensation ) {
				snapA = idxNewest;
				snapB = idxNewest;
			} else if ( snapA != kInvalidSlotSentinel && snapB != kInvalidSlotSentinel ) {
				if ( snapA != snapB && timeAfter > timeBefore + 1.0e-9 ) {
					alpha = static_cast<float>( ( outResult.resolvedTimeMs - timeBefore ) /
												( timeAfter - timeBefore ) );
					alpha = std::clamp( alpha, 0.0f, 1.0f );
					interpolated = true;
				}
			} else if ( snapA == kInvalidSlotSentinel ) {
				snapA = idxOldest;
				snapB = idxOldest;
				outResult.rewindClamped = true;
			} else {
				snapA = idxNewest;
				snapB = idxNewest;
			}

			const RewindSnapshotMeta& metaA = rewindSnapMeta_[rewindSnapMetaIndex( entitySlot, snapA )];
			const RewindSnapshotMeta& metaB = rewindSnapMeta_[rewindSnapMetaIndex( entitySlot, snapB )];
			const Vec3f interpRoot =
				interpolated ? engine::network::frontier::rsLerp3( metaA.rootPositionM, metaB.rootPositionM, alpha )
							 : metaA.rootPositionM;
			if ( query.targetEntityId != kInvalidEntityId ) {
				outResult.rewoundRootPosM = interpRoot;
			}

			const size_t baseA = rewindHitboxBaseIndex( entitySlot, snapA );
			const size_t baseB = rewindHitboxBaseIndex( entitySlot, snapB );

			for ( uint32_t c = 0u; c < metaA.hitboxCount; ++c ) {
				HitboxPrimitive prim = rewindHitboxArena_[baseA + static_cast<size_t>( c )];
				if ( interpolated && metaB.hitboxCount > 0u ) {
					// Match hitbox primitive across bracketing snapshots by stable partId (not raw index)
					// so reordered limb arrays never interpolate mismatched body parts into phantom hits!
					const HitboxPrimitive* matchedB = nullptr;
					if ( c < metaB.hitboxCount ) {
						const HitboxPrimitive& sameIdxB = rewindHitboxArena_[baseB + static_cast<size_t>( c )];
						if ( sameIdxB.partId == prim.partId && sameIdxB.zone == prim.zone &&
							 sameIdxB.shape == prim.shape ) {
							matchedB = &sameIdxB;
						}
					}
					if ( matchedB == nullptr ) {
						for ( uint32_t j = 0u; j < metaB.hitboxCount; ++j ) {
							const HitboxPrimitive& candB = rewindHitboxArena_[baseB + static_cast<size_t>( j )];
							if ( candB.partId == prim.partId && candB.zone == prim.zone &&
								 candB.shape == prim.shape ) {
								matchedB = &candB;
								break;
							}
						}
					}
					if ( matchedB != nullptr ) {
						prim.segmentA =
							engine::network::frontier::rsLerp3( prim.segmentA, matchedB->segmentA, alpha );
						prim.segmentB =
							engine::network::frontier::rsLerp3( prim.segmentB, matchedB->segmentB, alpha );
						prim.radiusM = prim.radiusM + ( matchedB->radiusM - prim.radiusM ) * alpha;
					}
				}

				const engine::combat::ballistics::BallisticColliderGpu col =
					toBallisticColliderGpu( prim, track.entityId );
				float hitT = 2.0f;
				float nx = 0.0f;
				float ny = 0.0f;
				float nz = 1.0f;
				if ( !engine::combat::ballistics::intersectSweptSegmentCollider( p0.x, p0.y, p0.z, p1.x, p1.y,
																				 p1.z, col, hitT, nx, ny, nz ) ) {
					continue;
				}

				const uint32_t zonePrio = detail::hitboxZonePriority( prim.zone );
				const bool closer = ( hitT < bestT - 1.0e-4f );
				const bool tieHigherZone = ( std::fabs( hitT - bestT ) <= 1.0e-4f ) && ( zonePrio > bestZonePriority );
				if ( !outResult.hit || closer || tieHigherZone ) {
					bestT = hitT;
					bestZonePriority = zonePrio;
					outResult.hit = true;
					outResult.usedInterpolation = interpolated;
					outResult.hitEntityId = track.entityId;
					outResult.hitZone = prim.zone;
					outResult.hitPartId = prim.partId;
					outResult.damageMultiplier = damageMultiplierForZone( prim.zone );
					outResult.hitDistanceM = hitT * query.maxRayDistanceM;
					outResult.hitPointM = p0 + ( p1 - p0 ) * hitT;
					outResult.hitNormal = Vec3f{ nx, ny, nz };
					outResult.rewoundRootPosM = interpRoot;
				}
			}
		};

		if ( query.targetEntityId != kInvalidEntityId ) {
			const uint32_t slot = rewindIdToSlot_.find( query.targetEntityId );
			if ( slot == kInvalidSlotSentinel ) {
				return mpErrUnit( MultiplayerServiceError::EntityNotFound );
			}
			testEntitySlot( slot );
		} else {
			for ( uint32_t s = 0u; s < rewindActiveCount_; ++s ) {
				testEntitySlot( s );
			}
		}

		if ( !anyHistoryFound ) {
			return mpErrUnit( MultiplayerServiceError::HistoryEmpty );
		}
		return mpOkUnit();
	}

	// ========================================================================
	// 4. Deterministic Anti-Cheat State-Digest & Kinematic Plausibility Audit
	// ========================================================================

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	registerAntiCheatClient( uint32_t clientId, uint64_t sessionSalt, const Vec3f& initialPositionM,
							 double initialTimeMs, const Vec3f& initialVelocityMps = {},
							 const Sha256Digest& initialDigest = {} ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( clientId == 0u ) {
			return mpErrUnit( MultiplayerServiceError::InvalidArgument );
		}
		if ( !std::isfinite( initialTimeMs ) || !engine::network::frontier::rsIsFinite( initialPositionM ) ||
			 !engine::network::frontier::rsIsFinite( initialVelocityMps ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		if ( antiCheatIdToSlot_.find( clientId ) != kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::DuplicateIdentifier );
		}
		if ( antiCheatFreeStack_.empty() ) {
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}

		const uint32_t slotIdx = antiCheatFreeStack_.back();
		antiCheatFreeStack_.pop_back();
		if ( !antiCheatIdToSlot_.insertOrAssign( clientId, slotIdx ) ) {
			antiCheatFreeStack_.push_back( slotIdx );
			return mpErrUnit( MultiplayerServiceError::CapacityExceeded );
		}
		AntiCheatClientState& st = antiCheatClients_[static_cast<size_t>( slotIdx )];
		st = AntiCheatClientState{};
		st.clientId = clientId;
		st.sessionSalt = sessionSalt;
		st.lastClientTimeMs = initialTimeMs;
		st.lastPositionM = initialPositionM;
		st.lastVelocityMps = initialVelocityMps;
		st.lastAcceptedDigest = initialDigest;
		st.active = true;
		++antiCheatActiveCount_;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit> unregisterAntiCheatClient( uint32_t clientId ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const uint32_t slotIdx = antiCheatIdToSlot_.find( clientId );
		if ( slotIdx == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		antiCheatClients_[static_cast<size_t>( slotIdx )] = AntiCheatClientState{};
		(void)antiCheatIdToSlot_.erase( clientId );
		antiCheatFreeStack_.push_back( slotIdx );
		if ( antiCheatActiveCount_ > 0u ) {
			--antiCheatActiveCount_;
		}
		return mpOkUnit();
	}

	// Reclaims both Anti-Cheat and AOI client slots on disconnect so long-running player churn
	// never exhausts pre-allocated capacities (strictly 0 steady-state heap allocations).
	[[nodiscard]] MultiplayerResult<engine::fx::Unit> unregisterClient( uint32_t clientId ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const bool removedAc = static_cast<bool>( unregisterAntiCheatClient( clientId ) );
		const bool removedAoi = static_cast<bool>( removeAoiClient( clientId ) );
		if ( !removedAc && !removedAoi ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		return mpOkUnit();
	}

	// Server-authorized baseline resync after a legitimate pause, stall, respawn, or server teleport
	// so honest clients are not permanently stuck behind a stale timestamp/position baseline.
	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	resyncAntiCheatClientBaseline( uint32_t clientId, uint32_t authoritativeSequence, double authoritativeTimeMs,
								   const Vec3f& authoritativePositionM,
								   const Vec3f& authoritativeVelocityMps = {},
								   const Sha256Digest* authoritativeDigest = nullptr,
								   bool resetViolationCount = false ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		if ( !std::isfinite( authoritativeTimeMs ) ||
			 !engine::network::frontier::rsIsFinite( authoritativePositionM ) ||
			 !engine::network::frontier::rsIsFinite( authoritativeVelocityMps ) ) {
			return mpErrUnit( MultiplayerServiceError::NonFiniteInput );
		}
		const uint32_t slotIdx = antiCheatIdToSlot_.find( clientId );
		if ( slotIdx == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		AntiCheatClientState& st = antiCheatClients_[static_cast<size_t>( slotIdx )];
		st.lastSequence = authoritativeSequence;
		st.lastClientTimeMs = authoritativeTimeMs;
		st.lastPositionM = authoritativePositionM;
		st.lastVelocityMps = authoritativeVelocityMps;
		if ( authoritativeDigest != nullptr ) {
			st.lastAcceptedDigest = *authoritativeDigest;
		}
		if ( resetViolationCount ) {
			st.violationCount = 0u;
		}
		st.hasAcceptedFrame = true;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	getAntiCheatLastDigest( uint32_t clientId, Sha256Digest& outDigest ) const noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const uint32_t slot = antiCheatIdToSlot_.find( clientId );
		if ( slot == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}
		outDigest = antiCheatClients_[static_cast<size_t>( slot )].lastAcceptedDigest;
		return mpOkUnit();
	}

	[[nodiscard]] MultiplayerResult<engine::fx::Unit>
	auditAntiCheatFrame( const AntiCheatClientFrame& frame, AntiCheatAuditResult& outResult ) noexcept {
		if ( const auto err = checkActive(); err != MultiplayerServiceError::None ) {
			return mpErrUnit( err );
		}
		const uint32_t slot = antiCheatIdToSlot_.find( frame.clientId );
		if ( slot == kInvalidSlotSentinel ) {
			return mpErrUnit( MultiplayerServiceError::EntityNotFound );
		}

		AntiCheatClientState& st = antiCheatClients_[static_cast<size_t>( slot )];
		outResult = AntiCheatAuditResult{};
		uint32_t mask = 0u;

		// 1. Finite check.
		const bool allFinite = std::isfinite( frame.clientTimeMs ) &&
							   engine::network::frontier::rsIsFinite( frame.positionM ) &&
							   engine::network::frontier::rsIsFinite( frame.velocityMps ) &&
							   std::isfinite( frame.moveScale );
		if ( !allFinite ) {
			mask |= violationBit( AntiCheatViolationCode::NonFiniteState );
		} else {
			// 2. Out-of-bounds parameter tampering check.
			const float maxCoord = config_.antiCheat.maxPositionCoordM;
			if ( std::fabs( frame.positionM.x ) > maxCoord || std::fabs( frame.positionM.y ) > maxCoord ||
				 std::fabs( frame.positionM.z ) > maxCoord || frame.moveScale < 0.0f || frame.moveScale > 1.0f ) {
				mask |= violationBit( AntiCheatViolationCode::OutOfBoundsParameter );
			}
		}

		// 3. Sequence replay / gap check.
		if ( st.hasAcceptedFrame ) {
			if ( frame.sequence <= st.lastSequence ) {
				mask |= violationBit( AntiCheatViolationCode::SequenceReplay );
			} else if ( ( frame.sequence - st.lastSequence ) > config_.antiCheat.maxSequenceGap ) {
				mask |= violationBit( AntiCheatViolationCode::SequenceGapExceeded );
			}
		}

		// 4. Delta-time and kinematic plausibility check (Z-up ENU world coordinates).
		if ( allFinite ) {
			const double dtMs = frame.clientTimeMs - st.lastClientTimeMs;
			const bool isGenesisZeroDt = ( !st.hasAcceptedFrame && std::fabs( dtMs ) <= 1.0e-9 );
			if ( !isGenesisZeroDt ) {
				if ( dtMs < config_.antiCheat.minClientDtMs || dtMs > config_.antiCheat.maxClientDtMs ) {
					mask |= violationBit( AntiCheatViolationCode::InvalidDeltaTime );
				} else {
					const float dtSec = static_cast<float>( dtMs * 0.001 );
					const Vec3f dp = frame.positionM - st.lastPositionM;
					const float horizDist = std::hypot( dp.x, dp.y );
					const float vertDist = std::fabs( dp.z );
					const float totalDisp = engine::network::frontier::rsLength3( dp );
					const float horizSpeed = horizDist / dtSec;
					const float vertSpeed = vertDist / dtSec;
					const float claimedHorizSpeed = std::hypot( frame.velocityMps.x, frame.velocityMps.y );
					const float claimedVertSpeed = std::fabs( frame.velocityMps.z );
					const float accel =
						engine::network::frontier::rsLength3( frame.velocityMps - st.lastVelocityMps ) / dtSec;

					outResult.measuredHorizontalSpeedMps = std::max( horizSpeed, claimedHorizSpeed );
					outResult.measuredVerticalSpeedMps = std::max( vertSpeed, claimedVertSpeed );
					outResult.measuredAccelerationMps2 = accel;
					outResult.measuredDisplacementM = totalDisp;

					const float maxPlausibleDisp =
						std::hypot( config_.antiCheat.maxHorizontalSpeedMps,
									config_.antiCheat.maxVerticalSpeedMps ) *
							dtSec +
						config_.antiCheat.teleportDistanceToleranceM;

					if ( totalDisp > maxPlausibleDisp ) {
						mask |= violationBit( AntiCheatViolationCode::TeleportDetected );
					}
					if ( horizSpeed > config_.antiCheat.maxHorizontalSpeedMps ||
						 claimedHorizSpeed > config_.antiCheat.maxHorizontalSpeedMps * 1.02f ) {
						mask |= violationBit( AntiCheatViolationCode::HorizontalSpeedExceeded );
					}
					if ( vertSpeed > config_.antiCheat.maxVerticalSpeedMps ||
						 claimedVertSpeed > config_.antiCheat.maxVerticalSpeedMps * 1.02f ) {
						mask |= violationBit( AntiCheatViolationCode::VerticalSpeedExceeded );
					}
					if ( accel > config_.antiCheat.maxAccelerationMps2 ) {
						mask |= violationBit( AntiCheatViolationCode::AccelerationExceeded );
					}
				}
			}
		}

		// 5. FIPS 180-4 SHA-256 chain digest verification.
		const Sha256Digest expectedDigest =
			computeAntiCheatChainDigest( st.lastAcceptedDigest, frame, st.sessionSalt );
		outResult.expectedChainDigest = expectedDigest;
		if ( config_.antiCheat.requireSha256Chain && !expectedDigest.constantTimeEquals( frame.claimedChainDigest ) ) {
			mask |= violationBit( AntiCheatViolationCode::DigestChainMismatch );
		}

		outResult.violationMask = mask;
		outResult.primaryViolation = detail::selectPrimaryViolation( mask );
		outResult.valid = ( mask == 0u );

		if ( outResult.valid ) {
			st.lastSequence = frame.sequence;
			st.lastClientTimeMs = frame.clientTimeMs;
			st.lastPositionM = frame.positionM;
			st.lastVelocityMps = frame.velocityMps;
			st.lastAcceptedDigest = expectedDigest;
			st.hasAcceptedFrame = true;
		} else {
			++st.violationCount;
		}

		outResult.cumulativeViolations = st.violationCount;
		outResult.kickRecommended = ( st.violationCount >= config_.antiCheat.maxViolationsBeforeKick );
		return mpOkUnit();
	}
};

} // namespace engine::network::services

#endif // ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_HPP
