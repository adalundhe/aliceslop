#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::netsync {

// ============================================================================
// GGPO-Class Deterministic Rollback Input Predictor, Quantized Bit-Packed
// Delta Snapshot Codec & Bandwidth-Capped Spatial Interest Manager
//
// Zero per-tick heap allocations on all hot paths:
//   - BitWriter / BitReader: varint, zigzag, bounded float, smallest-3 quat
//   - DeltaSnapshotCodec: field-dirty bitmask + quantized bit-packed deltas
//   - RollbackSession<State, Input>: fixed-tick history, deterministic input
//     prediction, misprediction detection, rollback-and-resimulate driver
//   - InterestManager: distance + frustum priority accumulator strictly
//     enforcing per-tick byte bandwidth budgets with zero entity starvation
// ============================================================================

enum class NetSyncError : uint8_t {
	BufferOverflow,
	BufferUnderflow,
	InvalidBitCount,
	MalformedVarint,
	InvalidConfig,
	InvalidPeer,
	RollbackWindowExceeded,
	TickOutOfHistoryWindow,
};

// ============================================================================
// 1. Zero-Alloc Bit-Level Serializer (Varint, Bounded Float, Smallest-3 Quat)
// ============================================================================

inline constexpr float kInvSqrt2 = 0.70710678118654752440f;

class BitWriter {
	std::span<uint8_t> buf;
	size_t bitPos = 0;
	bool overflowed = false;

public:
	struct Mark {
		size_t bitPos = 0;
		uint8_t partialByte = 0;
		bool overflowed = false;
	};

	explicit BitWriter( std::span<uint8_t> destination ) noexcept : buf( destination ) {}

	Mark mark() const noexcept {
		const size_t byteIdx = bitPos >> 3u;
		const uint8_t partial = ( byteIdx < buf.size() && ( bitPos & 7u ) != 0u ) ? buf[byteIdx] : 0u;
		return Mark{ bitPos, partial, overflowed };
	}

	void rewind( Mark m ) noexcept {
		bitPos = m.bitPos;
		overflowed = m.overflowed;
		const size_t byteIdx = bitPos >> 3u;
		if ( byteIdx < buf.size() && ( bitPos & 7u ) != 0u )
			buf[byteIdx] = m.partialByte;
	}

	size_t bitsWritten() const noexcept { return bitPos; }
	size_t bytesWritten() const noexcept { return ( bitPos + 7u ) >> 3u; }
	size_t capacityBits() const noexcept { return buf.size() * 8u; }
	bool hasOverflowed() const noexcept { return overflowed; }

	bool writeBits( uint64_t value, uint32_t bitCount ) noexcept {
		if ( bitCount == 0u || bitCount > 64u || overflowed )
			return false;
		if ( bitCount > capacityBits() || bitPos > capacityBits() - bitCount ) {
			overflowed = true;
			return false;
		}
		uint32_t remaining = bitCount;
		while ( remaining > 0u ) {
			const size_t byteIdx = bitPos >> 3u;
			const uint32_t bitOff = uint32_t( bitPos & 7u );
			const uint32_t space = 8u - bitOff;
			const uint32_t take = remaining < space ? remaining : space;
			const uint64_t mask = ( uint64_t( 1 ) << take ) - 1ull;
			if ( bitOff == 0u )
				buf[byteIdx] = 0u;
			buf[byteIdx] |= uint8_t( ( value & mask ) << bitOff );
			value >>= take;
			bitPos += take;
			remaining -= take;
		}
		return true;
	}

	bool writeBool( bool v ) noexcept { return writeBits( v ? 1ull : 0ull, 1u ); }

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

	bool writeVarInt( int64_t value ) noexcept {
		const uint64_t uv = static_cast<uint64_t>( value );
		const uint64_t zigzag = ( uv << 1u ) ^ ( value < 0 ? ~0ull : 0ull );
		return writeVarUint( zigzag );
	}

	bool writeQuantizedFloat( float value, float minVal, float maxVal, uint32_t bits ) noexcept {
		if ( bits == 0u || bits > 24u || !( maxVal > minVal ) )
			return false;
		const float clamped = std::isfinite( value ) ? std::clamp( value, minVal, maxVal ) : minVal;
		const double norm = double( clamped - minVal ) / double( maxVal - minVal );
		// Even interval count (2^bits - 2) for bits >= 2 ensures symmetric [-R, +R] ranges encode 0.0 exactly.
		const uint32_t maxQ = ( bits >= 2u ) ? ( ( 1u << bits ) - 2u ) : 1u;
		const uint32_t q =
			uint32_t( std::clamp<double>( std::round( norm * double( maxQ ) ), 0.0, double( maxQ ) ) );
		return writeBits( q, bits );
	}

	// Smallest-three quaternion packing: 2 bits largest index + 3 * bitsPerComp
	// (default 10 bits/component => 32 bits total: exact 0.0 at identity, <= 0.000692 half-LSB/comp,
	// <= 2*sqrt(6)/(2^b - 2) ~= 0.0048 rad (~0.275 deg) worst-case SO(3) rotation error at 10 bits;
	// use bitsPerComp >= 13 for < 0.0007 rad worst-case rotation error).
	bool writeSmallestThreeQuat( simd_quatf q, uint32_t bitsPerComp = 10u ) noexcept {
		if ( bitsPerComp < 4u || bitsPerComp > 16u )
			return false;
		const double qx = static_cast<double>( q.vector.x );
		const double qy = static_cast<double>( q.vector.y );
		const double qz = static_cast<double>( q.vector.z );
		const double qw = static_cast<double>( q.vector.w );
		const double len2 = qx * qx + qy * qy + qz * qz + qw * qw;
		double c[4] = { 0.0, 0.0, 0.0, 1.0 };
		if ( std::isfinite( len2 ) && len2 > 1e-12 ) {
			const double invLen = 1.0 / std::sqrt( len2 );
			c[0] = qx * invLen;
			c[1] = qy * invLen;
			c[2] = qz * invLen;
			c[3] = qw * invLen;
		}
		uint32_t maxIdx = 0u;
		double maxAbs = std::fabs( c[0] );
		for ( uint32_t i = 1u; i < 4u; ++i ) {
			const double a = std::fabs( c[i] );
			if ( a > maxAbs ) {
				maxAbs = a;
				maxIdx = i;
			}
		}
		const double sign = c[maxIdx] < 0.0 ? -1.0 : 1.0;
		if ( !writeBits( maxIdx, 2u ) )
			return false;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( i == maxIdx )
				continue;
			if ( !writeQuantizedFloat( static_cast<float>( c[i] * sign ), -kInvSqrt2, kInvSqrt2, bitsPerComp ) )
				return false;
		}
		return true;
	}
};

