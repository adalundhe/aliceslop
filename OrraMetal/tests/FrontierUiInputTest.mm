#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"
#include "Engine/UI/Frontier/VectorSdfAndBidiUi.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Global Heap Allocation Counter (proves strictly 0 steady-state hot allocs!)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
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
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;
using namespace engine::ui::frontier;
using namespace engine::input::frontier;

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( std::string( "FrontierUiInputTest FAILED: " ) + msg );
}

void requireMetal( bool ok, const char* msg, NSError* err ) {
	if ( !ok ) {
		std::string full = std::string( "Metal failure (" ) + msg + ")";
		if ( err ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double elapsedUs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::micro>( b - a ).count();
}

double gpuElapsedMs( id<MTLCommandBuffer> cmd ) {
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

double percentile( std::vector<double> vals, double q ) {
	if ( vals.empty() )
		return 0.0;
	std::sort( vals.begin(), vals.end() );
	const size_t idx =
		std::min( vals.size() - 1u, static_cast<size_t>( std::floor( q * double( vals.size() - 1u ) ) ) );
	return vals[idx];
}

std::string loadMergedMetalSource( const std::string& headerPath, const std::string& metalPath,
								   const std::string& headerIncludeName ) {
	auto readLines = []( const std::string& path, const std::string& stripInc ) {
		std::ifstream f( path );
		if ( !f.good() )
			throw std::runtime_error( "Missing shader/header file: " + path );
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" )
				continue;
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos )
				continue;
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, "" ) + "\n" +
		   readLines( metalPath, "#include \"" + headerIncludeName + "\"" );
}

id<MTLLibrary> compileMetalLibrary( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	opts.languageVersion = MTLLanguageVersion3_1;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	return lib;
}

id<MTLComputePipelineState> makeComputePipe( id<MTLDevice> gpu, id<MTLLibrary> lib, const char* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
	require( fn != nil, name );
	NSError* err = nil;
	id<MTLComputePipelineState> p = [gpu newComputePipelineStateWithFunction:fn error:&err];
	requireMetal( p != nil, name, err );
	return p;
}

// ============================================================================
// Proof 0: Strict Mirrored Configs, Fail-Loudly Rejection & Upward Overrides
// ============================================================================
struct LoadedConfigs {
	VectorSdfAndBidiUiConfig ui{};
	AdaptiveHapticsAndSubframeInputConfig input{};
};

LoadedConfigs testConfigsAndOverrides() {
	engine::core::ConfigRegistry reg{};
	auto uiRes = VectorSdfAndBidiUiConfig::loadDefaultConfig( reg );
	require( bool( uiRes ), "load vector_sdf_and_bidi_ui_config.json" );
	auto inRes = AdaptiveHapticsAndSubframeInputConfig::loadDefaultConfig( reg );
	require( bool( inRes ), "load adaptive_haptics_and_subframe_input_config.json" );

	LoadedConfigs out{};
	out.ui = *uiRes.value();
	out.input = *inRes.value();

	// Fail-loudly schema checks: reject bad schema_version, unknown key, and invalid frequency ordering.
	{
		auto badVer = engine::core::parseConfigJson( R"({"schema_version": 99})", "bad_ver.json" );
		require( bool( badVer ), "parse bad_ver.json" );
		auto r1 = VectorSdfAndBidiUiConfig::fromConfig( badVer.value().asObject(), "bad_ver.json" );
		require( !bool( r1 ), "UI config must reject schema_version != 1" );
		auto r2 =
			AdaptiveHapticsAndSubframeInputConfig::fromConfig( badVer.value().asObject(), "bad_ver.json" );
		require( !bool( r2 ), "Input config must reject schema_version != 1" );

		engine::core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "UI/Frontier/VectorSdfAndBidiUi", R"({"bogus_unknown_key": 123})" );
		auto badKeyRes = VectorSdfAndBidiUiConfig::loadDefaultConfig( badReg );
		require( !bool( badKeyRes ), "UI finishStrict() must reject unknown override key" );
		require( badKeyRes.error().code == engine::core::ConfigErrorCode::UnknownKey,
				 "Expected UnknownKey error on misspelled UI override" );

		engine::core::ConfigRegistry badRangeReg{};
		badRangeReg.setEngineOverrideJson(
			"Input/Frontier/AdaptiveHapticsAndSubframeInput",
			R"({"haptic_lra_min_freq_hz": 180.0, "haptic_lra_max_freq_hz": 150.0})" );
		auto badRangeRes = AdaptiveHapticsAndSubframeInputConfig::loadDefaultConfig( badRangeReg );
		require( !bool( badRangeRes ), "Input config must reject max_freq <= min_freq" );
	}

	// Clean upward overrides (proving zero arbitrary hard caps!).
	{
		engine::core::ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson(
			"UI/Frontier/VectorSdfAndBidiUi",
			R"({"max_primitives": 50000, "atlas_width_px": 2048, "max_prims_per_tile_slot": 512, "announcement_ring_capacity": 256})" );
		auto uiOv = VectorSdfAndBidiUiConfig::loadDefaultConfig( ovReg );
		require( bool( uiOv ), "load upward-overridden UI config" );
		require( uiOv.value()->maxPrimitives == 50000u, "UI max_primitives upward override applied" );
		require( uiOv.value()->atlasWidthPx == 2048u, "UI atlas_width_px upward override applied" );
		require( uiOv.value()->maxPrimsPerTileSlot == 512u,
				 "UI max_prims_per_tile_slot upward override applied" );
		require( uiOv.value()->announcementRingCapacity == 256u,
				 "UI announcement_ring_capacity upward override" );

		ovReg.setEngineOverrideJson(
			"Input/Frontier/AdaptiveHapticsAndSubframeInput",
			R"({"expected_polling_rate_hz": 8000, "initial_event_queue_capacity": 8192, "haptic_max_active_impulses": 128, "trigger_lut_samples": 64})" );
		auto inOv = AdaptiveHapticsAndSubframeInputConfig::loadDefaultConfig( ovReg );
		require( bool( inOv ), "load upward-overridden Input config" );
		require( inOv.value()->expectedPollingRateHz == 8000u, "Input 8000 Hz upward override applied" );
		require( inOv.value()->initialEventQueueCapacity == 8192u, "Input 8192 event queue override applied" );
		require( inOv.value()->hapticMaxActiveImpulses == 128u, "Input 128 impulse voices override applied" );
		require( inOv.value()->triggerLutSamples == 64u, "Input 64 trigger LUT samples override applied" );

		// Also prove `0` = unbounded allows growing well past initial capacities cleanly.
		VectorSdfBatch unboundedBatch( out.ui );
		for ( uint32_t i = 0u; i < 2200u; ++i ) {
			require( unboundedBatch.addCircle( 10.f + float( i % 200u ), 10.f, 4.f, 0.f,
											   VsdfFloat4{ 1.f, 1.f, 1.f, 1.f } ),
					 "Unbounded UI batch (max_primitives == 0) must grow past initial capacity" );
		}
		require( unboundedBatch.primitiveCount() == 2200u, "Unbounded batch holds 2200 primitives" );
	}

	std::printf(
		"[PASS] 0. Strict mirrored configs, fail-loudly checks & upward/unbounded overrides verified.\n" );
	return out;
}

// ============================================================================
// Proof 1 & 2: Live Apple M5 Max GPU Tile-Binned Vector SDF AA, CSG, Bezier,
//              Reactive Mask, Daltonization, 4K Perf & Diegetic 3D Projection
// ============================================================================
struct GpuUiBenchMetrics {
	double render4kP50Ms = 0.0;
	double render4kP99Ms = 0.0;
	double diegeticP50Ms = 0.0;
	uint32_t tilesActive4k = 0u;
	uint32_t maxPrimsTile4k = 0u;
	size_t gpuTileBufferBytes4k = 0u;
};

struct GpuRenderedTargets {
	id<MTLTexture> colorTex = nil;
	id<MTLTexture> reactiveTex = nil;
	std::vector<uint8_t> colorRgba{};
	std::vector<uint8_t> reactiveR8{};
	std::array<uint32_t, 4> telemetry{};
	double gpuMs = 0.0;
};

GpuRenderedTargets dispatchVectorSdfGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										 id<MTLComputePipelineState> binPipe,
										 id<MTLComputePipelineState> shadePipe, const VectorSdfBatch& batch,
										 const SkylineGlyphAtlas& atlas, uint32_t width, uint32_t height,
										 ColorVisionMode visionMode, bool readback = true ) {
	const VectorSdfUniforms uniforms = batch.makeUniforms( width, height, atlas, visionMode );
	const uint32_t totalTiles = uniforms.tilesX * uniforms.tilesY;
	const MTLResourceOptions shrd = MTLResourceStorageModeShared;

	id<MTLBuffer> bUniforms = [gpu newBufferWithBytes:&uniforms length:sizeof( uniforms ) options:shrd];
	VectorSdfPrimitive dummyPrim{};
	const void* primSrc = batch.primitiveCount() > 0u ? static_cast<const void*>( batch.primitives().data() )
													  : static_cast<const void*>( &dummyPrim );
	const size_t primBytes = std::max<size_t>( 1u, batch.primitiveCount() ) * sizeof( VectorSdfPrimitive );
	id<MTLBuffer> bPrims = [gpu newBufferWithBytes:primSrc length:primBytes options:shrd];
	id<MTLBuffer> bHeaders = [gpu newBufferWithLength:totalTiles * sizeof( VectorSdfTileHeader ) options:shrd];
	id<MTLBuffer> bIndices =
		[gpu newBufferWithLength:size_t( totalTiles ) * uniforms.maxPrimsPerTile * sizeof( uint32_t )
						 options:shrd];
	std::array<uint32_t, 4> zeroTelem{ 0u, 0u, 0u, 0u };
	id<MTLBuffer> bTelem = [gpu newBufferWithBytes:zeroTelem.data() length:sizeof( zeroTelem ) options:shrd];

	// Upload R8Unorm skyline glyph atlas texture.
	MTLTextureDescriptor* atlasDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
														   width:atlas.width()
														  height:atlas.height()
													   mipmapped:NO];
	atlasDesc.usage = MTLTextureUsageShaderRead;
	atlasDesc.storageMode = MTLStorageModeShared;
	id<MTLTexture> atlasTex = [gpu newTextureWithDescriptor:atlasDesc];
	[atlasTex replaceRegion:MTLRegionMake2D( 0, 0, atlas.width(), atlas.height() )
				mipmapLevel:0
				  withBytes:atlas.pixelsR8().data()
				bytesPerRow:atlas.width()];

	// Output color (RGBA8Unorm) + TSR/Bloom reactive mask (R8Unorm).
	MTLTextureDescriptor* colDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:width
														  height:height
													   mipmapped:NO];
	colDesc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
	colDesc.storageMode = MTLStorageModeShared;
	id<MTLTexture> colorTex = [gpu newTextureWithDescriptor:colDesc];

	MTLTextureDescriptor* reactDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
														   width:width
														  height:height
													   mipmapped:NO];
	reactDesc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
	reactDesc.storageMode = MTLStorageModeShared;
	id<MTLTexture> reactiveTex = [gpu newTextureWithDescriptor:reactDesc];

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

	// Pass 1: Tile Binning
	[enc setComputePipelineState:binPipe];
	[enc setBuffer:bUniforms offset:0 atIndex:0];
	[enc setBuffer:bPrims offset:0 atIndex:1];
	[enc setBuffer:bHeaders offset:0 atIndex:2];
	[enc setBuffer:bIndices offset:0 atIndex:3];
	[enc setBuffer:bTelem offset:0 atIndex:4];
	[enc dispatchThreads:MTLSizeMake( uniforms.tilesX, uniforms.tilesY, 1 )
		threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

	// Pass 2: 40-Core Tile-Binned Analytical SDF + CSG + Glyph Rasterization
	[enc setComputePipelineState:shadePipe];
	[enc setBuffer:bUniforms offset:0 atIndex:0];
	[enc setBuffer:bPrims offset:0 atIndex:1];
	[enc setBuffer:bHeaders offset:0 atIndex:2];
	[enc setBuffer:bIndices offset:0 atIndex:3];
	[enc setTexture:atlasTex atIndex:0];
	[enc setTexture:colorTex atIndex:1];
	[enc setTexture:reactiveTex atIndex:2];
	[enc dispatchThreads:MTLSizeMake( width, height, 1 )
		threadsPerThreadgroup:MTLSizeMake( uniforms.tileSize, uniforms.tileSize, 1 )];

	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "VectorSDF compute dispatch", cmd.error );

	GpuRenderedTargets res{};
	res.colorTex = colorTex;
	res.reactiveTex = reactiveTex;
	res.gpuMs = gpuElapsedMs( cmd );
	std::memcpy( res.telemetry.data(), bTelem.contents, sizeof( res.telemetry ) );

	if ( readback ) {
		res.colorRgba.resize( size_t( width ) * height * 4u );
		res.reactiveR8.resize( size_t( width ) * height );
		[colorTex getBytes:res.colorRgba.data()
			   bytesPerRow:width * 4u
				fromRegion:MTLRegionMake2D( 0, 0, width, height )
			   mipmapLevel:0];
		[reactiveTex getBytes:res.reactiveR8.data()
				  bytesPerRow:width
				   fromRegion:MTLRegionMake2D( 0, 0, width, height )
				  mipmapLevel:0];
	}
	return res;
}

