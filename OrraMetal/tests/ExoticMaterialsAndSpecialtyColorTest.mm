// Live Apple M5 Max Metal 3.1 GPU + 18-Core ARM64 CPU Verification Suite for:
//   OrraMetal Breadth Tier 2 Lane 2: Exotic/Structural/Biological Optical Materials,
//   Historical Film Emulsions & Machado (2009) CVD Simulation / Daltonization Accessibility
//
// Suites:
//   0. Strict Mirrored Config Validation, Opt-In Zero-Cost Defaults, Negative Overrides
//      & Strict Metal 3.1 (-Werror) Shader Compilation
//   1. White-Furnace Energy-Conservation Gate (<= 1.005) across ALL 20 Curated Presets
//      x 6 View Angles + Synthetic White-Albedo Stress Controls (CPU + Live Metal GPU Parity)
//   2. Exotic, Structural & Biological Optical Physics Proofs (CPU + Metal GPU):
//      Diffraction Grating Rainbow Angle Shift, Opal Bragg Shift, Retroreflector Backscatter
//      Peak (V==L >> V!=L) + Reciprocity, Cholesteric Thermochromic T-Sweep, Pearlescent
//      Car-Paint Flop & Micro-Flake Glints, UV Fluorescence / Bi-Exponential Phosphorescence /
//      Michaelis-Menten Bioluminescence, Diamond/Emerald/Ruby/Sapphire Cauchy Dispersion,
//      Anisotropic Velvet/Silk/Brushed-Metal & Holographic Foil
//   3. Historical Film Emulsions & Photographic Processes (CPU + Metal GPU):
//      3-Strip Technicolor, Kodachrome 64, Kodak Tri-X 400 (+ Red/Yellow/Green Lens Filters
//      + Selwyn Silver-Halide Grain PDF), Kodak Aerochrome Color Infrared (NIR -> Crimson),
//      Cyanotype Prussian-Blue, Autochrome Starch-Grain, Wet-Plate Collodion Orthochromatic
//   4. Machado (2009) CVD Simulation (Protanopia/Deuteranopia/Tritanopia/Achromatopsia,
//      Continuous Severity 0..1, Gray Preservation) + Perceptual Daltonization Contrast Recovery
//   5. 0 Steady-State Heap Allocations Proof (CPU + Metal GPU) & 0 NaN/Inf Adversarial Fuzz

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	if ( sz == 0u ) {
		sz = 1u;
	}
	void* p = std::malloc( sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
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
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::materials::exotic;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "ExoticMaterialsAndSpecialtyColorTest FAILED: " + msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string concatMetalSources( const std::vector<std::string>& paths ) {
	std::string combined;
	for ( const std::string& p : paths ) {
		combined += "\n// --- " + p + " ---\n";
		combined += stripPragmaOnce( readTextFile( p ) );
		combined += "\n";
	}
	return combined;
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal 3.1 compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal 3.1 compiler emitted warning (-Werror) for " ) + label, err );
	return lib;
}

float maxAbsDiff3( ExoticF4 a, ExoticF4 b ) noexcept {
	return std::max( { std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ) } );
}

float maxAbsDiff4( ExoticF4 a, ExoticF4 b ) noexcept {
	return std::max(
		{ std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ), std::fabs( a.w - b.w ) } );
}

float distRgb( ExoticF4 a, ExoticF4 b ) noexcept {
	const float dx = a.x - b.x;
	const float dy = a.y - b.y;
	const float dz = a.z - b.z;
	return std::sqrt( dx * dx + dy * dy + dz * dz );
}

bool allFinite4( ExoticF4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

ExoticF3 unitFromAngles( float thetaRad, float phiRad ) noexcept {
	const float st = std::sin( thetaRad );
	const float ct = std::cos( thetaRad );
	return ExoticF3{ st * std::cos( phiRad ), st * std::sin( phiRad ), ct };
}

struct TestRng {
	uint32_t s = 0xE8071C55u;
	uint32_t nextU32() noexcept {
		uint32_t z = ( s += 0x9E3779B9u );
		z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
		z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
		return z ^ ( z >> 16u );
	}
	float nextFloat() noexcept { return float( nextU32() >> 8u ) * ( 1.0f / 16777216.0f ); }
};

// ----------------------------------------------------------------------------
// Suite 0: Strict Mirrored Config Validation & Negative Controls
// ----------------------------------------------------------------------------
ExoticMaterialsAndSpecialtyColorConfig testMirroredConfig() {
	ConfigRegistry reg;
	auto cfgRes = ExoticMaterialsAndSpecialtyColorConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading exotic_materials_and_specialty_color_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const ExoticMaterialsAndSpecialtyColorConfig cfg = *cfgRes.value();

	// Opt-in zero-cost defaults check.
	need( !cfg.enableExoticMaterials && !cfg.enableHistoricalFilm && !cfg.enableCvdAccessibility,
		  "Opt-in zero-cost toggles must default to false" );
	need( cfg.defaultFilmProcess == kFilmProcessNone && cfg.defaultCvdMode == kCvdModeDisabled,
		  "Default film/CVD modes must be opt-in disabled" );
	need( cfg.whiteFurnaceEnergyLimit <= 1.0051f && cfg.whiteFurnaceEnergyLimit >= 1.0f,
		  "White-furnace energy limit must be configured <= 1.005" );

	// Negative control 1: unknown key rejected loudly by finishStrict().
	auto badKey = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticBadKey",
		R"({"schema_version":1,"enable_exotic_materials":false,"enable_historical_film":false,
		"enable_cvd_accessibility":false,"default_film_process":"none","default_lens_filter":"none",
		"default_cvd_deficiency":"none","default_cvd_mode":"disabled","default_cvd_severity":0.0,
		"default_daltonization_strength":0.85,"cvd_preserve_luminance":true,"cvd_gamut_clamp_max":1.0,
		"white_furnace_energy_limit":1.005,"white_furnace_samples":512,"default_ambient_temp_c":25.0,
		"default_film_grain_amount":0.35,"default_film_grain_scale":4.0,"default_material_capacity":64,
		"default_gpu_batch_capacity":4096,"gpu_batch_threadgroup_size":256,"cpu_parallel_chunk":512,
		"typo_extra_key":123})" );
	need( !badKey && badKey.error().code == ConfigErrorCode::UnknownKey,
		  "Must reject unknown config key via finishStrict()" );

	// Negative control 2: wrong schema_version rejected loudly.
	auto badSchema = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticBadSchema",
		R"({"schema_version":2,"enable_exotic_materials":false,"enable_historical_film":false,
		"enable_cvd_accessibility":false,"default_film_process":"none","default_lens_filter":"none",
		"default_cvd_deficiency":"none","default_cvd_mode":"disabled","default_cvd_severity":0.0,
		"default_daltonization_strength":0.85,"cvd_preserve_luminance":true,"cvd_gamut_clamp_max":1.0,
		"white_furnace_energy_limit":1.005,"white_furnace_samples":512,"default_ambient_temp_c":25.0,
		"default_film_grain_amount":0.35,"default_film_grain_scale":4.0,"default_material_capacity":64,
		"default_gpu_batch_capacity":4096,"gpu_batch_threadgroup_size":256,"cpu_parallel_chunk":512})" );
	need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Must reject wrong schema_version" );

	// Negative control 3: out-of-range energy limit rejected loudly.
	auto badRange = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticBadRange",
		R"({"schema_version":1,"enable_exotic_materials":false,"enable_historical_film":false,
		"enable_cvd_accessibility":false,"default_film_process":"none","default_lens_filter":"none",
		"default_cvd_deficiency":"none","default_cvd_mode":"disabled","default_cvd_severity":0.0,
		"default_daltonization_strength":0.85,"cvd_preserve_luminance":true,"cvd_gamut_clamp_max":1.0,
		"white_furnace_energy_limit":2.5,"white_furnace_samples":512,"default_ambient_temp_c":25.0,
		"default_film_grain_amount":0.35,"default_film_grain_scale":4.0,"default_material_capacity":64,
		"default_gpu_batch_capacity":4096,"gpu_batch_threadgroup_size":256,"cpu_parallel_chunk":512})" );
	need( !badRange && badRange.error().code == ConfigErrorCode::RangeViolation,
		  "Must reject out-of-range white_furnace_energy_limit" );

	// Negative control 4: unknown CVD deficiency enum rejected loudly.
	auto badEnum = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticBadEnum",
		R"({"schema_version":1,"enable_exotic_materials":false,"enable_historical_film":false,
		"enable_cvd_accessibility":false,"default_film_process":"none","default_lens_filter":"none",
		"default_cvd_deficiency":"tetrachromacy","default_cvd_mode":"disabled","default_cvd_severity":0.0,
		"default_daltonization_strength":0.85,"cvd_preserve_luminance":true,"cvd_gamut_clamp_max":1.0,
		"white_furnace_energy_limit":1.005,"white_furnace_samples":512,"default_ambient_temp_c":25.0,
		"default_film_grain_amount":0.35,"default_film_grain_scale":4.0,"default_material_capacity":64,
		"default_gpu_batch_capacity":4096,"gpu_batch_threadgroup_size":256,"cpu_parallel_chunk":512})" );
	need( !badEnum && badEnum.error().code == ConfigErrorCode::RangeViolation,
		  "Must reject unknown default_cvd_deficiency enum value" );

	// Negative control 5: missing required key rejected loudly.
	auto badMissing = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticMissingKey", R"({"schema_version":1,"enable_exotic_materials":false})" );
	need( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
		  "Must reject missing required keys" );

	// Upward override proof.
	auto hiCfg = reg.loadFromMemory<ExoticMaterialsAndSpecialtyColorConfig>(
		"Test/ExoticUpwardOverride",
		R"({"schema_version":1,"enable_exotic_materials":true,"enable_historical_film":true,
		"enable_cvd_accessibility":true,"default_film_process":"kodak_aerochrome_ir",
		"default_lens_filter":"red_25","default_cvd_deficiency":"deuteranopia",
		"default_cvd_mode":"daltonize","default_cvd_severity":1.0,
		"default_daltonization_strength":0.95,"cvd_preserve_luminance":true,"cvd_gamut_clamp_max":10.0,
		"white_furnace_energy_limit":1.005,"white_furnace_samples":2048,"default_ambient_temp_c":28.0,
		"default_film_grain_amount":0.5,"default_film_grain_scale":8.0,"default_material_capacity":256,
		"default_gpu_batch_capacity":65536,"gpu_batch_threadgroup_size":256,"cpu_parallel_chunk":1024})" );
	need( bool( hiCfg ) && hiCfg.value()->enableExoticMaterials &&
			  hiCfg.value()->defaultFilmProcess == kFilmProcessKodakAerochromeIr &&
			  hiCfg.value()->whiteFurnaceSamples == 2048u && hiCfg.value()->defaultGpuBatchCapacity == 65536u,
		  "Upward config override must parse cleanly" );

	std::printf( "[PASS] Suite 0: Mirrored Config loaded, opt-in zero-cost defaults, 5 negative controls & "
				 "upward override verified.\n" );
	return cfg;
}

