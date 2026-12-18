#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>
#ifdef __OBJC__
#import <Metal/Metal.h>

namespace engine::render::reflections {
struct HiZPyramid {
	// A nearest-surface pyramid only. The occlusion culler uses the farthest sample.
	template <class Source, class Create> bool initialize( Source& programs, Create&& create ) {
		resetViews();
		return create( programs, @"hiZBuildSpd4Kernel", hiZBuildSpd4Pipe_ ) &&
			   create( programs, @"hiZBuildMipKernel", hiZBuildMipPipe_ );
	}
	void resetViews() noexcept {
		cachedHiZSource_ = nil;
		cachedHiZMipViews_.clear();
	}
	const std::vector<id<MTLTexture>>& views() const noexcept { return cachedHiZMipViews_; }
	static uint32_t mipLevelsForSize( uint32_t w, uint32_t h ) noexcept {
		uint32_t m = 1u;
		uint32_t d = std::max( w, h );
		while ( d > 1u ) {
			d >>= 1u;
			++m;
		}
		return m;
	}

	static id<MTLTexture> createHiZDepthPyramid( id<MTLDevice> dev, uint32_t width, uint32_t height ) {
		MTLTextureDescriptor* desc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:width
															  height:height
														   mipmapped:YES];
		desc.mipmapLevelCount = mipLevelsForSize( width, height );
		desc.storageMode = MTLStorageModePrivate;
		desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		return [dev newTextureWithDescriptor:desc];
	}

	void encodeHiZBuild( id<MTLCommandBuffer> cmd, id<MTLTexture> depthPyramid,
						 MTLComputePassDescriptor* counters = nil ) {
		if ( !depthPyramid || depthPyramid.pixelFormat != MTLPixelFormatR32Float || !hiZBuildMipPipe_ ||
			 !hiZBuildSpd4Pipe_ )
			throw std::invalid_argument( "Missing reverse-depth pyramid or its kernels" );
		const NSUInteger mipCount = depthPyramid.mipmapLevelCount;
		if ( mipCount <= 1u ) {
			return;
		}

		// Cache per-level texture views so hot frames do zero Objective-C allocations.
		if ( cachedHiZSource_ != depthPyramid || cachedHiZMipViews_.size() != mipCount ) {
			cachedHiZMipViews_.clear();
			cachedHiZMipViews_.reserve( mipCount );
			for ( NSUInteger mip = 0u; mip < mipCount; ++mip ) {
				id<MTLTexture> view = [depthPyramid newTextureViewWithPixelFormat:depthPyramid.pixelFormat
																	  textureType:MTLTextureType2D
																		   levels:NSMakeRange( mip, 1u )
																		   slices:NSMakeRange( 0u, 1u )];
				if ( !view )
					throw std::runtime_error( "No texture view for nearest surface depth" );
				cachedHiZMipViews_.push_back( view );
			}
			cachedHiZSource_ = depthPyramid;
		}

		id<MTLComputeCommandEncoder> enc =
			counters ? [cmd computeCommandEncoderWithDescriptor:counters] : [cmd computeCommandEncoder];
		enc.label = @"OrraHiZBuild";

		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		NSUInteger srcMip = 0u;
		while ( srcMip + 1u < mipCount ) {
			// Count how many consecutive reductions (up to 4) have strictly even source dimensions.
			NSUInteger batch = 0u;
			while ( batch < 4u && ( srcMip + batch + 1u ) < mipCount ) {
				const NSUInteger sw = std::max<NSUInteger>( 1u, depthPyramid.width >> ( srcMip + batch ) );
				const NSUInteger sh = std::max<NSUInteger>( 1u, depthPyramid.height >> ( srcMip + batch ) );
				if ( ( sw & 1u ) != 0u || ( sh & 1u ) != 0u ) {
					break;
				}
				++batch;
			}

			if ( batch >= 2u ) {
				const uint32_t batchCount = static_cast<uint32_t>( batch );
				const NSUInteger dst1W = std::max<NSUInteger>( 1u, depthPyramid.width >> ( srcMip + 1u ) );
				const NSUInteger dst1H = std::max<NSUInteger>( 1u, depthPyramid.height >> ( srcMip + 1u ) );
				[enc setComputePipelineState:hiZBuildSpd4Pipe_];
				[enc setBytes:&batchCount length:sizeof( batchCount ) atIndex:0];
				[enc setTexture:cachedHiZMipViews_[srcMip] atIndex:0];
				[enc setTexture:cachedHiZMipViews_[srcMip + 1u] atIndex:1];
				[enc setTexture:cachedHiZMipViews_[srcMip + 2u] atIndex:2];
				[enc setTexture:cachedHiZMipViews_[srcMip + ( batch >= 3u ? 3u : 2u )] atIndex:3];
				[enc setTexture:cachedHiZMipViews_[srcMip + ( batch >= 4u ? 4u : 2u )] atIndex:4];
				const MTLSize tgGrid = MTLSizeMake( ( dst1W + 15u ) / 16u, ( dst1H + 15u ) / 16u, 1u );
				[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];
				srcMip += batch;
			} else {
				const NSUInteger dstW = std::max<NSUInteger>( 1u, depthPyramid.width >> ( srcMip + 1u ) );
				const NSUInteger dstH = std::max<NSUInteger>( 1u, depthPyramid.height >> ( srcMip + 1u ) );
				[enc setComputePipelineState:hiZBuildMipPipe_];
				[enc setTexture:cachedHiZMipViews_[srcMip] atIndex:0];
				[enc setTexture:cachedHiZMipViews_[srcMip + 1u] atIndex:1];
				const MTLSize tgGrid = MTLSizeMake( ( dstW + 15u ) / 16u, ( dstH + 15u ) / 16u, 1u );
				[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];
				srcMip += 1u;
			}

			if ( srcMip + 1u < mipCount ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			}
		}
		[enc endEncoding];
	}

private:
	id<MTLTexture> cachedHiZSource_ = nil;
	std::vector<id<MTLTexture>> cachedHiZMipViews_{};
	id<MTLComputePipelineState> hiZBuildSpd4Pipe_ = nil, hiZBuildMipPipe_ = nil;
};
} // namespace engine::render::reflections
#endif // __OBJC__
