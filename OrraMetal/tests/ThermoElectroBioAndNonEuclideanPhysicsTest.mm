// Live Apple Silicon Metal 3.1 Verification Suite for OrraMetal Physics Wave C2:
//   1. ThermodynamicsAndFirePropagation (.h, .hpp, .metal, config JSON)
//   2. ElectromechanicsAndCircuitPhysics (.h, .hpp, config JSON)
//   3. InteractiveBioAndSlicingPhysics (.h, .hpp, config JSON)
//   4. NonEuclideanAndMultiFramePhysics (.h, .hpp, config JSON)
//
// Suites:
//   0. ABI static_asserts, mirrored JSON config loading via ConfigBootstrap,
//      programmatic overrides, negative controls & zero-cost disabled paths.
//   1. Sealed burning room O2 depletion -> hot smoldering -> vent open backdraft
//      heat + pressure spike, buoyant plume impulse, Water/Foam/CO2 suppression,
//      Ice -> Meltwater -> Steam latent-heat phase transitions, and structural
//      steel thermal softening at 650 C.
//   2. Ferromagnetic dipole attraction + Curie cutoff, Lenz eddy-current braking,
//      dielectric breakdown & wet saline SurfaceLiquidField puddle arc routing,
//      hydraulic/gear/clutch/ratchet/pulley transmissions, and power-grid sag.
//   3. 5-finger tendon grasp force-closure on cylinder hilt & climbable ledge
//      (zero clipping + DualSense trigger resistance), well-aligned blade cut vs
//      flat slap vs sloped armor deflection, and steel-on-steel parry bind/slide.
//   4. Spherical planetary Kepler orbit, rotating-ring exact Coriolis deflection,
//      zero-G magnetic-boot lock, split-collider portal crossing conserving energy
//      & momentum (< 1e-4), and smooth local time-dilation bubble traversal.
//   5. Live Metal 3.1 3D thermal/combustion kernel CPU <-> GPU parity (< 1e-4)
//      and 0 steady-state C++ heap allocations across all four solvers.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp"
#include "Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp"
#include "Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp"
#include "Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <simd/simd.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

thread_local bool gTrackThreadAllocs = false;
thread_local uint64_t gThreadAllocCount = 0ull;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackThreadAllocs ) {
		++gThreadAllocCount;
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gThreadAllocCount = 0ull;
		gTrackThreadAllocs = true;
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThreadAllocs = false; }

	[[nodiscard]] uint64_t allocations() const noexcept { return gThreadAllocCount; }
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::physics::frontier;

int gFailures = 0;

inline void checkCond( bool cond, std::string_view expr, std::string_view file, int line ) noexcept {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] %.*s:%d -> %.*s\n", int( file.size() ), file.data(), line,
					  int( expr.size() ), expr.data() );
		++gFailures;
	}
}

inline void checkNear( double a, double b, double eps, std::string_view expr, std::string_view file,
					   int line ) noexcept {
	if ( !std::isfinite( a ) || !std::isfinite( b ) || std::fabs( a - b ) > eps ) {
		std::fprintf( stderr, "[FAIL] %.*s:%d -> |%.6g - %.6g| > %.6g (%.*s)\n", int( file.size() ),
					  file.data(), line, a, b, eps, int( expr.size() ), expr.data() );
		++gFailures;
	}
}

