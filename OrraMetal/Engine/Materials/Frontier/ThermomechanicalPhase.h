#pragma once
#ifndef ORRA_ENGINE_MATERIALS_FRONTIER_THERMOMECHANICAL_PHASE_H
#define ORRA_ENGINE_MATERIALS_FRONTIER_THERMOMECHANICAL_PHASE_H
// Live Coupled Thermomechanical & Chemical Phase-State Materials
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Compact 16-byte ThermoPhaseState per surface element evolving live in lockstep
// across Rendering, Physics, Fluid/Gas, Destruction, and Weather:
//   - Steel / Metal Heating & Quenching:
//       * Exact Planck spectral -> linear sRGB blackbody incandescence (> 750 K)
//       * Wagner-Arrhenius thermal oxide growth (oxideNm) + exact Airy/Belcour
//         thin-film temper interference colors (straw -> violet -> cornflower blue)
//       * Johnson-Cook thermal yield-stress softening sigma_y(T)
//       * Water/rain quenching -> steam mass flux + martensitic hardness/brittleness
//   - Freezing Rain -> Black Ice Phase Change:
//       * Enthalpy-conserving latent-heat balance (L_f = 334 kJ/kg at 273.15 K)
//       * Instantaneous friction collapse (0.65 -> 0.08) + black-ice specular sharpness
//   - Combustible Timber / Textile Pyrolysis:
//       * Charring above ignition threshold -> thermal insulation + low albedo +
//         smoke flux + exothermic heat release.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_TP_THREAD thread
#define ORRA_TP_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_TP_THREAD
#define ORRA_TP_CONST inline constexpr
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

