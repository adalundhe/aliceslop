#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_HPP_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Flight & Deformable Aerodynamic Surface Host
//
// Pure C++20 Deterministic Flight, Rotorcraft BEMT & AeroClothPatchSolver:
//   1. Multi-strip Blade-Element & Prandtl Lifting-Line Fixed-Wing 6-DOF Solver
//      with stall/buffet, control surfaces, and Wieselsberger ground effect.
//   2. Rotorcraft BEMT Solver with collective/cyclic, Vortex-Ring State (VRS)
//      thrust-loss & shudder, and engine-out autorotation RPM energy recovery.
//   3. AeroClothPatchSolver for deformable sails, cloaks, gliders & parachutes
//      with per-triangle lift, normal billowing drag, wind shear, and XPBD cloth.
//
// Invariants:
//   - 100% engine-generic (zero game-specific headers or symbols).
//   - Zero-cost disabled path (0 B allocated when cfg.enabled == false).
//   - Zero steady-state heap allocations per simulation step.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::frontier {

// ============================================================================
// Strict Mirrored JSON Configuration
// (`Engine/Config/Physics/FrontierNext/flight_and_aero_surface_physics_config.json`)
// ============================================================================
struct FlightAndAeroSurfacePhysicsConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	bool enableGroundEffect = true;
	bool enablePostStallBuffet = true;
	bool enableRotorVrsShudder = true;

	float fixedTimeStepSec = 1.0f / 120.0f;
	float gravityMps2 = kFlightStdGravityMps2;
	float seaLevelAirDensityKgM3 = kFlightSeaLevelAirDensityKgM3;
	float atmosphereScaleHeightM = 8500.0f;

	float defaultGroundEffectMinFactor = 0.32f;
	float defaultBuffetClAmplitude = 0.16f;
	float defaultBuffetStrouhalNumber = 0.21f;

	float vrsAdvanceWashoutRatio = 0.38f;
	float vrsMaxThrustLossFrac = 0.44f;
	float vrsShudderTorqueNm = 4200.0f;
	float rotorMinOmegaRadS = 4.0f;
	float rotorMaxOmegaRadS = 80.0f;

	uint32_t maxClothVertices = 1024u;
	uint32_t maxClothTriangles = 2048u;
	uint32_t maxClothConstraints = 4096u;
	uint32_t clothSolverIterations = 4u;
	float clothVelocityDampingPerS = 0.45f;
	float defaultWindShearExponent = 0.18f;
	float defaultWindRefHeightM = 10.0f;

	[[nodiscard]] bool operator==( const FlightAndAeroSurfacePhysicsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<FlightAndAeroSurfacePhysicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		FlightAndAeroSurfacePhysicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		c.enableGroundEffect = r.requireBool( "enable_ground_effect" );
		c.enablePostStallBuffet = r.requireBool( "enable_post_stall_buffet" );
		c.enableRotorVrsShudder = r.requireBool( "enable_rotor_vrs_shudder" );

		c.fixedTimeStepSec = r.requireFloat( "fixed_time_step_sec", 1.0e-4f, 0.05f );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", 0.1f, 50.0f );
		c.seaLevelAirDensityKgM3 = r.requireFloat( "sea_level_air_density_kg_m3", 0.05f, 10.0f );
		c.atmosphereScaleHeightM = r.requireFloat( "atmosphere_scale_height_m", 1000.0f, 50000.0f );

		c.defaultGroundEffectMinFactor = r.requireFloat( "default_ground_effect_min_factor", 0.15f, 0.95f );
		c.defaultBuffetClAmplitude = r.requireFloat( "default_buffet_cl_amplitude", 0.0f, 0.60f );
		c.defaultBuffetStrouhalNumber = r.requireFloat( "default_buffet_strouhal_number", 0.05f, 0.60f );

		c.vrsAdvanceWashoutRatio = r.requireFloat( "vrs_advance_washout_ratio", 0.08f, 2.0f );
		c.vrsMaxThrustLossFrac = r.requireFloat( "vrs_max_thrust_loss_frac", 0.0f, 0.80f );
		c.vrsShudderTorqueNm = r.requireFloat( "vrs_shudder_torque_nm", 0.0f, 50000.0f );
		c.rotorMinOmegaRadS = r.requireFloat( "rotor_min_omega_rad_s", 0.5f, 40.0f );
		c.rotorMaxOmegaRadS = r.requireFloat( "rotor_max_omega_rad_s", 10.0f, 250.0f );

		c.maxClothVertices = r.requireUint( "max_cloth_vertices", 4u, 65536u );
		c.maxClothTriangles = r.requireUint( "max_cloth_triangles", 2u, 131072u );
		c.maxClothConstraints = r.requireUint( "max_cloth_constraints", 4u, 262144u );
		c.clothSolverIterations = r.requireUint( "cloth_solver_iterations", 1u, 32u );
		c.clothVelocityDampingPerS = r.requireFloat( "cloth_velocity_damping_per_s", 0.0f, 20.0f );
		c.defaultWindShearExponent = r.requireFloat( "default_wind_shear_exponent", 0.0f, 0.60f );
		c.defaultWindRefHeightM = r.requireFloat( "default_wind_ref_height_m", 0.5f, 100.0f );

		if ( r.ok() && c.rotorMinOmegaRadS >= c.rotorMaxOmegaRadS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "rotor_min_omega_rad_s",
					"rotor_min_omega_rad_s must be strictly less than rotor_max_omega_rad_s" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FlightAndAeroSurfacePhysicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<FlightAndAeroSurfacePhysicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FlightAndAeroSurfacePhysicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FlightAndAeroSurfacePhysicsConfig>( "Physics/FrontierNext/FlightAndAeroSurfacePhysics" );
	}
};

