// Metal 3.1 compute shaders for OrraMetal Render Modes:
//   1. NPR / Stylized Suite (Cel, Hair-Band, Rim, Sobel/Roberts Ink, TAM Hatch, Kuwahara, Halftone)
//   2. 2D Rendering Pipeline (Sprites, 9-Slice, Z-Sort, Ortho/Iso/Hex Tilemaps, 2D Lighting & Shadows)
//   3. 3D Gaussian Splatting (48 B splat, EWA Jacobian 2D covariance, bitonic-sorted tiled compositing)
//   4. Non-Euclidean Portals (Lengyel Metal [0,1] oblique frustum clipping & stencil projection)
//   5. Stereo XR / VisionOS Foveated Rendering (gaze-tracked 1x1/2x2/4x4 variable-rate tile shading)
//   6. Multi-Sensor Imaging (Planck 8-14 um LWIR, Gen-3 NVG P43/P45, Active Sonar, LIDAR, Beer-Lambert X-Ray)

#ifndef ORRA_RENDER_MODES_STYLIZED_2D_PORTAL_XR_SENSOR_H
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.h"
#endif

using namespace metal;
using namespace engine::render::modes;

namespace mode_detail {

inline float luminanceRec709( float3 rgb ) {
	return dot( rgb, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline float3 sanitizeFinite3( float3 v ) {
	return float3( isfinite( v.x ) ? v.x : 0.0f, isfinite( v.y ) ? v.y : 0.0f, isfinite( v.z ) ? v.z : 0.0f );
}

inline float sanitizeFinite1( float v ) {
	return isfinite( v ) ? v : 0.0f;
}

inline float3 safeNormalize( float3 v, float3 fallback ) {
	const float len2 = dot( v, v );
	if ( len2 > 1e-12f && isfinite( len2 ) ) {
		return v * rsqrt( len2 );
	}
	return fallback;
}

inline float2 hash2DUniform( uint2 p, uint seed ) {
	uint h0 = p.x * 0x27D4EB2Du ^ p.y * 0x165667B1u ^ seed * 0x9E3779B9u;
	h0 ^= h0 >> 15u;
	h0 *= 0x2C1B3C6Du;
	h0 ^= h0 >> 12u;
	h0 *= 0x297A2D39u;
	h0 ^= h0 >> 15u;

	uint h1 = h0 ^ ( p.x * 0xC2B2AE35u + p.y * 0x1B873593u + seed );
	h1 ^= h1 >> 16u;
	h1 *= 0x85EBCA6Bu;
	h1 ^= h1 >> 13u;

	const float inv = 1.0f / 16777216.0f;
	return float2( float( ( h0 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv,
				   float( ( h1 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv );
}

inline float hashGaussian( uint2 p, uint seed ) {
	const float2 u = hash2DUniform( p, seed );
	const float r = sqrt( -2.0f * log( max( u.x, 1e-6f ) ) );
	return r * cos( kModeTwoPi * u.y );
}

inline float cross2D( float2 a, float2 b ) {
	return a.x * b.y - a.y * b.x;
}

inline uint clampPixelIndex( int x, int y, uint w, uint h ) {
	const uint cx = uint( clamp( x, 0, int( w ) - 1 ) );
	const uint cy = uint( clamp( y, 0, int( h ) - 1 ) );
	return cy * w + cx;
}

inline float3x3 quatToMat3( float4 q ) {
	const float len2 = dot( q, q );
	const float4 nq = ( len2 > 1e-12f ) ? ( q * rsqrt( len2 ) ) : float4( 0.0f, 0.0f, 0.0f, 1.0f );
	const float x = nq.x;
	const float y = nq.y;
	const float z = nq.z;
	const float w = nq.w;
	const float xx = x * x;
	const float yy = y * y;
	const float zz = z * z;
	const float xy = x * y;
	const float xz = x * z;
	const float yz = y * z;
	const float wx = w * x;
	const float wy = w * y;
	const float wz = w * z;
	// Column-major 3x3 rotation matrix.
	return float3x3( float3( 1.0f - 2.0f * ( yy + zz ), 2.0f * ( xy + wz ), 2.0f * ( xz - wy ) ),
					 float3( 2.0f * ( xy - wz ), 1.0f - 2.0f * ( xx + zz ), 2.0f * ( yz + wx ) ),
					 float3( 2.0f * ( xz + wy ), 2.0f * ( yz - wx ), 1.0f - 2.0f * ( xx + yy ) ) );
}

inline int2 worldToTileCoord2D( float2 worldPos, uint topology, float tileW, float tileH ) {
	const float w = max( tileW, 1e-4f );
	const float h = max( tileH, 1e-4f );
	if ( topology == kTileTopologyIsometric ) {
		const float uIso = worldPos.x / ( 0.5f * w );
		const float vIso = worldPos.y / ( 0.5f * h );
		const int col = int( round( 0.5f * ( uIso + vIso ) ) );
		const int row = int( round( 0.5f * ( vIso - uIso ) ) );
		return int2( col, row );
	}
	if ( topology == kTileTopologyHexPointy ) {
		const int approxRow = int( round( worldPos.y / ( 0.75f * h ) ) );
		const float off = ( ( approxRow & 1 ) != 0 ) ? ( 0.5f * w ) : 0.0f;
		const int approxCol = int( round( ( worldPos.x - off ) / w ) );
		int2 best = int2( approxCol, approxRow );
		float bestDist2 = 1e30f;
		for ( int dr = -1; dr <= 1; ++dr ) {
			for ( int dc = -1; dc <= 1; ++dc ) {
				const int cc = approxCol + dc;
				const int rr = approxRow + dr;
				const float2 center = modeTileCoordToWorld2D( cc, rr, topology, w, h );
				const float2 diff = worldPos - center;
				const float d2 = dot( diff, diff );
				if ( d2 < bestDist2 ) {
					bestDist2 = d2;
					best = int2( cc, rr );
				}
			}
		}
		return best;
	}
	if ( topology == kTileTopologyHexFlat ) {
		const int approxCol = int( round( worldPos.x / ( 0.75f * w ) ) );
		const float off = ( ( approxCol & 1 ) != 0 ) ? ( 0.5f * h ) : 0.0f;
		const int approxRow = int( round( ( worldPos.y - off ) / h ) );
		int2 best = int2( approxCol, approxRow );
		float bestDist2 = 1e30f;
		for ( int dr = -1; dr <= 1; ++dr ) {
			for ( int dc = -1; dc <= 1; ++dc ) {
				const int cc = approxCol + dc;
				const int rr = approxRow + dr;
				const float2 center = modeTileCoordToWorld2D( cc, rr, topology, w, h );
				const float2 diff = worldPos - center;
				const float d2 = dot( diff, diff );
				if ( d2 < bestDist2 ) {
					bestDist2 = d2;
					best = int2( cc, rr );
				}
			}
		}
		return best;
	}
	return int2( int( floor( worldPos.x / w ) ), int( floor( worldPos.y / h ) ) );
}

inline float evalCrossHatchCoverage( float2 pixelPos, float scalePx, float darkness ) {
	const float invScale = 1.0f / max( scalePx, 1.0f );
	const float2 p = pixelPos * invScale;
	const float d0 = abs( fract( ( p.x + p.y ) * 0.70710678f ) - 0.5f );
	const float d1 = abs( fract( ( p.x - p.y ) * 0.70710678f ) - 0.5f );
	const float d2 = abs( fract( p.y * 1.41421356f ) - 0.5f );
	const float d3 = abs( fract( p.x * 1.41421356f ) - 0.5f );

	const float w0 = smoothstep( 0.18f, 0.30f, darkness ) * ( 1.0f - smoothstep( 0.10f, 0.18f, d0 ) );
	const float w1 = smoothstep( 0.42f, 0.55f, darkness ) * ( 1.0f - smoothstep( 0.10f, 0.18f, d1 ) );
	const float w2 = smoothstep( 0.65f, 0.78f, darkness ) * ( 1.0f - smoothstep( 0.08f, 0.16f, d2 ) );
	const float w3 = smoothstep( 0.82f, 0.94f, darkness ) * ( 1.0f - smoothstep( 0.08f, 0.16f, d3 ) );
	return clamp( w0 * 0.35f + w1 * 0.30f + w2 * 0.20f + w3 * 0.15f, 0.0f, 1.0f );
}

} // namespace mode_detail

// ============================================================================
// Kernel 1: NPR / Stylized Rendering Suite
// ============================================================================
kernel void nprStylizedPassKernel( constant NprParamsGpu& u [[buffer( 0 )]],
								   device const NprScenePixelGpu* gbuf [[buffer( 1 )]],
								   device float4* outPixels [[buffer( 2 )]],
								   texture2d<float, access::write> outTex [[texture( 0 )]],
								   uint2 gid [[thread_position_in_grid]] ) {
	const uint w = min( u.dimsAndFlags.x, outTex.get_width() );
	const uint h = min( u.dimsAndFlags.y, outTex.get_height() );
	if ( w == 0u || h == 0u || gid.x >= w || gid.y >= h ) {
		return;
	}

	const uint idx = gid.y * w + gid.x;
	const NprScenePixelGpu center = gbuf[idx];
	const uint feats = u.dimsAndFlags.z;
	const uint outlineOp = u.dimsAndFlags.w & 0xFFu;
	const uint celBands = max( ( u.dimsAndFlags.w >> 8u ) & 0xFFu, 2u );

	float3 baseAlbedo = max( center.albedoAndHairMask.xyz, float3( 0.0f ) );

	// 1a. Optional Kuwahara / Anisotropic Painterly Brush Filter.
	if ( ( feats & kNprFeatKuwahara ) != 0u ) {
		const int ix = int( gid.x );
		const int iy = int( gid.y );
		const float lL = mode_detail::luminanceRec709(
			gbuf[mode_detail::clampPixelIndex( ix - 1, iy, w, h )].albedoAndHairMask.xyz );
		const float lR = mode_detail::luminanceRec709(
			gbuf[mode_detail::clampPixelIndex( ix + 1, iy, w, h )].albedoAndHairMask.xyz );
		const float lD = mode_detail::luminanceRec709(
			gbuf[mode_detail::clampPixelIndex( ix, iy - 1, w, h )].albedoAndHairMask.xyz );
		const float lU = mode_detail::luminanceRec709(
			gbuf[mode_detail::clampPixelIndex( ix, iy + 1, w, h )].albedoAndHairMask.xyz );
		const float gx = 0.5f * ( lR - lL );
		const float gy = 0.5f * ( lU - lD );
		const float theta =
			( ( gx * gx + gy * gy ) > 1e-8f ) ? ( 0.5f * atan2( 2.0f * gx * gy, gx * gx - gy * gy ) ) : 0.0f;
		const float ct = cos( theta );
		const float st = sin( theta );
		const float anisoX = 1.0f + clamp( u.kuwaharaAndSpec.y, 0.0f, 1.0f );
		const float anisoY = 1.0f / anisoX;
		const int rad = clamp( int( round( u.kuwaharaAndSpec.x ) ), 1, 4 );

		float bestVar = 1e30f;
		float3 bestMean = baseAlbedo;
		for ( int q = 0; q < 4; ++q ) {
			const int sx = ( ( q & 1 ) == 0 ) ? -1 : 1;
			const int sy = ( ( q & 2 ) == 0 ) ? -1 : 1;
			float3 sumRgb = float3( 0.0f );
			float sumLum = 0.0f;
			float sumLum2 = 0.0f;
			float count = 0.0f;
			for ( int dy = 0; dy <= rad; ++dy ) {
				for ( int dx = 0; dx <= rad; ++dx ) {
					const float lx = float( sx * dx ) * anisoX;
					const float ly = float( sy * dy ) * anisoY;
					const int ox = int( round( ct * lx - st * ly ) );
					const int oy = int( round( st * lx + ct * ly ) );
					const float3 c =
						max( gbuf[mode_detail::clampPixelIndex( ix + ox, iy + oy, w, h )].albedoAndHairMask.xyz,
							 float3( 0.0f ) );
					const float lum = mode_detail::luminanceRec709( c );
					sumRgb += c;
					sumLum += lum;
					sumLum2 += lum * lum;
					count += 1.0f;
				}
			}
			const float invN = 1.0f / max( count, 1.0f );
			const float meanL = sumLum * invN;
			const float varL = max( sumLum2 * invN - meanL * meanL, 0.0f );
			if ( varL < bestVar ) {
				bestVar = varL;
				bestMean = sumRgb * invN;
			}
		}
		baseAlbedo = bestMean;
	}

	const float3 N = mode_detail::safeNormalize( center.normalAndDepth.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float3 V = mode_detail::safeNormalize( center.viewDirAndNdotL.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float3 L = mode_detail::safeNormalize( u.lightDirAndRimThresh.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float ndl = ( center.viewDirAndNdotL.w > -1.5f ) ? clamp( center.viewDirAndNdotL.w, 0.0f, 1.0f )
														   : clamp( dot( N, L ), 0.0f, 1.0f );

	float3 color = baseAlbedo;

	// 1b. Quantized Cel / Toon Ramp.
	if ( ( feats & kNprFeatCelToon ) != 0u ) {
		const float scaled = ndl * float( celBands );
		const float bandIdx = floor( scaled );
		const float frac = scaled - bandIdx;
		const float sm = clamp( u.celAndRim.x, 0.001f, 0.49f );
		const float q =
			clamp( ( bandIdx + smoothstep( 0.5f - sm, 0.5f + sm, frac ) ) / float( celBands ), 0.0f, 1.0f );
		const float shadowFloor = clamp( u.inkAndShadowTint.w, 0.0f, 0.95f );
		color = baseAlbedo * mix( shadowFloor, 1.0f, q );
	}

	// 1c. Anisotropic Stylized Hair Specular Band (Kajiya-Kay ribbon).
	if ( ( feats & kNprFeatHairSpecBand ) != 0u && center.albedoAndHairMask.w > 0.001f ) {
		const float3 T = mode_detail::safeNormalize( center.tangentAndRough.xyz, float3( 1.0f, 0.0f, 0.0f ) );
		const float3 tShifted = mode_detail::safeNormalize( T + u.outlineTaperAndHair.w * N, T );
		const float3 H = mode_detail::safeNormalize( L + V, N );
		const float tdoth = clamp( dot( tShifted, H ), -1.0f, 1.0f );
		const float sinTH = sqrt( max( 1.0f - tdoth * tdoth, 0.0f ) );
		const float rawBand = pow( sinTH, max( u.celAndRim.w, 1.0f ) );
		const float hairBand = smoothstep( 0.35f, 0.55f, rawBand ) * center.albedoAndHairMask.w *
							   u.kuwaharaAndSpec.w * smoothstep( 0.0f, 0.1f, ndl );
		color += float3( hairBand );
	}

	// 1d. Fresnel Rim Light.
	if ( ( feats & kNprFeatRimLight ) != 0u ) {
		const float ndv = clamp( dot( N, V ), 0.0f, 1.0f );
		const float rimRaw = pow( 1.0f - ndv, max( u.celAndRim.y, 0.5f ) );
		const float rim =
			smoothstep( u.lightDirAndRimThresh.w, min( u.lightDirAndRimThresh.w + 0.2f, 1.0f ), rimRaw ) *
			u.celAndRim.z;
		color += baseAlbedo * rim + float3( 0.35f * rim );
	}

	// 1e. Cross-Hatching Tonal Art Map (TAM).
	if ( ( feats & kNprFeatCrossHatch ) != 0u ) {
		const float lum = mode_detail::luminanceRec709( color );
		const float darkness = clamp( 1.0f - lum, 0.0f, 1.0f );
		const float hatch =
			mode_detail::evalCrossHatchCoverage( float2( gid ) + 0.5f, u.hatchAndHalftone.x, darkness );
		color *= ( 1.0f - clamp( u.hatchAndHalftone.y, 0.0f, 1.0f ) * hatch );
	}

	// 1f. Comic Halftone / Ben-Day Dots.
	if ( ( feats & kNprFeatHalftone ) != 0u ) {
		const float lum = mode_detail::luminanceRec709( color );
		const float ca = cos( u.kuwaharaAndSpec.z );
		const float sa = sin( u.kuwaharaAndSpec.z );
		const float2 p = ( float2( gid ) + 0.5f ) / max( u.hatchAndHalftone.z, 1.0f );
		const float2 rp = float2( ca * p.x - sa * p.y, sa * p.x + ca * p.y );
		const float dist = length( fract( rp ) - 0.5f );
		const float dotRadius = 0.46f * sqrt( clamp( 1.0f - lum, 0.0f, 1.0f ) );
		const float dotCov = 1.0f - smoothstep( max( dotRadius - 0.06f, 0.0f ), dotRadius + 0.06f, dist );
		color *= ( 1.0f - clamp( u.hatchAndHalftone.w, 0.0f, 1.0f ) * dotCov );
	}

	// 1g. Depth + Normal Sobel / Roberts Ink Outlines with Camera-Distance Width Taper.
	if ( ( feats & kNprFeatInkOutline ) != 0u ) {
		const float centerDepth = max( center.normalAndDepth.w, 0.05f );
		const float taperSpan = max( u.outlineTaperAndHair.y - u.outlineTaperAndHair.x, 1e-4f );
		const float taperT = clamp( ( centerDepth - u.outlineTaperAndHair.x ) / taperSpan, 0.0f, 1.0f );
		const float widthPx = mix( u.outlineThresholds.z, u.outlineThresholds.w, taperT );
		const int stepPx = max( int( round( widthPx ) ), 1 );
		const float widthAtten = clamp( widthPx / max( u.outlineThresholds.z, 1e-4f ), 0.15f, 1.0f );

		const int ix = int( gid.x );
		const int iy = int( gid.y );
		float depthGrad = 0.0f;
		float normalGrad = 0.0f;

		if ( outlineOp == kNprOutlineRoberts ) {
			const float4 s00 = gbuf[mode_detail::clampPixelIndex( ix, iy, w, h )].normalAndDepth;
			const float4 s11 =
				gbuf[mode_detail::clampPixelIndex( ix + stepPx, iy + stepPx, w, h )].normalAndDepth;
			const float4 s10 = gbuf[mode_detail::clampPixelIndex( ix + stepPx, iy, w, h )].normalAndDepth;
			const float4 s01 = gbuf[mode_detail::clampPixelIndex( ix, iy + stepPx, w, h )].normalAndDepth;
			const float dA = ( s00.w - s11.w ) / centerDepth;
			const float dB = ( s10.w - s01.w ) / centerDepth;
			depthGrad = sqrt( dA * dA + dB * dB );
			const float3 nA = s00.xyz - s11.xyz;
			const float3 nB = s10.xyz - s01.xyz;
			normalGrad = sqrt( dot( nA, nA ) + dot( nB, nB ) );
		} else {
			const float4 sTL =
				gbuf[mode_detail::clampPixelIndex( ix - stepPx, iy - stepPx, w, h )].normalAndDepth;
			const float4 sT = gbuf[mode_detail::clampPixelIndex( ix, iy - stepPx, w, h )].normalAndDepth;
			const float4 sTR =
				gbuf[mode_detail::clampPixelIndex( ix + stepPx, iy - stepPx, w, h )].normalAndDepth;
			const float4 sL = gbuf[mode_detail::clampPixelIndex( ix - stepPx, iy, w, h )].normalAndDepth;
			const float4 sR = gbuf[mode_detail::clampPixelIndex( ix + stepPx, iy, w, h )].normalAndDepth;
			const float4 sBL =
				gbuf[mode_detail::clampPixelIndex( ix - stepPx, iy + stepPx, w, h )].normalAndDepth;
			const float4 sB = gbuf[mode_detail::clampPixelIndex( ix, iy + stepPx, w, h )].normalAndDepth;
			const float4 sBR =
				gbuf[mode_detail::clampPixelIndex( ix + stepPx, iy + stepPx, w, h )].normalAndDepth;

			const float gxD =
				( -sTL.w - 2.0f * sL.w - sBL.w + sTR.w + 2.0f * sR.w + sBR.w ) / ( 4.0f * centerDepth );
			const float gyD =
				( -sTL.w - 2.0f * sT.w - sTR.w + sBL.w + 2.0f * sB.w + sBR.w ) / ( 4.0f * centerDepth );
			depthGrad = sqrt( gxD * gxD + gyD * gyD );

			const float3 gxN =
				( -sTL.xyz - 2.0f * sL.xyz - sBL.xyz + sTR.xyz + 2.0f * sR.xyz + sBR.xyz ) * 0.25f;
			const float3 gyN =
				( -sTL.xyz - 2.0f * sT.xyz - sTR.xyz + sBL.xyz + 2.0f * sB.xyz + sBR.xyz ) * 0.25f;
			normalGrad = sqrt( dot( gxN, gxN ) + dot( gyN, gyN ) );
		}

		const float dEdge =
			smoothstep( u.outlineThresholds.x * 0.65f, u.outlineThresholds.x * 1.35f, depthGrad );
		const float nEdge =
			smoothstep( u.outlineThresholds.y * 0.65f, u.outlineThresholds.y * 1.35f, normalGrad );
		const float inkMix = clamp( max( dEdge, nEdge ) * u.outlineTaperAndHair.z * widthAtten, 0.0f, 1.0f );
		color = mix( color, u.inkAndShadowTint.xyz, inkMix );
	}

	const float4 outColor = float4( mode_detail::sanitizeFinite3( max( color, float3( 0.0f ) ) ), 1.0f );
	outPixels[idx] = outColor;
	outTex.write( outColor, gid );
}

// ============================================================================
// Kernel 2: 2D Rendering Pipeline (Tilemaps, 9-Slice Sprites, 2D Lighting & Shadows)
// ============================================================================
kernel void render2DScenePassKernel( constant Scene2DParamsGpu& u [[buffer( 0 )]],
									 device const Sprite2DGpu* sprites [[buffer( 1 )]],
									 device const Light2DGpu* lights [[buffer( 2 )]],
									 device const ShadowOccluder2DGpu* occluders [[buffer( 3 )]],
									 device const TileCell2DGpu* tiles [[buffer( 4 )]],
									 device float4* outPixels [[buffer( 5 )]],
									 texture2d<float, access::write> outTex [[texture( 0 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint w = min( u.dimsAndCounts.x, outTex.get_width() );
	const uint h = min( u.dimsAndCounts.y, outTex.get_height() );
	if ( w == 0u || h == 0u || gid.x >= w || gid.y >= h ) {
		return;
	}

	const float zoom = max( u.atlasAndZoom.z, 1e-4f );
	const float2 camPos = u.cameraAndTileSize.xy;
	const float2 screenOffset = ( float2( gid ) + 0.5f - 0.5f * float2( float( w ), float( h ) ) ) / zoom;
	float2 surfaceWorldPos = camPos + screenOffset;

	float3 baseAlbedo = float3( 0.05f, 0.06f, 0.08f );
	float3 baseNormal = float3( 0.0f, 0.0f, 1.0f );

	// 2a. Tilemap background (Orthogonal / Isometric / Pointy-Hex / Flat-Hex).
	const uint tileCols = u.occluderAndTilemap.y;
	const uint tileRows = u.occluderAndTilemap.z;
	if ( tileCols > 0u && tileRows > 0u ) {
		const float2 tileWorld = camPos * u.atlasAndZoom.w + screenOffset;
		const int2 tc = mode_detail::worldToTileCoord2D( tileWorld, u.occluderAndTilemap.w,
														 u.cameraAndTileSize.z, u.cameraAndTileSize.w );
		if ( tc.x >= 0 && tc.y >= 0 && uint( tc.x ) < tileCols && uint( tc.y ) < tileRows ) {
			const TileCell2DGpu cell = tiles[uint( tc.y ) * tileCols + uint( tc.x )];
			const uint tid = cell.tileId;
			const float rCol = 0.25f + 0.65f * float( ( tid * 37u + 13u ) & 0xFFu ) / 255.0f;
			const float gCol = 0.25f + 0.65f * float( ( tid * 73u + 29u ) & 0xFFu ) / 255.0f;
			const float bCol = 0.25f + 0.65f * float( ( tid * 109u + 53u ) & 0xFFu ) / 255.0f;
			baseAlbedo = float3( rCol, gCol, bCol ) * ( 0.8f + 0.2f * clamp( cell.elevation, 0.0f, 1.0f ) );
			surfaceWorldPos = tileWorld;
		}
	}

	// 2b. Pre-sorted back-to-front instanced sprites with 9-slice UVs & spine-layer parallax.
	const uint spriteCount = u.dimsAndCounts.z;
	for ( uint si = 0u; si < spriteCount; ++si ) {
		const Sprite2DGpu sp = sprites[si];
		const float2 layerWorld = camPos * sp.transformMeta.z + screenOffset;
		const float2 rel = layerWorld - sp.posSize.xy;
		const float ca = cos( -sp.transformMeta.x );
		const float sa = sin( -sp.transformMeta.x );
		const float2 rotRel = float2( ca * rel.x - sa * rel.y, sa * rel.x + ca * rel.y );
		const float2 halfSize = 0.5f * sp.posSize.zw;
		if ( abs( rotRel.x ) > halfSize.x || abs( rotRel.y ) > halfSize.y ) {
			continue;
		}

		float2 localPx = rotRel + halfSize;
		const uint flags = sp.atlasAndFlags.z;
		if ( ( flags & kSpriteFlagFlipX ) != 0u ) {
			localPx.x = sp.posSize.z - localPx.x;
		}
		if ( ( flags & kSpriteFlagFlipY ) != 0u ) {
			localPx.y = sp.posSize.w - localPx.y;
		}
		const float4 borders =
			( ( flags & kSpriteFlagNineSlice ) != 0u ) ? sp.nineSliceBorders : float4( 0.0f );
		const float2 uv = modeEvaluate9SliceUv( localPx, sp.posSize.zw, sp.uvRect, borders );

		float3 texRgb = float3( 1.0f );
		if ( sp.atlasAndFlags.x == 1u ) {
			// UV diagnostic atlas mode for exact 9-slice / atlas coordinate verification.
			texRgb = float3( uv.x, uv.y, 1.0f );
		} else if ( sp.atlasAndFlags.x >= 2u ) {
			const float gx = floor( uv.x * max( u.atlasAndZoom.x, 1.0f ) * 4.0f );
			const float gy = floor( uv.y * max( u.atlasAndZoom.y, 1.0f ) * 4.0f );
			const float checker = ( ( int( gx ) + int( gy ) ) & 1 ) != 0 ? 0.85f : 1.0f;
			texRgb = float3( checker );
		}
		const float3 spRgb = sp.colorTint.xyz * texRgb;
		const float spAlpha = clamp( sp.colorTint.w, 0.0f, 1.0f );

		float3 spNormal = float3( 0.0f, 0.0f, 1.0f );
		if ( ( flags & kSpriteFlagNormalMapped ) != 0u && sp.transformMeta.w > 1e-5f ) {
			const float2 normLocal =
				float2( rotRel.x / max( halfSize.x, 1e-4f ), rotRel.y / max( halfSize.y, 1e-4f ) );
			const float2 tilted = normLocal * sp.transformMeta.w;
			spNormal =
				mode_detail::safeNormalize( float3( tilted.x, tilted.y, 1.0f ), float3( 0.0f, 0.0f, 1.0f ) );
		}

		baseAlbedo = mix( baseAlbedo, spRgb, spAlpha );
		baseNormal =
			mode_detail::safeNormalize( mix( baseNormal, spNormal, spAlpha ), float3( 0.0f, 0.0f, 1.0f ) );
		surfaceWorldPos = mix( surfaceWorldPos, layerWorld, spAlpha );
	}

	// 2c. 2D Normal-Mapped Point/Spot Dynamic Lighting + Analytic 2D Shadow-Ray Occlusion.
	float3 lit = baseAlbedo * u.ambientAndShadow.xyz;
	const uint lightCount = u.dimsAndCounts.w;
	const uint occluderCount = u.occluderAndTilemap.x;
	const float biasPx = max( u.ambientAndShadow.w, 1e-3f );

	for ( uint li = 0u; li < lightCount; ++li ) {
		const Light2DGpu light = lights[li];
		const float2 toLight = light.posRadiusIntensity.xy - surfaceWorldPos;
		const float dist = length( toLight );
		const float radius = max( light.posRadiusIntensity.z, 1e-4f );
		if ( dist >= radius ) {
			continue;
		}

		const float radial = 1.0f - ( dist / radius );
		const float atten = radial * radial;

		float spotFactor = 1.0f;
		if ( light.colorAndSpotOuterCos.w > -0.999f && dist > 1e-5f ) {
			const float2 lightToFrag = -toLight / dist;
			const float2 rawSpotDir = light.dirSpotInnerHeight.xy;
			const float spotLenSq = length_squared( rawSpotDir );
			const float2 spotDir = ( spotLenSq > 1e-10f && isfinite( spotLenSq ) )
									   ? ( rawSpotDir * rsqrt( spotLenSq ) )
									   : float2( 1.0f, 0.0f );
			const float cosAng = dot( lightToFrag, spotDir );
			const float outerC = light.colorAndSpotOuterCos.w;
			const float innerC = max( light.dirSpotInnerHeight.z, outerC + 1e-4f );
			spotFactor = smoothstep( outerC, innerC, cosAng );
		}
		if ( spotFactor <= 1e-5f ) {
			continue;
		}

		float visibility = 1.0f;
		const float tBias = clamp( biasPx / max( dist, 1e-3f ), 1e-4f, 0.25f );
		for ( uint oi = 0u; oi < occluderCount; ++oi ) {
			const ShadowOccluder2DGpu occ = occluders[oi];
			const float2 a = occ.segEndpoints.xy;
			const float2 b = occ.segEndpoints.zw;
			const float2 seg = b - a;
			const float denom = mode_detail::cross2D( toLight, seg );
			if ( abs( denom ) <= 1e-7f ) {
				continue;
			}
			const float2 diff = a - surfaceWorldPos;
			const float t = mode_detail::cross2D( diff, seg ) / denom;
			const float s = mode_detail::cross2D( diff, toLight ) / denom;
			if ( t > tBias && t < ( 1.0f - tBias ) && s >= 0.0f && s <= 1.0f ) {
				visibility *= ( 1.0f - clamp( occ.opacitySoftLayerPad.x, 0.0f, 1.0f ) );
				if ( visibility <= 1e-4f ) {
					visibility = 0.0f;
					break;
				}
			}
		}

		const float3 lightDir3 =
			mode_detail::safeNormalize( float3( toLight.x, toLight.y, max( light.dirSpotInnerHeight.w, 1.0f ) ),
										float3( 0.0f, 0.0f, 1.0f ) );
		const float ndl = max( dot( baseNormal, lightDir3 ), 0.0f );
		lit += baseAlbedo * light.colorAndSpotOuterCos.xyz *
			   ( light.posRadiusIntensity.w * atten * spotFactor * ndl * visibility );
	}

	const float4 outColor = float4( mode_detail::sanitizeFinite3( max( lit, float3( 0.0f ) ) ), 1.0f );
	outPixels[gid.y * w + gid.x] = outColor;
	outTex.write( outColor, gid );
}

// ============================================================================
// Kernel 3: 3D Gaussian Splatting Pass 1 — EWA Jacobian Covariance Projection & Tile Binning
// ============================================================================
kernel void gsProjectAndBinKernel( constant GaussianSplatParamsGpu& u [[buffer( 0 )]],
								   device const GaussianSplat3DGpu* splats [[buffer( 1 )]],
								   device ProjectedSplat2DGpu* projected [[buffer( 2 )]],
								   device atomic_uint* tileCounts [[buffer( 3 )]],
								   device uint* tileSplatIndices [[buffer( 4 )]],
								   uint gid [[thread_position_in_grid]] ) {
	const uint splatCount = u.countsAndTiles.x;
	if ( gid >= splatCount ) {
		return;
	}

	const GaussianSplat3DGpu sp = splats[gid];
	ProjectedSplat2DGpu outProj;
	outProj.screenPosDepthRadius = float4( 0.0f, 0.0f, -1.0f, 0.0f );
	outProj.conicAndOpacity = float4( 0.0f );
	outProj.colorAndDet = float4( 0.0f );
	outProj.tileBounds = uint4( 0u );

	const float3 worldPos = float3( sp.posX, sp.posY, sp.posZ );
	const float4 camPos4 = u.viewMatrix * float4( worldPos, 1.0f );
	const float depth = -camPos4.z; // RH camera looks down -Z
	if ( depth <= u.camPosAndNear.w || !isfinite( depth ) ) {
		projected[gid] = outProj;
		return;
	}

	const float4 clipPos = u.projMatrix * camPos4;
	if ( clipPos.w <= 1e-6f ) {
		projected[gid] = outProj;
		return;
	}
	const float3 ndc = clipPos.xyz / clipPos.w;
	const float width = u.screenAndFocal.x;
	const float height = u.screenAndFocal.y;
	const float fx = u.screenAndFocal.z;
	const float fy = u.screenAndFocal.w;

	const float screenX = ( ndc.x * 0.5f + 0.5f ) * width;
	const float screenY = ( 0.5f - ndc.y * 0.5f ) * height;

	const float sx = max( modeHalfBitsToFloat( sp.scaleXHalf ), 1e-5f );
	const float sy = max( modeHalfBitsToFloat( sp.scaleYHalf ), 1e-5f );
	const float sz = max( modeHalfBitsToFloat( sp.scaleZHalf ), 1e-5f );
	const float opacity = clamp( modeHalfBitsToFloat( sp.opacityHalf ), 0.0f, 1.0f );

	const float invQ = 1.0f / 32767.0f;
	const float4 quat = float4( float( sp.quatX ) * invQ, float( sp.quatY ) * invQ, float( sp.quatZ ) * invQ,
								float( sp.quatW ) * invQ );
	const float3x3 R = mode_detail::quatToMat3( quat );
	const float3x3 RS = float3x3( R[0] * sx, R[1] * sy, R[2] * sz );
	const float3x3 sigma3D = RS * transpose( RS );

	const float3x3 W = float3x3( u.viewMatrix[0].xyz, u.viewMatrix[1].xyz, u.viewMatrix[2].xyz );
	const float3x3 sigmaCam = W * sigma3D * transpose( W );

	// EWA Jacobian J at clamped camera-space position (Kerbl et al. 2023).
	const float tanClamp = max( u.bgColorAndFov.w, 0.5f );
	const float limX = tanClamp * depth;
	const float limY = tanClamp * depth;
	const float tx = clamp( camPos4.x, -limX, limX );
	const float ty = clamp( camPos4.y, -limY, limY );
	const float invD = 1.0f / depth;
	const float invD2 = invD * invD;

	// Rows of 2x3 Jacobian J:
	//   row0 = ( fx / d,   0,        fx * tx / d^2 )
	//   row1 = ( 0,       -fy / d,  -fy * ty / d^2 )
	const float3 jRow0 = float3( fx * invD, 0.0f, fx * tx * invD2 );
	const float3 jRow1 = float3( 0.0f, -fy * invD, -fy * ty * invD2 );

	const float3 sJ0 = sigmaCam * jRow0;
	const float3 sJ1 = sigmaCam * jRow1;
	const float lowPass = max( u.rasterTuning.x, 1e-4f );
	const float covXX = dot( jRow0, sJ0 ) + lowPass;
	const float covXY = dot( jRow0, sJ1 );
	const float covYY = dot( jRow1, sJ1 ) + lowPass;

	const float det = covXX * covYY - covXY * covXY;
	if ( det <= 1e-8f || !isfinite( det ) ) {
		projected[gid] = outProj;
		return;
	}

	const float invDet = 1.0f / det;
	const float invXX = covYY * invDet;
	const float invXY = -covXY * invDet;
	const float invYY = covXX * invDet;

	const float mid = 0.5f * ( covXX + covYY );
	const float disc = sqrt( max( 0.25f * ( covXX - covYY ) * ( covXX - covYY ) + covXY * covXY, 0.0f ) );
	const float lambdaMax = max( mid + disc, 1e-4f );
	const float radiusPx = ceil( 3.0f * sqrt( lambdaMax ) );
	if ( !isfinite( screenX ) || !isfinite( screenY ) || !isfinite( radiusPx ) ) {
		projected[gid] = outProj;
		return;
	}

	// SH0 (DC) + SH1 directional radiance evaluation.
	const float3 dcRgb = float3( modeHalfBitsToFloat( sp.dcRHalf ), modeHalfBitsToFloat( sp.dcGHalf ),
								 modeHalfBitsToFloat( sp.dcBHalf ) );
	const float sh1Scale = modeHalfBitsToFloat( sp.sh1ScaleHalf ) * ( 1.0f / 127.0f );
	const float3 viewDir =
		mode_detail::safeNormalize( worldPos - u.camPosAndNear.xyz, float3( 0.0f, 0.0f, -1.0f ) );
	const float3 sh1Y = float3( float( sp.sh1[0] ), float( sp.sh1[1] ), float( sp.sh1[2] ) ) * sh1Scale;
	const float3 sh1Z = float3( float( sp.sh1[3] ), float( sp.sh1[4] ), float( sp.sh1[5] ) ) * sh1Scale;
	const float3 sh1X = float3( float( sp.sh1[6] ), float( sp.sh1[7] ), float( sp.sh1[8] ) ) * sh1Scale;
	const float3 shRgb =
		max( dcRgb + kModeShC1 * ( -viewDir.y * sh1Y + viewDir.z * sh1Z - viewDir.x * sh1X ), float3( 0.0f ) );

	const uint tilesXU = u.countsAndTiles.y;
	const uint tilesYU = u.countsAndTiles.z;
	if ( tilesXU == 0u || tilesYU == 0u ) {
		projected[gid] = outProj;
		return;
	}
	const int tilesX = int( tilesXU );
	const int tilesY = int( tilesYU );
	const int minTX = clamp( int( floor( ( screenX - radiusPx ) / float( kModeTileSize ) ) ), 0, tilesX - 1 );
	const int maxTX = clamp( int( floor( ( screenX + radiusPx ) / float( kModeTileSize ) ) ), 0, tilesX - 1 );
	const int minTY = clamp( int( floor( ( screenY - radiusPx ) / float( kModeTileSize ) ) ), 0, tilesY - 1 );
	const int maxTY = clamp( int( floor( ( screenY + radiusPx ) / float( kModeTileSize ) ) ), 0, tilesY - 1 );

	const bool visibleOnScreen = ( screenX + radiusPx >= 0.0f ) && ( screenX - radiusPx < width ) &&
								 ( screenY + radiusPx >= 0.0f ) && ( screenY - radiusPx < height );

	outProj.screenPosDepthRadius = float4( screenX, screenY, depth, radiusPx );
	outProj.conicAndOpacity = float4( invXX, invXY, invYY, opacity );
	outProj.colorAndDet = float4( mode_detail::sanitizeFinite3( shRgb ), det );
	outProj.tileBounds = uint4( uint( minTX ), uint( minTY ), uint( maxTX ), uint( maxTY ) );
	projected[gid] = outProj;

	if ( !visibleOnScreen || opacity <= u.rasterTuning.y ) {
		return;
	}

	const uint maxPerTile = min( u.countsAndTiles.w, kModeGsMaxTileSplats );
	if ( maxPerTile == 0u ) {
		return;
	}
	const uint totalTiles = tilesXU * tilesYU;
	for ( int tyIdx = minTY; tyIdx <= maxTY; ++tyIdx ) {
		for ( int txIdx = minTX; txIdx <= maxTX; ++txIdx ) {
			const uint tileId = uint( tyIdx ) * tilesXU + uint( txIdx );
			if ( tileId >= totalTiles ) {
				continue;
			}
			const uint slot = atomic_fetch_add_explicit( &tileCounts[tileId], 1u, memory_order_relaxed );
			if ( slot < maxPerTile ) {
				tileSplatIndices[tileId * maxPerTile + slot] = gid;
			}
		}
	}
}

// ============================================================================
// Kernel 4: 3D Gaussian Splatting Pass 2 — Threadgroup Bitonic Depth Sort & Front-to-Back Compositing
// ============================================================================
kernel void gsSortAndCompositeTileKernel(
	constant GaussianSplatParamsGpu& u [[buffer( 0 )]],
	device const ProjectedSplat2DGpu* projected [[buffer( 1 )]], device const uint* tileCounts [[buffer( 2 )]],
	device const uint* tileSplatIndices [[buffer( 3 )]], device float4* outPixels [[buffer( 4 )]],
	texture2d<float, access::write> outTex [[texture( 0 )]], uint2 gid [[thread_position_in_grid]],
	uint2 localId [[thread_position_in_threadgroup]], uint2 tgId [[threadgroup_position_in_grid]] ) {
	threadgroup float tgDepth[kModeGsMaxTileSplats];
	threadgroup uint tgIdx[kModeGsMaxTileSplats];

	const uint tid = localId.y * kModeTileSize + localId.x;
	const uint tilesX = u.countsAndTiles.y;
	const uint tilesY = u.countsAndTiles.z;
	if ( tilesX == 0u || tilesY == 0u || tgId.x >= tilesX || tgId.y >= tilesY ) {
		return;
	}
	const uint maxPerTile = min( u.countsAndTiles.w, kModeGsMaxTileSplats );
	const uint tileId = tgId.y * tilesX + tgId.x;

	const uint rawCount = tileCounts[tileId];
	const uint count = min( rawCount, maxPerTile );
	const uint splatCount = u.countsAndTiles.x;

	if ( tid < count ) {
		const uint sIdx = tileSplatIndices[tileId * maxPerTile + tid];
		if ( sIdx < splatCount ) {
			tgIdx[tid] = sIdx;
			tgDepth[tid] = projected[sIdx].screenPosDepthRadius.z;
		} else {
			tgIdx[tid] = 0xFFFFFFFFu;
			tgDepth[tid] = 1e30f;
		}
	} else {
		tgIdx[tid] = 0xFFFFFFFFu;
		tgDepth[tid] = 1e30f;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Uniform 256-lane parallel Bitonic Sort (ascending depth -> front-to-back compositing).
	for ( uint k = 2u; k <= kModeGsMaxTileSplats; k <<= 1u ) {
		for ( uint j = k >> 1u; j > 0u; j >>= 1u ) {
			const uint ixj = tid ^ j;
			if ( ixj > tid ) {
				const bool ascending = ( ( tid & k ) == 0u );
				const float dA = tgDepth[tid];
				const float dB = tgDepth[ixj];
				const uint iA = tgIdx[tid];
				const uint iB = tgIdx[ixj];
				const bool doSwap =
					ascending ? ( dA > dB || ( dA == dB && iA > iB ) ) : ( dA < dB || ( dA == dB && iA < iB ) );
				if ( doSwap ) {
					tgDepth[tid] = dB;
					tgDepth[ixj] = dA;
					tgIdx[tid] = iB;
					tgIdx[ixj] = iA;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	const uint texW = outTex.get_width();
	const uint texH = outTex.get_height();
	const uint width = ( isfinite( u.screenAndFocal.x ) && u.screenAndFocal.x > 0.0f )
						   ? min( uint( min( u.screenAndFocal.x, float( texW ) ) ), texW )
						   : 0u;
	const uint height = ( isfinite( u.screenAndFocal.y ) && u.screenAndFocal.y > 0.0f )
							? min( uint( min( u.screenAndFocal.y, float( texH ) ) ), texH )
							: 0u;
	if ( width == 0u || height == 0u || gid.x >= width || gid.y >= height ) {
		return;
	}

	const float2 pxPos = float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f );
	float3 accum = float3( 0.0f );
	float transmittance = 1.0f;
	const float minAlpha = u.rasterTuning.y;
	const float earlyOutT = u.rasterTuning.z;
	const float maxAlpha = u.rasterTuning.w;

	for ( uint i = 0u; i < count; ++i ) {
		const uint sIdx = tgIdx[i];
		if ( sIdx == 0xFFFFFFFFu ) {
			break;
		}
		const ProjectedSplat2DGpu sp = projected[sIdx];
		const float2 d = pxPos - sp.screenPosDepthRadius.xy;
		const float power =
			-0.5f * ( sp.conicAndOpacity.x * d.x * d.x + 2.0f * sp.conicAndOpacity.y * d.x * d.y +
					  sp.conicAndOpacity.z * d.y * d.y );
		if ( power > 0.0f ) {
			continue;
		}
		const float alpha = min( maxAlpha, sp.conicAndOpacity.w * exp( power ) );
		if ( alpha < minAlpha ) {
			continue;
		}
		accum += transmittance * alpha * sp.colorAndDet.xyz;
		transmittance *= ( 1.0f - alpha );
		if ( transmittance < earlyOutT ) {
			break;
		}
	}

	const float3 finalRgb = mode_detail::sanitizeFinite3( accum + transmittance * u.bgColorAndFov.xyz );
	const float finalT = clamp( mode_detail::sanitizeFinite1( transmittance ), 0.0f, 1.0f );
	outPixels[gid.y * width + gid.x] = float4( finalRgb, finalT );
	outTex.write( float4( finalRgb, 1.0f ), gid );
}

// ============================================================================
// Kernel 5: Non-Euclidean Portal Oblique-Frustum Clipping & Stencil Projection
// ============================================================================
kernel void portalObliqueProjectKernel( constant PortalRenderParamsGpu& u [[buffer( 0 )]],
										device const PortalSampleInputGpu* samples [[buffer( 1 )]],
										device float4* outPixels [[buffer( 2 )]],
										texture2d<float, access::write> outTex [[texture( 0 )]],
										uint2 gid [[thread_position_in_grid]] ) {
	const uint w = min( u.dimsAndMeta.x, outTex.get_width() );
	const uint h = min( u.dimsAndMeta.y, outTex.get_height() );
	if ( w == 0u || h == 0u || gid.x >= w || gid.y >= h ) {
		return;
	}

	const uint idx = gid.y * w + gid.x;
	const PortalSampleInputGpu s = samples[idx];
	const float4 camPos = u.virtualViewMatrix * float4( s.worldPosAndValid.xyz, 1.0f );
	const float4 clipPos = u.obliqueProjMatrix * camPos;

	const bool validSample = ( s.worldPosAndValid.w > 0.5f );
	const bool stencilOk =
		( u.dimsAndMeta.w == 0u ) ||
		( s.colorAndPortalId.w >= 0.0f && uint( round( s.colorAndPortalId.w ) ) == u.dimsAndMeta.w );
	const bool inObliqueFrustum = validSample && stencilOk && ( clipPos.w > 1e-6f ) &&
								  ( clipPos.z >= -1e-5f ) && ( clipPos.z <= clipPos.w + 1e-5f );

	if ( !inObliqueFrustum ) {
		// .w == -1.0f explicitly reports Lengyel oblique near-plane / stencil rejection.
		outPixels[idx] = float4( 0.0f, 0.0f, 0.0f, -1.0f );
		outTex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
		return;
	}

	const float zNdc = clamp( clipPos.z / clipPos.w, 0.0f, 1.0f );
	const float atten = pow( clamp( u.tintAndEdge.w, 0.0f, 1.0f ), float( u.dimsAndMeta.z ) );
	const float3 rgb = mode_detail::sanitizeFinite3(
		max( s.colorAndPortalId.xyz * u.tintAndEdge.xyz * atten, float3( 0.0f ) ) );
	outPixels[idx] = float4( rgb, zNdc );
	outTex.write( float4( rgb, 1.0f ), gid );
}

// ============================================================================
// Kernel 6 & 7: Stereo XR / VisionOS Gaze-Tracked Foveated Tile Classifier & VRS Shading
// ============================================================================
kernel void xrClassifyFoveationTilesKernel( constant XrEyeViewGpu& eye [[buffer( 0 )]],
											device uint8_t* outTileTiers [[buffer( 1 )]],
											device atomic_uint* statsAtomic [[buffer( 2 )]],
											uint2 gid [[thread_position_in_grid]] ) {
	const uint tilesX = eye.eyeViewportAndPad.w & 0xFFFFu;
	const uint tilesY = ( eye.eyeViewportAndPad.w >> 16u ) & 0xFFFFu;
	if ( tilesX == 0u || tilesY == 0u || gid.x >= tilesX || gid.y >= tilesY ) {
		return;
	}

	const float width = max( float( eye.eyeViewportAndPad.y ), 1.0f );
	const float height = max( float( eye.eyeViewportAndPad.z ), 1.0f );
	const float2 tileCenterPx = ( float2( gid ) + 0.5f ) * float( kModeTileSize );
	const float2 tileUv = clamp( tileCenterPx / float2( width, height ), float2( 0.0f ), float2( 1.0f ) );

	const uint tier =
		modeClassifyFoveationTier( tileUv, eye.gazeAndFovea.xy, eye.gazeAndFovea.z, eye.gazeAndFovea.w );
	outTileTiers[gid.y * tilesX + gid.x] = uint8_t( tier );
	atomic_fetch_add_explicit( &statsAtomic[tier], 1u, memory_order_relaxed );
	atomic_fetch_add_explicit( &statsAtomic[3u], 1u, memory_order_relaxed );
}

kernel void xrFoveatedShadeKernel( constant XrEyeViewGpu& eye [[buffer( 0 )]],
								   device const uint8_t* tileTiers [[buffer( 1 )]],
								   device float4* outPixels [[buffer( 2 )]],
								   texture2d<float, access::write> outTex [[texture( 0 )]],
								   uint2 gid [[thread_position_in_grid]],
								   uint2 localId [[thread_position_in_threadgroup]],
								   uint2 tgId [[threadgroup_position_in_grid]] ) {
	threadgroup float3 tgColor[kModeTileSize][kModeTileSize];

	const uint width = min( eye.eyeViewportAndPad.y, outTex.get_width() );
	const uint height = min( eye.eyeViewportAndPad.z, outTex.get_height() );
	const uint tilesX = eye.eyeViewportAndPad.w & 0xFFFFu;
	const uint tilesY = ( eye.eyeViewportAndPad.w >> 16u ) & 0xFFFFu;
	if ( width == 0u || height == 0u || tilesX == 0u || tilesY == 0u || tgId.x >= tilesX || tgId.y >= tilesY ) {
		return;
	}
	const uint tier = min( uint( tileTiers[tgId.y * tilesX + tgId.x] ), kFoveaRate4x4 );

	const bool isLeader =
		( tier == kFoveaRate1x1 ) ||
		( tier == kFoveaRate2x2 && ( ( localId.x & 1u ) == 0u ) && ( ( localId.y & 1u ) == 0u ) ) ||
		( tier == kFoveaRate4x4 && ( ( localId.x & 3u ) == 0u ) && ( ( localId.y & 3u ) == 0u ) );

	if ( isLeader ) {
		const float uCoord = ( float( min( gid.x, width - 1u ) ) + 0.5f ) / max( float( width ), 1.0f );
		const float vCoord = ( float( min( gid.y, height - 1u ) ) + 0.5f ) / max( float( height ), 1.0f );
		// Reconstruct asymmetric eye ray direction directly from per-eye frustum tangents.
		const float tanX = mix( eye.frustumTanLRDU.x, eye.frustumTanLRDU.y, uCoord );
		const float tanY = mix( eye.frustumTanLRDU.w, eye.frustumTanLRDU.z, vCoord );
		const float3 rayCam =
			mode_detail::safeNormalize( float3( tanX, tanY, -1.0f ), float3( 0.0f, 0.0f, -1.0f ) );
		const float gridPattern = 0.5f + 0.5f * sin( rayCam.x * 48.0f ) * cos( rayCam.y * 48.0f );
		const float eyeTint = ( eye.eyeViewportAndPad.x == 0u ) ? 0.85f : 1.0f;
		tgColor[localId.y][localId.x] = float3( 0.25f + 0.65f * gridPattern, 0.30f + 0.55f * eyeTint,
												0.45f + 0.45f * ( 1.0f - gridPattern ) );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( gid.x >= width || gid.y >= height ) {
		return;
	}

	const uint lx = ( tier == kFoveaRate1x1 )
						? localId.x
						: ( ( tier == kFoveaRate2x2 ) ? ( localId.x & ~1u ) : ( localId.x & ~3u ) );
	const uint ly = ( tier == kFoveaRate1x1 )
						? localId.y
						: ( ( tier == kFoveaRate2x2 ) ? ( localId.y & ~1u ) : ( localId.y & ~3u ) );
	const float rateMult = ( tier == kFoveaRate1x1 )
							   ? eye.rateMultipliers.x
							   : ( ( tier == kFoveaRate2x2 ) ? eye.rateMultipliers.y : eye.rateMultipliers.z );
	const float3 rgb = mode_detail::sanitizeFinite3( tgColor[ly][lx] );
	outPixels[gid.y * width + gid.x] = float4( rgb, rateMult );
	outTex.write( float4( rgb, 1.0f ), gid );
}

// ============================================================================
// Kernel 8: Multi-Sensor Imaging Modes (Thermal LWIR, Gen-3 NVG, Sonar, LIDAR, X-Ray)
// ============================================================================
kernel void multiSensorVisionKernel( constant SensorModeParamsGpu& u [[buffer( 0 )]],
									 device const SensorPixelInputGpu* inputs [[buffer( 1 )]],
									 device float4* outPixels [[buffer( 2 )]],
									 texture2d<float, access::write> outTex [[texture( 0 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint w = min( u.modeAndDims.y, outTex.get_width() );
	const uint h = min( u.modeAndDims.z, outTex.get_height() );
	if ( w == 0u || h == 0u || gid.x >= w || gid.y >= h ) {
		return;
	}

	const uint idx = gid.y * w + gid.x;
	const SensorPixelInputGpu px = inputs[idx];
	const uint mode = u.modeAndDims.x;
	const uint seed = u.frameSeedAndFlags.y ^ ( u.frameSeedAndFlags.x * 0x9E3779B9u );

	float3 outRgb = float3( 0.0f );
	float outDiag = 0.0f;

	if ( mode == kSensorModeThermalLwir ) {
		const float eps = ( px.emissivity > 0.0f ) ? clamp( px.emissivity, 0.0f, 1.0f ) : u.thermalBandUm.z;
		const float rad = modeThermalLwirRadiance( px.thermal, eps, px.distanceM, u.thermalRange.z,
												   u.thermalRange.w, u.thermalBandUm.x, u.thermalBandUm.y );
		const float radMin = modePlanckBandRadianceUm( u.thermalRange.x, u.thermalBandUm.x, u.thermalBandUm.y );
		const float radMax = modePlanckBandRadianceUm( u.thermalRange.y, u.thermalBandUm.x, u.thermalBandUm.y );
		float noisyRad = rad;
		if ( u.thermalBandUm.w > 0.0f ) {
			const float tEff = ( px.thermal.temperatureK > 1.0f ) ? px.thermal.temperatureK : u.thermalRange.z;
			const float radPlus = modePlanckBandRadianceUm( tEff + 1.0f, u.thermalBandUm.x, u.thermalBandUm.y );
			const float dRdT =
				max( radPlus - modePlanckBandRadianceUm( tEff, u.thermalBandUm.x, u.thermalBandUm.y ), 0.0f );
			noisyRad = max( rad + mode_detail::hashGaussian( gid, seed ) * u.thermalBandUm.w * dRdT, 0.0f );
		}
		const float norm01 = clamp( ( noisyRad - radMin ) / max( radMax - radMin, 1e-6f ), 0.0f, 1.0f );
		outRgb = modeThermalPaletteColor( norm01, u.modeAndDims.w );
		outDiag = rad;
	} else if ( mode == kSensorModeNvgGen3 ) {
		const float gain = max( u.nvgParams.x, 0.0f );
		const float autoGate = max( u.nvgParams.z, 1e-4f );
		const float bloomThresh = max( u.nvgParams.w, 1e-4f );

		float amp = max( px.visibleLum, 0.0f ) * gain;
		// Local 3x3 bright-source bloom halo before MCP auto-gating clamp.
		float bloomAccum = 0.0f;
		const int ix = int( gid.x );
		const int iy = int( gid.y );
		for ( int dy = -1; dy <= 1; ++dy ) {
			for ( int dx = -1; dx <= 1; ++dx ) {
				const float nAmp =
					max( inputs[mode_detail::clampPixelIndex( ix + dx, iy + dy, w, h )].visibleLum, 0.0f ) *
					gain;
				bloomAccum += max( nAmp - bloomThresh, 0.0f );
			}
		}
		amp += bloomAccum * 0.06f;

		const float shotNoise =
			mode_detail::hashGaussian( gid, seed ) * u.nvgParams.y * sqrt( max( amp, 1e-4f ) );
		const float noisy = max( amp + shotNoise, 0.0f );
		// Microchannel plate auto-gating soft saturation bounded strictly by autoGateCeiling.
		const float gated = autoGate * ( noisy / ( noisy + autoGate ) );
		const float3 phosphor = ( u.modeAndDims.w == kNvgPhosphorP45White ) ? float3( 0.76f, 0.94f, 1.00f )
																			: float3( 0.14f, 1.00f, 0.22f );
		outRgb = phosphor * min( gated, autoGate );
		outDiag = min( gated, autoGate );
	} else if ( mode == kSensorModeActiveSonar ) {
		const float d = max( px.distanceM, 0.0f );
		const float pingR = u.sonarParams.x;
		const float sigma = max( u.sonarParams.y * 0.5f, 0.05f );
		const float delta = d - pingR;
		const float pulse = exp( -0.5f * ( delta * delta ) / ( sigma * sigma ) );
		const float atten = exp( -2.0f * max( u.sonarParams.w, 0.0f ) * d ) / ( 1.0f + 0.02f * d * d );
		const float inRange = ( d <= u.sonarParams.z ) ? 1.0f : 0.0f;
		const float ret = pulse * atten * clamp( px.surfaceReflectivity, 0.0f, 1.0f ) *
						  clamp( px.normalDotView, 0.0f, 1.0f ) * inRange;
		outRgb = float3( 0.08f, 0.88f, 1.0f ) * ret;
		outDiag = ret;
	} else if ( mode == kSensorModeLidarSweep ) {
		const float d = px.distanceM;
		const float dAz =
			atan2( sin( px.azimuthRad - u.lidarParams.x ), cos( px.azimuthRad - u.lidarParams.x ) );
		const bool inSector = ( abs( dAz ) <= u.lidarParams.y ) && ( d > 0.0f ) && ( d <= u.lidarParams.w );
		const float rings = max( u.lidarParams.z, 1.0f );
		const float ringCoord = ( px.elevationRad + 0.5f ) * rings;
		const float ringDist = abs( fract( ringCoord + 0.5f ) - 0.5f );
		const float ringMask = 1.0f - smoothstep( 0.16f, 0.28f, ringDist );
		const float azTrail = exp( -1.5f * abs( dAz ) / max( u.lidarParams.y, 1e-3f ) );
		const float ret = inSector ? ( ringMask * azTrail * clamp( px.surfaceReflectivity, 0.0f, 1.0f ) /
									   ( 1.0f + 0.005f * d * d ) )
								   : 0.0f;
		const float rangeNorm = clamp( d / max( u.lidarParams.w, 1.0f ), 0.0f, 1.0f );
		const float3 rangeColor =
			float3( 1.0f - rangeNorm, 0.35f + 0.65f * sin( rangeNorm * kModePi ), rangeNorm );
		outRgb = rangeColor * ret;
		outDiag = ret;
	} else if ( mode == kSensorModeXrayBeerLambert ) {
		const float T = modeBeerLambertTransmittance( px.xrayMuCm2PerG, px.xrayDensityGPerCm3,
													  px.xrayThicknessCm, u.xrayParams.y );
		const float i0 = max( u.xrayParams.x, 1e-6f );
		const float transmitted = i0 * T;
		float disp = clamp( transmitted / i0, u.xrayParams.z, 1.0f );
		if ( u.xrayParams.w > 0.5f ) {
			disp = 1.0f - disp;
		}
		outRgb = float3( disp * 0.90f, disp * 0.96f, disp );
		outDiag = T;
	}

	const float4 outColor = float4( mode_detail::sanitizeFinite3( max( outRgb, float3( 0.0f ) ) ),
									mode_detail::sanitizeFinite1( outDiag ) );
	outPixels[idx] = outColor;
	outTex.write( float4( outColor.xyz, 1.0f ), gid );
}