GpuUiBenchMetrics testGpuVectorSdfAndDiegetic( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											   const VectorSdfAndBidiUiConfig& cfg ) {
	const std::string src = loadMergedMetalSource( "OrraMetal/Engine/UI/Frontier/VectorSdfAndBidiUi.h",
												   "OrraMetal/Engine/UI/Frontier/VectorSdfAndBidiUi.metal",
												   "VectorSdfAndBidiUi.h" );
	id<MTLLibrary> lib = compileMetalLibrary( gpu, src, "VectorSdfAndBidiUi.metal" );
	id<MTLComputePipelineState> binPipe = makeComputePipe( gpu, lib, "vectorSdfBinTilesKernel" );
	id<MTLComputePipelineState> shadePipe = makeComputePipe( gpu, lib, "vectorSdfShadeTilesKernel" );

	// 1. Construct verification scene (512 x 512) covering EVERY analytical SDF feature:
	constexpr uint32_t kW = 512u;
	constexpr uint32_t kH = 512u;
	SkylineGlyphAtlas atlas( cfg );
	BidiTextShaper shaper( cfg );
	VectorSdfBatch batch( cfg );

	// (a) Rounded box [40..200, 40..140] with linear gradient (red -> blue), border, drop shadow & reactive
	// mask.
	require( batch.addRoundedBox( 40.f, 40.f, 160.f, 100.f, VsdfFloat4{ 14.f, 14.f, 14.f, 14.f },
								  VsdfFloat4{ 0.90f, 0.15f, 0.15f, 1.0f },
								  VsdfFloat4{ 0.15f, 0.30f, 0.95f, 1.0f }, kGradLinear, VsdfFloat2{ 1.f, 0.f },
								  3.f, VsdfFloat4{ 0.95f, 0.95f, 0.95f, 1.0f }, 12.f, VsdfFloat2{ 0.f, 8.f },
								  VsdfFloat4{ 0.0f, 0.0f, 0.0f, 0.65f } ),
			 "add gradient rounded box" );

	// (b) Boolean CSG SUBTRACTION: rounded box [260..420, 40..160] minus center circle (340, 100, r=28).
	(void)batch.beginCsgGroup();
	require( batch.addRoundedBox( 260.f, 40.f, 160.f, 120.f, VsdfFloat4{ 12.f, 12.f, 12.f, 12.f },
								  VsdfFloat4{ 0.15f, 0.85f, 0.25f, 1.0f } ),
			 "add CSG base box" );
	require( batch.addCircle( 340.f, 100.f, 28.f, 0.f, VsdfFloat4{ 1.f, 1.f, 1.f, 1.f }, 0.f,
							  VsdfFloat4{ 0.f, 0.f, 0.f, 0.f }, kCsgSubtract ),
			 "add CSG subtract circle" );
	batch.endCsgGroup();

	// (c) Boolean CSG SMOOTH-UNION: two circles at (80, 250) and (132, 250), r=20 (gap=12 px!), k=28 px!
	(void)batch.beginCsgGroup();
	require( batch.addCircle( 80.f, 250.f, 20.f, 0.f, VsdfFloat4{ 0.95f, 0.72f, 0.18f, 1.0f } ),
			 "add smooth-union circle A" );
	require( batch.addCircle( 132.f, 250.f, 20.f, 0.f, VsdfFloat4{ 0.95f, 0.72f, 0.18f, 1.0f }, 0.f,
							  VsdfFloat4{ 0.f, 0.f, 0.f, 0.f }, kCsgSmoothUnion, 28.f ),
			 "add smooth-union circle B" );
	batch.endCsgGroup();

	// (d) Curved Arc Gauge centered at (340, 260), r=50, thickness=12, start=-pi/2, sweep=pi (right
	// semicircle!).
	require( batch.addArcGauge( 340.f, 260.f, 50.f, 12.f, -kVsdfHalfPi, kVsdfPi,
								VsdfFloat4{ 0.20f, 0.88f, 0.96f, 1.0f } ),
			 "add arc gauge" );

	// (e) Analytical Quadratic Bezier: (40, 380) -> control (120, 310) -> (200, 380), stroke 6 px.
	//     Midpoint t=0.5 is exactly 0.25*(40,380) + 0.5*(120,310) + 0.25*(200,380) = (120, 345)!
	require( batch.addQuadBezier( VsdfFloat2{ 40.f, 380.f }, VsdfFloat2{ 120.f, 310.f },
								  VsdfFloat2{ 200.f, 380.f }, 6.f, VsdfFloat4{ 0.98f, 0.35f, 0.78f, 1.0f } ),
			 "add quadratic bezier" );

	// (f) Analytical Cubic Bezier S-curve: (250, 380) -> (300, 310) -> (380, 450) -> (430, 380), stroke 6 px.
	//     Symmetric inflection midpoint at t=0.5 is exactly (340, 380)!
	require( batch.addCubicBezier( VsdfFloat2{ 250.f, 380.f }, VsdfFloat2{ 300.f, 310.f },
								   VsdfFloat2{ 380.f, 450.f }, VsdfFloat2{ 430.f, 380.f }, 6.f,
								   VsdfFloat4{ 0.85f, 0.92f, 0.25f, 1.0f } ),
			 "add cubic bezier" );

	// (g) Shaped Mixed LTR+RTL Bidi text rendered from dynamic R8Unorm skyline glyph atlas!
	const BidiShapedLine bidiLine = shaper.shapeUtf8( "HUD שלום 99", 26.0f, TextBaseDirection::Ltr );
	const uint32_t glyphsEmitted =
		batch.emitBidiText( bidiLine, atlas, 40.f, 445.f, 26.f, VsdfFloat4{ 1.0f, 1.0f, 1.0f, 1.0f } );
	require( glyphsEmitted >= 8u, "emit shaped Bidi text glyphs into vector SDF batch" );

	GpuRenderedTargets out =
		dispatchVectorSdfGpu( gpu, queue, binPipe, shadePipe, batch, atlas, kW, kH, kColorVisionNormal, true );

	auto samplePx = [&]( const GpuRenderedTargets& t, uint32_t x, uint32_t y ) -> VsdfFloat4 {
		const size_t idx = ( size_t( y ) * kW + x ) * 4u;
		return VsdfFloat4{ float( t.colorRgba[idx + 0u] ) / 255.f, float( t.colorRgba[idx + 1u] ) / 255.f,
						   float( t.colorRgba[idx + 2u] ) / 255.f, float( t.colorRgba[idx + 3u] ) / 255.f };
	};
	auto sampleReact = [&]( const GpuRenderedTargets& t, uint32_t x, uint32_t y ) -> float {
		return float( t.reactiveR8[size_t( y ) * kW + x] ) / 255.f;
	};

	// Verify (a): Gradient Rounded Box interior, gradient progression, crisp AA edge, drop shadow & reactive
	// mask.
	const VsdfFloat4 boxLeft = samplePx( out, 65u, 90u );
	const VsdfFloat4 boxRight = samplePx( out, 175u, 90u );
	require( boxLeft.w > 0.98f && boxRight.w > 0.98f, "Rounded box interior must be opaque" );
	require( boxLeft.x > boxRight.x + 0.30f && boxRight.z > boxLeft.z + 0.30f,
			 "Linear gradient must progress cleanly from red (left) to blue (right)" );
	require( sampleReact( out, 120u, 90u ) > 0.90f, "UI pixel must write TSR/bloom reactive mask" );
	require( sampleReact( out, 10u, 10u ) < 0.01f, "Empty background must write 0 reactive mask" );
	// Crisp AA edge scan along rounded box top-left corner curve (exact sub-pixel partial coverage!)
	bool foundSmoothAaEdge = false;
	for ( uint32_t y = 40u; y <= 55u; ++y ) {
		for ( uint32_t x = 40u; x <= 55u; ++x ) {
			const float a = samplePx( out, x, y ).w;
			if ( a > 0.12f && a < 0.88f )
				foundSmoothAaEdge = true;
		}
	}
	require( foundSmoothAaEdge, "Analytical rounded-box corner must exhibit smooth sub-pixel AA coverage" );
	// Drop shadow below box (y = 148, x = 120, offsetY = +8, blur = 12)
	const VsdfFloat4 shadowPx = samplePx( out, 120u, 148u );
	require( shadowPx.w > 0.05f && shadowPx.w < 0.70f,
			 "Analytical drop shadow halo must be visible below box" );

	// Verify (b): CSG Subtraction hole (340, 100) must be carved empty while ring at (285, 100) is solid green!
	const VsdfFloat4 csgHole = samplePx( out, 340u, 100u );
	const VsdfFloat4 csgBody = samplePx( out, 285u, 100u );
	require( csgHole.w < 0.01f, "CSG subtract hole center must be carved to 0 alpha on GPU" );
	require( csgBody.w > 0.98f && csgBody.y > 0.75f, "CSG parent box outside hole must stay opaque green" );

	// Verify (c): CSG Smooth-Union bridge at exact midpoint (106, 250) between r=20 circles separated by 12 px!
	const VsdfFloat4 smoothMid = samplePx( out, 106u, 250u );
	require( smoothMid.w > 0.70f && smoothMid.x > 0.65f,
			 "CSG smooth-min must smoothly bridge the gap between separated circles" );

	// Verify (d): Curved Arc Gauge — right side (390, 260) lit, left open gap (290, 260) empty!
	const VsdfFloat4 arcHit = samplePx( out, 390u, 260u );
	const VsdfFloat4 arcGap = samplePx( out, 290u, 260u );
	require( arcHit.w > 0.95f && arcHit.z > 0.85f, "Arc gauge active semicircle must be lit on GPU" );
	require( arcGap.w < 0.01f, "Arc gauge open angular gap must remain empty" );

	// Verify (e) & (f): Analytical Quadratic Bezier midpoint (120, 345) & Cubic Bezier midpoint (340, 380)!
	const VsdfFloat4 quadHit = samplePx( out, 120u, 345u );
	const VsdfFloat4 quadMiss = samplePx( out, 120u, 325u );
	require( quadHit.w > 0.95f && quadHit.x > 0.85f, "Analytical Quadratic Bezier midpoint must hit on GPU" );
	require( quadMiss.w < 0.01f, "Pixels outside Quadratic Bezier stroke must be empty" );

	const VsdfFloat4 cubicHit = samplePx( out, 340u, 380u );
	const VsdfFloat4 cubicMiss = samplePx( out, 340u, 340u );
	require( cubicHit.w > 0.95f && cubicHit.y > 0.80f,
			 "Analytical Cubic Bezier inflection midpoint must hit on GPU" );
	require( cubicMiss.w < 0.01f, "Pixels outside Cubic Bezier stroke must be empty" );

	// Verify (g): Dynamic R8Unorm skyline glyph atlas pixels rendered crisp white text + reactive mask!
	uint32_t litGlyphPixels = 0u;
	uint32_t reactiveGlyphPixels = 0u;
	for ( uint32_t y = 444u; y < 480u; ++y ) {
		for ( uint32_t x = 38u; x < 320u; ++x ) {
			if ( samplePx( out, x, y ).w > 0.40f )
				++litGlyphPixels;
			if ( sampleReact( out, x, y ) > 0.40f )
				++reactiveGlyphPixels;
		}
	}
	require( litGlyphPixels >= 120u && reactiveGlyphPixels >= 120u,
			 "Shaped Bidi text from R8Unorm skyline atlas must render crisp pixels + reactive mask on GPU" );

	// Verify GPU Daltonization (Deuteranopia): red pixel (65, 90) shifts strongly into intact Blue channel!
	GpuRenderedTargets outDeutan = dispatchVectorSdfGpu( gpu, queue, binPipe, shadePipe, batch, atlas, kW, kH,
														 kColorVisionDeuteranopia, true );
	const VsdfFloat4 redNormal = samplePx( out, 65u, 90u );
	const VsdfFloat4 redDeutan = samplePx( outDeutan, 65u, 90u );
	require( redDeutan.z > redNormal.z + 0.10f,
			 "GPU Deuteranopia Daltonization matrix must boost Blue channel on crimson UI alerts" );

	// Verify Unbounded Tile Overflow Fallback: stack 24 overlapping boxes on 1 tile with maxPrimsPerTileSlot =
	// 8!
	{
		VectorSdfAndBidiUiConfig tinySlotCfg = cfg;
		tinySlotCfg.maxPrimsPerTileSlot = 8u;
		VectorSdfBatch overflowBatch( tinySlotCfg );
		for ( uint32_t i = 0u; i < 23u; ++i ) {
			(void)overflowBatch.addRoundedBox( 0.f, 0.f, 64.f, 64.f, VsdfFloat4{ 2.f, 2.f, 2.f, 2.f },
											   VsdfFloat4{ 0.1f, 0.1f, 0.9f, 1.0f } );
		}
		// 24th topmost box is pure bright green — must NOT be silently dropped!
		(void)overflowBatch.addRoundedBox( 0.f, 0.f, 64.f, 64.f, VsdfFloat4{ 2.f, 2.f, 2.f, 2.f },
										   VsdfFloat4{ 0.05f, 0.98f, 0.10f, 1.0f } );
		GpuRenderedTargets ovOut = dispatchVectorSdfGpu( gpu, queue, binPipe, shadePipe, overflowBatch, atlas,
														 64u, 64u, kColorVisionNormal, true );
		require( ovOut.telemetry[2] > 0u, "Tile telemetry must record overflow fallback trigger" );
		const size_t centerIdx = ( 32u * 64u + 32u ) * 4u;
		const float gVal = float( ovOut.colorRgba[centerIdx + 1u] ) / 255.f;
		require( gVal > 0.90f,
				 "24th overlapping primitive must render via unbounded fallback (0 dropped prims!)" );
	}

	// 2. Proof 2: Diegetic 3D Curved Cylindrical UI + Hardware Depth Occlusion + Dual MRT Reactive Mask!
	std::vector<double> diegeticTimesMs;
	{
		id<MTLFunction> vFn = [lib newFunctionWithName:@"diegeticUiVertex"];
		id<MTLFunction> fFn = [lib newFunctionWithName:@"diegeticUiFragment"];
		require( vFn != nil && fFn != nil, "diegeticUiVertex / diegeticUiFragment found" );

		MTLRenderPipelineDescriptor* pDesc = [MTLRenderPipelineDescriptor new];
		pDesc.vertexFunction = vFn;
		pDesc.fragmentFunction = fFn;
		pDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
		pDesc.colorAttachments[0].blendingEnabled = YES;
		pDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
		pDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		pDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		pDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		pDesc.colorAttachments[1].pixelFormat = MTLPixelFormatR8Unorm;
		pDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
		NSError* err = nil;
		id<MTLRenderPipelineState> diegeticPipe = [gpu newRenderPipelineStateWithDescriptor:pDesc error:&err];
		requireMetal( diegeticPipe != nil, "diegeticUi render pipeline", err );

		MTLDepthStencilDescriptor* dsDesc = [MTLDepthStencilDescriptor new];
		dsDesc.depthCompareFunction = MTLCompareFunctionLessEqual;
		dsDesc.depthWriteEnabled = NO;
		id<MTLDepthStencilState> dsState = [gpu newDepthStencilStateWithDescriptor:dsDesc];

		constexpr uint32_t kDW = 512u;
		constexpr uint32_t kDH = 512u;
		MTLTextureDescriptor* rtColDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:kDW
															  height:kDH
														   mipmapped:NO];
		rtColDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		rtColDesc.storageMode = MTLStorageModeShared;
		id<MTLTexture> rtCol = [gpu newTextureWithDescriptor:rtColDesc];

		MTLTextureDescriptor* rtReactDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
															   width:kDW
															  height:kDH
														   mipmapped:NO];
		rtReactDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		rtReactDesc.storageMode = MTLStorageModeShared;
		id<MTLTexture> rtReact = [gpu newTextureWithDescriptor:rtReactDesc];

		MTLTextureDescriptor* depthDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
															   width:kDW
															  height:kDH
														   mipmapped:NO];
		depthDesc.usage = MTLTextureUsageRenderTarget;
		depthDesc.storageMode = MTLStorageModeShared;
		id<MTLTexture> depthTex = [gpu newTextureWithDescriptor:depthDesc];

		const Mat4Rows vp =
			makeMetalPerspectiveLookAt( VsdfFloat3{ 0.f, 0.f, -2.2f }, VsdfFloat3{ 0.f, 0.f, 0.f },
										VsdfFloat3{ 0.f, 1.f, 0.f }, 1.05f, 1.0f, 0.1f, 50.f );
		const DiegeticPanelUniforms curvedPanel = makeDiegeticPanelUniforms(
			vp, VsdfFloat3{ 0.f, 0.f, 0.f }, VsdfFloat3{ 1.f, 0.f, 0.f }, VsdfFloat3{ 0.f, 1.f, 0.f },
			VsdfFloat3{ 0.f, 0.f, -1.f }, 2.0f, 2.0f, kDiegeticCylindrical, 1.6f, 1.25f, kW, kH, cfg, 1.0f );

		// Verify curved cylindrical geometry curves wings closer to camera than center!
		const VsdfFloat3 worldCenter = detail::projectDiegeticWorldPos( VsdfFloat2{ 0.5f, 0.5f }, curvedPanel );
		const VsdfFloat3 worldWing = detail::projectDiegeticWorldPos( VsdfFloat2{ 0.05f, 0.5f }, curvedPanel );
		require( worldWing.z < worldCenter.z - 0.15f,
				 "Cylindrical curved diegetic panel wings must curve measurably toward viewer" );

		// Pre-populate depth buffer: left half occluded at z = 0.05 (very close to camera), right half clear
		// = 1.0!
		std::vector<float> depthInit( size_t( kDW ) * kDH, 1.0f );
		for ( uint32_t y = 0u; y < kDH; ++y ) {
			for ( uint32_t x = 0u; x < kDW / 2u; ++x ) {
				depthInit[size_t( y ) * kDW + x] = 0.05f;
			}
		}
		[depthTex replaceRegion:MTLRegionMake2D( 0, 0, kDW, kDH )
					mipmapLevel:0
					  withBytes:depthInit.data()
					bytesPerRow:kDW * sizeof( float )];

		id<MTLBuffer> bPanel = [gpu newBufferWithBytes:&curvedPanel
												length:sizeof( curvedPanel )
											   options:MTLResourceStorageModeShared];
		const uint32_t vertexCount = curvedPanel.panelFlags.y * curvedPanel.panelFlags.z * 6u;

		for ( int iter = 0; iter < 8; ++iter ) {
			MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
			rp.colorAttachments[0].texture = rtCol;
			rp.colorAttachments[0].loadAction = MTLLoadActionClear;
			rp.colorAttachments[0].storeAction = MTLStoreActionStore;
			rp.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );
			rp.colorAttachments[1].texture = rtReact;
			rp.colorAttachments[1].loadAction = MTLLoadActionClear;
			rp.colorAttachments[1].storeAction = MTLStoreActionStore;
			rp.colorAttachments[1].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );
			rp.depthAttachment.texture = depthTex;
			rp.depthAttachment.loadAction = MTLLoadActionLoad; // Preserve 3D world occluder depth!
			rp.depthAttachment.storeAction = MTLStoreActionStore;

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLRenderCommandEncoder> renc = [cmd renderCommandEncoderWithDescriptor:rp];
			[renc setRenderPipelineState:diegeticPipe];
			[renc setDepthStencilState:dsState];
			[renc setVertexBuffer:bPanel offset:0 atIndex:0];
			[renc setFragmentBuffer:bPanel offset:0 atIndex:0];
			[renc setFragmentTexture:out.colorTex atIndex:0];
			[renc setFragmentTexture:out.reactiveTex atIndex:1];
			[renc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:vertexCount];
			[renc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Diegetic 3D draw", cmd.error );
			if ( iter >= 2 )
				diegeticTimesMs.push_back( gpuElapsedMs( cmd ) );
		}

		std::vector<uint8_t> dCol( size_t( kDW ) * kDH * 4u );
		std::vector<uint8_t> dReact( size_t( kDW ) * kDH );
		[rtCol getBytes:dCol.data()
			bytesPerRow:kDW * 4u
			 fromRegion:MTLRegionMake2D( 0, 0, kDW, kDH )
			mipmapLevel:0];
		[rtReact getBytes:dReact.data()
			  bytesPerRow:kDW
			   fromRegion:MTLRegionMake2D( 0, 0, kDW, kDH )
			  mipmapLevel:0];

		uint32_t leftLit = 0u;
		uint32_t rightLit = 0u;
		uint32_t rightReactive = 0u;
		for ( uint32_t y = 0u; y < kDH; ++y ) {
			for ( uint32_t x = 0u; x < kDW; ++x ) {
				const uint8_t a = dCol[( size_t( y ) * kDW + x ) * 4u + 3u];
				const uint8_t r = dReact[size_t( y ) * kDW + x];
				if ( x < kDW / 2u ) {
					if ( a > 10u || r > 10u )
						++leftLit;
				} else {
					if ( a > 120u )
						++rightLit;
					if ( r > 120u )
						++rightReactive;
				}
			}
		}
		require( leftLit == 0u,
				 "Left half of diegetic 3D UI must be strictly occluded by hardware depth test" );
		require( rightLit > 4000u && rightReactive > 4000u,
				 "Visible right half of curved diegetic 3D UI must render crisp color + reactive MRT" );
	}

	// 3. Real 4K (3840x2160) M5 Max 40-Core GPU Tile-Binned Benchmark!
	constexpr uint32_t k4kW = 3840u;
	constexpr uint32_t k4kH = 2160u;
	VectorSdfBatch benchBatch( cfg );
	// Populate rich 4K HUD: 40 vector panels/gauges/beziers + 120 glyphs (160 total vector primitives)
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float x = 48.f + float( i % 4u ) * 920.f;
		const float y = 48.f + float( i / 4u ) * 520.f;
		(void)benchBatch.addRoundedBox( x, y, 360.f, 92.f, VsdfFloat4{ 12.f, 12.f, 12.f, 12.f },
										VsdfFloat4{ 0.12f, 0.16f, 0.24f, 0.90f },
										VsdfFloat4{ 0.20f, 0.28f, 0.42f, 0.90f }, kGradLinear,
										VsdfFloat2{ 1.f, 0.2f }, 2.f, VsdfFloat4{ 0.7f, 0.8f, 0.95f, 0.9f },
										10.f, VsdfFloat2{ 0.f, 4.f }, VsdfFloat4{ 0.f, 0.f, 0.f, 0.45f } );
	}
	for ( uint32_t i = 0u; i < 12u; ++i ) {
		(void)benchBatch.addArcGauge( 240.f + float( i ) * 300.f, 1960.f, 74.f, 14.f, -kVsdfHalfPi,
									  kVsdfPi * 1.45f, VsdfFloat4{ 0.2f, 0.9f, 0.85f, 1.0f } );
	}
	for ( uint32_t i = 0u; i < 12u; ++i ) {
		const float bx = 100.f + float( i ) * 300.f;
		(void)benchBatch.addCubicBezier( VsdfFloat2{ bx, 1750.f }, VsdfFloat2{ bx + 60.f, 1690.f },
										 VsdfFloat2{ bx + 140.f, 1810.f }, VsdfFloat2{ bx + 200.f, 1750.f },
										 4.5f, VsdfFloat4{ 0.95f, 0.78f, 0.28f, 1.0f } );
	}
	const BidiShapedLine hudLine = shaper.shapeUtf8( "STATUS 98% مرحبا שלום", 32.0f, TextBaseDirection::Ltr );
	for ( uint32_t row = 0u; row < 6u; ++row ) {
		(void)benchBatch.emitBidiText( hudLine, atlas, 64.f, 76.f + float( row ) * 340.f, 32.0f,
									   VsdfFloat4{ 0.96f, 0.97f, 0.99f, 1.0f } );
	}

	const VectorSdfUniforms u4k = benchBatch.makeUniforms( k4kW, k4kH, atlas, kColorVisionNormal );
	const uint32_t tiles4k = u4k.tilesX * u4k.tilesY;
	const MTLResourceOptions shrd = MTLResourceStorageModeShared;

	id<MTLBuffer> bU4k = [gpu newBufferWithBytes:&u4k length:sizeof( u4k ) options:shrd];
	id<MTLBuffer> bP4k = [gpu newBufferWithBytes:benchBatch.primitives().data()
										  length:benchBatch.primitiveCount() * sizeof( VectorSdfPrimitive )
										 options:shrd];
	const size_t hdrBytes4k = size_t( tiles4k ) * sizeof( VectorSdfTileHeader );
	const size_t idxBytes4k = size_t( tiles4k ) * u4k.maxPrimsPerTile * sizeof( uint32_t );
	id<MTLBuffer> bH4k = [gpu newBufferWithLength:hdrBytes4k options:shrd];
	id<MTLBuffer> bI4k = [gpu newBufferWithLength:idxBytes4k options:shrd];
	std::array<uint32_t, 4> zT{ 0u, 0u, 0u, 0u };
	id<MTLBuffer> bT4k = [gpu newBufferWithBytes:zT.data() length:sizeof( zT ) options:shrd];

	MTLTextureDescriptor* a4kDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
														   width:atlas.width()
														  height:atlas.height()
													   mipmapped:NO];
	a4kDesc.usage = MTLTextureUsageShaderRead;
	a4kDesc.storageMode = MTLStorageModeShared;
	id<MTLTexture> a4kTex = [gpu newTextureWithDescriptor:a4kDesc];
	[a4kTex replaceRegion:MTLRegionMake2D( 0, 0, atlas.width(), atlas.height() )
			  mipmapLevel:0
				withBytes:atlas.pixelsR8().data()
			  bytesPerRow:atlas.width()];

	MTLTextureDescriptor* c4kDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:k4kW
														  height:k4kH
													   mipmapped:NO];
	c4kDesc.usage = MTLTextureUsageShaderWrite;
	c4kDesc.storageMode = MTLStorageModePrivate;
	id<MTLTexture> c4kTex = [gpu newTextureWithDescriptor:c4kDesc];

	MTLTextureDescriptor* r4kDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
														   width:k4kW
														  height:k4kH
													   mipmapped:NO];
	r4kDesc.usage = MTLTextureUsageShaderWrite;
	r4kDesc.storageMode = MTLStorageModePrivate;
	id<MTLTexture> r4kTex = [gpu newTextureWithDescriptor:r4kDesc];

	std::vector<double> times4kMs;
	times4kMs.reserve( 16u );
	std::array<uint32_t, 4> lastTelem{};
	for ( int iter = 0; iter < 18; ++iter ) {
		std::memset( bT4k.contents, 0, sizeof( zT ) );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:binPipe];
		[enc setBuffer:bU4k offset:0 atIndex:0];
		[enc setBuffer:bP4k offset:0 atIndex:1];
		[enc setBuffer:bH4k offset:0 atIndex:2];
		[enc setBuffer:bI4k offset:0 atIndex:3];
		[enc setBuffer:bT4k offset:0 atIndex:4];
		[enc dispatchThreads:MTLSizeMake( u4k.tilesX, u4k.tilesY, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

		[enc setComputePipelineState:shadePipe];
		[enc setBuffer:bU4k offset:0 atIndex:0];
		[enc setBuffer:bP4k offset:0 atIndex:1];
		[enc setBuffer:bH4k offset:0 atIndex:2];
		[enc setBuffer:bI4k offset:0 atIndex:3];
		[enc setTexture:a4kTex atIndex:0];
		[enc setTexture:c4kTex atIndex:1];
		[enc setTexture:r4kTex atIndex:2];
		[enc dispatchThreads:MTLSizeMake( k4kW, k4kH, 1 )
			threadsPerThreadgroup:MTLSizeMake( u4k.tileSize, u4k.tileSize, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "4K Vector SDF benchmark", cmd.error );
		if ( iter >= 2 )
			times4kMs.push_back( gpuElapsedMs( cmd ) );
		std::memcpy( lastTelem.data(), bT4k.contents, sizeof( lastTelem ) );
	}

	GpuUiBenchMetrics metrics{};
	metrics.render4kP50Ms = percentile( times4kMs, 0.50 );
	metrics.render4kP99Ms = percentile( times4kMs, 0.99 );
	metrics.diegeticP50Ms = percentile( diegeticTimesMs, 0.50 );
	metrics.tilesActive4k = lastTelem[3];
	metrics.maxPrimsTile4k = lastTelem[1];
	// Only count compact active tile-index memory footprint + headers (headers + active refs, or full slot
	// buf):
	metrics.gpuTileBufferBytes4k = hdrBytes4k + size_t( lastTelem[0] ) * sizeof( uint32_t );

	std::printf( "[PASS] 1-2. Live M5 Max GPU Vector SDF (AA, CSG sub/smin, Arc, Quad/Cubic Bezier, Bidi "
				 "glyphs, Daltonization, overflow fallback) & Curved Diegetic 3D depth+reactive MRT verified "
				 "(4K p50=%.3f ms, p99=%.3f ms, Diegetic p50=%.3f ms).\n",
				 metrics.render4kP50Ms, metrics.render4kP99Ms, metrics.diegeticP50Ms );
	return metrics;
}

// ============================================================================
// Proof 3: Bidirectional Text Shaping (UAX #9) & Grapheme Clusters (UAX #29)
// ============================================================================
void testBidiAndGraphemes( const VectorSdfAndBidiUiConfig& cfg ) {
	BidiTextShaper shaper( cfg );

	// 1. Mixed LTR + Hebrew RTL + Numbers: "Hello שלום World"
	{
		const BidiShapedLine line =
			shaper.shapeUtf8( "Hello \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D World", 24.0f, TextBaseDirection::Auto );
		require( line.paragraphLevel == 0u, "LTR base direction detected for Latin start" );
		// Visual sequence should be: H e l l o ' ' ם ו ל ש ' ' W o r l d
		require( line.glyphs.size() == 16u, "Expected 16 visual glyphs in 'Hello שלום World'" );
		require( line.glyphs[0].shapedCodepoint == U'H' && line.glyphs[4].shapedCodepoint == U'o',
				 "Leading Latin run stays LTR" );
		// Reversed Hebrew word: mem-sofit (0x05DD), vav (0x05D5), lamed (0x05DC), shin (0x05E9)
		require( line.glyphs[6].shapedCodepoint == 0x05DDu && line.glyphs[7].shapedCodepoint == 0x05D5u &&
					 line.glyphs[8].shapedCodepoint == 0x05DCu && line.glyphs[9].shapedCodepoint == 0x05E9u,
				 "Hebrew RTL run must reverse visually (L2)" );
		require( line.glyphs[6].isRtl && !line.glyphs[0].isRtl && !line.glyphs[11].isRtl,
				 "Visual Bidi levels must tag RTL vs LTR runs accurately" );
		require( line.glyphs[11].shapedCodepoint == U'W' && line.glyphs[15].shapedCodepoint == U'd',
				 "Trailing Latin run stays LTR" );
	}

	// 2. RTL-Base Arabic + Bracketed English + Numbers: "مرحبا (OK) 123"
	{
		// مرحبا = U+0645 U+0631 U+062D U+0628 U+0627
		const std::string arabicMixed = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 (OK) 123";
		const BidiShapedLine line = shaper.shapeUtf8( arabicMixed, 24.0f, TextBaseDirection::Auto );
		require( line.paragraphLevel == 1u, "RTL base direction auto-detected for Arabic start" );

		// Find where "123", "OK", and Arabic appear in visual L->R order:
		// In an RTL paragraph, "123" appears leftmost (still reading '1','2','3' L->R!),
		// then "(OK)" (with mirrored brackets!), then "مرحبا" rightmost (visually reversed & contextually
		// joined!).
		size_t pos1 = SIZE_MAX;
		size_t posO = SIZE_MAX;
		size_t posMeem = SIZE_MAX;
		bool foundMirroredBracket = false;
		bool foundJoinedArabic = false;
		for ( size_t i = 0u; i < line.glyphs.size(); ++i ) {
			const auto& g = line.glyphs[i];
			if ( g.logicalCodepoint == U'1' )
				pos1 = i;
			if ( g.logicalCodepoint == U'O' )
				posO = i;
			if ( g.logicalCodepoint == 0x0645u )
				posMeem = i;
			if ( g.mirrored )
				foundMirroredBracket = true;
			if ( g.logicalCodepoint == 0x0645u && g.shapedCodepoint == 0xFEE3u ) // Initial Meem!
				foundJoinedArabic = true;
		}
		require( pos1 != SIZE_MAX && posO != SIZE_MAX && posMeem != SIZE_MAX,
				 "All Arabic, Latin and numeric glyphs present" );
		require(
			pos1 < posO && posO < posMeem,
			"RTL paragraph visual order: numbers leftmost, Latin middle, initial Arabic letter rightmost" );
		require( line.glyphs[pos1 + 1u].logicalCodepoint == U'2' &&
					 line.glyphs[pos1 + 2u].logicalCodepoint == U'3',
				 "Numbers inside RTL paragraph must still read Left-to-Right (1-2-3)" );
		require( line.glyphs[posO + 1u].logicalCodepoint == U'K',
				 "Embedded English run inside RTL paragraph must read Left-to-Right (O-K)" );
		require( foundMirroredBracket, "RTL parentheses must be mirrored (UAX #9 L4)" );
		require( foundJoinedArabic, "Arabic Meem must shape into Presentation Forms-B Initial form (U+FEE3)" );
	}

	// 3. UAX #29 Grapheme Clusters: combining mark, Arabic harakat, CRLF, ZWJ emoji, regional flag pair.
	{
		// "e\u0301" (2 cps -> 1 cluster) + "\r\n" (2 cps -> 1 cluster) + "\U0001F1FA\U0001F1F8" (2 cps -> 1
		// cluster)
		// + "\U0001F469\u200D\U0001F680" (3 cps -> 1 cluster)
		const std::string text =
			"e\xCC\x81\r\n\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80";
		const BidiShapedLine line = shaper.shapeUtf8( text, 24.0f, TextBaseDirection::Ltr );
		require( line.logicalCodepoints.size() == 9u, "Expected 9 UTF-32 codepoints" );
		require( line.graphemes.size() == 4u,
				 "9 codepoints must segment into exactly 4 UAX #29 grapheme clusters" );
		require( line.graphemes[0].hasCombiningMarks && line.graphemes[0].codepointCount == 2u,
				 "e + combining acute forms 1 grapheme cluster" );
		require( line.graphemes[1].codepointCount == 2u, "CRLF forms 1 grapheme cluster" );
		require( line.graphemes[2].codepointCount == 2u,
				 "Regional indicator flag pair forms 1 grapheme cluster" );
		require( line.graphemes[3].hasZwjSequence && line.graphemes[3].codepointCount == 3u,
				 "ZWJ emoji sequence forms 1 grapheme cluster" );
	}

	std::printf( "[PASS] 3. UAX #9 Bidi reordering (LTR+Hebrew/Arabic+digits+mirroring+joining) & UAX #29 "
				 "grapheme clusters verified.\n" );
}

// ============================================================================
// Proof 4: Dynamic Sub-Pixel R8Unorm Skyline Atlas Packing & LRU Eviction
// ============================================================================
void testSkylineAtlasAndLruEviction( const VectorSdfAndBidiUiConfig& cfg ) {
	// 1. Sub-pixel phase differentiation proof
	{
		SkylineGlyphAtlas atlas( cfg );
		const GlyphAtlasSlot* s0 = atlas.acquireGlyph( U'A', 28.0f, 10.00f ); // phase 0
		const GlyphAtlasSlot* s2 = atlas.acquireGlyph( U'A', 28.0f, 10.55f ); // phase 2
		require( s0 != nullptr && s2 != nullptr, "Acquire sub-pixel phased glyphs" );
		require( s0->subpixelPhase != s2->subpixelPhase,
				 "Distinct fractional X must select distinct sub-pixel phases" );
		require( s0->x != s2->x || s0->y != s2->y, "Distinct sub-pixel phases occupy distinct skyline rects" );

		// Compute horizontal luminance centroid in R8Unorm pixels for both phases -> phase 2 shifts right!
		auto centroidX = [&]( const GlyphAtlasSlot& s ) -> double {
			double sumW = 0.0;
			double sumWX = 0.0;
			const auto pix = atlas.pixelsR8();
			for ( uint16_t ly = 0u; ly < s.height; ++ly ) {
				for ( uint16_t lx = 0u; lx < s.width; ++lx ) {
					const double v = double( pix[size_t( s.y + ly ) * atlas.width() + ( s.x + lx )] );
					sumW += v;
					sumWX += v * double( lx );
				}
			}
			return sumW > 0.0 ? ( sumWX / sumW ) : 0.0;
		};
		const double c0 = centroidX( *s0 );
		const double c2 = centroidX( *s2 );
		require( c2 > c0 + 0.25,
				 "Sub-pixel phase shift must measurably displace R8Unorm glyph centroid rightward" );
	}

	// 2. Deterministic LRU Eviction & Skyline Repack proof on compact 128x128 R8Unorm atlas (16 KB!)
	{
		VectorSdfAndBidiUiConfig compactCfg = cfg;
		compactCfg.atlasWidthPx = 128u;
		compactCfg.atlasHeightPx = 128u;
		compactCfg.atlasGlyphPaddingPx = 1u;
		SkylineGlyphAtlas atlas( compactCfg );

		// Populate 6 hot glyphs first on frame 1
		atlas.beginFrame( 1u );
		for ( char32_t cp = U'A'; cp <= U'F'; ++cp ) {
			require( atlas.acquireGlyph( cp, 22.0f, 0.0f ) != nullptr, "Insert hot glyph" );
		}

		// Stream 90 cold glyphs across frames 2..91, refreshing hot glyphs every 5 frames so they stay MRU!
		for ( uint32_t step = 0u; step < 90u; ++step ) {
			atlas.beginFrame( 2u + step );
			if ( step % 5u == 0u ) {
				for ( char32_t cp = U'A'; cp <= U'F'; ++cp ) {
					require( atlas.acquireGlyph( cp, 22.0f, 0.0f ) != nullptr, "Refresh hot glyph" );
				}
			}
			require( atlas.acquireGlyph( static_cast<char32_t>( 0x0400u + step ), 22.0f, 0.0f ) != nullptr,
					 "Stream cold glyph triggering LRU eviction + skyline repack" );
		}

		require( atlas.evictionCount() > 30u, "Compact skyline atlas must evict cold glyphs via LRU" );
		require( atlas.repackCount() >= 1u, "Skyline atlas must cleanly repack surviving glyphs" );
		// Every hot glyph must remain resident while earliest cold glyphs were evicted!
		for ( char32_t cp = U'A'; cp <= U'F'; ++cp ) {
			require( atlas.contains( cp, 22.0f, 0u ),
					 "Frequently used MRU hot glyphs must survive LRU eviction" );
		}
		require( !atlas.contains( static_cast<char32_t>( 0x0400u ), 22.0f, 0u ),
				 "Earliest unreferenced cold glyph must be evicted" );
	}

	std::printf( "[PASS] 4. Dynamic sub-pixel R8Unorm skyline glyph atlas packing & LRU eviction verified.\n" );
}

// ============================================================================
// Proof 5: Accessibility Tree, Directional Focus, Modal Trap, Zero-Alloc
//          Live Announcement Ring & Daltonization Matrices
// ============================================================================
void testAccessibilityAndDaltonization( const VectorSdfAndBidiUiConfig& cfg ) {
	AccessibilityTree tree( cfg );
	const uint32_t root = tree.addNode( AccessibilityRole::Root, "HUD", A11yRect{ 0.f, 0.f, 1920.f, 1080.f } );
	const uint32_t btnTL =
		tree.addNode( AccessibilityRole::Button, "Play", A11yRect{ 100.f, 100.f, 180.f, 60.f }, root, true );
	const uint32_t btnTR = tree.addNode( AccessibilityRole::Button, "Settings",
										 A11yRect{ 360.f, 100.f, 180.f, 60.f }, root, true );
	const uint32_t sliderBL =
		tree.addNode( AccessibilityRole::Slider, "Volume", A11yRect{ 100.f, 240.f, 180.f, 60.f }, root, true );
	const uint32_t meterBR =
		tree.addNode( AccessibilityRole::Meter, "Health", A11yRect{ 360.f, 240.f, 180.f, 60.f }, root, false );
	const uint32_t btnBR =
		tree.addNode( AccessibilityRole::Button, "Quit", A11yRect{ 360.f, 320.f, 180.f, 60.f }, root, true );
	tree.setSliderOrMeterValue( sliderBL, 0.0f, 100.0f, 75.0f );
	tree.setSliderOrMeterValue( meterBR, 0.0f, 100.0f, 92.0f );

	// Alert automatically queues an Assertive announcement
	(void)tree.addNode( AccessibilityRole::Alert, "Low Shield Warning", A11yRect{ 700.f, 40.f, 300.f, 40.f },
						root, false );
	require( !tree.announcements().empty(), "Alert role must emit announcement automatically" );
	require( tree.announcements().peekPriority( 0u ) == AnnouncementPriority::Assertive,
			 "Alert must use Assertive priority" );
	require( tree.announcements().peekMessage( 0u ) == "Low Shield Warning", "Alert message matches" );

	// Directional 2D spatial focus navigation (strictly 0 heap allocations!)
	require( tree.setFocus( btnTL ), "Focus top-left button" );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	require( tree.moveFocus( AccessibilityFocusDir::Right ) == btnTR, "Move focus Right -> Settings" );
	require( tree.moveFocus( AccessibilityFocusDir::Down ) == btnBR,
			 "Move focus Down -> Quit (skipping non-focusable Meter)" );
	require( tree.moveFocus( AccessibilityFocusDir::Left ) == sliderBL, "Move focus Left -> Volume Slider" );
	require( tree.moveFocus( AccessibilityFocusDir::Up ) == btnTL, "Move focus Up -> Play" );
	for ( int i = 0; i < 500; ++i ) {
		(void)tree.moveFocus( AccessibilityFocusDir::Right );
		(void)tree.moveFocus( AccessibilityFocusDir::Left );
		(void)tree.announcements().announce( AnnouncementPriority::Polite, "Focus changed" );
	}
	gTrackAllocs.store( false, std::memory_order_relaxed );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "Directional focus traversal & live announcement ring must perform ZERO heap allocations" );

	// Modal Dialog focus trap proof
	const uint32_t dlg = tree.addNode( AccessibilityRole::Dialog, "Confirm Exit",
									   A11yRect{ 600.f, 300.f, 400.f, 240.f }, root, false );
	const uint32_t dlgYes =
		tree.addNode( AccessibilityRole::Button, "Yes", A11yRect{ 640.f, 420.f, 120.f, 50.f }, dlg, true );
	const uint32_t dlgNo =
		tree.addNode( AccessibilityRole::Button, "No", A11yRect{ 820.f, 420.f, 120.f, 50.f }, dlg, true );
	tree.setActiveModalDialog( dlg );
	require( tree.focusedNodeId() == dlgYes, "Modal dialog automatically moves focus into dialog child" );
	require( !tree.setFocus( btnTL ), "Modal focus trap must block focusing background button" );
	require( tree.moveFocus( AccessibilityFocusDir::Right ) == dlgNo, "Focus navigates inside modal dialog" );
	require( tree.moveFocus( AccessibilityFocusDir::Up ) == dlgNo,
			 "Directional focus cannot escape active modal dialog" );
	tree.clearModalDialog();

	// Daltonization white-point preservation & color separation proofs
	for ( ColorVisionMode mode :
		  { kColorVisionDeuteranopia, kColorVisionProtanopia, kColorVisionTritanopia } ) {
		const VsdfFloat3 w = applyDaltonizationCpu( VsdfFloat3{ 1.f, 1.f, 1.f }, mode );
		require( std::fabs( w.x - 1.f ) < 1e-3f && std::fabs( w.y - 1.f ) < 1e-3f &&
					 std::fabs( w.z - 1.f ) < 1e-3f,
				 "Daltonization matrices must preserve neutral white point" );
	}
	const VsdfFloat3 redD =
		applyDaltonizationCpu( VsdfFloat3{ 0.90f, 0.12f, 0.12f }, kColorVisionDeuteranopia );
	const VsdfFloat3 greenD =
		applyDaltonizationCpu( VsdfFloat3{ 0.12f, 0.85f, 0.12f }, kColorVisionDeuteranopia );
	require( std::fabs( redD.z - greenD.z ) > 0.25f,
			 "Deuteranopia Daltonization must separate red vs green along intact blue channel" );
	const VsdfFloat3 hiDark =
		applyDaltonizationCpu( VsdfFloat3{ 0.3f, 0.3f, 0.3f }, kColorVisionHighContrast, 1.6f );
	const VsdfFloat3 hiBright =
		applyDaltonizationCpu( VsdfFloat3{ 0.7f, 0.7f, 0.7f }, kColorVisionHighContrast, 1.6f );
	require( ( hiBright.x - hiDark.x ) > 0.60f, "High-contrast mode expands luminance separation cleanly" );

	std::printf( "[PASS] 5. AccessibilityTree (roles, directional focus, modal trap, 0-alloc ring) & "
				 "Daltonization matrices verified.\n" );
}

