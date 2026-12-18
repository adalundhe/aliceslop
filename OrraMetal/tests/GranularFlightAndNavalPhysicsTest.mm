// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite
// for Physics Wave C1 (100% Engine-Generic):
//   1. GranularAndTerramechanicsEngine (Mohr-Coulomb/Drucker-Prager Avalanches,
//      Angle of Repose, Jamming, Bulldozing, Bekker-Wong Sinkage & Rutting)
//   2. FlightAndAeroSurfacePhysics (360-deg Airfoil Polar, Stall/Buffet,
//      Wieselsberger Ground Effect, Rotorcraft BEMT/VRS/Autorotation,
//      AeroClothPatchSolver for Sails/Cloaks/Gliders/Parachutes)
//   3. NavalAndSubmergedHydrodynamics (Archimedes + Savitsky Planing, Added-Mass
//      Inertia Tensors, Propeller/Cavitation/Rudder/Oars, Kelvin V-Wake Injection,
//      Compartmentalized Torricelli Flooding & Capsize)
//   4. Live Metal 3.1 -Werror Compilation, CPU <-> GPU Parity (< 1e-4) &
//      Zero Steady-State Heap Allocations.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp"
#include "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp"
#include "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::atomic<bool> gTrackHeapAllocs{ false };
std::atomic<uint64_t> gHeapAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackHeapAllocs.load( std::memory_order_relaxed ) ) {
		gHeapAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
		gHeapAllocCount.store( 0ull, std::memory_order_release );
		gTrackHeapAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackHeapAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gHeapAllocCount.load( std::memory_order_acquire );
	}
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

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

void needNear( double actual, double expected, double tolerance, std::string_view label ) {
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || std::fabs( actual - expected ) > tolerance ) {
		std::string msg( label );
		msg += " mismatch: actual=";
		msg += std::to_string( actual );
		msg += " expected=";
		msg += std::to_string( expected );
		msg += " tol=";
		msg += std::to_string( tolerance );
		throw std::runtime_error( msg );
	}
}

void needInRange( double actual, double lo, double hi, std::string_view label ) {
	if ( !std::isfinite( actual ) || actual < lo || actual > hi ) {
		std::string msg( label );
		msg += " out of range: actual=";
		msg += std::to_string( actual );
		msg += " expected=[";
		msg += std::to_string( lo );
		msg += ", ";
		msg += std::to_string( hi );
		msg += "]";
		throw std::runtime_error( msg );
	}
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists(
				 cur / "OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists(
				 cur / "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, std::string_view tag ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	std::string failMsg( tag );
	failMsg += " Metal compile failed";
	need( lib != nil, failMsg, err );
	std::string warnMsg( tag );
	warnMsg += " Metal emitted warning (-Werror)";
	need( err == nil, warnMsg, err );
	return lib;
}

struct LoadedWaveC1Configs {
	GranularAndTerramechanicsConfig granular{};
	FlightAndAeroSurfacePhysicsConfig flight{};
	NavalAndSubmergedHydrodynamicsConfig naval{};
};

// ============================================================================
// Suite 0: Strict Mirrored JSON Configs, Negative Controls & 0-B Disabled Path
// ============================================================================
LoadedWaveC1Configs testConfigsAndDisabledZeroCost( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													id<MTLLibrary> granularLib, id<MTLLibrary> navalLib ) {
	ConfigRegistry reg;
	auto gRes = GranularAndTerramechanicsConfig::loadDefaultConfig( reg );
	need( bool( gRes ), "Failed loading granular_and_terramechanics_engine_config.json" );
	auto fRes = FlightAndAeroSurfacePhysicsConfig::loadDefaultConfig( reg );
	need( bool( fRes ), "Failed loading flight_and_aero_surface_physics_config.json" );
	auto nRes = NavalAndSubmergedHydrodynamicsConfig::loadDefaultConfig( reg );
	need( bool( nRes ), "Failed loading naval_and_submerged_hydrodynamics_config.json" );

	LoadedWaveC1Configs out{ *gRes.value(), *fRes.value(), *nRes.value() };
	need( out.granular.enabled && out.flight.enabled && out.naval.enabled, "All Wave C1 configs must default enabled" );

	// Negative control: unknown key must fail loudly with UnknownKey.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/FrontierNext/GranularAndTerramechanicsEngine", R"({"bogus_repose_knob": 99})" );
		auto badRes = GranularAndTerramechanicsConfig::loadDefaultConfig( badReg );
		need( !badRes && badRes.error().code == ConfigErrorCode::UnknownKey,
			  "Granular config must reject unknown keys" );
	}
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/FrontierNext/FlightAndAeroSurfacePhysics",
									  R"({"rotor_min_omega_rad_s": 35.0, "rotor_max_omega_rad_s": 20.0})" );
		auto badRes = FlightAndAeroSurfacePhysicsConfig::loadDefaultConfig( badReg );
		need( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			  "Flight config must reject inverted rotor omega bounds" );
	}
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/FrontierNext/NavalAndSubmergedHydrodynamics",
									  R"({"planing_froude_onset": 1.6, "planing_froude_full": 1.1})" );
		auto badRes = NavalAndSubmergedHydrodynamicsConfig::loadDefaultConfig( badReg );
		need( !badRes && badRes.error().code == ConfigErrorCode::RangeViolation,
			  "Naval config must reject planing_froude_onset >= planing_froude_full" );
	}

	// Zero-cost disabled path verification: 0 B CPU & 0 B GPU allocated when enabled == false.
	{
		GranularAndTerramechanicsConfig gOff = out.granular;
		gOff.enabled = false;
		GranularAndTerramechanicsEngine gCpu;
		gCpu.init( gOff );
		need( !gCpu.isActive() && gCpu.residentCpuBytes() == 0u, "Disabled granular CPU must allocate 0 B" );
		GranularAndTerramechanicsGpuEngine gGpu;
		gGpu.init( gpu, queue, granularLib, gOff );
		need( !gGpu.isInitialized() && gGpu.residentGpuBytes() == 0u, "Disabled granular GPU must allocate 0 B" );

		FlightAndAeroSurfacePhysicsConfig fOff = out.flight;
		fOff.enabled = false;
		AeroClothPatchSolver cOff;
		cOff.init( fOff );
		need( !cOff.isActive() && cOff.residentCpuBytes() == 0u, "Disabled aero cloth must allocate 0 B" );

		NavalAndSubmergedHydrodynamicsConfig nOff = out.naval;
		nOff.enabled = false;
		NavalAndSubmergedHydrodynamicsEngine nCpu;
		nCpu.init( nOff );
		need( !nCpu.isActive() && nCpu.residentCpuBytes() == 0u, "Disabled naval CPU must allocate 0 B" );
		NavalAndSubmergedHydrodynamicsGpuEngine nGpu;
		nGpu.init( gpu, queue, navalLib, nOff );
		need( !nGpu.isInitialized() && nGpu.residentGpuBytes() == 0u, "Disabled naval GPU must allocate 0 B" );
	}

	std::cout << "[PASS] Suite 0: Strict mirrored configs, negative controls & 0-B disabled paths\n";
	return out;
}

