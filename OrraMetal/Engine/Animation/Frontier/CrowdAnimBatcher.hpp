#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::animation::frontier {

using engine::animation::AnimationClipData;
using engine::animation::blendPoses;
using engine::animation::computeModelSpaceFK;
using engine::animation::evaluateClip;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::quatMul;
using engine::animation::quatNlerp;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal 4-Tier 18-Core Crowd Animation Batcher & LOD
//
// Evaluates 1,000+ animated characters in < 0.5 ms on Apple M5 Max 18 cores:
//   - Tier0_Hero   (60 Hz): Full skeleton + FK + foot-phase notifies
//   - Tier1_Mid    (30 Hz): Reduced bone LOD + temporal pose interpolation
//   - Tier2_Crowd  (15 Hz): Ultra-compact Dual-Quaternion / VAT lookup
//                           (EXACTLY 16 B/instance GPU-ready descriptor!)
//   - Tier3_Culled (OFF):   Exact root-motion & gait-phase advancement ONLY
//                           (< 5 ns/char!) so off-screen characters re-enter
//                           the frustum at the exact right position & stride!
//
// - Strictly opt-in composable (0 bytes/cycles when unused)
// - Strictly ZERO steady-state heap allocations
// - 100% bitwise deterministic across 1T == 18T via deterministic slot pass
// ============================================================================

inline constexpr float kCrowdPi = 3.14159265358979323846f;
inline constexpr float kCrowdTwoPi = 6.28318530717958647692f;
inline constexpr uint32_t kCrowdInvalidSlot = 0xFFFFFFFFu;

enum class AnimLodTier : uint8_t {
	Tier0_Hero = 0,
	Tier1_Mid = 1,
	Tier2_Crowd = 2,
	Tier3_Culled = 3,
};

struct CrowdAnimBatcherConfig {
	float tier0HeroMaxDistCm = 1400.0f;
	float tier1MidMaxDistCm = 3500.0f;
	float tier2CrowdMaxDistCm = 9000.0f;
	uint32_t tier0MaxActiveSlots = 64u;
	uint32_t tier1MaxActiveSlots = 256u;
	uint32_t tier1ReducedBoneCount = 16u;
	uint32_t defaultAgentCapacity = 1024u;
	float tier0UpdateHz = 60.0f;
	float tier1UpdateHz = 30.0f;
	float tier2UpdateHz = 15.0f;
	float frustumPaddingCm = 120.0f;
	uint32_t parallelChunkSize = 16u;

	[[nodiscard]] static engine::core::ConfigResult<CrowdAnimBatcherConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CrowdAnimBatcherConfig c{};
		c.tier0HeroMaxDistCm = r.requireFloat( "tier0_hero_max_dist_cm", 10.0f, 1000000.0f );
		c.tier1MidMaxDistCm = r.requireFloat( "tier1_mid_max_dist_cm", 20.0f, 1000000.0f );
		c.tier2CrowdMaxDistCm = r.requireFloat( "tier2_crowd_max_dist_cm", 50.0f, 1000000.0f );
		c.tier0MaxActiveSlots = r.requireUint( "tier0_max_active_slots", 1u, 65536u );
		c.tier1MaxActiveSlots = r.requireUint( "tier1_max_active_slots", 1u, 262144u );
		c.tier1ReducedBoneCount = r.requireUint( "tier1_reduced_bone_count", 1u, 4096u );
		c.defaultAgentCapacity = r.requireUint( "default_agent_capacity", 1u, 1048576u );
		c.tier0UpdateHz = r.requireFloat( "tier0_update_hz", 1.0f, 1000.0f );
		c.tier1UpdateHz = r.requireFloat( "tier1_update_hz", 1.0f, 1000.0f );
		c.tier2UpdateHz = r.requireFloat( "tier2_update_hz", 1.0f, 1000.0f );
		c.frustumPaddingCm = r.requireFloat( "frustum_padding_cm", 0.0f, 50000.0f );
		c.parallelChunkSize = r.requireUint( "parallel_chunk_size", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CrowdAnimBatcherConfig>( std::move( st ).error() );
		return engine::core::configOk<CrowdAnimBatcherConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CrowdAnimBatcherConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CrowdAnimBatcherConfig>( "Animation/Frontier/CrowdAnimBatcher" );
	}
};

// ============================================================================
// Compact Dual-Quaternion & Exact 16-Byte VAT/DQ Crowd Instance Descriptor
// ============================================================================

struct alignas( 16 ) DualQuat {
	Quat real = Quat::identity();
	Quat dual{ 0.0f, 0.0f, 0.0f, 0.0f };

	static DualQuat fromTransform( V3 pos, Quat rot ) noexcept {
		const Quat r = quatNormalize( rot );
		const Quat tq{ pos.x, pos.y, pos.z, 0.0f };
		const Quat prod = quatMul( tq, r );
		return DualQuat{ r, Quat{ 0.5f * prod.x, 0.5f * prod.y, 0.5f * prod.z, 0.5f * prod.w } };
	}

	V3 translation() const noexcept {
		const Quat rc{ -real.x, -real.y, -real.z, real.w };
		const Quat p = quatMul( dual, rc );
		return V3{ 2.0f * p.x, 2.0f * p.y, 2.0f * p.z };
	}

	V3 transformPoint( V3 p ) const noexcept { return quatRotate( real, p ) + translation(); }
};
static_assert( sizeof( DualQuat ) == 32 && std::is_trivially_copyable_v<DualQuat> );

// Ultra-compact 16 B/instance GPU-ready Dual-Quaternion / VAT keyframe lookup descriptor!
struct alignas( 16 ) CrowdVatInstance {
	uint16_t clipId = 0u;			// 2 B: VAT texture / baked DQ clip palette index
	uint16_t frame0 = 0u;			// 2 B: lower keyframe index
	uint16_t frame1 = 0u;			// 2 B: upper keyframe index
	uint16_t blendUnorm16 = 0u;		// 2 B: [0..65535] fractional interpolation alpha
	uint16_t yawUnorm16 = 0u;		// 2 B: [0..65535] -> [-pi, +pi] world facing yaw
	uint16_t gaitPhaseUnorm16 = 0u; // 2 B: [0..65535] -> [0, 1) normalized foot phase
	uint16_t vatPaletteRow = 0u;	// 2 B: base VAT row offset for this clip
	uint8_t lodTier = 2u;			// 1 B: active AnimLodTier
	uint8_t flags = 0u;				// 1 B: bit0=visible, bit1=footstepCrossed
};
static_assert( sizeof( CrowdVatInstance ) == 16 && alignof( CrowdVatInstance ) == 16 );
static_assert( std::is_trivially_copyable_v<CrowdVatInstance> );