// Live 3D wind shear field (power-law boundary layer + sinusoidal gust shear).
struct AeroWindShearField {
	FlightVec3 baseWindMps{ 10.0f, 0.0f, 0.0f };
	FlightVec3 verticalShearPerM{ 0.0f, 0.0f, 0.0f };
	float refHeightM = 10.0f;
	float shearExponent = 0.18f;
	float gustAmplitudeMps = 0.0f;
	float gustFreqHz = 0.35f;

	[[nodiscard]] FlightVec3 sampleWindMps( FlightVec3 worldPosM, float simTimeSec ) const noexcept {
		const float z = std::max( 0.25f, worldPosM.z );
		const float hScale =
			( shearExponent > 1.0e-5f ) ? std::pow( z / std::max( 0.5f, refHeightM ), shearExponent ) : 1.0f;
		const float gust =
			( gustAmplitudeMps > 0.0f )
				? ( gustAmplitudeMps * std::sin( kFlightTwoPi * gustFreqHz * simTimeSec + 0.15f * worldPosM.x ) )
				: 0.0f;
		return FlightVec3{
			baseWindMps.x * hScale + verticalShearPerM.x * worldPosM.z + gust,
			baseWindMps.y * hScale + verticalShearPerM.y * worldPosM.z,
			baseWindMps.z * hScale + verticalShearPerM.z * worldPosM.z,
		};
	}
};

// ============================================================================
// Fixed-Wing Multi-Strip Blade-Element 6-DOF Aircraft Assembly
// ============================================================================
struct AeroSurfaceElement {
	FlightVec3 localPosM{ 0.0f, 0.0f, 0.0f };
	FlightVec3 localChordDir{ 1.0f, 0.0f, 0.0f };  // leading-to-trailing forward chord axis (+X)
	FlightVec3 localLiftNormal{ 0.0f, 0.0f, 1.0f }; // aerodynamic up normal (+Z for wing, +Y for fin)
	float areaM2 = 4.0f;
	float chordM = 1.4f;
	float wingspanM = 10.0f;
	float incidenceRad = 0.035f;
	uint32_t controlKind = kFlightCtrlNone;
	float maxDeflectionRad = 0.35f;
	AirfoilPolar360Params polar{};
};

struct FixedWingControlInput {
	float aileronCmd = 0.0f;  // [-1, 1]
	float elevatorCmd = 0.0f; // [-1, 1]
	float rudderCmd = 0.0f;   // [-1, 1]
	float flap01 = 0.0f;      // [0, 1]
	float spoiler01 = 0.0f;   // [0, 1]
	float throttle01 = 0.0f;  // [0, 1]
};

struct FixedWingTelemetry {
	FlightVec3 totalAeroForceWorldN{ 0.0f, 0.0f, 0.0f };
	FlightVec3 totalAeroTorqueBodyNm{ 0.0f, 0.0f, 0.0f };
	float totalLiftN = 0.0f;
	float totalDragN = 0.0f;
	float totalInducedDragN = 0.0f;
	float meanCl = 0.0f;
	float maxStallFactor01 = 0.0f;
	float meanGroundEffectFactor = 1.0f;
	float maxBuffetIntensity01 = 0.0f;
	float airspeedMps = 0.0f;
};

class FixedWingFlightSolver {
	FlightAndAeroSurfacePhysicsConfig cfg_{};
	std::array<AeroSurfaceElement, kMaxFlightAeroElements> elements_{};
	uint32_t elementCount_ = 0u;

	FlightVec3 positionM_{ 0.0f, 0.0f, 50.0f };
	FlightVec3 velocityMps_{ 35.0f, 0.0f, 0.0f };
	FlightQuat orientation_{ 0.0f, 0.0f, 0.0f, 1.0f };
	FlightVec3 angularVelBodyRadS_{ 0.0f, 0.0f, 0.0f };
	FlightVec3 inertiaDiagKgM2_{ 1200.0f, 1800.0f, 2600.0f };
	float massKg_ = 950.0f;
	float maxThrustN_ = 3200.0f;
	float simTimeSec_ = 0.0f;
	FixedWingTelemetry lastTelemetry_{};
	bool active_ = false;

public:
	FixedWingFlightSolver() noexcept = default;

	void init( const FlightAndAeroSurfacePhysicsConfig& cfg ) noexcept {
		cfg_ = cfg;
		elementCount_ = 0u;
		simTimeSec_ = 0.0f;
		lastTelemetry_ = FixedWingTelemetry{};
		active_ = cfg.enabled;
	}

	void setAirframeMassProps( float massKg, FlightVec3 inertiaDiagKgM2, float maxThrustN ) noexcept {
		massKg_ = std::max( 1.0f, massKg );
		inertiaDiagKgM2_ = FlightVec3{
			std::max( 1.0f, inertiaDiagKgM2.x ),
			std::max( 1.0f, inertiaDiagKgM2.y ),
			std::max( 1.0f, inertiaDiagKgM2.z ),
		};
		maxThrustN_ = std::max( 0.0f, maxThrustN );
	}

	void setKinematicState( FlightVec3 posM, FlightVec3 velMps, FlightQuat orient,
							FlightVec3 angVelBodyRadS ) noexcept {
		positionM_ = posM;
		velocityMps_ = velMps;
		orientation_ = flight_detail::qNormalize( orient );
		angularVelBodyRadS_ = angVelBodyRadS;
	}

	bool addAeroSurface( AeroSurfaceElement elem ) noexcept {
		if ( !active_ || elementCount_ >= kMaxFlightAeroElements ) {
			return false;
		}
		if ( !cfg_.enablePostStallBuffet ) {
			elem.polar.buffetClAmplitude = 0.0f;
		}
		elements_[elementCount_] = elem;
		++elementCount_;
		return true;
	}