// ----------------------------------------------------------------------------
// Suite 1: Automated White-Furnace Energy-Conservation Gate (CPU + Metal GPU)
// ----------------------------------------------------------------------------
void testWhiteFurnaceGate( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
						   const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	const auto catalog = buildCanonicalExoticMaterialCatalog();
	std::vector<ExoticMaterialDesc> mats( catalog.begin(), catalog.end() );

	// Add synthetic worst-case pure-white (1,1,1) albedo stress materials!
	ExoticMaterialDesc whiteVelvet = makeAnisotropicVelvetPreset();
	whiteVelvet.baseAlbedoAndRoughness = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.85f };
	whiteVelvet.secondaryColorAndParam = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.0f };
	mats.push_back( whiteVelvet );

	ExoticMaterialDesc whiteSilk = makeAnisotropicSilkPreset();
	whiteSilk.baseAlbedoAndRoughness = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.35f };
	whiteSilk.secondaryColorAndParam = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.75f };
	mats.push_back( whiteSilk );

	ExoticMaterialDesc whiteCarPaint = makePearlescentCarPaintPreset();
	whiteCarPaint.baseAlbedoAndRoughness = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.35f };
	whiteCarPaint.secondaryColorAndParam = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.05f };
	mats.push_back( whiteCarPaint );

	ExoticMaterialDesc whiteCholesteric = makeThermochromicCholestericPreset( true );
	whiteCholesteric.baseAlbedoAndRoughness = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.25f };
	mats.push_back( whiteCholesteric );

	const std::array<float, 6> cosAngles{ { 0.08f, 0.18f, 0.35f, 0.55f, 0.78f, 0.98f } };
	std::vector<ExoticWhiteFurnaceQuery> queries;
	queries.reserve( mats.size() * cosAngles.size() );
	for ( uint32_t m = 0u; m < static_cast<uint32_t>( mats.size() ); ++m ) {
		for ( float mu : cosAngles ) {
			ExoticWhiteFurnaceQuery q{};
			q.materialIndex = m;
			q.sampleCount = cfg.whiteFurnaceSamples;
			q.cosThetaV = mu;
			q.temperatureC = 28.0f;
			q.uvAndPad = ExoticF4{ 1.37f, 2.91f, 0.0f, 0.0f };
			queries.push_back( q );
		}
	}

	std::vector<ExoticWhiteFurnaceResult> cpuRes( queries.size() );
	const uint32_t cpuInvalid = evaluateWhiteFurnaceBatchCpu( mats, queries, cpuRes, cfg );
	need( cpuInvalid == 0u, "White-furnace CPU reported invalid material indices" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t dispatched = gpuEngine.encodeWhiteFurnaceBatch( cmd, mats, queries );
	need( dispatched == queries.size(), "White-furnace GPU dispatch count mismatch" );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "White-furnace GPU command buffer failed", cmd.error );
	const auto gpuRes = gpuEngine.whiteFurnaceOutputs( dispatched );

	float globalMaxAlbedoCpu = 0.0f;
	float globalMaxAlbedoGpu = 0.0f;
	float maxParityDiff = 0.0f;
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		const ExoticWhiteFurnaceResult& c = cpuRes[i];
		const ExoticWhiteFurnaceResult& g = gpuRes[i];
		need( allFinite4( c.directionalAlbedoAndMax ) && allFinite4( c.stats ),
			  "White-furnace CPU produced NaN/Inf at query " + std::to_string( i ) );
		need( allFinite4( g.directionalAlbedoAndMax ) && allFinite4( g.stats ),
			  "White-furnace GPU produced NaN/Inf at query " + std::to_string( i ) );
		need( c.stats.w == 0.0f && g.stats.w == 0.0f,
			  "White-furnace recorded non-finite BRDF sample at query " + std::to_string( i ) );
		need( c.stats.x >= -1e-6f && g.stats.x >= -1e-6f,
			  "White-furnace recorded negative BRDF radiance at query " + std::to_string( i ) );
		need( c.directionalAlbedoAndMax.w <= cfg.whiteFurnaceEnergyLimit,
			  "White-furnace CPU exceeded energy conservation limit at mat=" +
				  std::to_string( queries[i].materialIndex ) + " mu=" + std::to_string( queries[i].cosThetaV ) +
				  " E=" + std::to_string( c.directionalAlbedoAndMax.w ) );
		need( g.directionalAlbedoAndMax.w <= cfg.whiteFurnaceEnergyLimit,
			  "White-furnace GPU exceeded energy conservation limit at mat=" +
				  std::to_string( queries[i].materialIndex ) + " mu=" + std::to_string( queries[i].cosThetaV ) +
				  " E=" + std::to_string( g.directionalAlbedoAndMax.w ) );

		globalMaxAlbedoCpu = std::max( globalMaxAlbedoCpu, c.directionalAlbedoAndMax.w );
		globalMaxAlbedoGpu = std::max( globalMaxAlbedoGpu, g.directionalAlbedoAndMax.w );
		maxParityDiff =
			std::max( maxParityDiff, maxAbsDiff3( c.directionalAlbedoAndMax, g.directionalAlbedoAndMax ) );
	}
	need( maxParityDiff < 3e-3f,
		  "White-furnace CPU vs GPU parity mismatch: " + std::to_string( maxParityDiff ) );

	std::printf( "[PASS] Suite 1: White-Furnace Energy Conservation verified (%zu integrals across %zu "
				 "materials): maxE_CPU=%.4f, maxE_GPU=%.4f (<= %.3f), CPU==GPU maxDiff=%.6f, 0 NaN/Inf.\n",
				 queries.size(), mats.size(), globalMaxAlbedoCpu, globalMaxAlbedoGpu,
				 cfg.whiteFurnaceEnergyLimit, maxParityDiff );
}

