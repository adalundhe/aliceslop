// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Frontier Weather Engine — Lane 2: `PrecipitationSnowAndLensOptics.{h,hpp,metal}`:
//   Suite 0: Exact GPU POD ABI static_asserts, Mirrored Engine/Game JSON Config + Upward Overrides
//            + 6 Negative Controls, Zero-Cost Disabled Path (0 B CPU/GPU), VRAM < 10 MiB (>= 10x vs UE 5.9)
//   Suite 1: Precipitation Microphysics (Marshall-Palmer 1948 drop size distribution, Gunn-Kinzer 1949
//            terminal velocity oracle, Nakaya 1954 snow morphology across -3/-7/-11/-15 C,
//            ballistic hailstone drag, bounce, kinetic impulse J=mv(1+e) & PhysicalFieldBus triggers)
//   Suite 2: Deformable Snow, Wind-Drift Cornices, Glaze/Black-Ice Friction (<= 0.08) &
//            Degree-Day Thermal Melt Hydrology Conservation + PhysicalFieldBus Export
//   Suite 3: Camera-Lens Droplets (Bond-number pinning vs downward slide & trail, volume-conserving
//            collision merge, thin-lens refraction, sub-zero frost crystal growth & wiper clearance)
//   Suite 4: Physical Atmospheric Optics (Primary 42.0 deg red -> 40.6 deg violet rainbow,
//            inverted Secondary 50.6-53.6 deg rainbow, Alexander's dark band, Airy supernumerary
//            fringes, 22 deg & 46 deg hexagonal ice halos, parhelia sun dogs & vertical light pillars)
//   Suite 5: Live Metal 3.1 Strict -Werror Compile + All 5 GPU Compute Kernels CPU <-> GPU Parity
//            (maxErr < 1e-4), 0 Steady-State Heap Allocations, 0 GPU VRAM Growth, 0 NaN/Inf

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.hpp"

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
#include <iterator>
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

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	need( f.good(), "Unable to open file: " + path.string() );
	return std::string( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists(
				 cur / "OrraMetal/Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists(
				 cur / "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.h", ec ) ) {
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
	const std::string src = loadMergedPrecipitationSnowAndLensMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "PrecipitationSnowAndLensOptics.metal compile failed", err );
	need( err == nil, "PrecipitationSnowAndLensOptics.metal emitted compiler warning (-Werror)", err );
	return lib;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

