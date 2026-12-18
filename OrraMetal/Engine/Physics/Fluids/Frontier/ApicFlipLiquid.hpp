#pragma once
// Host C++20 Controller, Strict Config Schema, Phase Presets & Memory Accounting
// for the GPU 3D APIC/FLIP Free-Surface Liquid Solver + Surface Tension + Curvature-Flow Smoother.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace engine::physics::fluids::frontier {

struct ApicFlipLiquidConfig {
	uint32_t gridDimX = 64u;
	uint32_t gridDimY = 64u;
	uint32_t gridDimZ = 64u;
	uint32_t maxParticles = 65536u;
	uint32_t maxColliders = 32u;
	uint32_t maxPhases = 16u;
	uint32_t boundaryMarginCells = 2u;
	uint32_t pressureIterations = 12u;
	uint32_t curvatureSmoothIterations = 20u;
	uint32_t smoothWidth = 512u;
	uint32_t smoothHeight = 512u;

	float gridDxM = 0.06f;
	float substepDtS = 0.004f;
	float gravityMps2 = -9.80665f;
	float flipBlend = 0.85f;
	float velocityDamping = 0.999f;
	float boundaryFriction = 0.15f;
	float referenceDensityKgM3 = 1000.f;
	float particlesPerCellRef = 8.f;
	float surfaceTensionScale = 1.f;
	float densityCorrectionK = 0.45f;
	float sorOmega = 1.55f;
	float colorGradThreshold = 0.15f;
	float adhesionRangeDx = 2.f;
	float maxSubstepSpeedMps = 18.f;

	// Per-phase physical properties (Water / Oil / Honey / Mud)
	float waterViscosityM2S = 1.e-6f;
	float waterSurfaceTensionNpm = 0.0728f;
	float waterAdhesionStrength = 0.35f;
	float waterContactAngleDeg = 65.f;
	float waterDragCoeff = 1.f;

	float oilDensityKgM3 = 860.f;
	float oilViscosityM2S = 4.e-5f;
	float oilSurfaceTensionNpm = 0.032f;
	float oilAdhesionStrength = 0.175f;
	float oilContactAngleDeg = 104.477512f;
	float oilDragCoeff = 1.25f;
	float oilAbsorptionR = 2.2f;
	float oilAbsorptionG = 3.1f;

	float honeyDensityKgM3 = 1420.f;
	float honeyViscosityM2S = 6.e-3f;
	float honeySurfaceTensionNpm = 0.065f;
	float honeyAdhesionStrength = 0.63f;
	float honeyContactAngleDeg = 41.409622f;
	float honeyDragCoeff = 2.4f;
	float honeyAbsorptionR = 1.6f;
	float honeyAbsorptionG = 3.8f;

	float mudDensityKgM3 = 1650.f;
	float mudViscosityM2S = 1.2e-2f;
	float mudSurfaceTensionNpm = 0.055f;
	float mudAdhesionStrength = 0.49f;
	float mudContactAngleDeg = 56.632987f;
	float mudDragCoeff = 2.8f;
	float mudAbsorptionR = 6.5f;
	float mudAbsorptionG = 8.f;

	// Screen-space narrow-band bilateral curvature-flow parameters
	float splatParticleRadiusM = 0.045f;
	float curvatureFlowDt = 0.42f;
	float bilateralDepthSigmaM = 0.09f;
	float thicknessScaleM = 0.035f;
	float beerLambertAbsR = 0.45f;
	float beerLambertAbsG = 0.12f;
	float beerLambertAbsB = 0.045f;

	// Frontier MGPCG, Cut-Cell / Ghost-Fluid, Cavitation & 3-Class Ihmsen Secondary parameters
	bool useMgpcgPressure = true;
	uint32_t mgpcgLevels = 4u;
	uint32_t mgpcgMaxIterations = 8u;
	float mgpcgTolerance = 1.e-5f;
	bool useGhostFluidCutCells = true;
	float ghostAirMinTheta = 0.05f;
	float cutCellMinTheta = 0.02f;
	bool enableCavitation = true;
	float ambientPressurePa = 101325.f;
	float fluidTemperatureC = 20.f;
	float cavitationCollapseGain = 1.f;
	uint32_t maxSecondaryParticles = 32768u;
	float ihmsenWeberThreshold = 12.f;
	float ihmsenVorticityThreshold = 8.f;
	float bubbleBuoyancyScale = 0.65f;
	float foamLifetimeS = 2.5f;
	float sprayDragPerS = 0.45f;
	uint32_t maxDepositEventsPerStep = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<ApicFlipLiquidConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ApicFlipLiquidConfig c{};
		c.gridDimX = r.requireUint( "grid_dim_x", 8u, 4096u );
		c.gridDimY = r.requireUint( "grid_dim_y", 8u, 4096u );
		c.gridDimZ = r.requireUint( "grid_dim_z", 8u, 4096u );
		// The packed mass/momentum buffer has four scalar indices per node.
		// Reject overflow before allocating or computing a dispatch size.
		if ( r.ok() && uint64_t( c.gridDimX ) * c.gridDimY * c.gridDimZ > ( uint64_t( 1 ) << 30 ) )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid_dim_z",
					"APIC grid exceeds 32-bit scalar addressing" );
		c.maxParticles = r.requireUint( "max_particles", 1u, 134217728u );
		c.maxColliders = r.requireUint( "max_colliders", 1u, 1048576u );
		c.maxPhases = r.requireUint( "max_phases", 1u, 256u );
		c.boundaryMarginCells = r.requireUint( "boundary_margin_cells", 0u, 64u );
		if ( r.ok() && ( 2u * c.boundaryMarginCells >= c.gridDimX || 2u * c.boundaryMarginCells >= c.gridDimY ||
						 2u * c.boundaryMarginCells >= c.gridDimZ ) )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "boundary_margin_cells",
					"APIC boundary_margin_cells leaves an empty interior domain" );
		c.pressureIterations = r.requireUint( "pressure_iterations", 0u, 4096u );
		c.curvatureSmoothIterations = r.requireUint( "curvature_smooth_iterations", 0u, 512u );
		c.smoothWidth = r.requireUint( "smooth_width", 16u, 16384u );
		c.smoothHeight = r.requireUint( "smooth_height", 16u, 16384u );

		c.gridDxM = r.requireFloat( "grid_dx_m", 0.005f, 2.f );
		c.substepDtS = r.requireFloat( "substep_dt_s", 1.e-4f, 0.05f );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -50.f, 50.f );
		c.flipBlend = r.requireFloat( "flip_blend", 0.f, 1.f );
		c.velocityDamping = r.requireFloat( "velocity_damping", 0.8f, 1.f );
		c.boundaryFriction = r.requireFloat( "boundary_friction", 0.f, 2.f );
		c.referenceDensityKgM3 = r.requireFloat( "reference_density_kg_m3", 100.f, 20000.f );
		c.particlesPerCellRef = r.requireFloat( "particles_per_cell_ref", 1.f, 64.f );
		c.surfaceTensionScale = r.requireFloat( "surface_tension_scale", 0.f, 500.f );
		c.densityCorrectionK = r.requireFloat( "density_correction_k", 0.f, 5.f );
		c.sorOmega = r.requireFloat( "sor_omega", 0.5f, 1.95f );
		c.colorGradThreshold = r.requireFloat( "color_grad_threshold", 0.001f, 10.f );
		c.adhesionRangeDx = r.requireFloat( "adhesion_range_dx", 0.5f, 6.f );
		c.maxSubstepSpeedMps = r.requireFloat( "max_substep_speed_mps", 1.f, 200.f );

		c.waterViscosityM2S = r.requireFloat( "water_viscosity_m2_s", 0.f, 1.f );
		c.waterSurfaceTensionNpm = r.requireFloat( "water_surface_tension_npm", 0.f, 10.f );
		c.waterAdhesionStrength = r.requireFloat( "water_adhesion_strength", 0.f, 50.f );
		c.waterContactAngleDeg = r.requireFloat( "water_contact_angle_deg", 0.f, 180.f );
		c.waterDragCoeff = r.requireFloat( "water_drag_coeff", 0.f, 100.f );

		c.oilDensityKgM3 = r.requireFloat( "oil_density_kg_m3", 400.f, 2000.f );
		c.oilViscosityM2S = r.requireFloat( "oil_viscosity_m2_s", 0.f, 1.f );
		c.oilSurfaceTensionNpm = r.requireFloat( "oil_surface_tension_npm", 0.f, 10.f );
		c.oilAdhesionStrength = r.requireFloat( "oil_adhesion_strength", 0.f, 50.f );
		c.oilContactAngleDeg = r.requireFloat( "oil_contact_angle_deg", 0.f, 180.f );
		c.oilDragCoeff = r.requireFloat( "oil_drag_coeff", 0.f, 100.f );
		c.oilAbsorptionR = r.requireFloat( "oil_absorption_r", 0.f, 100000.f );
		c.oilAbsorptionG = r.requireFloat( "oil_absorption_g", 0.f, 100000.f );

		c.honeyDensityKgM3 = r.requireFloat( "honey_density_kg_m3", 500.f, 3000.f );
		c.honeyViscosityM2S = r.requireFloat( "honey_viscosity_m2_s", 0.f, 1.f );
		c.honeySurfaceTensionNpm = r.requireFloat( "honey_surface_tension_npm", 0.f, 10.f );
		c.honeyAdhesionStrength = r.requireFloat( "honey_adhesion_strength", 0.f, 50.f );
		c.honeyContactAngleDeg = r.requireFloat( "honey_contact_angle_deg", 0.f, 180.f );
		c.honeyDragCoeff = r.requireFloat( "honey_drag_coeff", 0.f, 100.f );
		c.honeyAbsorptionR = r.requireFloat( "honey_absorption_r", 0.f, 100000.f );
		c.honeyAbsorptionG = r.requireFloat( "honey_absorption_g", 0.f, 100000.f );

		c.mudDensityKgM3 = r.requireFloat( "mud_density_kg_m3", 500.f, 4000.f );
		c.mudViscosityM2S = r.requireFloat( "mud_viscosity_m2_s", 0.f, 1.f );
		c.mudSurfaceTensionNpm = r.requireFloat( "mud_surface_tension_npm", 0.f, 10.f );
		c.mudAdhesionStrength = r.requireFloat( "mud_adhesion_strength", 0.f, 50.f );
		c.mudContactAngleDeg = r.requireFloat( "mud_contact_angle_deg", 0.f, 180.f );
		c.mudDragCoeff = r.requireFloat( "mud_drag_coeff", 0.f, 100.f );
		c.mudAbsorptionR = r.requireFloat( "mud_absorption_r", 0.f, 100000.f );
		c.mudAbsorptionG = r.requireFloat( "mud_absorption_g", 0.f, 100000.f );

		c.splatParticleRadiusM = r.requireFloat( "splat_particle_radius_m", 0.002f, 1.f );
		c.curvatureFlowDt = r.requireFloat( "curvature_flow_dt", 1.e-5f, 0.50f );
		c.bilateralDepthSigmaM = r.requireFloat( "bilateral_depth_sigma_m", 0.001f, 5.f );
		c.thicknessScaleM = r.requireFloat( "thickness_scale_m", 0.001f, 2.f );
		c.beerLambertAbsR = r.requireFloat( "beer_lambert_abs_r", 0.f, 20.f );
		c.beerLambertAbsG = r.requireFloat( "beer_lambert_abs_g", 0.f, 20.f );
		c.beerLambertAbsB = r.requireFloat( "beer_lambert_abs_b", 0.f, 20.f );

		c.useMgpcgPressure = r.requireBool( "use_mgpcg_pressure" );
		c.mgpcgLevels = r.requireUint( "mgpcg_levels", 2u, 4u );
		c.mgpcgMaxIterations = r.requireUint( "mgpcg_max_iterations", 1u, 64u );
		c.mgpcgTolerance = r.requireFloat( "mgpcg_tolerance", 1.e-8f, 0.1f );
		c.useGhostFluidCutCells = r.requireBool( "use_ghost_fluid_cut_cells" );
		c.ghostAirMinTheta = r.requireFloat( "ghost_air_min_theta", 0.01f, 1.f );
		c.cutCellMinTheta = r.requireFloat( "cut_cell_min_theta", 0.f, 0.5f );
		c.enableCavitation = r.requireBool( "enable_cavitation" );
		c.ambientPressurePa = r.requireFloat( "ambient_pressure_pa", 1000.f, 1.e7f );
		c.fluidTemperatureC = r.requireFloat( "fluid_temperature_c", -30.f, 120.f );
		c.cavitationCollapseGain = r.requireFloat( "cavitation_collapse_gain", 0.f, 100.f );
		c.maxSecondaryParticles = r.requireUint( "max_secondary_particles", 0u, 1048576u );
		c.ihmsenWeberThreshold = r.requireFloat( "ihmsen_weber_threshold", 0.1f, 10000.f );
		c.ihmsenVorticityThreshold = r.requireFloat( "ihmsen_vorticity_threshold", 0.1f, 10000.f );
		c.bubbleBuoyancyScale = r.requireFloat( "bubble_buoyancy_scale", 0.f, 10.f );
		c.foamLifetimeS = r.requireFloat( "foam_lifetime_s", 0.05f, 60.f );
		c.sprayDragPerS = r.requireFloat( "spray_drag_per_s", 0.f, 20.f );
		c.maxDepositEventsPerStep = r.requireUint( "max_deposit_events_per_step", 0u, 131072u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ApicFlipLiquidConfig>( std::move( st ).error() );
		return engine::core::configOk<ApicFlipLiquidConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ApicFlipLiquidConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ApicFlipLiquidConfig>( "Physics/Fluids/Frontier/ApicFlipLiquid" );
	}
};

