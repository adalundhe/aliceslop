#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fields/CosseratRopesAndElectromagnetism.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::fields {

// Strict mirrored schema for Engine/Config/Physics/Fields/cosserat_ropes_and_electromagnetism_config.json.
struct CosseratRopesAndElectromagnetismConfig {
	bool enabled = true;
	bool enableCosseratRopes = true;
	bool enableElectromagnetism = true;
	bool enablePyrolysisFire = true;

	uint32_t fixedSubstepsPerStep = 8u;
	uint32_t cosseratSolverIterations = 4u;
	float gravityMps2 = -kStdGravityMps2;
	float rodLinearDampingPerS = 0.35f;
	float rodAngularDampingPerS = 0.55f;
	float cableRecoilEnergyFraction = 0.75f;
	float pulleyFrictionCoeff = 0.25f;
	float fireHosePressureStiffGain = 12.0f;

	uint32_t maxRods = 64u;
	uint32_t maxRodNodes = 2048u;
	uint32_t maxRodElements = 2048u;
	uint32_t maxPulleyObstacles = 64u;

	uint32_t maxCircuitNodes = 256u;
	uint32_t maxCircuitBranches = 512u;
	uint32_t maxArcSegments = 256u;
	uint32_t kirchhoffMaxIterations = 128u;
	float kirchhoffResidualToleranceV = 1.0e-5f;
	float airBreakdownDryVPerM = 3.0e6f;
	float airBreakdownHumiditySlope = 0.45f;
	float wetSaltwaterConductivitySm = 5.0f;
	float wetStoneConductivitySm = 0.08f;
	float dryInsulatorConductivitySm = 1.0e-12f;
	uint32_t arcSteppedLeaderSegments = 8u;
	float arcChannelResistanceOhm = 12.0f;
	float arcThermalIgnitionGain = 1.0f;

	uint32_t maxMagneticBodies = 128u;
	float magneticMinSeparationM = 0.02f;
	float eddyCurrentDragGain = 1.0f;

	uint32_t maxCombustionCells = 256u;
	float combustionCellSizeM = 0.5f;
	float ambientOxygenFrac = 0.21f;
	float minOxygenFlamingFrac = 0.12f;
	float convectiveHeatTransferWm2K = 18.0f;
	float radiativeSpreadFactor = 0.85f;
	float windSpreadGain = 1.6f;
	float waterSuppressionCoolingWPerMm = 3500.0f;
	float flashoverTempK = 873.15f;
	float flashoverHeatFluxWm2 = 20000.0f;

	[[nodiscard]] bool operator==( const CosseratRopesAndElectromagnetismConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return fixedSubstepsPerStep >= 1u && fixedSubstepsPerStep <= 64u && cosseratSolverIterations >= 1u &&
			   cosseratSolverIterations <= 32u && kirchhoffMaxIterations >= 4u &&
			   kirchhoffMaxIterations <= 1024u && kirchhoffResidualToleranceV > 0.0f &&
			   airBreakdownDryVPerM > 0.0f && airBreakdownHumiditySlope >= 0.0f &&
			   airBreakdownHumiditySlope <= 0.9f && arcSteppedLeaderSegments >= 2u &&
			   arcSteppedLeaderSegments <= 32u && arcChannelResistanceOhm > 0.0f &&
			   magneticMinSeparationM >= 1.0e-4f && combustionCellSizeM >= 0.05f && ambientOxygenFrac >= 0.0f &&
			   ambientOxygenFrac <= 0.5f && minOxygenFlamingFrac > 0.0f &&
			   minOxygenFlamingFrac <= ambientOxygenFrac && flashoverTempK > kAmbientTempKelvin;
	}

	[[nodiscard]] static engine::core::ConfigResult<CosseratRopesAndElectromagnetismConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CosseratRopesAndElectromagnetismConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.enableCosseratRopes = r.requireBool( "enable_cosserat_ropes" );
		c.enableElectromagnetism = r.requireBool( "enable_electromagnetism" );
		c.enablePyrolysisFire = r.requireBool( "enable_pyrolysis_fire" );

		c.fixedSubstepsPerStep = r.requireUint( "fixed_substeps_per_step", 1u, 64u );
		c.cosseratSolverIterations = r.requireUint( "cosserat_solver_iterations", 1u, 32u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -50.0f, 50.0f );
		c.rodLinearDampingPerS = r.requireFloat( "rod_linear_damping_per_s", 0.0f, 30.0f );
		c.rodAngularDampingPerS = r.requireFloat( "rod_angular_damping_per_s", 0.0f, 30.0f );
		c.cableRecoilEnergyFraction = r.requireFloat( "cable_recoil_energy_fraction", 0.0f, 1.0f );
		c.pulleyFrictionCoeff = r.requireFloat( "pulley_friction_coeff", 0.0f, 2.0f );
		c.fireHosePressureStiffGain = r.requireFloat( "fire_hose_pressure_stiff_gain", 0.0f, 100.0f );

		c.maxRods = r.requireUint( "max_rods", 0u, 4096u );
		c.maxRodNodes = r.requireUint( "max_rod_nodes", 0u, 65536u );
		c.maxRodElements = r.requireUint( "max_rod_elements", 0u, 65536u );
		c.maxPulleyObstacles = r.requireUint( "max_pulley_obstacles", 0u, 2048u );

		c.maxCircuitNodes = r.requireUint( "max_circuit_nodes", 0u, 8192u );
		c.maxCircuitBranches = r.requireUint( "max_circuit_branches", 0u, 16384u );
		c.maxArcSegments = r.requireUint( "max_arc_segments", 0u, 4096u );
		c.kirchhoffMaxIterations = r.requireUint( "kirchhoff_max_iterations", 4u, 1024u );
		c.kirchhoffResidualToleranceV = r.requireFloat( "kirchhoff_residual_tolerance_v", 1.0e-8f, 0.1f );
		c.airBreakdownDryVPerM = r.requireFloat( "air_breakdown_dry_v_per_m", 1.0e5f, 1.0e7f );
		c.airBreakdownHumiditySlope = r.requireFloat( "air_breakdown_humidity_slope", 0.0f, 0.9f );
		c.wetSaltwaterConductivitySm = r.requireFloat( "wet_saltwater_conductivity_sm", 0.1f, 100.0f );
		c.wetStoneConductivitySm = r.requireFloat( "wet_stone_conductivity_sm", 1.0e-4f, 10.0f );
		c.dryInsulatorConductivitySm = r.requireFloat( "dry_insulator_conductivity_sm", 1.0e-15f, 1.0e-6f );
		c.arcSteppedLeaderSegments = r.requireUint( "arc_stepped_leader_segments", 2u, 32u );
		c.arcChannelResistanceOhm = r.requireFloat( "arc_channel_resistance_ohm", 0.01f, 1.0e4f );
		c.arcThermalIgnitionGain = r.requireFloat( "arc_thermal_ignition_gain", 0.0f, 10.0f );

		c.maxMagneticBodies = r.requireUint( "max_magnetic_bodies", 0u, 4096u );
		c.magneticMinSeparationM = r.requireFloat( "magnetic_min_separation_m", 1.0e-4f, 1.0f );
		c.eddyCurrentDragGain = r.requireFloat( "eddy_current_drag_gain", 0.0f, 100.0f );

		c.maxCombustionCells = r.requireUint( "max_combustion_cells", 0u, 16384u );
		c.combustionCellSizeM = r.requireFloat( "combustion_cell_size_m", 0.05f, 10.0f );
		c.ambientOxygenFrac = r.requireFloat( "ambient_oxygen_frac", 0.05f, 0.5f );
		c.minOxygenFlamingFrac = r.requireFloat( "min_oxygen_flaming_frac", 0.01f, 0.25f );
		c.convectiveHeatTransferWm2K = r.requireFloat( "convective_heat_transfer_wm2k", 0.5f, 200.0f );
		c.radiativeSpreadFactor = r.requireFloat( "radiative_spread_factor", 0.0f, 5.0f );
		c.windSpreadGain = r.requireFloat( "wind_spread_gain", 0.0f, 10.0f );
		c.waterSuppressionCoolingWPerMm =
			r.requireFloat( "water_suppression_cooling_w_per_mm", 10.0f, 50000.0f );
		c.flashoverTempK = r.requireFloat( "flashover_temp_k", 650.0f, 1400.0f );
		c.flashoverHeatFluxWm2 = r.requireFloat( "flashover_heat_flux_wm2", 5000.0f, 100000.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CosseratRopesAndElectromagnetismConfig>( std::move( st ).error() );
		}
		if ( c.minOxygenFlamingFrac > c.ambientOxygenFrac ) {
			return engine::core::configErr<CosseratRopesAndElectromagnetismConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				"min_oxygen_flaming_frac",
				0u,
				0u,
				"min_oxygen_flaming_frac must not exceed ambient_oxygen_frac",
			} );
		}
		return engine::core::configOk<CosseratRopesAndElectromagnetismConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CosseratRopesAndElectromagnetismConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CosseratRopesAndElectromagnetismConfig>(
			"Physics/Fields/CosseratRopesAndElectromagnetism" );
	}
};

struct CosseratRodDesc {
	CosseratRodKind kind = kRodKindRope;
	simd_float3 startM{ 0.0f, 0.0f, 0.0f };
	simd_float3 endM{ 1.0f, 0.0f, 0.0f };
	uint32_t segmentCount = 10u;
	float radiusM = 0.01f;
	float totalMassKg = 1.0f;
	float stretchStiffnessN = 20000.0f; // E * A [N]
	float shearStiffnessN = 8000.0f;	// G * A [N]
	float bendStiffnessNm2 = 0.05f;		// E * I [N*m^2]
	float twistStiffnessNm2 = 0.04f;	// G * J [N*m^2]
	float ultimateTensileForceN = 0.0f; // 0 = unbreakable; >0 triggers snap recoil
	float dampingScale = 1.0f;			// multiplier on config damping
	float gravityScale = 1.0f;			// 0 for zero-G elastic experiments
	float minSegmentLengthM = 0.02f;	// grapple reel-in floor
	float maxSegmentLengthM = 2.0f;		// grapple reel-out ceiling
	simd_float3 restDarbouxRadPerM{ 0.0f, 0.0f, 0.0f };
	bool pinStart = true;
	bool pinEnd = false;
	bool clampStartOrientation = false;
	bool clampEndOrientation = false;
	bool tensionOnly = false;
};

struct PulleyObstacle {
	simd_float3 centerM{ 0.0f, 0.0f, 0.0f };
	float radiusM = 0.25f;
	float frictionCoeff = 0.25f;
	bool active = true;
};

struct CircuitNodeDesc {
	simd_float3 worldPosM{ 0.0f, 0.0f, 0.0f };
	float initialVoltageV = 0.0f;
	float fixedVoltageV = 0.0f;
	float injectedCurrentA = 0.0f;
	bool isFixedVoltage = false;
	bool canArc = false;
	SurfaceInsulationKind insulationKind = kSurfaceInsulationMetal;
};

struct CircuitBranchDesc {
	uint32_t nodeA = 0u;
	uint32_t nodeB = 0u;
	CircuitElementKind kind = kCircuitElemResistor;
	float resistanceOhm = 10.0f;
	float voltageSourceV = 0.0f; // Thevenin EMF (+ toward nodeB)
	bool switchClosed = true;
	float fuseCurrentRatingA = 10.0f;
	float fuseTripTempK = 450.0f;
	float heatCapacityJK = 2.0f;
	float coolingWPerK = 0.15f;
	float surfaceLengthM = 1.0f;
	float surfaceWidthM = 0.5f;
	SurfaceInsulationKind surfaceInsulation = kSurfaceInsulationDryRubber;
	uint32_t linkedRodId = kInvalidFieldEntityId;
};

struct MagneticBodyDesc {
	MagneticBodyKind kind = kMagKindPermanentDipole;
	simd_float3 posM{ 0.0f, 0.0f, 0.0f };
	simd_float3 velMps{ 0.0f, 0.0f, 0.0f };
	simd_float3 dipoleMomentAm2{ 0.0f, 0.0f, 0.0f };
	simd_float3 solenoidAxisUnit{ 0.0f, 0.0f, 1.0f };
	float solenoidTurns = 0.0f;
	float solenoidCurrentA = 0.0f;
	float solenoidRadiusM = 0.05f;
	float solenoidLengthM = 0.2f;
	float massKg = 1.0f;
	float volumeM3 = 1.0e-4f;
	float susceptibility = 0.0f;
	float saturationMagAm = 1.7e6f;
	float curieTempK = 1043.0f;
	float temperatureK = kAmbientTempKelvin;
	float conductivitySm = 0.0f;
	float heatCapacityJK = 450.0f;
	uint32_t linkedCircuitBranchId = kInvalidFieldEntityId;
	bool isDynamic = false;
};

struct CombustionCellDesc {
	simd_float3 worldPosM{ 0.0f, 0.0f, 0.0f };
	PyrolysisFuelKind fuelKind = kFuelKindWood;
	float fuelMassKg = 2.0f;
	float initialTempK = kAmbientTempKelvin;
	float initialWetness01 = 0.0f;
	float oxygenFrac01 = 0.21f;
	float ventilationRatePerS = 0.6f;
	uint32_t roomId = 0u; // 0 = outdoors; >0 = enclosed compartment id for flashover
};

struct StepTelemetry {
	uint32_t activeRods = 0u;
	uint32_t snappedElements = 0u;
	float maxRodTensionN = 0.0f;
	float maxCableRecoilSpeedMps = 0.0f;
	uint32_t kirchhoffIterations = 0u;
	float kirchhoffMaxResidualV = 0.0f;
	uint32_t blownFuses = 0u;
	uint32_t activeArcCount = 0u;
	float maxArcCurrentA = 0.0f;
	uint32_t activeFlamingCells = 0u;
	uint32_t activeFlashoverCells = 0u;
	float peakCombustionTempK = kAmbientTempKelvin;
	float totalHeatReleaseW = 0.0f;
};

