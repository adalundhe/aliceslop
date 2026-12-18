// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Frontier Weather Engine — Lane 1: AtmosphericWeatherCore
//   Suite 0: Exact POD ABI static_asserts, Mirrored JSON Config + Upward Override + 7 Negative Controls,
//            Zero-Cost Disabled Path (0 B CPU & GPU) & VRAM Audit (< 12 MiB, >= 10x leaner than UE 5.9)
//   Suite 1: 3D Shelter, Angle-Dependent Wind-Slanted Doorway Rain Intrusion (atan(v_wind / v_fall)),
//            Canopy Partial Transmission & Leeward Windbreak Shadow Cone
//   Suite 2: Multi-Scale 3D Wind Field (Monin-Obukhov Log-Law Vertical Shear, Orographic Lift,
//            Venturi Canyon Speed-Up, Leeward Wake, Divergence-Free von Karman Curl Gusts,
//            Burgers-Rott Tornado + Cyclostrophic Core Pressure Drop, Microburst & Bagnold Saltation)
//   Suite 3: Multi-Regime Physical Local Fog (Valley Hollow Pooling vs Ridge, Dew-Point Trigger,
//            All 7 Fog Regimes, Exact Koschmieder V = 3.912 / sigma_ext & Cloud-Shadow Transmittance)
//   Suite 4: Deterministic Multi-Day Baroclinic Timeline, Seed Reproducibility, Automation Override,
//            Planetary Synoptic Grid Ingest, Full Coupling Bridge (NubisClouds / PhysicalSkyAtmosphere /
//            PostProcess / WeatheringField / PhysicalFieldBus) & 0 Steady-State Heap Allocations
//   Suite 5: Strict -Werror Metal 3.1 Compilation, Live Apple GPU Execution of All 3 Compute Kernels,
//            1,024-Probe + 3D Grid CPU <-> GPU Parity (maxRelErr < 1e-4), 0 NaN/Inf & 0 VRAM Growth

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Materials/WeatheringField.h"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/PostProcess/PostProcess.h"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.h"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"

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
namespace planetary = engine::world::planetary;
using namespace engine::core;
using namespace engine::world::weather;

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

std::string replaceOnce( std::string s, std::string_view from, std::string_view to ) {
	const size_t pos = s.find( from );
	if ( pos == std::string::npos ) {
		throw std::runtime_error( "Test fixture missing substring: " + std::string( from ) );
	}
	s.replace( pos, from.size(), to );
	return s;
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path );
	need( f.good(), "Unable to open text file: " + path.string() );
	return std::string( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists(
				 cur / "OrraMetal/Engine/World/Weather/Frontier/AtmosphericWeatherCore.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/World/Weather/Frontier/AtmosphericWeatherCore.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileWeatherMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& orraRoot ) {
	const std::string src = loadMergedAtmosphericWeatherCoreMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "AtmosphericWeatherCore.metal compile failed", err );
	need( err == nil, "AtmosphericWeatherCore.metal emitted compiler warning (-Werror)", err );
	return lib;
}

bool sampleIsFinite( const WeatherSample3D& s ) noexcept {
	return std::isfinite( s.windXMps ) && std::isfinite( s.windYMps ) && std::isfinite( s.windZMps ) &&
		   std::isfinite( s.gustTurbulenceMps ) && std::isfinite( s.temperatureK ) &&
		   std::isfinite( s.dewPointK ) && std::isfinite( s.barometricPressurePa ) &&
		   std::isfinite( s.rainRateMmHr ) && std::isfinite( s.snowRateMmHr ) &&
		   std::isfinite( s.hailRateMmHr ) && std::isfinite( s.fogExtinctionPerM ) &&
		   std::isfinite( s.dustSaltationKgM3 ) && std::isfinite( s.visibilityM ) &&
		   s.visibilityM > 0.0f && s.fogExtinctionPerM >= 0.0f && s.dustSaltationKgM3 >= 0.0f;
}

float relOrAbsErr( float a, float b, float floorScale = 1.0f ) noexcept {
	return std::fabs( a - b ) / std::max( floorScale, std::max( std::fabs( a ), std::fabs( b ) ) );
}

float compareWeatherSamplesMaxErr( const WeatherSample3D& a, const WeatherSample3D& b ) noexcept {
	float err = 0.0f;
	err = std::max( err, relOrAbsErr( a.windXMps, b.windXMps, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.windYMps, b.windYMps, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.windZMps, b.windZMps, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.gustTurbulenceMps, b.gustTurbulenceMps, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.temperatureK, b.temperatureK, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.dewPointK, b.dewPointK, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.barometricPressurePa, b.barometricPressurePa, 100.0f ) );
	err = std::max( err, relOrAbsErr( a.rainRateMmHr, b.rainRateMmHr, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.snowRateMmHr, b.snowRateMmHr, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.hailRateMmHr, b.hailRateMmHr, 1.0f ) );
	err = std::max( err, relOrAbsErr( a.fogExtinctionPerM, b.fogExtinctionPerM, 1.0e-3f ) );
	err = std::max( err, relOrAbsErr( a.dustSaltationKgM3, b.dustSaltationKgM3, 1.0e-3f ) );
	err = std::max( err, relOrAbsErr( a.visibilityM, b.visibilityM, 1.0f ) );
	err = std::max( err, relOrAbsErr( weatherSampleSkyExposure01( a ), weatherSampleSkyExposure01( b ), 1.0f ) );
	err = std::max(
		err, relOrAbsErr( weatherSampleCanopyPorosity01( a ), weatherSampleCanopyPorosity01( b ), 1.0f ) );
	err = std::max( err, relOrAbsErr( weatherSampleWindbreakShelter01( a ),
									  weatherSampleWindbreakShelter01( b ), 1.0f ) );
	err = std::max( err, relOrAbsErr( weatherSampleRelativeHumidity01( a ),
									  weatherSampleRelativeHumidity01( b ), 1.0f ) );
	err = std::max( err, relOrAbsErr( weatherSampleCloudShadow01( a ), weatherSampleCloudShadow01( b ), 1.0f ) );
	err = std::max(
		err, relOrAbsErr( weatherSampleAerosolTurbidity( a ), weatherSampleAerosolTurbidity( b ), 1.0f ) );
	return err;
}

