#pragma once
#ifndef ORRA_ENGINE_WORLD_PCG_WORLD_PCG_AND_SPLINE_GRAPH_H_INCLUDED
#define ORRA_ENGINE_WORLD_PCG_WORLD_PCG_AND_SPLINE_GRAPH_H_INCLUDED

// ============================================================================
// Shared C++20 / Metal 3.1 POD ABI & Portable Math for World PCG & Spline Graph:
//   - Arc-Length Parameterized Cubic Hermite / Clothoid-Banked Splines
//     (Roads, Railways, Rivers, Powerlines, Footpaths)
//   - Automatic Superelevation Banking: theta = atan(v^2 * kappa / g)
//   - Automatic Bridge / Embankment / Grade / Cut / Tunnel Classification
//   - C1 Hermite Terrain Carve & Repose-Slope Blending Kernel (CPU <-> Metal)
//   - Steepest-Descent Slope & Flow-Direction Mask Evaluation (CPU <-> Metal)
//   - Deterministic 3D Wave-Function Collapse (WFC) Tile Rules (6-face bitmasks)
//   - Oriented Bounding Box (OBB) City-Block Subdivision Parcels
//
// Coordinate Convention:
//   - Right-handed Z-up (+Z elevation, XY horizontal ground plane)
//   - World units in SI metres (100 cm = 1 m)
//   - 100% engine-generic; zero STL, Objective-C, or project-specific symbols.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PCG_CONST static constant constexpr
#define ORRA_PCG_INIT( ... )
#define ORRA_PCG_INLINE inline
#define ORRA_PCG_NOEXCEPT
#define ORRA_PCG_NODISCARD
#define ORRA_PCG_DEVICE_CONST const device
#define ORRA_PCG_CONSTANT constant
#define ORRA_PCG_THREAD thread
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_PCG_CONST inline constexpr
#define ORRA_PCG_INIT( ... ) = __VA_ARGS__
#define ORRA_PCG_INLINE inline
#define ORRA_PCG_NOEXCEPT noexcept
#define ORRA_PCG_NODISCARD [[nodiscard]]
#define ORRA_PCG_DEVICE_CONST const
#define ORRA_PCG_CONSTANT const
#define ORRA_PCG_THREAD
#endif