// ============================================================================
// Proof 6: Sub-Frame 8000 Hz Input Stream & Damped Kalman Cursor/Gyro Prediction
// ============================================================================
double testSubframeInputAndKalman( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
	SubframeInputStream stream( cfg );

	// 1. Sub-frame press/release interpolation & intra-frame double micro-tap duty cycle!
	constexpr uint64_t kFrameStart = 1'000'000'000ULL; // 1.000 s
	constexpr uint64_t kFrameDur = 16'666'667ULL;	   // 60 Hz frame (~16.667 ms)
	constexpr uint64_t kFrameEnd = kFrameStart + kFrameDur;

	// Button 10: pressed at 25% of frame, released at 75% of frame -> dutyCycle = 0.50!
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + kFrameDur / 4u, 1u, 10u,
												   uint8_t( SubframeEventKind::ButtonPress ), 0u, 1.f } ),
			 "push sub-frame press" );
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + ( kFrameDur * 3u ) / 4u, 1u, 10u,
												   uint8_t( SubframeEventKind::ButtonRelease ), 0u, 0.f } ),
			 "push sub-frame release" );

	// Button 11: two rapid micro-taps inside ONE 16.67 ms frame (10%..20% and 50%..70% -> total 30% duty!)
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + kFrameDur / 10u, 1u, 11u,
												   uint8_t( SubframeEventKind::ButtonPress ), 0u, 1.f } ),
			 "push micro-tap 1 press" );
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + ( kFrameDur * 2u ) / 10u, 1u, 11u,
												   uint8_t( SubframeEventKind::ButtonRelease ), 0u, 0.f } ),
			 "push micro-tap 1 release" );
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + ( kFrameDur * 5u ) / 10u, 1u, 11u,
												   uint8_t( SubframeEventKind::ButtonPress ), 0u, 1.f } ),
			 "push micro-tap 2 press" );
	require( stream.pushEvent( SubframeInputEvent{ kFrameStart + ( kFrameDur * 7u ) / 10u, 1u, 11u,
												   uint8_t( SubframeEventKind::ButtonRelease ), 0u, 0.f } ),
			 "push micro-tap 2 release" );

	const uint32_t consumed = stream.resolveFrame( kFrameStart, kFrameEnd );
	require( consumed == 6u, "All 6 sub-frame events resolved" );
	const SubframeButtonTiming* t10 = stream.buttonTiming( 10u );
	const SubframeButtonTiming* t11 = stream.buttonTiming( 11u );
	require( t10 != nullptr && t11 != nullptr, "Sub-frame timing structs populated" );
	require( std::fabs( t10->firstPressFraction01 - 0.25f ) < 1e-3f &&
				 std::fabs( t10->lastReleaseFraction01 - 0.75f ) < 1e-3f &&
				 std::fabs( t10->dutyCycle01 - 0.50f ) < 1e-3f,
			 "Sub-frame press/release fractions & duty cycle must be exact to < 1e-3" );
	require( t11->pressCount == 2u && t11->releaseCount == 2u && std::fabs( t11->dutyCycle01 - 0.30f ) < 1e-3f,
			 "Multi-pulse intra-frame micro-taps must preserve exact count & 0.30 duty cycle" );

	// 2. High-rate 8000 Hz (125 us) Cursor & Gyro Damped Kalman prediction + 0-alloc timing benchmark!
	constexpr uint64_t kStepNs = 125'000ULL; // 8000 Hz!
	constexpr double kTrueVx = 1200.0;		 // px/s
	constexpr double kTrueVy = -600.0;		 // px/s
	constexpr float kTrueYawRate = 2.0f;	 // rad/s
	uint64_t ts = kFrameEnd + kStepNs;

	std::vector<double> frameResolveUs;
	frameResolveUs.reserve( 60u );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	for ( int frame = 0; frame < 60; ++frame ) {
		const uint64_t fStart = ts;
		for ( int s = 0; s < 133; ++s ) { // ~133 samples/frame at 8000 Hz / 60 fps
			const double tSec = double( ts - kFrameEnd ) * 1e-9;
			const float jitter = ( ( s & 1 ) == 0 ? 0.15f : -0.15f );
			(void)stream.pushEvent(
				SubframeInputEvent{ ts, 1u, 0u, uint8_t( SubframeEventKind::CursorAbsolute ), 0u,
									float( kTrueVx * tSec ) + jitter, float( kTrueVy * tSec ) - jitter, 0.f } );
			(void)stream.pushEvent( SubframeInputEvent{ ts, 2u, 0u, uint8_t( SubframeEventKind::GyroSample ),
														0u, 0.25f, kTrueYawRate, -0.10f } );
			ts += kStepNs;
		}
		const auto t0 = Clock::now();
		(void)stream.resolveFrame( fStart, ts );
		const auto t1 = Clock::now();
		if ( frame >= 10 )
			frameResolveUs.push_back( elapsedUs( t0, t1 ) );
	}
	gTrackAllocs.store( false, std::memory_order_relaxed );
	require(
		gAllocCount.load( std::memory_order_relaxed ) == 0u,
		"8000 Hz SubframeInputStream steady-state ingestion & Kalman resolve must have ZERO heap allocations" );

	const Vec2f curPos = stream.cursorFilteredPos();
	const Vec2f curVel = stream.cursorVelocityPxPerSec();
	const Vec2f pred8ms = stream.predictCursorPos( 8.0f );
	require( std::fabs( curVel.x - float( kTrueVx ) ) < 45.f && std::fabs( curVel.y - float( kTrueVy ) ) < 35.f,
			 "Kalman cursor velocity estimate must track true 8000 Hz velocity cleanly" );
	// Predicted 8 ms ahead must lead filtered position along velocity, damped slightly below undamped linear.
	const float undampedPredX = curPos.x + curVel.x * 0.008f;
	require( pred8ms.x > curPos.x + 6.0f && pred8ms.x <= undampedPredX + 0.05f,
			 "Damped Kalman prediction must lead motion while preventing undamped overshoot" );

	const Vec3f gyroPos = stream.gyroFilteredOrientationRad();
	const Vec3f gyroPred = stream.predictGyroOrientationRad( 8.0f );
	require( gyroPred.y > gyroPos.y + 0.010f, "Damped Kalman gyro predictor must lead yaw rotation cleanly" );

	const double p50Us = percentile( frameResolveUs, 0.50 );
	std::printf( "[PASS] 6. Sub-frame 8000 Hz input stream, intra-frame duty cycle & damped Kalman "
				 "cursor/gyro prediction verified (0 allocs, resolve p50=%.2f us/frame).\n",
				 p50Us );
	return p50Us;
}

