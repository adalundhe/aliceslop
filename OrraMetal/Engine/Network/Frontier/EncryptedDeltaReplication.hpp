#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::network::frontier {

// ============================================================================
// OrraMetal Frontier Encrypted Delta Replication & Lag-Compensated Transport
//
// Strictly opt-in, zero external dependencies, zero arbitrary hard caps,
// zero steady-state heap allocations on all hot paths:
//   1. RFC 8439 Bit-Exact ChaCha20-Poly1305 AEAD + 64-bit Monotonic Nonce +
//      64-bit Sliding Anti-Replay Bitmask + Constant-Time Tag Verification
//   2. Multiplexed Reliable-Ordered & Unreliable-Unsequenced Channels +
//      64-bit SACK Bitfield + RFC 6298 RTT EWMA + AIMD/BBR-Style Pacing
//   3. Zero-Alloc BitStream Delta Snapshot Quantizer (Smallest-3 Quaternions,
//      Bounded Fixed-Point Positions/Velocities, Adaptive Small-Delta Coding,
//      Dirty Field Bitmasks, Zero Unchanged Bytes Transmitted)
//   4. Starvation-Free Priority-Accumulating Spatial Relevancy LOD
//   5. Server-Authoritative Lag-Compensated Articulated Capsule/AABB Hitbox
//      History Ring with Exact Sub-Tick Interpolation & Max-Rewind Clamp
// ============================================================================

inline constexpr float kInvSqrt2 = 0.70710678118654752440f;
inline constexpr uint16_t kPacketHeaderMagic = 0x4F4Eu; // 'ON'
inline constexpr uint8_t kPacketProtocolVersion = 1u;
inline constexpr size_t kPacketHeaderBytes = 32u;
inline constexpr size_t kChaChaKeyBytes = 32u;
inline constexpr size_t kChaChaNonceBytes = 12u;
inline constexpr size_t kPoly1305TagBytes = 16u;
inline constexpr size_t kPacketOverheadBytes = kPacketHeaderBytes + kPoly1305TagBytes;
inline constexpr size_t kMinReliableFrameBytes = 8u;
inline constexpr uint8_t kPacketFlagAckOnly = 1u << 0u;
inline constexpr uint8_t kPacketFlagFromServer = 1u << 1u;
inline constexpr size_t kPoolBlockBytes = 128u;
inline constexpr uint32_t kInvalidSlotIndex = std::numeric_limits<uint32_t>::max();
inline constexpr uint16_t kInvalidBlockIndex = std::numeric_limits<uint16_t>::max();

enum class NetFrontierError : uint8_t {
	None = 0,
	NotInitialized = 1,
	InvalidArgument = 2,
	BufferTooSmall = 3,
	BufferUnderflow = 4,
	AuthTagMismatch = 5,
	InvalidHeader = 6,
	InvalidNonce = 7,
	ReplayDuplicate = 8,
	ReplayOutsideWindow = 9,
	ChannelOutOfRange = 10,
	QueueFull = 11,
	PayloadPoolFull = 12,
	EntityCapacityExceeded = 13,
	UnknownBaselineTick = 14,
	EntityNotFound = 15,
	HistoryEmpty = 16,
	RewindExceeded = 17,
};

template <class T> using NetResult = engine::fx::Result<T, NetFrontierError>;

template <class T> [[nodiscard]] inline NetResult<T> netOk( T value ) {
	return NetResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline NetResult<T> netErr( NetFrontierError err ) {
	return NetResult<T>::failure( err );
}

// ============================================================================
// Portable Math PODs (Zero Platform Lock-In, Trivially Copyable)
// ============================================================================

struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr Vec3f operator+( const Vec3f& rhs ) const noexcept {
		return Vec3f{ x + rhs.x, y + rhs.y, z + rhs.z };
	}
	[[nodiscard]] constexpr Vec3f operator-( const Vec3f& rhs ) const noexcept {
		return Vec3f{ x - rhs.x, y - rhs.y, z - rhs.z };
	}
	[[nodiscard]] constexpr Vec3f operator*( float s ) const noexcept { return Vec3f{ x * s, y * s, z * s }; }
	[[nodiscard]] constexpr bool operator==( const Vec3f& ) const noexcept = default;
};