	void configureDefaultTrainerWingAndTail() noexcept {
		elementCount_ = 0u;
		// 4 wing strips (2 port + 2 starboard) + horizontal tail + vertical fin.
		AirfoilPolar360Params wingPolar{};
		wingPolar.aspectRatio = 8.2f;
		wingPolar.oswaldEfficiencyE = 0.82f;
		wingPolar.groundEffectMinFactor = cfg_.defaultGroundEffectMinFactor;
		wingPolar.buffetClAmplitude = cfg_.enablePostStallBuffet ? cfg_.defaultBuffetClAmplitude : 0.0f;
		wingPolar.buffetStrouhalNumber = cfg_.defaultBuffetStrouhalNumber;

		const float spanOffsets[4] = { 1.6f, 3.6f, -1.6f, -3.6f };
		const uint32_t ctrls[4] = { kFlightCtrlFlap, kFlightCtrlAileronLeft, kFlightCtrlFlap,
									kFlightCtrlAileronRight };
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			AeroSurfaceElement e{};
			e.localPosM = FlightVec3{ 0.1f, spanOffsets[i], 0.0f };
			e.localChordDir = FlightVec3{ 1.0f, 0.0f, 0.0f };
			e.localLiftNormal = FlightVec3{ 0.0f, 0.0f, 1.0f };
			e.areaM2 = 3.6f;
			e.chordM = 1.45f;
			e.wingspanM = 10.4f;
			e.incidenceRad = 0.03f;
			e.controlKind = ctrls[i];
			e.maxDeflectionRad = 0.35f;
			e.polar = wingPolar;
			(void)addAeroSurface( e );
		}

		AeroSurfaceElement hTail{};
		hTail.localPosM = FlightVec3{ -4.6f, 0.0f, 0.25f };
		hTail.localChordDir = FlightVec3{ 1.0f, 0.0f, 0.0f };
		hTail.localLiftNormal = FlightVec3{ 0.0f, 0.0f, 1.0f };
		hTail.areaM2 = 2.4f;
		hTail.chordM = 0.9f;
		hTail.wingspanM = 3.2f;
		hTail.incidenceRad = -0.015f;
		hTail.controlKind = kFlightCtrlElevator;
		hTail.maxDeflectionRad = 0.42f;
		hTail.polar = wingPolar;
		hTail.polar.zeroLiftAlphaRad = 0.0f;
		hTail.polar.cm0 = 0.0f;
		hTail.polar.aspectRatio = 4.5f;
		(void)addAeroSurface( hTail );