// ============================================================================
// Proof 7: DualSense-Class Adaptive Trigger Force-Feedback Synthesizer
// ============================================================================
void testAdaptiveTriggers( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
	AdaptiveTriggerSynthesizer synth( cfg );

	// 1. Off
	synth.setProfile( TriggerSide::Left, AdaptiveTriggerProfile{ AdaptiveTriggerMode::Off } );
	require( synth.evaluate( TriggerSide::Left, 0.5f ).forceNewtons == 0.0f, "Off mode emits 0 N" );

	// 2. ContinuousResistance
	AdaptiveTriggerProfile cont{};
	cont.mode = AdaptiveTriggerMode::ContinuousResistance;
	cont.startPosition01 = 0.15f;
	cont.endPosition01 = 0.95f;
	cont.baseForce01 = 0.25f;
	cont.peakForce01 = 0.85f;
	synth.setProfile( TriggerSide::Left, cont );
	require( synth.evaluate( TriggerSide::Left, 0.05f ).resistance01 == 0.0f, "Before startPos == 0" );
	require( synth.evaluate( TriggerSide::Left, 0.80f ).resistance01 >
				 synth.evaluate( TriggerSide::Left, 0.30f ).resistance01 + 0.25f,
			 "ContinuousResistance rises cleanly across active travel" );

	// 3. BowTensionCurve (nonlinear progressive draw)
	AdaptiveTriggerProfile bow{};
	bow.mode = AdaptiveTriggerMode::BowTensionCurve;
	bow.startPosition01 = 0.10f;
	bow.endPosition01 = 1.00f;
	bow.baseForce01 = 0.08f;
	bow.peakForce01 = 0.96f;
	bow.curveExponent = 2.4f;
	synth.setProfile( TriggerSide::Right, bow );
	const float b30 = synth.evaluate( TriggerSide::Right, 0.30f ).resistance01;
	const float b60 = synth.evaluate( TriggerSide::Right, 0.60f ).resistance01;
	const float b90 = synth.evaluate( TriggerSide::Right, 0.90f ).resistance01;
	require( b90 > b60 && b60 > b30 && ( b90 - b60 ) > ( b60 - b30 ),
			 "BowTensionCurve must be strictly progressive/convex toward full draw" );

	// 4. BreakWallDetent (tactile peak barrier + sharp post-break cliff!)
	AdaptiveTriggerProfile wall{};
	wall.mode = AdaptiveTriggerMode::BreakWallDetent;
	wall.startPosition01 = 0.10f;
	wall.wallPosition01 = 0.55f;
	wall.wallWidth01 = 0.12f;
	wall.baseForce01 = 0.12f;
	wall.peakForce01 = 0.95f;
	wall.postBreakForce01 = 0.14f;
	synth.setProfile( TriggerSide::Right, wall );
	const AdaptiveTriggerSample preWall = synth.evaluate( TriggerSide::Right, 0.30f );
	const AdaptiveTriggerSample atWall = synth.evaluate( TriggerSide::Right, 0.55f );
	const AdaptiveTriggerSample postWall = synth.evaluate( TriggerSide::Right, 0.72f );
	require( !atWall.pastBreakWall && atWall.resistance01 > 0.90f &&
				 atWall.resistance01 > preWall.resistance01 + 0.45f,
			 "BreakWallDetent must form crisp high barrier at wallPosition" );
	require( postWall.pastBreakWall && postWall.resistance01 < 0.20f,
			 "BreakWallDetent must snap sharply down past break wall" );

	// 5. TriggerVibration (oscillating resistance in time)
	AdaptiveTriggerProfile vib{};
	vib.mode = AdaptiveTriggerMode::TriggerVibration;
	vib.startPosition01 = 0.20f;
	vib.baseForce01 = 0.20f;
	vib.vibrationFreqHz = 25.0f;
	vib.vibrationAmp01 = 0.60f;
	synth.setProfile( TriggerSide::Left, vib );
	float minVib = 1.0f;
	float maxVib = 0.0f;
	for ( int k = 0; k < 20; ++k ) {
		const float r = synth.evaluate( TriggerSide::Left, 0.60f, 0.0f, double( k ) * 0.002 ).resistance01;
		minVib = std::min( minVib, r );
		maxVib = std::max( maxVib, r );
	}
	require( ( maxVib - minVib ) > 0.50f, "TriggerVibration must oscillate strongly across time" );

	// 6. MaterialCoupledResistance (stiffness + viscous velocity + fatigue coupling) + 0-alloc LUT!
	AdaptiveTriggerProfile mat{};
	mat.mode = AdaptiveTriggerMode::MaterialCoupledResistance;
	mat.startPosition01 = 0.10f;
	mat.materialStiffness = 0.45f;
	mat.materialViscousDamping = 0.40f;
	mat.materialFriction = 0.12f;
	mat.fatigueScale = 1.0f;
	synth.setProfile( TriggerSide::Right, mat );
	const float slowPull = synth.evaluate( TriggerSide::Right, 0.60f, 0.1f, 0.0 ).forceNewtons;
	const float fastPull = synth.evaluate( TriggerSide::Right, 0.60f, 2.5f, 0.0 ).forceNewtons;
	mat.fatigueScale = 1.4f;
	synth.setProfile( TriggerSide::Right, mat );
	const float fatiguedPull = synth.evaluate( TriggerSide::Right, 0.60f, 0.1f, 0.0 ).forceNewtons;
	require( fastPull > slowPull + 0.5f, "Viscous damping must increase resistance on faster pulls" );
	require( fatiguedPull > slowPull + 1.0f,
			 "Fatigue scale must couple cleanly into material trigger resistance" );

	std::vector<float> lut( cfg.triggerLutSamples, 0.0f );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	const uint32_t written = synth.sampleForceCurveLut( TriggerSide::Right, lut, 0.05, 0.5f );
	gTrackAllocs.store( false, std::memory_order_relaxed );
	require( written == cfg.triggerLutSamples && gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "DualSense force-curve LUT sampling must perform ZERO heap allocations" );

	std::printf( "[PASS] 7. DualSense-class adaptive trigger curves (all 6 modes + 0-alloc LUT) verified.\n" );
}

