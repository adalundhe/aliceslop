#pragma once
#ifndef ORRA_RENDER_VISUALS_HYBRID_REFLECTIONS_H
#define ORRA_RENDER_VISUALS_HYBRID_REFLECTIONS_H

#ifndef ORRA_RENDER_VISUALS_FILM_SURFACE_H
#include "Engine/Render/Visuals/FilmSurface.h"
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace visuals {

#ifdef __METAL_VERSION__
using Float2 = float2;
using Float3 = float3;
using Float4 = float4;
using Float4x4 = float4x4;
using UInt2 = uint2;
using UInt4 = uint4;
#define ORRA_HYBRID_REFL_CONST constant
#define ORRA_HYBRID_REFL_THREAD thread
#else
using Float2 = simd_float2;
using Float3 = simd_float3;
using Float4 = simd_float4;
using Float4x4 = simd_float4x4;
using UInt2 = simd_uint2;
using UInt4 = simd_uint4;
#define ORRA_HYBRID_REFL_CONST inline constexpr
#define ORRA_HYBRID_REFL_THREAD
#endif

ORRA_HYBRID_REFL_CONST float kVisualsPi = 3.14159265358979323846f;
ORRA_HYBRID_REFL_CONST float kVisualsInvPi = 0.31830988618379067154f;

// Reference dielectric water optical constants (per-pixel species IOR from LiquidSpeciesGpu takes precedence).
#ifndef __METAL_VERSION__
ORRA_HYBRID_REFL_CONST float kWaterIor = 1.333f;
ORRA_HYBRID_REFL_CONST float kWaterF0 = 0.020373188f; // ((1.333 - 1) / (1.333 + 1))^2
#endif

// Default feature bitmask for HybridReflectionsUniforms::flags (ALL ON by default!).
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagHardwareRt = 1u << 0;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagWaterFilmOptics = 1u << 1;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagVirtualHitReproj = 1u << 2;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagSvgfAtrous = 1u << 3;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagFullRes = 1u << 4;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagSpeciesOptics = 1u << 5;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagMeniscusTilt = 1u << 6;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagPorosityContrast = 1u << 7;
// A caller may supply the integrated interface and a scene query for
// mixed-material geometry on either ray backend. For a covered sample, store
// filmDirectionScale(area) * N and filmWidthCode(perceptualWidth, code)
// in the normal attachment. Store scene-linear incident RGB * weight and
// code = filmTransferCode(weight) in the wetness attachment. Resolve both
// as RGBA16Float. A dry sample carries only filmDirectionScale(0) * N.
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagSurfaceInput = 1u << 8;
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagSceneQuery = 1u << 9;
// Inspect the current frame's geometric support through the normal composite.
// Never fold a previous frame's confidence into the current one.
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagInspectSupport = 1u << 10;
// Optional previous-frame depth & normal textures bound to hybridReflTemporalResolveKernel for disocclusion checks.
ORRA_HYBRID_REFL_CONST uint32_t kHybridReflFlagHasPrevGBuffer = 1u << 11;

static_assert( ( ( kHybridReflFlagSurfaceInput | kHybridReflFlagSceneQuery | kHybridReflFlagInspectSupport |
				   kHybridReflFlagHasPrevGBuffer ) &
				 ( kHybridReflFlagHardwareRt | kHybridReflFlagWaterFilmOptics |
				   kHybridReflFlagVirtualHitReproj | kHybridReflFlagSvgfAtrous | kHybridReflFlagFullRes |
				   kHybridReflFlagSpeciesOptics | kHybridReflFlagMeniscusTilt |
				   kHybridReflFlagPorosityContrast ) ) == 0u,
			   "Reflection flags must be disjoint" );

// ============================================================================
// Compact 8-Byte Lock-Free Missed-Ray Worklist Item (4x smaller than naive 32B!)
//   - pixelCoordPacked : (traceY << 16) | traceX
//   - reflDirOct32     : snorm16x2 octahedral unit reflection ray (~1e-5 rad)
// ============================================================================
struct MissedRayWorkItem {
	uint32_t pixelCoordPacked;
	uint32_t reflDirOct32;
};
static_assert( sizeof( MissedRayWorkItem ) == 8, "MissedRayWorkItem size mismatch" );

// Per-instance surface/emissive descriptor for Metal Hardware RT hit shading (64 bytes).
struct RtInstanceMaterial {
	Float4 albedoRoughness; // rgb = linear base albedo, a = perceptual roughness
	Float4 emissiveMetal;	// rgb = linear HDR emissive radiance, a = metallic [0..1]
	Float4 normalHintFlags; // xyz = optional fallback normal (0 if use geometric), w = flags
	Float4 reserved;
};
static_assert( sizeof( RtInstanceMaterial ) == 64, "RtInstanceMaterial size mismatch" );

// Indirect compute dispatch arguments matching MTLDispatchThreadgroupsIndirectArguments (12 bytes + pad).
struct HybridRtIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t activeRayCount;
};
static_assert( sizeof( HybridRtIndirectArgs ) == 16, "HybridRtIndirectArgs size mismatch" );

