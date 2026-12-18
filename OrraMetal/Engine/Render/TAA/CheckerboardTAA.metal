#include "CheckerboardTAA.h"
#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif

using namespace metal;
using namespace engine::render::taa;

// ============================================================================
// Shared Math Helpers (Color Spaces, Reversed-Z, Noise, Bayer)
// ============================================================================
inline float3 safeNormalize( float3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-12f ) );
}

inline half lumaRec709Half( half3 rgb ) {
	return dot( rgb, half3( 0.2126h, 0.7152h, 0.0722h ) );
}

inline float lumaRec709Float( float3 rgb ) {
	return dot( rgb, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline float3 sanitizeHdrFloat( float3 rgb ) {
	return all( isfinite( rgb ) ) ? clamp( rgb, float3( 0.0f ), float3( 65000.0f ) ) : float3( 0.0f );
}

inline float3 rgbToYCoCgFloat( float3 rgb ) {
	const float co = rgb.r - rgb.b;
	const float tmp = rgb.b + 0.5f * co;
	const float cg = rgb.g - tmp;
	const float y = tmp + 0.5f * cg;
	return float3( y, co, cg );
}

inline float3 yCoCgToRgbFloat( float3 ycocg ) {
	const float tmp = ycocg.x - 0.5f * ycocg.z;
	const float g = ycocg.z + tmp;
	const float b = tmp - 0.5f * ycocg.y;
	const float r = b + ycocg.y;
	return max( float3( 0.0f ), float3( r, g, b ) );
}

// Karis reversible luminance compression in FP32 prevents bright HDR speculars from
// inflating neighborhood variance AABBs, overflowing FP16 near 1.0, or ringing during filtering.
inline float3 karisCompressFloat( float3 rgb ) {
	const float3 safeRgb = max( rgb, float3( 0.0f ) );
	return safeRgb / ( 1.0f + lumaRec709Float( safeRgb ) );
}

inline float3 karisDecompressFloat( float3 c ) {
	float3 safeC = max( c, float3( 0.0f ) );
	const float l = lumaRec709Float( safeC );
	if ( l > 0.9995f ) {
		safeC *= ( 0.9995f / l );
	}
	const float3 outRgb = safeC / max( 1.0f - lumaRec709Float( safeC ), 1e-4f );
	return sanitizeHdrFloat( outRgb );
}

// Reversed-Z (near -> 1.0, far -> 0.0) to linear camera distance in cm.
inline float reversedZToLinearCm( float z, float nearCm, float farCm ) {
	const float denom = max( z * ( farCm - nearCm ) + nearCm, 1e-5f );
	return ( nearCm * farCm ) / denom;
}

// Spatio-temporal 4x4 Bayer threshold in (0, 1) rotated by golden-ratio offset.
inline float bayer4x4Temporal( uint2 px, uint frameIndex ) {
	constexpr float kBayer[16] = { 0.0f / 16.0f,  8.0f / 16.0f,	 2.0f / 16.0f,	10.0f / 16.0f,
								   12.0f / 16.0f, 4.0f / 16.0f,	 14.0f / 16.0f, 6.0f / 16.0f,
								   3.0f / 16.0f,  11.0f / 16.0f, 1.0f / 16.0f,	9.0f / 16.0f,
								   15.0f / 16.0f, 7.0f / 16.0f,	 13.0f / 16.0f, 5.0f / 16.0f };
	const uint2 offset = uint2( ( frameIndex * 3u ) & 3u, ( frameIndex * 5u ) & 3u );
	const uint2 cell = ( px + offset ) & 3u;
	return ( kBayer[cell.y * 4u + cell.x] + ( 0.5f / 16.0f ) );
}

// Interleaved Gradient Noise (Jimenez) for native-4K blue-noise-like grain.
inline float interleavedGradientNoise( float2 px, uint frameIndex ) {
	const float2 jittered =
		px + float2( float( frameIndex & 63u ) * 5.588238f, float( ( frameIndex * 7u ) & 63u ) * 3.171573f );
	return fract( 52.9829189f * fract( dot( jittered, float2( 0.06711056f, 0.00583715f ) ) ) );
}

// ============================================================================
// SECTION A: 45-Degree Rotated Checkerboard 2x MSAA Hardware Rasterization
// Half-width (W/2 x H) 2x MSAA with rotated diagonal sample positions:
//   Sample 0 = (0.25, 0.25) [(-0.25, -0.25) from center] -> full-res x = 2*cx
//   Sample 1 = (0.75, 0.75) [(+0.25, +0.25) from center] -> full-res x = 2*cx + 1
// Frame parity alternates active sample per scanline: active = (y ^ parity) & 1.
// Executes fragment shader at pixel rate (50% of 4K fragments) while pull-model
// interpolation evaluates the covered sample selected by the extraction tile.
// ============================================================================

struct CbVertOut {
	float4 clipPos [[position]];
	float4 currClip [[user( curr_clip )]];
	float4 prevClip [[user( prev_clip )]];
	float3 worldPos [[user( world_pos )]];
	float3 worldNormal [[user( world_normal )]];
	float4 albedoAlpha [[user( albedo_alpha )]];
	float4 uvAux [[user( uv_aux )]];
	float2 matRough [[user( mat_rough )]];
};

struct CbFragIn {
	float4 clipPos [[position]];
	interpolant<float4, interpolation::perspective> currClip [[user( curr_clip )]];
	interpolant<float4, interpolation::perspective> prevClip [[user( prev_clip )]];
	interpolant<float3, interpolation::perspective> worldPos [[user( world_pos )]];
	interpolant<float3, interpolation::perspective> worldNormal [[user( world_normal )]];
	interpolant<float4, interpolation::perspective> albedoAlpha [[user( albedo_alpha )]];
	interpolant<float4, interpolation::perspective> uvAux [[user( uv_aux )]];
	interpolant<float2, interpolation::perspective> matRough [[user( mat_rough )]];
};

struct CbFragOut {
	half4 color [[color( 0 )]];
	half4 motion [[color( 1 )]]; // xy = UV motion (prevUv - currUv), z = reactive mask, w = alpha
	float depth [[color( 2 )]];	 // exact reversed-Z depth [0..1]
	uint sampleMask [[sample_mask]];
};

// Sub-pixel Alpha-to-Coverage with temporal Bayer dithering for shimmer-free
// foliage leaves and fine hair tips.
inline uint cbFoliageHairAlphaToCoverage( float alpha, uint2 fullPixelCoord, uint frameIndex, uint activeSample,
										  uint inMask ) {
	const float threshold = bayer4x4Temporal( fullPixelCoord, frameIndex );
	if ( alpha < threshold ) {
		return 0u;
	}
	return inMask & ( 1u << activeSample );
}

// Shared physically-motivated surface evaluator used identically by both the
// half-width checkerboard pass and the native-4K ground truth verification pass.
inline float3 cbShadeSurface( float3 worldPos, float3 worldNormal, float3 baseAlbedo, float2 uv,
							  float roughness, float wetness, constant CbDrawUniforms& draw ) {
	float3 albedo = baseAlbedo;
	const int patternMode = int( draw.flags.x + 0.5f );
	const float freq = max( draw.flags.z, 1.0f );

	if ( patternMode == 1 ) {
		// High-frequency vertical + 45-degree diagonal spatial test pattern
		// (exercises Nyquist horizontal, vertical, and diagonal resolution).
		const float vertBand = 0.5f + 0.5f * sin( uv.x * freq * 6.2831853f );
		const float diagBand = 0.5f + 0.5f * sin( ( uv.x + uv.y ) * freq * 0.70710678f * 6.2831853f );
		const float checker =
			( ( int( floor( uv.x * freq * 0.5f ) ) + int( floor( uv.y * freq * 0.5f ) ) ) & 1 ) != 0 ? 0.85f
																									 : 0.25f;
		const float zone = smoothstep( 0.48f, 0.52f, uv.x );
		const float pat = mix( 0.5f * ( vertBand + diagBand ), checker, zone );
		albedo = baseAlbedo * ( 0.25f + 0.75f * pat );
	} else if ( patternMode == 2 ) {
		// Razor-sharp vertical + 45-degree diagonal step edges for disocclusion
		// ghosting & edge-contrast verification.
		const float vStep = ( uv.x >= 0.40f ) ? 0.90f : 0.12f;
		const float dStep = ( ( uv.x - uv.y ) >= -0.23f ) ? 0.88f : 0.10f;
		const float useDiag = step( 0.50f, uv.y );
		const float edgeVal = mix( vStep, dStep, useDiag );
		albedo = float3( edgeVal );
	}

	const float3 N = safeNormalize( worldNormal );
	const float3 L = safeNormalize( draw.lightDirIntensity.xyz );
	const float3 V = safeNormalize( draw.cameraPos.xyz - worldPos );
	const float3 H = safeNormalize( L + V );

	const float ndotl = saturate( dot( N, L ) );
	const float ndoth = saturate( dot( N, H ) );
	// This comparison draw has an authored peak, independent of the
	// full-resolution and checkerboard sample counts. Use the evaluated
	// material width and normalize the common GGX shape to that peak.
	const float slope = ::engine::render::microfacet::slope( roughness );
	const float square = slope * slope;
	const auto angle = ::engine::render::microfacet::angle( N, H, ndoth );
	const float shape = M_PI_F * square * ::engine::render::microfacet::distribution( angle, square );
	const float spec = ndoth > 0.f ? shape * ( 0.04f + 0.20f * saturate( wetness ) ) : 0.f;

	const float3 diffuse =
		albedo * ( draw.lightColorAmbient.w + draw.lightColorAmbient.rgb * draw.lightDirIntensity.w * ndotl );
	const float3 specular = draw.lightColorAmbient.rgb * ( draw.lightDirIntensity.w * spec * ndotl );
	return max( float3( 0.0f ), diffuse + specular );
}

vertex CbVertOut cbVertex( uint vid [[vertex_id]], const device CbVertexIn* vertices [[buffer( 0 )]],
						   constant CbDrawUniforms& draw [[buffer( 1 )]],
						   constant CheckerboardUniforms& cb [[buffer( 2 )]] ) {
	const CbVertexIn v = vertices[vid];
	const float4 worldPos4 = draw.model * float4( v.posMat.xyz, 1.0f );
	const float4 prevWorldPos4 = draw.prevModel * float4( v.posMat.xyz, 1.0f );

	const float4 currClipUnjittered = draw.viewProj * worldPos4;
	const float4 prevClipUnjittered = draw.prevViewProj * prevWorldPos4;

	float4 jitteredClip = currClipUnjittered;
	jitteredClip.xy += cb.jitterNdc * jitteredClip.w;

	const float3x3 normalMat = float3x3( draw.model[0].xyz, draw.model[1].xyz, draw.model[2].xyz );

	CbVertOut out;
	out.clipPos = jitteredClip;
	out.currClip = currClipUnjittered;
	out.prevClip = prevClipUnjittered;
	out.worldPos = worldPos4.xyz;
	out.worldNormal = safeNormalize( normalMat * v.normRough.xyz );
	out.albedoAlpha = v.albedoAlpha;
	out.uvAux = v.uvAux;
	out.matRough = float2( v.posMat.w, v.normRough.w );
	return out;
}

fragment CbFragOut cbFragment( CbFragIn in [[stage_in]], uint inMask [[sample_mask]],
							   constant CbDrawUniforms& draw [[buffer( 1 )]],
							   constant CheckerboardUniforms& cb [[buffer( 2 )]] ) {
	const uint cx = uint( in.clipPos.x );
	const uint y = uint( in.clipPos.y );
	const uint activeSample = ( y ^ cb.frameParity ) & 1u;

	// Skip geometry that only covers the inactive checkerboard site this frame.
	if ( ( inMask & ( 1u << activeSample ) ) == 0u ) {
		discard_fragment();
	}

	// The row centre can lie outside a primitive covering the diagonal site.
	// Pull every attribute at the same sample whose coverage we just tested.
	const float4 albedoAlpha = in.albedoAlpha.interpolate_at_sample( activeSample );
	const uint2 fullPx = uint2( ( cx << 1u ) + activeSample, y );

	uint outMask = inMask & ( 1u << activeSample );
	if ( draw.flags.y > 0.5f ) {
		outMask = cbFoliageHairAlphaToCoverage( albedoAlpha.a, fullPx, cb.frameIndex, activeSample, inMask );
		if ( outMask == 0u ) {
			discard_fragment();
		}
	}

	const float4 currC = in.currClip.interpolate_at_sample( activeSample );
	const float4 prevC = in.prevClip.interpolate_at_sample( activeSample );
	const float3 worldPos = in.worldPos.interpolate_at_sample( activeSample );
	const float3 worldNormal = in.worldNormal.interpolate_at_sample( activeSample );
	const float4 uvAux = in.uvAux.interpolate_at_sample( activeSample );
	const float2 matRough = in.matRough.interpolate_at_sample( activeSample );

	const float invCurrW = 1.0f / max( abs( currC.w ), 1e-6f );
	const bool prevBehindCamera = ( prevC.w <= 1e-5f );
	float2 motionUv = float2( 2.0f );
	if ( !prevBehindCamera ) {
		const float invPrevW = 1.0f / prevC.w;
		const float2 currUv = float2( 0.5f + 0.5f * currC.x * invCurrW, 0.5f - 0.5f * currC.y * invCurrW );
		const float2 prevUv = float2( 0.5f + 0.5f * prevC.x * invPrevW, 0.5f - 0.5f * prevC.y * invPrevW );
		motionUv = clamp( prevUv - currUv, float2( -1.0f ), float2( 1.0f ) );
	}

	const float3 litRgb =
		cbShadeSurface( worldPos, worldNormal, albedoAlpha.rgb, uvAux.xy, matRough.y, uvAux.z, draw );
	const float reactive = prevBehindCamera ? 1.0f : saturate( max( uvAux.w, draw.flags.w ) );
	const float clipZ = clamp( currC.z * invCurrW, 0.0f, 1.0f );

	CbFragOut out;
	out.color = half4( half3( litRgb ), 1.0h );
	out.motion = half4( half2( motionUv ), half( reactive ), half( albedoAlpha.a ) );
	out.depth = clipZ;
	out.sampleMask = outMask;
	return out;
}

// Single-sample native 4K ground truth fragment entry point (shares exact cbShadeSurface).
fragment half4 cbNativeGroundTruthFragment( CbVertOut in [[stage_in]],
											constant CbDrawUniforms& draw [[buffer( 1 )]] ) {
	const float3 litRgb = cbShadeSurface( in.worldPos, in.worldNormal, in.albedoAlpha.rgb, in.uvAux.xy,
										  in.matRough.y, in.uvAux.z, draw );
	return half4( half3( litRgb ), 1.0h );
}

// On-chip Apple Silicon TBDR Tile Kernel: extracts ONLY the active checkerboard
// MSAA sample from MTLStorageModeMemoryless 2x MSAA tile attachments into compact
// private single-sample RG11B10F / RGBA16F / R32F buffers (zero MSAA VRAM!).
struct CbMsaaTile {
	half4 color [[color( 0 )]];
	half4 motion [[color( 1 )]];
	float depth [[color( 2 )]];
};

kernel void cbExtractTileKernel( imageblock<CbMsaaTile, imageblock_layout_implicit> imgBlk,
								 ushort2 tid [[thread_position_in_threadgroup]],
								 ushort2 gid [[thread_position_in_grid]],
								 constant CheckerboardUniforms& cb [[buffer( 0 )]],
								 texture2d<half, access::write> outCbColor [[texture( 0 )]],
								 texture2d<half, access::write> outCbMotion [[texture( 1 )]],
								 texture2d<float, access::write> outCbDepth [[texture( 2 )]] ) {
	if ( gid.x >= cb.cbW || gid.y >= cb.cbH ) {
		return;
	}
	if ( tid.x >= imgBlk.get_width() || tid.y >= imgBlk.get_height() ) {
		return;
	}
	const ushort activeSample = ushort( ( uint( gid.y ) ^ cb.frameParity ) & 1u );
	const CbMsaaTile s = imgBlk.read( tid, activeSample, imageblock_data_rate::sample );
	outCbColor.write( s.color, gid );
	outCbMotion.write( s.motion, gid );
	outCbDepth.write( float4( s.depth, 0.0f, 0.0f, 1.0f ), gid );
}

// ============================================================================
// SECTION B: Checkerboard TAA Resolve (2-Pixel Horizontal Pair + SRAM Tile)
//   1. 18x20 Threadgroup SRAM Tile Cache (12.8x fewer global cbColor/cbDepth reads)
//   2. Pre-Gated 1-Tap Static / 5-Tap Catmull-Rom Cubic History Reprojection
//   3. 3x3 Depth-Dilated Closest-Velocity Selection (reversed-Z max)
//   4. Variance-Guided YCoCg AABB Clamping (Karis-weighted + ray-to-AABB clip)
//   5. Reactive Material Mask (anti-ghosting for rain, glints, fine hair)
//   6. Structure-Tensor + Edge-Directed 4-Diagonal Spatial Disocclusion Fallback
// ============================================================================

// 1-Tap Static Fast Path + Reversible FP32 Karis-Weighted 5-Tap Catmull-Rom History Reconstruction.
// Compresses each tap via karisCompressFloat before applying negative Catmull-Rom side lobes so
// bright HDR specular highlights never ring dark halos or hit FP16 1.0 rounding, then safely decompresses.
inline float3 reconstructHistoryCatmullRom5Tap( texture2d<half> historyTex, float2 at,
												float2 prevInternalSize, float2 invHistTexSize ) {
	const float2 f = fract( at - 0.5f );
	const float2 distToInt = min( f, 1.0f - f );
	if ( all( distToInt < float2( 1e-3f ) ) ) {
		const uint2 p = min( uint2( floor( at ) ), uint2( prevInternalSize ) - 1u );
		return sanitizeHdrFloat( float3( historyTex.read( p ).rgb ) );
	}

	constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );
	const float2 low = at - f;
	const float2 side = -0.5f * f * ( 1.0f - f );
	const float2 pair = 1.0f - side;
	const float2 centre = low + f * ( 0.5f + f * ( 2.0f - 1.5f * f ) ) / pair;

	const float2 maxUv = ( prevInternalSize - float2( 0.5f ) ) * invHistTexSize;
	const float2 minUv = float2( 0.5f ) * invHistTexSize;
	const float2 uvC = clamp( centre * invHistTexSize, minUv, maxUv );
	const float2 uvL = clamp( ( low - 1.0f ) * invHistTexSize, minUv, maxUv );
	const float2 uvH = clamp( ( low + 2.0f ) * invHistTexSize, minUv, maxUv );

	const float3 tC = karisCompressFloat( sanitizeHdrFloat( float3( historyTex.sample( linearClamp, uvC ).rgb ) ) );
	const float3 tL = karisCompressFloat(
		sanitizeHdrFloat( float3( historyTex.sample( linearClamp, float2( uvL.x, uvC.y ) ).rgb ) ) );
	const float3 tR = karisCompressFloat(
		sanitizeHdrFloat( float3( historyTex.sample( linearClamp, float2( uvH.x, uvC.y ) ).rgb ) ) );
	const float3 tU = karisCompressFloat(
		sanitizeHdrFloat( float3( historyTex.sample( linearClamp, float2( uvC.x, uvL.y ) ).rgb ) ) );
	const float3 tD = karisCompressFloat(
		sanitizeHdrFloat( float3( historyTex.sample( linearClamp, float2( uvC.x, uvH.y ) ).rgb ) ) );

	float3 sum = tC * ( pair.x * pair.y );
	const float2 neg = side * pair.yx;
	sum += tL * ( ( 1.0f - f.x ) * neg.x );
	sum += tR * ( f.x * neg.x );
	sum += tU * ( ( 1.0f - f.y ) * neg.y );
	sum += tD * ( f.y * neg.y );
	sum = max( float3( 0.0f ), sum * ( 1.0f / max( 1.0f - side.x * side.y, 1e-4f ) ) );

	const float maxTapLuma =
		max( lumaRec709Float( tC ),
			 max( max( lumaRec709Float( tL ), lumaRec709Float( tR ) ),
				  max( lumaRec709Float( tU ), lumaRec709Float( tD ) ) ) );
	const float capLuma = min( maxTapLuma, 0.9995f );
	const float sumLuma = lumaRec709Float( sum );
	if ( sumLuma > capLuma && sumLuma > 1e-6f ) {
		sum *= ( capLuma / sumLuma );
	}
	return karisDecompressFloat( sum );
}

// Depth-aware FP32 Karis-weighted unjitter filter across the 5-tap rotated diamond lattice
// {(0,0), (-1,-1), (+1,-1), (-1,+1), (+1,+1)} when cb.jitterNdc is non-zero.
inline float3 unjitterShadedDiamondFloat( float3 cC, float3 cTL, float3 cTR, float3 cBL, float3 cBR, float dC,
										  float dTL, float dTR, float dBL, float dBR, float2 jitterPx,
										  float nearCm, float farCm, float depthThresh ) {
	const float linC = reversedZToLinearCm( dC, nearCm, farCm );
	const float invThresh = 1.0f / max( depthThresh, 1e-4f );
	const float3 cols[5] = { cC, cTL, cTR, cBL, cBR };
	const float depths[5] = { dC, dTL, dTR, dBL, dBR };
	const float2 offs[5] = { float2( 0.0f, 0.0f ), float2( -1.0f, -1.0f ), float2( 1.0f, -1.0f ),
							 float2( -1.0f, 1.0f ), float2( 1.0f, 1.0f ) };

	float3 accum = float3( 0.0f );
	float wSum = 0.0f;
	for ( int k = 0; k < 5; ++k ) {
		const float2 d = offs[k] - jitterPx;
		float w = exp( -2.29f * dot( d, d ) );
		if ( k > 0 ) {
			const float linK = reversedZToLinearCm( depths[k], nearCm, farCm );
			const float relDiff = abs( linC - linK ) / max( max( linC, linK ), 1.0f );
			w *= ( 1.0f - smoothstep( 0.5f, 1.5f, relDiff * invThresh ) );
		}
		accum += karisCompressFloat( sanitizeHdrFloat( cols[k] ) ) * w;
		wSum += w;
	}
	if ( wSum <= 1e-5f ) {
		return sanitizeHdrFloat( cC );
	}
	return karisDecompressFloat( accum / wSum );
}

// Chromaticity-preserving ray-to-AABB clip in FP32 YCoCg space (clips history toward mean).
inline float3 clipToYCoCgAABBFloat( float3 histYCoCg, float3 aabbMin, float3 aabbMax, float3 center ) {
	if ( all( histYCoCg >= aabbMin ) && all( histYCoCg <= aabbMax ) ) {
		return histYCoCg;
	}
	const float3 clampedCenter = clamp( center, aabbMin, aabbMax );
	const float3 ray = histYCoCg - clampedCenter;
	const bool3 moving = abs( ray ) > float3( 1e-5f );
	const float3 safeRay = select( float3( 1.0f ), ray, moving );
	const float3 tMin = ( aabbMin - clampedCenter ) / safeRay;
	const float3 tMax = ( aabbMax - clampedCenter ) / safeRay;
	const float3 tExit = select( float3( 1.0f ), max( tMin, tMax ), moving );
	const float t = saturate( min( tExit.x, min( tExit.y, tExit.z ) ) );
	return clamp( clampedCenter + ray * t, aabbMin, aabbMax );
}

// Structure-Tensor + Edge-Directed 4-Diagonal Spatial Disocclusion Reconstruction
// in FP16 using precomputed Rec.709 lumas stored in .w of the threadgroup tile cache.
inline half3 reconstructDisoccludedEdgeDirectedHalf( half4 cN, half4 cS, half4 cW, half4 cE, half4 cTL,
													 half4 cTR, half4 cBL, half4 cBR, float dN, float dS,
													 float dW, float dE, float dTL, float dTR, float dBL,
													 float dBR ) {
	const half yN = cN.w;
	const half yS = cS.w;
	const half yW = cW.w;
	const half yE = cE.w;
	const half yTL = cTL.w;
	const half yTR = cTR.w;
	const half yBL = cBL.w;
	const half yBR = cBR.w;

	// 2x2 local structure tensor from horizontal, vertical, and diagonal gradients.
	const half gx0 = yE - yW;
	const half gy0 = yS - yN;
	const half gDiag1 = ( yBR - yTL ) * 0.5h; // along TL -> BR (\)
	const half gDiag2 = ( yBL - yTR ) * 0.5h; // along TR -> BL (/)
	const half gx1 = ( gDiag1 - gDiag2 ) * 0.70710678h;
	const half gy1 = ( gDiag1 + gDiag2 ) * 0.70710678h;

	const half jxx = gx0 * gx0 + 0.5h * gx1 * gx1;
	const half jyy = gy0 * gy0 + 0.5h * gy1 * gy1;
	const half jxy = gx0 * gy0 + 0.5h * gx1 * gy1;
	const half trace = jxx + jyy;

	// Skip sqrt & orientation tensor evaluation on flat low-gradient neighborhoods.
	half tensorVertFavor = 1.0h;
	half tensorHorizFavor = 1.0h;
	half tensorDiag1Favor = 1.0h;
	half tensorDiag2Favor = 1.0h;
	if ( trace >= 1e-4h ) {
		const half diff = jxx - jyy;
		const half coherence = sqrt( diff * diff + 4.0h * jxy * jxy ) / trace;
		if ( coherence > 0.25h ) {
			tensorVertFavor = ( jxx > jyy * 1.5h ) ? 0.75h : 1.0h;
			tensorHorizFavor = ( jyy > jxx * 1.5h ) ? 0.75h : 1.0h;
			tensorDiag1Favor = ( jxy < -0.25h * trace ) ? 0.75h : 1.0h;
			tensorDiag2Favor = ( jxy > 0.25h * trace ) ? 0.75h : 1.0h;
		}
	}

	// Depth-aware directional gradient costs along all 4 candidate orientations.
	const float invMaxDNS = 4.0f / max( max( dN, dS ), 1e-4f );
	const float invMaxDWE = 4.0f / max( max( dW, dE ), 1e-4f );
	const half gradV = abs( yN - yS ) + half( abs( dN - dS ) * invMaxDNS );
	const half gradH = abs( yW - yE ) + half( abs( dW - dE ) * invMaxDWE );

	// Diagonal (\) TL->BR: edge runs along (-1,-1)<->(+1,+1), so N==E and W==S on each side.
	const half gradDiagTLBR =
		0.5h * ( abs( yN - yE ) + abs( yW - yS ) ) + 0.25h * abs( yTL - yBR ) +
		half( 0.5f * ( abs( dN - dE ) + abs( dW - dS ) ) * invMaxDNS );

	// Diagonal (/) TR->BL: edge runs along (+1,-1)<->(-1,+1), so N==W and E==S on each side.
	const half gradDiagTRBL =
		0.5h * ( abs( yN - yW ) + abs( yE - yS ) ) + 0.25h * abs( yTR - yBL ) +
		half( 0.5f * ( abs( dN - dW ) + abs( dE - dS ) ) * invMaxDNS );

	const half costV = gradV * tensorVertFavor;
	const half costH = gradH * tensorHorizFavor;
	const half costD1 = gradDiagTLBR * tensorDiag1Favor;
	const half costD2 = gradDiagTRBL * tensorDiag2Favor;

	const half minHV = min( costV, costH );
	const half minDiag = min( costD1, costD2 );

	if ( minHV <= minDiag + 1e-4h ) {
		if ( costV <= costH ) {
			return 0.5h * ( cN.rgb + cS.rgb );
		}
		return 0.5h * ( cW.rgb + cE.rgb );
	}

	if ( costD1 <= costD2 ) {
		const float neDepth = 0.5f * ( dN + dE );
		const float wsDepth = 0.5f * ( dW + dS );
		const float depthDelta = abs( neDepth - wsDepth ) / max( max( neDepth, wsDepth ), 1e-4f );
		if ( depthDelta > 0.04f ) {
			return ( neDepth > wsDepth ) ? 0.5h * ( cN.rgb + cE.rgb ) : 0.5h * ( cW.rgb + cS.rgb );
		}
		const half wTLBR = 1.0h / ( 0.02h + abs( yTL - yBR ) + half( abs( dTL - dBR ) ) );
		const half wNE = 1.0h / ( 0.02h + abs( yN - yE ) );
		const half wWS = 1.0h / ( 0.02h + abs( yW - yS ) );
		const half3 cDiagPair = 0.5h * ( cTL.rgb + cBR.rgb );
		return ( cDiagPair * wTLBR + 0.5h * ( cN.rgb + cE.rgb ) * wNE + 0.5h * ( cW.rgb + cS.rgb ) * wWS ) /
			   ( wTLBR + wNE + wWS );
	} else {
		const float nwDepth = 0.5f * ( dN + dW );
		const float esDepth = 0.5f * ( dE + dS );
		const float depthDelta = abs( nwDepth - esDepth ) / max( max( nwDepth, esDepth ), 1e-4f );
		if ( depthDelta > 0.04f ) {
			return ( nwDepth > esDepth ) ? 0.5h * ( cN.rgb + cW.rgb ) : 0.5h * ( cE.rgb + cS.rgb );
		}
		const half wTRBL = 1.0h / ( 0.02h + abs( yTR - yBL ) + half( abs( dTR - dBL ) ) );
		const half wNW = 1.0h / ( 0.02h + abs( yN - yW ) );
		const half wES = 1.0h / ( 0.02h + abs( yE - yS ) );
		const half3 cDiagPair = 0.5h * ( cTR.rgb + cBL.rgb );
		return ( cDiagPair * wTRBL + 0.5h * ( cN.rgb + cW.rgb ) * wNW + 0.5h * ( cE.rgb + cS.rgb ) * wES ) /
			   ( wTRBL + wNW + wES );
	}
}

// Dispatched at half-width (cbW x cbH) with 16x16 threadgroups (= 32x16 full-res tiles).
// Each thread resolves BOTH the shaded pixel (2*cx + s, y) and unshaded pixel (2*cx + 1 - s, y)
// with zero shaded/unshaded SIMD divergence and an 18x20 threadgroup SRAM neighborhood cache!
kernel void checkerboardTAAResolve( uint2 gid [[thread_position_in_grid]],
									uint2 tid [[thread_position_in_threadgroup]],
									uint2 tgId [[threadgroup_position_in_grid]],
									constant CheckerboardUniforms& cb [[buffer( 0 )]],
									texture2d<half> cbColor [[texture( 0 )]],
									texture2d<half> cbMotion [[texture( 1 )]],
									texture2d<float> cbDepth [[texture( 2 )]],
									texture2d<half> prevHistoryColor [[texture( 3 )]],
									texture2d<float> prevHistoryDepth [[texture( 4 )]],
									texture2d<half, access::write> outResolvedColor [[texture( 5 )]],
									texture2d<float, access::write> outResolvedDepth [[texture( 6 )]] ) {
	threadgroup half4 tgColorLuma[20][18];
	threadgroup float4 tgYCoCg[20][18];
	threadgroup float tgDepth[20][18];

	const int2 tileOrigin = int2( int( tgId.x * 16u ) - 1, int( tgId.y * 16u ) - 2 );
	const int2 maxCb = int2( int( cb.cbW ) - 1, int( cb.cbH ) - 1 );
	const uint linTid = tid.y * 16u + tid.x;
	const bool loadYCoCg = ( cb.historyValid != 0u );

	// Cooperatively cache the 18x20 checkerboard neighborhood once per 32x16 full-res tile.
	for ( uint idx = linTid; idx < 360u; idx += 256u ) {
		const uint ly = idx / 18u;
		const uint lx = idx - ly * 18u;
		const uint2 coord = uint2( clamp( tileOrigin + int2( int( lx ), int( ly ) ), int2( 0 ), maxCb ) );
		const float3 colF = sanitizeHdrFloat( float3( cbColor.read( coord ).rgb ) );
		const half luma = half( min( lumaRec709Float( colF ), 65000.0f ) );
		tgColorLuma[ly][lx] = half4( half3( colF ), luma );
		if ( loadYCoCg ) {
			const float3 kCol = karisCompressFloat( colF );
			tgYCoCg[ly][lx] = float4( rgbToYCoCgFloat( kCol ), lumaRec709Float( kCol ) );
		}
		tgDepth[ly][lx] = cbDepth.read( coord ).r;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( gid.x >= cb.cbW || gid.y >= cb.cbH ) {
		return;
	}

	const uint s = ( gid.y ^ cb.frameParity ) & 1u;
	const uint lx = tid.x + 1u;
	const uint ly = tid.y + 2u;
	const half4 selfMot = cbMotion.read( gid );

	const float2 internalSize = float2( float( cb.internalW ), float( cb.internalH ) );
	const float2 invInternalSize = 1.0f / internalSize;
	const float2 prevInternalSize =
		float2( float( max( cb.prevInternalW, 1u ) ), float( max( cb.prevInternalH, 1u ) ) );
	const uint2 prevMaxPx = uint2( prevInternalSize ) - 1u;
	const float2 invHistSize =
		1.0f / float2( float( prevHistoryColor.get_width() ), float( prevHistoryColor.get_height() ) );
	const bool hasJitter = any( abs( cb.jitterNdc ) > float2( 1e-6f ) );
	const float2 jitterPx =
		hasJitter ? clamp( float2( 0.5f * cb.jitterNdc.x * internalSize.x, -0.5f * cb.jitterNdc.y * internalSize.y ),
						   float2( -0.75f ), float2( 0.75f ) )
				  : float2( 0.0f );

	// ------------------------------------------------------------------------
	// 1. Shaded Full-Res Pixel: pS = (2*cx + s, y)
	// ------------------------------------------------------------------------
	{
		const uint2 pS = uint2( ( gid.x << 1u ) + s, gid.y );
		const float3 cRawCenter = float3( tgColorLuma[ly][lx].rgb );
		const float dCenter = tgDepth[ly][lx];

		const float dN = tgDepth[ly - 2u][lx];
		const float dS = tgDepth[ly + 2u][lx];
		const float dW = tgDepth[ly][lx - 1u];
		const float dE = tgDepth[ly][lx + 1u];
		const float dTL = tgDepth[ly - 1u][lx + s - 1u];
		const float dTR = tgDepth[ly - 1u][lx + s];
		const float dBL = tgDepth[ly + 1u][lx + s - 1u];
		const float dBR = tgDepth[ly + 1u][lx + s];

		const float3 cCenter =
			hasJitter
				? unjitterShadedDiamondFloat( cRawCenter, float3( tgColorLuma[ly - 1u][lx + s - 1u].rgb ),
											  float3( tgColorLuma[ly - 1u][lx + s].rgb ),
											  float3( tgColorLuma[ly + 1u][lx + s - 1u].rgb ),
											  float3( tgColorLuma[ly + 1u][lx + s].rgb ), dCenter, dTL, dTR, dBL,
											  dBR, jitterPx, cb.nearPlaneCm, cb.farPlaneCm,
											  cb.disocclusionDepthThresh )
				: cRawCenter;

		uint bestLx = lx;
		uint bestLy = ly;
		float closestZ = dCenter;
		if ( dN > closestZ ) {
			closestZ = dN;
			bestLx = lx;
			bestLy = ly - 2u;
		}
		if ( dS > closestZ ) {
			closestZ = dS;
			bestLx = lx;
			bestLy = ly + 2u;
		}
		if ( dW > closestZ ) {
			closestZ = dW;
			bestLx = lx - 1u;
			bestLy = ly;
		}
		if ( dE > closestZ ) {
			closestZ = dE;
			bestLx = lx + 1u;
			bestLy = ly;
		}
		if ( dTL > closestZ ) {
			closestZ = dTL;
			bestLx = lx + s - 1u;
			bestLy = ly - 1u;
		}
		if ( dTR > closestZ ) {
			closestZ = dTR;
			bestLx = lx + s;
			bestLy = ly - 1u;
		}
		if ( dBL > closestZ ) {
			closestZ = dBL;
			bestLx = lx + s - 1u;
			bestLy = ly + 1u;
		}
		if ( dBR > closestZ ) {
			closestZ = dBR;
			bestLx = lx + s;
			bestLy = ly + 1u;
		}

		const half4 closestMot =
			( bestLx == lx && bestLy == ly )
				? selfMot
				: cbMotion.read( uint2( clamp( tileOrigin + int2( int( bestLx ), int( bestLy ) ), int2( 0 ),
											   maxCb ) ) );
		const float2 motionUv = float2( closestMot.xy );
		const float reactive = float( max( selfMot.z, closestMot.z ) );
		const float speedPx = length( motionUv * internalSize );
		const bool fastMoving = ( speedPx > 0.25f );

		float3 resolvedRgb = cCenter;
		if ( cb.historyValid != 0u && reactive <= 0.85f ) {
			const float2 currUv = ( float2( pS ) + 0.5f ) * invInternalSize;
			const float2 prevUv = currUv + motionUv;
			const bool outOfBounds = any( prevUv < float2( 0.0f ) ) || any( prevUv > float2( 1.0f ) );

			if ( !outOfBounds ) {
				const float2 at =
					clamp( prevUv * prevInternalSize, float2( 0.5f ), prevInternalSize - float2( 0.5f ) );
				const uint2 prevDepthPx = min( uint2( floor( at ) ), prevMaxPx );
				const float rawHistZ = prevHistoryDepth.read( prevDepthPx ).r;
				const bool departedOccluder = ( rawHistZ < 0.0f ) && ( speedPx < 0.20f );
				const float histZ = abs( rawHistZ );
				const float linCurr = reversedZToLinearCm( dCenter, cb.nearPlaneCm, cb.farPlaneCm );
				const float linHist = reversedZToLinearCm( histZ, cb.nearPlaneCm, cb.farPlaneCm );
				const float relDepthDiff = abs( linCurr - linHist ) / max( max( linCurr, linHist ), 1.0f );
				const bool depthDisoccluded = ( relDepthDiff > cb.disocclusionDepthThresh );

				if ( !departedOccluder && !depthDisoccluded ) {
					const float3 histRgb =
						reconstructHistoryCatmullRom5Tap( prevHistoryColor, at, prevInternalSize, invHistSize );

					const float4 y0 = tgYCoCg[ly][lx];
					const float4 y1 = tgYCoCg[ly - 2u][lx];
					const float4 y2 = tgYCoCg[ly + 2u][lx];
					const float4 y3 = tgYCoCg[ly][lx - 1u];
					const float4 y4 = tgYCoCg[ly][lx + 1u];
					const float4 y5 = tgYCoCg[ly - 1u][lx + s - 1u];
					const float4 y6 = tgYCoCg[ly - 1u][lx + s];
					const float4 y7 = tgYCoCg[ly + 1u][lx + s - 1u];
					const float4 y8 = tgYCoCg[ly + 1u][lx + s];

					const float3 m1 =
						y0.xyz + y1.xyz + y2.xyz + y3.xyz + y4.xyz + y5.xyz + y6.xyz + y7.xyz + y8.xyz;
					const float3 m2 = y0.xyz * y0.xyz + y1.xyz * y1.xyz + y2.xyz * y2.xyz + y3.xyz * y3.xyz +
									  y4.xyz * y4.xyz + y5.xyz * y5.xyz + y6.xyz * y6.xyz + y7.xyz * y7.xyz +
									  y8.xyz * y8.xyz;
					const float3 minY = min( y0.xyz, min( min( min( y1.xyz, y2.xyz ), min( y3.xyz, y4.xyz ) ),
														  min( min( y5.xyz, y6.xyz ), min( y7.xyz, y8.xyz ) ) ) );
					const float3 maxY = max( y0.xyz, max( max( max( y1.xyz, y2.xyz ), max( y3.xyz, y4.xyz ) ),
														  max( max( y5.xyz, y6.xyz ), max( y7.xyz, y8.xyz ) ) ) );
					const float maxNeighKarisLuma =
						max( y0.w, max( max( max( y1.w, y2.w ), max( y3.w, y4.w ) ),
										max( max( y5.w, y6.w ), max( y7.w, y8.w ) ) ) );

					const float3 mu = m1 * ( 1.0f / 9.0f );
					const float3 sigma = sqrt( max( float3( 0.0f ), m2 * ( 1.0f / 9.0f ) - mu * mu ) );
					const float effGamma = max( 0.55f, cb.varianceGamma * ( 1.0f - 0.55f * reactive ) );
					const float3 aabbMin = max( minY, mu - effGamma * sigma );
					const float3 aabbMax = min( maxY, mu + effGamma * sigma );

					const float3 histYCoCg = rgbToYCoCgFloat( karisCompressFloat( histRgb ) );
					const float3 clampedYCoCg = clipToYCoCgAABBFloat( histYCoCg, aabbMin, aabbMax, mu );
					const float lumaDiv = abs( histYCoCg.x - clampedYCoCg.x ) /
										  max( max( abs( mu.x ), abs( histYCoCg.x ) ), 0.05f );
					const bool lumaDisoccluded = ( lumaDiv > 0.45f ) && ( speedPx > 0.05f || rawHistZ < 0.0f );

					if ( !lumaDisoccluded ) {
						float3 clampedKaris = yCoCgToRgbFloat( clampedYCoCg );
						const float clampedLuma = lumaRec709Float( clampedKaris );
						const float capLuma = min( maxNeighKarisLuma, 0.9995f );
						if ( clampedLuma > capLuma && clampedLuma > 1e-6f ) {
							clampedKaris *= ( capLuma / clampedLuma );
						}
						const float3 clampedHistRgb = karisDecompressFloat( clampedKaris );
						const float speedAtten = 1.0f / ( 1.0f + speedPx * cb.velocityRejectionScale );
						const float histW =
							clamp( cb.historyBlendMin * speedAtten * ( 1.0f - 0.92f * reactive ), 0.0f, 0.5f );
						resolvedRgb = mix( cCenter, clampedHistRgb, histW );
					}
				}
			}
		}

		outResolvedColor.write( half4( half3( sanitizeHdrFloat( resolvedRgb ) ), 1.0h ), pS );
		outResolvedDepth.write( float4( fastMoving ? -dCenter : dCenter, 0.0f, 0.0f, 1.0f ), pS );
	}

	// ------------------------------------------------------------------------
	// 2. Unshaded Full-Res Pixel: pU = (2*cx + 1 - s, y)
	// ------------------------------------------------------------------------
	{
		const uint2 pU = uint2( ( gid.x << 1u ) + ( 1u - s ), gid.y );
		const uint wLx = lx - s;
		const uint eLx = lx + 1u - s;

		const half4 cN = tgColorLuma[ly - 1u][lx];
		const half4 cS = tgColorLuma[ly + 1u][lx];
		const half4 cW = tgColorLuma[ly][wLx];
		const half4 cE = tgColorLuma[ly][eLx];
		const half4 cTL = tgColorLuma[ly - 1u][lx - 1u];
		const half4 cTR = tgColorLuma[ly - 1u][lx + 1u];
		const half4 cBL = tgColorLuma[ly + 1u][lx - 1u];
		const half4 cBR = tgColorLuma[ly + 1u][lx + 1u];

		const float dN = tgDepth[ly - 1u][lx];
		const float dS = tgDepth[ly + 1u][lx];
		const float dW = tgDepth[ly][wLx];
		const float dE = tgDepth[ly][eLx];
		const float dTL = tgDepth[ly - 1u][lx - 1u];
		const float dTR = tgDepth[ly - 1u][lx + 1u];
		const float dBL = tgDepth[ly + 1u][lx - 1u];
		const float dBR = tgDepth[ly + 1u][lx + 1u];

		uint bestLx = lx;
		uint bestLy = ly - 1u;
		float closestZ = dN;
		if ( dS > closestZ ) {
			closestZ = dS;
			bestLx = lx;
			bestLy = ly + 1u;
		}
		if ( dW > closestZ ) {
			closestZ = dW;
			bestLx = wLx;
			bestLy = ly;
		}
		if ( dE > closestZ ) {
			closestZ = dE;
			bestLx = eLx;
			bestLy = ly;
		}
		if ( dTL > closestZ ) {
			closestZ = dTL;
			bestLx = lx - 1u;
			bestLy = ly - 1u;
		}
		if ( dTR > closestZ ) {
			closestZ = dTR;
			bestLx = lx + 1u;
			bestLy = ly - 1u;
		}
		if ( dBL > closestZ ) {
			closestZ = dBL;
			bestLx = lx - 1u;
			bestLy = ly + 1u;
		}
		if ( dBR > closestZ ) {
			closestZ = dBR;
			bestLx = lx + 1u;
			bestLy = ly + 1u;
		}

		const half4 closestMot =
			( bestLx == lx && bestLy == ly )
				? selfMot
				: cbMotion.read( uint2( clamp( tileOrigin + int2( int( bestLx ), int( bestLy ) ), int2( 0 ),
											   maxCb ) ) );
		const float2 motionUv = float2( closestMot.xy );
		const float reactive = float( closestMot.z );
		const float estZ = max( min( max( dN, dS ), max( dW, dE ) ), min( min( dN, dS ), min( dW, dE ) ) );
		const float speedPx = length( motionUv * internalSize );
		const bool fastMoving = ( speedPx > 0.25f );

		const float3 spatialRgb = float3( reconstructDisoccludedEdgeDirectedHalf(
			cN, cS, cW, cE, cTL, cTR, cBL, cBR, dN, dS, dW, dE, dTL, dTR, dBL, dBR ) );

		float3 resolvedRgb = spatialRgb;
		if ( cb.historyValid != 0u && reactive <= 0.85f ) {
			const float2 currUv = ( float2( pU ) + 0.5f ) * invInternalSize;
			const float2 prevUv = currUv + motionUv;
			const bool outOfBounds = any( prevUv < float2( 0.0f ) ) || any( prevUv > float2( 1.0f ) );

			if ( !outOfBounds ) {
				const float2 at =
					clamp( prevUv * prevInternalSize, float2( 0.5f ), prevInternalSize - float2( 0.5f ) );
				const uint2 prevDepthPx = min( uint2( floor( at ) ), prevMaxPx );
				const float rawHistZ = prevHistoryDepth.read( prevDepthPx ).r;
				const bool departedOccluder = ( rawHistZ < 0.0f ) && ( speedPx < 0.20f );
				const float histZ = abs( rawHistZ );
				const float linCurr = reversedZToLinearCm( estZ, cb.nearPlaneCm, cb.farPlaneCm );
				const float linHist = reversedZToLinearCm( histZ, cb.nearPlaneCm, cb.farPlaneCm );
				const float relDepthDiff = abs( linCurr - linHist ) / max( max( linCurr, linHist ), 1.0f );
				const bool depthDisoccluded = ( relDepthDiff > cb.disocclusionDepthThresh );

				if ( !departedOccluder && !depthDisoccluded ) {
					const float3 histRgb =
						reconstructHistoryCatmullRom5Tap( prevHistoryColor, at, prevInternalSize, invHistSize );

					const float4 y1 = tgYCoCg[ly - 1u][lx];
					const float4 y2 = tgYCoCg[ly + 1u][lx];
					const float4 y3 = tgYCoCg[ly][wLx];
					const float4 y4 = tgYCoCg[ly][eLx];
					const float4 y5 = tgYCoCg[ly - 1u][lx - 1u];
					const float4 y6 = tgYCoCg[ly - 1u][lx + 1u];
					const float4 y7 = tgYCoCg[ly + 1u][lx - 1u];
					const float4 y8 = tgYCoCg[ly + 1u][lx + 1u];

					const float3 m1 = y1.xyz + y2.xyz + y3.xyz + y4.xyz + y5.xyz + y6.xyz + y7.xyz + y8.xyz;
					const float3 m2 = y1.xyz * y1.xyz + y2.xyz * y2.xyz + y3.xyz * y3.xyz + y4.xyz * y4.xyz +
									  y5.xyz * y5.xyz + y6.xyz * y6.xyz + y7.xyz * y7.xyz + y8.xyz * y8.xyz;
					const float3 minY =
						min( min( min( y1.xyz, y2.xyz ), min( y3.xyz, y4.xyz ) ),
							 min( min( y5.xyz, y6.xyz ), min( y7.xyz, y8.xyz ) ) );
					const float3 maxY =
						max( max( max( y1.xyz, y2.xyz ), max( y3.xyz, y4.xyz ) ),
							 max( max( y5.xyz, y6.xyz ), max( y7.xyz, y8.xyz ) ) );
					const float maxNeighKarisLuma =
						max( max( max( y1.w, y2.w ), max( y3.w, y4.w ) ),
							 max( max( y5.w, y6.w ), max( y7.w, y8.w ) ) );

					const float3 mu = m1 * 0.125f;
					const float3 sigma = sqrt( max( float3( 0.0f ), m2 * 0.125f - mu * mu ) );
					const float effGamma = max( 0.55f, cb.varianceGamma * ( 1.0f - 0.55f * reactive ) );
					const float3 aabbMin = max( minY, mu - effGamma * sigma );
					const float3 aabbMax = min( maxY, mu + effGamma * sigma );

					const float3 histYCoCg = rgbToYCoCgFloat( karisCompressFloat( histRgb ) );
					const float3 clampedYCoCg = clipToYCoCgAABBFloat( histYCoCg, aabbMin, aabbMax, mu );
					const float lumaDiv = abs( histYCoCg.x - clampedYCoCg.x ) /
										  max( max( abs( mu.x ), abs( histYCoCg.x ) ), 0.05f );
					const bool lumaDisoccluded = ( lumaDiv > 0.45f ) && ( speedPx > 0.05f || rawHistZ < 0.0f );

					if ( !lumaDisoccluded ) {
						float3 clampedKaris = yCoCgToRgbFloat( clampedYCoCg );
						const float clampedLuma = lumaRec709Float( clampedKaris );
						const float capLuma = min( maxNeighKarisLuma, 0.9995f );
						if ( clampedLuma > capLuma && clampedLuma > 1e-6f ) {
							clampedKaris *= ( capLuma / clampedLuma );
						}
						const float3 clampedHistRgb = karisDecompressFloat( clampedKaris );
						const bool staticNonReactive = ( speedPx < 0.01f && reactive < 0.05f );
						const float speedAtten = 1.0f / ( 1.0f + speedPx * cb.velocityRejectionScale );
						const float histW =
							staticNonReactive
								? cb.historyBlendMax
								: clamp( cb.historyBlendMax * speedAtten * ( 1.0f - 0.92f * reactive ), 0.0f,
										 cb.historyBlendMax );
						const float3 targetHist =
							staticNonReactive ? mix( clampedHistRgb, histRgb, 0.85f ) : clampedHistRgb;
						resolvedRgb = mix( spatialRgb, targetHist, histW );
					}
				}
			}
		}

		outResolvedColor.write( half4( half3( sanitizeHdrFloat( resolvedRgb ) ), 1.0h ), pU );
		outResolvedDepth.write( float4( fastMoving ? -estZ : estZ, 0.0f, 0.0f, 1.0f ), pU );
	}
}

// ============================================================================
// SECTION C: Decoupled Native-4K Post-Processing & UI Compositor
// Runs strictly AFTER TAA resolve & DRS spatial upscale at native 3840x2160.
// ============================================================================

inline float lanczos2( float x ) {
	const float ax = abs( x );
	if ( ax < 1e-5f ) {
		return 1.0f;
	}
	if ( ax >= 2.0f ) {
		return 0.0f;
	}
	const float piX = 3.14159265f * ax;
	return ( sin( piX ) * sin( 0.5f * piX ) ) / ( 0.5f * piX * piX );
}

// Edge-adaptive anti-ringing separable Lanczos-2 DRS upscale + RCAS sharpening.
inline half3 upscaleAndSharpenDRSHalf( texture2d<half> resolvedScene, uint2 displayPx,
									   constant CheckerboardUniforms& cb ) {
	const float2 displaySize = float2( float( cb.displayW ), float( cb.displayH ) );
	const float2 internalSize = float2( float( cb.internalW ), float( cb.internalH ) );
	const float2 invTexSize =
		1.0f / float2( float( resolvedScene.get_width() ), float( resolvedScene.get_height() ) );
	constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );

	const float2 uv = ( float2( displayPx ) + 0.5f ) / displaySize;
	const float2 srcPos = uv * internalSize - 0.5f;
	const float2 base = floor( srcPos );
	const float2 f = srcPos - base;
	const int2 baseI = int2( base );
	const int2 maxCoord = int2( int( cb.internalW ) - 1, int( cb.internalH ) - 1 );

	// Hoist separable Lanczos-2 weights outside the loop (4 or 8 trig evals instead of 24).
	const float wx[4] = { lanczos2( -1.0f - f.x ), lanczos2( 0.0f - f.x ), lanczos2( 1.0f - f.x ),
						  lanczos2( 2.0f - f.x ) };

	half3 sum = half3( 0.0h );
	half wSum = 0.0h;
	half3 min2x2 = half3( 65000.0h );
	half3 max2x2 = half3( -65000.0h );

	if ( cb.internalH == cb.displayH ) {
		// Horizontal-only Decima DRS fast path (f.y == 0 => exact 4-tap 1D Lanczos-2).
		const uint yCoord = min( displayPx.y, cb.internalH - 1u );
		for ( int dx = -1; dx <= 2; ++dx ) {
			const half w = half( wx[dx + 1] );
			const uint xCoord = uint( clamp( baseI.x + dx, 0, maxCoord.x ) );
			const half3 tap = resolvedScene.read( uint2( xCoord, yCoord ) ).rgb;
			if ( dx >= 0 && dx <= 1 ) {
				min2x2 = min( min2x2, tap );
				max2x2 = max( max2x2, tap );
			}
			sum += tap * w;
			wSum += w;
		}
	} else {
		// Isotropic DRS: hoisted separable 12-tap circular Lanczos-2 footprint.
		const float wy[4] = { lanczos2( -1.0f - f.y ), lanczos2( 0.0f - f.y ), lanczos2( 1.0f - f.y ),
							  lanczos2( 2.0f - f.y ) };
		for ( int dy = -1; dy <= 2; ++dy ) {
			const float wY = wy[dy + 1];
			const uint yCoord = uint( clamp( baseI.y + dy, 0, maxCoord.y ) );
			const bool yInner = ( dy >= 0 && dy <= 1 );
			for ( int dx = -1; dx <= 2; ++dx ) {
				if ( ( dx == -1 || dx == 2 ) && !yInner ) {
					continue;
				}
				const half w = half( wx[dx + 1] * wY );
				const uint xCoord = uint( clamp( baseI.x + dx, 0, maxCoord.x ) );
				const half3 tap = resolvedScene.read( uint2( xCoord, yCoord ) ).rgb;
				if ( yInner && dx >= 0 && dx <= 1 ) {
					min2x2 = min( min2x2, tap );
					max2x2 = max( max2x2, tap );
				}
				sum += tap * w;
				wSum += w;
			}
		}
	}

	half3 up = ( wSum > 1e-4h ) ? ( sum / wSum )
								: resolvedScene.sample( linearClamp, uv * internalSize * invTexSize ).rgb;
	up = clamp( up, min2x2, max2x2 );

	if ( cb.sharpness > 1e-4f ) {
		const half3 soft =
			resolvedScene
				.sample( linearClamp,
						 clamp( uv * internalSize, float2( 0.5f ), internalSize - 0.5f ) * invTexSize )
				.rgb;
		up = clamp( up + ( up - soft ) * half( cb.sharpness * 0.5f ), min2x2, max2x2 );
	}
	return max( half3( 0.0h ), up );
}

// Filmic ACES / AgX-inspired tone mapping curve in FP16 with overflow guard.
inline half3 acesToneMapHalf( half3 x ) {
	const half3 cx = min( max( x, half3( 0.0h ) ), half3( 100.0h ) );
	return saturate( ( cx * ( 2.51h * cx + 0.03h ) ) / ( cx * ( 2.43h * cx + 0.59h ) + 0.14h ) );
}

inline half3 linearToSrgbHalf( half3 c ) {
	const half3 lo = 12.92h * c;
	const half3 hi = 1.055h * pow( max( c, half3( 1e-4h ) ), half3( 0.4166667h ) ) - 0.055h;
	return select( lo, hi, c > half3( 0.0031308h ) );
}

// Signed distance to axis-aligned rounded rectangle in native 4K pixels.
inline float sdfRoundedBox( float2 p, float2 halfExtents, float radius ) {
	const float r = min( radius, min( halfExtents.x, halfExtents.y ) );
	const float2 q = abs( p ) - ( halfExtents - float2( r ) );
	return length( max( q, float2( 0.0f ) ) ) + min( max( q.x, q.y ), 0.0f ) - r;
}

kernel void compositeNative4K( uint2 gid [[thread_position_in_grid]],
							   uint2 tid [[thread_position_in_threadgroup]],
							   uint2 tgId [[threadgroup_position_in_grid]],
							   constant CheckerboardUniforms& cb [[buffer( 0 )]],
							   const device UiQuad* uiQuads [[buffer( 1 )]],
							   texture2d<half> resolvedScene [[texture( 0 )]],
							   texture2d<half> uiAtlas [[texture( 1 )]],
							   texture2d<half, access::write> outDisplay [[texture( 2 )]] ) {
	const bool is1To1 = ( cb.internalW == cb.displayW ) && ( cb.internalH == cb.displayH );
	const bool use1To1Rcas = is1To1 && ( cb.sharpness > 1e-4f );
	const bool inBounds = ( gid.x < cb.displayW ) && ( gid.y < cb.displayH );

	// Cache 18x18 threadgroup SRAM tile for 1:1 RCAS sharpening (~4x fewer global reads!).
	threadgroup half4 tgScene[18][18];
	if ( use1To1Rcas ) {
		const int2 tileOrigin = int2( tgId * 16u ) - int2( 1, 1 );
		const int2 maxP = int2( int( cb.internalW ) - 1, int( cb.internalH ) - 1 );
		const uint linTid = tid.y * 16u + tid.x;
		for ( uint idx = linTid; idx < 324u; idx += 256u ) {
			const uint ly = idx / 18u;
			const uint lx = idx - ly * 18u;
			const uint2 coord = uint2( clamp( tileOrigin + int2( int( lx ), int( ly ) ), int2( 0 ), maxP ) );
			tgScene[ly][lx] = resolvedScene.read( coord );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}

	// 1. Spatial DRS upscale or 1:1 SRAM RCAS sharpening.
	half3 sceneHdr;
	if ( is1To1 ) {
		if ( use1To1Rcas ) {
			const uint cx = tid.x + 1u;
			const uint cy = tid.y + 1u;
			const half3 c = tgScene[cy][cx].rgb;
			const half3 n = tgScene[cy - 1u][cx].rgb;
			const half3 s = tgScene[cy + 1u][cx].rgb;
			const half3 w = tgScene[cy][cx - 1u].rgb;
			const half3 e = tgScene[cy][cx + 1u].rgb;
			const half3 mn = min( c, min( min( n, s ), min( w, e ) ) );
			const half3 mx = max( c, max( max( n, s ), max( w, e ) ) );
			const half3 blur = 0.25h * ( n + s + w + e );
			const half3 sharp = c + ( c - blur ) * half( cb.sharpness * 0.65f );
			sceneHdr = clamp( sharp, mn, mx );
		} else {
			sceneHdr = resolvedScene.read( gid ).rgb;
		}
	} else {
		sceneHdr = upscaleAndSharpenDRSHalf( resolvedScene, gid, cb );
	}
	sceneHdr *= half( cb.exposure );

	// 2. FP16 Tone map + native-4K blue-noise film grain + sRGB encode.
	half3 ldr = acesToneMapHalf( sceneHdr );
	if ( cb.filmGrainStrength > 0.0f ) {
		const half grain = half( ( interleavedGradientNoise( float2( gid ), cb.frameIndex ) - 0.5f ) * 2.0f );
		const half lumaMask = 1.0h - 0.5h * lumaRec709Half( ldr );
		ldr = saturate( ldr + half3( grain * half( cb.filmGrainStrength ) * lumaMask ) );
	}
	half3 displayRgb = linearToSrgbHalf( ldr );

	// 3. Decoupled Native-4K UI Quad Compositing (strictly unaffected by DRS scale!).
	const uint quadCount = cb.uiQuadCount;
	if ( quadCount > 0u ) {
		constexpr sampler uiSampler( filter::linear, address::clamp_to_edge );
		const float2 pxCenter = float2( gid ) + 0.5f;

		for ( uint i = 0u; i < quadCount; ++i ) {
			const UiQuad q = uiQuads[i];
			const float2 minP = q.rectPx.xy;
			const float2 sizeP = q.rectPx.zw;
			const float2 maxP = minP + sizeP;

			// Fast bounding rejection (1-pixel AA margin).
			if ( pxCenter.x < minP.x - 1.0f || pxCenter.x > maxP.x + 1.0f || pxCenter.y < minP.y - 1.0f ||
				 pxCenter.y > maxP.y + 1.0f ) {
				continue;
			}

			const float2 centerP = minP + 0.5f * sizeP;
			const float2 localP = pxCenter - centerP;
			const float2 halfExt = 0.5f * sizeP;
			const int mode = int( q.params.z + 0.5f );
			const float opacity = saturate( q.params.w );

			if ( mode == 0 ) {
				// Crisp SDF rounded box + optional 1px/Npx border at native 4K resolution.
				const float d = sdfRoundedBox( localP, halfExt, q.params.x );
				const float fillCov = saturate( 0.5f - d );
				if ( fillCov > 0.0f ) {
					float3 uiColor = q.color.rgb;
					float uiAlpha = q.color.a * fillCov * opacity;
					if ( q.params.y > 0.0f ) {
						const float innerCov = saturate( 0.5f - ( d + q.params.y ) );
						const float borderFactor = saturate( fillCov - innerCov ) / max( fillCov, 1e-5f );
						uiColor = mix( q.color.rgb, q.borderColor.rgb, borderFactor );
						uiAlpha = mix( q.color.a, q.borderColor.a, borderFactor ) * fillCov * opacity;
					}
					displayRgb = mix( displayRgb, half3( uiColor ), half( saturate( uiAlpha ) ) );
				}
			} else if ( mode == 1 ) {
				// Native-4K pixel-exact crosshair / reticle SDF.
				const float armThick = max( 0.5f, q.params.y * 0.5f );
				const float gap = max( 2.0f, q.params.x );
				const float ax = abs( localP.x );
				const float ay = abs( localP.y );
				const bool inHorizArm = ( ay <= armThick ) && ( ax >= gap ) && ( ax <= halfExt.x );
				const bool inVertArm = ( ax <= armThick ) && ( ay >= gap ) && ( ay <= halfExt.y );
				const bool inCenterDot = ( ax <= armThick ) && ( ay <= armThick );
				if ( inHorizArm || inVertArm || inCenterDot ) {
					displayRgb = mix( displayRgb, half3( q.color.rgb ), half( saturate( q.color.a * opacity ) ) );
				}
			} else if ( mode == 2 ) {
				// Textured native-4K glyph / HUD icon quad.
				const float d = sdfRoundedBox( localP, halfExt, 0.0f );
				const float cov = saturate( 0.5f - d );
				if ( cov > 0.0f ) {
					const float2 localUv = saturate( ( pxCenter - minP ) / max( sizeP, float2( 1.0f ) ) );
					const float2 atlasUv = mix( q.uvRect.xy, q.uvRect.zw, localUv );
					const half4 texel = uiAtlas.sample( uiSampler, atlasUv );
					const half3 uiColor = texel.rgb * half3( q.color.rgb );
					const half uiAlpha = saturate( texel.a * half( q.color.a * cov * opacity ) );
					displayRgb = mix( displayRgb, uiColor, uiAlpha );
				}
			}
		}
	}

	outDisplay.write( half4( saturate( displayRgb ), 1.0h ), gid );
}

// ============================================================================
// SECTION D: Apple Silicon Metal 3 Mesh-Shader Hair Amplification &
// On-Chip TBDR Imageblock Tile-Resident 4-Layer K-Buffer Hair OIT
// Zero CPU draw loop, zero RAM strand expansion, zero off-chip 6xRGBA16F G-buffer!
// ============================================================================

constant uint kHairObjectGroupSize = 32u;
constant uint kHairMaxStrandsPerMeshlet = 8u;
constant uint kHairMaxKnotsPerStrand = 5u;
constant uint kHairMaxVertices = 80u;	// 8 strands * 5 knots * 2 ribbon edges
constant uint kHairMaxPrimitives = 64u; // 8 strands * 4 segments * 2 triangles

struct HairObjectPayload {
	uint visibleMeshlets[kHairObjectGroupSize];
	uint lodSteps[kHairObjectGroupSize];
	uint visibleCount;
};

struct HairMeshVertex {
	float4 position [[position]];
	float4 currClip;
	float4 prevClip;
	float3 tangent;
	float4 pigmentSigma; // rgb = melanin dye, a = longitudinal roughness sigma (negative = lash)
	float4 ribbonInfo;	 // x = cross-section [-1..1], y = radiusRatio, z = uptake, w = linearDepthCm
};

using HairRibbonMesh =
	metal::mesh<HairMeshVertex, void, kHairMaxVertices, kHairMaxPrimitives, topology::triangle>;

// GPU Object Stage: performs per-meshlet 6-plane frustum + projected-radius LOD
// culling directly on GPU using lock-free single-SIMD ballot + popcount (zero atomics/barriers!).
[[object]]
void hairStrandObject( uint tgId [[threadgroup_position_in_grid]], uint laneId [[thread_index_in_threadgroup]],
					   const device HairMeshletDesc* meshlets [[buffer( 0 )]],
					   constant TileHairUniforms& u [[buffer( 1 )]],
					   object_data HairObjectPayload& payload [[payload]], mesh_grid_properties mgp ) {
	const uint meshletIdx = tgId * kHairObjectGroupSize + laneId;
	bool visible = false;
	uint lodStep = 1u;

	if ( meshletIdx < u.meshletCount ) {
		const HairMeshletDesc desc = meshlets[meshletIdx];
		visible = ( desc.strandCount > 0u && desc.knotsPerStrand >= 2u );

		// 6-plane world-space frustum sphere test.
		for ( uint p = 0u; p < 6u && visible; ++p ) {
			const float signedDist = dot( u.frustumPlanes[p].xyz, desc.boundSphere.xyz ) + u.frustumPlanes[p].w;
			if ( signedDist < -desc.boundSphere.w ) {
				visible = false;
			}
		}

		// Screen-space projected radius LOD cull.
		if ( visible ) {
			const float distCm = max( 1.0f, length( desc.boundSphere.xyz - u.cameraPosFocal.xyz ) );
			const float projRadiusPx = ( desc.boundSphere.w * u.cameraPosFocal.w ) / distCm;
			if ( projRadiusPx < u.viewportFocus.w ) {
				visible = false;
			} else {
				lodStep = ( projRadiusPx < 14.0f ) ? 2u : 1u;
			}
		}
	}

	const uint ballot = uint( static_cast<simd_vote::vote_t>( simd_ballot( visible ) ) );
	const uint count = popcount( ballot );
	if ( visible ) {
		const uint lowerMask = ( 1u << laneId ) - 1u;
		const uint slot = popcount( ballot & lowerMask );
		payload.visibleMeshlets[slot] = meshletIdx;
		payload.lodSteps[slot] = lodStep;
	}

	if ( laneId == 0u ) {
		payload.visibleCount = count;
		mgp.set_threadgroups_per_grid( uint3( count, 1u, 1u ) );
	}
}

// GPU Mesh Stage: expands visible hair meshlets into view-facing tapered hair
// ribbons with sub-pixel coverage conservation (zero RAM vertex expansion).
[[mesh]]
void hairStrandMesh( object_data const HairObjectPayload& payload [[payload]],
					 uint payloadIdx [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
					 const device HairMeshletDesc* meshlets [[buffer( 0 )]],
					 const device HairStrandKnot* knots [[buffer( 1 )]],
					 constant TileHairUniforms& u [[buffer( 2 )]], HairRibbonMesh outMesh ) {
	if ( payloadIdx >= payload.visibleCount ) {
		if ( tid == 0u ) {
			outMesh.set_primitive_count( 0u );
		}
		return;
	}

	const uint mIdx = payload.visibleMeshlets[payloadIdx];
	const uint lodStep = payload.lodSteps[payloadIdx];
	const HairMeshletDesc desc = meshlets[mIdx];

	const uint strandCount = min( desc.strandCount, kHairMaxStrandsPerMeshlet );
	const uint rawKnots = min( desc.knotsPerStrand, kHairMaxKnotsPerStrand );
	const bool decimate = ( lodStep >= 2u ) && ( rawKnots >= 5u );
	const uint emitKnots = decimate ? 3u : rawKnots;
	const uint segsPerStrand = ( emitKnots >= 2u ) ? ( emitKnots - 1u ) : 0u;
	const uint vertsPerStrand = emitKnots * 2u;
	const uint totalVerts = strandCount * vertsPerStrand;
	const uint totalPrims = strandCount * segsPerStrand * 2u;

	if ( tid == 0u ) {
		outMesh.set_primitive_count( totalPrims );
	}

	const bool isLash = ( desc.flags & 1u ) != 0u;
	const float signedSigma = isLash ? -abs( desc.rootColor.a ) : abs( desc.rootColor.a );

	// Reconstruct previous-frame camera position directly from prevViewProj (exact pinhole
	// intersection of clip planes x=0, y=0, w=0) so prevEdge uses previous-frame view basis.
	float3 prevCamPos = u.cameraPosFocal.xyz;
	{
		const float4 r0 = float4( u.prevViewProj[0].x, u.prevViewProj[1].x, u.prevViewProj[2].x, u.prevViewProj[3].x );
		const float4 r1 = float4( u.prevViewProj[0].y, u.prevViewProj[1].y, u.prevViewProj[2].y, u.prevViewProj[3].y );
		const float4 r3 = float4( u.prevViewProj[0].w, u.prevViewProj[1].w, u.prevViewProj[2].w, u.prevViewProj[3].w );
		const float3 c0 = cross( r1.xyz, r3.xyz );
		const float3 c1 = cross( r3.xyz, r0.xyz );
		const float3 c2 = cross( r0.xyz, r1.xyz );
		const float det = dot( r0.xyz, c0 );
		if ( abs( det ) > 1e-8f ) {
			const float3 rhs = -float3( r0.w, r1.w, r3.w );
			const float3 solved = ( c0 * rhs.x + c1 * rhs.y + c2 * rhs.z ) / det;
			if ( all( isfinite( solved ) ) ) {
				prevCamPos = solved;
			}
		}
	}

	// Emit ribbon vertices in parallel across the 32-thread mesh threadgroup.
	for ( uint v = tid; v < totalVerts; v += 32u ) {
		const uint s = v / vertsPerStrand;
		const uint localV = v - s * vertsPerStrand;
		const uint kEmit = localV >> 1u;
		const uint sideIdx = localV & 1u;
		const float side = ( sideIdx == 0u ) ? -1.0f : 1.0f;

		const uint kSrc = decimate ? ( kEmit * 2u ) : kEmit;
		const uint strandBase = desc.firstKnot + s * desc.knotsPerStrand;
		const HairStrandKnot knot = knots[strandBase + kSrc];

		const float3 pos = knot.posWidth.xyz;
		const float3 prevPos = knot.prevPosArc.xyz;
		const float3 T = safeNormalize( knot.tangentUptake.xyz );
		const float3 V = safeNormalize( u.cameraPosFocal.xyz - pos );
		float3 sideAxis = cross( V, T );
		if ( dot( sideAxis, sideAxis ) < 1e-8f ) {
			sideAxis = float3( 1.0f, 0.0f, 0.0f );
		} else {
			sideAxis = safeNormalize( sideAxis );
		}

		// Derive previous-frame strand tangent from neighboring previous knot positions, aligned
		// with the authored tangent orientation, and previous-frame view vector from prevCamPos.
		float3 prevT = T;
		if ( desc.knotsPerStrand >= 2u ) {
			const uint kPrevIdx = ( kSrc > 0u ) ? ( kSrc - 1u ) : 0u;
			const uint kNextIdx = ( kSrc + 1u < desc.knotsPerStrand ) ? ( kSrc + 1u ) : ( desc.knotsPerStrand - 1u );
			const float3 prevDelta = knots[strandBase + kNextIdx].prevPosArc.xyz -
									 knots[strandBase + kPrevIdx].prevPosArc.xyz;
			if ( dot( prevDelta, prevDelta ) > 1e-8f ) {
				prevT = safeNormalize( prevDelta );
				const float3 currDelta = knots[strandBase + kNextIdx].posWidth.xyz -
										 knots[strandBase + kPrevIdx].posWidth.xyz;
				if ( dot( currDelta, T ) < 0.0f ) {
					prevT = -prevT;
				}
			}
		}
		const float3 prevV = safeNormalize( prevCamPos - prevPos );
		float3 prevSideAxis = cross( prevV, prevT );
		if ( dot( prevSideAxis, prevSideAxis ) < 1e-8f ) {
			prevSideAxis = sideAxis;
		} else {
			prevSideAxis = safeNormalize( prevSideAxis );
		}

		const float4 centerClip = u.viewProj * float4( pos, 1.0f );
		const float depthCm = max( u.nearPlaneCm, centerClip.w );
		const float minHalfWidthCm = 0.68f * depthCm / max( u.cameraPosFocal.w, 1.0f );
		const float physRadius = max( knot.posWidth.w, 1e-4f );
		const float effHalfWidth = max( physRadius, minHalfWidthCm );
		const float radiusRatio = saturate( physRadius / effHalfWidth );

		const float4 prevCenterClip = u.prevViewProj * float4( prevPos, 1.0f );
		const float prevDepthCm = max( u.nearPlaneCm, prevCenterClip.w );
		const float prevMinHalfWidthCm = 0.68f * prevDepthCm / max( u.cameraPosFocal.w, 1.0f );
		const float prevEffHalfWidth = max( physRadius, prevMinHalfWidthCm );

		const float3 worldEdge = pos + side * effHalfWidth * sideAxis;
		const float3 prevEdge = prevPos + side * prevEffHalfWidth * prevSideAxis;

		HairMeshVertex vtx;
		vtx.position = u.viewProj * float4( worldEdge, 1.0f );
		vtx.currClip = vtx.position;
		vtx.prevClip = u.prevViewProj * float4( prevEdge, 1.0f );
		vtx.tangent = T;
		vtx.pigmentSigma = float4( desc.rootColor.rgb * knot.tangentUptake.w, signedSigma );
		vtx.ribbonInfo = float4( side, radiusRatio, knot.tangentUptake.w, depthCm );
		outMesh.set_vertex( v, vtx );
	}

	// Emit triangle strip indices (2 triangles per ribbon segment).
	const uint totalQuads = strandCount * segsPerStrand;
	for ( uint q = tid; q < totalQuads; q += 32u ) {
		const uint s = q / segsPerStrand;
		const uint seg = q - s * segsPerStrand;
		const uint v0 = s * vertsPerStrand + seg * 2u;
		const uint v1 = v0 + 1u;
		const uint v2 = v0 + 2u;
		const uint v3 = v0 + 3u;

		const uint baseIdx = q * 6u;
		outMesh.set_index( baseIdx + 0u, uchar( v0 ) );
		outMesh.set_index( baseIdx + 1u, uchar( v1 ) );
		outMesh.set_index( baseIdx + 2u, uchar( v2 ) );
		outMesh.set_index( baseIdx + 3u, uchar( v2 ) );
		outMesh.set_index( baseIdx + 4u, uchar( v1 ) );
		outMesh.set_index( baseIdx + 5u, uchar( v3 ) );
	}
}

// Explicit 64-byte On-Chip TBDR Imageblock K-Buffer Hair OIT Structure:
// 16x16 tile * 64 bytes/pixel = 16 KiB <= Apple Silicon 32 KiB on-chip SRAM!
// Stores 4 front-to-back depth-sorted hair layers + overflow optical tail.
struct HairTileData {
	rgba8unorm<half4> layerPigment0 [[raster_order_group( 0 )]]; // rgb = pigment, a = alpha
	rgba8unorm<half4> layerPigment1 [[raster_order_group( 0 )]];
	rgba8unorm<half4> layerPigment2 [[raster_order_group( 0 )]];
	rgba8unorm<half4> layerPigment3 [[raster_order_group( 0 )]];
	rgba8snorm<half4> layerTangent0 [[raster_order_group( 0 )]]; // xyz = unit tangent, w = 2*sigma (signed)
	rgba8snorm<half4> layerTangent1 [[raster_order_group( 0 )]];
	rgba8snorm<half4> layerTangent2 [[raster_order_group( 0 )]];
	rgba8snorm<half4> layerTangent3 [[raster_order_group( 0 )]];
	half4 layerDepthCm [[raster_order_group( 0 )]];		  // 4 sorted linear depths in cm (65000 = empty)
	half4 tailOpticalPigment [[raster_order_group( 0 )]]; // rgb = overflow weighted pigment, a = tail tau
	half4 tailTangentWeight [[raster_order_group( 0 )]];  // xyz = overflow tangent, w = overflow weight
	half4 motionCount [[raster_order_group( 0 )]]; // xy = weighted UV motion, z = total tau, w = motion weight
};

struct HairTileStore {
	HairTileData tile [[imageblock_data]];
};

// Lean TBDR on-chip imageblock K-buffer clear: only clears depth & optical count (16 B
// instead of 64 B); hairTileFragment zero-initializes layers & tail on first hit (mot.z == 0).
kernel void hairTileClearKernel( imageblock<HairTileData, imageblock_layout_explicit> imgBlk,
								 ushort2 tid [[thread_position_in_threadgroup]] ) {
	if ( tid.x >= imgBlk.get_width() || tid.y >= imgBlk.get_height() ) {
		return;
	}
	threadgroup_imageblock HairTileData* cell = imgBlk.data( tid );
	cell->layerDepthCm = half4( 65000.0h );
	cell->motionCount = half4( 0.0h );
}

// Raster-Order-Grouped On-Chip K-Buffer Hair Insertion Fragment Shader:
// Discards zero-alpha fringes BEFORE touching tileIn (avoiding ROG stall), and
// initializes K-buffer layers lazily on first hit (motionCount.z == 0).
fragment HairTileStore hairTileFragment( HairMeshVertex in [[stage_in]],
										 HairTileData tileIn [[imageblock_data]],
										 constant TileHairUniforms& u [[buffer( 0 )]] ) {
	const float edge = abs( in.ribbonInfo.x );
	const float radiusRatio = saturate( in.ribbonInfo.y );
	const float profile = 1.0f - smoothstep( 0.58f, 1.0f, edge );
	const float fine = 1.32f * ( 1.0f - smoothstep( 0.15f, 1.0f, edge ) );
	const float resolved = radiusRatio * mix( fine, profile, smoothstep( 0.3f, 0.7f, radiusRatio ) );
	const float alpha = clamp( resolved * saturate( in.ribbonInfo.z ), 0.0f, 0.985f );

	// Pre-ROG discard: never enter raster_order_group(0) or read/write imageblock for transparent fringes!
	if ( alpha < 1e-3f ) {
		discard_fragment();
	}

	const float depthCm = clamp( in.ribbonInfo.w, u.nearPlaneCm, 64000.0f );
	const float tau = -log( max( 1.0f - alpha, 0.001f ) );
	const float3 T = safeNormalize( in.tangent );
	const float packedSigma = clamp( in.pigmentSigma.a * 2.0f, -1.0f, 1.0f );

	// Compute jitter-free per-strand UV motion & front bias BEFORE entering ROG(0).
	// Exclude strands whose previous-frame clip position was behind the camera (prevClip.w <= 1e-5)
	// so perspective inversion never mirrors hair motion vectors.
	const bool prevValid = ( in.prevClip.w > 1e-5f ) && ( in.currClip.w > 1e-5f );
	float2 vel = float2( 0.0f );
	float motionWeight = 0.0f;
	if ( prevValid ) {
		const float invCurrW = 1.0f / in.currClip.w;
		const float invPrevW = 1.0f / in.prevClip.w;
		const float2 currUv =
			float2( 0.5f + 0.5f * in.currClip.x * invCurrW, 0.5f - 0.5f * in.currClip.y * invCurrW );
		const float2 prevUv =
			float2( 0.5f + 0.5f * in.prevClip.x * invPrevW, 0.5f - 0.5f * in.prevClip.y * invPrevW );
		vel = clamp( prevUv - currUv, float2( -1.0f ), float2( 1.0f ) );
		motionWeight =
			alpha * max( 0.01f, exp( -0.08f * max( 0.0f, depthCm - u.viewportFocus.z + 8.0f ) ) );
	}

	half4 insPigment = half4( half3( saturate( in.pigmentSigma.rgb ) ), half( alpha ) );
	half4 insTangent = half4( half3( T ), half( packedSigma ) );

	// First hair hit on this pixel: initialize all K-buffer layers directly (skips reads + 4-layer sort!).
	HairTileStore out;
	if ( tileIn.motionCount.z <= 0.0h ) {
		out.tile.layerPigment0 = insPigment;
		out.tile.layerPigment1 = half4( 0.0h );
		out.tile.layerPigment2 = half4( 0.0h );
		out.tile.layerPigment3 = half4( 0.0h );
		out.tile.layerTangent0 = insTangent;
		out.tile.layerTangent1 = half4( 0.0h );
		out.tile.layerTangent2 = half4( 0.0h );
		out.tile.layerTangent3 = half4( 0.0h );
		out.tile.layerDepthCm = half4( half( depthCm ), 65000.0h, 65000.0h, 65000.0h );
		out.tile.tailOpticalPigment = half4( 0.0h );
		out.tile.tailTangentWeight = half4( 0.0h );
		out.tile.motionCount =
			half4( half2( vel * motionWeight ), half( min( tau, 32.0f ) ), half( motionWeight ) );
		return out;
	}

	// Unpack current 4-layer K-buffer into registers.
	half4 lp[4] = { half4( tileIn.layerPigment0 ), half4( tileIn.layerPigment1 ), half4( tileIn.layerPigment2 ),
					half4( tileIn.layerPigment3 ) };
	half4 lt[4] = { half4( tileIn.layerTangent0 ), half4( tileIn.layerTangent1 ), half4( tileIn.layerTangent2 ),
					half4( tileIn.layerTangent3 ) };
	float ld[4] = { float( tileIn.layerDepthCm.x ), float( tileIn.layerDepthCm.y ),
					float( tileIn.layerDepthCm.z ), float( tileIn.layerDepthCm.w ) };
	float insDepth = depthCm;

	// Insertion sort front-to-back across the 4 on-chip K-buffer slots.
	for ( int i = 0; i < 4; ++i ) {
		if ( insDepth < ld[i] ) {
			const half4 tmpP = lp[i];
			const half4 tmpT = lt[i];
			const float tmpD = ld[i];
			lp[i] = insPigment;
			lt[i] = insTangent;
			ld[i] = insDepth;
			insPigment = tmpP;
			insTangent = tmpT;
			insDepth = tmpD;
		}
	}

	// Fold any evicted 5th+ deepest fragment into the optical overflow tail.
	float4 tailPig = float4( tileIn.tailOpticalPigment );
	float4 tailTan = float4( tileIn.tailTangentWeight );
	if ( insDepth < 64500.0f && float( insPigment.a ) > 1e-3f ) {
		const float evAlpha = float( insPigment.a );
		const float evTau = -log( max( 1.0f - evAlpha, 0.001f ) );
		tailPig.rgb += float3( insPigment.rgb ) * evAlpha;
		tailPig.a += evTau;
		tailTan.xyz += float3( insTangent.xyz ) * evAlpha;
		tailTan.w += evAlpha;
	}

	// Accumulate front-biased weighted motion (excluding behind-camera strands) & total optical depth.
	float4 mot = float4( tileIn.motionCount );
	mot.xy += vel * motionWeight;
	mot.z = min( mot.z + tau, 32.0f );
	mot.w += motionWeight;

	out.tile.layerPigment0 = lp[0];
	out.tile.layerPigment1 = lp[1];
	out.tile.layerPigment2 = lp[2];
	out.tile.layerPigment3 = lp[3];
	out.tile.layerTangent0 = lt[0];
	out.tile.layerTangent1 = lt[1];
	out.tile.layerTangent2 = lt[2];
	out.tile.layerTangent3 = lt[3];
	out.tile.layerDepthCm = half4( half( ld[0] ), half( ld[1] ), half( ld[2] ), half( ld[3] ) );
	out.tile.tailOpticalPigment = half4( tailPig );
	out.tile.tailTangentWeight = half4( tailTan );
	out.tile.motionCount = half4( mot );
	return out;
}

// 4-Tap Pre-Filtered 3D Transmittance Mip Query along Light Direction L:
// Replaces the brutal 76-152 tap 3D crown volume raymarch with 4 progressively
// coarser hardware trilinear mip fetches (10x-15x faster hair self-shadowing!).
inline half hairTransmittance4TapMip( texture3d<half> transmittanceVol, float3 worldPos, float3 L,
									  half sinThetaL, constant TileHairUniforms& u ) {
	constexpr sampler volSampler( filter::linear, mip_filter::linear, address::clamp_to_zero );
	const float3 baseUvw = ( worldPos - u.volumeOriginInvExtent.xyz ) * u.volumeOriginInvExtent.w;
	const float3 stepUvw = L * u.volumeOriginInvExtent.w;

	const half d0 = max( 0.0h, transmittanceVol.sample( volSampler, baseUvw + stepUvw * 0.75f, level( 0.0f ) ).r );
	const half d1 = max( 0.0h, transmittanceVol.sample( volSampler, baseUvw + stepUvw * 2.25f, level( 1.0f ) ).r );
	const half d2 = max( 0.0h, transmittanceVol.sample( volSampler, baseUvw + stepUvw * 5.50f, level( 2.0f ) ).r );
	const half d3 = max( 0.0h, transmittanceVol.sample( volSampler, baseUvw + stepUvw * 12.0f, level( 3.0f ) ).r );

	const half integratedTau = 0.75h * d0 + 1.50h * d1 + 3.25h * d2 + 6.50h * d3;
	return exp( -integratedTau * half( u.transmittanceScale ) * ( 0.5h * sinThetaL + 0.25h ) );
}

inline half3 safeNormalizeHalf( half3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-4h ) );
}

// Physically-based cylindrical Marschner fibre scattering in native FP16 (primary cuticle R glint
// with 2-degree tilt, internal melanin TRT return, forward TT transmission).
inline half3 evaluateHairMarschner( half3 dye, half3 T, half3 V, half3 L, half rawSigma, half transmittance ) {
	const half3 dyeRoot = sqrt( max( dye, half3( 0.0h ) ) );
	const half3 base = mix( dye, dyeRoot * half3( 0.16h, 0.13h, 0.105h ), 0.44h );

	const half tv = dot( T, V );
	const half lt = dot( T, L );
	const half lv = dot( L, V );
	const half cv = sqrt( saturate( 1.0h - tv * tv ) );
	const half cl = sqrt( saturate( 1.0h - lt * lt ) );

	const half sigma = clamp( abs( rawSigma ), 0.106h, 0.32h );
	const half invSigma = 1.0h / sigma;
	const half projected = cv * cl;
	const half th = ( lt + tv ) * rsqrt( max( 1e-4h, 2.0h * ( 1.0h + lt * tv + projected ) ) );
	const half cosPhi = clamp( ( lv - lt * tv ) / max( 0.02h, projected ), -1.0h, 1.0h );

	// Primary cuticle reflection (R) shifted by 2 deg cuticle tilt, plus TRT & TT.
	const half rShift = ( th - 0.0349h ) * invSigma;
	const half trtShift = ( th + 0.0698h ) * ( 0.5h * invSigma );
	const half rLobe = exp( -0.5h * rShift * rShift );
	const half trtLobe = exp( -0.5h * trtShift * trtShift );

	const half f0 = 0.046h;
	const half glint = f0 * ( 0.158h * invSigma ) * ( 1.0h + cosPhi ) * rLobe;
	const half3 internalReturn = base * ( 0.39h + 0.31h * trtLobe * ( 1.0h + 0.35h * cosPhi ) );
	const half back = 0.5h * ( 1.0h - cosPhi );
	const half3 forwardTT = dyeRoot * ( 0.36h * back * back * trtLobe );

	const half3 directScatter = cl * ( internalReturn + half3( glint ) + forwardTT );
	const half3 multiScatter = base * dyeRoot;
	return mix( multiScatter, directScatter, transmittance );
}

// On-Chip TBDR Tile Lighting Kernel with 4 KiB Dirty-Tile Bitmask:
// ~97% empty non-hair tiles skip ALL global texture writes (132.8 MB -> ~4 MB!).
kernel void hairTileLightingKernel( imageblock<HairTileData, imageblock_layout_explicit> imgBlk,
									ushort2 tid [[thread_position_in_threadgroup]],
									ushort2 gid [[thread_position_in_grid]],
									threadgroup atomic_uint* tgState [[threadgroup( 0 )]],
									constant TileHairUniforms& u [[buffer( 0 )]],
									device atomic_uint* activeTileMask [[buffer( 1 )]],
									texture3d<half> transmittanceVol [[texture( 0 )]],
									texture2d<half, access::write> outHairLit [[texture( 1 )]],
									texture2d<half, access::write> outHairMotion [[texture( 2 )]] ) {
	const bool inBounds = ( gid.x < outHairLit.get_width() ) && ( gid.y < outHairLit.get_height() ) &&
						  ( tid.x < imgBlk.get_width() ) && ( tid.y < imgBlk.get_height() );

	const uint tilesX = ( outHairLit.get_width() + 15u ) >> 4u;
	const uint tileIdx = ( uint( gid.y ) >> 4u ) * tilesX + ( uint( gid.x ) >> 4u );
	const uint wordIdx = tileIdx >> 5u;
	const uint bitMask = 1u << ( tileIdx & 31u );

	if ( tid.x == 0u && tid.y == 0u ) {
		atomic_store_explicit( &tgState[0], 0u, memory_order_relaxed );
		const uint prev = atomic_load_explicit( &activeTileMask[wordIdx], memory_order_relaxed ) & bitMask;
		atomic_store_explicit( &tgState[1], prev, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	half4 mot = half4( 0.0h );
	float totalTau = 0.0f;
	if ( inBounds ) {
		mot = imgBlk.data( tid )->motionCount;
		totalTau = float( mot.z );
	}

	const bool pixelHasHair = inBounds && ( totalTau > 1e-5f );
	const bool anyHairInSimd = simd_any( pixelHasHair );
	if ( anyHairInSimd && simd_is_first() ) {
		atomic_fetch_or_explicit( &tgState[0], 1u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool tileHasHair = ( atomic_load_explicit( &tgState[0], memory_order_relaxed ) != 0u );
	const bool prevActive = ( atomic_load_explicit( &tgState[1], memory_order_relaxed ) != 0u );

	if ( !tileHasHair ) {
		// Empty tile already cleared on a prior frame: ZERO global writes!
		if ( !prevActive ) {
			return;
		}
		// Previously active tile is now empty: clear its pixels once and clear dirty bit.
		if ( inBounds ) {
			outHairLit.write( half4( 0.0h ), gid );
			outHairMotion.write( half4( 0.0h ), gid );
		}
		if ( tid.x == 0u && tid.y == 0u ) {
			atomic_fetch_and_explicit( &activeTileMask[wordIdx], ~bitMask, memory_order_relaxed );
		}
		return;
	}

	if ( tid.x == 0u && tid.y == 0u && !prevActive ) {
		atomic_fetch_or_explicit( &activeTileMask[wordIdx], bitMask, memory_order_relaxed );
	}
	if ( !inBounds ) {
		return;
	}

	// Non-hair pixel inside a partially populated hair tile: clear cleanly to zero.
	if ( totalTau <= 1e-5f ) {
		outHairLit.write( half4( 0.0h ), gid );
		outHairMotion.write( half4( 0.0h ), gid );
		return;
	}

	const threadgroup_imageblock HairTileData* cell = imgBlk.data( tid );
	const half4 lp[4] = { half4( cell->layerPigment0 ), half4( cell->layerPigment1 ),
						  half4( cell->layerPigment2 ), half4( cell->layerPigment3 ) };
	const half4 lt[4] = { half4( cell->layerTangent0 ), half4( cell->layerTangent1 ),
						  half4( cell->layerTangent2 ), half4( cell->layerTangent3 ) };
	const half4 ld = cell->layerDepthCm;
	const float depths[4] = { float( ld.x ), float( ld.y ), float( ld.z ), float( ld.w ) };
	const half4 tailPig = cell->tailOpticalPigment;
	const half4 tailTan = cell->tailTangentWeight;

	// Reconstruct pixel view ray from invViewProj in FP32 for world-space precision.
	const float2 ndc = ( ( float2( gid ) + 0.5f ) / max( u.viewportFocus.xy, float2( 1.0f ) ) * 2.0f - 1.0f ) *
					   float2( 1.0f, -1.0f );
	const float4 farWorld = u.invViewProj * float4( ndc, 0.0f, 1.0f );
	const float3 rayDir =
		safeNormalize( farWorld.xyz / max( abs( farWorld.w ), 1e-6f ) - u.cameraPosFocal.xyz );
	const float3 Lf = safeNormalize( u.lightDirIntensity.xyz );
	const half3 V = half3( -rayDir );
	const half3 L = half3( Lf );
	const half3 keyColor = half3( u.lightColorAmbient.rgb * u.lightDirIntensity.w );
	const half3 skyAmb = half3( u.skyAmbientColor.rgb * u.lightColorAmbient.w );

	// Compute shared 4-tap pre-filtered transmittance at the front-most layer position.
	const float frontDepth = ( depths[0] < 64500.0f ) ? depths[0] : u.viewportFocus.z;
	const float3 frontPos = u.cameraPosFocal.xyz + rayDir * frontDepth;
	const half3 frontT = safeNormalizeHalf( lt[0].xyz );
	const half ltFront = dot( frontT, L );
	const half sinThetaL = sqrt( saturate( 1.0h - ltFront * ltFront ) );
	const half baseTrans = hairTransmittance4TapMip( transmittanceVol, frontPos, Lf, sinThetaL, u );

	// Front-to-back exact K-buffer compositing across all 4 depth-sorted layers in FP16.
	half3 accumRgb = half3( 0.0h );
	half remainingT = 1.0h;
	half layerTrans = baseTrans;
	constexpr half kLayerDecay = 0.83527h; // exp(-0.18)

	for ( int k = 0; k < 4; ++k ) {
		if ( depths[k] >= 64500.0f ) {
			break;
		}
		const half alphaK = saturate( lp[k].a );
		if ( alphaK > 1e-4h ) {
			const half3 dyeK = lp[k].rgb;
			const half3 tanK = safeNormalizeHalf( lt[k].xyz );
			const half sigmaK = lt[k].w * 0.5h;
			const half3 scatter = evaluateHairMarschner( dyeK, tanK, V, L, sigmaK, layerTrans );
			const half3 litK = dyeK * skyAmb * ( 0.65h + 0.35h * layerTrans ) + keyColor * scatter;
			accumRgb += remainingT * alphaK * litK;
			remainingT *= ( 1.0h - alphaK );
		}
		layerTrans *= kLayerDecay;
	}

	// Composite overflow tail if >4 strands overlapped this pixel.
	const half tailTau = tailPig.a;
	if ( tailTau > 1e-4h && tailTan.w > 1e-4h ) {
		const half tailAlpha = 1.0h - exp( -tailTau );
		const half invTailW = 1.0h / tailTan.w;
		const half3 tailDye = tailPig.rgb * invTailW;
		const half3 tailT = safeNormalizeHalf( tailTan.xyz * invTailW );
		const half tailTrans = baseTrans * 0.45h;
		const half3 scatter = evaluateHairMarschner( tailDye, tailT, V, L, 0.22h, tailTrans );
		const half3 litTail = tailDye * skyAmb * 0.65h + keyColor * scatter;
		accumRgb += remainingT * tailAlpha * litTail;
		remainingT *= ( 1.0h - tailAlpha );
	}

	const half coverage = saturate( 1.0h - remainingT );
	const float2 resolvedMotion =
		( float( mot.w ) > 1e-5f ) ? ( float2( mot.xy ) / float( mot.w ) ) : float2( 0.0f );

	outHairLit.write( half4( accumRgb * half( u.skyAmbientColor.w ), coverage ), gid );
	// outHairMotion is RG16Float (4 B/px sub-pixel UV motion in .rg; .ba are ignored by 2-channel write).
	outHairMotion.write( half4( half2( resolvedMotion ), half( totalTau ), half( frontDepth * 0.5f ) ), gid );
}

// ============================================================================
// Frame-Graph Texture-Bound Checkerboard TAA Resolve + RCAS Sharpening Pass
// Consumes live EngineFrameRenderer HDR + Depth + Motion + History directly,
// runs rotated checkerboard temporal variance clipping + RCAS edge-aware sharpen,
// and writes directly into hTaaOutput + next ping-pong history (zero CPU copy!).
// ============================================================================
kernel void checkerboardFrameResolveToTarget( constant CheckerboardUniforms& cb [[buffer( 0 )]],
											  texture2d<float, access::read> srcTex [[texture( 0 )]],
											  texture2d<float, access::read> depthTex [[texture( 1 )]],
											  texture2d<float, access::read> motionTex [[texture( 2 )]],
											  texture2d<float, access::read> prevHistoryTex [[texture( 3 )]],
											  texture2d<float, access::read> prevDepthTex [[texture( 4 )]],
											  texture2d<float, access::write> outTaaTex [[texture( 5 )]],
											  texture2d<float, access::write> nextHistoryTex [[texture( 6 )]],
											  texture2d<float, access::write> nextPrevDepthTex [[texture( 7 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	const uint tw = outTaaTex.get_width();
	const uint th = outTaaTex.get_height();
	if ( gid.x >= tw || gid.y >= th ) {
		return;
	}
	const int2 maxSrc = int2( int( max( srcTex.get_width(), 1u ) ) - 1, int( max( srcTex.get_height(), 1u ) ) - 1 );
	const uint2 cPx = uint2( clamp( int2( gid ), int2( 0 ), maxSrc ) );
	const float3 currRgb = sanitizeHdrFloat( srcTex.read( cPx ).xyz );
	const uint2 dMax = uint2( max( depthTex.get_width(), 1u ) - 1u, max( depthTex.get_height(), 1u ) - 1u );
	const float currDepth = depthTex.read( min( gid, dMax ) ).x;

	// 3x3 Karis-compressed YCoCg neighborhood moments for chromaticity-preserving history clipping.
	float3 m1 = float3( 0.0f );
	float3 m2 = float3( 0.0f );
	float3 cN = currRgb, cS = currRgb, cW = currRgb, cE = currRgb;
	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const uint2 nPx = uint2( clamp( int2( gid ) + int2( dx, dy ), int2( 0 ), maxSrc ) );
			const float3 tap = sanitizeHdrFloat( srcTex.read( nPx ).xyz );
			if ( dx == 0 && dy == -1 ) cN = tap;
			if ( dx == 0 && dy == 1 ) cS = tap;
			if ( dx == -1 && dy == 0 ) cW = tap;
			if ( dx == 1 && dy == 0 ) cE = tap;
			const float3 ycc = rgbToYCoCgFloat( karisCompressFloat( tap ) );
			m1 += ycc;
			m2 += ycc * ycc;
		}
	}
	const float3 mean = m1 * ( 1.0f / 9.0f );
	const float3 sigma = sqrt( max( m2 * ( 1.0f / 9.0f ) - mean * mean, float3( 0.0f ) ) );
	const float gamma = max( cb.varianceGamma, 1.0f );
	const float3 boxMin = mean - sigma * gamma;
	const float3 boxMax = mean + sigma * gamma;

	// Rotated checkerboard parity weight: even/odd lattice alternates temporal confidence per frame.
	const bool parityMatch = ( ( ( gid.x + gid.y ) & 1u ) == ( cb.frameParity & 1u ) );
	float3 resolved = currRgb;

	const bool histValid = ( cb.historyValid != 0u ) && ( prevHistoryTex.get_width() == tw ) &&
						   ( prevHistoryTex.get_height() == th ) && ( prevDepthTex.get_width() == tw ) &&
						   ( prevDepthTex.get_height() == th );
	if ( histValid ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( tw ), float( th ) );
		const uint2 mMax = uint2( max( motionTex.get_width(), 1u ) - 1u, max( motionTex.get_height(), 1u ) - 1u );
		const float2 motion = motionTex.read( min( gid, mMax ) ).xy;
		const float2 prevUv = uv - motion;
		if ( prevUv.x >= 0.0f && prevUv.x <= 1.0f && prevUv.y >= 0.0f && prevUv.y <= 1.0f ) {
			const uint2 pPx = min( uint2( prevUv * float2( float( tw ), float( th ) ) ), uint2( tw - 1u, th - 1u ) );
			const float3 histRgb = sanitizeHdrFloat( prevHistoryTex.read( pPx ).xyz );
			const float prevDepth = prevDepthTex.read( pPx ).x;
			const float depthDiff = abs( currDepth - prevDepth );
			const float depthThresh = max( cb.disocclusionDepthThresh * max( currDepth, prevDepth ), 0.004f );
			if ( depthDiff <= depthThresh ) {
				const float3 histYcc = rgbToYCoCgFloat( karisCompressFloat( histRgb ) );
				const float3 clipped = karisDecompressFloat( yCoCgToRgbFloat(
					clipToYCoCgAABBFloat( histYcc, boxMin, boxMax, mean ) ) );
				const float speedPx = length( motion * float2( float( tw ), float( th ) ) );
				const float minBlend = clamp( cb.historyBlendMin, 0.04f, 0.45f );
				const float maxBlend = clamp( max( cb.historyBlendMax, minBlend ), minBlend, 0.65f );
				const float baseAlpha = parityMatch ? minBlend : mix( minBlend, maxBlend, 0.35f );
				const float alpha = clamp( baseAlpha + speedPx * 0.06f, minBlend, maxBlend );
				resolved = mix( clipped, currRgb, alpha );
			}
		}
	}

	// Contrast-adaptive RCAS sharpening (honors configured sharpness).
	const float sharp = clamp( cb.sharpness, 0.0f, 1.0f );
	if ( sharp > 1e-4f ) {
		const float3 avgCross = ( cN + cS + cW + cE ) * 0.25f;
		const float3 hiPass = resolved - avgCross;
		const float3 minN = min( resolved, min( min( cN, cS ), min( cW, cE ) ) );
		const float3 maxN = max( resolved, max( max( cN, cS ), max( cW, cE ) ) );
		resolved = clamp( resolved + hiPass * ( 0.35f * sharp ), minN * 0.85f, maxN * 1.15f );
	}

	resolved = sanitizeHdrFloat( resolved );
	outTaaTex.write( float4( resolved, 1.0f ), gid );
	if ( gid.x < nextHistoryTex.get_width() && gid.y < nextHistoryTex.get_height() ) {
		nextHistoryTex.write( float4( resolved, 1.0f ), gid );
	}
	if ( gid.x < nextPrevDepthTex.get_width() && gid.y < nextPrevDepthTex.get_height() ) {
		nextPrevDepthTex.write( float4( currDepth, 0.0f, 0.0f, 1.0f ), gid );
	}
}
