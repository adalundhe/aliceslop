#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/Shared.h"
#include "Game/Physics/StreetFilm.h"
#include "Game/Lighting/Weather/Pond.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace orra;
namespace {
void hydrostatics() {
	for ( float d : { 0.f, .0001f, .026f, 1.f } )
		for ( float held : { 0.f, .005f, .028f, .14f } ) {
			assert( pond::opticalDepthCm( d, held, 0.f ) == d );
			assert( pond::opticalDepthCm( d, held, -.2f ) == d );
			assert( pond::opticalDepthCm( d, held, 1.f ) == d + .1f * held );
		}
	unsigned samples = 0;
	double worstArea = 0., worstStore = 0.;
	for ( float h : { .35f, .52f, .77f, 1.4f } ) {
		for ( float ratio : { 0.f, .000001f, .0001f, .01f, .1f, .25f, .49999f, .5f, .50001f, .6f, 1.f, 3.f } ) {
			const float d = h * ratio;
			auto f = pond::invert( d, h );
			for ( float w : { .016f, .08f, .31f, .45f } ) {
				double store = 0., area = 0.;
				constexpr int n = 8192;
				float prior = 1.f;
				for ( int i = 0; i < n; ++i ) {
					const float u = ( i + .5f ) / n;
					store += std::max( 0.f, f.headCm - u * h );
					float cover = pond::shoreline( f.fraction, u, w );
					assert( cover <= prior + .00001f && cover >= -.00001f && cover <= 1.00001f );
					prior = cover;
					area += cover;
					++samples;
				}
				worstArea = std::max( worstArea, std::abs( area / n - f.fraction ) );
				worstStore = std::max( worstStore, std::abs( store / n - d ) );
			}
		}
	}
	std::printf( "Flood inversion and filtered area %u samples, peak errors %.9g cm, %.9g area fraction\n",
				 samples, worstStore, worstArea );
	assert( worstStore < .000001 && worstArea < .000003 );
	for ( float pitch : { .08f, .5f, 2.f, 3.f, 9.f, 12.f } ) {
		for ( float q : { -.17f, 0.f, .24f, .31f, .63f, .95f } ) {
			float last = 0.f;
			for ( int i = 0; i <= 120; ++i ) {
				auto r = pond::resolve( i * .005f, .12f, .86f, .4f, q, .4f, pitch );
				assert( r.coverage + .00001f >= last && r.coverage <= 1.f && r.level <= r.coverage );
				last = r.coverage;
				if ( i == 0 )
					assert( r.coverage == 0 && r.level == 0 && r.pore == .86f );
			}
			assert( last > .99999f );
		}
		for ( float d : { .0001f, .001f, .003f, .012f, .05f, .1f, .3f } ) {
			auto deep = pond::resolve( d, .1f, 1.f, 0.f, .93f, .5f, pitch );
			auto high = pond::resolve( d, .1f, 1.f, 0.f, -.17f, .5f, pitch );
			assert( deep.coverage + .00001f >= high.coverage );
			if ( pitch >= 9.f )
				assert( std::abs( high.coverage - deep.coverage ) < 1.e-6f );
		}
	}
}
int trial( float exposedMm ) {
	const bool split = exposedMm >= 0.f;
	constexpr float baseMm = .056f;
	auto device = MTLCreateSystemDefaultDevice();
	if ( !device )
		return 2;
	NSError* error = nil;
	NSMutableString* source = [NSMutableString string];
	for ( NSString* part in @[
			  @"Game/Runtime/Shared.h", @"Game/Graphs/Generated/GroundFilm.metal",
			  @"Game/Lighting/Weather/Shelter.h", @"Game/City/StreetBed.h", @"Game/City/Paving.metal",
			  @"Game/Physics/StreetFilm.h", @"Game/Lighting/Weather/Pond.h",
			  @"Game/Lighting/Weather/Deposit.metal"
		  ] ) {
		auto text = [NSString stringWithContentsOfFile:[@"OrraMetal/" stringByAppendingString:part]
											  encoding:NSUTF8StringEncoding
												 error:&error];
		if ( !text ) {
			NSLog( @"%@", error );
			return 2;
		}
		[source appendString:[text stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""]];
		[source appendString:@"\n"];
	}
	[source appendString:[NSString stringWithUTF8String:R"(
kernel void receive(constant View* views[[buffer(0)]],device const float4* cells[[buffer(1)]],
                    device float4* result[[buffer(2)]],texture2d<half> cover[[texture(0)]],
                    uint i[[thread_position_in_grid]]){
    uint k=i%8, run=(i/8)%3, row=i/24;
    float3 p=float3(25.f+float(k)*50.f,25.f,0.f);
    float pitch=.1f+float(row%80)*.15f;
    auto bed=street::paving(float2(float(row)*17.75f, float(row%108)*6.07f),pitch);
    auto water=street_film::sample(cells,p);
    float3 n=float3(.28f,0,.96f),colour=float3(.12f,.26f,.77f);
    float rough=.73f,metal=0.f;
    const auto layer=surfaceWeather(views[run],float4(0),cover,p,float3(0,0,1),41,n,colour,rough,metal,bed,water,1.333f,pitch);
    result[4*i]=float4(colour,rough);
    result[4*i+1]=float4(n.xy,layer);
    result[4*i+2]=float4(bed.localPocketCm,bed.porosity,water.depthCm,water.wetness);
    result[4*i+3]=float4(bed.grade,water.velocityMps);
}
)"]];
	auto lib = [device newLibraryWithSource:source options:nil error:&error];
	if ( !lib ) {
		NSLog( @"%@", error );
		return 3;
	}
	auto state = [device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"receive"] error:&error];
	if ( !state ) {
		NSLog( @"%@", error );
		return 4;
	}
	constexpr unsigned n = 24 * 1024;
	using namespace orra::physics;
	std::vector<V4> film( ( split ? 2 : 1 ) + street_film::width() * street_film::width(), V4{ -1, 0, 0, 0 } );
	film[0] = { 0, 0, 0, ( split ? -1.f : 1.f ) / .14f };
	if ( split )
		film.back() = { baseMm, 0, 0, 0 };
	film[1] = { 0, 0, 0, 0 };						   // an authoritative dry patch
	film[2] = { 0, .14f, split ? exposedMm : 0.f, 0 }; // no mobile water
	film[3] = { .026f, .15f, 0, 0 };
	film[4] = { .08f, .13f, .24f, -.08f };
	film[5] = { .9f, .15f, 0, 0 };
	film[6] = { .9f, .15f, .72f, -.09f };
	// Unsupported positions 6 and 7 remain atmospheric only.
	std::array<View, 3> inputs{};
	inputs[1].climate.z = 1.f;
	inputs[2].climate.w = 1.f;
	auto view = [device newBufferWithBytes:inputs.data()
									length:sizeof inputs
								   options:MTLResourceStorageModeShared];
	auto water = [device newBufferWithBytes:film.data()
									 length:film.size() * sizeof( V4 )
									options:MTLResourceStorageModeShared];
	auto out = [device newBufferWithLength:n * 4 * sizeof( V4 ) options:MTLResourceStorageModeShared];
	auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
																   width:1008
																  height:1008
															   mipmapped:NO];
	desc.storageMode = MTLStorageModeShared;
	desc.usage = MTLTextureUsageShaderRead;
	auto field = [device newTextureWithDescriptor:desc];
	auto queue = [device newCommandQueue];
	unsigned specular = 0, ponds = 0, pore = 0, dry = 0, covered = 0, snow = 0;
	float worst = 0;
	std::vector<V4> open( n * 4 );
	for ( bool roof : { false, true } ) {
		std::vector<_Float16> page( 1008 * 1008, roof ? 480.f : 0.f );
		[field replaceRegion:MTLRegionMake2D( 0, 0, 1008, 1008 )
				 mipmapLevel:0
				   withBytes:page.data()
				 bytesPerRow:1008 * sizeof( _Float16 )];
		auto cb = [queue commandBuffer];
		auto pass = [cb computeCommandEncoder];
		[pass setComputePipelineState:state];
		[pass setBuffer:view offset:0 atIndex:0];
		[pass setBuffer:water offset:0 atIndex:1];
		[pass setBuffer:out offset:0 atIndex:2];
		[pass setTexture:field atIndex:0];
		[pass dispatchThreads:MTLSizeMake( n, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( state.threadExecutionWidth, 1, 1 )];
		[pass endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted ) {
			NSLog( @"%@", cb.error );
			return 5;
		}
		auto r = static_cast<const V4*>( out.contents );
		if ( !roof )
			std::copy_n( r, n * 4, open.data() );
		for ( unsigned i = 0; i < n; ++i ) {
			auto c = r[4 * i], a = r[4 * i + 1], b = r[4 * i + 2], g = r[4 * i + 3];
			unsigned k = i % 8, run = ( i / 8 ) % 3, row = i / 24;
			auto cell = street_film::sample( film.data(), { 25.f + k * 50.f, 25.f, 0.f } );
			assert( std::isfinite( simd_reduce_add( c + a + b + g ) ) && c.w >= 0.f && c.w <= 1.f );
			if ( !roof && run == 2 ) {
				assert( a.w > .999f && a.z < .001f );
				++snow;
				continue;
			}
			if ( k >= 6 ) {
				if ( roof || run == 0 ) {
					assert( c.w == .73f && a.z == 0.f && a.w == 0.f );
				} else
					assert( a.z > 0 && c.w < .73f );
				continue;
			}
			float pitch = .1f + float( row % 80 ) * .15f;
			const float surfaceMm = !split || k == 0 ? 0.f : k == 1 ? exposedMm : baseMm;
			assert( std::abs( cell.exposedMm - surfaceMm ) < 1.e-6f );
			// Independent unit conversion including stationary exposed storage.
			auto expected = pond::resolve( cell.depthCm + surfaceMm / 10.f, cell.retainedMm, cell.wetness,
										   simd_length_squared( cell.velocityMps ), b.x, b.y, pitch );
			worst = std::max( worst, std::abs( expected.coverage - a.z ) );
			assert( a.w == 0 && cell.valid && std::abs( cell.depthCm - b.z ) < .000001f );
			if ( roof ) {
				const auto reference = ( row * 24 + k ) * 4;
				assert( simd_equal( open[reference], c ) && simd_equal( open[reference + 1], a ) );
				++covered;
			}
			if ( k == 0 ) {
				assert( c.x == .12f && c.w == .73f && a.x == .28f && a.z == 0 );
				++dry;
			}
			if ( k == 1 ) {
				assert( c.x < .12f && c.w < .73f );
				if ( exposedMm <= 0.f ) {
					assert( a.z == 0 && a.x == .28f );
				} else if ( a.z > 0.f ) {
					++specular;
				}
				++pore;
			}
			if ( k == 2 && a.z > .08f )
				++ponds;
			if ( k == 4 )
				assert( a.z > .999f && c.w < .076f && std::abs( a.x ) < .0001f );
			if ( k == 5 )
				assert( a.z > .999f && c.w > .135f && c.w < .23f );
		}
	}
	std::printf( "Wet paving %u native samples. %u roof, %u dry, %u bound, %u local pool, %u snow. Worst "
				 "coverage delta %.9g\n",
				 n * 2, covered, dry, pore, ponds, snow, worst );
	std::printf( "Split store %u exposed %.5g mm. %u continuous samples in stationary cells\n",
				 unsigned( split ), std::max( 0.f, exposedMm ), specular );
	assert( exposedMm > 0.f ? specular > 100 : specular == 0 );
	assert( ponds > 200 && dry == 5120 && pore == 5120 && snow == 8192 && covered == 18432 && worst < .00005f );
	return 0;
}
} // namespace
int main() {
	@autoreleasepool {
		hydrostatics();
		for ( float exposed : { -1.f, 0.f, .028f, .056f } )
			if ( int error = trial( exposed ) )
				return error;
		return 0;
	}
}
