// ============================================================================
// Default Multi-Bounce XeGTAO + Bent Normals + Specular Micro-Occlusion
// + 4-Step Fine Contact Micro-Shadows
// + Reactive-Masked Temporal Super-Resolution (TSR)
// + Cloud-Shadow -> Froxel Volumetric God-Rays (Single-Pass Fused Integration)
//
// Compiles cleanly under -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
// ============================================================================

#ifndef ORRA_RENDER_VISUALS_GTAO_AND_TEMPORAL_VISUALS_H
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.h"
#endif

using namespace metal;
using namespace engine::render::visuals;

namespace gtao_detail {

inline float3 safeNormalize( float3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-12f ) );
}

inline float reversedZToLinearCm( float z, float nearCm, float farCm ) {
	const float denom = max( z * ( farCm - nearCm ) + nearCm, 1e-5f );
	return ( nearCm * farCm ) / denom;
}

inline float lumaFloat( float3 rgb ) {
	return dot( rgb, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline float3 rgbToYCoCg( float3 rgb ) {
	const float co = rgb.r - rgb.b;
	const float tmp = rgb.b + 0.5f * co;
	const float cg = rgb.g - tmp;
	const float y = tmp + 0.5f * cg;
	return float3( y, co, cg );
}

inline float3 yCoCgToRgb( float3 ycc ) {
	const float tmp = ycc.x - 0.5f * ycc.z;
	const float g = ycc.z + tmp;
	const float b = tmp - 0.5f * ycc.y;
	const float r = b + ycc.y;
	return max( float3( 0.0f ), float3( r, g, b ) );
}

inline float3 sanitizeHdr( float3 rgb ) {
	return all( isfinite( rgb ) ) ? clamp( rgb, float3( 0.0f ), float3( 65000.0f ) ) : float3( 0.0f );
}

inline float3 karisCompress( float3 rgb ) {
	const float3 safeRgb = max( rgb, float3( 0.0f ) );
	return safeRgb / ( 1.0f + lumaFloat( safeRgb ) );
}

inline float3 karisDecompress( float3 c ) {
	float3 safeC = max( c, float3( 0.0f ) );
	const float l = lumaFloat( safeC );
	if ( l > 0.9995f ) {
		safeC *= ( 0.9995f / l );
	}
	const float3 outRgb = safeC / max( 1.0f - lumaFloat( safeC ), 1e-4f );
	return sanitizeHdr( outRgb );
}

// Fast octahedral packing into [0, 1]^2 for compact RGBA8Unorm bent-normal storage.
inline float2 encodeOctUnorm( float3 n ) {
	const float l1 = abs( n.x ) + abs( n.y ) + abs( n.z );
	float2 p = n.xy / max( l1, 1e-7f );
	if ( n.z < 0.0f ) {
		const float2 s = select( float2( -1.0f ), float2( 1.0f ), p >= float2( 0.0f ) );
		p = ( 1.0f - abs( p.yx ) ) * s;
	}
	return saturate( p * 0.5f + 0.5f );
}

inline float2 spatioTemporalNoise2( uint2 px, uint frameIdx ) {
	const float2 f = float2( px );
	const float t = float( frameIdx & 63u );
	const float n0 = fract( 52.9829189f * fract( dot( f + float2( t * 5.588238f, t * 3.171573f ),
													  float2( 0.06711056f, 0.00583715f ) ) ) );
	const float n1 = fract( n0 * 0.75487766f + 0.56984029f * float( ( px.x + px.y * 3u + frameIdx ) & 31u ) );
	return float2( n0, n1 );
}

// Eberly / Intel XeGTAO minimax fastAcos (max error < 7e-5 rad, 4x faster than IEEE acos).
inline float fastAcos( float x ) {
	const float ax = abs( clamp( x, -1.0f, 1.0f ) );
	float res = -0.156583f * ax + kGtaoHalfPi;
	res *= sqrt( max( 1.0f - ax, 0.0f ) );
	return ( x >= 0.0f ) ? res : ( kGtaoPi - res );
}

// Ultra-fast view-space position reconstruction (+X right, +Y up, +Z forward): 2 FMAs!
inline float3 reconstructViewPosCm( float2 uv, float revZ, constant GtaoTemporalUniforms& u ) {
	const float linZ = reversedZToLinearCm( revZ, u.cameraPosNearCm.w, u.cameraForwardFarCm.w );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	return float3( ndc.x * u.cameraRightTanX.w * linZ, ndc.y * u.cameraUpTanY.w * linZ, linZ );
}

// Jimenez (2016) Multi-Bounce Colored Albedo Boost for GTAO.
inline float3 gtaoMultiBounceRgb( float ao, float3 albedo ) {
	const float3 a = 2.0404f * albedo - 0.3324f;
	const float3 b = -4.7951f * albedo + 0.6417f;
	const float3 c = 2.7552f * albedo + 0.6903f;
	const float3 poly = ( ( ao * a + b ) * ao + c ) * ao;
	return saturate( max( float3( ao ), poly ) );
}

// Lagarde / Jimenez Specular Micro-Occlusion from GTAO visibility + NdotV + roughness.
inline float gtaoSpecularOcclusion( float NdotV, float ao, float roughness ) {
	const float p = exp2( -16.0f * saturate( roughness ) - 1.0f );
	return saturate( powr( max( saturate( NdotV ) + saturate( ao ), 1e-4f ), p ) - 1.0f + saturate( ao ) );
}

inline float3 decodeOctUnorm( float2 uv ) {
	float2 p = uv * 2.0f - 1.0f;
	float z = 1.0f - abs( p.x ) - abs( p.y );
	if ( z < 0.0f ) {
		const float2 s = select( float2( -1.0f ), float2( 1.0f ), p >= float2( 0.0f ) );
		p = ( 1.0f - abs( p.yx ) ) * s;
	}
	return safeNormalize( float3( p.x, p.y, z ) );
}

// 5-tap Catmull-Rom bicubic filter in reversible Karis-compressed HDR space for ringing-free TSR history.
inline float3 sampleCatmullRom5Karis( texture2d<half> tex, float2 uv, float2 texSize ) {
	constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );
	const float2 pos = uv * texSize;
	const float2 center = floor( pos - 0.5f ) + 0.5f;
	const float2 f = pos - center;
	const float2 f2 = f * f;
	const float2 f3 = f2 * f;

	const float2 w0 = f2 - 0.5f * ( f3 + f );
	const float2 w1 = 1.5f * f3 - 2.5f * f2 + 1.0f;
	const float2 w3 = 0.5f * ( f3 - f2 );
	const float2 w2 = 1.0f - w0 - w1 - w3;

	const float2 w12 = w1 + w2;
	const float2 invSize = 1.0f / texSize;
	const float2 tc0 = ( center - 1.0f ) * invSize;
	const float2 tc3 = ( center + 2.0f ) * invSize;
	const float2 tc12 = ( center + w2 / max( w12, float2( 1e-4f ) ) ) * invSize;

	const float3 s0 = karisCompress( sanitizeHdr( float3( tex.sample( linearClamp, float2( tc12.x, tc0.y ) ).rgb ) ) );
	const float3 s1 = karisCompress( sanitizeHdr( float3( tex.sample( linearClamp, float2( tc0.x, tc12.y ) ).rgb ) ) );
	const float3 s2 = karisCompress( sanitizeHdr( float3( tex.sample( linearClamp, float2( tc12.x, tc12.y ) ).rgb ) ) );
	const float3 s3 = karisCompress( sanitizeHdr( float3( tex.sample( linearClamp, float2( tc3.x, tc12.y ) ).rgb ) ) );
	const float3 s4 = karisCompress( sanitizeHdr( float3( tex.sample( linearClamp, float2( tc12.x, tc3.y ) ).rgb ) ) );

	const float cw0 = w12.x * w0.y;
	const float cw1 = w0.x * w12.y;
	const float cw2 = w12.x * w12.y;
	const float cw3 = w3.x * w12.y;
	const float cw4 = w12.x * w3.y;
	const float wSum = cw0 + cw1 + cw2 + cw3 + cw4;
	float3 kAvg = max( ( s0 * cw0 + s1 * cw1 + s2 * cw2 + s3 * cw3 + s4 * cw4 ) / max( wSum, 1e-4f ),
					   float3( 0.0f ) );
	const float maxTapLuma =
		max( lumaFloat( s0 ),
			 max( max( lumaFloat( s1 ), lumaFloat( s2 ) ), max( lumaFloat( s3 ), lumaFloat( s4 ) ) ) );
	const float capLuma = min( maxTapLuma, 0.9995f );
	const float avgLuma = lumaFloat( kAvg );
	if ( avgLuma > capLuma && avgLuma > 1e-6f ) {
		kAvg *= ( capLuma / avgLuma );
	}
	return all( isfinite( kAvg ) ) ? kAvg : float3( 0.0f );
}

// Exact ray-AABB clip in YCoCg space (clamps history along segment toward AABB center).
inline float3 clipToAabb( float3 hist, float3 aabbMin, float3 aabbMax ) {
	const float3 extents = max( 0.5f * ( aabbMax - aabbMin ), float3( 1e-4f ) );
	const float3 boxCenter = 0.5f * ( aabbMin + aabbMax );
	const float3 rel = ( hist - boxCenter ) / extents;
	const float maxComp = max( abs( rel.x ), max( abs( rel.y ), abs( rel.z ) ) );
	if ( maxComp > 1.0f ) {
		return boxCenter + ( hist - boxCenter ) / maxComp;
	}
	return hist;
}

// Henyey-Greenstein Mie forward-scattering phase function (integrates to 1 over 4*pi).
inline float henyeyGreenstein( float cosTheta, float g ) {
	const float g2 = g * g;
	const float denom = max( 1.0f + g2 - 2.0f * g * cosTheta, 1e-3f );
	return kGtaoInvFourPi * ( 1.0f - g2 ) / ( denom * sqrt( denom ) );
}

} // namespace gtao_detail

