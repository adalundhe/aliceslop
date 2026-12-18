#pragma once
#ifndef ORRA_VFX_GPU_VFX_H_INCLUDED
#define ORRA_VFX_GPU_VFX_H_INCLUDED

// ============================================================================
// GPU-Driven Indirect Particles, Catmull-Rom Ribbon Trails & Deferred OBB
// Projected Decals — Shared CPU / Metal ABI
//
// Features:
//  - Compact 64-byte GPU particles supporting 256,000+ active particles
//  - Divergence-free 3D Curl Noise turbulence + gravity/wind + drag +
//    reversed-Z depth-buffer surface collision
//  - Lock-free SIMD-group stream compaction (simd_prefix_exclusive_sum) ->
//    1 global atomic per 256 particles + indirect draw & dispatch args
//  - Ring-buffered Catmull-Rom tangent view-aligned Ribbon Trail generator
//  - Deferred OBB Projected Decals (scorch, blade gouge, wet streak, splatter)
//    with angle fade, RNM/UDN normal blending, roughness/wetness overrides,
//    and material-ID bitmask filtering
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VFX_FLOAT2 float2
#define ORRA_VFX_FLOAT3 float3
#define ORRA_VFX_FLOAT4 float4
#define ORRA_VFX_FLOAT4X4 float4x4
#define ORRA_VFX_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_VFX_FLOAT2 simd_float2
#define ORRA_VFX_FLOAT3 simd_float3
#define ORRA_VFX_FLOAT4 simd_float4
#define ORRA_VFX_FLOAT4X4 simd_float4x4
#define ORRA_VFX_CONST inline constexpr
#endif

namespace engine {
namespace vfx {

ORRA_VFX_CONST uint32_t kVfxDefaultMaxParticles = 262144u; // 256K particles (16 MiB)
ORRA_VFX_CONST uint32_t kVfxMaxEmitters = 64u;
ORRA_VFX_CONST uint32_t kVfxMaxRibbonPoints = 256u;
ORRA_VFX_CONST uint32_t kVfxMaxDecals = 256u;

enum VfxParticleFlags : uint32_t {
	kVfxParticleNone = 0u,
	kVfxParticleDepthCollide = 1u << 0u,
	kVfxParticleVelocityStretch = 1u << 1u,
};

enum DecalStyle : uint32_t {
	kDecalStyleScorch = 0u,
	kDecalStyleBladeGouge = 1u,
	kDecalStyleWetStreak = 2u,
	kDecalStyleSplatter = 3u,
};

enum DecalFlags : uint32_t {
	kDecalFlagAffectAlbedo = 1u << 0u,
	kDecalFlagAffectNormal = 1u << 1u,
	kDecalFlagAffectRoughWet = 1u << 2u,
};

// Compact 64-byte GPU particle state (4 x 128-bit coalesced vector loads).
struct GpuParticle {
	ORRA_VFX_FLOAT4 posAge;	   // xyz = world position (cm), w = ageSec
	ORRA_VFX_FLOAT4 velLife;   // xyz = velocity (cm/s), w = maxLifeSec
	ORRA_VFX_FLOAT4 colorSize; // rgb = linear HDR color, w = radiusCm
	ORRA_VFX_FLOAT4 auxFlags;  // x = drag, y = restitution, z = curlStrength, w = float(flags)
};
static_assert( sizeof( GpuParticle ) == 64, "GpuParticle ABI must be 64 bytes" );

// GPU emitter spawn batch descriptor (80 bytes).
struct GpuParticleEmitter {
	ORRA_VFX_FLOAT4 originRadiusCm;	  // xyz = world center (cm), w = spawn sphere radius (cm)
	ORRA_VFX_FLOAT4 baseVelSpread;	  // xyz = initial vel (cm/s), w = speed spread (cm/s)
	ORRA_VFX_FLOAT4 colorSize;		  // rgb = HDR color, w = radiusCm
	ORRA_VFX_FLOAT4 lifeDragCurlRest; // x = lifetimeSec, y = drag, z = curlStrength, w = restitution
	uint32_t spawnCount;
	uint32_t seed;
	uint32_t flags;
	uint32_t baseOffset;
};
static_assert( sizeof( GpuParticleEmitter ) == 80, "GpuParticleEmitter ABI must be 80 bytes" );

// Exact 16-byte layout matching MTLDrawPrimitivesIndirectArguments.
struct VfxDrawIndirectArgs {
	uint32_t vertexCount;
	uint32_t instanceCount;
	uint32_t vertexStart;
	uint32_t baseInstance;
};
static_assert( sizeof( VfxDrawIndirectArgs ) == 16, "VfxDrawIndirectArgs ABI must be 16 bytes" );

// First 12 bytes match MTLDispatchThreadgroupsIndirectArguments + activeCount trailer.
struct VfxDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeCount;
};
static_assert( sizeof( VfxDispatchIndirectArgs ) == 16, "VfxDispatchIndirectArgs ABI must be 16 bytes" );

// Particle Simulation Uniforms (224 bytes).
struct VfxSimUniforms {
	ORRA_VFX_FLOAT4X4 viewProj;
	ORRA_VFX_FLOAT4X4 invViewProj;