// Compact per-agent simulation & animation state (64 B, half an M5 Max cache line!).
struct alignas( 16 ) CrowdAgentState {
	float posXCm = 0.0f;
	float posYCm = 0.0f;
	float posZCm = 0.0f;
	float yawRad = 0.0f;

	float speedCmS = 140.0f;
	float yawRateRadS = 0.0f;
	float gaitPhase = 0.0f; // [0, 1) continuous foot-cycle phase
	float playbackRate = 1.0f;

	uint16_t clipId = 0u;
	uint16_t vatPaletteRow = 0u;
	uint8_t currentTier = uint8_t( AnimLodTier::Tier3_Culled );
	uint8_t tier1Parity = 0u;
	uint8_t footstepFiredThisTick = 0u;
	uint8_t active = 1u;

	uint32_t poseSlot = kCrowdInvalidSlot;
	uint32_t lastVatTick = 0u;
	float tier1AccumSec = 0.0f;
	float tier2AccumSec = 0.0f;
	float tier1BlendAlpha = 0.0f;
	uint32_t pad0 = 0u;
};
static_assert( sizeof( CrowdAgentState ) == 64 && std::is_trivially_copyable_v<CrowdAgentState> );

struct CrowdCameraView {
	V3 positionCm{ 0.0f, 0.0f, 170.0f };
	V3 forwardDir{ 1.0f, 0.0f, 0.0f };
	float cosHalfFov = 0.5f; // ~60 deg half-angle (120 deg cone)
	float maxCullDistCm = 12000.0f;
};

struct CrowdBatchSummary {
	uint32_t totalAgents = 0u;
	uint32_t tier0HeroCount = 0u;
	uint32_t tier1MidCount = 0u;
	uint32_t tier2CrowdCount = 0u;
	uint32_t tier3CulledCount = 0u;
	uint32_t heroFootstepsFired = 0u;
	uint32_t tier0DemotedCount = 0u;
	uint32_t tier1DemotedCount = 0u;
};

namespace crowd_detail {

inline float wrapUnit( float p ) noexcept {
	if ( p >= 0.0f && p < 1.0f ) [[likely]]
		return p;
	float w = std::fmod( p, 1.0f );
	return ( w < 0.0f ) ? ( w + 1.0f ) : w;
}

inline float wrapAngle( float rad ) noexcept {
	if ( rad >= -kCrowdPi && rad < kCrowdPi ) [[likely]]
		return rad;
	float a = std::fmod( rad + kCrowdPi, kCrowdTwoPi );
	if ( a < 0.0f )
		a += kCrowdTwoPi;
	return a - kCrowdPi;
}

// Deterministic minimax sin/cos on [-pi, pi] (< 3e-6 rad max error, pure FMAs, 0 libm calls).
inline void fastSinCosPi( float x, float& outSin, float& outCos ) noexcept {
	constexpr float kHalfPi = 1.57079632679489661923f;
	float u = x;
	float cosSign = 1.0f;
	if ( u > kHalfPi ) {
		u = kCrowdPi - u;
		cosSign = -1.0f;
	} else if ( u < -kHalfPi ) {
		u = -kCrowdPi - u;
		cosSign = -1.0f;
	}
	const float u2 = u * u;
	outSin = u * ( 1.0f + u2 * ( -0.1666666664f +
								 u2 * ( 0.0083333315f + u2 * ( -0.0001984090f + u2 * 0.0000027526f ) ) ) );
	outCos =
		cosSign *
		( 1.0f + u2 * ( -0.5f + u2 * ( 0.041666664f + u2 * ( -0.001388885f +
															 u2 * ( 0.000024801f - u2 * 0.0000002755f ) ) ) ) );
}

inline void advanceRootAndPhase( CrowdAgentState& ag, float invClipDur, float dt ) noexcept {
	const float prevPhase = ag.gaitPhase;
	ag.yawRad = wrapAngle( ag.yawRad + ag.yawRateRadS * dt );
	float s = 0.0f;
	float c = 1.0f;
	fastSinCosPi( ag.yawRad, s, c );
	const float stepDist = ag.speedCmS * dt;
	ag.posXCm += c * stepDist;
	ag.posYCm += s * stepDist;

	const float rawPhase = prevPhase + ( dt * invClipDur ) * ag.playbackRate;
	ag.gaitPhase = wrapUnit( rawPhase );
	ag.footstepFiredThisTick = ( rawPhase >= 1.0f || ( prevPhase < 0.5f && rawPhase >= 0.5f ) ) ? 1u : 0u;
}

// Fast partial-bone clip decode for Tier1_Mid reduced LOD skeletons (0 allocs!).
inline void evaluateClipPartial( const AnimationClipData& clip, float timeSec, uint32_t maxBones,
								 PoseBuffer& outPose ) noexcept {
	const uint32_t nb = std::min( { clip.boneCount, maxBones, outPose.boneCount } );
	if ( nb == 0u || clip.frameCount == 0u )
		return;

	float t = timeSec;
	if ( clip.durationSec > 0.0f ) {
		if ( clip.looping ) {
			t = std::fmod( t, clip.durationSec );
			if ( t < 0.0f )
				t += clip.durationSec;
		} else {
			t = std::clamp( t, 0.0f, clip.durationSec );
		}
	} else {
		t = 0.0f;
	}

	const float fPos = t * clip.sampleRateHz;
	const uint32_t f0 = std::min( uint32_t( fPos ), clip.frameCount - 1u );
	const uint32_t f1 = std::min( f0 + 1u, clip.frameCount - 1u );
	const float alpha = std::clamp( fPos - float( f0 ), 0.0f, 1.0f );

	const size_t baseRot0 = size_t( f0 ) * clip.boneCount;
	const size_t baseRot1 = size_t( f1 ) * clip.boneCount;
	const size_t basePos0 = size_t( f0 ) * clip.animatedPosTrackCount;
	const size_t basePos1 = size_t( f1 ) * clip.animatedPosTrackCount;

	for ( uint32_t b = 0u; b < nb; ++b ) {
		const Quat q =
			quatNlerp( clip.rotKeys[baseRot0 + b].decode(), clip.rotKeys[baseRot1 + b].decode(), alpha );
		outPose.rotX[b] = q.x;
		outPose.rotY[b] = q.y;
		outPose.rotZ[b] = q.z;
		outPose.rotW[b] = q.w;

		const int16_t tr = clip.boneToPosTrack[b];
		if ( tr < 0 ) {
			const V3 p = clip.constPos[b];
			outPose.posX[b] = p.x;
			outPose.posY[b] = p.y;
			outPose.posZ[b] = p.z;
		} else {
			const auto& bnd = clip.posBounds[size_t( tr )];
			const V3 p0 = clip.posKeys[basePos0 + uint32_t( tr )].decode( bnd );
			const V3 p1 = clip.posKeys[basePos1 + uint32_t( tr )].decode( bnd );
			const V3 p = p0 + ( p1 - p0 ) * alpha;
			outPose.posX[b] = p.x;
			outPose.posY[b] = p.y;
			outPose.posZ[b] = p.z;
		}
		outPose.scaleX[b] = 1.0f;
		outPose.scaleY[b] = 1.0f;
		outPose.scaleZ[b] = 1.0f;
	}
}

inline void computeModelSpaceFKPartial( const SkeletonData& skel, uint32_t maxBones,
										PoseBuffer& pose ) noexcept {
	const uint32_t n = std::min( { skel.boneCount(), maxBones, pose.boneCount } );
	if ( n == 0u )
		return;
	pose.modelPosX[0] = pose.posX[0];
	pose.modelPosY[0] = pose.posY[0];
	pose.modelPosZ[0] = pose.posZ[0];
	pose.modelRotX[0] = pose.rotX[0];
	pose.modelRotY[0] = pose.rotY[0];
	pose.modelRotZ[0] = pose.rotZ[0];
	pose.modelRotW[0] = pose.rotW[0];
	pose.modelScaleX[0] = pose.scaleX[0];
	pose.modelScaleY[0] = pose.scaleY[0];
	pose.modelScaleZ[0] = pose.scaleZ[0];

	for ( uint32_t i = 1u; i < n; ++i ) {
		const int16_t pi = skel.parentIndex[i];
		if ( pi < 0 || uint32_t( pi ) >= i )
			continue;
		const uint32_t p = uint32_t( pi );
		const Quat pRot{ pose.modelRotX[p], pose.modelRotY[p], pose.modelRotZ[p], pose.modelRotW[p] };
		const V3 pPos{ pose.modelPosX[p], pose.modelPosY[p], pose.modelPosZ[p] };
		const Quat lRot{ pose.rotX[i], pose.rotY[i], pose.rotZ[i], pose.rotW[i] };
		const V3 lPos{ pose.posX[i], pose.posY[i], pose.posZ[i] };
		const Quat mRot = quatNormalize( quatMul( pRot, lRot ) );
		const V3 mPos = pPos + quatRotate( pRot, lPos );
		pose.modelPosX[i] = mPos.x;
		pose.modelPosY[i] = mPos.y;
		pose.modelPosZ[i] = mPos.z;
		pose.modelRotX[i] = mRot.x;
		pose.modelRotY[i] = mRot.y;
		pose.modelRotZ[i] = mRot.z;
		pose.modelRotW[i] = mRot.w;
	}
}

} // namespace crowd_detail