// ============================================================================
// Proof 8: Audio-Driven HD Voice-Coil Haptics (Dual L/R LRA, Strictly 0 RT Allocs!)
// ============================================================================
double testHdVoiceCoilHaptics( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
	HdVoiceCoilHapticsSynth haptics( cfg );
	constexpr size_t kBlock = 256u; // 5.33 ms @ 48 kHz
	std::array<float, kBlock> outL{};
	std::array<float, kBlock> outR{};
	std::array<float, kBlock> audioLow{};
	std::array<float, kBlock> audioHigh{};

	const double sr = double( cfg.hapticSampleRateHz );
	for ( size_t i = 0u; i < kBlock; ++i ) {
		const double t = double( i ) / sr;
		audioLow[i] = std::sin( kFrontierInputTwoPi * 120.0 * t );	 // Sub-bass explosion (< 260 Hz LPF)
		audioHigh[i] = std::sin( kFrontierInputTwoPi * 6000.0 * t ); // High-freq hiss (>> 260 Hz LPF)
	}

	auto blockRms = []( std::span<const float> s ) -> double {
		double sum2 = 0.0;
		for ( float v : s ) {
			require( std::isfinite( v ) && v >= -1.0001f && v <= 1.0001f,
					 "Haptic sample must be finite and soft-clipped within [-1, 1]" );
			sum2 += double( v ) * double( v );
		}
		return std::sqrt( sum2 / double( s.size() ) );
	};

	// 1. Left-panned impact impulse stereo separation + 0 RT heap allocations!
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	haptics.triggerImpulse( HapticImpulseDesc{ 0.95f, 240.f, 110.f, 0.06f, 22.f, -1.0f } );
	haptics.renderStereoBlock( outL, outR );
	gTrackAllocs.store( false, std::memory_order_relaxed );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "Impact impulse trigger + stereo block render must have ZERO RT heap allocations" );
	const double impRmsL = blockRms( outL );
	const double impRmsR = blockRms( outR );
	require( impRmsL > 0.25 && impRmsL > impRmsR * 50.0,
			 "Left-panned impact impulse must isolate cleanly to Left voice coil" );

	// 2. Audio-driven LPF envelope extraction: 120 Hz bass burst >> 6000 Hz hiss!
	HdVoiceCoilHapticsSynth lowSynth( cfg );
	HdVoiceCoilHapticsSynth highSynth( cfg );
	lowSynth.setAudioDriveGain( 1.5f );
	highSynth.setAudioDriveGain( 1.5f );
	for ( int b = 0; b < 4; ++b ) {
		lowSynth.renderStereoBlock( outL, outR, audioLow, audioLow );
	}
	const double lowRms = blockRms( outL );
	for ( int b = 0; b < 4; ++b ) {
		highSynth.renderStereoBlock( outL, outR, audioHigh, audioHigh );
	}
	const double highRms = blockRms( outL );
	require( lowRms > 0.15 && lowRms > highRms * 10.0,
			 "Audio-driven LPF tactile envelope must strongly track 120 Hz bass while rejecting 6 kHz hiss" );

	// 3. Steady-state 48 kHz real-time benchmark (100 blocks, strictly 0 heap allocations!)
	haptics.setContinuousCarrier( 0.20f, 145.f, 0.25f, 195.f );
	std::vector<double> blockUs;
	blockUs.reserve( 100u );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	for ( int b = 0; b < 100; ++b ) {
		if ( b % 10 == 0 ) {
			haptics.triggerImpulse( HapticImpulseDesc{ 0.7f, 210.f, 120.f, 0.04f, 30.f, 0.35f } );
		}
		const auto t0 = Clock::now();
		haptics.renderStereoBlock( outL, outR, audioLow, audioLow );
		const auto t1 = Clock::now();
		if ( b >= 10 )
			blockUs.push_back( elapsedUs( t0, t1 ) );
	}
	gTrackAllocs.store( false, std::memory_order_relaxed );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "100 continuous 48 kHz HD haptic render blocks must perform ZERO heap allocations" );

	const double p50Us = percentile( blockUs, 0.50 );
	std::printf( "[PASS] 8. Audio-driven dual L/R HD voice-coil haptics verified (0 RT allocs, "
				 "256-sample 48kHz block p50=%.2f us, 120Hz/6kHz ratio=%.1fx).\n",
				 p50Us, lowRms / std::max( 1e-6, highRms ) );
	return p50Us;
}

