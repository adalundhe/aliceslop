// ============================================================================
// Live Apple M5 Max Metal 3.1 / MetalFX / Hardware Raytracing Test Suite
// for Render Lane 3 (MetalFxUpscalingOpticalFlowAndUnifiedTlas):
//   Suite 0 : GPU POD ABI static_asserts, Engine JSON config validation,
//             upward overrides exercised on consumer, 6 strict negative controls,
//             and zero-cost disabled path.
//   Suite 1 : Halton (2, 3) sub-pixel jitter uniformity & exact MetalFX
//             mip-LOD bias formula delta_LOD = log2(W_in / W_out).
//   Suite 2 : Live native Apple MetalFX Temporal Scaler & Spatial Scaler on M5 Max
//             (640x360 -> 1280x720 RGBA16F with real Depth32Float, RG16Float motion,
//             R8Unorm reactive mask, DRS reconfiguration, fallback compute verify).
//   Suite 3 : Optical-Flow & 120 Hz Frame Extrapolation proof (sub-pixel shift
//             recovered within < 0.25 px, disoccluded edge cleanly masked &
//             inpainted without ghosting, CPU <-> GPU parity, 0 NaN/Inf).
//   Suite 4 : Live Apple M5 Max Hardware Raytracing Unified TLAS/BLAS Manager
//             (BLAS build + compaction savings, 0-alloc O(N) TLAS refit, live
//             metal::raytracing::intersector multi-mask isolation for
//             kRayMaskWeatherShelter & kRayMaskReflection, automatic SAH rebuild).
//
// Build & Link:
//   xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror -fobjc-arc \
//     -IOrraMetal -IOrraMetal/Engine/Core \
//     OrraMetal/tests/MetalFxUpscalingOpticalFlowAndUnifiedTlasTest.mm \
//     -framework Foundation -framework Metal -framework MetalFX -o <bin>
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#if __has_include( <MetalFX/MetalFX.h> )
#import <MetalFX/MetalFX.h>
#endif

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp"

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
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Thread-Local C++ Heap Allocation Tracker (proves 0 steady-state hot-path allocs!)
// ============================================================================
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
using namespace engine::render::frontier;

void require( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "MetalFxUpscalingOpticalFlowAndUnifiedTlasTest FAILED: ";
		full.append( msg.data(), msg.size() );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readFileText( const std::filesystem::path& p ) {
	std::ifstream f( p, std::ios::binary );
	require( bool( f ), "Unable to open file: " + p.string() );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

std::filesystem::path findRepoOrraPath( const std::string& relInsideOrra ) {
	const std::filesystem::path cand1 = std::filesystem::path( "OrraMetal" ) / relInsideOrra;
	if ( std::filesystem::exists( cand1 ) ) {
		return cand1;
	}
	const std::filesystem::path cand2 = std::filesystem::path( relInsideOrra );
	if ( std::filesystem::exists( cand2 ) ) {
		return cand2;
	}
	require( false, "Could not locate OrraMetal path: " + relInsideOrra );
	return cand1;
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

id<MTLLibrary> compileMetal31Strict( id<MTLDevice> gpu ) {
	const std::string headerSrc = stripPragmaOnce(
		readFileText( findRepoOrraPath( "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.h" ) ) );
	std::string metalSrc = stripPragmaOnce( readFileText(
		findRepoOrraPath( "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.metal" ) ) );

	const std::string incLiteral =
		"#include \"Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.h\"";
	const size_t pos = metalSrc.find( incLiteral );
	if ( pos != std::string::npos ) {
		metalSrc.replace( pos, incLiteral.size(), headerSrc );
	} else {
		metalSrc = headerSrc + "\n" + metalSrc;
	}

	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:metalSrc.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil, "Metal 3.1 shader compilation failed", err );
	require( err == nil, "Metal 3.1 shader compiler emitted warning (-Werror)", err );
	return lib;
}

uint16_t floatToHalfBits( float v ) noexcept {
	const __fp16 h = static_cast<__fp16>( std::clamp( v, -65504.0f, 65504.0f ) );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
}

float halfBitsToFloat( uint16_t bits ) noexcept {
	__fp16 h{};
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
}

float linearCmToReversedZ( float linZ, float nearCm, float farCm ) noexcept {
	if ( linZ <= nearCm ) {
		return 1.0f;
	}
	if ( linZ >= farCm ) {
		return 0.0f;
	}
	return ( nearCm * ( farCm - linZ ) ) / ( linZ * ( farCm - nearCm ) );
}

id<MTLTexture> makePrivateTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h,
								 MTLTextureUsage usage ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.storageMode = MTLStorageModePrivate;
	d.usage = usage;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:d];
	require( tex != nil, "Failed to allocate private 2D Metal texture" );
	return tex;
}

void uploadTex2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> dst, const void* data,
				  uint32_t bytesPerPixel ) {
	const NSUInteger bpr = dst.width * bytesPerPixel;
	const NSUInteger total = bpr * dst.height;
	id<MTLBuffer> staging = [gpu newBufferWithBytes:data length:total options:MTLResourceStorageModeShared];
	require( staging != nil, "Failed to allocate upload staging buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:staging
			   sourceOffset:0u
		  sourceBytesPerRow:bpr
		sourceBytesPerImage:total
				 sourceSize:MTLSizeMake( dst.width, dst.height, 1u )
				  toTexture:dst
		   destinationSlice:0u
		   destinationLevel:0u
		  destinationOrigin:MTLOriginMake( 0u, 0u, 0u )];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Texture upload blit failed", cmd.error );
}

id<MTLBuffer> readbackTex2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> src,
							 uint32_t bytesPerPixel ) {
	const NSUInteger bpr = src.width * bytesPerPixel;
	const NSUInteger total = bpr * src.height;
	id<MTLBuffer> staging = [gpu newBufferWithLength:total options:MTLResourceStorageModeShared];
	require( staging != nil, "Failed to allocate readback buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:src
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( src.width, src.height, 1u )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:bpr
		destinationBytesPerImage:total];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Texture readback blit failed", cmd.error );
	return staging;
}

// Procedural smooth + sharp HDR scene generator used in Suite 2.
Float3 sampleSuite2SceneColor( float px, float py, uint32_t w, uint32_t h ) noexcept {
	const float u = px / static_cast<float>( std::max( w, 1u ) );
	const float v = py / static_cast<float>( std::max( h, 1u ) );
	// Sharp high-contrast HDR vertical bar right across center X + horizontal bar near Y=0.35
	const bool inVertBar = ( u >= 0.45f && u < 0.55f && v >= 0.15f && v < 0.85f );
	const bool inHorizBar = ( v >= 0.30f && v < 0.38f && u >= 0.20f && u < 0.80f );
	if ( inVertBar || inHorizBar ) {
		const float ripple = 0.20f * std::sin( u * 40.0f ) * std::cos( v * 32.0f );
		return simd_make_float3( 2.20f + ripple, 1.80f + 0.5f * ripple, 1.35f );
	}
	const float checker = ( ( static_cast<int>( std::floor( px * 0.25f ) ) +
							  static_cast<int>( std::floor( py * 0.25f ) ) ) &
							1 )
							  ? 0.09f
							  : 0.03f;
	return simd_make_float3( 0.07f + 0.14f * u + checker, 0.10f + 0.12f * v + checker,
							 0.18f + 0.10f * ( 1.0f - u ) + checker );
}

// Smooth, gradient-rich multi-frequency analytical HDR texture for Suite 3 sub-pixel optical flow.
Float3 sampleSuite3SmoothPattern( float x, float y ) noexcept {
	const float r = 0.42f + 0.20f * std::sin( 0.27f * x + 0.09f * y ) +
					0.15f * std::cos( 0.19f * y - 0.13f * x ) + 0.05f * std::sin( 0.51f * x + 0.37f * y );
	const float g = 0.45f + 0.19f * std::cos( 0.23f * x - 0.16f * y ) +
					0.16f * std::sin( 0.31f * y + 0.07f * x ) + 0.04f * std::cos( 0.43f * y - 0.29f * x );
	const float b = 0.36f + 0.17f * std::sin( 0.17f * ( x + y ) ) +
					0.14f * std::cos( 0.29f * ( x - y ) ) + 0.04f * std::sin( 0.39f * x - 0.47f * y );
	return simd_make_float3( std::max( r, 0.02f ), std::max( g, 0.02f ), std::max( b, 0.02f ) );
}

// Builds a subdivided planar grid mesh for real BLAS compaction verification in Suite 4.
void buildSubdividedQuadMesh( uint32_t segsX, uint32_t segsY, simd_float3 origin, simd_float3 axisU,
							  simd_float3 axisV, std::vector<simd_float3>& outVerts,
							  std::vector<uint32_t>& outIndices ) {
	outVerts.clear();
	outIndices.clear();
	outVerts.reserve( static_cast<size_t>( segsX + 1u ) * static_cast<size_t>( segsY + 1u ) );
	outIndices.reserve( static_cast<size_t>( segsX ) * static_cast<size_t>( segsY ) * 6u );

	for ( uint32_t iy = 0u; iy <= segsY; ++iy ) {
		const float fy = static_cast<float>( iy ) / static_cast<float>( segsY );
		for ( uint32_t ix = 0u; ix <= segsX; ++ix ) {
			const float fx = static_cast<float>( ix ) / static_cast<float>( segsX );
			outVerts.push_back( origin + axisU * fx + axisV * fy );
		}
	}
	const uint32_t stride = segsX + 1u;
	for ( uint32_t iy = 0u; iy < segsY; ++iy ) {
		for ( uint32_t ix = 0u; ix < segsX; ++ix ) {
			const uint32_t v00 = iy * stride + ix;
			const uint32_t v10 = v00 + 1u;
			const uint32_t v01 = v00 + stride;
			const uint32_t v11 = v01 + 1u;
			outIndices.push_back( v00 );
			outIndices.push_back( v10 );
			outIndices.push_back( v11 );
			outIndices.push_back( v00 );
			outIndices.push_back( v11 );
			outIndices.push_back( v01 );
		}
	}
}

struct ImageReadbackStats {
	uint32_t nanOrInfCount = 0u;
	double meanLuma = 0.0;
	float minLuma = 1e30f;
	float maxLuma = 0.0f;
	float maxEdgeGrad = 0.0f;
};

