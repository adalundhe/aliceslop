#pragma once
// Host C++20 Controller, Strict Config Schema, VRAM Accounting & Thermomechanical Coupling Helpers
// for the Sparse Brick-Allocated 3D VDB Gas, BFECC Advection & Reactive Combustion/Steam Solver.

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::fluids::frontier {

struct SparseFluidVdbConfig {
	uint32_t brickDimX = 32u;
	uint32_t brickDimY = 32u;
	uint32_t brickDimZ = 16u;
	uint32_t maxActiveBricks = 512u;
	uint32_t maxEmitters = 32u;
	uint32_t maxRadiantProbes = 64u;
	uint32_t pressureIterations = 12u;
	bool useBfecc = true;
	bool enableCombustion = true;
	bool enableVorticity = true;

	float voxelDxM = 0.25f;
	float dtS = 0.0166667f;
	float velocityDamping = 0.996f;
	float scalarDamping = 0.995f;
	float vorticityEps = 0.35f;
	float bfeccClampStrength = 1.f;

	float ambientTempK = 293.15f;
	float ignitionTempK = 520.f;
	float ignitionSoftBandK = 45.f;
	float arrheniusPreExpPerS = 18.f;
	float arrheniusActivationK = 1400.f;
	float combustionHeatReleaseK = 1450.f;
	float sootYieldPerFuel = 0.65f;
	float combustionExpansionScale = 1.35f;
	float maxTempExcessK = 1900.f;

	float quenchLatentCoolingK = 680.f;
	float quenchDirectCoolingK = 140.f;
	float quenchFuelSuppression = 4.5f;
	float steamYieldPerWater = 2.6f;
	float steamExpansionScale = 2.2f;
	float sootO2Depletion = 0.35f;
	float steamO2Depletion = 0.55f;

	float thermalBuoyancyMps2PerK = 0.018f;
	float steamBuoyancyMps2 = 7.5f;
	float sootGravityMps2 = 0.45f;
	float radiativeCoolingRatePerS = 0.14f;
	float sorOmega = 1.55f;
	float haloActivationEps = 0.008f;

	// 4-Level Sparse Brick MGPCG + Batty-Bridson Cut-Cell Solid Obstacle Pressure settings.
	bool useMgpcgPressure = true;
	uint32_t mgpcgLevels = 4u;
	uint32_t mgpcgMaxIterations = 8u;
	float mgpcgTolerance = 1.e-5f;
	bool enableCutCellObstacles = true;
	uint32_t maxSolidObstacles = 32u;

	[[nodiscard]] static engine::core::ConfigResult<SparseFluidVdbConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SparseFluidVdbConfig c{};
		c.brickDimX = r.requireUint( "brick_dim_x", 1u, 65535u );
		c.brickDimY = r.requireUint( "brick_dim_y", 1u, 65535u );
		c.brickDimZ = r.requireUint( "brick_dim_z", 1u, 65535u );
		if ( r.ok() && uint64_t( c.brickDimX ) * uint64_t( c.brickDimY ) * uint64_t( c.brickDimZ ) >
						   ( uint64_t( 1 ) << 30 ) )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "brick_dim_z",
					"VDB coarse brick dimensions exceed 32-bit page-table addressing" );
		c.maxActiveBricks = r.requireUint( "max_active_bricks", 1u, 8388607u );
		c.maxEmitters = r.requireUint( "max_emitters", 1u, 1048576u );
		c.maxRadiantProbes = r.requireUint( "max_radiant_probes", 1u, 16777216u );
		c.pressureIterations = r.requireUint( "pressure_iterations", 0u, 4096u );
		c.useBfecc = r.requireBool( "use_bfecc" );
		c.enableCombustion = r.requireBool( "enable_combustion" );
		c.enableVorticity = r.requireBool( "enable_vorticity" );

		c.voxelDxM = r.requireFloat( "voxel_dx_m", 0.02f, 4.f );
		c.dtS = r.requireFloat( "dt_s", 1.e-4f, 0.1f );
		c.velocityDamping = r.requireFloat( "velocity_damping", 0.8f, 1.f );
		c.scalarDamping = r.requireFloat( "scalar_damping", 0.8f, 1.f );
		c.vorticityEps = r.requireFloat( "vorticity_eps", 0.f, 5.f );
		c.bfeccClampStrength = r.requireFloat( "bfecc_clamp_strength", 0.f, 1.f );

		c.ambientTempK = r.requireFloat( "ambient_temp_k", 200.f, 400.f );
		c.ignitionTempK = r.requireFloat( "ignition_temp_k", 350.f, 1500.f );
		c.ignitionSoftBandK = r.requireFloat( "ignition_soft_band_k", 1.f, 300.f );
		c.arrheniusPreExpPerS = r.requireFloat( "arrhenius_pre_exp_per_s", 0.1f, 500.f );
		c.arrheniusActivationK = r.requireFloat( "arrhenius_activation_k", 100.f, 20000.f );
		c.combustionHeatReleaseK = r.requireFloat( "combustion_heat_release_k", 50.f, 5000.f );
		c.sootYieldPerFuel = r.requireFloat( "soot_yield_per_fuel", 0.f, 10.f );
		c.combustionExpansionScale = r.requireFloat( "combustion_expansion_scale", 0.f, 20.f );
		c.maxTempExcessK = r.requireFloat( "max_temp_excess_k", 200.f, 5000.f );

		c.quenchLatentCoolingK = r.requireFloat( "quench_latent_cooling_k", 50.f, 3000.f );
		c.quenchDirectCoolingK = r.requireFloat( "quench_direct_cooling_k", 0.f, 1000.f );
		c.quenchFuelSuppression = r.requireFloat( "quench_fuel_suppression", 0.f, 50.f );
		c.steamYieldPerWater = r.requireFloat( "steam_yield_per_water", 0.1f, 20.f );
		c.steamExpansionScale = r.requireFloat( "steam_expansion_scale", 0.f, 20.f );
		c.sootO2Depletion = r.requireFloat( "soot_o2_depletion", 0.f, 5.f );
		c.steamO2Depletion = r.requireFloat( "steam_o2_depletion", 0.f, 5.f );

		c.thermalBuoyancyMps2PerK = r.requireFloat( "thermal_buoyancy_mps2_per_k", 0.f, 0.5f );
		c.steamBuoyancyMps2 = r.requireFloat( "steam_buoyancy_mps2", 0.f, 40.f );
		c.sootGravityMps2 = r.requireFloat( "soot_gravity_mps2", 0.f, 20.f );
		c.radiativeCoolingRatePerS = r.requireFloat( "radiative_cooling_rate_per_s", 0.f, 10.f );
		c.sorOmega = r.requireFloat( "sor_omega", 0.5f, 1.95f );
		c.haloActivationEps = r.requireFloat( "halo_activation_eps", 1.e-5f, 1.f );
		c.useMgpcgPressure = r.requireBool( "use_mgpcg_pressure" );
		c.mgpcgLevels = r.requireUint( "mgpcg_levels", 2u, 4u );
		c.mgpcgMaxIterations = r.requireUint( "mgpcg_max_iterations", 1u, 64u );
		c.mgpcgTolerance = r.requireFloat( "mgpcg_tolerance", 1.e-8f, 1.e-1f );
		c.enableCutCellObstacles = r.requireBool( "enable_cut_cell_obstacles" );
		c.maxSolidObstacles = r.requireUint( "max_solid_obstacles", 1u, 4096u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SparseFluidVdbConfig>( std::move( st ).error() );
		return engine::core::configOk<SparseFluidVdbConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SparseFluidVdbConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SparseFluidVdbConfig>( "Physics/Fluids/Frontier/SparseFluidVdb" );
	}
};

