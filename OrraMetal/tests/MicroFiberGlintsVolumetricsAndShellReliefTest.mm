// ============================================================================
// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 Verification Suite
// for OrraShader Wave 4B: `MicroFiberGlintsVolumetricsAndShellRelief.{h,hpp,metal}`
//
// Suites:
//   Suite 0: Exact 16B-aligned POD ABI static_asserts (all 12 structs), strict
//            Engine JSON config load + ConfigBootstrap compatibility + upward
//            overrides + 6 negative controls + zero-cost disabled path + VRAM < 8 MiB.
//   Suite 1: Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF
//            (twist-angle specular rotation, ply shadowing G_ply, grazing flyaway
//            Fresnel sheen rim, capillary wet-fiber clumping diffuse darkening via
//            n_air^2/n_water^2 + flyaway suppression, white-furnace energy <= 1.005).
//   Suite 2: Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN Specular AA
//            (finite at grazing N.V = 1e-5, vMF/LEAN slope-variance filtering,
//            mean convergence to smooth GGX & monotonic variance decrease across 4x zoom).
//   Suite 3: Correlated Non-Exponential Volumetrics & 4-Band Spectral Random-Walk SSS
//            (Davis-Mineev/Bitterli T(tau, alpha) recovers exp(-tau) as alpha->0 and
//            strictly exceeds exp(-tau) at alpha=0.5; dermis 650nm >> 450nm red-shift;
//            melanin, jade, beeswax & backlit thin botanical leaf presets).
//   Suite 4: Prismatic Shell-Space Ray-Marched Micro-Displacement & Silhouette Clipping
//            (analytic Gaussian bump precision < 1e-3 + exact analytical perturbed normal,
//            self-shadowing horizon ray, curvature-aware silhouette clip & protruding bump).
//   Suite 5: Live Metal 3.1 strict -Werror compile + 100%-element CPU <-> GPU parity
//            (< 1e-4) across ALL 4 kernels + 0 steady-state CPU allocs + 0 VRAM growth.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.hpp"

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
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Global C++ Heap Allocation Tracker (Proves 0 Steady-State Allocations!)
// ============================================================================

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
using namespace engine::shaders::frontier;

// Test assertion helpers strictly using std::string_view.
void requireTrue( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil && err.localizedDescription != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

void requireNear( float actual, float expected, float tol, std::string_view label ) {
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || std::fabs( actual - expected ) > tol ) {
		std::string msg( label );
		msg += " (actual=" + std::to_string( actual ) + ", expected=" + std::to_string( expected ) +
			   ", tol=" + std::to_string( tol ) + ")";
		throw std::runtime_error( msg );
	}
}

void requireFinite4( MfgvsF4 v, std::string_view label ) {
	requireTrue( std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w ), label );
}

std::string replaceOnce( std::string s, std::string_view from, std::string_view to ) {
	const size_t pos = s.find( from );
	requireTrue( pos != std::string::npos, "Test fixture missing target substring" );
	s.replace( pos, from.size(), to );
	return s;
}

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	requireTrue( f.good(), "Unable to open required file" );
	return std::string( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists(
				 cur / "OrraMetal/Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists(
				 cur / "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileFrontierShadersMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& orraRoot ) {
	const std::string src = loadMergedMicroFiberGlintsVolumetricsAndShellReliefMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSError* err = nil;
	NSString* nsSrc = [[NSString alloc] initWithBytes:src.data()
											   length:src.size()
											 encoding:NSUTF8StringEncoding];
	id<MTLLibrary> lib = [gpu newLibraryWithSource:nsSrc options:opts error:&err];
	requireTrue( lib != nil, "MicroFiberGlintsVolumetricsAndShellRelief.metal compile failed", err );
	requireTrue( err == nil, "MicroFiberGlintsVolumetricsAndShellRelief.metal emitted compiler warning (-Werror)", err );
	return lib;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

float maxErr4( MfgvsF4 a, MfgvsF4 b ) noexcept {
	return std::max( std::max( relOrAbsErr( a.x, b.x ), relOrAbsErr( a.y, b.y ) ),
					 std::max( relOrAbsErr( a.z, b.z ), relOrAbsErr( a.w, b.w ) ) );
}

MfgvsF3 unitVec3( float x, float y, float z ) noexcept {
	const float len = std::sqrt( x * x + y * y + z * z );
	return len > 1.0e-8f ? simd_make_float3( x / len, y / len, z / len ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
}

// ============================================================================
// Suite 0: ABI static_asserts, Strict Engine Config, Upward Overrides,
//          6 Negative Controls, Zero-Cost Disabled Path & VRAM < 8 MiB Audit
// ============================================================================

MicroFiberGlintsVolumetricsAndShellReliefConfig
testSuite0AbiConfigOverridesAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									 const std::filesystem::path& orraRoot ) {
	static_assert( sizeof( YarnPlyClothEvalInput ) == 112u && alignof( YarnPlyClothEvalInput ) == 16u );
	static_assert( sizeof( YarnPlyClothUniforms ) == 32u && alignof( YarnPlyClothUniforms ) == 16u );
	static_assert( sizeof( YarnPlyClothEvalOutput ) == 64u && alignof( YarnPlyClothEvalOutput ) == 16u );
	static_assert( sizeof( MicroGlintVmfEvalInput ) == 64u && alignof( MicroGlintVmfEvalInput ) == 16u );
	static_assert( sizeof( MicroGlintVmfUniforms ) == 48u && alignof( MicroGlintVmfUniforms ) == 16u );
	static_assert( sizeof( MicroGlintVmfEvalOutput ) == 48u && alignof( MicroGlintVmfEvalOutput ) == 16u );
	static_assert( sizeof( CorrelatedVolSssEvalInput ) == 112u && alignof( CorrelatedVolSssEvalInput ) == 16u );
	static_assert( sizeof( CorrelatedVolSssUniforms ) == 32u && alignof( CorrelatedVolSssUniforms ) == 16u );
	static_assert( sizeof( CorrelatedVolSssEvalOutput ) == 80u && alignof( CorrelatedVolSssEvalOutput ) == 16u );
	static_assert( sizeof( PrismaticShellReliefInput ) == 96u && alignof( PrismaticShellReliefInput ) == 16u );
	static_assert( sizeof( PrismaticShellReliefUniforms ) == 32u && alignof( PrismaticShellReliefUniforms ) == 16u );
	static_assert( sizeof( PrismaticShellReliefOutput ) == 48u && alignof( PrismaticShellReliefOutput ) == 16u );

	const std::filesystem::path cfgPath =
		orraRoot / "Engine/Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json";
	std::error_code ec;
	requireTrue( std::filesystem::exists( cfgPath, ec ), "Missing Engine config file" );
	const std::string cfgBytes = readFileBytes( cfgPath );

	ConfigRegistry reg( orraRoot );
	auto defRes = MicroFiberGlintsVolumetricsAndShellReliefConfig::loadDefaultConfig( reg );
	requireTrue( bool( defRes ), "Failed loading Engine config" );
	const MicroFiberGlintsVolumetricsAndShellReliefConfig cfg = *defRes.value();

	// Also prove ConfigBootstrap::loadConfig<T> resolves cleanly via HasLoadDefaultConfigPtr.
	auto bootRes = engine::core::loadConfig<MicroFiberGlintsVolumetricsAndShellReliefConfig>( reg );
	requireTrue( bool( bootRes ) && bootRes.value() == cfg, "ConfigBootstrap loadConfig mismatch" );

	requireTrue( cfg.enabled && cfg.maxYarnClothSamples == 4096u && cfg.maxMicroGlintSamples == 4096u &&
					 cfg.maxVolSssSamples == 4096u && cfg.maxShellReliefSamples == 4096u &&
					 cfg.coarseSteps == 16u && cfg.binarySteps == 6u,
				 "Unexpected default config values" );
	requireNear( cfg.heroWavelength0Nm, 650.0f, 1.0e-4f, "Default hero wavelength 0" );
	requireNear( cfg.heroWavelength3Nm, 450.0f, 1.0e-4f, "Default hero wavelength 3" );

	// Upward overrides proof: raise all resource limits above defaults.
	std::string upwardJson = cfgBytes;
	upwardJson = replaceOnce( upwardJson, R"("max_yarn_cloth_samples": 4096)", R"("max_yarn_cloth_samples": 16384)" );
	upwardJson =
		replaceOnce( upwardJson, R"("max_micro_glint_samples": 4096)", R"("max_micro_glint_samples": 16384)" );
	upwardJson = replaceOnce( upwardJson, R"("max_vol_sss_samples": 4096)", R"("max_vol_sss_samples": 16384)" );
	upwardJson =
		replaceOnce( upwardJson, R"("max_shell_relief_samples": 4096)", R"("max_shell_relief_samples": 16384)" );
	auto upRes = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>( "Test/FrontierUpward", upwardJson );
	requireTrue( bool( upRes ), "Upward override config failed to load" );
	requireTrue( upRes.value()->maxYarnClothSamples == 16384u && upRes.value()->maxMicroGlintSamples == 16384u &&
					 upRes.value()->maxVolSssSamples == 16384u && upRes.value()->maxShellReliefSamples == 16384u,
				 "Upward override limits not applied" );

	// Negative Control 1: unknown key rejected via finishStrict().
	const size_t closeBrace = cfgBytes.rfind( '}' );
	requireTrue( closeBrace != std::string::npos, "Invalid JSON missing closing brace" );
	const std::string unknownKeyJson = cfgBytes.substr( 0u, closeBrace ) + R"(,"unknown_shader_knob": 7})";
	auto neg1 =
		reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>( "Test/NegUnknownKey", unknownKeyJson );
	requireTrue( !neg1 && neg1.error().code == ConfigErrorCode::UnknownKey,
				 "Negative control 1 failed: unknown key accepted" );

	// Negative Control 2: schema_version mismatch rejected.
	auto neg2 = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
		"Test/NegSchema", replaceOnce( cfgBytes, R"("schema_version": 1)", R"("schema_version": 2)" ) );
	requireTrue( !neg2 && neg2.error().code == ConfigErrorCode::SchemaVersionMismatch,
				 "Negative control 2 failed: wrong schema_version accepted" );

	// Negative Control 3: zero sample capacity rejected.
	auto neg3 = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
		"Test/NegZeroSamples",
		replaceOnce( cfgBytes, R"("max_yarn_cloth_samples": 4096)", R"("max_yarn_cloth_samples": 0)" ) );
	requireTrue( !neg3 && neg3.error().code == ConfigErrorCode::RangeViolation,
				 "Negative control 3 failed: zero max_yarn_cloth_samples accepted" );

	// Negative Control 4: non-descending hero wavelengths rejected.
	auto neg4 = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
		"Test/NegWavelengthOrder",
		replaceOnce( replaceOnce( cfgBytes, R"("hero_wavelength_0_nm": 650.0)", R"("hero_wavelength_0_nm": 590.0)" ),
					 R"("hero_wavelength_1_nm": 550.0)", R"("hero_wavelength_1_nm": 600.0)" ) );
	requireTrue( !neg4 && neg4.error().code == ConfigErrorCode::RangeViolation,
				 "Negative control 4 failed: inverted hero wavelengths accepted" );

	// Negative Control 5: shell coarse_steps > 16 rejected.
	auto neg5 = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
		"Test/NegCoarseSteps", replaceOnce( cfgBytes, R"("coarse_steps": 16)", R"("coarse_steps": 24)" ) );
	requireTrue( !neg5 && neg5.error().code == ConfigErrorCode::RangeViolation,
				 "Negative control 5 failed: coarse_steps > 16 accepted" );

	// Negative Control 6: type mismatch rejected.
	auto neg6 = reg.loadFromMemory<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
		"Test/NegTypeMismatch", replaceOnce( cfgBytes, R"("enabled": true)", R"("enabled": "yes")" ) );
	requireTrue( !neg6 && neg6.error().code == ConfigErrorCode::TypeMismatch,
				 "Negative control 6 failed: non-boolean enabled accepted" );

	// Zero-cost disabled path: 0 B CPU & 0 B GPU when enabled == false.
	MicroFiberGlintsVolumetricsAndShellReliefConfig disabledCfg = cfg;
	disabledCfg.enabled = false;
	const auto disabledMem = computeMicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint( disabledCfg );
	requireTrue( disabledMem.totalGpuBytes == 0u, "Disabled memory footprint must be 0 B" );

	MicroFiberGlintsVolumetricsAndShellReliefEngine disabledCpu( disabledCfg );
	requireTrue( !disabledCpu.isActive() && disabledCpu.allocatedCpuBytes() == 0u,
				 "Disabled CPU engine allocated non-zero memory" );

	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	requireTrue( !disabledGpu.isInitialized() && disabledGpu.residentGpuBytes() == 0u,
				 "Disabled GPU engine allocated non-zero VRAM" );

	// VRAM budget audit (< 8 MiB on default config).
	constexpr size_t kMaxDefaultVramBytes = 8u * 1024u * 1024u;
	const auto mem = computeMicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint( cfg );
	requireTrue( mem.totalGpuBytes > 0u && mem.totalGpuBytes < kMaxDefaultVramBytes,
				 "Default planned GPU VRAM exceeded 8 MiB" );

	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine liveGpu;
	liveGpu.init( gpu, queue, lib, cfg );
	const size_t residentBytes = liveGpu.residentGpuBytes();
	requireTrue( residentBytes > 0u && residentBytes < kMaxDefaultVramBytes,
				 "Live Metal resident VRAM exceeded 8 MiB" );
	liveGpu.shutdown();

	std::printf( "[PASS] Suite 0: 12 POD ABI static_asserts, Engine config + ConfigBootstrap + upward overrides + "
				 "6 negative controls, 0 B disabled path, live VRAM=%.2f MiB (< 8 MiB)\n",
				 static_cast<double>( residentBytes ) / ( 1024.0 * 1024.0 ) );
	return cfg;
}

