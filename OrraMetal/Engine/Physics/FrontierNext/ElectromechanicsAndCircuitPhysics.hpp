#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_HPP_INCLUDED

// Host C++20 Strict Config Schema & Zero-Allocation Solvers for:
//  - Ferromagnetic Dipole Attraction & Lenz Eddy-Current Braking
//  - Dielectric Breakdown & Dijkstra/A* Wet-Puddle/Armor Arc Routing (with SurfaceLiquidField bridge)
//  - Hydraulic/Pneumatic Cylinders, Multi-Stage Gear Trains, Friction Clutches, Ratchets & Pulleys
//  - Exact Coupled Power-Grid Load / Voltage-Sag Brownout Solver

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

struct ElectromechanicsAndCircuitPhysicsConfig {
	bool enabled = true;
	uint32_t maxMagneticBodies = 128u;
	uint32_t maxArcNodes = 256u;
	uint32_t maxGridLoads = 128u;

	float magneticMinSeparationM = 0.02f;
	float eddyBrakingGain = 1.0f;

	float airBreakdownVPerM = 3.0e6f;
	float freshWetBreakdownVPerM = 1.5e5f;
	float salineWetBreakdownVPerM = 2.0e4f;
	float armorBreakdownVPerM = 1.0e3f;

	float airArcResistivityOhmPerM = 4000.0f;
	float freshWetConductivitySm = 0.05f;
	float salineWetConductivitySm = 5.0f;
	float armorConductivitySm = 1.0e5f;
	float arcSourceResistanceOhm = 2.0f;
	float maxArcSpanM = 4.0f;

	float defaultGridNominalVoltageV = 240.0f;
	float defaultGridSourceImpedanceOhm = 0.5f;
	float defaultGridBreakerCurrentA = 400.0f;
	float defaultBrownoutThresholdNorm = 0.85f;
	float hydraulicSubstepsPerStep = 8.0f;

