#pragma once
#ifndef ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_H
#define ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_H

// Pure C++20 POD ABI, error taxonomy, explicit state enums, and zero-dependency
// FIPS 180-4 SHA-256 / RFC 2104 HMAC-SHA256 / FNV-1a 64-bit checksum primitives
// for OrraMetal's deterministic GGPO rollback netcode, MMO spatial AOI, CRDT
// cloud persistence / UGC manifest verification, and CDN portal world streaming.

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>

namespace engine::network::frontier {

inline constexpr size_t kSha256DigestBytes = 32u;
inline constexpr size_t kSha256BlockBytes = 64u;
inline constexpr uint64_t kFnv1aOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnv1aPrime64 = 1099511628211ull;
inline constexpr uint32_t kPortalStreamMagic = 0x5052544Cu;
inline constexpr uint32_t kUgcManifestMagic = 0x5547434Du;
inline constexpr int32_t kInvalidRollbackFrame = -1;
inline constexpr uint32_t kInvalidAoiEntityId = 0u;
inline constexpr uint32_t kInvalidAoiSlotSentinel = std::numeric_limits<uint32_t>::max();
inline constexpr uint32_t kInvalidPortalId = 0u;
inline constexpr uint64_t kInvalidChunkId = 0ull;
inline constexpr float kRsDirectionEpsilon = 1e-6f;

enum class RollbackStreamingError : uint8_t {
	None = 0,
	NotInitialized = 1,
	Disabled = 2,
	InvalidArgument = 3,
	NonFiniteInput = 4,
	CapacityExceeded = 5,
	FrameOutOfWindow = 6,
	SnapshotMissing = 7,
	DesyncDetected = 8,
	BandwidthBudgetExceeded = 9,
	EntityNotFound = 10,
	HistoryEmpty = 11,
	RewindExceeded = 12,
	InvalidTimestamp = 13,
	HashMismatch = 14,
	SignatureMismatch = 15,
	MissingDependency = 16,
	VersionMismatch = 17,
	DependencyCycle = 18,
	ModConflict = 19,
	DuplicateIdentifier = 20,
	ChunkNotFound = 21,
	ChunkNotResident = 22,
	RangeValidationFailed = 23,
	CacheBudgetExceeded = 24,
	InvalidPortalState = 25,
	PortalSwapNotReady = 26,
	RetryBudgetExhausted = 27,
};

[[nodiscard]] constexpr std::string_view rollbackStreamingErrorName( RollbackStreamingError err ) noexcept {
	switch ( err ) {
		case RollbackStreamingError::None:
			return "None";
		case RollbackStreamingError::NotInitialized:
			return "NotInitialized";
		case RollbackStreamingError::Disabled:
			return "Disabled";
		case RollbackStreamingError::InvalidArgument:
			return "InvalidArgument";
		case RollbackStreamingError::NonFiniteInput:
			return "NonFiniteInput";
		case RollbackStreamingError::CapacityExceeded:
			return "CapacityExceeded";
		case RollbackStreamingError::FrameOutOfWindow:
			return "FrameOutOfWindow";
		case RollbackStreamingError::SnapshotMissing:
			return "SnapshotMissing";
		case RollbackStreamingError::DesyncDetected:
			return "DesyncDetected";
		case RollbackStreamingError::BandwidthBudgetExceeded:
			return "BandwidthBudgetExceeded";
		case RollbackStreamingError::EntityNotFound:
			return "EntityNotFound";
		case RollbackStreamingError::HistoryEmpty:
			return "HistoryEmpty";
		case RollbackStreamingError::RewindExceeded:
			return "RewindExceeded";
		case RollbackStreamingError::InvalidTimestamp:
			return "InvalidTimestamp";
		case RollbackStreamingError::HashMismatch:
			return "HashMismatch";
		case RollbackStreamingError::SignatureMismatch:
			return "SignatureMismatch";
		case RollbackStreamingError::MissingDependency:
			return "MissingDependency";
		case RollbackStreamingError::VersionMismatch:
			return "VersionMismatch";
		case RollbackStreamingError::DependencyCycle:
			return "DependencyCycle";
		case RollbackStreamingError::ModConflict:
			return "ModConflict";
		case RollbackStreamingError::DuplicateIdentifier:
			return "DuplicateIdentifier";
		case RollbackStreamingError::ChunkNotFound:
			return "ChunkNotFound";
		case RollbackStreamingError::ChunkNotResident:
			return "ChunkNotResident";
		case RollbackStreamingError::RangeValidationFailed:
			return "RangeValidationFailed";
		case RollbackStreamingError::CacheBudgetExceeded:
			return "CacheBudgetExceeded";
		case RollbackStreamingError::InvalidPortalState:
			return "InvalidPortalState";
		case RollbackStreamingError::PortalSwapNotReady:
			return "PortalSwapNotReady";
		case RollbackStreamingError::RetryBudgetExhausted:
			return "RetryBudgetExhausted";
	}
	return "Unknown";
}

enum class RollbackInputStatus : uint8_t {
	Unreceived = 0,
	Predicted = 1,
	Confirmed = 2,
};

enum class AoiTier : uint8_t {
	Near = 0,
	Mid = 1,
	Far = 2,
	Culled = 3,
};

enum class ChunkResidencyState : uint8_t {
	Unloaded = 0,
	Queued = 1,
	Fetching = 2,
	VerifiedResident = 3,
	Failed = 4,
};

enum class PortalSwapState : uint8_t {
	Idle = 0,
	Preloading = 1,
	ReadyToCommit = 2,
	Swapped = 3,
	Aborted = 4,
};

struct RsVec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr RsVec3f operator+( const RsVec3f& rhs ) const noexcept {
		return RsVec3f{ x + rhs.x, y + rhs.y, z + rhs.z };
	}
	[[nodiscard]] constexpr RsVec3f operator-( const RsVec3f& rhs ) const noexcept {
		return RsVec3f{ x - rhs.x, y - rhs.y, z - rhs.z };
	}
	[[nodiscard]] constexpr RsVec3f operator*( float s ) const noexcept {
		return RsVec3f{ x * s, y * s, z * s };
	}
	[[nodiscard]] constexpr bool operator==( const RsVec3f& ) const noexcept = default;
};

