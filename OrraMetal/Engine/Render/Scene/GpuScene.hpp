#pragma once
#ifndef ORRA_RENDER_SCENE_GPU_SCENE_HPP_INCLUDED
#define ORRA_RENDER_SCENE_GPU_SCENE_HPP_INCLUDED

// ============================================================================
// Unified GPU Scene Layer — Host C++20 Controller & Apple Metal 3.1 Backend
//
// Features:
//   - Strict mirrored JSON config (`Engine/Config/Render/Scene/gpu_scene_config.json`)
//     with zero artificial policy ceilings and 0-byte unattached opt-in
//   - ECS components (`RenderProxyComponent`, `MeshAssetComponent`,
//     `MaterialSlotComponent`, `DynamicLightComponent`) with strict resident
//     handle resolution (zero silent slot-0 fallbacks!), preserved
//     `clusterDagRootNode` + root count + entity generation, and O(1) revision
//     tracking (`TrackChanges` + pool routing fast-path)
//   - Prior-submitted-pose motion tracking (`prevWorldFromLocal` settles to zero
//     velocity when a moving proxy comes to rest; history invalidated on spawn,
//     slot reuse, and camera cuts)
//   - Lockless persistent GPU scene tables + ring-buffered dirty-range delta
//     uploader (0 B on stationary frames; pending uploads preserved across
//     encoder failures!)
//   - Split Two-Phase Frustum + Reversed-Z Hi-Z GPU culling:
//       * `encodePhase1VisibleCull` (vs prev Hi-Z -> Phase-1 draw list + deferred)
//       * Renderer rasterizes Phase-1 depth & builds current Hi-Z
//       * `encodePhase2DisocclusionCull` (vs current Hi-Z -> Phase-2 draw slice)
//   - GPU Instance-to-Cluster Remap (`GpuInstanceClusterRemap[]`) enabling
//     shared meshes/DAGs under distinct entities with per-instance transforms,
//     motion vectors, material overrides, and deformers
//   - Single unified scene hardware TLAS (`MTLAccelerationStructure`) owner
//   - Native `engine::tick::SystemScheduler`, `TickEffect`/`TickEnv`, typed
//     `EventBus` coarse batched events, and composable `engine::fx::Effect`s!
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Render/Scene/GpuScene.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::scene {

// ============================================================================
// 1. Strict Mirrored JSON Config (Render/Scene/gpu_scene_config.json)
// ============================================================================
struct GpuSceneConfig {
	bool enabled = true;
	uint32_t initialInstanceCapacity = 4096u;
	uint32_t maxInstanceCapacity = 262144u;
	uint32_t initialMeshBatchCapacity = 1024u;
	uint32_t maxMeshBatchCapacity = 65536u;
	uint32_t initialMaterialSlotCapacity = 512u;
	uint32_t maxMaterialSlotCapacity = 32768u;
	uint32_t initialLightCapacity = 256u;
	uint32_t maxLightCapacity = 16384u;
	uint32_t dirtyRangeMergeGapRecords = 4u;
	uint32_t frameRingDepth = 2u;
	bool enableTwoPhaseHiZCull = true;
	bool enableGpuBoundsUpdate = true;
	bool enableUnifiedTlas = false; // Opt-in hardware ray-tracing TLAS (0 RT bytes when false)
	uint32_t maxTlasBlasEntries = 4096u;
	uint32_t tlasMaxConsecutiveRefits = 16u;
	float tlasRefitDegradationRatio = 1.35f;
	float hiZDepthBias = 1e-4f;
	float minSubPixelExtentPx = 0.0f;

	[[nodiscard]] static engine::core::ConfigResult<GpuSceneConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		GpuSceneConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.initialInstanceCapacity = r.requireUintAtLeast( "initial_instance_capacity", 1u );
		cfg.maxInstanceCapacity = r.requireUintAtLeast( "max_instance_capacity", 1u );
		cfg.initialMeshBatchCapacity = r.requireUintAtLeast( "initial_mesh_batch_capacity", 1u );
		cfg.maxMeshBatchCapacity = r.requireUintAtLeast( "max_mesh_batch_capacity", 1u );
		cfg.initialMaterialSlotCapacity = r.requireUintAtLeast( "initial_material_slot_capacity", 1u );
		cfg.maxMaterialSlotCapacity = r.requireUintAtLeast( "max_material_slot_capacity", 1u );
		cfg.initialLightCapacity = r.requireUintAtLeast( "initial_light_capacity", 1u );
		cfg.maxLightCapacity = r.requireUintAtLeast( "max_light_capacity", 1u );
		cfg.dirtyRangeMergeGapRecords = r.requireUintAtLeast( "dirty_range_merge_gap_records", 0u );
		cfg.frameRingDepth = r.requireUint( "frame_ring_depth", 2u, 4u );
		cfg.enableTwoPhaseHiZCull = r.requireBool( "enable_two_phase_hiz_cull" );
		cfg.enableGpuBoundsUpdate = r.requireBool( "enable_gpu_bounds_update" );
		cfg.enableUnifiedTlas = r.requireBool( "enable_unified_tlas" );
		cfg.maxTlasBlasEntries = r.requireUintAtLeast( "max_tlas_blas_entries", 1u );
		cfg.tlasMaxConsecutiveRefits = r.requireUintAtLeast( "tlas_max_consecutive_refits", 1u );
		cfg.tlasRefitDegradationRatio = r.requireFloatAtLeast( "tlas_refit_degradation_ratio", 1.0f );
		cfg.hiZDepthBias = r.requireFloat( "hiz_depth_bias", 0.0f, 0.1f );
		cfg.minSubPixelExtentPx = r.requireFloat( "min_sub_pixel_extent_px", 0.0f, 64.0f );

		if ( r.ok() && cfg.initialInstanceCapacity > cfg.maxInstanceCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_instance_capacity",
					"initial_instance_capacity must be <= max_instance_capacity" );
		}
		if ( r.ok() && cfg.initialMeshBatchCapacity > cfg.maxMeshBatchCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_mesh_batch_capacity",
					"initial_mesh_batch_capacity must be <= max_mesh_batch_capacity" );
		}
		if ( r.ok() && cfg.initialMaterialSlotCapacity > cfg.maxMaterialSlotCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_material_slot_capacity",
					"initial_material_slot_capacity must be <= max_material_slot_capacity" );
		}
		if ( r.ok() && cfg.initialLightCapacity > cfg.maxLightCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_light_capacity",
					"initial_light_capacity must be <= max_light_capacity" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GpuSceneConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GpuSceneConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuSceneConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuSceneConfig>( "Render/Scene/GpuScene" );
	}
};

// ============================================================================
// 2. Opt-In ECS Components (Zero Overhead for Unattached Entities!)
// ============================================================================
struct RenderProxyComponent {
	using TrackChanges = void;

	simd_float4x4 worldFromLocal = matrix_identity_float4x4;
	simd_float3 localBoundsCenterCm{ 0.0f, 0.0f, 0.0f };
	float localBoundsRadiusCm = 50.0f;
	simd_float3 localBoundsExtentCm{ 50.0f, 50.0f, 50.0f };
	uint32_t flags =
		kGpuInstActive | kGpuInstVisible | kGpuInstStatic | kGpuInstCastShadow | kGpuInstRaytraceable;
	uint32_t blasHandle = kGpuSceneInvalidSlot;
	uint32_t rayMask = 0xFFu;
	uint32_t customDataOffset = 0u;
	uint32_t lodGroupId = 0u;
	float minLodDistCm = 0.0f;
	float maxLodDistCm = 0.0f;
};

struct MeshAssetComponent {
	using TrackChanges = void;

	uint32_t meshBatchId = kGpuSceneInvalidSlot;
	uint32_t clusterDagRootNode = kGpuSceneInvalidSlot;
	uint32_t clusterDagRootCount = 1u;
	uint32_t batchFlags = kGpuBatchNone;
};

struct MaterialSlotComponent {
	using TrackChanges = void;

	uint32_t materialSlotId = kGpuSceneInvalidSlot;
	uint32_t materialFlags = kGpuMatNone;
};

struct DynamicLightComponent {
	using TrackChanges = void;

	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	float radiusCm = 1000.0f;
	simd_float3 direction{ 0.0f, 0.0f, -1.0f };
	float innerConeCos = 0.9f;
	simd_float3 colorLinear{ 1.0f, 1.0f, 1.0f };
	float intensity = 10.0f;
	float outerConeCos = 0.7f;
	float areaWidthCm = 0.0f;
	float areaHeightCm = 0.0f;
	float shadowBias = 0.0015f;
	uint32_t kind = kGpuLightPoint;
	uint32_t flags = kGpuLightFlagEnabled | kGpuLightFlagDynamic;
	uint32_t shadowMapIndex = kGpuSceneInvalidSlot;
};

// ============================================================================
// 3. Typed Errors, Diagnostics, Coarse Batched Events & Frame Handoff PODs
// ============================================================================
enum class GpuSceneError : uint8_t {
	None = 0u,
	Disabled = 1u,
	NotInitialized = 2u,
	InvalidDevice = 3u,
	InvalidCommandBuffer = 4u,
	BlitEncoderCreationFailed = 5u,
	ComputeEncoderCreationFailed = 6u,
	AccelEncoderCreationFailed = 7u,
	BufferAllocationFailed = 8u,
	StagingOverflow = 9u,
	UnresolvedScenePayload = 10u,
	InvalidPhaseOrder = 11u,
	TlasBuildFailed = 12u,
	FrameNotFrozen = 13u,
};

enum class GpuSceneResolveIssue : uint8_t {
	MissingMeshComponent = 0u,
	UnresolvedMeshBatch = 1u,
	MissingMaterialComponent = 2u,
	UnresolvedMaterialSlot = 3u,
	InvalidClusterDagRootRange = 4u,
};

struct GpuSceneResolutionDiagnostic {
	uint32_t entityIndex = 0u;
	uint32_t entityGeneration = 0u;
	uint32_t logicalHandle = kGpuSceneInvalidSlot;
	GpuSceneResolveIssue issue = GpuSceneResolveIssue::MissingMeshComponent;
};

// Coarse per-batch EventBus payloads (NEVER 1 event per pixel/vertex/triangle!).
enum SceneWakeChangeFlag : uint32_t {
	kSceneWakeNone = 0u,
	kSceneWakeEcsDelta = 1u << 0u,
	kSceneWakeCameraMoved = 1u << 1u,
	kSceneWakeCameraCut = 1u << 2u,
	kSceneWakeResidencyChanged = 1u << 3u,
};

struct SceneDeltaWakeEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull; // 0 = auto-increment monotonically; nonzero = adopt caller's authoritative ticket
	uint32_t changeMask = kSceneWakeEcsDelta;
	uint32_t pad0 = 0u;
};

struct SceneProxyDeltaBatchEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull;
	uint32_t dirtyInstances = 0u;
	uint32_t settledRestingInstances = 0u;
	uint32_t removedInstances = 0u;
	uint32_t dirtyLights = 0u;
	uint32_t removedLights = 0u;
	uint32_t dirtyWorldBoundsCount = 0u;
	uint32_t unresolvedEntities = 0u;
	uint32_t cameraCut = 0u;
	uint32_t tlasAction = 0u;
};

struct ShadowCasterInvalidationBatchEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull;
	uint32_t dirtyBoundsCount = 0u;
	uint32_t staticInvalidatedBounds = 0u;
	uint32_t dynamicInvalidatedBounds = 0u;
	uint32_t fullStaticInvalidation = 0u;
};

struct LodPageDemandBatchEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull;
	uint32_t demandedPageCount = 0u;
	uint32_t highestDemandedPhysPage = 0u;
	uint32_t fallbackCount = 0u;
	uint32_t evictionCount = 0u;
};

struct SceneFrameFrozenEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull; // Canonical monotonic frame ticket shared with Renderer FrameInputsFrozenEvent!
	uint32_t ringSlot = 0u;
	uint32_t instanceHighWater = 0u;
	uint32_t activeInstanceCount = 0u;
	uint32_t activeLightCount = 0u;
	uint32_t pendingInstanceDirtyRecords = 0u;
	uint32_t pendingInstanceDirtyBytes = 0u;
	uint32_t cameraCut = 0u;
};

struct SceneGpuStageFailureEvent {
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull;
	uint32_t stageCode = 0u;
	uint32_t errorCode = 0u;
	uint32_t pendingUploadPreserved = 1u;
};

// World-space dirty sphere bounds retaining BOTH previous AND current bounds & shadow flags!
// Consumed directly by SoftCachedShadows::invalidateFromGpuSceneDirtyBounds().
struct GpuSceneDirtyWorldBounds {
	simd_float4 prevWorldSphere{ 0.0f, 0.0f, 0.0f, 0.0f };
	simd_float4 currWorldSphere{ 0.0f, 0.0f, 0.0f, 0.0f };
	uint32_t instanceSlot = 0u;
	uint32_t isStatic = 0u;
	uint8_t wasStatic = 0u;
	uint8_t prevCastShadow = 0u;
	uint8_t currCastShadow = 0u;
	uint8_t materialShadowChanged = 0u;
	uint8_t hasPrevBounds = 0u;
	uint8_t hasCurrBounds = 0u;
	uint16_t pad0 = 0u;
};

struct GpuSceneCamera {
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 forward{ 1.0f, 0.0f, 0.0f };
	simd_float3 right{ 0.0f, -1.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	float focalLengthMm = 50.0f;
	float sensorHeightMm = 24.0f;
	float viewportWidthPx = 1920.0f;
	float viewportHeightPx = 1080.0f;
	float nearPlaneCm = 10.0f;
	float farPlaneCm = 500000.0f;

	[[nodiscard]] static GpuSceneCamera lookAt( simd_float3 eyeCm, simd_float3 targetCm, float focalMm = 50.0f,
												float vpW = 1920.0f, float vpH = 1080.0f,
												float sensorHMm = 24.0f ) noexcept {
		GpuSceneCamera cam{};
		cam.positionCm = eyeCm;
		cam.focalLengthMm = focalMm;
		cam.sensorHeightMm = sensorHMm;
		cam.viewportWidthPx = vpW;
		cam.viewportHeightPx = vpH;
		const simd_float3 f = simd_normalize( targetCm - eyeCm );
		const simd_float3 worldUp =
			( std::fabs( f.z ) > 0.99f ) ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
		cam.forward = f;
		cam.right = simd_normalize( simd_cross( f, worldUp ) );
		cam.up = simd_cross( cam.right, cam.forward );
		return cam;
	}

	[[nodiscard]] float projP11() const noexcept {
		return ( 2.0f * std::max( focalLengthMm, 1.0f ) ) / std::max( sensorHeightMm, 1.0f );
	}

	[[nodiscard]] simd_float4x4 viewProjMatrix() const noexcept {
		const float aspect = std::max( viewportWidthPx, 1.0f ) / std::max( viewportHeightPx, 1.0f );
		const float p11 = projP11();
		const float p00 = p11 / aspect;
		const float tx = -simd_dot( right, positionCm );
		const float ty = -simd_dot( up, positionCm );
		const float tz = -simd_dot( forward, positionCm );
		const simd_float4x4 view{
			simd_float4{ right.x, up.x, forward.x, 0.0f },
			simd_float4{ right.y, up.y, forward.y, 0.0f },
			simd_float4{ right.z, up.z, forward.z, 0.0f },
			simd_float4{ tx, ty, tz, 1.0f },
		};
		const float n = std::max( nearPlaneCm, 1.0f );
		const float f = std::max( farPlaneCm, n + 100.0f );
		const float a = -n / ( f - n );
		const float b = ( f * n ) / ( f - n );
		const simd_float4x4 proj{
			simd_float4{ p00, 0.0f, 0.0f, 0.0f },
			simd_float4{ 0.0f, p11, 0.0f, 0.0f },
			simd_float4{ 0.0f, 0.0f, a, 1.0f },
			simd_float4{ 0.0f, 0.0f, b, 0.0f },
		};
		return simd_mul( proj, view );
	}

	static void extractFrustumPlanes( const simd_float4x4& vp, simd_float4 outPlanes[6] ) noexcept {
		const simd_float4 row0{ vp.columns[0].x, vp.columns[1].x, vp.columns[2].x, vp.columns[3].x };
		const simd_float4 row1{ vp.columns[0].y, vp.columns[1].y, vp.columns[2].y, vp.columns[3].y };
		const simd_float4 row2{ vp.columns[0].z, vp.columns[1].z, vp.columns[2].z, vp.columns[3].z };
		const simd_float4 row3{ vp.columns[0].w, vp.columns[1].w, vp.columns[2].w, vp.columns[3].w };
		auto normPlane = []( simd_float4 pl ) noexcept -> simd_float4 {
			const float len = simd_length( pl.xyz );
			return ( len > 1e-6f ) ? ( pl / len ) : pl;
		};
		outPlanes[0] = normPlane( row3 + row0 ); // left
		outPlanes[1] = normPlane( row3 - row0 ); // right
		outPlanes[2] = normPlane( row3 + row1 ); // bottom
		outPlanes[3] = normPlane( row3 - row1 ); // top
		outPlanes[4] = normPlane( row3 - row2 ); // near (Reversed-Z z <= w)
		outPlanes[5] = normPlane( row2 );		 // far  (Reversed-Z z >= 0)
	}
};

enum class GpuTlasUpdateAction : uint8_t {
	kNone = 0u,
	kRefit = 1u,
	kRebuild = 2u,
};

struct GpuSceneSyncStats {
	uint32_t dirtyInstances = 0u;
	uint32_t settledRestingInstances = 0u;
	uint32_t removedInstances = 0u;
	uint32_t dirtyLights = 0u;
	uint32_t removedLights = 0u;
	uint32_t unresolvedEntities = 0u;
	bool cameraCut = false;
	bool fastPathSkipped = false;
};

#if defined( __OBJC__ ) && defined( __APPLE__ )
// Complete Frame-Owned GPU Consumer Handoff Struct for the Renderer & VisBuffer Owner.
// Gives downstream passes direct GPU access to persistent scene tables, visible instances,
// Phase-1/Phase-2 slice ranges, instance-to-cluster remap (for shared meshes!), indirect
// counts/dispatch args, and THE single unified scene TLAS per frame!
struct GpuSceneFrameHandoff {
	id<MTLBuffer> instanceBuffer = nil;			   // GpuInstanceRecord[] (cm; prevWorldFromLocal = prior submitted)
	id<MTLBuffer> meshBatchBuffer = nil;		   // GpuMeshletBatchRecord[] (with clusterDagRootNode/Count)
	id<MTLBuffer> materialSlotBuffer = nil;		   // GpuMaterialSlotRecord[]
	id<MTLBuffer> lightBuffer = nil;			   // GpuLightRecord[]
	id<MTLBuffer> simpleVisibleRefsBuffer = nil;   // GpuVisibleInstanceRef[]
	id<MTLBuffer> simpleIndirectDrawsBuffer = nil; // GpuDrawIndexedIndirectArgs[]
	id<MTLBuffer> simpleSummaryArgsBuffer = nil;   // GpuDrawIndexedIndirectArgs (instanceCount = count)
	id<MTLBuffer> simpleDispatchArgsBuffer = nil;  // GpuDispatchIndirectArgs
	id<MTLBuffer> simplePhaseRangeBuffer = nil;	   // GpuPhaseDrawRange (phase1Count, phase2Offset, phase2Count)
	id<MTLBuffer> complexVisibleRefsBuffer = nil;  // GpuVisibleInstanceRef[]
	id<MTLBuffer> complexIndirectDrawsBuffer = nil;
	id<MTLBuffer> complexSummaryArgsBuffer = nil;
	id<MTLBuffer> complexDispatchArgsBuffer = nil;
	id<MTLBuffer> complexPhaseRangeBuffer = nil;
	id<MTLBuffer> phase2CandidatesBuffer = nil;
	id<MTLBuffer> phase2DispatchArgsBuffer = nil;
	id<MTLBuffer> instanceClusterRemapBuffer = nil; // GpuInstanceClusterRemap[] (shared meshes -> distinct entities!)
	id<MTLBuffer> remapDispatchArgsBuffer = nil;
	id<MTLBuffer> countersBuffer = nil;			   // GpuSceneCounters (incl. remapEntryCount)
	id<MTLAccelerationStructure> unifiedTlas = nil;
	NSArray<id<MTLAccelerationStructure>>* blasArray = nil;
	uint64_t frameIndex = 0ull;
	uint64_t frameRevision = 0ull; // Canonical frame ticket matching SceneFrameFrozenEvent::frameRevision!
	id<MTLSharedEvent> completionEvent = nil;
	uint32_t ringSlot = 0u;
	uint32_t instanceHighWater = 0u;
	uint32_t activeInstanceCount = 0u;
	uint32_t activeLightCount = 0u;
	uint32_t materialSlotHighWater = 0u;
	uint32_t lightSlotHighWater = 0u;
	uint32_t maxRemapEntries = 0u;
	uint64_t fenceTicket = 0ull;
	float metersPerUnit = kGpuSceneMetersPerUnit;
	bool cameraCut = false;
	bool frozen = false;
};
#endif

// ============================================================================
// 4. Unified GpuScene Class
// ============================================================================
class GpuScene {
	static constexpr uint32_t kMaxRingDepth = 4u;

	struct WorldAabb {
		simd_float3 bmin{ 0.0f, 0.0f, 0.0f };
		simd_float3 bmax{ 0.0f, 0.0f, 0.0f };
		bool valid = false;

		[[nodiscard]] float surfaceArea() const noexcept {
			if ( !valid ) {
				return 0.0f;
			}
			const simd_float3 d = simd_max( bmax - bmin, simd_float3{ 0.0f, 0.0f, 0.0f } );
			return 2.0f * ( d.x * d.y + d.y * d.z + d.z * d.x );
		}
	};

	struct BlasMeta {
		WorldAabb localBounds{};
		uint32_t triangleCount = 0u;
		uint64_t rawBytes = 0ull;
		uint64_t compactedBytes = 0ull;
		bool compacted = false;
	};

	static bool matricesBitEqual( const simd_float4x4& a, const simd_float4x4& b ) noexcept {
		return std::memcmp( &a, &b, sizeof( simd_float4x4 ) ) == 0;
	}

	static void setBit( std::vector<uint64_t>& words, uint32_t idx ) noexcept {
		const size_t w = size_t( idx >> 6u );
		if ( w < words.size() ) {
			words[w] |= ( uint64_t( 1 ) << ( idx & 63u ) );
		}
	}