namespace crem_detail {

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline simd_float3 v3( float x, float y, float z ) noexcept {
	return simd_float3{ x, y, z };
}

[[nodiscard]] inline float v3Dot( simd_float3 a, simd_float3 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline simd_float3 v3Cross( simd_float3 a, simd_float3 b ) noexcept {
	return simd_float3{
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x,
	};
}

[[nodiscard]] inline float v3LenSq( simd_float3 a ) noexcept {
	return v3Dot( a, a );
}

[[nodiscard]] inline float v3Len( simd_float3 a ) noexcept {
	return std::sqrt( std::max( 0.0f, v3LenSq( a ) ) );
}

[[nodiscard]] inline simd_float3 v3NormOr( simd_float3 a, simd_float3 fallback ) noexcept {
	const float l2 = v3LenSq( a );
	if ( !std::isfinite( l2 ) || l2 <= 1.0e-18f ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( l2 );
	return simd_float3{ a.x * inv, a.y * inv, a.z * inv };
}

[[nodiscard]] inline simd_float4 qIdentity() noexcept {
	return simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f };
}

[[nodiscard]] inline simd_float4 qConj( simd_float4 q ) noexcept {
	return simd_float4{ -q.x, -q.y, -q.z, q.w };
}

[[nodiscard]] inline simd_float4 qMul( simd_float4 a, simd_float4 b ) noexcept {
	return simd_float4{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

[[nodiscard]] inline simd_float4 qNorm( simd_float4 q ) noexcept {
	const float l2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !std::isfinite( l2 ) || l2 <= 1.0e-20f ) {
		return qIdentity();
	}
	const float inv = 1.0f / std::sqrt( l2 );
	return simd_float4{ q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

[[nodiscard]] inline simd_float4 qFromAxisAngle( simd_float3 axisUnit, float angleRad ) noexcept {
	const float half = 0.5f * angleRad;
	const float s = std::sin( half );
	const float c = std::cos( half );
	return qNorm( simd_float4{ axisUnit.x * s, axisUnit.y * s, axisUnit.z * s, c } );
}

[[nodiscard]] inline simd_float4 qFromTwoUnitDirs( simd_float3 fromUnit, simd_float3 toUnit ) noexcept {
	const float d = std::clamp( v3Dot( fromUnit, toUnit ), -1.0f, 1.0f );
	if ( d > 0.999999f ) {
		return qIdentity();
	}
	if ( d < -0.999999f ) {
		simd_float3 ortho =
			( std::fabs( fromUnit.x ) < 0.9f ) ? v3( 1.0f, 0.0f, 0.0f ) : v3( 0.0f, 1.0f, 0.0f );
		const simd_float3 axis = v3NormOr( v3Cross( fromUnit, ortho ), v3( 1.0f, 0.0f, 0.0f ) );
		return simd_float4{ axis.x, axis.y, axis.z, 0.0f };
	}
	const simd_float3 axis = v3Cross( fromUnit, toUnit );
	return qNorm( simd_float4{ axis.x, axis.y, axis.z, 1.0f + d } );
}

[[nodiscard]] inline simd_float3 qRotate( simd_float4 q, simd_float3 v ) noexcept {
	const simd_float3 qv{ q.x, q.y, q.z };
	const simd_float3 t = v3Cross( qv, v ) * 2.0f;
	return v + t * q.w + v3Cross( qv, t );
}

[[nodiscard]] inline simd_float3 qDirector1( simd_float4 q ) noexcept {
	return simd_float3{
		1.0f - 2.0f * ( q.y * q.y + q.z * q.z ),
		2.0f * ( q.x * q.y + q.w * q.z ),
		2.0f * ( q.x * q.z - q.w * q.y ),
	};
}

[[nodiscard]] inline simd_float3 qDirector2( simd_float4 q ) noexcept {
	return simd_float3{
		2.0f * ( q.x * q.y - q.w * q.z ),
		1.0f - 2.0f * ( q.x * q.x + q.z * q.z ),
		2.0f * ( q.y * q.z + q.w * q.x ),
	};
}

[[nodiscard]] inline simd_float3 qDirector3( simd_float4 q ) noexcept {
	return simd_float3{
		2.0f * ( q.x * q.z + q.w * q.y ),
		2.0f * ( q.y * q.z - q.w * q.x ),
		1.0f - 2.0f * ( q.x * q.x + q.y * q.y ),
	};
}

[[nodiscard]] inline simd_float4 qExpDarboux( simd_float3 darbouxRadPerM, float avgLenM ) noexcept {
	const simd_float3 theta = darbouxRadPerM * avgLenM;
	const float mag = v3Len( theta );
	if ( mag <= 1.0e-8f ) {
		return qIdentity();
	}
	return qFromAxisAngle( theta * ( 1.0f / mag ), mag );
}

[[nodiscard]] inline float hashUnitSigned( uint32_t seed ) noexcept {
	uint32_t x = seed ^ 0x9E3779B9u;
	x ^= x >> 16u;
	x *= 0x7FEB352Du;
	x ^= x >> 15u;
	x *= 0x846CA68Bu;
	x ^= x >> 16u;
	const float u = static_cast<float>( x & 0x00FFFFFFu ) * ( 1.0f / 16777215.0f );
	return 2.0f * u - 1.0f;
}

// Published SFPE/NIST combustion kinetics for built-in fuel classes.
struct FuelKinetics {
	float pyrolysisTempK = 553.15f;
	float ignitionTempK = 623.15f;
	float heatOfCombustionJPerKg = 17.0e6f;
	float charYieldFrac = 0.22f;
	float specificHeatJPerKgK = 1700.0f;
	float pyrolysisRatePerS = 0.045f;
	float flameBurnRatePerS = 0.65f;
	float smolderRatePerS = 0.012f;
	float emissivity = 0.85f;
};

[[nodiscard]] inline FuelKinetics fuelKineticsFor( PyrolysisFuelKind kind ) noexcept {
	switch ( kind ) {
		case kFuelKindWood:
			return FuelKinetics{ 553.15f, 623.15f, 17.0e6f, 0.22f, 1700.0f, 0.045f, 0.65f, 0.012f, 0.85f };
		case kFuelKindCloth:
			return FuelKinetics{ 503.15f, 563.15f, 16.5e6f, 0.12f, 1400.0f, 0.085f, 0.85f, 0.010f, 0.85f };
		case kFuelKindOilSlick:
			return FuelKinetics{ 353.15f, 483.15f, 42.0e6f, 0.02f, 2000.0f, 0.140f, 1.10f, 0.002f, 0.92f };
		case kFuelKindCoal:
			return FuelKinetics{ 653.15f, 723.15f, 29.0e6f, 0.60f, 1300.0f, 0.020f, 0.35f, 0.025f, 0.90f };
		case kFuelKindDryGrass:
			return FuelKinetics{ 493.15f, 543.15f, 15.5e6f, 0.08f, 1500.0f, 0.120f, 1.05f, 0.008f, 0.82f };
		case kFuelKindNone:
			return FuelKinetics{ 1.0e9f, 1.0e9f, 0.0f, 0.0f, 1000.0f, 0.0f, 0.0f, 0.0f, 0.80f };
	}
	return FuelKinetics{ 1.0e9f, 1.0e9f, 0.0f, 0.0f, 1000.0f, 0.0f, 0.0f, 0.0f, 0.80f };
}

[[nodiscard]] inline CombustionPhase
classifyCombustionPhase( float tempK, float fuelMassKg, float volatileMassKg, float charMassKg,
						 float oxygenFrac01, float wetness01, float heatReleaseW, bool roomFlashover,
						 const FuelKinetics& kin, float minOxygenFlamingFrac ) noexcept {
	if ( fuelMassKg <= 1.0e-5f && volatileMassKg <= 1.0e-5f && charMassKg <= 1.0e-5f ) {
		return kCombustionCharredOut;
	}
	if ( wetness01 >= 0.70f && heatReleaseW < 5.0f && tempK < kin.pyrolysisTempK ) {
		return kCombustionExtinguished;
	}
	if ( roomFlashover && ( heatReleaseW > 50.0f || tempK >= kin.ignitionTempK ) &&
		 oxygenFrac01 >= minOxygenFlamingFrac ) {
		return kCombustionFlashover;
	}
	if ( heatReleaseW > 25.0f && tempK >= kin.ignitionTempK && oxygenFrac01 >= minOxygenFlamingFrac &&
		 volatileMassKg > 1.0e-6f ) {
		return kCombustionFlaming;
	}
	if ( charMassKg > 1.0e-4f && tempK >= 520.0f && oxygenFrac01 >= 0.04f && heatReleaseW > 2.0f ) {
		return kCombustionSmoldering;
	}
	if ( fuelMassKg > 1.0e-5f && tempK >= kin.pyrolysisTempK ) {
		return kCombustionPyrolyzing;
	}
	return kCombustionCold;
}

} // namespace crem_detail

// Unified deterministic, zero-steady-state-allocation Cosserat Rod, Electromagnetism & Pyrolysis engine.
class CosseratAndElectromagnetismWorld {
public:
	static constexpr uint32_t kMaxRooms = 64u;

	CosseratAndElectromagnetismWorld() noexcept = default;
	explicit CosseratAndElectromagnetismWorld( const CosseratRopesAndElectromagnetismConfig& cfg ) {
		initialize( cfg );
	}
	~CosseratAndElectromagnetismWorld() noexcept { detachThermalProducer(); }
	CosseratAndElectromagnetismWorld( const CosseratAndElectromagnetismWorld& ) = delete;
	CosseratAndElectromagnetismWorld& operator=( const CosseratAndElectromagnetismWorld& ) = delete;
	CosseratAndElectromagnetismWorld( CosseratAndElectromagnetismWorld&& ) = delete;
	CosseratAndElectromagnetismWorld& operator=( CosseratAndElectromagnetismWorld&& ) = delete;

	void initialize( const CosseratRopesAndElectromagnetismConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		initialized_ = true;
		if ( !cfg_.enabled ) {
			return;
		}
		if ( cfg_.enableCosseratRopes ) {
			rods_.reserve( cfg_.maxRods );
			rodNodes_.reserve( cfg_.maxRodNodes );
			rodElements_.reserve( cfg_.maxRodElements );
			rodBendTwists_.reserve( cfg_.maxRodElements );
			pulleys_.reserve( cfg_.maxPulleyObstacles );
		}
		if ( cfg_.enableElectromagnetism ) {
			circuitNodes_.reserve( cfg_.maxCircuitNodes );
			circuitBranches_.reserve( cfg_.maxCircuitBranches );
			arcSegments_.reserve( cfg_.maxArcSegments );
			kirchhoffDiagG_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffRhs_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffSol_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffR_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffZ_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffP_.resize( cfg_.maxCircuitNodes, 0.0 );
			kirchhoffAp_.resize( cfg_.maxCircuitNodes, 0.0 );
			magneticBodies_.reserve( cfg_.maxMagneticBodies );
		}
		if ( cfg_.enablePyrolysisFire ) {
			combustionCells_.reserve( cfg_.maxCombustionCells );
			combustionTransferHeatW_.resize( cfg_.maxCombustionCells, 0.0f );
		}
		roomState_.fill( RoomThermalState{} );
	}

	void shutdown() noexcept {
		detachThermalProducer();
		std::vector<RodRecord>().swap( rods_ );
		std::vector<RodNode>().swap( rodNodes_ );
		std::vector<RodElement>().swap( rodElements_ );
		std::vector<RodBendTwist>().swap( rodBendTwists_ );
		std::vector<PulleyObstacle>().swap( pulleys_ );
		std::vector<CircuitNode>().swap( circuitNodes_ );
		std::vector<CircuitBranch>().swap( circuitBranches_ );
		std::vector<ElectricalArcSegmentGpu>().swap( arcSegments_ );
		std::vector<double>().swap( kirchhoffDiagG_ );
		std::vector<double>().swap( kirchhoffRhs_ );
		std::vector<double>().swap( kirchhoffSol_ );
		std::vector<double>().swap( kirchhoffR_ );
		std::vector<double>().swap( kirchhoffZ_ );
		std::vector<double>().swap( kirchhoffP_ );
		std::vector<double>().swap( kirchhoffAp_ );
		std::vector<MagneticBody>().swap( magneticBodies_ );
		std::vector<CombustionCell>().swap( combustionCells_ );
		std::vector<float>().swap( combustionTransferHeatW_ );
		roomState_.fill( RoomThermalState{} );
		telemetry_ = StepTelemetry{};
		stepCounter_ = 0ull;
		initialized_ = false;
	}

	void clearDynamicEntities() noexcept {
		rods_.clear();
		rodNodes_.clear();
		rodElements_.clear();
		rodBendTwists_.clear();
		pulleys_.clear();
		circuitNodes_.clear();
		circuitBranches_.clear();
		arcSegments_.clear();
		magneticBodies_.clear();
		combustionCells_.clear();
		roomState_.fill( RoomThermalState{} );
		telemetry_ = StepTelemetry{};
		stepCounter_ = 0ull;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const CosseratRopesAndElectromagnetismConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const StepTelemetry& telemetry() const noexcept { return telemetry_; }
	[[nodiscard]] uint64_t stepCount() const noexcept { return stepCounter_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return rods_.capacity() * sizeof( RodRecord ) + rodNodes_.capacity() * sizeof( RodNode ) +
			   rodElements_.capacity() * sizeof( RodElement ) +
			   rodBendTwists_.capacity() * sizeof( RodBendTwist ) +
			   pulleys_.capacity() * sizeof( PulleyObstacle ) +
			   circuitNodes_.capacity() * sizeof( CircuitNode ) +
			   circuitBranches_.capacity() * sizeof( CircuitBranch ) +
			   arcSegments_.capacity() * sizeof( ElectricalArcSegmentGpu ) +
			   ( kirchhoffDiagG_.capacity() + kirchhoffRhs_.capacity() + kirchhoffSol_.capacity() +
				 kirchhoffR_.capacity() + kirchhoffZ_.capacity() + kirchhoffP_.capacity() +
				 kirchhoffAp_.capacity() ) *
				   sizeof( double ) +
			   magneticBodies_.capacity() * sizeof( MagneticBody ) +
			   combustionCells_.capacity() * sizeof( CombustionCell ) +
			   combustionTransferHeatW_.capacity() * sizeof( float );
	}

	// PhysicalFieldBus ThermalAndPhasePort producer attachment.
	bool attachThermalProducer( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( !cfg_.enabled || !cfg_.enablePyrolysisFire ) {
			return false;
		}
		if ( attachedBus_ == &bus && thermalProducerHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			return true;
		}
		detachThermalProducer();
		const auto handle = bus.thermalPhase().registerProducer( &sampleThermalBusCallback, this );
		if ( handle == engine::core::fields::kInvalidProducerHandle ) {
			return false;
		}
		attachedBus_ = &bus;
		thermalProducerHandle_ = handle;
		return true;
	}

	void detachThermalProducer() noexcept {
		if ( attachedBus_ != nullptr &&
			 thermalProducerHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			(void)attachedBus_->thermalPhase().unregisterProducer( thermalProducerHandle_ );
		}
		attachedBus_ = nullptr;
		thermalProducerHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	// ------------------------------------------------------------------------
	// Domain 1: Cosserat Elastic Rods (Ropes, Steel Cables, Chains, Grapple, Hose, Springs)
	// ------------------------------------------------------------------------

	[[nodiscard]] uint32_t addRod( const CosseratRodDesc& desc ) noexcept {
		if ( !cfg_.enabled || !cfg_.enableCosseratRopes || desc.segmentCount == 0u ) {
			return kInvalidFieldEntityId;
		}
		const uint32_t segs = desc.segmentCount;
		const uint32_t numNodes = segs + 1u;
		if ( rods_.size() >= cfg_.maxRods || rodNodes_.size() + numNodes > cfg_.maxRodNodes ||
			 rodElements_.size() + segs > cfg_.maxRodElements ) {
			return kInvalidFieldEntityId;
		}

		const simd_float3 span = desc.endM - desc.startM;
		const float totalLen = crem_detail::v3Len( span );
		if ( !std::isfinite( totalLen ) || totalLen <= 1.0e-5f ) {
			return kInvalidFieldEntityId;
		}
		const float segLen = totalLen / static_cast<float>( segs );
		const simd_float3 dirUnit = span * ( 1.0f / totalLen );
		const simd_float4 bishopQ =
			crem_detail::qFromTwoUnitDirs( crem_detail::v3( 0.0f, 0.0f, 1.0f ), dirUnit );

		const uint32_t rodId = static_cast<uint32_t>( rods_.size() );
		const uint32_t nodeBase = static_cast<uint32_t>( rodNodes_.size() );
		const uint32_t elemBase = static_cast<uint32_t>( rodElements_.size() );
		const uint32_t btBase = static_cast<uint32_t>( rodBendTwists_.size() );

		const float safeMass = std::max( 1.0e-4f, crem_detail::finiteOr( desc.totalMassKg, 1.0f ) );
		const float nodeMass = safeMass / static_cast<float>( numNodes );
		const float segMass = safeMass / static_cast<float>( segs );
		const float safeRadius = std::max( 1.0e-4f, crem_detail::finiteOr( desc.radiusM, 0.01f ) );
		const float elemInertia =
			std::max( 1.0e-7f, segMass * ( ( segLen * segLen ) / 12.0f + 0.5f * safeRadius * safeRadius ) );

		const bool isChain = ( desc.kind == kRodKindLinkedChain );
		const bool tensionOnly = desc.tensionOnly || isChain;

		for ( uint32_t i = 0u; i < numNodes; ++i ) {
			const float t = static_cast<float>( i ) / static_cast<float>( segs );
			const simd_float3 p = desc.startM + span * t;
			const bool pinned = ( i == 0u && desc.pinStart ) || ( i == segs && desc.pinEnd );
			RodNode n{};
			n.pos = p;
			n.prevPos = p;
			n.stepStartPos = p;
			n.targetPos = p;
			n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			n.invMass = pinned ? 0.0f : ( 1.0f / nodeMass );
			n.baseInvMass = n.invMass;
			n.radiusM = safeRadius;
			n.tensionN = 0.0f;
			n.temperatureK = kAmbientTempKelvin;
			n.wetness01 = 0.0f;
			n.flags = kRodFlagActive;
			n.hasKinematicTarget = false;
			rodNodes_.push_back( n );
		}

		for ( uint32_t e = 0u; e < segs; ++e ) {
			const bool clamped =
				( e == 0u && desc.clampStartOrientation ) || ( e + 1u == segs && desc.clampEndOrientation );
			RodElement el{};
			el.nodeA = nodeBase + e;
			el.nodeB = nodeBase + e + 1u;
			el.rodId = rodId;
			el.restLengthM = segLen;
			el.quat = bishopQ;
			el.prevQuat = bishopQ;
			el.stepStartQuat = bishopQ;
			el.targetQuat = bishopQ;
			el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			el.invInertia = clamped ? 0.0f : ( 1.0f / elemInertia );
			el.lambdaStretch = 0.0f;
			el.lambdaShear1 = 0.0f;
			el.lambdaShear2 = 0.0f;
			el.tensionN = 0.0f;
			el.flags = kRodFlagActive | ( tensionOnly ? kRodFlagTensionOnly : kRodFlagNone );
			el.hasKinematicTarget = false;
			rodElements_.push_back( el );
		}

		for ( uint32_t e = 0u; e + 1u < segs; ++e ) {
			RodBendTwist bt{};
			bt.elemA = elemBase + e;
			bt.elemB = elemBase + e + 1u;
			bt.rodId = rodId;
			bt.restDarboux = desc.restDarbouxRadPerM;
			bt.restRelQuat = crem_detail::qExpDarboux( desc.restDarbouxRadPerM, segLen );
			bt.lambda = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			bt.active = !isChain;
			rodBendTwists_.push_back( bt );
		}

		RodRecord rec{};
		rec.kind = desc.kind;
		rec.nodeStart = nodeBase;
		rec.nodeCount = numNodes;
		rec.elemStart = elemBase;
		rec.elemCount = segs;
		rec.btStart = btBase;
		rec.btCount = ( segs > 1u ) ? ( segs - 1u ) : 0u;
		rec.radiusM = safeRadius;
		rec.stretchStiffnessN = std::max( 1.0f, crem_detail::finiteOr( desc.stretchStiffnessN, 20000.0f ) );
		rec.shearStiffnessN = std::max( 1.0f, crem_detail::finiteOr( desc.shearStiffnessN, 8000.0f ) );
		rec.bendStiffnessNm2 =
			isChain ? 0.0f : std::max( 0.0f, crem_detail::finiteOr( desc.bendStiffnessNm2, 0.05f ) );
		rec.twistStiffnessNm2 =
			isChain ? 0.0f : std::max( 0.0f, crem_detail::finiteOr( desc.twistStiffnessNm2, 0.04f ) );
		rec.ultimateTensileForceN = std::max( 0.0f, crem_detail::finiteOr( desc.ultimateTensileForceN, 0.0f ) );
		rec.dampingScale = std::max( 0.0f, crem_detail::finiteOr( desc.dampingScale, 1.0f ) );
		rec.gravityScale = crem_detail::finiteOr( desc.gravityScale, 1.0f );
		rec.minSegmentLengthM = std::max( 0.005f, crem_detail::finiteOr( desc.minSegmentLengthM, 0.02f ) );
		rec.maxSegmentLengthM =
			std::max( rec.minSegmentLengthM, crem_detail::finiteOr( desc.maxSegmentLengthM, 2.0f ) );
		rec.reelRateMps = 0.0f;
		rec.hosePressurePa = 0.0f;
		rec.hoseMassFlowKgPerS = 0.0f;
		rec.snapped = false;
		rec.tensionOnly = tensionOnly;
		rods_.push_back( rec );
		return rodId;
	}

	// Convenience builder for a 3D helical spring using exact Bishop/Darboux curvature & torsion.
	[[nodiscard]] uint32_t addHelicalSpring( simd_float3 startM, simd_float3 axisDir, float coilRadiusM,
											 float pitchM, uint32_t turns, uint32_t segmentsPerTurn,
											 float wireRadiusM, float totalMassKg, float stretchStiffnessN,
											 float bendStiffnessNm2, float twistStiffnessNm2,
											 bool pinStart = true ) noexcept {
		const uint32_t totalSegs = turns * std::max( 4u, segmentsPerTurn );
		if ( totalSegs == 0u || !cfg_.enabled || !cfg_.enableCosseratRopes ) {
			return kInvalidFieldEntityId;
		}
		const float r = std::max( 0.005f, coilRadiusM );
		const float b = std::max( 0.002f, pitchM ) / kTwoPi;
		const float denom = r * r + b * b;
		const float kappa = r / denom;
		const float tau = b / denom;
		const float arcPerRad = std::sqrt( denom );
		const float totalArcLen = arcPerRad * kTwoPi * static_cast<float>( turns );
		const simd_float3 axis = crem_detail::v3NormOr( axisDir, crem_detail::v3( 0.0f, 0.0f, -1.0f ) );

		CosseratRodDesc d{};
		d.kind = kRodKindHelicalSpring;
		d.startM = startM;
		d.endM = startM + axis * totalArcLen;
		d.segmentCount = totalSegs;
		d.radiusM = wireRadiusM;
		d.totalMassKg = totalMassKg;
		d.stretchStiffnessN = stretchStiffnessN;
		d.shearStiffnessN = stretchStiffnessN * 0.4f;
		d.bendStiffnessNm2 = bendStiffnessNm2;
		d.twistStiffnessNm2 = twistStiffnessNm2;
		d.restDarbouxRadPerM = crem_detail::v3( kappa, 0.0f, tau );
		d.pinStart = pinStart;
		d.pinEnd = false;
		d.clampStartOrientation = pinStart;
		d.clampEndOrientation = false;
		d.gravityScale = 0.0f;
		return addRod( d );
	}

	[[nodiscard]] uint32_t addPulleyObstacle( simd_float3 centerM, float radiusM,
											  float frictionCoeff = -1.0f ) noexcept {
		if ( !cfg_.enabled || !cfg_.enableCosseratRopes || pulleys_.size() >= cfg_.maxPulleyObstacles ||
			 !std::isfinite( radiusM ) || radiusM <= 1.0e-4f ) {
			return kInvalidFieldEntityId;
		}
		PulleyObstacle obs{};
		obs.centerM = centerM;
		obs.radiusM = radiusM;
		obs.frictionCoeff = ( frictionCoeff >= 0.0f ) ? frictionCoeff : cfg_.pulleyFrictionCoeff;
		obs.active = true;
		pulleys_.push_back( obs );
		return static_cast<uint32_t>( pulleys_.size() - 1u );
	}

	void setRodNodePosition( uint32_t rodId, uint32_t localNodeIdx, simd_float3 posM ) noexcept {
		if ( rodId >= rods_.size() || localNodeIdx >= rods_[rodId].nodeCount ) {
			return;
		}
		RodNode& n = rodNodes_[rods_[rodId].nodeStart + localNodeIdx];
		if ( n.invMass <= 0.0f ) {
			// Interpolate pinned kinematic nodes smoothly across substeps from stepStartPos -> targetPos
			// so peak axial wave tension is independent of fixedSubstepsPerStep.
			n.targetPos = posM;
			n.pos = posM;
			n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			n.hasKinematicTarget = true;
		} else {
			n.pos = posM;
			n.prevPos = posM;
			n.stepStartPos = posM;
			n.targetPos = posM;
			n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			n.hasKinematicTarget = false;
		}
	}

	void setRodNodeMass( uint32_t rodId, uint32_t localNodeIdx, float massKg ) noexcept {
		if ( rodId >= rods_.size() || localNodeIdx >= rods_[rodId].nodeCount ) {
			return;
		}
		RodNode& n = rodNodes_[rods_[rodId].nodeStart + localNodeIdx];
		n.invMass = ( massKg > 0.0f && std::isfinite( massKg ) ) ? ( 1.0f / massKg ) : 0.0f;
		n.baseInvMass = n.invMass;
		n.stepStartPos = n.pos;
		n.targetPos = n.pos;
		n.hasKinematicTarget = false;
	}

	void setRodElementOrientation( uint32_t rodId, uint32_t localElemIdx, simd_float4 quatXYZW ) noexcept {
		if ( rodId >= rods_.size() || localElemIdx >= rods_[rodId].elemCount ) {
			return;
		}
		RodElement& el = rodElements_[rods_[rodId].elemStart + localElemIdx];
		const simd_float4 q = crem_detail::qNorm( quatXYZW );
		if ( el.invInertia <= 0.0f ) {
			el.targetQuat = q;
			el.quat = q;
			el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			el.hasKinematicTarget = true;
		} else {
			el.quat = q;
			el.prevQuat = q;
			el.stepStartQuat = q;
			el.targetQuat = q;
			el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			el.hasKinematicTarget = false;
		}
	}

	void setGrappleReelRate( uint32_t rodId, float reelRateMps ) noexcept {
		if ( rodId >= rods_.size() ) {
			return;
		}
		rods_[rodId].reelRateMps = crem_detail::finiteOr( reelRateMps, 0.0f );
	}

	void setFireHosePressure( uint32_t rodId, float gaugePressurePa, float nozzleMassFlowKgPerS ) noexcept {
		if ( rodId >= rods_.size() ) {
			return;
		}
		rods_[rodId].hosePressurePa = std::max( 0.0f, crem_detail::finiteOr( gaugePressurePa, 0.0f ) );
		rods_[rodId].hoseMassFlowKgPerS = std::max( 0.0f, crem_detail::finiteOr( nozzleMassFlowKgPerS, 0.0f ) );
	}

	[[nodiscard]] uint32_t rodCount() const noexcept { return static_cast<uint32_t>( rods_.size() ); }

	[[nodiscard]] uint32_t rodNodeCount( uint32_t rodId ) const noexcept {
		return ( rodId < rods_.size() ) ? rods_[rodId].nodeCount : 0u;
	}

	[[nodiscard]] uint32_t rodElementCount( uint32_t rodId ) const noexcept {
		return ( rodId < rods_.size() ) ? rods_[rodId].elemCount : 0u;
	}

	[[nodiscard]] simd_float3 rodNodePosition( uint32_t rodId, uint32_t localNodeIdx ) const noexcept {
		if ( rodId >= rods_.size() || localNodeIdx >= rods_[rodId].nodeCount ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		return rodNodes_[rods_[rodId].nodeStart + localNodeIdx].pos;
	}

	[[nodiscard]] simd_float3 rodNodeVelocity( uint32_t rodId, uint32_t localNodeIdx ) const noexcept {
		if ( rodId >= rods_.size() || localNodeIdx >= rods_[rodId].nodeCount ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		return rodNodes_[rods_[rodId].nodeStart + localNodeIdx].vel;
	}

	[[nodiscard]] simd_float4 rodElementOrientation( uint32_t rodId, uint32_t localElemIdx ) const noexcept {
		if ( rodId >= rods_.size() || localElemIdx >= rods_[rodId].elemCount ) {
			return crem_detail::qIdentity();
		}
		return rodElements_[rods_[rodId].elemStart + localElemIdx].quat;
	}

	[[nodiscard]] bool isRodSnapped( uint32_t rodId ) const noexcept {
		return ( rodId < rods_.size() ) ? rods_[rodId].snapped : false;
	}

	[[nodiscard]] float rodTotalArcLength( uint32_t rodId ) const noexcept {
		if ( rodId >= rods_.size() ) {
			return 0.0f;
		}
		const RodRecord& rec = rods_[rodId];
		float len = 0.0f;
		for ( uint32_t e = 0u; e < rec.elemCount; ++e ) {
			const RodElement& el = rodElements_[rec.elemStart + e];
			if ( ( el.flags & kRodFlagSnapped ) != 0u ) {
				continue;
			}
			len += crem_detail::v3Len( rodNodes_[el.nodeB].pos - rodNodes_[el.nodeA].pos );
		}
		return len;
	}

	[[nodiscard]] float rodTotalRestLength( uint32_t rodId ) const noexcept {
		if ( rodId >= rods_.size() ) {
			return 0.0f;
		}
		const RodRecord& rec = rods_[rodId];
		float len = 0.0f;
		for ( uint32_t e = 0u; e < rec.elemCount; ++e ) {
			len += rodElements_[rec.elemStart + e].restLengthM;
		}
		return len;
	}

	// Computes integrated Darboux torsional twist angle (radians) along an intact rod.
	[[nodiscard]] float rodIntegratedTwistRad( uint32_t rodId ) const noexcept {
		if ( rodId >= rods_.size() ) {
			return 0.0f;
		}
		const RodRecord& rec = rods_[rodId];
		float totalTwist = 0.0f;
		for ( uint32_t k = 0u; k < rec.btCount; ++k ) {
			const RodBendTwist& bt = rodBendTwists_[rec.btStart + k];
			if ( !bt.active ) {
				continue;
			}
			simd_float4 qRel = crem_detail::qMul( crem_detail::qConj( rodElements_[bt.elemA].quat ),
												  rodElements_[bt.elemB].quat );
			if ( qRel.w < 0.0f ) {
				qRel = simd_float4{ -qRel.x, -qRel.y, -qRel.z, -qRel.w };
			}
			totalTwist += 2.0f * std::atan2( qRel.z, std::max( 1.0e-7f, qRel.w ) );
		}
		return totalTwist;
	}

	[[nodiscard]] CosseratNodeGpu exportRodNodeGpu( uint32_t rodId, uint32_t localNodeIdx ) const noexcept {
		CosseratNodeGpu out{};
		if ( rodId >= rods_.size() || localNodeIdx >= rods_[rodId].nodeCount ) {
			return out;
		}
		const RodNode& n = rodNodes_[rods_[rodId].nodeStart + localNodeIdx];
		out.posX = n.pos.x;
		out.posY = n.pos.y;
		out.posZ = n.pos.z;
		out.invMass = n.invMass;
		out.velX = n.vel.x;
		out.velY = n.vel.y;
		out.velZ = n.vel.z;
		out.radiusM = n.radiusM;
		out.tensionN = n.tensionN;
		out.temperatureK = n.temperatureK;
		out.wetness01 = n.wetness01;
		out.flags = n.flags;
		return out;
	}

	// ------------------------------------------------------------------------
	// Domain 2: Electrical Conduction Networks & Paschen Dielectric Breakdown
	// ------------------------------------------------------------------------

	[[nodiscard]] uint32_t addCircuitNode( const CircuitNodeDesc& desc ) noexcept {
		if ( !cfg_.enabled || !cfg_.enableElectromagnetism || circuitNodes_.size() >= cfg_.maxCircuitNodes ) {
			return kInvalidFieldEntityId;
		}
		CircuitNode n{};
		n.worldPosM = desc.worldPosM;
		n.voltageV = desc.isFixedVoltage ? crem_detail::finiteOr( desc.fixedVoltageV, 0.0f )
										 : crem_detail::finiteOr( desc.initialVoltageV, 0.0f );
		n.fixedVoltageV = crem_detail::finiteOr( desc.fixedVoltageV, 0.0f );
		n.injectedCurrentA = crem_detail::finiteOr( desc.injectedCurrentA, 0.0f );
		n.isFixedVoltage = desc.isFixedVoltage;
		n.canArc = desc.canArc;
		n.insulationKind = desc.insulationKind;
		n.temperatureK = kAmbientTempKelvin;
		circuitNodes_.push_back( n );
		return static_cast<uint32_t>( circuitNodes_.size() - 1u );
	}

	[[nodiscard]] uint32_t addCircuitBranch( const CircuitBranchDesc& desc ) noexcept {
		if ( !cfg_.enabled || !cfg_.enableElectromagnetism ||
			 circuitBranches_.size() >= cfg_.maxCircuitBranches || desc.nodeA >= circuitNodes_.size() ||
			 desc.nodeB >= circuitNodes_.size() || desc.nodeA == desc.nodeB ) {
			return kInvalidFieldEntityId;
		}
		CircuitBranch b{};
		b.nodeA = desc.nodeA;
		b.nodeB = desc.nodeB;
		b.kind = desc.kind;
		b.resistanceOhm = std::max( 1.0e-4f, crem_detail::finiteOr( desc.resistanceOhm, 10.0f ) );
		b.voltageSourceV = crem_detail::finiteOr( desc.voltageSourceV, 0.0f );
		b.switchClosed = desc.switchClosed;
		b.fuseState = kFuseIntact;
		b.fuseCurrentRatingA = std::max( 1.0e-3f, crem_detail::finiteOr( desc.fuseCurrentRatingA, 10.0f ) );
		b.fuseTripTempK =
			std::max( kAmbientTempKelvin + 10.0f, crem_detail::finiteOr( desc.fuseTripTempK, 450.0f ) );
		b.temperatureK = kAmbientTempKelvin;
		b.heatCapacityJK = std::max( 1.0e-3f, crem_detail::finiteOr( desc.heatCapacityJK, 2.0f ) );
		b.coolingWPerK = std::max( 0.0f, crem_detail::finiteOr( desc.coolingWPerK, 0.15f ) );
		b.surfaceLengthM = std::max( 1.0e-3f, crem_detail::finiteOr( desc.surfaceLengthM, 1.0f ) );
		b.surfaceWidthM = std::max( 1.0e-3f, crem_detail::finiteOr( desc.surfaceWidthM, 0.5f ) );
		b.surfaceInsulation = desc.surfaceInsulation;
		b.linkedRodId = desc.linkedRodId;
		b.effectiveConductanceS = 0.0f;
		b.currentA = 0.0f;
		b.powerW = 0.0f;
		circuitBranches_.push_back( b );
		return static_cast<uint32_t>( circuitBranches_.size() - 1u );
	}

	void setCircuitNodeVoltage( uint32_t nodeId, float fixedVoltageV ) noexcept {
		if ( nodeId >= circuitNodes_.size() ) {
			return;
		}
		circuitNodes_[nodeId].fixedVoltageV = crem_detail::finiteOr( fixedVoltageV, 0.0f );
		if ( circuitNodes_[nodeId].isFixedVoltage ) {
			circuitNodes_[nodeId].voltageV = circuitNodes_[nodeId].fixedVoltageV;
		}
	}

	void setSwitchClosed( uint32_t branchId, bool closed ) noexcept {
		if ( branchId < circuitBranches_.size() ) {
			circuitBranches_[branchId].switchClosed = closed;
		}
	}

	void setBranchResistance( uint32_t branchId, float resistanceOhm ) noexcept {
		if ( branchId < circuitBranches_.size() ) {
			circuitBranches_[branchId].resistanceOhm =
				std::max( 1.0e-4f, crem_detail::finiteOr( resistanceOhm, 10.0f ) );
		}
	}

	void resetFuse( uint32_t branchId ) noexcept {
		if ( branchId < circuitBranches_.size() ) {
			circuitBranches_[branchId].fuseState = kFuseIntact;
			circuitBranches_[branchId].temperatureK = kAmbientTempKelvin;
		}
	}

	[[nodiscard]] float circuitNodeVoltage( uint32_t nodeId ) const noexcept {
		return ( nodeId < circuitNodes_.size() ) ? circuitNodes_[nodeId].voltageV : 0.0f;
	}

	[[nodiscard]] float circuitBranchCurrent( uint32_t branchId ) const noexcept {
		return ( branchId < circuitBranches_.size() ) ? circuitBranches_[branchId].currentA : 0.0f;
	}

	[[nodiscard]] float circuitBranchPowerW( uint32_t branchId ) const noexcept {
		return ( branchId < circuitBranches_.size() ) ? circuitBranches_[branchId].powerW : 0.0f;
	}

	[[nodiscard]] float circuitBranchTemperatureK( uint32_t branchId ) const noexcept {
		return ( branchId < circuitBranches_.size() ) ? circuitBranches_[branchId].temperatureK
													  : kAmbientTempKelvin;
	}

	[[nodiscard]] FuseState circuitFuseState( uint32_t branchId ) const noexcept {
		return ( branchId < circuitBranches_.size() ) ? circuitBranches_[branchId].fuseState : kFuseIntact;
	}

	[[nodiscard]] std::span<const ElectricalArcSegmentGpu> activeArcSegments() const noexcept {
		return std::span<const ElectricalArcSegmentGpu>( arcSegments_.data(), arcSegments_.size() );
	}

	// Paschen / Peek humid-air dielectric breakdown threshold field E_crit [V/m].
	[[nodiscard]] float computeAirBreakdownFieldVPerM( float gapDistanceM,
													   float relativeHumidity01 ) const noexcept {
		const float d = std::max( 1.0e-4f, crem_detail::finiteOr( gapDistanceM, 0.05f ) );
		const float rh = std::clamp( crem_detail::finiteOr( relativeHumidity01, 0.5f ), 0.0f, 1.0f );
		const float peekFactor = 1.0f + 0.0301f / std::sqrt( d );
		const float humidityFactor = std::max( 0.1f, 1.0f - cfg_.airBreakdownHumiditySlope * rh );
		return cfg_.airBreakdownDryVPerM * humidityFactor * peekFactor;
	}

	// ------------------------------------------------------------------------
	// Domain 3: Magnetostatics, Ferromagnetism & Eddy-Current Braking
	// ------------------------------------------------------------------------

	[[nodiscard]] uint32_t addMagneticBody( const MagneticBodyDesc& desc ) noexcept {
		if ( !cfg_.enabled || !cfg_.enableElectromagnetism ||
			 magneticBodies_.size() >= cfg_.maxMagneticBodies ) {
			return kInvalidFieldEntityId;
		}
		MagneticBody mb{};
		mb.kind = desc.kind;
		mb.posM = desc.posM;
		mb.velMps = desc.velMps;
		mb.permanentMomentAm2 = desc.dipoleMomentAm2;
		mb.effectiveMomentAm2 = desc.dipoleMomentAm2;
		mb.solenoidAxisUnit =
			crem_detail::v3NormOr( desc.solenoidAxisUnit, crem_detail::v3( 0.0f, 0.0f, 1.0f ) );
		mb.solenoidTurns = std::max( 0.0f, crem_detail::finiteOr( desc.solenoidTurns, 0.0f ) );
		mb.solenoidCurrentA = crem_detail::finiteOr( desc.solenoidCurrentA, 0.0f );
		mb.solenoidRadiusM = std::max( 1.0e-3f, crem_detail::finiteOr( desc.solenoidRadiusM, 0.05f ) );
		mb.solenoidLengthM = std::max( 1.0e-3f, crem_detail::finiteOr( desc.solenoidLengthM, 0.2f ) );
		mb.massKg = std::max( 1.0e-4f, crem_detail::finiteOr( desc.massKg, 1.0f ) );
		mb.volumeM3 = std::max( 1.0e-9f, crem_detail::finiteOr( desc.volumeM3, 1.0e-4f ) );
		mb.susceptibility = std::max( 0.0f, crem_detail::finiteOr( desc.susceptibility, 0.0f ) );
		mb.saturationMagAm = std::max( 1.0f, crem_detail::finiteOr( desc.saturationMagAm, 1.7e6f ) );
		mb.curieTempK = std::max( 10.0f, crem_detail::finiteOr( desc.curieTempK, 1043.0f ) );
		mb.temperatureK = std::max( 1.0f, crem_detail::finiteOr( desc.temperatureK, kAmbientTempKelvin ) );
		mb.conductivitySm = std::max( 0.0f, crem_detail::finiteOr( desc.conductivitySm, 0.0f ) );
		mb.heatCapacityJK = std::max( 1.0f, crem_detail::finiteOr( desc.heatCapacityJK, 450.0f ) );
		mb.linkedCircuitBranchId = desc.linkedCircuitBranchId;
		mb.isDynamic = desc.isDynamic;
		mb.forceN = crem_detail::v3( 0.0f, 0.0f, 0.0f );
		mb.torqueNm = crem_detail::v3( 0.0f, 0.0f, 0.0f );
		mb.externalFieldT = crem_detail::v3( 0.0f, 0.0f, 0.0f );
		magneticBodies_.push_back( mb );
		return static_cast<uint32_t>( magneticBodies_.size() - 1u );
	}

	void setMagneticBodyTemperature( uint32_t bodyId, float tempK ) noexcept {
		if ( bodyId < magneticBodies_.size() ) {
			magneticBodies_[bodyId].temperatureK =
				std::max( 1.0f, crem_detail::finiteOr( tempK, kAmbientTempKelvin ) );
		}
	}

	void setMagneticBodyVelocity( uint32_t bodyId, simd_float3 velMps ) noexcept {
		if ( bodyId < magneticBodies_.size() ) {
			magneticBodies_[bodyId].velMps = velMps;
		}
	}

	void setSolenoidCurrent( uint32_t bodyId, float currentA ) noexcept {
		if ( bodyId < magneticBodies_.size() ) {
			magneticBodies_[bodyId].solenoidCurrentA = crem_detail::finiteOr( currentA, 0.0f );
		}
	}

	[[nodiscard]] simd_float3 magneticBodyForceN( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].forceN
												   : crem_detail::v3( 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] simd_float3 magneticBodyTorqueNm( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].torqueNm
												   : crem_detail::v3( 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] simd_float3 magneticBodyMomentAm2( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].effectiveMomentAm2
												   : crem_detail::v3( 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] simd_float3 magneticBodyPositionM( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].posM
												   : crem_detail::v3( 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] simd_float3 magneticBodyVelocityMps( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].velMps
												   : crem_detail::v3( 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] float magneticBodyTemperatureK( uint32_t bodyId ) const noexcept {
		return ( bodyId < magneticBodies_.size() ) ? magneticBodies_[bodyId].temperatureK : kAmbientTempKelvin;
	}

	[[nodiscard]] simd_float3
	sampleMagneticFieldT( simd_float3 worldPosM,
						  uint32_t excludeBodyId = kInvalidFieldEntityId ) const noexcept {
		simd_float3 bTotal = crem_detail::v3( 0.0f, 0.0f, 0.0f );
		const uint32_t n = static_cast<uint32_t>( magneticBodies_.size() );
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( i == excludeBodyId ) {
				continue;
			}
			bTotal = bTotal + evalSourceMagneticFieldT( magneticBodies_[i], worldPosM );
		}
		return bTotal;
	}

	// ------------------------------------------------------------------------
	// Domain 4: Pyrolysis, Smoldering, Flaming, Flashover & Wildfire Spread
	// ------------------------------------------------------------------------

	[[nodiscard]] uint32_t addCombustionCell( const CombustionCellDesc& desc ) noexcept {
		if ( !cfg_.enabled || !cfg_.enablePyrolysisFire ||
			 combustionCells_.size() >= cfg_.maxCombustionCells ) {
			return kInvalidFieldEntityId;
		}
		CombustionCell cell{};
		cell.worldPosM = desc.worldPosM;
		cell.fuelKind = desc.fuelKind;
		cell.fuelMassKg = std::max( 0.0f, crem_detail::finiteOr( desc.fuelMassKg, 0.0f ) );
		cell.volatileMassKg = 0.0f;
		cell.charMassKg = 0.0f;
		cell.temperatureK = std::max( 1.0f, crem_detail::finiteOr( desc.initialTempK, kAmbientTempKelvin ) );
		cell.wetness01 = std::clamp( crem_detail::finiteOr( desc.initialWetness01, 0.0f ), 0.0f, 1.0f );
		cell.waterFilmMm = cell.wetness01 * 2.0f;
		cell.foamBlanket01 = 0.0f;
		cell.oxygenFrac01 =
			std::clamp( crem_detail::finiteOr( desc.oxygenFrac01, cfg_.ambientOxygenFrac ), 0.0f, 0.5f );
		cell.ventilationRatePerS = std::max( 0.0f, crem_detail::finiteOr( desc.ventilationRatePerS, 0.6f ) );
		cell.heatReleaseRateW = 0.0f;
		cell.externalHeatW = 0.0f;
		cell.roomId = ( desc.roomId < kMaxRooms ) ? desc.roomId : 0u;
		cell.phase = kCombustionCold;
		combustionCells_.push_back( cell );
		return static_cast<uint32_t>( combustionCells_.size() - 1u );
	}

	void igniteCombustionCell( uint32_t cellId, float pilotTempK = 920.0f,
							   float pilotVolatileKg = 0.04f ) noexcept {
		if ( cellId >= combustionCells_.size() ) {
			return;
		}
		CombustionCell& c = combustionCells_[cellId];
		c.temperatureK = std::max( c.temperatureK, crem_detail::finiteOr( pilotTempK, 920.0f ) );
		c.volatileMassKg += std::max( 0.0f, crem_detail::finiteOr( pilotVolatileKg, 0.04f ) );
	}

	void applyCombustionSuppression( uint32_t cellId, float waterMm, float foam01 ) noexcept {
		if ( cellId >= combustionCells_.size() ) {
			return;
		}
		CombustionCell& c = combustionCells_[cellId];
		c.waterFilmMm =
			std::min( 50.0f, c.waterFilmMm + std::max( 0.0f, crem_detail::finiteOr( waterMm, 0.0f ) ) );
		c.wetness01 = std::clamp( c.wetness01 + std::max( 0.0f, waterMm ) * 0.25f, 0.0f, 1.0f );
		c.foamBlanket01 =
			std::clamp( c.foamBlanket01 + std::max( 0.0f, crem_detail::finiteOr( foam01, 0.0f ) ), 0.0f, 1.0f );
	}

	[[nodiscard]] CombustionCellGpu exportCombustionCellGpu( uint32_t cellId ) const noexcept {
		CombustionCellGpu out{};
		if ( cellId >= combustionCells_.size() ) {
			return out;
		}
		const CombustionCell& c = combustionCells_[cellId];
		out.posX = c.worldPosM.x;
		out.posY = c.worldPosM.y;
		out.posZ = c.worldPosM.z;
		out.temperatureK = c.temperatureK;
		out.fuelMassKg = c.fuelMassKg;
		out.volatileMassKg = c.volatileMassKg;
		out.charMassKg = c.charMassKg;
		out.oxygenFrac01 = c.oxygenFrac01;
		out.heatReleaseRateW = c.heatReleaseRateW;
		out.wetness01 = c.wetness01;
		out.phase = static_cast<uint32_t>( c.phase );
		out.fuelKind = static_cast<uint32_t>( c.fuelKind );
		return out;
	}

	[[nodiscard]] float combustionTemperatureK( uint32_t cellId ) const noexcept {
		return ( cellId < combustionCells_.size() ) ? combustionCells_[cellId].temperatureK
													: kAmbientTempKelvin;
	}

	[[nodiscard]] CombustionPhase combustionPhase( uint32_t cellId ) const noexcept {
		return ( cellId < combustionCells_.size() ) ? combustionCells_[cellId].phase : kCombustionCold;
	}

	[[nodiscard]] float combustionHeatReleaseW( uint32_t cellId ) const noexcept {
		return ( cellId < combustionCells_.size() ) ? combustionCells_[cellId].heatReleaseRateW : 0.0f;
	}

	[[nodiscard]] float combustionVolatileMassKg( uint32_t cellId ) const noexcept {
		return ( cellId < combustionCells_.size() ) ? combustionCells_[cellId].volatileMassKg : 0.0f;
	}

	[[nodiscard]] float combustionFuelMassKg( uint32_t cellId ) const noexcept {
		return ( cellId < combustionCells_.size() ) ? combustionCells_[cellId].fuelMassKg : 0.0f;
	}

	[[nodiscard]] bool isRoomFlashoverActive( uint32_t roomId ) const noexcept {
		return ( roomId > 0u && roomId < kMaxRooms ) ? roomState_[roomId].flashoverActive : false;
	}

	[[nodiscard]] float roomGasTemperatureK( uint32_t roomId ) const noexcept {
		return ( roomId > 0u && roomId < kMaxRooms ) ? roomState_[roomId].upperGasTempK : kAmbientTempKelvin;
	}

	[[nodiscard]] float roomRadiantFluxWm2( uint32_t roomId ) const noexcept {
		return ( roomId > 0u && roomId < kMaxRooms ) ? roomState_[roomId].radiantFloorFluxWm2 : 0.0f;
	}

	// ------------------------------------------------------------------------
	// Fixed-Step Deterministic Tick (0 steady-state heap allocations!)
	// ------------------------------------------------------------------------

	void step( float dtSec, const engine::core::fields::PhysicalFieldBus* bus = nullptr ) noexcept {
		if ( !initialized_ || !cfg_.enabled || !std::isfinite( dtSec ) || dtSec <= 1.0e-6f ) {
			return;
		}
		const float safeDt = std::min( dtSec, 0.1f );
		telemetry_ = StepTelemetry{};

		if ( cfg_.enableCosseratRopes && !rods_.empty() ) {
			stepCosseratRods( safeDt, bus );
		}
		if ( cfg_.enableElectromagnetism && !circuitNodes_.empty() ) {
			stepElectricalNetwork( safeDt, bus );
		}
		if ( cfg_.enableElectromagnetism && !magneticBodies_.empty() ) {
			stepMagnetostatics( safeDt, bus );
		}
		if ( cfg_.enablePyrolysisFire && !combustionCells_.empty() ) {
			stepPyrolysisAndFire( safeDt, bus );
		}
		++stepCounter_;
	}

private:
	struct RodNode {
		simd_float3 pos{ 0.0f, 0.0f, 0.0f };
		simd_float3 prevPos{ 0.0f, 0.0f, 0.0f };
		simd_float3 stepStartPos{ 0.0f, 0.0f, 0.0f };
		simd_float3 targetPos{ 0.0f, 0.0f, 0.0f };
		simd_float3 vel{ 0.0f, 0.0f, 0.0f };
		float invMass = 0.0f;
		float baseInvMass = 0.0f;
		float radiusM = 0.01f;
		float tensionN = 0.0f;
		float temperatureK = kAmbientTempKelvin;
		float wetness01 = 0.0f;
		uint32_t flags = kRodFlagActive;
		bool hasKinematicTarget = false;
	};

	struct RodElement {
		uint32_t nodeA = 0u;
		uint32_t nodeB = 0u;
		uint32_t rodId = 0u;
		float restLengthM = 0.1f;
		simd_float4 quat{ 0.0f, 0.0f, 0.0f, 1.0f };
		simd_float4 prevQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
		simd_float4 stepStartQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
		simd_float4 targetQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
		simd_float3 angVel{ 0.0f, 0.0f, 0.0f };
		float invInertia = 0.0f;
		float lambdaStretch = 0.0f;
		float lambdaShear1 = 0.0f;
		float lambdaShear2 = 0.0f;
		float tensionN = 0.0f;
		uint32_t flags = kRodFlagActive;
		bool hasKinematicTarget = false;
	};

	struct RodBendTwist {
		uint32_t elemA = 0u;
		uint32_t elemB = 0u;
		uint32_t rodId = 0u;
		simd_float3 restDarboux{ 0.0f, 0.0f, 0.0f };
		simd_float4 restRelQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
		simd_float3 lambda{ 0.0f, 0.0f, 0.0f };
		bool active = true;
	};

	struct RodRecord {
		CosseratRodKind kind = kRodKindRope;
		uint32_t nodeStart = 0u;
		uint32_t nodeCount = 0u;
		uint32_t elemStart = 0u;
		uint32_t elemCount = 0u;
		uint32_t btStart = 0u;
		uint32_t btCount = 0u;
		float radiusM = 0.01f;
		float stretchStiffnessN = 20000.0f;
		float shearStiffnessN = 8000.0f;
		float bendStiffnessNm2 = 0.05f;
		float twistStiffnessNm2 = 0.04f;
		float ultimateTensileForceN = 0.0f;
		float dampingScale = 1.0f;
		float gravityScale = 1.0f;
		float minSegmentLengthM = 0.02f;
		float maxSegmentLengthM = 2.0f;
		float reelRateMps = 0.0f;
		float hosePressurePa = 0.0f;
		float hoseMassFlowKgPerS = 0.0f;
		bool snapped = false;
		bool tensionOnly = false;
	};

	struct CircuitNode {
		simd_float3 worldPosM{ 0.0f, 0.0f, 0.0f };
		float voltageV = 0.0f;
		float fixedVoltageV = 0.0f;
		float injectedCurrentA = 0.0f;
		float temperatureK = kAmbientTempKelvin;
		SurfaceInsulationKind insulationKind = kSurfaceInsulationMetal;
		bool isFixedVoltage = false;
		bool canArc = false;
	};

	struct CircuitBranch {
		uint32_t nodeA = 0u;
		uint32_t nodeB = 0u;
		CircuitElementKind kind = kCircuitElemResistor;
		float resistanceOhm = 10.0f;
		float voltageSourceV = 0.0f;
		bool switchClosed = true;
		FuseState fuseState = kFuseIntact;
		float fuseCurrentRatingA = 10.0f;
		float fuseTripTempK = 450.0f;
		float temperatureK = kAmbientTempKelvin;
		float heatCapacityJK = 2.0f;
		float coolingWPerK = 0.15f;
		float surfaceLengthM = 1.0f;
		float surfaceWidthM = 0.5f;
		SurfaceInsulationKind surfaceInsulation = kSurfaceInsulationDryRubber;
		uint32_t linkedRodId = kInvalidFieldEntityId;
		float effectiveConductanceS = 0.0f;
		float currentA = 0.0f;
		float powerW = 0.0f;
	};

	struct MagneticBody {
		MagneticBodyKind kind = kMagKindPermanentDipole;
		simd_float3 posM{ 0.0f, 0.0f, 0.0f };
		simd_float3 velMps{ 0.0f, 0.0f, 0.0f };
		simd_float3 permanentMomentAm2{ 0.0f, 0.0f, 0.0f };
		simd_float3 effectiveMomentAm2{ 0.0f, 0.0f, 0.0f };
		simd_float3 solenoidAxisUnit{ 0.0f, 0.0f, 1.0f };
		float solenoidTurns = 0.0f;
		float solenoidCurrentA = 0.0f;
		float solenoidRadiusM = 0.05f;
		float solenoidLengthM = 0.2f;
		float massKg = 1.0f;
		float volumeM3 = 1.0e-4f;
		float susceptibility = 0.0f;
		float saturationMagAm = 1.7e6f;
		float curieTempK = 1043.0f;
		float temperatureK = kAmbientTempKelvin;
		float conductivitySm = 0.0f;
		float heatCapacityJK = 450.0f;
		uint32_t linkedCircuitBranchId = kInvalidFieldEntityId;
		bool isDynamic = false;
		simd_float3 forceN{ 0.0f, 0.0f, 0.0f };
		simd_float3 torqueNm{ 0.0f, 0.0f, 0.0f };
		simd_float3 externalFieldT{ 0.0f, 0.0f, 0.0f };
	};

	struct CombustionCell {
		simd_float3 worldPosM{ 0.0f, 0.0f, 0.0f };
		PyrolysisFuelKind fuelKind = kFuelKindWood;
		float fuelMassKg = 0.0f;
		float volatileMassKg = 0.0f;
		float charMassKg = 0.0f;
		float temperatureK = kAmbientTempKelvin;
		float wetness01 = 0.0f;
		float waterFilmMm = 0.0f;
		float foamBlanket01 = 0.0f;
		float oxygenFrac01 = 0.21f;
		float ventilationRatePerS = 0.6f;
		float heatReleaseRateW = 0.0f;
		float externalHeatW = 0.0f;
		uint32_t roomId = 0u;
		CombustionPhase phase = kCombustionCold;
	};

	struct RoomThermalState {
		float upperGasTempK = kAmbientTempKelvin;
		float radiantFloorFluxWm2 = 0.0f;
		float totalHeatReleaseW = 0.0f;
		uint32_t cellCount = 0u;
		bool flashoverActive = false;
	};

	// External thermal query helper guarded against self-recursion when registered on PhysicalFieldBus.
	[[nodiscard]] engine::core::fields::ThermalSample
	sampleExternalThermal( const engine::core::fields::PhysicalFieldBus* bus,
						   simd_float3 worldPosM ) const noexcept {
		if ( bus == nullptr || !bus->thermalPhase().hasProducers() ) {
			return engine::core::fields::ThermalSample{};
		}
		samplingExternalThermal_ = true;
		const auto sample = bus->thermalPhase().sampleThermal( worldPosM );
		samplingExternalThermal_ = false;
		return sample;
	}

	static bool sampleThermalBusCallback( void* ctx, simd_float3 worldPosM,
										  engine::core::fields::ThermalSample& outSample ) noexcept {
		const auto* self = static_cast<const CosseratAndElectromagnetismWorld*>( ctx );
		if ( self == nullptr || self->samplingExternalThermal_ || !self->cfg_.enabled ||
			 !self->cfg_.enablePyrolysisFire || self->combustionCells_.empty() ) {
			return false;
		}
		return self->samplePublishedThermalField( worldPosM, outSample );
	}

	[[nodiscard]] bool
	samplePublishedThermalField( simd_float3 worldPosM,
								 engine::core::fields::ThermalSample& outSample ) const noexcept {
		const float cellSize = std::max( 0.05f, cfg_.combustionCellSizeM );
		const float influenceRadius = cellSize * 6.0f;
		const float influenceRadSq = influenceRadius * influenceRadius;
		const float sigmaSq = cellSize * cellSize * 1.5f;

		float deltaT = 0.0f;
		float heatFlux = 0.0f;
		uint32_t flags = engine::core::fields::kThermalNone;
		bool anyActive = false;

		for ( const CombustionCell& c : combustionCells_ ) {
			const float d2 = crem_detail::v3LenSq( worldPosM - c.worldPosM );
			if ( d2 > influenceRadSq ) {
				continue;
			}
			const float excessT = std::max( 0.0f, c.temperatureK - kAmbientTempKelvin );
			if ( excessT <= 0.1f && c.heatReleaseRateW <= 0.1f ) {
				continue;
			}
			anyActive = true;
			const float w = std::exp( -d2 / std::max( 1.0e-4f, sigmaSq ) );
			deltaT = std::max( deltaT, excessT * w );
			const float distArea = 4.0f * kPi * ( d2 + cellSize * cellSize );
			heatFlux += ( c.heatReleaseRateW / distArea );
			if ( ( c.phase == kCombustionFlaming || c.phase == kCombustionFlashover ) &&
				 d2 <= ( cellSize * 2.5f ) * ( cellSize * 2.5f ) ) {
				flags |= engine::core::fields::kThermalIgniting;
			}
		}

		for ( const ElectricalArcSegmentGpu& arc : arcSegments_ ) {
			const simd_float3 mid =
				crem_detail::v3( 0.5f * ( arc.startX + arc.endX ), 0.5f * ( arc.startY + arc.endY ),
								 0.5f * ( arc.startZ + arc.endZ ) );
			const float d2 = crem_detail::v3LenSq( worldPosM - mid );
			if ( d2 <= influenceRadSq ) {
				anyActive = true;
				const float w = std::exp( -d2 / std::max( 1.0e-4f, sigmaSq ) );
				deltaT = std::max( deltaT, ( arc.temperatureK - kAmbientTempKelvin ) * w );
				flags |= engine::core::fields::kThermalIgniting;
			}
		}

		if ( !anyActive ) {
			return false;
		}
		outSample = engine::core::fields::ThermalSample{};
		outSample.temperatureK = kAmbientTempKelvin + deltaT;
		outSample.heatFluxWm2 = heatFlux;
		outSample.thermalFlags = flags;
		return true;
	}

	// ------------------------------------------------------------------------
	// Domain 1 Solver Implementation
	// ------------------------------------------------------------------------

	void stepCosseratRods( float dtSec, const engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		const uint32_t substeps = std::clamp( cfg_.fixedSubstepsPerStep, 1u, 64u );
		const uint32_t iters = std::clamp( cfg_.cosseratSolverIterations, 1u, 32u );
		const float h = dtSec / static_cast<float>( substeps );
		const float invH = 1.0f / h;
		const float h2 = h * h;

		telemetry_.activeRods = static_cast<uint32_t>( rods_.size() );

		// Apply optional bus wind/wetness coupling once per frame before substeps.
		for ( RodNode& n : rodNodes_ ) {
			n.flags &= ~kRodFlagPulleyContact;
		}
		const bool hasWind = ( bus != nullptr && bus->velocityPressure().hasProducers() );
		const bool hasLiquid = ( bus != nullptr && bus->surfaceLiquid().hasProducers() );
		if ( hasLiquid ) {
			for ( RodNode& n : rodNodes_ ) {
				const auto surf = bus->surfaceLiquid().sampleSurfaceLiquid( n.pos );
				n.wetness01 = std::clamp(
					surf.poreSaturation01 + std::min( 1.0f, surf.filmThicknessMm * 0.25f ), 0.0f, 1.0f );
				n.invMass = n.baseInvMass / ( 1.0f + 0.35f * n.wetness01 );
			}
		}

		const float invSubsteps = 1.0f / static_cast<float>( substeps );
		const float invDtSec = 1.0f / dtSec;

		for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
			const float subFrac0 = static_cast<float>( sub ) * invSubsteps;
			const float subFrac1 = static_cast<float>( sub + 1u ) * invSubsteps;
			// 1. Grapple reel length modulation + predict positions & orientations.
			for ( uint32_t rIdx = 0u; rIdx < rods_.size(); ++rIdx ) {
				RodRecord& rod = rods_[rIdx];
				if ( std::fabs( rod.reelRateMps ) > 1.0e-6f && rod.elemCount > 0u ) {
					const float deltaPerSeg = ( rod.reelRateMps * h ) / static_cast<float>( rod.elemCount );
					for ( uint32_t e = 0u; e < rod.elemCount; ++e ) {
						RodElement& el = rodElements_[rod.elemStart + e];
						el.restLengthM = std::clamp( el.restLengthM + deltaPerSeg, rod.minSegmentLengthM,
													 rod.maxSegmentLengthM );
					}
				}

				const float linDamp = std::max( 0.0f, 1.0f - cfg_.rodLinearDampingPerS * rod.dampingScale * h );
				const float angDamp =
					std::max( 0.0f, 1.0f - cfg_.rodAngularDampingPerS * rod.dampingScale * h );
				const float gz = cfg_.gravityMps2 * rod.gravityScale;

				for ( uint32_t i = 0u; i < rod.nodeCount; ++i ) {
					RodNode& n = rodNodes_[rod.nodeStart + i];
					if ( n.invMass <= 0.0f ) {
						if ( n.hasKinematicTarget ) {
							const simd_float3 delta = n.targetPos - n.stepStartPos;
							n.prevPos = n.stepStartPos + delta * subFrac0;
							n.pos = n.stepStartPos + delta * subFrac1;
							n.vel = delta * invDtSec;
						} else {
							n.prevPos = n.pos;
							n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
						}
						continue;
					}
					n.prevPos = n.pos;
					simd_float3 acc = crem_detail::v3( 0.0f, 0.0f, gz );
					if ( hasWind ) {
						const auto vp = bus->velocityPressure().sampleVelocityPressure( n.pos );
						const simd_float3 relV = crem_detail::v3( vp.velX, vp.velY, vp.velZ ) - n.vel;
						const float dragFactor =
							0.5f * vp.densityKgM3 * ( 2.0f * n.radiusM ) * 0.1f * n.invMass;
						acc = acc + relV * ( crem_detail::v3Len( relV ) * dragFactor );
					}
					n.vel = ( n.vel + acc * h ) * linDamp;
					n.pos = n.pos + n.vel * h;
				}

				// Pressurized fire-hose nozzle jet thrust on tip node (-m_dot * v_exit * d3).
				if ( rod.kind == kRodKindFireHose && rod.hosePressurePa > 1.0f &&
					 rod.hoseMassFlowKgPerS > 1.0e-4f && rod.elemCount > 0u ) {
					const RodElement& tipElem = rodElements_[rod.elemStart + rod.elemCount - 1u];
					RodNode& tipNode = rodNodes_[tipElem.nodeB];
					if ( tipNode.invMass > 0.0f && ( tipElem.flags & kRodFlagSnapped ) == 0u ) {
						const float vExit = std::sqrt( 2.0f * rod.hosePressurePa / 1000.0f );
						const float thrustN = rod.hoseMassFlowKgPerS * vExit;
						const simd_float3 d3 = crem_detail::qDirector3( tipElem.quat );
						// Slight deterministic oscillatory swirl in nozzle jet mirrors real hose whip.
						const float swirlPhase =
							static_cast<float>( stepCounter_ * substeps + sub ) * h * 18.0f;
						const simd_float3 d1 = crem_detail::qDirector1( tipElem.quat );
						const simd_float3 d2 = crem_detail::qDirector2( tipElem.quat );
						const simd_float3 thrustVec = ( d3 * -1.0f + d1 * ( 0.18f * std::sin( swirlPhase ) ) +
														d2 * ( 0.18f * std::cos( swirlPhase ) ) ) *
													  thrustN;
						tipNode.vel = tipNode.vel + thrustVec * ( tipNode.invMass * h );
						tipNode.pos = tipNode.prevPos + tipNode.vel * h;
					}
				}

				for ( uint32_t e = 0u; e < rod.elemCount; ++e ) {
					RodElement& el = rodElements_[rod.elemStart + e];
					el.lambdaStretch = 0.0f;
					el.lambdaShear1 = 0.0f;
					el.lambdaShear2 = 0.0f;
					if ( el.invInertia <= 0.0f ) {
						if ( el.hasKinematicTarget ) {
							const float qDot = el.stepStartQuat.x * el.targetQuat.x +
											   el.stepStartQuat.y * el.targetQuat.y +
											   el.stepStartQuat.z * el.targetQuat.z +
											   el.stepStartQuat.w * el.targetQuat.w;
							const simd_float4 qEnd =
								( qDot < 0.0f ) ? ( el.targetQuat * -1.0f ) : el.targetQuat;
							el.prevQuat =
								crem_detail::qNorm( el.stepStartQuat * ( 1.0f - subFrac0 ) + qEnd * subFrac0 );
							el.quat =
								crem_detail::qNorm( el.stepStartQuat * ( 1.0f - subFrac1 ) + qEnd * subFrac1 );
							const simd_float4 dq =
								crem_detail::qMul( el.quat, crem_detail::qConj( el.prevQuat ) );
							const float sign = ( dq.w >= 0.0f ) ? 2.0f : -2.0f;
							el.angVel = crem_detail::v3( dq.x, dq.y, dq.z ) * ( sign * invH );
						} else {
							el.prevQuat = el.quat;
							el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
						}
						continue;
					}
					el.prevQuat = el.quat;
					el.angVel = el.angVel * angDamp;
					const simd_float4 wq{ el.angVel.x, el.angVel.y, el.angVel.z, 0.0f };
					const simd_float4 dq = crem_detail::qMul( wq, el.quat ) * ( 0.5f * h );
					el.quat = crem_detail::qNorm( el.quat + dq );
				}

				for ( uint32_t k = 0u; k < rod.btCount; ++k ) {
					rodBendTwists_[rod.btStart + k].lambda = crem_detail::v3( 0.0f, 0.0f, 0.0f );
				}
			}

			// 2. XPBD Cosserat Stretch-Shear + Bend-Twist + Pulley Obstacle Projections.
			for ( uint32_t it = 0u; it < iters; ++it ) {
				for ( uint32_t rIdx = 0u; rIdx < rods_.size(); ++rIdx ) {
					const RodRecord& rod = rods_[rIdx];
					const float hoseStiffBoost =
						( rod.kind == kRodKindFireHose && rod.hosePressurePa > 0.0f )
							? ( 1.0f + cfg_.fireHosePressureStiffGain * ( rod.hosePressurePa * 1.0e-5f ) *
										   ( kPi * rod.radiusM * rod.radiusM * 100.0f ) )
							: 1.0f;

					// 2a. Stretch-Shear constraints (material-frame decoupled axial stretch + transverse
					// shear).
					for ( uint32_t e = 0u; e < rod.elemCount; ++e ) {
						RodElement& el = rodElements_[rod.elemStart + e];
						if ( ( el.flags & kRodFlagActive ) == 0u || ( el.flags & kRodFlagSnapped ) != 0u ) {
							continue;
						}
						RodNode& n0 = rodNodes_[el.nodeA];
						RodNode& n1 = rodNodes_[el.nodeB];
						const float w0 = n0.invMass;
						const float w1 = n1.invMass;
						const float wq = el.invInertia;
						const float L0 = std::max( 1.0e-4f, el.restLengthM );
						const float invL0 = 1.0f / L0;
						const float invL0Sq = invL0 * invL0;

						const simd_float3 diff = n1.pos - n0.pos;
						if ( rod.tensionOnly ) {
							// Chain/slack rope: unilateral distance constraint when stretched beyond rest
							// length (clamped multiplier lambdaStretch <= 0 so slackening never pushes apart).
							const float dist = crem_detail::v3Len( diff );
							const float cStretch = ( dist * invL0 ) - 1.0f;
							if ( ( cStretch > 0.0f || el.lambdaStretch < 0.0f ) && dist > 1.0e-7f ) {
								const simd_float3 dir = diff * ( 1.0f / dist );
								const float alphaStretch = 1.0f / ( rod.stretchStiffnessN * L0 );
								const float alphaTilde = alphaStretch / h2;
								const float W = ( w0 + w1 ) * invL0Sq;
								if ( W + alphaTilde > 1.0e-15f ) {
									const float dLam =
										( -cStretch - alphaTilde * el.lambdaStretch ) / ( W + alphaTilde );
									const float nextLam = std::min( 0.0f, el.lambdaStretch + dLam );
									const float effDLam = nextLam - el.lambdaStretch;
									el.lambdaStretch = nextLam;
									n0.pos = n0.pos - dir * ( w0 * invL0 * effDLam );
									n1.pos = n1.pos + dir * ( w1 * invL0 * effDLam );
								}
								if ( wq > 0.0f ) {
									const simd_float3 d3 = crem_detail::qDirector3( el.quat );
									const simd_float4 alignQ = crem_detail::qFromTwoUnitDirs( d3, dir );
									el.quat = crem_detail::qNorm( crem_detail::qMul( alignQ, el.quat ) );
								}
							}
							continue;
						}

						const simd_float3 d1 = crem_detail::qDirector1( el.quat );
						const simd_float3 d2 = crem_detail::qDirector2( el.quat );
						const simd_float3 d3 = crem_detail::qDirector3( el.quat );

						const float c1 = crem_detail::v3Dot( diff, d1 ) * invL0;
						const float c2 = crem_detail::v3Dot( diff, d2 ) * invL0;
						const float c3 = crem_detail::v3Dot( diff, d3 ) * invL0 - 1.0f;

						const float alphaStretch = 1.0f / ( rod.stretchStiffnessN * L0 );
						const float alphaShear = 1.0f / ( rod.shearStiffnessN * L0 );
						const float aTildeStretch = alphaStretch / h2;
						const float aTildeShear = alphaShear / h2;

						const float Wstretch = ( w0 + w1 ) * invL0Sq;
						const float Wshear = Wstretch + wq;

						float dLam3 = 0.0f;
						if ( Wstretch + aTildeStretch > 1.0e-15f ) {
							dLam3 = ( -c3 - aTildeStretch * el.lambdaStretch ) / ( Wstretch + aTildeStretch );
							el.lambdaStretch += dLam3;
						}
						float dLam1 = 0.0f;
						float dLam2 = 0.0f;
						if ( Wshear + aTildeShear > 1.0e-15f ) {
							dLam1 = ( -c1 - aTildeShear * el.lambdaShear1 ) / ( Wshear + aTildeShear );
							dLam2 = ( -c2 - aTildeShear * el.lambdaShear2 ) / ( Wshear + aTildeShear );
							el.lambdaShear1 += dLam1;
							el.lambdaShear2 += dLam2;
						}

						const simd_float3 impulseDir = d1 * dLam1 + d2 * dLam2 + d3 * dLam3;
						n0.pos = n0.pos - impulseDir * ( w0 * invL0 );
						n1.pos = n1.pos + impulseDir * ( w1 * invL0 );

						if ( wq > 0.0f ) {
							// Exact angular update: d(c1)/d(theta_w) = -d2, d(c2)/d(theta_w) = +d1.
							const simd_float3 dThetaW = ( d2 * ( -dLam1 ) + d1 * dLam2 ) * wq;
							const simd_float4 dq =
								crem_detail::qMul( simd_float4{ dThetaW.x, dThetaW.y, dThetaW.z, 0.0f },
												   el.quat ) *
								0.5f;
							el.quat = crem_detail::qNorm( el.quat + dq );
						}
					}

					// 2b. Bend-Twist quaternion Darboux constraints (Kugelstadt & Schomer exact Jacobian).
					const float effBend = rod.bendStiffnessNm2 * hoseStiffBoost;
					const float effTwist = rod.twistStiffnessNm2 * hoseStiffBoost;
					if ( effBend > 0.0f || effTwist > 0.0f ) {
						for ( uint32_t k = 0u; k < rod.btCount; ++k ) {
							RodBendTwist& bt = rodBendTwists_[rod.btStart + k];
							if ( !bt.active ) {
								continue;
							}
							RodElement& e0 = rodElements_[bt.elemA];
							RodElement& e1 = rodElements_[bt.elemB];
							if ( ( e0.flags & kRodFlagSnapped ) != 0u ||
								 ( e1.flags & kRodFlagSnapped ) != 0u ) {
								bt.active = false;
								continue;
							}
							const float wq0 = e0.invInertia;
							const float wq1 = e1.invInertia;
							if ( wq0 + wq1 <= 0.0f ) {
								continue;
							}
							const float avgL = std::max( 1.0e-4f, 0.5f * ( e0.restLengthM + e1.restLengthM ) );
							const float invAvgL = 1.0f / avgL;
							const simd_float4 q0Rest = crem_detail::qMul( e0.quat, bt.restRelQuat );
							simd_float4 qErr = crem_detail::qMul( crem_detail::qConj( q0Rest ), e1.quat );
							const float phi = ( qErr.w < 0.0f ) ? -1.0f : 1.0f;
							if ( phi < 0.0f ) {
								qErr = simd_float4{ -qErr.x, -qErr.y, -qErr.z, -qErr.w };
							}
							const simd_float3 cBt =
								crem_detail::v3( qErr.x, qErr.y, qErr.z ) * ( 2.0f * invAvgL );

							const float Wbt = ( wq0 + wq1 ) * ( invAvgL * invAvgL );
							const float aTildeBend =
								( effBend > 1.0e-12f ) ? ( 1.0f / ( effBend * avgL * h2 ) ) : 1.0e18f;
							const float aTildeTwist =
								( effTwist > 1.0e-12f ) ? ( 1.0f / ( effTwist * avgL * h2 ) ) : 1.0e18f;

							const float dLx =
								( effBend > 1.0e-12f )
									? ( ( -cBt.x - aTildeBend * bt.lambda.x ) / ( Wbt + aTildeBend ) )
									: 0.0f;
							const float dLy =
								( effBend > 1.0e-12f )
									? ( ( -cBt.y - aTildeBend * bt.lambda.y ) / ( Wbt + aTildeBend ) )
									: 0.0f;
							const float dLz =
								( effTwist > 1.0e-12f )
									? ( ( -cBt.z - aTildeTwist * bt.lambda.z ) / ( Wbt + aTildeTwist ) )
									: 0.0f;
							bt.lambda = bt.lambda + crem_detail::v3( dLx, dLy, dLz );

							const simd_float4 dLamQ{ dLx, dLy, dLz, 0.0f };
							if ( wq0 > 0.0f ) {
								const simd_float4 grad0 = crem_detail::qMul(
									crem_detail::qMul( e1.quat, dLamQ ), crem_detail::qConj( bt.restRelQuat ) );
								e0.quat =
									crem_detail::qNorm( e0.quat - grad0 * ( phi * 0.5f * wq0 * invAvgL ) );
							}
							if ( wq1 > 0.0f ) {
								const simd_float4 grad1 = crem_detail::qMul( q0Rest, dLamQ );
								e1.quat =
									crem_detail::qNorm( e1.quat + grad1 * ( phi * 0.5f * wq1 * invAvgL ) );
							}
						}
					}

					// 2c. Pulley / obstacle wrap collision with Coulomb tangential friction.
					if ( !pulleys_.empty() ) {
						for ( const PulleyObstacle& obs : pulleys_ ) {
							if ( !obs.active ) {
								continue;
							}
							for ( uint32_t i = 0u; i < rod.nodeCount; ++i ) {
								RodNode& n = rodNodes_[rod.nodeStart + i];
								if ( n.invMass <= 0.0f ) {
									continue;
								}
								const float minR = obs.radiusM + n.radiusM;
								const simd_float3 rel = n.pos - obs.centerM;
								const float d2 = crem_detail::v3LenSq( rel );
								if ( d2 < minR * minR ) {
									const float d = std::sqrt( std::max( 1.0e-12f, d2 ) );
									const simd_float3 normal = ( d > 1.0e-6f )
																   ? ( rel * ( 1.0f / d ) )
																   : crem_detail::v3( 0.0f, 0.0f, 1.0f );
									n.pos = obs.centerM + normal * minR;
									if ( it + 1u == iters ) {
										const simd_float3 disp = n.pos - n.prevPos;
										const simd_float3 dispN = normal * crem_detail::v3Dot( disp, normal );
										const float slip = std::clamp( 1.0f - obs.frictionCoeff, 0.0f, 1.0f );
										n.pos = n.prevPos + dispN + ( disp - dispN ) * slip;
										const simd_float3 postRel = n.pos - obs.centerM;
										const float postD2 = crem_detail::v3LenSq( postRel );
										if ( postD2 < minR * minR ) {
											const simd_float3 postN = crem_detail::v3NormOr( postRel, normal );
											n.pos = obs.centerM + postN * minR;
										}
									}
									n.flags |= kRodFlagPulleyContact;
								}
							}
							// Segment midpoint pushout prevents chord penetration across pulley rims.
							for ( uint32_t e = 0u; e < rod.elemCount; ++e ) {
								const RodElement& el = rodElements_[rod.elemStart + e];
								if ( ( el.flags & kRodFlagSnapped ) != 0u ) {
									continue;
								}
								RodNode& n0 = rodNodes_[el.nodeA];
								RodNode& n1 = rodNodes_[el.nodeB];
								const float wSum = n0.invMass + n1.invMass;
								if ( wSum <= 0.0f ) {
									continue;
								}
								const simd_float3 ab = n1.pos - n0.pos;
								const float abLen2 = crem_detail::v3LenSq( ab );
								if ( abLen2 <= 1.0e-12f ) {
									continue;
								}
								const float t = std::clamp(
									crem_detail::v3Dot( obs.centerM - n0.pos, ab ) / abLen2, 0.0f, 1.0f );
								const simd_float3 closest = n0.pos + ab * t;
								const simd_float3 rel = closest - obs.centerM;
								const float minR = obs.radiusM + rod.radiusM;
								const float d2 = crem_detail::v3LenSq( rel );
								if ( d2 < minR * minR ) {
									const float d = std::sqrt( std::max( 1.0e-12f, d2 ) );
									const simd_float3 normal = ( d > 1.0e-6f )
																   ? ( rel * ( 1.0f / d ) )
																   : crem_detail::v3( 0.0f, 0.0f, 1.0f );
									const float pen = minR - d;
									const float invW = 1.0f / wSum;
									n0.pos = n0.pos + normal * ( pen * ( n0.invMass * invW ) );
									n1.pos = n1.pos + normal * ( pen * ( n1.invMass * invW ) );
								}
							}
						}
					}
				}
			}

			// 3. Velocity derivation, tension accounting & steel cable tensile snap-back recoil.
			for ( uint32_t rIdx = 0u; rIdx < rods_.size(); ++rIdx ) {
				RodRecord& rod = rods_[rIdx];
				for ( uint32_t i = 0u; i < rod.nodeCount; ++i ) {
					RodNode& n = rodNodes_[rod.nodeStart + i];
					if ( n.invMass > 0.0f ) {
						n.vel = ( n.pos - n.prevPos ) * invH;
					} else if ( !n.hasKinematicTarget ) {
						n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
					}
					n.tensionN = 0.0f;
				}
				for ( uint32_t e = 0u; e < rod.elemCount; ++e ) {
					RodElement& el = rodElements_[rod.elemStart + e];
					if ( el.invInertia > 0.0f ) {
						const simd_float4 dq = crem_detail::qMul( el.quat, crem_detail::qConj( el.prevQuat ) );
						const float sign = ( dq.w >= 0.0f ) ? 2.0f : -2.0f;
						el.angVel = crem_detail::v3( dq.x, dq.y, dq.z ) * ( sign * invH );
					} else if ( !el.hasKinematicTarget ) {
						el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
					}

					if ( ( el.flags & kRodFlagSnapped ) != 0u ) {
						el.tensionN = 0.0f;
						continue;
					}

					// Exact XPBD constraint force F = -lambda / (L0 * h^2): avoids 2-3x unconverged geometric
					// strain inflation in stiff Gauss-Seidel catenaries while matching EA*strain identically when taut.
					const float lamTension = std::max( 0.0f, -el.lambdaStretch / ( el.restLengthM * h2 ) );
					el.tensionN = lamTension;
					rodNodes_[el.nodeA].tensionN = std::max( rodNodes_[el.nodeA].tensionN, el.tensionN );
					rodNodes_[el.nodeB].tensionN = std::max( rodNodes_[el.nodeB].tensionN, el.tensionN );
					telemetry_.maxRodTensionN = std::max( telemetry_.maxRodTensionN, el.tensionN );

					if ( rod.ultimateTensileForceN > 0.0f && el.tensionN > rod.ultimateTensileForceN ) {
						el.flags = ( el.flags & ~kRodFlagActive ) | kRodFlagSnapped;
						rod.snapped = true;
						if ( e > 0u ) {
							rodBendTwists_[rod.btStart + e - 1u].active = false;
						}
						if ( e < rod.btCount ) {
							rodBendTwists_[rod.btStart + e].active = false;
						}
						// Stored elastic strain energy U = T^2 * L / (2 * E * A) converts to opposite recoil
						// impulses.
						RodNode& m0 = rodNodes_[el.nodeA];
						RodNode& m1 = rodNodes_[el.nodeB];
						const simd_float3 dir =
							crem_detail::v3NormOr( m1.pos - m0.pos, crem_detail::qDirector3( el.quat ) );
						const float storedEnergyJ =
							( el.tensionN * el.tensionN *
							  ( el.restLengthM * static_cast<float>( rod.elemCount ) ) ) /
							( 2.0f * rod.stretchStiffnessN );
						const float releaseEnergyJ = cfg_.cableRecoilEnergyFraction * storedEnergyJ;
						if ( m0.invMass > 0.0f ) {
							const float recoilV = std::sqrt( 2.0f * ( 0.5f * releaseEnergyJ ) * m0.invMass );
							m0.vel = m0.vel - dir * recoilV;
							telemetry_.maxCableRecoilSpeedMps =
								std::max( telemetry_.maxCableRecoilSpeedMps, crem_detail::v3Len( m0.vel ) );
						}
						if ( m1.invMass > 0.0f ) {
							const float recoilV = std::sqrt( 2.0f * ( 0.5f * releaseEnergyJ ) * m1.invMass );
							m1.vel = m1.vel + dir * recoilV;
							telemetry_.maxCableRecoilSpeedMps =
								std::max( telemetry_.maxCableRecoilSpeedMps, crem_detail::v3Len( m1.vel ) );
						}
					}
				}
			}
		}

		// Commit kinematic end-of-frame poses so the next frame starts smoothly from current poses.
		for ( RodNode& n : rodNodes_ ) {
			if ( n.hasKinematicTarget ) {
				n.pos = n.targetPos;
				n.prevPos = n.targetPos;
				n.stepStartPos = n.targetPos;
				n.vel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
				n.hasKinematicTarget = false;
			} else {
				n.stepStartPos = n.pos;
			}
		}
		for ( RodElement& el : rodElements_ ) {
			if ( el.hasKinematicTarget ) {
				el.quat = el.targetQuat;
				el.prevQuat = el.targetQuat;
				el.stepStartQuat = el.targetQuat;
				el.angVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
				el.hasKinematicTarget = false;
			} else {
				el.stepStartQuat = el.quat;
			}
		}

		uint32_t snappedTotal = 0u;
		for ( const RodElement& el : rodElements_ ) {
			if ( ( el.flags & kRodFlagSnapped ) != 0u ) {
				++snappedTotal;
			}
		}
		telemetry_.snappedElements = snappedTotal;
	}

	// ------------------------------------------------------------------------
	// Domain 2 Solver Implementation: Sparse Nodal Kirchhoff PCG + Wet Bridges + Paschen Arcs
	// ------------------------------------------------------------------------

	[[nodiscard]] float
	evaluateBranchConductanceS( const CircuitBranch& b,
								const engine::core::fields::PhysicalFieldBus* bus ) const noexcept {
		if ( b.linkedRodId != kInvalidFieldEntityId && b.linkedRodId < rods_.size() &&
			 rods_[b.linkedRodId].snapped ) {
			return 0.0f;
		}
		switch ( b.kind ) {
			case kCircuitElemSwitch:
				return b.switchClosed ? ( 1.0f / b.resistanceOhm ) : 0.0f;
			case kCircuitElemFuse:
				return ( b.fuseState == kFuseIntact ) ? ( 1.0f / b.resistanceOhm ) : 0.0f;
			case kCircuitElemResistor:
			case kCircuitElemWire:
			case kCircuitElemBattery:
			case kCircuitElemArcChannel:
				return 1.0f / b.resistanceOhm;
			case kCircuitElemWetSurfaceBridge: {
				const simd_float3 mid =
					( circuitNodes_[b.nodeA].worldPosM + circuitNodes_[b.nodeB].worldPosM ) * 0.5f;
				float sigmaSm = cfg_.dryInsulatorConductivitySm;
				float filmDepthM = 1.0e-4f;
				switch ( b.surfaceInsulation ) {
					case kSurfaceInsulationDryRubber:
					case kSurfaceInsulationDryWood:
						sigmaSm = cfg_.dryInsulatorConductivitySm;
						break;
					case kSurfaceInsulationWetStone:
						sigmaSm = cfg_.wetStoneConductivitySm;
						filmDepthM = 1.0e-3f;
						break;
					case kSurfaceInsulationSaltwaterPuddle:
						sigmaSm = cfg_.wetSaltwaterConductivitySm;
						filmDepthM = 3.0e-3f;
						break;
					case kSurfaceInsulationMetal:
						sigmaSm = 1.0e6f;
						filmDepthM = 2.0e-3f;
						break;
				}
				if ( bus != nullptr && bus->surfaceLiquid().hasProducers() ) {
					const auto surf = bus->surfaceLiquid().sampleSurfaceLiquid( mid );
					const float filmM = std::max( 0.0f, surf.filmThicknessMm ) * 1.0e-3f;
					const float sat = std::clamp( surf.poreSaturation01, 0.0f, 1.0f );
					const bool isDielectricOil =
						( surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesLampOil ||
						  surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesTarPitch ||
						  ( surf.surfaceFlags & engine::core::fields::kSurfFlagFlammableOil ) != 0u );
					if ( !isDielectricOil &&
						 ( filmM > 1.0e-6f || sat > 0.02f ||
						   ( surf.surfaceFlags & engine::core::fields::kSurfFlagStandingPuddle ) != 0u ) ) {
						float liquidSigma = cfg_.wetStoneConductivitySm;
						if ( surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesSaltBrine ) {
							liquidSigma = cfg_.wetSaltwaterConductivitySm;
						} else if ( surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesFreshWater ) {
							liquidSigma = cfg_.wetStoneConductivitySm * ( 0.35f + 0.65f * sat );
						}
						const float effDepth = std::max( filmM, sat * 0.8e-3f );
						sigmaSm = std::max( sigmaSm, liquidSigma );
						filmDepthM = std::max( filmDepthM, effDepth );
					}
				}
				const float areaM2 = b.surfaceWidthM * filmDepthM;
				return sigmaSm * ( areaM2 / b.surfaceLengthM );
			}
		}
		return 0.0f;
	}

	void stepElectricalNetwork( float dtSec, const engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		const uint32_t nNodes = static_cast<uint32_t>( circuitNodes_.size() );
		const uint32_t nBranches = static_cast<uint32_t>( circuitBranches_.size() );
		if ( nNodes == 0u ) {
			return;
		}

		// 1. Evaluate dynamic conductances (switches, fuses, snapped cables, wet puddles).
		constexpr double kGroundLeakS = 1.0e-12;
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			kirchhoffDiagG_[i] = circuitNodes_[i].isFixedVoltage ? 1.0 : kGroundLeakS;
			kirchhoffRhs_[i] = circuitNodes_[i].isFixedVoltage
								   ? static_cast<double>( circuitNodes_[i].fixedVoltageV )
								   : static_cast<double>( circuitNodes_[i].injectedCurrentA );
			kirchhoffSol_[i] = circuitNodes_[i].isFixedVoltage
								   ? static_cast<double>( circuitNodes_[i].fixedVoltageV )
								   : static_cast<double>( circuitNodes_[i].voltageV );
		}

		for ( uint32_t bi = 0u; bi < nBranches; ++bi ) {
			CircuitBranch& b = circuitBranches_[bi];
			const float gF = evaluateBranchConductanceS( b, bus );
			b.effectiveConductanceS = gF;
			if ( gF <= 0.0f ) {
				continue;
			}
			const double g = static_cast<double>( gF );
			const double emf = static_cast<double>( b.voltageSourceV );
			const uint32_t a = b.nodeA;
			const uint32_t c = b.nodeB;
			const bool fixA = circuitNodes_[a].isFixedVoltage;
			const bool fixC = circuitNodes_[c].isFixedVoltage;
			const double vA = static_cast<double>( circuitNodes_[a].fixedVoltageV );
			const double vC = static_cast<double>( circuitNodes_[c].fixedVoltageV );

			if ( !fixA ) {
				kirchhoffDiagG_[a] += g;
				kirchhoffRhs_[a] -= g * emf;
				if ( fixC ) {
					kirchhoffRhs_[a] += g * vC;
				}
			}
			if ( !fixC ) {
				kirchhoffDiagG_[c] += g;
				kirchhoffRhs_[c] += g * emf;
				if ( fixA ) {
					kirchhoffRhs_[c] += g * vA;
				}
			}
		}

		// 2. Matrix-free Jacobi-Preconditioned Conjugate Gradient on SPD G_ff * V_f = RHS_f (0 allocs!).
		auto applyG = [&]( const std::vector<double>& x, std::vector<double>& y ) noexcept {
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				y[i] = circuitNodes_[i].isFixedVoltage ? 0.0 : ( kGroundLeakS * x[i] );
			}
			for ( uint32_t bi = 0u; bi < nBranches; ++bi ) {
				const CircuitBranch& b = circuitBranches_[bi];
				if ( b.effectiveConductanceS <= 0.0f ) {
					continue;
				}
				const double g = static_cast<double>( b.effectiveConductanceS );
				const uint32_t a = b.nodeA;
				const uint32_t c = b.nodeB;
				const bool fixA = circuitNodes_[a].isFixedVoltage;
				const bool fixC = circuitNodes_[c].isFixedVoltage;
				const double xa = fixA ? 0.0 : x[a];
				const double xc = fixC ? 0.0 : x[c];
				const double diff = g * ( xa - xc );
				if ( !fixA ) {
					y[a] += diff;
				}
				if ( !fixC ) {
					y[c] -= diff;
				}
			}
		};

		applyG( kirchhoffSol_, kirchhoffAp_ );
		double rzOld = 0.0;
		double maxScaledRes = 0.0;
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			if ( circuitNodes_[i].isFixedVoltage ) {
				kirchhoffR_[i] = 0.0;
				kirchhoffZ_[i] = 0.0;
				kirchhoffP_[i] = 0.0;
				continue;
			}
			const double ri = kirchhoffRhs_[i] - kirchhoffAp_[i];
			const double invD = 1.0 / std::max( 1.0e-18, kirchhoffDiagG_[i] );
			kirchhoffR_[i] = ri;
			kirchhoffZ_[i] = ri * invD;
			kirchhoffP_[i] = kirchhoffZ_[i];
			rzOld += ri * kirchhoffZ_[i];
			maxScaledRes = std::max( maxScaledRes, std::fabs( kirchhoffZ_[i] ) );
		}

		const double tol = static_cast<double>( cfg_.kirchhoffResidualToleranceV );
		uint32_t iterUsed = 0u;
		for ( uint32_t iter = 0u; iter < cfg_.kirchhoffMaxIterations && maxScaledRes > tol; ++iter ) {
			applyG( kirchhoffP_, kirchhoffAp_ );
			double pAp = 0.0;
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				if ( !circuitNodes_[i].isFixedVoltage ) {
					pAp += kirchhoffP_[i] * kirchhoffAp_[i];
				}
			}
			if ( !std::isfinite( pAp ) || pAp <= 1.0e-30 ) {
				break;
			}
			const double alpha = rzOld / pAp;
			double rzNew = 0.0;
			maxScaledRes = 0.0;
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				if ( circuitNodes_[i].isFixedVoltage ) {
					continue;
				}
				kirchhoffSol_[i] += alpha * kirchhoffP_[i];
				kirchhoffR_[i] -= alpha * kirchhoffAp_[i];
				const double invD = 1.0 / std::max( 1.0e-18, kirchhoffDiagG_[i] );
				kirchhoffZ_[i] = kirchhoffR_[i] * invD;
				rzNew += kirchhoffR_[i] * kirchhoffZ_[i];
				maxScaledRes = std::max( maxScaledRes, std::fabs( kirchhoffZ_[i] ) );
			}
			++iterUsed;
			if ( !std::isfinite( rzNew ) || rzNew <= 1.0e-36 || rzOld <= 1.0e-36 ) {
				break;
			}
			const double beta = rzNew / rzOld;
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				if ( !circuitNodes_[i].isFixedVoltage ) {
					kirchhoffP_[i] = kirchhoffZ_[i] + beta * kirchhoffP_[i];
				}
			}
			rzOld = rzNew;
		}

		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			circuitNodes_[i].voltageV = circuitNodes_[i].isFixedVoltage
											? circuitNodes_[i].fixedVoltageV
											: static_cast<float>( crem_detail::finiteOr(
												  static_cast<float>( kirchhoffSol_[i] ), 0.0f ) );
		}
		telemetry_.kirchhoffIterations = iterUsed;
		telemetry_.kirchhoffMaxResidualV = static_cast<float>( maxScaledRes );

