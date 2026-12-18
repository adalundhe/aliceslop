#pragma once
// Host C++20 Controller, Strict Config Schema, Multi-Core 2nd-Order MUSCL/Kurganov-Tadmor Solver,
// PhysicalFieldBus Publisher (VelocityAndPressurePort + ThermalAndPhasePort), & Metal 3.1 GPU Runner
// for the Obstacle-Aware 3D Compressible Blast & Acoustic Overpressure Solver.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Frontier/CompressibleBlastField.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

struct CompressibleBlastFieldConfig {
	uint32_t gridDimX = 64u;
	uint32_t gridDimY = 64u;
	uint32_t gridDimZ = 32u;
	uint32_t maxObstacles = 64u;
	uint32_t maxProbes = 256u;

	float gridDxM = 0.25f;
	float cflNumber = 0.72f;
	float maxDtS = 0.0005f;
	float gamma = kBlastGammaAir;
	float ambientPressurePa = kBlastStdAtmPa;
	float ambientDensityKgM3 = kBlastAmbientAirDensityKgM3;
	float ambientTempK = kBlastAmbientTempK;
	float gasConstantR = kBlastDryAirGasConstant;
	float minDensityKgM3 = 0.05f;
	float minPressurePa = 1000.0f;
	float acousticDampingPerS = 0.05f;
	float slopeLimiterBeta = 1.0f;
	bool useSecondOrderMuscl = true;
	bool rigidFloorDefault = true;

	float glassShatterPa = 4000.0f;
	float structuralDamagePa = 35000.0f;
	float eardrumRupturePa = 34500.0f;

	[[nodiscard]] static engine::core::ConfigResult<CompressibleBlastFieldConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CompressibleBlastFieldConfig c{};
		c.gridDimX = r.requireUint( "grid_dim_x", 4u, 1024u );
		c.gridDimY = r.requireUint( "grid_dim_y", 4u, 1024u );
		c.gridDimZ = r.requireUint( "grid_dim_z", 4u, 1024u );
		if ( r.ok() && uint64_t( c.gridDimX ) * uint64_t( c.gridDimY ) * uint64_t( c.gridDimZ ) >
						   ( uint64_t( 1 ) << 28 ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid_dim_z",
					"CompressibleBlastField grid exceeds safe cell capacity" );
		}
		c.maxObstacles = r.requireUint( "max_obstacles", 1u, 4096u );
		c.maxProbes = r.requireUint( "max_probes", 1u, 65536u );
		c.gridDxM = r.requireFloat( "grid_dx_m", 0.01f, 10.0f );
		c.cflNumber = r.requireFloat( "cfl_number", 0.05f, 0.95f );
		c.maxDtS = r.requireFloat( "max_dt_s", 1.0e-6f, 0.02f );
		c.gamma = r.requireFloat( "gamma", 1.05f, 2.0f );
		c.ambientPressurePa = r.requireFloat( "ambient_pressure_pa", 5000.0f, 500000.0f );
		c.ambientDensityKgM3 = r.requireFloat( "ambient_density_kg_m3", 0.05f, 20.0f );
		c.ambientTempK = r.requireFloat( "ambient_temp_k", 150.0f, 600.0f );
		c.gasConstantR = r.requireFloat( "gas_constant_r", 100.0f, 5000.0f );
		c.minDensityKgM3 = r.requireFloat( "min_density_kg_m3", 1.0e-4f, 1.0f );
		c.minPressurePa = r.requireFloat( "min_pressure_pa", 10.0f, 50000.0f );
		c.acousticDampingPerS = r.requireFloat( "acoustic_damping_per_s", 0.0f, 50.0f );
		c.slopeLimiterBeta = r.requireFloat( "slope_limiter_beta", 0.5f, 2.0f );
		c.useSecondOrderMuscl = r.requireBool( "use_second_order_muscl" );
		c.rigidFloorDefault = r.requireBool( "rigid_floor_default" );
		c.glassShatterPa = r.requireFloat( "glass_shatter_pa", 100.0f, 500000.0f );
		c.structuralDamagePa = r.requireFloat( "structural_damage_pa", 500.0f, 5000000.0f );
		c.eardrumRupturePa = r.requireFloat( "eardrum_rupture_pa", 500.0f, 500000.0f );
		if ( r.ok() && c.minDensityKgM3 >= c.ambientDensityKgM3 ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_density_kg_m3",
					"min_density_kg_m3 must be < ambient_density_kg_m3" );
		}
		if ( r.ok() && c.minPressurePa >= c.ambientPressurePa ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_pressure_pa",
					"min_pressure_pa must be < ambient_pressure_pa" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CompressibleBlastFieldConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CompressibleBlastFieldConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CompressibleBlastFieldConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CompressibleBlastFieldConfig>( "Physics/Frontier/CompressibleBlastField" );
	}
};

struct BlastDamageAssessment {
	float peakOverpressurePa = 0.0f;
	float positiveImpulsePaS = 0.0f;
	float acousticSplDb = 0.0f;
	bool glassShattered = false;
	bool structuralDamaged = false;
	bool eardrumRuptured = false;
};

[[nodiscard]] inline BlastDamageAssessment
assessBlastDamage( const BlastProbeSample& sample, const CompressibleBlastFieldConfig& cfg ) noexcept {
	BlastDamageAssessment out{};
	out.peakOverpressurePa = sample.peakOverpressurePa;
	out.positiveImpulsePaS = sample.positiveImpulsePaS;
	out.acousticSplDb = sample.acousticSplDb;
	out.glassShattered = sample.peakOverpressurePa >= cfg.glassShatterPa;
	out.structuralDamaged = sample.peakOverpressurePa >= cfg.structuralDamagePa;
	out.eardrumRuptured = sample.peakOverpressurePa >= cfg.eardrumRupturePa;
	return out;
}