[[nodiscard]] constexpr float dot3( Vec3f a, Vec3f b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr float lengthSq3( Vec3f v ) noexcept {
	return dot3( v, v );
}

[[nodiscard]] inline float length3( Vec3f v ) noexcept {
	return std::sqrt( lengthSq3( v ) );
}

[[nodiscard]] inline Vec3f normalize3( Vec3f v ) noexcept {
	const float l2 = lengthSq3( v );
	if ( l2 <= 1e-12f )
		return Vec3f{ 0.0f, 0.0f, 1.0f };
	const float inv = 1.0f / std::sqrt( l2 );
	return v * inv;
}

[[nodiscard]] constexpr Vec3f lerp3( Vec3f a, Vec3f b, float t ) noexcept {
	return Vec3f{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
}

struct Quatf {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;

	[[nodiscard]] constexpr bool operator==( const Quatf& ) const noexcept = default;
};

[[nodiscard]] inline Quatf normalizeQuat( Quatf q ) noexcept {
	const float l2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( l2 <= 1e-12f )
		return Quatf{ 0.0f, 0.0f, 0.0f, 1.0f };
	const float inv = 1.0f / std::sqrt( l2 );
	return Quatf{ q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

[[nodiscard]] constexpr float dotQuat( Quatf a, Quatf b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

struct Aabb3f {
	Vec3f min{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
			   std::numeric_limits<float>::max() };
	Vec3f max{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
			   -std::numeric_limits<float>::max() };

	void reset() noexcept {
		min = Vec3f{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
					 std::numeric_limits<float>::max() };
		max = Vec3f{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
					 -std::numeric_limits<float>::max() };
	}

	void expandSphere( Vec3f center, float radius ) noexcept {
		min.x = std::min( min.x, center.x - radius );
		min.y = std::min( min.y, center.y - radius );
		min.z = std::min( min.z, center.z - radius );
		max.x = std::max( max.x, center.x + radius );
		max.y = std::max( max.y, center.y + radius );
		max.z = std::max( max.z, center.z + radius );
	}

	void expandCapsule( Vec3f p0, Vec3f p1, float radius ) noexcept {
		expandSphere( p0, radius );
		expandSphere( p1, radius );
	}

	[[nodiscard]] bool rayIntersect( Vec3f origin, Vec3f dir, float maxDist, float& outTMin ) const noexcept {
		float tMin = 0.0f;
		float tMax = maxDist;
		const float o[3] = { origin.x, origin.y, origin.z };
		const float d[3] = { dir.x, dir.y, dir.z };
		const float bMin[3] = { min.x, min.y, min.z };
		const float bMax[3] = { max.x, max.y, max.z };
		for ( int axis = 0; axis < 3; ++axis ) {
			if ( std::fabs( d[axis] ) < 1e-8f ) {
				if ( o[axis] < bMin[axis] || o[axis] > bMax[axis] )
					return false;
			} else {
				const float invD = 1.0f / d[axis];
				float t0 = ( bMin[axis] - o[axis] ) * invD;
				float t1 = ( bMax[axis] - o[axis] ) * invD;
				if ( t0 > t1 )
					std::swap( t0, t1 );
				tMin = std::max( tMin, t0 );
				tMax = std::min( tMax, t1 );
				if ( tMin > tMax )
					return false;
			}
		}
		outTMin = tMin;
		return true;
	}
};

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Hard Caps)
// ============================================================================

struct EncryptedDeltaReplicationConfig {
	struct TransportConfig {
		uint32_t maxPacketBytes = 1200u;
		uint32_t channelCount = 4u;
		uint32_t reliableSendWindow = 256u;
		uint32_t reliableRecvWindow = 256u;
		uint32_t reliablePayloadPoolBytes = 32768u;
		uint32_t inflightPacketWindow = 256u;
		uint32_t fastRetransmitGap = 3u;
		double retransmitRtoMultiplier = 1.5;
		double initialRttMs = 50.0;
		double minRtoMs = 20.0;
		double maxRtoMs = 2000.0;
		double rttEwmaAlpha = 0.125;
		double rttVarBeta = 0.25;
		uint32_t initialCwndBytes = 14400u;
		uint32_t minCwndBytes = 2400u;
		uint32_t maxCwndBytes = 1048576u;
		uint32_t aimdAdditiveBytesPerAck = 1200u;
		double aimdLossBeta = 0.7;
		double pacingGain = 1.25;
	} transport{};

	struct QuantizationConfig {
		float posMinM = -2048.0f;
		float posMaxM = 2048.0f;
		uint32_t posBits = 18u;
		float velMinMps = -128.0f;
		float velMaxMps = 128.0f;
		uint32_t velBits = 12u;
		uint32_t quatCompBits = 10u;
		float posDeltaEpsM = 0.005f;
		float velDeltaEpsMps = 0.01f;
		// Minimum |dot(q_curr, q_base)| below which kDirtyRot triggers.
		// Quaternion rotation angle is 2 * acos(|dot|), so 0.99995 == 2 * acos(0.99995) ~= 1.15 deg.
		float rotDeltaDotThreshold = 0.99995f;
	} quantization{};

	struct ReplicationConfig {
		uint32_t maxEntities = 1024u;
		uint32_t baselineHistoryTicks = 16u;
		float maxRelevancyDistanceM = 250.0f;
		float viewConeCosHalfAngle = 0.5f;
		float viewConeBoost = 3.0f;
		float velocityWeight = 0.25f;
		float ownerAffinityBoost = 6.0f;
		float dirtyPriorityBoost = 4.0f;
		uint32_t bandwidthBudgetBytesPerTick = 1024u;
	} replication{};

	struct LagCompConfig {
		uint32_t maxTrackedEntities = 32u;
		uint32_t historyRingTicks = 64u;
		uint32_t maxCapsulesPerEntity = 8u;
		double maxRewindMs = 250.0;
		double serverTickRateHz = 60.0;
	} lagCompensation{};

	[[nodiscard]] static engine::core::ConfigResult<EncryptedDeltaReplicationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EncryptedDeltaReplicationConfig c{};

		r.requireObject( "transport", [&]( engine::core::ConfigReader& t ) {
			c.transport.maxPacketBytes = t.requireUintAtLeast( "max_packet_bytes", 64u );
			c.transport.channelCount = t.requireUintAtLeast( "channel_count", 1u );
			c.transport.reliableSendWindow = t.requireUintAtLeast( "reliable_send_window", 1u );
			c.transport.reliableRecvWindow = t.requireUintAtLeast( "reliable_recv_window", 1u );
			c.transport.reliablePayloadPoolBytes =
				t.requireUintAtLeast( "reliable_payload_pool_bytes", uint32_t( kPoolBlockBytes * 4u ) );
			c.transport.inflightPacketWindow = t.requireUintAtLeast( "inflight_packet_window", 8u );
			c.transport.fastRetransmitGap = t.requireUintAtLeast( "fast_retransmit_gap", 1u );
			c.transport.retransmitRtoMultiplier = t.requireDoubleAtLeast( "retransmit_rto_multiplier", 1.0 );
			c.transport.initialRttMs = t.requireDoubleAtLeast( "initial_rtt_ms", 0.5 );
			c.transport.minRtoMs = t.requireDoubleAtLeast( "min_rto_ms", 1.0 );
			c.transport.maxRtoMs = t.requireDoubleAtLeast( "max_rto_ms", 1.0 );
			c.transport.rttEwmaAlpha = t.requireDouble( "rtt_ewma_alpha", 0.001, 1.0 );
			c.transport.rttVarBeta = t.requireDouble( "rtt_var_beta", 0.001, 1.0 );
			c.transport.initialCwndBytes = t.requireUintAtLeast( "initial_cwnd_bytes", 256u );
			c.transport.minCwndBytes = t.requireUintAtLeast( "min_cwnd_bytes", 256u );
			c.transport.maxCwndBytes = t.requireUintAtLeast( "max_cwnd_bytes", 256u );
			c.transport.aimdAdditiveBytesPerAck = t.requireUintAtLeast( "aimd_additive_bytes_per_ack", 64u );
			c.transport.aimdLossBeta = t.requireDouble( "aimd_loss_beta", 0.1, 0.99 );
			c.transport.pacingGain = t.requireDoubleAtLeast( "pacing_gain", 0.25 );
			if ( t.ok() && c.transport.maxRtoMs < c.transport.minRtoMs ) {
				t.fail( engine::core::ConfigErrorCode::RangeViolation, "max_rto_ms",
						"max_rto_ms must be >= min_rto_ms" );
			}
			if ( t.ok() && ( c.transport.initialCwndBytes < c.transport.minCwndBytes ||
							 c.transport.maxCwndBytes < c.transport.initialCwndBytes ) ) {
				t.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_cwnd_bytes",
						"must satisfy min_cwnd_bytes <= initial_cwnd_bytes <= max_cwnd_bytes" );
			}
		} );

		r.requireObject( "quantization", [&]( engine::core::ConfigReader& q ) {
			c.quantization.posMinM = q.requireFloat( "pos_min_m", -1e7f, 1e7f );
			c.quantization.posMaxM = q.requireFloat( "pos_max_m", -1e7f, 1e7f );
			c.quantization.posBits = q.requireUint( "pos_bits", 4u, 24u );
			c.quantization.velMinMps = q.requireFloat( "vel_min_mps", -1e5f, 1e5f );
			c.quantization.velMaxMps = q.requireFloat( "vel_max_mps", -1e5f, 1e5f );
			c.quantization.velBits = q.requireUint( "vel_bits", 4u, 16u );
			c.quantization.quatCompBits = q.requireUint( "quat_comp_bits", 4u, 16u );
			c.quantization.posDeltaEpsM = q.requireFloatAtLeast( "pos_delta_eps_m", 0.0f );
			c.quantization.velDeltaEpsMps = q.requireFloatAtLeast( "vel_delta_eps_mps", 0.0f );
			c.quantization.rotDeltaDotThreshold = q.requireFloat( "rot_delta_dot_threshold", 0.0f, 1.0f );
			if ( q.ok() && !( c.quantization.posMaxM > c.quantization.posMinM ) ) {
				q.fail( engine::core::ConfigErrorCode::RangeViolation, "pos_max_m",
						"pos_max_m must be strictly greater than pos_min_m" );
			}
			if ( q.ok() && !( c.quantization.velMaxMps > c.quantization.velMinMps ) ) {
				q.fail( engine::core::ConfigErrorCode::RangeViolation, "vel_max_mps",
						"vel_max_mps must be strictly greater than vel_min_mps" );
			}
		} );

		r.requireObject( "replication", [&]( engine::core::ConfigReader& rep ) {
			c.replication.maxEntities = rep.requireUintAtLeast( "max_entities", 1u );
			c.replication.baselineHistoryTicks = rep.requireUintAtLeast( "baseline_history_ticks", 2u );
			c.replication.maxRelevancyDistanceM = rep.requireFloatAtLeast( "max_relevancy_distance_m", 1.0f );
			c.replication.viewConeCosHalfAngle = rep.requireFloat( "view_cone_cos_half_angle", -1.0f, 1.0f );
			c.replication.viewConeBoost = rep.requireFloatAtLeast( "view_cone_boost", 1.0f );
			c.replication.velocityWeight = rep.requireFloatAtLeast( "velocity_weight", 0.0f );
			c.replication.ownerAffinityBoost = rep.requireFloatAtLeast( "owner_affinity_boost", 1.0f );
			c.replication.dirtyPriorityBoost = rep.requireFloatAtLeast( "dirty_priority_boost", 1.0f );
			c.replication.bandwidthBudgetBytesPerTick =
				rep.requireUintAtLeast( "bandwidth_budget_bytes_per_tick", 32u );
		} );

		r.requireObject( "lag_compensation", [&]( engine::core::ConfigReader& lc ) {
			c.lagCompensation.maxTrackedEntities = lc.requireUintAtLeast( "max_tracked_entities", 1u );
			c.lagCompensation.historyRingTicks = lc.requireUintAtLeast( "history_ring_ticks", 2u );
			c.lagCompensation.maxCapsulesPerEntity = lc.requireUintAtLeast( "max_capsules_per_entity", 1u );
			c.lagCompensation.maxRewindMs = lc.requireDoubleAtLeast( "max_rewind_ms", 0.0 );
			c.lagCompensation.serverTickRateHz = lc.requireDoubleAtLeast( "server_tick_rate_hz", 1.0 );
		} );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EncryptedDeltaReplicationConfig>( std::move( st ).error() );
		return engine::core::configOk<EncryptedDeltaReplicationConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EncryptedDeltaReplicationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EncryptedDeltaReplicationConfig>(
			"Network/Frontier/EncryptedDeltaReplication" );
	}
};

// ============================================================================
// 1. Zero-Dependency RFC 8439 ChaCha20-Poly1305 AEAD
// ============================================================================

namespace crypto {

[[nodiscard]] inline uint16_t loadLe16( const uint8_t* p ) noexcept {
	return uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8u );
}

[[nodiscard]] inline uint32_t loadLe32( const uint8_t* p ) noexcept {
	return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8u ) | ( uint32_t( p[2] ) << 16u ) |
		   ( uint32_t( p[3] ) << 24u );
}

[[nodiscard]] inline uint64_t loadLe64( const uint8_t* p ) noexcept {
	return uint64_t( loadLe32( p ) ) | ( uint64_t( loadLe32( p + 4u ) ) << 32u );
}

inline void storeLe16( uint8_t* p, uint16_t v ) noexcept {
	p[0] = uint8_t( v & 0xFFu );
	p[1] = uint8_t( ( v >> 8u ) & 0xFFu );
}

inline void storeLe32( uint8_t* p, uint32_t v ) noexcept {
	p[0] = uint8_t( v & 0xFFu );
	p[1] = uint8_t( ( v >> 8u ) & 0xFFu );
	p[2] = uint8_t( ( v >> 16u ) & 0xFFu );
	p[3] = uint8_t( ( v >> 24u ) & 0xFFu );
}

inline void storeLe64( uint8_t* p, uint64_t v ) noexcept {
	storeLe32( p, uint32_t( v & 0xFFFFFFFFull ) );
	storeLe32( p + 4u, uint32_t( v >> 32u ) );
}

inline void chacha20QuarterRound( uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d ) noexcept {
	a += b;
	d ^= a;
	d = std::rotl( d, 16 );
	c += d;
	b ^= c;
	b = std::rotl( b, 12 );
	a += b;
	d ^= a;
	d = std::rotl( d, 8 );
	c += d;
	b ^= c;
	b = std::rotl( b, 7 );
}

inline void chacha20Block( const uint8_t key[kChaChaKeyBytes], uint32_t counter,
						   const uint8_t nonce[kChaChaNonceBytes], uint8_t outBlock[64] ) noexcept {
	uint32_t state[16] = {
		0x61707865u,
		0x3320646eu,
		0x79622d32u,
		0x6b206574u,
		loadLe32( key + 0u ),
		loadLe32( key + 4u ),
		loadLe32( key + 8u ),
		loadLe32( key + 12u ),
		loadLe32( key + 16u ),
		loadLe32( key + 20u ),
		loadLe32( key + 24u ),
		loadLe32( key + 28u ),
		counter,
		loadLe32( nonce + 0u ),
		loadLe32( nonce + 4u ),
		loadLe32( nonce + 8u ),
	};

	uint32_t w[16];
	std::memcpy( w, state, sizeof( w ) );

	for ( int i = 0; i < 10; ++i ) {
		chacha20QuarterRound( w[0], w[4], w[8], w[12] );
		chacha20QuarterRound( w[1], w[5], w[9], w[13] );
		chacha20QuarterRound( w[2], w[6], w[10], w[14] );
		chacha20QuarterRound( w[3], w[7], w[11], w[15] );
		chacha20QuarterRound( w[0], w[5], w[10], w[15] );
		chacha20QuarterRound( w[1], w[6], w[11], w[12] );
		chacha20QuarterRound( w[2], w[7], w[8], w[13] );
		chacha20QuarterRound( w[3], w[4], w[9], w[14] );
	}

	for ( int i = 0; i < 16; ++i )
		storeLe32( outBlock + size_t( i ) * 4u, w[i] + state[i] );
}

inline void chacha20Xor( const uint8_t key[kChaChaKeyBytes], uint32_t initialCounter,
						 const uint8_t nonce[kChaChaNonceBytes], std::span<const uint8_t> in,
						 std::span<uint8_t> out ) noexcept {
	uint8_t keystream[64];
	uint32_t counter = initialCounter;
	size_t offset = 0u;
	const size_t n = in.size();
	while ( offset < n ) {
		chacha20Block( key, counter, nonce, keystream );
		++counter;
		const size_t take = std::min<size_t>( 64u, n - offset );
		for ( size_t i = 0u; i < take; ++i )
			out[offset + i] = uint8_t( in[offset + i] ^ keystream[i] );
		offset += take;
	}
	volatile uint8_t* wipe = keystream;
	for ( size_t i = 0u; i < sizeof( keystream ); ++i )
		wipe[i] = 0u;
}

// Constant-time Poly1305 (RFC 8439 §2.5), radix 2^26 (5 limbs, zero overflow).
class Poly1305 {
	uint32_t r0_ = 0u, r1_ = 0u, r2_ = 0u, r3_ = 0u, r4_ = 0u;
	uint32_t s1_ = 0u, s2_ = 0u, s3_ = 0u, s4_ = 0u;
	uint32_t h0_ = 0u, h1_ = 0u, h2_ = 0u, h3_ = 0u, h4_ = 0u;
	uint32_t pad_[4]{ 0u, 0u, 0u, 0u };
	uint8_t buf_[16]{};
	size_t bufLen_ = 0u;

	void processBlock( const uint8_t* data, size_t len ) noexcept {
		uint8_t block[17]{};
		std::memcpy( block, data, len );
		block[len] = 1u;

		const uint32_t b0 = loadLe32( block + 0u );
		const uint32_t b1 = loadLe32( block + 4u );
		const uint32_t b2 = loadLe32( block + 8u );
		const uint32_t b3 = loadLe32( block + 12u );
		const uint32_t hibit = uint32_t( block[16] ) << 24u;

		h0_ += b0 & 0x3ffffffu;
		h1_ += ( ( b0 >> 26u ) | ( b1 << 6u ) ) & 0x3ffffffu;
		h2_ += ( ( b1 >> 20u ) | ( b2 << 12u ) ) & 0x3ffffffu;
		h3_ += ( ( b2 >> 14u ) | ( b3 << 18u ) ) & 0x3ffffffu;
		h4_ += ( b3 >> 8u ) | hibit;

		const uint64_t d0 = uint64_t( h0_ ) * r0_ + uint64_t( h1_ ) * s4_ + uint64_t( h2_ ) * s3_ +
							uint64_t( h3_ ) * s2_ + uint64_t( h4_ ) * s1_;
		uint64_t d1 = uint64_t( h0_ ) * r1_ + uint64_t( h1_ ) * r0_ + uint64_t( h2_ ) * s4_ +
					  uint64_t( h3_ ) * s3_ + uint64_t( h4_ ) * s2_;
		uint64_t d2 = uint64_t( h0_ ) * r2_ + uint64_t( h1_ ) * r1_ + uint64_t( h2_ ) * r0_ +
					  uint64_t( h3_ ) * s4_ + uint64_t( h4_ ) * s3_;
		uint64_t d3 = uint64_t( h0_ ) * r3_ + uint64_t( h1_ ) * r2_ + uint64_t( h2_ ) * r1_ +
					  uint64_t( h3_ ) * r0_ + uint64_t( h4_ ) * s4_;
		uint64_t d4 = uint64_t( h0_ ) * r4_ + uint64_t( h1_ ) * r3_ + uint64_t( h2_ ) * r2_ +
					  uint64_t( h3_ ) * r1_ + uint64_t( h4_ ) * r0_;

		uint32_t c = uint32_t( d0 >> 26u );
		h0_ = uint32_t( d0 ) & 0x3ffffffu;
		d1 += c;
		c = uint32_t( d1 >> 26u );
		h1_ = uint32_t( d1 ) & 0x3ffffffu;
		d2 += c;
		c = uint32_t( d2 >> 26u );
		h2_ = uint32_t( d2 ) & 0x3ffffffu;
		d3 += c;
		c = uint32_t( d3 >> 26u );
		h3_ = uint32_t( d3 ) & 0x3ffffffu;
		d4 += c;
		c = uint32_t( d4 >> 26u );
		h4_ = uint32_t( d4 ) & 0x3ffffffu;
		h0_ += c * 5u;
		c = h0_ >> 26u;
		h0_ &= 0x3ffffffu;
		h1_ += c;
	}

public:
	void init( const uint8_t key[32] ) noexcept {
		uint8_t rBytes[16];
		std::memcpy( rBytes, key, 16u );
		// RFC 8439 §2.5 r clamping
		rBytes[3] &= 0x0Fu;
		rBytes[7] &= 0x0Fu;
		rBytes[11] &= 0x0Fu;
		rBytes[15] &= 0x0Fu;
		rBytes[4] &= 0xFCu;
		rBytes[8] &= 0xFCu;
		rBytes[12] &= 0xFCu;

		const uint32_t t0 = loadLe32( rBytes + 0u );
		const uint32_t t1 = loadLe32( rBytes + 4u );
		const uint32_t t2 = loadLe32( rBytes + 8u );
		const uint32_t t3 = loadLe32( rBytes + 12u );

		r0_ = t0 & 0x3ffffffu;
		r1_ = ( ( t0 >> 26u ) | ( t1 << 6u ) ) & 0x3ffffffu;
		r2_ = ( ( t1 >> 20u ) | ( t2 << 12u ) ) & 0x3ffffffu;
		r3_ = ( ( t2 >> 14u ) | ( t3 << 18u ) ) & 0x3ffffffu;
		r4_ = ( t3 >> 8u ) & 0x3ffffffu;

		s1_ = r1_ * 5u;
		s2_ = r2_ * 5u;
		s3_ = r3_ * 5u;
		s4_ = r4_ * 5u;

		h0_ = h1_ = h2_ = h3_ = h4_ = 0u;
		pad_[0] = loadLe32( key + 16u );
		pad_[1] = loadLe32( key + 20u );
		pad_[2] = loadLe32( key + 24u );
		pad_[3] = loadLe32( key + 28u );
		bufLen_ = 0u;
	}

	void update( std::span<const uint8_t> data ) noexcept {
		const uint8_t* p = data.data();
		size_t rem = data.size();
		if ( rem == 0u )
			return;
		if ( bufLen_ > 0u ) {
			const size_t take = std::min<size_t>( 16u - bufLen_, rem );
			std::memcpy( buf_ + bufLen_, p, take );
			bufLen_ += take;
			p += take;
			rem -= take;
			if ( bufLen_ == 16u ) {
				processBlock( buf_, 16u );
				bufLen_ = 0u;
			}
		}
		while ( rem >= 16u ) {
			processBlock( p, 16u );
			p += 16u;
			rem -= 16u;
		}
		if ( rem > 0u ) {
			std::memcpy( buf_, p, rem );
			bufLen_ = rem;
		}
	}

	void updatePad16( size_t length ) noexcept {
		const size_t padLen = ( 16u - ( length & 15u ) ) & 15u;
		if ( padLen > 0u ) {
			static constexpr uint8_t kZeros[16]{};
			update( std::span<const uint8_t>( kZeros, padLen ) );
		}
	}

	void finish( uint8_t tag[kPoly1305TagBytes] ) noexcept {
		if ( bufLen_ > 0u ) {
			processBlock( buf_, bufLen_ );
			bufLen_ = 0u;
		}

		// Complete carry propagation so limbs are strictly normalized.
		uint32_t c = h1_ >> 26u;
		h1_ &= 0x3ffffffu;
		h2_ += c;
		c = h2_ >> 26u;
		h2_ &= 0x3ffffffu;
		h3_ += c;
		c = h3_ >> 26u;
		h3_ &= 0x3ffffffu;
		h4_ += c;
		c = h4_ >> 26u;
		h4_ &= 0x3ffffffu;
		h0_ += c * 5u;
		c = h0_ >> 26u;
		h0_ &= 0x3ffffffu;
		h1_ += c;
		c = h1_ >> 26u;
		h1_ &= 0x3ffffffu;
		h2_ += c;
		c = h2_ >> 26u;
		h2_ &= 0x3ffffffu;
		h3_ += c;
		c = h3_ >> 26u;
		h3_ &= 0x3ffffffu;
		h4_ += c;

		// Compute g = h + 5 - 2^130 = h - (2^130 - 5).
		uint32_t g0 = h0_ + 5u;
		c = g0 >> 26u;
		g0 &= 0x3ffffffu;
		uint32_t g1 = h1_ + c;
		c = g1 >> 26u;
		g1 &= 0x3ffffffu;
		uint32_t g2 = h2_ + c;
		c = g2 >> 26u;
		g2 &= 0x3ffffffu;
		uint32_t g3 = h3_ + c;
		c = g3 >> 26u;
		g3 &= 0x3ffffffu;
		const uint32_t g4 = h4_ + c - ( 1u << 26u );

		// Constant-time select: if h < p (g4 bit 31 == 1), select h; else select g.
		uint32_t mask = ( g4 >> 31u ) - 1u;
		g0 &= mask;
		g1 &= mask;
		g2 &= mask;
		g3 &= mask;
		const uint32_t g4Masked = g4 & mask;
		mask = ~mask;
		h0_ = ( h0_ & mask ) | g0;
		h1_ = ( h1_ & mask ) | g1;
		h2_ = ( h2_ & mask ) | g2;
		h3_ = ( h3_ & mask ) | g3;
		h4_ = ( h4_ & mask ) | g4Masked;

		// Pack to 128 bits and add s mod 2^128.
		uint32_t f0 = ( h0_ ) | ( h1_ << 26u );
		uint32_t f1 = ( h1_ >> 6u ) | ( h2_ << 20u );
		uint32_t f2 = ( h2_ >> 12u ) | ( h3_ << 14u );
		uint32_t f3 = ( h3_ >> 18u ) | ( h4_ << 8u );

		uint64_t acc = uint64_t( f0 ) + pad_[0];
		f0 = uint32_t( acc );
		acc = uint64_t( f1 ) + pad_[1] + ( acc >> 32u );
		f1 = uint32_t( acc );
		acc = uint64_t( f2 ) + pad_[2] + ( acc >> 32u );
		f2 = uint32_t( acc );
		acc = uint64_t( f3 ) + pad_[3] + ( acc >> 32u );
		f3 = uint32_t( acc );

		storeLe32( tag + 0u, f0 );
		storeLe32( tag + 4u, f1 );
		storeLe32( tag + 8u, f2 );
		storeLe32( tag + 12u, f3 );
	}
};

inline void poly1305Mac( const uint8_t key[32], std::span<const uint8_t> msg,
						 uint8_t tag[kPoly1305TagBytes] ) noexcept {
	Poly1305 ctx;
	ctx.init( key );
	ctx.update( msg );
	ctx.finish( tag );
}

[[nodiscard]] inline bool constantTimeEqual16( const uint8_t a[kPoly1305TagBytes],
											   const uint8_t b[kPoly1305TagBytes] ) noexcept {
	volatile uint8_t diff = 0u;
	for ( size_t i = 0u; i < kPoly1305TagBytes; ++i )
		diff = uint8_t( diff | uint8_t( a[i] ^ b[i] ) );
	std::atomic_signal_fence( std::memory_order_seq_cst );
	return diff == 0u;
}

inline void aeadEncrypt( const uint8_t key[kChaChaKeyBytes], const uint8_t nonce[kChaChaNonceBytes],
						 std::span<const uint8_t> aad, std::span<const uint8_t> plaintext,
						 std::span<uint8_t> ciphertextOut, uint8_t tagOut[kPoly1305TagBytes] ) noexcept {
	uint8_t otkBlock[64];
	chacha20Block( key, 0u, nonce, otkBlock );

	chacha20Xor( key, 1u, nonce, plaintext, ciphertextOut );

	Poly1305 poly;
	poly.init( otkBlock );
	poly.update( aad );
	poly.updatePad16( aad.size() );
	poly.update( ciphertextOut.subspan( 0u, plaintext.size() ) );
	poly.updatePad16( plaintext.size() );
	uint8_t lens[16];
	storeLe64( lens, uint64_t( aad.size() ) );
	storeLe64( lens + 8u, uint64_t( plaintext.size() ) );
	poly.update( lens );
	poly.finish( tagOut );

	volatile uint8_t* wipe = otkBlock;
	for ( size_t i = 0u; i < sizeof( otkBlock ); ++i )
		wipe[i] = 0u;
}

[[nodiscard]] inline bool aeadDecrypt( const uint8_t key[kChaChaKeyBytes],
									   const uint8_t nonce[kChaChaNonceBytes], std::span<const uint8_t> aad,
									   std::span<const uint8_t> ciphertext,
									   const uint8_t tagIn[kPoly1305TagBytes],
									   std::span<uint8_t> plaintextOut ) noexcept {
	uint8_t otkBlock[64];
	chacha20Block( key, 0u, nonce, otkBlock );

	Poly1305 poly;
	poly.init( otkBlock );
	poly.update( aad );
	poly.updatePad16( aad.size() );
	poly.update( ciphertext );
	poly.updatePad16( ciphertext.size() );
	uint8_t lens[16];
	storeLe64( lens, uint64_t( aad.size() ) );
	storeLe64( lens + 8u, uint64_t( ciphertext.size() ) );
	poly.update( lens );

	uint8_t expectedTag[kPoly1305TagBytes];
	poly.finish( expectedTag );

	volatile uint8_t* wipe = otkBlock;
	for ( size_t i = 0u; i < sizeof( otkBlock ); ++i )
		wipe[i] = 0u;

	if ( !constantTimeEqual16( expectedTag, tagIn ) ) {
		if ( !plaintextOut.empty() )
			std::memset( plaintextOut.data(), 0, std::min( plaintextOut.size(), ciphertext.size() ) );
		return false;
	}

	chacha20Xor( key, 1u, nonce, ciphertext, plaintextOut );
	return true;
}

} // namespace crypto

// ============================================================================
// 2. Authenticated Multiplexed Transport (Anti-Replay + SACK + RTT + Pacing)
// ============================================================================

enum class ChannelMode : uint8_t {
	ReliableOrdered = 0,
	UnreliableUnsequenced = 1,
};

enum class PeerRole : uint8_t {
	Client = 0,
	Server = 1,
};

struct TransportTelemetry {
	uint64_t packetsSent = 0u;
	uint64_t packetsReceived = 0u;
	uint64_t packetsAcked = 0u;
	uint64_t packetsLostDetected = 0u;
	uint64_t reliableRetransmits = 0u;
	uint64_t authFailures = 0u;
	uint64_t replayRejects = 0u;
	double srttMs = 50.0;
	double rttVarMs = 25.0;
	double minRttMs = 50.0;
	double rtoMs = 150.0;
	uint32_t cwndBytes = 14400u;
	uint32_t bytesInFlight = 0u;
	double pacingRateBytesPerSec = 0.0;
};