// GPU-written reflection telemetry counters (32 bytes, read back for diagnostics/tests).
struct HybridReflectionStats {
	uint32_t missedRayCount;
	uint32_t ssrHitCount;
	uint32_t rtHitCount;
	uint32_t rtMissSkyCount;
	uint32_t worklistOverflowCount;
	uint32_t activeReflectivePixels;
	uint32_t movingHitCount;
	uint32_t paneHitCount;
};
static_assert( sizeof( HybridReflectionStats ) == 32, "HybridReflectionStats size mismatch" );

// Rectangular tile/stripe window in trace-pixel coordinates for deterministic zero-drop draining (16 bytes).
struct HybridStripeWindow {
	uint32_t originX;
	uint32_t originY;
	uint32_t width;
	uint32_t height;
};
static_assert( sizeof( HybridStripeWindow ) == 16, "HybridStripeWindow size mismatch" );

// Per-stripe worklist write cursor reset between stripes while preserving cumulative frame stats (16 bytes).
struct HybridStripeCursor {
	uint32_t stripeMissedCount;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( HybridStripeCursor ) == 16, "HybridStripeCursor size mismatch" );

// ============================================================================
// Unified Hybrid Reflections Uniforms (480 bytes, 16-byte aligned)
// ============================================================================
struct HybridReflectionsUniforms {
	Float4x4 viewProj;
	Float4x4 invViewProj;
	Float4x4 prevViewProj;
	Float4x4 invPrevViewProj;

	Float4 cameraPosTime;			// xyz = camera world pos (cm), w = rain/world time (s)
	Float4 viewportFullTrace;		// xy = full res (W, H), zw = trace res (traceW, traceH)
	Float4 skyZenithRain;			// rgb = zenith radiance, w = rain ripple intensity [0..1]
	Float4 skyHorizonExp;			// rgb = horizon radiance, w = irradiance exposure scale
	Float4 irradianceOriginInvSpan; // xyz = 3D irradiance volume min corner (cm), w = 1/span (cm^-1)
	Float4 keyLightDirIntensity;	// xyz = unit key light direction, w = intensity
	Float4 keyLightColorAmbient;	// rgb = key light linear color, w = ambient fill
	Float4 waterAbsorptionDepth;	// rgb = Beer-Lambert sigma_a (m^-1), w = default puddle depth (cm)

	float nearPlaneCm;
	float farPlaneCm;
	float roughnessCutoff;
	float wetnessFloor;

	float thicknessCm;
	float maxRayDistCm;
	float rtMinDistCm;
	float ssrConfidenceThreshold;

	float temporalWeight;
	float svgfSigmaDepth;
	float svgfSigmaNormal;
	float svgfSigmaLuminance;

	uint32_t hiZMipCount;
	uint32_t maxSsrSteps;
	uint32_t maxMissedRays;
	uint32_t rtMaterialCount;

	uint32_t frameIndex;
	uint32_t historyValid;
	uint32_t flags;		   // Bitmask of kHybridReflFlag*
	uint32_t atrousStepPx; // Current A-Trous stride in trace pixels (1, 2, 4)