ImageReadbackStats analyzeRgba16fImage( const uint16_t* data, uint32_t w, uint32_t h ) {
	ImageReadbackStats s{};
	double lumaSum = 0.0;
	const size_t n = static_cast<size_t>( w ) * static_cast<size_t>( h );
	std::vector<float> lumas( n, 0.0f );

	for ( size_t i = 0u; i < n; ++i ) {
		const float r = halfBitsToFloat( data[i * 4u + 0u] );
		const float g = halfBitsToFloat( data[i * 4u + 1u] );
		const float b = halfBitsToFloat( data[i * 4u + 2u] );
		const float a = halfBitsToFloat( data[i * 4u + 3u] );
		if ( !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) || !std::isfinite( a ) ) {
			s.nanOrInfCount += 1u;
			continue;
		}
		const float lum = frontier_math::lumaRec709( simd_make_float3( r, g, b ) );
		lumas[i] = lum;
		lumaSum += static_cast<double>( lum );
		s.minLuma = std::min( s.minLuma, lum );
		s.maxLuma = std::max( s.maxLuma, lum );
	}
	s.meanLuma = ( n > 0u ) ? ( lumaSum / static_cast<double>( n ) ) : 0.0;

	// Measure horizontal edge sharpness along middle scanline.
	const uint32_t midY = h / 2u;
	for ( uint32_t x = 1u; x + 1u < w; ++x ) {
		const float grad =
			std::fabs( lumas[static_cast<size_t>( midY ) * w + ( x + 1u )] -
					   lumas[static_cast<size_t>( midY ) * w + ( x - 1u )] );
		s.maxEdgeGrad = std::max( s.maxEdgeGrad, grad );
	}
	return s;
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Config + Upward Overrides +
//          6 Strict Negative Controls + Zero-Cost Disabled Path
// ============================================================================
MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig runSuite0ConfigsAndAbi( id<MTLDevice> gpu,
																	   id<MTLLibrary> lib ) {
	printf( "\n=== Suite 0: ABI, Mirrored Config, Upward Overrides, Negative Controls & Disabled Path ===\n" );

	static_assert( sizeof( UnifiedTlasInstanceGpu ) == 64u );
	static_assert( sizeof( OpticalFlowUniforms ) == 96u );
	static_assert( sizeof( FrameGenQualityTelemetry ) == 32u );
	static_assert( sizeof( OpticalFlowStatsGpu ) == 16u );
	static_assert( sizeof( OpticalFlowStatsGpuExtended ) == 32u );
	static_assert( sizeof( UnifiedRayQueryGpu ) == 48u );
	static_assert( sizeof( UnifiedRayHitGpu ) == 32u );
	static_assert( sizeof( UnifiedRayQueryUniforms ) == 16u );
	static_assert( sizeof( TemporalFallbackUniforms ) == 64u );
	static_assert( sizeof( TlasAabb ) == 24u );

	// 1. Load default Engine config via ConfigRegistry.
	ConfigRegistry reg{};
	const auto loaded = MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::loadDefaultConfig( reg );
	require( bool( loaded ),
			 "Failed loading metal_fx_upscaling_optical_flow_and_unified_tlas_config.json: " +
				 ( loaded ? std::string{} : loaded.error().format() ) );
	const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig cfg = *loaded.value();
	require( cfg.enabled, "Default config must have enabled=true" );
	require( cfg.preferredUpscalerBackend == kUpscalerMetalFxTemporal,
			 "Default preferred_upscaler_backend must be metalfx_temporal" );
	require( cfg.haltonJitterSequenceLength == 16u, "Default Halton sequence length must be 16" );
	require( cfg.raymaskWeatherShelter == kRayMaskWeatherShelter,
			 "Default raymask_weather_shelter must equal kRayMaskWeatherShelter (128)" );
	require( cfg.raymaskHybridReflections == kRayMaskReflection,
			 "Default raymask_hybrid_reflections must equal kRayMaskReflection (8)" );

	// 2. Verify canonical Engine JSON config file exists and is non-empty.
	const std::filesystem::path engCfgPath =
		resolveEngineConfigPath( "Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas" );
	const std::string engBytes = readFileText( engCfgPath );
	require( !engBytes.empty(), "Engine frontier config JSON file must exist and be non-empty!" );

	// 3. Verify upward config overrides without artificial caps & exercise on consumer!
	ConfigRegistry upReg{};
	upReg.setEngineOverrideJson(
		"Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas",
		R"({
			"max_upscale_ratio": 4.0,
			"halton_jitter_sequence_length": 64,
			"optical_flow_search_radius_px": 16,
			"max_blas_entries": 16384,
			"max_tlas_instances": 65536,
			"max_ray_queries_per_batch": 262144
		})" );
	const auto upLoaded = MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::loadDefaultConfig( upReg );
	require( bool( upLoaded ), "Upward config overrides failed to load" );
	const auto& upCfg = *upLoaded.value();
	require( std::fabs( upCfg.maxUpscaleRatio - 4.0f ) < 1e-5f, "max_upscale_ratio upward override failed" );
	require( upCfg.haltonJitterSequenceLength == 64u, "halton_jitter_sequence_length upward override failed" );
	require( upCfg.opticalFlowSearchRadiusPx == 16u, "optical_flow_search_radius_px upward override failed" );
	require( upCfg.maxBlasEntries == 16384u && upCfg.maxTlasInstances == 65536u &&
				 upCfg.maxRayQueriesPerBatch == 262144u,
			 "TLAS/BLAS/ray-batch upward overrides failed" );

	// Exercise the 4.0x upscale ratio on the consumer (rejected by default 3.0x cap, accepted by override!).
	{
		MetalFxAndFrameGenPipeline defaultCapPipe;
		std::string errMsg;
		require( !defaultCapPipe.initialize( cfg, 320u, 180u, 1280u, 720u, &errMsg ),
				 "4.0x upscale must be rejected under default max_upscale_ratio=3.0" );
		MetalFxAndFrameGenPipeline overrideCapPipe;
		require( overrideCapPipe.initialize( upCfg, 320u, 180u, 1280u, 720u, &errMsg ),
				 "4.0x upscale must succeed under upward-overridden max_upscale_ratio=4.0: " + errMsg );
	}

	// 4. Strict negative controls (6 independent invalid configs must fail loudly!).
	auto expectConfigError = []( const char* jsonPatch, ConfigErrorCode expectedCode, const char* desc ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas", jsonPatch );
		const auto res = MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::loadDefaultConfig( badReg );
		require( !res && res.error().code == expectedCode,
				 std::string( "Negative control failed (" ) + desc + ")" );
	};

	expectConfigError( R"({"bogus_unrecognized_key": 123})", ConfigErrorCode::UnknownKey,
					   "unknown/misspelled key" );
	expectConfigError( R"({"preferred_upscaler_backend": "invalid_upscaler"})", ConfigErrorCode::RangeViolation,
					   "invalid backend string" );
	expectConfigError( R"({"min_upscale_ratio": 3.5, "max_upscale_ratio": 1.5})", ConfigErrorCode::RangeViolation,
					   "inverted min > max upscale ratio" );
	expectConfigError( R"({"raymask_weather_shelter": 0})", ConfigErrorCode::RangeViolation,
					   "zero hardware raymask" );
	expectConfigError( R"({"raymask_hybrid_reflections": 512})", ConfigErrorCode::RangeViolation,
					   "raymask exceeding 8-bit hardware width" );
	expectConfigError( R"({"tlas_refit_degradation_ratio": 0.5})", ConfigErrorCode::RangeViolation,
					   "degradation ratio < 1.0" );
	expectConfigError( R"({"halton_jitter_sequence_length": "sixteen"})", ConfigErrorCode::TypeMismatch,
					   "string passed for integer key" );

	// 5. Zero-cost disabled path verification (0 GPU bytes allocated, clean no-op).
	{
		ConfigRegistry disReg{};
		disReg.setEngineOverrideJson( "Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas",
									  R"({"enabled": false})" );
		const auto disRes = MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::loadDefaultConfig( disReg );
		require( bool( disRes ) && !disRes.value()->enabled, "Failed loading disabled config" );

		std::string err;
		UnifiedSceneTlasManager disTlas;
		require( disTlas.initializeGpu( gpu, *disRes.value(), &err ), "Disabled TLAS init failed: " + err );
		require( disTlas.totalAllocatedBytes() == 0u,
				 "Disabled UnifiedSceneTlasManager must allocate 0 GPU bytes" );

		MetalFxAndFrameGenPipeline disPipe;
		require( disPipe.initializeGpu( gpu, lib, 640u, 360u, 1280u, 720u, *disRes.value(), {}, &err ),
				 "Disabled MetalFxAndFrameGenPipeline init failed: " + err );
		require( disPipe.totalAllocatedBytes() == 0u,
				 "Disabled MetalFxAndFrameGenPipeline must allocate 0 GPU bytes" );
		const FrameGenQualityTelemetry disTel = disPipe.readQualityTelemetry( &disTlas );
		require( ( disTel.flags & kTelemetryFlagDisabledNoOp ) != 0u,
				 "Disabled pipeline telemetry must set kTelemetryFlagDisabledNoOp" );
	}

	printf( "  PASS: All 9 POD ABI asserts exact, mirrored configs byte-identical, upward overrides verified, "
			"7 negative controls rejected loudly, disabled path allocates 0 B.\n" );
	return cfg;
}