[[nodiscard]] inline BlastSimParams makeBlastSimParams( const CompressibleBlastFieldConfig& cfg,
														BlastVec3 originM, uint32_t obstacleCount,
														uint32_t probeCount, float dtS, uint32_t stepIndex = 0u,
														uint32_t boundaryModeOverride = 0xFFFFFFFFu ) noexcept {
	BlastSimParams p{};
	p.dimX = cfg.gridDimX;
	p.dimY = cfg.gridDimY;
	p.dimZ = cfg.gridDimZ;
	p.obstacleCount = obstacleCount;
	p.probeCount = probeCount;
	p.stepIndex = stepIndex;
	p.boundaryMode = ( boundaryModeOverride != 0xFFFFFFFFu )
						 ? boundaryModeOverride
						 : ( cfg.rigidFloorDefault ? uint32_t( BlastBoundaryRigidFloor )
												   : uint32_t( BlastBoundaryOpenAll ) );
	p.rkStage = 0u;
	p.originX = originM.x;
	p.originY = originM.y;
	p.originZ = originM.z;
	p.dxM = cfg.gridDxM;
	p.invDxM = 1.0f / std::max( 1.0e-5f, cfg.gridDxM );
	p.dtS = std::clamp( dtS, 1.0e-6f, cfg.maxDtS );
	p.cflNumber = cfg.cflNumber;
	p.gamma = cfg.gamma;
	p.ambientPressurePa = cfg.ambientPressurePa;
	p.ambientDensityKgM3 = cfg.ambientDensityKgM3;
	p.ambientTempK = cfg.ambientTempK;
	p.gasConstantR = cfg.gasConstantR;
	p.minDensityKgM3 = cfg.minDensityKgM3;
	p.minPressurePa = cfg.minPressurePa;
	p.acousticDampingPerS = cfg.acousticDampingPerS;
	p.slopeLimiterBeta = cfg.slopeLimiterBeta;
	p.glassShatterPa = cfg.glassShatterPa;
	p.structuralDamagePa = cfg.structuralDamagePa;
	p.eardrumRupturePa = cfg.eardrumRupturePa;
	p.useSecondOrderMuscl = cfg.useSecondOrderMuscl ? 1u : 0u;
	return p;
}

[[nodiscard]] inline BlastObstacleGpu makeBlastBoxObstacle( BlastVec3 centerM, BlastVec3 halfExtentsM,
															float reflectivity = 1.0f ) noexcept {
	uint32_t typeBits = BlastObstacleBox;
	float typeF = 0.0f;
	std::memcpy( &typeF, &typeBits, sizeof( typeF ) );
	BlastObstacleGpu ob{};
	ob.p0AndType = BlastVec4{ centerM.x, centerM.y, centerM.z, typeF };
	ob.p1AndRadius = BlastVec4{ halfExtentsM.x, halfExtentsM.y, halfExtentsM.z, 0.0f };
	ob.flags = BlastVec4{ 1.0f, std::clamp( reflectivity, 0.0f, 1.0f ), 0.0f, 0.0f };
	return ob;
}

[[nodiscard]] inline BlastObstacleGpu makeBlastSphereObstacle( BlastVec3 centerM, float radiusM,
															   float reflectivity = 1.0f ) noexcept {
	uint32_t typeBits = BlastObstacleSphere;
	float typeF = 0.0f;
	std::memcpy( &typeF, &typeBits, sizeof( typeF ) );
	BlastObstacleGpu ob{};
	ob.p0AndType = BlastVec4{ centerM.x, centerM.y, centerM.z, typeF };
	ob.p1AndRadius = BlastVec4{ 0.0f, 0.0f, 0.0f, std::max( 1.0e-4f, radiusM ) };
	ob.flags = BlastVec4{ 1.0f, std::clamp( reflectivity, 0.0f, 1.0f ), 0.0f, 0.0f };
	return ob;
}

[[nodiscard]] inline BlastObstacleGpu makeBlastCylinderObstacle( BlastVec3 centerM, float radiusM,
																 float halfHeightM,
																 float reflectivity = 1.0f ) noexcept {
	uint32_t typeBits = BlastObstacleCylinderZ;
	float typeF = 0.0f;
	std::memcpy( &typeF, &typeBits, sizeof( typeF ) );
	BlastObstacleGpu ob{};
	ob.p0AndType = BlastVec4{ centerM.x, centerM.y, centerM.z, typeF };
	ob.p1AndRadius = BlastVec4{ 0.0f, 0.0f, std::max( 1.0e-4f, halfHeightM ), std::max( 1.0e-4f, radiusM ) };
	ob.flags = BlastVec4{ 1.0f, std::clamp( reflectivity, 0.0f, 1.0f ), 0.0f, 0.0f };
	return ob;
}

[[nodiscard]] inline BlastObstacleGpu makeBlastPlaneObstacle( BlastVec3 unitNormal, float offsetD,
															  float reflectivity = 1.0f ) noexcept {
	uint32_t typeBits = BlastObstaclePlane;
	float typeF = 0.0f;
	std::memcpy( &typeF, &typeBits, sizeof( typeF ) );
	BlastObstacleGpu ob{};
	ob.p0AndType = BlastVec4{ 0.0f, 0.0f, 0.0f, typeF };
	ob.p1AndRadius = BlastVec4{ unitNormal.x, unitNormal.y, unitNormal.z, offsetD };
	ob.flags = BlastVec4{ 1.0f, std::clamp( reflectivity, 0.0f, 1.0f ), 0.0f, 0.0f };
	return ob;
}

[[nodiscard]] inline BlastSourceGpu
makeBlastDetonation( BlastVec3 epicenterM, float coreRadiusM, float peakOverpressurePa,
					 float fireballTempExcessK = 1200.0f, float outwardVelMps = 0.0f, float densityRatio = 1.0f,
					 BlastDetonationProfile profile = BlastProfileGaussian ) noexcept {
	BlastSourceGpu s{};
	s.posAndRadiusM = BlastVec4{ epicenterM.x, epicenterM.y, epicenterM.z, std::max( 1.0e-3f, coreRadiusM ) };
	s.energyAndOverpressure =
		BlastVec4{ std::max( 0.0f, peakOverpressurePa ), std::max( 0.0f, fireballTempExcessK ), outwardVelMps,
				   std::max( 0.25f, densityRatio ) };
	s.flags = BlastVec4{ 1.0f, float( profile ), 0.0f, 0.0f };
	return s;
}

[[nodiscard]] inline BlastProbeGpu makeBlastProbe( BlastVec3 posM, BlastVec3 normal = { 0.0f, 0.0f, 1.0f },
												   float customThresholdPa = 0.0f ) noexcept {
	BlastProbeGpu pr{};
	pr.posAndThresholdPa = BlastVec4{ posM.x, posM.y, posM.z, customThresholdPa };
	pr.normalAndActive = BlastVec4{ normal.x, normal.y, normal.z, 1.0f };
	return pr;
}

// ===========================================================================
// CompressibleBlastFieldSolver — Multi-Core CPU 2nd-Order MUSCL-KT Solver +
// PhysicalFieldBus Publisher (VelocityAndPressurePort & ThermalAndPhasePort)
// ===========================================================================
class CompressibleBlastFieldSolver {
	CompressibleBlastFieldConfig cfg_{};
	BlastVec3 originM_{ 0.0f, 0.0f, 0.0f };
	uint32_t boundaryMode_ = BlastBoundaryRigidFloor;
	uint32_t stepIndex_ = 0u;
	float simTimeS_ = 0.0f;