	uint32_t speciesCount; // Number of entries in bound liquidSpecies buffer (default 14u)
	float liquidFilmRoughness;
	float temperatureC;
	float relativeHumidity;
};
static_assert( sizeof( HybridReflectionsUniforms ) == 480, "HybridReflectionsUniforms size mismatch" );

// ============================================================================
// Shared CPU/Metal Multi-Species Liquid Film Reflection Optics
// ============================================================================
struct LiquidFilmOpticsResult {
	Float3 fresnelRgb;		  // Dielectric Fresnel F(ior, theta) or Airy thin-film oil sheen [0..1]^3
	Float3 interfaceTransRgb; // (1 - fresnelRgb) [0..1]^3
	Float3 beerTransRgb;	  // Snell-refracted two-way Beer-Lambert transmittance exp(-sigma_a * pathM)
	Float3 totalTransmitRgb;  // interfaceTransRgb * beerTransRgb (fresnelRgb + totalTransmitRgb <= 1.0)
	float effRoughness;		  // Species-aware film surface roughness
	float f0Normal;			  // Exact dielectric normal-incidence F0(ior) = ((n-1)/(n+1))^2
	float capillaryDamping;	  // Viscosity-damped capillary ripple amplitude multiplier in [0.01..1]
	float effectiveIor;		  // Effective refractive index of liquid species at current age
};

inline float hybridReflFresnelF0FromIor( float ior ) {
	const float n = ( ior > 1.0f ) ? ior : 1.0f;
	const float r0 = ( n - 1.0f ) / ( n + 1.0f );
	return r0 * r0;
}

// Navier-Stokes viscous capillary-wave damping factor relative to 20 C fresh water (nu_w = 1.004e-6 m^2/s).
inline float
hybridReflCapillaryDamping( ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
							float gelFrac01, float tempC ) {
	using namespace engine::color::optics::optics_detail;
	const float muEff = engine::physics::thermo::evalEffectiveViscosityPaS( sp, 10.0f, gelFrac01, tempC );
	const float nu = muEff / oMax( sp.densityKgM3, 100.0f );
	const float viscRatio = oMax( nu / 1.004e-6f, 0.1f );
	const float tensionScale = oSqrt( oClamp( sp.surfaceTensionNm / 0.07274f, 0.2f, 2.0f ) );
	return oClamp( tensionScale / ( 1.0f + 0.35f * oMax( viscRatio - 1.0f, 0.0f ) ), 0.01f, 1.0f );
}

// Young contact-angle & surface-tension-coupled meniscus normal slope gain.
inline float
hybridReflMeniscusTiltGain( ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp ) {
	using namespace engine::color::optics::optics_detail;
	const float contactRad = oClamp( sp.contactAngleAdvDeg, 0.0f, 180.0f ) * ( kVisualsPi / 180.0f );
	const float contactCos = oCos( contactRad );
	const float tensionScale = oClamp( oSqrt( oMax( sp.surfaceTensionNm, 1e-4f ) / 0.07274f ), 0.35f, 1.5f );
	return 0.32f * contactCos * tensionScale;
}

// Reuse the direct-light interface width. Wetness is the subpixel fraction
// covered by film. A resolved liquid interface can be rougher than a polished base.
inline float hybridFilmRoughness( float baseRoughness, float wetness, float depthCm,
								  ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
								  ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::SpeciesAgeOptics& age,
								  float liquidWidth ) {
	using namespace engine::color::optics::optics_detail;
	if ( wetness <= 0.f || depthCm <= 0.f )
		return baseRoughness;
	const bool thin = ( ( sp.flags & engine::physics::thermo::kLiquidFlagThinFilmIridescent ) != 0u ) &&
					  sp.thinFilmMaxNm > 1.f;
	const float top = filmSurfaceRoughness( oSaturate( age.crustRoughness ), oSaturate( liquidWidth ),
											depthCm * 10.f, thin, 0.f );
	return wetness >= 1.f ? top : oMix( baseRoughness, top, wetness );
}