// ============================================================================
// Suite 1: Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF
// ============================================================================

void testSuite1YarnPlyMicroClothAndWetClumping( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
	const YarnPlyMicroClothEvaluator eval( cfg );

	auto makeBaseCloth = [&]() {
		YarnPlyClothEvalInput in{};
		const MfgvsF3 V = unitVec3( 0.45f, 0.20f, 0.87f );
		const MfgvsF3 L = unitVec3( -0.35f, 0.15f, 0.92f );
		in.viewTangent = simd_make_float4( V.x, V.y, V.z, 0.0f );
		in.lightTangent = simd_make_float4( L.x, L.y, L.z, cfg.defaultFiberIor );
		in.diffuseAlbedoWarpFrac = simd_make_float4( 0.55f, 0.42f, 0.30f, 0.5f );
		in.sheenColorFlyaway = simd_make_float4( 0.90f, 0.86f, 0.80f, 0.85f );
		in.yarnGeomParams = simd_make_float4( 0.35f, 3.0f, 0.88f, 0.55f );
		in.roughnessAndWater = simd_make_float4( 0.22f, 0.52f, 0.40f, cfg.defaultWaterIor );
		in.specularTintCapillary = simd_make_float4( 0.95f, 0.95f, 0.95f, 0.15f );
		return in;
	};

	// 1A. Yarn twist angle psi physically rotates the anisotropic specular lobe.
	{
		YarnPlyClothEvalInput neg45 = makeBaseCloth();
		const MfgvsF3 V = unitVec3( 0.55f, 0.55f, 0.85f );
		const MfgvsF3 L = unitVec3( 0.15f, 0.15f, 0.98f );
		neg45.viewTangent = simd_make_float4( V.x, V.y, V.z, 0.0f );
		neg45.lightTangent = simd_make_float4( L.x, L.y, L.z, cfg.defaultFiberIor );
		neg45.diffuseAlbedoWarpFrac.w = 0.0f; // pure warp yarn
		neg45.roughnessAndWater.x = 0.18f;    // tight longitudinal roughness
		neg45.roughnessAndWater.y = 0.58f;    // broader azimuthal roughness
		neg45.yarnGeomParams.x = -0.25f * kMfgvsPi;

		YarnPlyClothEvalInput pos45 = neg45;
		pos45.yarnGeomParams.x = 0.25f * kMfgvsPi;

		const YarnPlyClothEvalOutput oNeg = eval.evaluate( neg45 );
		const YarnPlyClothEvalOutput oPos = eval.evaluate( pos45 );
		requireTrue( oNeg.specularComponent.x > 10.0f * oPos.specularComponent.x,
					 "Twisted yarn specular lobe must rotate cleanly with twist angle psi" );
	}

	// 1B. Ply shadowing/masking G_ply drops at grazing cross-fiber incidence & deeper grooves.
	{
		YarnPlyClothEvalInput normalIn = makeBaseCloth();
		normalIn.viewTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		normalIn.lightTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, cfg.defaultFiberIor );
		normalIn.yarnGeomParams = simd_make_float4( 0.0f, 4.0f, 1.0f, 0.85f );
		const YarnPlyClothEvalOutput oNorm = eval.evaluate( normalIn );
		requireNear( oNorm.specularComponent.w, 1.0f, 1.0e-4f, "Normal incidence G_ply must equal 1.0" );

		YarnPlyClothEvalInput shallowGrazing = normalIn;
		const MfgvsF3 Vg = unitVec3( 0.0f, 0.96f, 0.28f );
		shallowGrazing.viewTangent = simd_make_float4( Vg.x, Vg.y, Vg.z, 0.0f );
		shallowGrazing.diffuseAlbedoWarpFrac.w = 0.0f;
		shallowGrazing.yarnGeomParams.w = 0.10f;

		YarnPlyClothEvalInput deepGrazing = shallowGrazing;
		deepGrazing.yarnGeomParams.w = 0.90f;

		const YarnPlyClothEvalOutput oShallow = eval.evaluate( shallowGrazing );
		const YarnPlyClothEvalOutput oDeep = eval.evaluate( deepGrazing );
		requireTrue( oDeep.specularComponent.w < oShallow.specularComponent.w && oShallow.specularComponent.w < 1.0f,
					 "Ply groove shadowing/masking G_ply must decrease with groove depth at grazing angles" );
	}

	// 1C. Grazing silhouette flyaway micro-fiber Fresnel sheen rim + capillary wet-fiber clumping.
	const MfgvsF3 Vrim = unitVec3( 0.99f, 0.0f, 0.141f );
	const MfgvsF3 Lrim = unitVec3( 0.80f, 0.0f, 0.60f );
	YarnPlyClothEvalInput dry = makeBaseCloth();
	dry.viewTangent = simd_make_float4( Vrim.x, Vrim.y, Vrim.z, 0.0f );
	dry.lightTangent = simd_make_float4( Lrim.x, Lrim.y, Lrim.z, cfg.defaultFiberIor );

	YarnPlyClothEvalInput normalRef = dry;
	normalRef.viewTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
	normalRef.lightTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, cfg.defaultFiberIor );
	const YarnPlyClothEvalOutput oNormalDry = eval.evaluate( normalRef );
	const YarnPlyClothEvalOutput oDry = eval.evaluate( dry );
	requireTrue( oDry.flyawaySheenComponent.x > 0.004f && oNormalDry.flyawaySheenComponent.x < 1.0e-5f,
				 "Grazing silhouette view must produce strong flyaway micro-fiber sheen rim vs normal view" );

	YarnPlyClothEvalInput damp = dry;
	damp.viewTangent.w = 0.15f;
	YarnPlyClothEvalInput wet = dry;
	wet.viewTangent.w = 0.60f;
	YarnPlyClothEvalInput drenched = dry;
	drenched.viewTangent.w = 2.0f;

	const YarnPlyClothEvalOutput oDamp = eval.evaluate( damp );
	const YarnPlyClothEvalOutput oWet = eval.evaluate( wet );
	const YarnPlyClothEvalOutput oDrenched = eval.evaluate( drenched );

	// Diffuse albedo strictly darkens with wetFilmDepthMm via internal reflection n_air^2/n_water^2.
	requireTrue( oDrenched.diffuseComponent.w < oWet.diffuseComponent.w &&
					 oWet.diffuseComponent.w < oDamp.diffuseComponent.w &&
					 oDamp.diffuseComponent.w < oDry.diffuseComponent.w,
				 "Wet cloth capillary clumping must monotonically darken diffuse albedo" );

	// Verify drenched diffuse darkening ratio matches exact Lekner-Dorf internal reflection model.
	const float rInt = ( cfg.airIor * cfg.airIor ) / ( cfg.defaultWaterIor * cfg.defaultWaterIor );
	const float expWetR = ( rInt * 0.55f ) / ( 1.0f - ( 1.0f - rInt ) * 0.55f );
	const float expWetG = ( rInt * 0.42f ) / ( 1.0f - ( 1.0f - rInt ) * 0.42f );
	const float expWetB = ( rInt * 0.30f ) / ( 1.0f - ( 1.0f - rInt ) * 0.30f );
	const float expRatio = ( expWetR + expWetG + expWetB ) / ( 0.55f + 0.42f + 0.30f );
	requireNear( oDrenched.diffuseComponent.w, expRatio, 1.0e-3f,
				 "Saturated wet diffuse darkening ratio must match Lekner-Dorf n_air^2/n_water^2 factor" );

	// Flyaway rim strictly suppressed as wetFilmDepthMm rises.
	requireTrue( oWet.flyawaySheenComponent.x < oDamp.flyawaySheenComponent.x &&
					 oDamp.flyawaySheenComponent.x < oDry.flyawaySheenComponent.x &&
					 oWet.flyawaySheenComponent.w < 0.05f * oDry.flyawaySheenComponent.w,
				 "Wet capillary clumping must collapse flyaway micro-fiber sheen rim" );

	// Specular highlight sharpens at mirror reflection when wet tightens roughness.
	YarnPlyClothEvalInput specDry = makeBaseCloth();
	const MfgvsF3 Vmir = unitVec3( 0.40f, 0.0f, 0.9165f );
	const MfgvsF3 Lmir = unitVec3( -0.40f, 0.0f, 0.9165f );
	specDry.viewTangent = simd_make_float4( Vmir.x, Vmir.y, Vmir.z, 0.0f );
	specDry.lightTangent = simd_make_float4( Lmir.x, Lmir.y, Lmir.z, cfg.defaultFiberIor );
	specDry.sheenColorFlyaway.w = 0.0f; // isolate yarn specular
	YarnPlyClothEvalInput specWet = specDry;
	specWet.viewTangent.w = 0.60f;
	const YarnPlyClothEvalOutput oSpecDry = eval.evaluate( specDry );
	const YarnPlyClothEvalOutput oSpecWet = eval.evaluate( specWet );
	requireTrue( oSpecWet.specularComponent.x > oSpecDry.specularComponent.x,
				 "Wet capillary clumping must tighten specular roughness and raise mirror specular peak" );

	// 1D. White-furnace hemispherical energy conservation (<= 1.005) across dry/wet & view angles!
	YarnPlyClothEvalInput furnace = makeBaseCloth();
	furnace.diffuseAlbedoWarpFrac = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
	furnace.sheenColorFlyaway = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	furnace.specularTintCapillary = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.15f );
	furnace.yarnGeomParams = simd_make_float4( 0.60f, 3.0f, 1.0f, 0.45f );

	const std::array<float, 4> viewAnglesDeg{ 5.0f, 35.0f, 65.0f, 82.0f };
	const std::array<float, 2> wetDepthsMm{ 0.0f, 0.50f };
	float maxWhiteFurnaceAlbedo = 0.0f;
	for ( float wetMm : wetDepthsMm ) {
		for ( float deg : viewAnglesDeg ) {
			const float rad = deg * ( kMfgvsPi / 180.0f );
			furnace.viewTangent = simd_make_float4( std::sin( rad ), 0.0f, std::cos( rad ), wetMm );
			const MfgvsF3 rhoDh = eval.integrateDirectionalHemisphericalAlbedo( furnace, 48u, 64u );
			const float maxCh = std::max( rhoDh.x, std::max( rhoDh.y, rhoDh.z ) );
			maxWhiteFurnaceAlbedo = std::max( maxWhiteFurnaceAlbedo, maxCh );
			requireTrue( maxCh > 0.10f && maxCh <= 1.005f,
						 "White-furnace directional-hemispherical albedo must be energy-conserving (<= 1.005)" );
		}
	}

	std::printf( "[PASS] Suite 1: Twisted yarn/ply BCSDF — wet darkening ratio=%.3f (theory=%.3f), "
				 "flyaway collapse=%.1f%%, max white-furnace albedo=%.4f (<= 1.005)\n",
				 oDrenched.diffuseComponent.w, expRatio,
				 ( 1.0f - oWet.flyawaySheenComponent.w / std::max( oDry.flyawaySheenComponent.w, 1.0e-6f ) ) * 100.0f,
				 maxWhiteFurnaceAlbedo );
}