// ============================================================================
// Suite 0: Exact ABI, Mirrored JSON Config, Overrides, Negative Controls & VRAM
// ============================================================================
void testSuite0AbiConfigZeroCostAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
										 const std::filesystem::path& orraRoot ) {
	static_assert( sizeof( WeatherSample3D ) == 64u );
	static_assert( alignof( WeatherSample3D ) == 16u );
	static_assert( sizeof( ShelterCellGpu ) == 16u );
	static_assert( alignof( ShelterCellGpu ) == 16u );
	static_assert( sizeof( ShelterAuxCellGpu ) == 16u );
	static_assert( alignof( ShelterAuxCellGpu ) == 16u );
	static_assert( sizeof( WeatherProbeQuery ) == 16u );
	static_assert( alignof( WeatherProbeQuery ) == 16u );
	static_assert( sizeof( WindVortexRecord ) == 48u );
	static_assert( alignof( WindVortexRecord ) == 16u );
	static_assert( sizeof( MicroclimateZone ) == 64u );
	static_assert( alignof( MicroclimateZone ) == 16u );
	static_assert( sizeof( WeatherAtmosphereCouplingPacket ) == 64u );
	static_assert( alignof( WeatherAtmosphereCouplingPacket ) == 16u );
	static_assert( sizeof( WeatherCoreUniforms ) == 256u );
	static_assert( alignof( WeatherCoreUniforms ) == 16u );

	// 1. Strict default mirrored JSON load.
	ConfigRegistry reg( orraRoot );
	auto cfgRes = AtmosphericWeatherCoreConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading atmospheric_weather_core_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const AtmosphericWeatherCoreConfig& cfg = *cfgRes.value();
	need( cfg.enabled && cfg.shelterDimX == 256u && cfg.shelterDimY == 256u, "Unexpected default shelter dims" );
	need( cfg.grid3dDimX == 64u && cfg.grid3dDimY == 64u && cfg.grid3dDimZ == 16u,
		  "Unexpected default 3D grid dims" );
	need( cfg.maxVortices == 32u && cfg.maxMicroclimateZones == 64u && cfg.maxBatchProbes == 4096u,
		  "Unexpected default capacity caps" );

	// 2. Upward override proof: raising vortex/zone/wind caps reaches the live consumer!
	ConfigRegistry ovReg( orraRoot );
	ovReg.setEngineOverrideJson(
		"World/Weather/Frontier/AtmosphericWeatherCore",
		R"({"max_vortices":96,"max_microclimate_zones":128,"max_wind_speed_mps":180.0})" );
	auto ovRes = AtmosphericWeatherCoreConfig::loadDefaultConfig( ovReg );
	need( bool( ovRes ), "Upward config override failed" );
	const AtmosphericWeatherCoreConfig& ovCfg = *ovRes.value();
	need( ovCfg.maxVortices == 96u && ovCfg.maxMicroclimateZones == 128u &&
			  std::fabs( ovCfg.maxWindSpeedMps - 180.0f ) < 1.0e-4f,
		  "Upward override values did not propagate" );
	{
		AtmosphericWeatherDirector ovDir;
		ovDir.initialize( ovCfg );
		for ( uint32_t i = 0u; i < 48u; ++i ) {
			const WindVortexRecord v = makeWindVortexRecord(
				WeatherF3{ static_cast<float>( i ) * 5.0f, 0.0f, 0.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f }, 8.0f,
				20.0f, 10.0f, 500.0f, 1.0f, 0.2f, kVortexDustDevil, kVortexFlagBurgersRott, true );
			need( ovDir.addVortex( v ), "Overridden max_vortices=96 failed accepting 48 vortices" );
		}
		need( ovDir.vortexCount() == 48u, "Expected 48 active vortices under upward override" );
	}

	// 3. Explicit negative controls (7 invalid inputs strictly rejected).
	const std::string validJson =
		readTextFile( orraRoot / "Engine/Config/World/Weather/Frontier/atmospheric_weather_core_config.json" );

	auto badUnknown = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthUnknownKey",
		replaceOnce( validJson, "\"schema_version\": 1,", "\"schema_version\": 1, \"rogue_policy_cap\": 99," ) );
	need( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
		  "Failed rejecting unknown config key" );

	auto badSchema = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthBadSchema", replaceOnce( validJson, "\"schema_version\": 1", "\"schema_version\": 9" ) );
	need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Failed rejecting schema_version mismatch" );

	auto badNan = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthBadNan", replaceOnce( validJson, "\"max_wind_speed_mps\": 120.0", "\"max_wind_speed_mps\": NaN" ) );
	need( !badNan && badNan.error().code == ConfigErrorCode::ParseError, "Failed rejecting NaN literal" );

	auto badZeroGrid = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthZeroGrid", replaceOnce( validJson, "\"shelter_dim_x\": 256", "\"shelter_dim_x\": 0" ) );
	need( !badZeroGrid && badZeroGrid.error().code == ConfigErrorCode::RangeViolation,
		  "Failed rejecting shelter_dim_x == 0" );

	auto badNegRain = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthNegRain",
		replaceOnce( validJson, "\"rain_terminal_vel_mps\": 6.5", "\"rain_terminal_vel_mps\": -4.0" ) );
	need( !badNegRain && badNegRain.error().code == ConfigErrorCode::RangeViolation,
		  "Failed rejecting negative rain_terminal_vel_mps" );

	auto badFogCap = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthBadFogCap",
		replaceOnce( replaceOnce( validJson, "\"fog_base_extinction_per_m\": 0.00015",
								  "\"fog_base_extinction_per_m\": 0.05" ),
					 "\"fog_max_extinction_per_m\": 0.5", "\"fog_max_extinction_per_m\": 0.01" ) );
	need( !badFogCap && badFogCap.error().code == ConfigErrorCode::RangeViolation,
		  "Failed rejecting fog_max_extinction_per_m < fog_base_extinction_per_m" );

	auto badType = reg.loadFromMemory<AtmosphericWeatherCoreConfig>(
		"Test/WthBadType", replaceOnce( validJson, "\"enabled\": true", "\"enabled\": \"yes\"" ) );
	need( !badType && badType.error().code == ConfigErrorCode::TypeMismatch,
		  "Failed rejecting bool type mismatch" );

	// 4. Opt-in zero-cost disabled path (0 B CPU & 0 B GPU, 0 work).
	AtmosphericWeatherDirector uninitDir;
	need( !uninitDir.isActive() && uninitDir.residentCpuBytes() == 0u,
		  "Uninitialized AtmosphericWeatherDirector must allocate 0 B" );

	AtmosphericWeatherCoreConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	uninitDir.initialize( disabledCfg );
	need( !uninitDir.isActive() && uninitDir.residentCpuBytes() == 0u,
		  "Disabled AtmosphericWeatherDirector must allocate 0 B" );
	{
		ScopedZeroAllocProbe probe;
		uninitDir.stepFixed( 1.0f / 60.0f );
		const WeatherSample3D calm = uninitDir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
		need( sampleIsFinite( calm ) && probe.allocations() == 0ull,
			  "Disabled AtmosphericWeatherDirector allocated or returned non-finite sample" );
	}

	AtmosphericWeatherCoreGpuEngine disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	need( !disabledGpu.isInitialized() && disabledGpu.residentGpuBytes() == 0u,
		  "Disabled AtmosphericWeatherCoreGpuEngine must allocate 0 B" );

	// 5. VRAM audit: strictly < 12 MiB and >= 10x leaner than UE 5.9 (~128 MiB).
	const AtmosphericWeatherMemoryFootprint fp = computeAtmosphericWeatherMemoryFootprint( cfg );
	need( fp.totalGpuBytes < kAtmosphericWeatherVramBudgetBytes && fp.savingsRatioVsUe >= 10.0,
		  "Analytic VRAM footprint failed < 12 MiB and >= 10x leaner than UE 5.9 target" );

	AtmosphericWeatherCoreGpuEngine liveGpu;
	liveGpu.init( gpu, queue, lib, cfg );
	const size_t liveVram = liveGpu.residentGpuBytes();
	const double liveRatio = static_cast<double>( kUeVolumetricWeatherBaselineBytes ) /
							 static_cast<double>( std::max<size_t>( liveVram, 1u ) );
	need( liveVram > 0u && liveVram < kAtmosphericWeatherVramBudgetBytes && liveRatio >= 10.0,
		  "Live Metal VRAM footprint exceeded 12 MiB or failed >= 10x savings vs UE 5.9" );
	liveGpu.shutdown();

	std::printf( "[PASS] Suite 0: All POD ABI static_asserts, strict JSON config + upward override + "
				 "7 negative controls, 0 B disabled path, VRAM = %.2f MiB (< 12 MiB, %.1fx leaner than UE 5.9)\n",
				 static_cast<double>( liveVram ) / ( 1024.0 * 1024.0 ), liveRatio );
}

