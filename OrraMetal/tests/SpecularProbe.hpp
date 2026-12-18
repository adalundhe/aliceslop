#pragma once
#import <Metal/Metal.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace render_test {
// Independence from the implementation matters at the peak. For unit light,
// black albedo and a dielectric at normal incidence, F0/(4*pi*r^4) is exact.
// Use the same representable inputs as the packed reservoir, including a
// control away from the polished end of the material range.
inline constexpr std::array<float, 6> finishes = { .02f, .025f, .032f, .05f, .128f, .74f };
inline float width( float r ) {
	return std::round( r * 65535.f ) / 65535.f;
}
inline void checkPeak( const char* name, float r, float actual ) {
	const double expected = .01 / ( 3.141592653589793 * std::pow( double( r ), 4 ) );
	if ( !std::isfinite( actual ) || std::abs( actual / expected - 1. ) > 2e-5 ) {
		std::fprintf( stderr, "%s r %.8g got %.8g expected %.8g\n", name, r, actual, expected );
		throw std::runtime_error( std::string( "Incorrect specular peak in " ) + name );
	}
}
inline void peaks( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib, const char* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:@"specularPeaks"];
	NSError* err = nil;
	id<MTLComputePipelineState> pipe = fn ? [gpu newComputePipelineStateWithFunction:fn error:&err] : nil;
	if ( !pipe )
		throw std::runtime_error( std::string( "Metal peak probe unavailable in " ) + name );
	auto samples = finishes;
	for ( float& r : samples )
		r = width( r );
	id<MTLBuffer> buf =
		[gpu newBufferWithBytes:samples.data() length:sizeof( samples ) options:MTLResourceStorageModeShared];
	id<MTLCommandBuffer> job = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [job computeCommandEncoder];
	if ( !buf || !enc )
		throw std::runtime_error( "Metal peak probe allocation failed" );
	[enc setComputePipelineState:pipe];
	[enc setBuffer:buf offset:0 atIndex:0];
	[enc dispatchThreads:MTLSizeMake( samples.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( samples.size(), 1, 1 )];
	[enc endEncoding];
	[job commit];
	[job waitUntilCompleted];
	if ( job.status != MTLCommandBufferStatusCompleted )
		throw std::runtime_error( "Metal peak probe failed" );
	const float* out = static_cast<const float*>( buf.contents );
	for ( size_t i = 0; i < samples.size(); ++i )
		checkPeak( name, samples[i], out[i] );
	std::printf( "%s dielectric peaks at .020, .025, .032, .050, .128, .740: %g %g %g %g %g %g\n", name, out[0],
				 out[1], out[2], out[3], out[4], out[5] );
}
} // namespace render_test