// ============================================================================
// Suite 2: Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN Spec AA
// ============================================================================

void testSuite2MicroGlintsVmfAndZoomConvergence( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
	const MicroGlintVmfEvaluator eval( cfg );

	// 2A. Grazing N.V = 1e-5 finiteness proof across overhead, mirror, and retro light directions.
	{
		const float nv = 1.0e-5f;
		const float sinV = std::sqrt( 1.0f - nv * nv );
		const std::array<MfgvsF3, 3> lightDirs{ {
			unitVec3( 0.0f, 0.0f, 1.0f ),
			simd_make_float3( -sinV, 0.0f, nv ),
			simd_make_float3( sinV, 0.0f, nv ),
		} };
		for ( size_t i = 0u; i < lightDirs.size(); ++i ) {
			MicroGlintVmfEvalInput in{};
			in.uvAndFootprint = simd_make_float4( 0.37f + 0.13f * static_cast<float>( i ), 0.61f, 0.008f, 0.25f );
			in.viewTangent = simd_make_float4( sinV, 0.0f, nv, 0.02f );
			in.lightTangent = simd_make_float4( lightDirs[i].x, lightDirs[i].y, lightDirs[i].z, 0.5f );
			in.vmfLeanCurvature = simd_make_float4( 0.002f, 0.002f, 0.0f, 0.0f );
			const MicroGlintVmfEvalOutput o = eval.evaluate( in );
			requireFinite4( o.ndfAndBrdf, "Grazing N.V=1e-5 micro-glint ndfAndBrdf must be finite" );
			requireFinite4( o.vmfDiagnostics, "Grazing N.V=1e-5 micro-glint vmfDiagnostics must be finite" );
			requireFinite4( o.statDiagnostics, "Grazing N.V=1e-5 micro-glint statDiagnostics must be finite" );
			requireTrue( o.ndfAndBrdf.x >= 0.0f && o.ndfAndBrdf.y >= 0.0f && o.ndfAndBrdf.z >= 0.0f &&
							 o.ndfAndBrdf.w >= 0.0f && o.vmfDiagnostics.x > 0.0f,
						 "Grazing N.V=1e-5 micro-glint outputs must be non-negative with positive vMF kappa" );
		}
	}

	// 2B. vMF/LEAN specular AA widens effective roughness and lowers kappa as normal variance grows.
	{
		MicroGlintVmfEvalInput sharp{};
		sharp.uvAndFootprint = simd_make_float4( 0.25f, 0.25f, 0.05f, 0.20f );
		sharp.viewTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.02f );
		sharp.lightTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		sharp.vmfLeanCurvature = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );

		MicroGlintVmfEvalInput filtered = sharp;
		filtered.vmfLeanCurvature = simd_make_float4( 0.03f, 0.03f, 0.005f, 0.0f );

		const MicroGlintVmfEvalOutput oSharp = eval.evaluate( sharp );
		const MicroGlintVmfEvalOutput oFilt = eval.evaluate( filtered );

		// At H = (0,0,1), isotropic GGX NDF = 1 / (pi * alpha^2), alpha = 0.2^2 = 0.04.
		const float analyticGgxPeak = 1.0f / ( kMfgvsPi * 0.04f * 0.04f );
		requireNear( oSharp.ndfAndBrdf.y, analyticGgxPeak, 1.0e-3f,
					 "Zero-variance vMF/LEAN NDF must match analytic GGX exactly" );
		requireTrue( oFilt.vmfDiagnostics.x < oSharp.vmfDiagnostics.x &&
						 oFilt.vmfDiagnostics.y > oSharp.vmfDiagnostics.y &&
						 oFilt.ndfAndBrdf.y < oSharp.ndfAndBrdf.y,
					 "vMF/LEAN normal variance must lower kappa, widen alpha, and damp specular peak" );
	}

	// 2C. Mean convergence to smooth GGX & monotonic variance decrease across 4x camera zoom steps!
	const MfgvsF3 V = unitVec3( 0.25f, 0.10f, 0.963f );
	const MfgvsF3 L = unitVec3( -0.22f, -0.08f, 0.972f );
	const std::array<float, 3> footprints{ 0.004f, 0.016f, 0.064f }; // 4x linear zoom per step (16x area!)
	std::array<double, 3> means{ 0.0, 0.0, 0.0 };
	std::array<double, 3> vars{ 0.0, 0.0, 0.0 };
	double smoothGgxRef = 0.0;

	constexpr uint32_t kGridSide = 32u;
	constexpr uint32_t kSampleN = kGridSide * kGridSide;
	for ( size_t fi = 0u; fi < footprints.size(); ++fi ) {
		double sum = 0.0;
		double sumSq = 0.0;
		for ( uint32_t iy = 0u; iy < kGridSide; ++iy ) {
			for ( uint32_t ix = 0u; ix < kGridSide; ++ix ) {
				// Spread UVs over [0, 8]^2 so all 1024 samples occupy independent spatial cells even at high LOD.
				const float u = ( static_cast<float>( ix ) + 0.5f ) * ( 8.0f / static_cast<float>( kGridSide ) );
				const float v = ( static_cast<float>( iy ) + 0.5f ) * ( 8.0f / static_cast<float>( kGridSide ) );
				MicroGlintVmfEvalInput in{};
				in.uvAndFootprint = simd_make_float4( u, v, footprints[fi], 0.25f );
				in.viewTangent = simd_make_float4( V.x, V.y, V.z, 0.025f );
				in.lightTangent = simd_make_float4( L.x, L.y, L.z, 0.8f );
				in.vmfLeanCurvature = simd_make_float4( 0.0005f, 0.0005f, 0.0f, 0.0f );
				const MicroGlintVmfEvalOutput o = eval.evaluate( in );
				const double dG = static_cast<double>( o.ndfAndBrdf.x );
				smoothGgxRef = static_cast<double>( o.ndfAndBrdf.y );
				sum += dG;
				sumSq += dG * dG;
			}
		}
		means[fi] = sum / static_cast<double>( kSampleN );
		vars[fi] = std::max( 0.0, sumSq / static_cast<double>( kSampleN ) - means[fi] * means[fi] );
	}

	const double relMeanErr0 = std::fabs( means[0] - smoothGgxRef ) / std::max( smoothGgxRef, 1.0e-6 );
	const double relMeanErr1 = std::fabs( means[1] - smoothGgxRef ) / std::max( smoothGgxRef, 1.0e-6 );
	const double relMeanErr2 = std::fabs( means[2] - smoothGgxRef ) / std::max( smoothGgxRef, 1.0e-6 );

	requireTrue( relMeanErr0 < 0.10 && relMeanErr1 < 0.05 && relMeanErr2 < 0.025,
				 "Micro-glint spatial mean must conserve energy and converge to smooth vMF-GGX across 4x zoom" );
	requireTrue( vars[0] > 4.0 * vars[1] && vars[1] > 4.0 * vars[2] && vars[2] > 0.0,
				 "Micro-glint variance must decrease monotonically across 4x camera zoom" );

	std::printf( "[PASS] Suite 2: Micro-glints + vMF/LEAN AA — N.V=1e-5 finite, GGX ref=%.2f, "
				 "means=(%.2f, %.2f, %.2f), vars=(%.2f -> %.2f -> %.4f)\n",
				 smoothGgxRef, means[0], means[1], means[2], vars[0], vars[1], vars[2] );
}