	ORRA_VFX_FLOAT4 gravityWindDt; // xyz = gravity + wind (cm/s^2), w = dtSec
	ORRA_VFX_FLOAT4 curlParams;	   // x = curlFreq (cm^-1), y = curlSpeed, z = timeSec, w = nearPlaneCm
	ORRA_VFX_FLOAT4 viewportDepth; // x = depthW, y = depthH, z = farPlaneCm, w = collisionThicknessCm
	ORRA_VFX_FLOAT4 cameraPosPad;  // xyz = camera world pos (cm), w = 0

	uint32_t maxParticles;
	uint32_t emitTotalCount;
	uint32_t emitterCount;
	uint32_t depthCollideEnable;

	uint32_t frameIndex;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( VfxSimUniforms ) == 224, "VfxSimUniforms ABI must be 224 bytes" );

// Atomic GPU Particle Telemetry Counters (16 bytes).
struct VfxSimStats {
	uint32_t aliveCount;
	uint32_t spawnedCount;
	uint32_t collidedCount;
	uint32_t overflowCount;
};
static_assert( sizeof( VfxSimStats ) == 16, "VfxSimStats ABI must be 16 bytes" );

// Ring-Buffered Motion Trail / Sword Arc Spine Point (48 bytes).
struct RibbonSpinePoint {
	ORRA_VFX_FLOAT4 posWidth;	// xyz = world position (cm), w = halfWidth (cm)
	ORRA_VFX_FLOAT4 colorAlpha; // rgb = linear HDR color, w = alpha
	ORRA_VFX_FLOAT4 velAge;		// xyz = velocity (cm/s), w = normalized age [0..1]
};
static_assert( sizeof( RibbonSpinePoint ) == 48, "RibbonSpinePoint ABI must be 48 bytes" );

// GPU-Expanded Camera-Facing Ribbon Quad Vertex (48 bytes).
struct RibbonVertex {
	ORRA_VFX_FLOAT4 posU;		// xyz = world vertex position (cm), w = velocity-stretched U
	ORRA_VFX_FLOAT4 colorAlpha; // rgba
	ORRA_VFX_FLOAT4 tangentV;	// xyz = Catmull-Rom unit tangent, w = V across ribbon [0 or 1]
};
static_assert( sizeof( RibbonVertex ) == 48, "RibbonVertex ABI must be 48 bytes" );

struct RibbonUniforms {
	ORRA_VFX_FLOAT4 cameraPosStretch; // xyz = camera world pos (cm), w = uvVelocityStretch
	uint32_t pointCount;
	uint32_t ringCapacity;
	uint32_t ringHead;
	uint32_t pad0;
};
static_assert( sizeof( RibbonUniforms ) == 32, "RibbonUniforms ABI must be 32 bytes" );

// Deferred OBB Projected Decal (192 bytes).
// worldToDecal maps world coordinates into unit OBB local space [-0.5, +0.5]^3.
// Local +Z is the decal projection axis (facing out of the receiving surface).
struct ProjectedDecal {
	ORRA_VFX_FLOAT4X4 worldToDecal;
	ORRA_VFX_FLOAT4X4 decalToWorld;

	ORRA_VFX_FLOAT4 albedoAlpha;	  // rgb = decal albedo, w = opacity
	ORRA_VFX_FLOAT4 surfaceOverrides; // x = roughTarget, y = roughBlend, z = wetBoost, w = normalStr
	ORRA_VFX_FLOAT4 fadeStyleParams;  // x = cosMin, y = cosMax, z = edgeSoftness, w = float(DecalStyle)

	uint32_t materialMask; // Bitmask of allowed receiver material IDs (bit k -> material k)
	uint32_t flags;		   // DecalFlags bitmask
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( ProjectedDecal ) == 192, "ProjectedDecal ABI must be 192 bytes" );

struct DecalUniforms {
	ORRA_VFX_FLOAT4X4 invViewProj;
	ORRA_VFX_FLOAT4X4 viewProj;
	ORRA_VFX_FLOAT4 viewportNearFar; // x = width, y = height, z = nearCm, w = farCm
	uint32_t width;
	uint32_t height;
	uint32_t decalCount;
	uint32_t pad0;
};
static_assert( sizeof( DecalUniforms ) == 160, "DecalUniforms ABI must be 160 bytes" );

} // namespace vfx
} // namespace engine

#undef ORRA_VFX_FLOAT2
#undef ORRA_VFX_FLOAT3
#undef ORRA_VFX_FLOAT4
#undef ORRA_VFX_FLOAT4X4
#undef ORRA_VFX_CONST

#endif // ORRA_VFX_GPU_VFX_H_INCLUDED