// The transient grid is consumed through G2P before the screen solve
// starts. Its six planes have disjoint uses during smoothing. Charge the
// larger size on each plane, including when screen and grid sizes differ.
struct ApicWorkspace {
	size_t massVelocity, propertiesThickness, velocityDepthA, volumeDepthB;
	size_t adhesionNormal, dragTransmission, smooth;
	size_t bytes() const noexcept {
		return massVelocity + propertiesThickness + velocityDepthA + volumeDepthB + adhesionNormal +
			   dragTransmission + smooth;
	}
};
[[nodiscard]] inline ApicWorkspace apicWorkspace( const ApicFlipLiquidConfig& cfg ) noexcept {
	const size_t n = size_t( cfg.gridDimX ) * cfg.gridDimY * cfg.gridDimZ;
	const size_t pixels = size_t( cfg.smoothWidth ) * cfg.smoothHeight;
	const size_t depth = pixels * sizeof( float ), pair = n * ( 2 * sizeof( uint32_t ) );
	const size_t axis = std::max( pair, pixels * sizeof( ApicHalf4 ) );
	const size_t smoothBytes = ( ( n + 1u ) & ~size_t( 1u ) ) * sizeof( uint16_t );
	return { n * sizeof( ApicInt4 ),
			 std::max( pair, depth ),
			 std::max( pair, depth ),
			 std::max( pair, depth ),
			 axis,
			 axis,
			 smoothBytes };
}
[[nodiscard]] inline ApicTransferScale apicTransferScale( std::span<const ApicLiquidPhaseGpu> table,
														  const ApicFlipLiquidConfig& cfg ) {
	if ( table.empty() || table.size() > cfg.maxPhases || table.size() > 256u )
		throw std::invalid_argument( "APIC phase count exceeds the active table or the particle format" );
	ApicTransferScale scale{};
	for ( const auto& p : table ) {
		auto valid = []( float x ) { return x >= 0.f && std::isfinite( x ); };
		if ( !( p.densityKgM3 > 0.f && std::isfinite( p.densityKgM3 ) && std::isfinite( 1.f / p.densityKgM3 ) &&
				valid( p.kinematicViscosityM2S ) && valid( p.surfaceTensionNpm ) &&
				valid( p.adhesionStrength ) && std::abs( p.contactAngleCos ) <= 1.f && valid( p.dragCoeff ) &&
				valid( p.absorptionR ) && valid( p.absorptionG ) ) )
			throw std::invalid_argument( "Invalid APIC phase properties" );
		scale.volumePerKg = std::max( scale.volumePerKg, 1.f / p.densityKgM3 );
		scale.viscosity = std::max( scale.viscosity, p.kinematicViscosityM2S );
		scale.tension = std::max( scale.tension, p.surfaceTensionNpm );
		scale.adhesion = std::max( scale.adhesion, std::abs( p.adhesionStrength * p.contactAngleCos ) );
		scale.drag = std::max( scale.drag, p.dragCoeff );
	}
	return scale;
}

struct ApicLiquidMemoryFootprint {
	size_t bytesPerParticle = sizeof( ApicLiquidParticle ); // 32 B
	size_t particleBytes = 0u;
	size_t gridBytes = 0u;
	size_t smootherBytes = 0u;
	size_t metadataBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t mgpcgHierarchyBytes = 0u;
	size_t secondaryAndEventBytes = 0u;
	size_t ueNiagaraFlipParticleBytes =
		0u; // UE 5.9 Niagara 3D FLIP (~512 B/particle effective with double-buf attrs & grid)
	size_t ueNiagaraFlipTotalBytes = 0u;
	double particleSavingsVsUe = 0.0;
	double totalSavingsVsUe = 0.0;
};

[[nodiscard]] inline ApicLiquidMemoryFootprint
computeApicLiquidMemoryFootprint( const ApicFlipLiquidConfig& cfg ) noexcept {
	ApicLiquidMemoryFootprint m{};
	m.bytesPerParticle = sizeof( ApicLiquidParticle ); // EXACTLY 32 B/particle
	m.particleBytes = size_t( cfg.maxParticles ) * m.bytesPerParticle;
	const size_t nodes = size_t( cfg.gridDimX ) * size_t( cfg.gridDimY ) * size_t( cfg.gridDimZ );
	const size_t smoothNodes = ( nodes + 1u ) & ~size_t( 1u );
	m.gridBytes =
		nodes * ( sizeof( ApicInt4 ) + 5 * 2 * sizeof( uint32_t ) ) + smoothNodes * sizeof( uint16_t );
	m.smootherBytes = apicWorkspace( cfg ).bytes() - m.gridBytes;
	m.metadataBytes =
		size_t( cfg.maxPhases ) * sizeof( ApicLiquidPhaseGpu ) +
		size_t( cfg.maxColliders ) * ( sizeof( ApicColliderGpu ) + sizeof( ApicRigidFeedbackGpu ) ) +
		sizeof( ApicSimParams ) + sizeof( LiquidSmoothParams ) + sizeof( ApicTransferScale );
	m.totalGpuBytes = m.particleBytes + m.gridBytes + m.smootherBytes + m.metadataBytes;
	if ( cfg.useMgpcgPressure ) {
		uint32_t dx = cfg.gridDimX, dy = cfg.gridDimY, dz = cfg.gridDimZ;
		for ( uint32_t lv = 0u; lv < cfg.mgpcgLevels; ++lv ) {
			const size_t lvNodes = size_t( dx ) * size_t( dy ) * size_t( dz );
			m.mgpcgHierarchyBytes +=
				lvNodes * ( sizeof( ApicVec4 ) + ( lv == 0u ? 8u : 4u ) * sizeof( float ) );
			if ( dx <= 4u && dy <= 4u && dz <= 4u )
				break;
			dx = ( dx + 1u ) >> 1u;
			dy = ( dy + 1u ) >> 1u;
			dz = ( dz + 1u ) >> 1u;
		}
	}
	m.secondaryAndEventBytes =
		size_t( cfg.maxSecondaryParticles ) * sizeof( ApicSecondaryParticle ) +
		size_t( cfg.maxDepositEventsPerStep ) *
			( sizeof( ApicSurfaceDepositEventGpu ) + sizeof( ApicPressureImpulseEventGpu ) ) +
		size_t( cfg.maxPhases ) * sizeof( ApicLiquidSpeciesGpu ) + sizeof( ApicSecondaryCountersGpu );

	// UE 5.9 Niagara 3D FLIP baseline (Grid3D_FLIP_Fluid_Control_Emitter):
	//   - Double-buffered GPU particle attributes (Pos, Vel, PrevVel, Color, Scale, Age, ID, Mass,
	//     CellCoord, Affine/Extra >= 256 B/particle * 2 buffers = 512 B/particle).
	//   - Dense 128^3+ FP32 MAC staggered grid (u,v,w ping-pong, solid SDF, liquid SDF, pressure
	//     ping-pong, weight grids, vorticity >= 112 B/cell * 2M cells = 224 MiB).
	m.ueNiagaraFlipParticleBytes = size_t( cfg.maxParticles ) * 512u;
	const size_t ueFlipGridBytes = std::max<size_t>( nodes * 8u, 2097152u ) * 112u;
	m.ueNiagaraFlipTotalBytes = m.ueNiagaraFlipParticleBytes + ueFlipGridBytes;
	m.particleSavingsVsUe =
		m.particleBytes > 0u ? double( m.ueNiagaraFlipParticleBytes ) / double( m.particleBytes ) : 0.0;
	m.totalSavingsVsUe =
		m.totalGpuBytes > 0u ? double( m.ueNiagaraFlipTotalBytes ) / double( m.totalGpuBytes ) : 0.0;
	return m;
}

[[nodiscard]] inline std::vector<ApicLiquidPhaseGpu>
makeDefaultLiquidPhases( const ApicFlipLiquidConfig& cfg ) {
	std::vector<ApicLiquidPhaseGpu> phases;
	phases.reserve( std::min<uint32_t>( cfg.maxPhases, ApicPhaseCount ) );
	const auto wetting = []( float angleDeg ) {
		return std::cos( angleDeg * ( std::numbers::pi_v<float> / 180.f ) );
	};
	phases.push_back( ApicLiquidPhaseGpu{
		cfg.referenceDensityKgM3, cfg.waterViscosityM2S, cfg.waterSurfaceTensionNpm, cfg.waterAdhesionStrength,
		wetting( cfg.waterContactAngleDeg ), cfg.waterDragCoeff, cfg.beerLambertAbsR, cfg.beerLambertAbsG } );
	phases.push_back( ApicLiquidPhaseGpu{ cfg.oilDensityKgM3, cfg.oilViscosityM2S, cfg.oilSurfaceTensionNpm,
										  cfg.oilAdhesionStrength, wetting( cfg.oilContactAngleDeg ),
										  cfg.oilDragCoeff, cfg.oilAbsorptionR, cfg.oilAbsorptionG } );
	phases.push_back( ApicLiquidPhaseGpu{
		cfg.honeyDensityKgM3, cfg.honeyViscosityM2S, cfg.honeySurfaceTensionNpm, cfg.honeyAdhesionStrength,
		wetting( cfg.honeyContactAngleDeg ), cfg.honeyDragCoeff, cfg.honeyAbsorptionR, cfg.honeyAbsorptionG } );
	phases.push_back( ApicLiquidPhaseGpu{ cfg.mudDensityKgM3, cfg.mudViscosityM2S, cfg.mudSurfaceTensionNpm,
										  cfg.mudAdhesionStrength, wetting( cfg.mudContactAngleDeg ),
										  cfg.mudDragCoeff, cfg.mudAbsorptionR, cfg.mudAbsorptionG } );

	if ( phases.size() > cfg.maxPhases )
		phases.resize( cfg.maxPhases );
	return phases;
}

[[nodiscard]] inline ApicSimParams makeApicSimParams( const ApicFlipLiquidConfig& cfg, ApicVec3 originM,
													  uint32_t activeParticles, uint32_t activeColliders,
													  uint32_t stepIndex = 0u,
													  uint32_t activePhaseCount = 0u ) {
	ApicSimParams g{};
	g.dimX = cfg.gridDimX;
	g.dimY = cfg.gridDimY;
	g.dimZ = cfg.gridDimZ;
	g.particleCount = activeParticles;
	g.colliderCount = activeColliders;
	g.phaseCount = activePhaseCount ? activePhaseCount : std::min<uint32_t>( cfg.maxPhases, ApicPhaseCount );
	if ( !g.phaseCount || g.phaseCount > cfg.maxPhases || g.phaseCount > 256u )
		throw std::invalid_argument( "Invalid APIC active phase count" );
	g.boundaryMargin = cfg.boundaryMarginCells;
	g.parity = 0u;
	g.stepIndex = stepIndex;
	g.enableSurfaceTension = ( cfg.surfaceTensionScale > 0.f ) ? 1u : 0u;
	g.enablePressure = 1u;
	g.enableGravity = 1u;

	g.originX = originM.x;
	g.originY = originM.y;
	g.originZ = originM.z;
	g.dxM = cfg.gridDxM;
	g.invDxM = 1.f / cfg.gridDxM;
	g.dtS = cfg.substepDtS;
	g.gravityX = 0.f;
	g.gravityY = 0.f;
	g.gravityZ = cfg.gravityMps2;
	g.flipBlend = cfg.flipBlend;
	g.velocityDamping = cfg.velocityDamping;
	g.boundaryFriction = cfg.boundaryFriction;

	const float cellVol = cfg.gridDxM * cfg.gridDxM * cfg.gridDxM;
	g.particleVol0 = cellVol / std::max( 1.f, cfg.particlesPerCellRef );
	g.refCellMassKg = std::max( 1.e-6f, cfg.referenceDensityKgM3 * cellVol );
	const float refPartMass = std::max( 1.e-7f, cfg.referenceDensityKgM3 * g.particleVol0 );
	// Scale-invariant associative fixed-point quantization for P2G atomics
	// (unsigned 32-bit mass + exact 37-bit signed carry-extended momentum via gridColorSmooth).
	g.massFixedScale = 32768.f / refPartMass;
	g.invMassFixedScale = 1.f / g.massFixedScale;
	g.momFixedScale = 2048.f / refPartMass;
	g.invMomFixedScale = 1.f / g.momFixedScale;
	g.surfaceTensionScale = cfg.surfaceTensionScale;
	g.densityCorrectionK = cfg.densityCorrectionK;
	g.sorOmega = cfg.sorOmega;
	g.colorGradThreshold = cfg.colorGradThreshold;
	g.adhesionRangeDx = cfg.adhesionRangeDx;
	g.maxSubstepSpeedMps = cfg.maxSubstepSpeedMps;
	return g;
}

[[nodiscard]] inline ApicColliderGpu makeApicBoxCollider( ApicVec3 centerM, ApicVec3 halfExtentsM,
														  ApicVec3 velMps = { 0.f, 0.f, 0.f },
														  float friction = 0.15f, float restitution = 0.05f,
														  bool dynamicBody = false ) noexcept {
	uint32_t typeBits = ApicColliderBox;
	float typeAsFloat = 0.f;
	std::memcpy( &typeAsFloat, &typeBits, sizeof( typeAsFloat ) );
	ApicColliderGpu c{};
	c.p0AndRadiusM = ApicVec4{ centerM.x, centerM.y, centerM.z, 0.f };
	c.p1AndType = ApicVec4{ halfExtentsM.x, halfExtentsM.y, halfExtentsM.z, typeAsFloat };
	c.velAndFric = ApicVec4{ velMps.x, velMps.y, velMps.z, friction };
	c.extra = ApicVec4{ restitution, 0.f, 1.f, dynamicBody ? 1.f : 0.f };
	return c;
}