		AeroSurfaceElement vFin{};
		vFin.localPosM = FlightVec3{ -4.8f, 0.0f, 0.85f };
		vFin.localChordDir = FlightVec3{ 1.0f, 0.0f, 0.0f };
		vFin.localLiftNormal = FlightVec3{ 0.0f, 1.0f, 0.0f };
		vFin.areaM2 = 1.8f;
		vFin.chordM = 1.0f;
		vFin.wingspanM = 1.8f;
		vFin.incidenceRad = 0.0f;
		vFin.controlKind = kFlightCtrlRudder;
		vFin.maxDeflectionRad = 0.45f;
		vFin.polar = wingPolar;
		vFin.polar.zeroLiftAlphaRad = 0.0f;
		vFin.polar.cm0 = 0.0f;
		vFin.polar.aspectRatio = 3.6f;
		(void)addAeroSurface( vFin );
	}

	[[nodiscard]] float airDensityAtAltitude( float altitudeM ) const noexcept {
		const float z = std::max( 0.0f, altitudeM );
		return cfg_.seaLevelAirDensityKgM3 * std::exp( -z / std::max( 1000.0f, cfg_.atmosphereScaleHeightM ) );
	}

	// Evaluate all blade-element surfaces without mutating kinematics (0 steady-state allocs).
	[[nodiscard]] FixedWingTelemetry evaluateForces( const FixedWingControlInput& ctrl,
													 const AeroWindShearField& wind,
													 float groundHeightM = 0.0f ) const noexcept {
		using namespace flight_detail;
		FixedWingTelemetry tel{};
		if ( !active_ || elementCount_ == 0u ) {
			return tel;
		}
		const float rho = airDensityAtAltitude( positionM_.z );
		const FlightVec3 vCoMBody = qRotateInv( orientation_, velocityMps_ );
		tel.airspeedMps = vLen( vSub( velocityMps_, wind.sampleWindMps( positionM_, simTimeSec_ ) ) );

		float areaSum = 0.0f;
		float clAreaSum = 0.0f;
		float geAreaSum = 0.0f;

		for ( uint32_t i = 0u; i < elementCount_; ++i ) {
			const AeroSurfaceElement& el = elements_[i];
			const FlightVec3 elemWorldPos = vAdd( positionM_, qRotate( orientation_, el.localPosM ) );
			const FlightVec3 windWorld = wind.sampleWindMps( elemWorldPos, simTimeSec_ );
			const FlightVec3 windBody = qRotateInv( orientation_, windWorld );

			const FlightVec3 elemVelBody = vAdd( vCoMBody, vCross( angularVelBodyRadS_, el.localPosM ) );
			// Relative airspeed moving past the airfoil in body frame.
			const FlightVec3 vAirBody = vSub( elemVelBody, windBody );

			const FlightVec3 chordDir = vNormalizeOr( el.localChordDir, vMake( 1.0f, 0.0f, 0.0f ) );
			const FlightVec3 liftNormal = vNormalizeOr( el.localLiftNormal, vMake( 0.0f, 0.0f, 1.0f ) );

			const float vChord = vDot( vAirBody, chordDir );
			const float vNormal = vDot( vAirBody, liftNormal );
			const float vPlaneSq = vChord * vChord + vNormal * vNormal;
			if ( vPlaneSq <= 1.0e-4f ) {
				continue;
			}
			const float vPlane = fSqrt( vPlaneSq );
			// Positive AoA when air comes from below the chord line (vNormal < 0 when flying level nose-up).
			const float alpha = fAtan2( -vNormal, vChord ) + el.incidenceRad;

			float deflectionRad = 0.0f;
			float flap = 0.0f;
			float spoiler = 0.0f;
			if ( el.controlKind == kFlightCtrlAileronLeft ) {
				deflectionRad = std::clamp( ctrl.aileronCmd, -1.0f, 1.0f ) * el.maxDeflectionRad;
			} else if ( el.controlKind == kFlightCtrlAileronRight ) {
				deflectionRad = -std::clamp( ctrl.aileronCmd, -1.0f, 1.0f ) * el.maxDeflectionRad;
			} else if ( el.controlKind == kFlightCtrlElevator ) {
				deflectionRad = std::clamp( ctrl.elevatorCmd, -1.0f, 1.0f ) * el.maxDeflectionRad;
			} else if ( el.controlKind == kFlightCtrlRudder ) {
				deflectionRad = std::clamp( ctrl.rudderCmd, -1.0f, 1.0f ) * el.maxDeflectionRad;
			} else if ( el.controlKind == kFlightCtrlFlap ) {
				flap = std::clamp( ctrl.flap01, 0.0f, 1.0f );
			} else if ( el.controlKind == kFlightCtrlSpoiler ) {
				spoiler = std::clamp( ctrl.spoiler01, 0.0f, 1.0f );
			}

			const float aglM = cfg_.enableGroundEffect ? std::max( 0.0f, elemWorldPos.z - groundHeightM ) : 10000.0f;
			const AirfoilPolar360Output af = evaluateAirfoilPolar360(
				el.polar, alpha, deflectionRad, flap, spoiler, aglM, el.wingspanM, vPlane, el.chordM, simTimeSec_ );

			const float qS = 0.5f * rho * vPlaneSq * el.areaM2;
			const float liftMag = qS * af.clTotal;
			const float dragMag = qS * af.cdTotal;
			const float inducedDragMag = qS * af.cdInduced;
			const float pitchMomentMag = qS * el.chordM * af.cmTotal;

			// In-plane drag direction opposes vAirBody projection; lift is orthogonal in (chord, liftNormal) plane.
			// Right-handed Z-up (+X nose, +Y port, +Z up): spanAxis = liftNormal x chordDir (+Y for wings),
			// dragDirBody = -vAirHat (-X in forward flight), so spanAxis x dragDirBody = +liftNormal (+Z up).
			const FlightVec3 vInPlane = vAdd( vScale( chordDir, vChord ), vScale( liftNormal, vNormal ) );
			const FlightVec3 dragDirBody = vScale( vInPlane, -fDiv( 1.0f, vPlane ) );
			const FlightVec3 spanAxis = vNormalizeOr( vCross( liftNormal, chordDir ), vMake( 0.0f, 1.0f, 0.0f ) );
			const FlightVec3 liftDirBody = vNormalizeOr( vCross( spanAxis, dragDirBody ), liftNormal );

			const FlightVec3 fBody = vAdd( vScale( liftDirBody, liftMag ), vScale( dragDirBody, dragMag ) );
			const FlightVec3 fWorld = qRotate( orientation_, fBody );
			// Standard aerodynamic convention: negative C_m is nose-down, which is positive torque about +spanAxis (+Y).
			const FlightVec3 tauBody =
				vAdd( vCross( el.localPosM, fBody ), vScale( spanAxis, -pitchMomentMag ) );

			tel.totalAeroForceWorldN = vAdd( tel.totalAeroForceWorldN, fWorld );
			tel.totalAeroTorqueBodyNm = vAdd( tel.totalAeroTorqueBodyNm, tauBody );
			tel.totalLiftN += liftMag;
			tel.totalDragN += dragMag;
			tel.totalInducedDragN += inducedDragMag;
			tel.maxStallFactor01 = std::max( tel.maxStallFactor01, af.stallFactor01 );
			tel.maxBuffetIntensity01 = std::max( tel.maxBuffetIntensity01, af.buffetIntensity01 );
			areaSum += el.areaM2;
			clAreaSum += af.clTotal * el.areaM2;
			geAreaSum += af.groundEffectFactor * el.areaM2;
		}
		if ( areaSum > 1.0e-5f ) {
			tel.meanCl = clAreaSum / areaSum;
			tel.meanGroundEffectFactor = geAreaSum / areaSum;
		}
		return tel;
	}

	// Integrate 6-DOF aircraft motion for one fixed step (0 steady-state heap allocations).
	void stepFixed( const FixedWingControlInput& ctrl, const AeroWindShearField& wind, float dtSec = -1.0f,
					float groundHeightM = 0.0f ) noexcept {
		using namespace flight_detail;
		if ( !active_ ) {
			return;
		}
		const float dt = ( dtSec > 0.0f ) ? dtSec : cfg_.fixedTimeStepSec;
		lastTelemetry_ = evaluateForces( ctrl, wind, groundHeightM );

		const float thrustN = std::clamp( ctrl.throttle01, 0.0f, 1.0f ) * maxThrustN_;
		const FlightVec3 thrustWorld = qRotate( orientation_, vMake( thrustN, 0.0f, 0.0f ) );
		const FlightVec3 netForceWorld = vAdd( lastTelemetry_.totalAeroForceWorldN, thrustWorld );

		const float invM = 1.0f / massKg_;
		const FlightVec3 accelWorld = vMake( netForceWorld.x * invM, netForceWorld.y * invM,
											 netForceWorld.z * invM - cfg_.gravityMps2 );
		velocityMps_ = vAdd( velocityMps_, vScale( accelWorld, dt ) );
		positionM_ = vAdd( positionM_, vScale( velocityMps_, dt ) );
		if ( positionM_.z < groundHeightM ) {
			positionM_.z = groundHeightM;
			if ( velocityMps_.z < 0.0f ) {
				velocityMps_.z = 0.0f;
			}
		}

		const FlightVec3 w = angularVelBodyRadS_;
		const FlightVec3 iw = vMake( inertiaDiagKgM2_.x * w.x, inertiaDiagKgM2_.y * w.y, inertiaDiagKgM2_.z * w.z );
		const FlightVec3 netTau = vSub( lastTelemetry_.totalAeroTorqueBodyNm, vCross( w, iw ) );
		const FlightVec3 alphaBody =
			vMake( netTau.x / inertiaDiagKgM2_.x, netTau.y / inertiaDiagKgM2_.y, netTau.z / inertiaDiagKgM2_.z );
		angularVelBodyRadS_ = vAdd( w, vScale( alphaBody, dt ) );

		const float wMag = vLen( angularVelBodyRadS_ );
		const float halfTheta = 0.5f * wMag * dt;
		FlightQuat dq = qIdentity();
		if ( halfTheta > 1.0e-7f ) {
			const float s = fDiv( fSin( halfTheta ), 2.0f * halfTheta ) * dt;
			dq.x = angularVelBodyRadS_.x * s;
			dq.y = angularVelBodyRadS_.y * s;
			dq.z = angularVelBodyRadS_.z * s;
			dq.w = fCos( halfTheta );
		} else {
			dq.x = 0.5f * angularVelBodyRadS_.x * dt;
			dq.y = 0.5f * angularVelBodyRadS_.y * dt;
			dq.z = 0.5f * angularVelBodyRadS_.z * dt;
			dq.w = 1.0f;
		}
		orientation_ = qNormalize( qMul( orientation_, dq ) );
		simTimeSec_ += dt;
	}

	[[nodiscard]] FlightVec3 positionM() const noexcept { return positionM_; }
	[[nodiscard]] FlightVec3 velocityMps() const noexcept { return velocityMps_; }
	[[nodiscard]] FlightQuat orientation() const noexcept { return orientation_; }
	[[nodiscard]] const FixedWingTelemetry& lastTelemetry() const noexcept { return lastTelemetry_; }
};

