// A real render pass with framebuffer fetch, memoryless scratch and
// deliberately nonzero strand direction. Compare with a double oracle.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/Shared.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace orra;
using std::string;
constexpr unsigned count = 16 * 16 * 4;
using Packet = std::array<V4, 5>;
constexpr auto rgba = MTLPixelFormatRGBA16Float;
void need( bool ok, const char* text, NSError* err = nil ) {
	if ( !ok )
		throw std::runtime_error( string( text ) + ( err ? err.localizedDescription.UTF8String : "" ) );
}
string source( const string& path ) {
	std::ifstream f( path );
	need( bool( f ), "Missing order test shader" );
	string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
	if ( s.starts_with( "#pragma once" ) )
		s.erase( 0, s.find( '\n' ) + 1 );
	return s + "\n";
}
void run( id<MTLDevice> gpu ) {
	const auto program = source( "OrraMetal/Game/Runtime/Shared.h" ) +
						 source( "OrraMetal/Game/Lighting/LayerHistory.h" ) +
						 source( "OrraMetal/Game/Lighting/LayerOrder.metal" ) + R"MSL(
vertex float4 cover(uint id[[vertex_id]]){
    return float4(id==1?3:-1,id==2?3:-1,0,1);
}
struct Input {float4 fibre,first,second,interval,prior;};
fragment Traversed strands(float4 xy[[position]],const device Input* cases[[buffer(0)]]){
    const float4 f=cases[uint(xy.x)].fibre;
    Traversed t={};
    if(f.x>0.f){
        t.pigment=half4(0,2,0,2);
        t.mask=half4(float4(f.x,0.f,0.f,2.f*(f.y-512.f)/32.f));
    }
    t.nearLight=half4(9,-5,120,2);
    return t;
}
fragment Traversed arrive(Traversed t,float4 xy[[position]],const device Input* cases[[buffer(0)]],
        constant uint& step[[buffer(1)]]){
    const Input q=cases[uint(xy.x)];
    bool red=(step==0u)==(q.prior.x==0.f);
    const float4 sampleData=red?q.first:q.second;
    const float2 span=red?q.interval.xy:q.interval.zw;
    if(sampleData.x<=0.f)discard_fragment();
    float4 light=float4(red?float3(1,0,0):float3(0,0,1),1.f)*sampleData.x;
    float4 path=float4(sampleData.x,sampleData.y*sampleData.x,0.f,(.5f*(span.x+span.y)-512.f)/32.f*sampleData.x);
    return strata::place(t,light,path,sampleData.z==0.f,512.f,span.x,span.y);
}
)MSL";
	NSError* err = nil;
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:program.c_str()]
								 options:options
								   error:&err];
	need( lib != nil, "Order shader ", err );
	auto pipeline = [&]( NSString* name, bool resolve = false ) {
		auto d = [MTLRenderPipelineDescriptor new];
		d.vertexFunction = [lib newFunctionWithName:@"cover"];
		d.fragmentFunction = [lib newFunctionWithName:name];
		for ( unsigned j = 0; j < 6; ++j ) {
			d.colorAttachments[j].pixelFormat = rgba;
			if ( resolve && j >= 2 )
				d.colorAttachments[j].writeMask = MTLColorWriteMaskNone;
		}
		auto p = [gpu newRenderPipelineStateWithDescriptor:d error:&err];
		need( p != nil, "Order pipeline ", err );
		return p;
	};
	auto a = pipeline( @"strands" ), b = pipeline( @"arrive" ), c = pipeline( @"orderVolumes", true );
	std::vector<Packet> cases;
	for ( unsigned i = 0; i < count; ++i ) {
		const float hairDepth = ( i & 8u ) ? 576.f : 448.f;
		const float hairTau = std::array<float, 8>{ 0, .005f, .05f, .5f, 1.f, 2.f, 4.f, 12.f }[i % 8];
		const float x = std::array<float, 4>{ 0, .125f, .5f, 4.f }[( i / 16 ) % 4];
		const float y = std::array<float, 4>{ 0, .25f, .625f, 1.75f }[( i / 64 ) % 4];
		float h = i & 256 ? hairDepth : hairDepth - 80.f;
		cases.push_back( Packet{
			V4{ hairTau, hairDepth, 0, 0 }, V4{ x, .25f, float( i % 11 == 3 ), 0 }, V4{ y, -.5f, 0, 0 },
			V4{ h - 4.f, h + 4.f, hairDepth + 23.f, hairDepth + 25.f }, V4{ float( i >= 512 ), 0, 0, 0 } } );
	}
	auto data = [gpu newBufferWithBytes:cases.data()
								 length:sizeof( Packet ) * count
								options:MTLResourceStorageModeShared];
	auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
	for ( unsigned k = 0; k < 6; ++k ) {
		auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:rgba
																	width:count
																   height:1
																mipmapped:NO];
		d.usage = MTLTextureUsageRenderTarget;
		d.storageMode = k < 2 ? MTLStorageModeShared : MTLStorageModeMemoryless;
		auto r = pass.colorAttachments[k];
		r.texture = [gpu newTextureWithDescriptor:d];
		need( r.texture != nil, "Order target" );
		r.loadAction = MTLLoadActionClear;
		r.storeAction = k < 2 ? MTLStoreActionStore : MTLStoreActionDontCare;
	}
	auto queue = [gpu newCommandQueue];
	auto cmd = [queue commandBuffer];
	auto encoder = [cmd renderCommandEncoderWithDescriptor:pass];
	auto draw = [&]( id<MTLRenderPipelineState> p ) {
		[encoder setRenderPipelineState:p];
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
	};
	[encoder setFragmentBuffer:data offset:0 atIndex:0];
	draw( a );
	for ( unsigned s = 0; s < 2; ++s ) {
		[encoder setFragmentBytes:&s length:sizeof s atIndex:1];
		draw( b );
	}
	draw( c );
	[encoder endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Order command ", cmd.error );
	std::vector<__fp16> pigment( 4 * count ), motion( 4 * count );
	for ( unsigned j = 0; j < 2; ++j ) {
		[pass.colorAttachments[j].texture getBytes:j ? motion.data() : pigment.data()
									   bytesPerRow:8 * count
										fromRegion:MTLRegionMake2D( 0, 0, count, 1 )
									   mipmapLevel:0];
	}
	double peak = 0, peakZ = 0, peakFlow = 0;
	unsigned changed = 0, flags = 0;
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& p = cases[i];
		const double h = p[0].x, r = p[1].x, bx = p[2].x;
		const double rZ = .5 * ( p[3].x + p[3].y ), bZ = .5 * ( p[3].z + p[3].w );
		const unsigned j = 4 * i;
		const double t = h + r + bx, weight = pigment[j + 3];
		need( std::abs( std::abs( double( motion[j] ) ) - t ) < .012, "Optical depth changed" );
		need( ( motion[j] < 0 ) == ( r + bx > 0 ), "Incorrect volume presence" );
		if ( !t ) {
			need( weight == 0, "Empty changed" );
			continue;
		}
		const double coverage = -std::expm1( -t );
		const double front = h ? r * std::clamp( ( p[0].y - p[3].x ) / ( p[3].y - p[3].x ), 0.f, 1.f ) : 0;
		const double back = r - front + bx;
		double R = -std::expm1( -front ), G = std::exp( -front ) * -std::expm1( -h ), B = 0;
		if ( back > 0 ) {
			const double gain = std::exp( -front - h ) * -std::expm1( -back ) / back;
			R += ( r - front ) * gain;
			B = bx * gain;
		}
		const double red = coverage * pigment[j] / weight, green = coverage * pigment[j + 1] / weight,
					 blue = coverage * pigment[j + 2] / weight;
		need( std::isfinite( red + green + blue ) && weight > 0, "Layer radiance invalid" );
		peak = std::max( { peak, std::abs( red - R ), std::abs( green - G ), std::abs( blue - B ) } );
		const double measuredZ = 512. + 32. * motion[j + 3] / weight;
		peakZ = std::max( peakZ, std::abs( measuredZ - ( R * rZ + G * p[0].y + B * bZ ) / coverage ) );
		const bool missing = motion[j + 1] > 1.5 * weight && motion[j + 2] > 1.5 * weight;
		need( missing == ( r > 0 && p[1].z > 0 ), "Unpaired history was forgotten or invented" );
		if ( missing )
			++flags;
		else
			peakFlow =
				std::max( peakFlow, std::abs( motion[j + 1] / weight - ( .25 * R - .5 * B ) / coverage ) );
		if ( h > 0 && r > 0 && std::abs( red - coverage * r / ( r + 2. + bx ) ) > .04 )
			++changed;
		if ( i >= 512 ) {
			for ( unsigned k = 0; k < 4; ++k )
				need( pigment[j + k] == pigment[j + k - 2048], "Order changed colour" );
		}
	}
	std::printf( "Ordered layers %u Metal points, %u distinguish the old mixture, %u unpaired. Max colour "
				 "%.8f, depth %.6f cm, UV %.8f\n",
				 count, changed, flags, peak, peakZ, peakFlow );
	need( changed > 250 && flags > 0 && peak < .002 && peakZ < .23 && peakFlow < .001,
		  "Layer reference failed" );
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			auto gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal device" );
			run( gpu );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "%s\n", e.what() );
			return 1;
		}
	}
}