// ============================================================================
// Suite 3: Correlated Non-Exponential Volumetrics & 4-Band Spectral SSS
// ============================================================================

void testSuite3CorrelatedVolumetricsAndSpectralSss( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
	const CorrelatedVolumeAndSpectralSssEvaluator eval( cfg );

	// 3A. Davis-Mineev / Bitterli correlated transmittance T(tau, alpha) = (1 + alpha*tau)^(-1/alpha).
	const float tau = 2.0f;
	const float beerRef = std::exp( -tau );
	const float tZero = eval.transmittance( tau, 0.0f );
	const float tTiny = eval.transmittance( tau, 1.0e-6f );
	const float tQuarter = eval.transmittance( tau, 0.25f );
	const float tHalf = eval.transmittance( tau, 0.5f );
	const float tOne = eval.transmittance( tau, 1.0f );

	requireNear( tZero, beerRef, 1.0e-6f, "Correlated transmittance at alpha=0 must recover Beer-Lambert exp(-tau)" );
	requireNear( tTiny, beerRef, 1.0e-5f, "Correlated transmittance at alpha=1e-6 must smoothly approach exp(-tau)" );
	requireNear( tHalf, 0.25f, 1.0e-5f, "Correlated transmittance at tau=2, alpha=0.5 must equal 0.25" );
	requireNear( tOne, 1.0f / 3.0f, 1.0e-5f, "Correlated transmittance at tau=2, alpha=1.0 must equal 1/3" );
	requireTrue( tZero < tQuarter && tQuarter < tHalf && tHalf < tOne && tHalf > beerRef + 0.1f,
				 "Correlated transmittance must strictly exceed Beer-Lambert exp(-tau) for clumpiness alpha > 0" );

	// Forward vs backward Henyey-Greenstein volume in-scattering.
	CorrelatedVolSssEvalInput volFwd{};
	volFwd.volumeParams = simd_make_float4( 0.4f, 5.0f, 0.5f, 0.85f );
	volFwd.phaseAndSssGeom = simd_make_float4( 0.95f, 0.70f, 1.0f, 2.0f );
	volFwd.sssIorAndPreset = simd_make_float4( 1.4f, 0.8f, 0.0f, 1.0f );
	volFwd.presetId = kSssPresetHumanDermisHemoglobin;
	volFwd.incidentSpectralFlux = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	CorrelatedVolSssEvalInput volBack = volFwd;
	volBack.phaseAndSssGeom.x = -0.95f;
	const CorrelatedVolSssEvalOutput oVolFwd = eval.evaluate( volFwd );
	const CorrelatedVolSssEvalOutput oVolBack = eval.evaluate( volBack );
	requireNear( oVolFwd.volTransmittance.x, 0.25f, 1.0e-5f, "Volume kernel correlatedT mismatch" );
	requireNear( oVolFwd.volTransmittance.y, beerRef, 1.0e-5f, "Volume kernel beerLambertT mismatch" );
	requireTrue( oVolFwd.volTransmittance.z > 10.0f * oVolBack.volTransmittance.z,
				 "Forward HG scattering (g=0.7) must strongly dominate backward scattering" );

	// 3B. Spectral Random-Walk / Dipole-Refined SSS Presets (650, 550, 490, 450 nm).
	auto evalPreset = [&]( uint32_t presetId, float radiusMm, float slabMm, float backlit ) {
		CorrelatedVolSssEvalInput in{};
		in.volumeParams = simd_make_float4( 0.1f, 1.0f, 0.0f, 0.5f );
		in.phaseAndSssGeom = simd_make_float4( 0.0f, 0.0f, radiusMm, slabMm );
		in.sssIorAndPreset = simd_make_float4( 1.4f, 0.8f, backlit, 1.0f );
		in.presetId = presetId;
		in.incidentSpectralFlux = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
		return eval.evaluate( in );
	};

	// Human dermis / hemoglobin: 650 nm penetrates far deeper than 450 nm & radial profile red-shifts!
	const CorrelatedVolSssEvalOutput dermisNear = evalPreset( kSssPresetHumanDermisHemoglobin, 0.5f, 5.0f, 0.0f );
	const CorrelatedVolSssEvalOutput dermisMid = evalPreset( kSssPresetHumanDermisHemoglobin, 1.5f, 5.0f, 0.0f );
	const CorrelatedVolSssEvalOutput dermisFar = evalPreset( kSssPresetHumanDermisHemoglobin, 2.5f, 5.0f, 0.0f );
	requireTrue( dermisMid.sssMfp4BandMm.x > 4.0f * dermisMid.sssMfp4BandMm.w &&
					 dermisMid.sssMfp4BandMm.x > dermisMid.sssMfp4BandMm.y &&
					 dermisMid.sssMfp4BandMm.y > dermisMid.sssMfp4BandMm.w,
				 "Human dermis MFP must satisfy 650 nm >> 550 nm > 450 nm" );
	requireTrue( dermisMid.sssReflectance4Band.x > 10.0f * dermisMid.sssReflectance4Band.w,
				 "Human dermis radial profile at 1.5 mm must be strongly red-shifted (650 nm >> 450 nm)" );
	const float ratioNear = dermisNear.sssReflectance4Band.x / std::max( dermisNear.sssReflectance4Band.w, 1.0e-12f );
	const float ratioFar = dermisFar.sssReflectance4Band.x / std::max( dermisFar.sssReflectance4Band.w, 1.0e-12f );
	requireTrue( ratioFar > ratioNear * 5.0f,
				 "Human skin SSS 650nm/450nm ratio must increase strongly with radial offset" );

	// Melanin epidermis: stronger broadband absorption than dermis, still red-dominant.
	const CorrelatedVolSssEvalOutput melanin = evalPreset( kSssPresetMelaninEpidermis, 1.0f, 5.0f, 0.0f );
	requireTrue( melanin.sssMfp4BandMm.x < dermisMid.sssMfp4BandMm.x &&
					 melanin.sssMfp4BandMm.x > melanin.sssMfp4BandMm.w,
				 "Melanin epidermis must have shorter MFP than dermis while preserving 650nm > 450nm" );

	// Jade: emerald-green 550 nm penetrates deepest.
	const CorrelatedVolSssEvalOutput jade = evalPreset( kSssPresetJadeNephrite, 2.0f, 10.0f, 0.0f );
	requireTrue( jade.sssMfp4BandMm.y > jade.sssMfp4BandMm.x && jade.sssMfp4BandMm.y > jade.sssMfp4BandMm.w,
				 "Jade preset must transmit green 550 nm deeper than red 650 nm and blue 450 nm" );

	// Beeswax: warm amber penetration (650 nm > 550 nm > 450 nm).
	const CorrelatedVolSssEvalOutput wax = evalPreset( kSssPresetBeeswax, 2.0f, 10.0f, 0.0f );
	requireTrue( wax.sssMfp4BandMm.x > wax.sssMfp4BandMm.y && wax.sssMfp4BandMm.y > wax.sssMfp4BandMm.w,
				 "Beeswax preset must exhibit warm golden penetration (650 > 550 > 450 nm)" );

	// Thin botanical leaf backlit transmittance: green 550 nm dominates red & blue, thinner > thicker.
	const CorrelatedVolSssEvalOutput leafThin = evalPreset( kSssPresetBotanicalLeaf, 0.0f, 0.15f, 1.0f );
	const CorrelatedVolSssEvalOutput leafStd = evalPreset( kSssPresetBotanicalLeaf, 0.0f, 0.25f, 1.0f );
	const CorrelatedVolSssEvalOutput leafThick = evalPreset( kSssPresetBotanicalLeaf, 0.0f, 0.50f, 1.0f );
	requireTrue( leafStd.sssBacklitTrans4Band.y > 2.0f * leafStd.sssBacklitTrans4Band.x &&
					 leafStd.sssBacklitTrans4Band.y > 4.0f * leafStd.sssBacklitTrans4Band.w,
				 "Backlit botanical leaf must peak strongly in green 550 nm chlorophyll transmission window" );
	requireTrue( leafThin.sssBacklitTrans4Band.y > leafStd.sssBacklitTrans4Band.y &&
					 leafStd.sssBacklitTrans4Band.y > leafThick.sssBacklitTrans4Band.y,
				 "Thinner botanical leaf slab must transmit strictly more backlit light" );

	std::printf( "[PASS] Suite 3: Correlated vol T(2,0)=%.4f (Beer=%.4f), T(2,0.5)=%.4f; "
				 "dermis MFP 650=%.2fmm vs 450=%.2fmm (%.1fx); leaf backlit 550nm=%.3f vs 450nm=%.3f\n",
				 tZero, beerRef, tHalf, dermisMid.sssMfp4BandMm.x, dermisMid.sssMfp4BandMm.w,
				 dermisMid.sssLinearRgbAndEnergy.w, leafStd.sssBacklitTrans4Band.y, leafStd.sssBacklitTrans4Band.w );
}

