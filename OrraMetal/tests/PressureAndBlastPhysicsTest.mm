#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Frontier/CompressibleBlastField.hpp"
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fields = engine::core::fields;
namespace thermo = engine::physics::thermo;
using namespace engine::core;
using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;
using namespace engine::physics::frontier;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		throw std::runtime_error( std::string( "PressureAndBlastPhysicsTest FAILED: " ) + msg );
	}
}

void requireMetal( bool ok, const char* msg, NSError* err ) {
	if ( !ok ) {
		std::string full = std::string( "Metal failure (" ) + msg + ")";
		if ( err ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string loadMergedMetalSource( const std::string& headerPath, const std::string& metalPath,
								   const std::string& headerIncludeName ) {
	auto readLines = []( const std::string& path, const std::string& stripInc ) {
		std::ifstream f( path );
		if ( !f.good() ) {
			throw std::runtime_error( "Missing shader/header file: " + path );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" ) {
				continue;
			}
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos ) {
				continue;
			}
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, "" ) + "\n" +
		   readLines( metalPath, "#include \"" + headerIncludeName + "\"" );
}

id<MTLLibrary> compileMetal( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	return lib;
}

std::string loadAndReplaceText( const char* path,
								const std::vector<std::pair<std::string, std::string>>& reps ) {
	std::ifstream f( path );
	require( f.good(), path );
	std::string s( ( std::istreambuf_iterator<char>( f ) ), std::istreambuf_iterator<char>() );
	for ( const auto& [from, to] : reps ) {
		const size_t pos = s.find( from );
		require( pos != std::string::npos, "Expected key snippet in config JSON" );
		s.replace( pos, from.size(), to );
	}
	return s;
}

// ===========================================================================
// PROOF 0: Mirrored JSON Config Loading, Negative Rejections & ABI Layout
// ===========================================================================
void testConfigsAndAbi( CompressibleBlastFieldConfig& outBlast, ApicFlipLiquidConfig& outApic,
						SparseFluidVdbConfig& outVdb, AeroVortexFieldConfig& outAero,
						XpbdSoftBodyClothConfig& outXpbd ) {
	static_assert( sizeof( ApicLiquidParticle ) == 32, "ApicLiquidParticle MUST stay 32 bytes" );
	static_assert( sizeof( ApicSecondaryParticle ) == 32, "ApicSecondaryParticle ABI" );
	static_assert( sizeof( ApicLiquidSpeciesGpu ) == 192, "ApicLiquidSpeciesGpu ABI" );
	static_assert( sizeof( ApicSurfaceDepositEventGpu ) == 32, "ApicSurfaceDepositEventGpu ABI" );
	static_assert( sizeof( ApicPressureImpulseEventGpu ) == 32, "ApicPressureImpulseEventGpu ABI" );
	static_assert( sizeof( BlastCellState ) == 32, "BlastCellState ABI" );
	static_assert( sizeof( BlastObstacleGpu ) == 48, "BlastObstacleGpu ABI" );
	static_assert( sizeof( BlastProbeSample ) == 32, "BlastProbeSample ABI" );
	static_assert( sizeof( VdbSolidObstacleGpu ) == 48, "VdbSolidObstacleGpu ABI" );

	ConfigRegistry reg( "OrraMetal" );

	auto rBlast = CompressibleBlastFieldConfig::loadDefaultConfig( reg );
	require( bool( rBlast ), "Failed loading compressible_blast_field_config.json" );
	outBlast = *rBlast.value();

	auto rApic = ApicFlipLiquidConfig::loadDefaultConfig( reg );
	require( bool( rApic ), "Failed loading apic_flip_liquid_config.json" );
	outApic = *rApic.value();

	auto rVdb = SparseFluidVdbConfig::loadDefaultConfig( reg );
	require( bool( rVdb ), "Failed loading sparse_fluid_vdb_config.json" );
	outVdb = *rVdb.value();

	auto rAero = AeroVortexFieldConfig::loadDefaultConfig( reg );
	require( bool( rAero ), "Failed loading aero_vortex_field_config.json" );
	outAero = *rAero.value();

	auto rXpbd = XpbdSoftBodyClothConfig::loadDefaultConfig( reg );
	require( bool( rXpbd ), "Failed loading xpbd_soft_body_cloth_config.json" );
	outXpbd = *rXpbd.value();

	// Negative override tests: unknown keys & range/consistency violations MUST fail loudly.
	{
		const std::string badBlastDensity =
			loadAndReplaceText( "OrraMetal/Engine/Config/Physics/Frontier/compressible_blast_field_config.json",
								{ { "\"min_density_kg_m3\": 0.05", "\"min_density_kg_m3\": 1.5" } } );
		auto doc = parseConfigJson( badBlastDensity, "bad_blast_density.json" );
		require( bool( doc ), "bad_blast_density JSON should parse" );
		require( !CompressibleBlastFieldConfig::fromConfig( doc.value().asObject(), "bad_blast_density.json" ),
				 "CompressibleBlastFieldConfig MUST reject min_density >= ambient_density" );

		auto unknownDoc =
			parseConfigJson( R"({"schema_version": 1, "unknown_blast_key": 42})", "bad_blast_unknown.json" );
		require( bool( unknownDoc ), "unknownDoc JSON should parse" );
		require( !CompressibleBlastFieldConfig::fromConfig( unknownDoc.value().asObject(),
															"bad_blast_unknown.json" ),
				 "CompressibleBlastFieldConfig MUST reject unknown keys" );

		const std::string badApicLevels =
			loadAndReplaceText( "OrraMetal/Engine/Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json",
								{ { "\"mgpcg_levels\": 4", "\"mgpcg_levels\": 9" } } );
		auto apicDoc = parseConfigJson( badApicLevels, "bad_apic_levels.json" );
		require( bool( apicDoc ), "bad_apic_levels JSON should parse" );
		require( !ApicFlipLiquidConfig::fromConfig( apicDoc.value().asObject(), "bad_apic_levels.json" ),
				 "ApicFlipLiquidConfig MUST reject mgpcg_levels outside [2, 4]" );

		const std::string badVdbLevels =
			loadAndReplaceText( "OrraMetal/Engine/Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json",
								{ { "\"mgpcg_levels\": 4", "\"mgpcg_levels\": 1" } } );
		auto vdbDoc = parseConfigJson( badVdbLevels, "bad_vdb_levels.json" );
		require( bool( vdbDoc ), "bad_vdb_levels JSON should parse" );
		require( !SparseFluidVdbConfig::fromConfig( vdbDoc.value().asObject(), "bad_vdb_levels.json" ),
				 "SparseFluidVdbConfig MUST reject mgpcg_levels outside [2, 4]" );
	}

	std::printf(
		"[PASS] Proof 0: All 5 mirrored JSON configs loaded, negative overrides rejected, POD ABIs exact\n" );
}

// ===========================================================================
// PROOF 1: ApicFlipLiquid 4-Level SRAM MGPCG (>100x faster drop vs Jacobi) +
//          Ghost-Fluid Young-Laplace Surface Jump + Cut-Cell Curved-Wall Force
// ===========================================================================
void testApicMgpcgGhostFluidAndCutCell( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> apicLib,
										const ApicFlipLiquidConfig& baseCfg ) {
	ApicFlipLiquidConfig cfg = baseCfg;
	cfg.gridDimX = 32u;
	cfg.gridDimY = 32u;
	cfg.gridDimZ = 32u;
	cfg.maxParticles = 32768u;
	cfg.mgpcgLevels = 4u; // 32 -> 16 -> 8 -> 4
	cfg.boundaryMarginCells = 2u;
	cfg.gridDxM = 0.06f;
	cfg.substepDtS = 0.004f;

	ApicLiquidGpuRunner runner;
	runner.init( gpu, queue, apicLib, cfg );
	runner.uploadPhases( makeDefaultLiquidPhases( cfg ) );

	// 1A. Water tank with submerged dynamic curved sphere & smooth 3D sloshing divergence.
	const ApicVec3 sphereCenter{ 0.96f, 0.96f, 0.66f };
	const float sphereR = 0.24f;
	const std::vector<ApicColliderGpu> colliders = {
		makeApicSphereCollider( sphereCenter, sphereR, ApicVec3{ 0.f, 0.f, 0.f }, 0.1f, 0.05f, true ) };
	runner.uploadColliders( colliders );

	std::vector<ApicLiquidParticle> tankParts;
	tankParts.reserve( 16000u );
	for ( int iz = 3; iz <= 18; ++iz ) {
		for ( int iy = 4; iy <= 26; ++iy ) {
			for ( int ix = 4; ix <= 26; ++ix ) {
				for ( int sub = 0; sub < 2; ++sub ) {
					const float off = ( sub == 0 ) ? -0.18f : 0.18f;
					const ApicVec3 pos{ ( float( ix ) + off ) * cfg.gridDxM,
										( float( iy ) + off ) * cfg.gridDxM,
										( float( iz ) + off ) * cfg.gridDxM };
					if ( simd_length( pos - sphereCenter ) <= sphereR + 0.03f ) {
						continue;
					}
					const ApicVec3 vel{ 2.4f * std::sin( 3.14159265f * ( pos.x - 0.96f ) / 0.72f ),
										-1.8f * std::cos( 3.14159265f * ( pos.y - 0.96f ) / 0.72f ),
										1.6f * std::sin( 3.14159265f * pos.z / 0.96f ) };
					ApicParticleUnpacked u{};
					u.pos = pos;
					u.vel = vel;
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					tankParts.push_back( packApicParticle32( u ) );
				}
			}
		}
	}
	runner.uploadParticles( tankParts );

	const auto waterSpec = thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	const float pVapor = apicEvalVaporPressurePa( waterSpec.vaporPressure20CPa, waterSpec.boilingTempK, 20.f );
	ApicSimParams g = makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( tankParts.size() ),
										 uint32_t( colliders.size() ), 0u, 4u );
	ApicMgpcgParams mp = makeApicMgpcgParams( cfg, pVapor );

	(void)runner.buildCutCellGhostSystem( g, mp );
	const double mgMs = runner.solvePressureMgpcgOnCurrentSystem( mp, 8u );
	const double resMgpcg = runner.computeRelativeResidualHost();
	const double jacMs = runner.runJacobiReferenceOnCurrentSystem( 8u, 2.f / 3.f );
	const double resJac8 = runner.computeRelativeResidualHost();
	const double ratio = resJac8 / std::max( resMgpcg, 1.e-12 );

	std::printf( "  [APIC 4-Level MGPCG vs Jacobi] 8-iter relRes: MGPCG=%.3e (%.3f ms) | Jacobi=%.3e (%.3f ms) "
				 "-> %.1fx smaller residual!\n",
				 resMgpcg, mgMs, resJac8, jacMs, ratio );
	require( std::isfinite( resMgpcg ) && std::isfinite( resJac8 ), "APIC residual NaN/Inf" );
	require( resMgpcg < 5.e-4 && ratio > 100.0,
			 "APIC 4-level MGPCG must drop residual >100x further than Jacobi in equal iterations!" );

	// 1B. Curved-wall cut-cell hydrostatic pressure force on submerged dynamic sphere
	// (calm hydrostatic tank: zero initial sloshing velocity so gravity + cut-cell pressure isolate
	//  pure Archimedes upward buoyancy without Proof 1A's artificial divergent slosh suction).
	std::vector<ApicLiquidParticle> hydroParts;
	hydroParts.reserve( tankParts.size() );
	for ( const ApicLiquidParticle& pk : tankParts ) {
		ApicParticleUnpacked u = unpackApicParticle32( pk );
		u.vel = ApicVec3{ 0.f, 0.f, 0.f };
		u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
		hydroParts.push_back( packApicParticle32( u ) );
	}
	runner.uploadParticles( hydroParts );
	ApicSimParams gHydro = g;
	gHydro.enableGravity = 1u;
	gHydro.densityCorrectionK = 0.f;
	ApicSecondaryParams sp = makeApicSecondaryParams( cfg, waterSpec );
	runner.resetSecondaryAndEvents();
	(void)runner.stepMgpcg( gHydro, mp, sp, 8u, false, false );
	const ApicRigidFeedbackGpu fb = *static_cast<const ApicRigidFeedbackGpu*>( runner.bufFeedback.contents );
	const ApicVec3 buoyN = rigidFeedbackBuoyancyN( fb );
	std::printf( "  [APIC Cut-Cell Sphere Force] F_buoy+cutCell = (%.2f, %.2f, %.2f) N (submerged=%d)\n",
				 buoyN.x, buoyN.y, buoyN.z, fb.submergedCellCount );
	require( std::isfinite( buoyN.x ) && std::isfinite( buoyN.y ) && std::isfinite( buoyN.z ) && buoyN.z > 10.f,
			 "Submerged sphere in APIC cut-cell tank must receive strong upward pressure/buoyant force!" );

	// 1C. Ghost-Fluid Young-Laplace capillary pressure jump inside curved zero-gravity droplet.
	std::vector<ApicLiquidParticle> dropParts;
	const ApicVec3 dropCenter{ 0.96f, 0.96f, 0.96f };
	const float dropR = 0.28f;
	for ( int iz = 10; iz <= 22; ++iz ) {
		for ( int iy = 10; iy <= 22; ++iy ) {
			for ( int ix = 10; ix <= 22; ++ix ) {
				for ( int sub = 0; sub < 2; ++sub ) {
					const float off = ( sub == 0 ) ? -0.18f : 0.18f;
					const ApicVec3 pos{ ( float( ix ) + off ) * cfg.gridDxM,
										( float( iy ) + off ) * cfg.gridDxM,
										( float( iz ) + off ) * cfg.gridDxM };
					if ( simd_length( pos - dropCenter ) > dropR ) {
						continue;
					}
					ApicParticleUnpacked u{};
					u.pos = pos;
					u.vel = ApicVec3{ 0.f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					dropParts.push_back( packApicParticle32( u ) );
				}
			}
		}
	}
	runner.uploadColliders( {} );
	runner.uploadParticles( dropParts );

	auto measureMeanDropletPressure = [&]( bool enableTension ) {
		ApicSimParams dg =
			makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( dropParts.size() ), 0u, 0u, 4u );
		dg.enableGravity = 0u;
		dg.densityCorrectionK = 0.f;
		dg.enableSurfaceTension = enableTension ? 1u : 0u;
		dg.surfaceTensionScale = enableTension ? 4.0f : 0.f;
		(void)runner.buildCutCellGhostSystem( dg, mp );
		(void)runner.solvePressureMgpcgOnCurrentSystem( mp, 8u );
		const auto* st = static_cast<const ApicVec4*>( runner.mgLevels[0].bufStencil.contents );
		const auto* x = static_cast<const float*>( runner.mgLevels[0].bufX.contents );
		double sumP = 0.0;
		uint32_t cnt = 0u;
		const size_t n = size_t( cfg.gridDimX ) * cfg.gridDimY * cfg.gridDimZ;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( st[i].w > 1.e-6f ) {
				sumP += double( x[i] );
				++cnt;
			}
		}
		return cnt > 0u ? ( sumP / double( cnt ) ) : 0.0;
	};
	const double pNoTension = measureMeanDropletPressure( false );
	const double pWithTension = measureMeanDropletPressure( true );
	std::printf( "  [Ghost-Fluid Young-Laplace Jump] mean p_pot: noTension=%.3e | withTension=%.3e\n",
				 pNoTension, pWithTension );
	require(
		std::isfinite( pWithTension ) && pWithTension > pNoTension + 1.e-7,
		"Ghost-Fluid free-surface must produce positive Young-Laplace capillary pressure inside droplet!" );
	std::printf( "[PASS] Proof 1: APIC 4-Level SRAM MGPCG + Ghost-Fluid + Cut-Cell verified!\n" );
}

