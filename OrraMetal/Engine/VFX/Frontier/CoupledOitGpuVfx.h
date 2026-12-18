#pragma once
#ifndef ORRA_VFX_FRONTIER_COUPLED_OIT_GPU_VFX_H
#define ORRA_VFX_FRONTIER_COUPLED_OIT_GPU_VFX_H

// ============================================================================
// Frontier Coupled Fluid/Aero/RT GPU VFX Engine with WBOIT & 4-Layer DOM
// Shared CPU (C++20) <-> Metal GPU (MSL 3.1) ABI
//
// Highlights:
//   - Ultra-compact 32-byte FrontierVfxParticle (262,144 particles = 8.0 MiB)
//   - Zero-branch Metal [[function_constant]] stackable module specialization
//   - Two-way coupling to SparseFluidVdb 8x8x8 brick pools & AeroVortexField
//     Biot-Savart vortices / Mach-343 Friedlander radial shockwaves
//   - Metal Hardware RT (raytracing::intersector) ray-swept particle collision
//     with restitution, Coulomb friction, sticking, and GPU-atomic sub-emission
//   - Order-Independent Transparency (WBOIT: RGBA16F accum + R8Unorm revealage)
//     + 4-layer Deep Opacity Maps (RGBA16F Beer-Lambert transmittance layers)
//   - Lock-free SIMD-group stream compaction + MTLDrawIndexedPrimitivesIndirectArguments
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_FVFX_CONST constant
#define ORRA_FVFX_FLOAT2 metal::float2
#define ORRA_FVFX_FLOAT3 metal::float3
#define ORRA_FVFX_FLOAT4 metal::float4
#define ORRA_FVFX_FLOAT4X4 metal::float4x4
#define ORRA_FVFX_INT3 metal::int3
#define ORRA_FVFX_UINT3 metal::uint3
#define ORRA_FVFX_UINT4 metal::uint4
#else
#include "Engine/Core/PhysicalFieldBus.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_FVFX_CONST inline constexpr
#define ORRA_FVFX_FLOAT2 simd_float2
#define ORRA_FVFX_FLOAT3 simd_float3
#define ORRA_FVFX_FLOAT4 simd_float4
#define ORRA_FVFX_FLOAT4X4 simd_float4x4
#define ORRA_FVFX_INT3 simd_int3
#define ORRA_FVFX_UINT3 simd_uint3
#define ORRA_FVFX_UINT4 simd_uint4
#endif

