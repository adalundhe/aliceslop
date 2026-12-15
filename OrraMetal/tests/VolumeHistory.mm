// Exercise the renderer's actual layer combination, history policy and
// signed extinction filter. Colour and depth buffers are linear.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Shared.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace orra;
using Texture = id<MTLTexture>;
using Device = id<MTLDevice>;
using std::string;
constexpr unsigned cell = 16, cases = 8, width = cell * cases, height = cell;
constexpr auto rgba = MTLPixelFormatRGBA16Float;

void require( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( string( what ) + ( error ? error.localizedDescription.UTF8String : "" ) );
}
string read( const string& name ) {
	std::ifstream file( name );
	if ( !file )
		throw std::runtime_error( "Missing " + name );
	string source{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
	if ( source.starts_with( "#pragma once" ) )
		source.erase( 0, source.find( '\n' ) + 1 );
	return source + "\n";
}
string part( const string& source, const char* from, const char* to ) {
	size_t start = source.find( from );
	size_t end = source.find( to, start );
	if ( start == string::npos || end == string::npos )
		throw std::runtime_error( string( "Cannot isolate " ) + from );
	return source.substr( start, end - start ) + "\n";
}
string shader( const string& base ) {
	const auto glass = read( base + "/Glass.metal" );
	return read( base + "/Shared.h" ) + read( base + "/Lighting/LayerHistory.h" ) +
		   read( base + "/History.metal" ) +
		   part( glass, "constexpr sampler screen(", "constexpr sampler compare(" ) +
		   part( glass, "vertex float4 fullscreen(", "fragment Surface nightSky(" ) +
		   part( glass, "float3 composed(", "float3 film(" ) + R"MSL(
fragment half4 coverage(float4 pixel[[position]], constant View& v[[buffer(1)]],
        texture2d<float> color[[texture(0)]],texture2d<float> hair[[texture(1)]],
        texture2d<float> signedMask[[texture(2)]],texture2d<float> plainMask[[texture(3)]]){
    const float2 offset=fract(pixel.xy*float2(.32813f,.789f))-.5f;
    const float2 uv=(pixel.xy+offset)/v.viewport.xy;
    const float result=composed(uv,color,hair,signedMask).r;
    const float target=1.f-exp(-plainMask.sample(screen,uv).x);
    return half4(result,target,abs(result-target),1.h);
}
)MSL";
}
void run( Device gpu, const string& source ) {
	NSError* error = nil;
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	auto library = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
									 options:options
									   error:&error];
	require( library != nil, "History test shader ", error );
	auto pipeline = [&]( NSString* name ) {
		auto d = [MTLRenderPipelineDescriptor new];
		d.vertexFunction = [library newFunctionWithName:@"fullscreen"];
		d.fragmentFunction = [library newFunctionWithName:name];
		d.colorAttachments[0].pixelFormat = rgba;
		NSError* failure = nil;
		auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&failure];
		require( p != nil, "Layer history pipeline ", failure );
		return p;
	};
	auto temporal = pipeline( @"temporal" ), coverage = pipeline( @"coverage" );
	auto texture = [&]( MTLPixelFormat format = rgba ) {
		auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
																	width:width
																   height:height
																mipmapped:NO];
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
		d.storageMode = format == MTLPixelFormatDepth32Float ? MTLStorageModePrivate : MTLStorageModeShared;
		auto t = [gpu newTextureWithDescriptor:d];
		require( t != nil, "Layer test texture failed" );
		return t;
	};
	auto zero = texture(), grain = texture(), mask = texture(), positive = texture(), previous = texture(),
		 result = texture();
	auto depth = texture( MTLPixelFormatDepth32Float );
	auto queue = [gpu newCommandQueue];
	const auto region = MTLRegionMake2D( 0, 0, width, height );
	std::vector<__fp16> pixels( width * height * 4 );
	auto fill = [&]( Texture t, auto fn ) {
		for ( unsigned i = 0; i < width * height; ++i ) {
			V4 value = fn( i % width, i / width );
			for ( unsigned k = 0; k < 4; ++k )
				pixels[4 * i + k] = value[k];
		}
		[t replaceRegion:region mipmapLevel:0 withBytes:pixels.data() bytesPerRow:width * 8];
	};
	auto render = [&]( bool probe, int mode ) {
		View v{};
		v.viewport = { float( width ), float( height ), .81f, 0 };
		v.focus.x = 300.f;
		v.now.eyes.w = 100.f;
		v.strandLod.y = float( mode );
		auto command = [queue commandBuffer];
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.depthAttachment.texture = depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = ( 200000. / 300. - 2. ) / 99998.;
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		[[command renderCommandEncoderWithDescriptor:pass] endEncoding];
		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.colorAttachments[0].texture = result;
		pass.colorAttachments[0].loadAction = MTLLoadActionClear;
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		auto e = [command renderCommandEncoderWithDescriptor:pass];
		[e setRenderPipelineState:probe ? coverage : temporal];
		[e setFragmentBytes:&v length:sizeof v atIndex:1];
		Texture inputs[] = { zero, grain, mask, probe ? positive : zero, depth, previous, zero, zero };
		for ( unsigned i = 0; i < std::size( inputs ); ++i )
			[e setFragmentTexture:inputs[i] atIndex:i];
		[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[e endEncoding];
		[command commit];
		[command waitUntilCompleted];
		require( command.status == MTLCommandBufferStatusCompleted, "Layer history draw ", command.error );
		[result getBytes:pixels.data() bytesPerRow:width * 8 fromRegion:region mipmapLevel:0];
	};
	fill( zero, []( unsigned, unsigned ) { return V4{}; } );
	fill( previous, []( unsigned, unsigned ) { return V4{ 0, 0, 0, 150 }; } );
	fill( grain, []( unsigned, unsigned ) { return V4{ 1, 1, 1, 1 }; } );
	for ( bool sign : { false, true } ) {
		fill( sign ? mask : positive, [=]( unsigned x, unsigned y ) {
			float t = float( ( x * 17 + 5 * y ) % 29 ) / 16.f;
			return V4{ sign && ( ( x + y ) & 1u ) ? -t : t, 0, 0, 0 };
		} );
	}
	render( true, 0 );
	float worst = 0;
	for ( unsigned i = 0; i < width * height; ++i )
		worst = std::max( worst, float( pixels[4 * i + 2] ) );
	std::printf( "Signed extinction %u filtered Metal samples, peak absolute error %.8f\n", width * height,
				 worst );
	require( worst < .005f, "Filtered extinction changes colours" );
	// Identical pulses on a still background. At 0.5 percent coverage and
	// twenty pixels of travel the apparent motion is only 0.1 pixel.
	auto centre = []( unsigned x, unsigned y ) { return x % cell == cell / 2 && y == cell / 2; };
	fill( grain, [&]( unsigned x, unsigned y ) {
		float source = x / cell == 6u ? .01f : 20.f;
		return centre( x, y ) ? V4{ source, source, source, 1.f } : V4{};
	} );
	fill( mask, [&]( unsigned x, unsigned y ) {
		unsigned tag = x / cell;
		float speed = tag < 2 ? 0.f : tag == 5 ? 2.f : 20.f;
		auto motion = speed / width;
		if ( tag == 4 )
			return centre( x, y ) ? V4{ -.005f, 2.f, 2.f, 0.f } : V4{};
		return centre( x, y )
				   ? V4{ tag == 0 || tag == 2 ? .005f : -.005f, tag == 7 ? -motion : motion, 0.f, 0.f }
				   : V4{};
	} );
	render( false, 6 );
	std::array<float, cases> reference{};
	for ( unsigned k = 0; k < cases; ++k ) {
		auto i = 4 * ( width * cell / 2 + k * cell + cell / 2 );
		reference[k] = pixels[i];
		require( std::abs( reference[k] - ( k == 6 ? .01f : 20.f ) * ( -std::expm1( -.005f ) ) ) < .0002f,
				 "Wrong unfiltered colour" );
	}
	render( false, 0 );
	std::array<float, cases> gain{};
	for ( unsigned k = 0; k < cases; ++k ) {
		auto i = 4 * ( width * cell / 2 + k * cell + cell / 2 );
		gain[k] = float( pixels[i] ) / reference[k];
		std::printf( "Case %u retained %.4f of impulse, history depth %.3f\n", k, gain[k],
					 float( pixels[i + 3] ) );
		const bool recent = ( k == 3 || k == 5 || k == 7 );
		require( ( pixels[i + 3] < 0 ) == recent, "Incorrect moving sample sign" );
		if ( recent || k == 4 )
			require( gain[k] > .93f, "Bright moving layer lost to history" );
		else
			require( gain[k] < .4f, "Stationary or faint signal lost its history" );
	}
	// The low-coverage stationary strand settles by exactly 64*tau of
	// the difference between the two history priors. Predict that value
	// independently, including the half precision of the attachment.
	const float prior = .81f;
	const float quiet = 64.f * float( _Float16( .005f ) );
	const float hairImpulse = 1.f - ( prior + quiet * ( .926f - prior ) );
	require( std::abs( gain[0] - hairImpulse ) < .001f, "Stationary strand lost its quiet history" );
	require( std::abs( gain[1] - ( 1.f - prior ) ) < .001f, "Stationary volume acquired strand memory" );
	require( gain[3] > gain[2] + .58f, "No distinction between hair and passing volume" );
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			auto device = MTLCreateSystemDefaultDevice();
			require( device != nil, "No Metal device" );
			run( device, shader( "OrraMetal" ) );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "%s\n", e.what() );
			return 1;
		}
	}
}