[[nodiscard]] inline ApicColliderGpu makeApicSphereCollider( ApicVec3 centerM, float radiusM,
															 ApicVec3 velMps = { 0.f, 0.f, 0.f },
															 float friction = 0.15f, float restitution = 0.05f,
															 bool dynamicBody = true ) noexcept {
	uint32_t typeBits = ApicColliderSphere;
	float typeAsFloat = 0.f;
	std::memcpy( &typeAsFloat, &typeBits, sizeof( typeAsFloat ) );
	ApicColliderGpu c{};
	c.p0AndRadiusM = ApicVec4{ centerM.x, centerM.y, centerM.z, radiusM };
	c.p1AndType = ApicVec4{ 0.f, 0.f, 0.f, typeAsFloat };
	c.velAndFric = ApicVec4{ velMps.x, velMps.y, velMps.z, friction };
	c.extra = ApicVec4{ restitution, 0.f, 1.f, dynamicBody ? 1.f : 0.f };
	return c;
}

[[nodiscard]] inline ApicVec3 rigidFeedbackBuoyancyN( const ApicRigidFeedbackGpu& fb ) noexcept {
	return ApicVec3{
		float( fb.buoyancyForceMilliNX ) * 1.e-3f,
		float( fb.buoyancyForceMilliNY ) * 1.e-3f,
		float( fb.buoyancyForceMilliNZ ) * 1.e-3f,
	};
}

[[nodiscard]] inline ApicVec3 rigidFeedbackDragImpulseNs( const ApicRigidFeedbackGpu& fb ) noexcept {
	return ApicVec3{
		float( fb.dragImpulseMicroNsX ) * 1.e-6f,
		float( fb.dragImpulseMicroNsY ) * 1.e-6f,
		float( fb.dragImpulseMicroNsZ ) * 1.e-6f,
	};
}

// ===========================================================================
// LiquidSpeciesGpu Optics & Rheology Binding + Darcy Porous Seepage Coupling
// ===========================================================================

[[nodiscard]] inline uint32_t mapThermoSpeciesToFieldBusSpeciesId( uint32_t thermoSpeciesKind ) noexcept {
	switch ( thermoSpeciesKind ) {
		case engine::physics::thermo::kLiquidSpeciesFreshWater:
			return engine::core::fields::kLiquidSpeciesFreshWater;
		case engine::physics::thermo::kLiquidSpeciesSeawaterBrine:
			return engine::core::fields::kLiquidSpeciesSaltBrine;
		case engine::physics::thermo::kLiquidSpeciesArterialBlood:
			return engine::core::fields::kLiquidSpeciesArterialBlood;
		case engine::physics::thermo::kLiquidSpeciesVenousBlood:
			return engine::core::fields::kLiquidSpeciesVenousBlood;
		case engine::physics::thermo::kLiquidSpeciesCrudeMotorOil:
			return engine::core::fields::kLiquidSpeciesLampOil;
		case engine::physics::thermo::kLiquidSpeciesMudSiltSlurry:
			return engine::core::fields::kLiquidSpeciesMudSlurry;
		case engine::physics::thermo::kLiquidSpeciesPineResinSap:
			return engine::core::fields::kLiquidSpeciesPlantResin;
		case engine::physics::thermo::kLiquidSpeciesCorrosiveAcid:
			return engine::core::fields::kLiquidSpeciesAcidCorrosive;
		case engine::physics::thermo::kLiquidSpeciesIronGallInk:
			return engine::core::fields::kLiquidSpeciesInkDye;
		default:
			return engine::core::fields::kLiquidSpeciesCustomBase + thermoSpeciesKind;
	}
}

[[nodiscard]] inline ApicLiquidPhaseGpu makeApicPhaseFromLiquidSpecies( const ApicLiquidSpeciesGpu& sp,
																		float tempC = 20.f,
																		float gelFrac01 = 0.f,
																		float shearRatePerS = 10.f ) noexcept {
	const float rho = std::max( sp.densityKgM3, 100.f );
	const float mu = engine::physics::thermo::evalEffectiveViscosityPaS( sp, shearRatePerS, gelFrac01, tempC );
	const float avgContactDeg = 0.5f * ( sp.contactAngleAdvDeg + sp.contactAngleRecDeg );
	const float cosTheta =
		std::cos( std::clamp( avgContactDeg, 0.f, 180.f ) * ( std::numbers::pi_v<float> / 180.f ) );
	const auto sigmaFresh = engine::physics::thermo::speciesAbsorptionFresh( sp );
	const float adh =
		std::clamp( 0.25f + 0.55f * engine::physics::thermo::speciesSorptionAffinity( sp ), 0.05f, 1.5f );
	const float drag = std::clamp( 1.f + 1.5f * std::min( mu, 1.f ), 0.5f, 10.f );
	return ApicLiquidPhaseGpu{
		rho,  std::clamp( mu / rho, 1.e-7f, 1.f ), std::max( 0.f, sp.surfaceTensionNm ), adh, cosTheta,
		drag, std::max( 0.f, sigmaFresh.x ),	   std::max( 0.f, sigmaFresh.y ),
	};
}

inline void bindLiquidSpeciesOptics( LiquidSmoothParams& smoothParams, const ApicLiquidSpeciesGpu& species,
									 float ageSec = 0.f, float tempC = 20.f, float rh01 = 0.5f,
									 float wetness01 = 1.f ) noexcept {
	const auto aged = engine::physics::thermo::evalSpeciesAgeOptics( species, ageSec, tempC, rh01, wetness01 );
	smoothParams.beerLambertSigmaRgb =
		ApicVec4{ std::max( 0.f, aged.sigmaAMPerM.x ), std::max( 0.f, aged.sigmaAMPerM.y ),
				  std::max( 0.f, aged.sigmaAMPerM.z ), std::max( 1.f, aged.effectiveIor ) };
}

[[nodiscard]] inline ApicMgpcgParams makeApicMgpcgParams( const ApicFlipLiquidConfig& cfg,
														  float vaporPressurePa ) noexcept {
	ApicMgpcgParams mp{};
	mp.dimX = cfg.gridDimX;
	mp.dimY = cfg.gridDimY;
	mp.dimZ = cfg.gridDimZ;
	mp.levelIndex = 0u;
	mp.fineDimX = cfg.gridDimX;
	mp.fineDimY = cfg.gridDimY;
	mp.fineDimZ = cfg.gridDimZ;
	mp.smootherSweeps = 2u;
	mp.reverseParity = 0u;
	mp.pcgMode = 0u;
	mp.totalBlocks = ( cfg.gridDimX * cfg.gridDimY * cfg.gridDimZ + 255u ) / 256u;
	mp.enableCavitation = cfg.enableCavitation ? 1u : 0u;
	mp.dxM = cfg.gridDxM;
	mp.invDxM = 1.f / cfg.gridDxM;
	mp.dtS = cfg.substepDtS;
	mp.omega = 1.f;
	mp.ghostAirMinTheta = cfg.useGhostFluidCutCells ? cfg.ghostAirMinTheta : 0.f;
	mp.cutCellMinTheta = cfg.useGhostFluidCutCells ? cfg.cutCellMinTheta : 0.f;
	mp.ambientPressurePa = cfg.ambientPressurePa;
	mp.vaporPressurePa = std::max( 0.f, vaporPressurePa );
	return mp;
}

[[nodiscard]] inline ApicSecondaryParams
makeApicSecondaryParams( const ApicFlipLiquidConfig& cfg, const ApicLiquidSpeciesGpu& species ) noexcept {
	ApicSecondaryParams sp{};
	sp.maxSecondary = cfg.maxSecondaryParticles;
	sp.maxDepositEvents = cfg.maxDepositEventsPerStep;
	sp.maxCollapseImpulses = cfg.maxDepositEventsPerStep;
	sp.speciesId = mapThermoSpeciesToFieldBusSpeciesId( species.speciesId );
	sp.dtS = cfg.substepDtS;
	sp.ihmsenWeberThresh = cfg.ihmsenWeberThreshold;
	sp.ihmsenVortThresh = cfg.ihmsenVorticityThreshold;
	sp.bubbleBuoyancyScale = cfg.bubbleBuoyancyScale;
	sp.foamLifetimeS = cfg.foamLifetimeS;
	sp.sprayDragPerS = cfg.sprayDragPerS;
	sp.ambientPressurePa = cfg.ambientPressurePa;
	sp.vaporPressurePa = detail::apicEvalVaporPressurePa( species.vaporPressure20CPa, species.boilingTempK,
														  cfg.fluidTemperatureC );
	sp.fluidDensityKgM3 = std::max( species.densityKgM3, 100.f );
	sp.surfaceTensionNpm = std::max( species.surfaceTensionNm, 1.e-4f );
	sp.fluidTempC = cfg.fluidTemperatureC;
	sp.cavitationCollapseGain = cfg.cavitationCollapseGain;
	return sp;
}

// Upgrade 4: Darcy Hydraulic Head <-> Porous Matric Potential Coupling (q = -(k/mu)*(grad(p) + rho*g)).
struct ApicDarcyBoundaryCell {
	ApicVec3 worldPosM{ 0.f, 0.f, 0.f };
	float fluidDepthM = 0.f;
	float gaugePressurePa = 0.f;
	float currentPoreSat01 = 0.f;
	float contactAreaM2 = 0.0036f;
	float seepageFrontDepthM = 0.01f;
};

struct ApicDarcySeepageResult {
	float permeabilityM2 = 0.f;
	float matricPotentialPa = 0.f;
	float hydraulicHeadPa = 0.f;
	float totalDrivePa = 0.f;
	float darcyFluxMps = 0.f;
	float drainedVolumeMl = 0.f;
	bool emittedDeposit = false;
};

[[nodiscard]] inline ApicDarcySeepageResult
computeDarcyPorousSeepage( const ApicDarcyBoundaryCell& cell,
						   const engine::core::fields::PorousSubstrateSample& substrate,
						   const ApicLiquidSpeciesGpu& species, float tempC, float dtS,
						   float gravityMps2 = kApicGravityMps2 ) noexcept {
	ApicDarcySeepageResult res{};
	if ( dtS <= 0.f || cell.fluidDepthM <= 0.f || cell.contactAreaM2 <= 0.f )
		return res;

	const float porosity = std::clamp( substrate.porosity01, 0.f, 0.99f );
	const float barrier = std::clamp( substrate.coatingBarrier01, 0.f, 1.f );
	const float openFrac = porosity * ( 1.f - barrier );
	if ( openFrac <= 1.e-6f || substrate.poreRadiusUm <= 1.e-4f )
		return res;

	const float kRaw = std::pow( 10.f, std::clamp( substrate.permeabilityLog10M2, -24.f, -5.f ) );
	const float kEff = kRaw * ( 1.f - barrier );
	const float mu =
		std::max( engine::physics::thermo::evalEffectiveViscosityPaS( species, 1.f, 0.f, tempC ), 1.e-6f );
	const float rho = std::max( species.densityKgM3, 100.f );
	const float gMag = std::abs( gravityMps2 );
	const float sigma = std::max( species.surfaceTensionNm, 1.e-4f );
	const float rPoreM = std::max( substrate.poreRadiusUm * 1.e-6f, 1.e-8f );
	const float sat = std::clamp( cell.currentPoreSat01, 0.f, 1.f );
	const float thetaRad =
		std::clamp( substrate.baseContactAngleDeg, 0.f, 180.f ) * ( std::numbers::pi_v<float> / 180.f );

	// Young-Laplace capillary matric potential psi_m = -2 * sigma * cos(theta_c) / r_pore * (1 - S).
	// Hydrophilic (theta < 90 deg) => negative suction pulling liquid into substrate pores;
	// hydrophobic (theta > 90 deg) => positive capillary entry pressure resisting seepage.
	const float psiMatricPa = -( 2.f * sigma * std::cos( thetaRad ) / rPoreM ) * ( 1.f - sat );
	const float pHydPa = rho * gMag * cell.fluidDepthM + std::max( 0.f, cell.gaugePressurePa );
	const float frontL = std::max( cell.seepageFrontDepthM, 1.e-4f );
	const float drivePa = ( pHydPa - psiMatricPa ) + rho * gMag * frontL;

	res.permeabilityM2 = kEff;
	res.matricPotentialPa = psiMatricPa;
	res.hydraulicHeadPa = pHydPa;
	res.totalDrivePa = drivePa;
	if ( drivePa <= 0.f )
		return res;

	const float qMps = ( kEff / mu ) * ( drivePa / frontL );
	const float availM3 = cell.fluidDepthM * cell.contactAreaM2;
	const float drainedM3 = std::min( availM3, qMps * cell.contactAreaM2 * dtS );
	res.darcyFluxMps = qMps;
	res.drainedVolumeMl = drainedM3 * 1.e6f;
	return res;
}

