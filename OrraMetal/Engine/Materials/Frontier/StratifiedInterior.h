#pragma once
#ifndef ORRA_ENGINE_MATERIALS_FRONTIER_STRATIFIED_INTERIOR_H
#define ORRA_ENGINE_MATERIALS_FRONTIER_STRATIFIED_INTERIOR_H
// 3D Volumetric Interior Stratigraphy for Fracture, Cuts & Scratches
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Defines up to 4 core-to-surface physical strata per material archetype in an
// exact 128-byte (single Apple Silicon cache-line) StratifiedMaterialProfile:
//   - Masonry Wall: Chipped Limewash (0-2 mm) -> Weathered Mortar (2-12 mm) ->
//                   Porous Brick (12-80 mm) -> Dry Inner Brick Core (>80 mm)
//   - Rusted Iron:  Oxidized Rust Skin (0-0.4 mm) -> Bright Forged Steel Core
//   - Charred Wood: Charred Bark (0-8 mm) -> Wet Sapwood (8-35 mm) ->
//                   Golden Heartwood Core (>35 mm)
//
// Evaluates exact 3D layered Washburn capillary moisture diffusion (erfc Boltzmann
// similarity solution) + internal optical BRDF (albedo, roughness, F0, metallic)
// and mechanical/acoustic properties (fracture toughness G_c, acoustic impedance Z).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_SI_THREAD thread
#define ORRA_SI_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_SI_THREAD
#define ORRA_SI_CONST inline constexpr
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif
#ifndef ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h"
#endif