// ============================================================================
// 1. Multi-Bounce XeGTAO + Specular Micro-Occlusion + Bent Normals
//    Output compact RGBA8Unorm (4 B/px at half-res -> 2.07 MB @ 1080p!):
//      RG = octahedral world bent normal [0..1]
//      B  = Multi-bounce GTAO [0..1]
//      A  = Jimenez Specular Micro-Occlusion [0..1]
// ============================================================================
kernel void gtaoBentNormalKernel( uint2 gid [[thread_position_in_grid]],
								  constant GtaoTemporalUniforms& u [[buffer( 0 )]],
								  texture2d<float> texDepth [[texture( 0 )]],
								  texture2d<half, access::read> texNormalRough [[texture( 1 )]],
								  texture2d<half, access::read> texAlbedo [[texture( 2 )]],
								  texture2d<half, access::write> outGtaoBentNormal [[texture( 3 )]] ) {
	const uint outW = uint( u.gtaoSizeRadius.x );
	const uint outH = uint( u.gtaoSizeRadius.y );
	if ( gid.x >= outW || gid.y >= outH ) {
		return;
	}

	constexpr sampler pointClamp( filter::nearest, mip_filter::nearest, address::clamp_to_edge );
	const uint2 fullSizeU = uint2( u.viewportInternalDisplay.xy );
	const float2 fullSize = u.viewportInternalDisplay.xy;
	const uint scale = ( ( u.flagsHistory & kGtaoFlagHalfResGtao ) != 0u ) ? 2u : 1u;
	const uint2 fullCoord = min( gid * scale, fullSizeU - 1u );

	const float centerZ = texDepth.read( fullCoord, 0u ).r;
	if ( centerZ <= 1e-6f ) {
		const float2 upOct = gtao_detail::encodeOctUnorm( float3( 0.0f, 0.0f, 1.0f ) );
		outGtaoBentNormal.write( half4( half( upOct.x ), half( upOct.y ), 1.0h, 1.0h ), gid );
		return;
	}

	const float2 invFullSize = 1.0f / fullSize;
	const float2 uv = ( float2( fullCoord ) + 0.5f ) * invFullSize;
	const float3 P = gtao_detail::reconstructViewPosCm( uv, centerZ, u );
	const float3 V = gtao_detail::safeNormalize( -P );

	const half4 nr = texNormalRough.read( fullCoord );
	const float3 Nworld = gtao_detail::safeNormalize( float3( nr.xyz ) );
	const float roughness = saturate( float( nr.w ) );
	const float3 albedo = clamp( float3( texAlbedo.read( fullCoord ).rgb ), float3( 0.0f ), float3( 1.0f ) );

	// Transform world normal into view space (+X right, +Y up, +Z forward).
	const float3 Nview = gtao_detail::safeNormalize( float3( dot( Nworld, u.cameraRightTanX.xyz ),
															 dot( Nworld, u.cameraUpTanY.xyz ),
															 dot( Nworld, u.cameraForwardFarCm.xyz ) ) );

	const float worldRadiusCm = max( u.gtaoSizeRadius.z, 5.0f );
	const float falloffRange = max( u.gtaoSizeRadius.w, 0.25f );
	const float invFalloffDenom = 1.0f / ( worldRadiusCm * falloffRange );
	const float focalPxX = ( 0.5f * fullSize.x ) / max( u.cameraRightTanX.w, 1e-4f );
	const float maxScreenRadiusPx = max( 64.0f, 0.25f * max( fullSize.x, fullSize.y ) );
	const float screenRadiusPx = clamp( ( worldRadiusCm * focalPxX ) / max( P.z, 1.0f ), 4.0f, maxScreenRadiusPx );

	const uint slices = max( u.gtaoSlices, 1u );
	const uint steps = max( u.gtaoStepsPerSide, 1u );
	const float invSlices = 1.0f / float( slices );
	const float invSteps = 1.0f / float( steps );
	const float2 noise = gtao_detail::spatioTemporalNoise2( gid, u.froxelDimsFrame.w );

	float visAccum = 0.0f;
	float3 bentViewAccum = float3( 0.0f );

	// Orthonormal tangent basis perpendicular to V so uniform slice angles phi
	// give exact isometric quadrature around V even at wide-FOV off-center pixels.
	const float3 basisRef = ( abs( V.x ) < 0.9f ) ? float3( 1.0f, 0.0f, 0.0f ) : float3( 0.0f, 1.0f, 0.0f );
	const float3 basisU = gtao_detail::safeNormalize( basisRef - V * dot( basisRef, V ) );
	const float3 basisV = cross( V, basisU );
	const float halfScaleX = 0.5f * fullSize.x / max( u.cameraRightTanX.w, 1e-4f );
	const float halfScaleY = 0.5f * fullSize.y / max( u.cameraUpTanY.w, 1e-4f );

	for ( uint s = 0u; s < slices; ++s ) {
		const float phi = ( ( float( s ) + noise.x ) * invSlices ) * kGtaoPi;
		float cosPhi;
		const float sinPhi = sincos( phi, cosPhi );

		// Orthonormal slice direction in V^perp and its exact screen-space projection.
		const float3 orthoDir = cosPhi * basisU + sinPhi * basisV;
		const float3 sliceAxis = cross( orthoDir, V );
		const float2 screenStepPx = float2(
			( orthoDir.x * P.z - P.x * orthoDir.z ) * halfScaleX,
			-( orthoDir.y * P.z - P.y * orthoDir.z ) * halfScaleY );
		const float2 omegaPx = screenStepPx * rsqrt( max( dot( screenStepPx, screenStepPx ), 1e-12f ) );
		const float2 omegaUv = omegaPx * invFullSize;

		const float3 projN = Nview - sliceAxis * dot( Nview, sliceAxis );
		const float projNLen = max( length( projN ), 1e-5f );
		const float cosGamma = clamp( dot( projN / projNLen, V ), -1.0f, 1.0f );
		const float signGamma = ( dot( projN, orthoDir ) >= 0.0f ) ? 1.0f : -1.0f;
		const float gamma = signGamma * gtao_detail::fastAcos( cosGamma );
		float cosG;
		const float sinGamma = sincos( gamma, cosG );

		// Start horizons at the unoccluded surface tangent plane (gamma +/- pi/2):
		// cos(min(gamma + pi/2, pi)) = -sin(gamma) on [-pi/2, pi/2], -1 if > pi/2, +1 if < -pi/2.
		const float lowCosH1 =
			( gamma > kGtaoHalfPi ) ? -1.0f : ( ( gamma < -kGtaoHalfPi ) ? 1.0f : -sinGamma );
		const float lowCosH2 =
			( gamma > kGtaoHalfPi ) ? 1.0f : ( ( gamma < -kGtaoHalfPi ) ? -1.0f : sinGamma );
		float maxCosH1 = lowCosH1;
		float maxCosH2 = lowCosH2;

		for ( uint step = 0u; step < steps; ++step ) {
			const float frac = ( float( step ) + 0.35f + 0.55f * noise.y ) * invSteps;
			const float rPx = max( frac * frac * screenRadiusPx, 1.5f );
			// Mip-mapped depth sampling (XeGTAO L1 cache optimization): automatically clamps to mip 0 if non-mipmapped!
			const float mipLevel = clamp( floor( fast::log2( rPx ) ) - 2.0f, 0.0f, 4.0f );
			const float2 duv = omegaUv * rPx;

			// Positive side (+omega)
			{
				const float2 sUv = saturate( uv + duv );
				const float sz = texDepth.sample( pointClamp, sUv, level( mipLevel ) ).r;
				if ( sz > 1e-6f ) {
					const float3 S = gtao_detail::reconstructViewPosCm( sUv, sz, u );
					const float3 D = S - P;
					const float distSq = dot( D, D );
					if ( distSq > 1e-6f && distSq < ( worldRadiusCm * worldRadiusCm * 6.25f ) ) {
						const float invDist = rsqrt( distSq );
						const float dist = distSq * invDist;
						const float falloff = saturate( ( worldRadiusCm - dist ) * invFalloffDenom );
						const float cosH = dot( D, V ) * invDist;
						maxCosH1 = max( maxCosH1, mix( lowCosH1, cosH, falloff ) );
					}
				}
			}

			// Negative side (-omega)
			{
				const float2 sUv = saturate( uv - duv );
				const float sz = texDepth.sample( pointClamp, sUv, level( mipLevel ) ).r;
				if ( sz > 1e-6f ) {
					const float3 S = gtao_detail::reconstructViewPosCm( sUv, sz, u );
					const float3 D = S - P;
					const float distSq = dot( D, D );
					if ( distSq > 1e-6f && distSq < ( worldRadiusCm * worldRadiusCm * 6.25f ) ) {
						const float invDist = rsqrt( distSq );
						const float dist = distSq * invDist;
						const float falloff = saturate( ( worldRadiusCm - dist ) * invFalloffDenom );
						const float cosH = dot( D, V ) * invDist;
						maxCosH2 = max( maxCosH2, mix( lowCosH2, cosH, falloff ) );
					}
				}
			}
		}

		// Clamp horizons strictly inside surface hemisphere [gamma - pi/2, gamma + pi/2].
		const float h1 = clamp( gtao_detail::fastAcos( maxCosH1 ), gamma - kGtaoHalfPi, gamma + kGtaoHalfPi );
		const float h2 = clamp( -gtao_detail::fastAcos( maxCosH2 ), gamma - kGtaoHalfPi, gamma + kGtaoHalfPi );

		const float cos2h1 = cos( 2.0f * h1 - gamma );
		const float cos2h2 = cos( 2.0f * h2 - gamma );

		const float vis1 = 0.25f * ( -cos2h1 + cosG + 2.0f * h1 * sinGamma );
		const float vis2 = 0.25f * ( -cos2h2 + cosG + 2.0f * h2 * sinGamma );
		// Exact Jimenez (2016) Eq. 9 estimator: average over slices (do NOT divide by projNLen!).
		visAccum += projNLen * ( vis1 + vis2 );

		// Exact analytical cosine-weighted unoccluded bent normal in (V, orthoDir) basis
		// including the spherical slice measure |sin h| (Jimenez 2016 Eq. 6/7):
		//   I_V = integral_{h2}^{h1} cos(h - gamma) * cos(h) * |sin(h)| dh
		//   I_O = integral_{h2}^{h1} cos(h - gamma) * sin(h) * |sin(h)| dh
		// Continuous signed antiderivatives at h = 0 handle any h1, h2 in [-pi, pi]:
		//   P_V(h) = sign(h) * (1/3) * (sin(gamma)*sin^3(h) + cos(gamma)*(1 - cos^3(h)))
		//   P_O(h) = sign(h) * (1/3) * (cos(gamma)*sin^3(h) + sin(gamma)*(cos^3(h) - 3*cos(h) + 2))
		float cosH1;
		const float sinH1 = sincos( h1, cosH1 );
		float cosH2;
		const float sinH2 = sincos( h2, cosH2 );
		const float sH1 = ( h1 >= 0.0f ) ? 1.0f : -1.0f;
		const float sH2 = ( h2 >= 0.0f ) ? 1.0f : -1.0f;
		const float sinH1_3 = sinH1 * sinH1 * sinH1;
		const float cosH1_3 = cosH1 * cosH1 * cosH1;
		const float sinH2_3 = sinH2 * sinH2 * sinH2;
		const float cosH2_3 = cosH2 * cosH2 * cosH2;
		const float pV1 = sH1 * ( sinGamma * sinH1_3 + cosG * ( 1.0f - cosH1_3 ) );
		const float pV2 = sH2 * ( sinGamma * sinH2_3 + cosG * ( 1.0f - cosH2_3 ) );
		const float pO1 = sH1 * ( cosG * sinH1_3 + sinGamma * ( cosH1_3 - 3.0f * cosH1 + 2.0f ) );
		const float pO2 = sH2 * ( cosG * sinH2_3 + sinGamma * ( cosH2_3 - 3.0f * cosH2 + 2.0f ) );
		const float iV = ( 1.0f / 3.0f ) * ( pV1 - pV2 );
		const float iO = ( 1.0f / 3.0f ) * ( pO1 - pO2 );
		bentViewAccum += projNLen * ( iV * V + iO * orthoDir );
	}

	const float aoRaw = saturate( visAccum * invSlices );
	const float aoOut = ( ( u.flagsHistory & kGtaoFlagMultiBounce ) != 0u )
							? gtao_detail::lumaFloat( gtao_detail::gtaoMultiBounceRgb( aoRaw, albedo ) )
							: aoRaw;

	const float ndv = saturate( dot( Nview, V ) );
	const float specOcc = gtao_detail::gtaoSpecularOcclusion( ndv, aoRaw, roughness );

	float3 bentWorld = Nworld;
	if ( ( u.flagsHistory & kGtaoFlagBentNormals ) != 0u && dot( bentViewAccum, bentViewAccum ) > 1e-6f ) {
		const float3 bv = gtao_detail::safeNormalize( bentViewAccum );
		bentWorld = gtao_detail::safeNormalize( u.cameraRightTanX.xyz * bv.x + u.cameraUpTanY.xyz * bv.y +
												u.cameraForwardFarCm.xyz * bv.z );
	}
	const float2 bentOct = gtao_detail::encodeOctUnorm( bentWorld );
	outGtaoBentNormal.write( half4( half( bentOct.x ), half( bentOct.y ), half( aoOut ), half( specOcc ) ), gid );
}