inline float stepDarcyPorousCouplingCpu( engine::core::fields::PhysicalFieldBus& bus,
										 std::span<ApicDarcyBoundaryCell> cells,
										 const ApicLiquidSpeciesGpu& species, float tempC, float dtS,
										 std::span<ApicDarcySeepageResult> outResults = {},
										 float gravityMps2 = kApicGravityMps2 ) noexcept {
	float totalDrainedMl = 0.f;
	const uint32_t busSpeciesId = mapThermoSpeciesToFieldBusSpeciesId( species.speciesId );
	for ( size_t i = 0u; i < cells.size(); ++i ) {
		auto& cell = cells[i];
		const auto sub = bus.porousSubstrate().samplePorousSubstrate( cell.worldPosM );
		ApicDarcySeepageResult res = computeDarcyPorousSeepage( cell, sub, species, tempC, dtS, gravityMps2 );
		if ( res.drainedVolumeMl > 0.f ) {
			const float drainedM3 = res.drainedVolumeMl * 1.e-6f;
			const float dhM = drainedM3 / std::max( cell.contactAreaM2, 1.e-9f );
			cell.fluidDepthM = std::max( 0.f, cell.fluidDepthM - dhM );
			const float porosity = std::max( sub.porosity01, 1.e-4f );
			cell.seepageFrontDepthM += dhM / porosity;
			cell.currentPoreSat01 =
				std::min( 1.f, cell.currentPoreSat01 + dhM / std::max( cell.seepageFrontDepthM, 1.e-3f ) );

			engine::core::fields::SurfaceDepositEventGpu ev{};
			ev.worldX = cell.worldPosM.x;
			ev.worldY = cell.worldPosM.y;
			ev.worldZ = cell.worldPosM.z;
			ev.volumeMl = res.drainedVolumeMl;
			ev.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
				busSpeciesId, engine::core::fields::kDepositSourceApicSplash,
				engine::core::fields::kDepositFlagNone );
			ev.impactSpeedMps = res.darcyFluxMps;
			ev.tempC = tempC;
			ev.soluteConcentration01 = std::clamp( species.efflorescenceSoluteFrac, 0.f, 1.f );
			res.emittedDeposit = bus.surfaceLiquid().pushSurfaceDeposit( ev );
			totalDrainedMl += res.drainedVolumeMl;
		}
		if ( i < outResults.size() )
			outResults[i] = res;
	}
	return totalDrainedMl;
}

} // namespace engine::physics::fluids::frontier

// The queue owns a single sequence of volume and screen passes. Shared
// uploads remain immutable until the last command consuming them completes.
#if defined( __OBJC__ ) && defined( __APPLE__ )
#include "Engine/Render/MetalEncoding.hpp"
namespace engine::physics::fluids::frontier {
struct ApicLiquidGpuRunner {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> pClear = nil;
	id<MTLComputePipelineState> pP2G = nil;
	id<MTLComputePipelineState> pNormalize = nil;
	id<MTLComputePipelineState> pSmoothColor = nil;
	id<MTLComputePipelineState> pForces = nil;
	id<MTLComputePipelineState> pDiv = nil;
	id<MTLComputePipelineState> pRbPressure = nil;
	id<MTLComputePipelineState> pProject = nil;
	id<MTLComputePipelineState> pG2P = nil;
	id<MTLComputePipelineState> pClearScreen = nil;
	id<MTLComputePipelineState> pSplat = nil;
	id<MTLComputePipelineState> pFinalizeDepth = nil;
	id<MTLComputePipelineState> pCurvSmooth = nil;
	id<MTLComputePipelineState> pResolveOptics = nil;

	// Frontier MGPCG + Cut-Cell/Ghost-Fluid + Cavitation + Ihmsen Secondary pipelines
	id<MTLComputePipelineState> pBuildCutCellGhost = nil;
	id<MTLComputePipelineState> pMgCoarsenFaces = nil;
	id<MTLComputePipelineState> pMgCoarsenDiag = nil;
	id<MTLComputePipelineState> pMgSmoothRb = nil;
	id<MTLComputePipelineState> pMgSmoothRbColor = nil;
	id<MTLComputePipelineState> pMgRestrict = nil;
	id<MTLComputePipelineState> pMgProlongate = nil;
	id<MTLComputePipelineState> pMgApplyAAndDot = nil;
	id<MTLComputePipelineState> pMgDotPairs = nil;
	id<MTLComputePipelineState> pMgReduceScalars = nil;
	id<MTLComputePipelineState> pMgPcgVectors = nil;
	id<MTLComputePipelineState> pJacobiRef = nil;
	id<MTLComputePipelineState> pProjectCutCellCav = nil;
	id<MTLComputePipelineState> pSpawnSecondary = nil;
	id<MTLComputePipelineState> pStepSecondary = nil;
	id<MTLComputePipelineState> pEmitDeposits = nil;
	id<MTLComputePipelineState> pResetSecLive = nil;

	struct ApicMgLevelGpu {
		uint32_t dimX = 0u;
		uint32_t dimY = 0u;
		uint32_t dimZ = 0u;
		id<MTLBuffer> bufStencil = nil;
		id<MTLBuffer> bufX = nil;
		id<MTLBuffer> bufXAlt = nil;
		id<MTLBuffer> bufB = nil;
		id<MTLBuffer> bufR = nil;
	};
	std::array<ApicMgLevelGpu, 4> mgLevels{};
	uint32_t activeMgLevels = 0u;
	bool pressureClampedValid = false;
	id<MTLBuffer> bufMgZ = nil;
	id<MTLBuffer> bufMgD = nil;
	id<MTLBuffer> bufMgQ = nil;
	id<MTLBuffer> bufSurfJump = nil;
	id<MTLBuffer> bufPartialDq = nil;
	id<MTLBuffer> bufPartialPairs = nil;
	id<MTLBuffer> bufPcgScalars = nil;

	id<MTLBuffer> bufSecondary = nil;
	id<MTLBuffer> bufSecondaryCounters = nil;
	id<MTLBuffer> bufDepositEvents = nil;
	id<MTLBuffer> bufCollapseImpulses = nil;
	id<MTLBuffer> bufSpecies = nil;
	uint32_t loadedSpecies = 0u;

	id<MTLBuffer> bufParticles = nil;
	id<MTLBuffer> bufGridMassMom = nil;
	id<MTLBuffer> bufGridVelPrev = nil;
	id<MTLBuffer> bufVolume = nil, bufAdhesion = nil, bufDrag = nil;
	ApicTransferScale transfer{};
	uint32_t loadedPhases = 0, requiredPhases = 0, loadedParticles = 0, loadedColliders = 0;
	id<MTLBuffer> bufGridPressProps = nil;
	id<MTLBuffer> bufGridColorSmooth = nil;
	id<MTLBuffer> bufPhases = nil;
	id<MTLBuffer> bufColliders = nil;
	id<MTLBuffer> bufFeedback = nil;

	id<MTLBuffer> bufThickAtomic = nil;
	id<MTLBuffer> bufDepthA = nil;
	id<MTLBuffer> bufDepthB = nil;
	id<MTLBuffer> bufNormalThick = nil;
	id<MTLBuffer> bufTransDepth = nil;