	[[nodiscard]] bool operator==( const ElectromechanicsAndCircuitPhysicsConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return magneticMinSeparationM >= 1.0e-4f && eddyBrakingGain >= 0.0f &&
			   airBreakdownVPerM > freshWetBreakdownVPerM &&
			   freshWetBreakdownVPerM > salineWetBreakdownVPerM && salineWetBreakdownVPerM > 0.0f &&
			   salineWetConductivitySm > freshWetConductivitySm && arcSourceResistanceOhm > 0.0f &&
			   maxArcSpanM > 0.05f && defaultGridNominalVoltageV > 1.0f &&
			   defaultGridSourceImpedanceOhm >= 0.0f && defaultBrownoutThresholdNorm > 0.1f &&
			   defaultBrownoutThresholdNorm < 1.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<ElectromechanicsAndCircuitPhysicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ElectromechanicsAndCircuitPhysicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxMagneticBodies = r.requireUint( "max_magnetic_bodies", 1u, 4096u );
		c.maxArcNodes = r.requireUint( "max_arc_nodes", 2u, 4096u );
		c.maxGridLoads = r.requireUint( "max_grid_loads", 1u, 4096u );

		c.magneticMinSeparationM = r.requireFloat( "magnetic_min_separation_m", 1.0e-4f, 1.0f );
		c.eddyBrakingGain = r.requireFloat( "eddy_braking_gain", 0.0f, 100.0f );

		c.airBreakdownVPerM = r.requireFloat( "air_breakdown_v_per_m", 1.0e5f, 1.0e7f );
		c.freshWetBreakdownVPerM = r.requireFloat( "fresh_wet_breakdown_v_per_m", 1.0e3f, 2.0e6f );
		c.salineWetBreakdownVPerM = r.requireFloat( "saline_wet_breakdown_v_per_m", 1.0e2f, 5.0e5f );
		c.armorBreakdownVPerM = r.requireFloat( "armor_breakdown_v_per_m", 10.0f, 1.0e5f );

		c.airArcResistivityOhmPerM = r.requireFloat( "air_arc_resistivity_ohm_per_m", 10.0f, 1.0e6f );
		c.freshWetConductivitySm = r.requireFloat( "fresh_wet_conductivity_sm", 1.0e-4f, 10.0f );
		c.salineWetConductivitySm = r.requireFloat( "saline_wet_conductivity_sm", 0.1f, 200.0f );
		c.armorConductivitySm = r.requireFloat( "armor_conductivity_sm", 100.0f, 1.0e8f );
		c.arcSourceResistanceOhm = r.requireFloat( "arc_source_resistance_ohm", 0.01f, 1000.0f );
		c.maxArcSpanM = r.requireFloat( "max_arc_span_m", 0.1f, 100.0f );

		c.defaultGridNominalVoltageV = r.requireFloat( "default_grid_nominal_voltage_v", 12.0f, 50000.0f );
		c.defaultGridSourceImpedanceOhm =
			r.requireFloat( "default_grid_source_impedance_ohm", 0.0f, 100.0f );
		c.defaultGridBreakerCurrentA = r.requireFloat( "default_grid_breaker_current_a", 1.0f, 1.0e5f );
		c.defaultBrownoutThresholdNorm = r.requireFloat( "default_brownout_threshold_norm", 0.2f, 0.99f );
		c.hydraulicSubstepsPerStep = r.requireFloat( "hydraulic_substeps_per_step", 1.0f, 64.0f );

		if ( r.ok() && !c.isValid() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "saline_wet_breakdown_v_per_m",
					"Dielectric breakdown thresholds and conductivities violate physical ordering" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ElectromechanicsAndCircuitPhysicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ElectromechanicsAndCircuitPhysicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ElectromechanicsAndCircuitPhysicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ElectromechanicsAndCircuitPhysicsConfig>(
			"Physics/FrontierNext/ElectromechanicsAndCircuitPhysics" );
	}
};

// Bridges SurfaceLiquidField / PhysicalFieldBus SurfaceLiquidSample directly onto an electrical arc node.
inline void applySurfaceLiquidSampleToNode( EmArcNode& node,
											const engine::core::fields::SurfaceLiquidSample& sample ) noexcept {
	node.wetnessFilmMm = std::max( 0.0f, sample.filmThicknessMm );
	const bool isWet = ( sample.filmThicknessMm > 0.05f ) ||
					   ( ( sample.surfaceFlags & engine::core::fields::kSurfFlagStandingPuddle ) != 0u );
	if ( !isWet ) {
		return;
	}
	if ( sample.primarySpeciesId == engine::core::fields::kLiquidSpeciesSaltBrine ) {
		node.salinity01 = 1.0f;
		if ( node.mediumKind != kEmMediumConductiveArmor && node.mediumKind != kEmMediumMetalBus ) {
			node.mediumKind = kEmMediumWetSalinePuddle;
		}
	} else if ( sample.primarySpeciesId == engine::core::fields::kLiquidSpeciesArterialBlood ||
				sample.primarySpeciesId == engine::core::fields::kLiquidSpeciesVenousBlood ||
				sample.primarySpeciesId == engine::core::fields::kLiquidSpeciesAcidCorrosive ) {
		node.salinity01 = 0.65f;
		if ( node.mediumKind != kEmMediumConductiveArmor && node.mediumKind != kEmMediumMetalBus ) {
			node.mediumKind = kEmMediumWetSalinePuddle;
		}
	} else if ( sample.primarySpeciesId == engine::core::fields::kLiquidSpeciesFreshWater ) {
		node.salinity01 = 0.05f;
		if ( node.mediumKind != kEmMediumConductiveArmor && node.mediumKind != kEmMediumMetalBus ) {
			node.mediumKind = kEmMediumWetFreshPuddle;
		}
	}
}

// ============================================================================
// Pure Mechanical & Fluid Transmission Solvers (Zero Allocations)
// ============================================================================

inline void stepFluidCylinder( EmFluidCylinder& cyl, float inflowM3PerS, float externalLoadN,
							   float pistonMassKg, float dtS, uint32_t substeps = 8u ) noexcept {
	if ( dtS <= 0.0f || cyl.pistonAreaM2 <= 1.0e-6f ) {
		return;
	}
	const uint32_t nSub = std::max<uint32_t>( 1u, substeps );
	const float h = dtS / float( nSub );
	const float invMass = 1.0f / std::max( 0.05f, pistonMassKg );

	for ( uint32_t s = 0u; s < nSub; ++s ) {
		const float vol = std::max( 1.0e-6f, cyl.deadVolumeM3 + cyl.pistonAreaM2 * cyl.positionM );
		const float effBulk = ( cyl.mediumKind == kEmFluidPneumaticAir )
								  ? std::max( 1.0e4f, cyl.gasGamma * cyl.pressurePa )
								  : std::max( 1.0e6f, cyl.bulkModulusPa );
		const float leak = cyl.leakageCoeffM3PerPaS * ( cyl.pressurePa - cyl.ambientPressurePa );
		const float dVolFlow = inflowM3PerS - cyl.pistonAreaM2 * cyl.velocityMps - leak;
		const float dP = ( effBulk / vol ) * dVolFlow * h;
		cyl.pressurePa = std::clamp( cyl.pressurePa + dP, 1000.0f, 2.0e8f );

		const float rawForceN = ( cyl.pressurePa - cyl.ambientPressurePa ) * cyl.pistonAreaM2;
		float frictionN = 0.0f;
		if ( std::fabs( cyl.velocityMps ) > 1.0e-4f ) {
			frictionN = ( cyl.velocityMps > 0.0f ? 1.0f : -1.0f ) * cyl.sealFrictionN;
		} else {
			const float netNoFric = rawForceN - externalLoadN;
			frictionN = std::clamp( netNoFric, -cyl.sealFrictionN, cyl.sealFrictionN );
		}
		cyl.lastOutputForceN = rawForceN - frictionN;
		const float accel = ( cyl.lastOutputForceN - externalLoadN ) * invMass;
		cyl.velocityMps += accel * h;
		cyl.positionM += cyl.velocityMps * h;
		if ( cyl.positionM < 0.0f ) {
			cyl.positionM = 0.0f;
			if ( cyl.velocityMps < 0.0f ) {
				cyl.velocityMps = 0.0f;
			}
		} else if ( cyl.positionM > cyl.strokeLengthM ) {
			cyl.positionM = cyl.strokeLengthM;
			if ( cyl.velocityMps > 0.0f ) {
				cyl.velocityMps = 0.0f;
			}
		}
	}
}

// Pascal's law hydraulic master/slave force multiplication: P = F_in / A_master, F_slave = eta * P * A_slave.
[[nodiscard]] inline EmHydraulicPairResult
evaluateHydraulicCoupledPair( float masterAreaM2, float slaveAreaM2, float inputForceN,
							  float masterDisplacementM, float efficiency = 0.96f ) noexcept {
	EmHydraulicPairResult out{};
	const float a1 = std::max( 1.0e-6f, masterAreaM2 );
	const float a2 = std::max( 1.0e-6f, slaveAreaM2 );
	const float eta = std::clamp( efficiency, 0.0f, 1.0f );
	out.fluidPressurePa = inputForceN / a1;
	out.mechanicalAdvantage = a2 / a1;
	out.slaveForceN = eta * out.fluidPressurePa * a2;
	out.slaveDisplacementM = masterDisplacementM * ( a1 / a2 );
	return out;
}

// Multi-stage gear train with backlash deadzone & per-stage meshing efficiency.
[[nodiscard]] inline EmGearTrainResult evaluateGearTrain( std::span<EmGearStage> stages,
														  float inputTorqueNm, float inputOmegaRadPerS,
														  float dtS ) noexcept {
	EmGearTrainResult res{};
	float curTorque = inputTorqueNm;
	float curOmega = inputOmegaRadPerS;
	res.totalRatio = 1.0f;
	res.totalEfficiency = 1.0f;

	for ( auto& st : stages ) {
		const float zIn = float( std::max<uint32_t>( 1u, st.inputTeeth ) );
		const float zOut = float( std::max<uint32_t>( 1u, st.outputTeeth ) );
		const float ratio = zOut / zIn;
		const float eta = std::clamp( st.efficiency, 0.05f, 1.0f );
		res.totalRatio *= ratio;
		res.totalEfficiency *= eta;

		st.inputAngleRad += curOmega * dtS;
		const float targetOutAngle = st.inputAngleRad / ratio;
		const float angleErr = targetOutAngle - st.outputAngleRad;
		const float halfDead = 0.5f * std::max( 0.0f, st.backlashRad );

		if ( std::fabs( angleErr ) <= halfDead ) {
			st.inBacklashDeadzone = true;
			st.transmittedTorqueNm = 0.0f;
			res.anyInDeadzone = true;
			curTorque = 0.0f;
			curOmega = 0.0f;
		} else {
			st.inBacklashDeadzone = false;
			const float sign = ( angleErr > 0.0f ) ? 1.0f : -1.0f;
			const float engagedErr = angleErr - sign * halfDead;
			const float steadyTorque = curTorque * ratio * eta;
			const float meshTorque = st.meshStiffnessNmPerRad * engagedErr;
			// When driving against load or advancing in steady rotation, engage smoothly across deadzone.
			st.transmittedTorqueNm = ( std::fabs( steadyTorque ) > 0.0f ) ? steadyTorque : meshTorque;
			st.outputAngleRad = targetOutAngle - sign * halfDead;
			curTorque = st.transmittedTorqueNm;
			curOmega = curOmega / ratio;
		}
	}
	res.outputTorqueNm = curTorque;
	res.outputOmegaRadPerS = curOmega;
	return res;
}

// Frictional clutch: transitions seamlessly between slipping (kinetic friction + heat) and locked.
inline void stepFrictionClutch( EmFrictionClutch& cl, float inputTorqueNm, float loadTorqueNm,
								float dtS ) noexcept {
	const float u = std::clamp( cl.engagement01, 0.0f, 1.0f );
	const float maxStaticNm =
		u * std::max( 1.0f, cl.plateCount ) * cl.muStatic * std::max( 0.0f, cl.clampForceN ) *
		std::max( 1.0e-3f, cl.meanRadiusM );
	const float maxKineticNm =
		u * std::max( 1.0f, cl.plateCount ) * cl.muKinetic * std::max( 0.0f, cl.clampForceN ) *
		std::max( 1.0e-3f, cl.meanRadiusM );

	const float slip = cl.omegaInRadPerS - cl.omegaOutRadPerS;
	const float invI = 1.0f / std::max( 1.0e-4f, cl.outputInertiaKgM2 );

	if ( u <= 1.0e-5f ) {
		cl.locked = false;
		cl.transmittedTorqueNm = 0.0f;
		cl.slipPowerW = 0.0f;
		cl.omegaOutRadPerS -= loadTorqueNm * invI * dtS;
		return;
	}

	const float neededToMatchNm = ( slip / std::max( 1.0e-5f, dtS ) ) * cl.outputInertiaKgM2 + loadTorqueNm;
	if ( std::fabs( slip ) < 1.0e-2f && std::fabs( inputTorqueNm ) <= maxStaticNm &&
		 std::fabs( loadTorqueNm ) <= maxStaticNm ) {
		cl.locked = true;
		cl.transmittedTorqueNm = std::clamp( inputTorqueNm, -maxStaticNm, maxStaticNm );
		cl.omegaOutRadPerS = cl.omegaInRadPerS;
		cl.slipPowerW = 0.0f;
		return;
	}

	if ( std::fabs( neededToMatchNm ) <= maxStaticNm ) {
		cl.locked = true;
		cl.transmittedTorqueNm = neededToMatchNm;
		cl.omegaOutRadPerS = cl.omegaInRadPerS;
		cl.slipPowerW = 0.5f * std::fabs( neededToMatchNm * slip );
	} else {
		cl.locked = false;
		const float dir = ( slip >= 0.0f ) ? 1.0f : -1.0f;
		cl.transmittedTorqueNm = dir * maxKineticNm;
		cl.omegaOutRadPerS += ( cl.transmittedTorqueNm - loadTorqueNm ) * invI * dtS;
		cl.slipPowerW = std::fabs( cl.transmittedTorqueNm * ( cl.omegaInRadPerS - cl.omegaOutRadPerS ) );
	}
	if ( cl.heatCapacityJPerK > 1.0f && dtS > 0.0f ) {
		cl.temperatureK += ( cl.slipPowerW * dtS ) / cl.heatCapacityJPerK;
	}
}

// One-way ratchet mechanism: freewheels cleanly in freeDirection, locks rigidly against reverse torque.
inline void stepRatchet( EmRatchet& r, float appliedTorqueNm, float inertiaKgM2, float& omegaRadPerS,
						 float dtS ) noexcept {
	if ( dtS <= 0.0f ) {
		return;
	}
	const float dir = ( r.freeDirection >= 0 ) ? 1.0f : -1.0f;
	const float signedTorque = appliedTorqueNm * dir;
	const float signedOmega = omegaRadPerS * dir;
	const float invI = 1.0f / std::max( 1.0e-4f, inertiaKgM2 );
	const float pawlDrag = std::max( 0.0f, r.pawlDragNm );

	if ( signedTorque < 0.0f && signedOmega <= 1.0e-4f && !r.pawlSheared ) {
		if ( std::fabs( appliedTorqueNm ) > r.maxPawlTorqueNm ) {
			r.pawlSheared = true;
			r.locked = false;
			r.reactionTorqueNm = 0.0f;
		} else {
			r.locked = true;
			r.reactionTorqueNm = -appliedTorqueNm;
			omegaRadPerS = 0.0f;
			return;
		}
	}
	r.locked = false;
	r.reactionTorqueNm = 0.0f;

	const float prevOmega = omegaRadPerS;
	if ( std::fabs( prevOmega ) <= 1.0e-6f ) {
		// At rest: static pawl drag holds up to pawlDragNm against applied torque.
		const float staticDrag = std::clamp( appliedTorqueNm, -pawlDrag, pawlDrag );
		const float netTorque = appliedTorqueNm - staticDrag;
		const float nextOmega = prevOmega + netTorque * invI * dtS;
		if ( nextOmega * dir < 0.0f && !r.pawlSheared ) {
			omegaRadPerS = 0.0f;
			r.locked = true;
			r.reactionTorqueNm = -appliedTorqueNm;
		} else {
			omegaRadPerS = nextOmega;
			r.angleRad += 0.5f * ( prevOmega + omegaRadPerS ) * dtS;
		}
		return;
	}

	// Moving: kinetic pawl drag always opposes angular velocity (braking work >= 0, never injects energy).
	const float spinSign = ( prevOmega > 0.0f ) ? 1.0f : -1.0f;
	const float netTorque = appliedTorqueNm - spinSign * pawlDrag;
	const float nextOmega = prevOmega + netTorque * invI * dtS;

	if ( nextOmega * spinSign <= 0.0f ) {
		// Angular velocity reaches zero during this step at tStop in [0, dtS].
		const float decelMag = std::max( 1.0e-12f, -netTorque * spinSign * invI );
		const float tStop = std::clamp( std::fabs( prevOmega ) / decelMag, 0.0f, dtS );
		const float dtRem = std::max( 0.0f, dtS - tStop );
		r.angleRad += 0.5f * prevOmega * tStop;

		// At zero speed, reverse torque engages the pawl before any reverse motion can begin.
		if ( signedTorque < 0.0f && !r.pawlSheared ) {
			if ( std::fabs( appliedTorqueNm ) > r.maxPawlTorqueNm ) {
				r.pawlSheared = true;
			} else {
				omegaRadPerS = 0.0f;
				r.locked = true;
				r.reactionTorqueNm = -appliedTorqueNm;
				return;
			}
		}

		// Otherwise static pawl drag holds at rest unless |appliedTorqueNm| exceeds pawlDrag.
		const float staticDrag = std::clamp( appliedTorqueNm, -pawlDrag, pawlDrag );
		const float remNetTorque = appliedTorqueNm - staticDrag;
		const float remOmega = remNetTorque * invI * dtRem;
		if ( remOmega * dir < 0.0f && !r.pawlSheared ) {
			omegaRadPerS = 0.0f;
			r.locked = true;
			r.reactionTorqueNm = -appliedTorqueNm;
		} else {
			omegaRadPerS = remOmega;
			r.angleRad += 0.5f * omegaRadPerS * dtRem;
		}
		return;
	}

	if ( nextOmega * dir < 0.0f && !r.pawlSheared ) {
		omegaRadPerS = 0.0f;
		r.locked = true;
		r.reactionTorqueNm = -appliedTorqueNm;
	} else {
		omegaRadPerS = nextOmega;
		r.angleRad += 0.5f * ( prevOmega + omegaRadPerS ) * dtS;
	}
}

// Multi-fall pulley block with per-sheave friction efficiency.
[[nodiscard]] inline EmPulleyResult evaluatePulleyBlock( const EmPulleyBlock& pb, float loadForceN,
														 float liftDistanceM ) noexcept {
	EmPulleyResult out{};
	const uint32_t n = std::max<uint32_t>( 1u, pb.supportingFalls );
	const float eta = std::clamp( pb.sheaveEfficiency, 0.1f, 1.0f );
	float ama = 0.0f;
	float powEta = 1.0f;
	for ( uint32_t i = 0u; i < n; ++i ) {
		ama += powEta;
		powEta *= eta;
	}
	out.idealMechanicalAdvantage = float( n );
	out.actualMechanicalAdvantage = ama;
	out.efficiency = ama / float( n );
	out.requiredPullForceN = loadForceN / std::max( 1.0e-4f, ama );
	out.requiredPullDistanceM = liftDistanceM * float( n );
	return out;
}

// ============================================================================
// ElectromechanicsCircuitSolver — Unified Zero-Steady-State-Alloc Controller
// ============================================================================
class ElectromechanicsCircuitSolver {
	ElectromechanicsAndCircuitPhysicsConfig cfg_{};
	simd_float3 ambientFieldT_{ 0.0f, 0.0f, 0.0f };

