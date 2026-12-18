// Compare the same published optical resource in C++ and Metal. The
// independent spectral oracle is in WaterColumnTest.cpp.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Lighting/Rays/Media.h"
#include <array>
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
namespace w = water_column;
struct Input {
	V4 source, into, tint;
	V4 extinction = { 1.f, 1.f, 1.f, 0.f };
};
struct Output {
	V4 sky, beam, control;
};
void require( bool ok, const char* message, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( string( message ) + ( error ? error.localizedDescription.UTF8String : "" ) );
}
string read( const string& path ) {
	std::ifstream f( path );
	require( bool( f ), path.c_str() );
	string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
	if ( s.starts_with( "#pragma once" ) )
		s.erase( 0, s.find( '\n' ) + 1 );
	return s + "\n";
}
string probe( const string& base, const string& source ) {
	return read( base + "/Game/Runtime/Shared.h" ) + read( base + "/Game/Lighting/Transport.h" ) +
		   read( source + "/Game/Lighting/Rays/WaterColumn.h" ) +
		   read( source + "/Game/Lighting/Rays/Media.h" ) +
		   R"METAL(
struct Signal { float4 source,into,tint,extinction; };
struct Result { float4 sky,beam,control; };
kernel void sample_water(constant DistrictMedia& medium [[buffer(0)]],
    const device Signal* rays [[buffer(1)]],device Result* records [[buffer(2)]],
    uint i [[thread_position_in_grid]]){
    Signal q=rays[i];
    auto c=water_column::column(q.extinction.xyz,q.extinction.xyz*q.source.w,float3(q.tint.w),
                                q.tint.xyz,q.into.w,-q.into.z);
    float3 sky=water_column::sky(c,medium.window);
    float3 beam=water_column::beam(c,q.source.xyz,q.into.xyz,1.f/medium.scatterIor.w,medium.lossPhase.w);
    const float eta=1.f/medium.scatterIor.w;
    const float t=transport::dielectric(q.source.z,eta).cosT;
    const float path=1.f/t+1.f/c.view;
    const float trans=water_column::beer(c.tau,path).x;
    const float loss=water_column::removed(c.tau.x*path,trans);
    records[i]={float4(sky,c.view),float4(beam,c.tau.x),float4(1.f-trans,loss,t,eta)};
}
)METAL";
}
Output sample( const lighting::DistrictMedia& medium, Input q ) {
	auto c = w::column( q.extinction.xyz, q.extinction.xyz * q.source.w, V3{ 1, 1, 1 } * q.tint.w, q.tint.xyz,
						q.into.w, -q.into.z );
	return {
		simd_make_float4( w::sky( c, medium.window ), c.view ),
		simd_make_float4( w::beam( c, q.source.xyz, q.into.xyz, 1.f / medium.scatterIor.w, medium.lossPhase.w ),
						  c.tau.x ),
		V4{} };
}
void run( const string& base, const string& source, const lighting::refraction::WaterState* state = nullptr ) {
	auto gpu = MTLCreateSystemDefaultDevice();
	require( gpu != nil, "Missing Metal device" );
	auto q = [gpu newCommandQueue];
	require( q != nil, "Allocate queue" );
	auto shader = probe( base, source );
	auto settings = [MTLCompileOptions new];
	settings.mathMode = MTLMathModeSafe;
	settings.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* error = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:shader.c_str()]
								 options:settings
								   error:&error];
	require( lib != nil, "Water probe build ", error );
	auto fn = [lib newFunctionWithName:@"sample_water"];
	require( fn != nil, "Water probe function" );
	auto pipeline = [gpu newComputePipelineStateWithFunction:fn error:&error];
	require( pipeline != nil, "Water probe pipeline ", error );
	auto medium = lighting::medium();
	if ( state ) {
		lighting::bindWater( medium, *state );
		std::printf( "Water T %.2f K density %.5f index %.8f\n", state->temperatureK, state->densityKgM3,
					 medium.scatterIor.w );
	}
	const float eta = 1.f / medium.scatterIor.w;
	const float edge = std::sqrt( 1.f - eta * eta );
	std::vector<Input> rows;
	for ( float mu : { .01f, .125f, .31f, .56f, .644f, .661f, .66122f, std::nextafter( edge, 0.f ), edge,
					   std::nextafter( edge, 1.f ), .66124f, .667f, .715f, .833f, .95f, 1.f } ) {
		float x = std::sqrt( 1.f - mu * mu );
		for ( float height : { 0.f, .05f, .5f, .7f, 1.f } ) {
			for ( float side : { -1.f, 1.f } ) {
				for ( float tau :
					  { 0.f, 1.e-8f, .0005f, .015624f, .015626f, .031249f, .031251f, .1f, 1.1f, 9.f } ) {
					const V4 toward = { side * std::sqrt( 1.f - height * height ), 0, height, .72f };
					rows.push_back( { toward, { x, 0, -mu, tau }, { 0.f, .092f, 1.f, .093f } } );
				}
			}
		}
		rows.push_back( { { 0, 0, 1, 0 }, { x, 0, -mu, 1.f }, { .1f, .5f, 1.f, 0.f } } );
	}
	// Test the zero volume-event limit per band, including all-clear.
	for ( unsigned mask = 0; mask < 8; ++mask ) {
		const V4 ext = { ( mask & 1 ) ? .125f : 0.f, ( mask & 2 ) ? .25f : 0.f, ( mask & 4 ) ? .75f : 0.f,
						 0.f };
		for ( float depth : { .1f, 200.f } )
			rows.push_back( { { .6f, 0, .8f, .5f }, { -.6f, 0, -.8f, depth }, { .3f, .2f, .7f, .25f }, ext } );
	}
	auto input = [gpu newBufferWithBytes:rows.data()
								  length:rows.size() * sizeof( Input )
								 options:MTLResourceStorageModeShared];
	auto output = [gpu newBufferWithLength:rows.size() * sizeof( Output ) options:MTLResourceStorageModeShared];
	require( input && output, "Water probe buffers" );
	size_t count = 0;
	float peak = 0.f, direct = 0.f;
	float oldLoss = 0.f, newLoss = 0.f, isotropic = 0.f;
	for ( float g : { medium.lossPhase.w, 0.f, -.55f, -.9f, -.99f, -.999f, -.9999f, -.99999f,
					  std::nextafter( -1.f, 0.f ) } ) {
		medium.lossPhase.w = g;
		medium.window = w::skyWindow( medium.scatterIor.w, g );
		auto cmd = [q commandBuffer];
		auto e = [cmd computeCommandEncoder];
		[e setComputePipelineState:pipeline];
		[e setBytes:&medium length:sizeof medium atIndex:0];
		[e setBuffer:input offset:0 atIndex:1];
		[e setBuffer:output offset:0 atIndex:2];
		[e dispatchThreads:MTLSizeMake( rows.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[e endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Water probe command ", cmd.error );
		auto result = static_cast<const Output*>( output.contents );
		unsigned misses = 0;
		for ( size_t i = 0; i < rows.size(); ++i ) {
			auto ref = sample( medium, rows[i] );
			auto value = result[i];
			require( value.sky.w == ref.sky.w && value.beam.w == ref.beam.w, "Water column ABI" );
			auto ray = rows[i];
			if ( ray.source.z == 1.f && ray.into.z == -1.f && ray.into.w > 0.f ) {
				const double expected = -std::expm1( -2. * ray.into.w );
				oldLoss = std::max( oldLoss, float( std::abs( value.control.x / expected - 1. ) ) );
				newLoss = std::max( newLoss, float( std::abs( value.control.y / expected - 1. ) ) );
				if ( ray.into.w == .0005f && g == -.9999f && ray.source.x >= 0.f ) {
					const float cpu = 1.f - std::exp( -2.f * ray.into.w );
					std::printf(
						"Thin-path loss original CPU %.9g GPU %.9g delta %.7g, stable GPU %.9g exact %.9g\n",
						cpu, value.control.x, std::abs( cpu - value.control.x ) / cpu, value.control.y,
						expected );
				}
			}
			if ( ray.tint.z == 1.f && ray.source.z == 1.f && ray.into.z == -1.f )
				isotropic = std::max(
					isotropic,
					std::abs(
						value.beam.z -
						sample( medium, Input{ ray.source, ray.into, { 1, 1, 1, ray.tint.w } } ).beam.x ) );
			for ( unsigned k = 0; k < 3; ++k ) {
				float sky = value.sky[k], key = value.beam[k];
				require( std::isfinite( ref.sky[k] + ref.beam[k] ), "Nonfinite CPU liquid path" );
				require( std::isfinite( sky + key ) && sky >= 0.f && key >= 0.f && sky <= 1.f,
						 "Invalid water return" );
				peak = std::max( peak, std::abs( sky - ref.sky[k] ) );
				const float delta = std::abs( key - ref.beam[k] ) / ( 1.f + ref.beam[k] );
				if ( delta >= 2.e-5f && misses++ < 3 ) {
					std::printf( "Beam mismatch g %.9g sample %zu c %u mu %.9g H %.9g tau %.9g CPU %.9g GPU "
								 "%.9g delta %.9g, cosT %.9g %.9g eta %.9g %.9g\n",
								 g, i, k, -ray.into.z, ray.source.z, ray.into.w, ref.beam[k], key, delta,
								 transport::dielectric( ray.source.z, eta ).cosT, value.control.z, eta,
								 value.control.w );
				}
				direct = std::max( direct, delta );
				++count;
			}
		}
	}
	std::printf( "%s water, %zu scalar comparisons each. Sky peak %.7g, beam with unit floor %.7g\n",
				 gpu.name.UTF8String, count, peak, direct );
	std::printf( "Isotropic endpoint %.7g, removed fraction original %.7g stable %.7g relative to double\n",
				 isotropic, oldLoss, newLoss );
	std::fflush( stdout );
	require( isotropic < 2.e-6f && newLoss < 3.e-6f && oldLoss > .01f, "Thin-column GPU control" );
	require( peak < 2.e-5f && direct < 2.e-5f, "Water probe comparison" );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			const string base = argc > 1 ? argv[1] : "OrraMetal";
			run( base, argc > 2 ? argv[2] : base );
			using Water = lighting::refraction::WaterState;
			for ( auto state : { Water{ 273.15, 999.84 }, Water{ 373.15, 958.77 }, Water{ 473.15, 870.94 } } )
				run( base, argc > 2 ? argv[2] : base, &state );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Water probe failure %s\n", e.what() );
			return 1;
		}
	}
}