namespace engine {
namespace world {
namespace pcg {

// Immutable mathematical, physical, and bit-width constants.
ORRA_PCG_CONST float kPcgPi = 3.14159265358979323846f;
ORRA_PCG_CONST float kPcgDegToRad = 0.01745329251994329577f;
ORRA_PCG_CONST float kPcgRadToDeg = 57.2957795130823208768f;
ORRA_PCG_CONST float kPcgStandardGravityMps2 = 9.80665f;
ORRA_PCG_CONST float kPcgCmPerM = 100.0f;
ORRA_PCG_CONST float kPcgMPerCm = 0.01f;
ORRA_PCG_CONST float kPcgEps = 1.0e-6f;
ORRA_PCG_CONST uint32_t kPcgInvalidId = 0xFFFFFFFFu;
ORRA_PCG_CONST uint32_t kWfcMaxBitmaskTiles = 32u;

enum PcgError : uint8_t {
	PcgErrNone = 0u,
	PcgErrDisabled = 1u,
	PcgErrInvalidConfig = 2u,
	PcgErrInvalidInput = 3u,
	PcgErrNonFiniteInput = 4u,
	PcgErrCapacityExceeded = 5u,
	PcgErrBacktrackLimit = 6u,
	PcgErrPropagationLimit = 7u,
	PcgErrUnsatisfiable = 8u,
};

enum SplineKind : uint32_t {
	kSplineRoad = 0u,
	kSplineRailway = 1u,
	kSplineRiver = 2u,
	kSplinePowerline = 3u,
	kSplineFootpath = 4u,
};

enum AnchorKind : uint32_t {
	kAnchorPole = 0u,
	kAnchorCulvert = 1u,
	kAnchorBridgePier = 2u,
	kAnchorTunnelPortal = 3u,
	kAnchorLampPost = 4u,
};

enum ZoningKind : uint32_t {
	kZonePlaza = 0u,
	kZoneResidential = 1u,
	kZoneCivic = 2u,
	kZoneIndustrial = 3u,
	kZonePark = 4u,
};

enum SplineClearanceClass : uint32_t {
	kClearanceGrade = 0u,
	kClearanceEmbankment = 1u,
	kClearanceCut = 2u,
	kClearanceBridge = 3u,
	kClearanceTunnel = 4u,
};

enum SplineSegmentFlags : uint32_t {
	kSplineSegFlagGrade = 0u,
	kSplineSegFlagEmbankment = 1u << 0u,
	kSplineSegFlagCut = 1u << 1u,
	kSplineSegFlagBridge = 1u << 2u,
	kSplineSegFlagTunnel = 1u << 3u,
	kSplineSegFlagRiverBed = 1u << 4u,
	kSplineSegFlagIntersection = 1u << 5u,
	kSplineSegFlagNoCarve = 1u << 6u,
};

enum TerrainCarveFlags : uint32_t {
	kCarveFlagNone = 0u,
	kCarveFlagEnableBanking = 1u << 0u,
	kCarveFlagEnableEmbankment = 1u << 1u,
	kCarveFlagEnableCut = 1u << 2u,
	kCarveFlagEnableRiverBed = 1u << 3u,
	kCarveFlagRespectBridgeTunnel = 1u << 4u,
	kCarveFlagAll = 0x1Fu,
};

enum WfcSymmetryFlags : uint32_t {
	kWfcSymNone = 0u,
	kWfcSymRotZ90 = 1u << 0u,
	kWfcSymRotZ180 = 1u << 1u,
	kWfcSymMirrorX = 1u << 2u,
	kWfcSymMirrorY = 1u << 3u,
	kWfcSymBoundaryGround = 1u << 4u,
	kWfcSymBoundaryAir = 1u << 5u,
};

enum CityBlockEdgeMask : uint32_t {
	kBlockEdgeNone = 0u,
	kBlockEdgeNegU = 1u << 0u,
	kBlockEdgePosU = 1u << 1u,
	kBlockEdgeNegV = 1u << 2u,
	kBlockEdgePosV = 1u << 3u,
	kBlockEdgeAll = 0x0Fu,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structures (Exact Byte Sizes)
// ============================================================================

// 64-byte arc-length reparameterized cubic Hermite spline segment.
// Horizontal XY follows exact cubic Hermite (p0.xy, p1.xy, tangent0, tangent1);
// elevation Z interpolates monotonically between p0[2] and p1[2] with cross-slope
// banking angle bankAngleRad = atan(v^2 * kappa / g).
struct SplineSegmentGpu {
	float p0[3] ORRA_PCG_INIT( { 0.0f, 0.0f, 0.0f } );
	float halfWidthM ORRA_PCG_INIT( 0.0f );
	float p1[3] ORRA_PCG_INIT( { 0.0f, 0.0f, 0.0f } );
	float shoulderWidthM ORRA_PCG_INIT( 0.0f );
	float tangent0[2] ORRA_PCG_INIT( { 0.0f, 0.0f } );
	float tangent1[2] ORRA_PCG_INIT( { 0.0f, 0.0f } );
	float bankAngleRad ORRA_PCG_INIT( 0.0f );
	uint32_t kind ORRA_PCG_INIT( kSplineRoad );
	uint32_t bridgeOrTunnelFlags ORRA_PCG_INIT( kSplineSegFlagGrade );
	float elevationClearanceM ORRA_PCG_INIT( 0.0f );
};
static_assert( sizeof( SplineSegmentGpu ) == 64u, "SplineSegmentGpu ABI must be 64 bytes" );

// 32-byte structural / utility anchor emitted along spline networks.
struct SplineAnchorPoint {
	float worldPos[3] ORRA_PCG_INIT( { 0.0f, 0.0f, 0.0f } );
	uint32_t anchorKind ORRA_PCG_INIT( kAnchorPole );
	float forwardDir[3] ORRA_PCG_INIT( { 1.0f, 0.0f, 0.0f } );
	uint32_t spacingIndex ORRA_PCG_INIT( 0u );
};
static_assert( sizeof( SplineAnchorPoint ) == 32u, "SplineAnchorPoint ABI must be 32 bytes" );

// 96-byte uniform parameter block for CPU & Metal 3.1 terrain carving and flow analysis.
struct TerrainCarveUniforms {
	float gridOriginXY[2] ORRA_PCG_INIT( { 0.0f, 0.0f } );
	float gridSpanM[2] ORRA_PCG_INIT( { 100.0f, 100.0f } );
	uint32_t gridDim[2] ORRA_PCG_INIT( { 64u, 64u } );
	uint32_t segmentCount ORRA_PCG_INIT( 0u );
	uint32_t flags ORRA_PCG_INIT( kCarveFlagAll );

	float maxCutSlope ORRA_PCG_INIT( 0.75f );
	float maxFillSlope ORRA_PCG_INIT( 0.5f );
	float bridgeClearanceThreshM ORRA_PCG_INIT( 4.5f );
	float tunnelCoverThreshM ORRA_PCG_INIT( 5.0f );

	float riverBedDepthM ORRA_PCG_INIT( 2.0f );
	float riverBankSlope ORRA_PCG_INIT( 0.6f );
	float blendSearchMarginM ORRA_PCG_INIT( 4.0f );
	float minBlendWeightEps ORRA_PCG_INIT( 1.0e-4f );

	uint32_t curveSubsteps ORRA_PCG_INIT( 12u );
	uint32_t newtonIters ORRA_PCG_INIT( 4u );
	float flowSlopeRef ORRA_PCG_INIT( 1.0f );
	float maxBankAngleRad ORRA_PCG_INIT( 0.20943951f );

