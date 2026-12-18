#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_H_INCLUDED

// ============================================================================
// OrraMetal Physics Wave C2 — Thermodynamics & Fire Propagation
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Single-Source-of-Truth
// 3D Voxel Thermal-Combustion Step Kernel.
//
// Physics Foundations:
//  - 3D Fourier solid & fluid thermal conduction: dT/dt = alpha * laplacian(T)
//  - Stefan-Boltzmann radiative heat exchange: q = eps * sigma * (T_env^4 - T^4)
//  - Boussinesq buoyant thermal plume acceleration & upward plume advection
//  - Arrhenius solid-to-gas pyrolysis generating flammable volatile fuel gas
//  - Oxygen-limited combustion (flaming vs smoldering) & explosive premixed
//    backdraft pressure + heat-release spikes upon sudden vent/door O2 influx
//  - Energy-conserving latent-heat phase transitions (ice <-> meltwater <-> steam)
//    with ideal-gas steam expansion pressure
//  - Structural thermal yield-strength softening Y(T)/Y_0 (EN 1993-1-2 steel,
//    aluminum, concrete, timber)
//  - Active suppression via Water (sensible + latent boiling), Foam (O2/pyrolysis
//    vapor barrier), and CO2 (oxygen displacement + Joule-Thomson cooling)
//
// Coordinate & Unit Conventions: Right-handed Z-up, SI units (m, s, K, kg, Pa, W).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_TFP_CONST static constant constexpr
#define ORRA_TFP_INIT( x )
#define ORRA_TFP_THREAD thread
#define ORRA_TFP_CONST_DEVICE const device
#define ORRA_TFP_DEVICE device
#define ORRA_TFP_CONSTANT constant
#define ORRA_TFP_INLINE inline
#define ORRA_TFP_NOEXCEPT
#define ORRA_TFP_NODISCARD
#define ORRA_TFP_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_TFP_CONST inline constexpr
#define ORRA_TFP_INIT( x ) = x
#define ORRA_TFP_THREAD
#define ORRA_TFP_CONST_DEVICE const
#define ORRA_TFP_DEVICE
#define ORRA_TFP_CONSTANT const
#define ORRA_TFP_INLINE inline
#define ORRA_TFP_NOEXCEPT noexcept
#define ORRA_TFP_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_TFP_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_TFP_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

// Immutable SI physical constants (CODATA 2018 / NIST).
ORRA_TFP_CONST float kThermoStdGravityMps2 = 9.80665f;
ORRA_TFP_CONST float kThermoZeroCelsiusK = 273.15f;
ORRA_TFP_CONST float kThermoAmbientTempK = 293.15f;
ORRA_TFP_CONST float kThermoWaterBoilK = 373.15f;
ORRA_TFP_CONST float kThermoStdAtmPa = 101325.0f;
ORRA_TFP_CONST float kThermoStefanBoltzmannWm2K4 = 5.670374419e-8f;
ORRA_TFP_CONST float kThermoUniversalGasConst = 8.314462618f;
ORRA_TFP_CONST float kThermoAirDensityKgM3 = 1.2041f;
ORRA_TFP_CONST float kThermoAirGamma = 1.4f;
ORRA_TFP_CONST float kThermoAirCpJPerKgK = 1005.0f;
ORRA_TFP_CONST float kThermoIceCpJPerKgK = 2108.0f;
ORRA_TFP_CONST float kThermoWaterCpJPerKgK = 4184.0f;
ORRA_TFP_CONST float kThermoSteamCpJPerKgK = 1996.0f;
ORRA_TFP_CONST float kThermoSteamGasConst = 461.5f;
ORRA_TFP_CONST float kThermoWaterLatentFusionJPerKg = 334000.0f;
ORRA_TFP_CONST float kThermoWaterLatentVaporJPerKg = 2260000.0f;
ORRA_TFP_CONST float kThermoFuelCombustionHeatJPerKg = 1.6e7f;
ORRA_TFP_CONST float kThermoPyrolysisEnthalpyJPerKg = 1.8e6f;
ORRA_TFP_CONST float kThermoAmbientOxygenFrac = 0.21f;
// Physical solid volumetric heat capacities rho * c_p [J/(m^3 * K)] (EN 1993-1-2 / NIST).
ORRA_TFP_CONST float kThermoSteelVolHeatCapJM3K = 3.7e6f;
ORRA_TFP_CONST float kThermoConcreteVolHeatCapJM3K = 2.0e6f;
ORRA_TFP_CONST float kThermoAluminumVolHeatCapJM3K = 2.4e6f;
ORRA_TFP_CONST float kThermoSolidFallbackVolHeatCapJM3K = 1.2e6f;

enum ThermoMaterialKind : uint32_t {
	kThermoMatAir = 0u,
	kThermoMatWood = 1u,
	kThermoMatSteel = 2u,
	kThermoMatConcrete = 3u,
	kThermoMatAluminum = 4u,
	kThermoMatIceWater = 5u,
	kThermoMatOilFuel = 6u,
};

enum ThermoCellFlags : uint32_t {
	kThermoFlagNone = 0u,
	kThermoFlagSolidWall = 1u << 0u,
	kThermoFlagVentOpen = 1u << 1u,
	kThermoFlagStructuralSteel = 1u << 2u,
	kThermoFlagCombustibleSolid = 1u << 3u,
	kThermoFlagSealedBoundary = 1u << 4u,
};

enum ThermoSuppressionAgent : uint32_t {
	kThermoSuppressWater = 0u,
	kThermoSuppressFoam = 1u,
	kThermoSuppressCo2 = 2u,
};

enum ThermoCombustionRegime : uint32_t {
	kThermoRegimeCold = 0u,
	kThermoRegimePyrolyzing = 1u,
	kThermoRegimeSmoldering = 2u,
	kThermoRegimeFlaming = 3u,
	kThermoRegimeBackdraft = 4u,
	kThermoRegimeExtinguished = 5u,
};

