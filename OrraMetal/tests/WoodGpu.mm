#include "Game/City/Joiner.h"
#include "Game/City/Quarry.hpp"
#include "Game/City/SurfaceMaps.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace orra;
namespace {
constexpr unsigned W = 560, H = 440;
using Fields = std::vector<V4>;
// A controlled set of faces drawn through the same scan, auxiliary
// maps, interpolation and function as the town. This is an integration
// check of the substrate, separate from appearance in a moving shot.
Fields draw( id<MTLDevice> gpu, id<MTLCommandQueue> q, id<MTLRenderPipelineState> state,
			 const quarry::Surfaces& atlas, id<MTLTexture> wood, unsigned mode ) {
	const auto attachment = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																			   width:W
																			  height:H
																		   mipmapped:NO];
	attachment.usage = MTLTextureUsageRenderTarget;
	attachment.storageMode = MTLStorageModeShared;
	auto output = [gpu newTextureWithDescriptor:attachment];
	MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = output;
	pass.colorAttachments[0].loadAction = MTLLoadActionClear;
	pass.colorAttachments[0].clearColor = MTLClearColorMake( -1, -1, -1, -1 );
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	auto cmd = [q commandBuffer];
	auto enc = [cmd renderCommandEncoderWithDescriptor:pass];
	[enc setRenderPipelineState:state];
	atlas.bindTown( enc );
	[enc setFragmentTexture:wood atIndex:18];
	std::array<float, 28> data{};
	for ( unsigned slat = 0; slat < 7; ++slat )
		for ( unsigned k = 0; k < 4; ++k ) {
			const float u = ( k == 1 || k == 2 ) ? 1.f : -1.f, v = k >= 2 ? 1.f : -1.f;
			if ( mode == 1 || mode == 2 )
				data[4 * slat + k] = joiner::caseEnd( k, slat, 1, mode == 2, .62f, 54, .75f );
			if ( mode == 3 )
				data[4 * slat + k] = joiner::strake( 55 * v + 36, 55 * v - 37 );
			if ( mode == 5 || mode == 6 )
				data[4 * slat + k] = joiner::caseEnd( k, slat, 1, false, mode == 5 ? .03f : .98f, 54, .75f );
			if ( mode == 4 )
				data[4 * slat + k] = joiner::board( V2{ v, u }, 110, 20 );
		}
	[enc setVertexBytes:data.data() length:sizeof( data ) atIndex:0];
	[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:42];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	if ( cmd.error )
		NSLog( @"%@", cmd.error );
	assert( cmd.status == MTLCommandBufferStatusCompleted );
	Fields pixels( W * H );
	[output getBytes:pixels.data()
		 bytesPerRow:W * sizeof( V4 )
		  fromRegion:MTLRegionMake2D( 0, 0, W, H )
		 mipmapLevel:0];
	for ( auto p : pixels ) {
		for ( int i = 0; i < 4; ++i )
			assert( std::isfinite( p[i] ) && p[i] >= 0 && p[i] <= 2 );
		assert( p.w >= .29f && p.w <= .94f );
	}
	return pixels;
}
} // namespace
int main() {
	@autoreleasepool {
		auto gpu = MTLCreateSystemDefaultDevice();
		if ( !gpu )
			return 2;
		auto q = [gpu newCommandQueue];
		NSError* error = nil;
		NSMutableString* source = [NSMutableString string];
		for ( NSString* part in @[
				  @"Game/Runtime/Shared.h", @"Game/Graphs/Generated/BuildingSkin.metal",
				  @"Game/Graphs/Generated/Boatyard.metal", @"Game/City/StreetBed.h", @"Game/City/Paving.metal",
				  @"Game/City/Joiner.h", @"Game/City/Quarry.metal"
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
struct Fragment{
    float4 pos [[position]];
    float3 p;
    float2 uv;
    float key [[flat]];
    half2 local;
};
vertex Fragment probe(uint id [[vertex_id]],constant float* tags [[buffer(0)]]){
    const uint index[6]={0,1,2,0,2,3};
    uint k=index[id%6],b=id/6;
    float u=k==1||k==2?1:0,v=k>1?1:0;
    auto f=orra::joiner::decode(tags[b*4+k]);
    float4 pos=float4((u+b)*(2.f/7.f)-1,2*v-1,.5f,1.f);
    float3 p=float3(0,b*22.f+20*u,72+110*v);
    float2 st=float2(.073f+.092f*b+.55f*v,(150.f+157.6f*b)/2048.f+.05f*(u-.5f));
    return {pos,p,st,f.key,half2(f.local)};
}
fragment float4 probeFinish(Fragment a [[stage_in]],
 texture2d<float> wood [[texture(18)]],texture2d_array<float> c [[texture(45)]],
 texture2d_array<float> r [[texture(46)]]){
    float3 n=float3(1,0,0),albedo=float3(.21f,.112f,.047f);
    float rough=.76f;
    quarry::finish(a.p,a.uv,47,10.f,a.key,float2(a.local),n,albedo,rough,c,r,wood,wood,wood);
    if(!all(isfinite(n))||abs(length(n)-1.f)>.001f)return -1.f;
    return float4(albedo,rough);
}
)"]];
		auto lib = [gpu newLibraryWithSource:source options:nil error:&error];
		if ( !lib ) {
			NSLog( @"%@", error );
			return 2;
		}
		MTLRenderPipelineDescriptor* pipe = [MTLRenderPipelineDescriptor new];
		pipe.vertexFunction = [lib newFunctionWithName:@"probe"];
		pipe.fragmentFunction = [lib newFunctionWithName:@"probeFinish"];
		pipe.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA32Float;
		auto state = [gpu newRenderPipelineStateWithDescriptor:pipe error:&error];
		if ( !state ) {
			NSLog( @"%@", error );
			return 2;
		}
		MTKTextureLoader* loader = [[MTKTextureLoader alloc] initWithDevice:gpu];
		auto wood = [loader newTextureWithContentsOfURL:[NSURL fileURLWithPath:@"Art/Surfaces/Wood_diff.jpg"]
												options:textureOptions( true )
												  error:&error];
		if ( !wood ) {
			NSLog( @"%@", error );
			return 2;
		}
		assert( wood.mipmapLevelCount > 1 );
		quarry::Surfaces atlas;
		atlas.load( gpu, q );
		const auto old = draw( gpu, q, state, atlas, wood, 0 );
		const auto painted = draw( gpu, q, state, atlas, wood, 1 );
		const auto repaired = draw( gpu, q, state, atlas, wood, 2 );
		const auto strakes = draw( gpu, q, state, atlas, wood, 3 );
		const auto timber = draw( gpu, q, state, atlas, wood, 4 );
		const auto newSeal = draw( gpu, q, state, atlas, wood, 5 );
		const auto faded = draw( gpu, q, state, atlas, wood, 6 );
		unsigned abrade = 0, mixed = 0;
		unsigned ink = 0, inset = 0, calm = 0, changed = 0, black = 0, chine = 0, scuff = 0, edge = 0,
				 untouched = 0;
		for ( unsigned y = 0; y < H; ++y )
			for ( unsigned x = 0; x < W; ++x ) {
				const int i = y * W + x;
				const unsigned j = x / 80;
				const V2 uv{ ( float( x % 80 ) + .5f ) / 40.f - 1, 1 - ( y + .5f ) / 220.f };
				const auto mark =
					joiner::die( joiner::decode( joiner::caseEnd( 0, j, 1, false, .62f, 54, .75f ) ).key );
				const float d = joiner::edgeOfMark( uv, mark );
				const float diff = painted[i].x - repaired[i].x;
				if ( d < -.48f ) {
					ink++;
					abrade += newSeal[i].x > faded[i].x + .05f;
					mixed += diff >= .042f && diff <= .08f;
					inset += diff > .08f;
					black += diff < .042f;
				} else if ( d > 1.f ) {
					assert( simd_equal( painted[i], repaired[i] ) );
					assert( simd_equal( newSeal[i], faded[i] ) );
					calm++;
				}
				if ( std::abs( uv.y ) < .30f && std::abs( uv.x ) < .55f ) {
					assert( simd_equal( timber[i], old[i] ) );
					untouched++;
				}
				if ( std::abs( uv.y ) > .96f && timber[i].x < old[i].x - .001f )
					edge++;
				if ( uv.y < -.83f && strakes[i].x < old[i].x - .003f )
					chine++;
				if ( std::abs( uv.y * 55.f - 37 ) < 1.f && strakes[i].w < old[i].w - .012f )
					scuff++;
				if ( !simd_equal( old[i], timber[i] ) )
					changed++;
			}
		printf( "Working wood %u fragment samples, ink %u visible %u deep loss %u outside %u, tidal %u rubbed "
				"%u, wet ends %u varied %u exact %u\n",
				unsigned( old.size() * 7 ), ink, inset, black, calm, chine, scuff, edge, changed, untouched );
		printf( "New versus depleted %u, intermediate losses %u\n", abrade, mixed );
		assert( abrade > ink / 2 && mixed > 400 );
		assert( ink > 9000 && inset > ink / 3 && black > 35 && calm > W * H / 2 );
		assert( untouched > 30000 && edge > 2000 && changed > edge && chine > 10000 && scuff > 250 );
	}
}
