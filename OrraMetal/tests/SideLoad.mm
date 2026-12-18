#import <MetalKit/MetalKit.h>
#include "Game/City/SurfaceMaps.hpp"
#include <vector>
#include <bit>
#include <cstdio>
#include <stdexcept>

// SideChart and DermalGrain each store four independent scalar fields.
// Compare every base-level byte, including RGB where the fourth channel is zero.
static void Check( const char* path ) {
	const std::string_view location( path );
	const auto name = location.substr( location.find_last_of( '/' ) + 1 );
	const auto* field = std::find_if( std::begin( orra::surfaceMaps ), std::end( orra::surfaceMaps ),
									  [name]( const auto& map ) { return map.name == name; } );
	if ( field == std::end( orra::surfaceMaps ) )
		throw std::runtime_error( "Unregistered material field" );
	const size_t width = field->width, height = field->height, pitch = 4 * width, bytes = pitch * height;
	auto gpu = MTLCreateSystemDefaultDevice();
	if ( !gpu )
		throw std::runtime_error( "Metal device unavailable" );
	MTKTextureLoader* loader = [[MTKTextureLoader alloc] initWithDevice:gpu];
	NSDictionary* config = orra::textureOptions( false );
	NSError* error = nil;
	auto url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
	auto texture = [loader newTextureWithContentsOfURL:url options:config error:&error];
	if ( !texture )
		throw std::runtime_error( error ? error.localizedDescription.UTF8String : "Texture load failed" );
	field->requireLayout( texture );
	const bool bgra = texture.pixelFormat == MTLPixelFormatBGRA8Unorm;
	if ( !bgra && texture.pixelFormat != MTLPixelFormatRGBA8Unorm )
		throw std::runtime_error( "Expected linear RGBA8 or BGRA8 storage" );
	const auto swizzle = texture.swizzle;
	if ( swizzle.red != MTLTextureSwizzleRed || swizzle.green != MTLTextureSwizzleGreen ||
		 swizzle.blue != MTLTextureSwizzleBlue || swizzle.alpha != MTLTextureSwizzleAlpha )
		throw std::runtime_error( "Unexpected texture channel swizzle" );

	// A blit also reads private textures without changing the loader's storage mode.
	auto buffer = [gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto command = [queue commandBuffer];
	auto blit = [command blitCommandEncoder];
	if ( !buffer.contents || !blit )
		throw std::runtime_error( "Cannot allocate GPU readback" );
	[blit copyFromTexture:texture
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( width, height, 1 )
						toBuffer:buffer
			   destinationOffset:0
		  destinationBytesPerRow:pitch
		destinationBytesPerImage:bytes];
	[blit endEncoding];
	[command commit];
	[command waitUntilCompleted];
	if ( command.status != MTLCommandBufferStatusCompleted )
		throw std::runtime_error( "GPU readback failed" );

	const auto* actual = static_cast<const unsigned char*>( buffer.contents );
	std::vector<unsigned char> row( pitch );
	size_t partial = 0, mismatches = 0;
	for ( size_t y = 0; y < height; ++y ) {
		if ( std::fread( row.data(), 1, pitch, stdin ) != pitch )
			throw std::runtime_error( "Short FFmpeg RGBA feed" );
		for ( size_t x = 0; x < width; ++x ) {
			const auto* ref = row.data() + 4 * x;
			partial += ref[3] > 0 && ref[3] < 255 && ( ref[0] || ref[1] || ref[2] );
			for ( int c = 0; c < 4; ++c ) {
				const int channel = bgra && !( c & 1 ) ? 2 - c : c;
				const auto value = actual[y * pitch + x * 4 + channel];
				if ( value != ref[c] && ++mismatches == 1 )
					std::fprintf( stderr, "%s (%zu,%zu) %c Metal %d, FFmpeg %d\n", path, x, y, "RGBA"[c], value,
								  ref[c] );
			}
		}
	}
	if ( std::fgetc( stdin ) != EOF || std::ferror( stdin ) || !partial )
		throw std::runtime_error( "Expected one complete frame with nonzero RGB at partial alpha" );
	std::printf( "%s %s8 linear, %zu levels, %zu partial-alpha texels with RGB, %zu/%zu bytes differ\n", path,
				 bgra ? "BGRA" : "RGBA", size_t( texture.mipmapLevelCount ), partial, mismatches, bytes );
	if ( mismatches )
		throw std::runtime_error( "Decoded channels changed" );
}

int main( int argc, char** argv ) {
	@autoreleasepool {
		if ( argc != 2 )
			return 2;
		try {
			Check( argv[1] );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "%s — %s\n", argv[1], e.what() );
			return 1;
		}
	}
	return 0;
}
