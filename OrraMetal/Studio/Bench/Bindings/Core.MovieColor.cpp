// Core: what a finished frame becomes on its way into a movie.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/MovieColor.hpp"

#include <stdexcept>
#include <string>
#include <vector>

namespace {

// --- A frame for a movie ------------------------------------------------------------------------------------

// One colour, as display codes, in so many of the four pixels that share a chroma sample. The rest are black.
// The engine test's is one saturated red pixel.
struct Cell {
	uint32_t redCode = 255, greenCode = 0, blueCode = 0;
	uint32_t litPixels = 1;
	uint32_t widthPx = 2, heightPx = 2;
};

// The codes of the first four pixels and of the sample they share, and what the frame says of itself.
struct Encoded {
	uint32_t lumaTopLeft = 0, lumaTopRight = 0, lumaBottomLeft = 0, lumaBottomRight = 0;
	uint32_t cb = 0, cr = 0;
	std::string yCbCrMatrix, transferFunction, colorPrimaries, chromaLocation;
};

[[nodiscard]] std::string attachment( CVPixelBufferRef frame, CFStringRef key ) {
	std::string out;
	if ( CFTypeRef value = CVBufferCopyAttachment( frame, key, nullptr ) ) {
		char text[96] = {};
		if ( CFGetTypeID( value ) == CFStringGetTypeID() &&
			 CFStringGetCString( CFStringRef( value ), text, sizeof text, kCFStringEncodingUTF8 ) )
			out = text;
		CFRelease( value );
	}
	return out;
}

const orra::bench::Bound bound{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/MovieColor.hpp", "Rec.709 video-range 4:2:0 codes of a frame" )
		.input<Cell>()
		.limit( "redCode", 0, 255 )
		.limit( "greenCode", 0, 255 )
		.limit( "blueCode", 0, 255 )
		.limit( "litPixels", 0, 4 )
		// 4:2:0 shares one chroma sample among two by two pixels, and the codes read are those of the first four.
		.limit( "widthPx", 2, 16 )
		.limit( "heightPx", 2, 16 )
		.answer( []( const Cell& in ) {
			using engine::core::MovieColor;
			const size_t w = in.widthPx, h = in.heightPx;
			MovieColor color( w, h );
			for ( size_t j = 0; j < h; ++j )
				for ( size_t i = 0; i < w; ++i ) {
					uint8_t* pixel = color.bgra() + color.rowBytes() * j + 4 * i;
					const bool lit = i % 2 + 2 * ( j % 2 ) < in.litPixels;
					pixel[0] = lit ? uint8_t( in.blueCode ) : 0;
					pixel[1] = lit ? uint8_t( in.greenCode ) : 0;
					pixel[2] = lit ? uint8_t( in.redCode ) : 0;
					pixel[3] = 255;
				}
			// A frame over memory of the run's own: a row of luma, and half as many rows of chroma pairs.
			size_t widths[]{ w, w / 2 }, heights[]{ h, h / 2 }, pitch[]{ w, w };
			std::vector<uint8_t> y( pitch[0] * h ), uv( pitch[1] * ( h / 2 ) );
			void* planes[]{ y.data(), uv.data() };
			CVPixelBufferRef frame = nullptr;
			if ( CVPixelBufferCreateWithPlanarBytes( nullptr, w, h, MovieColor::format, nullptr, 0, 2, planes, widths, heights,
													 pitch, nullptr, nullptr, nullptr, &frame ) != kCVReturnSuccess ||
				 !frame )
				throw std::runtime_error( "No frame could be made for the surface" );
			try {
				color.write( frame );
			} catch ( ... ) {
				CVPixelBufferRelease( frame );
				throw;
			}
			Encoded out{ y[0],
						 y[1],
						 y[pitch[0]],
						 y[pitch[0] + 1],
						 uv[0],
						 uv[1],
						 attachment( frame, kCVImageBufferYCbCrMatrixKey ),
						 attachment( frame, kCVImageBufferTransferFunctionKey ),
						 attachment( frame, kCVImageBufferColorPrimariesKey ),
						 attachment( frame, kCVImageBufferChromaLocationTopFieldKey ) };
			CVPixelBufferRelease( frame );
			return out;
		} )
		.sweep( "redCode", 0, 255 );
} };

} // namespace
