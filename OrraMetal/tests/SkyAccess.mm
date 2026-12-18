#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Lighting/Sky/Access.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
namespace sk = orra::daylight;
struct Query {
	V4 coord, normal;
};
struct Reply {
	V4 fetched, light, cloud;
};
using Texel = std::array<uint8_t, 4>;
constexpr Texel sky[] = { { 128, 128, 0, 0 },	  { 128, 128, 255, 255 }, { 255, 128, 128, 128 },
						  { 1, 128, 128, 128 },	  { 128, 255, 128, 128 }, { 128, 1, 128, 128 },
						  { 128, 128, 191, 128 }, { 0, 0, 0, 0 } };
constexpr int width = 8;
static_assert( sizeof( Query ) == 32 && sizeof( Reply ) == 48 && std::size( sky ) == width );
int at( int x, int y, int z ) {
	return x + width * ( y + 2 * z );
}
using Field = std::array<Texel, width * 2 * 2>;
V4 sample( const Field& field, V3 p ) {
	const V3 q = p * V3{ width, 2, 2 } - .5f;
	V4 result{};
	for ( int z = 0; z < 2; ++z )
		for ( int y = 0; y < 2; ++y )
			for ( int x = 0; x < width; ++x ) {
				const auto t = field[at( x, y, z )];
				const auto w = simd_max( V3{}, 1.f - simd_abs( q - V3{ float( x ), float( y ), float( z ) } ) );
				result += V4{ float( t[0] ), float( t[1] ), float( t[2] ), float( t[3] ) } *
						  ( ( w.x * w.y * w.z ) / 255.f );
			}
	return result;
}