		// 3. Branch currents, Joule heating (I^2 * R), and thermal fuse tripping.
		uint32_t blownFuses = 0u;
		for ( uint32_t bi = 0u; bi < nBranches; ++bi ) {
			CircuitBranch& b = circuitBranches_[bi];
			if ( b.effectiveConductanceS <= 0.0f ) {
				b.currentA = 0.0f;
				b.powerW = 0.0f;
			} else {
				const float vA = circuitNodes_[b.nodeA].voltageV;
				const float vB = circuitNodes_[b.nodeB].voltageV;
				const float vDrop = ( vA + b.voltageSourceV ) - vB;
				b.currentA = b.effectiveConductanceS * vDrop;
				b.powerW = b.currentA * vDrop;
			}

			// Semi-implicit thermal ODE: C * dT/dt = P_joule - h_cool * (T - T_amb).
			const float invC = 1.0f / std::max( 1.0e-3f, b.heatCapacityJK );
			const float denom = 1.0f + dtSec * b.coolingWPerK * invC;
			b.temperatureK =
				( b.temperatureK + dtSec * invC * ( b.powerW + b.coolingWPerK * kAmbientTempKelvin ) ) / denom;

			if ( b.kind == kCircuitElemFuse ) {
				if ( b.fuseState == kFuseIntact &&
					 ( b.temperatureK >= b.fuseTripTempK ||
					   std::fabs( b.currentA ) >= 6.0f * b.fuseCurrentRatingA ) ) {
					b.fuseState = kFuseMelted;
				}
				if ( b.fuseState != kFuseIntact ) {
					++blownFuses;
				}
			}
		}
		telemetry_.blownFuses = blownFuses;