// ============================================================================
// 1b. Depth/Normal-Aware 2x2 Bilateral Upsample for Half-Res GTAO + Bent Normals
//     Eliminates blocky 2x2 AO silhouette bleed across depth and crease edges
//     while blending bent normals in true 3D unit-vector space (zero oct seam!).
// ============================================================================
kernel void gtaoBilateralUpsampleKernel( uint2 gid [[thread_position_in_grid]],
										 constant GtaoTemporalUniforms& u [[buffer( 0 )]],
										 texture2d<half, access::read> texGtaoHalf [[texture( 0 )]],
										 texture2d<float, access::read> texDepth [[texture( 1 )]],
										 texture2d<half, access::read> texNormalRough [[texture( 2 )]],
										 texture2d<half, access::write> outGtaoFull [[texture( 3 )]] ) {
	const uint fullW = uint( u.viewportInternalDisplay.x );
	const uint fullH = uint( u.viewportInternalDisplay.y );
	if ( gid.x >= fullW || gid.y >= fullH ) {
		return;
	}
	const uint gtaoW = max( uint( u.gtaoSizeRadius.x ), 1u );
	const uint gtaoH = max( uint( u.gtaoSizeRadius.y ), 1u );
	if ( ( u.flagsHistory & kGtaoFlagHalfResGtao ) == 0u || ( gtaoW == fullW && gtaoH == fullH ) ) {
		const uint2 c = min( gid, uint2( gtaoW - 1u, gtaoH - 1u ) );
		outGtaoFull.write( texGtaoHalf.read( c ), gid );
		return;
	}

	const float centerZ = texDepth.read( gid ).r;
	if ( centerZ <= 1e-6f ) {
		const float2 upOct = gtao_detail::encodeOctUnorm( float3( 0.0f, 0.0f, 1.0f ) );
		outGtaoFull.write( half4( half( upOct.x ), half( upOct.y ), 1.0h, 1.0h ), gid );
		return;
	}

	const float centerLinCm =
		gtao_detail::reversedZToLinearCm( centerZ, u.cameraPosNearCm.w, u.cameraForwardFarCm.w );
	const float3 centerN = gtao_detail::safeNormalize( float3( texNormalRough.read( gid ).xyz ) );

	// Half-res sample h was evaluated at fullCoord = min(h * 2u, fullSize - 1u).
	const float2 hPos = float2( gid ) * 0.5f;
	const int2 hBase = int2( floor( hPos ) );
	const float2 hFrac = saturate( hPos - float2( hBase ) );
	const int2 halfMax = int2( int( gtaoW ) - 1, int( gtaoH ) - 1 );
	const uint2 fullMax = uint2( fullW - 1u, fullH - 1u );

	float wSum = 0.0f;
	float aoSum = 0.0f;
	float specSum = 0.0f;
	float3 bentSum = float3( 0.0f );
	const float invDepthSigma = 1.0f / max( centerLinCm * 0.04f, 2.0f );

	for ( int dy = 0; dy <= 1; ++dy ) {
		const float wy = ( dy == 0 ) ? ( 1.0f - hFrac.y ) : hFrac.y;
		for ( int dx = 0; dx <= 1; ++dx ) {
			const float wx = ( dx == 0 ) ? ( 1.0f - hFrac.x ) : hFrac.x;
			const uint2 hc = uint2( clamp( hBase + int2( dx, dy ), int2( 0 ), halfMax ) );
			const uint2 fc = min( hc * 2u, fullMax );
			const float tapZ = texDepth.read( fc ).r;
			if ( tapZ <= 1e-6f ) {
				continue;
			}
			const float tapLinCm =
				gtao_detail::reversedZToLinearCm( tapZ, u.cameraPosNearCm.w, u.cameraForwardFarCm.w );
			const float dz = ( centerLinCm - tapLinCm ) * invDepthSigma;
			const float wDepth = exp( -dz * dz );

			const float3 tapN = gtao_detail::safeNormalize( float3( texNormalRough.read( fc ).xyz ) );
			const float nd = saturate( dot( centerN, tapN ) );
			const float nd2 = nd * nd;
			const float wNorm = nd2 * nd2 * nd2 * nd2; // pow(nd, 8)

			const float w = max( wx * wy, 1e-4f ) * wDepth * wNorm;
			const half4 g = texGtaoHalf.read( hc );
			const float3 bent = gtao_detail::decodeOctUnorm( float2( g.rg ) );
			aoSum += float( g.b ) * w;
			specSum += float( g.a ) * w;
			bentSum += bent * w;
			wSum += w;
		}
	}

	if ( wSum > 1e-5f ) {
		const float invW = 1.0f / wSum;
		const float3 bentOut =
			( dot( bentSum, bentSum ) > 1e-8f ) ? gtao_detail::safeNormalize( bentSum ) : centerN;
		const float2 bentOct = gtao_detail::encodeOctUnorm( bentOut );
		outGtaoFull.write( half4( half( bentOct.x ), half( bentOct.y ), half( saturate( aoSum * invW ) ),
								  half( saturate( specSum * invW ) ) ),
						   gid );
	} else {
		const uint2 nearHc = uint2( clamp( int2( round( hPos ) ), int2( 0 ), halfMax ) );
		outGtaoFull.write( texGtaoHalf.read( nearHc ), gid );
	}
}