	std::vector<EmMagneticBody> magBodies_{};
	std::vector<EmArcNode> arcNodes_{};
	std::vector<EmArcSegment> arcSegments_{};
	std::vector<EmGridLoad> gridLoads_{};
	EmPowerGridState gridState_{};

	// Pre-allocated zero-heap-alloc magnetic dipole cutoff scratch buffers.
	struct ActivePermSource {
		uint32_t idx = 0u;
		simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 momentAm2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
		float cutoffR2 = 0.0f;
	};
	struct ActiveTotalDipole {
		uint32_t idx = 0u;
		simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		simd_float3 momentAm2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
		float momentMag = 0.0f;
	};
	std::vector<ActivePermSource> activePermSources_{};
	std::vector<ActiveTotalDipole> activeDipoles_{};
	std::vector<simd_float3> magForceScratch_{};
	float magneticCutoffDistanceM_ = 0.0f; // 0 => physics-derived 1 nT / 1 nN cutoff; >0 => hard cutoff cap

	// Pre-allocated zero-heap-alloc indexed binary min-heap + spatial hash Dijkstra scratch buffers.
	static constexpr uint32_t kArcHashBuckets = 1024u;
	static constexpr uint32_t kArcHashMask = kArcHashBuckets - 1u;
	std::vector<float> dijkDist_{};
	std::vector<float> dijkBreakV_{};
	std::vector<uint32_t> dijkParent_{};
	std::vector<uint8_t> dijkVisited_{};
	std::vector<uint32_t> dijkHeapNodes_{};
	std::vector<uint32_t> dijkHeapPos_{};
	std::vector<uint32_t> arcHashHead_{};
	std::vector<uint32_t> arcHashNext_{};
	std::vector<uint32_t> pathReverse_{};

	[[nodiscard]] static uint32_t hashArcCell( int32_t cx, int32_t cy, int32_t cz ) noexcept {
		const uint32_t hx = static_cast<uint32_t>( cx ) * 73856093u;
		const uint32_t hy = static_cast<uint32_t>( cy ) * 19349663u;
		const uint32_t hz = static_cast<uint32_t>( cz ) * 83492791u;
		return ( hx ^ hy ^ hz ) & kArcHashMask;
	}

