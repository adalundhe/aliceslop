// ============================================================================
// Neural Texture Compression (NTC) — In-Register Metal 3/4 FP16 Decoder
//
// Decodes all 12 co-registered PBR material channels simultaneously on the fly
// from a 4-octave quantized latent pyramid (4-bit nibbles + int8) and a tiny
// 7.5 KiB shared FP16 MLP completely resident in Apple GPU L1/L2 & registers!
// ============================================================================

#ifndef ORRA_RENDER_NEURAL_NEURAL_TEXTURE_COMPRESSION_H
#include "NeuralTextureCompression.h"
#endif

using namespace metal;
using namespace engine::render::neural;

namespace ntc_detail {

inline void ntcBilinear4Bit2Ch( float2 uv, uint gw, uint gh, uint byteOff, float scale,
								device const uint8_t* latents, thread half* dst2 ) {
	const float gx = uv.x * float( gw ) - 0.5f;
	const float gy = uv.y * float( gh ) - 0.5f;
	const int ix0 = int( floor( gx ) );
	const int iy0 = int( floor( gy ) );
	const float fx = gx - float( ix0 );
	const float fy = gy - float( iy0 );
	const uint x0 = uint( clamp( ix0, 0, int( gw ) - 1 ) );
	const uint x1 = uint( clamp( ix0 + 1, 0, int( gw ) - 1 ) );
	const uint y0 = uint( clamp( iy0, 0, int( gh ) - 1 ) );
	const uint y1 = uint( clamp( iy0 + 1, 0, int( gh ) - 1 ) );

	const float2 v00 = ntcUnpackNibblePair( latents[byteOff + y0 * gw + x0], scale );
	const float2 v10 = ntcUnpackNibblePair( latents[byteOff + y0 * gw + x1], scale );
	const float2 v01 = ntcUnpackNibblePair( latents[byteOff + y1 * gw + x0], scale );
	const float2 v11 = ntcUnpackNibblePair( latents[byteOff + y1 * gw + x1], scale );

	const float2 top = mix( v00, v10, fx );
	const float2 bot = mix( v01, v11, fx );
	const float2 val = mix( top, bot, fy );
	dst2[0] = half( val.x );
	dst2[1] = half( val.y );
}

inline void ntcBilinear4Bit4Ch( float2 uv, uint gw, uint gh, uint byteOff, float scale,
								device const uint8_t* latents, thread half* dst4 ) {
	const float gx = uv.x * float( gw ) - 0.5f;
	const float gy = uv.y * float( gh ) - 0.5f;
	const int ix0 = int( floor( gx ) );
	const int iy0 = int( floor( gy ) );
	const float fx = gx - float( ix0 );
	const float fy = gy - float( iy0 );
	const uint x0 = uint( clamp( ix0, 0, int( gw ) - 1 ) );
	const uint x1 = uint( clamp( ix0 + 1, 0, int( gw ) - 1 ) );
	const uint y0 = uint( clamp( iy0, 0, int( gh ) - 1 ) );
	const uint y1 = uint( clamp( iy0 + 1, 0, int( gh ) - 1 ) );

	const uint idx00 = byteOff + ( y0 * gw + x0 ) * 2u;
	const uint idx10 = byteOff + ( y0 * gw + x1 ) * 2u;
	const uint idx01 = byteOff + ( y1 * gw + x0 ) * 2u;
	const uint idx11 = byteOff + ( y1 * gw + x1 ) * 2u;

	const float4 v00 = float4( ntcUnpackNibblePair( latents[idx00], scale ),
							   ntcUnpackNibblePair( latents[idx00 + 1u], scale ) );
	const float4 v10 = float4( ntcUnpackNibblePair( latents[idx10], scale ),
							   ntcUnpackNibblePair( latents[idx10 + 1u], scale ) );
	const float4 v01 = float4( ntcUnpackNibblePair( latents[idx01], scale ),
							   ntcUnpackNibblePair( latents[idx01 + 1u], scale ) );
	const float4 v11 = float4( ntcUnpackNibblePair( latents[idx11], scale ),
							   ntcUnpackNibblePair( latents[idx11 + 1u], scale ) );

	const float4 val = mix( mix( v00, v10, fx ), mix( v01, v11, fx ), fy );
	dst4[0] = half( val.x );
	dst4[1] = half( val.y );
	dst4[2] = half( val.z );
	dst4[3] = half( val.w );
}

inline void ntcBilinearInt84Ch( float2 uv, uint gw, uint gh, uint byteOff, float scale,
								device const uint8_t* latents, thread half* dst4 ) {
	const float gx = uv.x * float( gw ) - 0.5f;
	const float gy = uv.y * float( gh ) - 0.5f;
	const int ix0 = int( floor( gx ) );
	const int iy0 = int( floor( gy ) );
	const float fx = gx - float( ix0 );
	const float fy = gy - float( iy0 );
	const uint x0 = uint( clamp( ix0, 0, int( gw ) - 1 ) );
	const uint x1 = uint( clamp( ix0 + 1, 0, int( gw ) - 1 ) );
	const uint y0 = uint( clamp( iy0, 0, int( gh ) - 1 ) );
	const uint y1 = uint( clamp( iy0 + 1, 0, int( gh ) - 1 ) );

	device const int8_t* sLat = reinterpret_cast<device const int8_t*>( latents + byteOff );
	const uint i00 = ( y0 * gw + x0 ) * 4u;
	const uint i10 = ( y0 * gw + x1 ) * 4u;
	const uint i01 = ( y1 * gw + x0 ) * 4u;
	const uint i11 = ( y1 * gw + x1 ) * 4u;

	const float4 v00 = float4( sLat[i00], sLat[i00 + 1u], sLat[i00 + 2u], sLat[i00 + 3u] ) * scale;
	const float4 v10 = float4( sLat[i10], sLat[i10 + 1u], sLat[i10 + 2u], sLat[i10 + 3u] ) * scale;
	const float4 v01 = float4( sLat[i01], sLat[i01 + 1u], sLat[i01 + 2u], sLat[i01 + 3u] ) * scale;
	const float4 v11 = float4( sLat[i11], sLat[i11 + 1u], sLat[i11 + 2u], sLat[i11 + 3u] ) * scale;

	const float4 val = mix( mix( v00, v10, fx ), mix( v01, v11, fx ), fy );
	dst4[0] = half( val.x );
	dst4[1] = half( val.y );
	dst4[2] = half( val.z );
	dst4[3] = half( val.w );
}

// In-register Metal shader NTC decoder: evaluates ALL 12 material channels on the fly!
inline void ntcSampleChannels( float2 uv, uint2 texelCoord, constant NtcUniforms& u,
							   device const uint8_t* latents, device const half* mlpFp16,
							   thread half* outCh12 ) {
	half x[kNtcInputDim];

	// 1. Multi-resolution latent pyramid fetch (14 features)
	ntcBilinear4Bit2Ch( uv, u.gridWidths.x, u.gridHeights.x, u.byteOffsets.x, u.quantScales.x, latents,
						&x[0] );
	ntcBilinear4Bit4Ch( uv, u.gridWidths.y, u.gridHeights.y, u.byteOffsets.y, u.quantScales.y, latents,
						&x[2] );
	ntcBilinearInt84Ch( uv, u.gridWidths.z, u.gridHeights.z, u.byteOffsets.z, u.quantScales.z, latents,
						&x[6] );
	ntcBilinearInt84Ch( uv, u.gridWidths.w, u.gridHeights.w, u.byteOffsets.w, u.quantScales.w, latents,
						&x[10] );

	// 2. Sub-texel parity phase inside 2x2 finest block (2 features -> 16 total)
	x[14] = ( ( texelCoord.x & 1u ) == 0u ) ? -0.5h : 0.5h;
	x[15] = ( ( texelCoord.y & 1u ) == 0u ) ? -0.5h : 0.5h;

	const half4 x0 = half4( x[0], x[1], x[2], x[3] );
	const half4 x1 = half4( x[4], x[5], x[6], x[7] );
	const half4 x2 = half4( x[8], x[9], x[10], x[11] );
	const half4 x3 = half4( x[12], x[13], x[14], x[15] );
	const half slope = half( kNtcLeakySlope );

	// 3. Hidden Layer 0: 16 -> 48 (fully unrolled half4 FMAs in registers!)
	half4 a0[12];
	for ( uint g = 0u; g < 12u; ++g ) {
		half4 outGroup = half4( 0.0h );
		for ( uint k = 0u; k < 4u; ++k ) {
			const uint o = g * 4u + k;
			const uint row = kNtcW0Offset + o * kNtcInputDim;
			half4 acc = fma( half4( mlpFp16[row + 0u], mlpFp16[row + 1u], mlpFp16[row + 2u],
									mlpFp16[row + 3u] ),
							 x0, half4( 0.0h ) );
			acc = fma( half4( mlpFp16[row + 4u], mlpFp16[row + 5u], mlpFp16[row + 6u], mlpFp16[row + 7u] ),
					   x1, acc );
			acc = fma( half4( mlpFp16[row + 8u], mlpFp16[row + 9u], mlpFp16[row + 10u], mlpFp16[row + 11u] ),
					   x2, acc );
			acc = fma( half4( mlpFp16[row + 12u], mlpFp16[row + 13u], mlpFp16[row + 14u], mlpFp16[row + 15u] ),
					   x3, acc );
			const half z = ( acc.x + acc.y ) + ( acc.z + acc.w ) + mlpFp16[kNtcB0Offset + o];
			outGroup[k] = z >= 0.0h ? z : ( z * slope );
		}
		a0[g] = outGroup;
	}

	// 4. Hidden Layer 1: 48 -> 48
	half4 a1[12];
	for ( uint g = 0u; g < 12u; ++g ) {
		half4 outGroup = half4( 0.0h );
		for ( uint k = 0u; k < 4u; ++k ) {
			const uint o = g * 4u + k;
			const uint row = kNtcW1Offset + o * kNtcHiddenDim;
			half4 acc = half4( 0.0h );
			for ( uint j = 0u; j < 12u; ++j ) {
				const uint off = row + j * 4u;
				const half4 wv =
					half4( mlpFp16[off], mlpFp16[off + 1u], mlpFp16[off + 2u], mlpFp16[off + 3u] );
				acc = fma( wv, a0[j], acc );
			}
			const half z = ( acc.x + acc.y ) + ( acc.z + acc.w ) + mlpFp16[kNtcB1Offset + o];
			outGroup[k] = z >= 0.0h ? z : ( z * slope );
		}
		a1[g] = outGroup;
	}

	// 5. Output Layer 2: 48 -> 12 clamped to [0, 1]
	for ( uint o = 0u; o < kNtcOutputDim; ++o ) {
		const uint row = kNtcW2Offset + o * kNtcHiddenDim;
		half4 acc = half4( 0.0h );
		for ( uint j = 0u; j < 12u; ++j ) {
			const uint off = row + j * 4u;
			const half4 wv =
				half4( mlpFp16[off], mlpFp16[off + 1u], mlpFp16[off + 2u], mlpFp16[off + 3u] );
			acc = fma( wv, a1[j], acc );
		}
		const half val = ( acc.x + acc.y ) + ( acc.z + acc.w ) + mlpFp16[kNtcB2Offset + o];
		outCh12[o] = saturate( val );
	}
}

} // namespace ntc_detail

