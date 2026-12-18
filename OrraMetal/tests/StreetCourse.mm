#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Core/Scene.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <vector>

// Read back the actual street chart including hydraulic and texture coordinates.
// Deliberately keep all probes in centimetres, without using screen coordinates.
int main() {
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if ( !device )
			return 2;
		NSError* error = nil;
		NSString* bed = [NSString stringWithContentsOfFile:@"OrraMetal/Game/City/StreetBed.h"
												  encoding:NSUTF8StringEncoding
													 error:&error];
		NSString* paving = [NSString stringWithContentsOfFile:@"OrraMetal/Game/City/Paving.metal"
													 encoding:NSUTF8StringEncoding
														error:&error];
		if ( !bed || !paving ) {
			NSLog( @"%@", error );
			return 2;
		}
		NSString* src = [[bed stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""]
			stringByAppendingString:@"\nusing namespace metal;\n"];
		src = [[src stringByAppendingString:paving] stringByAppendingString:[NSString stringWithUTF8String:R"(
     kernel void survey(device const float2* p[[buffer(0)]],device float4* result[[buffer(1)]],
                        uint i[[thread_position_in_grid]]){
       float2 a=p[i];
       auto c=street::courseAt(a);
       auto close=street::paving(a,.11f);
       auto far=street::paving(a,5.6f);
       float2 du=street::courseAt(a+float2(.25,0)).position-c.position;
       float2 dv=street::courseAt(a+float2(0,.25)).position-c.position;
       result[4*i]=float4(du,dv);
       result[4*i+1]=float4(close.chipUV,far.chipUV);
       result[4*i+2]=float4(close.slope,close.recessCm,close.porosity);
       result[4*i+3]=float4(float(c.swapped),c.edge,close.joint,close.rose);
     }
   )"]];
		auto lib = [device newLibraryWithSource:src options:nil error:&error];
		if ( !lib ) {
			NSLog( @"%@", error );
			return 3;
		}
		auto shader = [device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"survey"]
															error:&error];
		if ( !shader ) {
			NSLog( @"%@", error );
			return 4;
		}
		// Match the survey kernel's float2 and float4 in either scene layout.
		using V2 = simd_float2;
		using V4 = simd_float4;
		std::vector<V2> p;
		std::vector<bool> swap;
		// North-south footway at the actual quay start. The old projection
		// returned (10545,105) for *all* Y alongside this stretch.
		for ( V2 origin : { V2{ 10000, 0 }, V2{ 0, 0 }, V2{ -495000, 140000 }, V2{ 930000, -690000 } } ) {
			for ( float across : { 545.f, -545.f, 410.f, -410.f, 96.f, -96.f } ) {
				for ( int i = 0; i < 192; ++i ) {
					float station = 2470.f + i * 1.125f;
					for ( bool alongY : { true, false } ) {
						V2 step = alongY ? V2{ across, station } : V2{ station, across };
						p.push_back( origin + step );
						swap.push_back( alongY == ( std::abs( across ) > 383.f ) );
					}
				}
			}
		}
		auto in = [device newBufferWithBytes:p.data()
									  length:p.size() * sizeof( V2 )
									 options:MTLResourceStorageModeShared];
		auto out = [device newBufferWithLength:p.size() * 4 * sizeof( V4 )
									   options:MTLResourceStorageModeShared];
		auto queue = [device newCommandQueue];
		auto cb = [queue commandBuffer];
		auto pass = [cb computeCommandEncoder];
		[pass setComputePipelineState:shader];
		[pass setBuffer:in offset:0 atIndex:0];
		[pass setBuffer:out offset:0 atIndex:1];
		[pass dispatchThreads:MTLSizeMake( p.size(), 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( shader.threadExecutionWidth, 1, 1 )];
		[pass endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted )
			return 5;
		const auto* values = static_cast<const V4*>( out.contents );
		unsigned rose = 0, joints = 0, faces = 0;
		for ( size_t i = 0; i < p.size(); ++i ) {
			auto d = values[4 * i], uv = values[4 * i + 1], s = values[4 * i + 2], m = values[4 * i + 3];
			assert( std::abs( d.x * d.w - d.z * d.y ) == .0625f );
			assert( m.x == float( swap[i] ) );
			assert( simd_all( uv.xy == uv.zw ) && simd_reduce_min( uv ) > 0.f && simd_reduce_max( uv ) < 1.f );
			assert( simd_length( s.xy ) < 1.f && s.z >= 0.f && s.z < 5.f && s.w >= 0.f && s.w <= 1.f );
			assert( m.z >= 0.f && m.z <= 1.f );
			rose += m.w > .3f;
			joints += m.z > .5f;
			faces += m.z == 0;
		}
		assert( joints > 0 && rose > 0 && faces > joints );
		std::printf( "Course survey %zu positions, %u face interiors, %u joints, %u rose samples. Both axes "
					 "independent, no pitch drift.\n",
					 p.size(), faces, joints, rose );
	}
}