class BitReader {
	std::span<const uint8_t> buf;
	size_t bitPos = 0;
	bool underflowed = false;
	bool malformedVarint = false;

public:
	explicit BitReader( std::span<const uint8_t> source ) noexcept : buf( source ) {}

	size_t bitsRead() const noexcept { return bitPos; }
	size_t bytesRead() const noexcept { return ( bitPos + 7u ) >> 3u; }
	size_t totalBits() const noexcept { return buf.size() * 8u; }
	bool hasUnderflowed() const noexcept { return underflowed; }
	bool hasMalformedVarint() const noexcept { return malformedVarint; }

	bool readBits( uint32_t bitCount, uint64_t& out ) noexcept {
		if ( bitCount == 0u || bitCount > 64u || underflowed )
			return false;
		if ( bitCount > totalBits() || bitPos > totalBits() - bitCount ) {
			underflowed = true;
			return false;
		}
		uint64_t acc = 0;
		uint32_t written = 0;
		uint32_t remaining = bitCount;
		while ( remaining > 0u ) {
			const size_t byteIdx = bitPos >> 3u;
			const uint32_t bitOff = uint32_t( bitPos & 7u );
			const uint32_t avail = 8u - bitOff;
			const uint32_t take = remaining < avail ? remaining : avail;
			const uint64_t mask = ( uint64_t( 1 ) << take ) - 1ull;
			const uint64_t chunk = ( uint64_t( buf[byteIdx] ) >> bitOff ) & mask;
			acc |= ( chunk << written );
			written += take;
			bitPos += take;
			remaining -= take;
		}
		out = acc;
		return true;
	}

	bool readBool( bool& out ) noexcept {
		uint64_t b = 0;
		if ( !readBits( 1u, b ) )
			return false;
		out = ( b != 0u );
		return true;
	}

	bool readVarUint( uint64_t& out ) noexcept {
		uint64_t result = 0;
		uint32_t shift = 0;
		for ( uint32_t i = 0; i < 10u; ++i ) {
			uint64_t byte = 0;
			if ( !readBits( 8u, byte ) )
				return false;
			if ( i == 9u && byte > 1u ) {
				malformedVarint = true;
				return false;
			}
			result |= ( byte & 0x7Full ) << shift;
			if ( ( byte & 0x80u ) == 0u ) {
				out = result;
				return true;
			}
			shift += 7u;
		}
		malformedVarint = true;
		return false;
	}

	bool readVarInt( int64_t& out ) noexcept {
		uint64_t zz = 0;
		if ( !readVarUint( zz ) )
			return false;
		out = static_cast<int64_t>( ( zz >> 1u ) ^ ( 0ull - ( zz & 1ull ) ) );
		return true;
	}

	bool readQuantizedFloat( float minVal, float maxVal, uint32_t bits, float& out ) noexcept {
		if ( bits == 0u || bits > 24u || !( maxVal > minVal ) )
			return false;
		uint64_t q = 0;
		if ( !readBits( bits, q ) )
			return false;
		const uint32_t maxQ = ( bits >= 2u ) ? ( ( 1u << bits ) - 2u ) : 1u;
		const uint32_t clampedQ = std::min<uint32_t>( static_cast<uint32_t>( q ), maxQ );
		out = static_cast<float>( double( minVal ) +
								  ( double( clampedQ ) / double( maxQ ) ) * ( double( maxVal ) - double( minVal ) ) );
		return true;
	}

	bool readSmallestThreeQuat( simd_quatf& out, uint32_t bitsPerComp = 10u ) noexcept {
		if ( bitsPerComp < 4u || bitsPerComp > 16u )
			return false;
		uint64_t maxIdx = 0;
		if ( !readBits( 2u, maxIdx ) )
			return false;
		double c[4]{};
		double sumSq = 0.0;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( i == maxIdx )
				continue;
			float v = 0.f;
			if ( !readQuantizedFloat( -kInvSqrt2, kInvSqrt2, bitsPerComp, v ) )
				return false;
			const double vd = static_cast<double>( v );
			c[i] = vd;
			sumSq += vd * vd;
		}
		c[maxIdx] = std::sqrt( std::max( 0.0, 1.0 - sumSq ) );
		const double lenSq = c[0] * c[0] + c[1] * c[1] + c[2] * c[2] + c[3] * c[3];
		const double invLen = ( lenSq > 1e-16 ) ? ( 1.0 / std::sqrt( lenSq ) ) : 1.0;
		out.vector = simd_make_float4( static_cast<float>( c[0] * invLen ), static_cast<float>( c[1] * invLen ),
									   static_cast<float>( c[2] * invLen ), static_cast<float>( c[3] * invLen ) );
		return true;
	}
};

// ============================================================================
// 2. Quantized Bit-Packed Delta Snapshot Codec
// ============================================================================

enum DeltaFieldBit : uint8_t {
	kDeltaFieldNone = 0u,
	kDeltaFieldPos = 1u << 0u,
	kDeltaFieldVel = 1u << 1u,
	kDeltaFieldRot = 1u << 2u,
	kDeltaFieldAnim = 1u << 3u,
	kDeltaFieldHealth = 1u << 4u,
	kDeltaFieldTags = 1u << 5u,
	kDeltaFieldAll = 0x3Fu,
};

struct QuantizationBounds {
	float posMinCm = -100000.f;
	float posMaxCm = 100000.f;
	uint32_t posBits = 18u;
	float velMinMps = -64.f;
	float velMaxMps = 64.f;
	uint32_t velBits = 12u;
	uint32_t quatCompBits = 10u;
	float posDirtyEpsCm = 0.5f;
	float velDirtyEpsMps = 0.02f;
	float rotDirtyDotThreshold = 0.9999f;