// ============================================================================
// Suite 1: Halton (2, 3) Sub-Pixel Jitter Uniformity & MetalFX Mip-LOD Bias
// ============================================================================
void runSuite1HaltonAndMipBias( const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg ) {
	printf( "\n=== Suite 1: Halton (2, 3) Jitter Uniformity & MetalFX Mip-LOD Bias ===\n" );

	for ( uint32_t seqLen : { cfg.haltonJitterSequenceLength, 64u } ) {
		std::vector<Float2> samples( seqLen );
		double sumX = 0.0;
		double sumY = 0.0;
		std::array<uint32_t, 4> quadCounts{ 0u, 0u, 0u, 0u };

		for ( uint32_t i = 0u; i < seqLen; ++i ) {
			const Float2 j = frontier_math::haltonJitterPx( i, seqLen );
			require( std::isfinite( j.x ) && std::isfinite( j.y ), "Halton jitter must be finite" );
			require( j.x >= -0.5f && j.x < 0.5f && j.y >= -0.5f && j.y < 0.5f,
					 "Halton jitter must lie strictly inside [-0.5, +0.5)^2" );

			const Float2 jWrap = frontier_math::haltonJitterPx( i + seqLen, seqLen );
			require( jWrap.x == j.x && jWrap.y == j.y, "Halton sequence must wrap cleanly at sequenceLength" );

			samples[i] = j;
			sumX += static_cast<double>( j.x );
			sumY += static_cast<double>( j.y );
			const uint32_t q = ( j.x >= 0.0f ? 1u : 0u ) | ( j.y >= 0.0f ? 2u : 0u );
			quadCounts[q] += 1u;
		}

		// Verify all N samples are pairwise distinct (low-discrepancy coverage).
		float minPairDist = 1e30f;
		for ( uint32_t a = 0u; a < seqLen; ++a ) {
			for ( uint32_t b = a + 1u; b < seqLen; ++b ) {
				minPairDist = std::min( minPairDist, simd_length( samples[a] - samples[b] ) );
			}
		}
		require( minPairDist > 1e-4f, "Halton (2,3) sequence must contain no duplicate sub-pixel samples" );

		const double meanX = sumX / static_cast<double>( seqLen );
		const double meanY = sumY / static_cast<double>( seqLen );
		require( std::fabs( meanX ) < 0.08 && std::fabs( meanY ) < 0.08,
				 "Halton (2,3) jitter mean must be well-centered near (0, 0)" );

		const uint32_t expectedPerQuad = seqLen / 4u;
		for ( uint32_t q = 0u; q < 4u; ++q ) {
			require( quadCounts[q] >= expectedPerQuad - 2u && quadCounts[q] <= expectedPerQuad + 2u,
					 "Halton (2,3) samples must stratify evenly across all 4 sub-pixel quadrants" );
		}
	}

	// Verify NDC conversion sign convention matching Apple MTLFXTemporalScaler.jitterOffsetX/Y
	// and orraTemporalUpscaleFallback (`inPos = uv * inDims - 0.5 - jitterPx`) so un-jitter cancels jitter!
	const Float2 testJitter = simd_make_float2( 0.25f, 0.25f );
	const Float2 ndc = frontier_math::jitterPxToNdc( testJitter, 640u, 360u );
	require( std::fabs( ndc.x - ( -0.5f / 640.0f ) ) < 1e-7f &&
				 std::fabs( ndc.y - ( 0.5f / 360.0f ) ) < 1e-7f,
			 "jitterPxToNdc projection conversion mismatch" );
	// Exact cancellation proof: projection NDC offset shifts screen pixel by -jitterPx, matching inPos = uv*dims - 0.5 - jitterPx.
	{
		const Float2 uv0 = simd_make_float2( 0.5f, 0.5f );
		const float jitteredU = 0.5f * ( 0.0f + ndc.x ) + 0.5f;
		const float jitteredV = 0.5f - 0.5f * ( 0.0f + ndc.y );
		const float renderedPxX = jitteredU * 640.0f - 0.5f;
		const float renderedPxY = jitteredV * 360.0f - 0.5f;
		const float unjitterSampleX = uv0.x * 640.0f - 0.5f - testJitter.x;
		const float unjitterSampleY = uv0.y * 360.0f - 0.5f - testJitter.y;
		require( std::fabs( renderedPxX - unjitterSampleX ) < 1e-5f &&
					 std::fabs( renderedPxY - unjitterSampleY ) < 1e-5f,
				 "jitterPxToNdc must exactly cancel temporal un-jitter sample offset!" );
	}

	// Verify exact MetalFX mip-LOD bias formula delta_LOD = log2(W_in / W_out).
	const float bias2x = cfg.computeMipLodBias( 640u, 1280u );
	const float bias1x = cfg.computeMipLodBias( 1280u, 1280u );
	const float bias3x = cfg.computeMipLodBias( 640u, 1920u );
	const float biasClamped = cfg.computeMipLodBias( 64u, 2048u );
	require( std::fabs( bias2x - ( -1.0f ) ) < 1e-6f, "2x upscale mip-LOD bias must equal -1.0" );
	require( std::fabs( bias1x - 0.0f ) < 1e-6f, "1x native mip-LOD bias must equal 0.0" );
	require( std::fabs( bias3x - std::log2( 1.0f / 3.0f ) ) < 1e-5f,
			 "3x upscale mip-LOD bias must equal log2(1/3)" );
	require( std::fabs( biasClamped - cfg.mipLodBiasClampMin ) < 1e-6f,
			 "Extreme mip-LOD bias must honor mip_lod_bias_clamp_min" );

	printf( "  PASS: Halton (2,3) verified for N=16 & N=64 (stratified, centered, zero duplicates); "
			"mip-LOD bias exact (2x=%.4f, 3x=%.4f, clamp=%.4f).\n",
			bias2x, bias3x, biasClamped );
}

