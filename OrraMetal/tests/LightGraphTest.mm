#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Lighting/Daylight.hpp"
#include "Game/Lighting/Incandescence.h"
#include "Game/Lighting/ParticleTable.hpp"
#include "Game/Graphs/Generated/GroundFilm.hpp"
#include "Game/Graphs/Generated/DisplayResponse.hpp"
#include "Game/Graphs/Generated/ParticleOptics.hpp"
#include <array>
#include <cassert>
#include <fstream>
#include <cstdio>
#include <vector>

using namespace orra;
namespace {
struct Input {
	V4 sky, ground, weather;
};
struct Output {
	V4 direct, water, pigment, phase, optics, incident, cloud, scattered, display, thermal, colour;
};
static_assert( sizeof( Input ) == 48 && sizeof( Output ) == 176 );
std::string read( const char* file ) {
	std::ifstream f( file );
	assert( f );
	return { std::istreambuf_iterator<char>{ f }, {} };
}
void test() {
	std::string code;
	for ( const char* file : { "OrraMetal/Game/Graphs/Generated/StormResponse.metal",
							   "OrraMetal/Game/Graphs/Generated/DirectSky.metal",
							   "OrraMetal/Game/Graphs/Generated/DisplayResponse.metal",
							   "OrraMetal/Game/Graphs/Generated/GroundFilm.metal",
							   "OrraMetal/Game/Graphs/Generated/ParticleOptics.metal" } ) {
		code += read( file );
		code += '\n';
	}
	code += read( "OrraMetal/Game/Lighting/Incandescence.h" );
	code += '\n';
	code += read( "OrraMetal/Game/Lighting/Transport.h" );
	code += '\n';
	const auto src = read( "OrraMetal/Game/Lighting/ParticleLight.metal" );
	const auto start = src.find( "struct OrraParticleCoefficients {" );
	const auto end = src.find( "inline float3 particleResponse" );
	assert( start < end && end < src.size() );
	code += src.substr( start, end - start );
	code += R"metal(
struct Input {float4 sky,ground,weather;};
struct Output {float4 direct,water,pigment,phase,optics,incident,cloud,scattered,display,thermal,colour;};
kernel void readLight(const device Input* rows[[buffer(0)]],
                      device Output* records[[buffer(1)]],
                      constant OrraParticleCoefficients* optical[[buffer(2)]],
                      constant float4* data[[buffer(3)]],
                      uint i[[thread_position_in_grid]]){
    Input in=rows[i];
    auto d=orra::graph::DirectSky::evaluate({in.sky.x,in.sky.y,in.sky.z,in.sky.w,
        data[0].xyz,data[1].xyz,data[2].xyz,data[0].w,data[1].w,data[2].w,data[3].x,data[3].y});
    auto w=orra::graph::GroundFilm::evaluate({in.ground.x,in.ground.y,in.ground.z,in.ground.w,
        in.weather.x,in.weather.y,in.weather.z,in.weather.w});
    const auto f=particleFinish(optical,1u+i%18u,in.weather.w);
    auto flash=orra::graph::StormResponse::evaluate({in.weather.x,in.weather.y,in.weather.z,
        data[4].xyz,data[4].w,data[3].z});
    auto tone=orra::graph::DisplayResponse::evaluate({in.weather.xyz*in.ground.w*in.weather.w});
    records[i]={float4(d.direct,d.exposure),float4(w.pooling,w.snowMask,w.wet,w.filmCover),
                float4(f.albedo,f.roughness),float4(d.cloud,w.slush,f.asymmetry,f.metal),
                float4(f.extinction,f.ior),float4(flash.incident,f.drop.innerPower),
                float4(flash.cloud,f.drop.meanCosine),
                float4(flash.scattered,f.drop.innerPower>0.f?transport::dropPhase(2.f*in.weather.y-1.f,1.f/f.ior,f.drop):0.f),float4(tone.linearRgb,0),
                float4(field_light::incandescence(float(i))*(1.f/128.f),0),
                field_light::thermalSample(float(i))};
}
)metal";
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	assert( gpu );
	NSError* error = nil;
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:code.c_str()]
										   options:options
											 error:&error];
	if ( !lib )
		fprintf( stderr, "%s\n", error.localizedDescription.UTF8String );
	assert( lib );
	id<MTLComputePipelineState> pipeline =
		[gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"readLight"] error:&error];
	assert( pipeline );
	constexpr unsigned count = 18 * 512;
	auto table = lighting::opticalTable();
	assert( simd_equal( field_light::incandescence( NAN ), V3{} ) );
	assert( simd_equal( field_light::incandescence( INFINITY ), V3{} ) );
	// Independent checks on knot temperatures in cd/m².
	for ( auto sample : { V2{ 800, .0080895f }, V2{ 1200, 139.34f }, V2{ 1500, 7740.3f }, V2{ 2600, 8278900.f },
						  V2{ 6500, 3.0725e9f } } )
		assert( std::abs( std::exp2( field_light::thermalSample( sample.x ).w ) / sample.y - 1.f ) < .00005f );
	const auto& d = resources::SkyResponse::Exterior.data;
	const auto& aStorm = resources::StormLight::CloudToGround.data;
	const V4 data[] = { simd_make_float4( d.moon, d.cloudLoss ),
						simd_make_float4( d.lowSun, d.wetCover ),
						simd_make_float4( d.highSun, d.hazeCover ),
						{ d.dayCompensation, d.zenithCompensation, aStorm.mistReturn, 0 },
						simd_make_float4( aStorm.incident, aStorm.cloudReturn ) };
	std::vector<Input> rows;
	std::vector<Output> expected;
	uint32_t seed = 1765;
	auto unit = [&]() {
		seed = 1664525 * seed + 1013904223;
		return ( seed >> 8 ) * ( 1.f / 16777215.f );
	};
	for ( unsigned i = 0; i < count; ++i ) {
		const auto air = weather::Sky::at( ( i * 131 ) % unsigned( weather::Sky::daySeconds * SimulationHz ) )
							 .outside( { -800, 630, 0 } );
		const lighting::Daylight direct( air );
		const auto& c = table[1 + i % 18];
		const float wet = i < 18 ? 0.f : i < 36 ? 1.f : unit();
		const V4 g{ unit(), 22.f * unit() - 11.f, air.liquid(), 80.f * unit() },
			w{ unit(), unit(), unit(), wet };
		rows.push_back( { { air.daylight, air.lightDirection.z, air.precipitation(), air.fog }, g, w } );
		const auto film = graph::GroundFilm::evaluate( { g.x, g.y, g.z, g.w, w.x, w.y, w.z, w.w } );
		graph::ParticleOptics::Trace trace{};
		const auto particle = graph::ParticleOptics::inspect(
			{ c.baseRough.xyz, c.baseRough.w, c.emissionMetal.w, wet, c.attenuationIor.w, c.asymmetry },
			trace );
		const auto flash = graph::StormResponse::evaluate(
			{ w.x, w.y, w.z, aStorm.incident, aStorm.cloudReturn, aStorm.mistReturn } );
		expected.push_back(
			{ simd_make_float4( direct.direct.xyz, direct.exposure ),
			  { film.pooling, film.snowMask, film.wet, film.filmCover },
			  simd_make_float4( particle.albedo, particle.roughness ),
			  { direct.direct.w, film.slush, c.asymmetry, c.emissionMetal.w },
			  c.attenuationIor,
			  simd_make_float4( flash.incident, c.drop.innerPower ),
			  simd_make_float4( flash.cloud, c.drop.meanCosine ),
			  simd_make_float4( flash.scattered,
								c.drop.innerPower > 0.f
									? transport::dropPhase( 2.f * w.y - 1.f, 1.f / c.attenuationIor.w, c.drop )
									: 0.f ),
			  simd_make_float4( graph::DisplayResponse::evaluate( { w.xyz * g.w * w.w } ).linearRgb, 0 ),
			  simd_make_float4( field_light::incandescence( float( i ) ) * ( 1.f / 128.f ), 0 ),
			  field_light::thermalSample( float( i ) ) } );
	}
	auto a = [gpu newBufferWithBytes:rows.data()
							  length:sizeof( Input ) * count
							 options:MTLResourceStorageModeShared];
	auto b = [gpu newBufferWithLength:sizeof( Output ) * count options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto cmd = [queue commandBuffer];
	auto e = [cmd computeCommandEncoder];
	[e setComputePipelineState:pipeline];
	[e setBuffer:a offset:0 atIndex:0];
	[e setBuffer:b offset:0 atIndex:1];
	[e setBytes:table.data() length:sizeof( table ) atIndex:2];
	[e setBytes:data length:sizeof( data ) atIndex:3];
	[e dispatchThreads:MTLSizeMake( count, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
	[e endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	assert( cmd.status == MTLCommandBufferStatusCompleted );
	const auto* found = static_cast<const Output*>( b.contents );
	float worst = 0;
	auto compare = [&]( V4 value, V4 ref ) {
		const auto error = simd_abs( value - ref );
		assert( simd_all( error < .00003f ) );
		worst = std::max( worst, simd_reduce_max( error ) );
	};
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& x = found[i];
		const auto& y = expected[i];
		compare( x.direct, y.direct );
		compare( x.water, y.water );
		compare( x.pigment, y.pigment );
		compare( x.phase, y.phase );
		compare( x.optics, y.optics );
		compare( x.incident, y.incident );
		compare( x.cloud, y.cloud );
		compare( x.scattered, y.scattered );
		compare( x.display, y.display );
		compare( x.thermal, y.thermal );
		compare( x.colour, y.colour );
		assert( simd_all( x.thermal >= 0.f ) && simd_all( x.colour.xyz >= 0.f ) );
		const V3 observer{ .2126390059f, .7151686788f, .0721923154f };
		assert( std::abs( simd_dot( x.colour.xyz, observer ) - 1.f ) < 2.e-6f );
		if ( i < 800 )
			assert( simd_equal( x.thermal, V4{} ) );
		if ( i > 0 ) {
			assert( found[i - 1].colour.w <= x.colour.w + .00001f );
			assert( simd_dot( found[i - 1].thermal.xyz, observer ) <=
					simd_dot( x.thermal.xyz, observer ) + 1.e-6f );
		}
	}
	printf( "%s, %u sky, discharge, deposition, display, thermal and 18 material samples, CPU vs Metal worst "
			"%.8g\n",
			gpu.name.UTF8String, count, worst );
}
} // namespace
int main() {
	@autoreleasepool {
		test();
	}
}
