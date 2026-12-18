#pragma once
#ifndef ORRA_RENDER_LIGHTING_SOFT_CACHED_SHADOWS_H
#define ORRA_RENDER_LIGHTING_SOFT_CACHED_SHADOWS_H

// ============================================================================
// Contact-Hardening Soft Shadows (PCSS), Cached Static Virtual Shadow Map
// (VSM) Page Table, Colored Beer-Lambert Transmissive Shadows & 4-Harmonic
// Fejer-Monotonic Fourier Opacity Maps (FOM) for Hair, Smoke & Thin Textiles
//
// Features:
//  - PCSS blocker search + proportional penumbra estimation using rotated
//    Vogel-disk Poisson samples (razor-sharp at contact, soft at height)
//  - Compact 8-byte VsmPageTableEntry + dynamically scalable multi-slice
//    MTLTextureType2DArray physical page pool (default 1,024 pages,
//    configurable up to 65,534 pages via mirrored JSON config with zero
//    64-page hardcoded ceiling and demand-grown slices!)
//  - GPU screen-depth -> virtual page request bitmap + priority feedback
//    table driving O(1) free-list + LRU/priority physical page allocation
//  - Selective dirty-instance page invalidation integrated with GpuScene bounds
//  - Beer-Lambert colored transmissive shadow maps (stained glass / foliage)
//  - 4-harmonic Fejer-windowed half-range cosine Fourier Opacity Maps (FOM)
//    in RGBA16F: mathematically guaranteed monotonic transmittance with depth!
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in cm
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#if !defined( __METAL_VERSION__ )
#include "Engine/Color/SpectralOptics.h"
#elif defined( __has_include )
#if __has_include( "Engine/Color/SpectralOptics.h" )
#include "Engine/Color/SpectralOptics.h"
#endif
#endif
#endif

