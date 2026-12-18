// ============================================================================
// Analytic LTC Area Lights (Rect/Disk/Tube/Convex Polygon + Barn Doors +
// Textured Emitters), IES LM-63 Photometrics & Projected Gobo/Volumetric Kernels
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_AREA_IES_GOBO_LIGHTS_H
#include "AreaIesGoboLights.h"
#endif

using namespace metal;
using namespace engine::render::lighting;

namespace area_detail {

// Builds shading tangent basis (T1, T2, N) aligned with view vector V (Heitz 2016).
inline void buildLtcBasis( float3 N, float3 V, thread float3& T1, thread float3& T2 ) {
	const float3 orthoV = V - N * dot( V, N );
	const float lenSq = dot( orthoV, orthoV );
	if ( lenSq > 1e-8f ) {
		T1 = orthoV * rsqrt( lenSq );
	} else {
		const float3 up = ( fabs( N.z ) < 0.99f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
		T1 = normalize( cross( up, N ) );
	}
	T2 = cross( N, T1 );
}

// Transforms a world-space point into local shading frame (T1, T2, N) relative to P.
inline float3 toShadingLocal( float3 worldPt, float3 P, float3 T1, float3 T2, float3 N ) {
	const float3 d = worldPt - P;
	return float3( dot( d, T1 ), dot( d, T2 ), dot( d, N ) );
}

// Smooth range attenuation window matching ClusteredPBR / ReSTIR (1 when radius <= 0).
inline float rangeWindow( float distCm, float radiusCm ) {
	if ( radiusCm <= 0.0f ) {
		return 1.0f;
	}
	if ( distCm >= radiusCm ) {
		return 0.0f;
	}
	const float ratio = distCm / radiusCm;
	const float r2 = ratio * ratio;
	const float w = clamp( 1.0f - r2 * r2, 0.0f, 1.0f );
	return w * w;
}

// Filtered textured-emitter color sample for Rect area lights (Heitz 2016 plane intersection).
inline float3 sampleTexturedRectEmitter( float3 P, float3 sampleDir, AreaLightGpu light, uint32_t texSlice,
										 texture2d_array<float, access::sample> emitterTex ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float3 Lpos = light.posRadiusCm.xyz;
	const float3 Ln = light.normalPeak.xyz;
	const float denom = dot( sampleDir, Ln );
	float2 uv = float2( 0.5f, 0.5f );
	if ( fabs( denom ) > 1e-4f ) {
		const float t = dot( Lpos - P, Ln ) / denom;
		if ( t > 0.0f ) {
			const float3 hit = P + sampleDir * t - Lpos;
			const float hw = max( light.tangentHalfW.w, 1e-3f );
			const float hh = max( light.bitangentHalfH.w, 1e-3f );
			uv = clamp( float2( dot( hit, light.tangentHalfW.xyz ) / ( 2.0f * hw ) + 0.5f,
								dot( hit, light.bitangentHalfH.xyz ) / ( 2.0f * hh ) + 0.5f ),
						float2( 0.0f ), float2( 1.0f ) );
		}
	}
	return emitterTex.sample( sLin, uv, texSlice ).rgb;
}

// Evaluates GGX + Lambert direct BRDF for point/IES-spot lights.
inline void evalPunctualBrdf( float3 N, float3 V, float3 L, float3 albedo, float roughness, float metallic,
							  float f0Dielectric, thread float3& outDiff, thread float3& outSpec ) {
	const float ndl = max( dot( N, L ), 0.0f );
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

	const float r = clamp( roughness, 0.04f, 1.0f );
	const float alpha = r * r;
	const float a2 = alpha * alpha;
	const float dDen = ndh * ndh * ( a2 - 1.0f ) + 1.0f;
	const float D = a2 / ( kAreaPi * dDen * dDen + 1e-7f );
	const float ggxV = ndl * sqrt( max( ndv * ndv * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = ndv * sqrt( max( ndl * ndl * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float Vis = 0.5f / ( ggxV + ggxL + 1e-6f );

	const float omv = 1.0f - vdh;
	const float fc = omv * omv * omv * omv * omv;
	const float3 f0 = mix( float3( f0Dielectric ), albedo, metallic );
	const float3 F = f0 + ( float3( 1.0f ) - f0 ) * fc;

	outDiff = ( float3( 1.0f ) - F ) * ( 1.0f - metallic ) * albedo * kAreaInvPi * ndl;
	outSpec = D * Vis * F * ndl;
}

// Henyey-Greenstein phase function for volumetric god-rays.
inline float hgPhase( float cosTheta, float g ) {
	const float g2 = g * g;
	const float denom = max( 1.0f + g2 - 2.0f * g * cosTheta, 1e-4f );
	return kAreaInvFourPi * ( 1.0f - g2 ) / ( denom * sqrt( denom ) );
}

} // namespace area_detail

// ============================================================================
// Kernel 1: Unified LTC Area / IES LM-63 / Gobo / Negative-Fill Surface Eval
// ============================================================================
kernel void evalAreaIesGoboLightsKernel( constant AreaEvalUniforms& u [[buffer( 0 )]],
										 device const AreaLightGpu* lights [[buffer( 1 )]],
										 device const float4* polyVerts [[buffer( 2 )]],
										 device const AreaSurfaceQuery* queries [[buffer( 3 )]],
										 device AreaShadeResult* results [[buffer( 4 )]],
										 texture2d<float, access::sample> ltcMatTex [[texture( 0 )]],
										 texture2d<float, access::sample> ltcAmpTex [[texture( 1 )]],
										 texture2d_array<float, access::sample> iesTex [[texture( 2 )]],
										 texture2d_array<float, access::sample> goboTex [[texture( 3 )]],
										 texture2d_array<float, access::sample> emitterTex [[texture( 4 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.countsFlags.x ) {
		return;
	}

	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );

	const AreaSurfaceQuery q = queries[gid];
	const float3 P = q.posRough.xyz;
	const float roughness = clamp( q.posRough.w, 0.04f, 1.0f );
	const float3 N = normalize( q.normalMetal.xyz );
	const float metallic = clamp( q.normalMetal.w, 0.0f, 1.0f );
	const float3 V = normalize( q.viewDirF0.xyz );
	const float f0Dielectric = clamp( q.viewDirF0.w, 0.0f, 1.0f );
	const float3 albedo = max( q.albedoAmbient.xyz, float3( 0.0f ) );
	const float ambientLum = max( q.albedoAmbient.w, 0.0f );

	float3 T1, T2;
	area_detail::buildLtcBasis( N, V, T1, T2 );
	const float ndv = clamp( dot( N, V ), 0.0f, 1.0f );

	// Single 32 KiB shared LTC LUT lookup per surface point!
	const float2 ltcUv =
		ltcLookupUv( roughness, ndv, uint32_t( u.timeMeta.z + 0.5f ), uint32_t( u.timeMeta.w + 0.5f ) );
	const float4 invM = ltcMatTex.sample( sLin, ltcUv );
	const float4 amp = ltcAmpTex.sample( sLin, ltcUv );
	const float4 idM = float4( 1.0f, 0.0f, 0.0f, 1.0f );

	const float3 f0 = mix( float3( f0Dielectric ), albedo, metallic );
	const float3 f90 = float3( 1.0f );
	// Exact directional GGX Fresnel albedo (un-divided in LUT -> zero bilinear Jensen overshoot!)
	const float3 hemiF = clamp( f0 * amp.x + f90 * amp.y, float3( 0.0f ), float3( 1.0f ) );
	const float invZHemi = 1.0f / max( amp.z, 0.05f );
	const float3 diffWeight = ( float3( 1.0f ) - hemiF ) * ( 1.0f - metallic ) * albedo;

	const float3 R = reflect( -V, N );

	float3 totalDiff = float3( 0.0f );
	float3 totalSpec = float3( 0.0f );
	float sumDiffForm = 0.0f;
	float sumSpecForm = 0.0f;
	float diagGain = 0.0f;
	float negFillFactor = 0.0f;

	const uint32_t lightCount = u.countsFlags.y;
	const uint32_t evalFlags = u.countsFlags.z;
	const float timeSec = u.timeMeta.x;

	for ( uint32_t li = 0u; li < lightCount; ++li ) {
		const AreaLightGpu light = lights[li];
		if ( !areaChannelMasksOverlap( light.channelMaskLo, light.channelMaskHi, q.channelMaskFlags.x,
									   q.channelMaskFlags.y ) ) {
			continue;
		}

		const uint32_t shape = light.meta.x & 0xFFu;
		const uint32_t flags = light.meta.x >> 8u;
		const uint32_t iesSlice = light.meta.y & 0xFFFFu;
		const uint32_t goboSlice = ( light.meta.y >> 16u ) & 0xFFFFu;
		const uint32_t polyOffset = light.meta.z & 0xFFFFFFu;
		const uint32_t polyCount = ( light.meta.z >> 24u ) & 0xFFu;
		const uint32_t emitterSlice = light.meta.w & 0xFFFFu;
		const uint32_t flickerType = ( light.meta.w >> 16u ) & 0xFFu;

		const float flicker = areaEvalFlickerWaveform( flickerType, timeSec, light.flickerSeed );
		const bool twoSided = ( flags & kAreaFlagTwoSided ) != 0u;
		const bool isNegFill = ( flags & kAreaFlagNegativeFill ) != 0u || ( light.colorScale.w < 0.0f );

		// Projected gobo / cookie / stained-glass modulation
		float3 goboRgb = float3( 1.0f );
		if ( ( flags & kAreaFlagUseGobo ) != 0u && goboSlice != kAreaInvalidTexSlice ) {
			float2 gUv;
			if ( !areaProjectGoboUv( P, light, gUv ) ) {
				continue;
			}
			goboRgb = goboTex.sample( sLin, gUv, goboSlice ).rgb;
		}

		// Punctual IES LM-63 Spot / Point path
		if ( shape == kAreaShapeIesSpot || shape == kAreaShapePoint ) {
			const float3 toLight = light.posRadiusCm.xyz - P;
			const float distSqCm = dot( toLight, toLight );
			if ( distSqCm < 1e-4f ) {
				continue;
			}
			const float distCm = sqrt( distSqCm );
			const float win = area_detail::rangeWindow( distCm, light.posRadiusCm.w );
			if ( win <= 0.0f ) {
				continue;
			}
			const float3 L = toLight / distCm;
			float iesGain = 1.0f;
			if ( ( flags & kAreaFlagUseIes ) != 0u && iesSlice != kAreaInvalidTexSlice ) {
				const float2 iesUv = areaIesPolarUv( -L, light );
				iesGain = iesTex.sample( sLin, iesUv, iesSlice ).r;
				if ( iesGain <= 1e-6f ) {
					continue;
				}
			} else if ( shape == kAreaShapeIesSpot && ( flags & kAreaFlagSpotCone ) != 0u ) {
				const float cosAngle = dot( -L, light.normalPeak.xyz );
				const float cosInner = light.tangentHalfW.w;
				const float cosOuter = light.bitangentHalfH.w;
				if ( cosAngle <= cosOuter ) {
					continue;
				}
				const float coneT =
					clamp( ( cosAngle - cosOuter ) / max( cosInner - cosOuter, 1e-4f ), 0.0f, 1.0f );
				iesGain = coneT * coneT * ( 3.0f - 2.0f * coneT );
			}
			const float distM = distCm * kAreaCmToM;
			const float invDistSq = 1.0f / ( distM * distM + 0.0025f );
			const float candela = light.normalPeak.w * fabs( light.colorScale.w ) * flicker * iesGain;
			const float3 irrRgb = light.colorScale.rgb * goboRgb * ( candela * invDistSq * win );

			float3 dBrdf, sBrdf;
			area_detail::evalPunctualBrdf( N, V, L, albedo, roughness, metallic, f0Dielectric, dBrdf, sBrdf );
			totalDiff += dBrdf * irrRgb;
			totalSpec += sBrdf * irrRgb;
			diagGain += iesGain * areaLuminance( goboRgb );
			continue;
		}

		// Unified Analytic LTC Area Path: Rect / Disk / Tube / Convex Polygon / Bounce / Negative-Fill
		float3 localVerts[kAreaMaxClipVerts];
		uint32_t vCount = 0u;
		float3 emitterDiffTint = float3( 1.0f );
		float3 emitterSpecTint = float3( 1.0f );

		if ( shape == kAreaShapeRect ) {
			const float3 C = light.posRadiusCm.xyz;
			const float3 T = light.tangentHalfW.xyz;
			const float3 B = light.bitangentHalfH.xyz;
			const float3 Ln = light.normalPeak.xyz;
			const float hw = light.tangentHalfW.w;
			const float hh = light.bitangentHalfH.w;

			const float3 rel = P - C;
			const float3 localP = float3( dot( rel, T ), dot( rel, B ), dot( rel, Ln ) );
			if ( !twoSided && localP.z <= 1e-4f ) {
				continue;
			}

			float minX = -hw;
			float maxX = hw;
			float minY = -hh;
			float maxY = hh;
			if ( ( flags & kAreaFlagBarnDoors ) != 0u && ( evalFlags & kAreaEvalBarnDoors ) != 0u ) {
				if ( !areaClipRectWithBarnDoors( localP, hw, hh, light.barnDoorsRad, minX, maxX, minY,
												 maxY ) ) {
					continue;
				}
			}

			// Counter-clockwise winding viewed from emitter front (+Ln) gives positive z form factor!
			const float3 w0 = C + T * minX + B * minY;
			const float3 w1 = C + T * minX + B * maxY;
			const float3 w2 = C + T * maxX + B * maxY;
			const float3 w3 = C + T * maxX + B * minY;
			localVerts[0] = area_detail::toShadingLocal( w0, P, T1, T2, N );
			localVerts[1] = area_detail::toShadingLocal( w1, P, T1, T2, N );
			localVerts[2] = area_detail::toShadingLocal( w2, P, T1, T2, N );
			localVerts[3] = area_detail::toShadingLocal( w3, P, T1, T2, N );
			vCount = 4u;

			if ( ( flags & kAreaFlagTexturedEmitter ) != 0u &&
				 ( evalFlags & kAreaEvalTexturedEmitters ) != 0u && emitterSlice != kAreaInvalidTexSlice ) {
				// View-independent surface-normal intersection for diffuse; mirror reflection R for specular.
				emitterDiffTint = area_detail::sampleTexturedRectEmitter( P, N, light, emitterSlice, emitterTex );
				emitterSpecTint = area_detail::sampleTexturedRectEmitter( P, R, light, emitterSlice, emitterTex );
			}
		} else if ( shape == kAreaShapeDisk ) {
			const float3 C = light.posRadiusCm.xyz;
			const float3 T = light.tangentHalfW.xyz;
			const float3 B = light.bitangentHalfH.xyz;
			const float3 Ln = light.normalPeak.xyz;
			if ( !twoSided && dot( P - C, Ln ) <= 1e-4f ) {
				continue;
			}
			// Area-preserving 12-gon (exact area = pi * R^2, zero singularity at grazing/horizon)
			const float rEff = light.tangentHalfW.w * 1.0233267f;
			constexpr uint32_t kDiskSides = 12u;
			for ( uint32_t i = 0u; i < kDiskSides; ++i ) {
				const float ang = -float( i ) * ( kAreaTwoPi / float( kDiskSides ) );
				const float3 wp = C + ( T * cos( ang ) + B * sin( ang ) ) * rEff;
				localVerts[i] = area_detail::toShadingLocal( wp, P, T1, T2, N );
			}
			vCount = kDiskSides;
		} else if ( shape == kAreaShapeTube ) {
			// Exact silhouette convex stadium polygon of capsule A->B with radius R facing shading point P
			const float3 A = light.posRadiusCm.xyz;
			const float3 B = light.tangentHalfW.xyz;
			const float Rtube = max( light.tangentHalfW.w, 0.25f );
			const float3 mid = 0.5f * ( A + B );
			const float3 axis = B - A;
			const float axisLen = length( axis );
			const float3 toP = P - mid;
			const float toPLenSq = dot( toP, toP );
			const float3 viewAxis = ( toPLenSq > 1e-10f ) ? ( toP * rsqrt( toPLenSq ) ) : N;
			if ( axisLen < 1e-3f ) {
				// Degenerate sphere -> facing disk
				float3 dt, db;
				area_detail::buildLtcBasis( viewAxis, float3( 0.0f, 0.0f, 1.0f ), dt, db );
				const float rEff = Rtube * 1.0233267f;
				for ( uint32_t i = 0u; i < 12u; ++i ) {
					const float ang = -float( i ) * ( kAreaTwoPi / 12.0f );
					const float3 wp = mid + ( dt * cos( ang ) + db * sin( ang ) ) * rEff;
					localVerts[i] = area_detail::toShadingLocal( wp, P, T1, T2, N );
				}
				vCount = 12u;
			} else {
				const float3 uAxis = axis / axisLen;
				const float3 sideRaw = cross( uAxis, viewAxis );
				const float sideLen = length( sideRaw );
				if ( sideLen < 1e-3f ) {
					// End-on view -> disk at nearer endpoint
					const float3 endPt = ( length( P - A ) < length( P - B ) ) ? A : B;
					float3 dt, db;
					area_detail::buildLtcBasis( uAxis, float3( 1.0f, 0.0f, 0.0f ), dt, db );
					const float rEff = Rtube * 1.0233267f;
					for ( uint32_t i = 0u; i < 12u; ++i ) {
						const float ang = -float( i ) * ( kAreaTwoPi / 12.0f );
						const float3 wp = endPt + ( dt * cos( ang ) + db * sin( ang ) ) * rEff;
						localVerts[i] = area_detail::toShadingLocal( wp, P, T1, T2, N );
					}
					vCount = 12u;
				} else {
					// 8-vertex area-preserving stadium silhouette facing P
					const float3 side = ( sideRaw / sideLen ) * ( Rtube * 1.035f );
					const float3 capExt = uAxis * ( Rtube * 1.035f );
					const float c45 = 0.70710678f;
					const float3 ring[8] = {
						A - side, B - side, B - side * c45 + capExt * c45, B + side * c45 + capExt * c45,
						B + side, A + side, A + side * c45 - capExt * c45, A - side * c45 - capExt * c45,
					};
					for ( uint32_t i = 0u; i < 8u; ++i ) {
						localVerts[i] = area_detail::toShadingLocal( ring[i], P, T1, T2, N );
					}
					vCount = 8u;
				}
			}
		} else if ( shape == kAreaShapePolygon ) {
			const uint32_t nPoly = min( polyCount, kAreaMaxPolyVerts );
			if ( nPoly < 3u || polyOffset + nPoly > u.countsFlags.w ) {
				continue;
			}
			if ( !twoSided && dot( P - light.posRadiusCm.xyz, light.normalPeak.xyz ) <= 1e-4f ) {
				continue;
			}
			for ( uint32_t i = 0u; i < nPoly; ++i ) {
				localVerts[i] = area_detail::toShadingLocal( polyVerts[polyOffset + i].xyz, P, T1, T2, N );
			}
			vCount = nPoly;
		}

		if ( vCount < 3u ) {
			continue;
		}

		float distCm = length( P - light.posRadiusCm.xyz );
		if ( shape == kAreaShapeTube ) {
			const float3 segA = light.posRadiusCm.xyz;
			const float3 segB = light.tangentHalfW.xyz;
			const float3 ab = segB - segA;
			const float abLenSq = dot( ab, ab );
			const float tSeg = ( abLenSq > 1e-6f ) ? clamp( dot( P - segA, ab ) / abLenSq, 0.0f, 1.0f ) : 0.0f;
			distCm = length( P - ( segA + ab * tSeg ) );
		}
		const float win = area_detail::rangeWindow( distCm, light.posRadiusCm.w );
		if ( win <= 0.0f ) {
			continue;
		}

		// Tube and two-sided emitters always use absolute solid-angle orientation
		const bool evalTwoSided = twoSided || ( shape == kAreaShapeTube ) || isNegFill;
		const float diffForm = ltcIntegrateLocalPolygon( localVerts, vCount, idM, evalTwoSided );
		const float specFormRaw = ltcIntegrateLocalPolygon( localVerts, vCount, invM, evalTwoSided );
		const float specForm = clamp( specFormRaw * invZHemi, 0.0f, 1.0f );

		if ( isNegFill ) {
			// Negative-Fill Flag: absorbs ambient/bounce spill proportionally to flag's cosine solid angle!
			const float absorption = clamp( fabs( light.colorScale.w ), 0.0f, 1.0f );
			negFillFactor += diffForm * absorption * win;
			sumDiffForm += diffForm;
			continue;
		}

		const float3 baseEmissionRgb = light.colorScale.rgb * goboRgb *
									   ( light.normalPeak.w * fabs( light.colorScale.w ) * flicker * win );

		totalDiff += diffWeight * ( baseEmissionRgb * emitterDiffTint ) * diffForm;
		totalSpec += hemiF * ( baseEmissionRgb * emitterSpecTint ) * specForm;
		sumDiffForm += diffForm;
		sumSpecForm += specForm;
		diagGain += areaLuminance( goboRgb );
	}

	// Include ambient term attenuated cleanly by any Negative-Fill flags (deepens shadow contrast!)
	const float ambientOcc = clamp( 1.0f - negFillFactor, 0.0f, 1.0f );
	const float3 ambientContrib = diffWeight * float3( ambientLum * ambientOcc );

	AreaShadeResult out;
	out.diffuseRgb = float4( max( totalDiff + ambientContrib, float3( 0.0f ) ), sumDiffForm );
	out.specularRgb = float4( max( totalSpec, float3( 0.0f ) ), sumSpecForm );
	out.totalRgb = float4( max( totalDiff + ambientContrib + totalSpec, float3( 0.0f ) ), diagGain );
	results[gid] = out;
}

// ============================================================================
// Kernel 2: Volumetric God-Ray Marcher Modulated by Projected Gobo & IES Masks
// ============================================================================
kernel void evalVolumetricGoboRaysKernel( constant AreaEvalUniforms& u [[buffer( 0 )]],
										  device const AreaLightGpu* lights [[buffer( 1 )]],
										  device const VolumetricGoboQuery* rays [[buffer( 2 )]],
										  device float4* outInscatter [[buffer( 3 )]],
										  texture2d_array<float, access::sample> iesTex [[texture( 0 )]],
										  texture2d_array<float, access::sample> goboTex [[texture( 1 )]],
										  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.countsFlags.x ) {
		return;
	}
	if ( ( u.countsFlags.z & kAreaEvalVolumetricGobos ) == 0u ) {
		outInscatter[gid] = float4( 0.0f, 0.0f, 0.0f, 1.0f );
		return;
	}

	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const VolumetricGoboQuery ray = rays[gid];
	const uint32_t lightIdx = uint32_t( ray.phaseAndMeta.y + 0.5f );
	if ( lightIdx >= u.countsFlags.y ) {
		outInscatter[gid] = float4( 0.0f, 0.0f, 0.0f, 1.0f );
		return;
	}

	const AreaLightGpu light = lights[lightIdx];
	const float3 ro = ray.rayOriginTMax.xyz;
	const float tMax = max( ray.rayOriginTMax.w, 1.0f );
	const float3 rd = normalize( ray.rayDirSigma.xyz );
	const float sigmaS = max( ray.rayDirSigma.w, 1e-5f );
	const float gPhase = clamp( ray.phaseAndMeta.x, -0.95f, 0.95f );

	const uint32_t steps = max( uint32_t( u.timeMeta.y + 0.5f ), 4u );
	const float dsCm = tMax / float( steps );
	const uint32_t shape = light.meta.x & 0xFFu;
	const uint32_t flags = light.meta.x >> 8u;
	const uint32_t iesSlice = light.meta.y & 0xFFFFu;
	const uint32_t goboSlice = ( light.meta.y >> 16u ) & 0xFFFFu;
	const uint32_t flickerType = ( light.meta.w >> 16u ) & 0xFFu;
	const float flicker = areaEvalFlickerWaveform( flickerType, u.timeMeta.x, light.flickerSeed );

	float3 accum = float3( 0.0f );
	float trans = 1.0f;

	// Deterministic Interleaved Gradient Noise (Jimenez) step jitter eliminates longitudinal banding.
	const float ignX = float( gid & 4095u ) + dot( ro, float3( 0.173f, 0.311f, 0.521f ) );
	const float ignY = float( gid >> 12u ) + dot( rd, float3( 13.7f, 29.3f, 47.1f ) );
	const float stepJitter =
		fract( 52.9829189f * fract( ignX * 0.06711056f + ignY * 0.00583715f ) );

	for ( uint32_t s = 0u; s < steps; ++s ) {
		const float t = ( float( s ) + stepJitter ) * dsCm;
		const float3 samplePos = ro + rd * t;

		float3 goboRgb = float3( 1.0f );
		if ( ( flags & kAreaFlagUseGobo ) != 0u && goboSlice != kAreaInvalidTexSlice ) {
			float2 gUv;
			if ( !areaProjectGoboUv( samplePos, light, gUv ) ) {
				trans *= exp( -sigmaS * dsCm );
				continue;
			}
			goboRgb = goboTex.sample( sLin, gUv, goboSlice ).rgb;
		}

		const float3 toLight = light.posRadiusCm.xyz - samplePos;
		const float distCm = max( length( toLight ), 1.0f );
		const float win = area_detail::rangeWindow( distCm, light.posRadiusCm.w );
		const float3 L = toLight / distCm;

		float iesGain = 1.0f;
		if ( ( flags & kAreaFlagUseIes ) != 0u && iesSlice != kAreaInvalidTexSlice ) {
			const float2 iesUv = areaIesPolarUv( -L, light );
			iesGain = iesTex.sample( sLin, iesUv, iesSlice ).r;
		} else if ( shape == kAreaShapeIesSpot && ( flags & kAreaFlagSpotCone ) != 0u ) {
			const float cosAngle = dot( -L, light.normalPeak.xyz );
			const float cosInner = light.tangentHalfW.w;
			const float cosOuter = light.bitangentHalfH.w;
			if ( cosAngle <= cosOuter ) {
				trans *= exp( -sigmaS * dsCm );
				continue;
			}
			const float coneT =
				clamp( ( cosAngle - cosOuter ) / max( cosInner - cosOuter, 1e-4f ), 0.0f, 1.0f );
			iesGain = coneT * coneT * ( 3.0f - 2.0f * coneT );
		}

		const float distM = distCm * kAreaCmToM;
		const float atten = win / ( distM * distM + 0.05f );
		const float cosTheta = dot( rd, -L );
		const float phase = area_detail::hgPhase( cosTheta, gPhase );
		const float3 rad = light.colorScale.rgb * goboRgb *
						   ( light.normalPeak.w * fabs( light.colorScale.w ) * flicker * iesGain * atten );

		accum += trans * rad * ( phase * sigmaS * dsCm );
		trans *= exp( -sigmaS * dsCm );
	}

	outInscatter[gid] = float4( accum, trans );
}