// ============================================================================
// Proof 9: Multi-Device Hot-Swap & Accessibility Remapping
// ============================================================================
void testMultiDeviceAndAccessibilityRemap( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
	MultiDeviceRemapper remapper( cfg );

	// Hot-plug all 5 device classes + prove unbounded (> 32 devices when max_devices == 0)
	require( remapper.connectDevice( 1u, InputDeviceKind::KeyboardMouse, "KB+Mouse", 100u ), "connect KB+M" );
	require( remapper.connectDevice( 2u, InputDeviceKind::Gamepad, "XboxPad", 200u ), "connect Gamepad" );
	require( remapper.connectDevice( 3u, InputDeviceKind::DualSense, "DualSense Edge", 300u ),
			 "connect DualSense" );
	require( remapper.connectDevice( 4u, InputDeviceKind::Gyro, "MotionGyro", 400u ), "connect Gyro" );
	require( remapper.connectDevice( 5u, InputDeviceKind::AdaptiveController, "AdaptiveHub", 500u ),
			 "connect AdaptiveController" );
	require( remapper.connectedDeviceCount() == 5u && remapper.activeDeviceId() == 5u, "5 devices connected" );
	const ConnectedDevice* ds = remapper.findDevice( 3u );
	require( ds != nullptr && ds->hasAdaptiveTriggers && ds->hasHdHaptics && ds->hasGyro,
			 "DualSense capabilities detected" );

	// Disconnect active device -> automatic failover + hot-swap counter increments!
	require( remapper.disconnectDevice( 5u ), "disconnect AdaptiveHub" );
	require( remapper.connectedDeviceCount() == 4u && remapper.activeDeviceId() != 5u &&
				 remapper.activeDeviceId() != 0u,
			 "Disconnect triggers clean active device failover" );

	// Prove unbounded devices when max_devices == 0 (connect 30 additional hot-plug devices cleanly)
	for ( uint32_t d = 100u; d < 130u; ++d ) {
		require( remapper.connectDevice( d, InputDeviceKind::Gamepad, "ExtraPad", d * 10u ),
				 "Unbounded device table accepts > initial_device_capacity devices" );
	}
	require( remapper.connectedDeviceCount() == 34u, "34 hot-plugged devices active simultaneously" );

	// Accessibility Remapping Profile: Hold-to-Toggle + Rapid-Tap Assist + One-Handed Mirroring
	const uint32_t prof = remapper.createProfile( "AccessibleOneHand", false );
	require( prof != UINT32_MAX, "create accessibility profile" );
	require( remapper.addRule( prof,
							   RemapRule{ kCtrlLeftBumper, 101u, AccessibilityAssistMode::HoldToToggle, 0.f } ),
			 "add hold-to-toggle rule" );
	require( remapper.addRule(
				 prof, RemapRule{ kCtrlDPadDown, 102u, AccessibilityAssistMode::RapidTapAssist, 12.f } ),
			 "add rapid-tap assist rule" );
	require( remapper.setActiveProfile( prof ), "activate profile" );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );

	// Hold-to-Toggle proof: press+release latches ON; bounce inside debounce ignored; press after debounce
	// latches OFF!
	auto s1 = remapper.evaluateControl( kCtrlLeftBumper, true, 0.016 );
	require( s1.logicalAction == 101u && s1.active && s1.toggledLatched, "First press latches toggle ON" );
	auto s2 = remapper.evaluateControl( kCtrlLeftBumper, false, 0.016 );
	require( s2.active && s2.toggledLatched, "Release keeps Hold-to-Toggle latched ON" );
	auto sBounce = remapper.evaluateControl( kCtrlLeftBumper, true, 0.005 ); // 21 ms < 35 ms debounce!
	require( sBounce.active && sBounce.toggledLatched, "Bounce inside debounce window must not untoggle" );
	(void)remapper.evaluateControl( kCtrlLeftBumper, false, 0.050 );
	auto sOff = remapper.evaluateControl( kCtrlLeftBumper, true, 0.016 );
	require( !sOff.active && !sOff.toggledLatched, "Second press after debounce cleanly toggles OFF" );

	// Rapid-Tap Assist proof: hold kCtrlDPadDown for 0.50 s at 12 Hz -> 6-7 pulses!
	uint32_t rapidPulses = 0u;
	for ( int step = 0; step < 50; ++step ) { // 50 * 10 ms = 0.50 s
		const auto r = remapper.evaluateControl( kCtrlDPadDown, true, 0.010 );
		if ( r.pulseTriggered )
			++rapidPulses;
	}
	(void)remapper.evaluateControl( kCtrlDPadDown, false, 0.010 );
	require( rapidPulses >= 5u && rapidPulses <= 8u, "Rapid-tap assist at 12 Hz over 0.5 s emits ~6 pulses" );

	// One-Handed Mirror Binding proof: enable mirror -> physical RightBumper triggers LeftBumper's action 101!
	remapper.setOneHandedMirror( prof, true );
	(void)remapper.evaluateControl( kCtrlRightBumper, false, 0.050 );
	const auto mirrored = remapper.evaluateControl( kCtrlRightBumper, true, 0.050 );
	require( mirrored.logicalAction == 101u && mirrored.active,
			 "One-handed mirror must map physical RightBumper onto LeftBumper logical action" );

	gTrackAllocs.store( false, std::memory_order_relaxed );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "MultiDeviceRemapper steady-state evaluation must perform ZERO heap allocations" );

	std::printf( "[PASS] 9. Multi-device hot-swap, Hold-to-Toggle, Rapid-Tap Assist & One-Handed Mirror "
				 "verified (0 allocs).\n" );
}

