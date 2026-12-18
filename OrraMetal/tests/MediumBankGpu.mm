#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Lighting/Rays/LiquidPublisher.hpp"
#include <cstring>
#include <memory>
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
kernel void route(constant MediumBank& scene[[buffer(10)]],
                     const device float4* points[[buffer(0)]],
                     device float4* output[[buffer(1)]],uint i[[thread_position_in_grid]]){
   const uint slot=findMedium(scene,points[i].xyz);
   constant DistrictMedia& m=scene.records[slot];
   float3 scatter=m.scatterIor.xyz;
   float3 loss=m.molecular.xyz+m.lossPhase.xyz+scatter;
   auto c=water_column::column(loss,scatter,m.bedThickness.xyz,float3(1.f),points[i].w,.75f);
   output[i]=float4(float(slot),m.scatterIor.w,water_column::sky(c,m.window).x,
                      transport::dielectric(.27f,1.f/m.scatterIor.w).reflection);
}
)METAL";
}
namespace p = physics::liquids;
namespace m = engine::physics::thermo::catalog;
namespace l = lighting;
using Region = p::LiquidSurface;
Region surface( const p::Profile& profile, unsigned id, V3 centre, double temperatureK, float cm = 30.f ) {
	return { id, centre - V3{ 50, 50, cm }, centre + V3{ 50, 50, 0 }, &profile,
			 p::evaluate( profile, temperatureK, p::atmospherePa ) };
}
void run( const string& base, const string& source ) {
	auto gpu = MTLCreateSystemDefaultDevice();
	require( gpu != nil, "No Metal device" );
	NSError* error = nil;
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:probe( base, source ).c_str()]
								 options:opts
								   error:&error];
	require( lib != nil, "Liquid lookup shader ", error );
	auto pipe = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"route"] error:&error];
	require( pipe != nil, "Liquid lookup pipeline ", error );
	auto queue = [gpu newCommandQueue];
	const auto dry = l::medium();
	auto page = std::make_unique<l::MediumBank>();
	l::LiquidPublisher publisher;
	std::vector<Region> bodies;
	std::vector<V4> points;
	float worst = 0.f;
	size_t covered = 0, n = 0;
	for ( int direction : { 1, -1 } ) {
		for ( V3 offset : { V3{ 0, 0, 0 }, V3{ 210000, -335000, 1200 } } ) {
			points.clear();
			bodies.clear();
			for ( int j = 0; j < 2; ++j )
				for ( int k = 0; k < 6; ++k ) {
					const auto& profile = m::all[k];
					const V3 centre = offset + V3{ ( k - 3 ) * 100.f, 0, -30.f - j * 300.f };
					bodies.push_back(
						surface( profile, bodies.size() + 1, centre, j ? 300.15 : 293.15, j ? .1f : 200.f ) );
					for ( int x = -25; x <= 25; ++x )
						for ( int y = -10; y <= 10; ++y )
							points.push_back(
								simd_make_float4( centre + V3{ 2.f * x, 5.f * y, 0.f }, j ? .1f : 200.f ) );
				}
			if ( direction < 0 )
				std::reverse( bodies.begin(), bodies.end() );
			points.push_back( simd_make_float4( offset, .1f ) );
			points.push_back( simd_make_float4( offset + V3{ 0, -90, -30 }, .1f ) );
			publisher.publish( *page, dry, bodies );
			require( page->count.y == 12, "Distinct liquids merged" );
			require( publisher.quadratures() == 12, "Redundant sky solve after rebase" );
			for ( int j = 0; j < 2; ++j )
				for ( int k = 0; k < 6; ++k ) {
					const auto& profile = m::all[k];
					const float expect =
						float( l::refraction::resolve(
								   profile, p::evaluate( profile, j ? 300.15 : 293.15, p::atmospherePa ) )
								   .inAir );
					for ( float x : { -50.f, -43.f, 0.f, 49.5f } ) {
						unsigned slot =
							l::findMedium( *page, offset + V3{ ( k - 3 ) * 100.f + x, 0, -30.f - j * 300.f } );
						require( slot && page->records[slot].scatterIor.w == expect,
								 "Signed station or shared edge lost" );
						require( ( page->records[slot].molecular.x == 0.f ) == ( k >= 2 ),
								 "Wrong solvent spectrum" );
					}
				}
			auto b = [gpu newBufferWithBytes:page.get()
									  length:sizeof( *page )
									 options:MTLResourceStorageModeShared];
			const size_t bytes = sizeof( V4 ) * points.size();
			auto input = [gpu newBufferWithBytes:points.data()
										  length:bytes
										 options:MTLResourceStorageModeShared];
			auto output = [gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
			require( b && input && output, "Optical volume buffers" );
			auto cmd = [queue commandBuffer];
			auto enc = [cmd computeCommandEncoder];
			[enc setComputePipelineState:pipe];
			[enc setBuffer:b offset:0 atIndex:10];
			[enc setBuffer:input offset:0 atIndex:0];
			[enc setBuffer:output offset:0 atIndex:1];
			[enc dispatchThreads:MTLSizeMake( points.size(), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			require( cmd.status == MTLCommandBufferStatusCompleted, "Lookup command ", cmd.error );
			auto result = static_cast<const V4*>( output.contents );
			for ( size_t i = 0; i < points.size(); ++i ) {
				const auto pnt = points[i];
				const unsigned index = l::findMedium( *page, pnt.xyz );
				require( index ? i + 2 < points.size() : i + 2 >= points.size(), "Outside of liquid plan" );
				const auto& medium = page->records[index];
				auto c =
					w::column( medium.molecular.xyz + medium.lossPhase.xyz + medium.scatterIor.xyz,
							   medium.scatterIor.xyz, medium.bedThickness.xyz, V3{ 1, 1, 1 }, pnt.w, .75f );
				V4 reference = { float( index ), medium.scatterIor.w, w::sky( c, medium.window ).x,
								 transport::dielectric( .27f, 1.f / medium.scatterIor.w ).reflection };
				require( reference.x == result[i].x && reference.y == result[i].y, "GPU lookup disagrees" );
				const float d = simd_reduce_max( simd_abs( result[i] - reference ) );
				if ( !( std::isfinite( d ) && std::isfinite( reference.z ) && std::isfinite( result[i].z ) &&
						d < 2.e-5f ) ) {
					std::fprintf(
						stderr, "Bad radiance at %zu slot %u eta %.7g, cpu %.8g gpu %.8g, Fresnel %.8g %.8g\n",
						i, index, medium.scatterIor.w, reference.z, result[i].z, reference.w, result[i].w );
					throw std::runtime_error( "Radiance disagreement" );
				}
				worst = std::max( worst, d );
				covered += ( index != 0 );
				++n;
			}
		}
	}
	const auto before = *page;
	auto reject = [&]( std::vector<Region> f ) {
		bool failed = false;
		try {
			publisher.publish( *page, dry, f );
		} catch ( const std::logic_error& ) {
			failed = true;
		}
		require( failed && std::memcmp( &before, page.get(), sizeof( before ) ) == 0,
				 "Invalid state replaced current frame" );
	};
	auto b = bodies;
	b[1].profile = nullptr;
	reject( b );
	b = bodies;
	b[2].id = b[0].id;
	reject( b );
	b = bodies;
	b[1].lowerCm = b[0].lowerCm;
	b[1].upperCm = b[0].upperCm;
	reject( b );
	b = bodies;
	b[1].upperCm = b[1].lowerCm;
	reject( b );
	b = bodies;
	b[1].properties.kelvin = -1;
	reject( b );
	b.resize( 65 );
	reject( b );
	b.clear();
	for ( int i = 0; i < 64; ++i )
		b.push_back( surface( m::FreshWater, i + 1, V3{ i * 100.f, 0, 1 }, 274. + i ) );
	publisher.publish( *page, dry, b );
	require( page->count.y == 64, "At capacity" );
	for ( unsigned i = 0; i < 64; ++i ) {
		const auto& record = page->records[i + 1];
		auto ref = w::skyWindow( record.scatterIor.w, record.lossPhase.w );
		require( simd_equal( ref.legs, record.window.legs ), "Sky cache eviction" );
	}
	publisher.publish( *page, dry, {} );
	require( l::findMedium( *page, { 0, 0, 1 } ) == 0 && page->records[0].scatterIor.w == dry.scatterIor.w,
			 "Stale after dry" );
	std::printf(
		"%s %zu routed, %zu wet, peak %g, six negative controls, capacity 64 and dry reset. Bytes %zu\n",
		gpu.name.UTF8String, n, covered, worst, sizeof( *page ) );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			const string base = argc > 1 ? argv[1] : "OrraMetal";
			run( base, argc > 2 ? argv[2] : base );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Liquid survey failure %s\n", e.what() );
			return 1;
		}
	}
}