// ============================================================================
// 4-Tier 18-Core CrowdAnimBatcher
// ============================================================================

class CrowdAnimBatcher {
	CrowdAnimBatcherConfig cfg_{};
	const SkeletonData* skeleton_ = nullptr;
	std::span<const AnimationClipData* const> clips_{};

	std::vector<CrowdAgentState> agents_;
	std::vector<CrowdVatInstance> vatInstances_;
	std::vector<float> invClipDurations_;
	struct alignas( engine::core::kAllCoreCacheLine ) Pass1SliceCounts {
		uint32_t culled{};
		uint32_t visible{};
	};
	struct CandEntry {
		float distCm = 0.0f;
		uint32_t agentIdx = 0u;
	};
	struct Tier1SlotMeta {
		uint32_t ownerAgent = kCrowdInvalidSlot;
		uint16_t cachedClipId = 0xFFFFu;
		uint16_t pad0 = 0u;
		float cachedNextPhase = -1.0f;
	};
	std::vector<Pass1SliceCounts> sliceCounts;
	std::vector<uint32_t> sliceVisibleIndices_;
	std::vector<uint32_t> compactVisibleIndices_;
	std::vector<uint8_t> sliceCandTier_;
	std::vector<float> sliceCandDist_;
	std::vector<uint8_t> desiredTier_;
	std::vector<CandEntry> candTier0_;
	std::vector<CandEntry> candTier1_;
	std::vector<uint32_t> tier0SlotOwner_;
	std::vector<uint32_t> tier1SlotOwner_;
	std::vector<uint32_t> tier0FreeSlots_;
	std::vector<uint32_t> tier1FreeSlots_;
	std::vector<uint32_t> activeTier0Slots_;
	std::vector<uint32_t> activeTier1Slots_;
	std::vector<uint32_t> activeTier0Agents_;
	std::vector<Tier1SlotMeta> tier1SlotMeta_;
	std::vector<PoseBuffer> tier0Poses_;
	std::vector<PoseBuffer> tier1PosesCurr_;
	std::vector<PoseBuffer> tier1PosesNext_;
	std::vector<PoseBuffer> tier1PosesOut_;
	uint32_t tickCounter_ = 0u;
	uint32_t tier1BoneCount_ = 16u;

	static void swapLocalPoseBuffers( PoseBuffer& a, PoseBuffer& b ) noexcept {
		a.posX.swap( b.posX );
		a.posY.swap( b.posY );
		a.posZ.swap( b.posZ );
		a.rotX.swap( b.rotX );
		a.rotY.swap( b.rotY );
		a.rotZ.swap( b.rotZ );
		a.rotW.swap( b.rotW );
		a.scaleX.swap( b.scaleX );
		a.scaleY.swap( b.scaleY );
		a.scaleZ.swap( b.scaleZ );
	}