// ============================================================================
// 2. 4-Step Fine Screen-Space Contact Micro-Shadows (R8Unorm, 1 B/px!)
//    Grounds boots, cobble seams, cloth folds, and facial crevices toward key light.
// ============================================================================
kernel void contactMicroShadowKernel( uint2 gid [[thread_position_in_grid]],
									  constant GtaoTemporalUniforms& u [[buffer( 0 )]],
									  texture2d<float, access::read> texDepth [[texture( 0 )]],
									  texture2d<half, access::read> texNormalRough [[texture( 1 )]],
									  texture2d<half, access::write> outContactShadow [[texture( 2 )]] ) {
	const uint width = uint( u.viewportInternalDisplay.x );
	const uint height = uint( u.viewportInternalDisplay.y );
	if ( gid.x >= width || gid.y >= height ) {
		return;
	}
	if ( ( u.flagsHistory & kGtaoFlagContactShadow ) == 0u ) {
		outContactShadow.write( half4( 1.0h ), gid );
		return;
	}

	const float depth = texDepth.read( gid ).r;
	if ( depth <= 1e-6f ) {
		outContactShadow.write( half4( 1.0h ), gid );
		return;
	}

	const float2 fullSize = u.viewportInternalDisplay.xy;
	const float2 uv = ( float2( gid ) + 0.5f ) / fullSize;
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
	const float3 N = gtao_detail::safeNormalize( float3( texNormalRough.read( gid ).xyz ) );
	const float3 L = gtao_detail::safeNormalize( u.keyLightDirIntensity.xyz );

	if ( dot( N, L ) <= 0.01f ) {
		outContactShadow.write( half4( 0.0h ), gid );
		return;
	}

	const float rayLenCm = max( u.contactShadowParams.x, 2.0f );
	const float thicknessCm = max( u.contactShadowParams.y, 0.5f );
	const float biasCm = max( u.contactShadowParams.z, 0.1f );
	const float strength = saturate( u.contactShadowParams.w );

	const float3 rayStart = worldPos + N * biasCm;
	const float3 rayEnd = rayStart + L * rayLenCm;
	const float4 clip0 = u.viewProj * float4( rayStart, 1.0f );
	const float4 clip1 = u.viewProj * float4( rayEnd, 1.0f );
	if ( clip0.w <= 1e-4f || clip1.w <= 1e-4f ) {
		outContactShadow.write( half4( 1.0h ), gid );
		return;
	}

	const float3 ss0 = float3( 0.5f + 0.5f * clip0.x / clip0.w, 0.5f - 0.5f * clip0.y / clip0.w, clip0.z / clip0.w );
	const float3 ss1 = float3( 0.5f + 0.5f * clip1.x / clip1.w, 0.5f - 0.5f * clip1.y / clip1.w, clip1.z / clip1.w );
	const float3 delta = ss1 - ss0;

	const uint steps = max( u.contactSteps * 2u, 8u );
	const float jitter = gtao_detail::spatioTemporalNoise2( gid, u.froxelDimsFrame.w ).x;
	const int2 maxCoord = int2( int( width ) - 1, int( height ) - 1 );
	const float invSteps = 1.0f / float( steps );

	float occlusion = 0.0f;
	for ( uint s = 0u; s < steps; ++s ) {
		// Mildly quadratic step progression concentrates precision near contact creases while covering full ray.
		const float uStep = ( float( s ) + 0.25f + 0.65f * jitter ) * invSteps;
		const float t = mix( uStep, uStep * uStep, 0.30f );
		const float3 curr = ss0 + delta * t;
		if ( any( curr.xy < float2( 0.0f ) ) || any( curr.xy > float2( 1.0f ) ) || curr.z <= 1e-6f ) {
			break;
		}
		const uint2 q = uint2( clamp( int2( curr.xy * fullSize ), int2( 0 ), maxCoord ) );
		const float sampleZ = texDepth.read( q ).r;
		if ( sampleZ <= 1e-6f ) {
			continue;
		}
		const float rayLin =
			gtao_detail::reversedZToLinearCm( curr.z, u.cameraPosNearCm.w, u.cameraForwardFarCm.w );
		const float surfLin =
			gtao_detail::reversedZToLinearCm( sampleZ, u.cameraPosNearCm.w, u.cameraForwardFarCm.w );
		const float diff = rayLin - surfLin;
		if ( diff > biasCm && diff < thicknessCm ) {
			const float softEnter = smoothstep( biasCm, biasCm + min( biasCm, thicknessCm * 0.15f ), diff );
			const float softExit = 1.0f - smoothstep( thicknessCm * 0.75f, thicknessCm, diff );
			const float edgeFade = 1.0f - smoothstep( 0.72f, 1.0f, t );
			occlusion = max( occlusion, softEnter * softExit * edgeFade );
		}
	}

	const float vis = saturate( 1.0f - occlusion * strength );
	outContactShadow.write( half4( half( vis ), 0.0h, 0.0h, 1.0h ), gid );
}

