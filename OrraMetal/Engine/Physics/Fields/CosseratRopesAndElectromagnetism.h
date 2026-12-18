#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FIELDS_COSSERAT_ROPES_AND_ELECTROMAGNETISM_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FIELDS_COSSERAT_ROPES_AND_ELECTROMAGNETISM_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for Cosserat elastic rods, electrical conduction
// networks & Paschen dielectric arcing, magnetostatics/ferromagnetism, and pyrolysis/fire.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CREM_CONST static constant constexpr
#define ORRA_CREM_INIT( x )
#define ORRA_CREM_INLINE inline
#define ORRA_CREM_NOEXCEPT
#define ORRA_CREM_NODISCARD
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_CREM_CONST inline constexpr
#define ORRA_CREM_INIT( x ) = x
#define ORRA_CREM_INLINE inline constexpr
#define ORRA_CREM_NOEXCEPT noexcept
#define ORRA_CREM_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace physics {
namespace fields {

ORRA_CREM_CONST uint32_t kInvalidFieldEntityId = 0xFFFFFFFFu;

// Immutable SI physical and mathematical constants (CODATA 2018 / NIST).
ORRA_CREM_CONST float kPi = 3.14159265358979323846f;
ORRA_CREM_CONST float kTwoPi = 6.28318530717958647692f;
ORRA_CREM_CONST float kInvFourPi = 0.07957747154594766788f;
ORRA_CREM_CONST float kStdGravityMps2 = 9.80665f;
ORRA_CREM_CONST float kZeroCelsiusKelvin = 273.15f;
ORRA_CREM_CONST float kAmbientTempKelvin = 293.15f;
ORRA_CREM_CONST float kBoilingWaterKelvin = 373.15f;
ORRA_CREM_CONST float kStdAtmPa = 101325.0f;
ORRA_CREM_CONST float kStefanBoltzmannWm2K4 = 5.670374419e-8f;
ORRA_CREM_CONST float kWaterLatentHeatJPerKg = 2.26e6f;
ORRA_CREM_CONST float kVacuumPermeabilityTmPerA = 1.25663706212e-6f;
ORRA_CREM_CONST float kMu0OverFourPi = 1.0e-7f;

enum CosseratRodKind : uint32_t {
	kRodKindRope = 0u,
	kRodKindSteelCable = 1u,
	kRodKindLinkedChain = 2u,
	kRodKindGrapplingHook = 3u,
	kRodKindFireHose = 4u,
	kRodKindHelicalSpring = 5u,
};

enum CosseratRodFlags : uint32_t {
	kRodFlagNone = 0u,
	kRodFlagActive = 1u << 0u,
	kRodFlagSnapped = 1u << 1u,
	kRodFlagTensionOnly = 1u << 2u,
	kRodFlagPressurized = 1u << 3u,
	kRodFlagConductive = 1u << 4u,
	kRodFlagPulleyContact = 1u << 5u,
};

enum CircuitElementKind : uint32_t {
	kCircuitElemResistor = 0u,
	kCircuitElemWire = 1u,
	kCircuitElemSwitch = 2u,
	kCircuitElemBattery = 3u,
	kCircuitElemFuse = 4u,
	kCircuitElemWetSurfaceBridge = 5u,
	kCircuitElemArcChannel = 6u,
};

enum FuseState : uint32_t {
	kFuseIntact = 0u,
	kFuseTripped = 1u,
	kFuseMelted = 2u,
};

enum SurfaceInsulationKind : uint32_t {
	kSurfaceInsulationDryRubber = 0u,
	kSurfaceInsulationDryWood = 1u,
	kSurfaceInsulationWetStone = 2u,
	kSurfaceInsulationSaltwaterPuddle = 3u,
	kSurfaceInsulationMetal = 4u,
};

enum MagneticBodyKind : uint32_t {
	kMagKindPermanentDipole = 0u,
	kMagKindSolenoid = 1u,
	kMagKindFerromagnetic = 2u,
	kMagKindConductiveEddy = 3u,
};

enum PyrolysisFuelKind : uint32_t {
	kFuelKindNone = 0u,
	kFuelKindWood = 1u,
	kFuelKindCloth = 2u,
	kFuelKindOilSlick = 3u,
	kFuelKindCoal = 4u,
	kFuelKindDryGrass = 5u,
};

enum CombustionPhase : uint32_t {
	kCombustionCold = 0u,
	kCombustionPyrolyzing = 1u,
	kCombustionSmoldering = 2u,
	kCombustionFlaming = 3u,
	kCombustionFlashover = 4u,
	kCombustionExtinguished = 5u,
	kCombustionCharredOut = 6u,
};

// GPU-compatible Cosserat mass node snapshot (48 bytes exact).
struct CosseratNodeGpu {
	float posX ORRA_CREM_INIT( 0.0f );
	float posY ORRA_CREM_INIT( 0.0f );
	float posZ ORRA_CREM_INIT( 0.0f );
	float invMass ORRA_CREM_INIT( 0.0f );
	float velX ORRA_CREM_INIT( 0.0f );
	float velY ORRA_CREM_INIT( 0.0f );
	float velZ ORRA_CREM_INIT( 0.0f );
	float radiusM ORRA_CREM_INIT( 0.01f );
	float tensionN ORRA_CREM_INIT( 0.0f );
	float temperatureK ORRA_CREM_INIT( kAmbientTempKelvin );
	float wetness01 ORRA_CREM_INIT( 0.0f );
	uint32_t flags ORRA_CREM_INIT( kRodFlagNone );
};
static_assert( sizeof( CosseratNodeGpu ) == 48u, "CosseratNodeGpu ABI must be 48 bytes" );

// GPU-compatible Cosserat orientation element snapshot (48 bytes exact).
struct CosseratElementGpu {
	float quatX ORRA_CREM_INIT( 0.0f );
	float quatY ORRA_CREM_INIT( 0.0f );
	float quatZ ORRA_CREM_INIT( 0.0f );
	float quatW ORRA_CREM_INIT( 1.0f );
	float restDarbouxX ORRA_CREM_INIT( 0.0f );
	float restDarbouxY ORRA_CREM_INIT( 0.0f );
	float restDarbouxZ ORRA_CREM_INIT( 0.0f );
	float restLengthM ORRA_CREM_INIT( 0.1f );
	uint32_t nodeA ORRA_CREM_INIT( 0u );
	uint32_t nodeB ORRA_CREM_INIT( 0u );
	uint32_t rodId ORRA_CREM_INIT( 0u );
	uint32_t flags ORRA_CREM_INIT( kRodFlagNone );
};
static_assert( sizeof( CosseratElementGpu ) == 48u, "CosseratElementGpu ABI must be 48 bytes" );

// Stepped-leader dielectric breakdown arc segment for VFX/audio/lighting consumers (32 bytes exact).
struct ElectricalArcSegmentGpu {
	float startX ORRA_CREM_INIT( 0.0f );
	float startY ORRA_CREM_INIT( 0.0f );
	float startZ ORRA_CREM_INIT( 0.0f );
	float currentAmp ORRA_CREM_INIT( 0.0f );
	float endX ORRA_CREM_INIT( 0.0f );
	float endY ORRA_CREM_INIT( 0.0f );
	float endZ ORRA_CREM_INIT( 0.0f );
	float temperatureK ORRA_CREM_INIT( kAmbientTempKelvin );
};
static_assert( sizeof( ElectricalArcSegmentGpu ) == 32u, "ElectricalArcSegmentGpu ABI must be 32 bytes" );

// Magnetostatic dipole / solenoid / ferromagnetic / eddy body snapshot (48 bytes exact).
struct MagneticBodyGpu {
	float posX ORRA_CREM_INIT( 0.0f );
	float posY ORRA_CREM_INIT( 0.0f );
	float posZ ORRA_CREM_INIT( 0.0f );
	float curieTempK ORRA_CREM_INIT( 1043.0f );
	float momentX ORRA_CREM_INIT( 0.0f );
	float momentY ORRA_CREM_INIT( 0.0f );
	float momentZ ORRA_CREM_INIT( 0.0f );
	float susceptibility ORRA_CREM_INIT( 0.0f );
	float velX ORRA_CREM_INIT( 0.0f );
	float velY ORRA_CREM_INIT( 0.0f );
	float velZ ORRA_CREM_INIT( 0.0f );
	float conductivitySm ORRA_CREM_INIT( 0.0f );
};
static_assert( sizeof( MagneticBodyGpu ) == 48u, "MagneticBodyGpu ABI must be 48 bytes" );

// Fuel-bed & volatile-gas pyrolysis / combustion cell snapshot (48 bytes exact).
struct CombustionCellGpu {
	float posX ORRA_CREM_INIT( 0.0f );
	float posY ORRA_CREM_INIT( 0.0f );
	float posZ ORRA_CREM_INIT( 0.0f );
	float temperatureK ORRA_CREM_INIT( kAmbientTempKelvin );
	float fuelMassKg ORRA_CREM_INIT( 0.0f );
	float volatileMassKg ORRA_CREM_INIT( 0.0f );
	float charMassKg ORRA_CREM_INIT( 0.0f );
	float oxygenFrac01 ORRA_CREM_INIT( 0.21f );
	float heatReleaseRateW ORRA_CREM_INIT( 0.0f );
	float wetness01 ORRA_CREM_INIT( 0.0f );
	uint32_t phase ORRA_CREM_INIT( kCombustionCold );
	uint32_t fuelKind ORRA_CREM_INIT( kFuelKindNone );
};
static_assert( sizeof( CombustionCellGpu ) == 48u, "CombustionCellGpu ABI must be 48 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<CosseratNodeGpu> && std::is_standard_layout_v<CosseratNodeGpu> );
static_assert( std::is_trivially_copyable_v<CosseratElementGpu> &&
			   std::is_standard_layout_v<CosseratElementGpu> );
static_assert( std::is_trivially_copyable_v<ElectricalArcSegmentGpu> &&
			   std::is_standard_layout_v<ElectricalArcSegmentGpu> );
static_assert( std::is_trivially_copyable_v<MagneticBodyGpu> && std::is_standard_layout_v<MagneticBodyGpu> );
static_assert( std::is_trivially_copyable_v<CombustionCellGpu> &&
			   std::is_standard_layout_v<CombustionCellGpu> );
#endif

} // namespace fields
} // namespace physics
} // namespace engine

#undef ORRA_CREM_CONST
#undef ORRA_CREM_INIT
#undef ORRA_CREM_INLINE
#undef ORRA_CREM_NOEXCEPT
#undef ORRA_CREM_NODISCARD

#endif // ORRA_ENGINE_PHYSICS_FIELDS_COSSERAT_ROPES_AND_ELECTROMAGNETISM_H_INCLUDED
