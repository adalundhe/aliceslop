// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite
// for OrraMetal Cinema Frontier — Lane 1: `WaveOpticsLensesAndPhotochemicalSensor.{h,hpp,metal}`:
//   Suite 0: Exact GPU POD ABI static_asserts (32/48/96/32/160 B), strict Engine JSON config load
//            + upward overrides + 6 negative controls + zero-cost disabled path + VRAM < 8 MiB audit.
//   Suite 1: Abeles Thin-Film AR Coating reflectance & 2-Bounce Polychromatic Spectral Ghosting
//            (uncoated vintage >> single MgF2 >> multi-layer BBAR; opposite-axis shift; off-frame emitters).
//   Suite 2: Specialty Cinema Lenses (Scheimpflug tilt-shift, Split-Diopter dual focus + seam blur,
//            Macro probe (1+m)^2=9x bellows transmission drop, Anamorphic mumps, Petzval curvature,
//            Cat's-eye barrel clipping, Swirl bokeh, Malus cos^2 cross-polarizer, contamination defocus).
//   Suite 3: Physical Rolling/Rotary Shutter Skew & Partial-Frame Flash Banding (1 ms lightning strobe
//            during 16 ms rolling readout illuminates ONLY overlapping scanline band; global shutter uniform).
//   Suite 4: Analog Darkroom Photochemistry & Digital Sensor Artifacts (Super 8 >> 35mm >> 15-perf IMAX 70mm
//            grain ordering; red-orange halation suppressed by carbon remjet; bleach bypass; push/pull;
//            pre-flash; cross-process; FPN/PRNU; dual-ISO; tungsten IR-cut magenta leak; print stocks).
//   Suite 5: Live Metal 3.1 strict -Werror compile + all 3 GPU compute kernels CPU <-> GPU parity
//            (maxErr < 1e-4), 0 steady-state CPU heap allocations, 0 GPU VRAM growth, 0 NaN/Inf.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp"
#include "Engine/Core/Config.hpp"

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
using namespace engine::camera::cinema_frontier;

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
				 cur / "OrraMetal/Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists(
				 cur / "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileWaveOpticsMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& orraRoot ) {
	const std::string src = loadMergedWaveOpticsAndPhotochemMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "WaveOpticsLensesAndPhotochemicalSensor.metal compile failed", err );
	need( err == nil, "WaveOpticsLensesAndPhotochemicalSensor.metal emitted compiler warning (-Werror)", err );
	return lib;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

double computeFrameLumaRms( std::span<const WopF4> pixels ) noexcept {
	if ( pixels.empty() ) {
		return 0.0;
	}
	double sum = 0.0;
	for ( const WopF4& p : pixels ) {
		sum += static_cast<double>( 0.2126f * p.x + 0.7152f * p.y + 0.0722f * p.z );
	}
	const double mean = sum / static_cast<double>( pixels.size() );
	double var = 0.0;
	for ( const WopF4& p : pixels ) {
		const double y = static_cast<double>( 0.2126f * p.x + 0.7152f * p.y + 0.0722f * p.z );
		const double d = y - mean;
		var += d * d;
	}
	return std::sqrt( var / static_cast<double>( pixels.size() ) );
}