namespace detail {

// Zero-allocation block-chained payload pool (128B blocks, O(k) alloc/free, no fragmentation).
class BlockPayloadPool {
	std::vector<uint8_t> storage_{};
	std::vector<uint16_t> nextBlock_{};
	uint16_t freeHead_ = kInvalidBlockIndex;
	uint32_t freeCount_ = 0u;
	uint32_t totalBlocks_ = 0u;

public:
	void init( size_t poolBytes ) {
		const size_t blocks =
			std::min<size_t>( std::max<size_t>( 4u, ( poolBytes + kPoolBlockBytes - 1u ) / kPoolBlockBytes ),
							  size_t( kInvalidBlockIndex ) );
		totalBlocks_ = uint32_t( blocks );
		storage_.assign( blocks * kPoolBlockBytes, 0u );
		nextBlock_.resize( blocks );
		for ( size_t i = 0u; i + 1u < blocks; ++i )
			nextBlock_[i] = uint16_t( i + 1u );
		nextBlock_[blocks - 1u] = kInvalidBlockIndex;
		freeHead_ = 0u;
		freeCount_ = totalBlocks_;
	}

	[[nodiscard]] bool write( std::span<const uint8_t> src, uint16_t& outHead ) noexcept {
		const uint32_t needed =
			src.empty() ? 1u : uint32_t( ( src.size() + kPoolBlockBytes - 1u ) / kPoolBlockBytes );
		if ( needed > freeCount_ )
			return false;
		uint16_t head = kInvalidBlockIndex;
		uint16_t prev = kInvalidBlockIndex;
		size_t offset = 0u;
		for ( uint32_t b = 0u; b < needed; ++b ) {
			const uint16_t blk = freeHead_;
			freeHead_ = nextBlock_[blk];
			--freeCount_;
			nextBlock_[blk] = kInvalidBlockIndex;
			if ( head == kInvalidBlockIndex )
				head = blk;
			else
				nextBlock_[prev] = blk;
			prev = blk;
			if ( offset < src.size() ) {
				const size_t take = std::min<size_t>( kPoolBlockBytes, src.size() - offset );
				std::memcpy( storage_.data() + size_t( blk ) * kPoolBlockBytes, src.data() + offset, take );
				offset += take;
			}
		}
		outHead = head;
		return true;
	}

	void read( uint16_t head, uint16_t len, uint8_t* dst ) const noexcept {
		uint16_t blk = head;
		size_t offset = 0u;
		while ( blk != kInvalidBlockIndex && offset < len ) {
			const size_t take = std::min<size_t>( kPoolBlockBytes, size_t( len ) - offset );
			std::memcpy( dst + offset, storage_.data() + size_t( blk ) * kPoolBlockBytes, take );
			offset += take;
			blk = nextBlock_[blk];
		}
	}

	void release( uint16_t& head ) noexcept {
		uint16_t blk = head;
		while ( blk != kInvalidBlockIndex ) {
			const uint16_t nxt = nextBlock_[blk];
			nextBlock_[blk] = freeHead_;
			freeHead_ = blk;
			++freeCount_;
			blk = nxt;
		}
		head = kInvalidBlockIndex;
	}

	[[nodiscard]] uint32_t freeBlocks() const noexcept { return freeCount_; }

	[[nodiscard]] static uint32_t blocksNeeded( size_t bytes ) noexcept {
		return bytes == 0u ? 1u : uint32_t( ( bytes + kPoolBlockBytes - 1u ) / kPoolBlockBytes );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return storage_.capacity() * sizeof( uint8_t ) + nextBlock_.capacity() * sizeof( uint16_t );
	}
};

} // namespace detail

class AuthenticatedTransport {
	struct ReliableSendSlot {
		uint32_t seq = 0u;
		uint16_t payloadHead = kInvalidBlockIndex;
		uint16_t payloadLen = 0u;
		uint64_t lastPacketSeq = 0u;
		double lastSentMs = -1e18;
		bool active = false;
		bool acked = false;
		bool needsRetransmit = false;
	};

	struct ReliableRecvSlot {
		uint32_t seq = 0u;
		uint16_t payloadHead = kInvalidBlockIndex;
		uint16_t payloadLen = 0u;
		bool occupied = false;
	};

	struct UnreliableQueueSlot {
		uint8_t channelId = 0u;
		uint16_t payloadHead = kInvalidBlockIndex;
		uint16_t payloadLen = 0u;
		bool occupied = false;
	};

	struct InflightReliableRef {
		uint64_t packetSeq = 0u;
		uint32_t reliableSeq = 0u;
		uint8_t channelId = 0u;
	};

	struct StagedReliableFrame {
		uint32_t seq = 0u;
		uint16_t payloadHead = kInvalidBlockIndex;
		uint16_t payloadLen = 0u;
		uint8_t channelId = 0u;
	};

	struct InflightPacket {
		uint64_t packetSeq = 0u;
		double sentTimeMs = 0.0;
		uint32_t packetBytes = 0u;
		uint32_t refStart = 0u;
		uint16_t refCount = 0u;
		bool active = false;
		bool acked = false;
		bool lost = false;
	};

	EncryptedDeltaReplicationConfig::TransportConfig cfg_{};
	std::array<uint8_t, kChaChaKeyBytes> txKey_{};
	std::array<uint8_t, kChaChaKeyBytes> rxKey_{};
	std::array<uint8_t, 4> txSalt_{};
	std::array<uint8_t, 4> rxSalt_{};
	PeerRole role_ = PeerRole::Client;
	bool initialized_ = false;

	std::vector<ChannelMode> channelModes_{};

	// Preallocated reliable channels (flat: channel * window + slot)
	std::vector<ReliableSendSlot> relSendSlots_{};
	std::vector<uint32_t> relSendBase_{};
	std::vector<uint32_t> relSendNext_{};

	std::vector<ReliableRecvSlot> relRecvSlots_{};
	std::vector<uint32_t> relRecvNextExpected_{};

	// Preallocated unreliable send queue & per-channel unreliable receive rings
	std::vector<UnreliableQueueSlot> unrelSendQueue_{};
	uint32_t unrelSendHead_ = 0u;
	uint32_t unrelSendTail_ = 0u;
	uint32_t unrelSendCount_ = 0u;

	std::vector<UnreliableQueueSlot> unrelRecvSlots_{};
	std::vector<uint32_t> unrelRecvHead_{};
	std::vector<uint32_t> unrelRecvTail_{};
	std::vector<uint32_t> unrelRecvCount_{};
	uint32_t unrelRecvCapPerChannel_ = 0u;

	detail::BlockPayloadPool sendPool_{};
	detail::BlockPayloadPool recvPool_{};
	detail::BlockPayloadPool unrelRecvPool_{};

	// In-flight packets & SACK refs
	std::vector<InflightPacket> inflightPackets_{};
	std::vector<InflightReliableRef> inflightRefs_{};
	uint32_t inflightRefCursor_ = 0u;

	// Monotonic 64-bit packet nonce & 64-bit anti-replay sliding window
	uint64_t nextSendPacketSeq_ = 1u;
	uint64_t highestRecvPacketSeq_ = 0u;
	uint64_t recvAntiReplayMask_ = 0u;
	bool ackDirty_ = false;

	// Scratch buffers (zero steady-state allocs)
	std::vector<uint8_t> scratchPlain_{};
	std::vector<StagedReliableFrame> scratchStagedRel_{};

	// RTT EWMA + AIMD/BBR pacing state
	bool hasRttSample_ = false;
	double srttMs_ = 50.0;
	double rttVarMs_ = 25.0;
	double minRttMs_ = 1e9;
	double rtoMs_ = 150.0;
	uint32_t cwndBytes_ = 14400u;
	uint32_t bytesInFlight_ = 0u;
	double pacingTokensBytes_ = 14400.0;
	double lastPacingUpdateMs_ = 0.0;
	bool hasPacingTime_ = false;

	TransportTelemetry telemetry_{};

	static void deriveDirectionalMaterial( std::span<const uint8_t, kChaChaKeyBytes> masterKey,
										   std::span<const uint8_t, 4> sessionSalt, PeerRole role,
										   std::array<uint8_t, kChaChaKeyBytes>& txKeyOut,
										   std::array<uint8_t, 4>& txSaltOut,
										   std::array<uint8_t, kChaChaKeyBytes>& rxKeyOut,
										   std::array<uint8_t, 4>& rxSaltOut ) noexcept {
		uint8_t c2sNonce[kChaChaNonceBytes] = {
			'C', '2', 'S', '!', sessionSalt[0], sessionSalt[1], sessionSalt[2], sessionSalt[3],
			'K', 'E', 'Y', '0' };
		uint8_t s2cNonce[kChaChaNonceBytes] = {
			'S', '2', 'C', '!', sessionSalt[0], sessionSalt[1], sessionSalt[2], sessionSalt[3],
			'K', 'E', 'Y', '1' };
		uint8_t c2sBlock[64];
		uint8_t s2cBlock[64];
		crypto::chacha20Block( masterKey.data(), 0u, c2sNonce, c2sBlock );
		crypto::chacha20Block( masterKey.data(), 0u, s2cNonce, s2cBlock );

		// Force disjoint direction parity bit on byte 0 so c2sSalt != s2cSalt unconditionally.
		c2sBlock[32] = uint8_t( c2sBlock[32] & 0xFEu );
		s2cBlock[32] = uint8_t( s2cBlock[32] | 0x01u );

		const uint8_t* txSrc = ( role == PeerRole::Client ) ? c2sBlock : s2cBlock;
		const uint8_t* rxSrc = ( role == PeerRole::Client ) ? s2cBlock : c2sBlock;
		std::memcpy( txKeyOut.data(), txSrc, kChaChaKeyBytes );
		std::memcpy( txSaltOut.data(), txSrc + kChaChaKeyBytes, 4u );
		std::memcpy( rxKeyOut.data(), rxSrc, kChaChaKeyBytes );
		std::memcpy( rxSaltOut.data(), rxSrc + kChaChaKeyBytes, 4u );

		volatile uint8_t* wipeA = c2sBlock;
		volatile uint8_t* wipeB = s2cBlock;
		for ( size_t i = 0u; i < sizeof( c2sBlock ); ++i ) {
			wipeA[i] = 0u;
			wipeB[i] = 0u;
		}
	}

	static void makeNonce( const std::array<uint8_t, 4>& salt, uint64_t packetSeq,
						   uint8_t nonceOut[kChaChaNonceBytes] ) noexcept {
		std::memcpy( nonceOut, salt.data(), 4u );
		crypto::storeLe64( nonceOut + 4u, packetSeq );
	}

	// RFC 1982 signed-difference wraparound comparators for 32-bit reliable sequence numbers.
	[[nodiscard]] static constexpr bool seqGreater( uint32_t a, uint32_t b ) noexcept {
		return static_cast<int32_t>( a - b ) > 0;
	}

	[[nodiscard]] static constexpr bool seqLess( uint32_t a, uint32_t b ) noexcept {
		return static_cast<int32_t>( a - b ) < 0;
	}

	[[nodiscard]] static constexpr bool seqGreaterEq( uint32_t a, uint32_t b ) noexcept {
		return static_cast<int32_t>( a - b ) >= 0;
	}

	[[nodiscard]] bool hasPendingReliableLocked() const noexcept {
		const uint32_t win = cfg_.reliableSendWindow;
		for ( uint32_t ch = 0u; ch < cfg_.channelCount; ++ch ) {
			if ( channelModes_[ch] != ChannelMode::ReliableOrdered )
				continue;
			for ( uint32_t seq = relSendBase_[ch]; seqLess( seq, relSendNext_[ch] ); ++seq ) {
				const ReliableSendSlot& slot = relSendSlots_[size_t( ch ) * win + ( seq % win )];
				if ( slot.active && !slot.acked && slot.needsRetransmit )
					return true;
			}
		}
		return false;
	}

	void updatePacingTokens( double nowMs ) noexcept {
		if ( !hasPacingTime_ ) {
			hasPacingTime_ = true;
			lastPacingUpdateMs_ = nowMs;
			pacingTokensBytes_ = double( std::min<uint32_t>( cwndBytes_, cfg_.maxPacketBytes * 4u ) );
			return;
		}
		const double dtSec = std::max( 0.0, ( nowMs - lastPacingUpdateMs_ ) * 0.001 );
		lastPacingUpdateMs_ = nowMs;
		const double rttSec = std::max( srttMs_ * 0.001, 0.001 );
		const double pacingRate = ( double( cwndBytes_ ) / rttSec ) * cfg_.pacingGain;
		telemetry_.pacingRateBytesPerSec = pacingRate;
		const double maxBurst = double( std::max<uint32_t>( cwndBytes_, cfg_.maxPacketBytes * 2u ) );
		pacingTokensBytes_ = std::min( maxBurst, pacingTokensBytes_ + dtSec * pacingRate );
	}

	void onRttSample( double sampleMs ) noexcept {
		sampleMs = std::max( 0.05, sampleMs );
		minRttMs_ = std::min( minRttMs_, sampleMs );
		if ( !hasRttSample_ ) {
			hasRttSample_ = true;
			srttMs_ = sampleMs;
			rttVarMs_ = sampleMs * 0.5;
		} else {
			const double diff = std::fabs( srttMs_ - sampleMs );
			rttVarMs_ = ( 1.0 - cfg_.rttVarBeta ) * rttVarMs_ + cfg_.rttVarBeta * diff;
			srttMs_ = ( 1.0 - cfg_.rttEwmaAlpha ) * srttMs_ + cfg_.rttEwmaAlpha * sampleMs;
		}
		rtoMs_ = std::clamp( ( srttMs_ + std::max( 1.0, 4.0 * rttVarMs_ ) ) * cfg_.retransmitRtoMultiplier,
							 cfg_.minRtoMs, cfg_.maxRtoMs );
		telemetry_.srttMs = srttMs_;
		telemetry_.rttVarMs = rttVarMs_;
		telemetry_.minRttMs = minRttMs_;
		telemetry_.rtoMs = rtoMs_;
	}

	void ackReliableMessage( uint8_t ch, uint32_t seq ) noexcept {
		if ( ch >= cfg_.channelCount )
			return;
		const uint32_t win = cfg_.reliableSendWindow;
		if ( seqLess( seq, relSendBase_[ch] ) || seqGreaterEq( seq, relSendNext_[ch] ) )
			return;
		ReliableSendSlot& slot = relSendSlots_[size_t( ch ) * win + ( seq % win )];
		if ( slot.active && slot.seq == seq && !slot.acked ) {
			slot.acked = true;
			slot.needsRetransmit = false;
			sendPool_.release( slot.payloadHead );
			while ( seqLess( relSendBase_[ch], relSendNext_[ch] ) ) {
				ReliableSendSlot& baseSlot = relSendSlots_[size_t( ch ) * win + ( relSendBase_[ch] % win )];
				if ( !baseSlot.active || !baseSlot.acked )
					break;
				baseSlot.active = false;
				baseSlot.acked = false;
				++relSendBase_[ch];
			}
		}
	}

	void markPacketLost( InflightPacket& pkt ) noexcept {
		if ( !pkt.active || pkt.acked || pkt.lost )
			return;
		pkt.lost = true;
		++telemetry_.packetsLostDetected;
		bytesInFlight_ = ( bytesInFlight_ >= pkt.packetBytes ) ? ( bytesInFlight_ - pkt.packetBytes ) : 0u;
		cwndBytes_ =
			std::max<uint32_t>( cfg_.minCwndBytes, uint32_t( double( cwndBytes_ ) * cfg_.aimdLossBeta ) );
		telemetry_.cwndBytes = cwndBytes_;
		telemetry_.bytesInFlight = bytesInFlight_;

		const uint32_t win = cfg_.reliableSendWindow;
		const size_t totalRefs = inflightRefs_.size();
		for ( uint16_t i = 0u; i < pkt.refCount; ++i ) {
			const InflightReliableRef& ref = inflightRefs_[( pkt.refStart + i ) % totalRefs];
			if ( ref.packetSeq != pkt.packetSeq )
				continue;
			if ( ref.channelId < cfg_.channelCount &&
				 seqGreaterEq( ref.reliableSeq, relSendBase_[ref.channelId] ) &&
				 seqLess( ref.reliableSeq, relSendNext_[ref.channelId] ) ) {
				ReliableSendSlot& slot =
					relSendSlots_[size_t( ref.channelId ) * win + ( ref.reliableSeq % win )];
				if ( slot.active && slot.seq == ref.reliableSeq && !slot.acked &&
					 slot.lastPacketSeq == pkt.packetSeq ) {
					slot.needsRetransmit = true;
				}
			}
		}
	}

