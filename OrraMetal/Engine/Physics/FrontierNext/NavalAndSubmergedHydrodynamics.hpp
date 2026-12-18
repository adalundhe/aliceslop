#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_HPP_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Naval & Submerged Hydrodynamics Host + GPU
//
// Pure C++20 Deterministic 6-DOF Naval Vessel Solver + Compartmentalized
// Flooding & Capsize + Propeller/Cavitation/Rudder/Oars + Kelvin V-Wake
// Injection Grid + Strict Mirrored JSON Config + Isolated Objective-C++
// Metal 3.1 GPU Compute Engine.
//
// Invariants:
//   - 100% engine-generic (zero game-specific headers or symbols).
//   - Zero-cost disabled path (0 B CPU & GPU allocated when cfg.enabled == false).
//   - Zero steady-state heap allocations in stepFixed(), injectKelvinWakeCpu(),
//     and GPU encoding.
//   - Exact CPU <-> Metal 3.1 parity (< 1e-4, typically < 1e-6).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::physics::frontier {

// ============================================================================
// Strict Mirrored JSON Configuration
// (`Engine/Config/Physics/FrontierNext/naval_and_submerged_hydrodynamics_config.json`)
// ============================================================================
struct NavalAndSubmergedHydrodynamicsConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	bool enablePlaning = true;
	bool enableKelvinWake = true;
	bool enableFreeSurfaceMoment = true;

	float fixedTimeStepSec = 1.0f / 60.0f;
	float gravityMps2 = kNavalStdGravityMps2;
	float waterDensityKgM3 = kNavalSeawaterDensityKgM3;
	float waterKinematicViscosityM2S = kNavalSeawaterViscosityM2S;

	float planingFroudeOnset = 0.48f;
	float planingFroudeFull = 1.25f;
	float addedMassSurgeRatio = 0.10f;
	float addedMassSwayRatio = 0.88f;
	float addedMassHeaveRatio = 1.05f;
	float addedInertiaRollRatio = 0.38f;
	float addedInertiaPitchRatio = 0.72f;
	float addedInertiaYawRatio = 0.65f;
	float radiationLinearDampingPerS = 0.25f;
	float radiationAngularDampingPerS = 0.45f;

	float defaultTorricelliCd = 0.62f;
	float freeSurfaceEffectGain = 1.0f;
	float capsizeRollThresholdDeg = 85.0f;

	uint32_t wakeGridDimX = 96u;
	uint32_t wakeGridDimY = 96u;
	float wakeCellSizeM = 1.0f;
	float wakeOriginXM = -48.0f;
	float wakeOriginYM = -48.0f;
	float maxWakeDistanceM = 120.0f;
	float wakeCuspFoamGain = 1.15f;
	float wakeSternTurbulenceDecayM = 28.0f;

	[[nodiscard]] bool operator==( const NavalAndSubmergedHydrodynamicsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<NavalAndSubmergedHydrodynamicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		NavalAndSubmergedHydrodynamicsConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		c.enablePlaning = r.requireBool( "enable_planing" );
		c.enableKelvinWake = r.requireBool( "enable_kelvin_wake" );
		c.enableFreeSurfaceMoment = r.requireBool( "enable_free_surface_moment" );

		c.fixedTimeStepSec = r.requireFloat( "fixed_time_step_sec", 1.0e-4f, 0.05f );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", 0.1f, 50.0f );
		c.waterDensityKgM3 = r.requireFloat( "water_density_kg_m3", 500.0f, 1500.0f );
		c.waterKinematicViscosityM2S = r.requireFloat( "water_kinematic_viscosity_m2_s", 1.0e-7f, 1.0e-3f );

		c.planingFroudeOnset = r.requireFloat( "planing_froude_onset", 0.10f, 2.0f );
		c.planingFroudeFull = r.requireFloat( "planing_froude_full", 0.20f, 4.0f );
		c.addedMassSurgeRatio = r.requireFloat( "added_mass_surge_ratio", 0.0f, 2.0f );
		c.addedMassSwayRatio = r.requireFloat( "added_mass_sway_ratio", 0.0f, 3.0f );
		c.addedMassHeaveRatio = r.requireFloat( "added_mass_heave_ratio", 0.0f, 3.0f );
		c.addedInertiaRollRatio = r.requireFloat( "added_inertia_roll_ratio", 0.0f, 3.0f );
		c.addedInertiaPitchRatio = r.requireFloat( "added_inertia_pitch_ratio", 0.0f, 3.0f );
		c.addedInertiaYawRatio = r.requireFloat( "added_inertia_yaw_ratio", 0.0f, 3.0f );
		c.radiationLinearDampingPerS = r.requireFloat( "radiation_linear_damping_per_s", 0.0f, 10.0f );
		c.radiationAngularDampingPerS = r.requireFloat( "radiation_angular_damping_per_s", 0.0f, 10.0f );

		c.defaultTorricelliCd = r.requireFloat( "default_torricelli_cd", 0.10f, 1.0f );
		c.freeSurfaceEffectGain = r.requireFloat( "free_surface_effect_gain", 0.0f, 3.0f );
		c.capsizeRollThresholdDeg = r.requireFloat( "capsize_roll_threshold_deg", 45.0f, 160.0f );

		c.wakeGridDimX = r.requireUint( "wake_grid_dim_x", 8u, 2048u );
		c.wakeGridDimY = r.requireUint( "wake_grid_dim_y", 8u, 2048u );
		if ( r.ok() &&
			 static_cast<uint64_t>( c.wakeGridDimX ) * static_cast<uint64_t>( c.wakeGridDimY ) > 4194304ull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "wake_grid_dim_y",
					"Kelvin wake grid exceeds 4M hardware allocation guard" );
		}
		c.wakeCellSizeM = r.requireFloat( "wake_cell_size_m", 0.05f, 50.0f );
		c.wakeOriginXM = r.requireFloat( "wake_origin_x_m", -1.0e6f, 1.0e6f );
		c.wakeOriginYM = r.requireFloat( "wake_origin_y_m", -1.0e6f, 1.0e6f );
		c.maxWakeDistanceM = r.requireFloat( "max_wake_distance_m", 5.0f, 2000.0f );
		c.wakeCuspFoamGain = r.requireFloat( "wake_cusp_foam_gain", 0.0f, 5.0f );
		c.wakeSternTurbulenceDecayM = r.requireFloat( "wake_stern_turbulence_decay_m", 1.0f, 500.0f );

		if ( r.ok() && c.planingFroudeOnset >= c.planingFroudeFull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "planing_froude_onset",
					"planing_froude_onset must be strictly less than planing_froude_full" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NavalAndSubmergedHydrodynamicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<NavalAndSubmergedHydrodynamicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NavalAndSubmergedHydrodynamicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NavalAndSubmergedHydrodynamicsConfig>( "Physics/FrontierNext/NavalAndSubmergedHydrodynamics" );
	}
};

