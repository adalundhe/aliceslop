#pragma once
#ifndef ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_HPP_INCLUDED

// Pure C++20 deterministic fixed-step multi-domain vehicle and machinery dynamics:
//   1. Wheeled vehicles (Pacejka MF6.2 combined-slip, suspension/ARB, Ackermann,
//      engine/turbo/clutch/gearbox/differentials, ABS/TCS/ESP).
//   2. Tracked / armored vehicles (multi-roadwheel bogies, skid/neutral-turn, Bekker-Wong sinkage).
//   3. Aviation (fixed-wing thin-airfoil lift/drag/stall + rotorcraft BEMT & vortex ring state).
//   4. Watercraft (Archimedes panels, Savitsky Froude planing, hydrofoils, waterjet/prop/rudder).
//   5. Mechanical machinery (gear trains, belt drives, cable winches, hydraulic/pneumatic pistons, flywheels).
//
// Header-only C++20 engine module: 0 B allocated when disabled,
// 0 steady-state heap allocations per step, optional PhysicalFieldBus integration.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Physics/Vehicles/VehicleAndMachineryDynamics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::vehicles {

// Strict mirrored JSON configuration
// (`Engine/Config/Physics/Vehicles/vehicle_and_machinery_dynamics_config.json`).
struct VehicleAndMachineryDynamicsConfig {
	bool enabled = true;
	bool enablePhysicalFieldBusIntegration = true;
	bool enableSurfaceWetnessFromFieldBus = true;
	bool enableAeroBlastFromFieldBus = true;
	bool enableWaterCurrentFromFieldBus = true;

	float fixedTimeStepSec = 1.0f / 120.0f;
	uint32_t maxSubstepsPerCall = 8u;
	float gravityMps2 = kVehicleStdGravityMps2;
	float defaultAirDensityKgM3 = 1.225f;
	float defaultWaterDensityKgM3 = 1025.0f;

	uint32_t maxWheeledVehicles = 16u;
	uint32_t maxTrackedVehicles = 8u;
	uint32_t maxFixedWingAircraft = 8u;
	uint32_t maxRotorcraft = 8u;
	uint32_t maxWatercraft = 8u;
	uint32_t maxGearTrains = 16u;
	uint32_t maxBeltDrives = 16u;
	uint32_t maxCableWinches = 16u;
	uint32_t maxLinearPistons = 16u;
	uint32_t maxFlywheels = 16u;

	float frictionDryAsphalt = 1.0f;
	float frictionWetAsphalt = 0.65f;
	float frictionGravel = 0.58f;
	float frictionMud = 0.36f;
	float frictionSnow = 0.30f;
	float frictionIce = 0.14f;

	float absTargetSlipRatio = 0.11f;
	float absReleaseGain = 8.0f;
	float tcsTargetSlipRatio = 0.14f;
	float espYawRateDeadbandRadS = 0.08f;
	float espBrakeGain = 2400.0f;
	float espUndersteerGradient = 0.0025f;
	float tireRelaxationMinSpeedMps = 1.5f;

	float mudSinkageWetnessSoftening = 0.55f;
	float trackSlewingFrictionScale = 0.72f;

	float vrsAdvanceWashoutSpeedRatio = 0.35f;
	float vrsMaxThrustLossFraction = 0.42f;
	float airfoilPostStallBlendRad = 0.08f;

	float planingFroudeOnset = 0.50f;
	float planingFroudeFull = 1.25f;
	float waveSlamDampingCoeff = 0.85f;
	float hydrofoilVentilationDepthChords = 0.60f;

	float hydraulicOilBulkModulusPa = 1.5e9f;
	float pneumaticPolytropicGamma = 1.4f;
	float gearMeshDefaultStiffnessNmRad = 18000.0f;
	float gearMeshDefaultDampingNmsRad = 45.0f;

	[[nodiscard]] bool operator==( const VehicleAndMachineryDynamicsConfig& ) const noexcept = default;

	[[nodiscard]] float surfaceFrictionFor( GroundSurfaceKind kind ) const noexcept {
		switch ( kind ) {
			case kGroundSurfaceDryAsphalt:
				return frictionDryAsphalt;
			case kGroundSurfaceWetAsphalt:
				return frictionWetAsphalt;
			case kGroundSurfaceGravel:
				return frictionGravel;
			case kGroundSurfaceMud:
				return frictionMud;
			case kGroundSurfaceSnow:
				return frictionSnow;
			case kGroundSurfaceIce:
				return frictionIce;
			case kGroundSurfaceCustom:
			default:
				return frictionDryAsphalt;
		}
	}

	[[nodiscard]] static engine::core::ConfigResult<VehicleAndMachineryDynamicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		VehicleAndMachineryDynamicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.enablePhysicalFieldBusIntegration = r.requireBool( "enable_physical_field_bus_integration" );
		c.enableSurfaceWetnessFromFieldBus = r.requireBool( "enable_surface_wetness_from_field_bus" );
		c.enableAeroBlastFromFieldBus = r.requireBool( "enable_aero_blast_from_field_bus" );
		c.enableWaterCurrentFromFieldBus = r.requireBool( "enable_water_current_from_field_bus" );

		c.fixedTimeStepSec = r.requireFloat( "fixed_time_step_sec", 1.0e-4f, 0.05f );
		c.maxSubstepsPerCall = r.requireUint( "max_substeps_per_call", 1u, 64u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", 0.1f, 50.0f );
		c.defaultAirDensityKgM3 = r.requireFloat( "default_air_density_kg_m3", 0.05f, 10.0f );
		c.defaultWaterDensityKgM3 = r.requireFloat( "default_water_density_kg_m3", 500.0f, 1500.0f );

		c.maxWheeledVehicles = r.requireUint( "max_wheeled_vehicles", 0u, 1024u );
		c.maxTrackedVehicles = r.requireUint( "max_tracked_vehicles", 0u, 1024u );
		c.maxFixedWingAircraft = r.requireUint( "max_fixed_wing_aircraft", 0u, 1024u );
		c.maxRotorcraft = r.requireUint( "max_rotorcraft", 0u, 1024u );
		c.maxWatercraft = r.requireUint( "max_watercraft", 0u, 1024u );
		c.maxGearTrains = r.requireUint( "max_gear_trains", 0u, 4096u );
		c.maxBeltDrives = r.requireUint( "max_belt_drives", 0u, 4096u );
		c.maxCableWinches = r.requireUint( "max_cable_winches", 0u, 4096u );
		c.maxLinearPistons = r.requireUint( "max_linear_pistons", 0u, 4096u );
		c.maxFlywheels = r.requireUint( "max_flywheels", 0u, 4096u );

		c.frictionDryAsphalt = r.requireFloat( "friction_dry_asphalt", 0.05f, 2.5f );
		c.frictionWetAsphalt = r.requireFloat( "friction_wet_asphalt", 0.05f, 2.5f );
		c.frictionGravel = r.requireFloat( "friction_gravel", 0.05f, 2.5f );
		c.frictionMud = r.requireFloat( "friction_mud", 0.05f, 2.5f );
		c.frictionSnow = r.requireFloat( "friction_snow", 0.05f, 2.5f );
		c.frictionIce = r.requireFloat( "friction_ice", 0.02f, 2.5f );

		c.absTargetSlipRatio = r.requireFloat( "abs_target_slip_ratio", 0.02f, 0.45f );
		c.absReleaseGain = r.requireFloat( "abs_release_gain", 0.1f, 20.0f );
		c.tcsTargetSlipRatio = r.requireFloat( "tcs_target_slip_ratio", 0.02f, 0.50f );
		c.espYawRateDeadbandRadS = r.requireFloat( "esp_yaw_rate_deadband_rad_s", 0.005f, 1.0f );
		c.espBrakeGain = r.requireFloat( "esp_brake_gain", 0.0f, 20000.0f );
		c.espUndersteerGradient = r.requireFloat( "esp_understeer_gradient", -0.02f, 0.05f );
		c.tireRelaxationMinSpeedMps = r.requireFloat( "tire_relaxation_min_speed_mps", 0.1f, 10.0f );

		c.mudSinkageWetnessSoftening = r.requireFloat( "mud_sinkage_wetness_softening", 0.0f, 0.90f );
		c.trackSlewingFrictionScale = r.requireFloat( "track_slewing_friction_scale", 0.1f, 2.0f );

		c.vrsAdvanceWashoutSpeedRatio = r.requireFloat( "vrs_advance_washout_speed_ratio", 0.08f, 2.0f );
		c.vrsMaxThrustLossFraction = r.requireFloat( "vrs_max_thrust_loss_fraction", 0.0f, 0.85f );
		c.airfoilPostStallBlendRad = r.requireFloat( "airfoil_post_stall_blend_rad", 0.015f, 0.50f );

		c.planingFroudeOnset = r.requireFloat( "planing_froude_onset", 0.1f, 2.0f );
		c.planingFroudeFull = r.requireFloat( "planing_froude_full", 0.2f, 4.0f );
		c.waveSlamDampingCoeff = r.requireFloat( "wave_slam_damping_coeff", 0.0f, 5.0f );
		c.hydrofoilVentilationDepthChords = r.requireFloat( "hydrofoil_ventilation_depth_chords", 0.05f, 3.0f );

		c.hydraulicOilBulkModulusPa = r.requireFloat( "hydraulic_oil_bulk_modulus_pa", 1.0e6f, 1.0e10f );
		c.pneumaticPolytropicGamma = r.requireFloat( "pneumatic_polytropic_gamma", 1.0f, 2.0f );
		c.gearMeshDefaultStiffnessNmRad = r.requireFloat( "gear_mesh_default_stiffness_nm_rad", 10.0f, 1.0e7f );
		c.gearMeshDefaultDampingNmsRad = r.requireFloat( "gear_mesh_default_damping_nms_rad", 0.0f, 1.0e5f );

		if ( r.ok() && c.planingFroudeOnset >= c.planingFroudeFull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "planing_froude_onset",
					"planing_froude_onset must be strictly less than planing_froude_full" );
		}
		if ( r.ok() && c.frictionIce > c.frictionDryAsphalt ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "friction_ice",
					"friction_ice must be <= friction_dry_asphalt" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<VehicleAndMachineryDynamicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<VehicleAndMachineryDynamicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VehicleAndMachineryDynamicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VehicleAndMachineryDynamicsConfig>(
			"Physics/Vehicles/VehicleAndMachineryDynamics" );
	}
};

// Strongly-typed non-swappable handles across vehicle & machinery domains.
template <typename Tag> struct TypedDynamicsHandle {
	uint32_t index = std::numeric_limits<uint32_t>::max();
	uint32_t generation = 0u;

	[[nodiscard]] constexpr bool valid() const noexcept {
		return index != std::numeric_limits<uint32_t>::max() && generation != 0u;
	}
	[[nodiscard]] constexpr bool operator==( const TypedDynamicsHandle& ) const noexcept = default;
};

struct WheeledVehicleTag {};
struct TrackedVehicleTag {};
struct FixedWingTag {};
struct RotorcraftTag {};
struct WatercraftTag {};
struct GearTrainTag {};
struct BeltDriveTag {};
struct CableWinchTag {};
struct LinearPistonTag {};
struct FlywheelTag {};

using WheeledVehicleHandle = TypedDynamicsHandle<WheeledVehicleTag>;
using TrackedVehicleHandle = TypedDynamicsHandle<TrackedVehicleTag>;
using FixedWingHandle = TypedDynamicsHandle<FixedWingTag>;
using RotorcraftHandle = TypedDynamicsHandle<RotorcraftTag>;
using WatercraftHandle = TypedDynamicsHandle<WatercraftTag>;
using GearTrainHandle = TypedDynamicsHandle<GearTrainTag>;
using BeltDriveHandle = TypedDynamicsHandle<BeltDriveTag>;
using CableWinchHandle = TypedDynamicsHandle<CableWinchTag>;
using LinearPistonHandle = TypedDynamicsHandle<LinearPistonTag>;
using FlywheelHandle = TypedDynamicsHandle<FlywheelTag>;

// Zero-allocation surface & water callback contracts.
struct GroundContactSample {
	float heightM = 0.0f;
	VehVec3 normalWorld{ 0.0f, 0.0f, 1.0f };
	GroundSurfaceKind surfaceKind = kGroundSurfaceDryAsphalt;
	float frictionScaleOverride = -1.0f; // < 0 uses config surface table
	BekkerSoilParams soil{};
};

struct WaterSurfaceSample {
	float surfaceHeightM = 0.0f;
	VehVec3 surfaceNormalWorld{ 0.0f, 0.0f, 1.0f };
	VehVec3 currentVelWorldMps{ 0.0f, 0.0f, 0.0f };
	float waterDensityKgM3 = 1025.0f;
	float waveVerticalVelMps = 0.0f;
};

using GroundQueryFn = bool ( * )( void* ctx, VehVec3 worldPosM, GroundContactSample& outSample ) noexcept;
using WaterQueryFn = bool ( * )( void* ctx, VehVec3 worldPosM, WaterSurfaceSample& outSample ) noexcept;

// ============================================================================
// Domain 1: Wheeled Vehicle Specification, Controls & State
// ============================================================================

struct WheelMountSpec {
	VehVec3 mountLocalPosM{ 0.0f, 0.0f, 0.0f };
	float radiusM = 0.33f;
	float inertiaKgM2 = 1.25f;
	float suspensionRestLengthM = 0.38f;
	float suspensionMaxTravelM = 0.24f;
	float springStiffnessNm = 34000.0f;
	float damperBumpNsM = 2800.0f;
	float damperReboundNsM = 4600.0f;
	float arbStiffnessNm = 16000.0f;
	float camberAngleRad = -0.015f;
	float maxBrakeTorqueNm = 2600.0f;
	float maxHandbrakeTorqueNm = 1800.0f;
	uint32_t axleIndex = 0u; // 0 = front, 1 = rear
	bool isLeft = true;
	bool isSteerable = false;
	bool hasHandbrake = false;
	PacejkaMf62Params tire{};
};

struct WheeledVehicleSpec {
	float massKg = 1480.0f;
	VehVec3 inertiaDiagKgM2{ 580.0f, 2350.0f, 2600.0f };
	float wheelbaseM = 2.70f;
	float frontTrackWidthM = 1.60f;
	float ackermannFactor = 1.0f;
	float maxSteerAngleRad = 0.56f;
	float aeroDragCoeff = 0.31f;
	float aeroDownforceCoeff = 0.12f;
	float frontalAreaM2 = 2.20f;
	float chassisMinGroundClearanceM = 0.16f;

	// Engine, turbo, clutch, transmission & differentials
	uint32_t torqueCurveCount = 6u;
	std::array<float, kMaxEngineTorquePoints> torqueCurveRpm{ 850.0f,  2000.0f, 3500.0f,
															  5000.0f, 6500.0f, 7500.0f };
	std::array<float, kMaxEngineTorquePoints> torqueCurveNm{ 165.0f, 240.0f, 310.0f, 330.0f, 295.0f, 235.0f };
	float idleRpm = 850.0f;
	float redlineRpm = 7200.0f;
	float engineInertiaKgM2 = 0.28f;
	float engineBrakingNm = 55.0f;

	float turboMaxBoostBar = 1.1f;
	float turboTorqueGainPerBar = 0.42f;
	float turboSpoolRpm = 1800.0f;
	float turboFullBoostRpm = 3800.0f;
	float turboSpoolTauSec = 0.35f;

	float clutchMaxTorqueNm = 680.0f;
	float clutchViscousGain = 18.0f;

	TransmissionMode transmissionMode = kTransmissionAutomatic;
	uint32_t forwardGearCount = 6u;
	// Index 0 = Reverse, 1 = Neutral, 2.. = Forward 1..N
	std::array<float, kMaxTransmissionGears> gearRatios{ -3.40f, 0.0f,	3.65f, 2.18f, 1.48f,
														 1.12f,	 0.90f, 0.74f, 0.0f,  0.0f };
	float finalDriveRatio = 3.73f;
	float drivetrainEfficiency = 0.90f;
	float autoUpshiftRpm = 6200.0f;
	float autoDownshiftRpm = 2200.0f;
	float shiftDurationSec = 0.14f;

	DrivetrainLayout drivetrainLayout = kDrivetrainRwd;
	float awdFrontTorqueSplit = 0.40f;
	DifferentialKind frontDiffKind = kDifferentialOpen;
	DifferentialKind rearDiffKind = kDifferentialLimitedSlip;
	float lsdPreloadNm = 85.0f;
	float lsdViscousLockingNmS = 45.0f;
	float lockedDiffStiffnessNmS = 350.0f;

	bool enableAbs = true;
	bool enableTcs = true;
	bool enableEsp = true;

	uint32_t wheelCount = 4u;
	std::array<WheelMountSpec, kMaxVehicleWheels> wheels{};
};

struct WheeledVehicleControls {
	float throttle01 = 0.0f;
	float brake01 = 0.0f;
	float handbrake01 = 0.0f;
	float steerCmd = 0.0f; // [-1, +1], +1 = left turn
	float clutchCmd = 0.0f;
	int32_t manualGearRequest = 2; // 0=R, 1=N, 2..=Forward 1..N
};

struct WheelRuntimeState {
	float compressionM = 0.0f;
	float normalLoadN = 0.0f;
	float omegaRadS = 0.0f;
	float steerAngleRad = 0.0f;
	float relaxedKappa = 0.0f;
	float relaxedAlphaRad = 0.0f;
	float effectiveFrictionScale = 1.0f;
	float absModulation01 = 1.0f;
	PacejkaEvalOutput tireForce{};
	bool grounded = false;
};

struct WheeledVehicleState {
	RigidBodyKinematics6D body{};
	float engineRpm = 850.0f;
	float turboBoostBar = 0.0f;
	uint32_t currentGear = 2u;
	float shiftTimerSec = 0.0f;
	float shiftCooldownSec = 0.0f;
	float forwardSpeedMps = 0.0f;
	float lateralSpeedMps = 0.0f;
	float yawRateRadS = 0.0f;
	float referenceYawRateRadS = 0.0f;
	float espYawCorrectionNm = 0.0f;
	bool absActive = false;
	bool tcsActive = false;
	bool espActive = false;
	std::array<WheelRuntimeState, kMaxVehicleWheels> wheels{};
};

// ============================================================================
// Domain 2: Tracked / Armored Vehicle Specification, Controls & State
// ============================================================================

struct TrackedVehicleSpec {
	float massKg = 34000.0f;
	VehVec3 inertiaDiagKgM2{ 42000.0f, 115000.0f, 130000.0f };
	float trackHalfSpanM = 1.45f;
	float trackWidthM = 0.60f;
	float trackContactLengthM = 4.50f;
	float sprocketRadiusM = 0.36f;
	float sprocketInertiaKgM2 = 16.0f;
	float maxTrackDriveTorqueNm = 48000.0f;
	float maxTrackBrakeTorqueNm = 55000.0f;
	float maxTrackSpeedMps = 18.0f;

	uint32_t roadwheelsPerSide = 6u;
	float bogieMountZLocalM = -0.35f;
	float roadwheelRadiusM = 0.32f;
	float bogieRestLengthM = 0.38f;
	float bogieMaxTravelM = 0.30f;
	float bogieSpringStiffnessNm = 260000.0f;
	float bogieDamperBumpNsM = 28000.0f;
	float bogieDamperReboundNsM = 42000.0f;
	float aeroDragAreaM2 = 5.5f;
};

struct TrackedVehicleControls {
	float throttleCmd = 0.0f; // [-1, +1]
	float steerCmd = 0.0f;	  // [-1, +1], +1 = left turn (neutral turn at throttle=0)
	float brake01 = 0.0f;	  // [0, 1]
	bool useDirectTrackDrive = false;
	float leftTrackDrive = 0.0f;  // [-1, +1] when useDirectTrackDrive
	float rightTrackDrive = 0.0f; // [-1, +1] when useDirectTrackDrive
};

struct TrackSideState {
	float sprocketOmegaRadS = 0.0f;
	float beltSpeedMps = 0.0f;
	float totalNormalLoadN = 0.0f;
	float meanGroundPressurePa = 0.0f;
	float sinkageM = 0.0f;
	float compactionResistanceN = 0.0f;
	float longitudinalForceN = 0.0f;
	uint32_t groundedRoadwheels = 0u;
	std::array<float, kMaxTrackRoadwheelsPerSide> roadwheelCompressionM{};
	std::array<float, kMaxTrackRoadwheelsPerSide> roadwheelNormalLoadN{};
};

struct TrackedVehicleState {
	RigidBodyKinematics6D body{};
	TrackSideState leftTrack{};
	TrackSideState rightTrack{};
	float forwardSpeedMps = 0.0f;
	float yawRateRadS = 0.0f;
};

// ============================================================================
// Domain 3A: Fixed-Wing Aircraft Specification, Controls & State
// ============================================================================

struct AeroSurfaceSpec {
	VehVec3 localPosM{ 0.0f, 0.0f, 0.0f };
	VehVec3 chordAxisBody{ 1.0f, 0.0f, 0.0f };
	VehVec3 normalAxisBody{ 0.0f, 0.0f, 1.0f };
	float areaM2 = 8.0f;
	float meanChordM = 1.5f;
	float incidenceRad = 0.0f;
	AeroControlChannel controlChannel = kAeroControlNone;
	float controlGainRad = 0.0f;
	bool hasFlaps = false;
	AirfoilParams airfoil{};
};