	void processIncomingSack( uint64_t ackSeq, uint64_t ackBitfield, double nowMs ) noexcept {
		if ( ackSeq == 0u )
			return;

		const size_t win = inflightPackets_.size();
		for ( size_t i = 0u; i < win; ++i ) {
			InflightPacket& pkt = inflightPackets_[i];
			if ( !pkt.active || pkt.acked )
				continue;

			bool isAcked = false;
			if ( pkt.packetSeq == ackSeq ) {
				isAcked = true;
			} else if ( pkt.packetSeq < ackSeq ) {
				const uint64_t delta = ackSeq - pkt.packetSeq;
				if ( delta <= 64u && ( ackBitfield & ( 1ull << ( delta - 1u ) ) ) != 0u )
					isAcked = true;
			}

			if ( isAcked ) {
				pkt.acked = true;
				++telemetry_.packetsAcked;
				if ( !pkt.lost ) {
					bytesInFlight_ =
						( bytesInFlight_ >= pkt.packetBytes ) ? ( bytesInFlight_ - pkt.packetBytes ) : 0u;
					onRttSample( nowMs - pkt.sentTimeMs );
					// AIMD additive increase proportional to acked packet size.
					const uint64_t inc = std::max<uint64_t>(
						1ull, ( uint64_t( cfg_.aimdAdditiveBytesPerAck ) * pkt.packetBytes ) /
								  std::max<uint64_t>( cwndBytes_, 1ull ) );
					cwndBytes_ =
						uint32_t( std::min<uint64_t>( cfg_.maxCwndBytes, uint64_t( cwndBytes_ ) + inc ) );
					telemetry_.cwndBytes = cwndBytes_;
					telemetry_.bytesInFlight = bytesInFlight_;
				}
				const size_t totalRefs = inflightRefs_.size();
				for ( uint16_t r = 0u; r < pkt.refCount; ++r ) {
					const InflightReliableRef& ref = inflightRefs_[( pkt.refStart + r ) % totalRefs];
					if ( ref.packetSeq != pkt.packetSeq )
						continue;
					ackReliableMessage( ref.channelId, ref.reliableSeq );
				}
				pkt.active = false;
			} else if ( !pkt.lost && pkt.packetSeq < ackSeq &&
						( ackSeq - pkt.packetSeq ) >= uint64_t( cfg_.fastRetransmitGap ) ) {
				markPacketLost( pkt );
			}
		}
	}

	void checkTimeouts( double nowMs ) noexcept {
		for ( InflightPacket& pkt : inflightPackets_ ) {
			if ( pkt.active && !pkt.acked && !pkt.lost && ( nowMs - pkt.sentTimeMs ) >= rtoMs_ ) {
				markPacketLost( pkt );
			}
		}
	}

public:
	NetResult<engine::fx::Unit> init( const EncryptedDeltaReplicationConfig::TransportConfig& cfg,
									  std::span<const uint8_t, kChaChaKeyBytes> key,
									  std::span<const uint8_t, 4> sessionSalt,
									  std::span<const ChannelMode> modes, PeerRole role = PeerRole::Client ) {
		if ( cfg.maxPacketBytes <= kPacketOverheadBytes + 16u ||
			 cfg.maxPacketBytes > 65535u + kPacketOverheadBytes || cfg.channelCount == 0u ||
			 cfg.reliableSendWindow == 0u || cfg.reliableRecvWindow == 0u || cfg.inflightPacketWindow == 0u ||
			 modes.size() != cfg.channelCount ) {
			return netErr<engine::fx::Unit>( NetFrontierError::InvalidArgument );
		}
		cfg_ = cfg;
		role_ = role;
		deriveDirectionalMaterial( key, sessionSalt, role_, txKey_, txSalt_, rxKey_, rxSalt_ );
		channelModes_.assign( modes.begin(), modes.end() );

		const size_t totalSendSlots = size_t( cfg_.channelCount ) * size_t( cfg_.reliableSendWindow );
		const size_t totalRecvSlots = size_t( cfg_.channelCount ) * size_t( cfg_.reliableRecvWindow );
		relSendSlots_.assign( totalSendSlots, ReliableSendSlot{} );
		relSendBase_.assign( cfg_.channelCount, 0u );
		relSendNext_.assign( cfg_.channelCount, 0u );
		relRecvSlots_.assign( totalRecvSlots, ReliableRecvSlot{} );
		relRecvNextExpected_.assign( cfg_.channelCount, 0u );

		const uint32_t unrelSendCap = std::max<uint32_t>( 32u, cfg_.reliableSendWindow );
		unrelSendQueue_.assign( unrelSendCap, UnreliableQueueSlot{} );
		unrelSendHead_ = unrelSendTail_ = unrelSendCount_ = 0u;

		unrelRecvCapPerChannel_ = std::max<uint32_t>( 32u, cfg_.reliableRecvWindow );
		unrelRecvSlots_.assign( size_t( cfg_.channelCount ) * size_t( unrelRecvCapPerChannel_ ),
								UnreliableQueueSlot{} );
		unrelRecvHead_.assign( cfg_.channelCount, 0u );
		unrelRecvTail_.assign( cfg_.channelCount, 0u );
		unrelRecvCount_.assign( cfg_.channelCount, 0u );

		sendPool_.init( cfg_.reliablePayloadPoolBytes );
		recvPool_.init( cfg_.reliablePayloadPoolBytes );
		unrelRecvPool_.init( cfg_.reliablePayloadPoolBytes );

		const size_t maxPlainBytes = cfg_.maxPacketBytes - kPacketOverheadBytes;
		const size_t maxRefsPerPacket = std::max<size_t>( 1u, maxPlainBytes / kMinReliableFrameBytes );
		inflightPackets_.assign( cfg_.inflightPacketWindow, InflightPacket{} );
		inflightRefs_.assign( size_t( cfg_.inflightPacketWindow ) * maxRefsPerPacket, InflightReliableRef{} );
		inflightRefCursor_ = 0u;

		scratchPlain_.assign( maxPlainBytes, 0u );
		scratchStagedRel_.assign( maxRefsPerPacket, StagedReliableFrame{} );

		nextSendPacketSeq_ = 1u;
		highestRecvPacketSeq_ = 0u;
		recvAntiReplayMask_ = 0u;
		ackDirty_ = false;

		hasRttSample_ = false;
		srttMs_ = cfg_.initialRttMs;
		rttVarMs_ = cfg_.initialRttMs * 0.5;
		minRttMs_ = cfg_.initialRttMs;
		rtoMs_ = std::clamp( ( srttMs_ + 4.0 * rttVarMs_ ) * cfg_.retransmitRtoMultiplier, cfg_.minRtoMs,
							 cfg_.maxRtoMs );
		cwndBytes_ = cfg_.initialCwndBytes;
		bytesInFlight_ = 0u;
		pacingTokensBytes_ = double( std::min<uint32_t>( cwndBytes_, cfg_.maxPacketBytes * 4u ) );
		hasPacingTime_ = false;
		lastPacingUpdateMs_ = 0.0;

		telemetry_ = TransportTelemetry{};
		telemetry_.srttMs = srttMs_;
		telemetry_.rttVarMs = rttVarMs_;
		telemetry_.minRttMs = minRttMs_;
		telemetry_.rtoMs = rtoMs_;
		telemetry_.cwndBytes = cwndBytes_;

		initialized_ = true;
		return netOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] size_t maxMessagePayloadBytes() const noexcept {
		if ( !initialized_ )
			return 0u;
		return scratchPlain_.size() > 8u ? ( scratchPlain_.size() - 8u ) : 0u;
	}

	[[nodiscard]] NetResult<uint32_t> enqueueMessage( uint8_t channelId,
													  std::span<const uint8_t> payload ) noexcept {
		if ( !initialized_ )
			return netErr<uint32_t>( NetFrontierError::NotInitialized );
		if ( channelId >= cfg_.channelCount )
			return netErr<uint32_t>( NetFrontierError::ChannelOutOfRange );
		if ( payload.size() > maxMessagePayloadBytes() )
			return netErr<uint32_t>( NetFrontierError::BufferTooSmall );

		if ( channelModes_[channelId] == ChannelMode::ReliableOrdered ) {
			const uint32_t win = cfg_.reliableSendWindow;
			if ( relSendNext_[channelId] - relSendBase_[channelId] >= win )
				return netErr<uint32_t>( NetFrontierError::QueueFull );
			uint16_t head = kInvalidBlockIndex;
			if ( !sendPool_.write( payload, head ) )
				return netErr<uint32_t>( NetFrontierError::PayloadPoolFull );
			const uint32_t seq = relSendNext_[channelId]++;
			ReliableSendSlot& slot = relSendSlots_[size_t( channelId ) * win + ( seq % win )];
			slot.seq = seq;
			slot.payloadHead = head;
			slot.payloadLen = uint16_t( payload.size() );
			slot.lastPacketSeq = 0u;
			slot.lastSentMs = -1e18;
			slot.active = true;
			slot.acked = false;
			slot.needsRetransmit = true;
			return netOk<uint32_t>( seq );
		}

		if ( unrelSendCount_ >= unrelSendQueue_.size() )
			return netErr<uint32_t>( NetFrontierError::QueueFull );
		uint16_t head = kInvalidBlockIndex;
		if ( !sendPool_.write( payload, head ) )
			return netErr<uint32_t>( NetFrontierError::PayloadPoolFull );
		UnreliableQueueSlot& slot = unrelSendQueue_[unrelSendTail_];
		slot.channelId = channelId;
		slot.payloadHead = head;
		slot.payloadLen = uint16_t( payload.size() );
		slot.occupied = true;
		unrelSendTail_ = uint32_t( ( unrelSendTail_ + 1u ) % unrelSendQueue_.size() );
		++unrelSendCount_;
		return netOk<uint32_t>( 0u );
	}

	[[nodiscard]] bool hasPendingSendWork( double nowMs ) noexcept {
		if ( !initialized_ )
			return false;
		checkTimeouts( nowMs );
		if ( ackDirty_ || unrelSendCount_ > 0u )
			return true;
		const uint32_t win = cfg_.reliableSendWindow;
		for ( uint32_t ch = 0u; ch < cfg_.channelCount; ++ch ) {
			if ( channelModes_[ch] != ChannelMode::ReliableOrdered )
				continue;
			for ( uint32_t seq = relSendBase_[ch]; seqLess( seq, relSendNext_[ch] ); ++seq ) {
				const ReliableSendSlot& slot = relSendSlots_[size_t( ch ) * win + ( seq % win )];
				if ( slot.active && !slot.acked && slot.needsRetransmit )
					return true;
			}
		}
		return false;
	}

	// Builds one AEAD-encrypted outgoing packet directly into caller buffer (0 heap allocs).
	// Returns bytes written (0 if paced/cwnd-limited or nothing to send).
	[[nodiscard]] NetResult<size_t> buildOutgoingPacket( double nowMs, std::span<uint8_t> outPacket,
														 bool forceAckOnly = false ) noexcept {
		if ( !initialized_ )
			return netErr<size_t>( NetFrontierError::NotInitialized );
		if ( outPacket.size() < cfg_.maxPacketBytes )
			return netErr<size_t>( NetFrontierError::BufferTooSmall );
		if ( nextSendPacketSeq_ == std::numeric_limits<uint64_t>::max() )
			return netErr<size_t>( NetFrontierError::InvalidNonce );

		updatePacingTokens( nowMs );
		checkTimeouts( nowMs );

		const size_t maxPlain = scratchPlain_.size();
		size_t plainOff = 0u;

		const uint64_t pktSeq = nextSendPacketSeq_;
		const uint32_t refStart = inflightRefCursor_;
		uint16_t refCount = 0u;
		const size_t totalRefs = inflightRefs_.size();
		const uint32_t win = cfg_.reliableSendWindow;

		const uint32_t cwndRemaining = ( cwndBytes_ > bytesInFlight_ ) ? ( cwndBytes_ - bytesInFlight_ ) : 0u;
		const size_t cwndPlainCap =
			( cwndRemaining > kPacketOverheadBytes )
				? std::min<size_t>( maxPlain, size_t( cwndRemaining - kPacketOverheadBytes ) )
				: 0u;
		const bool allowData =
			( ( bytesInFlight_ == 0u ) || ( cwndPlainCap > 0u ) ) && ( pacingTokensBytes_ >= 1.0 );
		auto canFitFrame = [&]( size_t frameBytes ) noexcept -> bool {
			if ( plainOff + frameBytes > maxPlain )
				return false;
			if ( plainOff + frameBytes <= cwndPlainCap )
				return true;
			return ( bytesInFlight_ == 0u && plainOff == 0u );
		};

		auto hasAnyFittingFrame = [&]() noexcept -> bool {
			for ( uint32_t ch = 0u; ch < cfg_.channelCount; ++ch ) {
				if ( channelModes_[ch] != ChannelMode::ReliableOrdered )
					continue;
				for ( uint32_t seq = relSendBase_[ch]; seqLess( seq, relSendNext_[ch] ); ++seq ) {
					const ReliableSendSlot& slot = relSendSlots_[size_t( ch ) * win + ( seq % win )];
					if ( !slot.active || slot.acked || !slot.needsRetransmit )
						continue;
					const size_t frameBytes = kMinReliableFrameBytes + size_t( slot.payloadLen );
					if ( canFitFrame( frameBytes ) )
						return true;
					break;
				}
			}
			if ( unrelSendCount_ > 0u ) {
				const UnreliableQueueSlot& slot = unrelSendQueue_[unrelSendHead_];
				const size_t frameBytes = 4u + size_t( slot.payloadLen );
				if ( canFitFrame( frameBytes ) )
					return true;
			}
			return false;
		};

		// Verify at least one queued frame actually fits cwndPlainCap BEFORE evicting reuseSlot!
		if ( allowData && hasAnyFittingFrame() ) {
			InflightPacket& reuseSlot = inflightPackets_[pktSeq % inflightPackets_.size()];
			if ( reuseSlot.active && !reuseSlot.acked && !reuseSlot.lost ) {
				markPacketLost( reuseSlot );
				reuseSlot.active = false;
			}

			// Pack pending / retransmitted reliable frames first.
			for ( uint32_t ch = 0u; ch < cfg_.channelCount; ++ch ) {
				if ( channelModes_[ch] != ChannelMode::ReliableOrdered )
					continue;
				for ( uint32_t seq = relSendBase_[ch]; seqLess( seq, relSendNext_[ch] ); ++seq ) {
					ReliableSendSlot& slot = relSendSlots_[size_t( ch ) * win + ( seq % win )];
					if ( !slot.active || slot.acked || !slot.needsRetransmit )
						continue;
					const size_t frameBytes = kMinReliableFrameBytes + size_t( slot.payloadLen );
					if ( !canFitFrame( frameBytes ) )
						break;
					const bool wasRetransmit = ( slot.lastPacketSeq != 0u );
					scratchPlain_[plainOff + 0u] = uint8_t( ch );
					scratchPlain_[plainOff + 1u] = 1u; // bit0: reliable
					crypto::storeLe16( scratchPlain_.data() + plainOff + 2u, slot.payloadLen );
					crypto::storeLe32( scratchPlain_.data() + plainOff + 4u, slot.seq );
					sendPool_.read( slot.payloadHead, slot.payloadLen, scratchPlain_.data() + plainOff + 8u );
					plainOff += frameBytes;

					slot.lastPacketSeq = pktSeq;
					slot.lastSentMs = nowMs;
					slot.needsRetransmit = false;
					if ( wasRetransmit )
						++telemetry_.reliableRetransmits;

					inflightRefs_[inflightRefCursor_] = InflightReliableRef{ pktSeq, slot.seq, uint8_t( ch ) };
					inflightRefCursor_ = uint32_t( ( inflightRefCursor_ + 1u ) % totalRefs );
					++refCount;
				}
			}

			// Pack unreliable frames in remaining MTU & congestion-window space.
			while ( unrelSendCount_ > 0u ) {
				UnreliableQueueSlot& slot = unrelSendQueue_[unrelSendHead_];
				const size_t frameBytes = 4u + size_t( slot.payloadLen );
				if ( !canFitFrame( frameBytes ) )
					break;
				scratchPlain_[plainOff + 0u] = slot.channelId;
				scratchPlain_[plainOff + 1u] = 0u; // unreliable
				crypto::storeLe16( scratchPlain_.data() + plainOff + 2u, slot.payloadLen );
				sendPool_.read( slot.payloadHead, slot.payloadLen, scratchPlain_.data() + plainOff + 4u );
				plainOff += frameBytes;
				sendPool_.release( slot.payloadHead );
				slot.occupied = false;
				unrelSendHead_ = uint32_t( ( unrelSendHead_ + 1u ) % unrelSendQueue_.size() );
				--unrelSendCount_;
			}
		}

		if ( plainOff == 0u && !ackDirty_ && !forceAckOnly )
			return netOk<size_t>( 0u );

		++nextSendPacketSeq_;
		ackDirty_ = false;

		const uint64_t ackSeq = highestRecvPacketSeq_;
		const uint64_t ackBitfield = ( ackSeq > 0u ) ? ( recvAntiReplayMask_ >> 1u ) : 0u;

		// Build 32-byte authenticated AAD header carrying sender role bit.
		uint8_t* hdr = outPacket.data();
		crypto::storeLe16( hdr + 0u, kPacketHeaderMagic );
		hdr[2] = kPacketProtocolVersion;
		hdr[3] = uint8_t( ( plainOff == 0u ? kPacketFlagAckOnly : 0u ) |
						  ( role_ == PeerRole::Server ? kPacketFlagFromServer : 0u ) );
		crypto::storeLe64( hdr + 4u, pktSeq );
		crypto::storeLe64( hdr + 12u, ackSeq );
		crypto::storeLe64( hdr + 20u, ackBitfield );
		crypto::storeLe16( hdr + 28u, uint16_t( plainOff ) );
		crypto::storeLe16( hdr + 30u, 0u );

		uint8_t nonce[kChaChaNonceBytes];
		makeNonce( txSalt_, pktSeq, nonce );

		const size_t totalBytes = kPacketHeaderBytes + plainOff + kPoly1305TagBytes;
		crypto::aeadEncrypt( txKey_.data(), nonce, std::span<const uint8_t>( hdr, kPacketHeaderBytes ),
							 std::span<const uint8_t>( scratchPlain_.data(), plainOff ),
							 outPacket.subspan( kPacketHeaderBytes, plainOff ),
							 outPacket.data() + kPacketHeaderBytes + plainOff );

		if ( plainOff > 0u ) {
			InflightPacket& slot = inflightPackets_[pktSeq % inflightPackets_.size()];
			if ( slot.active && !slot.acked && !slot.lost ) {
				markPacketLost( slot );
			}
			slot.packetSeq = pktSeq;
			slot.sentTimeMs = nowMs;
			slot.packetBytes = uint32_t( totalBytes );
			slot.refStart = refStart;
			slot.refCount = refCount;
			slot.active = true;
			slot.acked = false;
			slot.lost = false;
			bytesInFlight_ += uint32_t( totalBytes );
			pacingTokensBytes_ = std::max( 0.0, pacingTokensBytes_ - double( totalBytes ) );
			telemetry_.bytesInFlight = bytesInFlight_;
		}

		++telemetry_.packetsSent;
		return netOk<size_t>( totalBytes );
	}