// ===========================================================================
// PROOF 2: SparseFluidVdb 4-Level Sparse Brick MGPCG (>100x faster vs Jacobi)
//          + Batty-Bridson Cut-Cell Solid Obstacle Diversion
// ===========================================================================
void testSparseVdbMgpcgAndCutCell( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> vdbLib,
								   const SparseFluidVdbConfig& baseCfg ) {
	SparseFluidVdbConfig cfg = baseCfg;
	cfg.brickDimX = 16u;
	cfg.brickDimY = 16u;
	cfg.brickDimZ = 16u;
	cfg.maxActiveBricks = 64u;
	cfg.voxelDxM = 0.10f;
	cfg.mgpcgLevels = 4u;

	const VdbSimParams p = makeVdbSimParams( cfg, VdbVec3{ 0.f, 0.f, 0.f }, 0u, 0u, 0u );

	const MTLResourceOptions shrd = MTLResourceStorageModeShared;
	const size_t totalCoarse = size_t( cfg.brickDimX ) * cfg.brickDimY * cfg.brickDimZ;
	const size_t poolVoxels = size_t( cfg.maxActiveBricks ) * kVdbBrickVoxelCount;

	id<MTLBuffer> bufBrickTable = [gpu newBufferWithLength:totalCoarse * sizeof( uint32_t ) options:shrd];
	id<MTLBuffer> bufActiveBricks = [gpu newBufferWithLength:cfg.maxActiveBricks * sizeof( VdbActiveBrickInfo )
													 options:shrd];
	id<MTLBuffer> bufIndirect = [gpu newBufferWithLength:sizeof( VdbIndirectDispatch ) options:shrd];
	id<MTLBuffer> bufVelDivA = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:shrd];
	id<MTLBuffer> bufScratchA = [gpu newBufferWithLength:poolVoxels * sizeof( VdbVec2 ) options:shrd];
	require( bufBrickTable && bufActiveBricks && bufIndirect && bufVelDivA && bufScratchA,
			 "VDB test buffer allocation failed" );

	// Populate a clean 3x3x3 active sparse brick cluster (27 bricks = 24x24x24 active voxels).
	auto* table = static_cast<uint32_t*>( bufBrickTable.contents );
	std::fill( table, table + totalCoarse, kVdbEmptyBrick );
	auto* active = static_cast<VdbActiveBrickInfo*>( bufActiveBricks.contents );
	auto* velPool = static_cast<VdbHalf4*>( bufVelDivA.contents );
	auto* expPool = static_cast<VdbVec2*>( bufScratchA.contents );
	std::memset( velPool, 0, poolVoxels * sizeof( VdbHalf4 ) );
	std::memset( expPool, 0, poolVoxels * sizeof( VdbVec2 ) );

	const VdbVec3 sphereCenter{ 4.4f, 4.4f, 4.4f };
	const float sphereR = 0.45f;
	uint32_t slot = 0u;
	for ( uint32_t bz = 4u; bz <= 6u; ++bz ) {
		for ( uint32_t by = 4u; by <= 6u; ++by ) {
			for ( uint32_t bx = 4u; bx <= 6u; ++bx ) {
				table[vdbCoarseIndex( bx, by, bz, cfg.brickDimX, cfg.brickDimY )] = slot;
				active[slot] =
					VdbActiveBrickInfo{ uint16_t( bx ), uint16_t( by ), uint16_t( bz ), 0u, slot, 0u };
				for ( uint32_t lz = 0u; lz < 8u; ++lz ) {
					for ( uint32_t ly = 0u; ly < 8u; ++ly ) {
						for ( uint32_t lx = 0u; lx < 8u; ++lx ) {
							const uint32_t gx = bx * 8u + lx;
							const uint32_t gy = by * 8u + ly;
							const uint32_t gz = bz * 8u + lz;
							const VdbVec3 pos{ ( float( gx ) + 0.5f ) * cfg.voxelDxM,
											   ( float( gy ) + 0.5f ) * cfg.voxelDxM,
											   ( float( gz ) + 0.5f ) * cfg.voxelDxM };
							const VdbVec3 d = pos - sphereCenter;
							const float r2 = simd_dot( d, d );
							const uint32_t off = vdbPoolVoxelOffset( slot, lx, ly, lz );
							const VdbVec4 vel{ 4.0f, 0.5f * std::sin( pos.y ), 1.5f * std::cos( pos.x ), 0.f };
							velPool[off] = vdbPackHalf4( vel );
							expPool[off] = VdbVec2{ 0.f, 8.0f * std::exp( -r2 / 0.64f ) };
						}
					}
				}
				++slot;
			}
		}
	}
	auto* ind = static_cast<VdbIndirectDispatch*>( bufIndirect.contents );
	*ind = VdbIndirectDispatch{};
	ind->threadgroupsPerGridX = slot;
	ind->threadgroupsPerGridY = 1u;
	ind->threadgroupsPerGridZ = 1u;
	ind->activeBrickCount = slot;
	ind->peakBrickCount = slot;
	ind->overflowCount = 0u;
	ind->activeHotBrickCount = 0u;
	ind->evictedBrickCount = 0u;

	SparseVdbMgpcgSolverGpu solver;
	solver.init( gpu, queue, vdbLib, cfg );
	const std::vector<VdbSolidObstacleGpu> obs = { makeVdbSolidSphere( sphereCenter, sphereR ) };
	solver.uploadObstacles( obs );

	const double mgMs = solver.solveMgpcg( bufBrickTable, bufActiveBricks, bufIndirect, bufVelDivA, bufScratchA,
										   p, 8u, true, false );
	const double resMgpcg = solver.computeRelativeResidualHost( table, active, slot, p );

	const double jacMs =
		solver.runJacobiReference( bufBrickTable, bufActiveBricks, bufIndirect, p, 8u, 2.f / 3.f );
	const double resJac8 = solver.computeRelativeResidualHost( table, active, slot, p );
	const double ratio = resJac8 / std::max( resMgpcg, 1.e-12 );

	std::printf( "  [SparseVDB 4-Level MGPCG vs Jacobi] 27 bricks (13,824 vox), 8-iter relRes: "
				 "MGPCG=%.3e (%.3f ms) | Jacobi=%.3e (%.3f ms) -> %.1fx smaller residual!\n",
				 resMgpcg, mgMs, resJac8, jacMs, ratio );
	require( std::isfinite( resMgpcg ) && std::isfinite( resJac8 ), "VDB residual NaN/Inf" );
	require( resMgpcg < 5.e-4 && ratio > 100.0,
			 "SparseFluidVdb 4-level MGPCG must drop residual >100x faster than Jacobi!" );

	// Project velocity around cut-cell sphere obstacle and verify zero interior & finite exterior flow.
	(void)solver.solveMgpcg( bufBrickTable, bufActiveBricks, bufIndirect, bufVelDivA, bufScratchA, p, 8u, false,
							 true );
	const VdbVec4 vInside = sampleVdbVoxelHost( table, velPool, p, 44, 44, 44 );
	const VdbVec4 vSide = sampleVdbVoxelHost( table, velPool, p, 44, 51, 44 );
	const float speedInside =
		std::sqrt( vInside.x * vInside.x + vInside.y * vInside.y + vInside.z * vInside.z );
	const float speedSide = std::sqrt( vSide.x * vSide.x + vSide.y * vSide.y + vSide.z * vSide.z );
	std::printf( "  [SparseVDB Cut-Cell Sphere] |v_inside|=%.4f m/s | |v_side|=%.3f m/s\n", speedInside,
				 speedSide );
	require( speedInside < 1.e-4f && speedSide > 0.5f && std::isfinite( speedSide ),
			 "VDB cut-cell sphere must zero interior velocity while preserving diverted exterior flow!" );
	std::printf( "[PASS] Proof 2: SparseFluidVdb 4-Level Sparse Brick MGPCG + Cut-Cell verified!\n" );
}

