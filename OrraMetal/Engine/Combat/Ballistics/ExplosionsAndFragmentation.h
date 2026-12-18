#pragma once
#ifndef ORRA_ENGINE_COMBAT_BALLISTICS_EXPLOSIONS_AND_FRAGMENTATION_H
#define ORRA_ENGINE_COMBAT_BALLISTICS_EXPLOSIONS_AND_FRAGMENTATION_H

// Shared C++20 / Metal 3.1 POD ABI and pure blast-wave, Gurney/Mott fragmentation,
// Hopkinson-Cranz / Kingery-Bulmash overpressure, underwater Cole shock, and cratering evaluators.

#include "Engine/Combat/Ballistics/BallisticsAndFirearms.h"

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_EXP_CONST static constant constexpr
#define ORRA_EXP_INIT( x )
#define ORRA_EXP_THREAD thread
#define ORRA_EXP_INLINE inline
#define ORRA_EXP_NOEXCEPT
#define ORRA_EXP_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_EXP_CONST inline constexpr
#define ORRA_EXP_INIT( x ) = x
#define ORRA_EXP_THREAD
#define ORRA_EXP_INLINE inline
#define ORRA_EXP_NOEXCEPT noexcept
#define ORRA_EXP_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace combat {
namespace ballistics {

ORRA_EXP_CONST float kExpPi = 3.14159265358979323846f;
ORRA_EXP_CONST float kExpTwoPi = 6.28318530717958647692f;
ORRA_EXP_CONST float kExpStdAtmPa = 101325.0f;
ORRA_EXP_CONST float kExpTntHeatJPerKg = 4.184e6f;
ORRA_EXP_CONST float kExpRefHearingPa = 2.0e-5f;
ORRA_EXP_CONST float kExpWaterSoundSpeedMps = 1482.0f;
ORRA_EXP_CONST float kExpMinShrapnelMassKg = 1.0e-5f;

enum ExplosiveRegime : uint8_t {
	kExplosiveBlackPowder = 0u,
	kExplosiveTNT = 1u,
	kExplosiveC4Rdx = 2u,
	kExplosivePETN = 3u,
	kExplosiveThermobaricFAE = 4u,
	kExplosiveFuelAirOilSlick = 5u,
	kExplosiveWhitePhosphorus = 6u,
	kExplosiveStunFlashbang = 7u,
	kExplosiveHeatShapedCharge = 8u,
	kExplosiveDirectionalClaymoreAirburst = 9u,
	kExplosiveUnderwaterDepthCharge = 10u,
	kExplosiveAnfo = 11u,
	kExplosiveRegimeCount = 12u,
};

enum CasingGeometry : uint8_t {
	kCasingBareCharge = 0u,
	kCasingSphericalShell = 1u,
	kCasingCylindricalShell = 2u,
	kCasingDirectionalOpenFace = 3u,
	kCasingPreFragmentedMatrix = 4u,
};

enum CraterMediumKind : uint8_t {
	kCraterLooseSoil = 0u,
	kCraterCompactClay = 1u,
	kCraterDrySand = 2u,
	kCraterAsphaltMasonry = 3u,
	kCraterReinforcedConcrete = 4u,
	kCraterBedrock = 5u,
	kCraterWater = 6u,
};

enum ExplosiveRegimeFlags : uint32_t {
	kExpFlagNone = 0u,
	kExpFlagDeflagration = 1u << 0u,
	kExpFlagThermobaricVacuum = 1u << 1u,
	kExpFlagIncendiaryFragments = 1u << 2u,
	kExpFlagNonLethalFlashbang = 1u << 3u,
	kExpFlagShapedChargeJet = 1u << 4u,
	kExpFlagDirectionalArc = 1u << 5u,
	kExpFlagUnderwater = 1u << 6u,
	kExpFlagDenseSmokeCloud = 1u << 7u,
};

// Physical properties for one explosive regime (64 bytes exact).
struct alignas( 16 ) ExplosiveRegimePropsGpu {
	float tntEquivalenceRE ORRA_EXP_INIT( 1.0f );
	float detonationVelocityMps ORRA_EXP_INIT( 6900.0f );
	float gurneyConstantSqrt2EMps ORRA_EXP_INIT( 2370.0f );
	float heatOfDetonationJPerKg ORRA_EXP_INIT( kExpTntHeatJPerKg );

	float peakPressureScale ORRA_EXP_INIT( 1.0f );
	float positivePhaseScale ORRA_EXP_INIT( 1.0f );
	float negativeVacuumScale ORRA_EXP_INIT( 1.0f );
	float thermalFraction01 ORRA_EXP_INIT( 0.22f );

	float peakFireballTempK ORRA_EXP_INIT( 3100.0f );
	float luminousFluxCandelaPerKg ORRA_EXP_INIT( 2.5e6f );
	float acousticSplOffsetDb ORRA_EXP_INIT( 0.0f );
	float jetVelocityMps ORRA_EXP_INIT( 0.0f );

	uint32_t regimeId ORRA_EXP_INIT( kExplosiveTNT );
	uint32_t flags ORRA_EXP_INIT( kExpFlagNone );
	float craterEfficiency ORRA_EXP_INIT( 1.0f );
	float pad0 ORRA_EXP_INIT( 0.0f );
};
static_assert( sizeof( ExplosiveRegimePropsGpu ) == 64u, "ExplosiveRegimePropsGpu must be 64 bytes" );
static_assert( alignof( ExplosiveRegimePropsGpu ) == 16u, "ExplosiveRegimePropsGpu must be 16-byte aligned" );

// Active detonation wave descriptor (64 bytes exact).
struct alignas( 16 ) ExplosionEventGpu {
	float posX ORRA_EXP_INIT( 0.0f );
	float posY ORRA_EXP_INIT( 0.0f );
	float posZ ORRA_EXP_INIT( 0.0f );
	float chargeMassKg ORRA_EXP_INIT( 1.0f );