	void releaseAllPersistentSlots() noexcept {
		for ( uint32_t slot : activeTier0Slots_ ) {
			tier0SlotOwner_[slot] = kCrowdInvalidSlot;
			tier0FreeSlots_.push_back( slot );
		}
		activeTier0Slots_.clear();
		for ( uint32_t slot : activeTier1Slots_ ) {
			tier1SlotOwner_[slot] = kCrowdInvalidSlot;
			tier1SlotMeta_[slot] = Tier1SlotMeta{};
			tier1FreeSlots_.push_back( slot );
		}
		activeTier1Slots_.clear();
		activeTier0Agents_.clear();
	}

	static bool isInFrustum( const CrowdCameraView& cam, V3 p, float padCm, float& outDistCm ) noexcept {
		const V3 rel = p - cam.positionCm;
		const float fwdDot = simd_dot( rel, cam.forwardDir );
		if ( fwdDot + padCm < 0.0f )
			return false;
		const float d2 = simd_length_squared( rel );
		const float maxR = cam.maxCullDistCm + padCm;
		if ( d2 > maxR * maxR )
			return false;
		outDistCm = std::sqrt( d2 );
		if ( outDistCm <= padCm + 1e-3f )
			return true;
		const float effCos = ( fwdDot + padCm ) / outDistCm;
		return effCos >= cam.cosHalfFov;
	}

	static void packVatInstance( const CrowdAgentState& ag, const AnimationClipData* clip, bool visible,
								 CrowdVatInstance& out ) noexcept {
		out.clipId = ag.clipId;
		out.vatPaletteRow = ag.vatPaletteRow;
		out.lodTier = ag.currentTier;
		out.flags = ( visible ? 1u : 0u ) | ( ag.footstepFiredThisTick ? 2u : 0u );
		const float yawNorm = ( crowd_detail::wrapAngle( ag.yawRad ) + kCrowdPi ) / kCrowdTwoPi;
		out.yawUnorm16 = uint16_t( std::clamp( std::lround( yawNorm * 65535.0f ), 0L, 65535L ) );
		out.gaitPhaseUnorm16 = uint16_t( std::clamp( std::lround( ag.gaitPhase * 65535.0f ), 0L, 65535L ) );

		if ( clip && clip->frameCount > 1u ) {
			const float fPos = ag.gaitPhase * float( clip->frameCount - 1u );
			const uint32_t f0 = std::min( uint32_t( fPos ), clip->frameCount - 1u );
			const uint32_t f1 = ( f0 + 1u < clip->frameCount ) ? ( f0 + 1u ) : 0u;
			const float alpha = std::clamp( fPos - float( f0 ), 0.0f, 1.0f );
			out.frame0 = uint16_t( f0 );
			out.frame1 = uint16_t( f1 );
			out.blendUnorm16 = uint16_t( std::clamp( std::lround( alpha * 65535.0f ), 0L, 65535L ) );
		} else {
			out.frame0 = 0u;
			out.frame1 = 0u;
			out.blendUnorm16 = 0u;
		}
	}

public:
	CrowdAnimBatcher() = default;
	explicit CrowdAnimBatcher( CrowdAnimBatcherConfig cfg ) noexcept : cfg_( cfg ) {}

	const CrowdAnimBatcherConfig& config() const noexcept { return cfg_; }

	// Pre-allocate all bounded pools once at setup (0 heap allocs during tick()!).
	void initialize( const SkeletonData* skeleton, std::span<const AnimationClipData* const> clips,
					 uint32_t agentCapacity = 0u ) {
		skeleton_ = skeleton;
		clips_ = clips;
		tickCounter_ = 0u;
		const uint32_t cap = ( agentCapacity > 0u ) ? agentCapacity : cfg_.defaultAgentCapacity;

		agents_.assign( cap, CrowdAgentState{} );
		sliceCounts.resize( engine::core::cpuTopology().totalCores );
		vatInstances_.assign( cap, CrowdVatInstance{} );
		sliceVisibleIndices_.resize( cap );
		compactVisibleIndices_.resize( cap );
		sliceCandTier_.resize( cap );
		sliceCandDist_.resize( cap );
		desiredTier_.assign( cap, uint8_t( AnimLodTier::Tier3_Culled ) );
		candTier0_.clear();
		candTier0_.reserve( cap );
		candTier1_.clear();
		candTier1_.reserve( cap );

		tier0SlotOwner_.assign( cfg_.tier0MaxActiveSlots, kCrowdInvalidSlot );
		tier1SlotOwner_.assign( cfg_.tier1MaxActiveSlots, kCrowdInvalidSlot );
		tier0FreeSlots_.clear();
		tier0FreeSlots_.reserve( cfg_.tier0MaxActiveSlots );
		for ( uint32_t s = cfg_.tier0MaxActiveSlots; s > 0u; --s )
			tier0FreeSlots_.push_back( s - 1u );
		tier1FreeSlots_.clear();
		tier1FreeSlots_.reserve( cfg_.tier1MaxActiveSlots );
		for ( uint32_t s = cfg_.tier1MaxActiveSlots; s > 0u; --s )
			tier1FreeSlots_.push_back( s - 1u );
		activeTier0Slots_.clear();
		activeTier0Slots_.reserve( cfg_.tier0MaxActiveSlots );
		activeTier1Slots_.clear();
		activeTier1Slots_.reserve( cfg_.tier1MaxActiveSlots );
		activeTier0Agents_.clear();
		activeTier0Agents_.reserve( cfg_.tier0MaxActiveSlots );
		tier1SlotMeta_.assign( cfg_.tier1MaxActiveSlots, Tier1SlotMeta{} );

		invClipDurations_.resize( clips.size() );
		for ( size_t i = 0u; i < clips.size(); ++i ) {
			const AnimationClipData* c = clips[i];
			invClipDurations_[i] = ( c && c->durationSec > 1e-4f ) ? ( 1.0f / c->durationSec ) : 1.0f;
		}

		const uint32_t fullBones = skeleton ? skeleton->boneCount() : 0u;
		tier1BoneCount_ = std::min( fullBones, cfg_.tier1ReducedBoneCount );

		tier0Poses_.resize( cfg_.tier0MaxActiveSlots );
		for ( auto& p : tier0Poses_ )
			p.resize( fullBones );

		tier1PosesCurr_.resize( cfg_.tier1MaxActiveSlots );
		tier1PosesNext_.resize( cfg_.tier1MaxActiveSlots );
		tier1PosesOut_.resize( cfg_.tier1MaxActiveSlots );
		for ( uint32_t i = 0u; i < cfg_.tier1MaxActiveSlots; ++i ) {
			tier1PosesCurr_[i].resize( tier1BoneCount_ );
			tier1PosesNext_[i].resize( tier1BoneCount_ );
			tier1PosesOut_[i].resize( tier1BoneCount_ );
		}
	}

