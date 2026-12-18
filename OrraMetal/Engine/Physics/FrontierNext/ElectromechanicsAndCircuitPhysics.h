#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_H_INCLUDED

// ============================================================================
// OrraMetal Physics Wave C2 — Electromechanics & Circuit Physics
// POD ABI & Exact Analytical Physics Equations (Pure C++20, Zero Allocations)
//
// Physics Foundations:
//  1. Ferromagnetic Dipole Attraction (exact Griffiths dipole-dipole gradient
//     force + induced ferromagnetic susceptibility with Curie cutoff) &
//     Velocity-Proportional Lenz Eddy-Current Braking: F_eddy = -sigma * B^2 * V * v
//  2. Dielectric Breakdown & Shortest-Resistance Dijkstra/A* Arc Routing across
//     dry air, conductive armor, and wet/saline SurfaceLiquidField puddles once
//     local field E > E_breakdown, propagating Ohm's-law current & Joule heating
//  3. Coupled Mechanical & Fluid Power Transmissions:
//     - Hydraulic & pneumatic cylinders (Pascal P = F/A + bulk modulus / polytropic)
//     - Multi-stage gear trains with backlash deadzone & meshing efficiency
//     - Frictional clutches (static lock vs kinetic slip + thermal dissipation)
//     - One-way ratchets & multi-fall pulley blocks (exact AMA)
//  4. Exact Coupled Thevenin Power-Grid Voltage-Sag Solver outputting
//     busVoltageNorm in [0, 1] for downstream lighting brownout flicker
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>

namespace engine::physics::frontier {

inline constexpr float kEmPi = 3.14159265358979323846f;
inline constexpr float kEmTwoPi = 6.28318530717958647692f;
inline constexpr float kEmMu0 = 1.25663706212e-6f;
inline constexpr float kEmMu0OverFourPi = 1.0e-7f;
inline constexpr float kEmStdAtmPa = 101325.0f;
inline constexpr float kEmAmbientTempK = 293.15f;
inline constexpr float kEmWaterBoilTempK = 373.15f;
inline constexpr float kEmWaterLatentVaporJPerKg = 2.26e6f;
inline constexpr float kEmStefanBoltzmannWm2K4 = 5.670374419e-8f;
inline constexpr float kEmArcNodeSurfaceAreaM2 = 0.0625f; // 0.25 m x 0.25 m nodal thermal patch
inline constexpr float kEmMaxArcPlasmaTempK = 30000.0f;   // Atmospheric arc plasma dissociation ceiling (~30 kK)
inline constexpr float kEmOilBulkModulusPa = 1.5e9f;
inline constexpr float kEmAirGamma = 1.4f;

inline constexpr uint32_t kEmInvalidNode = 0xFFFFFFFFu;
inline constexpr uint32_t kEmMaxGearStages = 8u;

enum EmMagneticBodyFlags : uint32_t {
	kEmMagNone = 0u,
	kEmMagActive = 1u << 0u,
	kEmMagKinematic = 1u << 1u,
	kEmMagFerromagnetic = 1u << 2u,
	kEmMagEddyConductor = 1u << 3u,
};

enum EmMediumKind : uint32_t {
	kEmMediumDryAir = 0u,
	kEmMediumDryInsulator = 1u,
	kEmMediumWetFreshPuddle = 2u,
	kEmMediumWetSalinePuddle = 3u,
	kEmMediumConductiveArmor = 4u,
	kEmMediumMetalBus = 5u,
};

enum EmArcNodeFlags : uint32_t {
	kEmNodeNone = 0u,
	kEmNodeActive = 1u << 0u,
	kEmNodeSource = 1u << 1u,
	kEmNodeGround = 1u << 2u,
	kEmNodeArmor = 1u << 3u,
};

enum EmFluidMediumKind : uint32_t {
	kEmFluidHydraulicOil = 0u,
	kEmFluidPneumaticAir = 1u,
};

struct alignas( 16 ) EmMagneticBody {
	simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 velMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 permanentMomentAm2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 inducedMomentAm2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 lastFieldT = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 lastForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );

	float massKg = 1.0f;
	float volumeM3 = 0.001f;
	float susceptibility = 0.0f;
	float saturationMagAm = 1.7e6f; // Pure iron saturation ~1.7 MA/m
	float conductivitySm = 0.0f;
	float curieTempK = 1043.0f; // Iron Curie temperature
	float temperatureK = kEmAmbientTempK;
	float specificHeatJPerKgK = 450.0f;
	float eddyPowerW = 0.0f;
	uint32_t flags = kEmMagNone;
};
static_assert( std::is_trivially_copyable_v<EmMagneticBody> && std::is_standard_layout_v<EmMagneticBody> );