	std::vector<BlastCellState> stateA_{};
	std::vector<BlastCellState> stateB_{};
	std::vector<BlastObstacleGpu> obstacles_{};

	engine::core::fields::PhysicalFieldBus* boundBus_ = nullptr;
	engine::core::fields::ProducerHandle velPressHandle_ = engine::core::fields::kInvalidProducerHandle;
	engine::core::fields::ProducerHandle thermalHandle_ = engine::core::fields::kInvalidProducerHandle;

	[[nodiscard]] static blast_detail::BlastCons loadCons( const BlastCellState& s ) noexcept {
		return blast_detail::BlastCons{ s.rhoMom.x, s.rhoMom.y, s.rhoMom.z, s.rhoMom.w, s.energyMeta.x };
	}

	[[nodiscard]] static bool isSolid( const BlastCellState& s ) noexcept { return s.energyMeta.w >= 0.5f; }

	[[nodiscard]] blast_detail::BlastPrim fetchPrimOrBoundary( const std::vector<BlastCellState>& st, int x,
															   int y, int z, blast_detail::BlastPrim selfPrim,
															   uint32_t axis, const BlastSimParams& p,
															   bool& outSolid,
															   float& outReflectivity ) const noexcept {
		if ( x < 0 || y < 0 || z < 0 || x >= int( p.dimX ) || y >= int( p.dimY ) || z >= int( p.dimZ ) ) {
			const bool reflFloor = ( p.boundaryMode == BlastBoundaryRigidFloor ) && ( z < 0 );
			const bool closedWall = ( p.boundaryMode == BlastBoundaryClosedChamber );
			if ( reflFloor || closedWall ) {
				outSolid = true;
				outReflectivity = 1.0f;
				return blast_detail::blastReflectPrimAxis( selfPrim, axis, 1.0f );
			}
			outSolid = false;
			outReflectivity = 0.0f;
			return selfPrim;
		}
		const BlastCellState& n =
			st[blast_detail::blastCellIdx( uint32_t( x ), uint32_t( y ), uint32_t( z ), p.dimX, p.dimY )];
		if ( isSolid( n ) ) {
			outSolid = true;
			outReflectivity = blast_detail::blastSolidReflectivity( n );
			return blast_detail::blastReflectPrimAxis( selfPrim, axis, outReflectivity );
		}
		outSolid = false;
		outReflectivity = 0.0f;
		return blast_detail::blastConsToPrim( loadCons( n ), p.gamma, p.minDensityKgM3, p.minPressurePa );
	}