	float dirX ORRA_EXP_INIT( 0.0f );
	float dirY ORRA_EXP_INIT( 0.0f );
	float dirZ ORRA_EXP_INIT( 1.0f );
	float casingMassKg ORRA_EXP_INIT( 0.0f );

	float coneHalfAngleRad ORRA_EXP_INIT( kExpPi );
	float ageSec ORRA_EXP_INIT( 0.0f );
	float heightOrDepthM ORRA_EXP_INIT( 0.0f );
	float ambientPressurePa ORRA_EXP_INIT( kExpStdAtmPa );

	uint32_t regimeId ORRA_EXP_INIT( kExplosiveTNT );
	uint32_t casingGeometry ORRA_EXP_INIT( kCasingBareCharge );
	uint32_t craterMedium ORRA_EXP_INIT( kCraterLooseSoil );
	uint32_t explosionId ORRA_EXP_INIT( 0u );
};
static_assert( sizeof( ExplosionEventGpu ) == 64u, "ExplosionEventGpu must be 64 bytes" );
static_assert( alignof( ExplosionEventGpu ) == 16u, "ExplosionEventGpu must be 16-byte aligned" );

// Blast evaluation query point (32 bytes exact).
struct alignas( 16 ) BlastQueryPointGpu {
	float posX ORRA_EXP_INIT( 0.0f );
	float posY ORRA_EXP_INIT( 0.0f );
	float posZ ORRA_EXP_INIT( 0.0f );
	float queryTimeSec ORRA_EXP_INIT( 0.0f );

	float surfaceNormalX ORRA_EXP_INIT( 0.0f );
	float surfaceNormalY ORRA_EXP_INIT( 0.0f );
	float surfaceNormalZ ORRA_EXP_INIT( 1.0f );
	uint32_t queryFlags ORRA_EXP_INIT( 0u );
};
static_assert( sizeof( BlastQueryPointGpu ) == 32u, "BlastQueryPointGpu must be 32 bytes" );

// Blast field sample returned by CPU & Metal GPU evaluators (48 bytes exact).
struct alignas( 16 ) BlastSampleGpu {
	float incidentOverpressurePa ORRA_EXP_INIT( 0.0f );
	float reflectedOverpressurePa ORRA_EXP_INIT( 0.0f );
	float dynamicPressurePa ORRA_EXP_INIT( 0.0f );
	float positivePhaseDurationSec ORRA_EXP_INIT( 0.0f );

	float arrivalTimeSec ORRA_EXP_INIT( 0.0f );
	float specificImpulsePaS ORRA_EXP_INIT( 0.0f );
	float instantaneousOverpressurePa ORRA_EXP_INIT( 0.0f );
	float thermalFluxWm2 ORRA_EXP_INIT( 0.0f );

	float soundSplDb ORRA_EXP_INIT( 0.0f );
	float vacuumSuctionPa ORRA_EXP_INIT( 0.0f );
	float bubblePeriodSec ORRA_EXP_INIT( 0.0f );
	uint32_t sampleFlags ORRA_EXP_INIT( 0u );
};
static_assert( sizeof( BlastSampleGpu ) == 48u, "BlastSampleGpu must be 48 bytes" );
static_assert( alignof( BlastSampleGpu ) == 16u, "BlastSampleGpu must be 16-byte aligned" );

// GPU Mott (1947) shrapnel dispersion kernel parameters (64 bytes exact).
struct alignas( 16 ) ShrapnelSpawnParamsGpu {
	float originX ORRA_EXP_INIT( 0.0f );
	float originY ORRA_EXP_INIT( 0.0f );
	float originZ ORRA_EXP_INIT( 0.0f );
	float gurneyVelMps ORRA_EXP_INIT( 1200.0f );

	float dirX ORRA_EXP_INIT( 1.0f );
	float dirY ORRA_EXP_INIT( 0.0f );
	float dirZ ORRA_EXP_INIT( 0.0f );
	float coneHalfAngleRad ORRA_EXP_INIT( kExpPi );

	float mottMuSqrtKg ORRA_EXP_INIT( 0.03f );
	float massNormalizationScale ORRA_EXP_INIT( 1.0f );
	float casingDensityKgM3 ORRA_EXP_INIT( 7850.0f );
	float speedSpreadFrac ORRA_EXP_INIT( 0.15f );