namespace engine {
namespace vfx {
namespace frontier {

// Immutable physical / mathematical / topology constants (zero tunable caps).
ORRA_FVFX_CONST float kFrontierVfxPi = 3.14159265358979323846f;
ORRA_FVFX_CONST float kFrontierVfxTwoPi = 6.28318530717958647692f;
ORRA_FVFX_CONST float kFrontierVfxInvFourPi = 0.07957747154594767f;
ORRA_FVFX_CONST float kFrontierVfxStefanBoltzmann = 5.670374419e-8f;
ORRA_FVFX_CONST float kFrontierVfxZeroCelsiusK = 273.15f;
ORRA_FVFX_CONST float kFrontierVfxAirViscosityPaS = 1.81e-5f;
ORRA_FVFX_CONST float kFrontierVfxWaterSurfaceTensionNm = 0.0728f;
ORRA_FVFX_CONST uint32_t kFrontierVfxMortonAxisMax = 1023u;
ORRA_FVFX_CONST uint32_t kFrontierVfxMortonEmptyCell = 0xFFFFFFFFu;
ORRA_FVFX_CONST uint32_t kFrontierVfxDepositSourceVfxSpray = 2u;
ORRA_FVFX_CONST uint32_t kFrontierVfxDepositFlagHighWeber = 1u << 0u;
ORRA_FVFX_CONST uint32_t kFrontierVfxDepositFlagHotThermal = 1u << 1u;
ORRA_FVFX_CONST uint32_t kFrontierVfxDepositFlagVolatile = 1u << 2u;
ORRA_FVFX_CONST uint32_t kFrontierVfxLiquidSpeciesCustomBase = 1024u;
ORRA_FVFX_CONST uint32_t kFrontierVfxMaxCustomSpeciesOffset = 1919u;
ORRA_FVFX_CONST uint32_t kFrontierVfxVdbBrickDim = 8u;
ORRA_FVFX_CONST uint32_t kFrontierVfxVdbBrickShift = 3u;
ORRA_FVFX_CONST uint32_t kFrontierVfxVdbBrickMask = 7u;
ORRA_FVFX_CONST uint32_t kFrontierVfxVdbEmptyBrick = 0xFFFFFFFFu;
ORRA_FVFX_CONST uint32_t kFrontierVfxMaxModuleIdBits = 10u;
ORRA_FVFX_CONST uint32_t kFrontierVfxModuleIdMask = 0x3FFu;
ORRA_FVFX_CONST uint32_t kFrontierVfxFlagsShift = 10u;
ORRA_FVFX_CONST uint32_t kFrontierVfxFlagsMask = 0xFFu;
ORRA_FVFX_CONST uint32_t kFrontierVfxRotShift = 18u;
ORRA_FVFX_CONST uint32_t kFrontierVfxRotMask = 0x3FFFu;

// Stackable data-driven GPU simulation module stage bits.
// Specialized at pipeline compile time via Metal [[function_constant(0..15)]] so
// inactive stages produce zero divergent branches and zero dead instructions.
enum FrontierModuleStageFlags : uint32_t {
	kFrontierModNone = 0u,
	kFrontierModGravity = 1u << 0u,
	kFrontierModDrag = 1u << 1u,
	kFrontierModCurlTurbulence = 1u << 2u,
	kFrontierModVortexSwirl = 1u << 3u,
	kFrontierModColorLifeCurve = 1u << 4u,
	kFrontierModSizeVelocityStretch = 1u << 5u,
	kFrontierModSubEmitterOnImpact = 1u << 6u,
	kFrontierModFluidVdbCoupling = 1u << 7u,
	kFrontierModAeroFieldCoupling = 1u << 8u,
	kFrontierModRtCollision = 1u << 9u,
	kFrontierModDemGranular = 1u << 10u,
	kFrontierModPbfMicroFluid = 1u << 11u,
	kFrontierModThermoPhase = 1u << 12u,
	kFrontierModOrientFlutter = 1u << 13u,
	kFrontierModWeberBreakup = 1u << 14u,
	kFrontierModSurfaceDeposit = 1u << 15u,
	kFrontierModLegacyAll = 0x3FFu,
	kFrontierModAll = 0xFFFFu,
};

// 4-bit thermodynamic phase-change behavior flags stored in VfxParticleThermo8::speciesAndFlags[6..9].
enum FrontierThermoFlags : uint32_t {
	kFrontierThermoNone = 0u,
	kFrontierThermoDropletEvap = 1u << 0u,
	kFrontierThermoEmberRadiative = 1u << 1u,
	kFrontierThermoCoagulating = 1u << 2u,
	kFrontierThermoSurfaceIgnited = 1u << 3u,
};

// Per-module opt-in physics behavior flags stored in FrontierPhysicsModuleDescriptor::physicsFlags.
enum FrontierPhysicsModuleFlags : uint32_t {
	kFrontierPhysFlagNone = 0u,
	kFrontierPhysFlagAbsorbOnDeposit = 1u << 0u,
	kFrontierPhysFlagOrientedQuadRender = 1u << 1u,
};

// Floor/domain boundary flags stored in FrontierPhysicsUniforms::demFloorAndBoxFlags.
enum FrontierDemFloorBoxFlags : uint32_t {
	kFrontierDemFlagNone = 0u,
	kFrontierDemFlagFloorEnabled = 1u << 0u,
	kFrontierDemFlagBoxXYEnabled = 1u << 1u,
	kFrontierDemFlagUseOrientOmega = 1u << 2u,
	kFrontierDemFlagHasDepositContacts = 1u << 3u,
};

// Per-particle 8-bit dynamic state & rendering flags stored in metaPack[10..17].
enum FrontierParticleFlags : uint32_t {
	kFrontierFlagNone = 0u,
	kFrontierFlagCollideRt = 1u << 0u,
	kFrontierFlagVelocityStretch = 1u << 1u,
	kFrontierFlagStuck = 1u << 2u,
	kFrontierFlagSubEmitted = 1u << 3u,
	kFrontierFlagCastDom = 1u << 4u,
	kFrontierFlagReceiveDom = 1u << 5u,
	kFrontierFlagAdditive = 1u << 6u,
	kFrontierFlagCoupledFluidAero = 1u << 7u,
};

// Per-module rendering behavior flags.
enum FrontierRenderFlags : uint32_t {
	kFrontierRenderNone = 0u,
	kFrontierRenderCastDom = 1u << 0u,
	kFrontierRenderReceiveDom = 1u << 1u,
	kFrontierRenderAdditive = 1u << 2u,
	kFrontierRenderVelocityStretch = 1u << 3u,
};

// Ultra-compact 32-byte GPU particle state (2 x 128-bit coalesced vector loads).
// 262,144 particles occupy EXACTLY 8.0 MiB (8,388,608 bytes).
struct alignas( 16 ) FrontierVfxParticle {
	float posX;			   // 0..3   world position X (m)
	float posY;			   // 4..7   world position Y (m)
	float posZ;			   // 8..11  world position Z (m)
	uint32_t velXyHalf;	   // 12..15 packed half2(vx, vy) (m/s)
	uint32_t velZSizeHalf; // 16..19 packed half2(vz, radiusM)
	uint32_t ageLifePack;  // 20..23 low16 = ageNorm UNORM16 [0..1], high16 = maxLife half (s)
	uint32_t colorRgba8;   // 24..27 packed R8G8B8A8 UNORM (scaled by module hdrGain)
	uint32_t metaPack;	   // 28..31 [0..9]=moduleId, [10..17]=flags, [18..31]=rot UNORM14 [0..2pi)
};
static_assert( sizeof( FrontierVfxParticle ) == 32, "FrontierVfxParticle must be exactly 32 bytes" );

// Opt-in 8-byte thermodynamic phase-change sideband (0 B allocated when disabled).
// speciesAndFlags stores a finite normal binary16 encoding full FieldBus speciesId (0..1023 direct or
// 1024..2943 custom) and [6..9]=FrontierThermoFlags.
struct alignas( 8 ) VfxParticleThermo8 {
#ifdef __METAL_VERSION__
	half temperatureK;
	half liquidFraction;
	half radiusM;
	half speciesAndFlags;
#else
	uint16_t temperatureK;
	uint16_t liquidFraction;
	uint16_t radiusM;
	uint16_t speciesAndFlags;
#endif
};
static_assert( sizeof( VfxParticleThermo8 ) == 8, "VfxParticleThermo8 must be exactly 8 bytes" );

// Opt-in 16-byte oriented flutter/spin sideband (0 B allocated when disabled).
// Bytes 0..7: SNORM16 unit quaternion (x,y,z,w); bytes 8..15: FP16 angular velocity (rad/s) + flutter
// asymmetry.
struct alignas( 16 ) VfxParticleOrient16 {
#ifdef __METAL_VERSION__
	metal::short4 quatSnorm16;
	metal::half4 omegaAndFlutter;
#else
	int16_t qx;
	int16_t qy;
	int16_t qz;
	int16_t qw;
	uint16_t omegaXHalf;
	uint16_t omegaYHalf;
	uint16_t omegaZHalf;
	uint16_t flutterAsymHalf;
#endif
};
static_assert( sizeof( VfxParticleOrient16 ) == 16, "VfxParticleOrient16 must be exactly 16 bytes" );

#ifdef __METAL_VERSION__
// Binary-identical to engine::core::fields::SurfaceDepositEventGpu (32 bytes).
struct FrontierSurfaceDepositEventGpu {
	float worldX;
	float worldY;
	float worldZ;
	float volumeMl;
	uint32_t speciesAndFlags;
	float impactSpeedMps;
	float tempC;
	float soluteConcentration01;
};
static_assert( sizeof( FrontierSurfaceDepositEventGpu ) == 32,
			   "FrontierSurfaceDepositEventGpu must match SurfaceDepositEventGpu (32 bytes)" );
using SurfaceDepositEventGpu = FrontierSurfaceDepositEventGpu;
#else
using SurfaceDepositEventGpu = engine::core::fields::SurfaceDepositEventGpu;
static_assert( sizeof( SurfaceDepositEventGpu ) == 32, "SurfaceDepositEventGpu must be 32 bytes" );
#endif

// Companion 16-byte contact kinematics record emitted alongside SurfaceDepositEventGpu (0 B when disabled).
struct alignas( 16 ) FrontierSurfaceDepositContactGpu {
	uint32_t normalXyHalf;
	uint32_t normalZVelXHalf;
	uint32_t velYzHalf;
	uint32_t particleSlot;
};
static_assert( sizeof( FrontierSurfaceDepositContactGpu ) == 16,
			   "FrontierSurfaceDepositContactGpu must be 16 bytes" );

// Atomic GPU ring header for opt-in SurfaceDepositEventGpu emission (16 bytes; offset 0 = uint32 count).
struct FrontierDepositRingHeader {
	uint32_t count;
	uint32_t overflow;
	uint32_t capacity;
	uint32_t pad0;
};
static_assert( sizeof( FrontierDepositRingHeader ) == 16, "FrontierDepositRingHeader must be 16 bytes" );

// Extended GPU telemetry counters for the 6 frontier particle physics upgrades (32 bytes).
struct FrontierPhysicsStats {
	uint32_t demContactPairs;
	uint32_t demCapillaryBridges;
	uint32_t pbfActiveParticles;
	uint32_t evaporatedCount;
	uint32_t ignitedCount;
	uint32_t weberBreakupCount;
	uint32_t weberCoalescedCount;
	uint32_t surfaceDepositsCount;
};
static_assert( sizeof( FrontierPhysicsStats ) == 32, "FrontierPhysicsStats must be 32 bytes" );

// Per-module opt-in granular/PBF/thermo/flutter/Weber material parameters (128 bytes, 0 B when disabled).
struct alignas( 16 ) FrontierPhysicsModuleDescriptor {
	// x = grainDensityKgM3, y = youngsModulusPa, z = poissonRatio, w = rollingFriction
	ORRA_FVFX_FLOAT4 demElasticity;
	// x = wetness01, y = surfaceTensionNm, z = contactAngleCos, w = capillaryCohesionScale
	ORRA_FVFX_FLOAT4 demCapillary;
	// x = restDensityKgM3, y = smoothingRadiusM, z = xsphViscosity, w = cohesionStrength
	ORRA_FVFX_FLOAT4 pbfParams;
	// x = evapRateK (m^2/s), y = volatilityScale, z = coagRatePerS, w = freezingTempK
	ORRA_FVFX_FLOAT4 thermoEvap;
	// x = emissivity, y = specificHeatJkgK, z = ignitionTempK, w = initTempK
	ORRA_FVFX_FLOAT4 thermoEmber;
	// x = normalDragCoeff, y = tangentialDragCoeff, z = liftCoeff, w = magnusCoeff
	ORRA_FVFX_FLOAT4 orientAero;
	// x = pitchTorqueCoeff, y = angularDamping, z = defaultFlutterAsym, w = solidDensityKgM3
	ORRA_FVFX_FLOAT4 orientTorque;

