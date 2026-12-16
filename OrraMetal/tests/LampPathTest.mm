// A full search is the control for the adaptive interval search. No gameplay
// camera, weather, frame number or authored lamp index enters the search.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Lighting/LampPath.h"
#include "Visibility/LightBins.hpp"
#include <array>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>

namespace {
using namespace orra;
namespace image = fixture::image;

void require( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( std::string( what ) +
								  ( error ? error.localizedDescription.UTF8String : "" ) );
}
std::string read( const char* path ) {
	std::ifstream file( path );
	require( file.good(), path );
	std::string text;
	for ( std::string line; std::getline( file, line ); )
		if ( line != "#pragma once" )
			text += line + "\n";
	return text;
}

struct Ray {
	V4 origin, axis;
	simd_uint4 screen; // material, pane, emits, one-based hit emitter
};
struct Sample {
	unsigned count, accepted;
	std::array<unsigned, 6> sources;
	float gain;
	unsigned domeMask;
	float domeGain;
};

const char* checkSource = R"MSL(
struct Ray { float4 origin,axis; uint4 screen; };
struct Sample { uint count, accepted, sources[6]; float gain; uint domeMask; float domeGain; };
kernel void compare(const device uint* grid[[buffer(0)]],const device ushort* ids[[buffer(1)]],
                    const device float4* lamps[[buffer(2)]],const device Ray* rays[[buffer(3)]],
                    device Sample* results[[buffer(4)]],uint t[[thread_position_in_grid]]){
    using namespace fixture::image;
    Ray ray=rays[t];
    Sample result={};
    const auto sphere=dome();
    const float along=float(t%6301u)*.5f;
    uint picked=0u;
    for(uint i=0u;i<sphere.count;++i) if(contains(sphere,i,along*along))picked|=1u<<i;
    result.domeMask=picked;
    result.domeGain=apertureGain(along);
    result.accepted=visible(ray.origin.w>0.f,ray.screen.x,ray.screen.y!=0u,
                            ray.screen.z!=0u,ray.screen.w,uint(ray.axis.w));
    const auto search=water(abs(ray.axis.z));
    for(uint part=0;part<search.count;++part) {
        const uint2 region=fine::range(grid,ray.origin.xyz+midpoint(search,part)*ray.axis.xyz);
        for(uint i=region.x;i<region.y;++i){
            const uint slot=ids[i];
            const float4 lamp=lamps[slot];
            const float3 d=lamp.xyz-ray.origin.xyz;
            const float d2=dot(d,d);
            if(!contains(search,part,d2)||lamp.w<=0.f)continue;
            const float distanceCm=sqrt(d2);
            const float3 gap=d/distanceCm-ray.axis.xyz;
            if(dot(gap,gap)>=chord*chord)continue;
            ++result.count;
            result.sources[slot>>5u]|=1u<<(slot&31u);
            result.gain+=lamp.w*footprint(dot(gap,gap))*residual(d2,abs(d.z),distanceCm);
        }
    }
    results[t]=result;
}
)MSL";

id<MTLComputePipelineState> program( id<MTLDevice> gpu ) {
	const auto src =
#if __has_include( "Game/Runtime/Shared.h" )
		read( "OrraMetal/Game/Runtime/Shared.h" ) + read( "OrraMetal/Game/Lighting/Bake/Bounce.h" ) +
		read( "OrraMetal/Game/Visibility/LightBins.hpp" ) +
#else
		read( "OrraMetal/Shared.h" ) + read( "OrraMetal/Lighting/Bake/Bounce.h" ) +
		read( "OrraMetal/Visibility/LightBins.hpp" ) +
#endif
		read( "OrraMetal/Lighting/LampPath.h" ) + checkSource;
	NSError* e = nil;
	auto opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()] options:opts error:&e];
	require( lib != nil, "Lamp image kernel ", e );
	auto code = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"compare"] error:&e];
	require( code != nil, "Lamp image pipeline ", e );
	return code;
}

float smooth( float x ) {
	x = std::clamp( x, 0.f, 1.f );
	return 1.f - x * x * ( 3.f - 2.f * x );
}
Sample reference( const FineLights& bins, const Ray& ray ) {
	// Inspect every submitted source once, without a grid or a partition.
	Sample expected{};
	expected.accepted = ray.origin.w == 0.f || ( ray.screen.x == 45 && !ray.screen.y && ray.screen.z &&
												 ray.screen.w == 1 + unsigned( ray.axis.w ) );
	for ( unsigned id = 0; id < bins.lamps.size(); ++id ) {
		const auto l = bins.lamps[id];
		const V3 d = l.xyz - ray.origin.xyz;
		float s = simd_length_squared( d );
		if ( l.w <= 0 || s < .0001f || s >= 3150.f * 3150.f )
			continue;
		const float r = std::sqrt( s );
		const float e = simd_length_squared( d / r - ray.axis.xyz );
		if ( e >= .075f * .075f )
			continue;
		++expected.count;
		expected.sources[id >> 5u] |= 1u << ( id & 31u );
		const float local = bake::gasProfile( s, std::abs( d.z ) );
		const float gain = bake::GasFarGain * smooth( ( r - 2750.f ) / 400.f );
		const float add = std::max( local, gain ) - local;
		expected.gain += l.w * smooth( ( e / ( .075f * .075f ) - .64f ) / .36f ) * add;
		require( std::abs( image::residual( s, std::abs( d.z ), r ) - add ) < 1e-6f,
				 "Local contribution counted twice" );
	}
	return expected;
}