// ===========================================================================
// PROOF 3: Vapor-Pressure Cavitation Nucleation, Tensile Clamp, Thermal Shift
//          & Rayleigh-Plesset Collapse Impulses on PhysicalFieldBus
// ===========================================================================
void testVaporPressureCavitation( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> apicLib,
								  const ApicFlipLiquidConfig& baseCfg ) {
	const auto waterSpec = thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	const auto ethanolSpec = thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesEthanolSolvent );
	const float pvWater20 =
		apicEvalVaporPressurePa( waterSpec.vaporPressure20CPa, waterSpec.boilingTempK, 20.f );
	const float pvWater85 =
		apicEvalVaporPressurePa( waterSpec.vaporPressure20CPa, waterSpec.boilingTempK, 85.f );
	const float pvWater100 =
		apicEvalVaporPressurePa( waterSpec.vaporPressure20CPa, waterSpec.boilingTempK, 100.f );
	const float pvEthanol20 =
		apicEvalVaporPressurePa( ethanolSpec.vaporPressure20CPa, ethanolSpec.boilingTempK, 20.f );
	require( std::fabs( pvWater20 - 2338.8f ) < 1.0f && std::fabs( pvWater100 - 101325.f ) < 10.f,
			 "Clausius-Clapeyron water vapor pressure anchor mismatch" );
	require( pvEthanol20 > pvWater20 * 2.0f && pvWater85 > pvWater20 * 15.f,
			 "Higher temperature & volatile species must have strictly higher vapor pressure" );

	ApicFlipLiquidConfig cfg = baseCfg;
	cfg.gridDimX = 32u;
	cfg.gridDimY = 32u;
	cfg.gridDimZ = 32u;
	cfg.maxParticles = 32768u;
	cfg.boundaryMarginCells = 2u;
	cfg.gridDxM = 0.06f;
	cfg.substepDtS = 0.004f;
	cfg.enableCavitation = true;

	ApicLiquidGpuRunner runner;
	runner.init( gpu, queue, apicLib, cfg );
	runner.uploadPhases( makeDefaultLiquidPhases( cfg ) );

	auto buildExpandingCavity = [&]( float radialSpeedScale ) {
		std::vector<ApicLiquidParticle> parts;
		const ApicVec3 center{ 0.96f, 0.96f, 0.96f };
		for ( int iz = 7; iz <= 24; ++iz ) {
			for ( int iy = 7; iy <= 24; ++iy ) {
				for ( int ix = 7; ix <= 24; ++ix ) {
					for ( int sub = 0; sub < 2; ++sub ) {
						const float off = ( sub == 0 ) ? -0.18f : 0.18f;
						const ApicVec3 pos{ ( float( ix ) + off ) * cfg.gridDxM,
											( float( iy ) + off ) * cfg.gridDxM,
											( float( iz ) + off ) * cfg.gridDxM };
						const ApicVec3 r = pos - center;
						if ( simd_length( r ) > 0.54f ) {
							continue;
						}
						ApicParticleUnpacked u{};
						u.pos = pos;
						u.vel =
							r * radialSpeedScale; // Positive radial divergence => negative tensile pressure!
						u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
										ApicVec3{ 0.f, 0.f, 0.f } };
						u.phaseId = ApicPhaseWater;
						u.flags = ApicParticleActive;
						parts.push_back( packApicParticle32( u ) );
					}
				}
			}
		}
		return parts;
	};

	// 3A. Temperature sensitivity: 92 C hot water cavitates strictly more than 20 C cold water at same suction!
	const auto mildParts = buildExpandingCavity( 3.2f );
	auto runForTemp = [&]( float tempC, const std::vector<ApicLiquidParticle>& parts ) {
		runner.uploadParticles( parts );
		runner.resetSecondaryAndEvents();
		ApicSimParams g =
			makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ), 0u, 0u, 4u );
		g.enableGravity = 0u;
		g.densityCorrectionK = 0.f;
		const float pv = apicEvalVaporPressurePa( waterSpec.vaporPressure20CPa, waterSpec.boilingTempK, tempC );
		ApicMgpcgParams mp = makeApicMgpcgParams( cfg, pv );
		ApicSecondaryParams sp = makeApicSecondaryParams( cfg, waterSpec );
		sp.vaporPressurePa = pv;
		sp.fluidTempC = tempC;
		(void)runner.stepMgpcg( g, mp, sp, 8u, false, false );
		return runner.readSecondaryCounters();
	};
	const auto cntCold = runForTemp( 20.f, mildParts );
	const auto cntHot = runForTemp( 92.f, mildParts );
	std::printf( "  [Cavitation Thermal Threshold] 20 C nucleated=%u | 92 C nucleated=%u\n",
				 cntCold.cavitationNucleated, cntHot.cavitationNucleated );
	require( cntHot.cavitationNucleated > cntCold.cavitationNucleated,
			 "Hotter water (higher p_vapor) must nucleate strictly more cavitation bubbles than cold water!" );

	// 3B. Strong tensile drop at 20 C: prove nucleation + exact clamp p_abs >= p_vapor!
	const auto strongParts = buildExpandingCavity( 14.f );
	const auto cntStrong = runForTemp( 20.f, strongParts );
	require( cntStrong.cavitationNucleated > 0u, "Strong tensile drop must nucleate cavitation bubbles" );

	const auto* st = static_cast<const ApicVec4*>( runner.mgLevels[0].bufStencil.contents );
	const auto* xRaw = static_cast<const float*>( runner.mgLevels[0].bufX.contents );
	const auto* xClamped = static_cast<const float*>( runner.mgLevels[0].bufXAlt.contents );
	const auto* occ = static_cast<const ApicVec2*>( runner.bufVolume.contents );
	const size_t nCells = size_t( cfg.gridDimX ) * cfg.gridDimY * cfg.gridDimZ;
	float minRawAbsPa = 1.e9f;
	float minClampedAbsPa = 1.e9f;
	for ( size_t i = 0u; i < nCells; ++i ) {
		if ( st[i].w <= 1.e-6f ) {
			continue;
		}
		const float rho = std::max( occ[i].y, 1.f );
		const float rawPa = cfg.ambientPressurePa + ( rho / cfg.substepDtS ) * xRaw[i];
		const float clmPa = cfg.ambientPressurePa + ( rho / cfg.substepDtS ) * xClamped[i];
		minRawAbsPa = std::min( minRawAbsPa, rawPa );
		minClampedAbsPa = std::min( minClampedAbsPa, clmPa );
	}
	std::printf(
		"  [Cavitation Tensile Clamp] p_vapor=%.1f Pa | minRaw=%.1f Pa -> minClamped=%.1f Pa (nucleated=%u)\n",
		pvWater20, minRawAbsPa, minClampedAbsPa, cntStrong.cavitationNucleated );
	require( minRawAbsPa < pvWater20 && minClampedAbsPa >= pvWater20 - 15.f,
			 "Cavitation clamp must bound tensile pressure cleanly at p_vapor!" );

	// 3C. Re-pressurize fluid (p_abs ~ 251 kPa >> p_vapor) -> Rayleigh-Plesset collapse -> FieldBus impulse!
	auto* xBuf = static_cast<float*>( runner.mgLevels[0].bufXAlt.contents );
	for ( size_t i = 0u; i < nCells; ++i ) {
		xBuf[i] = 0.0006f; // +150 kPa gauge at rho=1000, dt=0.004
	}
	ApicSimParams g =
		makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( strongParts.size() ), 0u, 1u, 4u );
	ApicSecondaryParams sp = makeApicSecondaryParams( cfg, waterSpec );
	sp.vaporPressurePa = pvWater20;
	for ( int step = 0; step < 8; ++step ) {
		(void)runner.stepSecondaryAndDeposits( g, sp, false, true, false );
	}
	const auto cntAfter = runner.readSecondaryCounters();

	fields::PhysicalFieldBus bus;
	bus.initialize( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	const uint32_t pushedImpulses = runner.drainCavitationImpulsesToFieldBus( bus );
	const auto drainedImpulses = bus.velocityPressure().drainPressureImpulses();
	float maxCollapsePa = 0.f;
	uint32_t taggedCav = 0u;
	for ( const auto& imp : drainedImpulses ) {
		require( std::isfinite( imp.overpressurePa ), "Cavitation collapse impulse NaN/Inf" );
		maxCollapsePa = std::max( maxCollapsePa, imp.overpressurePa );
		if ( fields::unpackPressureSourceKind( imp.sourceAndFlags ) ==
			 fields::kPressureSourceCavitationCollapse ) {
			++taggedCav;
		}
	}
	std::printf( "  [Rayleigh-Plesset Collapse] collapsed=%u | impulses=%u (bus=%u) | maxShock=%.1f Pa\n",
				 cntAfter.cavitationCollapsed, cntAfter.collapseImpulseCount, pushedImpulses, maxCollapsePa );
	require(
		cntAfter.cavitationCollapsed > 0u && pushedImpulses > 0u && taggedCav == pushedImpulses &&
			maxCollapsePa > 1000.f,
		"Re-pressurized cavitation bubbles must undergo Rayleigh-Plesset collapse & emit FieldBus impulses!" );
	std::printf( "[PASS] Proof 3: Vapor-Pressure Cavitation & Rayleigh-Plesset Collapse verified!\n" );
}