	uint32_t defaultLiquidSpeciesId;
	uint32_t defaultThermoFlags;
	uint32_t weberBreakupChildren;
	uint32_t physicsFlags;
};
static_assert( sizeof( FrontierPhysicsModuleDescriptor ) == 128,
			   "FrontierPhysicsModuleDescriptor ABI must be 128 bytes" );

// GPU uniforms for spatial hash, DEM, PBF, thermo, orient, Weber, and surface deposits (128 bytes).
struct alignas( 16 ) FrontierPhysicsUniforms {
	// xyz = spatialHashOriginM, w = invCellSizeM
	ORRA_FVFX_FLOAT4 spatialOriginAndInvCell;
	// x = floorZ, y = floorFriction, z = floorRestitution, w = subDtS
	ORRA_FVFX_FLOAT4 demFloorAndSubDt;
	// x = smoothingRadiusM, y = restDensityKgM3, z = cfmRelaxation, w = tensileK
	ORRA_FVFX_FLOAT4 pbfGlobalParams;
	// x = xsphViscosity, y = boxMinX, z = boxMinY, w = boxMaxX
	ORRA_FVFX_FLOAT4 pbfXsphAndBoxMin;
	// x = ambientTempK, y = ambientRelHumidity01, z = ignitionTempK, w = minEvapRadiusM
	ORRA_FVFX_FLOAT4 thermoAmbientParams;
	// x = weberCritical, y = weberCoalesceCritical, z = minBreakupRadiusM, w = boxMaxY
	ORRA_FVFX_FLOAT4 weberParams;

	uint32_t spatialHashTableSize;
	uint32_t spatialHashTableMask;
	uint32_t spatialHashTableBits;
	uint32_t spatialHashNumBlocks;

	uint32_t depositRingCapacity;
	uint32_t hasThermoSideband;
	uint32_t hasOrientSideband;
	uint32_t demFloorAndBoxFlags;
};
static_assert( sizeof( FrontierPhysicsUniforms ) == 128, "FrontierPhysicsUniforms ABI must be 128 bytes" );

// Compact stackable module profile descriptor (160 bytes, 16-byte aligned).
struct alignas( 16 ) FrontierModuleDescriptor {
	uint32_t stageMask;			// Bitmask of FrontierModuleStageFlags active for this profile
	uint32_t subEmitModuleId;	// Target module profile for impact-spawned secondary sparks
	uint32_t subEmitBurstCount; // Secondary spark count per RT wall impact
	uint32_t renderFlags;		// FrontierRenderFlags bitmask

	// xyz = gravity (m/s^2), w = linear drag (1/s)
	ORRA_FVFX_FLOAT4 gravityAndDrag;
	// x = curlAmp (m/s^2), y = curlFreq (1/m), z = vortexStrength (rad/s), w = coreRadius (m)
	ORRA_FVFX_FLOAT4 curlAndVortex;
	// xyz = local vortex center (m), w = fluid/aero coupling gain (1/s)
	ORRA_FVFX_FLOAT4 vortexCenterAndGain;
	// x = restitution [0..1], y = Coulomb friction [0..2], z = stickSpeed (m/s), w = subEmitSpeedScale
	ORRA_FVFX_FLOAT4 collisionPhysics;
	ORRA_FVFX_FLOAT4 colorStartRgba; // ColorLifeCurve stop u = 0.0 (linear RGB + alpha)
	ORRA_FVFX_FLOAT4 colorMidRgba;	 // ColorLifeCurve stop u = 0.5
	ORRA_FVFX_FLOAT4 colorEndRgba;	 // ColorLifeCurve stop u = 1.0
	// x = sizeStartScale, y = sizeEndScale, z = velStretchFactor, w = hdrRadianceGain
	ORRA_FVFX_FLOAT4 sizeAndHdrParams;
	// x = childLifeS, y = childRadiusM, z = childSpreadSpeedMps, w = fluidFeedbackMassKg
	ORRA_FVFX_FLOAT4 subEmitParams;
};
static_assert( sizeof( FrontierModuleDescriptor ) == 160, "FrontierModuleDescriptor ABI must be 160 bytes" );

// GPU particle emitter spawn descriptor (96 bytes).
struct alignas( 16 ) FrontierVfxEmitter {
	ORRA_FVFX_FLOAT4 originRadiusM;	 // xyz = world spawn center (m), w = spawn sphere radius (m)
	ORRA_FVFX_FLOAT4 baseVelSpread;	 // xyz = initial velocity (m/s), w = random velocity spread (m/s)
	ORRA_FVFX_FLOAT4 colorRgba;		 // linear RGB [0..1] + alpha [0..1]
	ORRA_FVFX_FLOAT4 lifeSizeRotPad; // x = maxLifeS, y = radiusM, z = initialRotRad, w = lifeJitterFrac

	uint32_t spawnCount;
	uint32_t baseOffset;
	uint32_t moduleId;
	uint32_t flags;

