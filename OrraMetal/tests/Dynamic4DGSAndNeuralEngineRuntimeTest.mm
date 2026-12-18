// Live Apple M5 Max Metal 3.1 + Native MPSGraph Verification Suite for
// Cutting-Edge Pillar 4 (`Dynamic4DGSAndNeuralEngineRuntime`):
//   - OrraMetal/Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.h
//   - OrraMetal/Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.hpp
//   - OrraMetal/Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.metal
//   - OrraMetal/Engine/Config/Render/Neural/dynamic4_dgs_and_neural_engine_runtime_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#if __has_include( <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h> )
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#endif

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <new>
#include <pthread.h>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0u };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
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
using namespace engine::render::neural;

int gFailures = 0;
uint64_t gNonFiniteCount = 0u;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		throw std::runtime_error( "Unable to open file: " + path.string() );
	}
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string src ) {
	const std::string tag = "#pragma once";
	size_t pos = src.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = src.find( '\n', pos );
		src.erase( pos, ( eol == std::string::npos ) ? ( src.size() - pos ) : ( eol - pos + 1u ) );
		pos = src.find( tag );
	}
	return src;
}

void replaceInclude( std::string& body, const std::string& literal, const std::string& replacement ) {
	const size_t pos = body.find( literal );
	if ( pos != std::string::npos ) {
		body.replace( pos, literal.size(), replacement );
	}
}

id<MTLLibrary> compile4DGSLibraryStrict( id<MTLDevice> gpu ) {
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string hdr = stripPragmaOnce(
		readFileBytes( root / "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.h" ) );
	std::string src = stripPragmaOnce(
		readFileBytes( root / "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.metal" ) );

	replaceInclude( src, "#include \"Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.h\"", hdr );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil || err != nil ) {
		std::cerr << "[FAIL] Metal 3.1 strict compile failed: "
				  << ( err ? err.localizedDescription.UTF8String : "nil library" ) << "\n";
		++gFailures;
		return nil;
	}
	return lib;
}

void verifyFinitePixels( std::span<const simd_float4> pixels ) noexcept {
	for ( const simd_float4& p : pixels ) {
		if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) || !std::isfinite( p.w ) ) {
			++gNonFiniteCount;
		}
	}
}

void verifyFiniteSplats( std::span<const EvaluatedSplat2DGpu> splats ) noexcept {
	for ( const EvaluatedSplat2DGpu& s : splats ) {
		if ( !std::isfinite( s.screenPosX ) || !std::isfinite( s.screenPosY ) || !std::isfinite( s.depthZ ) ||
			 !std::isfinite( s.conicCovInvX ) || !std::isfinite( s.conicCovInvY ) ||
			 !std::isfinite( s.conicCovInvZ ) || !std::isfinite( s.radiusPx ) || !std::isfinite( s.colorR ) ||
			 !std::isfinite( s.colorG ) || !std::isfinite( s.colorB ) || !std::isfinite( s.alpha ) ) {
			++gNonFiniteCount;
		}
	}
}

float detPrngUnit( uint32_t& state ) noexcept {
	uint32_t z = ( state += 0x9E3779B9u );
	z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
	z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
	z = z ^ ( z >> 16u );
	return ( static_cast<float>( z >> 8u ) * ( 1.0f / 16777216.0f ) ) * 2.0f - 1.0f;
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Config, Upward Overrides,
//          Strict Negative Controls, Zero-Cost Disabled Path & VRAM Audit
// ============================================================================
void suite0AbiConfigDisabledAndVram( id<MTLDevice> gpu, id<MTLLibrary> lib,
									 Dynamic4DGSAndNeuralEngineConfig& outCfg ) {
	std::cout << "[Suite 0] ABI static_asserts, Mirrored Config, Overrides, Negative Controls & VRAM Audit...\n";

	static_assert( sizeof( DynamicGaussian4DGpu ) == 96 );
	static_assert( sizeof( EvaluatedSplat2DGpu ) == 48 );
	static_assert( sizeof( Dynamic4DGSUniforms ) == 160 );
	static_assert( sizeof( Dynamic4DGSTileMeta ) == 16 );
	static_assert( sizeof( NeuralMlpLayerSpec ) == 32 );
	static_assert( sizeof( NeuralRuntimeTelemetry ) == 32 );
	static_assert( std::is_trivially_copyable_v<DynamicGaussian4DGpu> &&
				   std::is_standard_layout_v<DynamicGaussian4DGpu> );
	static_assert( std::is_trivially_copyable_v<EvaluatedSplat2DGpu> &&
				   std::is_standard_layout_v<EvaluatedSplat2DGpu> );
	static_assert( std::is_trivially_copyable_v<Dynamic4DGSUniforms> &&
				   std::is_standard_layout_v<Dynamic4DGSUniforms> );
	static_assert( std::is_trivially_copyable_v<NeuralMlpLayerSpec> &&
				   std::is_standard_layout_v<NeuralMlpLayerSpec> );
	static_assert( std::is_trivially_copyable_v<NeuralRuntimeTelemetry> &&
				   std::is_standard_layout_v<NeuralRuntimeTelemetry> );

	// Verify canonical Engine JSON config exists and is non-empty on disk.
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string engBytes = readFileBytes(
		root / "Engine/Config/Render/Neural/dynamic4_dgs_and_neural_engine_runtime_config.json" );
	CHECK( !engBytes.empty() );

	// Load via ConfigRegistry (Engine domain only).
	ConfigRegistry reg;
	auto loadedEng = Dynamic4DGSAndNeuralEngineConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( loadedEng ) );
	if ( !loadedEng ) {
		std::cerr << "[FAIL] Engine config load error: " << loadedEng.error().format() << "\n";
		return;
	}

	outCfg = *loadedEng.value();
	CHECK( outCfg.enabled );
	CHECK( outCfg.renderWidth == 256u );
	CHECK( outCfg.renderHeight == 144u );
	CHECK( outCfg.max4DGaussians == 16384u );
	CHECK( outCfg.temporalHexPlaneResolution == 32u );
	CHECK( outCfg.maxActiveSplatsPerTile == 256u );
	CHECK( outCfg.shDegree == 1u );
	CHECK( outCfg.mpsGraphMaxBatchSize == 256u );
	CHECK( outCfg.mpsGraphMaxHiddenDim == 128u );
	CHECK( !outCfg.mpsGraphUseFp16 );
	CHECK_NEAR( outCfg.depthCompositeEpsilon, 1e-4, 1e-7 );

	// Upward overrides: lift every policy cap smoothly via ConfigRegistry hot-reload.
	reg.setEngineOverrideJson(
		kDynamic4DGSConfigModulePath,
		R"({
			"max_4d_gaussians": 65536,
			"temporal_hex_plane_resolution": 64,
			"max_active_splats_per_tile": 512,
			"sh_degree": 2,
			"mps_graph_max_batch_size": 1024,
			"mps_graph_max_hidden_dim": 256,
			"mps_graph_use_fp16": true,
			"depth_composite_epsilon": 0.00025,
			"max_vram_budget_bytes": 33554432
		})" );
	auto upRes = reg.reloadIfModified( kDynamic4DGSEngineConfigKey );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& ov = reg.get<Dynamic4DGSAndNeuralEngineConfig>( kDynamic4DGSEngineConfigKey );
		CHECK( ov.max4DGaussians == 65536u );
		CHECK( ov.temporalHexPlaneResolution == 64u );
		CHECK( ov.maxActiveSplatsPerTile == 512u );
		CHECK( ov.shDegree == 2u );
		CHECK( ov.mpsGraphMaxBatchSize == 1024u );
		CHECK( ov.mpsGraphMaxHiddenDim == 256u );
		CHECK( ov.mpsGraphUseFp16 );
		CHECK_NEAR( ov.depthCompositeEpsilon, 0.00025, 1e-7 );
		CHECK( ov.maxVramBudgetBytes == 33554432u );
	}

	// 7 Strict Negative Controls: every invalid patch MUST fail loudly and keep prior generation intact.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_4dgs_knob": 42})", ConfigErrorCode::UnknownKey },
		{ R"({"max_active_splats_per_tile": 100})", ConfigErrorCode::RangeViolation },
		{ R"({"max_4d_gaussians": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"playback_loop_mode": "reverse_spin"})", ConfigErrorCode::RangeViolation },
		{ R"({"depth_composite_epsilon": -0.01})", ConfigErrorCode::RangeViolation },
		{ R"({"mps_graph_use_fp16": "yes"})", ConfigErrorCode::TypeMismatch },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( kDynamic4DGSConfigModulePath, patch );
		auto bad = reg.reloadIfModified( kDynamic4DGSEngineConfigKey );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		// Previous valid upward-override generation must remain untouched!
		CHECK( reg.get<Dynamic4DGSAndNeuralEngineConfig>( kDynamic4DGSEngineConfigKey ).max4DGaussians == 65536u );
	}

	// Missing required key negative control.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "enabled": true})", "missing_4dgs_keys.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto res = Dynamic4DGSAndNeuralEngineConfig::fromConfig( parsedMissing.value().asObject(),
																 "missing_4dgs_keys.json" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Zero-cost disabled path proof (0 B CPU & 0 B GPU when enabled == false).
	Dynamic4DGSAndNeuralEngineConfig disabledCfg = outCfg;
	disabledCfg.enabled = false;
	Dynamic4DGSAndNeuralEngine disabledHost;
	CHECK( disabledHost.initialize( disabledCfg ) );
	CHECK( !disabledHost.isEnabled() );
	CHECK( disabledHost.cpuAllocatedBytes() == 0u );
	CHECK( disabledHost.telemetry().backendKind == kBackendDisabled );

	Dynamic4DGSGpuEngine disabledGpu;
	std::string errStr;
	CHECK( disabledGpu.initialize( gpu, lib, disabledCfg, &errStr ) );
	CHECK( !disabledGpu.isEnabled() );
	CHECK( disabledGpu.gpuAllocatedBytes() == 0u );
	CHECK( disabledGpu.cpuAllocatedBytes() == 0u );

	MpsGraphNeuralRunner disabledMps;
	CHECK( disabledMps.initialize( gpu, disabledCfg, &errStr ) );
	CHECK( disabledMps.gpuAllocatedBytes() == 0u );
	CHECK( disabledMps.backendKind() == kBackendDisabled );

	// VRAM budget audit (< 16 MiB and >= 10x leaner than 64 MiB volumetric mesh/point cache).
	const Dynamic4DGSVramBreakdown est = estimateDynamic4DGSVramBytes( outCfg );
	CHECK( est.totalBytes() < 16u * 1024u * 1024u );
	CHECK( est.totalBytes() <= outCfg.maxVramBudgetBytes );
	CHECK( est.totalBytes() * 10u <= 64u * 1024u * 1024u );
	std::cout << "  -> Estimated default total VRAM: " << std::fixed << std::setprecision( 2 )
			  << ( double( est.totalBytes() ) / ( 1024.0 * 1024.0 ) )
			  << " MiB (< 16.00 MiB ceiling, >=" << ( ( 64.0 * 1024.0 * 1024.0 ) / double( est.totalBytes() ) )
			  << "x leaner than 64 MiB volumetric cache)\n";
}

