#include "Engine/Core/MovieColor.hpp"
#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>

using namespace orra;
namespace {
void tag( CVPixelBufferRef frame, CFStringRef key, CFStringRef expected ) {
	CVAttachmentMode mode{};
	auto value = CVBufferCopyAttachment( frame, key, &mode );
	assert( value && CFEqual( value, expected ) && mode == kCVAttachmentMode_ShouldPropagate );
	CFRelease( value );
}

void check( size_t w, size_t h ) {
	MovieColor color( w, h );
	assert( color.rowBytes() == w * 4 );
	// Different strides catch code that assumes the chroma plane follows luma.
	size_t widths[]{ w, w / 2 }, heights[]{ h, h / 2 }, pitch[]{ w + 14, w + 22 };
	std::vector<uint8_t> y( pitch[0] * h, 0 ), uv( pitch[1] * h / 2, 0 );
	void* planes[]{ y.data(), uv.data() };
	CVPixelBufferRef frame = nullptr;
	auto status =
		CVPixelBufferCreateWithPlanarBytes( nullptr, w, h, MovieColor::format, nullptr, 0, 2, planes, widths,
											heights, pitch, nullptr, nullptr, nullptr, &frame );
	assert( status == kCVReturnSuccess && frame );
	for ( int pattern = 0; pattern < 6; ++pattern ) {
		for ( size_t j = 0; j < h; ++j ) {
			for ( size_t i = 0; i < w; ++i ) {
				auto p = color.bgra() + color.rowBytes() * j + 4 * i;
				auto phase = int( i % 2 + 2 * ( j % 2 ) );
				// Move a single saturated red pixel around each cell, then
				// test solids and a varying pattern with independent alpha.
				p[0] = p[1] = 0;
				p[2] = pattern == phase ? 255 : 0;
				p[3] = uint8_t( 77 * i + 31 * j );
				if ( pattern == 4 ) {
					auto tile = ( i / 2 + j / 2 ) % 6;
					p[0] = tile == 1 || tile == 4 ? 255 : 0;
					p[1] = tile == 1 || tile == 3 ? 255 : 0;
					p[2] = tile == 1 || tile == 2 ? 255 : 0;
					if ( tile == 5 )
						p[0] = p[1] = p[2] = 127;
				} else if ( pattern == 5 ) {
					p[0] = uint8_t( 113 * i + 13 * j );
					p[1] = uint8_t( 31 * i + 37 * j );
					p[2] = uint8_t( 3 * i + 91 * j );
				}
			}
		}
		color.write( frame );
		for ( size_t j = 0; j < h; j += 2 ) {
			for ( size_t i = 0; i < w; i += 2 ) {
				double cb = 128, cr = 128;
				for ( size_t k = 0; k < 4; ++k ) {
					auto x = i + k % 2, row = j + k / 2;
					auto p = color.bgra() + color.rowBytes() * row + 4 * x;
					double luma = .0722 * p[0] + .7152 * p[1] + .2126 * p[2];
					auto code = y[pitch[0] * row + x];
					assert( code >= 16 && code <= 235 );
					assert( std::abs( code - std::lround( 16 + 219 * luma / 255 ) ) <= 1 );
					cb += 28 * ( p[0] - luma ) / ( 255 * .9278 );
					cr += 28 * ( p[2] - luma ) / ( 255 * .7874 );
				}
				auto u = uv[pitch[1] * ( j / 2 ) + i], v = uv[pitch[1] * ( j / 2 ) + i + 1];
				assert( u >= 16 && u <= 240 && v >= 16 && v <= 240 );
				assert( std::abs( u - std::lround( cb ) ) <= 1 && std::abs( v - std::lround( cr ) ) <= 1 );
				if ( pattern < 4 )
					assert( u == 122 && v == 156 );
			}
		}
	}
	tag( frame, kCVImageBufferChromaLocationTopFieldKey, kCVImageBufferChromaLocation_Center );
	tag( frame, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2 );
	tag( frame, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2 );
	tag( frame, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2 );
	CVPixelBufferRelease( frame );
}
void reject( auto run ) {
	try {
		run();
	} catch ( const std::runtime_error& ) {
		return;
	}
	assert( false && "Invalid movie surface was accepted" );
}
} // namespace
int main() {
	check( 2, 2 );
	check( 18, 10 );
	check( 3840, 4 );
	reject( [] { MovieColor( 0, 2 ); } );
	reject( [] { MovieColor( 2, 3 ); } );
	reject( [] { MovieColor( 8194, 2 ); } );
	MovieColor source( 16, 8 );
	reject( [&] { source.write( nullptr ); } );
	CVPixelBufferRef native = nullptr;
	auto rc = CVPixelBufferCreate( nullptr, 16, 8, MovieColor::format, nullptr, &native );
	assert( rc == kCVReturnSuccess );
	reject( [&] { MovieColor( 16, 6 ).write( native ); } );
	reject( [&] { MovieColor( 14, 8 ).write( native ); } );
	std::memset( source.bgra(), 255, source.rowBytes() * 8 );
	source.write( native );
	tag( native, kCVImageBufferChromaLocationTopFieldKey, kCVImageBufferChromaLocation_Center );
	CVPixelBufferRelease( native );
	for ( OSType fmt : { kCVPixelFormatType_32BGRA, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange } ) {
		CVPixelBufferRef frame = nullptr;
		auto status = CVPixelBufferCreate( nullptr, 16, 8, fmt, nullptr, &frame );
		assert( status == kCVReturnSuccess );
		reject( [&] { source.write( frame ); } );
		CVPixelBufferRelease( frame );
	}
}
