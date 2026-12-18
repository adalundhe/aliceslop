#pragma once
#ifndef ORRA_GPU_VISIBILITY_H_INCLUDED
#define ORRA_GPU_VISIBILITY_H_INCLUDED

// ============================================================================
// Decima + Nanite GPU Visibility Pipeline — Shared CPU / Metal ABI
//
// Flat indirection buffers modeled on Guerrilla's "Visibility in Horizon Zero
// Dawn" upgraded with Nanite-class cluster culling & Apple Silicon SIMD-group
// stream compaction:
//   QueryInstance -> QuerySetup (mesh/material/LOD batch)
//                 -> QueryObject (local transform / entity / flags)
//
// Features:
//   - 1 m integer-snapped worldCellM + localOffsetCm (sub-mm precision at 20 km)
//   - Reversed-Z conservative MIN Hi-Z depth pyramid (near = 1.0, far = 0.0)
//   - Cluster/Meshlet normal-cone backface culling + sub-pixel projection culling
//   - Two-Phase occlusion culling with temporal persistent bitfield (0 pop-in)
//   - SIMD-group (32-wide) stream compaction -> 32x fewer atomics on Apple M5 Max
//   - GPU-encoded Metal Indirect Command Buffers (MTLIndirectCommandTypeDrawIndexed)
//
// Coordinate system matches OrraMetal:
//   - Right-handed Z-up, +X forward, centimetre units
//   - Reversed-Z depth in Metal NDC [0, 1]: near = 1.0, far = 0.0
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VIS_INT3 int3
#define ORRA_VIS_UINT2 uint2
#define ORRA_VIS_FLOAT2 float2
#define ORRA_VIS_FLOAT3 float3
#define ORRA_VIS_FLOAT4 float4
#define ORRA_VIS_FLOAT4X4 float4x4
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_VIS_INT3 simd_int3
#define ORRA_VIS_UINT2 simd_uint2
#define ORRA_VIS_FLOAT2 simd_float2
#define ORRA_VIS_FLOAT3 simd_float3
#define ORRA_VIS_FLOAT4 simd_float4
#define ORRA_VIS_FLOAT4X4 simd_float4x4
#endif

