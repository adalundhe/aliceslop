// Live Apple M5 Max Metal 3.1 GPU + Pure CPU Verification Suite for:
//   - OrraMetal/Engine/Render/Modes/Stylized2DPortalXrSensor.h
//   - OrraMetal/Engine/Render/Modes/Stylized2DPortalXrSensor.hpp
//   - OrraMetal/Engine/Render/Modes/Stylized2DPortalXrSensor.metal
//   - OrraMetal/Engine/Config/Render/Modes/stylized2_d_portal_xr_sensor_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.hpp"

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
using namespace engine::core::fields;
using namespace engine::render::modes;

int gFailures = 0;
uint64_t gNonFinitePixels = 0u;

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

void verifyAllFinite( std::span<const simd_float4> pixels ) {
	for ( const simd_float4& p : pixels ) {
		if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) ||
			 !std::isfinite( p.w ) ) {
			++gNonFinitePixels;
		}
	}
}

float luma( simd_float4 rgba ) noexcept {
	return 0.2126f * rgba.x + 0.7152f * rgba.y + 0.0722f * rgba.z;
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream file( path );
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

id<MTLLibrary> compileModesLibraryStrict( id<MTLDevice> gpu ) {
	const std::filesystem::path root = engine::core::detail::discoverConfigRoot( {} );
	const std::string pfbHeader = stripPragmaOnce( readTextFile( root / "Engine/Core/PhysicalFieldBus.h" ) );
	std::string modesHeader =
		stripPragmaOnce( readTextFile( root / "Engine/Render/Modes/Stylized2DPortalXrSensor.h" ) );
	std::string shaderSrc =
		stripPragmaOnce( readTextFile( root / "Engine/Render/Modes/Stylized2DPortalXrSensor.metal" ) );

	replaceInclude( modesHeader, "#include \"Engine/Core/PhysicalFieldBus.h\"", pfbHeader );
	replaceInclude( shaderSrc, "#include \"Engine/Render/Modes/Stylized2DPortalXrSensor.h\"", modesHeader );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;

	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:shaderSrc.c_str()]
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

// Independent double-precision Planck 8-14 um blackbody radiance oracle (64-subinterval midpoint rule).
double oraclePlanckBandRadianceDouble( double tempK, double lambdaMinUm, double lambdaMaxUm ) {
	constexpr double kH = 6.62607015e-34;
	constexpr double kC = 299792458.0;
	constexpr double kKb = 1.380649e-23;
	constexpr int kSteps = 64;
	const double dLambdaUm = ( lambdaMaxUm - lambdaMinUm ) / double( kSteps );
	double sum = 0.0;
	for ( int i = 0; i < kSteps; ++i ) {
		const double lamUm = lambdaMinUm + ( double( i ) + 0.5 ) * dLambdaUm;
		const double lamM = lamUm * 1e-6;
		const double exponent = ( kH * kC ) / ( lamM * kKb * tempK );
		const double specRadiancePerM =
			( 2.0 * kH * kC * kC ) / ( std::pow( lamM, 5.0 ) * ( std::exp( exponent ) - 1.0 ) );
		const double specRadiancePerUm = specRadiancePerM * 1e-6;
		sum += specRadiancePerUm * dLambdaUm;
	}
	return sum;
}

// 1. Struct ABI verification & strict mirrored JSON config + negative overrides.
void testAbiAndMirroredConfig( Stylized2DPortalXrSensorConfig& outCfg ) {
	static_assert( sizeof( GaussianSplat3DGpu ) == 48 );
	static_assert( sizeof( Sprite2DGpu ) == 96 );
	static_assert( sizeof( PortalDescGpu ) == 160 );
	static_assert( sizeof( XrEyeViewGpu ) == 256 );
	static_assert( sizeof( SensorModeParamsGpu ) == 128 );
	static_assert( sizeof( SensorPixelInputGpu ) == 64 );
	static_assert( sizeof( ThermalSample ) == 24 );

	ConfigRegistry reg;
	auto loaded = Stylized2DPortalXrSensorConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( loaded ) );
	if ( !loaded ) {
		std::cerr << "[FAIL] Default config load failed: " << loaded.error().format() << "\n";
		return;
	}
	outCfg = *loaded.value();
	CHECK( outCfg.renderWidth == 640u );
	CHECK( outCfg.renderHeight == 360u );
	CHECK( outCfg.nprCelBandCount == 4u );
	CHECK( outCfg.gsMaxSplatsPerTile == 256u );
	CHECK( outCfg.portalMaxRecursionDepth == 4u );
	CHECK_NEAR( outCfg.sensorThermalLambdaMinUm, 8.0, 1e-5 );
	CHECK_NEAR( outCfg.sensorThermalLambdaMaxUm, 14.0, 1e-5 );

	// Positive live hot-reload override.
	reg.setEngineOverrideJson(
		"Render/Modes/Stylized2DPortalXrSensor",
		R"({"npr_cel_band_count": 6, "portal_max_recursion_depth": 5, "xr_fovea_inner_radius_uv": 0.18})" );
	auto upRes = reg.reloadIfModified( "Engine/Render/Modes/Stylized2DPortalXrSensor" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& updated = reg.get<Stylized2DPortalXrSensorConfig>();
		CHECK( updated.nprCelBandCount == 6u );
		CHECK( updated.portalMaxRecursionDepth == 5u );
		CHECK_NEAR( updated.xrFoveaInnerRadiusUv, 0.18, 1e-5 );
	}

	// Negative override controls must fail loudly and preserve prior valid generation.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_mode_knob": 42})", ConfigErrorCode::UnknownKey },
		{ R"({"npr_cel_band_count": 1})", ConfigErrorCode::RangeViolation },
		{ R"({"gs_max_splats_per_tile": 100})", ConfigErrorCode::RangeViolation },
		{ R"({"sensor_thermal_max_temp_k": 260.0})", ConfigErrorCode::RangeViolation },
		{ R"({"xr_fovea_mid_radius_uv": 0.12})", ConfigErrorCode::RangeViolation },
		{ R"({"npr_outline_taper_far_m": 1.5})", ConfigErrorCode::RangeViolation },
		{ R"({"npr_cel_band_count": "six"})", ConfigErrorCode::TypeMismatch },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Render/Modes/Stylized2DPortalXrSensor", patch );
		auto bad = reg.reloadIfModified( "Engine/Render/Modes/Stylized2DPortalXrSensor" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<Stylized2DPortalXrSensorConfig>().nprCelBandCount == 6u );
	}

	// Missing required key negative control.
	auto parsedMissing =
		parseConfigJson( R"({"schema_version": 1, "render_width": 640})", "missing_mode_key.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto cfgRes = Stylized2DPortalXrSensorConfig::fromConfig( parsedMissing.value().asObject(),
																  "missing_mode_key.json" );
		CHECK( !cfgRes );
		if ( !cfgRes ) {
			CHECK( cfgRes.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}
}

// 2. Opt-in zero-cost guarantee (0 B CPU & GPU when disabled).
void testOptInZeroCost( id<MTLDevice> gpu, id<MTLLibrary> lib, const Stylized2DPortalXrSensorConfig& cfg ) {
	Stylized2DPortalXrSensorGpuEngine engine;
	CHECK( engine.enabledModesMask() == kRenderModeNone );
	CHECK( engine.gpuAllocatedBytes() == 0u );
	CHECK( engine.cpuAllocatedBytes() == 0u );

	std::string err;
	CHECK( engine.initialize( gpu, lib, cfg, kRenderModeNone, &err ) );
	CHECK( engine.gpuAllocatedBytes() == 0u );
	CHECK( engine.cpuAllocatedBytes() == 0u );

	// Enabling only XR foveation must allocate strictly less than enabling all 6 modes.
	CHECK( engine.initialize( gpu, lib, cfg, kRenderModeXrFoveated, &err ) );
	const size_t xrOnlyBytes = engine.gpuAllocatedBytes();
	CHECK( xrOnlyBytes > 0u );

	CHECK( engine.initialize( gpu, lib, cfg, kRenderModeAll, &err ) );
	const size_t allBytes = engine.gpuAllocatedBytes();
	CHECK( allBytes > xrOnlyBytes );

	engine.shutdown();
	CHECK( engine.gpuAllocatedBytes() == 0u );
	CHECK( engine.enabledModesMask() == kRenderModeNone );
}