// ============================================================================
// Suite 1: Granular Avalanche Repose Angle (34 deg +/- 2 deg), Volume
//          Conservation (< 1e-3), Material Presets, Jamming & Bulldozing
// ============================================================================
void testGranularAvalancheAndRepose( const GranularAndTerramechanicsConfig& baseCfg ) {
	GranularAndTerramechanicsConfig cfg = baseCfg;
	cfg.gridDimX = 40u;
	cfg.gridDimY = 40u;
	cfg.cellSizeM = 0.20f;
	cfg.originXM = -4.0f;
	cfg.originYM = -4.0f;
	cfg.avalancheSubstepsPerStep = 4u;
	cfg.avalancheRelaxation = 0.50f;

	GranularAndTerramechanicsEngine eng;
	eng.init( cfg );
	eng.fillUniformBed( 0.0f, 0.0f, kGranularDrySand, 0.0f, 0.0f );
	eng.addGranularColumn( 0.10f, 0.10f, 0.90f, 2.8f, kGranularDrySand, 0.0f, 0.0f );

	const GranularTelemetry initialTel = eng.computeTelemetry();
	need( initialTel.totalGranularVolumeM3 > 5.0, "Initial sand column volume must be positive" );
	need( initialTel.maxSurfaceHeightM > 2.5f, "Initial sand column height must be steep" );

	for ( uint32_t step = 0u; step < 200u; ++step ) {
		eng.stepFixed();
	}

	const GranularTelemetry finalTel = eng.computeTelemetry();
	const double volRelErr = std::fabs( finalTel.totalConservedVolumeM3 - initialTel.totalConservedVolumeM3 ) /
							 std::max( 1.0e-6, initialTel.totalConservedVolumeM3 );
	need( volRelErr < 1.0e-3, "Granular avalanche must conserve total volume < 1e-3" );
	need( finalTel.maxSurfaceHeightM < initialTel.maxSurfaceHeightM - 0.6f,
		  "Steep dry sand column must slump substantially" );
	needInRange( finalTel.meanActiveSlopeDeg, 32.0, 36.0, "Dry sand slumped active slope (34 deg +/- 2 deg)" );
	needInRange( finalTel.coneEquivalentAngleDeg, 32.0, 36.0, "Dry sand cone equivalent repose (34 deg +/- 2 deg)" );

	// Verify material angle-of-repose ordering across all 5 primary granular presets.
	const GranularMaterialProps drySand = makeGranularMaterialPreset( kGranularDrySand );
	const GranularMaterialProps wetSand = makeGranularMaterialPreset( kGranularWetSand );
	const GranularMaterialProps gravel = makeGranularMaterialPreset( kGranularGravel );
	const GranularMaterialProps snow = makeGranularMaterialPreset( kGranularPowderySnow );
	const GranularMaterialProps rubble = makeGranularMaterialPreset( kGranularCoinsRubble );
	needNear( drySand.reposeAngleRad * kGranularRadToDeg, 34.0, 0.05, "Dry sand repose preset" );
	needNear( wetSand.reposeAngleRad * kGranularRadToDeg, 45.0, 0.05, "Wet sand repose preset" );
	needNear( gravel.reposeAngleRad * kGranularRadToDeg, 38.0, 0.05, "Gravel repose preset" );
	needNear( snow.reposeAngleRad * kGranularRadToDeg, 32.0, 0.05, "Powdery snow repose preset" );
	needNear( rubble.reposeAngleRad * kGranularRadToDeg, 30.0, 0.05, "Coins/rubble repose preset" );

	// Verify wet sand retains steeper slope than dry sand on identical initial column.
	GranularAndTerramechanicsEngine wetEng;
	wetEng.init( cfg );
	wetEng.fillUniformBed( 0.0f, 0.0f, kGranularWetSand, 0.0f, 0.8f );
	wetEng.addGranularColumn( 0.10f, 0.10f, 0.90f, 2.8f, kGranularWetSand, 0.0f, 0.8f );
	for ( uint32_t step = 0u; step < 120u; ++step ) {
		wetEng.stepFixed();
	}
	const GranularTelemetry wetTel = wetEng.computeTelemetry();
	need( wetTel.maxSurfaceHeightM > finalTel.maxSurfaceHeightM + 0.15f,
		  "Cohesive wet sand (45 deg) must stand taller than dry sand (34 deg)" );

	// Verify Drucker-Prager yield criterion & compaction jamming suppresses slumping.
	const DruckerPragerYieldResult dpElastic =
		evaluateDruckerPragerYield( -12000.0f, 500.0f * 500.0f, drySand.reposeAngleRad, 1500.0f );
	const DruckerPragerYieldResult dpYield =
		evaluateDruckerPragerYield( -4000.0f, 6500.0f * 6500.0f, drySand.reposeAngleRad, 0.0f );
	need( dpElastic.yielded == 0u && dpYield.yielded == 1u,
		  "Drucker-Prager yield criterion must distinguish elastic vs plastic states" );

	GranularAndTerramechanicsEngine jammedEng;
	jammedEng.init( cfg );
	jammedEng.fillUniformBed( 0.0f, 0.0f, kGranularDrySand, 0.95f, 0.0f );
	jammedEng.addGranularColumn( 0.0f, 0.0f, 1.0f, 2.8f, kGranularDrySand, 0.95f, 0.0f );
	jammedEng.stepFixed();
	const GranularTelemetry jamTel = jammedEng.computeTelemetry();
	needNear( jamTel.maxSurfaceHeightM, 2.8, 1.0e-3, "Compacted jammed sand must resist slumping" );

	// Verify bulldozing pile-up conserves volume and piles spoil ahead of the blade.
	GranularAndTerramechanicsEngine dozeEng;
	dozeEng.init( cfg );
	dozeEng.fillUniformBed( 0.0f, 0.60f, kGranularDrySand, 0.0f, 0.0f );
	const double volBeforeDoze = dozeEng.computeTelemetry().totalConservedVolumeM3;
	GranularToolStampGpu blade{};
	blade.centerXY = GranularVec2{ 0.0f, 0.0f };
	blade.dirXY = GranularVec2{ 1.0f, 0.0f };
	blade.halfWidthM = 0.85f;
	blade.halfLengthM = 0.45f;
	blade.sinkageOrDepthM = 0.25f;
	blade.bermSpreadScale = 1.8f;
	blade.bulldozeThrowM = 0.45f;
	blade.stampKind = kGranularStampBulldozerBlade;
	blade.materialKind = kGranularDrySand;
	need( dozeEng.queueStamp( blade, true ), "Failed to queue bulldozer stamp" );
	dozeEng.applyPendingStampsCpu( true );
	const GranularTelemetry dozeTel = dozeEng.computeTelemetry();
	const double dozeVolErr = std::fabs( dozeTel.totalConservedVolumeM3 - volBeforeDoze ) / volBeforeDoze;
	need( dozeVolErr < 1.0e-3, "Bulldozer pile-up must conserve granular volume < 1e-3" );
	need( dozeTel.maxSurfaceHeightM > 0.65f, "Bulldozer blade must pile spoil above original 0.60 m bed" );

	// Verify 3D ejecta particle landing re-deposits volume conservatively.
	const double volBeforeParticle = dozeEng.computeTelemetry().totalConservedVolumeM3;
	need( dozeEng.spawnEjectaParticle( GranularVec3{ 0.5f, 0.5f, 1.5f }, GranularVec3{ 0.2f, 0.0f, 1.0f }, 0.04f,
									   kGranularDrySand, 3.0f ),
		  "Failed to spawn ejecta particle" );
	const double volWithAirborne = dozeEng.computeTelemetry().totalConservedVolumeM3;
	needNear( volWithAirborne, volBeforeParticle + 0.04, 1.0e-4, "Airborne ejecta must track conserved volume" );
	for ( uint32_t s = 0u; s < 90u; ++s ) {
		dozeEng.stepFixed();
	}
	const GranularTelemetry afterLand = dozeEng.computeTelemetry();
	need( afterLand.activeParticleCount == 0u, "Ejecta particle must land and deposit" );
	needNear( afterLand.totalConservedVolumeM3, volBeforeParticle + 0.04, 1.0e-3,
			  "Landed ejecta particle must deposit volume conservatively into heightfield" );

	std::cout << "[PASS] Suite 1: Dry sand repose=" << finalTel.meanActiveSlopeDeg << " deg (cone="
			  << finalTel.coneEquivalentAngleDeg << " deg), volErr=" << volRelErr << "\n";
}