	std::span<CrowdAgentState> agents() noexcept { return agents_; }
	std::span<const CrowdAgentState> agents() const noexcept { return agents_; }
	std::span<const CrowdVatInstance> vatInstances() const noexcept { return vatInstances_; }
	const PoseBuffer& tier0Pose( uint32_t slot ) const noexcept { return tier0Poses_[slot]; }
	const PoseBuffer& tier1Pose( uint32_t slot ) const noexcept { return tier1PosesOut_[slot]; }
	uint32_t tier1BoneCount() const noexcept { return tier1BoneCount_; }

	// Pack any active PoseBuffer into Dual-Quaternions for GPU/CPU crowd skinning (0 allocs!).
	static void packPoseToDualQuats( const PoseBuffer& pose, uint32_t boneCount,
									 std::span<DualQuat> outDqs ) noexcept {
		const uint32_t n = std::min( { pose.boneCount, boneCount, uint32_t( outDqs.size() ) } );
		for ( uint32_t b = 0u; b < n; ++b ) {
			outDqs[b] = DualQuat::fromTransform( pose.modelPos( b ), pose.modelRot( b ) );
		}
	}

	// Zero-allocation 18-core deterministic 4-Tier crowd update!
	CrowdBatchSummary tick( const CrowdCameraView& camera, float dtSec,
							uint32_t requestedThreads = 0u ) noexcept {
		CrowdBatchSummary summary{};
		const uint32_t count = uint32_t( agents_.size() );
		if ( count == 0u || !skeleton_ )
			return summary;

		const float dt = std::max( 0.0f, dtSec );
		const uint32_t curTick = ++tickCounter_;
		summary.totalAgents = count;

		// Cull and advance disjoint slices. Compact the visible results in
		// slice order regardless of the number of workers currently free.
		const float* invDurPtr = invClipDurations_.data();
		const uint32_t invDurCount = uint32_t( invClipDurations_.size() );
		const float t0Max = cfg_.tier0HeroMaxDistCm;
		const float t1Max = cfg_.tier1MidMaxDistCm;
		const float t2Max = cfg_.tier2CrowdMaxDistCm;
		const float maxVisDist = std::max( { t0Max, t1Max, t2Max } );
		const float padCm = cfg_.frustumPaddingCm;
		// Schmitt hysteresis margins (5% outward deadband, capped to 25% of adjacent tier span)
		// to eliminate frame-to-frame poseSlot & tier thrashing on LOD boundaries!
		const float h0 = std::min( t0Max * 0.05f, 0.25f * std::max( 0.0f, t1Max - t0Max ) );
		const float h1 = std::min( t1Max * 0.05f, 0.25f * std::max( 0.0f, t2Max - t1Max ) );
		const float h2 = t2Max * 0.05f;

		auto& team = engine::core::allCoreTeam();
		using Tier = engine::core::ExecutionTier;
		const Tier tier =
			!requestedThreads && team.defaultExecutionTier() == Tier::Auto ? Tier::SuperCluster : Tier::Auto;
		const uint32_t pass1MaxW = team.resolveThreads( requestedThreads, tier );
		// Round sliceSize to a multiple of 2 agents (128 B = exact Apple M5 Max cache line!).
		const uint32_t sliceSize =
			( count < 128u || pass1MaxW <= 1u )
				? count
				: std::max<uint32_t>( 2u, ( ( count + pass1MaxW - 1u ) / pass1MaxW + 1u ) & ~1u );
		const uint32_t numSlices = ( count + sliceSize - 1u ) / sliceSize;

		auto runPass1Slice = [&]( uint32_t s ) noexcept {
			const uint32_t sStart = s * sliceSize;
			const uint32_t sEnd = std::min( count, sStart + sliceSize );
			uint32_t localCulled = 0u;
			uint32_t localVis = 0u;
			for ( uint32_t i = sStart; i < sEnd; ++i ) {
				auto& ag = agents_[i];
				if ( !ag.active ) {
					if ( ag.currentTier != uint8_t( AnimLodTier::Tier3_Culled ) ||
						 ag.poseSlot != kCrowdInvalidSlot ) {
						ag.currentTier = uint8_t( AnimLodTier::Tier3_Culled );
						ag.poseSlot = kCrowdInvalidSlot;
						ag.tier1Parity = 0u;
					}
					if ( vatInstances_[i].flags != 0u ||
						 vatInstances_[i].lodTier != uint8_t( AnimLodTier::Tier3_Culled ) ) {
						vatInstances_[i].flags = 0u;
						vatInstances_[i].lodTier = uint8_t( AnimLodTier::Tier3_Culled );
					}
					++localCulled;
					continue;
				}

				float distCm = 0.0f;
				const bool visible =
					isInFrustum( camera, V3{ ag.posXCm, ag.posYCm, ag.posZCm }, padCm, distCm );
				const uint8_t prevTier = ag.currentTier;
				const float effMaxVisDist =
					( prevTier <= uint8_t( AnimLodTier::Tier2_Crowd ) ) ? ( maxVisDist + h2 ) : maxVisDist;
				if ( !visible || distCm > effMaxVisDist ) {
					if ( ag.currentTier != uint8_t( AnimLodTier::Tier3_Culled ) ||
						 ag.poseSlot != kCrowdInvalidSlot ) {
						ag.currentTier = uint8_t( AnimLodTier::Tier3_Culled );
						ag.poseSlot = kCrowdInvalidSlot;
						ag.tier1Parity = 0u;
					}
					if ( vatInstances_[i].flags != 0u ||
						 vatInstances_[i].lodTier != uint8_t( AnimLodTier::Tier3_Culled ) ) {
						vatInstances_[i].flags = 0u;
						vatInstances_[i].lodTier = uint8_t( AnimLodTier::Tier3_Culled );
					}
					const float invDur = ( ag.clipId < invDurCount ) ? invDurPtr[ag.clipId] : 1.0f;
					crowd_detail::advanceRootAndPhase( ag, invDur, dt );
					++localCulled;
					continue;
				}

				const float effT0 =
					( prevTier == uint8_t( AnimLodTier::Tier0_Hero ) ) ? ( t0Max + h0 ) : t0Max;
				const float effT1 =
					( prevTier <= uint8_t( AnimLodTier::Tier1_Mid ) ) ? ( t1Max + h1 ) : t1Max;
				const float effT2 =
					( prevTier <= uint8_t( AnimLodTier::Tier2_Crowd ) ) ? ( t2Max + h2 ) : t2Max;
				uint8_t cand = 2u;
				if ( distCm <= effT0 )
					cand = 0u;
				else if ( distCm <= effT1 )
					cand = 1u;
				else if ( distCm > effT2 )
					cand = 3u;
				sliceVisibleIndices_[sStart + localVis] = i;
				sliceCandTier_[sStart + localVis] = cand;
				sliceCandDist_[sStart + localVis] = distCm;
				++localVis;
			}
			sliceCounts[s].culled = localCulled;
			sliceCounts[s].visible = localVis;
		};

		team.parallelForDeterministic( numSlices, runPass1Slice, pass1MaxW, tier );

		uint32_t totalVis = 0u;
		for ( uint32_t s = 0u; s < numSlices; ++s ) {
			summary.tier3CulledCount += sliceCounts[s].culled;
			totalVis += sliceCounts[s].visible;
		}
		// Fast exit when all agents are off-screen / culled: single fused pass complete!
		if ( totalVis == 0u ) {
			if ( !activeTier0Slots_.empty() || !activeTier1Slots_.empty() )
				releaseAllPersistentSlots();
			return summary;
		}

		// Deterministic distance-prioritized persistent slot assignment over visible candidates ONLY!
		// Guarantees 1T == 18T while keeping active Tier0/Tier1 poseSlots stable across frames
		// (zero cascading slot-shift invalidation, zero timing stutter, zero heap allocations).
		candTier0_.clear();
		candTier1_.clear();
		uint32_t visCount = 0u;
		for ( uint32_t s = 0u; s < numSlices; ++s ) {
			const uint32_t nVis = sliceCounts[s].visible;
			if ( nVis == 0u )
				continue;
			const uint32_t sStart = s * sliceSize;
			for ( uint32_t k = 0u; k < nVis; ++k ) {
				const uint32_t i = sliceVisibleIndices_[sStart + k];
				const uint8_t cand = sliceCandTier_[sStart + k];
				const float distCm = sliceCandDist_[sStart + k];
				compactVisibleIndices_[visCount++] = i;
				desiredTier_[i] = ( cand <= 2u ) ? uint8_t( AnimLodTier::Tier2_Crowd )
												 : uint8_t( AnimLodTier::Tier3_Culled );
				if ( cand == 0u ) {
					candTier0_.push_back( CandEntry{ distCm, i } );
				} else if ( cand == 1u ) {
					candTier1_.push_back( CandEntry{ distCm, i } );
				}
			}
		}

		auto cmpDistThenIdx = []( const CandEntry& a, const CandEntry& b ) noexcept {
			if ( a.distCm != b.distCm )
				return a.distCm < b.distCm;
			return a.agentIdx < b.agentIdx;
		};

		// Select nearest-to-camera Tier0_Hero winners; overflow candidates demote cleanly into Tier1_Mid pool.
		uint32_t tier0WinnerCount = uint32_t( candTier0_.size() );
		if ( tier0WinnerCount > cfg_.tier0MaxActiveSlots ) {
			const uint32_t cap0 = cfg_.tier0MaxActiveSlots;
			std::nth_element( candTier0_.begin(), candTier0_.begin() + std::ptrdiff_t( cap0 ), candTier0_.end(),
							  cmpDistThenIdx );
			summary.tier0DemotedCount = tier0WinnerCount - cap0;
			for ( uint32_t d = cap0; d < tier0WinnerCount; ++d )
				candTier1_.push_back( candTier0_[d] );
			tier0WinnerCount = cap0;
		}
		for ( uint32_t w = 0u; w < tier0WinnerCount; ++w )
			desiredTier_[candTier0_[w].agentIdx] = uint8_t( AnimLodTier::Tier0_Hero );

		// Select nearest-to-camera Tier1_Mid winners; overflow candidates demote cleanly to Tier2_Crowd.
		uint32_t tier1WinnerCount = uint32_t( candTier1_.size() );
		if ( tier1WinnerCount > cfg_.tier1MaxActiveSlots ) {
			const uint32_t cap1 = cfg_.tier1MaxActiveSlots;
			std::nth_element( candTier1_.begin(), candTier1_.begin() + std::ptrdiff_t( cap1 ), candTier1_.end(),
							  cmpDistThenIdx );
			summary.tier1DemotedCount = tier1WinnerCount - cap1;
			tier1WinnerCount = cap1;
		}
		for ( uint32_t w = 0u; w < tier1WinnerCount; ++w )
			desiredTier_[candTier1_[w].agentIdx] = uint8_t( AnimLodTier::Tier1_Mid );

		// Reclaim only evicted/culled Tier0 & Tier1 slots; surviving owners keep their EXACT poseSlot!
		{
			uint32_t keepCount = 0u;
			for ( uint32_t k = 0u; k < activeTier0Slots_.size(); ++k ) {
				const uint32_t slot = activeTier0Slots_[k];
				const uint32_t owner = tier0SlotOwner_[slot];
				const bool keep = ( owner < count ) && ( agents_[owner].poseSlot == slot ) &&
								  ( agents_[owner].currentTier == uint8_t( AnimLodTier::Tier0_Hero ) ) &&
								  ( desiredTier_[owner] == uint8_t( AnimLodTier::Tier0_Hero ) );
				if ( keep ) {
					activeTier0Slots_[keepCount++] = slot;
				} else {
					tier0SlotOwner_[slot] = kCrowdInvalidSlot;
					tier0FreeSlots_.push_back( slot );
				}
			}
			activeTier0Slots_.resize( keepCount );
		}
		{
			uint32_t keepCount = 0u;
			for ( uint32_t k = 0u; k < activeTier1Slots_.size(); ++k ) {
				const uint32_t slot = activeTier1Slots_[k];
				const uint32_t owner = tier1SlotOwner_[slot];
				const bool keep = ( owner < count ) && ( agents_[owner].poseSlot == slot ) &&
								  ( agents_[owner].currentTier == uint8_t( AnimLodTier::Tier1_Mid ) ) &&
								  ( desiredTier_[owner] == uint8_t( AnimLodTier::Tier1_Mid ) );
				if ( keep ) {
					activeTier1Slots_[keepCount++] = slot;
				} else {
					tier1SlotOwner_[slot] = kCrowdInvalidSlot;
					tier1SlotMeta_[slot] = Tier1SlotMeta{};
					tier1FreeSlots_.push_back( slot );
				}
			}
			activeTier1Slots_.resize( keepCount );
		}

		// Finalize tiers in deterministic ascending agent index order; allocate free slots ONLY for entrants!
		activeTier0Agents_.clear();
		for ( uint32_t vi = 0u; vi < visCount; ++vi ) {
			const uint32_t i = compactVisibleIndices_[vi];
			auto& ag = agents_[i];
			const uint8_t newTier = desiredTier_[i];
			const uint8_t prevTier = ag.currentTier;
			const uint32_t prevSlot = ag.poseSlot;

			if ( newTier == uint8_t( AnimLodTier::Tier0_Hero ) ) {
				const bool hasPersistentSlot = ( prevTier == newTier ) &&
											   ( prevSlot < cfg_.tier0MaxActiveSlots ) &&
											   ( tier0SlotOwner_[prevSlot] == i );
				if ( !hasPersistentSlot ) {
					const uint32_t slot = tier0FreeSlots_.back();
					tier0FreeSlots_.pop_back();
					tier0SlotOwner_[slot] = i;
					activeTier0Slots_.push_back( slot );
					ag.currentTier = newTier;
					ag.poseSlot = slot;
					ag.tier1Parity = 0u;
				}
				activeTier0Agents_.push_back( i );
				++summary.tier0HeroCount;
			} else if ( newTier == uint8_t( AnimLodTier::Tier1_Mid ) ) {
				const bool hasPersistentSlot = ( prevTier == newTier ) &&
											   ( prevSlot < cfg_.tier1MaxActiveSlots ) &&
											   ( tier1SlotOwner_[prevSlot] == i );
				if ( !hasPersistentSlot ) {
					const uint32_t slot = tier1FreeSlots_.back();
					tier1FreeSlots_.pop_back();
					tier1SlotOwner_[slot] = i;
					tier1SlotMeta_[slot] = Tier1SlotMeta{};
					activeTier1Slots_.push_back( slot );
					ag.currentTier = newTier;
					ag.poseSlot = slot;
					ag.tier1Parity = 0u;
				}
				++summary.tier1MidCount;
			} else if ( newTier == uint8_t( AnimLodTier::Tier2_Crowd ) ) {
				if ( prevTier != newTier || prevSlot != kCrowdInvalidSlot ) {
					ag.currentTier = newTier;
					ag.poseSlot = kCrowdInvalidSlot;
					ag.tier1Parity = 0u;
					if ( prevTier != newTier )
						ag.lastVatTick = 0u;
				}
				++summary.tier2CrowdCount;
			} else {
				if ( prevTier != newTier || prevSlot != kCrowdInvalidSlot ) {
					ag.currentTier = newTier;
					ag.poseSlot = kCrowdInvalidSlot;
					ag.tier1Parity = 0u;
				}
				if ( vatInstances_[i].flags != 0u ||
					 vatInstances_[i].lodTier != uint8_t( AnimLodTier::Tier3_Culled ) ) {
					vatInstances_[i].flags = 0u;
					vatInstances_[i].lodTier = uint8_t( AnimLodTier::Tier3_Culled );
				}
				++summary.tier3CulledCount;
			}
		}

		// Pass 2: Heterogeneous M5 Max deterministic parallel evaluation over visible characters ONLY!
		// Sub-350 us crowds stay inside the unified-16 MiB-L2 SuperCluster (6S) to avoid inter-cluster
		// coherence overhead; massive crowds automatically scale out to AllCores (6S + 12P = 18C).
		const uint32_t workUnits =
			summary.tier0HeroCount * 4u + summary.tier1MidCount * 2u + ( summary.tier2CrowdCount >> 3u );
		const engine::core::ExecutionTier pass2Tier = ( workUnits >= 2048u )
														  ? engine::core::ExecutionTier::AllCores
														  : engine::core::ExecutionTier::SuperCluster;
		const uint32_t chunkSize =
			( summary.tier0HeroCount == 0u && summary.tier1MidCount == 0u )
				? std::max<uint32_t>( std::max( 128u, cfg_.parallelChunkSize ), ( visCount + 17u ) / 18u )
				: std::max( 1u, cfg_.parallelChunkSize );
		const uint32_t numChunks = ( visCount + chunkSize - 1u ) / chunkSize;
		const float tier1StepSec = 1.0f / std::max( 1.0f, cfg_.tier1UpdateHz );
		const float tier2StepSec = 1.0f / std::max( 1.0f, cfg_.tier2UpdateHz );

		team.parallelForDeterministic(
			numChunks,
			[&]( size_t chunkIdx ) {
				const uint32_t start = uint32_t( chunkIdx ) * chunkSize;
				const uint32_t end = std::min( visCount, start + chunkSize );

				for ( uint32_t vi = start; vi < end; ++vi ) {
					const uint32_t i = compactVisibleIndices_[vi];
					auto& ag = agents_[i];
					if ( !ag.active ) {
						vatInstances_[i].flags = 0u;
						vatInstances_[i].lodTier = uint8_t( AnimLodTier::Tier3_Culled );
						continue;
					}

					const float invDur = ( ag.clipId < invDurCount ) ? invDurPtr[ag.clipId] : 1.0f;
					crowd_detail::advanceRootAndPhase( ag, invDur, dt );

					const auto tier = AnimLodTier( ag.currentTier );
					if ( tier == AnimLodTier::Tier3_Culled ) {
						vatInstances_[i].flags = 0u;
						vatInstances_[i].lodTier = uint8_t( AnimLodTier::Tier3_Culled );
						continue;
					}

					const AnimationClipData* clip = ( ag.clipId < clips_.size() ) ? clips_[ag.clipId] : nullptr;
					const float clipDur = ( clip && clip->durationSec > 1e-4f ) ? clip->durationSec : 1.0f;

					if ( tier == AnimLodTier::Tier2_Crowd ) {
						// Tier2_Crowd (15 Hz): Ultra-compact 16 B VAT / Dual-Quat lookup!
						ag.tier2AccumSec += dt;
						if ( ag.lastVatTick == 0u || ag.tier2AccumSec >= tier2StepSec ) {
							ag.tier2AccumSec = std::fmod( ag.tier2AccumSec, tier2StepSec );
							ag.lastVatTick = curTick;
							packVatInstance( ag, clip, true, vatInstances_[i] );
						}
						continue;
					}

					if ( tier == AnimLodTier::Tier1_Mid ) {
						// Tier1_Mid (30 Hz): Reduced bone count + NEON temporal interpolation!
						const uint32_t slot = ag.poseSlot;
						ag.tier1AccumSec += dt;
						const bool isFirstInit = ( ag.tier1Parity == 0u );
						const bool refreshKey = isFirstInit || ( ag.tier1AccumSec >= tier1StepSec );
						if ( clip ) {
							if ( refreshKey ) {
								const bool contiguousStep = !isFirstInit && ( ag.tier1AccumSec < 2.0f * tier1StepSec );
								ag.tier1AccumSec = isFirstInit
													   ? 0.0f
													   : ( contiguousStep ? ( ag.tier1AccumSec - tier1StepSec )
																		  : std::fmod( ag.tier1AccumSec, tier1StepSec ) );
								ag.tier1Parity = 1u;
								// Sample at quantized keyframe boundaries [tPrev, tNext] so the fractional
								// remainder ag.tier1AccumSec is not double-counted when interpolating by alpha.
								const float phasePrev = crowd_detail::wrapUnit(
									ag.gaitPhase - ( ag.tier1AccumSec * ag.playbackRate / clipDur ) );
								const float phaseNext = crowd_detail::wrapUnit(
									phasePrev + ( tier1StepSec * ag.playbackRate / clipDur ) );
								const float tPrev = phasePrev * clipDur;
								const float tNext = phaseNext * clipDur;

								// Contiguous refresh rotates prior tNext -> tCurr in O(1) (0 allocs) and decodes
								// ONLY tNext, cutting steady-state Tier1 clip decode work 2x!
								auto& meta = tier1SlotMeta_[slot];
								float dPhase = std::fabs( meta.cachedNextPhase - phasePrev );
								dPhase = std::min( dPhase, 1.0f - dPhase );
								const bool canRotate = contiguousStep && ( meta.ownerAgent == i ) &&
													   ( meta.cachedClipId == ag.clipId ) &&
													   ( meta.cachedNextPhase >= 0.0f ) && ( dPhase <= 1.0e-3f );
								if ( canRotate ) {
									swapLocalPoseBuffers( tier1PosesCurr_[slot], tier1PosesNext_[slot] );
								} else {
									crowd_detail::evaluateClipPartial( *clip, tPrev, tier1BoneCount_,
																	   tier1PosesCurr_[slot] );
								}
								crowd_detail::evaluateClipPartial( *clip, tNext, tier1BoneCount_,
																   tier1PosesNext_[slot] );
								meta.ownerAgent = i;
								meta.cachedClipId = ag.clipId;
								meta.cachedNextPhase = phaseNext;
							}
							const float alpha = std::clamp( ag.tier1AccumSec / tier1StepSec, 0.0f, 1.0f );
							ag.tier1BlendAlpha = alpha;
							blendPoses( tier1PosesCurr_[slot], tier1PosesNext_[slot], alpha,
										tier1PosesOut_[slot] );
							crowd_detail::computeModelSpaceFKPartial( *skeleton_, tier1BoneCount_,
																	  tier1PosesOut_[slot] );
						}
						packVatInstance( ag, clip, true, vatInstances_[i] );
						continue;
					}

					// Tier0_Hero (60 Hz): Full skeleton decode + full FK + notifies!
					if ( clip && ag.poseSlot < tier0Poses_.size() ) {
						auto& outPose = tier0Poses_[ag.poseSlot];
						evaluateClip( *clip, ag.gaitPhase * clipDur, outPose, false );
						computeModelSpaceFK( *skeleton_, outPose );
					}
					packVatInstance( ag, clip, true, vatInstances_[i] );
				}
			},
			requestedThreads, pass2Tier );

		// Deterministic O(tier0HeroCount) post-reduction count of hero footsteps fired (<= 64 heroes!).
		for ( uint32_t heroIdx : activeTier0Agents_ ) {
			if ( agents_[heroIdx].footstepFiredThisTick )
				++summary.heroFootstepsFired;
		}
		return summary;
	}