// ============================================================================
// Suite 1: 4DGS Temporal Trajectory, Temporal Opacity Envelope, Quaternion
//          Rotation Integration, Hex-Plane Deformation, Scrubbing & Relighting
// ============================================================================
void suite1TemporalKinematicsEnvelopeAndRelighting( const Dynamic4DGSAndNeuralEngineConfig& cfg ) {
	std::cout << "[Suite 1] 4DGS Temporal Trajectory, Opacity Envelope, Quaternion Rotation & Relighting...\n";

	// 1a. Ballistic trajectory mu(t) = mu_0 + v*t + 0.5*a*t^2.
	const simd_float3 mu0 = simd_make_float3( 0.25f, 1.5f, 6.0f );
	const simd_float3 vel = simd_make_float3( 1.2f, -0.5f, 0.4f );
	const simd_float3 acc = simd_make_float3( 0.0f, -9.80665f, 0.0f );
	const DynamicGaussian4DGpu gBallistic = makeDynamicGaussian4D(
		mu0, vel, acc, simd_make_float3( 0.4f, 0.4f, 0.4f ), simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ),
		simd_make_float3( 0.0f, 0.0f, 0.0f ), 1.5f, 0.5f, 0.9f, simd_make_float3( 0.8f, 0.6f, 0.4f ),
		simd_make_float3( 0.0f, 0.0f, 1.0f ) );

	for ( float t : { 0.0f, 0.25f, 0.5f, 1.0f, 1.5f } ) {
		const simd_float3 p = d4gsEvalTemporalPos( gBallistic, t );
		const simd_float3 expected = mu0 + vel * t + 0.5f * acc * ( t * t );
		CHECK_NEAR( p.x, expected.x, 1e-5 );
		CHECK_NEAR( p.y, expected.y, 1e-5 );
		CHECK_NEAR( p.z, expected.z, 1e-5 );
	}

	// 1b. Temporal Gaussian opacity envelope: exact peak at t_c, symmetric decay, 1-sigma check, far cull.
	const float aPeak = d4gsEvalTemporalAlpha( gBallistic, 1.5f );
	CHECK_NEAR( aPeak, 0.9, 1e-6 );
	for ( float delta : { 0.2f, 0.5f, 1.0f } ) {
		const float aLeft = d4gsEvalTemporalAlpha( gBallistic, 1.5f - delta );
		const float aRight = d4gsEvalTemporalAlpha( gBallistic, 1.5f + delta );
		CHECK_NEAR( aLeft, aRight, 1e-6 );
		CHECK( aLeft < aPeak );
	}
	CHECK_NEAR( d4gsEvalTemporalAlpha( gBallistic, 2.0f ), 0.9 * std::exp( -0.5 ), 1e-5 );
	CHECK( d4gsEvalTemporalAlpha( gBallistic, 6.0f ) < 1e-6f );

	// 1c. Quaternion rotation integration q(t) = normalize(q0 + 0.5 * Omega(t) * q0) & rotating EWA ellipse.
	const simd_float4x4 vp = buildLookAtReversedZViewProj(
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 1.0f ),
		simd_make_float3( 0.0f, 1.0f, 0.0f ), 60.0f * ( kD4gsPi / 180.0f ),
		float( cfg.renderWidth ) / float( cfg.renderHeight ), 0.2f, 100.0f );

	const DynamicGaussian4DGpu gSpin = makeDynamicGaussian4D(
		simd_make_float3( 0.0f, 0.0f, 5.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.7f, 0.15f, 0.15f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 1.2f ), 0.0f, 0.0f, 0.95f,
		simd_make_float3( 0.8f, 0.6f, 0.4f ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );

	for ( float t : { 0.0f, 0.3f, 0.75f, 1.5f } ) {
		const simd_float4 qt =
			d4gsIntegrateQuat( simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 1.2f ), t );
		CHECK_NEAR( simd_length( qt ), 1.0, 1e-6 );
	}

	const Dynamic4DGSTileMeta meta = make4DGSTileMeta( cfg, cfg.renderWidth, cfg.renderHeight );
	Dynamic4DGSUniforms uSpin0 = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 1u );
	Dynamic4DGSUniforms uSpin1 = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.6f, 1u );
	const EvaluatedSplat2DGpu sp0 = d4gsEvaluateGaussian4D( gSpin, 0u, uSpin0, meta, nullptr );
	const EvaluatedSplat2DGpu sp1 = d4gsEvaluateGaussian4D( gSpin, 0u, uSpin1, meta, nullptr );
	CHECK( sp0.radiusPx > 0.0f && sp1.radiusPx > 0.0f );
	// At t=0, horizontal major axis -> invCovXX < invCovYY and off-diagonal conicCovInvY ~ 0.
	CHECK( sp0.conicCovInvX < sp0.conicCovInvZ );
	CHECK_NEAR( sp0.conicCovInvY, 0.0, 1e-4 );
	// At t=0.6s, rotation introduces non-zero off-diagonal covariance term!
	CHECK( std::fabs( sp1.conicCovInvY ) > 1e-4f );

	// 1d. Normal-hint relighting under changing sun angles (+Z head-on vs 60 deg vs -Z backlit vs unlit).
	const DynamicGaussian4DGpu gLit = makeDynamicGaussian4D(
		simd_make_float3( 0.0f, 0.0f, 5.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.4f, 0.4f, 0.4f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.9f,
		simd_make_float3( 0.8f, 0.6f, 0.4f ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );

	const simd_float3 sunCol = simd_make_float3( 1.0f, 0.9f, 0.8f );
	const simd_float3 ambCol = simd_make_float3( 0.1f, 0.1f, 0.1f );
	Dynamic4DGSUniforms uHeadOn = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 1u,
														   simd_make_float3( 0.0f, 0.0f, 1.0f ), sunCol, ambCol );
	Dynamic4DGSUniforms uSixty = makeDefault4DGSUniforms(
		cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 1u,
		simd_make_float3( 0.8660254f, 0.0f, 0.5f ), sunCol, ambCol );
	Dynamic4DGSUniforms uBacklit = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 1u,
															simd_make_float3( 0.0f, 0.0f, -1.0f ), sunCol, ambCol );
	Dynamic4DGSUniforms uUnlit = uHeadOn;
	uUnlit.enableRelighting = 0u;

	const EvaluatedSplat2DGpu rHeadOn = d4gsEvaluateGaussian4D( gLit, 0u, uHeadOn, meta, nullptr );
	const EvaluatedSplat2DGpu rSixty = d4gsEvaluateGaussian4D( gLit, 0u, uSixty, meta, nullptr );
	const EvaluatedSplat2DGpu rBacklit = d4gsEvaluateGaussian4D( gLit, 0u, uBacklit, meta, nullptr );
	const EvaluatedSplat2DGpu rUnlit = d4gsEvaluateGaussian4D( gLit, 0u, uUnlit, meta, nullptr );

	CHECK_NEAR( rHeadOn.colorR, 0.8 * ( 0.1 + 1.0 ), 2e-3 );
	CHECK_NEAR( rSixty.colorR, 0.8 * ( 0.1 + 0.5 ), 2e-3 );
	CHECK_NEAR( rBacklit.colorR, 0.8 * 0.1, 2e-3 );
	CHECK_NEAR( rUnlit.colorR, 0.8, 2e-3 );
	CHECK( rHeadOn.colorR > rSixty.colorR && rSixty.colorR > rBacklit.colorR );

	// 1e. 4D Hex-Plane temporal deformation field test.
	Dynamic4DGSAndNeuralEngine host;
	CHECK( host.initialize( cfg ) );
	const size_t hexCount = size_t( kD4gsHexPlaneCount ) * size_t( cfg.temporalHexPlaneResolution ) *
							size_t( cfg.temporalHexPlaneResolution ) * 4u;
	std::vector<float> hexData( hexCount, 0.0f );
	// Fill spatial planes (0..2) with (1, 0, 0, 0) and temporal planes (3..5) with (-0.6, 0, 0, 0).
	// Under RH buildLookAtForwardZ(eye=0, target=+Z, up=+Y), camera right is cross(+Z, +Y) = -X,
	// so dx = -0.6 moves the splat +0.6 along camera-right -> screenPosX shifts strictly right!
	const size_t planeStride =
		size_t( cfg.temporalHexPlaneResolution ) * size_t( cfg.temporalHexPlaneResolution ) * 4u;
	for ( uint32_t p = 0u; p < 3u; ++p ) {
		for ( size_t i = 0u; i < planeStride; i += 4u ) {
			hexData[p * planeStride + i + 0u] = 1.0f;
		}
	}
	for ( uint32_t p = 3u; p < 6u; ++p ) {
		for ( size_t i = 0u; i < planeStride; i += 4u ) {
			hexData[p * planeStride + i + 0u] = -0.6f;
		}
	}
	host.uploadHexPlaneFeatures( hexData );

	DynamicGaussian4DGpu gDeform = gLit;
	gDeform.flags = kGaussianFlagActive | kGaussianFlagHexPlaneDeform;
	const std::array<DynamicGaussian4DGpu, 2> deformPair = { gLit, gDeform };
	CHECK( host.uploadGaussians( deformPair ) == 2u );
	Dynamic4DGSUniforms uDeform =
		makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 1.0f, 2u );
	CHECK( host.evaluate4DGaussiansCpu( uDeform ) );
	auto evalPair = host.evaluatedSplats( 2u );
	// Hex-plane residual -0.6 in world X (+0.6 camera-right) shifts screenPosX strictly right (~+15 px)!
	CHECK( evalPair[1].screenPosX > evalPair[0].screenPosX + 5.0f );

	// 1f. Deterministic playback scrubbing (Clamp, Loop, PingPong).
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( 5.5f, 4.0f, kPlaybackClamp ), 4.0, 1e-6 );
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( -1.0f, 4.0f, kPlaybackClamp ), 0.0, 1e-6 );
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( 5.5f, 4.0f, kPlaybackLoop ), 1.5, 1e-5 );
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( -0.5f, 4.0f, kPlaybackLoop ), 3.5, 1e-5 );
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( 5.0f, 4.0f, kPlaybackPingPong ), 3.0, 1e-5 );
	CHECK_NEAR( Dynamic4DGSAndNeuralEngine::wrapPlaybackTime( 7.5f, 4.0f, kPlaybackPingPong ), 0.5, 1e-5 );

	// 1g. Regression: Incremental ping-pong advancePlayback(1.0f) x8 on duration=4 must yield [1,2,3,4,3,2,1,0]!
	{
		Dynamic4DGSAndNeuralEngineConfig ppCfg = cfg;
		ppCfg.playbackDurationSec = 4.0f;
		ppCfg.playbackLoopMode = kPlaybackPingPong;
		Dynamic4DGSAndNeuralEngine ppHost;
		CHECK( ppHost.initialize( ppCfg ) );
		const std::array<float, 8> expectedPingPong = { 1.0f, 2.0f, 3.0f, 4.0f, 3.0f, 2.0f, 1.0f, 0.0f };
		for ( size_t step = 0u; step < expectedPingPong.size(); ++step ) {
			ppHost.advancePlayback( 1.0f );
			CHECK_NEAR( ppHost.playbackTimeSec(), expectedPingPong[step], 1e-4 );
		}
	}

	// 1h. Regression: Hex-plane temporal phase MUST normalize by playbackDurationSec (8s clip: t=4 -> 0.5, t=8 -> 1.0)!
	{
		Dynamic4DGSAndNeuralEngineConfig dur8Cfg = cfg;
		dur8Cfg.playbackDurationSec = 8.0f;
		Dynamic4DGSAndNeuralEngine dur8Host;
		CHECK( dur8Host.initialize( dur8Cfg ) );

		const uint32_t res = dur8Cfg.temporalHexPlaneResolution;
		std::vector<float> rampHex( size_t( kD4gsHexPlaneCount ) * res * res * 4u, 0.0f );
		const size_t stride = size_t( res ) * size_t( res ) * 4u;
		for ( uint32_t p = 0u; p < 3u; ++p ) {
			for ( size_t i = 0u; i < stride; i += 4u ) {
				rampHex[p * stride + i + 0u] = 1.0f;
			}
		}
		for ( uint32_t p = 3u; p < 6u; ++p ) {
			for ( uint32_t ty = 0u; ty < res; ++ty ) {
				const float vNorm = float( ty ) / float( res - 1u );
				for ( uint32_t tx = 0u; tx < res; ++tx ) {
					rampHex[p * stride + ( size_t( ty ) * res + tx ) * 4u + 0u] = -vNorm;
				}
			}
		}
		const D4gsF4 dMid =
			d4gsSampleHexPlaneDeform( rampHex.data(), res, simd_make_float3( 0.0f, 0.0f, 0.0f ), 4.0f, 8.0f );
		const D4gsF4 dEnd =
			d4gsSampleHexPlaneDeform( rampHex.data(), res, simd_make_float3( 0.0f, 0.0f, 0.0f ), 8.0f, 8.0f );
		CHECK_NEAR( dMid.x, -0.5, 2e-3 );
		CHECK_NEAR( dEnd.x, -1.0, 2e-3 );

		dur8Host.uploadHexPlaneFeatures( rampHex );
		const std::array<DynamicGaussian4DGpu, 1> oneDef = { gDeform };
		CHECK( dur8Host.uploadGaussians( oneDef ) == 1u );
		const Dynamic4DGSUniforms uT4 =
			makeDefault4DGSUniforms( dur8Cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 4.0f, 1u );
		const Dynamic4DGSUniforms uT8 =
			makeDefault4DGSUniforms( dur8Cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 8.0f, 1u );
		CHECK( dur8Host.evaluate4DGaussiansCpu( uT4 ) );
		const float xAt4 = dur8Host.evaluatedSplats( 1u )[0].screenPosX;
		CHECK( dur8Host.evaluate4DGaussiansCpu( uT8 ) );
		const float xAt8 = dur8Host.evaluatedSplats( 1u )[0].screenPosX;
		// At t=8s (phase 1.0 -> dx=-1.0), splat must move strictly farther right than at t=4s (phase 0.5 -> dx=-0.5)!
		CHECK( xAt8 > xAt4 + 5.0f );
	}
}

