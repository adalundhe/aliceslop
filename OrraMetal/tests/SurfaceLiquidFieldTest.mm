// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Wave B Lane 1: 3D SurfaceLiquidField (`SurfaceLiquidField.{h,hpp,metal}` + mirrored JSON config):
//   Suite 0: Exact 32 B Cell ABI, Bit-Packing, Strict Mirrored JSON Config & Negative Controls,
//            Opt-In Zero-Cost (0 B when disabled) & VRAM >= 10x Leaner than UE 5.9 (128 MiB)
//   Suite 1: Mass Conservation on Tilted Slopes, Contact-Angle Hysteresis Pinning vs Breakaway,
//            Non-Newtonian Blood Clotting & Mud Yield-Stress Slump, Rayson/Lucas Age Advection
//   Suite 2: Anisotropic OakWood / WovenLinen Washburn Wicking & Chromatographic Halo (z_solv > z_pig)
//   Suite 3: Deegan Coffee-Ring Outflow (rim > interior), Arterial Blood Red->Brown Bremmer Aging,
//            Oil Airy Iridescence & Persistence, Brine Efflorescence, Ink Permanence, Mud Cracks & Acid Etch
//   Suite 4: PhysicalFieldBus Coupling (VelocityAndPressurePort Wind Shear, ThermalAndPhasePort Boiling,
//            SurfaceDepositAndLiquidPort Ingest/Sample/Friction/Foley/Scent, PorousSubstratePort Feedback)
//   Suite 5: Strict -Werror Metal 3.1 Compilation, Live Multi-Physics CPU == GPU Parity,
//            0 NaN/Inf & 0 Steady-State Heap Allocations

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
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

namespace fields = engine::core::fields;
namespace thermo = engine::physics::thermo;
using namespace engine::core;
using namespace engine::physics::fluids::frontier;

std::string replaceOnce( std::string s, std::string_view from, std::string_view to ) {
	const size_t pos = s.find( from );
	if ( pos == std::string::npos ) {
		throw std::runtime_error( "Test fixture missing substring: " + std::string( from ) );
	}
	s.replace( pos, from.size(), to );
	return s;
}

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

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h",
									  ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileSurfaceLiquidMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& orraRoot ) {
	const std::string src = loadMergedSurfaceLiquidMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "SurfaceLiquidField.metal compile failed", err );
	need( err == nil, "SurfaceLiquidField.metal emitted compiler warning (-Werror)", err );
	return lib;
}

float lumaOf( const SurfaceLiquidOpticalState& o ) noexcept {
	return 0.2126f * o.albedoR + 0.7152f * o.albedoG + 0.0722f * o.albedoB;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

SurfaceLiquidFieldConfig makeCompactTestConfig( uint32_t dimX, uint32_t dimY ) {
	SurfaceLiquidFieldConfig cfg{};
	cfg.enabled = true;
	cfg.gridDimX = dimX;
	cfg.gridDimY = dimY;
	cfg.cellSizeM = 0.01f;
	cfg.substepsPerFrame = 1u;
	cfg.maxSubstepDtS = 0.5f;
	return cfg;
}

// ----------------------------------------------------------------------------
// Suite 0: ABI, Bit-Packing, Mirrored JSON Config, Negative Controls & VRAM
// ----------------------------------------------------------------------------
void testAbiConfigZeroCostAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
	static_assert( sizeof( SurfaceLiquidCell ) == 32u );
	static_assert( alignof( SurfaceLiquidCell ) == 16u );
	static_assert( sizeof( PorousSubstrateDesc ) == 64u );
	static_assert( alignof( PorousSubstrateDesc ) == 16u );
	static_assert( sizeof( SurfaceCellGeometry ) == 16u );
	static_assert( sizeof( SurfaceCellForcing ) == 16u );
	static_assert( sizeof( SurfaceLiquidOpticalState ) == 48u );
	static_assert( sizeof( SurfaceLiquidSimParams ) == 128u );

	// Bit-packing precision & round-trip proofs (including 60 Hz acid etch non-stall proof).
	SurfaceLiquidCell c = makeEmptySurfaceLiquidCell();
	c.speciesPack =
		packCellSpecies( thermo::kLiquidSpeciesArterialBlood, thermo::kLiquidSpeciesFreshWater, 0.35f );
	need( cellPrimarySpecies( c ) == thermo::kLiquidSpeciesArterialBlood, "Primary species pack mismatch" );
	need( cellSecondarySpecies( c ) == thermo::kLiquidSpeciesFreshWater, "Secondary species pack mismatch" );
	need( std::fabs( cellSecondaryFrac( c ) - 0.35f ) < 0.005f, "Secondary mass fraction pack mismatch" );

	c.velPack = packCellVelocity( -1.25f, 2.75f );
	const SlfF2 unpackedVel = unpackCellVelocity( c );
	need( std::fabs( unpackedVel.x - ( -1.25f ) ) < 1.0e-3f && std::fabs( unpackedVel.y - 2.75f ) < 1.0e-3f,
		  "FP16 velocity pack mismatch" );

	packCellResidues( c, 3.25f, 0.618f, 0.0f );
	need( std::fabs( cellStainDeposit( c ) - 3.25f ) < 1.0e-4f, "22-bit stain pack mismatch" );
	need( std::fabs( cellCrustProgress( c ) - 0.618f ) < 1.0e-5f, "21-bit crust pack mismatch" );
	// Verify 60 Hz acid etch increment (3.93e-6) never stalls in 21-bit fixed-point storage.
	const float etchStep60Hz = 0.85f / ( 3600.0f * 60.0f );
	packCellResidues( c, 3.25f, 0.618f, etchStep60Hz );
	need( cellAcidEtch01( c ) > 0.5f * etchStep60Hz, "21-bit acid etch stalled at 60 Hz delta" );

	// Bidirectional bus species ID round-trip across all 14 builtins + custom ID.
	for ( uint32_t s = 0u; s < thermo::kLiquidSpeciesBuiltinCount; ++s ) {
		const uint32_t busId = toBusLiquidSpeciesId( s );
		need( fromBusLiquidSpeciesId( busId ) == s, "Bus species ID bijection failed for builtin" );
	}
	need( fromBusLiquidSpeciesId( toBusLiquidSpeciesId( 42u ) ) == 42u, "Custom species ID bijection failed" );

	// Strict mirrored JSON config loading.
	ConfigRegistry reg;
	auto cfgRes = SurfaceLiquidFieldConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading surface_liquid_field_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const SurfaceLiquidFieldConfig& cfg = *cfgRes.value();
	need( cfg.enabled && cfg.gridDimX == 256u && cfg.gridDimY == 256u, "Unexpected default grid dimensions" );
	need( std::fabs( cfg.gravityMps2 - 9.80665f ) < 1.0e-4f, "Unexpected default gravity" );

	const std::string validBase =
		R"({"schema_version":1,"enabled":true,"grid_dim_x":64,"grid_dim_y":64,"cell_size_m":0.01,
		"substeps_per_frame":2,"max_substep_dt_s":0.05,"gravity_mps2":9.80665,"max_rivulet_speed_mps":6.0,
		"contact_pinning_scale":1.0,"capillary_spread_scale":1.0,"wind_shear_drag_coeff":0.035,
		"evaporation_rate_scale":0.00015,"subsurface_evap_ratio":0.35,"boiling_evap_boost":18.0,
		"coffee_ring_outflow_gain":1.8,"coffee_ring_edge_evap_boost":1.8,"solute_to_stain_optical_scale":1000.0,
		"sorption_binding_rate_per_s":0.015,"max_acid_etch_depth_mm":5.0,"default_ambient_temp_c":20.0,
		"default_relative_humidity":0.5,"resolve_view_cos_theta":0.85,"enable_rivulet_transport":true,
		"enable_porous_seepage":true,"enable_evaporation_and_aging":true,"enable_coffee_ring":true,
		"enable_airy_iridescence":true,"enable_acid_etching":true})";

	// Negative control 1: unknown key rejected via finishStrict().
	auto badUnknown = reg.loadFromMemory<SurfaceLiquidFieldConfig>(
		"Test/SlfUnknownKey", validBase.substr( 0u, validBase.size() - 1u ) + R"(,"bogus_key":42})" );
	need( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
		  "Failed rejecting unknown key" );

	// Negative control 2: schema_version mismatch rejected.
	auto badSchema = reg.loadFromMemory<SurfaceLiquidFieldConfig>(
		"Test/SlfBadSchema", replaceOnce( validBase, "\"schema_version\":1", "\"schema_version\":2" ) );
	need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Failed rejecting schema_version mismatch" );

	// Negative control 3: out-of-range humidity rejected.
	auto badRh = reg.loadFromMemory<SurfaceLiquidFieldConfig>(
		"Test/SlfBadRh",
		replaceOnce( validBase, "\"default_relative_humidity\":0.5", "\"default_relative_humidity\":1.5" ) );
	need( !badRh && badRh.error().code == ConfigErrorCode::RangeViolation,
		  "Failed rejecting relative_humidity > 1.0" );

	// Negative control 4: type mismatch rejected.
	auto badType = reg.loadFromMemory<SurfaceLiquidFieldConfig>(
		"Test/SlfBadType", replaceOnce( validBase, "\"enabled\":true", "\"enabled\":\"yes\"" ) );
	need( !badType && badType.error().code == ConfigErrorCode::TypeMismatch,
		  "Failed rejecting bool type mismatch" );

	// Negative control 5: missing required key rejected.
	auto badMissing = reg.loadFromMemory<SurfaceLiquidFieldConfig>(
		"Test/SlfMissingKey", replaceOnce( validBase, ",\"enable_acid_etching\":true", "" ) );
	need( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
		  "Failed rejecting missing required key" );

	// Opt-in zero-cost: uninitialized and disabled instances allocate strictly 0 B on CPU & GPU.
	SurfaceLiquidField uninitField;
	need( !uninitField.isActive() && uninitField.residentCpuBytes() == 0u,
		  "Uninitialized SurfaceLiquidField must allocate 0 B" );

	SurfaceLiquidFieldConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	uninitField.initialize( disabledCfg );
	need( !uninitField.isActive() && uninitField.residentCpuBytes() == 0u,
		  "Disabled SurfaceLiquidField must allocate 0 B" );

	SurfaceLiquidFieldGpuRunner disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	need( !disabledGpu.isInitialized() && disabledGpu.residentGpuBytes() == 0u,
		  "Disabled SurfaceLiquidFieldGpuRunner must allocate 0 B" );

	// Default 256x256 VRAM footprint >= 10x leaner than UE 5.9 (~128 MiB fluid/decal baseline).
	const SurfaceLiquidMemoryFootprint fp = computeSurfaceLiquidMemoryFootprint( cfg );
	need( fp.savingsRatioVsUe >= 10.0, "Analytic VRAM savings vs UE 5.9 below 10x target" );

	SurfaceLiquidFieldGpuRunner defaultGpu;
	defaultGpu.init( gpu, queue, lib, cfg );
	const size_t liveVram = defaultGpu.residentGpuBytes();
	const double liveRatio = static_cast<double>( kUeSurfaceLiquidBaselineBytes ) /
							 static_cast<double>( std::max<size_t>( liveVram, 1u ) );
	need( liveVram > 0u && liveRatio >= 10.0, "Live Metal VRAM footprint failed >= 10x leaner than UE 5.9" );
	defaultGpu.shutdown();

	std::printf( "[PASS] Suite 0: 32 B ABI, strict JSON config + 5 negative overrides, 0 B opt-in, "
				 "256x256 VRAM = %.2f MiB (%.1fx leaner than UE 5.9 128 MiB)\n",
				 static_cast<double>( liveVram ) / ( 1024.0 * 1024.0 ), liveRatio );
}