// ============================================================================
// 3a. Reactive Mask Builder (R8Unorm, 1 B/px at internal res)
//     Flags thin hair strands, rain streaks, moving water reflections & particles
//     plus high-frequency specular temporal jumps with 3x3 max dilation!
// ============================================================================
kernel void tsrReactiveMaskKernel( uint2 gid [[thread_position_in_grid]],
								   constant GtaoTemporalUniforms& u [[buffer( 0 )]],
								   texture2d<half, access::read> texCurrentColor [[texture( 0 )]],
								   texture2d<half, access::read> texReactiveHints [[texture( 1 )]], // r=hair/alpha, g=rain/particle, b=wetSpec
								   texture2d<half, access::read> texMotionUv [[texture( 2 )]],
								   texture2d<half> texPrevDisplay [[texture( 3 )]],
								   texture2d<half, access::write> outReactiveMask [[texture( 4 )]] ) {
	const uint w = uint( u.viewportInternalDisplay.x );
	const uint h = uint( u.viewportInternalDisplay.y );
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const int2 maxCoord = int2( int( w ) - 1, int( h ) - 1 );

	// 3x3 max dilation over explicit reactive flags (hair, rain streaks, alpha cutouts, wet reflections).
	float maxReactive = 0.0f;
	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const uint2 q = uint2( clamp( int2( gid ) + int2( dx, dy ), int2( 0 ), maxCoord ) );
			const half4 hints = texReactiveHints.read( q );
			const float hVal = max( float( hints.r ), max( float( hints.g ), float( hints.b ) * 0.85f ) );
			const float radial = ( dx == 0 && dy == 0 ) ? 1.0f : 0.85f;
			maxReactive = max( maxReactive, hVal * radial );
		}
	}

	// Automatic specular/luminance temporal discontinuity detector (catches unflagged bright moving glints!).
	if ( ( u.flagsHistory & ( 1u << 16 ) ) != 0u ) {
		constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );
		const float2 uv = ( float2( gid ) + 0.5f ) / u.viewportInternalDisplay.xy;
		const float2 mot = float2( texMotionUv.read( gid ).rg );
		const float2 prevUv = uv + mot;
		if ( all( prevUv >= float2( 0.0f ) ) && all( prevUv <= float2( 1.0f ) ) ) {
			const float curL = gtao_detail::lumaFloat( float3( texCurrentColor.read( gid ).rgb ) );
			const float prevL = gtao_detail::lumaFloat( float3( texPrevDisplay.sample( linearClamp, prevUv ).rgb ) );
			const float relDiff = abs( curL - prevL ) / max( max( curL, prevL ), 0.25f );
			const float speedPx = length( mot * u.viewportInternalDisplay.zw );
			const float autoReact = saturate( ( relDiff - 0.45f ) * 1.6f ) * saturate( speedPx * 0.5f );
			maxReactive = max( maxReactive, autoReact );
		}
	}

	outReactiveMask.write( half4( half( saturate( maxReactive ) ), 0.0h, 0.0h, 1.0h ), gid );
}

