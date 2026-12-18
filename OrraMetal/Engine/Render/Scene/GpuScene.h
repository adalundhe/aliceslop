#pragma once
#ifndef ORRA_RENDER_SCENE_GPU_SCENE_H_INCLUDED
#define ORRA_RENDER_SCENE_GPU_SCENE_H_INCLUDED

// ============================================================================
// Unified GPU Scene Layer — Shared C++20 <-> Metal 3.1 POD ABI
//
// Persistent GPU-driven scene database feeding:
//   - Split Two-Phase Frustum + Reversed-Z Conservative MIN Hi-Z Occlusion
//     Culling (Phase 1 against previous-frame Hi-Z -> Renderer Phase-1 depth
//     raster & current Hi-Z build -> Phase 2 disocclusion re-test)
//   - Simple-Static vs Complex/Skinned/Foliage instance classification into
//     disjoint indirect draw & compute dispatch argument buffers via 32-wide
//     Apple Silicon SIMD-group prefix compaction
//   - Instance-to-cluster remap table (`GpuInstanceClusterRemap`) enabling
//     shared meshes/DAGs under distinct entities with per-instance transforms,
//     prior submitted motion poses, material overrides, and deformer offsets
//   - Exact spectral-norm world bounding sphere & tight OBB->AABB transform
//     (zero false rejections on rotated children under nonuniform parent scale)
//   - Lockless dirty-range delta uploads (0 B on stationary frames, pending
//     uploads preserved across encoder failures)
//   - Single unified hardware raytracing TLAS build / in-place refit
//   - Selective VSM shadow page invalidation from prev+curr world bounds & flags
//
// Coordinate & depth conventions (exact OrraMetal parity):
//   - Right-handed Z-up (+Z up, +X forward, centimetre units: 100 cm = 1 m)
//   - Explicit single boundary unit scale: kGpuSceneMetersPerUnit = 0.01f
//   - Reversed-Z clip depth in Metal NDC [0, 1]: near = 1.0, far = 0.0
//   - Screen UV: u = 0.5 + 0.5 * ndc.x, v = 0.5 - 0.5 * ndc.y (top-left origin)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_GS_FLOAT2 float2
#define ORRA_GS_FLOAT3 float3
#define ORRA_GS_FLOAT4 float4
#define ORRA_GS_FLOAT4X4 float4x4
#define ORRA_GS_INLINE inline
#define ORRA_GS_THREAD thread
#define ORRA_GS_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_GS_FLOAT2 simd_float2
#define ORRA_GS_FLOAT3 simd_float3
#define ORRA_GS_FLOAT4 simd_float4
#define ORRA_GS_FLOAT4X4 simd_float4x4
#define ORRA_GS_INLINE inline
#define ORRA_GS_THREAD
#define ORRA_GS_CONST inline constexpr
#endif