struct SparseVdbMemoryFootprint {
	size_t virtualVoxels = 0u;
	size_t virtualBricks = 0u;
	size_t activeBricks = 0u;
	size_t pageTableBytes = 0u;
	size_t canonicalActiveStateBytes = 0u; // activeBricks * 8 KiB
	size_t activeWorkingSetBytes = 0u;	   // activeBricks * 24 KiB + page table + active metadata
	size_t allocatedPoolBytes = 0u;		   // maxActiveBricks * 24 KiB + page table + metadata
	size_t denseEquivalentHalfBytes = 0u;  // Dense grid @ 16 B/voxel canonical (velDiv+chem)
	size_t ueNiagaraDenseFp32Bytes =
		0u; // UE 5.9 Niagara Grid3D Gas (~64 B/voxel: vel+p+div+temp+fuel+soot+pingpong)
	double activeRatioVsDenseHalf = 0.0;
	double savingsVsUeNiagara = 0.0;
};

[[nodiscard]] inline SparseVdbMemoryFootprint
computeSparseVdbMemoryFootprint( const SparseFluidVdbConfig& cfg, uint32_t currentActiveBricks ) noexcept {
	SparseVdbMemoryFootprint m{};
	m.virtualBricks = size_t( cfg.brickDimX ) * size_t( cfg.brickDimY ) * size_t( cfg.brickDimZ );
	m.virtualVoxels = m.virtualBricks * size_t( kVdbBrickVoxelCount );
	m.activeBricks = size_t( currentActiveBricks );
	m.pageTableBytes = m.virtualBricks * sizeof( uint32_t );
	m.canonicalActiveStateBytes = m.activeBricks * size_t( kVdbBrickStateBytes ); // 8 KiB/brick!
	// Active working set = A (8 KiB) + B (8 KiB) + fused BFECC/Pressure scratch (8 KiB) = 24 KiB/brick.
	constexpr size_t kWorkingBytesPerBrick = size_t( kVdbBrickStateBytes ) * 3u;
	m.activeWorkingSetBytes = m.pageTableBytes + m.activeBricks * kWorkingBytesPerBrick +
							  m.activeBricks * sizeof( VdbActiveBrickInfo );
	const size_t metaBytes =
		size_t( cfg.maxActiveBricks ) * sizeof( VdbActiveBrickInfo ) +
		size_t( cfg.maxEmitters ) * sizeof( VdbEmitterGpu ) +
		size_t( cfg.maxRadiantProbes ) * ( sizeof( VdbRadiantProbeGpu ) + sizeof( VdbRadiantHeatSample ) ) +
		sizeof( VdbIndirectDispatch ) + sizeof( VdbSimParams );
	m.allocatedPoolBytes = m.pageTableBytes + size_t( cfg.maxActiveBricks ) * kWorkingBytesPerBrick + metaBytes;
	m.denseEquivalentHalfBytes = m.virtualVoxels * 16u;
	// UE 5.9 Niagara 3D Gas Fluid Grid3D allocates FP32 velocity (ping-pong 2*12B) + pressure (2*4B) +
	// divergence (4B) + temperature/fuel/density/soot (2*16B) >= 64 B/voxel across the full dense volume.
	m.ueNiagaraDenseFp32Bytes = m.virtualVoxels * 64u;
	m.activeRatioVsDenseHalf =
		m.denseEquivalentHalfBytes > 0u
			? double( m.pageTableBytes + m.canonicalActiveStateBytes ) / double( m.denseEquivalentHalfBytes )
			: 0.0;
	m.savingsVsUeNiagara =
		m.allocatedPoolBytes > 0u ? double( m.ueNiagaraDenseFp32Bytes ) / double( m.allocatedPoolBytes ) : 0.0;
	return m;
}

[[nodiscard]] inline VdbSimParams makeVdbSimParams( const SparseFluidVdbConfig& cfg, VdbVec3 originM,
													uint32_t activeEmitters, uint32_t activeProbes,
													uint32_t stepIndex = 0u ) noexcept {
	VdbSimParams p{};
	p.brickDimX = cfg.brickDimX;
	p.brickDimY = cfg.brickDimY;
	p.brickDimZ = cfg.brickDimZ;
	p.maxActiveBricks = cfg.maxActiveBricks;
	p.emitterCount = activeEmitters;
	p.probeCount = activeProbes;
	p.useBfecc = cfg.useBfecc ? 1u : 0u;
	p.parity = 0u;
	p.pressureIters = cfg.pressureIterations;
	p.stepIndex = stepIndex;
	p.enableCombustion = cfg.enableCombustion ? 1u : 0u;
	p.enableVorticity = cfg.enableVorticity ? 1u : 0u;

	p.originX = originM.x;
	p.originY = originM.y;
	p.originZ = originM.z;
	p.voxelDxM = cfg.voxelDxM;
	p.invVoxelDxM = 1.f / cfg.voxelDxM;
	p.dtS = cfg.dtS;
	p.velocityDamping = cfg.velocityDamping;
	p.scalarDamping = cfg.scalarDamping;
	p.vorticityEps = cfg.vorticityEps;
	p.bfeccClampStrength = cfg.bfeccClampStrength;

	p.ignitionTempK = cfg.ignitionTempK;
	p.ignitionSoftBandK = cfg.ignitionSoftBandK;
	p.arrheniusPreExpPerS = cfg.arrheniusPreExpPerS;
	p.arrheniusActivationK = cfg.arrheniusActivationK;
	p.combustionHeatReleaseK = cfg.combustionHeatReleaseK;
	p.sootYieldPerFuel = cfg.sootYieldPerFuel;
	p.combustionExpansionScale = cfg.combustionExpansionScale;
	p.maxTempExcessK = cfg.maxTempExcessK;

	p.quenchLatentCoolingK = cfg.quenchLatentCoolingK;
	p.quenchDirectCoolingK = cfg.quenchDirectCoolingK;
	p.quenchFuelSuppression = cfg.quenchFuelSuppression;
	p.steamYieldPerWater = cfg.steamYieldPerWater;
	p.steamExpansionScale = cfg.steamExpansionScale;
	p.sootO2Depletion = cfg.sootO2Depletion;
	p.steamO2Depletion = cfg.steamO2Depletion;

	p.thermalBuoyancyMps2PerK = cfg.thermalBuoyancyMps2PerK;
	p.steamBuoyancyMps2 = cfg.steamBuoyancyMps2;
	p.sootGravityMps2 = cfg.sootGravityMps2;
	p.radiativeCoolingRatePerS = cfg.radiativeCoolingRatePerS;
	p.ambientTempK = cfg.ambientTempK;
	p.sorOmega = cfg.sorOmega;
	p.haloActivationEps = cfg.haloActivationEps;
	return p;
}

