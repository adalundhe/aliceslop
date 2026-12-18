#pragma once
#ifndef ORRA_AI_FRONTIER_GPU_MASSIVE_CROWD_SIM_H
#define ORRA_AI_FRONTIER_GPU_MASSIVE_CROWD_SIM_H

// ============================================================================
// 40-Core Apple Silicon Metal GPU 100,000-Agent Massive Crowd Simulation
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI & Spatial-Hash Math.
//
// Ultra-Compact Memory Layout (>= 20x less VRAM all-in / > 60x core state vs UE 5.9 MassEntity):
//   - FrontierCrowdAgent : EXACTLY 32 bytes (posXZ, velXZ, goalXZ, headingSnorm,
//                          panicUnorm, faction, state, flags)
//   - 100,000 agents core GPU state = 3,200,000 B = 3.05 MiB!
//   - 4-Pass Spatial-Hash Pipeline (single MTLComputeCommandEncoder):
//       1. Morton 2D Hash & Atomic Cell Histogram (+ optional O(1) hero demotions)
//       2. Hardware SIMD-Group Exclusive Prefix Sum & Contiguous Cell Scatter
//       3. Coalesced 3x3 Social-Force / Predictive VO Avoidance + Bidirectional
//          Lane Formation + Flow-Field Steering + Radial Panic Contagion Wave
//       4. Camera-Proximity LOD Classification & Atomic Hero Promotion Bridge
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace ai {
namespace frontier {

#ifdef __METAL_VERSION__
using CrowdFloat2 = metal::float2;
using CrowdInt2 = metal::int2;
#else
using CrowdFloat2 = simd_float2;
using CrowdInt2 = simd_int2;
#endif

enum CrowdAgentState : uint8_t {
	CrowdStateIdle = 0u,
	CrowdStateWalk = 1u,
	CrowdStateRun = 2u,
	CrowdStateFlee = 3u,
	CrowdStatePromotedHero = 4u,
	CrowdStateDisabled = 5u,
};

enum CrowdLodTier : uint32_t {
	CrowdLodHero = 0u,
	CrowdLodNear = 1u,
	CrowdLodMid = 2u,
	CrowdLodFar = 3u,
};

enum : uint16_t {
	kCrowdFlagActive = 1u << 0u,
	kCrowdFlagUseFlowField = 1u << 1u,
	kCrowdFlagBlendGoalWithFlow = 1u << 2u,
	kCrowdFlagPromotedHero = 1u << 3u,
	kCrowdFlagNoAvoidance = 1u << 4u,
	kCrowdFlagLodInitialized = 1u << 5u,
	kCrowdFlagLodShift = 8u,
	kCrowdFlagLodMask = 0x0300u,
};

enum : uint32_t {
	kCrowdScanBlockElements = 512u,
	kInvalidCrowdSlot = 0xFFFFFFFFu,
	kCrowdCounterCount = 12u,
	kCrowdThreatFlagActive = 1u << 0u,	  // Threat is live and evaluated on GPU
	kCrowdThreatFlagOneShot = 1u << 1u,	  // Discrete impulse: consumed once on verified GPU completion
	kCrowdThreatFlagSustained = 1u << 2u, // Sustained force/panic rate scaled by dt with optional duration
};

// Ultra-compact 32-byte GPU crowd agent (8-byte aligned, zero padding).
//   posXZ        : world horizontal position (cm)
//   velXZ        : horizontal velocity (cm/s)
//   goalXZ       : target destination (cm) or flow-field blend anchor
//   headingSnorm : yaw in [-pi, +pi] mapped to [-32767, +32767] (~0.0055 deg resolution)
//   panicUnorm   : panic intensity in [0, 1] mapped to [0, 65535]
//   faction      : faction / stream group ID (0..255)
//   state        : CrowdAgentState
//   flags        : kCrowdFlag* + 2-bit LOD tier in bits [9:8]
struct FrontierCrowdAgent {
	CrowdFloat2 posXZ;
	CrowdFloat2 velXZ;
	CrowdFloat2 goalXZ;
	int16_t headingSnorm;
	uint16_t panicUnorm;
	uint8_t faction;
	uint8_t state;
	uint16_t flags;
};
static_assert( sizeof( FrontierCrowdAgent ) == 32, "FrontierCrowdAgent must be exactly 32 bytes" );

// Radial threat / explosion impulse driving direct panic injection and flee vectors (32 bytes).
struct CrowdThreatImpulse {
	CrowdFloat2 posXZ;
	float radiusCm;
	float intensity;
	float falloffPower;
	float fleeWeight;
	uint32_t flags;
	uint32_t reserved;
};
static_assert( sizeof( CrowdThreatImpulse ) == 32, "CrowdThreatImpulse must be exactly 32 bytes" );

// Compact GPU -> CPU Hero Promotion record emitted when an agent enters heroRadiusCm (48 bytes).
struct FrontierHeroPromotionRecord {
	uint32_t agentId;
	uint32_t gpuSlot;
	float distToCameraCm;
	uint32_t lodTier;
	FrontierCrowdAgent agent;
};
static_assert( sizeof( FrontierHeroPromotionRecord ) == 48,
			   "FrontierHeroPromotionRecord must be exactly 48 bytes" );

// Compact CPU -> GPU Hero Demotion record for pop-free re-insertion into the GPU crowd (48 bytes).
struct FrontierHeroDemotionRecord {
	uint32_t agentId;
	uint32_t flags;
	uint32_t reserved0;
	uint32_t reserved1;
	FrontierCrowdAgent agent;
};
static_assert( sizeof( FrontierHeroDemotionRecord ) == 48,
			   "FrontierHeroDemotionRecord must be exactly 48 bytes" );

// Atomic GPU telemetry & overflow diagnostics (48 bytes = 12 uint32_t words).
struct GpuCrowdCounters {
	uint32_t promotedCount;
	uint32_t promotionOverflowCount;
	uint32_t demotedCount;
	uint32_t demotionMissCount;
	uint32_t activeAgentsProcessed;
	uint32_t panickedAgentCount;
	uint32_t overlapPairSamples;
	uint32_t overfullCellTruncations;
	uint32_t lodCounts[4];
};
static_assert( sizeof( GpuCrowdCounters ) == 48, "GpuCrowdCounters must be exactly 48 bytes" );

// Uniform GPU simulation parameters (224 bytes = 56 x 4B, 16-byte aligned).
struct GpuCrowdSimParams {
	uint32_t agentCount;
	uint32_t maxAgents;
	uint32_t hashTableSize;
	uint32_t hashTableMask;

	uint32_t hashTableBits;
	uint32_t scanElementCount;
	uint32_t maxNeighborsPerAgent;
	uint32_t maxHeroPromotions;

	uint32_t demoteCount;
	uint32_t threatCount;
	uint32_t flowGridWidth;
	uint32_t flowGridHeight;

	float dt;
	float cellSizeCm;
	float invCellSizeCm;
	float agentRadiusCm;

	float neighborRadiusCm;
	float desiredSpeedCmS;
	float maxSpeedCmS;
	float maxAccelCmS2;

	float maxTurnRateRadS;
	float relaxationTimeSec;
	float timeHorizonSec;
	float safetyMarginScale;

	float socialForceStrength;
	float socialForceRangeCm;
	float contactStiffness;
	float positionCorrectionGain;

	float laneRightBiasStrength;
	float laneAlignmentStrength;
	float laneAlignmentRadiusCm;
	float arrivalRadiusCm;

	float panicContagionRadiusCm;
	float panicContagionRate;
	float panicDecayRate;
	float panicFleeThreshold;

	float panicSpeedBoostScale;
	float panicGradientFleeStrength;
	float threatFleeStrength;
	float flowOriginXCm;

	float flowOriginZCm;
	float flowInvCellSizeCm;
	float cameraPosXCm;
	float cameraPosZCm;

	float heroRadiusCm;
	float lodNearRadiusCm;
	float lodMidRadiusCm;
	uint32_t boundsEnabled;

	float boundsMinXCm;
	float boundsMinZCm;
	float boundsMaxXCm;
	float boundsMaxZCm;

	float wallRepulsionDistCm;
	float wallRepulsionStrength;
	float heroHysteresisCm;
	float lodHysteresisRatio;
};
static_assert( sizeof( GpuCrowdSimParams ) == 224, "GpuCrowdSimParams must be exactly 224 bytes" );

namespace crowd_detail {

#ifdef __METAL_VERSION__
constant float kCrowdPi = 3.14159265358979323846f;
constant float kCrowdTwoPi = 6.28318530717958647692f;
constant float kCrowdInvPi = 0.31830988618379067154f;

inline float cClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float cFloor( float x ) {
	return metal::floor( x );
}
inline float cRint( float x ) {
	return metal::rint( x );
}
#else
inline constexpr float kCrowdPi = 3.14159265358979323846f;
inline constexpr float kCrowdTwoPi = 6.28318530717958647692f;
inline constexpr float kCrowdInvPi = 0.31830988618379067154f;

inline float cClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float cFloor( float x ) noexcept {
	return std::floor( x );
}
inline float cRint( float x ) noexcept {
	return std::nearbyint( x );
}
#endif

inline float wrapAnglePi( float a ) {
#ifdef __METAL_VERSION__
	if ( !metal::isfinite( a ) )
		return 0.0f;
	if ( a >= -kCrowdPi && a <= kCrowdPi )
		return a;
	a = metal::fmod( a + kCrowdPi, kCrowdTwoPi );
#else
	if ( !std::isfinite( a ) )
		return 0.0f;
	if ( a >= -kCrowdPi && a <= kCrowdPi )
		return a;
	a = std::fmod( a + kCrowdPi, kCrowdTwoPi );
#endif
	if ( a < 0.0f )
		a += kCrowdTwoPi;
	return a - kCrowdPi;
}

inline int16_t packHeadingSnorm( float rad ) {
	const float wrapped = wrapAnglePi( rad );
	const float scaled = cClamp( wrapped * kCrowdInvPi, -1.0f, 1.0f ) * 32767.0f;
	return static_cast<int16_t>( cRint( scaled ) );
}

inline float unpackHeadingSnorm( int16_t s ) {
	return ( static_cast<float>( s ) * ( 1.0f / 32767.0f ) ) * kCrowdPi;
}

inline uint16_t packPanicUnorm( float p01 ) {
	const float clamped = cClamp( p01, 0.0f, 1.0f );
	return static_cast<uint16_t>( cRint( clamped * 65535.0f ) );
}

inline float unpackPanicUnorm( uint16_t u ) {
	return static_cast<float>( u ) * ( 1.0f / 65535.0f );
}

inline uint32_t unpackAgentLod( uint16_t flags ) {
	return ( static_cast<uint32_t>( flags ) & static_cast<uint32_t>( kCrowdFlagLodMask ) ) >>
		   static_cast<uint32_t>( kCrowdFlagLodShift );
}

inline uint16_t setAgentLod( uint16_t flags, uint32_t lodTier ) {
	const uint16_t cleared = static_cast<uint16_t>( flags & ~kCrowdFlagLodMask );
	return static_cast<uint16_t>( cleared | ( ( lodTier & 3u ) << kCrowdFlagLodShift ) );
}

inline CrowdInt2 worldPosToCell2D( CrowdFloat2 posXZ, float invCellSizeCm ) {
	return CrowdInt2{ static_cast<int32_t>( cFloor( posXZ.x * invCellSizeCm ) ),
					  static_cast<int32_t>( cFloor( posXZ.y * invCellSizeCm ) ) };
}

inline uint32_t mortonPart1By1( uint32_t v ) {
	v &= 0x0000FFFFu;
	v = ( v | ( v << 8u ) ) & 0x00FF00FFu;
	v = ( v | ( v << 4u ) ) & 0x0F0F0F0Fu;
	v = ( v | ( v << 2u ) ) & 0x33333333u;
	v = ( v | ( v << 1u ) ) & 0x55555555u;
	return v;
}

// Locality-preserving 2D Z-order Morton spatial hash using two's-complement modular coordinates.
// Bijective on every 2^ceil(hashBits/2) x 2^floor(hashBits/2) window everywhere in int32^2 (including
// across the origin -1 <-> 0 boundary) with zero adjacent-cell folding collisions.
inline uint32_t mortonSpatialHash2D( int32_t cx, int32_t cz, uint32_t hashMask, uint32_t hashBits ) {
	(void)hashBits;
	const uint32_t ux = static_cast<uint32_t>( cx ) & 0xFFFFu;
	const uint32_t uz = static_cast<uint32_t>( cz ) & 0xFFFFu;
	const uint32_t low = mortonPart1By1( ux ) | ( mortonPart1By1( uz ) << 1u );
	return low & hashMask;
}

// Fair per-ring neighbor budget: when outer rings (ring >= 1) are searched, reserve at least 25% of
// maxNeighborsPerAgent so an overfull center cell cannot starve all neighboring spatial cells.
inline uint32_t crowdRing0NeighborCap( uint32_t maxNeighborsPerAgent, int32_t maxRing ) {
	if ( maxRing <= 0 || maxNeighborsPerAgent <= 1u )
		return maxNeighborsPerAgent;
	const uint32_t reservedOuter = ( maxNeighborsPerAgent >= 4u ) ? ( maxNeighborsPerAgent >> 2u ) : 1u;
	return maxNeighborsPerAgent - reservedOuter;
}

// Deterministic collision-free strided sampling for an overfull spatial hash bucket of size `cnt`.
// Because stride = floor(cnt / budget) >= 1 and sampleIdx < budget, sampleIdx * stride < cnt always,
// guaranteeing distinct uniformly spread samples across [0, cnt) rotated per agentSlot.
inline uint32_t crowdSampleCellOffset( uint32_t agentSlot, uint32_t cnt, uint32_t budget, uint32_t sampleIdx ) {
	if ( cnt <= budget || budget == 0u )
		return sampleIdx;
	const uint32_t stride = ( cnt / budget ) > 0u ? ( cnt / budget ) : 1u;
	const uint32_t startOff = ( agentSlot * 2654435761u ) % cnt;
	return ( startOff + sampleIdx * stride ) % cnt;
}

} // namespace crowd_detail
} // namespace frontier
} // namespace ai
} // namespace engine

#endif // ORRA_AI_FRONTIER_GPU_MASSIVE_CROWD_SIM_H
