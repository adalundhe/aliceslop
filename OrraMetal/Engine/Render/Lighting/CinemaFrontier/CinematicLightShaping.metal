// ============================================================================
// Physical Cinema Light Modifiers (Fresnel, Egg-Crate, Half-Double Scrim,
// Animated Branchaloris Cookie, Spectral Presets) & Deakins Multi-Scattering
// Anisotropic Mie Haze + 3D Ground Mist Banks + Drifting Airborne Dust Motes
// (Metal 3.1 Compute Kernels)
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_CINEMATIC_LIGHT_SHAPING_H
#include "CinematicLightShaping.h"
#endif

using namespace metal;
using namespace engine::render::lighting::cinema_frontier;

namespace shaping_detail {

inline float hash31( float3 p ) {
	float3 q = fract( p * 0.1031f );
	q += dot( q, q.yzx + 33.33f );
	return fract( ( q.x + q.y ) * q.z );
}

inline float3 hash33( float3 p ) {
	float3 q = fract( p * float3( 0.1031f, 0.1030f, 0.0973f ) );
	q += dot( q, q.yxz + 33.33f );
	return fract( ( q.xxy + q.yxx ) * q.zyx );
}

// Smooth 3D value noise for organic drifting 3D Ground Mist Banks.
inline float valueNoise3( float3 p ) {
	const float3 i = floor( p );
	const float3 f = fract( p );
	const float3 u = f * f * ( 3.0f - 2.0f * f );

	const float n000 = hash31( i + float3( 0.0f, 0.0f, 0.0f ) );
	const float n100 = hash31( i + float3( 1.0f, 0.0f, 0.0f ) );
	const float n010 = hash31( i + float3( 0.0f, 1.0f, 0.0f ) );
	const float n110 = hash31( i + float3( 1.0f, 1.0f, 0.0f ) );
	const float n001 = hash31( i + float3( 0.0f, 0.0f, 1.0f ) );
	const float n101 = hash31( i + float3( 1.0f, 0.0f, 1.0f ) );
	const float n011 = hash31( i + float3( 0.0f, 1.0f, 1.0f ) );
	const float n111 = hash31( i + float3( 1.0f, 1.0f, 1.0f ) );

	const float nx00 = mix( n000, n100, u.x );
	const float nx10 = mix( n010, n110, u.x );
	const float nx01 = mix( n001, n101, u.x );
	const float nx11 = mix( n011, n111, u.x );
	const float nxy0 = mix( nx00, nx10, u.y );
	const float nxy1 = mix( nx01, nx11, u.y );
	return mix( nxy0, nxy1, u.z );
}

inline float rangeWindow( float distCm, float radiusCm ) {
	if ( radiusCm <= 0.0f ) {
		return 1.0f;
	}
	if ( distCm >= radiusCm ) {
		return 0.0f;
	}
	const float r = distCm / radiusCm;
	const float r2 = r * r;
	const float w = clamp( 1.0f - r2 * r2, 0.0f, 1.0f );
	return w * w;
}

// Evaluate all physical modifiers on a ShapedCinemaFixture for a world-space receiver point P.
inline float evalFixtureModifiers( ShapedCinemaFixture fix, float3 dirFromLight, float timeSec,
								   bool allowCookies, thread float& outFresnelEgg, thread float& outScrim,
								   thread float& outCookie ) {
	const uint32_t flags = fix.meta.x >> 8u;
	const uint32_t scrimMode = fix.meta.y & 0xFFu;
	const uint32_t cookieMode = ( fix.meta.y >> 8u ) & 0xFFu;

	const float3 T = fix.tangentEmitterR.xyz;
	const float3 B = fix.bitangentBeam.xyz;
	const float3 F = fix.forwardCandela.xyz;

	const float3 localDir = float3( dot( dirFromLight, T ), dot( dirFromLight, B ), dot( dirFromLight, F ) );
	if ( localDir.z <= 1e-4f ) {
		outFresnelEgg = 0.0f;
		outScrim = 1.0f;
		outCookie = 1.0f;
		return 0.0f;
	}

	float fresnelGain = 1.0f;
	if ( ( flags & kFixtureFlagFresnelLens ) != 0u ) {
		fresnelGain = shapingEvalFresnelLens( localDir.z, fix.bitangentBeam.w, fix.modParamsA.x );
	}

	float eggGain = 1.0f;
	if ( ( flags & kFixtureFlagEggCrateGrid ) != 0u && fix.modParamsA.y > 1e-4f ) {
		eggGain = shapingEvalEggCrateGrid( localDir, fix.modParamsA.y );
	}

	float scrimGain = 1.0f;
	if ( ( flags & kFixtureFlagScrim ) != 0u && scrimMode != kScrimNone ) {
		scrimGain = shapingEvalScrim( localDir, scrimMode, fix.modParamsA.z, fix.modParamsA.w );
	}

	float cookieGain = 1.0f;
	if ( allowCookies && ( flags & kFixtureFlagBranchalorisCookie ) != 0u && cookieMode != kCookieNone ) {
		cookieGain = shapingEvalCookie( localDir, cookieMode, fix.modParamsB.x, fix.modParamsB.y,
										fix.modParamsB.z, fix.modParamsB.w, timeSec );
	}

	outFresnelEgg = fresnelGain * eggGain;
	outScrim = scrimGain;
	outCookie = cookieGain;
	return outFresnelEgg * scrimGain * cookieGain;
}

// Evaluate GGX + Lambert BRDF with representative-point soft area angular softening
// (ensures Egg-Crate softboxes preserve soft specular & cosine transitions!).
inline void evalShapedBrdf( float3 N, float3 V, float3 L, float emitterAngularSin, float3 albedo,
							float roughness, float metallic, float f0Dielectric, thread float3& outDiff,
							thread float3& outSpec ) {
	const float rawNdl = dot( N, L );
	// Soft area horizon wrap proportional to finite emitter solid angle (0 for punctual)
	const float softNdl =
		clamp( ( rawNdl + 0.5f * emitterAngularSin ) / ( 1.0f + 0.5f * emitterAngularSin ), 0.0f, 1.0f );
	const float ndl = ( emitterAngularSin > 1e-3f ) ? softNdl : max( rawNdl, 0.0f );
	if ( ndl <= 1e-5f ) {
		outDiff = float3( 0.0f );
		outSpec = float3( 0.0f );
		return;
	}

	const float ndv = clamp( dot( N, V ), 1e-4f, 1.0f );
	const float3 hSum = V + L;
	const float hLenSq = dot( hSum, hSum );
	const float3 H = ( hLenSq > 1e-10f ) ? ( hSum * rsqrt( hLenSq ) ) : N;
	const float ndh = clamp( dot( N, H ), 0.0f, 1.0f );
	const float vdh = clamp( dot( V, H ), 0.0f, 1.0f );

	// Karis (2013) area-light GGX roughness broadening preserves soft specular highlight!
	const float alphaBase = ::engine::render::microfacet::slope( roughness );
	const float alpha = clamp( alphaBase + 0.5f * emitterAngularSin, alphaBase, 1.0f );
	const float a2 = alpha * alpha;
	const float normScale = ( alphaBase * alphaBase ) / a2;

	const float D = ( ::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( N, H, ndh ), a2 ) ) * mix( 1.0f, normScale, 0.5f );
	const float ggxV = ndl * sqrt( max( ndv * ndv * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = ndv * sqrt( max( ndl * ndl * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float Vis = 0.5f / ( ggxV + ggxL + 1e-6f );

	const float omv = 1.0f - vdh;
	const float fc = omv * omv * omv * omv * omv;
	const float3 f0 = mix( float3( f0Dielectric ), albedo, metallic );
	const float3 F = f0 + ( float3( 1.0f ) - f0 ) * fc;

	outDiff = ( float3( 1.0f ) - F ) * ( 1.0f - metallic ) * albedo * kClsInvPi * ndl;
	outSpec = D * Vis * F * ndl;
}

// Evaluate total medium extinction density (m^-1) & scattering albedo at world point P.
inline void evalMediumAtPoint( float3 P, constant CinematicShapingUniforms& u,
							   device const GroundMistBank* mistBanks, uint32_t hazeFlags,
							   thread float& outSigmaTPerM, thread float3& outAlbedo,
							   thread float& outMistDensityPerM ) {
	const float baseDen = max( u.baseHazeAlbedoDen.w, 0.0f );
	const float3 baseAlb = clamp( u.baseHazeAlbedoDen.rgb, float3( 0.0f ), float3( 1.0f ) );
	float totalDen = baseDen;
	float3 weightedAlb = baseAlb * baseDen;
	float mistDen = 0.0f;

	if ( ( hazeFlags & kHazeFlagGroundMist ) != 0u ) {
		const uint32_t bankCount = u.countsFlags.y;
		const float t = u.miePhaseParams.w;
		for ( uint32_t i = 0u; i < bankCount; ++i ) {
			const GroundMistBank b = mistBanks[i];
			const float3 rel = P - b.centerRadiusCm.xyz;
			const float rad = max( b.centerRadiusCm.w, 1.0f );
			const float horizDistSq = rel.x * rel.x + rel.y * rel.y;
			if ( horizDistSq >= rad * rad ) {
				continue;
			}
			const float radialEnv = 1.0f - smoothstep( 0.35f, 1.0f, sqrt( horizDistSq ) / rad );
			const float dz = max( P.z - b.heightDensity.x, 0.0f );
			const float falloffH = max( b.heightDensity.y, 1.0f );
			float heightEnv = exp( -dz / falloffH );
			// Soft bottom floor fade if well below baseZ
			if ( P.z < b.heightDensity.x ) {
				const float below = ( b.heightDensity.x - P.z ) / max( falloffH * 0.5f, 1.0f );
				heightEnv *= exp( -below * below );
			}
			if ( b.windDriftVel.w > 0.0f && dz > b.windDriftVel.w ) {
				heightEnv *= 1.0f - smoothstep( b.windDriftVel.w, b.windDriftVel.w * 1.35f, dz );
			}
			const float env = radialEnv * heightEnv;
			if ( env <= 1e-4f ) {
				continue;
			}
			// Animated 3D noise density modulation drifting smoothly with wind
			const float3 np = ( P - b.windDriftVel.xyz * t ) * ( kClsCmToM * max( b.heightDensity.w, 0.05f ) );
			const float noiseAmp = clamp( b.albedoNoiseAmp.w, 0.0f, 1.0f );
			float n = valueNoise3( np );
			if ( noiseAmp > 0.6f ) {
				n = 0.65f * n + 0.35f * valueNoise3( np * 2.17f + float3( 5.3f, 1.7f, 9.1f ) );
			}
			const float noiseMod = mix( 1.0f, 0.35f + 1.30f * n, noiseAmp );

			const float d = max( b.heightDensity.z, 0.0f ) * env * noiseMod;
			mistDen += d;
			totalDen += d;
			weightedAlb += clamp( b.albedoNoiseAmp.rgb, float3( 0.0f ), float3( 1.0f ) ) * d;
		}
	}

	outSigmaTPerM = totalDen;
	outMistDensityPerM = mistDen;
	outAlbedo = ( totalDen > 1e-6f ) ? ( weightedAlb / totalDen ) : baseAlb;
}

// Procedural 3D drifting airborne dust / rain motes sparkling inside shaped directional light cones.
inline float evalDriftingDustMoteGlint( float3 P, constant CinematicShapingUniforms& u, uint32_t hazeFlags ) {
	if ( ( hazeFlags & kHazeFlagDustMotes ) == 0u || u.dustMoteParams.x <= 1e-4f ) {
		return 0.0f;
	}
	const float cellCm = max( u.dustMoteParams.z, 4.0f );
	const float t = u.miePhaseParams.w;
	const float3 drifted = ( P - u.windVelocityCmSec.xyz * t ) / cellCm;
	const float3 cellId = floor( drifted );
	const float3 local = fract( drifted );

	const float3 rnd = hash33( cellId );
	const float presence = clamp( u.dustMoteParams.x, 0.0f, 1.0f );
	if ( rnd.z > presence ) {
		return 0.0f;
	}
	// Gentle harmonic floating oscillation inside cell (2 staggered motes per cell for natural volumetric
	// sparkle)
	const float3 motePosA =
		float3( 0.2f + 0.6f * rnd.x, 0.2f + 0.6f * rnd.y, 0.2f + 0.6f * fract( rnd.x + rnd.y ) ) +
		0.08f * float3( sin( t * 1.3f + rnd.x * kClsTwoPi ), cos( t * 1.1f + rnd.y * kClsTwoPi ),
						sin( t * 0.9f + rnd.z * kClsTwoPi ) );
	const float3 diffA = local - motePosA;
	const float glintA =
		exp( -dot( diffA, diffA ) * 22.0f ) * ( 0.45f + 0.55f * sin( t * 5.0f + rnd.z * 23.0f ) );

	const float3 rndB = hash33( cellId + float3( 17.0f, 31.0f, 13.0f ) );
	const float3 motePosB =
		float3( 0.15f + 0.7f * rndB.x, 0.15f + 0.7f * rndB.y, 0.15f + 0.7f * rndB.z ) +
		0.07f * float3( cos( t * 1.1f + rndB.y * kClsTwoPi ), sin( t * 1.4f + rndB.x * kClsTwoPi ),
						cos( t * 0.8f + rndB.z * kClsTwoPi ) );
	const float3 diffB = local - motePosB;
	const float glintB =
		exp( -dot( diffB, diffB ) * 22.0f ) * ( 0.45f + 0.55f * cos( t * 4.3f + rndB.x * 19.0f ) );

	return max( glintA + 0.7f * glintB, 0.0f ) * max( u.dustMoteParams.y, 0.0f );
}

// Evaluate multi-scattering anisotropic dual-lobe Mie in-scattering at world point P along view ray rayDir.
inline void evalPointVolumetricScatter( float3 P, float3 rayDir, float sigmaTPerM, float3 scatterAlbedo,
										constant CinematicShapingUniforms& u,
										device const ShapedCinemaFixture* fixtures, uint32_t hazeFlags,
										uint32_t channelLo, uint32_t channelHi, thread float3& outSingleRgb,
										thread float3& outMultiExtraRgb, thread float3& outMoteRgb ) {
	outSingleRgb = float3( 0.0f );
	outMultiExtraRgb = float3( 0.0f );
	outMoteRgb = float3( 0.0f );

	if ( sigmaTPerM <= 1e-6f ) {
		return;
	}
	const uint32_t fixCount = u.countsFlags.x;
	const float timeSec = u.miePhaseParams.w;
	const float gFwd = u.miePhaseParams.x;
	const float gBack = u.miePhaseParams.y;
	const float backW = u.miePhaseParams.z;
	const float msA = clamp( u.multiScatterParams.x, 0.0f, 0.95f );
	const float msB = clamp( u.multiScatterParams.y, 0.05f, 1.0f );
	const float msC = clamp( u.multiScatterParams.z, 0.05f, 1.0f );
	const bool singleOnly = ( hazeFlags & kHazeFlagSingleScatterOnly ) != 0u;
	const uint32_t octaves = singleOnly ? 1u : max( uint32_t( u.multiScatterParams.w + 0.5f ), 1u );
	const bool allowCookies = ( hazeFlags & kHazeFlagEnableCookies ) != 0u;

	const float moteGlint = evalDriftingDustMoteGlint( P, u, hazeFlags );

	for ( uint32_t i = 0u; i < fixCount; ++i ) {
		const ShapedCinemaFixture fix = fixtures[i];
		const uint32_t flags = fix.meta.x >> 8u;
		if ( ( flags & kFixtureFlagVolumetricScatter ) == 0u ) {
			continue;
		}
		if ( !clsChannelMasksOverlap( fix.meta.z, fix.meta.w, channelLo, channelHi ) ) {
			continue;
		}
		const float3 toLight = fix.posRadiusCm.xyz - P;
		const float distSqCm = dot( toLight, toLight );
		if ( distSqCm < 1.0f ) {
			continue;
		}
		const float distCm = sqrt( distSqCm );
		const float win = rangeWindow( distCm, fix.posRadiusCm.w );
		if ( win <= 0.0f ) {
			continue;
		}
		const float3 L = toLight / distCm;
		const float3 dirFromLight = -L;

		float fEgg = 1.0f;
		float scrim = 1.0f;
		float cookie = 1.0f;
		const float modGain =
			evalFixtureModifiers( fix, dirFromLight, timeSec, allowCookies, fEgg, scrim, cookie );
		if ( modGain <= 1e-5f ) {
			continue;
		}

		const float distM = distCm * kClsCmToM;
		const float invDistSq = 1.0f / ( distM * distM + 0.04f );
		const float3 lightFlux =
			fix.colorIntensity.rgb *
			( fix.forwardCandela.w * max( fix.colorIntensity.w, 0.0f ) * modGain * win * invDistSq );

		// Forward angle cosTheta = dot(rayDir, L) -> +1 when looking straight toward the practical lamp!
		const float cosTheta = clamp( dot( rayDir, L ), -1.0f, 1.0f );
		// Optical depth along light-to-sample segment (using local medium density)
		const float tauLight = sigmaTPerM * distM;

		// Octave 0: Exact single-scattering anisotropic dual-lobe Mie
		const float p0 = shapingDualLobeMiePhase( cosTheta, gFwd, gBack, backW );
		const float t0 = exp( -tauLight );
		outSingleRgb += lightFlux * scatterAlbedo * ( sigmaTPerM * t0 * p0 );

		// Higher octaves (1..N-1): Multi-scattering octave approximation (Wrenninge / Frostbite)
		// Smoothly reduces optical extinction & anisotropy so deep haze glows organically!
		if ( octaves > 1u ) {
			float ampPow = msA;
			float extPow = msB;
			float gPow = msC;
			float3 msSum = float3( 0.0f );
			for ( uint32_t oct = 1u; oct < octaves; ++oct ) {
				const float pOct = shapingDualLobeMiePhase( cosTheta, gFwd * gPow, gBack * gPow, backW );
				const float tOct = exp( -tauLight * extPow );
				msSum += lightFlux * scatterAlbedo * ( sigmaTPerM * ampPow * tOct * pOct );
				ampPow *= msA;
				extPow *= msB;
				gPow *= msC;
			}
			outMultiExtraRgb += msSum;
		}

		// Sparkling airborne dust motes inside directional cone
		if ( moteGlint > 1e-5f ) {
			const float motePhase = shapingCornetteShanksPhase( cosTheta, 0.88f );
			outMoteRgb += lightFlux * ( moteGlint * t0 * motePhase * 0.15f );
		}
	}
}

} // namespace shaping_detail

// ============================================================================
// Kernel 1: Evaluate Shaped Physical Cinema Fixtures on Surfaces
// ============================================================================
kernel void shapingEvalSurfaceKernel( constant CinematicShapingUniforms& u [[buffer( 0 )]],
									  device const ShapedCinemaFixture* fixtures [[buffer( 1 )]],
									  device const ShapedSurfaceQuery* queries [[buffer( 2 )]],
									  device ShapedSurfaceResult* results [[buffer( 3 )]],
									  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.countsFlags.z ) {
		return;
	}
	ShapedSurfaceResult out{};
	if ( ( u.countsFlags.w & kHazeFlagEnabled ) == 0u ) {
		results[gid] = out;
		return;
	}

	const ShapedSurfaceQuery q = queries[gid];
	const float3 P = q.posRough.xyz;
	const float roughness = saturate( q.posRough.w );
	const float3 N = normalize( q.normalMetal.xyz );
	const float metallic = clamp( q.normalMetal.w, 0.0f, 1.0f );
	const float3 V = normalize( q.viewDirF0.xyz );
	const float f0 = clamp( q.viewDirF0.w, 0.0f, 1.0f );
	const float3 albedo = max( q.albedoPad.xyz, float3( 0.0f ) );

	const uint32_t fixCount = u.countsFlags.x;
	const float timeSec = u.miePhaseParams.w;
	const bool allowCookies = ( u.countsFlags.w & kHazeFlagEnableCookies ) != 0u;

	float3 diffAccum = float3( 0.0f );
	float3 specAccum = float3( 0.0f );
	float diagFresnelEgg = 0.0f;
	float diagScrim = 0.0f;
	float diagCookie = 0.0f;
	float diagCount = 0.0f;

	for ( uint32_t i = 0u; i < fixCount; ++i ) {
		const ShapedCinemaFixture fix = fixtures[i];
		if ( !clsChannelMasksOverlap( fix.meta.z, fix.meta.w, q.channelMaskFlags.x, q.channelMaskFlags.y ) ) {
			continue;
		}
		const float3 toLight = fix.posRadiusCm.xyz - P;
		const float distSqCm = dot( toLight, toLight );
		if ( distSqCm < 1e-2f ) {
			continue;
		}
		const float distCm = sqrt( distSqCm );
		const float win = shaping_detail::rangeWindow( distCm, fix.posRadiusCm.w );
		if ( win <= 0.0f ) {
			continue;
		}
		const float3 L = toLight / distCm;
		float fEgg = 1.0f;
		float scrim = 1.0f;
		float cookie = 1.0f;
		const float modGain =
			shaping_detail::evalFixtureModifiers( fix, -L, timeSec, allowCookies, fEgg, scrim, cookie );
		diagFresnelEgg += fEgg;
		diagScrim += scrim;
		diagCookie += cookie;
		diagCount += 1.0f;

		if ( modGain <= 1e-6f ) {
			continue;
		}

		const float distM = distCm * kClsCmToM;
		const float emitterRadCm = max( fix.tangentEmitterR.w, 0.0f );
		const uint32_t flags = fix.meta.x >> 8u;
		const float sinAlpha = ( ( flags & kFixtureFlagSoftAreaEmitter ) != 0u && emitterRadCm > 0.1f )
								   ? clamp( emitterRadCm / max( distCm, emitterRadCm ), 0.0f, 0.85f )
								   : 0.0f;
		const float invDistSq = 1.0f / ( distM * distM + 0.01f );
		const float candela = fix.forwardCandela.w * max( fix.colorIntensity.w, 0.0f ) * modGain * win;
		const float3 irrRgb = fix.colorIntensity.rgb * ( candela * invDistSq );

		float3 dBrdf = float3( 0.0f );
		float3 sBrdf = float3( 0.0f );
		shaping_detail::evalShapedBrdf( N, V, L, sinAlpha, albedo, roughness, metallic, f0, dBrdf, sBrdf );
		diffAccum += dBrdf * irrRgb;
		specAccum += sBrdf * irrRgb;
	}

	const float invDiag = ( diagCount > 0.0f ) ? ( 1.0f / diagCount ) : 1.0f;
	out.diffuseRgb = float4( diffAccum, diagFresnelEgg * invDiag );
	out.specularRgb = float4( specAccum, diagScrim * invDiag );
	out.totalRgb = float4( diffAccum + specAccum, diagCookie * invDiag );
	results[gid] = out;
}

// ============================================================================
// Kernel 2: 3D Volumetric Froxel Injection (Multi-Scattering Mie + Mist + Motes)
// ============================================================================
kernel void shapingHazeInjectFroxelsKernel( constant CinematicShapingUniforms& u [[buffer( 0 )]],
											device const ShapedCinemaFixture* fixtures [[buffer( 1 )]],
											device const GroundMistBank* mistBanks [[buffer( 2 )]],
											texture3d<float, access::write> froxelInjectOut [[texture( 0 )]],
											uint3 gid [[thread_position_in_grid]] ) {
	const uint32_t fw = u.froxelDimsSteps.x;
	const uint32_t fh = u.froxelDimsSteps.y;
	const uint32_t fd = u.froxelDimsSteps.z;
	if ( gid.x >= fw || gid.y >= fh || gid.z >= fd ) {
		return;
	}
	if ( ( u.countsFlags.w & kHazeFlagEnabled ) == 0u ) {
		froxelInjectOut.write( float4( 0.0f ), gid );
		return;
	}

	const float2 uv = ( float2( gid.xy ) + 0.5f ) / float2( float( fw ), float( fh ) );
	const float2 ndc = uv * 2.0f - 1.0f;
	const float zNear = max( u.camPosNear.w, 1.0f );
	const float zFar = max( u.camFwdFar.w, zNear + 10.0f );
	const float sliceFrac = ( float( gid.z ) + 0.5f ) / float( fd );
	const float depthCm = zNear * pow( zFar / zNear, sliceFrac );

	const float3 rayUnnorm = u.camFwdFar.xyz + u.camRightTanX.xyz * ( ndc.x * u.camRightTanX.w ) +
							 u.camUpTanY.xyz * ( ndc.y * u.camUpTanY.w );
	const float3 rayDir = normalize( rayUnnorm );
	const float3 P = u.camPosNear.xyz + rayUnnorm * depthCm;

	float sigmaT = 0.0f;
	float3 albedo = float3( 1.0f );
	float mistDen = 0.0f;
	shaping_detail::evalMediumAtPoint( P, u, mistBanks, u.countsFlags.w, sigmaT, albedo, mistDen );

	float3 singleRgb = float3( 0.0f );
	float3 multiRgb = float3( 0.0f );
	float3 moteRgb = float3( 0.0f );
	shaping_detail::evalPointVolumetricScatter( P, rayDir, sigmaT, albedo, u, fixtures, u.countsFlags.w,
												0xFFFFFFFFu, 0xFFFFFFFFu, singleRgb, multiRgb, moteRgb );

	const float3 totalScatter = singleRgb + multiRgb + moteRgb;
	froxelInjectOut.write( float4( max( totalScatter, float3( 0.0f ) ), max( sigmaT, 0.0f ) ), gid );
}

// ============================================================================
// Kernel 3: 3D Volumetric Froxel Front-to-Back Beer-Lambert Accumulation
// ============================================================================
kernel void shapingHazeAccumulateFroxelsKernel( constant CinematicShapingUniforms& u [[buffer( 0 )]],
												texture3d<float, access::read> froxelInjectIn [[texture( 0 )]],
												texture3d<float, access::write> froxelAccumOut [[texture( 1 )]],
												uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t fw = u.froxelDimsSteps.x;
	const uint32_t fh = u.froxelDimsSteps.y;
	const uint32_t fd = u.froxelDimsSteps.z;
	if ( gid.x >= fw || gid.y >= fh ) {
		return;
	}
	const float zNear = max( u.camPosNear.w, 1.0f );
	const float zFar = max( u.camFwdFar.w, zNear + 10.0f );
	const float ratio = zFar / zNear;

	// True world-space path length along off-axis camera frustum ray is dZ * length(rayUnnorm).
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( fw ), float( fh ) );
	const float2 ndc = uv * 2.0f - 1.0f;
	const float3 rayUnnorm = u.camFwdFar.xyz + u.camRightTanX.xyz * ( ndc.x * u.camRightTanX.w ) +
							 u.camUpTanY.xyz * ( ndc.y * u.camUpTanY.w );
	const float raySecant = length( rayUnnorm );

	float3 accumLight = float3( 0.0f );
	float transmittance = 1.0f;
	float prevDepthCm = zNear;

	for ( uint32_t z = 0u; z < fd; ++z ) {
		const float nextDepthCm = zNear * pow( ratio, float( z + 1u ) / float( fd ) );
		const float dsM = max( nextDepthCm - prevDepthCm, 0.01f ) * raySecant * kClsCmToM;
		prevDepthCm = nextDepthCm;

		const float4 cell = froxelInjectIn.read( uint3( gid.x, gid.y, z ) );
		const float3 inScatter = max( cell.rgb, float3( 0.0f ) );
		const float sigmaT = max( cell.a, 0.0f );

		const float stepTrans = exp( -sigmaT * dsM );
		const float3 integ =
			( sigmaT > 1e-5f ) ? ( inScatter * ( ( 1.0f - stepTrans ) / sigmaT ) ) : ( inScatter * dsM );
		accumLight += transmittance * integ;
		transmittance *= stepTrans;
		froxelAccumOut.write( float4( accumLight, transmittance ), uint3( gid.x, gid.y, z ) );
	}
}

// ============================================================================
// Kernel 4: Precision Volumetric Anisotropic Mie Haze Raymarch Query Eval
// ============================================================================
kernel void shapingEvalHazeRayKernel( constant CinematicShapingUniforms& u [[buffer( 0 )]],
									  device const ShapedCinemaFixture* fixtures [[buffer( 1 )]],
									  device const GroundMistBank* mistBanks [[buffer( 2 )]],
									  device const HazeRayQuery* rays [[buffer( 3 )]],
									  device HazeRayResult* results [[buffer( 4 )]],
									  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.countsFlags.z ) {
		return;
	}
	HazeRayResult out{};
	if ( ( u.countsFlags.w & kHazeFlagEnabled ) == 0u ) {
		out.inScatterTrans = float4( 0.0f, 0.0f, 0.0f, 1.0f );
		results[gid] = out;
		return;
	}

