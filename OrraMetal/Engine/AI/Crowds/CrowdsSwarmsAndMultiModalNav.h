#pragma once
#ifndef ORRA_ENGINE_AI_CROWDS_CROWDS_SWARMS_AND_MULTI_MODAL_NAV_H_INCLUDED
#define ORRA_ENGINE_AI_CROWDS_CROWDS_SWARMS_AND_MULTI_MODAL_NAV_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for OrraMetal's 10,000+ Crowd/Swarm,
// Road/Pedestrian Traffic, Strategic Theater Director, and 3D Multi-Modal Nav.
// Pure C++20 / MSL without Objective-C or Game/ dependencies.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CROWD_CONST static constant constexpr
#define ORRA_CROWD_INIT( x )
#define ORRA_CROWD_INLINE inline
#define ORRA_CROWD_NOEXCEPT
#define ORRA_CROWD_NODISCARD
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_CROWD_CONST inline constexpr
#define ORRA_CROWD_INIT( x ) = x
#define ORRA_CROWD_INLINE inline constexpr
#define ORRA_CROWD_NOEXCEPT noexcept
#define ORRA_CROWD_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace ai {
namespace crowds {

ORRA_CROWD_CONST uint32_t kCrowdCacheLineBytes = 128u;
ORRA_CROWD_CONST uint32_t kInvalidSlot = 0xFFFFFFFFu;
ORRA_CROWD_CONST float kCrowdMathPi = 3.14159265358979323846f;
ORRA_CROWD_CONST float kCrowdMathTwoPi = 6.28318530717958647692f;
ORRA_CROWD_CONST uint32_t kMaxOutgoingLanesPerLane = 4u;
ORRA_CROWD_CONST uint32_t kMaxPhasesPerIntersection = 8u;
ORRA_CROWD_CONST uint32_t kMaxSectorNeighbors = 8u;
ORRA_CROWD_CONST uint32_t kMaxPredatorsPerStep = 64u;
ORRA_CROWD_CONST uint32_t kMaxOrcaLocalLines = 32u;
ORRA_CROWD_CONST uint32_t kMaxOctreeDepthBound = 8u;

enum class WorldLifecycleState : uint8_t {
	Uninitialized = 0u,
	Ready = 1u,
	Disabled = 2u,
};

enum class CrowdMode : uint8_t {
	Orca = 0u,
	Continuum = 1u,
	HybridOrcaContinuum = 2u,
	Boids3D = 3u,
	Count = 4u,
};

enum CrowdAgentFlags : uint32_t {
	kAgentFlagNone = 0u,
	kAgentFlagActive = 1u << 0u,
	kAgentFlagKinematic = 1u << 1u,
	kAgentFlag3D = 1u << 2u,
	kAgentFlagPredator = 1u << 3u,
	kAgentFlagPanicking = 1u << 4u,
	kAgentFlagPedestrian = 1u << 5u,
	kAgentFlagSwimmer = 1u << 6u,
	kAgentFlagAerial = 1u << 7u,
};

enum class SignalPhaseColor : uint8_t {
	Red = 0u,
	Yellow = 1u,
	Green = 2u,
	AllRedClearance = 3u,
};

enum class IntersectionControlKind : uint8_t {
	TrafficSignal = 0u,
	AllWayStop = 1u,
	YieldSign = 2u,
	Uncontrolled = 3u,
};

enum class VehicleState : uint8_t {
	Cruising = 0u,
	StoppingForSignal = 1u,
	WaitingAtStop = 2u,
	CrossingIntersection = 3u,
	YieldingCrosswalk = 4u,
	ChangingLane = 5u,
};

enum class StrategicInfluenceLayer : uint8_t {
	Threat = 0u,
	Control = 1u,
	Supply = 2u,
	Visibility = 3u,
	Count = 4u,
};

enum class StrategicOrderKind : uint8_t {
	Hold = 0u,
	Reinforce = 1u,
	Flank = 2u,
	Encircle = 3u,
	Retreat = 4u,
	ReconnectSupply = 5u,
};

enum StrategicSectorFlags : uint32_t {
	kSectorFlagNone = 0u,
	kSectorFlagSupplyDepot = 1u << 0u,
	kSectorFlagSupplied = 1u << 1u,
	kSectorFlagSupplyCut = 1u << 2u,
	kSectorFlagContested = 1u << 3u,
	kSectorFlagThreatened = 1u << 4u,
};

enum class NavModality : uint8_t {
	GroundWalk = 0u,
	LadderClimb = 1u,
	LedgeClimb = 2u,
	WallRun = 3u,
	Swim = 4u,
	Dive = 5u,
	Flight = 6u,
	PortalJump = 7u,
	VehicleEmbark = 8u,
	VehicleDisembark = 9u,
	Count = 10u,
};

enum NavCapabilityBits : uint32_t {
	kNavCapNone = 0u,
	kNavCapGroundWalk = 1u << 0u,
	kNavCapLadderClimb = 1u << 1u,
	kNavCapLedgeClimb = 1u << 2u,
	kNavCapWallRun = 1u << 3u,
	kNavCapSwim = 1u << 4u,
	kNavCapDive = 1u << 5u,
	kNavCapFlight = 1u << 6u,
	kNavCapPortalJump = 1u << 7u,
	kNavCapVehicleEmbark = 1u << 8u,
	kNavCapVehicleDisembark = 1u << 9u,
	kNavCapPedestrian = kNavCapGroundWalk,
	kNavCapParkour = kNavCapGroundWalk | kNavCapLadderClimb | kNavCapLedgeClimb | kNavCapWallRun,
	kNavCapAmphibious = kNavCapGroundWalk | kNavCapSwim | kNavCapDive,
	kNavCapAerial = kNavCapFlight,
	kNavCapVehicle = kNavCapGroundWalk | kNavCapVehicleEmbark | kNavCapVehicleDisembark,
	kNavCapAll = ( 1u << 10u ) - 1u,
};

enum class OctreeMedium : uint8_t {
	Air = 0u,
	Water = 1u,
	SolidObstacle = 2u,
};

enum OctreeMediumBits : uint32_t {
	kOctreeMediumNone = 0u,
	kOctreeMediumAir = 1u << 0u,
	kOctreeMediumWater = 1u << 1u,
	kOctreeMediumSolid = 1u << 2u,
};

enum class NavErrorCode : uint8_t {
	Ok = 0u,
	NotInitialized = 1u,
	InvalidCoordinates = 2u,
	StartBlocked = 3u,
	GoalBlocked = 4u,
	Unreachable = 5u,
	OutputBufferFull = 6u,
	CapacityExceeded = 7u,
};

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t navModalityBit( NavModality modality ) ORRA_CROWD_NOEXCEPT {
	return 1u << static_cast<uint32_t>( modality );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t octreeMediumBit( OctreeMedium medium ) ORRA_CROWD_NOEXCEPT {
	return 1u << static_cast<uint32_t>( medium );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t packCrowdModeGroup( CrowdMode mode, uint32_t groupId,
																	uint32_t flockId ) ORRA_CROWD_NOEXCEPT {
	return ( static_cast<uint32_t>( mode ) & 0xffu ) | ( ( groupId & 0xfffu ) << 8u ) |
		   ( ( flockId & 0xfffu ) << 20u );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE CrowdMode unpackCrowdMode( uint32_t packed ) ORRA_CROWD_NOEXCEPT {
	const uint32_t raw = packed & 0xffu;
	return raw < static_cast<uint32_t>( CrowdMode::Count ) ? static_cast<CrowdMode>( raw ) : CrowdMode::Orca;
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t unpackCrowdGroup( uint32_t packed ) ORRA_CROWD_NOEXCEPT {
	return ( packed >> 8u ) & 0xfffu;
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t unpackCrowdFlock( uint32_t packed ) ORRA_CROWD_NOEXCEPT {
	return ( packed >> 20u ) & 0xfffu;
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t packVehicleStateFlags( VehicleState state,
																	   uint32_t flags ) ORRA_CROWD_NOEXCEPT {
	return ( static_cast<uint32_t>( state ) & 0xffu ) | ( ( flags & 0xffffffu ) << 8u );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE VehicleState unpackVehicleState( uint32_t packed ) ORRA_CROWD_NOEXCEPT {
	return static_cast<VehicleState>( packed & 0xffu );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE uint32_t packModalityFlags( NavModality modality,
																   uint32_t flags ) ORRA_CROWD_NOEXCEPT {
	return ( static_cast<uint32_t>( modality ) & 0xffu ) | ( ( flags & 0xffffffu ) << 8u );
}

ORRA_CROWD_NODISCARD ORRA_CROWD_INLINE NavModality unpackModality( uint32_t packed ) ORRA_CROWD_NOEXCEPT {
	return static_cast<NavModality>( packed & 0xffu );
}

// GPU/CPU crowd snapshot ABI (48 bytes exact).
struct CrowdAgentSnapshotGpu {
	float posX ORRA_CROWD_INIT( 0.0f );
	float posY ORRA_CROWD_INIT( 0.0f );
	float posZ ORRA_CROWD_INIT( 0.0f );
	float radiusM ORRA_CROWD_INIT( 0.35f );
	float velX ORRA_CROWD_INIT( 0.0f );
	float velY ORRA_CROWD_INIT( 0.0f );
	float velZ ORRA_CROWD_INIT( 0.0f );
	float panic01 ORRA_CROWD_INIT( 0.0f );
	float headingX ORRA_CROWD_INIT( 1.0f );
	float headingY ORRA_CROWD_INIT( 0.0f );
	uint32_t flags ORRA_CROWD_INIT( kAgentFlagNone );
	uint32_t modeAndGroup ORRA_CROWD_INIT( 0u );
};
static_assert( sizeof( CrowdAgentSnapshotGpu ) == 48, "CrowdAgentSnapshotGpu ABI must be 48 bytes" );

// GPU/CPU traffic vehicle snapshot ABI (48 bytes exact).
struct TrafficVehicleSnapshotGpu {
	float posX ORRA_CROWD_INIT( 0.0f );
	float posY ORRA_CROWD_INIT( 0.0f );
	float posZ ORRA_CROWD_INIT( 0.0f );
	float speedMps ORRA_CROWD_INIT( 0.0f );
	float headingX ORRA_CROWD_INIT( 1.0f );
	float headingY ORRA_CROWD_INIT( 0.0f );
	float headingZ ORRA_CROWD_INIT( 0.0f );
	float lengthM ORRA_CROWD_INIT( 4.5f );
	uint32_t laneId ORRA_CROWD_INIT( kInvalidSlot );
	uint32_t vehicleStateAndFlags ORRA_CROWD_INIT( 0u );
	float distanceAlongLaneM ORRA_CROWD_INIT( 0.0f );
	float lateralOffsetM ORRA_CROWD_INIT( 0.0f );
};
static_assert( sizeof( TrafficVehicleSnapshotGpu ) == 48, "TrafficVehicleSnapshotGpu ABI must be 48 bytes" );

// GPU/CPU strategic theater sector snapshot ABI (32 bytes exact).
struct StrategicSectorSnapshotGpu {
	float threat ORRA_CROWD_INIT( 0.0f );
	float control ORRA_CROWD_INIT( 0.0f );
	float supply ORRA_CROWD_INIT( 0.0f );
	float visibility ORRA_CROWD_INIT( 0.0f );
	float garrisonStrength ORRA_CROWD_INIT( 0.0f );
	float enemyStrength ORRA_CROWD_INIT( 0.0f );
	uint32_t ownerFaction ORRA_CROWD_INIT( 0u );
	uint32_t sectorFlags ORRA_CROWD_INIT( kSectorFlagNone );
};
static_assert( sizeof( StrategicSectorSnapshotGpu ) == 32, "StrategicSectorSnapshotGpu ABI must be 32 bytes" );

// GPU/CPU multi-modal navigation path step ABI (32 bytes exact).
struct MultiModalPathStepGpu {
	float posX ORRA_CROWD_INIT( 0.0f );
	float posY ORRA_CROWD_INIT( 0.0f );
	float posZ ORRA_CROWD_INIT( 0.0f );
	float cumulativeCost ORRA_CROWD_INIT( 0.0f );
	uint32_t nodeId ORRA_CROWD_INIT( kInvalidSlot );
	uint32_t edgeId ORRA_CROWD_INIT( kInvalidSlot );
	uint32_t modalityAndFlags ORRA_CROWD_INIT( 0u );
	uint32_t reserved ORRA_CROWD_INIT( 0u );
};
static_assert( sizeof( MultiModalPathStepGpu ) == 32, "MultiModalPathStepGpu ABI must be 32 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<CrowdAgentSnapshotGpu> );
static_assert( std::is_trivially_copyable_v<TrafficVehicleSnapshotGpu> );
static_assert( std::is_trivially_copyable_v<StrategicSectorSnapshotGpu> );
static_assert( std::is_trivially_copyable_v<MultiModalPathStepGpu> );
#endif

} // namespace crowds
} // namespace ai
} // namespace engine

#undef ORRA_CROWD_CONST
#undef ORRA_CROWD_INIT
#undef ORRA_CROWD_INLINE
#undef ORRA_CROWD_NOEXCEPT
#undef ORRA_CROWD_NODISCARD

#endif // ORRA_ENGINE_AI_CROWDS_CROWDS_SWARMS_AND_MULTI_MODAL_NAV_H_INCLUDED
