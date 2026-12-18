// Live Apple M5 Max Metal 3.1 GPU + ARM64 C++20 Verification Suite for:
//   Cutting-Edge Pillar 3: SpatiotemporalDenoiserAndRayReconstruction
//   (NRD / ReBLUR / SVGF-Class Multi-Signal Spatiotemporal Ray-Tracing Denoiser
//    + Hit-Distance Parallax Virtual Motion Vectors
//    + Variance-Guided 5x5 A-Trous Edge-Stopping Wavelet Filter
//    + Compact 8 -> 8 -> 4 Neural Ray-Reconstruction Residual Refiner)
//
// Suites:
//   0. ABI static_asserts, Mirrored Config + Upward Overrides + 6 Negative Controls,
//      Zero-Cost Disabled Path, Strict Metal 3.1 (-Werror) Compile & VRAM Audit (>= 10x leaner)
//   1. 1-spp Monte Carlo Noise Reduction & 1000x Firefly Rejection Proof (SNR >= +12 dB, 0 NaN/Inf)
//   2. Sharp Geometric / Depth / Normal Edge Preservation Proof (< 2% bleed across 4 A-Trous passes)
//   3. Specular Hit-Distance Parallax Virtual Motion Vectors, Moving-Reflection YCoCg Clamp
//      & Sudden Geometric Disocclusion Reset Proof
//   4. Live Metal 3.1 GPU Execution + CPU <-> GPU Exact Parity (maxErr < 1e-4),
//      Adversarial NaN/Inf Fuzz, 0 Steady-State Allocations & Default-Res GPU Timing

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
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
	if ( gTrackAllocs ) {
		++gAllocCount;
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
using namespace engine::render::denoising;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "SpatiotemporalDenoiserAndRayReconstructionTest FAILED: ";
		full.append( msg.data(), msg.size() );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string resolveOrraFile( const std::string& relUnderOrra ) {
	std::error_code ec;
	const std::string withPrefix = "OrraMetal/" + relUnderOrra;
	if ( std::filesystem::exists( withPrefix, ec ) && !ec ) {
		return withPrefix;
	}
	if ( std::filesystem::exists( relUnderOrra, ec ) && !ec ) {
		return relUnderOrra;
	}
	return withPrefix;
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path, std::ios::binary );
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

struct TestRng {
	uint32_t s = 0xD3A015E7u;
	uint32_t nextU32() noexcept {
		uint32_t z = ( s += 0x9E3779B9u );
		z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
		z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
		return z ^ ( z >> 16u );
	}
	float nextFloat() noexcept { return float( nextU32() >> 8u ) * ( 1.0f / 16777216.0f ); }
};

bool isFiniteSignal( const DenoiserSignalSample& s ) noexcept {
	return std::isfinite( s.diffuseRgbHitDist.x ) && std::isfinite( s.diffuseRgbHitDist.y ) &&
		   std::isfinite( s.diffuseRgbHitDist.z ) && std::isfinite( s.diffuseRgbHitDist.w ) &&
		   std::isfinite( s.specularRgbHitDist.x ) && std::isfinite( s.specularRgbHitDist.y ) &&
		   std::isfinite( s.specularRgbHitDist.z ) && std::isfinite( s.specularRgbHitDist.w );
}

bool isFiniteHistory( const DenoiserHistoryPixel& h ) noexcept {
	return std::isfinite( h.diffuseAccumMomentMean.x ) && std::isfinite( h.diffuseAccumMomentMean.y ) &&
		   std::isfinite( h.diffuseAccumMomentMean.z ) && std::isfinite( h.diffuseAccumMomentMean.w ) &&
		   std::isfinite( h.specularAccumMomentMean.x ) && std::isfinite( h.specularAccumMomentMean.y ) &&
		   std::isfinite( h.specularAccumMomentMean.z ) && std::isfinite( h.specularAccumMomentMean.w ) &&
		   std::isfinite( h.momentsDiffuseMean2 ) && std::isfinite( h.momentsSpecMean2 );
}

double runGpuFrameAndTimeMs( id<MTLCommandQueue> queue, SpatiotemporalDenoiserGpuEngine& gpuEngine,
							 std::span<const DenoiserGBufferSample> gbuf,
							 std::span<const DenoiserSignalSample> signal, const DenoiserCameraFrame& cam ) {
	gpuEngine.uploadFrame( gbuf, signal );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	need( cmd != nil, "Failed to allocate MTLCommandBuffer" );
	gpuEngine.encodeFrame( cmd, cam );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "GPU denoiser command buffer failed", cmd.error );
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Config + Overrides + Negative Controls,
//          Zero-Cost Disabled Path, Strict Metal 3.1 Compile & VRAM Audit
// ============================================================================
struct Suite0Artifacts {
	SpatiotemporalDenoiserConfig cfg{};
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLLibrary> lib = nil;
};

Suite0Artifacts runSuite0() {
	// 0A. Strict GPU POD ABI & standard-layout static_asserts.
	static_assert( sizeof( DenoiserGBufferSample ) == 48, "DenoiserGBufferSample must be 48 B" );
	static_assert( sizeof( DenoiserSignalSample ) == 32, "DenoiserSignalSample must be 32 B" );
	static_assert( sizeof( DenoiserHistoryPixel ) == 48, "DenoiserHistoryPixel must be 48 B" );
	static_assert( sizeof( DenoiserUniforms ) == 224, "DenoiserUniforms must be 224 B" );
	static_assert( sizeof( DenoiserQualityMetrics ) == 32, "DenoiserQualityMetrics must be 32 B" );
	static_assert( sizeof( DenoiserPassCounters ) == 16, "DenoiserPassCounters must be 16 B" );
	static_assert( sizeof( DenoiserNeuralWeights ) == 432, "DenoiserNeuralWeights must be 432 B" );

	static_assert( std::is_trivially_copyable_v<DenoiserGBufferSample> );
	static_assert( std::is_trivially_copyable_v<DenoiserSignalSample> );
	static_assert( std::is_trivially_copyable_v<DenoiserHistoryPixel> );
	static_assert( std::is_trivially_copyable_v<DenoiserUniforms> );
	static_assert( std::is_trivially_copyable_v<DenoiserQualityMetrics> );
	static_assert( std::is_trivially_copyable_v<DenoiserPassCounters> );
	static_assert( std::is_trivially_copyable_v<DenoiserNeuralWeights> );

	// 0B. Load mirrored JSON config via engine::core::ConfigRegistry.
	ConfigRegistry reg;
	auto cfgRes = SpatiotemporalDenoiserConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading spatiotemporal_denoiser_and_ray_reconstruction_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const SpatiotemporalDenoiserConfig cfg = *cfgRes.value();

	const std::string engineJsonPath =
		resolveOrraFile( "Engine/Config/Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json" );
	const std::string engineJsonBytes = readTextFile( engineJsonPath );

	need( cfg.enabled && cfg.atrousPassCount == 4u && cfg.maxAccumFramesDiffuse == 32u &&
			  cfg.maxAccumFramesSpecular == 16u && cfg.defaultWidth == 256u && cfg.defaultHeight == 144u,
		  "Unexpected default config values loaded from mirrored JSON" );

	// 0C. Upward override proof (no hard-coded low policy caps!).
	const std::string upwardJson = R"({
		"schema_version": 1,
		"enabled": true,
		"default_width": 1920,
		"default_height": 1080,
		"max_width": 7680,
		"max_height": 4320,
		"max_accum_frames_diffuse": 128,
		"max_accum_frames_specular": 64,
		"atrous_pass_count": 6,
		"phi_luminance": 8.0,
		"phi_normal": 256.0,
		"phi_depth": 0.05,
		"firefly_luma_clamp": 12.0,
		"specular_parallax_hit_dist_factor": 1.5,
		"variance_clamp_gamma": 2.5,
		"disocclusion_normal_cos": 0.90,
		"disocclusion_depth_rel": 0.12,
		"enable_temporal_accumulation": true,
		"enable_virtual_motion_vectors": true,
		"enable_firefly_suppression": true,
		"enable_atrous_spatial_filter": true,
		"enable_neural_ray_reconstruction": true,
		"use_fp16_neural_weights": false,
		"neural_blend_weight": 0.75,
		"neural_residual_max": 0.5,
		"gpu_threadgroup_width": 16,
		"gpu_threadgroup_height": 16,
		"vram_budget_mib": 12.0,
		"reference_baseline_vram_mib": 128.0,
		"strict_zero_alloc_steady_state": true
	})";
	auto upRes = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserUpward", upwardJson );
	need( bool( upRes ),
		  "Upward config override must succeed: " + ( upRes ? std::string{} : upRes.error().format() ) );
	need( upRes.value()->maxWidth == 7680u && upRes.value()->maxHeight == 4320u &&
			  upRes.value()->maxAccumFramesDiffuse == 128u && upRes.value()->maxAccumFramesSpecular == 64u &&
			  upRes.value()->atrousPassCount == 6u && std::fabs( upRes.value()->neuralBlendWeight - 0.75f ) < 1e-6f,
		  "Upward override values did not propagate accurately" );

	// 0D. 6 Strict Negative Controls (UnknownKey, SchemaVersionMismatch, RangeViolation x3, MissingRequiredKey).
	// Neg 1: Unknown/misspelled key rejected loudly by finishStrict().
	{
		std::string badKeyJson = engineJsonBytes;
		const size_t closeBrace = badKeyJson.rfind( '}' );
		need( closeBrace != std::string::npos, "Invalid JSON text" );
		badKeyJson.insert( closeBrace, ", \"unexpected_policy_key\": 42 " );
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegUnknownKey", badKeyJson );
		need( !res && res.error().code == ConfigErrorCode::UnknownKey,
			  "Negative control 1 failed: unknown key must fail with UnknownKey" );
	}
	// Neg 2: Wrong schema_version rejected loudly.
	{
		std::string badSchema = engineJsonBytes;
		const size_t pos = badSchema.find( "\"schema_version\": 1" );
		need( pos != std::string::npos, "Missing schema_version token" );
		badSchema.replace( pos, 19u, "\"schema_version\": 2" );
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegSchema", badSchema );
		need( !res && res.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Negative control 2 failed: wrong schema_version must fail with SchemaVersionMismatch" );
	}
	// Neg 3: Negative/invalid phi_depth rejected loudly.
	{
		std::string badPhi = engineJsonBytes;
		const size_t pos = badPhi.find( "\"phi_depth\": 0.02" );
		need( pos != std::string::npos, "Missing phi_depth token" );
		badPhi.replace( pos, 17u, "\"phi_depth\": -0.5" );
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegPhiDepth", badPhi );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 3 failed: negative phi_depth must fail with RangeViolation" );
	}
	// Neg 4: Cross-field violation default_width > max_width rejected loudly.
	{
		std::string badDims = engineJsonBytes;
		const size_t pos = badDims.find( "\"default_width\": 256" );
		need( pos != std::string::npos, "Missing default_width token" );
		badDims.replace( pos, 20u, "\"default_width\": 4096" );
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegWidthCap", badDims );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 4 failed: default_width > max_width must fail with RangeViolation" );
	}
	// Neg 5: Missing required keys rejected loudly.
	{
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegMissing",
																	 R"({"schema_version": 1, "enabled": true})" );
		need( !res && res.error().code == ConfigErrorCode::MissingRequiredKey,
			  "Negative control 5 failed: missing required key must fail with MissingRequiredKey" );
	}
	// Neg 6: Non-power-of-two gpu_threadgroup_width rejected loudly.
	{
		std::string badTg = engineJsonBytes;
		const size_t pos = badTg.find( "\"gpu_threadgroup_width\": 8" );
		need( pos != std::string::npos, "Missing gpu_threadgroup_width token" );
		badTg.replace( pos, 26u, "\"gpu_threadgroup_width\": 6" );
		auto res = reg.loadFromMemory<SpatiotemporalDenoiserConfig>( "Test/DenoiserNegTgPow2", badTg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 6 failed: non-power-of-two threadgroup width must fail with RangeViolation" );
	}

	// 0E. Zero-cost disabled path proof (CPU + GPU).
	{
		SpatiotemporalDenoiserConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		SpatiotemporalDenoiserEngine cpuDisabled;
		gAllocCount = 0u;
		gTrackAllocs = true;
		const bool initOk = cpuDisabled.initialize( disabledCfg, 32u, 32u );
		gTrackAllocs = false;
		const uint64_t disabledInitAllocs = gAllocCount;
		need( initOk && cpuDisabled.workingMemoryBytes() == 0u && disabledInitAllocs == 0u,
			  "Disabled CPU denoiser must allocate 0 bytes on init" );

		std::vector<DenoiserGBufferSample> gbuf( 32u * 32u, DenoiserGBufferSample{} );
		std::vector<DenoiserSignalSample> sigIn( 32u * 32u, DenoiserSignalSample{} );
		std::vector<DenoiserSignalSample> sigOut( 32u * 32u, DenoiserSignalSample{} );
		for ( size_t i = 0u; i < sigIn.size(); ++i ) {
			sigIn[i].diffuseRgbHitDist = simd_make_float4( float( i ) * 0.01f, 0.25f, 0.5f, 2.0f );
			sigIn[i].specularRgbHitDist = simd_make_float4( 0.75f, float( i ) * 0.02f, 0.1f, 4.0f );
		}
		DenoiserCameraFrame cam{};
		DenoiserPassCounters ctr{};
		gAllocCount = 0u;
		gTrackAllocs = true;
		const bool stepOk = cpuDisabled.denoiseFrame( gbuf, sigIn, cam, sigOut, &ctr );
		gTrackAllocs = false;
		need( stepOk && gAllocCount == 0u,
			  "Disabled CPU denoiser step must perform 0 heap allocations" );
		need( std::memcmp( sigIn.data(), sigOut.data(), sigIn.size() * sizeof( DenoiserSignalSample ) ) == 0,
			  "Disabled CPU denoiser must pass raw signal through bit-identically" );
	}

	// 0F. Strict Metal 3.1 (-Werror) shader compilation & live GPU VRAM audit (< 12 MiB, >= 10x leaner).
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	need( gpu != nil, "No Metal GPU device available" );
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	need( queue != nil, "Failed creating Metal command queue" );

	const std::string headerSrc = stripPragmaOnce(
		readTextFile( resolveOrraFile( "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.h" ) ) );
	const std::string metalSrc = stripPragmaOnce(
		readTextFile( resolveOrraFile( "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.metal" ) ) );
	const std::string combinedSrc = headerSrc + "\n" + metalSrc;
	id<MTLLibrary> lib = compileMetalStrict( gpu, combinedSrc, "SpatiotemporalDenoiserAndRayReconstruction.metal" );

	// Disabled GPU path allocates 0 VRAM.
	{
		SpatiotemporalDenoiserConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		SpatiotemporalDenoiserGpuEngine gpuDisabled;
		std::string errMsg;
		need( gpuDisabled.initialize( gpu, lib, disabledCfg, 0u, 0u, &errMsg ),
			  "Disabled GPU denoiser initialize failed: " + errMsg );
		need( gpuDisabled.totalVramBytes() == 0u && gpuDisabled.bufferAllocationCount() == 0u,
			  "Disabled GPU denoiser must allocate 0 VRAM" );
	}

	// Enabled default-config GPU VRAM audit (< 12 MiB total, >= 10x leaner than UE 5.9 128 MiB).
	{
		SpatiotemporalDenoiserGpuEngine gpuAudit;
		std::string errMsg;
		need( gpuAudit.initialize( gpu, lib, cfg, 0u, 0u, &errMsg ),
			  "Default GPU denoiser initialize failed: " + errMsg );
		const double totalMiB = double( gpuAudit.totalVramBytes() ) / ( 1024.0 * 1024.0 );
		const double stateMiB = double( gpuAudit.denoiserStateVramBytes() ) / ( 1024.0 * 1024.0 );
		const double leanerRatio = double( cfg.referenceBaselineVramMiB ) / totalMiB;
		const double stateLeanerRatio = double( cfg.referenceBaselineVramMiB ) / stateMiB;
		need( totalMiB < double( cfg.vramBudgetMiB ),
			  "Total GPU denoiser VRAM must stay strictly < 12 MiB (observed " + std::to_string( totalMiB ) + " MiB)" );
		need( leanerRatio >= 10.0,
			  "GPU denoiser VRAM must be >= 10x leaner than 128 MiB baseline (observed " + std::to_string( leanerRatio ) +
				  "x)" );

		// Regression: vram_budget_mib MUST be enforced BEFORE allocating GPU buffers!
		// A 1080p allocation (~633 MiB) against the 12 MiB default budget must fail cleanly with 0 allocs.
		SpatiotemporalDenoiserGpuEngine overBudget;
		std::string budgetErr;
		need( !overBudget.initialize( gpu, lib, cfg, 1920u, 1080u, &budgetErr ),
			  "1080p denoiser init must be rejected against 12 MiB vram_budget_mib!" );
		need( overBudget.totalVramBytes() == 0u && overBudget.bufferAllocationCount() == 0u && !budgetErr.empty(),
			  "Over-budget rejection must allocate 0 GPU buffers and populate error message" );

		// Raising vram_budget_mib to cover a larger resolution must succeed cleanly.
		SpatiotemporalDenoiserConfig largerCfg = cfg;
		largerCfg.vramBudgetMiB = 64.0f;
		SpatiotemporalDenoiserGpuEngine withinLargerBudget;
		std::string largerErr;
		need( withinLargerBudget.initialize( gpu, lib, largerCfg, 512u, 288u, &largerErr ),
			  "512x288 denoiser init under 64 MiB budget should succeed: " + largerErr );
		need( double( withinLargerBudget.totalVramBytes() ) <= 64.0 * 1024.0 * 1024.0,
			  "Allocated VRAM must stay within raised budget" );

		std::printf( "[PASS] Suite 0: ABI verified (48/32/48/224/32/16/432 B), Engine JSON config + VRAM budget gate, "
					 "upward overrides, 6 negative controls, 0-cost disabled path, Metal 3.1 -Werror compile, "
					 "VRAM=%.3f MiB total (%.1fx leaner) / %.3f MiB state (%.1fx leaner vs %.0f MiB baseline).\n",
					 totalMiB, leanerRatio, stateMiB, stateLeanerRatio, double( cfg.referenceBaselineVramMiB ) );
	}

	Suite0Artifacts out{};
	out.cfg = cfg;
	out.gpu = gpu;
	out.queue = queue;
	out.lib = lib;
	return out;
}