// ============================================================================
// Compartmentalized Flooding, Oars, Controls & Telemetry Structs
// ============================================================================
struct HullWatertightCompartment {
	NavalVec3 localCenterM{ 0.0f, 0.0f, 0.0f };
	NavalVec3 halfExtentsM{ 2.0f, 1.0f, 1.2f };
	NavalVec3 breachLocalPosM{ 0.0f, 2.0f, -0.8f };
	float floodedVolumeM3 = 0.0f;
	float breachAreaM2 = 0.0f;
	float dischargeCoeffCd = 0.62f;
	float bilgePumpM3S = 0.0f;
	bool active = true;

	[[nodiscard]] float maxVolumeM3() const noexcept {
		return 8.0f * std::max( 0.05f, halfExtentsM.x ) * std::max( 0.05f, halfExtentsM.y ) *
			   std::max( 0.05f, halfExtentsM.z );
	}

	// Free-surface transverse second moment of area I_fs,xx = L * B^3 / 12.
	[[nodiscard]] float freeSurfaceInertiaXX() const noexcept {
		const float l = 2.0f * std::max( 0.05f, halfExtentsM.x );
		const float b = 2.0f * std::max( 0.05f, halfExtentsM.y );
		return ( l * b * b * b ) / 12.0f;
	}
};

struct NavalOarSweepParams {
	float bladeAreaM2 = 0.14f;
	float bladeDragCoeff = 1.45f;
	float leverArmYM = 1.6f;
	float strokeRadiusM = 1.8f;
	float strokeFreqHz = 0.65f;
	float oarVelocityMps = 3.2f;
};

struct NavalVesselControls {
	float propellerRpm = 0.0f;
	float rudderAngleRad = 0.0f;
	float portOarEffort01 = 0.0f;
	float starboardOarEffort01 = 0.0f;
};

struct VesselHydroTelemetry {
	NavalVec3 totalForceWorldN{ 0.0f, 0.0f, 0.0f };
	NavalVec3 totalTorqueBodyNm{ 0.0f, 0.0f, 0.0f };
	NavalVec3 compositeCgLocalM{ 0.0f, 0.0f, 0.0f };
	float totalBuoyancyZN = 0.0f;
	float totalPlaningLiftN = 0.0f;
	float totalDragN = 0.0f;
	float submergedAreaM2 = 0.0f;
	float displacedVolumeM3 = 0.0f;
	float floodedWaterMassKg = 0.0f;
	float totalMassKg = 0.0f;
	float rollAngleDeg = 0.0f;
	float pitchAngleDeg = 0.0f;
	float yawAngleDeg = 0.0f;
	float metacentricHeightGmM = 0.0f;
	float freeSurfaceGmPenaltyM = 0.0f;
	float forwardSpeedMps = 0.0f;
	float froudeNumber = 0.0f;
	NavalPropellerOutput propeller{};
	NavalRudderForceResult rudder{};
	float oarSurgeImpulseN = 0.0f;
	bool isCapsized = false;
};

// ============================================================================
// Pure C++20 Host Naval & Submerged Hydrodynamics Engine
// ============================================================================
class NavalAndSubmergedHydrodynamicsEngine {
	NavalAndSubmergedHydrodynamicsConfig cfg_{};

	// Vessel 6-DOF kinematics & mass properties.
	NavalVec3 posM_{ 0.0f, 0.0f, 0.25f };
	NavalVec3 velMps_{ 0.0f, 0.0f, 0.0f };
	NavalQuat orient_{ 0.0f, 0.0f, 0.0f, 1.0f };
	NavalVec3 angVelBodyRadS_{ 0.0f, 0.0f, 0.0f };
	NavalVec3 hullCgLocalM_{ 0.0f, 0.0f, -0.35f };
	NavalVec3 hullInertiaDiagKgM2_{ 38000.0f, 240000.0f, 260000.0f };
	float hullMassKg_ = 26000.0f;
	float hullLengthM_ = 12.0f;
	float hullBeamM_ = 4.0f;
	float hullDepthM_ = 2.6f;
	float deadriseAngleRad_ = 0.22f;

	// Pre-allocated hull panels, outputs, compartments, propulsion & Kelvin wake grid (0 steady-state allocs).
	std::array<HullPanelGpu, kMaxNavalHullPanels> panels_{};
	std::array<HullPanelForceOutGpu, kMaxNavalHullPanels> panelOutputs_{};
	uint32_t panelCount_ = 0u;

	std::array<HullWatertightCompartment, kMaxNavalCompartments> compartments_{};
	uint32_t compartmentCount_ = 0u;

	NavalPropellerParams propParams_{};
	NavalVec3 propLocalPosM_{ -5.8f, 0.0f, -0.85f };
	NavalRudderParams rudderParams_{};
	NavalOarSweepParams oarParams_{};

	std::vector<KelvinWakeCellGpu> wakeGrid_{};
	std::array<KelvinWakeSourceGpu, kMaxNavalWakeSources> wakeSources_{};
	uint32_t wakeSourceCount_ = 0u;

	NavalVec3 waterCurrentMps_{ 0.0f, 0.0f, 0.0f };
	float waterLevelZM_ = 0.0f;
	float waveAmplitudeM_ = 0.0f;
	float waveNumberRadM_ = 0.15f;
	float simTimeSec_ = 0.0f;
	VesselHydroTelemetry lastTelemetry_{};
	bool active_ = false;

	void addPanelInternal( NavalVec3 center, NavalVec3 normal, float area, float verticalSpan, float formCd,
						   float suctionCd, float planingW, uint32_t flags ) noexcept {
		if ( panelCount_ >= kMaxNavalHullPanels ) {
			return;
		}
		HullPanelGpu p{};
		p.localCenterM = center;
		p.localOutwardNormal = normal;
		p.areaM2 = area;
		p.verticalSpanM = verticalSpan;
		p.formDragCoeff = formCd;
		p.suctionDragCoeff = suctionCd;
		p.planingWeight = planingW;
		p.panelFlags = flags;
		panels_[panelCount_] = p;
		++panelCount_;
	}

public:
	NavalAndSubmergedHydrodynamicsEngine() noexcept = default;