// ============================================================================
// Rotorcraft BEMT + VRS + Autorotation Host Solver
// ============================================================================
class RotorcraftBemtSolver {
	FlightAndAeroSurfacePhysicsConfig cfg_{};
	RotorcraftBemtParams params_{};
	float massKg_ = 2200.0f;
	float rotorOmegaRadS_ = 38.0f;
	float altitudeM_ = 120.0f;
	float climbVelMps_ = 0.0f;
	float forwardSpeedMps_ = 0.0f;
	float simTimeSec_ = 0.0f;
	RotorcraftBemtOutput lastOutput_{};
	bool active_ = false;

public:
	RotorcraftBemtSolver() noexcept = default;

	void init( const FlightAndAeroSurfacePhysicsConfig& cfg, RotorcraftBemtParams params = {} ) noexcept {
		cfg_ = cfg;
		params_ = params;
		params_.vrsAdvanceWashoutRatio = cfg.vrsAdvanceWashoutRatio;
		params_.vrsMaxThrustLossFrac = cfg.vrsMaxThrustLossFrac;
		params_.vrsShudderTorqueNm = cfg.enableRotorVrsShudder ? cfg.vrsShudderTorqueNm : 0.0f;
		rotorOmegaRadS_ = params_.nominalOmegaRadS;
		altitudeM_ = 120.0f;
		climbVelMps_ = 0.0f;
		forwardSpeedMps_ = 0.0f;
		simTimeSec_ = 0.0f;
		lastOutput_ = RotorcraftBemtOutput{};
		active_ = cfg.enabled;
	}

	void setState( float massKg, float altitudeM, float climbVelMps, float forwardSpeedMps,
				   float rotorOmegaRadS ) noexcept {
		massKg_ = std::max( 50.0f, massKg );
		altitudeM_ = altitudeM;
		climbVelMps_ = climbVelMps;
		forwardSpeedMps_ = forwardSpeedMps;
		rotorOmegaRadS_ = std::clamp( rotorOmegaRadS, cfg_.rotorMinOmegaRadS, cfg_.rotorMaxOmegaRadS );
	}

	[[nodiscard]] RotorcraftBemtOutput stepFixed( RotorcraftControlInput ctrl, float dtSec = -1.0f,
												  bool integrateVerticalKinematics = true ) noexcept {
		if ( !active_ ) {
			return RotorcraftBemtOutput{};
		}
		const float dt = ( dtSec > 0.0f ) ? dtSec : cfg_.fixedTimeStepSec;
		ctrl.simTimeSec = simTimeSec_;
		ctrl.climbVelMps = climbVelMps_;
		ctrl.forwardSpeedMps = forwardSpeedMps_;
		ctrl.altitudeAboveGroundM = std::max( 0.0f, altitudeM_ );
		ctrl.airDensityKgM3 =
			cfg_.seaLevelAirDensityKgM3 *
			std::exp( -std::max( 0.0f, altitudeM_ ) / std::max( 1000.0f, cfg_.atmosphereScaleHeightM ) );

		const float weightN = massKg_ * cfg_.gravityMps2;
		lastOutput_ = evaluateRotorcraftBemt( params_, ctrl, rotorOmegaRadS_, weightN );

		const float invI = 1.0f / std::max( 10.0f, params_.rotorInertiaKgM2 );
		rotorOmegaRadS_ = std::clamp( rotorOmegaRadS_ + lastOutput_.netRotorTorqueNm * invI * dt,
									  cfg_.rotorMinOmegaRadS, cfg_.rotorMaxOmegaRadS );

		if ( integrateVerticalKinematics ) {
			// Vertical fuselage drag opposes rapid vertical descent/climb.
			const float dragZ = -0.5f * ctrl.airDensityKgM3 * 2.2f * climbVelMps_ * std::fabs( climbVelMps_ );
			const float az = ( lastOutput_.thrustN + dragZ - weightN ) / massKg_;
			climbVelMps_ += az * dt;
			altitudeM_ = std::max( 0.0f, altitudeM_ + climbVelMps_ * dt );
		}
		simTimeSec_ += dt;
		return lastOutput_;
	}