// ===========================================================================
// PROOF 4: Darcy Porous Seepage + LiquidSpeciesGpu Optics + 3-Class Ihmsen
//          Secondary (Spray / Foam / Bubbles) + SurfaceDepositEventGpu Emission
// ===========================================================================
void testDarcySpeciesAndIhmsenSecondary( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> apicLib,
										 const ApicFlipLiquidConfig& baseCfg ) {
	// 4A. Darcy Hydraulic Head <-> Porous Matric Potential Coupling on PhysicalFieldBus.
	fields::PhysicalFieldBus bus;
	bus.initialize( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();

	auto porousCallback = []( void*, simd_float3 posM, fields::PorousSubstrateSample& out ) noexcept -> bool {
		out.porosity01 = 0.24f;
		out.poreRadiusUm = 15.f;
		out.permeabilityLog10M2 = -12.0f;
		out.baseContactAngleDeg = 42.f; // Hydrophilic stone
		out.coatingBarrier01 = ( posM.x < 0.f ) ? 0.0f : 1.0f;
		return true;
	};
	const auto hPor = bus.porousSubstrate().registerProducer( porousCallback, nullptr );
	require( hPor != fields::kInvalidProducerHandle, "Failed registering porous substrate producer" );

	const auto waterSpec = thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	std::array<ApicDarcyBoundaryCell, 2> cells = {
		ApicDarcyBoundaryCell{ ApicVec3{ -1.0f, 0.f, 0.f }, 0.02f, 500.f, 0.f, 0.0036f, 0.005f },
		ApicDarcyBoundaryCell{ ApicVec3{ +1.0f, 0.f, 0.f }, 0.02f, 500.f, 0.f, 0.0036f, 0.005f },
	};
	std::array<ApicDarcySeepageResult, 2> dRes{};
	const float totalDrainedMl = stepDarcyPorousCouplingCpu( bus, cells, waterSpec, 20.f, 0.5f, dRes );
	const auto darcyDeposits = bus.surfaceLiquid().drainSurfaceDeposits();

	std::printf( "  [Darcy Porous Coupling] stone: psi_m=%.1f Pa, q=%.3e m/s, drained=%.4f mL | "
				 "sealed: q=%.3e m/s, drained=%.4f mL | deposits=%zu\n",
				 dRes[0].matricPotentialPa, dRes[0].darcyFluxMps, dRes[0].drainedVolumeMl, dRes[1].darcyFluxMps,
				 dRes[1].drainedVolumeMl, darcyDeposits.size() );
	require( dRes[0].matricPotentialPa < -1000.f && dRes[0].darcyFluxMps > 0.f &&
				 dRes[0].drainedVolumeMl > 0.f && totalDrainedMl == dRes[0].drainedVolumeMl &&
				 cells[0].fluidDepthM < 0.02f && darcyDeposits.size() == 1u,
			 "Hydrophilic porous stone must pull positive Darcy seepage and emit SurfaceDepositEventGpu!" );
	require( dRes[1].darcyFluxMps == 0.f && dRes[1].drainedVolumeMl == 0.f && cells[1].fluidDepthM == 0.02f,
			 "Sealed impermeable barrier (coatingBarrier01=1) must produce zero Darcy seepage!" );

	// 4B. LiquidSpeciesGpu Optics Binding (FreshWater vs Fresh & Aged ArterialBlood).
	const auto bloodSpec = thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesArterialBlood );
	LiquidSmoothParams spWater{}, spBloodFresh{}, spBloodAged{};
	bindLiquidSpeciesOptics( spWater, waterSpec, 0.f, 20.f, 0.5f, 1.f );
	bindLiquidSpeciesOptics( spBloodFresh, bloodSpec, 0.f, 20.f, 0.5f, 1.f );
	bindLiquidSpeciesOptics( spBloodAged, bloodSpec, 12.f * 3600.f, 20.f, 0.5f, 0.1f );
	std::printf( "  [LiquidSpeciesGpu Optics] Water R=%.2f (IOR=%.3f) | FreshBlood R=%.1f (IOR=%.3f) | "
				 "AgedBlood R=%.1f (IOR=%.3f)\n",
				 spWater.beerLambertSigmaRgb.x, spWater.beerLambertSigmaRgb.w,
				 spBloodFresh.beerLambertSigmaRgb.x, spBloodFresh.beerLambertSigmaRgb.w,
				 spBloodAged.beerLambertSigmaRgb.x, spBloodAged.beerLambertSigmaRgb.w );
	require( spBloodFresh.beerLambertSigmaRgb.x > spWater.beerLambertSigmaRgb.x * 100.f &&
				 spBloodAged.beerLambertSigmaRgb.x > spBloodFresh.beerLambertSigmaRgb.x * 3.f &&
				 spBloodFresh.beerLambertSigmaRgb.w > spWater.beerLambertSigmaRgb.w,
			 "LiquidSpeciesGpu optics binding must reflect physical absorption, aging oxidation, and IOR!" );

	// 4C. 3-Class Ihmsen Secondary (Spray / Foam / Entrained Bubbles) + Impact Deposit Emission on GPU!
	ApicFlipLiquidConfig cfg = baseCfg;
	cfg.gridDimX = 32u;
	cfg.gridDimY = 32u;
	cfg.gridDimZ = 32u;
	cfg.maxParticles = 32768u;
	cfg.boundaryMarginCells = 2u;
	cfg.gridDxM = 0.06f;
	cfg.substepDtS = 0.004f;
	cfg.particlesPerCellRef = 1.0f; // Matches 1-particle-per-cell seeding below (fill == 1.0 inside pool)
	cfg.ihmsenWeberThreshold = 4.0f;
	cfg.ihmsenVorticityThreshold = 4.0f;

	ApicLiquidGpuRunner runner;
	runner.init( gpu, queue, apicLib, cfg );
	const std::vector<ApicLiquidPhaseGpu> bloodPhases = { makeApicPhaseFromLiquidSpecies( bloodSpec, 20.f ) };
	const std::vector<ApicLiquidSpeciesGpu> speciesTab = { bloodSpec };
	runner.uploadPhases( bloodPhases );
	runner.uploadLiquidSpecies( speciesTab );
	runner.resetSecondaryAndEvents();

	// Standing floor pool + violent downward plunging jet -> creates wave crest spray, turbulent foam,
	// plunging entrained bubbles, and primary floor impact deposits!
	std::vector<ApicLiquidParticle> splashParts;
	for ( int iz = 2; iz <= 6; ++iz ) {
		for ( int iy = 6; iy <= 24; ++iy ) {
			for ( int ix = 6; ix <= 24; ++ix ) {
				ApicParticleUnpacked u{};
				u.pos =
					ApicVec3{ float( ix ) * cfg.gridDxM, float( iy ) * cfg.gridDxM, float( iz ) * cfg.gridDxM };
				u.vel = ApicVec3{ 0.f, 0.f, ( iz == 2 ) ? -1.5f : 0.f };
				u.C =
					ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
				u.phaseId = 0u;
				u.flags = ApicParticleActive;
				splashParts.push_back( packApicParticle32( u ) );
			}
		}
	}
	for ( int iz = 7; iz <= 15; ++iz ) {
		for ( int iy = 12; iy <= 18; ++iy ) {
			for ( int ix = 12; ix <= 18; ++ix ) {
				ApicParticleUnpacked u{};
				u.pos =
					ApicVec3{ float( ix ) * cfg.gridDxM, float( iy ) * cfg.gridDxM, float( iz ) * cfg.gridDxM };
				u.vel = ApicVec3{ 4.0f, 1.5f * ( iy - 15 ), -7.0f };
				u.C =
					ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
				u.phaseId = 0u;
				u.flags = ApicParticleActive;
				splashParts.push_back( packApicParticle32( u ) );
			}
		}
	}
	runner.uploadParticles( splashParts );

	const float pVapBlood =
		apicEvalVaporPressurePa( bloodSpec.vaporPressure20CPa, bloodSpec.boilingTempK, 20.f );
	ApicMgpcgParams mp = makeApicMgpcgParams( cfg, pVapBlood );
	ApicSecondaryParams sp = makeApicSecondaryParams( cfg, bloodSpec );

	uint32_t maxSpray = 0u, maxFoam = 0u, maxBubbles = 0u;
	for ( uint32_t step = 0u; step < 8u; ++step ) {
		ApicSimParams g =
			makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( splashParts.size() ), 0u, step, 1u );
		(void)runner.stepMgpcg( g, mp, sp, 6u, true, true );
		const auto cnt = runner.readSecondaryCounters();
		maxSpray = std::max( maxSpray, cnt.sprayCount );
		maxFoam = std::max( maxFoam, cnt.foamCount );
		maxBubbles = std::max( maxBubbles, cnt.bubbleCount );
	}
	const auto finalCnt = runner.readSecondaryCounters();

	bus.beginFrame();
	const uint32_t pushedDeposits = runner.drainDepositsToFieldBus( bus );
	const auto drainedDeposits = bus.surfaceLiquid().drainSurfaceDeposits();
	uint32_t bloodTagged = 0u;
	for ( const auto& ev : drainedDeposits ) {
		require( std::isfinite( ev.volumeMl ) && ev.volumeMl > 0.f, "Invalid deposit event volume" );
		if ( fields::unpackDepositSpeciesId( ev.speciesAndFlags ) == fields::kLiquidSpeciesArterialBlood ) {
			++bloodTagged;
		}
	}
	std::printf( "  [Ihmsen 3-Class Secondary] peak Spray=%u | Foam=%u | Bubbles=%u | deposits=%u (bus=%u, "
				 "bloodTagged=%u)\n",
				 maxSpray, maxFoam, maxBubbles, finalCnt.depositEventCount, pushedDeposits, bloodTagged );
	require( maxSpray > 0u && maxFoam > 0u && maxBubbles > 0u,
			 "Plunging splash must spawn all 3 Ihmsen classes (Spray, Foam, and Entrained Bubbles)!" );
	require( finalCnt.sprayCount + finalCnt.foamCount + finalCnt.bubbleCount <= cfg.maxSecondaryParticles,
			 "Secondary counts must remain strictly bounded!" );
	require( pushedDeposits > 0u && bloodTagged == pushedDeposits,
			 "Droplet/spray impacts must emit species-tagged SurfaceDepositEventGpu to PhysicalFieldBus!" );

	// 4D. Explicit Bubble Buoyancy & Foam Decay verification in a calm zero-velocity submerged pool.
	std::vector<ApicLiquidParticle> calmPool;
	for ( int iz = 3; iz <= 14; ++iz ) {
		for ( int iy = 10; iy <= 22; ++iy ) {
			for ( int ix = 10; ix <= 22; ++ix ) {
				ApicParticleUnpacked u{};
				u.pos =
					ApicVec3{ float( ix ) * cfg.gridDxM, float( iy ) * cfg.gridDxM, float( iz ) * cfg.gridDxM };
				u.vel = ApicVec3{ 0.f, 0.f, 0.f };
				u.C =
					ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
				u.phaseId = 0u;
				u.flags = ApicParticleActive;
				calmPool.push_back( packApicParticle32( u ) );
			}
		}
	}
	runner.uploadParticles( calmPool );
	ApicSimParams calmBuild =
		makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( calmPool.size() ), 0u, 9u, 1u );
	calmBuild.enableGravity = 0u;
	calmBuild.enableSurfaceTension = 0u;
	(void)runner.buildCutCellGhostSystem( calmBuild, mp );

	runner.resetSecondaryAndEvents();
	auto* secBuf = static_cast<ApicSecondaryParticle*>( runner.bufSecondary.contents );
	auto* secCnt = static_cast<ApicSecondaryCountersGpu*>( runner.bufSecondaryCounters.contents );
	secBuf[0] = ApicSecondaryParticle{
		0.96f, 0.96f,
		0.36f, apicPackSecondaryMeta( ApicSecondaryBubble, ApicSecondaryFlagTrappedAir, sp.speciesId, 1.5f ),
		0.f,   0.f,
		0.f,   2.0f,
	};
	secBuf[1] = ApicSecondaryParticle{
		0.96f, 0.96f,
		0.60f, apicPackSecondaryMeta( ApicSecondaryFoam, ApicSecondaryFlagNone, sp.speciesId, 2.0f ),
		0.f,   0.f,
		0.f,   0.02f,
	};
	secCnt->totalAllocated = 2u;

	ApicSimParams calmStep = calmBuild;
	calmStep.enableGravity = 1u;
	for ( int s = 0; s < 30; ++s ) {
		(void)runner.stepSecondaryAndDeposits( calmStep, sp, false, true, false );
	}
	const ApicSecondaryParticle bubAfter = secBuf[0];
	const ApicSecondaryParticle foamAfter = secBuf[1];
	std::printf( "  [Secondary Dynamics] Bubble z: 0.360 -> %.3f m | Foam life: 0.020 -> %.3f s (cls=%u)\n",
				 bubAfter.posZ, foamAfter.lifeRemainingS, apicSecondaryClass( foamAfter.metaAndRadiusFp16 ) );
	require( bubAfter.posZ > 0.365f && std::isfinite( bubAfter.posZ ),
			 "Entrained bubble must rise buoyantly under gravity!" );
	require( apicSecondaryClass( foamAfter.metaAndRadiusFp16 ) == ApicSecondaryInactive &&
				 foamAfter.lifeRemainingS <= 0.f,
			 "Foam particle must cleanly decay to inactive after lifetime!" );
	std::printf(
		"[PASS] Proof 4: Darcy Seepage + LiquidSpeciesGpu Optics + Ihmsen Secondary + Deposits verified!\n" );
}

