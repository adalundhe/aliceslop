// ============================================================================
// Analytic Micro-Facet Glints, Polarized Stokes-Mueller Light Transport,
// Multi-Bounce Hardware RT Specular Chains & DoF/Motion VRS (Metal 3/4)
// ============================================================================

#ifndef ORRA_RENDER_WAVE_OPTICS_GLINT_POLARIZED_VRS_H
#include "GlintPolarizedVrs.h"
#endif

#if __METAL_VERSION__ >= 230
#include <metal_raytracing>
#endif

using namespace metal;
using namespace engine::render::wave_optics;

namespace wo_detail {

// Fast, high-avalanche 4D integer hash -> uniform float2 in (0, 1)
inline float2 hash4ToFloat2( uint4 key ) {
	uint h0 = key.x * 0x27D4EB2Du ^ key.y * 0x165667B1u ^ key.z * 0x9E3779B9u ^ key.w * 0x85EBCA6Bu;
	h0 ^= h0 >> 15u;
	h0 *= 0x2C1B3C6Du;
	h0 ^= h0 >> 12u;
	h0 *= 0x297A2D39u;
	h0 ^= h0 >> 15u;

	uint h1 = h0 ^ ( key.x * 0xC2B2AE35u + key.z * 0x1B873593u );
	h1 ^= h1 >> 16u;
	h1 *= 0x85EBCA6Bu;
	h1 ^= h1 >> 13u;

	const float inv = 1.0f / 16777216.0f;
	return float2( float( ( h0 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv,
				   float( ( h1 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv );
}

// Exact expectation-preserving Binomial / Poisson / Normal micro-facet count K ~ Bin(N, p)
// Guarantees E[K / (N * p)] == 1.0 across ALL footprint regimes (sparkle -> smooth GGX)!
inline float sampleBinomialCount( float nFacets, float p, float2 u ) {
	const float mu = nFacets * p;
	if ( mu <= 1e-8f ) {
		return 0.0f;
	}
	if ( p >= 0.9999f ) {
		return nFacets;
	}
	if ( nFacets <= 32.0f ) {
		// Exact discrete Binomial inverse-CDF for small footprint cells
		const uint nInt = max( uint( round( nFacets ) ), 1u );
		const float q = max( 1.0f - p, 1e-7f );
		float pmf = pow( q, float( nInt ) );
		float cdf = pmf;
		const float odds = p / q;
		for ( uint k = 0u; k < nInt; ++k ) {
			if ( u.x <= cdf ) {
				return float( k );
			}
			pmf *= ( float( nInt - k ) / float( k + 1u ) ) * odds;
			cdf += pmf;
		}
		return float( nInt );
	}
	if ( mu <= 16.0f ) {
		// Exact Poisson inverse-CDF (exact mean = mu = N * p for rare sparkles!)
		float pmf = exp( -mu );
		float cdf = pmf;
		for ( uint k = 0u; k < 48u; ++k ) {
			if ( u.x <= cdf ) {
				return float( k );
			}
			pmf *= mu / float( k + 1u );
			cdf += pmf;
		}
		return 48.0f;
	}
	// Central Limit Theorem Gaussian regime (large footprint -> smooth convergence to GGX!)
	const float sigma = sqrt( max( mu * ( 1.0f - p ), 0.0f ) );
	const float z = sqrt( -2.0f * log( max( u.x, 1e-6f ) ) ) * cos( kWoTwoPi * u.y );
	return clamp( mu + sigma * z, 0.0f, nFacets );
}

// Evaluates one spatial-angular LOD level of the O(1) footprint-filtered glint NDF multiplier (mean == 1.0)
inline float evalGlintLevelMultiplier( float2 uv, float2 slope, float invBinWidth, float densityPerUv,
									   uint level, float p ) {
	const float scale = max( densityPerUv * exp2( -float( level ) ), 1e-4f );
	const float nCell = exp2( 2.0f * float( level ) ); // 1, 4, 16, 64, ... facets per cell
	const float mu = nCell * p;
	if ( mu <= 1e-8f ) {
		return 1.0f;
	}

	const float2 sp = uv * scale;
	const float2 sf = floor( sp );
	const float2 fw = sp - sf;
	const int2 c0 = int2( sf );

	const float2 ap = slope * invBinWidth;
	const float2 af = floor( ap );
	const float2 aw = ap - af;
	const int2 b0 = int2( af );

	float accumMult = 0.0f;
	// 2x2 bilinear spatial x 2x2 bilinear angular tent filter:
	// weights sum identically to 1.0 -> exact E[mult] == 1.0 AND smooth coherent parallax!
	for ( int sy = 0; sy < 2; ++sy ) {
		const float wy = ( sy == 0 ) ? ( 1.0f - fw.y ) : fw.y;
		for ( int sx = 0; sx < 2; ++sx ) {
			const float wSpat = ( ( sx == 0 ) ? ( 1.0f - fw.x ) : fw.x ) * wy;
			const uint cx = as_type<uint>( c0.x + sx );
			const uint cy = as_type<uint>( c0.y + sy );
			for ( int ay = 0; ay < 2; ++ay ) {
				const float way = ( ay == 0 ) ? ( 1.0f - aw.y ) : aw.y;
				for ( int ax = 0; ax < 2; ++ax ) {
					const float wAng = ( ( ax == 0 ) ? ( 1.0f - aw.x ) : aw.x ) * way;
					const uint bx = as_type<uint>( b0.x + ax );
					const uint by = as_type<uint>( b0.y + ay );
					const uint4 key = uint4( cx, cy, ( bx & 0xFFFFu ) | ( ( by & 0xFFFFu ) << 16u ), level );
					const float2 u = hash4ToFloat2( key );
					const float k = sampleBinomialCount( nCell, p, u );
					accumMult += ( wSpat * wAng ) * ( k / mu );
				}
			}
		}
	}
	return accumMult;
}

// Public inline O(1) Micro-Facet Glint NDF (0 extra VRAM, exact GGX mean conservation!)
inline float2 evalMicroFacetGlintAndGgxNdf( float2 uv, float footprintDiamUv, float3 V, float3 L,
											float baseRough, float microRough, float densityPerUv,
											float anisotropy, uint maxLodLevels ) {
	if ( V.z <= 1e-5f || L.z <= 1e-5f ) {
		return float2( 0.0f );
	}
	const float3 halfSum = V + L;
	const float halfLenSq = dot( halfSum, halfSum );
	if ( halfLenSq <= 1e-12f ) {
		return float2( 0.0f );
	}
	const float3 H = halfSum * rsqrt( max( halfLenSq, 1e-12f ) );
	if ( H.z <= 1e-5f ) {
		return float2( 0.0f );
	}
	const float alpha = woGlintAlpha( baseRough );
	const float aspect = sqrt( max( 1.0f - 0.9f * abs( anisotropy ), 0.05f ) );
	const float ax = anisotropy >= 0.0f ? ( alpha / aspect ) : ( alpha * aspect );
	const float ay = anisotropy >= 0.0f ? ( alpha * aspect ) : ( alpha / aspect );

	const float dGgx = woEvalGgxNdf( H, ax, ay );
	const float hz2 = H.z * H.z;
	const float p22 = dGgx * ( hz2 * hz2 );

	// At the smooth end alpha may be below the nominal slope floor.
	// Cap after applying the floor so the interval can never invert.
	const float aMicro = min( alpha, max( microRough, kWoMinMicroRoughness ) );
	const float binWidth = sqrt( kWoPi ) * aMicro;
	const float p = clamp( p22 * ( binWidth * binWidth ), 0.0f, 1.0f );
	if ( p <= 1e-8f ) {
		return float2( dGgx, dGgx );
	}

	const float2 slope = float2( -H.x / H.z, -H.y / H.z );
	const float invBin = 1.0f / max( binWidth, 1e-5f );

	// Map footprint area to continuous pyramid LOD level
	const float fpCells = max( footprintDiamUv * densityPerUv, 1.0f );
	const float lodF = clamp( log2( fpCells ), 0.0f, float( maxLodLevels - 1u ) );
	const uint l0 = uint( floor( lodF ) );
	const uint l1 = min( l0 + 1u, maxLodLevels - 1u );
	const float fracLod = lodF - float( l0 );

	const float m0 = evalGlintLevelMultiplier( uv, slope, invBin, densityPerUv, l0, p );
	const float m1 = ( l1 != l0 ) ? evalGlintLevelMultiplier( uv, slope, invBin, densityPerUv, l1, p ) : m0;
	const float mult = mix( m0, m1, fracLod );
	return float2( dGgx * mult, dGgx );
}

inline uint packOct32( float3 n ) {
	const float inv = 1.0f / max( abs( n.x ) + abs( n.y ) + abs( n.z ), 1e-8f );
	float x = n.x * inv;
	float y = n.y * inv;
	if ( n.z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - abs( oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - abs( ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	const int ix = int( clamp( x, -1.0f, 1.0f ) * 32767.0f );
	const int iy = int( clamp( y, -1.0f, 1.0f ) * 32767.0f );
	return uint( ix & 0xFFFF ) | ( uint( iy & 0xFFFF ) << 16u );
}

inline float3 unpackOct32( uint p ) {
	const int16_t ix = int16_t( p & 0xFFFFu );
	const int16_t iy = int16_t( ( p >> 16u ) & 0xFFFFu );
	float x = float( ix ) / 32767.0f;
	float y = float( iy ) / 32767.0f;
	float z = 1.0f - abs( x ) - abs( y );
	if ( z < 0.0f ) {
		const float ox = x;
		const float oy = y;
		x = ( 1.0f - abs( oy ) ) * ( ox >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - abs( ox ) ) * ( oy >= 0.0f ? 1.0f : -1.0f );
	}
	return normalize( float3( x, y, z ) );
}

inline float luminanceRgb( float3 c ) {
	return dot( c, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline uint packHalf2( float a, float b ) {
	const half2 h = half2( half( a ), half( b ) );
	return as_type<uint>( h );
}

inline float2 unpackHalf2( uint p ) {
	return float2( as_type<half2>( p ) );
}

// Canonical Stokes linear polarization angle (AoLP) in (-pi/2, pi/2], returning 0 for unpolarized light.
inline float stokesPolarizationAngleRad( float q, float u ) {
	if ( abs( q ) + abs( u ) <= 1e-12f ) {
		return 0.0f;
	}
	float psi = 0.5f * atan2( u, q );
	if ( psi <= -0.5f * kWoPi ) {
		psi += kWoPi;
	}
	return psi;
}

} // namespace wo_detail

// ============================================================================
// Kernel 1: O(1) Analytic Micro-Facet Glint BRDF Batch / Surface Evaluation
// ============================================================================
kernel void glintEvalKernel( constant GlintUniforms& u [[buffer( 0 )]],
							 device const GlintEvalInput* inputs [[buffer( 1 )]],
							 device GlintEvalOutput* outputs [[buffer( 2 )]],
							 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.dims.x ) {
		return;
	}
	const GlintEvalInput in = inputs[gid];
	const float3 V = normalize( in.viewTangent.xyz );
	const float3 L = normalize( in.lightTangent.xyz );
	const float baseRough = in.uvAndFootprint.w > 0.0f ? in.uvAndFootprint.w : u.glintParams.x;
	const float microRough = in.viewTangent.w > 0.0f ? in.viewTangent.w : u.glintParams.y;
	const float metallic = saturate( in.lightTangent.w );

	const float2 ndfs =
		wo_detail::evalMicroFacetGlintAndGgxNdf( in.uvAndFootprint.xy, in.uvAndFootprint.z, V, L, baseRough,
												 microRough, u.glintParams.z, u.glintParams.w, u.dims.y );

	const float NdotV = max( V.z, 1e-4f );
	const float NdotL = max( L.z, 0.0f );
	const float3 halfSum = V + L;
	const float halfLenSq = dot( halfSum, halfSum );
	const float3 H =
		( halfLenSq > 1e-12f ) ? ( halfSum * rsqrt( max( halfLenSq, 1e-12f ) ) ) : float3( 0.0f, 0.0f, 1.0f );
	const float VdotH = saturate( dot( V, H ) );
	const float f0 = mix( 0.04f, 1.0f, metallic );
	const float fresnel = f0 + ( 1.0f - f0 ) * pow( 1.0f - VdotH, 5.0f );
	const float alpha = woGlintAlpha( baseRough );
	const float g2 = woEvalSmithG2( NdotV, max( NdotL, 1e-4f ), alpha );

	// Reflected energy contribution f_spec * NdotL = F * G2 * D / (4 * NdotV)
	const float scale = ( NdotL > 0.0f ) ? ( fresnel * g2 / ( 4.0f * NdotV ) ) : 0.0f;
	outputs[gid].ndfAndBrdf = float4( ndfs.x, ndfs.y, ndfs.x * scale, ndfs.y * scale );
}

// ============================================================================
// Kernel 2: Compact 2-Channel Stokes-Mueller Polarized Light Transport +
//           Rotatable Camera Matte-Box Polarizer Matrix
// ============================================================================
kernel void polarizedTransportKernel( constant PolarizedUniforms& u [[buffer( 0 )]],
									  device const PolarizedSurfaceInput* inputs [[buffer( 1 )]],
									  device PolarizedPixelResult* results [[buffer( 2 )]],
									  texture2d<half, access::write> outStokesQuTex [[texture( 0 )]],
									  texture2d<half, access::write> outFilteredTex [[texture( 1 )]],
									  uint2 tid [[thread_position_in_grid]] ) {
	const uint w = u.dimsAndFlags.x;
	const uint h = u.dimsAndFlags.y;
	if ( tid.x >= w || tid.y >= h ) {
		return;
	}
	const uint idx = tid.y * w + tid.x;
	const PolarizedSurfaceInput s = inputs[idx];

	const float3 V = normalize( s.incidentDirCos.xyz );
	const float3 N = normalize( s.normalAndIor.xyz );
	const float3 camR = u.camRightAndPol.xyz;
	const float3 camU = u.camUpAndExt.xyz;
	const float polAngle = u.camRightAndPol.w;
	const float tauMax = u.camUpAndExt.w;
	const float tauMin = u.sunDirAndMeta.w;
	const bool polEnabled = ( u.dimsAndFlags.z != 0u );

	float3 preSpecRgb = float3( 0.0f );
	float3 postSpecRgb = float3( 0.0f );
	float3 preDiffRgb = float3( 0.0f );
	float3 postDiffRgb = float3( 0.0f );
	float qOut = 0.0f;
	float uOut = 0.0f;
	float dopTotal = 0.0f;
	float psiTotal = 0.0f;

	if ( s.specRadianceFlag.w > 0.5f ) {
		// Rayleigh 90-degree Sky Polarization mode:
		// E-field oscillates perpendicular to scattering plane spanned by (viewDir, sunDir)
		const float3 viewToSky = -V;
		const float3 sunDir = u.sunDirAndMeta.xyz;
		const float cosGamma = dot( viewToSky, sunDir );
		const float dopSky = woRayleighSkyDoP( cosGamma, u.optMeta.y );
		float3 polAxis = cross( viewToSky, sunDir );
		const float axisLen = length( polAxis );
		polAxis = axisLen > 1e-5f ? ( polAxis / axisLen ) : camR;
		const float px = dot( polAxis, camR );
		const float py = dot( polAxis, camU );
		const float psiSky = ( abs( px ) + abs( py ) > 1e-12f ) ? atan2( py, px ) : 0.0f;

		qOut = dopSky * cos( 2.0f * psiSky );
		uOut = dopSky * sin( 2.0f * psiSky );
		dopTotal = dopSky;

		preSpecRgb = s.specRadianceFlag.xyz;
		if ( polEnabled ) {
			const float t = woApplyLinearPolarizer( 1.0f, qOut, uOut, polAngle, tauMax, tauMin );
			postSpecRgb = preSpecRgb * t;
		} else {
			postSpecRgb = preSpecRgb;
		}
	} else {
		// Physical Dielectric Fresnel s- vs p-Polarized Specular + Submerged Diffuse Substrate
		const float cosI = s.incidentDirCos.w > 0.0f ? clamp( s.incidentDirCos.w, 0.0f, 1.0f )
													 : clamp( dot( N, V ), 0.0f, 1.0f );
		const float n2 = s.normalAndIor.w > 1.0f ? s.normalAndIor.w : u.optMeta.x;
		const float2 rsp = woFresnelDielectricSp( cosI, 1.0f, n2 );
		const float Rs = rsp.x;
		const float Rp = rsp.y;
		const float Ravg = 0.5f * ( Rs + Rp );
		const float dopSpec = ( Rs + Rp ) > 1e-8f ? abs( Rs - Rp ) / ( Rs + Rp ) : 0.0f;

		// s-polarization axis is perpendicular to plane of incidence spanned by (V, N)
		float3 sAxis = cross( V, N );
		const float sLen = length( sAxis );
		sAxis = sLen > 1e-5f ? ( sAxis / sLen ) : camR;
		const float sx = dot( sAxis, camR );
		const float sy = dot( sAxis, camU );
		const float psiS = ( abs( sx ) + abs( sy ) > 1e-12f ) ? atan2( sy, sx ) : 0.0f;

		const float specScale = max( s.diffRadiancePad.w, 0.0f );
		preSpecRgb = s.specRadianceFlag.xyz * ( Ravg * specScale );

		// Submerged diffuse light transmitted through interface (T_s = 1 - R_s, T_p = 1 - R_p)
		// Note T_p >= T_s -> submerged light is slightly p-polarized (orthogonal to s-glare!)
		const float Ts = 1.0f - Rs;
		const float Tp = 1.0f - Rp;
		const float Tavg = 0.5f * ( Ts + Tp );
		const float dopDiff = ( Ts + Tp ) > 1e-8f ? ( Tp - Ts ) / ( Ts + Tp ) : 0.0f;
		preDiffRgb = s.diffRadiancePad.xyz * Tavg;

		const float c2s = cos( 2.0f * psiS );
		const float s2s = sin( 2.0f * psiS );
		// Specular is s-polarized (+c2s, +s2s); transmitted diffuse is weakly p-polarized (-c2s, -s2s)
		const float specLum = wo_detail::luminanceRgb( preSpecRgb );
		const float diffLum = wo_detail::luminanceRgb( preDiffRgb );
		const float totalLum = max( specLum + diffLum, 1e-8f );

		const float qSpec = dopSpec * c2s;
		const float uSpec = dopSpec * s2s;
		const float qDiff = -dopDiff * c2s;
		const float uDiff = -dopDiff * s2s;

		// Combined compact 2-channel normalized Stokes (q, u) for RG8Snorm storage
		qOut = clamp( ( specLum * qSpec + diffLum * qDiff ) / totalLum, -1.0f, 1.0f );
		uOut = clamp( ( specLum * uSpec + diffLum * uDiff ) / totalLum, -1.0f, 1.0f );
		dopTotal = length( float2( qOut, uOut ) );

		if ( polEnabled ) {
			const float tSpec = woApplyLinearPolarizer( 1.0f, qSpec, uSpec, polAngle, tauMax, tauMin );
			const float tDiff = woApplyLinearPolarizer( 1.0f, qDiff, uDiff, polAngle, tauMax, tauMin );
			postSpecRgb = preSpecRgb * tSpec;
			postDiffRgb = preDiffRgb * tDiff;
		} else {
			postSpecRgb = preSpecRgb;
			postDiffRgb = preDiffRgb;
		}
	}

	// Unified canonical AoLP in (-pi/2, pi/2] across sky and dielectric surfaces (finite 0 when unpolarized).
	psiTotal = wo_detail::stokesPolarizationAngleRad( qOut, uOut );

	const float3 finalRgb = postSpecRgb + postDiffRgb;
	outStokesQuTex.write( half4( half( qOut ), half( uOut ), 0.0h, 1.0h ), tid );
	outFilteredTex.write( half4( half3( finalRgb ), 1.0h ), tid );

	if ( u.dimsAndFlags.w != 0u ) {
		PolarizedPixelResult res{};
		res.filteredRgbDoP = float4( finalRgb, dopTotal );
		res.preSpecDiffPsi =
			float4( wo_detail::luminanceRgb( preSpecRgb ), wo_detail::luminanceRgb( postSpecRgb ),
					wo_detail::luminanceRgb( postDiffRgb ), psiTotal );
		results[idx] = res;
	}
}

// ============================================================================
// Kernel 3A: Multi-Bounce Hardware RT Specular/Refractive Chain
//            (Uses real Metal 3/4 `raytracing::intersector` on M5 Max RT cores!)
// ============================================================================
kernel void rtSpecularChainKernel( constant RtSpecularUniforms& u [[buffer( 0 )]],
								   device const RtTriangleMaterial* mats [[buffer( 1 )]],
								   device RtSpecularReservoir* outReservoirs [[buffer( 2 )]],
								   device float4* outLinear [[buffer( 3 )]],
								   raytracing::primitive_acceleration_structure sceneAccel [[buffer( 4 )]],
								   texture2d<half, access::write> outTex [[texture( 0 )]],
								   uint2 tid [[thread_position_in_grid]] ) {
	const uint w = u.dimsAndBounces.x;
	const uint h = u.dimsAndBounces.y;
	if ( tid.x >= w || tid.y >= h ) {
		return;
	}
	const uint idx = tid.y * w + tid.x;
	const uint maxBounces = u.dimsAndBounces.z & kWoRtBouncesMask;
	const bool writeLinear = ( u.dimsAndBounces.z & kWoRtFlagWriteLinear ) != 0u;
	const float roughCutoff = u.restirParams.w;

	const float2 ndc = ( ( float2( tid ) + 0.5f ) / float2( float( w ), float( h ) ) ) * 2.0f - 1.0f;
	const float tanHalfFov = u.camPosFov.w;
	const float aspect = u.camForwardAsp.w;
	const float bias = u.camRightBias.w;
	const float maxDist = u.camUpMaxDist.w;

	float3 ro = u.camPosFov.xyz;
	float3 rd = normalize( u.camForwardAsp.xyz + u.camRightBias.xyz * ( ndc.x * aspect * tanHalfFov ) +
						   u.camUpMaxDist.xyz * ( -ndc.y * tanHalfFov ) );

	raytracing::intersector<raytracing::triangle_data> inter;
	inter.assume_geometry_type( raytracing::geometry_type::triangle );
	inter.force_opacity( raytracing::forced_opacity::opaque );

	float3 radiance = float3( 0.0f );
	float3 throughput = float3( 1.0f );
	float totalDist = 0.0f;
	float3 firstBounceDir = rd;
	uint bounceCount = 0u;

	for ( uint b = 0u; b <= maxBounces; ++b ) {
		auto hit = inter.intersect( raytracing::ray( ro, rd, bias, maxDist ), sceneAccel );
		if ( hit.type != raytracing::intersection_type::triangle ) {
			break;
		}
		const RtTriangleMaterial mat = mats[hit.primitive_id];
		const float3 hitPos = ro + rd * hit.distance;
		totalDist += hit.distance;

		float3 N = normalize( mat.normalAndType.xyz );
		const bool entering = ( dot( rd, N ) < 0.0f );
		if ( !entering ) {
			N = -N;
		}
		const uint matType = uint( mat.normalAndType.w + 0.5f );

		// Accumulate emission from hit surface
		radiance += throughput * mat.emissiveAndIor.xyz;

		if ( matType == kWoMatEmissive || matType == kWoMatDiffuse || b == maxBounces ) {
			break;
		}

		if ( matType == kWoMatSpecularMirror ) {
			if ( mat.albedoRoughness.w > roughCutoff ) {
				break;
			}
			// Exact specular reflection (mirror puddle / wet stone wall / polished metal)
			const float3 nextDir = reflect( rd, N );
			if ( b == 0u ) {
				firstBounceDir = nextDir;
			}
			throughput *= mat.albedoRoughness.xyz;
			ro = hitPos + N * bias;
			rd = normalize( nextDir );
			++bounceCount;
		} else if ( matType == kWoMatDielectricRefractive ) {
			// Exact Snell refraction with Fresnel reflection fallback (total internal reflection)
			const float ior = max( mat.emissiveAndIor.w, 1.01f );
			const float n1 = entering ? 1.0f : ior;
			const float n2 = entering ? ior : 1.0f;
			const float eta = n1 / n2;
			const float cosI = clamp( dot( -rd, N ), 0.0f, 1.0f );
			const float2 rsp = woFresnelDielectricSp( cosI, n1, n2 );
			const float F = 0.5f * ( rsp.x + rsp.y );
			const float3 refr = refract( rd, N, eta );
			if ( length_squared( refr ) < 1e-6f || F > 0.95f ) {
				rd = normalize( reflect( rd, N ) );
				ro = hitPos + N * bias;
				throughput *= mat.albedoRoughness.xyz * F;
			} else {
				rd = normalize( refr );
				ro = hitPos - N * bias;
				throughput *= mat.albedoRoughness.xyz * ( 1.0f - F );
			}
			if ( b == 0u ) {
				firstBounceDir = rd;
			}
			++bounceCount;
		}
	}

	const uint distHalfBits = uint( as_type<uint16_t>( half( min( totalDist * 0.01f, 65000.0f ) ) ) );
	RtSpecularReservoir res{};
	res.sampleDirOct = wo_detail::packOct32( firstBounceDir );
	res.distHalfAndMBounces = distHalfBits | ( 1u << 16u ) | ( ( bounceCount & 0xFFu ) << 24u );
	res.radRgHalf = wo_detail::packHalf2( radiance.x, radiance.y );
	res.radBValidHalf = wo_detail::packHalf2( radiance.z, totalDist > 0.0f ? 1.0f : 0.0f );
	outReservoirs[idx] = res;

	outTex.write( half4( half3( radiance ), 1.0h ), tid );
	if ( writeLinear ) {
		outLinear[idx] = float4( radiance, float( bounceCount ) );
	}
}

// ============================================================================
// Kernel 3B: ReSTIR Specular Reservoir Reuse (Temporal + Spatial Similarity)
// ============================================================================
kernel void rtSpecularRestirReuseKernel( constant RtSpecularUniforms& u [[buffer( 0 )]],
										 device const RtSpecularReservoir* srcRes [[buffer( 1 )]],
										 device const RtSpecularReservoir* prevRes [[buffer( 2 )]],
										 device RtSpecularReservoir* dstRes [[buffer( 3 )]],
										 device float4* outLinear [[buffer( 4 )]],
										 constant RtSpecularPrevCamera& prevCam [[buffer( 5 )]],
										 texture2d<half, access::write> outTex [[texture( 0 )]],
										 texture2d<half, access::read> motionPxTex [[texture( 1 )]],
										 uint2 tid [[thread_position_in_grid]] ) {
	const uint w = u.dimsAndBounces.x;
	const uint h = u.dimsAndBounces.y;
	if ( tid.x >= w || tid.y >= h ) {
		return;
	}
	const uint idx = tid.y * w + tid.x;
	const bool writeLinear = ( u.dimsAndBounces.z & kWoRtFlagWriteLinear ) != 0u;
	const bool hasMotionTex = ( u.dimsAndBounces.z & kWoRtFlagHasMotionTex ) != 0u;
	const bool hasPrevCam = ( u.dimsAndBounces.z & kWoRtFlagHasPrevCamera ) != 0u;
	const RtSpecularReservoir center = srcRes[idx];
	const float2 rg0 = wo_detail::unpackHalf2( center.radRgHalf );
	const float2 bv0 = wo_detail::unpackHalf2( center.radBValidHalf );
	float3 radAccum = float3( rg0.x, rg0.y, bv0.x );
	float weightTotal = 1.0f;

	const float3 dir0 = wo_detail::unpackOct32( center.sampleDirOct );
	const float distM0 = float( as_type<half>( uint16_t( center.distHalfAndMBounces & 0xFFFFu ) ) );
	const uint curM = ( center.distHalfAndMBounces >> 16u ) & 0xFFu;
	const uint bounces0 = ( center.distHalfAndMBounces >> 24u ) & 0xFFu;
	uint accumM = curM;

	// Temporal reuse with motion-vector or virtual-point camera reprojection (zero-cost fast path when static).
	if ( u.dimsAndBounces.w > 0u && bv0.y > 0.5f ) {
		int2 prevPx = int2( tid );
		bool prevInBounds = true;
		if ( hasMotionTex && motionPxTex.get_width() >= w && motionPxTex.get_height() >= h ) {
			const float2 mvPx = float2( motionPxTex.read( tid ).xy );
			if ( all( isfinite( mvPx ) ) ) {
				prevPx = int2( round( float2( tid ) + mvPx ) );
				prevInBounds = ( prevPx.x >= 0 && prevPx.y >= 0 && prevPx.x < int( w ) && prevPx.y < int( h ) );
			} else {
				prevInBounds = false;
			}
		} else if ( hasPrevCam && distM0 > 1e-4f ) {
			// Virtual reflected image point reprojection into previous-frame camera basis.
			const float2 ndc = ( ( float2( tid ) + 0.5f ) / float2( float( w ), float( h ) ) ) * 2.0f - 1.0f;
			const float3 primaryRd = normalize(
				u.camForwardAsp.xyz + u.camRightBias.xyz * ( ndc.x * u.camForwardAsp.w * u.camPosFov.w ) +
				u.camUpMaxDist.xyz * ( -ndc.y * u.camPosFov.w ) );
			const float3 virtualWorldP = u.camPosFov.xyz + primaryRd * ( distM0 * 100.0f );
			const float3 toPrev = virtualWorldP - prevCam.camPosFov.xyz;
			const float pz = dot( toPrev, prevCam.camForwardAsp.xyz );
			if ( pz > 1e-3f ) {
				const float prevTan = max( prevCam.camPosFov.w, 1e-5f );
				const float prevAsp = max( prevCam.camForwardAsp.w, 1e-5f );
				const float pxNdc = dot( toPrev, prevCam.camRightPad.xyz ) / ( pz * prevAsp * prevTan );
				const float pyNdc = -dot( toPrev, prevCam.camUpPad.xyz ) / ( pz * prevTan );
				const float2 prevF =
					( float2( pxNdc, pyNdc ) * 0.5f + 0.5f ) * float2( float( w ), float( h ) ) - 0.5f;
				if ( all( isfinite( prevF ) ) ) {
					prevPx = int2( round( prevF ) );
					prevInBounds =
						( prevPx.x >= 0 && prevPx.y >= 0 && prevPx.x < int( w ) && prevPx.y < int( h ) );
				} else {
					prevInBounds = false;
				}
			} else {
				prevInBounds = false;
			}
		}

		if ( prevInBounds ) {
			const uint prevIdx = uint( prevPx.y ) * w + uint( prevPx.x );
			const RtSpecularReservoir hist = prevRes[prevIdx];
			const float2 hv = wo_detail::unpackHalf2( hist.radBValidHalf );
			const float3 dirH = wo_detail::unpackOct32( hist.sampleDirOct );
			const float distMH = float( as_type<half>( uint16_t( hist.distHalfAndMBounces & 0xFFFFu ) ) );
			const uint histM = ( hist.distHalfAndMBounces >> 16u ) & 0xFFu;
			const float relDist = abs( distMH - distM0 ) / max( distM0, 0.01f );
			if ( hv.y > 0.5f && dot( dir0, dirH ) > 0.98f && relDist < 0.08f ) {
				const float2 hrg = wo_detail::unpackHalf2( hist.radRgHalf );
				const float histW = min( float( histM ), u.restirParams.z ) * 0.25f;
				radAccum += float3( hrg.x, hrg.y, hv.x ) * histW;
				weightTotal += histW;
				accumM = histM + curM;
			}
		}
	}

	// Spatial reuse across rotated Vogel-disk neighbors honoring restirParams.xy (count & radius)
	const uint spatialCount = min( uint( max( u.restirParams.x, 0.0f ) + 0.5f ), 8u );
	const float spatialRadius = max( u.restirParams.y, 0.0f );
	if ( spatialCount > 0u && spatialRadius > 0.5f && bv0.y > 0.5f ) {
		const uint seed = ( tid.x * 1664525u ) ^ ( tid.y * 1013904223u ) ^ ( u.dimsAndBounces.w * 2654435761u );
		const float baseAngle = float( seed & 0xFFFFu ) * ( 6.28318530718f / 65536.0f );
		constexpr float kGoldenAngle = 2.39996322973f;
		for ( uint k = 0u; k < spatialCount; ++k ) {
			const float fracR = sqrt( ( float( k ) + 0.5f ) / float( spatialCount ) );
			const float ang = baseAngle + float( k ) * kGoldenAngle;
			const int2 off = int2( round( float2( cos( ang ), sin( ang ) ) * ( fracR * spatialRadius ) ) );
			const int2 nPx = int2( tid ) + off;
			if ( ( off.x == 0 && off.y == 0 ) || nPx.x < 0 || nPx.y < 0 || nPx.x >= int( w ) ||
				 nPx.y >= int( h ) ) {
				continue;
			}
			const RtSpecularReservoir nbr = srcRes[uint( nPx.y ) * w + uint( nPx.x )];
			const float2 nbv = wo_detail::unpackHalf2( nbr.radBValidHalf );
			if ( nbv.y <= 0.5f ) {
				continue;
			}
			const float3 dirN = wo_detail::unpackOct32( nbr.sampleDirOct );
			const float distMN = float( as_type<half>( uint16_t( nbr.distHalfAndMBounces & 0xFFFFu ) ) );
			const float relDistN = abs( distMN - distM0 ) / max( distM0, 0.01f );
			const float dirCos = dot( dir0, dirN );
			if ( dirCos > 0.98f && relDistN < 0.08f ) {
				const float2 nrg = wo_detail::unpackHalf2( nbr.radRgHalf );
				const float simW = clamp( ( dirCos - 0.98f ) / 0.02f, 0.0f, 1.0f ) *
								   clamp( 1.0f - relDistN / 0.08f, 0.0f, 1.0f );
				const float spatialW = 0.5f * simW / float( spatialCount );
				radAccum += float3( nrg.x, nrg.y, nbv.x ) * spatialW;
				weightTotal += spatialW;
			}
		}
	}

	const float3 resolved = radAccum / max( weightTotal, 1e-6f );
	RtSpecularReservoir updated = center;
	const uint nextM = min( accumM, min( max( uint( u.restirParams.z ), 1u ), 255u ) );
	updated.distHalfAndMBounces = ( center.distHalfAndMBounces & 0xFFFFu ) | ( ( nextM & 0xFFu ) << 16u ) |
								  ( ( bounces0 & 0xFFu ) << 24u );
	updated.radRgHalf = wo_detail::packHalf2( resolved.x, resolved.y );
	updated.radBValidHalf = wo_detail::packHalf2( resolved.z, bv0.y );
	dstRes[idx] = updated;

	outTex.write( half4( half3( resolved ), 1.0h ), tid );
	if ( writeLinear ) {
		outLinear[idx] = float4( resolved, float( bounces0 ) );
	}
}

// ============================================================================
// Kernel 4A: DoF- & Motion-Coupled 16x16 Tile VRS Classifier
//            Uses conservative tile-minimum blur so sharp focal zones NEVER
//            lose resolution while bokeh (CoC > 8 px) & whip-pan drop to 2x2/4x4!
// ============================================================================
kernel void vrsClassifyTilesKernel(
	constant VrsUniforms& u [[buffer( 0 )]], device const float4* depthMotion [[buffer( 1 )]],
	device uint8_t* outTileRates [[buffer( 2 )]], device atomic_uint* statsAtomic [[buffer( 3 )]],
	uint2 tgId [[threadgroup_position_in_grid]], uint2 lid [[thread_position_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]] ) {
	const uint w = u.dimsAndTiles.x;
	const uint h = u.dimsAndTiles.y;
	const uint tilesX = u.dimsAndTiles.z;
	const uint2 px = tgId * kWoVrsTileSize + lid;

	// Exact per-pixel conservative shading rate from BOTH thin-lens CoC and motion velocity!
	uint pixRate = kWoVrsRate4x4;
	if ( px.x < w && px.y < h ) {
		const float4 dm = depthMotion[px.y * w + px.x];
		if ( dm.w <= 0.5f ) {
			// Sky or invalid depth pixel: stay conservatively 1x1 so silhouette edges and sky tiles
			// never get misclassified as 1 cm near-plane bokeh (4x4).
			pixRate = kWoVrsRate1x1;
		} else {
			const float depthCm = dm.x;
			const float motionPx = length( dm.yz );
			const float cocPx = woComputeCoCPixels( depthCm, u.lensParams.x, u.lensParams.y, u.lensParams.z,
													u.lensParams.w, float( h ) );
			const uint rateCoc = ( cocPx >= u.thresholds.y )
									 ? kWoVrsRate4x4
									 : ( cocPx >= u.thresholds.x ? kWoVrsRate2x2 : kWoVrsRate1x1 );
			const uint rateMot = ( motionPx >= u.thresholds.w )
									 ? kWoVrsRate4x4
									 : ( motionPx >= u.thresholds.z ? kWoVrsRate2x2 : kWoVrsRate1x1 );
			pixRate = max( rateCoc, rateMot );
		}
	}

	// Fast 2-stage SIMD-group + threadgroup minimum reduction across all 256 pixels in tile:
	// if EVEN ONE pixel in the 16x16 tile is in sharp focus & low motion, the entire tile stays 1x1!
	const uint simdMinRate = simd_min( pixRate );
	threadgroup uint tgMins[8];
	if ( simdLane == 0u ) {
		tgMins[simdGroup] = simdMinRate;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( simdGroup == 0u && simdLane == 0u ) {
		uint tileRate = tgMins[0];
		for ( uint g = 1u; g < 8u; ++g ) {
			tileRate = min( tileRate, tgMins[g] );
		}
		outTileRates[tgId.y * tilesX + tgId.x] = uint8_t( tileRate );
		atomic_fetch_add_explicit( &statsAtomic[tileRate], 1u, memory_order_relaxed );
		atomic_fetch_add_explicit( &statsAtomic[3], 1u, memory_order_relaxed );
	}
}

// ============================================================================
// Kernel 4B: Coherent SIMD-Compacted VRS Tile Deferred Shading Pass
//            Packs coarse 2x2 (64 threads = 2 SIMD-groups) and 4x4 (16 threads
//            = 1 SIMD-group) shading work into contiguous leading lanes so the
//            remaining SIMD-groups retire immediately with ZERO divergence!
// ============================================================================
kernel void vrsDeferredShadeKernel( constant VrsUniforms& u [[buffer( 0 )]],
									device const float4* depthMotion [[buffer( 1 )]],
									device const uint8_t* tileRates [[buffer( 2 )]],
									texture2d<half, access::write> outShaded [[texture( 0 )]],
									uint2 tgId [[threadgroup_position_in_grid]],
									uint2 lid [[thread_position_in_threadgroup]] ) {
	const uint w = u.dimsAndTiles.x;
	const uint h = u.dimsAndTiles.y;
	const uint tilesX = u.dimsAndTiles.z;
	const uint2 px = tgId * kWoVrsTileSize + lid;
	const bool inBounds = ( px.x < w && px.y < h );

	const bool useVrs = ( u.lensParams.x > 0.5f );
	const uint rate = useVrs ? uint( tileRates[tgId.y * tilesX + tgId.x] ) : kWoVrsRate1x1;
	const uint stepShift = ( rate == kWoVrsRate4x4 ) ? 2u : ( ( rate == kWoVrsRate2x2 ) ? 1u : 0u );
	const uint blocksPerDim = kWoVrsTileSize >> stepShift; // 16, 8, or 4
	const uint totalBlocks = blocksPerDim * blocksPerDim;  // 256, 64, or 16
	const uint linearTid = lid.y * kWoVrsTileSize + lid.x;

	threadgroup half4 tgBlock[256];

	if ( linearTid < totalBlocks ) {
		const uint bx = linearTid % blocksPerDim;
		const uint by = linearTid / blocksPerDim;
		const uint step = 1u << stepShift;
		const uint halfStep = step >> 1u;
		const uint2 samplePx = min(
			tgId * kWoVrsTileSize + uint2( ( bx << stepShift ) + halfStep, ( by << stepShift ) + halfStep ),
			uint2( w - 1u, h - 1u ) );
		const float4 dm = depthMotion[samplePx.y * w + samplePx.x];

		// Representative heavy multi-light PBR shading work (24 lights x GGX lobe)
		const float3 N =
			normalize( float3( sin( float( samplePx.x ) * 0.03f ), cos( float( samplePx.y ) * 0.03f ), 2.0f ) );
		const float3 V = normalize( float3( 0.2f, -0.3f, 0.93f ) );
		float3 acc = float3( 0.0f );
		for ( uint l = 0u; l < 24u; ++l ) {
			const float a = float( l ) * 0.26179938f + dm.x * 0.002f;
			const float3 L = normalize( float3( cos( a ) * 0.6f, sin( a ) * 0.6f, 0.7f ) );
			const float3 H = normalize( V + L );
			const float ndl = saturate( dot( N, L ) );
			const float ndh = saturate( dot( N, H ) );
			const float spec = pow( ndh, 32.0f ) * 0.35f;
			acc += float3( 0.55f + 0.35f * sin( a ), 0.45f + 0.25f * cos( a ), 0.6f ) * ( ndl * 0.3f + spec );
		}
		tgBlock[linearTid] = half4( half3( acc ), 1.0h );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( inBounds ) {
		const uint bx = lid.x >> stepShift;
		const uint by = lid.y >> stepShift;
		outShaded.write( tgBlock[by * blocksPerDim + bx], px );
	}
}