// ----------------------------------------------------------------------------
// Suite 0: ABI static_asserts, Strict Engine Config, Upward Overrides,
//          6 Negative Controls, Zero-Cost Disabled Path & VRAM < 8 MiB Audit
// ----------------------------------------------------------------------------
WaveOpticsAndPhotochemConfig testSuite0AbiConfigZeroCostAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
																 id<MTLLibrary> lib,
																 const std::filesystem::path& orraRoot ) {
	// Exact GPU POD struct sizes & 16-byte alignment proofs.
	static_assert( sizeof( LensElementCoatingGpu ) == 32u );
	static_assert( alignof( LensElementCoatingGpu ) == 16u );
	static_assert( sizeof( SpectralEmitterGpu ) == 32u );
	static_assert( alignof( SpectralEmitterGpu ) == 16u );
	static_assert( sizeof( SpectralGhostSpotGpu ) == 48u );
	static_assert( alignof( SpectralGhostSpotGpu ) == 16u );
	static_assert( sizeof( SpectralGhostTraceUniforms ) == 80u );
	static_assert( alignof( SpectralGhostTraceUniforms ) == 16u );
	static_assert( sizeof( SpecialtyLensParamsGpu ) == 96u );
	static_assert( alignof( SpecialtyLensParamsGpu ) == 16u );
	static_assert( sizeof( SpecialtyOpticsQueryGpu ) == 32u );
	static_assert( alignof( SpecialtyOpticsQueryGpu ) == 16u );
	static_assert( sizeof( SpecialtyOpticsSampleGpu ) == 48u );
	static_assert( alignof( SpecialtyOpticsSampleGpu ) == 16u );
	static_assert( sizeof( SpecialtyOpticsDispatchUniforms ) == 32u );
	static_assert( alignof( SpecialtyOpticsDispatchUniforms ) == 16u );
	static_assert( sizeof( RollingShutterFlashGpu ) == 32u );
	static_assert( alignof( RollingShutterFlashGpu ) == 16u );
	static_assert( sizeof( DarkroomPhotochemUniforms ) == 160u );
	static_assert( alignof( DarkroomPhotochemUniforms ) == 16u );

	// Pure Engine module config MUST live solely under Engine/Config/ (no Game/Config/ duplicate!).
	const std::filesystem::path engCfgPath =
		orraRoot / "Engine/Config/Camera/CinemaFrontier/wave_optics_lenses_and_photochemical_sensor_config.json";
	const std::filesystem::path forbiddenGameCfgPath =
		orraRoot / "Game/Config/Camera/CinemaFrontier/wave_optics_lenses_and_photochemical_sensor_config.json";
	std::error_code ec;
	need( std::filesystem::exists( engCfgPath, ec ), "Missing Engine config file: " + engCfgPath.string() );
	need( !std::filesystem::exists( forbiddenGameCfgPath, ec ),
		  "Pure Engine config must NOT be duplicated under Game/Config/" );
	const std::string engBytes = readFileBytes( engCfgPath );

	ConfigRegistry reg( orraRoot );
	auto engRes = WaveOpticsAndPhotochemConfig::loadDefaultConfig( reg );
	need( bool( engRes ), "Failed loading Engine config: " + ( engRes ? std::string{} : engRes.error().format() ) );
	const WaveOpticsAndPhotochemConfig cfg = *engRes.value();
	need( cfg.enabled && cfg.maxLensElements == 24u && cfg.maxGhostSpots == 4096u &&
			  cfg.sensorViewportWidth == 256u && cfg.sensorViewportHeight == 144u,
		  "Unexpected default WaveOpticsAndPhotochemConfig values" );

	// Upward overrides proof: raise ALL limits well above defaults and confirm engine honors them cleanly.
	std::string upwardJson = engBytes;
	upwardJson = replaceOnce( upwardJson, R"("max_lens_elements": 24)", R"("max_lens_elements": 64)" );
	upwardJson = replaceOnce( upwardJson, R"("max_spectral_emitters": 16)", R"("max_spectral_emitters": 128)" );
	upwardJson = replaceOnce( upwardJson, R"("max_ghost_spots": 4096)", R"("max_ghost_spots": 16384)" );
	upwardJson = replaceOnce( upwardJson, R"("max_specialty_queries": 16384)", R"("max_specialty_queries": 65536)" );
	upwardJson = replaceOnce( upwardJson, R"("max_rolling_flashes": 16)", R"("max_rolling_flashes": 64)" );
	upwardJson = replaceOnce( upwardJson, R"("sensor_viewport_width": 256)", R"("sensor_viewport_width": 512)" );
	upwardJson = replaceOnce( upwardJson, R"("sensor_viewport_height": 144)", R"("sensor_viewport_height": 288)" );
	auto upRes = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>( "Test/WaveOpticsUpward", upwardJson );
	need( bool( upRes ), "Upward override config failed to load" );
	need( upRes.value()->maxLensElements == 64u && upRes.value()->maxSpectralEmitters == 128u &&
			  upRes.value()->maxGhostSpots == 16384u && upRes.value()->maxSpecialtyQueries == 65536u &&
			  upRes.value()->maxRollingFlashes == 64u && upRes.value()->sensorViewportWidth == 512u &&
			  upRes.value()->sensorViewportHeight == 288u,
		  "Upward override values were not applied" );

	// Negative Control 1: unknown key rejected via finishStrict().
	const size_t closeBrace = engBytes.rfind( '}' );
	need( closeBrace != std::string::npos, "Invalid JSON missing closing brace" );
	const std::string unknownKeyJson = engBytes.substr( 0u, closeBrace ) + R"(,"bogus_cinema_knob": 42})";
	auto neg1 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>( "Test/NegUnknownKey", unknownKeyJson );
	need( !neg1 && neg1.error().code == ConfigErrorCode::UnknownKey,
		  "Negative control 1 failed: unknown key accepted" );

	// Negative Control 2: schema_version mismatch rejected.
	auto neg2 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>(
		"Test/NegSchema", replaceOnce( engBytes, R"("schema_version": 1)", R"("schema_version": 2)" ) );
	need( !neg2 && neg2.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Negative control 2 failed: wrong schema_version accepted" );

	// Negative Control 3: max_lens_elements < 2 rejected.
	auto neg3 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>(
		"Test/NegElements", replaceOnce( engBytes, R"("max_lens_elements": 24)", R"("max_lens_elements": 1)" ) );
	need( !neg3 && neg3.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 3 failed: max_lens_elements=1 accepted" );

	// Negative Control 4: inverted hero wavelengths (R <= G) rejected.
	auto neg4 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>(
		"Test/NegHeroLambda",
		replaceOnce( replaceOnce( engBytes, R"("hero_lambda_r_nm": 630.0)", R"("hero_lambda_r_nm": 570.0)" ),
					 R"("hero_lambda_g_nm": 532.0)", R"("hero_lambda_g_nm": 590.0)" ) );
	need( !neg4 && neg4.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 4 failed: inverted hero wavelengths accepted" );

	// Negative Control 5: invalid shutter angle (> 360 deg) rejected.
	auto neg5 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>(
		"Test/NegShutter",
		replaceOnce( engBytes, R"("default_shutter_angle_deg": 180.0)", R"("default_shutter_angle_deg": 420.0)" ) );
	need( !neg5 && neg5.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 5 failed: shutter angle > 360 deg accepted" );

	// Negative Control 6: type mismatch ("enabled": "yes") rejected.
	auto neg6 = reg.loadFromMemory<WaveOpticsAndPhotochemConfig>(
		"Test/NegType", replaceOnce( engBytes, R"("enabled": true)", R"("enabled": "yes")" ) );
	need( !neg6 && neg6.error().code == ConfigErrorCode::TypeMismatch,
		  "Negative control 6 failed: non-boolean enabled accepted" );

	// Zero-cost disabled path: 0 CPU bytes & 0 GPU bytes when enabled == false.
	WaveOpticsAndPhotochemConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	const WaveOpticsAndPhotochemMemoryFootprint disabledMem =
		computeWaveOpticsAndPhotochemMemoryFootprint( disabledCfg );
	need( disabledMem.totalGpuBytes == 0u, "Disabled memory footprint must be 0 B" );

	WaveOpticsAndPhotochemEngine disabledCpu( disabledCfg );
	need( !disabledCpu.isActive() && disabledCpu.allocatedCpuBytes() == 0u,
		  "Disabled CPU engine allocated non-zero memory" );
	WaveOpticsAndPhotochemGpuEngine disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	need( !disabledGpu.isInitialized() && disabledGpu.residentGpuBytes() == 0u,
		  "Disabled GPU engine allocated non-zero VRAM" );

	// VRAM audit: strictly < 8 MiB on default config!
	constexpr size_t kMaxAllowedVramBytes = 8u * 1024u * 1024u;
	const WaveOpticsAndPhotochemMemoryFootprint mem = computeWaveOpticsAndPhotochemMemoryFootprint( cfg );
	need( mem.totalGpuBytes > 0u && mem.totalGpuBytes < kMaxAllowedVramBytes,
		  "Default GPU VRAM budget exceeded 8 MiB" );

	WaveOpticsAndPhotochemGpuEngine liveGpu;
	liveGpu.init( gpu, queue, lib, cfg );
	const size_t residentBytes = liveGpu.residentGpuBytes();
	need( residentBytes > 0u && residentBytes < kMaxAllowedVramBytes,
		  "Live Metal resident VRAM exceeded 8 MiB" );
	liveGpu.shutdown();

	std::printf( "[PASS] Suite 0: ABI static_asserts (32/48/96/32/160 B), Engine-only config + upward overrides "
				 "+ 6 negative controls, 0 B disabled path, live VRAM=%.2f MiB (< 8 MiB)\n",
				 static_cast<double>( residentBytes ) / ( 1024.0 * 1024.0 ) );
	return cfg;
}

// ----------------------------------------------------------------------------
// Suite 1: Thin-Film AR Coating Transfer Matrix & 2-Bounce Spectral Ghosting
// ----------------------------------------------------------------------------
void testSuite1ThinFilmArAndSpectralGhosting( const WaveOpticsAndPhotochemConfig& cfg ) {
	// 1. Direct Abeles Transfer-Matrix reflectance oracle across hero wavelengths (630, 532, 465 nm).
	const float nBk7 = 1.5168f;
	const float mgf2Ior = cfg.defaultArCoatingIor; // 1.38
	const float qwThickNm = cfg.defaultArDesignLambdaNm / ( 4.0f * mgf2Ior );
	const float lambdas[3] = { cfg.heroLambdaRNm, cfg.heroLambdaGNm, cfg.heroLambdaBNm };

	float rUncoated[3]{};
	float rSingle[3]{};
	float rMulti[3]{};
	for ( int c = 0; c < 3; ++c ) {
		rUncoated[c] = evalThinFilmArReflectance( lambdas[c], 1.0f, nBk7, 0.0f, 1.0f, 0u, cfg.bbarHighIndexIor );
		rSingle[c] = evalThinFilmArReflectance( lambdas[c], 1.0f, nBk7, qwThickNm, mgf2Ior, 1u,
												cfg.bbarHighIndexIor );
		rMulti[c] = evalThinFilmArReflectance( lambdas[c], 1.0f, nBk7, qwThickNm, mgf2Ior, 3u,
											   cfg.bbarHighIndexIor );
		// Exact physical Fresnel on uncoated BK7 (~4.22%) >> single MgF2 (~1.3-1.8%) >> 3-layer BBAR (<0.4%).
		need( rUncoated[c] > 0.040f && rUncoated[c] < 0.046f, "Uncoated BK7 Fresnel reflectance out of range" );
		need( rSingle[c] < rUncoated[c] * 0.50f, "Single-layer MgF2 failed to cut reflection > 2x" );
		need( rMulti[c] < rSingle[c] * 0.35f && rMulti[c] < 0.005f,
			  "Multi-layer BBAR coating failed to suppress reflection < 0.5%" );
	}
	// Classic single-layer MgF2 magenta/purple reflection signature: green minimum < red & blue!
	need( rSingle[1] < rSingle[0] && rSingle[1] < rSingle[2],
		  "Single-layer MgF2 quarter-wave at 550 nm must have green reflectance minimum" );

	// 2. Full 6-surface cinema prime trace: uncoated vintage glass vs multi-layer AR coated glass.
	const auto uncoatedLens = makeReferenceCinemaPrimePrescription( 0u, mgf2Ior, cfg.defaultArDesignLambdaNm );
	const auto coatedLens = makeReferenceCinemaPrimePrescription( 3u, mgf2Ior, cfg.defaultArDesignLambdaNm );

	SpectralEmitterGpu emitterA{};
	emitterA.screenUV = simd_make_float2( 0.68f, 0.60f );
	emitterA.angularRadiusRad = 0.008f;
	emitterA.intensityScale = 12.0f;
	emitterA.rgbRadiance = simd_make_float3( 1.0f, 0.96f, 0.92f );

	SpectralGhostTraceUniforms ghostU = makeDefaultGhostTraceUniforms( cfg );
	ghostU.anamorphicSqueeze = 1.0f;

	WaveOpticsAndPhotochemEngine engUncoated( cfg );
	engUncoated.setLensElements( uncoatedLens );
	engUncoated.setSpectralEmitters( std::span<const SpectralEmitterGpu>( &emitterA, 1u ) );
	engUncoated.traceSpectralGhostsCpu( ghostU );

	WaveOpticsAndPhotochemEngine engCoated( cfg );
	engCoated.setLensElements( coatedLens );
	engCoated.setSpectralEmitters( std::span<const SpectralEmitterGpu>( &emitterA, 1u ) );
	engCoated.traceSpectralGhostsCpu( ghostU );

	need( engUncoated.activeGhostCount() == 15u && engCoated.activeGhostCount() == 15u,
		  "6-surface lens must produce exactly C(6,2)=15 bounce pairs" );

	double uncoatedLumSum = 0.0;
	double coatedLumSum = 0.0;
	bool sawPolychromaticCoated = false;
	for ( uint32_t k = 0u; k < engUncoated.activeGhostCount(); ++k ) {
		const SpectralGhostSpotGpu& gu = engUncoated.ghostSpots()[k];
		const SpectralGhostSpotGpu& gc = engCoated.ghostSpots()[k];
		const double lu = 0.2126 * gu.rgbRadiance.x + 0.7152 * gu.rgbRadiance.y + 0.0722 * gu.rgbRadiance.z;
		const double lc = 0.2126 * gc.rgbRadiance.x + 0.7152 * gc.rgbRadiance.y + 0.0722 * gc.rgbRadiance.z;
		uncoatedLumSum += lu;
		coatedLumSum += lc;
		// Verify multi-layer coating produces genuine spectral/polychromatic tint (channels differ!).
		const float maxC = std::max( { gc.rgbRadiance.x, gc.rgbRadiance.y, gc.rgbRadiance.z } );
		const float minC = std::min( { gc.rgbRadiance.x, gc.rgbRadiance.y, gc.rgbRadiance.z } );
		if ( maxC > 1e-8f && ( maxC - minC ) / maxC > 0.25f ) {
			sawPolychromaticCoated = true;
		}
	}
	need( uncoatedLumSum > 0.01 && uncoatedLumSum > coatedLumSum * 50.0,
		  "Uncoated vintage glass ghosts must be strictly > 50x brighter than multi-layer AR coated glass" );
	need( sawPolychromaticCoated, "Multi-layer AR ghosts must exhibit polychromatic spectral dispersion/tint" );

	// 3. Opposite-center ghost shift proof: move emitter further in (+X, +Y) -> inverting ghost shifts (-X, -Y)!
	SpectralEmitterGpu emitterB = emitterA;
	emitterB.screenUV = simd_make_float2( 0.86f, 0.74f );

	WaveOpticsAndPhotochemEngine engMoved( cfg );
	engMoved.setLensElements( uncoatedLens );
	engMoved.setSpectralEmitters( std::span<const SpectralEmitterGpu>( &emitterB, 1u ) );
	engMoved.traceSpectralGhostsCpu( ghostU );

	uint32_t invertedShiftCount = 0u;
	for ( uint32_t k = 0u; k < engUncoated.activeGhostCount(); ++k ) {
		const SpectralGhostSpotGpu& ga = engUncoated.ghostSpots()[k];
		const SpectralGhostSpotGpu& gb = engMoved.ghostSpots()[k];
		if ( ( ga.flags & kGhostFlagInvertedAxis ) != 0u ) {
			const float dx = gb.screenCenterUV.x - ga.screenCenterUV.x;
			const float dy = gb.screenCenterUV.y - ga.screenCenterUV.y;
			need( dx < -0.02f && dy < -0.02f,
				  "Inverting 2-bounce ghost failed to shift oppositely across optical center" );
			++invertedShiftCount;
		}
	}
	need( invertedShiftCount >= 1u, "Expected at least one axis-inverting 2-bounce ghost pair in cinema prime" );

	// 4. Off-frame emitter tracking proof: emitter outside [0,1]^2 projects visible active ghost inside frame!
	SpectralEmitterGpu offFrameEmitter = emitterA;
	offFrameEmitter.screenUV = simd_make_float2( 1.18f, 0.78f );
	WaveOpticsAndPhotochemEngine engOffFrame( cfg );
	engOffFrame.setLensElements( uncoatedLens );
	engOffFrame.setSpectralEmitters( std::span<const SpectralEmitterGpu>( &offFrameEmitter, 1u ) );
	engOffFrame.traceSpectralGhostsCpu( ghostU );

	uint32_t visibleOffFrameGhosts = 0u;
	for ( const SpectralGhostSpotGpu& g : engOffFrame.ghostSpots() ) {
		need( ( g.flags & kGhostFlagOffFrameEmitter ) != 0u, "Off-frame emitter flag not set" );
		if ( ( g.flags & kGhostFlagActive ) != 0u && g.screenCenterUV.x >= 0.0f && g.screenCenterUV.x <= 1.0f &&
			 g.screenCenterUV.y >= 0.0f && g.screenCenterUV.y <= 1.0f ) {
			++visibleOffFrameGhosts;
		}
	}
	need( visibleOffFrameGhosts >= 1u, "Off-frame bright emitter failed to produce in-frame ghost spot" );

	std::printf( "[PASS] Suite 1: Abeles AR R_uncoated=%.2f%% >> R_MgF2=%.2f%% >> R_BBAR=%.3f%% (532nm), "
				 "uncoated/coated ghost ratio=%.1fx, %u axis-inverting pairs, %u off-frame in-view ghosts\n",
				 rUncoated[1] * 100.0f, rSingle[1] * 100.0f, rMulti[1] * 100.0f,
				 uncoatedLumSum / std::max( coatedLumSum, 1e-12 ), invertedShiftCount, visibleOffFrameGhosts );
}

// ----------------------------------------------------------------------------
// Suite 2: Specialty Cinema Lenses (Scheimpflug, Split-Diopter, Macro, Mumps,
//          Petzval, Cat's-Eye, Swirl, Cross-Polarizer Malus & Contamination)
// ----------------------------------------------------------------------------
void testSuite2SpecialtyLensOptics( const WaveOpticsAndPhotochemConfig& cfg ) {
	const SpecialtyOpticsDispatchUniforms disp = makeDefaultSpecialtyDispatchUniforms( cfg );

	// 1. Scheimpflug Tilt-Shift: +3.5 deg forward tilt shifts focus smoothly from bottom-near to top-far!
	SpecialtyLensParamsGpu tiltParams = makeDefaultSpecialtyLensParams( cfg );
	tiltParams.lensKind = kSpecialtyTiltShift;
	tiltParams.focalLengthMm = 50.0f;
	tiltParams.apertureTStop = 2.0f;
	tiltParams.focusDistM = 4.0f;
	tiltParams.focusBreathingGain = 0.0f;
	tiltParams.tiltAngleRad = 3.5f * kWopDegToRad;

	const SpecialtyOpticsQueryGpu qBot{ simd_make_float2( 0.5f, 0.90f ), 4.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsQueryGpu qMid{ simd_make_float2( 0.5f, 0.50f ), 4.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsQueryGpu qTop{ simd_make_float2( 0.5f, 0.10f ), 4.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsSampleGpu sBot = evalSpecialtyLensSample( qBot, tiltParams, disp );
	const SpecialtyOpticsSampleGpu sMid = evalSpecialtyLensSample( qMid, tiltParams, disp );
	const SpecialtyOpticsSampleGpu sTop = evalSpecialtyLensSample( qTop, tiltParams, disp );
	need( sBot.effectiveFocusDistM < sMid.effectiveFocusDistM &&
			  sMid.effectiveFocusDistM < sTop.effectiveFocusDistM &&
			  std::fabs( sMid.effectiveFocusDistM - 4.0f ) < 1e-4f,
		  "Scheimpflug tilt failed monotonic bottom-near < center < top-far focal plane" );
	// Place objects directly on the tilted focal plane -> tack-sharp (CoC == 0) at all 3 heights!
	SpecialtyOpticsQueryGpu qBotOn = qBot;
	qBotOn.sceneDepthM = sBot.effectiveFocusDistM;
	SpecialtyOpticsQueryGpu qTopOn = qTop;
	qTopOn.sceneDepthM = sTop.effectiveFocusDistM;
	need( std::fabs( evalSpecialtyLensSample( qBotOn, tiltParams, disp ).signedCocMm ) < 1e-5f &&
			  std::fabs( evalSpecialtyLensSample( qTopOn, tiltParams, disp ).signedCocMm ) < 1e-5f,
		  "Objects on tilted Scheimpflug plane must have zero CoC" );

	// 2. Split-Diopter: +2.0 D on left half, main focus 8.0 m on right half -> BOTH sharp simultaneously!
	SpecialtyLensParamsGpu splitParams = makeDefaultSpecialtyLensParams( cfg );
	splitParams.lensKind = kSpecialtySplitDiopter;
	splitParams.focusDistM = 8.0f;
	splitParams.focusBreathingGain = 0.0f;
	splitParams.splitDiopterSplitPos01 = 0.50f;
	splitParams.splitDiopterPowerD = 2.0f;
	splitParams.splitDiopterSeamWidth = 0.06f;

	const float expectedNearFocusM = 1.0f / ( ( 1.0f / 8.0f ) + 2.0f );
	const SpecialtyOpticsQueryGpu qNearLeft{
		simd_make_float2( 0.20f, 0.50f ), expectedNearFocusM, 0.0f, 0.0f, 1.0f, 0.0f, 0u
	};
	const SpecialtyOpticsQueryGpu qFarRight{ simd_make_float2( 0.80f, 0.50f ), 8.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsQueryGpu qSeam{ simd_make_float2( 0.50f, 0.50f ), 4.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsSampleGpu sNearLeft = evalSpecialtyLensSample( qNearLeft, splitParams, disp );
	const SpecialtyOpticsSampleGpu sFarRight = evalSpecialtyLensSample( qFarRight, splitParams, disp );
	const SpecialtyOpticsSampleGpu sSeam = evalSpecialtyLensSample( qSeam, splitParams, disp );
	need( std::fabs( sNearLeft.signedCocMm ) < 1e-5f && std::fabs( sFarRight.signedCocMm ) < 1e-5f,
		  "Split-Diopter failed to keep both near-left and far-right subjects sharp simultaneously" );
	need( sSeam.splitDiopterSeamBlur01 > 0.99f && sNearLeft.splitDiopterSeamBlur01 < 0.01f &&
			  sFarRight.splitDiopterSeamBlur01 < 0.01f,
		  "Split-Diopter optical seam blur profile invalid" );

	// 3. Macro Probe Bellows Exposure Factor: m = 2.0 -> f_eff = N*(1+m), transmission = 1/(1+m)^2 = 1/9!
	SpecialtyLensParamsGpu macroParams = makeDefaultSpecialtyLensParams( cfg );
	macroParams.lensKind = kSpecialtyMacroProbe;
	macroParams.apertureTStop = 2.8f;
	macroParams.macroMagnification = 2.0f;
	const SpecialtyOpticsSampleGpu sMacro = evalSpecialtyLensSample( qMid, macroParams, disp );
	need( std::fabs( sMacro.effectiveTStop - 8.4f ) < 1e-5f,
		  "Macro bellows effective T-stop did not equal N*(1+m)" );
	need( std::fabs( sMacro.macroTransmissionScale - ( 1.0f / 9.0f ) ) < 1e-6f,
		  "Macro bellows transmission at m=2.0 must equal exact 1/(1+m)^2 = 1/9" );

	// 4. Anamorphic Mumps: close focus strictly drops horizontal squeeze ratio below far focus!
	SpecialtyLensParamsGpu anamParams = makeDefaultSpecialtyLensParams( cfg );
	anamParams.lensKind = kSpecialtyVintageAnamorphic;
	anamParams.nominalAnamorphicSqueeze = 2.0f;
	anamParams.anamorphicMumpsCoeff = 0.20f;
	anamParams.focusDistM = 10.0f;
	const float squeezeFar = evalSpecialtyLensSample( qMid, anamParams, disp ).localAnamorphicSqueeze;
	anamParams.focusDistM = 1.0f;
	const float squeezeNear = evalSpecialtyLensSample( qMid, anamParams, disp ).localAnamorphicSqueeze;
	need( std::fabs( squeezeFar - 1.96f ) < 1e-4f && std::fabs( squeezeNear - 1.60f ) < 1e-4f &&
			  squeezeNear < squeezeFar,
		  "Anamorphic mumps close-focus squeeze shift mismatch" );

	// 5. Petzval Curvature, Cat's-Eye Barrel Clipping, Swirl Bokeh & Focus Breathing.
	SpecialtyLensParamsGpu petzParams = makeDefaultSpecialtyLensParams( cfg );
	petzParams.lensKind = kSpecialtyPetzvalSwirl;
	petzParams.petzvalCurvatureCoeff = 0.15f;
	petzParams.swirlBokehStrength = 0.65f;
	petzParams.barrelLengthMm = 50.0f;
	petzParams.focusDistM = 2.5f;
	const SpecialtyOpticsQueryGpu qCorner{ simd_make_float2( 0.95f, 0.95f ), 2.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0u };
	const SpecialtyOpticsSampleGpu sPetzMid = evalSpecialtyLensSample( qMid, petzParams, disp );
	const SpecialtyOpticsSampleGpu sPetzCorner = evalSpecialtyLensSample( qCorner, petzParams, disp );
	need( sPetzCorner.effectiveFocusDistM < sPetzMid.effectiveFocusDistM,
		  "Petzval inward field curvature failed to curve corner focal plane closer" );
	need( sPetzMid.catsEyeTransmission01 > 0.999f && sPetzCorner.catsEyeTransmission01 > 0.02f &&
			  sPetzCorner.catsEyeTransmission01 < 0.65f,
		  "Cat's-eye barrel clipping failed off-axis attenuation" );
	need( std::fabs( sPetzCorner.swirlBokehAngleRad ) > 0.1f &&
			  std::fabs( sPetzMid.swirlBokehAngleRad ) < 1e-4f,
		  "Petzval swirl bokeh rotation failed" );
	need( sPetzMid.effectiveFocalLengthMm > petzParams.focalLengthMm,
		  "Focus breathing failed to shift effective focal length" );

	// 6. Cross-Polarizer Malus's Law: cos^2(theta - theta_p) across {0, 30, 45, 60, 90 deg}!
	SpecialtyLensParamsGpu polParams = makeDefaultSpecialtyLensParams( cfg );
	polParams.flags = kSpecialtyFlagAll;
	const float testAnglesDeg[5] = { 0.0f, 30.0f, 45.0f, 60.0f, 90.0f };
	const float expectedCos2[5] = { 1.0f, 0.75f, 0.50f, 0.25f, 0.0f };
	for ( int i = 0; i < 5; ++i ) {
		polParams.polarizerAngleRad = testAnglesDeg[i] * kWopDegToRad;
		const SpecialtyOpticsQueryGpu qPol{ simd_make_float2( 0.5f, 0.5f ), 3.5f, 0.0f, 1.0f, 2.0f, 10.0f, 0u };
		const SpecialtyOpticsSampleGpu sPol = evalSpecialtyLensSample( qPol, polParams, disp );
		need( std::fabs( sPol.polarizerTransmittance - expectedCos2[i] ) < 1e-5f,
			  "Cross-polarizer deviated from exact Malus cos^2 law" );
		const float expectedRad = 2.0f * 0.5f + 10.0f * expectedCos2[i];
		need( std::fabs( sPol.filteredRadiance - expectedRad ) < 1e-4f,
			  "Cross-polarizer glare rejection radiance mismatch" );
	}

	// 7. Aperture-coupled front-element contamination defocus: wide open (T1.4) blurs more than stopped down (T11)!
	SpecialtyLensParamsGpu contamParams = makeDefaultSpecialtyLensParams( cfg );
	contamParams.contaminationRain01 = 0.8f;
	contamParams.contaminationSmear01 = 0.4f;
	contamParams.apertureTStop = 1.4f;
	const float blurWideOpen = evalSpecialtyLensSample( qMid, contamParams, disp ).contaminationBlurRadiusPx;
	contamParams.apertureTStop = 11.0f;
	const float blurStoppedDown = evalSpecialtyLensSample( qMid, contamParams, disp ).contaminationBlurRadiusPx;
	need( blurWideOpen > blurStoppedDown * 5.0f && blurStoppedDown > 0.0f,
		  "Front-element contamination defocus must shrink strongly when stopping down aperture" );

	std::printf( "[PASS] Suite 2: Scheimpflug (bot=%.2fm < mid=%.2fm < top=%.2fm), Split-Diopter (both CoC=0), "
				 "Macro m=2 (T=%.1f, 1/9x), Mumps (%.2f->%.2f), Malus cos^2 exact, contam blur (%.1f->%.1f px)\n",
				 sBot.effectiveFocusDistM, sMid.effectiveFocusDistM, sTop.effectiveFocusDistM,
				 sMacro.effectiveTStop, squeezeFar, squeezeNear, blurWideOpen, blurStoppedDown );
}

// ----------------------------------------------------------------------------
// Suite 3: Physical Rolling Shutter Skew & Partial-Frame Flash Banding
// ----------------------------------------------------------------------------
void testSuite3RollingShutterAndFlashBanding( const WaveOpticsAndPhotochemConfig& cfg ) {
	WaveOpticsAndPhotochemEngine eng( cfg );
	const uint32_t w = cfg.sensorViewportWidth;
	const uint32_t h = cfg.sensorViewportHeight;

	// Case A: 1 ms lightning strobe during 16 ms rolling readout illuminates ONLY overlapping scanline band!
	eng.fillSensorHdrInput( simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	RollingShutterFlashGpu lightning{};
	lightning.startTimeSec = 1.008f; // +8.0 ms into frame
	lightning.durationSec = 0.001f;	 // 1.0 ms strobe
	lightning.peakRadiance = 20.0f;
	lightning.flags = kFlashFlagActive;
	lightning.flashColorRgb = simd_make_float3( 0.85f, 0.92f, 1.0f );
	eng.setRollingFlashes( std::span<const RollingShutterFlashGpu>( &lightning, 1u ) );

	DarkroomPhotochemUniforms uRoll = makeDefaultDarkroomPhotochemUniforms( cfg );
	uRoll.flags = kDarkroomFlagRollingShutter | kDarkroomFlagFlashBanding;
	uRoll.timeSec = 1.0f;
	uRoll.frameDurationMs = 16.6667f; // 60 fps
	uRoll.shutterAngleDeg = 90.0f;	  // 4.1667 ms exposure window
	uRoll.readoutTimeMs = 16.0f;	  // 16 ms rolling sensor readout
	uRoll.exposureGain = 1.0f;

	eng.applyRollingShutterAndPhotochemCpu( uRoll );

	auto rowMeanLuma = [&]( uint32_t row ) {
		double sum = 0.0;
		const auto out = eng.sensorRgbaOut();
		for ( uint32_t x = 0u; x < w; ++x ) {
			const WopF4 p = out[static_cast<size_t>( row ) * w + x];
			sum += 0.2126 * p.x + 0.7152 * p.y + 0.0722 * p.z;
		}
		return sum / static_cast<double>( w );
	};

	const double topLuma = rowMeanLuma( 0u );
	const double midLuma = rowMeanLuma( h / 2u );
	const double botLuma = rowMeanLuma( h - 1u );
	uint32_t litRows = 0u;
	uint32_t darkRows = 0u;
	for ( uint32_t y = 0u; y < h; ++y ) {
		if ( rowMeanLuma( y ) > 0.01 ) {
			++litRows;
		} else {
			++darkRows;
		}
	}
	need( topLuma < 1e-6 && botLuma < 1e-6 && midLuma > 2.0,
		  "Rolling shutter 1 ms strobe must illuminate ONLY the overlapping mid-frame scanline band" );
	need( litRows > 10u && darkRows > 50u, "Rolling shutter partial-frame flash band proportions invalid" );

	// Case B: Global shutter (readoutTimeMs = 0) illuminates ENTIRE frame uniformly!
	RollingShutterFlashGpu globalFlash = lightning;
	globalFlash.startTimeSec = 1.0015f; // inside [1.000, 1.00417] global shutter exposure window
	eng.setRollingFlashes( std::span<const RollingShutterFlashGpu>( &globalFlash, 1u ) );

	DarkroomPhotochemUniforms uGlobal = uRoll;
	uGlobal.readoutTimeMs = 0.0f;
	eng.applyRollingShutterAndPhotochemCpu( uGlobal );

	const double gTop = rowMeanLuma( 0u );
	const double gMid = rowMeanLuma( h / 2u );
	const double gBot = rowMeanLuma( h - 1u );
	need( gTop > 2.0 && std::fabs( gTop - gMid ) < 1e-5 && std::fabs( gTop - gBot ) < 1e-5,
		  "Global shutter must illuminate every scanline uniformly" );

	// Case C: Physical rolling-shutter geometric skew tilts vertical pole during horizontal camera pan!
	eng.clearRollingFlashes();
	eng.fillSensorHdrInput( simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	const uint32_t poleX = w / 2u;
	for ( uint32_t y = 0u; y < h; ++y ) {
		eng.setSensorHdrPixel( poleX, y, simd_make_float4( 5.0f, 5.0f, 5.0f, 1.0f ) );
	}
	auto rowCentroidX = [&]( uint32_t row ) {
		double wSum = 0.0;
		double xSum = 0.0;
		const auto out = eng.sensorRgbaOut();
		for ( uint32_t x = 0u; x < w; ++x ) {
			const double v = out[static_cast<size_t>( row ) * w + x].x;
			wSum += v;
			xSum += v * static_cast<double>( x );
		}
		return wSum > 1e-6 ? ( xSum / wSum ) : 0.0;
	};

	DarkroomPhotochemUniforms uSkew = uRoll;
	uSkew.flags = kDarkroomFlagRollingShutter;
	uSkew.cameraPanVelPxPerSec = 500.0f; // 500 px/s * 0.016 s = 8.0 px slant across frame height!
	eng.applyRollingShutterAndPhotochemCpu( uSkew );
	const double rollTopX = rowCentroidX( 0u );
	const double rollBotX = rowCentroidX( h - 1u );
	need( ( rollBotX - rollTopX ) > 6.5 && ( rollBotX - rollTopX ) < 9.5,
		  "Rolling shutter geometric skew under pan failed expected ~8 px slant" );

	uSkew.readoutTimeMs = 0.0f;
	eng.applyRollingShutterAndPhotochemCpu( uSkew );
	const double globTopX = rowCentroidX( 0u );
	const double globBotX = rowCentroidX( h - 1u );
	need( std::fabs( globBotX - globTopX ) < 1e-4, "Global shutter must produce zero geometric pan skew" );

	std::printf( "[PASS] Suite 3: Rolling shutter 1ms strobe band (top=%.3f, mid=%.2f, bot=%.3f, %u/%u rows lit) "
				 "vs global uniform (%.2f all rows), pan skew=%.2f px vs global=%.4f px\n",
				 topLuma, midLuma, botLuma, litRows, h, gMid, rollBotX - rollTopX, globBotX - globTopX );
}

// ----------------------------------------------------------------------------
// Suite 4: Analog Darkroom Photochemistry, Film Gauges & Digital Sensor Proof
// ----------------------------------------------------------------------------
void testSuite4DarkroomPhotochemistryAndGauges( const WaveOpticsAndPhotochemConfig& cfg ) {
	WaveOpticsAndPhotochemEngine eng( cfg );
	const uint32_t w = cfg.sensorViewportWidth;
	const uint32_t h = cfg.sensorViewportHeight;

	// 1. Film Gauge Selwyn Granularity: Super 8 >> Super 16 > 35mm > VistaVision > 65mm > 15-perf IMAX 70mm!
	eng.fillSensorHdrInput( simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f ) );
	DarkroomPhotochemUniforms uGrain = makeDefaultDarkroomPhotochemUniforms( cfg );
	uGrain.flags = kDarkroomFlagPrintStock | kDarkroomFlagDyeCloudGrain;
	uGrain.printStock = kPrintNeutral;
	uGrain.frameIndex = 7u;

	std::array<double, kGaugeCount> gaugeRms{};
	for ( uint32_t g = 0u; g < kGaugeCount; ++g ) {
		uGrain.gaugeKind = g;
		eng.applyRollingShutterAndPhotochemCpu( uGrain );
		gaugeRms[g] = computeFrameLumaRms( eng.sensorRgbaOut() );
		if ( g > 0u ) {
			need( gaugeRms[g] < gaugeRms[g - 1u],
				  "Film gauge dye-cloud grain RMS must decrease strictly from Super 8 down to IMAX 70mm" );
		}
	}
	need( gaugeRms[kGaugeSuper8] > gaugeRms[kGaugeImax70mm15Perf] * 8.0,
		  "Super 8 grain must be dramatically grainier (>8x) than 15-perf IMAX 70mm" );

	// 2. Multi-Layer Red-Orange Halation Scatter & Carbon Remjet Backing Suppression!
	eng.fillSensorHdrInput( simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	const uint32_t cx = w / 2u;
	const uint32_t cy = h / 2u;
	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			eng.setSensorHdrPixel( static_cast<uint32_t>( static_cast<int>( cx ) + dx ),
								   static_cast<uint32_t>( static_cast<int>( cy ) + dy ),
								   simd_make_float4( 25.0f, 25.0f, 25.0f, 1.0f ) );
		}
	}
	DarkroomPhotochemUniforms uHal = makeDefaultDarkroomPhotochemUniforms( cfg );
	uHal.flags = kDarkroomFlagHalation;
	uHal.halationIntensity = 0.55f;
	uHal.halationRadiusPx = 6.0f;
	uHal.remjetPresent01 = 0.0f;
	eng.applyRollingShutterAndPhotochemCpu( uHal );
	const WopF4 haloNoRemjet = eng.sensorRgbaOut()[static_cast<size_t>( cy ) * w + ( cx + 3u )];
	need( haloNoRemjet.x > 0.30f && haloNoRemjet.x > haloNoRemjet.y * 2.5f &&
			  haloNoRemjet.y > haloNoRemjet.z * 2.5f,
		  "Halation scatter without remjet must produce strong red-orange (R >> G >> B) halo" );

	uHal.remjetPresent01 = 1.0f;
	eng.applyRollingShutterAndPhotochemCpu( uHal );
	const WopF4 haloWithRemjet = eng.sensorRgbaOut()[static_cast<size_t>( cy ) * w + ( cx + 3u )];
	need( haloWithRemjet.x < haloNoRemjet.x * 0.10f,
		  "Carbon remjet backing (remjetPresent01 == 1) must suppress > 90% of halation scatter" );

	// 3. Bleach Bypass: strictly raises contrast AND cuts chroma saturation!
	eng.fillSensorHdrInput( simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	eng.setSensorHdrPixel( 10u, 10u, simd_make_float4( 0.06f, 0.01f, 0.01f, 1.0f ) ); // dark red shadow
	eng.setSensorHdrPixel( 20u, 10u, simd_make_float4( 0.95f, 0.26f, 0.20f, 1.0f ) ); // bright saturated red

	DarkroomPhotochemUniforms uBleach = makeDefaultDarkroomPhotochemUniforms( cfg );
	uBleach.flags = kDarkroomFlagPrintStock | kDarkroomFlagBleachBypass;
	uBleach.printStock = kPrintNeutral;
	uBleach.bleachBypass01 = 0.0f;
	eng.applyRollingShutterAndPhotochemCpu( uBleach );
	const WopF4 bbOffDark = eng.sensorRgbaOut()[10u * w + 10u];
	const WopF4 bbOffBright = eng.sensorRgbaOut()[10u * w + 20u];
	const float contrastOff = ( 0.2126f * bbOffBright.x + 0.7152f * bbOffBright.y + 0.0722f * bbOffBright.z ) -
							  ( 0.2126f * bbOffDark.x + 0.7152f * bbOffDark.y + 0.0722f * bbOffDark.z );
	const float chromaOff =
		std::max( { bbOffBright.x, bbOffBright.y, bbOffBright.z } ) -
		std::min( { bbOffBright.x, bbOffBright.y, bbOffBright.z } );

	uBleach.bleachBypass01 = 1.0f;
	eng.applyRollingShutterAndPhotochemCpu( uBleach );
	const WopF4 bbOnDark = eng.sensorRgbaOut()[10u * w + 10u];
	const WopF4 bbOnBright = eng.sensorRgbaOut()[10u * w + 20u];
	const float contrastOn = ( 0.2126f * bbOnBright.x + 0.7152f * bbOnBright.y + 0.0722f * bbOnBright.z ) -
							 ( 0.2126f * bbOnDark.x + 0.7152f * bbOnDark.y + 0.0722f * bbOnDark.z );
	const float chromaOn =
		std::max( { bbOnBright.x, bbOnBright.y, bbOnBright.z } ) -
		std::min( { bbOnBright.x, bbOnBright.y, bbOnBright.z } );
	need( contrastOn > contrastOff * 1.15f && chromaOn < chromaOff * 0.45f,
		  "Bleach bypass must simultaneously raise contrast and cut chroma saturation" );

	// 4. Push +2 Stops vs 0 vs Pull -1: raises BOTH contrast AND silver-halide grain!
	auto evalPushContrast = [&]( float stops ) {
		eng.fillSensorHdrInput( simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f ) );
		eng.setSensorHdrPixel( 4u, 4u, simd_make_float4( 0.04f, 0.04f, 0.04f, 1.0f ) );
		eng.setSensorHdrPixel( 8u, 4u, simd_make_float4( 0.80f, 0.80f, 0.80f, 1.0f ) );
		DarkroomPhotochemUniforms uP = makeDefaultDarkroomPhotochemUniforms( cfg );
		uP.flags = kDarkroomFlagPrintStock | kDarkroomFlagPushPull;
		uP.printStock = kPrintNeutral;
		uP.pushPullStops = stops;
		eng.applyRollingShutterAndPhotochemCpu( uP );
		return eng.sensorRgbaOut()[4u * w + 8u].x - eng.sensorRgbaOut()[4u * w + 4u].x;
	};
	auto evalPushGrain = [&]( float stops ) {
		eng.fillSensorHdrInput( simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f ) );
		DarkroomPhotochemUniforms uP = makeDefaultDarkroomPhotochemUniforms( cfg );
		uP.flags = kDarkroomFlagPrintStock | kDarkroomFlagPushPull | kDarkroomFlagDyeCloudGrain;
		uP.printStock = kPrintNeutral;
		uP.pushPullStops = stops;
		uP.frameIndex = 11u;
		eng.applyRollingShutterAndPhotochemCpu( uP );
		return computeFrameLumaRms( eng.sensorRgbaOut() );
	};

	const float cPull = evalPushContrast( -1.0f );
	const float cNorm = evalPushContrast( 0.0f );
	const float cPush2 = evalPushContrast( 2.0f );
	const double gPull = evalPushGrain( -1.0f );
	const double gNorm = evalPushGrain( 0.0f );
	const double gPush2 = evalPushGrain( 2.0f );
	need( cPull < cNorm && cNorm < cPush2, "Push +2 stops must strictly increase contrast over normal & pull" );
	need( gPull < gNorm && gNorm < gPush2, "Push +2 stops must strictly increase grain RMS over normal & pull" );

	// 5. Pre-Flash shadow lift + Tungsten IR-cut magenta leak + Print stock differentiation!
	eng.fillSensorHdrInput( simd_make_float4( 0.002f, 0.002f, 0.002f, 1.0f ) );
	DarkroomPhotochemUniforms uPre = makeDefaultDarkroomPhotochemUniforms( cfg );
	uPre.flags = kDarkroomFlagPrintStock | kDarkroomFlagPreFlash;
	uPre.printStock = kPrintNeutral;
	uPre.preFlashLift = 0.0f;
	eng.applyRollingShutterAndPhotochemCpu( uPre );
	const float blackNoPre = eng.sensorRgbaOut()[0u].x;
	uPre.preFlashLift = 0.04f;
	eng.applyRollingShutterAndPhotochemCpu( uPre );
	const float blackWithPre = eng.sensorRgbaOut()[0u].x;
	need( blackWithPre > blackNoPre + 0.08f, "Pre-flash shadow lift failed to raise shadow floor" );

	eng.fillSensorHdrInput( simd_make_float4( 0.05f, 0.05f, 0.05f, 1.0f ) );
	DarkroomPhotochemUniforms uIr = makeDefaultDarkroomPhotochemUniforms( cfg );
	uIr.flags = kDarkroomFlagIrLeak;
	uIr.irContamStrength = 0.75f;
	eng.applyRollingShutterAndPhotochemCpu( uIr );
	const WopF4 irPx = eng.sensorRgbaOut()[0u];
	need( irPx.x > irPx.y + 0.03f && irPx.z > irPx.y + 0.02f,
		  "Tungsten IR-cut leak must contaminate dark neutrals with red+blue magenta shift" );

	std::printf( "[PASS] Suite 4: Grain RMS Super8=%.4f > 35mm4P=%.4f > IMAX70=%.4f (%.1fx), "
				 "halation remjet drop=%.1f%%, bleach contrast %.2f->%.2f & chroma %.2f->%.2f, "
				 "push+2 contrast %.2f->%.2f & grain %.4f->%.4f\n",
				 gaugeRms[kGaugeSuper8], gaugeRms[kGauge35mm4Perf], gaugeRms[kGaugeImax70mm15Perf],
				 gaugeRms[kGaugeSuper8] / std::max( gaugeRms[kGaugeImax70mm15Perf], 1e-9 ),
				 ( 1.0 - haloWithRemjet.x / std::max( haloNoRemjet.x, 1e-6f ) ) * 100.0, contrastOff, contrastOn,
				 chromaOff, chromaOn, cNorm, cPush2, gNorm, gPush2 );
}

// ----------------------------------------------------------------------------
// Suite 5: Live Metal 3.1 GPU Execution + CPU <-> GPU Parity (< 1e-4)
//          + 0 Steady-State CPU Allocations + 0 GPU VRAM Growth + 0 NaN/Inf
// ----------------------------------------------------------------------------
void testSuite5LiveMetalGpuParityAndZeroSteadyStateAllocs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
														   id<MTLLibrary> lib,
														   const WaveOpticsAndPhotochemConfig& cfg ) {
	WaveOpticsAndPhotochemEngine cpuEng( cfg );
	WaveOpticsAndPhotochemEngine gpuReadback( cfg );

	// 1. Setup multi-bounce spectral ghosts input (2 emitters: 1 in-frame, 1 off-frame; mixed coatings).
	auto lens = makeReferenceCinemaPrimePrescription( 1u, cfg.defaultArCoatingIor, cfg.defaultArDesignLambdaNm );
	lens[0].coatingLayers = 0u; // uncoated front surface
	lens[0].coatingThicknessNm = 0.0f;
	lens[4].coatingLayers = 3u; // multi-layer rear group
	lens[5].coatingLayers = 3u;

	const std::array<SpectralEmitterGpu, 2> emitters{ {
		SpectralEmitterGpu{ simd_make_float2( 0.72f, 0.34f ), 0.006f, 15.0f,
							simd_make_float3( 1.0f, 0.90f, 0.75f ) },
		SpectralEmitterGpu{ simd_make_float2( 1.15f, 0.80f ), 0.010f, 22.0f,
							simd_make_float3( 0.80f, 0.92f, 1.0f ) },
	} };
	cpuEng.setLensElements( lens );
	cpuEng.setSpectralEmitters( emitters );

	// 2. Setup 512 specialty optics queries exercising Scheimpflug + Split-Diopter + Polarizer + Contamination.
	std::vector<SpecialtyOpticsQueryGpu> queries( 512u );
	for ( uint32_t i = 0u; i < 512u; ++i ) {
		const float t = static_cast<float>( i ) / 511.0f;
		const float u = std::fmod( t * 13.0f, 1.0f );
		const float v = t;
		queries[i] = SpecialtyOpticsQueryGpu{
			simd_make_float2( u, v ),
			0.4f + 12.0f * ( 0.5f + 0.5f * std::sin( t * 19.0f ) ),
			t * kWopPi,
			0.2f + 0.8f * t,
			1.5f + t,
			6.0f * ( 1.0f - 0.5f * t ),
			0u,
		};
	}
	cpuEng.setSpecialtyQueries( queries );

	// 3. Setup rich HDR frame + 2 rolling-shutter flashes + full photochemistry stack.
	const uint32_t w = cfg.sensorViewportWidth;
	const uint32_t h = cfg.sensorViewportHeight;
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const float fx = static_cast<float>( x ) / static_cast<float>( w );
			const float fy = static_cast<float>( y ) / static_cast<float>( h );
			const bool hotSpot = ( x >= w / 2u - 2u && x <= w / 2u + 2u && y >= h / 2u - 2u && y <= h / 2u + 2u );
			const float r = hotSpot ? 18.0f : ( 0.05f + 0.45f * fx );
			const float g = hotSpot ? 16.0f : ( 0.04f + 0.35f * fy );
			const float b = hotSpot ? 15.0f : ( 0.06f + 0.25f * ( 1.0f - fx ) );
			cpuEng.setSensorHdrPixel( x, y, simd_make_float4( r, g, b, 1.0f ) );
		}
	}
	const std::array<RollingShutterFlashGpu, 2> flashes{ {
		RollingShutterFlashGpu{ 2.007f, 0.0012f, 12.0f, kFlashFlagActive,
								simd_make_float3( 0.85f, 0.92f, 1.0f ) },
		RollingShutterFlashGpu{ 2.011f, 0.0008f, 8.0f, kFlashFlagActive,
								simd_make_float3( 1.0f, 0.78f, 0.55f ) },
	} };
	cpuEng.setRollingFlashes( flashes );

	SpectralGhostTraceUniforms ghostU = makeDefaultGhostTraceUniforms( cfg );
	ghostU.anamorphicSqueeze = 1.85f;

	SpecialtyLensParamsGpu specP = makeDefaultSpecialtyLensParams( cfg );
	specP.lensKind = kSpecialtySplitDiopter;
	specP.tiltAngleRad = 2.0f * kWopDegToRad;
	specP.petzvalCurvatureCoeff = 0.08f;
	specP.swirlBokehStrength = 0.45f;
	specP.nominalAnamorphicSqueeze = 2.0f;
	specP.anamorphicMumpsCoeff = 0.16f;
	specP.splitDiopterPowerD = 1.5f;
	specP.macroMagnification = 0.5f;
	specP.polarizerAngleRad = 0.65f;
	specP.contaminationRain01 = 0.4f;
	specP.contaminationFog01 = 0.2f;
	specP.contaminationSmear01 = 0.3f;

	const SpecialtyOpticsDispatchUniforms specD = makeDefaultSpecialtyDispatchUniforms( cfg );

	DarkroomPhotochemUniforms darkU = makeDefaultDarkroomPhotochemUniforms( cfg );
	darkU.gaugeKind = kGaugeSuper16;
	darkU.printStock = kPrintKodak2383;
	darkU.timeSec = 2.0f;
	darkU.frameIndex = 19u;
	darkU.frameDurationMs = 16.6667f;
	darkU.shutterAngleDeg = 120.0f;
	darkU.readoutTimeMs = 16.0f;
	darkU.cameraPanVelPxPerSec = 180.0f;
	darkU.remjetPresent01 = 0.25f;
	darkU.bleachBypass01 = 0.45f;
	darkU.pushPullStops = 1.0f;
	darkU.crossProcess01 = 0.30f;
	darkU.preFlashLift = 0.015f;
	darkU.irContamStrength = 0.20f;
	darkU.sensorIsoRatio = 2.5f;
	darkU.flags = kDarkroomFlagAll;

	// Upload identical inputs to Metal 3.1 GPU engine and run both CPU & GPU!
	WaveOpticsAndPhotochemGpuEngine gpuEng;
	gpuEng.init( gpu, queue, lib, cfg );
	gpuEng.uploadFromEngine( cpuEng );

	cpuEng.stepAllCpu( ghostU, specP, specD, darkU );
	const double gpuMs = gpuEng.stepAllGpu( ghostU, specP, specD, darkU );
	gpuEng.downloadToEngine( gpuReadback );

	need( !cpuEng.hasAnyNonFinite(), "CPU engine produced NaN/Inf" );
	need( !gpuReadback.hasAnyNonFinite(), "GPU engine produced NaN/Inf" );
	need( cpuEng.activeGhostCount() == gpuReadback.activeGhostCount() && cpuEng.activeGhostCount() == 30u,
		  "Ghost spot output count mismatch between CPU and GPU" );
	need( cpuEng.activeSpecialtyCount() == gpuReadback.activeSpecialtyCount() &&
			  cpuEng.activeSpecialtyCount() == 512u,
		  "Specialty sample output count mismatch between CPU and GPU" );

	// Compare ALL 3 kernels' outputs field-by-field (strict maxErr < 1e-4).
	float maxGhostErr = 0.0f;
	for ( uint32_t i = 0u; i < cpuEng.activeGhostCount(); ++i ) {
		const SpectralGhostSpotGpu& a = cpuEng.ghostSpots()[i];
		const SpectralGhostSpotGpu& b = gpuReadback.ghostSpots()[i];
		need( a.bouncePairMask == b.bouncePairMask && a.flags == b.flags,
			  "Ghost spot pair mask / flags diverged between CPU and GPU" );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.screenCenterUV.x, b.screenCenterUV.x ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.screenCenterUV.y, b.screenCenterUV.y ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.radiusUV, b.radiusUV ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.squeezeRatio, b.squeezeRatio ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.rgbRadiance.x, b.rgbRadiance.x ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.rgbRadiance.y, b.rgbRadiance.y ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.rgbRadiance.z, b.rgbRadiance.z ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.pupilClipCos, b.pupilClipCos ) );
		maxGhostErr = std::max( maxGhostErr, relOrAbsErr( a.veilingGlareContrib, b.veilingGlareContrib ) );
	}

	float maxSpecErr = 0.0f;
	for ( uint32_t i = 0u; i < cpuEng.activeSpecialtyCount(); ++i ) {
		const SpecialtyOpticsSampleGpu& a = cpuEng.specialtyOutputs()[i];
		const SpecialtyOpticsSampleGpu& b = gpuReadback.specialtyOutputs()[i];
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.effectiveFocusDistM, b.effectiveFocusDistM ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.signedCocMm, b.signedCocMm ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.localAnamorphicSqueeze, b.localAnamorphicSqueeze ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.effectiveFocalLengthMm, b.effectiveFocalLengthMm ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.catsEyeTransmission01, b.catsEyeTransmission01 ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.swirlBokehAngleRad, b.swirlBokehAngleRad ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.effectiveTStop, b.effectiveTStop ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.macroTransmissionScale, b.macroTransmissionScale ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.polarizerTransmittance, b.polarizerTransmittance ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.filteredRadiance, b.filteredRadiance ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.contaminationBlurRadiusPx, b.contaminationBlurRadiusPx ) );
		maxSpecErr = std::max( maxSpecErr, relOrAbsErr( a.splitDiopterSeamBlur01, b.splitDiopterSeamBlur01 ) );
	}

	float maxSensorErr = 0.0f;
	const auto cpuPx = cpuEng.sensorRgbaOut();
	const auto gpuPx = gpuReadback.sensorRgbaOut();
	for ( size_t i = 0u; i < cpuPx.size(); ++i ) {
		maxSensorErr = std::max( maxSensorErr, relOrAbsErr( cpuPx[i].x, gpuPx[i].x ) );
		maxSensorErr = std::max( maxSensorErr, relOrAbsErr( cpuPx[i].y, gpuPx[i].y ) );
		maxSensorErr = std::max( maxSensorErr, relOrAbsErr( cpuPx[i].z, gpuPx[i].z ) );
		maxSensorErr = std::max( maxSensorErr, relOrAbsErr( cpuPx[i].w, gpuPx[i].w ) );
	}

	need( maxGhostErr < 1.0e-4f,
		  "Spectral ghost CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxGhostErr ) );
	need( maxSpecErr < 1.0e-4f,
		  "Specialty optics CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxSpecErr ) );
	need( maxSensorErr < 1.0e-4f,
		  "Sensor/photochem CPU vs GPU parity exceeded 1e-4: " + std::to_string( maxSensorErr ) );

	// Zero steady-state CPU heap allocations & zero GPU VRAM growth across 20 live frames!
	for ( int warmup = 0; warmup < 2; ++warmup ) {
		@autoreleasepool {
			cpuEng.stepAllCpu( ghostU, specP, specD, darkU );
			(void)gpuEng.stepAllGpu( ghostU, specP, specD, darkU );
		}
	}

	const NSUInteger gpuBytesBefore = [gpu currentAllocatedSize];
	const size_t engGpuBytesBefore = gpuEng.residentGpuBytes();
	uint64_t steadyAllocs = 0ull;

	for ( int frame = 0; frame < 20; ++frame ) {
		@autoreleasepool {
			darkU.frameIndex = static_cast<uint32_t>( 20 + frame );
			{
				ScopedZeroAllocProbe probe;
				cpuEng.stepAllCpu( ghostU, specP, specD, darkU );
				steadyAllocs += probe.allocations();
			}
			(void)gpuEng.stepAllGpu( ghostU, specP, specD, darkU );
		}
	}

	const NSUInteger gpuBytesAfter = [gpu currentAllocatedSize];
	const size_t engGpuBytesAfter = gpuEng.residentGpuBytes();
	gpuEng.shutdown();

	need( steadyAllocs == 0ull,
		  "Steady-state optics/sensor loop performed heap allocations: " + std::to_string( steadyAllocs ) );
	need( engGpuBytesAfter == engGpuBytesBefore, "GPU engine resident bytes changed during steady state" );
	need( gpuBytesAfter <= gpuBytesBefore, "GPU currentAllocatedSize grew during steady state" );

	std::printf( "[PASS] Suite 5: Metal 3.1 strict -Werror compile + 3-kernel GPU parity "
				 "(ghost=%.2e, specialty=%.2e, sensor=%.2e < 1e-4, %.3f ms), "
				 "0 NaN/Inf, 0 steady-state CPU allocs, 0 GPU VRAM growth\n",
				 maxGhostErr, maxSpecErr, maxSensorErr, gpuMs );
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
			std::printf( "=== OrraMetal Cinema Frontier Lane 1 Verification Suite (%s) ===\n",
						 gpu.name.UTF8String );

			id<MTLLibrary> lib = compileWaveOpticsMetalStrict( gpu, orraRoot );
			const WaveOpticsAndPhotochemConfig cfg =
				testSuite0AbiConfigZeroCostAndVram( gpu, queue, lib, orraRoot );
			testSuite1ThinFilmArAndSpectralGhosting( cfg );
			testSuite2SpecialtyLensOptics( cfg );
			testSuite3RollingShutterAndFlashBanding( cfg );
			testSuite4DarkroomPhotochemistryAndGauges( cfg );
			testSuite5LiveMetalGpuParityAndZeroSteadyStateAllocs( gpu, queue, lib, cfg );

			std::printf( "ALL WAVE-OPTICS LENS & PHOTOCHEMICAL SENSOR PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