// ============================================================================
// Suite 2: Bekker-Wong Terramechanics (Soft Mud > Dry Sand > Firm Clay)
//          & Janosi-Hanamoto Traction + Persistent Tire/Boot Rut Carving
// ============================================================================
void testBekkerWongTerramechanics( const GranularAndTerramechanicsConfig& baseCfg ) {
	const GranularMaterialProps mud = makeGranularMaterialPreset( kGranularSoftMud );
	const GranularMaterialProps sand = makeGranularMaterialPreset( kGranularDrySand );
	const GranularMaterialProps clay = makeGranularMaterialPreset( kGranularFirmClay );

	// Vehicle tire (4000 N, b=0.25 m, L=0.22 m, slip=0.20)
	const TerramechanicsContactResult tireMud =
		evaluateBekkerWongContact( 4000.0f, 0.25f, 0.22f, 0.20f, 0.25f, 0.0f, mud, kGranularStdGravityMps2 );
	const TerramechanicsContactResult tireSand =
		evaluateBekkerWongContact( 4000.0f, 0.25f, 0.22f, 0.20f, 0.0f, 0.0f, sand, kGranularStdGravityMps2 );
	const TerramechanicsContactResult tireClay =
		evaluateBekkerWongContact( 4000.0f, 0.25f, 0.22f, 0.20f, 0.0f, 0.0f, clay, kGranularStdGravityMps2 );

	need( tireMud.totalSinkageM > tireSand.totalSinkageM && tireSand.totalSinkageM > tireClay.totalSinkageM,
		  "Bekker-Wong tire sinkage must strictly satisfy SoftMud > DrySand > FirmClay" );
	need( tireMud.compactionResistanceN > tireSand.compactionResistanceN &&
			  tireSand.compactionResistanceN > tireClay.compactionResistanceN,
		  "Bekker-Wong compaction resistance must strictly satisfy SoftMud > DrySand > FirmClay" );

	// Bipedal boot (750 N, b=0.10 m, L=0.26 m, slip=0.15)
	const TerramechanicsContactResult bootMud =
		evaluateBekkerWongContact( 750.0f, 0.10f, 0.26f, 0.15f, 0.25f, 0.0f, mud, kGranularStdGravityMps2 );
	const TerramechanicsContactResult bootSand =
		evaluateBekkerWongContact( 750.0f, 0.10f, 0.26f, 0.15f, 0.0f, 0.0f, sand, kGranularStdGravityMps2 );
	const TerramechanicsContactResult bootClay =
		evaluateBekkerWongContact( 750.0f, 0.10f, 0.26f, 0.15f, 0.0f, 0.0f, clay, kGranularStdGravityMps2 );

	need( bootMud.totalSinkageM > bootSand.totalSinkageM && bootSand.totalSinkageM > bootClay.totalSinkageM,
		  "Bekker-Wong boot sinkage must strictly satisfy SoftMud > DrySand > FirmClay" );
	need( bootMud.compactionResistanceN > bootSand.compactionResistanceN &&
			  bootSand.compactionResistanceN > bootClay.compactionResistanceN,
		  "Bekker-Wong boot compaction resistance must strictly satisfy SoftMud > DrySand > FirmClay" );

	// Verify slip-sinkage & Janosi-Hanamoto traction monotonicity with slip ratio.
	const TerramechanicsContactResult lowSlip =
		evaluateBekkerWongContact( 4000.0f, 0.25f, 0.22f, 0.05f, 0.0f, 0.0f, sand, kGranularStdGravityMps2 );
	const TerramechanicsContactResult highSlip =
		evaluateBekkerWongContact( 4000.0f, 0.25f, 0.22f, 0.45f, 0.0f, 0.0f, sand, kGranularStdGravityMps2 );
	need( highSlip.totalSinkageM > lowSlip.totalSinkageM && highSlip.totalSinkageM > highSlip.staticSinkageM,
		  "Slip-sinkage must strictly increase total sinkage under higher slip" );
	need( highSlip.tractiveForceN > lowSlip.tractiveForceN && lowSlip.tractiveForceN > 0.0f,
		  "Janosi-Hanamoto traction must increase monotonically with positive slip" );

	// Persistent rut carving on heightfield with volume conservation.
	GranularAndTerramechanicsConfig cfg = baseCfg;
	cfg.gridDimX = 32u;
	cfg.gridDimY = 32u;
	cfg.cellSizeM = 0.20f;
	cfg.originXM = -3.2f;
	cfg.originYM = -3.2f;
	GranularAndTerramechanicsEngine eng;
	eng.init( cfg );
	eng.fillUniformBed( 0.0f, 0.50f, kGranularDrySand, 0.0f, 0.0f );
	const double volInit = eng.computeTelemetry().totalConservedVolumeM3;

	const TerramechanicsContactResult tireRes =
		eng.evaluateTireContact( 0.0f, 0.0f, GranularVec2{ 1.0f, 0.0f }, 4500.0f, 0.30f, 0.30f, 0.25f, true );
	const TerramechanicsContactResult bootRes =
		eng.evaluateBootContact( 1.2f, 0.6f, GranularVec2{ 0.0f, 1.0f }, 800.0f, 0.14f, 0.28f, 0.15f, true );
	need( tireRes.rutCarveDepthM > bootRes.rutCarveDepthM && bootRes.rutCarveDepthM > 0.005f,
		  "Heavy tire rut must carve deeper than human boot print on dry sand" );
	eng.stepFixed();
	const GranularTelemetry rutTel = eng.computeTelemetry();
	need( rutTel.maxRutDepthM > 0.01f, "Persistent rut depth must be recorded on granular grid" );
	needNear( rutTel.totalConservedVolumeM3, volInit, 1.0e-3 * volInit,
			  "Persistent rut carving + lateral berms must conserve total sand volume" );

	std::cout << "[PASS] Suite 2: Bekker-Wong tire z(mud=" << tireMud.totalSinkageM << "m, sand="
			  << tireSand.totalSinkageM << "m, clay=" << tireClay.totalSinkageM << "m)\n";
}