// Evaluates per-species reflection Fresnel / Airy thin-film oil sheen, Beer-Lambert transmission,
// roughness collapse & viscous capillary damping identically on CPU (C++20) and GPU (Metal 3.1).
inline LiquidFilmOpticsResult evaluateLiquidSpeciesFilmOpticsFromAgeOpt(
	float cosThetaI, float baseRoughness, float wetness, float filmDepthCm,
	ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
	ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::SpeciesAgeOptics& ageOpt, float tempC,
	float liquidWidth
#ifndef __METAL_VERSION__
	= kAaaLiquidFilmRoughness
#endif
) {
	using namespace engine::color::optics;
	using namespace engine::color::optics::optics_detail;

	LiquidFilmOpticsResult out{};
	const float w = oSaturate( wetness );
	const float cosI = oClamp( cosThetaI, 0.0f, 1.0f );

	const float nEff = oMax( ageOpt.effectiveIor, 1.001f );
	out.effectiveIor = nEff;
	out.f0Normal = hybridReflFresnelF0FromIor( nEff );
	out.capillaryDamping = hybridReflCapillaryDamping( sp, ageOpt.gelFrac01, tempC );

	const bool isIridescent = ( ( sp.flags & engine::physics::thermo::kLiquidFlagThinFilmIridescent ) != 0u ) &&
							  ( sp.thinFilmMaxNm > 1.0f );
	Float3 rawFresnel;
	if ( isIridescent ) {
		const float rawNm = oMax( filmDepthCm, 0.0f ) * 1.0e7f;
		const float filmNm = ( rawNm <= sp.thinFilmMaxNm * 1.5f ) ? oClamp( rawNm, 60.0f, sp.thinFilmMaxNm )
																  : ( 0.62f * sp.thinFilmMaxNm );
		const float underIor =
			( ( sp.flags & engine::physics::thermo::kLiquidFlagHydrophobicOil ) != 0u ) ? 1.333f : 1.50f;
		rawFresnel = evalAiryThinFilmRgb( cosI, filmNm, 1.0f, nEff, underIor, 0.0f );
	} else {
		const float rScalar = fresnelDielectricScalar( cosI, 1.0f, nEff );
		rawFresnel = Float3{ rScalar, rScalar, rScalar };
	}

	out.fresnelRgb = Float3{ rawFresnel.x * w, rawFresnel.y * w, rawFresnel.z * w };
	out.interfaceTransRgb = Float3{ oSaturate( 1.0f - out.fresnelRgb.x ), oSaturate( 1.0f - out.fresnelRgb.y ),
									oSaturate( 1.0f - out.fresnelRgb.z ) };

	const float depthM = oMax( filmDepthCm * 0.01f, 0.0f ) * w;
	out.beerTransRgb = evalTwoWayFilmTransmittance( ageOpt.sigmaAMPerM, depthM, cosI, cosI, nEff );
	out.totalTransmitRgb =
		Float3{ out.interfaceTransRgb.x * out.beerTransRgb.x, out.interfaceTransRgb.y * out.beerTransRgb.y,
				out.interfaceTransRgb.z * out.beerTransRgb.z };

	out.effRoughness = hybridFilmRoughness( baseRoughness, w, filmDepthCm, sp, ageOpt, liquidWidth );
	return out;
}

inline LiquidFilmOpticsResult
evaluateLiquidSpeciesFilmOptics( float cosThetaI, float baseRoughness, float wetness, float filmDepthCm,
								 ORRA_HYBRID_REFL_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
								 float ageSec, float tempC, float rh01,
								 float liquidWidth
#ifndef __METAL_VERSION__
								 = kAaaLiquidFilmRoughness
#endif
) {
	using namespace engine::color::optics::optics_detail;
	const float w = oSaturate( wetness );
	const engine::physics::thermo::SpeciesAgeOptics ageOpt =
		engine::physics::thermo::evalSpeciesAgeOptics( sp, oMax( ageSec, 0.0f ), tempC, oSaturate( rh01 ), w );
	return evaluateLiquidSpeciesFilmOpticsFromAgeOpt( cosThetaI, baseRoughness, w, filmDepthCm, sp, ageOpt,
													  tempC, liquidWidth );
}

#undef ORRA_HYBRID_REFL_CONST
#undef ORRA_HYBRID_REFL_THREAD

} // namespace visuals
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_VISUALS_HYBRID_REFLECTIONS_H