#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#if !defined( __METAL_VERSION__ )
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#elif defined( __has_include )
#if __has_include( "Engine/Physics/Thermo/LiquidSpecies.h" )
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif
#endif
#endif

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
namespace render {
namespace lighting {

#ifdef __METAL_VERSION__
using ShF2 = float2;
using ShF3 = float3;
using ShF4 = float4;
using ShF4x4 = float4x4;
using ShU4 = uint4;
#define ORRA_SH_CONST constant
#define ORRA_SH_THREAD thread
#else
using ShF2 = simd_float2;
using ShF3 = simd_float3;
using ShF4 = simd_float4;
using ShF4x4 = simd_float4x4;
using ShU4 = simd_uint4;
#define ORRA_SH_CONST inline constexpr
#define ORRA_SH_THREAD
#endif

ORRA_SH_CONST float kShadowPi = 3.14159265358979323846f;
ORRA_SH_CONST float kShadowGoldenAngle = 2.39996322972865332f;
ORRA_SH_CONST uint16_t kVsmInvalidPage = 0xFFFFu;
ORRA_SH_CONST uint32_t kShadowGridDim = 32u;
ORRA_SH_CONST uint32_t kShadowGridCellCount = kShadowGridDim * kShadowGridDim;
ORRA_SH_CONST uint32_t kShadowGridCellOverflowFlag = 0x80000000u;

enum VsmPageFlags : uint16_t {
	kVsmPageNone = 0u,
	kVsmPageValid = 1u << 0,
	kVsmPageStaticDirty = 1u << 1,
	kVsmPageDynamicDirty = 1u << 2,
	kVsmPageHasDynamic = 1u << 3,
	kVsmPageRequested = 1u << 4,
	kVsmPageFallbackCoarse = 1u << 5,
};

enum ShadowCasterKind : uint32_t {
	kShadowCasterOpaqueBox = 0u,
	kShadowCasterOpaqueSphere = 1u,
	kShadowCasterTransmissiveBox = 2u,
	kShadowCasterVolumetricSlab = 3u,  // Hair / smoke / textile FOM absorber slab
	kShadowCasterLiquidSurface = 4u,   // Liquid puddle/stream/blood Beer-Lambert colored transmissive shadow
	kShadowCasterDecayPerforated = 5u, // Moth-eaten cloth / rotted slats / pitted corrosion alpha-cutout shadow
};

enum ShadowCasterFlags : uint32_t {
	kShadowCasterStatic = 0u,
	kShadowCasterDynamic = 1u << 0,
	kShadowCasterFlagUseDecayAtlas = 1u
									 << 1, // Sample texture(1) decayBrdfAtlas (.a < 0 => -perforationCutout01)
};

// Compact 8-byte Virtual Shadow Map page table entry (32x32 virtual grid = 8 KiB!).
struct VsmPageTableEntry {
	uint16_t staticPhysPage;  // Physical atlas page holding cached static depth (0xFFFF = none)
	uint16_t dynamicPhysPage; // Physical atlas page holding static+dynamic composite (0xFFFF = read static
							  // directly!)
	uint16_t flags;			  // VsmPageFlags bitmask
	uint16_t lastUsedFrame;	  // LRU frame counter
};
static_assert( sizeof( VsmPageTableEntry ) == 8, "VsmPageTableEntry must be exactly 8 bytes" );

// Dispatch record for rendering one dirty VSM page (16 bytes).
struct VsmDirtyPageJob {
	uint32_t vPageX;
	uint32_t vPageY;
	uint32_t dstPhysPage;
	uint32_t srcStaticPhysPage; // 0xFFFF for static clear+render, else static cache page to composite onto
};
static_assert( sizeof( VsmDirtyPageJob ) == 16, "VsmDirtyPageJob must be 16 bytes" );

// Analytic shadow caster in light-space normalized UV [0..1]^2 and depth [0..1] (64 bytes).
// Supports opaque boxes/spheres, Beer-Lambert colored stained-glass boxes, and FOM volumetric slabs!
struct ShadowCasterGpu {
	ShF4 uvCenterHalfExt; // xy = center UV [0..1], zw = half-extents in UV
	ShF4 depthAndMeta;	  // x = depthMin [0..1], y = depthMax [0..1], z = opticalThicknessOrSigma, w = reserved
	ShF4 colorOrSigmaRgb; // rgb = Beer-Lambert absorption sigma_a (for transmissive) or opacity tint, w = alpha
	ShU4 typeFlagsMask;	  // x = ShadowCasterKind, y = ShadowCasterFlags, z = excludeMaskLo, w = excludeMaskHi
};
static_assert( sizeof( ShadowCasterGpu ) == 64, "ShadowCasterGpu must be 64 bytes" );

// Receiver shadow query in light-space UV [0..1]^2 and linear depth [0..1] (32 bytes).
struct ShadowReceiverQuery {
	ShF4 uvDepthBias; // x = u, y = v, z = receiverDepth [0..1], w = customBias (<=0 uses default)
	ShU4 meta; // x = receiverChannelLo, y = receiverChannelHi, z = flags (bit0=PCSS, bit1=Trans, bit2=FOM),
			   // w = pixelSeed
};
static_assert( sizeof( ShadowReceiverQuery ) == 32, "ShadowReceiverQuery must be 32 bytes" );

// Shadow evaluation output (32 bytes).
struct ShadowEvalResult {
	ShF4 rgbVisibility; // rgb = combined colored shadow attenuation [0..1], w = scalar opaque PCSS visibility
						// [0..1]
	ShF4 diagnostics; // x = penumbraWidthUv, y = avgBlockerDepth, z = fomTransmittance [0..1], w = blockerRatio
};
static_assert( sizeof( ShadowEvalResult ) == 32, "ShadowEvalResult must be 32 bytes" );

// Shared shadow uniforms (64 bytes).
struct ShadowUniforms {
	ShU4 vsmDims;	   // x = virtualPagesDim, y = pageTexelDim, z = slicePagesX, w = slicePagesY
	ShU4 mapAndCounts; // x = transMapDim, y = fomMapDim, z = casterCount, w = queryOrJobCount
	ShF4 pcssParams;   // x = lightSizeUv, y = depthBias, z = blockerSamples, w = pcfSamples
	ShF4 modeParams;   // x = isPerspective (1/0), y = nearDepth, z = fomHarmonics (4), w = enableFom (1/0)
};
static_assert( sizeof( ShadowUniforms ) == 64, "ShadowUniforms must be 64 bytes" );

// Compact 8-byte light-space 2D spatial grid cell (32x32 grid = 8 KiB).
// Low 31 bits of count = caster count overlapping this cell; bit 31 = overflow fallback to full scan.
struct ShadowGridCell {
	uint32_t offset;
	uint32_t count;
};
static_assert( sizeof( ShadowGridCell ) == 8, "ShadowGridCell must be 8 bytes" );

// Compact 64-byte light-space spatial grid & O(1) light-linking exclusion summary header.
struct ShadowGridHeader {
	ShU4 excludedOpaqueTransMask; // xy = OR-mask of opaque excludes (lo, hi), zw = transmissive excludes (lo, hi)
	ShU4 excludedFomAndMeta;	  // xy = OR-mask of FOM excludes (lo, hi), z = gridDim (32), w = coarseTexDim
	ShU4 activeKindFlags;		  // x = hasStaticOpaque, y = hasDynamicOpaque, z = hasTransmissive, w = hasFom
	ShU4 coarseAndOverflow;		  // x = overflowCellCount, y = hasCoarseFallback (1/0), z = 0, w = 0
};
static_assert( sizeof( ShadowGridHeader ) == 64, "ShadowGridHeader must be 64 bytes" );

enum VsmFeedbackFlag : uint32_t {
	kVsmFeedbackNone = 0u,
	kVsmFeedbackDepthReversed = 1u << 0u,
};

// 160-Byte Uniforms for GPU Screen-Depth -> Virtual Page Request Bitmap + Priority Feedback.
struct alignas( 16 ) VsmPageFeedbackUniforms {
	ShF4x4 invCameraViewProj;	 // 64 B: screen clip NDC -> world position (cm)
	ShF4x4 lightViewProj;		 // 64 B: world position (cm) -> light clip space
	ShU4 dimsAndFlags;			 // x = screenW, y = screenH, z = virtualPagesDim, w = VsmFeedbackFlag
	ShF4 cameraPosAndPriority;	 // xyz = camera world pos (cm), w = priorityScaleCm (e.g. 500000.0)
};
static_assert( sizeof( VsmPageFeedbackUniforms ) == 160, "VsmPageFeedbackUniforms must be 160 bytes" );

// 16-Byte Uniforms for zero-loss multi-slice VSM physical pool expansion copy kernel.
struct VsmPoolCopyUniforms {
	uint32_t sliceWidth;
	uint32_t sliceHeight;
	uint32_t sliceCount;
	uint32_t pad0;
};
static_assert( sizeof( VsmPoolCopyUniforms ) == 16, "VsmPoolCopyUniforms must be 16 bytes" );

// ============================================================================
// Shared Portable Math: Vogel Disk, Beer-Lambert, & Fejer-Monotonic FOM
// ============================================================================
inline float shClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float shSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float shSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float shCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float shExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

// Vogel-disk Poisson sample offset in unit disk [-1, 1]^2.
inline ShF2 shadowVogelDiskSample( uint32_t sampleIdx, uint32_t sampleCount, float phiOffset ) {
	const float r = shSqrt( ( float( sampleIdx ) + 0.5f ) / float( sampleCount > 0u ? sampleCount : 1u ) );
	const float theta = float( sampleIdx ) * kShadowGoldenAngle + phiOffset;
	return ShF2{ r * shCos( theta ), r * shSin( theta ) };
}

// Exact Beer-Lambert colored spectral transmittance T = exp(-sigmaA * thickness).
inline ShF3 shadowBeerLambertTransmittance( ShF3 sigmaRgb, float thickness ) {
#ifdef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
	return engine::color::optics::evalBeerLambertTransmittance( sigmaRgb, thickness );
#else
	const float t = thickness > 0.0f ? thickness : 0.0f;
	return ShF3{
		shExp( -( sigmaRgb.x > 0.0f ? sigmaRgb.x : 0.0f ) * t ),
		shExp( -( sigmaRgb.y > 0.0f ? sigmaRgb.y : 0.0f ) * t ),
		shExp( -( sigmaRgb.z > 0.0f ? sigmaRgb.z : 0.0f ) * t ),
	};
#endif
}

// Liquid-surface colored transmissive shadow attenuation: dielectric entry transmission * Beer-Lambert
// spectral absorption + turbidity scattering extinction.
inline ShF3 shadowEvalLiquidSurfaceTransmittance( ShF3 sigmaRgbM, float turbidityScatterM, float thicknessM,
												  float liquidIor ) {
	const float turb = turbidityScatterM > 0.0f ? turbidityScatterM : 0.0f;
	const ShF3 sigmaTot{ ( sigmaRgbM.x > 0.0f ? sigmaRgbM.x : 0.0f ) + turb,
						 ( sigmaRgbM.y > 0.0f ? sigmaRgbM.y : 0.0f ) + turb,
						 ( sigmaRgbM.z > 0.0f ? sigmaRgbM.z : 0.0f ) + turb };
	const ShF3 beerT = shadowBeerLambertTransmittance( sigmaTot, thicknessM );
	const float n = liquidIor > 1.0f ? liquidIor : 1.0f;
	const float r0 = ( n - 1.0f ) / ( n + 1.0f );
	const float f0 = r0 * r0;
	const float entryT = 1.0f - f0;
	return ShF3{ beerT.x * entryT, beerT.y * entryT, beerT.z * entryT };
}

// Bit-exact integer PCG hash & procedural decay perforation mask (matches DecayProfilePerforationWeb).
inline uint32_t shadowHashU32( uint32_t x ) {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

inline float shadowHash2Float01( int32_t ix, int32_t iy, uint32_t seed ) {
	const uint32_t h =
		shadowHashU32( static_cast<uint32_t>( ix ) * 0x9e3779b1u ^ static_cast<uint32_t>( iy ) * 0x85ebca77u ^
					   ( seed * 0xc2b2ae3du + 0x27d4eb2fu ) );
	return float( h & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

inline float shadowSmoothstep( float e0, float e1, float x ) {
	const float denom = ( e1 - e0 ) > 1e-6f ? ( e1 - e0 ) : 1e-6f;
	const float t = shClamp( ( x - e0 ) / denom, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float shadowFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline float shadowValueNoise2D( float x, float y, uint32_t seed ) {
	const float fx = shadowFloor( x );
	const float fy = shadowFloor( y );
	const int32_t ix = static_cast<int32_t>( fx );
	const int32_t iy = static_cast<int32_t>( fy );
	const float tx = x - fx;
	const float ty = y - fy;
	const float ux = tx * tx * ( 3.0f - 2.0f * tx );
	const float uy = ty * ty * ( 3.0f - 2.0f * ty );
	const float v00 = shadowHash2Float01( ix, iy, seed );
	const float v10 = shadowHash2Float01( ix + 1, iy, seed );
	const float v01 = shadowHash2Float01( ix, iy + 1, seed );
	const float v11 = shadowHash2Float01( ix + 1, iy + 1, seed );
	const float a = v00 + ( v10 - v00 ) * ux;
	const float b = v01 + ( v11 - v01 ) * ux;
	return a + ( b - a ) * uy;
}

// Evaluates deterministic moth-eaten / rotted-slat / corroded-pit alpha-perforation mask in [0, 1]
// over caster-local UV in [0, 1]^2. Values >= cutoutThreshold create shadow light-leak perforations!
inline float shadowEvalDecayPerforationMask( ShF2 localUv01, float spatialFreqCycles, float progress01,
											 uint32_t seed ) {
	const float prog = shClamp( progress01, 0.0f, 1.0f );
	if ( prog <= 1e-4f ) {
		return 0.0f;
	}
	const float freq = spatialFreqCycles > 0.5f ? spatialFreqCycles : 4.0f;
	const float sx = localUv01.x * freq;
	const float sy = localUv01.y * freq;

	const float fx = shadowFloor( sx );
	const float fy = shadowFloor( sy );
	const int32_t bx = static_cast<int32_t>( fx );
	const int32_t by = static_cast<int32_t>( fy );
	const float lx = sx - fx;
	const float ly = sy - fy;

	float minD2 = 1e9f;
	for ( int32_t dy = -1; dy <= 1; ++dy ) {
		for ( int32_t dx = -1; dx <= 1; ++dx ) {
			const float jx = shadowHash2Float01( bx + dx, by + dy, seed + 73u );
			const float jy = shadowHash2Float01( bx + dx, by + dy, seed + 137u );
			const float px = float( dx ) + 0.14f + 0.72f * jx - lx;
			const float py = float( dy ) + 0.14f + 0.72f * jy - ly;
			const float d2 = px * px + py * py;
			if ( d2 < minD2 ) {
				minD2 = d2;
			}
		}
	}
	const float f1 = shSqrt( minD2 );
	const float n0 = shadowValueNoise2D( sx * 0.95f, sy * 0.95f, seed + 71u );
	const float n1 = shadowValueNoise2D( sx * 2.03f + 7.1f, sy * 2.03f - 3.9f, seed + 97u );
	const float fbm = 0.65f * n0 + 0.35f * n1;

	const float holeField = 0.55f * ( 1.0f - shClamp( f1, 0.0f, 1.0f ) ) + 0.45f * fbm;
	const float holeThresh = 0.82f - 0.50f * prog;
	return shadowSmoothstep( holeThresh - 0.06f, holeThresh + 0.10f, holeField );
}

// 1..4-Harmonic Fejer-Windowed Half-Range Cosine Fourier Opacity Map (FOM) Evaluator.
// Mathematical guarantee: because the Fejer kernel K_N(t) >= 0 everywhere for every N >= 1,
// the reconstructed optical depth tau(d) is strictly monotonically non-decreasing in d in [0, 1],
// so transmittance T(d) = exp(-tau(d)) is guaranteed monotonically non-increasing with zero Gibbs ringing!
inline float shadowEvaluateFejerFomTransmittance( ShF4 fom0, ShF4 fom1, float receiverDepth01,
												  uint32_t fomHarmonics = 4u ) {
	const float zMin = fom1.y;
	const float zMax = fom1.z;
	const float totalTau = fom1.w;
	if ( totalTau <= 1e-6f || zMax <= zMin + 1e-6f ) {
		return 1.0f;
	}
	if ( receiverDepth01 <= zMin ) {
		return 1.0f;
	}
	if ( receiverDepth01 >= zMax ) {
		return shExp( -totalTau );
	}

	const float d = shClamp( ( receiverDepth01 - zMin ) / ( zMax - zMin ), 0.0f, 1.0f );
	const uint32_t harmonics = ( fomHarmonics < 1u ) ? 1u : ( fomHarmonics > 4u ? 4u : fomHarmonics );
	// Exact Fejer weights w_k = (N + 1 - k) / (N + 1) for N in [1..4]
	const float invNPlus1 = 1.0f / float( harmonics + 1u );

	const float a0 = fom0.x;
	const float a1 = fom0.y;
	const float a2 = fom0.z;
	const float a3 = fom0.w;
	const float a4 = fom1.x;

	const float invPi = 1.0f / kShadowPi;
	float tau = 0.5f * a0 * d;
	if ( harmonics >= 1u ) {
		const float w1 = float( harmonics ) * invNPlus1;
		tau += w1 * ( a1 * invPi ) * shSin( kShadowPi * d );
	}
	if ( harmonics >= 2u ) {
		const float w2 = float( harmonics - 1u ) * invNPlus1;
		tau += w2 * ( a2 * ( 0.5f * invPi ) ) * shSin( 2.0f * kShadowPi * d );
	}
	if ( harmonics >= 3u ) {
		const float w3 = float( harmonics - 2u ) * invNPlus1;
		tau += w3 * ( a3 * ( ( 1.0f / 3.0f ) * invPi ) ) * shSin( 3.0f * kShadowPi * d );
	}
	if ( harmonics >= 4u ) {
		const float w4 = float( harmonics - 3u ) * invNPlus1;
		tau += w4 * ( a4 * ( 0.25f * invPi ) ) * shSin( 4.0f * kShadowPi * d );
	}

	return shExp( -( tau > 0.0f ? tau : 0.0f ) );
}

#undef ORRA_SH_CONST
#undef ORRA_SH_THREAD

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_SOFT_CACHED_SHADOWS_H