	[[nodiscard]] float edgeBreakdownVPerM( const EmArcNode& a, const EmArcNode& b,
											uint32_t& outMedium ) const noexcept {
		const bool aArmor = ( a.mediumKind == kEmMediumConductiveArmor || a.mediumKind == kEmMediumMetalBus );
		const bool bArmor = ( b.mediumKind == kEmMediumConductiveArmor || b.mediumKind == kEmMediumMetalBus );
		const bool aSaline = ( a.mediumKind == kEmMediumWetSalinePuddle || a.salinity01 > 0.4f );
		const bool bSaline = ( b.mediumKind == kEmMediumWetSalinePuddle || b.salinity01 > 0.4f );
		const bool aWet = ( a.mediumKind == kEmMediumWetFreshPuddle || a.wetnessFilmMm > 0.05f );
		const bool bWet = ( b.mediumKind == kEmMediumWetFreshPuddle || b.wetnessFilmMm > 0.05f );

		if ( aArmor && bArmor ) {
			outMedium = kEmMediumConductiveArmor;
			return cfg_.armorBreakdownVPerM;
		}
		if ( ( aSaline || aArmor ) && ( bSaline || bArmor ) ) {
			outMedium = kEmMediumWetSalinePuddle;
			return cfg_.salineWetBreakdownVPerM;
		}
		if ( ( aWet || aSaline || aArmor ) && ( bWet || bSaline || bArmor ) ) {
			outMedium = kEmMediumWetFreshPuddle;
			return cfg_.freshWetBreakdownVPerM;
		}
		// Partial wet bridge (one endpoint in saline puddle/armor reduces gap breakdown significantly).
		if ( aSaline || bSaline ) {
			outMedium = kEmMediumWetSalinePuddle;
			return 0.5f * ( cfg_.salineWetBreakdownVPerM + cfg_.freshWetBreakdownVPerM );
		}
		if ( aWet || bWet ) {
			outMedium = kEmMediumWetFreshPuddle;
			return 0.5f * ( cfg_.freshWetBreakdownVPerM + cfg_.airBreakdownVPerM );
		}
		outMedium = kEmMediumDryAir;
		return cfg_.airBreakdownVPerM;
	}

	[[nodiscard]] float edgeResistanceOhm( const EmArcNode& a, const EmArcNode& b, float distM,
										   uint32_t medium ) const noexcept {
		const float d = std::max( 0.01f, distM );
		if ( medium == kEmMediumConductiveArmor || medium == kEmMediumMetalBus ) {
			// Metallic armor cross-section ~1e-3 m^2.
			return d / std::max( 1.0f, cfg_.armorConductivitySm * 1.0e-3f ) + 0.05f;
		}
		if ( medium == kEmMediumWetSalinePuddle ) {
			const float filmM = std::max( 0.002f, 0.5f * ( a.wetnessFilmMm + b.wetnessFilmMm ) * 0.001f );
			const float widthM = 0.25f;
			const float areaM2 = std::max( 5.0e-4f, filmM * widthM );
			const float sigma = cfg_.salineWetConductivitySm *
								std::max( 0.5f, 0.5f * ( a.salinity01 + b.salinity01 ) + 0.25f );
			return d / std::max( 1.0e-4f, sigma * areaM2 );
		}
		if ( medium == kEmMediumWetFreshPuddle ) {
			const float filmM = std::max( 0.001f, 0.5f * ( a.wetnessFilmMm + b.wetnessFilmMm ) * 0.001f );
			const float areaM2 = std::max( 2.0e-4f, filmM * 0.20f );
			return d / std::max( 1.0e-5f, cfg_.freshWetConductivitySm * areaM2 );
		}
		// Ionized dry-air plasma arc channel.
		return cfg_.airArcResistivityOhmPerM * d + 250.0f;
	}

public:
	ElectromechanicsCircuitSolver() = default;

	explicit ElectromechanicsCircuitSolver( const ElectromechanicsAndCircuitPhysicsConfig& cfg ) {
		configure( cfg );
	}