// ============================================================================
// Suite 1: 1-spp Monte Carlo Noise Reduction & 1000x Firefly Rejection Proof
// ============================================================================
void runSuite1NoiseAndFireflies( const Suite0Artifacts& env ) {
	constexpr uint32_t kW = 64u;
	constexpr uint32_t kH = 64u;
	constexpr size_t kN = size_t( kW ) * size_t( kH );
	constexpr uint32_t kFrames = 16u;

	SpatiotemporalDenoiserEngine cpuEngine;
	need( cpuEngine.initialize( env.cfg, kW, kH ), "Suite 1 CPU init failed" );

	SpatiotemporalDenoiserGpuEngine gpuEngine;
	std::string errMsg;
	need( gpuEngine.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 1 GPU init failed: " + errMsg );

	std::vector<DenoiserGBufferSample> gbuf( kN );
	std::vector<DenoiserSignalSample> gt( kN );
	for ( uint32_t y = 0u; y < kH; ++y ) {
		for ( uint32_t x = 0u; x < kW; ++x ) {
			const size_t i = size_t( y ) * kW + x;
			const float u = ( float( x ) + 0.5f ) / float( kW );
			const float v = ( float( y ) + 0.5f ) / float( kH );
			gbuf[i].worldPosLinearDepth = simd_make_float4( ( u - 0.5f ) * 6.0f, ( v - 0.5f ) * 6.0f, 0.0f, 5.0f );
			gbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.25f );
			gbuf[i].motionVecXY = simd_make_float2( 0.0f, 0.0f );
			gbuf[i].hitDistanceM = 4.0f;
			gbuf[i].meshId = 1u;

			const float pi = 3.14159265f;
			gt[i].diffuseRgbHitDist = simd_make_float4( 0.65f + 0.12f * std::sin( u * pi ),
														0.52f + 0.10f * std::cos( v * pi ),
														0.44f + 0.08f * std::sin( ( u + v ) * pi ), 3.0f );
			gt[i].specularRgbHitDist = simd_make_float4( 0.42f + 0.10f * std::cos( u * pi ),
														 0.48f + 0.08f * std::sin( v * pi ),
														 0.55f + 0.08f * std::cos( ( u - v ) * pi ), 4.0f );
		}
	}

	DenoiserCameraFrame cam{};
	cam.cameraPos = simd_make_float3( 0.0f, -4.0f, 3.0f );
	cam.prevCameraPos = cam.cameraPos;
	cam.prevViewProj = makeDenoiserPerspectiveLookAt( cam.cameraPos, simd_make_float3( 0.0f, 0.0f, 0.0f ),
													  simd_make_float3( 0.0f, 0.0f, 1.0f ), 0.9f, 1.0f, 0.1f, 100.0f );
	cam.currInvViewProj = denoiserSafeInverse4x4( cam.prevViewProj );

	TestRng rng{ 0x15BBF123u };
	std::vector<DenoiserSignalSample> rawFrame( kN );
	std::vector<DenoiserSignalSample> cpuOut( kN );
	std::vector<uint8_t> isFirefly( kN, 0u );
	DenoiserPassCounters lastCpuCtr{};
	uint32_t lastFrameInjectedFireflies = 0u;

	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		lastFrameInjectedFireflies = 0u;
		for ( size_t i = 0u; i < kN; ++i ) {
			auto jitter = [&]() noexcept { return 0.15f + 1.70f * rng.nextFloat(); }; // exact mean 1.0, std 0.491
			simd_float3 d = simd_make_float3( gt[i].diffuseRgbHitDist.x * jitter(),
											  gt[i].diffuseRgbHitDist.y * jitter(),
											  gt[i].diffuseRgbHitDist.z * jitter() );
			simd_float3 s = simd_make_float3( gt[i].specularRgbHitDist.x * jitter(),
											  gt[i].specularRgbHitDist.y * jitter(),
											  gt[i].specularRgbHitDist.z * jitter() );
			isFirefly[i] = 0u;
			if ( rng.nextFloat() < 0.015f ) {
				d *= 1000.0f;
				s *= 1000.0f;
				isFirefly[i] = 1u;
				++lastFrameInjectedFireflies;
			}
			rawFrame[i].diffuseRgbHitDist = simd_make_float4( d, 3.0f );
			rawFrame[i].specularRgbHitDist = simd_make_float4( s, 4.0f );
		}
		need( cpuEngine.denoiseFrame( gbuf, rawFrame, cam, cpuOut, &lastCpuCtr ), "Suite 1 CPU frame failed" );
		(void)runGpuFrameAndTimeMs( env.queue, gpuEngine, gbuf, rawFrame, cam );
	}

	const auto gpuOut = gpuEngine.outputSpan();
	const DenoiserPassCounters lastGpuCtr = gpuEngine.readCounters();
	const DenoiserQualityMetrics cpuMetrics =
		computeDenoiserQualityMetrics( kW, kH, gbuf, rawFrame, cpuOut, gt, lastCpuCtr, false );
	const DenoiserQualityMetrics gpuMetrics =
		computeDenoiserQualityMetrics( kW, kH, gbuf, rawFrame, gpuOut, gt, lastGpuCtr, true );

	// Also compute strict non-firefly 1-spp Monte Carlo SNR gain to prove true variance collapse!
	double cleanRawSq = 0.0;
	double cleanDenSq = 0.0;
	uint64_t cleanComps = 0u;
	float maxDenoisedLuma = 0.0f;
	float maxParityErr = 0.0f;
	for ( size_t i = 0u; i < kN; ++i ) {
		need( isFiniteSignal( cpuOut[i] ) && isFiniteSignal( gpuOut[i] ), "Suite 1 produced NaN/Inf" );
		const float dl = denoiserLuminance( denoiserXyz( gpuOut[i].diffuseRgbHitDist ) );
		const float sl = denoiserLuminance( denoiserXyz( gpuOut[i].specularRgbHitDist ) );
		maxDenoisedLuma = std::max( maxDenoisedLuma, std::max( dl, sl ) );

		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].diffuseRgbHitDist.x - gpuOut[i].diffuseRgbHitDist.x ) );
		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].diffuseRgbHitDist.y - gpuOut[i].diffuseRgbHitDist.y ) );
		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].diffuseRgbHitDist.z - gpuOut[i].diffuseRgbHitDist.z ) );
		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].specularRgbHitDist.x - gpuOut[i].specularRgbHitDist.x ) );
		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].specularRgbHitDist.y - gpuOut[i].specularRgbHitDist.y ) );
		maxParityErr = std::max( maxParityErr, std::fabs( cpuOut[i].specularRgbHitDist.z - gpuOut[i].specularRgbHitDist.z ) );

		if ( isFirefly[i] == 0u ) {
			const float rV[6] = { rawFrame[i].diffuseRgbHitDist.x, rawFrame[i].diffuseRgbHitDist.y,
								  rawFrame[i].diffuseRgbHitDist.z, rawFrame[i].specularRgbHitDist.x,
								  rawFrame[i].specularRgbHitDist.y, rawFrame[i].specularRgbHitDist.z };
			const float dV[6] = { gpuOut[i].diffuseRgbHitDist.x, gpuOut[i].diffuseRgbHitDist.y,
								  gpuOut[i].diffuseRgbHitDist.z, gpuOut[i].specularRgbHitDist.x,
								  gpuOut[i].specularRgbHitDist.y, gpuOut[i].specularRgbHitDist.z };
			const float gV[6] = { gt[i].diffuseRgbHitDist.x, gt[i].diffuseRgbHitDist.y, gt[i].diffuseRgbHitDist.z,
								  gt[i].specularRgbHitDist.x, gt[i].specularRgbHitDist.y, gt[i].specularRgbHitDist.z };
			for ( int c = 0; c < 6; ++c ) {
				const double er = double( rV[c] ) - double( gV[c] );
				const double ed = double( dV[c] ) - double( gV[c] );
				cleanRawSq += er * er;
				cleanDenSq += ed * ed;
				++cleanComps;
			}
		}
	}
	const double cleanRawRmse = std::sqrt( cleanRawSq / double( cleanComps ) );
	const double cleanDenRmse = std::sqrt( cleanDenSq / double( cleanComps ) );
	const double cleanSnrGainDb = 20.0 * std::log10( cleanRawRmse / std::max( cleanDenRmse, 1e-7 ) );

	need( cpuMetrics.nanInfCount == 0u && gpuMetrics.nanInfCount == 0u, "Suite 1 must have 0 NaN/Inf" );
	need( cpuMetrics.snrGainDb >= 12.0f && gpuMetrics.snrGainDb >= 12.0f,
		  "Total SNR gain must be >= +12 dB (got " + std::to_string( gpuMetrics.snrGainDb ) + " dB)" );
	need( cleanSnrGainDb >= 12.0,
		  "Pure 1-spp non-firefly SNR gain must be >= +12 dB (got " + std::to_string( cleanSnrGainDb ) + " dB)" );
	need( lastGpuCtr.fireflyRejectedCount >= ( lastFrameInjectedFireflies * 8u ) / 10u &&
			  lastGpuCtr.fireflyRejectedCount == lastCpuCtr.fireflyRejectedCount,
		  "1000x fireflies must be caught consistently on CPU & GPU" );
	need( maxDenoisedLuma < 5.0f,
		  "Not a single 1000x firefly may survive clamping (maxDenoisedLuma=" + std::to_string( maxDenoisedLuma ) + ")" );
	need( maxParityErr < 1.0e-4f,
		  "Suite 1 CPU/GPU parity exceeded 1e-4 (got " + std::to_string( maxParityErr ) + ")" );

	std::printf( "[PASS] Suite 1 (1-spp MC + 1000x Fireflies): totalSNR=+%.2f dB, pure1sppSNR=+%.2f dB "
				 "(rawRMSE=%.4f -> denRMSE=%.4f), firefliesRejected=%u/%u, maxOutLuma=%.3f, "
				 "CPU/GPU maxErr=%.2e, 0 NaN/Inf.\n",
				 double( gpuMetrics.snrGainDb ), cleanSnrGainDb, cleanRawRmse, cleanDenRmse,
				 lastGpuCtr.fireflyRejectedCount, lastFrameInjectedFireflies, double( maxDenoisedLuma ),
				 double( maxParityErr ) );
}

