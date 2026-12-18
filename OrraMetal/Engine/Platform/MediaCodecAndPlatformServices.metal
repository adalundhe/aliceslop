// ============================================================================
// Metal 3.1 Compute Kernels for Cutting-Edge Pillar 10 (MediaCodecAndPlatformServices):
//   - videoConvertBiPlanarNv12ToLinearRgb : Zero-copy CVMetalTextureCache NV12
//     (R8Unorm Y + RG8Unorm CbCr) -> Linear RGB (Rec.709 Limited/Full & Rec.2020/PQ)
//   - videoConvertLinearRgbToBiPlanarNv12 : Exact 2x2 center-cosited Linear RGB ->
//     Bi-planar NV12 (R8Unorm Y + RG8Unorm CbCr) round-trip compute kernel
// ============================================================================

#ifndef ORRA_ENGINE_PLATFORM_MEDIA_CODEC_AND_PLATFORM_SERVICES_H
#include "MediaCodecAndPlatformServices.h"
#endif

using namespace metal;
using namespace engine::platform;

kernel void videoConvertBiPlanarNv12ToLinearRgb( constant VideoColorConvertUniforms& u [[buffer( 0 )]],
												 texture2d<float, access::sample> yPlane [[texture( 0 )]],
												 texture2d<float, access::sample> cbCrPlane [[texture( 1 )]],
												 texture2d<float, access::write> outLinearRgb [[texture( 2 )]],
												 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}
	if ( ( u.flags & kVideoFlagEnabled ) == 0u ) {
		outLinearRgb.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float yTex = yPlane.read( gid ).r;
	float2 cbCrTex = float2( 128.0f / 255.0f, 128.0f / 255.0f );
	if ( ( u.flags & kVideoFlagChromaCenterCosited ) != 0u ) {
		constexpr sampler chromaSampler( coord::normalized, address::clamp_to_edge, filter::linear );
		const float2 uv = float2( ( float( gid.x ) + 0.5f ) / float( max( u.width, 1u ) ),
								  ( float( gid.y ) + 0.5f ) / float( max( u.height, 1u ) ) );
		cbCrTex = cbCrPlane.sample( chromaSampler, uv ).rg;
	} else {
		const uint32_t chromaW = max( ( u.width + 1u ) >> 1u, 1u );
		const uint32_t chromaH = max( ( u.height + 1u ) >> 1u, 1u );
		const uint2 chromaCoord = uint2( min( gid.x >> 1u, chromaW - 1u ), min( gid.y >> 1u, chromaH - 1u ) );
		cbCrTex = cbCrPlane.read( chromaCoord ).rg;
	}

	const VideoRgb3 rgb = ycbcrNormalizedToLinearRgb( yTex, cbCrTex.x, cbCrTex.y, u );
	outLinearRgb.write( float4( rgb.r, rgb.g, rgb.b, 1.0f ), gid );
}

kernel void videoConvertLinearRgbToBiPlanarNv12( constant VideoColorConvertUniforms& u [[buffer( 0 )]],
												 texture2d<float, access::read> inLinearRgb [[texture( 0 )]],
												 texture2d<float, access::write> outYPlane [[texture( 1 )]],
												 texture2d<float, access::write> outCbCrPlane [[texture( 2 )]],
												 uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t chromaW = ( u.width + 1u ) >> 1u;
	const uint32_t chromaH = ( u.height + 1u ) >> 1u;
	if ( gid.x >= chromaW || gid.y >= chromaH ) {
		return;
	}

	const uint32_t baseX = gid.x * 2u;
	const uint32_t baseY = gid.y * 2u;

	if ( ( u.flags & kVideoFlagEnabled ) == 0u ) {
		const float neutralY = ( u.colorMatrix == kMatrixRec709Full ) ? 0.0f : ( 16.0f / 255.0f );
		const float neutralC = 128.0f / 255.0f;
		for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
			const uint32_t py = baseY + dy;
			if ( py >= u.height ) {
				continue;
			}
			for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
				const uint32_t px = baseX + dx;
				if ( px < u.width ) {
					outYPlane.write( float4( neutralY, 0.0f, 0.0f, 1.0f ), uint2( px, py ) );
				}
			}
		}
		outCbCrPlane.write( float4( neutralC, neutralC, 0.0f, 1.0f ), gid );
		return;
	}

	float cbSum = 0.0f;
	float crSum = 0.0f;
	float sampleCount = 0.0f;

	for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
		const uint32_t py = baseY + dy;
		if ( py >= u.height ) {
			continue;
		}
		for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
			const uint32_t px = baseX + dx;
			if ( px >= u.width ) {
				continue;
			}
			const float4 pxRgb = inLinearRgb.read( uint2( px, py ) );
			VideoRgb3 rgb{};
			rgb.r = pxRgb.r;
			rgb.g = pxRgb.g;
			rgb.b = pxRgb.b;
			const VideoYCbCr3 yuv = linearRgbToYcbcrNormalized( rgb, u );
			outYPlane.write( float4( yuv.y, 0.0f, 0.0f, 1.0f ), uint2( px, py ) );
			cbSum += yuv.cb;
			crSum += yuv.cr;
			sampleCount += 1.0f;
		}
	}

	const float invCount = sampleCount > 0.0f ? ( 1.0f / sampleCount ) : 1.0f;
	outCbCrPlane.write( float4( cbSum * invCount, crSum * invCount, 0.0f, 1.0f ), gid );
}
