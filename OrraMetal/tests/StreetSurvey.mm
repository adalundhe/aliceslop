#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Physics/StreetFilm.h"
#include <vector>
#include <cstdio>
#include <cmath>
#include <stdexcept>
using namespace orra;
namespace sf = orra::physics::street_film;
namespace {
void check( bool a, const char* m ) {
	if ( !a )
		throw std::runtime_error( m );
}
void ranges() {
	double worst = 0;
	float last = -1;
	for ( int i = 0; i <= 64000; ++i ) {
		const float r = i / 20000.f;
		const float wet = float( i % 1024 ) / 1023.f;
		const float sky = float( i % 17 ) / 16.f;
		const float record = sf::markCoating( wet, sky, r );
		const auto c = sf::coating( record );
		check( record <= -1 && std::isnormal( record ) && c.cover == wet && c.sky == sky && c.grainMm >= last,
			   "Nonmonotone layer packing" );
		last = c.grainMm;
		const double bound = std::abs( c.grainMm - r );
		worst = std::max( worst, bound );
	}
	check( worst < .007, "Millimetre scale lost" );
	printf( "64,001 measured film tags. Max grain error %.6g mm\n", worst );
}
void trial( id<MTLDevice> device, bool safe ) {
	constexpr int side = sf::width(), N = side * side, first = 2 * N + 1;
	std::vector<V4> words( 1 + first );
	std::vector<V4> probes;
	words[0] = { -4900.f, -1900.f, -73.f, -1.f / .14f };
	for ( int j : { 0, 1, 77, 78, 79, 154, 155 } )
		for ( int i : { 0, 1, 77, 78, 79, 154, 155 } ) {
			int idx = j * side + i, sub = 1 << ( ( i + 2 * j ) % 4 );
			words[1 + idx] = { 1, .1f, 0, 0 };
			words[1 + N + 1 + idx] = { float( words.size() - 1 ), float( sub ), 0, 0 };
			for ( int k = 0; k < sub * sub; k++ ) {
				float z = ( k % 3 - 1 ) * 1.116f - .627f;
				const float wet = k % 5 == 0 ? 0.f : ( k % 2 ? .5f : 1.f );
				words.push_back( V4{ z, wet, ( k & 1 ? .07f : -.215f ), .017f * k } );
				// Untagged pages used the original quarter-area sky code.
				const float sky = ( i + j ) % 3 ? float( k % 17 ) / 16.f : float( k % 5 ) / 4.f;
				const float scale = .013f + .035f * k;
				const float encoded = ( i + j ) % 3 ? sf::markCoating( .125f, sky, scale ) : .125f + 8.f * sky;
				const auto contact = sf::coating( encoded );
				check( std::abs( contact.cover - .125f ) <= .5f / 1023 && contact.sky == sky &&
						   ( ( i + j ) % 3 ? std::abs( scale - contact.grainMm ) <= .004f
										   : contact.grainMm == -1 ),
					   "Lost layer or sky fraction" );
				words.push_back( V4{ .134f, .027f, encoded, float( k ) / 64.f } );
				const V2 mid = words[0].xy + 50.f * V2{ float( i ), float( j ) } +
							   50.f / sub * V2{ float( k % sub ) + .5f, float( k / sub ) + .5f };
				for ( float d : { -.5f, -.4999f, 0.f, .4999f, .5f } )
					for ( float h : { -.02f, 0.f, .05f } ) {
						auto p = mid + 50.f / sub * V2{ d, -d };
						probes.push_back( V4{ p.x, p.y, words[0].z, z + h } );
					}
			}
		}
	words[N + 1] = { .07f, 0, float( words.size() - 1 ), sf::surveyTag() };
	auto probe = probes.size();
	probes.push_back( V4{ -4900.01f, -990.f, -73.f, -2.f } );
	probes.push_back( V4{ 2900.f, -805.f, -73.f, -1.f } );
	probes.push_back( V4{ -1000.f, 2000.f, -64.f, .35f } );
	probes.push_back( V4{ -1000.f, 2000.f, -73.f, -3.1f } );
	NSError* failure = nil;
	auto code = [NSString stringWithContentsOfFile:@"OrraMetal/Physics/StreetFilm.h"
										  encoding:NSUTF8StringEncoding
											 error:&failure];
	check( code != nil, "Missing registered film sampler" );
	code = [code stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""];
	code = [@"#include <metal_stdlib>\nusing namespace metal;\n" stringByAppendingString:code];
	code =
		[code stringByAppendingString:
				  @"\nkernel void checkSurvey(device const float4* field[[buffer(0)]],device const float4* "
				  @"xy[[buffer(1)]],"
				  @"device float4* out[[buffer(2)]],uint i[[thread_position_in_grid]]){float4 p=xy[i];"
				  @"auto a=street_film::sampleAt(field,p.xyz,p.w);"
				  @"out[5*i]=float4(float(a.valid),a.depthCm,a.floorCm,a.levelCm);"
				  @"out[5*i+1]=float4(a.velocityMps,a.coverage,a.skyFraction);"
				  @"out[5*i+2]=float4(a.retainedMm,a.exposedFraction,a.wetness,a.foam);"
				  @"p.z+=p.w;auto "
				  @"b=street_film::sample(field,p.xyz);out[5*i+3]=float4(float(b.valid),b.depthCm,b.levelCm,"
				  @"b.exposedMm);out[5*i+4]=float4(a.grainMm,b.grainMm,b.exposedFraction,b.skyFraction);}\n"];
	auto options = [MTLCompileOptions new];
	if ( @available( macOS 15.0, * ) )
		options.mathMode = safe ? MTLMathModeSafe : MTLMathModeFast;
	auto library = [device newLibraryWithSource:code options:options error:&failure];
	if ( !library )
		NSLog( @"%@", failure );
	check( library != nil, "Film pipeline source" );
	auto program = [device newComputePipelineStateWithFunction:[library newFunctionWithName:@"checkSurvey"]
														 error:&failure];
	auto a = [device newBufferWithBytes:words.data()
								 length:words.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto b = [device newBufferWithBytes:probes.data()
								 length:probes.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto c = [device newBufferWithLength:probes.size() * 5 * sizeof( V4 ) options:MTLResourceStorageModeShared];
	auto queue = [device newCommandQueue];
	auto command = [queue commandBuffer];
	auto pass = [command computeCommandEncoder];
	[pass setComputePipelineState:program];
	[pass setBuffer:a offset:0 atIndex:0];
	[pass setBuffer:b offset:0 atIndex:1];
	[pass setBuffer:c offset:0 atIndex:2];
	[pass dispatchThreads:MTLSizeMake( probes.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( program.threadExecutionWidth, 1, 1 )];
	[pass endEncoding];
	[command commit];
	[command waitUntilCompleted];
	check( command.status == MTLCommandBufferStatusCompleted, "Metal did not complete" );
	auto* out = static_cast<const V4*>( c.contents );
	float largest = 0;
	unsigned misses = 0, valid = 0, wet = 0;
	for ( size_t i = 0; i < probes.size(); i++ ) {
		const auto p = probes[i];
		const auto v = sf::sampleAt( words.data(), p.xyz, p.w );
		const auto w = sf::sample( words.data(), p.xyz + V3{ 0, 0, p.w } );
		if ( i >= probe )
			check( !v.valid, "Coordinate crossed an absent support" );
		const V4 ref[] = { { float( v.valid ), v.depthCm, v.floorCm, v.levelCm },
						   { v.velocityMps.x, v.velocityMps.y, v.coverage, v.skyFraction },
						   { v.retainedMm, v.exposedFraction, v.wetness, v.foam },
						   { float( w.valid ), w.depthCm, w.levelCm, w.exposedMm },
						   { v.grainMm, w.grainMm, w.exposedFraction, w.skyFraction } };
		valid += v.valid;
		wet += v.depthCm > 0;
		for ( int j = 0; j < 5; j++ ) {
			float error = simd_reduce_max( simd_abs( out[5 * i + j] - ref[j] ) );
			largest = std::max( largest, error );
			misses += !( error <= 1.e-6f );
		}
	}
	printf( "Metal survey %s, %zu probes (%u surveyed %u wet), %u disagreements, largest %.9g\n",
			safe ? "safe" : "fast", probes.size(), valid, wet, misses, largest );
	fflush( stdout );
	check( !misses && valid > 3000 && wet > 100, "Metal and CPU disagree" );
}
} // namespace
int main() {
	@autoreleasepool {
		auto d = MTLCreateSystemDefaultDevice();
		check( d != nil, "No native Metal device" );
		ranges();
		trial( d, true );
		trial( d, false );
	}
}