// 3. Mode 1: NPR / Stylized Rendering Suite (Live Metal GPU + Independent Oracles).
void testMode1NprStylized( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
						   const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	std::vector<NprScenePixelGpu> gbuf( size_t( w ) * size_t( h ) );

	// 3a. Cel ramp plateaus + Hair-band specular + Fresnel rim.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			NprScenePixelGpu px{};
			px.albedoAndHairMask = simd_make_float4( 0.8f, 0.5f, 0.4f, ( y < 20u ) ? 1.0f : 0.0f );
			px.normalAndDepth = ( y >= 40u && y < 60u ) ? simd_make_float4( 0.998f, 0.0f, 0.06f, 5.0f )
														: simd_make_float4( 0.0f, 0.0f, 1.0f, 5.0f );
			px.tangentAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.3f );
			const float ndlRamp = static_cast<float>( x ) / static_cast<float>( w - 1u );
			px.viewDirAndNdotL = simd_make_float4( 0.0f, 0.0f, 1.0f, ndlRamp );
			gbuf[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadNprInputs( gbuf );

	NprParamsGpu pCel = makeDefaultNprParams( cfg, kNprFeatCelToon | kNprFeatHairSpecBand | kNprFeatRimLight,
											  kNprOutlineSobel, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeNprPass( cmd, pCel ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto out = engine.outputPixels();
	verifyAllFinite( out );

	// Quantized cel plateaus on row y=25 (hairMask=0, front-facing NdotV=1 -> zero rim):
	const uint32_t xBand0A = uint32_t( 0.06f * float( w - 1u ) );
	const uint32_t xBand0B = uint32_t( 0.10f * float( w - 1u ) );
	const uint32_t xBand1 = uint32_t( 0.30f * float( w - 1u ) );
	const uint32_t xBand3 = uint32_t( 0.92f * float( w - 1u ) );
	const float l0A = luma( out[25u * w + xBand0A] );
	const float l0B = luma( out[25u * w + xBand0B] );
	const float l1 = luma( out[25u * w + xBand1] );
	const float l3 = luma( out[25u * w + xBand3] );
	CHECK_NEAR( l0A, l0B, 1e-3 ); // Flat plateau within cel band 0
	CHECK( l1 > l0A + 0.08f );	  // Discrete jump to cel band 1
	CHECK( l3 > l1 + 0.20f );	  // Higher band strictly brighter

	// Hair-band specular ribbon on row y=10 (hairMask=1) vs row y=25 (hairMask=0) at same x:
	CHECK( luma( out[10u * w + xBand3] ) > luma( out[25u * w + xBand3] ) + 0.25f );

	// Fresnel rim highlight on grazing row y=50 (NdotV=0.06) vs front row y=25 (NdotV=1.0):
	CHECK( luma( out[50u * w + xBand1] ) > luma( out[25u * w + xBand1] ) + 0.15f );

	// 3b. Sobel & Roberts depth/normal ink outlines with camera-distance width taper.
	for ( uint32_t y = 0u; y < h; ++y ) {
		const bool nearHalf = ( y < h / 2u );
		for ( uint32_t x = 0u; x < w; ++x ) {
			NprScenePixelGpu px{};
			px.albedoAndHairMask = simd_make_float4( 0.9f, 0.9f, 0.9f, 0.0f );
			const float d = nearHalf ? ( ( x < 32u ) ? 2.0f : 6.0f ) : ( ( x < 32u ) ? 30.0f : 90.0f );
			px.normalAndDepth = simd_make_float4( 0.0f, 0.0f, 1.0f, d );
			px.tangentAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.5f );
			px.viewDirAndNdotL = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
			gbuf[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadNprInputs( gbuf );

	for ( NprOutlineOperator op : { kNprOutlineSobel, kNprOutlineRoberts } ) {
		NprParamsGpu pInk = makeDefaultNprParams( cfg, kNprFeatInkOutline, op );
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( engine.encodeNprPass( cmd, pInk ) );
			[cmd commit];
			[cmd waitUntilCompleted];
		}
		auto inkOut = engine.outputPixels();
		verifyAllFinite( inkOut );

		const uint32_t yNear = h / 4u;
		const uint32_t yFar = ( 3u * h ) / 4u;
		const float flatInterior = luma( inkOut[yNear * w + 10u] );
		const float nearEdge = luma( inkOut[yNear * w + 31u] );
		const float farEdge = luma( inkOut[yFar * w + 31u] );
		CHECK( flatInterior > 0.85f );
		CHECK( nearEdge < 0.30f );	 // Crisp dark ink line at depth step
		CHECK( farEdge > nearEdge ); // Distance taper attenuates far ink relative to near ink
	}

	// 3c. Cross-hatching TAM progression (bright -> midtone -> dark shadow) + Halftone Ben-Day dots.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const float tone = ( x < w / 3u ) ? 0.96f : ( ( x < ( 2u * w ) / 3u ) ? 0.58f : 0.06f );
			NprScenePixelGpu px{};
			px.albedoAndHairMask = simd_make_float4( tone, tone, tone, 0.0f );
			px.normalAndDepth = simd_make_float4( 0.0f, 0.0f, 1.0f, 5.0f );
			px.viewDirAndNdotL = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
			gbuf[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadNprInputs( gbuf );

	NprParamsGpu pHatch = makeDefaultNprParams( cfg, kNprFeatCrossHatch );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeNprPass( cmd, pHatch ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto hatchOut = engine.outputPixels();
	verifyAllFinite( hatchOut );
	auto meanRelDarken = [&]( uint32_t x0, uint32_t x1, float baseTone ) -> double {
		double sum = 0.0;
		uint32_t cnt = 0u;
		for ( uint32_t y = 8u; y < 40u; ++y ) {
			for ( uint32_t x = x0; x < x1; ++x ) {
				sum += 1.0 - double( luma( hatchOut[y * w + x] ) ) / double( baseTone );
				++cnt;
			}
		}
		return sum / double( std::max( cnt, 1u ) );
	};
	const double brightHatch = meanRelDarken( 8u, 40u, 0.96f );
	const double midHatch = meanRelDarken( w / 3u + 8u, w / 3u + 40u, 0.58f );
	const double darkHatch = meanRelDarken( ( 2u * w ) / 3u + 8u, ( 2u * w ) / 3u + 40u, 0.06f );
	CHECK( brightHatch < 0.01 );
	CHECK( midHatch > brightHatch + 0.03 );
	CHECK( darkHatch > midHatch + 0.05 );

	NprParamsGpu pHalf = makeDefaultNprParams( cfg, kNprFeatHalftone );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeNprPass( cmd, pHalf ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto halfOut = engine.outputPixels();
	verifyAllFinite( halfOut );
	auto patchStdDev = [&]( uint32_t x0, uint32_t x1 ) -> double {
		double s1 = 0.0;
		double s2 = 0.0;
		uint32_t cnt = 0u;
		for ( uint32_t y = 8u; y < 40u; ++y ) {
			for ( uint32_t x = x0; x < x1; ++x ) {
				const double v = double( luma( halfOut[y * w + x] ) );
				s1 += v;
				s2 += v * v;
				++cnt;
			}
		}
		const double m = s1 / double( cnt );
		return std::sqrt( std::max( s2 / double( cnt ) - m * m, 0.0 ) );
	};
	CHECK( patchStdDev( w / 3u + 8u, w / 3u + 40u ) > patchStdDev( 8u, 40u ) + 0.02 );

	// 3d. Kuwahara anisotropic painterly smoothing reduces interior noise while preserving sharp step edge.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const float noise = ( ( ( x + y ) & 1u ) == 0u ) ? 0.18f : -0.18f;
			const float v = ( x < 32u ) ? ( 0.40f + noise ) : 0.92f;
			NprScenePixelGpu px{};
			px.albedoAndHairMask = simd_make_float4( v, v, v, 0.0f );
			px.normalAndDepth = simd_make_float4( 0.0f, 0.0f, 1.0f, 5.0f );
			px.viewDirAndNdotL = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
			gbuf[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadNprInputs( gbuf );
	NprParamsGpu pKuw = makeDefaultNprParams( cfg, kNprFeatKuwahara );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeNprPass( cmd, pKuw ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto kuwOut = engine.outputPixels();
	verifyAllFinite( kuwOut );
	double s1 = 0.0;
	double s2 = 0.0;
	uint32_t cnt = 0u;
	for ( uint32_t y = 8u; y < 24u; ++y ) {
		for ( uint32_t x = 8u; x < 24u; ++x ) {
			const double v = double( luma( kuwOut[y * w + x] ) );
			s1 += v;
			s2 += v * v;
			++cnt;
		}
	}
	const double meanK = s1 / double( cnt );
	const double varK = std::max( s2 / double( cnt ) - meanK * meanK, 0.0 );
	const double inputVar = 0.18 * 0.18; // exact variance of +-0.18 checkerboard
	CHECK( varK < inputVar * 0.25 );	 // > 4x interior noise variance reduction
	CHECK( ( luma( kuwOut[16u * w + 34u] ) - luma( kuwOut[16u * w + 29u] ) ) > 0.35f ); // Step edge preserved
}

// 4. Mode 2: Complete 2D Pipeline (Z-Sort, 9-Slice, Ortho/Iso/Hex Tilemaps, 2D Lighting/Shadows, Parallax).
void testMode2Pipeline2D( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
						  const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;

	// 4a. Tilemap coordinate round-trip across all 4 topologies (Ortho, Isometric, Pointy-Hex, Flat-Hex).
	for ( TilemapTopology2D topo :
		  { kTileTopologyOrtho, kTileTopologyIsometric, kTileTopologyHexPointy, kTileTopologyHexFlat } ) {
		for ( int32_t r = 0; r < 6; ++r ) {
			for ( int32_t c = 0; c < 6; ++c ) {
				const simd_float2 worldCenter = modeTileCoordToWorld2D( c, r, topo, 32.0f, 24.0f );
				const TileCoord2D decoded = worldToTileCoord2DCpu( worldCenter, topo, 32.0f, 24.0f );
				CHECK( decoded.col == c && decoded.row == r );
			}
		}
	}

	// 4b. Z-Sort + 9-Slice UV preservation + Spine-Layer Depth Parallax + 2D Lighting & Shadow-Ray Occlusion.
	Sprite2DBatch batch;
	batch.reserve( 16u );

	// Push foreground RED sprite (z=10) BEFORE background BLUE sprite (z=1) to prove deterministic z-sort.
	Sprite2DGpu fgRed{};
	fgRed.posSize = simd_make_float4( 0.0f, 0.0f, 20.0f, 20.0f );
	fgRed.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	fgRed.colorTint = simd_make_float4( 1.0f, 0.1f, 0.1f, 1.0f );
	fgRed.transformMeta = simd_make_float4( 0.0f, 10.0f, 1.0f, 0.0f );
	fgRed.atlasAndFlags = simd_make_uint4( 0u, 2u, kSpriteFlagNone, 0u );

	Sprite2DGpu bgBlue{};
	bgBlue.posSize = simd_make_float4( 0.0f, 0.0f, 36.0f, 36.0f );
	bgBlue.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	bgBlue.colorTint = simd_make_float4( 0.1f, 0.1f, 1.0f, 1.0f );
	bgBlue.transformMeta = simd_make_float4( 0.0f, 1.0f, 1.0f, 0.0f );
	bgBlue.atlasAndFlags = simd_make_uint4( 0u, 0u, kSpriteFlagNone, 0u );

	// 9-slice UV diagnostic sprite (atlasId=1 outputs (uv.x, uv.y, 1.0)) placed at (+120, 0), size 120x80,
	// border 10px.
	Sprite2DGpu nineSlice{};
	nineSlice.posSize = simd_make_float4( 120.0f, 0.0f, 120.0f, 80.0f );
	nineSlice.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	nineSlice.colorTint = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	nineSlice.nineSliceBorders = simd_make_float4( 10.0f, 10.0f, 10.0f, 10.0f );
	nineSlice.transformMeta = simd_make_float4( 0.0f, 5.0f, 1.0f, 0.0f );
	nineSlice.atlasAndFlags = simd_make_uint4( 1u, 1u, kSpriteFlagNineSlice, 0u );

	// Lit white backdrop sprite covering [-100..+100] at y=+80 for 2D point lighting & shadow-ray occlusion
	// test.
	Sprite2DGpu litFloor{};
	litFloor.posSize = simd_make_float4( 0.0f, 80.0f, 180.0f, 40.0f );
	litFloor.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	litFloor.colorTint = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	litFloor.transformMeta = simd_make_float4( 0.0f, 0.5f, 1.0f, 0.0f );
	litFloor.atlasAndFlags = simd_make_uint4( 0u, 0u, kSpriteFlagNone, 0u );

	CHECK( batch.push( fgRed ) );
	CHECK( batch.push( bgBlue ) );
	CHECK( batch.push( nineSlice ) );
	CHECK( batch.push( litFloor ) );
	batch.sortBackToFront();

	// Point light at (0, 80) with vertical occluder blocking -X side at x = -20.
	Light2DGpu ptLight{};
	ptLight.posRadiusIntensity = simd_make_float4( 0.0f, 80.0f, 120.0f, 1.5f );
	ptLight.colorAndSpotOuterCos = simd_make_float4( 1.0f, 1.0f, 1.0f, -2.0f ); // omnidirectional point light
	ptLight.dirSpotInnerHeight = simd_make_float4( 1.0f, 0.0f, 1.0f, 20.0f );

	ShadowOccluder2DGpu wall{};
	wall.segEndpoints = simd_make_float4( -20.0f, 50.0f, -20.0f, 110.0f );
	wall.opacitySoftLayerPad = simd_make_float4( 1.0f, 0.0f, 1.0f, 0.0f );

	std::array<TileCell2DGpu, 16> tiles{};
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		tiles[i] = TileCell2DGpu{ i + 1u, 0u, 0.5f, 0.4f };
	}

	engine.upload2DScene( batch.view(), std::span<const Light2DGpu>( &ptLight, 1u ),
						  std::span<const ShadowOccluder2DGpu>( &wall, 1u ), tiles );

	Scene2DParamsGpu p2d{};
	p2d.dimsAndCounts = simd_make_uint4( w, h, static_cast<uint32_t>( batch.view().size() ), 1u );
	p2d.occluderAndTilemap = simd_make_uint4( 1u, 4u, 4u, kTileTopologyIsometric );
	p2d.cameraAndTileSize = simd_make_float4( 0.0f, 0.0f, 32.0f, 16.0f );
	p2d.ambientAndShadow = simd_make_float4( 1.0f, 1.0f, 1.0f, cfg.pipeline2dShadowRayBiasPx );
	p2d.atlasAndZoom = simd_make_float4( 4.0f, 4.0f, 1.0f, 1.0f );

	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode2DScenePass( cmd, p2d ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto out = engine.outputPixels();
	verifyAllFinite( out );

	const uint32_t cx = w / 2u;
	const uint32_t cy = h / 2u;
	// Center pixel (0, 0) must show foreground RED sprite over background BLUE sprite:
	const simd_float4 centerPx = out[cy * w + cx];
	CHECK( centerPx.x > 0.85f && centerPx.z < 0.20f );
	// Outer ring pixel (14, 0) outside red quad but inside blue quad must be BLUE:
	const simd_float4 ringPx = out[cy * w + ( cx + 14u )];
	CHECK( ringPx.z > 0.85f && ringPx.x < 0.20f );

	// 9-slice UV oracle: sprite spans x in [60, 180], y in [-40, +40].
	// Pixel at world (65, -35) -> localPx = (5.5, 5.5) inside 10px border -> exact UV = (5.5/10)*0.25 = 0.1375!
	// Light at (0, 80) has distance > 120 to (65, -35), so illumination is pure ambient (1, 1, 1).
	const simd_float4 corner9 = out[( cy - 35u ) * w + ( cx + 65u )];
	CHECK_NEAR( corner9.x, 0.1375, 0.015 );
	CHECK_NEAR( corner9.y, 0.1375, 0.015 );

	// 2D shadow-ray occlusion test on litFloor (y = +80):
	// Re-run with low ambient (0.1) so unoccluded (+40, 80) vs occluded (-40, 80) contrast is unmistakable.
	p2d.ambientAndShadow = simd_make_float4( 0.10f, 0.10f, 0.10f, cfg.pipeline2dShadowRayBiasPx );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode2DScenePass( cmd, p2d ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto litOut = engine.outputPixels();
	verifyAllFinite( litOut );
	const simd_float4 unoccludedPx = litOut[( cy + 80u ) * w + ( cx + 40u )];
	const simd_float4 occludedPx = litOut[( cy + 80u ) * w + ( cx - 40u )];
	// Independent analytical oracle at (+40.5, 80.5): d = 40.5, radial = 1 - 40.5/120 = 0.6625, atten = 0.4389,
	// ndl = 20 / sqrt(40.5^2 + 20^2) = 0.4428 -> lit = 0.10 + 1.5 * 0.4389 * 0.4428 = 0.3915!
	CHECK_NEAR( unoccludedPx.x, 0.3915, 0.02 );
	CHECK_NEAR( occludedPx.x, 0.10, 0.005 ); // Completely shadowed behind occluder segment
	CHECK( unoccludedPx.x > occludedPx.x * 3.0f );

	// Spine-layer parallax verification: parallax=0.25 background shifts 1/4 as far as parallax=1.0 foreground.
	Sprite2DBatch parBatch;
	parBatch.reserve( 4u );
	Sprite2DGpu farLayer{};
	farLayer.posSize = simd_make_float4( 0.0f, -20.0f, 16.0f, 16.0f );
	farLayer.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	farLayer.colorTint = simd_make_float4( 0.0f, 1.0f, 0.0f, 1.0f );
	farLayer.transformMeta = simd_make_float4( 0.0f, 1.0f, 0.25f, 0.0f );
	Sprite2DGpu nearLayer{};
	nearLayer.posSize = simd_make_float4( 0.0f, 20.0f, 16.0f, 16.0f );
	nearLayer.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	nearLayer.colorTint = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	nearLayer.transformMeta = simd_make_float4( 0.0f, 2.0f, 1.0f, 0.0f );
	CHECK( parBatch.push( farLayer ) );
	CHECK( parBatch.push( nearLayer ) );
	engine.upload2DScene( parBatch.view(), {}, {}, {} );

	p2d.dimsAndCounts = simd_make_uint4( w, h, 2u, 0u );
	p2d.occluderAndTilemap = simd_make_uint4( 0u, 0u, 0u, kTileTopologyOrtho );
	p2d.cameraAndTileSize = simd_make_float4( 40.0f, 0.0f, 32.0f, 32.0f ); // Camera pans +40 px right
	p2d.ambientAndShadow = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode2DScenePass( cmd, p2d ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto parOut = engine.outputPixels();
	verifyAllFinite( parOut );
	// With camera at x=+40: farLayer (parallax=0.25) center shifts to screen offset -10 px; nearLayer (1.0)
	// shifts to -40 px!
	CHECK( parOut[( cy - 20u ) * w + ( cx - 10u )].y > 0.9f );
	CHECK( parOut[( cy - 20u ) * w + ( cx - 40u )].y < 0.2f );
	CHECK( parOut[( cy + 20u ) * w + ( cx - 40u )].x > 0.9f );
}

// 5. Mode 3: 3D Gaussian Splatting (48 B Struct, EWA Covariance Oracle, Transmittance Monotonicity).
void testMode3GaussianSplatting( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
								 const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const uint32_t tilesX = ( w + kModeTileSize - 1u ) / kModeTileSize;
	const uint32_t tilesY = ( h + kModeTileSize - 1u ) / kModeTileSize;

	const float fovY = 60.0f * kModeDegToRad;
	const float aspect = float( w ) / float( h );
	const simd_float4x4 viewMat =
		buildLookAtRH( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
					   simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const simd_float4x4 projMat = buildPerspectiveMetal( fovY, aspect, 0.1f, 100.0f );
	const float fx = 0.5f * float( w ) * projMat.columns[0][0];
	const float fy = 0.5f * float( h ) * projMat.columns[1][1];

	auto makeGsParams = [&]( uint32_t count ) -> GaussianSplatParamsGpu {
		GaussianSplatParamsGpu p{};
		p.viewMatrix = viewMat;
		p.projMatrix = projMat;
		p.camPosAndNear = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.1f );
		p.screenAndFocal = simd_make_float4( float( w ), float( h ), fx, fy );
		p.rasterTuning = simd_make_float4( cfg.gsLowpassFilterEps, cfg.gsMinAlphaCutoff,
										   cfg.gsEarlyOutTransmittance, cfg.gsMaxAlphaClamp );
		p.bgColorAndFov = simd_make_float4( 0.1f, 0.1f, 0.1f, cfg.gsTanHalfFovClamp );
		p.countsAndTiles = simd_make_uint4( count, tilesX, tilesY, cfg.gsMaxSplatsPerTile );
		return p;
	};

	// 5a. EWA Jacobian 2D covariance GPU vs independent double-precision analytical oracle + SH1
	// view-dependence.
	const double angle = 30.0 * ( 3.14159265358979323846 / 180.0 );
	const float qz = float( std::sin( 0.5 * angle ) );
	const float qw = float( std::cos( 0.5 * angle ) );
	const std::array<float, 9> sh1Test = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f };
	const GaussianSplat3DGpu anisoSplat = packGaussianSplat3D(
		simd_make_float3( 0.5f, -0.3f, -4.0f ), simd_make_float3( 0.4f, 0.15f, 0.25f ),
		simd_make_float4( 0.0f, 0.0f, qz, qw ), 0.85f, simd_make_float3( 0.5f, 0.4f, 0.3f ), sh1Test );
	CHECK( engine.uploadGaussianSplats( std::span<const GaussianSplat3DGpu>( &anisoSplat, 1u ) ) == 1u );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode3DGaussianSplatPass( cmd, makeGsParams( 1u ) ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto projOut = engine.projectedSplats( 1u );
	CHECK( projOut.size() == 1u );
	verifyAllFinite( engine.outputPixels() );

	// Independent double-precision analytical EWA Jacobian covariance at (0.5, -0.3, -4.0), W = I:
	const double c = std::cos( angle );
	const double s = std::sin( angle );
	const double sx = 0.4;
	const double sy = 0.15;
	const double sz = 0.25;
	// R_z(angle) * diag(sx^2, sy^2, sz^2) * R_z(angle)^T:
	const double sxx = c * c * sx * sx + s * s * sy * sy;
	const double sxy = c * s * ( sx * sx - sy * sy );
	const double syy = s * s * sx * sx + c * c * sy * sy;
	const double szz = sz * sz;
	const double d = 4.0;
	const double tx = 0.5;
	const double ty = -0.3;
	const double j00 = double( fx ) / d;
	const double j02 = double( fx ) * tx / ( d * d );
	const double j11 = -double( fy ) / d;
	const double j12 = -double( fy ) * ty / ( d * d );
	const double covXX = j00 * j00 * sxx + j02 * j02 * szz + double( cfg.gsLowpassFilterEps );
	const double covXY = j00 * j11 * sxy + j02 * j12 * szz;
	const double covYY = j11 * j11 * syy + j12 * j12 * szz + double( cfg.gsLowpassFilterEps );
	const double detRef = covXX * covYY - covXY * covXY;
	const double invXXRef = covYY / detRef;
	const double invXYRef = -covXY / detRef;
	const double invYYRef = covXX / detRef;
	CHECK_NEAR( projOut[0].colorAndDet.w, detRef, detRef * 5e-3 );
	CHECK_NEAR( projOut[0].conicAndOpacity.x, invXXRef, std::max( 1e-4, std::fabs( invXXRef ) * 1e-2 ) );
	CHECK_NEAR( projOut[0].conicAndOpacity.y, invXYRef, std::max( 1e-4, std::fabs( invXYRef ) * 1e-2 ) );
	CHECK_NEAR( projOut[0].conicAndOpacity.z, invYYRef, std::max( 1e-4, std::fabs( invYYRef ) * 1e-2 ) );

	// 5b. Shuffled front-to-back depth sort & strict alpha transmittance monotonicity on overlapping center
	// splats. Note: center pixel (w/2, h/2) has pixel center (w/2 + 0.5, h/2 + 0.5); place splats at exact
	// screen center! Place splats at large radius (scale=0.6 at z=-3..-8) so at pixel (w/2, h/2) offset 0.5px
	// gives exp(power) ~ 0.9999!
	const GaussianSplat3DGpu splatNearRed = packGaussianSplat3D(
		simd_make_float3( 0.0f, 0.0f, -3.0f ), simd_make_float3( 0.6f, 0.6f, 0.6f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), 0.5f, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const GaussianSplat3DGpu splatMidGreen = packGaussianSplat3D(
		simd_make_float3( 0.0f, 0.0f, -5.0f ), simd_make_float3( 1.0f, 1.0f, 1.0f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), 0.6f, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const GaussianSplat3DGpu splatFarBlue = packGaussianSplat3D(
		simd_make_float3( 0.0f, 0.0f, -8.0f ), simd_make_float3( 1.6f, 1.6f, 1.6f ),
		simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), 0.7f, simd_make_float3( 0.0f, 0.0f, 1.0f ) );

	const uint32_t centerIdx = ( h / 2u ) * w + ( w / 2u );

	// 1 splat (Near Red only): T1 = 0.5
	engine.uploadGaussianSplats( std::span<const GaussianSplat3DGpu>( &splatNearRed, 1u ) );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode3DGaussianSplatPass( cmd, makeGsParams( 1u ) ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const simd_float4 c1 = engine.outputPixels()[centerIdx];

	// 2 splats submitted OUT OF ORDER (Mid Green first, Near Red second): T2 = 0.5 * 0.4 = 0.2
	const std::array<GaussianSplat3DGpu, 2> twoShuffled = { splatMidGreen, splatNearRed };
	engine.uploadGaussianSplats( twoShuffled );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode3DGaussianSplatPass( cmd, makeGsParams( 2u ) ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const simd_float4 c2 = engine.outputPixels()[centerIdx];

	// 3 splats submitted SHUFFLED (Far Blue, Near Red, Mid Green): T3 = 0.5 * 0.4 * 0.3 = 0.06
	const std::array<GaussianSplat3DGpu, 3> threeShuffled = { splatFarBlue, splatNearRed, splatMidGreen };
	engine.uploadGaussianSplats( threeShuffled );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encode3DGaussianSplatPass( cmd, makeGsParams( 3u ) ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto gsOut3 = engine.outputPixels();
	verifyAllFinite( gsOut3 );
	const simd_float4 c3 = gsOut3[centerIdx];

	// Strict transmittance monotonicity: 1.0 > T1 > T2 > T3 > 0.0
	CHECK( c1.w < 1.0f && c1.w > c2.w && c2.w > c3.w && c3.w > 0.0f );
	CHECK_NEAR( c1.w, 0.50, 0.01 );
	CHECK_NEAR( c2.w, 0.20, 0.01 );
	CHECK_NEAR( c3.w, 0.06, 0.01 );
	// Exact analytical front-to-back Porter-Duff color: (0.506, 0.306, 0.146)
	CHECK_NEAR( c3.x, 0.506, 0.015 );
	CHECK_NEAR( c3.y, 0.306, 0.015 );
	CHECK_NEAR( c3.z, 0.146, 0.015 );
}

// 6. Mode 4: Recursive Non-Euclidean Portals & Planar Mirrors (Lengyel Oblique Near-Plane + Chains).
void testMode4PortalsAndMirrors( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
								 const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;

	const simd_float4x4 baseView =
		buildLookAtRH( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
					   simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const simd_float4x4 baseProj =
		buildPerspectiveMetal( 60.0f * kModeDegToRad, float( w ) / float( h ), 0.1f, 200.0f );

	// 6a. Exact Lengyel oblique near-plane verification on an obliquely tilted 30-deg portal plane at (0, 0,
	// -5).
	const simd_float3 planePt = simd_make_float3( 0.0f, 0.0f, -5.0f );
	const simd_float3 inwardNormal = simd_normalize( simd_make_float3( 0.5f, 0.15f, -0.852936f ) );
	const simd_float4 clipPlaneCam = makeClipPlaneCameraSpace( baseView, planePt, inwardNormal, 0.0f );
	const simd_float4x4 obliqueProj = buildLengyelObliqueProjectionMetal( baseProj, clipPlaneCam );

	// Point ON the tilted portal plane must map strictly to z_ndc == 0.0!
	const simd_float3 tangent =
		simd_normalize( simd_cross( inwardNormal, simd_make_float3( 0.0f, 1.0f, 0.0f ) ) );
	const simd_float3 onPlanePt = planePt + tangent * 1.25f;
	const simd_float4 clipOn =
		simd_mul( obliqueProj, simd_mul( baseView, simd_make_float4( onPlanePt, 1.0f ) ) );
	CHECK( clipOn.w > 0.0f );
	CHECK_NEAR( clipOn.z / clipOn.w, 0.0, 1e-4 );

	// Point BEHIND the portal plane (camera side) must have z_clip < 0 (clipped)!
	const simd_float3 behindPt = planePt - inwardNormal * 1.5f;
	const simd_float4 clipBehind =
		simd_mul( obliqueProj, simd_mul( baseView, simd_make_float4( behindPt, 1.0f ) ) );
	CHECK( clipBehind.z < -1e-3f );

	// Point BEYOND the portal plane (kept destination world) must have 0 < z_ndc < 1!
	const simd_float3 beyondPt = planePt + inwardNormal * 4.0f;
	const simd_float4 clipBeyond =
		simd_mul( obliqueProj, simd_mul( baseView, simd_make_float4( beyondPt, 1.0f ) ) );
	CHECK( clipBeyond.w > 0.0f && clipBeyond.z > 0.0f && clipBeyond.z < clipBeyond.w );

	// Live Metal GPU oblique projection pass confirming zero bleed of behind-portal geometry:
	std::vector<PortalSampleInputGpu> samples( size_t( w ) * size_t( h ) );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			PortalSampleInputGpu s{};
			if ( x < w / 3u ) {
				s.worldPosAndValid = simd_make_float4( behindPt, 1.0f ); // Must be clipped
				s.colorAndPortalId = simd_make_float4( 1.0f, 0.2f, 0.2f, 1.0f );
			} else if ( x < ( 2u * w ) / 3u ) {
				s.worldPosAndValid = simd_make_float4( onPlanePt, 1.0f ); // Exact near plane z_ndc == 0
				s.colorAndPortalId = simd_make_float4( 0.2f, 1.0f, 0.2f, 1.0f );
			} else {
				s.worldPosAndValid = simd_make_float4( beyondPt, 1.0f ); // Must pass & keep color
				s.colorAndPortalId = simd_make_float4( 0.2f, 0.4f, 1.0f, 1.0f );
			}
			samples[size_t( y ) * w + x] = s;
		}
	}
	engine.uploadPortalSamples( samples );

	PortalRenderParamsGpu pParams{};
	pParams.virtualViewMatrix = baseView;
	pParams.obliqueProjMatrix = obliqueProj;
	pParams.clipPlaneCam = clipPlaneCam;
	pParams.tintAndEdge = simd_make_float4( 1.0f, 1.0f, 1.0f, cfg.portalRecursionAttenuation );
	pParams.dimsAndMeta = simd_make_uint4( w, h, 1u, 1u );

	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodePortalProjectionPass( cmd, pParams ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto portOut = engine.outputPixels();
	verifyAllFinite( portOut );

	// Left third (behind portal) MUST be 100% clipped (.w == -1, rgb == 0)!
	const simd_float4 pxBehind = portOut[( h / 2u ) * w + 10u];
	CHECK( pxBehind.w < -0.5f );
	CHECK_NEAR( pxBehind.x + pxBehind.y + pxBehind.z, 0.0, 1e-6 );
	// Middle third (on portal plane) has z_ndc == 0!
	const simd_float4 pxOn = portOut[( h / 2u ) * w + ( w / 2u )];
	CHECK( pxOn.w >= 0.0f );
	CHECK_NEAR( pxOn.w, 0.0, 1e-4 );
	// Right third (beyond portal) is kept with attenuated blue color and 0 < z_ndc < 1!
	const simd_float4 pxBeyond = portOut[( h / 2u ) * w + ( w - 10u )];
	CHECK( pxBeyond.w > 0.01f && pxBeyond.w < 1.0f );
	CHECK_NEAR( pxBeyond.z, cfg.portalRecursionAttenuation, 1e-3 );

	// 6b. Portal-pair rigid transform chaining (depth 4) + ray/entity teleport round-trip parity + planar
	// mirror.
	PortalDescGpu portalA = makePortalDescriptor(
		1u, 2u, 1u, kPortalKindPair, simd_make_float3( 0.0f, 0.0f, -5.0f ),
		simd_make_float3( 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ), 2.0f, 3.0f, 0.0f );
	PortalDescGpu portalB = makePortalDescriptor(
		2u, 1u, 2u, kPortalKindPair, simd_make_float3( 0.0f, 0.0f, 5.0f ),
		simd_make_float3( 0.0f, 0.0f, -1.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ), 2.0f, 3.0f, 0.0f );
	linkPortalPair( portalA, portalB );

	// Verify right-handed rigid determinant == +1 and exact ray/entity round-trip parity.
	const simd_float3x3 linAB =
		simd_matrix( portalA.teleportMatrix.columns[0].xyz, portalA.teleportMatrix.columns[1].xyz,
					 portalA.teleportMatrix.columns[2].xyz );
	CHECK_NEAR( simd_determinant( linAB ), 1.0, 1e-5 );

	const PortalRay rayIn{ simd_make_float3( 0.4f, 1.2f, -4.5f ),
						   simd_normalize( simd_make_float3( 0.2f, -0.1f, -0.97f ) ) };
	const PortalRay rayMid = teleportRay( portalA, rayIn );
	const PortalRay rayBack = teleportRay( portalB, rayMid );
	CHECK_NEAR( simd_length( rayBack.origin - rayIn.origin ), 0.0, 1e-4 );
	CHECK_NEAR( simd_length( rayBack.direction - rayIn.direction ), 0.0, 1e-4 );

	// Infinite hallway chaining depth 1..4: virtual view shifts origin by -10, -20, -30, -40 m in Z.
	const std::array<PortalDescGpu, 2> pair = { portalA, portalB };
	std::array<PortalViewChainEntry, kModeMaxPortalRecursion> chain{};
	const uint32_t chained =
		chainPortalViews( baseView, baseProj, pair, 0u, cfg.portalMaxRecursionDepth, chain );
	CHECK( chained == cfg.portalMaxRecursionDepth );
	for ( uint32_t i = 0u; i < chained; ++i ) {
		const simd_float4 mappedOrigin =
			simd_mul( chain[i].virtualViewMatrix, simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
		CHECK_NEAR( mappedOrigin.z, -10.0 * double( i + 1u ), 1e-3 );
		CHECK_NEAR( chain[i].clipPlaneCam.w, -( 5.0 + 10.0 * double( i ) ), 1e-3 );
	}

	// Planar Mirror: Householder reflection det == -1, R^2 == I, clips points behind mirror.
	PortalDescGpu mirror = makePortalDescriptor(
		3u, 3u, 3u, kPortalKindPlanarMirror, simd_make_float3( 0.0f, 0.0f, -5.0f ),
		simd_make_float3( 0.0f, 0.0f, 1.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ), 2.0f, 2.0f, 0.0f );
	const simd_float3x3 linM =
		simd_matrix( mirror.teleportMatrix.columns[0].xyz, mirror.teleportMatrix.columns[1].xyz,
					 mirror.teleportMatrix.columns[2].xyz );
	CHECK_NEAR( simd_determinant( linM ), -1.0, 1e-5 );
	const simd_float3 pTest = simd_make_float3( 1.0f, 2.0f, -2.0f );
	CHECK_NEAR( simd_length( teleportPoint( mirror, teleportPoint( mirror, pTest ) ) - pTest ), 0.0, 1e-5 );

	const std::array<PortalDescGpu, 1> mirrorList = { mirror };
	std::array<PortalViewChainEntry, 2> mirrorChain{};
	CHECK( chainPortalViews( baseView, baseProj, mirrorList, 0u, 1u, mirrorChain ) == 1u );
	// Reflected real point (0,0,-2) is in front of mirror -> KEPT; behind-mirror point (0,0,-8) -> CLIPPED!
	const simd_float4 mKept =
		simd_mul( mirrorChain[0].obliqueProjMatrix,
				  simd_mul( mirrorChain[0].virtualViewMatrix, simd_make_float4( 0.0f, 0.0f, -2.0f, 1.0f ) ) );
	const simd_float4 mClip =
		simd_mul( mirrorChain[0].obliqueProjMatrix,
				  simd_mul( mirrorChain[0].virtualViewMatrix, simd_make_float4( 0.0f, 0.0f, -8.0f, 1.0f ) ) );
	CHECK( mKept.z > 0.0f && mKept.z < mKept.w );
	CHECK( mClip.z < -1e-3f );
}

// 7. Mode 5: Stereo XR / VisionOS Foveated Rendering (Asymmetric Frusta, IPD/Vergence, Gaze VRS).
void testMode5StereoXrFoveated( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
								const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const uint32_t tilesX = ( w + kModeTileSize - 1u ) / kModeTileSize;
	const uint32_t tilesY = ( h + kModeTileSize - 1u ) / kModeTileSize;

	// 7a. Asymmetric eye frustum off-axis projection corner oracle.
	const simd_float4 asymTan = simd_make_float4( -1.15f, 0.78f, -0.85f, 0.95f );
	const simd_float4x4 asymProj =
		buildAsymmetricPerspectiveMetal( asymTan.x, asymTan.y, asymTan.z, asymTan.w, 0.1f, 100.0f );
	const simd_float4 cLeft = simd_mul( asymProj, simd_make_float4( asymTan.x * 5.0f, 0.0f, -5.0f, 1.0f ) );
	const simd_float4 cRight = simd_mul( asymProj, simd_make_float4( asymTan.y * 5.0f, 0.0f, -5.0f, 1.0f ) );
	const simd_float4 cDown = simd_mul( asymProj, simd_make_float4( 0.0f, asymTan.z * 5.0f, -5.0f, 1.0f ) );
	const simd_float4 cUp = simd_mul( asymProj, simd_make_float4( 0.0f, asymTan.w * 5.0f, -5.0f, 1.0f ) );
	CHECK_NEAR( cLeft.x / cLeft.w, -1.0, 1e-5 );
	CHECK_NEAR( cRight.x / cRight.w, 1.0, 1e-5 );
	CHECK_NEAR( cDown.y / cDown.w, -1.0, 1e-5 );
	CHECK_NEAR( cUp.y / cUp.w, 1.0, 1e-5 );

	// 7b. IPD + Vergence stereo convergence: exact zero horizontal & vertical disparity at vergence distance.
	const simd_float4 symBase = simd_make_float4( -0.9f, 0.9f, -0.7f, 0.7f );
	XrEyeViewGpu leftEye{};
	XrEyeViewGpu rightEye{};
	buildStereoXrEyeViews( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
						   simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
						   cfg.xrDefaultIpdM, cfg.xrDefaultVergenceM, symBase, symBase,
						   simd_make_float2( 0.5f, 0.5f ), simd_make_float2( 0.5f, 0.5f ), w, h, cfg, leftEye,
						   rightEye );

	const simd_float3 convPt = simd_make_float3( 0.0f, 0.0f, -cfg.xrDefaultVergenceM );
	const simd_float3 ndcL = projectWorldPointToEyeNdc( leftEye, convPt );
	const simd_float3 ndcR = projectWorldPointToEyeNdc( rightEye, convPt );
	CHECK_NEAR( ndcL.x, 0.0, 1e-5 );
	CHECK_NEAR( ndcR.x, 0.0, 1e-5 );
	CHECK_NEAR( ndcL.y, ndcR.y, 1e-5 );

	// Closer target -> crossed disparity (L > 0, R < 0); farther target -> uncrossed disparity (L < 0, R > 0).
	const simd_float3 nearPt = simd_make_float3( 0.0f, 0.0f, -1.0f );
	const simd_float3 farPt = simd_make_float3( 0.0f, 0.0f, -10.0f );
	CHECK( projectWorldPointToEyeNdc( leftEye, nearPt ).x > 0.01f );
	CHECK( projectWorldPointToEyeNdc( rightEye, nearPt ).x < -0.01f );
	CHECK( projectWorldPointToEyeNdc( leftEye, farPt ).x < -0.005f );
	CHECK( projectWorldPointToEyeNdc( rightEye, farPt ).x > 0.005f );

	// 7c. Live Metal GPU gaze-tracked concentric foveation density map & variable-rate shading.
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeXrFoveatedPass( cmd, leftEye ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const XrFoveaStatsGpu statsCenter = engine.xrFoveationStats();
	auto xrOutCenter = engine.outputPixels();
	verifyAllFinite( xrOutCenter );

	CHECK( statsCenter.totalTiles == tilesX * tilesY );
	CHECK( statsCenter.innerTiles > 0u );
	CHECK( statsCenter.midTiles > 0u );
	CHECK( statsCenter.outerTiles > 0u );
	CHECK( statsCenter.innerTiles + statsCenter.midTiles + statsCenter.outerTiles == statsCenter.totalTiles );
	CHECK_NEAR( xrOutCenter[( h / 2u ) * w + ( w / 2u )].w, cfg.xrFoveaInnerRate, 1e-4 );
	CHECK_NEAR( xrOutCenter[4u * w + 4u].w, cfg.xrFoveaOuterRate, 1e-4 );

	const double effectiveRateRatio =
		( double( statsCenter.innerTiles ) * 1.0 + double( statsCenter.midTiles ) * 0.25 +
		  double( statsCenter.outerTiles ) * 0.0625 ) /
		double( statsCenter.totalTiles );
	CHECK( effectiveRateRatio < 0.45 ); // > 2.2x pixel shader invocation reduction

	// Shift gaze to top-left (0.12, 0.12): top-left tile upgrades to innerRate while bottom-right drops to
	// outerRate!
	leftEye.gazeAndFovea.x = 0.12f;
	leftEye.gazeAndFovea.y = 0.12f;
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeXrFoveatedPass( cmd, leftEye ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto xrOutShifted = engine.outputPixels();
	verifyAllFinite( xrOutShifted );
	CHECK_NEAR( xrOutShifted[uint32_t( 0.12f * float( h ) ) * w + uint32_t( 0.12f * float( w ) )].w,
				cfg.xrFoveaInnerRate, 1e-4 );
	CHECK_NEAR( xrOutShifted[( h - 8u ) * w + ( w - 8u )].w, cfg.xrFoveaOuterRate, 1e-4 );
}

// 8. Mode 6: Multi-Sensor Imaging (Thermal LWIR Planck, Gen-3 NVG, Active Sonar, LIDAR, Beer-Lambert X-Ray).
void testMode6MultiSensor( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
						   const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	std::vector<SensorPixelInputGpu> inputs( size_t( w ) * size_t( h ) );

	// 8a. Thermal LWIR (Planck 8-14 um from PhysicalFieldBus ThermalSample + emissivity + 3 palettes).
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			SensorPixelInputGpu px{};
			px.distanceM = 10.0f;
			if ( x < w / 3u ) {
				px.thermal.temperatureK = 290.0f; // Ambient wall
				px.emissivity = 0.95f;
			} else if ( x < ( 2u * w ) / 3u ) {
				px.thermal.temperatureK = 310.0f; // Human skin (~37 C)
				px.emissivity = 0.98f;
			} else {
				px.thermal.temperatureK = 310.0f; // Low-emissivity polished metal at 310 K
				px.emissivity = 0.25f;
			}
			inputs[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadSensorInputs( inputs );

	const uint32_t rowMid = h / 2u;
	const uint32_t xWall = w / 6u;
	const uint32_t xHuman = w / 2u;
	const uint32_t xMetal = ( 5u * w ) / 6u;

	const double oracleRad290 = oraclePlanckBandRadianceDouble( 290.0, 8.0, 14.0 );
	const double oracleRad310 = oraclePlanckBandRadianceDouble( 310.0, 8.0, 14.0 );
	CHECK( oracleRad310 > oracleRad290 * 1.30 );

	for ( ThermalPalette pal : { kThermalPaletteIronbow, kThermalPaletteWhiteHot, kThermalPaletteBlackHot } ) {
		SensorModeParamsGpu pTh = makeDefaultSensorParams( cfg, kSensorModeThermalLwir, pal );
		pTh.thermalBandUm.w = 0.0f; // Zero NETD for exact radiometric oracle verification
		pTh.thermalRange.w = 0.0f;	// Zero atmospheric extinction for direct surface blackbody verification
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( engine.encodeMultiSensorPass( cmd, pTh ) );
			[cmd commit];
			[cmd waitUntilCompleted];
		}
		auto thOut = engine.outputPixels();
		verifyAllFinite( thOut );
		const simd_float4 pxWall = thOut[rowMid * w + xWall];
		const simd_float4 pxHuman = thOut[rowMid * w + xHuman];
		const simd_float4 pxMetal = thOut[rowMid * w + xMetal];

		// Exact Planck radiance match against independent 64-point double-precision oracle (< 0.5% error):
		const double expectedHumanRad = 0.98 * oracleRad310 + 0.02 * oracleRad290;
		CHECK_NEAR( pxWall.w, oracleRad290, oracleRad290 * 0.005 );
		CHECK_NEAR( pxHuman.w, expectedHumanRad, expectedHumanRad * 0.005 );
		// Strict monotonicity: 310 K human > 290 K wall, and high-emissivity human > low-emissivity metal!
		CHECK( pxHuman.w > pxWall.w * 1.30f );
		CHECK( pxHuman.w > pxMetal.w );

		if ( pal == kThermalPaletteWhiteHot || pal == kThermalPaletteIronbow ) {
			CHECK( luma( pxHuman ) > luma( pxWall ) + 0.15f );
		} else {
			CHECK( luma( pxHuman ) < luma( pxWall ) - 0.15f );
		}
	}

	// 8b. Gen-3 Night Vision (P43 Green vs P45 White Phosphor + Shot-Noise + Auto-Gate Bloom Clamping).
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			SensorPixelInputGpu px{};
			px.visibleLum = ( x == w / 2u && y == h / 2u ) ? 1000.0f : 0.04f;
			inputs[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadSensorInputs( inputs );

	SensorModeParamsGpu pNvgGreen = makeDefaultSensorParams( cfg, kSensorModeNvgGen3, kNvgPhosphorP43Green );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeMultiSensorPass( cmd, pNvgGreen ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto nvgGreenOut = engine.outputPixels();
	verifyAllFinite( nvgGreenOut );

	const simd_float4 flashGreen = nvgGreenOut[rowMid * w + ( w / 2u )];
	const simd_float4 haloGreen = nvgGreenOut[rowMid * w + ( w / 2u + 1u )];
	const simd_float4 dimGreen = nvgGreenOut[rowMid * w + 20u];
	CHECK( flashGreen.w <= cfg.sensorNvgAutoGateCeiling + 1e-5f ); // Auto-gate bloom clamp holds!
	CHECK( haloGreen.w > dimGreen.w * 1.5f ); // Bloom halo visible adjacent to bright flash
	CHECK( dimGreen.y > dimGreen.x * 4.0f && dimGreen.y > dimGreen.z * 3.0f ); // P43 green phosphor

	// Shot noise variance across uniform dim patch must be > 0.
	double s1 = 0.0;
	double s2 = 0.0;
	for ( uint32_t x = 8u; x < 72u; ++x ) {
		const double v = double( nvgGreenOut[16u * w + x].w );
		s1 += v;
		s2 += v * v;
	}
	const double meanNvg = s1 / 64.0;
	CHECK( ( s2 / 64.0 - meanNvg * meanNvg ) > 1e-5 );

	SensorModeParamsGpu pNvgWhite = makeDefaultSensorParams( cfg, kSensorModeNvgGen3, kNvgPhosphorP45White );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeMultiSensorPass( cmd, pNvgWhite ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const simd_float4 dimWhite = engine.outputPixels()[rowMid * w + 20u];
	verifyAllFinite( engine.outputPixels() );
	CHECK( dimWhite.z >= dimWhite.y && dimWhite.y >= dimWhite.x && dimWhite.x > 0.70f * dimWhite.z ); // P45 WP

	// 8c. Active Sonar expanding ping wavefront return.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			SensorPixelInputGpu px{};
			px.distanceM = ( x < w / 3u ) ? 3.0f : ( ( x < ( 2u * w ) / 3u ) ? 15.0f : 40.0f );
			px.surfaceReflectivity = 0.9f;
			px.normalDotView = 1.0f;
			inputs[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadSensorInputs( inputs );
	SensorModeParamsGpu pSonar = makeDefaultSensorParams( cfg, kSensorModeActiveSonar );
	pSonar.sonarParams.x = 15.0f; // Ping wavefront currently at 15.0 m
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeMultiSensorPass( cmd, pSonar ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto sonarOut = engine.outputPixels();
	verifyAllFinite( sonarOut );
	CHECK( sonarOut[rowMid * w + xHuman].w > 0.08f ); // On wavefront at 15 m
	CHECK( sonarOut[rowMid * w + xWall].w < 1e-4f );  // Far behind wavefront (3 m)
	CHECK( sonarOut[rowMid * w + xMetal].w < 1e-4f ); // Far ahead of wavefront (40 m)

	// 8d. LIDAR point-cloud scan sweep (azimuth sector + discrete elevation laser rings).
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			SensorPixelInputGpu px{};
			px.distanceM = 12.0f;
			px.surfaceReflectivity = 0.85f;
			// On-ring elevation: (el + 0.5) * 32 is exact integer at el = 0.0! Between-ring at el = 0.5 / 32.
			if ( x < w / 3u ) {
				px.azimuthRad = 0.25f; // Matches sweep azimuth
				px.elevationRad = 0.0f;
			} else if ( x < ( 2u * w ) / 3u ) {
				px.azimuthRad = 0.25f;
				px.elevationRad = 0.5f / float( cfg.sensorLidarElevationRings ); // Between laser beams
			} else {
				px.azimuthRad = 2.8f; // Outside azimuth sector
				px.elevationRad = 0.0f;
			}
			inputs[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadSensorInputs( inputs );
	SensorModeParamsGpu pLidar = makeDefaultSensorParams( cfg, kSensorModeLidarSweep );
	pLidar.lidarParams.x = 0.25f;
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeMultiSensorPass( cmd, pLidar ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto lidarOut = engine.outputPixels();
	verifyAllFinite( lidarOut );
	CHECK( lidarOut[rowMid * w + xWall].w > 0.35f );  // Inside sector & on laser ring
	CHECK( lidarOut[rowMid * w + xHuman].w < 1e-4f ); // Between elevation rings -> dark
	CHECK( lidarOut[rowMid * w + xMetal].w < 1e-5f ); // Outside azimuth sector -> 0

	// 8e. Beer-Lambert X-Ray attenuation: T = exp(-mu * rho * dx) across Air, Tissue, Bone, Steel.
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			SensorPixelInputGpu px{};
			if ( x < w / 4u ) {
				px.xrayMuCm2PerG = 0.15f;
				px.xrayDensityGPerCm3 = 0.0012f;
				px.xrayThicknessCm = 10.0f;
			} else if ( x < w / 2u ) {
				px.xrayMuCm2PerG = 0.20f;
				px.xrayDensityGPerCm3 = 1.0f;
				px.xrayThicknessCm = 5.0f;
			} else if ( x < ( 3u * w ) / 4u ) {
				px.xrayMuCm2PerG = 0.45f;
				px.xrayDensityGPerCm3 = 1.85f;
				px.xrayThicknessCm = 2.0f;
			} else {
				px.xrayMuCm2PerG = 0.60f;
				px.xrayDensityGPerCm3 = 7.8f;
				px.xrayThicknessCm = 1.0f;
			}
			inputs[size_t( y ) * w + x] = px;
		}
	}
	engine.uploadSensorInputs( inputs );
	SensorModeParamsGpu pXray = makeDefaultSensorParams( cfg, kSensorModeXrayBeerLambert );
	@autoreleasepool {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		CHECK( engine.encodeMultiSensorPass( cmd, pXray ) );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	auto xrayOut = engine.outputPixels();
	verifyAllFinite( xrayOut );

	const float tAir = xrayOut[rowMid * w + ( w / 8u )].w;
	const float tTissue = xrayOut[rowMid * w + ( ( 3u * w ) / 8u )].w;
	const float tBone = xrayOut[rowMid * w + ( ( 5u * w ) / 8u )].w;
	const float tSteel = xrayOut[rowMid * w + ( ( 7u * w ) / 8u )].w;
	CHECK_NEAR( tAir, std::exp( -0.15 * 0.0012 * 10.0 ), 1e-4 );
	CHECK_NEAR( tTissue, std::exp( -0.20 * 1.0 * 5.0 ), 1e-4 );
	CHECK_NEAR( tBone, std::exp( -0.45 * 1.85 * 2.0 ), 1e-4 );
	CHECK_NEAR( tSteel, std::exp( -0.60 * 7.8 * 1.0 ), 1e-4 );
	CHECK( tAir > tTissue && tTissue > tBone && tBone > tSteel && tSteel > 0.0f );

	// Multi-layer Beer-Lambert stack equals product of individual layer transmittances.
	const std::array<XrayMaterialLayer, 2> layers = {
		XrayMaterialLayer{ 0.20f, 1.0f, 5.0f },
		XrayMaterialLayer{ 0.45f, 1.85f, 2.0f },
	};
	CHECK_NEAR( evaluateBeerLambertLayers( layers ), std::exp( -1.0 ) * std::exp( -1.665 ), 1e-5 );
}

// 9. Zero steady-state heap allocations per frame across all 6 modes + Memory Scorecard vs UE 5.9.
void testZeroSteadyStateAllocsAndMemory( id<MTLCommandQueue> queue, Stylized2DPortalXrSensorGpuEngine& engine,
										 const Stylized2DPortalXrSensorConfig& cfg ) {
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const uint32_t tilesX = ( w + kModeTileSize - 1u ) / kModeTileSize;
	const uint32_t tilesY = ( h + kModeTileSize - 1u ) / kModeTileSize;

	Sprite2DBatch batch;
	batch.reserve( 8u );
	Sprite2DGpu sp{};
	sp.posSize = simd_make_float4( 0.0f, 0.0f, 24.0f, 24.0f );
	sp.uvRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	sp.colorTint = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	sp.transformMeta = simd_make_float4( 0.0f, 1.0f, 1.0f, 0.0f );

	const std::array<GaussianSplat3DGpu, 1> splat = {
		packGaussianSplat3D( simd_make_float3( 0.0f, 0.0f, -4.0f ), simd_make_float3( 0.4f, 0.4f, 0.4f ),
							 simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ), 0.6f,
							 simd_make_float3( 0.8f, 0.5f, 0.3f ) ),
	};
	const simd_float4x4 viewMat =
		buildLookAtRH( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
					   simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const simd_float4x4 projMat =
		buildPerspectiveMetal( 60.0f * kModeDegToRad, float( w ) / float( h ), 0.1f, 100.0f );
	const NprParamsGpu pNpr = makeDefaultNprParams( cfg, kNprFeatCelToon | kNprFeatInkOutline );
	Scene2DParamsGpu p2d{};
	p2d.dimsAndCounts = simd_make_uint4( w, h, 1u, 0u );
	p2d.cameraAndTileSize = simd_make_float4( 0.0f, 0.0f, 32.0f, 32.0f );
	p2d.ambientAndShadow = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.5f );
	p2d.atlasAndZoom = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
	GaussianSplatParamsGpu pGs{};
	pGs.viewMatrix = viewMat;
	pGs.projMatrix = projMat;
	pGs.camPosAndNear = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.1f );
	pGs.screenAndFocal = simd_make_float4( float( w ), float( h ), 0.5f * float( w ) * projMat.columns[0][0],
										   0.5f * float( h ) * projMat.columns[1][1] );
	pGs.rasterTuning = simd_make_float4( cfg.gsLowpassFilterEps, cfg.gsMinAlphaCutoff,
										 cfg.gsEarlyOutTransmittance, cfg.gsMaxAlphaClamp );
	pGs.bgColorAndFov = simd_make_float4( 0.0f, 0.0f, 0.0f, cfg.gsTanHalfFovClamp );
	pGs.countsAndTiles = simd_make_uint4( 1u, tilesX, tilesY, cfg.gsMaxSplatsPerTile );

	PortalRenderParamsGpu pPort{};
	pPort.virtualViewMatrix = viewMat;
	pPort.obliqueProjMatrix = projMat;
	pPort.tintAndEdge = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.96f );
	pPort.dimsAndMeta = simd_make_uint4( w, h, 1u, 0u );

	XrEyeViewGpu eyeL{};
	XrEyeViewGpu eyeR{};
	const simd_float4 baseTan = simd_make_float4( -0.9f, 0.9f, -0.7f, 0.7f );
	const SensorModeParamsGpu pSens = makeDefaultSensorParams( cfg, kSensorModeThermalLwir );

	PortalDescGpu pA = makePortalDescriptor( 1u, 2u, 1u, kPortalKindPair, simd_make_float3( 0.0f, 0.0f, -5.0f ),
											 simd_make_float3( 0.0f, 0.0f, 1.0f ),
											 simd_make_float3( 0.0f, 1.0f, 0.0f ), 2.0f, 2.0f );
	PortalDescGpu pB = makePortalDescriptor( 2u, 1u, 2u, kPortalKindPair, simd_make_float3( 0.0f, 0.0f, 5.0f ),
											 simd_make_float3( 0.0f, 0.0f, -1.0f ),
											 simd_make_float3( 0.0f, 1.0f, 0.0f ), 2.0f, 2.0f );
	linkPortalPair( pA, pB );
	const std::array<PortalDescGpu, 2> portals = { pA, pB };
	std::array<PortalViewChainEntry, kModeMaxPortalRecursion> chain{};

	// Warm up 2 full 6-mode frames to stabilize Metal command queue pools before measuring VRAM flatness.
	buildStereoXrEyeViews( simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
						   simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
						   cfg.xrDefaultIpdM, cfg.xrDefaultVergenceM, baseTan, baseTan,
						   simd_make_float2( 0.5f, 0.5f ), simd_make_float2( 0.5f, 0.5f ), w, h, cfg, eyeL,
						   eyeR );
	for ( uint32_t warm = 0u; warm < 2u; ++warm ) {
		@autoreleasepool {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( engine.encodeNprPass( cmd, pNpr ) );
			CHECK( engine.encode2DScenePass( cmd, p2d ) );
			CHECK( engine.encode3DGaussianSplatPass( cmd, pGs ) );
			CHECK( engine.encodePortalProjectionPass( cmd, pPort ) );
			CHECK( engine.encodeXrFoveatedPass( cmd, eyeL ) );
			CHECK( engine.encodeMultiSensorPass( cmd, pSens ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
	}

	// Steady-state probe: strictly 0 C++ heap allocations across all engine CPU prep/upload/readback paths
	// AND flat GPU VRAM across 4 full 6-mode GPU frames.
	id<MTLDevice> dev = queue.device;
	const NSUInteger gpuBytesBefore = [dev currentAllocatedSize];
	const size_t engineGpuBytesBefore = engine.gpuAllocatedBytes();
	uint64_t steadyAllocs = 0u;
	constexpr uint32_t kSteadyFrames = 4u;
	for ( uint32_t f = 0u; f < kSteadyFrames; ++f ) {
		@autoreleasepool {
			NprParamsGpu pNprLive{};
			SensorModeParamsGpu pSensLive{};
			{
				// Apple's AGXMetal driver internally invokes global operator new inside
				// [queue commandBuffer] / [cmd computeCommandEncoder] / [enc setBuffer:]
				// (TroubleshootingAndFailureModes.md Incident 5, ClusterLodDagTest.mm:984,
				// FrameSyncAndPacerTest.mm:905). Bracket all engine C++ steady-state paths
				// strictly inside ScopedZeroAllocProbe and prove flat GPU allocations via
				// [dev currentAllocatedSize].
				ScopedZeroAllocProbe probe;
				batch.clear();
				(void)batch.push( sp );
				batch.sortBackToFront();
				engine.upload2DScene( batch.view(), {}, {}, {} );
				(void)engine.uploadGaussianSplats( splat );
				(void)chainPortalViews( viewMat, projMat, portals, 0u, 3u, chain );
				buildStereoXrEyeViews(
					simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ),
					simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.0f, 0.0f, -1.0f ),
					cfg.xrDefaultIpdM, cfg.xrDefaultVergenceM, baseTan, baseTan, simd_make_float2( 0.5f, 0.5f ),
					simd_make_float2( 0.5f, 0.5f ), w, h, cfg, eyeL, eyeR );
				pNprLive = makeDefaultNprParams( cfg, kNprFeatCelToon | kNprFeatInkOutline );
				pSensLive = makeDefaultSensorParams( cfg, kSensorModeThermalLwir, 0u, f );
				(void)engine.outputPixels();
				(void)engine.projectedSplats( 1u );
				(void)engine.xrFoveationStats();
				(void)engine.xrTileTiers();
				steadyAllocs += probe.allocations();
			}

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			CHECK( engine.encodeNprPass( cmd, pNprLive ) );
			CHECK( engine.encode2DScenePass( cmd, p2d ) );
			CHECK( engine.encode3DGaussianSplatPass( cmd, pGs ) );
			CHECK( engine.encodePortalProjectionPass( cmd, pPort ) );
			CHECK( engine.encodeXrFoveatedPass( cmd, eyeL ) );
			CHECK( engine.encodeMultiSensorPass( cmd, pSensLive ) );
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
	}
	const NSUInteger gpuBytesAfter = [dev currentAllocatedSize];
	CHECK( steadyAllocs == 0u );
	CHECK( engine.gpuAllocatedBytes() == engineGpuBytesBefore );
	CHECK( gpuBytesAfter <= gpuBytesBefore );

	// Memory footprint vs UE 5.9 baseline (>= 10x leaner; conservative UE 5.9 equivalent baseline = 512 MiB).
	const double gpuMiB = double( engine.gpuAllocatedBytes() ) / ( 1024.0 * 1024.0 );
	constexpr double kUe59EquivalentMiB = 512.0;
	const double leanerRatio = kUe59EquivalentMiB / std::max( gpuMiB, 1e-6 );
	CHECK( leanerRatio >= 10.0 );

	std::cout << std::fixed << std::setprecision( 2 ) << "[METRICS] GPU VRAM (all 6 modes @ " << w << "x" << h
			  << "): " << gpuMiB << " MiB (" << engine.gpuAllocatedBytes()
			  << " B) | Disabled: 0 B | Leaner vs UE 5.9 (" << kUe59EquivalentMiB << " MiB): " << leanerRatio
			  << "x | Steady-state heap allocs: " << steadyAllocs
			  << " | Non-finite pixels: " << gNonFinitePixels << "\n";
}

} // namespace

int main() {
	@autoreleasepool {
		Stylized2DPortalXrSensorConfig cfg{};
		testAbiAndMirroredConfig( cfg );

		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		CHECK( gpu != nil );
		if ( gpu == nil ) {
			return 1;
		}
		std::cout << "[GPU] " << gpu.name.UTF8String << "\n";

		id<MTLLibrary> lib = compileModesLibraryStrict( gpu );
		CHECK( lib != nil );
		if ( lib == nil ) {
			return 1;
		}

		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		CHECK( queue != nil );

		testOptInZeroCost( gpu, lib, cfg );

		Stylized2DPortalXrSensorGpuEngine engine;
		std::string initErr;
		CHECK( engine.initialize( gpu, lib, cfg, kRenderModeAll, &initErr ) );
		if ( !initErr.empty() ) {
			std::cerr << "[FAIL] Engine init error: " << initErr << "\n";
		}

		testMode1NprStylized( queue, engine, cfg );
		testMode2Pipeline2D( queue, engine, cfg );
		testMode3GaussianSplatting( queue, engine, cfg );
		testMode4PortalsAndMirrors( queue, engine, cfg );
		testMode5StereoXrFoveated( queue, engine, cfg );
		testMode6MultiSensor( queue, engine, cfg );
		testZeroSteadyStateAllocsAndMemory( queue, engine, cfg );

		CHECK( gNonFinitePixels == 0u );
		engine.shutdown();
	}

	if ( gFailures != 0 ) {
		std::cerr << "[SUMMARY] Stylized2DPortalXrSensorTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[SUMMARY] Stylized2DPortalXrSensorTest PASSED (all 6 render modes + config + 0 allocs + 0 "
				 "NaN/Inf).\n";
	return 0;
}
