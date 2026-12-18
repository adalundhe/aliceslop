#pragma once
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#define ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H

// Shared CPU (C++20) and Metal 3.1 Multi-Species Fluid Physics, Rheology,
// Chromatography, Chemistry & Aging ABI (`LiquidSpeciesGpu`, exact 192 bytes, 16-byte aligned).
// Every downstream fluid, surface-film, weathering, material, reflection, and caustic pass reads
// this single source of truth.

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

#ifdef __METAL_VERSION__
#define ORRA_LS_CONST static constant constexpr
#define ORRA_LS_THREAD thread
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_LS_CONST inline constexpr
#define ORRA_LS_THREAD
#endif

namespace engine {
namespace physics {
namespace thermo {

using LsF3 = engine::color::optics::OpticsF3;
using LsF4 = engine::color::optics::OpticsF4;

enum LiquidSpeciesKind : uint32_t {
	kLiquidSpeciesFreshWater = 0u,
	kLiquidSpeciesSeawaterBrine = 1u,
	kLiquidSpeciesArterialBlood = 2u,
	kLiquidSpeciesVenousBlood = 3u,
	kLiquidSpeciesCrudeMotorOil = 4u,
	kLiquidSpeciesRedWineTannin = 5u,
	kLiquidSpeciesCoffeeTannin = 6u,
	kLiquidSpeciesIronGallInk = 7u,
	kLiquidSpeciesMudSiltSlurry = 8u,
	kLiquidSpeciesVolcanicAshSlurry = 9u,
	kLiquidSpeciesPineResinSap = 10u,
	kLiquidSpeciesCorrosiveAcid = 11u,
	kLiquidSpeciesEthanolSolvent = 12u,
	kLiquidSpeciesSurfactantSoap = 13u,
	kLiquidSpeciesBuiltinCount = 14u,
};

enum LiquidSpeciesFlags : uint32_t {
	kLiquidFlagNone = 0u,
	kLiquidFlagNonNewtonian = 1u << 0u,
	kLiquidFlagCoagulates = 1u << 1u,
	kLiquidFlagHemoglobinAging = 1u << 2u,
	kLiquidFlagThinFilmIridescent = 1u << 3u,
	kLiquidFlagEfflorescent = 1u << 4u,
	kLiquidFlagDesiccationCracks = 1u << 5u,
	kLiquidFlagCorrosiveEtch = 1u << 6u,
	kLiquidFlagHydrophobicOil = 1u << 7u,
	kLiquidFlagWashableSoluble = 1u << 8u,
	kLiquidFlagOxidizesDark = 1u << 9u,
	kLiquidFlagSolventDegreaser = 1u << 10u,
};

ORRA_LS_CONST float kLiquidRefTempK = 293.15f;
ORRA_LS_CONST float kLiquidZeroCelsiusK = 273.15f;

// Exact 192-byte (12 x 16 B, 16-byte aligned) GPU POD descriptor for one physical liquid species.
// Natural 16-byte alignment is enforced identically in C++20 (simd_float4) and Metal 3.1 (float4).
struct LiquidSpeciesGpu {
	// Block 0 (bytes 0..15): Identity, flags, bulk inertia & high-shear viscosity
	uint32_t speciesId;
	uint32_t flags;
	float densityKgM3;
	float baseViscosityPaS;

	// Block 1 (bytes 16..31): Carreau-Yasuda / Herschel-Bulkley rheology
	float zeroShearViscosityPaS;
	float yieldStressPa;
	float powerLawIndexN;
	float relaxationTimeSec;

	// Block 2 (bytes 32..47): Surface tension & capillary contact-angle hysteresis
	float surfaceTensionNm;
	float dSigmaDtNmK;
	float contactAngleAdvDeg;
	float contactAngleRecDeg;

	// Block 3 (bytes 48..63): Volatility & thermodynamic phase boundaries
	float vaporPressure20CPa;
	float volatilityScale;
	float boilingTempK;
	float freezingTempK;

	// Block 4 (bytes 64..79): Optical dispersion, turbidity & thin-film interference
	float ior589;
	float abbeNumber;
	float turbidityScatterM;
	float thinFilmMaxNm;

	// Block 5 (bytes 80..95): xyz = fresh Beer-Lambert sigma_a [1/m], w = hematocrit / chromophore load [0..1]
	LsF4 absorptionFreshRgbLoad;

	// Block 6 (bytes 96..111): xyz = aged/oxidized sigma_a [1/m], w = aged/cured IOR
	LsF4 absorptionAgedRgbIor;

	// Block 7 (bytes 112..127): xyz = Kubelka-Munk stain K RGB, w = sorptionAffinity01 [0..1]
	LsF4 stainKRgbSorption;

	// Block 8 (bytes 128..143): xyz = Kubelka-Munk stain S RGB, w = waterWashoutSolubility01 [0..1]
	LsF4 stainSRgbWashout;

	// Block 9 (bytes 144..159): xyz = dried crust / efflorescence RGB, w = dried crust roughness [0..1]
	LsF4 driedCrustRgbRough;

	// Block 10 (bytes 160..175): Chromatography, coagulation, oxidation & Arrhenius viscosity kinetics
	float chromaRetardationRf;
	float coagulationRatePerS;
	float oxidationRatePerHr;
	float viscosityActivationK;

