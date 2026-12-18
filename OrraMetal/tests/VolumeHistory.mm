// Exercise the renderer's actual layer combination, history policy and
// signed extinction filter. Colour and depth buffers are linear.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/Shared.h"
#include <algorithm>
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
	const auto glass = read( base + "/Game/Characters/Nell/Glass.metal" );
	return read( base + "/Game/Runtime/Shared.h" ) + read( base + "/Game/Lighting/LayerHistory.h" ) +
		   read( base + "/Engine/Render/PostProcess/FiniteAperture.h" ) +
		   read( base + "/Engine/Render/Visuals/DepthContact.h" ) +
		   read( base + "/Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.h" ) +
		   read( base + "/Game/Characters/Nell/History.metal" ) +
		   part( glass, "constexpr sampler screen(", "constexpr sampler compare(" ) +
		   part( glass, "vertex float4 fullscreen(", "fragment Surface nightSky(" ) +
		   part( glass, "float3 composed(", "fragment half4 present(" ) + R"MSL(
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
	auto render = [&]( bool probe, int mode, Texture color = nil, Texture motion = nil, float prior = .81f,
					   V4 planes = V4{ 2.f, 100000.f, 2.f, 12.f } ) {
		View v{};
		v.viewport = { float( width ), float( height ), prior, 0 };
		v.focus.x = 300.f;
		v.now.eyes.w = 100.f;
		v.strandLod.y = float( mode );
		auto command = [queue commandBuffer];
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.depthAttachment.texture = depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth =
			( double( planes.x ) * planes.y / 300. - planes.x ) / ( planes.y - planes.x );
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		[[command renderCommandEncoderWithDescriptor:pass] endEncoding];
		pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.colorAttachments[0].texture = result;
		pass.colorAttachments[0].loadAction = MTLLoadActionClear;
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		auto e = [command renderCommandEncoderWithDescriptor:pass];
		[e setRenderPipelineState:probe ? coverage : temporal];
		[e setFragmentBytes:&v length:sizeof v atIndex:1];
		if ( !probe ) {
			const TemporalGate gate{ planes, {}, {}, {}, {} };
			[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
		}
		Texture inputs[] = { color ? color : zero, grain, mask, probe ? positive : ( motion ? motion : zero ),
							 depth, previous, color ? color : zero };
		for ( unsigned i = 0; i < std::size( inputs ); ++i )
			[e setFragmentTexture:inputs[i] atIndex:i];
		[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[e endEncoding];
		[command commit];
		[command waitUntilCompleted];
        require( command.GPUEndTime >= command.GPUStartTime && command.GPUStartTime > 0., "Missing GPU timestamp" );
        std::printf( "History GPU 1 submission %.6f ms\n", ( command.GPUEndTime - command.GPUStartTime ) * 1000. );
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

	// An incident light step on a 300 cm plane should settle identically
	// on a ramp and the same ramp rotated by a quarter turn. Adjacent cells
	// exercise unchanged reprojection, a change of motion tag at fixed depth,
	// a true occlusion, a departed occluder, missing flow and sustained motion.
	auto color = texture(), flow = texture();
	fill( mask, []( unsigned, unsigned ) { return V4{}; } );
	fill( grain, []( unsigned, unsigned ) { return V4{}; } );
	auto ramp = []( unsigned x, unsigned y ) {
		const int u = int( x % cell ) - int( cell / 2 ), v = int( y ) - int( cell / 2 );
		const int along = x / cell == 0 ? u + v : u - v;
		return .5f + float( std::clamp( along, -4, 4 ) ) / 16.f;
	};
	fill( color, [&]( unsigned x, unsigned y ) {
		const float dx = float( int( x % cell ) - int( cell / 2 ) );
		const float s = x / cell < 2 ? ramp( x, y ) + .0625f : .5f + dx / 32.f;
		return V4{ s, s, s, 0 };
	} );
	fill( flow, []( unsigned x, unsigned ) {
		const auto k = x / cell;
		if ( k == 6 )
			return V4{ 24, 24, 0, 0 };
		return V4{ k < 2 || k == 5 ? 0.f : 1.5f / width, 0, 0, 0 };
	} );
	fill( previous, [&]( unsigned x, unsigned y ) {
		const auto k = x / cell;
		const float s = k < 2 ? ramp( x, y ) : .484375f;
		const bool right = x % cell >= cell / 2 + 2;
		float z = k == 5 || k == 7 ? -150.f : 150.f;
		if ( right && ( k == 3 || k == 4 ) )
			z = k == 3 ? -150.f : -90.f;
		return V4{ s, s, s, z };
	} );
	auto centers = [&]( float blend ) {
		render( false, 0, color, flow, blend );
		std::array<float, cases> out{};
		for ( unsigned k = 0; k < cases; ++k ) {
			const auto i = 4 * ( width * cell / 2 + k * cell + cell / 2 );
			out[k] = pixels[i];
			require( std::abs( float( pixels[i + 3] ) ) == 150.f, "Lost history depth" );
		}
		return out;
	};
	const auto cut = centers( 0.f );
	for ( unsigned k = 0; k < cases; ++k )
		require( cut[k] == ( k < 2 ? .5625f : .5f ), "Camera cut leaked history" );
	// The same 300 cm surface with a different finite projection and storage unit.
	render( false, 0, color, flow, 0.f, V4{ 1.f, 150000.f, 4.f, 12.f } );
	for ( unsigned k = 0; k < cases; ++k ) {
		const auto i = 4 * ( width * cell / 2 + k * cell + cell / 2 );
		require( std::abs( float( pixels[i + 3] ) ) == 75.f, "Ignored finite lens or history depth unit" );
	}
	const auto lit = centers( prior );
	std::printf( "Metal step %.6f rotated %.6f, motion %.6f mixed %.6f break %.6f departed %.6f "
				 "missing %.6f sustained %.6f\n",
				 lit[0], lit[1], lit[2], lit[3], lit[4], lit[5], lit[6], lit[7] );
	require( lit[0] > .55f && lit[2] < .492f && lit[2] == lit[7], "Lost light or motion control" );
	require( lit[4] == cut[4] && lit[5] == cut[5] && lit[6] == cut[6], "Invalid history retained" );
	// A lower prior must retain less old light while preserving both
	// symmetries and full rejection where correspondence is missing.
	const auto shorter = centers( .5f );
	require( shorter[2] > lit[2] && shorter[2] < cut[2] && shorter[2] == shorter[7],
			 "History weight did not reach the moving surface" );
	require( shorter[4] == cut[4] && shorter[5] == cut[5] && shorter[6] == cut[6],
			 "Invalid history retained at lower weight" );
	const bool rotated = std::abs( lit[0] - lit[1] ) <= .001f && std::abs( shorter[0] - shorter[1] ) <= .001f;
	const bool continuous = std::abs( lit[2] - lit[3] ) <= .001f && std::abs( shorter[2] - shorter[3] ) <= .001f;
	if ( !rotated )
		std::fprintf( stderr, "Orientation-dependent light step\n" );
	if ( !continuous )
		std::fprintf( stderr, "History lost where only motion tag changed\n" );
	require( rotated && continuous, "Temporal resolve changed on an equivalent surface" );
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