	void configure( const ElectromechanicsAndCircuitPhysicsConfig& cfg ) {
		cfg_ = cfg;
		ambientFieldT_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		magBodies_.clear();
		arcNodes_.clear();
		arcSegments_.clear();
		gridLoads_.clear();

		if ( cfg_.enabled ) {
			magBodies_.reserve( cfg_.maxMagneticBodies );
			activePermSources_.reserve( cfg_.maxMagneticBodies );
			activeDipoles_.reserve( cfg_.maxMagneticBodies );
			magForceScratch_.assign( cfg_.maxMagneticBodies, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
			arcNodes_.reserve( cfg_.maxArcNodes );
			arcSegments_.reserve( cfg_.maxArcNodes );
			gridLoads_.reserve( cfg_.maxGridLoads );
			dijkDist_.assign( cfg_.maxArcNodes, 0.0f );
			dijkBreakV_.assign( cfg_.maxArcNodes, 0.0f );
			dijkParent_.assign( cfg_.maxArcNodes, kEmInvalidNode );
			dijkVisited_.assign( cfg_.maxArcNodes, 0u );
			dijkHeapNodes_.assign( cfg_.maxArcNodes, 0u );
			dijkHeapPos_.assign( cfg_.maxArcNodes, kEmInvalidNode );
			arcHashHead_.assign( kArcHashBuckets, kEmInvalidNode );
			arcHashNext_.assign( cfg_.maxArcNodes, kEmInvalidNode );
			pathReverse_.reserve( cfg_.maxArcNodes );
		} else {
			activePermSources_.clear();
			activeDipoles_.clear();
			magForceScratch_.clear();
			dijkDist_.clear();
			dijkBreakV_.clear();
			dijkParent_.clear();
			dijkVisited_.clear();
			dijkHeapNodes_.clear();
			dijkHeapPos_.clear();
			arcHashHead_.clear();
			arcHashNext_.clear();
			pathReverse_.clear();
		}

		gridState_ = EmPowerGridState{};
		gridState_.nominalVoltageV = cfg_.defaultGridNominalVoltageV;
		gridState_.busVoltageV = cfg_.defaultGridNominalVoltageV;
		gridState_.sourceImpedanceOhm = cfg_.defaultGridSourceImpedanceOhm;
		gridState_.breakerCurrentA = cfg_.defaultGridBreakerCurrentA;
		gridState_.brownoutThresholdNorm = cfg_.defaultBrownoutThresholdNorm;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const ElectromechanicsAndCircuitPhysicsConfig& config() const noexcept { return cfg_; }

	void setAmbientMagneticFieldT( simd_float3 fieldT ) noexcept { ambientFieldT_ = fieldT; }
	[[nodiscard]] simd_float3 ambientMagneticFieldT() const noexcept { return ambientFieldT_; }
	void setMagneticCutoffDistanceM( float maxDistanceM ) noexcept {
		magneticCutoffDistanceM_ = std::max( 0.0f, maxDistanceM );
	}
	[[nodiscard]] float magneticCutoffDistanceM() const noexcept { return magneticCutoffDistanceM_; }

	uint32_t addMagneticBody( const EmMagneticBody& body ) noexcept {
		if ( !cfg_.enabled || magBodies_.size() >= cfg_.maxMagneticBodies ) {
			return kEmInvalidNode;
		}
		const uint32_t id = uint32_t( magBodies_.size() );
		magBodies_.push_back( body );
		magBodies_.back().flags |= kEmMagActive;
		return id;
	}

	[[nodiscard]] EmMagneticBody& magneticBody( uint32_t idx ) noexcept { return magBodies_[idx]; }
	[[nodiscard]] const EmMagneticBody& magneticBody( uint32_t idx ) const noexcept { return magBodies_[idx]; }
	[[nodiscard]] std::span<const EmMagneticBody> magneticBodies() const noexcept { return magBodies_; }

	uint32_t addArcNode( const EmArcNode& node ) noexcept {
		if ( !cfg_.enabled || arcNodes_.size() >= cfg_.maxArcNodes ) {
			return kEmInvalidNode;
		}
		const uint32_t id = uint32_t( arcNodes_.size() );
		arcNodes_.push_back( node );
		arcNodes_.back().flags |= kEmNodeActive;
		return id;
	}

	[[nodiscard]] EmArcNode& arcNode( uint32_t idx ) noexcept { return arcNodes_[idx]; }
	[[nodiscard]] const EmArcNode& arcNode( uint32_t idx ) const noexcept { return arcNodes_[idx]; }
	[[nodiscard]] std::span<const EmArcSegment> lastArcSegments() const noexcept { return arcSegments_; }

	uint32_t addGridLoad( const EmGridLoad& load ) noexcept {
		if ( !cfg_.enabled || gridLoads_.size() >= cfg_.maxGridLoads ) {
			return kEmInvalidNode;
		}
		const uint32_t id = uint32_t( gridLoads_.size() );
		gridLoads_.push_back( load );
		return id;
	}

	[[nodiscard]] EmGridLoad& gridLoad( uint32_t idx ) noexcept { return gridLoads_[idx]; }
	[[nodiscard]] EmPowerGridState& powerGrid() noexcept { return gridState_; }
	[[nodiscard]] const EmPowerGridState& powerGrid() const noexcept { return gridState_; }

	// Step 1: Ferromagnetic Dipole Attraction (distance-cutoff + Newton 3rd-law pair fast-path)
	//         + Semi-Implicit Lenz Eddy-Current Braking (0 heap allocs).
	void stepMagneticBodies( float dtS ) noexcept {
		if ( !cfg_.enabled || dtS <= 0.0f || magBodies_.empty() ) {
			return;
		}
		const size_t n = magBodies_.size();
		const float hardCutR2 =
			( magneticCutoffDistanceM_ > 0.0f ) ? ( magneticCutoffDistanceM_ * magneticCutoffDistanceM_ ) : 0.0f;

		// Build compact list of active non-zero permanent dipole sources with exact 1 nT physical range cutoff:
		// |B(r)| <= 2 * (mu0 / 4pi) * |m| / r^3 = 2e-7 * |m| / r^3 < 1e-9 T  <=>  r > cbrt(200 * |m|).
		activePermSources_.clear();
		for ( size_t j = 0u; j < n; ++j ) {
			const EmMagneticBody& s = magBodies_[j];
			if ( ( s.flags & kEmMagActive ) == 0u ) {
				continue;
			}
			const float mSq = simd_dot( s.permanentMomentAm2, s.permanentMomentAm2 );
			if ( mSq <= 1.0e-18f ) {
				continue;
			}
			const float mMag = std::sqrt( mSq );
			const float rCut = std::cbrt( 200.0f * mMag );
			float rCut2 = rCut * rCut;
			if ( hardCutR2 > 0.0f ) {
				rCut2 = std::min( rCut2, hardCutR2 );
			}
			activePermSources_.push_back( ActivePermSource{ uint32_t( j ), s.posM, s.permanentMomentAm2, rCut2 } );
		}

		// Pass A: Compute local B-field at each body and induced ferromagnetic dipole moment.
		activeDipoles_.clear();
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			magForceScratch_[i] = simd_make_float3( 0.0f, 0.0f, 0.0f );
			if ( ( b.flags & kEmMagActive ) == 0u ) {
				continue;
			}
			simd_float3 bLocal = ambientFieldT_;
			for ( const ActivePermSource& src : activePermSources_ ) {
				if ( src.idx == uint32_t( i ) ) {
					continue;
				}
				const simd_float3 delta = b.posM - src.posM;
				if ( simd_dot( delta, delta ) > src.cutoffR2 ) {
					continue;
				}
				bLocal += em_detail::computeDipoleFieldT( src.posM, src.momentAm2, b.posM,
														  cfg_.magneticMinSeparationM );
			}
			b.lastFieldT = bLocal;

			if ( ( b.flags & kEmMagFerromagnetic ) != 0u && b.susceptibility > 0.0f ) {
				const float curie = em_detail::curieRetention01( b.temperatureK, b.curieTempK );
				// Demagnetizing factor N_d ~ 1/3 for compact body: chi_eff = chi / (1 + chi/3).
				const float chiEff =
					( b.susceptibility * curie ) / ( 1.0f + ( 1.0f / 3.0f ) * b.susceptibility * curie );
				simd_float3 mInd = ( chiEff * b.volumeM3 / kEmMu0 ) * bLocal;
				const float mMax = std::max( 0.0f, b.saturationMagAm * b.volumeM3 );
				const float mLen = simd_length( mInd );
				if ( mLen > mMax && mLen > 1.0e-9f ) {
					mInd *= ( mMax / mLen );
				}
				b.inducedMomentAm2 = mInd;
			} else {
				b.inducedMomentAm2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
			}

			const simd_float3 totalM = b.permanentMomentAm2 + b.inducedMomentAm2;
			const float totalMSq = simd_dot( totalM, totalM );
			if ( totalMSq > 1.0e-18f ) {
				activeDipoles_.push_back( ActiveTotalDipole{ uint32_t( i ), b.posM, totalM, std::sqrt( totalMSq ) } );
			}
		}

		// Pass B1: Symmetric upper-triangle dipole-dipole forces with exact 1 nN physical cutoff:
		// |F(r)| <= 6 * (mu0 / 4pi) * |m_p| * |m_q| / r^4 < 1e-9 N  <=>  r^4 > 600 * |m_p| * |m_q|.
		const size_t numDipoles = activeDipoles_.size();
		for ( size_t p = 0u; p < numDipoles; ++p ) {
			const ActiveTotalDipole& dP = activeDipoles_[p];
			for ( size_t q = p + 1u; q < numDipoles; ++q ) {
				const ActiveTotalDipole& dQ = activeDipoles_[q];
				const simd_float3 delta = dQ.posM - dP.posM;
				const float r2 = simd_dot( delta, delta );
				if ( hardCutR2 > 0.0f && r2 > hardCutR2 ) {
					continue;
				}
				if ( r2 * r2 > 600.0f * dP.momentMag * dQ.momentMag ) {
					continue;
				}
				const simd_float3 fOnQ = em_detail::computeDipoleDipoleForceN(
					dP.posM, dP.momentAm2, dQ.posM, dQ.momentAm2, cfg_.magneticMinSeparationM );
				magForceScratch_[dQ.idx] += fOnQ;
				magForceScratch_[dP.idx] -= fOnQ;
			}
		}

		// Pass B2: Apply dipole forces + Galilean-invariant Newton-3rd-law Lenz eddy-current braking.
		// Step B2.1: Initialize lastForceN with dipole forces and zero eddyPowerW.
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			if ( ( b.flags & kEmMagActive ) == 0u ) {
				continue;
			}
			b.lastForceN = magForceScratch_[i];
			b.eddyPowerW = 0.0f;
		}

		// Step B2.2: Accumulate instantaneous relative-velocity Lenz eddy forces (equal-and-opposite on field sources).
		const float bAmbSq = simd_dot( ambientFieldT_, ambientFieldT_ );
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			if ( ( b.flags & kEmMagActive ) == 0u || ( b.flags & kEmMagEddyConductor ) == 0u ||
				 b.conductivitySm <= 0.0f || b.volumeM3 <= 0.0f || cfg_.eddyBrakingGain <= 0.0f ) {
				continue;
			}
			const float bTotSq = simd_dot( b.lastFieldT, b.lastFieldT );
			if ( bTotSq <= 0.0f ) {
				continue;
			}
			float bSrcSqSum = bAmbSq;
			for ( const ActivePermSource& src : activePermSources_ ) {
				if ( src.idx == uint32_t( i ) ) {
					continue;
				}
				const simd_float3 delta = b.posM - src.posM;
				if ( simd_dot( delta, delta ) > src.cutoffR2 ) {
					continue;
				}
				const simd_float3 bSrc = em_detail::computeDipoleFieldT( src.posM, src.momentAm2, b.posM,
																		 cfg_.magneticMinSeparationM );
				bSrcSqSum += simd_dot( bSrc, bSrc );
			}
			if ( bSrcSqSum <= 1.0e-30f ) {
				continue;
			}
			const float gammaTot = cfg_.eddyBrakingGain * b.conductivitySm * bTotSq * b.volumeM3;
			const float scaleToTot = gammaTot / bSrcSqSum;

			if ( bAmbSq > 0.0f ) {
				b.lastForceN -= ( scaleToTot * bAmbSq ) * b.velMps;
			}
			for ( const ActivePermSource& src : activePermSources_ ) {
				if ( src.idx == uint32_t( i ) ) {
					continue;
				}
				const simd_float3 delta = b.posM - src.posM;
				if ( simd_dot( delta, delta ) > src.cutoffR2 ) {
					continue;
				}
				const simd_float3 bSrc = em_detail::computeDipoleFieldT( src.posM, src.momentAm2, b.posM,
																		 cfg_.magneticMinSeparationM );
				const float bSrcSq = simd_dot( bSrc, bSrc );
				if ( bSrcSq <= 0.0f ) {
					continue;
				}
				EmMagneticBody& m = magBodies_[src.idx];
				const simd_float3 fEddyPair = -( scaleToTot * bSrcSq ) * ( b.velMps - m.velMps );
				b.lastForceN += fEddyPair;
				m.lastForceN -= fEddyPair;
			}
		}