	// Block 11 (bytes 176..191): Efflorescence, desiccation, corrosion & coffee-ring pinning
	float efflorescenceSoluteFrac;
	float desiccationShrinkage01;
	float corrosiveEtchRatePerHr;
	float coffeeRingAffinity01;
};

static_assert( sizeof( LiquidSpeciesGpu ) == 192u, "LiquidSpeciesGpu must be exactly 192 bytes" );
static_assert( alignof( LiquidSpeciesGpu ) == 16u, "LiquidSpeciesGpu must be 16-byte aligned" );
#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<LiquidSpeciesGpu>, "LiquidSpeciesGpu must be GPU POD" );
static_assert( offsetof( LiquidSpeciesGpu, absorptionFreshRgbLoad ) == 80u, "Block 5 offset check" );
static_assert( offsetof( LiquidSpeciesGpu, chromaRetardationRf ) == 160u, "Block 10 offset check" );
#endif

struct SpeciesAgeOptics {
	LsF3 sigmaAMPerM;
	LsF3 stainK;
	LsF3 stainS;
	LsF3 crustTintRgb;
	float gelFrac01;
	float oxidationFrac01;
	float crustRoughness;
	float effectiveIor;
	float efflorescenceCover01;
	float desiccationCrack01;
	float corrosiveEtchDeltaRough;
};

namespace species_detail {

inline LsF3 vec3Of( LsF4 v ) {
	return LsF3{ v.x, v.y, v.z };
}

inline LsF4 makeF4( float x, float y, float z, float w ) {
	return LsF4{ x, y, z, w };
}

} // namespace species_detail

// Convenience accessors for packed float4 channels on LiquidSpeciesGpu.
inline LsF3 speciesAbsorptionFresh( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return species_detail::vec3Of( sp.absorptionFreshRgbLoad );
}
inline float speciesChromophoreLoad( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return sp.absorptionFreshRgbLoad.w;
}
inline LsF3 speciesAbsorptionAged( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return species_detail::vec3Of( sp.absorptionAgedRgbIor );
}
inline float speciesAgedIor( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return sp.absorptionAgedRgbIor.w;
}
inline LsF3 speciesStainK( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return species_detail::vec3Of( sp.stainKRgbSorption );
}
inline float speciesSorptionAffinity( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return sp.stainKRgbSorption.w;
}
inline LsF3 speciesStainS( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return species_detail::vec3Of( sp.stainSRgbWashout );
}
inline float speciesWashoutSolubility( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return sp.stainSRgbWashout.w;
}
inline LsF3 speciesDriedCrustRgb( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return species_detail::vec3Of( sp.driedCrustRgbRough );
}
inline float speciesDriedCrustRoughness( ORRA_LS_THREAD const LiquidSpeciesGpu& sp ) {
	return sp.driedCrustRgbRough.w;
}

// ----------------------------------------------------------------------------
// 14 Scientifically Calibrated Built-In Physical Liquid Species Presets
// ----------------------------------------------------------------------------
inline LiquidSpeciesGpu makeBuiltinLiquidSpecies( uint32_t kind ) {
	using species_detail::makeF4;
	LiquidSpeciesGpu sp;

	// Default baseline: FreshWater (IAPWS-95 20 C reference)
	sp.speciesId = kLiquidSpeciesFreshWater;
	sp.flags = kLiquidFlagWashableSoluble;
	sp.densityKgM3 = 998.21f;
	sp.baseViscosityPaS = 0.001002f;
	sp.zeroShearViscosityPaS = 0.001002f;
	sp.yieldStressPa = 0.0f;
	sp.powerLawIndexN = 1.0f;
	sp.relaxationTimeSec = 0.0f;
	sp.surfaceTensionNm = 0.07274f;
	sp.dSigmaDtNmK = -0.000151f;
	sp.contactAngleAdvDeg = 38.0f;
	sp.contactAngleRecDeg = 18.0f;
	sp.vaporPressure20CPa = 2338.8f;
	sp.volatilityScale = 1.0f;
	sp.boilingTempK = 373.15f;
	sp.freezingTempK = 273.15f;
	sp.ior589 = 1.333f;
	sp.abbeNumber = 55.7f;
	sp.turbidityScatterM = 0.005f;
	sp.thinFilmMaxNm = 0.0f;
	sp.absorptionFreshRgbLoad = makeF4( 0.35f, 0.06f, 0.015f, 0.0f );
	sp.absorptionAgedRgbIor = makeF4( 0.35f, 0.06f, 0.015f, 1.333f );
	sp.stainKRgbSorption = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	sp.stainSRgbWashout = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
	sp.driedCrustRgbRough = makeF4( 1.0f, 1.0f, 1.0f, 0.15f );
	sp.chromaRetardationRf = 1.0f;
	sp.coagulationRatePerS = 0.0f;
	sp.oxidationRatePerHr = 0.0f;
	sp.viscosityActivationK = 1850.0f;
	sp.efflorescenceSoluteFrac = 0.0f;
	sp.desiccationShrinkage01 = 0.0f;
	sp.corrosiveEtchRatePerHr = 0.0f;
	sp.coffeeRingAffinity01 = 0.0f;

	switch ( kind ) {
		case kLiquidSpeciesFreshWater:
			return sp;

		case kLiquidSpeciesSeawaterBrine:
			sp.speciesId = kLiquidSpeciesSeawaterBrine;
			sp.flags = kLiquidFlagEfflorescent | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 1025.0f;
			sp.baseViscosityPaS = 0.001076f;
			sp.zeroShearViscosityPaS = 0.001076f;
			sp.surfaceTensionNm = 0.07350f;
			sp.dSigmaDtNmK = -0.000148f;
			sp.contactAngleAdvDeg = 40.0f;
			sp.contactAngleRecDeg = 20.0f;
			sp.vaporPressure20CPa = 2295.0f;
			sp.volatilityScale = 0.96f;
			sp.boilingTempK = 373.64f;
			sp.freezingTempK = 271.24f;
			sp.ior589 = 1.339f;
			sp.abbeNumber = 54.0f;
			sp.turbidityScatterM = 0.04f;
			sp.absorptionFreshRgbLoad = makeF4( 0.42f, 0.09f, 0.04f, 0.035f );
			sp.absorptionAgedRgbIor = makeF4( 0.42f, 0.09f, 0.04f, 1.544f );
			sp.stainKRgbSorption = makeF4( 0.01f, 0.012f, 0.016f, 0.18f );
			sp.stainSRgbWashout = makeF4( 0.40f, 0.39f, 0.37f, 0.95f );
			sp.driedCrustRgbRough = makeF4( 0.90f, 0.89f, 0.86f, 0.86f );
			sp.chromaRetardationRf = 0.96f;
			sp.viscosityActivationK = 1900.0f;
			sp.efflorescenceSoluteFrac = 0.035f;
			sp.coffeeRingAffinity01 = 0.45f;
			return sp;

		case kLiquidSpeciesArterialBlood:
			// Carreau-Yasuda human whole blood (Cho & Kensey 1991) + Bremmer et al. (2011) oxidation
			sp.speciesId = kLiquidSpeciesArterialBlood;
			sp.flags = kLiquidFlagNonNewtonian | kLiquidFlagCoagulates | kLiquidFlagHemoglobinAging |
					   kLiquidFlagDesiccationCracks | kLiquidFlagOxidizesDark;
			sp.densityKgM3 = 1060.0f;
			sp.baseViscosityPaS = 0.0035f;
			sp.zeroShearViscosityPaS = 0.0560f;
			sp.yieldStressPa = 0.004f;
			sp.powerLawIndexN = 0.3568f;
			sp.relaxationTimeSec = 3.313f;
			sp.surfaceTensionNm = 0.0558f;
			sp.dSigmaDtNmK = -0.000120f;
			sp.contactAngleAdvDeg = 58.0f;
			sp.contactAngleRecDeg = 22.0f;
			sp.vaporPressure20CPa = 2280.0f;
			sp.volatilityScale = 0.88f;
			sp.boilingTempK = 373.5f;
			sp.freezingTempK = 272.6f;
			sp.ior589 = 1.390f;
			sp.abbeNumber = 48.0f;
			sp.turbidityScatterM = 650.0f;
			sp.absorptionFreshRgbLoad = makeF4( 320.0f, 11500.0f, 18500.0f, 0.45f );
			sp.absorptionAgedRgbIor = makeF4( 6400.0f, 12800.0f, 19200.0f, 1.48f );
			sp.stainKRgbSorption = makeF4( 0.28f, 3.80f, 5.20f, 0.86f );
			sp.stainSRgbWashout = makeF4( 0.22f, 0.14f, 0.10f, 0.28f );
			sp.driedCrustRgbRough = makeF4( 0.09f, 0.032f, 0.025f, 0.58f );
			sp.chromaRetardationRf = 0.28f;
			sp.coagulationRatePerS = 0.00333f;
			sp.oxidationRatePerHr = 0.35f;
			sp.viscosityActivationK = 1950.0f;
			sp.desiccationShrinkage01 = 0.65f;
			sp.coffeeRingAffinity01 = 0.62f;
			return sp;

		case kLiquidSpeciesVenousBlood:
			sp.speciesId = kLiquidSpeciesVenousBlood;
			sp.flags = kLiquidFlagNonNewtonian | kLiquidFlagCoagulates | kLiquidFlagHemoglobinAging |
					   kLiquidFlagDesiccationCracks | kLiquidFlagOxidizesDark;
			sp.densityKgM3 = 1060.0f;
			sp.baseViscosityPaS = 0.0038f;
			sp.zeroShearViscosityPaS = 0.0620f;
			sp.yieldStressPa = 0.005f;
			sp.powerLawIndexN = 0.3568f;
			sp.relaxationTimeSec = 3.313f;
			sp.surfaceTensionNm = 0.0558f;
			sp.dSigmaDtNmK = -0.000120f;
			sp.contactAngleAdvDeg = 58.0f;
			sp.contactAngleRecDeg = 22.0f;
			sp.vaporPressure20CPa = 2280.0f;
			sp.volatilityScale = 0.88f;
			sp.boilingTempK = 373.5f;
			sp.freezingTempK = 272.6f;
			sp.ior589 = 1.392f;
			sp.abbeNumber = 47.5f;
			sp.turbidityScatterM = 680.0f;
			// Lower O2 saturation (~75%) raises initial red absorption (~1250 m^-1) -> darker crimson-maroon
			sp.absorptionFreshRgbLoad = makeF4( 1250.0f, 10800.0f, 17800.0f, 0.46f );
			sp.absorptionAgedRgbIor = makeF4( 6400.0f, 12800.0f, 19200.0f, 1.48f );
			sp.stainKRgbSorption = makeF4( 0.78f, 3.60f, 4.90f, 0.86f );
			sp.stainSRgbWashout = makeF4( 0.20f, 0.13f, 0.09f, 0.26f );
			sp.driedCrustRgbRough = makeF4( 0.075f, 0.028f, 0.022f, 0.60f );
			sp.chromaRetardationRf = 0.26f;
			sp.coagulationRatePerS = 0.00333f;
			sp.oxidationRatePerHr = 0.35f;
			sp.viscosityActivationK = 1950.0f;
			sp.desiccationShrinkage01 = 0.65f;
			sp.coffeeRingAffinity01 = 0.62f;
			return sp;

		case kLiquidSpeciesCrudeMotorOil:
			sp.speciesId = kLiquidSpeciesCrudeMotorOil;
			sp.flags = kLiquidFlagThinFilmIridescent | kLiquidFlagHydrophobicOil;
			sp.densityKgM3 = 870.0f;
			sp.baseViscosityPaS = 0.0850f;
			sp.zeroShearViscosityPaS = 0.0950f;
			sp.powerLawIndexN = 0.96f;
			sp.relaxationTimeSec = 0.02f;
			sp.surfaceTensionNm = 0.0310f;
			sp.dSigmaDtNmK = -0.000085f;
			sp.contactAngleAdvDeg = 18.0f;
			sp.contactAngleRecDeg = 6.0f;
			sp.vaporPressure20CPa = 1.5f;
			sp.volatilityScale = 0.001f;
			sp.boilingTempK = 580.0f;
			sp.freezingTempK = 240.0f;
			sp.ior589 = 1.485f;
			sp.abbeNumber = 38.0f;
			sp.turbidityScatterM = 12.0f;
			sp.thinFilmMaxNm = 650.0f;
			sp.absorptionFreshRgbLoad = makeF4( 220.0f, 420.0f, 780.0f, 0.70f );
			sp.absorptionAgedRgbIor = makeF4( 380.0f, 650.0f, 1100.0f, 1.495f );
			sp.stainKRgbSorption = makeF4( 0.42f, 0.56f, 0.72f, 0.92f );
			sp.stainSRgbWashout = makeF4( 0.04f, 0.03f, 0.02f, 0.03f );
			sp.driedCrustRgbRough = makeF4( 0.08f, 0.07f, 0.055f, 0.24f );
			sp.chromaRetardationRf = 0.88f;
			sp.oxidationRatePerHr = 0.008f;
			sp.viscosityActivationK = 3200.0f;
			sp.coffeeRingAffinity01 = 0.15f;
			return sp;

		case kLiquidSpeciesRedWineTannin:
			sp.speciesId = kLiquidSpeciesRedWineTannin;
			sp.flags = kLiquidFlagOxidizesDark | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 992.0f;
			sp.baseViscosityPaS = 0.0016f;
			sp.zeroShearViscosityPaS = 0.0016f;
			sp.surfaceTensionNm = 0.0480f;
			sp.dSigmaDtNmK = -0.000130f;
			sp.contactAngleAdvDeg = 32.0f;
			sp.contactAngleRecDeg = 12.0f;
			sp.vaporPressure20CPa = 2850.0f;
			sp.volatilityScale = 1.18f;
			sp.boilingTempK = 365.0f;
			sp.freezingTempK = 267.5f;
			sp.ior589 = 1.344f;
			sp.abbeNumber = 52.0f;
			sp.turbidityScatterM = 4.0f;
			sp.absorptionFreshRgbLoad = makeF4( 140.0f, 1950.0f, 1620.0f, 0.55f );
			sp.absorptionAgedRgbIor = makeF4( 780.0f, 2200.0f, 3400.0f, 1.38f );
			sp.stainKRgbSorption = makeF4( 0.35f, 2.90f, 2.40f, 0.72f );
			sp.stainSRgbWashout = makeF4( 0.05f, 0.04f, 0.04f, 0.38f );
			sp.driedCrustRgbRough = makeF4( 0.20f, 0.075f, 0.055f, 0.55f );
			sp.chromaRetardationRf = 0.45f;
			sp.oxidationRatePerHr = 0.18f;
			sp.viscosityActivationK = 1900.0f;
			sp.coffeeRingAffinity01 = 0.82f;
			return sp;

		case kLiquidSpeciesCoffeeTannin:
			sp.speciesId = kLiquidSpeciesCoffeeTannin;
			sp.flags = kLiquidFlagOxidizesDark | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 1004.0f;
			sp.baseViscosityPaS = 0.00125f;
			sp.zeroShearViscosityPaS = 0.00125f;
			sp.surfaceTensionNm = 0.0520f;
			sp.dSigmaDtNmK = -0.000135f;
			sp.contactAngleAdvDeg = 34.0f;
			sp.contactAngleRecDeg = 10.0f;
			sp.vaporPressure20CPa = 2330.0f;
			sp.volatilityScale = 1.0f;
			sp.ior589 = 1.338f;
			sp.abbeNumber = 53.5f;
			sp.turbidityScatterM = 8.0f;
			sp.absorptionFreshRgbLoad = makeF4( 480.0f, 1280.0f, 2950.0f, 0.50f );
			sp.absorptionAgedRgbIor = makeF4( 720.0f, 1650.0f, 3600.0f, 1.36f );
			sp.stainKRgbSorption = makeF4( 0.52f, 1.28f, 2.75f, 0.58f );
			sp.stainSRgbWashout = makeF4( 0.06f, 0.05f, 0.04f, 0.48f );
			sp.driedCrustRgbRough = makeF4( 0.24f, 0.14f, 0.065f, 0.52f );
			sp.chromaRetardationRf = 0.52f;
			sp.oxidationRatePerHr = 0.06f;
			sp.viscosityActivationK = 1860.0f;
			sp.coffeeRingAffinity01 = 0.95f;
			return sp;

		case kLiquidSpeciesIronGallInk:
			// Historical Fe(II)->Fe(III) tannate ink: slate blue-gray wet -> permanent jet-black oxidized
			sp.speciesId = kLiquidSpeciesIronGallInk;
			sp.flags = kLiquidFlagOxidizesDark;
			sp.densityKgM3 = 1035.0f;
			sp.baseViscosityPaS = 0.0022f;
			sp.zeroShearViscosityPaS = 0.0024f;
			sp.powerLawIndexN = 0.98f;
			sp.relaxationTimeSec = 0.01f;
			sp.surfaceTensionNm = 0.0640f;
			sp.dSigmaDtNmK = -0.000140f;
			sp.contactAngleAdvDeg = 36.0f;
			sp.contactAngleRecDeg = 14.0f;
			sp.vaporPressure20CPa = 2300.0f;
			sp.volatilityScale = 0.95f;
			sp.ior589 = 1.348f;
			sp.abbeNumber = 50.0f;
			sp.turbidityScatterM = 15.0f;
			sp.absorptionFreshRgbLoad = makeF4( 2400.0f, 1950.0f, 1200.0f, 0.85f );
			sp.absorptionAgedRgbIor = makeF4( 14000.0f, 14500.0f, 15200.0f, 1.44f );
			sp.stainKRgbSorption = makeF4( 0.85f, 0.72f, 0.48f, 0.94f );
			sp.stainSRgbWashout = makeF4( 0.04f, 0.04f, 0.05f, 0.06f );
			sp.driedCrustRgbRough = makeF4( 0.035f, 0.032f, 0.030f, 0.48f );
			sp.chromaRetardationRf = 0.58f;
			sp.oxidationRatePerHr = 0.42f;
			sp.viscosityActivationK = 1920.0f;
			sp.coffeeRingAffinity01 = 0.40f;
			return sp;

		case kLiquidSpeciesMudSiltSlurry:
			// Herschel-Bulkley mineral clay/silt slurry with strong yield stress & drying mud-cracks
			sp.speciesId = kLiquidSpeciesMudSiltSlurry;
			sp.flags = kLiquidFlagNonNewtonian | kLiquidFlagDesiccationCracks | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 1580.0f;
			sp.baseViscosityPaS = 0.120f;
			sp.zeroShearViscosityPaS = 1.800f;
			sp.yieldStressPa = 6.50f;
			sp.powerLawIndexN = 0.42f;
			sp.relaxationTimeSec = 1.50f;
			sp.surfaceTensionNm = 0.0680f;
			sp.dSigmaDtNmK = -0.000140f;
			sp.contactAngleAdvDeg = 62.0f;
			sp.contactAngleRecDeg = 24.0f;
			sp.vaporPressure20CPa = 2200.0f;
			sp.volatilityScale = 0.78f;
			sp.ior589 = 1.365f;
			sp.abbeNumber = 46.0f;
			sp.turbidityScatterM = 2800.0f;
			sp.absorptionFreshRgbLoad = makeF4( 1800.0f, 2600.0f, 4100.0f, 0.65f );
			sp.absorptionAgedRgbIor = makeF4( 1800.0f, 2600.0f, 4100.0f, 1.52f );
			sp.stainKRgbSorption = makeF4( 1.25f, 1.85f, 2.95f, 0.42f );
			sp.stainSRgbWashout = makeF4( 1.90f, 1.60f, 1.20f, 0.68f );
			sp.driedCrustRgbRough = makeF4( 0.34f, 0.25f, 0.16f, 0.92f );
			sp.chromaRetardationRf = 0.12f;
			sp.viscosityActivationK = 2100.0f;
			sp.desiccationShrinkage01 = 0.90f;
			sp.coffeeRingAffinity01 = 0.25f;
			return sp;

		case kLiquidSpeciesVolcanicAshSlurry:
			sp.speciesId = kLiquidSpeciesVolcanicAshSlurry;
			sp.flags = kLiquidFlagNonNewtonian | kLiquidFlagDesiccationCracks | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 1460.0f;
			sp.baseViscosityPaS = 0.090f;
			sp.zeroShearViscosityPaS = 1.250f;
			sp.yieldStressPa = 4.00f;
			sp.powerLawIndexN = 0.48f;
			sp.relaxationTimeSec = 1.20f;
			sp.surfaceTensionNm = 0.0690f;
			sp.dSigmaDtNmK = -0.000140f;
			sp.contactAngleAdvDeg = 60.0f;
			sp.contactAngleRecDeg = 26.0f;
			sp.vaporPressure20CPa = 2220.0f;
			sp.volatilityScale = 0.82f;
			sp.ior589 = 1.375f;
			sp.abbeNumber = 44.0f;
			sp.turbidityScatterM = 2400.0f;
			sp.absorptionFreshRgbLoad = makeF4( 1550.0f, 1580.0f, 1650.0f, 0.60f );
			sp.absorptionAgedRgbIor = makeF4( 1550.0f, 1580.0f, 1650.0f, 1.50f );
			sp.stainKRgbSorption = makeF4( 0.92f, 0.95f, 1.00f, 0.38f );
			sp.stainSRgbWashout = makeF4( 2.35f, 2.32f, 2.28f, 0.65f );
			sp.driedCrustRgbRough = makeF4( 0.42f, 0.41f, 0.40f, 0.95f );
			sp.chromaRetardationRf = 0.16f;
			sp.viscosityActivationK = 2050.0f;
			sp.desiccationShrinkage01 = 0.72f;
			sp.coffeeRingAffinity01 = 0.22f;
			return sp;

		case kLiquidSpeciesPineResinSap:
			// Viscous terpenoid resin polymerizing slowly into glossy amber solid
			sp.speciesId = kLiquidSpeciesPineResinSap;
			sp.flags = kLiquidFlagNonNewtonian | kLiquidFlagCoagulates | kLiquidFlagHydrophobicOil |
					   kLiquidFlagOxidizesDark;
			sp.densityKgM3 = 1070.0f;
			sp.baseViscosityPaS = 2.500f;
			sp.zeroShearViscosityPaS = 8.500f;
			sp.yieldStressPa = 0.80f;
			sp.powerLawIndexN = 0.78f;
			sp.relaxationTimeSec = 2.50f;
			sp.surfaceTensionNm = 0.0360f;
			sp.dSigmaDtNmK = -0.000090f;
			sp.contactAngleAdvDeg = 46.0f;
			sp.contactAngleRecDeg = 14.0f;
			sp.vaporPressure20CPa = 25.0f;
			sp.volatilityScale = 0.012f;
			sp.boilingTempK = 520.0f;
			sp.freezingTempK = 255.0f;
			sp.ior589 = 1.535f;
			sp.abbeNumber = 42.0f;
			sp.turbidityScatterM = 6.0f;
			sp.absorptionFreshRgbLoad = makeF4( 45.0f, 180.0f, 680.0f, 0.60f );
			sp.absorptionAgedRgbIor = makeF4( 140.0f, 520.0f, 1650.0f, 1.545f );
			sp.stainKRgbSorption = makeF4( 0.14f, 0.58f, 1.85f, 0.90f );
			sp.stainSRgbWashout = makeF4( 0.04f, 0.03f, 0.02f, 0.02f );
			sp.driedCrustRgbRough = makeF4( 0.62f, 0.34f, 0.07f, 0.10f );
			sp.chromaRetardationRf = 0.22f;
			sp.coagulationRatePerS = 0.00008f;
			sp.oxidationRatePerHr = 0.05f;
			sp.viscosityActivationK = 4500.0f;
			sp.coffeeRingAffinity01 = 0.10f;
			return sp;

		case kLiquidSpeciesCorrosiveAcid:
			sp.speciesId = kLiquidSpeciesCorrosiveAcid;
			sp.flags = kLiquidFlagCorrosiveEtch | kLiquidFlagWashableSoluble;
			sp.densityKgM3 = 1120.0f;
			sp.baseViscosityPaS = 0.0018f;
			sp.zeroShearViscosityPaS = 0.0018f;
			sp.surfaceTensionNm = 0.0680f;
			sp.dSigmaDtNmK = -0.000145f;
			sp.contactAngleAdvDeg = 28.0f;
			sp.contactAngleRecDeg = 10.0f;
			sp.vaporPressure20CPa = 1950.0f;
			sp.volatilityScale = 0.85f;
			sp.boilingTempK = 381.0f;
			sp.freezingTempK = 250.0f;
			sp.ior589 = 1.378f;
			sp.abbeNumber = 49.0f;
			sp.turbidityScatterM = 0.20f;
			sp.absorptionFreshRgbLoad = makeF4( 28.0f, 14.0f, 65.0f, 0.35f );
			sp.absorptionAgedRgbIor = makeF4( 48.0f, 24.0f, 95.0f, 1.385f );
			sp.stainKRgbSorption = makeF4( 0.22f, 0.16f, 0.36f, 0.45f );
			sp.stainSRgbWashout = makeF4( 0.18f, 0.20f, 0.16f, 0.88f );
			sp.driedCrustRgbRough = makeF4( 0.64f, 0.66f, 0.56f, 0.78f );
			sp.chromaRetardationRf = 0.92f;
			sp.oxidationRatePerHr = 0.25f;
			sp.viscosityActivationK = 1900.0f;
			sp.corrosiveEtchRatePerHr = 0.85f;
			sp.coffeeRingAffinity01 = 0.30f;
			return sp;

		case kLiquidSpeciesEthanolSolvent:
			// Pure ethanol (DIPPR 101 / Andrade reference): fast evaporation & oil degreasing
			sp.speciesId = kLiquidSpeciesEthanolSolvent;
			sp.flags = kLiquidFlagWashableSoluble | kLiquidFlagSolventDegreaser;
			sp.densityKgM3 = 790.37f;
			sp.baseViscosityPaS = 0.001186f;
			sp.zeroShearViscosityPaS = 0.001186f;
			sp.surfaceTensionNm = 0.0223f;
			sp.dSigmaDtNmK = -0.000084f;
			sp.contactAngleAdvDeg = 14.0f;
			sp.contactAngleRecDeg = 5.0f;
			sp.vaporPressure20CPa = 5900.0f;
			sp.volatilityScale = 2.52f;
			sp.boilingTempK = 351.5f;
			sp.freezingTempK = 159.0f;
			sp.ior589 = 1.361f;
			sp.abbeNumber = 61.0f;
			sp.turbidityScatterM = 0.002f;
			sp.absorptionFreshRgbLoad = makeF4( 0.18f, 0.04f, 0.02f, 0.0f );
			sp.absorptionAgedRgbIor = makeF4( 0.18f, 0.04f, 0.02f, 1.361f );
			sp.stainKRgbSorption = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
			sp.stainSRgbWashout = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
			sp.driedCrustRgbRough = makeF4( 1.0f, 1.0f, 1.0f, 0.12f );
			sp.chromaRetardationRf = 1.0f;
			sp.viscosityActivationK = 1742.0f;
			return sp;

		case kLiquidSpeciesSurfactantSoap:
			sp.speciesId = kLiquidSpeciesSurfactantSoap;
			sp.flags = kLiquidFlagThinFilmIridescent | kLiquidFlagWashableSoluble | kLiquidFlagSolventDegreaser;
			sp.densityKgM3 = 1005.0f;
			sp.baseViscosityPaS = 0.0014f;
			sp.zeroShearViscosityPaS = 0.0018f;
			sp.powerLawIndexN = 0.92f;
			sp.relaxationTimeSec = 0.05f;
			sp.surfaceTensionNm = 0.0280f;
			sp.dSigmaDtNmK = -0.000110f;
			sp.contactAngleAdvDeg = 16.0f;
			sp.contactAngleRecDeg = 5.0f;
			sp.vaporPressure20CPa = 2310.0f;
			sp.volatilityScale = 0.98f;
			sp.ior589 = 1.336f;
			sp.abbeNumber = 55.0f;
			sp.turbidityScatterM = 0.35f;
			sp.thinFilmMaxNm = 480.0f;
			sp.absorptionFreshRgbLoad = makeF4( 0.40f, 0.12f, 0.06f, 0.05f );
			sp.absorptionAgedRgbIor = makeF4( 0.40f, 0.12f, 0.06f, 1.36f );
			sp.stainKRgbSorption = makeF4( 0.01f, 0.01f, 0.01f, 0.08f );
			sp.stainSRgbWashout = makeF4( 0.12f, 0.12f, 0.12f, 0.98f );
			sp.driedCrustRgbRough = makeF4( 0.92f, 0.92f, 0.93f, 0.45f );
			sp.chromaRetardationRf = 0.95f;
			sp.viscosityActivationK = 1880.0f;
			sp.coffeeRingAffinity01 = 0.20f;
			return sp;

		default:
			return sp;
	}
}

// ----------------------------------------------------------------------------
// Pure C++20 / Metal 3.1 Non-Newtonian Rheology & Aging Evaluators
// ----------------------------------------------------------------------------

// Evaluates effective dynamic viscosity [Pa*s]:
//   Carreau-Yasuda shear-thinning/thickening + Arrhenius temperature scaling +
//   percolation coagulation gelation divergence 1 / (1 - 0.92 * gelFrac)^2.
inline float evalEffectiveViscosityPaS( ORRA_LS_THREAD const LiquidSpeciesGpu& sp, float shearRatePerS,
										float gelFrac01, float tempC ) {
	using namespace engine::color::optics::optics_detail;
	const float muInf = oMax( sp.baseViscosityPaS, 1e-6f );
	const float mu0 = oMax( sp.zeroShearViscosityPaS, muInf );
	const float gammaDot = oMax( shearRatePerS, 0.0f );
	const float gel = oSaturate( gelFrac01 );

	float muShear = muInf;
	if ( ( sp.flags & kLiquidFlagNonNewtonian ) != 0u && sp.relaxationTimeSec > 0.0f &&
		 ( mu0 > muInf || sp.powerLawIndexN != 1.0f ) ) {
		const float lg = sp.relaxationTimeSec * gammaDot;
		const float nExp = 0.5f * ( oClamp( sp.powerLawIndexN, 0.10f, 2.0f ) - 1.0f );
		const float cyFactor = oPowPos( 1.0f + lg * lg, nExp );
		muShear = muInf + ( mu0 - muInf ) * cyFactor;
	} else {
		muShear = muInf;
	}

	const float tempK = oClamp( tempC + kLiquidZeroCelsiusK, oMax( sp.freezingTempK - 20.0f, 180.0f ), 650.0f );
	const float arrhArg =
		oClamp( sp.viscosityActivationK * ( ( 1.0f / tempK ) - ( 1.0f / kLiquidRefTempK ) ), -6.0f, 6.0f );
	const float muTemp = muShear * oExp( arrhArg );

	const float gelDen = oMax( 1.0f - 0.92f * gel, 0.08f );
	const float gelScale =
		( ( sp.flags & kLiquidFlagCoagulates ) != 0u ) ? ( 1.0f / ( gelDen * gelDen ) ) : 1.0f;
	return muTemp * gelScale;
}

// Evaluates Herschel-Bulkley / Bingham yield stress [Pa] including fibrin/polymer gelation growth.
inline float evalYieldStressPa( ORRA_LS_THREAD const LiquidSpeciesGpu& sp, float gelFrac01 ) {
	using namespace engine::color::optics::optics_detail;
	const float baseYield = oMax( sp.yieldStressPa, 0.0f );
	const float gel = oSaturate( gelFrac01 );
	if ( ( sp.flags & kLiquidFlagCoagulates ) == 0u || gel <= 0.0f ) {
		return baseYield;
	}
	const float coagYield = ( 20.0f + 25.0f * oMax( sp.zeroShearViscosityPaS, 0.0f ) ) * gel * gel;
	return baseYield + coagYield;
}

// Evaluates time-, temperature-, humidity-, and wetness-dependent optical & crust properties.
// Dispatches to Bremmer et al. (2011) biphasic hemoglobin model when kLiquidFlagHemoglobinAging is set.
inline SpeciesAgeOptics evalSpeciesAgeOptics( ORRA_LS_THREAD const LiquidSpeciesGpu& sp, float ageSec,
											  float tempC, float rh01, float wetness01 ) {
	using namespace engine::color::optics;
	using namespace engine::color::optics::optics_detail;

	const float tSec = oMax( ageSec, 0.0f );
	const float tHr = tSec * ( 1.0f / 3600.0f );
	const float rh = oSaturate( rh01 );
	const float wet = oSaturate( wetness01 );
	const float dry = 1.0f - wet;
	const float tC = oClamp( tempC, -40.0f, 120.0f );
	const float fTemp = oExp( 0.06931472f * oClamp( tC - 20.0f, -35.0f, 60.0f ) );

	const LsF3 freshSigma = speciesAbsorptionFresh( sp );
	const LsF3 agedSigma = speciesAbsorptionAged( sp );
	const LsF3 baseStainK = speciesStainK( sp );
	const LsF3 baseStainS = speciesStainS( sp );
	const LsF3 driedRgb = speciesDriedCrustRgb( sp );

	LsF3 sigmaA = freshSigma;
	LsF3 stainK = baseStainK;
	LsF3 stainS = baseStainS;
	float gelFrac = 0.0f;
	float oxFrac = 0.0f;

	if ( ( sp.flags & kLiquidFlagHemoglobinAging ) != 0u ) {
		const HemoglobinFractions hb = evalHemoglobinAging( tSec, tC, rh );
		const float hematocrit = oClamp( sp.absorptionFreshRgbLoad.w, 0.05f, 0.85f );
		const LsF3 hbSigma = evalHemoglobinSigmaRgb( hb, hematocrit );
		const LsF3 pureHbo2 =
			evalHemoglobinSigmaRgb( HemoglobinFractions{ 1.0f, 0.0f, 0.0f, 0.0f }, hematocrit );
		// Preserve venous deoxy-Hb initial darker baseline while converging to identical met-Hb/HC states.
		sigmaA = makeF3( oMax( hbSigma.x + ( freshSigma.x - pureHbo2.x ) * hb.hbo2, 0.0f ),
						 oMax( hbSigma.y + ( freshSigma.y - pureHbo2.y ) * hb.hbo2, 0.0f ),
						 oMax( hbSigma.z + ( freshSigma.z - pureHbo2.z ) * hb.hbo2, 0.0f ) );
		gelFrac = hb.gelFrac;
		oxFrac = oSaturate( 1.0f - hb.hbo2 );

		const float ratioR = oClamp( sigmaA.x / oMax( freshSigma.x, 1.0f ), 0.25f, 24.0f );
		const float ratioG = oClamp( sigmaA.y / oMax( freshSigma.y, 1.0f ), 0.25f, 4.0f );
		const float ratioB = oClamp( sigmaA.z / oMax( freshSigma.z, 1.0f ), 0.25f, 4.0f );
		stainK = makeF3( baseStainK.x * ratioR, baseStainK.y * ratioG, baseStainK.z * ratioB );
	} else {
		if ( sp.oxidationRatePerHr > 0.0f ) {
			oxFrac = 1.0f - oExp( -sp.oxidationRatePerHr * fTemp * tHr );
		}
		if ( ( sp.flags & kLiquidFlagCoagulates ) != 0u && sp.coagulationRatePerS > 0.0f ) {
			gelFrac = 1.0f - oExp( -sp.coagulationRatePerS * fTemp * tSec );
		}
		sigmaA = oMix3( freshSigma, agedSigma, oxFrac );
		if ( ( sp.flags & kLiquidFlagOxidizesDark ) != 0u && oxFrac > 0.0f ) {
			const float rR = oClamp( sigmaA.x / oMax( freshSigma.x, 1.0f ), 0.5f, 16.0f );
			const float rG = oClamp( sigmaA.y / oMax( freshSigma.y, 1.0f ), 0.5f, 16.0f );
			const float rB = oClamp( sigmaA.z / oMax( freshSigma.z, 1.0f ), 0.5f, 16.0f );
			stainK = makeF3( baseStainK.x * rR, baseStainK.y * rG, baseStainK.z * rB );
		}
	}

	// Halite efflorescence white powdery crust as brine evaporates.
	float efflorCover = 0.0f;
	if ( ( sp.flags & kLiquidFlagEfflorescent ) != 0u && sp.efflorescenceSoluteFrac > 0.0f ) {
		efflorCover = oSaturate( ( sp.efflorescenceSoluteFrac / 0.035f ) * dry * dry );
		stainS = makeF3( stainS.x + 3.20f * efflorCover, stainS.y + 3.15f * efflorCover,
						 stainS.z + 3.05f * efflorCover );
		stainK = makeF3( stainK.x + 0.020f * efflorCover, stainK.y + 0.022f * efflorCover,
						 stainK.z + 0.030f * efflorCover );
	}

	// Drying shrinkage mud/blood crust cracking.
	float desiccationCrack = 0.0f;
	if ( ( sp.flags & kLiquidFlagDesiccationCracks ) != 0u && sp.desiccationShrinkage01 > 0.0f ) {
		desiccationCrack = oSaturate( sp.desiccationShrinkage01 * dry * ( 0.40f + 0.60f * dry ) );
	}

	// Cumulative acid chemical etching of substrate micro-roughness.
	float etchDelta = 0.0f;
	if ( ( sp.flags & kLiquidFlagCorrosiveEtch ) != 0u && sp.corrosiveEtchRatePerHr > 0.0f ) {
		etchDelta = oClamp( 0.45f * ( 1.0f - oExp( -sp.corrosiveEtchRatePerHr * fTemp * tHr ) ), 0.0f, 0.55f );
	}

	const float wetRough =
		oClamp( 0.025f + 0.035f * oMin( sp.baseViscosityPaS, 2.0f ) + 0.02f * oMin( sp.yieldStressPa, 6.0f ),
				0.025f, 0.22f );
	const float dryState = oMax( dry, gelFrac * 0.85f );
	const float baseCrustRough = oMix( wetRough, speciesDriedCrustRoughness( sp ), dryState );
	const float crustRough = oClamp( baseCrustRough + 0.10f * desiccationCrack + etchDelta, 0.02f, 0.99f );

	const float iorBlend = oMax( oxFrac, gelFrac ) * ( 0.30f + 0.70f * dry );
	const float effIor = oMix( oMax( sp.ior589, 1.0f ), oMax( speciesAgedIor( sp ), 1.0f ), iorBlend );

	return SpeciesAgeOptics{ sigmaA,	 stainK, stainS,	  driedRgb,			gelFrac,  oxFrac,
							 crustRough, effIor, efflorCover, desiccationCrack, etchDelta };
}

#ifdef __METAL_VERSION__
// Address-space forwarding overloads so Metal kernels can pass constant/device species slots directly.
inline float evalEffectiveViscosityPaS( constant LiquidSpeciesGpu& sp, float shearRatePerS, float gelFrac01,
										float tempC ) {
	const LiquidSpeciesGpu local = sp;
	return evalEffectiveViscosityPaS( local, shearRatePerS, gelFrac01, tempC );
}
inline float evalEffectiveViscosityPaS( device const LiquidSpeciesGpu& sp, float shearRatePerS, float gelFrac01,
										float tempC ) {
	const LiquidSpeciesGpu local = sp;
	return evalEffectiveViscosityPaS( local, shearRatePerS, gelFrac01, tempC );
}
inline float evalYieldStressPa( constant LiquidSpeciesGpu& sp, float gelFrac01 ) {
	const LiquidSpeciesGpu local = sp;
	return evalYieldStressPa( local, gelFrac01 );
}
inline float evalYieldStressPa( device const LiquidSpeciesGpu& sp, float gelFrac01 ) {
	const LiquidSpeciesGpu local = sp;
	return evalYieldStressPa( local, gelFrac01 );
}
inline SpeciesAgeOptics evalSpeciesAgeOptics( constant LiquidSpeciesGpu& sp, float ageSec, float tempC,
											  float rh01, float wetness01 ) {
	const LiquidSpeciesGpu local = sp;
	return evalSpeciesAgeOptics( local, ageSec, tempC, rh01, wetness01 );
}
inline SpeciesAgeOptics evalSpeciesAgeOptics( device const LiquidSpeciesGpu& sp, float ageSec, float tempC,
											  float rh01, float wetness01 ) {
	const LiquidSpeciesGpu local = sp;
	return evalSpeciesAgeOptics( local, ageSec, tempC, rh01, wetness01 );
}
#endif

} // namespace thermo
} // namespace physics
} // namespace engine

#undef ORRA_LS_CONST
#undef ORRA_LS_THREAD

#endif