// Exact 64-byte 3D voxel thermal-combustion state (16-byte aligned, CPU <-> Metal 3.1 ABI).
struct alignas( 16 ) ThermoVoxelCell {
	float temperatureK ORRA_TFP_INIT( kThermoAmbientTempK );
	float solidFuelMassKg ORRA_TFP_INIT( 0.0f );
	float fuelGasKg ORRA_TFP_INIT( 0.0f );
	float oxygenFrac01 ORRA_TFP_INIT( kThermoAmbientOxygenFrac );

	float iceMassKg ORRA_TFP_INIT( 0.0f );
	float waterMassKg ORRA_TFP_INIT( 0.0f );
	float steamMassKg ORRA_TFP_INIT( 0.0f );
	float latentEnthalpyJ ORRA_TFP_INIT( 0.0f );

	float foamBlanket01 ORRA_TFP_INIT( 0.0f );
	float co2Frac01 ORRA_TFP_INIT( 0.0f );
	float pressureOverAmbPa ORRA_TFP_INIT( 0.0f );
	float heatReleaseRateW ORRA_TFP_INIT( 0.0f );

	float buoyancyAccelZ ORRA_TFP_INIT( 0.0f );
	float yieldRetention01 ORRA_TFP_INIT( 1.0f );
	uint32_t materialKind ORRA_TFP_INIT( kThermoMatAir );
	uint32_t flags ORRA_TFP_INIT( kThermoFlagNone );
};
static_assert( sizeof( ThermoVoxelCell ) == 64u, "ThermoVoxelCell ABI must be exactly 64 bytes" );
static_assert( alignof( ThermoVoxelCell ) == 16u, "ThermoVoxelCell ABI must be 16-byte aligned" );

// Exact 128-byte uniform parameter block for 3D thermal/combustion step.
struct alignas( 16 ) ThermoGridParams {
	uint32_t dimX ORRA_TFP_INIT( 16u );
	uint32_t dimY ORRA_TFP_INIT( 16u );
	uint32_t dimZ ORRA_TFP_INIT( 16u );
	uint32_t stepIndex ORRA_TFP_INIT( 0u );

	uint32_t sealedDomainMask ORRA_TFP_INIT( 0u );
	uint32_t enableRadiation ORRA_TFP_INIT( 1u );
	uint32_t enableBackdraft ORRA_TFP_INIT( 1u );
	uint32_t enablePhaseTransitions ORRA_TFP_INIT( 1u );

	float originX ORRA_TFP_INIT( 0.0f );
	float originY ORRA_TFP_INIT( 0.0f );
	float originZ ORRA_TFP_INIT( 0.0f );
	float dxM ORRA_TFP_INIT( 0.5f );

	float invDxM ORRA_TFP_INIT( 2.0f );
	float dtS ORRA_TFP_INIT( 0.02f );
	float ambientTempK ORRA_TFP_INIT( kThermoAmbientTempK );
	float ambientOxygenFrac ORRA_TFP_INIT( kThermoAmbientOxygenFrac );

	float minOxygenFlamingFrac ORRA_TFP_INIT( 0.12f );
	float minOxygenSmolderFrac ORRA_TFP_INIT( 0.025f );
	float ignitionTempK ORRA_TFP_INIT( 550.0f );
	float pyrolysisActivationJPerMol ORRA_TFP_INIT( 52000.0f );

	float pyrolysisPreExpPerS ORRA_TFP_INIT( 180.0f );
	float combustionPreExpPerS ORRA_TFP_INIT( 450.0f );
	float combustionActivationJPerMol ORRA_TFP_INIT( 45000.0f );
	float stoichO2PerFuel ORRA_TFP_INIT( 1.33f );

	float backdraftFuelThresholdKg ORRA_TFP_INIT( 0.015f );
	float backdraftRateMultiplier ORRA_TFP_INIT( 10.0f );
	float gasDiffusivityM2PerS ORRA_TFP_INIT( 0.25f );
	float ventExchangeRatePerS ORRA_TFP_INIT( 14.0f );

	float thermalDiffusivityScale ORRA_TFP_INIT( 1.0f );
	float radiativeExchangeScale ORRA_TFP_INIT( 1.0f );
	float pressureDecayPerS ORRA_TFP_INIT( 2.5f );
	float maxTempK ORRA_TFP_INIT( 2600.0f );
};
static_assert( sizeof( ThermoGridParams ) == 128u, "ThermoGridParams ABI must be exactly 128 bytes" );
static_assert( alignof( ThermoGridParams ) == 16u, "ThermoGridParams ABI must be 16-byte aligned" );

// Exact 32-byte buoyant plume impulse & thermal query sample.
struct alignas( 16 ) ThermoPlumeImpulseSample {
	float impulseX ORRA_TFP_INIT( 0.0f );
	float impulseY ORRA_TFP_INIT( 0.0f );
	float impulseZ ORRA_TFP_INIT( 0.0f );
	float buoyancyAccelZ ORRA_TFP_INIT( 0.0f );

	float temperatureK ORRA_TFP_INIT( kThermoAmbientTempK );
	float overpressurePa ORRA_TFP_INIT( 0.0f );
	float oxygenFrac01 ORRA_TFP_INIT( kThermoAmbientOxygenFrac );
	float yieldRetention01 ORRA_TFP_INIT( 1.0f );
};
static_assert( sizeof( ThermoPlumeImpulseSample ) == 32u,
			   "ThermoPlumeImpulseSample ABI must be exactly 32 bytes" );