// ============================================================================
// 3b. Reactive-Masked Temporal Super-Resolution (TSR -> RG11B10Float Display)
//     Closest-depth velocity dilation + 5-tap Catmull-Rom bicubic history +
//     Karis-YCoCg variance AABB ray-clipping + Reactive Mask ghosting suppression!
// ============================================================================
kernel void tsrReactiveResolveKernel( uint2 gid [[thread_position_in_grid]],
									  constant GtaoTemporalUniforms& u [[buffer( 0 )]],
									  texture2d<half> texCurrentColor [[texture( 0 )]],
									  texture2d<float, access::read> texDepth [[texture( 1 )]],
									  texture2d<half, access::read> texMotionUv [[texture( 2 )]],
									  texture2d<half> texReactiveMask [[texture( 3 )]],
									  texture2d<half> texPrevHistory [[texture( 4 )]],
									  texture2d<half, access::write> outDisplayHistory [[texture( 5 )]] ) {
	const uint dispW = uint( u.viewportInternalDisplay.z );
	const uint dispH = uint( u.viewportInternalDisplay.w );
	if ( gid.x >= dispW || gid.y >= dispH ) {
		return;
	}

	constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );
	const float2 intSize = u.viewportInternalDisplay.xy;
	const float2 dispSize = u.viewportInternalDisplay.zw;
	const float2 uv = ( float2( gid ) + 0.5f ) / dispSize;

	// Unjittered current sample UV for crisp super-resolution reconstruction.
	const float2 unjitterUv = saturate( uv - u.tsrJitterParams.xy / intSize );
	const int2 intMax = int2( int( intSize.x ) - 1, int( intSize.y ) - 1 );
	const int2 baseIntCoord = clamp( int2( unjitterUv * intSize ), int2( 0 ), intMax );

	// 3x3 Karis-YCoCg neighborhood statistics + closest-depth velocity dilation (reversed-Z: max Z = closest!).
	float bestDepth = -1.0f;
	uint2 closestCoord = uint2( baseIntCoord );
	float3 m1 = float3( 0.0f );
	float3 m2 = float3( 0.0f );
	float3 minY = float3( 1e30f );
	float3 maxY = float3( -1e30f );
	float maxNeighKarisLuma = 0.0f;
	float3 currentSum = float3( 0.0f );
	float currentWSum = 0.0f;

	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const uint2 q = uint2( clamp( baseIntCoord + int2( dx, dy ), int2( 0 ), intMax ) );
			const float z = texDepth.read( q ).r;
			if ( z > bestDepth ) {
				bestDepth = z;
				closestCoord = q;
			}
			const float3 rgb = gtao_detail::sanitizeHdr( float3( texCurrentColor.read( q ).rgb ) );
			const float3 kRgb = gtao_detail::karisCompress( rgb );
			maxNeighKarisLuma = max( maxNeighKarisLuma, gtao_detail::lumaFloat( kRgb ) );
			const float3 ycc = gtao_detail::rgbToYCoCg( kRgb );
			m1 += ycc;
			m2 += ycc * ycc;
			minY = min( minY, ycc );
			maxY = max( maxY, ycc );

			// Sharp sub-pixel Gaussian reconstruction (preserves thin specular highlights & hair strands!).
			const float2 sampleCenterPx = float2( q ) + 0.5f;
			const float2 dPx = ( unjitterUv * intSize ) - sampleCenterPx;
			const float w = exp( -4.0f * dot( dPx, dPx ) );
			currentSum += rgb * w;
			currentWSum += w;
		}
	}

	const float3 currRgb = gtao_detail::sanitizeHdr( currentSum / max( currentWSum, 1e-5f ) );
	const bool historyValid = ( ( u.flagsHistory & ( 1u << 16 ) ) != 0u );
	if ( !historyValid || ( u.flagsHistory & kGtaoFlagReactiveTsr ) == 0u ) {
		outDisplayHistory.write( half4( half3( currRgb ), 1.0h ), gid );
		return;
	}

	const float reactive = saturate( float( texReactiveMask.sample( linearClamp, uv ).r ) );
	const float2 motionUv = float2( texMotionUv.read( closestCoord ).rg );
	const float2 prevUv = uv + motionUv;

	float3 resolvedRgb = currRgb;
	if ( all( prevUv >= float2( 0.0f ) ) && all( prevUv <= float2( 1.0f ) ) ) {
		const float3 histKaris = gtao_detail::sampleCatmullRom5Karis( texPrevHistory, prevUv, dispSize );
		const float3 histYcc = gtao_detail::rgbToYCoCg( histKaris );

		const float3 mu = m1 * ( 1.0f / 9.0f );
		const float3 sigma = sqrt( max( float3( 0.0f ), m2 * ( 1.0f / 9.0f ) - mu * mu ) );
		// Reactive pixels tighten the variance AABB sharply AND suppress history weight!
		const float gamma = mix( u.tsrParams.z, 0.50f, reactive );
		const float3 aabbMin = max( minY, mu - gamma * sigma );
		const float3 aabbMax = min( maxY, mu + gamma * sigma );
		const float3 clippedYcc = gtao_detail::clipToAabb( histYcc, aabbMin, aabbMax );
		float3 clippedKaris = gtao_detail::yCoCgToRgb( clippedYcc );
		const float clippedLuma = gtao_detail::lumaFloat( clippedKaris );
		const float capNeighLuma = min( maxNeighKarisLuma, 0.9995f );
		if ( clippedLuma > capNeighLuma && clippedLuma > 1e-6f ) {
			clippedKaris *= ( capNeighLuma / clippedLuma );
		}
		const float3 rawDecomp = gtao_detail::karisDecompress( clippedKaris );
		const float3 clippedHist =
			all( isfinite( rawDecomp ) ) ? clamp( rawDecomp, float3( 0.0f ), float3( 65000.0f ) ) : currRgb;

		const float speedPx = length( motionUv * dispSize );
		const float motionAtten = 1.0f / ( 1.0f + speedPx * max( u.tsrParams.w, 0.0f ) );
		const float reactiveKeep = 1.0f - reactive * saturate( u.tsrParams.y );
		const float histWeight = clamp( u.tsrParams.x * motionAtten * reactiveKeep, 0.0f, 0.95f );

		resolvedRgb = mix( currRgb, clippedHist, histWeight );
	}

	outDisplayHistory.write( half4( half3( gtao_detail::sanitizeHdr( resolvedRgb ) ), 1.0h ), gid );
}