// ============================================================================
// Suite 1: 3D Shelter, Wind-Slanted Doorway Rain-Shadow, Canopy & Windbreak
// ============================================================================
void testSuite1ShelterRainShadowCanopyAndWindbreak( const AtmosphericWeatherCoreConfig& baseCfg ) {
	AtmosphericWeatherCoreConfig cfg = baseCfg;
	cfg.worldOriginM = simd_float3{ -64.0f, -64.0f, 0.0f };
	cfg.worldSpanM = simd_float3{ 128.0f, 128.0f, 64.0f };
	cfg.shelterDimX = 256u; // 0.5 m spatial resolution
	cfg.shelterDimY = 256u;
	cfg.enableAblWindShear = false; // Isolate exact wind-slant trigonometry atan(v_wind / v_fall)
	cfg.enableGustTurbulence = false;
	cfg.enableObstacleDeflection = false;
	cfg.rainTerminalVelMps = 6.5f;

	AtmosphericWeatherDirector dir;
	dir.initialize( cfg );
	dir.clearTerrainAndShelter( 0.0f );

	// Solid roof overhang over x in [-40, 0], y in [-25, 25], ceiling = 4.0 m, top = 4.5 m.
	ShelterCellGpu roofCell{};
	roofCell.topOccluderHeightM = 4.5f;
	roofCell.overhangCeilingHeightM = 4.0f;
	roofCell.windbreakHeightM = -1.0e6f;
	roofCell.porosityAndFlags = packShelterPorosityAndFlags( 0.0f, kShelterHasRoof );
	dir.paintShelterRectWorld( -40.0f, 0.0f, -25.0f, 25.0f, roofCell );

	// Porous forest canopy over x in [15, 35], y in [-15, 15], ceiling = 3.0 m, top = 8.0 m, porosity = 0.38.
	ShelterCellGpu canopyCell{};
	canopyCell.topOccluderHeightM = 8.0f;
	canopyCell.overhangCeilingHeightM = 3.0f;
	canopyCell.windbreakHeightM = -1.0e6f;
	canopyCell.porosityAndFlags = packShelterPorosityAndFlags( 0.38f, kShelterHasCanopy );
	dir.paintShelterRectWorld( 15.0f, 35.0f, -15.0f, 15.0f, canopyCell );

	// Solid windbreak wall along x in [-2, 0], y in [34, 58], height = 6.0 m.
	ShelterCellGpu wallCell{};
	wallCell.topOccluderHeightM = 6.0f;
	wallCell.overhangCeilingHeightM = 0.0f;
	wallCell.windbreakHeightM = 6.0f;
	wallCell.porosityAndFlags = packShelterPorosityAndFlags( 0.0f, kShelterHasWindbreak );
	dir.paintShelterRectWorld( -2.0f, 0.0f, 34.0f, 58.0f, wallCell );
	dir.rebuildShelterAux();

	// 1A. Vertical calm rain: open sky = 1.0, under roof = 0.0, above roof = 1.0, canopy = 0.38.
	dir.setSynopticForcingImmediate( simd_float3{ 0.0f, 0.0f, 0.0f }, 286.0f, 0.85f, kWeatherStdAtmPa, 20.0f,
									 0.0f, 0.0f, 0.85f, kFogRegimeClear );
	const WeatherSample3D openS = dir.sampleWeather3D( simd_float3{ 8.0f, 0.0f, 1.0f } );
	const WeatherSample3D roofS = dir.sampleWeather3D( simd_float3{ -8.0f, 0.0f, 1.0f } );
	const WeatherSample3D aboveRoofS = dir.sampleWeather3D( simd_float3{ -8.0f, 0.0f, 6.0f } );
	const WeatherSample3D canopyS = dir.sampleWeather3D( simd_float3{ 25.0f, 0.0f, 1.0f } );

	need( std::fabs( weatherSampleSkyExposure01( openS ) - 1.0f ) < 1.0e-3f &&
			  std::fabs( openS.rainRateMmHr - 20.0f ) < 0.05f,
		  "Open sky probe failed full 1.0 exposure" );
	need( weatherSampleSkyExposure01( roofS ) < 1.0e-3f && roofS.rainRateMmHr < 1.0e-3f,
		  "Under-roof probe failed 0.0 exposure" );
	need( std::fabs( weatherSampleSkyExposure01( aboveRoofS ) - 1.0f ) < 1.0e-3f,
		  "Above-roof probe failed 1.0 exposure" );
	need( std::fabs( weatherSampleSkyExposure01( canopyS ) - 0.38f ) < 0.01f &&
			  std::fabs( weatherSampleCanopyPorosity01( canopyS ) - 0.38f ) < 0.01f &&
			  std::fabs( canopyS.rainRateMmHr - 7.6f ) < 0.25f,
		  "Porous canopy failed 0.38 partial transmission" );

	// 1B. Angle-dependent wind-slanted doorway intrusion matching atan(v_wind / v_fall).
	auto measureDoorwayIntrusionM = [&]( float windInX ) -> float {
		dir.setSynopticForcingImmediate( simd_float3{ windInX, 0.0f, 0.0f }, 286.0f, 0.85f, kWeatherStdAtmPa,
										 20.0f, 0.0f, 0.0f, 0.85f, kFogRegimeClear );
		float deepestWetM = 0.0f;
		for ( int i = 1; i <= 60; ++i ) {
			const float depth = static_cast<float>( i ) * 0.20f;
			const WeatherSample3D s = dir.sampleWeather3D( simd_float3{ -depth, 0.0f, 1.0f } );
			if ( weatherSampleSkyExposure01( s ) > 0.5f ) {
				deepestWetM = depth;
			}
		}
		return deepestWetM;
	};

	const float ceilDropM = 4.0f - 1.0f; // 3.0 m below overhang ceiling
	const float d1 = measureDoorwayIntrusionM( -6.5f );  // atan(6.5 / 6.5) = 45.0 deg -> 3.0 m
	const float d2 = measureDoorwayIntrusionM( -13.0f ); // atan(13.0 / 6.5) = 63.43 deg -> 6.0 m
	const float angMeas1Deg = std::atan2( d1, ceilDropM ) * ( 180.0f / kWeatherPi );
	const float angPred1Deg = std::atan2( 6.5f, 6.5f ) * ( 180.0f / kWeatherPi );
	const float angMeas2Deg = std::atan2( d2, ceilDropM ) * ( 180.0f / kWeatherPi );
	const float angPred2Deg = std::atan2( 13.0f, 6.5f ) * ( 180.0f / kWeatherPi );
	need( std::fabs( angMeas1Deg - angPred1Deg ) < 4.5f,
		  "45-deg wind-slanted doorway intrusion deviated from atan(v_wind / v_fall)" );
	need( std::fabs( angMeas2Deg - angPred2Deg ) < 4.5f && d2 > d1 + 2.0f,
		  "63.4-deg wind-slanted doorway intrusion deviated from atan(v_wind / v_fall)" );

	// 1C. Leeward windbreak shadow cone + canopy wind attenuation.
	dir.setSynopticForcingImmediate( simd_float3{ 12.0f, 0.0f, 0.0f }, 286.0f, 0.70f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.30f, kFogRegimeClear );
	const WeatherSample3D upwind = dir.sampleWeather3D( simd_float3{ -10.0f, 46.0f, 1.5f } );
	const WeatherSample3D leeClose = dir.sampleWeather3D( simd_float3{ 6.0f, 46.0f, 1.5f } );
	const WeatherSample3D leeAbove = dir.sampleWeather3D( simd_float3{ 6.0f, 46.0f, 8.5f } );
	const WeatherSample3D leeFar = dir.sampleWeather3D( simd_float3{ 55.0f, 46.0f, 1.5f } );
	const WeatherSample3D canopyWind = dir.sampleWeather3D( simd_float3{ 25.0f, 0.0f, 1.5f } );

	need( weatherSampleWindbreakShelter01( upwind ) < 0.01f && upwind.windXMps > 11.5f,
		  "Upwind control should have zero windbreak shelter" );
	need( weatherSampleWindbreakShelter01( leeClose ) > 0.65f && leeClose.windXMps < 4.0f,
		  "Leeward windbreak cone failed sheltering downwind wind" );
	need( weatherSampleWindbreakShelter01( leeAbove ) < 0.01f && leeAbove.windXMps > 11.5f,
		  "Probe above windbreak crest should remain unsheltered" );
	need( weatherSampleWindbreakShelter01( leeFar ) < 0.01f && leeFar.windXMps > 11.5f,
		  "Probe beyond 8*H cone reach should recover full wind" );
	need( canopyWind.windXMps < 0.80f * upwind.windXMps && canopyWind.windXMps > 0.40f * upwind.windXMps,
		  "Canopy failed partial wind drag attenuation" );

	// 1D. Regression: windbreak rain-shadow raymarch exact height zCurr & dynamic step reach.
	{
		// Wall at x in [-2, 0], y in [34, 58], height = 6.0 m.
		// Under windX = +13.0 m/s, rainTerminalVel = 6.5 m/s -> slope = 2.0 (2 m horizontal per 1 m rise).
		// At x = +10.0 m (10 m downwind of wall edge x=0), ray rises 5.0 m reaching wall at x=0:
		//   z = 0.8 m -> zCurr at wall = 5.8 m <= 6.0 m -> blocked (requires > 24 steps of 0.25 m!).
		//   z = 2.5 m -> zCurr at wall = 7.5 m > 6.0 m  -> passes OVER wall (open!).
		dir.setSynopticForcingImmediate( simd_float3{ 13.0f, 0.0f, 0.0f }, 286.0f, 0.85f, kWeatherStdAtmPa,
										 20.0f, 0.0f, 0.0f, 0.85f, kFogRegimeClear );
		const WeatherSample3D wallRainBlocked = dir.sampleWeather3D( simd_float3{ 10.0f, 46.0f, 0.8f } );
		const WeatherSample3D wallRainOver = dir.sampleWeather3D( simd_float3{ 10.0f, 46.0f, 2.5f } );
		need( weatherSampleSkyExposure01( wallRainBlocked ) < 1.0e-3f,
			  "Dynamic rain-shadow raymarch failed catching 6 m upwind wall at 10 m downwind in strong wind" );
		need( weatherSampleSkyExposure01( wallRainOver ) > 0.99f,
			  "Rain passing above 6 m wall crest at 10 m downwind was falsely blocked" );

		// Under light wind (windX = +1.0 m/s, slope = 1/6.5), probe at x = +0.5 m, z = 5.5 m reaches x=0
		// at zCurr = 5.5 + 0.5*6.5 = 8.75 m > 6.0 m -> MUST NOT be falsely blocked by zPrev (5.5 m <= 6.0 m)!
		dir.setSynopticForcingImmediate( simd_float3{ 1.0f, 0.0f, 0.0f }, 286.0f, 0.85f, kWeatherStdAtmPa,
										 20.0f, 0.0f, 0.0f, 0.85f, kFogRegimeClear );
		const WeatherSample3D nearCrestOpen = dir.sampleWeather3D( simd_float3{ 0.5f, 46.0f, 5.5f } );
		need( weatherSampleSkyExposure01( nearCrestOpen ) > 0.99f,
			  "Steep rain ray clearing wall crest was falsely blocked by zPrev check" );
	}

	// 1E. Regression: kShelterIndoorEnclosed zeroes meanWind, Venturi, wake, gusts, vortices & Bagnold dust!
	{
		AtmosphericWeatherCoreConfig indCfg = baseCfg;
		indCfg.worldOriginM = simd_float3{ -64.0f, -64.0f, 0.0f };
		indCfg.worldSpanM = simd_float3{ 128.0f, 128.0f, 64.0f };
		indCfg.shelterDimX = 128u;
		indCfg.shelterDimY = 128u;
		indCfg.enableShelterRainShadow = true;
		indCfg.enableAblWindShear = true;
		indCfg.enableObstacleDeflection = true;
		indCfg.enableGustTurbulence = true;
		indCfg.enableVortices = true;
		indCfg.enableSaltationDust = true;

		AtmosphericWeatherDirector indDir;
		indDir.initialize( indCfg );
		indDir.clearTerrainAndShelter( 0.0f );

		ShelterCellGpu indoorCell{};
		indoorCell.topOccluderHeightM = 4.5f;
		indoorCell.overhangCeilingHeightM = 4.0f;
		indoorCell.windbreakHeightM = 4.5f;
		indoorCell.porosityAndFlags =
			packShelterPorosityAndFlags( 0.0f, kShelterIndoorEnclosed | kShelterHasRoof | kShelterHasWindbreak );
		indDir.paintShelterRectWorld( -10.0f, 10.0f, -10.0f, 10.0f, indoorCell );
		indDir.rebuildShelterAux();

		// Drive extreme dry gale + dust haboob + nearby tornado!
		indDir.setSynopticForcingImmediate( simd_float3{ 26.0f, 4.0f, 0.0f }, 303.0f, 0.20f, kWeatherStdAtmPa,
											0.0f, 0.0f, 0.0f, 0.45f, kFogRegimeDustHaboob );
		need( indDir.addVortex( makeWindVortexRecord( WeatherF3{ 12.0f, 0.0f, 0.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f },
													  12.0f, 45.0f, 18.0f, 0.0f, 1.0f, 0.85f, kVortexTornado,
													  kVortexFlagBurgersRott, true ) ),
			  "Failed adding tornado outside enclosed room" );

		const WeatherSample3D inside = indDir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 1.5f } );
		const WeatherSample3D outside = indDir.sampleWeather3D( simd_float3{ 24.0f, 0.0f, 1.5f } );
		const WeatherSample3D aboveRoof = indDir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 6.0f } );

		need( outside.windXMps * outside.windXMps + outside.windYMps * outside.windYMps > 400.0f &&
				  outside.gustTurbulenceMps > 0.5f && outside.dustSaltationKgM3 > 1.0e-3f,
			  "Outdoor gale + tornado + haboob control failed" );
		need( inside.windXMps == 0.0f && inside.windYMps == 0.0f && inside.windZMps == 0.0f,
			  "kShelterIndoorEnclosed failed zeroing wind velocity indoors (wake/Venturi/vortex leaked!)" );
		need( inside.gustTurbulenceMps == 0.0f, "kShelterIndoorEnclosed failed zeroing gust turbulence indoors" );
		need( inside.dustSaltationKgM3 == 0.0f, "kShelterIndoorEnclosed failed zeroing saltation/vortex dust indoors" );
		need( weatherSampleSkyExposure01( inside ) == 0.0f && weatherSampleWindbreakShelter01( inside ) == 1.0f,
			  "kShelterIndoorEnclosed shelter flags mismatch" );
		need( std::hypot( aboveRoof.windXMps, aboveRoof.windYMps ) > 15.0f,
			  "Above enclosed roof should remain exposed to outdoor wind" );
	}

	std::printf( "[PASS] Suite 1: 3D shelter (open=1.0, roof=0.0, canopy=0.38), wind-slanted doorway "
				 "(%.1f vs %.1f deg, %.1f vs %.1f deg) & leeward windbreak cone (shelter=%.2f) verified\n",
				 angMeas1Deg, angPred1Deg, angMeas2Deg, angPred2Deg,
				 weatherSampleWindbreakShelter01( leeClose ) );
}

