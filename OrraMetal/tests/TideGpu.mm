// Trace the actual compiled street vertex function through rasterisation.
// Independent signed elevation fields make a stale history or a double
// rebase visible. A flat, missing or unrelated field must move nothing.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/Shared.h"
#include "Game/City/TideMark.h"
#include "Game/Graphs/Generated/ContactLine.hpp"
#include "Engine/Core/Scene.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
namespace {
using namespace orra;
void require( bool condition, const char* why, NSError* error = nil ) {
	if ( !condition )
		throw std::runtime_error( std::string( why ) + ( error ? error.localizedDescription.UTF8String : "" ) );
}
constexpr int width = 32, height = 16;
constexpr float datum = -57;
struct Frame {
	float x, y, z;
	float value( float i, float j ) const { return x * i + y * j + z; }
};
struct Check {
	const char* name;
	Frame current, prior;
	V2 delta{};
	float material = 48.f, depth = 200.f, up = 1.f;
	bool inactive = false, expectMovement = true;
	float source = datum;
};
using Image = std::array<V4, width * height>;
struct Probe {
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	id<MTLCommandQueue> queue;
	id<MTLTexture> data, attributes, stations;
	id<MTLRenderPipelineState> pipeline;
	Probe() {
		require( gpu != nil, "No Metal device" );
		queue = [gpu newCommandQueue];
		NSError* e = nil;
		auto library = [gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
										error:&e];
		require( library, "No Glass library", e );
		// Use the production contact code and the derivative-free part of the actual water sampler.
		auto material = [&]( NSString* file ) {
			NSError* error = nil;
			auto text = [NSString stringWithContentsOfFile:[@"OrraMetal/" stringByAppendingString:file]
												  encoding:NSUTF8StringEncoding
													 error:&error];
			require( text, "Missing contact source", error );
			return [text stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""];
		};
		auto fluid = material( @"Game/Physics/Fluid.metal" );
		auto begin = [fluid rangeOfString:@"inline float4 fluidGridAt("];
		require( begin.location != NSNotFound, "Missing water function" );
		auto end = [fluid rangeOfString:@"\n}"
								options:0
								  range:NSMakeRange( begin.location, fluid.length - begin.location )];
		require( end.location != NSNotFound, "Incomplete water function" );
		auto program =
			[NSMutableString stringWithString:material( @"Game/Graphs/Generated/ContactLine.metal" )];
		[program appendString:material( @"Game/City/TideMark.h" )];
		[program appendString:material( @"Game/Physics/FluidFilter.h" )];
		[program appendString:material( @"Game/Physics/FluidGravity.h" )];
		[program appendString:[fluid substringToIndex:NSMaxRange( end )]];
		[program appendString:@"\n"];
		[program appendString:material( @"Game/City/TideFilm.metal" )];
		NSString* msl = [NSString stringWithUTF8String:R"msl(
    #include <metal_stdlib>
    using namespace metal;
    struct Surface{
        float4 clip [[position]],prev;
        float3 world,bindCm;
        float4 n,c;
        float2 uv;
        float mat [[flat]],actor [[flat]],reply [[flat]];
        float2 piece [[flat]];
    };
    struct Sample{ float4 heads [[color(0)]],axes [[color(1)]],station [[color(2)]]; };
    fragment Sample head(Surface p[[stage_in]],const device float4* field[[buffer(0)]]) {
        if(p.mat==43.f||p.mat==47.f) {
            bool tagged=orra::shore::owner(p.reply)!=0u;
            float rain=tagged?clamp(p.clip.x/24.f,0.f,1.f):0.f;
            float2 deposit=float2(rain,0);
            float ior=tagged?1.473f:1.333f;
            float extra=0.f;
            float3 n=float3(0,0,1),base=float3(.24f);
            float rough=.6f;
            if(orra::shore::marked(p.mat,p.reply))
                extra=shoreFilm(field,p.world,orra::shore::level(p.reply),n,.1f,ior,p.mat==47.f,deposit,n,base,rough);
            if(tagged){
                float correction=shoreReturn(extra,1.333f,ior);
                return {float4(p.world.z,correction,deposit.x,p.reply),float4(base.x,rough,extra,p.piece.y),float4(p.world.xy,p.clip.xy)};
            }
            return {float4(p.world.z,p.prev.z,deposit.x,p.reply),float4(base.x,rough,p.n.z,p.piece.y),float4(p.world.xy,p.clip.xy)};
        }
        if(p.mat==48.f&&p.n.z>.5f)
            return {float4(p.world.z,p.prev.z,p.clip.z,p.bindCm.z),float4(p.prev.xy,p.bindCm.xy),float4(p.world.xy,p.clip.xy)};
        return {float4(p.world.z,p.prev.z,p.clip.z,p.bindCm.z),float4(p.prev.xy,p.n.z,p.piece.y),float4(p.world.xy,p.clip.xy)};
    }
    )msl"];
		[program appendString:msl];
		auto reader = [gpu newLibraryWithSource:program options:nil error:&e];
		require( reader, "No colour probe", e );
		auto settings = [MTLFunctionConstantValues new];
		unsigned domain = StreetDomain;
		int rig = 0;
		[settings setConstantValue:&domain type:MTLDataTypeUInt atIndex:1];
		[settings setConstantValue:&rig type:MTLDataTypeInt atIndex:2];
		auto pipe = [MTLRenderPipelineDescriptor new];
		pipe.vertexFunction = [library newFunctionWithName:@"chartedGeometry" constantValues:settings error:&e];
		require( pipe.vertexFunction, "No street function", e );
		pipe.fragmentFunction = [reader newFunctionWithName:@"head"];
		for ( int i = 0; i < 3; ++i )
			pipe.colorAttachments[i].pixelFormat = MTLPixelFormatRGBA32Float;
		pipeline = [gpu newRenderPipelineStateWithDescriptor:pipe error:&e];
		require( pipeline, "Failed to link street", e );
		auto image = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																		width:width
																	   height:height
																	mipmapped:NO];
		image.storageMode = MTLStorageModeShared;
		image.usage = MTLTextureUsageRenderTarget;
		data = [gpu newTextureWithDescriptor:image];
		attributes = [gpu newTextureWithDescriptor:image];
		stations = [gpu newTextureWithDescriptor:image];
		require( queue && data && attributes && stations, "No raster target" );
	}
	void run( const Check& check ) {
		const V2 anchor{ -101, 203 };
		auto water = [&]( Frame plane, V2 origin ) {
			V4 pack[4 + ( width + 1 ) * ( height + 1 )]{};
			pack[0].x = check.inactive ? 0.f : 1.f;
			pack[1] = simd_make_float4( origin - .5f, check.source, 4.f );
			pack[2] = V4{ 1, 1, width + 1, height + 1 };
			for ( int j = 0; j <= height; j++ )
				for ( int i = 0; i <= width; i++ )
					pack[4 + ( width + 1 ) * j + i] = V4{ plane.x, plane.y, plane.value( i, j ), .17f };
			return [gpu newBufferWithBytes:pack length:sizeof pack options:MTLResourceStorageModeShared];
		};
		View view{};
		view.now.clip = matrix_identity_float4x4;
		view.now.clip.columns[0].x = 2.f / width;
		view.now.clip.columns[1].y = -2.f / height;
		view.now.clip.columns[2].z = 1.f / 128;
		view.now.clip.columns[3] = V4{ -1 - 2 * anchor.x / width, 1 + 2 * anchor.y / height, 1, 1 };
		view.prev.clip = matrix_identity_float4x4;
		view.originDelta = simd_make_float4( check.delta, 0.f, 0.f );
		Object obj{};
		obj.model = matrix_identity_float4x4;
		obj.model.columns[3].xy = anchor;
		Vertex quad[4]{};
		for ( int i = 0; i < 4; i++ ) {
			auto& v = quad[i];
			v.p = V4{ i & 1 ? float( width ) : 0.f, i & 2 ? float( height ) : 0.f, datum, check.material };
			v.n.z = check.up;
			v.uv.w = check.depth;
		}
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		for ( int i = 0; i < 3; ++i ) {
			auto target = pass.colorAttachments[i];
			target.texture = i == 2 ? stations : i ? attributes : data;
			target.loadAction = MTLLoadActionClear;
			target.clearColor = MTLClearColorMake( -91, -92, -93, -94 );
			target.storeAction = MTLStoreActionStore;
		}
		auto command = [queue commandBuffer];
		auto encoder = [command renderCommandEncoderWithDescriptor:pass];
		require( encoder, "No render encoder" );
		[encoder setRenderPipelineState:pipeline];
		[encoder setVertexBytes:quad length:sizeof quad atIndex:0];
		auto pose = [gpu newBufferWithBytes:&view length:sizeof view options:MTLResourceStorageModeShared];
		[encoder setVertexBuffer:pose offset:0 atIndex:1];
		[encoder setVertexBytes:&obj length:sizeof obj atIndex:2];
		auto inert = [gpu newBufferWithLength:65536 options:MTLResourceStorageModeShared];
		for ( unsigned i : { 3, 6, 9, 11 } )
			[encoder setVertexBuffer:inert offset:0 atIndex:i];
		auto grid = water( check.current, anchor );
		[encoder setVertexBuffer:grid offset:0 atIndex:12];
		[encoder setFragmentBuffer:grid offset:0 atIndex:0];
		[encoder setVertexBuffer:water( check.prior, anchor + check.delta ) offset:0 atIndex:13];
		[encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
		[encoder endEncoding];
		[command commit];
		[command waitUntilCompleted];
		require( command.status == MTLCommandBufferStatusCompleted, "Water draw failed", command.error );
		Image z{}, a{}, where{};
		[stations getBytes:where.data()
			   bytesPerRow:width * sizeof( V4 )
				fromRegion:MTLRegionMake2D( 0, 0, width, height )
			   mipmapLevel:0];
		[data getBytes:z.data()
			bytesPerRow:width * sizeof( V4 )
			 fromRegion:MTLRegionMake2D( 0, 0, width, height )
			mipmapLevel:0];
		[attributes getBytes:a.data()
				 bytesPerRow:width * sizeof( V4 )
				  fromRegion:MTLRegionMake2D( 0, 0, width, height )
				 mipmapLevel:0];
		float maximum = 0.f, raster = 0.f, nominal = 0.f, priorError = 0.f;
		unsigned wetCount = 0, dryCount = 0;
		for ( int j = 0; j < height; j++ )
			for ( int i = 0; i < width; i++ ) {
				const auto k = j * width + i;
				const V2 centre{ i + .5f, j + .5f };
				V2 xy = centre;
				bool cut = false;
				if ( check.material == 48.f && check.up > .5f ) {
					const auto f = check.current;
					const auto g = check.prior;
					float high =
						check.depth + f.z + std::max( 0.f, f.x * width ) + std::max( 0.f, f.y * height );
					float low =
						check.depth + f.z + std::min( 0.f, f.x * width ) + std::min( 0.f, f.y * height );
					cut = check.expectMovement && low <= 0.f && high > 0.f;
					bool wet =
						check.depth + ( check.expectMovement ? f.value( centre.x, centre.y ) : 0.f ) > 0.f;
					require( wet == ( where[k].w != -94.f ), "wet coverage at pixel centre" );
					if ( wet ) {
						V2 local = where[k].xy - anchor;
						raster = std::max( raster, simd_reduce_max( simd_abs( centre - local ) ) );
						nominal = std::max( nominal, simd_reduce_max( simd_abs(
														 a[k].xy - ( anchor + centre + check.delta ) ) ) );
						require( simd_all( where[k].zw == centre ), "sample identity" );
						if ( cut ) {
							// Clipping creates vertices snapped to the raster subpixel grid.
							// Measure that station independently, then evaluate both planes
							// at the actual station, including the previous-origin shift.
							xy = local;
							priorError = std::max(
								priorError,
								simd_reduce_max( simd_abs( a[k].xy - ( where[k].xy + check.delta ) ) ) );
							const auto dz = z[k].y - ( datum + g.value( centre.x, centre.y ) );
							require( std::abs( dz ) <= .0001f + ( std::abs( g.x ) + std::abs( g.y ) ) / 256.f,
									 "prior surface moved outside the projected sample" );
						}
					}
				}
				const auto head = [&]( Frame f ) {
					return datum + ( check.expectMovement ? f.value( xy.x, xy.y ) : 0.f );
				};
				V4 expected{ head( check.current ), head( check.prior ), 1.f + head( check.current ) / 128.f,
							 datum };
				V4 axes = simd_make_float4( anchor + xy + check.delta, check.up, check.depth );
				if ( check.material == 48.f && check.up > .5f ) {
					float current =
						check.depth + ( check.expectMovement ? check.current.value( xy.x, xy.y ) : 0.f );
					float prior =
						check.depth + ( check.expectMovement ? check.prior.value( xy.x, xy.y ) : 0.f );
					axes.z = prior;
					axes.w = current;
					if ( current <= 0.f ) {
						expected = { -91, -92, -93, -94 };
						axes = expected;
						++dryCount;
					} else
						++wetCount;
				}
				if ( check.material == 43 || check.material == 47 ) {
					const bool marked = shore::marked( check.material, check.depth );
					const float h = marked && !check.inactive ? check.current.value( xy.x, xy.y ) : 0.f;
					const auto coat =
						graph::ContactLine::evaluate( { -h, .1f, .68f * .6f, check.material == 47.f } );
					const bool tagged = marked && shore::owner( check.depth ) != 0;
					const float rain = tagged ? std::min( 1.f, xy.x / 24.f ) : 0.f;
					const float wet = marked ? std::max( 0.f, coat.pore - rain ) : 0.f;
					const float extra = marked ? std::max( 0.f, coat.coverage - rain ) : 0.f;
					const float ior = tagged ? 1.473f : 1.333f;
					const float gain = 1.f / ( .24f + .76f * ior * ior );
					auto reflected = []( double index ) {
						return std::pow( ( index - 1 ) / ( index + 1 ), 2 );
					};
					const float expectedChange = extra * float( reflected( ior ) - reflected( 1.333 ) );
					expected =
						V4{ datum, tagged ? expectedChange : datum, rain + extra, marked ? check.depth : 0.f };
					axes = V4{ .24f * ( 1.f + ( gain - 1.f ) * wet ),
							   ( .6f - .24f * wet ) * ( 1.f - extra ) + .17f * extra, tagged ? extra : check.up,
							   shore::stock( check.material, check.depth ) };
				}

				V4 axial = a[k] - axes;
				// XY of generated clip vertices is tested separately above. Depth
				// and both signed fills retain the original geometric tolerance.
				if ( cut && where[k].w != -94.f ) {
					require(
						simd_all( simd_abs( axial.xy ) <= V2{ 1.f / 256.f + .0005f, 1.f / 256.f + .0005f } ),
						"clipped XY lookup" );
					axial.xy = V2{};
				}
				for ( V4 error : { z[k] - expected, axial } ) {

					require( std::isfinite( simd_reduce_add( error ) ), "Non-finite water sample" );
					maximum = std::max( maximum, simd_reduce_max( simd_abs( error ) ) );
				}
			}
		std::printf( "Water %-16s %zu pixels, %u wet %u dry, max error %.8g\n", check.name, z.size(), wetCount,
					 dryCount, maximum );
		if ( raster > 0.f || nominal > 0.f )
			std::printf( "  Raster XY %.9g px, previous vs centre %.9g cm, rebase residual %.9g cm\n", raster,
						 nominal, priorError );
		require( raster <= 1.f / 256.f && nominal <= 1.f / 256.f + .0005f && priorError <= .0005f,
				 "clip station or prior-origin error" );
		require( maximum < .0001f, check.name );
	}
};
} // namespace
int main() {
	@autoreleasepool {
		Probe test;
		const Frame rise{ .125f, -.0625f, -1.25f }, fall{ -.25f, .375f, 1.125f };
		const V2 shift{ 2500, -2500 };
		test.run( { "rebased", rise, fall, shift } );
		test.run( { "return", fall, rise, -shift } );
		test.run( { "cut", rise, rise } );
		test.run( { "calm", {}, {} } );
		test.run( { "disappeared", rise, fall, shift, 48, 200, 1, true, false } );
		test.run( { "other level", rise, fall, shift, 48, 200, 1, false, false, datum + 1.f } );
		// The old fixture treated a 1 mm initial depth as immobile.
		// Make the dry limit and signed recession independently observable.
		test.run( { "rising drain", rise, fall, shift, 48, .1f } );
		test.run( { "oblique level", rise, fall, {}, 48, .1f } );
		test.run( { "rising thin", Frame{ 0.f, 0.f, .8f }, fall, shift, 48, .1f } );
		test.run( { "falling drain", fall, rise, -shift, 48, .1f } );
		test.run( { "backwater", Frame{ 0, 0, 16.f }, Frame{ 0, 0, -.1f }, shift, 48, .1f } );
		test.run( { "thin wet", Frame{ 0, 0, -.099f }, Frame{ 0, 0, -.098f }, {}, 48, .1f } );
		test.run( { "empty exactly", Frame{ 0, 0, -.1f }, Frame{ 0, 0, 2.f }, {}, 48, .1f } );
		test.run( { "exhausted", Frame{ 0, 0, -1.f }, Frame{ 0, 0, -.1f }, {}, 48, .1f } );
		test.run( { "no matching box", rise, fall, shift, 48, .1f, 1, false, false, datum + 1.f } );
		test.run( { "underside", rise, fall, shift, 48, 200, -1, false, false } );
		test.run( { "stone", rise, fall, shift, 43, 200, 1, false, false } );
		test.run( { "dry planks", rise, fall, shift, 47, 10, 1, false, false } );
		test.run( { "wet planks", rise, fall, shift, 47, shore::centre + datum, 1, false, false } );
		test.run( { "wet piles", fall, rise, -shift, 47, shore::centre + datum, 1, false, false } );
		test.run( { "wet wall", fall, rise, shift, 43, shore::centre + datum, 1, false, false } );
		test.run( { "rain and wood", rise, fall, -shift, 47, shore::attached( datum, 1 ), 1, false, false } );
		test.run( { "rain and stone", fall, rise, shift, 43, shore::attached( datum, 9 ), 1, false, false } );
		test.run( { "still wall", {}, {}, {}, 43, shore::centre + datum, 1, true, false } );
	}
}