// ===========================================================================
// PROOF 5: CompressibleBlastField (Live Metal GPU + CPU Parity + Reflection
//          Amplification >1.8x + Mach Stem + Barrier Diffraction + Corridor
//          Channeling + Damage/SPL + PhysicalFieldBus)
// ===========================================================================
void testCompressibleBlastField( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> blastLib,
								 const CompressibleBlastFieldConfig& baseCfg ) {
	CompressibleBlastFieldConfig cfg = baseCfg;
	cfg.gridDimX = 32u;
	cfg.gridDimY = 32u;
	cfg.gridDimZ = 24u;
	cfg.gridDxM = 0.25f;
	cfg.maxDtS = 0.00015f;
	cfg.acousticDampingPerS = 0.f;
	cfg.slopeLimiterBeta = 1.8f; // Sharp TVD MC limiter for crisp shock & wall reflection capture

	CompressibleBlastGpuRunner runner;
	runner.init( gpu, queue, blastLib, cfg );

	const BlastVec3 origin{ 0.f, 0.f, 0.f };
	const float dtWeakS = 0.000060f;   // Strict 3D unsplit CFL <= 0.55 for 180 kPa / 600 K shocks
	const float dtStrongS = 0.000032f; // Strict 3D unsplit CFL <= 0.58 for 1.0 MPa / 800 K nonlinear shock

	auto runScenarioGpu = [&]( const std::vector<BlastObstacleGpu>& obs, const BlastSourceGpu& src,
							   const std::vector<BlastProbeGpu>& probes, uint32_t boundaryMode, uint32_t steps,
							   float stepDtS, double* outGpuMs = nullptr ) {
		runner.uploadObstacles( obs );
		runner.uploadProbes( probes );
		BlastSimParams p = makeBlastSimParams( cfg, origin, uint32_t( obs.size() ), uint32_t( probes.size() ),
											   stepDtS, 0u, boundaryMode );
		runner.reset( p );
		runner.injectDetonation( src, p );
		const double ms = runner.runSteps( p, steps, true );
		if ( outGpuMs ) {
			*outGpuMs = ms;
		}
		std::vector<BlastProbeSample> res( probes.size() );
		std::memcpy( res.data(), runner.bufSamples.contents, probes.size() * sizeof( BlastProbeSample ) );
		return res;
	};

	// 5A. Wall Reflection Amplification (> 1.8x incident overpressure via Rankine-Hugoniot nonlinear shock).
	const BlastSourceGpu wallSrc =
		makeBlastDetonation( BlastVec3{ 2.375f, 4.0f, 3.0f }, 0.85f, 1000000.f, 800.f );
	const std::vector<BlastProbeGpu> wallProbes = { makeBlastProbe( BlastVec3{ 4.625f, 4.0f, 3.0f } ) };
	const auto openSamples = runScenarioGpu( {}, wallSrc, wallProbes, BlastBoundaryOpenAll, 180u, dtStrongS );
	const std::vector<BlastObstacleGpu> rigidWall = {
		makeBlastBoxObstacle( BlastVec3{ 5.375f, 4.0f, 3.0f }, BlastVec3{ 0.50f, 3.5f, 2.5f } ) };
	double wallGpuMs = 0.0;
	const auto wallSamples =
		runScenarioGpu( rigidWall, wallSrc, wallProbes, BlastBoundaryOpenAll, 180u, dtStrongS, &wallGpuMs );
	const float reflRatio =
		wallSamples[0].peakOverpressurePa / std::max( 1.f, openSamples[0].peakOverpressurePa );
	std::printf( "  [Blast Wall Reflection] open=%.1f Pa | wall=%.1f Pa -> %.2fx amplification (SPL=%.1f dB, "
				 "180 steps GPU=%.2f ms)\n",
				 openSamples[0].peakOverpressurePa, wallSamples[0].peakOverpressurePa, reflRatio,
				 wallSamples[0].acousticSplDb, wallGpuMs );
	require( std::isfinite( reflRatio ) && openSamples[0].peakOverpressurePa > 2000.f && reflRatio > 1.8f,
			 "Rigid wall reflection must amplify peak overpressure by > 1.8x incident!" );
	const auto dmg = assessBlastDamage( wallSamples[0], cfg );
	require( dmg.glassShattered && wallSamples[0].acousticSplDb > 140.f,
			 "Blast damage assessment must detect glass shatter & high SPL dB!" );

	// 5B. Ground Mach Stem Reflection (Rigid Floor vs Open Bottom).
	const BlastSourceGpu airburstSrc =
		makeBlastDetonation( BlastVec3{ 4.0f, 4.0f, 1.25f }, 0.50f, 180000.f, 600.f );
	const std::vector<BlastProbeGpu> groundProbes = { makeBlastProbe( BlastVec3{ 5.375f, 4.0f, 0.125f } ) };
	const auto airOpen = runScenarioGpu( {}, airburstSrc, groundProbes, BlastBoundaryOpenAll, 110u, dtWeakS );
	const auto airMach =
		runScenarioGpu( {}, airburstSrc, groundProbes, BlastBoundaryRigidFloor, 110u, dtWeakS );
	std::printf( "  [Blast Ground Mach Stem] openBottom=%.1f Pa | rigidFloor=%.1f Pa (%.2fx)\n",
				 airOpen[0].peakOverpressurePa, airMach[0].peakOverpressurePa,
				 airMach[0].peakOverpressurePa / std::max( 1.f, airOpen[0].peakOverpressurePa ) );
	require( airMach[0].peakOverpressurePa > airOpen[0].peakOverpressurePa * 1.4f &&
				 airMach[0].positiveImpulsePaS > airOpen[0].positiveImpulsePaS * 1.3f,
			 "Rigid ground reflection / Mach stem must strongly amplify ground-level blast peak & impulse!" );

	// 5C. Barrier Diffraction Shadow (behind finite barrier vs symmetric unobstructed probe).
	const BlastSourceGpu barSrc = makeBlastDetonation( BlastVec3{ 4.0f, 4.0f, 2.5f }, 0.50f, 180000.f, 600.f );
	const std::vector<BlastObstacleGpu> barrier = {
		makeBlastBoxObstacle( BlastVec3{ 5.125f, 4.0f, 2.5f }, BlastVec3{ 0.25f, 1.0f, 1.25f } ) };
	const std::vector<BlastProbeGpu> barProbes = {
		makeBlastProbe( BlastVec3{ 5.875f, 4.0f, 2.5f } ), // shadow behind barrier (r = 1.875 m)
		makeBlastProbe( BlastVec3{ 2.125f, 4.0f, 2.5f } ), // unobstructed symmetric mirror (r = 1.875 m)
	};
	const auto barRes = runScenarioGpu( barrier, barSrc, barProbes, BlastBoundaryOpenAll, 135u, dtWeakS );
	std::printf( "  [Blast Barrier Diffraction] unobstructed=%.1f Pa | shadow=%.1f Pa (ratio=%.2f)\n",
				 barRes[1].peakOverpressurePa, barRes[0].peakOverpressurePa,
				 barRes[0].peakOverpressurePa / std::max( 1.f, barRes[1].peakOverpressurePa ) );
	require( barRes[0].peakOverpressurePa < barRes[1].peakOverpressurePa * 0.80f &&
				 barRes[0].peakOverpressurePa > 50.f,
			 "Solid barrier must create acoustic/blast shadow while allowing physical edge diffraction!" );

	// 5D. Corridor Channeling (guided 4-wall duct vs open field at identical 2.75 m range).
	const BlastSourceGpu corrSrc =
		makeBlastDetonation( BlastVec3{ 2.25f, 4.0f, 3.0f }, 0.50f, 180000.f, 600.f );
	const std::vector<BlastProbeGpu> corrProbes = { makeBlastProbe( BlastVec3{ 5.0f, 4.0f, 3.0f } ) };
	const auto corrOpen = runScenarioGpu( {}, corrSrc, corrProbes, BlastBoundaryOpenAll, 140u, dtWeakS );
	const std::vector<BlastObstacleGpu> corrWalls = {
		makeBlastBoxObstacle( BlastVec3{ 4.0f, 2.5f, 3.0f }, BlastVec3{ 3.5f, 0.625f, 2.5f } ),
		makeBlastBoxObstacle( BlastVec3{ 4.0f, 5.5f, 3.0f }, BlastVec3{ 3.5f, 0.625f, 2.5f } ),
		makeBlastBoxObstacle( BlastVec3{ 4.0f, 4.0f, 1.5f }, BlastVec3{ 3.5f, 1.5f, 0.625f } ),
		makeBlastBoxObstacle( BlastVec3{ 4.0f, 4.0f, 4.5f }, BlastVec3{ 3.5f, 1.5f, 0.625f } ),
	};
	const auto corrDuct = runScenarioGpu( corrWalls, corrSrc, corrProbes, BlastBoundaryOpenAll, 140u, dtWeakS );
	std::printf( "  [Blast Corridor Channeling] open=%.1f Pa (I=%.2f Pa*s) | corridor=%.1f Pa (I=%.2f Pa*s)\n",
				 corrOpen[0].peakOverpressurePa, corrOpen[0].positiveImpulsePaS, corrDuct[0].peakOverpressurePa,
				 corrDuct[0].positiveImpulsePaS );
	require( corrDuct[0].peakOverpressurePa > corrOpen[0].peakOverpressurePa * 1.4f &&
				 corrDuct[0].positiveImpulsePaS > corrOpen[0].positiveImpulsePaS * 1.4f,
			 "Corridor walls must channel blast energy to sustain higher downrange overpressure & impulse!" );

	// 5E. CPU <-> Metal GPU Parity & PhysicalFieldBus VelocityAndPressurePort + ThermalAndPhasePort!
	const BlastSourceGpu paritySrc =
		makeBlastDetonation( BlastVec3{ 3.125f, 4.0f, 3.0f }, 0.55f, 180000.f, 600.f );
	CompressibleBlastFieldConfig parityCfg = cfg;
	parityCfg.maxDtS = dtWeakS;
	CompressibleBlastFieldSolver cpuSolver( parityCfg, origin );
	cpuSolver.setBoundaryMode( BlastBoundaryOpenAll );
	cpuSolver.setObstacles( rigidWall );
	cpuSolver.injectDetonation( paritySrc );
	for ( int s = 0; s < 45; ++s ) {
		(void)cpuSolver.stepCpu( dtWeakS );
	}
	const auto gpu45 = runScenarioGpu( rigidWall, paritySrc, wallProbes, BlastBoundaryOpenAll, 45u, dtWeakS );
	const BlastProbeSample cpu45 = cpuSolver.samplePoint( BlastVec3{ 4.625f, 4.0f, 3.0f } );
	const float relDiff = std::fabs( cpu45.peakOverpressurePa - gpu45[0].peakOverpressurePa ) /
						  std::max( 1.f, gpu45[0].peakOverpressurePa );
	std::printf( "  [Blast CPU/GPU Parity] CPU=%.1f Pa | GPU=%.1f Pa (relDiff=%.4f)\n",
				 cpu45.peakOverpressurePa, gpu45[0].peakOverpressurePa, relDiff );
	require( relDiff < 0.03f, "CPU and Metal GPU MUSCL-HLLC solvers must agree within 3%!" );

	fields::PhysicalFieldBus bus;
	bus.initialize( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	require( cpuSolver.attachToFieldBus( bus ), "Failed attaching CompressibleBlastFieldSolver to FieldBus" );
	const auto vpSample = bus.velocityPressure().sampleVelocityPressure( simd_float3{ 3.5f, 4.0f, 3.0f } );
	const auto thSample = bus.thermalPhase().sampleThermal( simd_float3{ 3.125f, 4.0f, 3.0f } );
	const uint32_t blastImpulses = cpuSolver.emitPressureImpulsesToBus( bus, wallProbes, 100.f );
	cpuSolver.detachFromFieldBus();
	std::printf( "  [Blast FieldBus] overP=%.1f Pa, temp=%.1f K, impulses=%u\n", vpSample.overpressurePa,
				 thSample.temperatureK, blastImpulses );
	require( std::isfinite( vpSample.overpressurePa ) && thSample.temperatureK > 320.f && blastImpulses > 0u,
			 "CompressibleBlastField must publish live velocity/pressure, thermal fireball, and impulses!" );
	std::printf( "[PASS] Proof 5: CompressibleBlastField 3D MUSCL-KT (GPU+CPU+FieldBus) verified!\n" );
}

// ===========================================================================
// PROOF 6: XpbdSoftBodyCloth Multi-Chamber Pneumatic / Hydraulic + Wall-Stress
//          Rupture & Directional Bernoulli Orifice Jets + 1T==18T Determinism
// ===========================================================================
void testXpbdMultiChamberAndOrificeJets( const XpbdSoftBodyClothConfig& baseCfg ) {
	XpbdSoftBodyClothConfig cfg = baseCfg;
	cfg.gravityMps2 = 0.f; // Zero gravity isolates pressure inflation & jet rocket thrust cleanly!
	cfg.substepsPerFrame = 6u;
	cfg.solverIterations = 2u;
	cfg.globalDampingPerS = 0.35f;

	XpbdSoftBodyClothSolver solver( cfg );

	// Two independent sealed pneumatic chambers at differential pressures (3.0 atm vs 1.2 atm).
	XpbdPressureChamberDesc pHigh{};
	pHigh.medium = XpbdChamberMedium::PneumaticGas;
	pHigh.ambientPressurePa = 101325.f;
	pHigh.initialPressurePa = 303975.f; // 3.0 atm
	pHigh.adiabaticGamma = 1.4f;
	pHigh.fluidDensityKgM3 = 1.225f;
	pHigh.ruptureStressPa = 5.0e7f; // Do not auto-rupture yet
	pHigh.dischargeCoeffCd = 0.62f;

	XpbdPressureChamberDesc pLow = pHigh;
	pLow.initialPressurePa = 121590.f; // 1.2 atm

	// Third chamber: nearly incompressible hydraulic liquid bladder (K = 2.15 GPa).
	XpbdPressureChamberDesc pHydro{};
	pHydro.medium = XpbdChamberMedium::HydraulicLiquid;
	pHydro.ambientPressurePa = 101325.f;
	pHydro.initialPressurePa = 101325.f;
	pHydro.bulkModulusPa = 2.15e9f;
	pHydro.fluidDensityKgM3 = 1000.f;
	pHydro.ruptureStressPa = 5.0e8f;

	const auto [chHigh, baseHigh] =
		solver.addPressurizedIcosahedronChamber( XpbdVec3{ -1.5f, 0.f, 1.f }, 0.25f, 0.6f, 6.e-4f, pHigh );
	const auto [chLow, baseLow] =
		solver.addPressurizedIcosahedronChamber( XpbdVec3{ +1.5f, 0.f, 1.f }, 0.25f, 0.6f, 6.e-4f, pLow );
	const auto [chHydro, baseHydro] =
		solver.addPressurizedIcosahedronChamber( XpbdVec3{ 0.f, 1.5f, 1.f }, 0.25f, 1.2f, 2.e-4f, pHydro );
	(void)baseLow;
	solver.finalizeTopology();

	// Apply inward compressive impulse to hydraulic bladder to verify near-incompressibility.
	for ( uint32_t i = 0u; i < 12u; ++i ) {
		const XpbdVec3 p = solver.position( baseHydro + i );
		const XpbdVec3 inward = simd_normalize( XpbdVec3{ 0.f, 1.5f, 1.f } - p ) * 1.5f;
		solver.setVelocity( baseHydro + i, inward );
	}

	for ( int f = 0; f < 30; ++f ) {
		solver.step( 1.f / 60.f );
	}
	const auto stHigh = solver.chamberState( chHigh );
	const auto stLow = solver.chamberState( chLow );
	const auto stHydro = solver.chamberState( chHydro );
	const float ratioHigh = stHigh.currentVolumeM3 / stHigh.restVolumeM3;
	const float ratioLow = stLow.currentVolumeM3 / stLow.restVolumeM3;
	const float hydroDrift = std::fabs( stHydro.currentVolumeM3 - stHydro.restVolumeM3 ) / stHydro.restVolumeM3;
	std::printf( "  [XPBD Multi-Chamber] High(3atm) V/V0=%.3f P=%.0f Pa | Low(1.2atm) V/V0=%.3f P=%.0f Pa | "
				 "Hydraulic |dV/V0|=%.4f\n",
				 ratioHigh, stHigh.currentPressurePa, ratioLow, stLow.currentPressurePa, hydroDrift );
	require(
		ratioHigh > ratioLow * 1.05f && stHigh.currentPressurePa > stLow.currentPressurePa,
		"High-pressure chamber must inflate strictly more than low-pressure chamber with zero crosstalk!" );
	require( hydroDrift < 0.05f, "Hydraulic liquid chamber must preserve volume under compressive load!" );

	// 6B. Explicit Puncture -> Exact Bernoulli Orifice Exit Speed + Rocket Thrust Recoil + FieldBus!
	const float orificeArea = 3.0e-4f;
	const float cd = 0.62f;
	solver.punctureChamber( chHigh, 0u, orificeArea, cd );
	solver.step( 1.f / 60.f );
	require( solver.activeOrificeJetCount() >= 1u,
			 "Punctured pressurized chamber must emit active orifice jet!" );
	XpbdOrificeJetEvent jet0{};
	for ( const auto& j : solver.orificeJets() ) {
		if ( j.chamberId == chHigh && j.exitSpeedMps > 0.f ) {
			jet0 = j;
			break;
		}
	}
	const auto stAfter1 = solver.chamberState( chHigh );
	const float rhoEff =
		std::max( 0.02f, stAfter1.fluidDensityKgM3 * ( stAfter1.remainingMassFrac01 * stAfter1.restVolumeM3 ) /
							 std::max( stAfter1.currentVolumeM3, 0.05f * stAfter1.restVolumeM3 ) );
	const float expectedV =
		cd *
		std::sqrt( 2.f * std::max( 0.f, stAfter1.currentPressurePa - stAfter1.ambientPressurePa ) / rhoEff );
	const float vRelErr = std::fabs( jet0.exitSpeedMps - expectedV ) / std::max( 1.f, expectedV );

	fields::PhysicalFieldBus bus;
	bus.initialize( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	const uint32_t jetEvents = solver.emitOrificeJetsToFieldBus( bus, 1.f / 60.f );
	const auto drainedJets = bus.velocityPressure().drainPressureImpulses();
	require( jetEvents >= 1u && !drainedJets.empty() &&
				 fields::unpackPressureSourceKind( drainedJets[0].sourceAndFlags ) ==
					 fields::kPressureSourcePneumaticRupture,
			 "Orifice jet must publish kPressureSourcePneumaticRupture impulse onto PhysicalFieldBus!" );

	const XpbdVec3 initialJetDir = jet0.jetDirUnit;
	for ( int f = 0; f < 25; ++f ) {
		solver.step( 1.f / 60.f );
	}
	XpbdVec3 vCom{ 0.f, 0.f, 0.f };
	for ( uint32_t i = 0u; i < 12u; ++i ) {
		vCom += solver.velocity( baseHigh + i );
	}
	vCom /= 12.f;
	const float recoilSpeed = simd_dot( vCom, -initialJetDir );
	const auto stDep = solver.chamberState( chHigh );
	std::printf( "  [XPBD Bernoulli Orifice Jet] v_exit=%.1f m/s (oracle=%.1f, err=%.3f) | thrust=%.2f N | "
				 "recoil=%.3f m/s | massRem=%.3f\n",
				 jet0.exitSpeedMps, expectedV, vRelErr, jet0.thrustForceN, recoilSpeed,
				 stDep.remainingMassFrac01 );
	require( vRelErr < 0.08f && jet0.thrustForceN > 1.f && recoilSpeed > 0.2f &&
				 stDep.remainingMassFrac01 < 0.99f,
			 "Bernoulli orifice jet must match v=Cd*sqrt(2*dP/rho), deplete mass, and recoil opposite jet!" );

	// 6C. Wall-Stress Auto-Rupture + Bitwise 1T == 18T Determinism!
	auto runDetSim = [&]( uint32_t threads ) {
		XpbdSoftBodyClothSolver s( cfg );
		XpbdPressureChamberDesc thin = pHigh;
		thin.wallThicknessM = 0.001f;
		thin.ruptureStressPa =
			5.0e5f; // Hoop stress ~ 202k * 0.25 / 0.002 = 25 MPa >> 0.5 MPa -> auto-ruptures!
		const auto [c0, b0] =
			s.addPressurizedIcosahedronChamber( XpbdVec3{ -1.f, 0.f, 1.f }, 0.25f, 0.5f, 5.e-4f, thin );
		const auto [c1, b1] =
			s.addPressurizedIcosahedronChamber( XpbdVec3{ +1.f, 0.f, 1.f }, 0.25f, 0.5f, 5.e-4f, pLow );
		(void)b0;
		(void)b1;
		s.finalizeTopology();
		for ( int f = 0; f < 10; ++f ) {
			s.step( 1.f / 60.f, {}, threads );
		}
		require( s.chamberState( c0 ).ruptured && !s.chamberState( c1 ).ruptured,
				 "Thin high-pressure vessel must auto-rupture while low-pressure vessel stays intact!" );
		std::vector<XpbdVec3> outPos;
		outPos.reserve( s.particleCount() );
		for ( size_t i = 0u; i < s.particleCount(); ++i ) {
			outPos.push_back( s.position( uint32_t( i ) ) );
		}
		return outPos;
	};
	const auto pos1T = runDetSim( 1u );
	const auto pos18T = runDetSim( 18u );
	require( pos1T.size() == pos18T.size() &&
				 std::memcmp( pos1T.data(), pos18T.data(), pos1T.size() * sizeof( XpbdVec3 ) ) == 0,
			 "XPBD multi-chamber rupture solver MUST be 100% bitwise deterministic (1T == 18T)!" );
	std::printf(
		"[PASS] Proof 6: XPBD Multi-Chamber + Rupture Bernoulli Jets + 1T==18T Determinism verified!\n" );
}

// ===========================================================================
// PROOF 7: AeroVortexField 32,768-Vortex 30-Bit Morton Barnes-Hut/FMM (>10x
//          Speedup & <2% Rel-L2 vs Direct) + Bernoulli/Venturi + Magnus + Bus
// ===========================================================================
void testAeroBarnesHutVenturiAndMagnus( const AeroVortexFieldConfig& baseCfg ) {
	AeroVortexFieldConfig cfg = baseCfg;
	cfg.maxVortexParticles = 32768u;
	cfg.curlNoiseAmplitudeMps = 0.f; // Pure Biot-Savart oracle comparison
	cfg.stylizeVortexGain = 1.f;

	AeroVortexFieldSolver field( cfg );
	field.setBarnesHutEnabled( true );
	field.setBarnesHutTheta( 0.50f );

	// Emit 32,768 vortices distributed across 3D multi-ring + shear-layer structures!
	uint32_t rng = 0x9E3779B9u;
	auto nextF = [&]() {
		rng ^= rng << 13u;
		rng ^= rng >> 17u;
		rng ^= rng << 5u;
		return float( rng & 0xFFFFFFu ) / float( 0x1000000u );
	};
	for ( uint32_t i = 0u; i < 32768u; ++i ) {
		const uint32_t cluster = i & 7u;
		const float cx = ( ( cluster & 1u ) ? 3.5f : -3.5f );
		const float cy = ( ( cluster & 2u ) ? 3.5f : -3.5f );
		const float cz = ( ( cluster & 4u ) ? 3.5f : -3.5f );
		const float px = cx + ( nextF() - 0.5f ) * 4.0f;
		const float py = cy + ( nextF() - 0.5f ) * 4.0f;
		const float pz = cz + ( nextF() - 0.5f ) * 4.0f;
		const float ax = ( nextF() - 0.5f ) * 0.04f;
		const float ay = ( nextF() - 0.5f ) * 0.04f;
		const float az = 0.02f + ( nextF() - 0.5f ) * 0.04f;
		field.emitVortex( AeroVec3{ px, py, pz }, AeroVec3{ ax, ay, az }, 0.14f, 10.f );
	}
	require( field.activeVortexCount() == 32768u, "Expected 32,768 active vortices" );
	field.rebuildBarnesHutTree();
	require( field.barnesHutNodeCount() > 100u,
			 "Barnes-Hut octree must build internal nodes for 32,768 vortices" );

	// 256 deterministic query points spanning the 32,768-vortex domain.
	std::vector<AeroVec3> queries;
	queries.reserve( 256u );
	for ( uint32_t q = 0u; q < 256u; ++q ) {
		queries.push_back(
			AeroVec3{ ( nextF() - 0.5f ) * 14.f, ( nextF() - 0.5f ) * 14.f, ( nextF() - 0.5f ) * 14.f } );
	}

	std::vector<AeroVec3> directVel( queries.size() );
	std::vector<AeroVec3> bhVel( queries.size() );

	const auto t0 = std::chrono::steady_clock::now();
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		directVel[i] = field.evaluateVelocityDirectCpu( queries[i] );
	}
	const auto t1 = std::chrono::steady_clock::now();
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		bhVel[i] = field.evaluateVelocityBarnesHutCpu( queries[i] );
	}
	const auto t2 = std::chrono::steady_clock::now();

	const double directMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
	const double bhMs = std::chrono::duration<double, std::milli>( t2 - t1 ).count();
	const double speedup = directMs / std::max( bhMs, 1.e-6 );

	double errSq = 0.0;
	double refSq = 0.0;
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		const AeroVec3 d = bhVel[i] - directVel[i];
		require( std::isfinite( bhVel[i].x ) && std::isfinite( bhVel[i].y ) && std::isfinite( bhVel[i].z ),
				 "Barnes-Hut velocity NaN/Inf" );
		errSq += double( simd_dot( d, d ) );
		refSq += double( simd_dot( directVel[i], directVel[i] ) );
	}
	const double relL2 = std::sqrt( errSq / std::max( refSq, 1.e-18 ) );
	std::printf( "  [Aero 32,768-Vortex Barnes-Hut/FMM] direct=%.2f ms | BH=%.2f ms (%.1fx speedup) | "
				 "relL2Err=%.4f%% | nodes=%u\n",
				 directMs, bhMs, speedup, relL2 * 100.0, field.barnesHutNodeCount() );
	require( relL2 < 0.02 && speedup > 10.0,
			 "32,768-vortex Barnes-Hut/FMM must achieve <2% rel-L2 error and >10x speedup vs direct oracle!" );

	// Step all 32,768 vortices on 18 cores via O(N log N) Barnes-Hut tree and verify 0 NaN/Inf.
	const auto ts0 = std::chrono::steady_clock::now();
	field.stepCpu( 0.008f );
	const auto ts1 = std::chrono::steady_clock::now();
	const double stepMs = std::chrono::duration<double, std::milli>( ts1 - ts0 ).count();
	for ( const auto& v : field.vortices() ) {
		require( std::isfinite( v.posAndCoreRadiusM.x ) && std::isfinite( v.strengthAndAgeS.x ),
				 "32,768-vortex stepCpu produced NaN/Inf!" );
	}
	std::printf( "  [Aero 32,768-Vortex Step] O(N log N) 18-core stepCpu=%.2f ms (0 NaN/Inf)\n", stepMs );

	// 7B. Bernoulli/Venturi Low-Pressure Suction + PhysicalFieldBus VelocityAndPressurePort!
	AeroVortexFieldSolver ringField( cfg );
	ringField.setAmbientWind( AeroVec3{ 0.f, 0.f, 0.f } );
	ringField.emitVortexRing( AeroVec3{ 0.f, 0.f, 0.f }, AeroVec3{ 0.f, 0.f, 1.f }, 0.5f, 18.f, 32u, 0.10f,
							  5.f );
	const AeroDynamicPressureSample dpCenter = ringField.queryDynamicPressure( AeroVec3{ 0.f, 0.f, 0.f }, 0.f );
	std::printf( "  [Aero Venturi Suction] |u|=%.2f m/s | q_dyn=%.1f Pa | suction=%.1f Pa | |omega|=%.1f /s\n",
				 simd_length( dpCenter.velocityMps ), dpCenter.dynamicPressurePa, dpCenter.bernoulliSuctionPa,
				 dpCenter.vorticityMagPerS );
	require( dpCenter.dynamicPressurePa > 50.f && dpCenter.bernoulliSuctionPa < -50.f &&
				 std::fabs( dpCenter.bernoulliSuctionPa + dpCenter.dynamicPressurePa ) < 1.e-3f,
			 "Vortex core flow must generate exact negative Bernoulli/Venturi suction pressure!" );

	fields::PhysicalFieldBus bus;
	bus.initialize( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	require( ringField.attachToFieldBus( bus ), "Failed attaching AeroVortexField to PhysicalFieldBus" );
	const auto busSample = bus.velocityPressure().sampleVelocityPressure( simd_float3{ 0.f, 0.f, 0.f } );
	const std::array<AeroVec3, 1> probePos = { AeroVec3{ 0.f, 0.f, 0.f } };
	const uint32_t venturiEvents = ringField.emitPressureImpulsesToBus( bus, probePos, 10.f );
	const auto drainedVenturi = bus.velocityPressure().drainPressureImpulses();
	ringField.detachFromFieldBus();
	require( busSample.overpressurePa < -50.f && venturiEvents == 1u && drainedVenturi.size() == 1u &&
				 fields::unpackPressureSourceKind( drainedVenturi[0].sourceAndFlags ) ==
					 fields::kPressureSourceVenturiSuction,
			 "AeroVortexField must publish Venturi suction sample & impulse onto PhysicalFieldBus!" );

	// 7C. Exact Robins-Magnus Spinning-Body Lift Force!
	AeroVortexFieldSolver magnusField( cfg );
	magnusField.setAmbientWind( AeroVec3{ 10.f, 0.f, 0.f } );
	const float R = 0.11f;
	const float A = std::numbers::pi_v<float> * R * R;
	const float cm = 0.85f;
	const AeroVec3 omega{ 0.f, 0.f, 50.f };
	const AeroVec3 fMagnus =
		magnusField.computeMagnusForce( AeroVec3{ 0.f, 0.f, 0.f }, AeroVec3{ 0.f, 0.f, 0.f }, omega, R, A, cm );
	// omega x u_rel = (0,0,50) x (10,0,0) = (0, +500, 0)
	const float expectedFy = 0.5f * cfg.airDensityKgM3 * cm * R * A * 500.f;
	std::printf( "  [Aero Magnus Lift] F=(%.4f, %.4f, %.4f) N (analytical Fy=%.4f N)\n", fMagnus.x, fMagnus.y,
				 fMagnus.z, expectedFy );
	require( std::fabs( fMagnus.x ) < 1.e-4f && std::fabs( fMagnus.z ) < 1.e-4f &&
				 std::fabs( fMagnus.y - expectedFy ) < 1.e-4f,
			 "computeMagnusForce must match exact Robins-Magnus analytical lift formula!" );
	std::printf(
		"[PASS] Proof 7: AeroVortexField 32,768-Vortex Barnes-Hut/FMM + Venturi + Magnus verified!\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Silicon Metal GPU device found" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed creating Metal command queue" );

			std::printf( "===============================================================================\n" );
			std::printf( "OrraMetal Wave B Lane 2: Frontier Pressure & Blast Physics Verification Suite\n" );
			std::printf( "GPU: %s\n", gpu.name.UTF8String );
			std::printf( "===============================================================================\n" );

			CompressibleBlastFieldConfig blastCfg{};
			ApicFlipLiquidConfig apicCfg{};
			SparseFluidVdbConfig vdbCfg{};
			AeroVortexFieldConfig aeroCfg{};
			XpbdSoftBodyClothConfig xpbdCfg{};
			testConfigsAndAbi( blastCfg, apicCfg, vdbCfg, aeroCfg, xpbdCfg );

			id<MTLLibrary> apicLib = compileMetal(
				gpu,
				loadMergedMetalSource( "OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.h",
									   "OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.metal",
									   "ApicFlipLiquid.h" ),
				"ApicFlipLiquid.metal" );
			id<MTLLibrary> vdbLib = compileMetal(
				gpu,
				loadMergedMetalSource( "OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.h",
									   "OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.metal",
									   "SparseFluidVdb.h" ),
				"SparseFluidVdb.metal" );
			id<MTLLibrary> blastLib = compileMetal(
				gpu,
				loadMergedMetalSource( "OrraMetal/Engine/Physics/Frontier/CompressibleBlastField.h",
									   "OrraMetal/Engine/Physics/Frontier/CompressibleBlastField.metal",
									   "CompressibleBlastField.h" ),
				"CompressibleBlastField.metal" );

			testApicMgpcgGhostFluidAndCutCell( gpu, queue, apicLib, apicCfg );
			testSparseVdbMgpcgAndCutCell( gpu, queue, vdbLib, vdbCfg );
			testVaporPressureCavitation( gpu, queue, apicLib, apicCfg );
			testDarcySpeciesAndIhmsenSecondary( gpu, queue, apicLib, apicCfg );
			testCompressibleBlastField( gpu, queue, blastLib, blastCfg );
			testXpbdMultiChamberAndOrificeJets( xpbdCfg );
			testAeroBarnesHutVenturiAndMagnus( aeroCfg );

			std::printf( "===============================================================================\n" );
			std::printf( "ALL 6 FRONTIER PRESSURE & BLAST PHYSICS PROOFS PASSED! (0 NaN/Inf)\n" );
			std::printf( "===============================================================================\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
