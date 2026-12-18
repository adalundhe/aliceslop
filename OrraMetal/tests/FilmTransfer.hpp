#pragma once
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace film_transfer {
constexpr auto shaders = R"msl(
using namespace engine::render::visuals;
vertex float4 filmTriangle(uint index [[vertex_id]]) {
    return float4(index==1u ? 3.f:-1.f,index==2u ? 3.f:-1.f,0.f,1.f);
}
struct FilmTargets {
    half4 normal [[color(0)]];
    half4 scene [[color(1)]];
};
fragment FilmTargets filmSurfaceFixture(float4 xy [[position]],uint sample [[sample_id]],
                                       device const float4* inputs [[buffer(0)]],
                                       constant uint& samples [[buffer(1)]]) {
    const uint row=uint(xy.y), x=uint(xy.x);
    const uint filled=row%(samples+1u);
    const bool mixed=row>samples;
    const auto data=inputs[x];
    if(sample>=filled)return {half4(0.h,half(filmDirectionScale(0.f)),0.h,0.h),half4(0.h)};
    const bool alternate=mixed && (sample&1u);
    const float r=alternate?data.w:data.x;
    const float weight=alternate?min(data.z,.25f):data.y;
    const float transfer=filmTransferCode(weight);
    return { half4(0.h,0.h,half(filmDirectionScale(data.z)),half(filmWidthCode(r,transfer))),
             half4(half3(float3(.25f,.5f,1.f)*weight),half(transfer)) };
}
kernel void readFilmTargets(texture2d<half> normal [[texture(0)]],
                            texture2d<half> scene [[texture(1)]],
                            device float4* values [[buffer(0)]],
                            uint2 xy [[thread_position_in_grid]]) {
    const float4 nr=float4(normal.read(xy)),wm=float4(scene.read(xy));
    const bool available=nr.w>0.f && wm.a>0.f;
    const float area=available?filmAreaFromDirection(length(nr.xyz)):0.f;
    const float r=filmWidthFromCode(nr.w,wm.a);
    const float transfer=filmTransferWeight(wm.a);
    const bool eligible=available&&traceFilmReturn(r,area,.55f,.04f);
    values[xy.y*normal.get_width()+xy.x]=float4(eligible?r:-1.f-r,area,transfer,wm.z);
}
)msl";

inline void check( bool result, const char* why ) {
	if ( !result )
		throw std::runtime_error( why );
}