	uint32_t fragmentCount ORRA_EXP_INIT( 0u );
	uint32_t baseSeed ORRA_EXP_INIT( 1u );
	uint32_t startProjectileId ORRA_EXP_INIT( 1u );
	uint32_t ammoAndFlags ORRA_EXP_INIT( 0u );
};
static_assert( sizeof( ShrapnelSpawnParamsGpu ) == 64u, "ShrapnelSpawnParamsGpu must be 64 bytes" );

// Cratering result POD (24 bytes).
struct CraterResult {
	float apparentRadiusM ORRA_EXP_INIT( 0.0f );
	float apparentDepthM ORRA_EXP_INIT( 0.0f );
	float ejectaRadiusM ORRA_EXP_INIT( 0.0f );
	float displacedVolumeM3 ORRA_EXP_INIT( 0.0f );
	uint32_t mediumKind ORRA_EXP_INIT( kCraterLooseSoil );
	uint32_t explosionId ORRA_EXP_INIT( 0u );
};
static_assert( sizeof( CraterResult ) == 24u, "CraterResult must be 24 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ExplosiveRegimePropsGpu> &&
			   std::is_standard_layout_v<ExplosiveRegimePropsGpu> );
static_assert( std::is_trivially_copyable_v<ExplosionEventGpu> &&
			   std::is_standard_layout_v<ExplosionEventGpu> );
static_assert( std::is_trivially_copyable_v<BlastSampleGpu> && std::is_standard_layout_v<BlastSampleGpu> );
static_assert( std::is_trivially_copyable_v<ShrapnelSpawnParamsGpu> &&
			   std::is_standard_layout_v<ShrapnelSpawnParamsGpu> );
#endif

namespace exp_detail {

ORRA_EXP_INLINE float eAbs( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_EXP_INLINE float eMin( float a, float b ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_EXP_INLINE float eMax( float a, float b ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_EXP_INLINE float eClamp( float x, float lo, float hi ) ORRA_EXP_NOEXCEPT {
	return eMin( hi, eMax( lo, x ) );
}

ORRA_EXP_INLINE float eSqrt( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( eMax( 0.0f, x ) );
#else
	return std::sqrt( eMax( 0.0f, x ) );
#endif
}

ORRA_EXP_INLINE float eExp( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::exp( eClamp( x, -80.0f, 80.0f ) );
#else
	return std::exp( eClamp( x, -80.0f, 80.0f ) );
#endif
}

ORRA_EXP_INLINE float eLog( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::log( eMax( 1.0e-12f, x ) );
#else
	return std::log( eMax( 1.0e-12f, x ) );
#endif
}

ORRA_EXP_INLINE float eLog10( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::log10( eMax( 1.0e-12f, x ) );
#else
	return std::log10( eMax( 1.0e-12f, x ) );
#endif
}

ORRA_EXP_INLINE float ePowPos( float base, float exponent ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::pow( eMax( 1.0e-12f, base ), exponent );
#else
	return std::pow( eMax( 1.0e-12f, base ), exponent );
#endif
}

ORRA_EXP_INLINE float eCos( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_EXP_INLINE float eSin( float x ) ORRA_EXP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_EXP_INLINE uint32_t eHashU32( uint32_t x ) ORRA_EXP_NOEXCEPT {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

// Deterministic open-interval uniform float in (1e-6, 1 - 1e-6).
ORRA_EXP_INLINE float eHashUniform01( uint32_t seed, uint32_t salt ) ORRA_EXP_NOEXCEPT {
	const uint32_t h = eHashU32( seed ^ ( salt * 0x9e3779b1u ) );
	const float u = static_cast<float>( h >> 8u ) * ( 1.0f / 16777216.0f );
	return eClamp( u, 1.0e-6f, 1.0f - 1.0e-6f );
}

// Kingery & Bulmash (1984, ARBRL-TR-02555 Table 1) spherical free-air TNT incident overpressure [kPa].
// Valid for Z in [0.055, 40] m/kg^(1/3), with continuous near-field Z^-1.5 and far-field Z^-1.4066 tails.
ORRA_EXP_INLINE float evalKingeryBulmashSphericalKpa( float Z ) ORRA_EXP_NOEXCEPT {
	const float zc = eClamp( Z, 0.055f, 40.0f );
	const float t = eLog10( zc );
	const float u = -0.214362789151f + 1.35034249993f * t;
	float y = 0.0007684469735f;
	y = y * u + 0.00793030472242f;
	y = y * u - 0.00478507266747f;
	y = y * u - 0.0809228619888f;
	y = y * u - 0.00516226351334f;
	y = y * u + 0.336743114941f;
	y = y * u + 0.00804973591951f;
	y = y * u - 1.69012801396f;
	y = y * u + 2.611368669f;
	float pKpa = eExp( y * 2.30258509299f );
	if ( Z < 0.055f ) {
		pKpa *= ePowPos( 0.055f / eMax( Z, 0.01f ), 1.5f );
	} else if ( Z > 40.0f ) {
		pKpa *= ePowPos( 40.0f / Z, 1.4066f );
	}
	return pKpa;
}

// Kingery & Bulmash (1984, ARBRL-TR-02555 Table 2) / Swisdak (1994) hemispherical surface-burst TNT
// incident overpressure [kPa] with C0-matched transition at Z = 23.8 and continuous acoustic tail.
ORRA_EXP_INLINE float evalKingeryBulmashHemisphericalKpa( float Z ) ORRA_EXP_NOEXCEPT {
	const float zc = eClamp( Z, 0.2f, 198.5f );
	const float lz = eLog( zc );
	float y = 0.0f;
	if ( zc < 2.9f ) {
		y = 0.0685f;
		y = y * lz + 0.1117f;
		y = y * lz - 0.3229f;
		y = y * lz - 2.1069f;
		y = y * lz + 7.2106f;
	} else if ( zc < 23.8f ) {
		y = -0.01267f;
		y = y * lz + 0.0261f;
		y = y * lz + 0.40977f;
		y = y * lz - 3.0523f;
		y = y * lz + 7.5938f;
	} else {
		y = 6.0471f - 1.4066f * lz;
	}
	float pKpa = eExp( y );
	if ( Z < 0.2f ) {
		pKpa *= ePowPos( 0.2f / eMax( Z, 0.01f ), 1.5f );
	} else if ( Z > 198.5f ) {
		pKpa *= ePowPos( 198.5f / Z, 1.4066f );
	}
	return pKpa;
}

} // namespace exp_detail

// Calibrated physical catalog for all 12 explosive regimes.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE ExplosiveRegimePropsGpu makeExplosiveRegimeProps( uint32_t regimeId )
	ORRA_EXP_NOEXCEPT {
	ExplosiveRegimePropsGpu p{};
	p.regimeId = regimeId;
	p.tntEquivalenceRE = 1.00f;
	p.detonationVelocityMps = 6900.0f;
	p.gurneyConstantSqrt2EMps = 2370.0f;
	p.heatOfDetonationJPerKg = kExpTntHeatJPerKg;
	p.peakPressureScale = 1.00f;
	p.positivePhaseScale = 1.00f;
	p.negativeVacuumScale = 1.00f;
	p.thermalFraction01 = 0.22f;
	p.peakFireballTempK = 3100.0f;
	p.luminousFluxCandelaPerKg = 2.5e6f;
	p.acousticSplOffsetDb = 0.0f;
	p.jetVelocityMps = 0.0f;
	p.flags = kExpFlagNone;
	p.craterEfficiency = 1.00f;
	p.pad0 = 0.0f;

	switch ( regimeId ) {
		case kExplosiveBlackPowder:
			// Subsonic deflagration: lower peak pressure, longer push phase, dense sulfur smoke.
			p.tntEquivalenceRE = 0.55f;
			p.detonationVelocityMps = 400.0f;
			p.gurneyConstantSqrt2EMps = 620.0f;
			p.heatOfDetonationJPerKg = 2.80e6f;
			p.peakPressureScale = 0.30f;
			p.positivePhaseScale = 2.40f;
			p.negativeVacuumScale = 0.55f;
			p.thermalFraction01 = 0.34f;
			p.peakFireballTempK = 2250.0f;
			p.luminousFluxCandelaPerKg = 1.2e6f;
			p.flags = kExpFlagDeflagration | kExpFlagDenseSmokeCloud;
			p.craterEfficiency = 0.42f;
			return p;

		case kExplosiveTNT:
			return p;

		case kExplosiveC4Rdx:
			p.tntEquivalenceRE = 1.34f;
			p.detonationVelocityMps = 8092.0f;
			p.gurneyConstantSqrt2EMps = 2830.0f;
			p.heatOfDetonationJPerKg = 5.60e6f;
			p.peakPressureScale = 1.08f;
			p.positivePhaseScale = 0.96f;
			p.negativeVacuumScale = 1.05f;
			p.thermalFraction01 = 0.20f;
			p.peakFireballTempK = 3450.0f;
			p.luminousFluxCandelaPerKg = 3.2e6f;
			p.craterEfficiency = 1.18f;
			return p;

		case kExplosivePETN:
			p.tntEquivalenceRE = 1.66f;
			p.detonationVelocityMps = 8400.0f;
			p.gurneyConstantSqrt2EMps = 2930.0f;
			p.heatOfDetonationJPerKg = 5.80e6f;
			p.peakPressureScale = 1.14f;
			p.positivePhaseScale = 0.92f;
			p.negativeVacuumScale = 1.08f;
			p.thermalFraction01 = 0.19f;
			p.peakFireballTempK = 3600.0f;
			p.luminousFluxCandelaPerKg = 3.8e6f;
			p.craterEfficiency = 1.24f;
			return p;

		case kExplosiveThermobaricFAE:
			// Fuel-air aerobic afterburn: sustained positive phase, intense vacuum phase & fireball heat.
			p.tntEquivalenceRE = 1.45f;
			p.detonationVelocityMps = 2200.0f;
			p.gurneyConstantSqrt2EMps = 1400.0f;
			p.heatOfDetonationJPerKg = 11.5e6f;
			p.peakPressureScale = 0.88f;
			p.positivePhaseScale = 2.65f;
			p.negativeVacuumScale = 2.85f;
			p.thermalFraction01 = 0.58f;
			p.peakFireballTempK = 3000.0f;
			p.luminousFluxCandelaPerKg = 9.0e6f;
			p.flags = kExpFlagThermobaricVacuum | kExpFlagDenseSmokeCloud;
			p.craterEfficiency = 0.72f;
			return p;

		case kExplosiveFuelAirOilSlick:
			// Secondary oil/fuel pool vapor-cloud deflagration/ignition.
			p.tntEquivalenceRE = 0.65f;
			p.detonationVelocityMps = 1650.0f;
			p.gurneyConstantSqrt2EMps = 850.0f;
			p.heatOfDetonationJPerKg = 42.0e6f * 0.15f; // Prompt vapor-cloud participating fraction
			p.peakPressureScale = 0.42f;
			p.positivePhaseScale = 3.10f;
			p.negativeVacuumScale = 1.45f;
			p.thermalFraction01 = 0.65f;
			p.peakFireballTempK = 2400.0f;
			p.luminousFluxCandelaPerKg = 6.5e6f;
			p.flags = kExpFlagDeflagration | kExpFlagThermobaricVacuum | kExpFlagDenseSmokeCloud;
			p.craterEfficiency = 0.30f;
			return p;

		case kExplosiveWhitePhosphorus:
			// Low-brisance bursting burster scattering burning pyrophoric WP fragments & thick white smoke.
			p.tntEquivalenceRE = 0.32f;
			p.detonationVelocityMps = 3800.0f;
			p.gurneyConstantSqrt2EMps = 1150.0f;
			p.heatOfDetonationJPerKg = 15.0e6f * 0.35f;
			p.peakPressureScale = 0.48f;
			p.positivePhaseScale = 1.35f;
			p.negativeVacuumScale = 0.75f;
			p.thermalFraction01 = 0.72f;
			p.peakFireballTempK = 2850.0f;
			p.luminousFluxCandelaPerKg = 1.6e7f;
			p.flags = kExpFlagIncendiaryFragments | kExpFlagDenseSmokeCloud;
			p.craterEfficiency = 0.25f;
			return p;

		case kExplosiveStunFlashbang:
			// Pyrotechnic flash-bang: high acoustic SPL (~175 dB) & dazzling candela, non-lethal low pressure.
			p.tntEquivalenceRE = 0.015f;
			p.detonationVelocityMps = 1200.0f;
			p.gurneyConstantSqrt2EMps = 0.0f;
			p.heatOfDetonationJPerKg = 3.20e6f;
			p.peakPressureScale = 0.08f;
			p.positivePhaseScale = 0.45f;
			p.negativeVacuumScale = 0.25f;
			p.thermalFraction01 = 0.18f;
			p.peakFireballTempK = 3800.0f;
			p.luminousFluxCandelaPerKg = 6.5e8f;
			p.acousticSplOffsetDb = 24.0f;
			p.flags = kExpFlagNonLethalFlashbang;
			p.craterEfficiency = 0.02f;
			return p;

		case kExplosiveHeatShapedCharge:
			// Munroe lined cavity producing a hypervelocity copper jet (~8,500 m/s) plus secondary blast.
			p.tntEquivalenceRE = 1.35f;
			p.detonationVelocityMps = 8200.0f;
			p.gurneyConstantSqrt2EMps = 2780.0f;
			p.heatOfDetonationJPerKg = 5.40e6f;
			p.peakPressureScale = 0.90f;
			p.positivePhaseScale = 0.85f;
			p.negativeVacuumScale = 0.90f;
			p.thermalFraction01 = 0.24f;
			p.peakFireballTempK = 3500.0f;
			p.luminousFluxCandelaPerKg = 3.0e6f;
			p.jetVelocityMps = 8500.0f;
			p.flags = kExpFlagShapedChargeJet | kExpFlagDirectionalArc;
			p.craterEfficiency = 0.85f;
			return p;

		case kExplosiveDirectionalClaymoreAirburst:
			p.tntEquivalenceRE = 1.34f;
			p.detonationVelocityMps = 8050.0f;
			p.gurneyConstantSqrt2EMps = 2800.0f;
			p.heatOfDetonationJPerKg = 5.55e6f;
			p.peakPressureScale = 1.15f;
			p.positivePhaseScale = 0.95f;
			p.negativeVacuumScale = 1.00f;
			p.thermalFraction01 = 0.18f;
			p.peakFireballTempK = 3350.0f;
			p.luminousFluxCandelaPerKg = 2.8e6f;
			p.flags = kExpFlagDirectionalArc;
			p.craterEfficiency = 0.80f;
			return p;

		case kExplosiveUnderwaterDepthCharge:
			p.tntEquivalenceRE = 1.28f;
			p.detonationVelocityMps = 7500.0f;
			p.gurneyConstantSqrt2EMps = 2650.0f;
			p.heatOfDetonationJPerKg = 5.10e6f;
			p.peakPressureScale = 1.00f;
			p.positivePhaseScale = 1.00f;
			p.negativeVacuumScale = 0.0f;
			p.thermalFraction01 = 0.06f;
			p.peakFireballTempK = 2600.0f;
			p.luminousFluxCandelaPerKg = 5.0e5f;
			p.flags = kExpFlagUnderwater;
			p.craterEfficiency = 1.15f;
			return p;

		case kExplosiveAnfo:
			p.tntEquivalenceRE = 0.80f;
			p.detonationVelocityMps = 4200.0f;
			p.gurneyConstantSqrt2EMps = 1950.0f;
			p.heatOfDetonationJPerKg = 3.70e6f;
			p.peakPressureScale = 0.85f;
			p.positivePhaseScale = 1.25f;
			p.negativeVacuumScale = 0.95f;
			p.thermalFraction01 = 0.25f;
			p.peakFireballTempK = 2750.0f;
			p.luminousFluxCandelaPerKg = 1.8e6f;
			p.craterEfficiency = 1.10f;
			return p;

		default:
			return p;
	}
}

// Gurney equation for initial casing fragment velocity [m/s] as a function of C/M ratio and geometry.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE float evalGurneyVelocityMps( float gurneyConstSqrt2EMps, float chargeMassKg,
																float casingMassKg,
																uint32_t casingGeometry ) ORRA_EXP_NOEXCEPT {
	using namespace exp_detail;
	if ( gurneyConstSqrt2EMps <= 0.0f || chargeMassKg <= 1.0e-6f || casingMassKg <= 1.0e-6f ||
		 casingGeometry == kCasingBareCharge ) {
		return 0.0f;
	}
	const float cm = chargeMassKg / casingMassKg;
	const float mc = casingMassKg / chargeMassKg;
	switch ( casingGeometry ) {
		case kCasingSphericalShell:
			return gurneyConstSqrt2EMps * eSqrt( cm / ( 1.0f + 0.6f * cm ) );
		case kCasingCylindricalShell:
		case kCasingPreFragmentedMatrix:
			// Exact cylindrical Gurney formula: sqrt(2E) * sqrt((C/M) / (1 + 0.5*C/M)).
			return gurneyConstSqrt2EMps * eSqrt( cm / ( 1.0f + 0.5f * cm ) );
		case kCasingDirectionalOpenFace: {
			// Open-face sandwich (Claymore) Gurney formula: sqrt(2E) / sqrt((1 + 2*M/C)^3 / (3*(1 + M/C)) + M/C
			// + 1/3)
			const float a = ( 1.0f + 2.0f * mc );
			const float denom = ( ( a * a * a + 1.0f ) / ( 6.0f * ( 1.0f + mc ) ) ) + mc;
			return gurneyConstSqrt2EMps / eSqrt( eMax( 0.05f, denom ) );
		}
		default:
			return gurneyConstSqrt2EMps * eSqrt( cm / ( 1.0f + 0.5f * cm ) );
	}
}

// Mott (1947) exponential fragment mass sample: N(>m) = N0 * exp(-sqrt(m) / mu).
// Returns unnormalized fragment mass [kg]; expectation E[m] = 2 * mu^2.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE float sampleMottFragmentMassKg( float mottMuSqrtKg,
																   float uniform01 ) ORRA_EXP_NOEXCEPT {
	using namespace exp_detail;
	const float u = eClamp( uniform01, 1.0e-6f, 1.0f - 1.0e-6f );
	const float lnTerm = -eLog( 1.0f - u );
	const float sqrtM = eMax( 1.0e-5f, mottMuSqrtKg ) * lnTerm;
	return sqrtM * sqrtM;
}

// Evaluates Hopkinson-Cranz + Kingery-Bulmash / Kinney-Graham / Friedlander air blast
// or Cole (1948) + Willis bubble oscillation underwater shockwave at query point q.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE BlastSampleGpu
evalExplosionBlastAtPoint( const ORRA_EXP_THREAD ExplosionEventGpu& ev,
						   const ORRA_EXP_THREAD BlastQueryPointGpu& q, float airSpeedOfSoundMps = 340.29f,
						   float waterSpeedOfSoundMps = kExpWaterSoundSpeedMps ) ORRA_EXP_NOEXCEPT {
	using namespace exp_detail;
	BlastSampleGpu out{};
	const ExplosiveRegimePropsGpu props = makeExplosiveRegimeProps( ev.regimeId );

	const float dx = q.posX - ev.posX;
	const float dy = q.posY - ev.posY;
	const float dz = q.posZ - ev.posZ;
	const float dist = eMax( 0.15f, eSqrt( dx * dx + dy * dy + dz * dz ) );
	const float wTnt = eMax( 1.0e-4f, ev.chargeMassKg * props.tntEquivalenceRE );
	const float wCbrt = ePowPos( wTnt, 1.0f / 3.0f );
	const float Z = eClamp( dist / wCbrt, 0.05f, 1.0e5f ); // Hopkinson-Cranz scaled distance [m / kg^(1/3)]
	const float p0 = eMax( 20000.0f, ev.ambientPressurePa );

	// Directional gain for Claymore / HEAT / airburst Mach-stem reflection.
	float dirGain = 1.0f;
	if ( ( props.flags & kExpFlagDirectionalArc ) != 0u ) {
		const float dLen = eSqrt( ev.dirX * ev.dirX + ev.dirY * ev.dirY + ev.dirZ * ev.dirZ );
		if ( dLen > 1.0e-5f ) {
			const float cosTheta = ( dx * ev.dirX + dy * ev.dirY + dz * ev.dirZ ) / ( dist * dLen );
			const float cosCone = eCos( eClamp( ev.coneHalfAngleRad, 0.05f, kExpPi ) );
			dirGain = ( cosTheta >= cosCone ) ? 1.65f : 0.35f;
		}
	}
	const float hobScaled = ev.heightOrDepthM / wCbrt;

	if ( ( props.flags & kExpFlagUnderwater ) != 0u ) {
		// Cole (1948) underwater shockwave peak pressure (Pa) & Willis gas-bubble oscillation period (s).
		const float depthM = eMax( 0.5f, ev.heightOrDepthM );
		const float zInv = wCbrt / dist;
		const float pMaxPa = 52.4e6f * ePowPos( zInv, 1.13f );
		const float thetaSec = 8.4e-5f * wCbrt * ePowPos( zInv, -0.23f );
		const float cWater = eMax( 500.0f, waterSpeedOfSoundMps );
		const float tArr = dist / cWater;
		const float bubbleT = 2.11f * wCbrt / ePowPos( depthM + 10.08f, 5.0f / 6.0f );

		out.incidentOverpressurePa = pMaxPa;
		out.reflectedOverpressurePa = 2.0f * pMaxPa;
		out.dynamicPressurePa = ( pMaxPa * pMaxPa ) / ( 2.0f * 1025.0f * cWater * cWater );
		out.positivePhaseDurationSec = 5.0f * thetaSec;
		out.arrivalTimeSec = tArr;
		out.specificImpulsePaS = pMaxPa * thetaSec;
		out.bubblePeriodSec = bubbleT;
		out.vacuumSuctionPa = 0.0f;
		out.thermalFluxWm2 = 0.0f;
		out.sampleFlags = kExpFlagUnderwater;
		out.instantaneousOverpressurePa = 0.0f;

		const float tau = q.queryTimeSec - tArr;
		if ( tau >= 0.0f ) {
			const float primary = pMaxPa * eExp( -tau / eMax( 1.0e-6f, thetaSec ) );
			// First bubble collapse pulse near tau == bubbleT (~18% peak amplitude).
			const float bubbleDt = ( tau - bubbleT ) / eMax( 1.0e-4f, 6.0f * thetaSec );
			const float bubblePulse = 0.18f * pMaxPa * eExp( -0.5f * bubbleDt * bubbleDt );
			out.instantaneousOverpressurePa = primary + bubblePulse;
		}
		out.soundSplDb = ( pMaxPa > 1.0f ) ? ( 20.0f * eLog10( pMaxPa / 1.0e-6f ) ) : 0.0f;
		return out;
	}

	// Kingery-Bulmash (1984, ARBRL-TR-02555) spherical free-air vs hemispherical surface-burst overpressure.
	const float atmScale = p0 / kExpStdAtmPa;
	const float pFreePa = evalKingeryBulmashSphericalKpa( Z ) * 1000.0f * atmScale;
	const float pHemiPa = evalKingeryBulmashHemisphericalKpa( Z ) * 1000.0f * atmScale;
	const float surfBlend = ( hobScaled >= 0.0f && hobScaled < 3.0f ) ? eExp( -0.75f * hobScaled ) : 0.0f;
	const float pBasePa = pFreePa + ( pHemiPa - pFreePa ) * surfBlend;

	const float pIncident = pBasePa * props.peakPressureScale * dirGain;

	// Exact Rankine-Hugoniot normal reflected shock overpressure, optionally weighted by surface incidence.
	const float pReflNormal =
		2.0f * pIncident * ( 7.0f * p0 + 4.0f * pIncident ) / eMax( 1.0f, 7.0f * p0 + pIncident );
	float pReflected = pReflNormal;
	if ( ( q.queryFlags & 1u ) != 0u ) {
		const float nLen = eSqrt( q.surfaceNormalX * q.surfaceNormalX + q.surfaceNormalY * q.surfaceNormalY +
								  q.surfaceNormalZ * q.surfaceNormalZ );
		if ( nLen > 1.0e-5f ) {
			// Ray from explosion to point is (dx, dy, dz)/dist; normal facing explosion has dot < 0.
			const float facing01 = eClamp(
				-( dx * q.surfaceNormalX + dy * q.surfaceNormalY + dz * q.surfaceNormalZ ) / ( dist * nLen ),
				0.0f, 1.0f );
			pReflected = pIncident + ( pReflNormal - pIncident ) * facing01;
		}
	}

	// Dynamic blast wind pressure q_s = 2.5 * P_so^2 / (7*P_0 + P_so).
	const float qDynamic = ( 2.5f * pIncident * pIncident ) / eMax( 1.0f, 7.0f * p0 + pIncident );

	// Kinney-Graham positive-phase duration t_+ [s] (clamped Z avoids FP32 overflow at extreme far-field).
	const float zDur = eMin( Z, 100.0f );
	const float z054 = zDur / 0.54f;
	const float z002 = zDur / 0.02f;
	const float z074 = zDur / 0.74f;
	const float z69 = zDur / 6.9f;
	const float tPlusMsPerCbrtKg =
		( 980.0f * ( 1.0f + ePowPos( z054, 10.0f ) ) ) /
		( ( 1.0f + ePowPos( z002, 3.0f ) ) * ( 1.0f + ePowPos( z074, 6.0f ) ) * eSqrt( 1.0f + z69 * z69 ) );
	const float farFieldStretch = ( Z > 100.0f ) ? ePowPos( Z / 100.0f, 0.15f ) : 1.0f;
	const float tPlusSec =
		eMax( 1.0e-4f, ( tPlusMsPerCbrtKg * 0.001f ) * wCbrt * farFieldStretch * props.positivePhaseScale );

	// Shock-front Mach number M_s = sqrt(1 + (6 / 7) * P_so / P_0) -> faster-than-sound arrival near GZ.
	const float cAir = eMax( 150.0f, airSpeedOfSoundMps );
	const float shockMach = eSqrt( 1.0f + ( 6.0f / 7.0f ) * ( pIncident / p0 ) );
	const float avgFrontSpeed = cAir * ( 0.45f * shockMach + 0.55f );
	const float tArrival = dist / eMax( cAir, avgFrontSpeed );

	// Friedlander decay parameter b(P_so / P_0) and exact positive-phase specific impulse.
	const float overRatio = pIncident / p0;
	const float bDecay = eClamp( 0.45f + 1.35f * ePowPos( eMax( 0.01f, overRatio ), 0.42f ), 0.35f, 8.0f );
	const float impulseShape = ( bDecay - 1.0f + eExp( -bDecay ) ) / ( bDecay * bDecay );
	const float specificImpulse = pIncident * tPlusSec * impulseShape;

	// Negative-phase suction amplitude (amplified for Thermobaric FAE vacuum collapse).
	const float suctionPa =
		eMin( p0 * 0.85f, pIncident * 0.14f * props.negativeVacuumScale / ( 1.0f + 0.25f * overRatio ) );

	// Instantaneous Friedlander waveform at queryTimeSec.
	const float tau = q.queryTimeSec - tArrival;
	float pInstant = 0.0f;
	if ( tau >= 0.0f ) {
		const float u = tau / tPlusSec;
		if ( u <= 1.0f ) {
			pInstant = pIncident * ( 1.0f - u ) * eExp( -bDecay * u );
		} else if ( u <= 3.5f ) {
			// Smooth negative-phase underpressure lobe peaking around u ~ 1.65.
			const float v = ( u - 1.0f ) / 2.5f;
			pInstant = -suctionPa * eSin( kExpPi * v ) * eExp( -1.2f * v );
		}
	}

	// Radiant & convective fireball thermal flux [W/m^2] at distance R.
	const float totalThermalJ = ev.chargeMassKg * props.heatOfDetonationJPerKg * props.thermalFraction01;
	const float burnDurationSec = eMax( 0.02f, 8.0f * tPlusSec );
	const float areaSphere = 4.0f * kExpPi * dist * dist;
	const float thermalAtmoAtten = eExp( -0.015f * dist );
	const float thermalFlux = ( totalThermalJ / ( burnDurationSec * areaSphere ) ) * thermalAtmoAtten;

	// Peak acoustic SPL [dB re 20 uPa] (flashbang adds pyrotechnic acoustic peak offset).
	const float baseSpl = ( pIncident > 1.0e-4f ) ? ( 20.0f * eLog10( pIncident / kExpRefHearingPa ) ) : 0.0f;

	out.incidentOverpressurePa = pIncident;
	out.reflectedOverpressurePa = pReflected;
	out.dynamicPressurePa = qDynamic;
	out.positivePhaseDurationSec = tPlusSec;
	out.arrivalTimeSec = tArrival;
	out.specificImpulsePaS = specificImpulse;
	out.instantaneousOverpressurePa = pInstant;
	out.thermalFluxWm2 = thermalFlux;
	out.soundSplDb = eClamp( baseSpl + props.acousticSplOffsetDb, 0.0f, 225.0f );
	out.vacuumSuctionPa = suctionPa;
	out.bubblePeriodSec = 0.0f;
	out.sampleFlags = props.flags;
	return out;
}

// Evaluates soil/masonry/concrete crater geometry via cube-root blast scaling.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE CraterResult
evalExplosionCrater( const ORRA_EXP_THREAD ExplosionEventGpu& ev ) ORRA_EXP_NOEXCEPT {
	using namespace exp_detail;
	CraterResult out{};
	out.mediumKind = ev.craterMedium;
	out.explosionId = ev.explosionId;

	const ExplosiveRegimePropsGpu props = makeExplosiveRegimeProps( ev.regimeId );
	const float wEff = eMax( 0.0f, ev.chargeMassKg * props.tntEquivalenceRE * props.craterEfficiency );
	if ( wEff <= 1.0e-5f ) {
		return out;
	}
	const float wCbrt = ePowPos( wEff, 1.0f / 3.0f );

	// Medium cube-root radius & depth coefficients [m / kg^(1/3)] (surface burst baseline).
	float kRadius = 0.80f;
	float kDepth = 0.35f;
	switch ( ev.craterMedium ) {
		case kCraterLooseSoil:
			kRadius = 0.82f;
			kDepth = 0.38f;
			break;
		case kCraterDrySand:
			kRadius = 0.88f;
			kDepth = 0.34f;
			break;
		case kCraterCompactClay:
			kRadius = 0.68f;
			kDepth = 0.30f;
			break;
		case kCraterAsphaltMasonry:
			kRadius = 0.48f;
			kDepth = 0.21f;
			break;
		case kCraterReinforcedConcrete:
			kRadius = 0.30f;
			kDepth = 0.13f;
			break;
		case kCraterBedrock:
			kRadius = 0.22f;
			kDepth = 0.09f;
			break;
		case kCraterWater:
			kRadius = 1.45f;
			kDepth = 0.90f;
			break;
		default:
			break;
	}

	// Height-of-burst attenuation (high airburst produces shallow/zero ground crater).
	const float hobRatio = eMax( 0.0f, ev.heightOrDepthM ) / eMax( 0.05f, wCbrt );
	const float hobFactor = ( ( props.flags & kExpFlagUnderwater ) != 0u ) ? 1.0f : eExp( -0.95f * hobRatio );
	out.apparentRadiusM = kRadius * wCbrt * hobFactor;
	out.apparentDepthM = kDepth * wCbrt * hobFactor;
	out.ejectaRadiusM = out.apparentRadiusM * 3.2f;
	// Paraboloid crater volume: V = 0.5 * pi * R^2 * D.
	out.displacedVolumeM3 = 0.5f * kExpPi * out.apparentRadiusM * out.apparentRadiusM * out.apparentDepthM;
	return out;
}

// Deterministic Mott shrapnel projectile builder shared by C++20 CPU and Metal 3.1 GPU.
ORRA_EXP_NODISCARD ORRA_EXP_INLINE ProjectileStateGpu buildMottShrapnelFragment(
	const ORRA_EXP_THREAD ShrapnelSpawnParamsGpu& sp, uint32_t fragIndex ) ORRA_EXP_NOEXCEPT {
	using namespace exp_detail;
	ProjectileStateGpu p{};
	const uint32_t seed = sp.baseSeed + fragIndex * 1664525u + 1013904223u;
	const float uMass = eHashUniform01( seed, 1u );
	const float uTheta = eHashUniform01( seed, 2u );
	const float uPhi = eHashUniform01( seed, 3u );
	const float uSpeed = eHashUniform01( seed, 4u );

	const float rawMass = sampleMottFragmentMassKg( sp.mottMuSqrtKg, uMass );
	const float massKg = eMax( kExpMinShrapnelMassKg, rawMass * eMax( 1.0e-6f, sp.massNormalizationScale ) );

	// Construct orthonormal basis around dispersion axis dir.
	const float dLen = eSqrt( sp.dirX * sp.dirX + sp.dirY * sp.dirY + sp.dirZ * sp.dirZ );
	const float ax = ( dLen > 1.0e-5f ) ? ( sp.dirX / dLen ) : 0.0f;
	const float ay = ( dLen > 1.0e-5f ) ? ( sp.dirY / dLen ) : 0.0f;
	const float az = ( dLen > 1.0e-5f ) ? ( sp.dirZ / dLen ) : 1.0f;

	float tx = ( eAbs( az ) < 0.9f ) ? -ay : 0.0f;
	float ty = ( eAbs( az ) < 0.9f ) ? ax : -az;
	float tz = ( eAbs( az ) < 0.9f ) ? 0.0f : ay;
	const float tLen = eMax( 1.0e-6f, eSqrt( tx * tx + ty * ty + tz * tz ) );
	tx /= tLen;
	ty /= tLen;
	tz /= tLen;
	const float bx = ay * tz - az * ty;
	const float by = az * tx - ax * tz;
	const float bz = ax * ty - ay * tx;

	// Uniform solid-angle sampling inside cone [0, coneHalfAngleRad].
	const float cosMax = eCos( eClamp( sp.coneHalfAngleRad, 0.01f, kExpPi ) );
	const float cosTheta = 1.0f - uTheta * ( 1.0f - cosMax );
	const float sinTheta = eSqrt( eMax( 0.0f, 1.0f - cosTheta * cosTheta ) );
	const float phi = kExpTwoPi * uPhi;
	const float cPhi = eCos( phi );
	const float sPhi = eSin( phi );

	const float vxDir = ax * cosTheta + ( tx * cPhi + bx * sPhi ) * sinTheta;
	const float vyDir = ay * cosTheta + ( ty * cPhi + by * sPhi ) * sinTheta;
	const float vzDir = az * cosTheta + ( tz * cPhi + bz * sPhi ) * sinTheta;

	// Smaller fragments eject slightly faster than heavier chunks around Gurney mean speed.
	const float speedJitter = 1.0f + sp.speedSpreadFrac * ( 2.0f * uSpeed - 1.0f );
	const float launchSpeed = eMax( 5.0f, sp.gurneyVelMps * speedJitter );

	// Equivalent spherical diameter from casing metal density; form factor i = 1 -> BC = m / d^2.
	const float volM3 = massKg / eMax( 500.0f, sp.casingDensityKgM3 );
	const float diamM = ePowPos( ( 6.0f * volM3 ) / kExpPi, 1.0f / 3.0f );

	p.posX = sp.originX;
	p.posY = sp.originY;
	p.posZ = sp.originZ;
	p.ageSec = 0.0f;
	p.velX = vxDir * launchSpeed;
	p.velY = vyDir * launchSpeed;
	p.velZ = vzDir * launchSpeed;
	p.massKg = massKg;
	p.ballisticCoeffKgM2 = massKg / eMax( 1.0e-7f, diamM * diamM );
	p.diameterM = diamM;
	p.spinRateRadPerS = 0.0f;
	p.yawDeg = 35.0f * uSpeed;

	const uint32_t ammoType = sp.ammoAndFlags & 0xffu;
	const uint32_t extraFlags = ( sp.ammoAndFlags >> 8u ) & 0xffu;
	uint32_t projFlags = kProjFlagActive | kProjFlagSpallOrShrapnel | kProjFlagTumbling | extraFlags;
	if ( launchSpeed > 343.0f ) {
		projFlags |= kProjFlagSupersonic;
	}
	p.packedMeta =
		packProjectileMeta( ammoType, kDragModelShrapnelIrregular, kWeaponExplosionShrapnel, projFlags );
	p.burnTimeRemainingSec = 0.0f;
	p.targetAndSourceId = sp.baseSeed;
	p.projectileId = sp.startProjectileId + fragIndex;
	return p;
}

} // namespace ballistics
} // namespace combat
} // namespace engine

#undef ORRA_EXP_CONST
#undef ORRA_EXP_INIT
#undef ORRA_EXP_THREAD
#undef ORRA_EXP_INLINE
#undef ORRA_EXP_NOEXCEPT
#undef ORRA_EXP_NODISCARD

#endif // ORRA_ENGINE_COMBAT_BALLISTICS_EXPLOSIONS_AND_FRAGMENTATION_H