// Verify gravity in the geometry uploaded to Metal, then observe the liquid motion.
// The configured magnitude applies on Z-down unless a caller passes a world vector.
void testPlanarGravity( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
	const simd_float3 origin{ 0.f, 0.f, 0.f }, down{ 0.f, 0.f, -1.f };
	const simd_float3 along{ std::sqrt( .75f ), 0.f, -.5f }, across{ 0.f, 1.f, 0.f };
	auto travel = [&]( float gravity, bool explicitWorld, simd_float3 vector ) {
		ConfigRegistry registry;
		registry.setEngineOverrideJson( "Physics/Fluids/Frontier/SurfaceLiquidField",
										"{\"gravity_mps2\":" + std::to_string( gravity ) + "}" );
		auto cfg = *requireConfigOrThrow( SurfaceLiquidFieldConfig::loadDefaultConfig( registry ) );
		need( cfg.gravityMps2 == gravity, "Surface field did not read the registered gravity" );
		cfg.gridDimX = 32;
		cfg.gridDimY = 12;
		cfg.cellSizeM = .01f;
		cfg.enableEvaporationAndAging = false;
		cfg.enablePorousSeepage = false;
		SurfaceLiquidField cpu, metal;
		const simd_float3 effective = explicitWorld ? vector : gravity * down;
		for ( auto* field : { &cpu, &metal } ) {
			field->initialize( cfg );
			if ( explicitWorld )
				field->configurePlanarSurface( origin, along, across, kSubstrateImpermeableGlass,
											   SlfF3{ .55f, .52f, .48f }, 0.f, vector );
			else
				field->configurePlanarSurface( origin, along, across, kSubstrateImpermeableGlass );
			field->depositCircle( 16.f, 6.f, 2.f, thermo::kLiquidSpeciesFreshWater, .002f );
		}
		auto probe = cpu.geometry().front();
		const auto projected = geomTangentGravity( probe );
		const float normal = geomNormalGravity( probe );
		const double start = cpu.centerOfMassU(), volume = cpu.totalLiquidColumnM();
		SurfaceLiquidFieldGpuRunner runner;
		runner.init( device, queue, library, cfg );
		runner.uploadFromField( metal );
		for ( int i = 0; i < 8; ++i ) {
			cpu.stepSubstepCpu( .01f );
			(void)runner.stepSubstepGpu( .01f, i == 7 );
		}
		runner.downloadToField( metal );
		runner.shutdown();
		const double u = cpu.centerOfMassU() - start, other = metal.centerOfMassU() - start;
		std::printf(
			"Planar gravity %.6g explicit %d projected %.6g %.6g normal %.6g displacement %.7g / %.7g cells\n",
			gravity, int( explicitWorld ), projected.x, projected.y, normal, u, other );
		// Half a signed 16-bit step at the largest accepted acceleration plus the projection roundoff.
		constexpr float tolerance = 50.f / ( 2.f * 32767.f ) + 1.e-5f;
		need( std::abs( projected.x - simd_dot( effective, along ) ) < tolerance &&
				  std::abs( projected.y - simd_dot( effective, across ) ) < tolerance &&
				  std::abs( normal - simd_dot( effective, simd_cross( along, across ) ) ) < tolerance,
			  "Reorienting the surface changed the gravity supplied by the application" );
		need( !cpu.hasAnyNonFinite() && !metal.hasAnyNonFinite() && std::abs( u - other ) < 1.e-4 &&
				  std::abs( cpu.totalLiquidColumnM() - volume ) < 1.e-5 * volume &&
				  std::abs( metal.totalLiquidColumnM() - volume ) < 1.e-5 * volume,
			  "CPU and Metal must retain the same finite volume and motion" );
		return u;
	};
	const double still = travel( 0.f, false, origin );
	const double light = travel( 2.5f, false, origin );
	const double earth = travel( kSlfStdGravityMps2, false, origin );
	const double off = travel( kSlfStdGravityMps2, true, origin );
	const double reverse = travel( 0.f, true, -3.f * along );
	const double heavy = travel( 50.f, false, origin );
	need( std::abs( still ) < 1.e-5 && std::abs( off ) < 1.e-5 && light > 0. && earth > light && reverse < 0. &&
			  heavy > 0.,
		  "Gravity did not control signed downslope liquid motion" );
}