inline int run( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& root, bool fast ) {
	std::ifstream source( root + "/Engine/Render/Visuals/FilmSurface.h" );
	check( bool( source ), "Missing film transfer definition" );
	std::string text = "#include <metal_stdlib>\nusing namespace metal;\n";
	for ( std::string line; std::getline( source, line ); )
		if ( line != "#pragma once" )
			text += line + "\n";
	text += shaders;
	auto opt = [MTLCompileOptions new];
	opt.mathMode = fast ? MTLMathModeFast : MTLMathModeSafe;
	opt.mathFloatingPointFunctions =
		fast ? MTLMathFloatingPointFunctionsFast : MTLMathFloatingPointFunctionsPrecise;
	NSError* error = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:text.c_str()] options:opt error:&error];
	if ( !lib )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto compute =
		[gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"readFilmTargets"] error:&error];
	if ( !compute )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	constexpr std::array widths{ .02f, .032f, .045f, .05f, .1f, .42f, .6f, 1.f };
	constexpr std::array transfers{ 0x1p-24f, 1e-7f, .000003f, .00006f, .00027f, .002f, .15f, 1.f };
	constexpr std::array regions{ .001f, .016f, .032f, .05f, .1f, .125f, .5f, 1.f };
	std::vector<simd_float4> inputs;
	for ( float area : regions )
		for ( float flux : transfers )
			for ( size_t i = 0; i < widths.size(); ++i )
				inputs.push_back( simd_make_float4( widths[i], std::min( area, flux ), area,
													widths[widths.size() - 1 - i] ) );
	const auto w = inputs.size();
	auto args = [gpu newBufferWithBytes:inputs.data()
								 length:w * sizeof( simd_float4 )
								options:MTLResourceStorageModeShared];
	check( args != nil, "Missing film fixture input" );
	int failed = 0;
	for ( uint32_t n : { 1u, 2u, 4u } )
		@autoreleasepool {
			if ( ![gpu supportsTextureSampleCount:n] ) {
				std::printf( "Film x%u unsupported\n", n );
				continue;
			}
			const auto h = 2 * ( n + 1u );
			auto desc = [MTLRenderPipelineDescriptor new];
			desc.vertexFunction = [lib newFunctionWithName:@"filmTriangle"];
			desc.fragmentFunction = [lib newFunctionWithName:@"filmSurfaceFixture"];
			desc.rasterSampleCount = n;
			auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
			id<MTLTexture> fields[2];
			for ( int a = 0; a < 2; ++a ) {
				desc.colorAttachments[a].pixelFormat = MTLPixelFormatRGBA16Float;
				auto target = pass.colorAttachments[a];
				target.loadAction = MTLLoadActionClear;
				target.clearColor = MTLClearColorMake( 0, 0, 0, 0 );
				auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																			width:w
																		   height:h
																		mipmapped:NO];
				d.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
				d.storageMode = MTLStorageModePrivate;
				fields[a] = [gpu newTextureWithDescriptor:d];
				if ( n == 1 ) {
					target.texture = fields[a];
					target.storeAction = MTLStoreActionStore;
				} else {
					d.textureType = MTLTextureType2DMultisample;
					d.sampleCount = n;
					d.storageMode = MTLStorageModeMemoryless;
					d.usage = MTLTextureUsageRenderTarget;
					target.texture = [gpu newTextureWithDescriptor:d];
					target.storeAction = MTLStoreActionMultisampleResolve;
					target.resolveTexture = fields[a];
				}
				check( target.texture && fields[a], "Film target allocation failed" );
			}
			auto pipe = [gpu newRenderPipelineStateWithDescriptor:desc error:&error];
			if ( !pipe )
				throw std::runtime_error( error.localizedDescription.UTF8String );
			auto buf =
				[gpu newBufferWithLength:w * h * sizeof( simd_float4 ) options:MTLResourceStorageModeShared];
			auto cmd = [queue commandBuffer];
			auto render = [cmd renderCommandEncoderWithDescriptor:pass];
			check( buf && render, "Film submission failed" );
			[render setRenderPipelineState:pipe];
			[render setFragmentBuffer:args offset:0 atIndex:0];
			[render setFragmentBytes:&n length:sizeof( n ) atIndex:1];
			[render drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[render endEncoding];
			auto read = [cmd computeCommandEncoder];
			[read setComputePipelineState:compute];
			[read setTexture:fields[0] atIndex:0];
			[read setTexture:fields[1] atIndex:1];
			[read setBuffer:buf offset:0 atIndex:0];
			[read dispatchThreads:MTLSizeMake( w, h, 1 )
				threadsPerThreadgroup:MTLSizeMake( compute.threadExecutionWidth, 1, 1 )];
			[read endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			check( cmd.status == MTLCommandBufferStatusCompleted, "Cannot read film transfer" );
			auto result = static_cast<const simd_float4*>( buf.contents );
			double worst = 0, peak = 0, low = 0, fluxError = 0;
			size_t incorrect = 0, unchanged = 0, classified = 0;
			for ( size_t y = 0; y < h; ++y )
				for ( size_t x = 0; x < w; ++x ) {
					const auto v = result[y * w + x];
					const simd_float4 p = inputs[x];
					const auto m = y % ( n + 1u );
					const auto alt = y > n ? m / 2 : 0;
					const double a = double( m - alt ) * p.y, b = double( alt ) * std::min( p.z, .25f );
					const double ww = ( a + b ) / n;
					const double coverage = double( p.z ) * m / n;
					const double expected = m ? ( a * p.x + b * p.w ) / ( a + b ) : 0.;
					const bool trace = m && ( expected <= .55 || coverage >= .04 );
					const bool recovered = v.x >= 0;
					const double actual = recovered ? v.x : -1. - v.x;
					const double e = std::abs( actual - expected );
					const double fe = ww ? std::abs( v.z / ww - 1. ) : std::abs( double( v.z ) );
					const double ae = std::abs( v.y - coverage );
					worst = std::max( worst, e );
					peak = std::max( peak, ae );
					if ( expected <= .05 + 1.e-7 )
						low = std::max( low, e );
					fluxError = std::max( fluxError, fe );
					const bool boundary =
						std::abs( coverage - .04 ) < 3.e-5 || std::abs( expected - .55 ) < .001;
					const bool ok = std::isfinite( actual + v.y + v.z + v.w ) &&
									( m ? ( fe < .0016 && e < ( expected <= .05 + 1.e-7 ? .00055 : .002 ) &&
											ae < .001 && std::abs( v.w - ww ) < .0016 * ww + 6.e-8 &&
											( boundary || trace == recovered ) )
										: ( v.x == -1.f && v.y == 0.f && v.z == 0.f && v.w == 0.f ) );
					classified += ( trace != recovered && !boundary );
					unchanged += !m;
					if ( !ok && ++incorrect < 5 )
						std::fprintf( stderr,
									  "x%u input %zu,%zu r %.8g -> %.8g area %.8g -> %.8g weight %.8g -> %.8g "
									  "incident %.8g\n",
									  n, x, y, expected, actual, coverage, v.y, ww, v.z, v.w );
				}
			std::printf( "Film %s x%u n%zu incl dry %zu fail %zu eligibility %zu width error %.7g narrow %.7g "
						 "coverage %.7g flux rel %.7g\n",
						 fast ? "fast" : "precise", n, w * h, unchanged, incorrect, classified, worst, low,
						 peak, fluxError );
			failed += incorrect > 0;
		}
	return failed;
}
} // namespace film_transfer
