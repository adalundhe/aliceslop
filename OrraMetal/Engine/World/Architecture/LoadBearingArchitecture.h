#pragma once
#ifndef ORRA_ENGINE_WORLD_ARCHITECTURE_LOAD_BEARING_ARCHITECTURE_H_INCLUDED
#define ORRA_ENGINE_WORLD_ARCHITECTURE_LOAD_BEARING_ARCHITECTURE_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for Load-Bearing Procedural Architecture & Structural Equilibrium.
// Pure POD types with exact cross-platform layout; no Objective-C, STL, or Game/ dependencies.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_ARCH_CONST static constant constexpr
#define ORRA_ARCH_INIT( ... )
#define ORRA_ARCH_INLINE inline
#define ORRA_ARCH_NOEXCEPT
#define ORRA_ARCH_NODISCARD
#define ORRA_ARCH_THREAD thread
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_ARCH_CONST inline constexpr
#define ORRA_ARCH_INIT( ... ) = __VA_ARGS__
#define ORRA_ARCH_INLINE inline constexpr
#define ORRA_ARCH_NOEXCEPT noexcept
#define ORRA_ARCH_NODISCARD [[nodiscard]]
#define ORRA_ARCH_THREAD
#endif

namespace engine {
namespace world {
namespace architecture {

ORRA_ARCH_CONST uint32_t kArchInvalidId = 0xFFFFFFFFu;
ORRA_ARCH_CONST uint32_t kArchExteriorRoomId = 0xFFFFFFFEu;
ORRA_ARCH_CONST uint32_t kArchMaterialCount = 5u;
ORRA_ARCH_CONST float kArchPi = 3.14159265358979323846f;
ORRA_ARCH_CONST float kArchCmPerM = 100.0f;
ORRA_ARCH_CONST float kArchStandardGravityMps2 = 9.80665f;
ORRA_ARCH_CONST float kArchMinPositiveSection = 1.0e-6f;
ORRA_ARCH_CONST float kArchStressToPa = 1.0e6f;
ORRA_ARCH_CONST float kArchModulusToPa = 1.0e9f;

enum ArchitectureError : uint8_t {
	ArchErrNone = 0u,
	ArchErrDisabled = 1u,
	ArchErrInvalidConfig = 2u,
	ArchErrNonFiniteInput = 3u,
	ArchErrInvalidDimensions = 4u,
	ArchErrCapacityExceeded = 5u,
	ArchErrNodeNotFound = 6u,
	ArchErrMemberNotFound = 7u,
	ArchErrDisconnectedInterior = 8u,
};

enum ArchitectureMaterialKind : uint8_t {
	ArchMatStoneMasonry = 0u,
	ArchMatTimber = 1u,
	ArchMatReinforcedConcrete = 2u,
	ArchMatStructuralSteel = 3u,
	ArchMatPlasterPartition = 4u,
};

enum StructuralRole : uint8_t {
	RoleFoundation = 0u,
	RoleColumnPier = 1u,
	RoleLoadBearingWall = 2u,
	RoleBeamLintel = 3u,
	RoleArchVoussoir = 4u,
	RoleArchKeystone = 5u,
	RoleFloorSlab = 6u,
	RoleRoofTruss = 7u,
	RoleTensionCableTie = 8u,
	RoleTrussDiagonal = 9u,
	RoleStaircaseFlight = 10u,
	RolePartitionWall = 11u,
	RoleWindowDoorFrame = 12u,
};

enum NodeFlags : uint16_t {
	kNodeFlagNone = 0u,
	kNodeFlagGrounded = 1u << 0u,
	kNodeFlagIntact = 1u << 1u,
	kNodeFlagArchCrown = 1u << 2u,
	kNodeFlagArchSpringing = 1u << 3u,
	kNodeFlagTowerTop = 1u << 4u,
	kNodeFlagCableAnchorage = 1u << 5u,
	kNodeFlagDeckNode = 1u << 6u,
	kNodeFlagRoofRidge = 1u << 7u,
};

enum MemberFlags : uint32_t {
	kMemberFlagNone = 0u,
	kMemberFlagIntact = 1u << 0u,
	kMemberFlagLoadBearing = 1u << 1u,
	kMemberFlagGrounded = 1u << 2u,
	kMemberFlagArchRing = 1u << 3u,
	kMemberFlagKeystone = 1u << 4u,
	kMemberFlagTensionOnly = 1u << 5u,
	kMemberFlagCompressionPreferred = 1u << 6u,
	kMemberFlagFailed = 1u << 7u,
	kMemberFlagUnanchored = 1u << 8u,
	kMemberFlagRemovedExternally = 1u << 9u,
	kMemberFlagTrussTopChord = 1u << 10u,
	kMemberFlagTrussBottomChord = 1u << 11u,
	kMemberFlagMainCable = 1u << 12u,
	kMemberFlagHangerCable = 1u << 13u,
	kMemberFlagFacadePerimeter = 1u << 14u,
	kMemberFlagWeakenedByDecay = 1u << 15u,
};

enum FailureMode : uint8_t {
	FailNone = 0u,
	FailCompressiveCrush = 1u,
	FailTensileRupture = 2u,
	FailFlexuralBending = 3u,
	FailShearFailure = 4u,
	FailEulerBuckling = 5u,
	FailArchThrustLoss = 6u,
	FailCantileverOverturn = 7u,
	FailUnanchoredDetachment = 8u,
	FailExternalRemoval = 9u,
};

enum CollapseCause : uint8_t {
	CollapseCauseNone = 0u,
	CollapseCausePrimaryRemoval = 1u,
	CollapseCauseOverloadCascade = 2u,
	CollapseCauseArchKeystoneLoss = 3u,
	CollapseCauseCantileverBreak = 4u,
	CollapseCauseUnanchoredSubIsland = 5u,
	CollapseCauseDecayKtWeakening = 6u,
	CollapseCauseBlastImpulse = 7u,
};

enum RoomKind : uint8_t {
	RoomEntryHall = 0u,
	RoomCorridor = 1u,
	RoomLivingRoom = 2u,
	RoomChamber = 3u,
	RoomStairwell = 4u,
	RoomGallery = 5u,
	RoomRoofLoft = 6u,
};

enum RoomFlags : uint8_t {
	kRoomFlagNone = 0u,
	kRoomFlagExteriorEntry = 1u << 0u,
	kRoomFlagReachable = 1u << 1u,
	kRoomFlagHasStair = 1u << 2u,
	kRoomFlagHasWindow = 1u << 3u,
};

enum PortalKind : uint8_t {
	PortalExteriorDoor = 0u,
	PortalInteriorDoorway = 1u,
	PortalArchway = 2u,
	PortalStairConnection = 3u,
	PortalWindowOpening = 4u,
};

enum StreetSegmentKind : uint8_t {
	StreetMainAvenue = 0u,
	StreetSideStreet = 1u,
	StreetAlleyway = 2u,
	StreetSewerConduit = 3u,
	StreetSewerManholeShaft = 4u,
	StreetBridgeApproach = 5u,
};

enum BridgeKind : uint8_t {
	BridgeMasonryArch = 0u,
	BridgeSuspension = 1u,
	BridgePrattTruss = 2u,
};

enum RoofKind : uint8_t {
	RoofPitchedGable = 0u,
	RoofBarrelVault = 1u,
	RoofFlatParapet = 2u,
};

enum ShapePrimitiveKind : uint8_t {
	ShapeBox = 0u,
	ShapeColumnPrism = 1u,
	ShapeBeamPrism = 2u,
	ShapeArchVoussoirWedge = 3u,
	ShapeSlabPlate = 4u,
	ShapeGableRoofPrism = 5u,
	ShapeStairFlight = 6u,
	ShapeOpeningPortal = 7u,
	ShapeCableSegment = 8u,
};

// Bit-exact deterministic hashing shared identically between CPU and Metal GPU.
ORRA_ARCH_NODISCARD ORRA_ARCH_INLINE uint64_t archSplitMix64( uint64_t z ) ORRA_ARCH_NOEXCEPT {
	z += 0x9e3779b97f4a7c15ull;
	z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
	return z ^ ( z >> 31u );
}

ORRA_ARCH_NODISCARD ORRA_ARCH_INLINE uint32_t archPcg32( uint64_t seed, uint32_t stream ) ORRA_ARCH_NOEXCEPT {
	const uint64_t mixed = archSplitMix64( seed ^ ( uint64_t( stream ) * 0x9e3779b97f4a7c15ull ) );
	uint32_t state = uint32_t( mixed ^ ( mixed >> 32u ) ) * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

ORRA_ARCH_NODISCARD ORRA_ARCH_INLINE float archHashToUnitFloat( uint32_t bits ) ORRA_ARCH_NOEXCEPT {
	return float( bits >> 8u ) * ( 1.0f / 16777216.0f );
}

ORRA_ARCH_NODISCARD ORRA_ARCH_INLINE float archHashRange( uint64_t seed, uint32_t stream, float lo,
														  float hi ) ORRA_ARCH_NOEXCEPT {
	return lo + ( hi - lo ) * archHashToUnitFloat( archPcg32( seed, stream ) );
}

// Maps ArchitectureMaterialKind to DestructionSystem::StructuralMaterialKind numeric slot without
// cross-includes.
ORRA_ARCH_NODISCARD ORRA_ARCH_INLINE uint8_t archDestructionMaterialSlot( uint8_t matKind ) ORRA_ARCH_NOEXCEPT {
	if ( matKind == ArchMatTimber ) {
		return 1u; // Timber
	}
	if ( matKind == ArchMatStructuralSteel ) {
		return 2u; // CastWroughtIron / architectural metal
	}
	if ( matKind == ArchMatPlasterPartition ) {
		return 4u; // PlasterCeramic
	}
	return 0u; // MasonryStone / ReinforcedConcrete
}

// 32-byte material strength & elasticity descriptor (SI units).
struct ArchitectureMaterialProps {
	float densityKgM3 ORRA_ARCH_INIT( 2400.0f );
	float youngsModulusGPa ORRA_ARCH_INIT( 22.0f );
	float compressiveStrengthMPa ORRA_ARCH_INIT( 25.0f );
	float tensileStrengthMPa ORRA_ARCH_INIT( 0.45f );
	float shearStrengthMPa ORRA_ARCH_INIT( 0.90f );
	float flexuralStrengthMPa ORRA_ARCH_INIT( 0.60f );
	float mohrCoulombFriction ORRA_ARCH_INIT( 0.65f );
	float fractureEnergyJm2 ORRA_ARCH_INIT( 180.0f );
};

// 32-byte structural graph node (world-space SI meters, right-handed Z-up).
struct StructuralNode {
	float posM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	uint32_t nodeId ORRA_ARCH_INIT( 0u );
	float appliedLoadN ORRA_ARCH_INIT( 0.0f );
	float reactionVerticalN ORRA_ARCH_INIT( 0.0f );
	uint16_t storyIndex ORRA_ARCH_INIT( 0u );
	uint16_t flags ORRA_ARCH_INIT( kNodeFlagIntact );
	uint32_t supportRootId ORRA_ARCH_INIT( kArchInvalidId );
};

// 128-byte (1 Apple Silicon cache line) structural member record.
struct StructuralMember {
	uint32_t memberId ORRA_ARCH_INIT( 0u );
	uint32_t nodeA ORRA_ARCH_INIT( 0u );
	uint32_t nodeB ORRA_ARCH_INIT( 0u );
	uint32_t groupId ORRA_ARCH_INIT( 0u );

	float startM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float lengthM ORRA_ARCH_INIT( 0.0f );

	float endM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float widthM ORRA_ARCH_INIT( 0.0f );

	float depthM ORRA_ARCH_INIT( 0.0f );
	float areaM2 ORRA_ARCH_INIT( 0.0f );
	float sectionModulusM3 ORRA_ARCH_INIT( 0.0f );
	float momentOfInertiaM4 ORRA_ARCH_INIT( 0.0f );

	float selfMassKg ORRA_ARCH_INIT( 0.0f );
	float superimposedLoadN ORRA_ARCH_INIT( 0.0f );
	float decayKtFactor ORRA_ARCH_INIT( 1.0f );
	float integrity01 ORRA_ARCH_INIT( 1.0f );

	float axialForceN ORRA_ARCH_INIT( 0.0f ); // > 0 compression, < 0 tension
	float shearForceN ORRA_ARCH_INIT( 0.0f );
	float bendingMomentNm ORRA_ARCH_INIT( 0.0f );
	float utilization ORRA_ARCH_INIT( 0.0f ); // demand / capacity (>= safetyLimit => failure)

	uint32_t flags ORRA_ARCH_INIT( kMemberFlagIntact | kMemberFlagLoadBearing );
	uint16_t storyIndex ORRA_ARCH_INIT( 0u );
	uint16_t islandId ORRA_ARCH_INIT( 0u );
	uint8_t role ORRA_ARCH_INIT( RoleColumnPier );
	uint8_t material ORRA_ARCH_INIT( ArchMatStoneMasonry );
	uint8_t failureMode ORRA_ARCH_INIT( FailNone );
	uint8_t cascadeWave ORRA_ARCH_INIT( 0u );

	float cantileverLeverM ORRA_ARCH_INIT( 0.0f );
	float effectiveCapacityScale ORRA_ARCH_INIT( 1.0f );
	float archThrustN ORRA_ARCH_INIT( 0.0f );
	uint32_t spanPanelIndex ORRA_ARCH_INIT( 0u );
	uint32_t spanPanelCount ORRA_ARCH_INIT( 0u );
};

// 128-byte trivially copyable collapse/fracture handoff event ready for DestructionSystem & EventBus.
struct StructuralCollapseEvent {
#ifndef __METAL_VERSION__
	static constexpr size_t kRingCapacity = 256u;
#endif
	uint32_t structureId ORRA_ARCH_INIT( 0u );
	uint32_t memberId ORRA_ARCH_INIT( 0u );
	uint32_t islandId ORRA_ARCH_INIT( 0u );
	uint32_t cascadeWave ORRA_ARCH_INIT( 0u );

	float worldPosM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float massKg ORRA_ARCH_INIT( 0.0f );

	float halfExtM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float fractureEnergyJ ORRA_ARCH_INIT( 0.0f );

	float impulseNs[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float peakUtilization ORRA_ARCH_INIT( 0.0f );

	float linearVelMps[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float decayKtAtFailure ORRA_ARCH_INIT( 1.0f );

	float angularVelRadS[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	uint8_t role ORRA_ARCH_INIT( 0u );
	uint8_t material ORRA_ARCH_INIT( 0u );
	uint8_t failureMode ORRA_ARCH_INIT( 0u );
	uint8_t cause ORRA_ARCH_INIT( 0u );

	uint8_t destructionMaterialSlot ORRA_ARCH_INIT( 0u );
	uint8_t pad_[3] ORRA_ARCH_INIT( { 0u, 0u, 0u } );
	float openingAreaM2 ORRA_ARCH_INIT( 0.0f );
	uint32_t groupId ORRA_ARCH_INIT( 0u );
	uint32_t storyIndex ORRA_ARCH_INIT( 0u );

	float breachNormal[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 1.0f } );
	uint32_t flags ORRA_ARCH_INIT( 0u );
};

// 64-byte CGA split-grammar semantic shape primitive.
struct ArchitecturalShapeCell {
	uint32_t shapeId ORRA_ARCH_INIT( 0u );
	uint32_t parentShapeId ORRA_ARCH_INIT( kArchInvalidId );
	uint32_t memberId ORRA_ARCH_INIT( kArchInvalidId );
	uint32_t roomId ORRA_ARCH_INIT( kArchInvalidId );

	float originM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float yawRad ORRA_ARCH_INIT( 0.0f );

	float sizeM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float pitchRad ORRA_ARCH_INIT( 0.0f );

	uint16_t storyIndex ORRA_ARCH_INIT( 0u );
	uint16_t grammarDepth ORRA_ARCH_INIT( 0u );
	uint8_t primitiveKind ORRA_ARCH_INIT( ShapeBox );
	uint8_t role ORRA_ARCH_INIT( RoleColumnPier );
	uint8_t material ORRA_ARCH_INIT( ArchMatStoneMasonry );
	uint8_t flags ORRA_ARCH_INIT( 0u );

	uint32_t styleVariant ORRA_ARCH_INIT( 0u );
	uint32_t groupId ORRA_ARCH_INIT( 0u );
};

// 48-byte interior room volume.
struct ArchitecturalRoom {
	uint32_t roomId ORRA_ARCH_INIT( 0u );
	uint16_t storyIndex ORRA_ARCH_INIT( 0u );
	uint8_t kind ORRA_ARCH_INIT( RoomChamber );
	uint8_t flags ORRA_ARCH_INIT( kRoomFlagNone );

	float minM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float floorAreaM2 ORRA_ARCH_INIT( 0.0f );

	float maxM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	uint32_t portalCount ORRA_ARCH_INIT( 0u );

	uint32_t bfsDistanceFromEntry ORRA_ARCH_INIT( kArchInvalidId );
	uint32_t pad0 ORRA_ARCH_INIT( 0u );
};

// 48-byte doorway, archway, staircase connection, or facade window opening.
struct ArchitecturalPortal {
	uint32_t portalId ORRA_ARCH_INIT( 0u );
	uint32_t roomA ORRA_ARCH_INIT( kArchInvalidId );
	uint32_t roomB ORRA_ARCH_INIT( kArchInvalidId );
	uint32_t associatedMemberId ORRA_ARCH_INIT( kArchInvalidId );

	float posM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	float widthM ORRA_ARCH_INIT( 0.0f );

	float heightM ORRA_ARCH_INIT( 0.0f );
	float sillHeightM ORRA_ARCH_INIT( 0.0f );

	uint16_t storyA ORRA_ARCH_INIT( 0u );
	uint16_t storyB ORRA_ARCH_INIT( 0u );
	uint8_t kind ORRA_ARCH_INIT( PortalInteriorDoorway );
	uint8_t traversable ORRA_ARCH_INIT( 1u );
	uint8_t pad_[2] ORRA_ARCH_INIT( { 0u, 0u } );
};

// 32-byte surface street or underground sewer junction.
struct StreetNetworkNode {
	uint32_t nodeId ORRA_ARCH_INIT( 0u );
	uint32_t linkedSurfaceNodeId ORRA_ARCH_INIT( kArchInvalidId );
	float posM[3] ORRA_ARCH_INIT( { 0.0f, 0.0f, 0.0f } );
	uint16_t degree ORRA_ARCH_INIT( 0u );
	uint8_t isSewer ORRA_ARCH_INIT( 0u );
	uint8_t isBoundary ORRA_ARCH_INIT( 0u );
	uint32_t flags ORRA_ARCH_INIT( 0u );
	uint32_t pad0 ORRA_ARCH_INIT( 0u );
};

// 32-byte street, alleyway, sewer conduit, or manhole shaft segment.
struct StreetNetworkSegment {
	uint32_t segmentId ORRA_ARCH_INIT( 0u );
	uint32_t nodeA ORRA_ARCH_INIT( 0u );
	uint32_t nodeB ORRA_ARCH_INIT( 0u );
	float lengthM ORRA_ARCH_INIT( 0.0f );
	float widthM ORRA_ARCH_INIT( 0.0f );
	float clearanceHeightM ORRA_ARCH_INIT( 0.0f );
	uint8_t kind ORRA_ARCH_INIT( StreetSideStreet );
	uint8_t traversable ORRA_ARCH_INIT( 1u );
	uint16_t flags ORRA_ARCH_INIT( 0u );
	uint32_t blockId ORRA_ARCH_INIT( 0u );
};

// 32-byte buildable parcel lot derived from the street/alley block network.
struct CityBlockLot {
	uint32_t lotId ORRA_ARCH_INIT( 0u );
	uint32_t facingStreetSegmentId ORRA_ARCH_INIT( kArchInvalidId );
	float minX_m ORRA_ARCH_INIT( 0.0f );
	float minY_m ORRA_ARCH_INIT( 0.0f );
	float maxX_m ORRA_ARCH_INIT( 0.0f );
	float maxY_m ORRA_ARCH_INIT( 0.0f );
	uint32_t buildingSeed ORRA_ARCH_INIT( 0u );
	uint8_t storyCount ORRA_ARCH_INIT( 2u );
	uint8_t roofKind ORRA_ARCH_INIT( RoofPitchedGable );
	uint8_t primaryMaterial ORRA_ARCH_INIT( ArchMatStoneMasonry );
	uint8_t flags ORRA_ARCH_INIT( 0u );
};

// 64-byte solver telemetry summary.
struct StructuralSolveSummary {
	uint32_t totalMembers ORRA_ARCH_INIT( 0u );
	uint32_t intactMembers ORRA_ARCH_INIT( 0u );
	uint32_t loadBearingMembers ORRA_ARCH_INIT( 0u );
	uint32_t failedMembers ORRA_ARCH_INIT( 0u );

	uint32_t unanchoredMembers ORRA_ARCH_INIT( 0u );
	uint32_t detachedIslandCount ORRA_ARCH_INIT( 0u );
	uint32_t collapseEventsEmitted ORRA_ARCH_INIT( 0u );
	uint32_t solverIterations ORRA_ARCH_INIT( 0u );

	uint32_t cascadeWaves ORRA_ARCH_INIT( 0u );
	uint32_t inEquilibrium ORRA_ARCH_INIT( 0u );
	float maxUtilization ORRA_ARCH_INIT( 0.0f );
	float maxLoadBearingUtilization ORRA_ARCH_INIT( 0.0f );

	float totalGravityLoadN ORRA_ARCH_INIT( 0.0f );
	float totalFoundationReactionN ORRA_ARCH_INIT( 0.0f );
	float equilibriumResidualRatio ORRA_ARCH_INIT( 0.0f );
	uint32_t worstMemberId ORRA_ARCH_INIT( kArchInvalidId );
};

// Shared CPU/GPU stress-utilization kernel for a single structural member.
ORRA_ARCH_NODISCARD inline float
evaluateMemberUtilizationPod( const StructuralMember m, const ArchitectureMaterialProps mat,
							  float effectiveLengthFactorK,
							  ORRA_ARCH_THREAD uint8_t& outMode ) ORRA_ARCH_NOEXCEPT {
	outMode = FailNone;
	if ( ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
		return 0.0f;
	}
	const float area = m.areaM2 > kArchMinPositiveSection ? m.areaM2 : kArchMinPositiveSection;
	const float secMod = m.sectionModulusM3 > 1.0e-8f ? m.sectionModulusM3 : 1.0e-8f;
	const float inertia = m.momentOfInertiaM4 > 1.0e-10f ? m.momentOfInertiaM4 : 1.0e-10f;
	const float len = m.lengthM > 0.05f ? m.lengthM : 0.05f;
	const float kt = m.decayKtFactor >= 1.0f ? m.decayKtFactor : 1.0f;
	const float integ = m.integrity01 > 0.0f ? ( m.integrity01 < 1.0f ? m.integrity01 : 1.0f ) : 0.0f;
	if ( integ <= 1.0e-5f ) {
		outMode = FailExternalRemoval;
		return 100.0f;
	}
	const float phi = integ / kt;

	const float fcPa = mat.compressiveStrengthMPa * kArchStressToPa * phi;
	const float ftPa = mat.tensileStrengthMPa * kArchStressToPa * phi;
	const float fvPa = mat.shearStrengthMPa * kArchStressToPa * phi;
	const float frPa = mat.flexuralStrengthMPa * kArchStressToPa * phi;
	const float ePa = mat.youngsModulusGPa * kArchModulusToPa;

	const float sigmaAxialPa = m.axialForceN / area;
	const float sigmaCompPa = sigmaAxialPa > 0.0f ? sigmaAxialPa : 0.0f;
	const float sigmaTensPa = sigmaAxialPa < 0.0f ? -sigmaAxialPa : 0.0f;
	const float tauShearPa = ( m.shearForceN >= 0.0f ? m.shearForceN : -m.shearForceN ) / area;
	const float sigmaBendPa = ( m.bendingMomentNm >= 0.0f ? m.bendingMomentNm : -m.bendingMomentNm ) / secMod;

	float uBest = 0.0f;
	uint8_t modeBest = FailNone;

	// 1. Axial compression & Euler buckling.
	if ( sigmaCompPa > 0.0f ) {
		const float uComp = fcPa > 1.0f ? ( sigmaCompPa / fcPa ) : 100.0f;
		if ( uComp > uBest ) {
			uBest = uComp;
			modeBest = FailCompressiveCrush;
		}
		if ( ( m.flags & kMemberFlagTensionOnly ) == 0u &&
			 ( m.role == RoleColumnPier || m.role == RoleTrussDiagonal || m.role == RoleRoofTruss ||
			   m.role == RoleLoadBearingWall ) ) {
			const float kEff = effectiveLengthFactorK > 0.5f ? effectiveLengthFactorK : 1.0f;
			const float kl = kEff * len;
			const float pCr = ( kArchPi * kArchPi * ePa * inertia * phi ) / ( kl * kl );
			const float uBuckle = pCr > 1.0f ? ( m.axialForceN / pCr ) : 100.0f;
			if ( uBuckle > uBest ) {
				uBest = uBuckle;
				modeBest = FailEulerBuckling;
			}
		}
	}

	// 2. Axial tension.
	if ( sigmaTensPa > 0.0f ) {
		const float uTens = ftPa > 1.0f ? ( sigmaTensPa / ftPa ) : 100.0f;
		if ( uTens > uBest ) {
			uBest = uTens;
			modeBest = FailTensileRupture;
		}
	}

	// 3. Flexural bending with axial-compression prestress suppression for brittle masonry/concrete.
	if ( sigmaBendPa > 0.0f ) {
		float uBend = 0.0f;
		if ( m.material == ArchMatStoneMasonry || m.material == ArchMatReinforcedConcrete ) {
			const float netTensionPa = sigmaBendPa - sigmaCompPa * 0.85f + sigmaTensPa;
			const float bendTens = netTensionPa > 0.0f ? netTensionPa : 0.0f;
			const float uBendTens = frPa > 1.0f ? ( bendTens / frPa ) : 100.0f;
			const float uBendComp = fcPa > 1.0f ? ( ( sigmaCompPa + sigmaBendPa ) / fcPa ) : 100.0f;
			uBend = uBendTens > uBendComp ? uBendTens : uBendComp;
		} else {
			const float maxAxialCap = fcPa > ftPa ? fcPa : ftPa;
			const float axialRatio =
				maxAxialCap > 1.0f ? ( ( sigmaCompPa + sigmaTensPa ) / maxAxialCap ) : 100.0f;
			const float bendRatio = frPa > 1.0f ? ( sigmaBendPa / frPa ) : 100.0f;
			uBend = bendRatio + axialRatio;
		}
		if ( uBend > uBest ) {
			uBest = uBend;
			modeBest = FailFlexuralBending;
		}
	}

	// 4. Shear with Mohr-Coulomb friction clamping under compression.
	if ( tauShearPa > 0.0f ) {
		const float clampedShearCap = fvPa + mat.mohrCoulombFriction * sigmaCompPa * phi;
		const float uShear = clampedShearCap > 1.0f ? ( tauShearPa / clampedShearCap ) : 100.0f;
		if ( uShear > uBest ) {
			uBest = uShear;
			modeBest = FailShearFailure;
		}
	}

	outMode = modeBest;
	return uBest;
}

#ifndef __METAL_VERSION__
static_assert( sizeof( ArchitectureMaterialProps ) == 32u, "ArchitectureMaterialProps must be 32 bytes" );
static_assert( sizeof( StructuralNode ) == 32u, "StructuralNode must be 32 bytes" );
static_assert( sizeof( StructuralMember ) == 128u, "StructuralMember must be 128 bytes" );
static_assert( sizeof( StructuralCollapseEvent ) == 128u, "StructuralCollapseEvent must be 128 bytes" );
static_assert( sizeof( ArchitecturalShapeCell ) == 64u, "ArchitecturalShapeCell must be 64 bytes" );
static_assert( sizeof( ArchitecturalRoom ) == 48u, "ArchitecturalRoom must be 48 bytes" );
static_assert( sizeof( ArchitecturalPortal ) == 48u, "ArchitecturalPortal must be 48 bytes" );
static_assert( sizeof( StreetNetworkNode ) == 32u, "StreetNetworkNode must be 32 bytes" );
static_assert( sizeof( StreetNetworkSegment ) == 32u, "StreetNetworkSegment must be 32 bytes" );
static_assert( sizeof( CityBlockLot ) == 32u, "CityBlockLot must be 32 bytes" );
static_assert( sizeof( StructuralSolveSummary ) == 64u, "StructuralSolveSummary must be 64 bytes" );

static_assert( std::is_trivially_copyable_v<ArchitectureMaterialProps> );
static_assert( std::is_trivially_copyable_v<StructuralNode> );
static_assert( std::is_trivially_copyable_v<StructuralMember> );
static_assert( std::is_trivially_copyable_v<StructuralCollapseEvent> );
static_assert( std::is_trivially_copyable_v<ArchitecturalShapeCell> );
static_assert( std::is_trivially_copyable_v<ArchitecturalRoom> );
static_assert( std::is_trivially_copyable_v<ArchitecturalPortal> );
static_assert( std::is_trivially_copyable_v<StreetNetworkNode> );
static_assert( std::is_trivially_copyable_v<StreetNetworkSegment> );
static_assert( std::is_trivially_copyable_v<CityBlockLot> );
static_assert( std::is_trivially_copyable_v<StructuralSolveSummary> );
#endif

} // namespace architecture
} // namespace world
} // namespace engine

#endif // ORRA_ENGINE_WORLD_ARCHITECTURE_LOAD_BEARING_ARCHITECTURE_H_INCLUDED