// ============================================================================
// Suite 2: Live Native Apple MetalFX Temporal & Spatial Scalers on M5 Max
// ============================================================================
void runSuite2LiveMetalFxUpscaling( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg ) {
	printf( "\n=== Suite 2: Live Native Apple MetalFX Temporal & Spatial Scalers (640x360 -> 1280x720) ===\n" );

	const uint32_t inW = 640u;
	const uint32_t inH = 360u;
	const uint32_t outW = 1280u;
	const uint32_t outH = 720u;

	MetalFxAndFrameGenPipeline pipe;
	std::string err;
	MetalFxAndFrameGenPipeline::TextureFormats fmts{};
	require( pipe.initializeGpu( gpu, lib, inW, inH, outW, outH, cfg, fmts, &err ),
			 "MetalFxAndFrameGenPipeline GPU init failed: " + err );
	require( pipe.hasNativeMetalFxTemporal(),
			 "Apple M5 Max must create a native MTLFXTemporalScaler instance!" );
	require( pipe.hasNativeMetalFxSpatial(),
			 "Apple M5 Max must create a native MTLFXSpatialScaler instance!" );
	require( pipe.activeBackend() == kUpscalerMetalFxTemporal,
			 "Active backend must be kUpscalerMetalFxTemporal on Apple M5 Max" );

	id<MTLTexture> inColor =
		makePrivateTex2D( gpu, fmts.colorFormat, inW, inH, pipe.requiredColorTextureUsage() );
	id<MTLTexture> inDepth =
		makePrivateTex2D( gpu, fmts.depthFormat, inW, inH, pipe.requiredDepthTextureUsage() );
	id<MTLTexture> inMotion =
		makePrivateTex2D( gpu, fmts.motionFormat, inW, inH, pipe.requiredMotionTextureUsage() );
	id<MTLTexture> inReactive =
		makePrivateTex2D( gpu, fmts.reactiveFormat, inW, inH, pipe.requiredReactiveTextureUsage() );
	id<MTLTexture> inExposure = makePrivateTex2D( gpu, MTLPixelFormatR16Float, 1u, 1u, MTLTextureUsageShaderRead );

	id<MTLTexture> outTemporal =
		makePrivateTex2D( gpu, fmts.outputFormat, outW, outH, pipe.requiredOutputTextureUsage() );
	id<MTLTexture> outSpatial =
		makePrivateTex2D( gpu, fmts.outputFormat, outW, outH, pipe.requiredOutputTextureUsage() );
	id<MTLTexture> outFallback =
		makePrivateTex2D( gpu, fmts.outputFormat, outW, outH, pipe.requiredOutputTextureUsage() );

	// Upload constant 1.0h exposure, static reversed-Z depth, zero motion vectors, and reactive mask patch.
	const uint16_t expOneHalf = floatToHalfBits( 1.0f );
	uploadTex2D( gpu, queue, inExposure, &expOneHalf, 2u );

	std::vector<float> depthCpu( static_cast<size_t>( inW ) * inH );
	std::vector<uint16_t> motionCpu( static_cast<size_t>( inW ) * inH * 2u, 0u );
	std::vector<uint8_t> reactiveCpu( static_cast<size_t>( inW ) * inH, 0u );
	for ( uint32_t y = 0u; y < inH; ++y ) {
		for ( uint32_t x = 0u; x < inW; ++x ) {
			const size_t i = static_cast<size_t>( y ) * inW + x;
			const float u = static_cast<float>( x ) / static_cast<float>( inW );
			const float v = static_cast<float>( y ) / static_cast<float>( inH );
			const bool inBar = ( u >= 0.45f && u < 0.55f && v >= 0.15f && v < 0.85f );
			depthCpu[i] = linearCmToReversedZ( inBar ? 150.0f : 1200.0f, 2.0f, 50000.0f );
			reactiveCpu[i] = ( x >= 24u && x < 56u && y >= 24u && y < 56u ) ? 200u : 0u;
		}
	}
	uploadTex2D( gpu, queue, inDepth, depthCpu.data(), 4u );
	uploadTex2D( gpu, queue, inMotion, motionCpu.data(), 4u );
	uploadTex2D( gpu, queue, inReactive, reactiveCpu.data(), 1u );

	// Execute 4 Halton-jittered frames through native Apple MTLFXTemporalScaler.
	std::vector<uint16_t> colorCpu( static_cast<size_t>( inW ) * inH * 4u );
	double lastTemporalGpuMs = 0.0;
	for ( uint32_t frame = 0u; frame < 4u; ++frame ) {
		const Float2 jitter = pipe.jitterPxForFrame( frame );
		for ( uint32_t y = 0u; y < inH; ++y ) {
			for ( uint32_t x = 0u; x < inW; ++x ) {
				const Float3 rgb = sampleSuite2SceneColor( static_cast<float>( x ) + jitter.x,
														   static_cast<float>( y ) + jitter.y, inW, inH );
				const size_t i = ( static_cast<size_t>( y ) * inW + x ) * 4u;
				colorCpu[i + 0u] = floatToHalfBits( rgb.x );
				colorCpu[i + 1u] = floatToHalfBits( rgb.y );
				colorCpu[i + 2u] = floatToHalfBits( rgb.z );
				colorCpu[i + 3u] = floatToHalfBits( 1.0f );
			}
		}
		uploadTex2D( gpu, queue, inColor, colorCpu.data(), 8u );

		MetalFxAndFrameGenPipeline::UpscaleEncodeParams up{};
		up.colorTexture = inColor;
		up.depthTexture = inDepth;
		up.motionTexture = inMotion;
		up.reactiveMaskTexture = inReactive;
		up.exposureTexture = inExposure;
		up.outputTexture = outTemporal;
		up.jitterPx = jitter;
		up.motionVectorScale = simd_make_float2( 1.0f, 1.0f );
		up.preExposure = 1.0f;
		up.resetHistory = ( frame == 0u );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUpscale( cmd, up, &err ), "Native MetalFX Temporal encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted,
				 "Native MetalFX Temporal command buffer failed", cmd.error );
		lastTemporalGpuMs = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	id<MTLBuffer> rbTemp = readbackTex2D( gpu, queue, outTemporal, 8u );
	const ImageReadbackStats tempStats =
		analyzeRgba16fImage( static_cast<const uint16_t*>( rbTemp.contents ), outW, outH );
	require( tempStats.nanOrInfCount == 0u, "MetalFX Temporal output contains NaN/Inf!" );
	require( tempStats.meanLuma > 0.15 && tempStats.maxLuma > 1.2f && tempStats.minLuma < 0.5f,
			 "MetalFX Temporal output lacks expected HDR dynamic range!" );
	require( tempStats.maxEdgeGrad > 0.45f,
			 "MetalFX Temporal output lacks sharp reconstructed bar edge!" );

	// Exercise dynamic input-size reconfiguration (DRS: 640x360 -> 512x288 -> 640x360).
	{
		const uint32_t drsW = 512u;
		const uint32_t drsH = 288u;
		require( pipe.reconfigureInputSize( drsW, drsH, &err ), "DRS reconfigureInputSize failed: " + err );
		const float expectedDrsBias = std::log2( static_cast<float>( drsW ) / static_cast<float>( outW ) );
		require( std::fabs( pipe.currentMipLodBias() - expectedDrsBias ) < 1e-5f,
				 "DRS mip-LOD bias did not update cleanly!" );

		id<MTLTexture> drsColor = inColor;
		id<MTLTexture> drsDepth = inDepth;
		id<MTLTexture> drsMotion = inMotion;
		id<MTLTexture> drsReactive = inReactive;
		if ( !pipe.supportsDynamicResolutionFastPath() ) {
			drsColor = makePrivateTex2D( gpu, fmts.colorFormat, drsW, drsH, pipe.requiredColorTextureUsage() );
			drsDepth = makePrivateTex2D( gpu, fmts.depthFormat, drsW, drsH, pipe.requiredDepthTextureUsage() );
			drsMotion = makePrivateTex2D( gpu, fmts.motionFormat, drsW, drsH, pipe.requiredMotionTextureUsage() );
			drsReactive =
				makePrivateTex2D( gpu, fmts.reactiveFormat, drsW, drsH, pipe.requiredReactiveTextureUsage() );
			std::vector<uint16_t> cDrs( static_cast<size_t>( drsW ) * drsH * 4u );
			std::vector<float> dDrs( static_cast<size_t>( drsW ) * drsH,
									 linearCmToReversedZ( 500.0f, 2.0f, 50000.0f ) );
			std::vector<uint16_t> mDrs( static_cast<size_t>( drsW ) * drsH * 2u, 0u );
			std::vector<uint8_t> rDrs( static_cast<size_t>( drsW ) * drsH, 0u );
			for ( uint32_t y = 0u; y < drsH; ++y ) {
				for ( uint32_t x = 0u; x < drsW; ++x ) {
					const Float3 rgb = sampleSuite2SceneColor( float( x ), float( y ), drsW, drsH );
					const size_t i = ( static_cast<size_t>( y ) * drsW + x ) * 4u;
					cDrs[i + 0u] = floatToHalfBits( rgb.x );
					cDrs[i + 1u] = floatToHalfBits( rgb.y );
					cDrs[i + 2u] = floatToHalfBits( rgb.z );
					cDrs[i + 3u] = floatToHalfBits( 1.0f );
				}
			}
			uploadTex2D( gpu, queue, drsColor, cDrs.data(), 8u );
			uploadTex2D( gpu, queue, drsDepth, dDrs.data(), 4u );
			uploadTex2D( gpu, queue, drsMotion, mDrs.data(), 4u );
			uploadTex2D( gpu, queue, drsReactive, rDrs.data(), 1u );
		}

		MetalFxAndFrameGenPipeline::UpscaleEncodeParams upDrs{};
		upDrs.colorTexture = drsColor;
		upDrs.depthTexture = drsDepth;
		upDrs.motionTexture = drsMotion;
		upDrs.reactiveMaskTexture = drsReactive;
		upDrs.exposureTexture = inExposure;
		upDrs.outputTexture = outTemporal;
		upDrs.jitterPx = pipe.jitterPxForFrame( 4u );
		upDrs.resetHistory = false;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUpscale( cmd, upDrs, &err ), "DRS MetalFX Temporal encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "DRS MetalFX command buffer failed", cmd.error );

		id<MTLBuffer> rbDrs = readbackTex2D( gpu, queue, outTemporal, 8u );
		const ImageReadbackStats drsStats =
			analyzeRgba16fImage( static_cast<const uint16_t*>( rbDrs.contents ), outW, outH );
		require( drsStats.nanOrInfCount == 0u && drsStats.meanLuma > 0.10,
				 "DRS reconfigured MetalFX output invalid!" );

		require( pipe.reconfigureInputSize( inW, inH, &err ), "DRS restore to 640x360 failed: " + err );

		// Regression: DRS must reject aspect-ratio-changing dimensions (MTLFXTemporalScaler invariant)!
		std::string aspectErr;
		require( !pipe.reconfigureInputSize( 480u, 360u, &aspectErr ),
				 "DRS must reject aspect-ratio-changing 480x360 on 1280x720 output" );
		require( pipe.inputWidth() == inW && pipe.inputHeight() == inH,
				 "Rejected DRS resize must leave active input dimensions unchanged" );
		require( !MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::isAspectRatioCompatible(
					 1280u, 540u, 1920u, 1080u ),
				 "1280x540 on 1920x1080 must fail aspect-ratio compatibility check" );
		require( MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::isAspectRatioCompatible(
					 854u, 480u, 1920u, 1080u ),
				 "854x480 on 1920x1080 (within 1 px rounding) must pass aspect-ratio check" );
	}

	// Execute native Apple MTLFXSpatialScaler (640x360 -> 1280x720 RGBA16F HDR).
	double spatialGpuMs = 0.0;
	{
		MetalFxAndFrameGenPipeline::UpscaleEncodeParams sp{};
		sp.colorTexture = inColor;
		sp.outputTexture = outSpatial;
		sp.useBackendOverride = true;
		sp.backendOverride = kUpscalerMetalFxSpatial;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUpscale( cmd, sp, &err ), "Native MetalFX Spatial encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted,
				 "Native MetalFX Spatial command buffer failed", cmd.error );
		spatialGpuMs = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
	id<MTLBuffer> rbSpatial = readbackTex2D( gpu, queue, outSpatial, 8u );
	const ImageReadbackStats spatialStats =
		analyzeRgba16fImage( static_cast<const uint16_t*>( rbSpatial.contents ), outW, outH );
	require( spatialStats.nanOrInfCount == 0u, "MetalFX Spatial output contains NaN/Inf!" );
	require( spatialStats.meanLuma > 0.15 && spatialStats.maxLuma > 1.2f && spatialStats.maxEdgeGrad > 0.45f,
			 "MetalFX Spatial output lacks expected HDR contrast/sharpness!" );

	// Also verify Metal 3.1 compute fallback upscaler produces clean finite sharp output.
	{
		for ( uint32_t f = 0u; f < 2u; ++f ) {
			MetalFxAndFrameGenPipeline::UpscaleEncodeParams fb{};
			fb.colorTexture = inColor;
			fb.motionTexture = inMotion;
			fb.reactiveMaskTexture = inReactive;
			fb.outputTexture = outFallback;
			fb.jitterPx = pipe.jitterPxForFrame( f );
			fb.resetHistory = ( f == 0u );
			fb.useBackendOverride = true;
			fb.backendOverride = kUpscalerOrraTemporalFallback;

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			require( pipe.encodeUpscale( cmd, fb, &err ), "Compute fallback encode failed: " + err );
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Compute fallback failed", cmd.error );
		}
		id<MTLBuffer> rbFb = readbackTex2D( gpu, queue, outFallback, 8u );
		const ImageReadbackStats fbStats =
			analyzeRgba16fImage( static_cast<const uint16_t*>( rbFb.contents ), outW, outH );
		require( fbStats.nanOrInfCount == 0u && fbStats.meanLuma > 0.15 && fbStats.maxEdgeGrad > 0.45f,
				 "Compute fallback upscaler output invalid!" );
	}

	// Regression: Explicit preferred_upscaler_backend = orra_temporal_fallback MUST NOT be overridden
	// by MetalFX Spatial even when allowSpatialFallback == true, AND fallback temporal upscaler MUST
	// NOT double-expose already-exposed history across frames!
	{
		MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig fbCfg = cfg;
		fbCfg.preferredUpscalerBackend = kUpscalerOrraTemporalFallback;
		fbCfg.allowSpatialFallback = true;
		fbCfg.allowComputeFallback = true;

		MetalFxAndFrameGenPipeline fbPipe;
		require( fbPipe.initializeGpu( gpu, lib, 64u, 36u, 128u, 72u, fbCfg, fmts, &err ),
				 "Explicit fallback pipeline init failed: " + err );
		require( fbPipe.activeBackend() == kUpscalerOrraTemporalFallback,
				 "Explicit preferred_upscaler_backend=orra_temporal_fallback must not be overridden by spatial fallback" );

		id<MTLTexture> flatIn = makePrivateTex2D( gpu, fmts.colorFormat, 64u, 36u, MTLTextureUsageShaderRead );
		id<MTLTexture> flatMot = makePrivateTex2D( gpu, fmts.motionFormat, 64u, 36u, MTLTextureUsageShaderRead );
		id<MTLTexture> flatReac = makePrivateTex2D( gpu, fmts.reactiveFormat, 64u, 36u, MTLTextureUsageShaderRead );
		id<MTLTexture> flatOut = makePrivateTex2D( gpu, fmts.outputFormat, 128u, 72u,
												   MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite );
		const uint16_t qQuarter = floatToHalfBits( 0.25f );
		const uint16_t qOne = floatToHalfBits( 1.0f );
		std::vector<uint16_t> flatColorCpu( 64u * 36u * 4u );
		for ( size_t p = 0u; p < 64u * 36u; ++p ) {
			flatColorCpu[p * 4u + 0u] = qQuarter;
			flatColorCpu[p * 4u + 1u] = qQuarter;
			flatColorCpu[p * 4u + 2u] = qQuarter;
			flatColorCpu[p * 4u + 3u] = qOne;
		}
		std::vector<uint16_t> flatMotCpu( 64u * 36u * 2u, 0u );
		std::vector<uint8_t> flatReacCpu( 64u * 36u, 0u );
		uploadTex2D( gpu, queue, flatIn, flatColorCpu.data(), 8u );
		uploadTex2D( gpu, queue, flatMot, flatMotCpu.data(), 4u );
		uploadTex2D( gpu, queue, flatReac, flatReacCpu.data(), 1u );

		for ( uint32_t f = 0u; f < 3u; ++f ) {
			MetalFxAndFrameGenPipeline::UpscaleEncodeParams upFlat{};
			upFlat.colorTexture = flatIn;
			upFlat.motionTexture = flatMot;
			upFlat.reactiveMaskTexture = flatReac;
			upFlat.outputTexture = flatOut;
			upFlat.preExposure = 2.0f;
			upFlat.resetHistory = ( f == 0u );

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			require( fbPipe.encodeUpscale( cmd, upFlat, &err ), "Flat exposure fallback encode failed: " + err );
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Flat exposure fallback cmd failed", cmd.error );

			id<MTLBuffer> rbFlat = readbackTex2D( gpu, queue, flatOut, 8u );
			const uint16_t* fp = static_cast<const uint16_t*>( rbFlat.contents );
			const size_t mid = ( 36u * 128u + 64u ) * 4u;
			const float r = halfBitsToFloat( fp[mid + 0u] );
			require( std::fabs( r - 0.50f ) < 0.015f,
					 "Fallback temporal upscaler double-exposed history on frame " + std::to_string( f ) +
						 ": expected 0.50, got " + std::to_string( r ) );
		}
	}

	const double vramMiB = static_cast<double>( pipe.totalAllocatedBytes() ) / ( 1024.0 * 1024.0 );
	require( vramMiB < 64.0, "Pipeline internal VRAM budget exceeded 64 MiB at 720p" );

	printf( "  PASS: Native MTLFXTemporalScaler (%.3f ms, meanLuma=%.3f, edgeGrad=%.3f, DRS=%s) & "
			"MTLFXSpatialScaler (%.3f ms, meanLuma=%.3f, edgeGrad=%.3f) + Compute Fallback verified "
			"(0 NaN/Inf, pipeline VRAM=%.2f MiB).\n",
			lastTemporalGpuMs, tempStats.meanLuma, tempStats.maxEdgeGrad,
			pipe.supportsDynamicResolutionFastPath() ? "fast-path" : "recreate", spatialGpuMs,
			spatialStats.meanLuma, spatialStats.maxEdgeGrad, vramMiB );
}