#define CHECK( cond ) checkCond( static_cast<bool>( cond ), #cond, __FILE__, __LINE__ )
#define CHECK_NEAR( a, b, eps )                                                                                \
	checkNear( static_cast<double>( a ), static_cast<double>( b ), static_cast<double>( eps ),                 \
			   #a " vs " #b, __FILE__, __LINE__ )

[[nodiscard]] float relDiff( float a, float b ) noexcept {
	const float denom = std::max( 1.0f, std::max( std::fabs( a ), std::fabs( b ) ) );
	return std::fabs( a - b ) / denom;
}

[[nodiscard]] std::string loadMergedMetalSource( const std::filesystem::path& headerPath,
												 const std::filesystem::path& metalPath,
												 std::string_view stripInclude ) {
	auto readFiltered = []( const std::filesystem::path& p, std::string_view stripInc ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "Missing shader/header file: " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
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
	return readFiltered( headerPath, {} ) + "\n" + readFiltered( metalPath, stripInclude );
}

struct AllWaveC2Configs {
	ThermodynamicsAndFirePropagationConfig thermo{};
	ElectromechanicsAndCircuitPhysicsConfig electro{};
	InteractiveBioAndSlicingPhysicsConfig bio{};
	NonEuclideanAndMultiFramePhysicsConfig nonEuclid{};
};

// ============================================================================
// SUITE 0: Exact ABI static_asserts, Mirrored JSON Config Loading,
//          Overrides, Negative Controls & Disabled Paths
// ============================================================================
void suite0AbiAndConfigs( AllWaveC2Configs& outCfgs ) {
	static_assert( sizeof( ThermoVoxelCell ) == 64u );
	static_assert( alignof( ThermoVoxelCell ) == 16u );
	static_assert( sizeof( ThermoGridParams ) == 128u );
	static_assert( alignof( ThermoGridParams ) == 16u );
	static_assert( sizeof( ThermoPlumeImpulseSample ) == 32u );
	static_assert( BootstrappableConfig<ThermodynamicsAndFirePropagationConfig> );
	static_assert( BootstrappableConfig<ElectromechanicsAndCircuitPhysicsConfig> );
	static_assert( BootstrappableConfig<InteractiveBioAndSlicingPhysicsConfig> );
	static_assert( BootstrappableConfig<NonEuclideanAndMultiFramePhysicsConfig> );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	ConfigRegistry reg( root );

	auto rThermo = loadConfig<ThermodynamicsAndFirePropagationConfig>( reg );
	auto rElectro = loadConfig<ElectromechanicsAndCircuitPhysicsConfig>( reg );
	auto rBio = loadConfig<InteractiveBioAndSlicingPhysicsConfig>( reg );
	auto rNonEuc = loadConfig<NonEuclideanAndMultiFramePhysicsConfig>( reg );

	CHECK( static_cast<bool>( rThermo ) );
	CHECK( static_cast<bool>( rElectro ) );
	CHECK( static_cast<bool>( rBio ) );
	CHECK( static_cast<bool>( rNonEuc ) );
	if ( !rThermo || !rElectro || !rBio || !rNonEuc ) {
		return;
	}

	outCfgs.thermo = rThermo.value();
	outCfgs.electro = rElectro.value();
	outCfgs.bio = rBio.value();
	outCfgs.nonEuclid = rNonEuc.value();

	CHECK( outCfgs.thermo.isValid() && outCfgs.thermo.enabled );
	CHECK( outCfgs.electro.isValid() && outCfgs.electro.enabled );
	CHECK( outCfgs.bio.isValid() && outCfgs.bio.enabled );
	CHECK( outCfgs.nonEuclid.isValid() && outCfgs.nonEuclid.enabled );

	// Programmatic override check.
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson( "Physics/FrontierNext/ThermodynamicsAndFirePropagation",
									 R"({ "grid_dim_x": 24, "backdraft_rate_multiplier": 12.5 })" );
		auto res = loadConfig<ThermodynamicsAndFirePropagationConfig>( ovReg );
		CHECK( static_cast<bool>( res ) );
		if ( res ) {
			CHECK( res.value().gridDimX == 24u );
			CHECK_NEAR( res.value().backdraftRateMultiplier, 12.5f, 1.0e-5f );
		}
	}

	// Negative controls: unknown key & invalid physical ordering fail loudly.
	{
		ConfigRegistry badReg( root );
		badReg.setEngineOverrideJson( "Physics/FrontierNext/ElectromechanicsAndCircuitPhysics",
									  R"({ "unknown_bogus_field": 42 })" );
		auto badRes = loadConfig<ElectromechanicsAndCircuitPhysicsConfig>( badReg );
		CHECK( !static_cast<bool>( badRes ) );
		if ( !badRes ) {
			CHECK( badRes.error().code == ConfigErrorCode::UnknownKey );
		}
	}
	{
		ConfigRegistry badReg2( root );
		badReg2.setEngineOverrideJson( "Physics/FrontierNext/ThermodynamicsAndFirePropagation",
									   R"({ "min_oxygen_smolder_frac": 0.14, "min_oxygen_flaming_frac": 0.12 })" );
		auto badRes2 = loadConfig<ThermodynamicsAndFirePropagationConfig>( badReg2 );
		CHECK( !static_cast<bool>( badRes2 ) );
		if ( !badRes2 ) {
			CHECK( badRes2.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Disabled path allocates zero grid cells.
	{
		ThermodynamicsAndFirePropagationConfig disCfg = outCfgs.thermo;
		disCfg.enabled = false;
		ThermodynamicsFireSolver disSolver( disCfg );
		CHECK( !disSolver.isEnabled() );
		CHECK( disSolver.cells().empty() );
	}

	std::printf( "[PASS] Suite 0: ABI static_asserts, 4 JSON configs, overrides, negative controls & disabled path\n" );
}

// ============================================================================
// SUITE 1: Thermodynamics & Fire Propagation
//   - Sealed burning room O2 depletion -> smoldering -> vent open backdraft spike
//   - Buoyant thermal plume upward impulse & thermal rise
//   - Water, Foam & CO2 fire suppression
//   - Ice -> Meltwater -> Steam latent-heat phase transitions & steam pressure
//   - Structural steel thermal yield-strength softening at 650 C (EN 1993-1-2)
// ============================================================================
void suite1ThermodynamicsBackdraftPhaseAndSuppression( const ThermodynamicsAndFirePropagationConfig& baseCfg ) {
	// 1A. Sealed room O2 depletion -> hot smoldering -> sudden vent-open explosive backdraft!
	{
		ThermodynamicsAndFirePropagationConfig cfg = baseCfg;
		cfg.gridDimX = 6u;
		cfg.gridDimY = 6u;
		cfg.gridDimZ = 6u;
		cfg.gridDxM = 0.5f;

		ThermodynamicsFireSolver room( cfg );
		room.setSolidWallShell();
		room.setSealedDomain( true );

		// Seed burning wood fuel bed across the floor of the sealed compartment.
		for ( uint32_t y = 1u; y <= 4u; ++y ) {
			for ( uint32_t x = 1u; x <= 4u; ++x ) {
				room.seedFuelBed( x, y, 1u, 1.8f, 1050.0f, 0.08f, kThermoMatWood );
			}
		}

		const float initialMeanO2 = room.summarize().meanInteriorOxygenFrac01;
		CHECK_NEAR( initialMeanO2, 0.21f, 1.0e-4f );

		// Burn sealed until O2 depletes into hot oxygen-starved smoldering.
		for ( uint32_t s = 0u; s < 140u; ++s ) {
			room.step( 0.05f );
		}
		const ThermoGridSummary smolder = room.summarize();
		CHECK( smolder.meanInteriorOxygenFrac01 < cfg.minOxygenFlamingFrac );
		CHECK( smolder.minOxygenFrac01 < 0.11f );
		CHECK( smolder.maxTempK > 620.0f );
		CHECK( smolder.totalFuelGasKg > 0.20f );

		// Verify buoyant thermal plume produces upward impulse & acceleration inside the hot room.
		const ThermoPlumeImpulseSample plume =
			room.sampleBuoyantPlumeImpulse( simd_make_float3( 1.25f, 1.25f, 1.25f ), 0.05f, 0.5f, 1.0f );
		CHECK( plume.buoyancyAccelZ > 2.0f );
		CHECK( plume.impulseZ > 0.0f );

		// Sudden door / vent breach on wall x == 0 admits fresh ambient O2!
		room.setVentOpen( 0u, 2u, 1u, true );
		room.setVentOpen( 0u, 3u, 1u, true );
		room.setVentOpen( 0u, 2u, 2u, true );
		room.setVentOpen( 0u, 3u, 2u, true );

		float peakBackdraftHeatW = 0.0f;
		float peakBackdraftPressPa = 0.0f;
		float peakBackdraftTempK = 0.0f;
		for ( uint32_t s = 0u; s < 45u; ++s ) {
			room.step( 0.05f );
			const ThermoGridSummary cur = room.summarize();
			peakBackdraftHeatW = std::max( peakBackdraftHeatW, cur.totalHeatReleaseW );
			peakBackdraftPressPa = std::max( peakBackdraftPressPa, cur.peakOverpressurePa );
			peakBackdraftTempK = std::max( peakBackdraftTempK, cur.maxTempK );
		}

		CHECK( peakBackdraftHeatW > std::max( 50000.0f, smolder.totalHeatReleaseW * 3.0f ) );
		CHECK( peakBackdraftPressPa > smolder.peakOverpressurePa + 2000.0f );
		CHECK( peakBackdraftTempK > smolder.maxTempK + 25.0f );

		std::printf( "[PASS] Suite 1A: Sealed O2=%.3f (<0.12) smolder HRR=%.0fW P=%.0fPa -> Backdraft HRR=%.0fW P=%.0fPa\n",
					 smolder.meanInteriorOxygenFrac01, smolder.totalHeatReleaseW, smolder.peakOverpressurePa,
					 peakBackdraftHeatW, peakBackdraftPressPa );
	}

	// 1B. Active Suppression: Water, Foam & CO2 extinguish active flaming combustion.
	{
		ThermodynamicsAndFirePropagationConfig cfg = baseCfg;
		cfg.gridDimX = 5u;
		cfg.gridDimY = 5u;
		cfg.gridDimZ = 5u;
		cfg.gridDxM = 0.5f;

		auto makeActiveFire = [&]() {
			ThermodynamicsFireSolver s( cfg );
			s.seedFuelBed( 2u, 2u, 2u, 1.0f, 1100.0f, 0.08f, kThermoMatWood );
			s.step( 0.02f );
			CHECK( s.cellAt( 2u, 2u, 2u ).heatReleaseRateW > 10000.0f );
			return s;
		};

		// Water suppression: cools + flashes to steam + extinguishes fire!
		{
			ThermodynamicsFireSolver s = makeActiveFire();
			s.applySuppression( 2u, 2u, 2u, 1u, kThermoSuppressWater, 0.85f );
			for ( uint32_t k = 0u; k < 5u; ++k ) {
				s.step( 0.02f );
			}
			const ThermoVoxelCell& c = s.cellAt( 2u, 2u, 2u );
			CHECK( c.temperatureK < cfg.ignitionTempK );
			CHECK( c.heatReleaseRateW < 1.0f );
			CHECK( s.summarize().totalSteamKg > 0.0f || c.waterMassKg > 0.0f );
		}

		// CO2 suppression: displaces oxygen below flaming limit & extinguishes immediately!
		{
			ThermodynamicsFireSolver s = makeActiveFire();
			s.applySuppression( 2u, 2u, 2u, 1u, kThermoSuppressCo2, 0.80f );
			s.step( 0.02f );
			const ThermoVoxelCell& c = s.cellAt( 2u, 2u, 2u );
			CHECK( c.oxygenFrac01 < cfg.minOxygenFlamingFrac );
			CHECK( c.heatReleaseRateW < 1.0f );
		}

		// Foam suppression: vapor barrier cuts O2 access & extinguishes flaming!
		{
			ThermodynamicsFireSolver s = makeActiveFire();
			s.applySuppression( 2u, 2u, 2u, 1u, kThermoSuppressFoam, 0.95f );
			s.step( 0.02f );
			const ThermoVoxelCell& c = s.cellAt( 2u, 2u, 2u );
			CHECK( c.foamBlanket01 > 0.80f );
			CHECK( c.heatReleaseRateW < 1.0f );
		}
	}

	// 1C. Phase Transitions (Ice -> Meltwater -> Steam + Steam Pressure) & Steel Softening at 650 C.
	{
		ThermodynamicsAndFirePropagationConfig cfg = baseCfg;
		cfg.gridDimX = 4u;
		cfg.gridDimY = 4u;
		cfg.gridDimZ = 4u;
		cfg.gridDxM = 0.5f;

		ThermodynamicsFireSolver phaseSim( cfg );
		phaseSim.setSealedDomain( true );
		phaseSim.seedIceBlock( 1u, 1u, 1u, 0.25f, 268.0f );
		phaseSim.step( 0.02f );
		CHECK( phaseSim.cellAt( 1u, 1u, 1u ).iceMassKg > 0.20f );

		// Heat well past 273.15 K -> melts into liquid meltwater!
		phaseSim.cellAt( 1u, 1u, 1u ).temperatureK = 360.0f;
		for ( uint32_t k = 0u; k < 5u; ++k ) {
			phaseSim.cellAt( 1u, 1u, 1u ).temperatureK = 365.0f;
			phaseSim.step( 0.02f );
		}
		CHECK( phaseSim.cellAt( 1u, 1u, 1u ).waterMassKg > 0.05f );
		CHECK( phaseSim.cellAt( 1u, 1u, 1u ).iceMassKg < 0.20f );

		// Heat past 373.15 K -> boils into steam & builds steam expansion pressure!
		for ( uint32_t k = 0u; k < 10u; ++k ) {
			phaseSim.cellAt( 1u, 1u, 1u ).temperatureK = 520.0f;
			phaseSim.step( 0.02f );
		}
		const ThermoGridSummary ps = phaseSim.summarize();
		CHECK( ps.totalSteamKg > 0.01f );
		CHECK( ps.peakOverpressurePa > 500.0f );
		// H2O mass conservation inside sealed domain (ice + water + steam == 0.25 kg).
		CHECK_NEAR( ps.totalIceKg + ps.totalWaterKg + ps.totalSteamKg, 0.25f, 1.0e-3f );

		// Structural steel thermal yield softening: EN 1993-1-2 retention curve at 20 C, 500 C, 650 C.
		const float y20 = thermo_detail::thermoYieldStrengthRetention( kThermoMatSteel, 293.15f );
		const float y500 = thermo_detail::thermoYieldStrengthRetention( kThermoMatSteel, 773.15f );
		const float y650 = thermo_detail::thermoYieldStrengthRetention( kThermoMatSteel, 923.15f );
		CHECK_NEAR( y20, 1.0f, 1.0e-5f );
		CHECK_NEAR( y500, 0.78f, 1.0e-4f );
		CHECK_NEAR( y650, 0.35f, 1.0e-4f );
		CHECK( y650 < 0.40f && y650 < y500 && y500 < y20 );

		// Verify live voxel solver writes structural steel yield softening cleanly.
		phaseSim.seedStructuralSteelBeam( 2u, 2u, 2u, 923.15f );
		for ( uint32_t x = 0u; x < 4u; ++x ) {
			for ( uint32_t y = 0u; y < 4u; ++y ) {
				for ( uint32_t z = 0u; z < 4u; ++z ) {
					phaseSim.cellAt( x, y, z ).temperatureK = 923.15f;
				}
			}
		}
		phaseSim.step( 0.02f );
		CHECK( phaseSim.cellAt( 2u, 2u, 2u ).yieldRetention01 < 0.40f );
	}

	std::printf( "[PASS] Suite 1: Thermodynamics, Backdraft, Water/Foam/CO2 Suppression, Phase Transitions & Steel Softening\n" );
}

// ============================================================================
// SUITE 2: Electromechanics & Circuit Physics
//   - Ferromagnetic dipole attraction & Curie cutoff + Lenz eddy-current braking
//   - Dielectric breakdown & wet saline SurfaceLiquidField puddle arc routing
//   - Hydraulic, multi-stage gear, clutch, ratchet, pulley transmissions
//   - Coupled power-grid load / voltage-sag brownout solver
// ============================================================================
void suite2ElectromechanicsArcsTransmissionsAndGrid( const ElectromechanicsAndCircuitPhysicsConfig& cfg ) {
	// 2A. Ferromagnetic Dipole Attraction & Lenz Eddy-Current Braking.
	{
		ElectromechanicsCircuitSolver em( cfg );

		// Dipole-dipole analytical sign check: aligned head-to-tail (+Z) attracts (-Z on B).
		const simd_float3 fAttract = em_detail::computeDipoleDipoleForceN(
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 50.0f ),
			simd_make_float3( 0.0f, 0.0f, 0.25f ), simd_make_float3( 0.0f, 0.0f, 50.0f ), 0.02f );
		CHECK( fAttract.z < -0.1f );

		// Side-by-side parallel dipoles repel (+X on B).
		const simd_float3 fRepel = em_detail::computeDipoleDipoleForceN(
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 50.0f ),
			simd_make_float3( 0.25f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 50.0f ), 0.02f );
		CHECK( fRepel.x > 0.05f );

		// Moving conductive aluminum plate inside uniform 0.4 T field experiences exact Lenz eddy braking.
		em.setAmbientMagneticFieldT( simd_make_float3( 0.0f, 0.0f, 0.4f ) );
		EmMagneticBody plate{};
		plate.posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		plate.velMps = simd_make_float3( 10.0f, 0.0f, 0.0f );
		plate.massKg = 2.0f;
		plate.volumeM3 = 0.0005f;
		plate.conductivitySm = 1.0e5f; // Effective eddy conductivity
		plate.flags = kEmMagActive | kEmMagEddyConductor;
		const uint32_t plateId = em.addMagneticBody( plate );

		// Exact formula check: F_eddy = -sigma * B^2 * V * v = -(1e5 * 0.16 * 5e-4 * 10) = -80 N.
		const simd_float3 fEddyExpected = em_detail::computeLenzEddyBrakingForceN(
			plate.velMps, simd_make_float3( 0.0f, 0.0f, 0.4f ), plate.conductivitySm, plate.volumeM3, 1.0f );
		CHECK_NEAR( fEddyExpected.x, -80.0f, 1.0e-3f );

		const float tempBefore = em.magneticBody( plateId ).temperatureK;
		for ( uint32_t s = 0u; s < 25u; ++s ) {
			em.stepMagneticBodies( 0.01f );
		}
		// Analytical exponential decay: gamma = sigma*B^2*V = 8.0 kg/s, v(0.25) = 10 * exp(-8/2 * 0.25) = 10*e^-1.
		const float expectedVel = 10.0f * std::exp( -1.0f );
		CHECK_NEAR( em.magneticBody( plateId ).velMps.x, expectedVel, 1.0e-3f );
		CHECK( em.magneticBody( plateId ).velMps.x > 0.0f ); // Zero overshoot/reversal
		CHECK( em.magneticBody( plateId ).temperatureK > tempBefore );
		CHECK( em.magneticBody( plateId ).eddyPowerW > 0.0f );

		// Curie temperature check: iron heated above 1043 K loses ferromagnetism completely.
		CHECK( em_detail::curieRetention01( 293.15f, 1043.0f ) > 0.90f );
		CHECK_NEAR( em_detail::curieRetention01( 1050.0f, 1043.0f ), 0.0f, 1.0e-6f );
	}

	// 2B. Dielectric Breakdown & Wet Saline SurfaceLiquidField Puddle Arc Routing!
	{
		// First check below-breakdown dry air does NOT falsely arc.
		{
			ElectromechanicsCircuitSolver dryEm( cfg );
			EmArcNode src{};
			src.posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
			src.potentialV = 150000.0f; // 150 kV over 1.0 m dry air (needs 3 MV) -> no breakdown!
			src.flags = kEmNodeActive | kEmNodeSource;
			EmArcNode gnd{};
			gnd.posM = simd_make_float3( 1.0f, 0.0f, 0.0f );
			gnd.potentialV = 0.0f;
			gnd.flags = kEmNodeActive | kEmNodeGround;
			(void)dryEm.addArcNode( src );
			(void)dryEm.addArcNode( gnd );
			const EmArcRoutingResult dryRes = dryEm.solveDielectricArcs( 0.01f );
			CHECK( !dryRes.breakdownOccurred );
			CHECK( dryRes.segmentCount == 0u );
		}

		// Now place high-voltage source & ground with a shorter direct dry-air path (1.0 m)
		// vs a longer detour through a wet saline SurfaceLiquidField puddle + conductive armor!
		ElectromechanicsCircuitSolver wetEm( cfg );
		EmArcNode src{};
		src.posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		src.potentialV = 4.0e6f; // High enough to break down dry air TOO, proving Dijkstra prefers saline!
		src.flags = kEmNodeActive | kEmNodeSource;

		EmArcNode gnd{};
		gnd.posM = simd_make_float3( 1.0f, 0.0f, 0.0f );
		gnd.potentialV = 0.0f;
		gnd.flags = kEmNodeActive | kEmNodeGround;

		// Build a genuine SurfaceLiquidSample representing a standing saltwater brine puddle.
		engine::core::fields::SurfaceLiquidSample brineSample{};
		brineSample.filmThicknessMm = 4.5f;
		brineSample.primarySpeciesId = engine::core::fields::kLiquidSpeciesSaltBrine;
		brineSample.surfaceFlags = engine::core::fields::kSurfFlagStandingPuddle;

		EmArcNode puddleA{};
		puddleA.posM = simd_make_float3( 0.35f, 0.45f, 0.0f );
		puddleA.flags = kEmNodeActive;
		applySurfaceLiquidSampleToNode( puddleA, brineSample );

		EmArcNode armorNode{};
		armorNode.posM = simd_make_float3( 0.70f, 0.45f, 0.0f );
		armorNode.mediumKind = kEmMediumConductiveArmor;
		armorNode.flags = kEmNodeActive | kEmNodeArmor;
		applySurfaceLiquidSampleToNode( armorNode, brineSample );

		(void)wetEm.addArcNode( src );
		(void)wetEm.addArcNode( gnd );
		const uint32_t puddleIdx = wetEm.addArcNode( puddleA );
		const uint32_t armorIdx = wetEm.addArcNode( armorNode );

		const float tempBeforePuddle = wetEm.arcNode( puddleIdx ).temperatureK;
		const EmArcRoutingResult arcRes = wetEm.solveDielectricArcs( 0.01f );
		CHECK( arcRes.breakdownOccurred );
		CHECK( arcRes.routedThroughSalinePuddle );
		CHECK( arcRes.routedThroughArmor );
		CHECK( arcRes.segmentCount == 3u ); // src -> puddle -> armor -> gnd (NOT direct 1-segment dry air!)
		CHECK( arcRes.totalCurrentA > 100.0f );
		CHECK( arcRes.totalOhmicPowerW > 1000.0f );
		CHECK( wetEm.arcNode( puddleIdx ).temperatureK > tempBeforePuddle );
		CHECK( wetEm.arcNode( armorIdx ).lastCurrentA > 100.0f );
	}

	// 2C. Coupled Mechanical & Fluid Transmissions + Power-Grid Voltage Sag.
	{
		// Hydraulic Pascal pair: 4x piston area amplifies force by 4 * eta.
		const EmHydraulicPairResult hyd = evaluateHydraulicCoupledPair( 0.002f, 0.008f, 500.0f, 0.10f, 0.95f );
		CHECK_NEAR( hyd.fluidPressurePa, 250000.0f, 1.0f );
		CHECK_NEAR( hyd.slaveForceN, 1900.0f, 1.0e-2f );
		CHECK_NEAR( hyd.slaveDisplacementM, 0.025f, 1.0e-5f );

		// Hydraulic cylinder bulk-modulus pressurization step.
		EmFluidCylinder cyl{};
		cyl.pistonAreaM2 = 0.005f;
		cyl.positionM = 0.05f;
		const float pBefore = cyl.pressurePa;
		stepFluidCylinder( cyl, 0.0002f, 500.0f, 5.0f, 0.01f, 8u );
		CHECK( cyl.pressurePa > pBefore );
		CHECK( cyl.lastOutputForceN > 0.0f );

		// Multi-stage gear train: backlash deadzone -> zero torque; engaged -> exact torque multiplication!
		std::array<EmGearStage, 2> gears{};
		gears[0].inputTeeth = 20u;
		gears[0].outputTeeth = 60u; // 3:1
		gears[0].efficiency = 0.95f;
		gears[0].backlashRad = 0.04f;
		gears[1].inputTeeth = 15u;
		gears[1].outputTeeth = 45u; // 3:1 (total 9:1)
		gears[1].efficiency = 0.95f;
		gears[1].backlashRad = 0.04f;

		// Tiny step stays strictly inside backlash deadzone -> 0 transmitted torque.
		const EmGearTrainResult deadRes = evaluateGearTrain( gears, 10.0f, 1.0f, 0.005f );
		CHECK( deadRes.anyInDeadzone );
		CHECK_NEAR( deadRes.outputTorqueNm, 0.0f, 1.0e-5f );

		// Larger rotation clears deadzone on both stages -> exact 9 * 0.95^2 * 10 = 81.225 Nm!
		const EmGearTrainResult engRes = evaluateGearTrain( gears, 10.0f, 18.0f, 0.05f );
		CHECK( !engRes.anyInDeadzone );
		CHECK_NEAR( engRes.totalRatio, 9.0f, 1.0e-5f );
		CHECK_NEAR( engRes.outputTorqueNm, 81.225f, 1.0e-3f );
		CHECK_NEAR( engRes.outputOmegaRadPerS, 2.0f, 1.0e-4f );

		// Frictional clutch: slips and heats while matching speed, then locks cleanly!
		EmFrictionClutch clutch{};
		clutch.engagement01 = 1.0f;
		clutch.omegaInRadPerS = 20.0f;
		clutch.omegaOutRadPerS = 0.0f;
		const float clutchTemp0 = clutch.temperatureK;
		for ( uint32_t s = 0u; s < 30u; ++s ) {
			stepFrictionClutch( clutch, 50.0f, 10.0f, 0.01f );
		}
		CHECK( clutch.locked );
		CHECK_NEAR( clutch.omegaOutRadPerS, 20.0f, 0.1f );
		CHECK( clutch.temperatureK > clutchTemp0 );

		// One-way ratchet: freewheels forward (+), locks rigidly in reverse (-).
		EmRatchet ratchet{};
		float rOmega = 0.0f;
		stepRatchet( ratchet, +25.0f, 0.5f, rOmega, 0.05f );
		CHECK( !ratchet.locked && rOmega > 0.0f );
		rOmega = 0.0f;
		stepRatchet( ratchet, -40.0f, 0.5f, rOmega, 0.05f );
		CHECK( ratchet.locked && rOmega == 0.0f );
		CHECK_NEAR( ratchet.reactionTorqueNm, 40.0f, 1.0e-4f );

		// 4-fall pulley block AMA check.
		const EmPulleyResult pul = evaluatePulleyBlock( EmPulleyBlock{ 4u, 0.96f }, 1000.0f, 2.0f );
		CHECK( pul.actualMechanicalAdvantage > 3.7f && pul.actualMechanicalAdvantage < 4.0f );
		CHECK( pul.requiredPullForceN < 270.0f );
		CHECK_NEAR( pul.requiredPullDistanceM, 8.0f, 1.0e-4f );

		// Power-grid voltage sag & brownout flicker output (busVoltageNorm).
		ElectromechanicsCircuitSolver grid( cfg );
		const uint32_t lightLoad = grid.addGridLoad( EmGridLoad{ 48.0f, 0.0f, true } );
		(void)lightLoad;
		const EmPowerGridState lightState = grid.solvePowerGrid();
		CHECK( lightState.busVoltageNorm > 0.95f );
		CHECK( !lightState.brownoutActive );

		// Energize heavy 20 kW industrial winch / electromagnet load -> triggers voltage sag brownout!
		(void)grid.addGridLoad( EmGridLoad{ 0.0f, 20000.0f, true } );
		const EmPowerGridState sagState = grid.solvePowerGrid();
		CHECK( sagState.busVoltageNorm < cfg.defaultBrownoutThresholdNorm );
		CHECK( sagState.brownoutActive );
		CHECK( !sagState.breakerTripped );
		// Verify exact Thevenin identity: V_bus + I_bus * R_src == V_nom!
		CHECK_NEAR( sagState.busVoltageV + sagState.totalCurrentA * sagState.sourceImpedanceOhm,
					sagState.nominalVoltageV, 1.0e-2f );
	}

	std::printf( "[PASS] Suite 2: Dipoles/Eddy Braking, Saline Puddle Arc Routing, Transmissions & Grid Voltage Sag\n" );
}

// ============================================================================
// SUITE 3: Interactive Bio & Slicing Physics
//   - 5-finger tendon grasp achieving positive force-closure on hilt & ledge
//   - Blade edge alignment cutting cleanly vs flat slap vs sloped armor deflection
//   - Live steel-on-steel parry bind / slide / leverage advantage
// ============================================================================
void suite3TendonGraspAndBladeMechanics( const InteractiveBioAndSlicingPhysicsConfig& cfg ) {
	TendonGraspSolver graspSolver( cfg );

	// 3A. Cylinder Hilt Grasp (wrapping sword hilt across palm with gravity load).
	{
		GraspTargetDesc hilt{};
		hilt.kind = kGraspTargetCylinder;
		hilt.centerM = simd_make_float3( 0.0f, 0.030f, 0.045f );
		hilt.primaryAxis = simd_make_float3( 1.0f, 0.0f, 0.0f );
		hilt.radiusM = 0.022f;
		hilt.halfLengthM = 0.12f;
		hilt.frictionMu = 0.78f;

		HandGraspPoseInput hand{};
		hand.palmCenterM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		hand.palmNormalUnit = simd_make_float3( 0.0f, 1.0f, 0.0f );
		hand.palmForwardUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );
		hand.palmThumbUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );
		hand.externalForceN = simd_make_float3( 0.0f, 0.0f, -14.0f ); // 1.4 kg weapon weight
		hand.gripEffort01 = 0.80f;

		const GraspSolveResult hiltRes = graspSolver.solve( hand, hilt );
		CHECK( hiltRes.forceClosureAchieved );
		CHECK( hiltRes.forceClosureMarginN > 1.0f );
		CHECK( hiltRes.activeContactCount >= 4u );
		CHECK( hiltRes.maxPenetrationM < 0.002f ); // Conforms cleanly without clipping!
		CHECK( hiltRes.dualSenseTriggerResistance01 > 0.2f && hiltRes.dualSenseTriggerResistance01 <= 1.0f );
		for ( const auto& f : hiltRes.fingers ) {
			CHECK( f.tendonTensionN >= 0.0f && f.tendonTensionN <= f.maxTendonTensionN + 1.0e-3f );
		}

		// Negative control: frictionless slippery hilt under heavy pull fails force-closure!
		GraspTargetDesc slippery = hilt;
		slippery.frictionMu = 0.0f;
		HandGraspPoseInput heavyPull = hand;
		heavyPull.externalForceN = simd_make_float3( 500.0f, 0.0f, 0.0f ); // Axial pull along frictionless cylinder
		const GraspSolveResult slipRes = graspSolver.solve( heavyPull, slippery );
		CHECK( !slipRes.forceClosureAchieved );
	}

	// 3B. Climbable Ledge Grasp (fingers curled over lip + palm/thumb on front wall).
	{
		GraspTargetDesc ledge{};
		ledge.kind = kGraspTargetLedge;
		ledge.centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		ledge.primaryAxis = simd_make_float3( 0.0f, 0.0f, 1.0f );   // Top normal (+Z)
		ledge.secondaryAxis = simd_make_float3( 0.0f, 1.0f, 0.0f ); // Front face normal (+Y)
		ledge.halfExtentsM = simd_make_float3( 0.30f, 0.20f, 0.20f );
		ledge.radiusM = 0.012f; // Rounded masonry lip
		ledge.halfLengthM = 0.30f;
		ledge.frictionMu = 0.80f;

		HandGraspPoseInput climbHand{};
		climbHand.palmCenterM = simd_make_float3( 0.0f, 0.024f, -0.062f );
		climbHand.palmNormalUnit = simd_make_float3( 0.0f, -1.0f, 0.0f );  // Facing wall (-Y)
		climbHand.palmForwardUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );  // Reaching up (+Z)
		climbHand.palmThumbUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );
		// Climber pulls downward on ledge top (object feels +60 N upward reaction so hand exerts -60 N downward).
		climbHand.externalForceN = simd_make_float3( 0.0f, 0.0f, 60.0f );
		climbHand.gripEffort01 = 0.85f;

		const GraspSolveResult ledgeRes = graspSolver.solve( climbHand, ledge );
		CHECK( ledgeRes.forceClosureAchieved );
		CHECK( ledgeRes.forceClosureMarginN > 0.5f );
		CHECK( ledgeRes.activeContactCount >= 4u );
		CHECK( ledgeRes.maxPenetrationM < 0.002f );
		CHECK( ledgeRes.dualSenseTriggerResistance01 > 0.25f );
	}

	// 3C. Blade-Edge Alignment, Anisotropic Cutting Drag, Armor Deflection & Parry Binding!
	{
		BladeContactMechanics bladeMech( cfg );
		BladePhysicsDesc sword{};
		sword.massKg = 1.2f;
		sword.sharpness01 = 0.95f;
		sword.hardnessHv = 600.0f;

		CutTargetMaterialDesc softTarget{};
		softTarget.surfaceNormalUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );
		softTarget.fractureToughnessJPerM2 = 1600.0f;
		softTarget.yieldStrengthPa = 1.5e6f;
		softTarget.hardnessHv = 35.0f;
		softTarget.thicknessM = 0.16f;
		softTarget.isArmor = false;

		// Well-aligned sharp draw-cut slices cleanly through target!
		const BladeCutResult cleanCut = bladeMech.evaluateCutOrDeflect(
			sword, simd_make_float3( 0.0f, 4.0f, -15.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
			simd_make_float3( 0.0f, 0.0f, -1.0f ), softTarget );
		CHECK( cleanCut.outcome == kBladeOutcomeCleanCut );
		CHECK( cleanCut.edgeAlignmentAngleRad < 0.05f );
		CHECK( cleanCut.cutDepthM >= 0.12f );

		// Same velocity rolled flat (~80 deg misaligned) produces blunt flat slap with 0 cut depth!
		const BladeCutResult flatSlap = bladeMech.evaluateCutOrDeflect(
			sword, simd_make_float3( 0.0f, 4.0f, -15.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ),
			simd_make_float3( 0.985f, 0.0f, -0.173f ), softTarget );
		CHECK( flatSlap.outcome == kBladeOutcomeFlatSlap );
		CHECK_NEAR( flatSlap.cutDepthM, 0.0f, 1.0e-6f );
		CHECK( simd_length( flatSlap.twistTorqueNm ) > 1.0f );

		// Misaligned / shallow strike against sloped hardened plate armor deflects cleanly!
		CutTargetMaterialDesc plateArmor{};
		plateArmor.surfaceNormalUnit = simd_normalize( simd_make_float3( 0.0f, -0.82f, 0.57f ) );
		plateArmor.fractureToughnessJPerM2 = 45000.0f;
		plateArmor.yieldStrengthPa = 7.0e8f;
		plateArmor.hardnessHv = 660.0f;
		plateArmor.thicknessM = 0.004f;
		plateArmor.frictionMu = 0.22f;
		plateArmor.isArmor = true;

		const BladeCutResult armorDeflect = bladeMech.evaluateCutOrDeflect(
			sword, simd_make_float3( 0.0f, 0.0f, -14.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
			simd_normalize( simd_make_float3( 0.0f, 0.55f, -0.835f ) ), plateArmor );
		CHECK( armorDeflect.outcome == kBladeOutcomeGlancingDeflect );
		CHECK_NEAR( armorDeflect.cutDepthM, 0.0f, 1.0e-6f );
		CHECK( simd_length( armorDeflect.deflectNormalImpulseNs ) > 1.0f );
		CHECK( armorDeflect.sparkIntensity01 > 0.05f );

		// Steel-on-steel parry bind: defender catches attacker's foible (0.85) on defender's forte (0.20)!
		BladeMotionState defender{};
		defender.hiltPosM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		defender.tipPosM = simd_make_float3( 0.0f, 0.85f, 0.0f );
		defender.edgeDirUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );
		defender.linearVelMps = simd_make_float3( 0.0f, 0.0f, 0.15f );
		defender.pressForceN = 90.0f;
		defender.desc = sword;

		BladeMotionState attacker{};
		attacker.hiltPosM = simd_make_float3( -0.72f, 0.17f, 0.01f );
		attacker.tipPosM = simd_make_float3( 0.13f, 0.17f, 0.01f );
		attacker.edgeDirUnit = simd_make_float3( 0.0f, -1.0f, 0.0f );
		attacker.linearVelMps = simd_make_float3( 0.15f, 0.0f, -1.2f );
		attacker.pressForceN = 70.0f;
		attacker.desc = sword;

		const BladeBindResult bindLock = bladeMech.solveBladeOnBladeBind( defender, attacker, 0.016f );
		CHECK( bindLock.regime == kBladeBindLocked );
		CHECK( bindLock.leverageRatioAOverB > 2.5f ); // Strong forte dominates weak foible!
		// Exact Newton's 3rd Law: J_A + J_B == 0!
		CHECK( simd_length( bindLock.linearImpulseOnANs + bindLock.linearImpulseOnBNs ) < 1.0e-5f );

		// High tangential velocity transitions bind cleanly into steel-on-steel sliding!
		attacker.linearVelMps = simd_make_float3( 6.5f, 4.0f, -0.6f );
		const BladeBindResult bindSlide = bladeMech.solveBladeOnBladeBind( defender, attacker, 0.016f );
		CHECK( bindSlide.regime == kBladeBindSliding );
		CHECK( bindSlide.tangentialSlideSpeedMps > 5.0f );
		CHECK( simd_length( bindSlide.linearImpulseOnANs + bindSlide.linearImpulseOnBNs ) < 1.0e-5f );
	}

	std::printf( "[PASS] Suite 3: 5-Finger Tendon Force-Closure (Hilt & Ledge), Blade Cutting/Deflection & Steel Bind\n" );
}