	[[nodiscard]] float rotorOmegaRadS() const noexcept { return rotorOmegaRadS_; }
	[[nodiscard]] float altitudeM() const noexcept { return altitudeM_; }
	[[nodiscard]] float climbVelMps() const noexcept { return climbVelMps_; }
	[[nodiscard]] const RotorcraftBemtOutput& lastOutput() const noexcept { return lastOutput_; }
};

// ============================================================================
// Deformable Aerodynamic Sail, Cloak, Glider & Parachute Solver
// (`AeroClothPatchSolver`) — Zero Steady-State Allocations!
// ============================================================================
struct AeroClothVertex {
	FlightVec3 posM{ 0.0f, 0.0f, 0.0f };
	FlightVec3 prevPosM{ 0.0f, 0.0f, 0.0f };
	FlightVec3 velMps{ 0.0f, 0.0f, 0.0f };
	FlightVec3 forceAccumN{ 0.0f, 0.0f, 0.0f };
	float invMass = 1.0f; // 0.0f = pinned anchor (mast, boom, shroud riser, collar)
};

struct AeroClothTriangle {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
};

struct AeroClothConstraint {
	uint32_t a = 0u;
	uint32_t b = 0u;
	float restLengthM = 1.0f;
	float compliance = 1.0e-4f;
};

struct AeroClothTelemetry {
	FlightVec3 totalAeroForceN{ 0.0f, 0.0f, 0.0f };
	FlightVec3 totalDragForceN{ 0.0f, 0.0f, 0.0f };
	FlightVec3 totalLiftForceN{ 0.0f, 0.0f, 0.0f };
	float downwindDragN = 0.0f;
	float lateralTackingLiftN = 0.0f;
	float verticalLiftN = 0.0f;
	float maxBillowDeflectionM = 0.0f;
	float meanBillowPressurePa = 0.0f;
	float totalAreaM2 = 0.0f;
};

class AeroClothPatchSolver {
	FlightAndAeroSurfacePhysicsConfig cfg_{};
	AeroClothMaterialParams mat_{};
	uint32_t patchKind_ = kAeroClothSail;
	std::vector<AeroClothVertex> verts_{};
	std::vector<FlightVec3> restPositions_{};
	std::vector<AeroClothTriangle> tris_{};
	std::vector<AeroClothConstraint> constraints_{};
	uint32_t vertCount_ = 0u;
	uint32_t triCount_ = 0u;
	uint32_t constraintCount_ = 0u;
	float simTimeSec_ = 0.0f;
	AeroClothTelemetry lastTelemetry_{};
	bool active_ = false;

	void addConstraintInternal( uint32_t a, uint32_t b, float compliance ) noexcept {
		if ( constraintCount_ >= constraints_.size() || a >= vertCount_ || b >= vertCount_ ) {
			return;
		}
		const FlightVec3 d = flight_detail::vSub( verts_[b].posM, verts_[a].posM );
		AeroClothConstraint c{};
		c.a = a;
		c.b = b;
		c.restLengthM = std::max( 1.0e-4f, flight_detail::vLen( d ) );
		c.compliance = std::max( 0.0f, compliance );
		constraints_[constraintCount_] = c;
		++constraintCount_;
	}

public:
	AeroClothPatchSolver() noexcept = default;

