#pragma once
#ifndef ORRA_BINDLESS_RESIDENCY_AND_VISBUFFER_H_INCLUDED
#define ORRA_BINDLESS_RESIDENCY_AND_VISBUFFER_H_INCLUDED

// ============================================================================
// Bindless Residency (Metal 3.2 MTLResidencySet) & Hybrid 64-bit Visibility
// Buffer (SW Compute Rasterizer + Metal 3.1 Object/Mesh + TBDR Material Tiles)
//
// Shared C++20 / Metal 3.1-3.2 POD ABI & Exact Analytical Math Helpers.
//
// Coordinate & depth conventions (exact OrraMetal parity):
//   - Right-handed Z-up (+Z up, +X forward, centimetre units: 100 cm = 1 m)
//   - Reversed-Z clip depth in Metal NDC [0, 1]: near = 1.0, far = 0.0
//   - Screen UV: u = 0.5 + 0.5 * ndc.x, v = 0.5 - 0.5 * ndc.y (top-left origin)
//   - 64-bit VisBuffer Key:
//       [63:32] Reversed-Z IEEE-754 float bits (strictly monotonic for z >= 0)
//       [31:12] clusterId (20 bits, up to 1,048,575 clusters)
//       [11: 0] triId     (12 bits, up to 4,095 triangles per cluster)
//     -> Single lock-free 64-bit atomic_max resolves depth + visibility!
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VB_UINT2 uint2
#define ORRA_VB_FLOAT2 float2
#define ORRA_VB_FLOAT3 float3
#define ORRA_VB_FLOAT4 float4
#define ORRA_VB_FLOAT4X4 float4x4
#define ORRA_VB_INLINE inline
#define ORRA_VB_UNIFORM_REF constant VisBufferUniforms&
#else
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_VB_UINT2 simd_uint2
#define ORRA_VB_FLOAT2 simd_float2
#define ORRA_VB_FLOAT3 simd_float3
#define ORRA_VB_FLOAT4 simd_float4
#define ORRA_VB_FLOAT4X4 simd_float4x4
#define ORRA_VB_INLINE inline
#define ORRA_VB_UNIFORM_REF const VisBufferUniforms&
#endif