	ApicFlipLiquidConfig cfg{};

private:
	static void require( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( why );
	}
	static id<MTLComputePipelineState> makePipe( id<MTLDevice> device, id<MTLLibrary> library,
												 const char* label ) {
		auto fn = [library newFunctionWithName:[NSString stringWithUTF8String:label]];
		require( fn != nil, label );
		NSError* err = nil;
		auto pipe = [device newComputePipelineStateWithFunction:fn error:&err];
		if ( !pipe )
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : label );
		return pipe;
	}
	static double elapsed( id<MTLCommandBuffer> command ) {
		if ( command.status != MTLCommandBufferStatusCompleted )
			throw std::runtime_error( command.error ? command.error.localizedDescription.UTF8String
													: "APIC command failed" );
		return ( command.GPUEndTime - command.GPUStartTime ) * 1000.;
	}
	id<MTLCommandBuffer> inFlight = nil;
	void checkIdle() const {
		if ( !inFlight )
			return;
		require( inFlight.status == MTLCommandBufferStatusCompleted ||
					 inFlight.status == MTLCommandBufferStatusError,
				 "APIC shared upload still in use" );
		(void)elapsed( inFlight );
	}

public:
	ApicLiquidGpuRunner() = default;
	ApicLiquidGpuRunner( const ApicLiquidGpuRunner& ) = delete;
	ApicLiquidGpuRunner& operator=( const ApicLiquidGpuRunner& ) = delete;
	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib, const ApicFlipLiquidConfig& c ) {

		checkIdle();
		require( dev && q && q.device == dev && lib && lib.device == dev, "Incompatible APIC Metal objects" );
		loadedPhases = requiredPhases = loadedParticles = loadedColliders = 0;
		gpu = dev;
		queue = q;
		cfg = c;
		pClear = makePipe( gpu, lib, "apicClearGrid" );
		pP2G = makePipe( gpu, lib, "apicP2G" );
		pNormalize = makePipe( gpu, lib, "apicGridNormalize" );
		pSmoothColor = makePipe( gpu, lib, "apicSmoothColorField" );
		pForces = makePipe( gpu, lib, "apicGridForcesAndColliders" );
		pDiv = makePipe( gpu, lib, "apicComputeDivergence" );
		pRbPressure = makePipe( gpu, lib, "apicRedBlackPressureTiled" );
		pProject = makePipe( gpu, lib, "apicProjectVelocity" );
		pG2P = makePipe( gpu, lib, "apicG2P" );
		pClearScreen = makePipe( gpu, lib, "liquidClearScreenBuffers" );
		pSplat = makePipe( gpu, lib, "liquidSplatDepthThickness" );
		pFinalizeDepth = makePipe( gpu, lib, "liquidFinalizeSplatDepth" );
		pCurvSmooth = makePipe( gpu, lib, "liquidCurvatureSmoothKernel" );
		pResolveOptics = makePipe( gpu, lib, "liquidResolveOptics" );

		pBuildCutCellGhost = makePipe( gpu, lib, "apicBuildCutCellGhostFluidSystem" );
		pMgCoarsenFaces = makePipe( gpu, lib, "apicMgpcgCoarsenFaces" );
		pMgCoarsenDiag = makePipe( gpu, lib, "apicMgpcgCoarsenDiag" );
		pMgSmoothRb = makePipe( gpu, lib, "apicMgpcgSmoothRbSram" );
		pMgSmoothRbColor = makePipe( gpu, lib, "apicMgpcgSmoothRbColor" );
		pMgRestrict = makePipe( gpu, lib, "apicMgpcgRestrict" );
		pMgProlongate = makePipe( gpu, lib, "apicMgpcgProlongate" );
		pMgApplyAAndDot = makePipe( gpu, lib, "apicMgpcgApplyAAndDot" );
		pMgDotPairs = makePipe( gpu, lib, "apicMgpcgDotPairs" );
		pMgReduceScalars = makePipe( gpu, lib, "apicMgpcgReduceScalars" );
		pMgPcgVectors = makePipe( gpu, lib, "apicMgpcgPcgVectors" );
		pJacobiRef = makePipe( gpu, lib, "apicJacobiStepReference" );
		pProjectCutCellCav = makePipe( gpu, lib, "apicProjectCutCellCavitation" );
		pSpawnSecondary = makePipe( gpu, lib, "apicSpawnIhmsenSecondary" );
		pStepSecondary = makePipe( gpu, lib, "apicStepSecondaryParticles" );
		pEmitDeposits = makePipe( gpu, lib, "apicEmitDropletDeposits" );
		pResetSecLive = makePipe( gpu, lib, "apicResetSecondaryLiveCounts" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const auto w = apicWorkspace( cfg );

		const size_t largest = std::max(
			{ w.massVelocity, w.propertiesThickness, w.velocityDepthA, w.volumeDepthB, w.adhesionNormal,
			  w.dragTransmission, w.smooth, cfg.maxParticles * sizeof( ApicLiquidParticle ),
			  cfg.maxColliders * sizeof( ApicColliderGpu ), cfg.maxColliders * sizeof( ApicRigidFeedbackGpu ),
			  cfg.maxPhases * sizeof( ApicLiquidPhaseGpu ) } );
		require( largest <= gpu.maxBufferLength, "APIC buffer exceeds the device limit" );
		require( uint64_t( cfg.gridDimX ) * cfg.gridDimY * cfg.gridDimZ <= ( uint64_t( 1 ) << 30 ),
				 "Grid address exceeds Metal index width" );
		bufParticles = [gpu newBufferWithLength:cfg.maxParticles * sizeof( ApicLiquidParticle ) options:shrd];
		bufGridMassMom = [gpu newBufferWithLength:w.massVelocity options:priv];
		bufGridVelPrev = [gpu newBufferWithLength:w.velocityDepthA options:shrd];
		bufGridPressProps = [gpu newBufferWithLength:w.propertiesThickness options:priv];
		bufVolume = [gpu newBufferWithLength:w.volumeDepthB options:shrd];
		bufAdhesion = [gpu newBufferWithLength:w.adhesionNormal options:shrd];
		bufDrag = [gpu newBufferWithLength:w.dragTransmission options:shrd];
		bufGridColorSmooth = [gpu newBufferWithLength:w.smooth options:priv];
		bufPhases = [gpu newBufferWithLength:cfg.maxPhases * sizeof( ApicLiquidPhaseGpu ) options:shrd];
		bufColliders = [gpu newBufferWithLength:cfg.maxColliders * sizeof( ApicColliderGpu ) options:shrd];
		bufFeedback = [gpu newBufferWithLength:cfg.maxColliders * sizeof( ApicRigidFeedbackGpu ) options:shrd];
		// A step finishes before the depth pass. Intermediates are valid
		// through G2P, screen results through the start of the next step.

		bufThickAtomic = bufGridPressProps;
		bufDepthA = bufGridVelPrev;
		bufDepthB = bufVolume;
		bufNormalThick = bufAdhesion;
		bufTransDepth = bufDrag;
		require( bufParticles && bufGridMassMom && bufGridVelPrev && bufGridPressProps && bufGridColorSmooth &&
					 bufPhases && bufColliders && bufFeedback && bufThickAtomic && bufDepthA && bufDepthB &&
					 bufNormalThick && bufTransDepth,
				 "ApicFlipLiquid buffer allocation failed" );

		// Allocate Frontier MGPCG hierarchy & secondary/species buffers cleanly outside the 7 core buffers.
		activeMgLevels = 0u;
		uint32_t lvX = cfg.gridDimX, lvY = cfg.gridDimY, lvZ = cfg.gridDimZ;
		const uint32_t wantLevels = std::clamp( cfg.mgpcgLevels, 2u, 4u );
		for ( uint32_t lv = 0u; lv < wantLevels; ++lv ) {
			auto& L = mgLevels[lv];
			L.dimX = lvX;
			L.dimY = lvY;
			L.dimZ = lvZ;
			const size_t lvNodes = size_t( lvX ) * size_t( lvY ) * size_t( lvZ );
			const MTLResourceOptions mode = ( lv == 0u ) ? shrd : priv;
			L.bufStencil = [gpu newBufferWithLength:lvNodes * sizeof( ApicVec4 ) options:mode];
			L.bufX = [gpu newBufferWithLength:lvNodes * sizeof( float ) options:mode];
			L.bufXAlt = [gpu newBufferWithLength:lvNodes * sizeof( float ) options:mode];
			L.bufB = [gpu newBufferWithLength:lvNodes * sizeof( float ) options:mode];
			L.bufR = ( lv == 0u ) ? [gpu newBufferWithLength:lvNodes * sizeof( float ) options:priv] : nil;
			require( L.bufStencil && L.bufX && L.bufXAlt && L.bufB && ( lv != 0u || L.bufR ),
					 "ApicFlipLiquid MGPCG hierarchy allocation failed" );
			activeMgLevels = lv + 1u;
			if ( lvX <= 4u && lvY <= 4u && lvZ <= 4u )
				break;
			lvX = std::max( 1u, ( lvX + 1u ) >> 1u );
			lvY = std::max( 1u, ( lvY + 1u ) >> 1u );
			lvZ = std::max( 1u, ( lvZ + 1u ) >> 1u );
		}
		const size_t l0Nodes = size_t( cfg.gridDimX ) * size_t( cfg.gridDimY ) * size_t( cfg.gridDimZ );
		const size_t l0Blocks = ( l0Nodes + 255u ) / 256u;
		bufMgZ = [gpu newBufferWithLength:l0Nodes * sizeof( float ) options:priv];
		bufMgD = [gpu newBufferWithLength:l0Nodes * sizeof( float ) options:priv];
		bufMgQ = [gpu newBufferWithLength:l0Nodes * sizeof( float ) options:priv];
		bufSurfJump = [gpu newBufferWithLength:l0Nodes * sizeof( float ) options:priv];
		bufPartialDq = [gpu newBufferWithLength:l0Blocks * sizeof( float ) options:priv];
		bufPartialPairs = [gpu newBufferWithLength:l0Blocks * sizeof( ApicVec2 ) options:priv];
		bufPcgScalars = [gpu newBufferWithLength:sizeof( ApicPcgScalarsGpu ) options:shrd];

		const size_t secCap = std::max<size_t>( 1u, cfg.maxSecondaryParticles );
		const size_t evCap = std::max<size_t>( 1u, cfg.maxDepositEventsPerStep );
		bufSecondary = [gpu newBufferWithLength:secCap * sizeof( ApicSecondaryParticle ) options:shrd];
		bufSecondaryCounters = [gpu newBufferWithLength:sizeof( ApicSecondaryCountersGpu ) options:shrd];
		bufDepositEvents = [gpu newBufferWithLength:evCap * sizeof( ApicSurfaceDepositEventGpu ) options:shrd];
		bufCollapseImpulses =
			[gpu newBufferWithLength:evCap * sizeof( ApicPressureImpulseEventGpu ) options:shrd];
		bufSpecies =
			[gpu newBufferWithLength:size_t( cfg.maxPhases ) * sizeof( ApicLiquidSpeciesGpu ) options:shrd];
		require( bufMgZ && bufMgD && bufMgQ && bufSurfJump && bufPartialDq && bufPartialPairs &&
					 bufPcgScalars && bufSecondary && bufSecondaryCounters && bufDepositEvents &&
					 bufCollapseImpulses && bufSpecies,
				 "ApicFlipLiquid Frontier extension buffer allocation failed" );

		std::memset( mgLevels[0].bufX.contents, 0, l0Nodes * sizeof( float ) );
		std::memset( mgLevels[0].bufXAlt.contents, 0, l0Nodes * sizeof( float ) );
		pressureClampedValid = false;
		std::memset( bufSecondaryCounters.contents, 0, sizeof( ApicSecondaryCountersGpu ) );
		std::memset( bufPcgScalars.contents, 0, sizeof( ApicPcgScalarsGpu ) );
		// Populate default species table (FreshWater, MotorOil, PineResin/Honey-analog, MudSilt).
		const std::array<ApicLiquidSpeciesGpu, 4> defaultSpecies = {
			engine::physics::thermo::makeBuiltinLiquidSpecies(
				engine::physics::thermo::kLiquidSpeciesFreshWater ),
			engine::physics::thermo::makeBuiltinLiquidSpecies(
				engine::physics::thermo::kLiquidSpeciesCrudeMotorOil ),
			engine::physics::thermo::makeBuiltinLiquidSpecies(
				engine::physics::thermo::kLiquidSpeciesPineResinSap ),
			engine::physics::thermo::makeBuiltinLiquidSpecies(
				engine::physics::thermo::kLiquidSpeciesMudSiltSlurry ),
		};
		const uint32_t defCount = std::min<uint32_t>( cfg.maxPhases, 4u );
		std::memcpy( bufSpecies.contents, defaultSpecies.data(), defCount * sizeof( ApicLiquidSpeciesGpu ) );
		loadedSpecies = defCount;
	}

	void uploadLiquidSpecies( std::span<const ApicLiquidSpeciesGpu> species ) {
		checkIdle();
		require( !species.empty() && species.size() <= cfg.maxPhases,
				 "APIC liquid species batch exceeds phase capacity" );
		std::memcpy( bufSpecies.contents, species.data(), species.size() * sizeof( ApicLiquidSpeciesGpu ) );
		loadedSpecies = uint32_t( species.size() );
	}

	void resetSecondaryAndEvents() {
		checkIdle();
		std::memset( bufSecondaryCounters.contents, 0, sizeof( ApicSecondaryCountersGpu ) );
	}

	[[nodiscard]] ApicSecondaryCountersGpu readSecondaryCounters() const noexcept {
		ApicSecondaryCountersGpu out{};
		if ( bufSecondaryCounters )
			std::memcpy( &out, bufSecondaryCounters.contents, sizeof( out ) );
		return out;
	}

	[[nodiscard]] ApicPcgScalarsGpu readPcgScalars() const noexcept {
		ApicPcgScalarsGpu out{};
		if ( bufPcgScalars )
			std::memcpy( &out, bufPcgScalars.contents, sizeof( out ) );
		return out;
	}

	void encodeMgpcgCoarsen( id<MTLComputeCommandEncoder> enc, const ApicMgpcgParams& baseMp ) const {
		const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
		for ( uint32_t lv = 1u; lv < activeMgLevels; ++lv ) {
			const auto& fine = mgLevels[lv - 1u];
			const auto& coarse = mgLevels[lv];
			ApicMgpcgParams mp = baseMp;
			mp.dimX = coarse.dimX;
			mp.dimY = coarse.dimY;
			mp.dimZ = coarse.dimZ;
			mp.fineDimX = fine.dimX;
			mp.fineDimY = fine.dimY;
			mp.fineDimZ = fine.dimZ;
			mp.levelIndex = lv;
			const MTLSize coarseGrid = MTLSizeMake( coarse.dimX, coarse.dimY, coarse.dimZ );

			[enc setComputePipelineState:pMgCoarsenFaces];
			[enc setBuffer:fine.bufStencil offset:0 atIndex:0];
			[enc setBuffer:coarse.bufStencil offset:0 atIndex:1];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:2];
			[enc dispatchThreads:coarseGrid threadsPerThreadgroup:tg3d];

			[enc setComputePipelineState:pMgCoarsenDiag];
			[enc setBuffer:coarse.bufStencil offset:0 atIndex:0];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:1];
			[enc dispatchThreads:coarseGrid threadsPerThreadgroup:tg3d];
		}
	}

	// Exact SPD recursive multigrid cycle (W-cycle with gamma=2 eliminates the 2x coarse
	// stiffness factor of piecewise-constant Galerkin coarsening while staying strictly M = M^T > 0).
	// Multi-tile levels (> 8^3) use globally synchronized Red/Black color passes so zero tile-halo
	// asymmetry leaks into PCG; single-tile coarse levels (<= 8^3) run purely in threadgroup SRAM.
	void encodeMgpcgCycle( id<MTLComputeCommandEncoder> enc, const ApicMgpcgParams& baseMp, uint32_t lv,
						   uint32_t gamma ) const {
		const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
		const auto& cur = mgLevels[lv];
		id<MTLBuffer> curRhs = ( lv == 0u ) ? cur.bufR : cur.bufB;
		id<MTLBuffer> curVec = ( lv == 0u ) ? bufMgZ : cur.bufX;
		const bool singleTile = ( cur.dimX <= 8u && cur.dimY <= 8u && cur.dimZ <= 8u );
		const MTLSize levelGrid = MTLSizeMake( cur.dimX, cur.dimY, cur.dimZ );

		auto dispatchColorSweeps = [&]( uint32_t sweeps, bool reverseOrder ) {
			ApicMgpcgParams smMp = baseMp;
			smMp.dimX = cur.dimX;
			smMp.dimY = cur.dimY;
			smMp.dimZ = cur.dimZ;
			smMp.levelIndex = lv;
			smMp.smootherSweeps = 1u;
			smMp.omega = 1.f;
			[enc setComputePipelineState:pMgSmoothRbColor];
			[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
			[enc setBuffer:curRhs offset:0 atIndex:1];
			[enc setBuffer:curVec offset:0 atIndex:2];
			for ( uint32_t sw = 0u; sw < sweeps; ++sw ) {
				smMp.reverseParity = reverseOrder ? 1u : 0u;
				[enc setBytes:&smMp length:sizeof( smMp ) atIndex:3];
				[enc dispatchThreads:levelGrid threadsPerThreadgroup:tg3d];

				smMp.reverseParity = reverseOrder ? 0u : 1u;
				[enc setBytes:&smMp length:sizeof( smMp ) atIndex:3];
				[enc dispatchThreads:levelGrid threadsPerThreadgroup:tg3d];
			}
		};

		// Coarsest level: symmetric forward + backward RB-GS direct-like solve.
		if ( lv + 1u >= activeMgLevels ) {
			if ( singleTile ) {
				ApicMgpcgParams cMp = baseMp;
				cMp.dimX = cur.dimX;
				cMp.dimY = cur.dimY;
				cMp.dimZ = cur.dimZ;
				cMp.levelIndex = lv;
				cMp.smootherSweeps = 16u;
				cMp.omega = 1.f;

				cMp.reverseParity = 0u;
				[enc setComputePipelineState:pMgSmoothRb];
				[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
				[enc setBuffer:curRhs offset:0 atIndex:1];
				[enc setBuffer:curVec offset:0 atIndex:2];
				[enc setBuffer:cur.bufXAlt offset:0 atIndex:3];
				[enc setBytes:&cMp length:sizeof( cMp ) atIndex:4];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:tg3d];

				cMp.reverseParity = 1u;
				[enc setComputePipelineState:pMgSmoothRb];
				[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
				[enc setBuffer:curRhs offset:0 atIndex:1];
				[enc setBuffer:cur.bufXAlt offset:0 atIndex:2];
				[enc setBuffer:curVec offset:0 atIndex:3];
				[enc setBytes:&cMp length:sizeof( cMp ) atIndex:4];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:tg3d];
			} else {
				dispatchColorSweeps( 12u, false );
				dispatchColorSweeps( 12u, true );
			}
			return;
		}

		const auto& nxt = mgLevels[lv + 1u];
		id<MTLBuffer> curWork = curVec;

		// 1. Pre-smooth (forward Red -> Black).
		if ( singleTile ) {
			ApicMgpcgParams smMp = baseMp;
			smMp.dimX = cur.dimX;
			smMp.dimY = cur.dimY;
			smMp.dimZ = cur.dimZ;
			smMp.levelIndex = lv;
			smMp.smootherSweeps = 2u;
			smMp.reverseParity = 0u;
			smMp.omega = 1.f;
			[enc setComputePipelineState:pMgSmoothRb];
			[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
			[enc setBuffer:curRhs offset:0 atIndex:1];
			[enc setBuffer:curVec offset:0 atIndex:2];
			[enc setBuffer:cur.bufXAlt offset:0 atIndex:3];
			[enc setBytes:&smMp length:sizeof( smMp ) atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:tg3d];
			curWork = cur.bufXAlt;
		} else {
			dispatchColorSweeps( 2u, false );
		}

		// 2. Restrict residual r = b - A * x onto nxt.bufB and zero nxt.bufX.
		{
			ApicMgpcgParams rMp = baseMp;
			rMp.dimX = nxt.dimX;
			rMp.dimY = nxt.dimY;
			rMp.dimZ = nxt.dimZ;
			rMp.fineDimX = cur.dimX;
			rMp.fineDimY = cur.dimY;
			rMp.fineDimZ = cur.dimZ;
			rMp.levelIndex = lv + 1u;
			[enc setComputePipelineState:pMgRestrict];
			[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
			[enc setBuffer:curRhs offset:0 atIndex:1];
			[enc setBuffer:curWork offset:0 atIndex:2];
			[enc setBuffer:nxt.bufB offset:0 atIndex:3];
			[enc setBuffer:nxt.bufX offset:0 atIndex:4];
			[enc setBytes:&rMp length:sizeof( rMp ) atIndex:5];
			[enc dispatchThreads:MTLSizeMake( nxt.dimX, nxt.dimY, nxt.dimZ ) threadsPerThreadgroup:tg3d];
		}

		// 3. Recursive coarse solve (gamma=2 W-cycle on intermediate levels; 1 call on coarsest direct solve).
		const uint32_t coarseCalls = ( lv + 2u < activeMgLevels ) ? gamma : 1u;
		for ( uint32_t rep = 0u; rep < coarseCalls; ++rep ) {
			encodeMgpcgCycle( enc, baseMp, lv + 1u, gamma );
		}

		// 4. Prolongate coarse correction onto curWork.
		{
			ApicMgpcgParams pMp = baseMp;
			pMp.dimX = nxt.dimX;
			pMp.dimY = nxt.dimY;
			pMp.dimZ = nxt.dimZ;
			pMp.fineDimX = cur.dimX;
			pMp.fineDimY = cur.dimY;
			pMp.fineDimZ = cur.dimZ;
			pMp.levelIndex = lv;
			[enc setComputePipelineState:pMgProlongate];
			[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
			[enc setBuffer:nxt.bufX offset:0 atIndex:1];
			[enc setBuffer:curWork offset:0 atIndex:2];
			[enc setBytes:&pMp length:sizeof( pMp ) atIndex:3];
			[enc dispatchThreads:levelGrid threadsPerThreadgroup:tg3d];
		}

		// 5. Post-smooth (exact adjoint reverse Black -> Red, landing back in curVec).
		if ( singleTile ) {
			ApicMgpcgParams smMp = baseMp;
			smMp.dimX = cur.dimX;
			smMp.dimY = cur.dimY;
			smMp.dimZ = cur.dimZ;
			smMp.levelIndex = lv;
			smMp.smootherSweeps = 2u;
			smMp.reverseParity = 1u;
			smMp.omega = 1.f;
			[enc setComputePipelineState:pMgSmoothRb];
			[enc setBuffer:cur.bufStencil offset:0 atIndex:0];
			[enc setBuffer:curRhs offset:0 atIndex:1];
			[enc setBuffer:curWork offset:0 atIndex:2];
			[enc setBuffer:curVec offset:0 atIndex:3];
			[enc setBytes:&smMp length:sizeof( smMp ) atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:tg3d];
		} else {
			dispatchColorSweeps( 2u, true );
		}
	}

	void encodeMgpcgVCycle( id<MTLComputeCommandEncoder> enc, const ApicMgpcgParams& baseMp ) const {
		// Zero Level-0 preconditioner output bufMgZ.
		{
			ApicMgpcgParams mp = baseMp;
			mp.pcgMode = 3u;
			const uint32_t l0Total = mgLevels[0].dimX * mgLevels[0].dimY * mgLevels[0].dimZ;
			[enc setComputePipelineState:pMgPcgVectors];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:1];
			[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:2];
			[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:3];
			[enc setBuffer:bufMgZ offset:0 atIndex:4];
			[enc setBuffer:bufMgD offset:0 atIndex:5];
			[enc setBuffer:bufMgQ offset:0 atIndex:6];
			[enc setBuffer:bufPcgScalars offset:0 atIndex:7];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:8];
			[enc dispatchThreads:MTLSizeMake( l0Total, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
		encodeMgpcgCycle( enc, baseMp, 0u, 2u );
	}

	void encodeMgpcgSolve( id<MTLComputeCommandEncoder> enc, const ApicMgpcgParams& baseMp,
						   uint32_t pcgIters ) const {
		encodeMgpcgCoarsen( enc, baseMp );

		const uint32_t l0Total = mgLevels[0].dimX * mgLevels[0].dimY * mgLevels[0].dimZ;
		const uint32_t l0Blocks = ( l0Total + 255u ) / 256u;
		ApicMgpcgParams mp = baseMp;
		mp.dimX = mgLevels[0].dimX;
		mp.dimY = mgLevels[0].dimY;
		mp.dimZ = mgLevels[0].dimZ;
		mp.totalBlocks = l0Blocks;
		ApicMgpcgParams redMp = mp;
		redMp.omega = -std::max( 0.f, cfg.mgpcgTolerance );

		// Init PCG: x = 0, r = b, z = 0, d = 0, scalars.rhsNormSq = ||b||^2.
		mp.pcgMode = 0u;
		redMp.pcgMode = 0u;
		[enc setComputePipelineState:pMgPcgVectors];
		[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
		[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:1];
		[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:2];
		[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:3];
		[enc setBuffer:bufMgZ offset:0 atIndex:4];
		[enc setBuffer:bufMgD offset:0 atIndex:5];
		[enc setBuffer:bufMgQ offset:0 atIndex:6];
		[enc setBuffer:bufPcgScalars offset:0 atIndex:7];
		[enc setBytes:&mp length:sizeof( mp ) atIndex:8];
		[enc dispatchThreads:MTLSizeMake( l0Total, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		[enc setComputePipelineState:pMgDotPairs];
		[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
		[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:1];
		[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:2];
		[enc setBuffer:bufPartialPairs offset:0 atIndex:3];
		[enc setBytes:&mp length:sizeof( mp ) atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( l0Blocks, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		[enc setComputePipelineState:pMgReduceScalars];
		[enc setBuffer:bufPartialDq offset:0 atIndex:0];
		[enc setBuffer:bufPartialPairs offset:0 atIndex:1];
		[enc setBuffer:bufPcgScalars offset:0 atIndex:2];
		[enc setBytes:&redMp length:sizeof( redMp ) atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		for ( uint32_t iter = 0u; iter < pcgIters; ++iter ) {
			// 1. Precondition z = M^-1 r via symmetric V-cycle.
			encodeMgpcgVCycle( enc, mp );

			// 2. Compute (r.z, r.r) and beta.
			mp.pcgMode = 1u;
			redMp.pcgMode = 1u;
			[enc setComputePipelineState:pMgDotPairs];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:1];
			[enc setBuffer:bufMgZ offset:0 atIndex:2];
			[enc setBuffer:bufPartialPairs offset:0 atIndex:3];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( l0Blocks, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

			[enc setComputePipelineState:pMgReduceScalars];
			[enc setBuffer:bufPartialDq offset:0 atIndex:0];
			[enc setBuffer:bufPartialPairs offset:0 atIndex:1];
			[enc setBuffer:bufPcgScalars offset:0 atIndex:2];
			[enc setBytes:&redMp length:sizeof( redMp ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

			// 3. Update search direction d = z + beta * d.
			[enc setComputePipelineState:pMgPcgVectors];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:1];
			[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:2];
			[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:3];
			[enc setBuffer:bufMgZ offset:0 atIndex:4];
			[enc setBuffer:bufMgD offset:0 atIndex:5];
			[enc setBuffer:bufMgQ offset:0 atIndex:6];
			[enc setBuffer:bufPcgScalars offset:0 atIndex:7];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:8];
			[enc dispatchThreads:MTLSizeMake( l0Total, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

			// 4. Matrix-free q = A*d and dot(d, q).
			mp.pcgMode = 2u;
			redMp.pcgMode = 2u;
			[enc setComputePipelineState:pMgApplyAAndDot];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:bufMgD offset:0 atIndex:1];
			[enc setBuffer:bufMgQ offset:0 atIndex:2];
			[enc setBuffer:bufPartialDq offset:0 atIndex:3];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:4];
			[enc dispatchThreadgroups:MTLSizeMake( l0Blocks, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

			[enc setComputePipelineState:pMgReduceScalars];
			[enc setBuffer:bufPartialDq offset:0 atIndex:0];
			[enc setBuffer:bufPartialPairs offset:0 atIndex:1];
			[enc setBuffer:bufPcgScalars offset:0 atIndex:2];
			[enc setBytes:&redMp length:sizeof( redMp ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

			// 5. Update x += alpha * d, r -= alpha * q.
			[enc setComputePipelineState:pMgPcgVectors];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:1];
			[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:2];
			[enc setBuffer:mgLevels[0].bufR offset:0 atIndex:3];
			[enc setBuffer:bufMgZ offset:0 atIndex:4];
			[enc setBuffer:bufMgD offset:0 atIndex:5];
			[enc setBuffer:bufMgQ offset:0 atIndex:6];
			[enc setBuffer:bufPcgScalars offset:0 atIndex:7];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:8];
			[enc dispatchThreads:MTLSizeMake( l0Total, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
	}

	double buildCutCellGhostSystem( const ApicSimParams& g, const ApicMgpcgParams& mp ) {
		validateTransfer( g );
		pressureClampedValid = false;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const size_t l0Bytes = size_t( mgLevels[0].dimX ) * size_t( mgLevels[0].dimY ) *
							   size_t( mgLevels[0].dimZ ) * sizeof( float );
		if ( l0Bytes > 0u ) {
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			[blit fillBuffer:mgLevels[0].bufXAlt range:NSMakeRange( 0u, l0Bytes ) value:0];
			[blit endEncoding];
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeForces( enc, g );
			const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
			const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
			if ( g.enableSurfaceTension == 0u ) {
				[enc setComputePipelineState:pSmoothColor];
				[enc setBuffer:bufGridVelPrev offset:0 atIndex:0];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
				[enc setBytes:&g length:sizeof( g ) atIndex:2];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
			}
			[enc setComputePipelineState:pBuildCutCellGhost];
			[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
			[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
			[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
			[enc setBuffer:bufVolume offset:0 atIndex:3];
			[enc setBuffer:bufColliders offset:0 atIndex:4];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:5];
			[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:6];
			[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:7];
			[enc setBuffer:bufSurfJump offset:0 atIndex:8];
			[enc setBytes:&g length:sizeof( g ) atIndex:9];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:10];
			[enc setBuffer:bufAdhesion offset:0 atIndex:11];
			[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		inFlight = cmd;
		return elapsed( cmd );
	}

	double solvePressureMgpcgOnCurrentSystem( const ApicMgpcgParams& baseMp, uint32_t pcgIters ) {
		pressureClampedValid = false;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeMgpcgSolve( enc, baseMp, pcgIters );
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		inFlight = cmd;
		return elapsed( cmd );
	}

	double runJacobiReferenceOnCurrentSystem( uint32_t jacobiIters, float omega = 2.f / 3.f ) {
		checkIdle();
		pressureClampedValid = false;
		const size_t l0Nodes = size_t( mgLevels[0].dimX ) * mgLevels[0].dimY * mgLevels[0].dimZ;
		std::memset( mgLevels[0].bufX.contents, 0, l0Nodes * sizeof( float ) );
		std::memset( mgLevels[0].bufXAlt.contents, 0, l0Nodes * sizeof( float ) );

		ApicMgpcgParams mp{};
		mp.dimX = mgLevels[0].dimX;
		mp.dimY = mgLevels[0].dimY;
		mp.dimZ = mgLevels[0].dimZ;
		mp.omega = omega;

		id<MTLBuffer> src = mgLevels[0].bufX;
		id<MTLBuffer> dst = mgLevels[0].bufXAlt;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			const MTLSize gridSize = MTLSizeMake( mp.dimX, mp.dimY, mp.dimZ );
			const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
			[enc setComputePipelineState:pJacobiRef];
			[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:0];
			[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:1];
			[enc setBytes:&mp length:sizeof( mp ) atIndex:4];
			for ( uint32_t it = 0u; it < jacobiIters; ++it ) {
				[enc setBuffer:src offset:0 atIndex:2];
				[enc setBuffer:dst offset:0 atIndex:3];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
				std::swap( src, dst );
			}
		} );
		if ( src != mgLevels[0].bufX ) {
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			[blit copyFromBuffer:src
					 sourceOffset:0
						 toBuffer:mgLevels[0].bufX
				destinationOffset:0
							 size:l0Nodes * sizeof( float )];
			[blit endEncoding];
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		inFlight = cmd;
		return elapsed( cmd );
	}

	// Independent exact FP64 host L2 residual oracle ||b - A*x||_2 / ||b||_2 on Level 0.
	[[nodiscard]] double computeRelativeResidualHost() const noexcept {
		const uint32_t dx = mgLevels[0].dimX;
		const uint32_t dy = mgLevels[0].dimY;
		const uint32_t dz = mgLevels[0].dimZ;
		const auto* st = static_cast<const ApicVec4*>( mgLevels[0].bufStencil.contents );
		const auto* b = static_cast<const float*>( mgLevels[0].bufB.contents );
		const auto* x = static_cast<const float*>( mgLevels[0].bufX.contents );
		const uint32_t xy = dx * dy;
		double resSq = 0.0;
		double rhsSq = 0.0;
		for ( uint32_t z = 0u; z < dz; ++z ) {
			for ( uint32_t y = 0u; y < dy; ++y ) {
				const uint32_t row = ( z * dy + y ) * dx;
				for ( uint32_t ix = 0u; ix < dx; ++ix ) {
					const uint32_t idx = row + ix;
					const ApicVec4 s = st[idx];
					if ( s.w <= 1.e-7f )
						continue;
					double ax = double( s.w ) * double( x[idx] );
					if ( ix + 1u < dx )
						ax -= double( s.x ) * double( x[idx + 1u] );
					if ( ix > 0u )
						ax -= double( st[idx - 1u].x ) * double( x[idx - 1u] );
					if ( y + 1u < dy )
						ax -= double( s.y ) * double( x[idx + dx] );
					if ( y > 0u )
						ax -= double( st[idx - dx].y ) * double( x[idx - dx] );
					if ( z + 1u < dz )
						ax -= double( s.z ) * double( x[idx + xy] );
					if ( z > 0u )
						ax -= double( st[idx - xy].z ) * double( x[idx - xy] );
					const double bi = double( b[idx] );
					const double ri = bi - ax;
					resSq += ri * ri;
					rhsSq += bi * bi;
				}
			}
		}
		return rhsSq > 1.e-30 ? std::sqrt( resSq / rhsSq ) : 0.0;
	}

	// Non-blocking Frontier MGPCG + Cut-Cell + Cavitation + Secondary step into caller's command buffer.
	void encodeStepMgpcg( id<MTLCommandBuffer> cmd, const ApicSimParams& g, const ApicMgpcgParams& mp,
						  const ApicSecondaryParams& sp, uint32_t pcgIters, bool runSecondary = true,
						  bool emitDeposits = true ) {
		validateTransfer( g );
		require( cmd != nil, "APIC MGPCG command buffer unavailable" );
		const bool ranPressure = ( g.enablePressure > 0u && pcgIters > 0u );
		if ( !ranPressure ) {
			pressureClampedValid = false;
			const size_t l0Bytes = size_t( mgLevels[0].dimX ) * size_t( mgLevels[0].dimY ) *
								   size_t( mgLevels[0].dimZ ) * sizeof( float );
			if ( l0Bytes > 0u ) {
				id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
				[blit fillBuffer:mgLevels[0].bufXAlt range:NSMakeRange( 0u, l0Bytes ) value:0];
				[blit endEncoding];
			}
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeForces( enc, g );
			const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
			const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );

			if ( ranPressure ) {
				if ( g.enableSurfaceTension == 0u ) {
					[enc setComputePipelineState:pSmoothColor];
					[enc setBuffer:bufGridVelPrev offset:0 atIndex:0];
					[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
					[enc setBytes:&g length:sizeof( g ) atIndex:2];
					[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
				}
				[enc setComputePipelineState:pBuildCutCellGhost];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
				[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
				[enc setBuffer:bufVolume offset:0 atIndex:3];
				[enc setBuffer:bufColliders offset:0 atIndex:4];
				[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:5];
				[enc setBuffer:mgLevels[0].bufB offset:0 atIndex:6];
				[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:7];
				[enc setBuffer:bufSurfJump offset:0 atIndex:8];
				[enc setBytes:&g length:sizeof( g ) atIndex:9];
				[enc setBytes:&mp length:sizeof( mp ) atIndex:10];
				[enc setBuffer:bufAdhesion offset:0 atIndex:11];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];

				encodeMgpcgSolve( enc, mp, pcgIters );

				[enc setComputePipelineState:pProjectCutCellCav];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
				[enc setBuffer:mgLevels[0].bufX offset:0 atIndex:1];
				[enc setBuffer:mgLevels[0].bufStencil offset:0 atIndex:2];
				[enc setBuffer:bufSurfJump offset:0 atIndex:3];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:4];
				[enc setBuffer:bufVolume offset:0 atIndex:5];
				[enc setBuffer:bufColliders offset:0 atIndex:6];
				[enc setBuffer:bufFeedback offset:0 atIndex:7];
				[enc setBuffer:bufSecondary offset:0 atIndex:8];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:9];
				[enc setBytes:&g length:sizeof( g ) atIndex:10];
				[enc setBytes:&mp length:sizeof( mp ) atIndex:11];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:12];
				[enc setBuffer:mgLevels[0].bufXAlt offset:0 atIndex:13];
				[enc setBuffer:bufAdhesion offset:0 atIndex:14];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
				pressureClampedValid = true;
			}

			if ( runSecondary && sp.maxSecondary > 0u ) {
				ApicSimParams gSec = g;
				gSec.enablePressure = ranPressure ? 1u : 0u;

				[enc setComputePipelineState:pSpawnSecondary];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
				[enc setBuffer:bufVolume offset:0 atIndex:2];
				[enc setBuffer:bufSecondary offset:0 atIndex:3];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:4];
				[enc setBytes:&g length:sizeof( g ) atIndex:5];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:6];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];

				[enc setComputePipelineState:pResetSecLive];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:0];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

				[enc setComputePipelineState:pStepSecondary];
				[enc setBuffer:bufSecondary offset:0 atIndex:0];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:1];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:2];
				[enc setBuffer:mgLevels[0].bufXAlt offset:0 atIndex:3];
				[enc setBuffer:bufVolume offset:0 atIndex:4];
				[enc setBuffer:bufColliders offset:0 atIndex:5];
				[enc setBuffer:bufDepositEvents offset:0 atIndex:6];
				[enc setBuffer:bufCollapseImpulses offset:0 atIndex:7];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:8];
				[enc setBytes:&gSec length:sizeof( gSec ) atIndex:9];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:10];
				[enc dispatchThreads:MTLSizeMake( sp.maxSecondary, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}

			if ( g.particleCount > 0u ) {
				ApicSimParams g2pG = g;
				g2pG.parity = ranPressure ? 1u : 0u;
				[enc setComputePipelineState:pG2P];
				[enc setBuffer:bufParticles offset:0 atIndex:0];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:1];
				[enc setBuffer:bufGridVelPrev offset:0 atIndex:2];
				[enc setBuffer:bufColliders offset:0 atIndex:3];
				[enc setBytes:&g2pG length:sizeof( g2pG ) atIndex:4];
				[enc setBuffer:bufAdhesion offset:0 atIndex:5];
				[enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

				if ( emitDeposits && sp.maxDepositEvents > 0u ) {
					[enc setComputePipelineState:pEmitDeposits];
					[enc setBuffer:bufParticles offset:0 atIndex:0];
					[enc setBuffer:bufColliders offset:0 atIndex:1];
					[enc setBuffer:bufSpecies offset:0 atIndex:2];
					[enc setBuffer:bufDepositEvents offset:0 atIndex:3];
					[enc setBuffer:bufSecondaryCounters offset:0 atIndex:4];
					[enc setBytes:&g length:sizeof( g ) atIndex:5];
					[enc setBytes:&sp length:sizeof( sp ) atIndex:6];
					[enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 )
						threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				}
			}
		} );
		inFlight = cmd;
	}

	id<MTLCommandBuffer> stepMgpcgAsync( const ApicSimParams& g, const ApicMgpcgParams& mp,
										 const ApicSecondaryParams& sp, uint32_t pcgIters,
										 bool runSecondary = true, bool emitDeposits = true ) {
		validateTransfer( g );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeStepMgpcg( cmd, g, mp, sp, pcgIters, runSecondary, emitDeposits );
		[cmd commit];
		return cmd;
	}

	double stepMgpcg( const ApicSimParams& g, const ApicMgpcgParams& mp, const ApicSecondaryParams& sp,
					  uint32_t pcgIters, bool runSecondary = true, bool emitDeposits = true ) {
		auto cmd = stepMgpcgAsync( g, mp, sp, pcgIters, runSecondary, emitDeposits );
		[cmd waitUntilCompleted];
		return elapsed( cmd );
	}

	double stepSecondaryAndDeposits( const ApicSimParams& g, const ApicSecondaryParams& sp, bool doSpawn = true,
									 bool doStep = true, bool doEmitPrimaryDeposits = false ) {
		const bool useClampedPressure = ( g.enablePressure > 0u && pressureClampedValid );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( doStep && sp.maxSecondary > 0u && !useClampedPressure ) {
			const size_t l0Bytes = size_t( mgLevels[0].dimX ) * size_t( mgLevels[0].dimY ) *
								   size_t( mgLevels[0].dimZ ) * sizeof( float );
			if ( l0Bytes > 0u ) {
				id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
				[blit fillBuffer:mgLevels[0].bufXAlt range:NSMakeRange( 0u, l0Bytes ) value:0];
				[blit endEncoding];
			}
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
			const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
			if ( doSpawn && sp.maxSecondary > 0u ) {
				[enc setComputePipelineState:pSpawnSecondary];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
				[enc setBuffer:bufVolume offset:0 atIndex:2];
				[enc setBuffer:bufSecondary offset:0 atIndex:3];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:4];
				[enc setBytes:&g length:sizeof( g ) atIndex:5];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:6];
				[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
			}
			if ( doStep && sp.maxSecondary > 0u ) {
				ApicSimParams gSec = g;
				gSec.enablePressure = useClampedPressure ? 1u : 0u;

				[enc setComputePipelineState:pResetSecLive];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:0];
				[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

				[enc setComputePipelineState:pStepSecondary];
				[enc setBuffer:bufSecondary offset:0 atIndex:0];
				[enc setBuffer:bufGridMassMom offset:0 atIndex:1];
				[enc setBuffer:bufGridColorSmooth offset:0 atIndex:2];
				[enc setBuffer:mgLevels[0].bufXAlt offset:0 atIndex:3];
				[enc setBuffer:bufVolume offset:0 atIndex:4];
				[enc setBuffer:bufColliders offset:0 atIndex:5];
				[enc setBuffer:bufDepositEvents offset:0 atIndex:6];
				[enc setBuffer:bufCollapseImpulses offset:0 atIndex:7];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:8];
				[enc setBytes:&gSec length:sizeof( gSec ) atIndex:9];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:10];
				[enc dispatchThreads:MTLSizeMake( sp.maxSecondary, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
			if ( doEmitPrimaryDeposits && g.particleCount > 0u && sp.maxDepositEvents > 0u ) {
				[enc setComputePipelineState:pEmitDeposits];
				[enc setBuffer:bufParticles offset:0 atIndex:0];
				[enc setBuffer:bufColliders offset:0 atIndex:1];
				[enc setBuffer:bufSpecies offset:0 atIndex:2];
				[enc setBuffer:bufDepositEvents offset:0 atIndex:3];
				[enc setBuffer:bufSecondaryCounters offset:0 atIndex:4];
				[enc setBytes:&g length:sizeof( g ) atIndex:5];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:6];
				[enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		inFlight = cmd;
		return elapsed( cmd );
	}

	uint32_t drainDepositsToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		if ( !bufDepositEvents || !bufSecondaryCounters )
			return 0u;
		auto* countersPtr = static_cast<ApicSecondaryCountersGpu*>( bufSecondaryCounters.contents );
		const uint32_t count = std::min( countersPtr->depositEventCount, cfg.maxDepositEventsPerStep );
		const auto* evs = static_cast<const ApicSurfaceDepositEventGpu*>( bufDepositEvents.contents );
		uint32_t pushed = 0u;
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( bus.surfaceLiquid().pushSurfaceDeposit( evs[i] ) )
				++pushed;
		}
		countersPtr->depositEventCount = 0u;
		return pushed;
	}

	uint32_t drainCavitationImpulsesToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		if ( !bufCollapseImpulses || !bufSecondaryCounters )
			return 0u;
		auto* countersPtr = static_cast<ApicSecondaryCountersGpu*>( bufSecondaryCounters.contents );
		const uint32_t count = std::min( countersPtr->collapseImpulseCount, cfg.maxDepositEventsPerStep );
		const auto* imps = static_cast<const ApicPressureImpulseEventGpu*>( bufCollapseImpulses.contents );
		uint32_t pushed = 0u;
		for ( uint32_t i = 0u; i < count; ++i ) {
			if ( bus.velocityPressure().pushPressureImpulse( imps[i] ) )
				++pushed;
		}
		countersPtr->collapseImpulseCount = 0u;
		return pushed;
	}

	void publishGpuViewsToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		auto vpView = engine::core::fields::getGpuView( bus.velocityPressure() );
		vpView.apicVelocityGrid = bufGridMassMom;
		engine::core::fields::setGpuView( bus.velocityPressure(), vpView );

		auto slView = engine::core::fields::getGpuView( bus.surfaceLiquid() );
		slView.depositEventRing = bufDepositEvents;
		slView.depositCounterBuf = bufSecondaryCounters;
		slView.liquidSpeciesTable = bufSpecies;
		engine::core::fields::setGpuView( bus.surfaceLiquid(), slView );
	}

	void uploadPhases( const std::vector<ApicLiquidPhaseGpu>& phases ) {
		checkIdle();
		transfer = apicTransferScale( phases, cfg );
		loadedPhases = uint32_t( phases.size() );
		std::memcpy( bufPhases.contents, phases.data(), phases.size() * sizeof( ApicLiquidPhaseGpu ) );
	}

	void uploadParticles( const std::vector<ApicLiquidParticle>& parts ) {
		checkIdle();
		require( parts.size() <= cfg.maxParticles, "APIC particle batch exceeds capacity" );
		requiredPhases = 0;
		loadedParticles = uint32_t( parts.size() );
		for ( const auto& p : parts )
			if ( p.flagsPhaseScale & ApicParticleActive )
				requiredPhases = std::max( requiredPhases, 1u + ( ( p.flagsPhaseScale >> 8u ) & 255u ) );
		if ( !parts.empty() )
			std::memcpy( bufParticles.contents, parts.data(), parts.size() * sizeof( ApicLiquidParticle ) );
	}

	void uploadColliders( const std::vector<ApicColliderGpu>& cols ) {
		checkIdle();
		require( cols.size() <= cfg.maxColliders, "APIC collider count exceeds capacity" );
		loadedColliders = uint32_t( cols.size() );
		if ( !cols.empty() )
			std::memcpy( bufColliders.contents, cols.data(), cols.size() * sizeof( ApicColliderGpu ) );
	}

	// Check the complete transfer before acquiring a command encoder. An
	// invalid phase or a truncated upload must be recoverable by the caller.
	void validateTransfer( const ApicSimParams& g ) const {
		require( g.dimX == cfg.gridDimX && g.dimY == cfg.gridDimY && g.dimZ == cfg.gridDimZ &&
					 g.particleCount <= loadedParticles && g.colliderCount <= loadedColliders,
				 "Invalid live APIC dispatch range" );
		require( loadedPhases && loadedPhases == g.phaseCount && requiredPhases <= loadedPhases,
				 "Missing active APIC phase" );
	}
	void encodeForces( id<MTLComputeCommandEncoder> enc, const ApicSimParams& g ) const {
		validateTransfer( g );
		require( enc != nil, "APIC compute encoder unavailable" );

		const uint32_t nodes = g.dimX * g.dimY * g.dimZ;
		const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
		const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );

		// 0. Clear Grid
		[enc setComputePipelineState:pClear];
		[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
		[enc setBuffer:bufGridVelPrev offset:0 atIndex:1];
		[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
		[enc setBuffer:bufGridColorSmooth offset:0 atIndex:3];
		[enc setBuffer:bufFeedback offset:0 atIndex:4];
		[enc setBytes:&g length:sizeof( g ) atIndex:5];
		[enc setBuffer:bufVolume offset:0 atIndex:6];
		[enc setBuffer:bufAdhesion offset:0 atIndex:7];
		[enc setBuffer:bufDrag offset:0 atIndex:8];
		[enc dispatchThreads:MTLSizeMake( std::max( nodes, g.colliderCount ), 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		// 1. APIC P2G
		if ( g.particleCount > 0u ) {
			[enc setComputePipelineState:pP2G];
			[enc setBuffer:bufParticles offset:0 atIndex:0];
			[enc setBuffer:bufGridMassMom offset:0 atIndex:1];
			[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
			[enc setBuffer:bufPhases offset:0 atIndex:3];
			[enc setBytes:&g length:sizeof( g ) atIndex:4];
			[enc setBuffer:bufGridVelPrev offset:0 atIndex:5];
			[enc setBuffer:bufVolume offset:0 atIndex:6];
			[enc setBuffer:bufAdhesion offset:0 atIndex:7];
			[enc setBuffer:bufDrag offset:0 atIndex:8];
			[enc setBytes:&transfer length:sizeof( transfer ) atIndex:9];
			[enc setBuffer:bufGridColorSmooth offset:0 atIndex:10];
			[enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		}

		// 2. Normalize in-place + save FLIP v_old
		[enc setComputePipelineState:pNormalize];
		[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
		[enc setBuffer:bufGridVelPrev offset:0 atIndex:1];
		[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
		[enc setBytes:&g length:sizeof( g ) atIndex:3];
		[enc setBytes:&transfer length:sizeof( transfer ) atIndex:4];
		[enc setBuffer:bufVolume offset:0 atIndex:5];
		[enc setBuffer:bufAdhesion offset:0 atIndex:6];
		[enc setBuffer:bufDrag offset:0 atIndex:7];
		[enc setBuffer:bufGridColorSmooth offset:0 atIndex:8];
		[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];

		// 3. Smooth Color Field (if surface tension enabled)
		if ( g.enableSurfaceTension > 0u ) {
			[enc setComputePipelineState:pSmoothColor];
			[enc setBuffer:bufGridVelPrev offset:0 atIndex:0];
			[enc setBuffer:bufGridColorSmooth offset:0 atIndex:1];
			[enc setBytes:&g length:sizeof( g ) atIndex:2];
			[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
		}

		// 4. Gravity + Viscosity + Brackbill CSF Surface Tension + Two-Way Rigid Body Colliders
		[enc setComputePipelineState:pForces];
		[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
		[enc setBuffer:bufGridVelPrev offset:0 atIndex:1];
		[enc setBuffer:bufGridPressProps offset:0 atIndex:2];
		[enc setBuffer:bufGridColorSmooth offset:0 atIndex:3];
		[enc setBuffer:bufAdhesion offset:0 atIndex:4];
		[enc setBuffer:bufColliders offset:0 atIndex:5];
		[enc setBuffer:bufFeedback offset:0 atIndex:6];
		[enc setBuffer:bufVolume offset:0 atIndex:8];
		[enc setBytes:&g length:sizeof( g ) atIndex:7];
		[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
	}
	void encodeDivergence( id<MTLComputeCommandEncoder> pass, const ApicSimParams& g ) const {
		validateTransfer( g );
		require( pass != nil, "APIC divergence encoder unavailable" );
		const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
		const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );

		[pass setComputePipelineState:pDiv];
		[pass setBuffer:bufVolume offset:0 atIndex:4];
		[pass setBuffer:bufGridMassMom offset:0 atIndex:0];
		[pass setBuffer:bufColliders offset:0 atIndex:1];
		[pass setBuffer:bufGridPressProps offset:0 atIndex:2];
		[pass setBytes:&g length:sizeof( g ) atIndex:3];
		[pass setBuffer:bufAdhesion offset:0 atIndex:5];
		[pass dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
	}
	void encodeStep( id<MTLComputeCommandEncoder> enc, const ApicSimParams& g, uint32_t pressureIters ) const {
		encodeForces( enc, g );
		const MTLSize gridSize = MTLSizeMake( g.dimX, g.dimY, g.dimZ );
		const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );
		const bool ranPressure = ( g.enablePressure > 0u && pressureIters > 0u );

		// 5. Free-Surface Pressure Projection (zero collider SDF evals: reads baked bufAdhesion)
		if ( ranPressure ) {
			encodeDivergence( enc, g );
			const uint32_t innerSweeps = 4u;
			const uint32_t outerPasses = std::max( 1u, ( pressureIters + innerSweeps - 1u ) / innerSweeps );
			const MTLSize tileGrid =
				MTLSizeMake( ( g.dimX + 7u ) / 8u, ( g.dimY + 7u ) / 8u, ( g.dimZ + 7u ) / 8u );
			ApicSimParams rbG = g;
			// The drag moment is dead after normalization. Reuse it as
			// the pressure destination so halos never race neighbouring stores.
			id<MTLBuffer> previous = bufGridPressProps, next = bufDrag;
			[enc setComputePipelineState:pRbPressure];
			[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
			[enc setBuffer:bufColliders offset:0 atIndex:1];
			[enc setBuffer:bufAdhesion offset:0 atIndex:5];
			for ( uint32_t pass = 0; pass < outerPasses; ++pass ) {
				rbG.parity = std::min( innerSweeps, pressureIters - pass * innerSweeps );
				[enc setBuffer:previous offset:0 atIndex:2];
				[enc setBytes:&rbG length:sizeof( rbG ) atIndex:3];
				[enc setBuffer:next offset:0 atIndex:4];
				[enc dispatchThreadgroups:tileGrid threadsPerThreadgroup:tg3d];
				id<MTLBuffer> temp = previous;
				previous = next;
				next = temp;
			}
			[enc setComputePipelineState:pProject];
			[enc setBuffer:bufGridMassMom offset:0 atIndex:0];
			[enc setBuffer:bufColliders offset:0 atIndex:1];
			[enc setBuffer:previous offset:0 atIndex:2];
			[enc setBytes:&g length:sizeof( g ) atIndex:3];
			[enc setBuffer:bufAdhesion offset:0 atIndex:4];
			[enc dispatchThreads:gridSize threadsPerThreadgroup:tg3d];
		}

		// 6. APIC/FLIP G2P + 32B Repack (uses baked collider SDF broad-phase when ranPressure is true)
		if ( g.particleCount > 0u ) {
			ApicSimParams g2pG = g;
			g2pG.parity = ranPressure ? 1u : 0u;
			[enc setComputePipelineState:pG2P];
			[enc setBuffer:bufParticles offset:0 atIndex:0];
			[enc setBuffer:bufGridMassMom offset:0 atIndex:1];
			[enc setBuffer:bufGridVelPrev offset:0 atIndex:2];
			[enc setBuffer:bufColliders offset:0 atIndex:3];
			[enc setBytes:&g2pG length:sizeof( g2pG ) atIndex:4];
			[enc setBuffer:bufAdhesion offset:0 atIndex:5];
			[enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
	}
	// Non-blocking frame-graph encoding into caller's command buffer (zero CPU stall).
	void encodeStep( id<MTLCommandBuffer> cmd, const ApicSimParams& g, uint32_t pressureIters ) {
		validateTransfer( g );
		require( cmd != nil, "APIC command buffer unavailable" );
		pressureClampedValid = false;
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeStep( enc, g, pressureIters );
		} );
		inFlight = cmd;
	}
	void encodeStep( id<MTLCommandBuffer> cmd, ApicVec3 origin, uint32_t index ) {
		encodeStep(
			cmd, makeApicSimParams( cfg, origin, loadedParticles, loadedColliders, index, loadedPhases ),
			cfg.pressureIterations );
	}
	id<MTLCommandBuffer> stepAsync( const ApicSimParams& g, uint32_t pressureIters ) {
		validateTransfer( g );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeStep( cmd, g, pressureIters );
		[cmd commit];
		return cmd;
	}
	id<MTLCommandBuffer> stepAsync( ApicVec3 origin, uint32_t index ) {
		return stepAsync(
			makeApicSimParams( cfg, origin, loadedParticles, loadedColliders, index, loadedPhases ),
			cfg.pressureIterations );
	}
	double step( const ApicSimParams& g, uint32_t pressureIters ) {
		auto cmd = stepAsync( g, pressureIters );
		[cmd waitUntilCompleted];
		return elapsed( cmd );
	}
	void encodeSplatOnly( id<MTLCommandBuffer> cmd, LiquidSmoothParams sp ) {
		require( sp.width && sp.height && sp.width <= cfg.smoothWidth && sp.height <= cfg.smoothHeight &&
					 sp.particleCount <= loadedParticles,
				 "Invalid liquid screen extent" );
		require( cmd != nil, "APIC splat command buffer unavailable" );
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			const MTLSize img = MTLSizeMake( sp.width, sp.height, 1 );
			const MTLSize tg2d = MTLSizeMake( 16, 16, 1 );

			[enc setComputePipelineState:pClearScreen];
			[enc setBuffer:bufDepthA offset:0 atIndex:0];
			[enc setBuffer:bufThickAtomic offset:0 atIndex:1];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
			[enc dispatchThreads:img threadsPerThreadgroup:tg2d];

			if ( sp.particleCount > 0u ) {
				[enc setComputePipelineState:pSplat];
				[enc setBuffer:bufParticles offset:0 atIndex:0];
				[enc setBuffer:bufDepthA offset:0 atIndex:1];
				[enc setBuffer:bufThickAtomic offset:0 atIndex:2];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:3];
				[enc dispatchThreads:MTLSizeMake( sp.particleCount, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}

			[enc setComputePipelineState:pFinalizeDepth];
			[enc setBuffer:bufDepthA offset:0 atIndex:0];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:1];
			[enc dispatchThreads:img threadsPerThreadgroup:tg2d];
		} );
		inFlight = cmd;
	}

	double runSplatOnly( LiquidSmoothParams sp ) {
		require( sp.width && sp.height && sp.width <= cfg.smoothWidth && sp.height <= cfg.smoothHeight &&
					 sp.particleCount <= loadedParticles,
				 "Invalid liquid screen extent" );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeSplatOnly( cmd, sp );
		[cmd commit];
		[cmd waitUntilCompleted];
		return elapsed( cmd );
	}

	void encodeCurvatureSmoothAndResolve( id<MTLCommandBuffer> cmd, LiquidSmoothParams sp, uint32_t iterations,
										  id<MTLBuffer> __strong& outFinalDepth ) {
		require( sp.width && sp.height && sp.width <= cfg.smoothWidth && sp.height <= cfg.smoothHeight &&
					 sp.particleCount <= loadedParticles,
				 "Invalid liquid screen extent" );
		require( cmd != nil, "APIC curvature smooth command buffer unavailable" );
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			const MTLSize tg2d = MTLSizeMake( 16, 16, 1 );
			const MTLSize tileGrid2d = MTLSizeMake( ( sp.width + 15u ) / 16u, ( sp.height + 15u ) / 16u, 1 );

			id<MTLBuffer> src = bufDepthA;
			id<MTLBuffer> dst = bufDepthB;
			[enc setComputePipelineState:pCurvSmooth];
			// Fused 16x16 + 24x24 TG-SRAM halo passes (up to 4 exact iterations per launch: 20 -> 5 passes).
			for ( uint32_t it = 0u; it < iterations; ) {
				const uint32_t stepCount = std::min<uint32_t>( 4u, iterations - it );
				sp.iterationIndex = ( stepCount << 16u ) | it;
				[enc setBuffer:src offset:0 atIndex:0];
				[enc setBuffer:dst offset:0 atIndex:1];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
				[enc dispatchThreadgroups:tileGrid2d threadsPerThreadgroup:tg2d];
				std::swap( src, dst );
				it += stepCount;
			}
			outFinalDepth = src;

			[enc setComputePipelineState:pResolveOptics];
			[enc setBuffer:src offset:0 atIndex:0];
			[enc setBuffer:bufThickAtomic offset:0 atIndex:1];
			[enc setBuffer:bufNormalThick offset:0 atIndex:2];
			[enc setBuffer:bufTransDepth offset:0 atIndex:3];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:4];
			[enc dispatchThreadgroups:tileGrid2d threadsPerThreadgroup:tg2d];
		} );
		inFlight = cmd;
	}

	double runCurvatureSmoothAndResolve( LiquidSmoothParams sp, uint32_t iterations,
										 id<MTLBuffer> __strong& outFinalDepth ) {
		require( sp.width && sp.height && sp.width <= cfg.smoothWidth && sp.height <= cfg.smoothHeight &&
					 sp.particleCount <= loadedParticles,
				 "Invalid liquid screen extent" );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeCurvatureSmoothAndResolve( cmd, sp, iterations, outFinalDepth );
		[cmd commit];
		[cmd waitUntilCompleted];
		return elapsed( cmd );
	}
};

} // namespace engine::physics::fluids::frontier
#endif