void run( const std::string& root ) {
	std::ifstream f( root + "/Game/Lighting/Sky/Access.h" );
	if ( !f )
		throw std::runtime_error( "Missing shared sky projection header" );
	std::string src = "#include <metal_stdlib>\nusing namespace metal;\n";
	for ( std::string line; std::getline( f, line ); )
		if ( line != "#pragma once" )
			src += line + "\n";
	src += R"msl(
struct Query{float4 coord,normal;};
struct Reply{float4 fetched,light,cloud;};
kernel void skyCheck(const device Query* queries[[buffer(0)]],
                     device Reply* replies[[buffer(1)]],
                     texture3d<float> sky[[texture(0)]],
                     uint i[[thread_position_in_grid]]){
    constexpr sampler s(coord::normalized,address::clamp_to_edge,filter::linear);
    const auto q=queries[i];
    float4 t=sky.sample(s,q.coord.xyz,level(0));
    float3 n=q.normal.xyz;
    replies[i]={t,float4(daylight::access(t,n),daylight::access(t,-n),
                        daylight::access(t,float3(0.f,0.f,1.f)),
                        daylight::access(t,float3(0.f))),float4(0)};
    float4 e=replies[i].light;
    replies[i].cloud=float4(daylight::cloudProjection(n.z,e.x),daylight::cloudProjection(-n.z,e.y),
                            daylight::cloudProjection(1.f,e.z),daylight::cloudProjection(0.f,e.w));
}
)msl";
	auto gpu = MTLCreateSystemDefaultDevice();
	if ( !gpu )
		throw std::runtime_error( "Sky access test needs Metal" );
	NSError* error = nil;
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
								 options:options
								   error:&error];
	if ( !lib )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto pipe = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"skyCheck"] error:&error];
	if ( !pipe )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto layout = [MTLTextureDescriptor new];
	layout.textureType = MTLTextureType3D;
	layout.pixelFormat = MTLPixelFormatRGBA8Unorm;
	layout.width = width;
	layout.height = 2;
	layout.depth = 2;
	layout.usage = MTLTextureUsageShaderRead;
	layout.storageMode = MTLStorageModeShared;
	auto texture = [gpu newTextureWithDescriptor:layout];
	assert( texture );
	Field field{};
	for ( int z = 0; z < 2; ++z )
		for ( int y = 0; y < 2; ++y )
			for ( int x = 0; x < width; ++x )
				field[at( x, y, z )] = sky[( x + 3 * y + 5 * z ) % width];
	[texture replaceRegion:MTLRegionMake3D( 0, 0, 0, width, 2, 2 )
			   mipmapLevel:0
					 slice:0
				 withBytes:field.data()
			   bytesPerRow:width * sizeof( Texel )
			 bytesPerImage:2 * width * sizeof( Texel )];
	std::vector<Query> requests;
	for ( int z = 0; z <= 4; ++z )
		for ( int y = 0; y <= 4; ++y )
			for ( int x = 0; x <= 4 * ( width - 1 ); ++x ) {
				for ( auto n : std::array<V3, 8>{ { { 1, 0, 0 },
													{ 0, 1, 0 },
													{ 0, 0, 1 },
													{ 0, 0, -1 },
													{},
													{ .8f, 0, .6f },
													{ 0, -.8f, -.6f },
													{ .36f, .48f, .8f } } } )
					requests.push_back(
						{ { ( x + 2.f ) / ( 4 * width ), ( y + 2.f ) / 8.f, ( z + 2.f ) / 8.f, 0.f },
						  simd_make_float4( n, 0.f ) } );
			}
	auto in = [gpu newBufferWithBytes:requests.data()
							   length:requests.size() * sizeof( Query )
							  options:MTLResourceStorageModeShared];
	auto out = [gpu newBufferWithLength:requests.size() * sizeof( Reply ) options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto command = [queue commandBuffer];
	auto encoder = [command computeCommandEncoder];
	[encoder setComputePipelineState:pipe];
	[encoder setBuffer:in offset:0 atIndex:0];
	[encoder setBuffer:out offset:0 atIndex:1];
	[encoder setTexture:texture atIndex:0];
	[encoder dispatchThreads:MTLSizeMake( requests.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[encoder endEncoding];
	[command commit];
	[command waitUntilCompleted];
	if ( command.status != MTLCommandBufferStatusCompleted )
		throw std::runtime_error( "Sky compute probe failed" );
	const auto* records = static_cast<const Reply*>( out.contents );
	float sampleDelta = 0, projectDelta = 0;
	for ( size_t i = 0; i < requests.size(); ++i ) {
		auto record = records[i];
		V4 t = record.fetched;
		V3 n = requests[i].normal.xyz;
		auto expected = V4{ sk::access( t, n ), sk::access( t, -n ), t.z, t.w };
		const V4 hemi{ .5f + .5f * n.z, .5f - .5f * n.z, 1.f, .5f };
		assert( simd_reduce_max( simd_abs( record.cloud - expected * hemi ) ) < .00002f );
		assert( std::abs( sk::cloudProjection( n.z, expected.x ) - record.cloud.x ) < .00002f );
		auto filtered = sample( field, requests[i].coord.xyz );
		assert( simd_all( record.light >= 0.f ) && simd_all( record.light <= 1.f ) );
		sampleDelta = std::max( sampleDelta, simd_reduce_max( simd_abs( filtered - t ) ) );
		projectDelta = std::max( projectDelta, simd_reduce_max( simd_abs( expected - record.light ) ) );
	}
	// Fixed first-row controls do not use the CPU implementation.
	auto east = [&]( int x ) { return records[32 * x].light; };
	// A vertical wall and its back share a rain address. A half-open
	// sky in front illuminates the wall while its back remains dark.
	auto openSide = records[32 * 2].cloud;
	assert( openSide.x > .49999f && openSide.y < .00001f );
	auto clear = records[32].cloud;
	assert( clear.z > .99999f && clear.w > .49999f && clear.w <= .5f );
	assert( simd_all( records[0].cloud == 0.f ) );
	assert( sk::cloudProjection( -1.f, 1.f ) == 0.f );
	auto north = [&]( int x ) { return records[32 * x + 1].light; };
	assert( simd_all( east( 0 ) == 0.f ) && simd_all( east( 7 ) == 0.f ) );
	assert( simd_all( east( 1 ) > .99999f ) );
	assert( east( 2 ).x > .99999f && east( 2 ).y < .00001f && east( 3 ).x < .00001f && east( 3 ).y > .99999f );
	assert( north( 4 ).x > .99999f && north( 4 ).y < .00001f && north( 5 ).x < .00001f &&
			north( 5 ).y > .99999f );
	assert( east( 6 ).x < .4f && east( 6 ).x > .37f && east( 6 ).z > .74f && east( 6 ).w < .51f );
	std::fprintf( stderr, "Sky Metal %zu queries, max fetch error %.8g and projection error %.8g\n",
				  requests.size(), sampleDelta, projectDelta );
	assert( sampleDelta < 1.1f / 255.f && projectDelta < .00002f );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		run( argc > 1 ? argv[1] : "OrraMetal" );
	}
}