// ============================================================================
// Suite 3: Airfoil 360-deg Polar, Stall/Buffet, Ground Effect,
//          Rotorcraft BEMT, Vortex-Ring State & Autorotation
// ============================================================================
void testFlightAndRotorcraftPhysics( const FlightAndAeroSurfacePhysicsConfig& cfg ) {
	AirfoilPolar360Params af{};
	af.groundEffectMinFactor = cfg.defaultGroundEffectMinFactor;
	af.buffetClAmplitude = cfg.defaultBuffetClAmplitude;
	af.buffetStrouhalNumber = cfg.defaultBuffetStrouhalNumber;

	// 1. Positive lift below stall, zero buffet, peak lift near 13 deg, drop & buffet at 26 deg.
	const AirfoilPolar360Output cruise =
		evaluateAirfoilPolar360( af, 7.0f * kFlightDegToRad, 0.0f, 0.0f, 0.0f, 100.0f, 10.0f, 45.0f, 1.4f, 0.0f );
	const AirfoilPolar360Output preStall =
		evaluateAirfoilPolar360( af, 13.5f * kFlightDegToRad, 0.0f, 0.0f, 0.0f, 100.0f, 10.0f, 45.0f, 1.4f, 0.0f );
	const AirfoilPolar360Output postStallA =
		evaluateAirfoilPolar360( af, 28.0f * kFlightDegToRad, 0.0f, 0.0f, 0.0f, 100.0f, 10.0f, 45.0f, 1.4f, 0.01f );
	const AirfoilPolar360Output postStallB =
		evaluateAirfoilPolar360( af, 28.0f * kFlightDegToRad, 0.0f, 0.0f, 0.0f, 100.0f, 10.0f, 45.0f, 1.4f, 0.06f );

	need( cruise.clSteady > 0.6f && cruise.stallFactor01 < 0.01f && cruise.buffetIntensity01 < 0.01f,
		  "Airfoil must generate clean positive lift below stall without buffet" );
	need( preStall.clSteady > cruise.clSteady && preStall.clSteady > 1.15f,
		  "Attached airfoil C_L must increase monotonically up to stall" );
	need( postStallA.stallFactor01 > 0.90f && postStallA.clSteady < preStall.clSteady - 0.30f,
		  "Airfoil must drop lift cleanly post-stall" );
	need( postStallA.buffetIntensity01 > 0.50f && std::fabs( postStallA.clTotal - postStallB.clTotal ) > 0.02f,
		  "Post-stall airfoil must enter oscillatory Strouhal buffet" );
	need( postStallA.cdTotal > cruise.cdTotal * 3.0f, "Post-stall drag must spike dramatically" );

	// Control surface & flap effectiveness.
	const AirfoilPolar360Output withFlap =
		evaluateAirfoilPolar360( af, 7.0f * kFlightDegToRad, 0.15f, 0.8f, 0.0f, 100.0f, 10.0f, 45.0f, 1.4f, 0.0f );
	need( withFlap.clSteady > cruise.clSteady + 0.35f, "Flaps & control deflection must boost lift" );

	// 2. Wieselsberger ground effect strictly reduces induced drag near ground (h/b = 0.08 vs free air).
	const AirfoilPolar360Output inGroundEffect =
		evaluateAirfoilPolar360( af, 7.0f * kFlightDegToRad, 0.0f, 0.0f, 0.0f, 0.8f, 10.0f, 45.0f, 1.4f, 0.0f );
	need( inGroundEffect.groundEffectFactor < 0.72f && cruise.groundEffectFactor > 0.99f,
		  "Wieselsberger phi_GE must drop sharply near ground" );
	need( inGroundEffect.cdInduced < cruise.cdInduced * 0.82f,
		  "Ground effect must significantly reduce induced drag C_Di" );

	// 3. Fixed-wing 6-DOF blade-element step check.
	FixedWingFlightSolver plane;
	plane.init( cfg );
	plane.configureDefaultTrainerWingAndTail();
	plane.setKinematicState( FlightVec3{ 0.0f, 0.0f, 80.0f }, FlightVec3{ 42.0f, 0.0f, 0.0f },
							 flight_detail::qIdentity(), FlightVec3{ 0.0f, 0.0f, 0.0f } );
	AeroWindShearField calmWind{};
	calmWind.baseWindMps = FlightVec3{ 0.0f, 0.0f, 0.0f };
	FixedWingControlInput planeCtrl{};
	planeCtrl.throttle01 = 0.65f;
	for ( uint32_t s = 0u; s < 30u; ++s ) {
		plane.stepFixed( planeCtrl, calmWind );
	}
	need( plane.lastTelemetry().totalLiftN > 4000.0f && std::isfinite( plane.positionM().z ),
		  "Fixed-wing blade-element assembly must generate sustained positive flight lift" );

	// 4. Rotorcraft BEMT: Hover vs Vortex-Ring State (VRS) vs Engine-Out Autorotation.
	RotorcraftBemtSolver heli;
	heli.init( cfg );
	heli.setState( 2200.0f, 150.0f, 0.0f, 0.0f, 38.0f );
	RotorcraftControlInput hoverCtrl{};
	hoverCtrl.collectiveRad = 0.145f;
	hoverCtrl.engineThrottle01 = 1.0f;
	const RotorcraftBemtOutput hoverOut = heli.stepFixed( hoverCtrl, cfg.fixedTimeStepSec, false );
	need( hoverOut.thrustN > 16000.0f && hoverOut.vrsSeverity01 < 0.01f,
		  "Hovering rotorcraft must generate positive lift with zero VRS" );

	// Enter Vortex-Ring State: steep vertical descent (-9.5 m/s) with zero forward speed.
	heli.setState( 2200.0f, 150.0f, -9.5f, 0.0f, 38.0f );
	RotorcraftBemtOutput vrsOut{};
	float maxShudder = 0.0f;
	for ( uint32_t s = 0u; s < 12u; ++s ) {
		vrsOut = heli.stepFixed( hoverCtrl, cfg.fixedTimeStepSec, false );
		maxShudder = std::max( maxShudder, vrsOut.vrsShudderNorm01 );
	}
	need( vrsOut.vrsSeverity01 > 0.70f && vrsOut.thrustN < hoverOut.thrustN * 0.75f && maxShudder > 0.15f,
		  "Vertical descent in VRS band must cause severe thrust loss & shudder" );

	// Forward speed washes out VRS cleanly.
	heli.setState( 2200.0f, 150.0f, -9.5f, 14.0f, 38.0f );
	const RotorcraftBemtOutput vrsRecovered = heli.stepFixed( hoverCtrl, cfg.fixedTimeStepSec, false );
	need( vrsRecovered.vrsSeverity01 < 0.05f && vrsRecovered.thrustN > vrsOut.thrustN * 1.15f,
		  "Forward flight airspeed must wash out VRS and restore thrust" );

	// Engine-out autorotation: engineThrottle = 0, low collective, rapid descent recovers rotor RPM!
	const float startOmega = 31.0f;
	heli.setState( 2200.0f, 300.0f, -21.0f, 6.0f, startOmega );
	RotorcraftControlInput autoCtrl{};
	autoCtrl.collectiveRad = 0.035f;
	autoCtrl.engineThrottle01 = 0.0f;
	RotorcraftBemtOutput autoOut{};
	for ( uint32_t s = 0u; s < 120u; ++s ) {
		autoOut = heli.stepFixed( autoCtrl, cfg.fixedTimeStepSec, false );
	}
	need( autoOut.isAutorotating == 1u && autoOut.aerodynamicTorqueNm < 0.0f && autoOut.thrustN > 6000.0f,
		  "Engine-out autorotation must produce driving aerodynamic torque and positive braking thrust" );
	need( heli.rotorOmegaRadS() > startOmega + 1.5f,
		  "Autorotation must genuinely recover/accelerate rotor RPM with zero engine power" );

	std::cout << "[PASS] Suite 3: Airfoil GE ratio=" << inGroundEffect.groundEffectFactor
			  << ", VRS sev=" << vrsOut.vrsSeverity01 << ", Autorot omega=" << startOmega << "->"
			  << heli.rotorOmegaRadS() << " rad/s\n";
}