	static void readFields( engine::core::ConfigReader& r, QuantizationBounds& b ) {
		b.posMinCm = r.requireFloat( "pos_min_cm", -10000000.0f, 0.0f );
		b.posMaxCm = r.requireFloat( "pos_max_cm", 0.0f, 10000000.0f );
		b.posBits = r.requireUint( "pos_bits", 8u, 24u );
		b.velMinMps = r.requireFloat( "vel_min_mps", -10000.0f, 0.0f );
		b.velMaxMps = r.requireFloat( "vel_max_mps", 0.0f, 10000.0f );
		b.velBits = r.requireUint( "vel_bits", 6u, 24u );
		b.quatCompBits = r.requireUint( "quat_comp_bits", 4u, 16u );
		b.posDirtyEpsCm = r.requireFloat( "pos_dirty_eps_cm", 0.0001f, 1000.0f );
		b.velDirtyEpsMps = r.requireFloat( "vel_dirty_eps_mps", 0.0001f, 100.0f );
		b.rotDirtyDotThreshold = r.requireFloat( "rot_dirty_dot_threshold", 0.9f, 1.0f );
		if ( r.ok() && !( b.posMaxCm > b.posMinCm ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "pos_max_cm",
					"pos_max_cm must exceed pos_min_cm" );
		}
		if ( r.ok() && !( b.velMaxMps > b.velMinMps ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "vel_max_mps",
					"vel_max_mps must exceed vel_min_mps" );
		}
	}
};

struct EntityNetState {
	uint32_t netId = 0;
	simd_float3 posCm{ 0.f, 0.f, 0.f };
	simd_float3 velMps{ 0.f, 0.f, 0.f };
	simd_quatf rot = simd_quaternion( 0.f, 0.f, 0.f, 1.f );
	uint16_t animState = 0;
	uint16_t healthQ = 0;
	uint32_t tagBits = 0;
};

class DeltaSnapshotCodec {
public:
	static uint8_t computeDirtyMask( const EntityNetState& cur, const EntityNetState& base,
									 const QuantizationBounds& b = {} ) noexcept {
		uint8_t mask = kDeltaFieldNone;
		if ( simd_length_squared( cur.posCm - base.posCm ) > b.posDirtyEpsCm * b.posDirtyEpsCm )
			mask |= kDeltaFieldPos;
		if ( simd_length_squared( cur.velMps - base.velMps ) > b.velDirtyEpsMps * b.velDirtyEpsMps )
			mask |= kDeltaFieldVel;
		const float qdot = std::fabs( simd_dot( cur.rot.vector, base.rot.vector ) );
		if ( qdot < b.rotDirtyDotThreshold )
			mask |= kDeltaFieldRot;
		if ( cur.animState != base.animState )
			mask |= kDeltaFieldAnim;
		if ( cur.healthQ != base.healthQ )
			mask |= kDeltaFieldHealth;
		if ( cur.tagBits != base.tagBits )
			mask |= kDeltaFieldTags;
		return mask;
	}

	static bool encodeEntityDelta( BitWriter& w, const EntityNetState& cur, uint8_t dirtyMask,
								   const QuantizationBounds& b = {} ) noexcept {
		if ( !w.writeVarUint( cur.netId ) || !w.writeBits( dirtyMask, 6u ) )
			return false;
		if ( ( dirtyMask & kDeltaFieldPos ) != 0u ) {
			if ( !w.writeQuantizedFloat( cur.posCm.x, b.posMinCm, b.posMaxCm, b.posBits ) ||
				 !w.writeQuantizedFloat( cur.posCm.y, b.posMinCm, b.posMaxCm, b.posBits ) ||
				 !w.writeQuantizedFloat( cur.posCm.z, b.posMinCm, b.posMaxCm, b.posBits ) )
				return false;
		}
		if ( ( dirtyMask & kDeltaFieldVel ) != 0u ) {
			if ( !w.writeQuantizedFloat( cur.velMps.x, b.velMinMps, b.velMaxMps, b.velBits ) ||
				 !w.writeQuantizedFloat( cur.velMps.y, b.velMinMps, b.velMaxMps, b.velBits ) ||
				 !w.writeQuantizedFloat( cur.velMps.z, b.velMinMps, b.velMaxMps, b.velBits ) )
				return false;
		}
		if ( ( dirtyMask & kDeltaFieldRot ) != 0u ) {
			if ( !w.writeSmallestThreeQuat( cur.rot, b.quatCompBits ) )
				return false;
		}
		if ( ( dirtyMask & kDeltaFieldAnim ) != 0u ) {
			if ( !w.writeVarUint( cur.animState ) )
				return false;
		}
		if ( ( dirtyMask & kDeltaFieldHealth ) != 0u ) {
			if ( !w.writeBits( cur.healthQ, 16u ) )
				return false;
		}
		if ( ( dirtyMask & kDeltaFieldTags ) != 0u ) {
			if ( !w.writeBits( cur.tagBits, 32u ) )
				return false;
		}
		return true;
	}