struct FixedWingSpec {
	float massKg = 1050.0f;
	VehVec3 inertiaDiagKgM2{ 1285.0f, 1825.0f, 2665.0f };
	AircraftPropulsionKind propulsionKind = kPropulsionPropeller;
	float maxStaticThrustN = 3200.0f;
	float maxPropAirspeedMps = 95.0f;
	VehVec3 thrustLocalPosM{ 1.4f, 0.0f, 0.0f };
	float fuselageDragAreaM2 = 0.36f;
	VehVec3 angularAeroDampingNmS{ 140.0f, 220.0f, 180.0f };
	uint32_t surfaceCount = 4u;
	std::array<AeroSurfaceSpec, kMaxAeroSurfaces> surfaces{};
};

struct FixedWingControls {
	float throttle01 = 0.0f;  // [0, 1]
	float aileronCmd = 0.0f;  // [-1, +1], +1 = roll right
	float elevatorCmd = 0.0f; // [-1, +1], +1 = pull nose up
	float rudderCmd = 0.0f;	  // [-1, +1], +1 = yaw left
	float flap01 = 0.0f;	  // [0, 1]
};

struct FixedWingState {
	RigidBodyKinematics6D body{};
	float airspeedMps = 0.0f;
	float angleOfAttackRad = 0.0f;
	float sideslipRad = 0.0f;
	float totalLiftN = 0.0f;
	float totalDragN = 0.0f;
	float thrustN = 0.0f;
	float maxStallFactor01 = 0.0f;
	bool stalled = false;
	std::array<AirfoilEvalOutput, kMaxAeroSurfaces> surfaceOutputs{};
};

// ============================================================================
// Domain 3B: Rotorcraft (Helicopter BEMT + VRS) Specification, Controls & State
// ============================================================================

struct RotorcraftSpec {
	float massKg = 1600.0f;
	VehVec3 inertiaDiagKgM2{ 2100.0f, 5400.0f, 4600.0f };

	// Main rotor BEMT parameters
	VehVec3 mainRotorHubLocalPosM{ 0.0f, 0.0f, 1.45f };
	float mainRotorRadiusM = 5.20f;
	float mainRotorChordM = 0.36f;
	uint32_t mainRotorBlades = 2u;
	float mainRotorNominalRpm = 390.0f;
	float mainRotorLiftSlopePerRad = 5.73f;
	float mainRotorProfileCd0 = 0.011f;
	float mainRotorTwistRad = -0.07f; // washout from root to tip
	float minCollectiveRad = 0.02f;
	float maxCollectiveRad = 0.28f;
	float maxCyclicTiltRad = 0.16f;
	float hubFlappingMomentStiffnessNmRad = 18000.0f;

	// Anti-torque tail rotor parameters
	VehVec3 tailRotorLocalPosM{ -6.20f, 0.0f, 0.55f };
	float tailRotorMaxThrustN = 2800.0f;
	float yawDamperGainNsM = 900.0f;

	// Fuselage drag and stabilizing angular damping
	float fuselageDragAreaM2 = 1.65f;
	VehVec3 angularDampingNmS{ 1800.0f, 3200.0f, 1200.0f };
};

struct RotorcraftControls {
	float collective01 = 0.0f;	 // [0, 1]
	float cyclicPitchCmd = 0.0f; // [-1, +1], +1 = tilt forward
	float cyclicRollCmd = 0.0f;	 // [-1, +1], +1 = tilt right
	float yawPedalCmd = 0.0f;	 // [-1, +1], +1 = yaw left
	bool enableHeadingHold = true;
};

struct RotorcraftState {
	RigidBodyKinematics6D body{};
	float mainRotorRpm = 390.0f;
	float mainRotorThrustN = 0.0f;
	float mainRotorTorqueNm = 0.0f;
	float mainRotorInducedVelMps = 0.0f;
	float hoverInducedVelMps = 0.0f;
	float tailRotorThrustN = 0.0f;
	float vrsSeverity01 = 0.0f;
	bool inVortexRingState = false;
};

// ============================================================================
// Domain 4: Watercraft (Displacement, Planing & Hydrofoil) Specification & State
// ============================================================================

struct HullBuoyancyPanelSpec {
	VehVec3 localPosM{ 0.0f, 0.0f, 0.0f };
	float areaM2 = 1.0f;
	float volumeM3 = 0.5f;
	float verticalHeightM = 0.65f;
	float slamCoeff = 1.0f;
};

struct HydrofoilSpec {
	VehVec3 localPosM{ 0.0f, 0.0f, -1.0f };
	float areaM2 = 0.80f;
	float meanChordM = 0.30f;
	float incidenceRad = 0.055f;
	float pitchControlGainRad = 0.0f;
	AirfoilParams airfoil{};
};

struct WatercraftSpec {
	float massKg = 2200.0f;
	VehVec3 inertiaDiagKgM2{ 2600.0f, 9500.0f, 10200.0f };
	float waterlineLengthM = 7.0f;
	float beamM = 2.4f;
	float hullKeelLocalZM = -0.45f;
	float deadriseRad = 0.24f;
	float hullStaticTrimRad = 0.05f;
	VehVec3 planingLiftLocalPosM{ 0.35f, 0.0f, -0.35f };
	float hullDragCoeffLong = 0.14f;
	float hullDragCoeffLat = 0.95f;
	float hullDragCoeffVert = 1.10f;
	float heaveLinearDampingPerM2 = 1100.0f;
	VehVec3 angularHydroDampingNmS{ 2400.0f, 6500.0f, 4800.0f };

	WatercraftPropulsionKind propulsionKind = kWaterPropulsionPropeller;
	VehVec3 propulsorLocalPosM{ -3.1f, 0.0f, -0.40f };
	float maxPropThrustN = 9500.0f;
	float maxPropSpeedMps = 28.0f;
	float waterjetMaxMassFlowKgS = 220.0f;
	float waterjetMaxJetVelMps = 34.0f;
	float waterjetMaxVectorAngleRad = 0.42f;

	VehVec3 rudderLocalPosM{ -3.2f, 0.0f, -0.45f };
	float rudderAreaM2 = 0.32f;
	float rudderMaxAngleRad = 0.52f;

	uint32_t panelCount = 0u;
	std::array<HullBuoyancyPanelSpec, kMaxHullPanels> panels{};
	uint32_t foilCount = 0u;
	std::array<HydrofoilSpec, kMaxHydrofoils> foils{};
};

struct WatercraftControls {
	float throttleCmd = 0.0f;  // [-1, +1]
	float rudderCmd = 0.0f;	   // [-1, +1], +1 = turn left
	float foilPitchCmd = 0.0f; // [-1, +1], adjusts controllable foils
};

struct WatercraftState {
	RigidBodyKinematics6D body{};
	float forwardSpeedThroughWaterMps = 0.0f;
	float froudeNumber = 0.0f;
	float planingBlend01 = 0.0f;
	float buoyancyForceN = 0.0f;
	float planingLiftN = 0.0f;
	float hydrofoilLiftN = 0.0f;
	float thrustN = 0.0f;
	float hullDraftM = 0.0f;
	float hullKeelClearanceM = 0.0f;
	uint32_t submergedHullPanels = 0u;
	uint32_t submergedHydrofoils = 0u;
	bool foilBorne = false;
};

// ============================================================================
// Domain 5: Mechanical Machinery Specifications, Controls & States
// ============================================================================

struct GearTrainSpec {
	uint32_t stageCount = 1u;
	std::array<float, kMaxGearStages> stageRatios{ 4.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
	std::array<float, kMaxGearStages> stageEfficiencies{ 0.92f, 0.95f, 0.95f, 0.95f,
														 0.95f, 0.95f, 0.95f, 0.95f };
	std::array<float, kMaxGearStages> stageBacklashRad{ 0.02f, 0.01f, 0.01f, 0.01f,
														0.01f, 0.01f, 0.01f, 0.01f };
	std::array<float, kMaxGearStages + 1u> shaftInertiasKgM2{ 0.15f, 1.20f, 0.5f, 0.5f, 0.5f,
															  0.5f,	 0.5f,	0.5f, 0.5f };
	float meshStiffnessNmRad = 18000.0f;
	float meshDampingNmsRad = 45.0f;
	float inputViscousDampingNmS = 0.02f;
	float outputViscousDampingNmS = 0.05f;
};

struct GearTrainControls {
	float inputTorqueNm = 0.0f;
	float loadTorqueNm = 0.0f; // Positive resists positive output rotation
};

struct GearTrainState {
	std::array<float, kMaxGearStages + 1u> shaftAngleRad{};
	std::array<float, kMaxGearStages + 1u> shaftOmegaRadS{};
	float totalRatio = 1.0f;
	float transmittedOutputTorqueNm = 0.0f;
	float inputPowerW = 0.0f;
	float outputPowerW = 0.0f;
	bool inBacklashDeadzone = false;
};

struct BeltDriveSpec {
	float driverRadiusM = 0.10f;
	float drivenRadiusM = 0.25f;
	float driverInertiaKgM2 = 0.12f;
	float drivenInertiaKgM2 = 0.60f;
	float beltPretensionN = 450.0f;
	float beltFrictionMu = 0.36f;
	float wrapAngleRad = kVehiclePi;
	float beltCreepStiffnessNsM = 1600.0f;
	float bearingDampingNmS = 0.02f;
};

struct BeltDriveControls {
	float driverTorqueNm = 0.0f;
	float loadTorqueNm = 0.0f;
};

struct BeltDriveState {
	float driverOmegaRadS = 0.0f;
	float drivenOmegaRadS = 0.0f;
	float maxCapstanTorqueNm = 0.0f;
	float transmittedDriverTorqueNm = 0.0f;
	float transmittedDrivenTorqueNm = 0.0f;
	float slipRatio = 0.0f;
	bool slipping = false;
};

struct CableWinchSpec {
	float drumRadiusM = 0.20f;
	float drumInertiaKgM2 = 2.5f;
	float anchorHeightM = 12.0f;
	float initialCableLengthM = 8.0f;
	float minCableLengthM = 0.5f;
	float maxCableLengthM = 40.0f;
	float cableStiffnessNm = 220000.0f;
	float cableDampingNsM = 4500.0f;
	float maxTensionN = 12000.0f;
	float maxBrakeTorqueNm = 4500.0f;
	float drumViscousDampingNmS = 180.0f;
	float loadMassKg = 500.0f;
	float loadAirDampingNsM = 35.0f;
};

struct CableWinchControls {
	float motorTorqueNm = 0.0f; // Positive reels cable IN (lifts load)
	float brake01 = 0.0f;		// [0, 1] drum holding brake
};

struct CableWinchState {
	float drumAngleRad = 0.0f;
	float drumOmegaRadS = 0.0f;
	float cableLengthM = 8.0f;
	float loadHeightM = 4.0f;
	float loadVelMps = 0.0f;
	float cableTensionN = 0.0f;
	bool brakeHolding = false;
	bool tensionLimitActive = false;
};

struct LinearPistonSpec {
	PistonFluidKind fluidKind = kPistonFluidHydraulic;
	float boreRadiusM = 0.05f;
	float rodRadiusM = 0.025f;
	float strokeLengthM = 1.0f;
	float deadVolumeM3 = 1.5e-4f;
	float supplyPressurePa = 1.0e7f;
	float tankPressurePa = 1.01325e5f;
	float reliefPressurePa = 1.5e7f;
	float valveFlowRateM3S = 8.0e-4f;
	float sealCoulombFrictionN = 180.0f;
	float viscousDampingNsM = 850.0f;
	float loadMassKg = 2000.0f;
	float mountInclineRad = kVehicleHalfPi; // +pi/2 = vertical lift against gravity
};

struct LinearPistonControls {
	float valveCmd = 0.0f; // [-1, +1], +1 = extend (pressurize cap side)
	float externalLoadForceN = 0.0f;
};

struct LinearPistonState {
	float extensionM = 0.0f;
	float velocityMps = 0.0f;
	float capPressurePa = 1.01325e5f;
	float rodPressurePa = 1.01325e5f;
	float outputForceN = 0.0f;
	bool atEndStop = false;
};

struct FlywheelSpec {
	float inertiaKgM2 = 5.0f;
	float windageDragNmS2 = 2.0e-4f;
	float bearingViscousDragNmS = 0.015f;
	float bearingCoulombDragNm = 0.25f;
	float maxSafeOmegaRadS = 2000.0f;
};

struct FlywheelControls {
	float appliedTorqueNm = 0.0f;
};

struct FlywheelState {
	float angleRad = 0.0f;
	float omegaRadS = 0.0f;
	float kineticEnergyJ = 0.0f;
	float angularMomentumKgM2S = 0.0f;
};

// ============================================================================
// Calibrated Factory Presets (SI-consistent starting templates)
// ============================================================================

[[nodiscard]] inline WheeledVehicleSpec makeSportsSedanSpec() noexcept {
	WheeledVehicleSpec s{};
	const float halfTrack = 0.5f * s.frontTrackWidthM;
	const float frontX = 1.26f; // 53% front / 47% rear static load distribution (stable slight understeer)
	const float rearX = -( s.wheelbaseM - frontX );
	const float mountZ = -0.02f;

	for ( uint32_t i = 0u; i < 4u; ++i ) {
		WheelMountSpec& w = s.wheels[i];
		const bool isFront = ( i < 2u );
		const bool isLeft = ( ( i % 2u ) == 0u );
		w.mountLocalPosM = VehVec3{ isFront ? frontX : rearX, isLeft ? halfTrack : -halfTrack, mountZ };
		w.suspensionRestLengthM = 0.28f;
		w.suspensionMaxTravelM = 0.20f;
		w.axleIndex = isFront ? 0u : 1u;
		w.isLeft = isLeft;
		w.isSteerable = isFront;
		w.hasHandbrake = !isFront;
		w.springStiffnessNm = isFront ? 36000.0f : 32000.0f;
		w.damperBumpNsM = isFront ? 2900.0f : 2600.0f;
		w.damperReboundNsM = isFront ? 4800.0f : 4300.0f;
		w.arbStiffnessNm = isFront ? 19000.0f : 13000.0f;
		w.maxBrakeTorqueNm = isFront ? 2900.0f : 1900.0f;
		w.camberAngleRad = isLeft ? -0.018f : 0.018f;
		w.tire.pKy1 = isFront ? 17.2f : 19.8f; // higher rear cornering stiffness for steady yaw stability
	}
	s.wheelCount = 4u;
	return s;
}

[[nodiscard]] inline TrackedVehicleSpec makeArmoredTankSpec() noexcept {
	return TrackedVehicleSpec{};
}

[[nodiscard]] inline FixedWingSpec makeLightTrainerAircraftSpec() noexcept {
	FixedWingSpec s{};
	s.surfaceCount = 4u;

	// Left main wing (aileron + flap, 4.5 deg effective high-wing dihedral)
	AeroSurfaceSpec& lw = s.surfaces[0];
	lw.localPosM = VehVec3{ -0.12f, 2.65f, 0.25f };
	lw.chordAxisBody = VehVec3{ 1.0f, 0.0f, 0.0f };
	lw.normalAxisBody = VehVec3{ 0.0f, -0.0785f, 0.9969f };
	lw.areaM2 = 8.10f;
	lw.meanChordM = 1.50f;
	lw.incidenceRad = 0.0315f;
	lw.controlChannel = kAeroControlAileron;
	lw.controlGainRad = 0.28f; // +aileronCmd -> +left lift -> roll right (+p)
	lw.hasFlaps = true;
	lw.airfoil.aspectRatio = 7.3f;
	lw.airfoil.oswaldEfficiencyE = 0.80f;
	lw.airfoil.zeroLiftAlphaRad = -0.035f;
	lw.airfoil.clAlphaPerRad = 5.4f;
	lw.airfoil.stallAlphaPosRad = 0.26f;
	lw.airfoil.clMax = 1.55f;
	lw.airfoil.cd0 = 0.026f;

	// Right main wing (mirror aileron + flap + dihedral)
	AeroSurfaceSpec& rw = s.surfaces[1];
	rw = lw;
	rw.localPosM = VehVec3{ -0.12f, -2.65f, 0.25f };
	rw.normalAxisBody = VehVec3{ 0.0f, 0.0785f, 0.9969f };
	rw.controlGainRad = -0.28f;

	// Horizontal stabilizer + elevator (negative incidence balances wing pitch-down moment at cruise)
	AeroSurfaceSpec& ht = s.surfaces[2];
	ht.localPosM = VehVec3{ -4.60f, 0.0f, 0.15f };
	ht.chordAxisBody = VehVec3{ 1.0f, 0.0f, 0.0f };
	ht.normalAxisBody = VehVec3{ 0.0f, 0.0f, 1.0f };
	ht.areaM2 = 2.60f;
	ht.meanChordM = 0.90f;
	ht.incidenceRad = -0.0225f;
	ht.controlChannel = kAeroControlElevator;
	ht.controlGainRad = 0.50f;
	ht.hasFlaps = false;
	ht.airfoil.aspectRatio = 4.6f;
	ht.airfoil.zeroLiftAlphaRad = 0.0f;
	ht.airfoil.clAlphaPerRad = 4.3f;
	ht.airfoil.stallAlphaPosRad = 0.34f;
	ht.airfoil.stallAlphaNegRad = -0.34f;
	ht.airfoil.clMax = 1.60f;
	ht.airfoil.clMin = -1.60f;
	ht.airfoil.controlSlopePerRad = 3.4f;
	ht.airfoil.cd0 = 0.018f;
	ht.airfoil.cm0 = 0.0f;

	// Vertical stabilizer + rudder (weathercock yaw stability, light-trainer fin sizing)
	AeroSurfaceSpec& vt = s.surfaces[3];
	vt.localPosM = VehVec3{ -4.80f, 0.0f, 0.75f };
	vt.chordAxisBody = VehVec3{ 1.0f, 0.0f, 0.0f };
	vt.normalAxisBody = VehVec3{ 0.0f, 1.0f, 0.0f };
	vt.areaM2 = 1.06f;
	vt.meanChordM = 1.10f;
	vt.incidenceRad = 0.0f;
	vt.controlChannel = kAeroControlRudder;
	vt.controlGainRad = 0.36f;
	vt.hasFlaps = false;
	vt.airfoil.aspectRatio = 2.0f;
	vt.airfoil.zeroLiftAlphaRad = 0.0f;
	vt.airfoil.clAlphaPerRad = 2.9f;
	vt.airfoil.stallAlphaPosRad = 0.30f;
	vt.airfoil.clMax = 1.25f;
	vt.airfoil.cd0 = 0.018f;
	vt.airfoil.cm0 = 0.0f;

	return s;
}

[[nodiscard]] inline RotorcraftSpec makeUtilityHelicopterSpec() noexcept {
	return RotorcraftSpec{};
}

[[nodiscard]] inline WatercraftSpec makePlaningBoatSpec() noexcept {
	WatercraftSpec s{};
	// 12-station (6 longitudinal x 2 port/starboard) buoyancy panel grid, total enclosed volume 9.6 m^3.
	constexpr uint32_t kLongStations = 6u;
	const float xs[kLongStations] = { 2.50f, 1.50f, 0.50f, -0.50f, -1.50f, -2.50f };
	const float beamScale[kLongStations] = { 0.45f, 0.80f, 1.00f, 1.00f, 0.96f, 0.90f };
	const float volWeights[kLongStations] = { 0.50f, 0.85f, 1.05f, 1.05f, 0.95f, 0.85f };
	float weightSum = 0.0f;
	for ( float w : volWeights ) {
		weightSum += 2.0f * w;
	}
	const float totalHullVolumeM3 = 9.6f;

	uint32_t idx = 0u;
	for ( uint32_t i = 0u; i < kLongStations; ++i ) {
		const float yOff = 0.36f * s.beamM * beamScale[i];
		for ( int side = 0; side < 2; ++side ) {
			HullBuoyancyPanelSpec& p = s.panels[idx++];
			p.localPosM = VehVec3{ xs[i], ( side == 0 ) ? yOff : -yOff, -0.10f };
			p.areaM2 = 1.15f * beamScale[i];
			p.volumeM3 = totalHullVolumeM3 * ( volWeights[i] / weightSum );
			p.verticalHeightM = 0.70f;
			p.slamCoeff = ( i <= 1u ) ? 1.35f : 0.90f;
		}
	}
	s.panelCount = idx;
	s.foilCount = 0u;
	return s;
}

[[nodiscard]] inline WatercraftSpec makeHydrofoilCraftSpec() noexcept {
	WatercraftSpec s = makePlaningBoatSpec();
	s.massKg = 1400.0f;
	s.inertiaDiagKgM2 = VehVec3{ 1650.0f, 6200.0f, 6600.0f };
	s.hullKeelLocalZM = -0.35f;
	s.maxPropThrustN = 8200.0f;
	s.propulsorLocalPosM = VehVec3{ -2.6f, 0.0f, -1.05f };
	s.rudderLocalPosM = VehVec3{ -2.7f, 0.0f, -1.05f };

	// Main forward port & starboard hydrofoils + aft stabilizing T-foil submerged 1.05 m below CG.
	s.foilCount = 3u;
	HydrofoilSpec& lf = s.foils[0];
	lf.localPosM = VehVec3{ 0.35f, 0.95f, -1.05f };
	lf.areaM2 = 0.44f;
	lf.meanChordM = 0.28f;
	lf.incidenceRad = 0.055f;
	lf.pitchControlGainRad = 0.04f;
	lf.airfoil.aspectRatio = 8.5f;
	lf.airfoil.clAlphaPerRad = 5.6f;
	lf.airfoil.zeroLiftAlphaRad = -0.025f;
	lf.airfoil.stallAlphaPosRad = 0.24f;
	lf.airfoil.clMax = 1.45f;
	lf.airfoil.cd0 = 0.014f;

	HydrofoilSpec& rf = s.foils[1];
	rf = lf;
	rf.localPosM = VehVec3{ 0.35f, -0.95f, -1.05f };

	HydrofoilSpec& aft = s.foils[2];
	aft.localPosM = VehVec3{ -2.40f, 0.0f, -1.05f };
	aft.areaM2 = 0.30f;
	aft.meanChordM = 0.22f;
	aft.incidenceRad = 0.022f;
	aft.pitchControlGainRad = 0.08f;
	aft.airfoil.aspectRatio = 6.5f;
	aft.airfoil.clAlphaPerRad = 5.1f;
	aft.airfoil.zeroLiftAlphaRad = -0.01f;
	aft.airfoil.stallAlphaPosRad = 0.24f;
	aft.airfoil.clMax = 1.35f;
	aft.airfoil.cd0 = 0.014f;

	return s;
}

// ============================================================================
// Unified Zero-Alloc Multi-Domain Vehicle & Machinery Simulation World
// ============================================================================

class VehicleAndMachineryWorld {
	template <class SpecT, class ControlsT, class StateT> struct Slot {
		SpecT spec{};
		ControlsT controls{};
		StateT state{};
		uint32_t generation = 1u;
		bool active = false;
	};

