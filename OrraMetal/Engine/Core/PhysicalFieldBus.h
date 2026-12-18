#pragma once
#ifndef ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED
#define ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for OrraMetal's 6-port PhysicalFieldBus.
// Objective-C Metal handles are strictly isolated under !__METAL_VERSION__ && __OBJC__
// to preserve identical C++ ODR layout across .cpp and .mm translation units.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PFB_CONST static constant constexpr
#define ORRA_PFB_INIT( x )
#define ORRA_PFB_INLINE inline
#define ORRA_PFB_NOEXCEPT
#define ORRA_PFB_NODISCARD
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif
#define ORRA_PFB_CONST inline constexpr
#define ORRA_PFB_INIT( x ) = x
#define ORRA_PFB_INLINE inline constexpr
#define ORRA_PFB_NOEXCEPT noexcept
#define ORRA_PFB_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace core {
namespace fields {

ORRA_PFB_CONST uint32_t kFieldBusCacheLineBytes = 128u;
ORRA_PFB_CONST uint32_t kFieldBusMaxProducersPerPort = 16u;
ORRA_PFB_CONST uint32_t kFieldBusMaxActiveIlluminants = 32u;
ORRA_PFB_CONST uint32_t kFieldBusDefaultDepositCapacity = 16384u;
ORRA_PFB_CONST uint32_t kFieldBusDefaultPressureCapacity = 4096u;
ORRA_PFB_CONST uint32_t kFieldBusMaxConfiguredCapacity = 1048576u;

// SI ambient baseline constants (20 C, 1 atm dry air, CIE D65).
ORRA_PFB_CONST float kAmbientTemperatureKelvin = 293.15f;
ORRA_PFB_CONST float kAmbientStdAtmPa = 101325.0f;
ORRA_PFB_CONST float kAmbientAirDensityKgPerM3 = 1.2041f;
ORRA_PFB_CONST float kAmbientRelativeHumidity = 0.5f;
ORRA_PFB_CONST float kAmbientWindMps = 0.5f;
ORRA_PFB_CONST float kWaterSurfaceTensionNpm = 0.0728f;
ORRA_PFB_CONST float kD65CctKelvin = 6504.0f;

enum SurfaceDepositSourceKind : uint32_t {
	kDepositSourceUnknown = 0u,
	kDepositSourceApicSplash = 1u,
	kDepositSourceVfxSpray = 2u,
	kDepositSourceXpbdJet = 3u,
	kDepositSourceRain = 4u,
	kDepositSourceWound = 5u,
	kDepositSourceCustom = 6u,
};

enum SurfaceDepositFlags : uint32_t {
	kDepositFlagNone = 0u,
	kDepositFlagHighWeberAtomized = 1u << 0u,
	kDepositFlagHotThermal = 1u << 1u,
	kDepositFlagVolatile = 1u << 2u,
	kDepositFlagPressurized = 1u << 3u,
};

enum PressureImpulseSourceKind : uint32_t {
	kPressureSourceUnknown = 0u,
	kPressureSourceBlastShock = 1u,
	kPressureSourceCavitationCollapse = 2u,
	kPressureSourceWaterHammer = 3u,
	kPressureSourcePneumaticRupture = 4u,
	kPressureSourceVenturiSuction = 5u,
	kPressureSourceCustom = 6u,
};

enum PressureImpulseFlags : uint32_t {
	kPressureFlagNone = 0u,
	kPressureFlagNegativeSuction = 1u << 0u,
	kPressureFlagSupersonicShock = 1u << 1u,
	kPressureFlagAcousticOnly = 1u << 2u,
	kPressureFlagStructuralHazard = 1u << 3u,
};

enum SurfaceLiquidFlags : uint32_t {
	kSurfFlagNone = 0u,
	kSurfFlagStandingPuddle = 1u << 0u,
	kSurfFlagCoagulated = 1u << 1u,
	kSurfFlagEfflorescent = 1u << 2u,
	kSurfFlagCracked = 1u << 3u,
	kSurfFlagFlammableOil = 1u << 4u,
	kSurfFlagCorrosive = 1u << 5u,
	kSurfFlagStickyResin = 1u << 6u,
	kSurfFlagSlurryMud = 1u << 7u,
	kSurfFlagFrozenIce = 1u << 8u,
};

enum LiquidSpeciesId : uint32_t {
	kLiquidSpeciesNone = 0u,
	kLiquidSpeciesFreshWater = 1u,
	kLiquidSpeciesSaltBrine = 2u,
	kLiquidSpeciesArterialBlood = 3u,
	kLiquidSpeciesVenousBlood = 4u,
	kLiquidSpeciesLampOil = 5u,
	kLiquidSpeciesTarPitch = 6u,
	kLiquidSpeciesAcidCorrosive = 7u,
	kLiquidSpeciesMudSlurry = 8u,
	kLiquidSpeciesPlantResin = 9u,
	kLiquidSpeciesInkDye = 10u,
	kLiquidSpeciesCustomBase = 1024u,
};

enum MediumFlags : uint32_t {
	kMediumNone = 0u,
	kMediumGas = 1u << 0u,
	kMediumLiquid = 1u << 1u,
	kMediumShockFront = 1u << 2u,
	kMediumCavitation = 1u << 3u,
};

enum ThermalFlags : uint32_t {
	kThermalNone = 0u,
	kThermalIgniting = 1u << 0u,
	kThermalBoiling = 1u << 1u,
	kThermalFreezing = 1u << 2u,
};

enum SpectralIlluminantFlags : uint32_t {
	kIlluminantFlagNone = 0u,
	kIlluminantFlagDominant = 1u << 0u,
	kIlluminantFlagDirectional = 1u << 1u,
	kIlluminantFlagCastsShadows = 1u << 2u,
	kIlluminantFlagHasUvComponent = 1u << 3u,
};

// Numerically aligned with olfactory SensoryTag chemical slots without depending on Engine/AI.
enum SmellChemicalClass : uint32_t {
	kSmellClassNone = 0u,
	kSmellClassBlood = 1u,
	kSmellClassSmoke = 2u,
	kSmellClassWetOrganic = 3u,
	kSmellClassMetallicIron = 4u,
	kSmellClassOilHydrocarbon = 5u,
	kSmellClassCarrion = 6u,
	kSmellClassSaltBrine = 11u,
	kSmellClassCorrosiveAcid = 12u,
	kSmellClassSulfurAsh = 13u,
	kSmellClassSolventToxic = 14u,
	kSmellClassFreshWater = 15u,
	kSmellClassAromaticResin = 16u,
};

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t packSurfaceDepositMeta( uint32_t speciesId, uint32_t sourceKind,
																	uint32_t flags ) ORRA_PFB_NOEXCEPT {
	return ( speciesId & 0xffffu ) | ( ( sourceKind & 0xffu ) << 16u ) | ( ( flags & 0xffu ) << 24u );
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t unpackDepositSpeciesId( uint32_t speciesAndFlags )
	ORRA_PFB_NOEXCEPT {
	return speciesAndFlags & 0xffffu;
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t unpackDepositSourceKind( uint32_t speciesAndFlags )
	ORRA_PFB_NOEXCEPT {
	return ( speciesAndFlags >> 16u ) & 0xffu;
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t unpackDepositFlags( uint32_t speciesAndFlags ) ORRA_PFB_NOEXCEPT {
	return ( speciesAndFlags >> 24u ) & 0xffu;
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t packPressureImpulseMeta( uint32_t sourceKind,
																	 uint32_t flags ) ORRA_PFB_NOEXCEPT {
	return ( sourceKind & 0xffu ) | ( ( flags & 0xffffffu ) << 8u );
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t unpackPressureSourceKind( uint32_t sourceAndFlags )
	ORRA_PFB_NOEXCEPT {
	return sourceAndFlags & 0xffu;
}

ORRA_PFB_NODISCARD ORRA_PFB_INLINE uint32_t unpackPressureFlags( uint32_t sourceAndFlags ) ORRA_PFB_NOEXCEPT {
	return ( sourceAndFlags >> 8u ) & 0xffffffu;
}

// Universal liquid/droplet-to-surface deposit event (32 bytes exact).
// speciesAndFlags: [0..15] speciesId, [16..23] sourceKind, [24..31] flags.
struct SurfaceDepositEventGpu {
	float worldX ORRA_PFB_INIT( 0.0f );
	float worldY ORRA_PFB_INIT( 0.0f );
	float worldZ ORRA_PFB_INIT( 0.0f );
	float volumeMl ORRA_PFB_INIT( 0.0f );
	uint32_t speciesAndFlags ORRA_PFB_INIT( 0u );
	float impactSpeedMps ORRA_PFB_INIT( 0.0f );
	float tempC ORRA_PFB_INIT( 20.0f );
	float soluteConcentration01 ORRA_PFB_INIT( 0.0f );
};
static_assert( sizeof( SurfaceDepositEventGpu ) == 32, "SurfaceDepositEventGpu ABI must be 32 bytes" );

// Universal overpressure / blast / cavitation / water-hammer / suction impulse (32 bytes exact).
// sourceAndFlags: [0..7] sourceKind, [8..31] flags.
struct PressureImpulseEventGpu {
	float worldX ORRA_PFB_INIT( 0.0f );
	float worldY ORRA_PFB_INIT( 0.0f );
	float worldZ ORRA_PFB_INIT( 0.0f );
	float overpressurePa ORRA_PFB_INIT( 0.0f );
	float impulseDirX ORRA_PFB_INIT( 0.0f );
	float impulseDirY ORRA_PFB_INIT( 0.0f );
	float impulseDirZ ORRA_PFB_INIT( 0.0f );
	uint32_t sourceAndFlags ORRA_PFB_INIT( 0u );
};
static_assert( sizeof( PressureImpulseEventGpu ) == 32, "PressureImpulseEventGpu ABI must be 32 bytes" );

// Point sample returned by SurfaceLiquidField consumers (48 bytes exact).
struct SurfaceLiquidSample {
	float filmThicknessMm ORRA_PFB_INIT( 0.0f );
	float poreSaturation01 ORRA_PFB_INIT( 0.0f );
	float seepageDepthMm ORRA_PFB_INIT( 0.0f );
	float ageSec ORRA_PFB_INIT( 0.0f );
	float frictionMultiplier ORRA_PFB_INIT( 1.0f );
	float acousticAbsorptionShift ORRA_PFB_INIT( 0.0f );
	float scentVolatility01 ORRA_PFB_INIT( 0.0f );
	float visualTrailContrast01 ORRA_PFB_INIT( 0.0f );
	uint32_t primarySpeciesId ORRA_PFB_INIT( kLiquidSpeciesNone );
	uint32_t secondarySpeciesId ORRA_PFB_INIT( kLiquidSpeciesNone );
	float speciesMixFrac ORRA_PFB_INIT( 0.0f );
	uint32_t surfaceFlags ORRA_PFB_INIT( kSurfFlagNone );
};
static_assert( sizeof( SurfaceLiquidSample ) == 48, "SurfaceLiquidSample ABI must be 48 bytes" );

// Superposed aerodynamic / blast / fluid continuum velocity & pressure sample (32 bytes exact).
struct VelocityPressureSample {
	float velX ORRA_PFB_INIT( 0.0f );
	float velY ORRA_PFB_INIT( 0.0f );
	float velZ ORRA_PFB_INIT( 0.0f );
	float overpressurePa ORRA_PFB_INIT( 0.0f );
	float densityKgM3 ORRA_PFB_INIT( kAmbientAirDensityKgPerM3 );
	float temperatureK ORRA_PFB_INIT( kAmbientTemperatureKelvin );
	float vorticityMagPerS ORRA_PFB_INIT( 0.0f );
	uint32_t mediumFlags ORRA_PFB_INIT( kMediumGas );
};
static_assert( sizeof( VelocityPressureSample ) == 32, "VelocityPressureSample ABI must be 32 bytes" );

// Local thermal, phase, humidity, and weather sample (24 bytes exact).
struct ThermalSample {
	float temperatureK ORRA_PFB_INIT( kAmbientTemperatureKelvin );
	float heatFluxWm2 ORRA_PFB_INIT( 0.0f );
	float relativeHumidity01 ORRA_PFB_INIT( kAmbientRelativeHumidity );
	float ambientWindMps ORRA_PFB_INIT( kAmbientWindMps );
	float rainRateMmHr ORRA_PFB_INIT( 0.0f );
	uint32_t thermalFlags ORRA_PFB_INIT( kThermalNone );
};
static_assert( sizeof( ThermalSample ) == 24, "ThermalSample ABI must be 24 bytes" );

// Porous substrate microstructure sample for seepage, staining, and contact angle (32 bytes exact).
struct PorousSubstrateSample {
	float porosity01 ORRA_PFB_INIT( 0.0f );
	float poreRadiusUm ORRA_PFB_INIT( 0.0f );
	float permeabilityLog10M2 ORRA_PFB_INIT( -18.0f );
	float anisotropyRatio ORRA_PFB_INIT( 1.0f );
	float tangentDirX ORRA_PFB_INIT( 1.0f );
	float tangentDirY ORRA_PFB_INIT( 0.0f );
	float coatingBarrier01 ORRA_PFB_INIT( 0.0f );
	float baseContactAngleDeg ORRA_PFB_INIT( 65.0f );
};
static_assert( sizeof( PorousSubstrateSample ) == 32, "PorousSubstrateSample ABI must be 32 bytes" );

// Active physical illuminant descriptor compatible with engine::color::IlluminantId (32 bytes exact).
struct SpectralIlluminantSample {
	uint32_t illuminantId ORRA_PFB_INIT( 0u );
	float cctKelvin ORRA_PFB_INIT( kD65CctKelvin );
	float tintDuv ORRA_PFB_INIT( 0.0f );
	float intensityLux ORRA_PFB_INIT( 0.0f );
	float dirX ORRA_PFB_INIT( 0.0f );
	float dirY ORRA_PFB_INIT( 0.0f );
	float dirZ ORRA_PFB_INIT( 1.0f );
	uint32_t flags ORRA_PFB_INIT( kIlluminantFlagNone );
};
static_assert( sizeof( SpectralIlluminantSample ) == 32, "SpectralIlluminantSample ABI must be 32 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<SurfaceDepositEventGpu> &&
			   std::is_standard_layout_v<SurfaceDepositEventGpu> );
static_assert( std::is_trivially_copyable_v<PressureImpulseEventGpu> &&
			   std::is_standard_layout_v<PressureImpulseEventGpu> );
static_assert( std::is_trivially_copyable_v<SurfaceLiquidSample> &&
			   std::is_standard_layout_v<SurfaceLiquidSample> );
static_assert( std::is_trivially_copyable_v<VelocityPressureSample> &&
			   std::is_standard_layout_v<VelocityPressureSample> );
static_assert( std::is_trivially_copyable_v<ThermalSample> && std::is_standard_layout_v<ThermalSample> );
static_assert( std::is_trivially_copyable_v<PorousSubstrateSample> &&
			   std::is_standard_layout_v<PorousSubstrateSample> );
static_assert( std::is_trivially_copyable_v<SpectralIlluminantSample> &&
			   std::is_standard_layout_v<SpectralIlluminantSample> );
#endif

#if !defined( __METAL_VERSION__ ) && defined( __OBJC__ )

// Non-owning Objective-C++ GPU handle views for each GPU-capable bus port.
struct VelocityPressureGpuView {
	id<MTLBuffer> vdbBrickTable = nil;
	id<MTLBuffer> vdbVelDivPool = nil;
	id<MTLBuffer> vortexBuffer = nil;
	id<MTLBuffer> blastPressureGrid = nil;
	id<MTLBuffer> apicVelocityGrid = nil;

	[[nodiscard]] bool hasAny() const noexcept {
		return vdbBrickTable != nil || vdbVelDivPool != nil || vortexBuffer != nil ||
			   blastPressureGrid != nil || apicVelocityGrid != nil;
	}
};

struct SurfaceLiquidGpuView {
	id<MTLBuffer> depositEventRing = nil;
	id<MTLBuffer> depositCounterBuf = nil;
	id<MTLBuffer> liquidSpeciesTable = nil;
	id<MTLTexture> texLiquidStainAtlas = nil;
	id<MTLTexture> texLiquidOpticalAux = nil;

	[[nodiscard]] bool hasAny() const noexcept {
		return depositEventRing != nil || depositCounterBuf != nil || liquidSpeciesTable != nil ||
			   texLiquidStainAtlas != nil || texLiquidOpticalAux != nil;
	}
};

struct ThermalPhaseGpuView {
	id<MTLBuffer> thermalFieldBuffer = nil;
	id<MTLBuffer> combustionGridBuffer = nil;
	id<MTLTexture> texThermalAtlas = nil;

	[[nodiscard]] bool hasAny() const noexcept {
		return thermalFieldBuffer != nil || combustionGridBuffer != nil || texThermalAtlas != nil;
	}
};

struct PorousSubstrateGpuView {
	id<MTLBuffer> substrateTableBuffer = nil;
	id<MTLTexture> texPorosityAtlas = nil;
	id<MTLTexture> texSubstrateFeedbackAtlas = nil;

	[[nodiscard]] bool hasAny() const noexcept {
		return substrateTableBuffer != nil || texPorosityAtlas != nil || texSubstrateFeedbackAtlas != nil;
	}
};

struct GeometrySdfGpuView {
	id<MTLAccelerationStructure> worldTlas = nil;
	id<MTLBuffer> colliderSdfBuffer = nil;

	[[nodiscard]] bool hasAny() const noexcept { return worldTlas != nil || colliderSdfBuffer != nil; }
};

#endif // !defined( __METAL_VERSION__ ) && defined( __OBJC__ )

} // namespace fields
} // namespace core
} // namespace engine

#undef ORRA_PFB_CONST
#undef ORRA_PFB_INIT
#undef ORRA_PFB_INLINE
#undef ORRA_PFB_NOEXCEPT
#undef ORRA_PFB_NODISCARD

#endif // ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED
