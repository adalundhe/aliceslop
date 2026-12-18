#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <dispatch/dispatch.h>
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Physics/Deformation/DeformationField.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Engine/Physics/Fluids/FluidGasCompute.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Engine/Physics/Thermo/WaterEquation.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}

void requireMetal( bool ok, const char* msg, NSError* error ) {
	if ( !ok ) {
		std::string full = msg;
		if ( error ) {
			full += ": ";
			full += error.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double elapsedMs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::milli>( b - a ).count();
}

double gpuElapsedMs( id<MTLCommandBuffer> cmd ) {
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

float halfToFloat( uint16_t h ) {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant != 0u ) {
			const float v = std::ldexp( float( mant ), -24 );
			return ( sign != 0u ) ? -v : v;
		}
		bits = sign;
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

std::string loadCleanSource( const std::string& path, bool stripLocalIncludes ) {
	std::ifstream f( path );
	if ( !f.good() )
		throw std::runtime_error( "Missing shader/header file: " + path );
	std::string out;
	std::string line;
	while ( std::getline( f, line ) ) {
		if ( line == "#pragma once" )
			continue;
		if ( stripLocalIncludes && ( line.find( "#include \"DeformationField.hpp\"" ) != std::string::npos ||
									 line.find( "#include \"FluidGasCompute.hpp\"" ) != std::string::npos ) )
			continue;
		out += line;
		out += '\n';
	}
	return out;
}

id<MTLLibrary> compileMetalSource( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	return lib;
}

id<MTLComputePipelineState> makePipeline( id<MTLDevice> gpu, id<MTLLibrary> lib, const char* fnName ) {
	id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
	require( fn != nil, fnName );
	NSError* err = nil;
	id<MTLComputePipelineState> pipe = [gpu newComputePipelineStateWithFunction:fn error:&err];
	requireMetal( pipe != nil, fnName, err );
	return pipe;
}

id<MTLBuffer> makePrivateBuffer( id<MTLDevice> gpu, NSUInteger len ) {
	id<MTLBuffer> buf = [gpu newBufferWithLength:len options:MTLResourceStorageModePrivate];
	require( buf != nil, "Failed to allocate private Metal buffer" );
	return buf;
}

id<MTLBuffer> makeSharedBuffer( id<MTLDevice> gpu, NSUInteger len ) {
	id<MTLBuffer> buf = [gpu newBufferWithLength:len options:MTLResourceStorageModeShared];
	require( buf != nil, "Failed to allocate shared Metal buffer" );
	return buf;
}

id<MTLBuffer> makePrivateBufferWithBytes( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const void* bytes,
										  NSUInteger len ) {
	id<MTLBuffer> stage = [gpu newBufferWithBytes:bytes length:len options:MTLResourceStorageModeShared];
	require( stage != nil, "Failed to allocate staging upload buffer" );
	id<MTLBuffer> dst = makePrivateBuffer( gpu, len );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:stage sourceOffset:0 toBuffer:dst destinationOffset:0 size:len];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Private buffer upload failed", cmd.error );
	return dst;
}

void uploadToPrivateBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLBuffer> dst, const void* bytes,
							NSUInteger len ) {
	id<MTLBuffer> stage = [gpu newBufferWithBytes:bytes length:len options:MTLResourceStorageModeShared];
	require( stage != nil, "Failed to allocate staging upload buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:stage sourceOffset:0 toBuffer:dst destinationOffset:0 size:len];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Private buffer upload failed", cmd.error );
}

void readbackPrivateBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLBuffer> src, void* dstBytes,
							NSUInteger len ) {
	id<MTLBuffer> stage = makeSharedBuffer( gpu, len );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:src sourceOffset:0 toBuffer:stage destinationOffset:0 size:len];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Private buffer readback failed", cmd.error );
	std::memcpy( dstBytes, stage.contents, len );
}

id<MTLTexture> makeTexture2D( id<MTLDevice> gpu, MTLPixelFormat fmt, NSUInteger w, NSUInteger h,
							  MTLStorageMode storage = MTLStorageModePrivate ) {
	MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																					width:w
																				   height:h
																				mipmapped:NO];
	desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	desc.storageMode = storage;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:desc];
	require( tex != nil, "Failed to allocate 2D Metal texture" );
	return tex;
}

id<MTLTexture> makeTexture3D( id<MTLDevice> gpu, MTLPixelFormat fmt, NSUInteger w, NSUInteger h, NSUInteger d,
							  MTLStorageMode storage = MTLStorageModePrivate ) {
	MTLTextureDescriptor* desc = [MTLTextureDescriptor new];
	desc.textureType = MTLTextureType3D;
	desc.pixelFormat = fmt;
	desc.width = w;
	desc.height = h;
	desc.depth = d;
	desc.mipmapLevelCount = 1;
	desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	desc.storageMode = storage;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:desc];
	require( tex != nil, "Failed to allocate 3D Metal texture" );
	return tex;
}

void uploadTexture2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex, const void* bytes,
					  NSUInteger bytesPerRow, NSUInteger w, NSUInteger h ) {
	const NSUInteger totalBytes = bytesPerRow * h;
	id<MTLBuffer> stage = [gpu newBufferWithBytes:bytes length:totalBytes options:MTLResourceStorageModeShared];
	require( stage != nil, "Failed to allocate 2D texture staging buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:stage
			   sourceOffset:0
		  sourceBytesPerRow:bytesPerRow
		sourceBytesPerImage:totalBytes
				 sourceSize:MTLSizeMake( w, h, 1 )
				  toTexture:tex
		   destinationSlice:0
		   destinationLevel:0
		  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "2D texture upload failed", cmd.error );
}

void uploadTexture3D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex, const void* bytes,
					  NSUInteger bytesPerRow, NSUInteger bytesPerImage, NSUInteger w, NSUInteger h,
					  NSUInteger d ) {
	const NSUInteger totalBytes = bytesPerImage * d;
	id<MTLBuffer> stage = [gpu newBufferWithBytes:bytes length:totalBytes options:MTLResourceStorageModeShared];
	require( stage != nil, "Failed to allocate 3D texture staging buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromBuffer:stage
			   sourceOffset:0
		  sourceBytesPerRow:bytesPerRow
		sourceBytesPerImage:bytesPerImage
				 sourceSize:MTLSizeMake( w, h, d )
				  toTexture:tex
		   destinationSlice:0
		   destinationLevel:0
		  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "3D texture upload failed", cmd.error );
}

void readbackRgba16F2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex, NSUInteger w,
						NSUInteger h, std::vector<simd_float4>& out ) {
	const NSUInteger bytesPerRow = w * 8u;
	const NSUInteger totalBytes = bytesPerRow * h;
	id<MTLBuffer> stage = makeSharedBuffer( gpu, totalBytes );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( w, h, 1 )
						toBuffer:stage
			   destinationOffset:0
		  destinationBytesPerRow:bytesPerRow
		destinationBytesPerImage:totalBytes];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "2D RGBA16F readback failed", cmd.error );
	out.resize( w * h );
	const auto* hPtr = static_cast<const uint16_t*>( stage.contents );
	for ( size_t i = 0; i < w * h; ++i ) {
		out[i] = simd_float4{ halfToFloat( hPtr[i * 4 + 0] ), halfToFloat( hPtr[i * 4 + 1] ),
							  halfToFloat( hPtr[i * 4 + 2] ), halfToFloat( hPtr[i * 4 + 3] ) };
	}
}

void readbackR32F3D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex, NSUInteger w,
					 NSUInteger h, NSUInteger d, std::vector<float>& out ) {
	const NSUInteger bytesPerRow = w * 4u;
	const NSUInteger bytesPerImage = bytesPerRow * h;
	const NSUInteger totalBytes = bytesPerImage * d;
	id<MTLBuffer> stage = makeSharedBuffer( gpu, totalBytes );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( w, h, d )
						toBuffer:stage
			   destinationOffset:0
		  destinationBytesPerRow:bytesPerRow
		destinationBytesPerImage:bytesPerImage];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "3D R32F readback failed", cmd.error );
	out.resize( w * h * d );
	std::memcpy( out.data(), stage.contents, totalBytes );
}

void readbackRgba16F3D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex, NSUInteger w,
						NSUInteger h, NSUInteger d, std::vector<simd_float4>& out ) {
	const NSUInteger bytesPerRow = w * 8u;
	const NSUInteger bytesPerImage = bytesPerRow * h;
	const NSUInteger totalBytes = bytesPerImage * d;
	id<MTLBuffer> stage = makeSharedBuffer( gpu, totalBytes );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( w, h, d )
						toBuffer:stage
			   destinationOffset:0
		  destinationBytesPerRow:bytesPerRow
		destinationBytesPerImage:bytesPerImage];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "3D RGBA16F readback failed", cmd.error );
	const size_t n = w * h * d;
	out.resize( n );
	const auto* hPtr = static_cast<const uint16_t*>( stage.contents );
	for ( size_t i = 0; i < n; ++i ) {
		out[i] = simd_float4{ halfToFloat( hPtr[i * 4 + 0] ), halfToFloat( hPtr[i * 4 + 1] ),
							  halfToFloat( hPtr[i * 4 + 2] ), halfToFloat( hPtr[i * 4 + 3] ) };
	}
}

// ===========================================================================
// 1. Thermodynamics Accuracy & Hardware-Roofline Throughput Benchmark
// ===========================================================================
void testThermodynamicsAndBenchmark() {
	using namespace engine::physics::thermo;

	// Warm up LUT singletons cleanly before timing.
	(void)ordinary::reference( 293.15 );
	(void)ordinary::saturation( 373.15 );
	(void)ordinary::latentJkg( 373.15 );
	(void)ordinary::boilingK( 101325. );
	(void)enthalpy::sensible( fresh.data, 293.15, atmospherePa );
	(void)moist::saturationPa( 20. );

	// 1A. IAPWS SR6-08 accuracy check across [253.15, 383.15] K.
	double maxRelRef = 0., maxAbsDvdt = 0., maxRelTherm4 = 0., maxRelTherm4f = 0., maxRelBatchF = 0.,
		   maxAbsDvdtBatchF = 0.;
	constexpr int kSamples = 4096;
	std::vector<float> sampleK( kSamples ), batchSpec( kSamples ), batchDvdt( kSamples ), batchPrim( kSamples );
	for ( int i = 0; i < kSamples; ++i )
		sampleK[i] = float( 253.15 + 130. * ( double( i ) + 0.37 ) / double( kSamples ) );
	ordinary::referenceThermalBatchF( sampleK.data(), batchSpec.data(), batchDvdt.data(), batchPrim.data(),
									  kSamples );

	for ( int i = 0; i < kSamples; i += 4 ) {
		double ks[4];
		float ksf[4];
		for ( int lane = 0; lane < 4; ++lane ) {
			ks[lane] = 253.15 + 130. * ( double( i + lane ) + 0.37 ) / double( kSamples );
			ksf[lane] = sampleK[i + lane];
		}
		ordinary::ThermalLaw batch64[4];
		ordinary::ThermalLawFloat batch32[4];
		ordinary::referenceThermal4( ks, batch64 );
		ordinary::referenceThermal4f( ksf, batch32 );
		for ( int lane = 0; lane < 4; ++lane ) {
			const double k = ks[lane];
			const auto ex = ordinary::referenceAnalytic( k );
			const auto lut = ordinary::reference( k );
			const auto rel = []( double a, double b ) {
				return std::abs( a - b ) / std::max( 1.e-30, std::abs( b ) );
			};
			maxRelRef =
				std::max( { maxRelRef, rel( lut.specificM3Kg, ex.specificM3Kg ), rel( lut.dVdP, ex.dVdP ),
							rel( lut.cpJkgK, ex.cpJkgK ), rel( lut.viscosityPaS, ex.viscosityPaS ),
							rel( lut.conductivityWmK, ex.conductivityWmK ), rel( lut.tensionNm, ex.tensionNm ),
							rel( lut.primitiveJkg, ex.primitiveJkg ) } );
			maxAbsDvdt =
				std::max( { maxAbsDvdt, std::abs( lut.dVdT - ex.dVdT ), std::abs( lut.d2VdT2 - ex.d2VdT2 ) } );
			maxRelTherm4 = std::max( { maxRelTherm4, rel( batch64[lane].specificM3Kg, ex.specificM3Kg ),
									   rel( batch64[lane].primitiveJkg, ex.primitiveJkg ) } );
			const auto exF = ordinary::referenceAnalytic( double( ksf[lane] ) );
			maxRelTherm4f =
				std::max( { maxRelTherm4f, rel( double( batch32[lane].specificM3Kg ), exF.specificM3Kg ),
							rel( double( batch32[lane].primitiveJkg ), exF.primitiveJkg ) } );
			maxRelBatchF = std::max( { maxRelBatchF, rel( double( batchSpec[i + lane] ), exF.specificM3Kg ),
									   rel( double( batchPrim[i + lane] ), exF.primitiveJkg ) } );
			maxAbsDvdtBatchF =
				std::max( maxAbsDvdtBatchF, std::abs( double( batchDvdt[i + lane] ) - exF.dVdT ) );
		}
	}
	require( maxRelRef < 1.e-11 && maxAbsDvdt < 1.e-15,
			 "WaterEquation reference LUT exceeded 1e-11 tolerance" );
	require( maxRelTherm4 < 1.e-12 && maxRelTherm4f < 1.e-5 && maxRelBatchF < 1.e-6 && maxAbsDvdtBatchF < 1.e-9,
			 "WaterEquation NEON batch exceeded tolerance" );

	// 1B. IAPWS SR1-86 saturation, latentJkg, and boilingK round-trip across [273.16, 646.90] K.
	double maxRelSat = 0., maxRelLat = 0., maxBoilErr = 0.;
	for ( int i = 0; i < 4096; i += 4 ) {
		double ks[4];
		for ( int lane = 0; lane < 4; ++lane )
			ks[lane] = 273.16 + ( 646.90 - 273.16 ) * double( i + lane ) / 4096.;
		ordinary::Saturation s4[4];
		double l4[4];
		ordinary::saturation4( ks, s4 );
		ordinary::latentJkg4( ks, l4 );
		for ( int lane = 0; lane < 4; ++lane ) {
			const auto sEx = ordinary::saturationAnalytic( ks[lane] );
			const double lEx = ordinary::latentJkgAnalytic( ks[lane] );
			maxRelSat = std::max( { maxRelSat, std::abs( s4[lane].pa - sEx.pa ) / sEx.pa,
									std::abs( s4[lane].dpdT - sEx.dpdT ) / sEx.dpdT } );
			maxRelLat = std::max( maxRelLat, std::abs( l4[lane] - lEx ) / lEx );
			const double tBoil = ordinary::boilingK( s4[lane].pa );
			maxBoilErr = std::max( maxBoilErr, std::abs( tBoil - ks[lane] ) );
		}
	}
	require( maxRelSat < 1.e-11 && maxRelLat < 1.e-10 && maxBoilErr < 1.e-9,
			 "WaterEquation saturation/latent/boiling accuracy regression" );

	// 1C. Enthalpy invert / invert4 / evaporate conservation checks.
	const double lowK = enthalpy::minLiquidK( fresh.data, atmospherePa );
	const double highK = ordinary::boilingK( atmospherePa );
	const double hl = enthalpy::sensible( fresh.data, lowK, atmospherePa );
	const double hh = enthalpy::sensible( fresh.data, highK, atmospherePa );
	double maxInvErr = 0., maxEvapMassErr = 0., maxEvapHeatErr = 0.;
	for ( int i = 0; i < 1000; i += 4 ) {
		double ks[4], hs[4], rec[4];
		for ( int lane = 0; lane < 4; ++lane )
			ks[lane] = lowK + ( highK - lowK ) * ( double( i + lane ) + 0.5 ) / 1000.;
		enthalpy::sensible4( fresh.data, ks, atmospherePa, hs );
		enthalpy::invert4( fresh.data, atmospherePa, hs, lowK, highK, hl, hh, rec );
		for ( int lane = 0; lane < 4; ++lane )
			maxInvErr = std::max( maxInvErr, std::abs( rec[lane] - ks[lane] ) );
	}
	for ( const auto* prof : { &catalog::FreshWater, &catalog::Seawater } ) {
		const auto q = charge( *prof, 293.15, atmospherePa, 1.5 );
		for ( double req : { 0.001, 0.25, 0.9, 2.0 } ) {
			for ( double heat : { -6.e5, -2.e4, 0., 1.5e5, 4.e6 } ) {
				const auto ex = evaporate( *prof, atmospherePa, q, req, heat );
				maxEvapMassErr =
					std::max( maxEvapMassErr, std::abs( q.massKg - ( ex.retained.massKg + ex.vaporKg ) ) );
				maxEvapHeatErr = std::max(
					maxEvapHeatErr,
					std::abs( ( q.enthalpyJ + heat ) - ( ex.retained.enthalpyJ + ex.vaporJ + ex.rejectedJ ) ) );
			}
		}
	}
	require( maxInvErr < 1.e-10 && maxEvapMassErr < 1.e-14 && maxEvapHeatErr < 1.e-7,
			 "Enthalpy invert/evaporate conservation failure" );

	// 1D. Condensation scalar & NEON4 accuracy check.
	double maxCondPaErr = 0., maxCond4Diff = 0.;
	const moist::Environment env( 5.f, 0.85f );
	const double srcRatio = moist::waterPerDry( moist::saturationPa( 78. ) );
	for ( int i = 1; i <= 100; i += 4 ) {
		double sq4[4], f4[4], ex4[4], out4[4];
		for ( int lane = 0; lane < 4; ++lane ) {
			sq4[lane] = srcRatio;
			f4[lane] = double( i + lane ) / 100.;
			ex4[lane] = ( 78. - 5. ) * f4[lane];
		}
		env.condensed4( sq4, f4, ex4, out4 );
		for ( int lane = 0; lane < 4; ++lane ) {
			const double f = f4[lane];
			const double x = env.condensed( srcRatio, f, ex4[lane] );
			require( x >= 0. && x <= 1., "Invalid condensed fraction" );
			maxCond4Diff = std::max( maxCond4Diff, std::abs( x - out4[lane] ) );
			if ( x > 0. && x < 1. ) {
				const double sDry = f / ( 1. + srcRatio );
				const double aDry = ( 1. - f ) / ( 1. + env.q );
				const double da = sDry + aDry;
				const double tw = 1. - da;
				const double ret = sDry * srcRatio * x;
				const double T =
					5. + 73. * f + moist::latentJkg * ret / ( moist::dryCp * da + moist::vapourCp * tw );
				const double ePa =
					moist::pressurePa * ( tw - ret ) / ( ( tw - ret ) + ( moist::Rd / moist::Rv ) * da );
				maxCondPaErr = std::max( maxCondPaErr, std::abs( ePa - moist::saturationPaAnalytic( T ) ) );
			}
		}
	}
	require( maxCondPaErr < 1.e-2 && maxCond4Diff < 1.e-12,
			 "Condensation equilibrium residual or NEON4 parity exceeded tolerance" );

	// 1E. Throughput benchmark (1,000,000 evaluations, anti-DCE across all 3 outputs).
	constexpr int N = 1000000;
	double sink = 0.;
	auto t0 = Clock::now();
	for ( int i = 0; i < N; ++i ) {
		const double k = 260. + 115. * double( i & 1023 ) / 1024.;
		sink += ordinary::referenceAnalytic( k ).primitiveJkg;
	}
	const double analyticMs = elapsedMs( t0, Clock::now() );

	t0 = Clock::now();
	for ( int i = 0; i < N; ++i ) {
		const double k = 260. + 115. * double( i & 1023 ) / 1024.;
		sink += ordinary::referenceThermal( k ).primitiveJkg;
	}
	const double lutScalarMs = elapsedMs( t0, Clock::now() );

	t0 = Clock::now();
	for ( int i = 0; i < N; i += 4 ) {
		const double base = 260. + 115. * double( i & 1023 ) / 1024.;
		const double ks[4] = { base, base + 0.1, base + 0.2, base + 0.3 };
		ordinary::ThermalLaw out[4];
		ordinary::referenceThermal4( ks, out );
		sink += out[0].primitiveJkg + out[1].primitiveJkg + out[2].primitiveJkg + out[3].primitiveJkg;
	}
	const double lutNeon64Ms = elapsedMs( t0, Clock::now() );

	t0 = Clock::now();
	for ( int i = 0; i < N; i += 4 ) {
		const float base = 260.f + 115.f * float( i & 1023 ) / 1024.f;
		const float ks[4] = { base, base + 0.1f, base + 0.2f, base + 0.3f };
		ordinary::ThermalLawFloat out[4];
		ordinary::referenceThermal4f( ks, out );
		sink += double( out[0].specificM3Kg + out[0].dVdT + out[0].primitiveJkg + out[1].specificM3Kg +
						out[1].dVdT + out[1].primitiveJkg + out[2].specificM3Kg + out[2].dVdT +
						out[2].primitiveJkg + out[3].specificM3Kg + out[3].dVdT + out[3].primitiveJkg );
	}
	const double lutNeon32Ms = elapsedMs( t0, Clock::now() );

	// Contiguous SoA 16-wide batch (all 3 outputs genuinely computed & written, 1T & multi-core).
	std::vector<float> kArr( N ), specArr( N ), dvdtArr( N ), primArr( N );
	for ( int i = 0; i < N; ++i )
		kArr[i] = 260.f + 115.f * float( i & 1023 ) / 1024.f;
	// Warm up arrays & instruction cache.
	ordinary::referenceThermalBatchF( kArr.data(), specArr.data(), dvdtArr.data(), primArr.data(), N );
	t0 = Clock::now();
	ordinary::referenceThermalBatchF( kArr.data(), specArr.data(), dvdtArr.data(), primArr.data(), N );
	const double batch1TMs = elapsedMs( t0, Clock::now() );
	for ( int i = 0; i < N; i += 64 )
		sink += double( specArr[i] ) + double( dvdtArr[i] ) * 1.e6 + double( primArr[i] ) * 1.e-6;

	const size_t nThreads = std::max<size_t>(
		1u, std::min<size_t>( 16u, size_t( NSProcessInfo.processInfo.activeProcessorCount ) ) );
	const size_t chunk = ( ( size_t( N ) + nThreads - 1u ) / nThreads + 15u ) & ~size_t( 15u );
	const float* kPtr = kArr.data();
	float* sPtr = specArr.data();
	float* dPtr = dvdtArr.data();
	float* pPtr = primArr.data();
	const size_t totalN = size_t( N );
	dispatch_queue_t qPar = dispatch_get_global_queue( QOS_CLASS_USER_INTERACTIVE, 0 );
	// Warm up GCD thread pool.
	dispatch_apply( nThreads, qPar, ^( size_t c ) {
	  const size_t start = c * chunk;
	  if ( start < totalN ) {
		  const size_t cnt = std::min( chunk, totalN - start );
		  ordinary::referenceThermalBatchF( kPtr + start, sPtr + start, dPtr + start, pPtr + start, cnt );
	  }
	} );
	t0 = Clock::now();
	dispatch_apply( nThreads, qPar, ^( size_t c ) {
	  const size_t start = c * chunk;
	  if ( start < totalN ) {
		  const size_t cnt = std::min( chunk, totalN - start );
		  ordinary::referenceThermalBatchF( kPtr + start, sPtr + start, dPtr + start, pPtr + start, cnt );
	  }
	} );
	const double batchMTMs = elapsedMs( t0, Clock::now() );
	for ( int i = 0; i < N; i += 64 )
		sink += double( specArr[i] ) + double( dvdtArr[i] ) * 1.e6 + double( primArr[i] ) * 1.e-6;

	t0 = Clock::now();
	for ( int i = 0; i < N / 10; ++i ) {
		const double h = hl + ( hh - hl ) * double( i & 1023 ) / 1024.;
		sink += enthalpy::invert( fresh.data, atmospherePa, h, lowK, highK, hl, hh );
	}
	const double invert100kMs = elapsedMs( t0, Clock::now() );

	t0 = Clock::now();
	for ( int i = 0; i < N / 10; ++i ) {
		const double f = 0.05 + 0.90 * double( i & 1023 ) / 1024.;
		sink += env.condensed( srcRatio, f, 73. * f );
	}
	const double cond100kMs = elapsedMs( t0, Clock::now() );

	t0 = Clock::now();
	for ( int i = 0; i < N / 10; i += 4 ) {
		const double f0 = 0.05 + 0.90 * double( i & 1023 ) / 1024.;
		const double sq4[4] = { srcRatio, srcRatio, srcRatio, srcRatio };
		const double f4[4] = { f0, f0 + 0.001, f0 + 0.002, f0 + 0.003 };
		const double ex4[4] = { 73. * f4[0], 73. * f4[1], 73. * f4[2], 73. * f4[3] };
		double out4[4];
		env.condensed4( sq4, f4, ex4, out4 );
		sink += out4[0] + out4[1] + out4[2] + out4[3];
	}
	const double cond4_100kMs = elapsedMs( t0, Clock::now() );

	std::printf( "[Thermo] maxRelRef=%.2e maxRelBatchF=%.2e maxRelSat=%.2e maxRelLat=%.2e maxBoilErr=%.2e K "
				 "maxInvErr=%.2e K maxCondErr=%.2e Pa (NEON4 diff=%.2e)\n",
				 maxRelRef, maxRelBatchF, maxRelSat, maxRelLat, maxBoilErr, maxInvErr, maxCondPaErr,
				 maxCond4Diff );
	std::printf( "[Thermo Bench 1M] analytic=%.2f ms | scalarLUT=%.2f ms (%.1fx) | NEON64=%.2f ms (%.1fx) | "
				 "NEON32=%.2f ms (%.1fx) | BatchF 1T=%.3f ms (%.1fx) | BatchF %zuT=%.3f ms (%.1fx) | "
				 "invert100k=%.2f ms | cond100k=%.2f ms (NEON4=%.2f ms) (sink=%.1e)\n",
				 analyticMs, lutScalarMs, analyticMs / std::max( 1.e-6, lutScalarMs ), lutNeon64Ms,
				 analyticMs / std::max( 1.e-6, lutNeon64Ms ), lutNeon32Ms,
				 analyticMs / std::max( 1.e-6, lutNeon32Ms ), batch1TMs,
				 analyticMs / std::max( 1.e-6, batch1TMs ), nThreads, batchMTMs,
				 analyticMs / std::max( 1.e-6, batchMTMs ), invert100kMs, cond100kMs, cond4_100kMs, sink );
}

// ===========================================================================
// 2. MaterialTraits Library, Physical Coupling & Live CPU/Metal GPU Parity
// ===========================================================================
void testMaterialTraitsAndGpuParity( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& root ) {
	using namespace engine::materials;

	const auto& lib = MaterialLibrary::standard();
	require( lib.count() == 73u, "Expected 73 unified material archetypes" );

	for ( uint32_t slot = 1u; slot <= 18u; ++slot ) {
		const MaterialId id = lib.findByLegacyMatterSlot( slot );
		require( id != InvalidMaterialId && lib.findByUuid( lib.uuidOf( id ) ) == id,
				 "Matter UUID/slot lookup mismatch" );
		require( lib.bulk( id ) != nullptr && lib.mechanical( id ) != nullptr && lib.optical( id ) != nullptr,
				 "Missing required traits on Matter archetype" );
	}
	for ( uint32_t stockId = 0u; stockId < 32u; ++stockId ) {
		const MaterialId id = lib.findByFabricStockId( stockId );
		require( id != InvalidMaterialId && lib.findByUuid( lib.uuidOf( id ) ) == id,
				 "Fabric UUID/stock lookup mismatch" );
		require( lib.bulk( id ) != nullptr && lib.mechanical( id ) != nullptr && lib.optical( id ) != nullptr,
				 "Missing required traits on Fabric stock archetype" );
	}
	uint32_t textileCount = 0u;
	uint32_t depositOnlyCount = 0u;
	uint32_t liquidCount = 0u;
	for ( MaterialId id = 0u; id < static_cast<MaterialId>( lib.count() ); ++id ) {
		require( lib.findByUuid( lib.uuidOf( id ) ) == id, "Archetype UUID round-trip mismatch" );
		const auto& arch = lib.archetype( id );
		if ( lib.textile( id ) != nullptr )
			++textileCount;
		if ( lib.deposit( id ) != nullptr && ( arch.traits & TraitMechanical ) == 0u )
			++depositOnlyCount;
		if ( ( arch.traits & TraitLiquid ) != 0u )
			++liquidCount;
	}
	require( textileCount == 12u, "Expected 12 Textile archetypes" );
	require( depositOnlyCount == 5u, "Expected 5 Deposit archetypes" );
	require( liquidCount == 6u, "Expected 6 Liquid archetypes" );

	const std::string cfgPath = root + "/Engine/Config/Materials/material_traits_config.json";
	const auto parsedCfg = engine::core::parseConfigFile( cfgPath );
	require( parsedCfg && parsedCfg.value().isObject(), "Failed to parse material_traits_config.json" );
	const auto cfgLibRes = loadMaterialCatalogFromConfig( parsedCfg.value().asObject(), cfgPath );
	require( cfgLibRes && cfgLibRes.value().count() == lib.count(),
			 "Config-loaded MaterialLibrary count mismatch" );
	for ( MaterialId id = 0u; id < static_cast<MaterialId>( lib.count() ); ++id ) {
		require( cfgLibRes.value().uuidOf( id ) == lib.uuidOf( id ),
				 "Config-loaded MaterialLibrary UUID parity mismatch" );
	}

	const PorousTrait brickPore{ 0.28f, 0.20f,	1.e-5f, 0.08f, 2.e-8f, 54.f,
								 16.f,	0.015f, 0.002f, 0.3f,  20.f,   0.4f };
	const auto wb1 = washburnImbibition( brickPore, 0.05f, 10.f, 998.2f, 0.001002f, 0.0728f );
	const auto wb4 = washburnImbibition( brickPore, 0.20f, 10.f, 998.2f, 0.001002f, 0.0728f );
	const auto wbSat = washburnImbibition( brickPore, 16.f, 10.f, 998.2f, 0.001002f, 0.0728f );
	require( wb1.penetrationDepthM > 0.f &&
				 std::abs( wb4.penetrationDepthM / wb1.penetrationDepthM - 2.f ) < 1.e-4f &&
				 wbSat.poreSaturation01 >= 0.999f,
			 "Washburn sqrt(t) imbibition law mismatch" );

	const auto warm = evaluateFrostPhase( 288.15f, 0.9f, 0.f, 0.f, 0.75f, 0.58f );
	const auto glaze = evaluateFrostPhase( 268.15f, 0.9f, 0.f, 0.f, 0.75f, 0.58f );
	require( warm.iceFraction01 == 0.f && glaze.iceFraction01 > 0.85f && glaze.effectiveFriction < 0.16f,
			 "Frost/glaze ice phase transition invariant failed" );

	std::string src = loadCleanSource( root + "/Engine/Materials/MaterialTraits.hpp", false );
	src += R"MSL(
using namespace metal;
kernel void probeLocalMaterial( const device engine::materials::LocalMaterialQuery* queries [[buffer( 0 )]],
                                device engine::materials::LocalMaterialProfile* profiles [[buffer( 1 )]],
                                uint gid [[thread_position_in_grid]] ) {
    profiles[gid] = engine::materials::synthesizeLocalMaterial( queries[gid] );
}
)MSL";
	id<MTLLibrary> metalLib = compileMetalSource( gpu, src, "Compile MaterialTraits GPU probe" );
	id<MTLComputePipelineState> pipe = makePipeline( gpu, metalLib, "probeLocalMaterial" );

	constexpr uint32_t kQueries = 256u;
	std::vector<LocalMaterialQuery> queries( kQueries );
	for ( uint32_t i = 0; i < kQueries; ++i ) {
		const float fx = -3500.f + float( i ) * 37.3f;
		const float fy = -2200.f + float( ( i * 53u ) & 255u ) * 21.7f;
		const float fz = -20.f + float( i % 9u ) * 18.f;
		const float tide = 15.f;
		queries[i] = { Vec4{ fx, fy, fz, tide },
					   i % 6u,
					   i % 7u,
					   float( i % 5u ) * 0.25f,
					   ( i % 3u == 0u ) ? -1.f : float( ( i * 7u ) % 65u ),
					   float( ( i * 11u ) % 100u ) * 0.01f,
					   float( ( i * 17u ) % 100u ) * 0.01f,
					   float( ( i * 29u ) % 600u ),
					   266.f + float( i % 30u ),
					   ( i % 7u == ZoneCanal ) ? 32.f : 0.f,
					   ( i % 4u == 0u ) ? 0.5f : 0.f,
					   ( i % 5u == 0u ) ? 0.4f : 0.f,
					   0x12345u + i };
	}

	id<MTLBuffer> qBuf = [gpu newBufferWithBytes:queries.data()
										  length:queries.size() * sizeof( LocalMaterialQuery )
										 options:MTLResourceStorageModeShared];
	id<MTLBuffer> pBuf = [gpu newBufferWithLength:queries.size() * sizeof( LocalMaterialProfile )
										  options:MTLResourceStorageModeShared];
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pipe];
	[enc setBuffer:qBuf offset:0 atIndex:0];
	[enc setBuffer:pBuf offset:0 atIndex:1];
	[enc dispatchThreads:MTLSizeMake( kQueries, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "MaterialTraits GPU dispatch failed",
				  cmd.error );

	const auto* gpuProfiles = static_cast<const LocalMaterialProfile*>( pBuf.contents );
	float maxRelDiff = 0.f;
	for ( uint32_t i = 0; i < kQueries; ++i ) {
		const auto cpuP = synthesizeLocalMaterial( queries[i] );
		const auto& gpuP = gpuProfiles[i];
		require( cpuP.primaryStockId == gpuP.primaryStockId && cpuP.depositStockId == gpuP.depositStockId &&
					 cpuP.activeTraits == gpuP.activeTraits && cpuP.variationHash == gpuP.variationHash,
				 "CPU/GPU MaterialTraits discrete stock/hash divergence" );
		const auto rel = []( float a, float b ) {
			return std::abs( a - b ) / std::max( 1.e-4f, std::abs( b ) );
		};
		maxRelDiff = std::max( { maxRelDiff, rel( cpuP.bulk.densityKgM3, gpuP.bulk.densityKgM3 ),
								 rel( cpuP.optical.albedoRoughness.x, gpuP.optical.albedoRoughness.x ),
								 rel( cpuP.optical.albedoRoughness.w, gpuP.optical.albedoRoughness.w ),
								 rel( cpuP.mechanical.yieldStressPa, gpuP.mechanical.yieldStressPa ),
								 rel( cpuP.acoustic.impedanceRayl, gpuP.acoustic.impedanceRayl ),
								 rel( cpuP.depositMetrics.z, gpuP.depositMetrics.z ) } );
	}
	require( maxRelDiff < 1.e-4f, "CPU/GPU synthesizeLocalMaterial float divergence" );
	std::printf( "[Materials] 73 archetypes OK, Washburn sqrt(t) OK, Frost phase OK, 256-sample CPU<->GPU "
				 "maxRelDiff=%.2e\n",
				 double( maxRelDiff ) );
}

// ===========================================================================
// 3. GPU Rolling DeformationField: RGBA16F Private + Active-Tile Temporal Blocking
// ===========================================================================
void testDeformationFieldGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& root ) {
	using namespace engine::physics::deformation;

	const std::string src =
		loadCleanSource( root + "/Engine/Physics/Deformation/DeformationField.hpp", false ) +
		loadCleanSource( root + "/Engine/Physics/Deformation/Deformation.metal", true );
	id<MTLLibrary> lib = compileMetalSource( gpu, src, "Compile Deformation.metal" );
	id<MTLComputePipelineState> stampPipe = makePipeline( gpu, lib, "stampDeformation" );
	id<MTLComputePipelineState> buildIndPipe = makePipeline( gpu, lib, "deformationBuildIndirect" );
	id<MTLComputePipelineState> relaxPipe = makePipeline( gpu, lib, "relaxPoroelasticStep" );
	id<MTLComputePipelineState> scrollPipe = makePipeline( gpu, lib, "scrollDeformationOrigin" );

	id<MTLTexture> stateA = makeTexture2D( gpu, MTLPixelFormatRGBA16Float, GridSize, GridSize );
	id<MTLTexture> auxA = makeTexture2D( gpu, MTLPixelFormatRGBA16Float, GridSize, GridSize );
	id<MTLTexture> stateB = makeTexture2D( gpu, MTLPixelFormatRGBA16Float, GridSize, GridSize );
	id<MTLTexture> auxB = makeTexture2D( gpu, MTLPixelFormatRGBA16Float, GridSize, GridSize );

	id<MTLBuffer> maskA = makePrivateBuffer( gpu, ActiveMaskWords * sizeof( uint32_t ) );
	id<MTLBuffer> maskB = makePrivateBuffer( gpu, ActiveMaskWords * sizeof( uint32_t ) );
	id<MTLBuffer> syncA = makePrivateBuffer( gpu, ActiveMaskWords * sizeof( uint32_t ) );
	id<MTLBuffer> syncB = makePrivateBuffer( gpu, ActiveMaskWords * sizeof( uint32_t ) );
	id<MTLBuffer> tileListBuf = makePrivateBuffer( gpu, TotalTiles * sizeof( uint32_t ) );
	id<MTLBuffer> indirectBuf = makePrivateBuffer( gpu, sizeof( DeformationIndirectArgs ) );

	DeformationParams params{};
	params.originCellX = 0;
	params.originCellY = 0;
	params.oldOriginCellX = -10000;
	params.oldOriginCellY = -10000;
	params.gridSize = GridSize;
	params.pitchCm = PitchCm;
	params.dt = 1.f / 30.f;
	params.elasticRelaxTauS = 0.25f;
	params.poreDiffusivityM2S = 0.04f;
	params.verticalDrainRatePerS = 1.8f;
	params.storageMmPerKPa = 0.045f;
	params.snowSinterRatePerS = 0.45f;
	params.rainWashRatePerS = 0.f;
	params.snowFillMmPerS = 0.f;
	params.ambientTempK = 268.f;
	prepareDeformationParams( params, 3u, true );

	auto clearBothFields = [&]() {
		DeformationParams cp = params;
		cp.originCellX = 0;
		cp.originCellY = 0;
		cp.oldOriginCellX = -10000;
		cp.oldOriginCellY = -10000;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit fillBuffer:maskA range:NSMakeRange( 0, maskA.length ) value:0];
		[blit fillBuffer:maskB range:NSMakeRange( 0, maskB.length ) value:0];
		[blit fillBuffer:syncA range:NSMakeRange( 0, syncA.length ) value:0];
		[blit fillBuffer:syncB range:NSMakeRange( 0, syncB.length ) value:0];
		[blit endEncoding];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:scrollPipe];
		[enc setBytes:&cp length:sizeof( cp ) atIndex:0];
		[enc setTexture:stateA atIndex:0];
		[enc setTexture:auxA atIndex:1];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc setTexture:stateB atIndex:0];
		[enc setTexture:auxB atIndex:1];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Deformation clear failed", cmd.error );
	};

	clearBothFields();

	// 3B. Stamp a wet mud bootprint (with forward shear) + suction lift + snow rigid impact + wrap sentinel.
	const FootstepContactEvent bootEv{ Vec4{ 1205.f, 805.f, 0.f, 0.12f },
									   Vec4{ 1.f, 0.f, 30.f, 18.f },
									   Vec4{ 950.f, 320.f, 0.f, 0.f },
									   SubstrateSoilMud,
									   0u,
									   0.88f,
									   60.f,
									   1.2e6f,
									   3.5e3f,
									   0.35f,
									   2.5e-5f };
	const FootstepContactEvent suctionEv{ Vec4{ 2405.f, 805.f, 0.f, 0.08f },
										  Vec4{ 1.f, 0.f, 22.f, 14.f },
										  Vec4{ 0.f, 0.f, 0.f, 0.9f },
										  SubstrateSoilMud,
										  0u,
										  0.92f,
										  50.f,
										  1.0e6f,
										  3.0e3f,
										  0.42f,
										  1.5e-5f };
	const RigidContactEvent rigidEv{ Vec4{ 1805.f, 1405.f, 0.f, 0.06f },
									 Vec4{ 0.f, 1.f, 25.f, 25.f },
									 Vec4{ 85.f, 15.f, 0.f, 0.f },
									 SubstrateSnow,
									 0u,
									 0.15f,
									 80.f,
									 8.0e5f,
									 2.2e3f,
									 0.65f,
									 4.0e-5f };
	const FootstepContactEvent sentinelEv{ Vec4{ 185.f, 805.f, 0.f, 0.10f },
										   Vec4{ 1.f, 0.f, 20.f, 14.f },
										   Vec4{ 850.f, 0.f, 0.f, 0.f },
										   SubstrateSoilMud,
										   0u,
										   0.5f,
										   50.f,
										   1.0e6f,
										   3.0e3f,
										   0.35f,
										   1.0e-5f };
	std::array<DeformationStamp, 4> stamps{ stampFromFootstep( bootEv ), stampFromFootstep( suctionEv ),
											stampFromRigid( rigidEv ), stampFromFootstep( sentinelEv ) };
	params.stampCount = uint32_t( stamps.size() );
	id<MTLBuffer> stampBuf =
		makePrivateBufferWithBytes( gpu, queue, stamps.data(), stamps.size() * sizeof( DeformationStamp ) );

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:stampPipe];
		[enc setTexture:stateA atIndex:0];
		[enc setTexture:auxA atIndex:1];
		[enc setBytes:&params length:sizeof( params ) atIndex:0];
		[enc setBuffer:stampBuf offset:0 atIndex:1];
		[enc setBuffer:maskA offset:0 atIndex:2];
		[enc setBuffer:syncA offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "stampDeformation failed", cmd.error );
	}

	std::vector<Vec4> stateRead, auxRead;
	readbackRgba16F2D( gpu, queue, stateA, GridSize, GridSize, stateRead );
	readbackRgba16F2D( gpu, queue, auxA, GridSize, GridSize, auxRead );

	const uint32_t bootCx = cellToTexel( worldCmToCell( 1200.f, PitchCm ) );
	const uint32_t bootCy = cellToTexel( worldCmToCell( 800.f, PitchCm ) );
	const Vec4 bootCenterState = stateRead[bootCy * GridSize + bootCx];
	const Vec4 bootCenterAux = auxRead[bootCy * GridSize + bootCx];
	require( bootCenterState.x > 5.f && bootCenterState.y > 0.1f && bootCenterState.w > 1.f,
			 "Boot stamp missing plastic depth, elastic deflection, or Biot pore pressure" );
	require( bootCenterAux.y > 0.f, "Boot stamp missing immediate Darcy squeezed surface water" );

	double plasticVol = 0., rimVol = 0., rimFwd = 0., rimBack = 0.;
	for ( int dy = -12; dy <= 12; ++dy ) {
		for ( int dx = -12; dx <= 12; ++dx ) {
			const uint32_t tx = cellToTexel( int32_t( bootCx ) + dx );
			const uint32_t ty = cellToTexel( int32_t( bootCy ) + dy );
			const Vec4 st = stateRead[ty * GridSize + tx];
			const Vec4 ax = auxRead[ty * GridSize + tx];
			plasticVol += double( st.x );
			rimVol += double( ax.x );
			if ( dx > 0 )
				rimFwd += double( ax.x );
			else if ( dx < 0 )
				rimBack += double( ax.x );
		}
	}
	const double expectedRimRatio = 1. - 0.35 * 0.80;
	const double actualRimRatio = rimVol / std::max( 1.e-6, plasticVol );
	require( std::abs( actualRimRatio - expectedRimRatio ) < 0.08 && rimFwd > rimBack * 1.15,
			 "Mass-conserving anisotropic rim heave out of tolerance" );

	const uint32_t suctCx = cellToTexel( worldCmToCell( 2400.f, PitchCm ) );
	const uint32_t suctCy = cellToTexel( worldCmToCell( 800.f, PitchCm ) );
	require( stateRead[suctCy * GridSize + suctCx].w < -0.5f, "Mud suction negative pore pressure missing" );

	// 3C. Run 30 poroelastic relaxation steps (10 dispatches x K=3 fused substeps) via active-tile indirect.
	const float initElastic = bootCenterState.y;
	const float initPore = bootCenterState.w;
	const float initWater = bootCenterAux.y;
	const uint32_t snowCx = cellToTexel( worldCmToCell( 1800.f, PitchCm ) );
	const uint32_t snowCy = cellToTexel( worldCmToCell( 1400.f, PitchCm ) );
	const float initSnowCompaction = stateRead[snowCy * GridSize + snowCx].z;

	id<MTLTexture> curS = stateA, curA = auxA, nxtS = stateB, nxtA = auxB;
	id<MTLBuffer> curMask = maskA, nxtMask = maskB, curSync = syncA, nxtSync = syncB;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		for ( int blk = 0; blk < 10; ++blk ) {
			[enc setComputePipelineState:buildIndPipe];
			[enc setBuffer:curMask offset:0 atIndex:0];
			[enc setBuffer:curSync offset:0 atIndex:1];
			[enc setBuffer:nxtMask offset:0 atIndex:2];
			[enc setBuffer:nxtSync offset:0 atIndex:3];
			[enc setBuffer:tileListBuf offset:0 atIndex:4];
			[enc setBuffer:indirectBuf offset:0 atIndex:5];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

			[enc setComputePipelineState:relaxPipe];
			[enc setTexture:curS atIndex:0];
			[enc setTexture:curA atIndex:1];
			[enc setTexture:nxtS atIndex:2];
			[enc setTexture:nxtA atIndex:3];
			[enc setBytes:&params length:sizeof( params ) atIndex:0];
			[enc setBuffer:tileListBuf offset:0 atIndex:1];
			[enc setBuffer:nxtMask offset:0 atIndex:2];
			[enc setBuffer:nxtSync offset:0 atIndex:3];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

			std::swap( curS, nxtS );
			std::swap( curA, nxtA );
			std::swap( curMask, nxtMask );
			std::swap( curSync, nxtSync );
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "relaxPoroelasticStep failed", cmd.error );
	}

	readbackRgba16F2D( gpu, queue, curS, GridSize, GridSize, stateRead );
	readbackRgba16F2D( gpu, queue, curA, GridSize, GridSize, auxRead );

	const Vec4 postBootS = stateRead[bootCy * GridSize + bootCx];
	const Vec4 postBootA = auxRead[bootCy * GridSize + bootCx];
	const float postSnowCompaction = stateRead[snowCy * GridSize + snowCx].z;
	require( postBootS.y < initElastic * 0.10f, "Elastic deflection did not rebound" );
	require( std::abs( postBootS.x - bootCenterState.x ) < 1.e-4f, "Plastic depth drifted in dry mode" );
	require( postBootS.w < initPore * 0.35f && postBootA.y > initWater, "Darcy drainage/squeeze failed" );
	require( postSnowCompaction > initSnowCompaction + 0.10f, "Snow sintering hardening did not advance" );
	require( stateRead[80u * GridSize + 18u].x > 2.f, "Sentinel stamp missing before scroll" );

	// 3D. Zero-stall toroidal scroll by (+40, -25) cells.
	params.oldOriginCellX = params.originCellX;
	params.oldOriginCellY = params.originCellY;
	params.originCellX += 40;
	params.originCellY -= 25;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:scrollPipe];
		[enc setTexture:curS atIndex:0];
		[enc setTexture:curA atIndex:1];
		[enc setBytes:&params length:sizeof( params ) atIndex:0];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "scrollDeformationOrigin failed",
					  cmd.error );
	}
	readbackRgba16F2D( gpu, queue, curS, GridSize, GridSize, stateRead );
	require( stateRead[bootCy * GridSize + bootCx].x == postBootS.x,
			 "Toroidal scroll corrupted valid bootprint" );
	require( stateRead[80u * GridSize + 18u].x == 0.f && stateRead[80u * GridSize + 18u].w == 0.f,
			 "Toroidal scroll failed to clear newly exposed border strip" );

	// 3E. Steady-state GPU timing (post-warmup): sparse gameplay AND 100%-dense storm mode.
	params.originCellX = 0;
	params.originCellY = 0;
	clearBothFields();
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:stampPipe];
		[enc setTexture:stateA atIndex:0];
		[enc setTexture:auxA atIndex:1];
		[enc setBytes:&params length:sizeof( params ) atIndex:0];
		[enc setBuffer:stampBuf offset:0 atIndex:1];
		[enc setBuffer:maskA offset:0 atIndex:2];
		[enc setBuffer:syncA offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	curS = stateA;
	curA = auxA;
	nxtS = stateB;
	nxtA = auxB;
	curMask = maskA;
	nxtMask = maskB;
	curSync = syncA;
	nxtSync = syncB;
	double sparseUsPerStep = 0.;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		for ( int blk = 0; blk < 10; ++blk ) {
			[enc setComputePipelineState:buildIndPipe];
			[enc setBuffer:curMask offset:0 atIndex:0];
			[enc setBuffer:curSync offset:0 atIndex:1];
			[enc setBuffer:nxtMask offset:0 atIndex:2];
			[enc setBuffer:nxtSync offset:0 atIndex:3];
			[enc setBuffer:tileListBuf offset:0 atIndex:4];
			[enc setBuffer:indirectBuf offset:0 atIndex:5];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

			[enc setComputePipelineState:relaxPipe];
			[enc setTexture:curS atIndex:0];
			[enc setTexture:curA atIndex:1];
			[enc setTexture:nxtS atIndex:2];
			[enc setTexture:nxtA atIndex:3];
			[enc setBytes:&params length:sizeof( params ) atIndex:0];
			[enc setBuffer:tileListBuf offset:0 atIndex:1];
			[enc setBuffer:nxtMask offset:0 atIndex:2];
			[enc setBuffer:nxtSync offset:0 atIndex:3];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			std::swap( curS, nxtS );
			std::swap( curA, nxtA );
			std::swap( curMask, nxtMask );
			std::swap( curSync, nxtSync );
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Deformation sparse bench failed",
					  cmd.error );
		sparseUsPerStep = gpuElapsedMs( cmd ) * 1000.0 / 30.0;
	}

	DeformationParams stormP = params;
	stormP.rainWashRatePerS = 0.05f;
	prepareDeformationParams( stormP, 3u, false );
	double denseUsPerStep = 0.;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:relaxPipe];
		for ( int blk = 0; blk < 10; ++blk ) {
			[enc setTexture:curS atIndex:0];
			[enc setTexture:curA atIndex:1];
			[enc setTexture:nxtS atIndex:2];
			[enc setTexture:nxtA atIndex:3];
			[enc setBytes:&stormP length:sizeof( stormP ) atIndex:0];
			[enc setBuffer:tileListBuf offset:0 atIndex:1];
			[enc setBuffer:nxtMask offset:0 atIndex:2];
			[enc setBuffer:nxtSync offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( TilesPerAxis, TilesPerAxis, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			std::swap( curS, nxtS );
			std::swap( curA, nxtA );
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Deformation dense bench failed",
					  cmd.error );
		denseUsPerStep = gpuElapsedMs( cmd ) * 1000.0 / 30.0;
	}

	std::printf( "[Deformation GPU] plastic=%.2f mm, rimRatio=%.3f (target %.3f), fwd/back=%.2f, "
				 "elastic %.2f->%.3f mm, water %.3f->%.3f mm, snowSinter %.2f->%.2f | "
				 "GPU steady sparse=%.2f us/step, dense-storm=%.2f us/step\n",
				 double( bootCenterState.x ), actualRimRatio, expectedRimRatio,
				 rimFwd / std::max( 1.e-6, rimBack ), double( initElastic ), double( postBootS.y ),
				 double( initWater ), double( postBootA.y ), double( initSnowCompaction ),
				 double( postSnowCompaction ), sparseUsPerStep, denseUsPerStep );
}

// ===========================================================================
// 4. GPU SWE Fluid Conservation, Lake-at-Rest, Active-Tile Sleeping & Spatial Grid
// ===========================================================================
void testSweFluidAndSpatialGridGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> fgLib ) {
	using namespace engine::physics::fluids;

	id<MTLComputePipelineState> resetPipe = makePipeline( gpu, fgLib, "sweResetIndirectKernel" );
	id<MTLComputePipelineState> reducePipe = makePipeline( gpu, fgLib, "sweActiveTileReduce" );
	id<MTLComputePipelineState> fusedPipe = makePipeline( gpu, fgLib, "sweFusedStepKernel" );
	id<MTLComputePipelineState> spatialPipe = makePipeline( gpu, fgLib, "fluidBuildSpatialGridKernel" );

	// 4A. Kurganov-Tadmor well-balanced Lake-at-Rest test over bumpy cobblestones + dry island.
	{
		constexpr uint32_t W = 64u, H = 64u, cells = W * H;
		constexpr uint32_t tilesX = W / SweTileSize, tilesY = H / SweTileSize;
		std::vector<float> hInit( cells, 0.f ), zeros( cells, 0.f );
		std::vector<Vec4> bed( cells ), pore( cells, Vec4{ 0.f, 0.f, 0.f, 0.f } );
		for ( uint32_t y = 0; y < H; ++y ) {
			for ( uint32_t x = 0; x < W; ++x ) {
				const float z = 0.03f * std::sin( float( x ) * 0.35f ) * std::cos( float( y ) * 0.28f ) +
								( ( x > 26u && x < 36u && y > 26u && y < 36u ) ? 0.12f : 0.f );
				const float eta = 0.08f;
				hInit[y * W + x] = std::max( 0.f, eta - z );
				bed[y * W + x] = Vec4{ z, 0.015f, 0.f, 0.f };
			}
		}
		id<MTLBuffer> hA = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
		id<MTLBuffer> hB = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
		id<MTLBuffer> qxA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qxB = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qyA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qyB = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> bedBuf = makePrivateBufferWithBytes( gpu, queue, bed.data(), cells * sizeof( Vec4 ) );
		id<MTLBuffer> poreBuf = makePrivateBufferWithBytes( gpu, queue, pore.data(), cells * sizeof( Vec4 ) );
		std::vector<uint32_t> allActive( ( tilesX * tilesY + 31u ) / 32u, 0xFFFFFFFFu );
		id<MTLBuffer> maskBuf =
			makePrivateBufferWithBytes( gpu, queue, allActive.data(), allActive.size() * sizeof( uint32_t ) );
		id<MTLBuffer> listBuf = makePrivateBuffer( gpu, tilesX * tilesY * sizeof( uint32_t ) );
		id<MTLBuffer> splashBuf = makePrivateBuffer( gpu, 64 * sizeof( FoamSplashEvent ) );
		uint32_t zeroU = 0u;
		id<MTLBuffer> splashCountBuf = makePrivateBufferWithBytes( gpu, queue, &zeroU, sizeof( uint32_t ) );

		SweParams sp{ W,	  H,   tilesX, tilesY, 0.25f, 0.005f, 9.80665f, 0.f, 0.f, 0.f,
					  1.e-6f, 0.f, 1.e-5f, 1.e-5f, 0.5f,  100.f,  0.f,		0.f, 0u,  0u };
		auto advance = [&]( int steps ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			[enc setComputePipelineState:fusedPipe];
			for ( int s = 0; s < steps; ++s ) {
				[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
				[enc setBuffer:hA offset:0 atIndex:1];
				[enc setBuffer:qxA offset:0 atIndex:2];
				[enc setBuffer:qyA offset:0 atIndex:3];
				[enc setBuffer:bedBuf offset:0 atIndex:4];
				[enc setBuffer:hB offset:0 atIndex:5];
				[enc setBuffer:qxB offset:0 atIndex:6];
				[enc setBuffer:qyB offset:0 atIndex:7];
				[enc setBuffer:poreBuf offset:0 atIndex:8];
				[enc setBuffer:maskBuf offset:0 atIndex:9];
				[enc setBuffer:listBuf offset:0 atIndex:10];
				[enc setBuffer:splashBuf offset:0 atIndex:11];
				[enc setBuffer:splashCountBuf offset:0 atIndex:12];
				[enc dispatchThreadgroups:MTLSizeMake( tilesX, tilesY, 1 )
					threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
				std::swap( hA, hB );
				std::swap( qxA, qxB );
				std::swap( qyA, qyB );
			}
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "SWE uniform grid dispatch failed",
						  cmd.error );
		};
		advance( 20 );
		std::vector<float> hOut( cells ), qxOut( cells ), qyOut( cells );
		readbackPrivateBuffer( gpu, queue, hA, hOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, qxA, qxOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, qyA, qyOut.data(), cells * sizeof( float ) );
		float maxLakeErr = 0.f, maxLakeQ = 0.f;
		for ( uint32_t i = 0; i < cells; ++i ) {
			maxLakeErr = std::max( maxLakeErr, std::abs( hOut[i] - hInit[i] ) );
			maxLakeQ = std::max( { maxLakeQ, std::abs( qxOut[i] ), std::abs( qyOut[i] ) } );
		}
		require( maxLakeErr < 1.e-5f && maxLakeQ < 1.e-5f, "Kurganov-Tadmor lake-at-rest equilibrium broken" );

		// On a plane with constant depth, the free surface has the bed slope.
		// From rest the exact pressure impulse in a full cell is -dt g h grad(eta),
		// even across an internal tile seam. Also test a sloping free surface on
		// a level bed, and a still lake above a tilted bed. Binary grade increments
		// keep the represented difference identical in all these controls.
		unsigned badSlopes = 0;
		constexpr int grades[][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 },  { 0, -1 },
									  { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
		double maxRelative = 0., peakRest = 0.;
		auto resetPlane = [&] {
			hA = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
			qxA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
			qyA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
			bedBuf = makePrivateBufferWithBytes( gpu, queue, bed.data(), cells * sizeof( Vec4 ) );
			poreBuf = makePrivateBufferWithBytes( gpu, queue, pore.data(), cells * sizeof( Vec4 ) );
		};
		auto readPlane = [&] {
			readbackPrivateBuffer( gpu, queue, hA, hOut.data(), cells * sizeof( float ) );
			readbackPrivateBuffer( gpu, queue, qxA, qxOut.data(), cells * sizeof( float ) );
			readbackPrivateBuffer( gpu, queue, qyA, qyOut.data(), cells * sizeof( float ) );
		};
		constexpr float films[]{ .001f, .00025f, .0001001f, .0001f, .0000999f, .00004f, .00004f };
		const float pitch = sp.dxM;
		for ( int mode = 0; mode < 10; ++mode ) {
			// Scale x and z together. At 40 microns, measure a displacement
			// larger than the rounding in repeated 32-bit inventory writes.
			sp.dxM = mode == 9 ? .25f * pitch : pitch;
			for ( const auto& grade : grades ) {
				const float dz = mode == 1 || mode == 2 ? 1.f / 1024.f : sp.dxM / 64.f;
				for ( uint32_t y = 0; y < H; ++y )
					for ( uint32_t x = 0; x < W; ++x ) {
						const auto i = y * W + x;
						const float z = dz * ( grade[0] * ( 32 - int( x ) ) + grade[1] * ( 32 - int( y ) ) );
						hInit[i] = mode >= 3   ? films[mode - 3]
								   : mode == 0 ? 0.01f
											   : 0.125f + ( mode == 1 ? z : -z );
						bed[i] = Vec4{ mode == 1 ? 0.f : z, 0.015f, 0.f, 0.f };
					}
				resetPlane();
				advance( 1 );
				readPlane();
				for ( uint32_t y = 2; y + 2 < H; ++y )
					for ( uint32_t x = 2; x + 2 < W; ++x ) {
						const auto i = y * W + x;
						const double h = hInit[i];
						const double a = qxOut[i], b = qyOut[i], q = std::hypot( a, b );
						double impulse = mode == 2 ? 0. : sp.dtS * double( sp.gravityMps2 ) * h * dz / sp.dxM;
						const double viscous = 3. * sp.viscosityM2S / ( h * h );
						const double form = sp.gravityMps2 * bed[i].y * bed[i].y * q / std::pow( h, 7. / 3. );
						const double scale = 1. + sp.dtS * std::max( viscous, form );
						const double err =
							std::hypot( a * scale - impulse * grade[0], b * scale - impulse * grade[1] );
						if ( mode == 2 )
							peakRest = std::max( peakRest, q );
						else
							maxRelative = std::max( maxRelative, err / impulse );
						badSlopes += !std::isfinite( err ) || err > ( mode == 2 ? 1.e-9 : impulse * 2.e-4 ) ||
									 !std::isfinite( hOut[i] ) || std::abs( hOut[i] - h ) > 1.e-7;
					}
				if ( mode >= 3 && ( !grade[0] || !grade[1] ) ) {
					// The walls cannot affect the middle of this uniform reach
					// in two seconds. Compare the two *inventories* with the
					// pressure / viscous / Manning solution at the mid-face.
					const double h = hInit.front(), dt = sp.dtS;
					const double force = h * sp.gravityMps2 * dz / sp.dxM;
					const double viscous = 3. * sp.viscosityM2S / ( h * h );
					const double form = sp.gravityMps2 * bed[0].y * bed[0].y / std::pow( h, 7. / 3. );
					double q = 0., expected = 0.;
					for ( int step = 0; step < 400; ++step ) {
						expected += dt * q * sp.dxM * W;
						const double next = q + dt * force;
						q = std::min( next / ( 1. + dt * viscous ),
									  2. * next / ( 1. + std::sqrt( 1. + 4. * dt * next * form ) ) );
					}
					advance( 399 );
					readPlane();
					double up = 0., down = 0.;
					for ( uint32_t y = 0; y < H; ++y )
						for ( uint32_t x = 0; x < W; ++x ) {
							const double layer = hOut[y * W + x];
							badSlopes += !std::isfinite( layer ) || layer < 0.;
							const bool high = grade[0] ? ( ( x < W / 2 ) == ( grade[0] > 0 ) )
													   : ( ( y < H / 2 ) == ( grade[1] > 0 ) );
							( high ? up : down ) += ( layer - h ) * sp.dxM * sp.dxM;
						}
					std::printf(
						"[SWE transfer] %.6g mm heading %d %d measured %.8g m3 expected %.8g balance %.8g\n",
						h * 1000., grade[0], grade[1], down, expected, up + down );
					const auto mid = W * ( H / 2 ) + W / 2;
					const double current = grade[0] * qxOut[mid] + grade[1] * qyOut[mid];
					// Report both pitches for the 40-micron film. Half-domain
					// inventories consist of individually rounded FP32 samples.
					// Bound their resolution by one ULP per sample. The flux
					// check at the internal face is independent of this sum.
					const double ulp = double( std::nextafter( float( h ), 1.f ) ) - h;
					const double area = double( sp.dxM ) * sp.dxM * cells / 2;
					const double resolution = area * ulp;
					const double tolerance = std::max( .002 * expected, resolution );
					badSlopes += !std::isfinite( current ) || std::abs( current - q ) > .0001 * q ||
								 !std::isfinite( up + down ) ||
								 std::abs( up + down ) > 1.e-5 * h * cells * sp.dxM * sp.dxM ||
								 std::abs( down - expected ) > tolerance ||
								 std::abs( up + expected ) > tolerance;
				}
				if ( mode == 0 && grade[0] == 1 && !grade[1] ) {
					// Continue the 16 m street for eight seconds, no rainfall or sink.
					// Inventory includes both walls and all internal tile boundaries.
					advance( 1599 );
					readPlane();
					double volume = 0., lower = 0., upper = 0.;
					for ( uint32_t i = 0; i < cells; ++i ) {
						badSlopes += !std::isfinite( hOut[i] ) || hOut[i] < 0.f;
						volume += hOut[i];
						if ( i % W >= W - 10u )
							lower += hOut[i];
						if ( i % W < 10u )
							upper += hOut[i];
					}
					const double change = volume / ( cells * double( hInit.front() ) ) - 1.;
					std::printf( "[SWE slope] 8s mass error %.8g, upper10 %.8g lower10 %.8g m per row\n",
								 change, upper / H, lower / H );
					badSlopes += std::abs( change ) > 1.e-5 || lower / H < .12 || upper / H >= .095;
				}
			}
		}
		sp.dxM = pitch;
		std::printf( "[SWE planes] 8 directions x 10 surfaces, impulse err %.8g, lake %.8g, failed=%u\n",
					 maxRelative, peakRest, badSlopes );
		require( !badSlopes, "Resolved slope lost gravity or broke lake/mass balance" );
		// At a real ledge the dry downslope patch must remain dry. Repeat
		// across an internal workgroup boundary, then remove just the ledge.
		double leastCrossing = 1.e9, worstLeak = 0., worstBalance = 0.;
		unsigned cases = 0;
		const auto spacing = sp.dxM;
		for ( float dx : { .0625f, .125f, .25f, .5f } ) {
			sp.dxM = dx;
			for ( const auto& grade : grades ) {
				if ( grade[0] && grade[1] )
					continue;
				auto ordinal = [&]( uint32_t i ) {
					const uint32_t index = grade[0] ? i % W : i / W;
					return grade[0] + grade[1] > 0 ? index : W - 1u - index;
				};
				for ( bool barrier : { false, true } ) {
					constexpr float layerM = .001f;
					for ( uint32_t i = 0; i < cells; ++i ) {
						const auto u = ordinal( i );
						hInit[i] = u < W / 2 ? layerM : 0.f;
						const float z = barrier && u == W / 2 ? dx * W / 64.f : dx * ( 32.f - u ) / 64.f;
						bed[i] = Vec4{ z, .015f, 0.f, 0.f };
					}
					resetPlane();
					advance( 400 );
					readPlane();
					double sum = 0., moved = 0.;
					for ( uint32_t i = 0; i < cells; ++i ) {
						require( std::isfinite( hOut[i] ) && hOut[i] >= 0.f && std::isfinite( qxOut[i] ) &&
									 std::isfinite( qyOut[i] ),
								 "Invalid SWE state near a wetting front" );
						sum += hOut[i] - hInit[i];
						if ( ordinal( i ) >= W / 2 )
							moved += hOut[i];
					}
					const double crossed = moved * dx / W;
					if ( barrier )
						worstLeak = std::max( worstLeak, crossed );
					else
						leastCrossing = std::min( leastCrossing, crossed );
					worstBalance = std::max( worstBalance, std::abs( sum ) / ( cells / 2 * double( layerM ) ) );
					++cases;
				}
			}
		}
		sp.dxM = spacing;
		std::printf( "[SWE ledges] %u signed faces, 4 pitches, open %.8g m2 or more, closed %.8g m2, relative "
					 "mass error %.9g\n",
					 cases, leastCrossing, worstLeak, worstBalance );
		require( cases == 32 && leastCrossing > 1.e-6 && worstLeak == 0. && worstBalance < 1.e-5,
				 "Terrain reconstruction stalled a front or crossed a dry ledge" );
		// The interior of each 8x8 square is uniform, so both face differences
		// vanish for one step. Rotate the same inflow through eight headings.
		constexpr float depths[]{ .00004f, .0004f, .00065f, .0012f, .0025f, .005f, .016f, .05f };
		constexpr float speeds[]{ .002f, .024f, .15f, .65f, .4f, .95f, .8f, 1.25f };
		constexpr float roughness[][8]{ { .009f, .012f, .028f, .044f, .024f, .045f, .06f, .04f },
										{},
										{ .005f, .005f, .005f, .005f, .005f, .005f, .005f, .005f },
										{ .008f, .008f, .008f, .008f, .008f, .008f, .008f, .008f } };
		std::vector<float> qxIn( cells ), qyIn( cells );
		// The smooth limit, two sides of a former internal cutoff, and the
		// original band of rough surfaces all obey the same drag equation.
		unsigned dragErrors = 0;
		for ( const auto& series : roughness ) {
			for ( uint32_t y = 0; y < H; ++y )
				for ( uint32_t x = 0; x < W; ++x ) {
					const auto t = y / SweTileSize, i = y * W + x;
					const double phi = 2.399963229728653 * double( x / SweTileSize );
					hInit[i] = depths[t];
					qxIn[i] = float( depths[t] * speeds[t] * std::cos( phi ) );
					qyIn[i] = float( depths[t] * speeds[t] * std::sin( phi ) );
					bed[i] = Vec4{ 0.f, series[t], 0.f, 0.f };
				}
			hA = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
			qxA = makePrivateBufferWithBytes( gpu, queue, qxIn.data(), cells * sizeof( float ) );
			qyA = makePrivateBufferWithBytes( gpu, queue, qyIn.data(), cells * sizeof( float ) );
			bedBuf = makePrivateBufferWithBytes( gpu, queue, bed.data(), cells * sizeof( Vec4 ) );
			poreBuf = makePrivateBufferWithBytes( gpu, queue, pore.data(), cells * sizeof( Vec4 ) );
			advance( 1 );
			readbackPrivateBuffer( gpu, queue, hA, hOut.data(), cells * sizeof( float ) );
			readbackPrivateBuffer( gpu, queue, qxA, qxOut.data(), cells * sizeof( float ) );
			readbackPrivateBuffer( gpu, queue, qyA, qyOut.data(), cells * sizeof( float ) );
			double largest = 0., deflection = 0., axial = 0.;
			unsigned fails = 0;
			for ( uint32_t y = 4; y < H; y += 8 )
				for ( uint32_t x = 4; x < W; x += 8 ) {
					const auto i = y * W + x;
					const double qx = qxIn[i], qy = qyIn[i], q = std::hypot( qx, qy ), h = hInit[i],
								 n = bed[i].y;
					// Independent residual bisection, including the viscous limit.
					double low = 0., high = q;
					for ( int iter = 0; iter < 64; ++iter ) {
						const double z = .5 * ( low + high );
						const double linear = 3. * sp.viscosityM2S * z / ( h * h );
						const double rough = sp.gravityMps2 * n * n * z * z / std::pow( h, 7. / 3. );
						if ( z + sp.dtS * std::max( linear, rough ) > q )
							high = z;
						else
							low = z;
					}
					const double a = qxOut[i], b = qyOut[i];
					const double error = std::hypot( a - qx * ( low / q ), b - qy * ( low / q ) ) / q;
					const double turn = std::abs( qx * b - qy * a ) / ( q * q );
					require( std::isfinite( error ) && hOut[i] == hInit[i] &&
								 std::hypot( a, b ) <= q * ( 1. + 1.e-6 ),
							 "Uniform film gained water or kinetic energy" );
					largest = std::max( largest, error );
					deflection = std::max( deflection, turn );
					if ( x == 4 )
						axial = std::max( axial, error );
					fails += error > 3.e-6;
				}
			std::fprintf( stderr, "Uniform drag 64 failures=%u peak=%.9g turn=%.9g axial=%.9g\n", fails,
						  largest, deflection, axial );
			dragErrors += fails;
		}
		require( !dragErrors, "SWE drag does not match supplied bed or flow direction" );
		// A porous bed takes the horizontal momentum carried by the
		// absorbed water. Otherwise reducing liquid mass can add energy
		// to a uniform current even without a pressure gradient or wind.
		constexpr float drainFraction[]{ 0.f, .01f, .25f, .5f, .75f, .95f, 1.1f, .95f };
		for ( uint32_t y = 0; y < H; ++y )
			for ( uint32_t x = 0; x < W; ++x ) {
				const auto t = y / SweTileSize, i = y * W + x;
				const double phi = 2.399963229728653 * double( x / SweTileSize );
				hInit[i] = .006f;
				qxIn[i] = float( hInit[i] * .35 * std::cos( phi ) );
				qyIn[i] = float( hInit[i] * .35 * std::sin( phi ) );
				bed[i] = Vec4{ 0, .015f, .5f, drainFraction[t] * hInit[i] / sp.dtS };
				pore[i] = Vec4{ t == 7u ? .006f : 0.f, 0, 0, 0 };
			}
		hA = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
		qxA = makePrivateBufferWithBytes( gpu, queue, qxIn.data(), cells * sizeof( float ) );
		qyA = makePrivateBufferWithBytes( gpu, queue, qyIn.data(), cells * sizeof( float ) );
		bedBuf = makePrivateBufferWithBytes( gpu, queue, bed.data(), cells * sizeof( Vec4 ) );
		poreBuf = makePrivateBufferWithBytes( gpu, queue, pore.data(), cells * sizeof( Vec4 ) );
		advance( 1 );
		std::vector<Vec4> afterPore( cells );
		readbackPrivateBuffer( gpu, queue, hA, hOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, qxA, qxOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, qyA, qyOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, poreBuf, afterPore.data(), cells * sizeof( Vec4 ) );
		double maxRatio = 0., atHalf = 0., maxResidual = 0.;
		unsigned errors = 0, controls = 0;
		for ( uint32_t y = 4; y < H; y += 8 )
			for ( uint32_t x = 4; x < W; x += 8 ) {
				const auto i = y * W + x, row = y / 8;
				double held = std::min(
					{ double( hInit[i] ), double( bed[i].w ) * sp.dtS, .015 * bed[i].z - pore[i].x } );
				double flow = std::hypot( double( qxIn[i] ), double( qyIn[i] ) );
				double remaining = std::hypot( double( qxOut[i] ), double( qyOut[i] ) );
				double h = hOut[i];
				require( std::isfinite( h + remaining ) && h >= 0 && std::abs( h + held - hInit[i] ) < 2e-9 &&
							 std::abs( afterPore[i].x - pore[i].x - held ) < 2e-9,
						 "SWE infiltration debit incorrect" );
				if ( h <= 1.e-6 ) {
					require( remaining == 0, "Dry film carried through momentum" );
					++controls;
					continue;
				}
				double viscous = 3. * sp.viscosityM2S * remaining / ( h * h );
				double friction = sp.gravityMps2 * double( bed[i].y ) * bed[i].y * remaining * remaining /
								  std::pow( h, 7. / 3. );
				double residual =
					std::abs( remaining + sp.dtS * std::max( viscous, friction ) - flow * h / hInit[i] ) / flow;
				double ratio = remaining * remaining * hInit[i] / ( flow * flow * h );
				maxResidual = std::max( maxResidual, residual );
				maxRatio = std::max( maxRatio, ratio );
				if ( row == 3 )
					atHalf = std::max( atHalf, ratio );
				if ( !row && residual < 3.e-6 )
					++controls;
				errors += residual > 3.e-6 || ratio > 1.000001;
			}
		std::fprintf( stderr,
					  "SWE uptake failures=%u controls=%u peakEnergyRatio=%.8g halfRatio=%.8g residual=%.8g\n",
					  errors, controls, maxRatio, atHalf, maxResidual );
		require( controls == 16u && !errors, "SWE added kinetic energy during absorption" );
	}

	// 4B. 128x128 Sparse Active-Tile Indirect Dispatch + Exact Mass Conservation (<1e-5) + Splash Emission.
	{
		constexpr uint32_t W = 128u, H = 128u, cells = W * H;
		constexpr uint32_t tilesX = W / SweTileSize, tilesY = H / SweTileSize, totalTiles = tilesX * tilesY;
		std::vector<float> hInit( cells, 0.f ), zeros( cells, 0.f );
		std::vector<Vec4> bed( cells, Vec4{ 0.f, 0.014f, 0.08f, 2.e-6f } );
		std::vector<Vec4> pore( cells, Vec4{ 0.f, 0.f, 0.f, 0.f } );

		double initVolM3 = 0.;
		const float dx = 0.20f;
		for ( uint32_t y = 52u; y < 76u; ++y ) {
			for ( uint32_t x = 52u; x < 76u; ++x ) {
				const float rx = float( int( x ) - 64 ), ry = float( int( y ) - 64 );
				const float r2 = rx * rx + ry * ry;
				const float h = 0.06f * std::exp( -r2 / 28.f );
				if ( h > 1.e-4f ) {
					hInit[y * W + x] = h;
					initVolM3 += double( h ) * double( dx * dx );
				}
			}
		}

		const size_t maskWords = ( totalTiles + 31u ) / 32u;
		std::vector<uint32_t> zeroMask( maskWords, 0u );
		id<MTLBuffer> hA = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
		id<MTLBuffer> hB = makePrivateBufferWithBytes( gpu, queue, hInit.data(), cells * sizeof( float ) );
		id<MTLBuffer> qxA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qxB = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qyA = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> qyB = makePrivateBufferWithBytes( gpu, queue, zeros.data(), cells * sizeof( float ) );
		id<MTLBuffer> bedBuf = makePrivateBufferWithBytes( gpu, queue, bed.data(), cells * sizeof( Vec4 ) );
		id<MTLBuffer> poreBuf = makePrivateBufferWithBytes( gpu, queue, pore.data(), cells * sizeof( Vec4 ) );
		id<MTLBuffer> maskA =
			makePrivateBufferWithBytes( gpu, queue, zeroMask.data(), maskWords * sizeof( uint32_t ) );
		id<MTLBuffer> maskB =
			makePrivateBufferWithBytes( gpu, queue, zeroMask.data(), maskWords * sizeof( uint32_t ) );
		id<MTLBuffer> listBuf = makePrivateBuffer( gpu, totalTiles * sizeof( uint32_t ) );
		id<MTLBuffer> indirectBuf = makePrivateBuffer( gpu, sizeof( SweActiveIndirect ) );
		id<MTLBuffer> splashBuf = makePrivateBuffer( gpu, 1024 * sizeof( FoamSplashEvent ) );
		uint32_t zeroU = 0u;
		id<MTLBuffer> splashCountBuf = makePrivateBufferWithBytes( gpu, queue, &zeroU, sizeof( uint32_t ) );

		SweParams sp{ W,	  H,	 tilesX, tilesY, dx,   0.008f, 9.80665f, 0.f, 0.f, 0.f,
					  1.e-6f, 0.08f, 1.e-5f, 1.e-5f, 0.4f, 0.04f,  0.f,		 0.f, 1u,  1024u };

		auto active = [&]( id<MTLComputeCommandEncoder> enc, const SweParams& p, id<MTLBuffer> height,
						   id<MTLBuffer> qx, id<MTLBuffer> qy ) {
			[enc setComputePipelineState:resetPipe];
			[enc setBytes:&p length:sizeof( p ) atIndex:0];
			[enc setBuffer:maskB offset:0 atIndex:1];
			[enc setBuffer:indirectBuf offset:0 atIndex:2];
			[enc dispatchThreads:MTLSizeMake( std::max<size_t>( 32u, maskWords ), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

			[enc setComputePipelineState:reducePipe];
			[enc setBytes:&p length:sizeof( p ) atIndex:0];
			[enc setBuffer:height offset:0 atIndex:1];
			[enc setBuffer:qx offset:0 atIndex:2];
			[enc setBuffer:qy offset:0 atIndex:3];
			[enc setBuffer:poreBuf offset:0 atIndex:4];
			[enc setBuffer:maskA offset:0 atIndex:5];
			[enc setBuffer:maskB offset:0 atIndex:6];
			[enc setBuffer:listBuf offset:0 atIndex:7];
			[enc setBuffer:indirectBuf offset:0 atIndex:8];
			[enc dispatchThreadgroups:MTLSizeMake( tilesX, tilesY, 1 )
				threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		};

		// A film below the depth threshold may still be moving. Launch the
		// same sparse reduction and check the exact halo, including signed
		// and diagonal currents at two depths. Neither input mask is swapped.
		{
			SweParams film = sp;
			film.wakeDepthTolM = .0005f;
			film.wakeSpeedTolMps = .01f;
			std::vector<float> depth( cells ), x( cells ), y( cells );
			auto put = [&]( unsigned i, unsigned j, float h, float u, float v ) {
				auto k = i + W * j;
				depth[k] = h;
				x[k] = h * u;
				y[k] = h * v;
			};
			put( 0, 0, .0004f, .008f, -.008f );
			put( 27, 11, .0006f, 0, 0 );
			put( 51, 11, .0004f, 0, 0 );
			put( 75, 11, .00025f, .006f, -.006f );
			put( 99, 11, .0004f, .025f, 0 );
			put( 11, 35, .00005f, -.025f, 0 );
			put( 35, 35, .0004f, .008f, -.008f );
			put( 64, 35, .0004f, .013f, 0 );
			put( 96, 32, .0004f, 0, -.013f );
			x[11 + W * 59] = .00001f; // Clear a residual discharge in a dry cell.
			auto buffer = [&]( const auto& v ) {
				return makePrivateBufferWithBytes( gpu, queue, v.data(), v.size() * sizeof( float ) );
			};
			auto hBuf = buffer( depth ), xBuf = buffer( x ), yBuf = buffer( y );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			active( enc, film, hBuf, xBuf, yBuf );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "SWE thin-film reduction", cmd.error );
			std::vector<uint32_t> actual( maskWords ), expected( maskWords );
			readbackPrivateBuffer( gpu, queue, maskB, actual.data(), maskWords * sizeof( uint32_t ) );
			static_assert( SweTileSize == 8u && tilesX == 16u );
			for ( auto t : { 0u, 19u, 28u, 65u, 68u, 71u, 72u, 59u, 60u, 75u, 76u, 113u } )
				expected[t >> 5u] |= 1u << ( t & 31u );
			require( actual == expected, "SWE velocity, depth or wet tile halo mismatch" );
		}

		auto encodeSweStep = [&]( id<MTLComputeCommandEncoder> enc ) {
			active( enc, sp, hA, qxA, qyA );

			[enc setComputePipelineState:fusedPipe];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
			[enc setBuffer:hA offset:0 atIndex:1];
			[enc setBuffer:qxA offset:0 atIndex:2];
			[enc setBuffer:qyA offset:0 atIndex:3];
			[enc setBuffer:bedBuf offset:0 atIndex:4];
			[enc setBuffer:hB offset:0 atIndex:5];
			[enc setBuffer:qxB offset:0 atIndex:6];
			[enc setBuffer:qyB offset:0 atIndex:7];
			[enc setBuffer:poreBuf offset:0 atIndex:8];
			[enc setBuffer:maskB offset:0 atIndex:9];
			[enc setBuffer:listBuf offset:0 atIndex:10];
			[enc setBuffer:splashBuf offset:0 atIndex:11];
			[enc setBuffer:splashCountBuf offset:0 atIndex:12];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectBuf
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];

			std::swap( hA, hB );
			std::swap( qxA, qxB );
			std::swap( qyA, qyB );
			std::swap( maskA, maskB );
		};

		// Step 0 for active-tile verification + warmup, then remaining 49 steps in ONE command buffer.
		{
			id<MTLCommandBuffer> cmd0 = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc0 = [cmd0 computeCommandEncoder];
			encodeSweStep( enc0 );
			[enc0 endEncoding];
			[cmd0 commit];
			[cmd0 waitUntilCompleted];
			requireMetal( cmd0.status == MTLCommandBufferStatusCompleted, "SWE step 0 failed", cmd0.error );
		}
		SweActiveIndirect step0Ind{};
		readbackPrivateBuffer( gpu, queue, indirectBuf, &step0Ind, sizeof( step0Ind ) );
		const uint32_t firstActiveTiles = step0Ind.activeTileCount;

		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			for ( int step = 1; step < 50; ++step )
				encodeSweStep( enc );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "SWE sparse steps failed", cmd.error );
		}

		std::vector<float> hOut( cells );
		std::vector<Vec4> poreOut( cells );
		uint32_t emittedSplashes = 0u;
		readbackPrivateBuffer( gpu, queue, hA, hOut.data(), cells * sizeof( float ) );
		readbackPrivateBuffer( gpu, queue, poreBuf, poreOut.data(), cells * sizeof( Vec4 ) );
		readbackPrivateBuffer( gpu, queue, splashCountBuf, &emittedSplashes, sizeof( uint32_t ) );

		double finalVolM3 = 0., poreVolM3 = 0.;
		for ( uint32_t i = 0; i < cells; ++i ) {
			require( hOut[i] >= 0.f && std::isfinite( hOut[i] ), "Negative or NaN SWE depth" );
			finalVolM3 += double( hOut[i] ) * double( dx * dx );
			poreVolM3 += double( poreOut[i].x ) * double( dx * dx );
		}
		const double totalFinalM3 = finalVolM3 + poreVolM3;
		const double massRelErr = std::abs( totalFinalM3 - initVolM3 ) / std::max( 1.e-12, initVolM3 );
		require( firstActiveTiles > 0u && firstActiveTiles < totalTiles / 4u,
				 "Active-tile sleeping did not skip dry tiles" );
		require( massRelErr < 1.e-5, "SWE mass conservation error exceeded 1e-5" );
		require( poreVolM3 > 0., "Porous infiltration did not couple to SWE substrate" );

		// Steady-state 50-step single-CB GPU benchmark (post-warmup, zero CPU sync or blits inside).
		uploadToPrivateBuffer( gpu, queue, hA, hInit.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, hB, hInit.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, qxA, zeros.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, qxB, zeros.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, qyA, zeros.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, qyB, zeros.data(), cells * sizeof( float ) );
		uploadToPrivateBuffer( gpu, queue, poreBuf, pore.data(), cells * sizeof( Vec4 ) );
		uploadToPrivateBuffer( gpu, queue, maskA, zeroMask.data(), maskWords * sizeof( uint32_t ) );
		uploadToPrivateBuffer( gpu, queue, maskB, zeroMask.data(), maskWords * sizeof( uint32_t ) );
		uploadToPrivateBuffer( gpu, queue, splashCountBuf, &zeroU, sizeof( uint32_t ) );

		id<MTLCommandBuffer> cmdBench = [queue commandBuffer];
		id<MTLComputeCommandEncoder> encBench = [cmdBench computeCommandEncoder];
		for ( int step = 0; step < 50; ++step )
			encodeSweStep( encBench );
		[encBench endEncoding];
		[cmdBench commit];
		[cmdBench waitUntilCompleted];
		requireMetal( cmdBench.status == MTLCommandBufferStatusCompleted, "SWE bench failed", cmdBench.error );
		const double swe50GpuMs = gpuElapsedMs( cmdBench );

		std::printf( "[SWE GPU 128x128] lakeAtRest=OK, activeTiles=%u/%u (%.1f%% skipped), massRelErr=%.2e, "
					 "infil=%.4f L, splashes=%u, steady GPU 50-steps=%.3f ms (%.4f ms/step)\n",
					 firstActiveTiles, totalTiles,
					 100. * double( totalTiles - firstActiveTiles ) / double( totalTiles ), massRelErr,
					 poreVolM3 * 1000., emittedSplashes, swe50GpuMs, swe50GpuMs / 50.0 );
		// A sleeping tile is on both sides of the ping-pong. Synchronization
		// must not reapply pore uptake or move a second parcel, and an open
		// face needs two participating volumes in the same step.
		sp.wakeDepthTolM = .0005f;
		sp.wakeSpeedTolMps = .01f;
		sp.vorticityEps = 0;
		sp.maxSplashEvents = 0;
		unsigned mismatches = 0;
		auto exchange = [&]( unsigned steps, int dxFace, int dyFace, float edge, float rain ) {
			std::vector<float> depth( cells ), q( cells ), out( cells ), other( cells ), current( cells ),
				old( cells );
			std::vector<Vec4> terrain( cells, Vec4{ 0, .02f, 0, 0 } ), stores( cells );
			std::vector<uint32_t> previous( maskWords );
			sp.rainRateMps = rain;
			const bool retire = !dxFace && !dyFace && !rain;
			const unsigned at = 27 + W * 27;
			const unsigned i = dxFace > 0 ? 15 : dxFace < 0 ? 8 : 11;
			const unsigned j = dyFace > 0 ? 15 : dyFace < 0 ? 8 : 11;
			const unsigned next = unsigned( int( i + W * j ) + dxFace + int( W ) * dyFace );
			if ( retire ) {
				depth[at] = .0004f;
				q[at] = depth[at] * .002f;
				terrain[at] = Vec4{ 0, .02f, .2f, .001f };
				const unsigned tile = 3 + 3 * tilesX;
				previous[tile / 32u] |= 1u << ( tile % 32u );
			} else if ( !rain ) {
				depth[11 + 11 * W] = .002f;
				depth[i + W * j] = edge;
			}
			auto upload = [&]( const auto& v ) {
				return makePrivateBufferWithBytes( gpu, queue, v.data(), v.size() * sizeof( v[0] ) );
			};
			hA = upload( depth );
			hB = upload( retire ? zeros : depth );
			qxA = upload( q );
			qxB = upload( zeros );
			qyA = upload( zeros );
			qyB = upload( zeros );
			maskA = upload( previous );
			maskB = upload( zeroMask );
			bedBuf = upload( terrain );
			poreBuf = upload( stores );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			for ( unsigned k = 0; k < steps; ++k )
				encodeSweStep( enc );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "SWE sparse frontier", cmd.error );
			auto fetch = [&]( id<MTLBuffer> b, auto& v ) {
				readbackPrivateBuffer( gpu, queue, b, v.data(), v.size() * sizeof( v[0] ) );
			};
			fetch( hA, out );
			fetch( poreBuf, stores );
			double error = -double( sp.rainRateMps ) * sp.dtS * steps * cells;
			for ( unsigned k = 0; k < cells; ++k )
				error += double( out[k] ) - depth[k] + stores[k].x;
			bool ok = std::abs( error ) < ( rain ? 1.e-12 : 1.e-9 );
			if ( retire ) {
				fetch( hB, other );
				fetch( qxA, current );
				fetch( qxB, old );
				ok &= out == depth && other == depth && current == q && old == q && stores[at].x == 0.f;
			} else if ( rain ) {
				for ( float d : out )
					ok &= std::abs( d - sp.rainRateMps * sp.dtS ) < 1.e-16f;
			} else {
				ok &= ( edge > sp.wakeDepthTolM ? out[next] > 0 : out[next] == 0 );
			}
			std::fprintf( stderr,
						  "[SWE boundary] steps=%u direction=%d,%d h=%.8g rain=%.4g dM_m3=%.10g next=%.10g "
						  "pore=%.10g pass=%u\n",
						  steps, dxFace, dyFace, edge, rain, error * dx * dx, out[next], stores[at].x,
						  unsigned( ok ) );
			mismatches += !ok;
		};
		for ( unsigned n : { 1u, 2u, 3u } )
			exchange( n, 0, 0, 0, 0 );
		for ( int sign : { -1, 1 } )
			for ( float edge : { .0004f, .0006f } ) {
				exchange( 1, sign, 0, edge, 0 );
				exchange( 1, 0, sign, edge, 0 );
			}
		exchange( 1, 0, 0, 0, 5.e-10f );
		require( !mismatches, "SWE sparse mass, retirement or drizzle changed" );
	}

	// 4C. GPU Spatial Acceleration Grid (FluidSpatialCell) exactness vs brute-force AABB check.
	{
		constexpr uint32_t GW = 32u, GH = 32u;
		std::vector<FluidReachBounds> reaches( 16 );
		for ( uint32_t i = 0; i < 16u; ++i ) {
			const float x0 = float( ( i * 317u ) % 2400u );
			const float y0 = float( ( i * 521u ) % 2400u );
			reaches[i] = { Vec4{ x0, y0, x0 + 380.f, y0 + 290.f },
						   Vec4{ -10.f + float( i ), float( i ), float( i ), 1.f } };
		}
		FluidSpatialGridParams gp{ 0.f, 0.f, 1.f / 100.f, 0.f, GW, GH, 16u, 0u };
		id<MTLBuffer> rBuf = [gpu newBufferWithBytes:reaches.data()
											  length:reaches.size() * sizeof( FluidReachBounds )
											 options:MTLResourceStorageModeShared];
		id<MTLBuffer> cBuf = [gpu newBufferWithLength:GW * GH * sizeof( FluidSpatialCell )
											  options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:spatialPipe];
		[enc setBytes:&gp length:sizeof( gp ) atIndex:0];
		[enc setBuffer:rBuf offset:0 atIndex:1];
		[enc setBuffer:cBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( GW, GH, 1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "fluidBuildSpatialGridKernel failed",
					  cmd.error );

		const auto* cells = static_cast<const FluidSpatialCell*>( cBuf.contents );
		for ( uint32_t y = 0; y < GH; ++y ) {
			for ( uint32_t x = 0; x < GW; ++x ) {
				const Vec2 pt{ float( x ) * 100.f + 50.f, float( y ) * 100.f + 50.f };
				const auto cell = fluidSpatialLookup( cells, gp, pt );
				uint32_t expectedMask = 0u;
				uint16_t expectedCnt = 0u;
				for ( uint32_t i = 0; i < 16u; ++i ) {
					const auto& r = reaches[i];
					if ( r.minMaxXyCm.z >= float( x ) * 100.f && r.minMaxXyCm.x <= float( x + 1u ) * 100.f &&
						 r.minMaxXyCm.w >= float( y ) * 100.f && r.minMaxXyCm.y <= float( y + 1u ) * 100.f ) {
						expectedMask |= ( 1u << i );
						++expectedCnt;
					}
				}
				require( cell.reachMask == expectedMask && cell.reachCount == expectedCnt,
						 "FluidSpatialCell GPU/CPU lookup mismatch" );
			}
		}
		std::printf( "[FluidSpatialCell GPU] 32x32 grid x 16 reaches O(1) lookup bit-exact OK\n" );
	}
}

// ===========================================================================
// 5. GPU 3D Eulerian Navier-Stokes Air/Gas/Steam/Smoke Solver (64x64x16)
//    + 6. GPU 65,536-Particle Step+Compaction & Single-Dispatch XPBD Cloth
// ===========================================================================
void testAirParticlesAndXpbdGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> fgLib ) {
	using namespace engine::physics::fluids;

	id<MTLComputePipelineState> bakeObsPipe = makePipeline( gpu, fgLib, "airBakeObstacleMaskKernel" );
	id<MTLComputePipelineState> coarsenObsPipe = makePipeline( gpu, fgLib, "airCoarsenObstacleKernel" );
	id<MTLComputePipelineState> advectPipe = makePipeline( gpu, fgLib, "airAdvectKernel" );
	id<MTLComputePipelineState> vortDivPipe = makePipeline( gpu, fgLib, "airVorticityAndDivergenceKernel" );
	id<MTLComputePipelineState> divPipe = makePipeline( gpu, fgLib, "airDivergenceKernel" );
	id<MTLComputePipelineState> mgRestrictPipe = makePipeline( gpu, fgLib, "airMgRestrictKernel" );
	id<MTLComputePipelineState> mgCoarsePipe = makePipeline( gpu, fgLib, "airMgCoarseSolveKernel" );
	id<MTLComputePipelineState> mgProlongSmoothPipe = makePipeline( gpu, fgLib, "airMgProlongSmoothKernel" );
	id<MTLComputePipelineState> projPipe = makePipeline( gpu, fgLib, "airProjectKernel" );

	id<MTLComputePipelineState> pResetPipe = makePipeline( gpu, fgLib, "particleResetIndirectKernel" );
	id<MTLComputePipelineState> pFusedPipe = makePipeline( gpu, fgLib, "particleStepAndCompactKernel" );
	id<MTLComputePipelineState> xpbdGarmentPipe = makePipeline( gpu, fgLib, "xpbdSolveGarmentKernel" );

	constexpr uint32_t NX = AirGridX, NY = AirGridY, NZ = AirGridZ;
	constexpr uint32_t NX1 = NX / 2u, NY1 = NY / 2u, NZ1 = NZ / 2u;
	constexpr uint32_t NX2 = NX / 4u, NY2 = NY / 4u, NZ2 = NZ / 4u;
	constexpr size_t kVoxels = size_t( NX ) * NY * NZ;

	// Private RGBA16Float velocity/density + R32Float 3-level multigrid pressure/divergence.
	id<MTLTexture> velA = makeTexture3D( gpu, MTLPixelFormatRGBA16Float, NX, NY, NZ );
	id<MTLTexture> velB = makeTexture3D( gpu, MTLPixelFormatRGBA16Float, NX, NY, NZ );
	id<MTLTexture> densA = makeTexture3D( gpu, MTLPixelFormatRGBA16Float, NX, NY, NZ );
	id<MTLTexture> densB = makeTexture3D( gpu, MTLPixelFormatRGBA16Float, NX, NY, NZ );

	id<MTLTexture> p0A = makeTexture3D( gpu, MTLPixelFormatR32Float, NX, NY, NZ );
	id<MTLTexture> p0B = makeTexture3D( gpu, MTLPixelFormatR32Float, NX, NY, NZ );
	id<MTLTexture> div0 = makeTexture3D( gpu, MTLPixelFormatR32Float, NX, NY, NZ );
	id<MTLTexture> p1A = makeTexture3D( gpu, MTLPixelFormatR32Float, NX1, NY1, NZ1 );
	id<MTLTexture> p1B = makeTexture3D( gpu, MTLPixelFormatR32Float, NX1, NY1, NZ1 );
	id<MTLTexture> div1 = makeTexture3D( gpu, MTLPixelFormatR32Float, NX1, NY1, NZ1 );
	id<MTLTexture> p2 = makeTexture3D( gpu, MTLPixelFormatR32Float, NX2, NY2, NZ2 );
	id<MTLTexture> div2 = makeTexture3D( gpu, MTLPixelFormatR32Float, NX2, NY2, NZ2 );

	id<MTLTexture> obsRaw0 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX, NY, NZ );
	id<MTLTexture> obsMask0 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX, NY, NZ );
	id<MTLTexture> obsRaw1 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX1, NY1, NZ1 );
	id<MTLTexture> obsMask1 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX1, NY1, NZ1 );
	id<MTLTexture> obsRaw2 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX2, NY2, NZ2 );
	id<MTLTexture> obsMask2 = makeTexture3D( gpu, MTLPixelFormatR8Uint, NX2, NY2, NZ2 );

	std::vector<uint16_t> zeroRgba16( kVoxels * 4u, 0u );
	std::vector<float> zeroR32( kVoxels, 0.f );
	std::vector<uint8_t> obsData( kVoxels, 0u );
	for ( uint32_t z = 0; z < 10u; ++z )
		for ( uint32_t y = 30u; y < 34u; ++y )
			for ( uint32_t x = 40u; x < 44u; ++x )
				obsData[size_t( z ) * NX * NY + size_t( y ) * NX + x] = 1u;

	uploadTexture3D( gpu, queue, velA, zeroRgba16.data(), NX * 8, NX * NY * 8, NX, NY, NZ );
	uploadTexture3D( gpu, queue, densA, zeroRgba16.data(), NX * 8, NX * NY * 8, NX, NY, NZ );
	uploadTexture3D( gpu, queue, p0A, zeroR32.data(), NX * 4, NX * NY * 4, NX, NY, NZ );
	uploadTexture3D( gpu, queue, p0B, zeroR32.data(), NX * 4, NX * NY * 4, NX, NY, NZ );
	uploadTexture3D( gpu, queue, obsRaw0, obsData.data(), NX, NX * NY, NX, NY, NZ );

	// 1-time obstacle mask bake + 3-level hierarchy coarsening.
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		const AirMgParams b0{ NX, NY, NZ, 0u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams b1{ NX1, NY1, NZ1, 0u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams b2{ NX2, NY2, NZ2, 0u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };

		[enc setComputePipelineState:bakeObsPipe];
		[enc setBytes:&b0 length:sizeof( b0 ) atIndex:0];
		[enc setTexture:obsRaw0 atIndex:0];
		[enc setTexture:obsMask0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( NX, NY, NZ ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		[enc setComputePipelineState:coarsenObsPipe];
		[enc setBytes:&b1 length:sizeof( b1 ) atIndex:0];
		[enc setTexture:obsMask0 atIndex:0];
		[enc setTexture:obsRaw1 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( NX1, NY1, NZ1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		[enc setComputePipelineState:bakeObsPipe];
		[enc setBytes:&b1 length:sizeof( b1 ) atIndex:0];
		[enc setTexture:obsRaw1 atIndex:0];
		[enc setTexture:obsMask1 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( NX1, NY1, NZ1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		[enc setComputePipelineState:coarsenObsPipe];
		[enc setBytes:&b2 length:sizeof( b2 ) atIndex:0];
		[enc setTexture:obsMask1 atIndex:0];
		[enc setTexture:obsRaw2 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( NX2, NY2, NZ2 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		[enc setComputePipelineState:bakeObsPipe];
		[enc setBytes:&b2 length:sizeof( b2 ) atIndex:0];
		[enc setTexture:obsRaw2 atIndex:0];
		[enc setTexture:obsMask2 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( NX2, NY2, NZ2 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Air obstacle bake failed", cmd.error );
	}

	AirParams ap{ NX,	 NY,	NZ,	   0u,	 0.5f, 0.04f, 0.14f, 0.02f, 0.65f, 0.04f,
				  1.55f, 0.05f, 0.03f, 1.2f, 0.f,  0.f,	  0.f,	 0.f,	0.f,   1u };
	AirSource src{ Vec4{ 16.f, 16.f, 1.5f, 2.2f }, Vec4{ 0.5f, 0.f, 4.5f, 38.f }, Vec4{ 6.f, 1.5f, 1.f, 0.f } };
	WakeBody walker{ Vec4{ 18.2f, 16.f, 2.5f, 1.8f }, Vec4{ 3.5f, 0.8f, 0.f, 0.45f },
					 Vec4{ 0.f, 0.f, 0.f, 65.f } };
	WakeForceFeedback fbZero{ 0, 0, 0, 0 };

	id<MTLBuffer> wakeBuf = makePrivateBufferWithBytes( gpu, queue, &walker, sizeof( walker ) );
	id<MTLBuffer> fbBuf = makePrivateBufferWithBytes( gpu, queue, &fbZero, sizeof( fbZero ) );

	const MTLSize airGrid = MTLSizeMake( NX, NY, NZ );
	const MTLSize airTg = MTLSizeMake( 8, 8, 4 );
	const MTLSize l1Grid = MTLSizeMake( NX1, NY1, NZ1 );
	const MTLSize l2Grid = MTLSizeMake( NX2, NY2, NZ2 );

	auto encodeMgAndProject = [&]( id<MTLComputeCommandEncoder> enc, bool computePostDiv ) {
		const AirMgParams r01Zero{ NX1, NY1, NZ1, 0u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams r12Zero{ NX2, NY2, NZ2, 0u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams r01Res{ NX1, NY1, NZ1, 1u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams r12Res{ NX2, NY2, NZ2, 1u, 0u, 0u, 0u, 0u, 0.f, 0.f, 0.f, 0.f };
		const AirMgParams cSolve{ NX2, NY2, NZ2, 0u, 24u, 0u, 0u, 0u, 1.55f, 0.f, 0.f, 0.f };
		const AirMgParams p21Cold{ NX1, NY1, NZ1, 1u, 3u, NX2, NY2, NZ2, 1.25f, 0.f, 0.f, 0.f };
		const AirMgParams p10Cold{ NX, NY, NZ, 1u, 4u, NX1, NY1, NZ1, 1.20f, 0.f, 0.f, 0.f };
		const AirMgParams s1Zero{ NX1, NY1, NZ1, 0u, 3u, NX2, NY2, NZ2, 1.25f, 0.f, 0.f, 0.f };
		const AirMgParams p21Add{ NX1, NY1, NZ1, 2u, 3u, NX2, NY2, NZ2, 1.25f, 0.f, 0.f, 0.f };
		const AirMgParams p10Add{ NX, NY, NZ, 2u, 4u, NX1, NY1, NZ1, 1.20f, 0.f, 0.f, 0.f };

		// Phase 1: Full Multigrid (FMG) cold-start (5 dispatches).
		[enc setComputePipelineState:mgRestrictPipe];
		[enc setBytes:&r01Zero length:sizeof( r01Zero ) atIndex:0];
		[enc setTexture:p0A atIndex:0];
		[enc setTexture:div0 atIndex:1];
		[enc setTexture:obsMask0 atIndex:2];
		[enc setTexture:div1 atIndex:3];
		[enc dispatchThreads:l1Grid threadsPerThreadgroup:airTg];

		[enc setBytes:&r12Zero length:sizeof( r12Zero ) atIndex:0];
		[enc setTexture:p1A atIndex:0];
		[enc setTexture:div1 atIndex:1];
		[enc setTexture:obsMask1 atIndex:2];
		[enc setTexture:div2 atIndex:3];
		[enc dispatchThreads:l2Grid threadsPerThreadgroup:airTg];

		[enc setComputePipelineState:mgCoarsePipe];
		[enc setBytes:&cSolve length:sizeof( cSolve ) atIndex:0];
		[enc setTexture:div2 atIndex:0];
		[enc setTexture:obsMask2 atIndex:1];
		[enc setTexture:p2 atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		[enc setComputePipelineState:mgProlongSmoothPipe];
		[enc setBytes:&p21Cold length:sizeof( p21Cold ) atIndex:0];
		[enc setTexture:p1B atIndex:0];
		[enc setTexture:p2 atIndex:1];
		[enc setTexture:div1 atIndex:2];
		[enc setTexture:obsMask1 atIndex:3];
		[enc setTexture:obsMask2 atIndex:4];
		[enc setTexture:p1A atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( NX1 / 8u, NY1 / 8u, 1 ) threadsPerThreadgroup:airTg];

		[enc setBytes:&p10Cold length:sizeof( p10Cold ) atIndex:0];
		[enc setTexture:p0B atIndex:0];
		[enc setTexture:p1A atIndex:1];
		[enc setTexture:div0 atIndex:2];
		[enc setTexture:obsMask0 atIndex:3];
		[enc setTexture:obsMask1 atIndex:4];
		[enc setTexture:p0A atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( NX / 8u, NY / 8u, 1 ) threadsPerThreadgroup:airTg];

		// Phase 2: 1 V-cycle polish (6 dispatches -> >100x divergence reduction!).
		[enc setComputePipelineState:mgRestrictPipe];
		[enc setBytes:&r01Res length:sizeof( r01Res ) atIndex:0];
		[enc setTexture:p0A atIndex:0];
		[enc setTexture:div0 atIndex:1];
		[enc setTexture:obsMask0 atIndex:2];
		[enc setTexture:div1 atIndex:3];
		[enc dispatchThreads:l1Grid threadsPerThreadgroup:airTg];

		[enc setComputePipelineState:mgProlongSmoothPipe];
		[enc setBytes:&s1Zero length:sizeof( s1Zero ) atIndex:0];
		[enc setTexture:p1B atIndex:0];
		[enc setTexture:p2 atIndex:1];
		[enc setTexture:div1 atIndex:2];
		[enc setTexture:obsMask1 atIndex:3];
		[enc setTexture:obsMask2 atIndex:4];
		[enc setTexture:p1A atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( NX1 / 8u, NY1 / 8u, 1 ) threadsPerThreadgroup:airTg];

		[enc setComputePipelineState:mgRestrictPipe];
		[enc setBytes:&r12Res length:sizeof( r12Res ) atIndex:0];
		[enc setTexture:p1A atIndex:0];
		[enc setTexture:div1 atIndex:1];
		[enc setTexture:obsMask1 atIndex:2];
		[enc setTexture:div2 atIndex:3];
		[enc dispatchThreads:l2Grid threadsPerThreadgroup:airTg];

		[enc setComputePipelineState:mgCoarsePipe];
		[enc setBytes:&cSolve length:sizeof( cSolve ) atIndex:0];
		[enc setTexture:div2 atIndex:0];
		[enc setTexture:obsMask2 atIndex:1];
		[enc setTexture:p2 atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

		[enc setComputePipelineState:mgProlongSmoothPipe];
		[enc setBytes:&p21Add length:sizeof( p21Add ) atIndex:0];
		[enc setTexture:p1A atIndex:0];
		[enc setTexture:p2 atIndex:1];
		[enc setTexture:div1 atIndex:2];
		[enc setTexture:obsMask1 atIndex:3];
		[enc setTexture:obsMask2 atIndex:4];
		[enc setTexture:p1B atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( NX1 / 8u, NY1 / 8u, 1 ) threadsPerThreadgroup:airTg];

		[enc setBytes:&p10Add length:sizeof( p10Add ) atIndex:0];
		[enc setTexture:p0A atIndex:0];
		[enc setTexture:p1B atIndex:1];
		[enc setTexture:div0 atIndex:2];
		[enc setTexture:obsMask0 atIndex:3];
		[enc setTexture:obsMask1 atIndex:4];
		[enc setTexture:p0B atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( NX / 8u, NY / 8u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];

		// MAC Projection using solved p0B.
		[enc setComputePipelineState:projPipe];
		[enc setBytes:&ap length:sizeof( ap ) atIndex:0];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:p0B atIndex:1];
		[enc setTexture:obsMask0 atIndex:2];
		[enc setTexture:velB atIndex:3];
		[enc dispatchThreads:airGrid threadsPerThreadgroup:airTg];
		std::swap( velA, velB );

		if ( computePostDiv ) {
			[enc setComputePipelineState:divPipe];
			[enc setBytes:&ap length:sizeof( ap ) atIndex:0];
			[enc setTexture:velA atIndex:0];
			[enc setTexture:obsMask0 atIndex:1];
			[enc setTexture:div0 atIndex:2];
			[enc dispatchThreads:airGrid threadsPerThreadgroup:airTg];
		}
	};

	auto encodePreProj = [&]( id<MTLComputeCommandEncoder> enc, const AirSource& curSrc ) {
		[enc setComputePipelineState:advectPipe];
		[enc setBytes:&ap length:sizeof( ap ) atIndex:0];
		[enc setBytes:&curSrc length:sizeof( curSrc ) atIndex:1];
		[enc setBuffer:wakeBuf offset:0 atIndex:2];
		[enc setBuffer:fbBuf offset:0 atIndex:3];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:densA atIndex:1];
		[enc setTexture:obsMask0 atIndex:2];
		[enc setTexture:velB atIndex:3];
		[enc setTexture:densB atIndex:4];
		[enc dispatchThreads:airGrid threadsPerThreadgroup:airTg];

		[enc setComputePipelineState:vortDivPipe];
		[enc setBytes:&ap length:sizeof( ap ) atIndex:0];
		[enc setTexture:velB atIndex:0];
		[enc setTexture:densB atIndex:1];
		[enc setTexture:p0B atIndex:2];
		[enc setTexture:obsMask0 atIndex:3];
		[enc setTexture:velA atIndex:4];
		[enc setTexture:densA atIndex:5];
		[enc setTexture:div0 atIndex:6];
		[enc dispatchThreads:airGrid threadsPerThreadgroup:airTg];
	};

	// Tick 0: measure pre-projection and post-projection divergence + initial plume meanZ.
	double preDivMax = 0., postDivMax = 0., meanZStart = 0., meanZEnd = 0.;
	std::vector<float> divRead;
	std::vector<Vec4> densRead, velRead;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		encodePreProj( enc, src );
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Air tick-0 pre-proj failed", cmd.error );
	}
	readbackR32F3D( gpu, queue, div0, NX, NY, NZ, divRead );
	for ( float d : divRead )
		preDivMax = std::max( preDivMax, double( std::abs( d ) ) );

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		encodeMgAndProject( enc, true );
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Air tick-0 projection failed",
					  cmd.error );
	}
	readbackR32F3D( gpu, queue, div0, NX, NY, NZ, divRead );
	for ( float d : divRead )
		postDivMax = std::max( postDivMax, double( std::abs( d ) ) );
	readbackRgba16F3D( gpu, queue, densA, NX, NY, NZ, densRead );
	{
		double sumW = 0., sumZ = 0.;
		for ( uint32_t z = 0; z < NZ; ++z )
			for ( uint32_t y = 0; y < NY; ++y )
				for ( uint32_t x = 0; x < NX; ++x ) {
					const float d = densRead[size_t( z ) * NX * NY + size_t( y ) * NX + x].x;
					sumW += double( d );
					sumZ += double( d ) * double( z );
				}
		meanZStart = sumZ / std::max( 1.e-9, sumW );
	}

	// Ticks 1..23: encode ALL 23 ticks in ONE single MTLCommandBuffer (zero per-tick waits or blits!).
	constexpr int kAirTicks = 24;
	double airSteadyMsPerTick = 0.;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		for ( int tick = 1; tick < kAirTicks; ++tick ) {
			if ( tick == 2 )
				src.densityAndFlags.z = 0.f;
			encodePreProj( enc, src );
			encodeMgAndProject( enc, false );
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Air steady ticks failed", cmd.error );
		airSteadyMsPerTick = gpuElapsedMs( cmd ) / double( kAirTicks - 1 );
	}

	readbackRgba16F3D( gpu, queue, densA, NX, NY, NZ, densRead );
	readbackRgba16F3D( gpu, queue, velA, NX, NY, NZ, velRead );
	WakeForceFeedback fb{};
	readbackPrivateBuffer( gpu, queue, fbBuf, &fb, sizeof( fb ) );
	{
		double sumW = 0., sumZ = 0.;
		for ( uint32_t z = 0; z < NZ; ++z )
			for ( uint32_t y = 0; y < NY; ++y )
				for ( uint32_t x = 0; x < NX; ++x ) {
					const size_t idx = size_t( z ) * NX * NY + size_t( y ) * NX + x;
					if ( obsData[idx] ) {
						require( velRead[idx].x == 0.f && velRead[idx].y == 0.f && velRead[idx].z == 0.f,
								 "Non-zero air velocity inside solid obstacle" );
					}
					const float d = densRead[idx].x;
					sumW += double( d );
					sumZ += double( d ) * double( z );
				}
		meanZEnd = sumZ / std::max( 1.e-9, sumW );
	}
	const double divReduction = preDivMax / std::max( 1.e-12, postDivMax );
	std::printf( "[3D Air NS 64x64x16] max|div| %.4f -> %.5f (%.1fx reduction), plumeZ %.2f -> %.2f, "
				 "wakeDrag=(%d,%d,%d) mN, steady GPU=%.3f ms/tick\n",
				 preDivMax, postDivMax, divReduction, meanZStart, meanZEnd, fb.forceMilliNX, fb.forceMilliNY,
				 fb.forceMilliNZ, airSteadyMsPerTick );
	require( divReduction > 20., "3D Navier-Stokes divergence reduction below 20x" );
	require( meanZEnd > meanZStart + 1.0, "Buoyant steam/smoke plume failed to rise in +Z" );
	require( fb.sampleCount > 0 && ( fb.forceMilliNX != 0 || fb.forceMilliNY != 0 ),
			 "Two-way wake coupling produced zero drag feedback" );

	// Verify rate-semantics (s^-1) air damping config wiring on GPU: increasing airVelocityDamping &
	// airScalarDamping from config defaults (0.05 / 0.03 s^-1) to heavy rates (8.0 / 8.0 s^-1) must
	// measurably damp both plume density and upward velocity.
	{
		double sumDensLow = 0.0;
		for ( const auto& d : densRead )
			sumDensLow += double( std::max( 0.f, d.x ) );
		AirParams apHeavy = ap;
		apHeavy.velocityDamping = 8.0f;
		apHeavy.scalarDamping = 8.0f;
		AirSource noSrc = src;
		noSrc.densityAndFlags.z = 0.f;
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			for ( int tick = 0; tick < 8; ++tick ) {
				[enc setComputePipelineState:advectPipe];
				[enc setBytes:&apHeavy length:sizeof( apHeavy ) atIndex:0];
				[enc setBytes:&noSrc length:sizeof( noSrc ) atIndex:1];
				[enc setBuffer:wakeBuf offset:0 atIndex:2];
				[enc setBuffer:fbBuf offset:0 atIndex:3];
				[enc setTexture:velA atIndex:0];
				[enc setTexture:densA atIndex:1];
				[enc setTexture:obsMask0 atIndex:2];
				[enc setTexture:velB atIndex:3];
				[enc setTexture:densB atIndex:4];
				[enc dispatchThreads:airGrid threadsPerThreadgroup:airTg];
				std::swap( velA, velB );
				std::swap( densA, densB );
			}
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Heavy air damping pass failed",
						  cmd.error );
		}
		std::vector<Vec4> densHeavy;
		readbackRgba16F3D( gpu, queue, densA, NX, NY, NZ, densHeavy );
		double sumDensHeavy = 0.0;
		for ( const auto& d : densHeavy )
			sumDensHeavy += double( std::max( 0.f, d.x ) );
		require( sumDensLow > 1.0 && sumDensHeavy < sumDensLow * 0.25,
				 "airVelocityDamping / airScalarDamping (s^-1) failed to damp air plume exponentially!" );
	}

	// -----------------------------------------------------------------------
	// 6A. GPU 65,536-Particle Fused Step + 2-Barrier SIMD Compaction
	// -----------------------------------------------------------------------
	id<MTLTexture> sweHeightTex = makeTexture2D( gpu, MTLPixelFormatR32Float, 64, 64 );
	std::vector<float> flatWater( 64 * 64, 0.02f );
	uploadTexture2D( gpu, queue, sweHeightTex, flatWater.data(), 64 * 4, 64, 64 );

	constexpr uint32_t kParticles = 65536u;
	std::vector<Vec4> posLife( kParticles ), velRad( kParticles ), colMat( kParticles );
	for ( uint32_t i = 0; i < kParticles; ++i ) {
		const float life = ( i & 1u ) == 0u ? 3.f : 0.005f;
		posLife[i] = Vec4{ 1500.f + float( i % 256u ), 1500.f + float( ( i / 256u ) % 256u ), 200.f, life };
		velRad[i] = Vec4{ 0.5f, -0.2f, 1.5f, 0.35f };
		colMat[i] = Vec4{ 0.7f, 0.75f, 0.8f, 15.f };
	}
	id<MTLBuffer> plIn = makePrivateBufferWithBytes( gpu, queue, posLife.data(), kParticles * 16 );
	id<MTLBuffer> vrIn = makePrivateBufferWithBytes( gpu, queue, velRad.data(), kParticles * 16 );
	id<MTLBuffer> cmIn = makePrivateBufferWithBytes( gpu, queue, colMat.data(), kParticles * 16 );
	id<MTLBuffer> plOut = makePrivateBuffer( gpu, kParticles * 16 );
	id<MTLBuffer> vrOut = makePrivateBuffer( gpu, kParticles * 16 );
	id<MTLBuffer> cmOut = makePrivateBuffer( gpu, kParticles * 16 );
	id<MTLBuffer> drawBuf = makePrivateBuffer( gpu, sizeof( DrawPrimitivesIndirectArgs ) );

	ParticleParams pp{ kParticles, kParticles, 1.f / 60.f,	 -9.80665f,	  1.8f, 0.4f, 0.f,			0.f,
					   0.f,		   0.f,		   1.f / 3200.f, 1.f / 800.f, 0.f,	0.f,  1.f / 3200.f, 6u };
	// Verification + warmup pass.
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pResetPipe];
		[enc setBytes:&pp length:sizeof( pp ) atIndex:0];
		[enc setBuffer:drawBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];

		[enc setComputePipelineState:pFusedPipe];
		[enc setBytes:&pp length:sizeof( pp ) atIndex:0];
		[enc setBuffer:plIn offset:0 atIndex:1];
		[enc setBuffer:vrIn offset:0 atIndex:2];
		[enc setBuffer:cmIn offset:0 atIndex:3];
		[enc setBuffer:plOut offset:0 atIndex:4];
		[enc setBuffer:vrOut offset:0 atIndex:5];
		[enc setBuffer:cmOut offset:0 atIndex:6];
		[enc setBuffer:drawBuf offset:0 atIndex:7];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:sweHeightTex atIndex:1];
		[enc dispatchThreads:MTLSizeMake( kParticles, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Particle GPU fused step/compact failed",
					  cmd.error );
	}

	DrawPrimitivesIndirectArgs outDraw{};
	readbackPrivateBuffer( gpu, queue, drawBuf, &outDraw, sizeof( outDraw ) );
	require( outDraw.vertexCount == 6u && outDraw.instanceCount == kParticles / 2u,
			 "GPU particle compaction indirect draw count mismatch" );
	std::vector<Vec4> compPos( outDraw.instanceCount );
	readbackPrivateBuffer( gpu, queue, plOut, compPos.data(), outDraw.instanceCount * 16 );
	for ( uint32_t i = 0; i < outDraw.instanceCount; ++i )
		require( compPos[i].w > 0.f && std::isfinite( compPos[i].z ),
				 "Dead or NaN particle leaked into compacted buffer" );
	// Verify signed Z-up gravity convention: negative gravityMps2 (-9.80665) pulls vz strictly below
	// initial vz under zero air velocity & zero drag.
	{
		Vec4 singlePl{ 100.f, 100.f, 500.f, 2.f };
		Vec4 singleVr{ 0.f, 0.f, 0.f, 0.2f };
		Vec4 singleCm{ 1.f, 1.f, 1.f, 1.f };
		id<MTLBuffer> sPlIn = makePrivateBufferWithBytes( gpu, queue, &singlePl, 16 );
		id<MTLBuffer> sVrIn = makePrivateBufferWithBytes( gpu, queue, &singleVr, 16 );
		id<MTLBuffer> sCmIn = makePrivateBufferWithBytes( gpu, queue, &singleCm, 16 );
		id<MTLBuffer> sPlOut = makePrivateBuffer( gpu, 16 );
		id<MTLBuffer> sVrOut = makePrivateBuffer( gpu, 16 );
		id<MTLBuffer> sCmOut = makePrivateBuffer( gpu, 16 );
		id<MTLBuffer> sDraw = makePrivateBuffer( gpu, sizeof( DrawPrimitivesIndirectArgs ) );
		ParticleParams ppG = pp;
		ppG.count = 1u;
		ppG.maxCount = 1u;
		ppG.dragCoeff = 0.f;
		ppG.gravityMps2 = -9.80665f;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pResetPipe];
		[enc setBytes:&ppG length:sizeof( ppG ) atIndex:0];
		[enc setBuffer:sDraw offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
		[enc setComputePipelineState:pFusedPipe];
		[enc setBytes:&ppG length:sizeof( ppG ) atIndex:0];
		[enc setBuffer:sPlIn offset:0 atIndex:1];
		[enc setBuffer:sVrIn offset:0 atIndex:2];
		[enc setBuffer:sCmIn offset:0 atIndex:3];
		[enc setBuffer:sPlOut offset:0 atIndex:4];
		[enc setBuffer:sVrOut offset:0 atIndex:5];
		[enc setBuffer:sCmOut offset:0 atIndex:6];
		[enc setBuffer:sDraw offset:0 atIndex:7];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:sweHeightTex atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Particle gravity sign check failed",
					  cmd.error );
		Vec4 outVr{};
		readbackPrivateBuffer( gpu, queue, sVrOut, &outVr, 16 );
		const float expectedVz = -9.80665f * ppG.dtS;
		require( std::abs( outVr.z - expectedVz ) < 1.e-4f,
				 "ParticleParams::gravityMps2 signed Z-up convention mismatch!" );
	}

	// Steady-state GPU benchmark (20 passes in 1 CB, zero readbacks inside).
	double partSteadyMs = 0.;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		for ( int it = 0; it < 20; ++it ) {
			[enc setComputePipelineState:pResetPipe];
			[enc setBytes:&pp length:sizeof( pp ) atIndex:0];
			[enc setBuffer:drawBuf offset:0 atIndex:1];
			[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];

			[enc setComputePipelineState:pFusedPipe];
			[enc setBytes:&pp length:sizeof( pp ) atIndex:0];
			[enc setBuffer:plIn offset:0 atIndex:1];
			[enc setBuffer:vrIn offset:0 atIndex:2];
			[enc setBuffer:cmIn offset:0 atIndex:3];
			[enc setBuffer:plOut offset:0 atIndex:4];
			[enc setBuffer:vrOut offset:0 atIndex:5];
			[enc setBuffer:cmOut offset:0 atIndex:6];
			[enc setBuffer:drawBuf offset:0 atIndex:7];
			[enc setTexture:velA atIndex:0];
			[enc setTexture:sweHeightTex atIndex:1];
			[enc dispatchThreads:MTLSizeMake( kParticles, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Particle steady bench failed",
					  cmd.error );
		partSteadyMs = gpuElapsedMs( cmd ) / 20.0;
	}

	// -----------------------------------------------------------------------
	// 6B. Single-Dispatch Threadgroup-Resident XPBD Cloth Solver (32x32 = 1024 nodes)
	// -----------------------------------------------------------------------
	constexpr uint32_t CW = 32u, CH = 32u, kNodes = CW * CH;
	const float restLen = 0.04f;
	std::vector<Vec4> clothPos( kNodes ), clothVel( kNodes, Vec4{ 0.f, 0.f, 0.f, 1.2f } );
	for ( uint32_t r = 0; r < CH; ++r ) {
		for ( uint32_t c = 0; c < CW; ++c ) {
			const float invM = ( r == 0u ) ? 0.f : 1.f;
			clothPos[r * CW + c] = Vec4{ 16.f, 16.f + float( c ) * restLen, 2.5f - float( r ) * restLen, invM };
		}
	}

	std::vector<XpbdConstraint> constraints;
	struct BatchRange {
		uint32_t offset, count;
	};
	std::vector<BatchRange> batches;
	const auto beginBatch = [&]() { return uint32_t( constraints.size() ); };
	const auto endBatch = [&]( uint32_t start ) {
		if ( constraints.size() > start )
			batches.push_back( { start, uint32_t( constraints.size() ) - start } );
	};

	for ( uint32_t p = 0; p < 2u; ++p ) {
		const uint32_t s = beginBatch();
		for ( uint32_t r = 0; r < CH; ++r )
			for ( uint32_t c = p; c + 1u < CW; c += 2u )
				constraints.push_back( { r * CW + c, r * CW + c + 1u, restLen, 1.e-6f } );
		endBatch( s );
	}
	for ( uint32_t p = 0; p < 2u; ++p ) {
		const uint32_t s = beginBatch();
		for ( uint32_t r = p; r + 1u < CH; r += 2u )
			for ( uint32_t c = 0; c < CW; ++c )
				constraints.push_back( { r * CW + c, ( r + 1u ) * CW + c, restLen, 1.e-6f } );
		endBatch( s );
	}
	for ( uint32_t phase = 0; phase < 2u; ++phase ) {
		const uint32_t s = beginBatch();
		for ( uint32_t r = 0; r < CH; ++r )
			for ( uint32_t c = phase * 2u; c + 2u < CW; c += 4u ) {
				constraints.push_back( { r * CW + c, r * CW + c + 2u, 2.f * restLen, 4.e-3f } );
				if ( c + 3u < CW )
					constraints.push_back( { r * CW + c + 1u, r * CW + c + 3u, 2.f * restLen, 4.e-3f } );
			}
		endBatch( s );
	}
	for ( uint32_t phase = 0; phase < 2u; ++phase ) {
		const uint32_t s = beginBatch();
		for ( uint32_t c = 0; c < CW; ++c )
			for ( uint32_t r = phase * 2u; r + 2u < CH; r += 4u ) {
				constraints.push_back( { r * CW + c, ( r + 2u ) * CW + c, 2.f * restLen, 4.e-3f } );
				if ( r + 3u < CH )
					constraints.push_back(
						{ ( r + 1u ) * CW + c, ( r + 3u ) * CW + c, 2.f * restLen, 4.e-3f } );
			}
		endBatch( s );
	}
	require( batches.size() == 8u, "Expected 8 XPBD graph-colored batches" );

	XpbdColliderSphere sphere{ Vec4{ 16.25f, 16.6f, 1.90f, 0.22f } };
	id<MTLBuffer> posBuf = makePrivateBufferWithBytes( gpu, queue, clothPos.data(), kNodes * 16 );
	id<MTLBuffer> velBuf = makePrivateBufferWithBytes( gpu, queue, clothVel.data(), kNodes * 16 );
	id<MTLBuffer> conBuf = makePrivateBufferWithBytes( gpu, queue, constraints.data(),
													   constraints.size() * sizeof( XpbdConstraint ) );
	id<MTLBuffer> colBuf = makePrivateBufferWithBytes( gpu, queue, &sphere, sizeof( sphere ) );

	const float dtXpbd = 1.f / 60.f;
	XpbdGarmentParams xgp{};
	xgp.base = XpbdParams{ kNodes, 0u,	0u,	 1u,  dtXpbd,	  -9.80665f, 1.5f, 0.992f,
						   0.f,	   0.f, 0.f, 0.f, 1.f / 32.f, 1.f / 8.f, 0.f,  0.f };
	xgp.sweInvExtentXYM = 1.f / 32.f;
	xgp.invDt = 1.f / dtXpbd;
	xgp.invDt2 = 1.f / ( dtXpbd * dtXpbd );
	xgp.colorCount = uint32_t( batches.size() );
	xgp.iterations = 6u;
	for ( size_t b = 0; b < batches.size(); ++b ) {
		xgp.batchOffsets[b] = batches[b].offset;
		xgp.batchCounts[b] = batches[b].count;
	}

	// 20 physics ticks in ONE command buffer (1 dispatch/tick = 20 dispatches total, zero memset!).
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:xpbdGarmentPipe];
		[enc setBytes:&xgp length:sizeof( xgp ) atIndex:0];
		[enc setBuffer:posBuf offset:0 atIndex:1];
		[enc setBuffer:velBuf offset:0 atIndex:2];
		[enc setBuffer:conBuf offset:0 atIndex:3];
		[enc setBuffer:colBuf offset:0 atIndex:4];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:sweHeightTex atIndex:1];
		for ( int tick = 0; tick < 20; ++tick ) {
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "XPBD GPU garment step failed",
					  cmd.error );
	}

	std::vector<Vec4> finalCloth( kNodes );
	readbackPrivateBuffer( gpu, queue, posBuf, finalCloth.data(), kNodes * 16 );
	float maxPinDrift = 0.f, maxStretchPct = 0.f, minSphereClear = 10.f, maxWindDisp = 0.f;
	for ( uint32_t c = 0; c < CW; ++c )
		maxPinDrift = std::max( maxPinDrift, simd_distance( finalCloth[c].xyz, clothPos[c].xyz ) );
	for ( uint32_t r = 0; r < CH; ++r ) {
		for ( uint32_t c = 0; c < CW; ++c ) {
			const auto p = finalCloth[r * CW + c].xyz;
			require( std::isfinite( p.x + p.y + p.z ) && p.z >= -1.e-4f, "XPBD node NaN or penetrated floor" );
			if ( r > 0u ) {
				minSphereClear = std::min( minSphereClear, simd_distance( p, sphere.centerRadiusM.xyz ) -
															   sphere.centerRadiusM.w );
				maxWindDisp = std::max( maxWindDisp, std::abs( p.x - clothPos[r * CW + c].x ) );
			}
			if ( c + 1u < CW ) {
				const float d = simd_distance( p, finalCloth[r * CW + c + 1u].xyz );
				maxStretchPct = std::max( maxStretchPct, 100.f * std::abs( d - restLen ) / restLen );
			}
		}
	}
	require( maxPinDrift < 1.e-6f && minSphereClear > -1.e-3f && maxStretchPct < 5.f && maxWindDisp > 0.01f,
			 "XPBD cloth constraint/collision/wind invariant failed" );

	// Steady-state GPU benchmark (post-warmup 40 ticks in 1 CB).
	double xpbdSteadyMsPerTick = 0.;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:xpbdGarmentPipe];
		[enc setBytes:&xgp length:sizeof( xgp ) atIndex:0];
		[enc setBuffer:posBuf offset:0 atIndex:1];
		[enc setBuffer:velBuf offset:0 atIndex:2];
		[enc setBuffer:conBuf offset:0 atIndex:3];
		[enc setBuffer:colBuf offset:0 atIndex:4];
		[enc setTexture:velA atIndex:0];
		[enc setTexture:sweHeightTex atIndex:1];
		for ( int tick = 0; tick < 40; ++tick ) {
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "XPBD steady bench failed", cmd.error );
		xpbdSteadyMsPerTick = gpuElapsedMs( cmd ) / 40.0;
	}

	std::printf( "[Particles GPU] 65536 fused step+compact -> %u alive, steady GPU=%.4f ms\n",
				 outDraw.instanceCount, partSteadyMs );
	std::printf( "[XPBD Cloth GPU] 1024 nodes x %zu constraints (%zu colors), maxStretch=%.2f%%, "
				 "windBillow=%.3f m, sphereClear=%.4f m, steady GPU=%.4f ms/tick\n",
				 constraints.size(), batches.size(), double( maxStretchPct ), double( maxWindDisp ),
				 double( minSphereClear ), xpbdSteadyMsPerTick );
}

void testFluidAndThermoConfigWiring( const std::string& root ) {
	engine::core::ConfigRegistry reg( root );

	// 1. FluidGasComputeConfig: verify s^-1 rate defaults and strict range checking.
	auto fgRes =
		reg.loadEngine<engine::physics::fluids::FluidGasComputeConfig>( "Physics/Fluids/FluidGasCompute" );
	require( bool( fgRes ), "Failed loading fluid_gas_compute_config.json" );
	const auto& fgCfg = *fgRes.value();
	require( std::abs( fgCfg.airVelocityDamping - 0.05f ) < 1.e-6f &&
				 std::abs( fgCfg.airScalarDamping - 0.03f ) < 1.e-6f,
			 "fluid_gas_compute_config.json must store continuous s^-1 air damping rates (0.05 / 0.03)" );

	// 2. CondensationConfig: verify every thermodynamic config parameter demonstrably reaches output!
	auto condRes = reg.loadEngine<engine::physics::thermo::CondensationConfig>( "Physics/Thermo/Condensation" );
	require( bool( condRes ), "Failed loading condensation_config.json" );
	const auto& defCondCfg = *condRes.value();
	{
		using namespace engine::physics::thermo;
		using namespace engine::physics::thermo::moist;
		const double mix = waterPerDry( saturationPa( 26. ) );
		const Environment envDefault( 0.f, 1.f );
		const Environment envFromDefaultCfg( 0.f, 1.f, defCondCfg );
		const double baseVal = envDefault.condensed( mix, 0.5, 13. );
		const double cfgDefaultVal = envFromDefaultCfg.condensed( mix, 0.5, 13., defCondCfg );
		require( std::abs( baseVal - cfgDefaultVal ) < 1.e-14,
				 "CondensationConfig default overload must match legacy default bit-accurately" );

		// High-altitude lower pressure shifts saturation cap, humidity ratio q, and condensation fraction!
		CondensationConfig altCfg = defCondCfg;
		altCfg.referencePressurePa = 65000.0;
		const SaturationTable altTbl( altCfg );
		require( altTbl.boilC < 90.0 && std::abs( saturationPa( 95.0, altCfg ) - 65000.0 ) < 1.e-6,
				 "CondensationConfig::referencePressurePa must shift SaturationTable boiling cap" );
		const Environment altEnv( 0.f, 1.f, altCfg );
		require( altEnv.q > envDefault.q * 1.4,
				 "CondensationConfig::referencePressurePa must change ambient waterPerDry ratio q" );
		const double altCond = altEnv.condensed( mix, 0.5, 13., altCfg );
		require( std::abs( altCond - baseVal ) > 1.e-3,
				 "CondensationConfig::referencePressurePa must visibly alter condensed fraction" );

		// Higher latent heat warms parcel more per unit condensed water -> reduces equilibrium condensation!
		CondensationConfig highLatCfg = defCondCfg;
		highLatCfg.latentHeatJkg = 3.6e6;
		const double highLatCond = envDefault.condensed( mix, 0.5, 13., highLatCfg );
		require( highLatCond < baseVal - 0.02,
				 "CondensationConfig::latentHeatJkg must alter moist enthalpy equilibrium" );

		// Higher dryAirCpJkgK absorbs more latent heat -> allows MORE condensation!
		CondensationConfig highCpCfg = defCondCfg;
		highCpCfg.dryAirCpJkgK = 1800.0;
		const double highCpCond = envDefault.condensed( mix, 0.5, 13., highCpCfg );
		require( highCpCond > baseVal + 0.02,
				 "CondensationConfig::dryAirCpJkgK must alter moist enthalpy equilibrium" );

		// Verify NEON4 condensed4(..., cfg) matches scalar condensed(..., cfg) to < 1e-12!
		const double sq[4]{ mix, mix * 1.2, mix * 0.8, mix };
		const double fr[4]{ 0.5, 0.35, 0.65, 0.5 };
		const double ex[4]{ 13., 8., 15., 10. };
		double out4[4]{};
		altEnv.condensed4( sq, fr, ex, out4, altCfg );
		for ( int i = 0; i < 4; ++i ) {
			const double ref = altEnv.condensed( sq[i], fr[i], ex[i], altCfg );
			require( std::abs( out4[i] - ref ) < 1.e-12,
					 "CondensationConfig NEON4 condensed4 must match scalar condensed" );
		}
	}

	// 3. LiquidPropertiesConfig: verify atmospherePa, pressure/depth bounds, compression cap & JSON profiles!
	auto liqRes =
		reg.loadEngine<engine::physics::thermo::LiquidPropertiesConfig>( "Physics/Thermo/LiquidProperties" );
	require( bool( liqRes ), "Failed loading liquid_properties_config.json" );
	const auto& defLiqCfg = *liqRes.value();
	{
		using namespace engine::physics::thermo;
		const Properties refWater = evaluate( fresh, 293.15, atmospherePa );
		const Properties cfgWater = evaluate( defLiqCfg, "fresh_water", 293.15 );
		require( std::abs( refWater.densityKgM3 - cfgWater.densityKgM3 ) < 1.e-9 &&
					 std::abs( refWater.viscosityPaS - cfgWater.viscosityPaS ) < 1.e-12,
				 "LiquidPropertiesConfig FreshWater profile must match catalog default" );

		// Shifting atmospherePa shifts freezingK, boilingK (Integrated law), vaporPa, and density!
		LiquidPropertiesConfig hiAtmCfg = defLiqCfg;
		hiAtmCfg.atmospherePa = 250000.0;
		const Properties glyDef = evaluate( catalog::Glycerol, 293.15, atmospherePa, defLiqCfg );
		const Properties glyHiAtm = evaluate( catalog::Glycerol, 293.15, atmospherePa, hiAtmCfg );
		require( glyHiAtm.vaporPa > glyDef.vaporPa * 2.0 && glyHiAtm.boilingK < glyDef.boilingK - 5.0 &&
					 std::abs( glyHiAtm.densityKgM3 - glyDef.densityKgM3 ) > 1.e-5,
				 "LiquidPropertiesConfig::atmospherePa must reach evaluate/boiling/vapor!" );

		// Tightening maxDepthM, maxLowCompressionRatio, and minPressurePa must enforce rejection!
		LiquidPropertiesConfig tightCfg = defLiqCfg;
		tightCfg.maxDepthM = 50.0;
		tightCfg.maxLowCompressionRatio = 1.e-4;
		tightCfg.minPressurePa = 50000.0;
		bool rejectedDepth = false, rejectedRatio = false, rejectedPress = false;
		try {
			(void)head( refWater, 60.0, 9.80665, tightCfg );
		} catch ( const std::invalid_argument& ) {
			rejectedDepth = true;
		}
		try {
			(void)head( refWater, 40.0, 9.80665, tightCfg );
		} catch ( const std::domain_error& ) {
			rejectedRatio = true;
		}
		try {
			(void)evaluate( fresh, 293.15, 20000.0, tightCfg );
		} catch ( const std::domain_error& ) {
			rejectedPress = true;
		}
		require(
			rejectedDepth && rejectedRatio && rejectedPress,
			"LiquidPropertiesConfig bounds (maxDepthM/maxLowCompressionRatio/minPressurePa) not enforced!" );
	}
	std::puts( "[PASS] Config wiring verified: FluidGasCompute (s^-1 rates), CondensationConfig, "
			   "LiquidPropertiesConfig" );
}
} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			const std::string root = argc > 1 ? argv[1] : "OrraMetal";
			testThermodynamicsAndBenchmark();
			testFluidAndThermoConfigWiring( root );

			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "MaterialsFluidGasTest requires a Metal GPU" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed to allocate Metal command queue" );
			std::printf( "Running live Metal GPU compute suite on %s\n", gpu.name.UTF8String );

			testMaterialTraitsAndGpuParity( gpu, queue, root );
			testDeformationFieldGpu( gpu, queue, root );

			const std::string fgSrc =
				loadCleanSource( root + "/Engine/Physics/Fluids/FluidGasCompute.hpp", false ) +
				loadCleanSource( root + "/Engine/Physics/Fluids/FluidGasCompute.metal", true );
			id<MTLLibrary> fgLib = compileMetalSource( gpu, fgSrc, "Compile FluidGasCompute.metal" );
			testSweFluidAndSpatialGridGpu( gpu, queue, fgLib );
			testAirParticlesAndXpbdGpu( gpu, queue, fgLib );

			std::puts( "MaterialsFluidGasTest PASSED ALL CPU + METAL GPU INVARIANTS" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "MaterialsFluidGasTest FAILED: %s\n", e.what() );
			return 1;
		}
	}
}