// ============================================================================
// SUITE 4: Non-Euclidean & Multi-Frame Physics
//   - Spherical planetary circular orbit conservation
//   - Rotating station exact Coriolis + centrifugal deflection (< 1e-4)
//   - Zero-G magnetic-boot lock onto inverted hull & release checks
//   - Split-collider portal transfer conserving energy & momentum (< 1e-4)
//   - Smooth local time-dilation bubble slowing & restoring projectile cleanly
// ============================================================================
void suite4NonEuclideanGravityPortalsAndTimeDilation( const NonEuclideanAndMultiFramePhysicsConfig& cfg ) {
	// 4A. Spherical Planetary Gravity Circular Orbit Conservation.
	{
		NonEuclideanPhysicsWorld planetWorld( cfg );
		GravityFrameDesc planet{};
		planet.kind = kGravityFrameSphericalPlanet;
		planet.originM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		planet.muGravM3PerS2 = 1000.0f;
		planet.coreRadiusM = 2.0f;
		(void)planetWorld.addGravityFrame( planet );

		const float orbitR = 10.0f;
		const float vCirc = std::sqrt( planet.muGravM3PerS2 / orbitR ); // exact 10.0 m/s
		MultiFrameRigidBody sat{};
		sat.posM = simd_make_float3( orbitR, 0.0f, 0.0f );
		sat.properVelMps = simd_make_float3( 0.0f, vCirc, 0.0f );
		sat.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 1.0f, 1.0f, 1.0f );
		const uint32_t satId = planetWorld.addBody( sat );

		for ( uint32_t s = 0u; s < 200u; ++s ) {
			planetWorld.step( 0.01f );
		}
		const auto& endSat = planetWorld.body( satId );
		CHECK_NEAR( simd_length( endSat.posM ), orbitR, 1.0e-3f );
		CHECK_NEAR( simd_length( endSat.properVelMps ), vCirc, 1.0e-3f );
	}

	// 4B. Rotating Space Station Exact Coriolis + Centrifugal Deflection (< 1e-4 vs analytical!).
	{
		NonEuclideanPhysicsWorld ringWorld( cfg );
		const float omegaZ = 0.8f; // rad/s
		GravityFrameDesc ring{};
		ring.kind = kGravityFrameRotatingRing;
		ring.originM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		ring.angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, omegaZ );
		(void)ringWorld.addGravityFrame( ring );

		const simd_float3 r0 = simd_make_float3( 20.0f, 0.0f, 0.0f );
		const simd_float3 v0 = simd_make_float3( -6.0f, 0.0f, 0.0f ); // Fired radially inward

		// Verify exact instantaneous Coriolis + centrifugal acceleration at t = 0:
		// a_cent = (+omega^2 * R, 0, 0) = (+12.8, 0, 0)
		// a_cor  = -2*(0,0,0.8) x (-6,0,0) = (0, +9.6, 0)
		const simd_float3 a0 = evalGravityFrameAcceleration( ring, r0, v0 );
		CHECK_NEAR( a0.x, omegaZ * omegaZ * 20.0f, 1.0e-4f );
		CHECK_NEAR( a0.y, +2.0f * omegaZ * 6.0f, 1.0e-4f );
		CHECK_NEAR( a0.z, 0.0f, 1.0e-5f );

		MultiFrameRigidBody probe{};
		probe.posM = r0;
		probe.properVelMps = v0;
		probe.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 1.0f, 1.0f, 1.0f );
		const uint32_t probeId = ringWorld.addBody( probe );

		const float totalT = 1.0f;
		const uint32_t steps = 100u;
		for ( uint32_t s = 0u; s < steps; ++s ) {
			ringWorld.step( totalT / float( steps ) );
		}

		// Exact analytical trajectory in rotating frame:
		// Inertial velocity v_in = v0 + Omega x r0; r_in(t) = r0 + v_in * t; r_rot(t) = R_z(-Omega*t) * r_in(t).
		const simd_float3 vIn = v0 + simd_cross( ring.angularVelRadPerS, r0 );
		const simd_float3 rIn = r0 + vIn * totalT;
		const float ang = -omegaZ * totalT;
		const float c = std::cos( ang );
		const float sn = std::sin( ang );
		const simd_float3 rRotExact = simd_make_float3( c * rIn.x - sn * rIn.y, sn * rIn.x + c * rIn.y, rIn.z );

		const simd_float3 rSim = ringWorld.body( probeId ).posM;
		CHECK( rSim.y > 1.0f ); // Clear lateral Coriolis deflection!
		CHECK( simd_distance( rSim, rRotExact ) < 1.0e-4f );
	}

	// 4C. Zero-G Magnetic-Boot Surface Lock (Inverted Hull + Alignment + Detach).
	{
		MagBootHullSurface ceilingHull{};
		ceilingHull.pointOnSurfaceM = simd_make_float3( 0.0f, 0.0f, 5.0f );
		ceilingHull.outwardNormalUnit = simd_make_float3( 0.0f, 0.0f, -1.0f ); // Upside-down ceiling hull!
		ceilingHull.ferromagnetic = true;
		ceilingHull.frictionMu = 0.90f;

		const MagBootLockResult locked = evaluateMagBootLock(
			cfg, simd_make_float3( 0.0f, 0.0f, 4.73f ), simd_normalize( simd_make_float3( 0.3f, 0.0f, -0.95f ) ),
			simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.25f, ceilingHull, true, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		CHECK( locked.locked );
		CHECK( locked.holdingForceN.z > 500.0f ); // Pulls UP (+Z) against the inverted ceiling!
		CHECK( locked.maxTangentialTractionN > 400.0f );
		CHECK( simd_length( locked.alignTorqueNm ) > 1.0f );

		// Non-ferromagnetic composite hull refuses magnetic lock!
		MagBootHullSurface compositeHull = ceilingHull;
		compositeHull.ferromagnetic = false;
		const MagBootLockResult unlocked = evaluateMagBootLock(
			cfg, simd_make_float3( 0.0f, 0.0f, 4.73f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
			simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.25f, compositeHull, true, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		CHECK( !unlocked.locked );
	}

	// 4D. Split-Collider Portal Crossing Conserving Kinetic Energy & Momentum (< 1e-4)!
	{
		NonEuclideanPhysicsWorld portalWorld( cfg );

		PortalGateDesc gateA{};
		gateA.centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		gateA.normalUnit = simd_make_float3( 0.0f, 1.0f, 0.0f ); // Faces +Y
		gateA.upUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );
		gateA.halfWidthM = 1.5f;
		gateA.halfHeightM = 2.0f;

		// Exit portal translated to (25, 10, 4) and rotated arbitrarily (tilted normal in +X/+Z)!
		PortalGateDesc gateB{};
		gateB.centerM = simd_make_float3( 25.0f, 10.0f, 4.0f );
		gateB.normalUnit = simd_normalize( simd_make_float3( 0.8f, 0.0f, 0.6f ) );
		gateB.upUnit = simd_normalize( simd_make_float3( -0.6f, 0.0f, 0.8f ) );
		gateB.halfWidthM = 1.5f;
		gateB.halfHeightM = 2.0f;

		const uint32_t pairId = portalWorld.addPortalPair( gateA, gateB );
		const PortalPairTransform& pair = portalWorld.portalPair( pairId );
		// Verify exact proper SO(3) rotation (det == +1, R^T * R == I).
		CHECK_NEAR( simd_determinant( pair.rotAtoB ), 1.0f, 1.0e-5f );
		const simd_float3x3 eyeCheck = simd_mul( simd_transpose( pair.rotAtoB ), pair.rotAtoB );
		CHECK_NEAR( eyeCheck.columns[0].x, 1.0f, 1.0e-5f );
		CHECK_NEAR( eyeCheck.columns[1].y, 1.0f, 1.0e-5f );
		CHECK_NEAR( eyeCheck.columns[2].z, 1.0f, 1.0e-5f );

		// Spinning rigid body with anisotropic world inertia tensor entering Gate A!
		MultiFrameRigidBody body{};
		body.posM = simd_make_float3( 0.20f, 0.60f, 0.15f );
		body.properVelMps = simd_make_float3( 1.5f, -12.0f, 0.8f );
		body.angularVelRadPerS = simd_make_float3( 3.0f, -4.5f, 2.2f );
		body.massKg = 2.5f;
		body.colliderRadiusM = 0.35f;
		body.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 0.25f, 0.45f, 0.70f );
		const uint32_t bodyId = portalWorld.addBody( body );

		const float keBefore = ne_detail::computeBodyKineticEnergyJ( portalWorld.body( bodyId ) );
		const float linMomBefore = simd_length( portalWorld.body( bodyId ).massKg * portalWorld.body( bodyId ).properVelMps );
		const float angMomBefore = simd_length( ne_detail::computeBodyAngularMomentumNms( portalWorld.body( bodyId ) ) );

		bool observedStraddle = false;
		for ( uint32_t s = 0u; s < 12u; ++s ) {
			portalWorld.step( 0.01f );
			const auto& b = portalWorld.body( bodyId );
			if ( b.straddlingPortal && portalWorld.ghostClone( bodyId ).valid ) {
				observedStraddle = true;
			}
		}

		const auto& endBody = portalWorld.body( bodyId );
		CHECK( observedStraddle );
		CHECK( endBody.portalTransferCount == 1u );
		// Body must now be on Gate B's side moving outward along +gateB.normalUnit!
		CHECK( simd_distance( endBody.posM, gateB.centerM ) < 2.5f );
		CHECK( simd_dot( endBody.properVelMps, pair.gateB.normalUnit ) > 10.0f );

		const float keAfter = ne_detail::computeBodyKineticEnergyJ( endBody );
		const float linMomAfter = simd_length( endBody.massKg * endBody.properVelMps );
		const float angMomAfter = simd_length( ne_detail::computeBodyAngularMomentumNms( endBody ) );
		CHECK( relDiff( keBefore, keAfter ) < 1.0e-4f );
		CHECK( relDiff( linMomBefore, linMomAfter ) < 1.0e-4f );
		CHECK( relDiff( angMomBefore, angMomAfter ) < 1.0e-4f );

		// Articulated segment straddling Gate A splits cleanly conserving exact total length!
		const simd_float3 segStart = simd_make_float3( 0.0f, +0.40f, 0.0f );
		const simd_float3 segEnd = simd_make_float3( 0.0f, -0.60f, 0.0f );
		const SplitPortalSegmentResult segSplit = splitArticulatedSegmentAcrossPortal( segStart, segEnd, pair, true );
		CHECK( segSplit.splitAcrossPortal );
		const float totalSplitLen =
			simd_distance( segSplit.segAStartM, segSplit.segAEndM ) +
			simd_distance( segSplit.segBStartM, segSplit.segBEndM );
		CHECK_NEAR( totalSplitLen, 1.0f, 1.0e-5f );
	}

	// 4E. Local Time-Dilation Bubble Smoothly Slows & Restores Projectile Conserving Momentum!
	{
		NonEuclideanPhysicsWorld tdWorld( cfg );
		TimeDilationBubble slowBubble{};
		slowBubble.centerM = simd_make_float3( 10.0f, 0.0f, 0.0f );
		slowBubble.innerRadiusM = 2.0f;
		slowBubble.outerRadiusM = 5.0f;
		slowBubble.coreTimeScale = 0.20f;
		(void)tdWorld.addTimeDilationBubble( slowBubble );

		MultiFrameRigidBody proj{};
		proj.posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		proj.properVelMps = simd_make_float3( 20.0f, 0.0f, 0.0f );
		proj.massKg = 0.5f;
		proj.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 0.01f, 0.01f, 0.01f );
		const uint32_t projId = tdWorld.addBody( proj );

		float minWorldSpeedInside = 100.0f;
		float minTimeScaleSeen = 1.0f;
		for ( uint32_t s = 0u; s < 350u; ++s ) {
			tdWorld.step( 0.01f );
			const auto& p = tdWorld.body( projId );
			minWorldSpeedInside = std::min( minWorldSpeedInside, p.worldVelMps.x );
			minTimeScaleSeen = std::min( minTimeScaleSeen, p.localTimeScale );
			if ( p.posM.x > 16.0f ) {
				break;
			}
		}

		const auto& endProj = tdWorld.body( projId );
		CHECK_NEAR( minTimeScaleSeen, 0.20f, 1.0e-3f );
		CHECK_NEAR( minWorldSpeedInside, 4.0f, 0.05f ); // 0.20 * 20 m/s inside bubble core!
		CHECK( endProj.posM.x > 15.5f );
		// Upon exiting bubble back into gamma == 1.0 space, exact original speed & momentum restored!
		CHECK_NEAR( endProj.localTimeScale, 1.0f, 1.0e-4f );
		CHECK_NEAR( endProj.worldVelMps.x, 20.0f, 1.0e-4f );
		CHECK_NEAR( endProj.properVelMps.x, 20.0f, 1.0e-4f );
	}

	std::printf( "[PASS] Suite 4: Planetary Orbit, Rotating Coriolis (<1e-4), Mag-Boots, Split Portals & Time Dilation\n" );
}