// ============================================================================
// Suite 4: Prismatic Shell-Space Ray-Marched Micro-Displacement & Silhouette
// ============================================================================

void testSuite4PrismaticShellReliefAndSilhouetteClip( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
	const PrismaticShellReliefEvaluator eval( cfg );

	// 4A. Exact analytic Gaussian bump intersection (< 1e-3) + analytical perturbed normal.
	{
		PrismaticShellReliefInput apex{};
		apex.uvAndShellHeight = simd_make_float4( 0.50f, 0.50f, 0.20f, 0.10f );
		apex.viewTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.70f );
		apex.lightTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.18f );
		apex.curvatureAndCenter = simd_make_float4( 0.0f, 0.0f, 0.50f, 0.50f );
		apex.uvBounds = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		apex.heightProfileId = kShellHeightGaussianBump;
		apex.flags = kShellFlagAll;
		apex.shadowSoftness = 0.08f;
		apex.rayBias = 0.002f;

		const PrismaticShellReliefOutput oApex = eval.evaluate( apex );
		requireTrue( oApex.hitValid == 1u && oApex.discarded == 0u && oApex.stepsTaken <= 16u,
					 "Nadir apex ray must hit bump cleanly within 16 coarse steps" );
		requireNear( oApex.hitUvDepthShadow.z, 0.80f, 1.0e-3f, "Apex hit height must match 0.80 to < 1e-3" );
		requireNear( oApex.perturbedNormalAndDepth.z, 1.0f, 1.0e-4f, "Apex normal must point along +Z" );

		// Oblique ray intersecting the +u slope of the analytic Gaussian bump.
		PrismaticShellReliefInput oblique = apex;
		const MfgvsF3 Vob = unitVec3( 0.60f, 0.0f, 0.80f );
		oblique.uvAndShellHeight.x = 0.65f;
		oblique.viewTangent = simd_make_float4( Vob.x, Vob.y, Vob.z, 0.70f );
		const PrismaticShellReliefOutput oOb = eval.evaluate( oblique );
		requireTrue( oOb.hitValid == 1u && oOb.discarded == 0u && oOb.stepsTaken <= 16u,
					 "Oblique ray must hit Gaussian bump slope cleanly" );

		// Independent analytic verification of hit point on BOTH ray and Gaussian surface.
		const float hitU = oOb.hitUvDepthShadow.x;
		const float hitV = oOb.hitUvDepthShadow.y;
		const float tHit = oOb.rayExitParamT;
		const float rayU = 0.65f - Vob.x * tHit;
		const float rayZ = 1.0f - ( Vob.z / 0.20f ) * tHit;
		const float du = hitU - 0.50f;
		const float dv = hitV - 0.50f;
		const float gauss = 0.70f * std::exp( -0.5f * ( du * du + dv * dv ) / ( 0.18f * 0.18f ) );
		const float analyticH = 0.10f + gauss;
		const float dHdu = -( du / ( 0.18f * 0.18f ) ) * gauss;
		const float dHdv = -( dv / ( 0.18f * 0.18f ) ) * gauss;
		const MfgvsF3 analyticN = unitVec3( -0.20f * dHdu, -0.20f * dHdv, 1.0f );

		requireNear( hitU, rayU, 1.0e-4f, "Oblique hitU must lie on input ray" );
		requireNear( rayZ, analyticH, 1.0e-3f, "Oblique ray hit height must match analytic Gaussian bump to < 1e-3" );
		requireNear( oOb.hitUvDepthShadow.z, analyticH, 1.0e-4f, "Reported hitHeight must match analytic H(hitU, hitV)" );
		requireNear( oOb.perturbedNormalAndDepth.x, analyticN.x, 1.0e-4f, "Perturbed normal X must match analytic" );
		requireNear( oOb.perturbedNormalAndDepth.y, analyticN.y, 1.0e-4f, "Perturbed normal Y must match analytic" );
		requireNear( oOb.perturbedNormalAndDepth.z, analyticN.z, 1.0e-4f, "Perturbed normal Z must match analytic" );
		requireTrue( oOb.perturbedNormalAndDepth.x > 0.10f, "+u slope normal must tilt positively in +X" );
	}

	// 4B. Exact self-shadowing horizon ray (shadowed leeward side vs lit windward side of bump).
	{
		const MfgvsF3 Llow = unitVec3( -0.92f, 0.0f, 0.3919f );
		PrismaticShellReliefInput shadowed{};
		shadowed.uvAndShellHeight = simd_make_float4( 0.68f, 0.50f, 0.25f, 0.10f );
		shadowed.viewTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.80f );
		shadowed.lightTangent = simd_make_float4( Llow.x, Llow.y, Llow.z, 0.12f );
		shadowed.curvatureAndCenter = simd_make_float4( 0.0f, 0.0f, 0.50f, 0.50f );
		shadowed.uvBounds = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		shadowed.heightProfileId = kShellHeightGaussianBump;
		shadowed.flags = kShellFlagAll;
		shadowed.shadowSoftness = 0.08f;
		shadowed.rayBias = 0.002f;

		PrismaticShellReliefInput lit = shadowed;
		lit.uvAndShellHeight.x = 0.32f;

		const PrismaticShellReliefOutput oShadow = eval.evaluate( shadowed );
		const PrismaticShellReliefOutput oLit = eval.evaluate( lit );
		requireTrue( oShadow.hitValid == 1u && oLit.hitValid == 1u, "Both shadow test rays must hit" );
		requireTrue( oShadow.hitUvDepthShadow.w < 0.05f, "Leeward side behind tall bump must be self-shadowed" );
		requireTrue( oLit.hitUvDepthShadow.w > 0.99f, "Windward side facing light must remain unshadowed" );
	}

	// 4C. Curvature-aware silhouette clipping on convex curved shell!
	{
		const MfgvsF3 Vgraz = unitVec3( 0.98f, 0.0f, 0.199f );
		const MfgvsF3 Vsteep = unitVec3( 0.25f, 0.0f, 0.968f );

		PrismaticShellReliefInput curvedGrazingMiss{};
		curvedGrazingMiss.uvAndShellHeight = simd_make_float4( 0.58f, 0.50f, 0.15f, 0.10f );
		curvedGrazingMiss.viewTangent = simd_make_float4( Vgraz.x, Vgraz.y, Vgraz.z, 0.35f );
		curvedGrazingMiss.lightTangent = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.12f );
		curvedGrazingMiss.curvatureAndCenter = simd_make_float4( 2.0f, 2.0f, 0.50f, 0.50f );
		curvedGrazingMiss.uvBounds = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		curvedGrazingMiss.heightProfileId = kShellHeightGaussianBump;
		curvedGrazingMiss.flags = kShellFlagAll;
		curvedGrazingMiss.shadowSoftness = 0.08f;
		curvedGrazingMiss.rayBias = 0.002f;

		const PrismaticShellReliefOutput oClip = eval.evaluate( curvedGrazingMiss );
		requireTrue( oClip.discarded == 1u && oClip.hitValid == 0u,
					 "Grazing ray exiting curved convex shell before hitting relief must trigger silhouette clip" );

		// Same curvature with steeper view hits cleanly.
		PrismaticShellReliefInput curvedSteepHit = curvedGrazingMiss;
		curvedSteepHit.viewTangent = simd_make_float4( Vsteep.x, Vsteep.y, Vsteep.z, 0.35f );
		const PrismaticShellReliefOutput oSteep = eval.evaluate( curvedSteepHit );
		requireTrue( oSteep.discarded == 0u && oSteep.hitValid == 1u,
					 "Steeper ray on same curved shell must intersect relief without clipping" );

		// Same grazing curved ray catches a tall protruding bump (apex 0.98 > z_min 0.931)!
		PrismaticShellReliefInput curvedTallBump = curvedGrazingMiss;
		curvedTallBump.viewTangent.w = 0.88f;
		const PrismaticShellReliefOutput oTallHit = eval.evaluate( curvedTallBump );
		requireTrue( oTallHit.discarded == 0u && oTallHit.hitValid == 1u && oTallHit.hitUvDepthShadow.z > 0.92f,
					 "Curved grazing silhouette ray must catch tall protruding silhouette bump" );
	}

	std::printf( "[PASS] Suite 4: Prismatic shell relief — analytic bump hit < 1e-3, exact perturbed normal, "
				 "self-shadowing horizon ray, and curvature-aware silhouette clipping verified\n" );
}