	static fx::Result<uint8_t, NetSyncError> decodeEntityDelta( BitReader& r, const EntityNetState& base,
																EntityNetState& out,
																const QuantizationBounds& b = {} ) noexcept {
		uint64_t netId = 0;
		uint64_t mask64 = 0;
		if ( !r.readVarUint( netId ) )
			return fx::Result<uint8_t, NetSyncError>::failure(
				r.hasMalformedVarint() ? NetSyncError::MalformedVarint : NetSyncError::BufferUnderflow );
		if ( !r.readBits( 6u, mask64 ) )
			return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
		out = base;
		out.netId = uint32_t( netId );
		const uint8_t mask = uint8_t( mask64 );
		if ( ( mask & kDeltaFieldPos ) != 0u ) {
			float x = 0.f, y = 0.f, z = 0.f;
			if ( !r.readQuantizedFloat( b.posMinCm, b.posMaxCm, b.posBits, x ) ||
				 !r.readQuantizedFloat( b.posMinCm, b.posMaxCm, b.posBits, y ) ||
				 !r.readQuantizedFloat( b.posMinCm, b.posMaxCm, b.posBits, z ) )
				return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			out.posCm = simd_make_float3( x, y, z );
		}
		if ( ( mask & kDeltaFieldVel ) != 0u ) {
			float vx = 0.f, vy = 0.f, vz = 0.f;
			if ( !r.readQuantizedFloat( b.velMinMps, b.velMaxMps, b.velBits, vx ) ||
				 !r.readQuantizedFloat( b.velMinMps, b.velMaxMps, b.velBits, vy ) ||
				 !r.readQuantizedFloat( b.velMinMps, b.velMaxMps, b.velBits, vz ) )
				return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			out.velMps = simd_make_float3( vx, vy, vz );
		}
		if ( ( mask & kDeltaFieldRot ) != 0u ) {
			if ( !r.readSmallestThreeQuat( out.rot, b.quatCompBits ) )
				return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
		}
		if ( ( mask & kDeltaFieldAnim ) != 0u ) {
			uint64_t anim = 0;
			if ( !r.readVarUint( anim ) )
				return fx::Result<uint8_t, NetSyncError>::failure(
					r.hasMalformedVarint() ? NetSyncError::MalformedVarint : NetSyncError::BufferUnderflow );
			out.animState = uint16_t( anim );
		}
		if ( ( mask & kDeltaFieldHealth ) != 0u ) {
			uint64_t hp = 0;
			if ( !r.readBits( 16u, hp ) )
				return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			out.healthQ = uint16_t( hp );
		}
		if ( ( mask & kDeltaFieldTags ) != 0u ) {
			uint64_t tb = 0;
			if ( !r.readBits( 32u, tb ) )
				return fx::Result<uint8_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			out.tagBits = uint32_t( tb );
		}
		return fx::Result<uint8_t, NetSyncError>::success( mask );
	}
};

// ============================================================================
// 3. GGPO-Class Rollback Input Predictor & Resimulation Driver
// ============================================================================

struct RollbackConfig {
	uint32_t peerCount = 2u;
	uint32_t localPeerId = 0u;
	uint32_t inputDelayFrames = 2u;
	uint32_t maxRollbackFrames = 16u;

	static void readFields( engine::core::ConfigReader& r, RollbackConfig& c ) {
		c.peerCount = r.requireUint( "peer_count", 1u, 16u );
		c.localPeerId = r.requireUint( "local_peer_id", 0u, 15u );
		c.inputDelayFrames = r.requireUint( "input_delay_frames", 0u, 32u );
		c.maxRollbackFrames = r.requireUint( "max_rollback_frames", 1u, 120u );
		if ( r.ok() && c.localPeerId >= c.peerCount ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "local_peer_id",
					"local_peer_id must be < peer_count" );
		}
	}
};

struct RollbackStats {
	uint64_t rollbackCount = 0;
	uint64_t totalResimulatedTicks = 0;
	uint64_t mispredictionsDetected = 0;
	uint32_t maxRollbackDepthObserved = 0;
};

struct RollbackStepReceipt {
	uint64_t simulatedTick = 0;
	uint64_t localInputTargetTick = 0;
	uint64_t stateDigest = 0;
	bool rolledBack = false;
	uint32_t resimulatedTicks = 0;
};

template <class Input, size_t MaxBundle = 8u> struct RedundantInputPacket {
	uint32_t peerId = 0;
	uint32_t count = 0;
	std::array<uint64_t, MaxBundle> ticks{};
	std::array<Input, MaxBundle> inputs{};
};