	static void clearBit( std::vector<uint64_t>& words, uint32_t idx ) noexcept {
		const size_t w = size_t( idx >> 6u );
		if ( w < words.size() ) {
			words[w] &= ~( uint64_t( 1 ) << ( idx & 63u ) );
		}
	}

	static bool testBit( const std::vector<uint64_t>& words, uint32_t idx ) noexcept {
		const size_t w = size_t( idx >> 6u );
		return ( w < words.size() ) && ( ( words[w] >> ( idx & 63u ) ) & 1ull ) != 0ull;
	}

	static size_t bitWordCount( uint32_t cap ) noexcept { return ( size_t( cap ) + 63u ) / 64u; }

	static WorldAabb mergeAabb( const WorldAabb& a, const WorldAabb& b ) noexcept {
		if ( !a.valid ) {
			return b;
		}
		if ( !b.valid ) {
			return a;
		}
		return WorldAabb{ simd_min( a.bmin, b.bmin ), simd_max( a.bmax, b.bmax ), true };
	}

	static WorldAabb transformAabb( const simd_float4x4& m, const WorldAabb& localB ) noexcept {
		if ( !localB.valid ) {
			return WorldAabb{};
		}
		const simd_float3 c = 0.5f * ( localB.bmin + localB.bmax );
		const simd_float3 e = 0.5f * ( localB.bmax - localB.bmin );
		const simd_float4 wc = simd_mul( m, simd_float4{ c.x, c.y, c.z, 1.0f } );
		const simd_float3 we = simd_abs( m.columns[0].xyz ) * e.x + simd_abs( m.columns[1].xyz ) * e.y +
							   simd_abs( m.columns[2].xyz ) * e.z;
		return WorldAabb{ wc.xyz - we, wc.xyz + we, true };
	}

	// Non-destructive coalesced dirty-range scanner (NEVER wipes dirty bits before encode succeeds!).
	static uint32_t scanCoalescedDirtyRanges( const std::vector<uint64_t>& bits, uint32_t strideBytes,
											  uint32_t mergeGap, uint32_t highWater,
											  std::vector<GpuDirtyRange>& outRanges,
											  std::vector<uint32_t>* outIndices ) noexcept {
		outRanges.clear();
		if ( outIndices != nullptr ) {
			outIndices->clear();
		}
		uint32_t totalRecords = 0u;
		const size_t wordLimit = std::min( bits.size(), bitWordCount( highWater ) );
		bool inRange = false;
		uint32_t rStart = 0u;
		uint32_t rEnd = 0u;

		for ( size_t w = 0u; w < wordLimit; ++w ) {
			uint64_t mask = bits[w];
			if ( mask == 0ull ) {
				continue;
			}
			const uint32_t base = static_cast<uint32_t>( w << 6u );
			while ( mask != 0ull ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= ( mask - 1ull );
				const uint32_t idx = base + bit;
				if ( idx >= highWater ) {
					break;
				}
				if ( outIndices != nullptr ) {
					outIndices->push_back( idx );
				}
				if ( !inRange ) {
					inRange = true;
					rStart = idx;
					rEnd = idx + 1u;
				} else if ( idx <= rEnd + mergeGap ) {
					rEnd = idx + 1u;
				} else {
					const uint32_t cnt = rEnd - rStart;
					outRanges.push_back( GpuDirtyRange{ rStart, cnt, rStart * strideBytes, cnt * strideBytes } );
					totalRecords += cnt;
					rStart = idx;
					rEnd = idx + 1u;
				}
			}
		}
		if ( inRange ) {
			const uint32_t cnt = rEnd - rStart;
			outRanges.push_back( GpuDirtyRange{ rStart, cnt, rStart * strideBytes, cnt * strideBytes } );
			totalRecords += cnt;
		}
		return totalRecords;
	}

	static void clearBitWords( std::vector<uint64_t>& bits, uint32_t highWater ) noexcept {
		const size_t wordLimit = std::min( bits.size(), bitWordCount( highWater ) );
		for ( size_t w = 0u; w < wordLimit; ++w ) {
			bits[w] = 0ull;
		}
	}

	void updateInstanceClassification( uint32_t slot ) noexcept {
		const bool wasSimple = testBit( simpleStaticMask_, slot );
		const bool wasComplex = testBit( complexDynamicMask_, slot );
		if ( wasSimple && simpleStaticCount_ > 0u ) {
			--simpleStaticCount_;
		}
		if ( wasComplex && complexDynamicCount_ > 0u ) {
			--complexDynamicCount_;
		}
		clearBit( simpleStaticMask_, slot );
		clearBit( complexDynamicMask_, slot );

		const auto& inst = instances_[slot];
		if ( ( inst.flags & kGpuInstActive ) == 0u ) {
			return;
		}
		const uint32_t batchFlags =
			( inst.meshBatchId < meshBatchHighWater_ && meshBatchResident_[inst.meshBatchId] != 0u )
				? meshBatches_[inst.meshBatchId].batchFlags
				: 0u;
		const uint32_t matFlags =
			( inst.materialSlotId < materialHighWater_ && materialSlotResident_[inst.materialSlotId] != 0u )
				? materialSlots_[inst.materialSlotId].flags
				: 0u;
		if ( gpuInstanceIsComplex( inst.flags, batchFlags, matFlags ) ) {
			setBit( complexDynamicMask_, slot );
			++complexDynamicCount_;
		} else {
			setBit( simpleStaticMask_, slot );
			++simpleStaticCount_;
		}
	}

	void markInstanceDirtyInternal( uint32_t slot ) noexcept {
		setBit( dirtyInstanceBits_, slot );
		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			setBit( slotDirtyInstanceBits_[s], slot );
		}
		++deltaRevision_;
		instances_[slot].dirtyRevision = deltaRevision_;
	}

	void markLightDirtyInternal( uint32_t slot ) noexcept {
		setBit( dirtyLightBits_, slot );
		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			setBit( slotDirtyLightBits_[s], slot );
		}
	}

	void markMeshBatchDirtyInternal( uint32_t batchId ) noexcept {
		setBit( dirtyMeshBatchBits_, batchId );
		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			setBit( slotDirtyMeshBatchBits_[s], batchId );
		}
	}

	void markMaterialDirtyInternal( uint32_t slotId ) noexcept {
		setBit( dirtyMaterialBits_, slotId );
		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			setBit( slotDirtyMaterialBits_[s], slotId );
		}
	}

	void recordMovedThisFrame( uint32_t slot ) noexcept {
		if ( slot < slotMarkedMovedCurr_.size() && slotMarkedMovedCurr_[slot] == 0u ) {
			slotMarkedMovedCurr_[slot] = 1u;
			movedSlotsCurrFrame_.push_back( slot );
		}
	}

	void recordCreatedThisFrame( uint32_t slot ) noexcept {
		if ( slot < slotMarkedCreatedCurr_.size() && slotMarkedCreatedCurr_[slot] == 0u ) {
			slotMarkedCreatedCurr_[slot] = 1u;
			newlyCreatedCurrFrame_.push_back( slot );
		}
	}

	void ensureCpuInstanceCapacity( uint32_t minCap ) {
		if ( minCap <= instanceCapacity_ ) {
			return;
		}
		const uint32_t nextCap = std::min( std::max( minCap, instanceCapacity_ * 2u ), cfg_.maxInstanceCapacity );
		if ( nextCap < minCap ) {
			throw std::length_error( "GpuScene instance capacity reached configured max_instance_capacity" );
		}
		instances_.resize( nextCap );
		submittedWorldFromLocal_.resize( nextCap, matrix_identity_float4x4 );
		slotHistoryEligible_.resize( nextCap, 0u );
		slotMarkedMovedCurr_.resize( nextCap, 0u );
		slotMarkedCreatedCurr_.resize( nextCap, 0u );
		slotOwnerEntity_.resize( nextCap );
		slotProxyRev_.resize( nextCap, 0ull );
		slotMeshRev_.resize( nextCap, 0ull );
		slotMatRev_.resize( nextCap, 0ull );
		slotSeenEpoch_.resize( nextCap, 0ull );
		tlasSlotInDense_.resize( nextCap, kGpuSceneInvalidSlot );
		tlasBuildAabbs_.resize( nextCap );
		tlasCurrAabbs_.resize( nextCap );
		dirtyInstanceBits_.resize( bitWordCount( nextCap ), 0ull );
		for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
			slotDirtyInstanceBits_[s].resize( bitWordCount( nextCap ), 0ull );
		}
		simpleStaticMask_.resize( bitWordCount( nextCap ), 0ull );
		complexDynamicMask_.resize( bitWordCount( nextCap ), 0ull );
		dirtyInstanceRanges_.reserve( nextCap );
		slotUploadInstanceRanges_.reserve( nextCap );
		dirtyInstanceIndices_.reserve( nextCap );
		dirtyWorldBounds_.reserve( nextCap );
		movedSlotsPrevFrame_.reserve( nextCap );
		movedSlotsCurrFrame_.reserve( nextCap );
		newlyCreatedCurrFrame_.reserve( nextCap );
		cpuSimpleVisible_.reserve( nextCap );
		cpuComplexVisible_.reserve( nextCap );
		cpuSimpleDraws_.reserve( nextCap );
		cpuComplexDraws_.reserve( nextCap );
		tlasDenseSlots_.reserve( nextCap );
		instanceCapacity_ = nextCap;
	}

	void ensureCpuLightCapacity( uint32_t minCap ) {
		if ( minCap <= lightCapacity_ ) {
			return;
		}
		const uint32_t nextCap = std::min( std::max( minCap, lightCapacity_ * 2u ), cfg_.maxLightCapacity );
		if ( nextCap < minCap ) {
			throw std::length_error( "GpuScene light capacity reached configured max_light_capacity" );
		}
		lights_.resize( nextCap );
		lightOwnerEntity_.resize( nextCap );
		lightRev_.resize( nextCap, 0ull );
		lightSeenEpoch_.resize( nextCap, 0ull );
		dirtyLightBits_.resize( bitWordCount( nextCap ), 0ull );
		for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
			slotDirtyLightBits_[s].resize( bitWordCount( nextCap ), 0ull );
		}
		dirtyLightRanges_.reserve( nextCap );
		slotUploadLightRanges_.reserve( nextCap );
		lightCapacity_ = nextCap;
	}

	void updateTlasDirtyForInstance( uint32_t slot, bool wasRaytraceable, uint32_t oldBlas,
									 bool nowRaytraceable, uint32_t newBlas ) noexcept {
		if ( !cfg_.enableUnifiedTlas ) {
			return;
		}
		const bool validOld = wasRaytraceable && oldBlas < blasMeta_.size();
		const bool validNew = nowRaytraceable && newBlas < blasMeta_.size();
		if ( validOld != validNew || ( validNew && oldBlas != newBlas ) ) {
			tlasTopologyDirty_ = true;
		}
		if ( validNew ) {
			tlasCurrAabbs_[slot] = transformAabb( instances_[slot].worldFromLocal, blasMeta_[newBlas].localBounds );
			tlasTransformsDirty_ = true;
		} else {
			tlasCurrAabbs_[slot] = WorldAabb{};
		}
	}

	bool shadowAffectsClass( uint32_t instFlags ) const noexcept {
		return ( instFlags & kGpuInstStatic ) != 0u && ( instFlags & kGpuInstComplexMask ) == 0u;
	}

public:
	GpuScene() = default;

	// Initializes CPU persistent tables from strict mirrored GpuSceneConfig.
	// When cfg.enabled == false, guarantees 0 bytes allocated (strict opt-in!).
	bool initializeCpu( const GpuSceneConfig& cfg ) {
		cfg_ = cfg;
		initializedCpu_ = false;
		instances_.clear();
		submittedWorldFromLocal_.clear();
		slotHistoryEligible_.clear();
		slotMarkedMovedCurr_.clear();
		slotMarkedCreatedCurr_.clear();
		movedSlotsPrevFrame_.clear();
		movedSlotsCurrFrame_.clear();
		newlyCreatedCurrFrame_.clear();
		meshBatches_.clear();
		meshBatchResident_.clear();
		materialSlots_.clear();
		materialSlotResident_.clear();
		lights_.clear();
		dirtyInstanceBits_.clear();
		dirtyLightBits_.clear();
		dirtyMeshBatchBits_.clear();
		dirtyMaterialBits_.clear();
		for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
			slotDirtyInstanceBits_[s].clear();
			slotDirtyLightBits_[s].clear();
			slotDirtyMeshBatchBits_[s].clear();
			slotDirtyMaterialBits_[s].clear();
		}
		simpleStaticMask_.clear();
		complexDynamicMask_.clear();
		entityToInstanceSlot_.clear();
		entityToLightSlot_.clear();
		slotOwnerEntity_.clear();
		lightOwnerEntity_.clear();
		slotProxyRev_.clear();
		slotMeshRev_.clear();
		slotMatRev_.clear();
		slotSeenEpoch_.clear();
		lightRev_.clear();
		lightSeenEpoch_.clear();
		freeInstanceSlots_.clear();
		freeLightSlots_.clear();
		dirtyInstanceRanges_.clear();
		slotUploadInstanceRanges_.clear();
		dirtyInstanceIndices_.clear();
		dirtyLightRanges_.clear();
		slotUploadLightRanges_.clear();
		dirtyMeshBatchRanges_.clear();
		slotUploadMeshBatchRanges_.clear();
		dirtyMaterialRanges_.clear();
		slotUploadMaterialRanges_.clear();
		dirtyWorldBounds_.clear();
		resolutionDiagnostics_.clear();
		cpuSimpleVisible_.clear();
		cpuComplexVisible_.clear();
		cpuSimpleDraws_.clear();
		cpuComplexDraws_.clear();
		blasMeta_.clear();
		tlasDenseSlots_.clear();
		tlasSlotInDense_.clear();
		tlasBuildAabbs_.clear();
		tlasCurrAabbs_.clear();

		instanceCapacity_ = 0u;
		meshBatchCapacity_ = 0u;
		materialCapacity_ = 0u;
		lightCapacity_ = 0u;
		instanceHighWater_ = 0u;
		meshBatchHighWater_ = 0u;
		materialHighWater_ = 0u;
		lightHighWater_ = 0u;
		activeInstanceCount_ = 0u;
		activeLightCount_ = 0u;
		simpleStaticCount_ = 0u;
		complexDynamicCount_ = 0u;
		syncEpoch_ = 0ull;
		deltaRevision_ = 0u;
		frameCounter_ = 0u;
		frozenFrameIndex_ = 0ull;
		frameRevision_ = 0ull;
		lastSubmittedFrameRevision_ = 0ull;
		frameFrozen_ = false;
		lastSyncWasCameraCut_ = false;
#if defined( __OBJC__ ) && defined( __APPLE__ )
		hasSubmittedHandoff_ = false;
		for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
			submittedHandoffs_[s] = GpuSceneFrameHandoff{};
		}