// ============================================================================
// Suite 5: Live Metal 3.1 Strict -Werror Compile + 100%-Element CPU <-> GPU
//          Parity (< 1e-4) Across ALL 4 Kernels + 0 Steady-State Allocs
// ============================================================================

void testSuite5LiveMetalGpuParityAndZeroSteadyStateAllocs(
	id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
	const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
	MicroFiberGlintsVolumetricsAndShellReliefEngine cpuEng( cfg );
	MicroFiberGlintsVolumetricsAndShellReliefEngine gpuReadback( cfg );

	constexpr uint32_t kBatchN = 512u;

	// 1. Rich Yarn/Ply Cloth batch (dry, damp, wet, twisted, warp/weft, grazing).
	std::vector<YarnPlyClothEvalInput> yarnInputs( kBatchN );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchN - 1u );
		const float tv = 0.08f + 1.38f * t;
		const float pv = t * 11.0f;
		const float tl = 0.12f + 1.20f * std::fmod( t * 7.0f, 1.0f );
		const float pl = t * 17.0f;
		const MfgvsF3 V = unitVec3( std::sin( tv ) * std::cos( pv ), std::sin( tv ) * std::sin( pv ), std::cos( tv ) );
		const MfgvsF3 L = unitVec3( std::sin( tl ) * std::cos( pl ), std::sin( tl ) * std::sin( pl ), std::cos( tl ) );
		yarnInputs[i].viewTangent = simd_make_float4( V.x, V.y, V.z, ( i % 3u == 0u ) ? 0.0f : ( 0.8f * t ) );
		yarnInputs[i].lightTangent = simd_make_float4( L.x, L.y, L.z, 1.48f + 0.15f * t );
		yarnInputs[i].diffuseAlbedoWarpFrac =
			simd_make_float4( 0.15f + 0.70f * t, 0.25f + 0.50f * ( 1.0f - t ), 0.20f + 0.40f * t, t );
		yarnInputs[i].sheenColorFlyaway = simd_make_float4( 0.85f, 0.80f, 0.75f, 0.2f + 0.8f * t );
		yarnInputs[i].yarnGeomParams =
			simd_make_float4( -0.9f + 1.8f * t, 2.0f + static_cast<float>( i % 4u ), 0.6f + 0.4f * t, 0.2f + 0.7f * t );
		yarnInputs[i].roughnessAndWater = simd_make_float4( 0.14f + 0.45f * t, 0.24f + 0.55f * ( 1.0f - t ),
															0.20f + 0.60f * t, cfg.defaultWaterIor );
		yarnInputs[i].specularTintCapillary = simd_make_float4( 0.92f, 0.90f, 0.88f, 0.12f + 0.10f * t );
	}
	cpuEng.setYarnClothInputs( yarnInputs );

	// 2. Rich Micro-Glint + vMF/LEAN batch (including grazing N.V = 1e-5, anisotropy, 4x zoom LODs).
	std::vector<MicroGlintVmfEvalInput> glintInputs( kBatchN );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchN - 1u );
		MfgvsF3 V{};
		if ( i == 0u ) {
			const float nv = 1.0e-5f;
			V = simd_make_float3( std::sqrt( 1.0f - nv * nv ), 0.0f, nv );
		} else {
			const float tv = 0.05f + 1.35f * t;
			const float pv = t * 13.0f;
			V = unitVec3( std::sin( tv ) * std::cos( pv ), std::sin( tv ) * std::sin( pv ), std::cos( tv ) );
		}
		const float tl = 0.08f + 1.15f * std::fmod( t * 5.0f, 1.0f );
		const float pl = t * 19.0f;
		const MfgvsF3 L = unitVec3( std::sin( tl ) * std::cos( pl ), std::sin( tl ) * std::sin( pl ), std::cos( tl ) );
		const float fp = 0.002f * std::pow( 2.0f, 6.0f * t );
		glintInputs[i].uvAndFootprint =
			simd_make_float4( std::fmod( t * 23.0f, 4.0f ), std::fmod( t * 37.0f, 4.0f ), fp, 0.15f + 0.45f * t );
		glintInputs[i].viewTangent = simd_make_float4( V.x, V.y, V.z, 0.01f + 0.03f * ( 1.0f - t ) );
		glintInputs[i].lightTangent = simd_make_float4( L.x, L.y, L.z, t );
		glintInputs[i].vmfLeanCurvature =
			simd_make_float4( 0.02f * t, 0.015f * ( 1.0f - t ), 0.004f * std::sin( t * 6.0f ), -0.6f + 1.2f * t );
	}
	cpuEng.setMicroGlintInputs( glintInputs );

	// 3. Rich Correlated Volumetrics + 4-Band Spectral SSS batch (all 5 presets + alpha sweep).
	std::vector<CorrelatedVolSssEvalInput> volInputs( kBatchN );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchN - 1u );
		const float alpha = ( i % 5u == 0u ) ? 0.0f : ( ( i % 5u == 1u ) ? 1.0e-6f : ( 1.2f * t ) );
		volInputs[i].volumeParams = simd_make_float4( 0.05f + 1.2f * t, 0.5f + 6.0f * ( 1.0f - 0.5f * t ), alpha,
													  0.2f + 0.75f * t );
		volInputs[i].phaseAndSssGeom =
			simd_make_float4( -0.95f + 1.90f * t, -0.4f + 1.25f * t, 0.05f + 4.5f * t, 0.15f + 5.0f * t );
		volInputs[i].sssMuA = simd_make_float4( 0.04f + 0.2f * t, 0.25f, 0.45f, 0.90f );
		volInputs[i].sssMuSPrime = simd_make_float4( 1.5f, 2.0f, 2.4f, 2.9f );
		volInputs[i].sssIorAndPreset =
			simd_make_float4( 1.38f + 0.25f * t, 0.65f, ( i % 2u == 0u ) ? 1.0f : 0.25f, ( i % 6u == 5u ) ? 0.0f : 1.0f );
		volInputs[i].presetId = i % kSssPresetCount;
		volInputs[i].flags = 0u;
		volInputs[i].pad0 = 0u;
		volInputs[i].pad1 = 0u;
		volInputs[i].incidentSpectralFlux = simd_make_float4( 1.1f, 1.0f, 0.95f, 0.90f );
	}
	cpuEng.setVolSssInputs( volInputs );

	// 4. Rich Prismatic Shell Relief batch (all 3 height profiles, curved clips, self-shadows).
	std::vector<PrismaticShellReliefInput> shellInputs( kBatchN );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchN - 1u );
		const bool forceCurvedClip = ( i % 4u == 0u ) && ( i >= 384u );
		const float tv = forceCurvedClip ? 1.38f : ( 0.05f + 1.05f * t );
		const float pv = t * 9.0f;
		const MfgvsF3 V = unitVec3( std::sin( tv ) * std::cos( pv ), std::sin( tv ) * std::sin( pv ), std::cos( tv ) );
		const MfgvsF3 L = unitVec3( -0.80f * std::cos( pv ), -0.80f * std::sin( pv ), 0.60f );
		shellInputs[i].uvAndShellHeight = simd_make_float4(
			0.20f + 0.60f * t, 0.25f + 0.50f * std::fmod( t * 7.0f, 1.0f ),
			forceCurvedClip ? 0.18f : ( 0.12f + 0.10f * t ), 0.08f + 0.06f * t );
		shellInputs[i].viewTangent =
			simd_make_float4( V.x, V.y, V.z, forceCurvedClip ? 0.30f : ( 0.30f + 0.45f * ( 1.0f - t ) ) );
		shellInputs[i].lightTangent = simd_make_float4( L.x, L.y, L.z, ( i % 3u == 0u ) ? 0.16f : 1.5f );
		shellInputs[i].curvatureAndCenter =
			simd_make_float4( forceCurvedClip ? 2.4f : ( 0.35f * t ), forceCurvedClip ? 2.4f : 0.20f, 0.50f, 0.50f );
		shellInputs[i].uvBounds = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		shellInputs[i].heightProfileId = i % kShellHeightProfileCount;
		shellInputs[i].flags = kShellFlagAll;
		shellInputs[i].shadowSoftness = 0.08f;
		shellInputs[i].rayBias = 0.002f;
	}
	cpuEng.setShellReliefInputs( shellInputs );

	const YarnPlyClothUniforms yarnU = makeDefaultYarnPlyClothUniforms( cfg );
	const MicroGlintVmfUniforms glintU = makeDefaultMicroGlintVmfUniforms( cfg );
	const CorrelatedVolSssUniforms volU = makeDefaultCorrelatedVolSssUniforms( cfg );
	const PrismaticShellReliefUniforms shellU = makeDefaultPrismaticShellReliefUniforms( cfg );

	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine gpuEng;
	gpuEng.init( gpu, queue, lib, cfg );
	gpuEng.uploadFromEngine( cpuEng );

	cpuEng.stepAllCpu( yarnU, glintU, volU, shellU );
	const double gpuMs = gpuEng.stepAllGpu( yarnU, glintU, volU, shellU );
	gpuEng.downloadToEngine( gpuReadback );

	requireTrue( !cpuEng.hasAnyNonFinite(), "CPU engine produced NaN/Inf" );
	requireTrue( !gpuReadback.hasAnyNonFinite(), "GPU engine produced NaN/Inf" );

	// 100%-element field-by-field parity check across ALL 4 kernels (< 1e-4).
	float maxYarnErr = 0.0f;
	const auto cpuYarn = cpuEng.yarnClothOutputs();
	const auto gpuYarn = gpuReadback.yarnClothOutputs();
	requireTrue( cpuYarn.size() == kBatchN && gpuYarn.size() == kBatchN, "Yarn output count mismatch" );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		maxYarnErr = std::max( maxYarnErr, maxErr4( cpuYarn[i].totalBrdfCos, gpuYarn[i].totalBrdfCos ) );
		maxYarnErr = std::max( maxYarnErr, maxErr4( cpuYarn[i].diffuseComponent, gpuYarn[i].diffuseComponent ) );
		maxYarnErr = std::max( maxYarnErr, maxErr4( cpuYarn[i].specularComponent, gpuYarn[i].specularComponent ) );
		maxYarnErr =
			std::max( maxYarnErr, maxErr4( cpuYarn[i].flyawaySheenComponent, gpuYarn[i].flyawaySheenComponent ) );
	}

	float maxGlintErr = 0.0f;
	const auto cpuGlint = cpuEng.microGlintOutputs();
	const auto gpuGlint = gpuReadback.microGlintOutputs();
	requireTrue( cpuGlint.size() == kBatchN && gpuGlint.size() == kBatchN, "Glint output count mismatch" );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		maxGlintErr = std::max( maxGlintErr, maxErr4( cpuGlint[i].ndfAndBrdf, gpuGlint[i].ndfAndBrdf ) );
		maxGlintErr = std::max( maxGlintErr, maxErr4( cpuGlint[i].vmfDiagnostics, gpuGlint[i].vmfDiagnostics ) );
		maxGlintErr = std::max( maxGlintErr, maxErr4( cpuGlint[i].statDiagnostics, gpuGlint[i].statDiagnostics ) );
	}

	float maxVolErr = 0.0f;
	const auto cpuVol = cpuEng.volSssOutputs();
	const auto gpuVol = gpuReadback.volSssOutputs();
	requireTrue( cpuVol.size() == kBatchN && gpuVol.size() == kBatchN, "VolSSS output count mismatch" );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		maxVolErr = std::max( maxVolErr, maxErr4( cpuVol[i].volTransmittance, gpuVol[i].volTransmittance ) );
		maxVolErr = std::max( maxVolErr, maxErr4( cpuVol[i].sssReflectance4Band, gpuVol[i].sssReflectance4Band ) );
		maxVolErr = std::max( maxVolErr, maxErr4( cpuVol[i].sssBacklitTrans4Band, gpuVol[i].sssBacklitTrans4Band ) );
		maxVolErr = std::max( maxVolErr, maxErr4( cpuVol[i].sssMfp4BandMm, gpuVol[i].sssMfp4BandMm ) );
		maxVolErr =
			std::max( maxVolErr, maxErr4( cpuVol[i].sssLinearRgbAndEnergy, gpuVol[i].sssLinearRgbAndEnergy ) );
	}

	float maxShellErr = 0.0f;
	uint32_t clippedCount = 0u;
	const auto cpuShell = cpuEng.shellReliefOutputs();
	const auto gpuShell = gpuReadback.shellReliefOutputs();
	requireTrue( cpuShell.size() == kBatchN && gpuShell.size() == kBatchN, "Shell output count mismatch" );
	for ( uint32_t i = 0u; i < kBatchN; ++i ) {
		const uint32_t stepDiff = ( cpuShell[i].stepsTaken >= gpuShell[i].stepsTaken )
									  ? ( cpuShell[i].stepsTaken - gpuShell[i].stepsTaken )
									  : ( gpuShell[i].stepsTaken - cpuShell[i].stepsTaken );
		requireTrue( cpuShell[i].discarded == gpuShell[i].discarded && cpuShell[i].hitValid == gpuShell[i].hitValid &&
						 cpuShell[i].stepsTaken <= 16u && gpuShell[i].stepsTaken <= 16u && stepDiff <= 1u,
					 "Shell discrete hit/discard/step count diverged between CPU and GPU" );
		clippedCount += cpuShell[i].discarded;
		maxShellErr = std::max( maxShellErr, maxErr4( cpuShell[i].hitUvDepthShadow, gpuShell[i].hitUvDepthShadow ) );
		maxShellErr = std::max( maxShellErr,
								maxErr4( cpuShell[i].perturbedNormalAndDepth, gpuShell[i].perturbedNormalAndDepth ) );
		maxShellErr = std::max( maxShellErr, relOrAbsErr( cpuShell[i].rayExitParamT, gpuShell[i].rayExitParamT ) );
	}

	requireTrue( clippedCount > 0u && clippedCount < kBatchN,
				 "Parity batch must exercise both hit and silhouette-clipped shell rays" );
	requireTrue( maxYarnErr < 1.0e-4f, "Yarn/ply cloth CPU <-> GPU parity exceeded 1e-4" );
	requireTrue( maxGlintErr < 1.0e-4f, "Micro-glint vMF/LEAN CPU <-> GPU parity exceeded 1e-4" );
	requireTrue( maxVolErr < 1.0e-4f, "Correlated volume & SSS CPU <-> GPU parity exceeded 1e-4" );
	requireTrue( maxShellErr < 1.0e-4f, "Prismatic shell relief CPU <-> GPU parity exceeded 1e-4" );

	// Zero steady-state CPU heap allocations & zero GPU VRAM growth across 20 live frames!
	for ( int warmup = 0; warmup < 2; ++warmup ) {
		@autoreleasepool {
			cpuEng.stepAllCpu( yarnU, glintU, volU, shellU );
			(void)gpuEng.stepAllGpu( yarnU, glintU, volU, shellU );
		}
	}

	const NSUInteger gpuBytesBefore = [gpu currentAllocatedSize];
	const size_t engGpuBytesBefore = gpuEng.residentGpuBytes();
	uint64_t steadyAllocs = 0ull;

	for ( int frame = 0; frame < 20; ++frame ) {
		@autoreleasepool {
			{
				ScopedZeroAllocProbe probe;
				cpuEng.stepAllCpu( yarnU, glintU, volU, shellU );
				steadyAllocs += probe.allocations();
			}
			(void)gpuEng.stepAllGpu( yarnU, glintU, volU, shellU );
		}
	}

	const NSUInteger gpuBytesAfter = [gpu currentAllocatedSize];
	const size_t engGpuBytesAfter = gpuEng.residentGpuBytes();
	gpuEng.shutdown();

	requireTrue( steadyAllocs == 0ull, "Steady-state CPU optical solver loop performed heap allocations" );
	requireTrue( engGpuBytesAfter == engGpuBytesBefore, "GPU engine resident bytes changed during steady state" );
	requireTrue( gpuBytesAfter <= gpuBytesBefore, "GPU currentAllocatedSize grew during steady state" );

	std::printf( "[PASS] Suite 5: Metal 3.1 strict -Werror compile + 100%%-element 4-kernel GPU parity "
				 "(yarn=%.2e, glint=%.2e, volSss=%.2e, shell=%.2e < 1e-4, %.3f ms, clipped=%u/%u), "
				 "0 NaN/Inf, 0 steady-state CPU allocs, 0 GPU VRAM growth\n",
				 maxYarnErr, maxGlintErr, maxVolErr, maxShellErr, gpuMs, clippedCount, kBatchN );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			requireTrue( gpu != nil, "Metal GPU device unavailable" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			requireTrue( queue != nil, "Metal command queue unavailable" );

			const std::filesystem::path orraRoot = resolveOrraRoot();
			std::printf( "=== OrraShader Wave 4B Verification Suite (%s) ===\n", gpu.name.UTF8String );

			id<MTLLibrary> lib = compileFrontierShadersMetalStrict( gpu, orraRoot );
			const MicroFiberGlintsVolumetricsAndShellReliefConfig cfg =
				testSuite0AbiConfigOverridesAndVram( gpu, queue, lib, orraRoot );
			testSuite1YarnPlyMicroClothAndWetClumping( cfg );
			testSuite2MicroGlintsVmfAndZoomConvergence( cfg );
			testSuite3CorrelatedVolumetricsAndSpectralSss( cfg );
			testSuite4PrismaticShellReliefAndSilhouetteClip( cfg );
			testSuite5LiveMetalGpuParityAndZeroSteadyStateAllocs( gpu, queue, lib, cfg );

			std::printf( "ALL MICRO-FIBER GLINTS, VOLUMETRICS & SHELL RELIEF PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
