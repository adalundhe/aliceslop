#pragma once
#import <MetalKit/MetalKit.h>
#include <algorithm>
#include <bit>
#include <stdexcept>
#include <string>
#include <string_view>

namespace orra {

// Material fields, never coverage or transparency. Every component is
// a separate linear scalar, including the fourth component.
struct SurfaceMap {
	const char* name;
	size_t width, height;

	void requireLayout( id<MTLTexture> texture ) const {
		const auto reject = [&]( const char* why ) {
			throw std::runtime_error( std::string( "Art/Surfaces/" ) + name + ": " + why );
		};
		if ( !texture || texture.width != width || texture.height != height )
			reject( "missing texture or wrong dimensions" );
		if ( texture.pixelFormat != MTLPixelFormatRGBA8Unorm &&
			 texture.pixelFormat != MTLPixelFormatBGRA8Unorm )
			reject( "expected independent linear RGBA8 channels" );
		if ( texture.mipmapLevelCount != size_t( std::bit_width( std::max( width, height ) ) ) )
			reject( "missing mip levels" );
	}
};

inline constexpr SurfaceMap surfaceMaps[] = {
	{ "NellWindowTone.png", 2048, 2048 }, { "NellWindowResponse.png", 2048, 2048 },
	{ "NellWindowFilm.png", 2048, 2048 }, { "NellSideDermis.png", 1536, 1024 },
	{ "NellSideZones.png", 1536, 1024 },  { "NellMicrorelief.png", 2048, 2048 },
	{ "NellWeave.png", 2048, 2048 },	  { "NellDermalGrain.png", 2048, 2048 } };

inline NSDictionary* textureOptions( bool srgb ) {
	return @{
		MTKTextureLoaderOptionSRGB : @( srgb ),
		MTKTextureLoaderOptionGenerateMipmaps : @YES,
		MTKTextureLoaderOptionOrigin : MTKTextureLoaderOriginTopLeft
	};
}

} // namespace orra