namespace engine {
namespace render {
namespace visibility {

enum VisibilityFilterBit : uint32_t {
	kVisFilterNone = 0u,
	kVisFilterMain = 1u << 0u,
	kVisFilterShadow = 1u << 1u,
	kVisFilterReflection = 1u << 2u,
	kVisFilterDynamic = 1u << 3u,
};

enum VisibilityPhase : uint32_t {
	kVisPhase1 = 0u,
	kVisPhase2 = 1u,
};

enum VisibilityObjectFlag : uint32_t {
	kVisObjNone = 0u,
	kVisObjDynamic = 1u << 0u,
	kVisObjSkinned = 1u << 1u,
	kVisObjOccluder = 1u << 2u,
	kVisObjTwoSided = 1u << 3u,
};

enum VisibilityFuncConstIndex : uint32_t {
	kVisConstEnableHiZ = 0u,
	kVisConstEnableLodCrossFade = 1u,
	kVisConstEncodeICB = 2u,
	kVisConstEnableConeCull = 3u,
	kVisConstEnableSubPixelCull = 4u,
};

enum VisibilityConstants : uint32_t {
	kVisNoParent = 0xffffffffu,
	kVisCellCentimetres = 100u,
	kVisMaxHiZMips = 16u,
};

enum VisibilityFrameFlag : uint32_t {
	kVisFrameNone = 0u,
	kVisFrameSameViewProj = 1u << 0u,
};

// Flat query instance referencing immutable geometry setup and object state.
// World position = worldCellM * 100 cm + localOffsetCm.
// normalConeAxisCutoff: xyz = unit normal-cone axis in local space,
//                       w   = sin(halfAngle) cutoff (>= 1.0 disables cone culling).
struct QueryInstance {
	ORRA_VIS_INT3 worldCellM;
	ORRA_VIS_FLOAT3 localOffsetCm;
	ORRA_VIS_FLOAT4 localBoundsCenterRadius; // xyz = local AABB/sphere center (cm), w = sphere radius (cm)
	ORRA_VIS_FLOAT3 localBoundsExtent;		 // xyz = local AABB half-extents (cm)
	ORRA_VIS_FLOAT4 normalConeAxisCutoff;	 // xyz = local cone axis, w = sin(halfAngle) (>= 1.0 = disable)
	uint32_t setupIndex;
	uint32_t objectIndex;
	uint32_t filterMask; // bit0=main, bit1=shadow, bit2=reflection, bit3=dynamic
	float parentLodDistCm;
	float childLodDistCm;
	uint32_t parentInstanceId;
	float lodTransitionWidthCm; // cross-fade overlap width in cm (0 = default 10% band)
	uint32_t pad0;
};
static_assert( sizeof( QueryInstance ) == 112, "QueryInstance ABI must be 112 bytes" );

// Immutable draw batch descriptor (index range, material slot, surface domain, LOD).
struct QuerySetup {
	uint32_t indexOffset;
	uint32_t indexCount;
	int32_t baseVertex;
	uint32_t materialSlot;
	uint32_t surfaceDomain;
	uint32_t lodLevel;
	uint32_t drawArgsIndex;
	uint32_t pad0;
};
static_assert( sizeof( QuerySetup ) == 32, "QuerySetup ABI must be 32 bytes" );

// Per-object transform state (local rotation/scale/pivot relative to cell anchor).
struct QueryObject {
	ORRA_VIS_FLOAT4X4 localTransform;
	ORRA_VIS_FLOAT4X4 prevLocalTransform;
	uint32_t entityIndex;
	uint32_t flags;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( QueryObject ) == 144, "QueryObject ABI must be 144 bytes" );

// Compacted GPU visibility output consumed directly by vertex shaders and ICBs.
struct VisibleInstance {
	ORRA_VIS_FLOAT4X4 cameraRelativeTransform;
	float lodFade; // [0..1] smooth parent/child cross-fade weight
	uint32_t setupIndex;
	uint32_t objectIndex;
	uint32_t instanceIndex;
};
static_assert( sizeof( VisibleInstance ) == 80, "VisibleInstance ABI must be 80 bytes" );

// Exact 20-byte layout matching MTLDrawIndexedPrimitivesIndirectArguments.
struct DrawIndexedIndirectArgs {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( DrawIndexedIndirectArgs ) == 20, "DrawIndexedIndirectArgs must be 20 bytes" );

// Exact 8-byte layout matching MTLIndirectCommandBufferExecutionRange.
struct VisibilityIcbRange {
	uint32_t location;
	uint32_t length;
};
static_assert( sizeof( VisibilityIcbRange ) == 8, "VisibilityIcbRange must be 8 bytes" );

// Exact 12-byte layout matching MTLDispatchThreadgroupsIndirectArguments.
struct VisibilityDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( VisibilityDispatchIndirectArgs ) == 12,
			   "VisibilityDispatchIndirectArgs must be 12 bytes" );

// Per-frame / per-pass uniforms in camera-relative space.
// viewProj maps current camera-relative coordinates to current clip space.
// prevViewProj maps current camera-relative coordinates to previous clip space.
struct VisibilityFrameUniforms {
	ORRA_VIS_FLOAT4X4 viewProj;
	ORRA_VIS_FLOAT4X4 prevViewProj;
	ORRA_VIS_FLOAT4 frustumPlanes[6];
	ORRA_VIS_INT3 cameraCellM;
	ORRA_VIS_FLOAT3 cameraLocalCm;
	ORRA_VIS_UINT2 hiZSize;
	ORRA_VIS_FLOAT2 viewportSizePx;
	uint32_t hiZMipCount;
	uint32_t passFilterMask;
	uint32_t instanceCount;
	float lodBias;
	uint32_t phase;
	uint32_t maxVisibleInstances;
	uint32_t setupCount;
	float hiZDepthBias;
	float minSubPixelExtentPx; // sub-pixel projection cull threshold in viewport pixels (<= 0 disables)
	uint32_t prevHiZAvailable;
	uint32_t visibleBitWordCount; // (instanceCount + 31) / 32
	uint32_t flags;				  // VisibilityFrameFlag bitfield (bit 0 = sameViewProj)
};
static_assert( sizeof( VisibilityFrameUniforms ) == 320, "VisibilityFrameUniforms ABI must be 320 bytes" );

// Dynamic articulated actor query bounds (closes CasterBounds animated culling gap).
struct DynamicActorQuery {
	ORRA_VIS_INT3 worldCellM;
	ORRA_VIS_FLOAT3 localMinCm;
	ORRA_VIS_FLOAT3 localMaxCm;
	uint32_t actorIndex;
	uint32_t filterMask;
	uint32_t setupIndex;
	uint32_t pad0;
};
static_assert( sizeof( DynamicActorQuery ) == 64, "DynamicActorQuery ABI must be 64 bytes" );

// Atomic GPU telemetry counters for Phase 1, Phase 2, cluster & dynamic culling.
struct VisibilityStats {
	uint32_t phase1VisibleCount;
	uint32_t phase2CandidateCount;
	uint32_t phase2VisibleCount;
	uint32_t dynamicVisibleCount;
	uint32_t frustumCulledCount;
	uint32_t hiZCulledCount;
	uint32_t lodCulledCount;
	uint32_t filterCulledCount;
	uint32_t coneCulledCount;
	uint32_t subPixelCulledCount;
	uint32_t simdAtomicBatches; // coalesced SIMD-group atomics executed for visible compaction
	uint32_t icbOverflowCount;	// visible draws exceeding ICB command capacity (0 when sized >= visible)
};
static_assert( sizeof( VisibilityStats ) == 48, "VisibilityStats ABI must be 48 bytes" );

// Parameters for SPD-style fused 4-mip-per-dispatch conservative MIN Hi-Z passes.
struct HiZDownsampleParams {
	ORRA_VIS_UINT2 srcSize;
	ORRA_VIS_UINT2 dstSize[4];
	uint32_t outMipCount; // 1..4 output mips written in this dispatch
	uint32_t pad0;
};
static_assert( sizeof( HiZDownsampleParams ) == 48, "HiZDownsampleParams ABI must be 48 bytes" );

} // namespace visibility
} // namespace render
} // namespace engine

#undef ORRA_VIS_INT3
#undef ORRA_VIS_UINT2
#undef ORRA_VIS_FLOAT2
#undef ORRA_VIS_FLOAT3
#undef ORRA_VIS_FLOAT4
#undef ORRA_VIS_FLOAT4X4

#endif // ORRA_GPU_VISIBILITY_H_INCLUDED