	void init( const NavalAndSubmergedHydrodynamicsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return;
		}
		const size_t nWake = static_cast<size_t>( cfg_.wakeGridDimX ) * static_cast<size_t>( cfg_.wakeGridDimY );
		wakeGrid_.assign( nWake, KelvinWakeCellGpu{} );
		panelCount_ = 0u;
		compartmentCount_ = 0u;
		wakeSourceCount_ = 0u;
		simTimeSec_ = 0.0f;
		lastTelemetry_ = VesselHydroTelemetry{};
		active_ = true;
	}

	void shutdown() noexcept {
		wakeGrid_.clear();
		wakeGrid_.shrink_to_fit();
		panelCount_ = 0u;
		compartmentCount_ = 0u;
		wakeSourceCount_ = 0u;
		simTimeSec_ = 0.0f;
		active_ = false;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const NavalAndSubmergedHydrodynamicsConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t residentCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return wakeGrid_.capacity() * sizeof( KelvinWakeCellGpu );
	}

	// Build a subdivided closed 6-face prismatic hull mesh + 6 watertight port/starboard compartments.
	void configureDefaultDisplacementHull( float lengthM = 12.0f, float beamM = 4.0f, float depthM = 2.6f,
										   float massKg = 26000.0f ) noexcept {
		hullLengthM_ = std::max( 2.0f, lengthM );
		hullBeamM_ = std::max( 0.8f, beamM );
		hullDepthM_ = std::max( 0.6f, depthM );
		hullMassKg_ = std::max( 200.0f, massKg );
		// Realistic displacement ship CoG slightly above mid-depth (superstructure/deckhouse):
		// intact form stability BM (~2.5 m) yields strong positive GM (~1.4 m) upright,
		// while flooding + deck immersion + free-surface loss drives GM < 0 into authentic capsize.
		hullCgLocalM_ = NavalVec3{ 0.0f, 0.0f, 0.04f * hullDepthM_ };
		hullInertiaDiagKgM2_ = NavalVec3{
			hullMassKg_ * ( hullBeamM_ * hullBeamM_ + hullDepthM_ * hullDepthM_ ) / 10.0f,
			hullMassKg_ * ( hullLengthM_ * hullLengthM_ + hullDepthM_ * hullDepthM_ ) / 12.0f,
			hullMassKg_ * ( hullLengthM_ * hullLengthM_ + hullBeamM_ * hullBeamM_ ) / 12.0f,
		};

		panelCount_ = 0u;
		const float halfL = 0.5f * hullLengthM_;
		const float halfB = 0.5f * hullBeamM_;
		const float halfH = 0.5f * hullDepthM_;

		const uint32_t nx = 4u;
		const uint32_t ny = 4u;
		const uint32_t nz = 2u;
		const float dx = hullLengthM_ / static_cast<float>( nx );
		const float dy = hullBeamM_ / static_cast<float>( ny );
		const float dz = hullDepthM_ / static_cast<float>( nz );

		// Bottom (nx * ny = 16) & Deck (nx * ny = 16) panels.
		for ( uint32_t ix = 0u; ix < nx; ++ix ) {
			const float cx = -halfL + ( static_cast<float>( ix ) + 0.5f ) * dx;
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				const float cy = -halfB + ( static_cast<float>( iy ) + 0.5f ) * dy;
				addPanelInternal( NavalVec3{ cx, cy, -halfH }, NavalVec3{ 0.0f, 0.0f, -1.0f }, dx * dy, 0.35f,
								  1.05f, 0.35f, 1.0f, kHullPanelBottom );
				addPanelInternal( NavalVec3{ cx, cy, +halfH }, NavalVec3{ 0.0f, 0.0f, +1.0f }, dx * dy, 0.35f,
								  0.95f, 0.30f, 0.0f, kHullPanelDeck );
			}
		}

		// Port (+Y) and Starboard (-Y) side panels (2 * nx * nz = 16).
		for ( uint32_t ix = 0u; ix < nx; ++ix ) {
			const float cx = -halfL + ( static_cast<float>( ix ) + 0.5f ) * dx;
			for ( uint32_t iz = 0u; iz < nz; ++iz ) {
				const float cz = -halfH + ( static_cast<float>( iz ) + 0.5f ) * dz;
				addPanelInternal( NavalVec3{ cx, +halfB, cz }, NavalVec3{ 0.0f, +1.0f, 0.0f }, dx * dz, dz,
								  1.15f, 0.40f, 0.0f, kHullPanelSide );
				addPanelInternal( NavalVec3{ cx, -halfB, cz }, NavalVec3{ 0.0f, -1.0f, 0.0f }, dx * dz, dz,
								  1.15f, 0.40f, 0.0f, kHullPanelSide );
			}
		}

		// Bow (+X) and Stern (-X) panels (2 * ny * nz = 16). Total = 64 panels (<= 128).
		for ( uint32_t iy = 0u; iy < ny; ++iy ) {
			const float cy = -halfB + ( static_cast<float>( iy ) + 0.5f ) * dy;
			for ( uint32_t iz = 0u; iz < nz; ++iz ) {
				const float cz = -halfH + ( static_cast<float>( iz ) + 0.5f ) * dz;
				addPanelInternal( NavalVec3{ +halfL, cy, cz }, NavalVec3{ +1.0f, 0.0f, 0.0f }, dy * dz, dz,
								  0.48f, 0.25f, 0.15f, kHullPanelBow );
				addPanelInternal( NavalVec3{ -halfL, cy, cz }, NavalVec3{ -1.0f, 0.0f, 0.0f }, dy * dz, dz,
								  0.85f, 0.35f, 0.0f, kHullPanelStern );
			}
		}

		// 6 watertight compartments: 3 longitudinal bays x 2 sides (Port +Y, Starboard -Y).
		compartmentCount_ = 0u;
		const float bayL = hullLengthM_ / 3.0f;
		const float bayB = 0.5f * hullBeamM_;
		const float bayH = 0.94f * hullDepthM_;
		for ( uint32_t bay = 0u; bay < 3u; ++bay ) {
			const float bx = -halfL + ( static_cast<float>( bay ) + 0.5f ) * bayL;
			for ( uint32_t side = 0u; side < 2u; ++side ) {
				const float signY = ( side == 0u ) ? 1.0f : -1.0f; // 0 = Port (+Y), 1 = Starboard (-Y)
				HullWatertightCompartment comp{};
				comp.localCenterM = NavalVec3{ bx, signY * 0.5f * bayB, 0.0f };
				comp.halfExtentsM = NavalVec3{ 0.49f * bayL, 0.49f * bayB, 0.5f * bayH };
				// Place hull breach near the turn of the bilge (below intact waterline draft).
				comp.breachLocalPosM = NavalVec3{ bx, signY * halfB, -0.44f * hullDepthM_ };
				comp.floodedVolumeM3 = 0.0f;
				comp.breachAreaM2 = 0.0f;
				comp.dischargeCoeffCd = cfg_.defaultTorricelliCd;
				comp.bilgePumpM3S = 0.0f;
				comp.active = true;
				compartments_[compartmentCount_] = comp;
				++compartmentCount_;
			}
		}

		// Position keel slightly below waterline near static equilibrium draft.
		const float eqDraft =
			hullMassKg_ / std::max( 1.0f, cfg_.waterDensityKgM3 * hullLengthM_ * hullBeamM_ );
		posM_ = NavalVec3{ 0.0f, 0.0f, waterLevelZM_ + halfH - eqDraft };
		velMps_ = NavalVec3{ 0.0f, 0.0f, 0.0f };
		orient_ = naval_detail::nqIdentity();
		angVelBodyRadS_ = NavalVec3{ 0.0f, 0.0f, 0.0f };
	}

	void setVesselPose( NavalVec3 posM, NavalVec3 velMps, NavalQuat orient, NavalVec3 angVelBodyRadS ) noexcept {
		posM_ = posM;
		velMps_ = velMps;
		orient_ = naval_detail::nqNormalize( orient );
		angVelBodyRadS_ = angVelBodyRadS;
	}

	void setPropellerParams( NavalPropellerParams p ) noexcept { propParams_ = p; }
	void setRudderParams( NavalRudderParams r ) noexcept { rudderParams_ = r; }
	void setWaterEnvironment( float waterLevelZM, NavalVec3 currentMps, float waveAmpM = 0.0f,
							  float waveNumRadM = 0.15f ) noexcept {
		waterLevelZM_ = waterLevelZM;
		waterCurrentMps_ = currentMps;
		waveAmplitudeM_ = std::max( 0.0f, waveAmpM );
		waveNumberRadM_ = std::max( 1.0e-3f, waveNumRadM );
	}

	// Open a hull breach on a specific watertight compartment (indices 0,2,4 = Port; 1,3,5 = Starboard).
	bool setCompartmentBreach( uint32_t compartmentIndex, float breachAreaM2,
							   float bilgePumpM3S = 0.0f ) noexcept {
		if ( compartmentIndex >= compartmentCount_ ) {
			return false;
		}
		compartments_[compartmentIndex].breachAreaM2 = std::max( 0.0f, breachAreaM2 );
		compartments_[compartmentIndex].bilgePumpM3S = std::max( 0.0f, bilgePumpM3S );
		return true;
	}

	[[nodiscard]] NavalVesselEvalUniforms buildHullEvalUniforms() const noexcept {
		NavalVesselEvalUniforms u{};
		u.vesselPosM = posM_;
		u.waterDensityKgM3 = cfg_.waterDensityKgM3;
		u.vesselVelMps = velMps_;
		u.gravityMps2 = cfg_.gravityMps2;
		u.vesselOrientation = orient_;
		u.vesselAngVelBodyRadS = angVelBodyRadS_;
		u.waterKinematicViscosityM2S = cfg_.waterKinematicViscosityM2S;
		u.waterCurrentMps = waterCurrentMps_;
		u.waterLevelZM = waterLevelZM_;
		u.waterlineLengthM = hullLengthM_;
		u.hullBeamM = hullBeamM_;
		u.deadriseAngleRad = deadriseAngleRad_;
		u.planingFroudeOnset = cfg_.planingFroudeOnset;
		u.planingFroudeFull = cfg_.planingFroudeFull;
		u.waveAmplitudeM = waveAmplitudeM_;
		u.waveNumberRadM = waveNumberRadM_;
		u.wavePhaseRad = 0.0f;
		u.simTimeSec = simTimeSec_;
		u.panelCount = panelCount_;
		u.flags = ( cfg_.enabled ? kNavalFlagEnabled : kNavalFlagNone ) |
				  ( cfg_.enablePlaning ? kNavalFlagEnablePlaning : kNavalFlagNone ) |
				  ( waveAmplitudeM_ > 1.0e-5f ? kNavalFlagEnableWaves : kNavalFlagNone );
		return u;
	}

	[[nodiscard]] KelvinWakeGridUniforms buildWakeUniforms() const noexcept {
		KelvinWakeGridUniforms u{};
		u.originXY = NavalVec2{ cfg_.wakeOriginXM, cfg_.wakeOriginYM };
		u.cellSizeM = cfg_.wakeCellSizeM;
		u.gravityMps2 = cfg_.gravityMps2;
		u.dimX = cfg_.wakeGridDimX;
		u.dimY = cfg_.wakeGridDimY;
		u.sourceCount = wakeSourceCount_;
		u.flags = ( cfg_.enabled ? kNavalFlagEnabled : kNavalFlagNone ) |
				  ( cfg_.enableKelvinWake ? kNavalFlagEnableKelvinWake : kNavalFlagNone );
		u.maxWakeDistanceM = cfg_.maxWakeDistanceM;
		u.cuspFoamGain = cfg_.wakeCuspFoamGain;
		u.sternTurbulenceDecayM = cfg_.wakeSternTurbulenceDecayM;
		return u;
	}

	void setWakeSources( std::span<const KelvinWakeSourceGpu> sources ) noexcept {
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( sources.size(), kMaxNavalWakeSources ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			wakeSources_[i] = sources[i];
		}
		wakeSourceCount_ = n;
	}

	[[nodiscard]] KelvinWakeSourceGpu buildVesselWakeSource( uint32_t vesselId = 1u ) const noexcept {
		using namespace naval_detail;
		const NavalVec3 fwdWorld = nqRotate( orient_, nvMake( 1.0f, 0.0f, 0.0f ) );
		const float hLen = std::sqrt( fwdWorld.x * fwdWorld.x + fwdWorld.y * fwdWorld.y );
		const float hx = ( hLen > 1.0e-5f ) ? ( fwdWorld.x / hLen ) : 1.0f;
		const float hy = ( hLen > 1.0e-5f ) ? ( fwdWorld.y / hLen ) : 0.0f;
		const float fwdSpeed = std::max( 0.0f, velMps_.x * hx + velMps_.y * hy );
		const float draft = std::max( 0.15f, waterLevelZM_ - ( posM_.z - 0.5f * hullDepthM_ ) );

		KelvinWakeSourceGpu src{};
		src.posXY = NavalVec2{ posM_.x, posM_.y };
		src.headingXY = NavalVec2{ hx, hy };
		src.speedMps = fwdSpeed;
		src.hullLengthM = hullLengthM_;
		src.hullBeamM = hullBeamM_;
		src.draftM = draft;
		src.wakeAmplitudeScale = 1.0f;
		src.simTimeSec = simTimeSec_;
		src.vesselId = vesselId;
		src.active = ( fwdSpeed >= 0.35f ) ? 1u : 0u;
		return src;
	}

	// Evaluate all hull panels synchronously on CPU (exact parity with Metal kernel, 0 allocs).
	void evaluateHullPanelsCpu() noexcept {
		if ( !active_ ) {
			return;
		}
		const NavalVesselEvalUniforms u = buildHullEvalUniforms();
		for ( uint32_t i = 0u; i < panelCount_; ++i ) {
			panelOutputs_[i] = evalHullPanelHydrodynamics( panels_[i], u );
		}
	}

	// Evaluate dispersive Kelvin V-wake wave-injection grid on CPU (exact parity with Metal kernel, 0 allocs).
	void injectKelvinWakeCpu() noexcept {
		if ( !active_ || wakeGrid_.empty() ) {
			return;
		}
		const KelvinWakeGridUniforms u = buildWakeUniforms();
		for ( uint32_t y = 0u; y < cfg_.wakeGridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.wakeGridDimX; ++x ) {
				wakeGrid_[static_cast<size_t>( y ) * cfg_.wakeGridDimX + x] =
					evalKelvinWakeCell( x, y, wakeSources_.data(), u );
			}
		}
	}

	// Advance 6-DOF vessel dynamics, compartmentalized Torricelli flooding, propulsion,
	// added-mass inertia tensor & capsize stability for one fixed step (0 steady-state allocs).
	[[nodiscard]] VesselHydroTelemetry stepFixed( const NavalVesselControls& controls, float dtSec = -1.0f,
												  bool updateWakeGrid = false ) noexcept {
		using namespace naval_detail;
		VesselHydroTelemetry tel{};
		if ( !active_ ) {
			return tel;
		}
		const float dt = ( dtSec > 0.0f ) ? dtSec : cfg_.fixedTimeStepSec;
		const float rho = cfg_.waterDensityKgM3;
		const float g = cfg_.gravityMps2;
		const NavalVesselEvalUniforms u = buildHullEvalUniforms();

		// 1. Evaluate per-panel submerged Archimedes buoyancy, skin/form drag & Savitsky planing.
		NavalVec3 sumForceWorld = nvMake( 0.0f, 0.0f, 0.0f );
		NavalVec3 sumTorqueBody = nvMake( 0.0f, 0.0f, 0.0f );
		float sumBuoyZ = 0.0f;
		float sumPlaning = 0.0f;
		float sumDrag = 0.0f;
		float sumSubArea = 0.0f;
		float totalPanelArea = 0.0f;
		float deckAreaTotal = 0.0f;
		float deckAreaSubmerged = 0.0f;
		float kbWeightedZ = 0.0f;
		float kbWeightSum = 0.0f;

		for ( uint32_t i = 0u; i < panelCount_; ++i ) {
			const HullPanelForceOutGpu po = evalHullPanelHydrodynamics( panels_[i], u );
			panelOutputs_[i] = po;
			sumForceWorld = nvAdd( sumForceWorld, po.forceWorldN );
			sumTorqueBody = nvAdd( sumTorqueBody, po.torqueBodyNm );
			sumBuoyZ += po.buoyancyForceZN;
			sumPlaning += po.planingLiftN;
			sumDrag += po.viscousDragN + po.formDragN;
			sumSubArea += po.submergedAreaM2;
			totalPanelArea += panels_[i].areaM2;

			if ( ( panels_[i].panelFlags & kHullPanelDeck ) != 0u ) {
				deckAreaTotal += panels_[i].areaM2;
				deckAreaSubmerged += po.submergedAreaM2;
			}
			if ( po.submergedAreaM2 > 0.0f ) {
				const float zAboveKeel = panels_[i].localCenterM.z + 0.5f * hullDepthM_;
				const float w = po.submergedAreaM2 * std::max( 0.05f, po.submergenceDepthM );
				kbWeightedZ += zAboveKeel * w;
				kbWeightSum += w;
			}
		}

		// 2. Compartmentalized Torricelli breach flooding, shifting wet-cargo CoG & free-surface moment.
		const float rollRad = nqRollRad( orient_ );
		const float sinRoll = std::sin( rollRad );
		const float cosRoll = std::cos( rollRad );
		const NavalVec3 gravityBody = nqRotateInv( orient_, nvMake( 0.0f, 0.0f, -g ) );

		float floodedMassKg = 0.0f;
		NavalVec3 momentMassLocal = nvScale( hullCgLocalM_, hullMassKg_ );
		NavalVec3 floodedInertiaAdd = nvMake( 0.0f, 0.0f, 0.0f );
		float totalFreeSurfaceIxx = 0.0f;

		// Hull dry weight gravity acts at hullCgLocalM_.
		sumForceWorld.z -= hullMassKg_ * g;
		sumTorqueBody = nvAdd( sumTorqueBody, nvCross( hullCgLocalM_, nvScale( gravityBody, hullMassKg_ ) ) );

		for ( uint32_t ci = 0u; ci < compartmentCount_; ++ci ) {
			HullWatertightCompartment& comp = compartments_[ci];
			if ( !comp.active ) {
				continue;
			}
			const float maxVol = comp.maxVolumeM3();
			const float floorArea =
				std::max( 0.05f, 4.0f * comp.halfExtentsM.x * comp.halfExtentsM.y );
			const float internalDepthM = comp.floodedVolumeM3 / floorArea;
			const float breachWorldZ =
				posM_.z + nqRotate( orient_, comp.breachLocalPosM ).z;
			const float seaZ = evalWaterSurfaceElevationM( posM_.x, posM_.y, u );
			const float outsideHead = std::max( 0.0f, seaZ - breachWorldZ );
			const float breachAboveFloor =
				std::max( 0.0f, comp.breachLocalPosM.z - ( comp.localCenterM.z - comp.halfExtentsM.z ) );
			const float insideHead = std::max( 0.0f, internalDepthM - breachAboveFloor );

			if ( comp.breachAreaM2 > 0.0f ) {
				const float qIn = evaluateTorricelliBreachFlowM3S( comp.breachAreaM2, comp.dischargeCoeffCd,
																   outsideHead, insideHead, g );
				comp.floodedVolumeM3 = std::clamp( comp.floodedVolumeM3 + qIn * dt, 0.0f, maxVol );
			}
			if ( comp.bilgePumpM3S > 0.0f && comp.floodedVolumeM3 > 0.0f ) {
				comp.floodedVolumeM3 = std::max( 0.0f, comp.floodedVolumeM3 - comp.bilgePumpM3S * dt );
			}

			if ( comp.floodedVolumeM3 <= 1.0e-5f ) {
				continue;
			}
			const float fillFrac = std::clamp( comp.floodedVolumeM3 / maxVol, 0.0f, 1.0f );
			const float compMass = rho * comp.floodedVolumeM3;
			floodedMassKg += compMass;

			// Gravity-aligned internal floodwater centroid + free-surface slosh:
			// Water pools naturally toward the lowest gravity side of the compartment at all heel angles [0..180 deg].
			const float gBodyLen = std::max( 1.0e-4f, nvLen( gravityBody ) );
			const NavalVec3 gHat = nvScale( gravityBody, 1.0f / gBodyLen );
			float lateralShiftY = 0.0f;
			if ( cfg_.enableFreeSurfaceMoment && fillFrac > 0.02f && fillFrac < 0.98f ) {
				const float iFs = comp.freeSurfaceInertiaXX() * cfg_.freeSurfaceEffectGain;
				totalFreeSurfaceIxx += iFs;
				const float rawShift = -( iFs / std::max( 0.05f, comp.floodedVolumeM3 ) ) * sinRoll;
				lateralShiftY = std::clamp( rawShift, -0.55f * comp.halfExtentsM.y, 0.55f * comp.halfExtentsM.y );
			}

			const float poolBias = 1.0f - fillFrac;
			const float waterXLocal = comp.localCenterM.x + poolBias * comp.halfExtentsM.x * gHat.x;
			const float waterYLocal =
				std::clamp( comp.localCenterM.y + poolBias * comp.halfExtentsM.y * gHat.y + lateralShiftY,
							comp.localCenterM.y - 0.92f * comp.halfExtentsM.y,
							comp.localCenterM.y + 0.92f * comp.halfExtentsM.y );
			const float waterZLocal = comp.localCenterM.z + poolBias * comp.halfExtentsM.z * gHat.z;
			const NavalVec3 waterCgLocal = nvMake( waterXLocal, waterYLocal, waterZLocal );

			momentMassLocal = nvAdd( momentMassLocal, nvScale( waterCgLocal, compMass ) );
			sumForceWorld.z -= compMass * g;
			sumTorqueBody = nvAdd( sumTorqueBody, nvCross( waterCgLocal, nvScale( gravityBody, compMass ) ) );

			// Parallel-axis inertia contribution of flooded water mass.
			floodedInertiaAdd.x += compMass * ( waterCgLocal.y * waterCgLocal.y + waterCgLocal.z * waterCgLocal.z );
			floodedInertiaAdd.y += compMass * ( waterCgLocal.x * waterCgLocal.x + waterCgLocal.z * waterCgLocal.z );
			floodedInertiaAdd.z += compMass * ( waterCgLocal.x * waterCgLocal.x + waterCgLocal.y * waterCgLocal.y );
		}

		const float totalMassKg = hullMassKg_ + floodedMassKg;
		const NavalVec3 compositeCgLocal = nvScale( momentMassLocal, 1.0f / std::max( 1.0f, totalMassKg ) );

		// 3. Propeller thrust + cavitation breakdown, slipstream rudder & oar sweep impulse.
		const NavalVec3 velBody = nqRotateInv( orient_, velMps_ );
		const NavalPropellerOutput propOut =
			evaluatePropellerWithCavitation( propParams_, controls.propellerRpm, velBody.x, rho, g );
		const NavalVec3 propForceBody = nvMake( propOut.effectiveThrustN, 0.0f, 0.0f );
		sumForceWorld = nvAdd( sumForceWorld, nqRotate( orient_, propForceBody ) );
		sumTorqueBody = nvAdd( sumTorqueBody, nvCross( propLocalPosM_, propForceBody ) );
		// Propeller reaction roll torque.
		sumTorqueBody.x -= propOut.shaftTorqueNm * 0.15f;

		const float rudderInflow = std::max( std::fabs( velBody.x ), propOut.slipstreamSpeedMps );
		const NavalRudderForceResult rudOut =
			evaluateRudderHydrodynamics( rudderParams_, controls.rudderAngleRad, rudderInflow, rho );
		sumForceWorld = nvAdd( sumForceWorld, nqRotate( orient_, rudOut.forceBodyN ) );
		sumTorqueBody = nvAdd( sumTorqueBody, rudOut.torqueBodyNm );

		// Oar sweep propulsion (port + starboard differential impulse).
		float oarSurgeN = 0.0f;
		const float portEff = std::clamp( controls.portOarEffort01, 0.0f, 1.0f );
		const float stbdEff = std::clamp( controls.starboardOarEffort01, 0.0f, 1.0f );
		if ( portEff > 1.0e-4f || stbdEff > 1.0e-4f ) {
			const float strokePhase = std::sin( kNavalTwoPi * oarParams_.strokeFreqHz * simTimeSec_ );
			const float catchDrive01 = std::max( 0.0f, strokePhase );
			const float vBlade = oarParams_.oarVelocityMps * ( 0.35f + 0.65f * catchDrive01 );
			const float baseImpulse =
				0.5f * rho * oarParams_.bladeDragCoeff * oarParams_.bladeAreaM2 * vBlade * vBlade;
			const float fPortX = baseImpulse * portEff;
			const float fStbdX = baseImpulse * stbdEff;
			oarSurgeN = fPortX + fStbdX;
			const NavalVec3 fOarBody = nvMake( oarSurgeN, 0.0f, 0.0f );
			sumForceWorld = nvAdd( sumForceWorld, nqRotate( orient_, fOarBody ) );
			// Port oar (+Y) pushes forward (+X) -> yaw torque r x F has z = -y*Fx < 0 (turns starboard);
			// Starboard oar (-Y) pushes forward (+X) -> yaw torque z = +y*Fx > 0 (turns port).
			sumTorqueBody.z += ( fStbdX - fPortX ) * oarParams_.leverArmYM;
		}

		// 4. Anisotropic Added-Mass Inertia Tensor M_eff = M + M_added (eliminates high-frequency water jitter!).
		const float subRatio =
			std::clamp( sumSubArea / std::max( 1.0f, 0.5f * totalPanelArea ), 0.0f, 1.25f );
		const float dispVolM3 = std::max( 0.0f, sumBuoyZ / std::max( 100.0f, rho * g ) );
		const float dispMassRef = std::max( hullMassKg_ * 0.25f, rho * dispVolM3 );

		const float mEffX = totalMassKg + cfg_.addedMassSurgeRatio * dispMassRef * subRatio;
		const float mEffY = totalMassKg + cfg_.addedMassSwayRatio * dispMassRef * subRatio;
		const float mEffZ = totalMassKg + cfg_.addedMassHeaveRatio * dispMassRef * subRatio;

		const NavalVec3 iBase = nvAdd( hullInertiaDiagKgM2_, floodedInertiaAdd );
		const NavalVec3 iEff = nvMake(
			iBase.x * ( 1.0f + cfg_.addedInertiaRollRatio * subRatio ),
			iBase.y * ( 1.0f + cfg_.addedInertiaPitchRatio * subRatio ),
			iBase.z * ( 1.0f + cfg_.addedInertiaYawRatio * subRatio ) );

		// Solve linear acceleration in body frame with anisotropic added-mass tensor, map back to world.
		const NavalVec3 fTotalBody = nqRotateInv( orient_, sumForceWorld );
		const NavalVec3 aBody = nvMake( fTotalBody.x / mEffX, fTotalBody.y / mEffY, fTotalBody.z / mEffZ );
		const NavalVec3 aWorld = nqRotate( orient_, aBody );
		velMps_ = nvAdd( velMps_, nvScale( aWorld, dt ) );
		if ( subRatio > 0.0f && cfg_.radiationLinearDampingPerS > 0.0f ) {
			const float linDecay = std::exp( -cfg_.radiationLinearDampingPerS * subRatio * dt );
			velMps_ = nvScale( velMps_, linDecay );
		}
		posM_ = nvAdd( posM_, nvScale( velMps_, dt ) );

		// Solve Euler rotational dynamics with effective inertia tensor I_eff.
		const NavalVec3 w = angVelBodyRadS_;
		const NavalVec3 iw = nvMake( iEff.x * w.x, iEff.y * w.y, iEff.z * w.z );
		const NavalVec3 netTau = nvSub( sumTorqueBody, nvCross( w, iw ) );
		const NavalVec3 alphaBody = nvMake( netTau.x / iEff.x, netTau.y / iEff.y, netTau.z / iEff.z );
		angVelBodyRadS_ = nvAdd( w, nvScale( alphaBody, dt ) );
		if ( subRatio > 0.0f && cfg_.radiationAngularDampingPerS > 0.0f ) {
			const float angDecay = std::exp( -cfg_.radiationAngularDampingPerS * subRatio * dt );
			angVelBodyRadS_ = nvScale( angVelBodyRadS_, angDecay );
		}
		const float wMag = nvLen( angVelBodyRadS_ );
		if ( wMag > 20.0f ) {
			angVelBodyRadS_ = nvScale( angVelBodyRadS_, 20.0f / wMag );
		}

		// Exact exponential quaternion integration.
		const float halfTheta = 0.5f * nvLen( angVelBodyRadS_ ) * dt;
		NavalQuat dq = nqIdentity();
		if ( halfTheta > 1.0e-7f ) {
			const float s = ( std::sin( halfTheta ) / ( 2.0f * halfTheta ) ) * dt;
			dq.x = angVelBodyRadS_.x * s;
			dq.y = angVelBodyRadS_.y * s;
			dq.z = angVelBodyRadS_.z * s;
			dq.w = std::cos( halfTheta );
		} else {
			dq.x = 0.5f * angVelBodyRadS_.x * dt;
			dq.y = 0.5f * angVelBodyRadS_.y * dt;
			dq.z = 0.5f * angVelBodyRadS_.z * dt;
			dq.w = 1.0f;
		}
		orient_ = nqNormalize( nqMul( orient_, dq ) );
		simTimeSec_ += dt;

		// 5. Hydrostatic Metacentric Height GM = KB + BM - KG - dGM_fs.
		const float newRollRad = nqRollRad( orient_ );
		const float deckSubFrac =
			( deckAreaTotal > 1.0e-4f ) ? std::clamp( deckAreaSubmerged / deckAreaTotal, 0.0f, 1.0f ) : 0.0f;
		const float vSubSafe = std::max( 0.5f, dispVolM3 );
		const float kbM = ( kbWeightSum > 1.0e-5f ) ? ( kbWeightedZ / kbWeightSum ) : ( 0.25f * hullDepthM_ );
		const float intactIwpXX = ( hullLengthM_ * hullBeamM_ * hullBeamM_ * hullBeamM_ ) / 12.0f;
		// Deck immersion and extreme heel collapse effective restoring waterplane inertia.
		const float cosRollPos = std::max( 0.0f, cosRoll );
		const float effIwpXX = intactIwpXX * ( cosRollPos * cosRollPos * cosRollPos ) * ( 1.0f - 0.92f * deckSubFrac );
		const float bmM = effIwpXX / vSubSafe;
		const float kgM = compositeCgLocal.z + 0.5f * hullDepthM_;
		const float freeSurfacePenaltyM = totalFreeSurfaceIxx / vSubSafe;
		const float gmM = kbM + bmM - kgM - freeSurfacePenaltyM;

		const float fwdSpeed = std::max( 0.0f, nqRotateInv( orient_, velMps_ ).x );
		if ( updateWakeGrid ) {
			wakeSources_[0] = buildVesselWakeSource( 1u );
			wakeSourceCount_ = 1u;
			injectKelvinWakeCpu();
		}

		tel.totalForceWorldN = sumForceWorld;
		tel.totalTorqueBodyNm = sumTorqueBody;
		tel.compositeCgLocalM = compositeCgLocal;
		tel.totalBuoyancyZN = sumBuoyZ;
		tel.totalPlaningLiftN = sumPlaning;
		tel.totalDragN = sumDrag;
		tel.submergedAreaM2 = sumSubArea;
		tel.displacedVolumeM3 = dispVolM3;
		tel.floodedWaterMassKg = floodedMassKg;
		tel.totalMassKg = totalMassKg;
		tel.rollAngleDeg = newRollRad * kNavalRadToDeg;
		tel.pitchAngleDeg = nqPitchRad( orient_ ) * kNavalRadToDeg;
		tel.yawAngleDeg = nqYawRad( orient_ ) * kNavalRadToDeg;
		tel.metacentricHeightGmM = gmM;
		tel.freeSurfaceGmPenaltyM = freeSurfacePenaltyM;
		tel.forwardSpeedMps = fwdSpeed;
		tel.froudeNumber = fwdSpeed / std::sqrt( std::max( 0.1f, g * hullLengthM_ ) );
		tel.propeller = propOut;
		tel.rudder = rudOut;
		tel.oarSurgeImpulseN = oarSurgeN;
		tel.isCapsized = ( std::fabs( tel.rollAngleDeg ) >= cfg_.capsizeRollThresholdDeg );

		lastTelemetry_ = tel;
		return tel;
	}

	[[nodiscard]] NavalVec3 positionM() const noexcept { return posM_; }
	[[nodiscard]] NavalVec3 velocityMps() const noexcept { return velMps_; }
	[[nodiscard]] NavalQuat orientation() const noexcept { return orient_; }
	[[nodiscard]] std::span<const HullPanelGpu> panels() const noexcept {
		return std::span<const HullPanelGpu>( panels_.data(), panelCount_ );
	}
	[[nodiscard]] std::span<const HullPanelForceOutGpu> panelOutputs() const noexcept {
		return std::span<const HullPanelForceOutGpu>( panelOutputs_.data(), panelCount_ );
	}
	[[nodiscard]] std::span<const HullWatertightCompartment> compartments() const noexcept {
		return std::span<const HullWatertightCompartment>( compartments_.data(), compartmentCount_ );
	}
	[[nodiscard]] std::span<const KelvinWakeCellGpu> wakeGrid() const noexcept { return wakeGrid_; }
	[[nodiscard]] std::span<const KelvinWakeSourceGpu> wakeSources() const noexcept {
		return std::span<const KelvinWakeSourceGpu>( wakeSources_.data(), wakeSourceCount_ );
	}
	[[nodiscard]] const VesselHydroTelemetry& lastTelemetry() const noexcept { return lastTelemetry_; }
};