// ============================================================================
// 4a. Cloud-Shadow -> Froxel Volumetric God-Rays (Single-Pass Fused Z-Sweep!)
//     Projects 2D sky cloud-shadow transmittance directly into 3D froxel
//     scattering grid with Henyey-Greenstein Mie phase & analytical transmittance!
// ============================================================================
kernel void cloudGodRayFroxelKernel( uint2 gid [[thread_position_in_grid]],
									 constant GtaoTemporalUniforms& u [[buffer( 0 )]],
									 texture2d<half> texCloudShadowMap [[texture( 0 )]],
									 texture3d<half, access::write> outFroxelGrid [[texture( 1 )]] ) {
	const uint dimX = u.froxelDimsFrame.x;
	const uint dimY = u.froxelDimsFrame.y;
	const uint dimZ = u.froxelDimsFrame.z;
	if ( gid.x >= dimX || gid.y >= dimY ) {
		return;
	}

	constexpr sampler cloudSampler( filter::linear, address::repeat );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( dimX ), float( dimY ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );

	// World-space view ray per unit forward depth z_view.
	const float3 rayPerCmZ = u.cameraForwardFarCm.xyz + u.cameraRightTanX.xyz * ( ndc.x * u.cameraRightTanX.w ) +
							 u.cameraUpTanY.xyz * ( ndc.y * u.cameraUpTanY.w );
	const float rayScale = length( rayPerCmZ );
	const float3 rayDir = rayPerCmZ / max( rayScale, 1e-6f );

	const float3 sunDir = gtao_detail::safeNormalize( u.keyLightDirIntensity.xyz );
	const float cosTheta = dot( rayDir, sunDir );
	const float phase = 0.85f * gtao_detail::henyeyGreenstein( cosTheta, clamp( u.fogScatterParams.w, -0.95f, 0.95f ) ) +
						0.15f * gtao_detail::henyeyGreenstein( cosTheta, -0.25f );

	const float nearCm = max( u.froxelDepthParams.x, 2.0f );
	const float farCm = max( u.froxelDepthParams.y, nearCm + 10.0f );
	const float zRatio = farCm / nearCm;
	const float invDimZ = 1.0f / float( max( dimZ, 1u ) );
	const float invSunZ = 1.0f / max( sunDir.z, 0.08f );

	const float baseDensity = max( u.fogScatterParams.x, 0.0f );
	const float heightFalloff = max( u.fogScatterParams.y, 0.0f );
	const float fogBaseZ = u.fogScatterParams.z;
	const float3 sunRad = u.keyLightColorAmbient.rgb * u.keyLightDirIntensity.w;
	const float3 ambientRad = u.keyLightColorAmbient.rgb * u.keyLightColorAmbient.w;

	float3 accumLight = float3( 0.0f );
	float accumTrans = 1.0f;
	const bool enabled = ( ( u.flagsHistory & kGtaoFlagCloudGodRays ) != 0u );
	const float2 froxNoise = gtao_detail::spatioTemporalNoise2( gid, u.froxelDimsFrame.w );

	for ( uint fz = 0u; fz < dimZ; ++fz ) {
		if ( !enabled ) {
			outFroxelGrid.write( half4( 0.0h, 0.0h, 0.0h, 1.0h ), uint3( gid.x, gid.y, fz ) );
			continue;
		}
		const float z0 = nearCm * powr( zRatio, float( fz ) * invDimZ );
		const float z1 = nearCm * powr( zRatio, float( fz + 1u ) * invDimZ );
		// Blue-noise + golden-ratio R1 Z-jitter inside [z0, z1] eliminates volumetric slice banding!
		const float zJit = fract( froxNoise.x + float( fz ) * 0.61803398875f );
		const float zSample = mix( z0, z1, 0.15f + 0.70f * zJit );
		const float stepM = ( z1 - z0 ) * rayScale * 0.01f;

		const float3 worldPos = u.cameraPosNearCm.xyz + rayPerCmZ * zSample;

		// Project froxel world point along sun ray onto 2D sky cloud shadow deck!
		const float dzCloud = max( u.cloudPlaneParams.w - worldPos.z, 0.0f );
		const float2 cloudWorldXY = worldPos.xy + sunDir.xy * ( dzCloud * invSunZ );
		const float2 cloudUv = ( cloudWorldXY - u.cloudPlaneParams.xy ) * u.cloudPlaneParams.z;
		const float cloudTrans = saturate( float( texCloudShadowMap.sample( cloudSampler, cloudUv ).r ) );

		const float heightAboveBaseM = max( worldPos.z - fogBaseZ, 0.0f ) * 0.01f;
		const float sigmaT = baseDensity * exp( -heightAboveBaseM * heightFalloff );
		const float3 inScatter = sigmaT * ( sunRad * ( cloudTrans * phase ) + ambientRad * kGtaoInvFourPi );

		const float sliceTrans = exp( -sigmaT * stepM );
		const float3 sliceInteg =
			( sigmaT > 1e-6f ) ? ( inScatter * ( 1.0f - sliceTrans ) / sigmaT ) : ( inScatter * stepM );

		accumLight += accumTrans * sliceInteg;
		accumTrans *= sliceTrans;

		outFroxelGrid.write( half4( half3( min( accumLight, float3( 65000.0f ) ) ), half( saturate( accumTrans ) ) ),
							 uint3( gid.x, gid.y, fz ) );
	}
}