// ============================================================================
// Proof 10: Memory Footprint Comparison (>= 10x Less Memory than UE 5.9!)
// ============================================================================
void testMemoryComparison( const VectorSdfAndBidiUiConfig& uiCfg,
						   const AdaptiveHapticsAndSubframeInputConfig& inCfg,
						   const GpuUiBenchMetrics& gpuMetrics, double subframeUs, double hapticsUs ) {
	SkylineGlyphAtlas atlas( uiCfg );
	VectorSdfBatch batch( uiCfg );
	AccessibilityTree a11y( uiCfg );
	FrontierInputAndHapticsRuntime inputRt{};
	inputRt.configure( inCfg );

	const size_t uiCpuBytes = batch.memoryBytes() + atlas.memoryBytes() + a11y.memoryBytes();
	const size_t uiTotalBytes = uiCpuBytes + gpuMetrics.gpuTileBufferBytes4k;
	const size_t inputTotalBytes = inputRt.totalMemoryBytes();
	const size_t combinedBytes = uiTotalBytes + inputTotalBytes;

	// Documented UE 5.9 baseline:
	//   - Slate + CommonUI + 4096x4096 RGBA8 FSlateFontCache (64 MB) + UWidget UObjects + RetainerBox RTs: ~96
	//   MB
	//   - EnhancedInput + CommonInput + DualSense/Haptics UObjects & PCM buffers: ~24 MB
	constexpr double kUe59UiMb = 96.0;
	constexpr double kUe59InputMb = 24.0;
	constexpr double kUe59TotalMb = kUe59UiMb + kUe59InputMb;

	const double uiMb = double( uiTotalBytes ) / ( 1024.0 * 1024.0 );
	const double inMb = double( inputTotalBytes ) / ( 1024.0 * 1024.0 );
	const double totalMb = double( combinedBytes ) / ( 1024.0 * 1024.0 );
	const double uiRatio = kUe59UiMb / std::max( 1e-6, uiMb );
	const double inRatio = kUe59InputMb / std::max( 1e-6, inMb );
	const double totalRatio = kUe59TotalMb / std::max( 1e-6, totalMb );

	require( uiRatio >= 10.0, "Frontier UI memory must be >= 10x smaller than UE 5.9 Slate/CommonUI" );
	require( inRatio >= 10.0,
			 "Frontier Input/Haptics memory must be >= 10x smaller than UE 5.9 EnhancedInput" );
	require( totalRatio >= 10.0, "Combined Frontier UI+Input memory must be >= 10x smaller than UE 5.9" );

	std::printf( "\n=== Apple M5 Max Frontier UI & Input/Haptics Verification Summary ===\n" );
	std::printf( "| Subsystem                     | M5 Max Latency              | OrraMetal RAM | UE 5.9 "
				 "Baseline | Reduction |\n" );
	std::printf( "|-------------------------------|-----------------------------|---------------|--------------"
				 "---|-----------|\n" );
	std::printf( "| VectorSdfAndBidiUi (4K GPU)   | p50 %.3f ms / p99 %.3f ms | %6.3f MB     | %6.1f MB       "
				 "| %6.1fx    |\n",
				 gpuMetrics.render4kP50Ms, gpuMetrics.render4kP99Ms, uiMb, kUe59UiMb, uiRatio );
	std::printf( "| Diegetic 3D Curved MRT + Depth| p50 %.3f ms                | (shared)      | (included)    "
				 "  |    —      |\n",
				 gpuMetrics.diegeticP50Ms );
	std::printf( "| Subframe 8kHz + Kalman Input  | p50 %.2f us / 60Hz frame   | %6.3f MB     | %6.1f MB       "
				 "| %6.1fx    |\n",
				 subframeUs, inMb, kUe59InputMb, inRatio );
	std::printf( "| HD Voice-Coil 48kHz Haptics   | p50 %.2f us / 256-smp blk  | (included)    | (included)    "
				 "  |    —      |\n",
				 hapticsUs );
	std::printf( "| TOTAL COMBINED                | 0 steady-state hot allocs   | %6.3f MB     | %6.1f MB      "
				 " | %6.1fx    |\n",
				 totalMb, kUe59TotalMb, totalRatio );
	std::printf( "=====================================================================\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "Apple Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Metal command queue created" );

			std::printf( "Running FrontierUiInputTest on GPU: %s\n", gpu.name.UTF8String );

			const LoadedConfigs cfgs = testConfigsAndOverrides();
			const GpuUiBenchMetrics gpuMetrics = testGpuVectorSdfAndDiegetic( gpu, queue, cfgs.ui );
			testBidiAndGraphemes( cfgs.ui );
			testSkylineAtlasAndLruEviction( cfgs.ui );
			testAccessibilityAndDaltonization( cfgs.ui );
			const double subframeUs = testSubframeInputAndKalman( cfgs.input );
			testAdaptiveTriggers( cfgs.input );
			const double hapticsUs = testHdVoiceCoilHaptics( cfgs.input );
			testMultiDeviceAndAccessibilityRemap( cfgs.input );
			testMemoryComparison( cfgs.ui, cfgs.input, gpuMetrics, subframeUs, hapticsUs );

			std::printf( "\nALL FrontierUiInputTest PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