	[[nodiscard]] static blast_detail::BlastPrim computeSlope( blast_detail::BlastPrim wM, bool solidM,
															   blast_detail::BlastPrim wC,
															   blast_detail::BlastPrim wP, bool solidP,
															   const BlastSimParams& p ) noexcept {
		(void)solidM;
		(void)solidP;
		if ( p.useSecondOrderMuscl == 0u ) {
			return blast_detail::BlastPrim{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		}
		const float beta = p.slopeLimiterBeta;
		return blast_detail::BlastPrim{
			blast_detail::blastMinmod( wC.rho - wM.rho, wP.rho - wC.rho, beta ),
			blast_detail::blastMinmod( wC.ux - wM.ux, wP.ux - wC.ux, beta ),
			blast_detail::blastMinmod( wC.uy - wM.uy, wP.uy - wC.uy, beta ),
			blast_detail::blastMinmod( wC.uz - wM.uz, wP.uz - wC.uz, beta ),
			blast_detail::blastMinmod( wC.p - wM.p, wP.p - wC.p, beta ),
		};
	}

	[[nodiscard]] static blast_detail::BlastPrim reconstructFace( blast_detail::BlastPrim w,
																  blast_detail::BlastPrim slope, float signHalf,
																  const BlastSimParams& p ) noexcept {
		return blast_detail::BlastPrim{
			std::max( p.minDensityKgM3, w.rho + signHalf * slope.rho ),
			w.ux + signHalf * slope.ux,
			w.uy + signHalf * slope.uy,
			w.uz + signHalf * slope.uz,
			std::max( p.minPressurePa, w.p + signHalf * slope.p ),
		};
	}

	[[nodiscard]] blast_detail::BlastCons faceFlux1D( const std::vector<BlastCellState>& st, int lx, int ly,
													  int lz, int rx, int ry, int rz, uint32_t axis, int sx,
													  int sy, int sz, blast_detail::BlastPrim wL, bool solidL,
													  float reflL, blast_detail::BlastPrim wR, bool solidR,
													  float reflR, const BlastSimParams& p ) const noexcept {
		if ( solidL && solidR ) {
			return blast_detail::BlastCons{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		}
		if ( solidR ) {
			const auto wGhost = blast_detail::blastReflectPrimAxis( wL, axis, reflR );
			return blast_detail::blastKtRusanovFlux( wL, wGhost, axis, p.gamma, p.minDensityKgM3,
													 p.minPressurePa );
		}
		if ( solidL ) {
			const auto wGhost = blast_detail::blastReflectPrimAxis( wR, axis, reflL );
			return blast_detail::blastKtRusanovFlux( wGhost, wR, axis, p.gamma, p.minDensityKgM3,
													 p.minPressurePa );
		}

		bool sLL = false;
		bool sRR = false;
		float rLL = 0.0f;
		float rRR = 0.0f;
		const auto wLL = fetchPrimOrBoundary( st, lx - sx, ly - sy, lz - sz, wL, axis, p, sLL, rLL );
		const auto wRR = fetchPrimOrBoundary( st, rx + sx, ry + sy, rz + sz, wR, axis, p, sRR, rRR );

		const auto slopeL = computeSlope( wLL, sLL, wL, wR, solidR, p );
		const auto slopeR = computeSlope( wL, solidL, wR, wRR, sRR, p );
		const auto faceL = reconstructFace( wL, slopeL, +0.5f, p );
		const auto faceR = reconstructFace( wR, slopeR, -0.5f, p );
		return blast_detail::blastKtRusanovFlux( faceL, faceR, axis, p.gamma, p.minDensityKgM3,
												 p.minPressurePa );
	}

	void runRkStageCpu( const std::vector<BlastCellState>& base, const std::vector<BlastCellState>& eval,
						std::vector<BlastCellState>& out, const BlastSimParams& p,
						uint32_t requestedThreads ) const noexcept {
		const size_t nZ = p.dimZ;
		const size_t nY = p.dimY;
		const size_t nX = p.dimX;
		const float dtOverDx = p.dtS * p.invDxM;

		engine::core::allCoreTeam().parallelForRangesDynamic(
			nZ, 1u,
			[&]( size_t zStart, size_t zEnd, uint32_t ) {
				for ( size_t zz = zStart; zz < zEnd; ++zz ) {
					const int z = int( zz );
					for ( size_t yy = 0u; yy < nY; ++yy ) {
						const int y = int( yy );
						for ( size_t xx = 0u; xx < nX; ++xx ) {
							const int x = int( xx );
							const uint32_t idx = blast_detail::blastCellIdx( uint32_t( xx ), uint32_t( yy ),
																			 uint32_t( zz ), p.dimX, p.dimY );
							const BlastCellState& evalCell = eval[idx];
							const BlastCellState& baseCell = base[idx];
							if ( isSolid( evalCell ) ) {
								out[idx] = baseCell;
								continue;
							}

							const auto uEval = loadCons( evalCell );
							const auto wC = blast_detail::blastConsToPrim( uEval, p.gamma, p.minDensityKgM3,
																		   p.minPressurePa );

							bool sXm = false, sXp = false, sYm = false, sYp = false, sZm = false, sZp = false;
							float rXm = 0.0f, rXp = 0.0f, rYm = 0.0f, rYp = 0.0f, rZm = 0.0f, rZp = 0.0f;
							const auto wXm = fetchPrimOrBoundary( eval, x - 1, y, z, wC, 0u, p, sXm, rXm );
							const auto wXp = fetchPrimOrBoundary( eval, x + 1, y, z, wC, 0u, p, sXp, rXp );
							const auto wYm = fetchPrimOrBoundary( eval, x, y - 1, z, wC, 1u, p, sYm, rYm );
							const auto wYp = fetchPrimOrBoundary( eval, x, y + 1, z, wC, 1u, p, sYp, rYp );
							const auto wZm = fetchPrimOrBoundary( eval, x, y, z - 1, wC, 2u, p, sZm, rZm );
							const auto wZp = fetchPrimOrBoundary( eval, x, y, z + 1, wC, 2u, p, sZp, rZp );

							const auto fxP = faceFlux1D( eval, x, y, z, x + 1, y, z, 0u, 1, 0, 0, wC, false,
														 0.0f, wXp, sXp, rXp, p );
							const auto fxM = faceFlux1D( eval, x - 1, y, z, x, y, z, 0u, 1, 0, 0, wXm, sXm,
														 rXm, wC, false, 0.0f, p );
							const auto fyP = faceFlux1D( eval, x, y, z, x, y + 1, z, 1u, 0, 1, 0, wC, false,
														 0.0f, wYp, sYp, rYp, p );
							const auto fyM = faceFlux1D( eval, x, y - 1, z, x, y, z, 1u, 0, 1, 0, wYm, sYm,
														 rYm, wC, false, 0.0f, p );
							const auto fzP = faceFlux1D( eval, x, y, z, x, y, z + 1, 2u, 0, 0, 1, wC, false,
														 0.0f, wZp, sZp, rZp, p );
							const auto fzM = faceFlux1D( eval, x, y, z - 1, x, y, z, 2u, 0, 0, 1, wZm, sZm,
														 rZm, wC, false, 0.0f, p );

							blast_detail::BlastCons uStep{};
							uStep.rho = uEval.rho - dtOverDx * ( ( fxP.rho - fxM.rho ) + ( fyP.rho - fyM.rho ) +
																 ( fzP.rho - fzM.rho ) );
							uStep.mx = uEval.mx - dtOverDx * ( ( fxP.mx - fxM.mx ) + ( fyP.mx - fyM.mx ) +
															   ( fzP.mx - fzM.mx ) );
							uStep.my = uEval.my - dtOverDx * ( ( fxP.my - fxM.my ) + ( fyP.my - fyM.my ) +
															   ( fzP.my - fzM.my ) );
							uStep.mz = uEval.mz - dtOverDx * ( ( fxP.mz - fxM.mz ) + ( fyP.mz - fyM.mz ) +
															   ( fzP.mz - fzM.mz ) );
							uStep.E = uEval.E -
									  dtOverDx * ( ( fxP.E - fxM.E ) + ( fyP.E - fyM.E ) + ( fzP.E - fzM.E ) );

							blast_detail::BlastCons uNext = uStep;
							if ( p.rkStage > 0u ) {
								const auto u0 = loadCons( baseCell );
								uNext.rho = 0.5f * ( u0.rho + uStep.rho );
								uNext.mx = 0.5f * ( u0.mx + uStep.mx );
								uNext.my = 0.5f * ( u0.my + uStep.my );
								uNext.mz = 0.5f * ( u0.mz + uStep.mz );
								uNext.E = 0.5f * ( u0.E + uStep.E );
							}

							auto wNext = blast_detail::blastConsToPrim( uNext, p.gamma, p.minDensityKgM3,
																		p.minPressurePa );
							if ( p.rkStage > 0u && p.acousticDampingPerS > 0.0f ) {
								const float damp = std::exp( -p.acousticDampingPerS * p.dtS );
								wNext.ux *= damp;
								wNext.uy *= damp;
								wNext.uz *= damp;
								wNext.p = p.ambientPressurePa + ( wNext.p - p.ambientPressurePa ) * damp;
								wNext.rho = std::max( p.minDensityKgM3,
													  p.ambientDensityKgM3 +
														  ( wNext.rho - p.ambientDensityKgM3 ) * damp );
							}
							uNext = blast_detail::blastPrimToCons( wNext, p.gamma, p.minDensityKgM3,
																   p.minPressurePa );

							float peakDp = baseCell.energyMeta.y;
							float posImp = baseCell.energyMeta.z;
							if ( p.rkStage > 0u ) {
								const float dp = wNext.p - p.ambientPressurePa;
								peakDp = std::max( peakDp, dp );
								if ( dp > 0.0f ) {
									posImp += dp * p.dtS;
								}
							}

							BlastCellState cell{};
							cell.rhoMom = BlastVec4{ uNext.rho, uNext.mx, uNext.my, uNext.mz };
							cell.energyMeta = BlastVec4{ uNext.E, peakDp, posImp, 0.0f };
							out[idx] = cell;
						}
					}
				}
			},
			requestedThreads );
	}

	static bool busSampleVelPressure( void* ctx, simd_float3 worldPosM,
									  engine::core::fields::VelocityPressureSample& outSample ) noexcept {
		const auto* self = static_cast<const CompressibleBlastFieldSolver*>( ctx );
		if ( !self || !self->containsPoint( worldPosM ) ) {
			return false;
		}
		const BlastProbeSample pr = self->samplePoint( worldPosM );
		outSample.velX = pr.velX;
		outSample.velY = pr.velY;
		outSample.velZ = pr.velZ;
		outSample.overpressurePa = pr.overpressurePa;
		outSample.temperatureK = pr.temperatureK;
		const float absP =
			std::max( self->cfg_.minPressurePa, self->cfg_.ambientPressurePa + pr.overpressurePa );
		outSample.densityKgM3 = absP / std::max( 1.0f, self->cfg_.gasConstantR * pr.temperatureK );
		outSample.vorticityMagPerS = 0.0f;
		outSample.mediumFlags = engine::core::fields::kMediumGas;
		if ( pr.overpressurePa > 500.0f ) {
			outSample.mediumFlags |= engine::core::fields::kMediumShockFront;
		}
		return true;
	}

	static bool busSampleThermal( void* ctx, simd_float3 worldPosM,
								  engine::core::fields::ThermalSample& outSample ) noexcept {
		const auto* self = static_cast<const CompressibleBlastFieldSolver*>( ctx );
		if ( !self || !self->containsPoint( worldPosM ) ) {
			return false;
		}
		const BlastProbeSample pr = self->samplePoint( worldPosM );
		const float tempEx = std::max( 0.0f, pr.temperatureK - self->cfg_.ambientTempK );
		const float speed = std::sqrt( pr.velX * pr.velX + pr.velY * pr.velY + pr.velZ * pr.velZ );
		outSample.temperatureK = pr.temperatureK;
		outSample.heatFluxWm2 = ( 18.0f + 12.0f * std::sqrt( speed ) ) * tempEx;
		outSample.relativeHumidity01 = engine::core::fields::kAmbientRelativeHumidity;
		outSample.ambientWindMps = speed;
		outSample.rainRateMmHr = 0.0f;
		outSample.thermalFlags = ( pr.temperatureK > 550.0f ) ? engine::core::fields::kThermalIgniting
															  : engine::core::fields::kThermalNone;
		return true;
	}

public:
	CompressibleBlastFieldSolver() = default;
	explicit CompressibleBlastFieldSolver( const CompressibleBlastFieldConfig& cfg,
										   BlastVec3 originM = { 0.0f, 0.0f, 0.0f } ) {
		init( cfg, originM );
	}
	~CompressibleBlastFieldSolver() { detachFromFieldBus(); }
	CompressibleBlastFieldSolver( const CompressibleBlastFieldSolver& ) = delete;
	CompressibleBlastFieldSolver& operator=( const CompressibleBlastFieldSolver& ) = delete;

	void init( const CompressibleBlastFieldConfig& cfg, BlastVec3 originM = { 0.0f, 0.0f, 0.0f } ) {
		cfg_ = cfg;
		originM_ = originM;
		boundaryMode_ =
			cfg.rigidFloorDefault ? uint32_t( BlastBoundaryRigidFloor ) : uint32_t( BlastBoundaryOpenAll );
		const size_t total = size_t( cfg.gridDimX ) * size_t( cfg.gridDimY ) * size_t( cfg.gridDimZ );
		stateA_.resize( total );
		stateB_.resize( total );
		obstacles_.clear();
		obstacles_.reserve( cfg.maxObstacles );
		reset();
	}

	void setBoundaryMode( uint32_t mode ) noexcept { boundaryMode_ = mode; }
	[[nodiscard]] uint32_t boundaryMode() const noexcept { return boundaryMode_; }
	[[nodiscard]] const CompressibleBlastFieldConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] BlastVec3 originM() const noexcept { return originM_; }
	[[nodiscard]] float simTimeS() const noexcept { return simTimeS_; }
	[[nodiscard]] uint32_t stepIndex() const noexcept { return stepIndex_; }
	[[nodiscard]] std::span<const BlastCellState> cells() const noexcept { return stateA_; }
	[[nodiscard]] std::span<const BlastObstacleGpu> obstacles() const noexcept { return obstacles_; }

	void setObstacles( std::span<const BlastObstacleGpu> obs ) {
		const size_t n = std::min<size_t>( obs.size(), cfg_.maxObstacles );
		obstacles_.assign( obs.begin(), obs.begin() + static_cast<std::ptrdiff_t>( n ) );
		reset();
	}

	void reset() noexcept {
		stepIndex_ = 0u;
		simTimeS_ = 0.0f;
		const float eAmb = cfg_.ambientPressurePa / std::max( 1.0e-4f, cfg_.gamma - 1.0f );
		for ( uint32_t z = 0u; z < cfg_.gridDimZ; ++z ) {
			for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
				for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
					const BlastVec3 pos{ originM_.x + ( float( x ) + 0.5f ) * cfg_.gridDxM,
										 originM_.y + ( float( y ) + 0.5f ) * cfg_.gridDxM,
										 originM_.z + ( float( z ) + 0.5f ) * cfg_.gridDxM };
					float solidMask = 0.0f;
					for ( const auto& ob : obstacles_ ) {
						if ( ob.flags.x <= 0.0f ) {
							continue;
						}
						if ( blast_detail::blastEvalObstacleSdf( ob, pos ) <= 0.0f ) {
							solidMask = blast_detail::blastEncodeSolidMask( ob.flags.y );
							break;
						}
					}
					const uint32_t idx = blast_detail::blastCellIdx( x, y, z, cfg_.gridDimX, cfg_.gridDimY );
					BlastCellState cell{};
					cell.rhoMom = BlastVec4{ cfg_.ambientDensityKgM3, 0.0f, 0.0f, 0.0f };
					cell.energyMeta = BlastVec4{ eAmb, 0.0f, 0.0f, solidMask };
					stateA_[idx] = cell;
					stateB_[idx] = cell;
				}
			}
		}
	}

	void injectDetonation( const BlastSourceGpu& src ) noexcept {
		if ( src.flags.x <= 0.0f || stateA_.empty() ) {
			return;
		}
		const float rad = std::max( 1.0e-4f, src.posAndRadiusM.w );
		const uint32_t profile = uint32_t( src.flags.y + 0.5f );
		for ( uint32_t z = 0u; z < cfg_.gridDimZ; ++z ) {
			for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
				for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
					const uint32_t idx = blast_detail::blastCellIdx( x, y, z, cfg_.gridDimX, cfg_.gridDimY );
					BlastCellState& cell = stateA_[idx];
					if ( isSolid( cell ) ) {
						continue;
					}
					const BlastVec3 pos{ originM_.x + ( float( x ) + 0.5f ) * cfg_.gridDxM,
										 originM_.y + ( float( y ) + 0.5f ) * cfg_.gridDxM,
										 originM_.z + ( float( z ) + 0.5f ) * cfg_.gridDxM };
					const BlastVec3 delta{ pos.x - src.posAndRadiusM.x, pos.y - src.posAndRadiusM.y,
										   pos.z - src.posAndRadiusM.z };
					const float r = simd_length( delta );
					float w = 0.0f;
					if ( profile == BlastProfileSedovTopHat ) {
						if ( r <= rad ) {
							w = std::clamp( ( rad - r ) / std::max( 0.25f * cfg_.gridDxM, 1.0e-4f ), 0.0f,
											1.0f );
						}
					} else {
						const float u = r / rad;
						if ( u < 3.5f ) {
							w = std::exp( -u * u );
						}
					}
					if ( w <= 1.0e-5f ) {
						continue;
					}
					auto prim = blast_detail::blastConsToPrim( loadCons( cell ), cfg_.gamma,
															   cfg_.minDensityKgM3, cfg_.minPressurePa );
					const float newP = prim.p + std::max( 0.0f, src.energyAndOverpressure.x ) * w;
					const float densScale = std::max( 0.25f, src.energyAndOverpressure.w );
					float newRho = prim.rho * ( 1.0f + ( densScale - 1.0f ) * w );
					if ( src.energyAndOverpressure.y > 0.0f ) {
						const float tTarget = cfg_.ambientTempK + src.energyAndOverpressure.y * w;
						const float rhoHot = newP / std::max( 1.0f, cfg_.gasConstantR * tTarget );
						newRho = std::max( cfg_.minDensityKgM3, std::min( newRho, rhoHot ) );
					}
					if ( src.energyAndOverpressure.z != 0.0f && r > 1.0e-5f ) {
						const BlastVec3 dir = delta / r;
						const float dv = src.energyAndOverpressure.z * w;
						prim.ux += dir.x * dv;
						prim.uy += dir.y * dv;
						prim.uz += dir.z * dv;
					}
					prim.rho = std::max( cfg_.minDensityKgM3, newRho );
					prim.p = std::max( cfg_.minPressurePa, newP );
					const auto cons = blast_detail::blastPrimToCons( prim, cfg_.gamma, cfg_.minDensityKgM3,
																	 cfg_.minPressurePa );
					cell.rhoMom = BlastVec4{ cons.rho, cons.mx, cons.my, cons.mz };
					cell.energyMeta.x = cons.E;
					cell.energyMeta.y =
						std::max( cell.energyMeta.y, std::max( 0.0f, prim.p - cfg_.ambientPressurePa ) );
				}
			}
		}
	}

	[[nodiscard]] float computeSafeCflDt() const noexcept {
		float maxSpeed = std::sqrt( cfg_.gamma * cfg_.ambientPressurePa /
									std::max( cfg_.minDensityKgM3, cfg_.ambientDensityKgM3 ) );
		for ( const auto& cell : stateA_ ) {
			if ( isSolid( cell ) ) {
				continue;
			}
			const auto prim = blast_detail::blastConsToPrim( loadCons( cell ), cfg_.gamma, cfg_.minDensityKgM3,
															 cfg_.minPressurePa );
			const float c = std::sqrt( cfg_.gamma * prim.p / prim.rho );
			const float u = std::max( { std::fabs( prim.ux ), std::fabs( prim.uy ), std::fabs( prim.uz ) } );
			maxSpeed = std::max( maxSpeed, u + c );
		}
		// 3D unsplit Rusanov positivity condition: 3 * a_max * dt / dx <= cflNumber < 1.
		const float dtCfl = cfg_.cflNumber * cfg_.gridDxM / std::max( 1.0f, 3.0f * maxSpeed );
		return std::min( cfg_.maxDtS, dtCfl );
	}

	// Advances by requestedDtS using CFL-safe SSP-RK2 substeps on 18-core AllCoreTeam.
	uint32_t stepCpu( float requestedDtS, uint32_t requestedThreads = 0u ) noexcept {
		if ( !( requestedDtS > 0.0f ) || !std::isfinite( requestedDtS ) || stateA_.empty() ) {
			return 0u;
		}
		float remaining = requestedDtS;
		uint32_t substeps = 0u;
		constexpr uint32_t kMaxSubstepsPerCall = 64u;
		while ( remaining > 1.0e-7f && substeps < kMaxSubstepsPerCall ) {
			const float dtSub = std::min( remaining, computeSafeCflDt() );
			BlastSimParams p = makeBlastSimParams( cfg_, originM_, uint32_t( obstacles_.size() ), 0u, dtSub,
												   stepIndex_, boundaryMode_ );
			// Stage 1: stateB = stateA + dt * L(stateA)
			p.rkStage = 0u;
			runRkStageCpu( stateA_, stateA_, stateB_, p, requestedThreads );
			// Stage 2: stateA = 0.5 * stateA + 0.5 * (stateB + dt * L(stateB))
			// Write into stateB then swap? No: stage 2 reads stateA (base) and stateB (eval) -> write into
			// stateA? Careful: runRkStageCpu reads neighbor cells of stateB (eval) and only self cell of
			// stateA (base), so writing out[idx] = stateA[idx] is race-free across all cells!
			p.rkStage = 1u;
			runRkStageCpu( stateA_, stateB_, stateA_, p, requestedThreads );

			remaining -= dtSub;
			simTimeS_ += dtSub;
			++stepIndex_;
			++substeps;
		}
		return substeps;
	}

	[[nodiscard]] bool containsPoint( BlastVec3 worldPosM ) const noexcept {
		const float maxX = originM_.x + float( cfg_.gridDimX ) * cfg_.gridDxM;
		const float maxY = originM_.y + float( cfg_.gridDimY ) * cfg_.gridDxM;
		const float maxZ = originM_.z + float( cfg_.gridDimZ ) * cfg_.gridDxM;
		return worldPosM.x >= originM_.x && worldPosM.x <= maxX && worldPosM.y >= originM_.y &&
			   worldPosM.y <= maxY && worldPosM.z >= originM_.z && worldPosM.z <= maxZ;
	}

	[[nodiscard]] BlastProbeSample samplePoint( BlastVec3 worldPosM ) const noexcept {
		BlastProbeSample res{};
		res.temperatureK = cfg_.ambientTempK;
		if ( stateA_.empty() || !containsPoint( worldPosM ) ) {
			return res;
		}
		const float invDx = 1.0f / std::max( 1.0e-5f, cfg_.gridDxM );
		const float fx = ( worldPosM.x - originM_.x ) * invDx - 0.5f;
		const float fy = ( worldPosM.y - originM_.y ) * invDx - 0.5f;
		const float fz = ( worldPosM.z - originM_.z ) * invDx - 0.5f;
		const float cxF = std::clamp( fx, 0.0f, float( cfg_.gridDimX - 1u ) );
		const float cyF = std::clamp( fy, 0.0f, float( cfg_.gridDimY - 1u ) );
		const float czF = std::clamp( fz, 0.0f, float( cfg_.gridDimZ - 1u ) );
		const int bx = int( std::floor( cxF ) );
		const int by = int( std::floor( cyF ) );
		const int bz = int( std::floor( czF ) );
		const float tx = cxF - float( bx );
		const float ty = cyF - float( by );
		const float tz = czF - float( bz );

		float wSum = 0.0f;
		float dpAcc = 0.0f, peakAcc = 0.0f, impAcc = 0.0f, tempAcc = 0.0f;
		float vxAcc = 0.0f, vyAcc = 0.0f, vzAcc = 0.0f;
		for ( int dz = 0; dz <= 1; ++dz ) {
			const int cz = std::clamp( bz + dz, 0, int( cfg_.gridDimZ ) - 1 );
			const float wz = ( dz == 0 ) ? ( 1.0f - tz ) : tz;
			for ( int dy = 0; dy <= 1; ++dy ) {
				const int cy = std::clamp( by + dy, 0, int( cfg_.gridDimY ) - 1 );
				const float wyz = wz * ( ( dy == 0 ) ? ( 1.0f - ty ) : ty );
				for ( int dx = 0; dx <= 1; ++dx ) {
					const int cx = std::clamp( bx + dx, 0, int( cfg_.gridDimX ) - 1 );
					const float w = wyz * ( ( dx == 0 ) ? ( 1.0f - tx ) : tx );
					if ( w <= 1.0e-6f ) {
						continue;
					}
					const BlastCellState& cell = stateA_[blast_detail::blastCellIdx(
						uint32_t( cx ), uint32_t( cy ), uint32_t( cz ), cfg_.gridDimX, cfg_.gridDimY )];
					if ( isSolid( cell ) ) {
						continue;
					}
					const auto prim = blast_detail::blastConsToPrim( loadCons( cell ), cfg_.gamma,
																	 cfg_.minDensityKgM3, cfg_.minPressurePa );
					wSum += w;
					dpAcc += w * ( prim.p - cfg_.ambientPressurePa );
					peakAcc += w * cell.energyMeta.y;
					impAcc += w * cell.energyMeta.z;
					vxAcc += w * prim.ux;
					vyAcc += w * prim.uy;
					vzAcc += w * prim.uz;
					tempAcc += w * ( prim.p / std::max( 1.0f, prim.rho * cfg_.gasConstantR ) );
				}
			}
		}
		if ( wSum > 1.0e-6f ) {
			const float invW = 1.0f / wSum;
			res.overpressurePa = dpAcc * invW;
			res.peakOverpressurePa = peakAcc * invW;
			res.positiveImpulsePaS = impAcc * invW;
			res.acousticSplDb = blast_detail::blastOverpressureToSplDb(
				std::max( std::fabs( res.overpressurePa ), res.peakOverpressurePa ) );
			res.velX = vxAcc * invW;
			res.velY = vyAcc * invW;
			res.velZ = vzAcc * invW;
			res.temperatureK = tempAcc * invW;
		}
		return res;
	}

	// Opt-in PhysicalFieldBus coupling: publishes live blast velocity/overpressure to VelocityAndPressurePort
	// and fireball temperature/heat-flux to ThermalAndPhasePort!
	bool attachToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		detachFromFieldBus();
		velPressHandle_ = bus.velocityPressure().registerProducer( &busSampleVelPressure, this );
		thermalHandle_ = bus.thermalPhase().registerProducer( &busSampleThermal, this );
		if ( velPressHandle_ != engine::core::fields::kInvalidProducerHandle ||
			 thermalHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			boundBus_ = &bus;
			return true;
		}
		return false;
	}

	void detachFromFieldBus() noexcept {
		if ( boundBus_ != nullptr ) {
			if ( velPressHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				boundBus_->velocityPressure().unregisterProducer( velPressHandle_ );
			}
			if ( thermalHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				boundBus_->thermalPhase().unregisterProducer( thermalHandle_ );
			}
		}
		boundBus_ = nullptr;
		velPressHandle_ = engine::core::fields::kInvalidProducerHandle;
		thermalHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	// Push discrete blast shock / shatter pressure impulse events onto PhysicalFieldBus for rigid/cloth/audio!
	uint32_t emitPressureImpulsesToBus( engine::core::fields::PhysicalFieldBus& bus,
										std::span<const BlastProbeGpu> probes,
										float minOverpressurePa = 250.0f ) const noexcept {
		uint32_t emitted = 0u;
		for ( const auto& pr : probes ) {
			if ( pr.normalAndActive.w <= 0.0f ) {
				continue;
			}
			const BlastVec3 pos{ pr.posAndThresholdPa.x, pr.posAndThresholdPa.y, pr.posAndThresholdPa.z };
			const BlastProbeSample s = samplePoint( pos );
			if ( s.overpressurePa < minOverpressurePa ) {
				continue;
			}
			const float vLen = std::sqrt( s.velX * s.velX + s.velY * s.velY + s.velZ * s.velZ );
			const float invV = ( vLen > 1.0e-4f ) ? ( 1.0f / vLen ) : 0.0f;
			uint32_t flags = engine::core::fields::kPressureFlagNone;
			if ( s.overpressurePa >= cfg_.glassShatterPa ) {
				flags |= engine::core::fields::kPressureFlagStructuralHazard;
			}
			if ( s.overpressurePa >= 15000.0f ) {
				flags |= engine::core::fields::kPressureFlagSupersonicShock;
			}
			engine::core::fields::PressureImpulseEventGpu ev{};
			ev.worldX = pos.x;
			ev.worldY = pos.y;
			ev.worldZ = pos.z;
			ev.overpressurePa = s.overpressurePa;
			ev.impulseDirX = ( vLen > 1.0e-4f ) ? ( s.velX * invV ) : pr.normalAndActive.x;
			ev.impulseDirY = ( vLen > 1.0e-4f ) ? ( s.velY * invV ) : pr.normalAndActive.y;
			ev.impulseDirZ = ( vLen > 1.0e-4f ) ? ( s.velZ * invV ) : pr.normalAndActive.z;
			ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
				engine::core::fields::kPressureSourceBlastShock, flags );
			if ( bus.velocityPressure().pushPressureImpulse( ev ) ) {
				++emitted;
			}
		}
		return emitted;
	}
};

} // namespace engine::physics::frontier

