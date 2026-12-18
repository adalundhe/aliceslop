#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <fstream>
#include "Game/Physics/RainAtlas.hpp"
#include "Game/Physics/LensFlux.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
void metal( const rain_path::Atlas& atlas, const std::vector<V4>& rays, const char* root ) {
	std::ifstream in( std::string( root ) + "/Game/Physics/RainPath.h" );
	check( in.good(), "Missing shared weather code" );
	std::string source = "#include <metal_stdlib>\nusing namespace metal;\n", line;
	while ( std::getline( in, line ) )
		if ( line != "#pragma once" )
			source += line + "\n";
	source += R"metal(
        kernel void applyPath(const device float4* page [[buffer(0)]],
                    const device float4* ray [[buffer(1)]],device float* out [[buffer(2)]],
                    uint row [[thread_position_in_grid]]){
            float4 a=ray[row*2],b=ray[row*2+1];
            out[row]=rain_path::trace(page,a.xyz,b.xyz,a.w!=0.f);
        }
    )metal";
	const auto gpu = MTLCreateSystemDefaultDevice();
	check( gpu != nil, "Missing Metal device" );
	auto* options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	NSError* error = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
								 options:options
								   error:&error];
	if ( !lib )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto pipeline = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"applyPath"]
													   error:&error];
	if ( !pipeline )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto data = atlas.page();
	auto page = [gpu newBufferWithBytes:data.data()
								 length:data.size_bytes()
								options:MTLResourceStorageModeShared];
	auto stream = [gpu newBufferWithBytes:rays.data()
								   length:rays.size() * sizeof( V4 )
								  options:MTLResourceStorageModeShared];
	auto count = rays.size() / 2;
	auto result = [gpu newBufferWithLength:count * sizeof( float ) options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto command = [queue commandBuffer];
	auto e = [command computeCommandEncoder];
	[e setComputePipelineState:pipeline];
	[e setBuffer:page offset:0 atIndex:0];
	[e setBuffer:stream offset:0 atIndex:1];
	[e setBuffer:result offset:0 atIndex:2];
	[e dispatchThreads:MTLSizeMake( count, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[e endEncoding];
	[command commit];
	[command waitUntilCompleted];
	check( command.status == MTLCommandBufferStatusCompleted, "Rain path dispatch failed" );
	const auto* actual = static_cast<const float*>( result.contents );
	float worst = 0;
	for ( size_t i = 0; i < count; ++i ) {
		const auto x = rays[i * 2], y = rays[i * 2 + 1];
		float expected = atlas.first( x.xyz, y.xyz, x.w != 0.f );
		const auto measured = actual[i];
		check( std::isfinite( measured ) && ( measured < 1 ) == ( expected < 1 ),
			   "CPU Metal shelter classification" );
		worst = std::max( worst, std::abs( expected - measured ) );
	}
	std::printf( "Matched Metal %zu paths, largest first entry discrepancy %.8f\n", count, worst );
	check( worst < 1.e-5f, "Displaced Metal contact" );
}
struct Canopy {
	static constexpr float shelterFloorCm = -80.f;
	template <class B, class P> void forEachShelter( B box, P plane ) const {
		// A bridge, a second level, the thin lip of a porch, a barrel
		// cap and a sloping triangular roof. Includes exact cell edges.
		box( V2{ 2300, -220 }, V2{ 2750, 220 }, 320, 0 );
		box( V2{ 2290, -180 }, V2{ 2360, 180 }, 168, 0 );
		box( V2{ -1500, -150 }, V2{ -1498, 100 }, 154, 0 );
		box( V2{ 800, 800 }, V2{ 800, 800 }, 205, 74 );
		plane( V3{ -600, -500, 330 }, V2{ 1.f / 1200, 0 }, V2{ 0, 1.f / 1100 }, V2{ -90, 210 }, true );
		plane( V3{ -12500, 2300, 230 }, V2{ .005f, 0 }, V2{ 0, .003f }, V2{ 19, 45 }, false );
	}
};
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		const char* root = argc >= 2 ? argv[1] : "OrraMetal";
		std::vector<V4> rays;
		Shelter s;
		s.load( Canopy{}, {} );
		rain_path::Atlas a;
		a.publish( s, {} );
		check( a.revision() != 0, "Blank publication" );
		auto before = a.revision();
		a.publish( s, {} );
		check( a.revision() == before, "Identical page invalidated" );
		const V3 p{ 2520, 0, 60 }, side{ 2976, 0, 288 };
		check( s.blocked( p ) && !s.crosses( side, p ) && !s.blocked( side ),
			   "Missing old vertical rejection" );
		check( a.first( side, p ) == 1.f && a.first( { 2520, 0, 385 }, p ) < 1.f,
			   "Overhang must admit oblique wind and intercept vertical" );
		check( a.first( p, p ) == 0.f && a.first( p, p, false ) == 1.f,
			   "Distinguish sky supply from existing drop" );
		check( a.first( { 2480, 0, 520 }, { 2480, 0, 320 } ) == 1.f &&
				   a.first( { 2480, 0, 520 }, { 2480, 0, 319.9f } ) < 1.f,
			   "Deck ownership" );
		check( a.first( { -1750, 0, 405 }, { -1250, 0, -95 } ) < .51f, "Skipped thin lip" );
		check( a.first( { 800, 800, 375 }, { 800, 800, 120 } ) < 1 &&
				   a.first( { 875, 800, 375 }, { 875, 800, 120 } ) == 1.f,
			   "Rounded cap" );
		check( a.first( { -350, -240, 650 }, { -350, -240, 13 } ) < 1 &&
				   a.first( { 400, 440, 650 }, { 400, 440, 13 } ) == 1.f,
			   "Triangle domain" );
		uint32_t k = 77836731;
		auto next = [&] {
			k = k * 1664525u + 1013904223u;
			return float( k >> 8 ) * ( 1.f / 16777216.f );
		};
		unsigned hit = 0;
		for ( unsigned i = 0; i < 65536; ++i ) {
			const V3 x{ -2200 + 5400 * next(), -1200 + 3000 * next(), 420 + 600 * next() };
			const V3 y{ x.x + ( next() - .5f ) * 3300, x.y + ( next() - .5f ) * 3300, 300 * next() - 60 };
			rays.push_back( simd_make_float4( x, ( i & 1 ) ? 1.f : 0.f ) );
			rays.push_back( simd_make_float4( y, 0.f ) );
			const bool ref = s.blocked( x ) || s.crosses( x, y );
			const float f = a.first( x, y );
			check( ( f < 1 ) == ref, "Packed cover versus original planes" );
			if ( f < 1 ) {
				++hit;
				check( f >= 0 && ( f < .0001f || !s.crosses( x, x + ( f - .0001f ) * ( y - x ) ) ),
					   "Not first screen" );
			}
		}
		metal( a, rays, root );
		check( hit > 3000, "Inadequate covered cases" );
		const V3 far{ -12460, 2400, 20 };
		check( a.first( far + V3{ 0, 0, 600 }, far ) < 1, "Peripheral bin" );
		Collider wall;
		wall.positionCm = { 2800, 0, 153 };
		wall.shape = { Geometry::Box, { 2, 150, 150 } };
		a.publish( s, { &wall, 1 } );
		check( a.revision() != before && a.first( side, p ) < .5f &&
				   a.first( side + V3{ 0, 200, 0 }, p + V3{ 0, 200, 0 } ) == 1.f,
			   "No passage through sealed wall" );
		check( a.first( { 2802, 0, 60 }, { 2860, 0, 60 }, false ) == 1.f, "Separating from wall" );
		check( a.first( { 2797, 0, 60 }, { 2700, 0, 60 }, false ) == 1.f, "Lip moving to open air" );
		metal( a, rays, root );
		std::printf( "Rain paths 65536, %u covered, page %zu bytes. Side, vertical, lip, layered, triangle, "
					 "wall and peripheral controls\n",
					 hit, a.page().size_bytes() );
	}
}
