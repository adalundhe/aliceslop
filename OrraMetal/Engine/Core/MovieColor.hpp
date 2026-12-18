#pragma once
#include <Accelerate/Accelerate.h>
#include <CoreVideo/CoreVideo.h>
#include <cstdint>
#include <memory>
#include <stdexcept>

namespace engine::core {
// The finished BGRA surface already contains display codes. Preserve one luma
// per pixel and average all four colors in each 2x2 footprint before encoding.
class MovieColor {
public:
	static constexpr OSType format = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;

	MovieColor( size_t w, size_t h ) : width( w ), height( h ) {
		if ( !w || !h || w % 2 || h % 2 || w > 8192 || h > 8192 )
			throw std::runtime_error( "Invalid H.264 surface dimensions" );
		pixels = std::make_unique_for_overwrite<uint8_t[]>( rowBytes() * h );
		// Rec.709 video range. Luma 16..235, chroma 16..240 about 128.
		constexpr vImage_YpCbCrPixelRange range{ 16, 128, 235, 240, 235, 16, 240, 16 };
		if ( vImageConvert_ARGBToYpCbCr_GenerateConversion( kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2, &range,
															&conversion, kvImageARGB8888, kvImage420Yp8_CbCr8,
															kvImageNoFlags ) != kvImageNoError )
			throw std::runtime_error( "Rec.709 conversion unavailable" );
	}
	uint8_t* bgra() { return pixels.get(); }
	size_t rowBytes() const { return width * 4; }

	void write( CVPixelBufferRef frame ) const {
		if ( !frame || CVPixelBufferGetPixelFormatType( frame ) != format ||
			 CVPixelBufferGetPlaneCount( frame ) != 2 || CVPixelBufferGetWidthOfPlane( frame, 0 ) != width ||
			 CVPixelBufferGetHeightOfPlane( frame, 0 ) != height ||
			 CVPixelBufferGetWidthOfPlane( frame, 1 ) != width / 2 ||
			 CVPixelBufferGetHeightOfPlane( frame, 1 ) != height / 2 )
			throw std::runtime_error( "Unexpected H.264 buffer layout" );
		if ( CVPixelBufferLockBaseAddress( frame, 0 ) != kCVReturnSuccess )
			throw std::runtime_error( "H.264 buffer lock" );
		const vImage_Buffer src{ pixels.get(), height, width, rowBytes() };
		const vImage_Buffer y{ CVPixelBufferGetBaseAddressOfPlane( frame, 0 ), height, width,
							   CVPixelBufferGetBytesPerRowOfPlane( frame, 0 ) };
		const vImage_Buffer uv{ CVPixelBufferGetBaseAddressOfPlane( frame, 1 ), height / 2, width / 2,
								CVPixelBufferGetBytesPerRowOfPlane( frame, 1 ) };
		constexpr uint8_t order[]{ 3, 2, 1, 0 }; // BGRA bytes to ARGB
		bool ok = y.data && uv.data && y.rowBytes >= width && uv.rowBytes >= width &&
				  vImageConvert_ARGB8888To420Yp8_CbCr8( &src, &y, &uv, &conversion, order, kvImageNoFlags ) ==
					  kvImageNoError;
		if ( CVPixelBufferUnlockBaseAddress( frame, 0 ) != kCVReturnSuccess || !ok )
			throw std::runtime_error( "H.264 Rec.709 frame conversion" );
		// Progressive video uses the top-field location key.
		CVBufferSetAttachment( frame, kCVImageBufferChromaLocationTopFieldKey,
							   kCVImageBufferChromaLocation_Center, kCVAttachmentMode_ShouldPropagate );
		CVBufferSetAttachment( frame, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2,
							   kCVAttachmentMode_ShouldPropagate );
		CVBufferSetAttachment( frame, kCVImageBufferTransferFunctionKey,
							   kCVImageBufferTransferFunction_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate );
		CVBufferSetAttachment( frame, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2,
							   kCVAttachmentMode_ShouldPropagate );
	}

private:
	size_t width, height;
	std::unique_ptr<uint8_t[]> pixels;
	vImage_ARGBToYpCbCr conversion{};
};
} // namespace engine::core