static_assert( sizeof( RsVec3f ) == 12u, "RsVec3f must be tightly packed 12 bytes" );
static_assert( std::is_trivially_copyable_v<RsVec3f>, "RsVec3f must be trivially copyable" );

[[nodiscard]] inline bool rsIsFinite( float v ) noexcept {
	return std::isfinite( v );
}

[[nodiscard]] inline bool rsIsFinite( double v ) noexcept {
	return std::isfinite( v );
}

[[nodiscard]] inline bool rsIsFinite( const RsVec3f& v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] constexpr float rsDot3( const RsVec3f& a, const RsVec3f& b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr float rsLengthSq3( const RsVec3f& v ) noexcept {
	return rsDot3( v, v );
}

[[nodiscard]] inline float rsLength3( const RsVec3f& v ) noexcept {
	const float l2 = rsLengthSq3( v );
	return ( l2 > 0.0f && std::isfinite( l2 ) ) ? std::sqrt( l2 ) : 0.0f;
}

[[nodiscard]] inline RsVec3f rsNormalizeOrZero( const RsVec3f& v ) noexcept {
	const float len = rsLength3( v );
	if ( len <= kRsDirectionEpsilon ) {
		return RsVec3f{ 0.0f, 0.0f, 0.0f };
	}
	const float inv = 1.0f / len;
	return RsVec3f{ v.x * inv, v.y * inv, v.z * inv };
}

[[nodiscard]] constexpr RsVec3f rsLerp3( const RsVec3f& a, const RsVec3f& b, float t ) noexcept {
	return RsVec3f{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
}

struct RsAabb3f {
	RsVec3f min{};
	RsVec3f max{};

	[[nodiscard]] bool rayIntersect( const RsVec3f& origin, const RsVec3f& dir, float maxDist,
									 float& outT ) const noexcept {
		if ( !rsIsFinite( origin ) || !rsIsFinite( dir ) || !rsIsFinite( maxDist ) || maxDist < 0.0f ) {
			return false;
		}
		float tMin = 0.0f;
		float tMax = maxDist;
		const float o[3] = { origin.x, origin.y, origin.z };
		const float d[3] = { dir.x, dir.y, dir.z };
		const float lo[3] = { min.x, min.y, min.z };
		const float hi[3] = { max.x, max.y, max.z };
		for ( int axis = 0; axis < 3; ++axis ) {
			if ( std::fabs( d[axis] ) <= kRsDirectionEpsilon ) {
				if ( o[axis] < lo[axis] || o[axis] > hi[axis] ) {
					return false;
				}
			} else {
				const float invD = 1.0f / d[axis];
				float t0 = ( lo[axis] - o[axis] ) * invD;
				float t1 = ( hi[axis] - o[axis] ) * invD;
				if ( t0 > t1 ) {
					std::swap( t0, t1 );
				}
				tMin = std::max( tMin, t0 );
				tMax = std::min( tMax, t1 );
				if ( tMin > tMax ) {
					return false;
				}
			}
		}
		outT = tMin;
		return true;
	}
};

struct Sha256Digest {
	std::array<uint8_t, kSha256DigestBytes> bytes{};

	[[nodiscard]] constexpr bool operator==( const Sha256Digest& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const Sha256Digest& ) const noexcept = default;

	[[nodiscard]] bool constantTimeEquals( const Sha256Digest& rhs ) const noexcept {
		uint8_t diff = 0u;
		for ( size_t i = 0; i < kSha256DigestBytes; ++i ) {
			diff |= static_cast<uint8_t>( bytes[i] ^ rhs.bytes[i] );
		}
		return diff == 0u;
	}
};

static_assert( sizeof( Sha256Digest ) == kSha256DigestBytes, "Sha256Digest must be 32 bytes" );
static_assert( std::is_trivially_copyable_v<Sha256Digest>, "Sha256Digest must be trivially copyable" );

struct FrameChecksumRecord {
	int32_t frame = kInvalidRollbackFrame;
	uint32_t flags = 0u;
	uint64_t fnv64 = 0ull;
	Sha256Digest sha256{};
	bool hasSha256 = false;
	bool valid = false;

	[[nodiscard]] bool matches( const FrameChecksumRecord& rhs ) const noexcept {
		if ( !valid || !rhs.valid || frame != rhs.frame ) {
			return false;
		}
		if ( fnv64 != rhs.fnv64 ) {
			return false;
		}
		if ( hasSha256 && rhs.hasSha256 && !sha256.constantTimeEquals( rhs.sha256 ) ) {
			return false;
		}
		return true;
	}
};

struct RollbackTelemetry {
	uint64_t framesSimulated = 0ull;
	uint64_t rollbacksTriggered = 0ull;
	uint64_t totalFramesResimulated = 0ull;
	uint64_t mispredictionsDetected = 0ull;
	uint64_t desyncsDetected = 0ull;
	uint32_t maxRollbackDepth = 0u;
	int32_t confirmedFrame = kInvalidRollbackFrame;
	int32_t localFrame = 0;
	int32_t frameAdvantage = 0;
};

struct AoiEntityState {
	uint32_t entityId = kInvalidAoiEntityId;
	uint32_t ownerClientId = 0u;
	RsVec3f position{};
	RsVec3f velocity{};
	float boundingRadiusM = 0.5f;
	float importanceWeight = 1.0f;
	uint32_t flags = 0u;
	uint64_t lastUpdatedTick = 0ull;
};

static_assert( std::is_trivially_copyable_v<AoiEntityState>, "AoiEntityState must be trivially copyable" );

struct AoiViewerState {
	uint32_t viewerId = 0u;
	RsVec3f position{};
	RsVec3f forwardDir{ 0.0f, 0.0f, 1.0f };
	RsVec3f velocity{};
};

struct AoiReplicationEntry {
	uint32_t entityId = kInvalidAoiEntityId;
	AoiTier tier = AoiTier::Culled;
	uint16_t serializedBytes = 0u;
	float distanceM = 0.0f;
	float priorityScore = 0.0f;
	uint64_t lastSentTick = 0ull;
};

struct AoiTickReport {
	uint32_t candidatesScanned = 0u;
	uint32_t nearCount = 0u;
	uint32_t midCount = 0u;
	uint32_t farCount = 0u;
	uint32_t culledCount = 0u;
	uint32_t dueCount = 0u;
	uint32_t sentCount = 0u;
	uint32_t deferredCount = 0u;
	uint32_t bytesUsed = 0u;
	uint32_t byteBudget = 0u;
};

struct EntityInterpolationSample {
	double timestampSec = 0.0;
	RsVec3f position{};
	RsVec3f velocity{};
};

struct RewindHitboxSample {
	double timestampSec = 0.0;
	RsVec3f center{};
	RsVec3f halfExtents{ 0.5f, 0.5f, 0.5f };
	float radiusM = 0.5f;
	uint32_t tick = 0u;
};

struct RewindHitValidationResult {
	bool hit = false;
	bool rewindClamped = false;
	uint32_t entityId = kInvalidAoiEntityId;
	double queriedTimeSec = 0.0;
	double resolvedTimeSec = 0.0;
	RsVec3f rewoundCenter{};
	float rayDistanceM = 0.0f;
};

struct CrdtDot {
	uint32_t replicaId = 0u;
	uint64_t sequence = 0ull;

	[[nodiscard]] constexpr bool operator==( const CrdtDot& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const CrdtDot& ) const noexcept = default;
};

struct SemVer {
	uint32_t major = 0u;
	uint32_t minor = 0u;
	uint32_t patch = 0u;

	[[nodiscard]] constexpr bool operator==( const SemVer& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const SemVer& ) const noexcept = default;
};

struct SemVerConstraint {
	SemVer minInclusive{};
	SemVer maxExclusive{};
	bool hasMaxExclusive = false;

	[[nodiscard]] constexpr bool satisfiedBy( const SemVer& v ) const noexcept {
		if ( v < minInclusive ) {
			return false;
		}
		if ( hasMaxExclusive && !( v < maxExclusive ) ) {
			return false;
		}
		return true;
	}
};

struct HttpByteRange {
	uint64_t offsetBytes = 0ull;
	uint64_t lengthBytes = 0ull;
	uint64_t totalResourceBytes = 0ull;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		if ( totalResourceBytes == 0ull || lengthBytes == 0ull ) {
			return false;
		}
		if ( offsetBytes > totalResourceBytes ) {
			return false;
		}
		return lengthBytes <= ( totalResourceBytes - offsetBytes );
	}
};

struct WorldChunkDescriptor {
	uint64_t chunkId = kInvalidChunkId;
	uint32_t worldId = 0u;
	RsVec3f centerM{};
	float radiusM = 1.0f;
	uint64_t totalBytes = 0ull;
	Sha256Digest expectedSha256{};
};

struct PortalDescriptor {
	uint32_t portalId = kInvalidPortalId;
	uint32_t sourceWorldId = 0u;
	uint32_t destinationWorldId = 0u;
	RsVec3f entryPositionM{};
	RsVec3f entryNormal{ 0.0f, 0.0f, 1.0f };
	float triggerRadiusM = 2.0f;
	RsVec3f destinationSpawnM{};
};

struct CdnChunkFetchRequest {
	uint64_t chunkId = kInvalidChunkId;
	uint32_t worldId = 0u;
	HttpByteRange range{};
	float priorityScore = 0.0f;
	uint32_t retryAttempt = 0u;
	bool portalDestination = false;
};

struct PortalWorldBufferState {
	uint32_t activeWorldId = 0u;
	uint32_t stagedWorldId = 0u;
	uint32_t activeBufferIndex = 0u;
	uint64_t swapGeneration = 0ull;
	PortalSwapState swapState = PortalSwapState::Idle;
	uint32_t residentDestChunks = 0u;
	uint32_t requiredDestChunks = 0u;
	double lastCommitTimeSec = 0.0;
};

// Zero-allocation FIPS 180-4 SHA-256, RFC 2104 HMAC-SHA256, and FNV-1a 64-bit.
namespace crypto_rs {

[[nodiscard]] inline uint64_t fnv1a64( std::span<const uint8_t> data,
									   uint64_t seed = kFnv1aOffsetBasis64 ) noexcept {
	uint64_t h = seed;
	for ( const uint8_t b : data ) {
		h ^= static_cast<uint64_t>( b );
		h *= kFnv1aPrime64;
	}
	return h;
}

template <class PodT>
	requires std::is_trivially_copyable_v<PodT>
[[nodiscard]] inline uint64_t fnv1a64Pod( const PodT& value, uint64_t seed = kFnv1aOffsetBasis64 ) noexcept {
	const auto* bytes = reinterpret_cast<const uint8_t*>( &value );
	return fnv1a64( std::span<const uint8_t>( bytes, sizeof( PodT ) ), seed );
}

class Sha256Hasher {
	static constexpr std::array<uint32_t, 64> kRoundConstants = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};

	std::array<uint32_t, 8> state_{};
	std::array<uint8_t, kSha256BlockBytes> block_{};
	uint64_t totalBytes_ = 0ull;
	size_t buffered_ = 0u;

	static constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
		return ( x >> n ) | ( x << ( 32u - n ) );
	}

	static uint32_t loadBe32( const uint8_t* p ) noexcept {
		return ( static_cast<uint32_t>( p[0] ) << 24u ) | ( static_cast<uint32_t>( p[1] ) << 16u ) |
			   ( static_cast<uint32_t>( p[2] ) << 8u ) | static_cast<uint32_t>( p[3] );
	}

	static void storeBe32( uint8_t* p, uint32_t v ) noexcept {
		p[0] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
		p[1] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
		p[2] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
		p[3] = static_cast<uint8_t>( v & 0xFFu );
	}

	void compressBlock( const uint8_t* blk ) noexcept {
		uint32_t w[64];
		for ( size_t i = 0; i < 16u; ++i ) {
			w[i] = loadBe32( blk + i * 4u );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}
		uint32_t a = state_[0];
		uint32_t b = state_[1];
		uint32_t c = state_[2];
		uint32_t d = state_[3];
		uint32_t e = state_[4];
		uint32_t f = state_[5];
		uint32_t g = state_[6];
		uint32_t h = state_[7];

		for ( size_t i = 0; i < 64u; ++i ) {
			const uint32_t s1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = h + s1 + ch + kRoundConstants[i] + w[i];
			const uint32_t s0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = s0 + maj;

			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}

		state_[0] += a;
		state_[1] += b;
		state_[2] += c;
		state_[3] += d;
		state_[4] += e;
		state_[5] += f;
		state_[6] += g;
		state_[7] += h;
	}

public:
	Sha256Hasher() noexcept { reset(); }

	void reset() noexcept {
		state_[0] = 0x6a09e667u;
		state_[1] = 0xbb67ae85u;
		state_[2] = 0x3c6ef372u;
		state_[3] = 0xa54ff53au;
		state_[4] = 0x510e527fu;
		state_[5] = 0x9b05688cu;
		state_[6] = 0x1f83d9abu;
		state_[7] = 0x5be0cd19u;
		totalBytes_ = 0ull;
		buffered_ = 0u;
	}

	void update( std::span<const uint8_t> data ) noexcept {
		const uint8_t* ptr = data.data();
		size_t remaining = data.size();
		totalBytes_ += static_cast<uint64_t>( remaining );

		if ( buffered_ > 0u ) {
			const size_t take = std::min( remaining, kSha256BlockBytes - buffered_ );
			std::memcpy( block_.data() + buffered_, ptr, take );
			buffered_ += take;
			ptr += take;
			remaining -= take;
			if ( buffered_ == kSha256BlockBytes ) {
				compressBlock( block_.data() );
				buffered_ = 0u;
			}
		}

		while ( remaining >= kSha256BlockBytes ) {
			compressBlock( ptr );
			ptr += kSha256BlockBytes;
			remaining -= kSha256BlockBytes;
		}

		if ( remaining > 0u ) {
			std::memcpy( block_.data(), ptr, remaining );
			buffered_ = remaining;
		}
	}

	void updateString( std::string_view sv ) noexcept {
		update( std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( sv.data() ), sv.size() ) );
	}

	void updateU32Le( uint32_t v ) noexcept {
		const uint8_t buf[4] = {
			static_cast<uint8_t>( v & 0xFFu ),
			static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ),
			static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ),
			static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ),
		};
		update( buf );
	}

	void updateU64Le( uint64_t v ) noexcept {
		updateU32Le( static_cast<uint32_t>( v & 0xFFFFFFFFull ) );
		updateU32Le( static_cast<uint32_t>( ( v >> 32u ) & 0xFFFFFFFFull ) );
	}

	[[nodiscard]] Sha256Digest finalize() noexcept {
		const uint64_t bitLen = totalBytes_ * 8ull;
		block_[buffered_++] = 0x80u;
		if ( buffered_ > 56u ) {
			std::memset( block_.data() + buffered_, 0, kSha256BlockBytes - buffered_ );
			compressBlock( block_.data() );
			buffered_ = 0u;
		}
		std::memset( block_.data() + buffered_, 0, 56u - buffered_ );
		for ( int i = 0; i < 8; ++i ) {
			block_[56u + static_cast<size_t>( i )] =
				static_cast<uint8_t>( ( bitLen >> ( 56u - static_cast<uint32_t>( i ) * 8u ) ) & 0xFFu );
		}
		compressBlock( block_.data() );

		Sha256Digest out{};
		for ( size_t i = 0; i < 8u; ++i ) {
			storeBe32( out.bytes.data() + i * 4u, state_[i] );
		}
		reset();
		return out;
	}
};