[[nodiscard]] inline VdbEmitterGpu makeFuelFireEmitter( VdbVec3 posM, float radiusM, VdbVec3 velMps,
														float fuelRatePerS, float targetTempExcessK,
														float sootRatePerS = 0.25f ) noexcept {
	VdbEmitterGpu e{};
	e.posAndRadiusM = VdbVec4{ posM.x, posM.y, posM.z, radiusM };
	e.velAndWaterRate = VdbVec4{ velMps.x, velMps.y, velMps.z, 0.f };
	e.chemRates = VdbVec4{ fuelRatePerS, targetTempExcessK, sootRatePerS, 0.f };
	e.typeAndFlags = VdbUint4{ VdbEmitterFuelFire, 1u, 0u, 0u };
	return e;
}

[[nodiscard]] inline VdbEmitterGpu makeWaterQuenchEmitter( VdbVec3 posM, float radiusM, VdbVec3 velMps,
														   float waterFluxKgM3S ) noexcept {
	VdbEmitterGpu e{};
	e.posAndRadiusM = VdbVec4{ posM.x, posM.y, posM.z, radiusM };
	e.velAndWaterRate = VdbVec4{ velMps.x, velMps.y, velMps.z, waterFluxKgM3S };
	e.chemRates = VdbVec4{ 0.f, 0.f, 0.f, 0.f };
	e.typeAndFlags = VdbUint4{ VdbEmitterWaterQuench, 1u, 0u, 0u };
	return e;
}

[[nodiscard]] inline VdbEmitterGpu makeScalarPulseEmitter( VdbVec3 posM, float radiusM, VdbVec3 velMps,
														   float sootPeak, float fuelPeak = 0.f ) noexcept {
	VdbEmitterGpu e{};
	e.posAndRadiusM = VdbVec4{ posM.x, posM.y, posM.z, radiusM };
	e.velAndWaterRate = VdbVec4{ velMps.x, velMps.y, velMps.z, 0.f };
	e.chemRates = VdbVec4{ fuelPeak, 0.f, sootPeak, 0.f };
	e.typeAndFlags = VdbUint4{ VdbEmitterScalarPulse, 1u, 1u, 0u };
	return e;
}

[[nodiscard]] inline VdbRadiantProbeGpu makeRadiantProbe( VdbVec3 posM, float radiusM, VdbVec3 normal,
														  float emissivity = 0.85f ) noexcept {
	VdbRadiantProbeGpu pr{};
	pr.posAndRadiusM = VdbVec4{ posM.x, posM.y, posM.z, radiusM };
	pr.normalAndEmissivity = VdbVec4{ normal.x, normal.y, normal.z, emissivity };
	return pr;
}

[[nodiscard]] inline VdbSolidObstacleGpu makeVdbSolidBox( VdbVec3 centerM, VdbVec3 halfExtentsM,
														  VdbVec3 velMps = { 0.f, 0.f, 0.f } ) noexcept {
	uint32_t bits = VdbObstacleBox;
	float typeF = 0.f;
	std::memcpy( &typeF, &bits, sizeof( typeF ) );
	VdbSolidObstacleGpu ob{};
	ob.p0AndType = VdbVec4{ centerM.x, centerM.y, centerM.z, typeF };
	ob.p1AndRadius = VdbVec4{ halfExtentsM.x, halfExtentsM.y, halfExtentsM.z, 0.f };
	ob.velAndActive = VdbVec4{ velMps.x, velMps.y, velMps.z, 1.f };
	return ob;
}

[[nodiscard]] inline VdbSolidObstacleGpu makeVdbSolidSphere( VdbVec3 centerM, float radiusM,
															 VdbVec3 velMps = { 0.f, 0.f, 0.f } ) noexcept {
	uint32_t bits = VdbObstacleSphere;
	float typeF = 0.f;
	std::memcpy( &typeF, &bits, sizeof( typeF ) );
	VdbSolidObstacleGpu ob{};
	ob.p0AndType = VdbVec4{ centerM.x, centerM.y, centerM.z, typeF };
	ob.p1AndRadius = VdbVec4{ 0.f, 0.f, 0.f, std::max( 1.e-4f, radiusM ) };
	ob.velAndActive = VdbVec4{ velMps.x, velMps.y, velMps.z, 1.f };
	return ob;
}

[[nodiscard]] inline VdbMgpcgParams makeVdbMgpcgParams( uint32_t levelIndex, uint32_t obstacleCount,
														uint32_t maxActiveBricks, float voxelDxM,
														uint32_t smootherSweeps = 2u,
														float omega = 1.0f ) noexcept {
	const uint32_t lv = std::min<uint32_t>( levelIndex, 3u );
	const uint32_t shift = 3u - lv;
	const uint32_t dim = 1u << shift;
	VdbMgpcgParams m{};
	m.levelIndex = lv;
	m.cellDimPerBrick = dim;
	m.cellShift = shift;
	m.cellMask = dim - 1u;
	m.obstacleCount = obstacleCount;
	m.smootherSweeps = smootherSweeps;
	m.reverseParity = 0u;
	m.pcgMode = 0u;
	m.omega = omega;
	m.cutCellMinTheta = 0.02f;
	m.dxM = voxelDxM * float( 1u << lv );
	m.invDxM = 1.f / std::max( 1.e-5f, m.dxM );
	m.activeBrickLimit = maxActiveBricks;
	return m;
}

// Explicit host telemetry snapshot for SparseFluidVdb brick pool health & overflow diagnostics.
struct SparseVdbPoolTelemetry {
	uint32_t activeBrickCount = 0u;
	uint32_t peakBrickCount = 0u;
	uint32_t brickPoolOverflowCount = 0u;
	uint32_t activeHotBrickCount = 0u;
	uint32_t evictedBrickCount = 0u;
};

[[nodiscard]] inline uint32_t brickPoolOverflowCount( const VdbIndirectDispatch& ind ) noexcept {
	return ind.overflowCount;
}

[[nodiscard]] inline SparseVdbPoolTelemetry
readSparseVdbPoolTelemetry( const VdbIndirectDispatch& ind ) noexcept {
	return SparseVdbPoolTelemetry{
		ind.activeBrickCount,
		ind.peakBrickCount,
		ind.overflowCount,
		ind.activeHotBrickCount,
		ind.evictedBrickCount,
	};
}

// CPU readback helper: sample a virtual voxel directly from shared brickTable + brickPool.
[[nodiscard]] inline VdbVec4 sampleVdbVoxelHost( const uint32_t* brickTable, const VdbHalf4* pool,
												 const VdbSimParams& p, int32_t vx, int32_t vy,
												 int32_t vz ) noexcept {
	const int32_t dimX = int32_t( p.brickDimX * kVdbBrickDim );
	const int32_t dimY = int32_t( p.brickDimY * kVdbBrickDim );
	const int32_t dimZ = int32_t( p.brickDimZ * kVdbBrickDim );
	if ( vx < 0 || vy < 0 || vz < 0 || vx >= dimX || vy >= dimY || vz >= dimZ )
		return VdbVec4{ 0.f, 0.f, 0.f, 0.f };
	const uint32_t bx = uint32_t( vx ) >> kVdbBrickShift;
	const uint32_t by = uint32_t( vy ) >> kVdbBrickShift;
	const uint32_t bz = uint32_t( vz ) >> kVdbBrickShift;
	const uint32_t slot = brickTable[detail::vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	if ( slot == kVdbEmptyBrick )
		return VdbVec4{ 0.f, 0.f, 0.f, 0.f };
	const uint32_t off = detail::vdbPoolVoxelOffset(
		slot, uint32_t( vx ) & kVdbBrickMask, uint32_t( vy ) & kVdbBrickMask, uint32_t( vz ) & kVdbBrickMask );
	return detail::vdbUnpackHalf4( pool[off] );
}

} // namespace engine::physics::fluids::frontier