	using WheeledSlot = Slot<WheeledVehicleSpec, WheeledVehicleControls, WheeledVehicleState>;
	using TrackedSlot = Slot<TrackedVehicleSpec, TrackedVehicleControls, TrackedVehicleState>;
	using FixedWingSlot = Slot<FixedWingSpec, FixedWingControls, FixedWingState>;
	using RotorcraftSlot = Slot<RotorcraftSpec, RotorcraftControls, RotorcraftState>;
	using WatercraftSlot = Slot<WatercraftSpec, WatercraftControls, WatercraftState>;
	using GearTrainSlot = Slot<GearTrainSpec, GearTrainControls, GearTrainState>;
	using BeltDriveSlot = Slot<BeltDriveSpec, BeltDriveControls, BeltDriveState>;
	using CableWinchSlot = Slot<CableWinchSpec, CableWinchControls, CableWinchState>;
	using LinearPistonSlot = Slot<LinearPistonSpec, LinearPistonControls, LinearPistonState>;
	using FlywheelSlot = Slot<FlywheelSpec, FlywheelControls, FlywheelState>;

	template <class T> static void releaseVector( std::vector<T>& v ) noexcept { std::vector<T>().swap( v ); }

	template <class SlotT, class HandleT>
	[[nodiscard]] static HandleT allocateSlot( std::vector<SlotT>& pool ) noexcept {
		const uint32_t cap = static_cast<uint32_t>( pool.size() );
		for ( uint32_t i = 0u; i < cap; ++i ) {
			if ( !pool[i].active ) {
				pool[i].active = true;
				if ( pool[i].generation == 0u ) {
					pool[i].generation = 1u;
				}
				return HandleT{ i, pool[i].generation };
			}
		}
		return HandleT{};
	}

	template <class SlotT, class HandleT>
	[[nodiscard]] static SlotT* resolveSlot( std::vector<SlotT>& pool, HandleT h ) noexcept {
		if ( !h.valid() || h.index >= pool.size() ) {
			return nullptr;
		}
		SlotT& s = pool[h.index];
		return ( s.active && s.generation == h.generation ) ? &s : nullptr;
	}

	template <class SlotT, class HandleT>
	[[nodiscard]] static const SlotT* resolveSlotConst( const std::vector<SlotT>& pool, HandleT h ) noexcept {
		if ( !h.valid() || h.index >= pool.size() ) {
			return nullptr;
		}
		const SlotT& s = pool[h.index];
		return ( s.active && s.generation == h.generation ) ? &s : nullptr;
	}

	template <class SlotT, class HandleT> static bool freeSlot( std::vector<SlotT>& pool, HandleT h ) noexcept {
		SlotT* s = resolveSlot( pool, h );
		if ( s == nullptr ) {
			return false;
		}
		s->active = false;
		++s->generation;
		if ( s->generation == 0u ) {
			s->generation = 1u;
		}
		return true;
	}

	[[nodiscard]] GroundContactSample queryGround( VehVec3 worldPosM ) const noexcept {
		GroundContactSample sample{};
		sample.heightM = 0.0f;
		sample.normalWorld = VehVec3{ 0.0f, 0.0f, 1.0f };
		sample.surfaceKind = kGroundSurfaceDryAsphalt;
		sample.frictionScaleOverride = -1.0f;
		// Default rigid pavement Bekker parameters (SI: N/m^(n+1), N/m^(n+2)).
		sample.soil.cohesionPa = 5000.0f;
		sample.soil.frictionAngleRad = 0.65f;
		sample.soil.shearDeformationKm = 0.015f;
		sample.soil.kc = 0.0f;
		sample.soil.kphi = 5.0e7f;
		sample.soil.exponentN = 1.0f;

		if ( groundQueryFn_ != nullptr ) {
			GroundContactSample custom{};
			if ( groundQueryFn_( groundQueryCtx_, worldPosM, custom ) ) {
				custom.heightM = detail::vFiniteOr( custom.heightM, 0.0f );
				custom.normalWorld = detail::normalizeOr( custom.normalWorld, VehVec3{ 0.0f, 0.0f, 1.0f } );
				return custom;
			}
		}
		return sample;
	}

	[[nodiscard]] WaterSurfaceSample queryWater( VehVec3 worldPosM ) const noexcept {
		WaterSurfaceSample sample{};
		sample.surfaceHeightM = 0.0f;
		sample.surfaceNormalWorld = VehVec3{ 0.0f, 0.0f, 1.0f };
		sample.currentVelWorldMps = VehVec3{ 0.0f, 0.0f, 0.0f };
		sample.waterDensityKgM3 = cfg_.defaultWaterDensityKgM3;
		sample.waveVerticalVelMps = 0.0f;

		if ( waterQueryFn_ != nullptr ) {
			WaterSurfaceSample custom{};
			if ( waterQueryFn_( waterQueryCtx_, worldPosM, custom ) ) {
				sample = custom;
				sample.surfaceHeightM = detail::vFiniteOr( sample.surfaceHeightM, 0.0f );
				sample.surfaceNormalWorld =
					detail::normalizeOr( sample.surfaceNormalWorld, VehVec3{ 0.0f, 0.0f, 1.0f } );
				sample.currentVelWorldMps = detail::sanitizeVec3( sample.currentVelWorldMps );
				sample.waterDensityKgM3 =
					detail::vClamp( detail::vFiniteOr( sample.waterDensityKgM3, cfg_.defaultWaterDensityKgM3 ),
									500.0f, 1500.0f );
				sample.waveVerticalVelMps = detail::vFiniteOr( sample.waveVerticalVelMps, 0.0f );
			}
		}

		if ( cfg_.enablePhysicalFieldBusIntegration && cfg_.enableWaterCurrentFromFieldBus &&
			 fieldBus_ != nullptr && fieldBus_->velocityPressure().hasProducers() ) {
			const auto vp = fieldBus_->velocityPressure().sampleVelocityPressure( worldPosM );
			sample.currentVelWorldMps =
				sample.currentVelWorldMps + VehVec3{ detail::vFiniteOr( vp.velX, 0.0f ),
													 detail::vFiniteOr( vp.velY, 0.0f ),
													 detail::vFiniteOr( vp.velZ, 0.0f ) };
			if ( ( vp.mediumFlags & engine::core::fields::kMediumLiquid ) != 0u && vp.densityKgM3 > 100.0f ) {
				sample.waterDensityKgM3 = detail::vClamp( vp.densityKgM3, 500.0f, 1500.0f );
			}
		}
		return sample;
	}

	struct AmbientAirSample {
		VehVec3 windVelWorldMps{ 0.0f, 0.0f, 0.0f };
		float airDensityKgM3 = 1.225f;
		float overpressurePa = 0.0f;
	};

	[[nodiscard]] AmbientAirSample sampleAmbientAir( VehVec3 worldPosM ) const noexcept {
		AmbientAirSample out{};
		out.airDensityKgM3 = cfg_.defaultAirDensityKgM3;
		if ( cfg_.enablePhysicalFieldBusIntegration && cfg_.enableAeroBlastFromFieldBus &&
			 fieldBus_ != nullptr && fieldBus_->velocityPressure().hasProducers() ) {
			const auto vp = fieldBus_->velocityPressure().sampleVelocityPressure( worldPosM );
			out.windVelWorldMps =
				VehVec3{ detail::vFiniteOr( vp.velX, 0.0f ), detail::vFiniteOr( vp.velY, 0.0f ),
						 detail::vFiniteOr( vp.velZ, 0.0f ) };
			if ( ( vp.mediumFlags & engine::core::fields::kMediumLiquid ) == 0u && vp.densityKgM3 > 0.05f ) {
				out.airDensityKgM3 = detail::vClamp( vp.densityKgM3, 0.05f, 10.0f );
			}
			out.overpressurePa = detail::vFiniteOr( vp.overpressurePa, 0.0f );
		}
		return out;
	}

	[[nodiscard]] float sampleEffectiveSurfaceFriction( const GroundContactSample& ground, VehVec3 worldPosM,
														float& outWetnessSoftening01 ) const noexcept {
		const float baseMu = ( ground.frictionScaleOverride >= 0.0f )
								 ? detail::vClamp( ground.frictionScaleOverride, 0.02f, 2.5f )
								 : cfg_.surfaceFrictionFor( ground.surfaceKind );
		outWetnessSoftening01 = ( ground.surfaceKind == kGroundSurfaceMud ) ? 0.35f : 0.0f;

		if ( cfg_.enablePhysicalFieldBusIntegration && cfg_.enableSurfaceWetnessFromFieldBus &&
			 fieldBus_ != nullptr && fieldBus_->surfaceLiquid().hasProducers() ) {
			const auto surf = fieldBus_->surfaceLiquid().sampleSurfaceLiquid( worldPosM );
			const float wetMu = engine::core::fields::computeEffectiveFootingFriction( baseMu, surf );
			const float filmFactor = detail::vClamp( surf.filmThicknessMm * 0.4f, 0.0f, 1.0f );
			const float satFactor = detail::vClamp( surf.poreSaturation01, 0.0f, 1.0f );
			const bool isMudFlag = ( ( surf.surfaceFlags & engine::core::fields::kSurfFlagSlurryMud ) != 0u );
			const float rawWet =
				detail::vMax( detail::vMax( filmFactor, satFactor ), isMudFlag ? 0.85f : 0.0f );
			outWetnessSoftening01 =
				detail::vClamp( outWetnessSoftening01 + rawWet * cfg_.mudSinkageWetnessSoftening, 0.0f, 0.90f );
			return detail::vClamp( wetMu, 0.04f, 2.5f );
		}
		return baseMu;
	}

	[[nodiscard]] static float evaluateEngineTorqueCurve( const WheeledVehicleSpec& spec, float rpm ) noexcept {
		const uint32_t count =
			std::min<uint32_t>( std::max<uint32_t>( 1u, spec.torqueCurveCount ), kMaxEngineTorquePoints );
		if ( rpm <= spec.torqueCurveRpm[0] ) {
			return spec.torqueCurveNm[0];
		}
		if ( rpm >= spec.torqueCurveRpm[count - 1u] ) {
			return spec.torqueCurveNm[count - 1u];
		}
		for ( uint32_t i = 0u; i + 1u < count; ++i ) {
			const float r0 = spec.torqueCurveRpm[i];
			const float r1 = spec.torqueCurveRpm[i + 1u];
			if ( rpm >= r0 && rpm <= r1 ) {
				const float span = detail::vMax( 1.0f, r1 - r0 );
				const float t = ( rpm - r0 ) / span;
				return spec.torqueCurveNm[i] + t * ( spec.torqueCurveNm[i + 1u] - spec.torqueCurveNm[i] );
			}
		}
		return spec.torqueCurveNm[count - 1u];
	}

	void stepWheeledVehicle( Slot<WheeledVehicleSpec, WheeledVehicleControls, WheeledVehicleState>& slot,
							 float dt ) noexcept {
		const WheeledVehicleSpec& spec = slot.spec;
		WheeledVehicleState& st = slot.state;
		const uint32_t nWheels = std::min<uint32_t>( spec.wheelCount, kMaxVehicleWheels );
		if ( nWheels == 0u ) {
			return;
		}

		const float throttleIn =
			detail::vClamp( detail::vFiniteOr( slot.controls.throttle01, 0.0f ), 0.0f, 1.0f );
		const float brakeIn = detail::vClamp( detail::vFiniteOr( slot.controls.brake01, 0.0f ), 0.0f, 1.0f );
		const float handbrakeIn =
			detail::vClamp( detail::vFiniteOr( slot.controls.handbrake01, 0.0f ), 0.0f, 1.0f );
		const float steerIn = detail::vClamp( detail::vFiniteOr( slot.controls.steerCmd, 0.0f ), -1.0f, 1.0f );
		const float clutchIn = detail::vClamp( detail::vFiniteOr( slot.controls.clutchCmd, 0.0f ), 0.0f, 1.0f );

		clearAccumulators( st.body );

		// Ackermann front steering angles
		const float centerSteer = steerIn * spec.maxSteerAngleRad;
		float leftAck = 0.0f;
		float rightAck = 0.0f;
		computeAckermannSteerAngles( centerSteer, spec.wheelbaseM, spec.frontTrackWidthM, spec.ackermannFactor,
									 leftAck, rightAck );

		const VehVec3 upWorld = detail::quatRotate( st.body.orientation, VehVec3{ 0.0f, 0.0f, 1.0f } );
		const VehVec3 vBodyCoM = detail::quatRotateInv( st.body.orientation, st.body.velocityMps );
		st.forwardSpeedMps = vBodyCoM.x;
		st.lateralSpeedMps = vBodyCoM.y;
		st.yawRateRadS = st.body.angularVelBodyRadS.z;

		// Pass 1: Independent suspension compression & asymmetric bump/rebound damping
		std::array<GroundContactSample, kMaxVehicleWheels> groundSamples{};
		std::array<float, kMaxVehicleWheels> rawSuspForce{};
		std::array<float, kMaxVehicleWheels> effMu{};
		float avgMu = 0.0f;
		uint32_t groundedCount = 0u;

		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			const WheelMountSpec& w = spec.wheels[i];
			WheelRuntimeState& ws = st.wheels[i];
			ws.steerAngleRad = w.isSteerable ? ( w.isLeft ? leftAck : rightAck ) : 0.0f;

			const VehVec3 mountWorld = localToWorldPoint( st.body, w.mountLocalPosM );
			groundSamples[i] = queryGround( mountWorld );
			float dummyWet = 0.0f;
			effMu[i] = sampleEffectiveSurfaceFriction( groundSamples[i], mountWorld, dummyWet );
			ws.effectiveFrictionScale = effMu[i];

			const float cosTilt = detail::vMax( 0.25f, detail::dot3( upWorld, groundSamples[i].normalWorld ) );
			const float heightAboveGround =
				( mountWorld.z - groundSamples[i].heightM ) * groundSamples[i].normalWorld.z / cosTilt;
			const float fullLen = w.suspensionRestLengthM + w.radiusM;
			const float comp = fullLen - heightAboveGround;

			if ( comp > 0.0f ) {
				const float clampedComp = detail::vMin( comp, w.suspensionMaxTravelM + 0.25f );
				const float compVel = detail::vClamp( ( clampedComp - ws.compressionM ) / dt, -15.0f, 15.0f );
				const float dampCoeff = ( compVel >= 0.0f ) ? w.damperBumpNsM : w.damperReboundNsM;
				float fSpring = w.springStiffnessNm * clampedComp + dampCoeff * compVel;
				const float bumpThreshold = 0.85f * w.suspensionMaxTravelM;
				if ( clampedComp > bumpThreshold ) {
					const float over = clampedComp - bumpThreshold;
					fSpring += w.springStiffnessNm * 6.0f * over;
				}
				rawSuspForce[i] = detail::vMax( 0.0f, fSpring );
				ws.compressionM = clampedComp;
				ws.grounded = true;
				avgMu += effMu[i];
				++groundedCount;
			} else {
				ws.compressionM = 0.0f;
				rawSuspForce[i] = 0.0f;
				ws.grounded = false;
			}
		}
		avgMu = ( groundedCount > 0u ) ? ( avgMu / static_cast<float>( groundedCount ) ) : 1.0f;