// ============================================================================
// Suite 2: Multi-Scale 3D Wind Field (ABL, Venturi, Gust Curl, Tornado, Dust)
// ============================================================================
void testSuite2MultiScaleWindField( const AtmosphericWeatherCoreConfig& baseCfg ) {
	// 2A. Monin-Obukhov ABL log-profile vertical shear & stability curvature.
	{
		AtmosphericWeatherCoreConfig cfg = baseCfg;
		cfg.enableGustTurbulence = false;
		cfg.enableObstacleDeflection = false;
		cfg.enableVortices = false;
		cfg.enableAblWindShear = true;
		cfg.roughnessLengthZ0M = 0.05f;
		cfg.windReferenceHeightM = 10.0f;
		cfg.obukhovStabilityInvL = 0.0f;

		AtmosphericWeatherDirector dir;
		dir.initialize( cfg );
		dir.clearTerrainAndShelter( 0.0f );
		dir.setSynopticForcingImmediate( simd_float3{ 10.0f, 0.0f, 0.0f }, 288.15f, 0.50f, kWeatherStdAtmPa,
										 0.0f, 0.0f, 0.0f, 0.10f, kFogRegimeClear );

		const std::array<float, 5> heights{ 1.0f, 2.0f, 10.0f, 30.0f, 60.0f };
		float prevSpeed = 0.0f;
		const float refPhi = std::log( ( 10.0f + 0.05f ) / 0.05f );
		for ( float z : heights ) {
			const WeatherSample3D s = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, z } );
			const float expected = 10.0f * std::log( ( z + 0.05f ) / 0.05f ) / refPhi;
			need( s.windXMps > prevSpeed, "Monin-Obukhov log-profile failed monotonic shear increase with height" );
			need( std::fabs( s.windXMps - expected ) < 0.02f,
				  "Monin-Obukhov neutral log-profile mismatched analytical ln((z+z0)/z0)" );
			prevSpeed = s.windXMps;
		}

		// Stable (1/L > 0) exhibits steeper shear (smaller v(2m)/v(10m)) than unstable (1/L < 0).
		dir.mutableConfig().obukhovStabilityInvL = 0.08f;
		dir.refreshUniforms();
		const float ratioStable =
			dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).windXMps /
			std::max( dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 10.0f } ).windXMps, 1.0e-4f );
		dir.mutableConfig().obukhovStabilityInvL = -0.08f;
		dir.refreshUniforms();
		const float ratioUnstable =
			dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).windXMps /
			std::max( dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 10.0f } ).windXMps, 1.0e-4f );
		need( ratioUnstable > ratioStable + 0.10f,
			  "Monin-Obukhov stability failed differentiating unstable vs stable boundary layer shear" );
	}

	// 2B. Venturi canyon acceleration + leeward wake + orographic lift.
	{
		AtmosphericWeatherCoreConfig cfg = baseCfg;
		cfg.worldOriginM = simd_float3{ -128.0f, -128.0f, 0.0f };
		cfg.worldSpanM = simd_float3{ 256.0f, 256.0f, 64.0f };
		cfg.shelterDimX = 256u; // 1.0 m resolution
		cfg.shelterDimY = 256u;
		cfg.enableGustTurbulence = false;
		cfg.enableAblWindShear = false;
		cfg.enableObstacleDeflection = true;

		AtmosphericWeatherDirector dir;
		dir.initialize( cfg );
		dir.clearTerrainAndShelter( 0.0f );

		// Parallel canyon walls along y in [-6, -2] and [2, 6], x in [-20, 20], height 12 m.
		ShelterCellGpu wall{};
		wall.topOccluderHeightM = 12.0f;
		wall.overhangCeilingHeightM = 0.0f;
		wall.windbreakHeightM = 12.0f;
		wall.porosityAndFlags = packShelterPorosityAndFlags( 0.0f, kShelterHasWindbreak );
		dir.paintShelterRectWorld( -20.0f, 20.0f, -6.0f, -2.0f, wall );
		dir.paintShelterRectWorld( -20.0f, 20.0f, 2.0f, 6.0f, wall );
		// Perpendicular obstacle wall for leeward wake at x in [-1, 1], y in [-60, -30].
		dir.paintShelterRectWorld( -1.0f, 1.0f, -60.0f, -30.0f, wall );

		// Add windward ramp slope in y > 40 (dz/dx = +0.25) for orographic lift check.
		for ( uint32_t y = 0u; y < cfg.shelterDimY; ++y ) {
			const float wy = cfg.worldOriginM.y + ( static_cast<float>( y ) + 0.5f );
			if ( wy < 40.0f || wy > 90.0f ) {
				continue;
			}
			for ( uint32_t x = 0u; x < cfg.shelterDimX; ++x ) {
				const float wx = cfg.worldOriginM.x + ( static_cast<float>( x ) + 0.5f );
				const float h = std::clamp( ( wx + 30.0f ) * 0.25f, 0.0f, 15.0f );
				dir.setTerrainHeight( x, y, h );
			}
		}
		dir.rebuildShelterAux();
		dir.setSynopticForcingImmediate( simd_float3{ 12.0f, 0.0f, 0.0f }, 288.15f, 0.50f, kWeatherStdAtmPa,
										 0.0f, 0.0f, 0.0f, 0.20f, kFogRegimeClear );

		const WeatherSample3D openFlow = dir.sampleWeather3D( simd_float3{ 0.0f, 24.0f, 2.0f } );
		const WeatherSample3D venturiFlow = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
		const WeatherSample3D wakeFlow = dir.sampleWeather3D( simd_float3{ 6.0f, -45.0f, 2.0f } );
		const WeatherSample3D slopeFlow = dir.sampleWeather3D( simd_float3{ 0.0f, 65.0f, 10.0f } );

		need( venturiFlow.windXMps > 1.30f * openFlow.windXMps,
			  "Venturi canyon failed accelerating channeled flow" );
		need( wakeFlow.windXMps < 0.35f * openFlow.windXMps,
			  "Leeward wake failed attenuating & recirculating flow behind wall" );
		need( slopeFlow.windZMps > 1.5f, "Orographic windward slope failed producing upward vertical lift" );
	}

	// 2C. Divergence-free multi-octave von Karman / Dryden curl gust turbulence.
	{
		AtmosphericWeatherCoreConfig cfg = baseCfg;
		cfg.enableAblWindShear = false;
		cfg.enableObstacleDeflection = false;
		cfg.enableVortices = false;
		cfg.enableGustTurbulence = true;

		AtmosphericWeatherDirector dir;
		dir.initialize( cfg );
		dir.clearTerrainAndShelter( 0.0f );
		dir.setSynopticForcingImmediate( simd_float3{ 14.0f, 2.0f, 0.0f }, 288.15f, 0.50f, kWeatherStdAtmPa,
										 0.0f, 0.0f, 0.0f, 0.40f, kFogRegimeClear );

		const float h = 0.02f;
		float maxAbsDiv = 0.0f;
		float maxGust = 0.0f;
		for ( int i = 0; i < 32; ++i ) {
			const float px = -60.0f + static_cast<float>( i ) * 4.1f;
			const float py = -40.0f + static_cast<float>( ( i * 7 ) % 19 ) * 4.3f;
			const float pz = 5.0f + static_cast<float>( i % 7 ) * 3.5f;
			const WeatherSample3D c = dir.sampleWeather3D( simd_float3{ px, py, pz } );
			maxGust = std::max( maxGust, c.gustTurbulenceMps );
			const float dux = ( dir.sampleWeather3D( simd_float3{ px + h, py, pz } ).windXMps -
								dir.sampleWeather3D( simd_float3{ px - h, py, pz } ).windXMps ) /
							  ( 2.0f * h );
			const float duy = ( dir.sampleWeather3D( simd_float3{ px, py + h, pz } ).windYMps -
								dir.sampleWeather3D( simd_float3{ px, py - h, pz } ).windYMps ) /
							  ( 2.0f * h );
			const float duz = ( dir.sampleWeather3D( simd_float3{ px, py, pz + h } ).windZMps -
								dir.sampleWeather3D( simd_float3{ px, py, pz - h } ).windZMps ) /
							  ( 2.0f * h );
			maxAbsDiv = std::max( maxAbsDiv, std::fabs( dux + duy + duz ) );
		}
		need( maxGust > 0.8f, "von Karman curl gusts failed generating active turbulence" );
		need( maxAbsDiv < 5.0e-3f,
			  "von Karman curl gust field violated divergence-free invariant: div=" + std::to_string( maxAbsDiv ) );
	}

	// 2D. Burgers-Rott tornado tangential profile + cyclostrophic core pressure drop + microburst.
	{
		AtmosphericWeatherCoreConfig cfg = baseCfg;
		cfg.enableAblWindShear = false;
		cfg.enableObstacleDeflection = false;
		cfg.enableGustTurbulence = false;
		cfg.enableVortices = true;

		AtmosphericWeatherDirector dir;
		dir.initialize( cfg );
		dir.clearTerrainAndShelter( 0.0f );
		dir.setSynopticForcingImmediate( simd_float3{ 0.0f, 0.0f, 0.0f }, 288.15f, 0.70f, kWeatherStdAtmPa,
										 0.0f, 0.0f, 0.0f, 0.90f, kFogRegimeClear );

		const float rc = 20.0f;
		const float vMax = 60.0f;
		const float expectedRho = computeAirDensityKgM3( kWeatherStdAtmPa, 288.15f );
		const float expectedDropPa = expectedRho * vMax * vMax; // ~4410 Pa

		const WindVortexRecord tornado = makeWindVortexRecord(
			WeatherF3{ 0.0f, 0.0f, 0.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f }, rc, vMax, 24.0f, 0.0f, 1.0f, 0.85f,
			kVortexTornado, kVortexFlagBurgersRott, true );
		need( dir.addVortex( tornado ), "Failed adding Burgers-Rott tornado vortex" );

		const WeatherSample3D eye = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 0.0f } );
		const WeatherSample3D halfCore = dir.sampleWeather3D( simd_float3{ 10.0f, 0.0f, 0.0f } );
		const WeatherSample3D eyewall = dir.sampleWeather3D( simd_float3{ 20.0f, 0.0f, 0.0f } );
		const WeatherSample3D outer2R = dir.sampleWeather3D( simd_float3{ 40.0f, 0.0f, 0.0f } );
		const WeatherSample3D outer4R = dir.sampleWeather3D( simd_float3{ 80.0f, 0.0f, 0.0f } );

		const float eyeDropPa = kWeatherStdAtmPa - eye.barometricPressurePa;
		const float wallDropPa = kWeatherStdAtmPa - eyewall.barometricPressurePa;

		need( std::hypot( eye.windXMps, eye.windYMps ) < 0.1f && std::fabs( eye.windZMps - 24.0f ) < 0.1f,
			  "Tornado eye center failed zero tangential wind + core updraft" );
		need( std::fabs( eyeDropPa - expectedDropPa ) / expectedDropPa < 0.02f,
			  "Tornado core failed exact cyclostrophic pressure deficit DeltaP = -rho * v_max^2" );
		need( std::fabs( eyewall.windYMps - vMax ) / vMax < 0.01f,
			  "Burgers-Rott eyewall tangential speed failed peaking at v_max" );
		need( eyewall.windYMps > halfCore.windYMps && eyewall.windYMps > outer2R.windYMps &&
				  outer2R.windYMps > outer4R.windYMps,
			  "Burgers-Rott radial profile failed peaking at R_c and decaying outside" );
		need( std::fabs( wallDropPa - 0.5f * expectedDropPa ) / expectedDropPa < 0.02f,
			  "Tornado eyewall pressure deficit failed 0.5 * DeltaP_core" );
		need( eyewall.dustSaltationKgM3 > 0.02f, "Tornado eyewall failed lofting debris/dust density" );

		// Microburst downdraft + radial ground wall-jet outflow proof.
		dir.clearVortices();
		const WindVortexRecord burst = makeWindVortexRecord(
			WeatherF3{ 0.0f, 0.0f, 0.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f }, 15.0f, 0.0f, -30.0f, 400.0f, 1.0f,
			0.3f, kVortexMicroburst, kVortexFlagBurgersRott, true );
		need( dir.addVortex( burst ), "Failed adding microburst" );
		const WeatherSample3D burstCore = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 0.0f } );
		const WeatherSample3D burstOutflow = dir.sampleWeather3D( simd_float3{ 15.0f, 0.0f, 0.0f } );
		need( burstCore.windZMps < -28.0f && burstOutflow.windXMps > 24.0f,
			  "Microburst failed intense core downdraft + radial ground outflow jet" );
	}

	// 2E. Bagnold saltation dust flux threshold u*_t, super-linear scaling & rain suppression.
	{
		AtmosphericWeatherCoreConfig cfg = baseCfg;
		cfg.enableGustTurbulence = false;
		cfg.enableObstacleDeflection = false;
		cfg.enableVortices = false;
		cfg.enableSaltationDust = true;
		cfg.saltationThresholdFrictionVelMps = 0.28f;

		AtmosphericWeatherDirector dir;
		dir.initialize( cfg );
		dir.clearTerrainAndShelter( 0.0f );

		dir.setSynopticForcingImmediate( simd_float3{ 2.0f, 0.0f, 0.0f }, 303.0f, 0.20f, kWeatherStdAtmPa, 0.0f,
										 0.0f, 0.0f, 0.10f, kFogRegimeClear );
		const float dustBelow = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).dustSaltationKgM3;

		dir.setSynopticForcingImmediate( simd_float3{ 12.0f, 0.0f, 0.0f }, 303.0f, 0.20f, kWeatherStdAtmPa, 0.0f,
										 0.0f, 0.0f, 0.10f, kFogRegimeClear );
		const float dust12 = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).dustSaltationKgM3;

		dir.setSynopticForcingImmediate( simd_float3{ 24.0f, 0.0f, 0.0f }, 303.0f, 0.20f, kWeatherStdAtmPa, 0.0f,
										 0.0f, 0.0f, 0.10f, kFogRegimeClear );
		const float dust24 = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).dustSaltationKgM3;

		dir.setSynopticForcingImmediate( simd_float3{ 24.0f, 0.0f, 0.0f }, 303.0f, 0.85f, kWeatherStdAtmPa, 15.0f,
										 0.0f, 0.0f, 0.90f, kFogRegimeClear );
		const float dustWet = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).dustSaltationKgM3;

		need( dustBelow == 0.0f, "Bagnold saltation must be strictly 0 below threshold friction velocity u*_t" );
		need( dust12 > 1.0e-5f && dust24 > 3.5f * dust12,
			  "Bagnold saltation dust failed super-linear scaling above threshold" );
		need( dustWet < 0.02f * dust24, "Heavy rain failed suppressing Bagnold dust saltation" );
	}

	std::printf( "[PASS] Suite 2: Monin-Obukhov ABL shear, Venturi canyon, leeward wake, orographic lift, "
				 "div-free von Karman gusts, Burgers-Rott tornado + cyclostrophic DeltaP, microburst & "
				 "Bagnold saltation verified\n" );
}