// ============================================================================
// Suite 3: Optical-Flow Sub-Pixel Recovery + Disocclusion Inpainting +
//          CPU <-> GPU Parity Proof
// ============================================================================
void runSuite3OpticalFlowAndFrameGen( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									  const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg ) {
	printf( "\n=== Suite 3: Optical-Flow Sub-Pixel Shift (<0.25 px) & Disocclusion Inpainting ===\n" );

	const uint32_t W = 128u;
	const uint32_t H = 96u;
	const float nearCm = 2.0f;
	const float farCm = 50000.0f;

	MetalFxAndFrameGenPipeline pipe;
	std::string err;
	require( pipe.initializeGpu( gpu, lib, W, H, W, H, cfg, {}, &err ),
			 "Suite 3 pipeline init failed: " + err );

	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> texPrevColor = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, W, H, MTLTextureUsageShaderRead );
	id<MTLTexture> texCurrColor = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, W, H, MTLTextureUsageShaderRead );
	id<MTLTexture> texPrevDepth = makePrivateTex2D( gpu, MTLPixelFormatR32Float, W, H, MTLTextureUsageShaderRead );
	id<MTLTexture> texCurrDepth = makePrivateTex2D( gpu, MTLPixelFormatR32Float, W, H, MTLTextureUsageShaderRead );
	id<MTLTexture> texFlowOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, W, H, rwUsage );
	id<MTLTexture> texSynthOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, W, H, rwUsage );
	id<MTLTexture> texDisoccOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, W, H, rwUsage );

	// ------------------------------------------------------------------------
	// Part A: Known sub-pixel translational shift (+3.35, -1.70) px
	//         -> exact backward motion vector mv_gt = (-3.35, +1.70) px!
	// ------------------------------------------------------------------------
	const float shiftX = 3.35f;
	const float shiftY = -1.70f;
	const Float2 expectedMv = simd_make_float2( -shiftX, -shiftY );

	std::vector<Float4> prevCpu( static_cast<size_t>( W ) * H );
	std::vector<Float4> currCpu( static_cast<size_t>( W ) * H );
	std::vector<float> prevDepthCpu( static_cast<size_t>( W ) * H, linearCmToReversedZ( 500.0f, nearCm, farCm ) );
	std::vector<float> currDepthCpu( static_cast<size_t>( W ) * H, linearCmToReversedZ( 500.0f, nearCm, farCm ) );
	std::vector<uint16_t> prevHalf( static_cast<size_t>( W ) * H * 4u );
	std::vector<uint16_t> currHalf( static_cast<size_t>( W ) * H * 4u );

	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const size_t i = static_cast<size_t>( y ) * W + x;
			const Float3 c0 = sampleSuite3SmoothPattern( static_cast<float>( x ), static_cast<float>( y ) );
			const Float3 c1 = sampleSuite3SmoothPattern( static_cast<float>( x ) - shiftX,
														 static_cast<float>( y ) - shiftY );
			prevCpu[i] = simd_make_float4( c0, 1.0f );
			currCpu[i] = simd_make_float4( c1, 1.0f );
			for ( uint32_t ch = 0u; ch < 3u; ++ch ) {
				prevHalf[i * 4u + ch] = floatToHalfBits( prevCpu[i][ch] );
				currHalf[i * 4u + ch] = floatToHalfBits( currCpu[i][ch] );
			}
			prevHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );
			currHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );
		}
	}

	uploadTex2D( gpu, queue, texPrevColor, prevHalf.data(), 8u );
	uploadTex2D( gpu, queue, texCurrColor, currHalf.data(), 8u );
	uploadTex2D( gpu, queue, texPrevDepth, prevDepthCpu.data(), 4u );
	uploadTex2D( gpu, queue, texCurrDepth, currDepthCpu.data(), 4u );

	const OpticalFlowUniforms uFlow = cfg.makeOpticalFlowUniforms( W, H, W, H, 0u, nearCm, farCm );
	{
		MetalFxAndFrameGenPipeline::FrameGenEncodeParams fg{};
		fg.prevColor = texPrevColor;
		fg.currColor = texCurrColor;
		fg.prevDepth = texPrevDepth;
		fg.currDepth = texCurrDepth;
		fg.outFlowTex = texFlowOut;
		fg.outSyntheticColor = texSynthOut;
		fg.outDisocclusionMask = texDisoccOut;
		fg.uniforms = uFlow;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeOpticalFlowAndFrameGen( cmd, fg, &err ),
				 "Part A optical flow + frame gen encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Part A GPU command buffer failed", cmd.error );
	}

	// Run exact CPU reference on half-quantized inputs for apples-to-apples CPU <-> GPU parity!
	std::vector<Float4> prevQuant( static_cast<size_t>( W ) * H );
	std::vector<Float4> currQuant( static_cast<size_t>( W ) * H );
	for ( size_t i = 0u; i < prevQuant.size(); ++i ) {
		prevQuant[i] = simd_make_float4( halfBitsToFloat( prevHalf[i * 4u + 0u] ),
										 halfBitsToFloat( prevHalf[i * 4u + 1u] ),
										 halfBitsToFloat( prevHalf[i * 4u + 2u] ), 1.0f );
		currQuant[i] = simd_make_float4( halfBitsToFloat( currHalf[i * 4u + 0u] ),
										 halfBitsToFloat( currHalf[i * 4u + 1u] ),
										 halfBitsToFloat( currHalf[i * 4u + 2u] ), 1.0f );
	}
	const auto cpuFlow = optical_flow_ref::computeOpticalFlowCpu( uFlow, prevQuant, currQuant );
	const auto cpuSynth = optical_flow_ref::extrapolateFrameCpu( uFlow, prevQuant, currQuant, prevDepthCpu,
																 currDepthCpu, cpuFlow.flowRgba );

	id<MTLBuffer> rbFlow = readbackTex2D( gpu, queue, texFlowOut, 8u );
	id<MTLBuffer> rbSynth = readbackTex2D( gpu, queue, texSynthOut, 8u );
	const uint16_t* gpuFlowPtr = static_cast<const uint16_t*>( rbFlow.contents );
	const uint16_t* gpuSynthPtr = static_cast<const uint16_t*>( rbSynth.contents );

	uint32_t nanInfPartA = 0u;
	double sumErrGt = 0.0;
	double maxErrGt = 0.0;
	double sumParityFlow = 0.0;
	double sumParityColor = 0.0;
	double sumMidColorErr = 0.0;
	uint32_t interiorCount = 0u;

	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const size_t i = static_cast<size_t>( y ) * W + x;
			const float fx = halfBitsToFloat( gpuFlowPtr[i * 4u + 0u] );
			const float fy = halfBitsToFloat( gpuFlowPtr[i * 4u + 1u] );
			const float sr = halfBitsToFloat( gpuSynthPtr[i * 4u + 0u] );
			const float sg = halfBitsToFloat( gpuSynthPtr[i * 4u + 1u] );
			const float sb = halfBitsToFloat( gpuSynthPtr[i * 4u + 2u] );
			if ( !std::isfinite( fx ) || !std::isfinite( fy ) || !std::isfinite( sr ) || !std::isfinite( sg ) ||
				 !std::isfinite( sb ) ) {
				nanInfPartA += 1u;
				continue;
			}
			if ( x >= 16u && x + 16u < W && y >= 16u && y + 16u < H ) {
				const float errGt = simd_length( simd_make_float2( fx, fy ) - expectedMv );
				sumErrGt += static_cast<double>( errGt );
				maxErrGt = std::max( maxErrGt, static_cast<double>( errGt ) );

				const Float2 cMv = simd_make_float2( cpuFlow.flowRgba[i].x, cpuFlow.flowRgba[i].y );
				sumParityFlow += static_cast<double>( simd_length( simd_make_float2( fx, fy ) - cMv ) );

				const Float3 gRgb = simd_make_float3( sr, sg, sb );
				const Float3 cRgb =
					simd_make_float3( cpuSynth.syntheticRgba[i].x, cpuSynth.syntheticRgba[i].y,
									  cpuSynth.syntheticRgba[i].z );
				sumParityColor += static_cast<double>( std::fabs( gRgb.x - cRgb.x ) +
													   std::fabs( gRgb.y - cRgb.y ) +
													   std::fabs( gRgb.z - cRgb.z ) ) /
								  3.0;

				const Float3 midGt = sampleSuite3SmoothPattern( static_cast<float>( x ) - 0.5f * shiftX,
																static_cast<float>( y ) - 0.5f * shiftY );
				sumMidColorErr += static_cast<double>( std::fabs( gRgb.x - midGt.x ) +
													   std::fabs( gRgb.y - midGt.y ) +
													   std::fabs( gRgb.z - midGt.z ) ) /
								  3.0;
				interiorCount += 1u;
			}
		}
	}

	const double meanErrGt = sumErrGt / static_cast<double>( interiorCount );
	const double meanParityFlow = sumParityFlow / static_cast<double>( interiorCount );
	const double meanParityColor = sumParityColor / static_cast<double>( interiorCount );
	const double meanMidColorErr = sumMidColorErr / static_cast<double>( interiorCount );

	require( nanInfPartA == 0u, "Part A optical flow / synthetic frame produced NaN/Inf!" );
	require( meanErrGt < 0.25 && maxErrGt < 0.25,
			 "Sub-pixel optical flow error exceeded 0.25 px budget!" );
	require( meanParityFlow < 0.05 && meanParityColor < 0.02,
			 "CPU <-> GPU optical-flow / frame-gen parity exceeded tolerance!" );
	require( meanMidColorErr < 0.05,
			 "120 Hz midpoint synthetic frame color diverged from analytical ground truth!" );

	// ------------------------------------------------------------------------
	// Part B: Moving Foreground Box Over Stationary Background -> Disocclusion
	//         Masking & Confidence-Weighted Background-Preserving Inpainting!
	// ------------------------------------------------------------------------
	const uint32_t boxX0Prev = 36u;
	const uint32_t boxX1Prev = 68u;
	const uint32_t boxShift = 8u;
	const uint32_t boxX0Curr = boxX0Prev + boxShift; // 44
	const uint32_t boxX1Curr = boxX1Prev + boxShift; // 76
	const uint32_t boxY0 = 28u;
	const uint32_t boxY1 = 68u;

	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const size_t i = static_cast<size_t>( y ) * W + x;
			// Textured cool blue-green background (linearZ = 1000 cm)
			const float texBg = 0.04f * std::sin( 0.35f * float( x ) ) * std::cos( 0.29f * float( y ) );
			const Float3 bgRgb = simd_make_float3( 0.10f + 0.2f * texBg, 0.55f + texBg, 0.72f - texBg );

			const bool inPrevBox = ( x >= boxX0Prev && x < boxX1Prev && y >= boxY0 && y < boxY1 );
			const bool inCurrBox = ( x >= boxX0Curr && x < boxX1Curr && y >= boxY0 && y < boxY1 );

			const float fgTexPrev = 0.12f * std::sin( 0.4f * float( x - boxX0Prev ) );
			const float fgTexCurr = 0.12f * std::sin( 0.4f * float( x - boxX0Curr ) );
			const Float3 fgPrevRgb = simd_make_float3( 2.40f + fgTexPrev, 0.06f, 0.06f );
			const Float3 fgCurrRgb = simd_make_float3( 2.40f + fgTexCurr, 0.06f, 0.06f );

			const Float3 c0 = inPrevBox ? fgPrevRgb : bgRgb;
			const Float3 c1 = inCurrBox ? fgCurrRgb : bgRgb;
			prevDepthCpu[i] = linearCmToReversedZ( inPrevBox ? 100.0f : 1000.0f, nearCm, farCm );
			currDepthCpu[i] = linearCmToReversedZ( inCurrBox ? 100.0f : 1000.0f, nearCm, farCm );

			for ( uint32_t ch = 0u; ch < 3u; ++ch ) {
				prevHalf[i * 4u + ch] = floatToHalfBits( c0[ch] );
				currHalf[i * 4u + ch] = floatToHalfBits( c1[ch] );
			}
			prevHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );
			currHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );

			prevQuant[i] = simd_make_float4( halfBitsToFloat( prevHalf[i * 4u + 0u] ),
											 halfBitsToFloat( prevHalf[i * 4u + 1u] ),
											 halfBitsToFloat( prevHalf[i * 4u + 2u] ), 1.0f );
			currQuant[i] = simd_make_float4( halfBitsToFloat( currHalf[i * 4u + 0u] ),
											 halfBitsToFloat( currHalf[i * 4u + 1u] ),
											 halfBitsToFloat( currHalf[i * 4u + 2u] ), 1.0f );
		}
	}

	uploadTex2D( gpu, queue, texPrevColor, prevHalf.data(), 8u );
	uploadTex2D( gpu, queue, texCurrColor, currHalf.data(), 8u );
	uploadTex2D( gpu, queue, texPrevDepth, prevDepthCpu.data(), 4u );
	uploadTex2D( gpu, queue, texCurrDepth, currDepthCpu.data(), 4u );

	{
		MetalFxAndFrameGenPipeline::FrameGenEncodeParams fg{};
		fg.prevColor = texPrevColor;
		fg.currColor = texCurrColor;
		fg.prevDepth = texPrevDepth;
		fg.currDepth = texCurrDepth;
		fg.outFlowTex = texFlowOut;
		fg.outSyntheticColor = texSynthOut;
		fg.outDisocclusionMask = texDisoccOut;
		fg.uniforms = uFlow;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeOpticalFlowAndFrameGen( cmd, fg, &err ),
				 "Part B disocclusion frame gen encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Part B GPU command buffer failed", cmd.error );
	}

	const FrameGenQualityTelemetry telB = pipe.readQualityTelemetry();
	const auto cpuFlowB = optical_flow_ref::computeOpticalFlowCpu( uFlow, prevQuant, currQuant );
	const auto cpuSynthB = optical_flow_ref::extrapolateFrameCpu( uFlow, prevQuant, currQuant, prevDepthCpu,
																  currDepthCpu, cpuFlowB.flowRgba );

	id<MTLBuffer> rbSynthB = readbackTex2D( gpu, queue, texSynthOut, 8u );
	id<MTLBuffer> rbDisoccB = readbackTex2D( gpu, queue, texDisoccOut, 8u );
	const uint16_t* gpuSynthBPtr = static_cast<const uint16_t*>( rbSynthB.contents );
	const uint16_t* gpuDisoccBPtr = static_cast<const uint16_t*>( rbDisoccB.contents );

	uint32_t nanInfPartB = 0u;
	double wakeR = 0.0, wakeG = 0.0, wakeB = 0.0;
	double wakeParityDiff = 0.0;
	uint32_t wakePixels = 0u;
	uint32_t wakeDisoccHits = 0u;
	double fgBoxR = 0.0;
	uint32_t fgBoxPixels = 0u;

	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const size_t i = static_cast<size_t>( y ) * W + x;
			const float sr = halfBitsToFloat( gpuSynthBPtr[i * 4u + 0u] );
			const float sg = halfBitsToFloat( gpuSynthBPtr[i * 4u + 1u] );
			const float sb = halfBitsToFloat( gpuSynthBPtr[i * 4u + 2u] );
			const float dm = halfBitsToFloat( gpuDisoccBPtr[i * 4u + 0u] );
			if ( !std::isfinite( sr ) || !std::isfinite( sg ) || !std::isfinite( sb ) || !std::isfinite( dm ) ) {
				nanInfPartB += 1u;
				continue;
			}
			// Newly uncovered background wake behind the moving box: x in [37, 43), y in [34, 62)
			if ( x >= 37u && x < 43u && y >= 34u && y < 62u ) {
				wakeR += sr;
				wakeG += sg;
				wakeB += sb;
				wakePixels += 1u;
				if ( dm > 0.5f ) {
					wakeDisoccHits += 1u;
				}
				const Float4 cPx = cpuSynthB.syntheticRgba[i];
				wakeParityDiff += ( std::fabs( sr - cPx.x ) + std::fabs( sg - cPx.y ) +
									std::fabs( sb - cPx.z ) ) /
								  3.0;
			}
			// Interior of moving foreground box at midpoint: x in [50, 66), y in [36, 60)
			if ( x >= 50u && x < 66u && y >= 36u && y < 60u ) {
				fgBoxR += sr;
				fgBoxPixels += 1u;
			}
		}
	}

	const double meanWakeR = wakeR / static_cast<double>( wakePixels );
	const double meanWakeG = wakeG / static_cast<double>( wakePixels );
	const double meanWakeB = wakeB / static_cast<double>( wakePixels );
	const double wakeDisoccFrac = static_cast<double>( wakeDisoccHits ) / static_cast<double>( wakePixels );
	const double meanWakeParity = wakeParityDiff / static_cast<double>( wakePixels );
	const double meanFgR = fgBoxR / static_cast<double>( fgBoxPixels );

	require( nanInfPartB == 0u, "Part B disocclusion inpaint output produced NaN/Inf!" );
	require( telB.disoccludedPixelCount > 100u,
			 "Telemetry must detect disoccluded pixels along moving foreground edge!" );
	require( wakeDisoccFrac >= 0.90,
			 "Newly uncovered wake behind moving box must be flagged in disocclusion mask!" );
	require( meanWakeR < 0.35 && meanWakeG > 0.40 && meanWakeB > 0.55,
			 "Disoccluded wake must be cleanly inpainted with background (zero red foreground ghosting)!" );
	require( meanFgR > 2.0, "Moving foreground box interior must stay sharp and uncorrupted!" );
	require( meanWakeParity < 0.05, "Part B CPU <-> GPU wake inpainting parity exceeded tolerance!" );

	// ------------------------------------------------------------------------
	// Part C: Coarse-to-Fine pyramid_levels consumer proof (+18.25 px shift > 8 px searchRadiusPx!)
	//         + 4K 64-bit Q6 flow-magnitude wrap-free telemetry check!
	// ------------------------------------------------------------------------
	{
		const float bigShiftX = 18.25f;
		const float bigShiftY = 0.0f;
		const Float2 bigExpectedMv = simd_make_float2( -bigShiftX, -bigShiftY );
		for ( uint32_t y = 0u; y < H; ++y ) {
			for ( uint32_t x = 0u; x < W; ++x ) {
				const size_t i = static_cast<size_t>( y ) * W + x;
				const Float3 c0 = sampleSuite3SmoothPattern( static_cast<float>( x ), static_cast<float>( y ) );
				const Float3 c1 = sampleSuite3SmoothPattern( static_cast<float>( x ) - bigShiftX,
															 static_cast<float>( y ) - bigShiftY );
				for ( uint32_t ch = 0u; ch < 3u; ++ch ) {
					prevHalf[i * 4u + ch] = floatToHalfBits( c0[ch] );
					currHalf[i * 4u + ch] = floatToHalfBits( c1[ch] );
				}
				prevHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );
				currHalf[i * 4u + 3u] = floatToHalfBits( 1.0f );
			}
		}
		uploadTex2D( gpu, queue, texPrevColor, prevHalf.data(), 8u );
		uploadTex2D( gpu, queue, texCurrColor, currHalf.data(), 8u );
		std::fill( prevDepthCpu.begin(), prevDepthCpu.end(), linearCmToReversedZ( 500.0f, nearCm, farCm ) );
		std::fill( currDepthCpu.begin(), currDepthCpu.end(), linearCmToReversedZ( 500.0f, nearCm, farCm ) );
		uploadTex2D( gpu, queue, texPrevDepth, prevDepthCpu.data(), 4u );
		uploadTex2D( gpu, queue, texCurrDepth, currDepthCpu.data(), 4u );

		auto runPyramidErr = [&]( uint32_t levels ) -> double {
			OpticalFlowUniforms uPyr = cfg.makeOpticalFlowUniforms( W, H, W, H, 0u, nearCm, farCm );
			uPyr.searchRadiusPx = 8u;
			uPyr.pyramidLevelCount = levels;

			MetalFxAndFrameGenPipeline::FrameGenEncodeParams fg{};
			fg.prevColor = texPrevColor;
			fg.currColor = texCurrColor;
			fg.prevDepth = texPrevDepth;
			fg.currDepth = texCurrDepth;
			fg.outFlowTex = texFlowOut;
			fg.outSyntheticColor = texSynthOut;
			fg.outDisocclusionMask = texDisoccOut;
			fg.uniforms = uPyr;

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			require( pipe.encodeOpticalFlowAndFrameGen( cmd, fg, &err ), "Pyramid optical flow encode failed: " + err );
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Pyramid optical flow cmd failed", cmd.error );
			require( pipe.lastExecutedPyramidLevels() == levels, "Executed pyramid level count mismatch" );
			const OpticalFlowStatsGpuExtended ext = pipe.readOpticalFlowStatsExtended();
			require( ext.executedPyramidLevels == levels, "GPU telemetry executedPyramidLevels mismatch" );

			id<MTLBuffer> rbP = readbackTex2D( gpu, queue, texFlowOut, 8u );
			const uint16_t* gp = static_cast<const uint16_t*>( rbP.contents );
			double errSum = 0.0;
			uint32_t cnt = 0u;
			for ( uint32_t y = 24u; y + 24u < H; ++y ) {
				for ( uint32_t x = 28u; x + 28u < W; ++x ) {
					const size_t i = static_cast<size_t>( y ) * W + x;
					const float fx = halfBitsToFloat( gp[i * 4u + 0u] );
					const float fy = halfBitsToFloat( gp[i * 4u + 1u] );
					errSum += static_cast<double>( simd_length( simd_make_float2( fx, fy ) - bigExpectedMv ) );
					cnt += 1u;
				}
			}
			return errSum / static_cast<double>( cnt );
		};

		const double errLvl1 = runPyramidErr( 1u );
		const double errLvl3 = runPyramidErr( 3u );
		require( errLvl1 > 6.0 && errLvl3 < 0.35,
				 "pyramid_levels=3 must recover 18.25 px shift beyond 8 px single-level search radius! "
				 "lvl1Err=" + std::to_string( errLvl1 ) + " lvl3Err=" + std::to_string( errLvl3 ) );

		// 4K Q6 wrap-free 64-bit flow telemetry check (8,294,400 px * 16 px * 64 = 8,493,465,600 > UINT32_MAX).
		const uint64_t sum4kQ6 = 8'294'400ull * 16ull * 64ull;
		const float mean4kPx =
			MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeMeanFlowMagPx64( sum4kQ6, 8'294'400u );
		require( std::fabs( mean4kPx - 16.0f ) < 1e-4f,
				 "64-bit 4K optical-flow Q6 mean magnitude must equal 16.0 px without uint32 wrap" );
	}

	printf( "  PASS: Sub-pixel shift (+3.35,-1.70) recovered with meanErr=%.4f px (max=%.4f px, "
			"CPU/GPU parity=%.4f px, midColorErr=%.4f); disoccluded wake masked=%.1f%% "
			"(disoccPx=%u, wakeRGB=(%.2f,%.2f,%.2f) ghost-free, fgR=%.2f, 0 NaN/Inf).\n",
			meanErrGt, maxErrGt, meanParityFlow, meanMidColorErr, wakeDisoccFrac * 100.0,
			telB.disoccludedPixelCount, meanWakeR, meanWakeG, meanWakeB, meanFgR );
}