[[nodiscard]] inline Sha256Digest sha256( std::span<const uint8_t> data ) noexcept {
	Sha256Hasher h;
	h.update( data );
	return h.finalize();
}

template <class PodT>
	requires std::is_trivially_copyable_v<PodT>
[[nodiscard]] inline Sha256Digest sha256Pod( const PodT& value ) noexcept {
	const auto* bytes = reinterpret_cast<const uint8_t*>( &value );
	return sha256( std::span<const uint8_t>( bytes, sizeof( PodT ) ) );
}

[[nodiscard]] inline Sha256Digest hmacSha256( std::span<const uint8_t> key,
											  std::span<const uint8_t> message ) noexcept {
	std::array<uint8_t, kSha256BlockBytes> kBlock{};
	if ( key.size() > kSha256BlockBytes ) {
		const Sha256Digest kh = sha256( key );
		std::memcpy( kBlock.data(), kh.bytes.data(), kSha256DigestBytes );
	} else if ( !key.empty() ) {
		std::memcpy( kBlock.data(), key.data(), key.size() );
	}

	std::array<uint8_t, kSha256BlockBytes> iPad{};
	std::array<uint8_t, kSha256BlockBytes> oPad{};
	for ( size_t i = 0; i < kSha256BlockBytes; ++i ) {
		iPad[i] = static_cast<uint8_t>( kBlock[i] ^ 0x36u );
		oPad[i] = static_cast<uint8_t>( kBlock[i] ^ 0x5cu );
	}

	Sha256Hasher inner;
	inner.update( iPad );
	inner.update( message );
	const Sha256Digest innerHash = inner.finalize();

	Sha256Hasher outer;
	outer.update( oPad );
	outer.update( innerHash.bytes );
	return outer.finalize();
}

} // namespace crypto_rs

} // namespace engine::network::frontier

#endif // ORRA_ENGINE_NETWORK_FRONTIER_ROLLBACK_NETCODE_CLOUD_AND_PORTAL_STREAMING_H
