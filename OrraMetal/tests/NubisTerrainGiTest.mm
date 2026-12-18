// Live Metal GPU test & M5 Max benchmark for Wave 7 World Systems:
//   1. Decima Nubis + Nubis^3 Volumetric Clouds (128^3 Perlin-Worley, 32^3 Worley,
//      512^2 Weather Map, 128x128x64 SDF Cloudscape, Multi-Octave Dual-Lobe HG,
//      Powder edge darkening, forward-scattering silver lining, superstorm internal
//      lightning boost, 4x4 temporal resolve with depth-discontinuity invalidation,
//      and <1.5 ms 4K 3840x2160 M5 Max GPU benchmark).
//   2. Decima Nested Clipmap Terrain (6 concentric world-snapped rings, 0.000 cm
//      skirtless T-junction vertex stitching, GPU screen-space error & roughness
//      LOD/tessellation evaluator, mass-conserving rolling wetness & footprint RT,
//      and horizon-spanning hierarchical min-max heightfield shadow raymarching).
//   3. Cascaded Sparse 3D Voxel Cache + 4-Key-Time L1-SH & Bent-Normal Relighting
//      (red brick wall color-bleed, green translucent foliage canopy transmission,
//      monotonic Dawn->Noon->Dusk->Night ToD blending, dynamic weather/lightning
//      injection, glossy voxel cone tracing fallback, and Hillaire 2020 Rayleigh/Mie
//      atmospheric scattering LUTs verifying blue noon zenith vs red sunset horizon).

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace engine::world::clouds;
using namespace engine::world::terrain;
using namespace engine::world::gi;

void require( bool ok, const std::string& msg, NSError* error = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( error != nil ) {
			full += ": ";
			full += error.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& relPath ) {
	std::ifstream f( "OrraMetal/" + relPath );
	if ( !f )
		f.open( relPath );
	require( bool( f ), "Unable to open shader source: " + relPath );
	std::string out;
	for ( std::string line; std::getline( f, line ); ) {
		if ( line == "#pragma once" )
			continue;
		out += line;
		out.push_back( '\n' );
	}
	return out;
}

id<MTLLibrary> compileMetalSources( id<MTLDevice> gpu, const std::vector<std::string>& relPaths ) {
	std::string src;
	for ( const auto& relPath : relPaths ) {
		src += readTextFile( relPath );
		src.push_back( '\n' );
	}

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil,
			 "Metal compilation failed for " + ( relPaths.empty() ? std::string{} : relPaths.back() ), err );
	return lib;
}

id<MTLLibrary> compileMetalPair( id<MTLDevice> gpu, const std::string& headerRel,
								 const std::string& metalRel ) {
	return compileMetalSources( gpu, { headerRel, metalRel } );
}

id<MTLComputePipelineState> makeComputePipeline( id<MTLDevice> gpu, id<MTLLibrary> lib, NSString* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:name];
	require( fn != nil, std::string( "Missing Metal kernel: " ) + name.UTF8String );
	NSError* err = nil;
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	require( pso != nil, std::string( "Failed compute PSO: " ) + name.UTF8String, err );
	return pso;
}

// Exact IEEE-754 binary16 -> binary32 decoder (warning-free across all C++20 builds).
float halfToFloat( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	uint32_t exp = uint32_t( h & 0x7C00u ) >> 10u;
	uint32_t mant = uint32_t( h & 0x03FFu );
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			exp = 127u - 14u;
			while ( ( mant & 0x0400u ) == 0u ) {
				mant <<= 1u;
				--exp;
			}
			mant &= 0x03FFu;
			bits = sign | ( exp << 23u ) | ( mant << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + ( 127u - 15u ) ) << 23u ) | ( mant << 13u );
	}
	float f = 0.0f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
}

float lumaRgb( simd_float3 c ) noexcept {
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

// Right-handed Z-up infinite reversed-Z ViewProj matrix (near=1, far=0, world units cm).
simd_float4x4 makeReversedZViewProj( simd_float3 eyeCm, simd_float3 targetCm, float fovYRad, float aspect,
									 float nearCm ) noexcept {
	const simd_float3 worldUp = { 0.0f, 0.0f, 1.0f };
	const simd_float3 fwd = simd_normalize( targetCm - eyeCm );
	const simd_float3 right = simd_normalize( simd_cross( fwd, worldUp ) );
	const simd_float3 up = simd_cross( right, fwd );

	simd_float4x4 view = matrix_identity_float4x4;
	view.columns[0] = simd_float4{ right.x, up.x, fwd.x, 0.0f };
	view.columns[1] = simd_float4{ right.y, up.y, fwd.y, 0.0f };
	view.columns[2] = simd_float4{ right.z, up.z, fwd.z, 0.0f };
	view.columns[3] =
		simd_float4{ -simd_dot( right, eyeCm ), -simd_dot( up, eyeCm ), -simd_dot( fwd, eyeCm ), 1.0f };

	const float f = 1.0f / std::tan( fovYRad * 0.5f );
	simd_float4x4 proj{};
	proj.columns[0] = simd_float4{ f / aspect, 0.0f, 0.0f, 0.0f };
	proj.columns[1] = simd_float4{ 0.0f, f, 0.0f, 0.0f };
	proj.columns[2] = simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f };
	proj.columns[3] = simd_float4{ 0.0f, 0.0f, nearCm, 0.0f };
	return simd_mul( proj, view );
}

id<MTLTexture> makeTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h, MTLTextureUsage usage,
						  MTLStorageMode storage = MTLStorageModeShared, bool mipmapped = false ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:mipmapped ? YES : NO];
	d.usage = usage;
	d.storageMode = storage;
	id<MTLTexture> t = [gpu newTextureWithDescriptor:d];
	require( t != nil, "Failed to create 2D texture" );
	return t;
}

id<MTLTexture> makeTex3D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h, uint32_t depth,
						  MTLTextureUsage usage, MTLStorageMode storage = MTLStorageModeShared,
						  bool mipmapped = false ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor new];
	d.textureType = MTLTextureType3D;
	d.pixelFormat = fmt;
	d.width = w;
	d.height = h;
	d.depth = depth;
	d.mipmapLevelCount =
		mipmapped ? ( NSUInteger( std::floor( std::log2( std::max( { w, h, depth } ) ) ) ) + 1u ) : 1u;
	d.usage = usage;
	d.storageMode = storage;
	id<MTLTexture> t = [gpu newTextureWithDescriptor:d];
	require( t != nil, "Failed to create 3D texture" );
	return t;
}

std::vector<simd_float4> readRgba16F2D( id<MTLTexture> tex ) {
	const uint32_t w = uint32_t( tex.width );
	const uint32_t h = uint32_t( tex.height );
	std::vector<uint16_t> raw( size_t( w ) * h * 4u );
	[tex getBytes:raw.data() bytesPerRow:w * 8u fromRegion:MTLRegionMake2D( 0, 0, w, h ) mipmapLevel:0];
	std::vector<simd_float4> out( size_t( w ) * h );
	for ( size_t i = 0; i < out.size(); ++i ) {
		out[i] = simd_float4{ halfToFloat( raw[4 * i + 0] ), halfToFloat( raw[4 * i + 1] ),
							  halfToFloat( raw[4 * i + 2] ), halfToFloat( raw[4 * i + 3] ) };
	}
	return out;
}

// ============================================================================
// Suite 1: Nubis + Nubis^3 Volumetric Clouds Verification & 4K M5 Max Benchmark
// ============================================================================

void runNubisCloudSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	printf( "[Wave7] Running Nubis + Nubis^3 Volumetric Cloud Suite...\n" );

	// 1. CPU/GPU shared physical phase & Powder invariant checks
	require( nubisPowder( 0.15f ) < nubisPowder( 1.20f ),
			 "Powder must darken thin outer edges vs deep billows" );
	require( nubisMultiScatterEnergy( 0.15f, 0.0f, 1.0f ) < nubisMultiScatterEnergy( 0.15f, 0.0f, 0.0f ),
			 "Multi-scatter Powder must darken thin edge when active" );
	require( nubisDualLobePhase( 0.99f ) > nubisDualLobePhase( 0.0f ) * 15.0f,
			 "Dual-lobe HG must produce strong forward silver-lining lobe" );

	id<MTLLibrary> lib =
		compileMetalPair( gpu, "Engine/World/Clouds/NubisClouds.h", "Engine/World/Clouds/NubisClouds.metal" );
	id<MTLComputePipelineState> psoBase = makeComputePipeline( gpu, lib, @"nubisBuildBaseNoise128" );
	id<MTLComputePipelineState> psoDetail = makeComputePipeline( gpu, lib, @"nubisBuildDetailNoise32" );
	id<MTLComputePipelineState> psoWeather = makeComputePipeline( gpu, lib, @"nubisBuildWeatherMap" );
	id<MTLComputePipelineState> psoSdf = makeComputePipeline( gpu, lib, @"nubisBuildSdfCloudscape" );
	id<MTLComputePipelineState> psoQuarter = makeComputePipeline( gpu, lib, @"nubisRaymarchQuarter4x4" );
	id<MTLComputePipelineState> psoResolve = makeComputePipeline( gpu, lib, @"nubisTemporalResolve" );
	id<MTLComputePipelineState> psoResolveFast = makeComputePipeline( gpu, lib, @"nubisTemporalResolveFast" );
	id<MTLComputePipelineState> psoEvalEdges = makeComputePipeline( gpu, lib, @"nubisEvalDiscontinuityEdges" );

	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> baseNoise128 =
		makeTex3D( gpu, MTLPixelFormatRGBA8Unorm, kNubisBaseNoiseDim, kNubisBaseNoiseDim, kNubisBaseNoiseDim,
				   rwUsage, MTLStorageModeShared, true );
	id<MTLTexture> detailNoise32 =
		makeTex3D( gpu, MTLPixelFormatRGBA8Unorm, kNubisDetailNoiseDim, kNubisDetailNoiseDim,
				   kNubisDetailNoiseDim, rwUsage, MTLStorageModeShared, false );
	id<MTLTexture> weatherMap = makeTex2D( gpu, MTLPixelFormatRGBA8Unorm, kNubisWeatherDim, kNubisWeatherDim,
										   rwUsage, MTLStorageModeShared );
	id<MTLTexture> sdfCloud = makeTex3D( gpu, MTLPixelFormatRG16Float, kNubisSdfDimXY, kNubisSdfDimXY,
										 kNubisSdfDimZ, rwUsage, MTLStorageModeShared, false );

	NubisCloudSystem nubis;
	nubis.applyPreset( NubisWeatherPreset::FairCumulus );
	nubis.config().coverage = 0.72f;
	nubis.config().cloudType = 0.65f;

	auto synthesizeVolumes = [&]( const NubisSynthParams& sp ) {
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

		[enc setComputePipelineState:psoBase];
		[enc setTexture:baseNoise128 atIndex:0];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kNubisBaseNoiseDim, kNubisBaseNoiseDim, kNubisBaseNoiseDim )
			threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];

		[enc setComputePipelineState:psoDetail];
		[enc setTexture:detailNoise32 atIndex:0];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kNubisDetailNoiseDim, kNubisDetailNoiseDim, kNubisDetailNoiseDim )
			threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];

		[enc setComputePipelineState:psoWeather];
		[enc setTexture:weatherMap atIndex:0];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kNubisWeatherDim, kNubisWeatherDim, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		[enc setComputePipelineState:psoSdf];
		[enc setTexture:sdfCloud atIndex:0];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kNubisSdfDimXY, kNubisSdfDimXY, kNubisSdfDimZ )
			threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
		[enc endEncoding];

		// Generate 3D mipmap pyramid for widening 6-tap cone light marches.
		id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
		[blit generateMipmapsForTexture:baseNoise128];
		[blit endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Nubis synthesis command buffer failed",
				 cb.error );
	};

	synthesizeVolumes( nubis.makeSynthParams() );

	// Verify 128^3 Perlin-Worley base noise range & tileability across X=0 / X=127 seam.
	{
		std::vector<uint8_t> slice( kNubisBaseNoiseDim * kNubisBaseNoiseDim * 4u );
		[baseNoise128 getBytes:slice.data()
				   bytesPerRow:kNubisBaseNoiseDim * 4u
				 bytesPerImage:kNubisBaseNoiseDim * kNubisBaseNoiseDim * 4u
					fromRegion:MTLRegionMake3D( 0, 0, 64, kNubisBaseNoiseDim, kNubisBaseNoiseDim, 1 )
				   mipmapLevel:0
						 slice:0];
		uint8_t minR = 255u, maxR = 0u;
		double seamDiff = 0.0;
		for ( uint32_t y = 0u; y < kNubisBaseNoiseDim; ++y ) {
			for ( uint32_t x = 0u; x < kNubisBaseNoiseDim; ++x ) {
				const uint8_t r = slice[( y * kNubisBaseNoiseDim + x ) * 4u];
				minR = std::min( minR, r );
				maxR = std::max( maxR, r );
			}
			const uint8_t leftR = slice[( y * kNubisBaseNoiseDim + 0u ) * 4u];
			const uint8_t rightR = slice[( y * kNubisBaseNoiseDim + ( kNubisBaseNoiseDim - 1u ) ) * 4u];
			seamDiff += std::abs( int( leftR ) - int( rightR ) ) / 255.0;
		}
		seamDiff /= double( kNubisBaseNoiseDim );
		printf( "  BaseNoise128 R range=[%u, %u], periodic seam diff=%.4f\n", unsigned( minR ),
				unsigned( maxR ), seamDiff );
		require( maxR - minR > 90u, "BaseNoise128 lacks Perlin-Worley contrast" );
		require( seamDiff < 0.08, "BaseNoise128 failed periodic tileability check" );
	}

	// Verify Nubis^3 128x128x64 RG16Float SDF Cloudscape (conservative positive SDF outside, dense inside).
	{
		std::vector<uint16_t> slice( kNubisSdfDimXY * kNubisSdfDimXY * 2u );
		[sdfCloud getBytes:slice.data()
			   bytesPerRow:kNubisSdfDimXY * 4u
			 bytesPerImage:kNubisSdfDimXY * kNubisSdfDimXY * 4u
				fromRegion:MTLRegionMake3D( 0, 0, kNubisSdfDimZ / 2u, kNubisSdfDimXY, kNubisSdfDimXY, 1 )
			   mipmapLevel:0
					 slice:0];
		float minSdf = 1e6f, maxSdf = -1e6f, maxDens = 0.0f;
		uint32_t outsideViolations = 0u;
		for ( size_t i = 0; i < kNubisSdfDimXY * kNubisSdfDimXY; ++i ) {
			const float dens = halfToFloat( slice[2 * i + 0] );
			const float sdf = halfToFloat( slice[2 * i + 1] );
			minSdf = std::min( minSdf, sdf );
			maxSdf = std::max( maxSdf, sdf );
			maxDens = std::max( maxDens, dens );
			if ( sdf > 0.5f && dens > 1e-4f )
				++outsideViolations;
		}
		printf( "  Nubis^3 SDF Cloudscape: sdf=[%.1f m, %.1f m], maxDensity=%.3f, outsideViolations=%u\n",
				minSdf, maxSdf, maxDens, outsideViolations );
		require( minSdf < -15.0f && maxSdf > 20.0f && maxDens > 0.35f && outsideViolations == 0u,
				 "Nubis^3 SDF voxel cloudscape invariant failed" );
	}

	// Helper to render a test frame (256x144) and read back resolved RGBA16Float pixels.
	const uint32_t testW = 256u, testH = 144u;
	const simd_uint2 qTest = NubisCloudSystem::quarterDimensions( testW, testH );
	id<MTLTexture> depthCurr = makeTex2D( gpu, MTLPixelFormatR32Float, testW, testH, rwUsage );
	id<MTLTexture> depthPrev = makeTex2D( gpu, MTLPixelFormatR32Float, testW, testH, rwUsage );
	id<MTLTexture> quarterCloud = makeTex2D( gpu, MTLPixelFormatRGBA16Float, qTest.x, qTest.y, rwUsage );
	id<MTLTexture> quarterDepth = makeTex2D( gpu, MTLPixelFormatR32Float, qTest.x, qTest.y, rwUsage );
	id<MTLTexture> resolvedA = makeTex2D( gpu, MTLPixelFormatRGBA16Float, testW, testH, rwUsage );
	id<MTLTexture> resolvedB = makeTex2D( gpu, MTLPixelFormatRGBA16Float, testW, testH, rwUsage );
	id<MTLTexture> resolvedFast = makeTex2D( gpu, MTLPixelFormatRGBA16Float, testW, testH, rwUsage );
	const uint32_t maxTestEdgePixels = testW * testH;
	id<MTLBuffer> testEdgePixelsBuf = [gpu newBufferWithLength:size_t( maxTestEdgePixels ) * sizeof( uint32_t )
													   options:MTLResourceStorageModePrivate];
	id<MTLBuffer> testEdgeArgsBuf = [gpu newBufferWithLength:16 options:MTLResourceStorageModePrivate];

	auto uploadDepth = []( id<MTLTexture> tex, const std::vector<float>& vals, uint32_t w, uint32_t h ) {
		[tex replaceRegion:MTLRegionMake2D( 0, 0, w, h )
			   mipmapLevel:0
				 withBytes:vals.data()
			   bytesPerRow:w * 4u];
	};
	std::vector<float> skyOnlyDepth( testW * testH, 0.0f );
	uploadDepth( depthCurr, skyOnlyDepth, testW, testH );
	uploadDepth( depthPrev, skyOnlyDepth, testW, testH );

	auto renderClouds = [&]( const NubisParams& p, id<MTLTexture> histTex, id<MTLTexture> outTex ) {
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

		[enc setComputePipelineState:psoQuarter];
		[enc setTexture:depthCurr atIndex:0];
		[enc setTexture:baseNoise128 atIndex:1];
		[enc setTexture:detailNoise32 atIndex:2];
		[enc setTexture:weatherMap atIndex:3];
		[enc setTexture:sdfCloud atIndex:4];
		[enc setTexture:quarterCloud atIndex:5];
		[enc setTexture:quarterDepth atIndex:6];
		[enc setBytes:&p length:sizeof( p ) atIndex:0];
		[enc setBuffer:testEdgeArgsBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( qTest.x, qTest.y, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 4, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures | MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoResolve];
		[enc setTexture:depthCurr atIndex:0];
		[enc setTexture:depthPrev atIndex:1];
		[enc setTexture:quarterCloud atIndex:2];
		[enc setTexture:quarterDepth atIndex:3];
		[enc setTexture:histTex atIndex:4];
		[enc setTexture:baseNoise128 atIndex:5];
		[enc setTexture:detailNoise32 atIndex:6];
		[enc setTexture:weatherMap atIndex:7];
		[enc setTexture:sdfCloud atIndex:8];
		[enc setTexture:outTex atIndex:9];
		[enc setBytes:&p length:sizeof( p ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( testW, testH, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Nubis render failed", cb.error );
	};

	auto renderCloudsFast = [&]( const NubisParams& p, id<MTLTexture> histTex, id<MTLTexture> outTex ) {
		const simd_uint2 fastTg = NubisCloudSystem::resolveFastThreadgroups( testW, testH );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

		[enc setComputePipelineState:psoQuarter];
		[enc setTexture:depthCurr atIndex:0];
		[enc setTexture:baseNoise128 atIndex:1];
		[enc setTexture:detailNoise32 atIndex:2];
		[enc setTexture:weatherMap atIndex:3];
		[enc setTexture:sdfCloud atIndex:4];
		[enc setTexture:quarterCloud atIndex:5];
		[enc setTexture:quarterDepth atIndex:6];
		[enc setBytes:&p length:sizeof( p ) atIndex:0];
		[enc setBuffer:testEdgeArgsBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( qTest.x, qTest.y, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 4, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures | MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoResolveFast];
		[enc setTexture:depthCurr atIndex:0];
		[enc setTexture:depthPrev atIndex:1];
		[enc setTexture:quarterCloud atIndex:2];
		[enc setTexture:quarterDepth atIndex:3];
		[enc setTexture:histTex atIndex:4];
		[enc setTexture:outTex atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:0];
		[enc setBuffer:testEdgePixelsBuf offset:0 atIndex:1];
		[enc setBuffer:testEdgeArgsBuf offset:0 atIndex:2];
		[enc setBytes:&maxTestEdgePixels length:sizeof( maxTestEdgePixels ) atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( fastTg.x, fastTg.y, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		[enc setComputePipelineState:psoEvalEdges];
		[enc setTexture:depthCurr atIndex:0];
		[enc setTexture:baseNoise128 atIndex:1];
		[enc setTexture:detailNoise32 atIndex:2];
		[enc setTexture:weatherMap atIndex:3];
		[enc setTexture:sdfCloud atIndex:4];
		[enc setTexture:outTex atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:0];
		[enc setBuffer:testEdgePixelsBuf offset:0 atIndex:1];
		[enc setBuffer:testEdgeArgsBuf offset:0 atIndex:2];
		[enc setBytes:&maxTestEdgePixels length:sizeof( maxTestEdgePixels ) atIndex:3];
		[enc dispatchThreadgroupsWithIndirectBuffer:testEdgeArgsBuf
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Nubis fast split render failed", cb.error );
	};

	const float fovY = 1.04719755f; // 60 deg
	const float aspect = float( testW ) / float( testH );
	const simd_float3 eyeCm = { 0.0f, 0.0f, 200.0f };

	// 2. Verify Powder darkening on thin outer cloud edges (90 deg perpendicular to sun).
	{
		nubis.resetTemporalHistory();
		nubis.config().forceFullEval = true;
		nubis.config().enableNearFieldSdf = false;
		nubis.config().enableAerialPerspective = false;

		NubisCameraFrame cam{};
		cam.cameraPosCm = eyeCm;
		cam.width = testW;
		cam.height = testH;
		cam.viewProj =
			makeReversedZViewProj( eyeCm, eyeCm + simd_float3{ 1000.0f, 0.0f, 550.0f }, fovY, aspect, 10.0f );
		cam.invViewProj = simd_inverse( cam.viewProj );

		NubisLightingState light{};
		light.sunDir = simd_normalize( simd_float3{ 0.0f, 1.0f, 0.45f } ); // perpendicular to +X view
		light.sunIntensity = 8.0f;
		light.ambientBottom = { 0.02f, 0.02f, 0.03f };
		light.ambientTop = { 0.05f, 0.06f, 0.08f };

		nubis.config().powderStrength = 1.0f;
		renderClouds( nubis.makeFrameParams( cam, light ), resolvedA, resolvedB );
		const auto withPowder = readRgba16F2D( resolvedB );

		nubis.resetTemporalHistory();
		nubis.config().powderStrength = 0.0f;
		renderClouds( nubis.makeFrameParams( cam, light ), resolvedA, resolvedB );
		const auto noPowder = readRgba16F2D( resolvedB );

		double sumThinOn = 0.0, sumThinOff = 0.0;
		uint32_t thinCount = 0u;
		for ( size_t i = 0; i < withPowder.size(); ++i ) {
			const float opacity = 1.0f - withPowder[i].w;
			if ( opacity > 0.08f && opacity < 0.50f ) {
				sumThinOn += double( lumaRgb( withPowder[i].xyz ) );
				sumThinOff += double( lumaRgb( noPowder[i].xyz ) );
				++thinCount;
			}
		}
		const double meanOn = sumThinOn / double( std::max( thinCount, 1u ) );
		const double meanOff = sumThinOff / double( std::max( thinCount, 1u ) );
		printf( "  Powder thin-edge check (%u px): powderON=%.4f < powderOFF=%.4f\n", thinCount, meanOn,
				meanOff );
		require( thinCount > 50u && meanOn < meanOff * 0.96,
				 "Powder effect failed to darken thin cloud edges" );
	}

	// 3. Verify forward-scattering silver lining near sun direction vs 90 deg perpendicular.
	{
		nubis.resetTemporalHistory();
		nubis.config().powderStrength = 1.0f;
		nubis.config().forceFullEval = true;
		nubis.config().enableNearFieldSdf = false;
		nubis.config().enableAerialPerspective = false;

		NubisCameraFrame cam{};
		cam.cameraPosCm = eyeCm;
		cam.width = testW;
		cam.height = testH;
		const simd_float3 viewDir = simd_normalize( simd_float3{ 1.0f, 0.0f, 0.48f } );
		cam.viewProj = makeReversedZViewProj( eyeCm, eyeCm + viewDir * 1000.0f, fovY, aspect, 10.0f );
		cam.invViewProj = simd_inverse( cam.viewProj );

		NubisLightingState nearSun{};
		nearSun.sunDir = viewDir; // sun directly behind cloud in view center!
		nearSun.sunIntensity = 8.0f;

		NubisLightingState perpSun = nearSun;
		perpSun.sunDir =
			simd_normalize( simd_float3{ 0.0f, 1.0f, 0.48f } ); // 90 deg azimuth away, same elevation!

		renderClouds( nubis.makeFrameParams( cam, nearSun ), resolvedA, resolvedB );
		const auto imgSun = readRgba16F2D( resolvedB );
		nubis.resetTemporalHistory();
		renderClouds( nubis.makeFrameParams( cam, perpSun ), resolvedA, resolvedB );
		const auto imgPerp = readRgba16F2D( resolvedB );

		double lumaSun = 0.0, lumaPerp = 0.0;
		uint32_t cloudPx = 0u;
		for ( uint32_t y = testH / 3u; y < ( 2u * testH ) / 3u; ++y ) {
			for ( uint32_t x = testW / 3u; x < ( 2u * testW ) / 3u; ++x ) {
				const size_t idx = size_t( y ) * testW + x;
				if ( 1.0f - imgSun[idx].w > 0.15f ) {
					lumaSun += double( lumaRgb( imgSun[idx].xyz ) );
					lumaPerp += double( lumaRgb( imgPerp[idx].xyz ) );
					++cloudPx;
				}
			}
		}
		const double meanSun = lumaSun / double( std::max( cloudPx, 1u ) );
		const double meanPerp = lumaPerp / double( std::max( cloudPx, 1u ) );
		printf( "  Silver-lining forward scatter (%u px): nearSun=%.4f vs perp=%.4f (ratio=%.2fx)\n", cloudPx,
				meanSun, meanPerp, meanSun / std::max( meanPerp, 1e-5 ) );
		require( cloudPx > 50u && meanSun > meanPerp * 1.8, "Forward-scattering silver lining too weak" );
	}

	// 4. Verify Superstorm internal lightning luminance boost.
	{
		nubis.applyPreset( NubisWeatherPreset::Superstorm );
		nubis.config().vortexCenterM = { 4800.0f, 0.0f, 2600.0f };
		nubis.config().forceFullEval = true;
		nubis.config().enableNearFieldSdf = false;
		nubis.config().enableAerialPerspective = false;
		synthesizeVolumes( nubis.makeSynthParams() );

		NubisCameraFrame cam{};
		cam.cameraPosCm = eyeCm;
		cam.width = testW;
		cam.height = testH;
		cam.viewProj = makeReversedZViewProj( eyeCm, eyeCm + simd_float3{ 480000.0f, 0.0f, 260000.0f }, fovY,
											  aspect, 10.0f );
		cam.invViewProj = simd_inverse( cam.viewProj );

		NubisLightingState stormLight{};
		stormLight.sunDir = simd_normalize( simd_float3{ -0.4f, 0.6f, 0.25f } );
		stormLight.sunIntensity = 1.8f;
		stormLight.ambientBottom = { 0.03f, 0.04f, 0.06f };
		stormLight.ambientTop = { 0.08f, 0.11f, 0.16f };

		nubis.clearLightning();
		nubis.resetTemporalHistory();
		renderClouds( nubis.makeFrameParams( cam, stormLight ), resolvedA, resolvedB );
		const auto darkStorm = readRgba16F2D( resolvedB );

		nubis.addLightningBolt( { 4400.0f, 0.0f, 2400.0f }, 1600.0f, { 18.0f, 22.0f, 36.0f }, 1.0f );
		nubis.addLightningBolt( { 5200.0f, 350.0f, 2850.0f }, 1400.0f, { 14.0f, 18.0f, 32.0f }, 0.95f );
		nubis.resetTemporalHistory();
		renderClouds( nubis.makeFrameParams( cam, stormLight ), resolvedA, resolvedB );
		const auto litStorm = readRgba16F2D( resolvedB );

		double sumDark = 0.0, sumLit = 0.0;
		for ( size_t i = 0; i < darkStorm.size(); ++i ) {
			sumDark += double( lumaRgb( darkStorm[i].xyz ) );
			sumLit += double( lumaRgb( litStorm[i].xyz ) );
		}
		printf( "  Superstorm internal lightning boost: off=%.4f -> on=%.4f (ratio=%.2fx)\n",
				sumDark / darkStorm.size(), sumLit / litStorm.size(), sumLit / std::max( sumDark, 1e-5 ) );
		require( sumLit > sumDark * 1.35, "Superstorm internal lightning did not boost thunderhead luminance" );
		nubis.clearLightning();
	}

	// 5. Verify 4x4 Temporal Reprojection & Depth-Discontinuity Invalidation (zero silhouette haloing!).
	{
		nubis.applyPreset( NubisWeatherPreset::FairCumulus );
		nubis.config().coverage = 0.78f;
		nubis.config().forceFullEval = false;
		nubis.config().enableTemporal = true;
		nubis.config().enableNearFieldSdf = false;
		synthesizeVolumes( nubis.makeSynthParams() );

		NubisCameraFrame cam{};
		cam.cameraPosCm = eyeCm;
		cam.width = testW;
		cam.height = testH;
		cam.viewProj =
			makeReversedZViewProj( eyeCm, eyeCm + simd_float3{ 1000.0f, 0.0f, 450.0f }, fovY, aspect, 10.0f );
		cam.invViewProj = simd_inverse( cam.viewProj );
		NubisLightingState light{};

		// Frame 0..3: foreground roof occluder covers x < 128 (reversed-Z depth = 0.5 -> 20 cm!).
		std::vector<float> roofDepth0( testW * testH, 0.0f );
		for ( uint32_t y = 0u; y < testH; ++y )
			for ( uint32_t x = 0u; x < 128u; ++x )
				roofDepth0[y * testW + x] = 0.5f;
		uploadDepth( depthCurr, roofDepth0, testW, testH );
		uploadDepth( depthPrev, roofDepth0, testW, testH );

		nubis.resetTemporalHistory();
		id<MTLTexture> hist = resolvedA;
		id<MTLTexture> dst = resolvedB;
		for ( uint32_t f = 0u; f < 4u; ++f ) {
			renderClouds( nubis.makeFrameParams( cam, light ), hist, dst );
			std::swap( hist, dst );
		}

		// Frame 4: roof silhouette shifts left to x < 112 -> strip [112..127] is newly exposed sky!
		std::vector<float> roofDepth1( testW * testH, 0.0f );
		for ( uint32_t y = 0u; y < testH; ++y )
			for ( uint32_t x = 0u; x < 112u; ++x )
				roofDepth1[y * testW + x] = 0.5f;
		uploadDepth( depthPrev, roofDepth0, testW, testH );
		uploadDepth( depthCurr, roofDepth1, testW, testH );

		const NubisParams temporalP = nubis.makeFrameParams( cam, light );
		renderClouds( temporalP, hist, dst );
		const auto temporalImg = readRgba16F2D( dst );

		// Also verify the 3-dispatch 2x2 split fast path (nubisTemporalResolveFast + indirect edge eval)!
		renderCloudsFast( temporalP, hist, resolvedFast );
		const auto fastImg = readRgba16F2D( resolvedFast );

		// Compute exact ground-truth per-pixel render of Frame 4 for comparison (distinct hist/out bindings).
		NubisParams exactP = temporalP;
		exactP.frameAndFlags.w |= kNubisFlagForceFullEval;
		renderClouds( exactP, dst, hist );
		const auto exactImg = readRgba16F2D( hist );

		double maxStripErr = 0.0;
		double maxFastStripErr = 0.0;
		double stripCloudOpacity = 0.0;
		double fastStripCloudOpacity = 0.0;
		uint32_t nonActiveCount = 0u;
		const simd_uint2 activeSub = nubisBayerOffset( temporalP.frameAndFlags.x );
		for ( uint32_t y = 20u; y < testH - 20u; ++y ) {
			for ( uint32_t x = 112u; x < 128u; ++x ) {
				if ( ( x & 3u ) == activeSub.x && ( y & 3u ) == activeSub.y )
					continue; // test non-Bayer pixels that rely on depth-discontinuity invalidation!
				const size_t idx = size_t( y ) * testW + x;
				const float diff = simd_length( temporalImg[idx] - exactImg[idx] );
				const float fastDiff = simd_length( fastImg[idx] - exactImg[idx] );
				maxStripErr = std::max( maxStripErr, double( diff ) );
				maxFastStripErr = std::max( maxFastStripErr, double( fastDiff ) );
				stripCloudOpacity += double( 1.0f - temporalImg[idx].w );
				fastStripCloudOpacity += double( 1.0f - fastImg[idx].w );
				++nonActiveCount;
			}
		}
		stripCloudOpacity /= double( std::max( nonActiveCount, 1u ) );
		fastStripCloudOpacity /= double( std::max( nonActiveCount, 1u ) );
		printf( "  Depth-discontinuity invalidation (%u non-Bayer edge px): maxErr=%.5f (fast=%.5f), "
				"exposedOpacity=%.3f (fast=%.3f)\n",
				nonActiveCount, maxStripErr, maxFastStripErr, stripCloudOpacity, fastStripCloudOpacity );
		require( nonActiveCount > 200u && maxStripErr < 0.02 && stripCloudOpacity > 0.15,
				 "Depth discontinuity failed to trigger instant per-pixel cloud evaluation (halo detected)" );
		require( maxFastStripErr < 0.02 && fastStripCloudOpacity > 0.15,
				 "Split 2x2 fast resolve failed depth-discontinuity indirect edge evaluation" );
	}

	// 6. 4K (3840x2160) M5 Max GPU Performance Benchmark (< 1.5 ms budget!).
	{
		const uint32_t benchW = 3840u, benchH = 2160u;
		const simd_uint2 qBench = NubisCloudSystem::quarterDimensions( benchW, benchH );
		id<MTLTexture> bDepthCurr =
			makeTex2D( gpu, MTLPixelFormatR32Float, benchW, benchH, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> bDepthPrev =
			makeTex2D( gpu, MTLPixelFormatR32Float, benchW, benchH, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> bQuarterC =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, qBench.x, qBench.y, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> bQuarterD =
			makeTex2D( gpu, MTLPixelFormatR32Float, qBench.x, qBench.y, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> bHistA =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, benchW, benchH, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> bHistB =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, benchW, benchH, rwUsage, MTLStorageModePrivate );

		// Zero-initialize 4K reversed-Z depth textures (0.0 = open sky) in two single-buffer blits.
		{
			const size_t fullBytes = size_t( benchW ) * benchH * 4u;
			id<MTLBuffer> zeroBuf = [gpu newBufferWithLength:fullBytes options:MTLResourceStorageModeShared];
			std::memset( zeroBuf.contents, 0, fullBytes );
			id<MTLCommandBuffer> zcb = [queue commandBuffer];
			id<MTLBlitCommandEncoder> blit = [zcb blitCommandEncoder];
			[blit copyFromBuffer:zeroBuf
					   sourceOffset:0
				  sourceBytesPerRow:benchW * 4u
				sourceBytesPerImage:fullBytes
						 sourceSize:MTLSizeMake( benchW, benchH, 1 )
						  toTexture:bDepthCurr
				   destinationSlice:0
				   destinationLevel:0
				  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			[blit copyFromBuffer:zeroBuf
					   sourceOffset:0
				  sourceBytesPerRow:benchW * 4u
				sourceBytesPerImage:fullBytes
						 sourceSize:MTLSizeMake( benchW, benchH, 1 )
						  toTexture:bDepthPrev
				   destinationSlice:0
				   destinationLevel:0
				  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			[blit endEncoding];
			[zcb commit];
			[zcb waitUntilCompleted];
		}

		nubis.applyPreset( NubisWeatherPreset::FairCumulus );
		nubis.config().forceFullEval = false;
		nubis.config().enableTemporal = true;
		nubis.config().enableNearFieldSdf = true;
		nubis.config().enableAerialPerspective = true;
		nubis.config().maxFarSteps = 48u;
		nubis.resetTemporalHistory();

		NubisCameraFrame cam{};
		cam.cameraPosCm = eyeCm;
		cam.width = benchW;
		cam.height = benchH;
		cam.viewProj = makeReversedZViewProj( eyeCm, eyeCm + simd_float3{ 1000.0f, 0.0f, 420.0f }, fovY,
											  float( benchW ) / float( benchH ), 10.0f );
		cam.invViewProj = simd_inverse( cam.viewProj );
		NubisLightingState light{};

		id<MTLTexture> hist = bHistA;
		id<MTLTexture> dst = bHistB;
		const uint32_t maxEdgePixels = benchW * benchH;
		id<MTLBuffer> edgePixelsBuf = [gpu newBufferWithLength:size_t( maxEdgePixels ) * sizeof( uint32_t )
													   options:MTLResourceStorageModePrivate];
		id<MTLBuffer> edgeArgsBuf = [gpu newBufferWithLength:16 options:MTLResourceStorageModePrivate];
		std::vector<double> gpuMs;
		gpuMs.reserve( 16u );

		const simd_uint2 fastBenchTg = NubisCloudSystem::resolveFastThreadgroups( benchW, benchH );
		for ( uint32_t f = 0u; f < 20u; ++f ) {
			const NubisParams fp = nubis.makeFrameParams( cam, light );
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

			// Pass 1: 16x4 coalesced quarter-res raymarch (also resets edgeArgs in thread (0,0)!)
			[enc setComputePipelineState:psoQuarter];
			[enc setTexture:bDepthCurr atIndex:0];
			[enc setTexture:baseNoise128 atIndex:1];
			[enc setTexture:detailNoise32 atIndex:2];
			[enc setTexture:weatherMap atIndex:3];
			[enc setTexture:sdfCloud atIndex:4];
			[enc setTexture:bQuarterC atIndex:5];
			[enc setTexture:bQuarterD atIndex:6];
			[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
			[enc setBuffer:edgeArgsBuf offset:0 atIndex:1];
			[enc dispatchThreads:MTLSizeMake( qBench.x, qBench.y, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 4, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures | MTLBarrierScopeBuffers];

			// Pass 2: 2x2 pixels/thread split temporal resolve (updates edgeArgs.threadgroupsX via
			// atomic_fetch_max!)
			[enc setComputePipelineState:psoResolveFast];
			[enc setTexture:bDepthCurr atIndex:0];
			[enc setTexture:bDepthPrev atIndex:1];
			[enc setTexture:bQuarterC atIndex:2];
			[enc setTexture:bQuarterD atIndex:3];
			[enc setTexture:hist atIndex:4];
			[enc setTexture:dst atIndex:5];
			[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
			[enc setBuffer:edgePixelsBuf offset:0 atIndex:1];
			[enc setBuffer:edgeArgsBuf offset:0 atIndex:2];
			[enc setBytes:&maxEdgePixels length:sizeof( maxEdgePixels ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( fastBenchTg.x, fastBenchTg.y, 1 )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			// Pass 3: Indirect discontinuity edge evaluation (0 TGs in steady-state open sky!)
			[enc setComputePipelineState:psoEvalEdges];
			[enc setTexture:bDepthCurr atIndex:0];
			[enc setTexture:baseNoise128 atIndex:1];
			[enc setTexture:detailNoise32 atIndex:2];
			[enc setTexture:weatherMap atIndex:3];
			[enc setTexture:sdfCloud atIndex:4];
			[enc setTexture:dst atIndex:5];
			[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
			[enc setBuffer:edgePixelsBuf offset:0 atIndex:1];
			[enc setBuffer:edgeArgsBuf offset:0 atIndex:2];
			[enc setBytes:&maxEdgePixels length:sizeof( maxEdgePixels ) atIndex:3];
			[enc dispatchThreadgroupsWithIndirectBuffer:edgeArgsBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[enc endEncoding];

			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted, "4K Nubis benchmark failed", cb.error );

			if ( f >= 4u ) {
				const double elapsedMs = ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0;
				gpuMs.push_back( elapsedMs );
			}
			std::swap( hist, dst );
		}
		// Measure isolated quarter-res raymarch median time for diagnostic clarity.
		double quarterOnlyMs = 0.0;
		{
			std::vector<double> qMs;
			qMs.reserve( 8u );
			for ( uint32_t q = 0u; q < 10u; ++q ) {
				const NubisParams fp = nubis.makeFrameParams( cam, light );
				id<MTLCommandBuffer> cb = [queue commandBuffer];
				id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
				[enc setComputePipelineState:psoQuarter];
				[enc setTexture:bDepthCurr atIndex:0];
				[enc setTexture:baseNoise128 atIndex:1];
				[enc setTexture:detailNoise32 atIndex:2];
				[enc setTexture:weatherMap atIndex:3];
				[enc setTexture:sdfCloud atIndex:4];
				[enc setTexture:bQuarterC atIndex:5];
				[enc setTexture:bQuarterD atIndex:6];
				[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
				[enc setBuffer:edgeArgsBuf offset:0 atIndex:1];
				[enc dispatchThreads:MTLSizeMake( qBench.x, qBench.y, 1 )
					threadsPerThreadgroup:MTLSizeMake( 16, 4, 1 )];
				[enc endEncoding];
				[cb commit];
				[cb waitUntilCompleted];
				if ( q >= 2u )
					qMs.push_back( ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0 );
			}
			std::sort( qMs.begin(), qMs.end() );
			quarterOnlyMs = qMs[qMs.size() / 2u];
		}
		std::sort( gpuMs.begin(), gpuMs.end() );
		const double medianMs = gpuMs[gpuMs.size() / 2u];
		const double minMs = gpuMs.front();
		printf( "  4K (3840x2160) Nubis 4x4 Temporal GPU time on %s: median=%.3f ms, min=%.3f ms "
				"(quarter=%.3f ms, resolve=%.3f ms, budget < 1.500 ms)\n",
				gpu.name.UTF8String, medianMs, minMs, quarterOnlyMs,
				std::max( 0.0, medianMs - quarterOnlyMs ) );
		require( medianMs < 1.5, "Nubis 4K temporal frame time exceeded 1.5 ms budget" );
	}
}

// ============================================================================
// Suite 2: Terrain Clipmap Nested Rings, 0.000 cm Stitching & Heightfield Shadows
// ============================================================================

void runTerrainClipmapSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	printf( "[Wave7] Running Terrain Clipmap & Heightfield Shadow Suite...\n" );

	id<MTLLibrary> lib = compileMetalSources(
		gpu, { "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h",
			   "Engine/World/Terrain/TerrainClipmap.h", "Engine/World/Terrain/TerrainClipmap.metal" } );
	id<MTLComputePipelineState> psoLod = makeComputePipeline( gpu, lib, @"clipmapEvaluateLod" );
	id<MTLComputePipelineState> psoVerts = makeComputePipeline( gpu, lib, @"clipmapEvaluateVertices" );
	id<MTLComputePipelineState> psoStamp = makeComputePipeline( gpu, lib, @"clipmapStampDeformation" );
	id<MTLComputePipelineState> psoMinMaxSpd = makeComputePipeline( gpu, lib, @"clipmapBuildMinMaxHeightSpd" );
	id<MTLComputePipelineState> psoShadowMap = makeComputePipeline( gpu, lib, @"clipmapHeightfieldShadow" );
	id<MTLComputePipelineState> psoShadowBatch =
		makeComputePipeline( gpu, lib, @"clipmapHeightfieldShadowBatch" );

	// Also verify both clipmapVertex and zero-copy clipmapVertexNested link cleanly as Metal vertex shaders.
	{
		id<MTLFunction> vfn = [lib newFunctionWithName:@"clipmapVertex"];
		require( vfn != nil, "Missing clipmapVertex vertex function" );
		id<MTLFunction> vfnNested = [lib newFunctionWithName:@"clipmapVertexNested"];
		require( vfnNested != nil, "Missing clipmapVertexNested vertex function" );
	}

	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	const uint32_t hfDim = 512u;
	id<MTLTexture> heightPyramid =
		makeTex2D( gpu, MTLPixelFormatRG32Float, hfDim, hfDim, rwUsage, MTLStorageModeShared, true );
	const uint32_t mipCount = uint32_t( heightPyramid.mipmapLevelCount );

	// Synthesize mountainous heightfield with a 280m-tall North-South ridge at x = +25000 cm
	// and a flat valley at x < 0 cm, storing (height, height) at mip 0 for min-max pyramid!
	TerrainClipmapSystem terrain;
	terrain.config().baseStepCm = 100.0f;
	terrain.config().heightOriginCm = { -102400.0f, -102400.0f };
	terrain.config().heightSpanCm = { 204800.0f, 204800.0f };
	terrain.config().heightTexelSizeCm = 204800.0f / float( hfDim );
	terrain.config().heightMipCount = mipCount;
	terrain.config().globalMaxHeightCm = 35000.0f;
	terrain.config().microAmpCm = 12.0f;

	auto evalSyntheticHf = []( float wx, float wy ) noexcept -> float {
		// Tall sharp mountain ridge at x = +25000 cm (+250 m), height = 28000 cm (280 m).
		const float dxRidge = ( wx - 25000.0f ) / 9500.0f;
		const float ridge = 28000.0f * std::exp( -dxRidge * dxRidge );
		// Rolling hills off-axis (|y| > 10000 cm) for LOD roughness contrast while keeping y=0 plain clean.
		const float hillMask = std::clamp( ( std::abs( wy ) - 10000.0f ) / 10000.0f, 0.0f, 1.0f );
		const float hills = hillMask * 3200.0f * ( std::sin( wx * 0.00023f ) * std::cos( wy * 0.00019f ) );
		return std::max( 0.0f, ridge + hills );
	};

	std::vector<simd_float2> hfMip0( hfDim * hfDim );
	for ( uint32_t y = 0u; y < hfDim; ++y ) {
		for ( uint32_t x = 0u; x < hfDim; ++x ) {
			const float wx = terrain.config().heightOriginCm.x +
							 ( ( float( x ) + 0.5f ) / float( hfDim ) ) * terrain.config().heightSpanCm.x;
			const float wy = terrain.config().heightOriginCm.y +
							 ( ( float( y ) + 0.5f ) / float( hfDim ) ) * terrain.config().heightSpanCm.y;
			const float h = evalSyntheticHf( wx, wy );
			hfMip0[y * hfDim + x] = simd_float2{ h, h };
		}
	}
	[heightPyramid replaceRegion:MTLRegionMake2D( 0, 0, hfDim, hfDim )
					 mipmapLevel:0
					   withBytes:hfMip0.data()
					 bytesPerRow:hfDim * sizeof( simd_float2 )];

	// Build hierarchical conservative Min-Max height mip pyramid on GPU via SPD-style fused SRAM dispatches.
	std::vector<id<MTLTexture>> hfMipViews( mipCount );
	for ( uint32_t m = 0u; m < mipCount; ++m ) {
		hfMipViews[m] = [heightPyramid newTextureViewWithPixelFormat:MTLPixelFormatRG32Float
														 textureType:MTLTextureType2D
															  levels:NSMakeRange( m, 1u )
															  slices:NSMakeRange( 0u, 1u )];
	}
	const auto spdBatches = TerrainClipmapSystem::planMinMaxMipBatches( hfDim, hfDim, mipCount );
	auto encodeMinMaxSpd = [&]( id<MTLComputeCommandEncoder> enc, const std::vector<id<MTLTexture>>& views,
								const std::vector<ClipmapSpdMipBatch>& batches ) {
		const uint32_t totalMips = uint32_t( views.size() );
		[enc setComputePipelineState:psoMinMaxSpd];
		for ( const auto& b : batches ) {
			[enc setTexture:views[b.srcMip] atIndex:0];
			for ( uint32_t k = 0u; k < kClipmapSpdMaxMips; ++k ) {
				const uint32_t dstM = std::min( b.srcMip + 1u + k, totalMips - 1u );
				[enc setTexture:views[dstM] atIndex:1u + k];
			}
			[enc setBytes:&b.mipCount length:sizeof( b.mipCount ) atIndex:0];
			[enc dispatchThreadgroups:MTLSizeMake( b.tgX, b.tgY, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
	};
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		encodeMinMaxSpd( enc, hfMipViews, spdBatches );
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "SPD min-max height mip build failed",
				 cb.error );
	}

	// Verify SPD odd-dimension border fold on a 15x15 pyramid with an extreme peak at (14, 14)!
	{
		const uint32_t oddDim = 15u;
		id<MTLTexture> oddPyr =
			makeTex2D( gpu, MTLPixelFormatRG32Float, oddDim, oddDim, rwUsage, MTLStorageModeShared, true );
		const uint32_t oddMips = uint32_t( oddPyr.mipmapLevelCount );
		std::vector<simd_float2> oddData( oddDim * oddDim, simd_float2{ 100.0f, 100.0f } );
		oddData[( oddDim - 1u ) * oddDim + ( oddDim - 1u )] = simd_float2{ 5.0f, 9999.0f };
		[oddPyr replaceRegion:MTLRegionMake2D( 0, 0, oddDim, oddDim )
				  mipmapLevel:0
					withBytes:oddData.data()
				  bytesPerRow:oddDim * sizeof( simd_float2 )];
		std::vector<id<MTLTexture>> oddViews( oddMips );
		for ( uint32_t m = 0u; m < oddMips; ++m ) {
			oddViews[m] = [oddPyr newTextureViewWithPixelFormat:MTLPixelFormatRG32Float
													textureType:MTLTextureType2D
														 levels:NSMakeRange( m, 1u )
														 slices:NSMakeRange( 0u, 1u )];
		}
		const auto oddBatches = TerrainClipmapSystem::planMinMaxMipBatches( oddDim, oddDim, oddMips );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		encodeMinMaxSpd( enc, oddViews, oddBatches );
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Odd-dim SPD pyramid build failed", cb.error );
		simd_float2 topMm{ 0.0f, 0.0f };
		[oddPyr getBytes:&topMm
			 bytesPerRow:sizeof( simd_float2 )
			  fromRegion:MTLRegionMake2D( 0, 0, 1, 1 )
			 mipmapLevel:oddMips - 1u];
		require( std::abs( topMm.x - 5.0f ) < 1e-3f && std::abs( topMm.y - 9999.0f ) < 1e-3f,
				 "SPD odd-dimension border fold dropped corner texel" );
	}

	// Create rolling RGBA16Float DeformationField RT and stamp a mass-conserving boot print.
	const uint32_t deformDim = 256u;
	id<MTLTexture> deformTex = makeTex2D( gpu, MTLPixelFormatRGBA16Float, deformDim, deformDim, rwUsage );
	{
		std::vector<uint16_t> zeros( deformDim * deformDim * 4u, 0u );
		[deformTex replaceRegion:MTLRegionMake2D( 0, 0, deformDim, deformDim )
					 mipmapLevel:0
					   withBytes:zeros.data()
					 bytesPerRow:deformDim * 8u];
	}

	const simd_float3 camPosCm = { 137.4f, -289.7f, 650.0f }; // intentionally non-grid-aligned!
	terrain.updateDeformationAnchor( { camPosCm.x, camPosCm.y }, deformDim );
	terrain.queueFootprint( { camPosCm.x + 120.0f, camPosCm.y - 80.0f }, { 1.0f, 0.25f }, 90.0f, 55.0f, 8.0f,
							0.90f, 0.95f, 0.0f );

	const simd_float4x4 vp = makeReversedZViewProj( camPosCm, camPosCm + simd_float3{ 25000.0f, 0.0f, 8000.0f },
													1.047f, 16.0f / 9.0f, 10.0f );
	const ClipmapFrameParams frameParams = terrain.makeFrameParams( vp, camPosCm, 10.0f );

	// Verify ring index buffer skips inner cutouts cleanly.
	const auto cpuRings = terrain.buildRings( camPosCm );
	const auto meshIdx = TerrainClipmapSystem::buildRingIndices( cpuRings );
	require( meshIdx.indexCounts[0] == kRingGridSize * kRingGridSize * 6u,
			 "Ring 0 must have full 64x64 quad mesh" );
	for ( uint32_t r = 1u; r < kClipmapRings; ++r ) {
		require( meshIdx.indexCounts[r] == ( kRingGridSize * kRingGridSize - 32u * 32u ) * 6u,
				 "Outer clipmap ring must skip exact 32x32 inner hole" );
	}

	// Stamp footprint deformation and verify depression + mass-conserving raised rim + wetness!
	{
		const auto& stamps = terrain.queuedStamps();
		const uint32_t stampCount = uint32_t( stamps.size() );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoStamp];
		[enc setTexture:deformTex atIndex:0];
		[enc setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
		[enc setBytes:stamps.data() length:stamps.size() * sizeof( DeformationStamp ) atIndex:1];
		[enc setBytes:&stampCount length:sizeof( stampCount ) atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( deformDim + 15u ) / 16u, ( deformDim + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Deformation stamp failed", cb.error );

		const auto defPx = readRgba16F2D( deformTex );
		float minDepress = 0.0f, maxRim = 0.0f, maxWet = 0.0f;
		double bowlVol = 0.0, rimVol = 0.0;
		for ( const auto& px : defPx ) {
			minDepress = std::min( minDepress, px.x );
			maxRim = std::max( maxRim, px.y );
			maxWet = std::max( maxWet, px.z );
			bowlVol += double( -px.x );
			rimVol += double( px.y );
		}
		const double massRatio = rimVol / std::max( bowlVol, 1e-6 );
		printf( "  Footprint RT: depress=%.2f cm, rim=%.2f cm, wetness=%.2f, massConservationRatio=%.3f\n",
				minDepress, maxRim, maxWet, massRatio );
		require( minDepress < -5.0f && maxRim > 2.5f && maxWet > 0.7f && massRatio > 0.75 && massRatio < 1.25,
				 "Rolling mass-conserving footprint wetness RT failed" );
	}

	// Evaluate all 6 rings via GPU clipmapEvaluateVertices and verify 0.000 cm crack error
	// across ALL 5 Ring L / Ring L+1 seams (both even shared vertices and odd T-junction midpoints!).
	{
		std::array<std::vector<ClipmapEvaluatedVertex>, kClipmapRings> ringVerts{};
		id<MTLBuffer> vBuf = [gpu newBufferWithLength:kRingVertexCount * sizeof( ClipmapEvaluatedVertex )
											  options:MTLResourceStorageModeShared];
		for ( uint32_t r = 0u; r < kClipmapRings; ++r ) {
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoVerts];
			[enc setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
			[enc setBytes:&r length:sizeof( r ) atIndex:1];
			[enc setBuffer:vBuf offset:0 atIndex:2];
			[enc setTexture:heightPyramid atIndex:0];
			[enc setTexture:deformTex atIndex:1];
			[enc dispatchThreads:MTLSizeMake( kRingVertsPerSide, kRingVertsPerSide, 1 )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted, "clipmapEvaluateVertices failed", cb.error );

			ringVerts[r].resize( kRingVertexCount );
			std::memcpy( ringVerts[r].data(), vBuf.contents,
						 kRingVertexCount * sizeof( ClipmapEvaluatedVertex ) );
		}

		float maxCrackCm = 0.0f;
		uint32_t seamChecks = 0u;
		auto vertAt = [&]( uint32_t r, uint32_t ix, uint32_t iy ) -> simd_float3 {
			return ringVerts[r][iy * kRingVertsPerSide + ix].worldPosMorph.xyz;
		};

		for ( uint32_t r = 0u; r + 1u < kClipmapRings; ++r ) {
			const auto& outer = frameParams.rings[r + 1u];
			const uint32_t hMinX = outer.holeBounds.x;
			const uint32_t hMinY = outer.holeBounds.y;
			const uint32_t hMaxX = outer.holeBounds.z;
			const uint32_t hMaxY = outer.holeBounds.w;

			// Left (ix=0) and Right (ix=64) perimeter edges of Ring r vs Ring r+1 hole left/right edges.
			for ( uint32_t side = 0u; side < 2u; ++side ) {
				const uint32_t fineX = ( side == 0u ) ? 0u : kRingGridSize;
				const uint32_t coarseX = ( side == 0u ) ? hMinX : hMaxX;
				for ( uint32_t iy = 0u; iy <= kRingGridSize; ++iy ) {
					const simd_float3 pFine = vertAt( r, fineX, iy );
					const uint32_t cy = hMinY + ( iy >> 1u );
					const simd_float3 pCoarse =
						( ( iy & 1u ) == 0u )
							? vertAt( r + 1u, coarseX, cy )
							: ( 0.5f * ( vertAt( r + 1u, coarseX, cy ) + vertAt( r + 1u, coarseX, cy + 1u ) ) );
					maxCrackCm = std::max( maxCrackCm, simd_length( pFine - pCoarse ) );
					++seamChecks;
				}
			}

			// Bottom (iy=0) and Top (iy=64) perimeter edges of Ring r vs Ring r+1 hole bottom/top edges.
			for ( uint32_t side = 0u; side < 2u; ++side ) {
				const uint32_t fineY = ( side == 0u ) ? 0u : kRingGridSize;
				const uint32_t coarseY = ( side == 0u ) ? hMinY : hMaxY;
				for ( uint32_t ix = 0u; ix <= kRingGridSize; ++ix ) {
					const simd_float3 pFine = vertAt( r, ix, fineY );
					const uint32_t cx = hMinX + ( ix >> 1u );
					const simd_float3 pCoarse =
						( ( ix & 1u ) == 0u )
							? vertAt( r + 1u, cx, coarseY )
							: ( 0.5f * ( vertAt( r + 1u, cx, coarseY ) + vertAt( r + 1u, cx + 1u, coarseY ) ) );
					maxCrackCm = std::max( maxCrackCm, simd_length( pFine - pCoarse ) );
					++seamChecks;
				}
			}
		}
		printf( "  Skirtless Clipmap Seam Check (%u boundary verts across 5 seams): maxCrack=%.6f cm\n",
				seamChecks, maxCrackCm );
		require( seamChecks == 5u * 4u * 65u && maxCrackCm < 1e-3f,
				 "Clipmap ring stitching crack error exceeded 0.000 cm threshold" );
	}

	// Verify GPU Screen-Space Error & Terrain Roughness LOD Evaluator (clipmapEvaluateLod).
	{
		id<MTLBuffer> lodBuf = [gpu newBufferWithLength:kClipmapTotalPatches * sizeof( ClipmapPatchLod )
												options:MTLResourceStorageModeShared];
		id<MTLBuffer> tessBuf = [gpu newBufferWithLength:kClipmapTotalPatches * 12u
												 options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoLod];
		[enc setTexture:heightPyramid atIndex:0];
		[enc setTexture:deformTex atIndex:1];
		[enc setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
		[enc setBuffer:lodBuf offset:0 atIndex:1];
		[enc setBuffer:tessBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( kClipmapTotalPatches, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "clipmapEvaluateLod failed", cb.error );

		const auto* patches = static_cast<const ClipmapPatchLod*>( lodBuf.contents );
		uint32_t visibleCount = 0u, culledCount = 0u;
		float maxTess = 0.0f, minVisTess = 1e6f;
		for ( uint32_t i = 0u; i < kClipmapTotalPatches; ++i ) {
			if ( patches[i].visible != 0u ) {
				++visibleCount;
				maxTess = std::max( maxTess, patches[i].tessFactor );
				minVisTess = std::min( minVisTess, patches[i].tessFactor );
			} else {
				++culledCount;
			}
		}
		printf( "  Clipmap GPU LOD: visible=%u, culled=%u, tessRange=[%.2f, %.2f]\n", visibleCount, culledCount,
				minVisTess, maxTess );
		require( visibleCount > 20u && culledCount > 40u && maxTess > minVisTess + 0.5f,
				 "Clipmap GPU screen-space error / frustum culling check failed" );
	}

	// Verify Long-Distance Hierarchical Min-Max Heightfield Shadow Raymarching behind 280m mountain ridge!
	{
		terrain.config().sunDir =
			simd_normalize( simd_float3{ 0.95f, 0.0f, 0.312f } ); // ~18 deg elevation in +X
		const ClipmapFrameParams shadowP = terrain.makeFrameParams( vp, camPosCm, 10.0f );

		// 1. Batched exact probe queries: valley behind ridge vs ridge crest vs sunlit plain in front.
		const std::array<HeightfieldShadowQuery, 3> queries = {
			HeightfieldShadowQuery{ { -25000.0f, 0.0f, evalSyntheticHf( -25000.0f, 0.0f ), 15.0f } },
			HeightfieldShadowQuery{ { 25000.0f, 0.0f, evalSyntheticHf( 25000.0f, 0.0f ), 15.0f } },
			HeightfieldShadowQuery{ { 55000.0f, 0.0f, evalSyntheticHf( 55000.0f, 0.0f ), 15.0f } } };
		const uint32_t qCount = uint32_t( queries.size() );
		id<MTLBuffer> qBuf = [gpu newBufferWithBytes:queries.data()
											  length:sizeof( queries )
											 options:MTLResourceStorageModeShared];
		id<MTLBuffer> rBuf = [gpu newBufferWithLength:qCount * sizeof( HeightfieldShadowResult )
											  options:MTLResourceStorageModeShared];
		id<MTLTexture> shadowMap = makeTex2D( gpu, MTLPixelFormatRGBA16Float, 128u, 128u, rwUsage );

		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoShadowBatch];
		[enc setTexture:heightPyramid atIndex:0];
		[enc setBytes:&shadowP length:sizeof( shadowP ) atIndex:0];
		[enc setBuffer:qBuf offset:0 atIndex:1];
		[enc setBuffer:rBuf offset:0 atIndex:2];
		[enc setBytes:&qCount length:sizeof( qCount ) atIndex:3];
		[enc dispatchThreads:MTLSizeMake( qCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( qCount, 1, 1 )];

		[enc setComputePipelineState:psoShadowMap];
		[enc setTexture:heightPyramid atIndex:0];
		[enc setTexture:shadowMap atIndex:1];
		[enc setBytes:&shadowP length:sizeof( shadowP ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( 128, 128, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Heightfield shadow dispatch failed", cb.error );

		const auto* res = static_cast<const HeightfieldShadowResult*>( rBuf.contents );
		printf( "  Min-Max Heightfield Shadows: behindRidge=%.3f (%u steps), crest=%.3f (%u steps), "
				"sunlit=%.3f (%u steps)\n",
				res[0].visibility, res[0].steps, res[1].visibility, res[1].steps, res[2].visibility,
				res[2].steps );
		require( res[0].visibility < 0.05f, "Valley behind mountain ridge must be occluded" );
		require( res[1].visibility > 0.95f && res[2].visibility > 0.95f,
				 "Ridge crest and sunlit slope must be lit" );
		require( res[2].steps <= 24u,
				 "Hierarchical min-max shadow ray failed to accelerate across open valley" );

		// Standalone Terrain Clipmap GPU timing telemetry (SPD Pyramid, LOD, 6-Ring Verts, Stamp, ShadowMap).
		const uint32_t benchDim = 512u;
		id<MTLTexture> benchShadowMap =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, benchDim, benchDim, rwUsage, MTLStorageModePrivate );
		id<MTLTexture> benchDeformTex =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, benchDim, benchDim, rwUsage, MTLStorageModePrivate );
		id<MTLBuffer> benchLodBuf = [gpu newBufferWithLength:kClipmapTotalPatches * sizeof( ClipmapPatchLod )
													 options:MTLResourceStorageModePrivate];
		id<MTLBuffer> benchTessBuf = [gpu newBufferWithLength:kClipmapTotalPatches * 12u
													  options:MTLResourceStorageModePrivate];
		id<MTLBuffer> benchVertBuf =
			[gpu newBufferWithLength:kRingVertexCount * sizeof( ClipmapEvaluatedVertex )
							 options:MTLResourceStorageModePrivate];
		std::vector<DeformationStamp> benchStamps;
		benchStamps.reserve( 8u );
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			DeformationStamp st{};
			st.posDirCm = simd_float4{ camPosCm.x + float( i ) * 90.0f - 300.0f,
									   camPosCm.y + ( ( i & 1u ) ? 60.0f : -60.0f ), 1.0f, 0.2f };
			st.shapeCm = simd_float4{ 85.0f, 50.0f, 8.0f, 0.0f };
			st.wetnessMeta = simd_float4{ 0.85f, 0.90f, 0.0f, 0.0f };
			benchStamps.push_back( st );
		}
		const uint32_t benchStampCount = uint32_t( benchStamps.size() );
		auto timeGpu = [&]( auto&& recordFn ) -> double {
			std::vector<double> ms;
			ms.reserve( 12u );
			for ( uint32_t it = 0u; it < 16u; ++it ) {
				id<MTLCommandBuffer> tcb = [queue commandBuffer];
				id<MTLComputeCommandEncoder> tenc = [tcb computeCommandEncoder];
				recordFn( tenc );
				[tenc endEncoding];
				[tcb commit];
				[tcb waitUntilCompleted];
				require( tcb.status == MTLCommandBufferStatusCompleted, "Terrain GPU timing failed",
						 tcb.error );
				if ( it >= 4u )
					ms.push_back( ( tcb.GPUEndTime - tcb.GPUStartTime ) * 1000.0 );
			}
			std::sort( ms.begin(), ms.end() );
			return ms[ms.size() / 2u];
		};

		const double pyrMs =
			timeGpu( [&]( id<MTLComputeCommandEncoder> e ) { encodeMinMaxSpd( e, hfMipViews, spdBatches ); } );
		const double lodMs = timeGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoLod];
			[e setTexture:heightPyramid atIndex:0];
			[e setTexture:benchDeformTex atIndex:1];
			[e setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
			[e setBuffer:benchLodBuf offset:0 atIndex:1];
			[e setBuffer:benchTessBuf offset:0 atIndex:2];
			[e dispatchThreads:MTLSizeMake( kClipmapTotalPatches, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		} );
		const double vertsMs = timeGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoVerts];
			[e setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
			[e setBuffer:benchVertBuf offset:0 atIndex:2];
			[e setTexture:heightPyramid atIndex:0];
			[e setTexture:benchDeformTex atIndex:1];
			for ( uint32_t r = 0u; r < kClipmapRings; ++r ) {
				[e setBytes:&r length:sizeof( r ) atIndex:1];
				[e dispatchThreads:MTLSizeMake( kRingVertsPerSide, kRingVertsPerSide, 1 )
					threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
			}
		} );
		const double stampMs = timeGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoStamp];
			[e setTexture:benchDeformTex atIndex:0];
			[e setBytes:&frameParams length:sizeof( frameParams ) atIndex:0];
			[e setBytes:benchStamps.data() length:benchStamps.size() * sizeof( DeformationStamp ) atIndex:1];
			[e setBytes:&benchStampCount length:sizeof( benchStampCount ) atIndex:2];
			[e dispatchThreadgroups:MTLSizeMake( ( benchDim + 15u ) / 16u, ( benchDim + 15u ) / 16u, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		} );
		const double shadowMs = timeGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoShadowMap];
			[e setTexture:heightPyramid atIndex:0];
			[e setTexture:benchShadowMap atIndex:1];
			[e setBytes:&shadowP length:sizeof( shadowP ) atIndex:0];
			[e dispatchThreads:MTLSizeMake( benchDim, benchDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		} );
		printf( "  Terrain Clipmap GPU Timings on %s: spdPyramid512=%.3f ms, lod=%.3f ms, verts6Rings=%.3f ms, "
				"stamp512=%.3f ms, shadowMap512=%.3f ms (LOD+Shadow+Stamp=%.3f ms)\n",
				gpu.name.UTF8String, pyrMs, lodMs, vertsMs, stampMs, shadowMs, lodMs + shadowMs + stampMs );
	}

	// Verify live GPU unification parity: TerrainClipmap <-> authoritative 3-cascade NestedDeformationClipmap!
	{
		namespace ndef = engine::physics::deformation::multiscale;

		id<MTLLibrary> nestedLib =
			compileMetalPair( gpu, "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h",
							  "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.metal" );
		id<MTLComputePipelineState> psoNestedStamp =
			makeComputePipeline( gpu, nestedLib, @"nestedDeformStampKernel" );
		id<MTLComputePipelineState> psoNestedSample =
			makeComputePipeline( gpu, nestedLib, @"sampleNestedDeformationBatchKernel" );
		id<MTLComputePipelineState> psoSyncFromNested =
			makeComputePipeline( gpu, lib, @"clipmapSyncFromNestedDeformation" );
		id<MTLComputePipelineState> psoSurfaceBatch =
			makeComputePipeline( gpu, lib, @"clipmapEvaluateSurfaceBatch" );
		id<MTLComputePipelineState> psoSurfaceNestedBatch =
			makeComputePipeline( gpu, lib, @"clipmapEvaluateSurfaceNestedBatch" );

		const simd_float2 playerXY = { 120.0f, 80.0f };
		ndef::NestedDeformationClipmapConfig nestedCfg{};
		ndef::NestedDeformationClipmapSystem nestedSys( nestedCfg, ndef::NdefF2{ playerXY.x, playerXY.y } );

		// Guard check: flushing before binding must preserve queued stamps and return 0.
		{
			TerrainClipmapSystem unboundTerrain;
			unboundTerrain.queueFootprint( playerXY, { 1.0f, 0.0f }, 13.0f, 4.5f, 2.5f );
			require( unboundTerrain.nestedDeformation() == nullptr,
					 "Fresh TerrainClipmapSystem must start unbound" );
			require( unboundTerrain.flushFootprintsToNestedDeformation() == 0u &&
						 unboundTerrain.queuedStamps().size() == 1u,
					 "Unbound flushFootprintsToNestedDeformation must return 0 and preserve queued stamps" );
		}

		TerrainClipmapSystem unifiedTerrain;
		unifiedTerrain.config() = terrain.config();
		unifiedTerrain.config().deformEnabled = true;
		unifiedTerrain.bindNestedDeformation( &nestedSys );
		require( unifiedTerrain.nestedDeformation() == &nestedSys,
				 "bindNestedDeformation failed to store authoritative owner" );

		// Verify default Cascade 1 anchor sync aligns window extent to 3072 cm (512 * 6.0 cm).
		(void)unifiedTerrain.syncDeformationAnchorWithNested( playerXY, nestedSys );
		require( std::abs( unifiedTerrain.config().deformWindowExtentCm -
						   float( ndef::kNestedGridSize ) * nestedSys.pitchCm( 1u ) ) < 1e-3f,
				 "Default syncDeformationAnchorWithNested must align to Cascade 1 extent (3072 cm)" );

		// Align deformTex 1:1 with Cascade 0 (1.5 cm micro-tread, 768 cm window) for boot-sole parity.
		(void)unifiedTerrain.syncDeformationAnchorWithNested( playerXY, 0u );
		require( std::abs( unifiedTerrain.config().deformWindowExtentCm -
						   float( ndef::kNestedGridSize ) * nestedSys.pitchCm( 0u ) ) < 1e-3f,
				 "Cascade 0 syncDeformationAnchorWithNested must align to 768 cm window" );

		// Queue a 9x26 cm boot footprint in Cascade 0 and a mid-field impact stamp in Cascade 1,
		// then translate & flush both into NestedDeformationClipmap via TerrainClipmapSystem.
		const simd_float2 bootCenter = { 120.0f, 80.0f };
		const simd_float2 midCenter = { 720.0f, 80.0f };
		unifiedTerrain.queueFootprint( bootCenter, { 1.0f, 0.0f }, 13.0f, 4.5f, 2.5f, 0.85f, 0.90f, 0.0f );
		const uint32_t flushedBoot = unifiedTerrain.flushFootprintsToNestedDeformation(
			ndef::NestedSubstrateSoilMud, ndef::NestedShapeBootSole );
		require( flushedBoot == 1u && unifiedTerrain.queuedStamps().empty(),
				 "Boot footprint flush to NestedDeformationClipmap failed" );

		unifiedTerrain.queueFootprint( midCenter, { 1.0f, 0.0f }, 36.0f, 24.0f, 4.0f, 0.80f, 0.85f, 0.0f );
		const uint32_t flushedMid = unifiedTerrain.flushFootprintsToNestedDeformation(
			nestedSys, ndef::NestedSubstrateSoilMud, ndef::NestedShapeEllipse );
		require( flushedMid == 1u && unifiedTerrain.queuedStamps().empty(),
				 "Mid-field footprint flush to NestedDeformationClipmap failed" );
		const auto& nestedStamps = unifiedTerrain.pendingNestedStamps();
		require( nestedStamps.size() == 2u && nestedStamps[0].loadAndSuction.x > 100.0f &&
					 nestedStamps[0].rimAreaScale > 0.2f,
				 "Translated NestedDeformStamp calibration failed" );

		// Allocate authoritative 3-cascade textures (512x512 RGBA16Float each) and TerrainClipmap's deformTex.
		std::array<id<MTLTexture>, ndef::kNestedCascadeCount> stateTex{};
		std::array<id<MTLTexture>, ndef::kNestedCascadeCount> auxTex{};
		std::vector<uint64_t> zero512( size_t( ndef::kNestedGridSize ) * ndef::kNestedGridSize, 0ull );
		const MTLRegion reg512 = MTLRegionMake2D( 0, 0, ndef::kNestedGridSize, ndef::kNestedGridSize );
		for ( uint32_t c = 0u; c < ndef::kNestedCascadeCount; ++c ) {
			stateTex[c] = makeTex2D( gpu, MTLPixelFormatRGBA16Float, ndef::kNestedGridSize,
									 ndef::kNestedGridSize, rwUsage );
			auxTex[c] = makeTex2D( gpu, MTLPixelFormatRGBA16Float, ndef::kNestedGridSize, ndef::kNestedGridSize,
								   rwUsage );
			[stateTex[c] replaceRegion:reg512
						   mipmapLevel:0
							 withBytes:zero512.data()
						   bytesPerRow:ndef::kNestedGridSize * 8u];
			[auxTex[c] replaceRegion:reg512
						 mipmapLevel:0
						   withBytes:zero512.data()
						 bytesPerRow:ndef::kNestedGridSize * 8u];
		}
		id<MTLTexture> unifiedDeformTex =
			makeTex2D( gpu, MTLPixelFormatRGBA16Float, ndef::kNestedGridSize, ndef::kNestedGridSize, rwUsage );
		[unifiedDeformTex replaceRegion:reg512
							mipmapLevel:0
							  withBytes:zero512.data()
							bytesPerRow:ndef::kNestedGridSize * 8u];

		id<MTLBuffer> bufActiveMask = [gpu newBufferWithLength:ndef::kNestedActiveMaskWords * sizeof( uint32_t )
													   options:MTLResourceStorageModeShared];
		id<MTLBuffer> bufSyncMask = [gpu newBufferWithLength:ndef::kNestedActiveMaskWords * sizeof( uint32_t )
													 options:MTLResourceStorageModeShared];
		std::memset( bufActiveMask.contents, 0, ndef::kNestedActiveMaskWords * sizeof( uint32_t ) );
		std::memset( bufSyncMask.contents, 0, ndef::kNestedActiveMaskWords * sizeof( uint32_t ) );
		id<MTLBuffer> bufNestedStamps =
			[gpu newBufferWithBytes:nestedStamps.data()
							 length:nestedStamps.size() * sizeof( ndef::NestedDeformStamp )
							options:MTLResourceStorageModeShared];

		// Dispatch authoritative nestedDeformStampKernel across all 3 cascades on Apple Silicon GPU.
		{
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoNestedStamp];
			[enc setBuffer:bufNestedStamps offset:0 atIndex:1];
			[enc setBuffer:bufActiveMask offset:0 atIndex:2];
			[enc setBuffer:bufSyncMask offset:0 atIndex:3];
			for ( uint32_t c = 0u; c < ndef::kNestedCascadeCount; ++c ) {
				const ndef::NestedCascadeParams cp =
					nestedSys.makeCascadeParams( c, uint32_t( nestedStamps.size() ) );
				[enc setTexture:stateTex[c] atIndex:0];
				[enc setTexture:auxTex[c] atIndex:1];
				[enc setBytes:&cp length:sizeof( cp ) atIndex:0];
				[enc dispatchThreadgroups:MTLSizeMake( ndef::kNestedTilesPerAxis, ndef::kNestedTilesPerAxis, 1 )
					threadsPerThreadgroup:MTLSizeMake( ndef::kNestedTileSize, ndef::kNestedTileSize, 1 )];
			}
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted,
					 "Unified nestedDeformStampKernel dispatch failed", cb.error );
		}

		const ndef::NestedClipmapLookupUniforms nestedLookup = nestedSys.makeLookupUniforms();

		auto runParityCheck = [&]( const ClipmapFrameParams& frameP, const std::vector<simd_float2>& probes,
								   std::vector<ndef::NestedDeformSample>& outNested,
								   std::vector<ClipmapEvaluatedVertex>& outSynced,
								   std::vector<ClipmapEvaluatedVertex>& outDirect ) {
			const uint32_t qCount = uint32_t( probes.size() );
			id<MTLBuffer> bufPts = [gpu newBufferWithBytes:probes.data()
													length:probes.size() * sizeof( simd_float2 )
												   options:MTLResourceStorageModeShared];
			id<MTLBuffer> bufNestedOut =
				[gpu newBufferWithLength:probes.size() * sizeof( ndef::NestedDeformSample )
								 options:MTLResourceStorageModeShared];
			id<MTLBuffer> bufSyncedOut =
				[gpu newBufferWithLength:probes.size() * sizeof( ClipmapEvaluatedVertex )
								 options:MTLResourceStorageModeShared];
			id<MTLBuffer> bufDirectOut =
				[gpu newBufferWithLength:probes.size() * sizeof( ClipmapEvaluatedVertex )
								 options:MTLResourceStorageModeShared];

			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

			// 1. Project authoritative 3-cascade NestedDeformationClipmap -> TerrainClipmap deformTex.
			[enc setComputePipelineState:psoSyncFromNested];
			[enc setTexture:unifiedDeformTex atIndex:0];
			[enc setTexture:stateTex[0] atIndex:1];
			[enc setTexture:auxTex[0] atIndex:2];
			[enc setTexture:stateTex[1] atIndex:3];
			[enc setTexture:auxTex[1] atIndex:4];
			[enc setTexture:stateTex[2] atIndex:5];
			[enc setTexture:auxTex[2] atIndex:6];
			[enc setBytes:&frameP length:sizeof( frameP ) atIndex:0];
			[enc setBytes:&nestedLookup length:sizeof( nestedLookup ) atIndex:1];
			[enc dispatchThreads:MTLSizeMake( ndef::kNestedGridSize, ndef::kNestedGridSize, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

			// 2. Sample independent oracle: sampleNestedDeformationBatchKernel.
			[enc setComputePipelineState:psoNestedSample];
			[enc setTexture:stateTex[0] atIndex:0];
			[enc setTexture:auxTex[0] atIndex:1];
			[enc setTexture:stateTex[1] atIndex:2];
			[enc setTexture:auxTex[1] atIndex:3];
			[enc setTexture:stateTex[2] atIndex:4];
			[enc setTexture:auxTex[2] atIndex:5];
			[enc setBytes:&nestedLookup length:sizeof( nestedLookup ) atIndex:0];
			[enc setBuffer:bufPts offset:0 atIndex:1];
			[enc setBuffer:bufNestedOut offset:0 atIndex:2];
			[enc setBytes:&qCount length:sizeof( qCount ) atIndex:3];
			[enc dispatchThreads:MTLSizeMake( qCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::min( 32u, qCount ), 1, 1 )];

			// 3. Evaluate TerrainClipmap surface via synced deformTex (clipmapEvalSurface).
			[enc setComputePipelineState:psoSurfaceBatch];
			[enc setBytes:&frameP length:sizeof( frameP ) atIndex:0];
			[enc setBuffer:bufPts offset:0 atIndex:1];
			[enc setBuffer:bufSyncedOut offset:0 atIndex:2];
			[enc setBytes:&qCount length:sizeof( qCount ) atIndex:3];
			[enc setTexture:heightPyramid atIndex:0];
			[enc setTexture:unifiedDeformTex atIndex:1];
			[enc dispatchThreads:MTLSizeMake( qCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::min( 32u, qCount ), 1, 1 )];

			// 4. Evaluate TerrainClipmap surface via direct zero-copy 3-cascade (clipmapEvalSurfaceNested).
			[enc setComputePipelineState:psoSurfaceNestedBatch];
			[enc setBytes:&frameP length:sizeof( frameP ) atIndex:0];
			[enc setBytes:&nestedLookup length:sizeof( nestedLookup ) atIndex:1];
			[enc setBuffer:bufPts offset:0 atIndex:2];
			[enc setBuffer:bufDirectOut offset:0 atIndex:3];
			[enc setBytes:&qCount length:sizeof( qCount ) atIndex:4];
			[enc setTexture:heightPyramid atIndex:0];
			[enc setTexture:stateTex[0] atIndex:1];
			[enc setTexture:auxTex[0] atIndex:2];
			[enc setTexture:stateTex[1] atIndex:3];
			[enc setTexture:auxTex[1] atIndex:4];
			[enc setTexture:stateTex[2] atIndex:5];
			[enc setTexture:auxTex[2] atIndex:6];
			[enc dispatchThreads:MTLSizeMake( qCount, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::min( 32u, qCount ), 1, 1 )];

			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted,
					 "TerrainClipmap <-> NestedDeformationClipmap parity pass failed", cb.error );

			outNested.resize( qCount );
			outSynced.resize( qCount );
			outDirect.resize( qCount );
			std::memcpy( outNested.data(), bufNestedOut.contents, qCount * sizeof( ndef::NestedDeformSample ) );
			std::memcpy( outSynced.data(), bufSyncedOut.contents, qCount * sizeof( ClipmapEvaluatedVertex ) );
			std::memcpy( outDirect.data(), bufDirectOut.contents, qCount * sizeof( ClipmapEvaluatedVertex ) );
		};

		// Cascade 0 (1.5 cm micro-tread) parity: boot arch, forefoot ball, raised berm, untouched near & far.
		const ClipmapFrameParams frameC0 = unifiedTerrain.makeFrameParams( vp, camPosCm, 10.0f );
		const std::vector<simd_float2> c0Probes = {
			bootCenter,													 // [0] Boot arch center
			simd_float2{ bootCenter.x + 6.24f, bootCenter.y },			 // [1] Forefoot ball strike pad
			simd_float2{ bootCenter.x + 6.24f, bootCenter.y + 5.75f },	 // [2] Mass-conserving perimeter rim
			simd_float2{ bootCenter.x + 250.0f, bootCenter.y + 200.0f }, // [3] Untouched ground inside window
			simd_float2{ bootCenter.x + 20000.0f, bootCenter.y + 20000.0f }, // [4] Untouched far coordinate
		};
		std::vector<ndef::NestedDeformSample> c0Nested;
		std::vector<ClipmapEvaluatedVertex> c0Synced;
		std::vector<ClipmapEvaluatedVertex> c0Direct;
		runParityCheck( frameC0, c0Probes, c0Nested, c0Synced, c0Direct );

		float maxSyncErrCm = 0.0f;
		float maxDirectErrCm = 0.0f;
		for ( size_t i = 0u; i < c0Probes.size(); ++i ) {
			const float nestedCm = c0Nested[i].netDisplacementMm * kDeformMmToCm;
			const float syncedCm = c0Synced[i].surfaceWetness.x;
			const float directCm = c0Direct[i].surfaceWetness.x;
			const float expectedWet = clipmapWaterMmToWetness01( c0Nested[i].squeezedWaterMm );
			maxSyncErrCm = std::max( maxSyncErrCm, std::abs( syncedCm - nestedCm ) );
			maxDirectErrCm = std::max( maxDirectErrCm, std::abs( directCm - nestedCm ) );
			require( std::abs( syncedCm - nestedCm ) < 0.05f,
					 "Synced deformTex height diverged from authoritative NestedDeformationClipmap" );
			require( std::abs( directCm - nestedCm ) < 1e-4f,
					 "Zero-copy clipmapEvalSurfaceNested diverged from NestedDeformationClipmap" );
			require( std::abs( c0Synced[i].surfaceWetness.z - c0Nested[i].compaction01 ) < 0.02f &&
						 std::abs( c0Direct[i].surfaceWetness.z - c0Nested[i].compaction01 ) < 1e-4f,
					 "Compaction parity mismatch between TerrainClipmap and NestedDeformationClipmap" );
			require( std::abs( c0Synced[i].surfaceWetness.y - expectedWet ) < 0.02f &&
						 std::abs( c0Direct[i].surfaceWetness.y - expectedWet ) < 1e-4f,
					 "Wetness parity mismatch between TerrainClipmap and NestedDeformationClipmap" );
		}

		// Behavioral checks on boot depression, anatomical arch relief, mass-conserving rim, and untouched
		// zones.
		require( c0Synced[0].surfaceWetness.x < -0.5f && c0Direct[0].surfaceWetness.x < -0.5f,
				 "Unified boot footprint center must depress terrain (< 0)" );
		require( c0Synced[1].surfaceWetness.x < c0Synced[0].surfaceWetness.x,
				 "Unified 1.5 cm boot sole must resolve forefoot deeper than arch bridge" );
		require( c0Synced[0].surfaceWetness.z > 0.05f && c0Synced[0].surfaceWetness.y > 0.02f,
				 "Unified boot footprint center must carry positive compaction and wetness" );
		require( c0Synced[2].surfaceWetness.x > 0.25f && c0Direct[2].surfaceWetness.x > 0.25f,
				 "Unified boot perimeter must raise mass-conserving rim berm (> 0)" );
		require( std::abs( c0Synced[3].surfaceWetness.x ) < 1e-5f &&
					 std::abs( c0Direct[3].surfaceWetness.x ) < 1e-5f && c0Synced[3].surfaceWetness.y == 0.0f &&
					 c0Synced[3].surfaceWetness.z == 0.0f,
				 "Untouched ground inside deformation window must stay 0.0" );
		require( std::abs( c0Synced[4].surfaceWetness.x ) < 1e-5f &&
					 std::abs( c0Direct[4].surfaceWetness.x ) < 1e-5f && c0Synced[4].surfaceWetness.y == 0.0f &&
					 c0Synced[4].surfaceWetness.z == 0.0f,
				 "Untouched far coordinates outside all cascades must stay 0.0" );

		// Verify strict RGBA16Float sign separation in synced deformTex (R <= 0 depressCm, G >= 0 rimCm).
		{
			const auto syncedPx = readRgba16F2D( unifiedDeformTex );
			float minR = 0.0f, maxR = -1e6f, minG = 1e6f, maxG = 0.0f;
			for ( const auto& px : syncedPx ) {
				minR = std::min( minR, px.x );
				maxR = std::max( maxR, px.x );
				minG = std::min( minG, px.y );
				maxG = std::max( maxG, px.y );
			}
			require( minR < -1.0f && maxR <= 1e-5f && minG >= -1e-5f && maxG > 0.3f,
					 "Synced deformTex violated R<=0 depression / G>=0 rim channel invariants" );
		}

		// Cascade 1 (6.0 cm mid-field, 30.72 m window) parity check for stamp outside Cascade 0.
		(void)unifiedTerrain.syncDeformationAnchorWithNested( playerXY, 1u );
		const ClipmapFrameParams frameC1 = unifiedTerrain.makeFrameParams( vp, camPosCm, 10.0f );
		const std::vector<simd_float2> c1Probes = {
			midCenter,														// [0] Mid-field center (C1)
			simd_float2{ midCenter.x, midCenter.y + 33.0f },				// [1] Mid-field rim peak (C1)
			simd_float2{ bootCenter.x + 20000.0f, bootCenter.y + 20000.0f } // [2] Far untouched
		};
		std::vector<ndef::NestedDeformSample> c1Nested;
		std::vector<ClipmapEvaluatedVertex> c1Synced;
		std::vector<ClipmapEvaluatedVertex> c1Direct;
		runParityCheck( frameC1, c1Probes, c1Nested, c1Synced, c1Direct );

		require( c1Nested[0].cascadeIndex == 1u && c1Synced[0].surfaceWetness.x < -2.0f &&
					 c1Synced[1].surfaceWetness.x > 0.4f && std::abs( c1Synced[2].surfaceWetness.x ) < 1e-5f,
				 "Cascade 1 mid-field deformation sync failed" );
		for ( size_t i = 0u; i < c1Probes.size(); ++i ) {
			const float nestedCm = c1Nested[i].netDisplacementMm * kDeformMmToCm;
			maxSyncErrCm = std::max( maxSyncErrCm, std::abs( c1Synced[i].surfaceWetness.x - nestedCm ) );
			maxDirectErrCm = std::max( maxDirectErrCm, std::abs( c1Direct[i].surfaceWetness.x - nestedCm ) );
			require( std::abs( c1Synced[i].surfaceWetness.x - nestedCm ) < 0.05f &&
						 std::abs( c1Direct[i].surfaceWetness.x - nestedCm ) < 1e-4f,
					 "Cascade 1 parity mismatch between TerrainClipmap and NestedDeformationClipmap" );
		}

		// Verify deformEnabled=false cleanly disables both synced and direct zero-copy paths.
		unifiedTerrain.config().deformEnabled = false;
		const ClipmapFrameParams frameOff = unifiedTerrain.makeFrameParams( vp, camPosCm, 10.0f );
		std::vector<ndef::NestedDeformSample> offNested;
		std::vector<ClipmapEvaluatedVertex> offSynced;
		std::vector<ClipmapEvaluatedVertex> offDirect;
		runParityCheck( frameOff, { c0Probes[1] }, offNested, offSynced, offDirect );
		require( std::abs( offSynced[0].surfaceWetness.x ) < 1e-5f &&
					 std::abs( offDirect[0].surfaceWetness.x ) < 1e-5f,
				 "deformEnabled=false must suppress deformation on both synced and zero-copy paths" );

		unifiedTerrain.clearPendingNestedStamps();
		require( unifiedTerrain.pendingNestedStamps().empty(), "clearPendingNestedStamps failed" );

		printf( "  TerrainClipmap <-> NestedDeformationClipmap GPU Parity: bootCenter=%.2f cm "
				"(forefoot=%.2f cm, rim=+%.2f cm, wet=%.2f, comp=%.2f), midC1=%.2f cm (rim=+%.2f cm), "
				"maxSyncErr=%.5f cm, maxDirectErr=%.6f cm\n",
				c0Synced[0].surfaceWetness.x, c0Synced[1].surfaceWetness.x, c0Synced[2].surfaceWetness.x,
				c0Synced[0].surfaceWetness.y, c0Synced[0].surfaceWetness.z, c1Synced[0].surfaceWetness.x,
				c1Synced[1].surfaceWetness.x, maxSyncErrCm, maxDirectErrCm );
	}
}

// ============================================================================
// Suite 3: Sparse 3D Voxel Cache + 4-Key-Time GI + Glossy Cone + Hillaire LUTs
// ============================================================================

void runVoxelIrradianceAndAtmoSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	printf( "[Wave7] Running Cascaded Voxel GI & Hillaire 2020 Atmosphere Suite...\n" );

	id<MTLLibrary> lib =
		compileMetalPair( gpu, "Engine/World/GI/VoxelIrradiance.h", "Engine/World/GI/VoxelIrradiance.metal" );
	id<MTLComputePipelineState> psoTrans = makeComputePipeline( gpu, lib, @"buildTransmittanceLUT" );
	id<MTLComputePipelineState> psoMs = makeComputePipeline( gpu, lib, @"buildMultiScatterLUT" );
	id<MTLComputePipelineState> psoSky = makeComputePipeline( gpu, lib, @"buildSkyViewLUT" );
	id<MTLComputePipelineState> psoAerial = makeComputePipeline( gpu, lib, @"buildAerialPerspectiveLUT" );
	id<MTLComputePipelineState> psoSummaries = makeComputePipeline( gpu, lib, @"voxelRebuildBrickSummaries" );
	id<MTLComputePipelineState> psoRelight = makeComputePipeline( gpu, lib, @"relightVoxelIrradiance" );
	id<MTLComputePipelineState> psoSample = makeComputePipeline( gpu, lib, @"evaluateIrradianceToDBatch" );

	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

	// 1. Precompute Hillaire 2020 Rayleigh/Mie/Ozone LUTs across all 4 key times!
	id<MTLTexture> transLut =
		makeTex2D( gpu, MTLPixelFormatRGBA16Float, kAtmoTransmittanceW, kAtmoTransmittanceH, rwUsage );
	id<MTLTexture> msLut =
		makeTex2D( gpu, MTLPixelFormatRGBA16Float, kAtmoMultiScatterDim, kAtmoMultiScatterDim, rwUsage );
	std::array<id<MTLTexture>, kIrradianceKeyTimes> skyLuts{};
	for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k )
		skyLuts[k] = makeTex2D( gpu, MTLPixelFormatRGBA16Float, kAtmoSkyViewW, kAtmoSkyViewH, rwUsage );
	id<MTLTexture> aerialLut =
		makeTex3D( gpu, MTLPixelFormatRGBA16Float, kAtmoAerialDim, kAtmoAerialDim, kAtmoAerialDim, rwUsage );

	const simd_float4x4 atmoVp =
		makeReversedZViewProj( simd_float3{ 0.0f, 0.0f, 200.0f }, simd_float3{ 10000.0f, 0.0f, 1500.0f },
							   1.047f, 16.0f / 9.0f, 10.0f );
	const simd_float4x4 atmoInvVp = simd_inverse( atmoVp );

	const std::array<KeyTimeLightingPreset, kIrradianceKeyTimes> presets = {
		defaultKeyTimePreset( kKeyTimeDawn ), defaultKeyTimePreset( kKeyTimeNoon ),
		defaultKeyTimePreset( kKeyTimeDusk ), defaultKeyTimePreset( kKeyTimeNight ) };

	{
		const AtmosphereLutParams noonAtmo = makeAtmosphereLutParams(
			presets[kKeyTimeNoon], simd_float3{ 0.0f, 0.0f, 0.05f }, atmoInvVp, 1.0f, 32.0f );

		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

		[enc setComputePipelineState:psoTrans];
		[enc setTexture:transLut atIndex:0];
		[enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kAtmoTransmittanceW, kAtmoTransmittanceH, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		[enc setComputePipelineState:psoMs];
		[enc setTexture:transLut atIndex:0];
		[enc setTexture:msLut atIndex:1];
		[enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( kAtmoMultiScatterDim, kAtmoMultiScatterDim, 1 )
			threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
			const AtmosphereLutParams kp =
				makeAtmosphereLutParams( presets[k], simd_float3{ 0.0f, 0.0f, 0.05f }, atmoInvVp, 1.0f, 32.0f );
			[enc setComputePipelineState:psoSky];
			[enc setTexture:transLut atIndex:0];
			[enc setTexture:msLut atIndex:1];
			[enc setTexture:skyLuts[k] atIndex:2];
			[enc setBytes:&kp length:sizeof( kp ) atIndex:0];
			[enc dispatchThreads:MTLSizeMake( kAtmoSkyViewW, kAtmoSkyViewH, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
		}

		[enc setComputePipelineState:psoAerial];
		[enc setTexture:transLut atIndex:0];
		[enc setTexture:msLut atIndex:1];
		[enc setTexture:aerialLut atIndex:2];
		[enc setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( kAtmoAerialDim, kAtmoAerialDim, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "Atmosphere LUT build failed", cb.error );
	}

	// Verify physical Rayleigh blue zenith at Noon vs sunset horizon reddening at Dusk!
	{
		const auto skyNoon = readRgba16F2D( skyLuts[kKeyTimeNoon] );
		const auto skyDusk = readRgba16F2D( skyLuts[kKeyTimeDusk] );

		// Zenith is at top row (v -> 1.0 -> elev = +90 deg).
		const simd_float3 noonZenith =
			skyNoon[( kAtmoSkyViewH - 2u ) * kAtmoSkyViewW + ( kAtmoSkyViewW / 2u )].xyz;
		// Dusk sun azimuth is near -X (phi ~ +pi -> u -> 1.0), ~3.5 deg above horizon (v ~ 0.60).
		const uint32_t duskRow = uint32_t( 0.60f * float( kAtmoSkyViewH ) );
		const simd_float3 duskHorizon = skyDusk[duskRow * kAtmoSkyViewW + ( kAtmoSkyViewW - 1u )].xyz;

		const float noonRB = noonZenith.x / std::max( noonZenith.z, 1e-5f );
		const float duskRB = duskHorizon.x / std::max( duskHorizon.z, 1e-5f );
		printf( "  Hillaire 2020 LUTs: NoonZenith=(%.3f,%.3f,%.3f) [B/R=%.2f], DuskHorizon=(%.3f,%.3f,%.3f) "
				"[R/B=%.2f]\n",
				noonZenith.x, noonZenith.y, noonZenith.z, noonZenith.z / std::max( noonZenith.x, 1e-5f ),
				duskHorizon.x, duskHorizon.y, duskHorizon.z, duskRB );
		require( noonZenith.z > noonZenith.x * 1.6f, "Noon zenith must be Rayleigh blue (B >> R)" );
		require( duskHorizon.x > duskHorizon.z * 1.4f && duskRB > noonRB * 3.0f,
				 "Sunset horizon must exhibit physical Rayleigh/Mie reddening (R > B)" );

		// Verify Aerial Perspective froxel transmittance decreases monotonically with depth slice.
		std::vector<uint16_t> froxels( kAtmoAerialDim * kAtmoAerialDim * kAtmoAerialDim * 4u );
		[aerialLut getBytes:froxels.data()
				bytesPerRow:kAtmoAerialDim * 8u
			  bytesPerImage:kAtmoAerialDim * kAtmoAerialDim * 8u
				 fromRegion:MTLRegionMake3D( 0, 0, 0, kAtmoAerialDim, kAtmoAerialDim, kAtmoAerialDim )
				mipmapLevel:0
					  slice:0];
		const uint32_t cx = kAtmoAerialDim / 2u, cy = kAtmoAerialDim / 2u;
		auto froxelAt = [&]( uint32_t z ) -> simd_float4 {
			const size_t idx = ( ( size_t( z ) * kAtmoAerialDim + cy ) * kAtmoAerialDim + cx ) * 4u;
			return simd_float4{ halfToFloat( froxels[idx + 0] ), halfToFloat( froxels[idx + 1] ),
								halfToFloat( froxels[idx + 2] ), halfToFloat( froxels[idx + 3] ) };
		};
		const simd_float4 fNear = froxelAt( 0u );
		const simd_float4 fFar = froxelAt( kAtmoAerialDim - 1u );
		printf( "  Aerial Perspective Froxels: nearT=%.4f -> farT=%.4f, nearL=%.4f -> farL=%.4f\n", fNear.w,
				fFar.w, lumaRgb( fNear.xyz ), lumaRgb( fFar.xyz ) );
		require( fFar.w < fNear.w && lumaRgb( fFar.xyz ) > lumaRgb( fNear.xyz ),
				 "Aerial perspective LUT failed monotonic extinction/in-scatter check" );
	}

	// 2. Build Cascaded Sparse 3D World Voxel Cache (Courtyard with Red Brick Wall + Green Canopy + Alcove).
	VoxelCache cache;
	VoxelCascadeConfig c0{};
	c0.originCm = { -800.0f, -800.0f, -100.0f };
	c0.voxelSizeCm = 50.0f;
	c0.brickDims = { 4u, 4u, 2u }; // 32x32x16 voxels = 16m x 16m x 8m

	VoxelCascadeConfig c1{};
	c1.originCm = { -3200.0f, -3200.0f, -400.0f };
	c1.voxelSizeCm = 200.0f;
	c1.brickDims = { 4u, 4u, 2u }; // 64m x 64m x 32m city cascade
	cache.configure( c0, c1, 512u );

	// Neutral white diffuse courtyard floor.
	cache.voxelizeBox( { -750.0f, -750.0f, -50.0f }, { 750.0f, 750.0f, 0.0f }, { 0.84f, 0.84f, 0.84f },
					   { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, kVoxelFlagTerrain, { 0.0f, 0.0f, 1.0f } );
	// Tall sunlit Red Brick Wall at x in [250, 400] facing -X into courtyard!
	cache.voxelizeBox( { 250.0f, -500.0f, 0.0f }, { 400.0f, 500.0f, 550.0f }, { 0.90f, 0.06f, 0.05f },
					   { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, kVoxelFlagNone, { -1.0f, 0.0f, 0.0f } );
	// Translucent Green Foliage Canopy suspended over (-300, -350, 360), spanning z in [200, 520]!
	cache.voxelizeFoliageCanopy( { -300.0f, -350.0f, 360.0f }, 160.0f, { 0.14f, 0.56f, 0.12f },
								 { 0.12f, 0.88f, 0.10f }, 0.72f, 0.90f );
	// Sheltered stone alcove roof + back wall over x in [-700, -400], y in [250, 650] for
	// skyVisibility/bentNormal test.
	cache.voxelizeBox( { -700.0f, 250.0f, 250.0f }, { -350.0f, 650.0f, 350.0f }, { 0.45f, 0.45f, 0.46f },
					   { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, kVoxelFlagNone, { 0.0f, 0.0f, -1.0f } );
	cache.voxelizeBox( { -700.0f, 250.0f, 0.0f }, { -600.0f, 650.0f, 300.0f }, { 0.45f, 0.45f, 0.46f },
					   { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f, kVoxelFlagNone, { 1.0f, 0.0f, 0.0f } );
	// Also test conservative triangle voxelization on an angled cornice!
	cache.voxelizeTriangle( { 250.0f, -200.0f, 550.0f }, { 250.0f, 200.0f, 550.0f }, { 200.0f, 0.0f, 600.0f },
							{ 0.85f, 0.10f, 0.08f } );

	const float sparsity = cache.sparsityRatio();
	printf( "  Sparse Cascaded VoxelCache: C0=%u/%u bricks, C1=%u/%u bricks, sparsity=%.1f%%\n",
			cache.allocatedBrickCount( 0u ), cache.totalBrickSlotCount( 0u ), cache.allocatedBrickCount( 1u ),
			cache.totalBrickSlotCount( 1u ), sparsity * 100.0f );
	require( sparsity > 0.35f && cache.allocatedBrickCount( 0u ) > 0u && cache.allocatedBrickCount( 1u ) > 0u,
			 "Cascaded sparse voxel cache failed sparse brick allocation check" );

	const auto& bTable = cache.brickTable();
	const auto& vPool = cache.voxelPool();
	const uint32_t totalBricks = uint32_t( vPool.size() / kVoxelBrickVolume );
	id<MTLBuffer> brickTableBuf = [gpu newBufferWithBytes:bTable.data()
												   length:bTable.size() * sizeof( uint32_t )
												  options:MTLResourceStorageModeShared];
	id<MTLBuffer> voxelPoolBuf = [gpu newBufferWithBytes:vPool.data()
												  length:vPool.size() * sizeof( VoxelCell )
												 options:MTLResourceStorageModeShared];
	id<MTLBuffer> summaryBuf = [gpu newBufferWithLength:totalBricks * sizeof( VoxelBrickSummary )
												options:MTLResourceStorageModeShared];

	// Rebuild GPU brick summaries (32-lane SIMD-group per brick) for DDA occupancy & glossy cone tracing!
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoSummaries];
		[enc setBytes:&totalBricks length:sizeof( totalBricks ) atIndex:0];
		[enc setBuffer:voxelPoolBuf offset:0 atIndex:1];
		[enc setBuffer:summaryBuf offset:0 atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( totalBricks + 3u ) / 4u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "voxelRebuildBrickSummaries failed", cb.error );
	}

	// 3. Relight 4 Key Times (Dawn, Noon, Dusk, Night) with 2 multi-bounce passes each!
	const simd_uint3 probeDims = { 16u, 16u, 8u };
	const simd_float3 probeOriginCm = { -800.0f, -800.0f, 0.0f };
	const float probePitchCm = 100.0f;

	struct KeyVolumeSet {
		id<MTLTexture> sh0, shX, shY, shZ;
	};
	std::array<KeyVolumeSet, kIrradianceKeyTimes> keyVols{};
	KeyVolumeSet bounceScratch{};
	auto allocVolSet = [&]() -> KeyVolumeSet {
		return { makeTex3D( gpu, MTLPixelFormatRGBA16Float, probeDims.x, probeDims.y, probeDims.z, rwUsage ),
				 makeTex3D( gpu, MTLPixelFormatRGBA16Float, probeDims.x, probeDims.y, probeDims.z, rwUsage ),
				 makeTex3D( gpu, MTLPixelFormatRGBA16Float, probeDims.x, probeDims.y, probeDims.z, rwUsage ),
				 makeTex3D( gpu, MTLPixelFormatRGBA16Float, probeDims.x, probeDims.y, probeDims.z, rwUsage ) };
	};
	for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k )
		keyVols[k] = allocVolSet();
	bounceScratch = allocVolSet();

	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoRelight];
		[enc setBuffer:brickTableBuf offset:0 atIndex:1];
		[enc setBuffer:voxelPoolBuf offset:0 atIndex:2];
		[enc setBuffer:summaryBuf offset:0 atIndex:3];

		for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
			// Bounce 0 -> bounceScratch
			const VoxelRelightParams rp0 =
				makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 0u, true );
			[enc setTexture:skyLuts[k] atIndex:0];
			[enc setTexture:keyVols[k].sh0 atIndex:1];
			[enc setTexture:keyVols[k].shX atIndex:2];
			[enc setTexture:keyVols[k].shY atIndex:3];
			[enc setTexture:keyVols[k].shZ atIndex:4];
			[enc setTexture:bounceScratch.sh0 atIndex:5];
			[enc setTexture:bounceScratch.shX atIndex:6];
			[enc setTexture:bounceScratch.shY atIndex:7];
			[enc setTexture:bounceScratch.shZ atIndex:8];
			[enc setBytes:&rp0 length:sizeof( rp0 ) atIndex:0];
			[enc dispatchThreads:MTLSizeMake( probeDims.x, probeDims.y, probeDims.z )
				threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

			// Bounce 1 (multi-bounce feedback reading bounceScratch) -> keyVols[k]
			const VoxelRelightParams rp1 =
				makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 1u, true );
			[enc setTexture:skyLuts[k] atIndex:0];
			[enc setTexture:bounceScratch.sh0 atIndex:1];
			[enc setTexture:bounceScratch.shX atIndex:2];
			[enc setTexture:bounceScratch.shY atIndex:3];
			[enc setTexture:bounceScratch.shZ atIndex:4];
			[enc setTexture:keyVols[k].sh0 atIndex:5];
			[enc setTexture:keyVols[k].shX atIndex:6];
			[enc setTexture:keyVols[k].shY atIndex:7];
			[enc setTexture:keyVols[k].shZ atIndex:8];
			[enc setBytes:&rp1 length:sizeof( rp1 ) atIndex:0];
			[enc dispatchThreads:MTLSizeMake( probeDims.x, probeDims.y, probeDims.z )
				threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "relightVoxelIrradiance failed", cb.error );
	}

	auto runIrradianceQueries = [&]( const std::vector<IrradianceQuery>& queries,
									 const DynamicWeatherGiState& weather, float defaultHour,
									 id<MTLTexture> activeSkyLut ) -> std::vector<IrradianceSampleOut> {
		const uint32_t qCount = uint32_t( queries.size() );
		const IrradianceSampleParams sp =
			makeIrradianceSampleParams( cache, probeOriginCm, probePitchCm, probeDims, defaultHour, weather );
		id<MTLBuffer> qBuf = [gpu newBufferWithBytes:queries.data()
											  length:qCount * sizeof( IrradianceQuery )
											 options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:qCount * sizeof( IrradianceSampleOut )
												options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoSample];
		for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
			[enc setTexture:keyVols[k].sh0 atIndex:k * 4u + 0u];
			[enc setTexture:keyVols[k].shX atIndex:k * 4u + 1u];
			[enc setTexture:keyVols[k].shY atIndex:k * 4u + 2u];
			[enc setTexture:keyVols[k].shZ atIndex:k * 4u + 3u];
		}
		[enc setTexture:activeSkyLut atIndex:16];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc setBuffer:qBuf offset:0 atIndex:1];
		[enc setBuffer:outBuf offset:0 atIndex:2];
		[enc setBytes:&qCount length:sizeof( qCount ) atIndex:3];
		[enc setBuffer:brickTableBuf offset:0 atIndex:4];
		[enc setBuffer:voxelPoolBuf offset:0 atIndex:5];
		[enc setBuffer:summaryBuf offset:0 atIndex:6];
		[enc dispatchThreads:MTLSizeMake( qCount, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( std::min( 32u, qCount ), 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "evaluateIrradianceToDBatch failed", cb.error );

		std::vector<IrradianceSampleOut> out( qCount );
		std::memcpy( out.data(), outBuf.contents, qCount * sizeof( IrradianceSampleOut ) );
		return out;
	};

	// 4. Verify real color-bleed (Red Brick Wall + Green Canopy), SkyVisibility, & Glossy Voxel Cone Fallback!
	{
		std::vector<IrradianceQuery> probes = {
			// [0] White surface at (100, 0, 150) facing +X toward sunlit Red Brick Wall at Noon
			{ { 100.0f, 0.0f, 150.0f, 12.0f }, { 1.0f, 0.0f, 0.0f, 0.15f }, { -1.0f, 0.0f, 0.0f, 1.0f } },
			// [1] White floor beneath Green Translucent Foliage Canopy facing +Z at Noon
			{ { -300.0f, -350.0f, 75.0f, 12.0f }, { 0.0f, 0.0f, 1.0f, 0.50f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
			// [2] Open courtyard center facing +Z at Noon
			{ { -100.0f, 100.0f, 120.0f, 12.0f }, { 0.0f, 0.0f, 1.0f, 0.50f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
			// [3] Sheltered alcove beneath roof at (-520, 450, 120) facing +Z at Noon
			{ { -520.0f, 450.0f, 120.0f, 12.0f }, { 0.0f, 0.0f, 1.0f, 0.50f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
			// [4] Glossy puddle at (50, 0, 120) reflecting upward-right (+0.707, 0, +0.707) into Red Wall!
			{ { 50.0f, 0.0f, 120.0f, 12.0f },
			  { 0.0f, 0.0f, 1.0f, 0.12f },
			  { -0.70710678f, 0.0f, 0.70710678f, 1.0f } } };

		DynamicWeatherGiState clearWeather{};
		const auto res = runIrradianceQueries( probes, clearWeather, 12.0f, skyLuts[kKeyTimeNoon] );

		const simd_float3 redBleed = res[0].diffuseIrradVis.xyz;
		const simd_float3 greenCanopy = res[1].diffuseIrradVis.xyz;
		const float openVis = res[2].diffuseIrradVis.w;
		const float alcoveVis = res[3].diffuseIrradVis.w;
		const simd_float4 glossyRefl = res[4].glossyRadianceAlpha;

		printf( "  Red Wall Color-Bleed: RGB=(%.3f, %.3f, %.3f) [R/B=%.2fx]\n", redBleed.x, redBleed.y,
				redBleed.z, redBleed.x / std::max( redBleed.z, 1e-5f ) );
		printf( "  Green Canopy Transmission: RGB=(%.3f, %.3f, %.3f) [G/R=%.2fx]\n", greenCanopy.x,
				greenCanopy.y, greenCanopy.z, greenCanopy.y / std::max( greenCanopy.x, 1e-5f ) );
		printf( "  Directional SkyVisibility: open=%.3f vs shelteredAlcove=%.3f\n", openVis, alcoveVis );
		printf( "  Glossy Voxel Cone Reflection: RGB=(%.3f, %.3f, %.3f), confidence=%.3f\n", glossyRefl.x,
				glossyRefl.y, glossyRefl.z, glossyRefl.w );

		require( redBleed.x > redBleed.z * 1.35f && redBleed.x > 0.20f,
				 "Sunlit red brick wall failed to produce real red indirect color-bleed" );
		require( greenCanopy.y > greenCanopy.x * 1.15f && greenCanopy.y > greenCanopy.z,
				 "Green foliage canopy failed to transmit green-tinted indirect light" );
		require( openVis > 0.55f && alcoveVis < openVis * 0.70f,
				 "Sheltered alcove skyVisibility not lower than open courtyard" );
		require( glossyRefl.w > 0.45f && glossyRefl.x > glossyRefl.z * 1.4f,
				 "Glossy voxel cone tracing fallback failed to reflect red wall" );
	}

	// 5. Verify Dynamic Storm Lightning Injection (occluded by stored skyVisibility/bentNormal, ZERO runtime
	// rays!).
	{
		const std::vector<IrradianceQuery> nightProbes = {
			{ { -100.0f, 100.0f, 120.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.5f }, { 0.0f, 0.0f, 1.0f, 0.0f } },
			{ { -520.0f, 450.0f, 120.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.5f }, { 0.0f, 0.0f, 1.0f, 0.0f } } };
		DynamicWeatherGiState calm{};
		DynamicWeatherGiState storm{};
		storm.dynamicLightningRgb = { 4.0f, 5.5f, 9.0f };
		storm.lightningActive = 1.0f;
		storm.lightningDir = { 0.0f, 0.0f, 1.0f };

		const auto calmRes = runIrradianceQueries( nightProbes, calm, 0.0f, skyLuts[kKeyTimeNight] );
		const auto stormRes = runIrradianceQueries( nightProbes, storm, 0.0f, skyLuts[kKeyTimeNight] );
		const float openDelta =
			lumaRgb( stormRes[0].diffuseIrradVis.xyz ) - lumaRgb( calmRes[0].diffuseIrradVis.xyz );
		const float alcoveDelta =
			lumaRgb( stormRes[1].diffuseIrradVis.xyz ) - lumaRgb( calmRes[1].diffuseIrradVis.xyz );
		printf( "  Dynamic Lightning GI Injection: openDelta=%.3f vs alcoveDelta=%.3f\n", openDelta,
				alcoveDelta );
		require( openDelta > 1.5f && alcoveDelta < openDelta * 0.75f,
				 "Dynamic weather/lightning GI injection failed directional sky occlusion check" );
	}

	// 6. Verify Smooth Monotonic Continuous Time-of-Day Blending (0h Night -> 6h Dawn -> 12h Noon -> 18h Dusk
	// -> 24h Night)!
	{
		std::vector<IrradianceQuery> todSweep;
		todSweep.reserve( 25u );
		for ( uint32_t h = 0u; h <= 24u; ++h ) {
			todSweep.push_back( { { -100.0f, 100.0f, 120.0f, float( h ) },
								  { 0.0f, 0.0f, 1.0f, 0.5f },
								  { 0.0f, 0.0f, 1.0f, 0.0f } } );
		}
		DynamicWeatherGiState clearWeather{};
		const auto sweep = runIrradianceQueries( todSweep, clearWeather, 12.0f, skyLuts[kKeyTimeNoon] );

		std::array<float, 25> lumas{};
		for ( uint32_t h = 0u; h <= 24u; ++h )
			lumas[h] = lumaRgb( sweep[h].diffuseIrradVis.xyz );

		printf(
			"  Continuous ToD Sweep Luma: 0h=%.4f, 6h(Dawn)=%.4f, 12h(Noon)=%.4f, 18h(Dusk)=%.4f, 24h=%.4f\n",
			lumas[0], lumas[6], lumas[12], lumas[18], lumas[24] );
		for ( uint32_t h = 0u; h < 12u; ++h ) {
			require( lumas[h + 1u] >= lumas[h] - 1e-4f,
					 "ToD blending must rise monotonically from Night -> Dawn -> Noon" );
		}
		for ( uint32_t h = 12u; h < 24u; ++h ) {
			require( lumas[h + 1u] <= lumas[h] + 1e-4f,
					 "ToD blending must fall monotonically from Noon -> Dusk -> Night" );
		}
		require( lumas[12] > lumas[6] * 1.4f && lumas[6] > lumas[0] * 2.0f && lumas[18] > lumas[24] * 2.0f,
				 "ToD anchor luminances lack realistic dynamic range" );
		require( std::abs( lumas[0] - lumas[24] ) < 1e-4f, "ToD cycle must wrap smoothly at 0h / 24h" );
	}

	// 7. Standalone Voxel GI & Hillaire 2020 Atmosphere GPU Timing Telemetry (Relight + BrickSummary +
	// AtmoLUTs).
	{
		const AtmosphereLutParams noonAtmo = makeAtmosphereLutParams(
			presets[kKeyTimeNoon], simd_float3{ 0.0f, 0.0f, 0.05f }, atmoInvVp, 1.0f, 32.0f );
		std::array<AtmosphereLutParams, kIrradianceKeyTimes> keyAtmo{};
		std::array<VoxelRelightParams, kIrradianceKeyTimes> relightB0{};
		std::array<VoxelRelightParams, kIrradianceKeyTimes> relightB1{};
		for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
			keyAtmo[k] =
				makeAtmosphereLutParams( presets[k], simd_float3{ 0.0f, 0.0f, 0.05f }, atmoInvVp, 1.0f, 32.0f );
			relightB0[k] =
				makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 0u, true );
			relightB1[k] =
				makeVoxelRelightParams( cache, presets[k], probeOriginCm, probePitchCm, probeDims, 1u, true );
		}

		auto timeGiGpu = [&]( auto&& recordFn ) -> double {
			std::vector<double> ms;
			ms.reserve( 12u );
			for ( uint32_t it = 0u; it < 16u; ++it ) {
				id<MTLCommandBuffer> tcb = [queue commandBuffer];
				id<MTLComputeCommandEncoder> tenc = [tcb computeCommandEncoder];
				recordFn( tenc );
				[tenc endEncoding];
				[tcb commit];
				[tcb waitUntilCompleted];
				require( tcb.status == MTLCommandBufferStatusCompleted, "Voxel GI GPU timing failed",
						 tcb.error );
				if ( it >= 4u )
					ms.push_back( ( tcb.GPUEndTime - tcb.GPUStartTime ) * 1000.0 );
			}
			std::sort( ms.begin(), ms.end() );
			return ms[ms.size() / 2u];
		};

		const double msLutMs = timeGiGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoMs];
			[e setTexture:transLut atIndex:0];
			[e setTexture:msLut atIndex:1];
			[e setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
			[e dispatchThreadgroups:MTLSizeMake( kAtmoMultiScatterDim, kAtmoMultiScatterDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		} );
		const double aerialMs = timeGiGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoAerial];
			[e setTexture:transLut atIndex:0];
			[e setTexture:msLut atIndex:1];
			[e setTexture:aerialLut atIndex:2];
			[e setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
			[e dispatchThreads:MTLSizeMake( kAtmoAerialDim, kAtmoAerialDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		} );
		const double atmoAllMs = timeGiGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoTrans];
			[e setTexture:transLut atIndex:0];
			[e setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
			[e dispatchThreads:MTLSizeMake( kAtmoTransmittanceW, kAtmoTransmittanceH, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
			[e memoryBarrierWithScope:MTLBarrierScopeTextures];

			[e setComputePipelineState:psoMs];
			[e setTexture:transLut atIndex:0];
			[e setTexture:msLut atIndex:1];
			[e setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
			[e dispatchThreadgroups:MTLSizeMake( kAtmoMultiScatterDim, kAtmoMultiScatterDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[e memoryBarrierWithScope:MTLBarrierScopeTextures];

			for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
				[e setComputePipelineState:psoSky];
				[e setTexture:transLut atIndex:0];
				[e setTexture:msLut atIndex:1];
				[e setTexture:skyLuts[k] atIndex:2];
				[e setBytes:&keyAtmo[k] length:sizeof( AtmosphereLutParams ) atIndex:0];
				[e dispatchThreads:MTLSizeMake( kAtmoSkyViewW, kAtmoSkyViewH, 1 )
					threadsPerThreadgroup:MTLSizeMake( 16, 8, 1 )];
			}
			[e setComputePipelineState:psoAerial];
			[e setTexture:transLut atIndex:0];
			[e setTexture:msLut atIndex:1];
			[e setTexture:aerialLut atIndex:2];
			[e setBytes:&noonAtmo length:sizeof( noonAtmo ) atIndex:0];
			[e dispatchThreads:MTLSizeMake( kAtmoAerialDim, kAtmoAerialDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		} );
		const double brickSumMs = timeGiGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoSummaries];
			[e setBytes:&totalBricks length:sizeof( totalBricks ) atIndex:0];
			[e setBuffer:voxelPoolBuf offset:0 atIndex:1];
			[e setBuffer:summaryBuf offset:0 atIndex:2];
			[e dispatchThreadgroups:MTLSizeMake( ( totalBricks + 3u ) / 4u, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		} );
		const double relightMs = timeGiGpu( [&]( id<MTLComputeCommandEncoder> e ) {
			[e setComputePipelineState:psoRelight];
			[e setBuffer:brickTableBuf offset:0 atIndex:1];
			[e setBuffer:voxelPoolBuf offset:0 atIndex:2];
			[e setBuffer:summaryBuf offset:0 atIndex:3];
			for ( uint32_t k = 0u; k < kIrradianceKeyTimes; ++k ) {
				[e setTexture:skyLuts[k] atIndex:0];
				[e setTexture:keyVols[k].sh0 atIndex:1];
				[e setTexture:keyVols[k].shX atIndex:2];
				[e setTexture:keyVols[k].shY atIndex:3];
				[e setTexture:keyVols[k].shZ atIndex:4];
				[e setTexture:bounceScratch.sh0 atIndex:5];
				[e setTexture:bounceScratch.shX atIndex:6];
				[e setTexture:bounceScratch.shY atIndex:7];
				[e setTexture:bounceScratch.shZ atIndex:8];
				[e setBytes:&relightB0[k] length:sizeof( VoxelRelightParams ) atIndex:0];
				[e dispatchThreads:MTLSizeMake( probeDims.x, probeDims.y, probeDims.z )
					threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
				[e memoryBarrierWithScope:MTLBarrierScopeTextures];

				[e setTexture:skyLuts[k] atIndex:0];
				[e setTexture:bounceScratch.sh0 atIndex:1];
				[e setTexture:bounceScratch.shX atIndex:2];
				[e setTexture:bounceScratch.shY atIndex:3];
				[e setTexture:bounceScratch.shZ atIndex:4];
				[e setTexture:keyVols[k].sh0 atIndex:5];
				[e setTexture:keyVols[k].shX atIndex:6];
				[e setTexture:keyVols[k].shY atIndex:7];
				[e setTexture:keyVols[k].shZ atIndex:8];
				[e setBytes:&relightB1[k] length:sizeof( VoxelRelightParams ) atIndex:0];
				[e dispatchThreads:MTLSizeMake( probeDims.x, probeDims.y, probeDims.z )
					threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
				[e memoryBarrierWithScope:MTLBarrierScopeTextures];
			}
		} );
		printf( "  Voxel GI & Atmo GPU Timings on %s: relight4x2=%.3f ms, brickSummary=%.3f ms, "
				"atmoLuts=%.3f ms (multiScatter=%.3f, aerial=%.3f) [Relight+Summary+Atmo=%.3f ms]\n",
				gpu.name.UTF8String, relightMs, brickSumMs, atmoAllMs, msLutMs, aerialMs,
				relightMs + brickSumMs + atmoAllMs );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed to create Metal command queue" );

			printf( "=== OrraMetal Wave 7 GPU Test & Benchmark on %s ===\n", gpu.name.UTF8String );
			runNubisCloudSuite( gpu, queue );
			runTerrainClipmapSuite( gpu, queue );
			runVoxelIrradianceAndAtmoSuite( gpu, queue );
			printf( "=== ALL WAVE 7 NUBIS / TERRAIN CLIPMAP / VOXEL GI TESTS PASSED ===\n" );
			return 0;
		} catch ( const std::exception& e ) {
			fprintf( stderr, "NubisTerrainGiTest FAILED: %s\n", e.what() );
			return 1;
		}
	}
}