// ============================================================================
// Suite 4: Deformable Aerodynamic Sails & Parachutes (AeroClothPatchSolver)
// ============================================================================
void testAeroClothSailsAndParachutes( const FlightAndAeroSurfacePhysicsConfig& cfg ) {
	// 1. Parachute canopy descending at -10 m/s in calm air generates strong braking drag + billowing.
	AeroClothPatchSolver chute;
	chute.init( cfg );
	AeroClothMaterialParams chuteMat{};
	chuteMat.normalDragCoeff = 1.45f;
	chuteMat.sailLiftCoeff = 0.35f;
	chuteMat.porosity01 = 0.04f;
	chuteMat.billowingGain = 0.55f;
	need( chute.buildGridPatch( 6u, 6u, 4.0f, 4.0f, FlightVec3{ 0.0f, 0.0f, 50.0f },
								FlightVec3{ 1.0f, 0.0f, 0.0f }, FlightVec3{ 0.0f, 1.0f, 0.0f },
								kAeroClothParachute, chuteMat ),
		  "Failed to build parachute cloth patch" );
	AeroWindShearField calmAir{};
	calmAir.baseWindMps = FlightVec3{ 0.0f, 0.0f, 0.0f };
	calmAir.shearExponent = 0.0f;
	AeroClothTelemetry chuteTel{};
	for ( uint32_t s = 0u; s < 40u; ++s ) {
		chuteTel = chute.stepFixed( calmAir, cfg.fixedTimeStepSec, FlightVec3{ 0.0f, 0.0f, -10.0f } );
	}
	need( chuteTel.verticalLiftN > 800.0f && chuteTel.downwindDragN > 800.0f && chuteTel.maxBillowDeflectionM > 0.05f,
		  "Descending parachute must generate strong upward braking drag and canopy billowing" );

	// 2. Angled nautical sail trimmed 32 deg off a 12 m/s apparent wind generates downwind drag + lateral tacking lift.
	AeroClothPatchSolver sail;
	sail.init( cfg );
	AeroClothMaterialParams sailMat{};
	sailMat.normalDragCoeff = 1.15f;
	sailMat.sailLiftCoeff = 1.55f;
	sailMat.porosity01 = 0.01f;
	sailMat.billowingGain = 0.45f;
	sailMat.camberLiftBias = 0.22f;
	const float trimRad = 32.0f * kFlightDegToRad;
	need( sail.buildGridPatch( 6u, 7u, 3.6f, 5.4f, FlightVec3{ 0.0f, 0.0f, 5.0f },
							   FlightVec3{ std::cos( trimRad ), std::sin( trimRad ), 0.0f },
							   FlightVec3{ 0.0f, 0.0f, 1.0f }, kAeroClothSail, sailMat ),
		  "Failed to build sail cloth patch" );
	AeroWindShearField steadyWind{};
	steadyWind.baseWindMps = FlightVec3{ 12.0f, 0.0f, 0.0f };
	steadyWind.shearExponent = 0.14f;
	steadyWind.refHeightM = 10.0f;
	AeroClothTelemetry sailTel{};
	for ( uint32_t s = 0u; s < 45u; ++s ) {
		sailTel = sail.stepFixed( steadyWind, cfg.fixedTimeStepSec );
	}
	need( sailTel.downwindDragN > 250.0f, "Trimmed sail must experience realistic downwind aerodynamic drag" );
	need( sailTel.lateralTackingLiftN > 400.0f, "Trimmed sail must generate substantial lateral tacking lift" );
	need( sailTel.maxBillowDeflectionM > 0.02f, "Sail membrane must billow under wind pressure" );

	std::cout << "[PASS] Suite 4: Parachute drag=" << chuteTel.verticalLiftN << " N, Sail downwind="
			  << sailTel.downwindDragN << " N, lateral tack lift=" << sailTel.lateralTackingLiftN << " N\n";
}