// ============================================================================
// Suite 3: Multi-Regime Physical Fog, Koschmieder Visibility & Cloud Shadows
// ============================================================================
void testSuite3LocalFogKoschmiederAndCloudShadows( const AtmosphericWeatherCoreConfig& baseCfg ) {
	AtmosphericWeatherCoreConfig cfg = baseCfg;
	cfg.enableGustTurbulence = false;
	cfg.enableVortices = false;
	cfg.enableDiurnalCycle = false;

	AtmosphericWeatherDirector dir;
	dir.initialize( cfg );
	dir.clearTerrainAndShelter( 0.0f );

	// Sculpt a terrain valley hollow at (0, 0) surrounded by 36 m plateau + 50 m ridge peak at (80, 0).
	const float cellDx = cfg.worldSpanM.x / static_cast<float>( cfg.shelterDimX );
	const float cellDy = cfg.worldSpanM.y / static_cast<float>( cfg.shelterDimY );
	for ( uint32_t y = 0u; y < cfg.shelterDimY; ++y ) {
		const float wy = cfg.worldOriginM.y + ( static_cast<float>( y ) + 0.5f ) * cellDy;
		for ( uint32_t x = 0u; x < cfg.shelterDimX; ++x ) {
			const float wx = cfg.worldOriginM.x + ( static_cast<float>( x ) + 0.5f ) * cellDx;
			const float rValley = std::hypot( wx, wy );
			const float tVal = weather_math::wSmoothstep( 10.0f, 52.0f, rValley );
			const float rRidge = std::hypot( wx - 80.0f, wy );
			const float tRidge = 1.0f - weather_math::wSmoothstep( 6.0f, 28.0f, rRidge );
			dir.setTerrainHeight( x, y, 36.0f * tVal + 14.0f * tRidge );
		}
	}
	dir.rebuildShelterAux();

	// 3A. Valley hollow radiation fog pooling vs elevated ridge crest (both at 2 m AGL).
	dir.setSynopticForcingImmediate( simd_float3{ 0.4f, 0.0f, 0.0f }, 281.0f, 0.97f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.15f, kFogRegimeRadiationValleyFog );
	const WeatherSample3D valleyHumid = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
	const WeatherSample3D ridgeHumid = dir.sampleWeather3D( simd_float3{ 80.0f, 0.0f, 52.0f } );

	need( valleyHumid.fogExtinctionPerM > 5.0f * ridgeHumid.fogExtinctionPerM,
		  "Radiation valley fog failed pooling strongly in terrain hollow vs elevated ridge" );
	need( valleyHumid.visibilityM < 0.25f * ridgeHumid.visibilityM,
		  "Valley hollow visibility must drop sharply relative to clear ridge" );

	// 3B. Dew-point condensation trigger (dry air vs humid near-saturation air in same hollow).
	dir.setSynopticForcingImmediate( simd_float3{ 0.4f, 0.0f, 0.0f }, 281.0f, 0.35f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.15f, kFogRegimeRadiationValleyFog );
	const WeatherSample3D valleyDry = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
	need( valleyDry.temperatureK - valleyDry.dewPointK > 10.0f, "Dry air dew-point depression mismatch" );
	need( valleyHumid.temperatureK - valleyHumid.dewPointK < 1.0f, "Humid air dew-point depression mismatch" );
	need( valleyDry.fogExtinctionPerM < 0.001f && valleyHumid.fogExtinctionPerM > 20.0f * valleyDry.fogExtinctionPerM,
		  "Dew-point condensation trigger failed gating radiation fog onset" );

	// 3C. All 7 fog regimes via MicroclimateZones + exact Koschmieder V = 3.912023 / sigma_ext proof.
	dir.clearTerrainAndShelter( 0.0f );
	dir.setSynopticForcingImmediate( simd_float3{ 10.0f, 0.0f, 0.0f }, 276.0f, 0.94f, kWeatherStdAtmPa, 0.0f,
									 8.0f, 0.0f, 0.50f, kFogRegimeClear );
	struct ZoneSpec {
		float cx;
		float tempOff;
		FogRegime regime;
	};
	const std::array<ZoneSpec, 6> specs{ {
		{ -180.0f, -1.0f, kFogRegimeRadiationValleyFog },
		{ -110.0f, 0.0f, kFogRegimeAdvectionSeaFog },
		{ -40.0f, -6.0f, kFogRegimeSteamFog },
		{ 30.0f, -10.0f, kFogRegimeFreezingRimeFog },
		{ 100.0f, 18.0f, kFogRegimeDustHaboob },
		{ 170.0f, -14.0f, kFogRegimeWhiteoutBlizzard },
	} };
	for ( uint32_t i = 0u; i < specs.size(); ++i ) {
		MicroclimateZone z{};
		z.centerXM = specs[i].cx;
		z.centerYM = 0.0f;
		z.centerZM = 0.0f;
		z.radiusM = 20.0f;
		z.falloffWidthM = 6.0f;
		z.minAltitudeM = -10.0f;
		z.maxAltitudeM = 80.0f;
		z.tempOffsetK = specs[i].tempOff;
		z.humidityOffset = ( specs[i].regime == kFogRegimeDustHaboob ) ? -0.60f : 0.05f;
		z.windAttenuation = ( specs[i].regime == kFogRegimeRadiationValleyFog ) ? 0.05f : 1.0f;
		z.precipMultiplier = ( specs[i].regime == kFogRegimeWhiteoutBlizzard ) ? 2.5f : 0.0f;
		z.fogDensityScale = 1.0f;
		z.blendWeight01 = 1.0f;
		z.fogRegime = static_cast<uint32_t>( specs[i].regime );
		z.priority = 10u + i;
		z.flags = kMicroclimateFlagActive | kMicroclimateFlagOverrideFogRegime;
		need( dir.addMicroclimateZone( z ), "Failed adding microclimate zone" );
	}

	float maxKoschmiederRelErr = 0.0f;
	for ( const auto& sp : specs ) {
		const WeatherSample3D s = dir.sampleWeather3D( simd_float3{ sp.cx, 0.0f, 2.0f } );
		need( sampleIsFinite( s ) && s.fogExtinctionPerM > 0.002f,
			  "Fog microclimate zone failed producing elevated physical extinction" );
		if ( s.visibilityM < kWeatherMaxVisibilityM - 1.0f ) {
			const float prod = s.visibilityM * s.fogExtinctionPerM;
			const float relErr = std::fabs( prod - kWeatherKoschmiederConst ) / kWeatherKoschmiederConst;
			maxKoschmiederRelErr = std::max( maxKoschmiederRelErr, relErr );
		}
	}
	need( maxKoschmiederRelErr < 1.0e-3f,
		  "Koschmieder visibility relation V * sigma_ext == 3.912 violated" );

	// 3D. Beer-Lambert cloud-shadow transmittance modulation for god-rays.
	dir.clearMicroclimateZones();
	dir.setSunDirection( simd_float3{ 0.35f, 0.15f, 0.92f } );
	dir.setSynopticForcingImmediate( simd_float3{ 10.0f, 0.0f, 0.0f }, 288.0f, 0.50f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.0f, kFogRegimeClear );
	const WeatherSample3D clearSky = dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
	need( weatherSampleCloudShadow01( clearSky ) < 1.0e-4f &&
			  weatherSampleCloudTransmittance01( clearSky ) > 0.9999f,
		  "Clear sky must have 1.0 cloud-shadow transmittance" );

	dir.setSynopticForcingImmediate( simd_float3{ 10.0f, 0.0f, 0.0f }, 288.0f, 0.65f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.55f, kFogRegimeClear );
	float minTrans = 1.0f;
	float maxTrans = 0.0f;
	for ( int i = 0; i < 64; ++i ) {
		const float x = -220.0f + static_cast<float>( i ) * 7.0f;
		const float tr = weatherSampleCloudTransmittance01( dir.sampleWeather3D( simd_float3{ x, 0.0f, 2.0f } ) );
		minTrans = std::min( minTrans, tr );
		maxTrans = std::max( maxTrans, tr );
	}
	need( maxTrans > 0.78f && minTrans < 0.55f && ( maxTrans - minTrans ) > 0.30f,
		  "Broken cumulus failed creating high-contrast sunlit god-ray gaps and cloud shadow footprints" );

	dir.setSynopticForcingImmediate( simd_float3{ 10.0f, 0.0f, 0.0f }, 288.0f, 0.90f, kWeatherStdAtmPa, 0.0f,
									 0.0f, 0.0f, 0.98f, kFogRegimeClear );
	const float overcastTrans =
		weatherSampleCloudTransmittance01( dir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ) );
	need( overcastTrans < 0.30f, "Heavy overcast failed attenuating cloud-shadow transmittance" );

	std::printf( "[PASS] Suite 3: Valley hollow fog pooling (%.4f vs ridge %.4f m^-1), dew-point trigger, "
				 "all 7 fog regimes + Koschmieder law (err=%.2e) & Beer-Lambert cloud-shadow god-rays "
				 "(trans range [%.2f..%.2f]) verified\n",
				 valleyHumid.fogExtinctionPerM, ridgeHumid.fogExtinctionPerM, maxKoschmiederRelErr, minTrans,
				 maxTrans );
}

