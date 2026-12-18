#pragma once
#ifndef ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_H
#define ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_H

// Pure C++20 Domain Types, Strict Mirrored JSON Config Schema, and Codec/Crypto/
// Geometry Primitives for OrraMetal Multiplayer Live-Ops Services:
//   1. Acoustically Routed Spatialized Proximity VoIP (IMA-ADPCM / G.711 mu-law,
//      VAD + hangover, adaptive jitter buffer + PLC, HardwareRtAcoustics bridge)
//   2. Dynamic Spatial-Hash AOI (starvation-free priority accumulator + bandwidth
//      budgeting) & Seamless Server-Meshing Authority Handoff with hysteresis
//   3. Server-Side Lag-Compensated Rewind Hitbox Verifier (BallisticsAndFirearms
//      capsule/sphere intersection bridge)
//   4. Deterministic Anti-Cheat SHA-256 Chain Digest & Kinematic Plausibility Audit
//
// 100% engine-generic. Zero Objective-C. Zero hard-coded policy ceilings.

#include "Engine/Audio/Frontier/HardwareRtAcoustics.h"
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::network::services {

using Vec3f = engine::network::frontier::RsVec3f;
using Sha256Digest = engine::network::frontier::Sha256Digest;

// Immutable wire/protocol constants (not policy tunables).
inline constexpr uint16_t kVoipPacketMagic16 = 0x564Fu; // "VO"
inline constexpr size_t kVoipInlinePayloadBytes = 512u;
inline constexpr uint32_t kInvalidEntityId = 0u;
inline constexpr uint32_t kInvalidShardId = 0u;
inline constexpr uint32_t kInvalidSlotSentinel = std::numeric_limits<uint32_t>::max();
inline constexpr float kDirectionEpsilon = 1.0e-6f;

inline constexpr uint8_t kVoipFlagVadActive = 1u << 0u;
inline constexpr uint8_t kVoipFlagDtxSilence = 1u << 1u;
inline constexpr uint8_t kVoipFlagMuLawCompanded = 1u << 2u;
inline constexpr uint8_t kVoipFlagKeyframe = 1u << 3u;

// Published IMA/DVI ADPCM 4-bit quantization tables (immutable ITU/IMA spec).
inline constexpr std::array<int32_t, 89> kImaStepTable = {
	7,	   8,	  9,	 10,	11,	   12,	  13,	 14,	16,	   17,	  19,	 21,	23,	   25,	  28,
	31,	   34,	  37,	 41,	45,	   50,	  55,	 60,	66,	   73,	  80,	 88,	97,	   107,	  118,
	130,   143,	  157,	 173,	190,   209,	  230,	 253,	279,   307,	  337,	 371,	408,   449,	  494,
	544,   598,	  658,	 724,	796,   876,	  963,	 1060,	1166,  1282,  1411,	 1552,	1707,  1878,  2066,
	2272,  2499,  2749,	 3024,	3327,  3660,  4026,	 4428,	4871,  5358,  5894,	 6484,	7132,  7845,  8630,
	9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

inline constexpr std::array<int8_t, 16> kImaIndexTable = {
	-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8,
};

// ============================================================================
// Error Taxonomy
// ============================================================================

enum class MultiplayerServiceError : uint8_t {
	None = 0u,
	NotInitialized = 1u,
	Disabled = 2u,
	InvalidArgument = 3u,
	NonFiniteInput = 4u,
	CapacityExceeded = 5u,
	BufferTooSmall = 6u,
	InvalidPacket = 7u,
	EntityNotFound = 8u,
	ShardNotFound = 9u,
	DuplicateIdentifier = 10u,
	InvalidHandoffTransition = 11u,
	OwnershipInvariantViolated = 12u,
	HistoryEmpty = 13u,
	InvalidTimestamp = 14u,
	DigestMismatch = 15u,
	SequenceReplay = 16u,
};

[[nodiscard]] constexpr std::string_view multiplayerServiceErrorName( MultiplayerServiceError err ) noexcept {
	switch ( err ) {
		case MultiplayerServiceError::None:
			return "None";
		case MultiplayerServiceError::NotInitialized:
			return "NotInitialized";
		case MultiplayerServiceError::Disabled:
			return "Disabled";
		case MultiplayerServiceError::InvalidArgument:
			return "InvalidArgument";
		case MultiplayerServiceError::NonFiniteInput:
			return "NonFiniteInput";
		case MultiplayerServiceError::CapacityExceeded:
			return "CapacityExceeded";
		case MultiplayerServiceError::BufferTooSmall:
			return "BufferTooSmall";
		case MultiplayerServiceError::InvalidPacket:
			return "InvalidPacket";
		case MultiplayerServiceError::EntityNotFound:
			return "EntityNotFound";
		case MultiplayerServiceError::ShardNotFound:
			return "ShardNotFound";
		case MultiplayerServiceError::DuplicateIdentifier:
			return "DuplicateIdentifier";
		case MultiplayerServiceError::InvalidHandoffTransition:
			return "InvalidHandoffTransition";
		case MultiplayerServiceError::OwnershipInvariantViolated:
			return "OwnershipInvariantViolated";
		case MultiplayerServiceError::HistoryEmpty:
			return "HistoryEmpty";
		case MultiplayerServiceError::InvalidTimestamp:
			return "InvalidTimestamp";
		case MultiplayerServiceError::DigestMismatch:
			return "DigestMismatch";
		case MultiplayerServiceError::SequenceReplay:
			return "SequenceReplay";
	}
	return "Unknown";
}

// ============================================================================
// Codec Math Helpers (ITU-T G.711 mu-law & IMA-ADPCM)
// ============================================================================

[[nodiscard]] inline uint8_t imaNearestStepIndex( int32_t absDelta ) noexcept {
	const int32_t target = std::max<int32_t>( 7, absDelta );
	uint8_t bestIdx = 0u;
	for ( size_t i = 0u; i < kImaStepTable.size(); ++i ) {
		if ( kImaStepTable[i] >= target ) {
			bestIdx = static_cast<uint8_t>( i );
			break;
		}
		bestIdx = static_cast<uint8_t>( i );
	}
	return bestIdx;
}

[[nodiscard]] inline uint8_t muLawEncodePcm16( int16_t pcm ) noexcept {
	constexpr int32_t kBias = 0x84;
	constexpr int32_t kClip = 32635;
	int32_t sample = static_cast<int32_t>( pcm );
	uint8_t sign = 0u;
	if ( sample < 0 ) {
		sign = 0x80u;
		sample = -sample;
	}
	if ( sample > kClip ) {
		sample = kClip;
	}
	sample += kBias;
	uint8_t exponent = 7u;
	for ( int32_t expMask = 0x4000; ( sample & expMask ) == 0 && exponent > 0u; --exponent, expMask >>= 1 ) {
	}
	const uint8_t mantissa = static_cast<uint8_t>( ( sample >> ( exponent + 3u ) ) & 0x0Fu );
	return static_cast<uint8_t>( ~( sign | static_cast<uint8_t>( exponent << 4u ) | mantissa ) );
}

[[nodiscard]] inline int16_t muLawDecodeToPcm16( uint8_t code ) noexcept {
	constexpr int32_t kBias = 0x84;
	const uint8_t inv = static_cast<uint8_t>( ~code );
	const int32_t sign = ( inv & 0x80u ) != 0u ? -1 : 1;
	const uint32_t exponent = static_cast<uint32_t>( ( inv >> 4u ) & 0x07u );
	const uint32_t mantissa = static_cast<uint32_t>( inv & 0x0Fu );
	int32_t sample = static_cast<int32_t>( ( ( mantissa << 3u ) + static_cast<uint32_t>( kBias ) ) << exponent );
	sample -= kBias;
	return static_cast<int16_t>( std::clamp( sign * sample, -32768, 32767 ) );
}

[[nodiscard]] inline int16_t floatSampleToPcm16( float s ) noexcept {
	if ( !std::isfinite( s ) ) {
		return 0;
	}
	const float clamped = std::clamp( s, -1.0f, 1.0f );
	const int32_t scaled = static_cast<int32_t>( std::lrintf( clamped * 32767.0f ) );
	return static_cast<int16_t>( std::clamp( scaled, -32768, 32767 ) );
}

[[nodiscard]] inline float pcm16ToFloatSample( int16_t s ) noexcept {
	return static_cast<float>( s ) * ( 1.0f / 32768.0f );
}

// ============================================================================
// 1. Spatialized Proximity VoIP Types & HardwareRtAcoustics Bridge
// ============================================================================

struct VoipPacketHeader {
	uint16_t magic = kVoipPacketMagic16;
	uint16_t senderId = 0u;
	uint32_t sequence = 0u;
	uint32_t timestampMs = 0u;
	uint16_t sampleCount = 0u;
	uint16_t payloadBytes = 0u;
	int16_t initialPredictor = 0;
	uint8_t initialStepIndex = 0u;
	uint8_t packedFlagsAndBits = 0x04u; // bits[0..3]=quantizationBits, bits[4..7]=flags

	[[nodiscard]] constexpr uint8_t quantizationBits() const noexcept {
		return static_cast<uint8_t>( packedFlagsAndBits & 0x0Fu );
	}
	[[nodiscard]] constexpr uint8_t flags() const noexcept {
		return static_cast<uint8_t>( ( packedFlagsAndBits >> 4u ) & 0x0Fu );
	}
	[[nodiscard]] constexpr bool vadActive() const noexcept {
		return ( flags() & kVoipFlagVadActive ) != 0u;
	}
	[[nodiscard]] constexpr bool isDtxSilence() const noexcept {
		return ( flags() & kVoipFlagDtxSilence ) != 0u;
	}
	[[nodiscard]] constexpr bool isMuLawCompanded() const noexcept {
		return ( flags() & kVoipFlagMuLawCompanded ) != 0u;
	}
	constexpr void setFlagsAndBits( uint8_t quantBits, uint8_t voipFlags ) noexcept {
		packedFlagsAndBits =
			static_cast<uint8_t>( ( quantBits & 0x0Fu ) | ( ( voipFlags & 0x0Fu ) << 4u ) );
	}
	[[nodiscard]] constexpr size_t totalWireBytes() const noexcept {
		return sizeof( VoipPacketHeader ) + static_cast<size_t>( payloadBytes );
	}
};

static_assert( sizeof( VoipPacketHeader ) == 20u, "VoipPacketHeader wire ABI must be exactly 20 bytes" );
static_assert( std::is_trivially_copyable_v<VoipPacketHeader>, "VoipPacketHeader must be trivially copyable" );

// Small-buffer-optimized encoded voice packet: 0 heap allocations for standard
// frame sizes (<= 512 B payload, e.g. up to 1024 4-bit ADPCM samples) and zero
// compile-time ceiling when config overrides frame_samples higher.
struct VoipEncodedPacket {
	VoipPacketHeader header{};
	std::array<uint8_t, kVoipInlinePayloadBytes> inlinePayload{};
	std::vector<uint8_t> overflowPayload{};

	[[nodiscard]] std::span<const uint8_t> payloadView() const noexcept {
		if ( !overflowPayload.empty() ) {
			return std::span<const uint8_t>( overflowPayload.data(),
											 std::min<size_t>( overflowPayload.size(), header.payloadBytes ) );
		}
		return std::span<const uint8_t>(
			inlinePayload.data(), std::min<size_t>( inlinePayload.size(), header.payloadBytes ) );
	}

	[[nodiscard]] std::span<uint8_t> preparePayloadStorage( size_t byteCount ) {
		if ( byteCount <= inlinePayload.size() ) {
			overflowPayload.clear();
			return std::span<uint8_t>( inlinePayload.data(), byteCount );
		}
		overflowPayload.resize( byteCount, 0u );
		return std::span<uint8_t>( overflowPayload.data(), byteCount );
	}

	[[nodiscard]] size_t totalWireBytes() const noexcept { return header.totalWireBytes(); }

	[[nodiscard]] float compressionRatioVsPcm16() const noexcept {
		const size_t rawBytes = static_cast<size_t>( header.sampleCount ) * sizeof( int16_t );
		const size_t wireBytes = totalWireBytes();
		if ( rawBytes == 0u || wireBytes == 0u ) {
			return 0.0f;
		}
		return static_cast<float>( rawBytes ) / static_cast<float>( wireBytes );
	}

	[[nodiscard]] float payloadCompressionRatioVsPcm16() const noexcept {
		const size_t rawBytes = static_cast<size_t>( header.sampleCount ) * sizeof( int16_t );
		if ( rawBytes == 0u || header.payloadBytes == 0u ) {
			return 0.0f;
		}
		return static_cast<float>( rawBytes ) / static_cast<float>( header.payloadBytes );
	}
};

struct VoipDecodeFrameInfo {
	uint32_t sequence = 0u;
	uint32_t samplesWritten = 0u;
	uint32_t consecutivePlcFrames = 0u;
	uint32_t bufferedFrames = 0u;
	uint32_t effectiveTargetDelayFrames = 0u;
	uint32_t outOfOrderPackets = 0u;
	uint32_t latePacketsDropped = 0u;
	float estimatedJitterFrames = 0.0f;
	float frameRmsDb = -140.0f;
	bool vadActive = false;
	bool dtxSilence = false;
	bool plcSynthesized = false;
	bool priming = false;
};

struct VoipAcousticQuery {
	Vec3f talkerPositionM{};
	Vec3f talkerForwardDir{ 1.0f, 0.0f, 0.0f };
	Vec3f listenerPositionM{};
	Vec3f listenerForwardDir{ 1.0f, 0.0f, 0.0f };
	Vec3f listenerRightDir{ 0.0f, 1.0f, 0.0f };
	float wallOcclusion01 = 0.0f;
	float wallThicknessM = 0.0f;
	float edgeDiffractionRatio01 = 0.0f;
	float roomRt60Sec = 0.35f;
	float stormIntensity01 = 0.0f;
	float windSpeedMps = 0.0f;
	float talkerDirectivity01 = 0.35f;
};

struct VoipAcousticRoutingParams {
	float distanceM = 0.0f;
	float inverseSquareGain = 0.0f;
	float directGain = 0.0f;
	float lowPassCutoffHz = 0.0f;
	float stormMaskingFloor01 = 0.0f;
	float wetReverbSend01 = 0.0f;
	float effectiveIntelligibility01 = 0.0f;
	float stereoPanNeg1To1 = 0.0f;
	std::array<float, engine::audio::frontier::kAcousticBandCount> bandTransmissionGain{};
	bool maskedByStorm = false;
	bool audible = false;
};

// Direct HardwareRtAcoustics bridge helpers.
[[nodiscard]] inline engine::audio::frontier::AcousticEmitterGpu
makeVoipAcousticEmitterGpu( const Vec3f& talkerPosM, const Vec3f& talkerForwardDir, float captureRadiusM,
							float directivity01 ) noexcept {
	const Vec3f dir = engine::network::frontier::rsNormalizeOrZero( talkerForwardDir );
	engine::audio::frontier::AcousticEmitterGpu out{};
	out.posAndRadiusM =
		engine::audio::frontier::AcousticVec4{ talkerPosM.x, talkerPosM.y, talkerPosM.z, captureRadiusM };
	out.dirAndDirectivity = engine::audio::frontier::AcousticVec4{ dir.x, dir.y, dir.z,
																   std::clamp( directivity01, 0.0f, 1.0f ) };
	return out;
}

[[nodiscard]] inline VoipAcousticQuery makeVoipAcousticQueryFromRtTrace(
	const Vec3f& talkerPosM, const Vec3f& talkerForwardDir, const Vec3f& listenerPosM,
	const Vec3f& listenerForwardDir, const Vec3f& listenerRightDir,
	const engine::audio::frontier::AcousticEmitterTraceOutGpu& rtTrace, float roomRt60Sec,
	float stormIntensity01, float windSpeedMps, float talkerDirectivity01 = 0.35f ) noexcept {
	VoipAcousticQuery q{};
	q.talkerPositionM = talkerPosM;
	q.talkerForwardDir = talkerForwardDir;
	q.listenerPositionM = listenerPosM;
	q.listenerForwardDir = listenerForwardDir;
	q.listenerRightDir = listenerRightDir;
	q.wallOcclusion01 = std::clamp( rtTrace.directOcclusion01, 0.0f, 1.0f );
	q.wallThicknessM = std::max( 0.0f, rtTrace.wallThicknessM );
	q.edgeDiffractionRatio01 = std::clamp( rtTrace.edgeDiffractionRatio01, 0.0f, 1.0f );
	q.roomRt60Sec = std::max( 0.0f, roomRt60Sec );
	q.stormIntensity01 = std::clamp( stormIntensity01, 0.0f, 1.0f );
	q.windSpeedMps = std::max( 0.0f, windSpeedMps );
	q.talkerDirectivity01 = std::clamp( talkerDirectivity01, 0.0f, 1.0f );
	return q;
}

// ============================================================================
// 2. Dynamic Spatial AOI & Seamless Server-Meshing Authority Handoff Types
// ============================================================================

struct AoiEntityState {
	uint32_t entityId = kInvalidEntityId;
	uint32_t ownerShardId = kInvalidShardId;
	Vec3f position{};
	Vec3f velocity{};
	float boundingRadiusM = 0.5f;
	float importanceWeight = 1.0f;
	uint32_t flags = 0u;
	uint64_t lastUpdatedTick = 0ull;
};

static_assert( std::is_trivially_copyable_v<AoiEntityState>, "AoiEntityState must be trivially copyable" );

struct AoiClientViewer {
	uint32_t clientId = 0u;
	Vec3f position{};
	Vec3f forwardDir{ 1.0f, 0.0f, 0.0f };
	Vec3f velocity{};
	float maxQueryRadiusM = 0.0f; // 0 => use configured far_radius_m
};

struct AoiSelectedEntity {
	uint32_t entityId = kInvalidEntityId;
	uint32_t ownerShardId = kInvalidShardId;
	float distanceM = 0.0f;
	float priorityScore = 0.0f;
	uint32_t ticksSinceLastSent = 0u;
	uint16_t serializedBytes = 0u;
	bool inViewCone = false;
};

struct AoiQueryStats {
	uint32_t totalEntitiesScanned = 0u;
	uint32_t inRangeCount = 0u;
	uint32_t selectedCount = 0u;
	uint32_t deferredCount = 0u;
	uint32_t bytesUsed = 0u;
	uint32_t byteBudget = 0u;
	uint32_t entityCap = 0u;
};

struct MeshShardBounds {
	uint32_t shardId = kInvalidShardId;
	Vec3f minM{};
	Vec3f maxM{};
	bool active = false;

	[[nodiscard]] bool isValid() const noexcept {
		return shardId != kInvalidShardId && engine::network::frontier::rsIsFinite( minM ) &&
			   engine::network::frontier::rsIsFinite( maxM ) && minM.x < maxM.x && minM.y < maxM.y &&
			   minM.z < maxM.z;
	}

	// Negative when strictly inside shard, 0 on boundary, positive when outside.
	[[nodiscard]] float signedDistanceOutside( const Vec3f& p ) const noexcept {
		const float dx = std::max( minM.x - p.x, p.x - maxM.x );
		const float dy = std::max( minM.y - p.y, p.y - maxM.y );
		const float dz = std::max( minM.z - p.z, p.z - maxM.z );
		return std::max( dx, std::max( dy, dz ) );
	}

	[[nodiscard]] bool contains( const Vec3f& p ) const noexcept {
		return p.x >= minM.x && p.x <= maxM.x && p.y >= minM.y && p.y <= maxM.y && p.z >= minM.z &&
			   p.z <= maxM.z;
	}
};

enum class AuthorityHandoffState : uint8_t {
	LocalOwned = 0u,
	BorderGhostMirrored = 1u,
	TransferPrepared = 2u,
	AuthorityCommitted = 3u,
	RemoteGhost = 4u,
};

[[nodiscard]] constexpr std::string_view authorityHandoffStateName( AuthorityHandoffState state ) noexcept {
	switch ( state ) {
		case AuthorityHandoffState::LocalOwned:
			return "LocalOwned";
		case AuthorityHandoffState::BorderGhostMirrored:
			return "BorderGhostMirrored";
		case AuthorityHandoffState::TransferPrepared:
			return "TransferPrepared";
		case AuthorityHandoffState::AuthorityCommitted:
			return "AuthorityCommitted";
		case AuthorityHandoffState::RemoteGhost:
			return "RemoteGhost";
	}
	return "Unknown";
}

struct HandoffStepResult {
	uint32_t entityId = kInvalidEntityId;
	uint32_t authoritativeShardId = kInvalidShardId;
	uint32_t previousAuthoritativeShardId = kInvalidShardId;
	uint32_t mirrorShardId = kInvalidShardId;
	AuthorityHandoffState previousState = AuthorityHandoffState::LocalOwned;
	AuthorityHandoffState currentState = AuthorityHandoffState::LocalOwned;
	uint32_t authoritativeOwnerCount = 0u;
	uint32_t handoffCount = 0u;
	uint64_t epoch = 0ull;
	bool stateChanged = false;
	bool authorityTransferred = false;
};

// ============================================================================
// 3. Lag-Compensated Rewind Hitbox Verifier Types & Ballistics Bridge
// ============================================================================

enum class HitboxZone : uint8_t {
	None = 0u,
	Head = 1u,
	Torso = 2u,
	Limb = 3u,
};

[[nodiscard]] constexpr std::string_view hitboxZoneName( HitboxZone zone ) noexcept {
	switch ( zone ) {
		case HitboxZone::None:
			return "None";
		case HitboxZone::Head:
			return "Head";
		case HitboxZone::Torso:
			return "Torso";
		case HitboxZone::Limb:
			return "Limb";
	}
	return "Unknown";
}

enum class HitboxShapeKind : uint8_t {
	Capsule = 0u,
	Sphere = 1u,
};

struct HitboxPrimitive {
	Vec3f segmentA{};
	Vec3f segmentB{};
	float radiusM = 0.15f;
	HitboxZone zone = HitboxZone::Torso;
	HitboxShapeKind shape = HitboxShapeKind::Capsule;
	uint16_t partId = 0u;
};

static_assert( std::is_trivially_copyable_v<HitboxPrimitive>, "HitboxPrimitive must be trivially copyable" );

// Direct bridge into engine::combat::ballistics swept-segment collider ABI.
[[nodiscard]] inline engine::combat::ballistics::BallisticColliderGpu
toBallisticColliderGpu( const HitboxPrimitive& prim, uint32_t colliderId ) noexcept {
	engine::combat::ballistics::BallisticColliderGpu col{};
	col.p0X = prim.segmentA.x;
	col.p0Y = prim.segmentA.y;
	col.p0Z = prim.segmentA.z;
	col.p1X = prim.segmentB.x;
	col.p1Y = prim.segmentB.y;
	col.p1Z = prim.segmentB.z;
	col.radiusOrHalfWidth = prim.radiusM;
	col.shapeKind = ( prim.shape == HitboxShapeKind::Sphere ) ? engine::combat::ballistics::kColliderSphere
															  : engine::combat::ballistics::kColliderCapsule;
	col.colliderId = colliderId;
	col.materialKind = engine::combat::ballistics::kMatFleshSoftTissue;
	return col;
}

struct LagCompSnapshot {
	uint32_t entityId = kInvalidEntityId;
	uint32_t tick = 0u;
	double serverTimeMs = 0.0;
	Vec3f rootPositionM{};
	Vec3f velocityMps{};
	uint32_t hitboxCount = 0u;
};

struct LagCompRayQuery {
	uint32_t shooterEntityId = kInvalidEntityId;
	uint32_t targetEntityId = kInvalidEntityId; // 0 => query all tracked entities except shooter
	double shotServerTimeMs = 0.0;
	double clientRttMs = 0.0;
	double interpDelayMs = -1.0; // < 0 => use configured default_interp_delay_ms
	Vec3f rayOriginM{};
	Vec3f rayDir{ 1.0f, 0.0f, 0.0f };
	float maxRayDistanceM = 500.0f;
	bool enableLagCompensation = true;
};

struct LagCompHitResult {
	bool hit = false;
	bool rewindClamped = false;
	bool usedInterpolation = false;
	uint32_t hitEntityId = kInvalidEntityId;
	HitboxZone hitZone = HitboxZone::None;
	uint16_t hitPartId = 0u;
	float damageMultiplier = 0.0f;
	float hitDistanceM = 0.0f;
	Vec3f hitPointM{};
	Vec3f hitNormal{};
	Vec3f rewoundRootPosM{};
	double requestedRewindMs = 0.0;
	double appliedRewindMs = 0.0;
	double resolvedTimeMs = 0.0;
};

// ============================================================================
// 4. Deterministic Anti-Cheat State-Digest & Kinematic Plausibility Types
// ============================================================================

enum class AntiCheatViolationCode : uint32_t {
	None = 0u,
	NonFiniteState = 1u << 0u,
	OutOfBoundsParameter = 1u << 1u,
	SequenceReplay = 1u << 2u,
	SequenceGapExceeded = 1u << 3u,
	InvalidDeltaTime = 1u << 4u,
	HorizontalSpeedExceeded = 1u << 5u,
	VerticalSpeedExceeded = 1u << 6u,
	AccelerationExceeded = 1u << 7u,
	TeleportDetected = 1u << 8u,
	DigestChainMismatch = 1u << 9u,
};

[[nodiscard]] constexpr uint32_t violationBit( AntiCheatViolationCode code ) noexcept {
	return static_cast<uint32_t>( code );
}

[[nodiscard]] constexpr bool hasViolation( uint32_t mask, AntiCheatViolationCode code ) noexcept {
	return ( mask & violationBit( code ) ) != 0u;
}

[[nodiscard]] constexpr std::string_view antiCheatViolationName( AntiCheatViolationCode code ) noexcept {
	switch ( code ) {
		case AntiCheatViolationCode::None:
			return "None";
		case AntiCheatViolationCode::NonFiniteState:
			return "NonFiniteState";
		case AntiCheatViolationCode::OutOfBoundsParameter:
			return "OutOfBoundsParameter";
		case AntiCheatViolationCode::SequenceReplay:
			return "SequenceReplay";
		case AntiCheatViolationCode::SequenceGapExceeded:
			return "SequenceGapExceeded";
		case AntiCheatViolationCode::InvalidDeltaTime:
			return "InvalidDeltaTime";
		case AntiCheatViolationCode::HorizontalSpeedExceeded:
			return "HorizontalSpeedExceeded";
		case AntiCheatViolationCode::VerticalSpeedExceeded:
			return "VerticalSpeedExceeded";
		case AntiCheatViolationCode::AccelerationExceeded:
			return "AccelerationExceeded";
		case AntiCheatViolationCode::TeleportDetected:
			return "TeleportDetected";
		case AntiCheatViolationCode::DigestChainMismatch:
			return "DigestChainMismatch";
	}
	return "Unknown";
}

struct AntiCheatClientFrame {
	uint32_t clientId = 0u;
	uint32_t sequence = 0u;
	double clientTimeMs = 0.0;
	Vec3f positionM{};
	Vec3f velocityMps{};
	uint32_t inputBits = 0u;
	float moveScale = 1.0f;
	Sha256Digest claimedChainDigest{};
};

static_assert( std::is_trivially_copyable_v<AntiCheatClientFrame>,
			   "AntiCheatClientFrame must be trivially copyable" );

struct AntiCheatAuditResult {
	bool valid = true;
	bool kickRecommended = false;
	uint32_t violationMask = 0u;
	AntiCheatViolationCode primaryViolation = AntiCheatViolationCode::None;
	uint32_t cumulativeViolations = 0u;
	float measuredHorizontalSpeedMps = 0.0f;
	float measuredVerticalSpeedMps = 0.0f;
	float measuredAccelerationMps2 = 0.0f;
	float measuredDisplacementM = 0.0f;
	Sha256Digest expectedChainDigest{};
};

namespace detail {

[[nodiscard]] inline uint32_t canonicalFloatBits( float v ) noexcept {
	return ( v == 0.0f ) ? 0u : std::bit_cast<uint32_t>( v );
}

[[nodiscard]] inline uint64_t canonicalDoubleBits( double v ) noexcept {
	return ( v == 0.0 ) ? 0ull : std::bit_cast<uint64_t>( v );
}

} // namespace detail

// Zero-allocation FIPS 180-4 SHA-256 chain digest over (prevDigest, sessionSalt, frame).
[[nodiscard]] inline Sha256Digest computeAntiCheatChainDigest( const Sha256Digest& previousDigest,
															   const AntiCheatClientFrame& frame,
															   uint64_t sessionSalt ) noexcept {
	engine::network::frontier::crypto_rs::Sha256Hasher h;
	h.update( previousDigest.bytes );
	h.updateU64Le( sessionSalt );
	h.updateU32Le( frame.clientId );
	h.updateU32Le( frame.sequence );
	h.updateU64Le( detail::canonicalDoubleBits( frame.clientTimeMs ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.positionM.x ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.positionM.y ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.positionM.z ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.velocityMps.x ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.velocityMps.y ) );
	h.updateU32Le( detail::canonicalFloatBits( frame.velocityMps.z ) );
	h.updateU32Le( frame.inputBits );
	h.updateU32Le( detail::canonicalFloatBits( frame.moveScale ) );
	return h.finalize();
}

// ============================================================================
// 5. Strict Mirrored JSON Configuration Schema (Zero Hard-Coded Policy Caps)
// ============================================================================

struct MultiplayerVoipAoiAndLagCompConfig {
	bool enabled = true;

	struct VoipConfig {
		uint32_t sampleRateHz = 16000u;
		uint32_t frameSamples = 320u;
		uint32_t quantizationBits = 4u;
		uint32_t targetBitrateBps = 64000u;
		uint32_t maxChannels = 32u;
		uint32_t jitterBufferSlots = 16u;
		uint32_t targetJitterDelayFrames = 2u;
		uint32_t maxPlcConsecutiveFrames = 8u;
		float plcDecayPerFrame = 0.82f;
		uint32_t plcCrossfadeSamples = 16u;
		uint32_t plcMinPitchLagSamples = 20u;
		uint32_t plcMaxPitchLagSamples = 160u;
		float vadThresholdDb = -38.0f;
		uint32_t vadHangoverFrames = 10u;
		float vadNoiseFloorAlpha = 0.05f;
		float referenceDistanceM = 1.0f;
		float maxAudibleDistanceM = 60.0f;
		float rolloffExponent = 2.0f;
		float unoccludedLpfHz = 7600.0f;
		float occludedMinLpfHz = 450.0f;
		float wallOcclusionLpfStrength = 1.0f;
		float stormMaskingGain = 0.75f;
		float windMaskingMaxMps = 35.0f;
		float baseReverbSend = 0.08f;
		float maxReverbSend = 0.85f;
		float reverbDistanceScaleM = 30.0f;
		float airHumidity01 = 0.50f;
	} voip{};

	struct AoiAndMeshingConfig {
		uint32_t maxEntities = 4096u;
		uint32_t hashTableBuckets = 8192u;
		float cellSizeM = 32.0f;
		float nearRadiusM = 40.0f;
		float farRadiusM = 240.0f;
		uint32_t maxReplicatedEntitiesPerClient = 64u;
		uint32_t bandwidthBudgetBytesPerTick = 4096u;
		uint32_t bytesPerEntityUpdate = 48u;
		float distancePriorityWeight = 1.0f;
		float velocityPriorityWeight = 0.35f;
		float visibilityPriorityBoost = 2.5f;
		float viewConeCosHalfAngle = 0.5f;
		float stalenessPriorityWeight = 0.60f;
		uint32_t maxShards = 64u;
		float handoffMarginM = 4.0f;
		uint32_t handoffPrepareConfirmTicks = 2u;
		uint32_t handoffCooldownTicks = 4u;
	} aoiAndMeshing{};

	struct LagCompensationConfig {
		uint32_t maxTrackedEntities = 512u;
		double rewindHistoryMs = 300.0;
		double maxRewindMs = 250.0;
		uint32_t rewindHistorySamples = 64u;
		uint32_t maxRewindCapsulesPerEntity = 8u;
		double defaultInterpDelayMs = 16.0;
		float headDamageMultiplier = 2.5f;
		float torsoDamageMultiplier = 1.0f;
		float limbDamageMultiplier = 0.65f;
	} lagCompensation{};

	struct AntiCheatConfig {
		uint32_t maxTrackedClients = 256u;
		float maxHorizontalSpeedMps = 14.0f;
		float maxVerticalSpeedMps = 22.0f;
		float maxAccelerationMps2 = 85.0f;
		float teleportDistanceToleranceM = 2.5f;
		float maxPositionCoordM = 100000.0f;
		double maxClientDtMs = 250.0;
		double minClientDtMs = 1.0;
		uint32_t maxSequenceGap = 128u;
		uint32_t maxViolationsBeforeKick = 3u;
		bool requireSha256Chain = true;
	} antiCheat{};

	[[nodiscard]] static engine::core::ConfigResult<MultiplayerVoipAoiAndLagCompConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MultiplayerVoipAoiAndLagCompConfig c{};
		c.enabled = r.requireBool( "enabled" );

		r.requireObject( "voip", [&]( engine::core::ConfigReader& v ) {
			c.voip.sampleRateHz = v.requireUintAtLeast( "sample_rate_hz", 8000u );
			c.voip.frameSamples = v.requireUint( "frame_samples", 16u, 65534u );
			c.voip.quantizationBits = v.requireUint( "quantization_bits", 4u, 8u );
			c.voip.targetBitrateBps = v.requireUintAtLeast( "target_bitrate_bps", 4000u );
			c.voip.maxChannels = v.requireUintAtLeast( "max_channels", 1u );
			c.voip.jitterBufferSlots = v.requireUintAtLeast( "jitter_buffer_slots", 2u );
			c.voip.targetJitterDelayFrames = v.requireUintAtLeast( "target_jitter_delay_frames", 1u );
			c.voip.maxPlcConsecutiveFrames = v.requireUintAtLeast( "max_plc_consecutive_frames", 1u );
			c.voip.plcDecayPerFrame = v.requireFloat( "plc_decay_per_frame", 0.05f, 0.999f );
			c.voip.plcCrossfadeSamples = v.requireUintAtLeast( "plc_crossfade_samples", 1u );
			c.voip.plcMinPitchLagSamples = v.requireUintAtLeast( "plc_min_pitch_lag_samples", 4u );
			c.voip.plcMaxPitchLagSamples = v.requireUintAtLeast( "plc_max_pitch_lag_samples", 8u );
			c.voip.vadThresholdDb = v.requireFloat( "vad_threshold_db", -96.0f, 0.0f );
			c.voip.vadHangoverFrames = v.requireUintAtLeast( "vad_hangover_frames", 0u );
			c.voip.vadNoiseFloorAlpha = v.requireFloat( "vad_noise_floor_alpha", 0.001f, 1.0f );
			c.voip.referenceDistanceM = v.requireFloatAtLeast( "reference_distance_m", 0.05f );
			c.voip.maxAudibleDistanceM = v.requireFloatAtLeast( "max_audible_distance_m", 1.0f );
			c.voip.rolloffExponent = v.requireFloatAtLeast( "rolloff_exponent", 0.25f );
			c.voip.unoccludedLpfHz = v.requireFloatAtLeast( "unoccluded_lpf_hz", 500.0f );
			c.voip.occludedMinLpfHz = v.requireFloatAtLeast( "occluded_min_lpf_hz", 80.0f );
			c.voip.wallOcclusionLpfStrength = v.requireFloatAtLeast( "wall_occlusion_lpf_strength", 0.0f );
			c.voip.stormMaskingGain = v.requireFloat( "storm_masking_gain", 0.0f, 4.0f );
			c.voip.windMaskingMaxMps = v.requireFloatAtLeast( "wind_masking_max_mps", 1.0f );
			c.voip.baseReverbSend = v.requireFloat( "base_reverb_send", 0.0f, 1.0f );
			c.voip.maxReverbSend = v.requireFloat( "max_reverb_send", 0.0f, 1.0f );
			c.voip.reverbDistanceScaleM = v.requireFloatAtLeast( "reverb_distance_scale_m", 0.5f );
			c.voip.airHumidity01 = v.requireFloat( "air_humidity_01", 0.0f, 1.0f );

			if ( v.ok() && ( c.voip.frameSamples % 2u ) != 0u ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "frame_samples",
						"frame_samples must be even for 4-bit nibble packing" );
			}
			if ( v.ok() && c.voip.quantizationBits != 4u && c.voip.quantizationBits != 8u ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "quantization_bits",
						"quantization_bits must be 4 (IMA-ADPCM) or 8 (G.711 mu-law)" );
			}
			if ( v.ok() && c.voip.targetJitterDelayFrames >= c.voip.jitterBufferSlots ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "target_jitter_delay_frames",
						"target_jitter_delay_frames must be < jitter_buffer_slots" );
			}
			if ( v.ok() && c.voip.plcCrossfadeSamples > c.voip.frameSamples ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "plc_crossfade_samples",
						"plc_crossfade_samples must be <= frame_samples" );
			}
			if ( v.ok() && !( c.voip.plcMinPitchLagSamples < c.voip.plcMaxPitchLagSamples &&
							  c.voip.plcMaxPitchLagSamples <= c.voip.frameSamples ) ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "plc_max_pitch_lag_samples",
						"must satisfy plc_min_pitch_lag_samples < plc_max_pitch_lag_samples <= frame_samples" );
			}
			if ( v.ok() && c.voip.maxAudibleDistanceM <= c.voip.referenceDistanceM ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "max_audible_distance_m",
						"max_audible_distance_m must be > reference_distance_m" );
			}
			if ( v.ok() && c.voip.occludedMinLpfHz >= c.voip.unoccludedLpfHz ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "occluded_min_lpf_hz",
						"occluded_min_lpf_hz must be < unoccluded_lpf_hz" );
			}
			if ( v.ok() && c.voip.baseReverbSend > c.voip.maxReverbSend ) {
				v.fail( engine::core::ConfigErrorCode::RangeViolation, "base_reverb_send",
						"base_reverb_send must be <= max_reverb_send" );
			}
		} );

		r.requireObject( "aoi_and_meshing", [&]( engine::core::ConfigReader& a ) {
			c.aoiAndMeshing.maxEntities = a.requireUintAtLeast( "max_entities", 1u );
			c.aoiAndMeshing.hashTableBuckets = a.requirePowerOfTwoUint( "hash_table_buckets", 16u, 1u << 24u );
			c.aoiAndMeshing.cellSizeM = a.requireFloatAtLeast( "cell_size_m", 0.5f );
			c.aoiAndMeshing.nearRadiusM = a.requireFloatAtLeast( "near_radius_m", 0.5f );
			c.aoiAndMeshing.farRadiusM = a.requireFloatAtLeast( "far_radius_m", 1.0f );
			c.aoiAndMeshing.maxReplicatedEntitiesPerClient =
				a.requireUintAtLeast( "max_replicated_entities_per_client", 1u );
			c.aoiAndMeshing.bandwidthBudgetBytesPerTick =
				a.requireUintAtLeast( "bandwidth_budget_bytes_per_tick", 16u );
			c.aoiAndMeshing.bytesPerEntityUpdate = a.requireUint( "bytes_per_entity_update", 4u, 65535u );
			c.aoiAndMeshing.distancePriorityWeight = a.requireFloatAtLeast( "distance_priority_weight", 0.0f );
			c.aoiAndMeshing.velocityPriorityWeight = a.requireFloatAtLeast( "velocity_priority_weight", 0.0f );
			c.aoiAndMeshing.visibilityPriorityBoost = a.requireFloatAtLeast( "visibility_priority_boost", 1.0f );
			c.aoiAndMeshing.viewConeCosHalfAngle = a.requireFloat( "view_cone_cos_half_angle", -1.0f, 1.0f );
			c.aoiAndMeshing.stalenessPriorityWeight =
				a.requireFloatAtLeast( "staleness_priority_weight", 0.0f );
			c.aoiAndMeshing.maxShards = a.requireUintAtLeast( "max_shards", 1u );
			c.aoiAndMeshing.handoffMarginM = a.requireFloatAtLeast( "handoff_margin_m", 0.1f );
			c.aoiAndMeshing.handoffPrepareConfirmTicks =
				a.requireUintAtLeast( "handoff_prepare_confirm_ticks", 1u );
			c.aoiAndMeshing.handoffCooldownTicks = a.requireUintAtLeast( "handoff_cooldown_ticks", 0u );

			if ( a.ok() && c.aoiAndMeshing.farRadiusM <= c.aoiAndMeshing.nearRadiusM ) {
				a.fail( engine::core::ConfigErrorCode::RangeViolation, "far_radius_m",
						"far_radius_m must be > near_radius_m" );
			}
			if ( a.ok() && c.aoiAndMeshing.bandwidthBudgetBytesPerTick < c.aoiAndMeshing.bytesPerEntityUpdate ) {
				a.fail( engine::core::ConfigErrorCode::RangeViolation, "bandwidth_budget_bytes_per_tick",
						"bandwidth_budget_bytes_per_tick must be >= bytes_per_entity_update" );
			}
		} );

		r.requireObject( "lag_compensation", [&]( engine::core::ConfigReader& l ) {
			c.lagCompensation.maxTrackedEntities = l.requireUintAtLeast( "max_tracked_entities", 1u );
			c.lagCompensation.rewindHistoryMs = l.requireDoubleAtLeast( "rewind_history_ms", 10.0 );
			c.lagCompensation.maxRewindMs = l.requireDoubleAtLeast( "max_rewind_ms", 0.0 );
			c.lagCompensation.rewindHistorySamples = l.requireUintAtLeast( "rewind_history_samples", 2u );
			c.lagCompensation.maxRewindCapsulesPerEntity =
				l.requireUintAtLeast( "max_rewind_capsules_per_entity", 1u );
			c.lagCompensation.defaultInterpDelayMs = l.requireDoubleAtLeast( "default_interp_delay_ms", 0.0 );
			c.lagCompensation.headDamageMultiplier = l.requireFloatAtLeast( "head_damage_multiplier", 0.1f );
			c.lagCompensation.torsoDamageMultiplier = l.requireFloatAtLeast( "torso_damage_multiplier", 0.1f );
			c.lagCompensation.limbDamageMultiplier = l.requireFloatAtLeast( "limb_damage_multiplier", 0.1f );

			if ( l.ok() && c.lagCompensation.maxRewindMs > c.lagCompensation.rewindHistoryMs ) {
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "max_rewind_ms",
						"max_rewind_ms must be <= rewind_history_ms" );
			}
		} );

		r.requireObject( "anti_cheat", [&]( engine::core::ConfigReader& ac ) {
			c.antiCheat.maxTrackedClients = ac.requireUintAtLeast( "max_tracked_clients", 1u );
			c.antiCheat.maxHorizontalSpeedMps = ac.requireFloatAtLeast( "max_horizontal_speed_mps", 0.1f );
			c.antiCheat.maxVerticalSpeedMps = ac.requireFloatAtLeast( "max_vertical_speed_mps", 0.1f );
			c.antiCheat.maxAccelerationMps2 = ac.requireFloatAtLeast( "max_acceleration_mps2", 1.0f );
			c.antiCheat.teleportDistanceToleranceM =
				ac.requireFloatAtLeast( "teleport_distance_tolerance_m", 0.0f );
			c.antiCheat.maxPositionCoordM = ac.requireFloatAtLeast( "max_position_coord_m", 10.0f );
			c.antiCheat.maxClientDtMs = ac.requireDoubleAtLeast( "max_client_dt_ms", 1.0 );
			c.antiCheat.minClientDtMs = ac.requireDoubleAtLeast( "min_client_dt_ms", 0.01 );
			c.antiCheat.maxSequenceGap = ac.requireUintAtLeast( "max_sequence_gap", 1u );
			c.antiCheat.maxViolationsBeforeKick = ac.requireUintAtLeast( "max_violations_before_kick", 1u );
			c.antiCheat.requireSha256Chain = ac.requireBool( "require_sha256_chain" );

			if ( ac.ok() && c.antiCheat.minClientDtMs >= c.antiCheat.maxClientDtMs ) {
				ac.fail( engine::core::ConfigErrorCode::RangeViolation, "min_client_dt_ms",
						 "min_client_dt_ms must be < max_client_dt_ms" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MultiplayerVoipAoiAndLagCompConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MultiplayerVoipAoiAndLagCompConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MultiplayerVoipAoiAndLagCompConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MultiplayerVoipAoiAndLagCompConfig>(
			"Network/Services/MultiplayerVoipAoiAndLagComp" );
	}
};

} // namespace engine::network::services

#endif // ORRA_ENGINE_NETWORK_SERVICES_MULTIPLAYER_VOIP_AOI_AND_LAG_COMP_H