template <class State, class Input, size_t MaxPeers = 4u, size_t HistorySize = 128u> class RollbackSession {
	static_assert( HistorySize >= 16u && ( ( HistorySize & ( HistorySize - 1u ) ) == 0u ),
				   "RollbackSession HistorySize must be a power of two >= 16" );
	static_assert( std::is_trivially_copyable_v<Input>, "Rollback Input must be trivially copyable" );

	static constexpr size_t kMask = HistorySize - 1u;
	static constexpr uint64_t kNoMispredict = std::numeric_limits<uint64_t>::max();

	struct InputSlot {
		uint64_t tick = std::numeric_limits<uint64_t>::max();
		Input predicted{};
		Input confirmed{};
		bool isConfirmed = false;
	};

	RollbackConfig cfg{};
	State liveState{};
	uint64_t currentTick = 0;
	uint64_t authoritativeFloorTick_ = 0;
	uint64_t earliestMispredictTick = kNoMispredict;
	bool desynced = false;
	RollbackStats stats{};

	uint64_t clampedRollbackStart() const noexcept {
		if ( earliestMispredictTick == kNoMispredict )
			return kNoMispredict;
		if ( authoritativeFloorTick_ == std::numeric_limits<uint64_t>::max() )
			return kNoMispredict;
		return std::max( earliestMispredictTick, authoritativeFloorTick_ + 1u );
	}

	std::array<State, HistorySize> stateHistory{};
	std::array<uint64_t, HistorySize> digestHistory{};
	std::array<std::array<InputSlot, HistorySize>, MaxPeers> peerInputs{};

	// Predict remote peer input at `tick` by repeating the most recent confirmed input <= tick.
	Input predictInputFor( uint32_t peerId, uint64_t tick ) const noexcept {
		const size_t maxLookback = std::min<size_t>( size_t( tick ), HistorySize - 1u );
		for ( size_t back = 1u; back <= maxLookback; ++back ) {
			const uint64_t probeTick = tick - back;
			const auto& slot = peerInputs[peerId][probeTick & kMask];
			if ( slot.tick == probeTick && slot.isConfirmed )
				return slot.confirmed;
		}
		return Input{};
	}

	void seedStartupDelayInputs() noexcept {
		for ( uint32_t p = 0; p < cfg.peerCount; ++p ) {
			for ( uint64_t t = 0; t <= cfg.inputDelayFrames; ++t ) {
				auto& s = peerInputs[p][t & kMask];
				s.tick = t;
				s.predicted = Input{};
				s.confirmed = Input{};
				s.isConfirmed = true;
			}
		}
	}

public:
	RollbackSession() = default;

	template <class DigestFn>
	fx::Result<fx::Unit, NetSyncError> initialize( RollbackConfig config, const State& initialState,
												   DigestFn&& digestFn ) noexcept {
		if ( config.peerCount == 0u || config.peerCount > MaxPeers || config.localPeerId >= config.peerCount ||
			 config.maxRollbackFrames == 0u ||
			 size_t( config.inputDelayFrames ) + size_t( config.maxRollbackFrames ) + 4u >= HistorySize ) {
			return fx::Result<fx::Unit, NetSyncError>::failure( NetSyncError::InvalidConfig );
		}
		cfg = config;
		liveState = initialState;
		currentTick = 0;
		authoritativeFloorTick_ = 0;
		earliestMispredictTick = kNoMispredict;
		desynced = false;
		stats = {};
		for ( auto& peerArr : peerInputs )
			peerArr.fill( InputSlot{} );
		stateHistory[0] = initialState;
		digestHistory[0] = digestFn( initialState );
		seedStartupDelayInputs();
		return fx::Result<fx::Unit, NetSyncError>::success( fx::Unit{} );
	}

	// Ingest one confirmed remote input. Detects deterministic misprediction if already simulated.
	fx::Result<bool, NetSyncError> receiveRemoteInput( uint32_t peerId, uint64_t tick,
													   const Input& confirmedInput ) noexcept {
		if ( peerId >= cfg.peerCount )
			return fx::Result<bool, NetSyncError>::failure( NetSyncError::InvalidPeer );
		if ( peerId == cfg.localPeerId || tick <= authoritativeFloorTick_ )
			return fx::Result<bool, NetSyncError>::success( false );
		if ( currentTick >= HistorySize && tick <= currentTick - HistorySize + 1u )
			return fx::Result<bool, NetSyncError>::failure( NetSyncError::TickOutOfHistoryWindow );
		const uint64_t maxFutureOffset = HistorySize > size_t( cfg.maxRollbackFrames ) + 1u
											 ? uint64_t( HistorySize - 1u - size_t( cfg.maxRollbackFrames ) )
											 : 0ull;
		if ( tick > currentTick && ( tick - currentTick ) > maxFutureOffset )
			return fx::Result<bool, NetSyncError>::failure( NetSyncError::TickOutOfHistoryWindow );

		auto& slot = peerInputs[peerId][tick & kMask];
		if ( slot.tick == tick && slot.isConfirmed )
			return fx::Result<bool, NetSyncError>::success( false ); // duplicate delivery

		bool mispredicted = false;
		if ( tick <= currentTick ) {
			// Already simulated this tick using prediction: check exact input equality!
			if ( slot.tick != tick || !( slot.predicted == confirmedInput ) ) {
				mispredicted = true;
				++stats.mispredictionsDetected;
				if ( tick < earliestMispredictTick )
					earliestMispredictTick = tick;
			}
		}
		slot.tick = tick;
		slot.confirmed = confirmedInput;
		slot.isConfirmed = true;
		return fx::Result<bool, NetSyncError>::success( mispredicted );
	}

	template <size_t MaxBundle>
	uint32_t receiveRedundantPacket( const RedundantInputPacket<Input, MaxBundle>& pkt ) noexcept {
		uint32_t newlyMispredicted = 0u;
		const uint32_t n = std::min<uint32_t>( pkt.count, uint32_t( MaxBundle ) );
		for ( uint32_t i = 0; i < n; ++i ) {
			auto r = receiveRemoteInput( pkt.peerId, pkt.ticks[i], pkt.inputs[i] );
			if ( r && r.value() )
				++newlyMispredicted;
		}
		return newlyMispredicted;
	}

	// Build a redundant packet containing up to MaxBundle most recent confirmed local inputs.
	template <size_t MaxBundle = 8u>
	RedundantInputPacket<Input, MaxBundle>
	buildLocalRedundantPacket( uint64_t latestTargetTick ) const noexcept {
		RedundantInputPacket<Input, MaxBundle> pkt{};
		pkt.peerId = cfg.localPeerId;
		const uint64_t firstTick =
			latestTargetTick >= MaxBundle ? ( latestTargetTick - MaxBundle + 1u ) : uint64_t( 1 );
		for ( uint64_t t = firstTick; t <= latestTargetTick && pkt.count < MaxBundle; ++t ) {
			const auto& s = peerInputs[cfg.localPeerId][t & kMask];
			if ( s.tick == t && s.isConfirmed ) {
				pkt.ticks[pkt.count] = t;
				pkt.inputs[pkt.count] = s.confirmed;
				++pkt.count;
			}
		}
		return pkt;
	}

	// Advance simulation by one fixed tick (zero heap allocs!):
	// 1. If any remote misprediction is pending, roll back & deterministically resimulate.
	// 2. Schedule local input at `currentTick + 1 + inputDelayFrames`.
	// 3. Step `currentTick + 1` with confirmed + predicted peer inputs & snapshot state/digest.
	template <class StepFn, class DigestFn>
	fx::Result<RollbackStepReceipt, NetSyncError> advanceTick( const Input& localRawInput, StepFn&& stepFn,
															   DigestFn&& digestFn ) noexcept {
		RollbackStepReceipt receipt{};

		// 1. Rollback & deterministic resimulation on pending misprediction
		if ( earliestMispredictTick != kNoMispredict && earliestMispredictTick <= authoritativeFloorTick_ ) {
			earliestMispredictTick = kNoMispredict;
		}
		const uint64_t rollbackStart = clampedRollbackStart();
		if ( rollbackStart != kNoMispredict && rollbackStart <= currentTick ) {
			const uint64_t depth = currentTick - rollbackStart + 1u;
			if ( depth > cfg.maxRollbackFrames || depth >= HistorySize ) {
				earliestMispredictTick = kNoMispredict;
				desynced = true;
				return fx::Result<RollbackStepReceipt, NetSyncError>::failure(
					NetSyncError::RollbackWindowExceeded );
			}

			liveState = stateHistory[( rollbackStart - 1u ) & kMask];
			for ( uint64_t t = rollbackStart; t <= currentTick; ++t ) {
				std::array<Input, MaxPeers> frameInputs{};
				for ( uint32_t p = 0; p < cfg.peerCount; ++p ) {
					auto& slot = peerInputs[p][t & kMask];
					if ( slot.tick == t && slot.isConfirmed ) {
						frameInputs[p] = slot.confirmed;
						slot.predicted = slot.confirmed;
					} else {
						const Input pred = predictInputFor( p, t );
						frameInputs[p] = pred;
						slot.tick = t;
						slot.predicted = pred;
						slot.isConfirmed = false;
					}
				}
				stepFn( liveState, t, std::span<const Input>( frameInputs.data(), cfg.peerCount ) );
				stateHistory[t & kMask] = liveState;
				digestHistory[t & kMask] = digestFn( liveState );
				++stats.totalResimulatedTicks;
				++receipt.resimulatedTicks;
			}
			++stats.rollbackCount;
			stats.maxRollbackDepthObserved = std::max( stats.maxRollbackDepthObserved, uint32_t( depth ) );
			receipt.rolledBack = true;
			earliestMispredictTick = kNoMispredict;
		}

		// 2. Schedule delayed local input
		const uint64_t nextTick = currentTick + 1u;
		const uint64_t localTargetTick = nextTick + cfg.inputDelayFrames;
		{
			auto& localSlot = peerInputs[cfg.localPeerId][localTargetTick & kMask];
			localSlot.tick = localTargetTick;
			localSlot.confirmed = localRawInput;
			localSlot.predicted = localRawInput;
			localSlot.isConfirmed = true;
		}

		// 3. Step nextTick forward using confirmed inputs or repeat-last predictions
		std::array<Input, MaxPeers> frameInputs{};
		for ( uint32_t p = 0; p < cfg.peerCount; ++p ) {
			auto& slot = peerInputs[p][nextTick & kMask];
			if ( slot.tick == nextTick && slot.isConfirmed ) {
				frameInputs[p] = slot.confirmed;
				slot.predicted = slot.confirmed;
			} else {
				const Input pred = predictInputFor( p, nextTick );
				frameInputs[p] = pred;
				slot.tick = nextTick;
				slot.predicted = pred;
				slot.isConfirmed = false;
			}
		}

		stepFn( liveState, nextTick, std::span<const Input>( frameInputs.data(), cfg.peerCount ) );
		currentTick = nextTick;
		stateHistory[currentTick & kMask] = liveState;
		digestHistory[currentTick & kMask] = digestFn( liveState );

		receipt.simulatedTick = currentTick;
		receipt.localInputTargetTick = localTargetTick;
		receipt.stateDigest = digestHistory[currentTick & kMask];
		return fx::Result<RollbackStepReceipt, NetSyncError>::success( receipt );
	}

	// Flush any pending rollback without advancing `currentTick` (e.g., end-of-match verification).
	template <class StepFn, class DigestFn>
	fx::Result<uint32_t, NetSyncError> flushPendingRollback( StepFn&& stepFn, DigestFn&& digestFn ) noexcept {
		if ( earliestMispredictTick != kNoMispredict && earliestMispredictTick <= authoritativeFloorTick_ ) {
			earliestMispredictTick = kNoMispredict;
		}
		const uint64_t rollbackStart = clampedRollbackStart();
		if ( rollbackStart == kNoMispredict || rollbackStart > currentTick )
			return fx::Result<uint32_t, NetSyncError>::success( 0u );
		const uint64_t depth = currentTick - rollbackStart + 1u;
		if ( depth > cfg.maxRollbackFrames || depth >= HistorySize ) {
			earliestMispredictTick = kNoMispredict;
			desynced = true;
			return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::RollbackWindowExceeded );
		}
		liveState = stateHistory[( rollbackStart - 1u ) & kMask];
		uint32_t resim = 0u;
		for ( uint64_t t = rollbackStart; t <= currentTick; ++t ) {
			std::array<Input, MaxPeers> frameInputs{};
			for ( uint32_t p = 0; p < cfg.peerCount; ++p ) {
				auto& slot = peerInputs[p][t & kMask];
				if ( slot.tick == t && slot.isConfirmed ) {
					frameInputs[p] = slot.confirmed;
					slot.predicted = slot.confirmed;
				} else {
					const Input pred = predictInputFor( p, t );
					frameInputs[p] = pred;
					slot.tick = t;
					slot.predicted = pred;
					slot.isConfirmed = false;
				}
			}
			stepFn( liveState, t, std::span<const Input>( frameInputs.data(), cfg.peerCount ) );
			stateHistory[t & kMask] = liveState;
			digestHistory[t & kMask] = digestFn( liveState );
			++stats.totalResimulatedTicks;
			++resim;
		}
		++stats.rollbackCount;
		stats.maxRollbackDepthObserved = std::max( stats.maxRollbackDepthObserved, uint32_t( depth ) );
		earliestMispredictTick = kNoMispredict;
		return fx::Result<uint32_t, NetSyncError>::success( resim );
	}

	uint64_t tick() const noexcept { return currentTick; }
	uint64_t authoritativeFloorTick() const noexcept { return authoritativeFloorTick_; }
	const State& state() const noexcept { return liveState; }
	uint64_t digest() const noexcept { return digestHistory[currentTick & kMask]; }
	uint64_t digestAt( uint64_t t ) const noexcept { return digestHistory[t & kMask]; }
	const RollbackStats& telemetry() const noexcept { return stats; }
	bool hasPendingRollback() const noexcept {
		const uint64_t rollbackStart = clampedRollbackStart();
		return rollbackStart != kNoMispredict && rollbackStart <= currentTick;
	}
	bool isDesynced() const noexcept { return desynced; }

	template <class DigestFn>
	void resyncFromAuthoritativeState( uint64_t authoritativeTick, const State& authoritativeState,
									   DigestFn&& digestFn ) noexcept {
		liveState = authoritativeState;
		currentTick = authoritativeTick;
		authoritativeFloorTick_ = authoritativeTick;
		earliestMispredictTick = kNoMispredict;
		desynced = false;
		stateHistory[currentTick & kMask] = authoritativeState;
		digestHistory[currentTick & kMask] = digestFn( authoritativeState );
	}
};