struct alignas( 16 ) EmArcNode {
	simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float potentialV = 0.0f;
	float wetnessFilmMm = 0.0f;
	float salinity01 = 0.0f;
	float temperatureK = kEmAmbientTempK;
	float heatCapacityJPerK = 120.0f;
	float lastOhmicHeatW = 0.0f;
	float lastCurrentA = 0.0f;
	uint32_t mediumKind = kEmMediumDryAir;
	uint32_t flags = kEmNodeNone;
};
static_assert( std::is_trivially_copyable_v<EmArcNode> && std::is_standard_layout_v<EmArcNode> );

struct alignas( 16 ) EmArcSegment {
	simd_float3 startM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 endM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	uint32_t nodeA = kEmInvalidNode;
	uint32_t nodeB = kEmInvalidNode;
	uint32_t mediumKind = kEmMediumDryAir;
	float lengthM = 0.0f;
	float resistanceOhm = 0.0f;
	float currentA = 0.0f;
	float ohmicHeatW = 0.0f;
	float electricFieldVPerM = 0.0f;
};
static_assert( std::is_trivially_copyable_v<EmArcSegment> && std::is_standard_layout_v<EmArcSegment> );

struct EmArcRoutingResult {
	bool breakdownOccurred = false;
	bool routedThroughSalinePuddle = false;
	bool routedThroughArmor = false;
	uint32_t sourceNode = kEmInvalidNode;
	uint32_t sinkNode = kEmInvalidNode;
	uint32_t segmentCount = 0u;
	float totalResistanceOhm = 0.0f;
	float totalCurrentA = 0.0f;
	float totalOhmicPowerW = 0.0f;
	float peakElectricFieldVPerM = 0.0f;
};

struct EmFluidCylinder {
	float pistonAreaM2 = 0.005f;
	float strokeLengthM = 0.5f;
	float positionM = 0.1f;
	float velocityMps = 0.0f;
	float deadVolumeM3 = 0.0005f;
	float bulkModulusPa = kEmOilBulkModulusPa;
	float gasGamma = kEmAirGamma;
	float pressurePa = kEmStdAtmPa;
	float ambientPressurePa = kEmStdAtmPa;
	float sealFrictionN = 25.0f;
	float leakageCoeffM3PerPaS = 1.0e-12f;
	float lastOutputForceN = 0.0f;
	uint32_t mediumKind = kEmFluidHydraulicOil;
};

struct EmHydraulicPairResult {
	float fluidPressurePa = 0.0f;
	float slaveForceN = 0.0f;
	float mechanicalAdvantage = 1.0f;
	float slaveDisplacementM = 0.0f;
};

struct EmGearStage {
	uint32_t inputTeeth = 20u;
	uint32_t outputTeeth = 60u;
	float efficiency = 0.96f;
	float backlashRad = 0.01f;
	float meshStiffnessNmPerRad = 5000.0f;
	float inputAngleRad = 0.0f;
	float outputAngleRad = 0.0f;
	float transmittedTorqueNm = 0.0f;
	bool inBacklashDeadzone = false;
};

struct EmGearTrainResult {
	float totalRatio = 1.0f;
	float totalEfficiency = 1.0f;
	float outputTorqueNm = 0.0f;
	float outputOmegaRadPerS = 0.0f;
	bool anyInDeadzone = false;
};

struct EmFrictionClutch {
	float engagement01 = 0.0f;
	float clampForceN = 2000.0f;
	float meanRadiusM = 0.12f;
	float muStatic = 0.42f;
	float muKinetic = 0.35f;
	float plateCount = 2.0f;
	float omegaInRadPerS = 0.0f;
	float omegaOutRadPerS = 0.0f;
	float outputInertiaKgM2 = 0.5f;
	float temperatureK = kEmAmbientTempK;
	float heatCapacityJPerK = 800.0f;
	float transmittedTorqueNm = 0.0f;
	float slipPowerW = 0.0f;
	bool locked = false;
};

struct EmRatchet {
	uint32_t toothCount = 24u;
	int32_t freeDirection = 1; // +1 = freewheels for positive omega/torque, locks on negative
	float angleRad = 0.0f;
	float pawlDragNm = 0.5f;
	float maxPawlTorqueNm = 2000.0f;
	float reactionTorqueNm = 0.0f;
	bool locked = false;
	bool pawlSheared = false;
};

struct EmPulleyBlock {
	uint32_t supportingFalls = 4u;
	float sheaveEfficiency = 0.96f;
};