		// 4. Paschen / humid air-gap dielectric breakdown + stepped-leader arc path + thermal ignition.
		arcSegments_.clear();
		uint32_t activeArcs = 0u;
		float maxArcA = 0.0f;
		const uint32_t segCount = std::max( 2u, cfg_.arcSteppedLeaderSegments );
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			if ( !circuitNodes_[i].canArc ) {
				continue;
			}
			for ( uint32_t j = i + 1u; j < nNodes; ++j ) {
				if ( !circuitNodes_[j].canArc ) {
					continue;
				}
				const float dv = std::fabs( circuitNodes_[i].voltageV - circuitNodes_[j].voltageV );
				if ( dv < 100.0f ) {
					continue;
				}
				const simd_float3 posA = circuitNodes_[i].worldPosM;
				const simd_float3 posB = circuitNodes_[j].worldPosM;
				const float dist = crem_detail::v3Len( posB - posA );
				if ( dist <= 1.0e-4f || dist > 5.0f ) {
					continue;
				}
				const simd_float3 mid = ( posA + posB ) * 0.5f;
				const auto therm = sampleExternalThermal( bus, mid );
				const float eCrit = computeAirBreakdownFieldVPerM( dist, therm.relativeHumidity01 );
				const float eLocal = dv / dist;
				if ( eLocal <= eCrit ) {
					continue;
				}

				++activeArcs;
				const float arcCurrentA = dv / cfg_.arcChannelResistanceOhm;
				maxArcA = std::max( maxArcA, arcCurrentA );
				const float arcPowerW = dv * arcCurrentA;
				const float arcTempK = std::min( 25000.0f, 3500.0f + 0.35f * arcCurrentA );

				// Build deterministic stepped-leader polyline between high-V and low-V endpoints.
				const simd_float3 startPos =
					( circuitNodes_[i].voltageV >= circuitNodes_[j].voltageV ) ? posA : posB;
				const simd_float3 endPos =
					( circuitNodes_[i].voltageV >= circuitNodes_[j].voltageV ) ? posB : posA;
				const simd_float3 axis =
					crem_detail::v3NormOr( endPos - startPos, crem_detail::v3( 1.0f, 0.0f, 0.0f ) );
				const simd_float3 ref = ( std::fabs( axis.z ) < 0.9f ) ? crem_detail::v3( 0.0f, 0.0f, 1.0f )
																	   : crem_detail::v3( 1.0f, 0.0f, 0.0f );
				const simd_float3 ortho1 = crem_detail::v3NormOr( crem_detail::v3Cross( axis, ref ),
																  crem_detail::v3( 0.0f, 1.0f, 0.0f ) );
				const simd_float3 ortho2 = crem_detail::v3Cross( axis, ortho1 );

				simd_float3 prevPt = startPos;
				for ( uint32_t s = 1u; s <= segCount; ++s ) {
					const float frac = static_cast<float>( s ) / static_cast<float>( segCount );
					simd_float3 nextPt = startPos + ( endPos - startPos ) * frac;
					if ( s < segCount ) {
						const float env = 4.0f * frac * ( 1.0f - frac );
						const uint32_t seedBase =
							static_cast<uint32_t>( stepCounter_ ) * 7919u + i * 257u + j * 31u + s * 13u;
						const float j1 = crem_detail::hashUnitSigned( seedBase );
						const float j2 = crem_detail::hashUnitSigned( seedBase + 104729u );
						const float amp = 0.12f * dist * env;
						nextPt = nextPt + ortho1 * ( amp * j1 ) + ortho2 * ( amp * j2 );
					}
					if ( arcSegments_.size() < cfg_.maxArcSegments ) {
						ElectricalArcSegmentGpu seg{};
						seg.startX = prevPt.x;
						seg.startY = prevPt.y;
						seg.startZ = prevPt.z;
						seg.currentAmp = arcCurrentA;
						seg.endX = nextPt.x;
						seg.endY = nextPt.y;
						seg.endZ = nextPt.z;
						seg.temperatureK = arcTempK;
						arcSegments_.push_back( seg );
					}
					prevPt = nextPt;
				}

				// Thermal ignition coupling: deposit arc plasma energy into co-located combustion cells.
				if ( cfg_.enablePyrolysisFire && cfg_.arcThermalIgnitionGain > 0.0f ) {
					const float cellRad = std::max( cfg_.combustionCellSizeM, dist ) * 1.5f;
					const float cellRadSq = cellRad * cellRad;
					for ( CombustionCell& cell : combustionCells_ ) {
						if ( crem_detail::v3LenSq( cell.worldPosM - mid ) <= cellRadSq ) {
							cell.externalHeatW += arcPowerW * 0.02f * cfg_.arcThermalIgnitionGain;
							cell.temperatureK = std::max( cell.temperatureK, 820.0f );
						}
					}
				}
			}
		}
		telemetry_.activeArcCount = activeArcs;
		telemetry_.maxArcCurrentA = maxArcA;
	}

	// ------------------------------------------------------------------------
	// Domain 3 Solver Implementation: Magnetostatics, Ferromagnetism & Eddy Braking
	// ------------------------------------------------------------------------

	[[nodiscard]] static float evalCurieEnvelope( float temperatureK, float curieTempK ) noexcept {
		const float safeTc = std::max( 10.0f, curieTempK );
		if ( temperatureK >= safeTc ) {
			return 0.0f;
		}
		if ( safeTc > kAmbientTempKelvin + 1.0f ) {
			if ( temperatureK <= kAmbientTempKelvin ) {
				return 1.0f;
			}
			const float rT = temperatureK / safeTc;
			const float rAmb = kAmbientTempKelvin / safeTc;
			const float numer = std::max( 0.0f, 1.0f - rT * rT );
			const float denom = std::max( 1.0e-6f, 1.0f - rAmb * rAmb );
			return std::sqrt( std::clamp( numer / denom, 0.0f, 1.0f ) );
		}
		const float rT = std::max( 0.0f, temperatureK ) / safeTc;
		return std::sqrt( std::max( 0.0f, 1.0f - rT * rT ) );
	}

	[[nodiscard]] simd_float3 computeSourceDipoleMoment( const MagneticBody& mb ) const noexcept {
		if ( mb.kind == kMagKindSolenoid ) {
			const float currentA = ( mb.linkedCircuitBranchId != kInvalidFieldEntityId &&
									 mb.linkedCircuitBranchId < circuitBranches_.size() )
									   ? circuitBranches_[mb.linkedCircuitBranchId].currentA
									   : mb.solenoidCurrentA;
			const float areaM2 = kPi * mb.solenoidRadiusM * mb.solenoidRadiusM;
			return mb.solenoidAxisUnit * ( mb.solenoidTurns * currentA * areaM2 );
		}
		if ( mb.kind == kMagKindPermanentDipole ) {
			return mb.permanentMomentAm2 * evalCurieEnvelope( mb.temperatureK, mb.curieTempK );
		}
		return mb.effectiveMomentAm2;
	}

	[[nodiscard]] simd_float3 evalDipoleFieldT( simd_float3 srcPosM, simd_float3 momentAm2,
												simd_float3 queryPosM ) const noexcept {
		const simd_float3 rVec = queryPosM - srcPosM;
		const float rRaw = crem_detail::v3Len( rVec );
		const float r = std::max( cfg_.magneticMinSeparationM, rRaw );
		if ( rRaw <= 1.0e-7f ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		const simd_float3 rHat = rVec * ( 1.0f / rRaw );
		const float invR3 = 1.0f / ( r * r * r );
		const float mDotR = crem_detail::v3Dot( momentAm2, rHat );
		return ( rHat * ( 3.0f * mDotR ) - momentAm2 ) * ( kMu0OverFourPi * invR3 );
	}

	[[nodiscard]] simd_float3 evalSourceMagneticFieldT( const MagneticBody& src,
														simd_float3 queryPosM ) const noexcept {
		if ( src.kind == kMagKindConductiveEddy ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		const simd_float3 m = computeSourceDipoleMoment( src );
		if ( crem_detail::v3LenSq( m ) <= 1.0e-20f ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		if ( src.kind == kMagKindSolenoid ) {
			const simd_float3 rel = queryPosM - src.posM;
			const float axial = crem_detail::v3Dot( rel, src.solenoidAxisUnit );
			const simd_float3 radial = rel - src.solenoidAxisUnit * axial;
			if ( std::fabs( axial ) <= 0.5f * src.solenoidLengthM &&
				 crem_detail::v3Len( radial ) <= src.solenoidRadiusM ) {
				const float currentA = ( src.linkedCircuitBranchId != kInvalidFieldEntityId &&
										 src.linkedCircuitBranchId < circuitBranches_.size() )
										   ? circuitBranches_[src.linkedCircuitBranchId].currentA
										   : src.solenoidCurrentA;
				const float nPerM = src.solenoidTurns / std::max( 1.0e-3f, src.solenoidLengthM );
				return src.solenoidAxisUnit * ( kVacuumPermeabilityTmPerA * nPerM * currentA );
			}
		}
		return evalDipoleFieldT( src.posM, m, queryPosM );
	}

	// Exact analytical dipole-dipole force F_{1->2} = grad(m2 . B1).
	[[nodiscard]] simd_float3 evalDipoleDipoleForceN( simd_float3 pos1, simd_float3 m1, simd_float3 pos2,
													  simd_float3 m2 ) const noexcept {
		const simd_float3 rVec = pos2 - pos1;
		const float rRaw = crem_detail::v3Len( rVec );
		if ( rRaw <= 1.0e-7f ) {
			return crem_detail::v3( 0.0f, 0.0f, 0.0f );
		}
		const float r = std::max( cfg_.magneticMinSeparationM, rRaw );
		const simd_float3 rHat = rVec * ( 1.0f / rRaw );
		const float r2 = r * r;
		const float coeff = ( 3.0f * kMu0OverFourPi ) / ( r2 * r2 );
		const float rDotM1 = crem_detail::v3Dot( rHat, m1 );
		const float rDotM2 = crem_detail::v3Dot( rHat, m2 );
		const float m1DotM2 = crem_detail::v3Dot( m1, m2 );
		return ( m1 * rDotM2 + m2 * rDotM1 + rHat * ( m1DotM2 - 5.0f * rDotM1 * rDotM2 ) ) * coeff;
	}

	void stepMagnetostatics( float dtSec, const engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		const uint32_t n = static_cast<uint32_t>( magneticBodies_.size() );

		// Pass 1: Update live solenoid/permanent moments & read external thermal field for Curie check.
		for ( uint32_t i = 0u; i < n; ++i ) {
			MagneticBody& mb = magneticBodies_[i];
			if ( bus != nullptr && bus->thermalPhase().hasProducers() ) {
				const auto th = sampleExternalThermal( bus, mb.posM );
				if ( th.temperatureK > mb.temperatureK ) {
					mb.temperatureK = th.temperatureK;
				}
			}
			if ( mb.kind == kMagKindPermanentDipole || mb.kind == kMagKindSolenoid ) {
				mb.effectiveMomentAm2 = computeSourceDipoleMoment( mb );
			} else if ( mb.kind == kMagKindConductiveEddy ) {
				mb.effectiveMomentAm2 = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			}
		}

		// Pass 2: Evaluate external B-field & induced magnetization in ferromagnets (with Curie demag).
		for ( uint32_t i = 0u; i < n; ++i ) {
			MagneticBody& mb = magneticBodies_[i];
			simd_float3 bExt = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			for ( uint32_t j = 0u; j < n; ++j ) {
				if ( i == j ) {
					continue;
				}
				if ( magneticBodies_[j].kind == kMagKindPermanentDipole ||
					 magneticBodies_[j].kind == kMagKindSolenoid ) {
					bExt = bExt + evalSourceMagneticFieldT( magneticBodies_[j], mb.posM );
				}
			}
			mb.externalFieldT = bExt;

			if ( mb.kind == kMagKindFerromagnetic ) {
				const float curieEnv = evalCurieEnvelope( mb.temperatureK, mb.curieTempK );
				if ( curieEnv <= 1.0e-6f ) {
					// Above Curie temperature: ferromagnetic domains collapse to weak paramagnetism (~0).
					mb.effectiveMomentAm2 = crem_detail::v3( 0.0f, 0.0f, 0.0f );
				} else {
					const float bMag = crem_detail::v3Len( bExt );
					if ( bMag > 1.0e-12f ) {
						// Sphere demagnetizing factor N_d = 1/3 limits internal susceptibility cleanly.
						const float chiEff = mb.susceptibility / ( 1.0f + ( 1.0f / 3.0f ) * mb.susceptibility );
						const float mSatEff = mb.saturationMagAm * curieEnv;
						const float arg =
							( chiEff * bMag ) / std::max( 1.0e-12f, kVacuumPermeabilityTmPerA * mSatEff );
						const float magAm = mSatEff * std::tanh( arg );
						mb.effectiveMomentAm2 = bExt * ( ( mb.volumeM3 * magAm ) / bMag );
					} else {
						mb.effectiveMomentAm2 = crem_detail::v3( 0.0f, 0.0f, 0.0f );
					}
				}
			}
		}

		// Pass 3: Compute dipole-dipole force & torque + unconditionally stable eddy-current braking.
		for ( uint32_t i = 0u; i < n; ++i ) {
			MagneticBody& mb = magneticBodies_[i];
			simd_float3 totalF = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			simd_float3 totalTau = crem_detail::v3( 0.0f, 0.0f, 0.0f );

			if ( crem_detail::v3LenSq( mb.effectiveMomentAm2 ) > 1.0e-20f ) {
				for ( uint32_t j = 0u; j < n; ++j ) {
					if ( i == j ) {
						continue;
					}
					const MagneticBody& src = magneticBodies_[j];
					if ( crem_detail::v3LenSq( src.effectiveMomentAm2 ) <= 1.0e-20f ) {
						continue;
					}
					totalF = totalF + evalDipoleDipoleForceN( src.posM, src.effectiveMomentAm2, mb.posM,
															  mb.effectiveMomentAm2 );
				}
				totalTau = crem_detail::v3Cross( mb.effectiveMomentAm2, mb.externalFieldT );
			}

			// Eddy-current Lorentz braking: F_eddy = k * sigma * V * ((v x B) x B) = -k*sigma*V*|B|^2 * v_perp.
			const float bSq = crem_detail::v3LenSq( mb.externalFieldT );
			if ( mb.conductivitySm > 0.0f && bSq > 1.0e-18f && cfg_.eddyCurrentDragGain > 0.0f ) {
				const float bDotV = crem_detail::v3Dot( mb.externalFieldT, mb.velMps );
				const simd_float3 vParallel = mb.externalFieldT * ( bDotV / bSq );
				const simd_float3 vPerp = mb.velMps - vParallel;
				const float dragCoeff = cfg_.eddyCurrentDragGain * mb.conductivitySm * mb.volumeM3 * bSq;
				const simd_float3 fEddy = vPerp * ( -dragCoeff );
				totalF = totalF + fEddy;

				if ( mb.isDynamic ) {
					const float dampRate = dragCoeff / mb.massKg;
					const float decay = std::exp( -dampRate * dtSec );
					const simd_float3 newVPerp = vPerp * decay;
					const float keBefore = 0.5f * mb.massKg * crem_detail::v3LenSq( vPerp );
					const float keAfter = 0.5f * mb.massKg * crem_detail::v3LenSq( newVPerp );
					const float dissipatedJ = std::max( 0.0f, keBefore - keAfter );
					mb.temperatureK += dissipatedJ / mb.heatCapacityJK;
					const simd_float3 nonEddyF = totalF - fEddy;
					mb.velMps = vParallel + newVPerp + nonEddyF * ( dtSec / mb.massKg );
					mb.posM = mb.posM + mb.velMps * dtSec;
				}
			} else if ( mb.isDynamic ) {
				mb.velMps = mb.velMps + totalF * ( dtSec / mb.massKg );
				mb.posM = mb.posM + mb.velMps * dtSec;
			}

			mb.forceN = totalF;
			mb.torqueNm = totalTau;
		}
	}

	// ------------------------------------------------------------------------
	// Domain 4 Solver Implementation: Pyrolysis, Flaming, Smoldering, Flashover & Wind Spread
	// ------------------------------------------------------------------------

	void stepPyrolysisAndFire( float dtSec, const engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		const uint32_t nCells = static_cast<uint32_t>( combustionCells_.size() );
		if ( nCells == 0u ) {
			return;
		}

		const float cellSize = std::max( 0.05f, cfg_.combustionCellSizeM );
		const float cellAreaM2 = cellSize * cellSize;
		const float spreadRadius = cellSize * 4.5f;
		const float spreadRadiusSq = spreadRadius * spreadRadius;

		const bool hasWind = ( bus != nullptr && bus->velocityPressure().hasProducers() );
		const bool hasLiquid = ( bus != nullptr && bus->surfaceLiquid().hasProducers() );
		const bool hasExtTherm = ( bus != nullptr && bus->thermalPhase().hasProducers() );

		// Pass 1: Read bus wetness/oil deposits and clear pairwise heat-transfer buffer.
		for ( uint32_t i = 0u; i < nCells; ++i ) {
			CombustionCell& c = combustionCells_[i];
			combustionTransferHeatW_[i] = c.externalHeatW;
			c.externalHeatW = 0.0f;

			if ( hasLiquid ) {
				const auto surf = bus->surfaceLiquid().sampleSurfaceLiquid( c.worldPosM );
				const bool isOil =
					( surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesLampOil ||
					  surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesTarPitch ||
					  ( surf.surfaceFlags & engine::core::fields::kSurfFlagFlammableOil ) != 0u );
				if ( isOil && surf.filmThicknessMm > 0.01f ) {
					// Oil slick supplies hydrocarbon fuel mass (~820 kg/m^3).
					const float oilMassKg = 820.0f * ( surf.filmThicknessMm * 1.0e-3f ) * cellAreaM2;
					if ( c.fuelKind == kFuelKindNone ) {
						c.fuelKind = kFuelKindOilSlick;
					}
					c.fuelMassKg = std::max( c.fuelMassKg, oilMassKg );
				} else if ( surf.filmThicknessMm > 0.01f || surf.poreSaturation01 > 0.05f ) {
					c.waterFilmMm = std::max( c.waterFilmMm, surf.filmThicknessMm );
					c.wetness01 =
						std::max( c.wetness01, std::clamp( surf.poreSaturation01 + surf.filmThicknessMm * 0.2f,
														   0.0f, 1.0f ) );
				}
			}

			if ( hasExtTherm ) {
				const auto extTh = sampleExternalThermal( bus, c.worldPosM );
				if ( extTh.rainRateMmHr > 0.1f ) {
					const float rainAddMm = ( extTh.rainRateMmHr / 3600.0f ) * dtSec;
					c.waterFilmMm = std::min( 50.0f, c.waterFilmMm + rainAddMm );
					c.wetness01 = std::min( 1.0f, c.wetness01 + rainAddMm * 0.5f );
				}
			}
		}

		// Pass 2: Pairwise radiative & wind-driven convective heat transfer between cells.
		for ( uint32_t i = 0u; i < nCells; ++i ) {
			const CombustionCell& src = combustionCells_[i];
			if ( src.temperatureK <= kAmbientTempKelvin + 10.0f && src.heatReleaseRateW <= 1.0f ) {
				continue;
			}
			const auto srcKin = crem_detail::fuelKineticsFor( src.fuelKind );
			simd_float3 windVel = crem_detail::v3( 0.0f, 0.0f, 0.0f );
			if ( hasWind ) {
				const auto vp = bus->velocityPressure().sampleVelocityPressure( src.worldPosM );
				windVel = crem_detail::v3( vp.velX, vp.velY, vp.velZ );
			}
			const float windSpeed = crem_detail::v3Len( windVel );
			const simd_float3 windDir = ( windSpeed > 1.0e-4f ) ? ( windVel * ( 1.0f / windSpeed ) )
																: crem_detail::v3( 0.0f, 0.0f, 0.0f );

			for ( uint32_t j = 0u; j < nCells; ++j ) {
				if ( i == j ) {
					continue;
				}
				const CombustionCell& dst = combustionCells_[j];
				const simd_float3 dVec = dst.worldPosM - src.worldPosM;
				const float d2 = crem_detail::v3LenSq( dVec );
				if ( d2 > spreadRadiusSq || d2 <= 1.0e-8f ) {
					continue;
				}
				const float d = std::sqrt( d2 );
				const simd_float3 dirIJ = dVec * ( 1.0f / d );

				// Radiative view-factor heat transfer: F_ij * eps * sigma * (T_i^4 - T_j^4).
				if ( src.temperatureK > dst.temperatureK ) {
					const float tSrc2 = src.temperatureK * src.temperatureK;
					const float tDst2 = dst.temperatureK * dst.temperatureK;
					const float radFluxWm2 =
						srcKin.emissivity * kStefanBoltzmannWm2K4 * ( tSrc2 * tSrc2 - tDst2 * tDst2 );
					const float viewFactor = cellAreaM2 / ( 4.0f * kPi * d2 + cellAreaM2 );
					combustionTransferHeatW_[j] +=
						cfg_.radiativeSpreadFactor * viewFactor * radFluxWm2 * cellAreaM2;
				}

				// Wind-driven convective flame plume tilt (strong downwind spread, suppressed upwind).
				const float align = crem_detail::v3Dot( dirIJ, windDir );
				if ( align > 0.0f && windSpeed > 0.1f && src.heatReleaseRateW > 10.0f ) {
					const float plumeFactor =
						cfg_.windSpreadGain * align * align * ( windSpeed / ( 1.0f + d / cellSize ) );
					combustionTransferHeatW_[j] += 0.25f * src.heatReleaseRateW * std::min( 2.5f, plumeFactor );
				} else if ( src.heatReleaseRateW > 10.0f && d <= cellSize * 1.6f ) {
					// Upwind tilt suppresses natural buoyant entrainment on the windward side.
					const float upwindShield = 1.0f / ( 1.0f + 0.6f * windSpeed * std::max( 0.0f, -align ) );
					combustionTransferHeatW_[j] += 0.03f * upwindShield * src.heatReleaseRateW;
				}
			}
		}

		// Pass 3: Aggregate enclosed room hot-gas layers and check NFPA flashover thresholds.
		for ( uint32_t r = 1u; r < kMaxRooms; ++r ) {
			roomState_[r].totalHeatReleaseW = 0.0f;
			roomState_[r].cellCount = 0u;
		}
		for ( uint32_t i = 0u; i < nCells; ++i ) {
			const uint32_t r = combustionCells_[i].roomId;
			if ( r > 0u && r < kMaxRooms ) {
				roomState_[r].totalHeatReleaseW += combustionCells_[i].heatReleaseRateW;
				++roomState_[r].cellCount;
			}
		}
		for ( uint32_t r = 1u; r < kMaxRooms; ++r ) {
			RoomThermalState& rs = roomState_[r];
			if ( rs.cellCount == 0u ) {
				continue;
			}
			const float roomAreaM2 = static_cast<float>( rs.cellCount ) * cellAreaM2;
			// Enclosed air heat capacity for 2.4 m ceiling height: rho * cp * 2.4 * A ~= 2900 * A [J/K].
			const float roomGasCapJK = std::max( 1500.0f, roomAreaM2 * 2900.0f );
			const float tPrev = std::clamp( rs.upperGasTempK, kAmbientTempKelvin, 1600.0f );
			const float roomWallRadWPerK =
				0.85f * kStefanBoltzmannWm2K4 * ( 4.0f * roomAreaM2 ) * tPrev * tPrev * tPrev;
			const float roomLossWPerK = roomAreaM2 * 10.0f + roomWallRadWPerK;
			const float denom = 1.0f + dtSec * ( roomLossWPerK / roomGasCapJK );
			const float nextRoomT =
				( rs.upperGasTempK +
				  dtSec * ( ( 0.65f * rs.totalHeatReleaseW + roomLossWPerK * kAmbientTempKelvin ) /
							roomGasCapJK ) ) /
				denom;
			rs.upperGasTempK = std::clamp( crem_detail::finiteOr( nextRoomT, kAmbientTempKelvin ),
										   kAmbientTempKelvin, 1600.0f );
			const float t2 = rs.upperGasTempK * rs.upperGasTempK;
			const float ta2 = kAmbientTempKelvin * kAmbientTempKelvin;
			rs.radiantFloorFluxWm2 = 0.85f * kStefanBoltzmannWm2K4 * std::max( 0.0f, t2 * t2 - ta2 * ta2 );
			if ( rs.upperGasTempK >= cfg_.flashoverTempK ||
				 rs.radiantFloorFluxWm2 >= cfg_.flashoverHeatFluxWm2 ) {
				rs.flashoverActive = true;
			} else if ( rs.upperGasTempK < cfg_.flashoverTempK * 0.75f ) {
				rs.flashoverActive = false;
			}
		}

		// Pass 4: Cell-level pyrolysis, oxygen-limited flaming, smoldering, flashover feedback & suppression.
		uint32_t flamingCount = 0u;
		uint32_t flashoverCount = 0u;
		float peakT = kAmbientTempKelvin;
		float totalHrrW = 0.0f;

		for ( uint32_t i = 0u; i < nCells; ++i ) {
			CombustionCell& c = combustionCells_[i];
			const auto kin = crem_detail::fuelKineticsFor( c.fuelKind );
			const bool inFlashoverRoom =
				( c.roomId > 0u && c.roomId < kMaxRooms && roomState_[c.roomId].flashoverActive );

			float qInW = combustionTransferHeatW_[i];
			if ( c.roomId > 0u && c.roomId < kMaxRooms ) {
				const RoomThermalState& rs = roomState_[c.roomId];
				qInW += rs.radiantFloorFluxWm2 * cellAreaM2 * ( inFlashoverRoom ? 2.8f : 0.45f );
				if ( inFlashoverRoom && rs.upperGasTempK > c.temperatureK ) {
					qInW += cfg_.convectiveHeatTransferWm2K * 4.0f * cellAreaM2 *
							( rs.upperGasTempK - c.temperatureK );
				}
			}

			// 4a. Water/foam sensible & nucleate-boiling evaporative cooling (applied semi-implicitly in 4d).
			float hWaterSensibleWPerK = 0.0f;
			float hWaterBoilWPerK = 0.0f;
			if ( c.waterFilmMm > 1.0e-4f || c.wetness01 > 1.0e-3f ) {
				constexpr float kWaterSpecificHeatJPerKgK = 4186.0f;
				constexpr float kBoilingSpanK = kBoilingWaterKelvin - kAmbientTempKelvin;
				constexpr float kBoilingLatentFactor =
					kWaterLatentHeatJPerKg / ( kWaterSpecificHeatJPerKgK * kBoilingSpanK );
				const float oilWaterShield = ( c.fuelKind == kFuelKindOilSlick ) ? 0.35f : 1.0f;
				const float effWaterMm = std::max( c.waterFilmMm, c.wetness01 * 1.5f );
				hWaterSensibleWPerK =
					( cfg_.waterSuppressionCoolingWPerMm * effWaterMm * oilWaterShield ) / kBoilingSpanK;
				if ( c.temperatureK > kBoilingWaterKelvin ) {
					const float rawBoilWPerK = hWaterSensibleWPerK * kBoilingLatentFactor;
					const float availWaterKg =
						std::max( c.waterFilmMm, c.wetness01 * 0.5f ) * 1.0e-3f * 1000.0f * cellAreaM2;
					const float maxBoilPowerW = ( availWaterKg * kWaterLatentHeatJPerKg ) / dtSec;
					const float superheatK = std::max( 1.0f, c.temperatureK - kBoilingWaterKelvin );
					hWaterBoilWPerK = std::min( rawBoilWPerK, maxBoilPowerW / superheatK );
				}
			}

			// 4b. Solid pyrolysis above T_pyro -> volatile flammable gas + char.
			if ( c.fuelMassKg > 1.0e-5f && c.temperatureK >= kin.pyrolysisTempK ) {
				const float tempExcess = ( c.temperatureK - kin.pyrolysisTempK ) / 250.0f;
				const float moistureInhibit = std::max( 0.05f, 1.0f - 0.85f * c.wetness01 );
				const float pyroFrac =
					std::min( 0.5f, kin.pyrolysisRatePerS * std::min( 3.0f, 0.25f + tempExcess ) *
										moistureInhibit * dtSec );
				const float dmPyro = c.fuelMassKg * pyroFrac;
				c.fuelMassKg = std::max( 0.0f, c.fuelMassKg - dmPyro );
				c.volatileMassKg += dmPyro * ( 1.0f - kin.charYieldFrac );
				c.charMassKg += dmPyro * kin.charYieldFrac;
			}

			// 4c. Oxygen-limited flaming combustion & heterogeneous char smoldering.
			const float effectiveO2 = c.oxygenFrac01 * ( 1.0f - 0.92f * c.foamBlanket01 );
			float hrrW = 0.0f;

			if ( c.volatileMassKg > 1.0e-6f && ( c.temperatureK >= kin.ignitionTempK || inFlashoverRoom ) &&
				 effectiveO2 >= cfg_.minOxygenFlamingFrac && c.wetness01 < 0.80f ) {
				const float o2Factor =
					std::clamp( ( effectiveO2 - cfg_.minOxygenFlamingFrac ) /
									std::max( 0.01f, cfg_.ambientOxygenFrac - cfg_.minOxygenFlamingFrac ),
								0.0f, 1.0f );
				const float wetSuppression = std::max( 0.0f, 1.0f - 1.15f * c.wetness01 );
				const float burnFrac =
					std::min( 0.6f, kin.flameBurnRatePerS * o2Factor * wetSuppression * dtSec );
				const float dmBurn = c.volatileMassKg * burnFrac;
				c.volatileMassKg = std::max( 0.0f, c.volatileMassKg - dmBurn );
				hrrW += ( dmBurn * kin.heatOfCombustionJPerKg ) / dtSec;
				c.oxygenFrac01 = std::max( 0.0f, c.oxygenFrac01 - dmBurn * 0.45f );
			} else if ( c.charMassKg > 1.0e-5f && c.temperatureK >= 520.0f && effectiveO2 >= 0.04f &&
						c.wetness01 < 0.70f ) {
				const float smolderFrac =
					std::min( 0.25f, kin.smolderRatePerS * ( effectiveO2 / 0.21f ) * dtSec );
				const float dmSmolder = c.charMassKg * smolderFrac;
				c.charMassKg = std::max( 0.0f, c.charMassKg - dmSmolder );
				hrrW += ( dmSmolder * kin.heatOfCombustionJPerKg * 0.45f ) / dtSec;
				c.oxygenFrac01 = std::max( 0.0f, c.oxygenFrac01 - dmSmolder * 0.25f );
			}

			// Oxygen ventilation replenishment toward ambient.
			const float ventAlpha = 1.0f - std::exp( -c.ventilationRatePerS * dtSec );
			c.oxygenFrac01 += ( cfg_.ambientOxygenFrac - c.oxygenFrac01 ) * ventAlpha;

			// 4d. Active fuel-surface thermal balance (semi-implicit for unconditional stability).
			const float prevTempK = c.temperatureK;
			const float activeSurfaceMassKg = std::min( c.fuelMassKg + c.charMassKg, 0.6f ) + 0.25f;
			const float heatCapJK = activeSurfaceMassKg * kin.specificHeatJPerKgK;
			const float convLossWPerK = cfg_.convectiveHeatTransferWm2K * cellAreaM2;
			const float radLinWPerK = 4.0f * kin.emissivity * kStefanBoltzmannWm2K4 * cellAreaM2 *
									  std::min( c.temperatureK, 1800.0f ) *
									  std::min( c.temperatureK, 1800.0f ) *
									  std::min( c.temperatureK, 1800.0f ) * 0.25f;
			const float totalAmbLossWPerK = convLossWPerK + radLinWPerK + hWaterSensibleWPerK;
			// Fraction of flame heat retained in fuel bed / near-field cell vs buoyant plume.
			const float retainedFlameW = hrrW * ( inFlashoverRoom ? 0.55f : 0.32f );
			const float netHeatW = qInW + retainedFlameW;
			const float denom = 1.0f + dtSec * ( ( totalAmbLossWPerK + hWaterBoilWPerK ) / heatCapJK );
			const float nextT =
				( c.temperatureK + dtSec * ( ( netHeatW + totalAmbLossWPerK * kAmbientTempKelvin +
											   hWaterBoilWPerK * kBoilingWaterKelvin ) /
											 heatCapJK ) ) /
				denom;
			c.temperatureK = std::clamp( crem_detail::finiteOr( nextT, kAmbientTempKelvin ), 200.0f, 2200.0f );
			c.heatReleaseRateW = hrrW;

			if ( hWaterBoilWPerK > 0.0f ) {
				const float effSuperheatK =
					std::max( 0.0f, 0.5f * ( prevTempK + c.temperatureK ) - kBoilingWaterKelvin );
				const float qBoilActualW = hWaterBoilWPerK * effSuperheatK;
				const float evapMassKg = ( qBoilActualW * dtSec ) / kWaterLatentHeatJPerKg;
				const float evapMm = ( evapMassKg / ( 1000.0f * cellAreaM2 ) ) * 1000.0f;
				c.waterFilmMm = std::max( 0.0f, c.waterFilmMm - evapMm );
				if ( c.waterFilmMm <= 1.0e-4f ) {
					c.wetness01 = std::max( 0.0f, c.wetness01 - 0.15f * dtSec );
				}
			} else if ( c.temperatureK > 340.0f && ( c.waterFilmMm > 1.0e-4f || c.wetness01 > 1.0e-3f ) ) {
				const float qSensW =
					hWaterSensibleWPerK * std::max( 0.0f, c.temperatureK - kAmbientTempKelvin );
				const float evapMassKg = ( 0.15f * qSensW * dtSec ) / kWaterLatentHeatJPerKg;
				const float evapMm = ( evapMassKg / ( 1000.0f * cellAreaM2 ) ) * 1000.0f;
				c.waterFilmMm = std::max( 0.0f, c.waterFilmMm - evapMm );
				if ( c.waterFilmMm <= 1.0e-4f ) {
					c.wetness01 = std::max( 0.0f, c.wetness01 - 0.15f * dtSec );
				}
			}

			c.phase = crem_detail::classifyCombustionPhase( c.temperatureK, c.fuelMassKg, c.volatileMassKg,
															c.charMassKg, effectiveO2, c.wetness01, hrrW,
															inFlashoverRoom, kin, cfg_.minOxygenFlamingFrac );

			if ( c.phase == kCombustionFlaming ) {
				++flamingCount;
			} else if ( c.phase == kCombustionFlashover ) {
				++flashoverCount;
			}
			peakT = std::max( peakT, c.temperatureK );
			totalHrrW += hrrW;
		}

		telemetry_.activeFlamingCells = flamingCount;
		telemetry_.activeFlashoverCells = flashoverCount;
		telemetry_.peakCombustionTempK = peakT;
		telemetry_.totalHeatReleaseW = totalHrrW;
	}

	CosseratRopesAndElectromagnetismConfig cfg_{};
	bool initialized_{ false };
	uint64_t stepCounter_{ 0ull };
	StepTelemetry telemetry_{};

	// Domain 1 storage (pre-reserved once on initialize).
	std::vector<RodRecord> rods_{};
	std::vector<RodNode> rodNodes_{};
	std::vector<RodElement> rodElements_{};
	std::vector<RodBendTwist> rodBendTwists_{};
	std::vector<PulleyObstacle> pulleys_{};

	// Domain 2 storage + PCG scratch buffers (0 heap allocations in step()).
	std::vector<CircuitNode> circuitNodes_{};
	std::vector<CircuitBranch> circuitBranches_{};
	std::vector<ElectricalArcSegmentGpu> arcSegments_{};
	std::vector<double> kirchhoffDiagG_{};
	std::vector<double> kirchhoffRhs_{};
	std::vector<double> kirchhoffSol_{};
	std::vector<double> kirchhoffR_{};
	std::vector<double> kirchhoffZ_{};
	std::vector<double> kirchhoffP_{};
	std::vector<double> kirchhoffAp_{};

	// Domain 3 storage.
	std::vector<MagneticBody> magneticBodies_{};

	// Domain 4 storage.
	std::vector<CombustionCell> combustionCells_{};
	std::vector<float> combustionTransferHeatW_{};
	std::array<RoomThermalState, kMaxRooms> roomState_{};

	// Non-owning ThermalAndPhasePort producer registration + re-entrancy guard.
	engine::core::fields::PhysicalFieldBus* attachedBus_{ nullptr };
	engine::core::fields::ProducerHandle thermalProducerHandle_{ engine::core::fields::kInvalidProducerHandle };
	mutable bool samplingExternalThermal_{ false };
};

} // namespace engine::physics::fields