		// Step B2.3: Integrate dipole forces explicitly for dynamic bodies.
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			if ( ( b.flags & kEmMagActive ) == 0u || ( b.flags & kEmMagKinematic ) != 0u || b.massKg <= 1.0e-6f ) {
				continue;
			}
			b.velMps += ( magForceScratch_[i] / b.massKg ) * dtS;
		}

		// Step B2.4: Apply semi-implicit pairwise reduced-mass Lenz eddy damping (exact momentum conservation + heat).
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			if ( ( b.flags & kEmMagActive ) == 0u || ( b.flags & kEmMagEddyConductor ) == 0u ||
				 b.conductivitySm <= 0.0f || b.volumeM3 <= 0.0f || cfg_.eddyBrakingGain <= 0.0f ) {
				continue;
			}
			const float bTotSq = simd_dot( b.lastFieldT, b.lastFieldT );
			if ( bTotSq <= 0.0f ) {
				continue;
			}
			float bSrcSqSum = bAmbSq;
			for ( const ActivePermSource& src : activePermSources_ ) {
				if ( src.idx == uint32_t( i ) ) {
					continue;
				}
				const simd_float3 delta = b.posM - src.posM;
				if ( simd_dot( delta, delta ) > src.cutoffR2 ) {
					continue;
				}
				const simd_float3 bSrc = em_detail::computeDipoleFieldT( src.posM, src.momentAm2, b.posM,
																		 cfg_.magneticMinSeparationM );
				bSrcSqSum += simd_dot( bSrc, bSrc );
			}
			if ( bSrcSqSum <= 1.0e-30f ) {
				continue;
			}
			const float gammaTot = cfg_.eddyBrakingGain * b.conductivitySm * bTotSq * b.volumeM3;
			const float scaleToTot = gammaTot / bSrcSqSum;
			const float invMi =
				( ( b.flags & kEmMagKinematic ) != 0u || b.massKg <= 1.0e-6f ) ? 0.0f : ( 1.0f / b.massKg );
			float totalDissipatedJ = 0.0f;

			if ( bAmbSq > 0.0f && invMi > 0.0f ) {
				const float gammaAmb = scaleToTot * bAmbSq;
				const float damp = std::exp( -( gammaAmb * invMi ) * dtS );
				const simd_float3 vBefore = b.velMps;
				const simd_float3 vAfter = vBefore * damp;
				const float keBefore = 0.5f * b.massKg * simd_dot( vBefore, vBefore );
				const float keAfter = 0.5f * b.massKg * simd_dot( vAfter, vAfter );
				totalDissipatedJ += std::max( 0.0f, keBefore - keAfter );
				b.velMps = vAfter;
			}

			for ( const ActivePermSource& src : activePermSources_ ) {
				if ( src.idx == uint32_t( i ) ) {
					continue;
				}
				const simd_float3 delta = b.posM - src.posM;
				if ( simd_dot( delta, delta ) > src.cutoffR2 ) {
					continue;
				}
				const simd_float3 bSrc = em_detail::computeDipoleFieldT( src.posM, src.momentAm2, b.posM,
																		 cfg_.magneticMinSeparationM );
				const float bSrcSq = simd_dot( bSrc, bSrc );
				if ( bSrcSq <= 0.0f ) {
					continue;
				}
				EmMagneticBody& m = magBodies_[src.idx];
				const float invMj =
					( ( m.flags & kEmMagKinematic ) != 0u || m.massKg <= 1.0e-6f ) ? 0.0f : ( 1.0f / m.massKg );
				const float invMu = invMi + invMj;
				if ( invMu <= 0.0f ) {
					continue;
				}
				const float mu = 1.0f / invMu;
				const float gammaPair = scaleToTot * bSrcSq;
				const float damp = std::exp( -( gammaPair * invMu ) * dtS );
				const simd_float3 vRel = b.velMps - m.velMps;
				const float vRelSq = simd_dot( vRel, vRel );
				const simd_float3 impulseOnI = -( mu * ( 1.0f - damp ) ) * vRel;
				b.velMps += invMi * impulseOnI;
				m.velMps -= invMj * impulseOnI;
				totalDissipatedJ += 0.5f * mu * std::max( 0.0f, 1.0f - damp * damp ) * vRelSq;
			}