	float waterSurfaceOffsetM ORRA_PCG_INIT( 0.35f );
	uint32_t reserved0 ORRA_PCG_INIT( 0u );
	uint32_t reserved1 ORRA_PCG_INIT( 0u );
	uint32_t reserved2 ORRA_PCG_INIT( 0u );
};
static_assert( sizeof( TerrainCarveUniforms ) == 96u, "TerrainCarveUniforms ABI must be 96 bytes" );

// 48-byte 3D Wave-Function Collapse tile rule with 6-face neighbor adjacency bitmasks.
struct WfcTileRule {
	uint32_t tileId ORRA_PCG_INIT( 0u );
	float weight ORRA_PCG_INIT( 1.0f );
	uint32_t socketMaskPosX ORRA_PCG_INIT( 0u );
	uint32_t socketMaskNegX ORRA_PCG_INIT( 0u );
	uint32_t socketMaskPosY ORRA_PCG_INIT( 0u );
	uint32_t socketMaskNegY ORRA_PCG_INIT( 0u );
	uint32_t socketMaskPosZ ORRA_PCG_INIT( 0u );
	uint32_t socketMaskNegZ ORRA_PCG_INIT( 0u );
	uint32_t symmetryFlags ORRA_PCG_INIT( kWfcSymNone );
	uint32_t categoryFlags ORRA_PCG_INIT( 0u );
	uint32_t minZLayer ORRA_PCG_INIT( 0u );
	uint32_t maxZLayer ORRA_PCG_INIT( kPcgInvalidId );
};
static_assert( sizeof( WfcTileRule ) == 48u, "WfcTileRule ABI must be 48 bytes" );

// 48-byte grammar-subdivided city-block parcel with street frontage and zoning metadata.
struct CityLotParcel {
	float minXY[2] ORRA_PCG_INIT( { 0.0f, 0.0f } );
	float maxXY[2] ORRA_PCG_INIT( { 0.0f, 0.0f } );
	float frontEdgeDir[2] ORRA_PCG_INIT( { 0.0f, -1.0f } );
	uint32_t zoningKind ORRA_PCG_INIT( kZoneResidential );
	float buildingHeightLimitM ORRA_PCG_INIT( 0.0f );
	float streetDistanceM ORRA_PCG_INIT( 0.0f );
	uint32_t parcelId ORRA_PCG_INIT( 0u );
	uint32_t streetEdgeMask ORRA_PCG_INIT( kBlockEdgeNone );
	uint32_t subdivisionDepth ORRA_PCG_INIT( 0u );
};
static_assert( sizeof( CityLotParcel ) == 48u, "CityLotParcel ABI must be 48 bytes" );

// 16-byte per-cell terrain slope magnitude, downhill unit flow direction, and corridor mask.
struct TerrainSlopeFlowSample {
	float slopeMagnitude ORRA_PCG_INIT( 0.0f );
	float flowDirX ORRA_PCG_INIT( 0.0f );
	float flowDirY ORRA_PCG_INIT( 0.0f );
	float corridorMask01 ORRA_PCG_INIT( 0.0f );
};
static_assert( sizeof( TerrainSlopeFlowSample ) == 16u, "TerrainSlopeFlowSample ABI must be 16 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<SplineSegmentGpu> );
static_assert( std::is_trivially_copyable_v<SplineAnchorPoint> );
static_assert( std::is_trivially_copyable_v<TerrainCarveUniforms> );
static_assert( std::is_trivially_copyable_v<WfcTileRule> );
static_assert( std::is_trivially_copyable_v<CityLotParcel> );
static_assert( std::is_trivially_copyable_v<TerrainSlopeFlowSample> );
#endif

// ============================================================================
// Portable Bit-Exact Hashing & Scalar Math (Identical on CPU & Metal 3.1)
// ============================================================================

ORRA_PCG_NODISCARD ORRA_PCG_INLINE uint64_t pcgSplitMix64( uint64_t z ) ORRA_PCG_NOEXCEPT {
	z += 0x9e3779b97f4a7c15ull;
	z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
	return z ^ ( z >> 31u );
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE uint32_t pcgHash32( uint64_t seed, uint64_t stream ) ORRA_PCG_NOEXCEPT {
	const uint64_t mixed = pcgSplitMix64( seed ^ ( stream * 0x9e3779b97f4a7c15ull ) );
	uint32_t state = uint32_t( mixed ^ ( mixed >> 32u ) ) * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgHashToUnitFloat( uint32_t bits ) ORRA_PCG_NOEXCEPT {
	return float( bits >> 8u ) * ( 1.0f / 16777216.0f );
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgAbs( float x ) ORRA_PCG_NOEXCEPT {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgSqrt( float x ) ORRA_PCG_NOEXCEPT {
	const float safeX = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return sqrt( safeX );
#else
	return std::sqrt( safeX );
#endif
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgAtan( float x ) ORRA_PCG_NOEXCEPT {
#ifdef __METAL_VERSION__
	return atan( x );
#else
	return std::atan( x );
#endif
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgTan( float x ) ORRA_PCG_NOEXCEPT {
#ifdef __METAL_VERSION__
	return tan( x );
#else
	return std::tan( x );
#endif
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgMin( float a, float b ) ORRA_PCG_NOEXCEPT {
	return a < b ? a : b;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgMax( float a, float b ) ORRA_PCG_NOEXCEPT {
	return a > b ? a : b;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgClamp( float x, float lo, float hi ) ORRA_PCG_NOEXCEPT {
	return x < lo ? lo : ( x > hi ? hi : x );
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgSaturate( float x ) ORRA_PCG_NOEXCEPT {
	return pcgClamp( x, 0.0f, 1.0f );
}

// C1 cubic Hermite smoothstep ramp: h(0) = 0, h(1) = 1, h'(0) = h'(1) = 0, max h'(t) = 1.5 at t = 0.5.
ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgSmoothstep01( float t ) ORRA_PCG_NOEXCEPT {
	const float u = pcgSaturate( t );
	return u * u * ( 3.0f - 2.0f * u );
}

// ============================================================================
// Portable Cubic Hermite / Clothoid-Banked Spline Evaluation
// ============================================================================

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgHermiteEval( float p0, float p1, float t0, float t1,
														 float u ) ORRA_PCG_NOEXCEPT {
	const float u2 = u * u;
	const float u3 = u2 * u;
	const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
	const float h10 = u3 - 2.0f * u2 + u;
	const float h01 = -2.0f * u3 + 3.0f * u2;
	const float h11 = u3 - u2;
	return h00 * p0 + h10 * t0 + h01 * p1 + h11 * t1;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgHermiteDeriv1( float p0, float p1, float t0, float t1,
														   float u ) ORRA_PCG_NOEXCEPT {
	const float u2 = u * u;
	const float dh00 = 6.0f * u2 - 6.0f * u;
	const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
	const float dh01 = -6.0f * u2 + 6.0f * u;
	const float dh11 = 3.0f * u2 - 2.0f * u;
	return dh00 * p0 + dh10 * t0 + dh01 * p1 + dh11 * t1;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgHermiteDeriv2( float p0, float p1, float t0, float t1,
														   float u ) ORRA_PCG_NOEXCEPT {
	const float d2h00 = 12.0f * u - 6.0f;
	const float d2h10 = 6.0f * u - 4.0f;
	const float d2h01 = -12.0f * u + 6.0f;
	const float d2h11 = 6.0f * u - 2.0f;
	return d2h00 * p0 + d2h10 * t0 + d2h01 * p1 + d2h11 * t1;
}

ORRA_PCG_INLINE void pcgEvalSegmentXY( const ORRA_PCG_THREAD SplineSegmentGpu& seg, float u,
									   ORRA_PCG_THREAD float& outX,
									   ORRA_PCG_THREAD float& outY ) ORRA_PCG_NOEXCEPT {
	outX = pcgHermiteEval( seg.p0[0], seg.p1[0], seg.tangent0[0], seg.tangent1[0], u );
	outY = pcgHermiteEval( seg.p0[1], seg.p1[1], seg.tangent0[1], seg.tangent1[1], u );
}

ORRA_PCG_INLINE void pcgEvalSegmentTangentXY( const ORRA_PCG_THREAD SplineSegmentGpu& seg, float u,
											  ORRA_PCG_THREAD float& outTx,
											  ORRA_PCG_THREAD float& outTy ) ORRA_PCG_NOEXCEPT {
	outTx = pcgHermiteDeriv1( seg.p0[0], seg.p1[0], seg.tangent0[0], seg.tangent1[0], u );
	outTy = pcgHermiteDeriv1( seg.p0[1], seg.p1[1], seg.tangent0[1], seg.tangent1[1], u );
}

ORRA_PCG_INLINE void pcgEvalSegmentAccelXY( const ORRA_PCG_THREAD SplineSegmentGpu& seg, float u,
											ORRA_PCG_THREAD float& outAx,
											ORRA_PCG_THREAD float& outAy ) ORRA_PCG_NOEXCEPT {
	outAx = pcgHermiteDeriv2( seg.p0[0], seg.p1[0], seg.tangent0[0], seg.tangent1[0], u );
	outAy = pcgHermiteDeriv2( seg.p0[1], seg.p1[1], seg.tangent0[1], seg.tangent1[1], u );
}

// Signed planar curvature kappa = (x' y'' - y' x'') / (x'^2 + y'^2)^(3/2) in 1/m.
// Positive kappa => left turn (CCW in Z-up XY); negative kappa => right turn (CW).
ORRA_PCG_NODISCARD ORRA_PCG_INLINE float
pcgEvalSegmentCurvatureXY( const ORRA_PCG_THREAD SplineSegmentGpu& seg, float u ) ORRA_PCG_NOEXCEPT {
	float tx = 0.0f;
	float ty = 0.0f;
	float ax = 0.0f;
	float ay = 0.0f;
	pcgEvalSegmentTangentXY( seg, u, tx, ty );
	pcgEvalSegmentAccelXY( seg, u, ax, ay );
	const float speedSq = tx * tx + ty * ty;
	if ( speedSq <= 1.0e-10f ) {
		return 0.0f;
	}
	const float speed = pcgSqrt( speedSq );
	const float denom = speedSq * speed;
	return ( tx * ay - ty * ax ) / denom;
}

// Highway / railway superelevation banking angle: theta = clamp(atan(v^2 * kappa / g), -maxRad, +maxRad).
// Positive theta banks inward toward +N_left (lowering inside left edge, raising outside right edge).
ORRA_PCG_NODISCARD ORRA_PCG_INLINE float pcgComputeSuperelevationRad( float curvatureInvM, float designSpeedMps,
																	  float gravityMps2,
																	  float maxBankAngleRad ) ORRA_PCG_NOEXCEPT {
	if ( designSpeedMps <= 0.0f || gravityMps2 <= kPcgEps ) {
		return 0.0f;
	}
	const float raw = pcgAtan( ( designSpeedMps * designSpeedMps * curvatureInvM ) / gravityMps2 );
	const float lim = maxBankAngleRad > 0.0f ? maxBankAngleRad : 0.0f;
	return pcgClamp( raw, -lim, lim );
}

// Automatic Bridge vs Embankment vs Grade vs Cut vs Tunnel classification from clearance = splineZ - terrainZ.
ORRA_PCG_NODISCARD ORRA_PCG_INLINE uint32_t pcgClassifySplineClearance( float clearanceM, float gradeDeadbandM,
																		float bridgeClearanceThreshM,
																		float tunnelCoverThreshM ) ORRA_PCG_NOEXCEPT {
	if ( clearanceM >= bridgeClearanceThreshM ) {
		return kClearanceBridge;
	}
	if ( clearanceM <= -tunnelCoverThreshM ) {
		return kClearanceTunnel;
	}
	if ( clearanceM > gradeDeadbandM ) {
		return kClearanceEmbankment;
	}
	if ( clearanceM < -gradeDeadbandM ) {
		return kClearanceCut;
	}
	return kClearanceGrade;
}

ORRA_PCG_NODISCARD ORRA_PCG_INLINE uint32_t pcgClearanceClassToFlags( uint32_t clearanceClass ) ORRA_PCG_NOEXCEPT {
	if ( clearanceClass == kClearanceBridge ) {
		return kSplineSegFlagBridge;
	}
	if ( clearanceClass == kClearanceTunnel ) {
		return kSplineSegFlagTunnel;
	}
	if ( clearanceClass == kClearanceEmbankment ) {
		return kSplineSegFlagEmbankment;
	}
	if ( clearanceClass == kClearanceCut ) {
		return kSplineSegFlagCut;
	}
	return kSplineSegFlagGrade;
}

// Finds closest parameter u* in [0, 1] on a 2D cubic Hermite segment to query point (qx, qy).
ORRA_PCG_NODISCARD ORRA_PCG_INLINE float
pcgClosestPointOnSegmentXY( const ORRA_PCG_THREAD SplineSegmentGpu& seg, float qx, float qy,
							uint32_t substeps, uint32_t newtonIters, ORRA_PCG_THREAD float& outPx,
							ORRA_PCG_THREAD float& outPy, ORRA_PCG_THREAD float& outDistSq ) ORRA_PCG_NOEXCEPT {
	const uint32_t n = substeps >= 2u ? substeps : 2u;
	const float invN = 1.0f / float( n );

	float bestU = 0.0f;
	float bestPx = seg.p0[0];
	float bestPy = seg.p0[1];
	float bestD2 = ( bestPx - qx ) * ( bestPx - qx ) + ( bestPy - qy ) * ( bestPy - qy );

	for ( uint32_t i = 1u; i <= n; ++i ) {
		const float u = float( i ) * invN;
		float px = 0.0f;
		float py = 0.0f;
		pcgEvalSegmentXY( seg, u, px, py );
		const float dx = px - qx;
		const float dy = py - qy;
		const float d2 = dx * dx + dy * dy;
		if ( d2 < bestD2 ) {
			bestD2 = d2;
			bestU = u;
			bestPx = px;
			bestPy = py;
		}
	}

	// Damped Newton-Raphson refinement on f(u) = 0.5 * |P(u) - Q|^2.
	float u = bestU;
	for ( uint32_t iter = 0u; iter < newtonIters; ++iter ) {
		float px = 0.0f;
		float py = 0.0f;
		float tx = 0.0f;
		float ty = 0.0f;
		float ax = 0.0f;
		float ay = 0.0f;
		pcgEvalSegmentXY( seg, u, px, py );
		pcgEvalSegmentTangentXY( seg, u, tx, ty );
		pcgEvalSegmentAccelXY( seg, u, ax, ay );

		const float rx = px - qx;
		const float ry = py - qy;
		const float fp = rx * tx + ry * ty;
		const float fpp = tx * tx + ty * ty + rx * ax + ry * ay;
		if ( fpp <= 1.0e-6f ) {
			break;
		}
		const float candU = pcgSaturate( u - fp / fpp );
		float cpx = 0.0f;
		float cpy = 0.0f;
		pcgEvalSegmentXY( seg, candU, cpx, cpy );
		const float cdx = cpx - qx;
		const float cdy = cpy - qy;
		const float cd2 = cdx * cdx + cdy * cdy;
		if ( cd2 < bestD2 ) {
			bestD2 = cd2;
			bestU = candU;
			bestPx = cpx;
			bestPy = cpy;
			u = candU;
		} else {
			break;
		}
	}

	outPx = bestPx;
	outPy = bestPy;
	outDistSq = bestD2;
	return bestU;
}

// ============================================================================
// Portable CPU <-> Metal 3.1 Terrain Carving & Slope / Flow Analysis Kernels
// ============================================================================

ORRA_PCG_INLINE void pcgGridCellCenterXY( uint32_t gx, uint32_t gy, ORRA_PCG_CONSTANT TerrainCarveUniforms& u,
										  ORRA_PCG_THREAD float& outX,
										  ORRA_PCG_THREAD float& outY ) ORRA_PCG_NOEXCEPT {
	const float dx = u.gridDim[0] > 1u ? ( u.gridSpanM[0] / float( u.gridDim[0] - 1u ) ) : 0.0f;
	const float dy = u.gridDim[1] > 1u ? ( u.gridSpanM[1] / float( u.gridDim[1] - 1u ) ) : 0.0f;
	outX = u.gridOriginXY[0] + float( gx ) * dx;
	outY = u.gridOriginXY[1] + float( gy ) * dy;
}

// Evaluates C1 smooth Hermite terrain carve / embankment / river channel blending at (worldX, worldY).
// Shared identically between CPU (SplineNetworkAndCarver) and Metal 3.1 (pcgCarveTerrainSplines).
ORRA_PCG_NODISCARD ORRA_PCG_INLINE float
pcgEvaluateTerrainCarveAtXY( float worldX, float worldY, float naturalZ,
							 ORRA_PCG_DEVICE_CONST SplineSegmentGpu* segments,
							 ORRA_PCG_CONSTANT TerrainCarveUniforms& u,
							 ORRA_PCG_THREAD float& outCorridorMask01 ) ORRA_PCG_NOEXCEPT {
	outCorridorMask01 = 0.0f;
	if ( u.segmentCount == 0u || u.flags == kCarveFlagNone ) {
		return naturalZ;
	}

	const float safeCutSlope = pcgMax( u.maxCutSlope, 1.0e-3f );
	const float safeFillSlope = pcgMax( u.maxFillSlope, 1.0e-3f );
	const float safeRiverSlope = pcgMax( u.riverBankSlope, 1.0e-3f );
	const float minSlope = pcgMin( pcgMin( safeCutSlope, safeFillSlope ), safeRiverSlope );
	const float invMinSlope = 1.0f / minSlope;
	const float maxBankRad = pcgClamp( u.maxBankAngleRad, 0.0f, kPcgPi * 0.25f );
	const float maxTanBank = pcgTan( maxBankRad );
	const float waterOffsetM = pcgMax( u.waterSurfaceOffsetM, 0.0f );

	float accumWeight = 0.0f;
	float accumHeight = 0.0f;
	float maxW = 0.0f;

	for ( uint32_t i = 0u; i < u.segmentCount; ++i ) {
		const SplineSegmentGpu seg = segments[i];
		if ( ( seg.bridgeOrTunnelFlags & kSplineSegFlagNoCarve ) != 0u ) {
			continue;
		}
		if ( ( u.flags & kCarveFlagRespectBridgeTunnel ) != 0u &&
			 ( seg.bridgeOrTunnelFlags & ( kSplineSegFlagBridge | kSplineSegFlagTunnel ) ) != 0u ) {
			continue;
		}

		// Conservative cubic Bezier convex-hull AABB reject in XY.
		const float c1x = seg.p0[0] + seg.tangent0[0] * ( 1.0f / 3.0f );
		const float c1y = seg.p0[1] + seg.tangent0[1] * ( 1.0f / 3.0f );
		const float c2x = seg.p1[0] - seg.tangent1[0] * ( 1.0f / 3.0f );
		const float c2y = seg.p1[1] - seg.tangent1[1] * ( 1.0f / 3.0f );

		const float minX = pcgMin( pcgMin( seg.p0[0], seg.p1[0] ), pcgMin( c1x, c2x ) );
		const float maxX = pcgMax( pcgMax( seg.p0[0], seg.p1[0] ), pcgMax( c1x, c2x ) );
		const float minY = pcgMin( pcgMin( seg.p0[1], seg.p1[1] ), pcgMin( c1y, c2y ) );
		const float maxY = pcgMax( pcgMax( seg.p0[1], seg.p1[1] ), pcgMax( c1y, c2y ) );

		const float dzMax = pcgMax( pcgAbs( seg.p0[2] - naturalZ ), pcgAbs( seg.p1[2] - naturalZ ) ) +
							seg.halfWidthM * maxTanBank + u.riverBedDepthM + waterOffsetM;
		const float reach = seg.halfWidthM + pcgMax( seg.shoulderWidthM, 1.5f * dzMax * invMinSlope ) +
							u.blendSearchMarginM;

		if ( worldX < ( minX - reach ) || worldX > ( maxX + reach ) || worldY < ( minY - reach ) ||
			 worldY > ( maxY + reach ) ) {
			continue;
		}

		float px = 0.0f;
		float py = 0.0f;
		float distSq = 0.0f;
		const float uParam = pcgClosestPointOnSegmentXY( seg, worldX, worldY, u.curveSubsteps, u.newtonIters,
														 px, py, distSq );
		const float r = pcgSqrt( distSq );
		const float zCenter = seg.p0[2] + ( seg.p1[2] - seg.p0[2] ) * uParam;

		// Evaluate unit tangent and left normal at closest curve point.
		float tx = 0.0f;
		float ty = 0.0f;
		pcgEvalSegmentTangentXY( seg, uParam, tx, ty );
		const float tLen = pcgSqrt( tx * tx + ty * ty );
		float tHatX = 1.0f;
		float tHatY = 0.0f;
		float dLeft = 0.0f;
		if ( tLen > kPcgEps ) {
			const float invLen = 1.0f / tLen;
			tHatX = tx * invLen;
			tHatY = ty * invLen;
			const float nLeftX = -tHatY;
			const float nLeftY = tHatX;
			dLeft = ( worldX - px ) * nLeftX + ( worldY - py ) * nLeftY;
		}

		// Longitudinal abutment / portal end-cap taper: prevents embankment or cut ramps from
		// projecting far past a segment endpoint (e.g., into a valley beneath a bridge abutment
		// or into a mountain ridge above a tunnel portal).
		float wLong = 1.0f;
		if ( uParam <= kPcgEps || uParam >= ( 1.0f - kPcgEps ) ) {
			const float dotT = ( worldX - px ) * tHatX + ( worldY - py ) * tHatY;
			const float sLong = ( uParam <= kPcgEps ) ? pcgMax( 0.0f, -dotT ) : pcgMax( 0.0f, dotT );
			if ( sLong > 0.0f ) {
				const float endTaperM = pcgMax( seg.shoulderWidthM, 0.5f );
				if ( sLong >= endTaperM ) {
					continue;
				}
				wLong = 1.0f - pcgSmoothstep01( sLong / endTaperM );
			}
		}

		float w = 0.0f;
		float zTarget = naturalZ;

		const bool isRiver = ( seg.kind == kSplineRiver ) ||
							 ( ( seg.bridgeOrTunnelFlags & kSplineSegFlagRiverBed ) != 0u );

		if ( isRiver ) {
			if ( ( u.flags & kCarveFlagEnableRiverBed ) == 0u ) {
				continue;
			}
			const float hw = pcgMax( seg.halfWidthM, 1.0e-3f );
			// River water-surface datum sits waterSurfaceOffsetM below spline centerline elevation,
			// meeting the bank ramp continuously at r == hw.
			const float zWater = zCenter - waterOffsetM;
			if ( r <= hw ) {
				const float rho = pcgSaturate( r / hw );
				const float channelDepth = u.riverBedDepthM * ( 1.0f - rho * rho );
				const float zBed = zWater - channelDepth;
				if ( naturalZ > zBed ) {
					w = 1.0f;
					zTarget = zBed;
				}
			} else {
				const float dzCut = pcgMax( 0.0f, naturalZ - zWater );
				if ( dzCut > 0.0f ) {
					// Smoothstep max derivative is 1.5 => ramp width >= 1.5 * dz / slope guarantees slope <= riverBankSlope.
					const float rampW = pcgMax( seg.shoulderWidthM, ( 1.5f * dzCut ) / safeRiverSlope );
					if ( rampW > 1.0e-4f && r < ( hw + rampW ) ) {
						const float t = ( r - hw ) / rampW;
						w = 1.0f - pcgSmoothstep01( t );
						zTarget = zWater;
					}
				}
			}
		} else {
			float zDeck = zCenter;
			if ( ( u.flags & kCarveFlagEnableBanking ) != 0u ) {
				const float clampedBank = pcgClamp( seg.bankAngleRad, -maxBankRad, maxBankRad );
				const float clampedLat = pcgClamp( dLeft, -seg.halfWidthM, seg.halfWidthM );
				zDeck = zCenter - clampedLat * pcgTan( clampedBank );
			}

			const float deltaZ = zDeck - naturalZ;
			const bool isFill = deltaZ > 0.0f;
			if ( isFill && ( u.flags & kCarveFlagEnableEmbankment ) == 0u ) {
				continue;
			}
			if ( !isFill && ( u.flags & kCarveFlagEnableCut ) == 0u ) {
				continue;
			}

			const float hw = pcgMax( seg.halfWidthM, 1.0e-3f );
			if ( r <= hw ) {
				w = 1.0f;
				zTarget = zDeck;
			} else {
				const float slopeLimit = isFill ? safeFillSlope : safeCutSlope;
				const float rampW =
					pcgMax( seg.shoulderWidthM, ( 1.5f * pcgAbs( deltaZ ) ) / slopeLimit );
				if ( rampW > 1.0e-4f && r < ( hw + rampW ) ) {
					const float t = ( r - hw ) / rampW;
					w = 1.0f - pcgSmoothstep01( t );
					zTarget = zDeck;
				}
			}
		}

		w *= wLong;

		if ( w > u.minBlendWeightEps ) {
			const float w2 = w * w;
			accumWeight += w2;
			accumHeight += w2 * zTarget;
			if ( w > maxW ) {
				maxW = w;
			}
		}
	}

	if ( maxW <= u.minBlendWeightEps || accumWeight <= 0.0f ) {
		return naturalZ;
	}
	outCorridorMask01 = pcgSaturate( maxW );
	const float blendedTarget = accumHeight / accumWeight;
	return naturalZ + outCorridorMask01 * ( blendedTarget - naturalZ );
}

// Evaluates finite-difference terrain slope magnitude |grad(z)|, steepest-descent unit flow vector,
// and corridor influence mask at cell (gx, gy). Identical on CPU & Metal 3.1.
ORRA_PCG_NODISCARD ORRA_PCG_INLINE TerrainSlopeFlowSample
pcgEvaluateSlopeAndFlowCell( uint32_t gx, uint32_t gy, ORRA_PCG_DEVICE_CONST float* carvedHeights,
							 ORRA_PCG_DEVICE_CONST float* corridorMask,
							 ORRA_PCG_CONSTANT TerrainCarveUniforms& u ) ORRA_PCG_NOEXCEPT {
	TerrainSlopeFlowSample out = { 0.0f, 0.0f, 0.0f, 0.0f };
	const uint32_t dimX = u.gridDim[0];
	const uint32_t dimY = u.gridDim[1];
	if ( dimX == 0u || dimY == 0u || gx >= dimX || gy >= dimY ) {
		return out;
	}

	const uint32_t idx = gy * dimX + gx;
	out.corridorMask01 = pcgSaturate( corridorMask[idx] );

	const float cellX = dimX > 1u ? ( u.gridSpanM[0] / float( dimX - 1u ) ) : 1.0f;
	const float cellY = dimY > 1u ? ( u.gridSpanM[1] / float( dimY - 1u ) ) : 1.0f;

	const uint32_t xL = gx > 0u ? ( gx - 1u ) : 0u;
	const uint32_t xR = ( gx + 1u < dimX ) ? ( gx + 1u ) : ( dimX - 1u );
	const uint32_t yD = gy > 0u ? ( gy - 1u ) : 0u;
	const uint32_t yU = ( gy + 1u < dimY ) ? ( gy + 1u ) : ( dimY - 1u );

	const float spanX = float( xR - xL ) * cellX;
	const float spanY = float( yU - yD ) * cellY;

	const float dzdx = spanX > kPcgEps
						   ? ( carvedHeights[gy * dimX + xR] - carvedHeights[gy * dimX + xL] ) / spanX
						   : 0.0f;
	const float dzdy = spanY > kPcgEps
						   ? ( carvedHeights[yU * dimX + gx] - carvedHeights[yD * dimX + gx] ) / spanY
						   : 0.0f;

	const float gradMag = pcgSqrt( dzdx * dzdx + dzdy * dzdy );
	const float safeFlowSlopeRef = pcgMax( u.flowSlopeRef, 1.0e-3f );
	out.slopeMagnitude = gradMag / safeFlowSlopeRef;

	if ( gradMag > kPcgEps ) {
		const float invMag = 1.0f / gradMag;
		// Steepest descent points downhill: -grad(z) / |grad(z)|.
		out.flowDirX = -dzdx * invMag;
		out.flowDirY = -dzdy * invMag;
	} else {
		out.flowDirX = 0.0f;
		out.flowDirY = 0.0f;
	}
	return out;
}

} // namespace pcg
} // namespace world
} // namespace engine

#undef ORRA_PCG_CONST
#undef ORRA_PCG_INIT
#undef ORRA_PCG_INLINE
#undef ORRA_PCG_NOEXCEPT
#undef ORRA_PCG_NODISCARD
#undef ORRA_PCG_DEVICE_CONST
#undef ORRA_PCG_CONSTANT
#undef ORRA_PCG_THREAD

#endif // ORRA_ENGINE_WORLD_PCG_WORLD_PCG_AND_SPLINE_GRAPH_H_INCLUDED