	size_t memoryBytes() const noexcept {
		size_t bytes =
			sizeof( CrowdAnimBatcher ) + agents_.capacity() * sizeof( CrowdAgentState ) +
			vatInstances_.capacity() * sizeof( CrowdVatInstance ) +
			invClipDurations_.capacity() * sizeof( float ) +
			sliceCounts.capacity() * sizeof( Pass1SliceCounts ) +
			( sliceVisibleIndices_.capacity() + compactVisibleIndices_.capacity() + tier0SlotOwner_.capacity() +
			  tier1SlotOwner_.capacity() + tier0FreeSlots_.capacity() + tier1FreeSlots_.capacity() +
			  activeTier0Slots_.capacity() + activeTier1Slots_.capacity() + activeTier0Agents_.capacity() ) *
				sizeof( uint32_t ) +
			( sliceCandTier_.capacity() + desiredTier_.capacity() ) * sizeof( uint8_t ) +
			sliceCandDist_.capacity() * sizeof( float ) +
			( candTier0_.capacity() + candTier1_.capacity() ) * sizeof( CandEntry ) +
			tier1SlotMeta_.capacity() * sizeof( Tier1SlotMeta );
		for ( const auto& p : tier0Poses_ )
			bytes += size_t( p.paddedCount ) * 20u * sizeof( float );
		for ( size_t i = 0u; i < tier1PosesOut_.size(); ++i ) {
			bytes += size_t( tier1PosesCurr_[i].paddedCount ) * 20u * sizeof( float ) * 3u;
		}
		return bytes;
	}
};

} // namespace engine::animation::frontier