// ----------------------------------------------------------------------------
// Suite 1: Mass Conservation, Contact-Angle Pinning, Non-Newtonian & Age PDE
// ----------------------------------------------------------------------------
void testTransportPinningRheologyAndAge() {
	// 1A. Mass conservation on tilted 30-deg impermeable glass slope.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 28u, 12u );
		cfg.enableEvaporationAndAging = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		const float tilt = 30.0f * kSlfDegToRad;
		const simd_float3 tU = simd_make_float3( std::cos( tilt ), 0.0f, -std::sin( tilt ) );
		const simd_float3 tV = simd_make_float3( 0.0f, 1.0f, 0.0f );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), tU, tV, kSubstrateImpermeableGlass );

		f.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesFreshWater, 2.0e-3f, 0.0f, 0.0f );
		const double massBefore = f.totalLiquidColumnM();
		const double comBefore = f.centerOfMassU();

		for ( int i = 0; i < 60; ++i ) {
			f.stepSubstepCpu( 0.02f );
		}
		f.resolveOpticsCpu();

		const double massAfter = f.totalLiquidColumnM();
		const double comAfter = f.centerOfMassU();
		const double relErr = std::fabs( massAfter - massBefore ) / std::max( massBefore, 1.0e-12 );
		need( !f.hasAnyNonFinite(), "Non-finite state on tilted slope" );
		need( relErr < 1.0e-5, "Tilted slope mass conservation violated" );
		need( comAfter > comBefore + 1.5, "Water failed to flow downhill on 30-deg slope" );
	}

	// 1B. Contact-angle hysteresis pinning (small drop clings) vs breakaway rivulet (heavy drop runs).
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 12u );
		cfg.enableEvaporationAndAging = false;
		cfg.enablePorousSeepage = false;

		const simd_float3 wallDownU = simd_make_float3( 0.0f, 0.0f, -1.0f );
		const simd_float3 wallSideV = simd_make_float3( 0.0f, 1.0f, 0.0f );

		SurfaceLiquidField smallDrop;
		smallDrop.initialize( cfg );
		smallDrop.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), wallDownU, wallSideV,
										  kSubstrateImpermeableGlass );
		smallDrop.depositCircle( 6.0f, 6.0f, 1.5f, thermo::kLiquidSpeciesFreshWater, 0.15e-3f, 0.0f, 0.0f );
		const double smallCom0 = smallDrop.centerOfMassU();

		SurfaceLiquidField heavyDrop;
		heavyDrop.initialize( cfg );
		heavyDrop.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), wallDownU, wallSideV,
										  kSubstrateImpermeableGlass );
		heavyDrop.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesFreshWater, 1.60e-3f, 0.0f, 0.0f );
		const double heavyCom0 = heavyDrop.centerOfMassU();

		for ( int i = 0; i < 40; ++i ) {
			smallDrop.stepSubstepCpu( 0.02f );
			heavyDrop.stepSubstepCpu( 0.02f );
		}
		const double smallShift = std::fabs( smallDrop.centerOfMassU() - smallCom0 );
		const double heavyShift = heavyDrop.centerOfMassU() - heavyCom0;
		need( smallShift < 1.0e-5, "Small thin drop failed to pin on vertical wall" );
		need( heavyShift > 1.0, "Heavy drop failed to break away into running rivulet on vertical wall" );
	}

	// 1C. Non-Newtonian rheology: fresh blood flows vs coagulated blood arrests; mud yield stress slump.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 12u );
		cfg.enableEvaporationAndAging = false;
		cfg.enablePorousSeepage = false;

		const float s45 = 45.0f * kSlfDegToRad;
		const simd_float3 slope45U = simd_make_float3( std::cos( s45 ), 0.0f, -std::sin( s45 ) );
		const simd_float3 sV = simd_make_float3( 0.0f, 1.0f, 0.0f );

		SurfaceLiquidField freshBlood;
		freshBlood.initialize( cfg );
		freshBlood.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), slope45U, sV,
										   kSubstrateImpermeableGlass );
		freshBlood.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesArterialBlood, 1.6e-3f, -1.0f, 0.0f );
		const double freshCom0 = freshBlood.centerOfMassU();

		SurfaceLiquidField clottedBlood;
		clottedBlood.initialize( cfg );
		clottedBlood.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), slope45U, sV,
											 kSubstrateImpermeableGlass );
		clottedBlood.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesArterialBlood, 1.6e-3f, -1.0f,
									1200.0f );
		const double clotCom0 = clottedBlood.centerOfMassU();

		for ( int i = 0; i < 40; ++i ) {
			freshBlood.stepSubstepCpu( 0.02f );
			clottedBlood.stepSubstepCpu( 0.02f );
		}
		const double freshShift = freshBlood.centerOfMassU() - freshCom0;
		const double clotShift = std::fabs( clottedBlood.centerOfMassU() - clotCom0 );
		need( freshShift > 0.5, "Fresh arterial blood failed to flow on 45-deg slope" );
		need( clotShift < 1.0e-5, "Coagulated arterial blood failed to arrest via fibrin gel yield stress" );

		// Mud Herschel-Bulkley yield-stress slump threshold.
		const float s15 = 15.0f * kSlfDegToRad;
		const simd_float3 slope15U = simd_make_float3( std::cos( s15 ), 0.0f, -std::sin( s15 ) );

		SurfaceLiquidField thinMud;
		thinMud.initialize( cfg );
		thinMud.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), slope15U, sV,
										kSubstrateImpermeableGlass );
		thinMud.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesMudSiltSlurry, 0.8e-3f, -1.0f, 0.0f );
		const double thinMudCom0 = thinMud.centerOfMassU();

		SurfaceLiquidField thickMud;
		thickMud.initialize( cfg );
		thickMud.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), slope45U, sV,
										 kSubstrateImpermeableGlass );
		thickMud.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesMudSiltSlurry, 3.5e-3f, -1.0f, 0.0f );
		const double thickMudCom0 = thickMud.centerOfMassU();

		for ( int i = 0; i < 60; ++i ) {
			thinMud.stepSubstepCpu( 0.05f );
			thickMud.stepSubstepCpu( 0.05f );
		}
		need( std::fabs( thinMud.centerOfMassU() - thinMudCom0 ) < 1.0e-5,
			  "Thin mud below yield stress should not slump on 15-deg slope" );
		need( thickMud.centerOfMassU() - thickMudCom0 > 0.15,
			  "Thick mud above yield stress failed to slump on 45-deg slope" );
	}

	// 1D. Rayson/Lucas mass-weighted mean residence age PDE: d(m*tau)/dt = m - div(u*m*tau).
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 12u );
		cfg.evaporationRateScale = 0.0f;
		cfg.enablePorousSeepage = false;
		cfg.enableEvaporationAndAging = true;

		SurfaceLiquidField f;
		f.initialize( cfg );
		const float tilt = 35.0f * kSlfDegToRad;
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ),
								  simd_make_float3( std::cos( tilt ), 0.0f, -std::sin( tilt ) ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateImpermeableGlass );
		f.depositCircle( 6.0f, 6.0f, 1.5f, thermo::kLiquidSpeciesFreshWater, 2.0e-3f, 0.0f, 120.0f );

		const float dt = 0.02f;
		constexpr int kSteps = 50; // total elapsed = 1.0 s
		for ( int i = 0; i < kSteps; ++i ) {
			f.stepSubstepCpu( dt );
		}
		double massSum = 0.0;
		double ageMomSum = 0.0;
		for ( const SurfaceLiquidCell& cell : f.cells() ) {
			const double m = static_cast<double>( cell.hFilmM + cell.hSubM );
			massSum += m;
			ageMomSum += m * static_cast<double>( cell.ageSec );
		}
		const double meanAge = ageMomSum / std::max( massSum, 1.0e-12 );
		need( std::fabs( meanAge - 121.0 ) < 1.0e-2, "Rayson/Lucas advected mean residence age drifted" );

		// Equal-volume mixing of age 0 and age 1000 yields exact mean age 500 s.
		f.clearCells();
		f.depositCell( 4u, 4u, thermo::kLiquidSpeciesFreshWater, 1.0e-3f, 0.0f, 0.0f );
		f.depositCell( 4u, 4u, thermo::kLiquidSpeciesFreshWater, 1.0e-3f, 0.0f, 1000.0f );
		need( std::fabs( f.cellAt( 4u, 4u ).ageSec - 500.0f ) < 1.0e-3f,
			  "Mass-weighted age mixing failed exact average" );
	}

	std::printf( "[PASS] Suite 1: Mass conservation (<1e-5), vertical wall pinning vs breakaway, "
				 "blood clotting & mud slump rheology, Rayson/Lucas age advection verified\n" );
}

