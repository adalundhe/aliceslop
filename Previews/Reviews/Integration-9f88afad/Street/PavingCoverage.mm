// Narrow extraction of tests/CheckerboardAndRenderTest.mm for the frozen Metered source.
// Exercise its actual Glass stage declaration without needing any other pipeline changes.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <stdexcept>
void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file " + path );
	std::string text{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
	return text;
}

id<MTLLibrary> compileMetalSource( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	NSError* err = nil;
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	return lib;
}

// Blits a private 2D texture into a shared buffer for CPU verification.
id<MTLBuffer> readbackTextureToBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
									   uint32_t bytesPerPixel ) {
	const NSUInteger bpr = tex.width * bytesPerPixel;
	const NSUInteger totalBytes = bpr * tex.height;
	id<MTLBuffer> staging = [gpu newBufferWithLength:totalBytes options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed to allocate readback staging buffer" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( tex.width, tex.height, 1u )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:bpr
		destinationBytesPerImage:totalBytes];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Readback blit failed", cmd.error );
	return staging;
}

// Use the actual stage interfaces so dropping one qualifier breaks the test.
// The previous clip coordinate deliberately stays at the pixel centre for
// motion vectors. It doubles as the unprotected control here.
void testSurfaceCoverage( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	auto declaration = [&]( const std::string& file, const std::string& name ) {
		const auto src = readTextFile( base + "/Game/" + file );
		const auto start = src.find( "struct " + name + " {" );
		const auto end = src.find( "};", start );
		need( end != std::string::npos, "Missing shader interface " + name );
		return src.substr( start, end + 2 - start ) + "\n";
	};
	const auto src = std::string( "#include <metal_stdlib>\nusing namespace metal;\n" ) +
					 declaration( "Characters/Nell/Glass.metal", "Varying" ) + R"metal(
float4 point(uint id) {
    // A sliver less than one pixel high, crossing several pixel centres.
    float2 p = id == 0 ? float2(0,0) : id == 1 ? float2(60,15) : float2(0,.75);
    return float4(p*float2(2.f/64,-2.f/16)+float2(-1,1),.5,1);
}
vertex Varying surfaceProbe(uint id [[vertex_id]]) {
    Varying a={};
    float t=float(id==2);
    a.clip=point(id);
    a.prev=t;
    a.world=t; a.bindCm=t; a.n=t; a.c=t; a.uv=t;
    a.restNormal=half(t); a.filmSite=half(t); a.section=half(t);
    a.exposure=half(t); a.stress=half(t); a.creases=half(t); a.oil=half(t); a.ashCm=t;
    return a;
}
bool outside(float t) { return !(t >= -.002f && t <= 1.002f); }
fragment float4 surfaceCheck(Varying a [[stage_in]]) {
    bool bad=outside(a.world.x)||outside(a.bindCm.x)||outside(a.n.x)||outside(a.c.x)||
        outside(a.uv.x);
    return float4(bad,outside(a.prev.x),abs(a.c.x-a.prev.x),1);
}
)metal";
	unsigned failures = 0;
	auto lib = compileMetalSource( gpu, src, "MSAA surface probe" );
	{
		for ( unsigned samples : { 1u, 2u, 4u, 8u } ) {
			if ( samples == 8 && ![gpu supportsTextureSampleCount:samples] )
				continue;
			auto desc = [MTLRenderPipelineDescriptor new];
			desc.vertexFunction = [lib newFunctionWithName:@"surfaceProbe"];
			desc.fragmentFunction = [lib newFunctionWithName:@"surfaceCheck"];
			desc.rasterSampleCount = samples;
			desc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
			NSError* error = nil;
			auto pipe = [gpu newRenderPipelineStateWithDescriptor:desc error:&error];
			need( pipe != nil, "MSAA probe pipeline", error );
			auto tex = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																		  width:64
																		 height:16
																	  mipmapped:NO];
			tex.usage = MTLTextureUsageRenderTarget;
			tex.storageMode = MTLStorageModePrivate;
			auto result = [gpu newTextureWithDescriptor:tex];
			auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
			auto target = pass.colorAttachments[0];
			target.loadAction = MTLLoadActionClear;
			target.clearColor = MTLClearColorMake( 0, 0, 0, 0 );
			target.storeAction = MTLStoreActionStore;
			target.texture = result;
			if ( samples > 1 ) {
				tex.textureType = MTLTextureType2DMultisample;
				tex.sampleCount = samples;
				target.texture = [gpu newTextureWithDescriptor:tex];
				target.resolveTexture = result;
				target.storeAction = MTLStoreActionMultisampleResolve;
			}
			auto cmd = [queue commandBuffer];
			auto enc = [cmd renderCommandEncoderWithDescriptor:pass];
			[enc setRenderPipelineState:pipe];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "MSAA probe", cmd.error );
			auto buf = readbackTextureToBuffer( gpu, queue, result, 4 );
			auto pixels = static_cast<const uint8_t*>( buf.contents );
			unsigned bad = 0, control = 0, changed = 0, covered = 0;
			for ( int i = 0; i < 64 * 16 * 4; i += 4 ) {
				bad += pixels[i] != 0;
				control += pixels[i + 1] != 0;
				changed += pixels[i + 2] != 0;
				covered += pixels[i + 3] != 0;
			}
			std::printf( "%s %ux: %u covered, %u centre violations, %u material violations\n",
						 "paving", samples, covered, control, bad );
			need( covered && ( samples == 1 ? !control && !changed : control > 0 ), "Invalid MSAA control" );
			failures += bad;
		}
	}
	need( !failures, "Paving input extrapolated beyond triangle" );
}

int main(int argc, char** argv) {
    @autoreleasepool {
        try {
            need(argc==2, "Expected a root containing Game/Characters/Nell/Glass.metal");
            auto device = MTLCreateSystemDefaultDevice();
            auto queue = [device newCommandQueue];
            need(queue!=nil, "No Metal queue");
            testSurfaceCoverage(device,queue,argv[1]);
        } catch(const std::exception& e) {
            std::fprintf(stderr,"%s\n",e.what());
            return 1;
        }
    }
    return 0;
}