	void init( const FlightAndAeroSurfacePhysicsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return;
		}
		verts_.assign( static_cast<size_t>( cfg_.maxClothVertices ), AeroClothVertex{} );
		restPositions_.assign( static_cast<size_t>( cfg_.maxClothVertices ), FlightVec3{} );
		tris_.assign( static_cast<size_t>( cfg_.maxClothTriangles ), AeroClothTriangle{} );
		constraints_.assign( static_cast<size_t>( cfg_.maxClothConstraints ), AeroClothConstraint{} );
		vertCount_ = 0u;
		triCount_ = 0u;
		constraintCount_ = 0u;
		simTimeSec_ = 0.0f;
		lastTelemetry_ = AeroClothTelemetry{};
		active_ = true;
	}

	void shutdown() noexcept {
		verts_.clear();
		verts_.shrink_to_fit();
		restPositions_.clear();
		restPositions_.shrink_to_fit();
		tris_.clear();
		tris_.shrink_to_fit();
		constraints_.clear();
		constraints_.shrink_to_fit();
		vertCount_ = 0u;
		triCount_ = 0u;
		constraintCount_ = 0u;
		active_ = false;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }

	[[nodiscard]] size_t residentCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return verts_.capacity() * sizeof( AeroClothVertex ) +
			   restPositions_.capacity() * sizeof( FlightVec3 ) +
			   tris_.capacity() * sizeof( AeroClothTriangle ) +
			   constraints_.capacity() * sizeof( AeroClothConstraint );
	}

	// Build a pre-allocated rectangular sail/cloak/glider/parachute grid patch (0 heap allocs after init!).
	bool buildGridPatch( uint32_t nx, uint32_t ny, float widthM, float heightM, FlightVec3 originM,
						 FlightVec3 axisU, FlightVec3 axisV, uint32_t patchKind,
						 AeroClothMaterialParams mat ) noexcept {
		if ( !active_ || nx < 2u || ny < 2u ) {
			return false;
		}
		const uint32_t neededVerts = nx * ny;
		const uint32_t neededTris = ( nx - 1u ) * ( ny - 1u ) * 2u;
		const uint32_t neededConstraints =
			( nx - 1u ) * ny + nx * ( ny - 1u ) + ( nx - 1u ) * ( ny - 1u ) * 2u;
		if ( neededVerts > verts_.size() || neededTris > tris_.size() || neededConstraints > constraints_.size() ) {
			return false;
		}

		patchKind_ = patchKind;
		mat_ = mat;
		vertCount_ = neededVerts;
		triCount_ = 0u;
		constraintCount_ = 0u;

		const FlightVec3 uDir = flight_detail::vNormalizeOr( axisU, FlightVec3{ 1.0f, 0.0f, 0.0f } );
		const FlightVec3 vDir = flight_detail::vNormalizeOr( axisV, FlightVec3{ 0.0f, 0.0f, 1.0f } );
		const float cellMass =
			std::max( 0.01f, ( widthM * heightM * std::max( 0.05f, mat.areaDensityKgM2 ) ) /
								 static_cast<float>( neededVerts ) );

		for ( uint32_t j = 0u; j < ny; ++j ) {
			const float fv = static_cast<float>( j ) / static_cast<float>( ny - 1u );
			for ( uint32_t i = 0u; i < nx; ++i ) {
				const float fu = static_cast<float>( i ) / static_cast<float>( nx - 1u );
				const uint32_t idx = j * nx + i;
				const FlightVec3 pos = flight_detail::vAdd(
					originM, flight_detail::vAdd( flight_detail::vScale( uDir, ( fu - 0.5f ) * widthM ),
												  flight_detail::vScale( vDir, ( fv - 0.5f ) * heightM ) ) );
				bool pinned = false;
				if ( patchKind == kAeroClothSail ) {
					// Pin luff (leading mast edge i==0), boom clew (nx-1, 0), and gaff peak (nx-1, ny-1)
					// to hold sail trim across the full height while letting the belly and leech billow freely.
					pinned = ( i == 0u ) || ( i + 1u == nx && ( j == 0u || j + 1u == ny ) );
				} else if ( patchKind == kAeroClothCloak ) {
					// Pin top collar edge (j == ny-1).
					pinned = ( j + 1u == ny );
				} else if ( patchKind == kAeroClothGliderWing ) {
					// Pin leading spar edge (j == 0) and central keel rib.
					pinned = ( j == 0u ) || ( i == nx / 2u );
				} else {
					// Parachute canopy: pin outer perimeter shroud-line attachment corners.
					pinned = ( i == 0u || i + 1u == nx ) && ( j == 0u || j + 1u == ny );
				}

				AeroClothVertex v{};
				v.posM = pos;
				v.prevPosM = pos;
				v.velMps = FlightVec3{ 0.0f, 0.0f, 0.0f };
				v.forceAccumN = FlightVec3{ 0.0f, 0.0f, 0.0f };
				v.invMass = pinned ? 0.0f : ( 1.0f / cellMass );
				verts_[idx] = v;
				restPositions_[idx] = pos;
			}
		}

		for ( uint32_t j = 0u; j + 1u < ny; ++j ) {
			for ( uint32_t i = 0u; i + 1u < nx; ++i ) {
				const uint32_t v00 = j * nx + i;
				const uint32_t v10 = v00 + 1u;
				const uint32_t v01 = v00 + nx;
				const uint32_t v11 = v01 + 1u;
				tris_[triCount_++] = AeroClothTriangle{ v00, v10, v11 };
				tris_[triCount_++] = AeroClothTriangle{ v00, v11, v01 };
			}
		}

		// Structural + shear XPBD distance constraints.
		for ( uint32_t j = 0u; j < ny; ++j ) {
			for ( uint32_t i = 0u; i < nx; ++i ) {
				const uint32_t v00 = j * nx + i;
				if ( i + 1u < nx ) {
					addConstraintInternal( v00, v00 + 1u, 1.0e-5f );
				}
				if ( j + 1u < ny ) {
					addConstraintInternal( v00, v00 + nx, 1.0e-5f );
				}
				if ( i + 1u < nx && j + 1u < ny ) {
					addConstraintInternal( v00, v00 + nx + 1u, 5.0e-5f );
					addConstraintInternal( v00 + 1u, v00 + nx, 5.0e-5f );
				}
			}
		}
		return true;
	}

	// Step deformable aero cloth under live 3D wind shear + gravity + XPBD constraints (0 steady-state allocs).
	[[nodiscard]] AeroClothTelemetry stepFixed( const AeroWindShearField& wind, float dtSec = -1.0f,
												FlightVec3 bulkCarrierVelMps = { 0.0f, 0.0f, 0.0f } ) noexcept {
		using namespace flight_detail;
		AeroClothTelemetry tel{};
		if ( !active_ || vertCount_ == 0u || triCount_ == 0u ) {
			return tel;
		}
		const float dt = ( dtSec > 0.0f ) ? dtSec : cfg_.fixedTimeStepSec;
		const float dt2 = dt * dt;

		for ( uint32_t i = 0u; i < vertCount_; ++i ) {
			verts_[i].forceAccumN = vMake( 0.0f, 0.0f, 0.0f );
		}

		FlightVec3 refWindDir = vNormalizeOr( wind.baseWindMps, vMake( 1.0f, 0.0f, 0.0f ) );
		if ( vLenSq( bulkCarrierVelMps ) > 1.0e-4f ) {
			refWindDir = vNormalizeOr( vSub( wind.baseWindMps, bulkCarrierVelMps ), refWindDir );
		}
		const FlightVec3 latAxis = vNormalizeOr( vCross( vMake( 0.0f, 0.0f, 1.0f ), refWindDir ), vMake( 0.0f, 1.0f, 0.0f ) );

		float billowPressureAreaSum = 0.0f;
		for ( uint32_t t = 0u; t < triCount_; ++t ) {
			const AeroClothTriangle tri = tris_[t];
			const AeroClothVertex& v0 = verts_[tri.i0];
			const AeroClothVertex& v1 = verts_[tri.i1];
			const AeroClothVertex& v2 = verts_[tri.i2];

			const FlightVec3 centroid = vScale( vAdd( vAdd( v0.posM, v1.posM ), v2.posM ), 1.0f / 3.0f );
			const FlightVec3 triVel =
				vAdd( bulkCarrierVelMps, vScale( vAdd( vAdd( v0.velMps, v1.velMps ), v2.velMps ), 1.0f / 3.0f ) );
			const FlightVec3 localWind = wind.sampleWindMps( centroid, simTimeSec_ );
			const AeroClothTriangleForce tf =
				evaluateAeroClothTriangle( v0.posM, v1.posM, v2.posM, triVel, localWind, mat_ );

			const FlightVec3 fVert = vScale( tf.totalForceN, 1.0f / 3.0f );
			verts_[tri.i0].forceAccumN = vAdd( verts_[tri.i0].forceAccumN, fVert );
			verts_[tri.i1].forceAccumN = vAdd( verts_[tri.i1].forceAccumN, fVert );
			verts_[tri.i2].forceAccumN = vAdd( verts_[tri.i2].forceAccumN, fVert );

			tel.totalAeroForceN = vAdd( tel.totalAeroForceN, tf.totalForceN );
			tel.totalDragForceN = vAdd( tel.totalDragForceN, tf.dragForceN );
			tel.totalLiftForceN = vAdd( tel.totalLiftForceN, tf.liftForceN );
			tel.totalAreaM2 += tf.areaM2;
			billowPressureAreaSum += tf.billowingPressurePa * tf.areaM2;
		}

		// Semi-implicit prediction + XPBD structural/shear distance relaxation.
		const float damp = std::exp( -cfg_.clothVelocityDampingPerS * dt );
		for ( uint32_t i = 0u; i < vertCount_; ++i ) {
			AeroClothVertex& v = verts_[i];
			v.prevPosM = v.posM;
			if ( v.invMass <= 0.0f ) {
				v.velMps = vMake( 0.0f, 0.0f, 0.0f );
				continue;
			}
			const FlightVec3 accel = vMake( v.forceAccumN.x * v.invMass, v.forceAccumN.y * v.invMass,
											v.forceAccumN.z * v.invMass - cfg_.gravityMps2 );
			v.velMps = vScale( vAdd( v.velMps, vScale( accel, dt ) ), damp );
			v.posM = vAdd( v.posM, vScale( v.velMps, dt ) );
		}

		const uint32_t iters = std::max( 1u, cfg_.clothSolverIterations );
		for ( uint32_t it = 0u; it < iters; ++it ) {
			for ( uint32_t ci = 0u; ci < constraintCount_; ++ci ) {
				const AeroClothConstraint& c = constraints_[ci];
				AeroClothVertex& va = verts_[c.a];
				AeroClothVertex& vb = verts_[c.b];
				const float wSum = va.invMass + vb.invMass;
				if ( wSum <= 0.0f ) {
					continue;
				}
				const FlightVec3 delta = vSub( vb.posM, va.posM );
				const float dist = vLen( delta );
				if ( dist <= 1.0e-7f ) {
					continue;
				}
				const float err = dist - c.restLengthM;
				const float alphaTilde = c.compliance / std::max( 1.0e-9f, dt2 );
				const float corr = err / ( wSum + alphaTilde );
				const FlightVec3 nDir = vScale( delta, 1.0f / dist );
				if ( va.invMass > 0.0f ) {
					va.posM = vAdd( va.posM, vScale( nDir, corr * va.invMass ) );
				}
				if ( vb.invMass > 0.0f ) {
					vb.posM = vSub( vb.posM, vScale( nDir, corr * vb.invMass ) );
				}
			}
		}

		float maxDefl = 0.0f;
		const float invDt = 1.0f / std::max( 1.0e-5f, dt );
		for ( uint32_t i = 0u; i < vertCount_; ++i ) {
			AeroClothVertex& v = verts_[i];
			if ( v.invMass > 0.0f ) {
				v.velMps = vScale( vSub( v.posM, v.prevPosM ), invDt );
				maxDefl = std::max( maxDefl, vLen( vSub( v.posM, restPositions_[i] ) ) );
			}
		}

		tel.downwindDragN = vDot( tel.totalAeroForceN, refWindDir );
		tel.lateralTackingLiftN = std::fabs( vDot( tel.totalLiftForceN, latAxis ) );
		tel.verticalLiftN = tel.totalAeroForceN.z;
		tel.maxBillowDeflectionM = maxDefl;
		tel.meanBillowPressurePa = ( tel.totalAreaM2 > 1.0e-5f ) ? ( billowPressureAreaSum / tel.totalAreaM2 ) : 0.0f;

		simTimeSec_ += dt;
		lastTelemetry_ = tel;
		return tel;
	}

	[[nodiscard]] uint32_t patchKind() const noexcept { return patchKind_; }
	[[nodiscard]] std::span<const AeroClothVertex> vertices() const noexcept {
		return std::span<const AeroClothVertex>( verts_.data(), vertCount_ );
	}
	[[nodiscard]] const AeroClothTelemetry& lastTelemetry() const noexcept { return lastTelemetry_; }
};

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_HPP_INCLUDED