namespace engine {
namespace materials {
namespace frontier {

#ifdef __METAL_VERSION__
using TpVec3 = metal::float3;
using TpVec4 = metal::float4;
#else
using TpVec3 = simd_float3;
using TpVec4 = simd_float4;
#endif

// Physical constants (NIST/IAPWS exact).
ORRA_TP_CONST float kThermoPi = 3.14159265358979323846f;
ORRA_TP_CONST float kThermoFreezeKelvin = 273.15f;
ORRA_TP_CONST float kThermoBoilKelvin = 373.15f;
ORRA_TP_CONST float kThermoRefKelvin = 293.15f;
ORRA_TP_CONST float kThermoStefanBoltzmann = 5.670374419e-8f;
ORRA_TP_CONST float kThermoLatentHeatFusionJkg = 334000.0f; // Ice <-> liquid water
ORRA_TP_CONST float kThermoLatentHeatVaporJkg = 2260000.0f; // Water <-> steam
ORRA_TP_CONST float kThermoWaterSpecificHeatJkgK = 4186.0f;
ORRA_TP_CONST float kThermoIceDensityKgPerM2Mm = 0.917f; // 917 kg/m^3 * 1e-3 m/mm
ORRA_TP_CONST float kThermoWaterDensityKgPerM2Mm = 1.0f; // 1000 kg/m^3 * 1e-3 m/mm

// Quantization ranges for the 16-byte ThermoPhaseState.
ORRA_TP_CONST float kThermoTempMinK = 150.0f;
ORRA_TP_CONST float kThermoTempMaxK = 2500.0f;
ORRA_TP_CONST float kThermoFrostMaxMm = 25.0f;
ORRA_TP_CONST float kThermoOxideMaxNm = 1000.0f;
ORRA_TP_CONST float kThermoOilMaxNm = 1000.0f;

enum ThermoMaterialClass : uint32_t {
	ThermoClassMetalSteel = 0u,
	ThermoClassStoneMasonry = 1u,
	ThermoClassCombustibleTimber = 2u,
	ThermoClassCombustibleTextile = 3u,
	ThermoClassCount = 4u,
};

// EXACT 16-byte live thermomechanical & chemical phase-state element.
// 8 elements pack tightly into a single 128-byte Apple Silicon cache line.
// Temperature uses 28-bit fixed-point (16-bit coarse temperatureQ + 12-bit sub-quantum -> 8.75 uK)
// so 60/120 Hz small-dt heat flux accumulates without rounding back to the starting quantum.
struct ThermoPhaseState {
	uint16_t temperatureQ;	   // [150 K .. 2500 K] coarse 16-bit step (0.03586 K)
	uint16_t wetnessQ;		   // [0 .. 1] liquid surface water film fraction (16-bit)
	uint16_t frostMmQ;		   // [0 .. 25 mm] black ice / frost thickness (16-bit)
	uint16_t charQ;			   // [0 .. 1] pyrolysis carbon char fraction (16-bit)
	uint16_t oxideNmQ;		   // [0 .. 1000 nm] thermal oxide film thickness (16-bit)
	uint16_t tempSubStressLoQ; // [0..11]=tempSubQ (1/4096 of temperatureQ), [12..15]=stress[0..3]
	uint16_t stressHiHardQ;	   // [0..7]=stress[4..11] (12-bit), [8..15]=quenchHardness[0..7]
	uint16_t hardHiOilQ;	   // [0..3]=quenchHardness[8..11] (12-bit), [4..15]=oilNm (12-bit)
};
static_assert( sizeof( ThermoPhaseState ) == 16, "ThermoPhaseState must be exactly 16 bytes" );

// Material archetype physical parameters for thermomechanical evolution (96 bytes).
struct ThermoMaterialDesc {
	uint32_t materialClass;		   // ThermoMaterialClass
	float arealHeatCapacityJm2K;   // Effective surface slice rho * c_p * effThickness (J/(m^2*K))
	float thermalConductivityWmK;  // Base thermal conductivity k (W/(m*K))
	float emissivity;			   // Radiative emissivity [0.05..0.98]
	float baseYieldStressPa;	   // Reference yield stress sigma_y0 at 293.15 K (Pa)
	float meltTempK;			   // Johnson-Cook melting temperature T_melt (K)
	float jcThermalExponent;	   // Johnson-Cook softening exponent m (steel ~ 1.0)
	float baseBrittleness01;	   // Baseline brittleness [0..1]
	float dryFriction;			   // Baseline dry Coulomb friction
	float wetFriction;			   // Wet liquid-film Coulomb friction
	float baseRoughness;		   // Baseline dry microfacet roughness
	float ignitionTempK;		   // Pyrolysis onset temperature (K) for combustibles
	float oxidePreExpNm2S;		   // Wagner parabolic oxidation pre-exponential A_ox (nm^2/s)
	float oxideActivationK;		   // Arrhenius activation temperature E_a/R (K)
	float pyrolysisRatePerS;	   // Peak pyrolysis char progression rate (1/s)
	float substrateIorN;		   // Optical conductor/dielectric real IOR n_3
	float substrateIorK;		   // Optical extinction k_3 (0 for dielectrics)
	float oxideFilmIor;			   // Thin-film oxide IOR n_2 (Fe3O4/Fe2O3 ~ 2.35)
	float refLiquidFilmMm;		   // Liquid film thickness corresponding to wetness01 == 1.0 (mm)
	float blackIceFriction;		   // Dynamic friction of frozen black ice (~0.08)
	float blackIceRoughness;	   // Specular roughness of smooth black ice (~0.05)
	float incandescenceMinK;	   // Visible blackbody onset (750 K)
	float austenitizeTempK;		   // Critical quench-hardening temperature (K)
	float criticalQuenchRateKPerS; // Minimum cooling rate (K/s) to form martensite
};
static_assert( sizeof( ThermoMaterialDesc ) == 96, "ThermoMaterialDesc must be 96 bytes" );

// Per-element live environmental forcing from Weather / Fluid / Combat / Rendering (32 bytes).
struct ThermoEnvForcing {
	TpVec4 tempHeatRainQuench; // x=ambientTempK, y=externalHeatFluxWm2, z=rainFluxKgM2S, w=quenchWaterKgM2S
	TpVec4 convViewMatDt;	   // x=convCoeffWm2K, y=ndotv [0.05..1], z=as/cast(materialIndex), w=dtS
};
static_assert( sizeof( ThermoEnvForcing ) == 32, "ThermoEnvForcing must be 32 bytes" );

// Coupled cross-system output read by Rendering, Physics, Fluid/Gas & Destruction (64 bytes).
struct ThermoCoupledOutput {
	TpVec4 emissiveAndAlbedoScale; // rgb=Planck blackbody HDR radiance, w=char/wet albedo multiplier
	TpVec4 thinFilmF0AndRoughness; // rgb=Airy/Belcour thin-film F0 RGB, w=effective roughness
	TpVec4 yieldFricBritCond;  // x=yieldStressPa, y=dynamicFriction, z=brittleness01, w=thermalConductivityWmK
	TpVec4 steamSmokeHeatTemp; // x=steamFluxKgM2S, y=smokeFluxKgM2S, z=heatReleaseWm2, w=temperatureK
};
static_assert( sizeof( ThermoCoupledOutput ) == 64, "ThermoCoupledOutput must be 64 bytes" );

// GPU batch uniform block (32 bytes).
struct ThermoBatchParams {
	uint32_t elementCount;
	uint32_t materialCount;
	float globalDtScale;
	float blackbodyRadianceScale;
	float pad0;
	float pad1;
	float pad2;
	float pad3;
};
static_assert( sizeof( ThermoBatchParams ) == 32, "ThermoBatchParams must be 32 bytes" );

namespace thermo_detail {

inline float tpAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float tpMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float tpMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float tpClamp( float x, float lo, float hi ) {
	return tpMin( hi, tpMax( lo, x ) );
}

inline float tpSaturate( float x ) {
	return tpClamp( x, 0.f, 1.f );
}

inline float tpSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( tpMax( 0.f, x ) );
#else
	return std::sqrt( tpMax( 0.f, x ) );
#endif
}

inline float tpExp( float x ) {
#ifdef __METAL_VERSION__
	return metal::exp( tpClamp( x, -80.f, 80.f ) );
#else
	return std::exp( tpClamp( x, -80.f, 80.f ) );
#endif
}

inline float tpPow( float base, float exponent ) {
	const float b = tpMax( 0.f, base );
#ifdef __METAL_VERSION__
	return b <= 0.f ? 0.f : metal::pow( b, exponent );
#else
	return b <= 0.f ? 0.f : std::pow( b, exponent );
#endif
}

inline float tpMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float tpSmoothstep( float lo, float hi, float x ) {
	const float d = hi - lo;
	if ( tpAbs( d ) < 1.e-12f )
		return x >= hi ? 1.f : 0.f;
	const float t = tpSaturate( ( x - lo ) / d );
	return t * t * ( 3.f - 2.f * t );
}

inline uint16_t packU16Range( float val, float minV, float maxV ) {
	const float t = tpSaturate( ( val - minV ) / tpMax( 1.e-6f, maxV - minV ) );
	return static_cast<uint16_t>( t * 65535.f + 0.5f );
}

inline float unpackU16Range( uint16_t q, float minV, float maxV ) {
	return minV + ( static_cast<float>( q ) * ( 1.f / 65535.f ) ) * ( maxV - minV );
}

inline uint16_t packU12Range( float val, float minV, float maxV ) {
	const float t = tpSaturate( ( val - minV ) / tpMax( 1.e-6f, maxV - minV ) );
	return static_cast<uint16_t>( static_cast<uint32_t>( t * 4095.f + 0.5f ) & 0x0FFFu );
}

inline float unpackU12Range( uint16_t q, float minV, float maxV ) {
	return minV + ( static_cast<float>( q & 0x0FFFu ) * ( 1.f / 4095.f ) ) * ( maxV - minV );
}

inline void packTemperature28( float temperatureK, ORRA_TP_THREAD uint16_t& outHi16,
							   ORRA_TP_THREAD uint16_t& outLo12 ) {
	const float clamped = tpClamp( temperatureK, kThermoTempMinK, kThermoTempMaxK );
	const float invStep = 65535.f / ( kThermoTempMaxK - kThermoTempMinK );
	const float scaled = tpClamp( ( clamped - kThermoTempMinK ) * invStep, 0.f, 65535.f );
	uint32_t hi = static_cast<uint32_t>( scaled );
	uint32_t lo = 0u;
	if ( hi >= 65535u ) {
		hi = 65535u;
		lo = 0u;
	} else {
		const float frac = tpClamp( scaled - static_cast<float>( hi ), 0.f, 1.f );
		lo = static_cast<uint32_t>( frac * 4096.f + 0.5f );
		if ( lo >= 4096u ) {
			lo = 0u;
			++hi;
		}
	}
	outHi16 = static_cast<uint16_t>( hi );
	outLo12 = static_cast<uint16_t>( lo & 0x0FFFu );
}

inline float unpackTemperature28( uint16_t hi16, uint16_t lo12 ) {
	const float step = ( kThermoTempMaxK - kThermoTempMinK ) * ( 1.f / 65535.f );
	const float frac = static_cast<float>( lo12 & 0x0FFFu ) * ( 1.f / 4096.f );
	return kThermoTempMinK + ( static_cast<float>( hi16 ) + frac ) * step;
}

// Buck (1981) saturation vapor pressure of pure liquid water (Pa) over [-30 C .. +120 C].
inline float buckWaterSaturationVaporPa( float tempC ) {
	const float tc = tpClamp( tempC, -30.f, 120.f );
	return 611.21f * tpExp( ( 18.678f - tc * ( 1.f / 234.5f ) ) * tc / ( 257.14f + tc ) );
}

} // namespace thermo_detail

// Pack / unpack helpers for the 16-byte ThermoPhaseState.
inline float unpackTemperatureK( const ThermoPhaseState s ) {
	return thermo_detail::unpackTemperature28( s.temperatureQ,
											   static_cast<uint16_t>( s.tempSubStressLoQ & 0x0FFFu ) );
}
inline float unpackWetness01( const ThermoPhaseState s ) {
	return thermo_detail::unpackU16Range( s.wetnessQ, 0.f, 1.f );
}
inline float unpackFrostMm( const ThermoPhaseState s ) {
	return thermo_detail::unpackU16Range( s.frostMmQ, 0.f, kThermoFrostMaxMm );
}
inline float unpackChar01( const ThermoPhaseState s ) {
	return thermo_detail::unpackU16Range( s.charQ, 0.f, 1.f );
}
inline float unpackOxideNm( const ThermoPhaseState s ) {
	return thermo_detail::unpackU16Range( s.oxideNmQ, 0.f, kThermoOxideMaxNm );
}
inline float unpackStress01( const ThermoPhaseState s ) {
	const uint16_t stress12 = static_cast<uint16_t>( ( ( s.tempSubStressLoQ >> 12u ) & 0x000Fu ) |
													 ( ( s.stressHiHardQ & 0x00FFu ) << 4u ) );
	return thermo_detail::unpackU12Range( stress12, 0.f, 1.f );
}
inline float unpackQuenchHardness01( const ThermoPhaseState s ) {
	const uint16_t hard12 =
		static_cast<uint16_t>( ( ( s.stressHiHardQ >> 8u ) & 0x00FFu ) | ( ( s.hardHiOilQ & 0x000Fu ) << 8u ) );
	return thermo_detail::unpackU12Range( hard12, 0.f, 1.f );
}
inline float unpackOilNm( const ThermoPhaseState s ) {
	const uint16_t oil12 = static_cast<uint16_t>( ( s.hardHiOilQ >> 4u ) & 0x0FFFu );
	return thermo_detail::unpackU12Range( oil12, 0.f, kThermoOilMaxNm );
}

inline ThermoPhaseState packThermoPhaseState( float temperatureK, float wetness01, float frostMm, float char01,
											  float oxideNm, float stress01, float quenchHardness01,
											  float oilNm ) {
	ThermoPhaseState s{};
	uint16_t tempHi = 0u;
	uint16_t tempLo = 0u;
	thermo_detail::packTemperature28( temperatureK, tempHi, tempLo );
	const uint16_t stress12 = thermo_detail::packU12Range( stress01, 0.f, 1.f );
	const uint16_t hard12 = thermo_detail::packU12Range( quenchHardness01, 0.f, 1.f );
	const uint16_t oil12 = thermo_detail::packU12Range( oilNm, 0.f, kThermoOilMaxNm );
	s.temperatureQ = tempHi;
	s.wetnessQ = thermo_detail::packU16Range( wetness01, 0.f, 1.f );
	s.frostMmQ = thermo_detail::packU16Range( frostMm, 0.f, kThermoFrostMaxMm );
	s.charQ = thermo_detail::packU16Range( char01, 0.f, 1.f );
	s.oxideNmQ = thermo_detail::packU16Range( oxideNm, 0.f, kThermoOxideMaxNm );
	s.tempSubStressLoQ = static_cast<uint16_t>( ( tempLo & 0x0FFFu ) | ( ( stress12 & 0x000Fu ) << 12u ) );
	s.stressHiHardQ =
		static_cast<uint16_t>( ( ( stress12 >> 4u ) & 0x00FFu ) | ( ( hard12 & 0x00FFu ) << 8u ) );
	s.hardHiOilQ = static_cast<uint16_t>( ( ( hard12 >> 8u ) & 0x000Fu ) | ( ( oil12 & 0x0FFFu ) << 4u ) );
	return s;
}

// ============================================================================
// Exact Planck Blackbody Spectral -> Linear sRGB Incandescence (> 750 K)
// ============================================================================
inline TpVec3 evaluatePlanckBlackbodyRgb( float temperatureK, float emissivity, float incandescenceMinK = 750.f,
										  float radianceScale = 1.f ) {
	using namespace thermo_detail;
	if ( temperatureK <= incandescenceMinK || emissivity <= 0.f )
		return TpVec3{ 0.f, 0.f, 0.f };

	// Smooth onset envelope over [incandescenceMinK, incandescenceMinK + 25 K] so glow
	// is strictly zero at/below 750 K and C1-continuous above 750 K.
	const float gate = tpSmoothstep( incandescenceMinK, incandescenceMinK + 25.f, temperatureK );

	// 8 visible spectral bands (415..695 nm, dLambda = 40 nm) weighted by CIE 1931 2-deg CMF.
	const float lambdasNm[8] = { 415.f, 455.f, 495.f, 535.f, 575.f, 615.f, 655.f, 695.f };
	const float xBar[8] = { 0.0776f, 0.3187f, 0.0147f, 0.2257f, 0.8425f, 0.9384f, 0.2187f, 0.0158f };
	const float yBar[8] = { 0.0022f, 0.0480f, 0.2586f, 0.9149f, 0.9154f, 0.4412f, 0.0816f, 0.0057f };
	const float zBar[8] = { 0.3713f, 1.7441f, 0.3533f, 0.0298f, 0.0018f, 0.0002f, 0.0000f, 0.0000f };

	// Exact Planck second radiation constant c2 = h*c/k_B = 1.43877688e7 nm*K.
	const float c2NmK = 1.43877688e7f;
	const float invT = 1.f / tpMax( 300.f, temperatureK );
	// Scale factor converting B(lambda, T)*dLambda*683 into HDR engine radiance units
	// (calibrated so 1200 K steel glows ~15 HDR linear units, 850 K cherry red ~0.04).
	const float spectralGain = 1.19104297e-16f * 4.0e-8f * 683.0f * 0.05f * emissivity * gate * radianceScale;

	float X = 0.f, Y = 0.f, Z = 0.f;
	for ( int i = 0; i < 8; ++i ) {
		const float lamNm = lambdasNm[i];
		const float lamM = lamNm * 1.e-9f;
		const float lam5 = lamM * lamM * lamM * lamM * lamM;
		const float expo = ( c2NmK * invT ) / lamNm;
		if ( expo > 75.f )
			continue;
		const float denom = tpMax( 1.e-6f, tpExp( expo ) - 1.f );
		const float rad = spectralGain / ( lam5 * denom );
		X += rad * xBar[i];
		Y += rad * yBar[i];
		Z += rad * zBar[i];
	}

	// CIE XYZ -> linear Rec.709 / sRGB (IEC 61966-2-1 exact matrix).
	const float r = tpMax( 0.f, 3.2406f * X - 1.5372f * Y - 0.4986f * Z );
	const float g = tpMax( 0.f, -0.9689f * X + 1.8758f * Y + 0.0415f * Z );
	const float b = tpMax( 0.f, 0.0557f * X - 0.2040f * Y + 1.0570f * Z );
	return TpVec3{ r, g, b };
}

// ============================================================================
// Unified Thin-Film Interference RGB Reflectance (delegates to SpectralOptics.h)
// Zero duplicated Airy implementation; single source of truth in SpectralOptics.h.
// ============================================================================
inline TpVec3 evaluateBelcourThinFilmRgb( float filmThicknessNm, float filmIor, float subIorN, float subIorK,
										  float cosTheta ) {
	const engine::color::optics::OpticsF3 rgb = engine::color::optics::evalAiryThinFilmRgb(
		cosTheta, filmThicknessNm, 1.0f, filmIor, subIorN, subIorK );
	return TpVec3{ rgb.x, rgb.y, rgb.z };
}

// ============================================================================
// Unified Live Coupled Thermomechanical & Chemical Phase-State Step
// Runs identically on 18-core ARM64 CPU and 40-core Metal GPU!
// ============================================================================
inline ThermoCoupledOutput stepThermoPhaseElement( ORRA_TP_THREAD ThermoPhaseState& state,
												   const ThermoMaterialDesc mat, const ThermoEnvForcing env,
												   float globalDtScale = 1.f,
												   float blackbodyRadianceScale = 1.f ) {
	using namespace thermo_detail;

	const float dtS = tpMax( 0.f, env.convViewMatDt.w * tpMax( 0.f, globalDtScale ) );
	float T = unpackTemperatureK( state );
	float wetness = unpackWetness01( state );
	float frostMm = unpackFrostMm( state );
	float char01 = unpackChar01( state );
	float oxideNm = unpackOxideNm( state );
	float stress01 = unpackStress01( state );
	float quenchHard01 = unpackQuenchHardness01( state );
	float oilNm = unpackOilNm( state );

	const float Tprev = T;
	const float ambientK = tpClamp( env.tempHeatRainQuench.x, kThermoTempMinK, kThermoTempMaxK );
	const float extHeatFlux = env.tempHeatRainQuench.y;
	const float rainFluxKgM2S = tpMax( 0.f, env.tempHeatRainQuench.z );
	const float quenchFluxKgM2S = tpMax( 0.f, env.tempHeatRainQuench.w );
	const float hConv = tpMax( 0.f, env.convViewMatDt.x );
	const float ndotv = tpClamp( env.convViewMatDt.y, 0.05f, 1.f );
	const float refFilmMassKgM2 = tpMax( 0.05f, mat.refLiquidFilmMm * kThermoWaterDensityKgPerM2Mm );
	const float heatCap = tpMax( 200.f, mat.arealHeatCapacityJm2K );

	float steamFluxKgM2S = 0.f;
	float smokeFluxKgM2S = 0.f;
	float heatReleaseWm2 = 0.f;

	if ( dtS > 1.e-7f ) {
		// 1. Incoming rain adds liquid surface film (wetness01) before thermal balance.
		if ( rainFluxKgM2S > 0.f && T < kThermoBoilKelvin ) {
			wetness = tpSaturate( wetness + ( rainFluxKgM2S * dtS ) / refFilmMassKgM2 );
		}

		// 2. Active boiling / water quenching when hot surface contacts water (> 373.15 K).
		const float totalWaterHit = quenchFluxKgM2S + ( T >= kThermoBoilKelvin ? rainFluxKgM2S : 0.f );
		float qQuenchWm2 = 0.f;
		if ( T > kThermoBoilKelvin && ( totalWaterHit > 0.f || wetness > 0.f ) ) {
			const float availWaterFlux = totalWaterHit + ( wetness * refFilmMassKgM2 ) / tpMax( dtS, 1.e-4f );
			// Nucleate boiling ramp + gentle Leidenfrost modulation at extreme superheat.
			const float superheat = T - kThermoBoilKelvin;
			const float boilEff = tpSmoothstep( 0.f, 30.f, superheat ) *
								  ( 0.50f + 0.50f / ( 1.f + tpMax( 0.f, ( T - 573.15f ) / 400.f ) ) );
			const float energyPerKg =
				kThermoLatentHeatVaporJkg +
				kThermoWaterSpecificHeatJkgK * tpMax( 0.f, kThermoBoilKelvin - kThermoRefKelvin );
			const float maxBoilFlux = ( ( T - kThermoBoilKelvin ) * heatCap ) / tpMax( 1.f, energyPerKg * dtS );
			steamFluxKgM2S = tpMin( availWaterFlux * boilEff, maxBoilFlux );
			qQuenchWm2 = -steamFluxKgM2S * energyPerKg;
			// Boil away any existing liquid film first.
			const float filmEvapMass = tpMin( wetness * refFilmMassKgM2, steamFluxKgM2S * dtS );
			wetness = tpSaturate( wetness - filmEvapMass / refFilmMassKgM2 );
		}

		// 3. Combustible timber/textile pyrolysis charring above ignitionTempK.
		if ( ( mat.materialClass == ThermoClassCombustibleTimber ||
			   mat.materialClass == ThermoClassCombustibleTextile ) &&
			 mat.pyrolysisRatePerS > 0.f && T > mat.ignitionTempK && char01 < 0.999f ) {
			const float arrh = tpExp( tpClamp( -4200.f * ( 1.f / T - 1.f / 700.f ), -20.f, 4.f ) );
			const float wetSuppress = tpMax( 0.05f, 1.f - 0.85f * wetness );
			const float rate = mat.pyrolysisRatePerS * arrh * wetSuppress * ( 1.f - char01 );
			const float dChar = tpMin( 1.f - char01, rate * dtS );
			char01 = tpSaturate( char01 + dChar );
			const float effectiveRate = dChar / tpMax( dtS, 1.e-5f );
			smokeFluxKgM2S = effectiveRate * 0.18f;
			heatReleaseWm2 = effectiveRate * 48000.f; // Exothermic flaming/smoldering heat release (W/m^2)
		}

		// 4. Convective + Stefan-Boltzmann radiative + external + quench + exothermic heat balance.
		const float T2 = T * T;
		const float Tamb2 = ambientK * ambientK;
		const float qConv = hConv * ( ambientK - T );
		const float qRad = mat.emissivity * kThermoStefanBoltzmann * ( Tamb2 * Tamb2 - T2 * T2 );
		// Char layer insulates external conductive/convective flux slightly as it thickens.
		const float charShield = 1.f - 0.35f * char01;
		const float qNet = ( qConv + extHeatFlux ) * charShield + qRad + qQuenchWm2 + heatReleaseWm2;
		float dE = qNet * dtS; // J/m^2

		// 5. Exact Enthalpy-Conserving Latent-Heat Phase Change at 273.15 K (L_f = 334 kJ/kg)!
		//    Produces a real constant-temperature freezing plateau while liquid film turns into black ice.
		if ( dE < 0.f ) {
			float coolE = -dE;
			if ( T > kThermoFreezeKelvin ) {
				const float eToFreeze = ( T - kThermoFreezeKelvin ) * heatCap;
				if ( coolE <= eToFreeze ) {
					T -= coolE / heatCap;
					coolE = 0.f;
				} else {
					T = kThermoFreezeKelvin;
					coolE -= eToFreeze;
				}
			}
			if ( coolE > 0.f && wetness > 1.e-6f && T <= kThermoFreezeKelvin + 0.05f ) {
				const float liquidMassKgM2 = wetness * refFilmMassKgM2;
				const float maxFreezeMass = coolE / kThermoLatentHeatFusionJkg;
				const float dmFreeze = tpMin( liquidMassKgM2, maxFreezeMass );
				wetness = tpSaturate( ( liquidMassKgM2 - dmFreeze ) / refFilmMassKgM2 );
				frostMm = tpClamp( frostMm + dmFreeze / kThermoIceDensityKgPerM2Mm, 0.f, kThermoFrostMaxMm );
				coolE = tpMax( 0.f, coolE - dmFreeze * kThermoLatentHeatFusionJkg );
				// Pin temperature at exact melting/freezing isotherm while phase change is active.
				if ( wetness > 1.e-5f )
					T = kThermoFreezeKelvin;
			}
			if ( coolE > 0.f ) {
				T -= coolE / heatCap;
			}
		} else if ( dE > 0.f ) {
			float warmE = dE;
			if ( T < kThermoFreezeKelvin ) {
				const float eToMelt = ( kThermoFreezeKelvin - T ) * heatCap;
				if ( warmE <= eToMelt ) {
					T += warmE / heatCap;
					warmE = 0.f;
				} else {
					T = kThermoFreezeKelvin;
					warmE -= eToMelt;
				}
			}
			if ( warmE > 0.f && frostMm > 1.e-6f && T >= kThermoFreezeKelvin - 0.05f ) {
				const float iceMassKgM2 = frostMm * kThermoIceDensityKgPerM2Mm;
				const float maxMeltMass = warmE / kThermoLatentHeatFusionJkg;
				const float dmMelt = tpMin( iceMassKgM2, maxMeltMass );
				frostMm =
					tpClamp( ( iceMassKgM2 - dmMelt ) / kThermoIceDensityKgPerM2Mm, 0.f, kThermoFrostMaxMm );
				wetness = tpSaturate( wetness + dmMelt / refFilmMassKgM2 );
				warmE = tpMax( 0.f, warmE - dmMelt * kThermoLatentHeatFusionJkg );
				if ( frostMm > 1.e-5f )
					T = kThermoFreezeKelvin;
			}
			if ( warmE > 0.f ) {
				T += warmE / heatCap;
			}
		}

		T = tpClamp( T, kThermoTempMinK, kThermoTempMaxK );

		// 6. Wagner-Arrhenius thermal oxide growth on heated steel/metal (T > 440 K).
		if ( mat.materialClass == ThermoClassMetalSteel && mat.oxidePreExpNm2S > 0.f && T > 440.f ) {
			const float Tmid = 0.5f * ( Tprev + T );
			const float kOx = mat.oxidePreExpNm2S * tpExp( -mat.oxideActivationK / tpMax( 300.f, Tmid ) );
			const float ox2 = oxideNm * oxideNm + kOx * dtS;
			oxideNm = tpClamp( tpSqrt( ox2 ), 0.f, kThermoOxideMaxNm );
		}

		// 7. Martensitic quench hardening & thermal shock stress on rapid cooling from hot steel.
		const float coolRateKPerS = tpMax( 0.f, ( Tprev - T ) / tpMax( dtS, 1.e-5f ) );
		if ( mat.materialClass == ThermoClassMetalSteel ) {
			if ( Tprev > mat.austenitizeTempK && coolRateKPerS > mat.criticalQuenchRateKPerS ) {
				const float quenchDrive =
					tpSaturate( ( coolRateKPerS - mat.criticalQuenchRateKPerS ) / 150.f ) *
					tpSmoothstep( mat.austenitizeTempK, mat.austenitizeTempK + 180.f, Tprev );
				const float dMart = quenchDrive * tpMin( 1.f, dtS * 2.2f );
				quenchHard01 = tpSaturate( quenchHard01 + dMart );
				stress01 = tpSaturate( stress01 + dMart * 0.75f );
			} else if ( T > mat.austenitizeTempK + 100.f ) {
				// Re-heating above austenitizing temperature slowly anneals prior martensite & stress.
				const float anneal = tpSaturate( dtS * 0.25f );
				quenchHard01 = tpMax( 0.f, quenchHard01 * ( 1.f - anneal ) );
				stress01 = tpMax( 0.f, stress01 * ( 1.f - anneal ) );
			} else {
				// Gentle elastic stress relaxation at steady temperature.
				stress01 = tpMax( 0.f, stress01 * tpExp( -0.05f * dtS ) );
			}
		} else {
			// Thermal shock stress on brittle stone/masonry under steep temperature gradients.
			if ( coolRateKPerS > 40.f )
				stress01 = tpSaturate( stress01 + ( coolRateKPerS - 40.f ) * 0.001f * dtS );
			else
				stress01 = tpMax( 0.f, stress01 * tpExp( -0.08f * dtS ) );
		}

		// Burn off surface oil film above 550 K.
		if ( oilNm > 0.f && T > 550.f ) {
			oilNm = tpMax( 0.f, oilNm * tpExp( -0.8f * dtS ) );
		}
	}

	// Repack updated 16-byte state.
	state = packThermoPhaseState( T, wetness, frostMm, char01, oxideNm, stress01, quenchHard01, oilNm );

	// ========================================================================
	// Evaluate Coupled Optical, Mechanical, Fluid & Thermal Outputs
	// ========================================================================
	// A. Planck blackbody incandescence (> 750 K).
	const TpVec3 emissive =
		evaluatePlanckBlackbodyRgb( T, mat.emissivity, mat.incandescenceMinK, blackbodyRadianceScale );

	// B. Belcour / Airy thin-film F0 (steel oxide temper colors or oil-slick film).
	TpVec3 thinFilmF0{ 0.04f, 0.04f, 0.04f };
	if ( mat.materialClass == ThermoClassMetalSteel ) {
		thinFilmF0 = evaluateBelcourThinFilmRgb( oxideNm, mat.oxideFilmIor, mat.substrateIorN,
												 mat.substrateIorK, ndotv );
	} else if ( oilNm > 2.f ) {
		thinFilmF0 = evaluateBelcourThinFilmRgb( oilNm, 1.48f, mat.substrateIorN, mat.substrateIorK, ndotv );
	} else {
		const float r0 = ( ( mat.substrateIorN - 1.f ) * ( mat.substrateIorN - 1.f ) +
						   mat.substrateIorK * mat.substrateIorK ) /
						 tpMax( 1.e-5f, ( mat.substrateIorN + 1.f ) * ( mat.substrateIorN + 1.f ) +
											mat.substrateIorK * mat.substrateIorK );
		thinFilmF0 = TpVec3{ r0, r0, r0 };
	}

	// C. Johnson-Cook thermal yield-stress softening + martensitic room-temp boost.
	const float tStar =
		tpClamp( ( T - kThermoRefKelvin ) / tpMax( 100.f, mat.meltTempK - kThermoRefKelvin ), 0.f, 0.995f );
	const float jcSoft = tpMax( 0.01f, 1.f - tpPow( tStar, tpMax( 0.25f, mat.jcThermalExponent ) ) );
	const float martensiteBoost = 1.f + 0.55f * quenchHard01 * ( 1.f - tStar );
	const float yieldStressPa = mat.baseYieldStressPa * jcSoft * martensiteBoost;

	// D. Brittleness (rises sharply on martensitic quench + thermal shock stress + heavy char).
	const float brittleness01 =
		tpSaturate( mat.baseBrittleness01 + 0.62f * quenchHard01 + 0.18f * stress01 + 0.25f * char01 );

	// E. Black-ice coverage, dynamic friction & surface roughness coupling.
	const float iceCover = tpSmoothstep( 0.03f, 0.25f, frostMm );
	const float wetOrDryFric = tpMix( mat.dryFriction, mat.wetFriction, wetness );
	const float dynamicFriction = tpMix( wetOrDryFric, mat.blackIceFriction, iceCover );

	const float charRough = tpMix( mat.baseRoughness, 0.95f, char01 );
	const float wetRough = tpMix( charRough, tpMax( 0.08f, charRough * 0.45f ), wetness * 0.85f );
	const float effRoughness = tpClamp( tpMix( wetRough, mat.blackIceRoughness, iceCover ), 0.02f, 0.98f );

	// F. Thermal conductivity (char insulates!) & albedo multiplier (wet + char darkening).
	const float effConductivity = mat.thermalConductivityWmK * ( 1.f - 0.72f * char01 );
	const float albedoScale = tpClamp( ( 1.f - 0.38f * wetness ) * ( 1.f - 0.88f * char01 ), 0.06f, 1.f );

	ThermoCoupledOutput out{};
	out.emissiveAndAlbedoScale = TpVec4{ emissive.x, emissive.y, emissive.z, albedoScale };
	out.thinFilmF0AndRoughness = TpVec4{ thinFilmF0.x, thinFilmF0.y, thinFilmF0.z, effRoughness };
	out.yieldFricBritCond = TpVec4{ yieldStressPa, dynamicFriction, brittleness01, effConductivity };
	out.steamSmokeHeatTemp = TpVec4{ steamFluxKgM2S, smokeFluxKgM2S, heatReleaseWm2, T };
	return out;
}

// ============================================================================
// Sub-Boiling Penman Evaporation & Chemical Phase Transitions
// (Coagulation / Salt Efflorescence / Corrosive Acid Etch / Desiccation)
// ============================================================================

// Companion 32-byte live liquid/chemical phase-state record paired with 16 B ThermoPhaseState.
struct ThermoChemicalPhaseState {
	uint32_t speciesId;			// LiquidSpeciesKind or custom catalog ID
	float filmMassKgM2;			// Active surface liquid film mass (kg/m^2)
	float ageSec;				// Elapsed chemical aging / exposure time (s)
	float gelCoagulation01;		// [0..1] fibrin / polymer coagulation gel fraction
	float efflorescenceCrust01; // [0..1] precipitated halite / salt crust coverage
	float acidEtchDamage01;		// [0..1] irreversible corrosive acid surface etching
	float desiccationCrack01;	// [0..1] mud / crust drying shrinkage cracking
	float evaporatedMassKgM2;	// Cumulative evaporated solvent mass (kg/m^2)
};
static_assert( sizeof( ThermoChemicalPhaseState ) == 32, "ThermoChemicalPhaseState must be 32 bytes" );

// Extended 64-byte environmental forcing adding humidity, wind, net radiation & species supply.
struct ThermoSpeciesEnvForcing {
	ThermoEnvForcing baseEnv; // 32 B
	TpVec4
		rhWindRadSolute; // x=rh01, y=windSpeedMps, z=netRadiationWm2, w=soluteFracOverride (<0=species default)
	TpVec4 supplyShearPressPad; // x=speciesSupplyKgM2S, y=shearRatePerS, z=ambientPressurePa, w=reserved
};
static_assert( sizeof( ThermoSpeciesEnvForcing ) == 64, "ThermoSpeciesEnvForcing must be 64 bytes" );

// Extended 96-byte coupled output adding Penman evaporation & chemical phase states.
struct ThermoSpeciesCoupledOutput {
	ThermoCoupledOutput baseOut; // 64 B
	TpVec4
		evapCoagEfflorEtch; // x=penmanEvapKgM2S, y=gelCoagulation01, z=efflorescenceCrust01, w=acidEtchDamage01
	TpVec4 viscRoughCrackIor; // x=effectiveViscosityPaS, y=crustRoughness, z=desiccationCrack01, w=effectiveIor
};
static_assert( sizeof( ThermoSpeciesCoupledOutput ) == 96, "ThermoSpeciesCoupledOutput must be 96 bytes" );

// GPU batch uniform block for species-coupled thermomechanical stepping (32 bytes exact).
struct ThermoSpeciesBatchParams {
	uint32_t elementCount;
	uint32_t materialCount;
	uint32_t speciesCount;
	uint32_t reserved0;
	float globalDtScale;
	float blackbodyRadianceScale;
	float pad0;
	float pad1;
};
static_assert( sizeof( ThermoSpeciesBatchParams ) == 32, "ThermoSpeciesBatchParams must be 32 bytes" );

// Penman (1948) combination sub-boiling evaporation mass flux [kg/(m^2*s)] adapted to arbitrary species.
// Returns 0 at/below freezing or when saturated with zero radiative/vapor deficit drive.
inline float computePenmanEvaporationRateKgM2S( float surfaceTempK, float ambientTempK,
												float relativeHumidity01, float windSpeedMps,
												float netRadiationWm2,
												const engine::physics::thermo::LiquidSpeciesGpu sp ) {
	using namespace thermo_detail;
	using namespace engine::physics::thermo;

	if ( sp.volatilityScale <= 1.e-6f || sp.vaporPressure20CPa <= 1.e-4f || surfaceTempK <= sp.freezingTempK ) {
		return 0.f;
	}
	const float tSurfC = surfaceTempK - kThermoFreezeKelvin;
	const float tAmbC = ambientTempK - kThermoFreezeKelvin;
	const float scaleRatio = tpMax( 0.f, sp.vaporPressure20CPa ) * ( 1.f / 2338.8f );

	const float esSurf = buckWaterSaturationVaporPa( tSurfC ) * scaleRatio;
	const float esSurfHi = buckWaterSaturationVaporPa( tSurfC + 0.5f ) * scaleRatio;
	const float deltaSlope = tpMax( 0.f, ( esSurfHi - esSurf ) * 2.f );

	const bool isAqueous =
		( ( sp.flags & kLiquidFlagHydrophobicOil ) == 0u ) && ( sp.speciesId != kLiquidSpeciesEthanolSolvent );
	const float ea =
		isAqueous ? ( tpSaturate( relativeHumidity01 ) * buckWaterSaturationVaporPa( tAmbC ) * scaleRatio )
				  : 0.f;
	const float vpdPa = tpMax( 0.f, esSurf - ea );

	const float gammaPaK = 66.5f;
	const float lvJkg = isAqueous ? kThermoLatentHeatVaporJkg : 853000.f;
	const float denom = tpMax( deltaSlope + gammaPaK, 1.e-4f );
	const float windFn =
		( 2.6e-8f + 1.6e-8f * tpMax( 0.f, windSpeedMps ) ) * tpClamp( sp.volatilityScale, 0.f, 10.f );
	const float eAero = ( gammaPaK / denom ) * windFn * vpdPa;

	float eRad = 0.f;
	if ( netRadiationWm2 > 0.f && ( vpdPa > 0.f || !isAqueous || relativeHumidity01 < 0.999f ) ) {
		eRad = ( deltaSlope / denom ) * ( netRadiationWm2 / lvJkg ) * tpClamp( sp.volatilityScale, 0.f, 4.f );
	}
	return tpMax( 0.f, eAero + eRad );
}

// Advances both 16 B ThermoPhaseState and 32 B ThermoChemicalPhaseState in lockstep with
// sub-boiling Penman evaporation (including evaporative cooling), coagulation, salt efflorescence,
// and corrosive acid-etch phase transitions (identical CPU C++20 & Metal 3.1).
inline ThermoSpeciesCoupledOutput stepThermoSpeciesPhaseElement(
	ORRA_TP_THREAD ThermoPhaseState& state, ORRA_TP_THREAD ThermoChemicalPhaseState& chem,
	const ThermoMaterialDesc mat, const engine::physics::thermo::LiquidSpeciesGpu sp,
	const ThermoSpeciesEnvForcing env, float globalDtScale = 1.f, float blackbodyRadianceScale = 1.f ) {
	using namespace thermo_detail;
	using namespace engine::physics::thermo;

	const float dtS = tpMax( 0.f, env.baseEnv.convViewMatDt.w * tpMax( 0.f, globalDtScale ) );
	const float refFilmMassKgM2 = tpMax( 0.05f, mat.refLiquidFilmMm * kThermoWaterDensityKgPerM2Mm );
	const float heatCap = tpMax( 200.f, mat.arealHeatCapacityJm2K );
	const float ambientK = tpClamp( env.baseEnv.tempHeatRainQuench.x, kThermoTempMinK, kThermoTempMaxK );
	const float rh01 = tpSaturate( env.rhWindRadSolute.x );
	const float windMps = tpMax( 0.f, env.rhWindRadSolute.y );
	const float netRadWm2 = env.rhWindRadSolute.z;
	const float shearRate = tpMax( 0.f, env.supplyShearPressPad.y );

	chem.speciesId = sp.speciesId;
	chem.filmMassKgM2 = tpMax( 0.f, chem.filmMassKgM2 + tpMax( 0.f, env.supplyShearPressPad.x ) * dtS );
	if ( chem.filmMassKgM2 > 1.e-6f ) {
		const float syncWet = tpSaturate( chem.filmMassKgM2 / refFilmMassKgM2 );
		const float curWet = unpackWetness01( state );
		if ( syncWet > curWet ) {
			state =
				packThermoPhaseState( unpackTemperatureK( state ), syncWet, unpackFrostMm( state ),
									  unpackChar01( state ), unpackOxideNm( state ), unpackStress01( state ),
									  unpackQuenchHardness01( state ), unpackOilNm( state ) );
		}
	}

	// 1. Run canonical thermomechanical phase step (boiling, freezing plateau, pyrolysis, oxide, martensite).
	ThermoCoupledOutput baseOut =
		stepThermoPhaseElement( state, mat, env.baseEnv, globalDtScale, blackbodyRadianceScale );

	float T = unpackTemperatureK( state );
	float wetness = unpackWetness01( state );
	float frostMm = unpackFrostMm( state );
	float char01 = unpackChar01( state );
	float oxideNm = unpackOxideNm( state );
	float stress01 = unpackStress01( state );
	float quenchHard01 = unpackQuenchHardness01( state );
	float oilNm = unpackOilNm( state );

	// Account for boiling loss if active.
	if ( baseOut.steamSmokeHeatTemp.x > 0.f && dtS > 0.f ) {
		const float boilLoss = tpMin( chem.filmMassKgM2, baseOut.steamSmokeHeatTemp.x * dtS );
		chem.filmMassKgM2 = tpMax( 0.f, chem.filmMassKgM2 - boilLoss );
		chem.evaporatedMassKgM2 += boilLoss;
	}

	// 2. Sub-boiling Penman evaporation & latent evaporative cooling.
	float penmanActualKgM2S = 0.f;
	if ( dtS > 1.e-7f && chem.filmMassKgM2 > 1.e-6f && T < sp.boilingTempK ) {
		const float penmanRate = computePenmanEvaporationRateKgM2S( T, ambientK, rh01, windMps, netRadWm2, sp );
		const float dmEvap = tpMin( chem.filmMassKgM2, penmanRate * dtS );
		if ( dmEvap > 0.f ) {
			penmanActualKgM2S = dmEvap / dtS;
			chem.filmMassKgM2 = tpMax( 0.f, chem.filmMassKgM2 - dmEvap );
			chem.evaporatedMassKgM2 += dmEvap;
			const bool isAqueous = ( ( sp.flags & kLiquidFlagHydrophobicOil ) == 0u ) &&
								   ( sp.speciesId != kLiquidSpeciesEthanolSolvent );
			const float lvJkg = isAqueous ? kThermoLatentHeatVaporJkg : 853000.f;
			T = tpClamp( T - ( dmEvap * lvJkg ) / heatCap, kThermoTempMinK, kThermoTempMaxK );
			wetness = tpSaturate( chem.filmMassKgM2 / refFilmMassKgM2 );
		}
	} else if ( chem.filmMassKgM2 <= 1.e-6f && env.baseEnv.tempHeatRainQuench.z <= 0.f ) {
		wetness = 0.f;
	}

	// 3. Advance chemical age and phase transitions (coagulation, efflorescence, acid etch, desiccation).
	if ( dtS > 0.f && ( chem.filmMassKgM2 > 1.e-6f || chem.evaporatedMassKgM2 > 1.e-6f ) ) {
		chem.ageSec += dtS;
	}
	const float tempC = T - kThermoFreezeKelvin;
	const SpeciesAgeOptics aged = evalSpeciesAgeOptics( sp, chem.ageSec, tempC, rh01, wetness );

	if ( ( sp.flags & kLiquidFlagCoagulates ) != 0u ) {
		chem.gelCoagulation01 = tpSaturate( tpMax( chem.gelCoagulation01, aged.gelFrac01 ) );
	}
	if ( ( sp.flags & kLiquidFlagEfflorescent ) != 0u ) {
		const float solFrac =
			env.rhWindRadSolute.w >= 0.f ? tpSaturate( env.rhWindRadSolute.w ) : sp.efflorescenceSoluteFrac;
		const float saltMassKgM2 = chem.evaporatedMassKgM2 * solFrac;
		const float dryFrac = 1.f - wetness;
		const float targetEfflor = tpSaturate( ( saltMassKgM2 / 0.008f ) * ( 0.35f + 0.65f * dryFrac ) );
		chem.efflorescenceCrust01 = tpSaturate( tpMax( chem.efflorescenceCrust01, targetEfflor ) );
	}
	if ( ( sp.flags & kLiquidFlagCorrosiveEtch ) != 0u && sp.corrosiveEtchRatePerHr > 0.f && dtS > 0.f &&
		 chem.filmMassKgM2 > 1.e-6f ) {
		const float fTemp = tpExp( 0.06931472f * tpClamp( tempC - 20.f, -35.f, 60.f ) );
		const float wetDrive = tpSaturate( wetness + 0.25f );
		const float dEtch = ( sp.corrosiveEtchRatePerHr * ( 1.f / 3600.f ) ) * fTemp * wetDrive * dtS *
							( 1.f - chem.acidEtchDamage01 );
		chem.acidEtchDamage01 = tpSaturate( chem.acidEtchDamage01 + dEtch );
	}
	if ( ( sp.flags & kLiquidFlagDesiccationCracks ) != 0u && chem.evaporatedMassKgM2 > 1.e-5f ) {
		chem.desiccationCrack01 = tpSaturate( tpMax( chem.desiccationCrack01, aged.desiccationCrack01 ) );
	}

	// Update packed 16-byte ThermoPhaseState with cooled temperature & reduced liquid film wetness.
	state = packThermoPhaseState( T, wetness, frostMm, char01, oxideNm, stress01, quenchHard01, oilNm );

	// 4. Couple chemical transitions back into optical & mechanical outputs.
	const float effViscosity = evalEffectiveViscosityPaS( sp, shearRate, chem.gelCoagulation01, tempC );
	float effRough = baseOut.thinFilmF0AndRoughness.w;
	effRough = tpMix( effRough, aged.crustRoughness, chem.gelCoagulation01 * 0.75f );
	effRough = tpMix( effRough, speciesDriedCrustRoughness( sp ), chem.efflorescenceCrust01 );
	effRough =
		tpClamp( effRough + 0.35f * chem.acidEtchDamage01 + 0.08f * chem.desiccationCrack01, 0.02f, 0.99f );

	float effYield = baseOut.yieldFricBritCond.x * ( 1.f - 0.30f * chem.acidEtchDamage01 );
	float effFric = baseOut.yieldFricBritCond.y;
	if ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u && wetness > 0.01f ) {
		effFric = tpMax( 0.05f, effFric * ( 1.f - 0.55f * wetness ) );
	}
	effFric = tpMix( effFric, tpMax( effFric, mat.dryFriction * 0.92f ),
					 tpMax( chem.gelCoagulation01 * 0.65f, chem.efflorescenceCrust01 * 0.80f ) );
	const float effBrit = tpSaturate( baseOut.yieldFricBritCond.z + 0.25f * chem.acidEtchDamage01 );

	baseOut.thinFilmF0AndRoughness.w = effRough;
	baseOut.yieldFricBritCond.x = effYield;
	baseOut.yieldFricBritCond.y = effFric;
	baseOut.yieldFricBritCond.z = effBrit;
	baseOut.steamSmokeHeatTemp.x += penmanActualKgM2S;
	baseOut.steamSmokeHeatTemp.w = T;

	ThermoSpeciesCoupledOutput out{};
	out.baseOut = baseOut;
	out.evapCoagEfflorEtch =
		TpVec4{ penmanActualKgM2S, chem.gelCoagulation01, chem.efflorescenceCrust01, chem.acidEtchDamage01 };
	out.viscRoughCrackIor =
		TpVec4{ effViscosity, aged.crustRoughness, chem.desiccationCrack01, aged.effectiveIor };
	return out;
}

} // namespace frontier
} // namespace materials
} // namespace engine

#undef ORRA_TP_THREAD
#undef ORRA_TP_CONST
#endif // ORRA_ENGINE_MATERIALS_FRONTIER_THERMOMECHANICAL_PHASE_H