#endif
		lastProxyRouting_ = { 0ull, 0ull };
		lastMeshRouting_ = { 0ull, 0ull };
		lastMaterialRouting_ = { 0ull, 0ull };
		lastLightRouting_ = { 0ull, 0ull };
		hasSyncedOnce_ = false;
		tlasBuilt_ = false;
		tlasTopologyDirty_ = false;
		tlasTransformsDirty_ = false;
		tlasRebuildCount_ = 0u;
		tlasRefitCount_ = 0u;
		tlasConsecutiveRefits_ = 0u;
		tlasActiveInstances_ = 0u;

		if ( !cfg_.enabled ) {
			instances_.shrink_to_fit();
			meshBatches_.shrink_to_fit();
			materialSlots_.shrink_to_fit();
			lights_.shrink_to_fit();
			return true;
		}

		ringDepth_ = std::clamp( cfg_.frameRingDepth, 2u, kMaxRingDepth );
		instanceCapacity_ = cfg_.initialInstanceCapacity;
		meshBatchCapacity_ = cfg_.initialMeshBatchCapacity;
		materialCapacity_ = cfg_.initialMaterialSlotCapacity;
		lightCapacity_ = cfg_.initialLightCapacity;

		instances_.resize( instanceCapacity_ );
		submittedWorldFromLocal_.assign( instanceCapacity_, matrix_identity_float4x4 );
		slotHistoryEligible_.assign( instanceCapacity_, 0u );
		slotMarkedMovedCurr_.assign( instanceCapacity_, 0u );
		slotMarkedCreatedCurr_.assign( instanceCapacity_, 0u );
		movedSlotsPrevFrame_.reserve( instanceCapacity_ );
		movedSlotsCurrFrame_.reserve( instanceCapacity_ );
		newlyCreatedCurrFrame_.reserve( instanceCapacity_ );

		meshBatches_.resize( meshBatchCapacity_ );
		meshBatchResident_.assign( meshBatchCapacity_, 0u );
		materialSlots_.resize( materialCapacity_ );
		materialSlotResident_.assign( materialCapacity_, 0u );
		lights_.resize( lightCapacity_ );

		dirtyInstanceBits_.assign( bitWordCount( instanceCapacity_ ), 0ull );
		dirtyLightBits_.assign( bitWordCount( lightCapacity_ ), 0ull );
		dirtyMeshBatchBits_.assign( bitWordCount( meshBatchCapacity_ ), 0ull );
		dirtyMaterialBits_.assign( bitWordCount( materialCapacity_ ), 0ull );
		for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
			slotDirtyInstanceBits_[s].assign( bitWordCount( instanceCapacity_ ), 0ull );
			slotDirtyLightBits_[s].assign( bitWordCount( lightCapacity_ ), 0ull );
			slotDirtyMeshBatchBits_[s].assign( bitWordCount( meshBatchCapacity_ ), 0ull );
			slotDirtyMaterialBits_[s].assign( bitWordCount( materialCapacity_ ), 0ull );
		}
		simpleStaticMask_.assign( bitWordCount( instanceCapacity_ ), 0ull );
		complexDynamicMask_.assign( bitWordCount( instanceCapacity_ ), 0ull );

		entityToInstanceSlot_.assign( instanceCapacity_, kGpuSceneInvalidSlot );
		entityToLightSlot_.assign( lightCapacity_, kGpuSceneInvalidSlot );
		slotOwnerEntity_.assign( instanceCapacity_, engine::ecs::Entity{} );
		lightOwnerEntity_.assign( lightCapacity_, engine::ecs::Entity{} );
		slotProxyRev_.assign( instanceCapacity_, 0ull );
		slotMeshRev_.assign( instanceCapacity_, 0ull );
		slotMatRev_.assign( instanceCapacity_, 0ull );
		slotSeenEpoch_.assign( instanceCapacity_, 0ull );
		lightRev_.assign( lightCapacity_, 0ull );
		lightSeenEpoch_.assign( lightCapacity_, 0ull );

		freeInstanceSlots_.reserve( instanceCapacity_ );
		freeLightSlots_.reserve( lightCapacity_ );
		dirtyInstanceRanges_.reserve( instanceCapacity_ );
		slotUploadInstanceRanges_.reserve( instanceCapacity_ );
		dirtyInstanceIndices_.reserve( instanceCapacity_ );
		dirtyLightRanges_.reserve( lightCapacity_ );
		slotUploadLightRanges_.reserve( lightCapacity_ );
		slotUploadMeshBatchRanges_.reserve( meshBatchCapacity_ );
		slotUploadMaterialRanges_.reserve( materialCapacity_ );
		dirtyMeshBatchRanges_.reserve( meshBatchCapacity_ );
		dirtyMaterialRanges_.reserve( materialCapacity_ );
		dirtyWorldBounds_.reserve( instanceCapacity_ );
		resolutionDiagnostics_.reserve( 64u );
		cpuSimpleVisible_.reserve( instanceCapacity_ );
		cpuComplexVisible_.reserve( instanceCapacity_ );
		cpuSimpleDraws_.reserve( instanceCapacity_ );
		cpuComplexDraws_.reserve( instanceCapacity_ );

		blasMeta_.reserve( cfg_.maxTlasBlasEntries );
		tlasDenseSlots_.reserve( instanceCapacity_ );
		tlasSlotInDense_.assign( instanceCapacity_, kGpuSceneInvalidSlot );
		tlasBuildAabbs_.resize( instanceCapacity_ );
		tlasCurrAabbs_.resize( instanceCapacity_ );

		initializedCpu_ = true;
		return true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled && initializedCpu_; }
	[[nodiscard]] const GpuSceneConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] bool isMeshBatchResident( uint32_t batchId ) const noexcept {
		return batchId < meshBatchHighWater_ && meshBatchResident_[batchId] != 0u;
	}
	[[nodiscard]] bool isMaterialSlotResident( uint32_t slotId ) const noexcept {
		return slotId < materialHighWater_ && materialSlotResident_[slotId] != 0u;
	}

	// Registers or updates a resident meshlet batch record at `batchId`.
	uint32_t setMeshBatch( uint32_t batchId, const GpuMeshletBatchRecord& rec ) {
		if ( !isEnabled() ) {
			return kGpuSceneInvalidSlot;
		}
		if ( batchId >= meshBatchCapacity_ ) {
			const uint32_t nextCap =
				std::min( std::max( batchId + 1u, meshBatchCapacity_ * 2u ), cfg_.maxMeshBatchCapacity );
			if ( nextCap <= batchId ) {
				throw std::length_error( "GpuScene mesh batch index exceeds max_mesh_batch_capacity" );
			}
			meshBatches_.resize( nextCap );
			meshBatchResident_.resize( nextCap, 0u );
			dirtyMeshBatchBits_.resize( bitWordCount( nextCap ), 0ull );
			for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
				slotDirtyMeshBatchBits_[s].resize( bitWordCount( nextCap ), 0ull );
			}
			dirtyMeshBatchRanges_.reserve( nextCap );
			slotUploadMeshBatchRanges_.reserve( nextCap );
			meshBatchCapacity_ = nextCap;
		}
		meshBatches_[batchId] = rec;
		meshBatchResident_[batchId] = 1u;
		const bool updatedExisting = ( batchId < meshBatchHighWater_ );
		meshBatchHighWater_ = std::max( meshBatchHighWater_, batchId + 1u );
		markMeshBatchDirtyInternal( batchId );
		if ( updatedExisting ) {
			for ( uint32_t i = 0u; i < instanceHighWater_; ++i ) {
				if ( ( instances_[i].flags & kGpuInstActive ) != 0u && instances_[i].meshBatchId == batchId ) {
					updateInstanceClassification( i );
				}
			}
		}
		return batchId;
	}

	uint32_t addMeshBatch( const GpuMeshletBatchRecord& rec ) {
		return setMeshBatch( meshBatchHighWater_, rec );
	}

	// Registers or updates a resident material slot record at `slotId`.
	// If shadow-affecting flags (alpha mask, foliage, two-sided) changed, emits selective shadow
	// invalidation bounds for EVERY active instance referencing this material slot!
	uint32_t setMaterialSlot( uint32_t slotId, const GpuMaterialSlotRecord& rec ) {
		if ( !isEnabled() ) {
			return kGpuSceneInvalidSlot;
		}
		if ( slotId >= materialCapacity_ ) {
			const uint32_t nextCap =
				std::min( std::max( slotId + 1u, materialCapacity_ * 2u ), cfg_.maxMaterialSlotCapacity );
			if ( nextCap <= slotId ) {
				throw std::length_error( "GpuScene material slot index exceeds max_material_slot_capacity" );
			}
			materialSlots_.resize( nextCap );
			materialSlotResident_.resize( nextCap, 0u );
			dirtyMaterialBits_.resize( bitWordCount( nextCap ), 0ull );
			for ( uint32_t s = 0u; s < kMaxRingDepth; ++s ) {
				slotDirtyMaterialBits_[s].resize( bitWordCount( nextCap ), 0ull );
			}
			dirtyMaterialRanges_.reserve( nextCap );
			slotUploadMaterialRanges_.reserve( nextCap );
			materialCapacity_ = nextCap;
		}
		const bool hadPrev = ( slotId < materialHighWater_ && materialSlotResident_[slotId] != 0u );
		const uint32_t oldFlags = hadPrev ? materialSlots_[slotId].flags : 0u;
		const float oldCutoff = hadPrev ? materialSlots_[slotId].alphaCutoff : 0.0f;
		const bool shadowOpticsChanged =
			hadPrev && ( ( ( oldFlags ^ rec.flags ) & ( kGpuMatAlphaMasked | kGpuMatTwoSided | kGpuMatFoliage ) ) != 0u ||
						 oldCutoff != rec.alphaCutoff );

		materialSlots_[slotId] = rec;
		materialSlotResident_[slotId] = 1u;
		materialHighWater_ = std::max( materialHighWater_, slotId + 1u );
		markMaterialDirtyInternal( slotId );
		if ( hadPrev ) {
			for ( uint32_t i = 0u; i < instanceHighWater_; ++i ) {
				if ( ( instances_[i].flags & kGpuInstActive ) != 0u && instances_[i].materialSlotId == slotId ) {
					updateInstanceClassification( i );
					if ( shadowOpticsChanged && ( instances_[i].flags & kGpuInstCastShadow ) != 0u ) {
						const bool isStat = shadowAffectsClass( instances_[i].flags );
						dirtyWorldBounds_.push_back( GpuSceneDirtyWorldBounds{
							instances_[i].worldBoundSphere, instances_[i].worldBoundSphere, i, isStat ? 1u : 0u,
							isStat ? uint8_t( 1u ) : uint8_t( 0u ), 1u, 1u, 1u, 1u, 1u, 0u } );
					}
				}
			}
		}
		return slotId;
	}

	uint32_t addMaterialSlot( const GpuMaterialSlotRecord& rec ) {
		return setMaterialSlot( materialHighWater_, rec );
	}

	// Direct proxy upsert for non-ECS producers (strict resident validation; zero silent slot-0 fallback!).
	uint32_t upsertInstance( uint32_t slot, const GpuInstanceRecord& rec, bool cameraCut = false ) {
		if ( !isEnabled() ) {
			return kGpuSceneInvalidSlot;
		}
		if ( !isMeshBatchResident( rec.meshBatchId ) || !isMaterialSlotResident( rec.materialSlotId ) ) {
			return kGpuSceneInvalidSlot;
		}
		if ( slot == kGpuSceneInvalidSlot ) {
			if ( !freeInstanceSlots_.empty() ) {
				slot = freeInstanceSlots_.back();
				freeInstanceSlots_.pop_back();
			} else {
				slot = instanceHighWater_;
			}
		}
		ensureCpuInstanceCapacity( slot + 1u );
		const bool wasActive = ( instances_[slot].flags & kGpuInstActive ) != 0u;
		const bool wasRt = wasActive && ( ( instances_[slot].flags & kGpuInstRaytraceable ) != 0u );
		const bool wasStat = wasActive && shadowAffectsClass( instances_[slot].flags );
		const bool prevCast = wasActive && ( ( instances_[slot].flags & kGpuInstCastShadow ) != 0u );
		const uint32_t oldBlas = instances_[slot].blasHandle;
		const simd_float4 oldSphere = instances_[slot].worldBoundSphere;

		GpuInstanceRecord next = rec;
		next.flags |= kGpuInstActive;
		if ( next.clusterDagRootNode == kGpuSceneInvalidSlot &&
			 meshBatches_[next.meshBatchId].clusterDagRootNode != kGpuSceneInvalidSlot ) {
			next.clusterDagRootNode = meshBatches_[next.meshBatchId].clusterDagRootNode;
			next.clusterDagRootCount = std::max( meshBatches_[next.meshBatchId].clusterDagRootCount, 1u );
		}
		if ( wasActive && !cameraCut && slotHistoryEligible_[slot] != 0u ) {
			next.prevWorldFromLocal = submittedWorldFromLocal_[slot];
			next.flags |= kGpuInstHistoryValid;
		} else {
			next.prevWorldFromLocal = next.worldFromLocal;
			next.flags &= ~kGpuInstHistoryValid;
			submittedWorldFromLocal_[slot] = next.worldFromLocal;
			slotHistoryEligible_[slot] = 0u;
			recordCreatedThisFrame( slot );
		}
		if ( !wasActive ) {
			++activeInstanceCount_;
		}
		next.motionEpoch = frameCounter_;
		gpuComputeWorldBounds( next.worldFromLocal, next.localBoundSphere, next.localBoundExtent,
							   next.worldBoundSphere, next.worldBoundExtent );
		instances_[slot] = next;
		instanceHighWater_ = std::max( instanceHighWater_, slot + 1u );
		if ( !matricesBitEqual( next.prevWorldFromLocal, next.worldFromLocal ) ) {
			recordMovedThisFrame( slot );
		}
		updateInstanceClassification( slot );
		markInstanceDirtyInternal( slot );

		const bool isStat = shadowAffectsClass( next.flags );
		const bool currCast = ( next.flags & kGpuInstCastShadow ) != 0u;
		if ( prevCast || currCast ) {
			dirtyWorldBounds_.push_back( GpuSceneDirtyWorldBounds{
				oldSphere, next.worldBoundSphere, slot, isStat ? 1u : 0u, wasStat ? uint8_t( 1u ) : uint8_t( 0u ),
				prevCast ? uint8_t( 1u ) : uint8_t( 0u ), currCast ? uint8_t( 1u ) : uint8_t( 0u ),
				( prevCast != currCast || wasStat != isStat ) ? uint8_t( 1u ) : uint8_t( 0u ),
				wasActive ? uint8_t( 1u ) : uint8_t( 0u ), 1u, 0u } );
		}
		updateTlasDirtyForInstance( slot, wasRt, oldBlas, ( next.flags & kGpuInstRaytraceable ) != 0u,
									next.blasHandle );
		return slot;
	}

	bool removeInstance( uint32_t slot ) noexcept {
		if ( !isEnabled() || slot >= instanceHighWater_ ) {
			return false;
		}
		if ( ( instances_[slot].flags & kGpuInstActive ) == 0u ) {
			return false;
		}
		const bool wasRt = ( instances_[slot].flags & kGpuInstRaytraceable ) != 0u;
		const uint32_t oldBlas = instances_[slot].blasHandle;
		const bool wasStat = shadowAffectsClass( instances_[slot].flags );
		const bool prevCast = ( instances_[slot].flags & kGpuInstCastShadow ) != 0u;
		if ( prevCast ) {
			dirtyWorldBounds_.push_back( GpuSceneDirtyWorldBounds{
				instances_[slot].worldBoundSphere, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f }, slot,
				wasStat ? 1u : 0u, wasStat ? uint8_t( 1u ) : uint8_t( 0u ), 1u, 0u, 1u, 1u, 0u, 0u } );
		}
		instances_[slot].flags = kGpuInstNone;
		slotHistoryEligible_[slot] = 0u;
		submittedWorldFromLocal_[slot] = matrix_identity_float4x4;
		if ( activeInstanceCount_ > 0u ) {
			--activeInstanceCount_;
		}
		updateInstanceClassification( slot );
		markInstanceDirtyInternal( slot );
		updateTlasDirtyForInstance( slot, wasRt, oldBlas, false, kGpuSceneInvalidSlot );
		freeInstanceSlots_.push_back( slot );
		return true;
	}

	// ========================================================================
	// Prior-Submitted Pose Boundary Commit (Called ONLY after encode succeeds!)
	// ========================================================================
	void commitSubmittedFrameBoundary() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		for ( const uint32_t slot : newlyCreatedCurrFrame_ ) {
			if ( slot < instanceHighWater_ && ( instances_[slot].flags & kGpuInstActive ) != 0u ) {
				submittedWorldFromLocal_[slot] = instances_[slot].worldFromLocal;
				slotHistoryEligible_[slot] = 1u;
			}
			if ( slot < slotMarkedCreatedCurr_.size() ) {
				slotMarkedCreatedCurr_[slot] = 0u;
			}
		}
		newlyCreatedCurrFrame_.clear();

		for ( const uint32_t slot : movedSlotsCurrFrame_ ) {
			if ( slot < instanceHighWater_ && ( instances_[slot].flags & kGpuInstActive ) != 0u ) {
				submittedWorldFromLocal_[slot] = instances_[slot].worldFromLocal;
				slotHistoryEligible_[slot] = 1u;
			}
			if ( slot < slotMarkedMovedCurr_.size() ) {
				slotMarkedMovedCurr_[slot] = 0u;
			}
		}
		movedSlotsPrevFrame_.swap( movedSlotsCurrFrame_ );
		movedSlotsCurrFrame_.clear();
		lastSubmittedFrameRevision_ = frameRevision_;
		frameFrozen_ = false;
	}

	// ========================================================================
	// Lockless Zero-Steady-State-Alloc ECS -> GpuScene Delta Synchronization
	//
	// Guarantees:
	//   - Preserves clusterDagRootNode + clusterDagRootCount + entityGeneration
	//   - Zero silent slot-0 fallbacks for missing/unresolved mesh or material
	//   - Prior-submitted-pose motion tracking: moving proxies that come to rest
	//     settle `prevWorldFromLocal = worldFromLocal` cleanly on the resting
	//     frame, then upload 0 bytes on every subsequent stationary frame!
	//   - Camera cuts & slot reuse invalidate motion history cleanly
	//   - Retains prev+curr world bounds & shadow flags for selective VSM invalidation
	// ========================================================================
	GpuSceneSyncStats syncFromEcs( const engine::ecs::Registry& world, bool cameraCut = false ) {
		GpuSceneSyncStats stats{};
		stats.cameraCut = cameraCut;
		lastSyncWasCameraCut_ = cameraCut;
		dirtyWorldBounds_.clear();
		resolutionDiagnostics_.clear();
		if ( !isEnabled() ) {
			return stats;
		}

		// 1. Settle prior-frame moving slots that came to rest (O(moved), 0 work when idle!)
		if ( cameraCut ) {
			for ( uint32_t slot = 0u; slot < instanceHighWater_; ++slot ) {
				auto& inst = instances_[slot];
				if ( ( inst.flags & kGpuInstActive ) == 0u ) {
					continue;
				}
				const bool hadMotion = !matricesBitEqual( inst.prevWorldFromLocal, inst.worldFromLocal );
				const bool hadHist = ( inst.flags & kGpuInstHistoryValid ) != 0u;
				if ( hadMotion || hadHist ) {
					inst.prevWorldFromLocal = inst.worldFromLocal;
					inst.flags &= ~kGpuInstHistoryValid;
					inst.motionEpoch = frameCounter_;
					submittedWorldFromLocal_[slot] = inst.worldFromLocal;
					slotHistoryEligible_[slot] = 0u;
					recordCreatedThisFrame( slot );
					markInstanceDirtyInternal( slot );
					++stats.settledRestingInstances;
				}
			}
			movedSlotsPrevFrame_.clear();
		} else if ( !movedSlotsPrevFrame_.empty() ) {
			for ( const uint32_t slot : movedSlotsPrevFrame_ ) {
				if ( slot >= instanceHighWater_ ) {
					continue;
				}
				auto& inst = instances_[slot];
				if ( ( inst.flags & kGpuInstActive ) == 0u ) {
					continue;
				}
				if ( !matricesBitEqual( inst.prevWorldFromLocal, inst.worldFromLocal ) ) {
					inst.prevWorldFromLocal = inst.worldFromLocal;
					inst.flags |= kGpuInstHistoryValid;
					inst.motionEpoch = frameCounter_;
					markInstanceDirtyInternal( slot );
					++stats.settledRestingInstances;
				}
			}
			movedSlotsPrevFrame_.clear();
		}

		const auto proxyRouting = world.routing<RenderProxyComponent>();
		const auto meshRouting = world.routing<MeshAssetComponent>();
		const auto matRouting = world.routing<MaterialSlotComponent>();
		const auto lightRouting = world.routing<DynamicLightComponent>();

		const bool proxiesChanged = !hasSyncedOnce_ || proxyRouting != lastProxyRouting_ ||
									meshRouting != lastMeshRouting_ || matRouting != lastMaterialRouting_;
		const bool lightsChanged = !hasSyncedOnce_ || lightRouting != lastLightRouting_;

		if ( !proxiesChanged && !lightsChanged ) {
			stats.fastPathSkipped = ( stats.settledRestingInstances == 0u );
			return stats;
		}

		++syncEpoch_;
		const uint64_t epoch = syncEpoch_;

		// 2. Sync RenderProxyComponent (+ strictly validated MeshAssetComponent & MaterialSlotComponent)
		if ( proxiesChanged ) {
			world.each<RenderProxyComponent>( [&]( engine::ecs::Entity e, const RenderProxyComponent& proxy ) {
				if ( e.index >= entityToInstanceSlot_.size() ) {
					entityToInstanceSlot_.resize( std::max<size_t>( size_t( e.index ) + 1u,
																	entityToInstanceSlot_.size() * 2u ),
												  kGpuSceneInvalidSlot );
				}
				const auto* meshComp = world.get<MeshAssetComponent>( e );
				const auto* matComp = world.get<MaterialSlotComponent>( e );

				// Strict resident handle resolution — ZERO silent fallback to slot 0!
				bool resolved = true;
				if ( meshComp == nullptr ) {
					resolutionDiagnostics_.push_back( GpuSceneResolutionDiagnostic{
						e.index, e.generation, kGpuSceneInvalidSlot, GpuSceneResolveIssue::MissingMeshComponent } );
					resolved = false;
				} else if ( !isMeshBatchResident( meshComp->meshBatchId ) ) {
					resolutionDiagnostics_.push_back( GpuSceneResolutionDiagnostic{
						e.index, e.generation, meshComp->meshBatchId, GpuSceneResolveIssue::UnresolvedMeshBatch } );
					resolved = false;
				} else if ( meshComp->clusterDagRootNode != kGpuSceneInvalidSlot &&
							meshComp->clusterDagRootCount == 0u ) {
					resolutionDiagnostics_.push_back( GpuSceneResolutionDiagnostic{
						e.index, e.generation, meshComp->clusterDagRootNode,
						GpuSceneResolveIssue::InvalidClusterDagRootRange } );
					resolved = false;
				}

				if ( matComp == nullptr ) {
					resolutionDiagnostics_.push_back( GpuSceneResolutionDiagnostic{
						e.index, e.generation, kGpuSceneInvalidSlot,
						GpuSceneResolveIssue::MissingMaterialComponent } );
					resolved = false;
				} else if ( !isMaterialSlotResident( matComp->materialSlotId ) ) {
					resolutionDiagnostics_.push_back( GpuSceneResolutionDiagnostic{
						e.index, e.generation, matComp->materialSlotId,
						GpuSceneResolveIssue::UnresolvedMaterialSlot } );
					resolved = false;
				}

				if ( !resolved ) {
					++stats.unresolvedEntities;
					// If this entity previously held an active GPU slot, cleanly deactivate it so stale
					// geometry & shadows never linger!
					const uint32_t oldSlot = entityToInstanceSlot_[e.index];
					if ( oldSlot != kGpuSceneInvalidSlot && slotOwnerEntity_[oldSlot] == e ) {
						entityToInstanceSlot_[e.index] = kGpuSceneInvalidSlot;
						slotOwnerEntity_[oldSlot] = engine::ecs::Entity{};
						slotProxyRev_[oldSlot] = 0ull;
						slotMeshRev_[oldSlot] = 0ull;
						slotMatRev_[oldSlot] = 0ull;
						if ( removeInstance( oldSlot ) ) {
							++stats.removedInstances;
						}
					}
					return;
				}

				uint32_t slot = entityToInstanceSlot_[e.index];
				bool newlyCreated = false;
				if ( slot == kGpuSceneInvalidSlot || slotOwnerEntity_[slot] != e ) {
					if ( slot != kGpuSceneInvalidSlot && slotOwnerEntity_[slot] != e ) {
						// Previous entity at same index was destroyed & recycled: invalidate old slot!
						removeInstance( slot );
						slotOwnerEntity_[slot] = engine::ecs::Entity{};
					}
					if ( !freeInstanceSlots_.empty() ) {
						slot = freeInstanceSlots_.back();
						freeInstanceSlots_.pop_back();
					} else {
						slot = instanceHighWater_;
					}
					ensureCpuInstanceCapacity( slot + 1u );
					entityToInstanceSlot_[e.index] = slot;
					slotOwnerEntity_[slot] = e;
					slotProxyRev_[slot] = 0ull;
					slotMeshRev_[slot] = 0ull;
					slotMatRev_[slot] = 0ull;
					slotHistoryEligible_[slot] = 0u;
					newlyCreated = true;
				}
				slotSeenEpoch_[slot] = epoch;

				const uint64_t pRev = world.revision<RenderProxyComponent>( e );
				const uint64_t mRev = world.revision<MeshAssetComponent>( e );
				const uint64_t matRev = world.revision<MaterialSlotComponent>( e );

				if ( !newlyCreated && pRev == slotProxyRev_[slot] && mRev == slotMeshRev_[slot] &&
					 matRev == slotMatRev_[slot] ) {
					return; // Unchanged entity: 0 writes, 0 dirty bits!
				}

				const bool wasActive = !newlyCreated && ( ( instances_[slot].flags & kGpuInstActive ) != 0u );
				const bool wasRt = wasActive && ( ( instances_[slot].flags & kGpuInstRaytraceable ) != 0u );
				const bool wasStat = wasActive && shadowAffectsClass( instances_[slot].flags );
				const bool prevCast = wasActive && ( ( instances_[slot].flags & kGpuInstCastShadow ) != 0u );
				const uint32_t prevMatSlot = wasActive ? instances_[slot].materialSlotId : kGpuSceneInvalidSlot;
				const uint32_t prevFlags = wasActive ? instances_[slot].flags : 0u;
				const uint32_t oldBlas = instances_[slot].blasHandle;
				const simd_float4 oldSphere = instances_[slot].worldBoundSphere;

				const GpuMeshletBatchRecord& batchRec = meshBatches_[meshComp->meshBatchId];
				uint32_t dagRoot = kGpuSceneInvalidSlot;
				uint32_t dagRootCount = 0u;
				if ( meshComp->clusterDagRootNode != kGpuSceneInvalidSlot ) {
					dagRoot = meshComp->clusterDagRootNode;
					dagRootCount = std::max( meshComp->clusterDagRootCount, 1u );
				} else if ( batchRec.clusterDagRootNode != kGpuSceneInvalidSlot ) {
					dagRoot = batchRec.clusterDagRootNode;
					dagRootCount = std::max( batchRec.clusterDagRootCount, 1u );
				}

				GpuInstanceRecord rec{};
				rec.worldFromLocal = proxy.worldFromLocal;
				const bool validHist = wasActive && !cameraCut && ( slotHistoryEligible_[slot] != 0u );
				rec.prevWorldFromLocal = validHist ? submittedWorldFromLocal_[slot] : proxy.worldFromLocal;
				if ( !validHist ) {
					submittedWorldFromLocal_[slot] = proxy.worldFromLocal;
					slotHistoryEligible_[slot] = 0u;
					recordCreatedThisFrame( slot );
				}

				rec.localBoundSphere = simd_float4{ proxy.localBoundsCenterCm.x, proxy.localBoundsCenterCm.y,
													proxy.localBoundsCenterCm.z, proxy.localBoundsRadiusCm };
				rec.localBoundExtent = simd_float4{ proxy.localBoundsExtentCm.x, proxy.localBoundsExtentCm.y,
													proxy.localBoundsExtentCm.z, proxy.maxLodDistCm };
				rec.worldBoundExtent = simd_float4{ 0.0f, 0.0f, 0.0f, proxy.minLodDistCm };
				gpuComputeWorldBounds( rec.worldFromLocal, rec.localBoundSphere, rec.localBoundExtent,
									   rec.worldBoundSphere, rec.worldBoundExtent );

				rec.meshBatchId = meshComp->meshBatchId;
				rec.materialSlotId = matComp->materialSlotId;
				rec.entityIndex = e.index;
				rec.entityGeneration = e.generation;
				uint32_t flags = proxy.flags | kGpuInstActive;
				if ( validHist ) {
					flags |= kGpuInstHistoryValid;
				} else {
					flags &= ~kGpuInstHistoryValid;
				}
				if ( ( meshComp->batchFlags & kGpuBatchComplexDeform ) != 0u ) {
					flags |= kGpuInstCustomDeformer;
				}
				if ( ( matComp->materialFlags & kGpuMatAlphaMasked ) != 0u ) {
					flags |= kGpuInstAlphaMasked;
				}
				if ( ( matComp->materialFlags & kGpuMatFoliage ) != 0u ) {
					flags |= kGpuInstFoliage;
				}
				if ( ( matComp->materialFlags & kGpuMatTwoSided ) != 0u ) {
					flags |= kGpuInstTwoSided;
				}
				rec.flags = flags;
				rec.blasHandle = proxy.blasHandle;
				rec.rayMask = proxy.rayMask;
				rec.customDataOffset = proxy.customDataOffset;
				rec.clusterDagRootNode = dagRoot;
				rec.clusterDagRootCount = dagRootCount;
				rec.motionEpoch = frameCounter_;
				rec.dirtyRevision = 0u;
				rec.lodGroupId = proxy.lodGroupId;
				rec.pad0 = 0u;
				rec.pad1 = 0u;
				rec.pad2 = 0u;

				if ( !wasActive ) {
					++activeInstanceCount_;
				}
				instances_[slot] = rec;
				instanceHighWater_ = std::max( instanceHighWater_, slot + 1u );
				slotProxyRev_[slot] = pRev;
				slotMeshRev_[slot] = mRev;
				slotMatRev_[slot] = matRev;

				if ( !matricesBitEqual( rec.prevWorldFromLocal, rec.worldFromLocal ) ) {
					recordMovedThisFrame( slot );
				}

				updateInstanceClassification( slot );
				markInstanceDirtyInternal( slot );
				++stats.dirtyInstances;

				const bool isStat = shadowAffectsClass( flags );
				const bool currCast = ( flags & kGpuInstCastShadow ) != 0u;
				const bool matOrShadowFlagChanged =
					wasActive && ( prevCast != currCast || wasStat != isStat || prevMatSlot != rec.materialSlotId ||
								   ( ( prevFlags ^ flags ) & ( kGpuInstAlphaMasked | kGpuInstTwoSided ) ) != 0u );
				if ( prevCast || currCast ) {
					dirtyWorldBounds_.push_back( GpuSceneDirtyWorldBounds{
						oldSphere, rec.worldBoundSphere, slot, isStat ? 1u : 0u,
						wasStat ? uint8_t( 1u ) : uint8_t( 0u ), prevCast ? uint8_t( 1u ) : uint8_t( 0u ),
						currCast ? uint8_t( 1u ) : uint8_t( 0u ),
						matOrShadowFlagChanged ? uint8_t( 1u ) : uint8_t( 0u ),
						wasActive ? uint8_t( 1u ) : uint8_t( 0u ), 1u, 0u } );
				}
				updateTlasDirtyForInstance( slot, wasRt, oldBlas, ( flags & kGpuInstRaytraceable ) != 0u,
											rec.blasHandle );
			} );

			// Detect destroyed or detached RenderProxyComponent entities without scanning unrelated pools.
			for ( uint32_t slot = 0u; slot < instanceHighWater_; ++slot ) {
				if ( slotOwnerEntity_[slot] && slotSeenEpoch_[slot] != epoch ) {
					const engine::ecs::Entity deadE = slotOwnerEntity_[slot];
					if ( deadE.index < entityToInstanceSlot_.size() &&
						 entityToInstanceSlot_[deadE.index] == slot ) {
						entityToInstanceSlot_[deadE.index] = kGpuSceneInvalidSlot;
					}
					slotOwnerEntity_[slot] = engine::ecs::Entity{};
					slotProxyRev_[slot] = 0ull;
					slotMeshRev_[slot] = 0ull;
					slotMatRev_[slot] = 0ull;
					if ( removeInstance( slot ) ) {
						++stats.removedInstances;
					}
				}
			}

			lastProxyRouting_ = proxyRouting;
			lastMeshRouting_ = meshRouting;
			lastMaterialRouting_ = matRouting;
		}

		// 3. Sync DynamicLightComponent
		if ( lightsChanged ) {
			world.each<DynamicLightComponent>( [&]( engine::ecs::Entity e, const DynamicLightComponent& lc ) {
				if ( e.index >= entityToLightSlot_.size() ) {
					entityToLightSlot_.resize(
						std::max<size_t>( size_t( e.index ) + 1u, entityToLightSlot_.size() * 2u ),
						kGpuSceneInvalidSlot );
				}
				uint32_t slot = entityToLightSlot_[e.index];
				bool newlyCreated = false;
				if ( slot == kGpuSceneInvalidSlot || lightOwnerEntity_[slot] != e ) {
					if ( !freeLightSlots_.empty() ) {
						slot = freeLightSlots_.back();
						freeLightSlots_.pop_back();
					} else {
						slot = lightHighWater_;
					}
					ensureCpuLightCapacity( slot + 1u );
					entityToLightSlot_[e.index] = slot;
					lightOwnerEntity_[slot] = e;
					lightRev_[slot] = 0ull;
					newlyCreated = true;
				}
				lightSeenEpoch_[slot] = epoch;
				const uint64_t lRev = world.revision<DynamicLightComponent>( e );
				if ( !newlyCreated && lRev == lightRev_[slot] ) {
					return;
				}
				const bool wasActive = !newlyCreated && ( ( lights_[slot].flags & kGpuLightFlagEnabled ) != 0u );
				GpuLightRecord rec{};
				rec.positionRadius = simd_float4{ lc.positionCm.x, lc.positionCm.y, lc.positionCm.z, lc.radiusCm };
				rec.directionInnerCos =
					simd_float4{ lc.direction.x, lc.direction.y, lc.direction.z, lc.innerConeCos };
				rec.colorIntensity =
					simd_float4{ lc.colorLinear.x, lc.colorLinear.y, lc.colorLinear.z, lc.intensity };
				rec.shadowAndShape =
					simd_float4{ lc.outerConeCos, lc.areaWidthCm, lc.areaHeightCm, lc.shadowBias };
				rec.kind = lc.kind;
				rec.flags = lc.flags;
				rec.shadowMapIndex = lc.shadowMapIndex;
				rec.entityIndex = e.index;
				lights_[slot] = rec;
				lightHighWater_ = std::max( lightHighWater_, slot + 1u );
				lightRev_[slot] = lRev;
				if ( !wasActive && ( rec.flags & kGpuLightFlagEnabled ) != 0u ) {
					++activeLightCount_;
				}
				markLightDirtyInternal( slot );
				++stats.dirtyLights;
			} );

			for ( uint32_t slot = 0u; slot < lightHighWater_; ++slot ) {
				if ( lightOwnerEntity_[slot] && lightSeenEpoch_[slot] != epoch ) {
					const engine::ecs::Entity deadE = lightOwnerEntity_[slot];
					if ( deadE.index < entityToLightSlot_.size() && entityToLightSlot_[deadE.index] == slot ) {
						entityToLightSlot_[deadE.index] = kGpuSceneInvalidSlot;
					}
					lightOwnerEntity_[slot] = engine::ecs::Entity{};
					lightRev_[slot] = 0ull;
					if ( ( lights_[slot].flags & kGpuLightFlagEnabled ) != 0u && activeLightCount_ > 0u ) {
						--activeLightCount_;
					}
					lights_[slot].flags = kGpuLightFlagNone;
					markLightDirtyInternal( slot );
					freeLightSlots_.push_back( slot );
					++stats.removedLights;
				}
			}

			lastLightRouting_ = lightRouting;
		}

		hasSyncedOnce_ = true;
		return stats;
	}

	// Non-destructive dirty-range plan preview (preserves pending dirty bits across retries/failures!).
	[[nodiscard]] GpuDirtyUploadSummary planDirtyUploadRanges() noexcept {
		GpuDirtyUploadSummary sum{};
		if ( !isEnabled() ) {
			return sum;
		}
		const uint32_t instRecs = scanCoalescedDirtyRanges(
			dirtyInstanceBits_, sizeof( GpuInstanceRecord ), cfg_.dirtyRangeMergeGapRecords, instanceHighWater_,
			dirtyInstanceRanges_, &dirtyInstanceIndices_ );
		const uint32_t lightRecs = scanCoalescedDirtyRanges(
			dirtyLightBits_, sizeof( GpuLightRecord ), cfg_.dirtyRangeMergeGapRecords, lightHighWater_,
			dirtyLightRanges_, nullptr );
		const uint32_t batchRecs = scanCoalescedDirtyRanges(
			dirtyMeshBatchBits_, sizeof( GpuMeshletBatchRecord ), cfg_.dirtyRangeMergeGapRecords,
			meshBatchHighWater_, dirtyMeshBatchRanges_, nullptr );
		const uint32_t matRecs = scanCoalescedDirtyRanges(
			dirtyMaterialBits_, sizeof( GpuMaterialSlotRecord ), cfg_.dirtyRangeMergeGapRecords,
			materialHighWater_, dirtyMaterialRanges_, nullptr );

		sum.instanceDirtyRanges = static_cast<uint32_t>( dirtyInstanceRanges_.size() );
		sum.instanceDirtyRecords = instRecs;
		sum.instanceBytesUploaded = instRecs * static_cast<uint32_t>( sizeof( GpuInstanceRecord ) );
		sum.lightDirtyRanges = static_cast<uint32_t>( dirtyLightRanges_.size() );
		sum.lightDirtyRecords = lightRecs;
		sum.lightBytesUploaded = lightRecs * static_cast<uint32_t>( sizeof( GpuLightRecord ) );
		sum.meshBatchBytesUploaded = batchRecs * static_cast<uint32_t>( sizeof( GpuMeshletBatchRecord ) );
		sum.materialBytesUploaded = matRecs * static_cast<uint32_t>( sizeof( GpuMaterialSlotRecord ) );
		return sum;
	}

	// Commits (clears) dirty bits ONLY AFTER upload encoding has succeeded!
	void commitDirtyUploadBits( const GpuDirtyUploadSummary& uploaded ) noexcept {
		clearBitWords( dirtyInstanceBits_, instanceHighWater_ );
		clearBitWords( dirtyLightBits_, lightHighWater_ );
		clearBitWords( dirtyMeshBatchBits_, meshBatchHighWater_ );
		clearBitWords( dirtyMaterialBits_, materialHighWater_ );
		lastUploadSummary_ = uploaded;
	}

	// CPU-only convenience: plan & immediately commit dirty ranges (0 heap allocs!).
	[[nodiscard]] GpuDirtyUploadSummary buildDirtyUploadPlan() noexcept {
		const GpuDirtyUploadSummary sum = planDirtyUploadRanges();
		commitDirtyUploadBits( sum );
		return sum;
	}

	// Explicit frame-freeze boundary for event/effect-driven scheduling!
	// If `explicitFrameRevision != 0`, adopts the caller's single authoritative frame ticket verbatim;
	// otherwise increments `frameRevision_` monotonically so all frame consumers share ONE ticket!
	[[nodiscard]] SceneFrameFrozenEvent freezeFrameBoundary( uint64_t frameIndex,
															 uint64_t explicitFrameRevision = 0ull ) noexcept {
		const GpuDirtyUploadSummary pending = planDirtyUploadRanges();
		frozenFrameIndex_ = frameIndex;
		frameRevision_ = ( explicitFrameRevision != 0ull ) ? explicitFrameRevision : ( frameRevision_ + 1ull );
		frameFrozen_ = true;
		uint32_t slot = 0u;
#if defined( __OBJC__ ) && defined( __APPLE__ )
		slot = activeRingSlot_;
#endif
		return SceneFrameFrozenEvent{ frameIndex,
									  frameRevision_,
									  slot,
									  instanceHighWater_,
									  activeInstanceCount_,
									  activeLightCount_,
									  pending.instanceDirtyRecords,
									  pending.instanceBytesUploaded,
									  lastSyncWasCameraCut_ ? 1u : 0u };
	}

	[[nodiscard]] bool isFrameFrozen() const noexcept { return frameFrozen_; }
	[[nodiscard]] uint64_t frozenFrameIndex() const noexcept { return frozenFrameIndex_; }
	[[nodiscard]] uint64_t currentFrameRevision() const noexcept { return frameRevision_; }
	[[nodiscard]] uint64_t lastSubmittedFrameRevision() const noexcept { return lastSubmittedFrameRevision_; }

	// Builds per-frame camera uniforms matching GpuScene.metal ABI.
	[[nodiscard]] GpuCameraFrameData
	makeCameraFrameData( const GpuSceneCamera& cam, const simd_float4x4& prevViewProj, uint32_t frameIndex,
						 uint32_t flags = kGpuCamDefault, simd_float2 hiZSize = simd_float2{ 0.0f, 0.0f },
						 uint32_t hiZMipCount = 0u ) const noexcept {
		GpuCameraFrameData u{};
		u.viewProj = cam.viewProjMatrix();
		const bool cut = ( ( flags & kGpuCamCameraCut ) != 0u ) || lastSyncWasCameraCut_;
		u.prevViewProj = cut ? u.viewProj : prevViewProj;
		GpuSceneCamera::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
		u.cameraPosNear = simd_float4{ cam.positionCm.x, cam.positionCm.y, cam.positionCm.z, cam.nearPlaneCm };
		u.cameraForwardFar = simd_float4{ cam.forward.x, cam.forward.y, cam.forward.z, cam.farPlaneCm };
		u.viewportAndHiZ =
			simd_float4{ hiZSize.x, hiZSize.y, static_cast<float>( hiZMipCount ), cfg_.hiZDepthBias };
		u.screenAndLod = simd_float4{ cam.viewportWidthPx, cam.viewportHeightPx, cam.projP11(),
									  cfg_.minSubPixelExtentPx };
		u.instanceCount = instanceHighWater_;
		u.activeInstanceHighWater = instanceHighWater_;
		u.maxSimpleDraws = instanceCapacity_;
		u.maxComplexDraws = instanceCapacity_;
		u.phase = kGpuCullPhase1;
		u.flags = flags;
		if ( cut ) {
			u.flags |= kGpuCamCameraCut;
			u.flags &= ~kGpuCamPrevHiZValid;
		}
		if ( !cfg_.enableTwoPhaseHiZCull ) {
			u.flags &= ~kGpuCamEnableTwoPhase;
		}
		if ( cfg_.minSubPixelExtentPx > 0.0f ) {
			u.flags |= kGpuCamEnableSubPixelCull;
		}
		u.frameIndex = frameIndex;
		u.visibleBitWordCount = ( std::max( instanceHighWater_, 1u ) + 31u ) / 32u;
		u.lightCount = lightHighWater_;
		u.meshBatchCount = meshBatchHighWater_;
		u.materialSlotCount = materialHighWater_;
		u.maxPhase2Candidates = instanceCapacity_;
		return u;
	}

	// ========================================================================
	// CPU Frustum + Sphere/AABB Broad-Phase & Indirect Command Builder
	// (0 steady-state heap allocs; exact 1:1 oracle for GPU frustum + classification!)
	// ========================================================================
	GpuSceneCounters runCpuBroadPhaseCull( const GpuCameraFrameData& cam ) noexcept {
		cpuSimpleVisible_.clear();
		cpuComplexVisible_.clear();
		cpuSimpleDraws_.clear();
		cpuComplexDraws_.clear();
		GpuSceneCounters c{};
		if ( !isEnabled() ) {
			return c;
		}
		const uint32_t n = std::min( cam.instanceCount, instanceHighWater_ );
		const bool doFrustum = ( cam.flags & kGpuCamEnableFrustumCull ) != 0u;
		const bool isCut = ( cam.flags & kGpuCamCameraCut ) != 0u;

		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& inst = instances_[i];
			if ( ( inst.flags & kGpuInstActive ) == 0u || ( inst.flags & kGpuInstVisible ) == 0u ||
				 !isMeshBatchResident( inst.meshBatchId ) || !isMaterialSlotResident( inst.materialSlotId ) ) {
				++c.inactiveSkipped;
				continue;
			}
			++c.totalTested;
			if ( doFrustum ) {
				bool inside = true;
				for ( uint32_t p = 0u; p < 6u; ++p ) {
					const simd_float4 pl = cam.frustumPlanes[p];
					const float sd = simd_dot( inst.worldBoundSphere.xyz, pl.xyz ) + pl.w;
					if ( sd + inst.worldBoundSphere.w < -0.001f ) {
						inside = false;
						break;
					}
					const float reach = simd_dot( inst.worldBoundExtent.xyz, simd_abs( pl.xyz ) );
					if ( sd + reach < -0.001f ) {
						inside = false;
						break;
					}
				}
				if ( !inside ) {
					++c.frustumCulled;
					continue;
				}
			}

			const GpuMeshletBatchRecord& batch = meshBatches_[inst.meshBatchId];
			const uint32_t matFlags = materialSlots_[inst.materialSlotId].flags;
			const bool isComplex = gpuInstanceIsComplex( inst.flags, batch.batchFlags, matFlags );
			const bool histValid = !isCut && ( ( inst.flags & kGpuInstHistoryValid ) != 0u );

			GpuVisibleInstanceRef ref{};
			ref.instanceIndex = i;
			ref.meshBatchId = inst.meshBatchId;
			ref.materialSlotId = inst.materialSlotId;
			ref.packedClassAndPhase =
				( isComplex ? 1u : 0u ) | ( histValid ? 8u : 0u ) | ( ( inst.flags & 0xFFFFu ) << 16u );
			ref.clusterDagRootNode = ( inst.clusterDagRootNode != kGpuSceneInvalidSlot )
										 ? inst.clusterDagRootNode
										 : batch.clusterDagRootNode;
			ref.clusterDagRootCount =
				( inst.clusterDagRootNode != kGpuSceneInvalidSlot )
					? inst.clusterDagRootCount
					: ( batch.clusterDagRootNode != kGpuSceneInvalidSlot ? std::max( batch.clusterDagRootCount, 1u )
																		 : 0u );
			ref.customDataOffset = inst.customDataOffset;
			ref.entityGeneration = inst.entityGeneration;

			GpuDrawIndexedIndirectArgs da{};
			da.indexCount = batch.indexCount;
			da.instanceCount = 1u;
			da.indexStart = batch.indexOffset;
			da.baseVertex = batch.baseVertex;
			da.baseInstance = i;

			++c.phase1Visible;
			if ( isComplex ) {
				++c.complexDynamicVisible;
				cpuComplexVisible_.push_back( ref );
				cpuComplexDraws_.push_back( da );
			} else {
				++c.simpleStaticVisible;
				cpuSimpleVisible_.push_back( ref );
				cpuSimpleDraws_.push_back( da );
			}
		}
		return c;
	}

	// Read-only CPU table & telemetry accessors
	[[nodiscard]] uint32_t instanceHighWater() const noexcept { return instanceHighWater_; }
	[[nodiscard]] uint32_t activeInstanceCount() const noexcept { return activeInstanceCount_; }
	[[nodiscard]] uint32_t activeLightCount() const noexcept { return activeLightCount_; }
	[[nodiscard]] uint32_t simpleStaticCount() const noexcept { return simpleStaticCount_; }
	[[nodiscard]] uint32_t complexDynamicCount() const noexcept { return complexDynamicCount_; }
	[[nodiscard]] bool isSlotSimpleStatic( uint32_t slot ) const noexcept {
		return testBit( simpleStaticMask_, slot );
	}
	[[nodiscard]] bool isSlotComplexDynamic( uint32_t slot ) const noexcept {
		return testBit( complexDynamicMask_, slot );
	}
	[[nodiscard]] std::span<const uint64_t> simpleStaticBitmask() const noexcept { return simpleStaticMask_; }
	[[nodiscard]] std::span<const uint64_t> complexDynamicBitmask() const noexcept { return complexDynamicMask_; }
	[[nodiscard]] std::span<const GpuInstanceRecord> instances() const noexcept {
		return std::span<const GpuInstanceRecord>( instances_.data(), instanceHighWater_ );
	}
	[[nodiscard]] std::span<const GpuMaterialSlotRecord> materialSlots() const noexcept {
		return std::span<const GpuMaterialSlotRecord>( materialSlots_.data(), materialSlots_.size() );
	}
	[[nodiscard]] std::span<const GpuLightRecord> lights() const noexcept {
		return std::span<const GpuLightRecord>( lights_.data(), lightHighWater_ );
	}
	[[nodiscard]] std::span<const GpuDirtyRange> lastDirtyInstanceRanges() const noexcept {
		return dirtyInstanceRanges_;
	}
	[[nodiscard]] std::span<const uint32_t> lastDirtyInstanceIndices() const noexcept {
		return dirtyInstanceIndices_;
	}
	[[nodiscard]] std::span<const GpuSceneDirtyWorldBounds> dirtyWorldBounds() const noexcept {
		return dirtyWorldBounds_;
	}
	[[nodiscard]] std::span<const GpuSceneResolutionDiagnostic> lastResolutionDiagnostics() const noexcept {
		return resolutionDiagnostics_;
	}
	[[nodiscard]] const GpuDirtyUploadSummary& lastUploadSummary() const noexcept { return lastUploadSummary_; }
	[[nodiscard]] std::span<const GpuVisibleInstanceRef> cpuSimpleVisible() const noexcept {
		return cpuSimpleVisible_;
	}
	[[nodiscard]] std::span<const GpuVisibleInstanceRef> cpuComplexVisible() const noexcept {
		return cpuComplexVisible_;
	}
	[[nodiscard]] std::span<const GpuDrawIndexedIndirectArgs> cpuSimpleIndirectDraws() const noexcept {
		return cpuSimpleDraws_;
	}
	[[nodiscard]] std::span<const GpuDrawIndexedIndirectArgs> cpuComplexIndirectDraws() const noexcept {
		return cpuComplexDraws_;
	}
	[[nodiscard]] uint32_t tlasRebuildCount() const noexcept { return tlasRebuildCount_; }
	[[nodiscard]] uint32_t tlasRefitCount() const noexcept { return tlasRefitCount_; }
	[[nodiscard]] uint32_t tlasActiveInstanceCount() const noexcept { return tlasActiveInstances_; }
	[[nodiscard]] uint32_t blasCount() const noexcept { return static_cast<uint32_t>( blasMeta_.size() ); }
	[[nodiscard]] uint32_t frameRingDepth() const noexcept { return ringDepth_; }
	[[nodiscard]] uint32_t frameCount() const noexcept { return frameCounter_; }

	// Evaluates unified TLAS update policy (kNone / kRefit / kRebuild); pure C++20 + ObjC++!
	[[nodiscard]] GpuTlasUpdateAction evaluateTlasUpdatePolicy() const noexcept {
		if ( !cfg_.enabled || !cfg_.enableUnifiedTlas ) {
			return GpuTlasUpdateAction::kNone;
		}
		if ( !tlasBuilt_ || tlasTopologyDirty_ ) {
			return GpuTlasUpdateAction::kRebuild;
		}
		if ( !tlasTransformsDirty_ ) {
			return GpuTlasUpdateAction::kNone;
		}
		if ( tlasConsecutiveRefits_ >= cfg_.tlasMaxConsecutiveRefits ) {
			return GpuTlasUpdateAction::kRebuild;
		}
		WorldAabb buildUnion{};
		WorldAabb currUnion{};
		for ( const uint32_t slot : tlasDenseSlots_ ) {
			buildUnion = mergeAabb( buildUnion, tlasBuildAabbs_[slot] );
			currUnion = mergeAabb( currUnion, tlasCurrAabbs_[slot] );
		}
		const float buildSa = std::max( buildUnion.surfaceArea(), 1e-3f );
		const float currSa = currUnion.surfaceArea();
		if ( ( currSa / buildSa ) >= cfg_.tlasRefitDegradationRatio ) {
			return GpuTlasUpdateAction::kRebuild;
		}
		return GpuTlasUpdateAction::kRefit;
	}

	[[nodiscard]] size_t totalCpuBytes() const noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		return instances_.capacity() * sizeof( GpuInstanceRecord ) +
			   meshBatches_.capacity() * sizeof( GpuMeshletBatchRecord ) +
			   materialSlots_.capacity() * sizeof( GpuMaterialSlotRecord ) +
			   lights_.capacity() * sizeof( GpuLightRecord );
	}

	// ========================================================================
	// 5. Real Metal 3.1 GPU Backend + Split Two-Phase Cull + Unified TLAS
	// ========================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

	bool initializeGpu( id<MTLDevice> device, const GpuSceneConfig& cfg, id<MTLLibrary> externalLibrary = nil,
						const char* headerPath = "OrraMetal/Engine/Render/Scene/GpuScene.h",
						const char* metalPath = "OrraMetal/Engine/Render/Scene/GpuScene.metal",
						std::string* errorOut = nullptr ) {
		if ( !initializeCpu( cfg ) ) {
			return false;
		}
		if ( !cfg_.enabled ) {
			// Strict 0-byte GPU opt-in when disabled!
			return true;
		}
		if ( device == nil ) {
			setError( errorOut, "GpuScene::initializeGpu requires a valid MTLDevice" );
			return false;
		}
		device_ = device;

		if ( externalLibrary != nil ) {
			library_ = externalLibrary;
		} else {
			std::string combined;
			if ( !readShaderFile( headerPath, combined, errorOut ) ||
				 !readShaderFile( metalPath, combined, errorOut ) ) {
				return false;
			}
			MTLCompileOptions* opts = [MTLCompileOptions new];
			if ( @available( macOS 14.0, * ) ) {
				opts.languageVersion = MTLLanguageVersion3_1;
			}
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
			NSError* err = nil;
			library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:combined.c_str()]
											 options:opts
											   error:&err];
			if ( library_ == nil ) {
				setError( errorOut, "Failed to compile GpuScene.metal", err );
				return false;
			}
		}

		if ( !buildPso( @"gpuSceneResetCullStateKernel", psoReset_, errorOut ) ||
			 !buildPso( @"gpuSceneUpdateBoundsKernel", psoUpdateBounds_, errorOut ) ||
			 !buildPso( @"gpuSceneCullAndClassifyKernel", psoCullClassify_, errorOut ) ||
			 !buildPso( @"gpuSceneFinalizeDispatchArgsKernel", psoFinalizeDispatch_, errorOut ) ||
			 !buildPso( @"gpuSceneBuildInstanceClusterRemapKernel", psoBuildRemap_, errorOut ) ) {
			return false;
		}

		uploadFenceEvent_ = [device_ newSharedEvent];
		if ( uploadFenceEvent_ == nil ) {
			setError( errorOut, "Failed to allocate GpuScene MTLSharedEvent" );
			return false;
		}
		uploadFenceEvent_.signaledValue = 0ull;
		nextFenceTicket_ = 0ull;
		slotFenceTicket_.fill( 0ull );
		hasSubmittedHandoff_ = false;
		for ( auto& snap : submittedHandoffs_ ) {
			snap = GpuSceneFrameHandoff{};
		}
		cachedBlasSnapshot_ = nil;
		activeRingSlot_ = 0u;
		lastSubmittedRingSlot_ = 0u;
		visBitsPingPong_ = 0u;
		phase1EncodedForActiveSlot_ = false;

		if ( !allocateGpuTablesForCapacity( errorOut ) ) {
			return false;
		}

		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		td.usage = MTLTextureUsageShaderRead;
		td.storageMode = MTLStorageModeShared;
		dummyHiZTex_ = [device_ newTextureWithDescriptor:td];
		if ( dummyHiZTex_ == nil ) {
			setError( errorOut, "Failed to allocate dummy Hi-Z texture" );
			return false;
		}
		const float zeroZ = 0.0f;
		[dummyHiZTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
						mipmapLevel:0u
						  withBytes:&zeroZ
						bytesPerRow:sizeof( float )];

		if ( cfg_.enableUnifiedTlas ) {
			if ( ![device_ supportsRaytracing] ) {
				setError( errorOut,
						  "GpuSceneConfig::enableUnifiedTlas requires hardware raytracing support on this MTLDevice" );
				return false;
			}
			blasObjArray_ = [NSMutableArray arrayWithCapacity:cfg_.maxTlasBlasEntries];
			tlasDesc_ = [MTLInstanceAccelerationStructureDescriptor descriptor];
			tlasDesc_.usage = MTLAccelerationStructureUsageRefit;
			compactionSizeBuf_ = [device_ newBufferWithLength:16u options:MTLResourceStorageModeShared];
			tlasScratchBytes_ = 65536u;
			tlasScratchBuf_ =
				[device_ newBufferWithLength:tlasScratchBytes_ options:MTLResourceStorageModePrivate];
			if ( !compactionSizeBuf_ || !tlasScratchBuf_ ) {
				setError( errorOut, "Failed to allocate GpuScene TLAS support buffers" );
				return false;
			}
		}

		initializedGpu_ = true;
		return true;
	}

	// Encodes ONLY dirty-range delta copies into persistent GPU tables (0 B on stationary frames!).
	// CRITICAL SAFETY CONTRACT: If `cmd == nil`, blit encoder creation fails, or staging/dest check
	// fails, returns a typed `GpuSceneError` AND PRESERVES ALL PENDING DIRTY BITS for retry!
	[[nodiscard]] engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>
	encodeUploadDirtyDeltas( id<MTLCommandBuffer> cmd ) {
		if ( !cfg_.enabled ) {
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure( GpuSceneError::Disabled );
		}
		if ( !initializedGpu_ ) {
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
				GpuSceneError::NotInitialized );
		}
		if ( cmd == nil ) {
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
				GpuSceneError::InvalidCommandBuffer );
		}

		if ( gpuInstanceCap_ < instanceCapacity_ || gpuMeshBatchCap_ < meshBatchCapacity_ ||
			 gpuMaterialCap_ < materialCapacity_ || gpuLightCap_ < lightCapacity_ ) {
			for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
				waitForRingSlot( s );
			}
			if ( !allocateGpuTablesForCapacity( nullptr ) ) {
				return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
					GpuSceneError::BufferAllocationFailed );
			}
			for ( uint32_t i = 0u; i < instanceHighWater_; ++i ) {
				setBit( dirtyInstanceBits_, i );
				for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
					setBit( slotDirtyInstanceBits_[s], i );
				}
			}
			for ( uint32_t i = 0u; i < lightHighWater_; ++i ) {
				setBit( dirtyLightBits_, i );
				for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
					setBit( slotDirtyLightBits_[s], i );
				}
			}
			for ( uint32_t i = 0u; i < meshBatchHighWater_; ++i ) {
				setBit( dirtyMeshBatchBits_, i );
				for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
					setBit( slotDirtyMeshBatchBits_[s], i );
				}
			}
			for ( uint32_t i = 0u; i < materialHighWater_; ++i ) {
				setBit( dirtyMaterialBits_, i );
				for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
					setBit( slotDirtyMaterialBits_[s], i );
				}
			}
		}

		// Non-destructive scan: dirty bits remain intact until blit encoding succeeds!
		// `summary` reports NEW CPU mutations since the previous frame; per-slot dirty bitsets
		// also catch up any prior-frame deltas that were uploaded into a different ring slot.
		const GpuDirtyUploadSummary summary = planDirtyUploadRanges();
		const uint64_t newCpuDirtyBytes =
			uint64_t( summary.instanceBytesUploaded ) + uint64_t( summary.lightBytesUploaded ) +
			uint64_t( summary.meshBatchBytesUploaded ) + uint64_t( summary.materialBytesUploaded );

		const uint32_t slot = activeRingSlot_;
		waitForRingSlot( slot );

		const uint32_t slotInstRecs = scanCoalescedDirtyRanges(
			slotDirtyInstanceBits_[slot], sizeof( GpuInstanceRecord ), cfg_.dirtyRangeMergeGapRecords,
			instanceHighWater_, slotUploadInstanceRanges_, &dirtyInstanceIndices_ );
		const uint32_t slotLightRecs = scanCoalescedDirtyRanges(
			slotDirtyLightBits_[slot], sizeof( GpuLightRecord ), cfg_.dirtyRangeMergeGapRecords, lightHighWater_,
			slotUploadLightRanges_, nullptr );
		const uint32_t slotBatchRecs = scanCoalescedDirtyRanges(
			slotDirtyMeshBatchBits_[slot], sizeof( GpuMeshletBatchRecord ), cfg_.dirtyRangeMergeGapRecords,
			meshBatchHighWater_, slotUploadMeshBatchRanges_, nullptr );
		const uint32_t slotMatRecs = scanCoalescedDirtyRanges(
			slotDirtyMaterialBits_[slot], sizeof( GpuMaterialSlotRecord ), cfg_.dirtyRangeMergeGapRecords,
			materialHighWater_, slotUploadMaterialRanges_, nullptr );

		const uint64_t slotDirtyRecs =
			uint64_t( slotInstRecs ) + uint64_t( slotLightRecs ) + uint64_t( slotBatchRecs ) + uint64_t( slotMatRecs );
		if ( newCpuDirtyBytes == 0ull && slotDirtyRecs == 0ull ) {
			lastUploadSummary_ = summary;
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::success( summary );
		}

		auto verifyRangesFit = []( std::span<const GpuDirtyRange> ranges, size_t elemSize, id<MTLBuffer> stagingBuf,
								   id<MTLBuffer> dstGpuBuf ) noexcept -> bool {
			if ( ranges.empty() ) {
				return true;
			}
			if ( stagingBuf == nil || dstGpuBuf == nil ) {
				return false;
			}
			size_t stageCursor = 0u;
			for ( const GpuDirtyRange& r : ranges ) {
				const size_t bytes = size_t( r.count ) * elemSize;
				if ( stageCursor + bytes > size_t( stagingBuf.length ) ||
					 size_t( r.byteOffset ) + bytes > size_t( dstGpuBuf.length ) ) {
					return false;
				}
				stageCursor += bytes;
			}
			return true;
		};

		if ( !verifyRangesFit( slotUploadInstanceRanges_, sizeof( GpuInstanceRecord ), instanceStagingBufs_[slot],
							   instanceGpuBufs_[slot] ) ||
			 !verifyRangesFit( slotUploadLightRanges_, sizeof( GpuLightRecord ), lightStagingBufs_[slot],
							   lightGpuBufs_[slot] ) ||
			 !verifyRangesFit( slotUploadMeshBatchRanges_, sizeof( GpuMeshletBatchRecord ),
							   meshBatchStagingBufs_[slot], meshBatchGpuBufs_[slot] ) ||
			 !verifyRangesFit( slotUploadMaterialRanges_, sizeof( GpuMaterialSlotRecord ), materialStagingBufs_[slot],
							   materialGpuBufs_[slot] ) ) {
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
				GpuSceneError::StagingOverflow );
		}

		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
				GpuSceneError::BlitEncoderCreationFailed );
		}
		blit.label = @"GpuScene.DirtyRangeDeltaUpload";

		const bool gpuToGpuCatchUpOnly =
			( newCpuDirtyBytes == 0ull && hasSubmittedHandoff_ && lastSubmittedRingSlot_ != slot );

		auto copyRanges = [&]<class T>( std::span<const GpuDirtyRange> ranges, const std::vector<T>& srcVec,
									   id<MTLBuffer> stagingBuf, id<MTLBuffer> prevGpuBuf, id<MTLBuffer> dstGpuBuf ) {
			if ( ranges.empty() ) {
				return;
			}
			if ( gpuToGpuCatchUpOnly && prevGpuBuf != nil && prevGpuBuf.length >= dstGpuBuf.length ) {
				for ( const GpuDirtyRange& r : ranges ) {
					const size_t bytes = size_t( r.count ) * sizeof( T );
					[blit copyFromBuffer:prevGpuBuf
							sourceOffset:r.byteOffset
								toBuffer:dstGpuBuf
					   destinationOffset:r.byteOffset
									size:bytes];
				}
				return;
			}
			auto* stageBytes = static_cast<uint8_t*>( stagingBuf.contents );
			size_t stageCursor = 0u;
			for ( const GpuDirtyRange& r : ranges ) {
				const size_t bytes = size_t( r.count ) * sizeof( T );
				std::memcpy( stageBytes + stageCursor, &srcVec[r.startIndex], bytes );
				[blit copyFromBuffer:stagingBuf
						sourceOffset:stageCursor
							toBuffer:dstGpuBuf
				   destinationOffset:r.byteOffset
								size:bytes];
				stageCursor += bytes;
			}
		};

		const uint32_t prevSlot = lastSubmittedRingSlot_;
		copyRanges( slotUploadInstanceRanges_, instances_, instanceStagingBufs_[slot], instanceGpuBufs_[prevSlot],
					instanceGpuBufs_[slot] );
		copyRanges( slotUploadLightRanges_, lights_, lightStagingBufs_[slot], lightGpuBufs_[prevSlot],
					lightGpuBufs_[slot] );
		copyRanges( slotUploadMeshBatchRanges_, meshBatches_, meshBatchStagingBufs_[slot],
					meshBatchGpuBufs_[prevSlot], meshBatchGpuBufs_[slot] );
		copyRanges( slotUploadMaterialRanges_, materialSlots_, materialStagingBufs_[slot], materialGpuBufs_[prevSlot],
					materialGpuBufs_[slot] );

		if ( !dirtyInstanceIndices_.empty() && dirtyIndicesBufs_[slot] != nil ) {
			const size_t copyCnt = std::min( dirtyInstanceIndices_.size(),
											 size_t( dirtyIndicesBufs_[slot].length ) / sizeof( uint32_t ) );
			std::memcpy( dirtyIndicesBufs_[slot].contents, dirtyInstanceIndices_.data(),
						 copyCnt * sizeof( uint32_t ) );
		}

		[blit endEncoding];

		// ONLY NOW (after blit encoding succeeded cleanly!) clear THIS slot's dirty bits and pending CPU bits!
		clearBitWords( slotDirtyInstanceBits_[slot], instanceHighWater_ );
		clearBitWords( slotDirtyLightBits_[slot], lightHighWater_ );
		clearBitWords( slotDirtyMeshBatchBits_[slot], meshBatchHighWater_ );
		clearBitWords( slotDirtyMaterialBits_[slot], materialHighWater_ );
		commitDirtyUploadBits( summary );
		return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::success( summary );
	}

	// Encodes parallel GPU exact spectral-norm world-bounds recomputation.
	void encodeUpdateBounds( id<MTLComputeCommandEncoder> enc, bool updateAll = false ) const noexcept {
		if ( !initializedGpu_ || enc == nil || instanceHighWater_ == 0u ) {
			return;
		}
		const uint32_t slot = activeRingSlot_;
		const uint32_t dirtyCnt = static_cast<uint32_t>( dirtyInstanceIndices_.size() );
		const uint32_t workCount = updateAll ? instanceHighWater_ : dirtyCnt;
		if ( workCount == 0u ) {
			return;
		}
		GpuBoundsUpdateUniforms u{};
		u.dirtyIndexCount = dirtyCnt;
		u.totalInstanceCount = instanceHighWater_;
		u.updateAllFlag = updateAll ? 1u : 0u;
		u.pad0 = 0u;

		[enc setComputePipelineState:psoUpdateBounds_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:dirtyIndicesBufs_[slot] offset:0 atIndex:1];
		[enc setBuffer:instanceGpuBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:countersBufs_[slot] offset:0 atIndex:3];
		const uint32_t tg = roundUpSimd32( workCount, kGpuSceneWorkgroupSize );
		const uint32_t groups = ( workCount + tg - 1u ) / tg;
		[enc dispatchThreadgroups:MTLSizeMake( groups, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
	}

	// ========================================================================
	// SPLIT TWO-PHASE GPU OCCLUSION CULLING (Split Around Real Depth / Hi-Z!)
	//
	// Phase 1 (`encodePhase1VisibleCull*`):
	//   - Resets frame cull state, optionally updates world bounds on GPU
	//   - Tests all active instances against frustum + previous-frame Hi-Z
	//   - Emits Phase-1 Simple-Static & Complex/Skinned draw lists + remap table
	//   - Writes Hi-Z-occluded candidates into `phase2CandidatesBuf_`
	//
	//   [Renderer rasterizes Phase-1 draws into Depth/VisBuffer & builds currHiZ]
	//
	// Phase 2 (`encodePhase2DisocclusionCull*`):
	//   - Indirectly re-tests ONLY deferred Phase-2 candidates against `currHiZTex`
	//   - Appends genuinely disoccluded instances to draw lists (slice recorded in
	//     `simplePhaseRange` / `complexPhaseRange` so Phase 1 is never double-drawn!)
	//   - Rebuilds the complete GPU `instanceClusterRemap[]` table!
	// ========================================================================
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, GpuSceneError>
	encodePhase1VisibleCullIntoEncoder( id<MTLComputeCommandEncoder> enc, const GpuCameraFrameData& cameraData,
										id<MTLTexture> prevHiZTex = nil, bool runGpuBoundsUpdate = false,
										bool updateAllBounds = false ) {
		if ( !cfg_.enabled ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure( GpuSceneError::Disabled );
		}
		if ( !initializedGpu_ ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure( GpuSceneError::NotInitialized );
		}
		if ( enc == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::ComputeEncoderCreationFailed );
		}

		const uint32_t slot = activeRingSlot_;
		waitForRingSlot( slot );

		GpuCameraFrameData camP1 = cameraData;
		camP1.instanceCount = std::min( camP1.instanceCount, gpuInstanceCap_ );
		camP1.maxSimpleDraws = std::min( camP1.maxSimpleDraws, gpuInstanceCap_ );
		camP1.maxComplexDraws = std::min( camP1.maxComplexDraws, gpuInstanceCap_ );
		camP1.maxPhase2Candidates = std::min( camP1.maxPhase2Candidates, gpuInstanceCap_ );
		camP1.meshBatchCount = std::min( camP1.meshBatchCount, gpuMeshBatchCap_ );
		camP1.materialSlotCount = std::min( camP1.materialSlotCount, gpuMaterialCap_ );
		camP1.visibleBitWordCount = ( std::max( camP1.instanceCount, 1u ) + 31u ) / 32u;
		camP1.phase = kGpuCullPhase1;
		if ( prevHiZTex == nil || ( camP1.flags & kGpuCamCameraCut ) != 0u ) {
			camP1.flags &= ~kGpuCamPrevHiZValid;
		}

		const uint32_t prevVisSlot = visBitsPingPong_ & 1u;
		const uint32_t currVisSlot = prevVisSlot ^ 1u;
		id<MTLTexture> boundPrevHiZ = ( prevHiZTex != nil ) ? prevHiZTex : dummyHiZTex_;

		// 1. Reset counters, phase ranges, indirect args & current visibility bitset
		[enc setComputePipelineState:psoReset_];
		[enc setBytes:&camP1 length:sizeof( camP1 ) atIndex:0];
		[enc setBuffer:visibleBitsBufs_[currVisSlot] offset:0 atIndex:1];
		[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:3];
		[enc setBuffer:simpleDispatchArgsBufs_[slot] offset:0 atIndex:4];
		[enc setBuffer:complexDispatchArgsBufs_[slot] offset:0 atIndex:5];
		[enc setBuffer:phase2DispatchArgsBufs_[slot] offset:0 atIndex:6];
		[enc setBuffer:countersBufs_[slot] offset:0 atIndex:7];
		[enc setBuffer:simplePhaseRangeBufs_[slot] offset:0 atIndex:8];
		[enc setBuffer:complexPhaseRangeBufs_[slot] offset:0 atIndex:9];
		[enc setBuffer:remapDispatchArgsBufs_[slot] offset:0 atIndex:10];
		const uint32_t resetThreads = std::max( camP1.visibleBitWordCount, 1u );
		const uint32_t resetTg = roundUpSimd32( resetThreads, kGpuSceneWorkgroupSize );
		[enc dispatchThreadgroups:MTLSizeMake( ( resetThreads + resetTg - 1u ) / resetTg, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( resetTg, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 2. Optional parallel GPU exact spectral-norm world-bounds recomputation
		if ( runGpuBoundsUpdate && cfg_.enableGpuBoundsUpdate ) {
			encodeUpdateBounds( enc, updateAllBounds );
		}

		// 3. Phase 1 Cull & Classify (Frustum + Prev Hi-Z -> Simple vs Complex + Phase-2 Candidates)
		if ( camP1.instanceCount > 0u ) {
			[enc setComputePipelineState:psoCullClassify_];
			[enc setBytes:&camP1 length:sizeof( camP1 ) atIndex:0];
			[enc setBuffer:instanceGpuBufs_[slot] offset:0 atIndex:1];
			[enc setBuffer:meshBatchGpuBufs_[slot] offset:0 atIndex:2];
			[enc setBuffer:materialGpuBufs_[slot] offset:0 atIndex:3];
			[enc setBuffer:visibleBitsBufs_[prevVisSlot] offset:0 atIndex:4];
			[enc setBuffer:visibleBitsBufs_[currVisSlot] offset:0 atIndex:5];
			[enc setBuffer:phase2CandidatesBuf_ offset:0 atIndex:6];
			[enc setBuffer:simpleVisibleRefsBufs_[slot] offset:0 atIndex:7];
			[enc setBuffer:simpleIndirectDrawsBufs_[slot] offset:0 atIndex:8];
			[enc setBuffer:complexVisibleRefsBufs_[slot] offset:0 atIndex:9];
			[enc setBuffer:complexIndirectDrawsBufs_[slot] offset:0 atIndex:10];
			[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:11];
			[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:12];
			[enc setBuffer:countersBufs_[slot] offset:0 atIndex:13];
			[enc setTexture:boundPrevHiZ atIndex:0];
			const uint32_t cullGroups =
				( camP1.instanceCount + kGpuSceneWorkgroupSize - 1u ) / kGpuSceneWorkgroupSize;
			[enc dispatchThreadgroups:MTLSizeMake( cullGroups, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( kGpuSceneWorkgroupSize, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}

		// 4. Finalize Phase-1 slice bounds, Phase-2 dispatch args & remap dispatch args
		[enc setComputePipelineState:psoFinalizeDispatch_];
		[enc setBytes:&camP1 length:sizeof( camP1 ) atIndex:0];
		[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:1];
		[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:countersBufs_[slot] offset:0 atIndex:3];
		[enc setBuffer:simpleDispatchArgsBufs_[slot] offset:0 atIndex:4];
		[enc setBuffer:complexDispatchArgsBufs_[slot] offset:0 atIndex:5];
		[enc setBuffer:phase2DispatchArgsBufs_[slot] offset:0 atIndex:6];
		[enc setBuffer:simplePhaseRangeBufs_[slot] offset:0 atIndex:7];
		[enc setBuffer:complexPhaseRangeBufs_[slot] offset:0 atIndex:8];
		[enc setBuffer:remapDispatchArgsBufs_[slot] offset:0 atIndex:9];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 5. Build Phase-1 GPU Instance-to-Cluster Remap Table for Phase-1 raster/LOD consumers
		encodeBuildInstanceClusterRemapIntoEncoder( enc, slot, camP1 );

		pendingPhase2Cam_ = camP1;
		pendingPhase2Slot_ = slot;
		pendingPhase2PrevVisSlot_ = prevVisSlot;
		pendingPhase2CurrVisSlot_ = currVisSlot;
		phase1EncodedForActiveSlot_ = true;
		visBitsPingPong_ = currVisSlot;
		++frameCounter_;
		return engine::fx::Result<engine::fx::Unit, GpuSceneError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, GpuSceneError>
	encodePhase1VisibleCull( id<MTLCommandBuffer> cmd, const GpuCameraFrameData& cameraData,
							 id<MTLTexture> prevHiZTex = nil, bool runGpuBoundsUpdate = false,
							 bool updateAllBounds = false ) {
		if ( cmd == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::InvalidCommandBuffer );
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::ComputeEncoderCreationFailed );
		}
		enc.label = @"GpuScene.Phase1VisibleCull";
		auto res = encodePhase1VisibleCullIntoEncoder( enc, cameraData, prevHiZTex, runGpuBoundsUpdate,
													   updateAllBounds );
		[enc endEncoding];
		return res;
	}

	// Phase 2: Called AFTER the renderer rasterizes Phase-1 visible geometry & builds current-frame Hi-Z!
	// Indirectly re-tests deferred occluded candidates against `currHiZTex`, appends genuinely disoccluded
	// instances into the Phase-2 draw slice, and updates the GPU Instance-to-Cluster Remap Table.
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, GpuSceneError>
	encodePhase2DisocclusionCullIntoEncoder( id<MTLComputeCommandEncoder> enc, id<MTLTexture> currHiZTex,
											 const GpuCameraFrameData* cameraOverride = nullptr ) {
		if ( !cfg_.enabled ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure( GpuSceneError::Disabled );
		}
		if ( !initializedGpu_ ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure( GpuSceneError::NotInitialized );
		}
		if ( !phase1EncodedForActiveSlot_ ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::InvalidPhaseOrder );
		}
		if ( enc == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::ComputeEncoderCreationFailed );
		}

		GpuCameraFrameData camP2 = ( cameraOverride != nullptr ) ? *cameraOverride : pendingPhase2Cam_;
		camP2.phase = kGpuCullPhase2;
		camP2.instanceCount = std::min( camP2.instanceCount, gpuInstanceCap_ );
		camP2.maxSimpleDraws = std::min( camP2.maxSimpleDraws, gpuInstanceCap_ );
		camP2.maxComplexDraws = std::min( camP2.maxComplexDraws, gpuInstanceCap_ );
		camP2.maxPhase2Candidates = std::min( camP2.maxPhase2Candidates, gpuInstanceCap_ );
		camP2.meshBatchCount = std::min( camP2.meshBatchCount, gpuMeshBatchCap_ );
		camP2.materialSlotCount = std::min( camP2.materialSlotCount, gpuMaterialCap_ );
		camP2.visibleBitWordCount = ( std::max( camP2.instanceCount, 1u ) + 31u ) / 32u;

		const uint32_t slot = pendingPhase2Slot_;
		const uint32_t prevVisSlot = pendingPhase2PrevVisSlot_;
		const uint32_t currVisSlot = pendingPhase2CurrVisSlot_;
		id<MTLTexture> boundCurrHiZ = ( currHiZTex != nil ) ? currHiZTex : dummyHiZTex_;

		if ( ( camP2.flags & kGpuCamEnableTwoPhase ) != 0u && ( camP2.flags & kGpuCamEnableHiZCull ) != 0u &&
			 camP2.instanceCount > 0u ) {
			[enc setComputePipelineState:psoCullClassify_];
			[enc setBytes:&camP2 length:sizeof( camP2 ) atIndex:0];
			[enc setBuffer:instanceGpuBufs_[slot] offset:0 atIndex:1];
			[enc setBuffer:meshBatchGpuBufs_[slot] offset:0 atIndex:2];
			[enc setBuffer:materialGpuBufs_[slot] offset:0 atIndex:3];
			[enc setBuffer:visibleBitsBufs_[prevVisSlot] offset:0 atIndex:4];
			[enc setBuffer:visibleBitsBufs_[currVisSlot] offset:0 atIndex:5];
			[enc setBuffer:phase2CandidatesBuf_ offset:0 atIndex:6];
			[enc setBuffer:simpleVisibleRefsBufs_[slot] offset:0 atIndex:7];
			[enc setBuffer:simpleIndirectDrawsBufs_[slot] offset:0 atIndex:8];
			[enc setBuffer:complexVisibleRefsBufs_[slot] offset:0 atIndex:9];
			[enc setBuffer:complexIndirectDrawsBufs_[slot] offset:0 atIndex:10];
			[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:11];
			[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:12];
			[enc setBuffer:countersBufs_[slot] offset:0 atIndex:13];
			[enc setTexture:boundCurrHiZ atIndex:0];
			[enc dispatchThreadgroupsWithIndirectBuffer:phase2DispatchArgsBufs_[slot]
								   indirectBufferOffset:0u
								  threadsPerThreadgroup:MTLSizeMake( kGpuSceneWorkgroupSize, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			// Re-finalize Phase-2 draw ranges & remap dispatch args
			[enc setComputePipelineState:psoFinalizeDispatch_];
			[enc setBytes:&camP2 length:sizeof( camP2 ) atIndex:0];
			[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:1];
			[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:2];
			[enc setBuffer:countersBufs_[slot] offset:0 atIndex:3];
			[enc setBuffer:simpleDispatchArgsBufs_[slot] offset:0 atIndex:4];
			[enc setBuffer:complexDispatchArgsBufs_[slot] offset:0 atIndex:5];
			[enc setBuffer:phase2DispatchArgsBufs_[slot] offset:0 atIndex:6];
			[enc setBuffer:simplePhaseRangeBufs_[slot] offset:0 atIndex:7];
			[enc setBuffer:complexPhaseRangeBufs_[slot] offset:0 atIndex:8];
			[enc setBuffer:remapDispatchArgsBufs_[slot] offset:0 atIndex:9];
			[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			// Rebuild full frame GPU Instance-to-Cluster Remap Table covering Phase 1 + Phase 2
			encodeBuildInstanceClusterRemapIntoEncoder( enc, slot, camP2 );
		}

		phase1EncodedForActiveSlot_ = false;
		return engine::fx::Result<engine::fx::Unit, GpuSceneError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, GpuSceneError>
	encodePhase2DisocclusionCull( id<MTLCommandBuffer> cmd, id<MTLTexture> currHiZTex,
								  const GpuCameraFrameData* cameraOverride = nullptr ) {
		if ( cmd == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::InvalidCommandBuffer );
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
				GpuSceneError::ComputeEncoderCreationFailed );
		}
		enc.label = @"GpuScene.Phase2DisocclusionCull";
		auto res = encodePhase2DisocclusionCullIntoEncoder( enc, currHiZTex, cameraOverride );
		[enc endEncoding];
		return res;
	}

	// Signals the active ring slot fence, commits prior-submitted pose history, snapshots
	// the complete submitted-slot handoff atomically, and advances the ring slot!
	void markFrameSubmitted( id<MTLCommandBuffer> cmd ) noexcept {
		if ( !initializedGpu_ || cmd == nil ) {
			return;
		}
		const uint32_t slot = activeRingSlot_;
		const uint64_t ticket = ++nextFenceTicket_;
		if ( uploadFenceEvent_ != nil ) {
			[cmd encodeSignalEvent:uploadFenceEvent_ value:ticket];
		}
		slotFenceTicket_[slot] = ticket;
		lastSubmittedRingSlot_ = slot;
		activeRingSlot_ = ( slot + 1u ) % ringDepth_;
		phase1EncodedForActiveSlot_ = false;
		commitSubmittedFrameBoundary();

		// Snapshot EVERY submitted-slot table, ticket, count, cut flag, and TLAS/BLAS together so
		// freezing a future CPU revision without uploading/submitting NEVER leaks ahead of GPU pixels!
		GpuSceneFrameHandoff snap{};
		snap.instanceBuffer = instanceGpuBufs_[slot];
		snap.meshBatchBuffer = meshBatchGpuBufs_[slot];
		snap.materialSlotBuffer = materialGpuBufs_[slot];
		snap.lightBuffer = lightGpuBufs_[slot];
		snap.simpleVisibleRefsBuffer = simpleVisibleRefsBufs_[slot];
		snap.simpleIndirectDrawsBuffer = simpleIndirectDrawsBufs_[slot];
		snap.simpleSummaryArgsBuffer = simpleSummaryArgsBufs_[slot];
		snap.simpleDispatchArgsBuffer = simpleDispatchArgsBufs_[slot];
		snap.simplePhaseRangeBuffer = simplePhaseRangeBufs_[slot];
		snap.complexVisibleRefsBuffer = complexVisibleRefsBufs_[slot];
		snap.complexIndirectDrawsBuffer = complexIndirectDrawsBufs_[slot];
		snap.complexSummaryArgsBuffer = complexSummaryArgsBufs_[slot];
		snap.complexDispatchArgsBuffer = complexDispatchArgsBufs_[slot];
		snap.complexPhaseRangeBuffer = complexPhaseRangeBufs_[slot];
		snap.phase2CandidatesBuffer = phase2CandidatesBuf_;
		snap.phase2DispatchArgsBuffer = phase2DispatchArgsBufs_[slot];
		snap.instanceClusterRemapBuffer = instanceClusterRemapBufs_[slot];
		snap.remapDispatchArgsBuffer = remapDispatchArgsBufs_[slot];
		snap.countersBuffer = countersBufs_[slot];
		snap.unifiedTlas = tlas_;
		snap.blasArray = cachedBlasSnapshot_;
		snap.frameIndex = frozenFrameIndex_;
		snap.frameRevision = lastSubmittedFrameRevision_;
		snap.completionEvent = uploadFenceEvent_;
		snap.ringSlot = slot;
		snap.instanceHighWater = instanceHighWater_;
		snap.activeInstanceCount = activeInstanceCount_;
		snap.activeLightCount = activeLightCount_;
		snap.materialSlotHighWater = materialHighWater_;
		snap.lightSlotHighWater = lightHighWater_;
		snap.maxRemapEntries = gpuRemapCap_;
		snap.fenceTicket = ticket;
		snap.metersPerUnit = kGpuSceneMetersPerUnit;
		snap.cameraCut = lastSyncWasCameraCut_;
		snap.frozen = false;
		submittedHandoffs_[slot] = snap;
		hasSubmittedHandoff_ = true;
	}

	// Builds and optionally compacts a real hardware triangle BLAS on Apple Silicon.
	[[nodiscard]] bool registerTriangleBlas( id<MTLCommandQueue> queue, std::span<const simd_float3> vertices,
											 std::span<const uint32_t> indices, uint32_t& outBlasHandle,
											 bool allowCompaction = true, std::string* errorOut = nullptr ) {
		if ( !initializedGpu_ || !cfg_.enableUnifiedTlas ) {
			setError( errorOut, "GpuScene unified TLAS is disabled or GPU not initialized" );
			return false;
		}
		if ( queue == nil || vertices.empty() || indices.size() < 3u || ( indices.size() % 3u ) != 0u ) {
			setError( errorOut, "Invalid triangle mesh input for GpuScene BLAS" );
			return false;
		}
		if ( blasMeta_.size() >= cfg_.maxTlasBlasEntries ) {
			setError( errorOut, "GpuScene BLAS count reached configured max_tlas_blas_entries" );
			return false;
		}

		std::vector<MTLPackedFloat3> packedVerts;
		packedVerts.reserve( vertices.size() );
		WorldAabb localB{ simd_float3{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
									   std::numeric_limits<float>::max() },
						  simd_float3{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
									   -std::numeric_limits<float>::max() },
						  true };
		for ( const simd_float3& v : vertices ) {
			packedVerts.push_back( MTLPackedFloat3Make( v.x, v.y, v.z ) );
			localB.bmin = simd_min( localB.bmin, v );
			localB.bmax = simd_max( localB.bmax, v );
		}

		id<MTLBuffer> vBuf = [device_ newBufferWithBytes:packedVerts.data()
												  length:packedVerts.size() * sizeof( MTLPackedFloat3 )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> iBuf = [device_ newBufferWithBytes:indices.data()
												  length:indices.size() * sizeof( uint32_t )
												 options:MTLResourceStorageModeShared];
		if ( !vBuf || !iBuf ) {
			setError( errorOut, "Failed to allocate GpuScene BLAS geometry buffers" );
			return false;
		}

		MTLAccelerationStructureTriangleGeometryDescriptor* geo =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		geo.vertexBuffer = vBuf;
		geo.vertexFormat = MTLAttributeFormatFloat3;
		geo.vertexStride = sizeof( MTLPackedFloat3 );
		geo.indexBuffer = iBuf;
		geo.indexType = MTLIndexTypeUInt32;
		geo.triangleCount = indices.size() / 3u;
		geo.opaque = YES;

		MTLPrimitiveAccelerationStructureDescriptor* blasDesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		blasDesc.geometryDescriptors = @[ geo ];
		blasDesc.usage = MTLAccelerationStructureUsageNone;

		const MTLAccelerationStructureSizes sizes = [device_ accelerationStructureSizesWithDescriptor:blasDesc];
		id<MTLAccelerationStructure> rawBlas =
			[device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
		id<MTLBuffer> scratch =
			[device_ newBufferWithLength:std::max<NSUInteger>( sizes.buildScratchBufferSize, 256u )
								 options:MTLResourceStorageModePrivate];
		if ( !rawBlas || !scratch ) {
			setError( errorOut, "Failed to allocate GpuScene raw BLAS or scratch" );
			return false;
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create acceleration structure encoder for BLAS" );
			return false;
		}
		[enc buildAccelerationStructure:rawBlas descriptor:blasDesc scratchBuffer:scratch scratchBufferOffset:0u];
		[enc writeCompactedAccelerationStructureSize:rawBlas toBuffer:compactionSizeBuf_ offset:0u];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "GpuScene BLAS build failed", cmd.error );
			return false;
		}

		uint32_t compactBytes = 0u;
		std::memcpy( &compactBytes, compactionSizeBuf_.contents, sizeof( compactBytes ) );
		const uint64_t rawBytes = static_cast<uint64_t>( sizes.accelerationStructureSize );
		id<MTLAccelerationStructure> finalBlas = rawBlas;
		uint64_t finalBytes = rawBytes;
		bool didCompact = false;
		if ( allowCompaction && compactBytes > 0u && uint64_t( compactBytes ) < rawBytes ) {
			id<MTLAccelerationStructure> compacted = [device_ newAccelerationStructureWithSize:compactBytes];
			if ( compacted != nil ) {
				id<MTLCommandBuffer> cCmd = [queue commandBuffer];
				id<MTLAccelerationStructureCommandEncoder> cEnc = [cCmd accelerationStructureCommandEncoder];
				[cEnc copyAndCompactAccelerationStructure:rawBlas toAccelerationStructure:compacted];
				[cEnc endEncoding];
				[cCmd commit];
				[cCmd waitUntilCompleted];
				if ( cCmd.status == MTLCommandBufferStatusCompleted ) {
					finalBlas = compacted;
					finalBytes = uint64_t( compactBytes );
					didCompact = true;
				}
			}
		}

		outBlasHandle = static_cast<uint32_t>( blasMeta_.size() );
		blasMeta_.push_back( BlasMeta{ localB, static_cast<uint32_t>( indices.size() / 3u ), rawBytes, finalBytes,
									   didCompact } );
		[blasObjArray_ addObject:finalBlas];
		cachedBlasSnapshot_ = [NSArray arrayWithArray:blasObjArray_];
		tlasDescBound_ = false;
		tlasTopologyDirty_ = true;
		return true;
	}

	// Encodes THE single unified scene TLAS rebuild or zero-alloc in-place refit for this frame.
	// Preserves TLAS dirty flags if encoding fails!
	[[nodiscard]] engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>
	encodeUpdateTlas( id<MTLCommandBuffer> cmd ) {
		if ( !cfg_.enabled ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure( GpuSceneError::Disabled );
		}
		if ( !initializedGpu_ ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
				GpuSceneError::NotInitialized );
		}
		const GpuTlasUpdateAction action = evaluateTlasUpdatePolicy();
		if ( action == GpuTlasUpdateAction::kNone || !cfg_.enableUnifiedTlas ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::success( GpuTlasUpdateAction::kNone );
		}
		if ( cmd == nil ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
				GpuSceneError::InvalidCommandBuffer );
		}
		if ( blasObjArray_ == nil ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
				GpuSceneError::TlasBuildFailed );
		}

		const uint32_t slot = activeRingSlot_;
		waitForRingSlot( slot );
		id<MTLBuffer> descBuf = tlasInstanceDescBufs_[slot];
		if ( descBuf == nil ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
				GpuSceneError::BufferAllocationFailed );
		}

		auto writeDesc = []( MTLAccelerationStructureInstanceDescriptor* dst, uint32_t idx,
							 const GpuInstanceRecord& inst ) noexcept {
			MTLAccelerationStructureInstanceDescriptor d{};
			const simd_float4x4& m = inst.worldFromLocal;
			d.transformationMatrix = MTLPackedFloat4x3(
				MTLPackedFloat3Make( m.columns[0].x, m.columns[0].y, m.columns[0].z ),
				MTLPackedFloat3Make( m.columns[1].x, m.columns[1].y, m.columns[1].z ),
				MTLPackedFloat3Make( m.columns[2].x, m.columns[2].y, m.columns[2].z ),
				MTLPackedFloat3Make( m.columns[3].x, m.columns[3].y, m.columns[3].z ) );
			MTLAccelerationStructureInstanceOptions opts = MTLAccelerationStructureInstanceOptionNone;
			if ( ( inst.flags & kGpuInstAlphaMasked ) == 0u ) {
				opts |= MTLAccelerationStructureInstanceOptionOpaque;
			}
			if ( ( inst.flags & kGpuInstTwoSided ) != 0u ) {
				opts |= MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
			}
			d.options = opts;
			uint32_t rayMaskVal = ( ( inst.flags & kGpuInstActive ) != 0u && ( inst.flags & kGpuInstVisible ) != 0u )
									  ? ( inst.rayMask & 0xFFu )
									  : 0u;
			if ( ( inst.flags & kGpuInstCastShadow ) == 0u ) {
				rayMaskVal &= ~kGpuRayMaskShadow;
			}
			d.mask = rayMaskVal;
			d.intersectionFunctionTableOffset = 0u;
			d.accelerationStructureIndex = inst.blasHandle;
			dst[idx] = d;
		};

		auto* descDst = static_cast<MTLAccelerationStructureInstanceDescriptor*>( descBuf.contents );

		if ( action == GpuTlasUpdateAction::kRefit && tlas_ != nil && !tlasDenseSlots_.empty() ) {
			const uint32_t count = static_cast<uint32_t>( tlasDenseSlots_.size() );
			for ( uint32_t i = 0u; i < count; ++i ) {
				writeDesc( descDst, i, instances_[tlasDenseSlots_[i]] );
			}
			tlasDesc_.instanceCount = count;
			tlasDesc_.instanceDescriptorBuffer = descBuf;
			tlasDesc_.instanceDescriptorBufferOffset = 0u;
			if ( !tlasDescBound_ ) {
				tlasDesc_.instanceDescriptorStride = sizeof( MTLAccelerationStructureInstanceDescriptor );
				tlasDesc_.instancedAccelerationStructures = blasObjArray_;
				tlasDesc_.usage = MTLAccelerationStructureUsageRefit;
				tlasDescBound_ = true;
			}
			id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
			if ( !enc ) {
				return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
					GpuSceneError::AccelEncoderCreationFailed );
			}
			enc.label = @"GpuScene.UnifiedTlasRefit";
			[enc refitAccelerationStructure:tlas_
								 descriptor:tlasDesc_
								destination:tlas_
							  scratchBuffer:tlasScratchBuf_
						scratchBufferOffset:0u];
			[enc endEncoding];
			++tlasRefitCount_;
			++tlasConsecutiveRefits_;
			tlasTransformsDirty_ = false;
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::success( GpuTlasUpdateAction::kRefit );
		}

		// Full unified TLAS Rebuild path
		tlasDenseSlots_.clear();
		for ( uint32_t i = 0u; i < instanceHighWater_; ++i ) {
			const auto& inst = instances_[i];
			const bool rayOk = ( ( inst.flags & kGpuInstActive ) != 0u ) &&
							   ( ( inst.flags & kGpuInstRaytraceable ) != 0u ) &&
							   ( inst.blasHandle < blasMeta_.size() );
			if ( rayOk ) {
				const uint32_t denseIdx = static_cast<uint32_t>( tlasDenseSlots_.size() );
				tlasDenseSlots_.push_back( i );
				tlasSlotInDense_[i] = denseIdx;
				tlasCurrAabbs_[i] = transformAabb( inst.worldFromLocal, blasMeta_[inst.blasHandle].localBounds );
				tlasBuildAabbs_[i] = tlasCurrAabbs_[i];
				writeDesc( descDst, denseIdx, inst );
			} else {
				tlasSlotInDense_[i] = kGpuSceneInvalidSlot;
			}
		}

		const uint32_t denseCount = static_cast<uint32_t>( tlasDenseSlots_.size() );
		tlasActiveInstances_ = denseCount;
		if ( denseCount == 0u ) {
			tlasBuilt_ = false;
			tlasTopologyDirty_ = false;
			tlasTransformsDirty_ = false;
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::success( GpuTlasUpdateAction::kNone );
		}

		tlasDesc_.instancedAccelerationStructures = blasObjArray_;
		tlasDesc_.instanceCount = denseCount;
		tlasDesc_.instanceDescriptorBuffer = descBuf;
		tlasDesc_.instanceDescriptorBufferOffset = 0u;
		tlasDesc_.instanceDescriptorStride = sizeof( MTLAccelerationStructureInstanceDescriptor );
		tlasDesc_.usage = MTLAccelerationStructureUsageRefit;
		tlasDescBound_ = true;

		const MTLAccelerationStructureSizes sizes = [device_ accelerationStructureSizesWithDescriptor:tlasDesc_];
		if ( tlas_ == nil || sizes.accelerationStructureSize > tlasCapacityBytes_ ) {
			id<MTLAccelerationStructure> nextTlas =
				[device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
			if ( nextTlas == nil ) {
				return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
					GpuSceneError::BufferAllocationFailed );
			}
			tlas_ = nextTlas;
			tlasCapacityBytes_ = static_cast<size_t>( sizes.accelerationStructureSize );
		}
		const size_t needScratch = static_cast<size_t>(
			std::max( sizes.buildScratchBufferSize, sizes.refitScratchBufferSize ) );
		if ( tlasScratchBuf_ == nil || needScratch > tlasScratchBytes_ ) {
			const size_t nextScratchLen = std::max<size_t>( needScratch, 65536u );
			id<MTLBuffer> nextScratch =
				[device_ newBufferWithLength:nextScratchLen options:MTLResourceStorageModePrivate];
			if ( nextScratch == nil ) {
				return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
					GpuSceneError::BufferAllocationFailed );
			}
			tlasScratchBuf_ = nextScratch;
			tlasScratchBytes_ = nextScratchLen;
		}

		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		if ( !enc ) {
			return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
				GpuSceneError::AccelEncoderCreationFailed );
		}
		enc.label = @"GpuScene.UnifiedTlasRebuild";
		[enc buildAccelerationStructure:tlas_
							 descriptor:tlasDesc_
						  scratchBuffer:tlasScratchBuf_
					scratchBufferOffset:0u];
		[enc endEncoding];

		++tlasRebuildCount_;
		tlasConsecutiveRefits_ = 0u;
		tlasBuilt_ = true;
		tlasTopologyDirty_ = false;
		tlasTransformsDirty_ = false;
		return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::success( GpuTlasUpdateAction::kRebuild );
	}

	// Complete frame-owned GPU handoff view for Renderer & VisBuffer consumers!
	// Always returns the last SUBMITTED slot snapshot so freezing a later CPU revision without
	// GPU upload/submission never leaks ahead of the actual submitted GPU tables and pixels.
	[[nodiscard]] GpuSceneFrameHandoff frameHandoff() const noexcept {
		if ( !initializedGpu_ || !hasSubmittedHandoff_ ) {
			return GpuSceneFrameHandoff{};
		}
		return submittedHandoffs_[lastSubmittedRingSlot_];
	}

	// GPU readback & buffer views (zero CPU heap allocs!)
	[[nodiscard]] GpuSceneCounters readGpuCounters() const noexcept {
		if ( !initializedGpu_ || countersBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuSceneCounters{};
		}
		return *static_cast<const GpuSceneCounters*>( countersBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuPhaseDrawRange readSimplePhaseRange() const noexcept {
		if ( !initializedGpu_ || simplePhaseRangeBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuPhaseDrawRange{};
		}
		return *static_cast<const GpuPhaseDrawRange*>( simplePhaseRangeBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuPhaseDrawRange readComplexPhaseRange() const noexcept {
		if ( !initializedGpu_ || complexPhaseRangeBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuPhaseDrawRange{};
		}
		return *static_cast<const GpuPhaseDrawRange*>( complexPhaseRangeBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuDrawIndexedIndirectArgs readSimpleSummaryArgs() const noexcept {
		if ( !initializedGpu_ || simpleSummaryArgsBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuDrawIndexedIndirectArgs{};
		}
		return *static_cast<const GpuDrawIndexedIndirectArgs*>(
			simpleSummaryArgsBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuDrawIndexedIndirectArgs readComplexSummaryArgs() const noexcept {
		if ( !initializedGpu_ || complexSummaryArgsBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuDrawIndexedIndirectArgs{};
		}
		return *static_cast<const GpuDrawIndexedIndirectArgs*>(
			complexSummaryArgsBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuDispatchIndirectArgs readSimpleDispatchArgs() const noexcept {
		if ( !initializedGpu_ || simpleDispatchArgsBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuDispatchIndirectArgs{};
		}
		return *static_cast<const GpuDispatchIndirectArgs*>(
			simpleDispatchArgsBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] GpuDispatchIndirectArgs readComplexDispatchArgs() const noexcept {
		if ( !initializedGpu_ || complexDispatchArgsBufs_[lastSubmittedRingSlot_] == nil ) {
			return GpuDispatchIndirectArgs{};
		}
		return *static_cast<const GpuDispatchIndirectArgs*>(
			complexDispatchArgsBufs_[lastSubmittedRingSlot_].contents );
	}
	[[nodiscard]] std::span<const GpuVisibleInstanceRef> gpuSimpleVisibleRefs() const noexcept {
		if ( !initializedGpu_ || simpleVisibleRefsBufs_[lastSubmittedRingSlot_] == nil ) {
			return {};
		}
		const uint32_t n = std::min( readSimpleSummaryArgs().instanceCount, gpuInstanceCap_ );
		return std::span<const GpuVisibleInstanceRef>(
			static_cast<const GpuVisibleInstanceRef*>( simpleVisibleRefsBufs_[lastSubmittedRingSlot_].contents ),
			n );
	}
	[[nodiscard]] std::span<const GpuVisibleInstanceRef> gpuComplexVisibleRefs() const noexcept {
		if ( !initializedGpu_ || complexVisibleRefsBufs_[lastSubmittedRingSlot_] == nil ) {
			return {};
		}
		const uint32_t n = std::min( readComplexSummaryArgs().instanceCount, gpuInstanceCap_ );
		return std::span<const GpuVisibleInstanceRef>(
			static_cast<const GpuVisibleInstanceRef*>( complexVisibleRefsBufs_[lastSubmittedRingSlot_].contents ),
			n );
	}
	[[nodiscard]] std::span<const GpuDrawIndexedIndirectArgs> gpuSimpleIndirectDraws() const noexcept {
		if ( !initializedGpu_ || simpleIndirectDrawsBufs_[lastSubmittedRingSlot_] == nil ) {
			return {};
		}
		const uint32_t n = std::min( readSimpleSummaryArgs().instanceCount, gpuInstanceCap_ );
		return std::span<const GpuDrawIndexedIndirectArgs>(
			static_cast<const GpuDrawIndexedIndirectArgs*>(
				simpleIndirectDrawsBufs_[lastSubmittedRingSlot_].contents ),
			n );
	}
	[[nodiscard]] std::span<const GpuDrawIndexedIndirectArgs> gpuComplexIndirectDraws() const noexcept {
		if ( !initializedGpu_ || complexIndirectDrawsBufs_[lastSubmittedRingSlot_] == nil ) {
			return {};
		}
		const uint32_t n = std::min( readComplexSummaryArgs().instanceCount, gpuInstanceCap_ );
		return std::span<const GpuDrawIndexedIndirectArgs>(
			static_cast<const GpuDrawIndexedIndirectArgs*>(
				complexIndirectDrawsBufs_[lastSubmittedRingSlot_].contents ),
			n );
	}
	[[nodiscard]] std::span<const GpuInstanceClusterRemap> gpuInstanceClusterRemaps() const noexcept {
		if ( !initializedGpu_ || instanceClusterRemapBufs_[lastSubmittedRingSlot_] == nil ) {
			return {};
		}
		const uint32_t n = std::min( readGpuCounters().remapEntryCount, gpuRemapCap_ );
		return std::span<const GpuInstanceClusterRemap>(
			static_cast<const GpuInstanceClusterRemap*>(
				instanceClusterRemapBufs_[lastSubmittedRingSlot_].contents ),
			n );
	}

	[[nodiscard]] id<MTLBuffer> instanceGpuBuffer() const noexcept {
		return instanceGpuBufs_[hasSubmittedHandoff_ ? lastSubmittedRingSlot_ : activeRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> meshBatchGpuBuffer() const noexcept {
		return meshBatchGpuBufs_[hasSubmittedHandoff_ ? lastSubmittedRingSlot_ : activeRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> materialGpuBuffer() const noexcept {
		return materialGpuBufs_[hasSubmittedHandoff_ ? lastSubmittedRingSlot_ : activeRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> lightGpuBuffer() const noexcept {
		return lightGpuBufs_[hasSubmittedHandoff_ ? lastSubmittedRingSlot_ : activeRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> simpleIndirectDrawsBuffer() const noexcept {
		return simpleIndirectDrawsBufs_[lastSubmittedRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> complexIndirectDrawsBuffer() const noexcept {
		return complexIndirectDrawsBufs_[lastSubmittedRingSlot_];
	}
	[[nodiscard]] id<MTLBuffer> instanceClusterRemapBuffer() const noexcept {
		return instanceClusterRemapBufs_[lastSubmittedRingSlot_];
	}
	[[nodiscard]] id<MTLAccelerationStructure> tlas() const noexcept { return tlas_; }
	[[nodiscard]] NSArray<id<MTLAccelerationStructure>>* blasArray() const noexcept { return blasObjArray_; }

	[[nodiscard]] size_t totalGpuBytes() const noexcept {
		if ( !cfg_.enabled || !initializedGpu_ ) {
			return 0u;
		}
		size_t total = 0u;
		auto addBuf = [&]( id<MTLBuffer> b ) noexcept {
			if ( b != nil ) {
				total += static_cast<size_t>( b.length );
			}
		};
		addBuf( phase2CandidatesBuf_ );
		addBuf( visibleBitsBufs_[0] );
		addBuf( visibleBitsBufs_[1] );
		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			addBuf( instanceGpuBufs_[s] );
			addBuf( meshBatchGpuBufs_[s] );
			addBuf( materialGpuBufs_[s] );
			addBuf( lightGpuBufs_[s] );
			addBuf( instanceStagingBufs_[s] );
			addBuf( meshBatchStagingBufs_[s] );
			addBuf( materialStagingBufs_[s] );
			addBuf( lightStagingBufs_[s] );
			addBuf( dirtyIndicesBufs_[s] );
			addBuf( simpleVisibleRefsBufs_[s] );
			addBuf( simpleIndirectDrawsBufs_[s] );
			addBuf( complexVisibleRefsBufs_[s] );
			addBuf( complexIndirectDrawsBufs_[s] );
			addBuf( simpleSummaryArgsBufs_[s] );
			addBuf( complexSummaryArgsBufs_[s] );
			addBuf( simpleDispatchArgsBufs_[s] );
			addBuf( complexDispatchArgsBufs_[s] );
			addBuf( phase2DispatchArgsBufs_[s] );
			addBuf( simplePhaseRangeBufs_[s] );
			addBuf( complexPhaseRangeBufs_[s] );
			addBuf( remapDispatchArgsBufs_[s] );
			addBuf( instanceClusterRemapBufs_[s] );
			addBuf( countersBufs_[s] );
			addBuf( tlasInstanceDescBufs_[s] );
		}
		if ( tlas_ != nil ) {
			total += static_cast<size_t>( tlas_.allocatedSize );
		}
		addBuf( tlasScratchBuf_ );
		addBuf( compactionSizeBuf_ );
		if ( blasObjArray_ != nil ) {
			for ( id<MTLAccelerationStructure> b in blasObjArray_ ) {
				total += static_cast<size_t>( b.allocatedSize );
			}
		}
		return total;
	}
#else
	[[nodiscard]] size_t totalGpuBytes() const noexcept { return 0u; }
#endif

private:
#if defined( __OBJC__ ) && defined( __APPLE__ )
	void encodeBuildInstanceClusterRemapIntoEncoder( id<MTLComputeCommandEncoder> enc, uint32_t slot,
													 const GpuCameraFrameData& cam ) const noexcept {
		GpuRemapBuildUniforms u{};
		u.maxRemapEntries = gpuRemapCap_;
		u.maxSimpleDraws = cam.maxSimpleDraws;
		u.maxComplexDraws = cam.maxComplexDraws;
		u.meshBatchCount = cam.meshBatchCount;
		[enc setComputePipelineState:psoBuildRemap_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:simpleSummaryArgsBufs_[slot] offset:0 atIndex:1];
		[enc setBuffer:complexSummaryArgsBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:simpleVisibleRefsBufs_[slot] offset:0 atIndex:3];
		[enc setBuffer:complexVisibleRefsBufs_[slot] offset:0 atIndex:4];
		[enc setBuffer:meshBatchGpuBufs_[slot] offset:0 atIndex:5];
		[enc setBuffer:instanceClusterRemapBufs_[slot] offset:0 atIndex:6];
		[enc setBuffer:countersBufs_[slot] offset:0 atIndex:7];
		[enc dispatchThreadgroupsWithIndirectBuffer:remapDispatchArgsBufs_[slot]
							   indirectBufferOffset:0u
							  threadsPerThreadgroup:MTLSizeMake( kGpuSceneWorkgroupSize, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
	}

	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	static bool readShaderFile( const char* relPath, std::string& appendTo, std::string* errorOut ) {
		std::ifstream f( relPath );
		if ( !f ) {
			f.open( std::string( "../" ) + relPath );
		}
		if ( !f ) {
			setError( errorOut, ( std::string( "Missing GpuScene shader file: " ) + relPath ).c_str() );
			return false;
		}
		std::string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
		if ( s.starts_with( "#pragma once" ) ) {
			const size_t nl = s.find( '\n' );
			if ( nl != std::string::npos ) {
				s.erase( 0u, nl + 1u );
			}
		}
		appendTo += s;
		appendTo += "\n";
		return true;
	}

	bool buildPso( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing GpuScene Metal compute kernel" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to create GpuScene compute PSO", err );
			return false;
		}
		return true;
	}

	static constexpr uint32_t roundUpSimd32( uint32_t count, uint32_t maxTg ) noexcept {
		const uint32_t clamped = std::max( count, 1u );
		const uint32_t rounded = ( ( clamped + 31u ) / 32u ) * 32u;
		return std::min( rounded, maxTg );
	}

	void waitForRingSlot( uint32_t slot ) const noexcept {
		if ( uploadFenceEvent_ == nil || slot >= kMaxRingDepth ) {
			return;
		}
		const uint64_t target = slotFenceTicket_[slot];
		if ( target == 0ull || uploadFenceEvent_.signaledValue >= target ) {
			return;
		}
		while ( uploadFenceEvent_.signaledValue < target ) {
			[NSThread sleepForTimeInterval:0.0001];
		}
	}

	bool allocateGpuTablesForCapacity( std::string* errorOut ) {
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		const size_t instBytes = std::max<size_t>( size_t( instanceCapacity_ ) * sizeof( GpuInstanceRecord ), 16u );
		const size_t batchBytes =
			std::max<size_t>( size_t( meshBatchCapacity_ ) * sizeof( GpuMeshletBatchRecord ), 16u );
		const size_t matBytes =
			std::max<size_t>( size_t( materialCapacity_ ) * sizeof( GpuMaterialSlotRecord ), 16u );
		const size_t lightBytes = std::max<size_t>( size_t( lightCapacity_ ) * sizeof( GpuLightRecord ), 16u );
		const size_t visBitBytes =
			std::max<size_t>( size_t( ( instanceCapacity_ + 31u ) / 32u ) * sizeof( uint32_t ), 16u );
		const uint32_t remapCap = std::max<uint32_t>( instanceCapacity_ * 4u, 256u );

		phase2CandidatesBuf_ = [device_
			newBufferWithLength:std::max<size_t>( size_t( instanceCapacity_ ) * sizeof( uint32_t ), 16u )
						options:priv];
		visibleBitsBufs_[0] = [device_ newBufferWithLength:visBitBytes options:shared];
		visibleBitsBufs_[1] = [device_ newBufferWithLength:visBitBytes options:shared];
		if ( !phase2CandidatesBuf_ || !visibleBitsBufs_[0] || !visibleBitsBufs_[1] ) {
			setError( errorOut, "Failed to allocate GpuScene persistent GPU visibility buffers" );
			return false;
		}
		std::memset( visibleBitsBufs_[0].contents, 0, visBitBytes );
		std::memset( visibleBitsBufs_[1].contents, 0, visBitBytes );

		for ( uint32_t s = 0u; s < ringDepth_; ++s ) {
			instanceGpuBufs_[s] = [device_ newBufferWithLength:instBytes options:priv];
			meshBatchGpuBufs_[s] = [device_ newBufferWithLength:batchBytes options:priv];
			materialGpuBufs_[s] = [device_ newBufferWithLength:matBytes options:priv];
			lightGpuBufs_[s] = [device_ newBufferWithLength:lightBytes options:priv];
			instanceStagingBufs_[s] = [device_ newBufferWithLength:instBytes options:shared];
			meshBatchStagingBufs_[s] = [device_ newBufferWithLength:batchBytes options:shared];
			materialStagingBufs_[s] = [device_ newBufferWithLength:matBytes options:shared];
			lightStagingBufs_[s] = [device_ newBufferWithLength:lightBytes options:shared];
			dirtyIndicesBufs_[s] = [device_
				newBufferWithLength:std::max<size_t>( size_t( instanceCapacity_ ) * sizeof( uint32_t ), 16u )
							options:shared];
			simpleVisibleRefsBufs_[s] =
				[device_ newBufferWithLength:size_t( instanceCapacity_ ) * sizeof( GpuVisibleInstanceRef )
									 options:shared];
			simpleIndirectDrawsBufs_[s] =
				[device_ newBufferWithLength:size_t( instanceCapacity_ ) * sizeof( GpuDrawIndexedIndirectArgs )
									 options:shared];
			complexVisibleRefsBufs_[s] =
				[device_ newBufferWithLength:size_t( instanceCapacity_ ) * sizeof( GpuVisibleInstanceRef )
									 options:shared];
			complexIndirectDrawsBufs_[s] =
				[device_ newBufferWithLength:size_t( instanceCapacity_ ) * sizeof( GpuDrawIndexedIndirectArgs )
									 options:shared];
			simpleSummaryArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDrawIndexedIndirectArgs ) options:shared];
			complexSummaryArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDrawIndexedIndirectArgs ) options:shared];
			simpleDispatchArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDispatchIndirectArgs ) options:shared];
			complexDispatchArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDispatchIndirectArgs ) options:shared];
			phase2DispatchArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDispatchIndirectArgs ) options:shared];
			simplePhaseRangeBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuPhaseDrawRange ) options:shared];
			complexPhaseRangeBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuPhaseDrawRange ) options:shared];
			remapDispatchArgsBufs_[s] =
				[device_ newBufferWithLength:sizeof( GpuDispatchIndirectArgs ) options:shared];
			instanceClusterRemapBufs_[s] =
				[device_ newBufferWithLength:size_t( remapCap ) * sizeof( GpuInstanceClusterRemap )
									 options:shared];
			countersBufs_[s] = [device_ newBufferWithLength:sizeof( GpuSceneCounters ) options:shared];
			if ( cfg_.enableUnifiedTlas ) {
				tlasInstanceDescBufs_[s] = [device_
					newBufferWithLength:size_t( instanceCapacity_ ) *
										sizeof( MTLAccelerationStructureInstanceDescriptor )
								options:shared];
			}

			if ( !instanceGpuBufs_[s] || !meshBatchGpuBufs_[s] || !materialGpuBufs_[s] || !lightGpuBufs_[s] ||
				 !instanceStagingBufs_[s] || !meshBatchStagingBufs_[s] || !materialStagingBufs_[s] ||
				 !lightStagingBufs_[s] || !dirtyIndicesBufs_[s] || !simpleVisibleRefsBufs_[s] ||
				 !simpleIndirectDrawsBufs_[s] || !complexVisibleRefsBufs_[s] || !complexIndirectDrawsBufs_[s] ||
				 !simpleSummaryArgsBufs_[s] || !complexSummaryArgsBufs_[s] || !simpleDispatchArgsBufs_[s] ||
				 !complexDispatchArgsBufs_[s] || !phase2DispatchArgsBufs_[s] || !simplePhaseRangeBufs_[s] ||
				 !complexPhaseRangeBufs_[s] || !remapDispatchArgsBufs_[s] || !instanceClusterRemapBufs_[s] ||
				 !countersBufs_[s] || ( cfg_.enableUnifiedTlas && !tlasInstanceDescBufs_[s] ) ) {
				setError( errorOut, "Failed to allocate GpuScene ring buffers" );
				return false;
			}
			std::memset( countersBufs_[s].contents, 0, sizeof( GpuSceneCounters ) );
			std::memset( simpleSummaryArgsBufs_[s].contents, 0, sizeof( GpuDrawIndexedIndirectArgs ) );
			std::memset( complexSummaryArgsBufs_[s].contents, 0, sizeof( GpuDrawIndexedIndirectArgs ) );
			std::memset( simplePhaseRangeBufs_[s].contents, 0, sizeof( GpuPhaseDrawRange ) );
			std::memset( complexPhaseRangeBufs_[s].contents, 0, sizeof( GpuPhaseDrawRange ) );
		}

		gpuInstanceCap_ = instanceCapacity_;
		gpuMeshBatchCap_ = meshBatchCapacity_;
		gpuMaterialCap_ = materialCapacity_;
		gpuLightCap_ = lightCapacity_;
		gpuRemapCap_ = remapCap;
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoReset_ = nil;
	id<MTLComputePipelineState> psoUpdateBounds_ = nil;
	id<MTLComputePipelineState> psoCullClassify_ = nil;
	id<MTLComputePipelineState> psoFinalizeDispatch_ = nil;
	id<MTLComputePipelineState> psoBuildRemap_ = nil;

	id<MTLSharedEvent> uploadFenceEvent_ = nil;
	uint64_t nextFenceTicket_ = 0ull;
	std::array<uint64_t, kMaxRingDepth> slotFenceTicket_{};
	std::array<GpuSceneFrameHandoff, kMaxRingDepth> submittedHandoffs_{};
	bool hasSubmittedHandoff_ = false;
	NSArray<id<MTLAccelerationStructure>>* cachedBlasSnapshot_ = nil;

	id<MTLBuffer> instanceGpuBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> meshBatchGpuBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> materialGpuBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> lightGpuBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> phase2CandidatesBuf_ = nil;
	id<MTLBuffer> visibleBitsBufs_[2] = { nil, nil };
	id<MTLTexture> dummyHiZTex_ = nil;

	id<MTLBuffer> instanceStagingBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> meshBatchStagingBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> materialStagingBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> lightStagingBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> dirtyIndicesBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> simpleVisibleRefsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> simpleIndirectDrawsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> complexVisibleRefsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> complexIndirectDrawsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> simpleSummaryArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> complexSummaryArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> simpleDispatchArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> complexDispatchArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> phase2DispatchArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> simplePhaseRangeBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> complexPhaseRangeBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> remapDispatchArgsBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> instanceClusterRemapBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	id<MTLBuffer> countersBufs_[kMaxRingDepth] = { nil, nil, nil, nil };

	// Unified TLAS Metal resources (single frame owner!)
	NSMutableArray<id<MTLAccelerationStructure>>* blasObjArray_ = nil;
	MTLInstanceAccelerationStructureDescriptor* tlasDesc_ = nil;
	id<MTLAccelerationStructure> tlas_ = nil;
	id<MTLBuffer> tlasScratchBuf_ = nil;
	id<MTLBuffer> compactionSizeBuf_ = nil;
	id<MTLBuffer> tlasInstanceDescBufs_[kMaxRingDepth] = { nil, nil, nil, nil };
	size_t tlasCapacityBytes_ = 0u;
	size_t tlasScratchBytes_ = 0u;
	bool tlasDescBound_ = false;
	bool initializedGpu_ = false;
	bool phase1EncodedForActiveSlot_ = false;
	GpuCameraFrameData pendingPhase2Cam_{};
	uint32_t pendingPhase2Slot_ = 0u;
	uint32_t pendingPhase2PrevVisSlot_ = 0u;
	uint32_t pendingPhase2CurrVisSlot_ = 0u;
	uint32_t gpuInstanceCap_ = 0u;
	uint32_t gpuMeshBatchCap_ = 0u;
	uint32_t gpuMaterialCap_ = 0u;
	uint32_t gpuLightCap_ = 0u;
	uint32_t gpuRemapCap_ = 0u;
	uint32_t activeRingSlot_ = 0u;
	uint32_t lastSubmittedRingSlot_ = 0u;
	uint32_t visBitsPingPong_ = 0u;
#endif

	GpuSceneConfig cfg_{};
	bool initializedCpu_ = false;
	bool frameFrozen_ = false;
	bool lastSyncWasCameraCut_ = false;
	uint32_t ringDepth_ = 2u;
	uint64_t frozenFrameIndex_ = 0ull;
	uint64_t frameRevision_ = 0ull;
	uint64_t lastSubmittedFrameRevision_ = 0ull;

	uint32_t instanceCapacity_ = 0u;
	uint32_t meshBatchCapacity_ = 0u;
	uint32_t materialCapacity_ = 0u;
	uint32_t lightCapacity_ = 0u;
	uint32_t instanceHighWater_ = 0u;
	uint32_t meshBatchHighWater_ = 0u;
	uint32_t materialHighWater_ = 0u;
	uint32_t lightHighWater_ = 0u;
	uint32_t activeInstanceCount_ = 0u;
	uint32_t activeLightCount_ = 0u;
	uint32_t simpleStaticCount_ = 0u;
	uint32_t complexDynamicCount_ = 0u;

	std::vector<GpuInstanceRecord> instances_{};
	std::vector<simd_float4x4> submittedWorldFromLocal_{};
	std::vector<uint8_t> slotHistoryEligible_{};
	std::vector<uint8_t> slotMarkedMovedCurr_{};
	std::vector<uint8_t> slotMarkedCreatedCurr_{};
	std::vector<uint32_t> movedSlotsPrevFrame_{};
	std::vector<uint32_t> movedSlotsCurrFrame_{};
	std::vector<uint32_t> newlyCreatedCurrFrame_{};

	std::vector<GpuMeshletBatchRecord> meshBatches_{};
	std::vector<uint8_t> meshBatchResident_{};
	std::vector<GpuMaterialSlotRecord> materialSlots_{};
	std::vector<uint8_t> materialSlotResident_{};
	std::vector<GpuLightRecord> lights_{};

	std::vector<uint64_t> dirtyInstanceBits_{};
	std::vector<uint64_t> dirtyLightBits_{};
	std::vector<uint64_t> dirtyMeshBatchBits_{};
	std::vector<uint64_t> dirtyMaterialBits_{};
	std::array<std::vector<uint64_t>, kMaxRingDepth> slotDirtyInstanceBits_{};
	std::array<std::vector<uint64_t>, kMaxRingDepth> slotDirtyLightBits_{};
	std::array<std::vector<uint64_t>, kMaxRingDepth> slotDirtyMeshBatchBits_{};
	std::array<std::vector<uint64_t>, kMaxRingDepth> slotDirtyMaterialBits_{};
	std::vector<GpuDirtyRange> slotUploadInstanceRanges_{};
	std::vector<GpuDirtyRange> slotUploadLightRanges_{};
	std::vector<GpuDirtyRange> slotUploadMeshBatchRanges_{};
	std::vector<GpuDirtyRange> slotUploadMaterialRanges_{};
	std::vector<uint64_t> simpleStaticMask_{};
	std::vector<uint64_t> complexDynamicMask_{};

	std::vector<uint32_t> entityToInstanceSlot_{};
	std::vector<uint32_t> entityToLightSlot_{};
	std::vector<engine::ecs::Entity> slotOwnerEntity_{};
	std::vector<engine::ecs::Entity> lightOwnerEntity_{};
	std::vector<uint64_t> slotProxyRev_{};
	std::vector<uint64_t> slotMeshRev_{};
	std::vector<uint64_t> slotMatRev_{};
	std::vector<uint64_t> slotSeenEpoch_{};
	std::vector<uint64_t> lightRev_{};
	std::vector<uint64_t> lightSeenEpoch_{};
	std::vector<uint32_t> freeInstanceSlots_{};
	std::vector<uint32_t> freeLightSlots_{};

	std::vector<GpuDirtyRange> dirtyInstanceRanges_{};
	std::vector<uint32_t> dirtyInstanceIndices_{};
	std::vector<GpuDirtyRange> dirtyLightRanges_{};
	std::vector<GpuDirtyRange> dirtyMeshBatchRanges_{};
	std::vector<GpuDirtyRange> dirtyMaterialRanges_{};
	std::vector<GpuSceneDirtyWorldBounds> dirtyWorldBounds_{};
	std::vector<GpuSceneResolutionDiagnostic> resolutionDiagnostics_{};

	std::vector<GpuVisibleInstanceRef> cpuSimpleVisible_{};
	std::vector<GpuVisibleInstanceRef> cpuComplexVisible_{};
	std::vector<GpuDrawIndexedIndirectArgs> cpuSimpleDraws_{};
	std::vector<GpuDrawIndexedIndirectArgs> cpuComplexDraws_{};

	std::vector<BlasMeta> blasMeta_{};
	std::vector<uint32_t> tlasDenseSlots_{};
	std::vector<uint32_t> tlasSlotInDense_{};
	std::vector<WorldAabb> tlasBuildAabbs_{};
	std::vector<WorldAabb> tlasCurrAabbs_{};

	uint64_t syncEpoch_ = 0ull;
	uint32_t deltaRevision_ = 0u;
	uint32_t frameCounter_ = 0u;
	std::pair<uint64_t, uint64_t> lastProxyRouting_{ 0ull, 0ull };
	std::pair<uint64_t, uint64_t> lastMeshRouting_{ 0ull, 0ull };
	std::pair<uint64_t, uint64_t> lastMaterialRouting_{ 0ull, 0ull };
	std::pair<uint64_t, uint64_t> lastLightRouting_{ 0ull, 0ull };
	bool hasSyncedOnce_ = false;
	GpuDirtyUploadSummary lastUploadSummary_{};

	bool tlasBuilt_ = false;
	bool tlasTopologyDirty_ = false;
	bool tlasTransformsDirty_ = false;
	uint32_t tlasRebuildCount_ = 0u;
	uint32_t tlasRefitCount_ = 0u;
	uint32_t tlasConsecutiveRefits_ = 0u;
	uint32_t tlasActiveInstances_ = 0u;
};

// ============================================================================
// 6. Genuine Composable `engine::fx::Effect` Operations & Capabilities
//    (Zero Result-alias fakes — real lazy algebraic effects composed via
//     `.flatMap(...)` over explicit pure capability environments!)
// ============================================================================
struct GpuSceneSyncCap {
	GpuScene* scene = nullptr;
	const engine::ecs::Registry* world = nullptr;
	bool cameraCut = false;
};

[[nodiscard]] inline auto makeSyncFromEcsEffect( bool failOnUnresolved = false ) {
	return engine::fx::defer<GpuSceneSyncStats, GpuSceneError, GpuSceneSyncCap>(
		[failOnUnresolved]( const GpuSceneSyncCap& cap )
			-> engine::fx::Result<GpuSceneSyncStats, GpuSceneError> {
			if ( cap.scene == nullptr || cap.world == nullptr ) {
				return engine::fx::Result<GpuSceneSyncStats, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			if ( !cap.scene->isEnabled() ) {
				return engine::fx::Result<GpuSceneSyncStats, GpuSceneError>::failure( GpuSceneError::Disabled );
			}
			const GpuSceneSyncStats stats = cap.scene->syncFromEcs( *cap.world, cap.cameraCut );
			if ( failOnUnresolved && stats.unresolvedEntities > 0u ) {
				return engine::fx::Result<GpuSceneSyncStats, GpuSceneError>::failure(
					GpuSceneError::UnresolvedScenePayload );
			}
			return engine::fx::Result<GpuSceneSyncStats, GpuSceneError>::success( stats );
		} );
}

[[nodiscard]] inline auto makeFreezeFrameBoundaryEffect( uint64_t frameIndex,
														 uint64_t explicitFrameRevision = 0ull ) {
	return engine::fx::defer<SceneFrameFrozenEvent, GpuSceneError, GpuSceneSyncCap>(
		[frameIndex, explicitFrameRevision]( const GpuSceneSyncCap& cap )
			-> engine::fx::Result<SceneFrameFrozenEvent, GpuSceneError> {
			if ( cap.scene == nullptr || !cap.scene->isEnabled() ) {
				return engine::fx::Result<SceneFrameFrozenEvent, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			return engine::fx::Result<SceneFrameFrozenEvent, GpuSceneError>::success(
				cap.scene->freezeFrameBoundary( frameIndex, explicitFrameRevision ) );
		} );
}

#if defined( __OBJC__ ) && defined( __APPLE__ )
struct GpuSceneMetalCap {
	GpuScene* scene = nullptr;
	id<MTLCommandBuffer> cmd = nil;
};

struct GpuScenePreparedFrameSummary {
	GpuDirtyUploadSummary upload{};
	GpuTlasUpdateAction tlasAction = GpuTlasUpdateAction::kNone;
};

[[nodiscard]] inline auto makeUploadDirtyDeltasEffect() {
	return engine::fx::defer<GpuDirtyUploadSummary, GpuSceneError, GpuSceneMetalCap>(
		[]( const GpuSceneMetalCap& cap ) -> engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError> {
			if ( cap.scene == nullptr ) {
				return engine::fx::Result<GpuDirtyUploadSummary, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			return cap.scene->encodeUploadDirtyDeltas( cap.cmd );
		} );
}

[[nodiscard]] inline auto makeUpdateTlasEffect() {
	return engine::fx::defer<GpuTlasUpdateAction, GpuSceneError, GpuSceneMetalCap>(
		[]( const GpuSceneMetalCap& cap ) -> engine::fx::Result<GpuTlasUpdateAction, GpuSceneError> {
			if ( cap.scene == nullptr ) {
				return engine::fx::Result<GpuTlasUpdateAction, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			return cap.scene->encodeUpdateTlas( cap.cmd );
		} );
}

[[nodiscard]] inline auto makePhase1VisibleCullEffect( const GpuCameraFrameData& cameraData,
													   id<MTLTexture> prevHiZTex = nil,
													   bool runGpuBoundsUpdate = false,
													   bool updateAllBounds = false ) {
	return engine::fx::defer<engine::fx::Unit, GpuSceneError, GpuSceneMetalCap>(
		[cameraData, prevHiZTex, runGpuBoundsUpdate, updateAllBounds]( const GpuSceneMetalCap& cap )
			-> engine::fx::Result<engine::fx::Unit, GpuSceneError> {
			if ( cap.scene == nullptr ) {
				return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			return cap.scene->encodePhase1VisibleCull( cap.cmd, cameraData, prevHiZTex, runGpuBoundsUpdate,
													   updateAllBounds );
		} );
}

[[nodiscard]] inline auto makePhase2DisocclusionCullEffect( id<MTLTexture> currHiZTex,
															const GpuCameraFrameData* cameraOverride = nullptr ) {
	return engine::fx::defer<engine::fx::Unit, GpuSceneError, GpuSceneMetalCap>(
		[currHiZTex, cameraOverride]( const GpuSceneMetalCap& cap )
			-> engine::fx::Result<engine::fx::Unit, GpuSceneError> {
			if ( cap.scene == nullptr ) {
				return engine::fx::Result<engine::fx::Unit, GpuSceneError>::failure(
					GpuSceneError::NotInitialized );
			}
			return cap.scene->encodePhase2DisocclusionCull( cap.cmd, currHiZTex, cameraOverride );
		} );
}

// Monadic composed GPU scene frame-preparation effect:
//   uploadDirtyDeltas -> updateUnifiedTlas -> encodePhase1VisibleCull
// Short-circuits immediately on any typed GpuSceneError while preserving pending dirty uploads!
[[nodiscard]] inline auto makePrepareFrozenGpuFrameEffect( const GpuCameraFrameData& cameraData,
														   id<MTLTexture> prevHiZTex = nil,
														   bool runGpuBoundsUpdate = false,
														   bool updateAllBounds = false ) {
	return makeUploadDirtyDeltasEffect().flatMap(
		[cameraData, prevHiZTex, runGpuBoundsUpdate, updateAllBounds]( const GpuDirtyUploadSummary& upload ) {
			return makeUpdateTlasEffect().flatMap(
				[upload, cameraData, prevHiZTex, runGpuBoundsUpdate,
				 updateAllBounds]( GpuTlasUpdateAction tlasAct ) {
					return makePhase1VisibleCullEffect( cameraData, prevHiZTex, runGpuBoundsUpdate,
														updateAllBounds )
						.map( [upload, tlasAct]( const engine::fx::Unit& ) {
							return GpuScenePreparedFrameSummary{ upload, tlasAct };
						} );
				} );
		} );
}
#endif

// ============================================================================
// 7. Event- & Effect-Driven SystemScheduler Controller for GpuScene
//
// Registers an EventDriven (0 Hz, startAsleep = true) domain on the engine's
// native `engine::tick::SystemScheduler` & `engine::events::EventBus`:
//   - Wakes ONLY on coarse `SceneDeltaWakeEvent` (zero CPU ticks when idle!)
//   - Drains wake batch via `inTick(drainEffect<SceneDeltaWakeEvent>(cursor))`
//   - Composes `makeSyncFromEcsEffect` + `makeFreezeFrameBoundaryEffect`
//   - Publishes coarse `SceneProxyDeltaBatchEvent`,
//     `ShadowCasterInvalidationBatchEvent` (when shadow bounds changed), and
//     `SceneFrameFrozenEvent` via `inTick(emit<...>(...))`
//   - Returns `TickOutcome::sleepUntilEvent()` immediately on completion!
// ============================================================================
class GpuSceneSchedulerController {
public:
	using Contract = engine::tick::DomainContract<
		engine::tick::Emits<SceneProxyDeltaBatchEvent, ShadowCasterInvalidationBatchEvent, SceneFrameFrozenEvent>,
		engine::tick::Consumes<SceneDeltaWakeEvent>>;

	void registerWith( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
					   engine::tick::DomainId domainId, GpuScene& scene, const engine::ecs::Registry& world,
					   uint16_t priority = 20u ) {
		domainId = scheduler.resolveApplicationDomain( "GpuSceneDeltaSync", domainId );
		scene_ = &scene;
		world_ = &world;
		domainId_ = domainId;

		bus.registerEvent<SceneDeltaWakeEvent>();
		bus.registerEvent<SceneProxyDeltaBatchEvent>();
		bus.registerEvent<ShadowCasterInvalidationBatchEvent>();
		bus.registerEvent<SceneFrameFrozenEvent>();
		bus.registerEvent<SceneGpuStageFailureEvent>();
		bus.registerEvent<LodPageDemandBatchEvent>();
		bus.wakeDomainOn<SceneDeltaWakeEvent>( domainId );
		wakeCursor_ = bus.subscribe<SceneDeltaWakeEvent>();

		engine::tick::DomainConfig cfg{};
		cfg.id = domainId;
		cfg.name = "GpuSceneDeltaSync";
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.priority = priority;
		cfg.reads = engine::tick::mask( engine::tick::Resource::EntityStructure );
		cfg.writes = engine::tick::mask( engine::tick::Resource::RenderState );
		cfg.startAsleep = true;
		cfg.parallelSafe = false;

		// Single-pointer capture (8 B << 128 B TickEffect SBO!) running genuine composed TickEffects!
		scheduler.registerEffectDomain(
			cfg, engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
					 [this]( const engine::tick::TickEnv& env )
						 -> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
						 return executeWakeTick( env );
					 } ) );
	}

	[[nodiscard]] engine::tick::DomainId domainId() const noexcept { return domainId_; }
	[[nodiscard]] uint64_t ticksExecuted() const noexcept { return ticksExecuted_; }
	[[nodiscard]] uint64_t lastFrameFrozen() const noexcept { return lastFrameFrozen_; }
	[[nodiscard]] uint64_t lastFrameRevision() const noexcept { return lastFrameRevision_; }

private:
	engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	executeWakeTick( const engine::tick::TickEnv& env ) {
		auto pipeline =
			engine::tick::inTick( engine::events::drainEffect<SceneDeltaWakeEvent>( wakeCursor_ ) )
				.flatMap( [this]( const auto& slice ) {
					return engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError,
											 engine::tick::TickEnv>(
						[this, slice]( const engine::tick::TickEnv& innerEnv )
							-> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
							if ( slice.empty() || scene_ == nullptr || world_ == nullptr ) {
								return engine::fx::Result<engine::tick::TickOutcome,
														  engine::tick::TickError>::success(
									engine::tick::TickOutcome::sleepUntilEvent() );
							}
							uint64_t latestFrame = 0ull;
							uint64_t latestRevision = 0ull;
							bool cameraCut = false;
							for ( size_t i = 0u; i < slice.size(); ++i ) {
								const auto& p = slice[i].payload;
								latestFrame = std::max( latestFrame, p.frameIndex );
								if ( p.frameRevision != 0ull ) {
									latestRevision = std::max( latestRevision, p.frameRevision );
								}
								if ( ( p.changeMask & kSceneWakeCameraCut ) != 0u ) {
									cameraCut = true;
								}
							}
							++ticksExecuted_;

							const GpuSceneSyncCap syncCap{ scene_, world_, cameraCut };
							auto syncAndFreeze = makeSyncFromEcsEffect( false ).flatMap(
								[latestFrame, latestRevision]( const GpuSceneSyncStats& st ) {
									return makeFreezeFrameBoundaryEffect( latestFrame, latestRevision ).map(
										[st]( const SceneFrameFrozenEvent& frozen ) {
											return std::pair<GpuSceneSyncStats, SceneFrameFrozenEvent>{ st, frozen };
										} );
								} );
							auto res = syncAndFreeze.run( syncCap );
							if ( !res ) {
								return engine::fx::Result<engine::tick::TickOutcome,
														  engine::tick::TickError>::failure(
									engine::tick::TickError::domainFault(
										domainId_, static_cast<uint32_t>( res.error() ) ) );
							}

							const GpuSceneSyncStats& st = res.value().first;
							const SceneFrameFrozenEvent& frozen = res.value().second;
							lastFrameFrozen_ = frozen.frameIndex;
							lastFrameRevision_ = frozen.frameRevision;

							uint32_t staticDirtyCnt = 0u;
							uint32_t dynDirtyCnt = 0u;
							for ( const auto& b : scene_->dirtyWorldBounds() ) {
								if ( b.isStatic != 0u || b.wasStatic != 0u || b.materialShadowChanged != 0u ) {
									++staticDirtyCnt;
								} else {
									++dynDirtyCnt;
								}
							}

							const SceneProxyDeltaBatchEvent deltaEv{
								latestFrame,
								frozen.frameRevision,
								st.dirtyInstances,
								st.settledRestingInstances,
								st.removedInstances,
								st.dirtyLights,
								st.removedLights,
								static_cast<uint32_t>( scene_->dirtyWorldBounds().size() ),
								st.unresolvedEntities,
								cameraCut ? 1u : 0u,
								static_cast<uint32_t>( scene_->evaluateTlasUpdatePolicy() ),
							};
							const ShadowCasterInvalidationBatchEvent shadowEv{
								latestFrame,
								frozen.frameRevision,
								static_cast<uint32_t>( scene_->dirtyWorldBounds().size() ),
								staticDirtyCnt,
								dynDirtyCnt,
								0u,
							};
							const bool hasShadowInvalidations = !scene_->dirtyWorldBounds().empty();

							auto emitEff =
								engine::tick::inTick( engine::events::emit<SceneProxyDeltaBatchEvent>( deltaEv ) )
									.flatMap( [hasShadowInvalidations, shadowEv]( const engine::fx::Unit& ) {
										return engine::tick::inTick(
											engine::events::emitIf<ShadowCasterInvalidationBatchEvent>(
												hasShadowInvalidations, shadowEv ) );
									} )
									.flatMap( [frozen]( const engine::fx::Unit& ) {
										return engine::tick::inTick(
											engine::events::emit<SceneFrameFrozenEvent>( frozen ) );
									} )
									.as( engine::tick::TickOutcome::sleepUntilEvent() );
							return emitEff.run( innerEnv );
						} );
				} );
		return pipeline.run( env );
	}

	GpuScene* scene_ = nullptr;
	const engine::ecs::Registry* world_ = nullptr;
	engine::tick::DomainId domainId_ = 0u;
	engine::events::EventCursor<SceneDeltaWakeEvent> wakeCursor_{};
	uint64_t ticksExecuted_ = 0ull;
	uint64_t lastFrameFrozen_ = 0ull;
	uint64_t lastFrameRevision_ = 0ull;
};

} // namespace engine::render::scene

#endif // ORRA_RENDER_SCENE_GPU_SCENE_HPP_INCLUDED