			b.eddyPowerW = totalDissipatedJ / dtS;
			if ( totalDissipatedJ > 0.0f && b.massKg > 1.0e-6f ) {
				const float heatCap = b.massKg * std::max( 50.0f, b.specificHeatJPerKgK );
				b.temperatureK += totalDissipatedJ / heatCap;
			}
		}

		// Step B2.5: Integrate positions for dynamic bodies.
		for ( size_t i = 0u; i < n; ++i ) {
			EmMagneticBody& b = magBodies_[i];
			if ( ( b.flags & kEmMagActive ) == 0u || ( b.flags & kEmMagKinematic ) != 0u || b.massKg <= 1.0e-6f ) {
				continue;
			}
			b.posM += b.velMps * dtS;
		}
	}

	// Step 2: Dielectric Breakdown & Shortest-Resistance Dijkstra/A* Arc Routing (0 heap allocs).
	[[nodiscard]] EmArcRoutingResult solveDielectricArcs( float dtS ) noexcept {
		EmArcRoutingResult res{};
		arcSegments_.clear();
		if ( !cfg_.enabled || arcNodes_.size() < 2u ) {
			return res;
		}
		const size_t n = arcNodes_.size();
		for ( auto& nd : arcNodes_ ) {
			nd.lastOhmicHeatW = 0.0f;
			nd.lastCurrentA = 0.0f;
		}

		// Locate highest-potential active source node.
		uint32_t srcIdx = kEmInvalidNode;
		float bestSrcV = -1.0f;
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& nd = arcNodes_[i];
			if ( ( nd.flags & kEmNodeActive ) != 0u && ( nd.flags & kEmNodeSource ) != 0u &&
				 std::fabs( nd.potentialV ) > bestSrcV ) {
				bestSrcV = std::fabs( nd.potentialV );
				srcIdx = uint32_t( i );
			}
		}
		if ( srcIdx == kEmInvalidNode || bestSrcV <= 1.0f ) {
			return res;
		}

		// Zero-alloc indexed binary min-heap Dijkstra O((V + E) log V) with spatial-hash neighbor query.
		constexpr float kInf = std::numeric_limits<float>::infinity();
		for ( size_t i = 0u; i < n; ++i ) {
			dijkDist_[i] = kInf;
			dijkBreakV_[i] = kInf;
			dijkParent_[i] = kEmInvalidNode;
			dijkVisited_[i] = 0u;
			dijkHeapPos_[i] = kEmInvalidNode;
		}
		dijkDist_[srcIdx] = 0.0f;
		dijkBreakV_[srcIdx] = 0.0f;

		// Estimate lowest ground potential for breakdown threshold check.
		float minGroundV = 0.0f;
		bool hasGround = false;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( ( arcNodes_[i].flags & kEmNodeActive ) != 0u &&
				 ( arcNodes_[i].flags & kEmNodeGround ) != 0u ) {
				if ( !hasGround || arcNodes_[i].potentialV < minGroundV ) {
					minGroundV = arcNodes_[i].potentialV;
					hasGround = true;
				}
			}
		}
		if ( !hasGround ) {
			return res;
		}
		const float deltaV = std::fabs( arcNodes_[srcIdx].potentialV - minGroundV );

		const bool useSpatialHash = ( n > 32u );
		const float invSpan = 1.0f / std::max( 0.05f, cfg_.maxArcSpanM );
		if ( useSpatialHash ) {
			std::fill( arcHashHead_.begin(), arcHashHead_.end(), kEmInvalidNode );
			for ( size_t i = 0u; i < n; ++i ) {
				if ( ( arcNodes_[i].flags & kEmNodeActive ) == 0u ) {
					continue;
				}
				const simd_float3 p = arcNodes_[i].posM;
				const uint32_t h = hashArcCell( static_cast<int32_t>( std::floor( p.x * invSpan ) ),
												static_cast<int32_t>( std::floor( p.y * invSpan ) ),
												static_cast<int32_t>( std::floor( p.z * invSpan ) ) );
				arcHashNext_[i] = arcHashHead_[h];
				arcHashHead_[h] = uint32_t( i );
			}
		}

		uint32_t heapSize = 0u;
		auto siftUp = [&]( uint32_t pos ) noexcept {
			while ( pos > 0u ) {
				const uint32_t parent = ( pos - 1u ) >> 1u;
				const uint32_t nodeC = dijkHeapNodes_[pos];
				const uint32_t nodeP = dijkHeapNodes_[parent];
				if ( dijkDist_[nodeC] < dijkDist_[nodeP] ) {
					dijkHeapNodes_[pos] = nodeP;
					dijkHeapNodes_[parent] = nodeC;
					dijkHeapPos_[nodeP] = pos;
					dijkHeapPos_[nodeC] = parent;
					pos = parent;
				} else {
					break;
				}
			}
		};
		auto pushOrDecreaseKey = [&]( uint32_t node ) noexcept {
			uint32_t pos = dijkHeapPos_[node];
			if ( pos == kEmInvalidNode ) {
				pos = heapSize++;
				dijkHeapNodes_[pos] = node;
				dijkHeapPos_[node] = pos;
			}
			siftUp( pos );
		};
		auto popMin = [&]() noexcept -> uint32_t {
			const uint32_t top = dijkHeapNodes_[0];
			dijkHeapPos_[top] = kEmInvalidNode;
			--heapSize;
			if ( heapSize > 0u ) {
				const uint32_t moved = dijkHeapNodes_[heapSize];
				dijkHeapNodes_[0] = moved;
				dijkHeapPos_[moved] = 0u;
				uint32_t pos = 0u;
				for ( ;; ) {
					const uint32_t left = ( pos << 1u ) + 1u;
					const uint32_t right = left + 1u;
					uint32_t smallest = pos;
					if ( left < heapSize &&
						 dijkDist_[dijkHeapNodes_[left]] < dijkDist_[dijkHeapNodes_[smallest]] ) {
						smallest = left;
					}
					if ( right < heapSize &&
						 dijkDist_[dijkHeapNodes_[right]] < dijkDist_[dijkHeapNodes_[smallest]] ) {
						smallest = right;
					}
					if ( smallest != pos ) {
						const uint32_t nodeA = dijkHeapNodes_[pos];
						const uint32_t nodeB = dijkHeapNodes_[smallest];
						dijkHeapNodes_[pos] = nodeB;
						dijkHeapNodes_[smallest] = nodeA;
						dijkHeapPos_[nodeB] = pos;
						dijkHeapPos_[nodeA] = smallest;
						pos = smallest;
					} else {
						break;
					}
				}
			}
			return top;
		};

		auto relaxEdge = [&]( uint32_t u, uint32_t v ) noexcept {
			if ( v == u || dijkVisited_[v] != 0u || ( arcNodes_[v].flags & kEmNodeActive ) == 0u ) {
				return;
			}
			const float distM = simd_distance( arcNodes_[u].posM, arcNodes_[v].posM );
			if ( distM > cfg_.maxArcSpanM || distM < 1.0e-4f ) {
				return;
			}
			uint32_t med = kEmMediumDryAir;
			const float eBreak = edgeBreakdownVPerM( arcNodes_[u], arcNodes_[v], med );
			const float edgeBreakV = eBreak * distM;
			const float candBreakV = dijkBreakV_[u] + edgeBreakV;
			// Path can only break down if total voltage exceeds cumulative dielectric breakdown threshold.
			if ( candBreakV >= deltaV ) {
				return;
			}
			const float rEdge = edgeResistanceOhm( arcNodes_[u], arcNodes_[v], distM, med );
			const float candDist = dijkDist_[u] + rEdge;
			if ( candDist < dijkDist_[v] ) {
				dijkDist_[v] = candDist;
				dijkBreakV_[v] = candBreakV;
				dijkParent_[v] = u;
				pushOrDecreaseKey( v );
			}
		};

		pushOrDecreaseKey( srcIdx );
		uint32_t bestSink = kEmInvalidNode;
		float bestSinkR = kInf;

		while ( heapSize > 0u ) {
			const uint32_t u = popMin();
			if ( dijkVisited_[u] != 0u ) {
				continue;
			}
			dijkVisited_[u] = 1u;
			if ( u != srcIdx && ( arcNodes_[u].flags & kEmNodeGround ) != 0u ) {
				bestSink = u;
				bestSinkR = dijkDist_[u];
				break;
			}

			if ( !useSpatialHash ) {
				for ( uint32_t v = 0u; v < uint32_t( n ); ++v ) {
					relaxEdge( u, v );
				}
			} else {
				const simd_float3 pu = arcNodes_[u].posM;
				const int32_t cx = static_cast<int32_t>( std::floor( pu.x * invSpan ) );
				const int32_t cy = static_cast<int32_t>( std::floor( pu.y * invSpan ) );
				const int32_t cz = static_cast<int32_t>( std::floor( pu.z * invSpan ) );
				std::array<uint32_t, 27> seenBuckets{};
				uint32_t seenCount = 0u;
				for ( int32_t dz = -1; dz <= 1; ++dz ) {
					for ( int32_t dy = -1; dy <= 1; ++dy ) {
						for ( int32_t dx = -1; dx <= 1; ++dx ) {
							const uint32_t h = hashArcCell( cx + dx, cy + dy, cz + dz );
							bool dupBucket = false;
							for ( uint32_t k = 0u; k < seenCount; ++k ) {
								if ( seenBuckets[k] == h ) {
									dupBucket = true;
									break;
								}
							}
							if ( dupBucket ) {
								continue;
							}
							seenBuckets[seenCount++] = h;
							for ( uint32_t v = arcHashHead_[h]; v != kEmInvalidNode; v = arcHashNext_[v] ) {
								relaxEdge( u, v );
							}
						}
					}
				}
			}
		}

		if ( bestSink == kEmInvalidNode || !std::isfinite( bestSinkR ) ) {
			return res;
		}

		// Reconstruct path (zero heap allocs: pathReverse_ pre-reserved to maxArcNodes).
		pathReverse_.clear();
		uint32_t cur = bestSink;
		while ( cur != kEmInvalidNode && pathReverse_.size() < n ) {
			pathReverse_.push_back( cur );
			if ( cur == srcIdx ) {
				break;
			}
			cur = dijkParent_[cur];
		}
		if ( pathReverse_.size() < 2u || pathReverse_.back() != srcIdx ) {
			return res;
		}

		const float sinkDeltaV = std::fabs( arcNodes_[srcIdx].potentialV - arcNodes_[bestSink].potentialV );
		const float totalR = bestSinkR + cfg_.arcSourceResistanceOhm;
		const float currentA = sinkDeltaV / std::max( 1.0e-4f, totalR );

		res.breakdownOccurred = true;
		res.sourceNode = srcIdx;
		res.sinkNode = bestSink;
		res.totalResistanceOhm = totalR;
		res.totalCurrentA = currentA;

		for ( size_t k = pathReverse_.size() - 1u; k > 0u; --k ) {
			const uint32_t aIdx = pathReverse_[k];
			const uint32_t bIdx = pathReverse_[k - 1u];
			const float distM = std::max( 1.0e-4f, simd_distance( arcNodes_[aIdx].posM, arcNodes_[bIdx].posM ) );
			uint32_t med = kEmMediumDryAir;
			(void)edgeBreakdownVPerM( arcNodes_[aIdx], arcNodes_[bIdx], med );
			const float rEdge = edgeResistanceOhm( arcNodes_[aIdx], arcNodes_[bIdx], distM, med );
			const float segPowerW = currentA * currentA * rEdge;
			const float segFieldVPerM = ( currentA * rEdge ) / distM;

			EmArcSegment seg{};
			seg.startM = arcNodes_[aIdx].posM;
			seg.endM = arcNodes_[bIdx].posM;
			seg.nodeA = aIdx;
			seg.nodeB = bIdx;
			seg.mediumKind = med;
			seg.lengthM = distM;
			seg.resistanceOhm = rEdge;
			seg.currentA = currentA;
			seg.ohmicHeatW = segPowerW;
			seg.electricFieldVPerM = segFieldVPerM;
			arcSegments_.push_back( seg );

			res.totalOhmicPowerW += segPowerW;
			res.peakElectricFieldVPerM = std::max( res.peakElectricFieldVPerM, segFieldVPerM );
			if ( med == kEmMediumWetSalinePuddle ) {
				res.routedThroughSalinePuddle = true;
			}
			if ( med == kEmMediumConductiveArmor || ( arcNodes_[aIdx].flags & kEmNodeArmor ) != 0u ||
				 ( arcNodes_[bIdx].flags & kEmNodeArmor ) != 0u ) {
				res.routedThroughArmor = true;
			}

			// Accumulate current & Joule ohmic heating to segment endpoints (thermal update runs once per node below).
			const float halfPower = 0.5f * segPowerW;
			arcNodes_[aIdx].lastCurrentA = currentA;
			arcNodes_[bIdx].lastCurrentA = currentA;
			arcNodes_[aIdx].lastOhmicHeatW += halfPower;
			arcNodes_[bIdx].lastOhmicHeatW += halfPower;
		}
		if ( dtS > 0.0f ) {
			constexpr double kRadCoeff =
				double( kEmStefanBoltzmannWm2K4 ) * double( kEmArcNodeSurfaceAreaM2 );
			constexpr double kAmb4 = double( kEmAmbientTempK ) * double( kEmAmbientTempK ) *
									 double( kEmAmbientTempK ) * double( kEmAmbientTempK );
			for ( const uint32_t nodeIdx : pathReverse_ ) {
				EmArcNode& nd = arcNodes_[nodeIdx];
				if ( nd.lastOhmicHeatW <= 0.0f ) {
					continue;
				}
				const double capJPerK = double( std::max( 1.0f, nd.heatCapacityJPerK ) );
				double remEnergyJ = double( nd.lastOhmicHeatW ) * double( dtS );
				double tempK = std::min( double( nd.temperatureK ), double( kEmMaxArcPlasmaTempK ) );

				// 1. Wet surface film boiling plateau + latent heat of vaporization (absorbs 2.26 MJ/kg before dryout).
				if ( nd.wetnessFilmMm > 0.0f ) {
					const double tBoilK =
						double( kEmWaterBoilTempK ) +
						1.5 * double( std::clamp( nd.salinity01, 0.0f, 1.0f ) );
					if ( tempK < tBoilK ) {
						const double sensibleJ = ( tBoilK - tempK ) * capJPerK;
						if ( remEnergyJ <= sensibleJ ) {
							tempK += remEnergyJ / capJPerK;
							remEnergyJ = 0.0;
						} else {
							tempK = tBoilK;
							remEnergyJ -= sensibleJ;
						}
					}
					if ( remEnergyJ > 0.0 ) {
						// 1 mm of water over kEmArcNodeSurfaceAreaM2 = 0.0625 kg (rho_water = 1000 kg/m^3).
						const double waterMassKg =
							double( kEmArcNodeSurfaceAreaM2 ) * double( nd.wetnessFilmMm );
						const double latentAvailJ = waterMassKg * double( kEmWaterLatentVaporJPerKg );
						if ( remEnergyJ < latentAvailJ ) {
							const double boiledKg = remEnergyJ / double( kEmWaterLatentVaporJPerKg );
							nd.wetnessFilmMm = std::max(
								0.0f,
								nd.wetnessFilmMm - float( boiledKg / double( kEmArcNodeSurfaceAreaM2 ) ) );
							remEnergyJ = 0.0;
						} else {
							nd.wetnessFilmMm = 0.0f;
							remEnergyJ -= latentAvailJ;
						}
					}
				}

				// 2. Remaining dry/vaporized ohmic heating bounded by Stefan-Boltzmann radiative equilibrium
				//    and atmospheric arc plasma dissociation ceiling (~30,000 K).
				if ( remEnergyJ > 0.0 ) {
					const double effPowerW = remEnergyJ / double( dtS );
					const double tRadEqK = std::pow( kAmb4 + effPowerW / kRadCoeff, 0.25 );
					const double tEqK = std::min( double( kEmMaxArcPlasmaTempK ), tRadEqK );
					if ( tempK < tEqK ) {
						const double t2 = tempK * tempK;
						const double netPowerW =
							std::max( 0.0, effPowerW - kRadCoeff * ( t2 * t2 - kAmb4 ) );
						const double dTLinear = ( netPowerW * double( dtS ) ) / capJPerK;
						const double gap = tEqK - tempK;
						tempK = tEqK - gap * std::exp( -dTLinear / std::max( 1.0e-3, gap ) );
					}
				}
				nd.temperatureK = float( std::min( tempK, double( kEmMaxArcPlasmaTempK ) ) );
			}
		}
		res.segmentCount = uint32_t( arcSegments_.size() );
		return res;
	}

	// Step 3: Exact Coupled Thevenin Power-Grid Voltage-Sag Solver (0 heap allocs).
	// Solves (1 + R_s * G) * V^2 - V_nom * V + R_s * P = 0 analytically!
	[[nodiscard]] EmPowerGridState solvePowerGrid() noexcept {
		if ( !cfg_.enabled ) {
			return gridState_;
		}
		const float v0 = std::max( 1.0f, gridState_.nominalVoltageV );
		const float rs = std::max( 0.0f, gridState_.sourceImpedanceOhm );
		float totalG = 0.0f;
		float totalP = 0.0f;

		for ( const auto& ld : gridLoads_ ) {
			if ( !ld.active ) {
				continue;
			}
			if ( ld.resistanceOhm > 1.0e-4f ) {
				totalG += 1.0f / ld.resistanceOhm;
			}
			if ( ld.constantPowerW > 0.0f ) {
				totalP += ld.constantPowerW;
			}
		}

		const float a = 1.0f + rs * totalG;
		const float c = rs * totalP;
		const float disc = v0 * v0 - 4.0f * a * c;

		float vBus = v0;
		if ( disc >= 0.0f ) {
			vBus = ( v0 + std::sqrt( disc ) ) / ( 2.0f * a );
		} else {
			// Severe overload voltage collapse beyond Thevenin maximum power transfer knee.
			const float kneeV = v0 / ( 2.0f * a );
			const float collapseScale = 1.0f / ( 1.0f + std::fabs( disc ) / ( v0 * v0 ) );
			vBus = std::max( 1.0f, kneeV * collapseScale );
		}

		const float iBus = totalG * vBus + ( totalP / std::max( 1.0f, vBus ) );
		const float pTotal = totalG * vBus * vBus + totalP;

		gridState_.busVoltageV = vBus;
		gridState_.busVoltageNorm = std::clamp( vBus / v0, 0.0f, 1.0f );
		gridState_.totalCurrentA = iBus;
		gridState_.totalPowerW = pTotal;
		gridState_.brownoutActive = ( gridState_.busVoltageNorm < gridState_.brownoutThresholdNorm );
		gridState_.breakerTripped = ( iBus > gridState_.breakerCurrentA );
		if ( gridState_.breakerTripped ) {
			gridState_.busVoltageV = 0.0f;
			gridState_.busVoltageNorm = 0.0f;
			gridState_.brownoutActive = true;
		}
		return gridState_;
	}
};

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_ELECTROMECHANICS_AND_CIRCUIT_PHYSICS_HPP_INCLUDED