namespace engine {
namespace materials {
namespace frontier {

#ifdef __METAL_VERSION__
using SiVec3 = metal::float3;
using SiVec4 = metal::float4;
#else
using SiVec3 = simd_float3;
using SiVec4 = simd_float4;
#endif

ORRA_SI_CONST uint32_t kMaxInteriorStrata = 4u;
ORRA_SI_CONST float kMaxStratumPorosity = 0.65f;
ORRA_SI_CONST float kInvalidStratifiedStratumIndex = -1.0f;

// Single depth stratum within a 3D volumetric material archetype (28 bytes, zero padding).
struct MaterialStratum {
	float maxDepthMm;			  // Outer-to-inner depth boundary in mm
	uint32_t albedoRoughUnorm8;	  // u8x4: [0..2]=linear albedo RGB, [3]=dry roughness
	uint32_t f0MetalPorosUnorm8;  // u8x4: [0]=F0 [0..1], [1]=metallic [0..1], [2]=porosity/0.65, [3]=wetDarken
	float sorptivityMmRootS;	  // Washburn capillary sorptivity S (mm / sqrt(s))
	float fractureToughnessJm2;	  // Mode-I fracture energy G_c (J/m^2)
	float acousticImpedanceMRayl; // Acoustic impedance Z = rho*c (10^6 Pa*s/m)
	float transitionWidthMm;	  // Smooth organic transition band width (mm)
};
static_assert( sizeof( MaterialStratum ) == 28, "MaterialStratum must be 28 bytes" );

// Core-to-surface 3D stratigraphic profile (EXACTLY 128 bytes = 1 Apple Silicon cache line!).
struct StratifiedMaterialProfile {
	uint32_t profileId;
	uint32_t stratumCount;		  // 1..4
	float boundaryNoiseAmpMm;	  // 3D spatial jitter amplitude for organic fracture seams (mm)
	float boundaryNoiseFreqInvMm; // 3D spatial frequency for seam roughness (1/mm)
	MaterialStratum strata[kMaxInteriorStrata];
};
static_assert( sizeof( StratifiedMaterialProfile ) == 128,
			   "StratifiedMaterialProfile must be <= 128 bytes (exact 128 B cache line)" );

// Query sample for fracture plane / sword scratch / 3D interior point (32 bytes).
struct StratifiedSampleInput {
	SiVec4 posAndDepthMm;	 // xyz=3D object/world sample pos (mm), w=depthMm from original exterior
	SiVec4 exposureRainProf; // x=exposureTimeS, y=rainFlux, z=as/cast(profileIndex), w=scratchExtraDepthMm
};
static_assert( sizeof( StratifiedSampleInput ) == 32, "StratifiedSampleInput must be 32 bytes" );

// Evaluated internal optical BRDF + mechanical/acoustic + moisture state (48 bytes).
struct StratifiedInteriorEval {
	SiVec4 albedoAndRoughness; // rgb=wet-adjusted linear albedo, w=wet-adjusted roughness
	SiVec4 f0MetalSatStratum;  // x=F0, y=metallic01, z=washburnSaturation01, w=dominantStratumIndex
	SiVec4 mechAcousticParams; // x=fractureToughnessJm2, y=acousticImpedanceMRayl, z=porosity01,
							   // w=effectiveDepthMm
};
static_assert( sizeof( StratifiedInteriorEval ) == 48, "StratifiedInteriorEval must be 48 bytes" );

// GPU batch uniform block (32 bytes).
struct StratifiedBatchParams {
	uint32_t sampleCount;
	uint32_t profileCount;
	float rainHalfSaturation;
	float wetRoughnessFloor;
	float wetRoughnessScale;
	float moistureImpedanceGain;
	float pad0;
	float pad1;
};
static_assert( sizeof( StratifiedBatchParams ) == 32, "StratifiedBatchParams must be 32 bytes" );

namespace stratified_detail {

inline float siAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float siMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float siMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float siClamp( float x, float lo, float hi ) {
	return siMin( hi, siMax( lo, x ) );
}

inline float siSaturate( float x ) {
	return siClamp( x, 0.f, 1.f );
}

inline float siFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

inline float siSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( siMax( 0.f, x ) );
#else
	return std::sqrt( siMax( 0.f, x ) );
#endif
}

inline float siExp( float x ) {
#ifdef __METAL_VERSION__
	return metal::exp( siClamp( x, -80.f, 80.f ) );
#else
	return std::exp( siClamp( x, -80.f, 80.f ) );
#endif
}

inline float siCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline float siMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float siSmoothstep( float lo, float hi, float x ) {
	const float d = hi - lo;
	if ( siAbs( d ) < 1.e-12f )
		return x >= hi ? 1.f : 0.f;
	const float t = siSaturate( ( x - lo ) / d );
	return t * t * ( 3.f - 2.f * t );
}

inline float siUnpackU8( uint32_t packed, uint32_t byteIdx ) {
	return static_cast<float>( ( packed >> ( byteIdx * 8u ) ) & 0xFFu ) * ( 1.f / 255.f );
}

inline uint32_t siPackU8x4( float a, float b, float c, float d ) {
	const uint32_t b0 = static_cast<uint32_t>( siSaturate( a ) * 255.f + 0.5f );
	const uint32_t b1 = static_cast<uint32_t>( siSaturate( b ) * 255.f + 0.5f );
	const uint32_t b2 = static_cast<uint32_t>( siSaturate( c ) * 255.f + 0.5f );
	const uint32_t b3 = static_cast<uint32_t>( siSaturate( d ) * 255.f + 0.5f );
	return b0 | ( b1 << 8u ) | ( b2 << 16u ) | ( b3 << 24u );
}

inline uint32_t siHash3i( int32_t ix, int32_t iy, int32_t iz, uint32_t seed ) {
	uint32_t h = static_cast<uint32_t>( ix ) * 0x9e3779b1u ^ static_cast<uint32_t>( iy ) * 0x85ebca77u ^
				 static_cast<uint32_t>( iz ) * 0xc2b2ae3du ^ ( seed * 0x27d4eb2fu );
	h = ( h ^ ( h >> 16u ) ) * 0x7feb352du;
	h = ( h ^ ( h >> 15u ) ) * 0x846ca68bu;
	return h ^ ( h >> 16u );
}

inline float siHashFloat( uint32_t h ) {
	return static_cast<float>( h >> 8u ) * ( 1.f / 16777216.f );
}

// Smooth 3D value noise in [-1, 1] for irregular organic strata seams on fractures.
inline float siNoise3D( float x, float y, float z, uint32_t seed ) {
	const float fx = siFloor( x );
	const float fy = siFloor( y );
	const float fz = siFloor( z );
	const int32_t ix = static_cast<int32_t>( fx );
	const int32_t iy = static_cast<int32_t>( fy );
	const int32_t iz = static_cast<int32_t>( fz );
	const float tx = x - fx;
	const float ty = y - fy;
	const float tz = z - fz;
	const float ux = tx * tx * ( 3.f - 2.f * tx );
	const float uy = ty * ty * ( 3.f - 2.f * ty );
	const float uz = tz * tz * ( 3.f - 2.f * tz );

	const float c000 = siHashFloat( siHash3i( ix, iy, iz, seed ) );
	const float c100 = siHashFloat( siHash3i( ix + 1, iy, iz, seed ) );
	const float c010 = siHashFloat( siHash3i( ix, iy + 1, iz, seed ) );
	const float c110 = siHashFloat( siHash3i( ix + 1, iy + 1, iz, seed ) );
	const float c001 = siHashFloat( siHash3i( ix, iy, iz + 1, seed ) );
	const float c101 = siHashFloat( siHash3i( ix + 1, iy, iz + 1, seed ) );
	const float c011 = siHashFloat( siHash3i( ix, iy + 1, iz + 1, seed ) );
	const float c111 = siHashFloat( siHash3i( ix + 1, iy + 1, iz + 1, seed ) );

	const float x00 = siMix( c000, c100, ux );
	const float x10 = siMix( c010, c110, ux );
	const float x01 = siMix( c001, c101, ux );
	const float x11 = siMix( c011, c111, ux );
	const float y0 = siMix( x00, x10, uy );
	const float y1 = siMix( x01, x11, uy );
	return siMix( y0, y1, uz ) * 2.f - 1.f;
}

// Abramowitz & Stegun 7.1.26 complementary error function erfc(x) for x >= 0 (max error < 1.5e-7).
inline float siErfcPos( float x ) {
	if ( x <= 0.f )
		return 1.f;
	if ( x >= 6.f )
		return 0.f;
	const float t = 1.f / ( 1.f + 0.3275911f * x );
	const float poly =
		t * ( 0.254829592f +
			  t * ( -0.284496736f + t * ( 1.421413741f + t * ( -1.453152027f + t * 1.061405429f ) ) ) );
	return siClamp( poly * siExp( -x * x ), 0.f, 1.f );
}

} // namespace stratified_detail

// Explicit invalid-profile marker output (zero silent fallback to profile 0).
inline StratifiedInteriorEval makeInvalidStratifiedInteriorEval() {
	StratifiedInteriorEval out{};
	out.albedoAndRoughness = SiVec4{ 0.f, 0.f, 0.f, 0.f };
	out.f0MetalSatStratum = SiVec4{ 0.f, 0.f, 0.f, kInvalidStratifiedStratumIndex };
	out.mechAcousticParams = SiVec4{ 0.f, 0.f, 0.f, -1.f };
	return out;
}

inline bool isStratifiedInteriorEvalValid( const StratifiedInteriorEval eval ) {
	return eval.f0MetalSatStratum.w >= 0.f;
}

inline bool resolveStratifiedProfileIndex( float rawProfileFloat, uint32_t profileCount,
										   ORRA_SI_THREAD uint32_t& outIdx ) {
#ifdef __METAL_VERSION__
	const bool finite = metal::isfinite( rawProfileFloat );
#else
	const bool finite = std::isfinite( rawProfileFloat );
#endif
	if ( !finite || rawProfileFloat < 0.f || profileCount == 0u ) {
		return false;
	}
	if ( rawProfileFloat >= static_cast<float>( profileCount ) ) {
		return false;
	}
	const uint32_t idx = static_cast<uint32_t>( rawProfileFloat );
	if ( idx >= profileCount ) {
		return false;
	}
	outIdx = idx;
	return true;
}

// ============================================================================
// Exact 3D Stratified Interior + Washburn Inward Moisture Diffusion Evaluator
// ============================================================================
inline StratifiedInteriorEval evaluateStratifiedInterior( const StratifiedMaterialProfile profile, SiVec3 posMm,
														  float depthMm, float exposureTimeS, float rainFlux,
														  float rainHalfSaturation = 0.08f,
														  float wetRoughnessFloor = 0.06f,
														  float wetRoughnessScale = 0.45f,
														  float moistureImpedanceGain = 0.12f ) {
	using namespace stratified_detail;

	const uint32_t count =
		profile.stratumCount > 0u
			? ( profile.stratumCount <= kMaxInteriorStrata ? profile.stratumCount : kMaxInteriorStrata )
			: 1u;
	const float d = siMax( 0.f, depthMm );

	// 1. Compute 3D organically perturbed boundary depths while preserving strict ordering.
	float bounds[kMaxInteriorStrata];
	float prevBound = 0.f;
	for ( uint32_t i = 0u; i < count; ++i ) {
		float b = profile.strata[i].maxDepthMm;
		if ( i + 1u < count && profile.boundaryNoiseAmpMm > 0.f && profile.boundaryNoiseFreqInvMm > 0.f ) {
			const float n3 =
				siNoise3D( posMm.x * profile.boundaryNoiseFreqInvMm, posMm.y * profile.boundaryNoiseFreqInvMm,
						   posMm.z * profile.boundaryNoiseFreqInvMm, profile.profileId + i * 31u );
			const float maxJitter = 0.35f * siMax( 0.f, b - prevBound );
			b += siClamp( n3 * profile.boundaryNoiseAmpMm, -maxJitter, maxJitter );
		}
		b = siMax( prevBound + 0.02f, b );
		bounds[i] = b;
		prevBound = b;
	}

	// 2. Compute smooth stratum weights w[0..count-1] summing strictly to 1.0.
	float weights[kMaxInteriorStrata];
	for ( uint32_t i = 0u; i < kMaxInteriorStrata; ++i )
		weights[i] = 0.f;

	float remaining = 1.f;
	for ( uint32_t i = 0u; i < count; ++i ) {
		if ( i + 1u == count ) {
			weights[i] = remaining;
		} else {
			const float halfW = siMax( 0.005f, 0.5f * profile.strata[i].transitionWidthMm );
			const float passThrough = siSmoothstep( bounds[i] - halfW, bounds[i] + halfW, d );
			const float stay = remaining * ( 1.f - passThrough );
			weights[i] = stay;
			remaining = siMax( 0.f, remaining - stay );
		}
	}

	// 3. Layered 3D Washburn inward moisture diffusion (Boltzmann similarity integral).
	//    Across each traversed layer i of thickness dz_i, hydraulic diffusivity is
	//    D_i = (S_i / max(phi_i, 0.02))^2 (mm^2/s).
	float saturation01 = 0.f;
	if ( exposureTimeS > 1.e-5f && rainFlux > 1.e-6f ) {
		const float supply01 = ( rainFlux / ( rainFlux + siMax( 1.e-5f, rainHalfSaturation ) ) ) *
							   ( 1.f - siExp( -exposureTimeS * 0.45f ) );
		float eta = 0.f;
		float zCursor = 0.f;
		bool blocked = false;
		for ( uint32_t i = 0u; i < count && zCursor < d; ++i ) {
			const float layerEnd = ( i + 1u == count ) ? d : siMin( d, bounds[i] );
			const float dz = siMax( 0.f, layerEnd - zCursor );
			if ( dz > 0.f ) {
				const float sorp = siMax( 0.f, profile.strata[i].sorptivityMmRootS );
				const float poros =
					siUnpackU8( profile.strata[i].f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;
				if ( sorp <= 1.e-6f || poros <= 1.e-4f ) {
					blocked = true;
					break;
				}
				const float diffMm2PerS = ( sorp / siMax( 0.02f, poros ) ) * ( sorp / siMax( 0.02f, poros ) );
				eta += dz / siSqrt( 4.f * diffMm2PerS * exposureTimeS );
				zCursor = layerEnd;
			}
		}
		if ( !blocked ) {
			// Also check whether the stratum at depth d itself has nonzero capillary porosity.
			float localPoros = 0.f;
			float localSorp = 0.f;
			for ( uint32_t i = 0u; i < count; ++i ) {
				localPoros +=
					weights[i] * siUnpackU8( profile.strata[i].f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;
				localSorp += weights[i] * siMax( 0.f, profile.strata[i].sorptivityMmRootS );
			}
			if ( localPoros > 1.e-4f && localSorp > 1.e-6f ) {
				saturation01 = siSaturate( supply01 * siErfcPos( eta ) );
			} else if ( d < 0.05f ) {
				// Impermeable surface can still carry a thin exterior film at depth ~ 0.
				saturation01 = siSaturate( supply01 * ( 1.f - d / 0.05f ) );
			}
		}
	}

	// 4. Blend optical & mechanical properties across active strata.
	float r = 0.f, g = 0.f, b = 0.f, roughDry = 0.f;
	float f0Dry = 0.f, metallic = 0.f, porosity = 0.f, wetDarken = 0.f;
	float toughness = 0.f, impedance = 0.f;
	uint32_t dominantIdx = 0u;
	float maxW = -1.f;

	for ( uint32_t i = 0u; i < count; ++i ) {
		const float w = weights[i];
		if ( w > maxW ) {
			maxW = w;
			dominantIdx = i;
		}
		if ( w <= 1.e-6f )
			continue;
		const MaterialStratum s = profile.strata[i];
		r += w * siUnpackU8( s.albedoRoughUnorm8, 0u );
		g += w * siUnpackU8( s.albedoRoughUnorm8, 1u );
		b += w * siUnpackU8( s.albedoRoughUnorm8, 2u );
		roughDry += w * siClamp( siUnpackU8( s.albedoRoughUnorm8, 3u ), 0.02f, 0.99f );

		f0Dry += w * siUnpackU8( s.f0MetalPorosUnorm8, 0u );
		metallic += w * siUnpackU8( s.f0MetalPorosUnorm8, 1u );
		porosity += w * ( siUnpackU8( s.f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity );
		wetDarken += w * siUnpackU8( s.f0MetalPorosUnorm8, 3u );

		toughness += w * siMax( 1.f, s.fractureToughnessJm2 );
		impedance += w * siMax( 0.1f, s.acousticImpedanceMRayl );
	}

	// 5. Apply Lekner-Dorf porous wet optics & acoustic saturation coupling.
	const float poreWet = saturation01 * ( 1.f - metallic );
	const float darkenMul = siMix( 1.f, siClamp( 1.f - wetDarken, 0.25f, 1.f ), poreWet );
	const float wetRoughTarget = siMax( wetRoughnessFloor, roughDry * wetRoughnessScale );
	const float roughOut = siClamp( siMix( roughDry, wetRoughTarget, saturation01 * 0.85f ), 0.02f, 0.99f );

	// Dielectric water film slightly shifts low F0 toward water (0.02) while leaving metallic F0 intact.
	const float dielectricF0 = siMix( f0Dry, siMax( f0Dry, 0.02f ), poreWet * 0.35f );
	const float f0Out = siClamp( siMix( dielectricF0, f0Dry, metallic ), 0.01f, 0.99f );

	// Water-filled pores increase effective bulk acoustic impedance slightly and modestly soften porous
	// mortar/clay.
	const float impedanceOut = impedance * ( 1.f + moistureImpedanceGain * poreWet * porosity * 3.f );
	const float toughnessOut = toughness * ( 1.f - 0.12f * poreWet * porosity );

	StratifiedInteriorEval out{};
	out.albedoAndRoughness = SiVec4{ r * darkenMul, g * darkenMul, b * darkenMul, roughOut };
	out.f0MetalSatStratum =
		SiVec4{ f0Out, siSaturate( metallic ), saturation01, static_cast<float>( dominantIdx ) };
	out.mechAcousticParams = SiVec4{ toughnessOut, impedanceOut, porosity, d };
	return out;
}

// Compute effective interior depth along a V-groove sword scratch or cut profile.
inline float computeScratchEffectiveDepthMm( float baseSurfaceDepthMm, float maxScratchDepthMm,
											 float scratchHalfWidthMm, float distFromScratchAxisMm ) {
	using namespace stratified_detail;
	if ( maxScratchDepthMm <= 0.f || scratchHalfWidthMm <= 1.e-5f )
		return siMax( 0.f, baseSurfaceDepthMm );
	const float u = siSaturate( siAbs( distFromScratchAxisMm ) / scratchHalfWidthMm );
	// Smooth parabolic/V gouge cross section peaking at axis (u = 0).
	const float groove = ( 1.f - u * u );
	return siMax( 0.f, baseSurfaceDepthMm ) + maxScratchDepthMm * groove;
}

// ============================================================================
// Multi-Species Anisotropic Washburn Seepage, Drying Front Retreat,
// Salt Efflorescence Stratum Deposition & Decay-Exposed Stratum Queries
// ============================================================================

// Per-sample multi-species seepage, drying & decay query (64 bytes exact, 16-byte aligned).
struct StratifiedSeepageDecayQuery {
	SiVec4 posAndBaseDepthMm;  // xyz = 3D sample pos (mm), w = base interior depth (mm)
	SiVec4 wetDryAgeTempC;	   // x = wetContactTimeS, y = dryingTimeS, z = liquidAgeSec, w = ambientTempC
	SiVec4 rhWindAnisoDir;	   // x = relativeHumidity01, y = windSpeedMps, z = grainAlign01 [0=cross,1=along],
							   // w = anisotropyRatio [>= 1]
	uint32_t profileIndex;	   // index into StratifiedMaterialProfile[]
	uint32_t speciesId;		   // index into LiquidSpeciesGpu[]
	float supplyFlux;		   // surface liquid supply flux [0..inf]
	float decayExposedDepthMm; // additional explicit exposed depth (mm)
};
static_assert( sizeof( StratifiedSeepageDecayQuery ) == 64, "StratifiedSeepageDecayQuery must be 64 bytes" );

// Multi-species seepage, drying retreat, efflorescence & decay evaluation output (64 bytes exact).
struct StratifiedSeepageDecayEval {
	StratifiedInteriorEval
		baseEval;		   // 48 B: albedo+rough, f0+metal+sat+stratum, toughness+impedance+poros+depth
	SiVec4 seepageMetrics; // x = wetFrontDepthMm, y = dryRetreatDepthMm, z = efflorescence01, w =
						   // stainFrontDepthMm
};
static_assert( sizeof( StratifiedSeepageDecayEval ) == 64, "StratifiedSeepageDecayEval must be 64 bytes" );

// GPU batch uniform block for multi-species seepage & decay evaluation (32 bytes exact).
struct StratifiedSeepageBatchParams {
	uint32_t sampleCount;
	uint32_t profileCount;
	uint32_t speciesCount;
	uint32_t hasDecayEvals;
	float rainHalfSaturation;
	float wetRoughnessFloor;
	float wetRoughnessScale;
	float moistureImpedanceGain;
};
static_assert( sizeof( StratifiedSeepageBatchParams ) == 32, "StratifiedSeepageBatchParams must be 32 bytes" );

// Computes species- & grain-anisotropy-scaled Washburn sorptivity S [mm / sqrt(s)]
// relative to reference freshwater (20 C, sigma = 0.07274 N/m, mu = 0.001002 Pa*s, theta = 38 deg).
inline float computeSpeciesAnisotropicSorptivityMmRootS( float baseWaterSorptivityMmRootS,
														 const engine::physics::thermo::LiquidSpeciesGpu sp,
														 float gelFrac01, float tempC, float grainAlign01,
														 float anisotropyRatio ) {
	using namespace stratified_detail;
	const float sWater = siMax( 0.f, baseWaterSorptivityMmRootS );
	if ( sWater <= 1.e-6f ) {
		return 0.f;
	}
	const float kRefSigmaCos = 0.07274f * 0.78801075f; // water sigma * cos(38 deg)
	const float kRefViscosity = 0.001002f;
	const float cosTheta = siClamp( siCos( sp.contactAngleAdvDeg * 0.0174532925f ), 0.02f, 1.f );
	const float sigma = siMax( sp.surfaceTensionNm, 1.e-4f );
	const float muEff =
		siMax( engine::physics::thermo::evalEffectiveViscosityPaS( sp, 1.0f, gelFrac01, tempC ), 1.e-5f );

	const float ratio = siClamp( anisotropyRatio, 1.f, 16.f );
	const float align = siSaturate( grainAlign01 );
	const float anisoPerm = align * ratio + ( 1.f - align ) / ratio;

	const float num = ( sigma * cosTheta ) * kRefViscosity * anisoPerm;
	const float den = kRefSigmaCos * muEff;
	return sWater * siSqrt( siMax( 0.f, num / siMax( den, 1.e-12f ) ) );
}

// Computes subsurface evaporative drying-front retreat depth z_dry (mm) via Stage-II diffusive retreat.
inline float computeDryingFrontRetreatMm( float wetFrontDepthMm, float dryingTimeS, float porosity01,
										  const engine::physics::thermo::LiquidSpeciesGpu sp, float tempC,
										  float relativeHumidity01, float windSpeedMps ) {
	using namespace stratified_detail;
	if ( wetFrontDepthMm <= 1.e-5f || dryingTimeS <= 1.e-5f || sp.volatilityScale <= 1.e-6f ) {
		return 0.f;
	}
	const bool isAqueous = ( ( sp.flags & engine::physics::thermo::kLiquidFlagHydrophobicOil ) == 0u ) &&
						   ( sp.speciesId != engine::physics::thermo::kLiquidSpeciesEthanolSolvent );
	const float vaporDeficit = isAqueous ? siSaturate( 1.f - siSaturate( relativeHumidity01 ) ) : 1.f;
	if ( vaporDeficit <= 1.e-5f ) {
		return 0.f;
	}
	const float tempBoost = siExp( 0.055f * siClamp( tempC - 20.f, -30.f, 60.f ) );
	const float windBoost = 1.f + 0.35f * siSqrt( siMax( 0.f, windSpeedMps ) );
	const float porosTerm = siClamp( porosity01, 0.04f, 0.90f );
	const float sDryMmRootS = 0.22f * porosTerm * sp.volatilityScale * vaporDeficit * tempBoost * windBoost;
	return siClamp( sDryMmRootS * siSqrt( dryingTimeS ), 0.f, wetFrontDepthMm );
}

inline StratifiedSeepageDecayEval makeInvalidStratifiedSeepageDecayEval() {
	StratifiedSeepageDecayEval out{};
	out.baseEval = makeInvalidStratifiedInteriorEval();
	out.seepageMetrics = SiVec4{ 0.f, 0.f, 0.f, 0.f };
	return out;
}

// Unified multi-species anisotropic Washburn seepage, drying-front retreat, salt efflorescence
// stratum deposition, and decay-exposed stratum query (identical CPU C++20 & Metal 3.1).
inline StratifiedSeepageDecayEval evaluateStratifiedSeepageWithDecay(
	const StratifiedMaterialProfile profile, const engine::physics::thermo::LiquidSpeciesGpu sp,
	const StratifiedSeepageDecayQuery q,
	const engine::physics::deformation::multiscale::DecayDeformationEval decayEval, bool applyDecayEval,
	float rainHalfSaturation = 0.08f, float wetRoughnessFloor = 0.06f, float wetRoughnessScale = 0.45f,
	float moistureImpedanceGain = 0.12f ) {
	using namespace stratified_detail;
	using namespace engine::color::optics;
	using namespace engine::physics::thermo;
	using namespace engine::physics::deformation::multiscale;

	const uint32_t count =
		profile.stratumCount > 0u
			? ( profile.stratumCount <= kMaxInteriorStrata ? profile.stratumCount : kMaxInteriorStrata )
			: 1u;

	const float decayStratumExposure =
		applyDecayEval
			? ( siMax( 0.f, decayEval.exposedStratumDepthMm ) + 0.5f * siMax( 0.f, decayEval.crackDepthMm ) )
			: 0.f;
	const float d =
		siMax( 0.f, q.posAndBaseDepthMm.w ) + siMax( 0.f, q.decayExposedDepthMm ) + decayStratumExposure;
	const SiVec3 posMm{ q.posAndBaseDepthMm.x, q.posAndBaseDepthMm.y, q.posAndBaseDepthMm.z };

	// 1. 3D organically perturbed boundary depths with strict monotonic ordering.
	float bounds[kMaxInteriorStrata];
	float prevBound = 0.f;
	for ( uint32_t i = 0u; i < count; ++i ) {
		float b = profile.strata[i].maxDepthMm;
		if ( i + 1u < count && profile.boundaryNoiseAmpMm > 0.f && profile.boundaryNoiseFreqInvMm > 0.f ) {
			const float n3 =
				siNoise3D( posMm.x * profile.boundaryNoiseFreqInvMm, posMm.y * profile.boundaryNoiseFreqInvMm,
						   posMm.z * profile.boundaryNoiseFreqInvMm, profile.profileId + i * 31u );
			const float maxJitter = 0.35f * siMax( 0.f, b - prevBound );
			b += siClamp( n3 * profile.boundaryNoiseAmpMm, -maxJitter, maxJitter );
		}
		b = siMax( prevBound + 0.02f, b );
		bounds[i] = b;
		prevBound = b;
	}

	// 2. Smooth stratum weights summing strictly to 1.0.
	float weights[kMaxInteriorStrata];
	for ( uint32_t i = 0u; i < kMaxInteriorStrata; ++i ) {
		weights[i] = 0.f;
	}
	float remaining = 1.f;
	for ( uint32_t i = 0u; i < count; ++i ) {
		if ( i + 1u == count ) {
			weights[i] = remaining;
		} else {
			const float halfW = siMax( 0.005f, 0.5f * profile.strata[i].transitionWidthMm );
			const float passThrough = siSmoothstep( bounds[i] - halfW, bounds[i] + halfW, d );
			const float stay = remaining * ( 1.f - passThrough );
			weights[i] = stay;
			remaining = siMax( 0.f, remaining - stay );
		}
	}

	// 3. Base dry stratum blend.
	float r = 0.f, g = 0.f, b = 0.f, roughDry = 0.f;
	float f0Dry = 0.f, metallic = 0.f, porosity = 0.f;
	float toughness = 0.f, impedance = 0.f;
	uint32_t dominantIdx = 0u;
	float maxW = -1.f;

	for ( uint32_t i = 0u; i < count; ++i ) {
		const float w = weights[i];
		if ( w > maxW ) {
			maxW = w;
			dominantIdx = i;
		}
		if ( w <= 1.e-6f ) {
			continue;
		}
		const MaterialStratum s = profile.strata[i];
		r += w * siUnpackU8( s.albedoRoughUnorm8, 0u );
		g += w * siUnpackU8( s.albedoRoughUnorm8, 1u );
		b += w * siUnpackU8( s.albedoRoughUnorm8, 2u );
		roughDry += w * siClamp( siUnpackU8( s.albedoRoughUnorm8, 3u ), 0.02f, 0.99f );

		f0Dry += w * siUnpackU8( s.f0MetalPorosUnorm8, 0u );
		metallic += w * siUnpackU8( s.f0MetalPorosUnorm8, 1u );
		porosity += w * ( siUnpackU8( s.f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity );

		toughness += w * siMax( 1.f, s.fractureToughnessJm2 );
		impedance += w * siMax( 0.1f, s.acousticImpedanceMRayl );
	}

	if ( applyDecayEval && decayEval.microBrdfPacked != 0u ) {
		porosity = siClamp( porosity + decayEvalPorosityDelta( decayEval ), 0.f, 0.90f );
	}

	// 4. Multi-species anisotropic layered Washburn seepage front & Boltzmann saturation.
	const float wetTimeS = siMax( 0.f, q.wetDryAgeTempC.x );
	const float dryTimeS = siMax( 0.f, q.wetDryAgeTempC.y );
	const float ageSec = siMax( 0.f, q.wetDryAgeTempC.z );
	const float tempC = siClamp( q.wetDryAgeTempC.w, -40.f, 120.f );
	const float rh01 = siSaturate( q.rhWindAnisoDir.x );
	const float windMps = siMax( 0.f, q.rhWindAnisoDir.y );
	const float grainAlign = siSaturate( q.rhWindAnisoDir.z );
	const float anisoRatio = siClamp( q.rhWindAnisoDir.w > 0.f ? q.rhWindAnisoDir.w : 1.f, 1.f, 16.f );
	const float supplyFlux = siMax( 0.f, q.supplyFlux );

	const SpeciesAgeOptics prelimAge = evalSpeciesAgeOptics( sp, ageSec, tempC, rh01, 0.6f );
	const float gelFrac = prelimAge.gelFrac01;

	float wetFrontDepthMm = 0.f;
	float saturation01 = 0.f;
	float supply01 = 0.f;

	if ( wetTimeS > 1.e-5f && supplyFlux > 1.e-6f ) {
		supply01 = ( supplyFlux / ( supplyFlux + siMax( 1.e-5f, rainHalfSaturation ) ) ) *
				   ( 1.f - siExp( -wetTimeS * 0.45f ) );

		// Advance exact layered front depth from exterior inward.
		float tRem = wetTimeS;
		float zLayerStart = 0.f;
		for ( uint32_t i = 0u; i < count && tRem > 1.e-6f; ++i ) {
			const float sSp = computeSpeciesAnisotropicSorptivityMmRootS(
				profile.strata[i].sorptivityMmRootS, sp, gelFrac, tempC, grainAlign, anisoRatio );
			const float pLayer = siUnpackU8( profile.strata[i].f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;
			if ( sSp <= 1.e-6f || pLayer <= 1.e-4f ) {
				break;
			}
			const float diffMm2PerS = ( sSp / siMax( 0.02f, pLayer ) ) * ( sSp / siMax( 0.02f, pLayer ) );
			const float layerThick = siMax( 0.f, bounds[i] - zLayerStart );
			const float tCross = ( layerThick * layerThick ) / siMax( 4.f * diffMm2PerS, 1.e-10f );
			if ( i + 1u < count && tRem >= tCross ) {
				wetFrontDepthMm += layerThick;
				tRem -= tCross;
				zLayerStart = bounds[i];
			} else {
				wetFrontDepthMm += siSqrt( 4.f * diffMm2PerS * tRem );
				tRem = 0.f;
			}
		}

		// Evaluate layered Boltzmann similarity integral at query depth d.
		float eta = 0.f;
		float zCursor = 0.f;
		bool blocked = false;
		for ( uint32_t i = 0u; i < count && zCursor < d; ++i ) {
			const float layerEnd = ( i + 1u == count ) ? d : siMin( d, bounds[i] );
			const float dz = siMax( 0.f, layerEnd - zCursor );
			if ( dz > 0.f ) {
				const float sSp = computeSpeciesAnisotropicSorptivityMmRootS(
					profile.strata[i].sorptivityMmRootS, sp, gelFrac, tempC, grainAlign, anisoRatio );
				const float pLayer =
					siUnpackU8( profile.strata[i].f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;
				if ( sSp <= 1.e-6f || pLayer <= 1.e-4f ) {
					blocked = true;
					break;
				}
				const float diffMm2PerS = ( sSp / siMax( 0.02f, pLayer ) ) * ( sSp / siMax( 0.02f, pLayer ) );
				eta += dz / siSqrt( 4.f * diffMm2PerS * wetTimeS );
				zCursor = layerEnd;
			}
		}

		if ( !blocked ) {
			float localPoros = 0.f;
			float localSorp = 0.f;
			for ( uint32_t i = 0u; i < count; ++i ) {
				localPoros +=
					weights[i] * siUnpackU8( profile.strata[i].f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;
				localSorp += weights[i] * computeSpeciesAnisotropicSorptivityMmRootS(
											  profile.strata[i].sorptivityMmRootS, sp, gelFrac, tempC,
											  grainAlign, anisoRatio );
			}
			if ( localPoros > 1.e-4f && localSorp > 1.e-6f ) {
				saturation01 = siSaturate( supply01 * siErfcPos( eta ) );
			} else if ( d < 0.05f ) {
				saturation01 = siSaturate( supply01 * ( 1.f - d / 0.05f ) );
			}
		}
	}

	// 5. Drying front retreat & chromatographic pigment retardation front.
	const float stainFrontDepthMm = wetFrontDepthMm * siClamp( sp.chromaRetardationRf, 0.01f, 1.f );
	const float dryRetreatDepthMm = computeDryingFrontRetreatMm(
		wetFrontDepthMm, dryTimeS, siMax( porosity, 0.08f ), sp, tempC, rh01, windMps );

	if ( dryRetreatDepthMm > 1.e-4f && saturation01 > 0.f ) {
		const float retainSubsurface = siSmoothstep( 0.f, siMax( dryRetreatDepthMm, 0.05f ), d );
		const float residualOuter = 0.08f * siExp( -dryRetreatDepthMm * 0.45f );
		saturation01 = siSaturate( saturation01 * siMix( residualOuter, 1.f, retainSubsurface ) );
	}

	// 6. Salt efflorescence stratum deposition near the retreating evaporation front.
	float efflorescence01 = 0.f;
	if ( ( sp.flags & kLiquidFlagEfflorescent ) != 0u && sp.efflorescenceSoluteFrac > 0.f &&
		 wetFrontDepthMm > 0.05f && dryRetreatDepthMm > 0.01f ) {
		const float evapColMm = siMin( wetFrontDepthMm, dryRetreatDepthMm );
		const float saltYield =
			siSaturate( ( sp.efflorescenceSoluteFrac / 0.035f ) * ( 1.f - siExp( -evapColMm / 1.2f ) ) );
		const float evapZone = siExp( -siMax( 0.f, d - dryRetreatDepthMm * 0.35f ) / 2.0f ) *
							   siSmoothstep( 0.f, 0.15f, dryRetreatDepthMm );
		efflorescence01 = siSaturate( saltYield * evapZone * ( 1.f - metallic ) );
	}

	// 7. Optical composition via unified SpectralOptics.h (Kubelka-Munk stain + Lekner-Dorf wet darkening).
	const SpeciesAgeOptics aged = evalSpeciesAgeOptics( sp, ageSec, tempC, rh01, saturation01 );
	const float poreWet = saturation01 * ( 1.f - metallic );
	const float stainReach =
		( stainFrontDepthMm > 1.e-4f )
			? siSaturate( supply01 * ( 1.f - siSmoothstep( stainFrontDepthMm * 0.65f,
														   stainFrontDepthMm * 1.25f + 0.05f, d ) ) )
			: 0.f;
	const float stainConc = stainReach * speciesSorptionAffinity( sp ) * 1.4f * ( 1.f - metallic );
	const OpticsF3 dryRgb{ r, g, b };
	OpticsF3 finalAlb = evalPorousStainAlbedo( dryRgb, aged.stainK, aged.stainS, stainConc, poreWet,
											   aged.effectiveIor, porosity );

	// Salt efflorescence white powdery crust overlays outer dried stratum.
	if ( efflorescence01 > 1.e-4f ) {
		const LsF3 crustRgb = speciesDriedCrustRgb( sp );
		finalAlb = OpticsF3{ siMix( finalAlb.x, crustRgb.x, efflorescence01 * 0.85f ),
							 siMix( finalAlb.y, crustRgb.y, efflorescence01 * 0.85f ),
							 siMix( finalAlb.z, crustRgb.z, efflorescence01 * 0.85f ) };
	}

	const float wetRoughTarget = siMax( wetRoughnessFloor, roughDry * wetRoughnessScale );
	float roughOut = siClamp( siMix( roughDry, wetRoughTarget, saturation01 * 0.85f ), 0.02f, 0.99f );
	if ( efflorescence01 > 1.e-4f ) {
		roughOut =
			siClamp( siMix( roughOut, speciesDriedCrustRoughness( sp ), efflorescence01 ), 0.02f, 0.99f );
	}
	if ( aged.corrosiveEtchDeltaRough > 1.e-4f ) {
		roughOut = siClamp( roughOut + aged.corrosiveEtchDeltaRough * stainReach, 0.02f, 0.99f );
	}

	float metalOut = siSaturate( metallic );
	float porosOut = siClamp( porosity * ( 1.f - 0.35f * efflorescence01 ), 0.f, 0.90f );
	float toughnessOut = toughness * ( 1.f - 0.12f * poreWet * porosity - 0.15f * efflorescence01 );

	if ( applyDecayEval ) {
		const DecayF3 dTint = decayEvalAlbedoTint( decayEval );
		const float dBlend = siSaturate( decayEval.albedoBlend01 );
		const float dAo = ( decayEval.aoGlintDominantPacked != 0u )
							  ? siClamp( decayEvalCavityAo( decayEval ), 0.05f, 1.f )
							  : 1.f;
		finalAlb =
			OpticsF3{ siMix( finalAlb.x, dTint.x, dBlend ) * dAo, siMix( finalAlb.y, dTint.y, dBlend ) * dAo,
					  siMix( finalAlb.z, dTint.z, dBlend ) * dAo };
		roughOut = siClamp( roughOut + decayEval.roughnessDelta, 0.02f, 0.99f );
		metalOut = siSaturate( metalOut + decayEval.metallicDelta );
		toughnessOut = siMax( 1.f, toughnessOut / siSqrt( siMax( 1.f, decayEval.structuralKtMultiplier ) ) );
	}

	const float liqF0 = ( aged.effectiveIor - 1.f ) / ( aged.effectiveIor + 1.f );
	const float dielectricF0 = siMix( f0Dry, siMax( f0Dry, liqF0 * liqF0 ), poreWet * 0.40f );
	const float f0Out = siClamp( siMix( dielectricF0, f0Dry, metalOut ), 0.01f, 0.99f );
	const float impedanceOut = impedance * ( 1.f + moistureImpedanceGain * poreWet * porosOut * 3.f );

	StratifiedSeepageDecayEval out{};
	out.baseEval.albedoAndRoughness =
		SiVec4{ siSaturate( finalAlb.x ), siSaturate( finalAlb.y ), siSaturate( finalAlb.z ), roughOut };
	out.baseEval.f0MetalSatStratum = SiVec4{ f0Out, metalOut, saturation01, static_cast<float>( dominantIdx ) };
	out.baseEval.mechAcousticParams = SiVec4{ toughnessOut, impedanceOut, porosOut, d };
	out.seepageMetrics = SiVec4{ wetFrontDepthMm, dryRetreatDepthMm, efflorescence01, stainFrontDepthMm };
	return out;
}

inline StratifiedSeepageDecayEval evaluateStratifiedSeepage(
	const StratifiedMaterialProfile profile, const engine::physics::thermo::LiquidSpeciesGpu sp,
	const StratifiedSeepageDecayQuery q, float rainHalfSaturation = 0.08f, float wetRoughnessFloor = 0.06f,
	float wetRoughnessScale = 0.45f, float moistureImpedanceGain = 0.12f ) {
	const engine::physics::deformation::multiscale::DecayDeformationEval noDecay{};
	return evaluateStratifiedSeepageWithDecay( profile, sp, q, noDecay, false, rainHalfSaturation,
											   wetRoughnessFloor, wetRoughnessScale, moistureImpedanceGain );
}

} // namespace frontier
} // namespace materials
} // namespace engine

#undef ORRA_SI_THREAD
#undef ORRA_SI_CONST
#endif // ORRA_ENGINE_MATERIALS_FRONTIER_STRATIFIED_INTERIOR_H
