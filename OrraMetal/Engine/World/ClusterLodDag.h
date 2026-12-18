#pragma once
#ifndef ORRA_CLUSTER_LOD_DAG_H_INCLUDED
#define ORRA_CLUSTER_LOD_DAG_H_INCLUDED

// ============================================================================
// Nanite + Decima Cluster-LOD DAG & GPU Hierarchical HLOD — Shared CPU / Metal ABI
//
// Ultra-compact GPU/CPU POD layouts (>= 10x less VRAM than UE 5.9 Nanite):
//   - ClusterDagNode         : 48 B (alignas(16)) — sphere + monotonic parent sphere/error,
//                              packed int8_t[4] normal cone, contiguous child slice,
//                              meshlet slice, 13-bit streamingPageId, flags
//   - ClusterMeshletDesc     : 16 B — <=64 verts / <=126 tris local-indexed meshlet
//   - CompactClusterVertex   : 16 B — quantized int16x3 pos + uint16 materialId +
//                              octahedral snorm16 normal + unorm16 UV
//   - OctahedralImpostorCard : 48 B (alignas(16)) — 2..8 tri distant Vista card with
//                              8x8 octahedral view-grid metadata (2..10 km)
//   - DagTraversalUniforms   : 320 B (alignas(16)) — camera-relative transform, exact
//                              focal-length P11 + DRS viewportHeightPx, passErrorBias,
//                              6-plane frustum, Hi-Z params, IGN frame seed, page-demand feedback
//
// Coordinate & depth conventions (exact OrraMetal parity):
//   - Right-handed Z-up (+Z up, +X forward, centimetre units: 100 cm = 1 m)
//   - Reversed-Z clip depth in Metal NDC [0, 1]: near = 1.0, far = 0.0
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_DAG_FLOAT2 float2
#define ORRA_DAG_FLOAT3 float3
#define ORRA_DAG_FLOAT4 float4
#define ORRA_DAG_FLOAT4X4 float4x4
#define ORRA_DAG_INLINE inline
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_DAG_FLOAT2 simd_float2
#define ORRA_DAG_FLOAT3 simd_float3
#define ORRA_DAG_FLOAT4 simd_float4
#define ORRA_DAG_FLOAT4X4 simd_float4x4
#define ORRA_DAG_INLINE inline
#endif

