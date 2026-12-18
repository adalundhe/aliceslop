#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Physics/SurfaceDraw.h"
#include "Game/Graphs/Generated/ContactFinish.hpp"
#include "Game/Graphs/Generated/ParticleOptics.hpp"
#include "Game/Lighting/ParticleTable.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>

using namespace orra;
namespace {
struct Sample {
	V4 at, face;
	V4 material{ .13f, .28f, .52f, .38f }, finish{ .68f, 0, 0, 0 };
};
struct Read {
	V4 colour, axis, light, query;
};
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
std::string source( const std::string& root, const char* name ) {
	std::ifstream file( root + "/" + name );
	check( file.good(), "Missing compiled surface input" );
	std::string code;
	std::string line;
	while ( std::getline( file, line ) )
		if ( line != "#pragma once" )
			code += line + "\n";
	return code;
}
void run( const std::string& root ) {
	std::string code = "#include <metal_stdlib>\nusing namespace metal;\nusing V4=float4;\n";
	for ( auto file :
		  { "Game/Graphs/Generated/ContactFinish.metal", "Game/Graphs/Generated/ParticleOptics.metal",
			"Game/Physics/SurfaceFrame.h", "Game/Physics/SurfaceAtlas.h", "Game/Physics/SurfaceDraw.h",
			"Game/Physics/Surface.metal" } )
		code += source( root, file );
	code += R"msl(
struct Sample { float4 at,face,material,finish; };
struct Read { float4 colour,axis,light,query; };
kernel void probe(const device Sample* requests[[buffer(0)]],
                  device Read* out[[buffer(1)]],const device SurfaceDraw& layers[[buffer(9)]],
                  uint i[[thread_position_in_grid]]){
    Sample a=requests[i];
    float3 n=a.face.xyz;
    const auto bare=orra::graph::ParticleOptics::evaluate({a.material.xyz,a.material.w,
                              a.finish.x,a.finish.y,a.finish.z,a.finish.w});
    float3 colour=bare.albedo;
    float rough=bare.roughness,conduct=a.finish.x;
    const float3 emitted=applySurface(layers,uint(a.at.w),a.at.xyz,n,n,colour,rough,conduct);
    // Include every active moving owner and one empty location.
    float4 probe=float4(0.f);
    if (i <= 128u && layers.atlas.count) {
        const uint owner=i==0u?0u:(i<=126u?i+204u:174u);
        const float3 p=layers.atlas.rows[0].centreRadiusCm.xyz+(i==128u?float3(0,0,32):float3(0));
        const auto range=chart_grid::lookup(layers.atlas,p,owner);
        uint hits=0;
        for(uint k=range.first;k<range.last;++k){
            const uint code=layers.atlas.codes[k];
            if(!chart_grid::belongs(range,code))break;
            if(layers.atlas.frameSlot[code&chart_grid::rowMask]==owner)++hits;
        }
        probe=float4(float(range.first),float(range.last),float(hits),float(owner));
    }
    out[i]={float4(colour,rough),float4(n,conduct),float4(emitted,0.f),probe};
}
)msl";
	const auto gpu = MTLCreateSystemDefaultDevice();
	check( gpu != nil, "Surface test requires Metal" );
	MTLCompileOptions* options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	NSError* error = nil;
	auto library = [gpu newLibraryWithSource:[NSString stringWithUTF8String:code.c_str()]
									 options:options
									   error:&error];
	if ( !library )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto kernel = [library newFunctionWithName:@"probe"];
	auto pipe = [gpu newComputePipelineStateWithFunction:kernel error:&error];
	if ( !pipe )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	SurfaceDraw layers{};
	layers.powder = { .72f, .61f, .54f, .94f };
	layers.page.count = 32;
	layers.page.spare[0] = 1u;
	layers.page.rows[0] = { { -100, 0, 0, 2 }, { 0, 0, 1, .018f }, { 0, .36f, 0, .25f } };
	layers.page.rows[31] = { { -100, 0, 0, 2 }, { 0, 0, 1, .032f }, { .48f, .23f, .61f, .25f } };
	layers.frameSlot[31] = 174;
	for ( auto& mask : layers.page.cells )
		mask = 1u | ( 1u << 31 );
	// Deliberately share space, hash cells, and normals. Only identity,
	// the plane test, and the facing test can reject these controls.
	std::vector<Sample> cases;
	for ( int mode = 0; mode < 5; ++mode )
		for ( int y = -11; y <= 11; ++y )
			for ( int x = -11; x <= 11; ++x )
				cases.push_back( { { -100.f + x * .19f, y * .19f, mode == 3 ? .31f : 0.f,
									 mode == 0	 ? 0.f
									 : mode == 2 ? 172.f
												 : 174.f },
								   { 0, 0, mode == 4 ? -1.f : 1.f, 0 } } );
	// Feed identical samples through each receiver's real dry and
	// damp optics. A refractive pane keeps its unclad optical law.
	const auto table = lighting::opticalTable();
	unsigned coatings = 0, inert = 0;
	for ( unsigned id :
		  { resources::Matter::Wood.data.materialSlot, resources::Matter::Glass.data.materialSlot,
			resources::Matter::Iron.data.materialSlot, resources::Matter::Limestone.data.materialSlot } ) {
		const auto& m = table[id];
		for ( float wet : { 0.f, .75f } ) {
			const V4 finish{ m.emissionMetal.w, wet, m.attenuationIor.w, m.asymmetry };
			const auto bare = graph::ParticleOptics::evaluate(
				{ m.baseRough.xyz, m.baseRough.w, finish.x, finish.y, finish.z, finish.w } );
			if ( wet ) {
				const bool coat = m.attenuationIor.w == 0.f && m.asymmetry == 0.f;
				const bool changed =
					simd_distance( m.baseRough, simd_make_float4( bare.albedo, bare.roughness ) ) > .00001f;
				check( changed == coat, "Receiver lost optical wetting contract" );
				coatings += changed;
				inert += !changed;
			}
			for ( float owner : { 0.f, 172.f, 174.f } )
				for ( float x : { -2.4f, -1.2f, 0.f, 1.5f, 2.2f } )
					cases.push_back( { { -100.f + x, 0, 0, owner }, { 0, 0, 1, 0 }, m.baseRough, finish } );
		}
	}
	check( coatings > 0 && inert > 0, "Missing damp or refractive control" );
	auto input = [gpu newBufferWithBytes:cases.data()
								  length:cases.size() * sizeof( Sample )
								 options:MTLResourceStorageModeShared];
	auto output = [gpu newBufferWithLength:cases.size() * sizeof( Read ) options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	for ( unsigned pass = 0; pass < 6; ++pass ) {
		const bool empty = pass == 5;
		if ( pass == 4 ) {
			const V3 shift{ 2500, -2500, 0 };
			for ( auto& sample : cases )
				sample.at.xyz += shift;
			for ( unsigned row : { 0u, 31u } )
				layers.page.rows[row].centreRadiusCm.xyz += shift;
			std::copy( cases.begin(), cases.end(), static_cast<Sample*>( input.contents ) );
		}
		if ( empty ) {
			// Reuse an allocation which still contains the old row bytes.
			chart_grid::Packing off( layers.atlas );
			off.finish();
			layers.page.count = 0;
		} else if ( pass ) {
			// Disable the prefix so a missing index cannot accidentally
			// return the same pictures. The last moving row is beyond 32.
			for ( auto& mask : layers.page.cells )
				mask = 0;
			layers.page.spare[0] = 0;
			chart_grid::Packing full( layers.atlas );
			constexpr uint64_t fixed = 1ull << 60, freeId = 5ull << 60;
			const auto add = [&]( uint64_t id, SurfaceStamp stamp, unsigned count, bool hot ) {
				const float fraction = 1.f / float( count );
				stamp.response.xyz *= fraction;
				stamp.normalDepthCm.w *= fraction;
				if ( hot )
					stamp.pigment.glow =
						__builtin_convertvector( V4{ .25f, .125f, .0625f, .125f } * fraction, simd_half4 );
				for ( unsigned i = 0; i < count; ++i )
					check( full.append( id, stamp ) == chart_grid::Append::Accepted, "Rejected valid chart" );
			};
			const unsigned copies = pass == 1 ? 1u : 512u;
			add( fixed, layers.page.rows[0], pass == 1 ? 1u : 367u, false );
			if ( pass == 1 )
				for ( unsigned i = 0; i < 877; ++i )
					add( freeId + i / 7, layers.page.rows[31], 1, false );
			add( freeId + 128, layers.page.rows[31], copies, true );
			full.place( freeId + 128, 173 );
			if ( pass == 1 )
				for ( unsigned i = 126; i-- > 0; )
					full.place( freeId + i, 204 + i );
			full.finish();
			if ( pass == 3 )
				layers.atlas.bounds = { 1, 0, 0, 0, 0, 0 }; // Disabled coverage control
			check( layers.atlas.count == 879 && !layers.atlas.unbound, "Incomplete test page" );
		}
		auto charts = [gpu newBufferWithBytes:&layers
									   length:sizeof( layers )
									  options:MTLResourceStorageModeShared];
		check( charts != nil, "Missing chart buffer" );
		auto command = [queue commandBuffer];
		auto encoder = [command computeCommandEncoder];
		[encoder setComputePipelineState:pipe];
		[encoder setBuffer:input offset:0 atIndex:0];
		[encoder setBuffer:output offset:0 atIndex:1];
		[encoder setBuffer:charts offset:0 atIndex:9];
		[encoder dispatchThreads:MTLSizeMake( cases.size(), 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[encoder endEncoding];
		[command commit];
		[command waitUntilCompleted];
		check( command.status == MTLCommandBufferStatusCompleted, "GPU surface probe failed" );
		auto* result = static_cast<const Read*>( output.contents );
		float peak = 0;
		unsigned changed = 0, clean = 0;
		for ( size_t i = 0; i < cases.size(); ++i ) {
			const auto& a = cases[i];
			const SurfaceStamp& stamp = layers.page.rows[a.at.w == 0 ? 0 : 31];
			const V3 radial = a.at.xyz - stamp.centreRadiusCm.xyz;
			const float u = ( empty || a.at.w == 172 || a.at.z != 0 || a.face.z < 0 )
								? 0.f
								: std::max( 0.f, 1.f - .25f * simd_length_squared( radial ) );
			const auto coverage = stamp.response.xyz * ( u * u );
			const auto bare = graph::ParticleOptics::evaluate(
				{ a.material.xyz, a.material.w, a.finish.x, a.finish.y, a.finish.z, a.finish.w } );
			const auto tint = graph::ContactFinish::evaluate( { bare.albedo, bare.roughness, a.finish.x,
																coverage.x, coverage.y, coverage.z,
																layers.powder.xyz, layers.powder.w } );
			const V3 n = simd_normalize( a.face.xyz - radial * ( stamp.normalDepthCm.w * u ) );
			const auto& measured = result[i];
			if ( i <= 128u && layers.atlas.count ) {
				const unsigned owner = i == 0 ? 0u : ( i <= 126 ? unsigned( i ) + 204u : 174u );
				const V3 p = layers.atlas.rows[0].centreRadiusCm.xyz + ( i == 128 ? V3{ 0, 0, 32 } : V3{} );
				const auto span = chart_grid::lookup( layers.atlas, p, owner );
				unsigned hits = 0;
				if ( i != 128 )
					for ( unsigned j = 0; j < layers.atlas.count; ++j )
						hits += layers.atlas.frameSlot[j] == owner;
				check( simd_all( measured.query ==
								 V4{ float( span.first ), float( span.last ), float( hits ), float( owner ) } ),
					   "Metal cell range, receiver count, or signed bound mismatch" );
			}
			const auto light = pass && a.at.w == 174.f ? ( 3.f * u * u ) * V4{ .25f, .125f, .0625f, 0 } : V4{};
			check( simd_all( simd_abs( measured.light - light ) < 3.e-5f ),
				   "Hot response leaked, duplicated or lost" );
			auto colour = simd_make_float4( tint.albedo, tint.roughness );
			auto axis = simd_make_float4( n, tint.metallic );
			check( simd_all( simd_abs( measured.colour - colour ) < 3.e-5f ) &&
					   simd_all( simd_abs( measured.axis - axis ) < 3.e-5f ),
				   "Receiver leakage, missing roughness, or CPU/Metal surface mismatch" );
			peak = std::max(
				{ peak, simd_length( measured.colour - colour ), simd_length( measured.axis - axis ) } );
			if ( u > 0 )
				++changed;
			else
				++clean;
		}
		check( empty ? ( !changed && clean == cases.size() ) : ( changed > 400 && clean > 1000 ),
			   "Surface cases incomplete" );
		std::printf( "Contact finish CPU/Metal %zu cases (%u coated %u clear), max norm error %.8g\n",
					 cases.size(), changed, clean, peak );
		std::printf( "Chart mode %u active %u index words %u\n", pass, layers.atlas.count, layers.atlas.used );
	}
	std::puts( "Metal cell coverage passed including cleared page and shifted owners" );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		run( argc == 2 ? argv[1] : "OrraMetal" );
	}
}