// ----------------------------------------------------------------------------
// Suite 2: Anisotropic Washburn Wicking & Chromatographic Halo (z_solv > z_pig)
// ----------------------------------------------------------------------------
void testAnisotropicWickingAndChromatography() {
	SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 32u, 32u );
	cfg.enableEvaporationAndAging = false;

	auto runWoodCase = [&]( float grainAngleRad, double& outVarU, double& outVarV, double& outR2Solv,
							double& outR2Pig, double& outCoreConc, double& outHaloConc, float& outLumaDry,
							float& outLumaHalo, float& outLumaCore ) {
		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateOakWoodGrain,
								  SlfF3{ 0.62f, 0.48f, 0.34f }, grainAngleRad );

		f.depositCircle( 16.0f, 16.0f, 1.4f, thermo::kLiquidSpeciesRedWineTannin, 1.2e-3f, 1.0f, 0.0f );
		const double liq0 = f.totalLiquidColumnM();
		const double sol0 = f.totalSoluteColumnM();

		for ( int i = 0; i < 240; ++i ) {
			f.stepSubstepCpu( 0.05f );
		}
		f.resolveOpticsCpu();

		need( !f.hasAnyNonFinite(), "Non-finite value during anisotropic porous wicking" );
		const double liq1 = f.totalLiquidColumnM();
		const double sol1 = f.totalSoluteColumnM();
		need( std::fabs( liq1 - liq0 ) / liq0 < 1.0e-5, "Porous wicking violated liquid mass conservation" );
		need( std::fabs( sol1 - sol0 ) / sol0 < 1.0e-5, "Chromatography violated solute mass conservation" );
		need( f.totalSubsurfaceColumnM() > 0.35 * liq0, "Expected strong Washburn vertical imbibition" );

		double subSum = 0.0;
		double pigSum = 0.0;
		double u2 = 0.0;
		double v2 = 0.0;
		double r2S = 0.0;
		double r2P = 0.0;
		for ( uint32_t y = 0u; y < 32u; ++y ) {
			for ( uint32_t x = 0u; x < 32u; ++x ) {
				const SurfaceLiquidCell& c = f.cellAt( x, y );
				const double dx = static_cast<double>( x ) - 16.0;
				const double dy = static_cast<double>( y ) - 16.0;
				const double r2 = dx * dx + dy * dy;
				subSum += static_cast<double>( c.hSubM );
				u2 += static_cast<double>( c.hSubM ) * ( dx * dx );
				v2 += static_cast<double>( c.hSubM ) * ( dy * dy );
				r2S += static_cast<double>( c.hSubM ) * r2;
				pigSum += static_cast<double>( c.soluteMassM );
				r2P += static_cast<double>( c.soluteMassM ) * r2;
			}
		}
		outVarU = u2 / std::max( subSum, 1.0e-12 );
		outVarV = v2 / std::max( subSum, 1.0e-12 );
		outR2Solv = r2S / std::max( subSum, 1.0e-12 );
		outR2Pig = r2P / std::max( pigSum, 1.0e-12 );

		const SurfaceLiquidCell& core = f.cellAt( 16u, 16u );
		const uint32_t haloX = ( std::fabs( grainAngleRad ) < 0.1f ) ? 19u : 16u;
		const uint32_t haloY = ( std::fabs( grainAngleRad ) < 0.1f ) ? 16u : 19u;
		const SurfaceLiquidCell& halo = f.cellAt( haloX, haloY );
		need( halo.hSubM > 1.0e-6f, "Expected lateral solvent wicking halo 3 cells out along grain" );

		outCoreConc = static_cast<double>( core.soluteMassM ) /
					  std::max( static_cast<double>( core.hFilmM + core.hSubM ), 1.0e-9 );
		outHaloConc = static_cast<double>( halo.soluteMassM ) /
					  std::max( static_cast<double>( halo.hFilmM + halo.hSubM ), 1.0e-9 );
		outLumaDry = lumaOf( f.opticalAt( 2u, 2u ) );
		outLumaHalo = lumaOf( f.opticalAt( haloX, haloY ) );
		outLumaCore = lumaOf( f.opticalAt( 16u, 16u ) );
	};

	double varU0 = 0.0, varV0 = 0.0, r2S0 = 0.0, r2P0 = 0.0, cCore0 = 0.0, cHalo0 = 0.0;
	float lumaDry0 = 0.0f, lumaHalo0 = 0.0f, lumaCore0 = 0.0f;
	runWoodCase( 0.0f, varU0, varV0, r2S0, r2P0, cCore0, cHalo0, lumaDry0, lumaHalo0, lumaCore0 );

	need( varU0 > 1.8 * varV0, "OakWoodGrain (angle=0) failed directional anisotropy along grain U" );
	need( r2S0 > 1.25 * r2P0, "Chromatographic solvent front failed to outrun pigment front" );
	need( cHalo0 < 0.65 * cCore0, "Expected depleted pigment concentration in outer wet halo" );
	need( lumaCore0 < lumaHalo0 && lumaHalo0 < lumaDry0,
		  "Expected optical wet halo darker than dry wood and lighter than pigment core" );

	double varU90 = 0.0, varV90 = 0.0, r2S90 = 0.0, r2P90 = 0.0, cCore90 = 0.0, cHalo90 = 0.0;
	float lumaDry90 = 0.0f, lumaHalo90 = 0.0f, lumaCore90 = 0.0f;
	runWoodCase( 0.5f * kSlfPi, varU90, varV90, r2S90, r2P90, cCore90, cHalo90, lumaDry90, lumaHalo90,
				 lumaCore90 );
	need( varV90 > 1.8 * varU90, "Rotated OakWoodGrain (angle=pi/2) failed anisotropy along grain V" );

	std::printf( "[PASS] Suite 2: Anisotropic wood Washburn wicking (varU/varV=%.2fx, rot=%.2fx) "
				 "& chromatography halo (r2_solv/r2_pig=%.2fx, c_halo/c_core=%.2f)\n",
				 varU0 / std::max( varV0, 1.0e-9 ), varV90 / std::max( varU90, 1.0e-9 ),
				 r2S0 / std::max( r2P0, 1.0e-9 ), cHalo0 / std::max( cCore0, 1.0e-9 ) );
}