// ----------------------------------------------------------------------------
// Suite 2: Exotic, Structural & Biological Optical Physics Proofs (CPU + GPU)
// ----------------------------------------------------------------------------
// Test the actual BRDF and matching furnace sampler at the mirror
// and at a one-slope angular offset. A clamp on alpha can otherwise
// leave CPU/GPU parity and integrated energy looking correct.
void testNarrowLobes( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
					  const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	const auto catalog = buildCanonicalExoticMaterialCatalog();
	const ExoticF3 N{ 0.f, 0.f, 1.f };
	std::vector<ExoticMaterialDesc> mats;
	std::vector<ExoticMaterialSampleInput> probes;
	std::vector<double> expected;
	constexpr std::array widths{ .02f, .032f, .05f, .16f, .4f };
	for ( float r : widths ) {
		const float a = r * r;
		auto append = [&]( ExoticMaterialDesc mat, float angle ) {
			ExoticMaterialSampleInput p{};
			p.materialIndex = uint32_t( mats.size() );
			p.viewDirAndTempC = ExoticF4{ 0.f, 0.f, 1.f, 25.f };
			const double ca = std::cos( angle );
			p.lightDirAndTimeSec = ExoticF4{ std::sin( angle ), 0.f, float( ca ), 0.f };
			mats.push_back( mat );
			probes.push_back( p );
			const double c = std::cos( .5 * angle ), s = std::sin( .5 * angle );
			const double den = s * s + c * c * a * a;
			const double mask = 2. / ( 1. + std::hypot( 1., a * std::tan( angle ) ) );
			expected.push_back( double( a ) * a * mask / ( 4. * 3.141592653589793 * den * den * ca ) );
		};
		auto brushed = catalog[18];
		brushed.baseAlbedoAndRoughness.w = r;
		brushed.secondaryColorAndParam.w = .85f;
		append( brushed, 0.f );
		brushed.secondaryColorAndParam.w = 0.f;
		append( brushed, 2.f * std::atan( a ) );
		auto flake = makePearlescentCarPaintPreset();
		flake.flags |= kExoticFlagEnableFlakeGlints;
		flake.spectralOptics0.w = .5f;
		flake.spectralOptics1.x = r;
		flake.spectralOptics1.y = 0.f;
		append( flake, 0.f );
		append( flake, 2.f * std::atan( a ) );
	}
	std::vector<ExoticMaterialEval> cpu( probes.size() );
	need( !evaluateExoticMaterialBatchCpu( mats, probes, cpu, cfg ), "Rejected valid GGX widths" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t n = gpuEngine.encodeExoticMaterialBatch( cmd, mats, probes );
	need( n == probes.size(), "Narrow material count" );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Narrow material GPU failure", cmd.error );
	const auto gpu = gpuEngine.materialOutputs( n );
	for ( size_t i = 0; i < widths.size(); ++i )
		std::printf( "GGX r=%.3f reference=%.7g CPU=%.7g Metal=%.7g MetalFlake=%.7g\n", widths[i],
					 expected[4 * i], cpu[4 * i].diagnostics.x, gpu[4 * i].diagnostics.x,
					 gpu[4 * i + 2].diagnostics.x );
	std::fflush( stdout );
	for ( size_t i = 0; i < n; ++i ) {
		need( std::abs( gpu[i].diagnostics.x / expected[i] - 1. ) < 5.e-5 &&
				  std::abs( cpu[i].diagnostics.x / expected[i] - 1. ) < 5.e-5,
			  "GGX lobe lost its authored slope" );
		if ( i % 4 )
			continue;
		const float a = widths[i / 4] * widths[i / 4];
		const auto h = furnace_detail::sampleGgxVndfIso( N, a, ExoticF2{ .5f, 0.f } );
		need( std::abs( h.x / ( h.z * a ) - 1.f ) < 2.e-5f, "GGX median slope disagrees with evaluator" );
		const float p = furnace_detail::pdfGgxVndfIso( N, N, a );
		const float f = furnace_detail::pdfGgxVndfFrame( N, N, N, a );
		need( std::abs( p / expected[i] - 1. ) < 2.e-5 && std::abs( f / expected[i] - 1. ) < 2.e-5,
			  "GGX sampling density disagrees with evaluator" );
	}
}

void testExoticMaterialPhysics( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
								const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	const auto catalog = buildCanonicalExoticMaterialCatalog();
	std::vector<ExoticMaterialDesc> mats( catalog.begin(), catalog.end() );
	const uint32_t kIdxMorpho = 0u;
	const uint32_t kIdxScarab = 1u;
	const uint32_t kIdxCd = 2u;
	const uint32_t kIdxOpal = 4u;
	const uint32_t kIdxCholesteric = 5u;
	const uint32_t kIdxCarPaint = 6u;
	const uint32_t kIdxGlassBead = 7u;
	const uint32_t kIdxCornerCube = 8u;
	const uint32_t kIdxFluorescent = 9u;
	const uint32_t kIdxPhosphor = 10u;
	const uint32_t kIdxBiolum = 11u;
	const uint32_t kIdxDiamond = 12u;
	const uint32_t kIdxEmerald = 13u;
	const uint32_t kIdxRuby = 14u;
	const uint32_t kIdxSapphire = 15u;
	const uint32_t kIdxVelvet = 16u;
	const uint32_t kIdxSilk = 17u;
	const uint32_t kIdxBrushed = 18u;
	const uint32_t kIdxHoloFoil = 19u;
	const uint32_t kIdxDisabled = static_cast<uint32_t>( mats.size() );
	mats.push_back( makeDisabledExoticMaterialPreset() );

	auto makeSample = []( uint32_t matIdx, ExoticF3 v, ExoticF3 l, float tempC = 25.0f, float timeSec = 0.0f,
						  float u = 0.5f, float vUv = 0.5f, float uvIrr = 0.0f, float luc = 0.0f,
						  float o2 = 0.0f, float blueIrr = 0.0f ) {
		ExoticMaterialSampleInput s{};
		s.viewDirAndTempC = ExoticF4{ v.x, v.y, v.z, tempC };
		s.lightDirAndTimeSec = ExoticF4{ l.x, l.y, l.z, timeSec };
		s.uvAndExcitation = ExoticF4{ u, vUv, uvIrr, luc };
		s.materialIndex = matIdx;
		s.flags = 0u;
		s.oxygenConc = o2;
		s.blueIrradiance = blueIrr;
		return s;
	};

	std::vector<ExoticMaterialSampleInput> inputs;
	const ExoticF3 vNormal{ 0.0f, 0.0f, 1.0f };

	// [0..2] CD diffraction grating rainbow angle shift: sin(theta_i) = lambda / 1600 nm (450, 535, 640 nm)
	auto dirFromSinX = []( float sx ) { return ExoticF3{ sx, 0.0f, std::sqrt( 1.0f - sx * sx ) }; };
	inputs.push_back( makeSample( kIdxCd, vNormal, dirFromSinX( 450.0f / 1600.0f ) ) );
	inputs.push_back( makeSample( kIdxCd, vNormal, dirFromSinX( 535.0f / 1600.0f ) ) );
	inputs.push_back( makeSample( kIdxCd, vNormal, dirFromSinX( 640.0f / 1600.0f ) ) );

	// [3..4] Opal Bragg blue-shift with oblique angle
	const ExoticF3 vOpalNorm = unitFromAngles( 0.12f, 0.0f );
	const ExoticF3 lOpalNorm = unitFromAngles( 0.12f, kExoticPi );
	const ExoticF3 vOpalOblq = unitFromAngles( 0.95f, 0.0f );
	const ExoticF3 lOpalOblq = unitFromAngles( 0.95f, kExoticPi );
	inputs.push_back( makeSample( kIdxOpal, vOpalNorm, lOpalNorm ) );
	inputs.push_back( makeSample( kIdxOpal, vOpalOblq, lOpalOblq ) );

	// [5..6] Morpho butterfly & Jewel Scarab
	inputs.push_back( makeSample( kIdxMorpho, vNormal, dirFromSinX( 450.0f / 780.0f ) ) );
	inputs.push_back( makeSample( kIdxScarab, vOpalNorm, lOpalNorm ) );

	// [7..11] Retroreflectors: backscatter (V==L) vs off-axis (V!=L) + Helmholtz reciprocity check
	const ExoticF3 vRetro = unitFromAngles( 0.35f, 0.2f );
	const ExoticF3 lRetroOff = unitFromAngles( 0.55f, 1.1f );
	inputs.push_back( makeSample( kIdxCornerCube, vRetro, vRetro ) );	 // [7] V == L
	inputs.push_back( makeSample( kIdxCornerCube, vRetro, lRetroOff ) ); // [8] V != L
	inputs.push_back( makeSample( kIdxGlassBead, vRetro, vRetro ) );	 // [9] V == L
	inputs.push_back( makeSample( kIdxGlassBead, vRetro, lRetroOff ) );	 // [10] V != L
	inputs.push_back( makeSample( kIdxGlassBead, lRetroOff, vRetro ) );	 // [11] Reciprocity (L, V)

	// [12..15] Cholesteric Thermochromic temperature sweep: 22 C (Red), 28 C (Green), 35 C (Blue), 55 C
	// (Cleared)
	inputs.push_back( makeSample( kIdxCholesteric, vOpalNorm, lOpalNorm, 22.0f ) );
	inputs.push_back( makeSample( kIdxCholesteric, vOpalNorm, lOpalNorm, 28.0f ) );
	inputs.push_back( makeSample( kIdxCholesteric, vOpalNorm, lOpalNorm, 35.0f ) );
	inputs.push_back( makeSample( kIdxCholesteric, vOpalNorm, lOpalNorm, 55.0f ) );

	// [16..18] Pearlescent car-paint flop (normal vs oblique) + spatial flake variation
	inputs.push_back( makeSample( kIdxCarPaint, vOpalNorm, lOpalNorm, 25.0f, 0.0f, 0.11f, 0.23f ) );
	inputs.push_back( makeSample( kIdxCarPaint, vOpalOblq, lOpalOblq, 25.0f, 0.0f, 0.11f, 0.23f ) );
	inputs.push_back( makeSample( kIdxCarPaint, vOpalNorm, lOpalNorm, 25.0f, 0.0f, 0.77f, 0.89f ) );

	// [19..25] Photoluminescence, Phosphorescence decay, and Enzymatic Bioluminescence
	inputs.push_back(
		makeSample( kIdxFluorescent, vNormal, vNormal, 25.0f, 0.0f, 0.5f, 0.5f, 0.0f ) ); // [19] dark
	inputs.push_back(
		makeSample( kIdxFluorescent, vNormal, vNormal, 25.0f, 0.0f, 0.5f, 0.5f, 2.5f ) ); // [20] UV on
	inputs.push_back(
		makeSample( kIdxPhosphor, vNormal, vNormal, 25.0f, 0.0f, 0.5f, 0.5f, 1.0f ) ); // [21] t=0s
	inputs.push_back(
		makeSample( kIdxPhosphor, vNormal, vNormal, 25.0f, 18.0f, 0.5f, 0.5f, 1.0f ) ); // [22] t=18s
	inputs.push_back(
		makeSample( kIdxPhosphor, vNormal, vNormal, 25.0f, 180.0f, 0.5f, 0.5f, 1.0f ) ); // [23] t=180s
	inputs.push_back(
		makeSample( kIdxBiolum, vNormal, vNormal, 22.0f, 0.0f, 0.5f, 0.5f, 0.0f, 0.25f, 1.0f ) ); // [24] Km
	inputs.push_back(
		makeSample( kIdxBiolum, vNormal, vNormal, 55.0f, 0.0f, 0.5f, 0.5f, 0.0f, 0.25f, 1.0f ) ); // [25] hot

	// [26..30] Gemstones: Diamond fire spread (blue-side vs red-side), Emerald, Ruby (+UV), Sapphire
	const ExoticF3 vGem = unitFromAngles( 0.45f, 0.0f );
	const ExoticF3 lGemBlue = unitFromAngles( 0.37f, kExoticPi ); // shifted toward higher n (blue)
	const ExoticF3 lGemRed = unitFromAngles( 0.50f, kExoticPi );  // shifted toward lower n (red)
	const ExoticF3 lGemBody = unitFromAngles( 0.36f, kExoticPi ); // pavilion internal brilliance cone
	inputs.push_back( makeSample( kIdxDiamond, vGem, lGemBlue ) );
	inputs.push_back( makeSample( kIdxDiamond, vGem, lGemRed ) );
	inputs.push_back( makeSample( kIdxEmerald, vGem, lGemBody ) );
	inputs.push_back( makeSample( kIdxRuby, vGem, lGemBody, 25.0f, 0.0f, 0.5f, 0.5f, 2.0f ) );
	inputs.push_back( makeSample( kIdxSapphire, vGem, lGemBody ) );

	// [31..37] Velvet grazing sheen, Silk & Brushed-Metal anisotropy, Holographic foil domains, Disabled &
	// Invalid
	inputs.push_back(
		makeSample( kIdxVelvet, unitFromAngles( 0.15f, 0.0f ), unitFromAngles( 0.15f, kExoticPi ) ) );
	inputs.push_back( makeSample( kIdxVelvet, unitFromAngles( 1.38f, 0.0f ), unitFromAngles( 1.38f, 0.1f ) ) );
	// Half-vector tilted along X (tangent) vs along Y (bitangent) for brushed metal & silk!
	const ExoticF3 vAnisoX = unitFromAngles( 0.40f, 0.0f );
	const ExoticF3 lAnisoX = unitFromAngles( 0.10f, 0.0f );
	const ExoticF3 vAnisoY = unitFromAngles( 0.40f, 0.5f * kExoticPi );
	const ExoticF3 lAnisoY = unitFromAngles( 0.10f, 0.5f * kExoticPi );
	inputs.push_back( makeSample( kIdxBrushed, vAnisoX, lAnisoX ) );
	inputs.push_back( makeSample( kIdxBrushed, vAnisoY, lAnisoY ) );
	inputs.push_back( makeSample( kIdxSilk, vAnisoX, lAnisoX ) );
	inputs.push_back( makeSample( kIdxSilk, vAnisoY, lAnisoY ) );
	const ExoticF3 lHoloY{ 0.0f, 0.45f, std::sqrt( 1.0f - 0.45f * 0.45f ) };
	inputs.push_back( makeSample( kIdxHoloFoil, vNormal, lHoloY, 25.0f, 0.0f, 0.12f, 0.12f ) );
	inputs.push_back( makeSample( kIdxHoloFoil, vNormal, lHoloY, 25.0f, 0.0f, 1.72f, 2.34f ) );
	inputs.push_back( makeSample( kIdxDisabled, vNormal, vNormal ) ); // [39] opt-in disabled
	inputs.push_back( makeSample( 9999u, vNormal, vNormal ) );		  // [40] invalid index

	std::vector<ExoticMaterialEval> cpuOut( inputs.size() );
	const uint32_t invalidCpu = evaluateExoticMaterialBatchCpu( mats, inputs, cpuOut, cfg );
	need( invalidCpu == 1u, "Expected exactly 1 invalid material sample on CPU" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t nGpu = gpuEngine.encodeExoticMaterialBatch( cmd, mats, inputs );
	need( nGpu == inputs.size(), "Exotic material GPU dispatch count mismatch" );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Exotic material GPU command failed", cmd.error );
	const auto gpuOut = gpuEngine.materialOutputs( nGpu );

	// Verify CPU == GPU parity (relative on spikes >= 1, absolute on [0, 1]) & 0 NaN/Inf across all samples.
	float maxBrdfRelDiff = 0.0f;
	float maxEmDiff = 0.0f;
	for ( size_t i = 0u; i < inputs.size(); ++i ) {
		need( allFinite4( cpuOut[i].brdfAndEnergyBound ) && allFinite4( cpuOut[i].emissiveAndPeakLambda ) &&
				  allFinite4( cpuOut[i].diagnostics ),
			  "CPU NaN/Inf in exotic material physics sample " + std::to_string( i ) );
		need( allFinite4( gpuOut[i].brdfAndEnergyBound ) && allFinite4( gpuOut[i].emissiveAndPeakLambda ) &&
				  allFinite4( gpuOut[i].diagnostics ),
			  "GPU NaN/Inf in exotic material physics sample " + std::to_string( i ) );
		const float absDiff = maxAbsDiff3( cpuOut[i].brdfAndEnergyBound, gpuOut[i].brdfAndEnergyBound );
		const float mag = std::max( { 1.0f, std::fabs( cpuOut[i].brdfAndEnergyBound.x ),
									  std::fabs( cpuOut[i].brdfAndEnergyBound.y ),
									  std::fabs( cpuOut[i].brdfAndEnergyBound.z ) } );
		maxBrdfRelDiff = std::max( maxBrdfRelDiff, absDiff / mag );
		maxEmDiff = std::max( maxEmDiff,
							  maxAbsDiff3( cpuOut[i].emissiveAndPeakLambda, gpuOut[i].emissiveAndPeakLambda ) );
	}
	need( maxBrdfRelDiff < 5e-4f && maxEmDiff < 5e-4f,
		  "Exotic material CPU==GPU mismatch: brdfRelDiff=" + std::to_string( maxBrdfRelDiff ) +
			  " emDiff=" + std::to_string( maxEmDiff ) );

	// 1. Diffraction Grating Rainbow Angle Shift (Blue 450 -> Green 535 -> Red 640 nm).
	const ExoticF4 cdBlue = gpuOut[0].brdfAndEnergyBound;
	const ExoticF4 cdGreen = gpuOut[1].brdfAndEnergyBound;
	const ExoticF4 cdRed = gpuOut[2].brdfAndEnergyBound;
	need( cdBlue.z > cdBlue.x * 2.0f, "CD grating at 450 nm angle must be blue-dominant" );
	need( cdGreen.y > cdGreen.x && cdGreen.y > cdGreen.z, "CD grating at 535 nm angle must be green-dominant" );
	need( cdRed.x > cdRed.z * 2.0f, "CD grating at 640 nm angle must be red-dominant" );
	need( std::fabs( gpuOut[0].emissiveAndPeakLambda.w - 450.0f ) < 2.0f &&
			  std::fabs( gpuOut[1].emissiveAndPeakLambda.w - 535.0f ) < 2.0f &&
			  std::fabs( gpuOut[2].emissiveAndPeakLambda.w - 640.0f ) < 2.0f,
		  "CD grating analytic peak wavelength must obey d*(sin(theta_i)+sin(theta_o))=m*lambda" );
	// Opal oblique blue-shift.
	need( gpuOut[4].emissiveAndPeakLambda.w < gpuOut[3].emissiveAndPeakLambda.w - 35.0f,
		  "Opal Bragg wavelength must blue-shift at oblique viewing angle" );
	need( gpuOut[5].brdfAndEnergyBound.z > 0.01f && gpuOut[6].brdfAndEnergyBound.y > 0.01f,
		  "Morpho butterfly and Jewel Scarab must produce non-trivial structural reflection" );

	// 2. Retroreflector sharp backscatter peak (V == L >> V != L) + Helmholtz reciprocity.
	const float ccPeak = gpuOut[7].brdfAndEnergyBound.x;
	const float ccOff = gpuOut[8].brdfAndEnergyBound.x;
	const float gbPeak = gpuOut[9].brdfAndEnergyBound.x;
	const float gbOff = gpuOut[10].brdfAndEnergyBound.x;
	need( ccPeak > 50.0f * std::max( ccOff, 1e-4f ), "Corner-cube retroreflector must peak sharply at V==L (" +
														 std::to_string( ccPeak ) + " vs " +
														 std::to_string( ccOff ) + ")" );
	need( gbPeak > 15.0f * std::max( gbOff, 1e-4f ), "Glass-bead retroreflector must peak sharply at V==L (" +
														 std::to_string( gbPeak ) + " vs " +
														 std::to_string( gbOff ) + ")" );
	need( maxAbsDiff3( gpuOut[10].brdfAndEnergyBound, gpuOut[11].brdfAndEnergyBound ) < 1e-4f,
		  "Retroreflector BRDF must preserve Helmholtz reciprocity f(V,L) == f(L,V)" );

	// 3. Cholesteric Liquid Crystal / Thermochromic T-shift (22 C Red -> 28 C Green -> 35 C Blue -> 55 C
	// Clear).
	const float lam22 = gpuOut[12].emissiveAndPeakLambda.w;
	const float lam28 = gpuOut[13].emissiveAndPeakLambda.w;
	const float lam35 = gpuOut[14].emissiveAndPeakLambda.w;
	need( lam22 > lam28 + 60.0f && lam28 > lam35 + 60.0f,
		  "Cholesteric Bragg wavelength must monotonically blue-shift with rising temperature" );
	need( gpuOut[12].brdfAndEnergyBound.x > gpuOut[12].brdfAndEnergyBound.z * 1.5f,
		  "Thermochromic at 22 C must reflect warm Red" );
	need( gpuOut[13].brdfAndEnergyBound.y > gpuOut[13].brdfAndEnergyBound.x &&
			  gpuOut[13].brdfAndEnergyBound.y > gpuOut[13].brdfAndEnergyBound.z,
		  "Thermochromic at 28 C must reflect Green" );
	need( gpuOut[14].brdfAndEnergyBound.z > gpuOut[14].brdfAndEnergyBound.x * 1.5f,
		  "Thermochromic at 35 C must reflect Blue" );
	need( gpuOut[15].diagnostics.x < 0.01f, "Thermochromic at 55 C must clear outside active window" );

	// 4. Pearlescent Car-Paint flop & spatial micro-flake variation.
	need( gpuOut[17].diagnostics.y > gpuOut[16].diagnostics.y + 0.05f,
		  "Car-paint flop parameter must shift between normal and oblique incidence" );
	need( maxAbsDiff3( gpuOut[16].brdfAndEnergyBound, gpuOut[18].brdfAndEnergyBound ) > 1e-4f,
		  "Car-paint micro-flake glints must vary across distinct spatial UV cells" );

	// 5. Photoluminescence, Phosphorescence decay & Bioluminescence kinetics.
	need( gpuOut[19].emissiveAndPeakLambda.y == 0.0f, "Fluorescence must emit 0 with zero UV/blue excitation" );
	need( gpuOut[20].emissiveAndPeakLambda.y > gpuOut[20].emissiveAndPeakLambda.x &&
			  gpuOut[20].emissiveAndPeakLambda.y > gpuOut[20].emissiveAndPeakLambda.z &&
			  gpuOut[20].diagnostics.y > 100.0f,
		  "365->528 nm UV fluorescence must emit Stokes-shifted green" );
	const float p0 = gpuOut[21].diagnostics.x;
	const float p18 = gpuOut[22].diagnostics.x;
	const float p180 = gpuOut[23].diagnostics.x;
	need( p0 > p18 && p18 > p180 && p180 > 0.0f, "Phosphorescent afterglow must decay monotonically" );
	const float expectedRatio18 = 0.65f * std::exp( -1.0f ) + 0.35f * std::exp( -0.1f );
	need( std::fabs( ( p18 / p0 ) - expectedRatio18 ) < 1e-4f,
		  "Phosphorescent afterglow ratio at t=tauFast must match analytical bi-exponential oracle" );
	need( gpuOut[24].diagnostics.x > 5.0f * gpuOut[25].diagnostics.x,
		  "Enzymatic bioluminescence must peak at biological optimum (22 C) and thermally denature at 55 C" );

	// 6. Gemstone Cauchy dispersion (Diamond > Emerald dispersion & brilliance + Beer-Lambert colors).
	need( gpuOut[26].diagnostics.x > 2.0f * gpuOut[28].diagnostics.x,
		  "Diamond Cauchy dispersion (nF-nC) must exceed Emerald by > 2x" );
	const float diamondBlueRatio =
		gpuOut[26].brdfAndEnergyBound.z / std::max( gpuOut[26].brdfAndEnergyBound.x, 1e-5f );
	const float diamondRedRatio =
		gpuOut[27].brdfAndEnergyBound.z / std::max( gpuOut[27].brdfAndEnergyBound.x, 1e-5f );
	need( diamondBlueRatio > diamondRedRatio * 1.15f,
		  "Diamond Cauchy spectral fire must separate blue vs red angular return" );
	need( gpuOut[28].brdfAndEnergyBound.y > gpuOut[28].brdfAndEnergyBound.x * 2.0f,
		  "Emerald must be green-dominant" );
	need( gpuOut[29].brdfAndEnergyBound.x > gpuOut[29].brdfAndEnergyBound.y * 2.0f &&
			  gpuOut[29].emissiveAndPeakLambda.x > 0.05f,
		  "Ruby must be red-dominant with 694 nm UV fluorescence" );
	need( gpuOut[30].brdfAndEnergyBound.z > gpuOut[30].brdfAndEnergyBound.x * 2.0f,
		  "Sapphire must be blue-dominant" );

	// 7. Velvet grazing sheen, Brushed-Metal & Silk anisotropy, Holographic foil, Disabled & Invalid.
	need( gpuOut[32].diagnostics.x > 0.15f && gpuOut[32].diagnostics.x > 5.0f * gpuOut[31].diagnostics.x,
		  "Velvet grazing rim sheen must sharply exceed normal-incidence sheen" );
	const float brushRatio = std::max( gpuOut[33].diagnostics.x, gpuOut[34].diagnostics.x ) /
							 std::max( std::min( gpuOut[33].diagnostics.x, gpuOut[34].diagnostics.x ), 1e-5f );
	need( brushRatio > 2.5f, "Brushed metal must exhibit strong anisotropic highlight ratio (> 2.5x)" );
	need( std::fabs( gpuOut[35].diagnostics.y - gpuOut[36].diagnostics.y ) > 0.5f,
		  "Shot-silk must shift warp/weft color weighting across orthogonal half-vectors" );
	need( maxAbsDiff3( gpuOut[37].brdfAndEnergyBound, gpuOut[38].brdfAndEnergyBound ) > 1e-3f,
		  "Holographic foil must vary diffraction across spatial domains" );
	need( gpuOut[39].brdfAndEnergyBound.x == 0.0f && gpuOut[39].diagnostics.w == 1.0f,
		  "Disabled exotic material must return zero cost/zero output cleanly" );
	need( gpuOut[40].diagnostics.w == 0.0f && cpuOut[40].diagnostics.w == 0.0f,
		  "Out-of-range materialIndex must be flagged invalid on both CPU and GPU" );

	std::printf( "[PASS] Suite 2: Exotic Optical Physics verified (CD 450/535/640nm shift, CornerCube %.1fx "
				 "backscatter peak, Cholesteric %.0f->%.0f->%.0fnm T-shift, Diamond dispersion, Aniso %.1fx, "
				 "CPU==GPU maxRelDiff=%.6f).\n",
				 ccPeak / std::max( ccOff, 1e-4f ), lam22, lam28, lam35, brushRatio, maxBrdfRelDiff );
}

// ----------------------------------------------------------------------------
// Suite 3: Historical Film Emulsions & Photographic Processes (CPU + GPU)
// ----------------------------------------------------------------------------
void testHistoricalFilmEmulsions( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
								  const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	// Representative scene swatches: [0]=Chlorophyll foliage (high NIR!), [1]=Blue sky (low NIR),
	// [2]=Pure Red, [3]=Pure Blue, [4]=18% Middle Gray, [5]=Warm Skin Tone
	std::vector<FilmSampleInput> swatches{
		FilmSampleInput{ ExoticF4{ 0.08f, 0.22f, 0.06f, 0.82f }, ExoticF4{ 1.0f, 1.0f, 0.0f, 0.0f } },
		FilmSampleInput{ ExoticF4{ 0.12f, 0.32f, 0.72f, 0.03f }, ExoticF4{ 2.0f, 1.0f, 0.0f, 0.0f } },
		FilmSampleInput{ ExoticF4{ 0.80f, 0.05f, 0.05f, 0.45f }, ExoticF4{ 3.0f, 1.0f, 0.0f, 0.0f } },
		FilmSampleInput{ ExoticF4{ 0.05f, 0.05f, 0.80f, 0.05f }, ExoticF4{ 4.0f, 1.0f, 0.0f, 0.0f } },
		FilmSampleInput{ ExoticF4{ 0.18f, 0.18f, 0.18f, 0.18f }, ExoticF4{ 5.0f, 1.0f, 0.0f, 0.0f } },
		FilmSampleInput{ ExoticF4{ 0.52f, 0.31f, 0.22f, 0.48f }, ExoticF4{ 6.0f, 1.0f, 0.0f, 0.0f } },
	};

	auto runFilm = [&]( const HistoricalFilmParams& params, const std::vector<FilmSampleInput>& in ) {
		std::vector<FilmSampleOutput> cpuOut( in.size() );
		evaluateHistoricalFilmBatchCpu( params, in, cpuOut, cfg );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const uint32_t nGpu = gpuEngine.encodeHistoricalFilmBatch( cmd, params, in );
		need( nGpu == in.size(), "Film GPU dispatch count mismatch" );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Film GPU command failed", cmd.error );
		const auto gpuSpan = gpuEngine.filmOutputs( nGpu );

		float maxDiff = 0.0f;
		for ( size_t i = 0u; i < in.size(); ++i ) {
			need( allFinite4( cpuOut[i].rgbAndDensity ) && allFinite4( gpuSpan[i].rgbAndDensity ),
				  "Film process produced NaN/Inf" );
			maxDiff = std::max( maxDiff, maxAbsDiff3( cpuOut[i].rgbAndDensity, gpuSpan[i].rgbAndDensity ) );
		}
		need( maxDiff < 3e-4f, "Historical film CPU==GPU parity mismatch: " + std::to_string( maxDiff ) );
		return std::vector<FilmSampleOutput>( gpuSpan.begin(), gpuSpan.end() );
	};

	// 0. Opt-in disabled bypass -> exact identity.
	const auto offOut = runFilm( makeDisabledFilmParams(), swatches );
	for ( size_t i = 0u; i < swatches.size(); ++i ) {
		need( maxAbsDiff3( offOut[i].rgbAndDensity, swatches[i].rgbAndNir ) < 1e-6f,
			  "Disabled film process must be exact identity pass-through" );
	}

	// 1. Kodak Aerochrome Color Infrared: green foliage (NIR=0.82) -> vivid crimson!
	const auto aero = runFilm( makeKodakAerochromeIrParams(), swatches );
	need( aero[0].rgbAndDensity.x > 0.55f && aero[0].rgbAndDensity.x > 10.0f * aero[0].rgbAndDensity.y,
		  "Kodak Aerochrome must shift NIR chlorophyll foliage into vivid crimson" );
	need( aero[1].rgbAndDensity.z > aero[1].rgbAndDensity.x * 5.0f,
		  "Kodak Aerochrome must keep low-NIR sky deep blue" );

	// 2. 3-Strip Technicolor & Kodachrome 64: bounded, vivid red separation, neutral gray preservation.
	const auto tech = runFilm( makeTechnicolor3StripParams(), swatches );
	const auto k64 = runFilm( makeKodachrome64Params(), swatches );
	need( tech[2].rgbAndDensity.x > tech[2].rgbAndDensity.y * 4.0f,
		  "3-Strip Technicolor must deliver saturated crimson dye-transfer reds" );
	need( k64[2].rgbAndDensity.x > k64[2].rgbAndDensity.z * 4.0f && k64[4].rgbAndDensity.x > 0.10f &&
			  k64[4].rgbAndDensity.x < 0.30f,
		  "Kodachrome 64 must preserve calibrated mid-gray and saturated warm reds" );

	// 3. Kodak Tri-X 400 + Red #25 / Yellow #8 / Green #11 lens filters + Selwyn silver-halide grain PDF.
	const auto trixRed = runFilm( makeKodakTriX400Params( kLensFilterRed25, false ), swatches );
	const auto trixGrn = runFilm( makeKodakTriX400Params( kLensFilterGreen11, false ), swatches );
	const auto trixYel = runFilm( makeKodakTriX400Params( kLensFilterYellow8, false ), swatches );
	for ( size_t i = 0u; i < swatches.size(); ++i ) {
		need( std::fabs( trixRed[i].rgbAndDensity.x - trixRed[i].rgbAndDensity.y ) < 1e-6f &&
				  std::fabs( trixRed[i].rgbAndDensity.y - trixRed[i].rgbAndDensity.z ) < 1e-6f,
			  "Tri-X 400 must be strictly monochrome B&W" );
	}
	need( trixRed[2].rgbAndDensity.x > trixRed[3].rgbAndDensity.x + 0.35f,
		  "Tri-X Wratten #25 Red filter must dramatically lighten red over blue sky" );
	need( trixGrn[0].rgbAndDensity.x > trixRed[0].rgbAndDensity.x + 0.08f,
		  "Tri-X Wratten #11 Green filter must brighten green foliage vs Red #25" );
	need( trixYel[2].rgbAndDensity.x > trixYel[3].rgbAndDensity.x + 0.15f,
		  "Tri-X Wratten #8 Yellow filter must darken blue relative to warm tones" );

	// Silver-halide grain PDF spatial variance test across 64 uniform gray pixels.
	std::vector<FilmSampleInput> grayPatch( 64u );
	for ( uint32_t i = 0u; i < 64u; ++i ) {
		grayPatch[i] = FilmSampleInput{
			ExoticF4{ 0.25f, 0.25f, 0.25f, 0.25f },
			ExoticF4{ static_cast<float>( i % 8u ), static_cast<float>( i / 8u ), 0.0f, 11.0f },
		};
	}
	const auto grainOn = runFilm( makeKodakTriX400Params( kLensFilterNone, true, 0.55f ), grayPatch );
	const auto grainOff = runFilm( makeKodakTriX400Params( kLensFilterNone, false, 0.55f ), grayPatch );
	double mean = 0.0;
	for ( const auto& o : grainOn ) {
		mean += o.rgbAndDensity.x;
	}
	mean /= double( grainOn.size() );
	double var = 0.0;
	double varOff = 0.0;
	for ( size_t i = 0u; i < grainOn.size(); ++i ) {
		const double d = grainOn[i].rgbAndDensity.x - mean;
		var += d * d;
		const double d0 = grainOff[i].rgbAndDensity.x - grainOff[0].rgbAndDensity.x;
		varOff += d0 * d0;
	}
	const double grainStd = std::sqrt( var / double( grainOn.size() ) );
	need( grainStd > 0.015 && varOff < 1e-10,
		  "Tri-X silver-halide grain PDF must inject deterministic spatial noise when enabled and 0 when off" );

	// 4. Cyanotype: Prussian blue (B > G > R) on midtones/shadows.
	const auto cyano = runFilm( makeCyanotypeParams(), swatches );
	need( cyano[4].rgbAndDensity.z > cyano[4].rgbAndDensity.y &&
			  cyano[4].rgbAndDensity.y > cyano[4].rgbAndDensity.x,
		  "Cyanotype must render Prussian-blue (B > G > R)" );

	// 5. Autochrome starch-grain mosaic produces spatial color grain across uniform gray.
	const auto autochrome = runFilm( makeAutochromeParams( 0.45f, 1.0f ), grayPatch );
	bool sawOrangeGrain = false;
	bool sawGreenGrain = false;
	bool sawVioletGrain = false;
	for ( const auto& o : autochrome ) {
		if ( o.rgbAndDensity.x > o.rgbAndDensity.y && o.rgbAndDensity.x > o.rgbAndDensity.z ) {
			sawOrangeGrain = true;
		}
		if ( o.rgbAndDensity.y > o.rgbAndDensity.x && o.rgbAndDensity.y > o.rgbAndDensity.z ) {
			sawGreenGrain = true;
		}
		if ( o.rgbAndDensity.z > o.rgbAndDensity.x && o.rgbAndDensity.z > o.rgbAndDensity.y ) {
			sawVioletGrain = true;
		}
	}
	need( sawOrangeGrain && sawGreenGrain && sawVioletGrain,
		  "Autochrome starch-grain mosaic must contain orange-red, green, and violet-blue micro-grains" );

	// 6. Wet-Plate Collodion: orthochromatic blue sensitivity (blue patch >> equal-intensity red patch).
	const auto collodion = runFilm( makeWetPlateCollodionParams(), swatches );
	need( collodion[3].rgbAndDensity.x > collodion[2].rgbAndDensity.x * 2.0f,
		  "Wet-Plate Collodion orthochromatic emulsion must render blue dramatically brighter than red" );

	std::printf(
		"[PASS] Suite 3: All 7 Historical Film Emulsions verified (Aerochrome foliage RGB=%.2f/%.2f/%.2f, "
		"Tri-X grainStd=%.4f, Collodion B/R=%.2fx, Cyanotype & Autochrome mosaic, CPU==GPU).\n",
		aero[0].rgbAndDensity.x, aero[0].rgbAndDensity.y, aero[0].rgbAndDensity.z, grainStd,
		collodion[3].rgbAndDensity.x / std::max( collodion[2].rgbAndDensity.x, 1e-4f ) );
}

// ----------------------------------------------------------------------------
// Suite 4: Machado (2009) CVD Simulation & Perceptual Daltonization Recovery
// ----------------------------------------------------------------------------
void testCvdAndDaltonization( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
							  const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	const std::vector<ExoticF4> palette{
		ExoticF4{ 1.0f, 1.0f, 1.0f, 1.0f },	   // [0] White (must stay exact 1,1,1)
		ExoticF4{ 0.5f, 0.5f, 0.5f, 1.0f },	   // [1] Gray (must stay exact 0.5,0.5,0.5)
		ExoticF4{ 0.75f, 0.22f, 0.15f, 1.0f }, // [2] Protan confusion A
		ExoticF4{ 0.24f, 0.29f, 0.15f, 1.0f }, // [3] Protan confusion B
		ExoticF4{ 0.75f, 0.25f, 0.15f, 1.0f }, // [4] Deutan confusion A
		ExoticF4{ 0.26f, 0.45f, 0.15f, 1.0f }, // [5] Deutan confusion B
		ExoticF4{ 0.28f, 0.45f, 0.72f, 1.0f }, // [6] Tritan confusion A
		ExoticF4{ 0.19f, 0.55f, 0.22f, 1.0f }, // [7] Tritan confusion B
		ExoticF4{ 0.85f, 0.12f, 0.12f, 1.0f }, // [8] Achrom iso-luminant A
		ExoticF4{ 0.12f, 0.33f, 0.50f, 1.0f }, // [9] Achrom iso-luminant B
	};

	auto runCvd = [&]( const CvdAccessibilityParams& p ) {
		std::vector<CvdSampleOutput> cpuOut( palette.size() );
		evaluateCvdAccessibilityBatchCpu( p, palette, cpuOut, cfg );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const uint32_t nGpu = gpuEngine.encodeCvdAccessibilityBatch( cmd, p, palette );
		need( nGpu == palette.size(), "CVD GPU dispatch count mismatch" );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "CVD GPU command failed", cmd.error );
		const auto gpuSpan = gpuEngine.cvdOutputs( nGpu );

		float maxDiff = 0.0f;
		for ( size_t i = 0u; i < palette.size(); ++i ) {
			need( allFinite4( cpuOut[i].rgbAndLuma ) && allFinite4( gpuSpan[i].rgbAndLuma ), "CVD NaN/Inf" );
			maxDiff = std::max( maxDiff, maxAbsDiff4( cpuOut[i].rgbAndLuma, gpuSpan[i].rgbAndLuma ) );
		}
		need( maxDiff < 1e-4f, "CVD CPU==GPU parity mismatch: " + std::to_string( maxDiff ) );
		return std::vector<CvdSampleOutput>( gpuSpan.begin(), gpuSpan.end() );
	};

	// Opt-in disabled mode -> exact identity.
	const auto dis = runCvd( makeCvdAccessibilityParams( kCvdDeuteranopia, kCvdModeDisabled, 1.0f, 0.9f ) );
	for ( size_t i = 0u; i < palette.size(); ++i ) {
		need( maxAbsDiff3( dis[i].rgbAndLuma, palette[i] ) < 1e-6f,
			  "Disabled CVD mode must be exact identity" );
	}

	struct CvdCase {
		CvdDeficiencyType type;
		const char* name;
		size_t idxA;
		size_t idxB;
		float minRecoveryGain;
	};
	const std::array<CvdCase, 4> cases{ {
		{ kCvdProtanopia, "Protanopia", 2u, 3u, 10.0f },
		{ kCvdDeuteranopia, "Deuteranopia", 4u, 5u, 10.0f },
		{ kCvdTritanopia, "Tritanopia", 6u, 7u, 2.5f },
		{ kCvdAchromatopsia, "Achromatopsia", 8u, 9u, 5.0f },
	} };

	std::array<float, 4> gains{};
	for ( size_t ci = 0u; ci < cases.size(); ++ci ) {
		const CvdCase& c = cases[ci];
		// Continuous severity monotonicity (0.0 -> 0.25 -> 0.5 -> 0.75 -> 1.0) & gray/white invariance.
		float prevShift = -1.0f;
		for ( float sev : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f } ) {
			const auto sim = runCvd( makeCvdAccessibilityParams( c.type, kCvdModeSimulate, sev, 0.0f ) );
			need( maxAbsDiff3( sim[0].rgbAndLuma, palette[0] ) < 1e-5f &&
					  maxAbsDiff3( sim[1].rgbAndLuma, palette[1] ) < 1e-5f,
				  std::string( "White/gray invariance broken for " ) + c.name );
			const float shift = sim[c.idxA].simulatedRgbAndError.w;
			need( shift >= prevShift - 1e-6f,
				  std::string( "Severity progression must be monotonic for " ) + c.name );
			prevShift = shift;
		}

		// Compare simulated CVD distance BEFORE vs AFTER Daltonization!
		const auto simBefore = runCvd( makeCvdAccessibilityParams( c.type, kCvdModeSimulate, 1.0f, 0.0f ) );
		const auto simAfter =
			runCvd( makeCvdAccessibilityParams( c.type, kCvdModeDaltonizeAndSimulate, 1.0f, 0.90f, false ) );

		// Neutral grays remain invariant under Daltonization!
		need( maxAbsDiff3( simAfter[0].rgbAndLuma, palette[0] ) < 1e-5f &&
				  maxAbsDiff3( simAfter[1].rgbAndLuma, palette[1] ) < 1e-5f,
			  std::string( "Daltonization must preserve neutral white & gray for " ) + c.name );

		const float dBefore = distRgb( simBefore[c.idxA].rgbAndLuma, simBefore[c.idxB].rgbAndLuma );
		const float dAfter = distRgb( simAfter[c.idxA].rgbAndLuma, simAfter[c.idxB].rgbAndLuma );
		const float ratio = dAfter / std::max( dBefore, 1e-5f );
		gains[ci] = ratio;
		need( dAfter > dBefore && ratio >= c.minRecoveryGain,
			  std::string( "Daltonization failed contrast recovery for " ) + c.name +
				  " (before=" + std::to_string( dBefore ) + ", after=" + std::to_string( dAfter ) +
				  ", ratio=" + std::to_string( ratio ) + "x)" );
	}

	// Verify Achromatopsia exact Rec.709 luminance formula.
	const auto achrom = runCvd( makeCvdAccessibilityParams( kCvdAchromatopsia, kCvdModeSimulate, 1.0f, 0.0f ) );
	const float expY = 0.2126f * palette[8].x + 0.7152f * palette[8].y + 0.0722f * palette[8].z;
	need( std::fabs( achrom[8].rgbAndLuma.x - expY ) < 1e-5f &&
			  std::fabs( achrom[8].rgbAndLuma.y - expY ) < 1e-5f &&
			  std::fabs( achrom[8].rgbAndLuma.z - expY ) < 1e-5f,
		  "Achromatopsia must compute exact Rec.709 photopic luminance" );

	std::printf(
		"[PASS] Suite 4: Machado (2009) CVD & Daltonization verified (Contrast recovery: Protan=%.1fx, "
		"Deutan=%.1fx, Tritan=%.1fx, Achrom=%.1fx; white/gray invariant, CPU==GPU).\n",
		gains[0], gains[1], gains[2], gains[3] );
}