	// Authenticates, anti-replay checks, decrypts, validates/stages reliable frames atomically,
	// updates SACK, and queues frames (0 heap allocs).
	[[nodiscard]] NetResult<uint32_t> receivePacket( double nowMs, std::span<const uint8_t> packet ) noexcept {
		if ( !initialized_ )
			return netErr<uint32_t>( NetFrontierError::NotInitialized );
		if ( packet.size() < kPacketOverheadBytes )
			return netErr<uint32_t>( NetFrontierError::InvalidHeader );

		const uint8_t* hdr = packet.data();
		if ( crypto::loadLe16( hdr + 0u ) != kPacketHeaderMagic || hdr[2] != kPacketProtocolVersion )
			return netErr<uint32_t>( NetFrontierError::InvalidHeader );
		if ( ( hdr[3] & uint8_t( ~( kPacketFlagAckOnly | kPacketFlagFromServer ) ) ) != 0u )
			return netErr<uint32_t>( NetFrontierError::InvalidHeader );

		const bool fromServer = ( hdr[3] & kPacketFlagFromServer ) != 0u;
		const bool expectFromServer = ( role_ == PeerRole::Client );
		if ( fromServer != expectFromServer ) {
			++telemetry_.authFailures;
			return netErr<uint32_t>( NetFrontierError::AuthTagMismatch );
		}

		const uint64_t pktSeq = crypto::loadLe64( hdr + 4u );
		const uint64_t ackSeq = crypto::loadLe64( hdr + 12u );
		const uint64_t ackBitfield = crypto::loadLe64( hdr + 20u );
		const uint16_t payloadBytes = crypto::loadLe16( hdr + 28u );

		if ( pktSeq == 0u )
			return netErr<uint32_t>( NetFrontierError::InvalidNonce );
		if ( size_t( payloadBytes ) > scratchPlain_.size() ||
			 packet.size() != kPacketHeaderBytes + size_t( payloadBytes ) + kPoly1305TagBytes ) {
			return netErr<uint32_t>( NetFrontierError::InvalidHeader );
		}

		// Pre-auth anti-replay check (does NOT mutate window until AEAD + reliable staging succeed!).
		if ( highestRecvPacketSeq_ > 0u && pktSeq <= highestRecvPacketSeq_ ) {
			const uint64_t delta = highestRecvPacketSeq_ - pktSeq;
			if ( delta >= 64u ) {
				++telemetry_.replayRejects;
				return netErr<uint32_t>( NetFrontierError::ReplayOutsideWindow );
			}
			if ( ( recvAntiReplayMask_ & ( 1ull << delta ) ) != 0u ) {
				++telemetry_.replayRejects;
				return netErr<uint32_t>( NetFrontierError::ReplayDuplicate );
			}
		}

		uint8_t nonce[kChaChaNonceBytes];
		makeNonce( rxSalt_, pktSeq, nonce );

		const bool authOk = crypto::aeadDecrypt( rxKey_.data(), nonce, packet.subspan( 0u, kPacketHeaderBytes ),
												 packet.subspan( kPacketHeaderBytes, payloadBytes ),
												 packet.data() + kPacketHeaderBytes + payloadBytes,
												 std::span<uint8_t>( scratchPlain_.data(), payloadBytes ) );
		if ( !authOk ) {
			++telemetry_.authFailures;
			return netErr<uint32_t>( NetFrontierError::AuthTagMismatch );
		}

		// Pass 1: Validate all frame headers, channel modes, and reliable window bounds BEFORE mutating state.
		const uint32_t recvWin = cfg_.reliableRecvWindow;
		size_t off = 0u;
		uint32_t framesParsed = 0u;
		while ( off < payloadBytes ) {
			if ( payloadBytes - off < 4u )
				return netErr<uint32_t>( NetFrontierError::BufferUnderflow );
			const uint8_t ch = scratchPlain_[off + 0u];
			const uint8_t flags = scratchPlain_[off + 1u];
			const uint16_t len = crypto::loadLe16( scratchPlain_.data() + off + 2u );
			off += 4u;
			if ( ch >= cfg_.channelCount )
				return netErr<uint32_t>( NetFrontierError::ChannelOutOfRange );

			const bool isReliable = ( flags & 1u ) != 0u;
			const bool channelIsReliable = ( channelModes_[ch] == ChannelMode::ReliableOrdered );
			if ( isReliable != channelIsReliable )
				return netErr<uint32_t>( NetFrontierError::InvalidHeader );

			if ( isReliable ) {
				if ( payloadBytes - off < 4u + size_t( len ) )
					return netErr<uint32_t>( NetFrontierError::BufferUnderflow );
				const uint32_t relSeq = crypto::loadLe32( scratchPlain_.data() + off );
				off += 4u + size_t( len );
				++framesParsed;

				const uint32_t expected = relRecvNextExpected_[ch];
				if ( seqGreaterEq( relSeq, expected ) && static_cast<uint32_t>( relSeq - expected ) >= recvWin )
					return netErr<uint32_t>( NetFrontierError::QueueFull );
			} else {
				if ( payloadBytes - off < size_t( len ) )
					return netErr<uint32_t>( NetFrontierError::BufferUnderflow );
				off += size_t( len );
				++framesParsed;
			}
		}

		// Pass 2: Stage all new reliable payloads into recvPool_ BEFORE committing anti-replay or ACK state.
		size_t stagedCount = 0u;
		auto rollbackStaged = [&]() noexcept {
			for ( size_t i = 0u; i < stagedCount; ++i )
				recvPool_.release( scratchStagedRel_[i].payloadHead );
		};

		off = 0u;
		while ( off < payloadBytes ) {
			const uint8_t ch = scratchPlain_[off + 0u];
			const uint8_t flags = scratchPlain_[off + 1u];
			const uint16_t len = crypto::loadLe16( scratchPlain_.data() + off + 2u );
			off += 4u;
			const bool isReliable = ( flags & 1u ) != 0u;
			if ( !isReliable ) {
				off += size_t( len );
				continue;
			}
			const uint32_t relSeq = crypto::loadLe32( scratchPlain_.data() + off );
			off += 4u;
			const std::span<const uint8_t> msg( scratchPlain_.data() + off, len );
			off += size_t( len );

			const uint32_t expected = relRecvNextExpected_[ch];
			if ( seqLess( relSeq, expected ) )
				continue;
			const ReliableRecvSlot& slot = relRecvSlots_[size_t( ch ) * recvWin + ( relSeq % recvWin )];
			if ( slot.occupied && slot.seq == relSeq )
				continue;

			bool dupInPacket = false;
			for ( size_t i = 0u; i < stagedCount; ++i ) {
				if ( scratchStagedRel_[i].channelId == ch && scratchStagedRel_[i].seq == relSeq ) {
					dupInPacket = true;
					break;
				}
			}
			if ( dupInPacket )
				continue;

			if ( stagedCount >= scratchStagedRel_.size() ) {
				rollbackStaged();
				return netErr<uint32_t>( NetFrontierError::PayloadPoolFull );
			}
			uint16_t head = kInvalidBlockIndex;
			if ( !recvPool_.write( msg, head ) ) {
				rollbackStaged();
				return netErr<uint32_t>( NetFrontierError::PayloadPoolFull );
			}
			scratchStagedRel_[stagedCount++] = StagedReliableFrame{ relSeq, head, len, ch };
		}

		// Commit point: all reliable frames are durably staged -> commit slots, unreliable frames, anti-replay,
		// SACK.
		for ( size_t i = 0u; i < stagedCount; ++i ) {
			const StagedReliableFrame& sf = scratchStagedRel_[i];
			ReliableRecvSlot& slot = relRecvSlots_[size_t( sf.channelId ) * recvWin + ( sf.seq % recvWin )];
			slot.seq = sf.seq;
			slot.payloadHead = sf.payloadHead;
			slot.payloadLen = sf.payloadLen;
			slot.occupied = true;
		}

		off = 0u;
		while ( off < payloadBytes ) {
			const uint8_t ch = scratchPlain_[off + 0u];
			const uint8_t flags = scratchPlain_[off + 1u];
			const uint16_t len = crypto::loadLe16( scratchPlain_.data() + off + 2u );
			off += 4u;
			const bool isReliable = ( flags & 1u ) != 0u;
			if ( isReliable ) {
				off += 4u + size_t( len );
				continue;
			}
			const std::span<const uint8_t> msg( scratchPlain_.data() + off, len );
			off += size_t( len );

			if ( unrelRecvCount_[ch] < unrelRecvCapPerChannel_ ) {
				uint16_t head = kInvalidBlockIndex;
				if ( unrelRecvPool_.write( msg, head ) ) {
					UnreliableQueueSlot& slot =
						unrelRecvSlots_[size_t( ch ) * unrelRecvCapPerChannel_ + unrelRecvTail_[ch]];
					slot.channelId = ch;
					slot.payloadHead = head;
					slot.payloadLen = len;
					slot.occupied = true;
					unrelRecvTail_[ch] = ( unrelRecvTail_[ch] + 1u ) % unrelRecvCapPerChannel_;
					++unrelRecvCount_[ch];
				}
			}
		}

		if ( pktSeq > highestRecvPacketSeq_ ) {
			const uint64_t shift = pktSeq - highestRecvPacketSeq_;
			recvAntiReplayMask_ = ( shift >= 64u ) ? 1ull : ( ( recvAntiReplayMask_ << shift ) | 1ull );
			highestRecvPacketSeq_ = pktSeq;
		} else {
			recvAntiReplayMask_ |= ( 1ull << ( highestRecvPacketSeq_ - pktSeq ) );
		}
		if ( payloadBytes > 0u )
			ackDirty_ = true;
		++telemetry_.packetsReceived;

		processIncomingSack( ackSeq, ackBitfield, nowMs );
		return netOk<uint32_t>( framesParsed );
	}

	// Pops next in-order reliable message on `channelId` (or unreliable message from channel's own ring).
	[[nodiscard]] bool pollDeliveredMessage( uint8_t channelId, std::span<uint8_t> outBuf,
											 size_t& outLen ) noexcept {
		outLen = 0u;
		if ( !initialized_ || channelId >= cfg_.channelCount )
			return false;

		if ( channelModes_[channelId] == ChannelMode::ReliableOrdered ) {
			const uint32_t win = cfg_.reliableRecvWindow;
			const uint32_t expected = relRecvNextExpected_[channelId];
			ReliableRecvSlot& slot = relRecvSlots_[size_t( channelId ) * win + ( expected % win )];
			if ( !slot.occupied || slot.seq != expected )
				return false;
			if ( outBuf.size() < slot.payloadLen )
				return false;
			recvPool_.read( slot.payloadHead, slot.payloadLen, outBuf.data() );
			outLen = slot.payloadLen;
			recvPool_.release( slot.payloadHead );
			slot.occupied = false;
			++relRecvNextExpected_[channelId];
			return true;
		}

		if ( unrelRecvCount_[channelId] == 0u )
			return false;
		UnreliableQueueSlot& slot =
			unrelRecvSlots_[size_t( channelId ) * unrelRecvCapPerChannel_ + unrelRecvHead_[channelId]];
		if ( outBuf.size() < slot.payloadLen )
			return false;
		unrelRecvPool_.read( slot.payloadHead, slot.payloadLen, outBuf.data() );
		outLen = slot.payloadLen;
		unrelRecvPool_.release( slot.payloadHead );
		slot.occupied = false;
		unrelRecvHead_[channelId] = ( unrelRecvHead_[channelId] + 1u ) % unrelRecvCapPerChannel_;
		--unrelRecvCount_[channelId];
		return true;
	}

	[[nodiscard]] PeerRole role() const noexcept { return role_; }
	[[nodiscard]] const TransportTelemetry& telemetry() const noexcept { return telemetry_; }
	[[nodiscard]] uint64_t nextSendPacketSeq() const noexcept { return nextSendPacketSeq_; }
	[[nodiscard]] uint64_t highestRecvPacketSeq() const noexcept { return highestRecvPacketSeq_; }
	[[nodiscard]] uint64_t recvAntiReplayMask() const noexcept { return recvAntiReplayMask_; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + channelModes_.capacity() * sizeof( ChannelMode ) +
			   relSendSlots_.capacity() * sizeof( ReliableSendSlot ) +
			   relSendBase_.capacity() * sizeof( uint32_t ) + relSendNext_.capacity() * sizeof( uint32_t ) +
			   relRecvSlots_.capacity() * sizeof( ReliableRecvSlot ) +
			   relRecvNextExpected_.capacity() * sizeof( uint32_t ) +
			   unrelSendQueue_.capacity() * sizeof( UnreliableQueueSlot ) +
			   unrelRecvSlots_.capacity() * sizeof( UnreliableQueueSlot ) +
			   unrelRecvHead_.capacity() * sizeof( uint32_t ) + unrelRecvTail_.capacity() * sizeof( uint32_t ) +
			   unrelRecvCount_.capacity() * sizeof( uint32_t ) + sendPool_.memoryBytes() +
			   recvPool_.memoryBytes() + unrelRecvPool_.memoryBytes() +
			   inflightPackets_.capacity() * sizeof( InflightPacket ) +
			   inflightRefs_.capacity() * sizeof( InflightReliableRef ) +
			   scratchPlain_.capacity() * sizeof( uint8_t ) +
			   scratchStagedRel_.capacity() * sizeof( StagedReliableFrame );
	}
};

// ============================================================================
// 3. Zero-Alloc BitStream + Bit-Packed Delta Snapshot Quantizer
// ============================================================================

class BitStreamWriter {
	std::span<uint8_t> buf_{};
	size_t bitPos_ = 0u;
	bool overflowed_ = false;

public:
	struct Mark {
		size_t bitPos = 0u;
		uint8_t partialByte = 0u;
		bool overflowed = false;
	};

	explicit BitStreamWriter( std::span<uint8_t> dst ) noexcept : buf_( dst ) {}

	[[nodiscard]] Mark mark() const noexcept {
		const size_t byteIdx = bitPos_ >> 3u;
		const uint8_t partial = ( byteIdx < buf_.size() && ( bitPos_ & 7u ) != 0u ) ? buf_[byteIdx] : 0u;
		return Mark{ bitPos_, partial, overflowed_ };
	}

	void rewind( Mark m ) noexcept {
		bitPos_ = m.bitPos;
		overflowed_ = m.overflowed;
		const size_t byteIdx = bitPos_ >> 3u;
		if ( byteIdx < buf_.size() && ( bitPos_ & 7u ) != 0u )
			buf_[byteIdx] = m.partialByte;
	}

	[[nodiscard]] size_t bitsWritten() const noexcept { return bitPos_; }
	[[nodiscard]] size_t bytesWritten() const noexcept { return ( bitPos_ + 7u ) >> 3u; }
	[[nodiscard]] size_t capacityBits() const noexcept { return buf_.size() * 8u; }
	[[nodiscard]] bool hasOverflowed() const noexcept { return overflowed_; }

	bool writeBits( uint64_t value, uint32_t bitCount ) noexcept {
		if ( bitCount == 0u || bitCount > 64u || overflowed_ )
			return false;
		if ( bitCount > capacityBits() || bitPos_ > capacityBits() - bitCount ) {
			overflowed_ = true;
			return false;
		}
		uint32_t rem = bitCount;
		while ( rem > 0u ) {
			const size_t byteIdx = bitPos_ >> 3u;
			const uint32_t bitOff = uint32_t( bitPos_ & 7u );
			const uint32_t space = 8u - bitOff;
			const uint32_t take = std::min( rem, space );
			const uint64_t mask = ( take == 64u ) ? ~0ull : ( ( 1ull << take ) - 1ull );
			if ( bitOff == 0u )
				buf_[byteIdx] = 0u;
			buf_[byteIdx] |= uint8_t( ( value & mask ) << bitOff );
			value >>= take;
			bitPos_ += take;
			rem -= take;
		}
		return true;
	}

	bool writeBool( bool v ) noexcept { return writeBits( v ? 1ull : 0ull, 1u ); }

	bool writeSignedBits( int32_t value, uint32_t bitCount ) noexcept {
		const int32_t bias = 1 << ( bitCount - 1u );
		const uint32_t enc = uint32_t( value + bias );
		return writeBits( enc, bitCount );
	}