#if defined( __OBJC__ ) && defined( __APPLE__ )
#include "Engine/Render/MetalEncoding.hpp"

namespace engine::physics::frontier {

struct CompressibleBlastGpuRunner {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> pReset = nil;
	id<MTLComputePipelineState> pInject = nil;
	id<MTLComputePipelineState> pStepMusclKt = nil;
	id<MTLComputePipelineState> pSampleProbes = nil;

	id<MTLBuffer> bufStateA = nil;
	id<MTLBuffer> bufStateB = nil;
	id<MTLBuffer> bufObstacles = nil;
	id<MTLBuffer> bufProbes = nil;
	id<MTLBuffer> bufSamples = nil;

	CompressibleBlastFieldConfig cfg{};
	uint32_t loadedObstacles = 0u;
	uint32_t loadedProbes = 0u;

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
		id<MTLComputePipelineState> p = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( !p ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : name );
		}
		return p;
	}

public:
	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const CompressibleBlastFieldConfig& c ) {
		require( dev && q && lib, "Invalid Metal device/queue/library for CompressibleBlastGpuRunner" );
		gpu = dev;
		queue = q;
		cfg = c;
		loadedObstacles = 0u;
		loadedProbes = 0u;

		pReset = makePipe( gpu, lib, "blastResetGrid" );
		pInject = makePipe( gpu, lib, "blastInjectDetonation" );
		pStepMusclKt = makePipe( gpu, lib, "blastStepMusclKt" );
		pSampleProbes = makePipe( gpu, lib, "blastSampleProbes" );

		const size_t cellCount = size_t( cfg.gridDimX ) * size_t( cfg.gridDimY ) * size_t( cfg.gridDimZ );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		bufStateA = [gpu newBufferWithLength:cellCount * sizeof( BlastCellState ) options:shrd];
		bufStateB = [gpu newBufferWithLength:cellCount * sizeof( BlastCellState ) options:shrd];
		bufObstacles = [gpu newBufferWithLength:cfg.maxObstacles * sizeof( BlastObstacleGpu ) options:shrd];
		bufProbes = [gpu newBufferWithLength:cfg.maxProbes * sizeof( BlastProbeGpu ) options:shrd];
		bufSamples = [gpu newBufferWithLength:cfg.maxProbes * sizeof( BlastProbeSample ) options:shrd];
		require( bufStateA && bufStateB && bufObstacles && bufProbes && bufSamples,
				 "CompressibleBlastGpuRunner buffer allocation failed" );
	}

	void uploadObstacles( std::span<const BlastObstacleGpu> obs ) {
		require( obs.size() <= cfg.maxObstacles, "Blast obstacle count exceeds maxObstacles" );
		loadedObstacles = uint32_t( obs.size() );
		if ( !obs.empty() ) {
			std::memcpy( bufObstacles.contents, obs.data(), obs.size() * sizeof( BlastObstacleGpu ) );
		}
	}

	void uploadProbes( std::span<const BlastProbeGpu> probes ) {
		require( probes.size() <= cfg.maxProbes, "Blast probe count exceeds maxProbes" );
		loadedProbes = uint32_t( probes.size() );
		if ( !probes.empty() ) {
			std::memcpy( bufProbes.contents, probes.data(), probes.size() * sizeof( BlastProbeGpu ) );
		}
	}

	void reset( BlastSimParams params ) {
		params.obstacleCount = loadedObstacles;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pReset];
			[enc setBuffer:bufStateA offset:0 atIndex:0];
			[enc setBuffer:bufStateB offset:0 atIndex:1];
			[enc setBuffer:bufObstacles offset:0 atIndex:2];
			[enc setBytes:&params length:sizeof( params ) atIndex:3];
			[enc dispatchThreads:MTLSizeMake( params.dimX, params.dimY, params.dimZ )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "blastResetGrid failed" );
	}

	void injectDetonation( const BlastSourceGpu& src, const BlastSimParams& params ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pInject];
			[enc setBuffer:bufStateA offset:0 atIndex:0];
			[enc setBytes:&src length:sizeof( src ) atIndex:1];
			[enc setBytes:&params length:sizeof( params ) atIndex:2];
			[enc dispatchThreads:MTLSizeMake( params.dimX, params.dimY, params.dimZ )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "blastInjectDetonation failed" );
	}

	// Executes `steps` full SSP-RK2 3D MUSCL-KT steps in one command buffer; returns total GPU ms.
	double runSteps( BlastSimParams params, uint32_t steps, bool sampleProbesAtEnd = true ) {
		params.obstacleCount = loadedObstacles;
		params.probeCount = loadedProbes;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			const MTLSize grid = MTLSizeMake( params.dimX, params.dimY, params.dimZ );
			const MTLSize tg = MTLSizeMake( 8, 8, 4 );
			for ( uint32_t s = 0u; s < steps; ++s ) {
				params.stepIndex = s;
				// Stage 0: B = A + dt * L(A)
				params.rkStage = 0u;
				[enc setComputePipelineState:pStepMusclKt];
				[enc setBuffer:bufStateA offset:0 atIndex:0];
				[enc setBuffer:bufStateA offset:0 atIndex:1];
				[enc setBuffer:bufStateB offset:0 atIndex:2];
				[enc setBytes:&params length:sizeof( params ) atIndex:3];
				[enc dispatchThreads:grid threadsPerThreadgroup:tg];

				// Stage 1: A = 0.5 * A + 0.5 * (B + dt * L(B))
				params.rkStage = 1u;
				[enc setBuffer:bufStateA offset:0 atIndex:0];
				[enc setBuffer:bufStateB offset:0 atIndex:1];
				[enc setBuffer:bufStateA offset:0 atIndex:2];
				[enc setBytes:&params length:sizeof( params ) atIndex:3];
				[enc dispatchThreads:grid threadsPerThreadgroup:tg];
			}
			if ( sampleProbesAtEnd && params.probeCount > 0u ) {
				[enc setComputePipelineState:pSampleProbes];
				[enc setBuffer:bufStateA offset:0 atIndex:0];
				[enc setBuffer:bufProbes offset:0 atIndex:1];
				[enc setBuffer:bufSamples offset:0 atIndex:2];
				[enc setBytes:&params length:sizeof( params ) atIndex:3];
				[enc dispatchThreads:MTLSizeMake( params.probeCount, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( std::min<uint32_t>( 64u, params.probeCount ), 1, 1 )];
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "blastStepMusclKt failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	void publishGpuViewToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		auto view = engine::core::fields::getGpuView( bus.velocityPressure() );
		view.blastPressureGrid = bufStateA;
		engine::core::fields::setGpuView( bus.velocityPressure(), view );
	}
};

} // namespace engine::physics::frontier

#endif // defined( __OBJC__ ) && defined( __APPLE__ )