struct EmPulleyResult {
	float idealMechanicalAdvantage = 1.0f;
	float actualMechanicalAdvantage = 1.0f;
	float requiredPullForceN = 0.0f;
	float requiredPullDistanceM = 0.0f;
	float efficiency = 1.0f;
};

struct EmGridLoad {
	float resistanceOhm = 0.0f;  // > 0 if resistive branch active
	float constantPowerW = 0.0f; // > 0 if constant-power / motor load active
	bool active = false;
};

struct EmPowerGridState {
	float nominalVoltageV = 240.0f;
	float sourceImpedanceOhm = 0.5f;
	float breakerCurrentA = 400.0f;
	float brownoutThresholdNorm = 0.85f;

	float busVoltageV = 240.0f;
	float busVoltageNorm = 1.0f;
	float totalCurrentA = 0.0f;
	float totalPowerW = 0.0f;
	bool brownoutActive = false;
	bool breakerTripped = false;
};

namespace em_detail {

// Exact magnetic dipole field B(r) [Tesla] of moment m at displacement r = queryPos - srcPos.
[[nodiscard]] inline simd_float3 computeDipoleFieldT( simd_float3 srcPosM, simd_float3 momentAm2,
													  simd_float3 queryPosM, float minSepM ) noexcept {
	const simd_float3 delta = queryPosM - srcPosM;
	const float r2Raw = simd_dot( delta, delta );
	const float rMin = std::max( 1.0e-3f, minSepM );
	const float r2 = std::max( r2Raw, rMin * rMin );
	const float r = std::sqrt( r2 );
	const simd_float3 rHat = ( r2Raw > 1.0e-12f ) ? ( delta / std::sqrt( r2Raw ) ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
	const float mDotR = simd_dot( momentAm2, rHat );
	const float invR3 = 1.0f / ( r2 * r );
	return ( kEmMu0OverFourPi * invR3 ) * ( ( 3.0f * mDotR ) * rHat - momentAm2 );
}

// Exact dipole-dipole force F_AB [N] exerted ON dipole B (posB, mB) BY dipole A (posA, mA).
// Derived from F = grad(mB . B_A): attractive when head-to-tail aligned, repulsive side-by-side.
[[nodiscard]] inline simd_float3 computeDipoleDipoleForceN( simd_float3 posA, simd_float3 mA,
															simd_float3 posB, simd_float3 mB,
															float minSepM ) noexcept {
	const simd_float3 delta = posB - posA;
	const float r2Raw = simd_dot( delta, delta );
	if ( r2Raw < 1.0e-12f ) {
		return simd_make_float3( 0.0f, 0.0f, 0.0f );
	}
	const float rMin = std::max( 1.0e-3f, minSepM );
	const float r2 = std::max( r2Raw, rMin * rMin );
	const float rRaw = std::sqrt( r2Raw );
	const simd_float3 rHat = delta / rRaw;
	const float invR4 = 1.0f / ( r2 * r2 );

	const float rDotA = simd_dot( rHat, mA );
	const float rDotB = simd_dot( rHat, mB );
	const float aDotB = simd_dot( mA, mB );

	const simd_float3 bracket =
		rDotB * mA + rDotA * mB + ( aDotB - 5.0f * rDotA * rDotB ) * rHat;
	return ( 3.0f * kEmMu0OverFourPi * invR4 ) * bracket;
}

// Exact Lenz eddy-current braking force: F_eddy = -eddyGain * sigma * |B|^2 * V * v_rel.
[[nodiscard]] inline simd_float3 computeLenzEddyBrakingForceN( simd_float3 velRelMps, simd_float3 fieldT,
															   float conductivitySm, float volumeM3,
															   float eddyGain = 1.0f ) noexcept {
	if ( conductivitySm <= 0.0f || volumeM3 <= 0.0f || eddyGain <= 0.0f ) {
		return simd_make_float3( 0.0f, 0.0f, 0.0f );
	}
	const float bSq = simd_dot( fieldT, fieldT );
	const float coeff = eddyGain * conductivitySm * bSq * volumeM3;
	return -coeff * velRelMps;
}

// Curie-Weiss ferromagnetic susceptibility retention factor in [0, 1].
[[nodiscard]] inline float curieRetention01( float tempK, float curieTempK ) noexcept {
	if ( curieTempK <= 1.0f || tempK >= curieTempK ) {
		return 0.0f;
	}
	const float ratio = std::clamp( tempK / curieTempK, 0.0f, 1.0f );
	return std::clamp( 1.0f - ratio * ratio, 0.0f, 1.0f );
}

} // namespace em_detail

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_H_INCLUDED