#if defined( __OBJC__ ) && defined( __APPLE__ )
#include "Engine/Render/MetalEncoding.hpp"

namespace engine::physics::fluids::frontier {

// Matrix-Free Threadgroup-SRAM 4-Level Sparse VDB MGPCG + Cut-Cell GPU Pressure Solver.
// Can plug directly onto any SparseVdb brick pool buffers (`bufBrickTable`, `bufActiveBricks`,
// `bufIndirect`, `bufVelDivA`, `bufScratchA`) or run standalone MGPCG vs Jacobi residual benchmarks!
struct SparseVdbMgpcgSolverGpu {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> pBuildL0 = nil;
	id<MTLComputePipelineState> pCoarsenFaces = nil;
	id<MTLComputePipelineState> pCoarsenDiag = nil;
	id<MTLComputePipelineState> pSmoothL0 = nil;
	id<MTLComputePipelineState> pSmoothCoarse = nil;
	id<MTLComputePipelineState> pRestrict = nil;
	id<MTLComputePipelineState> pProlongate = nil;
	id<MTLComputePipelineState> pApplyADot = nil;
	id<MTLComputePipelineState> pDotPairs = nil;
	id<MTLComputePipelineState> pReduceScalars = nil;
	id<MTLComputePipelineState> pPcgVectors = nil;
	id<MTLComputePipelineState> pJacobiRef = nil;
	id<MTLComputePipelineState> pProjectVel = nil;

	id<MTLBuffer> bufObstacles = nil;
	id<MTLBuffer> bufStencil[4] = { nil, nil, nil, nil };
	id<MTLBuffer> bufStencilTmp[4] = { nil, nil, nil, nil };
	id<MTLBuffer> bufRhs[4] = { nil, nil, nil, nil };
	id<MTLBuffer> bufX[4] = { nil, nil, nil, nil };
	id<MTLBuffer> bufXTmp[4] = { nil, nil, nil, nil };
	id<MTLBuffer> bufR = nil;
	id<MTLBuffer> bufZ = nil;
	id<MTLBuffer> bufZTmp = nil;
	id<MTLBuffer> bufD = nil;
	id<MTLBuffer> bufQ = nil;
	id<MTLBuffer> bufBrickPartials = nil;
	id<MTLBuffer> bufScalars = nil;

	SparseFluidVdbConfig cfg{};
	uint32_t loadedObstacles = 0u;
	uint32_t brickPoolOverflowCount_ = 0u;

private:
	static void require( bool ok, const char* why ) {
		if ( !ok ) {
			throw std::runtime_error( why );
		}
	}

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		require( fn != nil, name );
		NSError* err = nil;
		id<MTLComputePipelineState> pipe = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( !pipe ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : name );
		}
		return pipe;
	}

	void encodeVCycle( id<MTLComputeCommandEncoder> enc, id<MTLBuffer> bufBrickTable,
					   id<MTLBuffer> bufActiveBricks, id<MTLBuffer> bufIndirect, id<MTLBuffer> rhs0,
					   id<MTLBuffer> z0, id<MTLBuffer> z0Tmp, const VdbSimParams& p, uint32_t levels ) const {
		const uint32_t maxLv = std::clamp( levels, 2u, 4u );
		const uint32_t activeObs = cfg.enableCutCellObstacles ? loadedObstacles : 0u;
		const MTLSize tgL0 = MTLSizeMake( 8, 8, 4 );

		// Downstroke: pre-smooth & restrict from level 0 -> maxLv - 1.
		for ( uint32_t lv = 0u; lv + 1u < maxLv; ++lv ) {
			VdbMgpcgParams mg =
				makeVdbMgpcgParams( lv, activeObs, cfg.maxActiveBricks, p.voxelDxM, 2u, 1.f );
			id<MTLBuffer> curRhs = ( lv == 0u ) ? rhs0 : bufRhs[lv];
			id<MTLBuffer> curX = ( lv == 0u ) ? z0 : bufX[lv];
			id<MTLBuffer> curTmp = ( lv == 0u ) ? z0Tmp : bufXTmp[lv];
			if ( lv == 0u ) {
				// 1 outer SRAM pass x 2 inner Red->Black sweeps
				[enc setComputePipelineState:pSmoothL0];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[0] offset:0 atIndex:3];
				[enc setBuffer:curRhs offset:0 atIndex:4];
				[enc setBuffer:curX offset:0 atIndex:5];
				[enc setBuffer:curTmp offset:0 atIndex:6];
				[enc setBytes:&p length:sizeof( p ) atIndex:7];
				[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
				// Copy back via second pass or swap — run 2nd pass curTmp -> curX so result sits in curX!
				[enc setBuffer:curTmp offset:0 atIndex:5];
				[enc setBuffer:curX offset:0 atIndex:6];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
			} else {
				const uint32_t cDim = mg.cellDimPerBrick;
				const MTLSize tgC = MTLSizeMake( std::max( 32u, cDim * cDim * cDim ), 1, 1 );
				mg.smootherSweeps = 1u;
				[enc setComputePipelineState:pSmoothCoarse];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[lv] offset:0 atIndex:3];
				[enc setBuffer:curRhs offset:0 atIndex:4];
				[enc setBytes:&p length:sizeof( p ) atIndex:7];
				for ( uint32_t sw = 0u; sw < 2u; ++sw ) {
					mg.reverseParity = 0u;
					[enc setBuffer:curX offset:0 atIndex:5];
					[enc setBuffer:curTmp offset:0 atIndex:6];
					[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
					[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
										   indirectBufferOffset:0
										  threadsPerThreadgroup:tgC];
					mg.reverseParity = 1u;
					[enc setBuffer:curTmp offset:0 atIndex:5];
					[enc setBuffer:curX offset:0 atIndex:6];
					[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
					[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
										   indirectBufferOffset:0
										  threadsPerThreadgroup:tgC];
				}
			}

			// Restrict residual r_f = b_f - A_f * x_f -> coarse rhs & zero coarse x.
			const uint32_t nextDim = mg.cellDimPerBrick >> 1u;
			const MTLSize tgR = MTLSizeMake( std::max( 32u, nextDim * nextDim * nextDim ), 1, 1 );
			[enc setComputePipelineState:pRestrict];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufStencil[lv] offset:0 atIndex:3];
			[enc setBuffer:curRhs offset:0 atIndex:4];
			[enc setBuffer:curX offset:0 atIndex:5];
			[enc setBuffer:bufRhs[lv + 1u] offset:0 atIndex:6];
			[enc setBuffer:bufX[lv + 1u] offset:0 atIndex:7];
			[enc setBytes:&p length:sizeof( p ) atIndex:8];
			[enc setBytes:&mg length:sizeof( mg ) atIndex:9];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgR];
		}

		// Coarsest brick-graph solve (12 Red-Black Gauss-Seidel sweeps across active bricks!).
		{
			const uint32_t cLv = maxLv - 1u;
			VdbMgpcgParams mg =
				makeVdbMgpcgParams( cLv, activeObs, cfg.maxActiveBricks, p.voxelDxM, 1u, 1.f );
			const uint32_t cDim = mg.cellDimPerBrick;
			const MTLSize tgC = MTLSizeMake( std::max( 32u, cDim * cDim * cDim ), 1, 1 );
			[enc setComputePipelineState:pSmoothCoarse];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufStencil[cLv] offset:0 atIndex:3];
			[enc setBuffer:bufRhs[cLv] offset:0 atIndex:4];
			[enc setBytes:&p length:sizeof( p ) atIndex:7];
			for ( uint32_t sw = 0u; sw < 12u; ++sw ) {
				mg.reverseParity = 0u;
				[enc setBuffer:bufX[cLv] offset:0 atIndex:5];
				[enc setBuffer:bufXTmp[cLv] offset:0 atIndex:6];
				[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgC];
				mg.reverseParity = 1u;
				[enc setBuffer:bufXTmp[cLv] offset:0 atIndex:5];
				[enc setBuffer:bufX[cLv] offset:0 atIndex:6];
				[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgC];
			}
		}

		// Upstroke: prolongate & symmetric Black->Red post-smooth from maxLv - 2 -> 0.
		for ( int lvI = int( maxLv ) - 2; lvI >= 0; --lvI ) {
			const uint32_t lv = uint32_t( lvI );
			VdbMgpcgParams mg =
				makeVdbMgpcgParams( lv, activeObs, cfg.maxActiveBricks, p.voxelDxM, 2u, 1.f );
			mg.reverseParity = 1u;
			id<MTLBuffer> curRhs = ( lv == 0u ) ? rhs0 : bufRhs[lv];
			id<MTLBuffer> curX = ( lv == 0u ) ? z0 : bufX[lv];
			id<MTLBuffer> curTmp = ( lv == 0u ) ? z0Tmp : bufXTmp[lv];
			const uint32_t fCells = mg.cellDimPerBrick * mg.cellDimPerBrick * mg.cellDimPerBrick;
			const MTLSize tgP = MTLSizeMake( std::clamp<uint32_t>( fCells, 32u, 256u ), 1, 1 );

			[enc setComputePipelineState:pProlongate];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufStencil[lv] offset:0 atIndex:2];
			[enc setBuffer:bufX[lv + 1u] offset:0 atIndex:3];
			[enc setBuffer:curX offset:0 atIndex:4];
			[enc setBytes:&mg length:sizeof( mg ) atIndex:5];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgP];

			if ( lv == 0u ) {
				[enc setComputePipelineState:pSmoothL0];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[0] offset:0 atIndex:3];
				[enc setBuffer:curRhs offset:0 atIndex:4];
				[enc setBuffer:curX offset:0 atIndex:5];
				[enc setBuffer:curTmp offset:0 atIndex:6];
				[enc setBytes:&p length:sizeof( p ) atIndex:7];
				[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
				[enc setBuffer:curTmp offset:0 atIndex:5];
				[enc setBuffer:curX offset:0 atIndex:6];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
			} else {
				const uint32_t cDim = mg.cellDimPerBrick;
				const MTLSize tgC = MTLSizeMake( std::max( 32u, cDim * cDim * cDim ), 1, 1 );
				mg.smootherSweeps = 1u;
				[enc setComputePipelineState:pSmoothCoarse];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[lv] offset:0 atIndex:3];
				[enc setBuffer:curRhs offset:0 atIndex:4];
				[enc setBytes:&p length:sizeof( p ) atIndex:7];
				for ( uint32_t sw = 0u; sw < 2u; ++sw ) {
					mg.reverseParity = 1u;
					[enc setBuffer:curX offset:0 atIndex:5];
					[enc setBuffer:curTmp offset:0 atIndex:6];
					[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
					[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
										   indirectBufferOffset:0
										  threadsPerThreadgroup:tgC];
					mg.reverseParity = 0u;
					[enc setBuffer:curTmp offset:0 atIndex:5];
					[enc setBuffer:curX offset:0 atIndex:6];
					[enc setBytes:&mg length:sizeof( mg ) atIndex:8];
					[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
										   indirectBufferOffset:0
										  threadsPerThreadgroup:tgC];
				}
			}
		}
	}