	bool writeVarUint( uint64_t value ) noexcept {
		do {
			uint8_t byte = uint8_t( value & 0x7Fu );
			value >>= 7u;
			if ( value != 0u )
				byte |= 0x80u;
			if ( !writeBits( byte, 8u ) )
				return false;
		} while ( value != 0u );
		return true;
	}
};

class BitStreamReader {
	std::span<const uint8_t> buf_{};
	size_t bitPos_ = 0u;
	bool underflowed_ = false;

public:
	explicit BitStreamReader( std::span<const uint8_t> src ) noexcept : buf_( src ) {}

	[[nodiscard]] size_t bitsRead() const noexcept { return bitPos_; }
	[[nodiscard]] size_t capacityBits() const noexcept { return buf_.size() * 8u; }
	[[nodiscard]] bool hasUnderflowed() const noexcept { return underflowed_; }

	bool readBits( uint32_t bitCount, uint64_t& out ) noexcept {
		if ( bitCount == 0u || bitCount > 64u || underflowed_ )
			return false;
		if ( bitCount > capacityBits() || bitPos_ > capacityBits() - bitCount ) {
			underflowed_ = true;
			return false;
		}
		uint64_t val = 0u;
		uint32_t shift = 0u;
		uint32_t rem = bitCount;
		while ( rem > 0u ) {
			const size_t byteIdx = bitPos_ >> 3u;
			const uint32_t bitOff = uint32_t( bitPos_ & 7u );
			const uint32_t space = 8u - bitOff;
			const uint32_t take = std::min( rem, space );
			const uint64_t mask = ( take == 64u ) ? ~0ull : ( ( 1ull << take ) - 1ull );
			const uint64_t chunk = ( uint64_t( buf_[byteIdx] ) >> bitOff ) & mask;
			val |= ( chunk << shift );
			shift += take;
			bitPos_ += take;
			rem -= take;
		}
		out = val;
		return true;
	}

	bool readBool( bool& out ) noexcept {
		uint64_t v = 0u;
		if ( !readBits( 1u, v ) )
			return false;
		out = ( v != 0u );
		return true;
	}

	bool readSignedBits( uint32_t bitCount, int32_t& out ) noexcept {
		uint64_t raw = 0u;
		if ( !readBits( bitCount, raw ) )
			return false;
		const int32_t bias = 1 << ( bitCount - 1u );
		out = int32_t( raw ) - bias;
		return true;
	}

	bool readVarUint( uint64_t& out ) noexcept {
		uint64_t result = 0u;
		uint32_t shift = 0u;
		for ( int i = 0; i < 10; ++i ) {
			uint64_t b = 0u;
			if ( !readBits( 8u, b ) )
				return false;
			result |= ( b & 0x7Full ) << shift;
			if ( ( b & 0x80u ) == 0u ) {
				out = result;
				return true;
			}
			shift += 7u;
		}
		underflowed_ = true;
		return false;
	}
};

enum EntityDirtyBit : uint8_t {
	kDirtyPos = 1u << 0u,
	kDirtyVel = 1u << 1u,
	kDirtyRot = 1u << 2u,
	kDirtyFlags = 1u << 3u,
	kDirtyCustom = 1u << 4u,
};

struct ReplicatedEntityState {
	uint32_t entityId = 0u;
	Vec3f pos{};
	Vec3f vel{};
	Quatf rot{};
	uint32_t ownerPeerId = 0u;
	uint16_t stateFlags = 0u;
	uint16_t customPayload = 0u;
};
static_assert( std::is_trivially_copyable_v<ReplicatedEntityState> );

struct QuantizedEntityState {
	uint64_t qQuat = 0u;
	uint32_t entityId = 0u;
	uint32_t qPos[3]{ 0u, 0u, 0u };
	uint16_t qVel[3]{ 0u, 0u, 0u };
	uint16_t stateFlags = 0u;
	uint16_t customPayload = 0u;
	uint8_t valid = 0u;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<QuantizedEntityState> );

struct SnapshotEncodeResult {
	size_t bytesWritten = 0u;
	uint32_t entitiesEncoded = 0u;
	uint32_t entitiesSkippedUnchanged = 0u;
};

struct SnapshotDecodeResult {
	uint32_t tick = 0u;
	uint32_t baselineTick = 0u;
	bool hadBaseline = false;
	uint32_t entitiesUpdated = 0u;
};

class DeltaSnapshotQuantizer {
	EncryptedDeltaReplicationConfig::QuantizationConfig qCfg_{};
	EncryptedDeltaReplicationConfig::ReplicationConfig rCfg_{};
	uint32_t slotIndexBits_ = 10u;
	bool initialized_ = false;

	// Flat ring of baseline snapshots: [ringSlot * maxEntities + entitySlot]
	std::vector<QuantizedEntityState> historyRing_{};
	std::vector<uint32_t> ringTick_{};
	std::vector<uint8_t> ringValid_{};
	std::vector<QuantizedEntityState> scratchDecodeSlice_{};
	std::vector<uint8_t> scratchDecodeTouched_{};

	// Even interval count (2^bits - 2) for bits >= 2 ensures symmetric [-R, +R] ranges
	// (smallest-three quaternions, centered world pos/vel bounds) encode and decode 0.0 identically.
	[[nodiscard]] static constexpr uint32_t maxQuantValue( uint32_t bits ) noexcept {
		return ( bits >= 2u ) ? ( ( 1u << bits ) - 2u ) : 1u;
	}

	[[nodiscard]] static uint32_t quantizeFloat( float value, float minVal, float maxVal,
												 uint32_t bits ) noexcept {
		const float clamped = std::isfinite( value ) ? std::clamp( value, minVal, maxVal ) : minVal;
		const double norm = double( clamped - minVal ) / double( maxVal - minVal );
		const uint32_t maxQ = maxQuantValue( bits );
		return uint32_t( std::clamp<double>( std::round( norm * double( maxQ ) ), 0.0, double( maxQ ) ) );
	}

	[[nodiscard]] static float dequantizeFloat( uint32_t q, float minVal, float maxVal,
												uint32_t bits ) noexcept {
		const uint32_t maxQ = maxQuantValue( bits );
		const uint32_t clampedQ = std::min( q, maxQ );
		const double norm = double( clampedQ ) / double( maxQ );
		return float( double( minVal ) + norm * double( maxVal - minVal ) );
	}

	[[nodiscard]] uint64_t packSmallestThreeQuat( Quatf q ) const noexcept {
		q = normalizeQuat( q );
		const float c[4] = { q.x, q.y, q.z, q.w };
		uint32_t maxIdx = 0u;
		float maxAbs = std::fabs( c[0] );
		for ( uint32_t i = 1u; i < 4u; ++i ) {
			const float a = std::fabs( c[i] );
			if ( a > maxAbs ) {
				maxAbs = a;
				maxIdx = i;
			}
		}
		const float sign = ( c[maxIdx] < 0.0f ) ? -1.0f : 1.0f;
		const uint32_t compBits = qCfg_.quatCompBits;
		uint64_t packed = uint64_t( maxIdx );
		uint32_t shift = 2u;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( i == maxIdx )
				continue;
			const uint32_t qv = quantizeFloat( c[i] * sign, -kInvSqrt2, kInvSqrt2, compBits );
			packed |= ( uint64_t( qv ) << shift );
			shift += compBits;
		}
		return packed;
	}

	[[nodiscard]] Quatf unpackSmallestThreeQuat( uint64_t packed ) const noexcept {
		const uint32_t maxIdx = uint32_t( packed & 3ull );
		const uint32_t compBits = qCfg_.quatCompBits;
		const uint64_t mask = ( 1ull << compBits ) - 1ull;
		float c[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
		float sumSq = 0.0f;
		uint32_t shift = 2u;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( i == maxIdx )
				continue;
			const uint32_t qv = uint32_t( ( packed >> shift ) & mask );
			shift += compBits;
			const float v = dequantizeFloat( qv, -kInvSqrt2, kInvSqrt2, compBits );
			c[i] = v;
			sumSq += v * v;
		}
		c[maxIdx] = std::sqrt( std::max( 0.0f, 1.0f - sumSq ) );
		return normalizeQuat( Quatf{ c[0], c[1], c[2], c[3] } );
	}

	[[nodiscard]] const QuantizedEntityState* findBaselineSlice( uint32_t tick ) const noexcept {
		const uint32_t slot = tick % rCfg_.baselineHistoryTicks;
		if ( ringValid_[slot] == 0u || ringTick_[slot] != tick )
			return nullptr;
		return historyRing_.data() + size_t( slot ) * size_t( rCfg_.maxEntities );
	}

	[[nodiscard]] QuantizedEntityState* allocateHistorySlice( uint32_t tick ) noexcept {
		const uint32_t slot = tick % rCfg_.baselineHistoryTicks;
		ringTick_[slot] = tick;
		ringValid_[slot] = 1u;
		return historyRing_.data() + size_t( slot ) * size_t( rCfg_.maxEntities );
	}

