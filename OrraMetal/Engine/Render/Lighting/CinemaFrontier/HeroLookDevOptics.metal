// ============================================================================
// Feature-Film Hero Corneal Refraction Caustics (Exact Snell IOR = 1.376),
// Anatomical Limbal Ring, Sclera Subsurface Scatter & Art-Directable
// 64-Bit Light-Linked Eye Catchlights (Metal 3.1 Compute Kernel)
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_HERO_LOOK_DEV_OPTICS_H
#include "HeroLookDevOptics.h"
#endif

using namespace metal;
using namespace engine::render::lighting::cinema_frontier;

namespace optics_detail {

// Evaluate crisp corneal / wet-conjunctiva Fresnel specular catchlight for a single EyeLightGpu.
inline float3 evalCatchlightSpecular( float3 N, float3 V, EyeLightGpu light, float corneaF0, float roughness,
									  thread float& outFresnelF ) {
	const float ndv = clamp( dot( N, V ), 1e-4f, 1.0f );
	const float3 R = reflect( -V, N );
	const float3 L = normalize( light.dirToLightAngularRad.xyz );
	const float angRad = max( light.dirToLightAngularRad.w, 0.012f );
	const float softRad = max( light.catchlightParams.z, roughness * 1.5f );
	const float gain = max( light.catchlightParams.x, 0.0f );
	const uint32_t shape = light.metaAndChannels.x & 0xFFu;

	const float F = hloFresnelSchlick( ndv, corneaF0 );
	outFresnelF = F;

	float shapeResponse = 0.0f;
	if ( shape == kEyeLightDirectional ) {
		const float3 hSum = V + L;
		const float hLenSq = dot( hSum, hSum );
		const float3 H = ( hLenSq > 1e-10f ) ? ( hSum * rsqrt( hLenSq ) ) : N;
		const float ndh = clamp( dot( N, H ), 0.0f, 1.0f );
		const float alpha = clamp( roughness * roughness, 0.0002f, 1.0f );
		const float a2 = alpha * alpha;
		const float dDen = ndh * ndh * ( a2 - 1.0f ) + 1.0f;
		const float D = a2 / ( kHloPi * dDen * dDen + 1e-7f );
		const float ndl = max( dot( N, L ), 0.0f );
		// Normalize GGX lobe with grazing visibility for crisp specular glint
		shapeResponse = D * ndl * 0.25f;
	} else if ( shape == kEyeLightRectCard || shape == kEyeLightLedDomePanel ) {
		const float cosRL = dot( R, L );
		if ( cosRL > 0.0f ) {
			const float3 T = normalize( light.tangentHalfW.xyz );
			const float3 B = normalize( light.bitangentHalfH.xyz );
			const float gx = atan2( dot( R, T ), cosRL );
			const float gy = atan2( dot( R, B ), cosRL );
			const float hw = max( light.tangentHalfW.w, 0.015f );
			const float hh = max( light.bitangentHalfH.w, 0.015f );
			const float edge = max( softRad, 0.008f );
			const float mx = 1.0f - smoothstep( max( hw - edge, 0.0f ), hw + edge, fabs( gx ) );
			const float my = 1.0f - smoothstep( max( hh - edge, 0.0f ), hh + edge, fabs( gy ) );
			// Curved LED dome panel has subtle luminance dome rolloff across width
			const float domeMod =
				( shape == kEyeLightLedDomePanel ) ? ( 0.85f + 0.15f * cos( gx / hw ) ) : 1.0f;
			shapeResponse = mx * my * domeMod * 8.0f;
		}
	} else if ( shape == kEyeLightRingLight ) {
		const float cosRL = clamp( dot( R, L ), -1.0f, 1.0f );
		const float theta = acos( cosRL );
		const float rOuter = angRad;
		const float rInner = rOuter * clamp( light.catchlightParams.y, 0.15f, 0.92f );
		const float edge = max( softRad, 0.008f );
		const float outerMask = 1.0f - smoothstep( max( rOuter - edge, 0.0f ), rOuter + edge, theta );
		const float innerMask = smoothstep( max( rInner - edge, 0.0f ), rInner + edge, theta );
		shapeResponse = outerMask * innerMask * 8.5f;
	}

	return light.colorIntensity.rgb * ( max( light.colorIntensity.w, 0.0f ) * gain * F * shapeResponse );
}

// Procedural radial iris stroma fibers + collarette ring albedo model.
inline float3 evalIrisStromaAlbedo( float2 irisXyMm, float pupilRadiusMm, float irisRadiusMm, float3 outerRgb,
									float3 innerRgb, float collaretteFrac, float fiberStrength,
									float limbalWidthMm, float limbalDarkening, bool enableLimbal,
									thread float& outLimbalFactor, thread float& outPupilMask ) {
	const float r = length( irisXyMm );
	const float phi = atan2( irisXyMm.y, irisXyMm.x );

	// Optical black pupil with crisp biological iris margin (~0.14 mm transition)
	outPupilMask = smoothstep( pupilRadiusMm - 0.08f, pupilRadiusMm + 0.10f, r );

	const float radialT =
		clamp( ( r - pupilRadiusMm ) / max( irisRadiusMm - pupilRadiusMm, 0.5f ), 0.0f, 1.0f );
	const float colFrac = clamp( collaretteFrac > 0.05f ? collaretteFrac : 0.45f, 0.15f, 0.85f );

	// Radial fibrous crypts + concentric Fuchs crypt modulation
	const float fibers = 0.55f * sin( phi * 34.0f + 0.4f * sin( radialT * 10.0f ) ) +
						 0.30f * cos( phi * 61.0f - radialT * 5.0f ) +
						 0.15f * sin( phi * 19.0f + radialT * 7.0f );
	const float colDelta = ( radialT - colFrac ) / 0.11f;
	const float collarettePeak = exp( -( colDelta * colDelta ) );

	float3 baseRgb = mix( innerRgb, outerRgb, smoothstep( 0.12f, 0.72f, radialT ) );
	const float fAmp = clamp( fiberStrength, 0.0f, 1.0f );
	baseRgb *= ( 1.0f + fAmp * ( 0.18f * fibers + 0.14f * collarettePeak ) );

	// Anatomical limbal ring darkening along the corneal-scleral border
	outLimbalFactor = 1.0f;
	if ( enableLimbal ) {
		const float lw = max( limbalWidthMm, 0.15f );
		const float distToLimbus = fabs( r - ( irisRadiusMm - 0.35f * lw ) );
		const float limDelta = distToLimbus / ( 0.55f * lw );
		const float ringProfile = exp( -( limDelta * limDelta ) );
		const float edgeDark = clamp( limbalDarkening, 0.0f, 0.95f );
		outLimbalFactor = 1.0f - edgeDark * ringProfile * ( 0.92f + 0.08f * sin( phi * 24.0f ) );
		baseRgb *= outLimbalFactor;
	}

	return max( baseRgb * outPupilMask, float3( 0.0f ) );
}

// Refract view ray through convex anterior corneal dome onto recessed iris plane (view parallax).
inline float2 refractViewToIris( float2 corneaXyMm, float3 viewDir, float corneaIor, float corneaRadiusMm,
								 float acdMm, float irisRadiusMm, float concavityMm ) {
	float zDome = 0.0f;
	float3 nC = float3( 0.0f, 0.0f, 1.0f );
	hloCorneaDomeGeometry( corneaXyMm, corneaRadiusMm, acdMm, zDome, nC );
	const float cosI = clamp( dot( viewDir, nC ), 0.05f, 1.0f );
	const float eta = 1.0f / max( corneaIor, 1.0f );
	const float sinT2 = eta * eta * ( 1.0f - cosI * cosI );
	const float cosT = sqrt( max( 1.0f - sinT2, 1e-4f ) );
	const float k = eta * cosI - cosT;
	const float3 tRay = normalize( -eta * viewDir + k * nC );
	if ( tRay.z >= -0.05f ) {
		return corneaXyMm;
	}
	const float t0 = ( 0.0f - zDome ) / tRay.z;
	const float2 xy0 = corneaXyMm + tRay.xy * t0;
	float zIris = 0.0f;
	float3 unusedN = float3( 0.0f, 0.0f, 1.0f );
	hloConcaveIrisGeometry( xy0, irisRadiusMm, concavityMm, zIris, unusedN );
	const float t1 = ( zIris - zDome ) / tRay.z;
	return corneaXyMm + tRay.xy * t1;
}

} // namespace optics_detail