namespace engine {
namespace render {
namespace frontier {

// ============================================================================
// ABI Bitfield Constants & Enumerations
// ============================================================================

enum BindlessResourceKind : uint8_t {
	kBindlessKindInvalid = 0u,
	kBindlessKindBuffer = 1u,
	kBindlessKindTexture2D = 2u,
	kBindlessKindTexture3D = 3u,
	kBindlessKindSampler = 4u,
	kBindlessKindTlas = 5u,
};

enum BindlessResourceFlag : uint8_t {
	kBindlessFlagNone = 0u,
	kBindlessFlagReadOnly = 1u << 0u,
	kBindlessFlagWriteable = 1u << 1u,
	kBindlessFlagResident = 1u << 2u,
	kBindlessFlagHeapBacked = 1u << 3u,
};

enum BindlessBitLayout : uint32_t {
	kBindlessIndexBits = 24u,
	kBindlessIndexMask = 0x00FFFFFFu,
	kBindlessGenShift = 24u,
	kBindlessGenMask = 0x00FFFFFFu,
	kBindlessKindShift = 48u,
	kBindlessKindMask = 0xFFu,
	kBindlessFlagsShift = 56u,
	kBindlessFlagsMask = 0xFFu,
};

enum VisBufferBitLayout : uint32_t {
	kVisTriIdBits = 12u,
	kVisTriIdMask = 0x00000FFFu,
	kVisClusterIdBits = 20u,
	kVisClusterIdMask = 0x000FFFFFu,
	kVisMaxHiZMipLevels = 16u,
	kVisMeshletMaxVerts = 64u,
	kVisMeshletMaxTris = 126u,
};

enum VisBufferMeshletFlag : uint32_t {
	kVisMeshletFlagNone = 0u,
	kVisMeshletFlagTwoSided = 1u << 0u,
	kVisMeshletFlagAlphaMasked = 1u << 1u,
	kVisMeshletFlagForceSwRaster = 1u << 2u,
	kVisMeshletFlagForceHwMesh = 1u << 3u,
};

enum VisBufferUniformFlag : uint32_t {
	kVisFlagNone = 0u,
	kVisFlagEnableFrustumCull = 1u << 0u,
	kVisFlagEnableHiZCull = 1u << 1u,
	kVisFlagEnableConeCull = 1u << 2u,
	kVisFlagEnableSubPixelCull = 1u << 3u,
	kVisFlagEnableSwRaster = 1u << 4u,
	kVisFlagEnableHwMeshShader = 1u << 5u,
	kVisFlagPrevHiZValid = 1u << 6u,
	kVisFlagHasAlbedoTexArray = 1u << 7u,
	kVisFlagHasInstanceTable = 1u << 8u,
	kVisFlagDefault = kVisFlagEnableFrustumCull | kVisFlagEnableHiZCull | kVisFlagEnableConeCull |
					  kVisFlagEnableSubPixelCull | kVisFlagEnableSwRaster | kVisFlagEnableHwMeshShader,
};

enum VisBufferMaterialFlag : uint32_t {
	kVisMatFlagNone = 0u,
	kVisMatFlagHasAlbedoTex = 1u << 0u,
	kVisMatFlagTwoSided = 1u << 1u,
};

enum VisBufferInstanceFlag : uint32_t {
	kVisInstFlagNone = 0u,
	kVisInstFlagActive = 1u << 0u,
	kVisInstFlagNoCastShadow = 1u << 1u,
};

#ifdef __METAL_VERSION__
constant float kVisCmToMeters = 0.01f;
#else
inline constexpr float kVisCmToMeters = 0.01f;
#endif

enum VisBufferRouteKind : uint32_t {
	kVisRouteCulledFrustum = 0u,
	kVisRouteCulledCone = 1u,
	kVisRouteCulledSubPixel = 2u,
	kVisRouteCulledHiZ = 3u,
	kVisRouteSwRaster = 4u,
	kVisRouteHwMeshShader = 5u,
};

// ============================================================================
// Exact Shared GPU / CPU POD Structures
// ============================================================================

// 8-Byte Generation-Stamped Bindless Handle (zero ABA dangling-handle bugs).
// Layout: [0..23] index | [24..47] generation | [48..55] kind | [56..63] flags.
struct BindlessHandle {
	uint64_t packed;
};
static_assert( sizeof( BindlessHandle ) == 8, "BindlessHandle ABI must be exactly 8 bytes" );

// 32-Byte Unified GPU Bindless Resource Descriptor Table Entry.
struct alignas( 8 ) BindlessResourceEntryGpu {
	uint64_t gpuAddressOrTexId;
	uint64_t sizeBytes;
	uint32_t kind;
	uint32_t generation;
	uint32_t formatOrStride;
	uint32_t flags;
};
static_assert( sizeof( BindlessResourceEntryGpu ) == 32,
			   "BindlessResourceEntryGpu ABI must be exactly 32 bytes" );

// 64-Byte Visibility Buffer Meshlet Descriptor (<= 64 verts, <= 126 tris).
struct alignas( 16 ) VisBufferMeshletGpu {
	ORRA_VB_FLOAT4 boundSphere; // xyz = bounding sphere center (cm), w = radius (cm)
	ORRA_VB_FLOAT4 normalCone;	// xyz = unit cone axis, w = sin(halfAngle) cutoff (>= 1.0 disables)
	uint32_t vertexOffset;		// base vertex index in VisBufferVertexGpu buffer
	uint32_t primOffset;		// base byte offset in uint8_t local index buffer (3 bytes / triangle)
	uint32_t vertexCount;		// <= 64
	uint32_t triCount;			// <= 126
	uint32_t materialId;		// material table slot
	uint32_t clusterId;			// 20-bit cluster ID stamped into VisBuffer [31:12]
	float lodErrorPx;			// screen-space geometric error metric (px)
	uint32_t flags;				// VisBufferMeshletFlag bitmask
};
static_assert( sizeof( VisBufferMeshletGpu ) == 64, "VisBufferMeshletGpu ABI must be exactly 64 bytes" );

// 32-Byte Atomic GPU Cull / Route / Rasterization Telemetry Counters.
struct VisBufferDrawRouteCounters {
	uint32_t totalMeshlets;
	uint32_t frustumCulled;
	uint32_t hizCulled;
	uint32_t coneCulled;
	uint32_t swRasterMeshlets;
	uint32_t hwMeshShaderMeshlets;
	uint32_t swTrianglesRasterized;
	uint32_t visiblePixels;
};
static_assert( sizeof( VisBufferDrawRouteCounters ) == 32,
			   "VisBufferDrawRouteCounters ABI must be exactly 32 bytes" );

// 16-Byte TBDR Material-Tile Classification Bin.
struct MaterialTileBinGpu {
	uint32_t tileX;
	uint32_t tileY;
	uint32_t materialId;
	uint32_t pixelMaskOrCount;
};
static_assert( sizeof( MaterialTileBinGpu ) == 16, "MaterialTileBinGpu ABI must be exactly 16 bytes" );

// 384-Byte Per-Pass Visibility Buffer Uniforms (exact 3 x 128B Apple Silicon cache lines).
// Holds viewProj (64B), prevViewProj (64B), invViewProj (64B), frustumPlanes[6] (96B),
// cameraPos (16B), viewport/Hi-Z dimensions, routing thresholds, and passIndex (0=main, 1=post).
struct alignas( 16 ) VisBufferUniforms {
	ORRA_VB_FLOAT4X4 viewProj;
	ORRA_VB_FLOAT4X4 prevViewProj;
	ORRA_VB_FLOAT4X4 invViewProj;
	ORRA_VB_FLOAT4 frustumPlanes[6];
	ORRA_VB_FLOAT4 cameraPos; // xyz = camera world pos (cm), w = nearPlaneCm
	ORRA_VB_UINT2 viewportDims;
	ORRA_VB_UINT2 hiZDims;
	float swRasterMaxTriAreaPx2;
	float subpixelCullThresholdPx;
	float hiZDepthBias;
	uint32_t clusterCount;
	uint32_t hizMipCount;
	uint32_t passIndex; // 0 = main pass from prev Hi-Z, 1 = post-pass for disoccluded meshlets
	uint32_t tileSizePx;
	uint32_t flags;
	uint32_t maxSwMeshlets;
	uint32_t maxHwMeshlets;
	uint32_t maxTileBins;
	uint32_t maxMaterialSlots;
	uint32_t tilesX;
	uint32_t tilesY;
	uint32_t frameIndex;
	uint32_t pad0;
};
static_assert( sizeof( VisBufferUniforms ) == 384, "VisBufferUniforms ABI must be exactly 384 bytes" );
static_assert( alignof( VisBufferUniforms ) == 16, "VisBufferUniforms must be 16-byte aligned" );

// 32-Byte Compact Meshlet Vertex (alignas(16), 4 vertices per 128B cache line).
struct alignas( 16 ) VisBufferVertexGpu {
	ORRA_VB_FLOAT4 posU;	// xyz = position (cm), w = uv.x
	ORRA_VB_FLOAT4 normalV; // xyz = unit normal, w = uv.y
};
static_assert( sizeof( VisBufferVertexGpu ) == 32, "VisBufferVertexGpu ABI must be exactly 32 bytes" );

// 32-Byte Deferred VisBuffer Material Record.
struct alignas( 16 ) VisBufferMaterialGpu {
	ORRA_VB_FLOAT4 baseColorRoughness; // rgb = linear base albedo, w = roughness [0.04..1.0]
	float metallic;
	float uvScale;
	uint32_t bindlessTextureIndex;
	uint32_t flags;
};
static_assert( sizeof( VisBufferMaterialGpu ) == 32, "VisBufferMaterialGpu ABI must be exactly 32 bytes" );

// 144-Byte Per-Instance Transform & Material Override Record (supports shared meshes across distinct entities).
struct alignas( 16 ) VisBufferInstanceGpu {
	ORRA_VB_FLOAT4X4 worldFromLocal;	 // 64 B: current frame local -> world (cm)
	ORRA_VB_FLOAT4X4 prevWorldFromLocal; // 64 B: previous frame local -> world (cm) for motion vectors
	uint32_t materialSlotOverride;		 // 0xFFFFFFFFu = inherit meshlet materialId
	uint32_t flags;						 // VisBufferInstanceFlag bitmask
	uint32_t entityId;					 // caller-assigned entity/proxy identifier
	uint32_t pad0;
};
static_assert( sizeof( VisBufferInstanceGpu ) == 144, "VisBufferInstanceGpu ABI must be exactly 144 bytes" );
static_assert( alignof( VisBufferInstanceGpu ) == 16, "VisBufferInstanceGpu must be 16-byte aligned" );

// 12-Byte Indirect Dispatch Arguments matching MTLDispatchThreadgroupsIndirectArguments.
struct VisBufferDispatchArgsGpu {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( VisBufferDispatchArgsGpu ) == 12,
			   "VisBufferDispatchArgsGpu ABI must be exactly 12 bytes" );

// 16-Byte Active Pass Queue Slice (separates Pass 0 main & Pass 1 disoccluded ranges).
struct VisActiveRangeGpu {
	uint32_t swBase;
	uint32_t swCount;
	uint32_t hwBase;
	uint32_t hwCount;
};
static_assert( sizeof( VisActiveRangeGpu ) == 16, "VisActiveRangeGpu ABI must be exactly 16 bytes" );

// 16-Byte Explicit Atomic Overflow Counters (zero silent queue or tile-bin drops!).
struct VisBufferOverflowCounters {
	uint32_t tileBinOverflowCount;
	uint32_t postPassOverflowCount;
	uint32_t swMeshletOverflowCount;
	uint32_t hwMeshletOverflowCount;
};
static_assert( sizeof( VisBufferOverflowCounters ) == 16,
			   "VisBufferOverflowCounters ABI must be exactly 16 bytes" );

// 8-Byte Private GPU Queue Write Cursors (isolates Pass-0 cap from Pass-1 rescued headroom).
struct VisQueueCursorsGpu {
	uint32_t swQueueCount;
	uint32_t hwQueueCount;
};
static_assert( sizeof( VisQueueCursorsGpu ) == 8, "VisQueueCursorsGpu ABI must be exactly 8 bytes" );

// Exact ABI v2 mirrors of GpuScene.h records so BindlessResidencyAndVisBuffer.metal binds
// canonical scene-owned instances, materials, and culled cluster remaps directly on the GPU!
struct alignas( 16 ) VisSceneInstanceAbi {
	ORRA_VB_FLOAT4X4 worldFromLocal;
	ORRA_VB_FLOAT4X4 prevWorldFromLocal;
	ORRA_VB_FLOAT4 localBoundSphere;
	ORRA_VB_FLOAT4 worldBoundSphere;
	ORRA_VB_FLOAT4 localBoundExtent;
	ORRA_VB_FLOAT4 worldBoundExtent;
	uint32_t meshBatchId;
	uint32_t materialSlotId;
	uint32_t entityIndex;
	uint32_t entityGeneration;
	uint32_t flags;
	uint32_t blasHandle;
	uint32_t rayMask;
	uint32_t customDataOffset;
	uint32_t clusterDagRootNode;
	uint32_t clusterDagRootCount;
	uint32_t motionEpoch;
	uint32_t dirtyRevision;
	uint32_t lodGroupId;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( VisSceneInstanceAbi ) == 256, "VisSceneInstanceAbi must match 256-byte GpuInstanceRecord" );

struct alignas( 16 ) VisSceneMaterialAbi {
	ORRA_VB_FLOAT4 baseColorFactor;
	ORRA_VB_FLOAT4 emissiveRoughness;
	uint32_t materialId;
	uint32_t surfaceDomain;
	uint32_t flags;
	uint32_t textureBindlessBase;
	float metallic;
	float alphaCutoff;
	float displacementScaleCm;
	uint32_t pad0;
};
static_assert( sizeof( VisSceneMaterialAbi ) == 64, "VisSceneMaterialAbi must match 64-byte GpuMaterialSlotRecord" );

struct alignas( 16 ) VisSceneClusterRemapAbi {
	uint32_t instanceIndex;
	uint32_t clusterNodeId;
	uint32_t meshletId;
	uint32_t materialSlotId;
	uint32_t customDataOffset;
	uint32_t meshBatchId;
	uint32_t drawFlags;
	uint32_t entityGeneration;
};
static_assert( sizeof( VisSceneClusterRemapAbi ) == 32,
			   "VisSceneClusterRemapAbi must match 32-byte GpuInstanceClusterRemap" );

struct alignas( 16 ) VisSceneTableBindUniforms {
	uint32_t sceneInstanceCount;
	uint32_t sceneMaterialCount;
	uint32_t clusterCount;
	uint32_t remapEntryLimit;
	uint32_t hasSceneInstances;
	uint32_t hasSceneMaterials;
	uint32_t hasSceneRemap;
	uint32_t hasSceneCounters;
};
static_assert( sizeof( VisSceneTableBindUniforms ) == 32, "VisSceneTableBindUniforms must be 32 bytes" );

struct alignas( 16 ) VisShadowDepthUniforms {
	ORRA_VB_FLOAT4X4 shadowViewProj;
	uint32_t clusterCount;
	uint32_t maxTrisPerMeshlet;
	uint32_t hasInstanceTable;
	uint32_t reserved0;
};
static_assert( sizeof( VisShadowDepthUniforms ) == 80, "VisShadowDepthUniforms must be 80 bytes" );

// ============================================================================
// Portable Math Primitives (C++20 <-> Metal 3.1 Bit-Exact Parity)
// ============================================================================

namespace detail {

#ifdef __METAL_VERSION__

ORRA_VB_INLINE float vbMin( float a, float b ) {
	return min( a, b );
}
ORRA_VB_INLINE float vbMax( float a, float b ) {
	return max( a, b );
}
ORRA_VB_INLINE float vbAbs( float a ) {
	return abs( a );
}
ORRA_VB_INLINE float vbClamp( float x, float lo, float hi ) {
	return clamp( x, lo, hi );
}
ORRA_VB_INLINE float vbSqrt( float x ) {
	return sqrt( x );
}
ORRA_VB_INLINE float vbSin( float x ) {
	return sin( x );
}
ORRA_VB_INLINE float vbDot2( float2 a, float2 b ) {
	return dot( a, b );
}
ORRA_VB_INLINE float vbDot3( float3 a, float3 b ) {
	return dot( a, b );
}
ORRA_VB_INLINE float vbLen2( float2 v ) {
	return length( v );
}
ORRA_VB_INLINE float vbLen3( float3 v ) {
	return length( v );
}
ORRA_VB_INLINE float3 vbSafeNormalize( float3 v ) {
	const float lenSq = dot( v, v );
	return ( lenSq > 1e-12f ) ? ( v * rsqrt( lenSq ) ) : float3( 0.0f, 0.0f, 1.0f );
}
ORRA_VB_INLINE float2 vbMake2( float x, float y ) {
	return float2( x, y );
}
ORRA_VB_INLINE float3 vbMake3( float x, float y, float z ) {
	return float3( x, y, z );
}
ORRA_VB_INLINE float4 vbMake4( float x, float y, float z, float w ) {
	return float4( x, y, z, w );
}
ORRA_VB_INLINE float4 vbMulMat4( float4x4 m, float4 v ) {
	return m * v;
}
ORRA_VB_INLINE float4 vbMatCol( float4x4 m, uint32_t col ) {
	return m[col];
}
ORRA_VB_INLINE float2 vbMin2( float2 a, float2 b ) {
	return min( a, b );
}
ORRA_VB_INLINE float2 vbMax2( float2 a, float2 b ) {
	return max( a, b );
}
ORRA_VB_INLINE float2 vbClamp2( float2 x, float2 lo, float2 hi ) {
	return clamp( x, lo, hi );
}

#else

ORRA_VB_INLINE float vbMin( float a, float b ) noexcept {
	return a < b ? a : b;
}
ORRA_VB_INLINE float vbMax( float a, float b ) noexcept {
	return a > b ? a : b;
}
ORRA_VB_INLINE float vbAbs( float a ) noexcept {
	return std::fabs( a );
}
ORRA_VB_INLINE float vbClamp( float x, float lo, float hi ) noexcept {
	return x < lo ? lo : ( x > hi ? hi : x );
}
ORRA_VB_INLINE float vbSqrt( float x ) noexcept {
	return std::sqrt( x );
}
ORRA_VB_INLINE float vbSin( float x ) noexcept {
	return std::sin( x );
}
ORRA_VB_INLINE float vbDot2( simd_float2 a, simd_float2 b ) noexcept {
	return simd_dot( a, b );
}
ORRA_VB_INLINE float vbDot3( simd_float3 a, simd_float3 b ) noexcept {
	return simd_dot( a, b );
}
ORRA_VB_INLINE float vbLen2( simd_float2 v ) noexcept {
	return simd_length( v );
}
ORRA_VB_INLINE float vbLen3( simd_float3 v ) noexcept {
	return simd_length( v );
}
ORRA_VB_INLINE simd_float3 vbSafeNormalize( simd_float3 v ) noexcept {
	const float lenSq = simd_dot( v, v );
	return ( lenSq > 1e-12f ) ? ( v * ( 1.0f / std::sqrt( lenSq ) ) ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
}
ORRA_VB_INLINE simd_float2 vbMake2( float x, float y ) noexcept {
	return simd_make_float2( x, y );
}
ORRA_VB_INLINE simd_float3 vbMake3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}
ORRA_VB_INLINE simd_float4 vbMake4( float x, float y, float z, float w ) noexcept {
	return simd_make_float4( x, y, z, w );
}
ORRA_VB_INLINE simd_float4 vbMulMat4( simd_float4x4 m, simd_float4 v ) noexcept {
	return simd_mul( m, v );
}
ORRA_VB_INLINE simd_float4 vbMatCol( simd_float4x4 m, uint32_t col ) noexcept {
	return m.columns[col];
}
ORRA_VB_INLINE simd_float2 vbMin2( simd_float2 a, simd_float2 b ) noexcept {
	return simd_min( a, b );
}
ORRA_VB_INLINE simd_float2 vbMax2( simd_float2 a, simd_float2 b ) noexcept {
	return simd_max( a, b );
}
ORRA_VB_INLINE simd_float2 vbClamp2( simd_float2 x, simd_float2 lo, simd_float2 hi ) noexcept {
	return simd_clamp( x, lo, hi );
}

#endif

} // namespace detail

// ============================================================================
// BindlessHandle Packing / Unpacking Helpers
// ============================================================================

ORRA_VB_INLINE BindlessHandle bindlessNullHandle() {
	BindlessHandle h;
	h.packed = 0ull;
	return h;
}

ORRA_VB_INLINE BindlessHandle bindlessPackHandle( uint32_t index, uint32_t generation, uint8_t kind,
												  uint8_t flags ) {
	BindlessHandle h;
	h.packed = ( static_cast<uint64_t>( index & kBindlessIndexMask ) ) |
			   ( static_cast<uint64_t>( generation & kBindlessGenMask ) << kBindlessGenShift ) |
			   ( static_cast<uint64_t>( kind ) << kBindlessKindShift ) |
			   ( static_cast<uint64_t>( flags ) << kBindlessFlagsShift );
	return h;
}

ORRA_VB_INLINE uint32_t bindlessHandleIndex( BindlessHandle h ) {
	return static_cast<uint32_t>( h.packed & static_cast<uint64_t>( kBindlessIndexMask ) );
}

ORRA_VB_INLINE uint32_t bindlessHandleGeneration( BindlessHandle h ) {
	return static_cast<uint32_t>( ( h.packed >> kBindlessGenShift ) &
								  static_cast<uint64_t>( kBindlessGenMask ) );
}

ORRA_VB_INLINE uint8_t bindlessHandleKind( BindlessHandle h ) {
	return static_cast<uint8_t>( ( h.packed >> kBindlessKindShift ) &
								 static_cast<uint64_t>( kBindlessKindMask ) );
}

ORRA_VB_INLINE uint8_t bindlessHandleFlags( BindlessHandle h ) {
	return static_cast<uint8_t>( ( h.packed >> kBindlessFlagsShift ) &
								 static_cast<uint64_t>( kBindlessFlagsMask ) );
}

ORRA_VB_INLINE bool bindlessHandleIsValid( BindlessHandle h ) {
	return bindlessHandleGeneration( h ) != 0u && bindlessHandleKind( h ) != kBindlessKindInvalid;
}

// ============================================================================
// 64-bit Reversed-Z Visibility Buffer Key Packing (Lock-Free atomic_max!)
// ============================================================================

ORRA_VB_INLINE uint64_t visEmptyKey() {
	return 0ull;
}

ORRA_VB_INLINE uint32_t visFloatToBits( float f ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( f );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &f, sizeof( bits ) );
	return bits;
#endif
}

ORRA_VB_INLINE float visBitsToFloat( uint32_t bits ) {
#ifdef __METAL_VERSION__
	return as_type<float>( bits );
#else
	float f = 0.0f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
#endif
}

ORRA_VB_INLINE uint32_t visPackClusterTri( uint32_t clusterId, uint32_t triId ) {
	return ( ( clusterId & kVisClusterIdMask ) << kVisTriIdBits ) | ( triId & kVisTriIdMask );
}

// Packs Reversed-Z float depth [0, 1] into upper 32 bits (strictly monotonic for >= 0)
// and (clusterId [20b] | triId [12b]) into lower 32 bits.
// Returns 0ull (empty) if depth <= 0 or NaN.
ORRA_VB_INLINE uint64_t visPackKey( float reversedZ, uint32_t clusterId, uint32_t triId ) {
	const float clampedZ = ( reversedZ > 0.0f ) ? ( ( reversedZ < 1.0f ) ? reversedZ : 1.0f ) : 0.0f;
	const uint32_t depthBits = visFloatToBits( clampedZ );
	if ( depthBits == 0u ) {
		return 0ull;
	}
	const uint32_t payload = visPackClusterTri( clusterId, triId );
	return ( static_cast<uint64_t>( depthBits ) << 32u ) | static_cast<uint64_t>( payload );
}

ORRA_VB_INLINE bool visKeyIsValid( uint64_t key ) {
	return ( key >> 32u ) != 0ull;
}

ORRA_VB_INLINE float visUnpackDepth( uint64_t key ) {
	return visBitsToFloat( static_cast<uint32_t>( key >> 32u ) );
}

ORRA_VB_INLINE uint32_t visUnpackClusterId( uint64_t key ) {
	return ( static_cast<uint32_t>( key ) >> kVisTriIdBits ) & kVisClusterIdMask;
}

ORRA_VB_INLINE uint32_t visUnpackTriId( uint64_t key ) {
	return static_cast<uint32_t>( key ) & kVisTriIdMask;
}

// ============================================================================
// Analytical Perspective-Correct Barycentrics & Exact Screen-Space ddx / ddy
//
// Zero 2x2 quad helper lanes, zero G-Buffer bandwidth, zero seam explosions!
// Reconstructs perspective-correct barycentrics lambda = (l0, l1, l2) and their
// exact analytical partial derivatives d(lambda)/dx and d(lambda)/dy directly
// from clip-space vertices (c0, c1, c2) and pixel center (px.x+0.5, px.y+0.5).
// ============================================================================

struct VisBarycentrics {
	ORRA_VB_FLOAT3 lambda; // perspective-correct barycentrics (sum == 1)
	ORRA_VB_FLOAT3 ddx;	   // exact d(lambda) / d(pixelX)
	ORRA_VB_FLOAT3 ddy;	   // exact d(lambda) / d(pixelY)
	float depth;		   // affine NDC Reversed-Z depth at pixel center
	uint32_t valid;		   // 1 if valid non-degenerate triangle, 0 otherwise
};

ORRA_VB_INLINE VisBarycentrics visComputePerspectiveBarycentrics( ORRA_VB_FLOAT4 c0, ORRA_VB_FLOAT4 c1,
																  ORRA_VB_FLOAT4 c2,
																  ORRA_VB_FLOAT2 pixelCenterPx,
																  ORRA_VB_FLOAT2 viewportSizePx ) {
	VisBarycentrics out;
	out.lambda = detail::vbMake3( 1.0f, 0.0f, 0.0f );
	out.ddx = detail::vbMake3( 0.0f, 0.0f, 0.0f );
	out.ddy = detail::vbMake3( 0.0f, 0.0f, 0.0f );
	out.depth = 0.0f;
	out.valid = 0u;

	if ( viewportSizePx.x <= 0.0f || viewportSizePx.y <= 0.0f ) {
		return out;
	}

	// Uniform projective scaling keeps all clip coordinates in [-1, 1] without dividing by
	// individual vertex w_i, preserving exact Olano & Greer (1997) 2D homogeneous rasterization
	// even when 1 or 2 vertices lie behind the near plane (w_i <= 0).
	const float m0 = detail::vbMax( detail::vbMax( detail::vbAbs( c0.x ), detail::vbAbs( c0.y ) ),
									detail::vbAbs( c0.w ) );
	const float m1 = detail::vbMax( detail::vbMax( detail::vbAbs( c1.x ), detail::vbAbs( c1.y ) ),
									detail::vbAbs( c1.w ) );
	const float m2 = detail::vbMax( detail::vbMax( detail::vbAbs( c2.x ), detail::vbAbs( c2.y ) ),
									detail::vbAbs( c2.w ) );
	const float maxCoord = detail::vbMax( detail::vbMax( m0, m1 ), m2 );
	if ( maxCoord < 1e-12f ) {
		return out;
	}
	const float invScale = 1.0f / maxCoord;
	const float x0 = c0.x * invScale;
	const float y0 = c0.y * invScale;
	const float z0 = c0.z * invScale;
	const float w0 = c0.w * invScale;
	const float x1 = c1.x * invScale;
	const float y1 = c1.y * invScale;
	const float z1 = c1.z * invScale;
	const float w1 = c1.w * invScale;
	const float x2 = c2.x * invScale;
	const float y2 = c2.y * invScale;
	const float z2 = c2.z * invScale;
	const float w2 = c2.w * invScale;

	// Rows of adj(M) for M = [c0.xyw, c1.xyw, c2.xyw]: homogeneous edge coefficients E_i = A_i*px + B_i*py + C_i.
	const float a0 = y1 * w2 - w1 * y2;
	const float b0 = w1 * x2 - x1 * w2;
	const float k0 = x1 * y2 - y1 * x2;

	const float a1 = y2 * w0 - w2 * y0;
	const float b1 = w2 * x0 - x2 * w0;
	const float k1 = x2 * y0 - y2 * x0;

	const float a2 = y0 * w1 - w0 * y1;
	const float b2 = w0 * x1 - x0 * w1;
	const float k2 = x0 * y1 - y0 * x1;

	const float detM = x0 * a0 + y0 * b0 + w0 * k0;
	if ( detail::vbAbs( detM ) < 1e-12f ) {
		return out;
	}

	// Pixel center -> Metal NDC: ndc.x in [-1, 1] left->right, ndc.y in [1, -1] top->bottom.
	const float invVpX = 1.0f / viewportSizePx.x;
	const float invVpY = 1.0f / viewportSizePx.y;
	const float px = ( 2.0f * pixelCenterPx.x * invVpX ) - 1.0f;
	const float py = 1.0f - ( 2.0f * pixelCenterPx.y * invVpY );

	const float e0 = a0 * px + b0 * py + k0;
	const float e1 = a1 * px + b1 * py + k1;
	const float e2 = a2 * px + b2 * py + k2;
	const float sumE = e0 + e1 + e2;
	if ( detail::vbAbs( sumE ) < 1e-12f ) {
		return out;
	}
	const float invSumE = 1.0f / sumE;

	// Perspective-correct barycentrics: lambda_i = E_i / (E_0 + E_1 + E_2).
	const float l0 = e0 * invSumE;
	const float l1 = e1 * invSumE;
	const float l2 = e2 * invSumE;

	// Interpolated clip w at this fragment must lie strictly in front of the camera (rejects all-behind triangles).
	const float wc = l0 * w0 + l1 * w1 + l2 * w2;
	if ( wc <= 1e-7f ) {
		return out;
	}
	const float zc = l0 * z0 + l1 * z1 + l2 * z2;

	// Exact screen-space partial derivatives via quotient rule: d(E_i / S) = (dE_i - lambda_i * dS) / S.
	const float dNdcX_dPx = 2.0f * invVpX;
	const float dNdcY_dPy = -2.0f * invVpY;

	const float de0_dx = a0 * dNdcX_dPx;
	const float de1_dx = a1 * dNdcX_dPx;
	const float de2_dx = a2 * dNdcX_dPx;
	const float dSum_dx = de0_dx + de1_dx + de2_dx;

	const float de0_dy = b0 * dNdcY_dPy;
	const float de1_dy = b1 * dNdcY_dPy;
	const float de2_dy = b2 * dNdcY_dPy;
	const float dSum_dy = de0_dy + de1_dy + de2_dy;

	out.lambda = detail::vbMake3( l0, l1, l2 );
	out.ddx = detail::vbMake3( ( de0_dx - l0 * dSum_dx ) * invSumE, ( de1_dx - l1 * dSum_dx ) * invSumE,
							   ( de2_dx - l2 * dSum_dx ) * invSumE );
	out.ddy = detail::vbMake3( ( de0_dy - l0 * dSum_dy ) * invSumE, ( de1_dy - l1 * dSum_dy ) * invSumE,
							   ( de2_dy - l2 * dSum_dy ) * invSumE );
	out.depth = zc / wc;
	out.valid = 1u;
	return out;
}

ORRA_VB_INLINE ORRA_VB_FLOAT2 visInterpolateFloat2( VisBarycentrics b, ORRA_VB_FLOAT2 a0, ORRA_VB_FLOAT2 a1,
													ORRA_VB_FLOAT2 a2 ) {
	return a0 * b.lambda.x + a1 * b.lambda.y + a2 * b.lambda.z;
}

ORRA_VB_INLINE ORRA_VB_FLOAT2 visInterpolateFloat2Ddx( VisBarycentrics b, ORRA_VB_FLOAT2 a0, ORRA_VB_FLOAT2 a1,
													   ORRA_VB_FLOAT2 a2 ) {
	return a0 * b.ddx.x + a1 * b.ddx.y + a2 * b.ddx.z;
}

ORRA_VB_INLINE ORRA_VB_FLOAT2 visInterpolateFloat2Ddy( VisBarycentrics b, ORRA_VB_FLOAT2 a0, ORRA_VB_FLOAT2 a1,
													   ORRA_VB_FLOAT2 a2 ) {
	return a0 * b.ddy.x + a1 * b.ddy.y + a2 * b.ddy.z;
}

ORRA_VB_INLINE ORRA_VB_FLOAT3 visInterpolateFloat3( VisBarycentrics b, ORRA_VB_FLOAT3 a0, ORRA_VB_FLOAT3 a1,
													ORRA_VB_FLOAT3 a2 ) {
	return a0 * b.lambda.x + a1 * b.lambda.y + a2 * b.lambda.z;
}

ORRA_VB_INLINE ORRA_VB_FLOAT3 visInterpolateFloat3Ddx( VisBarycentrics b, ORRA_VB_FLOAT3 a0, ORRA_VB_FLOAT3 a1,
													   ORRA_VB_FLOAT3 a2 ) {
	return a0 * b.ddx.x + a1 * b.ddx.y + a2 * b.ddx.z;
}

ORRA_VB_INLINE ORRA_VB_FLOAT3 visInterpolateFloat3Ddy( VisBarycentrics b, ORRA_VB_FLOAT3 a0, ORRA_VB_FLOAT3 a1,
													   ORRA_VB_FLOAT3 a2 ) {
	return a0 * b.ddy.x + a1 * b.ddy.y + a2 * b.ddy.z;
}

// ============================================================================
// Frustum, Normal-Cone, Screen-Space Projection & Hybrid SW/HW Router Helpers
// ============================================================================

struct VisProjectedRect {
	ORRA_VB_FLOAT2 uvMin;
	ORRA_VB_FLOAT2 uvMax;
	float maxZ; // closest Reversed-Z depth [0..1]
	uint32_t valid;
	uint32_t offScreen;
};

// Inward-facing 6-plane frustum test: dot(center, plane.xyz) + plane.w >= -radius.
ORRA_VB_INLINE bool visTestFrustumSphere( ORRA_VB_UNIFORM_REF u, ORRA_VB_FLOAT4 boundSphere ) {
	const ORRA_VB_FLOAT3 c = detail::vbMake3( boundSphere.x, boundSphere.y, boundSphere.z );
	const float negR = -boundSphere.w;
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const ORRA_VB_FLOAT4 pl = u.frustumPlanes[p];
		const float signedDist =
			detail::vbDot3( c, detail::vbMake3( pl.x, pl.y, pl.z ) ) + pl.w;
		if ( signedDist < negR ) {
			return false;
		}
	}
	return true;
}

// Conservative sphere-bound normal-cone backface culling test.
// Returns true if potentially front-facing (VISIBLE), false if provably 100% backfacing (CULLED).
ORRA_VB_INLINE bool visTestNormalConeVisible( ORRA_VB_FLOAT4 boundSphere, ORRA_VB_FLOAT4 normalCone,
											  ORRA_VB_FLOAT3 cameraPosCm, uint32_t meshletFlags ) {
	if ( ( meshletFlags & kVisMeshletFlagTwoSided ) != 0u || normalCone.w >= 1.0f ) {
		return true;
	}
	const ORRA_VB_FLOAT3 axis = detail::vbMake3( normalCone.x, normalCone.y, normalCone.z );
	if ( detail::vbDot3( axis, axis ) < 1e-6f ) {
		return true;
	}
	const ORRA_VB_FLOAT3 center = detail::vbMake3( boundSphere.x, boundSphere.y, boundSphere.z );
	const ORRA_VB_FLOAT3 toCenter = center - cameraPosCm;
	const float dist = detail::vbLen3( toCenter );
	const float radius = boundSphere.w;
	if ( dist <= radius ) {
		return true;
	}
	return detail::vbDot3( toCenter, axis ) <= ( dist * normalCone.w + radius );
}

// 1-Matmul + 7-Add tight AABB screen-space projection around a bounding sphere.
ORRA_VB_INLINE VisProjectedRect visProjectSphereToScreen( ORRA_VB_FLOAT4X4 vp, ORRA_VB_FLOAT4 boundSphere ) {
	VisProjectedRect rect;
	rect.uvMin = detail::vbMake2( 0.0f, 0.0f );
	rect.uvMax = detail::vbMake2( 0.0f, 0.0f );
	rect.maxZ = 0.0f;
	rect.valid = 1u;
	rect.offScreen = 0u;

	const float r = detail::vbMax( boundSphere.w, 1e-4f );
	const float span = 2.0f * r;
	const ORRA_VB_FLOAT4 c000 = detail::vbMulMat4(
		vp, detail::vbMake4( boundSphere.x - r, boundSphere.y - r, boundSphere.z - r, 1.0f ) );
	const ORRA_VB_FLOAT4 ex = detail::vbMatCol( vp, 0u ) * span;
	const ORRA_VB_FLOAT4 ey = detail::vbMatCol( vp, 1u ) * span;
	const ORRA_VB_FLOAT4 ez = detail::vbMatCol( vp, 2u ) * span;

	const ORRA_VB_FLOAT4 c100 = c000 + ex;
	const ORRA_VB_FLOAT4 c010 = c000 + ey;
	const ORRA_VB_FLOAT4 c110 = c100 + ey;
	const ORRA_VB_FLOAT4 c001 = c000 + ez;
	const ORRA_VB_FLOAT4 c101 = c100 + ez;
	const ORRA_VB_FLOAT4 c011 = c010 + ez;
	const ORRA_VB_FLOAT4 c111 = c110 + ez;

	const float minW = detail::vbMin(
		detail::vbMin( detail::vbMin( c000.w, c100.w ), detail::vbMin( c010.w, c110.w ) ),
		detail::vbMin( detail::vbMin( c001.w, c101.w ), detail::vbMin( c011.w, c111.w ) ) );
	const float maxZSubW = detail::vbMax(
		detail::vbMax( detail::vbMax( c000.z - c000.w, c100.z - c100.w ),
					   detail::vbMax( c010.z - c010.w, c110.z - c110.w ) ),
		detail::vbMax( detail::vbMax( c001.z - c001.w, c101.z - c101.w ),
					   detail::vbMax( c011.z - c011.w, c111.z - c111.w ) ) );
	if ( minW <= 1e-4f || maxZSubW >= 0.0f ) {
		rect.valid = 0u;
		return rect;
	}

	const float inv000 = 1.0f / c000.w;
	const float inv100 = 1.0f / c100.w;
	const float inv010 = 1.0f / c010.w;
	const float inv110 = 1.0f / c110.w;
	const float inv001 = 1.0f / c001.w;
	const float inv101 = 1.0f / c101.w;
	const float inv011 = 1.0f / c011.w;
	const float inv111 = 1.0f / c111.w;

	const ORRA_VB_FLOAT2 n000 = detail::vbMake2( c000.x * inv000, c000.y * inv000 );
	const ORRA_VB_FLOAT2 n100 = detail::vbMake2( c100.x * inv100, c100.y * inv100 );
	const ORRA_VB_FLOAT2 n010 = detail::vbMake2( c010.x * inv010, c010.y * inv010 );
	const ORRA_VB_FLOAT2 n110 = detail::vbMake2( c110.x * inv110, c110.y * inv110 );
	const ORRA_VB_FLOAT2 n001 = detail::vbMake2( c001.x * inv001, c001.y * inv001 );
	const ORRA_VB_FLOAT2 n101 = detail::vbMake2( c101.x * inv101, c101.y * inv101 );
	const ORRA_VB_FLOAT2 n011 = detail::vbMake2( c011.x * inv011, c011.y * inv011 );
	const ORRA_VB_FLOAT2 n111 = detail::vbMake2( c111.x * inv111, c111.y * inv111 );

	const ORRA_VB_FLOAT2 ndcMin = detail::vbMin2(
		detail::vbMin2( detail::vbMin2( n000, n100 ), detail::vbMin2( n010, n110 ) ),
		detail::vbMin2( detail::vbMin2( n001, n101 ), detail::vbMin2( n011, n111 ) ) );
	const ORRA_VB_FLOAT2 ndcMax = detail::vbMax2(
		detail::vbMax2( detail::vbMax2( n000, n100 ), detail::vbMax2( n010, n110 ) ),
		detail::vbMax2( detail::vbMax2( n001, n101 ), detail::vbMax2( n011, n111 ) ) );

	const float maxZ = detail::vbMax(
		detail::vbMax( detail::vbMax( c000.z * inv000, c100.z * inv100 ),
					   detail::vbMax( c010.z * inv010, c110.z * inv110 ) ),
		detail::vbMax( detail::vbMax( c001.z * inv001, c101.z * inv101 ),
					   detail::vbMax( c011.z * inv011, c111.z * inv111 ) ) );

	rect.uvMin = detail::vbMake2( 0.5f + 0.5f * ndcMin.x, 0.5f - 0.5f * ndcMax.y );
	rect.uvMax = detail::vbMake2( 0.5f + 0.5f * ndcMax.x, 0.5f - 0.5f * ndcMin.y );
	rect.maxZ = detail::vbClamp( maxZ, 0.0f, 1.0f );

	if ( rect.uvMax.x < 0.0f || rect.uvMin.x > 1.0f || rect.uvMax.y < 0.0f || rect.uvMin.y > 1.0f ) {
		rect.offScreen = 1u;
	}
	return rect;
}

// Estimates mean projected triangle area in square pixels and routes a visible meshlet
// to Compute Software Rasterizer (<= swRasterMaxTriAreaPx2) vs Metal 3.1 HW Mesh Shader.
ORRA_VB_INLINE float visEstimateProjectedTriAreaPx2( VisProjectedRect rect, ORRA_VB_FLOAT2 viewportDimsPx,
													 uint32_t triCount ) {
	if ( rect.valid == 0u ) {
		return 1e9f; // Near-plane straddling meshlets always use HW clipping!
	}
	const ORRA_VB_FLOAT2 uvLo =
		detail::vbClamp2( rect.uvMin, detail::vbMake2( 0.0f, 0.0f ), detail::vbMake2( 1.0f, 1.0f ) );
	const ORRA_VB_FLOAT2 uvHi =
		detail::vbClamp2( rect.uvMax, detail::vbMake2( 0.0f, 0.0f ), detail::vbMake2( 1.0f, 1.0f ) );
	const ORRA_VB_FLOAT2 extentPx = ( uvHi - uvLo ) * viewportDimsPx;
	const float boxAreaPx2 = extentPx.x * extentPx.y;
	const float frontTris = detail::vbMax( static_cast<float>( triCount > 0u ? triCount : 1u ) * 0.5f, 1.0f );
	return boxAreaPx2 / frontTris;
}

ORRA_VB_INLINE uint32_t visRouteVisibleMeshlet( VisBufferMeshletGpu m, VisProjectedRect currRect,
												ORRA_VB_UNIFORM_REF u ) {
	const bool swEnabled = ( u.flags & kVisFlagEnableSwRaster ) != 0u;
	const bool hwEnabled = ( u.flags & kVisFlagEnableHwMeshShader ) != 0u;

	if ( ( m.flags & kVisMeshletFlagForceSwRaster ) != 0u && swEnabled && currRect.valid != 0u ) {
		return kVisRouteSwRaster;
	}
	if ( ( m.flags & kVisMeshletFlagForceHwMesh ) != 0u && hwEnabled ) {
		return kVisRouteHwMeshShader;
	}
	if ( !swEnabled ) {
		return kVisRouteHwMeshShader;
	}
	if ( !hwEnabled && currRect.valid != 0u ) {
		return kVisRouteSwRaster;
	}

	const ORRA_VB_FLOAT2 vpF =
		detail::vbMake2( static_cast<float>( u.viewportDims.x ), static_cast<float>( u.viewportDims.y ) );
	const float estTriAreaPx2 = visEstimateProjectedTriAreaPx2( currRect, vpF, m.triCount );
	if ( currRect.valid != 0u && estTriAreaPx2 <= u.swRasterMaxTriAreaPx2 ) {
		return kVisRouteSwRaster;
	}
	return kVisRouteHwMeshShader;
}

// ============================================================================
// Shared Deferred VisBuffer Material Evaluator (Exact CPU <-> GPU Parity)
// ============================================================================

struct VisShadedSample {
	ORRA_VB_FLOAT4 colorDepth;	// rgb = shaded linear radiance, a = Reversed-Z depth
	ORRA_VB_FLOAT4 uvGradients; // xy = d(uv)/dx, zw = d(uv)/dy
};

// Evaluates deferred surface shading from reconstructed perspective-correct
// barycentrics, exact analytical UV partial derivatives, and a real bound texture sample
// (zero sinusoidal albedo fabrication!).
ORRA_VB_INLINE VisShadedSample visEvaluateDeferredMaterialWithSample( VisBarycentrics bary, VisBufferVertexGpu v0,
																	  VisBufferVertexGpu v1, VisBufferVertexGpu v2,
																	  VisBufferMaterialGpu mat,
																	  ORRA_VB_FLOAT3 cameraPosCm,
																	  ORRA_VB_FLOAT4 sampledAlbedo ) {
	VisShadedSample out;
	out.colorDepth = detail::vbMake4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.uvGradients = detail::vbMake4( 0.0f, 0.0f, 0.0f, 0.0f );
	if ( bary.valid == 0u ) {
		return out;
	}

	const ORRA_VB_FLOAT3 p0 = detail::vbMake3( v0.posU.x, v0.posU.y, v0.posU.z );
	const ORRA_VB_FLOAT3 p1 = detail::vbMake3( v1.posU.x, v1.posU.y, v1.posU.z );
	const ORRA_VB_FLOAT3 p2 = detail::vbMake3( v2.posU.x, v2.posU.y, v2.posU.z );

	const ORRA_VB_FLOAT3 n0 = detail::vbMake3( v0.normalV.x, v0.normalV.y, v0.normalV.z );
	const ORRA_VB_FLOAT3 n1 = detail::vbMake3( v1.normalV.x, v1.normalV.y, v1.normalV.z );
	const ORRA_VB_FLOAT3 n2 = detail::vbMake3( v2.normalV.x, v2.normalV.y, v2.normalV.z );

	const ORRA_VB_FLOAT2 uv0 = detail::vbMake2( v0.posU.w, v0.normalV.w );
	const ORRA_VB_FLOAT2 uv1 = detail::vbMake2( v1.posU.w, v1.normalV.w );
	const ORRA_VB_FLOAT2 uv2 = detail::vbMake2( v2.posU.w, v2.normalV.w );

	const ORRA_VB_FLOAT3 worldPos = visInterpolateFloat3( bary, p0, p1, p2 );
	const ORRA_VB_FLOAT3 N = detail::vbSafeNormalize( visInterpolateFloat3( bary, n0, n1, n2 ) );
	const ORRA_VB_FLOAT2 duvdx = visInterpolateFloat2Ddx( bary, uv0, uv1, uv2 );
	const ORRA_VB_FLOAT2 duvdy = visInterpolateFloat2Ddy( bary, uv0, uv1, uv2 );

	const ORRA_VB_FLOAT3 albedo =
		detail::vbMake3( mat.baseColorRoughness.x * sampledAlbedo.x, mat.baseColorRoughness.y * sampledAlbedo.y,
						 mat.baseColorRoughness.z * sampledAlbedo.z );
	const float roughness = detail::vbClamp( mat.baseColorRoughness.w, 0.04f, 1.0f );
	const float metallic = detail::vbClamp( mat.metallic, 0.0f, 1.0f );

	// Directional key + hemisphere ambient (Z-up right-handed OrraMetal convention).
	const ORRA_VB_FLOAT3 L = detail::vbSafeNormalize( detail::vbMake3( -0.45f, 0.35f, 0.82f ) );
	const ORRA_VB_FLOAT3 V = detail::vbSafeNormalize( cameraPosCm - worldPos );
	const ORRA_VB_FLOAT3 H = detail::vbSafeNormalize( L + V );

	const float ndotl = detail::vbClamp( detail::vbDot3( N, L ), 0.0f, 1.0f );
	const float ndoth = detail::vbClamp( detail::vbDot3( N, H ), 0.0f, 1.0f );
	const float specExp = 2.0f / ( roughness * roughness * roughness * roughness ) - 2.0f;
	const float cappedExp = detail::vbClamp( specExp, 2.0f, 128.0f );
	const float oneMinusH = 1.0f - ndoth;
	const float specLobe = ndotl > 0.0f ? ( 1.0f / ( 1.0f + cappedExp * oneMinusH * oneMinusH * 4.0f ) ) : 0.0f;
	const float fresnelBase = 0.04f + 0.96f * metallic;

	const float hemiAmbient = 0.14f + 0.08f * detail::vbClamp( N.z, -1.0f, 1.0f );
	const ORRA_VB_FLOAT3 diffuse = albedo * ( ( 1.0f - metallic ) * ( hemiAmbient + 0.85f * ndotl ) );
	const ORRA_VB_FLOAT3 specTint =
		detail::vbMake3( fresnelBase, fresnelBase, fresnelBase ) * ( 1.0f - metallic ) + albedo * metallic;
	const ORRA_VB_FLOAT3 specular = specTint * ( specLobe * ndotl * 0.65f );
	const ORRA_VB_FLOAT3 lit = diffuse + specular;

	out.colorDepth = detail::vbMake4( detail::vbMax( lit.x, 0.0f ), detail::vbMax( lit.y, 0.0f ),
									  detail::vbMax( lit.z, 0.0f ), detail::vbClamp( bary.depth, 0.0f, 1.0f ) );
	out.uvGradients = detail::vbMake4( duvdx.x, duvdx.y, duvdy.x, duvdy.y );
	return out;
}

ORRA_VB_INLINE VisShadedSample visEvaluateDeferredMaterial( VisBarycentrics bary, VisBufferVertexGpu v0,
															VisBufferVertexGpu v1, VisBufferVertexGpu v2,
															VisBufferMaterialGpu mat,
															ORRA_VB_FLOAT3 cameraPosCm ) {
	return visEvaluateDeferredMaterialWithSample( bary, v0, v1, v2, mat, cameraPosCm,
												  detail::vbMake4( 1.0f, 1.0f, 1.0f, 1.0f ) );
}

// Computes exact per-pixel screen-space motion vector (currUv - prevUv) from previous-frame
// world position and previous-frame view-projection matrix.
ORRA_VB_INLINE ORRA_VB_FLOAT2 visComputeScreenMotionUv( ORRA_VB_FLOAT4X4 prevViewProj,
														ORRA_VB_FLOAT3 prevWorldPosCm,
														ORRA_VB_FLOAT2 pixelCenterPx,
														ORRA_VB_FLOAT2 viewportDimsPx ) {
	const ORRA_VB_FLOAT2 currUv = detail::vbMake2( pixelCenterPx.x / detail::vbMax( viewportDimsPx.x, 1.0f ),
												   pixelCenterPx.y / detail::vbMax( viewportDimsPx.y, 1.0f ) );
	const ORRA_VB_FLOAT4 prevClip =
		detail::vbMulMat4( prevViewProj, detail::vbMake4( prevWorldPosCm.x, prevWorldPosCm.y, prevWorldPosCm.z, 1.0f ) );
	if ( prevClip.w <= 1e-5f ) {
		return detail::vbMake2( 0.0f, 0.0f );
	}
	const float invW = 1.0f / prevClip.w;
	const ORRA_VB_FLOAT2 prevUv =
		detail::vbMake2( 0.5f + 0.5f * prevClip.x * invW, 0.5f - 0.5f * prevClip.y * invW );
	return detail::vbMake2( currUv.x - prevUv.x, currUv.y - prevUv.y );
}

} // namespace frontier
} // namespace render
} // namespace engine

#undef ORRA_VB_UINT2
#undef ORRA_VB_FLOAT2
#undef ORRA_VB_FLOAT3
#undef ORRA_VB_FLOAT4
#undef ORRA_VB_FLOAT4X4
#undef ORRA_VB_INLINE
#undef ORRA_VB_UNIFORM_REF

#endif // ORRA_BINDLESS_RESIDENCY_AND_VISBUFFER_H_INCLUDED