// ----------------------------------------------------------------------------
// Suite 3: Coffee-Ring, Blood Aging, Oil Airy/Persistence, Brine/Ink/Mud/Acid
// ----------------------------------------------------------------------------
void testDryingCoffeeRingAgingOpticsAndAcidEtch() {
	// 3A. Deegan coffee-ring radial capillary outflow: rim stain > interior stain (and negative control).
	{
		auto runCoffee = []( bool enableCoffeeRing, double& outInteriorStain, double& outRimStain,
							 float& outInteriorLuma, float& outRimLuma ) {
			SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 24u );
			cfg.enablePorousSeepage = false;
			cfg.enableCoffeeRing = enableCoffeeRing;
			cfg.sorptionBindingRatePerS = 0.0f; // Keep solute mobile until drying precipitates rim.

			SurfaceLiquidField f;
			f.initialize( cfg );
			f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ),
									  simd_make_float3( 1.0f, 0.0f, 0.0f ),
									  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateImpermeableGlass,
									  SlfF3{ 0.88f, 0.86f, 0.82f } );
			f.setUniformForcing( 2.5f, 0.0f, 40.0f, 0.15f );
			f.depositCircle( 12.0f, 12.0f, 4.0f, thermo::kLiquidSpeciesCoffeeTannin, 0.25e-3f, 1.0f, 0.0f );

			for ( int i = 0; i < 180; ++i ) {
				f.stepSubstepCpu( 0.1f );
			}
			f.resolveOpticsCpu();
			need( f.totalFilmColumnM() < 1.0e-6, "Coffee droplet did not finish drying" );

			double inSum = 0.0, rimSum = 0.0;
			double inLumaSum = 0.0, rimLumaSum = 0.0;
			int inCount = 0, rimCount = 0;
			for ( uint32_t y = 0u; y < 24u; ++y ) {
				for ( uint32_t x = 0u; x < 24u; ++x ) {
					const float r =
						std::hypot( static_cast<float>( x ) - 12.0f, static_cast<float>( y ) - 12.0f );
					const float st = cellStainDeposit( f.cellAt( x, y ) );
					const float lu = lumaOf( f.opticalAt( x, y ) );
					if ( r <= 1.6f ) {
						inSum += st;
						inLumaSum += lu;
						++inCount;
					} else if ( r >= 3.1f && r <= 4.1f ) {
						rimSum += st;
						rimLumaSum += lu;
						++rimCount;
					}
				}
			}
			outInteriorStain = inSum / std::max( inCount, 1 );
			outRimStain = rimSum / std::max( rimCount, 1 );
			outInteriorLuma = static_cast<float>( inLumaSum / std::max( inCount, 1 ) );
			outRimLuma = static_cast<float>( rimLumaSum / std::max( rimCount, 1 ) );
		};

		double inCr = 0.0, rimCr = 0.0;
		float inLumaCr = 0.0f, rimLumaCr = 0.0f;
		runCoffee( true, inCr, rimCr, inLumaCr, rimLumaCr );
		need( rimCr > 1.35 * inCr, "Deegan coffee-ring failed to concentrate solute at pinned rim" );
		need( rimLumaCr < inLumaCr, "Deegan coffee-ring rim should be optically darker than interior" );

		double inOff = 0.0, rimOff = 0.0;
		float inLumaOff = 0.0f, rimLumaOff = 0.0f;
		runCoffee( false, inOff, rimOff, inLumaOff, rimLumaOff );
		need( rimOff <= 1.05 * inOff, "Coffee-ring control with coffee-ring disabled should remain uniform" );
	}

	// 3B. Arterial blood red -> dark brown Bremmer oxidation + matte coagulation over time.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 8u, 8u );
		cfg.enableRivuletTransport = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstratePolishedStone,
								  SlfF3{ 0.78f, 0.75f, 0.70f } );
		f.setUniformForcing( 0.0f, 0.0f, 25.0f, 0.60f );
		f.depositCell( 2u, 4u, thermo::kLiquidSpeciesArterialBlood, 0.35e-3f, -1.0f, 0.0f );
		f.depositCell( 5u, 4u, thermo::kLiquidSpeciesArterialBlood, 0.35e-3f, -1.0f, 14400.0f );
		f.resolveOpticsCpu();

		const SurfaceLiquidOpticalState freshOpt = f.opticalAt( 2u, 4u );
		const SurfaceLiquidOpticalState agedOpt = f.opticalAt( 5u, 4u );
		need( freshOpt.albedoR > 0.20f && freshOpt.albedoR > 3.0f * freshOpt.albedoG,
			  "Fresh arterial blood must exhibit vivid arterial crimson reflectance" );
		need( agedOpt.albedoR < 0.50f * freshOpt.albedoR,
			  "Aged arterial blood (4 hr) must oxidize dark red -> brown via Bremmer kinetics" );
		need( agedOpt.roughness01 > freshOpt.roughness01 + 0.15f &&
				  agedOpt.clearcoatWeight01 < 0.35f * freshOpt.clearcoatWeight01,
			  "Aged coagulated blood must lose wet gloss and turn matte" );
	}

	// 3C. Oil Airy thin-film iridescence, non-evaporating persistence, low friction & Lekner-Dorf translucency.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 12u, 12u );
		cfg.enableRivuletTransport = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstratePaintedMetal,
								  SlfF3{ 0.45f, 0.45f, 0.45f } );
		f.setUniformForcing( 2.5f, 0.0f, 40.0f, 0.15f );

		// Thin oil slicks at 220 nm vs 420 nm for Airy thin-film interference check.
		f.depositCell( 2u, 2u, thermo::kLiquidSpeciesCrudeMotorOil, 220.0e-9f, -1.0f, 0.0f );
		f.depositCell( 4u, 2u, thermo::kLiquidSpeciesCrudeMotorOil, 420.0e-9f, -1.0f, 0.0f );
		f.resolveOpticsCpu();

		const SurfaceLiquidOpticalState oil220 = f.opticalAt( 2u, 2u );
		const SurfaceLiquidOpticalState oil420 = f.opticalAt( 4u, 2u );
		const float chroma220 =
			std::max( { oil220.iridescenceSpecR, oil220.iridescenceSpecG, oil220.iridescenceSpecB } ) -
			std::min( { oil220.iridescenceSpecR, oil220.iridescenceSpecG, oil220.iridescenceSpecB } );
		const float specDiff = std::fabs( oil220.iridescenceSpecR - oil420.iridescenceSpecR ) +
							   std::fabs( oil220.iridescenceSpecG - oil420.iridescenceSpecG ) +
							   std::fabs( oil220.iridescenceSpecB - oil420.iridescenceSpecB );
		need( chroma220 > 0.015f && specDiff > 0.02f,
			  "Crude motor oil failed Airy thin-film spectral iridescence" );

		// Persistence vs fresh water evaporation & low wet-slip friction.
		f.depositCell( 7u, 6u, thermo::kLiquidSpeciesCrudeMotorOil, 0.15e-3f, -1.0f, 0.0f );
		f.depositCell( 9u, 6u, thermo::kLiquidSpeciesFreshWater, 0.15e-3f, 0.0f, 0.0f );
		for ( int i = 0; i < 120; ++i ) {
			f.stepSubstepCpu( 0.1f );
		}
		f.resolveOpticsCpu();
		need( f.cellAt( 7u, 6u ).hFilmM > 0.99f * 0.15e-3f, "Crude motor oil must resist evaporation" );
		need( f.cellAt( 9u, 6u ).hFilmM < 0.05f * 0.15e-3f, "Fresh water control must evaporate" );
		need( f.opticalAt( 7u, 6u ).frictionMultiplier < 0.55f,
			  "Oil slick must produce low wet-slip friction override" );
		need( f.opticalAt( 7u, 6u ).clearcoatWeight01 > 0.75f, "Persistent oil must stay glossy" );
	}

	// 3D. Seawater efflorescence white salt crust, mud desiccation cracks & iron-gall ink washout resistance.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 12u, 12u );
		cfg.enableRivuletTransport = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateClaySoil,
								  SlfF3{ 0.25f, 0.23f, 0.21f } );
		f.setUniformForcing( 2.5f, 0.0f, 45.0f, 0.10f );
		f.depositCell( 3u, 3u, thermo::kLiquidSpeciesSeawaterBrine, 0.12e-3f, -1.0f, 0.0f );
		f.depositCell( 6u, 3u, thermo::kLiquidSpeciesMudSiltSlurry, 0.12e-3f, -1.0f, 0.0f );
		f.depositCell( 9u, 3u, thermo::kLiquidSpeciesIronGallInk, 0.12e-3f, 1.0f, 0.0f );

		for ( int i = 0; i < 120; ++i ) {
			f.stepSubstepCpu( 0.1f );
		}
		f.resolveOpticsCpu();

		const float dryStoneLuma = lumaOf( f.opticalAt( 1u, 1u ) );
		const SurfaceLiquidOpticalState saltOpt = f.opticalAt( 3u, 3u );
		need( cellCrustProgress( f.cellAt( 3u, 3u ) ) > 0.85f && lumaOf( saltOpt ) > dryStoneLuma + 0.25f,
			  "Drying seawater brine failed halite white efflorescence crust" );
		need( cellCrustProgress( f.cellAt( 6u, 3u ) ) > 0.70f && f.opticalAt( 6u, 3u ).roughness01 > 0.85f,
			  "Drying mud slurry failed desiccation crust roughness" );
		const float inkStain0 = cellStainDeposit( f.cellAt( 9u, 3u ) );
		need( inkStain0 > 0.08f, "Iron-gall ink failed forming permanent dried stain" );

		// Re-wet dried iron-gall ink briefly with water; permanent stain must resist washout.
		f.setUniformForcing( 0.0f, 0.0f, 20.0f, 1.0f );
		f.depositCell( 9u, 3u, thermo::kLiquidSpeciesFreshWater, 0.5e-3f, 0.0f, 0.0f );
		for ( int i = 0; i < 20; ++i ) {
			f.stepSubstepCpu( 0.5f );
		}
		need( cellStainDeposit( f.cellAt( 9u, 3u ) ) > 0.90f * inkStain0,
			  "Iron-gall ink stain washed away too easily" );
	}

	// 3E. Corrosive acid pit-etching on reactive limestone vs glass (persisting permanently after drying).
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 12u, 12u );
		cfg.enableRivuletTransport = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateLimestoneReactive,
								  SlfF3{ 0.70f, 0.68f, 0.62f } );
		// Place an impermeable glass cell for negative control.
		f.setCellGeometry( 8u, 4u,
						   makeSurfaceCellGeometry( SlfF3{ 0.70f, 0.68f, 0.62f }, kSubstrateImpermeableGlass,
													0.0f, 0.0f, -kSlfStdGravityMps2, 0.0f, 0.0f, 1.0f,
													kSlfGeomActive ) );
		f.setUniformForcing( 0.0f, 0.0f, 25.0f, 0.98f );
		f.depositCell( 4u, 4u, thermo::kLiquidSpeciesCorrosiveAcid, 0.5e-3f, -1.0f, 0.0f );
		f.depositCell( 8u, 4u, thermo::kLiquidSpeciesCorrosiveAcid, 0.5e-3f, -1.0f, 0.0f );

		// Single 60 Hz frame must advance acid etch cleanly without fixed-point stall.
		f.stepSubstepCpu( 1.0f / 60.0f );
		need( cellAcidEtch01( f.cellAt( 4u, 4u ) ) > 0.0f, "60 Hz acid etch step stalled to 0" );

		// 300 simulated seconds of acid exposure.
		for ( int i = 0; i < 600; ++i ) {
			f.stepSubstepCpu( 0.5f );
		}
		const float etchLime = cellAcidEtch01( f.cellAt( 4u, 4u ) );
		const float etchGlass = cellAcidEtch01( f.cellAt( 8u, 4u ) );
		need( etchLime > 0.05f && etchLime > 25.0f * etchGlass,
			  "Corrosive acid must pit-etch reactive limestone >> glass" );

		// Evaporate acid completely; etched pit roughness must remain permanently elevated.
		f.setUniformForcing( 3.0f, 0.0f, 60.0f, 0.05f );
		for ( int i = 0; i < 120; ++i ) {
			f.stepSubstepCpu( 0.25f );
		}
		f.resolveOpticsCpu();
		need( f.cellAt( 4u, 4u ).hFilmM < 1.0e-7f, "Acid did not finish drying for permanent etch check" );
		const PorousSubstrateDesc limeSub = makeBuiltinPorousSubstrate( kSubstrateLimestoneReactive );
		need( f.opticalAt( 4u, 4u ).roughness01 > limeSub.baseRoughness01 + 0.02f,
			  "Acid etch failed leaving permanent surface roughening after drying" );
	}

	std::printf(
		"[PASS] Suite 3: Deegan coffee-ring, Bremmer arterial blood red->brown aging, "
		"oil Airy iridescence & persistence, salt efflorescence, mud cracks & acid pit-etch verified\n" );
}