// ============================================================================
// 4. Spatial Interest Management (Distance + Frustum Priority Accumulator)
// ============================================================================

struct ObserverView {
	simd_float3 eyePosCm{ 0.f, 0.f, 0.f };
	std::array<simd_float4, 6u> frustumPlanes{};
	float maxRelevancyDistCm = 15000.f;
	float frustumBoost = 3.0f;
	float dirtyBoost = 4.0f;
	bool useFrustum = true;
};

struct DeterministicNetSyncConfig {
	QuantizationBounds quantization{};
	RollbackConfig rollback{};
	float maxRelevancyDistCm = 15000.0f;
	float frustumBoost = 3.0f;
	float dirtyBoost = 4.0f;
	bool useFrustum = true;
	size_t initialTrackedEntities = 256u;

	[[nodiscard]] static engine::core::ConfigResult<DeterministicNetSyncConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DeterministicNetSyncConfig cfg{};
		r.requireObject( "quantization", [&]( engine::core::ConfigReader& sub ) {
			QuantizationBounds::readFields( sub, cfg.quantization );
		} );
		r.requireObject( "rollback", [&]( engine::core::ConfigReader& sub ) {
			RollbackConfig::readFields( sub, cfg.rollback );
		} );
		r.requireObject( "interest", [&]( engine::core::ConfigReader& sub ) {
			cfg.maxRelevancyDistCm = sub.requireFloat( "max_relevancy_dist_cm", 100.0f, 1000000.0f );
			cfg.frustumBoost = sub.requireFloat( "frustum_boost", 1.0f, 100.0f );
			cfg.dirtyBoost = sub.requireFloat( "dirty_boost", 1.0f, 100.0f );
			cfg.useFrustum = sub.requireBool( "use_frustum" );
			cfg.initialTrackedEntities =
				static_cast<size_t>( sub.requireInt64( "initial_tracked_entities", 16, 65536 ) );
		} );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<DeterministicNetSyncConfig>( std::move( st ).error() );
		return engine::core::configOk<DeterministicNetSyncConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DeterministicNetSyncConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DeterministicNetSyncConfig>( "Gameplay/DeterministicNetSync" );
	}
};