		// Pass 2: Anti-roll bars linking left/right wheels on each axle
		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			if ( !spec.wheels[i].isLeft ) {
				continue;
			}
			for ( uint32_t j = 0u; j < nWheels; ++j ) {
				if ( spec.wheels[j].isLeft || spec.wheels[j].axleIndex != spec.wheels[i].axleIndex ) {
					continue;
				}
				const float arbK = 0.5f * ( spec.wheels[i].arbStiffnessNm + spec.wheels[j].arbStiffnessNm );
				if ( arbK > 0.0f && ( st.wheels[i].grounded || st.wheels[j].grounded ) ) {
					const float arbDelta = arbK * ( st.wheels[i].compressionM - st.wheels[j].compressionM );
					if ( st.wheels[i].grounded ) {
						rawSuspForce[i] = detail::vMax( 0.0f, rawSuspForce[i] + arbDelta );
					}
					if ( st.wheels[j].grounded ) {
						rawSuspForce[j] = detail::vMax( 0.0f, rawSuspForce[j] - arbDelta );
					}
				}
				break;
			}
		}
		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			st.wheels[i].normalLoadN = rawSuspForce[i];
		}

		// Pass 3: Drivetrain (engine torque curve + turbo + TCS + gearbox + clutch + differentials)
		auto isWheelDriven = [&]( uint32_t idx ) noexcept {
			const uint32_t axle = spec.wheels[idx].axleIndex;
			if ( spec.drivetrainLayout == kDrivetrainFwd ) {
				return axle == 0u;
			}
			if ( spec.drivetrainLayout == kDrivetrainRwd ) {
				return axle == 1u;
			}
			return true;
		};

		float maxDrivenSlip = 0.0f;
		float drivenOmegaSum = 0.0f;
		uint32_t drivenCount = 0u;
		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			if ( isWheelDriven( i ) ) {
				drivenOmegaSum += st.wheels[i].omegaRadS;
				++drivenCount;
				maxDrivenSlip = detail::vMax( maxDrivenSlip, st.wheels[i].relaxedKappa );
			}
		}
		const float avgDrivenOmega =
			( drivenCount > 0u ) ? ( drivenOmegaSum / static_cast<float>( drivenCount ) ) : 0.0f;

		// TCS throttle reduction when driven slip exceeds threshold
		float effThrottle = throttleIn;
		st.tcsActive = false;
		if ( spec.enableTcs && throttleIn > 0.1f && maxDrivenSlip > cfg_.tcsTargetSlipRatio ) {
			const float excess = maxDrivenSlip - cfg_.tcsTargetSlipRatio;
			effThrottle *= detail::vClamp( 1.0f - 3.5f * excess, 0.12f, 1.0f );
			st.tcsActive = true;
		}

		// Automatic / Manual transmission gear selection
		const uint32_t maxForwardGearIdx =
			std::min<uint32_t>( 1u + spec.forwardGearCount, kMaxTransmissionGears - 1u );
		st.shiftTimerSec = detail::vMax( 0.0f, st.shiftTimerSec - dt );
		st.shiftCooldownSec = detail::vMax( 0.0f, st.shiftCooldownSec - dt );

		if ( spec.transmissionMode == kTransmissionManual ) {
			const uint32_t req = static_cast<uint32_t>( std::clamp<int32_t>(
				slot.controls.manualGearRequest, 0, static_cast<int32_t>( maxForwardGearIdx ) ) );
			if ( req != st.currentGear ) {
				st.currentGear = req;
				st.shiftTimerSec = spec.shiftDurationSec;
			}
		} else {
			if ( st.currentGear == 1u && throttleIn > 0.05f ) {
				st.currentGear = 2u;
			} else if ( st.currentGear >= 2u && st.shiftCooldownSec <= 0.0f ) {
				if ( st.engineRpm > spec.autoUpshiftRpm && st.currentGear < maxForwardGearIdx ) {
					++st.currentGear;
					st.shiftTimerSec = spec.shiftDurationSec;
					st.shiftCooldownSec = 0.45f;
				} else if ( st.engineRpm < spec.autoDownshiftRpm && st.currentGear > 2u ) {
					--st.currentGear;
					st.shiftTimerSec = spec.shiftDurationSec;
					st.shiftCooldownSec = 0.45f;
				}
			}
		}

		// Turbocharger spool lag ODE
		const float spoolFrac = detail::vSmoothstep( spec.turboSpoolRpm, spec.turboFullBoostRpm, st.engineRpm );
		const float targetBoost = spec.turboMaxBoostBar * effThrottle * spoolFrac;
		const float turboTau = detail::vMax( 0.04f, spec.turboSpoolTauSec );
		st.turboBoostBar = targetBoost + ( st.turboBoostBar - targetBoost ) * detail::vExp( -dt / turboTau );

		// Engine combustion + redline fuel cut + engine braking
		float combustionThrottle = ( st.engineRpm >= spec.redlineRpm ) ? 0.0f : effThrottle;
		const float naTorque = evaluateEngineTorqueCurve( spec, st.engineRpm );
		const float boostMult = 1.0f + spec.turboTorqueGainPerBar * st.turboBoostBar;
		const float rpmAboveIdle = detail::vMax( 0.0f, ( st.engineRpm - spec.idleRpm ) / 4000.0f );
		const float idleAssist =
			( st.engineRpm < spec.idleRpm ) ? ( ( spec.idleRpm - st.engineRpm ) * 0.18f ) : 0.0f;
		const float tauEngine =
			naTorque * boostMult * combustionThrottle + idleAssist -
			spec.engineBrakingNm * ( 1.0f - combustionThrottle ) * detail::vMin( 1.5f, rpmAboveIdle );

		// Clutch coupling between engine flywheel and gearbox input
		const float gearRatio =
			( st.currentGear < kMaxTransmissionGears ) ? spec.gearRatios[st.currentGear] : 0.0f;
		const float totalRatio = gearRatio * spec.finalDriveRatio;
		const bool gearEngaged = ( detail::vAbs( totalRatio ) > 1.0e-3f && st.shiftTimerSec <= 0.0f );
		const float clutchEng = gearEngaged ? ( 1.0f - clutchIn ) : 0.0f;

		const float engineOmega = st.engineRpm * kVehicleRpmToRadS;
		const float idleOmega = spec.idleRpm * kVehicleRpmToRadS;
		const float gearboxInOmega = avgDrivenOmega * totalRatio;
		const float slipOmega = engineOmega - gearboxInOmega;
		const float brakeOrHand = detail::vMax( brakeIn, handbrakeIn );
		// Progressive torque-converter / launch clutch lets engine rev cleanly into torque band at launch
		// and decouples positive idle drive under braking so service/hand brakes bring the vehicle to rest.
		float launchFactor = 1.0f;
		const bool inLowSpeedBand =
			( detail::vAbs( st.forwardSpeedMps ) < 4.0f ) || ( slipOmega > 0.0f && gearboxInOmega < idleOmega );
		if ( inLowSpeedBand && slipOmega > 0.0f ) {
			const float tcCurve = detail::vClamp(
				0.12f + 0.88f * detail::vSmoothstep( spec.idleRpm, spec.idleRpm + 1350.0f, st.engineRpm ), 0.12f,
				1.0f );
			if ( spec.transmissionMode == kTransmissionAutomatic ) {
				const float thrBlend = detail::vSmoothstep( 0.01f, 0.08f, effThrottle );
				const float brakeDecouple = 1.0f - detail::vSmoothstep( 0.02f, 0.15f, brakeOrHand );
				launchFactor = tcCurve * ( thrBlend + ( 1.0f - thrBlend ) * 0.12f * brakeDecouple );
			} else if ( effThrottle > 0.05f && detail::vAbs( st.forwardSpeedMps ) < 4.0f ) {
				launchFactor = tcCurve;
			}
		}
		float tauClutch = detail::vClamp( spec.clutchViscousGain * slipOmega, -spec.clutchMaxTorqueNm,
										  spec.clutchMaxTorqueNm ) *
						  clutchEng * launchFactor;

		const float engInertia = detail::vMax( 0.05f, spec.engineInertiaKgM2 );
		const float minEngineOmega = spec.idleRpm * 0.75f * kVehicleRpmToRadS;
		const float maxEngineOmega = spec.redlineRpm * 1.04f * kVehicleRpmToRadS;
		// Enforce flywheel torque conservation: clamping engineOmega at the idle floor must never
		// inject phantom drive torque beyond what combustion/idle-assist and flywheel deceleration supply.
		if ( tauClutch > 0.0f ) {
			const float maxAvailableTorque =
				detail::vMax( 0.0f, tauEngine + ( engineOmega - minEngineOmega ) * engInertia / dt );
			tauClutch = detail::vMin( tauClutch, maxAvailableTorque );
		}

		const float nextEngineOmega = detail::vClamp(
			engineOmega + dt * ( tauEngine - tauClutch ) / engInertia, minEngineOmega, maxEngineOmega );
		st.engineRpm = nextEngineOmega * kVehicleRadSToRpm;

		const float tauDriveTotal = gearEngaged ? ( tauClutch * totalRatio * spec.drivetrainEfficiency ) : 0.0f;

		// Differentials: split drive torque across axles and left/right wheels (Open / LSD / Locked)
		std::array<float, kMaxVehicleWheels> wheelDriveTorque{};
		float frontAxleTorque = 0.0f;
		float rearAxleTorque = 0.0f;
		if ( spec.drivetrainLayout == kDrivetrainFwd ) {
			frontAxleTorque = tauDriveTotal;
		} else if ( spec.drivetrainLayout == kDrivetrainRwd ) {
			rearAxleTorque = tauDriveTotal;
		} else {
			const float fSplit = detail::vClamp( spec.awdFrontTorqueSplit, 0.0f, 1.0f );
			frontAxleTorque = tauDriveTotal * fSplit;
			rearAxleTorque = tauDriveTotal * ( 1.0f - fSplit );
		}

		auto distributeAxle = [&]( uint32_t axleIdx, float axleTorque, DifferentialKind diffKind ) noexcept {
			int32_t leftIdx = -1;
			int32_t rightIdx = -1;
			for ( uint32_t i = 0u; i < nWheels; ++i ) {
				if ( spec.wheels[i].axleIndex == axleIdx ) {
					if ( spec.wheels[i].isLeft && leftIdx < 0 ) {
						leftIdx = static_cast<int32_t>( i );
					} else if ( !spec.wheels[i].isLeft && rightIdx < 0 ) {
						rightIdx = static_cast<int32_t>( i );
					}
				}
			}
			if ( leftIdx < 0 || rightIdx < 0 ) {
				return;
			}
			const float wL = st.wheels[static_cast<uint32_t>( leftIdx )].omegaRadS;
			const float wR = st.wheels[static_cast<uint32_t>( rightIdx )].omegaRadS;
			float lockTorque = 0.0f;
			if ( diffKind == kDifferentialLimitedSlip ) {
				const float dW = wR - wL;
				const float maxBias = 0.45f * detail::vAbs( axleTorque ) + spec.lsdPreloadNm;
				lockTorque = detail::vClamp( spec.lsdPreloadNm * ( dW / detail::vSqrt( dW * dW + 0.25f ) ) +
												 spec.lsdViscousLockingNmS * dW,
											 -maxBias, maxBias );
			} else if ( diffKind == kDifferentialLocked ) {
				lockTorque = detail::vClamp( spec.lockedDiffStiffnessNmS * ( wR - wL ), -6000.0f, 6000.0f );
			}
			wheelDriveTorque[static_cast<uint32_t>( leftIdx )] = 0.5f * axleTorque + lockTorque;
			wheelDriveTorque[static_cast<uint32_t>( rightIdx )] = 0.5f * axleTorque - lockTorque;
		};
		distributeAxle( 0u, frontAxleTorque, spec.frontDiffKind );
		distributeAxle( 1u, rearAxleTorque, spec.rearDiffKind );

		// Pass 4: ESP yaw-rate stability intervention
		std::array<float, kMaxVehicleWheels> espBrakeTorque{};
		st.espActive = false;
		st.espYawCorrectionNm = 0.0f;
		const float vxAbs = detail::vAbs( st.forwardSpeedMps );
		const float denomL =
			detail::vMax( 0.5f, spec.wheelbaseM * ( 1.0f + cfg_.espUndersteerGradient * vxAbs * vxAbs ) );
		float rRef = ( st.forwardSpeedMps * detail::vTan( centerSteer ) ) / denomL;
		const float rMaxPhys = avgMu * cfg_.gravityMps2 / detail::vMax( 2.0f, vxAbs );
		rRef = detail::vClamp( rRef, -rMaxPhys, rMaxPhys );
		st.referenceYawRateRadS = rRef;

		const float yawErr = st.yawRateRadS - rRef;
		if ( spec.enableEsp && vxAbs > 4.0f && detail::vAbs( yawErr ) > cfg_.espYawRateDeadbandRadS ) {
			st.espActive = true;
			const float excessYaw = detail::vAbs( yawErr ) - cfg_.espYawRateDeadbandRadS;
			const float brakeCmd = detail::vMin( 3200.0f, cfg_.espBrakeGain * excessYaw );
			// Positive yawErr means rotating too fast left (+r) -> brake right-front wheel to generate -Mz.
			const bool wantRightBrake = ( yawErr > 0.0f );
			for ( uint32_t i = 0u; i < nWheels; ++i ) {
				if ( spec.wheels[i].axleIndex == 0u && ( spec.wheels[i].isLeft != wantRightBrake ) ) {
					espBrakeTorque[i] = brakeCmd;
					st.espYawCorrectionNm = ( wantRightBrake ? -1.0f : 1.0f ) * brakeCmd;
					break;
				}
			}
		}

		// Pass 5: Per-wheel tire relaxation, ABS modulation, Pacejka MF6.2 forces & semi-implicit wheel spin
		float totalNormalLoadN = 0.0f;
		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			if ( st.wheels[i].grounded && st.wheels[i].normalLoadN > 1.0f ) {
				totalNormalLoadN += st.wheels[i].normalLoadN;
			}
		}
		st.absActive = false;
		for ( uint32_t i = 0u; i < nWheels; ++i ) {
			const WheelMountSpec& w = spec.wheels[i];
			WheelRuntimeState& ws = st.wheels[i];

			const float cosS = detail::vCos( ws.steerAngleRad );
			const float sinS = detail::vSin( ws.steerAngleRad );
			const VehVec3 wFwdBody{ cosS, sinS, 0.0f };
			const VehVec3 wLatBody{ -sinS, cosS, 0.0f };

			const float contactZ =
				w.mountLocalPosM.z - ( w.suspensionRestLengthM - ws.compressionM + w.radiusM );
			const VehVec3 contactLocal{ w.mountLocalPosM.x, w.mountLocalPosM.y, contactZ };
			const VehVec3 vHubBody = pointVelocityBody( st.body, contactLocal );
			const float vLong = detail::dot3( vHubBody, wFwdBody );
			const float vLat = detail::dot3( vHubBody, wLatBody );

			float tauBrake = brakeIn * w.maxBrakeTorqueNm +
							 ( w.hasHandbrake ? handbrakeIn * w.maxHandbrakeTorqueNm : 0.0f ) +
							 espBrakeTorque[i];
			ws.absModulation01 = 1.0f;

			if ( ws.grounded && ws.normalLoadN > 1.0f ) {
				const float vRelax = detail::vMax( detail::vAbs( vLong ), cfg_.tireRelaxationMinSpeedMps );
				const float vWheel = ws.omegaRadS * w.radiusM;
				const float rawKappa = detail::vClamp(
					( vWheel - vLong ) / detail::vMax( detail::vAbs( vLong ), 0.5f ), -2.0f, 2.0f );

				// ABS modulates hydraulic brake pressure to hold tire near Pacejka peak slip (~0.12)
				if ( spec.enableAbs && brakeIn > 0.1f && detail::vAbs( vLong ) > 2.0f ) {
					const float brakingSlip = ( vLong >= 0.0f ) ? ( -rawKappa ) : rawKappa;
					if ( brakingSlip > cfg_.absTargetSlipRatio ) {
						const float excess = brakingSlip - cfg_.absTargetSlipRatio;
						const float mod = detail::vClamp( 1.0f - cfg_.absReleaseGain * excess, 0.0f, 1.0f );
						tauBrake *= mod;
						ws.absModulation01 = mod;
						st.absActive = true;
					}
				}

				const float targetKappa = detail::vClamp( ( vWheel - vLong ) / vRelax, -2.0f, 2.0f );
				const float targetAlpha = -detail::vAtan2( vLat, vRelax );
				const float tauX = detail::vMax( 1.0e-4f, w.tire.relaxationLengthLongM / vRelax );
				const float tauY = detail::vMax( 1.0e-4f, w.tire.relaxationLengthLatM / vRelax );
				ws.relaxedKappa = targetKappa + ( ws.relaxedKappa - targetKappa ) * detail::vExp( -dt / tauX );
				ws.relaxedAlphaRad =
					targetAlpha + ( ws.relaxedAlphaRad - targetAlpha ) * detail::vExp( -dt / tauY );

				// Below tireRelaxationMinSpeedMps the contact patch transitions from rolling to standstill:
				// stale rolling lag must not overshoot or reverse sign past instantaneous slip at zero speed.
				const float vPatch = detail::vMax( detail::vAbs( vLong ), detail::vAbs( vWheel ) );
				if ( vPatch < vRelax ) {
					ws.relaxedKappa = detail::vClamp( ws.relaxedKappa, detail::vMin( 0.0f, targetKappa ),
													  detail::vMax( 0.0f, targetKappa ) );
					ws.relaxedAlphaRad = detail::vClamp( ws.relaxedAlphaRad, detail::vMin( 0.0f, targetAlpha ),
														 detail::vMax( 0.0f, targetAlpha ) );
				}

				PacejkaEvalInput pIn{};
				pIn.normalLoadN = ws.normalLoadN;
				pIn.longSlipRatio = ws.relaxedKappa;
				pIn.slipAngleRad = ws.relaxedAlphaRad;
				pIn.camberAngleRad = w.camberAngleRad;
				pIn.surfaceFrictionScale = effMu[i];
				ws.tireForce = evaluatePacejkaMf62( w.tire, pIn );

				// Passive longitudinal impulse bound at contact-patch effective mass (including pitch inertia)
				// prevents explicit-Euler micro-slip overshoot and braking reversal at standstill at any rate.
				const float invMassPatch =
					( 1.0f / detail::vMax( 1.0f, spec.massKg ) ) +
					( contactLocal.z * contactLocal.z ) / detail::vMax( 1.0f, spec.inertiaDiagKgM2.y );
				const float loadFrac = ws.normalLoadN / detail::vMax( 1.0f, totalNormalLoadN );
				const float mSharePatch = loadFrac / invMassPatch;
				const float vSlip = vWheel - vLong;
				float fxApplied = ws.tireForce.fxN;
				if ( fxApplied * vSlip > 0.0f ) {
					const float maxStopForceN = mSharePatch * detail::vAbs( vSlip ) / dt;
					if ( detail::vAbs( fxApplied ) > maxStopForceN ) {
						fxApplied = detail::vSign( fxApplied ) * maxStopForceN;
					}
				}
				ws.tireForce.fxN = fxApplied;

				// Low-speed smooth fade on lateral force to eliminate standing jitter
				const float speedFade =
					detail::vSmoothstep( 0.05f, 0.45f, detail::vSqrt( vLong * vLong + vLat * vLat ) );
				const float fyApplied = ws.tireForce.fyN * speedFade;
				float fRoll = -w.tire.rollingResistanceCoeff * ws.normalLoadN *
							  ( vLong / detail::vSqrt( vLong * vLong + 0.04f ) );
				if ( vLong != 0.0f ) {
					const float maxTotalStopN = mSharePatch * detail::vAbs( vLong ) / dt;
					if ( fxApplied * vLong <= 0.0f && detail::vAbs( fxApplied + fRoll ) > maxTotalStopN ) {
						const float rem = detail::vMax( 0.0f, maxTotalStopN - detail::vAbs( fxApplied ) );
						fRoll = detail::vSign( fRoll ) * detail::vMin( detail::vAbs( fRoll ), rem );
					}
				}

				const VehVec3 fSuspWorld = groundSamples[i].normalWorld * ws.normalLoadN;
				const VehVec3 fTireBody = wFwdBody * ( fxApplied + fRoll ) + wLatBody * fyApplied;

				addForceWorldAtLocalPoint( st.body, fSuspWorld, w.mountLocalPosM );
				addForceBodyAtLocalPoint( st.body, fTireBody, contactLocal );
				addTorqueBody( st.body, VehVec3{ 0.0f, 0.0f, ws.tireForce.mzAlignNm * speedFade } );

				// Semi-implicit wheel angular integration with matched brake/tire denominator and zero-crossing
				// clamp
				const float tauTire = -ws.tireForce.fxN * w.radiusM;
				const float linearSlopeWeight = detail::vExp( -10.0f * ws.relaxedKappa * ws.relaxedKappa );
				const float kImplicit =
					w.tire.pKx1 * ws.normalLoadN * w.radiusM * w.radiusM / detail::vMax( 1.0f, vRelax );
				const float effInertia =
					detail::vMax( 0.1f, w.inertiaKgM2 ) + 0.5f * dt * kImplicit * linearSlopeWeight;
				const float omegaPostDrive = ws.omegaRadS + dt * ( wheelDriveTorque[i] + tauTire ) / effInertia;
				const float maxBrakeDelta = dt * tauBrake / effInertia;
				if ( detail::vAbs( omegaPostDrive ) <= maxBrakeDelta ) {
					ws.omegaRadS = 0.0f;
				} else {
					ws.omegaRadS = omegaPostDrive - detail::vSign( omegaPostDrive ) * maxBrakeDelta;
				}
			} else {
				ws.tireForce = PacejkaEvalOutput{};
				ws.relaxedKappa *= detail::vExp( -8.0f * dt );
				ws.relaxedAlphaRad *= detail::vExp( -8.0f * dt );
				const float omegaPostDrive =
					ws.omegaRadS + dt * wheelDriveTorque[i] / detail::vMax( 0.1f, w.inertiaKgM2 );
				const float maxBrakeDelta = dt * tauBrake / detail::vMax( 0.1f, w.inertiaKgM2 );
				if ( detail::vAbs( omegaPostDrive ) <= maxBrakeDelta ) {
					ws.omegaRadS = 0.0f;
				} else {
					ws.omegaRadS = omegaPostDrive - detail::vSign( omegaPostDrive ) * maxBrakeDelta;
				}
			}
		}

		// Pass 6: Chassis aerodynamic drag, downforce & PhysicalFieldBus wind/blast
		const AmbientAirSample air = sampleAmbientAir( st.body.positionM );
		const VehVec3 vRelAirWorld = st.body.velocityMps - air.windVelWorldMps;
		const float vRelMag = detail::len3( vRelAirWorld );
		if ( vRelMag > 1.0e-3f ) {
			const float qArea = 0.5f * air.airDensityKgM3 * spec.frontalAreaM2;
			const VehVec3 fDragWorld = vRelAirWorld * ( -qArea * spec.aeroDragCoeff * vRelMag );
			const float vFwdAir = detail::dot3(
				vRelAirWorld, detail::quatRotate( st.body.orientation, VehVec3{ 1.0f, 0.0f, 0.0f } ) );
			const VehVec3 fDownWorld = upWorld * ( -qArea * spec.aeroDownforceCoeff * vFwdAir * vFwdAir );
			addForceWorldAtLocalPoint( st.body, fDragWorld + fDownWorld, VehVec3{ 0.0f, 0.0f, 0.0f } );
		}
		if ( detail::vAbs( air.overpressurePa ) > 1.0f && detail::lenSq3( air.windVelWorldMps ) > 1.0e-4f ) {
			const VehVec3 blastDir = detail::normalizeOr( air.windVelWorldMps, VehVec3{ 1.0f, 0.0f, 0.0f } );
			addForceWorldAtLocalPoint( st.body, blastDir * ( air.overpressurePa * spec.frontalAreaM2 * 0.25f ),
									   VehVec3{ 0.0f, 0.0f, 0.15f } );
		}

		integrateRigidBody6D( st.body, dt, cfg_.gravityMps2 );

		// Guard chassis floor clearance against collapsed suspension tunneling
		const GroundContactSample cgGround = queryGround( st.body.positionM );
		const float minZ = cgGround.heightM + spec.chassisMinGroundClearanceM;
		if ( st.body.positionM.z < minZ ) {
			st.body.positionM.z = minZ;
			if ( st.body.velocityMps.z < 0.0f ) {
				st.body.velocityMps.z = 0.0f;
			}
		}
	}

	void stepTrackedVehicle( Slot<TrackedVehicleSpec, TrackedVehicleControls, TrackedVehicleState>& slot,
							 float dt ) noexcept {
		const TrackedVehicleSpec& spec = slot.spec;
		TrackedVehicleState& st = slot.state;
		const uint32_t nRoad =
			std::min<uint32_t>( std::max<uint32_t>( 2u, spec.roadwheelsPerSide ), kMaxTrackRoadwheelsPerSide );

		clearAccumulators( st.body );

		float cmdL = 0.0f;
		float cmdR = 0.0f;
		if ( slot.controls.useDirectTrackDrive ) {
			cmdL = detail::vClamp( detail::vFiniteOr( slot.controls.leftTrackDrive, 0.0f ), -1.0f, 1.0f );
			cmdR = detail::vClamp( detail::vFiniteOr( slot.controls.rightTrackDrive, 0.0f ), -1.0f, 1.0f );
		} else {
			const float thr =
				detail::vClamp( detail::vFiniteOr( slot.controls.throttleCmd, 0.0f ), -1.0f, 1.0f );
			const float str = detail::vClamp( detail::vFiniteOr( slot.controls.steerCmd, 0.0f ), -1.0f, 1.0f );
			// +steerCmd = left turn (+r): right track drives forward (+X), left track drives reverse (-X)
			cmdL = detail::vClamp( thr - str, -1.0f, 1.0f );
			cmdR = detail::vClamp( thr + str, -1.0f, 1.0f );
		}
		const float brake01 = detail::vClamp( detail::vFiniteOr( slot.controls.brake01, 0.0f ), 0.0f, 1.0f );

		const VehVec3 upWorld = detail::quatRotate( st.body.orientation, VehVec3{ 0.0f, 0.0f, 1.0f } );
		const VehVec3 vBodyCoM = detail::quatRotateInv( st.body.orientation, st.body.velocityMps );
		st.forwardSpeedMps = vBodyCoM.x;
		st.yawRateRadS = st.body.angularVelBodyRadS.z;

		const float maxSprocketOmega = spec.maxTrackSpeedMps / detail::vMax( 0.05f, spec.sprocketRadiusM );
		const float patchArea = ( spec.trackWidthM * spec.trackContactLengthM ) / static_cast<float>( nRoad );

		auto simulateTrackSide = [&]( TrackSideState& side, float yLocal, float driveCmd ) noexcept {
			side.totalNormalLoadN = 0.0f;
			side.groundedRoadwheels = 0u;
			side.longitudinalForceN = 0.0f;

			// Sample soil & wetness at track centerline
			const VehVec3 trackCenterWorld =
				localToWorldPoint( st.body, VehVec3{ 0.0f, yLocal, spec.bogieMountZLocalM } );
			const GroundContactSample centerGround = queryGround( trackCenterWorld );
			float wetnessSoftening = 0.0f;
			const float effSurfMu =
				sampleEffectiveSurfaceFriction( centerGround, trackCenterWorld, wetnessSoftening );

			// Pass 1: Bogie roadwheel suspension loads (accounting for previous step sinkage)
			std::array<VehVec3, kMaxTrackRoadwheelsPerSide> contactLocals{};
			std::array<GroundContactSample, kMaxTrackRoadwheelsPerSide> rwGrounds{};

			for ( uint32_t i = 0u; i < nRoad; ++i ) {
				const float frac = static_cast<float>( i ) / static_cast<float>( nRoad - 1u );
				const float xLocal = ( 0.5f - frac ) * spec.trackContactLengthM;
				const VehVec3 mountLocal{ xLocal, yLocal, spec.bogieMountZLocalM };
				const VehVec3 mountWorld = localToWorldPoint( st.body, mountLocal );
				rwGrounds[i] = queryGround( mountWorld );

				const float effectiveGroundZ = rwGrounds[i].heightM - side.sinkageM;
				const float cosTilt = detail::vMax( 0.25f, detail::dot3( upWorld, rwGrounds[i].normalWorld ) );
				const float dist = ( mountWorld.z - effectiveGroundZ ) * rwGrounds[i].normalWorld.z / cosTilt;
				const float fullLen = spec.bogieRestLengthM + spec.roadwheelRadiusM;
				const float comp = fullLen - dist;

				if ( comp > 0.0f ) {
					const float clampedComp = detail::vMin( comp, spec.bogieMaxTravelM + 0.25f );
					const VehVec3 mountVelWorld = pointVelocityWorld( st.body, mountLocal );
					const float compVel = detail::vClamp(
						-detail::dot3( mountVelWorld, rwGrounds[i].normalWorld ) / cosTilt, -10.0f, 10.0f );
					const float cDamp =
						( compVel >= 0.0f ) ? spec.bogieDamperBumpNsM : spec.bogieDamperReboundNsM;
					float fz = spec.bogieSpringStiffnessNm * clampedComp + cDamp * compVel;
					if ( clampedComp > 0.85f * spec.bogieMaxTravelM ) {
						fz +=
							spec.bogieSpringStiffnessNm * 6.0f * ( clampedComp - 0.85f * spec.bogieMaxTravelM );
					}
					fz = detail::vMax( 0.0f, fz );
					side.roadwheelCompressionM[i] = clampedComp;
					side.roadwheelNormalLoadN[i] = fz;
					side.totalNormalLoadN += fz;
					++side.groundedRoadwheels;

					const float contactZ = spec.bogieMountZLocalM -
										   ( spec.bogieRestLengthM - clampedComp + spec.roadwheelRadiusM );
					contactLocals[i] = VehVec3{ xLocal, yLocal, contactZ };
					addForceWorldAtLocalPoint( st.body, rwGrounds[i].normalWorld * fz, mountLocal );
				} else {
					side.roadwheelCompressionM[i] = 0.0f;
					side.roadwheelNormalLoadN[i] = 0.0f;
				}
			}

			// Pass 2: Bekker-Wong sinkage & compaction resistance on soft soil / mud
			const float targetSinkageArea = spec.trackWidthM * spec.trackContactLengthM;
			side.meanGroundPressurePa =
				( targetSinkageArea > 1.0e-3f ) ? ( side.totalNormalLoadN / targetSinkageArea ) : 0.0f;
			float targetSinkM = 0.0f;
			float compResN = 0.0f;
			evaluateBekkerSinkageAndCompaction( side.totalNormalLoadN, spec.trackWidthM,
												spec.trackContactLengthM, centerGround.soil, wetnessSoftening,
												targetSinkM, compResN );
			// Smooth plastic sinkage approach so vehicle settles without bounce
			side.sinkageM = targetSinkM + ( side.sinkageM - targetSinkM ) * detail::vExp( -12.0f * dt );
			side.compactionResistanceN = compResN;

			// Pass 3: Sprocket drive & Wong shear traction + anisotropic lateral slewing resistance
			const float beltSpeed = side.sprocketOmegaRadS * spec.sprocketRadiusM;
			side.beltSpeedMps = beltSpeed;

			float totalTrackShearX = 0.0f;
			if ( side.groundedRoadwheels > 0u ) {
				const float compPerWheel = compResN / static_cast<float>( side.groundedRoadwheels );
				for ( uint32_t i = 0u; i < nRoad; ++i ) {
					const float fz = side.roadwheelNormalLoadN[i];
					if ( fz <= 1.0f ) {
						continue;
					}
					const VehVec3 vHub = pointVelocityBody( st.body, contactLocals[i] );
					const float vSlipX = beltSpeed - vHub.x;
					const float pLocal = fz / detail::vMax( 0.02f, patchArea );
					const float vRef =
						detail::vMax( detail::vMax( detail::vAbs( beltSpeed ), detail::vAbs( vHub.x ) ), 0.6f );
					const float jDisp = detail::vAbs( vSlipX ) * ( 0.35f * spec.trackContactLengthM ) / vRef;
					const float tauShear =
						evaluateWongTrackShearStress( pLocal, jDisp, rwGrounds[i].soil ) * effSurfMu;
					const float fxMax = detail::vMin( tauShear * patchArea, 1.35f * effSurfMu * fz );
					const float fxTraction = fxMax * ( vSlipX / detail::vSqrt( vSlipX * vSlipX + 0.09f ) );

					const float fComp = -compPerWheel * ( vHub.x / detail::vSqrt( vHub.x * vHub.x + 0.04f ) );
					const float muSlew = cfg_.trackSlewingFrictionScale * effSurfMu;
					const float fySlew = -muSlew * fz * ( vHub.y / detail::vSqrt( vHub.y * vHub.y + 0.09f ) );

					addForceBodyAtLocalPoint( st.body, VehVec3{ fxTraction + fComp, fySlew, 0.0f },
											  contactLocals[i] );
					totalTrackShearX += fxTraction;
				}
			}
			side.longitudinalForceN = totalTrackShearX;

			// Update sprocket angular speed with governor limiting to maxTrackSpeedMps
			const float speedFrac = detail::vClamp( 1.0f - detail::vAbs( side.sprocketOmegaRadS ) /
															   detail::vMax( 1.0f, maxSprocketOmega ),
													0.0f, 1.0f );
			const bool opposingMotion = ( driveCmd * side.sprocketOmegaRadS < 0.0f );
			const float driveTorque = driveCmd * spec.maxTrackDriveTorqueNm *
									  ( opposingMotion ? 1.0f : ( 0.20f + 0.80f * speedFrac ) );
			const float groundReactionTorque = -totalTrackShearX * spec.sprocketRadiusM;
			const float brakeTorque = brake01 * spec.maxTrackBrakeTorqueNm;

			const float effI = detail::vMax( 1.0f, spec.sprocketInertiaKgM2 ) +
							   dt * 0.25f * side.totalNormalLoadN * spec.sprocketRadiusM * spec.sprocketRadiusM;
			const float omegaTmp = side.sprocketOmegaRadS + dt * ( driveTorque + groundReactionTorque ) / effI;
			const float brakeDelta = dt * brakeTorque / detail::vMax( 1.0f, spec.sprocketInertiaKgM2 );
			if ( detail::vAbs( omegaTmp ) <= brakeDelta ) {
				side.sprocketOmegaRadS = 0.0f;
			} else {
				side.sprocketOmegaRadS = detail::vClamp( omegaTmp - detail::vSign( omegaTmp ) * brakeDelta,
														 -maxSprocketOmega, maxSprocketOmega );
			}
		};

		simulateTrackSide( st.leftTrack, +spec.trackHalfSpanM, cmdL );
		simulateTrackSide( st.rightTrack, -spec.trackHalfSpanM, cmdR );

		// Ambient wind & blast from PhysicalFieldBus
		const AmbientAirSample air = sampleAmbientAir( st.body.positionM );
		const VehVec3 vRelAir = st.body.velocityMps - air.windVelWorldMps;
		const float vMag = detail::len3( vRelAir );
		if ( vMag > 1.0e-3f ) {
			addForceWorldAtLocalPoint( st.body,
									   vRelAir * ( -0.5f * air.airDensityKgM3 * spec.aeroDragAreaM2 * vMag ),
									   VehVec3{ 0.0f, 0.0f, 0.0f } );
		}

		integrateRigidBody6D( st.body, dt, cfg_.gravityMps2 );
	}

	void stepFixedWing( Slot<FixedWingSpec, FixedWingControls, FixedWingState>& slot, float dt ) noexcept {
		const FixedWingSpec& spec = slot.spec;
		FixedWingState& st = slot.state;
		const uint32_t nSurf = std::min<uint32_t>( spec.surfaceCount, kMaxAeroSurfaces );

		const float throttle =
			detail::vClamp( detail::vFiniteOr( slot.controls.throttle01, 0.0f ), 0.0f, 1.0f );
		const float aileron =
			detail::vClamp( detail::vFiniteOr( slot.controls.aileronCmd, 0.0f ), -1.0f, 1.0f );
		const float elevator =
			detail::vClamp( detail::vFiniteOr( slot.controls.elevatorCmd, 0.0f ), -1.0f, 1.0f );
		const float rudder = detail::vClamp( detail::vFiniteOr( slot.controls.rudderCmd, 0.0f ), -1.0f, 1.0f );
		const float flap = detail::vClamp( detail::vFiniteOr( slot.controls.flap01, 0.0f ), 0.0f, 1.0f );

		clearAccumulators( st.body );

		const AmbientAirSample air = sampleAmbientAir( st.body.positionM );
		const VehVec3 vCoMRelAirWorld = st.body.velocityMps - air.windVelWorldMps;
		const VehVec3 vCoMRelAirBody = detail::quatRotateInv( st.body.orientation, vCoMRelAirWorld );
		st.airspeedMps = detail::len3( vCoMRelAirBody );
		st.angleOfAttackRad = detail::vAtan2( -vCoMRelAirBody.z, detail::vMax( 0.5f, vCoMRelAirBody.x ) );
		st.sideslipRad = detail::vAtan2( vCoMRelAirBody.y, detail::vMax( 0.5f, st.airspeedMps ) );

		st.totalLiftN = 0.0f;
		st.totalDragN = 0.0f;
		st.maxStallFactor01 = 0.0f;

		for ( uint32_t i = 0u; i < nSurf; ++i ) {
			const AeroSurfaceSpec& surf = spec.surfaces[i];
			const VehVec3 chord = detail::normalizeOr( surf.chordAxisBody, VehVec3{ 1.0f, 0.0f, 0.0f } );
			const VehVec3 normal = detail::normalizeOr( surf.normalAxisBody, VehVec3{ 0.0f, 0.0f, 1.0f } );
			const VehVec3 span =
				detail::normalizeOr( detail::cross3( normal, chord ), VehVec3{ 0.0f, 1.0f, 0.0f } );

			const VehVec3 vSurfWorld = pointVelocityWorld( st.body, surf.localPosM );
			const VehVec3 vRelBody =
				detail::quatRotateInv( st.body.orientation, vSurfWorld - air.windVelWorldMps );
			const float vChord = detail::dot3( vRelBody, chord );
			const float vNormal = detail::dot3( vRelBody, normal );
			const float vPlaneSq = vChord * vChord + vNormal * vNormal;

			if ( vPlaneSq <= 1.0e-4f ) {
				st.surfaceOutputs[i] = AirfoilEvalOutput{};
				continue;
			}

			const float alpha = detail::vAtan2( -vNormal, vChord ) + surf.incidenceRad;
			float ctrlDefl = 0.0f;
			switch ( surf.controlChannel ) {
				case kAeroControlAileron:
					ctrlDefl = aileron * surf.controlGainRad;
					break;
				case kAeroControlElevator:
					// +elevatorCmd (pull stick) -> negative tail lift -> nose UP (-My)
					ctrlDefl = -elevator * surf.controlGainRad;
					break;
				case kAeroControlRudder:
					// +rudderCmd (left pedal) -> pushes tail right (-Y) -> yaw LEFT (+Mz)
					ctrlDefl = -rudder * surf.controlGainRad;
					break;
				case kAeroControlFlap:
					ctrlDefl = flap * surf.controlGainRad;
					break;
				case kAeroControlNone:
				default:
					break;
			}
			const float surfFlap = surf.hasFlaps ? flap : 0.0f;
			const AirfoilEvalOutput af = evaluateThinAirfoilWithStall( surf.airfoil, alpha, ctrlDefl, surfFlap,
																	   cfg_.airfoilPostStallBlendRad );
			st.surfaceOutputs[i] = af;
			st.maxStallFactor01 = detail::vMax( st.maxStallFactor01, af.stallFactor01 );

			const float q = 0.5f * air.airDensityKgM3 * vPlaneSq;
			const float liftN = q * surf.areaM2 * af.cl;
			const float dragN = q * surf.areaM2 * af.cdTotal;

			const VehVec3 vPlaneVec = chord * vChord + normal * vNormal;
			const VehVec3 liftDir = detail::normalizeOr( detail::cross3( vPlaneVec, span ), normal );
			const VehVec3 dragDir = detail::normalizeOr( vRelBody * -1.0f, chord * -1.0f );

			addForceBodyAtLocalPoint( st.body, liftDir * liftN + dragDir * dragN, surf.localPosM );
			// Standard airfoil convention: cm < 0 is nose-down (+My around +spanAxis for wings)
			addTorqueBody( st.body, span * ( -q * surf.areaM2 * surf.meanChordM * af.cm ) );

			if ( detail::dot3( normal, VehVec3{ 0.0f, 0.0f, 1.0f } ) > 0.5f ) {
				st.totalLiftN += liftN;
			}
			st.totalDragN += dragN;
		}
		st.stalled = ( st.maxStallFactor01 > 0.45f );

		// Fuselage parasite drag + broadside lateral side-force + aerodynamic rate damping
		if ( st.airspeedMps > 0.05f ) {
			const float fuseDrag =
				0.5f * air.airDensityKgM3 * st.airspeedMps * st.airspeedMps * spec.fuselageDragAreaM2;
			const VehVec3 dragDir = detail::normalizeOr( vCoMRelAirBody * -1.0f, VehVec3{ -1.0f, 0.0f, 0.0f } );
			addForceBodyAtLocalPoint( st.body, dragDir * fuseDrag, VehVec3{ 0.0f, 0.0f, 0.0f } );
			const float fuseSideForceN = -0.5f * air.airDensityKgM3 * st.airspeedMps * vCoMRelAirBody.y *
										 ( spec.fuselageDragAreaM2 * 12.0f );
			addForceBodyAtLocalPoint( st.body, VehVec3{ 0.0f, fuseSideForceN, 0.0f },
									  VehVec3{ 0.0f, 0.0f, 0.0f } );
			st.totalDragN += fuseDrag;
		}
		const float speedScale = detail::vClamp( st.airspeedMps / 45.0f, 0.1f, 3.0f );
		const VehVec3 w = st.body.angularVelBodyRadS;
		addTorqueBody( st.body, VehVec3{ -spec.angularAeroDampingNmS.x * w.x * speedScale,
										 -spec.angularAeroDampingNmS.y * w.y * speedScale,
										 -spec.angularAeroDampingNmS.z * w.z * speedScale } );

		// Propulsion: Propeller (advance-speed thrust lapse) or Turbojet (density-scaled constant thrust)
		const float rhoRatio = air.airDensityKgM3 / detail::vMax( 0.05f, cfg_.defaultAirDensityKgM3 );
		float thrustN = throttle * spec.maxStaticThrustN * rhoRatio;
		if ( spec.propulsionKind == kPropulsionPropeller ) {
			const float vFwdPos = detail::vMax( 0.0f, vCoMRelAirBody.x );
			const float propLapse = detail::vClamp(
				1.0f - 0.35f * ( vFwdPos / detail::vMax( 10.0f, spec.maxPropAirspeedMps ) ), 0.25f, 1.0f );
			thrustN *= propLapse;
		}
		st.thrustN = thrustN;
		addForceBodyAtLocalPoint( st.body, VehVec3{ thrustN, 0.0f, 0.0f }, spec.thrustLocalPosM );

		integrateRigidBody6D( st.body, dt, cfg_.gravityMps2 );
	}

	void stepRotorcraft( Slot<RotorcraftSpec, RotorcraftControls, RotorcraftState>& slot, float dt ) noexcept {
		const RotorcraftSpec& spec = slot.spec;
		RotorcraftState& st = slot.state;

		const float collective01 =
			detail::vClamp( detail::vFiniteOr( slot.controls.collective01, 0.0f ), 0.0f, 1.0f );
		const float cycPitch =
			detail::vClamp( detail::vFiniteOr( slot.controls.cyclicPitchCmd, 0.0f ), -1.0f, 1.0f );
		const float cycRoll =
			detail::vClamp( detail::vFiniteOr( slot.controls.cyclicRollCmd, 0.0f ), -1.0f, 1.0f );
		const float yawPedal =
			detail::vClamp( detail::vFiniteOr( slot.controls.yawPedalCmd, 0.0f ), -1.0f, 1.0f );

		clearAccumulators( st.body );

		const AmbientAirSample air = sampleAmbientAir( st.body.positionM );
		const VehVec3 vHubWorld = pointVelocityWorld( st.body, spec.mainRotorHubLocalPosM );
		const VehVec3 vRelBody = detail::quatRotateInv( st.body.orientation, vHubWorld - air.windVelWorldMps );

		const float radius = detail::vMax( 0.5f, spec.mainRotorRadiusM );
		const float diskArea = kVehiclePi * radius * radius;
		const float omega = detail::vMax( 5.0f, spec.mainRotorNominalRpm * kVehicleRpmToRadS );
		st.mainRotorRpm = spec.mainRotorNominalRpm;

		const float vClimb = vRelBody.z;
		const float vHoriz = detail::vSqrt( vRelBody.x * vRelBody.x + vRelBody.y * vRelBody.y );
		const float thrustGuess =
			( st.mainRotorThrustN > 50.0f ) ? st.mainRotorThrustN : ( spec.massKg * cfg_.gravityMps2 );

		float vrsSeverity = 0.0f;
		float vh = 0.0f;
		const float vi =
			evaluateRotorInducedVelocityBemt( thrustGuess, air.airDensityKgM3, diskArea, vClimb, vHoriz,
											  cfg_.vrsAdvanceWashoutSpeedRatio, vrsSeverity, vh );
		st.mainRotorInducedVelMps = vi;
		st.hoverInducedVelMps = vh;
		st.vrsSeverity01 = vrsSeverity;
		st.inVortexRingState = ( vrsSeverity > 0.35f );

		// Fixed 6-ring x 8-azimuth Blade-Element Momentum Theory integration (0 allocs)
		constexpr uint32_t kRadialRings = 6u;
		constexpr uint32_t kAzimuthBins = 8u;
		const float rRoot = 0.20f * radius;
		const float dr = ( radius - rRoot ) / static_cast<float>( kRadialRings );
		const float theta0 =
			spec.minCollectiveRad + collective01 * ( spec.maxCollectiveRad - spec.minCollectiveRad );
		const float a1Fwd = cycPitch * spec.maxCyclicTiltRad;
		const float b1Right = cycRoll * spec.maxCyclicTiltRad;
		const float vrsThrustScale = 1.0f - cfg_.vrsMaxThrustLossFraction * vrsSeverity;

		float sumThrust = 0.0f;
		float sumTorque = 0.0f;
		const float bladeWeight = static_cast<float>( std::max<uint32_t>( 1u, spec.mainRotorBlades ) ) /
								  static_cast<float>( kAzimuthBins );

		for ( uint32_t ia = 0u; ia < kAzimuthBins; ++ia ) {
			const float psi = ( static_cast<float>( ia ) / static_cast<float>( kAzimuthBins ) ) * kVehicleTwoPi;
			const float sinPsi = detail::vSin( psi );
			const float cosPsi = detail::vCos( psi );
			// Advancing/retreating tangential airspeed component along blade
			const float vHorizTang = vRelBody.x * sinPsi - vRelBody.y * cosPsi;

			for ( uint32_t ir = 0u; ir < kRadialRings; ++ir ) {
				const float rMid = rRoot + ( static_cast<float>( ir ) + 0.5f ) * dr;
				const float rFrac = rMid / radius;
				const float uT = detail::vMax( 1.0f, omega * rMid + vHorizTang );
				// In VRS, recirculating vortex core keeps downwash Up elevated even while descending.
				const float uP = detail::vMax( 0.0f, vi + vClimb * ( 1.0f - 0.65f * vrsSeverity ) );
				const float phi = detail::vAtan2( uP, uT );
				const float thetaLocal = theta0 + spec.mainRotorTwistRad * ( rFrac - 0.5f );
				const float alphaElem = detail::vClamp( thetaLocal - phi, -0.35f, 0.35f );
				const float clElem = detail::vClamp( spec.mainRotorLiftSlopePerRad * alphaElem, -1.35f, 1.45f );
				const float cdElem = spec.mainRotorProfileCd0 + 0.08f * clElem * clElem;

				const float qElem =
					0.5f * air.airDensityKgM3 * ( uT * uT + uP * uP ) * spec.mainRotorChordM * dr;
				const float dL = qElem * clElem * vrsThrustScale;
				const float dD = qElem * cdElem;
				const float cosPhi = detail::vCos( phi );
				const float sinPhi = detail::vSin( phi );

				const float dT = dL * cosPhi - dD * sinPhi;
				const float dQ = ( dL * sinPhi + dD * cosPhi ) * rMid;
				sumThrust += dT * bladeWeight;
				sumTorque += dQ * bladeWeight;
			}
		}

		st.mainRotorThrustN = detail::vMax( 0.0f, sumThrust );
		st.mainRotorTorqueNm = detail::vMax( 0.0f, sumTorque );

		// Anti-torque tail rotor at (-tailArm, 0, z): pushing right (-Y) produces +Mz balancing -Q_main
		const float tailArm = detail::vMax( 0.5f, -spec.tailRotorLocalPosM.x );
		const float trimTailThrust =
			slot.controls.enableHeadingHold ? ( st.mainRotorTorqueNm / tailArm ) : 0.0f;
		float tailThrust = yawPedal * spec.tailRotorMaxThrustN;
		if ( slot.controls.enableHeadingHold ) {
			const float yawDampThrust = -spec.yawDamperGainNsM * st.body.angularVelBodyRadS.z / tailArm;
			tailThrust += trimTailThrust + yawDampThrust;
		}
		tailThrust = detail::vClamp( tailThrust, -spec.tailRotorMaxThrustN, spec.tailRotorMaxThrustN );
		st.tailRotorThrustN = tailThrust;

		// Apply tilted main rotor thrust vector + hover translating-tendency & attitude trim + hub flapping
		const float trimLatSin =
			slot.controls.enableHeadingHold
				? detail::vClamp( trimTailThrust / detail::vMax( 500.0f, st.mainRotorThrustN ), -0.14f, 0.14f )
				: 0.0f;
		const float latThrustTilt =
			detail::vClamp( b1Right - std::asin( trimLatSin ), -spec.maxCyclicTiltRad, spec.maxCyclicTiltRad );
		const VehVec3 rotorForceBody{
			st.mainRotorThrustN * detail::vSin( a1Fwd ),
			-st.mainRotorThrustN * detail::vSin( latThrustTilt ),
			st.mainRotorThrustN * detail::vCos( a1Fwd ) * detail::vCos( latThrustTilt ),
		};
		addForceBodyAtLocalPoint( st.body, rotorForceBody, spec.mainRotorHubLocalPosM );

		float rollSasTorqueNm = 0.0f;
		float pitchSasTorqueNm = 0.0f;
		if ( slot.controls.enableHeadingHold ) {
			const float hubTailDeltaZ = spec.mainRotorHubLocalPosM.z - spec.tailRotorLocalPosM.z;
			rollSasTorqueNm = hubTailDeltaZ * trimTailThrust - 0.33f * spec.hubFlappingMomentStiffnessNmRad *
																   detail::quatRollRad( st.body.orientation );
			pitchSasTorqueNm =
				-0.33f * spec.hubFlappingMomentStiffnessNmRad * detail::quatPitchRad( st.body.orientation );
		}
		addTorqueBody( st.body, VehVec3{ spec.hubFlappingMomentStiffnessNmRad * b1Right + rollSasTorqueNm,
										 spec.hubFlappingMomentStiffnessNmRad * a1Fwd + pitchSasTorqueNm,
										 -st.mainRotorTorqueNm } );
		addForceBodyAtLocalPoint( st.body, VehVec3{ 0.0f, -tailThrust, 0.0f }, spec.tailRotorLocalPosM );

		// Fuselage drag + rotor aerodynamic rate damping
		const float vMag = detail::len3( vRelBody );
		if ( vMag > 0.05f ) {
			const float fDrag = 0.5f * air.airDensityKgM3 * vMag * vMag * spec.fuselageDragAreaM2;
			addForceBodyAtLocalPoint(
				st.body, detail::normalizeOr( vRelBody * -1.0f, VehVec3{ 0.0f, 0.0f, 0.0f } ) * fDrag,
				VehVec3{ 0.0f, 0.0f, 0.0f } );
		}
		const VehVec3 w = st.body.angularVelBodyRadS;
		addTorqueBody( st.body, VehVec3{ -spec.angularDampingNmS.x * w.x, -spec.angularDampingNmS.y * w.y,
										 -spec.angularDampingNmS.z * w.z } );

		integrateRigidBody6D( st.body, dt, cfg_.gravityMps2 );
	}

	void stepWatercraft( Slot<WatercraftSpec, WatercraftControls, WatercraftState>& slot, float dt ) noexcept {
		const WatercraftSpec& spec = slot.spec;
		WatercraftState& st = slot.state;
		const uint32_t nPanels = std::min<uint32_t>( spec.panelCount, kMaxHullPanels );
		const uint32_t nFoils = std::min<uint32_t>( spec.foilCount, kMaxHydrofoils );

		const float throttle =
			detail::vClamp( detail::vFiniteOr( slot.controls.throttleCmd, 0.0f ), -1.0f, 1.0f );
		const float rudder = detail::vClamp( detail::vFiniteOr( slot.controls.rudderCmd, 0.0f ), -1.0f, 1.0f );
		const float foilPitch =
			detail::vClamp( detail::vFiniteOr( slot.controls.foilPitchCmd, 0.0f ), -1.0f, 1.0f );

		clearAccumulators( st.body );

		const WaterSurfaceSample cgWater = queryWater( st.body.positionM );
		const VehVec3 fwdWorld = detail::quatRotate( st.body.orientation, VehVec3{ 1.0f, 0.0f, 0.0f } );
		const VehVec3 vRelWaterCgWorld = st.body.velocityMps - cgWater.currentVelWorldMps;
		st.forwardSpeedThroughWaterMps = detail::dot3( vRelWaterCgWorld, fwdWorld );

		const float keelWorldZ = localToWorldPoint( st.body, VehVec3{ 0.0f, 0.0f, spec.hullKeelLocalZM } ).z;
		st.hullDraftM = detail::vMax( 0.0f, cgWater.surfaceHeightM - keelWorldZ );
		st.hullKeelClearanceM = keelWorldZ - cgWater.surfaceHeightM;

		// Pass 1: Froude number & Savitsky planing blend
		float froude = 0.0f;
		const float planingBlend = evaluateFroudePlaningBlend(
			detail::vMax( 0.0f, st.forwardSpeedThroughWaterMps ), spec.waterlineLengthM, cfg_.gravityMps2,
			cfg_.planingFroudeOnset, cfg_.planingFroudeFull, froude );
		st.froudeNumber = froude;
		st.planingBlend01 = planingBlend;

		// Pass 2: Multi-station Archimedes hydrostatic buoyancy, hull drag & wave-slam damping
		st.buoyancyForceN = 0.0f;
		st.submergedHullPanels = 0u;
		float wettedFracSum = 0.0f;

		for ( uint32_t i = 0u; i < nPanels; ++i ) {
			const HullBuoyancyPanelSpec& p = spec.panels[i];
			const VehVec3 pWorld = localToWorldPoint( st.body, p.localPosM );
			const WaterSurfaceSample ws = queryWater( pWorld );
			const float subFrac = detail::vClamp( ( ws.surfaceHeightM - pWorld.z + 0.5f * p.verticalHeightM ) /
													  detail::vMax( 0.05f, p.verticalHeightM ),
												  0.0f, 1.0f );
			if ( subFrac <= 1.0e-5f ) {
				continue;
			}
			++st.submergedHullPanels;
			wettedFracSum += subFrac;

			const float fBuoy = ws.waterDensityKgM3 * cfg_.gravityMps2 * p.volumeM3 * subFrac;
			st.buoyancyForceN += fBuoy;
			addForceWorldAtLocalPoint( st.body, VehVec3{ 0.0f, 0.0f, fBuoy }, p.localPosM );

			const VehVec3 vPanelRelWorld = pointVelocityWorld( st.body, p.localPosM ) - ws.currentVelWorldMps;
			const VehVec3 vPanelRelBody = detail::quatRotateInv( st.body.orientation, vPanelRelWorld );

			// Anisotropic hull drag (wave-making longitudinal drag drops cleanly once planing)
			const float longDragScale = 1.0f - 0.72f * planingBlend;
			const float wetArea = p.areaM2 * subFrac;
			const float halfRhoA = 0.5f * ws.waterDensityKgM3 * wetArea;
			const VehVec3 fDragBody{
				-halfRhoA * spec.hullDragCoeffLong * longDragScale * vPanelRelBody.x *
					detail::vAbs( vPanelRelBody.x ),
				-halfRhoA * spec.hullDragCoeffLat * vPanelRelBody.y * detail::vAbs( vPanelRelBody.y ),
				-halfRhoA * spec.hullDragCoeffVert * vPanelRelBody.z * detail::vAbs( vPanelRelBody.z ),
			};
			addForceBodyAtLocalPoint( st.body, fDragBody, p.localPosM );

			// Wave-slam vertical entry impact + waterplane radiation heave damping
			const float vEntry = detail::vMax( 0.0f, ws.waveVerticalVelMps - vPanelRelWorld.z );
			const float radiationArea = p.areaM2 * detail::vSqrt( subFrac );
			const float fSlamZ =
				ws.waterDensityKgM3 * wetArea * cfg_.waveSlamDampingCoeff * p.slamCoeff * vEntry * vEntry -
				spec.heaveLinearDampingPerM2 * radiationArea * ( vPanelRelWorld.z - ws.waveVerticalVelMps );
			addForceWorldAtLocalPoint( st.body, VehVec3{ 0.0f, 0.0f, fSlamZ }, p.localPosM );
		}

		// Pass 3: Savitsky dynamic planing lift when hull is in contact with water
		st.planingLiftN = 0.0f;
		if ( nPanels > 0u && st.submergedHullPanels > 0u && planingBlend > 1.0e-4f ) {
			const float hullWettedFrac =
				detail::vClamp( wettedFracSum / static_cast<float>( nPanels ) * 5.0f, 0.15f, 1.0f );
			const float trimRad =
				detail::vMax( 0.03f, -detail::quatPitchRad( st.body.orientation ) + spec.hullStaticTrimRad );
			st.planingLiftN =
				evaluateSavitskyPlaningLift( st.forwardSpeedThroughWaterMps, cgWater.waterDensityKgM3,
											 spec.beamM, trimRad, spec.deadriseRad, planingBlend ) *
				hullWettedFrac;
			addForceWorldAtLocalPoint( st.body, VehVec3{ 0.0f, 0.0f, st.planingLiftN },
									   spec.planingLiftLocalPosM );
		}

		// Pass 4: Submerged Hydrofoils (lift-to-drag in water density with free-surface ventilation height
		// control)
		st.hydrofoilLiftN = 0.0f;
		st.submergedHydrofoils = 0u;
		for ( uint32_t i = 0u; i < nFoils; ++i ) {
			const HydrofoilSpec& foil = spec.foils[i];
			const VehVec3 fWorld = localToWorldPoint( st.body, foil.localPosM );
			const WaterSurfaceSample ws = queryWater( fWorld );
			const float depth = ws.surfaceHeightM - fWorld.z;
			if ( depth <= 0.0f ) {
				continue;
			}
			++st.submergedHydrofoils;

			const float ventDepth =
				detail::vMax( 0.05f, cfg_.hydrofoilVentilationDepthChords * foil.meanChordM );
			const float ventScale = detail::vClamp( depth / ventDepth, 0.0f, 1.0f );

			const VehVec3 vFoilRelWorld = pointVelocityWorld( st.body, foil.localPosM ) - ws.currentVelWorldMps;
			const VehVec3 vRelBody = detail::quatRotateInv( st.body.orientation, vFoilRelWorld );
			const float vPlaneSq = vRelBody.x * vRelBody.x + vRelBody.z * vRelBody.z;
			if ( vPlaneSq <= 1.0e-4f ) {
				continue;
			}
			const float alpha = detail::vAtan2( -vRelBody.z, vRelBody.x ) + foil.incidenceRad;
			const float ctrl = foilPitch * foil.pitchControlGainRad;
			const AirfoilEvalOutput af =
				evaluateThinAirfoilWithStall( foil.airfoil, alpha, ctrl, 0.0f, cfg_.airfoilPostStallBlendRad );

			const float q = 0.5f * ws.waterDensityKgM3 * vPlaneSq;
			const float liftN = q * foil.areaM2 * af.cl * ventScale;
			const float dragN = q * foil.areaM2 * af.cdTotal;

			const VehVec3 vPlaneVec{ vRelBody.x, 0.0f, vRelBody.z };
			const VehVec3 liftDir = detail::normalizeOr(
				detail::cross3( vPlaneVec, VehVec3{ 0.0f, 1.0f, 0.0f } ), VehVec3{ 0.0f, 0.0f, 1.0f } );
			const VehVec3 dragDir = detail::normalizeOr( vRelBody * -1.0f, VehVec3{ -1.0f, 0.0f, 0.0f } );

			addForceBodyAtLocalPoint( st.body, liftDir * liftN + dragDir * dragN, foil.localPosM );
			st.hydrofoilLiftN += liftN;
		}
		st.foilBorne = ( nFoils > 0u && st.submergedHydrofoils > 0u && st.hullKeelClearanceM > 0.05f );

		// Pass 5: Propeller / Waterjet propulsion & hydrodynamic rudder steering
		const VehVec3 propWorld = localToWorldPoint( st.body, spec.propulsorLocalPosM );
		const WaterSurfaceSample propWater = queryWater( propWorld );
		st.thrustN = 0.0f;
		if ( propWorld.z < propWater.surfaceHeightM + 0.15f ) {
			if ( spec.propulsionKind == kWaterPropulsionWaterjet ) {
				st.thrustN = evaluateWaterjetThrust( throttle, st.forwardSpeedThroughWaterMps,
													 spec.waterjetMaxMassFlowKgS, spec.waterjetMaxJetVelMps );
				const float vecAngle = rudder * spec.waterjetMaxVectorAngleRad;
				// +rudder (turn left +Mz): vector jet to push stern right (-Y)
				const VehVec3 fJetBody{ st.thrustN * detail::vCos( vecAngle ),
										-st.thrustN * detail::vSin( vecAngle ), 0.0f };
				addForceBodyAtLocalPoint( st.body, fJetBody, spec.propulsorLocalPosM );
			} else {
				const float speedRatio = detail::vClamp( detail::vMax( 0.0f, st.forwardSpeedThroughWaterMps ) /
															 detail::vMax( 2.0f, spec.maxPropSpeedMps ),
														 0.0f, 1.0f );
				st.thrustN = throttle * spec.maxPropThrustN * ( 1.0f - 0.30f * speedRatio );
				addForceBodyAtLocalPoint( st.body, VehVec3{ st.thrustN, 0.0f, 0.0f }, spec.propulsorLocalPosM );
			}
		}

		// Submerged rudder
		const VehVec3 rudWorld = localToWorldPoint( st.body, spec.rudderLocalPosM );
		const WaterSurfaceSample rudWater = queryWater( rudWorld );
		if ( rudWorld.z < rudWater.surfaceHeightM ) {
			const VehVec3 vRudBody = detail::quatRotateInv(
				st.body.orientation,
				pointVelocityWorld( st.body, spec.rudderLocalPosM ) - rudWater.currentVelWorldMps );
			const float vFlow = detail::vMax(
				detail::vAbs( vRudBody.x ), 0.2f * detail::vSqrt( detail::vMax( 0.0f, st.thrustN / 100.0f ) ) );
			const float qRud = 0.5f * rudWater.waterDensityKgM3 * vFlow * vFlow;
			const float deltaRud = rudder * spec.rudderMaxAngleRad;
			const float fyRud = -qRud * spec.rudderAreaM2 * 3.2f * detail::vSin( deltaRud );
			addForceBodyAtLocalPoint( st.body, VehVec3{ 0.0f, fyRud, 0.0f }, spec.rudderLocalPosM );
		}

		// Hydrodynamic angular damping when in water (hull or foils submerged)
		if ( st.submergedHullPanels > 0u || st.submergedHydrofoils > 0u ) {
			const float angScale = ( st.submergedHullPanels > 0u ) ? 1.0f : 0.45f;
			const VehVec3 w = st.body.angularVelBodyRadS;
			addTorqueBody( st.body, VehVec3{ -spec.angularHydroDampingNmS.x * w.x * angScale,
											 -spec.angularHydroDampingNmS.y * w.y * angScale,
											 -spec.angularHydroDampingNmS.z * w.z * angScale } );
		}

		integrateRigidBody6D( st.body, dt, cfg_.gravityMps2 );
	}

	void stepGearTrain( Slot<GearTrainSpec, GearTrainControls, GearTrainState>& slot, float dt ) noexcept {
		const GearTrainSpec& spec = slot.spec;
		GearTrainState& st = slot.state;
		const uint32_t stages = std::min<uint32_t>( std::max<uint32_t>( 1u, spec.stageCount ), kMaxGearStages );
		const uint32_t nShafts = stages + 1u;

		const float tauIn = detail::vFiniteOr( slot.controls.inputTorqueNm, 0.0f );
		const float tauLoad = detail::vFiniteOr( slot.controls.loadTorqueNm, 0.0f );

		float totalRatio = 1.0f;
		for ( uint32_t s = 0u; s < stages; ++s ) {
			totalRatio *= detail::vMax( 0.05f, spec.stageRatios[s] );
		}
		st.totalRatio = totalRatio;

		const float kMesh = detail::vMax(
			0.0f, detail::vFiniteOr( ( spec.meshStiffnessNmRad > 0.0f ) ? spec.meshStiffnessNmRad
																		: cfg_.gearMeshDefaultStiffnessNmRad,
									 0.0f ) );
		const float cMesh = detail::vMax(
			0.0f, detail::vFiniteOr( ( spec.meshDampingNmsRad >= 0.0f ) ? spec.meshDampingNmsRad
																		: cfg_.gearMeshDefaultDampingNmsRad,
									 0.0f ) );

		std::array<float, kMaxGearStages + 1u> invInertias{};
		for ( uint32_t sh = 0u; sh < nShafts; ++sh ) {
			invInertias[sh] = 1.0f / detail::vMax( 1.0e-4f, spec.shaftInertiasKgM2[sh] );
		}

		const float inputVisc = detail::vMax( 0.0f, detail::vFiniteOr( spec.inputViscousDampingNmS, 0.0f ) );
		const float outputVisc = detail::vMax( 0.0f, detail::vFiniteOr( spec.outputViscousDampingNmS, 0.0f ) );
		float maxOmegaN = 0.0f;
		float maxDampingRate = detail::vMax( inputVisc * invInertias[0], outputVisc * invInertias[stages] );
		for ( uint32_t s = 0u; s < stages; ++s ) {
			const float ratioS = detail::vMax( 0.05f, detail::vFiniteOr( spec.stageRatios[s], 1.0f ) );
			const float invIEff = invInertias[s] + ratioS * ratioS * invInertias[s + 1u];
			maxOmegaN = detail::vMax( maxOmegaN, std::sqrt( detail::vMax( 0.0f, kMesh * invIEff ) ) );
			maxDampingRate = detail::vMax( maxDampingRate, cMesh * invIEff );
		}
		const float rateScale = detail::vMax( 4.0f * maxOmegaN, 2.5f * maxDampingRate );
		const float reqSubstepsF =
			( dt > 0.0f && rateScale > 0.0f ) ? std::ceil( dt * rateScale ) : 16.0f;
		const uint32_t substeps = static_cast<uint32_t>( detail::vClamp( reqSubstepsF, 16.0f, 512.0f ) );
		const float subDt = dt / static_cast<float>( substeps );
		const float inputViscDenom = 1.0f + subDt * inputVisc * invInertias[0];
		const float outputViscDenom = 1.0f + subDt * outputVisc * invInertias[stages];

		float lastOutTorque = 0.0f;
		bool anyDeadzone = false;

		for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
			st.shaftOmegaRadS[0] = detail::vFiniteOr(
				( st.shaftOmegaRadS[0] + subDt * tauIn * invInertias[0] ) / inputViscDenom, 0.0f );
			st.shaftOmegaRadS[stages] = detail::vFiniteOr(
				( st.shaftOmegaRadS[stages] - subDt * tauLoad * invInertias[stages] ) / outputViscDenom, 0.0f );

			for ( uint32_t s = 0u; s < stages; ++s ) {
				const float n = detail::vMax( 0.05f, detail::vFiniteOr( spec.stageRatios[s], 1.0f ) );
				const float halfBacklash =
					0.5f * detail::vMax( 0.0f, detail::vFiniteOr( spec.stageBacklashRad[s], 0.0f ) );
				const float eta =
					detail::vClamp( detail::vFiniteOr( spec.stageEfficiencies[s], 0.95f ), 0.1f, 1.0f );

				const float w0 = st.shaftOmegaRadS[s];
				const float w1 = st.shaftOmegaRadS[s + 1u];
				const float relAngle0 = st.shaftAngleRad[s] - n * st.shaftAngleRad[s + 1u];
				const float relVel = w0 - n * w1;
				const float relAnglePred = relAngle0 + subDt * relVel;

				float penPred = 0.0f;
				if ( relAnglePred > halfBacklash ) {
					penPred = relAnglePred - halfBacklash;
				} else if ( relAnglePred < -halfBacklash ) {
					penPred = relAnglePred + halfBacklash;
				}

				float tIn = 0.0f;
				float tOut = 0.0f;
				if ( penPred == 0.0f ) {
					anyDeadzone = true;
				} else {
					const float rawNum = kMesh * penPred + cMesh * relVel;
					const bool forwardDrive = ( rawNum * w0 >= 0.0f );
					const float invIEffDir =
						forwardDrive ? ( invInertias[s] + eta * n * n * invInertias[s + 1u] )
									 : ( eta * invInertias[s] + n * n * invInertias[s + 1u] );
					const float denom = 1.0f + ( kMesh * subDt * subDt + cMesh * subDt ) * invIEffDir;
					float tauPinion = rawNum / denom;
					if ( penPred > 0.0f ) {
						tauPinion = detail::vMax( 0.0f, tauPinion );
					} else {
						tauPinion = detail::vMin( 0.0f, tauPinion );
					}
					if ( forwardDrive ) {
						tIn = -tauPinion;
						tOut = eta * n * tauPinion;
					} else {
						tIn = -eta * tauPinion;
						tOut = n * tauPinion;
					}
					st.shaftOmegaRadS[s] = detail::vFiniteOr( w0 + subDt * tIn * invInertias[s], 0.0f );
					st.shaftOmegaRadS[s + 1u] =
						detail::vFiniteOr( w1 + subDt * tOut * invInertias[s + 1u], 0.0f );
				}
				if ( s == stages - 1u ) {
					lastOutTorque = tOut;
				}
			}

			for ( uint32_t sh = 0u; sh < nShafts; ++sh ) {
				st.shaftAngleRad[sh] =
					detail::vFiniteOr( st.shaftAngleRad[sh] + subDt * st.shaftOmegaRadS[sh], 0.0f );
			}
		}

		st.transmittedOutputTorqueNm = lastOutTorque;
		st.inputPowerW = tauIn * st.shaftOmegaRadS[0];
		st.outputPowerW = lastOutTorque * st.shaftOmegaRadS[stages];
		st.inBacklashDeadzone = anyDeadzone;
	}

	void stepBeltDrive( Slot<BeltDriveSpec, BeltDriveControls, BeltDriveState>& slot, float dt ) noexcept {
		const BeltDriveSpec& spec = slot.spec;
		BeltDriveState& st = slot.state;

		const float r1 = detail::vMax( 1.0e-3f, spec.driverRadiusM );
		const float r2 = detail::vMax( 1.0e-3f, spec.drivenRadiusM );
		const float ratio = r2 / r1;
		const float tauDrive = detail::vFiniteOr( slot.controls.driverTorqueNm, 0.0f );
		const float tauLoad = detail::vFiniteOr( slot.controls.loadTorqueNm, 0.0f );

		const float tauMax =
			evaluateCapstanBeltTorqueLimit( spec.beltPretensionN, spec.beltFrictionMu, spec.wrapAngleRad, r1 );
		st.maxCapstanTorqueNm = tauMax;

		constexpr uint32_t kBeltSubsteps = 8u;
		const float subDt = dt / static_cast<float>( kBeltSubsteps );
		const float invI1 = 1.0f / detail::vMax( 1.0e-4f, spec.driverInertiaKgM2 );
		const float invI2 = 1.0f / detail::vMax( 1.0e-4f, spec.drivenInertiaKgM2 );
		const float kCreep = detail::vMax( 0.0f, detail::vFiniteOr( spec.beltCreepStiffnessNsM, 1600.0f ) );
		const float creepImplicDenom = 1.0f + subDt * kCreep * ( r1 * r1 * invI1 + r2 * r2 * invI2 );
		for ( uint32_t sub = 0u; sub < kBeltSubsteps; ++sub ) {
			const float w1Pred =
				st.driverOmegaRadS + subDt * ( tauDrive - spec.bearingDampingNmS * st.driverOmegaRadS ) * invI1;
			const float w2Pred =
				st.drivenOmegaRadS + subDt * ( -tauLoad - spec.bearingDampingNmS * st.drivenOmegaRadS ) * invI2;
			const float vSlipNext = ( w1Pred * r1 - w2Pred * r2 ) / creepImplicDenom;
			const float tauOnDriverRaw = kCreep * vSlipNext * r1;
			const float tauBelt = detail::vClamp( tauOnDriverRaw, -tauMax, tauMax );
			st.slipping = ( detail::vAbs( tauOnDriverRaw ) > tauMax );
			st.transmittedDriverTorqueNm = tauBelt;
			st.transmittedDrivenTorqueNm = tauBelt * ratio;

			const float net1 = tauDrive - tauBelt - spec.bearingDampingNmS * st.driverOmegaRadS;
			const float net2 = tauBelt * ratio - tauLoad - spec.bearingDampingNmS * st.drivenOmegaRadS;
			st.driverOmegaRadS = detail::vFiniteOr( st.driverOmegaRadS + subDt * net1 * invI1, 0.0f );
			st.drivenOmegaRadS = detail::vFiniteOr( st.drivenOmegaRadS + subDt * net2 * invI2, 0.0f );
			const float v1 = st.driverOmegaRadS * r1;
			const float v2 = st.drivenOmegaRadS * r2;
			st.slipRatio =
				( v1 - v2 ) / detail::vMax( detail::vMax( detail::vAbs( v1 ), detail::vAbs( v2 ) ), 0.1f );
		}
	}

	void stepCableWinch( Slot<CableWinchSpec, CableWinchControls, CableWinchState>& slot, float dt ) noexcept {
		const CableWinchSpec& spec = slot.spec;
		CableWinchState& st = slot.state;

		const float rDrum = detail::vMax( 0.02f, spec.drumRadiusM );
		const float motorTorque = detail::vFiniteOr( slot.controls.motorTorqueNm, 0.0f );
		const float brake01 = detail::vClamp( detail::vFiniteOr( slot.controls.brake01, 0.0f ), 0.0f, 1.0f );
		const float brakeCap = brake01 * spec.maxBrakeTorqueNm;

		constexpr uint32_t kWinchSubsteps = 8u;
		const float subDt = dt / static_cast<float>( kWinchSubsteps );

		for ( uint32_t sub = 0u; sub < kWinchSubsteps; ++sub ) {
			const float cableLen = detail::vClamp( spec.initialCableLengthM - rDrum * st.drumAngleRad,
												   spec.minCableLengthM, spec.maxCableLengthM );
			st.cableLengthM = cableLen;
			const float dropDist = spec.anchorHeightM - st.loadHeightM;
			const float stretch = dropDist - cableLen;

			float tension = 0.0f;
			st.tensionLimitActive = false;
			if ( stretch > 0.0f ) {
				const float stretchVel = -st.loadVelMps + rDrum * st.drumOmegaRadS;
				tension =
					detail::vMax( 0.0f, spec.cableStiffnessNm * stretch + spec.cableDampingNsM * stretchVel );
				if ( tension > spec.maxTensionN ) {
					tension = spec.maxTensionN;
					st.tensionLimitActive = true;
				}
			}
			st.cableTensionN = tension;

			// Suspended load vertical dynamics
			const float fLoad =
				tension - spec.loadMassKg * cfg_.gravityMps2 - spec.loadAirDampingNsM * st.loadVelMps;
			st.loadVelMps = detail::vFiniteOr(
				st.loadVelMps + subDt * fLoad / detail::vMax( 1.0e-2f, spec.loadMassKg ), 0.0f );
			st.loadHeightM = detail::vFiniteOr( st.loadHeightM + subDt * st.loadVelMps, 0.0f );
			if ( st.loadHeightM > spec.anchorHeightM - spec.minCableLengthM ) {
				st.loadHeightM = spec.anchorHeightM - spec.minCableLengthM;
				if ( st.loadVelMps > 0.0f ) {
					st.loadVelMps = 0.0f;
				}
			}

			// Drum rotation with holding brake (clamps static drum cleanly to zero)
			const float netTorqueNoBrake =
				motorTorque - tension * rDrum - spec.drumViscousDampingNmS * st.drumOmegaRadS;
			const float invIDrum = 1.0f / detail::vMax( 0.05f, spec.drumInertiaKgM2 );
			if ( detail::vAbs( st.drumOmegaRadS ) < 1.0e-4f && detail::vAbs( netTorqueNoBrake ) <= brakeCap ) {
				st.drumOmegaRadS = 0.0f;
				st.brakeHolding = ( brakeCap > 0.0f );
			} else {
				st.brakeHolding = false;
				const float omegaTmp = st.drumOmegaRadS + subDt * netTorqueNoBrake * invIDrum;
				const float brakeDelta = subDt * brakeCap * invIDrum;
				if ( detail::vAbs( omegaTmp ) <= brakeDelta ) {
					st.drumOmegaRadS = 0.0f;
					st.brakeHolding = ( brakeCap > 0.0f );
				} else {
					st.drumOmegaRadS = omegaTmp - detail::vSign( omegaTmp ) * brakeDelta;
				}
			}
			st.drumAngleRad += subDt * st.drumOmegaRadS;
			const float minAngle = ( spec.initialCableLengthM - spec.maxCableLengthM ) / rDrum;
			const float maxAngle = ( spec.initialCableLengthM - spec.minCableLengthM ) / rDrum;
			if ( st.drumAngleRad < minAngle ) {
				st.drumAngleRad = minAngle;
				if ( st.drumOmegaRadS < 0.0f ) {
					st.drumOmegaRadS = 0.0f;
				}
			} else if ( st.drumAngleRad > maxAngle ) {
				st.drumAngleRad = maxAngle;
				if ( st.drumOmegaRadS > 0.0f ) {
					st.drumOmegaRadS = 0.0f;
				}
			}
		}
	}

	void stepLinearPiston( Slot<LinearPistonSpec, LinearPistonControls, LinearPistonState>& slot,
						   float dt ) noexcept {
		const LinearPistonSpec& spec = slot.spec;
		LinearPistonState& st = slot.state;

		const float valve = detail::vClamp( detail::vFiniteOr( slot.controls.valveCmd, 0.0f ), -1.0f, 1.0f );
		const float extForce = detail::vFiniteOr( slot.controls.externalLoadForceN, 0.0f );

		const float rBore = detail::vMax( 0.005f, spec.boreRadiusM );
		const float rRod = detail::vClamp( spec.rodRadiusM, 0.0f, 0.90f * rBore );
		const float aCap = kVehiclePi * rBore * rBore;
		const float aRod = kVehiclePi * ( rBore * rBore - rRod * rRod );
		const float stroke = detail::vMax( 0.02f, spec.strokeLengthM );

		constexpr uint32_t kPistonSubsteps = 8u;
		const float subDt = dt / static_cast<float>( kPistonSubsteps );

		for ( uint32_t sub = 0u; sub < kPistonSubsteps; ++sub ) {
			const float volCap = spec.deadVolumeM3 + aCap * st.extensionM;
			const float volRod = spec.deadVolumeM3 + aRod * ( stroke - st.extensionM );

			const float pTargetCap = ( valve >= 0.0f ) ? spec.supplyPressurePa : spec.tankPressurePa;
			const float pTargetRod = ( valve >= 0.0f ) ? spec.tankPressurePa : spec.supplyPressurePa;
			const float valveMag = detail::vAbs( valve );

			if ( spec.fluidKind == kPistonFluidHydraulic ) {
				// Stiff-safe compressible hydraulic chamber integration with orifice flow-pressure drop
				if ( valveMag > 1.0e-4f ) {
					const float qMax = detail::vMax( 1.0e-6f, spec.valveFlowRateM3S * valveMag );
					const float pDropSpan = detail::vMax( 1.0e4f, spec.supplyPressurePa - spec.tankPressurePa );
					const float flowFracCap = detail::vClamp( ( aCap * st.velocityMps ) / qMax, -2.0f, 2.0f );
					const float flowFracRod = detail::vClamp( ( -aRod * st.velocityMps ) / qMax, -2.0f, 2.0f );
					const float pCapEq =
						detail::vClamp( pTargetCap - flowFracCap * detail::vAbs( flowFracCap ) * pDropSpan,
										spec.tankPressurePa, spec.reliefPressurePa );
					const float pRodEq =
						detail::vClamp( pTargetRod - flowFracRod * detail::vAbs( flowFracRod ) * pDropSpan,
										spec.tankPressurePa, spec.reliefPressurePa );
					// Bulk-modulus chamber fill time constant (higher bulk modulus => faster pressure response)
					const float refConductance = qMax / detail::vMax( 1.0e4f, pDropSpan );
					const float tauCap = detail::vMax(
						subDt * 2.0f,
						volCap / detail::vMax( 1.0f, cfg_.hydraulicOilBulkModulusPa * refConductance ) );
					const float tauRod = detail::vMax(
						subDt * 2.0f,
						volRod / detail::vMax( 1.0f, cfg_.hydraulicOilBulkModulusPa * refConductance ) );
					st.capPressurePa = pCapEq + ( st.capPressurePa - pCapEq ) * detail::vExp( -subDt / tauCap );
					st.rodPressurePa = pRodEq + ( st.rodPressurePa - pRodEq ) * detail::vExp( -subDt / tauRod );
				} else {
					// Closed-center hydraulic lock resists rod displacement proportionally to bulk modulus
					const float bulkStiffCap = detail::vMin(
						2.0e8f, cfg_.hydraulicOilBulkModulusPa / detail::vMax( 1.0e-5f, volCap ) * 1.0e-4f );
					const float bulkStiffRod = detail::vMin(
						2.0e8f, cfg_.hydraulicOilBulkModulusPa / detail::vMax( 1.0e-5f, volRod ) * 1.0e-4f );
					st.capPressurePa =
						detail::vClamp( st.capPressurePa - bulkStiffCap * aCap * st.velocityMps * subDt,
										spec.tankPressurePa, spec.reliefPressurePa );
					st.rodPressurePa =
						detail::vClamp( st.rodPressurePa + bulkStiffRod * aRod * st.velocityMps * subDt,
										spec.tankPressurePa, spec.reliefPressurePa );
				}
			} else {
				// Polytropic pneumatic gas chamber
				const float gamma = cfg_.pneumaticPolytropicGamma;
				const float tauFill = 0.08f / detail::vMax( 0.05f, valveMag );
				if ( valveMag > 1.0e-4f ) {
					st.capPressurePa +=
						( pTargetCap - st.capPressurePa ) * ( 1.0f - detail::vExp( -subDt / tauFill ) );
					st.rodPressurePa +=
						( pTargetRod - st.rodPressurePa ) * ( 1.0f - detail::vExp( -subDt / tauFill ) );
				}
				const float safeVolCap = detail::vMax( 1.0e-5f, detail::vFiniteOr( volCap, 1.0e-5f ) );
				const float safeVolRod = detail::vMax( 1.0e-5f, detail::vFiniteOr( volRod, 1.0e-5f ) );
				st.capPressurePa *=
					detail::vMax( 0.2f, 1.0f - gamma * ( aCap * st.velocityMps * subDt ) / safeVolCap );
				st.rodPressurePa *=
					detail::vMax( 0.2f, 1.0f + gamma * ( aRod * st.velocityMps * subDt ) / safeVolRod );
				st.capPressurePa =
					detail::vClamp( st.capPressurePa, spec.tankPressurePa, spec.reliefPressurePa );
				st.rodPressurePa =
					detail::vClamp( st.rodPressurePa, spec.tankPressurePa, spec.reliefPressurePa );
			}

			const float fAct =
				evaluateLinearPistonForce( st.capPressurePa, st.rodPressurePa, aCap, aRod, st.velocityMps,
										   spec.sealCoulombFrictionN, spec.viscousDampingNsM );
			st.outputForceN = fAct;
			const float fGrav = -spec.loadMassKg * cfg_.gravityMps2 * detail::vSin( spec.mountInclineRad );
			const float accel = ( fAct + fGrav - extForce ) / detail::vMax( 1.0e-2f, spec.loadMassKg );
			st.velocityMps = detail::vFiniteOr( st.velocityMps + subDt * accel, 0.0f );
			st.extensionM = detail::vFiniteOr( st.extensionM + subDt * st.velocityMps, 0.0f );

			st.atEndStop = false;
			if ( st.extensionM <= 0.0f ) {
				st.extensionM = 0.0f;
				if ( st.velocityMps < 0.0f ) {
					st.velocityMps = 0.0f;
				}
				st.atEndStop = true;
			} else if ( st.extensionM >= stroke ) {
				st.extensionM = stroke;
				if ( st.velocityMps > 0.0f ) {
					st.velocityMps = 0.0f;
				}
				st.atEndStop = true;
			}
		}
	}

	void stepFlywheel( Slot<FlywheelSpec, FlywheelControls, FlywheelState>& slot, float dt ) noexcept {
		const FlywheelSpec& spec = slot.spec;
		FlywheelState& st = slot.state;

		const float invI = 1.0f / detail::vMax( 1.0e-4f, spec.inertiaKgM2 );
		const float tauApplied = detail::vFiniteOr( slot.controls.appliedTorqueNm, 0.0f );
		const float tauDragCont = spec.windageDragNmS2 * st.omegaRadS * detail::vAbs( st.omegaRadS ) +
								  spec.bearingViscousDragNmS * st.omegaRadS;

		const float omegaTmp = st.omegaRadS + dt * ( tauApplied - tauDragCont ) * invI;
		const float coulDelta = dt * detail::vMax( 0.0f, spec.bearingCoulombDragNm ) * invI;
		if ( detail::vAbs( omegaTmp ) <= coulDelta &&
			 detail::vAbs( tauApplied ) <= spec.bearingCoulombDragNm ) {
			st.omegaRadS = 0.0f;
		} else {
			st.omegaRadS = detail::vClamp( omegaTmp - detail::vSign( omegaTmp ) * coulDelta,
										   -spec.maxSafeOmegaRadS, spec.maxSafeOmegaRadS );
		}
		st.angleRad = detail::vFiniteOr( st.angleRad + dt * st.omegaRadS, 0.0f );
		st.kineticEnergyJ = 0.5f * spec.inertiaKgM2 * st.omegaRadS * st.omegaRadS;
		st.angularMomentumKgM2S = spec.inertiaKgM2 * st.omegaRadS;
	}

	VehicleAndMachineryDynamicsConfig cfg_{};
	bool initialized_ = false;
	float timeAccumulatorSec_ = 0.0f;
	uint64_t totalFixedSteps_ = 0ull;

	const engine::core::fields::PhysicalFieldBus* fieldBus_ = nullptr;
	GroundQueryFn groundQueryFn_ = nullptr;
	void* groundQueryCtx_ = nullptr;
	WaterQueryFn waterQueryFn_ = nullptr;
	void* waterQueryCtx_ = nullptr;

	std::vector<WheeledSlot> wheeled_{};
	std::vector<TrackedSlot> tracked_{};
	std::vector<FixedWingSlot> fixedWing_{};
	std::vector<RotorcraftSlot> rotorcraft_{};
	std::vector<WatercraftSlot> watercraft_{};
	std::vector<GearTrainSlot> gearTrains_{};
	std::vector<BeltDriveSlot> beltDrives_{};
	std::vector<CableWinchSlot> cableWinches_{};
	std::vector<LinearPistonSlot> linearPistons_{};
	std::vector<FlywheelSlot> flywheels_{};