// ============================================================================
// 4b. Volumetric God-Ray Froxel Composite Helper (Single 3D Trilinear Lookup)
// ============================================================================
kernel void cloudGodRayCompositeKernel( uint2 gid [[thread_position_in_grid]],
										constant GtaoTemporalUniforms& u [[buffer( 0 )]],
										texture2d<float, access::read> texDepth [[texture( 0 )]],
										texture2d<half, access::read> texSceneIn [[texture( 1 )]],
										texture3d<half> texFroxelGrid [[texture( 2 )]],
										texture2d<half, access::write> outSceneHdr [[texture( 3 )]] ) {
	const uint width = uint( u.viewportInternalDisplay.x );
	const uint height = uint( u.viewportInternalDisplay.y );
	if ( gid.x >= width || gid.y >= height ) {
		return;
	}
	const half4 base = texSceneIn.read( gid );
	const float depth = texDepth.read( gid ).r;
	const float linCm = ( depth > 1e-6f )
							? gtao_detail::reversedZToLinearCm( depth, u.cameraPosNearCm.w, u.cameraForwardFarCm.w )
							: u.froxelDepthParams.y;

	const float2 uv = ( float2( gid ) + 0.5f ) / u.viewportInternalDisplay.xy;
	const float clampedCm = clamp( linCm, u.froxelDepthParams.x, u.froxelDepthParams.y );
	const float wSlice = saturate( ( log( clampedCm ) * u.froxelDepthParams.z + u.froxelDepthParams.w ) /
								   float( max( u.froxelDimsFrame.z, 1u ) ) );

	constexpr sampler froxSampler( filter::linear, address::clamp_to_edge );
	const half4 vol = texFroxelGrid.sample( froxSampler, float3( uv, wSlice ) );
	const half3 outRgb = max( half3( 0.0h ), base.rgb * vol.a + vol.rgb );
	outSceneHdr.write( half4( outRgb, base.a ), gid );
}
