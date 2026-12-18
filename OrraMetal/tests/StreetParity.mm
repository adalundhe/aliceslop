#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/City/StreetBed.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
// Execute the actual shared profile in Metal and compare to the same
// chart consumed by the city. Step over negative wraps and inlet lips.
int main() {
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if ( !device )
			return 2;
		std::vector<orra::V2> anchors;
		for ( float x : { -999500.f, -12500.f, 0.f, 564.f, 1852.f, 785000.f } ) {
			for ( float y : { -5000.f, -411.f, -88.f, 0.f, 88.f, 411.f, 440.f, 5000.f } )
				for ( int i = -120; i <= 120; ++i )
					anchors.push_back( orra::V2{ x + i * 1.375f, y + i * .125f } );
		}
		NSError* error = nil;
		NSString* source = [NSString stringWithContentsOfFile:@"OrraMetal/Game/City/StreetBed.h"
													 encoding:NSUTF8StringEncoding
														error:&error];
		if ( !source ) {
			NSLog( @"%@", error );
			return 2;
		}
		source = [source stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""];
		source =
			[source stringByAppendingString:
						@"\nusing namespace metal;\nkernel void grade(device const float2* p[[buffer(0)]], "
						@"device float* out[[buffer(1)]],uint i[[thread_position_in_grid]]){auto "
						@"s=orra::street::profile(p[i]);out[5*i]=s.heightCm;out[5*i+1]=s.porosity;out[5*i+2]=s."
						@"permeabilityMmH;out[5*i+3]=s.grade.x;out[5*i+4]=s.grade.y;}\n"];
		MTLCompileOptions* options = [MTLCompileOptions new];
		if ( @available( macOS 15.0, * ) )
			options.mathMode = MTLMathModeSafe;
		auto library = [device newLibraryWithSource:source options:options error:&error];
		if ( !library ) {
			NSLog( @"%@", error );
			return 3;
		}
		auto program = [device newComputePipelineStateWithFunction:[library newFunctionWithName:@"grade"]
															 error:&error];
		if ( !program ) {
			NSLog( @"%@", error );
			return 4;
		}
		auto input = [device newBufferWithBytes:anchors.data()
										 length:anchors.size() * sizeof( orra::V2 )
										options:MTLResourceStorageModeShared];
		auto output = [device newBufferWithLength:anchors.size() * 5 * sizeof( float )
										  options:MTLResourceStorageModeShared];
		auto queue = [device newCommandQueue];
		auto command = [queue commandBuffer];
		auto pass = [command computeCommandEncoder];
		[pass setComputePipelineState:program];
		[pass setBuffer:input offset:0 atIndex:0];
		[pass setBuffer:output offset:0 atIndex:1];
		[pass dispatchThreads:MTLSizeMake( anchors.size(), 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( program.threadExecutionWidth, 1, 1 )];
		[pass endEncoding];
		[command commit];
		[command waitUntilCompleted];
		if ( command.status != MTLCommandBufferStatusCompleted )
			return 5;
		float* result = static_cast<float*>( output.contents );
		float peak[5] = {};
		for ( size_t i = 0; i < anchors.size(); ++i ) {
			auto s = orra::street::profile( anchors[i] );
			const float fields[] = { s.heightCm, s.porosity, s.permeabilityMmH, s.grade.x, s.grade.y };
			for ( unsigned k = 0; k < 5; ++k ) {
				auto diff = std::abs( fields[k] - result[i * 5 + k] );
				if ( !( diff < ( k >= 3 ? .00001f : .0005f ) ) ) {
					std::fprintf( stderr, "Divergent profile at %.4f %.4f, channel %u, CPU %.7f GPU %.7f\n",
								  anchors[i].x, anchors[i].y, k, fields[k], result[i * 5 + k] );
					return 6;
				}
				peak[k] = std::max( peak[k], diff );
			}
		}
		std::printf( "Street parity %zu points, max deltas %.8g %.8g %.8g %.8g %.8g\n", anchors.size(), peak[0],
					 peak[1], peak[2], peak[3], peak[4] );
	}
}