public:
	VehicleAndMachineryWorld() noexcept = default;
	explicit VehicleAndMachineryWorld( const VehicleAndMachineryDynamicsConfig& cfg ) { initialize( cfg ); }

	void initialize( const VehicleAndMachineryDynamicsConfig& cfg ) {
		cfg_ = cfg;
		timeAccumulatorSec_ = 0.0f;
		totalFixedSteps_ = 0ull;
		if ( !cfg.enabled ) {
			shutdown();
			return;
		}
		wheeled_.assign( cfg.maxWheeledVehicles, {} );
		tracked_.assign( cfg.maxTrackedVehicles, {} );
		fixedWing_.assign( cfg.maxFixedWingAircraft, {} );
		rotorcraft_.assign( cfg.maxRotorcraft, {} );
		watercraft_.assign( cfg.maxWatercraft, {} );
		gearTrains_.assign( cfg.maxGearTrains, {} );
		beltDrives_.assign( cfg.maxBeltDrives, {} );
		cableWinches_.assign( cfg.maxCableWinches, {} );
		linearPistons_.assign( cfg.maxLinearPistons, {} );
		flywheels_.assign( cfg.maxFlywheels, {} );
		initialized_ = true;
	}

	void shutdown() noexcept {
		releaseVector( wheeled_ );
		releaseVector( tracked_ );
		releaseVector( fixedWing_ );
		releaseVector( rotorcraft_ );
		releaseVector( watercraft_ );
		releaseVector( gearTrains_ );
		releaseVector( beltDrives_ );
		releaseVector( cableWinches_ );
		releaseVector( linearPistons_ );
		releaseVector( flywheels_ );
		initialized_ = false;
		timeAccumulatorSec_ = 0.0f;
		totalFixedSteps_ = 0ull;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const VehicleAndMachineryDynamicsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint64_t totalFixedSteps() const noexcept { return totalFixedSteps_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return wheeled_.capacity() * sizeof( WheeledSlot ) + tracked_.capacity() * sizeof( TrackedSlot ) +
			   fixedWing_.capacity() * sizeof( FixedWingSlot ) +
			   rotorcraft_.capacity() * sizeof( RotorcraftSlot ) +
			   watercraft_.capacity() * sizeof( WatercraftSlot ) +
			   gearTrains_.capacity() * sizeof( GearTrainSlot ) +
			   beltDrives_.capacity() * sizeof( BeltDriveSlot ) +
			   cableWinches_.capacity() * sizeof( CableWinchSlot ) +
			   linearPistons_.capacity() * sizeof( LinearPistonSlot ) +
			   flywheels_.capacity() * sizeof( FlywheelSlot );
	}

	void attachPhysicalFieldBus( const engine::core::fields::PhysicalFieldBus* bus ) noexcept {
		fieldBus_ = bus;
	}
	void setGroundQueryCallback( GroundQueryFn fn, void* ctx ) noexcept {
		groundQueryFn_ = fn;
		groundQueryCtx_ = ctx;
	}
	void setWaterQueryCallback( WaterQueryFn fn, void* ctx ) noexcept {
		waterQueryFn_ = fn;
		waterQueryCtx_ = ctx;
	}

	// ---- Entity Creation & Destruction (0 allocs inside pre-allocated pool) ----

	[[nodiscard]] WheeledVehicleHandle
	createWheeledVehicle( const WheeledVehicleSpec& spec, VehVec3 posM = { 0.0f, 0.0f, 0.52f },
						  VehQuat orient = detail::quatIdentity() ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<WheeledSlot, WheeledVehicleHandle>( wheeled_ );
		if ( auto* s = resolveSlot( wheeled_, h ) ) {
			s->spec = spec;
			s->controls = WheeledVehicleControls{};
			s->state = WheeledVehicleState{};
			s->state.body.massKg = spec.massKg;
			s->state.body.inertiaDiagKgM2 = spec.inertiaDiagKgM2;
			s->state.body.positionM = detail::sanitizeVec3( posM );
			s->state.body.orientation = detail::quatNormalize( orient );
			s->state.engineRpm = spec.idleRpm;
		}
		return h;
	}
	bool destroyWheeledVehicle( WheeledVehicleHandle h ) noexcept { return freeSlot( wheeled_, h ); }

	[[nodiscard]] TrackedVehicleHandle
	createTrackedVehicle( const TrackedVehicleSpec& spec, VehVec3 posM = { 0.0f, 0.0f, 0.94f },
						  VehQuat orient = detail::quatIdentity() ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<TrackedSlot, TrackedVehicleHandle>( tracked_ );
		if ( auto* s = resolveSlot( tracked_, h ) ) {
			s->spec = spec;
			s->controls = TrackedVehicleControls{};
			s->state = TrackedVehicleState{};
			s->state.body.massKg = spec.massKg;
			s->state.body.inertiaDiagKgM2 = spec.inertiaDiagKgM2;
			s->state.body.positionM = detail::sanitizeVec3( posM );
			s->state.body.orientation = detail::quatNormalize( orient );
		}
		return h;
	}
	bool destroyTrackedVehicle( TrackedVehicleHandle h ) noexcept { return freeSlot( tracked_, h ); }

	[[nodiscard]] FixedWingHandle createFixedWing( const FixedWingSpec& spec,
												   VehVec3 posM = { 0.0f, 0.0f, 500.0f },
												   VehVec3 velWorldMps = { 55.0f, 0.0f, 0.0f },
												   VehQuat orient = detail::quatIdentity() ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<FixedWingSlot, FixedWingHandle>( fixedWing_ );
		if ( auto* s = resolveSlot( fixedWing_, h ) ) {
			s->spec = spec;
			s->controls = FixedWingControls{};
			s->state = FixedWingState{};
			s->state.body.massKg = spec.massKg;
			s->state.body.inertiaDiagKgM2 = spec.inertiaDiagKgM2;
			s->state.body.positionM = detail::sanitizeVec3( posM );
			s->state.body.velocityMps = detail::sanitizeVec3( velWorldMps );
			s->state.body.orientation = detail::quatNormalize( orient );
		}
		return h;
	}
	bool destroyFixedWing( FixedWingHandle h ) noexcept { return freeSlot( fixedWing_, h ); }

	[[nodiscard]] RotorcraftHandle createRotorcraft( const RotorcraftSpec& spec,
													 VehVec3 posM = { 0.0f, 0.0f, 50.0f },
													 VehQuat orient = detail::quatIdentity() ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<RotorcraftSlot, RotorcraftHandle>( rotorcraft_ );
		if ( auto* s = resolveSlot( rotorcraft_, h ) ) {
			s->spec = spec;
			s->controls = RotorcraftControls{};
			s->state = RotorcraftState{};
			s->state.body.massKg = spec.massKg;
			s->state.body.inertiaDiagKgM2 = spec.inertiaDiagKgM2;
			s->state.body.positionM = detail::sanitizeVec3( posM );
			s->state.body.orientation = detail::quatNormalize( orient );
			s->state.mainRotorRpm = spec.mainRotorNominalRpm;
		}
		return h;
	}
	bool destroyRotorcraft( RotorcraftHandle h ) noexcept { return freeSlot( rotorcraft_, h ); }

	[[nodiscard]] WatercraftHandle createWatercraft( const WatercraftSpec& spec,
													 VehVec3 posM = { 0.0f, 0.0f, 0.15f },
													 VehQuat orient = detail::quatIdentity() ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<WatercraftSlot, WatercraftHandle>( watercraft_ );
		if ( auto* s = resolveSlot( watercraft_, h ) ) {
			s->spec = spec;
			s->controls = WatercraftControls{};
			s->state = WatercraftState{};
			s->state.body.massKg = spec.massKg;
			s->state.body.inertiaDiagKgM2 = spec.inertiaDiagKgM2;
			s->state.body.positionM = detail::sanitizeVec3( posM );
			s->state.body.orientation = detail::quatNormalize( orient );
		}
		return h;
	}
	bool destroyWatercraft( WatercraftHandle h ) noexcept { return freeSlot( watercraft_, h ); }

	[[nodiscard]] GearTrainHandle createGearTrain( const GearTrainSpec& spec ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<GearTrainSlot, GearTrainHandle>( gearTrains_ );
		if ( auto* s = resolveSlot( gearTrains_, h ) ) {
			s->spec = spec;
			s->controls = GearTrainControls{};
			s->state = GearTrainState{};
		}
		return h;
	}
	bool destroyGearTrain( GearTrainHandle h ) noexcept { return freeSlot( gearTrains_, h ); }

	[[nodiscard]] BeltDriveHandle createBeltDrive( const BeltDriveSpec& spec ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<BeltDriveSlot, BeltDriveHandle>( beltDrives_ );
		if ( auto* s = resolveSlot( beltDrives_, h ) ) {
			s->spec = spec;
			s->controls = BeltDriveControls{};
			s->state = BeltDriveState{};
		}
		return h;
	}
	bool destroyBeltDrive( BeltDriveHandle h ) noexcept { return freeSlot( beltDrives_, h ); }

	[[nodiscard]] CableWinchHandle createCableWinch( const CableWinchSpec& spec ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<CableWinchSlot, CableWinchHandle>( cableWinches_ );
		if ( auto* s = resolveSlot( cableWinches_, h ) ) {
			s->spec = spec;
			s->controls = CableWinchControls{};
			s->state = CableWinchState{};
			s->state.cableLengthM = spec.initialCableLengthM;
			s->state.loadHeightM = spec.anchorHeightM - spec.initialCableLengthM;
		}
		return h;
	}
	bool destroyCableWinch( CableWinchHandle h ) noexcept { return freeSlot( cableWinches_, h ); }

	[[nodiscard]] LinearPistonHandle createLinearPiston( const LinearPistonSpec& spec ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<LinearPistonSlot, LinearPistonHandle>( linearPistons_ );
		if ( auto* s = resolveSlot( linearPistons_, h ) ) {
			s->spec = spec;
			s->controls = LinearPistonControls{};
			s->state = LinearPistonState{};
			s->state.capPressurePa = spec.tankPressurePa;
			s->state.rodPressurePa = spec.tankPressurePa;
		}
		return h;
	}
	bool destroyLinearPiston( LinearPistonHandle h ) noexcept { return freeSlot( linearPistons_, h ); }

	[[nodiscard]] FlywheelHandle createFlywheel( const FlywheelSpec& spec,
												 float initialOmegaRadS = 0.0f ) noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		auto h = allocateSlot<FlywheelSlot, FlywheelHandle>( flywheels_ );
		if ( auto* s = resolveSlot( flywheels_, h ) ) {
			s->spec = spec;
			s->controls = FlywheelControls{};
			s->state = FlywheelState{};
			s->state.omegaRadS = detail::vFiniteOr( initialOmegaRadS, 0.0f );
			s->state.kineticEnergyJ = 0.5f * spec.inertiaKgM2 * s->state.omegaRadS * s->state.omegaRadS;
			s->state.angularMomentumKgM2S = spec.inertiaKgM2 * s->state.omegaRadS;
		}
		return h;
	}
	bool destroyFlywheel( FlywheelHandle h ) noexcept { return freeSlot( flywheels_, h ); }

	// ---- Controls & State Accessors ----

	bool setWheeledControls( WheeledVehicleHandle h, const WheeledVehicleControls& c ) noexcept {
		if ( auto* s = resolveSlot( wheeled_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const WheeledVehicleState* wheeledState( WheeledVehicleHandle h ) const noexcept {
		const auto* s = resolveSlotConst( wheeled_, h );
		return s ? &s->state : nullptr;
	}
	[[nodiscard]] WheeledVehicleState* wheeledStateMutable( WheeledVehicleHandle h ) noexcept {
		auto* s = resolveSlot( wheeled_, h );
		return s ? &s->state : nullptr;
	}

	bool setTrackedControls( TrackedVehicleHandle h, const TrackedVehicleControls& c ) noexcept {
		if ( auto* s = resolveSlot( tracked_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const TrackedVehicleState* trackedState( TrackedVehicleHandle h ) const noexcept {
		const auto* s = resolveSlotConst( tracked_, h );
		return s ? &s->state : nullptr;
	}
	[[nodiscard]] TrackedVehicleState* trackedStateMutable( TrackedVehicleHandle h ) noexcept {
		auto* s = resolveSlot( tracked_, h );
		return s ? &s->state : nullptr;
	}

	bool setFixedWingControls( FixedWingHandle h, const FixedWingControls& c ) noexcept {
		if ( auto* s = resolveSlot( fixedWing_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const FixedWingState* fixedWingState( FixedWingHandle h ) const noexcept {
		const auto* s = resolveSlotConst( fixedWing_, h );
		return s ? &s->state : nullptr;
	}
	[[nodiscard]] FixedWingState* fixedWingStateMutable( FixedWingHandle h ) noexcept {
		auto* s = resolveSlot( fixedWing_, h );
		return s ? &s->state : nullptr;
	}

	bool setRotorcraftControls( RotorcraftHandle h, const RotorcraftControls& c ) noexcept {
		if ( auto* s = resolveSlot( rotorcraft_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const RotorcraftState* rotorcraftState( RotorcraftHandle h ) const noexcept {
		const auto* s = resolveSlotConst( rotorcraft_, h );
		return s ? &s->state : nullptr;
	}
	[[nodiscard]] RotorcraftState* rotorcraftStateMutable( RotorcraftHandle h ) noexcept {
		auto* s = resolveSlot( rotorcraft_, h );
		return s ? &s->state : nullptr;
	}

	bool setWatercraftControls( WatercraftHandle h, const WatercraftControls& c ) noexcept {
		if ( auto* s = resolveSlot( watercraft_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const WatercraftState* watercraftState( WatercraftHandle h ) const noexcept {
		const auto* s = resolveSlotConst( watercraft_, h );
		return s ? &s->state : nullptr;
	}
	[[nodiscard]] WatercraftState* watercraftStateMutable( WatercraftHandle h ) noexcept {
		auto* s = resolveSlot( watercraft_, h );
		return s ? &s->state : nullptr;
	}

	bool setGearTrainControls( GearTrainHandle h, const GearTrainControls& c ) noexcept {
		if ( auto* s = resolveSlot( gearTrains_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const GearTrainState* gearTrainState( GearTrainHandle h ) const noexcept {
		const auto* s = resolveSlotConst( gearTrains_, h );
		return s ? &s->state : nullptr;
	}

	bool setBeltDriveControls( BeltDriveHandle h, const BeltDriveControls& c ) noexcept {
		if ( auto* s = resolveSlot( beltDrives_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const BeltDriveState* beltDriveState( BeltDriveHandle h ) const noexcept {
		const auto* s = resolveSlotConst( beltDrives_, h );
		return s ? &s->state : nullptr;
	}

	bool setCableWinchControls( CableWinchHandle h, const CableWinchControls& c ) noexcept {
		if ( auto* s = resolveSlot( cableWinches_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const CableWinchState* cableWinchState( CableWinchHandle h ) const noexcept {
		const auto* s = resolveSlotConst( cableWinches_, h );
		return s ? &s->state : nullptr;
	}

	bool setLinearPistonControls( LinearPistonHandle h, const LinearPistonControls& c ) noexcept {
		if ( auto* s = resolveSlot( linearPistons_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const LinearPistonState* linearPistonState( LinearPistonHandle h ) const noexcept {
		const auto* s = resolveSlotConst( linearPistons_, h );
		return s ? &s->state : nullptr;
	}

	bool setFlywheelControls( FlywheelHandle h, const FlywheelControls& c ) noexcept {
		if ( auto* s = resolveSlot( flywheels_, h ) ) {
			s->controls = c;
			return true;
		}
		return false;
	}
	[[nodiscard]] const FlywheelState* flywheelState( FlywheelHandle h ) const noexcept {
		const auto* s = resolveSlotConst( flywheels_, h );
		return s ? &s->state : nullptr;
	}

	// ---- Deterministic Fixed-Step Advancement (0 heap allocations) ----

	void stepFixed( float fixedDtSec ) noexcept {
		if ( !isEnabled() || !detail::isFiniteFloat( fixedDtSec ) || !( fixedDtSec > 0.0f ) ) {
			return;
		}
		const float dt = detail::vClamp( fixedDtSec, 1.0e-4f, 0.05f );
		for ( auto& slot : wheeled_ ) {
			if ( slot.active ) {
				stepWheeledVehicle( slot, dt );
			}
		}
		for ( auto& slot : tracked_ ) {
			if ( slot.active ) {
				stepTrackedVehicle( slot, dt );
			}
		}
		for ( auto& slot : fixedWing_ ) {
			if ( slot.active ) {
				stepFixedWing( slot, dt );
			}
		}
		for ( auto& slot : rotorcraft_ ) {
			if ( slot.active ) {
				stepRotorcraft( slot, dt );
			}
		}
		for ( auto& slot : watercraft_ ) {
			if ( slot.active ) {
				stepWatercraft( slot, dt );
			}
		}
		for ( auto& slot : gearTrains_ ) {
			if ( slot.active ) {
				stepGearTrain( slot, dt );
			}
		}
		for ( auto& slot : beltDrives_ ) {
			if ( slot.active ) {
				stepBeltDrive( slot, dt );
			}
		}
		for ( auto& slot : cableWinches_ ) {
			if ( slot.active ) {
				stepCableWinch( slot, dt );
			}
		}
		for ( auto& slot : linearPistons_ ) {
			if ( slot.active ) {
				stepLinearPiston( slot, dt );
			}
		}
		for ( auto& slot : flywheels_ ) {
			if ( slot.active ) {
				stepFlywheel( slot, dt );
			}
		}
		++totalFixedSteps_;
	}

	uint32_t step( float frameDtSec ) noexcept {
		if ( !isEnabled() || !detail::isFiniteFloat( frameDtSec ) || !( frameDtSec > 0.0f ) ) {
			return 0u;
		}
		const float dtFixed = detail::vClamp( cfg_.fixedTimeStepSec, 1.0e-4f, 0.05f );
		const float maxAccum = dtFixed * static_cast<float>( cfg_.maxSubstepsPerCall );
		timeAccumulatorSec_ = detail::vMin( timeAccumulatorSec_ + frameDtSec, maxAccum );
		uint32_t executed = 0u;
		while ( timeAccumulatorSec_ + 1.0e-7f >= dtFixed && executed < cfg_.maxSubstepsPerCall ) {
			stepFixed( dtFixed );
			timeAccumulatorSec_ = detail::vMax( 0.0f, timeAccumulatorSec_ - dtFixed );
			++executed;
		}
		return executed;
	}

	[[nodiscard]] bool verifyAllStatesFinite() const noexcept {
		auto bodyFinite = []( const RigidBodyKinematics6D& b ) noexcept {
			return detail::isFiniteVec3( b.positionM ) && detail::isFiniteVec3( b.velocityMps ) &&
				   detail::isFiniteQuat( b.orientation ) && detail::isFiniteVec3( b.angularVelBodyRadS );
		};
		for ( const auto& s : wheeled_ ) {
			if ( s.active && ( !bodyFinite( s.state.body ) || !detail::isFiniteFloat( s.state.engineRpm ) ||
							   !detail::isFiniteFloat( s.state.turboBoostBar ) ) ) {
				return false;
			}
		}
		for ( const auto& s : tracked_ ) {
			if ( s.active &&
				 ( !bodyFinite( s.state.body ) || !detail::isFiniteFloat( s.state.leftTrack.sinkageM ) ||
				   !detail::isFiniteFloat( s.state.rightTrack.sinkageM ) ) ) {
				return false;
			}
		}
		for ( const auto& s : fixedWing_ ) {
			if ( s.active && ( !bodyFinite( s.state.body ) || !detail::isFiniteFloat( s.state.totalLiftN ) ||
							   !detail::isFiniteFloat( s.state.totalDragN ) ) ) {
				return false;
			}
		}
		for ( const auto& s : rotorcraft_ ) {
			if ( s.active &&
				 ( !bodyFinite( s.state.body ) || !detail::isFiniteFloat( s.state.mainRotorThrustN ) ||
				   !detail::isFiniteFloat( s.state.vrsSeverity01 ) ) ) {
				return false;
			}
		}
		for ( const auto& s : watercraft_ ) {
			if ( s.active &&
				 ( !bodyFinite( s.state.body ) || !detail::isFiniteFloat( s.state.buoyancyForceN ) ||
				   !detail::isFiniteFloat( s.state.hydrofoilLiftN ) ) ) {
				return false;
			}
		}
		for ( const auto& s : gearTrains_ ) {
			if ( s.active && ( !detail::isFiniteFloat( s.state.shaftOmegaRadS[0] ) ||
							   !detail::isFiniteFloat( s.state.transmittedOutputTorqueNm ) ) ) {
				return false;
			}
		}
		for ( const auto& s : beltDrives_ ) {
			if ( s.active && ( !detail::isFiniteFloat( s.state.driverOmegaRadS ) ||
							   !detail::isFiniteFloat( s.state.drivenOmegaRadS ) ) ) {
				return false;
			}
		}
		for ( const auto& s : cableWinches_ ) {
			if ( s.active && ( !detail::isFiniteFloat( s.state.loadHeightM ) ||
							   !detail::isFiniteFloat( s.state.cableTensionN ) ) ) {
				return false;
			}
		}
		for ( const auto& s : linearPistons_ ) {
			if ( s.active && ( !detail::isFiniteFloat( s.state.extensionM ) ||
							   !detail::isFiniteFloat( s.state.capPressurePa ) ) ) {
				return false;
			}
		}
		for ( const auto& s : flywheels_ ) {
			if ( s.active && ( !detail::isFiniteFloat( s.state.omegaRadS ) ||
							   !detail::isFiniteFloat( s.state.kineticEnergyJ ) ) ) {
				return false;
			}
		}
		return true;
	}
};

} // namespace engine::physics::vehicles

#endif // ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_HPP_INCLUDED