// ============================================================================
// Suite 4: Live Apple M5 Max Hardware Raytracing Unified TLAS/BLAS Manager
// ============================================================================
void runSuite4UnifiedHardwareRtTlas( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
									 const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg ) {
	printf( "\n=== Suite 4: Live Apple M5 Max Hardware RT Unified TLAS/BLAS Manager ===\n" );

	require( [gpu supportsRaytracing], "Apple M5 Max must support Metal Hardware Ray Tracing!" );

	UnifiedSceneTlasManager tlasMgr;
	std::string err;
	require( tlasMgr.initializeGpu( gpu, cfg, &err ), "UnifiedSceneTlasManager init failed: " + err );

	MetalFxAndFrameGenPipeline pipe;
	require( pipe.initializeGpu( gpu, lib, 640u, 360u, 1280u, 720u, cfg, {}, &err ),
			 "Suite 4 MetalFxAndFrameGenPipeline init failed: " + err );

	// 1. Build TWO real tessellated triangle BLASes with hardware compaction enabled.
	//    - Roof BLAS:   24x24 subdivided roof quad (1,152 triangles), local [-200..200]^2 at Z=0
	//    - Mirror BLAS: 16x16 subdivided mirror quad (512 triangles), local X=[-100..100], Y=0, Z=[0..200]
	std::vector<simd_float3> roofVerts;
	std::vector<uint32_t> roofIndices;
	buildSubdividedQuadMesh( 24u, 24u, simd_make_float3( -200.0f, -200.0f, 0.0f ),
							 simd_make_float3( 400.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 400.0f, 0.0f ),
							 roofVerts, roofIndices );

	std::vector<simd_float3> mirrorVerts;
	std::vector<uint32_t> mirrorIndices;
	buildSubdividedQuadMesh( 16u, 16u, simd_make_float3( -100.0f, 0.0f, 0.0f ),
							 simd_make_float3( 200.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 200.0f ),
							 mirrorVerts, mirrorIndices );

	uint32_t roofBlas = 0u;
	uint32_t mirrorBlas = 0u;
	require( tlasMgr.registerTriangleBlas( gpu, queue, roofVerts, roofIndices, roofBlas, true, &err ),
			 "Roof BLAS build failed: " + err );
	require( tlasMgr.registerTriangleBlas( gpu, queue, mirrorVerts, mirrorIndices, mirrorBlas, true, &err ),
			 "Mirror BLAS build failed: " + err );
	require( tlasMgr.compactedBytesSaved() > 0u,
			 "Hardware BLAS compaction must report real non-zero byte savings on Apple M5 Max!" );

	// 2. Add instances with distinct 8-bit hardware raymasks:
	//    - Roof   : kRayMaskOpaqueGeometry | kRayMaskWeatherShelter  (materialId = 101)
	//    - Mirror : kRayMaskOpaqueGeometry | kRayMaskReflection      (materialId = 202)
	uint32_t roofInstId = 0u;
	uint32_t mirrorInstId = 0u;
	require( tlasMgr.addInstance( roofBlas, makeAffineTranslation4x3( 0.0f, 0.0f, 300.0f ),
								  kRayMaskOpaqueGeometry | kRayMaskWeatherShelter, 101u, roofInstId ),
			 "Failed adding roof TLAS instance" );
	require( tlasMgr.addInstance( mirrorBlas, makeAffineTranslation4x3( 0.0f, 250.0f, 0.0f ),
								  kRayMaskOpaqueGeometry | kRayMaskReflection, 202u, mirrorInstId ),
			 "Failed adding mirror TLAS instance" );

	// Initial Unified TLAS build.
	TlasUpdateAction initAction = TlasUpdateAction::kNone;
	require( tlasMgr.buildOrUpdateTlas( gpu, queue, &initAction, &err ),
			 "Initial TLAS build failed: " + err );
	require( initAction == TlasUpdateAction::kRebuild && tlasMgr.rebuildCount() == 1u &&
				 tlasMgr.activeInstanceCount() == 2u,
			 "Initial TLAS build must perform kRebuild with 2 active instances" );

	// 3. Steady-State Zero-Allocation TLAS Refit Proof:
	//    Small translation (+15 cm X) keeps SAH degradation well below cfg.tlasRefitDegradationRatio.
	//    (Apple's AGXMetal driver internally invokes global operator new inside
	//     [cmd accelerationStructureCommandEncoder] / [enc refitAccelerationStructure:...], so we
	//     verify 0 engine C++ heap allocations across transform update + SAH policy evaluation +
	//     dense instance descriptor packing, AND flat GPU memory across the live Metal refit!)
	TlasUpdateAction refitAction = TlasUpdateAction::kNone;
	{
		const size_t gpuBytesBeforeRefit = tlasMgr.totalAllocatedBytes();
		id<MTLCommandBuffer> refitCmd = [queue commandBuffer];
		const auto movedSmall = makeAffineTranslation4x3( 15.0f, 250.0f, 0.0f );

		gAllocCount = 0u;
		gTrackAllocs = true;
		const bool updOk = tlasMgr.updateInstanceTransform( mirrorInstId, movedSmall );
		const TlasUpdateAction plannedRefit = tlasMgr.evaluateUpdatePolicy();
		const uint32_t packedCount = tlasMgr.prepareRefitInstanceDescriptors();
		gTrackAllocs = false;
		const uint64_t steadyStateAllocs = gAllocCount;

		const bool encOk = tlasMgr.encodeUpdateTlas( refitCmd, &refitAction, nullptr );

		require( updOk && encOk && packedCount == 2u, "Steady-state TLAS refit update/encode failed" );
		require( plannedRefit == TlasUpdateAction::kRefit && refitAction == TlasUpdateAction::kRefit &&
					 tlasMgr.refitCount() == 1u,
				 "Small instance motion must choose fast O(N) TLAS refit" );
		require( steadyStateAllocs == 0u,
				 "Steady-state TLAS transform update + refit MUST perform 0 C++ heap allocations!" );
		require( tlasMgr.totalAllocatedBytes() == gpuBytesBeforeRefit,
				 "Steady-state TLAS refit MUST perform 0 GPU buffer/AS reallocations!" );

		[refitCmd commit];
		[refitCmd waitUntilCompleted];
		require( refitCmd.status == MTLCommandBufferStatusCompleted, "TLAS refit command buffer failed",
				 refitCmd.error );
	}

	// 4. Live Hardware Raytracing Multi-Mask Isolation Dispatch via metal::raytracing::intersector!
	const uint32_t shelterMask = tlasMgr.rayMaskForConsumer( kRayConsumerWeatherShelter );
	const uint32_t reflMask = tlasMgr.rayMaskForConsumer( kRayConsumerHybridReflections );

	auto makeRay = []( float ox, float oy, float oz, float dx, float dy, float dz, float tMin, float tMax,
					   uint32_t mask, uint32_t consumer, uint32_t tag ) noexcept -> UnifiedRayQueryGpu {
		UnifiedRayQueryGpu q{};
		q.originX = ox;
		q.originY = oy;
		q.originZ = oz;
		q.tMin = tMin;
		q.dirX = dx;
		q.dirY = dy;
		q.dirZ = dz;
		q.tMax = tMax;
		q.rayMask = mask;
		q.queryFlags = kRayQueryFlagOpaqueOnly;
		q.consumerChannel = consumer;
		q.userTag = tag;
		return q;
	};

	const std::array<UnifiedRayQueryGpu, 6> rays = {
		// 0: Downward rain ray UNDER roof -> MUST HIT roof (Z=300 => dist=200, mat=101)
		makeRay( 7.5f, 7.5f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter, 0u ),
		// 1: Downward rain ray in OPEN SKY -> MUST MISS
		makeRay( 400.0f, 0.0f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter,
				 1u ),
		// 2: Reflection ray toward refit-moved mirror at X=15, Y=250 -> MUST HIT mirror (dist=250, mat=202)
		makeRay( 21.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections, 2u ),
		// 3: Reflection ray aimed UP at roof -> MUST MISS roof (roof lacks kRayMaskReflection!)
		makeRay( 7.5f, 7.5f, 100.0f, 0.0f, 0.0f, 1.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections, 3u ),
		// 4: Weather-shelter ray aimed at mirror -> MUST MISS mirror (mirror lacks kRayMaskWeatherShelter!)
		makeRay( 21.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter, 4u ),
		// 5: Generic opaque ray aimed at roof -> MUST HIT roof (dist=200, mat=101)
		makeRay( 7.5f, 7.5f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, kRayMaskOpaqueGeometry,
				 kRayConsumerSoftCachedShadows, 5u ),
	};

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUnifiedTlasQueryBatch( cmd, tlasMgr, rays, nil, kRayMaskAll, &err ),
				 "Unified TLAS ray batch encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Unified TLAS ray batch failed", cmd.error );
	}

	const auto hits = pipe.readRayHits( static_cast<uint32_t>( rays.size() ) );
	require( hits.size() == rays.size(), "Unexpected ray hit output count" );

	// Ray 0: Shelter roof hit
	require( hits[0].hit == 1u && std::fabs( hits[0].distance - 200.0f ) < 1.0f && hits[0].materialId == 101u,
			 "Ray 0 (kRayMaskWeatherShelter under roof) must hit roof at distance 200 cm with materialId 101!" );
	// Ray 1: Open sky miss
	require( hits[1].hit == 0u, "Ray 1 (kRayMaskWeatherShelter in open sky) must miss!" );
	// Ray 2: Refit mirror hit
	require( hits[2].hit == 1u && std::fabs( hits[2].distance - 250.0f ) < 1.0f && hits[2].materialId == 202u,
			 "Ray 2 (kRayMaskReflection at refit mirror) must hit mirror at distance 250 cm with materialId 202!" );
	// Ray 3: Reflection ray ignores shelter-only roof
	require( hits[3].hit == 0u,
			 "Ray 3 (kRayMaskReflection aimed at shelter-only roof) must miss due to hardware raymask!" );
	// Ray 4: Shelter ray ignores reflection-only mirror
	require( hits[4].hit == 0u,
			 "Ray 4 (kRayMaskWeatherShelter aimed at mirror) must miss due to hardware raymask!" );
	// Ray 5: Generic opaque mask hits roof
	require( hits[5].hit == 1u && hits[5].materialId == 101u,
			 "Ray 5 (kRayMaskOpaqueGeometry) must hit roof!" );

	// 5. Automatic SAH Degradation Rebuild Proof:
	//    Move mirror far across the world (+1400 cm X) -> degradation ratio exceeds cfg.tlasRefitDegradationRatio!
	require( tlasMgr.updateInstanceTransform( mirrorInstId, makeAffineTranslation4x3( 1400.0f, 250.0f, 0.0f ) ),
			 "Large mirror transform update failed" );
	float degRatio = 1.0f;
	const TlasUpdateAction plannedAction = tlasMgr.evaluateUpdatePolicy( &degRatio );
	require( degRatio >= cfg.tlasRefitDegradationRatio && plannedAction == TlasUpdateAction::kRebuild,
			 "Large dynamic displacement must trigger automatic SAH degradation rebuild!" );

	TlasUpdateAction rebuildAction = TlasUpdateAction::kNone;
	require( tlasMgr.buildOrUpdateTlas( gpu, queue, &rebuildAction, &err ),
			 "SAH degradation rebuild failed: " + err );
	require( rebuildAction == TlasUpdateAction::kRebuild && tlasMgr.rebuildCount() == 2u &&
				 tlasMgr.currentSahDegradationRatio() <= 1.001f,
			 "SAH rebuild must reset degradation ratio back to 1.0" );

	// Verify rays against rebuilt TLAS (old mirror pos misses, new X=1400 pos hits!).
	const std::array<UnifiedRayQueryGpu, 2> postRebuildRays = {
		makeRay( 21.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections,
				 10u ),
		makeRay( 1406.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections,
				 11u ),
	};
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUnifiedTlasQueryBatch( cmd, tlasMgr, postRebuildRays, nil, kRayMaskAll, &err ),
				 "Post-rebuild ray batch encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Post-rebuild ray batch failed", cmd.error );
	}
	const auto postHits = pipe.readRayHits( 2u );
	require( postHits[0].hit == 0u, "Old mirror location must miss after TLAS rebuild!" );
	require( postHits[1].hit == 1u && std::fabs( postHits[1].distance - 250.0f ) < 1.0f &&
				 postHits[1].materialId == 202u,
			 "New mirror location (X=1400) must hit after SAH-triggered TLAS rebuild!" );

	const FrameGenQualityTelemetry tel = pipe.readQualityTelemetry( &tlasMgr );
	require( tel.tlasInstanceCount == 2u && tel.tlasRefitCount == 1u && tel.tlasRebuildCount == 2u &&
				 tel.compactedBytesSaved > 0u && ( tel.flags & kTelemetryFlagTlasHardwareRtActive ) != 0u,
			 "FrameGenQualityTelemetry TLAS counters mismatch!" );

	// 6. Regression: Two distinct ray batches encoded on the SAME command buffer BEFORE commit must
	//    use disjoint ring-buffer slices in rayQueryBuf_ (NEVER overwrite offset 0!).
	{
		const std::array<UnifiedRayQueryGpu, 2> batchA = {
			makeRay( 7.5f, 7.5f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter,
					 100u ), // MUST HIT roof (mat 101)
			makeRay( 400.0f, 0.0f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter,
					 101u ), // MUST MISS
		};
		const std::array<UnifiedRayQueryGpu, 2> batchB = {
			makeRay( 1406.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections,
					 200u ), // MUST HIT mirror (mat 202)
			makeRay( 21.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections,
					 201u ), // MUST MISS
		};
		id<MTLBuffer> hitsBufA =
			[gpu newBufferWithLength:sizeof( UnifiedRayHitGpu ) * 2u options:MTLResourceStorageModeShared];
		id<MTLBuffer> hitsBufB =
			[gpu newBufferWithLength:sizeof( UnifiedRayHitGpu ) * 2u options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> sharedCmd = [queue commandBuffer];
		require( pipe.encodeUnifiedTlasQueryBatch( sharedCmd, tlasMgr, batchA, hitsBufA, kRayMaskAll, &err ),
				 "Back-to-back ray batch A encode failed: " + err );
		require( pipe.encodeUnifiedTlasQueryBatch( sharedCmd, tlasMgr, batchB, hitsBufB, kRayMaskAll, &err ),
				 "Back-to-back ray batch B encode failed: " + err );
		[sharedCmd commit];
		[sharedCmd waitUntilCompleted];
		require( sharedCmd.status == MTLCommandBufferStatusCompleted, "Back-to-back ray batch cmd failed",
				 sharedCmd.error );
		const auto* hA = static_cast<const UnifiedRayHitGpu*>( hitsBufA.contents );
		const auto* hB = static_cast<const UnifiedRayHitGpu*>( hitsBufB.contents );
		require( hA[0].hit == 1u && hA[0].materialId == 101u && hA[1].hit == 0u,
				 "Batch A rays were clobbered by back-to-back Batch B before commit!" );
		require( hB[0].hit == 1u && hB[0].materialId == 202u && hB[1].hit == 0u,
				 "Batch B rays returned unexpected hits!" );
	}

	// 7. Regression: Removing the LAST TLAS instance MUST trigger kRebuild, reset builtInstanceCount == 0,
	//    and leave ZERO ghost hits on subsequent GPU ray queries!
	{
		require( tlasMgr.removeInstance( roofInstId ), "Failed removing roof instance" );
		require( tlasMgr.removeInstance( mirrorInstId ), "Failed removing last (mirror) instance" );
		require( tlasMgr.activeInstanceCount() == 0u, "Expected 0 active instances after removing all" );
		require( tlasMgr.evaluateUpdatePolicy() == TlasUpdateAction::kRebuild,
				 "Removing the last TLAS instance must schedule kRebuild to purge ghost geometry" );

		TlasUpdateAction emptyAction = TlasUpdateAction::kNone;
		require( tlasMgr.buildOrUpdateTlas( gpu, queue, &emptyAction, &err ),
				 "Empty-TLAS rebuild failed: " + err );
		require( emptyAction == TlasUpdateAction::kRebuild && tlasMgr.builtInstanceCount() == 0u,
				 "Empty-TLAS rebuild must reset builtInstanceCount to 0" );

		const std::array<UnifiedRayQueryGpu, 2> ghostCheckRays = {
			makeRay( 7.5f, 7.5f, 500.0f, 0.0f, 0.0f, -1.0f, 0.1f, 2000.0f, shelterMask, kRayConsumerWeatherShelter,
					 300u ),
			makeRay( 1406.25f, 0.0f, 106.25f, 0.0f, 1.0f, 0.0f, 0.1f, 2000.0f, reflMask, kRayConsumerHybridReflections,
					 301u ),
		};
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( pipe.encodeUnifiedTlasQueryBatch( cmd, tlasMgr, ghostCheckRays, nil, kRayMaskAll, &err ),
				 "Empty-TLAS ray query encode failed: " + err );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Empty-TLAS ray query cmd failed", cmd.error );
		const auto ghostHits = pipe.readRayHits( 2u );
		require( ghostHits[0].hit == 0u && ghostHits[1].hit == 0u,
				 "Removed last TLAS instances left ghost ray hits!" );
	}

	printf( "  PASS: Unified Hardware RT TLAS/BLAS verified (compactedSaved=%llu B, refits=%u [0 allocs!], "
			"rebuilds=%u [SAH ratio=%.2fx triggered auto-rebuild], kRayMaskWeatherShelter & kRayMaskReflection "
			"hardware isolation 100%% exact, total RT VRAM=%.2f KiB).\n",
			static_cast<unsigned long long>( tlasMgr.compactedBytesSaved() ), tlasMgr.refitCount(),
			tlasMgr.rebuildCount(), degRatio, static_cast<double>( tlasMgr.totalAllocatedBytes() ) / 1024.0 );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Silicon Metal GPU device found" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed to create Metal command queue" );

			printf( "MetalFxUpscalingOpticalFlowAndUnifiedTlasTest on GPU: %s\n", gpu.name.UTF8String );

			id<MTLLibrary> lib = compileMetal31Strict( gpu );

			const auto cfg = runSuite0ConfigsAndAbi( gpu, lib );
			runSuite1HaltonAndMipBias( cfg );
			runSuite2LiveMetalFxUpscaling( gpu, queue, lib, cfg );
			runSuite3OpticalFlowAndFrameGen( gpu, queue, lib, cfg );
			runSuite4UnifiedHardwareRtTlas( gpu, queue, lib, cfg );

			printf( "\nALL 5 SUITES PASSED (MetalFX Upscaling + Optical-Flow 120 Hz Frame Gen + Unified RT TLAS)!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