// ============================================================================
// Suite 2: Sharp Geometric / Depth / Normal Edge Preservation (< 2% Bleed!)
// ============================================================================
void runSuite2EdgePreservation( const Suite0Artifacts& env ) {
	constexpr uint32_t kW = 64u;
	constexpr uint32_t kH = 64u;
	constexpr size_t kN = size_t( kW ) * size_t( kH );
	constexpr uint32_t kSplitX = 32u;

	SpatiotemporalDenoiserEngine cpuEngine;
	SpatiotemporalDenoiserGpuEngine gpuEngine;
	std::string errMsg;
	need( cpuEngine.initialize( env.cfg, kW, kH ), "Suite 2 CPU init failed" );
	need( gpuEngine.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 2 GPU init failed: " + errMsg );

	DenoiserCameraFrame cam{};
	auto measureEdgeCase = [&]( const char* label, bool sameMeshId, bool normalCrease, bool addNoise ) {
		cpuEngine.resetHistory();
		gpuEngine.resetHistory();

		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> gt( kN );
		for ( uint32_t y = 0u; y < kH; ++y ) {
			for ( uint32_t x = 0u; x < kW; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const bool isLeft = ( x < kSplitX );
				const float depth = normalCrease ? 5.0f : ( isLeft ? 2.0f : 12.0f );
				const simd_float3 nrm =
					normalCrease ? ( isLeft ? simd_make_float3( 0.0f, -1.0f, 0.0f ) : simd_make_float3( 0.0f, 0.0f, 1.0f ) )
								 : simd_make_float3( 0.0f, 0.0f, 1.0f );
				gbuf[i].worldPosLinearDepth = simd_make_float4( float( x ) * 0.05f, float( y ) * 0.05f, 0.0f, depth );
				gbuf[i].normalRoughness = simd_make_float4( nrm, 0.35f );
				gbuf[i].motionVecXY = simd_make_float2( 0.0f, 0.0f );
				gbuf[i].hitDistanceM = 3.0f;
				gbuf[i].meshId = sameMeshId ? 1u : ( isLeft ? 1u : 2u );

				const float diffVal = isLeft ? 10.0f : 1.0f; // 10x radiance jump!
				const float specVal = isLeft ? 8.0f : 0.8f;
				gt[i].diffuseRgbHitDist = simd_make_float4( diffVal, diffVal, diffVal, 2.0f );
				gt[i].specularRgbHitDist = simd_make_float4( specVal, specVal, specVal, 3.0f );
			}
		}

		std::vector<DenoiserSignalSample> rawFrame( kN );
		std::vector<DenoiserSignalSample> cpuOut( kN );
		TestRng rng{ 0xED6E5678u };
		const uint32_t frames = addNoise ? 12u : 2u;
		DenoiserPassCounters cpuCtr{};

		for ( uint32_t f = 0u; f < frames; ++f ) {
			for ( size_t i = 0u; i < kN; ++i ) {
				if ( addNoise ) {
					const float jd = 0.70f + 0.60f * rng.nextFloat();
					const float js = 0.70f + 0.60f * rng.nextFloat();
					rawFrame[i].diffuseRgbHitDist =
						simd_make_float4( gt[i].diffuseRgbHitDist.x * jd, gt[i].diffuseRgbHitDist.y * jd,
										  gt[i].diffuseRgbHitDist.z * jd, 2.0f );
					rawFrame[i].specularRgbHitDist =
						simd_make_float4( gt[i].specularRgbHitDist.x * js, gt[i].specularRgbHitDist.y * js,
										  gt[i].specularRgbHitDist.z * js, 3.0f );
				} else {
					rawFrame[i] = gt[i];
				}
			}
			need( cpuEngine.denoiseFrame( gbuf, rawFrame, cam, cpuOut, &cpuCtr ), "Suite 2 CPU frame failed" );
			(void)runGpuFrameAndTimeMs( env.queue, gpuEngine, gbuf, rawFrame, cam );
		}

		const auto gpuOut = gpuEngine.outputSpan();
		const DenoiserPassCounters gpuCtr = gpuEngine.readCounters();
		const DenoiserQualityMetrics metrics =
			computeDenoiserQualityMetrics( kW, kH, gbuf, rawFrame, gpuOut, gt, gpuCtr, true );

		// Measure relative bleed strictly at the adjacent boundary columns (x = 31 & x = 32) across interior rows!
		double darkBleedSum = 0.0;
		double brightBleedSum = 0.0;
		uint32_t rows = 0u;
		for ( uint32_t y = 8u; y < kH - 8u; ++y ) {
			const size_t iBright = size_t( y ) * kW + ( kSplitX - 1u );
			const size_t iDark = size_t( y ) * kW + kSplitX;
			const float brightDiff = denoiserLuminance( denoiserXyz( gpuOut[iBright].diffuseRgbHitDist ) );
			const float darkDiff = denoiserLuminance( denoiserXyz( gpuOut[iDark].diffuseRgbHitDist ) );
			const float brightSpec = denoiserLuminance( denoiserXyz( gpuOut[iBright].specularRgbHitDist ) );
			const float darkSpec = denoiserLuminance( denoiserXyz( gpuOut[iDark].specularRgbHitDist ) );
			brightBleedSum += std::max( std::fabs( brightDiff - 10.0f ) / 9.0f, std::fabs( brightSpec - 8.0f ) / 7.2f );
			darkBleedSum += std::max( std::fabs( darkDiff - 1.0f ) / 9.0f, std::fabs( darkSpec - 0.8f ) / 7.2f );
			++rows;
		}
		const double meanBrightBleed = brightBleedSum / double( rows );
		const double meanDarkBleed = darkBleedSum / double( rows );
		const double worstBleed = std::max( meanBrightBleed, meanDarkBleed );

		need( worstBleed < 0.02, std::string( "Suite 2 (" ) + label + ") boundary bleed exceeded 2% (got " +
									 std::to_string( worstBleed * 100.0 ) + "%)" );
		need( metrics.edgePreservationScore >= 0.98f,
			  std::string( "Suite 2 (" ) + label + ") edgePreservationScore must be >= 0.98 (got " +
				  std::to_string( metrics.edgePreservationScore ) + ")" );
		if ( addNoise ) {
			need( metrics.snrGainDb >= 12.0f,
				  std::string( "Suite 2 (" ) + label + ") noisy planes must still gain >= +12 dB SNR (got " +
					  std::to_string( metrics.snrGainDb ) + " dB)" );
		}
		return std::pair<double, float>{ worstBleed * 100.0, metrics.edgePreservationScore };
	};

	const auto [bleedDepthMesh, scoreDepthMesh] = measureEdgeCase( "Depth+MeshId", false, false, false );
	const auto [bleedDepthOnly, scoreDepthOnly] = measureEdgeCase( "DepthOnly_SameMesh", true, false, false );
	const auto [bleedNormalOnly, scoreNormalOnly] = measureEdgeCase( "Normal90_SameMeshDepth", true, true, false );
	const auto [bleedNoisyDepth, scoreNoisyDepth] = measureEdgeCase( "Noisy1spp_DepthEdge", false, false, true );

	std::printf( "[PASS] Suite 2 (4x A-Trous 10x-Jump Edge Preservation): Depth+Mesh=%.4f%% (score=%.4f), "
				 "DepthOnly=%.4f%% (score=%.4f), Normal90=%.4f%% (score=%.4f), "
				 "NoisyDepth=%.3f%% (score=%.4f) — all strictly < 2%% bleed.\n",
				 bleedDepthMesh, double( scoreDepthMesh ), bleedDepthOnly, double( scoreDepthOnly ), bleedNormalOnly,
				 double( scoreNormalOnly ), bleedNoisyDepth, double( scoreNoisyDepth ) );
}

// ============================================================================
// Suite 3: Specular Hit-Distance Virtual Motion Vectors & Disocclusion Proof
// ============================================================================
void runSuite3VirtualMotionAndDisocclusion( const Suite0Artifacts& env ) {
	constexpr uint32_t kW = 64u;
	constexpr uint32_t kH = 64u;
	constexpr size_t kN = size_t( kW ) * size_t( kH );

	// 3A. Exact Planar Mirror Parallax Virtual Motion Vector Proof.
	// Flat mirror at z = 0 reflecting a crisp emissive ceiling stripe at z = +6.0 m while camera translates in +X!
	const float fovYRad = 36.0f * ( 3.14159265f / 180.0f );
	const float aspect = 1.0f;
	const float nearM = 0.1f;
	const float farM = 200.0f;
	const float fy = 1.0f / std::tan( 0.5f * fovYRad );
	const float fx = fy / aspect;
	const float ceilingZ = 6.0f;

	auto buildMirrorFrame = [&]( uint32_t frameIdx, bool noisy, TestRng& rng,
								 std::vector<DenoiserGBufferSample>& gbuf,
								 std::vector<DenoiserSignalSample>& signal,
								 std::vector<DenoiserSignalSample>& gt, DenoiserCameraFrame& camOut ) {
		const float prevX = ( frameIdx > 0u ) ? ( 0.25f * float( frameIdx - 1u ) ) : 0.0f;
		const float currX = 0.25f * float( frameIdx );
		const DenoiserF3 prevEye = simd_make_float3( prevX, -4.0f, 3.5f );
		const DenoiserF3 currEye = simd_make_float3( currX, -4.0f, 3.5f );
		const DenoiserF3 prevTgt = simd_make_float3( prevX, 0.0f, 0.0f );
		const DenoiserF3 currTgt = simd_make_float3( currX, 0.0f, 0.0f );
		const DenoiserF3 worldUp = simd_make_float3( 0.0f, 0.0f, 1.0f );

		const DenoiserF4x4 prevVp = makeDenoiserPerspectiveLookAt( prevEye, prevTgt, worldUp, fovYRad, aspect, nearM, farM );
		const DenoiserF4x4 currVp = makeDenoiserPerspectiveLookAt( currEye, currTgt, worldUp, fovYRad, aspect, nearM, farM );

		camOut.prevViewProj = prevVp;
		camOut.currInvViewProj = denoiserSafeInverse4x4( currVp );
		camOut.cameraPos = currEye;
		camOut.prevCameraPos = prevEye;

		const DenoiserF3 fwd = denoiserSafeNormalize3( currTgt - currEye );
		const DenoiserF3 right = denoiserSafeNormalize3( simd_cross( fwd, worldUp ) );
		const DenoiserF3 up = simd_cross( right, fwd );

		for ( uint32_t y = 0u; y < kH; ++y ) {
			for ( uint32_t x = 0u; x < kW; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const float u = ( float( x ) + 0.5f ) / float( kW );
				const float v = ( float( y ) + 0.5f ) / float( kH );
				const float ndcX = u * 2.0f - 1.0f;
				const float ndcY = 1.0f - v * 2.0f;
				const DenoiserF3 rayDir =
					denoiserSafeNormalize3( fwd + right * ( ndcX / fx ) + up * ( ndcY / fy ) );

				// Intersect mirror plane z = 0.
				const float tMirror = -currEye.z / rayDir.z;
				const DenoiserF3 P = currEye + rayDir * tMirror;
				const float linearDepth = denoiserDot3( P - currEye, fwd );

				// Reflect ray across N = (0,0,1) -> intersect overhead plane z = ceilingZ.
				const DenoiserF3 reflDir = simd_make_float3( rayDir.x, rayDir.y, -rayDir.z );
				const float hitDist = ceilingZ / reflDir.z;
				const DenoiserF3 pHit = P + reflDir * hitDist;

				// High-contrast periodic overhead emissive stripes (0.83 m period) across the mirror.
				const int32_t stripeIdx = static_cast<int32_t>( std::floor( pHit.x * 1.2f ) );
				const bool inStripe = ( ( stripeIdx & 1 ) == 0 );
				const DenoiserF3 specGt =
					inStripe ? simd_make_float3( 8.0f, 6.0f, 4.0f ) : simd_make_float3( 0.25f, 0.30f, 0.40f );
				const DenoiserF3 diffGt = simd_make_float3( 0.08f, 0.08f, 0.10f );

				DenoiserF2 prevSurfUv = simd_make_float2( u, v );
				(void)denoiserProjectWorldToUv( prevVp, P, prevSurfUv );

				gbuf[i].worldPosLinearDepth = simd_make_float4( P, linearDepth );
				gbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.02f );
				gbuf[i].motionVecXY = denoiserMakeSurfaceMotionUv( simd_make_float2( u, v ), prevSurfUv );
				gbuf[i].hitDistanceM = hitDist;
				gbuf[i].meshId = 10u;

				gt[i].diffuseRgbHitDist = simd_make_float4( diffGt, 1.0f );
				gt[i].specularRgbHitDist = simd_make_float4( specGt, hitDist );

				if ( noisy ) {
					const float js = 0.55f + 0.90f * rng.nextFloat();
					signal[i].diffuseRgbHitDist = simd_make_float4( diffGt, 1.0f );
					signal[i].specularRgbHitDist = simd_make_float4( specGt * js, hitDist );
				} else {
					signal[i] = gt[i];
				}
			}
		}
	};

	// Analytic verification of ReBLUR virtual motion accuracy vs naive surface motion + roughness^2 blend.
	float maxVirtualMvErrUv = 0.0f;
	float meanSurfParallaxErrUv = 0.0f;
	{
		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> gt( kN );
		DenoiserCameraFrame cam{};
		TestRng dummyRng{};
		buildMirrorFrame( 2u, false, dummyRng, gbuf, sig, gt, cam );

		const DenoiserUniforms u = makeDenoiserUniforms( env.cfg, kW, kH, cam, 2u, true, 1u, 0u );
		uint32_t tested = 0u;
		for ( uint32_t y = 16u; y < 48u; ++y ) {
			for ( uint32_t x = 16u; x < 48u; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const DenoiserF2 currUv =
					simd_make_float2( ( float( x ) + 0.5f ) / float( kW ), ( float( y ) + 0.5f ) / float( kH ) );
				const DenoiserF3 P = denoiserXyz( gbuf[i].worldPosLinearDepth );
				const DenoiserF3 rayDir = denoiserSafeNormalize3( P - cam.cameraPos );
				const DenoiserF3 reflDir = simd_make_float3( rayDir.x, rayDir.y, -rayDir.z );
				const DenoiserF3 pHit = P + reflDir * gbuf[i].hitDistanceM;
				// Exact mirror virtual image of pHit across z = 0:
				const DenoiserF3 exactVirt = simd_make_float3( pHit.x, pHit.y, -pHit.z );
				DenoiserF2 exactPrevUv = currUv;
				need( denoiserProjectWorldToUv( cam.prevViewProj, exactVirt, exactPrevUv ), "Exact virtual proj failed" );

				bool usedVirt0 = false;
				const DenoiserF2 mvR0 = denoiserComputeSpecularMotionUv( currUv, gbuf[i].motionVecXY, P, 0.0f,
																		 gbuf[i].hitDistanceM, u, usedVirt0 );
				bool usedVirtHalf = false;
				const DenoiserF2 mvRHalf = denoiserComputeSpecularMotionUv( currUv, gbuf[i].motionVecXY, P, 0.5f,
																			gbuf[i].hitDistanceM, u, usedVirtHalf );
				bool usedVirt1 = false;
				const DenoiserF2 mvR1 = denoiserComputeSpecularMotionUv( currUv, gbuf[i].motionVecXY, P, 1.0f,
																		 gbuf[i].hitDistanceM, u, usedVirt1 );
				need( usedVirt0 && usedVirtHalf && usedVirt1, "Virtual MV should activate on mirror hits" );

				// Verify exact lerp(virtualMV, surfaceMV, roughness^2) identity at r = 0, 0.5, 1.0!
				const DenoiserF2 expectedHalf = denoiserMix2( mvR0, gbuf[i].motionVecXY, 0.25f );
				need( std::fabs( mvRHalf.x - expectedHalf.x ) < 1e-6f &&
						  std::fabs( mvRHalf.y - expectedHalf.y ) < 1e-6f,
					  "Specular MV must blend by exact roughness^2" );
				need( std::fabs( mvR1.x - gbuf[i].motionVecXY.x ) < 1e-6f &&
						  std::fabs( mvR1.y - gbuf[i].motionVecXY.y ) < 1e-6f,
					  "At roughness=1.0, specular MV must match surface MV" );

				const DenoiserF2 reprojVirtUv = simd_make_float2( currUv.x + mvR0.x, currUv.y + mvR0.y );
				const DenoiserF2 reprojSurfUv =
					simd_make_float2( currUv.x + gbuf[i].motionVecXY.x, currUv.y + gbuf[i].motionVecXY.y );
				const float vErr = std::hypot( reprojVirtUv.x - exactPrevUv.x, reprojVirtUv.y - exactPrevUv.y );
				const float sErr = std::hypot( reprojSurfUv.x - exactPrevUv.x, reprojSurfUv.y - exactPrevUv.y );
				maxVirtualMvErrUv = std::max( maxVirtualMvErrUv, vErr );
				meanSurfParallaxErrUv += sErr;
				++tested;
			}
		}
		meanSurfParallaxErrUv /= float( tested );
		need( maxVirtualMvErrUv < 1.0e-4f,
			  "Virtual MV reprojection error must be < 1e-4 UV (got " + std::to_string( maxVirtualMvErrUv ) + ")" );
		need( meanSurfParallaxErrUv > 0.02f,
			  "Surface MV must exhibit real parallax error (> 0.02 UV) for a non-trivial mirror proof" );
	}

	// Compare 6-frame moving-camera mirror denoising WITH vs WITHOUT Hit-Distance Virtual Motion Vectors!
	auto evalMirrorSequence = [&]( bool enableVirtualMv ) {
		SpatiotemporalDenoiserConfig c = env.cfg;
		c.enableVirtualMotionVectors = enableVirtualMv;
		c.enableAtrousSpatialFilter = false; // Isolate temporal specular reprojection sharpness!
		c.enableNeuralRayReconstruction = false;
		SpatiotemporalDenoiserEngine eng;
		need( eng.initialize( c, kW, kH ), "Suite 3A mirror engine init failed" );

		TestRng rng{ 0x5EC01A11u };
		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> gt( kN );
		std::vector<DenoiserSignalSample> out( kN );
		DenoiserCameraFrame cam{};

		for ( uint32_t f = 0u; f < 6u; ++f ) {
			buildMirrorFrame( f, true, rng, gbuf, sig, gt, cam );
			need( eng.denoiseFrame( gbuf, sig, cam, out ), "Suite 3A mirror frame failed" );
		}

		// Measure interior specular RMSE (excluding screen border where prevUv leaves viewport).
		double sqErr = 0.0;
		uint64_t comps = 0u;
		for ( uint32_t y = 8u; y < kH - 8u; ++y ) {
			for ( uint32_t x = 12u; x < kW - 12u; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const double dx = double( out[i].specularRgbHitDist.x ) - double( gt[i].specularRgbHitDist.x );
				const double dy = double( out[i].specularRgbHitDist.y ) - double( gt[i].specularRgbHitDist.y );
				const double dz = double( out[i].specularRgbHitDist.z ) - double( gt[i].specularRgbHitDist.z );
				sqErr += dx * dx + dy * dy + dz * dz;
				comps += 3u;
			}
		}
		return std::sqrt( sqErr / double( comps ) );
	};

	const double rmseVirtualOn = evalMirrorSequence( true );
	const double rmseVirtualOff = evalMirrorSequence( false );
	need( rmseVirtualOn < rmseVirtualOff * 0.75,
		  "Hit-distance virtual MVs must substantially reduce specular smearing RMSE (on=" +
			  std::to_string( rmseVirtualOn ) + " vs off=" + std::to_string( rmseVirtualOff ) + ")" );

	// 3B. Moving Reflected Object + YCoCg Variance History Clamp Anti-Ghosting Proof.
	// Use a geometrically consistent static perspective camera so virtual MVs reproject onto
	// the exact same pixel on the static planar reflector, building genuine 8-frame specular history!
	double vacatedMeanLuma = 0.0;
	{
		SpatiotemporalDenoiserEngine eng;
		need( eng.initialize( env.cfg, kW, kH ), "Suite 3B init failed" );
		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> out( kN );

		const DenoiserF3 eye3B = simd_make_float3( 0.0f, 0.0f, 5.0f );
		const DenoiserF3 target3B = simd_make_float3( 0.0f, 0.0f, 0.0f );
		const DenoiserF3 up3B = simd_make_float3( 0.0f, 1.0f, 0.0f );
		const float fovY3B = 60.0f * ( 3.1415926535f / 180.0f );
		const float tanHalf3B = std::tan( 0.5f * fovY3B );
		const DenoiserF4x4 vp3B = makeDenoiserPerspectiveLookAt( eye3B, target3B, up3B, fovY3B, 1.0f, 0.1f, 100.0f );
		DenoiserCameraFrame cam{};
		cam.cameraPos = eye3B;
		cam.prevCameraPos = eye3B;
		cam.prevViewProj = vp3B;
		cam.currInvViewProj = denoiserSafeInverse4x4( vp3B );

		for ( uint32_t y = 0u; y < kH; ++y ) {
			for ( uint32_t x = 0u; x < kW; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const float ndcX = ( float( x ) + 0.5f ) / float( kW ) * 2.0f - 1.0f;
				const float ndcY = 1.0f - ( float( y ) + 0.5f ) / float( kH ) * 2.0f;
				const float zLin = 5.0f;
				const DenoiserF3 P =
					simd_make_float3( ndcX * tanHalf3B * zLin, ndcY * tanHalf3B * zLin, eye3B.z - zLin );
				gbuf[i].worldPosLinearDepth = simd_make_float4( P, zLin );
				gbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.05f );
				gbuf[i].motionVecXY = simd_make_float2( 0.0f, 0.0f );
				gbuf[i].hitDistanceM = 5.0f;
				gbuf[i].meshId = 10u;
			}
		}
		for ( uint32_t f = 0u; f < 9u; ++f ) {
			const uint32_t boxX0 = ( f < 8u ) ? 12u : 38u;
			const uint32_t boxX1 = boxX0 + 16u;
			for ( uint32_t y = 0u; y < kH; ++y ) {
				for ( uint32_t x = 0u; x < kW; ++x ) {
					const size_t i = size_t( y ) * kW + x;
					const bool bright = ( x >= boxX0 && x < boxX1 && y >= 20u && y < 44u );
					const float sv = bright ? 9.0f : 0.15f;
					sig[i].diffuseRgbHitDist = simd_make_float4( 0.2f, 0.2f, 0.2f, 2.0f );
					sig[i].specularRgbHitDist = simd_make_float4( sv, sv, sv, 5.0f );
				}
			}
			need( eng.denoiseFrame( gbuf, sig, cam, out ), "Suite 3B frame failed" );
		}
		// Inspect the interior of the vacated region x in [15, 25), y in [23, 41) immediately on frame 8!
		uint32_t cnt = 0u;
		for ( uint32_t y = 23u; y < 41u; ++y ) {
			for ( uint32_t x = 15u; x < 25u; ++x ) {
				vacatedMeanLuma += double( denoiserLuminance( denoiserXyz( out[size_t( y ) * kW + x].specularRgbHitDist ) ) );
				++cnt;
			}
		}
		vacatedMeanLuma /= double( cnt );
		need( vacatedMeanLuma < 0.5,
			  "YCoCg variance clamp must prevent moving-reflection ghosting (vacatedMeanLuma=" +
				  std::to_string( vacatedMeanLuma ) + ")" );
	}

	// 3C. Sudden Geometric Disocclusion History Reset Proof (CPU + Live Metal GPU).
	// Use a real static perspective camera so worldPos lies on each pixel's exact view ray,
	// allowing virtual specular MVs to project cleanly onto currUv and accumulate 10 full frames.
	uint32_t disoccDetectedGpu = 0u;
	float maxRedGhostOnOccluder = 0.0f;
	{
		SpatiotemporalDenoiserEngine cpuEng;
		SpatiotemporalDenoiserGpuEngine gpuEng;
		std::string errMsg;
		need( cpuEng.initialize( env.cfg, kW, kH ), "Suite 3C CPU init failed" );
		need( gpuEng.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 3C GPU init failed: " + errMsg );

		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> cpuOut( kN );

		const DenoiserF3 eye3C = simd_make_float3( 0.0f, 0.0f, 10.0f );
		const DenoiserF3 target3C = simd_make_float3( 0.0f, 0.0f, 0.0f );
		const DenoiserF3 up3C = simd_make_float3( 0.0f, 1.0f, 0.0f );
		const float fovY3C = 60.0f * ( 3.1415926535f / 180.0f );
		const float tanHalf3C = std::tan( 0.5f * fovY3C );
		const DenoiserF4x4 vp3C = makeDenoiserPerspectiveLookAt( eye3C, target3C, up3C, fovY3C, 1.0f, 0.1f, 100.0f );
		DenoiserCameraFrame cam{};
		cam.cameraPos = eye3C;
		cam.prevCameraPos = eye3C;
		cam.prevViewProj = vp3C;
		cam.currInvViewProj = denoiserSafeInverse4x4( vp3C );

		for ( uint32_t f = 0u; f < 11u; ++f ) {
			const bool insertOccluder = ( f == 10u );
			for ( uint32_t y = 0u; y < kH; ++y ) {
				for ( uint32_t x = 0u; x < kW; ++x ) {
					const size_t i = size_t( y ) * kW + x;
					const float ndcX = ( float( x ) + 0.5f ) / float( kW ) * 2.0f - 1.0f;
					const float ndcY = 1.0f - ( float( y ) + 0.5f ) / float( kH ) * 2.0f;
					const bool inOcc = insertOccluder && ( x >= 20u && x < 44u && y >= 20u && y < 44u );
					if ( inOcc ) {
						const float zLin = 2.0f;
						const DenoiserF3 P =
							simd_make_float3( ndcX * tanHalf3C * zLin, ndcY * tanHalf3C * zLin, eye3C.z - zLin );
						gbuf[i].worldPosLinearDepth = simd_make_float4( P, zLin );
						gbuf[i].normalRoughness = simd_make_float4( 0.0f, -0.5f, 0.8660254f, 0.4f );
						gbuf[i].meshId = 77u;
						sig[i].diffuseRgbHitDist = simd_make_float4( 0.10f, 0.90f, 0.20f, 1.5f );
						sig[i].specularRgbHitDist = simd_make_float4( 0.05f, 0.20f, 0.05f, 1.5f );
					} else {
						const float zLin = 10.0f;
						const DenoiserF3 P =
							simd_make_float3( ndcX * tanHalf3C * zLin, ndcY * tanHalf3C * zLin, eye3C.z - zLin );
						gbuf[i].worldPosLinearDepth = simd_make_float4( P, zLin );
						gbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.3f );
						gbuf[i].meshId = 1u;
						sig[i].diffuseRgbHitDist = simd_make_float4( 8.00f, 0.20f, 0.20f, 4.0f );
						sig[i].specularRgbHitDist = simd_make_float4( 4.00f, 0.10f, 0.10f, 4.0f );
					}
					gbuf[i].motionVecXY = simd_make_float2( 0.0f, 0.0f );
					gbuf[i].hitDistanceM = 4.0f;
				}
			}
			need( cpuEng.denoiseFrame( gbuf, sig, cam, cpuOut ), "Suite 3C CPU frame failed" );
			(void)runGpuFrameAndTimeMs( env.queue, gpuEng, gbuf, sig, cam );

			if ( f == 9u ) {
				const auto hist9 = gpuEng.currentHistorySpan();
				const float lenD = denoiserHistoryLenFromQ4( hist9[32u * kW + 32u].historyLengthDiffuseQ4 );
				const float lenS = denoiserHistoryLenFromQ4( hist9[32u * kW + 32u].historyLengthSpecQ4 );
				need( lenD >= 9.5f && lenS >= 9.5f, "Background history should accumulate to 10 frames before occluder" );
			}
		}

		const auto gpuHist = gpuEng.currentHistorySpan();
		const auto gpuOut = gpuEng.outputSpan();
		const DenoiserPassCounters gpuCtr = gpuEng.readCounters();
		disoccDetectedGpu = gpuCtr.disocclusionCount;
		need( disoccDetectedGpu >= 24u * 24u,
			  "Disocclusion count must cover entire 24x24 occluder (got " + std::to_string( disoccDetectedGpu ) + ")" );

		for ( uint32_t y = 20u; y < 44u; ++y ) {
			for ( uint32_t x = 20u; x < 44u; ++x ) {
				const size_t i = size_t( y ) * kW + x;
				const float lenD = denoiserHistoryLenFromQ4( gpuHist[i].historyLengthDiffuseQ4 );
				const float lenS = denoiserHistoryLenFromQ4( gpuHist[i].historyLengthSpecQ4 );
				need( std::fabs( lenD - 1.0f ) < 1e-4f && std::fabs( lenS - 1.0f ) < 1e-4f,
					  "Disoccluded occluder pixel must cleanly reset history length to 1.0" );
				need( ( gpuHist[i].flags & kDenoiserHistoryDisoccluded ) != 0u,
					  "Disoccluded pixel must set kDenoiserHistoryDisoccluded flag" );
				maxRedGhostOnOccluder = std::max( maxRedGhostOnOccluder, gpuOut[i].diffuseRgbHitDist.x );
			}
		}
		need( maxRedGhostOnOccluder < 0.15f,
			  "Occluded red background must NOT ghost onto green occluder (maxRed=" +
				  std::to_string( maxRedGhostOnOccluder ) + ")" );
	}

	// 3D. Regression: Camera advancing 1m toward a static wall (linear depth 10.0m -> 9.0m,
	//     raw relative diff 0.111 > disocclusion_depth_rel=0.08) MUST preserve temporal history!
	{
		SpatiotemporalDenoiserEngine cpuAdv;
		SpatiotemporalDenoiserGpuEngine gpuAdv;
		std::string errMsg;
		need( cpuAdv.initialize( env.cfg, kW, kH ), "Suite 3D CPU init failed" );
		need( gpuAdv.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 3D GPU init failed: " + errMsg );

		const float fovY = 60.0f * ( 3.1415926535f / 180.0f );
		const float tanHalf = std::tan( 0.5f * fovY );
		const DenoiserF3 eye0 = simd_make_float3( 0.0f, 0.0f, 10.0f );
		const DenoiserF3 eye1 = simd_make_float3( 0.0f, 0.0f, 9.0f );
		const DenoiserF3 target = simd_make_float3( 0.0f, 0.0f, 0.0f );
		const DenoiserF3 up = simd_make_float3( 0.0f, 1.0f, 0.0f );
		const DenoiserF4x4 vp0 = makeDenoiserPerspectiveLookAt( eye0, target, up, fovY, 1.0f, 0.1f, 100.0f );
		const DenoiserF4x4 vp1 = makeDenoiserPerspectiveLookAt( eye1, target, up, fovY, 1.0f, 0.1f, 100.0f );

		auto buildWallFrame = [&]( DenoiserF3 eye, DenoiserF4x4 prevVp, std::vector<DenoiserGBufferSample>& g,
								   std::vector<DenoiserSignalSample>& s ) {
			const float zLin = eye.z; // Static wall at world Z = 0
			for ( uint32_t y = 0u; y < kH; ++y ) {
				for ( uint32_t x = 0u; x < kW; ++x ) {
					const size_t i = size_t( y ) * kW + x;
					const DenoiserF2 currUv = simd_make_float2( ( float( x ) + 0.5f ) / float( kW ),
																( float( y ) + 0.5f ) / float( kH ) );
					const float ndcX = currUv.x * 2.0f - 1.0f;
					const float ndcY = 1.0f - currUv.y * 2.0f;
					const DenoiserF3 P = simd_make_float3( ndcX * tanHalf * zLin, ndcY * tanHalf * zLin, 0.0f );
					DenoiserF2 prevUv = currUv;
					(void)denoiserProjectWorldToUv( prevVp, P, prevUv );
					g[i].worldPosLinearDepth = simd_make_float4( P, zLin );
					g[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.5f );
					g[i].motionVecXY = denoiserMakeSurfaceMotionUv( currUv, prevUv );
					g[i].hitDistanceM = 3.0f;
					g[i].meshId = 1u;
					s[i].diffuseRgbHitDist = simd_make_float4( 0.7f, 0.6f, 0.5f, 3.0f );
					s[i].specularRgbHitDist = simd_make_float4( 0.2f, 0.2f, 0.2f, 3.0f );
				}
			}
		};

		std::vector<DenoiserGBufferSample> g0( kN ), g1( kN );
		std::vector<DenoiserSignalSample> s0( kN ), s1( kN ), outCpu( kN );
		buildWallFrame( eye0, vp0, g0, s0 );
		buildWallFrame( eye1, vp0, g1, s1 );

		DenoiserCameraFrame cam0{ vp0, denoiserSafeInverse4x4( vp0 ), eye0, eye0 };
		DenoiserCameraFrame cam1{ vp0, denoiserSafeInverse4x4( vp1 ), eye1, eye0 };
		need( cpuAdv.denoiseFrame( g0, s0, cam0, outCpu ), "Suite 3D CPU f0 failed" );
		(void)runGpuFrameAndTimeMs( env.queue, gpuAdv, g0, s0, cam0 );
		need( cpuAdv.denoiseFrame( g1, s1, cam1, outCpu ), "Suite 3D CPU f1 failed" );
		(void)runGpuFrameAndTimeMs( env.queue, gpuAdv, g1, s1, cam1 );

		const auto histCpu = cpuAdv.currentHistory();
		const auto histGpu = gpuAdv.currentHistorySpan();
		const size_t mid = 32u * kW + 32u;
		const float lenDCpu = denoiserHistoryLenFromQ4( histCpu[mid].historyLengthDiffuseQ4 );
		const float lenDGpu = denoiserHistoryLenFromQ4( histGpu[mid].historyLengthDiffuseQ4 );
		need( lenDCpu >= 1.9f && lenDGpu >= 1.9f,
			  "Advancing camera 1m toward static wall must preserve temporal history (cpu=" +
				  std::to_string( lenDCpu ) + ", gpu=" + std::to_string( lenDGpu ) + ")" );
	}

	std::printf( "[PASS] Suite 3 (Virtual MV + Disocclusion): virtualMvErr=%.2e UV (vs surfaceParallax=%.4f UV), "
				 "mirrorRMSE=%.4f (virtualMV ON) vs %.4f (OFF), vacatedGhostLuma=%.3f, "
				 "disoccluded=%u px, maxRedGhost=%.4f.\n",
				 double( maxVirtualMvErrUv ), double( meanSurfParallaxErrUv ), rmseVirtualOn, rmseVirtualOff,
				 vacatedMeanLuma, disoccDetectedGpu, double( maxRedGhostOnOccluder ) );
}