// ============================================================================
// Suite 5: Naval Hydrodynamics (Upright GM > 0, Planing, Propulsion/Cavitation,
//          Kelvin 19.47 deg V-Wake, Asymmetric Port Breach -> Capsize)
// ============================================================================
void testNavalHydrodynamicsWakeCavitationAndCapsize( const NavalAndSubmergedHydrodynamicsConfig& cfg ) {
	NavalAndSubmergedHydrodynamicsEngine naval;
	naval.init( cfg );
	naval.configureDefaultDisplacementHull( 12.0f, 4.0f, 2.6f, 26000.0f );

	// 1. Intact hull floats stably upright with GM > 0 and damps initial roll perturbation cleanly.
	const float initRoll = 8.0f * kNavalDegToRad;
	NavalQuat rolledQ{ std::sin( 0.5f * initRoll ), 0.0f, 0.0f, std::cos( 0.5f * initRoll ) };
	naval.setVesselPose( naval.positionM(), NavalVec3{ 0.0f, 0.0f, 0.0f }, rolledQ, NavalVec3{ 0.0f, 0.0f, 0.0f } );
	NavalVesselControls idleCtrl{};
	VesselHydroTelemetry intactTel{};
	for ( uint32_t s = 0u; s < 360u; ++s ) {
		intactTel = naval.stepFixed( idleCtrl, cfg.fixedTimeStepSec, false );
	}
	need( intactTel.metacentricHeightGmM > 0.8f, "Intact displacement hull must have strong positive GM > 0" );
	need( std::fabs( intactTel.rollAngleDeg ) < 2.5f && !intactTel.isCapsized,
		  "Intact hull must right itself and float upright" );
	needNear( intactTel.totalBuoyancyZN, 26000.0 * kNavalStdGravityMps2, 20000.0,
			  "Intact Archimedes buoyancy must match hull weight" );

	// 2. Propeller advance ratio & high-RPM cavitation breakdown + rudder + oar sweep impulse.
	NavalPropellerParams prop{};
	const NavalPropellerOutput lowRpm =
		evaluatePropellerWithCavitation( prop, 300.0f, 2.0f, cfg.waterDensityKgM3, cfg.gravityMps2 );
	const NavalPropellerOutput highRpm =
		evaluatePropellerWithCavitation( prop, 1350.0f, 4.0f, cfg.waterDensityKgM3, cfg.gravityMps2 );
	need( lowRpm.effectiveThrustN > 0.0f && lowRpm.cavitationIntensity01 < 0.01f &&
			  lowRpm.thrustBreakdownScale > 0.99f,
		  "Low-RPM propeller must operate cavitation-free" );
	need( highRpm.cavitationNumberSigma < prop.cavitationInceptionSigma && highRpm.cavitationIntensity01 > 0.70f &&
			  highRpm.thrustBreakdownScale < 0.75f && highRpm.bubbleCloudEmissionRate > 50.0f,
		  "High-RPM propeller must trigger cavitation breakdown & bubble-cloud VFX" );

	const NavalRudderForceResult rudAttached =
		evaluateRudderHydrodynamics( NavalRudderParams{}, 0.30f, 8.0f, cfg.waterDensityKgM3 );
	const NavalRudderForceResult rudStalled =
		evaluateRudderHydrodynamics( NavalRudderParams{}, 0.85f, 8.0f, cfg.waterDensityKgM3 );
	need( rudAttached.liftN > 1000.0f && rudStalled.stallFactor01 > 0.85f,
		  "Rudder must generate hydrodynamic turning lift and stall at extreme deflection" );

	NavalVesselControls oarCtrl{};
	oarCtrl.portOarEffort01 = 1.0f;
	oarCtrl.starboardOarEffort01 = 1.0f;
	const VesselHydroTelemetry oarTel = naval.stepFixed( oarCtrl, cfg.fixedTimeStepSec, false );
	need( oarTel.oarSurgeImpulseN > 50.0f, "Oar sweep propulsion must inject positive surge impulse" );

	// 3. Dispersive Kelvin V-wake injection with exact 19.47 deg cusp peak.
	KelvinWakeSourceGpu wakeSrc{};
	wakeSrc.posXY = NavalVec2{ 20.0f, 0.0f };
	wakeSrc.headingXY = NavalVec2{ 1.0f, 0.0f };
	wakeSrc.speedMps = 8.5f;
	wakeSrc.hullLengthM = 12.0f;
	wakeSrc.hullBeamM = 4.0f;
	wakeSrc.draftM = 0.85f;
	wakeSrc.wakeAmplitudeScale = 1.0f;
	wakeSrc.vesselId = 7u;
	wakeSrc.active = 1u;
	std::array<KelvinWakeSourceGpu, 1> srcArr{ wakeSrc };
	naval.setWakeSources( srcArr );
	naval.injectKelvinWakeCpu();

	const KelvinWakeGridUniforms wu = naval.buildWakeUniforms();
	// Probe astern at s = 24 m behind bow: x_world = 20 + 0.35*12 - 24 = +0.2 m.
	// On the 19.47 deg Kelvin cusp: y_cusp = 24 * tan(19.47 deg) = 8.485 m.
	// Far outside wedge (45 deg): y_out = 24.0 m. Ahead of bow: x_ahead = 35.0 m.
	auto sampleWakeAt = [&]( float wx, float wy ) -> KelvinWakeCellGpu {
		const uint32_t ix = static_cast<uint32_t>(
			std::clamp( static_cast<int32_t>( ( wx - wu.originXY.x ) / wu.cellSizeM ), 0,
						static_cast<int32_t>( wu.dimX ) - 1 ) );
		const uint32_t iy = static_cast<uint32_t>(
			std::clamp( static_cast<int32_t>( ( wy - wu.originXY.y ) / wu.cellSizeM ), 0,
						static_cast<int32_t>( wu.dimY ) - 1 ) );
		return naval.wakeGrid()[static_cast<size_t>( iy ) * wu.dimX + ix];
	};
	const KelvinWakeCellGpu cuspCell = sampleWakeAt( 0.2f, 8.5f );
	const KelvinWakeCellGpu sternCell = sampleWakeAt( 0.2f, 0.0f );
	const KelvinWakeCellGpu outsideCell = sampleWakeAt( 0.2f, 24.0f );
	const KelvinWakeCellGpu aheadCell = sampleWakeAt( 35.0f, 0.0f );
	need( cuspCell.cuspIntensity01 > 0.25f && cuspCell.dominantVesselId == 7u,
		  "Kelvin wake must exhibit strong cusp caustic along 19.47 deg ray" );
	need( sternCell.foamWhitewater01 > 0.15f, "Kelvin wake must inject turbulent stern whitewater foam" );
	needNear( outsideCell.heightOffsetM, 0.0, 1.0e-4, "Water far outside Kelvin 19.47 deg wedge must remain calm" );
	needNear( aheadCell.heightOffsetM, 0.0, 1.0e-4, "Water ahead of bow must remain calm" );

	// 4. Asymmetric port breach causes progressive list, GM < 0, and authentic capsize!
	NavalAndSubmergedHydrodynamicsEngine breached;
	breached.init( cfg );
	breached.configureDefaultDisplacementHull( 12.0f, 4.0f, 2.6f, 26000.0f );
	// Breach all 3 port compartments (indices 0, 2, 4).
	need( breached.setCompartmentBreach( 0u, 0.90f ) && breached.setCompartmentBreach( 2u, 0.90f ) &&
			  breached.setCompartmentBreach( 4u, 0.90f ),
		  "Failed to open port compartment breaches" );

	float maxAbsRollDeg = 0.0f;
	float minGmM = 10.0f;
	bool everCapsized = false;
	VesselHydroTelemetry floodTel{};
	for ( uint32_t s = 0u; s < 1500u; ++s ) {
		floodTel = breached.stepFixed( idleCtrl, cfg.fixedTimeStepSec, false );
		maxAbsRollDeg = std::max( maxAbsRollDeg, std::fabs( floodTel.rollAngleDeg ) );
		minGmM = std::min( minGmM, floodTel.metacentricHeightGmM );
		if ( floodTel.isCapsized ) {
			everCapsized = true;
		}
	}
	need( floodTel.floodedWaterMassKg > 25000.0f, "Port hull breach must flood compartments via Torricelli inflow" );
	need( minGmM < 0.0f, "Asymmetric flooding + free-surface loss must drive metacentric height GM < 0" );
	need( everCapsized && maxAbsRollDeg >= cfg.capsizeRollThresholdDeg,
		  "Asymmetric port breach must progressively list and capsize the vessel" );

	std::cout << "[PASS] Suite 5: Intact GM=" << intactTel.metacentricHeightGmM << " m, High-RPM sigma="
			  << highRpm.cavitationNumberSigma << ", Breached minGM=" << minGmM << " m, maxRoll="
			  << maxAbsRollDeg << " deg (capsized=" << ( everCapsized ? "true" : "false" ) << ")\n";
}

