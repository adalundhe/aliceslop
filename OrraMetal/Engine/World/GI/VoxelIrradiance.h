#pragma once
#ifndef ORRA_WORLD_VOXEL_IRRADIANCE_H
#define ORRA_WORLD_VOXEL_IRRADIANCE_H

// ============================================================================
// Decima Cascaded Sparse 3D World Voxel Cache + 4-Key-Time L1-SH & Bent-Normal
// Irradiance Volumes + Glossy Voxel Cone Tracing + Hillaire 2020 Atmosphere LUTs
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z sky/zenith, +X forward, +Y lateral)
//  - World GI coordinates in centimetres (100 cm = 1 m)
//  - Physical atmosphere LUTs evaluate internally in kilometres
//  - Reversed-Z depth (near = 1.0, far = 0.0)
//  - Voxels store physical surface properties ONLY (albedo, normal, translucency,
//    opacity) — NEVER fixed baked lighting!
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace world {
namespace gi {

#ifdef __METAL_VERSION__
using VoxF2 = float2;
using VoxF3 = float3;
using VoxF4 = float4;
using VoxU3 = uint3;
using VoxU4 = uint4;
using VoxM4 = float4x4;
#define ORRA_VOX_CONST constant
#else
using VoxF2 = simd_float2;
using VoxF3 = simd_float3;
using VoxF4 = simd_float4;
using VoxU3 = simd_uint3;
using VoxU4 = simd_uint4;
using VoxM4 = simd_float4x4;
#define ORRA_VOX_CONST inline constexpr
#endif

ORRA_VOX_CONST uint32_t kVoxelBrickDim = 8u;
ORRA_VOX_CONST uint32_t kVoxelBrickVolume = kVoxelBrickDim * kVoxelBrickDim * kVoxelBrickDim; // 512
ORRA_VOX_CONST uint32_t kVoxelEmptyBrick = 0xFFFFFFFFu;
ORRA_VOX_CONST uint32_t kVoxelCascades = 2u; // Cascade 0 = near-player high-res, Cascade 1 = wide city/horizon
ORRA_VOX_CONST uint32_t kIrradianceKeyTimes = 4u;
ORRA_VOX_CONST uint32_t kRelightRayCount = 64u;

ORRA_VOX_CONST uint32_t kAtmoTransmittanceW = 256u;
ORRA_VOX_CONST uint32_t kAtmoTransmittanceH = 64u;
ORRA_VOX_CONST uint32_t kAtmoMultiScatterDim = 32u;
ORRA_VOX_CONST uint32_t kAtmoSkyViewW = 256u;
ORRA_VOX_CONST uint32_t kAtmoSkyViewH = 128u;
ORRA_VOX_CONST uint32_t kAtmoAerialDim = 32u;

ORRA_VOX_CONST float kVoxPi = 3.14159265358979323846f;
ORRA_VOX_CONST float kVoxTwoPi = 6.28318530717958647692f;
ORRA_VOX_CONST float kVoxInvPi = 0.31830988618379067154f;

enum IrradianceKeyTime : uint32_t {
	kKeyTimeDawn = 0u, // 06:00
	kKeyTimeNoon = 1u, // 12:00
	kKeyTimeDusk = 2u, // 18:00
	kKeyTimeNight = 3u // 00:00 / 24:00
};

enum VoxelMaterialFlags : uint16_t {
	kVoxelFlagNone = 0u,
	kVoxelFlagFoliage = 1u << 0,
	kVoxelFlagTerrain = 1u << 1,
	kVoxelFlagGlossy = 1u << 2
};

// Physical voxel surface properties ONLY (16 bytes). Never bakes fixed light!
struct VoxelCell {
	uint32_t albedoOpacity;		   // RGBA8Unorm: RGB diffuse albedo, A opacity
	uint32_t translucencyStrength; // RGBA8Unorm: RGB translucency tint (e.g. green canopy), A strength
	int16_t nx;					   // snorm16 unit normal X
	int16_t ny;					   // snorm16 unit normal Y
	int16_t nz;					   // snorm16 unit normal Z
	uint16_t flags;				   // VoxelMaterialFlags
};
static_assert( sizeof( VoxelCell ) == 16, "VoxelCell layout mismatch" );

// Pre-filtered per-brick summary (8x8x8 mip) + 64-bit 2x2x2 sub-block occupancy bitmask
// for glossy voxel cone tracing & fast empty-subblock air skipping in DDA!
struct VoxelBrickSummary {
	uint32_t avgAlbedoOpacity; // RGBA8Unorm: average occupied albedo, A occupancy fraction
	uint32_t avgTranslucency;  // RGBA8Unorm: average translucency tint + strength
	int16_t avgNx;
	int16_t avgNy;
	int16_t avgNz;
	uint16_t occupiedCount; // [0..512]
	uint32_t occMaskLo;		// 2x2x2 sub-block occupancy bits [0..31]
	uint32_t occMaskHi;		// 2x2x2 sub-block occupancy bits [32..63]
};
static_assert( sizeof( VoxelBrickSummary ) == 24, "VoxelBrickSummary layout mismatch" );

// Descriptor for one cascade in the Cascaded Multi-Ring Sparse 3D Voxel Cache.
struct VoxelCascadeDesc {
	// xyz = lower world corner in cm (Z-up), w = voxel pitch in cm
	VoxF4 originVoxelSizeCm;
	// xyz = brick grid dims (total voxels = brickDims * 8), w = offset into shared brickTable
	VoxU4 brickDimsOffset;
	// x = base brick index in shared voxelPool/brickSummaries, y = allocatedBricks, z = maxBricks, w =
	// cascadeIdx
	VoxU4 poolMeta;
};
static_assert( sizeof( VoxelCascadeDesc ) == 48, "VoxelCascadeDesc layout mismatch" );

// GPU incremental voxelization box/canopy primitive.
struct VoxelBoxPrimitive {
	VoxF4 minCmOpacity;		// xyz = AABB min (cm), w = opacity [0..1]
	VoxF4 maxCmTrans;		// xyz = AABB max (cm), w = translucency strength [0..1]
	VoxF4 albedoFlags;		// rgb = diffuse albedo, w = VoxelMaterialFlags encoded as float
	VoxF4 translucencyMode; // rgb = translucency tint, w = normalMode (0=box faces, 1=radial canopy)
};
static_assert( sizeof( VoxelBoxPrimitive ) == 64, "VoxelBoxPrimitive layout mismatch" );

// Uniform parameters for 4-key-time multi-bounce L1-SH + Bent-Normal relighting compute solver.
struct VoxelRelightParams {
	VoxelCascadeDesc cascades[kVoxelCascades]; // 2 * 48 = 96 bytes
	VoxF4 probeOriginPitchCm;				   // xyz = probe volume lower corner (cm), w = probe pitch (cm)
	VoxU4 probeDimsBounce; // xyz = probe 3D dims, w = bounceIndex (0 = 1st bounce, 1+ = multi)
	VoxF4 sunDirIntensity; // xyz = unit sun/moon dir (Z-up), w = direct radiance scale
	VoxF4 sunColor;		   // rgb = direct solar/lunar color, w = skyAmbientScale
	VoxF4 skyZenithColor;  // rgb = zenith sky fallback color, w = keyTimeIndex (0..3)
	VoxF4 skyHorizonColor; // rgb = horizon sky fallback color, w = multiBounceGain
	VoxF4 rayConfig;	   // x = maxTraceDistCm, y = shadowMaxDistCm, z = normalBiasVox, w = useSkyLut
	VoxF4 groundColorTime; // rgb = lower hemisphere ground bounce albedo, w = timeOfDayHours
};
static_assert( sizeof( VoxelRelightParams ) == 224, "VoxelRelightParams layout mismatch" );

// Runtime zero-raytrace ToD blending + dynamic weather/lightning + glossy cone trace parameters.
struct IrradianceSampleParams {
	VoxelCascadeDesc cascades[kVoxelCascades]; // 96 bytes (used only when glossy cone fallback is requested)
	VoxF4 probeOriginPitchCm;				   // xyz = probe volume lower corner (cm), w = probe pitch (cm)
	VoxU4 probeDimsFlags;					   // xyz = probe 3D dims, w = flags
	VoxF4 timeWeather;		   // x = timeOfDayHours [0..24], y = overcast [0..1], z = wetness [0..1], w =
							   // normalOffsetFrac
	VoxF4 dynamicLightningRgb; // rgb = dynamic storm lightning sky/cloud radiance, w = active [0..1]
	VoxF4 lightningDirBias;	   // xyz = unit sky discharge axis (Z-up), w = directionalWeight [0..1]
	VoxF4 overcastTint;		   // rgb = overcast cool tint, w = ambientScale
	VoxF4 glossyConfig;		   // x = maxConeDistCm, y = coneStepScale, z = skyGlossGain, w = reserved
};
// Layout: 96 + 7*16 = 208 bytes
static_assert( sizeof( IrradianceSampleParams ) == 208, "IrradianceSampleParams layout mismatch" );

struct IrradianceQuery {
	VoxF4 worldPosTime; // xyz = receiver world pos (cm), w = override timeOfDayHours (<0 uses uniform)
	VoxF4 normalRough;	// xyz = unit receiver normal (Z-up), w = surface roughness [0..1]
	VoxF4 viewDirFlags; // xyz = unit direction from surface toward camera, w = enableGlossyCone (>0)
};
static_assert( sizeof( IrradianceQuery ) == 48, "IrradianceQuery layout mismatch" );

struct IrradianceSampleOut {
	VoxF4 diffuseIrradVis; // rgb = L1-SH ToD diffuse irradiance + dynamic weather/lightning, w = skyVisibility
	VoxF4 bentNormalBlend; // xyz = unit bent normal (open sky direction), w = ToD blend weight [0..1]
	VoxF4 glossyRadianceAlpha; // rgb = glossy voxel cone traced reflection radiance, w = coneHitConfidence
};
static_assert( sizeof( IrradianceSampleOut ) == 48, "IrradianceSampleOut layout mismatch" );

// Hillaire 2020 Physical Rayleigh / Mie / Ozone Atmospheric Scattering LUT Uniforms.
struct AtmosphereLutParams {
	VoxM4 invViewProj;	   // reversed-Z NDC -> world cm (used for Aerial Perspective froxels)
	VoxF4 cameraPosKm;	   // xyz = camera world pos in km (Z-up), w = aerialMaxDistKm (e.g. 32.0)
	VoxF4 sunDirIntensity; // xyz = normalized sun/moon dir (Z-up), w = solar/lunar illuminance
	VoxF4 sunColor;		   // rgb = solar/lunar color, w = nightSkyFloor
	VoxF4 planetRadiiKm; // x = groundRadiusKm (6360), y = atmoRadiusKm (6460), z = rayleighHKm (8), w = mieHKm
						 // (1.2)
	VoxF4 rayleighScatterKm;  // rgb = (5.802e-3, 13.558e-3, 33.1e-3), w = ozonePeakKm (25)
	VoxF4 mieScatterExtG;	  // x = mieScatter (3.996e-3), y = mieExt (4.40e-3), z = mieG (0.80), w =
							  // ozoneHalfWidthKm (15)
	VoxF4 ozoneAbsorbWeather; // rgb = (0.650e-3, 1.881e-3, 0.085e-3), w = weatherTurbidityMult (>= 1.0)
	VoxF4 groundAlbedoMulti;  // rgb = planetary ground albedo, w = multiScatterFactor
	VoxF4 skyLutMeta;		  // x = skyViewW, y = skyViewH, z = aerialDim, w = cameraAltitudeKm
};
// Layout: 64 + 9*16 = 208 bytes
static_assert( sizeof( AtmosphereLutParams ) == 208, "AtmosphereLutParams layout mismatch" );

// Continuous Time-of-Day [0..24h] anchor blending pair.
struct TimeOfDayBlend {
	uint32_t keyA;
	uint32_t keyB;
	float weightB; // linear blend in [0..1] from keyA to keyB
};

inline float voxClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float voxSaturate( float x ) {
	return voxClamp( x, 0.0f, 1.0f );
}

// Wraps arbitrary hour into [0, 24) and returns adjacent key-time indices & blend weight:
//   [0, 6):   Night (3) -> Dawn (0)
//   [6, 12):  Dawn  (0) -> Noon (1)
//   [12, 18): Noon  (1) -> Dusk (2)
//   [18, 24): Dusk  (2) -> Night (3)
inline TimeOfDayBlend computeTimeOfDayBlend( float hours ) {
#ifdef __METAL_VERSION__
	float h = fmod( hours, 24.0f );
	if ( h < 0.0f )
		h += 24.0f;
#else
	float h = std::fmod( hours, 24.0f );
	if ( h < 0.0f )
		h += 24.0f;
#endif
	TimeOfDayBlend out;
	if ( h < 6.0f ) {
		out.keyA = kKeyTimeNight;
		out.keyB = kKeyTimeDawn;
		out.weightB = h * ( 1.0f / 6.0f );
	} else if ( h < 12.0f ) {
		out.keyA = kKeyTimeDawn;
		out.keyB = kKeyTimeNoon;
		out.weightB = ( h - 6.0f ) * ( 1.0f / 6.0f );
	} else if ( h < 18.0f ) {
		out.keyA = kKeyTimeNoon;
		out.keyB = kKeyTimeDusk;
		out.weightB = ( h - 12.0f ) * ( 1.0f / 6.0f );
	} else {
		out.keyA = kKeyTimeDusk;
		out.keyB = kKeyTimeNight;
		out.weightB = ( h - 18.0f ) * ( 1.0f / 6.0f );
	}
	return out;
}

// Packing/unpacking helpers for RGBA8Unorm & snorm16 voxel storage (CPU & Metal parity).
inline uint32_t packVoxelRgba8( float r, float g, float b, float a ) {
	const uint32_t ur = uint32_t( voxSaturate( r ) * 255.0f + 0.5f );
	const uint32_t ug = uint32_t( voxSaturate( g ) * 255.0f + 0.5f );
	const uint32_t ub = uint32_t( voxSaturate( b ) * 255.0f + 0.5f );
	const uint32_t ua = uint32_t( voxSaturate( a ) * 255.0f + 0.5f );
	return ur | ( ug << 8u ) | ( ub << 16u ) | ( ua << 24u );
}

inline VoxF4 unpackVoxelRgba8( uint32_t packed ) {
	const float inv = 1.0f / 255.0f;
	return VoxF4{ float( packed & 255u ) * inv, float( ( packed >> 8u ) & 255u ) * inv,
				  float( ( packed >> 16u ) & 255u ) * inv, float( ( packed >> 24u ) & 255u ) * inv };
}

inline int16_t packSnorm16( float x ) {
	const float c = voxClamp( x, -1.0f, 1.0f );
	return int16_t( c >= 0.0f ? ( c * 32767.0f + 0.5f ) : ( c * 32767.0f - 0.5f ) );
}

inline VoxF3 unpackVoxelNormal( int16_t nx, int16_t ny, int16_t nz ) {
	const float inv = 1.0f / 32767.0f;
	return VoxF3{ float( nx ) * inv, float( ny ) * inv, float( nz ) * inv };
}

#undef ORRA_VOX_CONST

} // namespace gi
} // namespace world
} // namespace engine

#endif // ORRA_WORLD_VOXEL_IRRADIANCE_H