struct InterestPacketReport {
	size_t bytesWritten = 0;
	uint32_t entitiesIncluded = 0;
	uint32_t entitiesRelevant = 0;
	uint32_t entitiesDeferred = 0;
	uint32_t entitiesCulled = 0;
};

class InterestManager {
	struct TrackedEntity {
		EntityNetState current{};
		EntityNetState lastAckedBaseline{};
		float boundRadiusCm = 50.f;
		float basePriority = 1.f;
		float accumulatedPriority = 0.f;
		uint64_t lastSentTick = 0;
		bool hasBaseline = false;
	};
	struct Candidate {
		uint32_t index = 0;
		uint32_t netId = 0;
		float priority = 0.f;
		uint8_t dirtyMask = 0;
	};

	std::vector<TrackedEntity> entities;
	std::vector<Candidate> candidateScratch;

	static bool sphereInFrustum( simd_float3 center, float radius,
								 const std::array<simd_float4, 6u>& planes ) noexcept {
		for ( const auto& pl : planes ) {
			if ( simd_dot( pl.xyz, center ) + pl.w < -radius )
				return false;
		}
		return true;
	}

public:
	explicit InterestManager( size_t reserveEntities = 256u ) {
		entities.reserve( reserveEntities );
		candidateScratch.reserve( reserveEntities );
	}

	uint32_t upsertEntity( const EntityNetState& state, float boundRadiusCm = 50.f, float basePriority = 1.f ) {
		for ( uint32_t i = 0; i < uint32_t( entities.size() ); ++i ) {
			if ( entities[i].current.netId == state.netId ) {
				entities[i].current = state;
				entities[i].boundRadiusCm = boundRadiusCm;
				entities[i].basePriority = basePriority;
				return i;
			}
		}
		const uint32_t idx = uint32_t( entities.size() );
		entities.push_back(
			TrackedEntity{ state, EntityNetState{}, boundRadiusCm, basePriority, 0.f, 0ull, false } );
		if ( candidateScratch.capacity() < entities.size() )
			candidateScratch.reserve( entities.capacity() );
		return idx;
	}

	// Build a strictly bandwidth-capped delta packet (0 heap allocations in steady state!).
	// Packet layout: [varint entityCount][entityDelta_0 ... entityDelta_{k-1}]
	// Note: writes entityCount into a fixed 16-bit header so greedy filling never needs re-encoding!
	fx::Result<InterestPacketReport, NetSyncError>
	buildBudgetedPacket( uint64_t tick, const ObserverView& observer, size_t maxPacketBytes,
						 std::span<uint8_t> outBuffer, const QuantizationBounds& bounds = {} ) noexcept {
		const size_t effectiveBudget = std::min( maxPacketBytes, outBuffer.size() );
		if ( effectiveBudget < 2u )
			return fx::Result<InterestPacketReport, NetSyncError>::failure( NetSyncError::BufferOverflow );

		InterestPacketReport report{};
		candidateScratch.clear();

		for ( uint32_t i = 0; i < uint32_t( entities.size() ); ++i ) {
			auto& e = entities[i];
			const float dist = simd_length( e.current.posCm - observer.eyePosCm );
			if ( dist > observer.maxRelevancyDistCm + e.boundRadiusCm ) {
				++report.entitiesCulled;
				continue;
			}
			const bool inFrustum = !observer.useFrustum ||
								   sphereInFrustum( e.current.posCm, e.boundRadiusCm, observer.frustumPlanes );
			const uint8_t dirty =
				e.hasBaseline ? DeltaSnapshotCodec::computeDirtyMask( e.current, e.lastAckedBaseline, bounds )
							  : uint8_t( kDeltaFieldAll );
			const float distWeight = 1.f / ( 1.f + dist * 0.002f );
			const float frustumMul = inFrustum ? observer.frustumBoost : 0.35f;
			const float dirtyMul = dirty != 0u ? observer.dirtyBoost : 0.1f;
			e.accumulatedPriority += e.basePriority * distWeight * frustumMul * dirtyMul;

			if ( dirty != 0u ) {
				++report.entitiesRelevant;
				candidateScratch.push_back( Candidate{ i, e.current.netId, e.accumulatedPriority, dirty } );
			}
		}

		// Deterministic priority sort (highest priority first, tie-break by netId)
		std::sort( candidateScratch.begin(), candidateScratch.end(),
				   []( const Candidate& a, const Candidate& b ) {
					   if ( a.priority != b.priority )
						   return a.priority > b.priority;
					   return a.netId < b.netId;
				   } );

		std::span<uint8_t> budgetSpan = outBuffer.first( effectiveBudget );
		BitWriter writer( budgetSpan );
		// Reserve 16-bit entity count prefix at byte 0..1
		if ( !writer.writeBits( 0u, 16u ) )
			return fx::Result<InterestPacketReport, NetSyncError>::failure( NetSyncError::BufferOverflow );

		for ( const auto& cand : candidateScratch ) {
			if ( report.entitiesIncluded >= std::numeric_limits<uint16_t>::max() ) {
				++report.entitiesDeferred;
				continue;
			}
			const auto saved = writer.mark();
			auto& e = entities[cand.index];
			if ( DeltaSnapshotCodec::encodeEntityDelta( writer, e.current, cand.dirtyMask, bounds ) ) {
				e.lastAckedBaseline.netId = e.current.netId;
				if ( ( cand.dirtyMask & kDeltaFieldPos ) != 0u )
					e.lastAckedBaseline.posCm = e.current.posCm;
				if ( ( cand.dirtyMask & kDeltaFieldVel ) != 0u )
					e.lastAckedBaseline.velMps = e.current.velMps;
				if ( ( cand.dirtyMask & kDeltaFieldRot ) != 0u )
					e.lastAckedBaseline.rot = e.current.rot;
				if ( ( cand.dirtyMask & kDeltaFieldAnim ) != 0u )
					e.lastAckedBaseline.animState = e.current.animState;
				if ( ( cand.dirtyMask & kDeltaFieldHealth ) != 0u )
					e.lastAckedBaseline.healthQ = e.current.healthQ;
				if ( ( cand.dirtyMask & kDeltaFieldTags ) != 0u )
					e.lastAckedBaseline.tagBits = e.current.tagBits;
				e.hasBaseline = true;
				e.accumulatedPriority = 0.f;
				e.lastSentTick = tick;
				++report.entitiesIncluded;
			} else {
				writer.rewind( saved );
				++report.entitiesDeferred;
			}
		}

		// Patch actual included entity count into the 16-bit header prefix
		const uint16_t count16 = uint16_t( report.entitiesIncluded );
		budgetSpan[0] = uint8_t( count16 & 0xFFu );
		budgetSpan[1] = uint8_t( ( count16 >> 8u ) & 0xFFu );
		report.bytesWritten = writer.bytesWritten();
		return fx::Result<InterestPacketReport, NetSyncError>::success( report );
	}