	uint32_t seed;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( FrontierVfxEmitter ) == 96, "FrontierVfxEmitter ABI must be 96 bytes" );

// Exact 20-byte layout matching MTLDrawIndexedPrimitivesIndirectArguments.
struct FrontierDrawIndexedIndirectArgs {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert(
	sizeof( FrontierDrawIndexedIndirectArgs ) == 20,
	"FrontierDrawIndexedIndirectArgs must match MTLDrawIndexedPrimitivesIndirectArguments (20 bytes)" );

// First 12 bytes match MTLDispatchThreadgroupsIndirectArguments + activeCount trailer.
struct FrontierDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeCount;
};
static_assert( sizeof( FrontierDispatchIndirectArgs ) == 16, "FrontierDispatchIndirectArgs must be 16 bytes" );

// Combined indirect dispatch + emit staging block prepared 100% on GPU (48 bytes).
struct FrontierStepDispatchBlock {
	FrontierDispatchIndirectArgs reclaimDispatch; // offset 0
	FrontierDispatchIndirectArgs stepDispatch;	  // offset 16
	uint32_t prevAlive;							  // offset 32
	uint32_t availFreeAfterReclaim;				  // offset 36
	uint32_t willSpawn;							  // offset 40
	uint32_t pad0;								  // offset 44
};
static_assert( sizeof( FrontierStepDispatchBlock ) == 48, "FrontierStepDispatchBlock must be 48 bytes" );

// GPU free-list header (16 bytes).
struct FrontierFreeListHeader {
	int32_t freeCount;
	uint32_t deadCount;
	uint32_t reclaimBase;
	uint32_t reclaimCount;
};
static_assert( sizeof( FrontierFreeListHeader ) == 16, "FrontierFreeListHeader must be 16 bytes" );

// Atomic GPU simulation telemetry counters (32 bytes).
struct FrontierSimStats {
	uint32_t aliveCount;
	uint32_t spawnedCount;
	uint32_t collidedCount;
	uint32_t stuckCount;
	uint32_t subEmittedCount;
	uint32_t overflowCount;
	uint32_t fluidCoupledCount;
	uint32_t aeroCoupledCount;
};
static_assert( sizeof( FrontierSimStats ) == 32, "FrontierSimStats must be 32 bytes" );

// Binary-compatible with engine::physics::frontier::AeroVortexParticle (48 bytes).
struct FrontierAeroVortex {
	ORRA_FVFX_FLOAT4 posAndCoreRadiusM; // xyz = world position (m), w = core radius sigma (m)
	ORRA_FVFX_FLOAT4 strengthAndAgeS;	// xyz = circulation alpha = omega*V (m^3/s), w = age (s)
	ORRA_FVFX_FLOAT4 velAndLifetimeS;	// xyz = advected velocity (m/s), w = lifetime (s); <= 0 inactive
};
static_assert( sizeof( FrontierAeroVortex ) == 48,
			   "FrontierAeroVortex must match AeroVortexParticle (48 bytes)" );

// Binary-compatible with engine::physics::frontier::AeroShockwave (48 bytes).
struct FrontierAeroShockwave {
	ORRA_FVFX_FLOAT4 originAndBirthTimeS;	// xyz = epicenter (m), w = birth time (s)
	ORRA_FVFX_FLOAT4 peakPressureAndTiming; // x = p0 (Pa), y = t_+ (s), z = Friedlander b, w = speed c (m/s)
	ORRA_FVFX_FLOAT4 radiiAndActive;		// x = r_ref (m), y = maxRange (m), z = active (>0), w = exag
};
static_assert( sizeof( FrontierAeroShockwave ) == 48,
			   "FrontierAeroShockwave must match AeroShockwave (48 bytes)" );

// Per-triangle RT collision surface attributes (32 bytes).
struct alignas( 16 ) FrontierRtTriangleSurface {
	ORRA_FVFX_FLOAT4 normalAndFrictionScale; // xyz = geometric outward unit normal, w = friction multiplier
	ORRA_FVFX_FLOAT4 restitutionAndPad;		 // x = restitution multiplier, y = subEmitBoost, z = pad, w = pad
};
static_assert( sizeof( FrontierRtTriangleSurface ) == 32, "FrontierRtTriangleSurface must be 32 bytes" );

// Two-way Fluid VDB reaction momentum feedback per active brick slot (16 bytes).
struct FrontierFluidFeedbackBrick {
	int32_t momXFixed;
	int32_t momYFixed;
	int32_t momZFixed;
	int32_t sampleCount;
};
static_assert( sizeof( FrontierFluidFeedbackBrick ) == 16, "FrontierFluidFeedbackBrick must be 16 bytes" );

// GPU simulation uniforms (128 bytes, 16-byte aligned).
struct alignas( 16 ) FrontierSimUniforms {
	// x = dtS, y = simTimeS, z = rtContactOffsetM, w = rtMinSubEmitSpeedMps
	ORRA_FVFX_FLOAT4 timeAndRtParams;
	// xyz = SparseFluidVdb world origin (m), w = voxelDxM
	ORRA_FVFX_FLOAT4 fluidOriginAndDxM;
	// x = airDensityKgM3, y = speedOfSoundMps, z = feedbackFixedScale, w = invVoxelDxM
	ORRA_FVFX_FLOAT4 aeroEnvParams;
	// xyz = ambient wind (m/s), w = curlTimeOffset
	ORRA_FVFX_FLOAT4 ambientWindAndCurlT;

	uint32_t maxParticles;
	uint32_t emitTotalCount;
	uint32_t emitterCount;
	uint32_t moduleCount;

	uint32_t fluidBrickDimX;
	uint32_t fluidBrickDimY;
	uint32_t fluidBrickDimZ;
	uint32_t fluidMaxFeedbackBricks;

	uint32_t aeroVortexCount;
	uint32_t aeroShockwaveCount;
	uint32_t rtTriangleCount;
	uint32_t rtMaxSubBounces;

	uint32_t frameIndex;
	uint32_t activeStageMask;
	uint32_t hasFluidFeedback;
	uint32_t pad0;
};
static_assert( sizeof( FrontierSimUniforms ) == 128, "FrontierSimUniforms must be 128 bytes" );

// DOM + WBOIT Rendering Uniforms (288 bytes, 16-byte aligned).
struct alignas( 16 ) FrontierRenderUniforms {
	ORRA_FVFX_FLOAT4X4 viewProj;	  // 0..63
	ORRA_FVFX_FLOAT4X4 lightViewProj; // 64..127

	ORRA_FVFX_FLOAT4 camRightAndFov;	   // xyz = camera right, w = tanHalfFov
	ORRA_FVFX_FLOAT4 camUpAndAspect;	   // xyz = camera up, w = aspect
	ORRA_FVFX_FLOAT4 camForwardAndNear;	   // xyz = camera forward, w = nearPlaneM
	ORRA_FVFX_FLOAT4 camPosAndFar;		   // xyz = camera world pos (m), w = farPlaneM
	ORRA_FVFX_FLOAT4 lightRightAndNear;	   // xyz = light billboard right, w = lightNearM
	ORRA_FVFX_FLOAT4 lightUpAndFar;		   // xyz = light billboard up, w = lightFarM
	ORRA_FVFX_FLOAT4 sunColorAndIntensity; // rgb = sun radiance color, w = intensity
	ORRA_FVFX_FLOAT4 domLayerDepthsM;	   // x = d0, y = d1, z = d2, w = d3 (monotonically increasing)
	// x = domExtinctionScale, y = domAmbientFloor, z = wboitDepthScaleM, w = wboitMaxWeight
	ORRA_FVFX_FLOAT4 domWboitParams;