// ----------------------------------------------------------------------------
// Suite 4: PhysicalFieldBus Wind Shear, Thermal Boiling, Deposits & Synergies
// ----------------------------------------------------------------------------
void testPhysicalFieldBusCoupling() {
	fields::PhysicalFieldBusConfig busCfg{};
	fields::PhysicalFieldBus bus( busCfg );

	// 4A. Wind shear via VelocityAndPressurePort blowing liquid film downwind on flat surface.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 12u );
		cfg.enableEvaporationAndAging = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField windy;
		windy.initialize( cfg );
		windy.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ),
									  simd_make_float3( 1.0f, 0.0f, 0.0f ),
									  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateImpermeableGlass );
		windy.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesFreshWater, 1.0e-3f, 0.0f, 0.0f );

		SurfaceLiquidField calm;
		calm.initialize( cfg );
		calm.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
									 simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateImpermeableGlass );
		calm.depositCircle( 6.0f, 6.0f, 2.0f, thermo::kLiquidSpeciesFreshWater, 1.0e-3f, 0.0f, 0.0f );

		auto windProducer = []( void*, simd_float3, fields::VelocityPressureSample& out ) noexcept -> bool {
			out = fields::VelocityPressureSample{};
			out.velX = 16.0f;
			out.velY = 0.0f;
			out.velZ = 0.0f;
			out.mediumFlags = fields::kMediumGas;
			return true;
		};
		const fields::ProducerHandle hWind = bus.velocityPressure().registerProducer( windProducer, nullptr );
		need( hWind != fields::kInvalidProducerHandle, "Failed registering wind producer on PhysicalFieldBus" );

		windy.syncForcingFromBus( bus );
		for ( int i = 0; i < 40; ++i ) {
			windy.stepSubstepCpu( 0.02f );
			calm.stepSubstepCpu( 0.02f );
		}
		need( windy.centerOfMassU() > calm.centerOfMassU() + 1.2,
			  "PhysicalFieldBus VelocityAndPressurePort wind failed to shear film downwind" );
		(void)bus.velocityPressure().unregisterProducer( hWind );
	}

	// 4B. Thermal drying/boiling acceleration via ThermalAndPhasePort.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 24u, 8u );
		cfg.enableRivuletTransport = false;
		cfg.enablePorousSeepage = false;

		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateImpermeableGlass );
		f.depositCell( 4u, 4u, thermo::kLiquidSpeciesFreshWater, 0.5e-3f, 0.0f, 0.0f );
		f.depositCell( 18u, 4u, thermo::kLiquidSpeciesFreshWater, 0.5e-3f, 0.0f, 0.0f );

		auto thermalProducer = []( void*, simd_float3 wp, fields::ThermalSample& out ) noexcept -> bool {
			out = fields::ThermalSample{};
			if ( wp.x < 0.12f ) {
				out.temperatureK = 283.15f; // 10 C cool humid
				out.relativeHumidity01 = 0.90f;
			} else {
				out.temperatureK = 378.15f; // 105 C boiling dry
				out.relativeHumidity01 = 0.10f;
				out.thermalFlags = fields::kThermalBoiling;
			}
			return true;
		};
		const fields::ProducerHandle hTh = bus.thermalPhase().registerProducer( thermalProducer, nullptr );
		f.syncForcingFromBus( bus );
		for ( int i = 0; i < 20; ++i ) {
			f.stepSubstepCpu( 0.05f );
		}
		need( f.cellAt( 18u, 4u ).hFilmM < 0.05f * f.cellAt( 4u, 4u ).hFilmM,
			  "PhysicalFieldBus ThermalAndPhasePort heat failed to accelerate boiling evaporation" );
		(void)bus.thermalPhase().unregisterProducer( hTh );
	}

	// 4C. SurfaceDepositAndLiquidPort ingest/query, footing friction, sensory trail & porous feedback.
	{
		SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 16u, 16u );
		SurfaceLiquidField f;
		f.initialize( cfg );
		f.configurePlanarSurface( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
								  simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateLimestoneReactive );
		need( f.attachToBus( bus ) && f.isAttachedToBus(), "Failed attaching SurfaceLiquidField to bus" );

		bus.beginFrame();
		const simd_float3 bloodPos = f.patchFrame().cellWorldPosition( 5u, 5u, cfg.cellSizeM );
		fields::SurfaceDepositEventGpu dep{};
		dep.worldX = bloodPos.x;
		dep.worldY = bloodPos.y;
		dep.worldZ = bloodPos.z;
		dep.volumeMl = 0.20f; // 0.20 mL / (1 cm^2) = 2.0 mm film thickness
		dep.speciesAndFlags = fields::packSurfaceDepositMeta(
			fields::kLiquidSpeciesArterialBlood, fields::kDepositSourceWound, fields::kDepositFlagNone );
		dep.tempC = 37.0f;
		dep.soluteConcentration01 = 0.45f;
		need( bus.surfaceLiquid().pushSurfaceDeposit( dep ), "Failed pushing deposit to bus" );
		need( f.ingestBusDeposits( bus ) == 1u, "Failed ingesting bus deposit event" );
		f.resolveOpticsCpu();

		const fields::SurfaceLiquidSample smp = bus.surfaceLiquid().sampleSurfaceLiquid( bloodPos );
		need( smp.primarySpeciesId == fields::kLiquidSpeciesArterialBlood,
			  "Bus sample returned wrong species ID" );
		need( std::fabs( smp.filmThicknessMm - 2.0f ) < 0.05f, "Ingested deposit film thickness mismatch" );

		const float wetFric = bus.sampleEffectiveFootingFriction( 0.85f, bloodPos );
		need( wetFric < 0.55f, "Fresh blood on bus should reduce effective footing friction" );

		const fields::SensoryTrailEmission trail = bus.sampleSensoryTrail( bloodPos );
		need( trail.smellChemicalClass == fields::kSmellClassBlood && trail.smellIntensity01 > 0.1f,
			  "Sensory trail synergy failed detecting arterial blood scent" );

		// Porous substrate acid-etch feedback emitter check.
		struct FeedbackAcc {
			float etchTotal = 0.0f;
			uint32_t calls = 0u;
		} fbAcc;
		auto fbRecv = []( void* ctx, simd_float3, float acidEtchDelta, float, float ) noexcept {
			auto* a = static_cast<FeedbackAcc*>( ctx );
			a->etchTotal += acidEtchDelta;
			++a->calls;
		};
		const fields::ProducerHandle hFb = bus.porousSubstrate().registerFeedbackReceiver( fbRecv, &fbAcc );
		f.depositCell( 10u, 10u, thermo::kLiquidSpeciesCorrosiveAcid, 0.5e-3f, -1.0f, 0.0f );
		for ( int i = 0; i < 40; ++i ) {
			f.stepSubstepCpu( 0.5f );
		}
		need( f.emitBusSubstrateFeedback( bus ) > 0u && fbAcc.calls > 0u && fbAcc.etchTotal > 0.001f,
			  "PorousSubstratePort failed receiving acid etch feedback" );
		(void)bus.porousSubstrate().unregisterFeedbackReceiver( hFb );
		f.detachFromBus();
	}

	std::printf( "[PASS] Suite 4: PhysicalFieldBus wind shear, boiling thermal acceleration, "
				 "deposit ingestion, footing/sensory synergy & substrate feedback verified\n" );
}