	const HazeRayQuery rq = rays[gid];
	const float3 ro = rq.rayOriginTMax.xyz;
	const float tMaxCm = max( rq.rayOriginTMax.w, 1.0f );
	const float3 rd = normalize( rq.rayDirStepScale.xyz );
	const uint32_t steps = ( rq.rayDirStepScale.w > 0.5f ) ? uint32_t( rq.rayDirStepScale.w + 0.5f )
														   : max( u.froxelDimsSteps.w, 4u );
	const uint32_t effFlags = u.countsFlags.w | rq.flagsMask.x;
	const uint32_t chLo = ( rq.flagsMask.y == 0u && rq.flagsMask.z == 0u ) ? 0xFFFFFFFFu : rq.flagsMask.y;
	const uint32_t chHi = ( rq.flagsMask.y == 0u && rq.flagsMask.z == 0u ) ? 0xFFFFFFFFu : rq.flagsMask.z;

	const float dsCm = tMaxCm / float( steps );
	const float dsM = dsCm * kClsCmToM;

	float3 accumTotal = float3( 0.0f );
	float3 accumSingle = float3( 0.0f );
	float3 accumMulti = float3( 0.0f );
	float3 accumMote = float3( 0.0f );
	float transmittance = 1.0f;
	float mistTau = 0.0f;