// ----------------------------------------------------------------------------
// Suite 0: ABI static_asserts, Mirrored JSON Config, Upward Overrides,
//          6 Negative Controls, Zero-Cost Disabled Path & VRAM Audit
// ----------------------------------------------------------------------------
void testAbiConfigOverridesZeroCostAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
											const std::filesystem::path& orraRoot ) {
	// Exact GPU POD struct sizes & 16-byte alignment proofs.
	static_assert( sizeof( PrecipParticleGpu ) == 48u );
	static_assert( alignof( PrecipParticleGpu ) == 16u );
	static_assert( sizeof( SnowSurfaceCellGpu ) == 32u );
	static_assert( alignof( SnowSurfaceCellGpu ) == 16u );
	static_assert( sizeof( SnowDeformStampGpu ) == 32u );
	static_assert( alignof( SnowDeformStampGpu ) == 16u );
	static_assert( sizeof( LensDropletGpu ) == 32u );
	static_assert( alignof( LensDropletGpu ) == 16u );
	static_assert( sizeof( AtmosphericOpticsUniforms ) == 128u );
	static_assert( alignof( AtmosphericOpticsUniforms ) == 16u );
	static_assert( sizeof( PrecipStepUniforms ) == 160u );
	static_assert( alignof( PrecipStepUniforms ) == 16u );
	static_assert( sizeof( PrecipPhysicsParamsGpu ) == 96u );
	static_assert( sizeof( AtmosphericOpticsQueryGpu ) == 16u );
	static_assert( sizeof( AtmosphericOpticsSampleGpu ) == 32u );
	static_assert( sizeof( LensDropletRefractionSample ) == 32u );

	// Packing round-trip sanity checks.
	const SnowDeformStampGpu st =
		makeSnowDeformStamp( 1.0f, -2.0f, 0.5f, 0.3f, 0.1f, -3.5f, 4.25f, 0.55f, 25.0f, kSnowStampFootprint );
	const PslF2 stVel = snowStampVelXY( st );
	need( std::fabs( stVel.x - ( -3.5f ) ) < 1.0e-2f && std::fabs( stVel.y - 4.25f ) < 1.0e-2f,
		  "SnowDeformStampGpu velocity pack mismatch" );
	need( std::fabs( snowStampRimDisplaceRatio( st ) - 0.55f ) < 1.0e-3f, "SnowDeformStampGpu rim pack mismatch" );
	need( std::fabs( snowStampThermalMeltPulseK( st ) - 25.0f ) < 1.0e-1f,
		  "SnowDeformStampGpu thermal pack mismatch" );

	LensDropletGpu dr = makeLensDroplet( 0.4f, 0.6f, 1.5f, 0.12f, -0.34f, 0.35f, 0.275f, 0.125f, 3.5f );
	const PslF2 drVel = lensDropletVelocityUv( dr );
	need( std::fabs( drVel.x - 0.12f ) < 1.0e-3f && std::fabs( drVel.y - ( -0.34f ) ) < 1.0e-3f,
		  "LensDropletGpu velocity pack mismatch" );
	need( std::fabs( lensDropletPinningThreshold( dr ) - 0.35f ) < 1.0e-3f, "LensDropletGpu pin pack mismatch" );
	need( std::fabs( lensDropletTrailLengthUv( dr ) - 0.275f ) < 1.0e-4f, "LensDropletGpu trail pack mismatch" );

	// Engine/Config strict JSON loading + upward overrides + 6 negative controls.
	const std::filesystem::path engCfgPath =
		orraRoot / "Engine/Config/World/Weather/Frontier/precipitation_snow_and_lens_optics_config.json";
	const std::string engBytes = readFileBytes( engCfgPath );
	need( !engBytes.empty(), "Engine precipitation_snow_and_lens_optics_config.json is empty" );

	ConfigRegistry reg;
	auto engRes = PrecipitationSnowAndLensConfig::loadDefaultConfig( reg );
	need( bool( engRes ), "Failed loading Engine precipitation_snow_and_lens_optics_config.json: " +
							  ( engRes ? std::string{} : engRes.error().format() ) );
	const PrecipitationSnowAndLensConfig& cfg = *engRes.value();
	need( cfg.enabled && cfg.maxPrecipParticles == 32768u && cfg.snowGridDimX == 128u &&
			  cfg.snowGridDimY == 128u,
		  "Unexpected default weather config dimensions" );

	// Upward overrides proof: raise budgets well above defaults and verify engine honors them cleanly.
	std::string upwardJson = engBytes;
	upwardJson = replaceOnce( upwardJson, R"("max_precip_particles": 32768)", R"("max_precip_particles": 131072)" );
	upwardJson = replaceOnce( upwardJson, R"("snow_grid_dim_x": 128)", R"("snow_grid_dim_x": 256)" );
	upwardJson = replaceOnce( upwardJson, R"("snow_grid_dim_y": 128)", R"("snow_grid_dim_y": 256)" );
	upwardJson = replaceOnce( upwardJson, R"("max_deform_stamps": 256)", R"("max_deform_stamps": 1024)" );
	upwardJson = replaceOnce( upwardJson, R"("max_lens_droplets": 512)", R"("max_lens_droplets": 2048)" );
	upwardJson = replaceOnce( upwardJson, R"("max_optics_queries": 4096)", R"("max_optics_queries": 16384)" );
	auto upRes = reg.loadFromMemory<PrecipitationSnowAndLensConfig>( "Test/WeatherUpwardOverride", upwardJson );
	need( bool( upRes ), "Upward override config failed to load" );
	need( upRes.value()->maxPrecipParticles == 131072u && upRes.value()->snowGridDimX == 256u &&
			  upRes.value()->maxLensDroplets == 2048u && upRes.value()->maxOpticsQueries == 16384u,
		  "Upward override values were not applied" );

	// Negative Control 1: unknown key rejected via finishStrict().
	const size_t closeBrace = engBytes.rfind( '}' );
	need( closeBrace != std::string::npos, "Invalid JSON missing closing brace" );
	const std::string unknownKeyJson =
		engBytes.substr( 0u, closeBrace ) + R"(,"unexpected_weather_knob": 123})";
	auto neg1 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>( "Test/NegUnknownKey", unknownKeyJson );
	need( !neg1 && neg1.error().code == ConfigErrorCode::UnknownKey,
		  "Negative control 1 failed: unknown key accepted" );

	// Negative Control 2: schema_version mismatch rejected.
	auto neg2 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegSchema", replaceOnce( engBytes, R"("schema_version": 1)", R"("schema_version": 2)" ) );
	need( !neg2 && neg2.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Negative control 2 failed: wrong schema_version accepted" );

	// Negative Control 3: zero snow_grid_dim_x rejected.
	auto neg3 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegGridZero", replaceOnce( engBytes, R"("snow_grid_dim_x": 128)", R"("snow_grid_dim_x": 0)" ) );
	need( !neg3 && neg3.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 3 failed: zero snow_grid_dim_x accepted" );

	// Negative Control 4: physical density ordering violation (fresh >= compacted) rejected.
	auto neg4 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegDensity",
		replaceOnce( engBytes, R"("fresh_snow_density_kg_m3": 100.0)", R"("fresh_snow_density_kg_m3": 400.0)" ) );
	auto neg4b = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegDensityInv",
		replaceOnce(
			replaceOnce( engBytes, R"("fresh_snow_density_kg_m3": 100.0)", R"("fresh_snow_density_kg_m3": 400.0)" ),
			R"("compacted_snow_density_kg_m3": 550.0)", R"("compacted_snow_density_kg_m3": 350.0)" ) );
	need( bool( neg4 ) && !neg4b && neg4b.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 4 failed: inverted fresh/compacted snow density accepted" );

	// Negative Control 5: black_ice_friction >= dry_snow_friction rejected.
	auto neg5 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegFriction",
		replaceOnce(
			replaceOnce( engBytes, R"("black_ice_friction": 0.045)", R"("black_ice_friction": 0.24)" ),
			R"("dry_snow_friction": 0.55)", R"("dry_snow_friction": 0.20)" ) );
	need( !neg5 && neg5.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 5 failed: black_ice_friction >= dry_snow_friction accepted" );

	// Negative Control 6: type mismatch ("enabled": "yes") rejected.
	auto neg6 = reg.loadFromMemory<PrecipitationSnowAndLensConfig>(
		"Test/NegType", replaceOnce( engBytes, R"("enabled": true)", R"("enabled": "yes")" ) );
	need( !neg6 && neg6.error().code == ConfigErrorCode::TypeMismatch,
		  "Negative control 6 failed: non-boolean enabled accepted" );

	// Zero-cost disabled path: 0 CPU bytes & 0 GPU bytes when enabled == false.
	PrecipitationSnowAndLensConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	const PrecipitationSnowAndLensMemoryFootprint disabledMem =
		computePrecipitationSnowAndLensMemoryFootprint( disabledCfg );
	need( disabledMem.totalGpuBytes == 0u, "Disabled memory footprint must be 0 B" );

	PrecipitationSnowAndLensEngine disabledCpu( disabledCfg );
	need( !disabledCpu.isActive() && disabledCpu.allocatedCpuBytes() == 0u,
		  "Disabled CPU engine allocated non-zero memory" );
	PrecipitationSnowAndLensGpuEngine disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	need( !disabledGpu.isInitialized() && disabledGpu.residentGpuBytes() == 0u,
		  "Disabled GPU engine allocated non-zero VRAM" );

	// VRAM audit on default config: strictly < 10 MiB and >= 10x leaner than UE 5.9 (~128 MiB).
	const PrecipitationSnowAndLensMemoryFootprint mem =
		computePrecipitationSnowAndLensMemoryFootprint( cfg );
	need( mem.totalGpuBytes > 0u && mem.totalGpuBytes < 10u * 1024u * 1024u,
		  "Default GPU VRAM budget exceeded 10 MiB" );
	need( mem.savingsRatioVsUe >= 10.0, "VRAM savings ratio vs UE 5.9 must be >= 10x" );

	PrecipitationSnowAndLensGpuEngine liveGpu;
	liveGpu.init( gpu, queue, lib, cfg );
	const size_t residentBytes = liveGpu.residentGpuBytes();
	need( residentBytes > 0u && residentBytes < 10u * 1024u * 1024u,
		  "Live Metal resident VRAM exceeded 10 MiB" );
	const double liveRatio =
		static_cast<double>( kUePrecipSnowOpticsBaselineBytes ) / static_cast<double>( residentBytes );
	need( liveRatio >= 10.0, "Live Metal VRAM savings vs UE 5.9 < 10x" );
	liveGpu.shutdown();

	std::printf( "[PASS] Suite 0: ABI static_asserts (48/32/32/32/128/160 B), Engine JSON strict load "
				 "+ upward overrides + 6 negative controls, 0 B disabled path, VRAM=%.2f MiB "
				 "(%.1fx leaner than 128 MiB UE 5.9 baseline)\n",
				 static_cast<double>( residentBytes ) / ( 1024.0 * 1024.0 ), liveRatio );
}

// ----------------------------------------------------------------------------
// Suite 1: Precipitation Microphysics (Marshall-Palmer, Gunn-Kinzer, Nakaya, Hail)
// ----------------------------------------------------------------------------
void testPrecipitationMicrophysics() {
	// 1. Marshall-Palmer (1948): mean diameter strictly grows with rain rate R (mm/hr).
	const float dMean1 = marshallPalmerMeanDiameterMm( 1.0f );
	const float dMean10 = marshallPalmerMeanDiameterMm( 10.0f );
	const float dMean50 = marshallPalmerMeanDiameterMm( 50.0f );
	need( dMean1 > 0.20f && dMean10 > dMean1 * 1.5f && dMean50 > dMean10 * 1.3f,
		  "Marshall-Palmer analytic mean diameter failed to grow with rain rate" );

	// Monte-Carlo ensemble sample proof (2048 draws per rain rate).
	auto meanSampledDiam = []( float rateMmHr ) {
		double sum = 0.0;
		for ( uint32_t i = 0u; i < 2048u; ++i ) {
			const float u = psl_detail::pHash01( i * 97u + 13u );
			sum += static_cast<double>( sampleMarshallPalmerDiameterMm( u, rateMmHr, 0.25f, 6.0f ) );
		}
		return static_cast<float>( sum / 2048.0 );
	};
	const float sampleMean1 = meanSampledDiam( 1.0f );
	const float sampleMean10 = meanSampledDiam( 10.0f );
	const float sampleMean50 = meanSampledDiam( 50.0f );
	need( sampleMean1 < sampleMean10 && sampleMean10 < sampleMean50,
		  "Marshall-Palmer sampled drop diameter failed to grow monotonically with rain rate" );

	// 2. Gunn & Kinzer (1949) lab terminal velocity oracle across [0.5 .. 5.0 mm].
	struct GkOracle {
		float diamMm;
		float measuredMps;
	};
	const std::array<GkOracle, 6> gkData{ {
		{ 0.5f, 2.06f },
		{ 1.0f, 4.03f },
		{ 2.0f, 6.49f },
		{ 3.0f, 8.06f },
		{ 4.0f, 8.83f },
		{ 5.0f, 9.09f },
	} };
	float prevVt = 0.0f;
	float maxGkRelErr = 0.0f;
	for ( const GkOracle& pt : gkData ) {
		const float vt = gunnKinzerTerminalVelocityMps( pt.diamMm );
		const float relErr = std::fabs( vt - pt.measuredMps ) / pt.measuredMps;
		maxGkRelErr = std::max( maxGkRelErr, relErr );
		need( vt > prevVt, "Gunn-Kinzer velocity must be strictly increasing with diameter" );
		need( relErr < 0.03f, "Gunn-Kinzer terminal velocity deviated > 3% from 1949 oracle" );
		prevVt = vt;
	}

	// 3. Nakaya (1954) snow crystal morphology diagram transitions across -3, -7, -11, -15 C.
	const uint32_t kindMinus3 = nakayaSnowCrystalKind( kPslZeroCelsiusK - 3.0f, 0.15f );
	const uint32_t kindMinus7 = nakayaSnowCrystalKind( kPslZeroCelsiusK - 7.0f, 0.15f );
	const uint32_t kindMinus11 = nakayaSnowCrystalKind( kPslZeroCelsiusK - 11.0f, 0.15f );
	const uint32_t kindMinus15 = nakayaSnowCrystalKind( kPslZeroCelsiusK - 15.0f, 0.15f );
	need( kindMinus3 == kPrecipSnowPlate, "Nakaya -3 C should produce hexagonal plates" );
	need( kindMinus7 == kPrecipSnowColumn, "Nakaya -7 C should produce hollow columns/needles" );
	need( kindMinus11 == kPrecipSnowPlate, "Nakaya -11 C should produce plates" );
	need( kindMinus15 == kPrecipSnowDendrite, "Nakaya -15 C should produce stellar dendrites" );

	for ( uint32_t sk : { kPrecipSnowDendrite, kPrecipSnowPlate, kPrecipSnowColumn } ) {
		const float vtSnow = snowCrystalTerminalVelocityMps( sk, 3.0f );
		need( vtSnow >= 0.5f && vtSnow <= 1.5f, "Snow crystal terminal velocity outside [0.5, 1.5] m/s" );
	}

	// 4. Ballistic hailstone terminal velocity, kinetic impact impulse J=mv(1+e), bounce & bus trigger.
	const float rhoAir = airDensityKgM3AtTemp( 278.15f );
	const float vtGolfHail = hailTerminalVelocityMps( 40.0f, 0.50f, rhoAir );
	need( vtGolfHail > 26.0f && vtGolfHail < 30.5f,
		  "40 mm golf-ball hailstone terminal velocity outside physical ~28 m/s range" );

	PrecipitationSnowAndLensConfig cfg{};
	cfg.maxPrecipParticles = 16u;
	cfg.snowGridDimX = 16u;
	cfg.snowGridDimY = 16u;
	cfg.snowCellSizeM = 1.0f;
	PrecipitationSnowAndLensEngine eng( cfg );
	eng.fillSnowShelter( 1.0f );
	eng.fillSnowTerrainHeight( 0.0f );
	// Mark cell (2, 2) at world (-5.5, -5.5) as sheltered roof (exposure = 0.0).
	eng.setSnowShelterCell( 2u, 2u, 0.0f );

	PrecipStepUniforms step = makeDefaultStepUniforms( cfg );
	step.dtS = 1.0f / 60.0f;
	step.temperatureK = 278.15f;
	step.hailRestitution = 0.40f;
	step.flags = kPrecipStepFlagPrecipitation; // Disable auto-respawn to inspect bounce & impulse.

	// Particle 0: 30 mm hailstone just above ground descending at 22 m/s.
	PrecipParticleGpu hail{};
	hail.posX = 0.5f;
	hail.posY = 0.5f;
	hail.posZ = 0.15f;
	hail.diameterMm = 30.0f;
	hail.velX = 2.0f;
	hail.velY = 0.0f;
	hail.velZ = -22.0f;
	hail.massKg = precipHydrometeorMassKg( kPrecipHail, 30.0f );
	hail.ageLifeSec = 1.0f;
	hail.kindAndFlags = packPrecipKindAndFlags( kPrecipHail, kPrecipFlagActive );
	eng.setParticle( 0u, hail );

	// Particle 1: 3 mm raindrop impacting open sky.
	PrecipParticleGpu rainOpen{};
	rainOpen.posX = 2.5f;
	rainOpen.posY = 2.5f;
	rainOpen.posZ = 0.05f;
	rainOpen.diameterMm = 3.0f;
	rainOpen.velZ = -8.0f;
	rainOpen.massKg = precipHydrometeorMassKg( kPrecipRain, 3.0f );
	rainOpen.ageLifeSec = 1.0f;
	rainOpen.kindAndFlags = packPrecipKindAndFlags( kPrecipRain, kPrecipFlagActive );
	eng.setParticle( 1u, rainOpen );

	// Particle 2: raindrop inside sheltered cell (2, 2) -> world (-5.5, -5.5).
	PrecipParticleGpu rainSheltered = rainOpen;
	rainSheltered.posX = step.snowOriginX + 2.5f * cfg.snowCellSizeM;
	rainSheltered.posY = step.snowOriginY + 2.5f * cfg.snowCellSizeM;
	rainSheltered.posZ = 3.0f;
	eng.setParticle( 2u, rainSheltered );

	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	eng.stepPrecipitationCpu( step, &bus );

	const PrecipParticleGpu hailAfter = eng.particles()[0];
	need( ( precipParticleFlags( hailAfter ) & ( kPrecipFlagImpacted | kPrecipFlagBounced ) ) ==
			  ( kPrecipFlagImpacted | kPrecipFlagBounced ),
		  "Hailstone failed to register impact & bounce" );
	need( hailAfter.velZ > 7.5f, "Hailstone failed to rebound upward after ground impact" );
	need( eng.lastStepHailImpacts() == 1u, "Expected 1 hail impact event" );
	const double expectedJ =
		static_cast<double>( hailImpactImpulseNs( hail.massKg, 22.0f, step.hailRestitution ) );
	need( std::fabs( eng.lastStepHailImpulseTotalNs() - expectedJ ) / expectedJ < 0.05,
		  "Hailstone kinetic impulse J deviated from m*v*(1+e)" );

	const auto pressureEvents = bus.velocityPressure().drainPressureImpulses();
	need( pressureEvents.size() == 1u && pressureEvents[0].overpressurePa > 1000.0f,
		  "Hail impact failed to emit PhysicalFieldBus PressureImpulseEventGpu" );

	const auto depositEvents = bus.surfaceLiquid().drainSurfaceDeposits();
	need( depositEvents.size() == 1u && depositEvents[0].volumeMl > 0.0f,
		  "Open-sky raindrop failed to emit PhysicalFieldBus SurfaceDepositEventGpu" );

	const PrecipParticleGpu shelteredAfter = eng.particles()[2];
	need( ( precipParticleFlags( shelteredAfter ) & kPrecipFlagSheltered ) != 0u &&
			  ( precipParticleFlags( shelteredAfter ) & kPrecipFlagActive ) == 0u,
		  "Sheltered raindrop failed shelter clamping" );

	// 5. Regression: Pre-respawn impact telemetry with kPrecipStepFlagAutoRespawn ENABLED!
	{
		PrecipitationSnowAndLensEngine respawnEng( cfg );
		respawnEng.fillSnowShelter( 1.0f );
		respawnEng.fillSnowTerrainHeight( 0.0f );

		PrecipStepUniforms rStep = makeDefaultStepUniforms( cfg );
		rStep.dtS = 1.0f / 60.0f;
		rStep.temperatureK = 280.15f;
		rStep.rainRateMmHr = 12.0f;
		rStep.hailRateMmHr = 4.0f;
		rStep.hailRestitution = 0.40f;
		rStep.flags = kPrecipStepFlagPrecipitation | kPrecipStepFlagAutoRespawn;

		// Raindrop about to hit ground at (3.25, -1.75, 0.0) with d=4.0 mm -> respawns to ceiling (~28 m).
		PrecipParticleGpu rDrop{};
		rDrop.posX = 3.25f;
		rDrop.posY = -1.75f;
		rDrop.posZ = 0.04f;
		rDrop.diameterMm = 4.0f;
		rDrop.velX = 0.0f;
		rDrop.velY = 0.0f;
		rDrop.velZ = -8.8f;
		rDrop.massKg = precipHydrometeorMassKg( kPrecipRain, 4.0f );
		rDrop.ageLifeSec = 1.0f;
		rDrop.kindAndFlags = packPrecipKindAndFlags( kPrecipRain, kPrecipFlagActive );
		respawnEng.setParticle( 0u, rDrop );

		// Already-bounced hailstone about to hit ground at (-2.0, 4.0, 0.0) with d=25.0 mm -> respawns to ceiling.
		PrecipParticleGpu h2{};
		h2.posX = -2.0f;
		h2.posY = 4.0f;
		h2.posZ = 0.05f;
		h2.diameterMm = 25.0f;
		h2.velX = 0.0f;
		h2.velY = 0.0f;
		h2.velZ = -16.0f;
		h2.massKg = precipHydrometeorMassKg( kPrecipHail, 25.0f );
		h2.ageLifeSec = 2.0f;
		h2.kindAndFlags = packPrecipKindAndFlags( kPrecipHail, kPrecipFlagActive | kPrecipFlagBounced );
		respawnEng.setParticle( 1u, h2 );

		fields::PhysicalFieldBus rBus( fields::PhysicalFieldBusConfig{} );
		rBus.beginFrame();
		respawnEng.stepPrecipitationCpu( rStep, &rBus );

		// Both particles must have respawned at ceiling height (~28 m), NOT stayed on ground.
		need( respawnEng.particles()[0].posZ > 20.0f, "Auto-respawn raindrop did not respawn at ceiling" );
		need( respawnEng.particles()[1].posZ > 20.0f, "Auto-respawn hailstone did not respawn at ceiling" );

		// Published bus events MUST contain exact pre-respawn ground coordinates, diameter & impact speed!
		const auto rDeps = rBus.surfaceLiquid().drainSurfaceDeposits();
		need( rDeps.size() == 1u, "Auto-respawn raindrop failed to emit SurfaceDepositEventGpu" );
		need( std::fabs( rDeps[0].worldX - 3.25f ) < 0.05f && std::fabs( rDeps[0].worldY - ( -1.75f ) ) < 0.05f &&
				  std::fabs( rDeps[0].worldZ ) < 1.0e-4f,
			  "Auto-respawn raindrop published respawned ceiling position instead of ground impact!" );
		const float expectedVolMl = ( 4.0f / 3.0f ) * kPslPi * 8.0f * 1.0e-3f; // r=2mm -> 33.51 uL
		need( std::fabs( rDeps[0].volumeMl - expectedVolMl ) / expectedVolMl < 1.0e-4f,
			  "Auto-respawn raindrop published wrong pre-respawn drop volume" );
		need( rDeps[0].impactSpeedMps > 7.5f && rDeps[0].impactSpeedMps < 10.0f,
			  "Auto-respawn raindrop published wrong pre-respawn impact speed" );

		const auto rPres = rBus.velocityPressure().drainPressureImpulses();
		need( rPres.size() == 1u, "Auto-respawn hailstone failed to emit PressureImpulseEventGpu" );
		need( std::fabs( rPres[0].worldX - ( -2.0f ) ) < 0.05f && std::fabs( rPres[0].worldY - 4.0f ) < 0.05f &&
				  std::fabs( rPres[0].worldZ ) < 1.0e-4f,
			  "Auto-respawn hailstone published respawned ceiling position instead of ground impact!" );

		// Semi-implicit quadratic hail drag stability under large dtS = 1.0 s on small 2 mm hailstone.
		PrecipParticleGpu tinyHail{};
		tinyHail.posZ = 100.0f;
		tinyHail.diameterMm = 2.0f;
		tinyHail.velZ = -40.0f;
		tinyHail.massKg = precipHydrometeorMassKg( kPrecipHail, 2.0f );
		tinyHail.kindAndFlags = packPrecipKindAndFlags( kPrecipHail, kPrecipFlagActive );
		PrecipStepUniforms bigDtStep = rStep;
		bigDtStep.dtS = 1.0f;
		bigDtStep.flags = kPrecipStepFlagPrecipitation;
		PrecipImpactTelemetry dummyImpact{};
		advectPrecipParticleWithTelemetry( tinyHail, 0u, 1.0f, 0.0f, bigDtStep, respawnEng.physicsParams(),
										   dummyImpact );
		need( std::isfinite( tinyHail.velZ ) && tinyHail.velZ < 0.0f && tinyHail.velZ > -45.0f,
			  "Semi-implicit hail drag unstable under large dt" );
	}

	std::printf( "[PASS] Suite 1: Marshall-Palmer (%.2f -> %.2f -> %.2f mm), Gunn-Kinzer oracle (maxRelErr=%.2f%%), "
				 "Nakaya (-3 plate / -7 column / -15 dendrite), 40 mm hail vt=%.1f m/s & bus impulse J=%.4f N*s\n",
				 sampleMean1, sampleMean10, sampleMean50, maxGkRelErr * 100.0f, vtGolfHail,
				 eng.lastStepHailImpulseTotalNs() );
}

// ----------------------------------------------------------------------------
// Suite 2: Deformable Snow, Wind-Drift Cornices, Glaze Ice & Melt Hydrology
// ----------------------------------------------------------------------------
void testDeformableSnowGlazeAndMeltHydrology() {
	PrecipitationSnowAndLensConfig cfg{};
	cfg.snowGridDimX = 32u;
	cfg.snowGridDimY = 32u;
	cfg.snowCellSizeM = 0.25f;
	cfg.maxDeformStamps = 32u;
	PrecipitationSnowAndLensEngine eng( cfg );
	eng.fillSnowShelter( 1.0f );
	eng.fillSnowTerrainHeight( 0.0f );
	eng.fillSnowDepth( 0.25f, 100.0f, 0.0f );

	// 1. Footprint trench + mass-conserving raised displaced rim + compaction density rise.
	const double massBeforeStamp = eng.totalSnowMassKg();
	PrecipStepUniforms step = makeDefaultStepUniforms( cfg );
	const uint32_t cx = 16u;
	const uint32_t cy = 16u;
	const float stampX = step.snowOriginX + ( static_cast<float>( cx ) + 0.5f ) * cfg.snowCellSizeM;
	const float stampY = step.snowOriginY + ( static_cast<float>( cy ) + 0.5f ) * cfg.snowCellSizeM;
	need( eng.enqueueDeformStamp(
			  makeSnowDeformStamp( stampX, stampY, 0.0f, 0.65f, 0.13f, 1.2f, 0.0f, 0.55f, 0.0f,
								   kSnowStampFootprint ) ),
		  "Failed enqueuing snow footprint stamp" );
	eng.stepSnowApplyDeformStampsCpu( step );
	eng.clearDeformStamps();

	const SnowSurfaceCellGpu centerCell = eng.snowCell( cx, cy );
	const SnowSurfaceCellGpu rimCell = eng.snowCell( cx + 3u, cy ); // dist = 0.75 m in [0.65, 1.07 m] rim
	const double massAfterStamp = eng.totalSnowMassKg();
	const double stampMassRelErr = std::fabs( massAfterStamp - massBeforeStamp ) / massBeforeStamp;

	need( centerCell.snowDepthM < 0.14f, "Footprint trench center depth did not excavate" );
	need( centerCell.compactedDepthM > 0.08f, "Footprint trench did not create compacted floor depth" );
	need( centerCell.snowDensityKgM3 > 135.0f, "Footprint trench failed to compact snow density upward" );
	need( rimCell.displacedRimHeightM > 0.005f && rimCell.snowDepthM > 0.255f,
		  "Footprint outer rim failed to raise displaced snow berm" );
	need( stampMassRelErr < 1.0e-3,
		  "Footprint snow deformation violated mass conservation: relErr=" + std::to_string( stampMassRelErr ) );

	// 1b. Regression: 2-overlapping-stamp ping-pong mass conservation & displacedRimHeightM clamp.
	{
		eng.fillSnowDepth( 0.30f, 100.0f, 0.0f );
		const double massBeforeOverlap = eng.totalSnowMassKg();
		need( eng.enqueueDeformStamp( makeSnowDeformStamp( stampX, stampY, 0.0f, 0.70f, 0.14f, 1.0f, 0.0f,
														   0.55f, 0.0f, kSnowStampFootprint ) ),
			  "Failed enqueuing overlap stamp 0" );
		need( eng.enqueueDeformStamp( makeSnowDeformStamp( stampX + 0.55f, stampY + 0.15f, 0.0f, 0.70f, 0.14f,
														   1.0f, 0.0f, 0.55f, 0.0f, kSnowStampFootprint ) ),
			  "Failed enqueuing overlap stamp 1" );
		eng.stepSnowApplyDeformStampsCpu( step );
		eng.clearDeformStamps();
		const double massAfterOverlap = eng.totalSnowMassKg();
		const double overlapRelErr = std::fabs( massAfterOverlap - massBeforeOverlap ) / massBeforeOverlap;
		need( overlapRelErr < 1.0e-4,
			  "2-overlapping-stamp snow deformation violated mass conservation: relErr=" +
				  std::to_string( overlapRelErr ) );
		for ( const SnowSurfaceCellGpu& c : eng.snowCells() ) {
			need( c.displacedRimHeightM <= c.snowDepthM + 1.0e-5f,
				  "displacedRimHeightM exceeded cell snowDepthM" );
		}

		// Sub-cell 0.2 m stamp on 0.5 m grid must still conserve mass via neighbor rim cells!
		PrecipitationSnowAndLensConfig subCfg{};
		subCfg.snowGridDimX = 16u;
		subCfg.snowGridDimY = 16u;
		subCfg.snowCellSizeM = 0.5f;
		PrecipitationSnowAndLensEngine subEng( subCfg );
		subEng.fillSnowShelter( 1.0f );
		subEng.fillSnowTerrainHeight( 0.0f );
		subEng.fillSnowDepth( 0.25f, 100.0f, 0.0f );
		const double subMassBefore = subEng.totalSnowMassKg();
		PrecipStepUniforms subStep = makeDefaultStepUniforms( subCfg );
		const float scx = subStep.snowOriginX + 8.5f * subCfg.snowCellSizeM;
		const float scy = subStep.snowOriginY + 8.5f * subCfg.snowCellSizeM;
		need( subEng.enqueueDeformStamp( makeSnowDeformStamp( scx, scy, 0.0f, 0.20f, 0.12f, 0.0f, 0.0f, 0.55f,
															  0.0f, kSnowStampFootprint ) ),
			  "Failed enqueuing sub-cell snow stamp" );
		subEng.stepSnowApplyDeformStampsCpu( subStep );
		const double subMassAfter = subEng.totalSnowMassKg();
		const double subRelErr = std::fabs( subMassAfter - subMassBefore ) / subMassBefore;
		need( subRelErr < 1.0e-4,
			  "Sub-cell 0.2 m snow stamp on 0.5 m grid lost mass: relErr=" + std::to_string( subRelErr ) );
	}

	// 2. Wind-drift cornice transport: windward crest erodes, leeward slope piles cornice, mass conserved.
	eng.fillSnowDepth( 0.30f, 100.0f, 0.0f );
	for ( uint32_t y = 0u; y < cfg.snowGridDimY; ++y ) {
		for ( uint32_t x = 0u; x < cfg.snowGridDimX; ++x ) {
			// Ridge crest at x <= 14 (elev 2.0 m), sharp leeward drop to 0.0 m at x >= 15.
			eng.setSnowTerrainHeightCell( x, y, ( x <= 14u ) ? 2.0f : 0.0f );
		}
	}
	const double massBeforeDrift = eng.totalSnowMassKg();
	step.dtS = 0.25f;
	step.windX = 14.0f;
	step.windY = 0.0f;
	step.temperatureK = 265.15f;
	step.snowRateMmHr = 0.0f;
	step.freezingRainRateMmHr = 0.0f;
	step.rainRateMmHr = 0.0f;
	step.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagWindDrift;
	for ( int i = 0; i < 12; ++i ) {
		eng.stepSnowAccumulateDriftMeltCpu( step );
	}
	const double massAfterDrift = eng.totalSnowMassKg();
	const float crestDepth = eng.snowCell( 14u, 16u ).snowDepthM;
	const float leeCorniceDepth = eng.snowCell( 15u, 16u ).snowDepthM;
	need( crestDepth < 0.295f && leeCorniceDepth > 0.305f,
		  "Wind drift failed to erode windward crest and pile leeward cornice" );
	need( std::fabs( massAfterDrift - massBeforeDrift ) / massBeforeDrift < 1.0e-4,
		  "Wind-drift transport violated mass conservation" );

	// 3. Freezing-rain glaze / black-ice formation dropping footing friction <= 0.08.
	eng.fillSnowTerrainHeight( 0.0f );
	eng.fillSnowDepth( 0.20f, 100.0f, 0.0f );
	const float drySnowFric = eng.snowCell( 8u, 8u ).footingFriction;
	need( drySnowFric > 0.45f && drySnowFric <= 0.60f, "Cold dry snow friction outside ~0.55 range" );

	step.dtS = 60.0f;
	step.windX = 0.0f;
	step.temperatureK = 270.15f; // -3 C freezing rain
	step.freezingRainRateMmHr = 15.0f;
	step.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagGlazeIce;
	for ( int m = 0; m < 10; ++m ) {
		eng.stepSnowAccumulateDriftMeltCpu( step );
	}
	const SnowSurfaceCellGpu glazedCell = eng.snowCell( 8u, 8u );
	need( glazedCell.glazeIceMm > 2.0f, "Freezing rain failed to accumulate glaze ice layer" );
	need( glazedCell.footingFriction <= 0.08f,
		  "Glaze / black ice failed to drop footing friction <= 0.08 (got " +
			  std::to_string( glazedCell.footingFriction ) + ")" );

	// 4. Warm-day PDD melt hydrology conservation & PhysicalFieldBus meltwater export.
	const double initialFrozenMassKg = eng.totalSnowMassKg() + eng.totalGlazeMassKg();
	step.dtS = 3600.0f; // 1 hour warm thaw steps
	step.temperatureK = 285.15f; // +12 C
	step.freezingRainRateMmHr = 0.0f;
	step.rainRateMmHr = 0.0f;
	step.snowRateMmHr = 0.0f;
	step.degreeDayMeltMmPerKDay = 8.0f;
	step.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagMeltHydrology;
	for ( int h = 0; h < 6; ++h ) {
		eng.stepSnowAccumulateDriftMeltCpu( step );
	}
	const double runoffKg = eng.totalMeltwaterRunoffKg();
	const double conservedMassKg = eng.totalSnowGlazeAndRunoffMassKg();
	const double meltRelErr = std::fabs( conservedMassKg - initialFrozenMassKg ) / initialFrozenMassKg;
	need( runoffKg > 10.0, "Warm day failed to produce significant meltwater runoff" );
	need( eng.snowCell( 8u, 8u ).glazeIceMm < glazedCell.glazeIceMm, "Warm day failed to melt glaze ice" );
	need( meltRelErr < 1.0e-4, "Thermal melt hydrology violated mass conservation" );

	// 4b. Regression: Partial thaw followed by sub-zero refreeze deducts exact glaze mass from runoff pool.
	{
		PrecipitationSnowAndLensEngine refEng( cfg );
		refEng.fillSnowShelter( 1.0f );
		refEng.fillSnowTerrainHeight( 0.0f );
		refEng.fillSnowDepth( 0.30f, 100.0f, 0.0f );
		PrecipStepUniforms thawStep = step;
		thawStep.dtS = 3600.0f;
		thawStep.temperatureK = 285.15f; // +12 C for 2 hours -> partial melt (~8 kg/m^2), wet snowpack remains
		thawStep.degreeDayMeltMmPerKDay = 8.0f;
		thawStep.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagMeltHydrology;
		for ( int h = 0; h < 2; ++h ) {
			refEng.stepSnowAccumulateDriftMeltCpu( thawStep );
		}
		const double massBeforeRefreeze = refEng.totalSnowGlazeAndRunoffMassKg();
		const double runoffBeforeRefreeze = refEng.totalMeltwaterRunoffKg();
		const float glazeBeforeRefreeze = refEng.snowCell( 8u, 8u ).glazeIceMm;
		need( refEng.snowCell( 8u, 8u ).snowDepthM > 0.10f && refEng.snowCell( 8u, 8u ).meltwaterFrac01 > 0.05f,
			  "Partial thaw fixture failed to leave wet snowpack" );

		PrecipStepUniforms refreezeStep = thawStep;
		refreezeStep.dtS = 10.0f;
		refreezeStep.temperatureK = 266.15f; // -7 C overnight refreeze
		refreezeStep.flags = kPrecipStepFlagDeformableSnow | kPrecipStepFlagGlazeIce;
		for ( int k = 0; k < 4; ++k ) {
			refEng.stepSnowAccumulateDriftMeltCpu( refreezeStep );
		}
		const double massAfterRefreeze = refEng.totalSnowGlazeAndRunoffMassKg();
		const double runoffAfterRefreeze = refEng.totalMeltwaterRunoffKg();
		const float glazeAfterRefreeze = refEng.snowCell( 8u, 8u ).glazeIceMm;
		const double refreezeRelErr =
			std::fabs( massAfterRefreeze - massBeforeRefreeze ) / std::max( massBeforeRefreeze, 1.0 );
		need( glazeAfterRefreeze > glazeBeforeRefreeze + 0.05f,
			  "Sub-zero refreeze failed to form glaze crust from surface meltwater" );
		need( runoffAfterRefreeze < runoffBeforeRefreeze,
			  "Sub-zero refreeze failed to deduct refrozen mass from runoff pool" );
		need( refreezeRelErr < 1.0e-4,
			  "Sub-zero glaze refreeze violated total mass conservation: relErr=" +
				  std::to_string( refreezeRelErr ) );
	}

	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	bus.beginFrame();
	const double exportedLiters = eng.exportMeltwaterToBus( bus, step );
	need( std::fabs( exportedLiters - runoffKg ) / runoffKg < 1.0e-4,
		  "Exported meltwater bus volume did not match snowpack runoff mass" );
	double busTotalMl = 0.0;
	for ( const auto& ev : bus.surfaceLiquid().drainSurfaceDeposits() ) {
		busTotalMl += static_cast<double>( ev.volumeMl );
	}
	need( std::fabs( busTotalMl - exportedLiters * 1000.0 ) / ( exportedLiters * 1000.0 ) < 1.0e-4,
		  "PhysicalFieldBus drained meltwater mL mismatch" );

	std::printf( "[PASS] Suite 2: Footprint trench (h=%.3f m, rho=%.0f kg/m^3, rim=+%.3f m, massErr=%.2e), "
				 "cornice (crest=%.3f < lee=%.3f m), glaze ice (%.2f mm -> mu=%.3f <= 0.08), "
				 "melt runoff=%.1f L conserved (err=%.2e) -> PhysicalFieldBus\n",
				 centerCell.snowDepthM, centerCell.snowDensityKgM3, rimCell.displacedRimHeightM,
				 stampMassRelErr, crestDepth, leeCorniceDepth, glazedCell.glazeIceMm,
				 glazedCell.footingFriction, exportedLiters, meltRelErr );
}

// ----------------------------------------------------------------------------
// Suite 3: Camera-Lens Raindrops, Bond Pinning, Merge, Frost & Wiper Clearance
// ----------------------------------------------------------------------------
void testCameraLensDropletsFrostAndWiper() {
	PrecipitationSnowAndLensConfig cfg{};
	cfg.maxLensDroplets = 32u;
	cfg.snowGridDimX = 8u;
	cfg.snowGridDimY = 8u;
	PrecipitationSnowAndLensEngine eng( cfg );

	// Droplet 0: small pinned droplet (r = 0.6 mm -> Bo = 0.048 < 0.35).
	need( eng.addLensDroplet( makeLensDroplet( 0.25f, 0.30f, 0.60f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f ) ),
		  "Failed adding small lens droplet" );
	// Droplet 1: large droplet breaking Bond pinning threshold (r = 2.5 mm -> Bo = 0.84 > 0.35).
	need( eng.addLensDroplet( makeLensDroplet( 0.60f, 0.20f, 2.50f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f ) ),
		  "Failed adding large lens droplet" );
	// Droplets 2 & 3: overlapping pair to verify volume-conserving collision merge.
	const LensDropletGpu mA = makeLensDroplet( 0.80f, 0.50f, 1.10f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
	const LensDropletGpu mB = makeLensDroplet( 0.81f, 0.50f, 0.80f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
	const float preMergeVol = mA.volumeUl + mB.volumeUl;
	need( eng.addLensDroplet( mA ) && eng.addLensDroplet( mB ), "Failed adding merge pair droplets" );

	PrecipStepUniforms step = makeDefaultStepUniforms( cfg );
	step.dtS = 1.0f / 60.0f;
	step.temperatureK = 285.15f;
	step.relativeHumidity01 = 0.99f; // Suppress evap to verify exact merge volume conservation.
	step.lensGravityU = 0.0f;
	step.lensGravityV = kPslGravityMps2;
	step.wiperPhase01 = -1.0f;
	step.flags = kPrecipStepFlagLensDroplets;

	// Step 1 frame -> check immediate volume-conserving merge.
	eng.stepLensDropletsCpu( step );
	{
		const auto drops = eng.lensDroplets();
		need( drops[3].volumeUl == 0.0f, "Smaller overlapping droplet was not absorbed on merge" );
		need( std::fabs( drops[2].volumeUl - preMergeVol ) / preMergeVol < 1.0e-4f,
			  "Droplet merge failed to conserve liquid volume" );
	}

	// Step 25 more frames -> verify small droplet stays pinned, large droplet slides downward leaving trail.
	for ( int i = 0; i < 25; ++i ) {
		eng.stepLensDropletsCpu( step );
	}
	{
		const auto drops = eng.lensDroplets();
		const LensDropletGpu smallDrop = drops[0];
		const LensDropletGpu largeDrop = drops[1];
		const PslF2 smallVel = lensDropletVelocityUv( smallDrop );
		const PslF2 largeVel = lensDropletVelocityUv( largeDrop );
		need( std::fabs( smallDrop.uvY - 0.30f ) < 1.0e-6f && std::fabs( smallVel.y ) < 1.0e-6f,
			  "Small lens droplet failed to stay pinned below Bond threshold" );
		need( largeDrop.uvY > 0.25f && largeVel.y > 0.10f && lensDropletTrailLengthUv( largeDrop ) > 0.04f,
			  "Large lens droplet failed to break Bond threshold and slide downward with wet trail" );

		// Thin-lens refraction normal & magnification offset check.
		const LensDropletRefractionSample refIn =
			evalLensDropletRefraction( PslF2{ largeDrop.uvX + 0.02f, largeDrop.uvY }, largeDrop, 16.0f / 9.0f,
									   cfg.lensSpanMm, 1.333f );
		const LensDropletRefractionSample refOut =
			evalLensDropletRefraction( PslF2{ 0.01f, 0.01f }, largeDrop, 16.0f / 9.0f, cfg.lensSpanMm, 1.333f );
		need( refIn.coverageMask01 > 0.5f && std::fabs( refIn.uvOffsetX ) > 1.0e-4f && refIn.normalX > 0.1f,
			  "Thin-lens droplet refraction failed inside droplet" );
		need( refOut.coverageMask01 == 0.0f && refOut.uvOffsetX == 0.0f,
			  "Thin-lens droplet refraction leaked outside droplet" );
	}

	// Frost crystal growth at 265 K (also proves zero 60 Hz FP32 stall).
	step.temperatureK = 265.0f;
	for ( int i = 0; i < 180; ++i ) {
		eng.stepLensDropletsCpu( step );
	}
	const float frostedSmall = eng.lensDroplets()[0].frostFrac01;
	need( frostedSmall > 0.35f, "Sub-zero lens frost failed to grow at 265 K" );

	// Wiper sweep across x = 0.25 clears droplet 0 cleanly.
	step.wiperPhase01 = 0.25f;
	step.wiperHalfWidth01 = 0.08f;
	eng.stepLensDropletsCpu( step );
	need( eng.lensDroplets()[0].volumeUl == 0.0f && eng.lensDroplets()[0].radiusMm == 0.0f &&
			  eng.lensDroplets()[0].frostFrac01 == 0.0f,
		  "Wiper sweep failed to clear targeted lens droplet" );

	// Regression: Exact single-owner volume conservation on near-equal (+5e-8), 3-droplet stars & 3-droplet chain!
	auto verifyLensMergeConservation = [&]( const std::vector<LensDropletGpu>& initial,
											uint32_t expectedSurvivors, const char* label ) {
		PrecipitationSnowAndLensEngine mEng( cfg );
		double vBefore = 0.0;
		for ( const LensDropletGpu& dr : initial ) {
			need( mEng.addLensDroplet( dr ), "Failed adding merge conservation test droplet" );
			vBefore += static_cast<double>( dr.volumeUl );
		}
		PrecipStepUniforms mStep = makeDefaultStepUniforms( cfg );
		mStep.dtS = 1.0f / 60.0f;
		mStep.temperatureK = 285.15f;
		mStep.relativeHumidity01 = 0.99f;
		mStep.lensGravityU = 0.0f;
		mStep.lensGravityV = kPslGravityMps2;
		mStep.wiperPhase01 = -1.0f;
		mStep.flags = kPrecipStepFlagLensDroplets;
		mEng.stepLensDropletsCpu( mStep );

		double vAfter = 0.0;
		uint32_t survivors = 0u;
		for ( const LensDropletGpu& dr : mEng.lensDroplets() ) {
			vAfter += static_cast<double>( dr.volumeUl );
			if ( dr.volumeUl > 1.0e-6f ) {
				++survivors;
			}
		}
		const double relErr = std::fabs( vAfter - vBefore ) / std::max( vBefore, 1.0e-9 );
		need( relErr < 1.0e-5,
			  std::string( label ) + " violated lens merge mass conservation: relErr=" + std::to_string( relErr ) );
		need( survivors == expectedSurvivors,
			  std::string( label ) + " unexpected survivor count: got " + std::to_string( survivors ) +
				  " expected " + std::to_string( expectedSurvivors ) );
	};

	// (a) Near-equal pair (+5e-8 uL): index 1 strictly beats index 0 despite |dv| < 1e-7!
	{
		LensDropletGpu d0 = makeLensDroplet( 0.30f, 0.40f, 0.40f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		LensDropletGpu d1 = d0;
		d1.uvX = 0.31f;
		d1.volumeUl = d0.volumeUl + 5.0e-8f;
		need( d1.volumeUl > d0.volumeUl && ( d1.volumeUl - d0.volumeUl ) < 1.0e-7f,
			  "Near-equal droplet fixture failed FP32 separation" );
		verifyLensMergeConservation( { d0, d1 }, 1u, "Near-equal (+5e-8) pair" );
	}
	// (b) 3-droplet star with large center (A > B, C): A absorbs both B and C.
	{
		const LensDropletGpu dA = makeLensDroplet( 0.50f, 0.50f, 0.55f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dB = makeLensDroplet( 0.48f, 0.50f, 0.45f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dC = makeLensDroplet( 0.52f, 0.50f, 0.35f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		verifyLensMergeConservation( { dA, dB, dC }, 1u, "3-droplet large-center star" );
	}
	// (c) 3-droplet star with small center (B > C > A, A overlaps B & C): ONLY B absorbs A (zero duplication!).
	{
		const LensDropletGpu dB = makeLensDroplet( 0.48f, 0.50f, 0.55f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dA = makeLensDroplet( 0.50f, 0.50f, 0.35f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dC = makeLensDroplet( 0.52f, 0.50f, 0.45f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		verifyLensMergeConservation( { dB, dA, dC }, 2u, "3-droplet small-center star" );
	}
	// (d) 3-droplet chain (A > B > C, A-B and B-C overlap, A-C disjoint): A absorbs B, C survives unabsorbed!
	{
		const LensDropletGpu dA = makeLensDroplet( 0.48f, 0.50f, 0.55f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dB = makeLensDroplet( 0.50f, 0.50f, 0.45f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		const LensDropletGpu dC = makeLensDroplet( 0.52f, 0.50f, 0.35f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f );
		verifyLensMergeConservation( { dA, dB, dC }, 2u, "3-droplet chain" );
	}
	// (e) Capacity-1 lens droplet pool reclaims dead wiped slot on subsequent addLensDroplet()!
	{
		PrecipitationSnowAndLensConfig cap1Cfg = cfg;
		cap1Cfg.maxLensDroplets = 1u;
		PrecipitationSnowAndLensEngine cap1Eng( cap1Cfg );
		need( cap1Eng.addLensDroplet(
				  makeLensDroplet( 0.30f, 0.30f, 0.80f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f ) ),
			  "Failed initial addLensDroplet on capacity-1 pool" );
		need( !cap1Eng.addLensDroplet(
				  makeLensDroplet( 0.70f, 0.70f, 0.80f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f ) ),
			  "Capacity-1 pool should reject 2nd live droplet while slot 0 is alive" );
		PrecipStepUniforms wipeStep = makeDefaultStepUniforms( cap1Cfg );
		wipeStep.dtS = 1.0f / 60.0f;
		wipeStep.wiperPhase01 = 0.30f;
		wipeStep.wiperHalfWidth01 = 0.08f;
		wipeStep.flags = kPrecipStepFlagLensDroplets;
		cap1Eng.stepLensDropletsCpu( wipeStep );
		need( cap1Eng.lensDroplets()[0].volumeUl == 0.0f, "Capacity-1 droplet was not wiped" );
		need( cap1Eng.addLensDroplet(
				  makeLensDroplet( 0.65f, 0.45f, 0.90f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f ) ),
			  "Capacity-1 pool failed reclaiming dead wiped droplet slot!" );
		need( cap1Eng.lensDroplets()[0].volumeUl > 0.0f, "Reclaimed droplet slot has zero volume" );
	}

	std::printf( "[PASS] Suite 3: Lens droplets (small r=0.6 mm pinned, large r=2.5 mm slid to v=%.3f with trail, "
				 "merge volume conserved, 265 K frost=%.2f, wiper cleared)\n",
				 eng.lensDroplets()[1].uvY, frostedSmall );
}

// ----------------------------------------------------------------------------
// Suite 4: Physical Atmospheric Optics (Rainbows, Alexander Band, Ice Halos,
//          Parhelia & Vertical Light Pillars)
// ----------------------------------------------------------------------------
void testPhysicalAtmosphericOptics() {
	PrecipitationSnowAndLensConfig cfg{};
	AtmosphericOpticsUniforms u = makeDefaultOpticsUniforms( cfg );
	// Place sun at 20 deg elevation along +Y (antisolar direction along -Y, -20 deg).
	const float sunElev = 20.0f * kPslDegToRad;
	u.sunDirX = 0.0f;
	u.sunDirY = std::cos( sunElev );
	u.sunDirZ = std::sin( sunElev );
	u.solarElevationRad = sunElev;
	u.dropModalRadiusMm = 0.65f;
	u.rainDensity01 = 1.0f;
	u.iceCrystalDensity01 = 0.0f;

	// Helper: build unit view vector at angle thetaDeg away from target axis dir (tilted in +X/+Z plane).
	auto viewAtAngleFrom = []( PslF3 axis, float thetaDeg, float rollRad ) -> PslF3 {
		const PslF3 a = psl_detail::pNormalize3( axis, PslF3{ 0.0f, -1.0f, 0.0f } );
		const PslF3 ref = ( std::fabs( a.z ) < 0.9f ) ? PslF3{ 0.0f, 0.0f, 1.0f } : PslF3{ 1.0f, 0.0f, 0.0f };
		const PslF3 t1 = psl_detail::pNormalize3( psl_detail::pCross3( ref, a ), PslF3{ 1.0f, 0.0f, 0.0f } );
		const PslF3 t2 = psl_detail::pCross3( a, t1 );
		const float th = thetaDeg * kPslDegToRad;
		const float ct = std::cos( th );
		const float st = std::sin( th );
		const float cr = std::cos( rollRad );
		const float sr = std::sin( rollRad );
		return psl_detail::pNormalize3(
			PslF3{
				a.x * ct + ( t1.x * cr + t2.x * sr ) * st,
				a.y * ct + ( t1.y * cr + t2.y * sr ) * st,
				a.z * ct + ( t1.z * cr + t2.z * sr ) * st,
			},
			a );
	};

	const PslF3 antiSun{ -u.sunDirX, -u.sunDirY, -u.sunDirZ };

	// 1. Monochromatic Sellmeier-Airy Primary Rainbow: 650 nm red ~42.0 deg vs 415 nm violet ~40.6 deg.
	float monoRedPeakDeg = 0.0f;
	float monoRedMax = -1.0f;
	float monoVioletPeakDeg = 0.0f;
	float monoVioletMax = -1.0f;
	for ( int k = 380; k <= 440; ++k ) {
		const float deg = static_cast<float>( k ) * 0.1f;
		const float rVal = evalRainbowSpectralAtWavelength( deg * kPslDegToRad, 650.0f, 0.65f, 1u, 0.35f );
		const float vVal = evalRainbowSpectralAtWavelength( deg * kPslDegToRad, 415.0f, 0.65f, 1u, 0.35f );
		if ( rVal > monoRedMax ) {
			monoRedMax = rVal;
			monoRedPeakDeg = deg;
		}
		if ( vVal > monoVioletMax ) {
			monoVioletMax = vVal;
			monoVioletPeakDeg = deg;
		}
	}
	need( std::fabs( monoRedPeakDeg - 42.0f ) <= 0.45f,
		  "Primary 650 nm red peak outside 42.0 +- 0.45 deg (got " + std::to_string( monoRedPeakDeg ) + ")" );
	need( std::fabs( monoVioletPeakDeg - 40.6f ) <= 0.45f,
		  "Primary 415 nm violet peak outside 40.6 +- 0.45 deg (got " + std::to_string( monoVioletPeakDeg ) + ")" );

	// 2. Full RGB Primary Rainbow dispersion order (R > G > B) & Secondary Rainbow inverted order (B > G > R).
	float primPeakR = 0.0f, primPeakG = 0.0f, primPeakB = 0.0f;
	float primMaxR = -1.0f, primMaxG = -1.0f, primMaxB = -1.0f;
	for ( int k = 385; k <= 440; ++k ) {
		const float deg = static_cast<float>( k ) * 0.1f;
		const AtmosphericOpticsSampleGpu s =
			evalAtmosphericOptics( viewAtAngleFrom( antiSun, deg, 0.0f ), 1.0f, u );
		if ( s.rainbowR > primMaxR ) {
			primMaxR = s.rainbowR;
			primPeakR = deg;
		}
		if ( s.rainbowG > primMaxG ) {
			primMaxG = s.rainbowG;
			primPeakG = deg;
		}
		if ( s.rainbowB > primMaxB ) {
			primMaxB = s.rainbowB;
			primPeakB = deg;
		}
	}
	need( primPeakR > primPeakG && primPeakG > primPeakB,
		  "Primary rainbow RGB dispersion order failed (expected R > G > B)" );
	need( primPeakR >= 41.5f && primPeakR <= 42.4f && primPeakB >= 40.4f && primPeakB <= 41.3f,
		  "Primary rainbow RGB peaks outside physical 40.6..42.0 deg window" );

	float secPeakR = 0.0f, secPeakG = 0.0f, secPeakB = 0.0f;
	float secMaxR = -1.0f, secMaxG = -1.0f, secMaxB = -1.0f;
	for ( int k = 495; k <= 555; ++k ) {
		const float deg = static_cast<float>( k ) * 0.1f;
		const AtmosphericOpticsSampleGpu s =
			evalAtmosphericOptics( viewAtAngleFrom( antiSun, deg, 0.0f ), 1.0f, u );
		if ( s.rainbowR > secMaxR ) {
			secMaxR = s.rainbowR;
			secPeakR = deg;
		}
		if ( s.rainbowG > secMaxG ) {
			secMaxG = s.rainbowG;
			secPeakG = deg;
		}
		if ( s.rainbowB > secMaxB ) {
			secMaxB = s.rainbowB;
			secPeakB = deg;
		}
	}
	need( secPeakB > secPeakG && secPeakG > secPeakR,
		  "Secondary rainbow failed inverted RGB color order (expected B > G > R)" );
	need( secPeakR >= 50.3f && secPeakR <= 51.6f && secPeakB >= 52.3f && secPeakB <= 54.0f,
		  "Secondary rainbow RGB peaks outside physical 50.6..53.6 deg window" );

	// 3. Alexander's dark band depression between 43 deg and 50 deg.
	const AtmosphericOpticsSampleGpu sInside =
		evalAtmosphericOptics( viewAtAngleFrom( antiSun, 36.0f, 0.0f ), 1.0f, u );
	const AtmosphericOpticsSampleGpu sDark =
		evalAtmosphericOptics( viewAtAngleFrom( antiSun, 46.5f, 0.0f ), 1.0f, u );
	const AtmosphericOpticsSampleGpu sOutside =
		evalAtmosphericOptics( viewAtAngleFrom( antiSun, 57.0f, 0.0f ), 1.0f, u );
	need( sDark.alexanderBandFactor < 0.85f && sDark.alexanderBandFactor < sInside.alexanderBandFactor &&
			  sDark.alexanderBandFactor < sOutside.alexanderBandFactor,
		  "Alexander's dark band failed to depress radiance between 43 and 50 deg" );

	// 4. Airy supernumerary interference & fringe spacing shift with live raindrop modal radius.
	const float supSmallDrop = evalRainbowSpectralAtWavelength( 39.2f * kPslDegToRad, 532.0f, 0.25f, 1u, 0.8f );
	const float supLargeDrop = evalRainbowSpectralAtWavelength( 39.2f * kPslDegToRad, 532.0f, 0.90f, 1u, 0.8f );
	need( std::fabs( supSmallDrop - supLargeDrop ) > 0.02f,
		  "Airy supernumerary fringe failed to respond to raindrop modal radius" );
	auto findTopTwoPeaksDeg = []( float dropRadiusMm ) -> std::pair<float, float> {
		std::vector<float> peaks;
		for ( int k = 1900; k <= 2099; ++k ) {
			const float prev = evalRainbowSpectralAtWavelength( ( k - 1 ) * 0.02f * kPslDegToRad, 532.0f,
																dropRadiusMm, 1u, 0.8f );
			const float cur =
				evalRainbowSpectralAtWavelength( k * 0.02f * kPslDegToRad, 532.0f, dropRadiusMm, 1u, 0.8f );
			const float next = evalRainbowSpectralAtWavelength( ( k + 1 ) * 0.02f * kPslDegToRad, 532.0f,
																dropRadiusMm, 1u, 0.8f );
			if ( cur > prev && cur >= next && cur > 0.05f ) {
				peaks.push_back( static_cast<float>( k ) * 0.02f );
			}
		}
		need( peaks.size() >= 2u, "Expected principal + at least 1 supernumerary peak" );
		return { peaks[peaks.size() - 1u], peaks[peaks.size() - 2u] };
	};
	const auto [pSmall0, pSmall1] = findTopTwoPeaksDeg( 0.25f );
	const auto [pLarge0, pLarge1] = findTopTwoPeaksDeg( 0.90f );
	const float spacingSmallDeg = pSmall0 - pSmall1;
	const float spacingLargeDeg = pLarge0 - pLarge1;
	need( spacingSmallDeg > spacingLargeDeg * 1.8f,
		  "Airy supernumerary angular fringe spacing failed to widen for smaller droplets" );

	// 5. Freezing ice clouds: 22 deg & 46 deg hexagonal ice halos, parhelia on solar horizon & vertical light pillar.
	AtmosphericOpticsUniforms uIce = makeDefaultOpticsUniforms( cfg );
	const float lowSunElev = 5.0f * kPslDegToRad;
	uIce.sunDirX = 0.0f;
	uIce.sunDirY = std::cos( lowSunElev );
	uIce.sunDirZ = std::sin( lowSunElev );
	uIce.solarElevationRad = lowSunElev;
	uIce.rainDensity01 = 0.0f;
	uIce.iceCrystalDensity01 = 1.0f;
	uIce.icePlateOrientationFrac01 = 0.80f;
	uIce.ambientTempK = 258.15f; // -15 C freezing ice crystals

	const PslF3 sunDir{ uIce.sunDirX, uIce.sunDirY, uIce.sunDirZ };
	// Sweep along 45 deg diagonal away from sun to measure isotropic 22 deg & 46 deg halos cleanly.
	float halo22PeakDeg = 0.0f;
	float halo22Max = -1.0f;
	for ( int k = 150; k <= 300; ++k ) {
		const float deg = static_cast<float>( k ) * 0.1f;
		const AtmosphericOpticsSampleGpu s =
			evalAtmosphericOptics( viewAtAngleFrom( sunDir, deg, 0.785398f ), 1.0f, uIce );
		const float luma = s.iceOpticsR + s.iceOpticsG + s.iceOpticsB;
		if ( luma > halo22Max ) {
			halo22Max = luma;
			halo22PeakDeg = deg;
		}
	}
	need( std::fabs( halo22PeakDeg - 22.0f ) <= 0.8f && halo22Max > 0.5f,
		  "22 deg hexagonal ice halo failed to peak at 22 deg (got " + std::to_string( halo22PeakDeg ) + ")" );

	const AtmosphericOpticsSampleGpu h46Peak =
		evalAtmosphericOptics( viewAtAngleFrom( sunDir, 46.2f, 0.785398f ), 1.0f, uIce );
	const AtmosphericOpticsSampleGpu h46Off =
		evalAtmosphericOptics( viewAtAngleFrom( sunDir, 36.0f, 0.785398f ), 1.0f, uIce );
	need( ( h46Peak.iceOpticsR + h46Peak.iceOpticsG + h46Peak.iceOpticsB ) >
			  ( h46Off.iceOpticsR + h46Off.iceOpticsG + h46Off.iceOpticsB ) * 3.0f,
		  "46 deg hexagonal ice halo peak missing" );

	// Parhelia (sun dogs) on solar horizon (elev = 5 deg, azimuth = 22.2 deg) vs diagonal 22 deg halo.
	auto dirAtAzElev = []( float azDeg, float elevDeg ) -> PslF3 {
		const float az = azDeg * kPslDegToRad;
		const float el = elevDeg * kPslDegToRad;
		return PslF3{ std::sin( az ) * std::cos( el ), std::cos( az ) * std::cos( el ), std::sin( el ) };
	};
	const AtmosphericOpticsSampleGpu parhelionPeak = evalAtmosphericOptics( dirAtAzElev( 22.2f, 5.0f ), 1.0f, uIce );
	const AtmosphericOpticsSampleGpu parhelionOff = evalAtmosphericOptics( dirAtAzElev( 14.0f, 5.0f ), 1.0f, uIce );
	const float parLuma = parhelionPeak.iceOpticsR + parhelionPeak.iceOpticsG + parhelionPeak.iceOpticsB;
	const float parOffLuma = parhelionOff.iceOpticsR + parhelionOff.iceOpticsG + parhelionOff.iceOpticsB;
	need( parLuma > halo22Max * 1.4f && parLuma > parOffLuma * 5.0f,
		  "Parhelia (sun dogs) failed to peak brightly on solar horizon in freezing ice clouds" );

	// Vertical light pillar directly above sun (az=0, elev=13 deg) vs off-azimuth (az=12, elev=13 deg).
	const AtmosphericOpticsSampleGpu pillarOn = evalAtmosphericOptics( dirAtAzElev( 0.0f, 13.0f ), 1.0f, uIce );
	const AtmosphericOpticsSampleGpu pillarOff = evalAtmosphericOptics( dirAtAzElev( 12.0f, 13.0f ), 1.0f, uIce );
	const float pilOnLuma = pillarOn.iceOpticsR + pillarOn.iceOpticsG + pillarOn.iceOpticsB;
	const float pilOffLuma = pillarOff.iceOpticsR + pillarOff.iceOpticsG + pillarOff.iceOpticsB;
	need( pilOnLuma > 0.5f && pilOnLuma > pilOffLuma * 10.0f,
		  "Vertical light pillar failed to concentrate specular reflection along sun azimuth" );

	std::printf( "[PASS] Suite 4: Optics — Primary (650nm=%.1f deg, 415nm=%.1f deg; RGB %.1f>%.1f>%.1f deg), "
				 "Secondary inverted (RGB %.1f<%.1f<%.1f deg), Alexander band=%.2f, "
				 "22 deg halo=%.1f deg, parhelia=%.2f, light pillar=%.2f\n",
				 monoRedPeakDeg, monoVioletPeakDeg, primPeakR, primPeakG, primPeakB, secPeakR, secPeakG,
				 secPeakB, sDark.alexanderBandFactor, halo22PeakDeg, parLuma, pilOnLuma );
}

// ----------------------------------------------------------------------------
// Suite 5: Live Metal 3.1 GPU Parity (maxErr < 1e-4), 0 Steady-State Allocs,
//          0 GPU VRAM Growth & 0 NaN/Inf
// ----------------------------------------------------------------------------
void testLiveMetalGpuParityAndZeroSteadyStateAllocs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													 id<MTLLibrary> lib ) {
	PrecipitationSnowAndLensConfig cfg{};
	cfg.enabled = true;
	cfg.maxPrecipParticles = 1024u;
	cfg.snowGridDimX = 32u;
	cfg.snowGridDimY = 32u;
	cfg.snowCellSizeM = 0.5f;
	cfg.maxDeformStamps = 16u;
	cfg.maxLensDroplets = 32u;
	cfg.maxOpticsQueries = 256u;

	PrecipitationSnowAndLensEngine cpuEng( cfg );
	PrecipitationSnowAndLensEngine gpuReadback( cfg );

	// Setup rich multi-physics scene: snowpack with terrain ridge, shelter patch, footprint stamp,
	// mixed rain/snow/hail particles, pinned/sliding/merging lens droplets, and 256 optics rays.
	cpuEng.fillSnowShelter( 1.0f );
	cpuEng.fillSnowDepth( 0.25f, 100.0f, 0.35f );
	for ( uint32_t y = 0u; y < cfg.snowGridDimY; ++y ) {
		for ( uint32_t x = 0u; x < cfg.snowGridDimX; ++x ) {
			cpuEng.setSnowTerrainHeightCell( x, y, ( x < 16u ) ? 1.5f : 0.0f );
			if ( x >= 2u && x <= 5u && y >= 2u && y <= 5u ) {
				cpuEng.setSnowShelterCell( x, y, 0.0f );
			}
		}
	}

	PrecipStepUniforms step = makeDefaultStepUniforms( cfg );
	step.dtS = 1.0f / 60.0f;
	step.windX = 8.5f;
	step.windY = -2.2f;
	step.gustAmpMps = 1.5f;
	step.temperatureK = 276.15f; // +3 C -> active PDD melt + rain + snow drift!
	step.relativeHumidity01 = 0.78f;
	step.rainRateMmHr = 12.0f;
	step.snowRateMmHr = 4.0f;
	step.hailRateMmHr = 2.0f;
	step.freezingRainRateMmHr = 0.0f;
	step.simTimeSec = 1.25f;
	step.flags = kPrecipStepFlagAll & ~kPrecipStepFlagAutoRespawn;

	cpuEng.seedPrecipitationParticles( 1024u, 777u, step );
	need( cpuEng.enqueueDeformStamp( makeSnowDeformStamp( 0.25f, 0.25f, 0.0f, 1.1f, 0.12f, 1.5f, -0.5f, 0.55f,
														  12.0f, kSnowStampFootprint | kSnowStampThermalMelt ) ),
		  "Failed enqueuing parity footprint stamp 0" );
	need( cpuEng.enqueueDeformStamp( makeSnowDeformStamp( 1.05f, 0.45f, 0.0f, 1.1f, 0.10f, 1.0f, 0.2f, 0.55f,
														  0.0f, kSnowStampFootprint ) ),
		  "Failed enqueuing parity footprint stamp 1" );

	for ( uint32_t i = 0u; i < 32u; ++i ) {
		const float u = 0.08f + 0.84f * psl_detail::pHash01( i * 53u + 3u );
		const float v = 0.08f + 0.72f * psl_detail::pHash01( i * 71u + 9u );
		const float rMm = 0.5f + 2.4f * psl_detail::pHash01( i * 29u + 17u );
		need( cpuEng.addLensDroplet( makeLensDroplet( u, v, rMm, 0.0f, 0.0f, 0.35f, 0.0f, 0.1f, 0.5f ) ),
			  "Failed adding parity lens droplet" );
	}

	AtmosphericOpticsUniforms optics = makeDefaultOpticsUniforms( cfg );
	const float elev = 12.0f * kPslDegToRad;
	optics.sunDirX = 0.0f;
	optics.sunDirY = std::cos( elev );
	optics.sunDirZ = std::sin( elev );
	optics.solarElevationRad = elev;
	optics.rainDensity01 = 0.85f;
	optics.iceCrystalDensity01 = 0.65f;
	optics.icePlateOrientationFrac01 = 0.70f;
	optics.ambientTempK = 266.15f;

	std::vector<AtmosphericOpticsQueryGpu> queries( 256u );
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const float az = ( static_cast<float>( i ) / 256.0f ) * kPslTwoPi;
		const float el = ( -0.25f + 0.90f * psl_detail::pHash01( i * 41u + 5u ) );
		const float ce = std::cos( el );
		queries[i] = AtmosphericOpticsQueryGpu{ std::sin( az ) * ce, std::cos( az ) * ce, std::sin( el ), 0.95f };
	}
	cpuEng.setOpticsQueries( queries );
	gpuReadback.setActiveParticleCount( 1024u );
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		(void)gpuReadback.addLensDroplet( cpuEng.lensDroplets()[i] );
	}
	gpuReadback.setOpticsQueries( queries );

	// Upload initial identical state to Metal 3.1 GPU engine before stepping CPU.
	PrecipitationSnowAndLensGpuEngine gpuEng;
	gpuEng.init( gpu, queue, lib, cfg );
	gpuEng.uploadFromEngine( cpuEng );

	// Step CPU & GPU identically (4 frames, clearing stamp after frame 0 on both sides? Here apply stamp each step).
	constexpr int kParitySteps = 4;
	double totalGpuMs = 0.0;
	for ( int s = 0; s < kParitySteps; ++s ) {
		step.simTimeSec = 1.25f + static_cast<float>( s ) * step.dtS;
		cpuEng.stepAllCpu( step, nullptr );
		if ( s == kParitySteps - 1 ) {
			cpuEng.evalAtmosphericOpticsBatchCpu( optics );
			totalGpuMs += gpuEng.stepAllGpu( step, &optics );
		} else {
			totalGpuMs += gpuEng.stepAllGpu( step, nullptr );
		}
	}
	gpuEng.downloadToEngine( gpuReadback );

	need( !cpuEng.hasAnyNonFinite(), "CPU engine produced NaN/Inf" );
	need( !gpuReadback.hasAnyNonFinite(), "GPU engine produced NaN/Inf" );

	// Compare ALL 5 GPU kernel outputs against CPU reference (strict maxErr < 1e-4).
	float maxParticleErr = 0.0f;
	for ( uint32_t i = 0u; i < 1024u; ++i ) {
		const PrecipParticleGpu& a = cpuEng.particles()[i];
		const PrecipParticleGpu& b = gpuReadback.particles()[i];
		need( a.kindAndFlags == b.kindAndFlags, "Particle kind/flags diverged between CPU and GPU" );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.posX, b.posX ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.posY, b.posY ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.posZ, b.posZ ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.velX, b.velX ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.velY, b.velY ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.velZ, b.velZ ) );
		maxParticleErr = std::max( maxParticleErr, relOrAbsErr( a.streakLengthM, b.streakLengthM ) );
	}

	float maxSnowErr = 0.0f;
	float maxRunoffErr = 0.0f;
	for ( size_t i = 0u; i < cpuEng.snowCellCount(); ++i ) {
		const SnowSurfaceCellGpu& a = cpuEng.snowCells()[i];
		const SnowSurfaceCellGpu& b = gpuReadback.snowCells()[i];
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.snowDepthM, b.snowDepthM ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.compactedDepthM, b.compactedDepthM ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.snowDensityKgM3, b.snowDensityKgM3 ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.glazeIceMm, b.glazeIceMm ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.displacedRimHeightM, b.displacedRimHeightM ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.meltwaterFrac01, b.meltwaterFrac01 ) );
		maxSnowErr = std::max( maxSnowErr, relOrAbsErr( a.footingFriction, b.footingFriction ) );
		maxRunoffErr = std::max(
			maxRunoffErr, relOrAbsErr( cpuEng.snowRunoffLitersPerM2()[i], gpuReadback.snowRunoffLitersPerM2()[i] ) );
	}

	float maxDropletErr = 0.0f;
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		const LensDropletGpu& a = cpuEng.lensDroplets()[i];
		const LensDropletGpu& b = gpuReadback.lensDroplets()[i];
		const PslF2 va = lensDropletVelocityUv( a );
		const PslF2 vb = lensDropletVelocityUv( b );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( a.uvX, b.uvX ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( a.uvY, b.uvY ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( a.radiusMm, b.radiusMm ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( a.volumeUl, b.volumeUl ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( a.frostFrac01, b.frostFrac01 ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( va.x, vb.x ) );
		maxDropletErr = std::max( maxDropletErr, relOrAbsErr( va.y, vb.y ) );
	}

	float maxOpticsErr = 0.0f;
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const AtmosphericOpticsSampleGpu& a = cpuEng.opticsOutputs()[i];
		const AtmosphericOpticsSampleGpu& b = gpuReadback.opticsOutputs()[i];
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.rainbowR, b.rainbowR ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.rainbowG, b.rainbowG ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.rainbowB, b.rainbowB ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.alexanderBandFactor, b.alexanderBandFactor ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.iceOpticsR, b.iceOpticsR ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.iceOpticsG, b.iceOpticsG ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.iceOpticsB, b.iceOpticsB ) );
		maxOpticsErr = std::max( maxOpticsErr, relOrAbsErr( a.supernumeraryMod01, b.supernumeraryMod01 ) );
	}

	need( maxParticleErr < 1.0e-4f,
		  "Particle CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxParticleErr ) );
	need( maxSnowErr < 1.0e-4f, "Snow cell CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxSnowErr ) );
	need( maxRunoffErr < 1.0e-4f,
		  "Meltwater runoff CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxRunoffErr ) );
	need( maxDropletErr < 1.0e-4f,
		  "Lens droplet CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxDropletErr ) );
	need( maxOpticsErr < 1.0e-4f,
		  "Atmospheric optics CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxOpticsErr ) );

	// Zero steady-state heap allocations & zero GPU VRAM growth proof across 20 live frames.
	fields::PhysicalFieldBus bus( fields::PhysicalFieldBusConfig{} );
	for ( int warmup = 0; warmup < 2; ++warmup ) {
		@autoreleasepool {
			bus.beginFrame();
			cpuEng.stepAllCpu( step, &bus );
			cpuEng.evalAtmosphericOpticsBatchCpu( optics );
			(void)cpuEng.exportMeltwaterToBus( bus, step );
			(void)gpuEng.stepAllGpu( step, &optics );
		}
	}

	const NSUInteger gpuBytesBefore = [gpu currentAllocatedSize];
	const size_t engGpuBytesBefore = gpuEng.residentGpuBytes();
	uint64_t steadyAllocs = 0ull;

	for ( int frame = 0; frame < 20; ++frame ) {
		@autoreleasepool {
			{
				ScopedZeroAllocProbe probe;
				bus.beginFrame();
				cpuEng.stepAllCpu( step, &bus );
				cpuEng.evalAtmosphericOpticsBatchCpu( optics );
				(void)cpuEng.exportMeltwaterToBus( bus, step );
				steadyAllocs += probe.allocations();
			}
			(void)gpuEng.stepAllGpu( step, &optics );
		}
	}

	const NSUInteger gpuBytesAfter = [gpu currentAllocatedSize];
	const size_t engGpuBytesAfter = gpuEng.residentGpuBytes();

	// Guard: downloadToEngine() rejects transposed (dimX != dimY) dimensions even with identical cell count!
	{
		PrecipitationSnowAndLensConfig transCfg = cfg;
		transCfg.snowGridDimX = 64u;
		transCfg.snowGridDimY = 16u; // 64*16 == 1024 == 32*32, but dims differ!
		PrecipitationSnowAndLensEngine transEng( transCfg );
		bool caughtMismatch = false;
		try {
			gpuEng.downloadToEngine( transEng );
		} catch ( const std::invalid_argument& ) {
			caughtMismatch = true;
		}
		need( caughtMismatch, "downloadToEngine() failed rejecting transposed snowGridDimX/Y mismatch" );
	}

	gpuEng.shutdown();

	need( steadyAllocs == 0ull,
		  "Steady-state weather loop performed heap allocations: " + std::to_string( steadyAllocs ) );
	need( engGpuBytesAfter == engGpuBytesBefore, "GPU engine resident bytes changed during steady state" );
	need( gpuBytesAfter <= gpuBytesBefore, "GPU currentAllocatedSize grew during steady state" );

	std::printf( "[PASS] Suite 5: Metal 3.1 strict -Werror compile + 5-kernel GPU parity "
				 "(part=%.2e, snow=%.2e, runoff=%.2e, lens=%.2e, optics=%.2e < 1e-4, %.3f ms), "
				 "0 NaN/Inf, 0 steady-state CPU allocs, 0 GPU VRAM growth\n",
				 maxParticleErr, maxSnowErr, maxRunoffErr, maxDropletErr, maxOpticsErr, totalGpuMs );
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
			std::printf( "=== OrraMetal Frontier Weather Lane 2 Verification Suite (%s) ===\n",
						 gpu.name.UTF8String );

			id<MTLLibrary> lib = compileWeatherMetalStrict( gpu, orraRoot );
			testAbiConfigOverridesZeroCostAndVram( gpu, queue, lib, orraRoot );
			testPrecipitationMicrophysics();
			testDeformableSnowGlazeAndMeltHydrology();
			testCameraLensDropletsFrostAndWiper();
			testPhysicalAtmosphericOptics();
			testLiveMetalGpuParityAndZeroSteadyStateAllocs( gpu, queue, lib );

			std::printf( "ALL PRECIPITATION, SNOW, LENS & ATMOSPHERIC OPTICS PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