	// Decode a budgeted packet produced by buildBudgetedPacket().
	template <class LookupBaselineFn, class OnDecodedFn>
	static fx::Result<uint32_t, NetSyncError>
	decodeBudgetedPacket( std::span<const uint8_t> packet, LookupBaselineFn&& lookupBaseline,
						  OnDecodedFn&& onDecoded, const QuantizationBounds& bounds = {} ) noexcept {
		if ( packet.size() < 2u )
			return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
		BitReader reader( packet );
		uint64_t count64 = 0;
		if ( !reader.readBits( 16u, count64 ) )
			return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
		const uint32_t count = uint32_t( count64 );
		for ( uint32_t i = 0; i < count; ++i ) {
			// Decode netId + dirtyMask first so caller can supply the per-entity baseline.
			uint64_t netId = 0;
			uint64_t mask64 = 0;
			if ( !reader.readVarUint( netId ) )
				return fx::Result<uint32_t, NetSyncError>::failure( reader.hasMalformedVarint()
																		? NetSyncError::MalformedVarint
																		: NetSyncError::BufferUnderflow );
			if ( !reader.readBits( 6u, mask64 ) )
				return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			EntityNetState state = lookupBaseline( uint32_t( netId ) );
			state.netId = uint32_t( netId );
			const uint8_t mask = uint8_t( mask64 );
			if ( ( mask & kDeltaFieldPos ) != 0u ) {
				float x = 0.f, y = 0.f, z = 0.f;
				if ( !reader.readQuantizedFloat( bounds.posMinCm, bounds.posMaxCm, bounds.posBits, x ) ||
					 !reader.readQuantizedFloat( bounds.posMinCm, bounds.posMaxCm, bounds.posBits, y ) ||
					 !reader.readQuantizedFloat( bounds.posMinCm, bounds.posMaxCm, bounds.posBits, z ) )
					return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
				state.posCm = simd_make_float3( x, y, z );
			}
			if ( ( mask & kDeltaFieldVel ) != 0u ) {
				float vx = 0.f, vy = 0.f, vz = 0.f;
				if ( !reader.readQuantizedFloat( bounds.velMinMps, bounds.velMaxMps, bounds.velBits, vx ) ||
					 !reader.readQuantizedFloat( bounds.velMinMps, bounds.velMaxMps, bounds.velBits, vy ) ||
					 !reader.readQuantizedFloat( bounds.velMinMps, bounds.velMaxMps, bounds.velBits, vz ) )
					return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
				state.velMps = simd_make_float3( vx, vy, vz );
			}
			if ( ( mask & kDeltaFieldRot ) != 0u ) {
				if ( !reader.readSmallestThreeQuat( state.rot, bounds.quatCompBits ) )
					return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
			}
			if ( ( mask & kDeltaFieldAnim ) != 0u ) {
				uint64_t anim = 0;
				if ( !reader.readVarUint( anim ) )
					return fx::Result<uint32_t, NetSyncError>::failure( reader.hasMalformedVarint()
																			? NetSyncError::MalformedVarint
																			: NetSyncError::BufferUnderflow );
				state.animState = uint16_t( anim );
			}
			if ( ( mask & kDeltaFieldHealth ) != 0u ) {
				uint64_t hp = 0;
				if ( !reader.readBits( 16u, hp ) )
					return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
				state.healthQ = uint16_t( hp );
			}
			if ( ( mask & kDeltaFieldTags ) != 0u ) {
				uint64_t tb = 0;
				if ( !reader.readBits( 32u, tb ) )
					return fx::Result<uint32_t, NetSyncError>::failure( NetSyncError::BufferUnderflow );
				state.tagBits = uint32_t( tb );
			}
			onDecoded( state, mask );
		}
		return fx::Result<uint32_t, NetSyncError>::success( count );
	}

	size_t entityCount() const noexcept { return entities.size(); }
};

} // namespace engine::netsync
