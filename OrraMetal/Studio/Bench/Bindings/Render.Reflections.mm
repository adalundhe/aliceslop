// Render: the pyramid of nearest depths that a reflection ray skips empty space with.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Reflections/HiZPyramid.hpp"

using engine::render::reflections::HiZPyramid;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// A ball in front of a wall that leans away, as the depth a frame leaves behind: 1 at the camera, 0 infinitely
// far. The size is one that halves unevenly, as a window's does.
struct Depth {
	uint32_t widthPx = 240, heightPx = 135;
	simd_float2 ballUv{ .35f, .5f };
	float ballRadiusUv = .16f, ballDepth01 = .8f;
	float wallLeftDepth01 = .3f, wallRightDepth01 = .1f;
};

// Which level is shown, and where in it the depth is read.
struct Level {
	uint32_t mipLevel = 3;
	simd_float2 probeUv{ .6f, .5f };
};

struct Built {
	HiZPyramid pyramid;
	id<MTLTexture> depth = nil;
	uint32_t mipLevels = 0;
};

struct Pyramid {
	uint32_t mipLevels = 0, levelWidthPx = 0, levelHeightPx = 0;
	// The nearest depth in the texel under the probe, and at the top of the pyramid, which is one texel.
	float nearestAtProbe01 = 0.f, nearestAtTop01 = 0.f;
	Picture level;
};

const orra::bench::Bound reflections{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Reflections/HiZPyramid.hpp", "Nearest-surface depth pyramid for reflection ray marching" )
		.input<Depth>()
		.input<Level>()
		.limit( "widthPx", 16, 256 )
		.limit( "heightPx", 16, 256 )
		.limit( "ballUv", 0., 1. )
		.limit( "ballRadiusUv", 0., .5 )
		.limit( "ballDepth01", 0., 1. )
		.limit( "wallLeftDepth01", 0., 1. )
		.limit( "wallRightDepth01", 0., 1. )
		.limit( "mipLevel", 0, 8 )
		.limit( "probeUv", 0., 1. )
		.make( []( Gpu& gpu, const Depth& in ) {
			Built made;
			id<MTLLibrary> kernels = gpu.library( "OrraMetal/Engine/Render/Reflections/HiZBuild.metal" );
			const auto create = [&]( id<MTLLibrary> from, NSString* name, __strong id<MTLComputePipelineState>& pipeline ) {
				NSError* problem = nil;
				id<MTLFunction> kernel = [from newFunctionWithName:name];
				pipeline = kernel == nil ? nil : [gpu.device() newComputePipelineStateWithFunction:kernel error:&problem];
				return pipeline != nil;
			};
			if ( !made.pyramid.initialize( kernels, create ) )
				throw std::runtime_error( "The kernels of the depth pyramid could not be made" );
			made.mipLevels = HiZPyramid::mipLevelsForSize( in.widthPx, in.heightPx );
			made.depth = HiZPyramid::createHiZDepthPyramid( gpu.device(), in.widthPx, in.heightPx );

			std::vector<float> depths( size_t( in.widthPx ) * in.heightPx );
			for ( uint32_t y = 0; y < in.heightPx; ++y )
				for ( uint32_t x = 0; x < in.widthPx; ++x ) {
					const simd_float2 uv{ ( float( x ) + .5f ) / float( in.widthPx ), ( float( y ) + .5f ) / float( in.heightPx ) };
					// As round on the screen as in the world.
					const simd_float2 off = ( uv - in.ballUv ) * simd_make_float2( float( in.widthPx ) / float( in.heightPx ), 1.f );
					depths[size_t( y ) * in.widthPx + x] = simd_length( off ) < in.ballRadiusUv
															   ? in.ballDepth01
															   : std::lerp( in.wallLeftDepth01, in.wallRightDepth01, uv.x );
				}
			MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																							 width:in.widthPx
																							height:in.heightPx
																						 mipmapped:NO];
			plain.storageMode = MTLStorageModeShared;
			id<MTLTexture> frame = [gpu.device() newTextureWithDescriptor:plain];
			if ( frame == nil || made.depth == nil )
				throw std::runtime_error( "There is no room on the GPU for the depth" );
			[frame replaceRegion:MTLRegionMake2D( 0, 0, in.widthPx, in.heightPx )
					 mipmapLevel:0
					   withBytes:depths.data()
					 bytesPerRow:in.widthPx * sizeof( float )];
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
				[copy copyFromTexture:frame
						  sourceSlice:0
						  sourceLevel:0
						 sourceOrigin:MTLOriginMake( 0, 0, 0 )
						   sourceSize:MTLSizeMake( in.widthPx, in.heightPx, 1 )
							toTexture:made.depth
					 destinationSlice:0
					 destinationLevel:0
					destinationOrigin:MTLOriginMake( 0, 0, 0 )];
				[copy endEncoding];
				made.pyramid.encodeHiZBuild( commands, made.depth );
			} );
			return made;
		} )
		.answer( []( Gpu& gpu, const Built& built, const Level& in ) {
			const std::vector<id<MTLTexture>>& levels = built.pyramid.views();
			if ( levels.empty() )
				throw std::runtime_error( "The pyramid has no level above the frame" );
			id<MTLTexture> level = levels[std::min<size_t>( in.mipLevel, levels.size() - 1 )];
			Pyramid out;
			out.mipLevels = built.mipLevels;
			out.levelWidthPx = uint32_t( level.width );
			out.levelHeightPx = uint32_t( level.height );
			out.level = gpu.picture( level );
			const uint32_t x = std::min( uint32_t( in.probeUv.x * float( out.level.width ) ), out.level.width - 1 );
			const uint32_t y = std::min( uint32_t( in.probeUv.y * float( out.level.height ) ), out.level.height - 1 );
			out.nearestAtProbe01 = out.level.pixels[size_t( y ) * out.level.width + x].x;
			out.nearestAtTop01 = gpu.picture( levels.back() ).pixels.front().x;
			// The depth is kept in red alone. It is shown as grey.
			for ( simd_float4& pixel : out.level.pixels )
				pixel = simd_make_float4( pixel.x, pixel.x, pixel.x, 1.f );
			return out;
		} )
		.sweep( "mipLevel", 0, 7 );
} };

} // namespace