// ============================================================================
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedNavalAndSubmergedHydrodynamicsMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "NavalAndSubmergedHydrodynamics: unable to open Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.metal" );
	return merged;
}

class NavalAndSubmergedHydrodynamicsGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pHullPanels_ = nil;
	id<MTLComputePipelineState> pKelvinWake_ = nil;

	id<MTLBuffer> bufPanels_ = nil;
	id<MTLBuffer> bufPanelOutputs_ = nil;
	id<MTLBuffer> bufWakeSources_ = nil;
	id<MTLBuffer> bufWakeGrid_ = nil;

	NavalAndSubmergedHydrodynamicsConfig cfg_{};
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error( std::string( "NavalAndSubmergedHydrodynamicsGpuEngine: missing kernel " ) +
									  name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

	static MTLSize makeThreadgroup1D( id<MTLComputePipelineState> pso, uint32_t count ) noexcept {
		const NSUInteger maxT = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		const NSUInteger w =
			std::min<NSUInteger>( std::max<NSUInteger>( 1u, count ), std::min<NSUInteger>( maxT, 256u ) );
		return MTLSizeMake( w, 1u, 1u );
	}

public:
	NavalAndSubmergedHydrodynamicsGpuEngine() noexcept = default;
	NavalAndSubmergedHydrodynamicsGpuEngine( const NavalAndSubmergedHydrodynamicsGpuEngine& ) = delete;
	NavalAndSubmergedHydrodynamicsGpuEngine& operator=( const NavalAndSubmergedHydrodynamicsGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const NavalAndSubmergedHydrodynamicsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument( "NavalAndSubmergedHydrodynamicsGpuEngine::init: nil Metal handle" );
		}
		gpu_ = dev;
		queue_ = q;
		pHullPanels_ = makePipe( dev, lib, "navalEvaluateHullPanels" );
		pKelvinWake_ = makePipe( dev, lib, "navalInjectKelvinWake" );

		const size_t nWake = static_cast<size_t>( cfg.wakeGridDimX ) * static_cast<size_t>( cfg.wakeGridDimY );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufPanels_ = [dev newBufferWithLength:kMaxNavalHullPanels * sizeof( HullPanelGpu ) options:shrd];
		bufPanelOutputs_ =
			[dev newBufferWithLength:kMaxNavalHullPanels * sizeof( HullPanelForceOutGpu ) options:shrd];
		bufWakeSources_ = [dev newBufferWithLength:kMaxNavalWakeSources * sizeof( KelvinWakeSourceGpu ) options:shrd];
		bufWakeGrid_ = [dev newBufferWithLength:nWake * sizeof( KelvinWakeCellGpu ) options:shrd];

		if ( bufPanels_ == nil || bufPanelOutputs_ == nil || bufWakeSources_ == nil || bufWakeGrid_ == nil ) {
			shutdown();
			throw std::runtime_error( "NavalAndSubmergedHydrodynamicsGpuEngine::init: MTLBuffer alloc failed" );
		}
		bufPanels_.label = @"OrraMetal.Naval.HullPanels";
		bufPanelOutputs_.label = @"OrraMetal.Naval.HullPanelOutputs";
		bufWakeSources_.label = @"OrraMetal.Naval.WakeSources";
		bufWakeGrid_.label = @"OrraMetal.Naval.KelvinWakeGrid";
		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pHullPanels_ = nil;
		pKelvinWake_ = nil;
		bufPanels_ = nil;
		bufPanelOutputs_ = nil;
		bufWakeSources_ = nil;
		bufWakeGrid_ = nil;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufPanels_.length + bufPanelOutputs_.length + bufWakeSources_.length +
									bufWakeGrid_.length );
	}

	void uploadHullPanels( std::span<const HullPanelGpu> panels ) noexcept {
		if ( !initialized_ || panels.empty() ) {
			return;
		}
		const size_t n = std::min<size_t>( panels.size(), kMaxNavalHullPanels );
		std::memcpy( bufPanels_.contents, panels.data(), n * sizeof( HullPanelGpu ) );
	}

	void uploadWakeSources( std::span<const KelvinWakeSourceGpu> sources ) noexcept {
		if ( !initialized_ || sources.empty() ) {
			return;
		}
		const size_t n = std::min<size_t>( sources.size(), kMaxNavalWakeSources );
		std::memcpy( bufWakeSources_.contents, sources.data(), n * sizeof( KelvinWakeSourceGpu ) );
	}

	[[nodiscard]] std::span<const HullPanelForceOutGpu> panelOutputsView( uint32_t count ) const noexcept {
		if ( !initialized_ || bufPanelOutputs_ == nil ) {
			return {};
		}
		const size_t n = std::min<size_t>( count, kMaxNavalHullPanels );
		return std::span<const HullPanelForceOutGpu>(
			static_cast<const HullPanelForceOutGpu*>( bufPanelOutputs_.contents ), n );
	}

	[[nodiscard]] std::span<const KelvinWakeCellGpu> wakeGridView() const noexcept {
		if ( !initialized_ || bufWakeGrid_ == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.wakeGridDimX ) * static_cast<size_t>( cfg_.wakeGridDimY );
		return std::span<const KelvinWakeCellGpu>(
			static_cast<const KelvinWakeCellGpu*>( bufWakeGrid_.contents ), n );
	}

	double runHullAndWakeGpu( NavalVesselEvalUniforms hullUniforms, KelvinWakeGridUniforms wakeUniforms,
							  bool runHull, bool runWake ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( runHull && hullUniforms.panelCount > 0u ) {
				const uint32_t clamped = std::min( hullUniforms.panelCount, kMaxNavalHullPanels );
				hullUniforms.panelCount = clamped;
				[enc setComputePipelineState:pHullPanels_];
				[enc setBuffer:bufPanels_ offset:0 atIndex:0];
				[enc setBuffer:bufPanelOutputs_ offset:0 atIndex:1];
				[enc setBytes:&hullUniforms length:sizeof( hullUniforms ) atIndex:2];
				[enc dispatchThreads:MTLSizeMake( clamped, 1u, 1u )
					threadsPerThreadgroup:makeThreadgroup1D( pHullPanels_, clamped )];
			}
			if ( runWake && cfg_.wakeGridDimX > 0u && cfg_.wakeGridDimY > 0u ) {
				const MTLSize grid = MTLSizeMake( cfg_.wakeGridDimX, cfg_.wakeGridDimY, 1u );
				[enc setComputePipelineState:pKelvinWake_];
				[enc setBuffer:bufWakeSources_ offset:0 atIndex:0];
				[enc setBuffer:bufWakeGrid_ offset:0 atIndex:1];
				[enc setBytes:&wakeUniforms length:sizeof( wakeUniforms ) atIndex:2];
				[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pKelvinWake_ )];
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "NavalAndSubmergedHydrodynamicsGpuEngine: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_HPP_INCLUDED