// ============================================================================
// Suite 4: Live Metal 3.1 GPU Parity (< 1e-4), Adversarial NaN/Inf Fuzz,
//          0 Steady-State Allocations & Default-Res GPU Timing
// ============================================================================
void runSuite4GpuParityFuzzAndZeroAlloc( const Suite0Artifacts& env ) {
	constexpr uint32_t kW = 64u;
	constexpr uint32_t kH = 64u;
	constexpr size_t kN = size_t( kW ) * size_t( kH );

	// 4A. Full multi-stage heterogeneous CPU <-> Live Metal 3.1 GPU parity proof (maxErr < 1e-4).
	float maxDiffParityErr = 0.0f;
	float maxSpecParityErr = 0.0f;
	float maxHistParityErr = 0.0f;
	{
		SpatiotemporalDenoiserEngine cpuEng;
		SpatiotemporalDenoiserGpuEngine gpuEng;
		std::string errMsg;
		need( cpuEng.initialize( env.cfg, kW, kH ), "Suite 4A CPU init failed" );
		need( gpuEng.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 4A GPU init failed: " + errMsg );

		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> cpuOut( kN );
		TestRng rng{ 0x4A9A717Au };

		DenoiserPassCounters cpuCtr{};
		DenoiserPassCounters gpuCtr{};

		for ( uint32_t f = 0u; f < 5u; ++f ) {
			const DenoiserF3 prevEye = simd_make_float3( 0.15f * float( f > 0u ? f - 1u : 0u ), -4.0f, 3.0f );
			const DenoiserF3 currEye = simd_make_float3( 0.15f * float( f ), -4.0f, 3.0f );
			DenoiserCameraFrame cam{};
			cam.cameraPos = currEye;
			cam.prevCameraPos = prevEye;
			cam.prevViewProj = makeDenoiserPerspectiveLookAt( prevEye, simd_make_float3( prevEye.x, 0.0f, 0.0f ),
															  simd_make_float3( 0.0f, 0.0f, 1.0f ), 0.7f, 1.0f, 0.1f, 100.0f );
			const DenoiserF4x4 currVp =
				makeDenoiserPerspectiveLookAt( currEye, simd_make_float3( currEye.x, 0.0f, 0.0f ),
											   simd_make_float3( 0.0f, 0.0f, 1.0f ), 0.7f, 1.0f, 0.1f, 100.0f );
			cam.currInvViewProj = denoiserSafeInverse4x4( currVp );

			for ( uint32_t y = 0u; y < kH; ++y ) {
				for ( uint32_t x = 0u; x < kW; ++x ) {
					const size_t i = size_t( y ) * kW + x;
					const bool disocc = ( f == 4u && x >= 24u && x < 40u && y >= 24u && y < 40u );
					const bool leftSide = ( x < 32u );
					const float depth = disocc ? 1.8f : ( leftSide ? 3.0f : 9.0f );
					const DenoiserF3 P = simd_make_float3( ( float( x ) - 32.0f ) * 0.08f, ( float( y ) - 32.0f ) * 0.08f,
														   disocc ? 0.5f : 0.0f );
					const DenoiserF2 currUv =
						simd_make_float2( ( float( x ) + 0.5f ) / float( kW ), ( float( y ) + 0.5f ) / float( kH ) );
					DenoiserF2 prevUv = currUv;
					(void)denoiserProjectWorldToUv( cam.prevViewProj, P, prevUv );

					gbuf[i].worldPosLinearDepth = simd_make_float4( P, depth );
					gbuf[i].normalRoughness =
						disocc ? simd_make_float4( 0.0f, -0.6f, 0.8f, 0.35f )
							   : simd_make_float4( 0.0f, 0.0f, 1.0f, leftSide ? 0.10f : 0.55f );
					gbuf[i].motionVecXY = denoiserMakeSurfaceMotionUv( currUv, prevUv );
					gbuf[i].hitDistanceM = leftSide ? 6.0f : 2.5f;
					gbuf[i].meshId = disocc ? 55u : ( leftSide ? 1u : 2u );

					const float baseD = disocc ? 0.3f : ( leftSide ? 3.5f : 0.8f );
					const float baseS = disocc ? 0.2f : ( leftSide ? 2.5f : 0.5f );
					float dR = baseD * ( 0.4f + 1.2f * rng.nextFloat() );
					float dG = baseD * ( 0.4f + 1.2f * rng.nextFloat() );
					float dB = baseD * ( 0.4f + 1.2f * rng.nextFloat() );
					float sR = baseS * ( 0.4f + 1.2f * rng.nextFloat() );
					float sG = baseS * ( 0.4f + 1.2f * rng.nextFloat() );
					float sB = baseS * ( 0.4f + 1.2f * rng.nextFloat() );
					if ( rng.nextFloat() < 0.01f ) {
						dR *= 1000.0f;
						sG *= 1000.0f;
					}
					sig[i].diffuseRgbHitDist = simd_make_float4( dR, dG, dB, 2.5f );
					sig[i].specularRgbHitDist = simd_make_float4( sR, sG, sB, gbuf[i].hitDistanceM );
				}
			}

			need( cpuEng.denoiseFrame( gbuf, sig, cam, cpuOut, &cpuCtr ), "Suite 4A CPU frame failed" );
			(void)runGpuFrameAndTimeMs( env.queue, gpuEng, gbuf, sig, cam );
			gpuCtr = gpuEng.readCounters();
		}

		const auto gpuOut = gpuEng.outputSpan();
		const auto cpuHist = cpuEng.currentHistory();
		const auto gpuHist = gpuEng.currentHistorySpan();
		for ( size_t i = 0u; i < kN; ++i ) {
			need( isFiniteSignal( cpuOut[i] ) && isFiniteSignal( gpuOut[i] ), "Suite 4A output NaN/Inf" );
			need( isFiniteHistory( cpuHist[i] ) && isFiniteHistory( gpuHist[i] ), "Suite 4A history NaN/Inf" );

			maxDiffParityErr = std::max(
				maxDiffParityErr,
				std::max( { std::fabs( cpuOut[i].diffuseRgbHitDist.x - gpuOut[i].diffuseRgbHitDist.x ),
							std::fabs( cpuOut[i].diffuseRgbHitDist.y - gpuOut[i].diffuseRgbHitDist.y ),
							std::fabs( cpuOut[i].diffuseRgbHitDist.z - gpuOut[i].diffuseRgbHitDist.z ),
							std::fabs( cpuOut[i].diffuseRgbHitDist.w - gpuOut[i].diffuseRgbHitDist.w ) } ) );
			maxSpecParityErr = std::max(
				maxSpecParityErr,
				std::max( { std::fabs( cpuOut[i].specularRgbHitDist.x - gpuOut[i].specularRgbHitDist.x ),
							std::fabs( cpuOut[i].specularRgbHitDist.y - gpuOut[i].specularRgbHitDist.y ),
							std::fabs( cpuOut[i].specularRgbHitDist.z - gpuOut[i].specularRgbHitDist.z ),
							std::fabs( cpuOut[i].specularRgbHitDist.w - gpuOut[i].specularRgbHitDist.w ) } ) );
			maxHistParityErr = std::max(
				maxHistParityErr,
				std::max( { std::fabs( cpuHist[i].diffuseAccumMomentMean.x - gpuHist[i].diffuseAccumMomentMean.x ),
							std::fabs( cpuHist[i].specularAccumMomentMean.x - gpuHist[i].specularAccumMomentMean.x ) } ) );
		}

		need( maxDiffParityErr < 1.0e-4f && maxSpecParityErr < 1.0e-4f && maxHistParityErr < 1.0e-4f,
			  "CPU <-> GPU parity must stay < 1e-4 (diff=" + std::to_string( maxDiffParityErr ) +
				  ", spec=" + std::to_string( maxSpecParityErr ) + ", hist=" + std::to_string( maxHistParityErr ) + ")" );
		need( cpuCtr.fireflyRejectedCount == gpuCtr.fireflyRejectedCount,
			  "CPU & GPU fireflyRejectedCount mismatch" );
		need( cpuCtr.disocclusionCount == gpuCtr.disocclusionCount, "CPU & GPU disocclusionCount mismatch" );
		need( cpuCtr.nanInfCount == 0u && gpuCtr.nanInfCount == 0u, "Suite 4A must have 0 NaN/Inf inputs/outputs" );
	}

	// 4B. Adversarial NaN / Inf / Zero-Depth / Degenerate-Matrix Fuzz (CPU + Live Metal GPU).
	uint32_t fuzzNanCaughtGpu = 0u;
	{
		SpatiotemporalDenoiserEngine cpuFuzz;
		SpatiotemporalDenoiserGpuEngine gpuFuzz;
		std::string errMsg;
		need( cpuFuzz.initialize( env.cfg, kW, kH ), "Suite 4B CPU init failed" );
		need( gpuFuzz.initialize( env.gpu, env.lib, env.cfg, kW, kH, &errMsg ), "Suite 4B GPU init failed: " + errMsg );

		std::vector<DenoiserGBufferSample> gbuf( kN );
		std::vector<DenoiserSignalSample> sig( kN );
		std::vector<DenoiserSignalSample> cpuOut( kN );
		const float qnan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();

		for ( size_t i = 0u; i < kN; ++i ) {
			gbuf[i].worldPosLinearDepth = simd_make_float4( 0.0f, 0.0f, 0.0f, ( i % 7u == 0u ) ? 0.0f : 4.0f );
			gbuf[i].normalRoughness =
				( i % 11u == 0u ) ? simd_make_float4( 0.0f, 0.0f, 0.0f, qnan ) : simd_make_float4( 0.0f, 0.0f, 1.0f, 0.3f );
			gbuf[i].motionVecXY = ( i % 13u == 0u ) ? simd_make_float2( qnan, inf ) : simd_make_float2( 0.0f, 0.0f );
			gbuf[i].hitDistanceM = ( i % 17u == 0u ) ? inf : 3.0f;
			gbuf[i].meshId = ( i % 7u == 0u ) ? 0u : 1u;

			const float badD = ( i % 5u == 0u ) ? qnan : ( ( i % 9u == 0u ) ? -50.0f : 1.0f );
			const float badS = ( i % 6u == 0u ) ? inf : ( ( i % 10u == 0u ) ? -inf : 0.5f );
			sig[i].diffuseRgbHitDist = simd_make_float4( badD, 0.5f, 0.5f, 2.0f );
			sig[i].specularRgbHitDist = simd_make_float4( badS, 0.5f, 0.5f, 3.0f );
		}

		// Singular zero prevViewProj matrix!
		DenoiserCameraFrame singularCam{};
		std::memset( &singularCam.prevViewProj, 0, sizeof( singularCam.prevViewProj ) );
		std::memset( &singularCam.currInvViewProj, 0, sizeof( singularCam.currInvViewProj ) );

		DenoiserPassCounters cpuCtr{};
		need( cpuFuzz.denoiseFrame( gbuf, sig, singularCam, cpuOut, &cpuCtr ), "Suite 4B CPU fuzz failed" );
		(void)runGpuFrameAndTimeMs( env.queue, gpuFuzz, gbuf, sig, singularCam );
		const DenoiserPassCounters gpuCtr = gpuFuzz.readCounters();
		fuzzNanCaughtGpu = gpuCtr.nanInfCount;

		const auto gpuOut = gpuFuzz.outputSpan();
		const auto cpuHist = cpuFuzz.currentHistory();
		const auto gpuHist = gpuFuzz.currentHistorySpan();
		for ( size_t i = 0u; i < kN; ++i ) {
			need( isFiniteSignal( cpuOut[i] ) && isFiniteSignal( gpuOut[i] ), "Suite 4B fuzz output had NaN/Inf" );
			need( isFiniteHistory( cpuHist[i] ) && isFiniteHistory( gpuHist[i] ), "Suite 4B fuzz history had NaN/Inf" );
			need( gpuOut[i].diffuseRgbHitDist.x >= 0.0f && gpuOut[i].diffuseRgbHitDist.y >= 0.0f &&
					  gpuOut[i].diffuseRgbHitDist.z >= 0.0f && gpuOut[i].specularRgbHitDist.x >= 0.0f &&
					  gpuOut[i].specularRgbHitDist.y >= 0.0f && gpuOut[i].specularRgbHitDist.z >= 0.0f,
				  "Suite 4B fuzz output must be strictly non-negative" );
		}
		need( cpuCtr.nanInfCount > 0u && gpuCtr.nanInfCount == cpuCtr.nanInfCount,
			  "Adversarial NaN/Inf detector must catch and match injected non-finite inputs" );
	}

	// 4C & 4D. Zero steady-state allocations (CPU + GPU) + Default-Resolution (256x144) Live GPU Timing!
	uint64_t steadyCpuAllocs = 0u;
	uint64_t steadyGpuBufAllocs = 0u;
	uint64_t steadyUploadCppAllocs = 0u;
	double medianGpuMs = 0.0;
	{
		const uint32_t defW = env.cfg.defaultWidth;
		const uint32_t defH = env.cfg.defaultHeight;
		const size_t defN = size_t( defW ) * size_t( defH );

		SpatiotemporalDenoiserEngine cpuSteady;
		SpatiotemporalDenoiserGpuEngine gpuSteady;
		std::string errMsg;
		need( cpuSteady.initialize( env.cfg, kW, kH ), "Suite 4C CPU init failed" );
		need( gpuSteady.initialize( env.gpu, env.lib, env.cfg, defW, defH, &errMsg ),
			  "Suite 4D GPU init failed: " + errMsg );

		std::vector<DenoiserGBufferSample> smallGbuf( kN );
		std::vector<DenoiserSignalSample> smallSig( kN );
		std::vector<DenoiserSignalSample> smallOut( kN );
		for ( size_t i = 0u; i < kN; ++i ) {
			smallGbuf[i].worldPosLinearDepth = simd_make_float4( 0.0f, 0.0f, 0.0f, 5.0f );
			smallGbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.25f );
			smallGbuf[i].hitDistanceM = 3.0f;
			smallGbuf[i].meshId = 1u;
			smallSig[i].diffuseRgbHitDist = simd_make_float4( 0.6f, 0.5f, 0.4f, 2.0f );
			smallSig[i].specularRgbHitDist = simd_make_float4( 0.3f, 0.4f, 0.5f, 3.0f );
		}

		std::vector<DenoiserGBufferSample> defGbuf( defN );
		std::vector<DenoiserSignalSample> defSig( defN );
		for ( size_t i = 0u; i < defN; ++i ) {
			defGbuf[i].worldPosLinearDepth = simd_make_float4( 0.0f, 0.0f, 0.0f, 5.0f );
			defGbuf[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.25f );
			defGbuf[i].hitDistanceM = 3.0f;
			defGbuf[i].meshId = 1u;
			defSig[i].diffuseRgbHitDist = simd_make_float4( 0.65f, 0.55f, 0.45f, 2.0f );
			defSig[i].specularRgbHitDist = simd_make_float4( 0.35f, 0.45f, 0.55f, 3.0f );
		}

		DenoiserCameraFrame cam{};
		// Warmup 1 frame
		need( cpuSteady.denoiseFrame( smallGbuf, smallSig, cam, smallOut ), "Suite 4C warmup failed" );
		(void)runGpuFrameAndTimeMs( env.queue, gpuSteady, defGbuf, defSig, cam );

		// Strict 0 C++ heap allocations over 20 steady-state CPU frames.
		bool allCpuSteadyOk = true;
		gAllocCount = 0u;
		gTrackAllocs = true;
		for ( uint32_t f = 0u; f < 20u; ++f ) {
			allCpuSteadyOk = allCpuSteadyOk && cpuSteady.denoiseFrame( smallGbuf, smallSig, cam, smallOut );
		}
		gTrackAllocs = false;
		steadyCpuAllocs = gAllocCount;
		need( allCpuSteadyOk, "Suite 4C CPU steady frame failed" );
		need( steadyCpuAllocs == 0u,
			  "Expected 0 steady-state CPU heap allocations, observed " + std::to_string( steadyCpuAllocs ) );

		// Strict 0 GPU buffer reallocations + 0 C++ heap allocations during uploadFrame across 10 frames!
		const uint64_t gpuAllocsBefore = gpuSteady.bufferAllocationCount();
		std::array<double, 10> gpuTimesMs{};
		for ( uint32_t f = 0u; f < 10u; ++f ) {
			gAllocCount = 0u;
			gTrackAllocs = true;
			gpuSteady.uploadFrame( defGbuf, defSig );
			gTrackAllocs = false;
			steadyUploadCppAllocs += gAllocCount;

			@autoreleasepool {
				id<MTLCommandBuffer> cmd = [env.queue commandBuffer];
				gpuSteady.encodeFrame( cmd, cam );
				[cmd commit];
				[cmd waitUntilCompleted];
				need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 4D timed GPU frame failed", cmd.error );
				gpuTimesMs[f] = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
			}
		}
		steadyGpuBufAllocs = gpuSteady.bufferAllocationCount() - gpuAllocsBefore;
		need( steadyGpuBufAllocs == 0u && steadyUploadCppAllocs == 0u,
			  "Expected 0 steady-state GPU buffer/upload allocations" );

		std::sort( gpuTimesMs.begin(), gpuTimesMs.end() );
		medianGpuMs = 0.5 * ( gpuTimesMs[4] + gpuTimesMs[5] );

		const auto defOut = gpuSteady.outputSpan();
		for ( size_t i = 0u; i < defN; ++i ) {
			need( isFiniteSignal( defOut[i] ), "Default-res GPU output contained NaN/Inf" );
		}
	}

	// 4E. Regression: Two pending GPU frames encoded BEFORE committing Frame A must NOT share/overwrite
	//     signalInBuf_ or gbufCurrBuf_ offset 0!
	{
		SpatiotemporalDenoiserConfig noNeuralCfg = env.cfg;
		noNeuralCfg.enableNeuralRayReconstruction = false;
		noNeuralCfg.enableAtrousSpatialFilter = false;
		SpatiotemporalDenoiserGpuEngine gpuQueue2;
		std::string errMsg;
		need( gpuQueue2.initialize( env.gpu, env.lib, noNeuralCfg, kW, kH, &errMsg ),
			  "Suite 4E GPU init failed: " + errMsg );

		std::vector<DenoiserGBufferSample> gA( kN );
		std::vector<DenoiserSignalSample> sA( kN );
		std::vector<DenoiserSignalSample> sB( kN );
		for ( size_t i = 0u; i < kN; ++i ) {
			gA[i].worldPosLinearDepth = simd_make_float4( 0.0f, 0.0f, 0.0f, 5.0f );
			gA[i].normalRoughness = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.5f );
			gA[i].motionVecXY = simd_make_float2( 0.0f, 0.0f );
			gA[i].hitDistanceM = 3.0f;
			gA[i].meshId = 1u;
			sA[i].diffuseRgbHitDist = simd_make_float4( 1.0f, 1.0f, 1.0f, 3.0f );
			sA[i].specularRgbHitDist = simd_make_float4( 1.0f, 1.0f, 1.0f, 3.0f );
			sB[i].diffuseRgbHitDist = simd_make_float4( 5.0f, 5.0f, 5.0f, 3.0f );
			sB[i].specularRgbHitDist = simd_make_float4( 5.0f, 5.0f, 5.0f, 3.0f );
		}
		DenoiserCameraFrame cam{};
		// Encode Frame A on cmdA WITHOUT committing yet!
		gpuQueue2.uploadFrame( gA, sA );
		id<MTLCommandBuffer> cmdA = [env.queue commandBuffer];
		gpuQueue2.encodeFrame( cmdA, cam );
		id<MTLBuffer> outBufA = gpuQueue2.outputBuffer();

		// Upload Frame B and encode on cmdB BEFORE committing cmdA!
		gpuQueue2.uploadFrame( gA, sB );
		id<MTLCommandBuffer> cmdB = [env.queue commandBuffer];
		gpuQueue2.encodeFrame( cmdB, cam );

		// Commit cmdA first and verify Frame A saw sA (1.0), NOT sB (5.0)!
		[cmdA commit];
		[cmdA waitUntilCompleted];
		need( cmdA.status == MTLCommandBufferStatusCompleted, "Suite 4E cmdA failed", cmdA.error );
		const auto* outAPtr = static_cast<const DenoiserSignalSample*>( outBufA.contents );
		const float frameADiffR = outAPtr[32u * kW + 32u].diffuseRgbHitDist.x;
		need( std::fabs( frameADiffR - 1.0f ) < 1e-3f,
			  "Pending Frame A signalInBuf_ was overwritten by Frame B before commit! got=" +
				  std::to_string( frameADiffR ) );

		// Commit cmdB and verify it executes cleanly with sB!
		[cmdB commit];
		[cmdB waitUntilCompleted];
		need( cmdB.status == MTLCommandBufferStatusCompleted, "Suite 4E cmdB failed", cmdB.error );
	}

	std::printf( "[PASS] Suite 4 (Live Metal 3.1 GPU Parity, Fuzz & 0-Alloc): maxDiffErr=%.2e, maxSpecErr=%.2e, "
				 "maxHistErr=%.2e (< 1e-4), fuzzSanitized=%u NaN/Inf -> 0 output NaN/Inf, "
				 "steadyAllocs(cpu=%llu, gpuBuf=%llu, upload=%llu), default %ux%u medianGPU=%.3f ms.\n",
				 double( maxDiffParityErr ), double( maxSpecParityErr ), double( maxHistParityErr ), fuzzNanCaughtGpu,
				 static_cast<unsigned long long>( steadyCpuAllocs ),
				 static_cast<unsigned long long>( steadyGpuBufAllocs ),
				 static_cast<unsigned long long>( steadyUploadCppAllocs ), env.cfg.defaultWidth, env.cfg.defaultHeight,
				 medianGpuMs );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const Suite0Artifacts env = runSuite0();
			std::printf( "[INFO] Live Metal GPU: %s\n", env.gpu.name.UTF8String );
			runSuite1NoiseAndFireflies( env );
			runSuite2EdgePreservation( env );
			runSuite3VirtualMotionAndDisocclusion( env );
			runSuite4GpuParityFuzzAndZeroAlloc( env );
			std::printf( "[ALL PASS] SpatiotemporalDenoiserAndRayReconstructionTest: all 5 suites passed cleanly!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
