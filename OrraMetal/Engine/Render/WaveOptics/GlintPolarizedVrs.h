#pragma once
#ifndef ORRA_RENDER_WAVE_OPTICS_GLINT_POLARIZED_VRS_H
#define ORRA_RENDER_WAVE_OPTICS_GLINT_POLARIZED_VRS_H

// ============================================================================
// Frontier Wave-Optics, Hardware RT Specular Chains & DoF/Motion VRS
//
// Combines four SIGGRAPH 2023-2030 / Metal 4 rendering systems:
//   1. O(1) Footprint-Filtered Discrete Micro-Facet Glint BRDF
//      (Chermain / Yan / Deliot-Belcour): 0 extra VRAM, exact binomial
//      micro-flake NDF conserving energy (E[D_glint] == D_GGX) with sharp
//      sub-pixel sparkle peaks and smooth convergence to GGX with distance.
//   2. Compact 2-Channel Stokes-Mueller Polarized Light Transport (DoP, psi):
//      exact dielectric Fresnel R_s vs R_p (100% s-polarized Brewster angle),
//      Rayleigh 90-degree sky polarization, and rotatable Camera Matte-Box
//      Polarizer Mueller matrix cancelling wet-street glare to reveal
//      submerged diffuse stone grain underneath.
//   3. Multi-Bounce Hardware RT Specular/Refractive Chain (`raytracing::intersector`)
//      + ReSTIR Specular Reservoir Reuse (32B compact reservoir).
//   4. DoF- & Motion-Coupled Variable-Rate Shading (VRS) 16x16 Tile Classifier
//      + Apple Metal `MTLRasterizationRateMap` Generator.
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in cm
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
namespace render {
namespace wave_optics {

#ifdef __METAL_VERSION__
using WoF2 = float2;
using WoF3 = float3;
using WoF4 = float4;
using WoU4 = uint4;
#define ORRA_WO_CONST constant
#else
using WoF2 = simd_float2;
using WoF3 = simd_float3;
using WoF4 = simd_float4;
using WoU4 = simd_uint4;
#define ORRA_WO_CONST inline constexpr
#endif

// Perceptual roughness and microfacet slope are in different units.
// The loader and Metal evaluate the same lower endpoints.
ORRA_WO_CONST float kWoMinBaseRoughness = 0.02f;
ORRA_WO_CONST float kWoMinMicroRoughness = 0.002f;
ORRA_WO_CONST float kWoPi = 3.14159265358979323846f;
ORRA_WO_CONST float kWoTwoPi = 6.28318530717958647692f;
ORRA_WO_CONST float kWoInvPi = 0.31830988618379067154f;
ORRA_WO_CONST float kWoDegToRad = 0.01745329251994329577f;
ORRA_WO_CONST uint32_t kWoVrsTileSize = 16u;

enum WoRtMaterialType : uint32_t {
	kWoMatDiffuse = 0u,
	kWoMatSpecularMirror = 1u,
	kWoMatDielectricRefractive = 2u,
	kWoMatEmissive = 3u,
};

enum WoVrsShadingRate : uint32_t {
	kWoVrsRate1x1 = 0u,
	kWoVrsRate2x2 = 1u,
	kWoVrsRate4x4 = 2u,
};

// ============================================================================
// 1. Glint BRDF Uniforms & Query/Output Structs
// ============================================================================
struct GlintEvalInput {
	WoF4
		uvAndFootprint; // xy = UV, z = footprint diameter in UV units, w = roughness override (<=0 use default)
	WoF4 viewTangent;	// xyz = tangent-space view dir V (z > 0), w = microRoughness override (<=0 use default)
	WoF4 lightTangent;	// xyz = tangent-space light dir L (z > 0), w = metallic [0..1]
};
static_assert( sizeof( GlintEvalInput ) == 48, "GlintEvalInput must be 48 bytes" );

struct GlintUniforms {
	WoU4 dims;		  // x = count, y = maxLodLevels, z = reserved, w = reserved
	WoF4 glintParams; // x = baseRoughness, y = microRoughness, z = densityPerUv, w = anisotropy
};
static_assert( sizeof( GlintUniforms ) == 32, "GlintUniforms must be 32 bytes" );

// Output per evaluated glint sample: x = D_glint, y = D_ggx, z = f_spec_glint * NdotL, w = f_spec_ggx * NdotL
struct GlintEvalOutput {
	WoF4 ndfAndBrdf;
};
static_assert( sizeof( GlintEvalOutput ) == 16, "GlintEvalOutput must be 16 bytes" );

// ============================================================================
// 2. Polarized Stokes-Mueller Light Transport Structs
// ============================================================================
// Per-pixel scene surface input for polarized transport + camera matte-box polarizer pass
struct PolarizedSurfaceInput {
	WoF4 incidentDirCos;   // xyz = unit view vector from surface to camera, w = cos(theta_i) override (>0)
	WoF4 normalAndIor;	   // xyz = unit surface normal, w = dielectric IOR (e.g. 1.333 water, 1.52 glass)
	WoF4 specRadianceFlag; // xyz = unpolarized incident specular source radiance, w = surfaceMode
						   // (0=dielectric, 1=sky)
	WoF4 diffRadiancePad;  // xyz = submerged diffuse substrate radiance, w = specularStrength [0..1]
};
static_assert( sizeof( PolarizedSurfaceInput ) == 64, "PolarizedSurfaceInput must be 64 bytes" );

struct PolarizedUniforms {
	WoU4 dimsAndFlags;	 // x = width, y = height, z = polarizerEnabled, w = reserved
	WoF4 camRightAndPol; // xyz = camera right basis (world), w = polarizerAngleRad
	WoF4 camUpAndExt;	 // xyz = camera up basis (world), w = polarizerMaxTransmittance
	WoF4 sunDirAndMeta;	 // xyz = unit sun direction (world), w = polarizerMinTransmittance
	WoF4 optMeta;		 // x = defaultWaterIor, y = rayleighTurbidityDepol, z = reserved, w = reserved
};
static_assert( sizeof( PolarizedUniforms ) == 80, "PolarizedUniforms must be 80 bytes" );

// Readback diagnostic per pixel (HDR filtered radiance + pre-filter DoP & angle psi)
struct PolarizedPixelResult {
	WoF4 filteredRgbDoP; // xyz = post-polarizer RGB radiance, w = pre-filter DoP [0..1]
	WoF4 preSpecDiffPsi; // x = preSpecLum, y = postSpecLum, z = postDiffLum, w = pre-filter psi (rad)
};
static_assert( sizeof( PolarizedPixelResult ) == 32, "PolarizedPixelResult must be 32 bytes" );

// ============================================================================
// 3. Multi-Bounce Hardware RT Specular/Refractive Chain + ReSTIR Specular
// ============================================================================
// Per-triangle material record indexed by `hit.primitive_id`
struct RtTriangleMaterial {
	WoF4 normalAndType;	  // xyz = unit geometric normal (Z-up), w = WoRtMaterialType
	WoF4 albedoRoughness; // xyz = linear albedo / specular tint, w = roughness
	WoF4 emissiveAndIor;  // xyz = linear emissive radiance, w = refractive IOR
};
static_assert( sizeof( RtTriangleMaterial ) == 48, "RtTriangleMaterial must be 48 bytes" );

// Ultra-compact 16-byte Specular ReSTIR Reservoir (2x lower VRAM & bandwidth!)
struct RtSpecularReservoir {
	uint32_t sampleDirOct;		  // 4B: packed oct32 first-bounce reflection direction
	uint32_t distHalfAndMBounces; // 4B: low 16 = half hitDist (m = cm * 0.01), [16..23]=M, [24..31]=bounces
	uint32_t radRgHalf;			  // 4B: half2(R, G)
	uint32_t radBValidHalf;		  // 4B: half2(B, valid)
};
static_assert( sizeof( RtSpecularReservoir ) == 16, "RtSpecularReservoir must be 16 bytes" );

ORRA_WO_CONST uint32_t kWoRtBouncesMask = 0xFFFFu;
ORRA_WO_CONST uint32_t kWoRtFlagHasPrevCamera = 1u << 29;
ORRA_WO_CONST uint32_t kWoRtFlagHasMotionTex = 1u << 30;
ORRA_WO_CONST uint32_t kWoRtFlagWriteLinear = 1u << 31;

struct RtSpecularPrevCamera {
	WoF4 camPosFov;		// xyz = previous camera world pos (cm), w = previous tanHalfFovY
	WoF4 camForwardAsp; // xyz = previous camera forward (unit), w = previous aspectRatio
	WoF4 camRightPad;	// xyz = previous camera right (unit), w = reserved
	WoF4 camUpPad;		// xyz = previous camera up (unit), w = reserved
};
static_assert( sizeof( RtSpecularPrevCamera ) == 64, "RtSpecularPrevCamera must be 64 bytes" );

struct RtSpecularUniforms {
	WoU4 dimsAndBounces; // x = width, y = height, z = maxBounces | flags (bit 31 = writeLinearOut), w =
						 // frameIndex
	WoF4 camPosFov;		 // xyz = camera world pos (cm), w = tanHalfFovY
	WoF4 camForwardAsp;	 // xyz = camera forward (unit), w = aspectRatio
	WoF4 camRightBias;	 // xyz = camera right (unit), w = rayBiasCm
	WoF4 camUpMaxDist;	 // xyz = camera up (unit), w = maxRayDistCm
	WoF4 restirParams;	 // x = spatialNeighbors, y = spatialRadiusPx, z = temporalMClamp, w = roughCutoff
};
static_assert( sizeof( RtSpecularUniforms ) == 96, "RtSpecularUniforms must be 96 bytes" );

// ============================================================================
// 4. DoF- & Motion-Coupled VRS Classifier Structs
// ============================================================================
struct VrsUniforms {
	WoU4 dimsAndTiles; // x = width, y = height, z = tilesX, w = tilesY
	WoF4 lensParams;   // x = focalLengthMm, y = fStop, z = focusDistCm, w = sensorHeightMm
	WoF4 thresholds;   // x = coc2xPx, y = coc4xPx, z = motion2xPx, w = motion4xPx
};
static_assert( sizeof( VrsUniforms ) == 48, "VrsUniforms must be 48 bytes" );

// Atomic GPU counter block for exact VRS shading work reduction telemetry
struct VrsStats {
	uint32_t tiles1x1;
	uint32_t tiles2x2;
	uint32_t tiles4x4;
	uint32_t totalTiles;
};
static_assert( sizeof( VrsStats ) == 16, "VrsStats must be 16 bytes" );

// ============================================================================
// Shared Exact Physical Equations (CPU & Metal GPU Parity!)
// ============================================================================

inline float woClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float woGlintAlpha( float roughness ) {
	const float r = woClamp( roughness, kWoMinBaseRoughness, 1.0f );
	return r * r;
}

// Exact Dielectric Fresnel s-polarized (R_s) and p-polarized (R_p) power reflectances
// Returns WoF2(R_s, R_p). At Brewster's angle tan(theta_B) = n2/n1 -> R_p == 0 identically!
inline WoF2 woFresnelDielectricSp( float cosThetaI, float n1, float n2 ) {
	const float ci = woClamp( cosThetaI, 0.0f, 1.0f );
	const float sin2I = ( 1.0f - ci * ci ) > 0.0f ? ( 1.0f - ci * ci ) : 0.0f;
	const float eta = n1 / ( n2 > 1e-4f ? n2 : 1.0f );
	const float sin2T = eta * eta * sin2I;
	if ( sin2T >= 1.0f ) {
		return WoF2{ 1.0f, 1.0f }; // Total internal reflection
	}
#ifdef __METAL_VERSION__
	const float ct = sqrt( max( 1.0f - sin2T, 0.0f ) );
#else
	const float ct = std::sqrt( std::max( 1.0f - sin2T, 0.0f ) );
#endif
	const float rsNum = n1 * ci - n2 * ct;
	const float rsDen = n1 * ci + n2 * ct;
	const float rpNum = n2 * ci - n1 * ct;
	const float rpDen = n2 * ci + n1 * ct;
	const float rs = rsDen > 1e-7f ? ( rsNum / rsDen ) : 1.0f;
	const float rp = rpDen > 1e-7f ? ( rpNum / rpDen ) : 1.0f;
	return WoF2{ rs * rs, rp * rp };
}

// Exact Rayleigh Sky Degree of Polarization DoP(gamma) = sin^2(gamma) / (1 + cos^2(gamma))
inline float woRayleighSkyDoP( float cosScatterAngle, float turbidityFactor ) {
	const float c = woClamp( cosScatterAngle, -1.0f, 1.0f );
	const float c2 = c * c;
	const float s2 = 1.0f - c2;
	return woClamp( ( s2 / ( 1.0f + c2 ) ) * turbidityFactor, 0.0f, 1.0f );
}

// Exact Mueller-matrix linear polarizer transmittance (Malus's Law) on normalized (q, u) Stokes state
// q = DoP * cos(2*psi), u = DoP * sin(2*psi)
inline float woApplyLinearPolarizer( float s0, float q, float u, float polAngleRad, float tauMax,
									 float tauMin ) {
#ifdef __METAL_VERSION__
	const float c2 = cos( 2.0f * polAngleRad );
	const float s2 = sin( 2.0f * polAngleRad );
#else
	const float c2 = std::cos( 2.0f * polAngleRad );
	const float s2 = std::sin( 2.0f * polAngleRad );
#endif
	const float avgT = 0.5f * ( tauMax + tauMin );
	const float diffT = 0.5f * ( tauMax - tauMin );
	const float factor = avgT + diffT * ( q * c2 + u * s2 );
	return s0 * ( factor > 0.0f ? factor : 0.0f );
}

// Physical thin-lens Circle-of-Confusion diameter in pixels
inline float woComputeCoCPixels( float depthCm, float focalLengthMm, float fStop, float focusDistCm,
								 float sensorHeightMm, float screenHeightPx ) {
	const float zMm = ( depthCm > 1.0f ? depthCm : 1.0f ) * 10.0f;
	const float focusMm = ( focusDistCm > 1.0f ? focusDistCm : 1.0f ) * 10.0f;
	const float denomFocus = ( focusMm - focalLengthMm ) > 1.0f ? ( focusMm - focalLengthMm ) : 1.0f;
	const float delta = zMm - focusMm;
	const float absDelta = delta < 0.0f ? -delta : delta;
	const float cocMm = ( ( focalLengthMm * focalLengthMm ) / ( fStop * denomFocus ) ) * ( absDelta / zMm );
	return cocMm * ( screenHeightPx / ( sensorHeightMm > 1e-3f ? sensorHeightMm : 24.0f ) );
}

// Exact anisotropic GGX NDF D_ggx(H)
inline float woEvalGgxNdf( WoF3 H, float ax, float ay ) {
	if ( H.z <= 1e-6f ) {
		return 0.0f;
	}
	const float tx = H.x / ax;
	const float ty = H.y / ay;
	const float d = tx * tx + ty * ty + H.z * H.z;
	return 1.0f / ( kWoPi * ax * ay * d * d );
}

// Smith GGX height-correlated masking-shadowing G2(V, L)
inline float woEvalSmithG2( float NdotV, float NdotL, float alpha ) {
	const float a2 = alpha * alpha;
#ifdef __METAL_VERSION__
	const float lv = NdotL * sqrt( NdotV * NdotV * ( 1.0f - a2 ) + a2 );
	const float ll = NdotV * sqrt( NdotL * NdotL * ( 1.0f - a2 ) + a2 );
#else
	const float lv = NdotL * std::sqrt( NdotV * NdotV * ( 1.0f - a2 ) + a2 );
	const float ll = NdotV * std::sqrt( NdotL * NdotL * ( 1.0f - a2 ) + a2 );
#endif
	const float denom = lv + ll;
	return denom > 1e-6f ? ( 2.0f * NdotV * NdotL / denom ) : 0.0f;
}

} // namespace wave_optics
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_WAVE_OPTICS_GLINT_POLARIZED_VRS_H