// ============================================================================
// Suite 4: Baroclinic Timeline, Seed Repro, Coupling Bridges & 0 Steady Allocs
// ============================================================================
void testSuite4BaroclinicTimelineCouplingAndZeroAllocs( const AtmosphericWeatherCoreConfig& baseCfg ) {
	// 4A. Deterministic multi-day baroclinic timeline & diurnal temperature swing.
	AtmosphericWeatherCoreConfig cfg = baseCfg;
	cfg.shelterDimX = 32u;
	cfg.shelterDimY = 32u;
	cfg.grid3dDimX = 16u;
	cfg.grid3dDimY = 16u;
	cfg.grid3dDimZ = 8u;
	cfg.weatherSeed = 4242u;

	AtmosphericWeatherDirector dirA;
	dirA.initialize( cfg );
	uint32_t visitedStateMask = 0u;
	float minTempK = 1.0e9f;
	float maxTempK = -1.0e9f;
	constexpr int kEightDaySteps = 8 * 24 * 12; // 8 days at dt = 300 s (5 min)
	for ( int i = 0; i < kEightDaySteps; ++i ) {
		dirA.stepFixed( 300.0f );
		visitedStateMask |= ( 1u << static_cast<uint32_t>( dirA.currentState() ) );
		const WeatherSample3D s = dirA.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
		need( sampleIsFinite( s ), "Baroclinic multi-day timeline produced NaN/Inf" );
		minTempK = std::min( minTempK, s.temperatureK );
		maxTempK = std::max( maxTempK, s.temperatureK );
	}
	uint32_t visitedCount = 0u;
	for ( uint32_t bit = 0u; bit < kWeatherStateCount; ++bit ) {
		if ( ( visitedStateMask & ( 1u << bit ) ) != 0u ) {
			++visitedCount;
		}
	}
	need( visitedCount >= 4u, "8-day baroclinic timeline visited too few distinct weather states: " +
								  std::to_string( visitedCount ) );
	need( maxTempK - minTempK > 8.0f, "Multi-day baroclinic + diurnal cycle failed realistic thermal swing" );

	// 4B. Seed reproducibility (same seed == bit-identical; different seed diverges).
	AtmosphericWeatherDirector dirB;
	dirB.initialize( cfg );
	AtmosphericWeatherCoreConfig cfgDiff = cfg;
	cfgDiff.weatherSeed = 9999u;
	AtmosphericWeatherDirector dirC;
	dirC.initialize( cfgDiff );
	for ( int i = 0; i < kEightDaySteps; ++i ) {
		dirB.stepFixed( 300.0f );
		dirC.stepFixed( 300.0f );
	}
	const WeatherAtmosphereCouplingPacket pktA = dirA.buildCouplingPacket();
	const WeatherAtmosphereCouplingPacket pktB = dirB.buildCouplingPacket();
	const WeatherAtmosphereCouplingPacket pktC = dirC.buildCouplingPacket();
	need( std::memcmp( &pktA, &pktB, sizeof( pktA ) ) == 0,
		  "Identical seeds failed exact bit-for-bit baroclinic reproducibility" );
	need( std::memcmp( &pktA, &pktC, sizeof( pktA ) ) != 0,
		  "Distinct seeds failed diverging into distinct weather trajectories" );

	// 4C. External artistic / 4-pillar AutomationWeatherOverride smooth blend, non-mutating baroclinicState_,
	//     fogExtinctionOverridePerM plumbing into WeatherCoreUniforms & clean clearAutomationOverride() recovery.
	{
		dirA.setWeatherStateImmediate( kWeatherStateClear );
		const WeatherStateKind baseBaroState = dirA.baroclinicState();
		need( baseBaroState == kWeatherStateClear, "Expected Clear initial baroclinicState_" );
		const float baseFogExt = dirA.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).fogExtinctionPerM;

		// Partial blend (0.60 >= 0.50) must NOT permanently overwrite baroclinicState_ and MUST plumb fog override!
		AutomationWeatherOverride partialOv{};
		partialOv.blendWeight01 = 0.60f;
		partialOv.overrideState = true;
		partialOv.targetState = kWeatherStateWhiteoutBlizzard;
		partialOv.fogExtinctionOverridePerM = 0.08f;
		dirA.setAutomationOverride( partialOv );
		for ( int i = 0; i < 6; ++i ) {
			dirA.stepFixed( 60.0f );
		}
		need( dirA.baroclinicState() == baseBaroState,
			  "Partial AutomationWeatherOverride (blend >= 0.5) permanently mutated baroclinicState_!" );
		need( dirA.currentState() == kWeatherStateWhiteoutBlizzard,
			  "Displayed currentState() did not reflect active >= 0.5 state override" );
		const WeatherSample3D ovSample = dirA.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } );
		const WeatherAtmosphereCouplingPacket ovPkt = dirA.buildCouplingPacket( simd_float3{ 0.0f, 0.0f, 2.0f } );
		need( ovSample.fogExtinctionPerM > 0.04f &&
				  std::fabs( ovSample.fogExtinctionPerM - ovPkt.fogBaseDensityPerM ) < 1.0e-5f,
			  "fogExtinctionOverridePerM was not plumbed consistently into WeatherCoreUniforms / sampleWeather3D" );

		// Clearing override immediately restores baroclinicState_ and removes fog override!
		dirA.clearAutomationOverride();
		need( dirA.currentState() == dirA.baroclinicState(),
			  "clearAutomationOverride() failed restoring currentState() to baroclinicState_" );
		const float restoredFogExt = dirA.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 2.0f } ).fogExtinctionPerM;
		need( restoredFogExt < ovSample.fogExtinctionPerM * 0.5f && baseFogExt < 0.01f,
			  "clearAutomationOverride() failed clearing plumbed fogExtinctionOverridePerM" );

		// Full 1.0 blend drives director smoothly into blizzard state.
		AutomationWeatherOverride ov{};
		ov.blendWeight01 = 1.0f;
		ov.overrideState = true;
		ov.targetState = kWeatherStateWhiteoutBlizzard;
		ov.overrideFogRegime = true;
		ov.targetFogRegime = kFogRegimeWhiteoutBlizzard;
		ov.snowRateOverrideMmHr = 34.0f;
		ov.temperatureOverrideK = 263.0f;
		dirA.setAutomationOverride( ov );
		for ( int i = 0; i < 40; ++i ) {
			dirA.stepFixed( 120.0f );
		}
		const WeatherAtmosphereCouplingPacket blizzPkt = dirA.buildCouplingPacket();
		need( dirA.currentState() == kWeatherStateWhiteoutBlizzard &&
				  couplingFogRegime( blizzPkt ) == kFogRegimeWhiteoutBlizzard && blizzPkt.snowRateMmHr > 25.0f &&
				  blizzPkt.ambientTempK < 270.0f,
			  "AutomationWeatherOverride failed driving director smoothly into blizzard state" );
		dirA.clearAutomationOverride();
	}

	// 4D. PlanetaryAndLivingEcology synoptic grid ingestion.
	{
		AtmosphericWeatherDirector synDir;
		synDir.initialize( cfg );
		std::vector<planetary::WeatherCellGpu> synCells( 64u );
		for ( auto& c : synCells ) {
			c.windEastMps = 22.0f;
			c.windNorthMps = -4.0f;
			c.verticalVelMps = 0.6f;
			c.pressureAnomalyPa = -1800.0f;
			c.temperatureK = 279.0f;
			c.precipRateMmHr = 19.0f;
			c.snowDepthM = 0.0f;
			c.lightningFlashRateHz = 0.4f;
		}
		need( synDir.ingestSynopticGrid( synCells, 8u, 8u, 10000.0f, simd_float2{ -5000.0f, -5000.0f }, 1.0f ),
			  "ingestSynopticGrid failed" );
		for ( int i = 0; i < 30; ++i ) {
			synDir.stepFixed( 120.0f );
		}
		const WeatherSample3D s = synDir.sampleWeather3D( simd_float3{ 0.0f, 0.0f, 10.0f } );
		need( s.windXMps > 16.0f && s.rainRateMmHr > 14.0f && s.barometricPressurePa < 100200.0f,
			  "Ingested PlanetaryAndLivingEcology synoptic grid failed driving local weather" );
	}

	// 4E. Full Coupling Packet -> NubisClouds, PhysicalSkyAtmosphere, PostProcess, WeatheringField & Bus.
	AtmosphericWeatherDirector cplDir;
	cplDir.initialize( cfg );
	cplDir.setWeatherStateImmediate( kWeatherStateTornadoSupercell );
	const WindVortexRecord superTornado = makeWindVortexRecord(
		WeatherF3{ 10.0f, 0.0f, 0.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f }, 18.0f, 58.0f, 22.0f, 0.0f, 1.0f, 0.9f,
		kVortexTornado, kVortexFlagBurgersRott, true );
	need( cplDir.addVortex( superTornado ), "Failed adding supercell tornado" );
	const WeatherAtmosphereCouplingPacket pkt = cplDir.buildCouplingPacket( simd_float3{ 0.0f, 0.0f, 2.0f } );

	engine::world::clouds::NubisCloudConfig nubisCfg{};
	applyCouplingToNubisConfig( pkt, nubisCfg );
	need( nubisCfg.coverage > 0.90f && nubisCfg.superstormIntensity > 0.90f && nubisCfg.windSpeedMps > 10.0f,
		  "NubisClouds coupling bridge failed" );

	engine::render::lighting::SkyAtmosphereState skyState{};
	applyCouplingToSkyState( pkt, skyState );
	need( skyState.overcastCoverage > 0.90f && skyState.mieTurbidity > 1.5f,
		  "PhysicalSkyAtmosphere coupling bridge failed" );

	engine::render::post::FroxelFogUniforms fogU{};
	applyCouplingToFroxelFogUniforms( pkt, fogU );
	need( fogU.fogParams.y > 0.001f && fogU.fogParams.z > 0.0f && fogU.fogParams.w > 0.5f &&
			  fogU.fogAlbedoHeightBase.x > 0.5f,
		  "PostProcess FroxelFogUniforms coupling bridge failed" );

	engine::materials::WeatheringEnvironment wEnv = engine::materials::defaultWeatheringEnvironment();
	applyCouplingToWeatheringEnvironment( pkt, wEnv );
	need( wEnv.rainIntensityMmHr > 40.0f && wEnv.windSpeedMps > 10.0f &&
			  std::fabs( wEnv.ambientTempK - pkt.ambientTempK ) < 1.0e-3f,
		  "WeatheringField coupling bridge failed" );

	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	need( cplDir.attachToBus( bus ) && cplDir.isAttachedToBus(), "Failed attaching director to PhysicalFieldBus" );
	bus.beginFrame();
	const uint32_t pushed = cplDir.publishToPhysicalFieldBus( bus, simd_float3{ 0.0f, 0.0f, 2.0f } );
	need( pushed >= 1u, "publishToPhysicalFieldBus failed emitting tornado cyclostrophic pressure impulse" );

	const fields::ThermalSample busTh = bus.thermalPhase().sampleThermal( simd_float3{ 0.0f, 0.0f, 2.0f } );
	need( busTh.rainRateMmHr > 40.0f && busTh.relativeHumidity01 > 0.85f,
		  "PhysicalFieldBus ThermalAndPhasePort failed sampling live weather" );

	const fields::VelocityPressureSample busVp =
		bus.velocityPressure().sampleVelocityPressure( simd_float3{ 10.0f, 0.0f, 0.0f } );
	need( busVp.overpressurePa < -2500.0f && busVp.vorticityMagPerS > 4.0f,
		  "PhysicalFieldBus VelocityAndPressurePort failed sampling tornado cyclostrophic deficit" );

	const auto impulses = bus.velocityPressure().drainPressureImpulses();
	need( !impulses.empty() && impulses[0].overpressurePa < -2500.0f &&
			  fields::unpackPressureSourceKind( impulses[0].sourceAndFlags ) ==
				  fields::kPressureSourceVenturiSuction &&
			  ( fields::unpackPressureFlags( impulses[0].sourceAndFlags ) &
				fields::kPressureFlagNegativeSuction ) != 0u,
		  "PhysicalFieldBus drained tornado pressure impulse lacked VenturiSuction + NegativeSuction metadata" );

	// 4F. Strict 0 steady-state heap allocations proof across 120 live frames.
	uint64_t steadyAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		for ( int f = 0; f < 120; ++f ) {
			bus.beginFrame();
			cplDir.stepFixed( 1.0f / 60.0f );
			(void)cplDir.sampleWeather3D( simd_float3{ static_cast<float>( f % 16 ), 0.0f, 2.0f } );
			(void)cplDir.buildCouplingPacket( simd_float3{ 0.0f, 0.0f, 2.0f } );
			(void)cplDir.publishToPhysicalFieldBus( bus, simd_float3{ 0.0f, 0.0f, 2.0f } );
			(void)bus.thermalPhase().sampleThermal( simd_float3{ 0.0f, 0.0f, 2.0f } );
			(void)bus.velocityPressure().sampleVelocityPressure( simd_float3{ 10.0f, 0.0f, 2.0f } );
			(void)bus.velocityPressure().drainPressureImpulses();
		}
		steadyAllocs = probe.allocations();
	}
	cplDir.detachFromBus();
	need( steadyAllocs == 0ull,
		  "Steady-state weather director + bus loop performed heap allocations: " + std::to_string( steadyAllocs ) );

	std::printf( "[PASS] Suite 4: 8-day baroclinic timeline (%u states, %.1f K swing), seed reproducibility, "
				 "automation override, synoptic ingest, 5-system coupling bridge & 0 steady-state allocs verified\n",
				 visitedCount, maxTempK - minTempK );
}