// ----------------------------------------------------------------------------
// Suite 5: Live Apple Silicon Metal 3.1 GPU == CPU Parity & 0 Steady-State Allocs
// ----------------------------------------------------------------------------
void testMetalGpuParityAndZeroSteadyStateAllocs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
												 id<MTLLibrary> lib ) {
	SurfaceLiquidFieldConfig cfg = makeCompactTestConfig( 32u, 32u );
	cfg.substepsPerFrame = 2u;
	cfg.maxSubstepDtS = 0.05f;

	auto setupRichMultiPhysicsScene = [&]( SurfaceLiquidField& field ) {
		field.initialize( cfg );
		const float tilt = 22.0f * kSlfDegToRad;
		field.configurePlanarSurface(
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( std::cos( tilt ), 0.0f, -std::sin( tilt ) ),
			simd_make_float3( 0.0f, 1.0f, 0.0f ), kSubstrateOakWoodGrain, SlfF3{ 0.60f, 0.50f, 0.38f }, 0.25f );

		// Heterogeneous substrate zones: limestone strip + painted metal strip.
		for ( uint32_t y = 0u; y < 32u; ++y ) {
			for ( uint32_t x = 20u; x < 32u; ++x ) {
				const uint32_t subId = ( y < 16u ) ? kSubstrateLimestoneReactive : kSubstratePaintedMetal;
				field.setCellGeometry( x, y,
									   makeSurfaceCellGeometry( SlfF3{ 0.58f, 0.56f, 0.52f }, subId,
																kSlfStdGravityMps2 * std::sin( tilt ), 0.0f,
																-kSlfStdGravityMps2 * std::cos( tilt ), 0.0f,
																0.0f, 1.0f, kSlfGeomActive ) );
			}
		}

		// Spatially varying wind shear & temperature gradient.
		for ( uint32_t y = 0u; y < 32u; ++y ) {
			for ( uint32_t x = 0u; x < 32u; ++x ) {
				const float tx = static_cast<float>( x ) / 31.0f;
				field.setCellForcing(
					x, y,
					SurfaceCellForcing{ 4.0f + 8.0f * tx, -1.5f, 18.0f + 24.0f * tx, 0.70f - 0.50f * tx } );
			}
		}

		field.depositCircle( 8.0f, 8.0f, 2.5f, thermo::kLiquidSpeciesFreshWater, 1.8e-3f, 0.0f, 10.0f );
		field.depositCircle( 8.0f, 20.0f, 2.5f, thermo::kLiquidSpeciesArterialBlood, 1.5e-3f, -1.0f, 45.0f );
		field.depositCircle( 15.0f, 14.0f, 3.0f, thermo::kLiquidSpeciesCoffeeTannin, 0.35e-3f, 1.0f, 5.0f );
		field.depositCircle( 24.0f, 8.0f, 2.0f, thermo::kLiquidSpeciesCorrosiveAcid, 0.8e-3f, -1.0f, 0.0f );
		field.depositCircle( 24.0f, 24.0f, 2.0f, thermo::kLiquidSpeciesCrudeMotorOil, 320.0e-9f, -1.0f,
							 100.0f );
		field.depositCircle( 14.0f, 26.0f, 2.0f, thermo::kLiquidSpeciesSeawaterBrine, 0.4e-3f, -1.0f, 0.0f );
		field.resolveOpticsCpu();
	};

	SurfaceLiquidField cpuField;
	SurfaceLiquidField gpuReadbackField;
	setupRichMultiPhysicsScene( cpuField );
	setupRichMultiPhysicsScene( gpuReadbackField );

	SurfaceLiquidFieldGpuRunner gpuRunner;
	gpuRunner.init( gpu, queue, lib, cfg );
	gpuRunner.uploadFromField( gpuReadbackField );

	constexpr int kParitySubsteps = 25;
	constexpr float kParityDt = 0.04f;
	for ( int s = 0; s < kParitySubsteps; ++s ) {
		cpuField.stepSubstepCpu( kParityDt );
		(void)gpuRunner.stepSubstepGpu( kParityDt, s + 1 == kParitySubsteps );
	}
	cpuField.resolveOpticsCpu();
	gpuRunner.downloadToField( gpuReadbackField );

	need( !cpuField.hasAnyNonFinite(), "CPU field produced NaN/Inf in multi-physics parity run" );
	need( !gpuReadbackField.hasAnyNonFinite(), "GPU field produced NaN/Inf in multi-physics parity run" );

	float maxCellErr = 0.0f;
	float maxOptErr = 0.0f;
	const auto cpuCells = cpuField.cells();
	const auto gpuCells = gpuReadbackField.cells();
	const auto cpuOpt = cpuField.optical();
	const auto gpuOpt = gpuReadbackField.optical();

	for ( size_t i = 0u; i < cpuCells.size(); ++i ) {
		const SurfaceLiquidCell& a = cpuCells[i];
		const SurfaceLiquidCell& b = gpuCells[i];
		const SlfF2 va = unpackCellVelocity( a );
		const SlfF2 vb = unpackCellVelocity( b );

		const std::array<std::pair<float, float>, 9> cellPairs{ {
			{ a.hFilmM, b.hFilmM },
			{ a.hSubM, b.hSubM },
			{ a.ageSec, b.ageSec },
			{ a.soluteMassM, b.soluteMassM },
			{ va.x, vb.x },
			{ va.y, vb.y },
			{ cellStainDeposit( a ), cellStainDeposit( b ) },
			{ cellCrustProgress( a ), cellCrustProgress( b ) },
			{ cellAcidEtch01( a ), cellAcidEtch01( b ) },
		} };
		for ( const auto& pr : cellPairs ) {
			maxCellErr = std::max( maxCellErr, relOrAbsErr( pr.first, pr.second ) );
		}

		const SurfaceLiquidOpticalState& oa = cpuOpt[i];
		const SurfaceLiquidOpticalState& ob = gpuOpt[i];
		const std::array<std::pair<float, float>, 12> optPairs{ {
			{ oa.albedoR, ob.albedoR },
			{ oa.albedoG, ob.albedoG },
			{ oa.albedoB, ob.albedoB },
			{ oa.clearcoatWeight01, ob.clearcoatWeight01 },
			{ oa.iridescenceSpecR, ob.iridescenceSpecR },
			{ oa.iridescenceSpecG, ob.iridescenceSpecG },
			{ oa.iridescenceSpecB, ob.iridescenceSpecB },
			{ oa.roughness01, ob.roughness01 },
			{ oa.effectiveIor, ob.effectiveIor },
			{ oa.meniscusSlopeU, ob.meniscusSlopeU },
			{ oa.meniscusSlopeV, ob.meniscusSlopeV },
			{ oa.frictionMultiplier, ob.frictionMultiplier },
		} };
		for ( const auto& pr : optPairs ) {
			maxOptErr = std::max( maxOptErr, relOrAbsErr( pr.first, pr.second ) );
		}
	}

	need( maxCellErr < 1.0e-3f,
		  "CPU vs Metal GPU cell state parity exceeded 1e-3: maxCellErr=" + std::to_string( maxCellErr ) );
	need( maxOptErr < 1.0e-3f,
		  "CPU vs Metal GPU optical parity exceeded 1e-3: maxOptErr=" + std::to_string( maxOptErr ) );

	// Zero steady-state heap allocations proof across bus sync, deposit ingest, CPU step & GPU step.
	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	need( cpuField.attachToBus( bus ), "Attach to bus for steady-state alloc probe failed" );
	gpuRunner.publishGpuViewToBus( bus.surfaceLiquid() );
	need( fields::getGpuView( bus.surfaceLiquid() ).liquidSpeciesTable == gpuRunner.speciesBuffer(),
		  "GPU view publish to PhysicalFieldBus failed" );

	auto windFn = []( void*, simd_float3, fields::VelocityPressureSample& out ) noexcept -> bool {
		out.velX = 5.0f;
		return true;
	};
	const fields::ProducerHandle hW = bus.velocityPressure().registerProducer( windFn, nullptr );
	const simd_float3 probePos = cpuField.patchFrame().cellWorldPosition( 8u, 8u, cfg.cellSizeM );

	// Warmup two frames so Metal command-queue/driver caches are settled before steady-state measurement.
	for ( int warmup = 0; warmup < 2; ++warmup ) {
		@autoreleasepool {
			bus.beginFrame();
			fields::SurfaceDepositEventGpu ev{};
			ev.worldX = probePos.x;
			ev.worldY = probePos.y;
			ev.worldZ = probePos.z;
			ev.volumeMl = 0.002f;
			ev.speciesAndFlags = fields::packSurfaceDepositMeta(
				fields::kLiquidSpeciesFreshWater, fields::kDepositSourceRain, fields::kDepositFlagNone );
			(void)bus.surfaceLiquid().pushSurfaceDeposit( ev );
			(void)cpuField.ingestBusDeposits( bus );
			cpuField.syncForcingFromBus( bus );
			cpuField.stepCpu( 1.0f / 60.0f );
			(void)bus.surfaceLiquid().sampleSurfaceLiquid( probePos );
			gpuRunner.uploadForcingFromField( cpuField );
			(void)gpuRunner.stepFrameGpu( 1.0f / 60.0f );
		}
	}

	const NSUInteger gpuBytesBefore = [gpu currentAllocatedSize];
	const size_t runnerGpuBytesBefore = gpuRunner.residentGpuBytes();

	// Incident 5 steady-state zero-alloc proof: bracket all engine C++ hot-path calls inside
	// ScopedZeroAllocProbe while issuing the Metal command buffer outside (Apple's AGXMetal driver
	// performs internal per-command-buffer allocations) and assert zero GPU memory growth.
	uint64_t steadyAllocs = 0ull;
	for ( int frame = 0; frame < 20; ++frame ) {
		@autoreleasepool {
			{
				ScopedZeroAllocProbe probe;
				bus.beginFrame();
				fields::SurfaceDepositEventGpu ev{};
				ev.worldX = probePos.x;
				ev.worldY = probePos.y;
				ev.worldZ = probePos.z;
				ev.volumeMl = 0.002f;
				ev.speciesAndFlags = fields::packSurfaceDepositMeta(
					fields::kLiquidSpeciesFreshWater, fields::kDepositSourceRain, fields::kDepositFlagNone );
				(void)bus.surfaceLiquid().pushSurfaceDeposit( ev );
				(void)cpuField.ingestBusDeposits( bus );
				cpuField.syncForcingFromBus( bus );
				cpuField.stepCpu( 1.0f / 60.0f );
				(void)bus.surfaceLiquid().sampleSurfaceLiquid( probePos );
				gpuRunner.uploadForcingFromField( cpuField );
				steadyAllocs += probe.allocations();
			}
			(void)gpuRunner.stepFrameGpu( 1.0f / 60.0f );
		}
	}

	const NSUInteger gpuBytesAfter = [gpu currentAllocatedSize];
	const size_t runnerGpuBytesAfter = gpuRunner.residentGpuBytes();

	(void)bus.velocityPressure().unregisterProducer( hW );
	cpuField.detachFromBus();
	gpuRunner.shutdown();

	need( steadyAllocs == 0ull, "Steady-state SurfaceLiquidField loop performed heap allocations: " +
									std::to_string( steadyAllocs ) );
	need( runnerGpuBytesAfter == runnerGpuBytesBefore,
		  "Steady-state SurfaceLiquidField GPU runner resident bytes changed: " +
			  std::to_string( runnerGpuBytesBefore ) + " -> " + std::to_string( runnerGpuBytesAfter ) );
	need( gpuBytesAfter <= gpuBytesBefore,
		  "Steady-state SurfaceLiquidField GPU allocated bytes grew: " +
			  std::to_string( static_cast<unsigned long long>( gpuBytesBefore ) ) + " -> " +
			  std::to_string( static_cast<unsigned long long>( gpuBytesAfter ) ) );

	std::printf( "[PASS] Suite 5: Metal 3.1 strict -Werror compile + %d-step multi-physics CPU==GPU parity "
				 "(maxCellErr=%.2e, maxOptErr=%.2e < 1e-3), 0 NaN/Inf, 0 steady-state CPU allocs & 0 GPU "
				 "VRAM growth (%llu -> %llu B)\n",
				 kParitySubsteps, maxCellErr, maxOptErr, static_cast<unsigned long long>( gpuBytesBefore ),
				 static_cast<unsigned long long>( gpuBytesAfter ) );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "Metal GPU device unavailable" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Metal command queue unavailable" );

			const std::filesystem::path orraRoot = resolveOrraRoot();
			std::printf( "=== OrraMetal 3D SurfaceLiquidField Verification Suite (%s) ===\n",
						 gpu.name.UTF8String );

			id<MTLLibrary> lib = compileSurfaceLiquidMetalStrict( gpu, orraRoot );
			testAbiConfigZeroCostAndVram( gpu, queue, lib );
			testPlanarGravity( gpu, queue, lib );
			testTransportPinningRheologyAndAge();
			testAnisotropicWickingAndChromatography();
			testDryingCoffeeRingAgingOpticsAndAcidEtch();
			testPhysicalFieldBusCoupling();
			testMetalGpuParityAndZeroSteadyStateAllocs( gpu, queue, lib );

			std::printf( "ALL SURFACE LIQUID FIELD PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