public:
	NetResult<engine::fx::Unit> init( const EncryptedDeltaReplicationConfig::QuantizationConfig& qCfg,
									  const EncryptedDeltaReplicationConfig::ReplicationConfig& rCfg ) {
		if ( rCfg.maxEntities == 0u || rCfg.baselineHistoryTicks < 2u )
			return netErr<engine::fx::Unit>( NetFrontierError::InvalidArgument );
		qCfg_ = qCfg;
		rCfg_ = rCfg;
		slotIndexBits_ = std::max<uint32_t>( 1u, uint32_t( std::bit_width( rCfg.maxEntities - 1u ) ) );
		historyRing_.assign( size_t( rCfg.baselineHistoryTicks ) * size_t( rCfg.maxEntities ),
							 QuantizedEntityState{} );
		ringTick_.assign( rCfg.baselineHistoryTicks, 0u );
		ringValid_.assign( rCfg.baselineHistoryTicks, 0u );
		scratchDecodeSlice_.assign( rCfg.maxEntities, QuantizedEntityState{} );
		scratchDecodeTouched_.assign( rCfg.maxEntities, 0u );
		initialized_ = true;
		return netOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] QuantizedEntityState quantizeEntity( const ReplicatedEntityState& e ) const noexcept {
		QuantizedEntityState q{};
		q.entityId = e.entityId;
		q.qPos[0] = quantizeFloat( e.pos.x, qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		q.qPos[1] = quantizeFloat( e.pos.y, qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		q.qPos[2] = quantizeFloat( e.pos.z, qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		q.qVel[0] = uint16_t( quantizeFloat( e.vel.x, qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ) );
		q.qVel[1] = uint16_t( quantizeFloat( e.vel.y, qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ) );
		q.qVel[2] = uint16_t( quantizeFloat( e.vel.z, qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ) );
		q.qQuat = packSmallestThreeQuat( e.rot );
		q.stateFlags = e.stateFlags;
		q.customPayload = e.customPayload;
		q.valid = 1u;
		return q;
	}

	[[nodiscard]] ReplicatedEntityState dequantizeEntity( const QuantizedEntityState& q,
														  uint32_t ownerPeerId = 0u ) const noexcept {
		ReplicatedEntityState e{};
		e.entityId = q.entityId;
		e.pos.x = dequantizeFloat( q.qPos[0], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		e.pos.y = dequantizeFloat( q.qPos[1], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		e.pos.z = dequantizeFloat( q.qPos[2], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits );
		e.vel.x = dequantizeFloat( q.qVel[0], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits );
		e.vel.y = dequantizeFloat( q.qVel[1], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits );
		e.vel.z = dequantizeFloat( q.qVel[2], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits );
		e.rot = unpackSmallestThreeQuat( q.qQuat );
		e.ownerPeerId = ownerPeerId;
		e.stateFlags = q.stateFlags;
		e.customPayload = q.customPayload;
		return e;
	}

	[[nodiscard]] uint8_t computeDirtyMask( const ReplicatedEntityState& curr,
											const QuantizedEntityState* base ) const noexcept {
		if ( base == nullptr || base->valid == 0u || base->entityId != curr.entityId )
			return kDirtyPos | kDirtyVel | kDirtyRot | kDirtyFlags | kDirtyCustom;

		const QuantizedEntityState q = quantizeEntity( curr );
		uint8_t mask = 0u;

		if ( q.qPos[0] != base->qPos[0] || q.qPos[1] != base->qPos[1] || q.qPos[2] != base->qPos[2] ) {
			const Vec3f basePos{
				dequantizeFloat( base->qPos[0], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits ),
				dequantizeFloat( base->qPos[1], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits ),
				dequantizeFloat( base->qPos[2], qCfg_.posMinM, qCfg_.posMaxM, qCfg_.posBits ),
			};
			if ( lengthSq3( curr.pos - basePos ) >= qCfg_.posDeltaEpsM * qCfg_.posDeltaEpsM )
				mask |= kDirtyPos;
		}

		if ( q.qVel[0] != base->qVel[0] || q.qVel[1] != base->qVel[1] || q.qVel[2] != base->qVel[2] ) {
			const Vec3f baseVel{
				dequantizeFloat( base->qVel[0], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ),
				dequantizeFloat( base->qVel[1], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ),
				dequantizeFloat( base->qVel[2], qCfg_.velMinMps, qCfg_.velMaxMps, qCfg_.velBits ),
			};
			if ( lengthSq3( curr.vel - baseVel ) >= qCfg_.velDeltaEpsMps * qCfg_.velDeltaEpsMps )
				mask |= kDirtyVel;
		}

		if ( q.qQuat != base->qQuat ) {
			const Quatf baseRot = unpackSmallestThreeQuat( base->qQuat );
			// Angle between unit quaternions is 2 * acos(|dot|) (0.99995 ~= 1.15 deg).
			if ( std::fabs( dotQuat( normalizeQuat( curr.rot ), baseRot ) ) < qCfg_.rotDeltaDotThreshold )
				mask |= kDirtyRot;
		}

		if ( q.stateFlags != base->stateFlags )
			mask |= kDirtyFlags;
		if ( q.customPayload != base->customPayload )
			mask |= kDirtyCustom;

		return mask;
	}

	// Computes dirty masks for all entities against `baselineTick` (0 heap allocs).
	void computeAllDirtyMasks( uint32_t baselineTick, bool hasBaseline,
							   std::span<const ReplicatedEntityState> entities,
							   std::span<uint8_t> outMasks ) const noexcept {
		const QuantizedEntityState* baseSlice = hasBaseline ? findBaselineSlice( baselineTick ) : nullptr;
		const size_t n = std::min( entities.size(), std::min( outMasks.size(), size_t( rCfg_.maxEntities ) ) );
		for ( size_t i = 0u; i < n; ++i ) {
			const QuantizedEntityState* b = baseSlice ? &baseSlice[i] : nullptr;
			outMasks[i] = computeDirtyMask( entities[i], b );
		}
	}

	// Bit-packs delta snapshot against acked `baselineTick` respecting `maxBytes` (0 heap allocs).
	[[nodiscard]] NetResult<SnapshotEncodeResult>
	encodeDeltaSnapshot( uint32_t currentTick, uint32_t baselineTick, bool hasBaseline,
						 std::span<const ReplicatedEntityState> entities,
						 std::span<const uint32_t> priorityOrderedSlots, size_t maxBytes,
						 std::span<uint8_t> outBuf, std::span<uint32_t> outEncodedSlots = {} ) noexcept {
		if ( !initialized_ )
			return netErr<SnapshotEncodeResult>( NetFrontierError::NotInitialized );
		if ( entities.size() > rCfg_.maxEntities )
			return netErr<SnapshotEncodeResult>( NetFrontierError::EntityCapacityExceeded );

		const size_t capBytes = std::min( maxBytes, outBuf.size() );
		if ( capBytes < 10u )
			return netErr<SnapshotEncodeResult>( NetFrontierError::BufferTooSmall );

		const QuantizedEntityState* baseSlice = hasBaseline ? findBaselineSlice( baselineTick ) : nullptr;
		const bool effectiveBaseline = ( baseSlice != nullptr );

		QuantizedEntityState* dstSlice = allocateHistorySlice( currentTick );
		if ( effectiveBaseline && dstSlice != baseSlice ) {
			std::memcpy( dstSlice, baseSlice, size_t( rCfg_.maxEntities ) * sizeof( QuantizedEntityState ) );
		} else if ( !effectiveBaseline ) {
			std::memset( dstSlice, 0, size_t( rCfg_.maxEntities ) * sizeof( QuantizedEntityState ) );
		}

		BitStreamWriter w( outBuf.subspan( 0u, capBytes ) );
		if ( !w.writeBits( currentTick, 32u ) || !w.writeBool( effectiveBaseline ) )
			return netErr<SnapshotEncodeResult>( NetFrontierError::BufferTooSmall );
		if ( effectiveBaseline && !w.writeBits( baselineTick, 32u ) )
			return netErr<SnapshotEncodeResult>( NetFrontierError::BufferTooSmall );

		SnapshotEncodeResult res{};
		const uint32_t quatTotalBits = 2u + 3u * qCfg_.quatCompBits;

		for ( const uint32_t slot : priorityOrderedSlots ) {
			if ( slot >= entities.size() )
				continue;
			const ReplicatedEntityState& e = entities[slot];
			const QuantizedEntityState* b = effectiveBaseline ? &baseSlice[slot] : nullptr;
			const uint8_t dirty = computeDirtyMask( e, b );
			if ( dirty == 0u ) {
				++res.entitiesSkippedUnchanged;
				continue;
			}

			const QuantizedEntityState q = quantizeEntity( e );
			const bool hasEntityBase = ( b != nullptr && b->valid != 0u && b->entityId == e.entityId );

			const auto mark = w.mark();
			bool ok = w.writeBool( true ); // hasNextEntity
			ok = ok && w.writeBits( slot, slotIndexBits_ );
			ok = ok && w.writeBool( !hasEntityBase );
			if ( !hasEntityBase )
				ok = ok && w.writeVarUint( e.entityId );
			ok = ok && w.writeBits( dirty, 5u );

			if ( ok && ( dirty & kDirtyPos ) != 0u ) {
				bool wroteSmall = false;
				if ( hasEntityBase ) {
					const int32_t dx = int32_t( q.qPos[0] ) - int32_t( b->qPos[0] );
					const int32_t dy = int32_t( q.qPos[1] ) - int32_t( b->qPos[1] );
					const int32_t dz = int32_t( q.qPos[2] ) - int32_t( b->qPos[2] );
					if ( dx >= -127 && dx <= 127 && dy >= -127 && dy <= 127 && dz >= -127 && dz <= 127 ) {
						ok = ok && w.writeBool( true ) && w.writeSignedBits( dx, 8u ) &&
							 w.writeSignedBits( dy, 8u ) && w.writeSignedBits( dz, 8u );
						wroteSmall = true;
					}
				}
				if ( !wroteSmall ) {
					ok = ok && w.writeBool( false ) && w.writeBits( q.qPos[0], qCfg_.posBits ) &&
						 w.writeBits( q.qPos[1], qCfg_.posBits ) && w.writeBits( q.qPos[2], qCfg_.posBits );
				}
			}

			if ( ok && ( dirty & kDirtyVel ) != 0u ) {
				bool wroteSmall = false;
				if ( hasEntityBase ) {
					const int32_t dx = int32_t( q.qVel[0] ) - int32_t( b->qVel[0] );
					const int32_t dy = int32_t( q.qVel[1] ) - int32_t( b->qVel[1] );
					const int32_t dz = int32_t( q.qVel[2] ) - int32_t( b->qVel[2] );
					if ( dx >= -31 && dx <= 31 && dy >= -31 && dy <= 31 && dz >= -31 && dz <= 31 ) {
						ok = ok && w.writeBool( true ) && w.writeSignedBits( dx, 6u ) &&
							 w.writeSignedBits( dy, 6u ) && w.writeSignedBits( dz, 6u );
						wroteSmall = true;
					}
				}
				if ( !wroteSmall ) {
					ok = ok && w.writeBool( false ) && w.writeBits( q.qVel[0], qCfg_.velBits ) &&
						 w.writeBits( q.qVel[1], qCfg_.velBits ) && w.writeBits( q.qVel[2], qCfg_.velBits );
				}
			}

			if ( ok && ( dirty & kDirtyRot ) != 0u )
				ok = ok && w.writeBits( q.qQuat, quatTotalBits );
			if ( ok && ( dirty & kDirtyFlags ) != 0u )
				ok = ok && w.writeBits( q.stateFlags, 16u );
			if ( ok && ( dirty & kDirtyCustom ) != 0u )
				ok = ok && w.writeBits( q.customPayload, 16u );

			// Reserve 1 bit for trailing terminator.
			if ( !ok || ( w.bitsWritten() + 1u ) > capBytes * 8u ) {
				w.rewind( mark );
				break;
			}

			// Commit newly encoded quantized fields into currentTick history slice.
			QuantizedEntityState updated = hasEntityBase ? *b : q;
			updated.entityId = e.entityId;
			updated.valid = 1u;
			if ( ( dirty & kDirtyPos ) != 0u ) {
				updated.qPos[0] = q.qPos[0];
				updated.qPos[1] = q.qPos[1];
				updated.qPos[2] = q.qPos[2];
			}
			if ( ( dirty & kDirtyVel ) != 0u ) {
				updated.qVel[0] = q.qVel[0];
				updated.qVel[1] = q.qVel[1];
				updated.qVel[2] = q.qVel[2];
			}
			if ( ( dirty & kDirtyRot ) != 0u )
				updated.qQuat = q.qQuat;
			if ( ( dirty & kDirtyFlags ) != 0u )
				updated.stateFlags = q.stateFlags;
			if ( ( dirty & kDirtyCustom ) != 0u )
				updated.customPayload = q.customPayload;
			dstSlice[slot] = updated;

			if ( res.entitiesEncoded < outEncodedSlots.size() )
				outEncodedSlots[res.entitiesEncoded] = slot;
			++res.entitiesEncoded;
		}

		if ( !w.writeBool( false ) )
			return netErr<SnapshotEncodeResult>( NetFrontierError::BufferTooSmall );

		res.bytesWritten = w.bytesWritten();
		return netOk<SnapshotEncodeResult>( res );
	}

	// Decodes bit-packed delta snapshot against baseline ring into `ioEntities` (0 heap allocs).
	[[nodiscard]] NetResult<SnapshotDecodeResult>
	decodeDeltaSnapshot( std::span<const uint8_t> encoded,
						 std::span<ReplicatedEntityState> ioEntities ) noexcept {
		if ( !initialized_ )
			return netErr<SnapshotDecodeResult>( NetFrontierError::NotInitialized );
		if ( ioEntities.size() > rCfg_.maxEntities )
			return netErr<SnapshotDecodeResult>( NetFrontierError::EntityCapacityExceeded );

		BitStreamReader r( encoded );
		uint64_t tickRaw = 0u;
		bool hasBaseline = false;
		uint64_t baseTickRaw = 0u;
		if ( !r.readBits( 32u, tickRaw ) || !r.readBool( hasBaseline ) )
			return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
		if ( hasBaseline && !r.readBits( 32u, baseTickRaw ) )
			return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );

		const uint32_t tick = uint32_t( tickRaw );
		const uint32_t baseTick = uint32_t( baseTickRaw );
		const QuantizedEntityState* baseSlice = nullptr;
		if ( hasBaseline ) {
			baseSlice = findBaselineSlice( baseTick );
			if ( baseSlice == nullptr )
				return netErr<SnapshotDecodeResult>( NetFrontierError::UnknownBaselineTick );
		}

		if ( hasBaseline ) {
			std::memcpy( scratchDecodeSlice_.data(), baseSlice,
						 size_t( rCfg_.maxEntities ) * sizeof( QuantizedEntityState ) );
		} else {
			std::memset( scratchDecodeSlice_.data(), 0,
						 size_t( rCfg_.maxEntities ) * sizeof( QuantizedEntityState ) );
		}
		std::memset( scratchDecodeTouched_.data(), 0, scratchDecodeTouched_.size() );

		SnapshotDecodeResult res{};
		res.tick = tick;
		res.baselineTick = baseTick;
		res.hadBaseline = hasBaseline;

		const int64_t maxPosQ = int64_t( maxQuantValue( qCfg_.posBits ) );
		const int64_t maxVelQ = int64_t( maxQuantValue( qCfg_.velBits ) );
		const uint32_t quatTotalBits = 2u + 3u * qCfg_.quatCompBits;
		while ( true ) {
			bool hasNext = false;
			if ( !r.readBool( hasNext ) )
				return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
			if ( !hasNext )
				break;

			uint64_t slotRaw = 0u;
			bool hasEntityId = false;
			uint64_t entityIdRaw = 0u;
			uint64_t dirtyRaw = 0u;
			if ( !r.readBits( slotIndexBits_, slotRaw ) || !r.readBool( hasEntityId ) )
				return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
			if ( hasEntityId && !r.readVarUint( entityIdRaw ) )
				return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
			if ( !r.readBits( 5u, dirtyRaw ) )
				return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );

			const uint32_t slot = uint32_t( slotRaw );
			if ( slot >= ioEntities.size() )
				return netErr<SnapshotDecodeResult>( NetFrontierError::EntityCapacityExceeded );

			QuantizedEntityState q = ( ( hasBaseline || scratchDecodeTouched_[slot] != 0u ) &&
									   scratchDecodeSlice_[slot].valid != 0u )
										 ? scratchDecodeSlice_[slot]
										 : QuantizedEntityState{};
			if ( hasEntityId )
				q.entityId = uint32_t( entityIdRaw );
			q.valid = 1u;

			const uint8_t dirty = uint8_t( dirtyRaw );
			if ( ( dirty & kDirtyPos ) != 0u ) {
				bool isSmall = false;
				if ( !r.readBool( isSmall ) )
					return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
				if ( isSmall ) {
					int32_t dx = 0, dy = 0, dz = 0;
					if ( !r.readSignedBits( 8u, dx ) || !r.readSignedBits( 8u, dy ) ||
						 !r.readSignedBits( 8u, dz ) ) {
						return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
					}
					const int64_t nx = int64_t( q.qPos[0] ) + int64_t( dx );
					const int64_t ny = int64_t( q.qPos[1] ) + int64_t( dy );
					const int64_t nz = int64_t( q.qPos[2] ) + int64_t( dz );
					if ( nx < 0 || nx > maxPosQ || ny < 0 || ny > maxPosQ || nz < 0 || nz > maxPosQ )
						return netErr<SnapshotDecodeResult>( NetFrontierError::InvalidArgument );
					q.qPos[0] = uint32_t( nx );
					q.qPos[1] = uint32_t( ny );
					q.qPos[2] = uint32_t( nz );
				} else {
					uint64_t px = 0u, py = 0u, pz = 0u;
					if ( !r.readBits( qCfg_.posBits, px ) || !r.readBits( qCfg_.posBits, py ) ||
						 !r.readBits( qCfg_.posBits, pz ) ) {
						return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
					}
					q.qPos[0] = uint32_t( px );
					q.qPos[1] = uint32_t( py );
					q.qPos[2] = uint32_t( pz );
				}
			}

			if ( ( dirty & kDirtyVel ) != 0u ) {
				bool isSmall = false;
				if ( !r.readBool( isSmall ) )
					return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
				if ( isSmall ) {
					int32_t dx = 0, dy = 0, dz = 0;
					if ( !r.readSignedBits( 6u, dx ) || !r.readSignedBits( 6u, dy ) ||
						 !r.readSignedBits( 6u, dz ) ) {
						return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
					}
					const int64_t vx = int64_t( q.qVel[0] ) + int64_t( dx );
					const int64_t vy = int64_t( q.qVel[1] ) + int64_t( dy );
					const int64_t vz = int64_t( q.qVel[2] ) + int64_t( dz );
					if ( vx < 0 || vx > maxVelQ || vy < 0 || vy > maxVelQ || vz < 0 || vz > maxVelQ )
						return netErr<SnapshotDecodeResult>( NetFrontierError::InvalidArgument );
					q.qVel[0] = uint16_t( vx );
					q.qVel[1] = uint16_t( vy );
					q.qVel[2] = uint16_t( vz );
				} else {
					uint64_t vx = 0u, vy = 0u, vz = 0u;
					if ( !r.readBits( qCfg_.velBits, vx ) || !r.readBits( qCfg_.velBits, vy ) ||
						 !r.readBits( qCfg_.velBits, vz ) ) {
						return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
					}
					q.qVel[0] = uint16_t( vx );
					q.qVel[1] = uint16_t( vy );
					q.qVel[2] = uint16_t( vz );
				}
			}

			if ( ( dirty & kDirtyRot ) != 0u ) {
				uint64_t rq = 0u;
				if ( !r.readBits( quatTotalBits, rq ) )
					return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
				q.qQuat = rq;
			}
			if ( ( dirty & kDirtyFlags ) != 0u ) {
				uint64_t fl = 0u;
				if ( !r.readBits( 16u, fl ) )
					return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
				q.stateFlags = uint16_t( fl );
			}
			if ( ( dirty & kDirtyCustom ) != 0u ) {
				uint64_t cu = 0u;
				if ( !r.readBits( 16u, cu ) )
					return netErr<SnapshotDecodeResult>( NetFrontierError::BufferUnderflow );
				q.customPayload = uint16_t( cu );
			}

			scratchDecodeSlice_[slot] = q;
			scratchDecodeTouched_[slot] = 1u;
			++res.entitiesUpdated;
		}

		QuantizedEntityState* dstSlice = allocateHistorySlice( tick );
		std::memcpy( dstSlice, scratchDecodeSlice_.data(),
					 size_t( rCfg_.maxEntities ) * sizeof( QuantizedEntityState ) );
		for ( size_t s = 0u; s < ioEntities.size(); ++s ) {
			if ( scratchDecodeTouched_[s] != 0u )
				ioEntities[s] = dequantizeEntity( dstSlice[s], ioEntities[s].ownerPeerId );
		}

		return netOk<SnapshotDecodeResult>( res );
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + historyRing_.capacity() * sizeof( QuantizedEntityState ) +
			   ringTick_.capacity() * sizeof( uint32_t ) + ringValid_.capacity() * sizeof( uint8_t ) +
			   scratchDecodeSlice_.capacity() * sizeof( QuantizedEntityState ) +
			   scratchDecodeTouched_.capacity() * sizeof( uint8_t );
	}
};

// ============================================================================
// 4. Priority-Accumulating Spatial Relevancy LOD (Starvation-Free)
// ============================================================================

struct RelevancyViewer {
	uint32_t peerId = 0u;
	Vec3f position{};
	Vec3f forward{ 0.0f, 0.0f, 1.0f };
};

class SpatialRelevancyLod {
	EncryptedDeltaReplicationConfig::ReplicationConfig cfg_{};
	std::vector<float> priorityAcc_{};
	std::vector<uint32_t> lastSentTick_{};
	std::vector<uint32_t> rankedSlots_{};
	bool initialized_ = false;

public:
	NetResult<engine::fx::Unit> init( const EncryptedDeltaReplicationConfig::ReplicationConfig& cfg ) {
		if ( cfg.maxEntities == 0u )
			return netErr<engine::fx::Unit>( NetFrontierError::InvalidArgument );
		cfg_ = cfg;
		priorityAcc_.assign( cfg_.maxEntities, 0.0f );
		lastSentTick_.assign( cfg_.maxEntities, 0u );
		rankedSlots_.resize( cfg_.maxEntities );
		initialized_ = true;
		return netOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] float computeBasePriority( const RelevancyViewer& viewer, const ReplicatedEntityState& e,
											 uint8_t dirtyMask ) const noexcept {
		if ( dirtyMask == 0u )
			return 0.0f;
		const Vec3f delta = e.pos - viewer.position;
		const float dist = length3( delta );
		const float invMaxDist = 1.0f / std::max( cfg_.maxRelevancyDistanceM, 1.0f );
		// Smooth inverse-square distance falloff with non-zero floor (starvation-free!).
		const float normD = dist * invMaxDist;
		float weight = std::max( 0.05f, 1.0f / ( 1.0f + normD * normD * 4.0f ) );

		// View cone boost
		if ( dist > 1e-4f ) {
			const Vec3f dir = delta * ( 1.0f / dist );
			const float cosA = dot3( dir, normalize3( viewer.forward ) );
			if ( cosA >= cfg_.viewConeCosHalfAngle )
				weight *= cfg_.viewConeBoost;
		} else {
			weight *= cfg_.viewConeBoost;
		}

		// Velocity contribution
		weight += cfg_.velocityWeight * length3( e.vel );

		// Owner affinity boost
		if ( e.ownerPeerId == viewer.peerId )
			weight *= cfg_.ownerAffinityBoost;

		// Dirty state boost
		weight *= cfg_.dirtyPriorityBoost;
		return weight;
	}

	// Accumulates priority for dirty entities & returns sorted slot indices (0 heap allocs).
	[[nodiscard]] std::span<const uint32_t> accumulateAndRank( const RelevancyViewer& viewer,
															   std::span<const ReplicatedEntityState> entities,
															   std::span<const uint8_t> dirtyMasks ) noexcept {
		if ( !initialized_ )
			return {};
		const size_t n = std::min( entities.size(), std::min( dirtyMasks.size(), size_t( cfg_.maxEntities ) ) );
		size_t activeCount = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( dirtyMasks[i] == 0u )
				continue;
			priorityAcc_[i] += computeBasePriority( viewer, entities[i], dirtyMasks[i] );
			rankedSlots_[activeCount++] = uint32_t( i );
		}
		std::sort( rankedSlots_.begin(), rankedSlots_.begin() + std::ptrdiff_t( activeCount ),
				   [&]( uint32_t a, uint32_t b ) {
					   if ( priorityAcc_[a] != priorityAcc_[b] )
						   return priorityAcc_[a] > priorityAcc_[b];
					   return a < b;
				   } );
		return std::span<const uint32_t>( rankedSlots_.data(), activeCount );
	}

	void markSent( std::span<const uint32_t> sentSlots, uint32_t tick ) noexcept {
		for ( const uint32_t s : sentSlots ) {
			if ( s < cfg_.maxEntities ) {
				priorityAcc_[s] = 0.0f;
				lastSentTick_[s] = tick;
			}
		}
	}

	[[nodiscard]] float priorityOf( uint32_t slot ) const noexcept {
		return ( slot < priorityAcc_.size() ) ? priorityAcc_[slot] : 0.0f;
	}

	[[nodiscard]] uint32_t lastSentTickOf( uint32_t slot ) const noexcept {
		return ( slot < lastSentTick_.size() ) ? lastSentTick_[slot] : 0u;
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + priorityAcc_.capacity() * sizeof( float ) +
			   lastSentTick_.capacity() * sizeof( uint32_t ) + rankedSlots_.capacity() * sizeof( uint32_t );
	}
};

// ============================================================================
// 5. Server-Authoritative Lag-Compensated Hitbox History Ring
// ============================================================================

struct HitboxCapsule {
	Vec3f p0{};
	Vec3f p1{};
	float radius = 0.25f;
	uint16_t boneId = 0u;
	uint16_t flags = 0u;
};
static_assert( sizeof( HitboxCapsule ) == 32u );
static_assert( std::is_trivially_copyable_v<HitboxCapsule> );

struct InterpolatedHitboxPose {
	uint32_t entityId = 0u;
	double effectiveTimeMs = 0.0;
	Aabb3f bounds{};
	uint32_t capsuleCount = 0u;
	std::vector<HitboxCapsule> capsules{};
};

struct LagCompHitResult {
	bool hit = false;
	uint32_t entityId = 0u;
	uint16_t boneId = 0u;
	uint16_t hitboxFlags = 0u;
	float hitDistance = 0.0f;
	Vec3f hitPoint{};
	Vec3f hitNormal{};
	double effectiveQueryTimeMs = 0.0;
	double rewindMs = 0.0;
	bool wasRewindClamped = false;
};

namespace detail {

[[nodiscard]] inline bool intersectRaySphere( Vec3f origin, Vec3f dir, Vec3f center, float radius,
											  float maxDist, float& outT ) noexcept {
	const Vec3f m = origin - center;
	const float b = dot3( m, dir );
	const float c = dot3( m, m ) - radius * radius;
	if ( c <= 0.0f ) {
		outT = 0.0f;
		return true;
	}
	if ( b > 0.0f )
		return false;
	const float discr = b * b - c;
	if ( discr < 0.0f )
		return false;
	const float t = -b - std::sqrt( discr );
	if ( t < 0.0f || t > maxDist )
		return false;
	outT = t;
	return true;
}

[[nodiscard]] inline Vec3f closestPointOnSegment( Vec3f p, Vec3f a, Vec3f b ) noexcept {
	const Vec3f ab = b - a;
	const float denom = lengthSq3( ab );
	if ( denom <= 1e-12f )
		return a;
	const float t = std::clamp( dot3( p - a, ab ) / denom, 0.0f, 1.0f );
	return a + ab * t;
}

// Exact analytic ray vs capsule intersection (clipped cylinder + 2 hemispherical endcaps).
[[nodiscard]] inline bool intersectRayCapsule( Vec3f origin, Vec3f dir, const HitboxCapsule& cap, float maxDist,
											   float& outT, Vec3f& outNormal ) noexcept {
	const Vec3f ab = cap.p1 - cap.p0;
	const float abLenSq = lengthSq3( ab );
	const float r = std::max( 1e-5f, cap.radius );

	// Check if ray starts inside the capsule.
	const Vec3f startClosest = closestPointOnSegment( origin, cap.p0, cap.p1 );
	const Vec3f startDelta = origin - startClosest;
	if ( lengthSq3( startDelta ) <= r * r ) {
		outT = 0.0f;
		outNormal = lengthSq3( startDelta ) > 1e-12f ? normalize3( startDelta ) : Vec3f{ 0.0f, 1.0f, 0.0f };
		return true;
	}

	if ( abLenSq <= 1e-10f ) {
		float tS = 0.0f;
		if ( !intersectRaySphere( origin, dir, cap.p0, r, maxDist, tS ) )
			return false;
		outT = tS;
		outNormal = normalize3( ( origin + dir * tS ) - cap.p0 );
		return true;
	}

	float bestT = maxDist + 1.0f;
	bool found = false;

	// 1. Infinite cylinder along axis u = ab / |ab|, clipped to [0, |ab|].
	const float abLen = std::sqrt( abLenSq );
	const Vec3f u = ab * ( 1.0f / abLen );
	const Vec3f ao = origin - cap.p0;
	const float dDotU = dot3( dir, u );
	const float aoDotU = dot3( ao, u );
	const Vec3f dPerp = dir - u * dDotU;
	const Vec3f aoPerp = ao - u * aoDotU;
	const float qa = lengthSq3( dPerp );
	const float qb = 2.0f * dot3( dPerp, aoPerp );
	const float qc = lengthSq3( aoPerp ) - r * r;
	if ( qa > 1e-10f ) {
		const float discr = qb * qb - 4.0f * qa * qc;
		if ( discr >= 0.0f ) {
			const float sqrtD = std::sqrt( discr );
			const float tCyl = ( -qb - sqrtD ) / ( 2.0f * qa );
			if ( tCyl >= 0.0f && tCyl <= maxDist ) {
				const float proj = aoDotU + tCyl * dDotU;
				if ( proj >= 0.0f && proj <= abLen ) {
					bestT = tCyl;
					found = true;
				}
			}
		}
	}

	// 2. Endcap spheres at p0 and p1.
	float tCap0 = 0.0f;
	if ( intersectRaySphere( origin, dir, cap.p0, r, std::min( maxDist, bestT ), tCap0 ) && tCap0 < bestT ) {
		bestT = tCap0;
		found = true;
	}
	float tCap1 = 0.0f;
	if ( intersectRaySphere( origin, dir, cap.p1, r, std::min( maxDist, bestT ), tCap1 ) && tCap1 < bestT ) {
		bestT = tCap1;
		found = true;
	}

	if ( !found )
		return false;
	outT = bestT;
	const Vec3f hitP = origin + dir * bestT;
	const Vec3f axisP = closestPointOnSegment( hitP, cap.p0, cap.p1 );
	outNormal = normalize3( hitP - axisP );
	return true;
}

} // namespace detail

class LagCompHitboxRing {
	struct PoseHeader {
		uint32_t serverTick = 0u;
		double serverTimeMs = 0.0;
		uint32_t capsuleCount = 0u;
		Aabb3f bounds{};
	};

	struct TrackedEntity {
		uint32_t entityId = 0u;
		uint32_t writeCursor = 0u;
		uint32_t sampleCount = 0u;
		bool active = false;
	};

	EncryptedDeltaReplicationConfig::LagCompConfig cfg_{};
	std::vector<TrackedEntity> entities_{};
	std::vector<PoseHeader> headers_{};
	std::vector<HitboxCapsule> capsules_{};
	InterpolatedHitboxPose scratchPose_{};
	bool initialized_ = false;

	[[nodiscard]] uint32_t findEntitySlot( uint32_t entityId ) const noexcept {
		for ( uint32_t i = 0u; i < entities_.size(); ++i ) {
			if ( entities_[i].active && entities_[i].entityId == entityId )
				return i;
		}
		return kInvalidSlotIndex;
	}

	[[nodiscard]] const PoseHeader& headerAt( uint32_t entSlot, uint32_t ringIdx ) const noexcept {
		return headers_[size_t( entSlot ) * size_t( cfg_.historyRingTicks ) + size_t( ringIdx )];
	}

	[[nodiscard]] PoseHeader& headerAt( uint32_t entSlot, uint32_t ringIdx ) noexcept {
		return headers_[size_t( entSlot ) * size_t( cfg_.historyRingTicks ) + size_t( ringIdx )];
	}

	[[nodiscard]] const HitboxCapsule* capsuleSliceAt( uint32_t entSlot, uint32_t ringIdx ) const noexcept {
		return capsules_.data() + ( size_t( entSlot ) * size_t( cfg_.historyRingTicks ) + size_t( ringIdx ) ) *
									  size_t( cfg_.maxCapsulesPerEntity );
	}

	[[nodiscard]] HitboxCapsule* capsuleSliceAt( uint32_t entSlot, uint32_t ringIdx ) noexcept {
		return capsules_.data() + ( size_t( entSlot ) * size_t( cfg_.historyRingTicks ) + size_t( ringIdx ) ) *
									  size_t( cfg_.maxCapsulesPerEntity );
	}

	[[nodiscard]] bool interpolateSlotAtMs( uint32_t entSlot, double clampedTimeMs,
											InterpolatedHitboxPose& outPose ) const noexcept {
		const TrackedEntity& te = entities_[entSlot];
		if ( !te.active || te.sampleCount == 0u )
			return false;

		const uint32_t cap = cfg_.historyRingTicks;
		const uint32_t count = te.sampleCount;
		const uint32_t oldestIdx = ( count < cap ) ? 0u : te.writeCursor;
		const uint32_t newestIdx = ( te.writeCursor + cap - 1u ) % cap;

		const PoseHeader& oldest = headerAt( entSlot, oldestIdx );
		const PoseHeader& newest = headerAt( entSlot, newestIdx );

		uint32_t idxA = oldestIdx;
		uint32_t idxB = oldestIdx;
		float alpha = 0.0f;

		if ( clampedTimeMs <= oldest.serverTimeMs || count == 1u ) {
			idxA = idxB = oldestIdx;
			alpha = 0.0f;
		} else if ( clampedTimeMs >= newest.serverTimeMs ) {
			idxA = idxB = newestIdx;
			alpha = 0.0f;
		} else {
			// Scan chronologically through ring for exact bracketing ticks [tA, tB].
			uint32_t prevIdx = oldestIdx;
			for ( uint32_t k = 1u; k < count; ++k ) {
				const uint32_t curIdx = ( oldestIdx + k ) % cap;
				const PoseHeader& cur = headerAt( entSlot, curIdx );
				if ( cur.serverTimeMs >= clampedTimeMs ) {
					idxA = prevIdx;
					idxB = curIdx;
					const double tA = headerAt( entSlot, idxA ).serverTimeMs;
					const double tB = cur.serverTimeMs;
					alpha = ( tB > tA ) ? float( ( clampedTimeMs - tA ) / ( tB - tA ) ) : 0.0f;
					break;
				}
				prevIdx = curIdx;
			}
		}

		const PoseHeader& hA = headerAt( entSlot, idxA );
		const PoseHeader& hB = headerAt( entSlot, idxB );
		const HitboxCapsule* cA = capsuleSliceAt( entSlot, idxA );
		const HitboxCapsule* cB = capsuleSliceAt( entSlot, idxB );

		const uint32_t nCaps = std::min( hA.capsuleCount, hB.capsuleCount );
		outPose.entityId = te.entityId;
		outPose.effectiveTimeMs = clampedTimeMs;
		outPose.capsuleCount = nCaps;
		outPose.bounds.reset();
		if ( outPose.capsules.size() < nCaps )
			outPose.capsules.resize( nCaps );

		for ( uint32_t i = 0u; i < nCaps; ++i ) {
			HitboxCapsule c{};
			c.p0 = lerp3( cA[i].p0, cB[i].p0, alpha );
			c.p1 = lerp3( cA[i].p1, cB[i].p1, alpha );
			c.radius = cA[i].radius + ( cB[i].radius - cA[i].radius ) * alpha;
			c.boneId = cA[i].boneId;
			c.flags = cA[i].flags;
			outPose.capsules[i] = c;
			outPose.bounds.expandCapsule( c.p0, c.p1, c.radius );
		}
		return true;
	}

public:
	NetResult<engine::fx::Unit> init( const EncryptedDeltaReplicationConfig::LagCompConfig& cfg ) {
		if ( cfg.maxTrackedEntities == 0u || cfg.historyRingTicks < 2u || cfg.maxCapsulesPerEntity == 0u )
			return netErr<engine::fx::Unit>( NetFrontierError::InvalidArgument );
		cfg_ = cfg;
		entities_.assign( cfg_.maxTrackedEntities, TrackedEntity{} );
		headers_.assign( size_t( cfg_.maxTrackedEntities ) * size_t( cfg_.historyRingTicks ), PoseHeader{} );
		capsules_.assign( size_t( cfg_.maxTrackedEntities ) * size_t( cfg_.historyRingTicks ) *
							  size_t( cfg_.maxCapsulesPerEntity ),
						  HitboxCapsule{} );
		scratchPose_.capsules.resize( cfg_.maxCapsulesPerEntity );
		initialized_ = true;
		return netOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] NetResult<uint32_t> registerEntity( uint32_t entityId ) noexcept {
		if ( !initialized_ )
			return netErr<uint32_t>( NetFrontierError::NotInitialized );
		if ( const uint32_t existing = findEntitySlot( entityId ); existing != kInvalidSlotIndex )
			return netOk<uint32_t>( existing );
		for ( uint32_t i = 0u; i < entities_.size(); ++i ) {
			if ( !entities_[i].active ) {
				entities_[i] = TrackedEntity{ entityId, 0u, 0u, true };
				return netOk<uint32_t>( i );
			}
		}
		return netErr<uint32_t>( NetFrontierError::EntityCapacityExceeded );
	}

	[[nodiscard]] NetResult<engine::fx::Unit> recordPose( uint32_t entityId, uint32_t serverTick,
														  double serverTimeMs,
														  std::span<const HitboxCapsule> caps ) noexcept {
		if ( !initialized_ )
			return netErr<engine::fx::Unit>( NetFrontierError::NotInitialized );
		if ( caps.size() > cfg_.maxCapsulesPerEntity )
			return netErr<engine::fx::Unit>( NetFrontierError::BufferTooSmall );

		uint32_t slot = findEntitySlot( entityId );
		if ( slot == kInvalidSlotIndex ) {
			auto reg = registerEntity( entityId );
			if ( !reg )
				return netErr<engine::fx::Unit>( reg.error() );
			slot = reg.value();
		}

		TrackedEntity& te = entities_[slot];
		const uint32_t ringIdx = te.writeCursor;
		PoseHeader& hdr = headerAt( slot, ringIdx );
		hdr.serverTick = serverTick;
		hdr.serverTimeMs = serverTimeMs;
		hdr.capsuleCount = uint32_t( caps.size() );
		hdr.bounds.reset();

		HitboxCapsule* dst = capsuleSliceAt( slot, ringIdx );
		for ( size_t i = 0u; i < caps.size(); ++i ) {
			dst[i] = caps[i];
			hdr.bounds.expandCapsule( caps[i].p0, caps[i].p1, caps[i].radius );
		}

		te.writeCursor = ( te.writeCursor + 1u ) % cfg_.historyRingTicks;
		if ( te.sampleCount < cfg_.historyRingTicks )
			++te.sampleCount;

		return netOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Exact sub-tick pose interpolation with server-authoritative max-rewind clamp.
	[[nodiscard]] NetResult<bool> interpolateAtMs( uint32_t entityId, double requestedTimeMs,
												   double currentServerTimeMs,
												   InterpolatedHitboxPose& outPose ) const noexcept {
		if ( !initialized_ )
			return netErr<bool>( NetFrontierError::NotInitialized );
		const uint32_t slot = findEntitySlot( entityId );
		if ( slot == kInvalidSlotIndex )
			return netErr<bool>( NetFrontierError::EntityNotFound );

		const double minAllowedTime = currentServerTimeMs - cfg_.maxRewindMs;
		const bool clamped = ( requestedTimeMs < minAllowedTime ) || ( requestedTimeMs > currentServerTimeMs );
		const double effTime = std::clamp( requestedTimeMs, minAllowedTime, currentServerTimeMs );
		if ( !interpolateSlotAtMs( slot, effTime, outPose ) )
			return netErr<bool>( NetFrontierError::HistoryEmpty );
		return netOk<bool>( clamped );
	}

	// Server-authoritative lag-compensated ray vs articulated capsule hit validation (0 heap allocs).
	[[nodiscard]] LagCompHitResult
	validateRewoundRayHit( Vec3f rayOrigin, Vec3f rayDir, float maxDist, double clientRenderTimeMs,
						   double currentServerTimeMs, uint32_t ignoreEntityId = kInvalidSlotIndex ) noexcept {
		LagCompHitResult best{};
		if ( !initialized_ )
			return best;

		const Vec3f unitDir = normalize3( rayDir );
		const double minAllowedTime = currentServerTimeMs - cfg_.maxRewindMs;
		const bool wasClamped =
			( clientRenderTimeMs < minAllowedTime ) || ( clientRenderTimeMs > currentServerTimeMs );
		const double effTime = std::clamp( clientRenderTimeMs, minAllowedTime, currentServerTimeMs );

		best.effectiveQueryTimeMs = effTime;
		best.rewindMs = std::max( 0.0, currentServerTimeMs - effTime );
		best.wasRewindClamped = wasClamped;

		float closestT = maxDist;
		for ( uint32_t slot = 0u; slot < entities_.size(); ++slot ) {
			const TrackedEntity& te = entities_[slot];
			if ( !te.active || te.sampleCount == 0u || te.entityId == ignoreEntityId )
				continue;
			if ( !interpolateSlotAtMs( slot, effTime, scratchPose_ ) )
				continue;

			float aabbT = 0.0f;
			if ( !scratchPose_.bounds.rayIntersect( rayOrigin, unitDir, closestT, aabbT ) )
				continue;

			for ( uint32_t c = 0u; c < scratchPose_.capsuleCount; ++c ) {
				float hitT = 0.0f;
				Vec3f hitN{};
				if ( detail::intersectRayCapsule( rayOrigin, unitDir, scratchPose_.capsules[c], closestT, hitT,
												  hitN ) ) {
					if ( !best.hit || hitT < closestT ) {
						closestT = hitT;
						best.hit = true;
						best.entityId = te.entityId;
						best.boneId = scratchPose_.capsules[c].boneId;
						best.hitboxFlags = scratchPose_.capsules[c].flags;
						best.hitDistance = hitT;
						best.hitPoint = rayOrigin + unitDir * hitT;
						best.hitNormal = hitN;
					}
				}
			}
		}

		return best;
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + entities_.capacity() * sizeof( TrackedEntity ) +
			   headers_.capacity() * sizeof( PoseHeader ) + capsules_.capacity() * sizeof( HitboxCapsule ) +
			   scratchPose_.capsules.capacity() * sizeof( HitboxCapsule );
	}
};

} // namespace engine::network::frontier