namespace engine {
namespace render {
namespace scene {

// Single explicit unit-conversion boundary between scene centimetres and material/physics metres.
ORRA_GS_CONST float kGpuSceneMetersPerUnit = 0.01f;
ORRA_GS_CONST float kGpuSceneUnitsPerMeter = 100.0f;

enum GpuSceneConstants : uint32_t {
	kGpuSceneAbiVersion = 2u,
	kGpuSceneInvalidSlot = 0xFFFFFFFFu,
	kGpuSceneWorkgroupSize = 256u,
	kGpuSceneSimdWidth = 32u,
};

enum GpuInstanceFlag : uint32_t {
	kGpuInstNone = 0u,
	kGpuInstActive = 1u << 0u,
	kGpuInstVisible = 1u << 1u,
	kGpuInstCastShadow = 1u << 2u,
	kGpuInstStatic = 1u << 3u,
	kGpuInstSkinned = 1u << 4u,
	kGpuInstFoliage = 1u << 5u,
	kGpuInstTwoSided = 1u << 6u,
	kGpuInstAlphaMasked = 1u << 7u,
	kGpuInstCustomDeformer = 1u << 8u,
	kGpuInstRaytraceable = 1u << 9u,
	kGpuInstOccluder = 1u << 10u,
	kGpuInstDynamicBounds = 1u << 11u,
	kGpuInstHistoryValid = 1u << 12u, // prevWorldFromLocal holds a valid prior submitted pose (cleared on spawn/reuse/cut!)
	kGpuInstComplexMask = kGpuInstSkinned | kGpuInstFoliage | kGpuInstAlphaMasked | kGpuInstCustomDeformer,
};

enum GpuRayMask : uint32_t {
	kGpuRayMaskPrimary = 0x01u,
	kGpuRayMaskShadow = 0x02u,
	kGpuRayMaskReflection = 0x04u,
	kGpuRayMaskAll = 0xFFu,
};

enum GpuInstanceClass : uint32_t {
	kGpuClassSimpleStatic = 0u,
	kGpuClassComplexDynamic = 1u,
};

enum GpuMeshBatchFlag : uint32_t {
	kGpuBatchNone = 0u,
	kGpuBatchHasClusterDag = 1u << 0u,
	kGpuBatchComplexDeform = 1u << 1u,
	kGpuBatchTwoSided = 1u << 2u,
	kGpuBatchAlphaMasked = 1u << 3u,
};

enum GpuMaterialFlag : uint32_t {
	kGpuMatNone = 0u,
	kGpuMatAlphaMasked = 1u << 0u,
	kGpuMatTwoSided = 1u << 1u,
	kGpuMatSubsurface = 1u << 2u,
	kGpuMatHair = 1u << 3u,
	kGpuMatFoliage = 1u << 4u,
	kGpuMatUseCompiledPipeline = 1u << 5u,
	kGpuMatComplexMask = kGpuMatAlphaMasked | kGpuMatHair | kGpuMatFoliage,
};

enum GpuLightKind : uint32_t {
	kGpuLightDirectional = 0u,
	kGpuLightPoint = 1u,
	kGpuLightSpot = 2u,
	kGpuLightAreaRect = 3u,
};

enum GpuLightFlag : uint32_t {
	kGpuLightFlagNone = 0u,
	kGpuLightFlagEnabled = 1u << 0u,
	kGpuLightFlagCastShadows = 1u << 1u,
	kGpuLightFlagVolumetric = 1u << 2u,
	kGpuLightFlagDynamic = 1u << 3u,
};

enum GpuCullPhase : uint32_t {
	kGpuCullPhase1 = 0u,
	kGpuCullPhase2 = 1u,
};

enum GpuCameraFlag : uint32_t {
	kGpuCamNone = 0u,
	kGpuCamEnableFrustumCull = 1u << 0u,
	kGpuCamEnableHiZCull = 1u << 1u,
	kGpuCamPrevHiZValid = 1u << 2u,
	kGpuCamEnableTwoPhase = 1u << 3u,
	kGpuCamEnableSubPixelCull = 1u << 4u,
	kGpuCamCameraCut = 1u << 5u, // Discontinuous camera cut: invalidates temporal motion & prev Hi-Z
	kGpuCamDefault = kGpuCamEnableFrustumCull | kGpuCamEnableHiZCull | kGpuCamEnableTwoPhase,
};

// ============================================================================
// Shared GPU/CPU Persistent Scene Table PODs (Exact Layout Parity!)
// ============================================================================

// 256-Byte Persistent GPU Scene Instance Record (alignas(16), exact 2 Apple Silicon cache lines!).
struct alignas( 16 ) GpuInstanceRecord {
	ORRA_GS_FLOAT4X4 worldFromLocal;	 // 64 B: current world-space transform (cm)
	ORRA_GS_FLOAT4X4 prevWorldFromLocal; // 64 B: prior SUBMITTED frame transform (cm) for exact motion vectors
	ORRA_GS_FLOAT4 localBoundSphere;	 // 16 B: xyz = local center (cm), w = local radius (cm)
	ORRA_GS_FLOAT4 worldBoundSphere;	 // 16 B: xyz = world center (cm), w = exact spectral-norm world radius (cm)
	ORRA_GS_FLOAT4 localBoundExtent;	 // 16 B: xyz = local AABB half-extents (cm), w = maxLodDistCm
	ORRA_GS_FLOAT4 worldBoundExtent;	 // 16 B: xyz = tight world AABB half-extents (cm), w = minLodDistCm
	uint32_t meshBatchId;				 // resolved resident index into GpuMeshletBatchRecord[]
	uint32_t materialSlotId;			 // resolved resident index into GpuMaterialSlotRecord[]
	uint32_t entityIndex;				 // owning ECS entity slot index
	uint32_t entityGeneration;			 // owning ECS entity generation (guards recycled-slot history!)
	uint32_t flags;						 // GpuInstanceFlag bitmask (incl. kGpuInstHistoryValid)
	uint32_t blasHandle;				 // hardware RT BLAS handle (kGpuSceneInvalidSlot if none)
	uint32_t rayMask;					 // low 8 bits: Apple Silicon RT instance mask
	uint32_t customDataOffset;			 // per-instance skinning / foliage / deformer table offset
	uint32_t clusterDagRootNode;		 // preserved DAG root node (override or inherited from batch)
	uint32_t clusterDagRootCount;		 // preserved contiguous DAG root count (0 if non-DAG)
	uint32_t motionEpoch;				 // submitted frame index when prevWorldFromLocal was last snapshotted
	uint32_t dirtyRevision;				 // monotonic delta upload tag
	uint32_t lodGroupId;				 // optional LOD / streaming group ID
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( GpuInstanceRecord ) == 256, "GpuInstanceRecord must be exactly 256 bytes (2 cache lines)" );
static_assert( alignof( GpuInstanceRecord ) == 16, "GpuInstanceRecord must be 16-byte aligned" );
#ifndef __METAL_VERSION__
static_assert( offsetof( GpuInstanceRecord, worldFromLocal ) == 0 );
static_assert( offsetof( GpuInstanceRecord, prevWorldFromLocal ) == 64 );
static_assert( offsetof( GpuInstanceRecord, localBoundSphere ) == 128 );
static_assert( offsetof( GpuInstanceRecord, worldBoundSphere ) == 144 );
static_assert( offsetof( GpuInstanceRecord, localBoundExtent ) == 160 );
static_assert( offsetof( GpuInstanceRecord, worldBoundExtent ) == 176 );
static_assert( offsetof( GpuInstanceRecord, meshBatchId ) == 192 );
static_assert( offsetof( GpuInstanceRecord, materialSlotId ) == 196 );
static_assert( offsetof( GpuInstanceRecord, entityIndex ) == 200 );
static_assert( offsetof( GpuInstanceRecord, entityGeneration ) == 204 );
static_assert( offsetof( GpuInstanceRecord, flags ) == 208 );
static_assert( offsetof( GpuInstanceRecord, blasHandle ) == 212 );
static_assert( offsetof( GpuInstanceRecord, rayMask ) == 216 );
static_assert( offsetof( GpuInstanceRecord, customDataOffset ) == 220 );
static_assert( offsetof( GpuInstanceRecord, clusterDagRootNode ) == 224 );
static_assert( offsetof( GpuInstanceRecord, clusterDagRootCount ) == 228 );
static_assert( offsetof( GpuInstanceRecord, motionEpoch ) == 232 );
static_assert( offsetof( GpuInstanceRecord, dirtyRevision ) == 236 );
static_assert( offsetof( GpuInstanceRecord, lodGroupId ) == 240 );
static_assert( offsetof( GpuInstanceRecord, pad0 ) == 244 );
static_assert( offsetof( GpuInstanceRecord, pad1 ) == 248 );
static_assert( offsetof( GpuInstanceRecord, pad2 ) == 252 );
#endif

// 64-Byte Mesh / Meshlet Batch Descriptor (alignas(16)).
struct alignas( 16 ) GpuMeshletBatchRecord {
	ORRA_GS_FLOAT4 localBoundSphere; // xyz = local sphere center (cm), w = radius (cm)
	uint32_t indexOffset;
	uint32_t indexCount;
	int32_t baseVertex;
	uint32_t meshletOffset;
	uint32_t meshletCount;
	uint32_t vertexCount;
	uint32_t clusterDagRootNode;  // kGpuSceneInvalidSlot if non-DAG mesh
	uint32_t clusterDagRootCount; // contiguous root node count in shared ClusterLodDag (0 if non-DAG)
	uint32_t batchFlags;		  // GpuMeshBatchFlag bitmask
	uint32_t clusterBaseOffset;	  // base cluster/node offset in global scene DAG pool
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( GpuMeshletBatchRecord ) == 64, "GpuMeshletBatchRecord must be exactly 64 bytes" );
static_assert( alignof( GpuMeshletBatchRecord ) == 16, "GpuMeshletBatchRecord must be 16-byte aligned" );

// 64-Byte Material Slot Table Entry (alignas(16)).
struct alignas( 16 ) GpuMaterialSlotRecord {
	ORRA_GS_FLOAT4 baseColorFactor;	  // linear RGBA
	ORRA_GS_FLOAT4 emissiveRoughness; // xyz = linear emissive, w = roughness [0..1]
	uint32_t materialId;
	uint32_t surfaceDomain;
	uint32_t flags; // GpuMaterialFlag bitmask
	uint32_t textureBindlessBase;
	float metallic;
	float alphaCutoff;
	float displacementScaleCm;
	uint32_t pad0;
};
static_assert( sizeof( GpuMaterialSlotRecord ) == 64, "GpuMaterialSlotRecord must be exactly 64 bytes" );
static_assert( alignof( GpuMaterialSlotRecord ) == 16, "GpuMaterialSlotRecord must be 16-byte aligned" );

// 80-Byte Persistent GPU Light Record (alignas(16)).
struct alignas( 16 ) GpuLightRecord {
	ORRA_GS_FLOAT4 positionRadius;	  // xyz = world position (cm), w = influence radius (cm)
	ORRA_GS_FLOAT4 directionInnerCos; // xyz = unit direction, w = cos(innerHalfAngle)
	ORRA_GS_FLOAT4 colorIntensity;	  // rgb = linear color, w = intensity
	ORRA_GS_FLOAT4 shadowAndShape;	  // x = cos(outerHalfAngle), y = areaWidthCm, z = areaHeightCm, w = shadowBias
	uint32_t kind;					  // GpuLightKind
	uint32_t flags;					  // GpuLightFlag
	uint32_t shadowMapIndex;		  // kGpuSceneInvalidSlot if unshadowed
	uint32_t entityIndex;
};
static_assert( sizeof( GpuLightRecord ) == 80, "GpuLightRecord must be exactly 80 bytes" );
static_assert( alignof( GpuLightRecord ) == 16, "GpuLightRecord must be 16-byte aligned" );

// 336-Byte Per-Frame Camera & Culling Uniforms (alignas(16)).
struct alignas( 16 ) GpuCameraFrameData {
	ORRA_GS_FLOAT4X4 viewProj;		  // 64 B: world -> clip (Reversed-Z near=1, far=0)
	ORRA_GS_FLOAT4X4 prevViewProj;	  // 64 B: world -> previous frame clip
	ORRA_GS_FLOAT4 frustumPlanes[6];  // 96 B: inward-facing world-space frustum planes
	ORRA_GS_FLOAT4 cameraPosNear;	  // 16 B: xyz = world camera pos (cm), w = nearPlaneCm
	ORRA_GS_FLOAT4 cameraForwardFar;  // 16 B: xyz = unit forward, w = farPlaneCm
	ORRA_GS_FLOAT4 viewportAndHiZ;	  // 16 B: xy = hiZSize (w, h), z = hiZMipCount, w = hiZDepthBias
	ORRA_GS_FLOAT4 screenAndLod;	  // 16 B: xy = viewportPx (w, h), z = projP11, w = minSubPixelExtentPx
	uint32_t instanceCount;			  // total active+slot high-water range to test
	uint32_t activeInstanceHighWater; // exact live high-water mark
	uint32_t maxSimpleDraws;		  // capacity of simple visible / indirect draw buffers
	uint32_t maxComplexDraws;		  // capacity of complex visible / indirect draw buffers
	uint32_t phase;					  // GpuCullPhase (kGpuCullPhase1 or kGpuCullPhase2)
	uint32_t flags;					  // GpuCameraFlag bitmask
	uint32_t frameIndex;			  // monotonic frame index
	uint32_t visibleBitWordCount;	  // (instanceCount + 31) / 32
	uint32_t lightCount;
	uint32_t meshBatchCount;
	uint32_t materialSlotCount;
	uint32_t maxPhase2Candidates; // capacity of phase2CandidateList buffer
};
static_assert( sizeof( GpuCameraFrameData ) == 336, "GpuCameraFrameData must be exactly 336 bytes" );
static_assert( alignof( GpuCameraFrameData ) == 16, "GpuCameraFrameData must be 16-byte aligned" );

// 64-Byte GPU Culling, Classification & Remap Telemetry Counters (alignas(16)).
struct alignas( 16 ) GpuSceneCounters {
	uint32_t totalTested;
	uint32_t frustumCulled;
	uint32_t hiZCulled;
	uint32_t inactiveSkipped;
	uint32_t simpleStaticVisible;
	uint32_t complexDynamicVisible;
	uint32_t phase1Visible;
	uint32_t phase2Candidates;
	uint32_t phase2Visible;
	uint32_t boundsUpdated;
	uint32_t simpleOverflow;
	uint32_t complexOverflow;
	uint32_t simdCompactionBatches;
	uint32_t subPixelCulled;
	uint32_t remapEntryCount;
	uint32_t remapOverflow;
};
static_assert( sizeof( GpuSceneCounters ) == 64, "GpuSceneCounters must be exactly 64 bytes" );
static_assert( alignof( GpuSceneCounters ) == 16, "GpuSceneCounters must be 16-byte aligned" );

// 32-Byte Compacted Visible Instance Output Record (alignas(16)).
// Carries resolved instance, batch, material override, DAG root range, deformer offset,
// and entity generation directly on GPU for downstream LOD traversal & VisBuffer passes!
struct alignas( 16 ) GpuVisibleInstanceRef {
	uint32_t instanceIndex;
	uint32_t meshBatchId;
	uint32_t materialSlotId;
	uint32_t packedClassAndPhase; // bit0=complex, bit1=phase2, bit2=prevVisible, bit3=historyValid, [16..31]=flags
	uint32_t clusterDagRootNode;  // kGpuSceneInvalidSlot if non-DAG
	uint32_t clusterDagRootCount; // contiguous DAG root count (0 if non-DAG)
	uint32_t customDataOffset;	  // per-instance deformer / skinning offset
	uint32_t entityGeneration;	  // owning entity generation
};
static_assert( sizeof( GpuVisibleInstanceRef ) == 32, "GpuVisibleInstanceRef must be exactly 32 bytes" );
static_assert( alignof( GpuVisibleInstanceRef ) == 16, "GpuVisibleInstanceRef must be 16-byte aligned" );

// 32-Byte Draw-Cluster -> Instance Remap Record (alignas(16)).
// Bridges shared mesh/DAG clusters under multiple distinct entities to each entity's exact
// world/prev transforms, material slot override, deformer offset, and entity generation!
struct alignas( 16 ) GpuInstanceClusterRemap {
	uint32_t instanceIndex;	   // index into GpuInstanceRecord[]
	uint32_t clusterNodeId;	   // ClusterDagNode index in shared DAG (or kGpuSceneInvalidSlot for non-DAG)
	uint32_t meshletId;		   // ClusterMeshletDesc offset/index
	uint32_t materialSlotId;   // per-instance resolved material slot
	uint32_t customDataOffset; // per-instance skinning / foliage / deformer offset
	uint32_t meshBatchId;	   // shared GpuMeshletBatchRecord index
	uint32_t drawFlags;		   // bit0=complex, bit1=phase2, bit3=historyValid, [16..31]=instanceFlags
	uint32_t entityGeneration; // owning entity generation
};
static_assert( sizeof( GpuInstanceClusterRemap ) == 32, "GpuInstanceClusterRemap must be exactly 32 bytes" );
static_assert( alignof( GpuInstanceClusterRemap ) == 16, "GpuInstanceClusterRemap must be 16-byte aligned" );

// 16-Byte Phase-1 / Phase-2 Draw Slice Descriptor so Renderer never double-draws Phase-1 geometry!
struct GpuPhaseDrawRange {
	uint32_t phase1Count;
	uint32_t phase2Offset;
	uint32_t phase2Count;
	uint32_t totalCount;
};
static_assert( sizeof( GpuPhaseDrawRange ) == 16, "GpuPhaseDrawRange must be exactly 16 bytes" );

// 20-Byte Indirect Draw Arguments matching MTLDrawIndexedPrimitivesIndirectArguments.
struct GpuDrawIndexedIndirectArgs {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( GpuDrawIndexedIndirectArgs ) == 20, "GpuDrawIndexedIndirectArgs must be 20 bytes" );

// 12-Byte Indirect Dispatch Arguments matching MTLDispatchThreadgroupsIndirectArguments.
struct GpuDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( GpuDispatchIndirectArgs ) == 12, "GpuDispatchIndirectArgs must be 12 bytes" );

// 16-Byte Contiguous Dirty-Range Descriptor for Lockless Delta Uploads.
struct GpuDirtyRange {
	uint32_t startIndex;
	uint32_t count;
	uint32_t byteOffset;
	uint32_t byteSize;
};
static_assert( sizeof( GpuDirtyRange ) == 16, "GpuDirtyRange must be exactly 16 bytes" );

// 32-Byte Per-Frame Delta Upload Telemetry Summary.
struct GpuDirtyUploadSummary {
	uint32_t instanceDirtyRanges;
	uint32_t instanceDirtyRecords;
	uint32_t instanceBytesUploaded;
	uint32_t lightDirtyRanges;
	uint32_t lightDirtyRecords;
	uint32_t lightBytesUploaded;
	uint32_t meshBatchBytesUploaded;
	uint32_t materialBytesUploaded;
};
static_assert( sizeof( GpuDirtyUploadSummary ) == 32, "GpuDirtyUploadSummary must be exactly 32 bytes" );

// 16-Byte Uniforms for gpuSceneUpdateBoundsKernel.
struct GpuBoundsUpdateUniforms {
	uint32_t dirtyIndexCount;
	uint32_t totalInstanceCount;
	uint32_t updateAllFlag;
	uint32_t pad0;
};
static_assert( sizeof( GpuBoundsUpdateUniforms ) == 16, "GpuBoundsUpdateUniforms must be exactly 16 bytes" );

// 16-Byte Uniforms for gpuSceneBuildInstanceClusterRemapKernel.
struct GpuRemapBuildUniforms {
	uint32_t maxRemapEntries;
	uint32_t maxSimpleDraws;
	uint32_t maxComplexDraws;
	uint32_t meshBatchCount;
};
static_assert( sizeof( GpuRemapBuildUniforms ) == 16, "GpuRemapBuildUniforms must be exactly 16 bytes" );

// ============================================================================
// Shared Portable Classification & Exact Spectral-Norm Bounds Helpers
// (Bit-exact C++20 <-> Metal 3.1 parity!)
// ============================================================================

ORRA_GS_INLINE bool gpuInstanceIsComplex( uint32_t instanceFlags, uint32_t batchFlags,
										  uint32_t materialFlags ) {
	if ( ( instanceFlags & kGpuInstComplexMask ) != 0u ) {
		return true;
	}
	if ( ( instanceFlags & kGpuInstStatic ) == 0u ) {
		return true;
	}
	if ( ( batchFlags & ( kGpuBatchComplexDeform | kGpuBatchAlphaMasked ) ) != 0u ) {
		return true;
	}
	if ( ( materialFlags & kGpuMatComplexMask ) != 0u ) {
		return true;
	}
	return false;
}

// Computes the exact spectral norm sigma_max(A) = sqrt(lambda_max(A^T A)) of a 3x3 linear matrix
// with columns (c0, c1, c2) via normalized Gram matrix + Cardan trigonometric closed-form cubic root.
//
// Guarantees:
//   - Never underestimates bounding sphere radius for rotated children under nonuniform/negative
//     parent scale or arbitrary 3D shear (where naive max(||c0||, ||c1||, ||c2||) fails!).
//   - Tightest possible uniform sphere radius multiplier (exact to ~1e-6 on rigid, uniform,
//     nonuniform, reflected, and rotated transforms; zero sqrt(3) Frobenius bloat!).
ORRA_GS_INLINE float gpuMatrix3SpectralNorm( ORRA_GS_FLOAT3 c0, ORRA_GS_FLOAT3 c1, ORRA_GS_FLOAT3 c2 ) {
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

ORRA_GS_INLINE void gpuComputeWorldBounds( ORRA_GS_FLOAT4X4 worldFromLocal, ORRA_GS_FLOAT4 localSphere,
										   ORRA_GS_FLOAT4 localExtent,
										   ORRA_GS_THREAD ORRA_GS_FLOAT4& outWorldSphere,
										   ORRA_GS_THREAD ORRA_GS_FLOAT4& outWorldExtent ) {
#ifdef __METAL_VERSION__
	const float3 c0 = worldFromLocal[0].xyz;
	const float3 c1 = worldFromLocal[1].xyz;
	const float3 c2 = worldFromLocal[2].xyz;
	const float3 worldCenter = ( worldFromLocal * float4( localSphere.xyz, 1.0f ) ).xyz;
	const float spectralScale = gpuMatrix3SpectralNorm( c0, c1, c2 );
	const float worldRadius = max( localSphere.w, 0.0f ) * spectralScale;
	const float3 absC0 = abs( c0 );
	const float3 absC1 = abs( c1 );
	const float3 absC2 = abs( c2 );
	const float3 worldExt = absC0 * localExtent.x + absC1 * localExtent.y + absC2 * localExtent.z;
	outWorldSphere = float4( worldCenter, worldRadius );
	outWorldExtent = float4( worldExt, outWorldExtent.w );
#else
	const simd_float3 c0 = worldFromLocal.columns[0].xyz;
	const simd_float3 c1 = worldFromLocal.columns[1].xyz;
	const simd_float3 c2 = worldFromLocal.columns[2].xyz;
	const simd_float4 wc4 =
		simd_mul( worldFromLocal, simd_float4{ localSphere.x, localSphere.y, localSphere.z, 1.0f } );
	const float spectralScale = gpuMatrix3SpectralNorm( c0, c1, c2 );
	const float worldRadius = std::max( localSphere.w, 0.0f ) * spectralScale;
	const simd_float3 absC0 = simd_abs( c0 );
	const simd_float3 absC1 = simd_abs( c1 );
	const simd_float3 absC2 = simd_abs( c2 );
	const simd_float3 worldExt = absC0 * localExtent.x + absC1 * localExtent.y + absC2 * localExtent.z;
	outWorldSphere = simd_float4{ wc4.x, wc4.y, wc4.z, worldRadius };
	outWorldExtent = simd_float4{ worldExt.x, worldExt.y, worldExt.z, outWorldExtent.w };
#endif
}

} // namespace scene
} // namespace render
} // namespace engine

#undef ORRA_GS_FLOAT2
#undef ORRA_GS_FLOAT3
#undef ORRA_GS_FLOAT4
#undef ORRA_GS_FLOAT4X4
#undef ORRA_GS_INLINE
#undef ORRA_GS_THREAD
#undef ORRA_GS_CONST

#endif // ORRA_RENDER_SCENE_GPU_SCENE_H_INCLUDED