	for ( uint32_t s = 0u; s < steps; ++s ) {
		const float tCm = ( float( s ) + 0.5f ) * dsCm;
		const float3 P = ro + rd * tCm;

		float sigmaT = 0.0f;
		float3 albedo = float3( 1.0f );
		float mistDen = 0.0f;
		shaping_detail::evalMediumAtPoint( P, u, mistBanks, effFlags, sigmaT, albedo, mistDen );
		mistTau += mistDen * dsM;

		float3 singleRgb = float3( 0.0f );
		float3 multiRgb = float3( 0.0f );
		float3 moteRgb = float3( 0.0f );
		shaping_detail::evalPointVolumetricScatter( P, rd, sigmaT, albedo, u, fixtures, effFlags, chLo, chHi,
													singleRgb, multiRgb, moteRgb );

		const float stepTrans = exp( -sigmaT * dsM );
		const float integFactor = ( sigmaT > 1e-5f ) ? ( ( 1.0f - stepTrans ) / sigmaT ) : dsM;

		accumSingle += transmittance * singleRgb * integFactor;
		accumMulti += transmittance * multiRgb * integFactor;
		accumMote += transmittance * moteRgb * dsM;
		accumTotal += transmittance * ( ( singleRgb + multiRgb ) * integFactor + moteRgb * dsM );
		transmittance *= stepTrans;
		if ( transmittance < 1e-4f ) {
			break;
		}
	}

	out.inScatterTrans = float4( max( accumTotal, float3( 0.0f ) ), transmittance );
	out.diagnostics =
		float4( clsLuminance( accumSingle ), clsLuminance( accumMulti ), mistTau, clsLuminance( accumMote ) );
	results[gid] = out;
}