// ============================================================================
// Kernel: Feature-Film Hero Corneal Refraction Caustics, Limbal Ring,
//         Sclera Subsurface Scatter & 64-Bit Light-Linked Eye Catchlights
// ============================================================================
kernel void heroLookDevOpticsEvalKernel( constant HeroEyeUniforms& u [[buffer( 0 )]],
										 device const EyeLightGpu* lights [[buffer( 1 )]],
										 device const HeroEyeQuery* queries [[buffer( 2 )]],
										 device HeroEyeResult* results [[buffer( 3 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.countsFlags.y ) {
		return;
	}
	HeroEyeResult out{};
	const uint32_t optFlags = u.countsFlags.w;
	if ( ( optFlags & kEyeOpticsEnabled ) == 0u ) {
		results[gid] = out;
		return;
	}

	const HeroEyeQuery q = queries[gid];
	const uint32_t qFlags = q.channelMaskFlags.z;
	const uint32_t lightCount = u.countsFlags.x;

	const float corneaIor = max( u.corneaOptics.x, 1.0f );
	const float corneaF0 = clamp( u.corneaOptics.y, 0.001f, 0.25f );
	const float corneaRadiusMm = max( u.corneaOptics.z, 2.0f );
	const float eyeballRadiusMm = max( u.corneaOptics.w, corneaRadiusMm + 1.0f );
	const float irisRadiusMm = max( u.irisAnatomy.x, 1.0f );
	const float acdMm = max( u.irisAnatomy.y, 0.5f );
	const float concavityMm = max( u.irisAnatomy.z, 0.0f );
	const float pupilRadiusMm = ( q.localPosPupilMm.z > 0.05f ) ? q.localPosPupilMm.z : u.irisAnatomy.w;
	const float limbalWidthMm = u.limbalCaustic.x;
	const float limbalDark = u.limbalCaustic.y;
	const float causticGain = max( u.limbalCaustic.z, 0.0f );
	const float jacClamp = max( u.limbalCaustic.w, 0.05f );
	const float corneaRough = ( q.viewDirEyeLocal.w > 0.002f ) ? q.viewDirEyeLocal.w : u.corneaAndSclera.x;
	const float scleraWrap = clamp( u.corneaAndSclera.y, 0.0f, 1.0f );
	const float scleraRough = max( u.corneaAndSclera.z, 0.02f );
	const uint32_t newtonIters = max( u.countsFlags.z, 3u );
	const float3 V = normalize( q.viewDirEyeLocal.xyz );

	// Path A: Unlinked Non-Eye Surface (e.g. skin/background) to prove strict 64-bit Light Linking isolation!
	if ( ( qFlags & kEyeQueryFlagNonEyeSurface ) != 0u ) {
		const float3 N = normalize( q.nonEyeNormalMeta.xyz );
		const float f0Surf = ( q.nonEyeNormalMeta.w > 0.0f ) ? q.nonEyeNormalMeta.w : 0.04f;
		float3 diffSum = float3( 0.0f );
		float3 catchSum = float3( 0.0f );
		for ( uint32_t i = 0u; i < lightCount; ++i ) {
			const EyeLightGpu l = lights[i];
			if ( !hloChannelMasksOverlap( l.metaAndChannels.y, l.metaAndChannels.z, q.channelMaskFlags.x,
										  q.channelMaskFlags.y ) ) {
				continue;
			}
			const uint32_t lFlags = l.metaAndChannels.x >> 8u;
			const float3 L = normalize( l.dirToLightAngularRad.xyz );
			if ( ( lFlags & kEyeLightFlagCatchlightOnly ) == 0u ) {
				diffSum += q.scleraAlbedoNrmX.rgb * l.colorIntensity.rgb *
						   ( max( l.colorIntensity.w, 0.0f ) * max( dot( N, L ), 0.0f ) * kHloInvPi );
			}
			if ( ( lFlags & kEyeLightFlagIlluminatesCatchlight ) != 0u &&
				 ( optFlags & kEyeOpticsCatchlights ) != 0u ) {
				float fres = 0.0f;
				catchSum += optics_detail::evalCatchlightSpecular( N, V, l, f0Surf, 0.25f, fres );
			}
		}
		out.scleraSssRgb = float4( diffSum, 1.0f );
		out.catchlightRgb = float4( catchSum, 0.0f );
		out.totalRgb = float4( diffSum + catchSum, 4.0f );
		results[gid] = out;
		return;
	}

	const float2 xyMm = q.localPosPupilMm.xy;
	const float rMm = length( xyMm );

	// Smooth anatomical corneal-to-scleral transition zone across limbus
	const float corneaMask = 1.0f - smoothstep( irisRadiusMm - 0.15f, irisRadiusMm + 0.25f, rMm );

	// 1. Corneal Dome + Recessed Iris Stroma + Snell Caustics
	float3 irisRgb = float3( 0.0f );
	float3 corneaCatchRgb = float3( 0.0f );
	float causticFactorDiag = 0.0f;
	float limbalFactorDiag = 1.0f;
	float corneaFresnelDiag = 0.0f;
	float pupilMaskDiag = 1.0f;

	if ( corneaMask > 1e-4f ) {
		float zDome = 0.0f;
		float3 nCornea = float3( 0.0f, 0.0f, 1.0f );
		hloCorneaDomeGeometry( xyMm, corneaRadiusMm, acdMm, zDome, nCornea );

		const bool directProbe = ( qFlags & kEyeQueryFlagDirectIrisProbe ) != 0u;
		const bool flatLambert = ( ( optFlags & kEyeOpticsFlatLambertianControl ) != 0u ) ||
								 ( ( qFlags & kEyeQueryFlagFlatLambertian ) != 0u );

		float2 irisXy = xyMm;
		if ( !directProbe && !flatLambert && ( optFlags & kEyeOpticsViewParallax ) != 0u ) {
			irisXy = optics_detail::refractViewToIris( xyMm, V, corneaIor, corneaRadiusMm, acdMm, irisRadiusMm,
													   concavityMm );
		}

		const float3 irisAlbedo = optics_detail::evalIrisStromaAlbedo(
			irisXy, pupilRadiusMm, irisRadiusMm, q.irisOuterRgb.rgb, q.irisInnerRgb.rgb, q.irisOuterRgb.w,
			q.irisInnerRgb.w, limbalWidthMm, limbalDark, ( optFlags & kEyeOpticsLimbalRing ) != 0u,
			limbalFactorDiag, pupilMaskDiag );

		const float ndvCornea = clamp( dot( nCornea, V ), 0.02f, 1.0f );
		const float fresnelView = hloFresnelSchlick( ndvCornea, corneaF0 );
		corneaFresnelDiag = fresnelView;
		const float viewTransmit = 1.0f - fresnelView;

		for ( uint32_t i = 0u; i < lightCount; ++i ) {
			const EyeLightGpu l = lights[i];
			if ( !hloChannelMasksOverlap( l.metaAndChannels.y, l.metaAndChannels.z, q.channelMaskFlags.x,
										  q.channelMaskFlags.y ) ) {
				continue;
			}
			const uint32_t lFlags = l.metaAndChannels.x >> 8u;
			const float3 L = normalize( l.dirToLightAngularRad.xyz );

			// Iris illumination (Snell corneal refraction caustic vs flat Lambertian negative control)
			if ( ( lFlags & kEyeLightFlagIlluminatesIris ) != 0u &&
				 ( lFlags & kEyeLightFlagCatchlightOnly ) == 0u ) {
				float irrFactor = 0.0f;
				float rawFocus = 0.0f;
				if ( flatLambert || ( optFlags & kEyeOpticsCornealCaustics ) == 0u ) {
					// Negative control: convex sphere Lambertian without corneal refraction!
					irrFactor = max( dot( nCornea, L ), 0.0f );
					rawFocus = irrFactor;
				} else {
					irrFactor = hloSolveCornealIrisCaustic( irisXy, L, corneaIor, corneaF0, corneaRadiusMm,
															acdMm, irisRadiusMm, concavityMm, jacClamp,
															newtonIters, rawFocus ) *
								causticGain;
				}
				causticFactorDiag += rawFocus;
				// Add gentle internal aqueous-chamber bounce floor (~6%) so deep shadows stay organic
				const float chamberBounce = 0.05f * max( L.z + 0.35f, 0.0f ) * ( flatLambert ? 0.0f : 1.0f );
				irisRgb += irisAlbedo * l.colorIntensity.rgb *
						   ( max( l.colorIntensity.w, 0.0f ) * ( irrFactor + chamberBounce ) * viewTransmit *
							 kHloInvPi );
			}

			// Art-Directable Corneal Specular Catchlight (strictly light-linked!)
			if ( ( lFlags & kEyeLightFlagIlluminatesCatchlight ) != 0u &&
				 ( optFlags & kEyeOpticsCatchlights ) != 0u ) {
				float fOut = 0.0f;
				corneaCatchRgb +=
					optics_detail::evalCatchlightSpecular( nCornea, V, l, corneaF0, corneaRough, fOut );
			}
		}
		// Subtle ambient iris floor
		irisRgb += irisAlbedo * ( max( u.scleraSssTint.w, 0.0f ) * viewTransmit * kHloInvPi );
	}

	// 2. Sclera Subsurface Scatter + Wet Conjunctiva Specular
	float3 scleraRgb = float3( 0.0f );
	float3 scleraSpecRgb = float3( 0.0f );
	const float scleraMask = 1.0f - corneaMask;
	if ( scleraMask > 1e-4f ) {
		const float r2 = dot( xyMm, xyMm );
		const float rClamped2 = min( r2, eyeballRadiusMm * eyeballRadiusMm * 0.96f );
		const float dz = sqrt( max( eyeballRadiusMm * eyeballRadiusMm - rClamped2, 1e-4f ) );
		const float3 nSclera = normalize( float3( xyMm.x, xyMm.y, dz ) );
		const float3 scleraAlb = q.scleraAlbedoNrmX.rgb;
		const float3 sssTint = u.scleraSssTint.rgb;
		const bool enableSss = ( optFlags & kEyeOpticsScleraSss ) != 0u;

		for ( uint32_t i = 0u; i < lightCount; ++i ) {
			const EyeLightGpu l = lights[i];
			if ( !hloChannelMasksOverlap( l.metaAndChannels.y, l.metaAndChannels.z, q.channelMaskFlags.x,
										  q.channelMaskFlags.y ) ) {
				continue;
			}
			const uint32_t lFlags = l.metaAndChannels.x >> 8u;
			const float3 L = normalize( l.dirToLightAngularRad.xyz );

			if ( ( lFlags & kEyeLightFlagCatchlightOnly ) == 0u ) {
				const float ndl = dot( nSclera, L );
				const float directDiff = max( ndl, 0.0f );
				float3 diffTerm = scleraAlb * directDiff;
				if ( enableSss ) {
					// Pre-integrated warm vascular subsurface scatter wrap across terminator
					const float wrapped = clamp( ( ndl + scleraWrap ) / ( 1.0f + scleraWrap ), 0.0f, 1.0f );
					const float scatterBand = max( wrapped - directDiff, 0.0f );
					diffTerm = scleraAlb * ( directDiff + scatterBand * sssTint * 1.15f );
				}
				scleraRgb += diffTerm * l.colorIntensity.rgb * ( max( l.colorIntensity.w, 0.0f ) * kHloInvPi );
			}
			if ( ( lFlags & kEyeLightFlagIlluminatesCatchlight ) != 0u &&
				 ( optFlags & kEyeOpticsCatchlights ) != 0u ) {
				float fOut = 0.0f;
				scleraSpecRgb +=
					optics_detail::evalCatchlightSpecular( nSclera, V, l, 0.022f, scleraRough, fOut ) * 0.45f;
			}
		}
		scleraRgb += scleraAlb * ( max( u.scleraSssTint.w, 0.0f ) * kHloInvPi );
	}

	const float3 finalIris = irisRgb * corneaMask;
	const float3 finalSclera = scleraRgb * scleraMask;
	const float3 finalCatch = corneaCatchRgb * corneaMask + scleraSpecRgb * scleraMask;
	const float3 total = finalIris + finalSclera + finalCatch;

	float regionId = 3.0f; // sclera
	if ( corneaMask > 0.5f ) {
		if ( pupilMaskDiag < 0.5f ) {
			regionId = 0.0f; // pupil
		} else if ( limbalFactorDiag < 0.85f ) {
			regionId = 2.0f; // limbal ring
		} else {
			regionId = 1.0f; // iris stroma
		}
	}

	out.irisCausticRgb = float4( finalIris, causticFactorDiag );
	out.scleraSssRgb = float4( finalSclera, limbalFactorDiag );
	out.catchlightRgb = float4( finalCatch, corneaFresnelDiag );
	out.totalRgb = float4( total, regionId );
	results[gid] = out;
}