void station( id<MTLCommandQueue> queue, id<MTLComputePipelineState> pipeline, V3 origin ) {
	std::mt19937 rng( 84071 );
	auto rand = [&]() { return std::uniform_real_distribution<float>( -1.f, 1.f )( rng ); };
	std::vector<V4> lights;
	for ( int i = -5; i <= 5; i++ )
		for ( int j = -5; j <= 5; j++ )
			lights.push_back( V4{ 620.f * i + 64.f * rand(), 610.f * j + 85.f * rand(), 270.f + 80.f * rand(),
								  .625f + .5f * rand() } );
	// Coincident, unlit and signed boundary cases, including exact shell cuts.
	for ( float d : { 787.5f, 1050.f, 1250.f, 1575.f, 2100.f, 2362.5f, 2750.f, 3150.f } )
		for ( float dx : { -.125f, 0.f, .125f } ) {
			lights.push_back( V4{ d + dx, 0.f, 0.f, 1.f } );
			lights.push_back( V4{ 0.f, 0.f, -d - dx, .25f } );
		}
	lights.push_back( V4{ 1575.f, 0.f, 0.f, 0.f } );
	lights.push_back( V4{ 1575.f, 0.f, 0.f, .75f } );
	FineLights bins;
	require( lights.size() <= 192u, "Source mask too small" );
	bins.build( lights, origin );
	std::vector<Ray> rays;
	auto add = [&]( V3 eye, V3 dir, unsigned source ) {
		const unsigned q = unsigned( rays.size() ) % 7;
		simd_uint4 mask{ q == 2 ? 0u : 45u, unsigned( q == 3 ), unsigned( q != 4 ),
						 q == 5 ? 0u : source + ( q == 6 ? 2u : 1u ) };
		rays.push_back(
			{ simd_make_float4( eye, float( q != 0 ) ), simd_make_float4( dir, float( source ) ), mask } );
	};
	add( -origin, V3{ 1, 0, 0 }, 0 );
	add( -origin, V3{ 0, 0, -1 }, 0 );
	for ( int i = 0; i < 12288; ++i ) {
		const unsigned id = rng() % lights.size();
		const V3 target = bins.lamps[id].xyz;
		const V3 unit = simd_normalize( V3{ rand(), rand(), rand() } );
		const V3 eye = target - ( 12.f + 3300.f * std::abs( rand() ) ) * unit;
		const V3 to = simd_normalize( target - eye );
		const V3 ortho = simd_normalize( simd_cross( to, V3{ .7f, .5f, .1f } ) );
		const float c = 1.f - .5f * std::pow( .09f * rand(), 2.f );
		add( eye, c * to + std::sqrt( 1.f - c * c ) * ortho, id );
	}
	auto device = queue.device;
	auto upload = [&]( const auto& v ) {
		return [device newBufferWithBytes:v.data()
								   length:v.size() * sizeof( v[0] )
								  options:MTLResourceStorageModeShared];
	};
	auto out = [device newBufferWithLength:rays.size() * sizeof( Sample ) options:MTLResourceStorageModeShared];
	auto cmd = [queue commandBuffer];
	auto encoder = [cmd computeCommandEncoder];
	[encoder setComputePipelineState:pipeline];
	[encoder setBuffer:upload( bins.offsets ) offset:0 atIndex:0];
	[encoder setBuffer:upload( bins.ids ) offset:0 atIndex:1];
	[encoder setBuffer:upload( bins.lamps ) offset:0 atIndex:2];
	[encoder setBuffer:upload( rays ) offset:0 atIndex:3];
	[encoder setBuffer:out offset:0 atIndex:4];
	[encoder dispatchThreads:MTLSizeMake( rays.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
	[encoder endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Lamp image dispatch ", cmd.error );
	const Sample* test = static_cast<const Sample*>( out.contents );
	size_t found = 0, closed = 0, far = 0, empty = 0, gridQueries = 0;
	float peak = 0.f;
	for ( size_t i = 0; i < rays.size(); i++ ) {
		gridQueries += image::water( std::abs( rays[i].axis.z ) ).count;
		const Sample s = reference( bins, rays[i] );
		require( test[i].count == s.count && test[i].sources == s.sources,
				 "A source vanished or was visited twice" );
		require( test[i].accepted == s.accepted, "Blocked source accepted or luminous aperture rejected" );
		const float distanceCm = .5f * float( i % 6301u );
		const unsigned expected =
			distanceCm > 0.f && distanceCm < 3150.f ? 1u << unsigned( distanceCm / 787.5f ) : 0u;
		require( test[i].domeMask == expected, "Dome shell boundary changed" );
		require( std::abs( test[i].domeGain - bake::GasFarGain * smooth( ( distanceCm - 2750.f ) / 400.f ) ) <
					 .000001f,
				 "Dome aperture changed" );
		float err = std::abs( test[i].gain - s.gain );
		require( err <= .00004f, "Incorrect gain at source fade" );
		peak = std::max( err, peak );
		found += s.count;
		closed += !s.accepted;
		far += s.gain > 0.f;
		empty += s.count == 0;
	}
	require( closed > 0 && far > 0 && empty > 0 && found > far, "Weak coverage" );
	std::printf( "Origin %g %g %g, %zu rays, %zu queries, %zu visits, %zu with residual, %zu empty, %zu "
				 "occluders, max error %.8g\n",
				 origin.x, origin.y, origin.z, rays.size(), gridQueries, found, far, empty, closed, peak );
}
} // namespace
int main() {
	@autoreleasepool {
		auto gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "No Metal device" );
		auto code = program( gpu );
		auto queue = [gpu newCommandQueue];
		for ( V3 o : { V3{}, V3{ -10000.f, 2500.f, -500.f }, V3{ 7500.f, -5000.f, 200.f } } )
			station( queue, code, o );
	}
}
