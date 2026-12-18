#pragma once
#ifndef ORRA_RENDER_VISUALS_AAA_SHADING_MODELS_H
#define ORRA_RENDER_VISUALS_AAA_SHADING_MODELS_H

#ifndef ORRA_RENDER_VISUALS_FILM_SURFACE_H
#include "Engine/Render/Visuals/FilmSurface.h"
#endif
#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif
#if !defined( __METAL_VERSION__ ) && !defined( ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED )
#include "Engine/Render/PBR/ParallaxRelief.h"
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace visuals {

#ifdef __METAL_VERSION__
using AaaFloat2 = float2;
using AaaFloat3 = float3;
using AaaFloat4 = float4;
using AaaFloat4x4 = float4x4;
using AaaUInt4 = uint4;
#define ORRA_AAA_CONST constant
#else
using AaaFloat2 = simd_float2;
using AaaFloat3 = simd_float3;
using AaaFloat4 = simd_float4;
using AaaFloat4x4 = simd_float4x4;
using AaaUInt4 = simd_uint4;
#define ORRA_AAA_CONST inline constexpr
#endif

ORRA_AAA_CONST float kAaaPi = 3.14159265358979323846f;
ORRA_AAA_CONST float kAaaTwoPi = 6.28318530717958647692f;
ORRA_AAA_CONST float kAaaInvPi = 0.31830988618379067154f;

// Unified default-enabled AAA material lobe flags (all lobes active by default!).
ORRA_AAA_CONST uint32_t kAaaLobeBasePbr = 1u << 0;
ORRA_AAA_CONST uint32_t kAaaLobeAnisotropic = 1u << 1;
ORRA_AAA_CONST uint32_t kAaaLobeSubsurface = 1u << 2;
ORRA_AAA_CONST uint32_t kAaaLobeMarschnerHair = 1u << 3;
ORRA_AAA_CONST uint32_t kAaaLobeThinFilm = 1u << 4;
ORRA_AAA_CONST uint32_t kAaaLobeClearcoat = 1u << 5;
ORRA_AAA_CONST uint32_t kAaaLobeFabricSheen = 1u << 6;
ORRA_AAA_CONST uint32_t kAaaLobeKullaContyMs = 1u << 7;
ORRA_AAA_CONST uint32_t kAaaLobeLiquidFilm = 1u << 8;
ORRA_AAA_CONST uint32_t kAaaLobeDecayCoupling = 1u << 9;
ORRA_AAA_CONST uint32_t kAaaLobeAllDefault =
	kAaaLobeBasePbr | kAaaLobeAnisotropic | kAaaLobeSubsurface | kAaaLobeMarschnerHair | kAaaLobeThinFilm |
	kAaaLobeClearcoat | kAaaLobeFabricSheen | kAaaLobeKullaContyMs | kAaaLobeLiquidFilm | kAaaLobeDecayCoupling;

// ============================================================================
// Unified AAA Shading Uniforms (224 bytes, 16-byte aligned)
// ============================================================================
struct AaaShadingUniforms {
	AaaFloat4x4 invViewProj;

	AaaFloat4 cameraPosNearCm;		// xyz = camera world pos (cm), w = near plane (cm)
	AaaFloat4 keyLightDirIntensity; // xyz = unit key light direction, w = key intensity
	AaaFloat4 keyLightColorAmbient; // rgb = linear key light color, w = ambient irradiance
	AaaFloat4 sssMeanFreePathMm;	// rgb = Burley SSS mean free path (mm), w = SSS depth edge (cm)
	AaaFloat4 skinSpecularParams;	// x = skin F0 (0.028), y = sebum weight (0.15), z = sebum rough scale, w =
									// sss world scale
	AaaFloat4
		hairDefaultParams; // x = hair IOR (1.55), y = cuticle shift rad, z = glint weight, w = absorption scale
	AaaFloat4
		thinFilmDefaults;	 // x = default IOR (1.5), y = min nm, z = max nm, w = default clearcoat IOR (1.5)
	AaaFloat4 viewportFocal; // xy = (W, H), z = focal length in pixels, w = far plane (cm)

	uint32_t enabledLobeMask; // Default kAaaLobeAllDefault (all AAA lobes active!)
	uint32_t sssTapRadius;	  // Half-width tap count for separable Burley SSS (default 7 -> 15 taps)
	float sssMinMask;		  // Minimum SSS mask threshold for tile early-out
	float exposure;			  // Linear exposure multiplier

	uint32_t speciesCount;		 // Bound LiquidSpeciesGpu table entry count at buffer(1) (default 14)
	float liquidFilmRoughness;	 // Registered perceptual width on optically smooth free water.
	float liquidMotionRoughness; // Additional RMS roughness reached at liquidMotionSpeedMps tangential flow.
	float liquidMotionSpeedMps;	 // Reference tangential flow speed (m/s) for flow-driven liquid roughness.
};
static_assert( sizeof( AaaShadingUniforms ) == 224, "AaaShadingUniforms size mismatch" );

// ============================================================================
// Direct BRDF Evaluation Probe Input/Output (for GPU White-Furnace & Parity Tests)
// ============================================================================
struct AaaBrdfEvalInput {
	AaaFloat4 baseColorMetal; // rgb = base color, a = metallic
	AaaFloat4 normalRough;	  // xyz = N, w = perceptual roughness
	AaaFloat4 tangentAniso;	  // xyz = T (or hair strand tangent), w = anisotropy [-1..1]
	AaaFloat4 viewThinFilm;	  // xyz = V, w = thin-film thickness d_nm (nm, 0 = off)
	AaaFloat4 lightThinIor;	  // xyz = L, w = thin-film IOR (e.g. 1.33..2.2)
	AaaFloat4 coatSheen;	  // x = clearcoat, y = clearcoatRough, z = sheen, w = sheenRough
	AaaUInt4 flagsAux;		  // x = lobe flags, y = packed float bits of liquid flow speed (m/s, 0 = still), z/w = reserved
};
static_assert( sizeof( AaaBrdfEvalInput ) == 112, "AaaBrdfEvalInput size mismatch" );

// Modulates static liquid film roughness with tangential flow-driven RMS roughness.
// Guaranteed exact no-op when surfaceFlowSpeedMps <= 0, motionRoughness <= 0, or refSpeedMps <= 0.
inline float evalLiquidFlowRoughness( float staticFilmRoughness, float surfaceFlowSpeedMps,
									  float motionRoughness, float refSpeedMps ) {
	const float baseR =
		( staticFilmRoughness < 0.0f ) ? 0.0f : ( ( staticFilmRoughness > 1.0f ) ? 1.0f : staticFilmRoughness );
	if ( surfaceFlowSpeedMps <= 0.0f || motionRoughness <= 0.0f || refSpeedMps <= 1e-6f ) {
		return baseR;
	}
	const float ratio = surfaceFlowSpeedMps / refSpeedMps;
	const float clampedRatio = ( ratio > 1.0f ) ? 1.0f : ratio;
	const float addR = ( ( motionRoughness > 1.0f ) ? 1.0f : motionRoughness ) * clampedRatio;
#ifdef __METAL_VERSION__
	const float combined = sqrt( baseR * baseR + addR * addR );
#else
	const float combined = std::sqrt( baseR * baseR + addR * addR );
#endif
	return ( combined > 1.0f ) ? 1.0f : combined;
}

#ifndef __METAL_VERSION__
inline uint32_t packAaaLiquidFlowSpeedBits( float speedMps ) noexcept {
	if ( !std::isfinite( speedMps ) || speedMps <= 0.0f ) {
		return 0u;
	}
	uint32_t bits = 0u;
	std::memcpy( &bits, &speedMps, sizeof( bits ) );
	return bits;
}
#endif

struct AaaBrdfEvalOutput {
	AaaFloat4 diffuseSpecSum; // rgb = total f(V, L) * cos(thetaL), a = NdotL (0 if perforated)
	AaaFloat4 specularOnly;	  // rgb = specular / thin-film / hair / liquid coat reflectance, a = energy/alpha
};
static_assert( sizeof( AaaBrdfEvalOutput ) == 32, "AaaBrdfEvalOutput size mismatch" );

// Exact 96-byte (6 x 16 B) per-surface liquid film, Kubelka-Munk stain & physical decay state.
struct AaaSurfaceLiquidDecayState {
	// Block 0 (0..15): Liquid species identity, free film depth, pore saturation & stain load
	uint32_t speciesId;
	float filmThicknessMm;
	float poreSaturation01;
	float stainConc01;

	// Block 1 (16..31): Substrate porosity, liquid age, meniscus grazing rim & temperature
	float porosity01;
	float liquidAgeSec;
	float meniscusEdge01;
	float tempC;

	// Block 2 (32..47): Decay albedo tint RGB & coverage blend [0..1]
	AaaFloat4 decayAlbedoBlend;

	// Block 3 (48..63): Decay micro-BRDF deltas, crevice cavity AO & alpha-perforation mask
	float decayRoughDelta;
	float decayMetalDelta;
	float decayCavityAo;
	float decayPerforation01;

	// Block 4 (64..79): Decay thin-film interference, crystal micro-glint & ambient humidity
	float decayThinFilmNm;
	float decayThinFilmIor;
	float decayGlintBoost;
	float relativeHumidity01;

	// Block 5 (80..95): xyz = linear HDR emissive (ember/bioluminescence), w = alpha-cutout threshold
	AaaFloat4 decayEmissiveFlags;
};
static_assert( sizeof( AaaSurfaceLiquidDecayState ) == 96, "AaaSurfaceLiquidDecayState must be 96 bytes" );

inline AaaSurfaceLiquidDecayState makeNeutralAaaLiquidDecayState() {
	AaaSurfaceLiquidDecayState s{};
	s.speciesId = engine::physics::thermo::kLiquidSpeciesFreshWater;
	s.filmThicknessMm = 0.0f;
	s.poreSaturation01 = 0.0f;
	s.stainConc01 = 0.0f;
	s.porosity01 = 0.5f;
	s.liquidAgeSec = 0.0f;
	s.meniscusEdge01 = 0.0f;
	s.tempC = 20.0f;
	s.decayAlbedoBlend = AaaFloat4{ 1.0f, 1.0f, 1.0f, 0.0f };
	s.decayRoughDelta = 0.0f;
	s.decayMetalDelta = 0.0f;
	s.decayCavityAo = 1.0f;
	s.decayPerforation01 = 0.0f;
	s.decayThinFilmNm = 0.0f;
	s.decayThinFilmIor = 1.5f;
	s.decayGlintBoost = 0.0f;
	s.relativeHumidity01 = 0.55f;
	s.decayEmissiveFlags = AaaFloat4{ 0.0f, 0.0f, 0.0f, 0.5f };
	return s;
}

#ifdef ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
inline AaaSurfaceLiquidDecayState
makeAaaLiquidDecayStateFromEval( engine::physics::deformation::multiscale::DecayDeformationEval ev,
								 uint32_t speciesId = engine::physics::thermo::kLiquidSpeciesFreshWater,
								 float filmThicknessMm = 0.0f, float poreSaturation01 = 0.0f,
								 float stainConc01 = 0.0f, float porosity01 = 0.5f, float liquidAgeSec = 0.0f,
								 float meniscusEdge01 = 0.0f ) {
	AaaSurfaceLiquidDecayState s = makeNeutralAaaLiquidDecayState();
	s.speciesId = speciesId;
	s.filmThicknessMm = filmThicknessMm;
	s.poreSaturation01 = poreSaturation01;
	s.stainConc01 = stainConc01;
	s.porosity01 = porosity01;
	s.liquidAgeSec = liquidAgeSec;
	s.meniscusEdge01 = meniscusEdge01;
	s.decayAlbedoBlend = AaaFloat4{ ev.albedoTintR, ev.albedoTintG, ev.albedoTintB, ev.albedoBlend01 };
	s.decayRoughDelta = ev.roughnessDelta;
	s.decayMetalDelta = ev.metallicDelta;
	s.decayCavityAo = engine::physics::deformation::multiscale::decayEvalCavityAo( ev );
	s.decayPerforation01 = engine::physics::deformation::multiscale::decayEvalPerforationCutout( ev );
	s.decayThinFilmNm = ev.thinFilmNm;
	s.decayThinFilmIor = ev.thinFilmIor;
	s.decayGlintBoost = engine::physics::deformation::multiscale::decayEvalSpecularGlint( ev );
	s.decayEmissiveFlags = AaaFloat4{ ev.emissiveR, ev.emissiveG, ev.emissiveB, 0.5f };
	return s;
}
#endif

#undef ORRA_AAA_CONST

} // namespace visuals
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_VISUALS_AAA_SHADING_MODELS_H