// ============================================================================
// Suite 6: Live M5 Max Metal 3.1 CPU <-> GPU Exact Parity (< 1e-4) &
//          Zero Steady-State Heap Allocations Across All 3 Wave C1 Engines
// ============================================================================
void testGpuParityAndZeroSteadyStateAllocs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											id<MTLLibrary> granularLib, id<MTLLibrary> navalLib,
											const LoadedWaveC1Configs& cfgs ) {
	// --- 6A. Granular CPU <-> Metal GPU Parity (< 1e-4) ---
	{
		GranularAndTerramechanicsConfig gCfg = cfgs.granular;
		gCfg.gridDimX = 32u;
		gCfg.gridDimY = 32u;
		gCfg.cellSizeM = 0.25f;
		gCfg.originXM = -4.0f;
		gCfg.originYM = -4.0f;
		gCfg.avalancheSubstepsPerStep = 4u;

		GranularAndTerramechanicsEngine cpuEng;
		cpuEng.init( gCfg );
		cpuEng.fillUniformBed( 0.0f, 0.35f, kGranularDrySand, 0.05f, 0.0f );
		cpuEng.addGranularColumn( -0.5f, 0.25f, 1.1f, 2.2f, kGranularDrySand, 0.0f, 0.0f );
		(void)cpuEng.evaluateTireContact( 1.2f, -0.8f, GranularVec2{ 1.0f, 0.0f }, 4200.0f, 0.28f, 0.26f, 0.22f, true );

		GranularAndTerramechanicsGpuEngine gpuEng;
		gpuEng.init( gpu, queue, granularLib, gCfg );
		gpuEng.uploadCells( cpuEng.cells() );
		gpuEng.uploadStamps( cpuEng.pendingStamps() );

		const GranularSimUniforms uStamp = cpuEng.buildUniforms( gCfg.fixedTimeStepSec );
		const GranularSimUniforms uSub =
			cpuEng.buildUniforms( gCfg.fixedTimeStepSec / static_cast<float>( gCfg.avalancheSubstepsPerStep ) );

		// Run identical stamps + 16 avalanche substeps on CPU and Metal GPU.
		cpuEng.applyPendingStampsCpu( true );
		for ( uint32_t s = 0u; s < 16u; ++s ) {
			cpuEng.stepAvalancheSubstepCpu( uSub.dtSec );
		}
		const double gpuMs = gpuEng.runStampsAndAvalancheGpu( uStamp, true, 0u );
		const double gpuAvMs = gpuEng.runStampsAndAvalancheGpu( uSub, false, 16u );

		const auto cpuCells = cpuEng.cells();
		const auto gpuCells = gpuEng.cellsView();
		need( cpuCells.size() == gpuCells.size() && !cpuCells.empty(), "Granular CPU/GPU buffer size mismatch" );

		float maxErr = 0.0f;
		for ( size_t i = 0u; i < cpuCells.size(); ++i ) {
			maxErr = std::max( maxErr, std::fabs( cpuCells[i].granularDepthM - gpuCells[i].granularDepthM ) );
			maxErr = std::max( maxErr, std::fabs( cpuCells[i].compaction01 - gpuCells[i].compaction01 ) );
			maxErr = std::max( maxErr, std::fabs( cpuCells[i].rutDepthM - gpuCells[i].rutDepthM ) );
			maxErr = std::max( maxErr, std::fabs( cpuCells[i].flowSpeedMps - gpuCells[i].flowSpeedMps ) );
			need( std::isfinite( gpuCells[i].granularDepthM ), "Non-finite GPU granular depth" );
		}
		need( maxErr < 1.0e-4f, "Granular CPU <-> GPU parity exceeded 1e-4" );
		std::cout << "[PASS] Suite 6A: Granular CPU<->GPU maxErr=" << maxErr << " (gpu=" << ( gpuMs + gpuAvMs )
				  << " ms)\n";
	}

	// --- 6B. Naval Hull Panels + Kelvin V-Wake CPU <-> Metal GPU Parity (< 1e-4) ---
	{
		NavalAndSubmergedHydrodynamicsConfig nCfg = cfgs.naval;
		nCfg.wakeGridDimX = 64u;
		nCfg.wakeGridDimY = 64u;
		nCfg.wakeCellSizeM = 1.0f;
		nCfg.wakeOriginXM = -32.0f;
		nCfg.wakeOriginYM = -32.0f;

		NavalAndSubmergedHydrodynamicsEngine cpuNaval;
		cpuNaval.init( nCfg );
		cpuNaval.configureDefaultDisplacementHull( 12.0f, 4.0f, 2.6f, 26000.0f );
		const float rAngle = 11.0f * kNavalDegToRad;
		const float pAngle = -4.0f * kNavalDegToRad;
		const NavalQuat qRoll{ std::sin( 0.5f * rAngle ), 0.0f, 0.0f, std::cos( 0.5f * rAngle ) };
		const NavalQuat qPitch{ 0.0f, std::sin( 0.5f * pAngle ), 0.0f, std::cos( 0.5f * pAngle ) };
		cpuNaval.setVesselPose( NavalVec3{ 12.0f, -2.0f, 0.62f }, NavalVec3{ 11.5f, 0.8f, -0.3f },
								naval_detail::nqNormalize( naval_detail::nqMul( qPitch, qRoll ) ),
								NavalVec3{ 0.12f, -0.05f, 0.08f } );
		cpuNaval.setWaterEnvironment( 0.0f, NavalVec3{ 0.6f, -0.2f, 0.0f }, 0.35f, 0.18f );

		KelvinWakeSourceGpu wakeSrc = cpuNaval.buildVesselWakeSource( 3u );
		std::array<KelvinWakeSourceGpu, 1> wakeArr{ wakeSrc };
		cpuNaval.setWakeSources( wakeArr );
		cpuNaval.evaluateHullPanelsCpu();
		cpuNaval.injectKelvinWakeCpu();

		NavalAndSubmergedHydrodynamicsGpuEngine gpuNaval;
		gpuNaval.init( gpu, queue, navalLib, nCfg );
		gpuNaval.uploadHullPanels( cpuNaval.panels() );
		gpuNaval.uploadWakeSources( cpuNaval.wakeSources() );
		const double gpuNavalMs = gpuNaval.runHullAndWakeGpu( cpuNaval.buildHullEvalUniforms(),
															  cpuNaval.buildWakeUniforms(), true, true );

		const auto cpuPanels = cpuNaval.panelOutputs();
		const auto gpuPanels = gpuNaval.panelOutputsView( static_cast<uint32_t>( cpuPanels.size() ) );
		need( cpuPanels.size() == gpuPanels.size() && !cpuPanels.empty(), "Naval panel count mismatch" );

		float maxPanelRelErr = 0.0f;
		for ( size_t i = 0u; i < cpuPanels.size(); ++i ) {
			auto relErr = []( float a, float b ) {
				return std::fabs( a - b ) / std::max( 1.0f, std::max( std::fabs( a ), std::fabs( b ) ) );
			};
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].forceWorldN.x, gpuPanels[i].forceWorldN.x ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].forceWorldN.y, gpuPanels[i].forceWorldN.y ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].forceWorldN.z, gpuPanels[i].forceWorldN.z ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].torqueBodyNm.x, gpuPanels[i].torqueBodyNm.x ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].torqueBodyNm.y, gpuPanels[i].torqueBodyNm.y ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].torqueBodyNm.z, gpuPanels[i].torqueBodyNm.z ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].planingLiftN, gpuPanels[i].planingLiftN ) );
			maxPanelRelErr = std::max( maxPanelRelErr, relErr( cpuPanels[i].viscousDragN, gpuPanels[i].viscousDragN ) );
			need( std::isfinite( gpuPanels[i].forceWorldN.z ), "Non-finite GPU naval hull force" );
		}
		need( maxPanelRelErr < 1.0e-4f, "Naval hull panel CPU <-> GPU parity exceeded 1e-4" );

		const auto cpuWake = cpuNaval.wakeGrid();
		const auto gpuWake = gpuNaval.wakeGridView();
		need( cpuWake.size() == gpuWake.size() && !cpuWake.empty(), "Kelvin wake grid size mismatch" );

		float maxWakeErr = 0.0f;
		for ( size_t i = 0u; i < cpuWake.size(); ++i ) {
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].heightOffsetM - gpuWake[i].heightOffsetM ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].velOffsetXMps - gpuWake[i].velOffsetXMps ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].velOffsetYMps - gpuWake[i].velOffsetYMps ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].foamWhitewater01 - gpuWake[i].foamWhitewater01 ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].slopeX - gpuWake[i].slopeX ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].slopeY - gpuWake[i].slopeY ) );
			maxWakeErr = std::max( maxWakeErr, std::fabs( cpuWake[i].cuspIntensity01 - gpuWake[i].cuspIntensity01 ) );
			need( std::isfinite( gpuWake[i].heightOffsetM ), "Non-finite GPU Kelvin wake height" );
		}
		need( maxWakeErr < 1.0e-4f, "Kelvin V-wake CPU <-> GPU parity exceeded 1e-4" );
		std::cout << "[PASS] Suite 6B: Naval Hull relErr=" << maxPanelRelErr << ", Kelvin Wake maxErr="
				  << maxWakeErr << " (gpu=" << gpuNavalMs << " ms)\n";
	}

	// --- 6C. Strict 0 Steady-State Heap Allocations Across All 3 Engines ---
	{
		GranularAndTerramechanicsConfig gCfg = cfgs.granular;
		gCfg.gridDimX = 24u;
		gCfg.gridDimY = 24u;
		GranularAndTerramechanicsEngine gEng;
		gEng.init( gCfg );
		gEng.fillUniformBed( 0.0f, 0.4f, kGranularDrySand );
		gEng.addGranularColumn( 0.0f, 0.0f, 0.8f, 1.5f, kGranularDrySand );

		FixedWingFlightSolver plane;
		plane.init( cfgs.flight );
		plane.configureDefaultTrainerWingAndTail();
		RotorcraftBemtSolver heli;
		heli.init( cfgs.flight );
		AeroClothPatchSolver sail;
		sail.init( cfgs.flight );
		need( sail.buildGridPatch( 5u, 5u, 3.0f, 4.0f, FlightVec3{ 0.0f, 0.0f, 4.0f },
								   FlightVec3{ 0.85f, 0.52f, 0.0f }, FlightVec3{ 0.0f, 0.0f, 1.0f },
								   kAeroClothSail, AeroClothMaterialParams{} ),
			  "Zero-alloc probe failed to build sail patch" );

		NavalAndSubmergedHydrodynamicsConfig nCfg = cfgs.naval;
		nCfg.wakeGridDimX = 32u;
		nCfg.wakeGridDimY = 32u;
		NavalAndSubmergedHydrodynamicsEngine naval;
		naval.init( nCfg );
		naval.configureDefaultDisplacementHull();
		(void)naval.setCompartmentBreach( 0u, 0.35f );

		AeroWindShearField wind{};
		FixedWingControlInput pCtrl{};
		pCtrl.throttle01 = 0.6f;
		RotorcraftControlInput rCtrl{};
		NavalVesselControls nCtrl{};
		nCtrl.propellerRpm = 650.0f;
		nCtrl.rudderAngleRad = 0.15f;

		ScopedZeroAllocProbe zeroAllocProbe;
		for ( uint32_t frame = 0u; frame < 20u; ++frame ) {
			(void)gEng.evaluateTireContact( 0.0f, 0.0f, GranularVec2{ 1.0f, 0.0f }, 3800.0f, 0.24f, 0.22f, 0.18f, true );
			gEng.stepFixed();
			plane.stepFixed( pCtrl, wind );
			(void)heli.stepFixed( rCtrl );
			(void)sail.stepFixed( wind );
			(void)naval.stepFixed( nCtrl, nCfg.fixedTimeStepSec, true );
		}
		const uint64_t steadyAllocs = zeroAllocProbe.allocations();
		need( steadyAllocs == 0ull, "Wave C1 steady-state stepping must perform 0 heap allocations" );
		std::cout << "[PASS] Suite 6C: 0 steady-state heap allocations verified across all 3 engines\n";
	}
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path orraRoot = resolveOrraRoot();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "MTLCreateSystemDefaultDevice returned nil" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "newCommandQueue returned nil" );

			const std::string granularMetalSrc = loadMergedGranularAndTerramechanicsMetalSource( orraRoot );
			const std::string navalMetalSrc = loadMergedNavalAndSubmergedHydrodynamicsMetalSource( orraRoot );
			id<MTLLibrary> granularLib = compileMetalStrict( gpu, granularMetalSrc, "GranularAndTerramechanics" );
			id<MTLLibrary> navalLib = compileMetalStrict( gpu, navalMetalSrc, "NavalAndSubmergedHydrodynamics" );

			const LoadedWaveC1Configs cfgs = testConfigsAndDisabledZeroCost( gpu, queue, granularLib, navalLib );
			testGranularAvalancheAndRepose( cfgs.granular );
			testBekkerWongTerramechanics( cfgs.granular );
			testFlightAndRotorcraftPhysics( cfgs.flight );
			testAeroClothSailsAndParachutes( cfgs.flight );
			testNavalHydrodynamicsWakeCavitationAndCapsize( cfgs.naval );
			testGpuParityAndZeroSteadyStateAllocs( gpu, queue, granularLib, navalLib, cfgs );

			std::cout << "ALL PHYSICS WAVE C1 TESTS PASSED (GPU: " << gpu.name.UTF8String << ")\n";
			return 0;
		} catch ( const std::exception& ex ) {
			std::cerr << "[FAIL] GranularFlightAndNavalPhysicsTest: " << ex.what() << "\n";
			return 1;
		}
	}
}