// ============================================================================
// SUITE 5: Live M5 Max Metal 3.1 GPU Parity (< 1e-4) + Zero Steady-State Allocs
// ============================================================================
void suite5MetalGpuParityAndZeroAlloc( const AllWaveC2Configs& cfgs ) {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		const auto root = engine::core::detail::discoverConfigRoot( {} );
		const auto headerPath =
			root / "Engine" / "Physics" / "FrontierNext" / "ThermodynamicsAndFirePropagation.h";
		const auto metalPath =
			root / "Engine" / "Physics" / "FrontierNext" / "ThermodynamicsAndFirePropagation.metal";
		const std::string mergedSrc = loadMergedMetalSource(
			headerPath, metalPath, "#include \"ThermodynamicsAndFirePropagation.h\"" );

		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		NSError* err = nil;
		id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:mergedSrc.c_str()]
											   options:opts
												 error:&err];
		CHECK( err == nil );
		if ( lib == nil ) {
			std::fprintf( stderr, "[FAIL] Metal 3.1 compile error: %s\n",
						  err ? err.localizedDescription.UTF8String : "unknown" );
			++gFailures;
			return;
		}

		// Build a comprehensive 8x8x8 3D thermal-combustion parity scene covering ALL branches:
		// conduction, radiation, buoyancy, pyrolysis, combustion, backdraft, ice/water/steam, foam/CO2 & steel!
		ThermodynamicsAndFirePropagationConfig parityCfg = cfgs.thermo;
		parityCfg.gridDimX = 8u;
		parityCfg.gridDimY = 8u;
		parityCfg.gridDimZ = 8u;
		parityCfg.gridDxM = 0.5f;

		ThermodynamicsFireSolver cpuSolver( parityCfg );
		cpuSolver.setSolidWallShell();
		cpuSolver.setSealedDomain( true );
		cpuSolver.seedFuelBed( 3u, 3u, 1u, 1.5f, 1020.0f, 0.06f, kThermoMatWood );
		cpuSolver.seedFuelBed( 4u, 3u, 1u, 1.2f, 950.0f, 0.04f, kThermoMatWood );
		cpuSolver.seedIceBlock( 2u, 4u, 2u, 0.20f, 290.0f );
		cpuSolver.seedStructuralSteelBeam( 4u, 4u, 3u, 923.15f );
		cpuSolver.applySuppression( 5u, 2u, 2u, 0u, kThermoSuppressWater, 0.30f );
		cpuSolver.applySuppression( 2u, 2u, 2u, 0u, kThermoSuppressFoam, 0.60f );
		cpuSolver.applySuppression( 5u, 5u, 2u, 0u, kThermoSuppressCo2, 0.45f );
		cpuSolver.setVentOpen( 0u, 3u, 2u, true );

		// Upload identical initial grid to Metal 3.1 GPU runner.
		ThermodynamicsFireGpuRunner gpuRunner;
		gpuRunner.init( gpu, queue, lib, parityCfg );
		CHECK( gpuRunner.cellCount() == 512u );
		CHECK( gpuRunner.vramBytes() == 2ull * 512ull * sizeof( ThermoVoxelCell ) );
		gpuRunner.uploadCells( cpuSolver.cells() );

		const uint32_t paritySteps = 10u;
		const float dtParity = 0.02f;
		const ThermoGridParams gpuParams = cpuSolver.buildParams( dtParity );
		const double gpuMs = gpuRunner.runSteps( gpuParams, paritySteps );

		for ( uint32_t s = 0u; s < paritySteps; ++s ) {
			cpuSolver.step( dtParity );
		}

		const auto cpuCells = cpuSolver.cells();
		const auto gpuCells = gpuRunner.readbackCells();
		CHECK( cpuCells.size() == gpuCells.size() );

		float maxRelErr = 0.0f;
		uint32_t nonFiniteCount = 0u;
		for ( size_t i = 0u; i < cpuCells.size(); ++i ) {
			const ThermoVoxelCell& c = cpuCells[i];
			const ThermoVoxelCell& g = gpuCells[i];
			const float valsC[14] = { c.temperatureK,     c.solidFuelMassKg,  c.fuelGasKg,     c.oxygenFrac01,
									  c.iceMassKg,        c.waterMassKg,      c.steamMassKg,   c.latentEnthalpyJ,
									  c.foamBlanket01,    c.co2Frac01,        c.pressureOverAmbPa,
									  c.heatReleaseRateW, c.buoyancyAccelZ,   c.yieldRetention01 };
			const float valsG[14] = { g.temperatureK,     g.solidFuelMassKg,  g.fuelGasKg,     g.oxygenFrac01,
									  g.iceMassKg,        g.waterMassKg,      g.steamMassKg,   g.latentEnthalpyJ,
									  g.foamBlanket01,    g.co2Frac01,        g.pressureOverAmbPa,
									  g.heatReleaseRateW, g.buoyancyAccelZ,   g.yieldRetention01 };
			for ( uint32_t k = 0u; k < 14u; ++k ) {
				if ( !std::isfinite( valsG[k] ) || !std::isfinite( valsC[k] ) ) {
					++nonFiniteCount;
				}
				maxRelErr = std::max( maxRelErr, relDiff( valsC[k], valsG[k] ) );
			}
			CHECK( c.materialKind == g.materialKind );
			CHECK( c.flags == g.flags );
		}
		CHECK( nonFiniteCount == 0u );
		CHECK( maxRelErr < 1.0e-4f );

		// Zero steady-state heap allocations proof across ALL FOUR Wave C2 solvers!
		ElectromechanicsCircuitSolver emZero( cfgs.electro );
		{
			EmMagneticBody m{};
			m.velMps = simd_make_float3( 4.0f, 0.0f, 0.0f );
			m.conductivitySm = 1.0e5f;
			m.flags = kEmMagActive | kEmMagEddyConductor;
			(void)emZero.addMagneticBody( m );
			emZero.setAmbientMagneticFieldT( simd_make_float3( 0.0f, 0.0f, 0.3f ) );

			EmArcNode n0{};
			n0.potentialV = 2.0e5f;
			n0.flags = kEmNodeActive | kEmNodeSource;
			EmArcNode n1{};
			n1.posM = simd_make_float3( 0.4f, 0.0f, 0.0f );
			n1.mediumKind = kEmMediumWetSalinePuddle;
			n1.salinity01 = 1.0f;
			n1.wetnessFilmMm = 4.0f;
			n1.flags = kEmNodeActive;
			EmArcNode n2{};
			n2.posM = simd_make_float3( 0.8f, 0.0f, 0.0f );
			n2.flags = kEmNodeActive | kEmNodeGround;
			(void)emZero.addArcNode( n0 );
			(void)emZero.addArcNode( n1 );
			(void)emZero.addArcNode( n2 );
			(void)emZero.addGridLoad( EmGridLoad{ 24.0f, 8000.0f, true } );
		}

		TendonGraspSolver graspZero( cfgs.bio );
		BladeContactMechanics bladeZero( cfgs.bio );
		GraspTargetDesc hiltZero{};
		hiltZero.centerM = simd_make_float3( 0.0f, 0.030f, 0.045f );
		hiltZero.primaryAxis = simd_make_float3( 1.0f, 0.0f, 0.0f );
		HandGraspPoseInput handZero{};
		BladeMotionState bladeA{};
		BladeMotionState bladeB{};
		bladeB.hiltPosM = simd_make_float3( -0.4f, 0.3f, 0.01f );
		bladeB.tipPosM = simd_make_float3( 0.4f, 0.3f, 0.01f );
		CutTargetMaterialDesc targetZero{};

		NonEuclideanPhysicsWorld neZero( cfgs.nonEuclid );
		{
			GravityFrameDesc rotF{};
			rotF.kind = kGravityFrameRotatingRing;
			rotF.angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, 0.5f );
			(void)neZero.addGravityFrame( rotF );
			(void)neZero.addTimeDilationBubble( TimeDilationBubble{} );
			PortalGateDesc pA{};
			PortalGateDesc pB{};
			pB.centerM = simd_make_float3( 10.0f, 0.0f, 0.0f );
			(void)neZero.addPortalPair( pA, pB );
			MultiFrameRigidBody rb{};
			rb.posM = simd_make_float3( 5.0f, 0.0f, 0.0f );
			rb.properVelMps = simd_make_float3( 1.0f, 0.0f, 0.0f );
			rb.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 1.0f, 1.0f, 1.0f );
			(void)neZero.addBody( rb );
		}

		uint64_t steadyAllocs = 0ull;
		{
			ScopedZeroAllocProbe allocProbe;
			for ( uint32_t iter = 0u; iter < 5u; ++iter ) {
				cpuSolver.step( 0.016f );
				(void)cpuSolver.sampleBuoyantPlumeImpulse( simd_make_float3( 1.5f, 1.5f, 1.0f ), 0.016f );

				emZero.stepMagneticBodies( 0.016f );
				(void)emZero.solveDielectricArcs( 0.016f );
				(void)emZero.solvePowerGrid();

				(void)graspZero.solve( handZero, hiltZero );
				(void)bladeZero.evaluateCutOrDeflect( bladeA.desc, simd_make_float3( 0.0f, 2.0f, -12.0f ),
													  simd_make_float3( 0.0f, 1.0f, 0.0f ),
													  simd_make_float3( 0.0f, 0.0f, -1.0f ), targetZero );
				(void)bladeZero.solveBladeOnBladeBind( bladeA, bladeB, 0.016f );

				neZero.step( 0.016f );
			}
			steadyAllocs = allocProbe.allocations();
		}
		CHECK( steadyAllocs == 0ull );

		std::printf( "[PASS] Suite 5: Metal 3.1 (%s) 3D Thermo parity maxRelErr=%.2e (<1e-4) in %.3fms | "
					 "0 steady-state allocs across all 4 Wave C2 solvers!\n",
					 gpu.name.UTF8String, maxRelErr, gpuMs );
	}
}

} // namespace

int main() {
	try {
		AllWaveC2Configs cfgs{};
		suite0AbiAndConfigs( cfgs );
		suite1ThermodynamicsBackdraftPhaseAndSuppression( cfgs.thermo );
		suite2ElectromechanicsArcsTransmissionsAndGrid( cfgs.electro );
		suite3TendonGraspAndBladeMechanics( cfgs.bio );
		suite4NonEuclideanGravityPortalsAndTimeDilation( cfgs.nonEuclid );
		suite5MetalGpuParityAndZeroAlloc( cfgs );
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "[EXCEPTION] %s\n", ex.what() );
		return 1;
	}

	if ( gFailures != 0 ) {
		std::fprintf( stderr, "[FAIL] ThermoElectroBioAndNonEuclideanPhysicsTest failed with %d failure(s).\n",
					  gFailures );
		return 1;
	}
	std::printf( "[ALL PASS] ThermoElectroBioAndNonEuclideanPhysicsTest (Suites 0-5) passed with 0 failures!\n" );
	return 0;
}