static_assert( alignof( ThermoPlumeImpulseSample ) == 16u,
			   "ThermoPlumeImpulseSample ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ThermoVoxelCell> && std::is_standard_layout_v<ThermoVoxelCell> );
static_assert( std::is_trivially_copyable_v<ThermoGridParams> && std::is_standard_layout_v<ThermoGridParams> );
static_assert( std::is_trivially_copyable_v<ThermoPlumeImpulseSample> &&
			   std::is_standard_layout_v<ThermoPlumeImpulseSample> );
#endif

namespace thermo_detail {

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tMin( float a, float b ) ORRA_TFP_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tMax( float a, float b ) ORRA_TFP_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tClamp( float x, float lo, float hi ) ORRA_TFP_NOEXCEPT {
	return tMax( lo, tMin( hi, x ) );
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tDiv( float a, float b ) ORRA_TFP_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tExp( float x ) ORRA_TFP_NOEXCEPT {
	const float cx = tClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE float tSqrt( float x ) ORRA_TFP_NOEXCEPT {
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

ORRA_TFP_NODISCARD ORRA_TFP_INLINE uint32_t thermoCellIndex( uint32_t x, uint32_t y, uint32_t z, uint32_t dimX,
															 uint32_t dimY ) ORRA_TFP_NOEXCEPT {
	return ( z * dimY + y ) * dimX + x;
}

// Material thermal diffusivity alpha [m^2/s] for fluid/gas cells, paired with
// physical SI solid thermal conductivity k [W/(m*K)] for solid walls/structural members.
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoMaterialDiffusivity( uint32_t materialKind,
																	float scale ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	float base = 0.04f; // Turbulent convective-conductive air diffusivity at sub-meter grid scale.
	if ( materialKind == kThermoMatWood ) {
		base = 0.004f;
	} else if ( materialKind == kThermoMatSteel ) {
		base = 0.025f;
	} else if ( materialKind == kThermoMatConcrete ) {
		base = 0.008f;
	} else if ( materialKind == kThermoMatAluminum ) {
		base = 0.065f;
	} else if ( materialKind == kThermoMatIceWater ) {
		base = 0.012f;
	} else if ( materialKind == kThermoMatOilFuel ) {
		base = 0.006f;
	}
	return base * tMax( 0.0f, scale );
}

// Physical SI solid thermal conductivity k [W/(m*K)] (NIST / EN 1993-1-2).
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoSolidThermalConductivityWmK( uint32_t materialKind,
																			float scale ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	float k = 1.4f; // Concrete default [W/(m*K)]
	if ( materialKind == kThermoMatSteel ) {
		k = 45.0f;
	} else if ( materialKind == kThermoMatAluminum ) {
		k = 205.0f;
	} else if ( materialKind == kThermoMatWood ) {
		k = 0.15f;
	} else if ( materialKind == kThermoMatIceWater ) {
		k = 2.2f;
	}
	return k * tMax( 0.0f, scale );
}

// Cell thermal conductance factor k_cell [W*m^2/K] = k_eff * cellVolM3:
// - Gas/fluid cells: k_eff = alpha_turb * (C_cell / V) => k_cell = alpha_turb * C_cell
// - Solid wall/structural cells: physical Fourier k_solid * V (prevents bogus 1000x conductivity).
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoCellConductanceFactor( ThermoVoxelCell c, float cellCap,
																	  float cellVolM3,
																	  float diffScale ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	if ( ( c.flags & kThermoFlagSolidWall ) != 0u || ( c.flags & kThermoFlagStructuralSteel ) != 0u ) {
		return thermoSolidThermalConductivityWmK( c.materialKind, diffScale ) * cellVolM3;
	}
	return thermoMaterialDiffusivity( c.materialKind, diffScale ) * cellCap;
}

// Effective surface/gas emissivity [0..1] for Stefan-Boltzmann radiative transfer.
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoMaterialEmissivity( uint32_t materialKind,
																   float tempK ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	if ( materialKind == kThermoMatSteel ) {
		return 0.78f;
	}
	if ( materialKind == kThermoMatAluminum ) {
		return 0.25f;
	}
	if ( materialKind == kThermoMatConcrete || materialKind == kThermoMatWood ) {
		return 0.90f;
	}
	if ( materialKind == kThermoMatIceWater ) {
		return 0.95f;
	}
	// Luminous sooty flame gas has higher emissivity than cool clear air.
	return ( tempK > 550.0f ) ? 0.82f : 0.28f;
}

// Structural thermal yield-strength retention Y(T)/Y_0 in [0, 1].
// Carbon structural steel follows Eurocode 3 (EN 1993-1-2 Table 3.1) exactly:
//   <= 400 C: 1.00 | 500 C: 0.78 | 600 C: 0.47 | 650 C: 0.35 | 700 C: 0.23 |
//    800 C: 0.11   | 900 C: 0.06 | 1000 C: 0.04 | >= 1200 C: 0.00
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoYieldStrengthRetention( uint32_t materialKind,
																	   float tempK ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	const float tempC = tempK - kThermoZeroCelsiusK;
	if ( materialKind == kThermoMatSteel ) {
		if ( tempC <= 400.0f ) {
			return 1.0f;
		}
		if ( tempC <= 500.0f ) {
			return 1.0f - 0.22f * tDiv( tempC - 400.0f, 100.0f );
		}
		if ( tempC <= 600.0f ) {
			return 0.78f - 0.31f * tDiv( tempC - 500.0f, 100.0f );
		}
		if ( tempC <= 700.0f ) {
			return 0.47f - 0.24f * tDiv( tempC - 600.0f, 100.0f );
		}
		if ( tempC <= 800.0f ) {
			return 0.23f - 0.12f * tDiv( tempC - 700.0f, 100.0f );
		}
		if ( tempC <= 900.0f ) {
			return 0.11f - 0.05f * tDiv( tempC - 800.0f, 100.0f );
		}
		if ( tempC <= 1000.0f ) {
			return 0.06f - 0.02f * tDiv( tempC - 900.0f, 100.0f );
		}
		if ( tempC < 1200.0f ) {
			return 0.04f * tDiv( 1200.0f - tempC, 200.0f );
		}
		return 0.0f;
	}
	if ( materialKind == kThermoMatAluminum ) {
		if ( tempC <= 100.0f ) {
			return 1.0f;
		}
		if ( tempC <= 200.0f ) {
			return 1.0f - 0.20f * tDiv( tempC - 100.0f, 100.0f );
		}
		if ( tempC <= 350.0f ) {
			return 0.80f - 0.65f * tDiv( tempC - 200.0f, 150.0f );
		}
		if ( tempC < 500.0f ) {
			return 0.15f * tDiv( 500.0f - tempC, 150.0f );
		}
		return 0.0f;
	}
	if ( materialKind == kThermoMatConcrete ) {
		if ( tempC <= 200.0f ) {
			return 1.0f;
		}
		if ( tempC <= 400.0f ) {
			return 1.0f - 0.15f * tDiv( tempC - 200.0f, 200.0f );
		}
		if ( tempC <= 600.0f ) {
			return 0.85f - 0.40f * tDiv( tempC - 400.0f, 200.0f );
		}
		if ( tempC <= 800.0f ) {
			return 0.45f - 0.30f * tDiv( tempC - 600.0f, 200.0f );
		}
		if ( tempC < 1100.0f ) {
			return 0.15f * tDiv( 1100.0f - tempC, 300.0f );
		}
		return 0.0f;
	}
	if ( materialKind == kThermoMatWood ) {
		if ( tempC <= 100.0f ) {
			return 1.0f;
		}
		if ( tempC < 350.0f ) {
			return 1.0f - tDiv( tempC - 100.0f, 250.0f );
		}
		return 0.0f;
	}
	return 1.0f;
}

// Computes total voxel thermal capacitance C_cell [J/K].
ORRA_TFP_NODISCARD ORRA_TFP_INLINE float thermoCellHeatCapacityJPerK( ThermoVoxelCell c,
																	  float cellVolM3 ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT
	const float airMass = kThermoAirDensityKgM3 * cellVolM3;
	float cap = airMass * kThermoAirCpJPerKgK;
	cap += tMax( 0.0f, c.solidFuelMassKg ) * 1700.0f;
	cap += tMax( 0.0f, c.fuelGasKg ) * 2000.0f;
	cap += tMax( 0.0f, c.iceMassKg ) * kThermoIceCpJPerKgK;
	cap += tMax( 0.0f, c.waterMassKg ) * kThermoWaterCpJPerKgK;
	cap += tMax( 0.0f, c.steamMassKg ) * kThermoSteamCpJPerKgK;
	if ( ( c.flags & kThermoFlagSolidWall ) != 0u || ( c.flags & kThermoFlagStructuralSteel ) != 0u ) {
		if ( c.materialKind == kThermoMatSteel ) {
			cap += kThermoSteelVolHeatCapJM3K * cellVolM3;
		} else if ( c.materialKind == kThermoMatConcrete ) {
			cap += kThermoConcreteVolHeatCapJM3K * cellVolM3;
		} else if ( c.materialKind == kThermoMatAluminum ) {
			cap += kThermoAluminumVolHeatCapJM3K * cellVolM3;
		} else {
			cap += kThermoSolidFallbackVolHeatCapJM3K * cellVolM3;
		}
	}
	return tMax( 40.0f, cap );
}

// Single-source-of-truth 3D voxel update reading `srcGrid` and returning the next state for `(x, y, z)`.
// Identical floating-point evaluation order on C++20 CPU and Apple Silicon Metal 3.1 GPU.
ORRA_TFP_NODISCARD ORRA_TFP_INLINE ThermoVoxelCell
thermoStepVoxel( ORRA_TFP_CONST_DEVICE ThermoVoxelCell* srcGrid, uint32_t x, uint32_t y, uint32_t z,
				 ORRA_TFP_CONSTANT ThermoGridParams& p ) ORRA_TFP_NOEXCEPT {
	ORRA_TFP_NO_FP_CONTRACT

	const uint32_t idx = thermoCellIndex( x, y, z, p.dimX, p.dimY );
	const ThermoVoxelCell cur = srcGrid[idx];
	ThermoVoxelCell nxt = cur;

	const float dt = tClamp( p.dtS, 1.0e-5f, 0.25f );
	const float dx = tMax( 0.05f, p.dxM );
	const float invDx2 = tDiv( 1.0f, dx * dx );
	const float cellVolM3 = dx * dx * dx;
	const float faceAreaM2 = dx * dx;
	const bool isSolid = ( cur.flags & kThermoFlagSolidWall ) != 0u;
	const bool isVent = ( cur.flags & kThermoFlagVentOpen ) != 0u;
	const bool domainSealed = ( p.sealedDomainMask != 0u ) || ( ( cur.flags & kThermoFlagSealedBoundary ) != 0u );

	const float cellCap = thermoCellHeatCapacityJPerK( cur, cellVolM3 );
	const float kC = thermoCellConductanceFactor( cur, cellCap, cellVolM3, p.thermalDiffusivityScale );
	const float alphaC = tDiv( kC, cellCap );

	// ------------------------------------------------------------------------
	// 1. 3D Fourier Conduction + Fickian Species Diffusion + Pressure Exchange
	// ------------------------------------------------------------------------
	float dT_cond = 0.0f;
	float dO2_diff = 0.0f;
	float dFuel_diff = 0.0f;
	float dCo2_diff = 0.0f;
	float dSteam_diff = 0.0f;
	float dPress_diff = 0.0f;
	float radNetFluxW = 0.0f;
	float ventNbO2Sum = 0.0f;
	float ventNbCo2Sum = 0.0f;
	uint32_t ventNbCount = 0u;
	const float curT2 = cur.temperatureK * cur.temperatureK;
	const float curT4 = curT2 * curT2;
	const float epsC = thermoMaterialEmissivity( cur.materialKind, cur.temperatureK );

	const int32_t ox[6] = { -1, 1, 0, 0, 0, 0 };
	const int32_t oy[6] = { 0, 0, -1, 1, 0, 0 };
	const int32_t oz[6] = { 0, 0, 0, 0, -1, 1 };

	const float gasFoBase = tMin( 0.14f, p.gasDiffusivityM2PerS * dt * invDx2 );
	const float pressFoBase = tMin( 0.14f, 0.9f * dt * invDx2 );

	for ( uint32_t f = 0u; f < 6u; ++f ) {
		const int32_t nx = int32_t( x ) + ox[f];
		const int32_t ny = int32_t( y ) + oy[f];
		const int32_t nz = int32_t( z ) + oz[f];
		const bool inBounds = ( nx >= 0 ) && ( ny >= 0 ) && ( nz >= 0 ) && ( nx < int32_t( p.dimX ) ) &&
							  ( ny < int32_t( p.dimY ) ) && ( nz < int32_t( p.dimZ ) );

		if ( !inBounds ) {
			if ( !domainSealed ) {
				const float foWall = tMin( 0.12f, alphaC * dt * invDx2 );
				dT_cond += foWall * ( p.ambientTempK - cur.temperatureK );
				const float ambT2 = p.ambientTempK * p.ambientTempK;
				radNetFluxW += epsC * kThermoStefanBoltzmannWm2K4 * faceAreaM2 * ( ambT2 * ambT2 - curT4 );
				if ( !isSolid ) {
					dO2_diff += gasFoBase * ( p.ambientOxygenFrac - cur.oxygenFrac01 );
					dFuel_diff += gasFoBase * ( 0.0f - cur.fuelGasKg );
					dCo2_diff += gasFoBase * ( 0.0f - cur.co2Frac01 );
					dSteam_diff += gasFoBase * ( 0.0f - cur.steamMassKg );
					dPress_diff += pressFoBase * ( 0.0f - cur.pressureOverAmbPa );
				}
			} else {
				// Airtight insulated boundary: zero species & radiative flux, mild wall heat loss.
				const float foIns = tMin( 0.008f, 0.08f * alphaC * dt * invDx2 );
				dT_cond += foIns * ( p.ambientTempK - cur.temperatureK );
			}
			continue;
		}

		const ThermoVoxelCell nb = srcGrid[thermoCellIndex( uint32_t( nx ), uint32_t( ny ), uint32_t( nz ),
															p.dimX, p.dimY )];
		const bool nbSolid = ( nb.flags & kThermoFlagSolidWall ) != 0u;
		const float capN = thermoCellHeatCapacityJPerK( nb, cellVolM3 );
		const float kN = thermoCellConductanceFactor( nb, capN, cellVolM3, p.thermalDiffusivityScale );
		const float kSum = kC + kN;
		const float kFace = ( kSum > 1.0e-8f ) ? tDiv( 2.0f * kC * kN, kSum ) : 0.0f;
		// Skew-symmetric face thermal conductance conserves sum_i C_i * T_i across heterogeneous interfaces.
		const float gDt = tMin( 0.12f * tMin( cellCap, capN ), kFace * dt * invDx2 );
		const float foFace = tDiv( gDt, cellCap );
		dT_cond += foFace * ( nb.temperatureK - cur.temperatureK );
		// Exact skew-symmetric face-wise Stefan-Boltzmann exchange (conserves interior radiative energy).
		const float epsN = thermoMaterialEmissivity( nb.materialKind, nb.temperatureK );
		const float epsFace = tMin( epsC, epsN );
		const float nbT2 = nb.temperatureK * nb.temperatureK;
		radNetFluxW += epsFace * kThermoStefanBoltzmannWm2K4 * faceAreaM2 * ( nbT2 * nbT2 - curT4 );

		if ( !isSolid && !nbSolid ) {
			dO2_diff += gasFoBase * ( nb.oxygenFrac01 - cur.oxygenFrac01 );
			dFuel_diff += gasFoBase * ( nb.fuelGasKg - cur.fuelGasKg );
			dCo2_diff += gasFoBase * ( nb.co2Frac01 - cur.co2Frac01 );
			dSteam_diff += gasFoBase * ( nb.steamMassKg - cur.steamMassKg );
			dPress_diff += pressFoBase * ( nb.pressureOverAmbPa - cur.pressureOverAmbPa );
			if ( !isVent && ( nb.flags & kThermoFlagVentOpen ) != 0u ) {
				ventNbO2Sum += nb.oxygenFrac01;
				ventNbCo2Sum += nb.co2Frac01;
				++ventNbCount;
			}
		}
	}

	// Open vent/door coupling directly to external ambient air reservoir.
	float ventO2Influx = 0.0f;
	if ( !isSolid && isVent ) {
		const float ventBlend = 1.0f - tExp( -tMax( 0.0f, p.ventExchangeRatePerS ) * dt );
		const float o2Target = p.ambientOxygenFrac;
		ventO2Influx = ventBlend * ( o2Target - cur.oxygenFrac01 );
		dO2_diff += ventO2Influx;
		dCo2_diff += ventBlend * ( 0.0f - cur.co2Frac01 );
		dT_cond += 0.20f * ventBlend * ( p.ambientTempK - cur.temperatureK );
		dPress_diff += 0.35f * ventBlend * ( 0.0f - cur.pressureOverAmbPa );
	}

	// ------------------------------------------------------------------------
	// 2. Conservative Finite-Volume Buoyant Thermal Plume Flux Balance (+Z)
	//    Every interior gas-gas vertical face (z, z+1) exchanges an identical
	//    skew-symmetric convective overturn flux (rising hot gas paired with
	//    displaced return flow), strictly conserving fuel gas, O2, CO2, steam,
	//    and gas-phase thermal enthalpy across the sealed domain.
	// ------------------------------------------------------------------------
	float dT_plume = 0.0f;
	float dFuel_plume = 0.0f;
	float dO2_plume = 0.0f;
	float dCo2_plume = 0.0f;
	float dSteam_plume = 0.0f;
	if ( !isSolid ) {
		const float gasCap = kThermoAirDensityKgM3 * cellVolM3 * kThermoAirCpJPerKgK;
		const float gasToCellCap = tMin( 1.0f, tDiv( gasCap, cellCap ) );
		// Enforce positivity with 6-neighbor explicit diffusion (6*gasFoBase + 2*cflMax <= 0.96).
		const float cflMax = tMin( 0.13f, 0.5f * tMax( 0.0f, 0.96f - 6.0f * gasFoBase ) );

		// Incoming face flux from cell below (z - 1 -> z).
		if ( z > 0u ) {
			const ThermoVoxelCell below = srcGrid[thermoCellIndex( x, y, z - 1u, p.dimX, p.dimY )];
			if ( ( below.flags & kThermoFlagSolidWall ) == 0u && below.buoyancyAccelZ > 0.05f ) {
				const float plumeVelZ = tSqrt( 2.0f * below.buoyancyAccelZ * dx );
				const float cflDown = tMin( cflMax, tDiv( plumeVelZ * dt, dx ) );
				dT_plume += cflDown * gasToCellCap * ( below.temperatureK - cur.temperatureK );
				dFuel_plume += cflDown * ( below.fuelGasKg - cur.fuelGasKg );
				dO2_plume += cflDown * ( below.oxygenFrac01 - cur.oxygenFrac01 );
				dCo2_plume += cflDown * ( below.co2Frac01 - cur.co2Frac01 );
				dSteam_plume += cflDown * ( below.steamMassKg - cur.steamMassKg );
			}
		}

		// Equal and opposite outgoing face flux to cell above (z -> z + 1), or ambient if unsealed top.
		if ( cur.buoyancyAccelZ > 0.05f ) {
			const float plumeVelZ = tSqrt( 2.0f * cur.buoyancyAccelZ * dx );
			const float cflUp = tMin( cflMax, tDiv( plumeVelZ * dt, dx ) );
			if ( z + 1u < p.dimZ ) {
				const ThermoVoxelCell above = srcGrid[thermoCellIndex( x, y, z + 1u, p.dimX, p.dimY )];
				if ( ( above.flags & kThermoFlagSolidWall ) == 0u ) {
					dT_plume -= cflUp * gasToCellCap * ( cur.temperatureK - above.temperatureK );
					dFuel_plume -= cflUp * ( cur.fuelGasKg - above.fuelGasKg );
					dO2_plume -= cflUp * ( cur.oxygenFrac01 - above.oxygenFrac01 );
					dCo2_plume -= cflUp * ( cur.co2Frac01 - above.co2Frac01 );
					dSteam_plume -= cflUp * ( cur.steamMassKg - above.steamMassKg );
				}
			} else if ( !domainSealed ) {
				dT_plume -= cflUp * gasToCellCap * ( cur.temperatureK - p.ambientTempK );
				dFuel_plume -= cflUp * cur.fuelGasKg;
				dO2_plume -= cflUp * ( cur.oxygenFrac01 - p.ambientOxygenFrac );
				dCo2_plume -= cflUp * cur.co2Frac01;
				dSteam_plume -= cflUp * cur.steamMassKg;
			}
		}
	}

	float T = tClamp( cur.temperatureK + dT_cond + dT_plume, 150.0f, p.maxTempK );
	float solidFuel = tMax( 0.0f, cur.solidFuelMassKg );
	float fuelGas = tMax( 0.0f, cur.fuelGasKg + dFuel_diff + dFuel_plume );
	const float o2Before = cur.oxygenFrac01;
	float o2 = tClamp( cur.oxygenFrac01 + dO2_diff + dO2_plume, 0.0f, 0.30f );
	float co2 = tClamp( cur.co2Frac01 + dCo2_diff + dCo2_plume, 0.0f, 1.0f );
	if ( !isSolid && !isVent && ventNbCount > 0u ) {
		// Buoyancy-driven gravity-current fresh-air inrush from open vent/door into hot interior compartment.
		const float invVentNb = tDiv( 1.0f, static_cast<float>( ventNbCount ) );
		const float ventAvgO2 = ventNbO2Sum * invVentNb;
		const float ventAvgCo2 = ventNbCo2Sum * invVentNb;
		const float thermalDrive = tClamp( tDiv( T - p.ambientTempK, tMax( 150.0f, T ) ), 0.0f, 1.0f );
		const float draftBlend = tMin(
			0.45f, 1.0f - tExp( -tMax( 0.0f, p.ventExchangeRatePerS ) * ( 0.15f + 0.85f * thermalDrive ) * dt ) );
		o2 = tClamp( o2 + draftBlend * ( ventAvgO2 - o2 ), 0.0f, 0.30f );
		co2 = tClamp( co2 + draftBlend * ( ventAvgCo2 - co2 ), 0.0f, 1.0f );
	}
	float foam = tClamp( cur.foamBlanket01 * tExp( -0.02f * dt ), 0.0f, 1.0f );
	float ice = tMax( 0.0f, cur.iceMassKg );
	float water = tMax( 0.0f, cur.waterMassKg );
	float steam = tMax( 0.0f, cur.steamMassKg + dSteam_diff + dSteam_plume );
	float latentJ = cur.latentEnthalpyJ;
	float pressurePa = ( cur.pressureOverAmbPa + dPress_diff ) * tExp( -tMax( 0.0f, p.pressureDecayPerS ) * dt );
	float heatReleaseW = 0.0f;

	// ------------------------------------------------------------------------
	// 3. Stefan-Boltzmann Radiative Heat Exchange: sum_f eps_f * sigma * A_f * (T_nb^4 - T^4)
	// ------------------------------------------------------------------------
	if ( p.enableRadiation != 0u ) {
		const float radScale = tMax( 0.0f, p.radiativeExchangeScale );
		const float netRadW = radNetFluxW * radScale;
		const float radArea = 6.0f * faceAreaM2 * radScale;
		// Semi-implicit Jacobian denominator guarantees unconditional stability at high T.
		const float jacobian =
			1.0f + tDiv( 4.0f * epsC * kThermoStefanBoltzmannWm2K4 * radArea * curT2 * cur.temperatureK * dt,
						 cellCap );
		T = tClamp( T + tDiv( netRadW * dt, cellCap * jacobian ), 150.0f, p.maxTempK );
	}

	// ------------------------------------------------------------------------
	// 4. Arrhenius Pyrolysis (Solid Fuel -> Flammable Fuel Gas, O2-Independent)
	// ------------------------------------------------------------------------
	if ( solidFuel > 1.0e-6f && T > 420.0f ) {
		const float arrExp = tDiv( -p.pyrolysisActivationJPerMol, kThermoUniversalGasConst * T );
		const float wetSuppress = tDiv( 1.0f - 0.85f * foam, 1.0f + 5.0f * water );
		const float kPyro = p.pyrolysisPreExpPerS * tExp( arrExp ) * tMax( 0.0f, wetSuppress );
		const float pyroFrac = 1.0f - tExp( -kPyro * dt );
		const float dPyroKg = tMin( solidFuel, solidFuel * pyroFrac );
		solidFuel -= dPyroKg;
		fuelGas += dPyroKg;
		// Endothermic pyrolysis heat sink (capped so it cannot freeze the cell).
		const float dT_pyro = tMin( tMax( 0.0f, T - 420.0f ) * 0.25f,
									tDiv( dPyroKg * kThermoPyrolysisEnthalpyJPerKg, cellCap ) );
		T -= dT_pyro;
	}

	// ------------------------------------------------------------------------
	// 5. Oxygen-Limited Combustion (Smoldering, Flaming & Explosive Backdraft)
	// ------------------------------------------------------------------------
	if ( !isSolid ) {
		const float o2Eff = tMax( 0.0f, o2 * ( 1.0f - 0.90f * foam ) - 0.25f * co2 );
		const float airMassKg = kThermoAirDensityKgM3 * cellVolM3;
		const float availO2Kg = airMassKg * o2Eff;
		const float stoich = tMax( 0.2f, p.stoichO2PerFuel );
		const float o2Influx = o2 - o2Before;

		if ( o2Eff >= p.minOxygenFlamingFrac && T >= p.ignitionTempK && fuelGas > 1.0e-6f ) {
			const float combExp = tDiv( -p.combustionActivationJPerMol, kThermoUniversalGasConst * T );
			float kComb = p.combustionPreExpPerS * tExp( combExp );

			// Premixed backdraft deflagration: hot fuel-rich compartment receiving fresh O2 surge.
			const bool isBackdraft = ( p.enableBackdraft != 0u ) &&
									 ( fuelGas >= p.backdraftFuelThresholdKg ) &&
									 ( o2Influx > 0.0005f || ( o2Before < p.minOxygenFlamingFrac && o2Eff >= p.minOxygenFlamingFrac ) );
			if ( isBackdraft ) {
				kComb *= tMax( 1.0f, p.backdraftRateMultiplier );
			}

			const float burnRateLimitKg = fuelGas * ( 1.0f - tExp( -kComb * dt ) );
			const float maxFuelByO2Kg = tDiv( availO2Kg, stoich );
			const float dBurnKg = tMin( fuelGas, tMin( burnRateLimitKg, maxFuelByO2Kg ) );

			if ( dBurnKg > 0.0f ) {
				fuelGas -= dBurnKg;
				const float dO2Kg = dBurnKg * stoich;
				const float dO2Frac = tDiv( dO2Kg, tMax( 1.0e-4f, airMassKg ) );
				o2 = tMax( 0.0f, o2 - dO2Frac );
				// Combustion produces CO2 exhaust fraction proportionally.
				co2 = tClamp( co2 + 0.5f * dO2Frac, 0.0f, 0.65f );

				const float dQ_J = dBurnKg * kThermoFuelCombustionHeatJPerKg;
				heatReleaseW = tDiv( dQ_J, dt );
				T = tClamp( T + tDiv( dQ_J, cellCap ), 150.0f, p.maxTempK );

				// Isochoric thermal-expansion gauge overpressure spike (dramatic on premixed backdraft).
				const float confinement = isBackdraft ? 0.35f : 0.015f;
				const float dP_Pa = confinement * ( kThermoAirGamma - 1.0f ) * tDiv( dQ_J, cellVolM3 );
				pressurePa = tClamp( pressurePa + dP_Pa, -50000.0f, 500000.0f );
			}
		} else if ( o2Eff >= p.minOxygenSmolderFrac && T >= 480.0f &&
					( solidFuel > 1.0e-6f || fuelGas > 1.0e-6f ) ) {
			// Oxygen-starved hot smoldering: low heat release, keeps compartment hot while fuel gas builds.
			const float smolderFuelAvail = ( solidFuel > 1.0e-6f ) ? solidFuel : fuelGas;
			const float maxSmolderByO2 = tDiv( availO2Kg * 0.25f, stoich );
			const float dSmolderKg = tMin( smolderFuelAvail, tMin( 0.0008f * dt, maxSmolderByO2 ) );
			if ( dSmolderKg > 0.0f ) {
				if ( solidFuel >= dSmolderKg ) {
					solidFuel -= dSmolderKg;
				} else {
					fuelGas = tMax( 0.0f, fuelGas - dSmolderKg );
				}
				const float dO2Frac = tDiv( dSmolderKg * stoich, tMax( 1.0e-4f, airMassKg ) );
				o2 = tMax( 0.0f, o2 - dO2Frac );
				const float dQ_J = dSmolderKg * ( 0.45f * kThermoFuelCombustionHeatJPerKg );
				heatReleaseW = tDiv( dQ_J, dt );
				T = tClamp( T + tDiv( dQ_J, cellCap ), 150.0f, p.maxTempK );
			}
		}
	}

	// ------------------------------------------------------------------------
	// 6. Energy-Conserving Latent-Heat Phase Transitions (Ice <-> Water <-> Steam)
	// ------------------------------------------------------------------------
	if ( p.enablePhaseTransitions != 0u ) {
		// Refresh capacity after fuel updates.
		nxt.solidFuelMassKg = solidFuel;
		nxt.fuelGasKg = fuelGas;
		nxt.iceMassKg = ice;
		nxt.waterMassKg = water;
		nxt.steamMassKg = steam;
		cellCap = thermoCellHeatCapacityJPerK( nxt, cellVolM3 );

		// Ice -> Meltwater at 273.15 K
		if ( ice > 1.0e-7f && T > kThermoZeroCelsiusK ) {
			const float availHeatJ = cellCap * ( T - kThermoZeroCelsiusK );
			const float dMeltKg = tMin( ice, tDiv( availHeatJ, kThermoWaterLatentFusionJPerKg ) );
			ice -= dMeltKg;
			water += dMeltKg;
			const float usedHeatJ = dMeltKg * kThermoWaterLatentFusionJPerKg;
			latentJ += usedHeatJ;
			T -= tDiv( usedHeatJ, cellCap );
		}
		// Meltwater -> Ice below 273.15 K
		if ( water > 1.0e-7f && T < kThermoZeroCelsiusK ) {
			const float deficitHeatJ = cellCap * ( kThermoZeroCelsiusK - T );
			const float dFreezeKg = tMin( water, tDiv( deficitHeatJ, kThermoWaterLatentFusionJPerKg ) );
			water -= dFreezeKg;
			ice += dFreezeKg;
			const float relHeatJ = dFreezeKg * kThermoWaterLatentFusionJPerKg;
			latentJ = tMax( 0.0f, latentJ - relHeatJ );
			T += tDiv( relHeatJ, cellCap );
		}
		// Liquid Water -> Steam at 373.15 K (absorbs massive Lv = 2.26 MJ/kg + builds steam pressure!)
		if ( water > 1.0e-7f && T > kThermoWaterBoilK ) {
			const float availHeatJ = cellCap * ( T - kThermoWaterBoilK );
			const float dBoilKg = tMin( water, tDiv( availHeatJ, kThermoWaterLatentVaporJPerKg ) );
			water -= dBoilKg;
			steam += dBoilKg;
			const float usedHeatJ = dBoilKg * kThermoWaterLatentVaporJPerKg;
			latentJ += usedHeatJ;
			T -= tDiv( usedHeatJ, cellCap );
			// Steam expansion pressure & oxygen displacement.
			const float dP_steam = tDiv( dBoilKg * kThermoSteamGasConst * T, cellVolM3 );
			pressurePa = tClamp( pressurePa + dP_steam, -50000.0f, 500000.0f );
			const float steamO2Displace = tClamp( tDiv( dBoilKg, kThermoAirDensityKgM3 * cellVolM3 ), 0.0f, 0.5f );
			o2 = tMax( 0.0f, o2 * ( 1.0f - steamO2Displace ) );
		}
		// Steam -> Condensation below 373.15 K
		if ( steam > 1.0e-7f && T < kThermoWaterBoilK ) {
			const float deficitHeatJ = cellCap * ( kThermoWaterBoilK - T );
			const float dCondKg = tMin( steam, tDiv( deficitHeatJ, kThermoWaterLatentVaporJPerKg ) ) * 0.25f;
			steam -= dCondKg;
			water += dCondKg;
			const float relHeatJ = dCondKg * kThermoWaterLatentVaporJPerKg;
			latentJ = tMax( 0.0f, latentJ - relHeatJ );
			T += tDiv( relHeatJ, cellCap );
		}
	}

	// ------------------------------------------------------------------------
	// 7. Buoyancy Plume Acceleration & Structural Yield-Strength Softening
	// ------------------------------------------------------------------------
	const float tempRatio = tClamp( tDiv( T - p.ambientTempK, tMax( 100.0f, p.ambientTempK ) ), -1.0f, 8.0f );
	const float buoyZ = isSolid ? 0.0f : ( kThermoStdGravityMps2 * tempRatio );
	const uint32_t yieldMat =
		( ( cur.flags & kThermoFlagStructuralSteel ) != 0u ) ? uint32_t( kThermoMatSteel ) : cur.materialKind;
	const float yieldRet = thermoYieldStrengthRetention( yieldMat, T );

	nxt.temperatureK = tClamp( T, 150.0f, p.maxTempK );
	nxt.solidFuelMassKg = solidFuel;
	nxt.fuelGasKg = fuelGas;
	nxt.oxygenFrac01 = tClamp( o2, 0.0f, 0.30f );
	nxt.iceMassKg = ice;
	nxt.waterMassKg = water;
	nxt.steamMassKg = steam;
	nxt.latentEnthalpyJ = latentJ;
	nxt.foamBlanket01 = foam;
	nxt.co2Frac01 = co2;
	nxt.pressureOverAmbPa = pressurePa;
	nxt.heatReleaseRateW = heatReleaseW;
	nxt.buoyancyAccelZ = buoyZ;
	nxt.yieldRetention01 = yieldRet;
	nxt.materialKind = cur.materialKind;
	nxt.flags = cur.flags;
	return nxt;
}

} // namespace thermo_detail

} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_TFP_CONST
#undef ORRA_TFP_INIT
#undef ORRA_TFP_THREAD
#undef ORRA_TFP_CONST_DEVICE
#undef ORRA_TFP_DEVICE
#undef ORRA_TFP_CONSTANT
#undef ORRA_TFP_INLINE
#undef ORRA_TFP_NOEXCEPT
#undef ORRA_TFP_NODISCARD
#undef ORRA_TFP_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_H_INCLUDED