inline void ntcSampleChannels( float2 uv, uint2 texelCoord, constant NtcUniforms& u,
							   device const uint8_t* latents, device const half* mlpFp16,
							   thread half* outCh12 ) {
	ntc_detail::ntcSampleChannels( uv, texelCoord, u, latents, mlpFp16, outCh12 );
}

// Full-image GPU compute decoder evaluating all 12 channels simultaneously!
kernel void ntcDecodeAllChannelsKernel( constant NtcUniforms& u [[buffer( 0 )]],
										device const uint8_t* latents [[buffer( 1 )]],
										device const half* mlpFp16 [[buffer( 2 )]],
										device float* outLinearCh12 [[buffer( 3 )]],
										texture2d<half, access::write> outPack0 [[texture( 0 )]],
										texture2d<half, access::write> outPack1 [[texture( 1 )]],
										texture2d<half, access::write> outPack2 [[texture( 2 )]],
										uint2 tid [[thread_position_in_grid]] ) {
	const uint w = u.texDims.x;
	const uint h = u.texDims.y;
	if ( tid.x >= w || tid.y >= h ) {
		return;
	}
	const float2 uv = ( float2( tid ) + 0.5f ) / float2( float( w ), float( h ) );
	half ch[kNtcChannelCount];
	ntcSampleChannels( uv, tid, u, latents, mlpFp16, ch );

	// Write packed 3x RGBA8 material targets (Albedo+Rough, NormXY+Metal+Poro, Aniso+Curv+Wear+Thick)
	outPack0.write( half4( ch[0], ch[1], ch[2], ch[5] ), tid );
	outPack1.write( half4( ch[3], ch[4], ch[6], ch[7] ), tid );
	outPack2.write( half4( ch[8], ch[9], ch[10], ch[11] ), tid );

	if ( u.texDims.z != 0u ) {
		const uint base = ( tid.y * w + tid.x ) * kNtcChannelCount;
		for ( uint c = 0u; c < kNtcChannelCount; ++c ) {
			outLinearCh12[base + c] = float( ch[c] );
		}
	}
}
