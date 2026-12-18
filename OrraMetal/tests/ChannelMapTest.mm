#import <MetalKit/MetalKit.h>
#include "tests/ChannelMap.hpp"
#include "Game/City/SurfaceMaps.hpp"
#include <cstdio>

namespace {
using namespace orra;
using Bytes = std::vector<uint8_t>;

Bytes read( id<MTLCommandQueue> queue, const ChannelMap& map, id<MTLTexture> texture, size_t level = 0 ) {
	map.need( texture.width == map.width && texture.height == map.height, "texture dimensions" );
	map.need( texture.pixelFormat == MTLPixelFormatRGBA8Unorm ||
				  texture.pixelFormat == MTLPixelFormatBGRA8Unorm,
			  "expected a four-channel linear texture" );
	map.need( texture.mipmapLevelCount > level, "mipmap absent" );
	const auto width = map.width >> level, height = map.height >> level;
	const size_t pitch = ( width * 4 + 255 ) & ~size_t( 255 );
	id<MTLBuffer> buffer = [queue.device newBufferWithLength:pitch * height
													 options:MTLResourceStorageModeShared];
	id<MTLCommandBuffer> command = [queue commandBuffer];
	id<MTLBlitCommandEncoder> encoder = [command blitCommandEncoder];
	map.need( buffer && encoder, "cannot read texture" );
	[encoder copyFromTexture:texture
					 sourceSlice:0
					 sourceLevel:level
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( width, height, 1 )
						toBuffer:buffer
			   destinationOffset:0
		  destinationBytesPerRow:pitch
		destinationBytesPerImage:pitch * height];
	[encoder endEncoding];
	[command commit];
	[command waitUntilCompleted];
	map.need( command.status == MTLCommandBufferStatusCompleted, "texture readback failed" );
	Bytes actual( width * height * 4 );
	for ( size_t row = 0; row < height; ++row )
		std::memcpy( actual.data() + row * width * 4,
					 static_cast<const uint8_t*>( buffer.contents ) + row * pitch, width * 4 );
	if ( texture.pixelFormat == MTLPixelFormatBGRA8Unorm )
		for ( size_t i = 0; i < actual.size(); i += 4 )
			std::swap( actual[i], actual[i + 2] );
	return actual;
}

size_t difference( std::span<const uint8_t> expected, std::span<const uint8_t> actual ) {
	if ( expected.size() != actual.size() )
		throw std::runtime_error( "readback size" );
	size_t count = 0;
	for ( size_t i = 0; i < actual.size(); ++i )
		count += expected[i] != actual[i];
	return count;
}

void verify( id<MTLCommandQueue> queue, MTKTextureLoader* loader, const SurfaceMap& field ) {
	ChannelMap map( std::string( "Art/Surfaces/" ) + field.name, field.width, field.height );
	auto expected = map.pixels();
	NSError* error = nil;
	NSString* name = [NSString stringWithUTF8String:map.path.c_str()];
	id<MTLTexture> texture = [loader newTextureWithContentsOfURL:[NSURL fileURLWithPath:name]
														 options:textureOptions( false )
														   error:&error];
	map.need( texture != nil, "MTK field loader failed" );
	field.requireLayout( texture );
	auto actual = read( queue, map, texture );
	map.need( !difference( expected, actual ), "channel upload differs from source" );
	// Independent filtering permits one LSB for Metal rounding.
	auto mip = read( queue, map, texture, 1 );
	for ( size_t y = 0; y < map.height / 2; ++y )
		for ( size_t x = 0; x < map.width / 2; ++x )
			for ( size_t c = 0; c < 4; ++c ) {
				size_t i = y * 2 * map.pitch() + 8 * x + c;
				int average =
					expected[i] + expected[i + 4] + expected[i + map.pitch()] + expected[i + map.pitch() + 4];
				int value = mip[4 * ( y * ( map.width / 2 ) + x ) + c];
				map.need( std::abs( 4 * value - average ) <= 4, "mipmap cross-channel contamination" );
			}
	for ( size_t i = 0; i < actual.size(); i += 4 )
		for ( size_t k = 0; k < 3; ++k )
			actual[i + k] = uint8_t( ( int( actual[i + k] ) * actual[i + 3] + 127 ) / 255 );
	size_t control = difference( expected, actual );
	map.need( control > map.width, "premultiplication negative control lacks contrast" );
	std::printf(
		"%s MTK matched all %zu bytes, mip one within one code, premultiplied control changed %zu bytes\n",
		map.path.c_str(), expected.size(), control );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			auto device = MTLCreateSystemDefaultDevice();
			auto queue = [device newCommandQueue];
			MTKTextureLoader* loader = [[MTKTextureLoader alloc] initWithDevice:device];
			if ( !queue || !loader )
				throw std::runtime_error( "No Metal device" );
			for ( const auto& field : orra::surfaceMaps )
				@autoreleasepool {
					verify( queue, loader, field );
				}
		} catch ( const std::exception& error ) {
			std::fprintf( stderr, "%s\n", error.what() );
			return 1;
		}
	}
	return 0;
}