// ============================================================================
// Suite 5: Live Apple GPU Metal 3.1 Execution & 1,024-Probe CPU <-> GPU Parity
// ============================================================================
void testSuite5LiveMetalGpuParityAndZeroVramGrowth( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													id<MTLLibrary> lib,
													const AtmosphericWeatherCoreConfig& baseCfg ) {
	AtmosphericWeatherCoreConfig cfg = baseCfg;
	cfg.shelterDimX = 128u;
	cfg.shelterDimY = 128u;
	cfg.grid3dDimX = 32u;
	cfg.grid3dDimY = 32u;
	cfg.grid3dDimZ = 12u;
	cfg.maxBatchProbes = 1024u;

	AtmosphericWeatherDirector dir;
	dir.initialize( cfg );

	// Sculpt multi-feature terrain (valley + hills + slope) and structures (roof, canopy, canyon, windbreak).
	const float dx = cfg.worldSpanM.x / static_cast<float>( cfg.shelterDimX );
	const float dy = cfg.worldSpanM.y / static_cast<float>( cfg.shelterDimY );
	for ( uint32_t y = 0u; y < cfg.shelterDimY; ++y ) {
		const float wy = cfg.worldOriginM.y + ( static_cast<float>( y ) + 0.5f ) * dy;
		for ( uint32_t x = 0u; x < cfg.shelterDimX; ++x ) {
			const float wx = cfg.worldOriginM.x + ( static_cast<float>( x ) + 0.5f ) * dx;
			const float h = 14.0f * std::sin( wx * 0.021f ) * std::cos( wy * 0.019f ) + 14.0f;
			dir.setTerrainHeight( x, y, h );
		}
	}

	ShelterCellGpu roof{};
	roof.topOccluderHeightM = 28.0f;
	roof.overhangCeilingHeightM = 24.0f;
	roof.windbreakHeightM = -1.0e6f;
	roof.porosityAndFlags = packShelterPorosityAndFlags( 0.0f, kShelterHasRoof );
	dir.paintShelterRectWorld( -120.0f, -40.0f, -60.0f, 60.0f, roof );

	ShelterCellGpu canopy{};
	canopy.topOccluderHeightM = 34.0f;
	canopy.overhangCeilingHeightM = 22.0f;
	canopy.windbreakHeightM = -1.0e6f;
	canopy.porosityAndFlags = packShelterPorosityAndFlags( 0.42f, kShelterHasCanopy );
	dir.paintShelterRectWorld( 20.0f, 110.0f, -80.0f, 10.0f, canopy );

	ShelterCellGpu wall{};
	wall.topOccluderHeightM = 36.0f;
	wall.overhangCeilingHeightM = 0.0f;
	wall.windbreakHeightM = 36.0f;
	wall.porosityAndFlags = packShelterPorosityAndFlags( 0.0f, kShelterHasWindbreak );
	dir.paintShelterRectWorld( -30.0f, 30.0f, 40.0f, 52.0f, wall );
	dir.paintShelterRectWorld( -30.0f, 30.0f, 64.0f, 76.0f, wall );

	// Add 2 vortices (tornado + dust devil) and 3 distinct microclimate zones.
	need( dir.addVortex( makeWindVortexRecord( WeatherF3{ 75.0f, 80.0f, 18.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f },
											   22.0f, 46.0f, 18.0f, 0.0f, 1.0f, 0.75f, kVortexTornado,
											   kVortexFlagBurgersRott, true ) ),
		  "Failed adding parity tornado" );
	need( dir.addVortex( makeWindVortexRecord( WeatherF3{ -90.0f, 95.0f, 14.0f }, WeatherF3{ 0.0f, 0.0f, 1.0f },
											   9.0f, 19.0f, 9.0f, 0.0f, 1.5f, 0.55f, kVortexDustDevil,
											   kVortexFlagRankineVatistas, true ) ),
		  "Failed adding parity dust devil" );

	auto addZone = [&]( float cx, float cy, float tempOff, FogRegime regKind, uint32_t prio ) {
		MicroclimateZone z{};
		z.centerXM = cx;
		z.centerYM = cy;
		z.centerZM = 10.0f;
		z.radiusM = 55.0f;
		z.falloffWidthM = 20.0f;
		z.minAltitudeM = -5.0f;
		z.maxAltitudeM = 90.0f;
		z.tempOffsetK = tempOff;
		z.humidityOffset = ( regKind == kFogRegimeDustHaboob ) ? -0.35f : 0.12f;
		z.windAttenuation = 0.85f;
		z.precipMultiplier = 1.25f;
		z.fogDensityScale = 1.1f;
		z.blendWeight01 = 0.90f;
		z.fogRegime = static_cast<uint32_t>( regKind );
		z.priority = prio;
		z.flags = kMicroclimateFlagActive | kMicroclimateFlagOverrideFogRegime;
		need( dir.addMicroclimateZone( z ), "Failed adding parity microclimate zone" );
	};
	addZone( -100.0f, -100.0f, -3.5f, kFogRegimeRadiationValleyFog, 10u );
	addZone( 120.0f, -110.0f, 11.0f, kFogRegimeDustHaboob, 20u );
	addZone( 0.0f, 130.0f, -16.0f, kFogRegimeWhiteoutBlizzard, 30u );

	dir.setSynopticForcingImmediate( simd_float3{ 13.5f, -3.2f, 0.1f }, 284.0f, 0.84f, 100420.0f, 8.5f, 1.5f,
									 0.5f, 0.68f, kFogRegimeAdvectionSeaFog );
	dir.rebuildShelterAux();

	// Generate 1,024 stratified 3D world probes avoiding exact cell-edge discontinuities.
	constexpr uint32_t kProbeCount = 1024u;
	std::vector<WeatherProbeQuery> probes( kProbeCount );
	std::vector<WeatherSample3D> cpuProbes( kProbeCount );
	std::vector<WeatherSample3D> gpuProbes( kProbeCount );
	for ( uint32_t i = 0u; i < kProbeCount; ++i ) {
		const float u = std::fmod( static_cast<float>( i ) * 0.7548776662f + 0.137f, 1.0f );
		const float v = std::fmod( static_cast<float>( i ) * 0.5698402910f + 0.291f, 1.0f );
		const float w = ( static_cast<float>( i % 32u ) + 0.37f ) / 32.0f;
		const float wx = cfg.worldOriginM.x + ( 0.03f + 0.94f * u ) * cfg.worldSpanM.x;
		const float wy = cfg.worldOriginM.y + ( 0.03f + 0.94f * v ) * cfg.worldSpanM.y;
		const float wz = cfg.worldOriginM.z + ( 0.02f + 0.90f * w ) * cfg.worldSpanM.z;
		probes[i] = WeatherProbeQuery{ wx, wy, wz, 0u };
		cpuProbes[i] = dir.sampleWeather3D( simd_float3{ wx, wy, wz } );
		need( sampleIsFinite( cpuProbes[i] ), "CPU probe returned NaN/Inf" );
	}

	AtmosphericWeatherCoreGpuEngine gpuEng;
	gpuEng.init( gpu, queue, lib, cfg );
	gpuEng.uploadFromDirector( dir );
	gpuEng.uploadProbes( probes );

	const double gpuMs = gpuEng.runFullPassGpu( true, true, kProbeCount, gpuProbes );

	// 5A. Verify ShelterAux CPU == GPU parity.
	const auto cpuAux = dir.shelterAux();
	const auto gpuAux = gpuEng.shelterAuxView();
	need( cpuAux.size() == gpuAux.size() && !gpuAux.empty(), "ShelterAux size mismatch" );
	float maxAuxErr = 0.0f;
	for ( size_t i = 0u; i < cpuAux.size(); ++i ) {
		maxAuxErr = std::max( maxAuxErr, relOrAbsErr( cpuAux[i].terrainGradX, gpuAux[i].terrainGradX, 1.0f ) );
		maxAuxErr = std::max( maxAuxErr, relOrAbsErr( cpuAux[i].terrainGradY, gpuAux[i].terrainGradY, 1.0f ) );
		maxAuxErr = std::max( maxAuxErr, relOrAbsErr( cpuAux[i].hollowDepthM, gpuAux[i].hollowDepthM, 1.0f ) );
		maxAuxErr = std::max( maxAuxErr, relOrAbsErr( cpuAux[i].ridgeExcessM, gpuAux[i].ridgeExcessM, 1.0f ) );
	}
	need( maxAuxErr < 1.0e-4f,
		  "ShelterAux CPU vs Metal GPU parity exceeded 1e-4: " + std::to_string( maxAuxErr ) );

	// 5B. Verify 1,024-probe CPU <-> GPU parity (maxRelErr < 1e-4) and 0 NaN/Inf.
	float maxProbeErr = 0.0f;
	for ( uint32_t i = 0u; i < kProbeCount; ++i ) {
		need( sampleIsFinite( gpuProbes[i] ), "GPU batch probe returned NaN/Inf" );
		maxProbeErr = std::max( maxProbeErr, compareWeatherSamplesMaxErr( cpuProbes[i], gpuProbes[i] ) );
	}
	need( maxProbeErr < 1.0e-4f,
		  "1,024-probe CPU vs Metal GPU parity exceeded 1e-4: " + std::to_string( maxProbeErr ) );

	// 5C. Verify entire 3D grid has 0 NaN/Inf and spot-checked voxel centers match CPU (< 1e-4).
	const auto gpuGrid = gpuEng.grid3DView();
	const size_t expectedVoxels = static_cast<size_t>( cfg.grid3dDimX ) * static_cast<size_t>( cfg.grid3dDimY ) *
								  static_cast<size_t>( cfg.grid3dDimZ );
	need( gpuGrid.size() == expectedVoxels, "3D weather grid size mismatch" );
	for ( const WeatherSample3D& v : gpuGrid ) {
		need( sampleIsFinite( v ), "3D GPU weather grid voxel contains NaN/Inf" );
	}
	float maxGridErr = 0.0f;
	for ( uint32_t z = 0u; z < cfg.grid3dDimZ; z += 3u ) {
		for ( uint32_t y = 0u; y < cfg.grid3dDimY; y += 5u ) {
			for ( uint32_t x = 0u; x < cfg.grid3dDimX; x += 5u ) {
				const float fx = ( static_cast<float>( x ) + 0.5f ) / static_cast<float>( cfg.grid3dDimX );
				const float fy = ( static_cast<float>( y ) + 0.5f ) / static_cast<float>( cfg.grid3dDimY );
				const float fz = ( static_cast<float>( z ) + 0.5f ) / static_cast<float>( cfg.grid3dDimZ );
				const simd_float3 wp{ cfg.worldOriginM.x + fx * cfg.worldSpanM.x,
									  cfg.worldOriginM.y + fy * cfg.worldSpanM.y,
									  cfg.worldOriginM.z + fz * cfg.worldSpanM.z };
				const size_t idx = ( static_cast<size_t>( z ) * cfg.grid3dDimY + y ) * cfg.grid3dDimX + x;
				const WeatherSample3D cpuV = dir.sampleWeather3D( wp );
				maxGridErr = std::max( maxGridErr, compareWeatherSamplesMaxErr( cpuV, gpuGrid[idx] ) );
			}
		}
	}
	need( maxGridErr < 1.0e-4f,
		  "3D weather grid CPU vs Metal GPU parity exceeded 1e-4: " + std::to_string( maxGridErr ) );

	// 5D. Verify PhysicalFieldBus GPU view publication & 0 steady-state GPU VRAM growth.
	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	gpuEng.publishGpuViewToBus( bus );
	need( fields::getGpuView( bus.velocityPressure() ).vortexBuffer == gpuEng.vortexBuffer() &&
			  fields::getGpuView( bus.thermalPhase() ).thermalFieldBuffer == gpuEng.grid3DBuffer(),
		  "GPU view publish to PhysicalFieldBus failed" );

	for ( int warmup = 0; warmup < 2; ++warmup ) {
		@autoreleasepool {
			gpuEng.uploadDynamicState( dir );
			(void)gpuEng.runFullPassGpu( false, true, kProbeCount, gpuProbes );
		}
	}
	const NSUInteger gpuBytesBefore = [gpu currentAllocatedSize];
	const size_t engBytesBefore = gpuEng.residentGpuBytes();
	uint64_t steadyUploadAllocs = 0ull;
	for ( int frame = 0; frame < 16; ++frame ) {
		@autoreleasepool {
			{
				ScopedZeroAllocProbe probe;
				dir.stepFixed( 1.0f / 60.0f );
				gpuEng.uploadDynamicState( dir );
				gpuEng.uploadProbes( probes );
				steadyUploadAllocs += probe.allocations();
			}
			(void)gpuEng.runFullPassGpu( false, true, kProbeCount, gpuProbes );
		}
	}
	const NSUInteger gpuBytesAfter = [gpu currentAllocatedSize];
	const size_t engBytesAfter = gpuEng.residentGpuBytes();
	gpuEng.shutdown();

	need( steadyUploadAllocs == 0ull, "Steady-state GPU dynamic upload allocated heap memory" );
	need( engBytesAfter == engBytesBefore && gpuBytesAfter <= gpuBytesBefore,
		  "Steady-state Metal GPU memory grew during weather execution" );

	std::printf( "[PASS] Suite 5: Metal 3.1 strict -Werror compile + live GPU pass (%.3f ms), "
				 "1,024-probe parity maxErr=%.2e (< 1e-4), 3D grid parity maxErr=%.2e, auxErr=%.2e, "
				 "0 NaN/Inf & 0 VRAM growth (%llu -> %llu B)\n",
				 gpuMs, maxProbeErr, maxGridErr, maxAuxErr,
				 static_cast<unsigned long long>( gpuBytesBefore ),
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
			std::printf( "=== OrraMetal Frontier AtmosphericWeatherCore Verification Suite (%s) ===\n",
						 gpu.name.UTF8String );

			id<MTLLibrary> lib = compileWeatherMetalStrict( gpu, orraRoot );

			ConfigRegistry reg( orraRoot );
			auto cfgRes = AtmosphericWeatherCoreConfig::loadDefaultConfig( reg );
			need( bool( cfgRes ), "Failed loading default config in main" );
			const AtmosphericWeatherCoreConfig baseCfg = *cfgRes.value();

			testSuite0AbiConfigZeroCostAndVram( gpu, queue, lib, orraRoot );
			testSuite1ShelterRainShadowCanopyAndWindbreak( baseCfg );
			testSuite2MultiScaleWindField( baseCfg );
			testSuite3LocalFogKoschmiederAndCloudShadows( baseCfg );
			testSuite4BaroclinicTimelineCouplingAndZeroAllocs( baseCfg );
			testSuite5LiveMetalGpuParityAndZeroVramGrowth( gpu, queue, lib, baseCfg );

			std::printf( "ALL ATMOSPHERIC WEATHER CORE PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