public:
	bool init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib, const SparseFluidVdbConfig& c ) {
		auto clearBuffers = [&]() noexcept {
			bufObstacles = nil;
			for ( uint32_t lv = 0u; lv < 4u; ++lv ) {
				bufStencil[lv] = nil;
				bufStencilTmp[lv] = nil;
				bufRhs[lv] = nil;
				bufX[lv] = nil;
				bufXTmp[lv] = nil;
			}
			bufR = nil;
			bufZ = nil;
			bufZTmp = nil;
			bufD = nil;
			bufQ = nil;
			bufBrickPartials = nil;
			bufScalars = nil;
		};
		if ( !dev || !q || !lib || c.maxActiveBricks == 0u ) {
			clearBuffers();
			return false;
		}
		gpu = dev;
		queue = q;
		cfg = c;
		loadedObstacles = 0u;
		brickPoolOverflowCount_ = 0u;

		pBuildL0 = makePipe( gpu, lib, "vdbBuildCutCellStencilL0" );
		pCoarsenFaces = makePipe( gpu, lib, "vdbMgpcgCoarsenFaces" );
		pCoarsenDiag = makePipe( gpu, lib, "vdbMgpcgCoarsenDiag" );
		pSmoothL0 = makePipe( gpu, lib, "vdbMgpcgSmoothRbSramL0" );
		pSmoothCoarse = makePipe( gpu, lib, "vdbMgpcgSmoothCoarse" );
		pRestrict = makePipe( gpu, lib, "vdbMgpcgRestrict" );
		pProlongate = makePipe( gpu, lib, "vdbMgpcgProlongate" );
		pApplyADot = makePipe( gpu, lib, "vdbMgpcgApplyAAndDot" );
		pDotPairs = makePipe( gpu, lib, "vdbMgpcgDotPairs" );
		pReduceScalars = makePipe( gpu, lib, "vdbMgpcgReduceScalars" );
		pPcgVectors = makePipe( gpu, lib, "vdbMgpcgPcgVectors" );
		pJacobiRef = makePipe( gpu, lib, "vdbJacobiStepReference" );
		pProjectVel = makePipe( gpu, lib, "vdbProjectCutCellVelocity" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		bufObstacles = [gpu
			newBufferWithLength:std::max<uint32_t>( 1u, cfg.maxSolidObstacles ) * sizeof( VdbSolidObstacleGpu )
						options:shrd];
		for ( uint32_t lv = 0u; lv < 4u; ++lv ) {
			const uint32_t dim = 8u >> lv;
			const size_t cells = size_t( cfg.maxActiveBricks ) * size_t( dim * dim * dim );
			bufStencil[lv] =
				[gpu newBufferWithLength:cells * sizeof( VdbVec4 ) options:( lv == 0u ? shrd : priv )];
			bufStencilTmp[lv] = [gpu newBufferWithLength:cells * sizeof( VdbVec4 ) options:priv];
			bufRhs[lv] = [gpu newBufferWithLength:cells * sizeof( float ) options:( lv == 0u ? shrd : priv )];
			bufX[lv] = [gpu newBufferWithLength:cells * sizeof( float ) options:( lv == 0u ? shrd : priv )];
			bufXTmp[lv] = [gpu newBufferWithLength:cells * sizeof( float ) options:priv];
		}
		const size_t l0Cells = size_t( cfg.maxActiveBricks ) * size_t( kVdbBrickVoxelCount );
		bufR = [gpu newBufferWithLength:l0Cells * sizeof( float ) options:shrd];
		bufZ = [gpu newBufferWithLength:l0Cells * sizeof( float ) options:priv];
		bufZTmp = [gpu newBufferWithLength:l0Cells * sizeof( float ) options:priv];
		bufD = [gpu newBufferWithLength:l0Cells * sizeof( float ) options:priv];
		bufQ = [gpu newBufferWithLength:l0Cells * sizeof( float ) options:priv];
		bufBrickPartials = [gpu newBufferWithLength:cfg.maxActiveBricks * sizeof( VdbVec2 ) options:priv];
		bufScalars = [gpu newBufferWithLength:sizeof( VdbPcgScalarsGpu ) options:shrd];

		bool allBuffersValid = ( bufObstacles != nil && bufR != nil && bufZ != nil && bufZTmp != nil &&
								 bufD != nil && bufQ != nil && bufBrickPartials != nil && bufScalars != nil );
		for ( uint32_t lv = 0u; lv < 4u && allBuffersValid; ++lv ) {
			if ( bufStencil[lv] == nil || bufStencilTmp[lv] == nil || bufRhs[lv] == nil || bufX[lv] == nil ||
				 bufXTmp[lv] == nil ) {
				allBuffersValid = false;
			}
		}
		if ( !allBuffersValid ) {
			clearBuffers();
			return false;
		}
		return true;
	}

	void uploadObstacles( std::span<const VdbSolidObstacleGpu> obs ) {
		require( obs.size() <= cfg.maxSolidObstacles, "VDB solid obstacle count exceeds maxSolidObstacles" );
		loadedObstacles = uint32_t( obs.size() );
		if ( !obs.empty() ) {
			std::memcpy( bufObstacles.contents, obs.data(), obs.size() * sizeof( VdbSolidObstacleGpu ) );
		}
	}

	void encodeBuildHierarchy( id<MTLComputeCommandEncoder> enc, id<MTLBuffer> bufBrickTable,
							   id<MTLBuffer> bufActiveBricks, id<MTLBuffer> bufIndirect,
							   id<MTLBuffer> bufVelDivA, id<MTLBuffer> bufExpansionScratch,
							   const VdbSimParams& p ) const {
		const MTLSize tgL0 = MTLSizeMake( 8, 8, 4 );
		const uint32_t activeObs = cfg.enableCutCellObstacles ? loadedObstacles : 0u;
		const VdbMgpcgParams mg0 = makeVdbMgpcgParams( 0u, activeObs, cfg.maxActiveBricks, p.voxelDxM );
		[enc setComputePipelineState:pBuildL0];
		[enc setBuffer:bufBrickTable offset:0 atIndex:0];
		[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
		[enc setBuffer:bufIndirect offset:0 atIndex:2];
		[enc setBuffer:bufVelDivA offset:0 atIndex:3];
		[enc setBuffer:bufExpansionScratch offset:0 atIndex:4];
		[enc setBuffer:bufObstacles offset:0 atIndex:5];
		[enc setBuffer:bufStencil[0] offset:0 atIndex:6];
		[enc setBuffer:bufRhs[0] offset:0 atIndex:7];
		[enc setBytes:&p length:sizeof( p ) atIndex:8];
		[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
							   indirectBufferOffset:0
							  threadsPerThreadgroup:tgL0];

		const uint32_t maxLv = std::clamp( cfg.mgpcgLevels, 2u, 4u );
		for ( uint32_t lv = 0u; lv + 1u < maxLv; ++lv ) {
			const VdbMgpcgParams fineMg =
				makeVdbMgpcgParams( lv, activeObs, cfg.maxActiveBricks, p.voxelDxM );
			const VdbMgpcgParams coarseMg =
				makeVdbMgpcgParams( lv + 1u, activeObs, cfg.maxActiveBricks, p.voxelDxM );
			const uint32_t cDim = coarseMg.cellDimPerBrick;
			const MTLSize tgC = MTLSizeMake( std::max( 32u, cDim * cDim * cDim ), 1, 1 );

			[enc setComputePipelineState:pCoarsenFaces];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufStencil[lv] offset:0 atIndex:3];
			[enc setBuffer:bufStencilTmp[lv + 1u] offset:0 atIndex:4];
			[enc setBytes:&p length:sizeof( p ) atIndex:5];
			[enc setBytes:&fineMg length:sizeof( fineMg ) atIndex:6];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgC];

			[enc setComputePipelineState:pCoarsenDiag];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufStencilTmp[lv + 1u] offset:0 atIndex:3];
			[enc setBuffer:bufStencil[lv + 1u] offset:0 atIndex:4];
			[enc setBytes:&p length:sizeof( p ) atIndex:5];
			[enc setBytes:&coarseMg length:sizeof( coarseMg ) atIndex:6];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgC];
		}
	}

	// Non-blocking command-buffer encoding of 4-level Matrix-Free SRAM MGPCG (0 CPU syncs inside frame loop!).
	void encodeSolveMgpcg( id<MTLCommandBuffer> cmd, id<MTLBuffer> bufBrickTable,
						   id<MTLBuffer> bufActiveBricks, id<MTLBuffer> bufIndirect, id<MTLBuffer> bufVelDivA,
						   id<MTLBuffer> bufExpansionScratch, const VdbSimParams& p, uint32_t pcgIters,
						   bool rebuildHierarchy = true, bool projectVelocity = true ) const {
		require( cmd != nil, "SparseVdbMgpcgSolverGpu command buffer unavailable" );
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( rebuildHierarchy ) {
				encodeBuildHierarchy( enc, bufBrickTable, bufActiveBricks, bufIndirect, bufVelDivA,
									  bufExpansionScratch, p );
			}
			const MTLSize tgL0 = MTLSizeMake( 8, 8, 4 );
			const MTLSize tgOneGroup = MTLSizeMake( 1, 1, 1 );
			const MTLSize tgReduce = MTLSizeMake( 256, 1, 1 );
			const uint32_t activeObs = cfg.enableCutCellObstacles ? loadedObstacles : 0u;
			VdbMgpcgParams mg0 = makeVdbMgpcgParams( 0u, activeObs, cfg.maxActiveBricks, p.voxelDxM );
			VdbMgpcgParams redMg = mg0;
			redMg.omega = -std::max( 0.f, cfg.mgpcgTolerance );

			// 0. Init x = 0, r = b, z = 0, d = 0.
			mg0.pcgMode = 0u;
			[enc setComputePipelineState:pPcgVectors];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufScalars offset:0 atIndex:2];
			[enc setBuffer:bufRhs[0] offset:0 atIndex:3];
			[enc setBuffer:bufX[0] offset:0 atIndex:4];
			[enc setBuffer:bufR offset:0 atIndex:5];
			[enc setBuffer:bufZ offset:0 atIndex:6];
			[enc setBuffer:bufD offset:0 atIndex:7];
			[enc setBuffer:bufQ offset:0 atIndex:8];
			[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgL0];

			// 1. Precondition z = M^-1 r.
			encodeVCycle( enc, bufBrickTable, bufActiveBricks, bufIndirect, bufR, bufZ, bufZTmp, p,
						  cfg.mgpcgLevels );

			// 2. Initial dot(r, z) and dot(r, r) = rhsNormSq; copy d = z.
			[enc setComputePipelineState:pDotPairs];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufR offset:0 atIndex:2];
			[enc setBuffer:bufZ offset:0 atIndex:3];
			[enc setBuffer:bufBrickPartials offset:0 atIndex:4];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgL0];

			redMg.pcgMode = 0u;
			[enc setComputePipelineState:pReduceScalars];
			[enc setBuffer:bufIndirect offset:0 atIndex:0];
			[enc setBuffer:bufBrickPartials offset:0 atIndex:1];
			[enc setBuffer:bufScalars offset:0 atIndex:2];
			[enc setBytes:&redMg length:sizeof( redMg ) atIndex:3];
			[enc dispatchThreadgroups:tgOneGroup threadsPerThreadgroup:tgReduce];

			mg0.pcgMode = 2u; // d = z
			[enc setComputePipelineState:pPcgVectors];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufScalars offset:0 atIndex:2];
			[enc setBuffer:bufRhs[0] offset:0 atIndex:3];
			[enc setBuffer:bufX[0] offset:0 atIndex:4];
			[enc setBuffer:bufR offset:0 atIndex:5];
			[enc setBuffer:bufZ offset:0 atIndex:6];
			[enc setBuffer:bufD offset:0 atIndex:7];
			[enc setBuffer:bufQ offset:0 atIndex:8];
			[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgL0];

			// 3. PCG iterations (100% GPU-resident!).
			for ( uint32_t it = 0u; it < pcgIters; ++it ) {
				// q = A * d, dot(d, q)
				[enc setComputePipelineState:pApplyADot];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[0] offset:0 atIndex:3];
				[enc setBuffer:bufD offset:0 atIndex:4];
				[enc setBuffer:bufQ offset:0 atIndex:5];
				[enc setBuffer:bufBrickPartials offset:0 atIndex:6];
				[enc setBytes:&p length:sizeof( p ) atIndex:7];
				[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:8];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];

				redMg.pcgMode = 1u;
				[enc setComputePipelineState:pReduceScalars];
				[enc setBuffer:bufIndirect offset:0 atIndex:0];
				[enc setBuffer:bufBrickPartials offset:0 atIndex:1];
				[enc setBuffer:bufScalars offset:0 atIndex:2];
				[enc setBytes:&redMg length:sizeof( redMg ) atIndex:3];
				[enc dispatchThreadgroups:tgOneGroup threadsPerThreadgroup:tgReduce];

				// x += alpha * d; r -= alpha * q; z = 0
				mg0.pcgMode = 1u;
				[enc setComputePipelineState:pPcgVectors];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
				[enc setBuffer:bufIndirect offset:0 atIndex:1];
				[enc setBuffer:bufScalars offset:0 atIndex:2];
				[enc setBuffer:bufRhs[0] offset:0 atIndex:3];
				[enc setBuffer:bufX[0] offset:0 atIndex:4];
				[enc setBuffer:bufR offset:0 atIndex:5];
				[enc setBuffer:bufZ offset:0 atIndex:6];
				[enc setBuffer:bufD offset:0 atIndex:7];
				[enc setBuffer:bufQ offset:0 atIndex:8];
				[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];

				// z = M^-1 r
				encodeVCycle( enc, bufBrickTable, bufActiveBricks, bufIndirect, bufR, bufZ, bufZTmp, p,
							  cfg.mgpcgLevels );

				// dot(r, z) & dot(r, r)
				[enc setComputePipelineState:pDotPairs];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
				[enc setBuffer:bufIndirect offset:0 atIndex:1];
				[enc setBuffer:bufR offset:0 atIndex:2];
				[enc setBuffer:bufZ offset:0 atIndex:3];
				[enc setBuffer:bufBrickPartials offset:0 atIndex:4];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];

				redMg.pcgMode = 2u;
				[enc setComputePipelineState:pReduceScalars];
				[enc setBuffer:bufIndirect offset:0 atIndex:0];
				[enc setBuffer:bufBrickPartials offset:0 atIndex:1];
				[enc setBuffer:bufScalars offset:0 atIndex:2];
				[enc setBytes:&redMg length:sizeof( redMg ) atIndex:3];
				[enc dispatchThreadgroups:tgOneGroup threadsPerThreadgroup:tgReduce];

				// d = z + beta * d
				mg0.pcgMode = 3u;
				[enc setComputePipelineState:pPcgVectors];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
				[enc setBuffer:bufIndirect offset:0 atIndex:1];
				[enc setBuffer:bufScalars offset:0 atIndex:2];
				[enc setBuffer:bufRhs[0] offset:0 atIndex:3];
				[enc setBuffer:bufX[0] offset:0 atIndex:4];
				[enc setBuffer:bufR offset:0 atIndex:5];
				[enc setBuffer:bufZ offset:0 atIndex:6];
				[enc setBuffer:bufD offset:0 atIndex:7];
				[enc setBuffer:bufQ offset:0 atIndex:8];
				[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
			}

			if ( projectVelocity && bufVelDivA != nil ) {
				[enc setComputePipelineState:pProjectVel];
				[enc setBuffer:bufBrickTable offset:0 atIndex:0];
				[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
				[enc setBuffer:bufIndirect offset:0 atIndex:2];
				[enc setBuffer:bufStencil[0] offset:0 atIndex:3];
				[enc setBuffer:bufX[0] offset:0 atIndex:4];
				[enc setBuffer:bufVelDivA offset:0 atIndex:5];
				[enc setBytes:&p length:sizeof( p ) atIndex:6];
				[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:7];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
			}
		} );
	}

	// Solve A * x = b using 4-level Matrix-Free SRAM MGPCG (0 CPU syncs inside PCG loop!) and optionally
	// project vel.
	double solveMgpcg( id<MTLBuffer> bufBrickTable, id<MTLBuffer> bufActiveBricks, id<MTLBuffer> bufIndirect,
					   id<MTLBuffer> bufVelDivA, id<MTLBuffer> bufExpansionScratch, const VdbSimParams& p,
					   uint32_t pcgIters, bool rebuildHierarchy = true, bool projectVelocity = true ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeSolveMgpcg( cmd, bufBrickTable, bufActiveBricks, bufIndirect, bufVelDivA, bufExpansionScratch, p,
						  pcgIters, rebuildHierarchy, projectVelocity );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "SparseVdbMgpcgSolverGpu failed" );
		if ( bufIndirect != nil && bufIndirect.storageMode == MTLStorageModeShared ) {
			brickPoolOverflowCount_ = readBrickPoolOverflowCount( bufIndirect );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] static uint32_t readBrickPoolOverflowCount( id<MTLBuffer> bufIndirect ) noexcept {
		if ( bufIndirect == nil || bufIndirect.storageMode != MTLStorageModeShared ||
			 bufIndirect.length < sizeof( VdbIndirectDispatch ) ) {
			return 0u;
		}
		VdbIndirectDispatch ind{};
		std::memcpy( &ind, bufIndirect.contents, sizeof( ind ) );
		return ind.overflowCount;
	}

	[[nodiscard]] uint32_t brickPoolOverflowCount() const noexcept { return brickPoolOverflowCount_; }

	// Run plain weighted Jacobi reference on the EXACT same built Level-0 stencil & RHS for apples-to-apples
	// comparison.
	double runJacobiReference( id<MTLBuffer> bufBrickTable, id<MTLBuffer> bufActiveBricks,
							   id<MTLBuffer> bufIndirect, const VdbSimParams& p, uint32_t jacobiIters,
							   float omega = 0.6667f ) {
		const MTLSize tgL0 = MTLSizeMake( 8, 8, 4 );
		const uint32_t activeObs = cfg.enableCutCellObstacles ? loadedObstacles : 0u;
		VdbMgpcgParams mg0 =
			makeVdbMgpcgParams( 0u, activeObs, cfg.maxActiveBricks, p.voxelDxM, 1u, omega );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			// Zero bufX[0]
			mg0.pcgMode = 0u;
			[enc setComputePipelineState:pPcgVectors];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufScalars offset:0 atIndex:2];
			[enc setBuffer:bufRhs[0] offset:0 atIndex:3];
			[enc setBuffer:bufX[0] offset:0 atIndex:4];
			[enc setBuffer:bufR offset:0 atIndex:5];
			[enc setBuffer:bufZ offset:0 atIndex:6];
			[enc setBuffer:bufD offset:0 atIndex:7];
			[enc setBuffer:bufQ offset:0 atIndex:8];
			[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:9];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgL0];

			id<MTLBuffer> src = bufX[0];
			id<MTLBuffer> dst = bufXTmp[0];
			[enc setComputePipelineState:pJacobiRef];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufStencil[0] offset:0 atIndex:3];
			[enc setBuffer:bufRhs[0] offset:0 atIndex:4];
			[enc setBytes:&p length:sizeof( p ) atIndex:7];
			[enc setBytes:&mg0 length:sizeof( mg0 ) atIndex:8];
			for ( uint32_t it = 0u; it < jacobiIters; ++it ) {
				[enc setBuffer:src offset:0 atIndex:5];
				[enc setBuffer:dst offset:0 atIndex:6];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
				std::swap( src, dst );
			}
			// If odd iterations ended in bufXTmp[0], run one more or ensure jacobiIters is even.
			if ( src != bufX[0] ) {
				[enc setBuffer:src offset:0 atIndex:5];
				[enc setBuffer:bufX[0] offset:0 atIndex:6];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgL0];
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "vdbJacobiStepReference failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] VdbPcgScalarsGpu readScalars() const noexcept {
		VdbPcgScalarsGpu out{};
		std::memcpy( &out, bufScalars.contents, sizeof( out ) );
		return out;
	}

	// Host-side exact residual oracle ||b - A * x||_2 / ||b||_2 over all active bricks (independent of GPU
	// reductions!).
	[[nodiscard]] double computeRelativeResidualHost( const uint32_t* brickTable,
													  const VdbActiveBrickInfo* activeBricks,
													  uint32_t activeBrickCount,
													  const VdbSimParams& p ) const noexcept {
		const auto* st = static_cast<const VdbVec4*>( bufStencil[0].contents );
		const auto* rhs = static_cast<const float*>( bufRhs[0].contents );
		const auto* x = static_cast<const float*>( bufX[0].contents );
		const int32_t dimX = int32_t( p.brickDimX * 8u );
		const int32_t dimY = int32_t( p.brickDimY * 8u );
		const int32_t dimZ = int32_t( p.brickDimZ * 8u );

		auto loadX = [&]( int32_t gx, int32_t gy, int32_t gz ) noexcept -> float {
			if ( gx < 0 || gy < 0 || gz < 0 || gx >= dimX || gy >= dimY || gz >= dimZ ) {
				return 0.f;
			}
			const uint32_t slot = brickTable[detail::vdbCoarseIndex(
				uint32_t( gx ) >> 3u, uint32_t( gy ) >> 3u, uint32_t( gz ) >> 3u, p.brickDimX, p.brickDimY )];
			if ( slot == kVdbEmptyBrick || slot >= p.maxActiveBricks ) {
				return 0.f;
			}
			return x[detail::vdbPoolVoxelOffset( slot, uint32_t( gx ) & 7u, uint32_t( gy ) & 7u,
												 uint32_t( gz ) & 7u )];
		};
		auto loadSt = [&]( int32_t gx, int32_t gy, int32_t gz ) noexcept -> VdbVec4 {
			if ( gx < 0 || gy < 0 || gz < 0 || gx >= dimX || gy >= dimY || gz >= dimZ ) {
				return VdbVec4{ 0.f, 0.f, 0.f, 0.f };
			}
			const uint32_t slot = brickTable[detail::vdbCoarseIndex(
				uint32_t( gx ) >> 3u, uint32_t( gy ) >> 3u, uint32_t( gz ) >> 3u, p.brickDimX, p.brickDimY )];
			if ( slot == kVdbEmptyBrick || slot >= p.maxActiveBricks ) {
				return VdbVec4{ 0.f, 0.f, 0.f, 0.f };
			}
			return st[detail::vdbPoolVoxelOffset( slot, uint32_t( gx ) & 7u, uint32_t( gy ) & 7u,
												  uint32_t( gz ) & 7u )];
		};

		double r2 = 0.0;
		double b2 = 0.0;
		for ( uint32_t b = 0u; b < activeBrickCount; ++b ) {
			const auto& info = activeBricks[b];
			const uint32_t slot = info.brickSlot;
			for ( uint32_t lz = 0u; lz < 8u; ++lz ) {
				for ( uint32_t ly = 0u; ly < 8u; ++ly ) {
					for ( uint32_t lx = 0u; lx < 8u; ++lx ) {
						const uint32_t off = detail::vdbPoolVoxelOffset( slot, lx, ly, lz );
						const VdbVec4 s = st[off];
						if ( s.w <= 1.e-6f ) {
							continue;
						}
						const int32_t gx = int32_t( info.bx * 8u + lx );
						const int32_t gy = int32_t( info.by * 8u + ly );
						const int32_t gz = int32_t( info.bz * 8u + lz );
						const float wMx = loadSt( gx - 1, gy, gz ).x;
						const float wMy = loadSt( gx, gy - 1, gz ).y;
						const float wMz = loadSt( gx, gy, gz - 1 ).z;
						const float ax = s.w * x[off] - s.x * loadX( gx + 1, gy, gz ) -
										 wMx * loadX( gx - 1, gy, gz ) - s.y * loadX( gx, gy + 1, gz ) -
										 wMy * loadX( gx, gy - 1, gz ) - s.z * loadX( gx, gy, gz + 1 ) -
										 wMz * loadX( gx, gy, gz - 1 );
						const double ri = double( rhs[off] ) - double( ax );
						r2 += ri * ri;
						b2 += double( rhs[off] ) * double( rhs[off] );
					}
				}
			}
		}
		return ( b2 > 1.e-30 ) ? std::sqrt( r2 / b2 ) : std::sqrt( r2 );
	}
};

} // namespace engine::physics::fluids::frontier
#endif // defined( __OBJC__ ) && defined( __APPLE__ )