	uint32_t wboitWidth;
	uint32_t wboitHeight;
	uint32_t domResolution;
	uint32_t moduleCount;
};
static_assert( sizeof( FrontierRenderUniforms ) == 288, "FrontierRenderUniforms must be 288 bytes" );

namespace detail {

#ifdef __METAL_VERSION__

inline uint32_t packHalf2Bits( float a, float b ) {
	return as_type<uint32_t>( metal::half2( half( metal::clamp( a, -65000.0f, 65000.0f ) ),
											half( metal::clamp( b, -65000.0f, 65000.0f ) ) ) );
}

inline metal::float2 unpackHalf2Bits( uint32_t bits ) {
	return metal::float2( as_type<metal::half2>( bits ) );
}

inline uint32_t packAgeLife( float ageNorm, float maxLifeS ) {
	const uint32_t ageU16 = uint32_t( metal::clamp( ageNorm, 0.0f, 1.0f ) * 65535.0f + 0.5f );
	const uint32_t lifeH16 = uint32_t( as_type<uint16_t>( half( metal::clamp( maxLifeS, 1e-4f, 65000.0f ) ) ) );
	return ( ageU16 & 0xFFFFu ) | ( lifeH16 << 16u );
}

inline float unpackAgeNorm( uint32_t ageLifePack ) {
	return float( ageLifePack & 0xFFFFu ) * ( 1.0f / 65535.0f );
}

inline float unpackMaxLifeS( uint32_t ageLifePack ) {
	return float( as_type<half>( uint16_t( ageLifePack >> 16u ) ) );
}

inline uint32_t packColorRgba8( metal::float4 rgba ) {
	return metal::pack_float_to_unorm4x8( metal::saturate( rgba ) );
}

inline metal::float4 unpackColorRgba8( uint32_t packed ) {
	return metal::unpack_unorm4x8_to_float( packed );
}

#else

inline uint16_t floatToHalfBits( float x ) noexcept {
	const float clamped = std::clamp( x, -65000.0f, 65000.0f );
	uint32_t bits = 0u;
	std::memcpy( &bits, &clamped, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	int32_t exp = int32_t( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 )
			return uint16_t( sign );
		const uint32_t full = mant | 0x00800000u;
		const uint32_t shift = uint32_t( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t roundBias = ( halfBit - 1u ) + ( ( full >> shift ) & 1u );
		return uint16_t( sign | ( ( full + roundBias ) >> shift ) );
	}
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t(
		sign | ( ( uint32_t( exp ) << 10u ) + ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
}

inline float halfBitsToFloat( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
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
			bits = sign | ( uint32_t( e + 127 ) << 23u ) | ( m << 13u );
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

inline uint32_t packHalf2Bits( float a, float b ) noexcept {
	return uint32_t( floatToHalfBits( a ) ) | ( uint32_t( floatToHalfBits( b ) ) << 16u );
}

inline simd_float2 unpackHalf2Bits( uint32_t bits ) noexcept {
	return simd_make_float2( halfBitsToFloat( uint16_t( bits & 0xFFFFu ) ),
							 halfBitsToFloat( uint16_t( bits >> 16u ) ) );
}

inline uint32_t packAgeLife( float ageNorm, float maxLifeS ) noexcept {
	const uint32_t ageU16 = uint32_t( std::clamp( ageNorm, 0.0f, 1.0f ) * 65535.0f + 0.5f );
	const uint32_t lifeH16 = uint32_t( floatToHalfBits( std::clamp( maxLifeS, 1e-4f, 65000.0f ) ) );
	return ( ageU16 & 0xFFFFu ) | ( lifeH16 << 16u );
}

inline float unpackAgeNorm( uint32_t ageLifePack ) noexcept {
	return float( ageLifePack & 0xFFFFu ) * ( 1.0f / 65535.0f );
}

inline float unpackMaxLifeS( uint32_t ageLifePack ) noexcept {
	return halfBitsToFloat( uint16_t( ageLifePack >> 16u ) );
}

inline uint32_t packColorRgba8( simd_float4 rgba ) noexcept {
	const uint32_t r = uint32_t( std::clamp( rgba.x, 0.0f, 1.0f ) * 255.0f + 0.5f );
	const uint32_t g = uint32_t( std::clamp( rgba.y, 0.0f, 1.0f ) * 255.0f + 0.5f );
	const uint32_t b = uint32_t( std::clamp( rgba.z, 0.0f, 1.0f ) * 255.0f + 0.5f );
	const uint32_t a = uint32_t( std::clamp( rgba.w, 0.0f, 1.0f ) * 255.0f + 0.5f );
	return r | ( g << 8u ) | ( b << 16u ) | ( a << 24u );
}

inline simd_float4 unpackColorRgba8( uint32_t packed ) noexcept {
	const float inv = 1.0f / 255.0f;
	return simd_make_float4( float( packed & 0xFFu ) * inv, float( ( packed >> 8u ) & 0xFFu ) * inv,
							 float( ( packed >> 16u ) & 0xFFu ) * inv,
							 float( ( packed >> 24u ) & 0xFFu ) * inv );
}

#endif

inline uint32_t packMeta( uint32_t moduleId, uint32_t flags, float rotRad ) {
	float wrapped = rotRad - kFrontierVfxTwoPi *
#ifdef __METAL_VERSION__
								 metal::floor( rotRad / kFrontierVfxTwoPi );
#else
								 std::floor( rotRad / kFrontierVfxTwoPi );
#endif
	if ( wrapped < 0.0f ) {
		wrapped += kFrontierVfxTwoPi;
	}
	const uint32_t rotU14 =
		uint32_t( ( wrapped / kFrontierVfxTwoPi ) * float( kFrontierVfxRotMask ) + 0.5f ) & kFrontierVfxRotMask;
	return ( moduleId & kFrontierVfxModuleIdMask ) |
		   ( ( flags & kFrontierVfxFlagsMask ) << kFrontierVfxFlagsShift ) | ( rotU14 << kFrontierVfxRotShift );
}

inline uint32_t unpackModuleId( uint32_t metaPack ) {
	return metaPack & kFrontierVfxModuleIdMask;
}

inline uint32_t unpackParticleFlags( uint32_t metaPack ) {
	return ( metaPack >> kFrontierVfxFlagsShift ) & kFrontierVfxFlagsMask;
}

inline float unpackRotRad( uint32_t metaPack ) {
	const uint32_t rotU14 = ( metaPack >> kFrontierVfxRotShift ) & kFrontierVfxRotMask;
	return ( float( rotU14 ) / float( kFrontierVfxRotMask ) ) * kFrontierVfxTwoPi;
}

inline FrontierVfxParticle packParticle( ORRA_FVFX_FLOAT3 posM, ORRA_FVFX_FLOAT3 velMps, float radiusM,
										 float ageNorm, float maxLifeS, ORRA_FVFX_FLOAT4 colorRgba,
										 uint32_t moduleId, uint32_t flags, float rotRad ) {
	FrontierVfxParticle p{};
	p.posX = posM.x;
	p.posY = posM.y;
	p.posZ = posM.z;
	p.velXyHalf = packHalf2Bits( velMps.x, velMps.y );
	p.velZSizeHalf = packHalf2Bits( velMps.z, radiusM );
	p.ageLifePack = packAgeLife( ageNorm, maxLifeS );
	p.colorRgba8 = packColorRgba8( colorRgba );
	p.metaPack = packMeta( moduleId, flags, rotRad );
	return p;
}

inline ORRA_FVFX_FLOAT3 unpackParticlePos( FrontierVfxParticle p ) {
	return ORRA_FVFX_FLOAT3{ p.posX, p.posY, p.posZ };
}

inline ORRA_FVFX_FLOAT3 unpackParticleVel( FrontierVfxParticle p ) {
	const ORRA_FVFX_FLOAT2 vxy = unpackHalf2Bits( p.velXyHalf );
	const ORRA_FVFX_FLOAT2 vzs = unpackHalf2Bits( p.velZSizeHalf );
	return ORRA_FVFX_FLOAT3{ vxy.x, vxy.y, vzs.x };
}

inline float unpackParticleSize( FrontierVfxParticle p ) {
	return unpackHalf2Bits( p.velZSizeHalf ).y;
}

// 30-bit Morton Z-order spatial hashing (10 bits per axis, exact bijection on [0..1023]^3).
inline uint32_t mortonExpand10Bits( uint32_t v ) {
	v &= 0x3FFu;
	v = ( v | ( v << 16u ) ) & 0x030000FFu;
	v = ( v | ( v << 8u ) ) & 0x0300F00Fu;
	v = ( v | ( v << 4u ) ) & 0x030C30C3u;
	v = ( v | ( v << 2u ) ) & 0x09249249u;
	return v;
}

inline uint32_t mortonCompact10Bits( uint32_t v ) {
	v &= 0x09249249u;
	v = ( v | ( v >> 2u ) ) & 0x030C30C3u;
	v = ( v | ( v >> 4u ) ) & 0x0300F00Fu;
	v = ( v | ( v >> 8u ) ) & 0x030000FFu;
	v = ( v | ( v >> 16u ) ) & 0x000003FFu;
	return v;
}

inline uint32_t mortonEncode3D10( uint32_t x, uint32_t y, uint32_t z ) {
	return mortonExpand10Bits( x ) | ( mortonExpand10Bits( y ) << 1u ) | ( mortonExpand10Bits( z ) << 2u );
}

inline ORRA_FVFX_UINT3 mortonDecode3D10( uint32_t code ) {
	return ORRA_FVFX_UINT3{ mortonCompact10Bits( code ), mortonCompact10Bits( code >> 1u ),
							mortonCompact10Bits( code >> 2u ) };
}

inline uint32_t mortonBucketHash( uint32_t morton30, uint32_t tableMask, uint32_t tableBits ) {
	return ( morton30 ^ ( morton30 >> tableBits ) ) & tableMask;
}

inline ORRA_FVFX_INT3 mortonPosToCell( ORRA_FVFX_FLOAT3 posM, ORRA_FVFX_FLOAT3 originM, float invCellSizeM ) {
#ifdef __METAL_VERSION__
	const metal::float3 raw = ( posM - originM ) * invCellSizeM;
	const metal::float3 safe =
		metal::select( metal::float3( 0.0f ), metal::floor( raw ), metal::isfinite( raw ) );
	const metal::float3 clamped =
		metal::clamp( safe, metal::float3( 0.0f ), metal::float3( float( kFrontierVfxMortonAxisMax ) ) );
	return metal::int3( clamped );
#else
	auto clampAxis = []( float v ) -> int32_t {
		if ( !std::isfinite( v ) ) {
			return 0;
		}
		return static_cast<int32_t>(
			std::clamp( std::floor( v ), 0.0f, static_cast<float>( kFrontierVfxMortonAxisMax ) ) );
	};
	return simd_make_int3( clampAxis( ( posM.x - originM.x ) * invCellSizeM ),
						   clampAxis( ( posM.y - originM.y ) * invCellSizeM ),
						   clampAxis( ( posM.z - originM.z ) * invCellSizeM ) );
#endif
}

inline uint32_t packDepositMeta( uint32_t speciesId, uint32_t sourceKind, uint32_t flags ) {
	return ( speciesId & 0xFFFFu ) | ( ( sourceKind & 0xFFu ) << 16u ) | ( ( flags & 0xFFu ) << 24u );
}

inline FrontierSurfaceDepositContactGpu packDepositContact( ORRA_FVFX_FLOAT3 normal, ORRA_FVFX_FLOAT3 velMps,
															uint32_t particleSlot ) {
	FrontierSurfaceDepositContactGpu c{};
	c.normalXyHalf = packHalf2Bits( normal.x, normal.y );
	c.normalZVelXHalf = packHalf2Bits( normal.z, velMps.x );
	c.velYzHalf = packHalf2Bits( velMps.y, velMps.z );
	c.particleSlot = particleSlot;
	return c;
}

inline ORRA_FVFX_FLOAT3 unpackDepositContactNormal( FrontierSurfaceDepositContactGpu c ) {
	const ORRA_FVFX_FLOAT2 nxy = unpackHalf2Bits( c.normalXyHalf );
	const ORRA_FVFX_FLOAT2 nzv = unpackHalf2Bits( c.normalZVelXHalf );
	return ORRA_FVFX_FLOAT3{ nxy.x, nxy.y, nzv.x };
}

inline ORRA_FVFX_FLOAT3 unpackDepositContactVel( FrontierSurfaceDepositContactGpu c ) {
	const ORRA_FVFX_FLOAT2 nzv = unpackHalf2Bits( c.normalZVelXHalf );
	const ORRA_FVFX_FLOAT2 vyz = unpackHalf2Bits( c.velYzHalf );
	return ORRA_FVFX_FLOAT3{ nzv.y, vyz.x, vyz.y };
}

// VfxParticleThermo8 bit-exact CPU/GPU pack & unpack helpers.
// Encodes full PhysicalFieldBus LiquidSpeciesId without 6-bit truncation while keeping binary16 strictly
// normal (exponent bits [10..14] always in [1..30], never subnormal/zero/Inf/NaN):
//   - Bit 15 = 0: direct speciesId [0..1023] -> lo=[0..5], hi=[0..15] packed as expField=(15+hi) in [15..30]
//                 (for speciesId in [0..63], expField == 15 == 0x3C00).
//   - Bit 15 = 1: custom FieldBus speciesId [1024..2943] (kLiquidSpeciesCustomBase + offset)
//                 -> lo=[0..5], hi=[0..29] packed as expField=(1+hi) in [1..30].
//   - Mantissa bits [6..9] always store 4-bit FrontierThermoFlags.
inline uint16_t packThermoSpeciesAndFlagsBits( uint32_t speciesId, uint32_t thermoFlags ) {
	const uint32_t flagBits = ( thermoFlags & 0x0Fu ) << 6u;
	if ( speciesId >= kFrontierVfxLiquidSpeciesCustomBase ) {
		const uint32_t rawOff = speciesId - kFrontierVfxLiquidSpeciesCustomBase;
		const uint32_t customOff =
			( rawOff > kFrontierVfxMaxCustomSpeciesOffset ) ? kFrontierVfxMaxCustomSpeciesOffset : rawOff;
		const uint32_t lo = customOff & 0x3Fu;
		const uint32_t hi = customOff >> 6u;
		const uint32_t expField = 1u + hi;
		return uint16_t( 0x8000u | ( expField << 10u ) | flagBits | lo );
	}
	const uint32_t lo = speciesId & 0x3Fu;
	const uint32_t hi = ( speciesId >> 6u ) & 0x0Fu;
	const uint32_t expField = 15u + hi;
	return uint16_t( ( expField << 10u ) | flagBits | lo );
}

inline uint32_t unpackThermoSpeciesIdBits( uint16_t raw ) {
	const uint32_t lo = uint32_t( raw & 0x3Fu );
	const uint32_t expField = uint32_t( ( raw >> 10u ) & 0x1Fu );
	if ( ( raw & 0x8000u ) != 0u ) {
		const uint32_t hi = ( expField > 0u ) ? ( expField - 1u ) : 0u;
		return kFrontierVfxLiquidSpeciesCustomBase + ( ( hi << 6u ) | lo );
	}
	const uint32_t hi = ( expField >= 15u ) ? ( expField - 15u ) : 0u;
	return ( hi << 6u ) | lo;
}

inline uint32_t unpackThermoFlagsBits( uint16_t raw ) {
	return uint32_t( ( raw >> 6u ) & 0x0Fu );
}

inline VfxParticleThermo8 packThermo8( float temperatureK, float liquidFraction, float radiusM,
									   uint32_t speciesId, uint32_t thermoFlags ) {
	VfxParticleThermo8 t{};
	const uint16_t sfBits = packThermoSpeciesAndFlagsBits( speciesId, thermoFlags );
#ifdef __METAL_VERSION__
	t.temperatureK = half( metal::clamp( temperatureK, 1.0f, 65000.0f ) );
	t.liquidFraction = half( metal::saturate( liquidFraction ) );
	t.radiusM = half( metal::clamp( radiusM, 0.0f, 65000.0f ) );
	t.speciesAndFlags = as_type<half>( sfBits );
#else
	t.temperatureK = floatToHalfBits( std::clamp( temperatureK, 1.0f, 65000.0f ) );
	t.liquidFraction = floatToHalfBits( std::clamp( liquidFraction, 0.0f, 1.0f ) );
	t.radiusM = floatToHalfBits( std::clamp( radiusM, 0.0f, 65000.0f ) );
	t.speciesAndFlags = sfBits;
#endif
	return t;
}

inline float unpackThermoTempK( VfxParticleThermo8 t ) {
#ifdef __METAL_VERSION__
	return float( t.temperatureK );
#else
	return halfBitsToFloat( t.temperatureK );
#endif
}

inline float unpackThermoLiquidFraction( VfxParticleThermo8 t ) {
#ifdef __METAL_VERSION__
	return float( t.liquidFraction );
#else
	return halfBitsToFloat( t.liquidFraction );
#endif
}

inline float unpackThermoRadiusM( VfxParticleThermo8 t ) {
#ifdef __METAL_VERSION__
	return float( t.radiusM );
#else
	return halfBitsToFloat( t.radiusM );
#endif
}

inline uint32_t unpackThermoSpeciesId( VfxParticleThermo8 t ) {
#ifdef __METAL_VERSION__
	return unpackThermoSpeciesIdBits( as_type<uint16_t>( t.speciesAndFlags ) );
#else
	return unpackThermoSpeciesIdBits( t.speciesAndFlags );
#endif
}

inline uint32_t unpackThermoFlags( VfxParticleThermo8 t ) {
#ifdef __METAL_VERSION__
	return unpackThermoFlagsBits( as_type<uint16_t>( t.speciesAndFlags ) );
#else
	return unpackThermoFlagsBits( t.speciesAndFlags );
#endif
}

// VfxParticleOrient16 bit-exact CPU/GPU pack, unpack & exponential-map quaternion integration.
inline ORRA_FVFX_FLOAT4 normalizeQuat( ORRA_FVFX_FLOAT4 q ) {
	const float len2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( len2 <= 1e-12f ) {
		return ORRA_FVFX_FLOAT4{ 0.0f, 0.0f, 0.0f, 1.0f };
	}
#ifdef __METAL_VERSION__
	const float invL = metal::rsqrt( len2 );
#else
	const float invL = 1.0f / std::sqrt( len2 );
#endif
	return ORRA_FVFX_FLOAT4{ q.x * invL, q.y * invL, q.z * invL, q.w * invL };
}

inline VfxParticleOrient16 packOrient16( ORRA_FVFX_FLOAT4 quatXyzw, ORRA_FVFX_FLOAT3 omegaRadPerS,
										 float flutterAsym ) {
	const ORRA_FVFX_FLOAT4 q = normalizeQuat( quatXyzw );
	VfxParticleOrient16 o{};
#ifdef __METAL_VERSION__
	const metal::float4 qs =
		metal::clamp( q * 32767.0f, metal::float4( -32767.0f ), metal::float4( 32767.0f ) );
	o.quatSnorm16 = metal::short4( metal::round( qs ) );
	o.omegaAndFlutter = metal::half4( half( metal::clamp( omegaRadPerS.x, -65000.0f, 65000.0f ) ),
									  half( metal::clamp( omegaRadPerS.y, -65000.0f, 65000.0f ) ),
									  half( metal::clamp( omegaRadPerS.z, -65000.0f, 65000.0f ) ),
									  half( metal::clamp( flutterAsym, -65000.0f, 65000.0f ) ) );
#else
	auto toS16 = []( float v ) -> int16_t {
		return static_cast<int16_t>( std::round( std::clamp( v * 32767.0f, -32767.0f, 32767.0f ) ) );
	};
	o.qx = toS16( q.x );
	o.qy = toS16( q.y );
	o.qz = toS16( q.z );
	o.qw = toS16( q.w );
	o.omegaXHalf = floatToHalfBits( omegaRadPerS.x );
	o.omegaYHalf = floatToHalfBits( omegaRadPerS.y );
	o.omegaZHalf = floatToHalfBits( omegaRadPerS.z );
	o.flutterAsymHalf = floatToHalfBits( flutterAsym );
#endif
	return o;
}

inline ORRA_FVFX_FLOAT4 unpackOrientQuat( VfxParticleOrient16 o ) {
	const float inv = 1.0f / 32767.0f;
#ifdef __METAL_VERSION__
	return normalizeQuat( metal::float4( o.quatSnorm16 ) * inv );
#else
	return normalizeQuat( simd_make_float4( float( o.qx ) * inv, float( o.qy ) * inv, float( o.qz ) * inv,
											float( o.qw ) * inv ) );
#endif
}

inline ORRA_FVFX_FLOAT3 unpackOrientOmega( VfxParticleOrient16 o ) {
#ifdef __METAL_VERSION__
	return metal::float3( o.omegaAndFlutter.xyz );
#else
	return simd_make_float3( halfBitsToFloat( o.omegaXHalf ), halfBitsToFloat( o.omegaYHalf ),
							 halfBitsToFloat( o.omegaZHalf ) );
#endif
}

inline float unpackOrientFlutter( VfxParticleOrient16 o ) {
#ifdef __METAL_VERSION__
	return float( o.omegaAndFlutter.w );
#else
	return halfBitsToFloat( o.flutterAsymHalf );
#endif
}

inline ORRA_FVFX_FLOAT4 quatMul( ORRA_FVFX_FLOAT4 a, ORRA_FVFX_FLOAT4 b ) {
	return ORRA_FVFX_FLOAT4{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}

inline ORRA_FVFX_FLOAT3 quatRotate( ORRA_FVFX_FLOAT4 q, ORRA_FVFX_FLOAT3 v ) {
	const float tx = 2.0f * ( q.y * v.z - q.z * v.y );
	const float ty = 2.0f * ( q.z * v.x - q.x * v.z );
	const float tz = 2.0f * ( q.x * v.y - q.y * v.x );
	return ORRA_FVFX_FLOAT3{ v.x + q.w * tx + ( q.y * tz - q.z * ty ), v.y + q.w * ty + ( q.z * tx - q.x * tz ),
							 v.z + q.w * tz + ( q.x * ty - q.y * tx ) };
}

inline ORRA_FVFX_FLOAT4 integrateQuatExpMap( ORRA_FVFX_FLOAT4 q, ORRA_FVFX_FLOAT3 omegaRadPerS, float dtS ) {
	const float w2 =
		omegaRadPerS.x * omegaRadPerS.x + omegaRadPerS.y * omegaRadPerS.y + omegaRadPerS.z * omegaRadPerS.z;
	if ( w2 <= 1e-12f || dtS <= 0.0f ) {
		return normalizeQuat( q );
	}
#ifdef __METAL_VERSION__
	const float wMag = metal::sqrt( w2 );
	const float halfAngle = 0.5f * wMag * dtS;
	const float s = metal::sin( halfAngle ) / wMag;
	const float c = metal::cos( halfAngle );
#else
	const float wMag = std::sqrt( w2 );
	const float halfAngle = 0.5f * wMag * dtS;
	const float s = std::sin( halfAngle ) / wMag;
	const float c = std::cos( halfAngle );
#endif
	const ORRA_FVFX_FLOAT4 dq{ omegaRadPerS.x * s, omegaRadPerS.y * s, omegaRadPerS.z * s, c };
	return normalizeQuat( quatMul( dq, q ) );
}

// Shared analytical physical laws (identical on C++20 CPU and Metal 3.1 GPU).
inline float evalWeberNumber( float densityKgM3, float relSpeedMps, float diameterM, float surfaceTensionNm ) {
	const float sig = ( surfaceTensionNm > 1e-5f ) ? surfaceTensionNm : kFrontierVfxWaterSurfaceTensionNm;
	return ( densityKgM3 * relSpeedMps * relSpeedMps * diameterM ) / sig;
}

inline float evalDropletD2EvapRadius( float radiusM, float evapRateK, float dtS ) {
	const float r2 = radiusM * radiusM - evapRateK * dtS;
	if ( r2 <= 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::sqrt( r2 );
#else
	return std::sqrt( r2 );
#endif
}

inline float evalEmberStefanBoltzmannTempK( float tempK, float ambientTempK, float radiusM, float densityKgM3,
											float specificHeatJkgK, float emissivity, float hConvWm2K,
											float dtS ) {
	const float r = ( radiusM > 1e-5f ) ? radiusM : 1e-5f;
	const float rhoCp = ( densityKgM3 * specificHeatJkgK > 1.0f ) ? ( densityKgM3 * specificHeatJkgK ) : 1.0f;
	const float invThermalMass = 3.0f / ( rhoCp * r );
	const float cRad = invThermalMass * emissivity * kFrontierVfxStefanBoltzmann;
	const float cConv = invThermalMass * hConvWm2K;
	const float t2 = tempK * tempK;
	const float ta2 = ambientTempK * ambientTempK;
	const float radLin = cRad * ( tempK + ambientTempK ) * ( t2 + ta2 );
	const float denom = 1.0f + dtS * ( radLin + cConv );
	return ambientTempK + ( tempK - ambientTempK ) / ( denom > 1.0f ? denom : 1.0f );
}

inline float evalPendularCapillaryForceN( float effRadiusM, float surfaceTensionNm, float contactAngleCos,
										  float gapM, float wetness01, float cohesionScale ) {
	if ( wetness01 <= 1e-4f || effRadiusM <= 1e-6f || surfaceTensionNm <= 1e-6f || contactAngleCos <= 0.0f ) {
		return 0.0f;
	}
	const float w = ( wetness01 > 1.0f ) ? 1.0f : wetness01;
	const float bridgeVol =
		( 4.0f / 3.0f ) * kFrontierVfxPi * effRadiusM * effRadiusM * effRadiusM * ( 0.12f * w );
#ifdef __METAL_VERSION__
	const float sRupt = 1.25f * metal::pow( metal::max( bridgeVol, 1e-24f ), 1.0f / 3.0f );
	const float dSep =
		metal::max( 1e-6f, metal::max( 0.25f * effRadiusM * metal::sqrt( w ),
									   metal::sqrt( bridgeVol / ( kFrontierVfxPi * effRadiusM ) ) ) );
#else
	const float sRupt = 1.25f * std::cbrt( std::max( bridgeVol, 1e-24f ) );
	const float dSep = std::max( 1e-6f, std::max( 0.25f * effRadiusM * std::sqrt( w ),
												  std::sqrt( bridgeVol / ( kFrontierVfxPi * effRadiusM ) ) ) );
#endif
	if ( gapM >= sRupt ) {
		return 0.0f;
	}
	const float g = ( gapM > 0.0f ) ? gapM : 0.0f;
	const float fBase = kFrontierVfxTwoPi * effRadiusM * surfaceTensionNm * contactAngleCos * cohesionScale;
	return fBase / ( 1.0f + g / ( 2.0f * dSep ) );
}

inline float evalPbfPoly6( float r2, float h ) {
	const float h2 = h * h;
	if ( r2 >= h2 || h <= 1e-5f ) {
		return 0.0f;
	}
	const float diff = h2 - r2;
	const float h3 = h2 * h;
	const float h9 = h3 * h3 * h3;
	const float coeff = 315.0f / ( 64.0f * kFrontierVfxPi * h9 );
	return coeff * diff * diff * diff;
}

inline float evalPbfSpikyGradFactor( float r, float h ) {
	if ( r <= 1e-6f || r >= h || h <= 1e-5f ) {
		return 0.0f;
	}
	const float h2 = h * h;
	const float h6 = h2 * h2 * h2;
	const float diff = h - r;
	return -( 45.0f / ( kFrontierVfxPi * h6 ) ) * diff * diff / r;
}

} // namespace detail

} // namespace frontier
} // namespace vfx
} // namespace engine

#undef ORRA_FVFX_CONST
#undef ORRA_FVFX_FLOAT2
#undef ORRA_FVFX_FLOAT3
#undef ORRA_FVFX_FLOAT4
#undef ORRA_FVFX_FLOAT4X4
#undef ORRA_FVFX_INT3
#undef ORRA_FVFX_UINT3
#undef ORRA_FVFX_UINT4

#endif // ORRA_VFX_FRONTIER_COUPLED_OIT_GPU_VFX_H