// ============================================================================
// Suite 2: Reversed-Z Scene Depth Compositing Proof (CPU + Live Metal 3.1 GPU)
// ============================================================================
void suite2ReversedZDepthCompositing( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									  const Dynamic4DGSAndNeuralEngineConfig& cfg ) {
	std::cout << "[Suite 2] Reversed-Z Scene Depth Compositing Proof (Foreground Occluder vs 4DGS)...\n";

	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const size_t pixelCount = size_t( w ) * size_t( h );

	const simd_float4x4 vp = buildLookAtReversedZViewProj(
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 1.0f ),
		simd_make_float3( 0.0f, 1.0f, 0.0f ), 60.0f * ( kD4gsPi / 180.0f ), float( w ) / float( h ), 0.2f, 100.0f );

	// Polygonal wall at z = 5.0 covering the right half (x >= w/2); open sky on the left half (z = far -> 0.0).
	const float wallDepthZ = projectWorldPointReversedZ( vp, simd_make_float3( 0.0f, 0.0f, 5.0f ) );
	const float behindDepthZ = projectWorldPointReversedZ( vp, simd_make_float3( 0.0f, 0.0f, 8.0f ) );
	const float frontDepthZ = projectWorldPointReversedZ( vp, simd_make_float3( 0.0f, 0.0f, 3.0f ) );
	// Reversed-Z invariant: front > wall > behind > 0!
	CHECK( frontDepthZ > wallDepthZ && wallDepthZ > behindDepthZ && behindDepthZ > 0.0f );

	const simd_float4 skyCol = simd_make_float4( 0.04f, 0.05f, 0.08f, 1.0f );
	const simd_float4 wallCol = simd_make_float4( 0.20f, 0.25f, 0.30f, 1.0f );
	std::vector<simd_float4> sceneColor( pixelCount, skyCol );
	std::vector<float> sceneDepth( pixelCount, 0.0f );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = w / 2u; x < w; ++x ) {
			sceneColor[size_t( y ) * w + x] = wallCol;
			sceneDepth[size_t( y ) * w + x] = wallDepthZ;
		}
	}

	// Splat 0: Behind-wall large RED splat at z = 8.0 centered at (0, 0, 8) spanning both left & right halves!
	const DynamicGaussian4DGpu gBehindRed = makeDynamicGaussian4D(
		simd_make_float3( 0.0f, 0.0f, 8.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 2.6f, 1.5f, 0.5f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.90f,
		simd_make_float3( 1.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );

	// Splat 1: In-front CYAN splat at z = 3.0 shifted along camera-right (-1.8, 0, 3) under RH
	// buildLookAtForwardZ(eye=0, target=+Z, up=+Y) cleanly in front of the right wall
	// (screenX ~ 203 px, radius ~ 28 px -> zero overlap with wall-occlusion probe at x = 136 px!).
	const DynamicGaussian4DGpu gFrontCyan = makeDynamicGaussian4D(
		simd_make_float3( -1.8f, 0.0f, 3.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.22f, 0.22f, 0.15f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.85f,
		simd_make_float3( 0.0f, 1.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );

	const std::array<DynamicGaussian4DGpu, 2> splats = { gBehindRed, gFrontCyan };

	Dynamic4DGSAndNeuralEngine cpuEng;
	CHECK( cpuEng.initialize( cfg ) );
	cpuEng.uploadGaussians( splats );
	cpuEng.uploadSceneColorAndDepth( sceneColor, sceneDepth );

	Dynamic4DGSGpuEngine gpuEng;
	std::string errStr;
	CHECK( gpuEng.initialize( gpu, lib, cfg, &errStr ) );
	gpuEng.uploadGaussians( splats );
	gpuEng.uploadSceneColorAndDepth( sceneColor, sceneDepth );

	Dynamic4DGSUniforms u = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 2u );
	u.enableRelighting = 0u;
	u.depthCompositeEnable = 1u;

	CHECK( cpuEng.evaluate4DGaussiansCpu( u ) );
	CHECK( cpuEng.compositeTilesWithDepthCpu( u ) );

	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( gpuEng.encode4DGSPass( cmd, u ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	auto cpuPx = cpuEng.outputPixels();
	auto gpuPx = gpuEng.outputPixels();
	verifyFinitePixels( cpuPx );
	verifyFinitePixels( gpuPx );

	// Probe 1: Left open-sky pixel just left of center (covered by behind-wall red splat, no wall!) -> RED visible!
	const uint32_t yMid = h / 2u;
	const uint32_t xOpenRed = w / 2u - 6u;
	const simd_float4 pOpenGpu = gpuPx[size_t( yMid ) * w + xOpenRed];
	CHECK( pOpenGpu.x > 0.65f );
	CHECK( pOpenGpu.w > 0.65f );

	// Probe 2: Right wall pixel just right of center (behind-wall red splat is occluded; cyan splat is farther right!)
	// Must equal exact wall color with ZERO red bleed and 0.0 splat coverage!
	const uint32_t xOccludedWall = w / 2u + 8u;
	const simd_float4 pOccGpu = gpuPx[size_t( yMid ) * w + xOccludedWall];
	CHECK_NEAR( pOccGpu.x, wallCol.x, 1e-4 );
	CHECK_NEAR( pOccGpu.y, wallCol.y, 1e-4 );
	CHECK_NEAR( pOccGpu.z, wallCol.z, 1e-4 );
	CHECK_NEAR( pOccGpu.w, 0.0, 1e-4 );

	// Probe 3: Center of foreground CYAN splat over the right wall -> CYAN visible in front of wall, ZERO red bleed!
	auto gpuSplats = gpuEng.evaluatedSplats( 2u );
	CHECK( gpuSplats[1].screenPosX > float( w / 2u + 32u ) );
	const uint32_t xCyan = std::clamp<uint32_t>( static_cast<uint32_t>( gpuSplats[1].screenPosX ), w / 2u + 1u, w - 1u );
	const uint32_t yCyan = std::clamp<uint32_t>( static_cast<uint32_t>( gpuSplats[1].screenPosY ), 0u, h - 1u );
	const simd_float4 pCyanGpu = gpuPx[size_t( yCyan ) * w + xCyan];
	CHECK( pCyanGpu.y > 0.70f && pCyanGpu.z > 0.70f );
	CHECK( pCyanGpu.x < 0.08f ); // Only 15% of wallCol.x (0.03), ZERO bleed from occluded behind-wall red splat!
	CHECK( pCyanGpu.w > 0.75f );

	// Verify CPU <-> GPU pixel-for-pixel parity across the entire depth-composited image!
	float maxPixErr = 0.0f;
	for ( size_t i = 0u; i < pixelCount; ++i ) {
		maxPixErr = std::max( maxPixErr, std::fabs( cpuPx[i].x - gpuPx[i].x ) );
		maxPixErr = std::max( maxPixErr, std::fabs( cpuPx[i].y - gpuPx[i].y ) );
		maxPixErr = std::max( maxPixErr, std::fabs( cpuPx[i].z - gpuPx[i].z ) );
		maxPixErr = std::max( maxPixErr, std::fabs( cpuPx[i].w - gpuPx[i].w ) );
	}
	CHECK( maxPixErr < 1e-4f );

	// Control toggle: disabling depth compositing MUST let behind-wall red splat show over the wall!
	u.depthCompositeEnable = 0u;
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( gpuEng.encode4DGSPass( cmd, u ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const simd_float4 pUnoccludedGpu = gpuEng.outputPixels()[size_t( yMid ) * w + xOccludedWall];
	CHECK( pUnoccludedGpu.x > 0.65f );
	CHECK( pUnoccludedGpu.w > 0.65f );

	// Regression 2b: GPU upload shrink (2 splats -> 1 splat while uniforms still ask for gaussianCount=2)
	// MUST clamp to uploadedGaussianCount_ so removed splat #1 (cyan) is never drawn!
	{
		const std::array<DynamicGaussian4DGpu, 1> onlyRed = { gBehindRed };
		CHECK( gpuEng.uploadGaussians( onlyRed ) == 1u );
		u.depthCompositeEnable = 1u;
		u.gaussianCount = 2u; // Intentionally larger than uploaded count (1)
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( gpuEng.encode4DGSPass( cmd, u ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
		CHECK( gpuEng.visibleSplatCount() == 1u );
		const simd_float4 pRemovedCyan = gpuEng.outputPixels()[size_t( yCyan ) * w + xCyan];
		CHECK_NEAR( pRemovedCyan.x, wallCol.x, 1e-4 );
		CHECK_NEAR( pRemovedCyan.y, wallCol.y, 1e-4 );
		CHECK_NEAR( pRemovedCyan.z, wallCol.z, 1e-4 );
		CHECK_NEAR( pRemovedCyan.w, 0.0, 1e-4 );
	}

	// Regression 2c: Tile bin overflow (> maxActiveSplatsPerTile=16) with occluded background splats AND
	// unoccluded far splats submitted BEFORE a near foreground splat MUST remain append-order-independent
	// on BOTH CPU and Metal GPU!
	{
		Dynamic4DGSAndNeuralEngineConfig ovCfg = cfg;
		ovCfg.maxActiveSplatsPerTile = 16u;
		Dynamic4DGSAndNeuralEngine ovCpu;
		Dynamic4DGSGpuEngine ovGpu;
		CHECK( ovCpu.initialize( ovCfg ) );
		std::string ovErr;
		CHECK( ovGpu.initialize( gpu, lib, ovCfg, &ovErr ) );

		// Cover entire screen with opaque wall at z = 5.0 (Reversed-Z wallDepthZ).
		std::vector<float> fullWallDepth( pixelCount, wallDepthZ );
		std::vector<simd_float4> fullWallColor( pixelCount, wallCol );
		ovCpu.uploadSceneColorAndDepth( fullWallColor, fullWallDepth );
		ovGpu.uploadSceneColorAndDepth( fullWallColor, fullWallDepth );

		// 24 occluded red splats at z = 8.0 (behind wall) + 20 far blue splats at z = 4.5 (in front of wall)
		// + 1 near bright-green splat at z = 2.5 (closest), tested in both worst-case (far-first) and near-first order!
		const DynamicGaussian4DGpu gOccRed = makeDynamicGaussian4D(
			simd_make_float3( 0.0f, 0.0f, 8.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.5f, 0.5f, 0.2f ),
			simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.90f,
			simd_make_float3( 1.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		const DynamicGaussian4DGpu gFarBlue = makeDynamicGaussian4D(
			simd_make_float3( 0.0f, 0.0f, 4.5f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.35f, 0.35f, 0.15f ),
			simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.80f,
			simd_make_float3( 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		const DynamicGaussian4DGpu gNearGreen = makeDynamicGaussian4D(
			simd_make_float3( 0.0f, 0.0f, 2.5f ), simd_make_float3( 0.0f, 0.0f, 0.0f ),
			simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.25f, 0.25f, 0.12f ),
			simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 0.95f,
			simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );

		std::vector<DynamicGaussian4DGpu> farFirst;
		for ( uint32_t i = 0u; i < 24u; ++i ) {
			farFirst.push_back( gOccRed );
		}
		for ( uint32_t i = 0u; i < 20u; ++i ) {
			farFirst.push_back( gFarBlue );
		}
		farFirst.push_back( gNearGreen );

		ovCpu.uploadGaussians( farFirst );
		ovGpu.uploadGaussians( farFirst );
		Dynamic4DGSUniforms uOv =
			makeDefault4DGSUniforms( ovCfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
									 static_cast<uint32_t>( farFirst.size() ) );
		uOv.enableRelighting = 0u;
		uOv.depthCompositeEnable = 1u;

		CHECK( ovCpu.evaluate4DGaussiansCpu( uOv ) );
		CHECK( ovCpu.compositeTilesWithDepthCpu( uOv ) );
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( ovGpu.encode4DGSPass( cmd, uOv ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
		const size_t centerIdx = size_t( h / 2u ) * w + ( w / 2u );
		const simd_float4 cCpu = ovCpu.outputPixels()[centerIdx];
		const simd_float4 cGpu = ovGpu.outputPixels()[centerIdx];
		// Near green splat MUST win at center pixel despite being appended AFTER 44 occluded/far splats (> cap=16)!
		CHECK( cCpu.y > 0.85f && cGpu.y > 0.85f );
		CHECK( std::fabs( cCpu.x - cGpu.x ) < 1e-4f && std::fabs( cCpu.y - cGpu.y ) < 1e-4f &&
			   std::fabs( cCpu.z - cGpu.z ) < 1e-4f );
	}

	std::cout << "  -> Depth composite max CPU<->GPU pixel err: " << maxPixErr << "\n";
}

// ============================================================================
// Suite 3: LIVE Apple MPSGraph Hardware Execution Proof on Apple Silicon M5 Max
//          3-Layer MLP (16 -> 64 -> 64 -> 8), Batch 256 + All Activations + FP16
// ============================================================================
void suite3LiveMpsGraphHardwareExecution( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										  const Dynamic4DGSAndNeuralEngineConfig& cfg ) {
	std::cout << "[Suite 3] LIVE Apple MPSGraph Hardware Execution Proof (16 -> 64 -> 64 -> 8, Batch 256)...\n";

	Dynamic4DGSAndNeuralEngine cpuEng;
	CHECK( cpuEng.initialize( cfg ) );

	MpsGraphNeuralRunner mpsRunner;
	std::string errStr;
	CHECK( mpsRunner.initialize( gpu, cfg, &errStr ) );
	if ( !errStr.empty() ) {
		std::cerr << "[FAIL] MPSGraph init error: " << errStr << "\n";
	}
	CHECK( mpsRunner.backendKind() == kBackendMpsGraph );

	// 3-layer MLP: 16 -> 64 (ReLU) -> 64 (Tanh) -> 8 (Identity), batch = 256.
	constexpr uint32_t kBatch = 256u;
	constexpr uint32_t kD0 = 16u;
	constexpr uint32_t kD1 = 64u;
	constexpr uint32_t kD2 = 64u;
	constexpr uint32_t kD3 = 8u;

	const std::array<NeuralMlpLayerSpec, 3> layers = { {
		NeuralMlpLayerSpec{ kD0, kD1, kActRelu, 0u, 0u, 0u, 0u, 0u },
		NeuralMlpLayerSpec{ kD1, kD2, kActTanh, 0u, kD0 * kD1, kD1, 0u, 0u },
		NeuralMlpLayerSpec{ kD2, kD3, kActIdentity, 0u, kD0 * kD1 + kD1 * kD2, kD1 + kD2, 0u, 0u },
	} };

	const size_t totalWeights = size_t( kD0 ) * kD1 + size_t( kD1 ) * kD2 + size_t( kD2 ) * kD3;
	const size_t totalBiases = size_t( kD1 ) + kD2 + kD3;
	std::vector<float> weights( totalWeights, 0.0f );
	std::vector<float> biases( totalBiases, 0.0f );
	std::vector<float> inputBatch( size_t( kBatch ) * kD0, 0.0f );

	uint32_t rng = 0x51A7E123u;
	for ( size_t i = 0u; i < size_t( kD0 ) * kD1; ++i ) {
		weights[i] = detPrngUnit( rng ) * std::sqrt( 2.0f / float( kD0 ) );
	}
	for ( size_t i = 0u; i < size_t( kD1 ) * kD2; ++i ) {
		weights[size_t( kD0 ) * kD1 + i] = detPrngUnit( rng ) * std::sqrt( 1.0f / float( kD1 ) );
	}
	for ( size_t i = 0u; i < size_t( kD2 ) * kD3; ++i ) {
		weights[size_t( kD0 ) * kD1 + size_t( kD1 ) * kD2 + i] = detPrngUnit( rng ) * std::sqrt( 1.0f / float( kD2 ) );
	}
	for ( size_t i = 0u; i < totalBiases; ++i ) {
		biases[i] = detPrngUnit( rng ) * 0.1f;
	}
	for ( size_t i = 0u; i < inputBatch.size(); ++i ) {
		inputBatch[i] = detPrngUnit( rng );
	}

	std::vector<float> cpuOut( size_t( kBatch ) * kD3, 0.0f );
	std::vector<float> mpsOut( size_t( kBatch ) * kD3, 0.0f );

	CHECK( cpuEng.evaluateMlpCpu( layers, weights, biases, inputBatch, cpuOut, kBatch ) );
	CHECK( mpsRunner.compileMlp( layers, weights, biases, kBatch, &errStr ) );
	if ( !errStr.empty() ) {
		std::cerr << "[FAIL] MPSGraph compile error: " << errStr << "\n";
	}
	CHECK( mpsRunner.isCompiled() );

	// Warmup + 5 timed live Apple Silicon hardware executions.
	float warmupUs = 0.0f;
	CHECK( mpsRunner.execute( queue, inputBatch, mpsOut, &warmupUs, &errStr ) );
	float sumUs = 0.0f;
	float minUs = 1e30f;
	for ( int run = 0; run < 5; ++run ) {
		float runUs = 0.0f;
		CHECK( mpsRunner.execute( queue, inputBatch, mpsOut, &runUs, nullptr ) );
		sumUs += runUs;
		minUs = std::min( minUs, runUs );
	}
	CHECK( mpsRunner.runCount() == 6u );

	float maxErr = 0.0f;
	bool anyNonZero = false;
	for ( size_t i = 0u; i < cpuOut.size(); ++i ) {
		if ( !std::isfinite( mpsOut[i] ) || !std::isfinite( cpuOut[i] ) ) {
			++gNonFiniteCount;
			continue;
		}
		if ( std::fabs( mpsOut[i] ) > 1e-4f ) {
			anyNonZero = true;
		}
		maxErr = std::max( maxErr, std::fabs( cpuOut[i] - mpsOut[i] ) );
	}
	CHECK( anyNonZero );
	CHECK( maxErr < cfg.mpsGraphParityTolerance );
	CHECK( maxErr < 1e-3f );

	std::cout << "  -> LIVE Apple MPSGraph 16->64->64->8 (batch=256) FP32: avg=" << std::fixed << std::setprecision( 1 )
			  << ( sumUs / 5.0f ) << " us, min=" << minUs << " us, maxErr=" << std::scientific
			  << std::setprecision( 3 ) << maxErr << " (< 1e-3)\n";

	// Test GELU + SiLU activations on live MPSGraph (16 -> 32 GELU -> 32 SiLU -> 8 Identity, batch=64).
	constexpr uint32_t kActBatch = 64u;
	constexpr uint32_t kH = 32u;
	const std::array<NeuralMlpLayerSpec, 3> geluSiluLayers = { {
		NeuralMlpLayerSpec{ kD0, kH, kActGelu, 0u, 0u, 0u, 0u, 0u },
		NeuralMlpLayerSpec{ kH, kH, kActSilu, 0u, kD0 * kH, kH, 0u, 0u },
		NeuralMlpLayerSpec{ kH, kD3, kActIdentity, 0u, kD0 * kH + kH * kH, 2u * kH, 0u, 0u },
	} };
	std::vector<float> gsCpuOut( size_t( kActBatch ) * kD3, 0.0f );
	std::vector<float> gsMpsOut( size_t( kActBatch ) * kD3, 0.0f );
	CHECK( cpuEng.evaluateMlpCpu( geluSiluLayers, weights, biases,
								  std::span<const float>( inputBatch.data(), size_t( kActBatch ) * kD0 ), gsCpuOut,
								  kActBatch ) );
	CHECK( mpsRunner.compileMlp( geluSiluLayers, weights, biases, kActBatch, &errStr ) );
	float gsUs = 0.0f;
	CHECK( mpsRunner.execute( queue, std::span<const float>( inputBatch.data(), size_t( kActBatch ) * kD0 ), gsMpsOut,
							  &gsUs, &errStr ) );
	float gsMaxErr = 0.0f;
	for ( size_t i = 0u; i < gsCpuOut.size(); ++i ) {
		if ( !std::isfinite( gsMpsOut[i] ) ) {
			++gNonFiniteCount;
		}
		gsMaxErr = std::max( gsMaxErr, std::fabs( gsCpuOut[i] - gsMpsOut[i] ) );
	}
	CHECK( gsMaxErr < 1e-3f );
	std::cout << "  -> LIVE Apple MPSGraph GELU+SiLU (batch=64) FP32: " << std::fixed << std::setprecision( 1 ) << gsUs
			  << " us, maxErr=" << std::scientific << std::setprecision( 3 ) << gsMaxErr << "\n";

	// Test FP16 config toggle override on live MPSGraph!
	Dynamic4DGSAndNeuralEngineConfig fp16Cfg = cfg;
	fp16Cfg.mpsGraphUseFp16 = true;
	MpsGraphNeuralRunner fp16Runner;
	CHECK( fp16Runner.initialize( gpu, fp16Cfg, &errStr ) );
	CHECK( fp16Runner.compileMlp( layers, weights, biases, kBatch, &errStr ) );
	std::vector<float> fp16Out( size_t( kBatch ) * kD3, 0.0f );
	float fp16Us = 0.0f;
	CHECK( fp16Runner.execute( queue, inputBatch, fp16Out, &fp16Us, &errStr ) );
	float fp16MaxErr = 0.0f;
	for ( size_t i = 0u; i < cpuOut.size(); ++i ) {
		if ( !std::isfinite( fp16Out[i] ) ) {
			++gNonFiniteCount;
		}
		fp16MaxErr = std::max( fp16MaxErr, std::fabs( cpuOut[i] - fp16Out[i] ) );
	}
	CHECK( fp16MaxErr < 1e-2f );
	std::cout << "  -> LIVE Apple MPSGraph 16->64->64->8 (batch=256) FP16: " << std::fixed << std::setprecision( 1 )
			  << fp16Us << " us, maxErr=" << std::scientific << std::setprecision( 3 ) << fp16MaxErr << "\n";
}

// ============================================================================
// Suite 4: Live Metal 3.1 4DGS Compute Dispatch, CPU <-> GPU Parity (< 1e-4),
//          Upward Tile-Cap Dynamic SRAM Override, 0 Steady-State Allocs, 0 NaN
// ============================================================================
void suite4Metal4DGSParityZeroAllocAndUpwardTileCap( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
													 const Dynamic4DGSAndNeuralEngineConfig& cfg ) {
	std::cout << "[Suite 4] Live Metal 3.1 4DGS Parity (< 1e-4), Zero Steady-State Allocs & Dynamic SRAM Override...\n";

	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const size_t pixelCount = size_t( w ) * size_t( h );

	// Build a rich 64-gaussian animated spacetime scene.
	constexpr uint32_t kNumGaussians = 64u;
	std::vector<DynamicGaussian4DGpu> gaussians( kNumGaussians );
	uint32_t rng = 0xD4652026u;
	for ( uint32_t i = 0u; i < kNumGaussians; ++i ) {
		const simd_float3 pos =
			simd_make_float3( detPrngUnit( rng ) * 2.4f, detPrngUnit( rng ) * 1.4f, 4.0f + float( i % 10u ) * 0.65f );
		const simd_float3 vel =
			simd_make_float3( detPrngUnit( rng ) * 0.4f, detPrngUnit( rng ) * 0.3f, detPrngUnit( rng ) * 0.2f );
		const simd_float3 acc = simd_make_float3( 0.0f, -0.35f, 0.0f );
		const simd_float3 scl = simd_make_float3( 0.14f + 0.12f * std::fabs( detPrngUnit( rng ) ),
												  0.10f + 0.10f * std::fabs( detPrngUnit( rng ) ),
												  0.12f + 0.08f * std::fabs( detPrngUnit( rng ) ) );
		const simd_float4 q0 = d4gsQuatNormalize( simd_make_float4(
			detPrngUnit( rng ), detPrngUnit( rng ), detPrngUnit( rng ), 1.0f + std::fabs( detPrngUnit( rng ) ) ) );
		const simd_float3 angV =
			simd_make_float3( detPrngUnit( rng ) * 0.8f, detPrngUnit( rng ) * 0.8f, detPrngUnit( rng ) * 0.8f );
		const float tc = 0.5f + float( i % 6u ) * 0.45f;
		const float sigT = 1.2f + 0.3f * float( i % 3u );
		const float alpha0 = 0.35f + 0.5f * std::fabs( detPrngUnit( rng ) );
		const simd_float3 col = simd_make_float3( 0.2f + 0.8f * std::fabs( detPrngUnit( rng ) ),
												  0.2f + 0.8f * std::fabs( detPrngUnit( rng ) ),
												  0.2f + 0.8f * std::fabs( detPrngUnit( rng ) ) );
		const simd_float3 nrm = d4gsNormalize3(
			simd_make_float3( detPrngUnit( rng ), detPrngUnit( rng ), -0.5f - std::fabs( detPrngUnit( rng ) ) ),
			simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		uint32_t flg = kGaussianFlagActive;
		if ( ( i % 3u ) == 0u ) {
			flg |= kGaussianFlagHexPlaneDeform;
		}
		if ( ( i % 4u ) == 0u ) {
			flg |= kGaussianFlagViewDependentSh;
		}
		gaussians[i] = makeDynamicGaussian4D( pos, vel, acc, scl, q0, angV, tc, sigT, alpha0, col, nrm, flg );
	}

	// Deterministic 4D Hex-Plane volume.
	const size_t hexCount = size_t( kD4gsHexPlaneCount ) * size_t( cfg.temporalHexPlaneResolution ) *
							size_t( cfg.temporalHexPlaneResolution ) * 4u;
	std::vector<float> hexData( hexCount, 0.0f );
	for ( size_t i = 0u; i < hexCount; ++i ) {
		hexData[i] = 0.25f * detPrngUnit( rng );
	}

	const simd_float4x4 vp = buildLookAtReversedZViewProj(
		simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 1.0f ),
		simd_make_float3( 0.0f, 1.0f, 0.0f ), 60.0f * ( kD4gsPi / 180.0f ), float( w ) / float( h ), 0.2f, 100.0f );

	// Stepped Reversed-Z scene depth (left sky, center mid-wall at z=6.5, right close-wall at z=4.8).
	const float midWallZ = projectWorldPointReversedZ( vp, simd_make_float3( 0.0f, 0.0f, 6.5f ) );
	const float nearWallZ = projectWorldPointReversedZ( vp, simd_make_float3( 0.0f, 0.0f, 4.8f ) );
	std::vector<simd_float4> sceneColor( pixelCount );
	std::vector<float> sceneDepth( pixelCount );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const size_t idx = size_t( y ) * w + x;
			if ( x < w / 3u ) {
				sceneColor[idx] = simd_make_float4( 0.05f, 0.06f, 0.09f, 1.0f );
				sceneDepth[idx] = 0.0f;
			} else if ( x < ( 2u * w ) / 3u ) {
				sceneColor[idx] = simd_make_float4( 0.15f, 0.18f, 0.20f, 1.0f );
				sceneDepth[idx] = midWallZ;
			} else {
				sceneColor[idx] = simd_make_float4( 0.25f, 0.20f, 0.16f, 1.0f );
				sceneDepth[idx] = nearWallZ;
			}
		}
	}

	Dynamic4DGSAndNeuralEngine cpuEng;
	CHECK( cpuEng.initialize( cfg ) );
	cpuEng.uploadGaussians( gaussians );
	cpuEng.uploadHexPlaneFeatures( hexData );
	cpuEng.uploadSceneColorAndDepth( sceneColor, sceneDepth );

	Dynamic4DGSGpuEngine gpuEng;
	std::string errStr;
	CHECK( gpuEng.initialize( gpu, lib, cfg, &errStr ) );
	CHECK( gpuEng.gpuAllocatedBytes() < 16u * 1024u * 1024u );
	gpuEng.uploadGaussians( gaussians );
	gpuEng.uploadHexPlaneFeatures( hexData );
	gpuEng.uploadSceneColorAndDepth( sceneColor, sceneDepth );

	float worstSplatErr = 0.0f;
	float worstPixelErr = 0.0f;
	for ( float t : { 0.0f, 0.75f, 1.5f, 2.5f } ) {
		const simd_float3 sunDir = d4gsNormalize3(
			simd_make_float3( std::cos( t ), 0.6f, -std::sin( t ) - 0.5f ), simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		Dynamic4DGSUniforms u =
			makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), t, kNumGaussians, sunDir,
									 simd_make_float3( 1.1f, 1.0f, 0.9f ), simd_make_float3( 0.12f, 0.14f, 0.16f ) );

		CHECK( cpuEng.evaluate4DGaussiansCpu( u ) );
		CHECK( cpuEng.compositeTilesWithDepthCpu( u ) );

		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( gpuEng.encode4DGSPass( cmd, u ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}

		CHECK( cpuEng.telemetry().visibleSplats == gpuEng.visibleSplatCount() );
		CHECK( gpuEng.visibleSplatCount() > 10u );

		auto cpuSp = cpuEng.evaluatedSplats( kNumGaussians );
		auto gpuSp = gpuEng.evaluatedSplats( kNumGaussians );
		verifyFiniteSplats( cpuSp );
		verifyFiniteSplats( gpuSp );

		for ( uint32_t i = 0u; i < kNumGaussians; ++i ) {
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].screenPosX - gpuSp[i].screenPosX ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].screenPosY - gpuSp[i].screenPosY ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].depthZ - gpuSp[i].depthZ ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].conicCovInvX - gpuSp[i].conicCovInvX ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].conicCovInvY - gpuSp[i].conicCovInvY ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].conicCovInvZ - gpuSp[i].conicCovInvZ ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].radiusPx - gpuSp[i].radiusPx ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].colorR - gpuSp[i].colorR ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].colorG - gpuSp[i].colorG ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].colorB - gpuSp[i].colorB ) );
			worstSplatErr = std::max( worstSplatErr, std::fabs( cpuSp[i].alpha - gpuSp[i].alpha ) );
		}

		auto cpuPx = cpuEng.outputPixels();
		auto gpuPx = gpuEng.outputPixels();
		verifyFinitePixels( cpuPx );
		verifyFinitePixels( gpuPx );

		for ( size_t i = 0u; i < pixelCount; ++i ) {
			worstPixelErr = std::max( worstPixelErr, std::fabs( cpuPx[i].x - gpuPx[i].x ) );
			worstPixelErr = std::max( worstPixelErr, std::fabs( cpuPx[i].y - gpuPx[i].y ) );
			worstPixelErr = std::max( worstPixelErr, std::fabs( cpuPx[i].z - gpuPx[i].z ) );
			worstPixelErr = std::max( worstPixelErr, std::fabs( cpuPx[i].w - gpuPx[i].w ) );
		}
	}

	CHECK( worstSplatErr < 1e-4f );
	CHECK( worstPixelErr < 1e-4f );

	// Upward config override on GPU dynamic threadgroup SRAM (max_active_splats_per_tile = 512, 0 recompile!).
	Dynamic4DGSAndNeuralEngineConfig highTileCfg = cfg;
	highTileCfg.maxActiveSplatsPerTile = 512u;
	Dynamic4DGSGpuEngine highTileGpu;
	CHECK( highTileGpu.initialize( gpu, lib, highTileCfg, &errStr ) );
	highTileGpu.uploadGaussians( gaussians );
	highTileGpu.uploadHexPlaneFeatures( hexData );
	highTileGpu.uploadSceneColorAndDepth( sceneColor, sceneDepth );
	Dynamic4DGSUniforms uHigh =
		makeDefault4DGSUniforms( highTileCfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ), 1.0f, kNumGaussians );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( highTileGpu.encode4DGSPass( cmd, uHigh ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}
	verifyFinitePixels( highTileGpu.outputPixels() );
	CHECK( highTileGpu.visibleSplatCount() > 10u );

	// Prepare a tiny compiled MPSGraph runner for the combined zero-alloc steady-state loop.
	MpsGraphNeuralRunner steadyMps;
	CHECK( steadyMps.initialize( gpu, cfg, &errStr ) );
	const std::array<NeuralMlpLayerSpec, 2> smallMlp = { {
		NeuralMlpLayerSpec{ 16u, 32u, kActRelu, 0u, 0u, 0u, 0u, 0u },
		NeuralMlpLayerSpec{ 32u, 8u, kActIdentity, 0u, 16u * 32u, 32u, 0u, 0u },
	} };
	std::vector<float> sWeights( 16u * 32u + 32u * 8u, 0.05f );
	std::vector<float> sBiases( 32u + 8u, 0.01f );
	std::vector<float> sIn( 32u * 16u, 0.25f );
	std::vector<float> sCpuOut( 32u * 8u, 0.0f );
	std::vector<float> sMpsOut( 32u * 8u, 0.0f );
	CHECK( steadyMps.compileMlp( smallMlp, sWeights, sBiases, 32u, &errStr ) );
	// Warmup 3 full GPU + MPSGraph frames so Apple's Metal / MPSGraph driver pools stabilize.
	for ( int warm = 0; warm < 3; ++warm ) {
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( gpuEng.encode4DGSPass( cmd, uHigh ) );
			[cmd commit];
			[cmd waitUntilCompleted];
		}
		CHECK( steadyMps.execute( queue, sIn, sMpsOut, nullptr, nullptr ) );
	}

	// Strictly ZERO C++ heap allocations across all engine C++ steady-state paths
	// AND flat GPU memory allocations across 10 full 4DGS + MPSGraph frames!
	// (Apple's AGXMetal & MPSGraph frameworks invoke global operator new internally
	// inside [queue commandBuffer] / [exec encodeToCommandBuffer:], so bracket all
	// engine C++ steady-state paths inside ScopedZeroAllocProbe and verify flat
	// engine GPU allocations + device currentAllocatedSize.)
	const size_t engineGpuBytesBefore = gpuEng.gpuAllocatedBytes() + steadyMps.gpuAllocatedBytes();
	const NSUInteger devBytesBefore = [gpu currentAllocatedSize];
	uint64_t steadyAllocs = 0u;
	for ( int frame = 0; frame < 10; ++frame ) {
		Dynamic4DGSUniforms uFrame{};
		{
			ScopedZeroAllocProbe probe;
			cpuEng.advancePlayback( 1.0f / 60.0f );
			uFrame = makeDefault4DGSUniforms( cfg, vp, simd_make_float3( 0.0f, 0.0f, 0.0f ),
											  cpuEng.playbackTimeSec(), kNumGaussians );
			CHECK( cpuEng.evaluate4DGaussiansCpu( uFrame ) );
			CHECK( cpuEng.compositeTilesWithDepthCpu( uFrame ) );
			CHECK( cpuEng.evaluateMlpCpu( smallMlp, sWeights, sBiases, sIn, sCpuOut, 32u ) );
			(void)gpuEng.uploadGaussians( gaussians );
			gpuEng.uploadHexPlaneFeatures( hexData );
			gpuEng.uploadSceneColorAndDepth( sceneColor, sceneDepth );
			(void)gpuEng.evaluatedSplats( kNumGaussians );
			(void)gpuEng.outputPixels();
			(void)gpuEng.visibleSplatCount();
			steadyAllocs += probe.allocations();
		}
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( gpuEng.encode4DGSPass( cmd, uFrame ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
		CHECK( steadyMps.execute( queue, sIn, sMpsOut, nullptr, nullptr ) );
	}
	const NSUInteger devBytesAfter = [gpu currentAllocatedSize];
	CHECK( steadyAllocs == 0u );
	CHECK( gpuEng.gpuAllocatedBytes() + steadyMps.gpuAllocatedBytes() == engineGpuBytesBefore );
	CHECK( devBytesAfter <= devBytesBefore + 65536u );

	const NeuralRuntimeTelemetry telem = gpuEng.telemetry( &steadyMps, worstPixelErr );
	CHECK( telem.activeSplats == kNumGaussians );
	CHECK( telem.visibleSplats > 0u );
	CHECK( telem.mpsGraphRuns == 13u );
	CHECK( telem.vramBytes < 16u * 1024u * 1024u );
	CHECK( telem.backendKind == kBackendMpsGraph );

	std::cout << "  -> 4DGS CPU<->Metal3.1 worstSplatErr=" << std::scientific << std::setprecision( 3 )
			  << worstSplatErr << ", worstPixelErr=" << worstPixelErr << " (< 1e-4), steadyAllocs=0, totalVRAM="
			  << std::fixed << std::setprecision( 2 ) << ( double( telem.vramBytes ) / ( 1024.0 * 1024.0 ) )
			  << " MiB\n";
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		if ( gpu == nil ) {
			std::cerr << "[FAIL] No Apple Silicon Metal device available\n";
			return 1;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		if ( queue == nil ) {
			std::cerr << "[FAIL] Failed creating MTLCommandQueue\n";
			return 1;
		}
		std::cout << "=== Dynamic4DGSAndNeuralEngineRuntime Live Verification on " << gpu.name.UTF8String
				  << " ===\n";

		id<MTLLibrary> lib = compile4DGSLibraryStrict( gpu );
		if ( lib == nil ) {
			return 1;
		}

		Dynamic4DGSAndNeuralEngineConfig cfg{};
		suite0AbiConfigDisabledAndVram( gpu, lib, cfg );
		suite1TemporalKinematicsEnvelopeAndRelighting( cfg );
		suite2ReversedZDepthCompositing( gpu, queue, lib, cfg );
		suite3LiveMpsGraphHardwareExecution( gpu, queue, cfg );
		suite4Metal4DGSParityZeroAllocAndUpwardTileCap( gpu, queue, lib, cfg );

		CHECK( gNonFiniteCount == 0u );

		if ( gFailures != 0 ) {
			std::cerr << "=== FAILED Dynamic4DGSAndNeuralEngineRuntimeTest (" << gFailures << " failures, "
					  << gNonFiniteCount << " non-finite values) ===\n";
			return 1;
		}
		std::cout << "=== ALL SUITES PASSED (0 failures, 0 NaN/Inf, 0 steady-state allocs) ===\n";
		return 0;
	}
}