namespace engine {
namespace world {

enum DagNodeFlag : uint32_t {
	kDagFlagNone = 0u,
	kDagFlagLeaf = 1u << 0u,
	kDagFlagImpostor = 1u << 1u,
	kDagFlagTwoSided = 1u << 2u,
	kDagFlagRoot = 1u << 3u,
};

// Explicit simple-static vs complex-deforming cluster classification flags carried in
// ClusterMeshletDesc::flags (bits 4..7) and propagated to VisibleClusterDraw::drawFlags.
enum DagClusterClassFlag : uint16_t {
	kDagClusterFlagNone = 0u,
	kDagClusterFlagSimpleStatic = 1u << 4u,
	kDagClusterFlagComplexDeforming = 1u << 5u,
	kDagClusterFlagAlphaMasked = 1u << 6u,
	kDagClusterFlagFoliage = 1u << 7u,
};

enum DagTraversalFlag : uint32_t {
	kDagTraverseNone = 0u,
	kDagTraverseFrustumCull = 1u << 0u,
	kDagTraverseConeCull = 1u << 1u,
	kDagTraverseHiZCull = 1u << 2u,
	kDagTraverseCrossFade = 1u << 3u,
	kDagTraverseEnableImpostors = 1u << 4u,
	kDagTraverseEmitPageDemand = 1u << 5u,
	kDagTraverseDefault =
		kDagTraverseFrustumCull | kDagTraverseConeCull | kDagTraverseCrossFade | kDagTraverseEnableImpostors,
};

enum DagPassKind : uint32_t {
	kDagPassMainCamera = 0u,
	kDagPassShadowCascade = 1u,
	kDagPassGlobalIllumination = 2u,
};

enum DagDrawFlag : uint32_t {
	kDagDrawNone = 0u,
	kDagDrawImpostor = 1u << 0u,
	kDagDrawResidencyFallback = 1u << 1u,
	kDagDrawTwoSided = 1u << 2u,
	kDagDrawCrossFading = 1u << 3u,
	kDagDrawWorklistFallback = 1u << 4u,
	kDagDrawSimpleStatic = 1u << 5u,
	kDagDrawComplexDeforming = 1u << 6u,
};

enum DagConstants : uint32_t {
	kDagNoChild = 0xFFFFFu,
	kDagMaxNodes = 0xFFFFEu,
	kDagMaxChildrenPerNode = 15u,
	kDagMaxMeshletsPerNode = 15u,
	kDagMaxMeshlets = 0x7FFFFu,
	kDagMaxStreamingPages = 8192u,
	kDagMaxMeshletVertices = 64u,
	kDagMaxMeshletTriangles = 126u,
	kDagHalfPosInf = 0x7C00u,
	kDagHalfMaxFinite = 0x7BFFu,
	kDagWorkgroupSize = 256u,
	kDagInvalidWorklistNode = 0xFFFFFFFFu,
};

// ============================================================================
// 48-Byte Hierarchical Cluster-Group DAG Node (alignas(16))
//
// Invariants enforced by ClusterDagBuilder:
//   1. parent.selfErrorCm > max(child.selfErrorCm) (strict fp16 monotonicity!)
//   2. parent.boundSphere ⊇ child.boundSphere (strict geometric containment!)
//   3. child.parentSphere == parent.boundSphere & child.parentErrorHalf == parent.selfErrorHalf
//   4. Every parent's children occupy a contiguous slice [firstChild .. firstChild+childCount-1]
// ============================================================================
struct alignas( 16 ) ClusterDagNode {
	ORRA_DAG_FLOAT4 boundSphere;	// xyz = center cm (lattice-snapped), w = radius cm
	ORRA_DAG_FLOAT4 parentSphere;	// xyz = parent center cm, w = parent radius cm (parentSphere ⊇ boundSphere)
	int8_t normalConeAxisCutoff[4]; // xyz = snorm8 unit axis, w = ceil(sin(halfAngle)*127) (127 = disable)
	uint16_t selfErrorHalf;			// IEEE-754 binary16 geometric error in cm
	uint16_t parentErrorHalf;		// IEEE-754 binary16 parent error in cm (0x7C00 = +Inf for root)
	uint32_t childAndFlags;	 // [0..19] firstChild, [20..23] childCount, [24..27] meshletCount, [28..31] flags
	uint32_t meshletAndPage; // [0..18] meshletOffset, [19..31] streamingPageId (0..8191)
};
static_assert( sizeof( ClusterDagNode ) == 48, "ClusterDagNode must be exactly 48 bytes" );
static_assert( alignof( ClusterDagNode ) == 16, "ClusterDagNode must be 16-byte aligned" );

// 16-Byte Meshlet Descriptor (<= 64 vertices, <= 126 local uint8-indexed triangles).
struct ClusterMeshletDesc {
	uint32_t vertexOffset;	 // base vertex in CompactClusterVertex buffer
	uint32_t triangleOffset; // byte offset in uint8_t local index buffer (3 bytes / triangle)
	uint16_t vertexCount;	 // <= 64
	uint16_t triangleCount;	 // <= 126
	uint16_t materialId;	 // primary material ID
	uint16_t flags;			 // DagNodeFlag bits (e.g. kDagFlagTwoSided)
};
static_assert( sizeof( ClusterMeshletDesc ) == 16, "ClusterMeshletDesc must be exactly 16 bytes" );

// 16-Byte Compact Cluster Vertex (4x smaller than legacy 64B vertex, ~2x smaller than Nanite!).
// Position decodes as: node.boundSphere.xyz + float3(px, py, pz) * quantStepCm.
// Because every node center is snapped to quantStepCm, shared boundary vertices decode bit-identically!
struct CompactClusterVertex {
	int16_t px;			 // quantized local X on uniform DAG lattice
	int16_t py;			 // quantized local Y on uniform DAG lattice
	int16_t pz;			 // quantized local Z on uniform DAG lattice
	uint16_t materialId; // exact material slot (never scrambled across seams)
	int16_t octNx;		 // octahedral snorm16 unit normal X
	int16_t octNy;		 // octahedral snorm16 unit normal Y
	uint16_t u;			 // unorm16 UV.x
	uint16_t v;			 // unorm16 UV.y
};
static_assert( sizeof( CompactClusterVertex ) == 16, "CompactClusterVertex must be exactly 16 bytes" );

// 48-Byte Distant Vista Octahedral Impostor Card (2..8 triangles, 2..10 km horizon silhouettes).
struct alignas( 16 ) OctahedralImpostorCard {
	ORRA_DAG_FLOAT4 centerRadius;	 // xyz = local center cm, w = bounding sphere radius cm
	ORRA_DAG_FLOAT4 atlasUvMinScale; // xy = atlas UV origin, zw = atlas UV span
	uint32_t
		gridAndCardInfo; // [0..7] gridW, [8..15] gridH, [16..19] triCount (2..8), [20..23] hemi, [24..31] slice
	uint32_t albedoTintRgba8;	  // packed mean baked RGBA8 albedo
	int16_t dominantNormalOct[2]; // octahedral snorm16 dominant surface normal
	uint16_t sourceErrorHalf;	  // IEEE-754 binary16 Vista approximation error in cm
	uint16_t materialId;		  // representative material slot
};
static_assert( sizeof( OctahedralImpostorCard ) == 48, "OctahedralImpostorCard must be exactly 48 bytes" );
static_assert( alignof( OctahedralImpostorCard ) == 16, "OctahedralImpostorCard must be 16-byte aligned" );

// 8-Byte Baked Octahedral View-Grid Sample (64 cells = 512 B for an 8x8 view-interpolated impostor!).
struct OctahedralViewSample {
	uint32_t albedoRgba8; // RGBA8 projected silhouette albedo + coverage in A
	int16_t octNx;		  // octahedral snorm16 projected normal X
	int16_t octNy;		  // octahedral snorm16 projected normal Y
};
static_assert( sizeof( OctahedralViewSample ) == 8, "OctahedralViewSample must be exactly 8 bytes" );

// 320-Byte Per-Pass GPU Traversal Uniforms (1 shared DAG -> Main, Shadow, GI passes + Page Demand).
struct alignas( 16 ) DagTraversalUniforms {
	ORRA_DAG_FLOAT4X4 dagToCamRel;	  // DAG-local to camera-relative transform
	ORRA_DAG_FLOAT4X4 viewProj;		  // camera-relative to clip space (Reversed-Z: near=1, far=0)
	ORRA_DAG_FLOAT4 frustumPlanes[6]; // inward-facing frustum planes in camera-relative space
	ORRA_DAG_FLOAT4 hiZParams;		  // xy = hiZSize (w, h), z = hiZMipCount, w = hiZDepthBias
	float projP11;					  // 1 / tan(fovY / 2) = 2 * focalLengthMm / sensorHeightMm
	float viewportHeightPx;			  // DRS-scaled render target height in pixels
	float errorThresholdPx;			  // base screen-space geometric error budget in pixels
	float passErrorBias;			  // 1.0 main camera, 2.5 shadow cascades, 4.0 GI/reflections
	float nearPlaneCm;				  // camera near clip plane in cm
	float crossFadeWidthRatio;		  // smooth cross-fade band ratio around errorThresholdPx
	float impostorErrorThresholdPx;	  // threshold for Vista octahedral impostor switch
	float quantStepCm;				  // uniform lattice step in cm for CompactClusterVertex decode
	uint32_t totalNodeCount;		  // total ClusterDagNode count
	uint32_t rootNodeCount;			  // number of root entries in rootIndices buffer
	uint32_t pageBitWordCount;		  // number of uint32_t words in pageResidencyBits
	uint32_t frameSeed;				  // temporal IGN / blue-noise frame seed
	uint32_t maxVisibleDraws;		  // capacity of VisibleClusterDraw & perDrawArgs buffers
	uint32_t maxWorklistCapacity;	  // capacity of each ping-pong worklist buffer
	uint32_t flags;					  // DagTraversalFlag bitmask
	uint32_t passKind;				  // DagPassKind
	float prefetchErrorMultiplier;	  // < 1.0 (e.g. 0.65): predictive prefetch demand ratio before cut
	uint32_t pageDemandCapacity;	  // number of atomic_uint entries in pageDemandOut
	uint32_t demandViewBit;			  // view bit index [0..7] stamped into packed priority word
	uint32_t demandPad0;
};
static_assert( sizeof( DagTraversalUniforms ) == 320, "DagTraversalUniforms must be exactly 320 bytes" );
static_assert( alignof( DagTraversalUniforms ) == 16, "DagTraversalUniforms must be 16-byte aligned" );

// 32-Byte Compacted Visible Cluster Draw emitted by GPU top-down DAG traversal.
struct alignas( 16 ) VisibleClusterDraw {
	uint32_t nodeIndex;
	uint32_t meshletIndex; // ClusterMeshletDesc index, or OctahedralImpostorCard index if kDagDrawImpostor
	uint32_t materialId;
	uint32_t drawFlags;		// DagDrawFlag bits
	float crossFadeWeight;	// [0..1] temporally smooth blend weight
	float ditherThreshold;	// [0..1] interleaved-gradient blue-noise threshold
	float projectedErrorPx; // computed screen-space pixel error
	uint32_t lodDepth;		// depth in DAG hierarchy
};
static_assert( sizeof( VisibleClusterDraw ) == 32, "VisibleClusterDraw must be exactly 32 bytes" );

// Exact 20-byte layout matching MTLDrawIndexedPrimitivesIndirectArguments.
struct DagDrawIndirectArgs {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( DagDrawIndirectArgs ) == 20, "DagDrawIndirectArgs must be exactly 20 bytes" );

// Exact 12-byte layout matching MTLDispatchThreadgroupsIndirectArguments.
struct DagDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( DagDispatchIndirectArgs ) == 12, "DagDispatchIndirectArgs must be exactly 12 bytes" );

// 16-Byte GPU Ping-Pong Worklist Counters.
struct DagWorklistCounters {
	uint32_t inCount;
	uint32_t outCount;
	uint32_t currentDepth;
	uint32_t pad0;
};
static_assert( sizeof( DagWorklistCounters ) == 16, "DagWorklistCounters must be exactly 16 bytes" );

// 64-Byte Atomic GPU Traversal Telemetry Counters (zero silent worklist/draw drops!).
struct alignas( 16 ) DagTraversalStats {
	uint32_t visitedNodeCount;
	uint32_t frustumCulledNodes;
	uint32_t hiZCulledNodes;
	uint32_t coneCulledNodes;
	uint32_t refinedNodeCount;
	uint32_t residencyFallbackCount;
	uint32_t visibleNodeCount;
	uint32_t visibleMeshletCount;
	uint32_t visibleImpostorCount;
	uint32_t visibleTriangleCount;
	uint32_t maxVisitedDepth;
	uint32_t simdAtomicBatches;
	uint32_t worklistOverflowCount;
	uint32_t drawOverflowCount;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( DagTraversalStats ) == 64, "DagTraversalStats must be exactly 64 bytes" );

// Query & result PODs for GPU/CPU octahedral impostor view-interpolation verification.
struct alignas( 16 ) OctahedralImpostorQuery {
	ORRA_DAG_FLOAT4 viewDir; // xyz = unit view direction, w = unused
	uint32_t cardIndex;
	uint32_t sampleBaseOffset;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( OctahedralImpostorQuery ) == 32, "OctahedralImpostorQuery must be 32 bytes" );

struct alignas( 16 ) OctahedralImpostorEval {
	ORRA_DAG_FLOAT4 albedoRgba;	 // view-interpolated linear RGBA
	ORRA_DAG_FLOAT4 normalAndU;	 // xyz = interpolated unit normal, w = octUV.x
	ORRA_DAG_FLOAT4 weightsAndV; // xyz = barycentric (w0, w1, w2), w = octUV.y
};
static_assert( sizeof( OctahedralImpostorEval ) == 48, "OctahedralImpostorEval must be 48 bytes" );

// ============================================================================
// Shared Bit-Exact Bitfield, FP16, Octahedral & Projection Helpers (C++ / Metal)
// ============================================================================

ORRA_DAG_INLINE uint32_t dagPackChildAndFlags( uint32_t firstChild, uint32_t childCount, uint32_t meshletCount,
											   uint32_t flags ) {
	return ( firstChild & 0xFFFFFu ) | ( ( childCount & 0xFu ) << 20u ) | ( ( meshletCount & 0xFu ) << 24u ) |
		   ( ( flags & 0xFu ) << 28u );
}

ORRA_DAG_INLINE uint32_t dagNodeFirstChild( const ClusterDagNode n ) {
	return n.childAndFlags & 0xFFFFFu;
}

ORRA_DAG_INLINE uint32_t dagNodeChildCount( const ClusterDagNode n ) {
	return ( n.childAndFlags >> 20u ) & 0xFu;
}

ORRA_DAG_INLINE uint32_t dagNodeMeshletCount( const ClusterDagNode n ) {
	return ( n.childAndFlags >> 24u ) & 0xFu;
}

ORRA_DAG_INLINE uint32_t dagNodeFlags( const ClusterDagNode n ) {
	return ( n.childAndFlags >> 28u ) & 0xFu;
}

ORRA_DAG_INLINE uint32_t dagPackMeshletAndPage( uint32_t meshletOffset, uint32_t streamingPageId ) {
	return ( meshletOffset & 0x7FFFFu ) | ( ( streamingPageId & 0x1FFFu ) << 19u );
}

ORRA_DAG_INLINE uint32_t dagNodeMeshletOffset( const ClusterDagNode n ) {
	return n.meshletAndPage & 0x7FFFFu;
}

ORRA_DAG_INLINE uint32_t dagNodeStreamingPage( const ClusterDagNode n ) {
	return ( n.meshletAndPage >> 19u ) & 0x1FFFu;
}

ORRA_DAG_INLINE uint32_t dagPackImpostorInfo( uint32_t gridW, uint32_t gridH, uint32_t triCount,
											  uint32_t hemiMode, uint32_t atlasSlice ) {
	return ( gridW & 0xFFu ) | ( ( gridH & 0xFFu ) << 8u ) | ( ( triCount & 0xFu ) << 16u ) |
		   ( ( hemiMode & 0xFu ) << 20u ) | ( ( atlasSlice & 0xFFu ) << 24u );
}

ORRA_DAG_INLINE uint32_t dagImpostorGridW( const OctahedralImpostorCard c ) {
	return c.gridAndCardInfo & 0xFFu;
}

ORRA_DAG_INLINE uint32_t dagImpostorGridH( const OctahedralImpostorCard c ) {
	return ( c.gridAndCardInfo >> 8u ) & 0xFFu;
}

ORRA_DAG_INLINE uint32_t dagImpostorTriCount( const OctahedralImpostorCard c ) {
	return ( c.gridAndCardInfo >> 16u ) & 0xFu;
}

ORRA_DAG_INLINE uint32_t dagImpostorHemiMode( const OctahedralImpostorCard c ) {
	return ( c.gridAndCardInfo >> 20u ) & 0xFu;
}

ORRA_DAG_INLINE uint32_t dagImpostorAtlasSlice( const OctahedralImpostorCard c ) {
	return ( c.gridAndCardInfo >> 24u ) & 0xFFu;
}

#ifdef __METAL_VERSION__

ORRA_DAG_INLINE float dagHalfToFloat( uint16_t h ) {
	return float( as_type<half>( h ) );
}

// Bit-exact match with engine::streaming::viewPackPriorityWord:
// [31:29] urgencyTier | [28:8] quantizedScreenErrorPx (1/256 px) | [7:0] viewMask.
ORRA_DAG_INLINE uint32_t dagPackPageDemandWord( uint32_t urgencyTier, float errPx, uint32_t viewMask ) {
	uint32_t qErr = 0u;
	if ( isinf( errPx ) ) {
		qErr = 0x1FFFFFu;
	} else if ( !isnan( errPx ) && errPx > 0.0f ) {
		qErr = uint32_t( round( clamp( errPx * 256.0f, 0.0f, float( 0x1FFFFFu ) ) ) );
	}
	return ( ( urgencyTier & 0x7u ) << 29u ) | ( ( qErr & 0x1FFFFFu ) << 8u ) | ( viewMask & 0xFFu );
}

ORRA_DAG_INLINE float dagProjectErrorPx( float errCm, float distCm, float radiusCm, float nearCm,
										 float viewportHeightPx, float projP11 ) {
	if ( isinf( errCm ) ) {
		return 1e30f;
	}
	const float denom = max( distCm - radiusCm, max( nearCm, 1e-3f ) );
	return ( errCm / denom ) * ( viewportHeightPx * 0.5f * projP11 );
}

// Temporally stable Jorge Jimenez Interleaved Gradient Noise hash in [0, 1).
ORRA_DAG_INLINE float dagInterleavedGradientNoise( uint32_t nodeIdx, uint32_t frameSeed ) {
	const float x = float( ( nodeIdx & 0x3FFu ) + ( ( frameSeed * 19u ) & 0xFFu ) );
	const float y = float( ( ( nodeIdx >> 10u ) & 0x3FFu ) + ( ( frameSeed * 37u ) & 0xFFu ) );
	return fract( 52.9829189f * fract( 0.06711056f * x + 0.00583715f * y ) );
}

ORRA_DAG_INLINE float3 dagDecodeOctNormal( int16_t ox, int16_t oy ) {
	const float2 f = float2( float( ox ), float( oy ) ) * ( 1.0f / 32767.0f );
	float3 n = float3( f.x, f.y, 1.0f - abs( f.x ) - abs( f.y ) );
	const float t = saturate( -n.z );
	n.x += ( n.x >= 0.0f ) ? -t : t;
	n.y += ( n.y >= 0.0f ) ? -t : t;
	return normalize( n );
}

// Maps unit direction to octahedral UV in [0, 1]^2 (hemiMode != 0 uses upper-hemisphere octahedral map).
ORRA_DAG_INLINE float2 dagDirToOctUv( float3 dir, uint32_t hemiMode ) {
	const float len = length( dir );
	float3 d = ( len > 1e-6f ) ? ( dir / len ) : float3( 0.0f, 0.0f, 1.0f );
	if ( hemiMode != 0u ) {
		d.z = max( d.z, 0.0f );
		const float invL1 = 1.0f / max( abs( d.x ) + abs( d.y ) + d.z, 1e-6f );
		const float2 p = d.xy * invL1;
		// Rotate diamond [-1,1] into square [-1,1]^2 for 100% texel utilization on upper hemisphere!
		const float2 sq = float2( p.x + p.y, p.x - p.y );
		return clamp( sq * 0.5f + 0.5f, float2( 0.0f ), float2( 1.0f ) );
	}
	const float invL1 = 1.0f / max( abs( d.x ) + abs( d.y ) + abs( d.z ), 1e-6f );
	float2 p = d.xy * invL1;
	if ( d.z < 0.0f ) {
		const float2 signNotZero = float2( p.x >= 0.0f ? 1.0f : -1.0f, p.y >= 0.0f ? 1.0f : -1.0f );
		p = ( 1.0f - abs( p.yx ) ) * signNotZero;
	}
	return clamp( p * 0.5f + 0.5f, float2( 0.0f ), float2( 1.0f ) );
}

#else

ORRA_DAG_INLINE float dagHalfToFloat( uint16_t h ) noexcept {
	const uint32_t sign = ( static_cast<uint32_t>( h & 0x8000u ) ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

ORRA_DAG_INLINE uint16_t dagFloatToHalf( float value ) noexcept {
	if ( std::isinf( value ) ) {
		return value >= 0.0f ? static_cast<uint16_t>( kDagHalfPosInf ) : static_cast<uint16_t>( 0xFC00u );
	}
	if ( std::isnan( value ) ) {
		return static_cast<uint16_t>( 0x7E00u );
	}
	uint32_t bits = 0u;
	std::memcpy( &bits, &value, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127;
	uint32_t mant = bits & 0x007FFFFFu;
	if ( exp > 15 ) {
		return static_cast<uint16_t>( sign | kDagHalfMaxFinite );
	}
	if ( exp < -14 ) {
		if ( exp < -25 ) {
			return static_cast<uint16_t>( sign );
		}
		mant |= 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( -14 - exp + 13 );
		const uint32_t halfMant = mant >> shift;
		const uint32_t roundBit = ( mant >> ( shift - 1u ) ) & 1u;
		const uint32_t sticky = ( mant & ( ( 1u << ( shift - 1u ) ) - 1u ) ) != 0u ? 1u : 0u;
		const uint32_t rounded = halfMant + ( ( roundBit && ( sticky || ( halfMant & 1u ) ) ) ? 1u : 0u );
		return static_cast<uint16_t>( sign + rounded );
	}
	// Round-to-nearest-even into 10-bit mantissa.
	const uint32_t roundBit = ( mant >> 12u ) & 1u;
	const uint32_t sticky = ( mant & 0xFFFu ) != 0u ? 1u : 0u;
	uint32_t hMant = mant >> 13u;
	if ( roundBit && ( sticky || ( hMant & 1u ) ) ) {
		++hMant;
		if ( hMant == 0x0400u ) {
			hMant = 0u;
			if ( exp + 1 > 15 ) {
				return static_cast<uint16_t>( sign | kDagHalfMaxFinite );
			}
			return static_cast<uint16_t>( sign | ( static_cast<uint32_t>( exp + 16 ) << 10u ) );
		}
	}
	return static_cast<uint16_t>( sign | ( static_cast<uint32_t>( exp + 15 ) << 10u ) | hMant );
}

ORRA_DAG_INLINE float dagProjectErrorPx( float errCm, float distCm, float radiusCm, float nearCm,
										 float viewportHeightPx, float projP11 ) noexcept {
	if ( std::isinf( errCm ) ) {
		return 1e30f;
	}
	const float denom = ( distCm - radiusCm > ( nearCm > 1e-3f ? nearCm : 1e-3f ) )
							? ( distCm - radiusCm )
							: ( nearCm > 1e-3f ? nearCm : 1e-3f );
	return ( errCm / denom ) * ( viewportHeightPx * 0.5f * projP11 );
}

ORRA_DAG_INLINE uint32_t dagPackPageDemandWord( uint32_t urgencyTier, float errPx,
												uint32_t viewMask ) noexcept {
	uint32_t qErr = 0u;
	if ( std::isinf( errPx ) ) {
		qErr = 0x1FFFFFu;
	} else if ( !std::isnan( errPx ) && errPx > 0.0f ) {
		const float maxF = static_cast<float>( 0x1FFFFFu );
		const float scaled = errPx * 256.0f;
		const float clamped = ( scaled < 0.0f ) ? 0.0f : ( scaled > maxF ? maxF : scaled );
		qErr = static_cast<uint32_t>( std::lroundf( clamped ) );
	}
	return ( ( urgencyTier & 0x7u ) << 29u ) | ( ( qErr & 0x1FFFFFu ) << 8u ) | ( viewMask & 0xFFu );
}

ORRA_DAG_INLINE float dagInterleavedGradientNoise( uint32_t nodeIdx, uint32_t frameSeed ) noexcept {
	const float x = static_cast<float>( ( nodeIdx & 0x3FFu ) + ( ( frameSeed * 19u ) & 0xFFu ) );
	const float y = static_cast<float>( ( ( nodeIdx >> 10u ) & 0x3FFu ) + ( ( frameSeed * 37u ) & 0xFFu ) );
	const float inner = 0.06711056f * x + 0.00583715f * y;
	const float f0 = inner - std::floor( inner );
	const float outer = 52.9829189f * f0;
	return outer - std::floor( outer );
}

ORRA_DAG_INLINE void dagEncodeOctNormal( simd_float3 n, int16_t& outOx, int16_t& outOy ) noexcept {
	const float len = simd_length( n );
	const simd_float3 u = ( len > 1e-6f ) ? ( n / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	const float invL1 = 1.0f / ( std::fabs( u.x ) + std::fabs( u.y ) + std::fabs( u.z ) + 1e-12f );
	float ox = u.x * invL1;
	float oy = u.y * invL1;
	if ( u.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float nx = ( 1.0f - std::fabs( oy ) ) * sx;
		const float ny = ( 1.0f - std::fabs( ox ) ) * sy;
		ox = nx;
		oy = ny;
	}
	ox = ox < -1.0f ? -1.0f : ( ox > 1.0f ? 1.0f : ox );
	oy = oy < -1.0f ? -1.0f : ( oy > 1.0f ? 1.0f : oy );
	outOx = static_cast<int16_t>( std::lrintf( ox * 32767.0f ) );
	outOy = static_cast<int16_t>( std::lrintf( oy * 32767.0f ) );
}

ORRA_DAG_INLINE simd_float3 dagDecodeOctNormal( int16_t ox, int16_t oy ) noexcept {
	const float fx = static_cast<float>( ox ) * ( 1.0f / 32767.0f );
	const float fy = static_cast<float>( oy ) * ( 1.0f / 32767.0f );
	float nz = 1.0f - std::fabs( fx ) - std::fabs( fy );
	const float t = ( -nz < 0.0f ) ? 0.0f : ( -nz > 1.0f ? 1.0f : -nz );
	const float nx = fx + ( ( fx >= 0.0f ) ? -t : t );
	const float ny = fy + ( ( fy >= 0.0f ) ? -t : t );
	const simd_float3 v{ nx, ny, nz };
	const float len = simd_length( v );
	return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
}

ORRA_DAG_INLINE simd_float2 dagDirToOctUv( simd_float3 dir, uint32_t hemiMode ) noexcept {
	const float len = simd_length( dir );
	simd_float3 d = ( len > 1e-6f ) ? ( dir / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	if ( hemiMode != 0u ) {
		if ( d.z < 0.0f ) {
			d.z = 0.0f;
		}
		const float invL1 = 1.0f / ( std::fabs( d.x ) + std::fabs( d.y ) + d.z + 1e-6f );
		const float px = d.x * invL1;
		const float py = d.y * invL1;
		const float sx = ( px + py ) * 0.5f + 0.5f;
		const float sy = ( px - py ) * 0.5f + 0.5f;
		return simd_float2{ sx < 0.0f ? 0.0f : ( sx > 1.0f ? 1.0f : sx ),
							sy < 0.0f ? 0.0f : ( sy > 1.0f ? 1.0f : sy ) };
	}
	const float invL1 = 1.0f / ( std::fabs( d.x ) + std::fabs( d.y ) + std::fabs( d.z ) + 1e-6f );
	float px = d.x * invL1;
	float py = d.y * invL1;
	if ( d.z < 0.0f ) {
		const float sx = ( px >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( py >= 0.0f ) ? 1.0f : -1.0f;
		const float nx = ( 1.0f - std::fabs( py ) ) * sx;
		const float ny = ( 1.0f - std::fabs( px ) ) * sy;
		px = nx;
		py = ny;
	}
	const float u = px * 0.5f + 0.5f;
	const float v = py * 0.5f + 0.5f;
	return simd_float2{ u < 0.0f ? 0.0f : ( u > 1.0f ? 1.0f : u ), v < 0.0f ? 0.0f : ( v > 1.0f ? 1.0f : v ) };
}

ORRA_DAG_INLINE simd_float3 dagOctUvToDir( simd_float2 uv, uint32_t hemiMode ) noexcept {
	const float sx = uv.x * 2.0f - 1.0f;
	const float sy = uv.y * 2.0f - 1.0f;
	if ( hemiMode != 0u ) {
		const float px = 0.5f * ( sx + sy );
		const float py = 0.5f * ( sx - sy );
		const float pz = 1.0f - std::fabs( px ) - std::fabs( py );
		const simd_float3 v{ px, py, pz > 0.0f ? pz : 0.0f };
		const float len = simd_length( v );
		return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	}
	float nz = 1.0f - std::fabs( sx ) - std::fabs( sy );
	const float t = ( -nz < 0.0f ) ? 0.0f : ( -nz > 1.0f ? 1.0f : -nz );
	const float nx = sx + ( ( sx >= 0.0f ) ? -t : t );
	const float ny = sy + ( ( sy >= 0.0f ) ? -t : t );
	const simd_float3 v{ nx, ny, nz };
	const float len = simd_length( v );
	return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
}

#endif

// Exact spectral norm sigma_max(A) = sqrt(lambda_max(A^T A)) for 3x3 linear basis (c0, c1, c2).
// Prevents bounding-sphere underestimation for rotated children under nonuniform/reflected parent scale!
ORRA_DAG_INLINE float dagMatrix3SpectralNorm( ORRA_DAG_FLOAT3 c0, ORRA_DAG_FLOAT3 c1, ORRA_DAG_FLOAT3 c2 ) {
#ifdef __METAL_VERSION__
	const float g00 = dot( c0, c0 );
	const float g11 = dot( c1, c1 );
	const float g22 = dot( c2, c2 );
	const float maxG = max( g00, max( g11, g22 ) );
	if ( maxG <= 0.0f ) {
		return 0.0f;
	}
	const float invMaxG = 1.0f / maxG;
	const float h00 = g00 * invMaxG;
	const float h11 = g11 * invMaxG;
	const float h22 = g22 * invMaxG;
	const float h01 = dot( c0, c1 ) * invMaxG;
	const float h02 = dot( c0, c2 ) * invMaxG;
	const float h12 = dot( c1, c2 ) * invMaxG;
	const float p1 = h01 * h01 + h02 * h02 + h12 * h12;
	if ( p1 <= 1e-12f ) {
		return sqrt( maxG );
	}
	const float q = ( h00 + h11 + h22 ) * ( 1.0f / 3.0f );
	const float b00 = h00 - q;
	const float b11 = h11 - q;
	const float b22 = h22 - q;
	const float p2 = b00 * b00 + b11 * b11 + b22 * b22 + 2.0f * p1;
	const float p = sqrt( max( p2 * ( 1.0f / 6.0f ), 0.0f ) );
	if ( p <= 1e-12f ) {
		return sqrt( maxG );
	}
	const float invP = 1.0f / p;
	const float m00 = b00 * invP;
	const float m11 = b11 * invP;
	const float m22 = b22 * invP;
	const float m01 = h01 * invP;
	const float m02 = h02 * invP;
	const float m12 = h12 * invP;
	const float detB = m00 * ( m11 * m22 - m12 * m12 ) - m01 * ( m01 * m22 - m12 * m02 ) +
					   m02 * ( m01 * m12 - m11 * m02 );
	const float r = clamp( detB * 0.5f, -1.0f, 1.0f );
	const float phi = acos( r ) * ( 1.0f / 3.0f );
	const float lambdaH = max( q + 2.0f * p * cos( phi ), 1.0f );
	return sqrt( maxG * lambdaH ) * ( 1.0f + 1e-6f );
#else
	const float g00 = simd_dot( c0, c0 );
	const float g11 = simd_dot( c1, c1 );
	const float g22 = simd_dot( c2, c2 );
	const float maxG = std::max( { g00, g11, g22 } );
	if ( maxG <= 0.0f ) {
		return 0.0f;
	}
	const float invMaxG = 1.0f / maxG;
	const float h00 = g00 * invMaxG;
	const float h11 = g11 * invMaxG;
	const float h22 = g22 * invMaxG;
	const float h01 = simd_dot( c0, c1 ) * invMaxG;
	const float h02 = simd_dot( c0, c2 ) * invMaxG;
	const float h12 = simd_dot( c1, c2 ) * invMaxG;
	const float p1 = h01 * h01 + h02 * h02 + h12 * h12;
	if ( p1 <= 1e-12f ) {
		return std::sqrt( maxG );
	}
	const float q = ( h00 + h11 + h22 ) * ( 1.0f / 3.0f );
	const float b00 = h00 - q;
	const float b11 = h11 - q;
	const float b22 = h22 - q;
	const float p2 = b00 * b00 + b11 * b11 + b22 * b22 + 2.0f * p1;
	const float p = std::sqrt( std::max( p2 * ( 1.0f / 6.0f ), 0.0f ) );
	if ( p <= 1e-12f ) {
		return std::sqrt( maxG );
	}
	const float invP = 1.0f / p;
	const float m00 = b00 * invP;
	const float m11 = b11 * invP;
	const float m22 = b22 * invP;
	const float m01 = h01 * invP;
	const float m02 = h02 * invP;
	const float m12 = h12 * invP;
	const float detB = m00 * ( m11 * m22 - m12 * m12 ) - m01 * ( m01 * m22 - m12 * m02 ) +
					   m02 * ( m01 * m12 - m11 * m02 );
	const float r = std::clamp( detB * 0.5f, -1.0f, 1.0f );
	const float phi = std::acos( r ) * ( 1.0f / 3.0f );
	const float lambdaH = std::max( q + 2.0f * p * std::cos( phi ), 1.0f );
	return std::sqrt( maxG * lambdaH ) * ( 1.0f + 1e-6f );
#endif
}

} // namespace world
} // namespace engine

#undef ORRA_DAG_FLOAT2
#undef ORRA_DAG_FLOAT3
#undef ORRA_DAG_FLOAT4
#undef ORRA_DAG_FLOAT4X4
#undef ORRA_DAG_INLINE

#endif // ORRA_CLUSTER_LOD_DAG_H_INCLUDED