// ----------------------------------------------------------------------------
// Suite 5: 0 Steady-State Heap Allocations Proof & Adversarial Fuzz (0 NaN/Inf)
// ----------------------------------------------------------------------------
void testZeroSteadyStateAllocsAndFuzz( id<MTLCommandQueue> queue, ExoticMaterialsGpuEngine& gpuEngine,
									   const ExoticMaterialsAndSpecialtyColorConfig& cfg ) {
	const auto catalog = buildCanonicalExoticMaterialCatalog();
	constexpr size_t kN = 2048u;

	std::vector<ExoticMaterialSampleInput> fuzzMatIn( kN );
	std::vector<ExoticMaterialEval> fuzzMatOut( kN );
	std::vector<FilmSampleInput> fuzzFilmIn( kN );
	std::vector<FilmSampleOutput> fuzzFilmOut( kN );
	std::vector<ExoticF4> fuzzCvdIn( kN );
	std::vector<CvdSampleOutput> fuzzCvdOut( kN );

	TestRng rng{};
	for ( size_t i = 0u; i < kN; ++i ) {
		const float thetaV = rng.nextFloat() * 1.565f;
		const float phiV = rng.nextFloat() * kExoticTwoPi;
		const float thetaL = rng.nextFloat() * 1.565f;
		const float phiL = rng.nextFloat() * kExoticTwoPi;
		ExoticF3 v = unitFromAngles( thetaV, phiV );
		ExoticF3 l = unitFromAngles( thetaL, phiL );
		if ( i % 37u == 0u ) {
			v = ExoticF3{ 0.0f, 0.0f, 0.0f }; // degenerate zero vector stress
		}
		if ( i % 41u == 0u ) {
			l = ExoticF3{ 0.0f, 0.0f, -0.5f }; // lower-hemisphere stress
		}
		fuzzMatIn[i] = ExoticMaterialSampleInput{
			ExoticF4{ v.x, v.y, v.z, -40.0f + rng.nextFloat() * 160.0f },
			ExoticF4{ l.x, l.y, l.z, rng.nextFloat() * 10000.0f },
			ExoticF4{ ( rng.nextFloat() - 0.5f ) * 100.0f, ( rng.nextFloat() - 0.5f ) * 100.0f,
					  rng.nextFloat() * 20.0f, rng.nextFloat() * 10.0f },
			static_cast<uint32_t>( i % catalog.size() ),
			0u,
			rng.nextFloat() * 4.0f,
			rng.nextFloat() * 20.0f,
		};
		fuzzFilmIn[i] = FilmSampleInput{
			ExoticF4{ rng.nextFloat() * 10.0f - 1.0f, rng.nextFloat() * 10.0f - 1.0f,
					  rng.nextFloat() * 10.0f - 1.0f, rng.nextFloat() * 10.0f - 1.0f },
			ExoticF4{ ( rng.nextFloat() - 0.5f ) * 500.0f, ( rng.nextFloat() - 0.5f ) * 500.0f,
					  ( rng.nextFloat() - 0.5f ) * 12.0f, rng.nextFloat() * 1000.0f },
		};
		fuzzCvdIn[i] = ExoticF4{ rng.nextFloat() * 3.0f - 0.5f, rng.nextFloat() * 3.0f - 0.5f,
								 rng.nextFloat() * 3.0f - 0.5f, 1.0f };
	}

	const HistoricalFilmParams filmP = makeKodakAerochromeIrParams();
	const CvdAccessibilityParams cvdP =
		makeCvdAccessibilityParams( kCvdDeuteranopia, kCvdModeDaltonizeAndSimulate, 0.85f, 0.90f );

	// Warm up both 18-core CPU thread team & Metal GPU buffers before enabling strict zero-alloc gate.
	need( gpuEngine.ensureMaterialCapacity( static_cast<uint32_t>( catalog.size() ) ), "GPU mat warmup" );
	need( gpuEngine.ensureBatchCapacity( static_cast<uint32_t>( kN ) ), "GPU batch warmup" );
	(void)evaluateExoticMaterialBatchCpu( catalog, fuzzMatIn, fuzzMatOut, cfg, 0u );
	evaluateHistoricalFilmBatchCpu( filmP, fuzzFilmIn, fuzzFilmOut, cfg, 0u );
	evaluateCvdAccessibilityBatchCpu( cvdP, fuzzCvdIn, fuzzCvdOut, cfg, 0u );

	// Strict 0 steady-state C++ heap allocations gate (1T + 18-core parallel CPU batches)!
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	const uint32_t invFuzz1T = evaluateExoticMaterialBatchCpu( catalog, fuzzMatIn, fuzzMatOut, cfg, 1u );
	const uint32_t invFuzzMt = evaluateExoticMaterialBatchCpu( catalog, fuzzMatIn, fuzzMatOut, cfg, 0u );
	evaluateHistoricalFilmBatchCpu( filmP, fuzzFilmIn, fuzzFilmOut, cfg, 0u );
	evaluateCvdAccessibilityBatchCpu( cvdP, fuzzCvdIn, fuzzCvdOut, cfg, 0u );
	gTrackAllocs.store( false, std::memory_order_release );
	const uint64_t steadyCpuAllocs = gAllocCount.load( std::memory_order_relaxed );
	need( invFuzz1T == 0u && invFuzzMt == 0u, "Fuzz batch had unexpected invalid material indices" );
	need( steadyCpuAllocs == 0u, "Expected 0 steady-state C++ heap allocations during CPU batches, observed " +
									 std::to_string( steadyCpuAllocs ) );

	// Strict 0 steady-state Metal GPU buffer reallocations gate!
	const uint64_t gpuBufAllocsBefore = gpuEngine.bufferAllocationCount();
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		(void)gpuEngine.encodeExoticMaterialBatch( cmd, catalog, fuzzMatIn );
		(void)gpuEngine.encodeHistoricalFilmBatch( cmd, filmP, fuzzFilmIn );
		(void)gpuEngine.encodeCvdAccessibilityBatch( cmd, cvdP, fuzzCvdIn );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Fuzz GPU command failed", cmd.error );
	}
	const uint64_t steadyGpuBufAllocs = gpuEngine.bufferAllocationCount() - gpuBufAllocsBefore;
	need( steadyGpuBufAllocs == 0u, "Expected 0 steady-state Metal GPU buffer reallocations, observed " +
										std::to_string( steadyGpuBufAllocs ) );

	// Verify 0 NaN/Inf across all 2048 adversarial CPU & GPU outputs.
	const auto gpuMatFuzz = gpuEngine.materialOutputs( static_cast<uint32_t>( kN ) );
	const auto gpuFilmFuzz = gpuEngine.filmOutputs( static_cast<uint32_t>( kN ) );
	const auto gpuCvdFuzz = gpuEngine.cvdOutputs( static_cast<uint32_t>( kN ) );
	for ( size_t i = 0u; i < kN; ++i ) {
		need( allFinite4( fuzzMatOut[i].brdfAndEnergyBound ) &&
				  allFinite4( fuzzMatOut[i].emissiveAndPeakLambda ) &&
				  allFinite4( gpuMatFuzz[i].brdfAndEnergyBound ) &&
				  allFinite4( gpuMatFuzz[i].emissiveAndPeakLambda ),
			  "Fuzz exotic material produced NaN/Inf" );
		need( fuzzMatOut[i].brdfAndEnergyBound.x >= 0.0f && fuzzMatOut[i].brdfAndEnergyBound.y >= 0.0f &&
				  fuzzMatOut[i].brdfAndEnergyBound.z >= 0.0f && gpuMatFuzz[i].brdfAndEnergyBound.x >= 0.0f &&
				  gpuMatFuzz[i].brdfAndEnergyBound.y >= 0.0f && gpuMatFuzz[i].brdfAndEnergyBound.z >= 0.0f,
			  "Fuzz exotic material produced negative BRDF radiance" );
		need( allFinite4( fuzzFilmOut[i].rgbAndDensity ) && allFinite4( gpuFilmFuzz[i].rgbAndDensity ),
			  "Fuzz film process produced NaN/Inf" );
		need( allFinite4( fuzzCvdOut[i].rgbAndLuma ) && allFinite4( gpuCvdFuzz[i].rgbAndLuma ),
			  "Fuzz CVD process produced NaN/Inf" );
	}

	std::printf(
		"[PASS] Suite 5: 0 Steady-State Allocations verified (cpuHeapAllocs=%llu, gpuBufAllocs=%llu) & "
		"0 NaN/Inf across %zu x 3 adversarial CPU+GPU fuzz samples.\n",
		static_cast<unsigned long long>( steadyCpuAllocs ),
		static_cast<unsigned long long>( steadyGpuBufAllocs ), kN );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const ExoticMaterialsAndSpecialtyColorConfig cfg = testMirroredConfig();

			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating Metal command queue" );

			const std::string shaderSrc = concatMetalSources( {
				"OrraMetal/Engine/Color/SpectralOptics.h",
				"OrraMetal/Engine/Render/PBR/Microfacet.h",
				"OrraMetal/Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.h",
				"OrraMetal/Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.metal",
			} );
			id<MTLLibrary> lib = compileMetalStrict( gpu, shaderSrc, "ExoticMaterialsAndSpecialtyColor.metal" );

			ExoticMaterialsGpuEngine gpuEngine;
			std::string errMsg;
			need( gpuEngine.initialize( gpu, lib, cfg, 64u, 4096u, &errMsg ),
				  "ExoticMaterialsGpuEngine initialize failed: " + errMsg );

			std::printf( "[INFO] Live Metal GPU: %s (Metal 3.1 strict -Werror library compiled)\n",
						 gpu.name.UTF8String );

			testNarrowLobes( queue, gpuEngine, cfg );
			testWhiteFurnaceGate( queue, gpuEngine, cfg );
			testExoticMaterialPhysics( queue, gpuEngine, cfg );
			testHistoricalFilmEmulsions( queue, gpuEngine, cfg );
			testCvdAndDaltonization( queue, gpuEngine, cfg );
			testZeroSteadyStateAllocsAndFuzz( queue, gpuEngine, cfg );

			std::printf( "[ALL PASS] ExoticMaterialsAndSpecialtyColorTest: all 6 suites passed cleanly!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
