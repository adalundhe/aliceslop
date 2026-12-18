// ============================================================================
// Hillaire (EGSR / SIGGRAPH 2020) Production Multi-Scattering Physical Sky,
// Ozone Blue-Hour, Lunar Phases, Starfield, Aurora Borealis & Live GGX IBL
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_PHYSICAL_SKY_ATMOSPHERE_H
#include "PhysicalSkyAtmosphere.h"
#endif

using namespace metal;
using namespace engine::render::lighting;

namespace sky_detail {

inline float3 sampleTransmittance( texture2d<float, access::sample> transLut, float rKm, float mu ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = skyTransmittanceUvFromRMu( rKm, mu );
	return transLut.sample( sLin, uv ).rgb;
}

inline float3 sampleTransmittanceFast( texture2d<float, access::sample> transLut, float rKm, float r2,
									   float mu ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float kAtmoTopSq = kSkyAtmosphereTopKm * kSkyAtmosphereTopKm;
	const float kPlanetSq = kSkyPlanetRadiusKm * kSkyPlanetRadiusKm;
	constexpr float kAtmoH = 1132.254388377453f;
	constexpr float kInvAtmoH = 1.0f / kAtmoH;
	const float r = clamp( rKm, kSkyPlanetRadiusKm, kSkyAtmosphereTopKm );
	const float rc2 = clamp( r2, kPlanetSq, kAtmoTopSq );
	const float rho = sqrt( max( rc2 - kPlanetSq, 0.0f ) );
	const float disc = max( fma( rc2, fma( mu, mu, -1.0f ), kAtmoTopSq ), 0.0f );
	const float d = fma( -r, mu, sqrt( disc ) );
	const float dMin = kSkyAtmosphereTopKm - r;
	const float dMax = rho + kAtmoH;
	const float span = dMax - dMin;
	const float xMu = ( span > 1e-5f ) ? saturate( ( d - dMin ) / span ) : 0.0f;
	const float xR = saturate( rho * kInvAtmoH );
	return transLut.sample( sLin, float2( xMu, xR ) ).rgb;
}

inline float3 sampleMultiScatter( texture2d<float, access::sample> msLut, float rKm, float cosSunZenith ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float kInvAtmoThick = 1.0f / kSkyAtmosphereThicknessKm;
	const float u = saturate( fma( cosSunZenith, 0.5f, 0.5f ) );
	const float v = saturate( ( rKm - kSkyPlanetRadiusKm ) * kInvAtmoThick );
	return msLut.sample( sLin, float2( u, v ) ).rgb;
}

inline bool skyRayHitsPlanet( float3 ro, float3 rd, float r2, float radiusSq ) {
	const float c = r2 - radiusSq;
	if ( c <= 0.0f ) {
		return true;
	}
	const float b = dot( ro, rd );
	return ( b < 0.0f ) && ( fma( b, b, -c ) >= 0.0f );
}

inline void skySampleMediumFast( float hKm, constant SkyAtmosphereUniforms& u, float invNegHR,
								 float invNegHM, bool hasOzone, thread float3& outScatterR,
								 thread float3& outScatterM, thread float3& outExtinction ) {
	const float h = clamp( hKm, 0.0f, kSkyAtmosphereThicknessKm );
	const float dR = exp( h * invNegHR );
	const float dM = exp( h * invNegHM );

	float dO = 0.0f;
	if ( hasOzone ) {
		const float kInvOzoneHalfW = 1.0f / kSkyOzoneHalfWidthKm;
		const float tent = fma( -fabs( h - kSkyOzonePeakAltitudeKm ), kInvOzoneHalfW, 1.0f );
		dO = max( tent, 0.0f ) * u.ozoneAbsorbAndMult.w;
	}

	outScatterR = u.rayleighScatterH.rgb * dR;
	const float sM = u.mieScatterExtG.x * dM;
	const float tM = u.mieScatterExtG.y * dM;
	outScatterM = float3( sM );
	outExtinction = outScatterR + float3( tM ) + u.ozoneAbsorbAndMult.rgb * dO;
}

inline float2 skyViewUvFromDirFast( float3 dirZUp ) {
	constexpr float kInvTwoPi = 0.15915494309189533577f;
	constexpr float kInvHalfPi = 0.63661977236758134308f;
	const float az = atan2( dirZUp.y, dirZUp.x );
	const float u = select( az, az + kSkyTwoPi, az < 0.0f ) * kInvTwoPi;
	const float elev = asin( clamp( dirZUp.z, -1.0f, 1.0f ) );
	const float s = 0.5f * sqrt( fabs( elev ) * kInvHalfPi );
	const float v = ( elev >= 0.0f ) ? ( 0.5f + s ) : ( 0.5f - s );
	return saturate( float2( u, v ) );
}

// Fast 3D hash for procedural starfield and aurora ribbon noise.
inline float hash31( float3 p ) {
	p = fract( p * 0.1031f );
	p += dot( p, p.yzx + 33.33f );
	return fract( ( p.x + p.y ) * p.z );
}

// Procedural starfield + inclined Milky Way galactic dust band + night sky airglow (cd/m^2).
inline float3 evalStarsMilkyWayAirglow( float3 rd, float3 spaceTrans, constant SkyAtmosphereUniforms& u ) {
	if ( rd.z <= 0.0f ) {
		return float3( 0.0f );
	}
	// Physical night airglow (Zenith ~ airglowLux / pi, brightening mildly toward horizon via van Rhijn)
	const float vanRhijn = 1.0f / sqrt( max( rd.z * rd.z + 0.08f, 0.08f ) );
	const float airglowLum = u.auroraAndNight.z * kSkyInvPi * ( 0.72f + 0.28f * vanRhijn );
	float3 nightRgb = float3( 0.55f, 0.85f, 1.35f ) * airglowLum;

	if ( ( u.lutDimsB.z & kSkyFlagStarsAndMilkyWay ) != 0u && u.auroraAndNight.y > 1e-4f ) {
		// Galactic plane inclined ~62.8 deg from celestial equator
		const float3 galNorth = normalize( float3( 0.42f, -0.78f, 0.46f ) );
		const float galLat = fabs( dot( rd, galNorth ) );
		const float milkyBand = exp( -galLat * galLat * 26.0f );
		const float dustLane = 0.65f + 0.35f * sin( rd.x * 19.0f + rd.y * 13.0f ) * cos( rd.z * 17.0f );
		const float3 milkyRgb = float3( 0.78f, 0.86f, 1.12f ) * ( milkyBand * dustLane * 0.00055f );

		// Sharp multi-cell procedural stars with Planckian color variation
		const float3 cellCoord = floor( rd * 240.0f );
		const float h = hash31( cellCoord );
		float3 starRgb = float3( 0.0f );
		if ( h > 0.985f ) {
			const float3 cellCenter = normalize( cellCoord + 0.5f );
			const float ang = length( rd - cellCenter ) * 240.0f;
			const float core = exp( -ang * ang * 22.0f );
			const float mag = pow( ( h - 0.985f ) / 0.015f, 2.2f );
			const float tempHash = hash31( cellCoord + 17.3f );
			const float3 tint = mix( float3( 1.25f, 0.85f, 0.62f ), float3( 0.75f, 0.88f, 1.35f ), tempHash );
			starRgb = tint * ( core * mag * 0.018f );
		}
		nightRgb += ( milkyRgb + starRgb ) * u.auroraAndNight.y * spaceTrans;
	}
	return nightRgb;
}

inline float auroraRibbonSheet( float2 p, float tAnim, float phaseShift ) {
	const float wave =
		sin( p.x * 2.4f + tAnim + phaseShift ) * 0.45f + cos( p.x * 5.3f - tAnim * 1.4f ) * 0.22f;
	const float distRibbon = fabs( p.y - wave - 0.35f );
	const float curtain = exp( -distRibbon * distRibbon * 6.5f );
	const float rays =
		0.55f + 0.45f * sin( p.x * 16.0f + p.y * 8.0f + tAnim * 2.1f ) * cos( p.x * 9.5f - tAnim );
	return curtain * clamp( rays, 0.15f, 1.0f );
}

// Physical Aurora Borealis geomagnetic curtains:
//   - 557.7 nm emerald green atomic oxygen band peaking around 110-145 km altitude
//   - 630.0 nm crimson-red atomic oxygen band peaking around 190-280 km altitude
inline float3 evalAuroraCurtains( float3 rd, float3 spaceTrans, constant SkyAtmosphereUniforms& u ) {
	if ( ( u.lutDimsB.z & kSkyFlagAurora ) == 0u || u.auroraAndNight.x <= 1e-4f || rd.z <= 0.03f ) {
		return float3( 0.0f );
	}
	const float tAnim = u.secondarySunColorPad.w * 0.35f;
	// Project ray onto lower (115 km) and upper (225 km) ionospheric altitude shells
	const float invZ = 1.0f / max( rd.z, 0.08f );
	const float2 pLow = rd.xy * ( 115.0f * invZ ) * 0.008f;
	const float2 pHigh = rd.xy * ( 225.0f * invZ ) * 0.008f;

	// Lower altitude bright 557.7 nm emerald green oxygen emission
	const float greenBand = ( auroraRibbonSheet( pLow, tAnim, 0.0f ) +
							  0.65f * auroraRibbonSheet( pLow * 1.25f + float2( 0.6f, -0.4f ), tAnim, 1.7f ) ) *
							smoothstep( 0.03f, 0.28f, rd.z ) *
							( 1.0f - 0.35f * smoothstep( 0.55f, 0.98f, rd.z ) );
	// Upper altitude 630.0 nm crimson-red atomic oxygen crown (peaks higher in sky)
	const float redBand = ( auroraRibbonSheet( pHigh, tAnim, 0.25f ) +
							0.55f * auroraRibbonSheet( pHigh * 1.15f + float2( 0.4f, -0.25f ), tAnim, 1.9f ) ) *
						  smoothstep( 0.18f, 0.65f, rd.z );

	const float3 green557nm = float3( 0.10f, 1.00f, 0.36f );
	const float3 crimson630nm = float3( 0.96f, 0.12f, 0.16f );
	const float3 auroraRad =
		( green557nm * greenBand * 0.042f + crimson630nm * redBand * 0.032f ) * u.auroraAndNight.x * spaceTrans;
	return auroraRad;
}

// Integrates one atmospheric ray from worldPosKm along rd for tMaxKm (supports Sun + Moon + DualSun).
inline void integrateAtmosphereRay( float3 roKm, float3 rd, float tMaxKm, uint32_t steps,
									constant SkyAtmosphereUniforms& u,
									texture2d<float, access::sample> transLut,
									texture2d<float, access::sample> msLut, thread float3& outLuminance,
									thread float3& outTransmittance ) {
	const float3 sunDir = u.sunDirAndLux.xyz;
	const float3 sunE = u.sunColorAndEclipse.rgb * u.sunDirAndLux.w;
	const float3 moonDir = u.moonDirAndLux.xyz;
	const float3 moonE = u.moonColorAndPhase.rgb * u.moonDirAndLux.w;
	const bool hasMoon = u.moonDirAndLux.w > 1e-6f;
	const bool hasDual = ( u.lutDimsB.z & kSkyFlagDualSun ) != 0u && u.secondarySunDirLux.w > 1e-6f;
	const bool useMs = ( u.lutDimsB.z & kSkyFlagMultiScattering ) != 0u;
	const bool hasOzone = ( u.lutDimsB.z & kSkyFlagOzone ) != 0u;
	const float invNegHR = -1.0f / ( u.rayleighScatterH.w > 0.1f ? u.rayleighScatterH.w : 8.0f );
	const float invNegHM = -1.0f / ( u.mieScatterExtG.w > 0.05f ? u.mieScatterExtG.w : 1.2f );
	const float kPlanetVisRadiusSq = ( kSkyPlanetRadiusKm - 0.02f ) * ( kSkyPlanetRadiusKm - 0.02f );
	const float mieG = u.mieScatterExtG.z;

	const float cosSun = dot( rd, sunDir );
	const float pSunR = skyRayleighPhase( cosSun );
	const float pSunM = skyMiePhaseCS( cosSun, mieG );

	float pMoonR = 0.0f;
	float pMoonM = 0.0f;
	if ( hasMoon ) {
		const float cosMoon = dot( rd, moonDir );
		pMoonR = skyRayleighPhase( cosMoon );
		pMoonM = skyMiePhaseCS( cosMoon, mieG );
	}

	float pSecR = 0.0f;
	float pSecM = 0.0f;
	float3 secE = float3( 0.0f );
	if ( hasDual ) {
		const float cosSec = dot( rd, u.secondarySunDirLux.xyz );
		pSecR = skyRayleighPhase( cosSec );
		pSecM = skyMiePhaseCS( cosSec, mieG );
		secE = u.secondarySunColorPad.rgb * u.secondarySunDirLux.w;
	}

	float3 L = float3( 0.0f );
	float3 throughput = float3( 1.0f );

	// Non-linear quadratic step distribution: crisp precision in troposphere AND ozone stratosphere!
	float tPrev = 0.0f;
	const float invN = 1.0f / float( max( steps, 4u ) );
	for ( uint32_t i = 0u; i < steps; ++i ) {
		const float f1 = float( i + 1u ) * invN;
		const float t1 = tMaxKm * f1 * f1;
		const float dt = max( t1 - tPrev, 1e-4f );
		const float tMid = 0.5f * ( tPrev + t1 );
		tPrev = t1;

		const float3 pos = fma( rd, float3( tMid ), roKm );
		const float r2 = dot( pos, pos );
		const float invR = rsqrt( max( r2, 1.0f ) );
		const float r = r2 * invR;
		const float h = r - kSkyPlanetRadiusKm;
		const float3 up = pos * invR;

		float3 sR, sM, ext;
		skySampleMediumFast( h, u, invNegHR, invNegHM, hasOzone, sR, sM, ext );
		const float3 stepTrans = exp( -ext * dt );
		const float3 sSum = sR + sM;

		// Primary Sun single + infinite isotropic multi-scattering
		float3 sTotal = float3( 0.0f );
		{
			const float muS = dot( up, sunDir );
			const float visS = skyRayHitsPlanet( pos, sunDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
			const float3 tSun = sampleTransmittanceFast( transLut, r, r2, muS );
			const float3 phaseScatter = fma( sR, float3( pSunR ), sM * pSunM );
			float3 msTerm = float3( 0.0f );
			if ( useMs ) {
				msTerm = sSum * sampleMultiScatter( msLut, r, muS );
			}
			sTotal += sunE * fma( tSun * phaseScatter, float3( visS ), msTerm );
		}

		// Physical Moon scattering (cool lunar Rayleigh + Mie glow!)
		if ( hasMoon ) {
			const float muM = dot( up, moonDir );
			const float visM = skyRayHitsPlanet( pos, moonDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
			const float3 tMoon = sampleTransmittanceFast( transLut, r, r2, muM );
			const float3 phaseM = fma( sR, float3( pMoonR ), sM * pMoonM );
			float3 msM = float3( 0.0f );
			if ( useMs ) {
				msM = sSum * sampleMultiScatter( msLut, r, muM );
			}
			sTotal += moonE * fma( tMoon * phaseM, float3( visM ), msM );
		}

		// Optional Dual-Sun artistic scattering
		if ( hasDual ) {
			const float3 secDir = u.secondarySunDirLux.xyz;
			const float mu2 = dot( up, secDir );
			const float vis2 = skyRayHitsPlanet( pos, secDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
			const float3 t2 = sampleTransmittanceFast( transLut, r, r2, mu2 );
			const float3 phase2 = fma( sR, float3( pSecR ), sM * pSecM );
			float3 ms2 = float3( 0.0f );
			if ( useMs ) {
				ms2 = sSum * sampleMultiScatter( msLut, r, mu2 );
			}
			sTotal += secE * fma( t2 * phase2, float3( vis2 ), ms2 );
		}

		// Exact analytical exponential integration across segment dt (Hillaire 2020 Eq. 4)
		const float3 sInt = ( sTotal * ( float3( 1.0f ) - stepTrans ) ) / max( ext, float3( 1e-6f ) );
		L = fma( throughput, sInt, L );
		throughput *= stepTrans;
	}

	outLuminance = L;
	outTransmittance = throughput;
}

// Cubemap face texel direction (Z-up consistent octahedral/standard cube basis).
inline float3 cubemapDirForFaceUv( uint face, float2 uv ) {
	const float a = uv.x * 2.0f - 1.0f;
	const float b = uv.y * 2.0f - 1.0f;
	switch ( face ) {
		case 0u:
			return normalize( float3( 1.0f, -b, -a ) );
		case 1u:
			return normalize( float3( -1.0f, -b, a ) );
		case 2u:
			return normalize( float3( a, 1.0f, b ) );
		case 3u:
			return normalize( float3( a, -1.0f, -b ) );
		case 4u:
			return normalize( float3( a, -b, 1.0f ) );
		default:
			return normalize( float3( -a, -b, -1.0f ) );
	}
}

// Precomputed exact (cos(2*pi*VdC(i)), sin(2*pi*VdC(i))) for 32-tap GGX IBL prefilter.
constant float2 kGgxVdCCosSin32[32] = {
	float2( 1.00000000f, 0.00000000f ),	  float2( -1.00000000f, 0.00000000f ),
	float2( 0.00000000f, 1.00000000f ),	  float2( 0.00000000f, -1.00000000f ),
	float2( 0.70710678f, 0.70710678f ),	  float2( -0.70710678f, -0.70710678f ),
	float2( -0.70710678f, 0.70710678f ),  float2( 0.70710678f, -0.70710678f ),
	float2( 0.92387953f, 0.38268343f ),	  float2( -0.92387953f, -0.38268343f ),
	float2( -0.38268343f, 0.92387953f ),  float2( 0.38268343f, -0.92387953f ),
	float2( 0.38268343f, 0.92387953f ),	  float2( -0.38268343f, -0.92387953f ),
	float2( -0.92387953f, 0.38268343f ),  float2( 0.92387953f, -0.38268343f ),
	float2( 0.98078528f, 0.19509032f ),	  float2( -0.98078528f, -0.19509032f ),
	float2( -0.19509032f, 0.98078528f ),  float2( 0.19509032f, -0.98078528f ),
	float2( 0.55557023f, 0.83146961f ),	  float2( -0.55557023f, -0.83146961f ),
	float2( -0.83146961f, 0.55557023f ),  float2( 0.83146961f, -0.55557023f ),
	float2( 0.83146961f, 0.55557023f ),	  float2( -0.83146961f, -0.55557023f ),
	float2( -0.55557023f, 0.83146961f ),  float2( 0.55557023f, -0.83146961f ),
	float2( 0.19509032f, 0.98078528f ),	  float2( -0.19509032f, -0.98078528f ),
	float2( -0.98078528f, 0.19509032f ),  float2( 0.98078528f, -0.19509032f ),
};

} // namespace sky_detail

// ============================================================================
// Kernel 1: Transmittance LUT (256x64 RGBA16F)
// ============================================================================
kernel void skyTransmittanceLutKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
									   texture2d<half, access::write> transLut [[texture( 0 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.lutDimsA.x || gid.y >= u.lutDimsA.y ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.lutDimsA.x ), float( u.lutDimsA.y ) );
	float rKm, mu;
	skyRMuFromTransmittanceUv( uv, rKm, mu );

	const float3 ro = float3( 0.0f, 0.0f, rKm );
	const float3 rd = float3( sqrt( max( 1.0f - mu * mu, 0.0f ) ), 0.0f, mu );
	const float tTop = skyRaySphereIntersectNearest( ro, rd, kSkyAtmosphereTopKm );
	if ( tTop <= 0.0f ) {
		transLut.write( half4( 1.0h, 1.0h, 1.0h, 1.0h ), gid );
		return;
	}

	constexpr uint32_t kSteps = 24u;
	const float dt = tTop * ( 1.0f / float( kSteps ) );
	const float invNegHR = -1.0f / ( u.rayleighScatterH.w > 0.1f ? u.rayleighScatterH.w : 8.0f );
	const float invNegHM = -1.0f / ( u.mieScatterExtG.w > 0.05f ? u.mieScatterExtG.w : 1.2f );
	const bool hasOzone = ( u.lutDimsB.z & kSkyFlagOzone ) != 0u;
	float3 optDepth = float3( 0.0f );
	for ( uint32_t i = 0u; i < kSteps; ++i ) {
		const float t = ( float( i ) + 0.5f ) * dt;
		const float3 p = fma( rd, float3( t ), ro );
		const float h = length( p ) - kSkyPlanetRadiusKm;
		float3 sR, sM, ext;
		sky_detail::skySampleMediumFast( h, u, invNegHR, invNegHM, hasOzone, sR, sM, ext );
		optDepth = fma( ext, float3( dt ), optDepth );
	}
	const float3 T = exp( -optDepth );
	transLut.write( half4( float4( T, 1.0f ) ), gid );
}

// ============================================================================
// Kernel 2: Infinite-Order Isotropic Multi-Scattering LUT (32x32 RGBA16F)
// SIMD-Group Parallel: 1 threadgroup (32 lanes) per LUT texel -> full 40-core
// M5 Max occupancy + single-instruction simd_sum reduction!
// ============================================================================
kernel void skyMultiScatteringLutKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
										 texture2d<float, access::sample> transLut [[texture( 0 )]],
										 texture2d<half, access::write> msLut [[texture( 1 )]],
										 uint2 tgPos [[threadgroup_position_in_grid]],
										 uint tid [[thread_index_in_threadgroup]] ) {
	const uint32_t dim = u.lutDimsA.z;
	if ( tgPos.x >= dim || tgPos.y >= dim ) {
		return;
	}
	const float2 uv = ( float2( tgPos ) + 0.5f ) / float2( float( dim ) );
	const float cosSunZenith = uv.x * 2.0f - 1.0f;
	const float altKm = uv.y * kSkyAtmosphereThicknessKm;
	const float r0 = kSkyPlanetRadiusKm + clamp( altKm, 0.01f, kSkyAtmosphereThicknessKm - 0.01f );
	const float3 ro = float3( 0.0f, 0.0f, r0 );
	const float3 sunDir =
		normalize( float3( sqrt( max( 1.0f - cosSunZenith * cosSunZenith, 0.0f ) ), 0.0f, cosSunZenith ) );

	const uint32_t numDirs = max( u.lutDimsB.w >> 16u, 8u );
	constexpr uint32_t kMarchSteps = 12u;
	constexpr float kInvMarchSteps = 1.0f / float( kMarchSteps );
	const float kPlanetVisRadiusSq = ( kSkyPlanetRadiusKm - 0.02f ) * ( kSkyPlanetRadiusKm - 0.02f );
	const float invNegHR = -1.0f / ( u.rayleighScatterH.w > 0.1f ? u.rayleighScatterH.w : 8.0f );
	const float invNegHM = -1.0f / ( u.mieScatterExtG.w > 0.05f ? u.mieScatterExtG.w : 1.2f );
	const bool hasOzone = ( u.lutDimsB.z & kSkyFlagOzone ) != 0u;
	const float goldenAngle = 2.39996322972865332f;
	const float invNumDirs = 1.0f / float( numDirs );

	float3 localL2 = float3( 0.0f );
	float3 localFMs = float3( 0.0f );

	for ( uint32_t dIdx = tid; dIdx < numDirs; dIdx += 32u ) {
		const float z = fma( -2.0f * ( float( dIdx ) + 0.5f ), invNumDirs, 1.0f );
		const float rad = sqrt( max( fma( -z, z, 1.0f ), 0.0f ) );
		const float phi = goldenAngle * float( dIdx );
		const float3 rd = float3( rad * cos( phi ), rad * sin( phi ), z );

		const float tGround = skyRaySphereIntersectNearest( ro, rd, kSkyPlanetRadiusKm );
		const float tTop = skyRaySphereIntersectNearest( ro, rd, kSkyAtmosphereTopKm );
		const bool hitsGround = tGround > 0.0f;
		const float tMax = hitsGround ? tGround : max( tTop, 0.1f );
		const float dt = tMax * kInvMarchSteps;

		float3 L2 = float3( 0.0f );
		float3 fMs = float3( 0.0f );
		float3 throughput = float3( 1.0f );

		for ( uint32_t s = 0u; s < kMarchSteps; ++s ) {
			const float t = ( float( s ) + 0.5f ) * dt;
			const float3 p = fma( rd, float3( t ), ro );
			const float r2 = dot( p, p );
			const float invR = rsqrt( max( r2, 1.0f ) );
			const float r = r2 * invR;
			const float h = r - kSkyPlanetRadiusKm;
			const float3 up = p * invR;

			float3 sR, sM, ext;
			sky_detail::skySampleMediumFast( h, u, invNegHR, invNegHM, hasOzone, sR, sM, ext );
			const float3 stepT = exp( -ext * dt );
			const float3 scat = sR + sM;

			const float vis = sky_detail::skyRayHitsPlanet( p, sunDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
			const float3 tSun = sky_detail::sampleTransmittanceFast( transLut, r, r2, dot( up, sunDir ) );

			const float3 fStepInt = ( scat * ( float3( 1.0f ) - stepT ) ) / max( ext, float3( 1e-6f ) );
			fMs = fma( throughput, fStepInt, fMs );
			L2 = fma( throughput * ( fStepInt * ( kSkyInvFourPi * vis ) ), tSun, L2 );
			throughput *= stepT;
		}

		// Ground Lambertian bounce contribution
		if ( hitsGround ) {
			const float3 pG = ro + rd * tGround;
			const float3 upG = normalize( pG );
			const float ndl = max( dot( upG, sunDir ), 0.0f );
			if ( ndl > 0.0f ) {
				const float3 tSunG = sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, ndl );
				L2 += throughput * tSunG * ( u.groundAlbedoOvercast.rgb * kSkyInvPi * ndl );
			}
		}

		localL2 += L2;
		localFMs += fMs;
	}

	// Single-instruction Apple Silicon SIMD-group reduction across all 32 direction lanes!
	const float3 L2Sum = simd_sum( localL2 );
	const float3 fMsSum = simd_sum( localFMs );

	if ( tid == 0u ) {
		const float invDirs = 1.0f / float( numDirs );
		const float3 L2Avg = L2Sum * invDirs;
		const float3 fMsAvg = clamp( fMsSum * invDirs, float3( 0.0f ), float3( 0.92f ) );
		const float3 psiMs = L2Avg / ( float3( 1.0f ) - fMsAvg );
		msLut.write( half4( float4( max( psiMs, float3( 0.0f ) ), 1.0f ) ), tgPos );
	}
}

// ============================================================================
// Kernel 3: SkyView LUT (192x108 RGBA16F) - Rayleigh + Mie + Ozone + Night + Aurora
// ============================================================================
kernel void skyViewLutKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
							  texture2d<float, access::sample> transLut [[texture( 0 )]],
							  texture2d<float, access::sample> msLut [[texture( 1 )]],
							  texture2d<half, access::write> skyViewLut [[texture( 2 )]],
							  uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.lutDimsA.w;
	const uint32_t h = u.lutDimsB.x;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}

	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( w ), float( h ) );
	const float3 rd = skyDirFromViewUv( uv );
	const float obsAltKm = max( u.cameraPosAndAerial.z, 0.002f );
	const float3 ro = float3( 0.0f, 0.0f, kSkyPlanetRadiusKm + obsAltKm );

	const float tGround = skyRaySphereIntersectNearest( ro, rd, kSkyPlanetRadiusKm );
	const float tTop = skyRaySphereIntersectNearest( ro, rd, kSkyAtmosphereTopKm );
	const bool hitsGround = tGround > 0.0f;
	const float tMax = hitsGround ? tGround : max( tTop, 1.0f );

	const uint32_t steps = max( u.lutDimsB.w & 0xFFFFu, 16u );
	float3 lum, trans;
	sky_detail::integrateAtmosphereRay( ro, rd, tMax, steps, u, transLut, msLut, lum, trans );

	if ( hitsGround ) {
		// Physical ground diffuse bounce visible in lower hemisphere of SkyView & IBL
		const float sunNdl = max( u.sunDirAndLux.z, 0.0f );
		const float moonNdl = max( u.moonDirAndLux.z, 0.0f );
		const float3 tSunG = sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, sunNdl );
		const float3 tMoonG = sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, moonNdl );
		const float3 groundDirect = ( u.sunColorAndEclipse.rgb * u.sunDirAndLux.w * tSunG * sunNdl +
									  u.moonColorAndPhase.rgb * u.moonDirAndLux.w * tMoonG * moonNdl ) *
									( u.groundAlbedoOvercast.rgb * kSkyInvPi );
		lum += trans * groundDirect;
	} else {
		// Upper hemisphere space features: Starfield, Milky Way, Airglow, Aurora, Solar Corona during Eclipse
		const float overcastClear = 1.0f - 0.85f * u.groundAlbedoOvercast.w;
		lum += sky_detail::evalStarsMilkyWayAirglow( rd, trans, u ) * overcastClear;
		lum += sky_detail::evalAuroraCurtains( rd, trans, u ) * overcastClear;

		// Eclipse diamond-ring / pearly solar corona glow when eclipseCoverage > 0.5
		const float ecl = u.sunColorAndEclipse.w;
		if ( ecl > 0.1f && u.sunDirAndLux.z > -0.02f ) {
			const float cosS = dot( rd, u.sunDirAndLux.xyz );
			const float ang = acos( clamp( cosS, -1.0f, 1.0f ) );
			const float corona = exp( -ang * 48.0f ) * 120.0f * ecl;
			lum += trans * float3( 1.0f, 0.82f, 0.65f ) * corona;
		}
	}

	// Overcast storm cloud deck flattening/desaturation (conserves energy, softens zenith/horizon gradient)
	const float overcast = u.groundAlbedoOvercast.w;
	if ( overcast > 1e-4f && rd.z > 0.0f ) {
		const float luma = skyLuminance( lum );
		const float3 cloudDeck = float3( 0.88f, 0.93f, 1.00f ) * ( luma * ( 0.35f + 0.30f * rd.z ) );
		lum = mix( lum, cloudDeck, overcast * 0.78f );
	}

	// Store scaled by auto-ranging FP16 lutRadianceScale for 10+ decade dynamic range without Inf/underflow!
	const float invScale = 1.0f / max( u.auroraAndNight.w, 1e-6f );
	const float3 packed = clamp( lum * invScale, float3( 0.0f ), float3( 60000.0f ) );
	const float avgT = ( trans.x + trans.y + trans.z ) * ( 1.0f / 3.0f );
	skyViewLut.write( half4( float4( packed, avgT ) ), gid );
}

// ============================================================================
// Kernel 4: Aerial Perspective 3D Froxel LUT (32x32x32 RGBA16F)
// Single-Pass Cumulative Prefix-Scan along Z (8x fewer raymarch steps!)
// ============================================================================
kernel void skyAerialPerspectiveLutKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
										   texture2d<float, access::sample> transLut [[texture( 0 )]],
										   texture2d<float, access::sample> msLut [[texture( 1 )]],
										   texture3d<half, access::write> aerialLut [[texture( 2 )]],
										   uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t dim = u.lutDimsB.y;
	if ( gid.x >= dim || gid.y >= dim ) {
		return;
	}
	const float2 ndc = ( ( float2( gid ) + 0.5f ) / float2( float( dim ) ) ) * 2.0f - 1.0f;
	const float3 fwd = normalize( u.cameraForwardAndFov.xyz );
	const float3 right = normalize( u.cameraRightAndAspect.xyz );
	const float3 camUp = normalize( cross( right, fwd ) );
	const float tanHalf = u.cameraForwardAndFov.w;
	const float aspect = u.cameraRightAndAspect.w;
	const float3 rd = normalize( fwd + right * ( ndc.x * tanHalf * aspect ) + camUp * ( ndc.y * tanHalf ) );

	const float obsAltKm = max( u.cameraPosAndAerial.z, 0.002f );
	const float3 ro = float3( 0.0f, 0.0f, kSkyPlanetRadiusKm + obsAltKm );
	const float maxDistKm = max( u.cameraPosAndAerial.w, 1.0f );

	const float3 sunDir = u.sunDirAndLux.xyz;
	const float3 sunE = u.sunColorAndEclipse.rgb * u.sunDirAndLux.w;
	const float3 moonDir = u.moonDirAndLux.xyz;
	const float3 moonE = u.moonColorAndPhase.rgb * u.moonDirAndLux.w;
	const bool hasMoon = u.moonDirAndLux.w > 1e-6f;
	const bool useMs = ( u.lutDimsB.z & kSkyFlagMultiScattering ) != 0u;
	const bool hasOzone = ( u.lutDimsB.z & kSkyFlagOzone ) != 0u;
	const float invNegHR = -1.0f / ( u.rayleighScatterH.w > 0.1f ? u.rayleighScatterH.w : 8.0f );
	const float invNegHM = -1.0f / ( u.mieScatterExtG.w > 0.05f ? u.mieScatterExtG.w : 1.2f );
	const float kPlanetVisRadiusSq = ( kSkyPlanetRadiusKm - 0.02f ) * ( kSkyPlanetRadiusKm - 0.02f );
	const float mieG = u.mieScatterExtG.z;
	const float cosSun = dot( rd, sunDir );
	const float pSunR = skyRayleighPhase( cosSun );
	const float pSunM = skyMiePhaseCS( cosSun, mieG );
	float pMoonR = 0.0f;
	float pMoonM = 0.0f;
	if ( hasMoon ) {
		const float cosMoon = dot( rd, moonDir );
		pMoonR = skyRayleighPhase( cosMoon );
		pMoonM = skyMiePhaseCS( cosMoon, mieG );
	}
	const float invScale = 1.0f / max( u.auroraAndNight.w, 1e-6f );

	float3 L = float3( 0.0f );
	float3 throughput = float3( 1.0f );
	float tPrev = 0.0f;
	const float invDim = 1.0f / float( dim );

	for ( uint32_t z = 0u; z < dim; ++z ) {
		const float f1 = float( z + 1u ) * invDim;
		const float t1 = maxDistKm * f1 * f1;
		const float dt = max( t1 - tPrev, 1e-4f );
		const float tMid = 0.5f * ( tPrev + t1 );
		tPrev = t1;

		const float3 pos = fma( rd, float3( tMid ), ro );
		const float r2 = dot( pos, pos );
		const float invR = rsqrt( max( r2, 1.0f ) );
		const float r = r2 * invR;
		const float h = r - kSkyPlanetRadiusKm;
		const float3 up = pos * invR;

		float3 sR, sM, ext;
		sky_detail::skySampleMediumFast( h, u, invNegHR, invNegHM, hasOzone, sR, sM, ext );
		const float3 stepT = exp( -ext * dt );

		const float muS = dot( up, sunDir );
		const float visS = sky_detail::skyRayHitsPlanet( pos, sunDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
		const float3 tSun = sky_detail::sampleTransmittanceFast( transLut, r, r2, muS );
		float3 sTotal = sunE * fma( tSun * fma( sR, float3( pSunR ), sM * pSunM ), float3( visS ),
									( useMs ? ( ( sR + sM ) * sky_detail::sampleMultiScatter( msLut, r, muS ) )
											: float3( 0.0f ) ) );
		if ( hasMoon ) {
			const float muM = dot( up, moonDir );
			const float visM =
				sky_detail::skyRayHitsPlanet( pos, moonDir, r2, kPlanetVisRadiusSq ) ? 0.0f : 1.0f;
			const float3 tMoon = sky_detail::sampleTransmittanceFast( transLut, r, r2, muM );
			sTotal += moonE * ( tMoon * fma( sR, float3( pMoonR ), sM * pMoonM ) * visM );
		}

		const float3 sInt = ( sTotal * ( float3( 1.0f ) - stepT ) ) / max( ext, float3( 1e-6f ) );
		L = fma( throughput, sInt, L );
		throughput *= stepT;

		const float3 packed = clamp( L * invScale, float3( 0.0f ), float3( 60000.0f ) );
		const float avgT = ( throughput.x + throughput.y + throughput.z ) * ( 1.0f / 3.0f );
		aerialLut.write( half4( float4( packed, avgT ) ), uint3( gid.x, gid.y, z ) );
	}
}

// ============================================================================
// Kernel 5: Live Analytical Sky-to-IBL GGX Specular Cubemap Prefilter (64x64x6)
// ============================================================================
kernel void skyPrefilterIblKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
								   constant float4& mipMeta [[buffer( 1 )]],
								   texture2d<half, access::sample> skyViewLut [[texture( 0 )]],
								   texture2d_array<half, access::write> outCubeMip [[texture( 1 )]],
								   uint3 gid [[thread_position_in_grid]] ) {
	(void)u;
	const uint32_t dim = uint32_t( mipMeta.x + 0.5f );
	if ( gid.x >= dim || gid.y >= dim || gid.z >= 6u ) {
		return;
	}
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = ( float2( gid.xy ) + 0.5f ) / float2( float( dim ) );
	const float3 N = sky_detail::cubemapDirForFaceUv( gid.z, uv );
	const float rough = clamp( mipMeta.y, 0.0f, 1.0f );

	if ( rough <= 0.02f ) {
		const half3 c = skyViewLut.sample( sLin, sky_detail::skyViewUvFromDirFast( N ) ).rgb;
		outCubeMip.write( half4( c, 1.0h ), gid.xy, gid.z );
		return;
	}

	const float3 up = ( fabs( N.z ) < 0.99f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
	const float3 T = normalize( cross( up, N ) );
	const float3 B = cross( N, T );

	const float a = rough * rough;
	const float a2m1 = fma( a, a, -1.0f );
	constexpr uint32_t kSamples = 32u;
	constexpr float kInvSamples = 1.0f / float( kSamples );
	float3 accum = float3( 0.0f );
	float wSum = 0.0f;

	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		const float u1 = ( float( i ) + 0.5f ) * kInvSamples;
		const float cosTheta2 = ( 1.0f - u1 ) / fma( a2m1, u1, 1.0f );
		const float ndl = fma( 2.0f, cosTheta2, -1.0f );
		if ( ndl <= 0.0f ) {
			break;
		}
		const float sin2Theta = sqrt( max( fma( -ndl, ndl, 1.0f ), 0.0f ) );
		const float2 cs = sky_detail::kGgxVdCCosSin32[i] * sin2Theta;
		const float3 L = fma( T, float3( cs.x ), fma( B, float3( cs.y ), N * ndl ) );
		accum = fma( float3( skyViewLut.sample( sLin, sky_detail::skyViewUvFromDirFast( L ) ).rgb ),
					 float3( ndl ), accum );
		wSum += ndl;
	}
	const float3 res = ( wSum > 1e-5f ) ? ( accum / wSum ) : float3( 0.0f );
	outCubeMip.write( half4( float4( clamp( res, float3( 0.0f ), float3( 60000.0f ) ), 1.0f ) ), gid.xy,
					  gid.z );
}

// ============================================================================
// Kernel 6: Live 9-Coeff L2 Spherical Harmonics & Ground Lux Integration
// ============================================================================
kernel void skyComputeShKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
								texture2d<float, access::sample> transLut [[texture( 0 )]],
								texture2d<float, access::sample> skyViewLut [[texture( 1 )]],
								device SkyIblShData* outSh [[buffer( 1 )]],
								uint tid [[thread_index_in_threadgroup]] ) {
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );

	// 32 SIMD lanes x 8 Fibonacci samples = 256 spherical samples (zero shared memory, zero barriers!)
	float3 localSh[9];
	for ( uint32_t k = 0u; k < 9u; ++k ) {
		localSh[k] = float3( 0.0f );
	}
	float localSkyLux = 0.0f;

	const float radScale = u.auroraAndNight.w;
	constexpr uint32_t kTotalSamples = 256u;
	const float dOmega = ( 4.0f * kSkyPi ) / float( kTotalSamples );
	const float goldenAngle = 2.39996322972865332f;

	for ( uint32_t j = 0u; j < 8u; ++j ) {
		const uint32_t idx = tid * 8u + j;
		const float z = 1.0f - 2.0f * ( float( idx ) + 0.5f ) / float( kTotalSamples );
		const float r = sqrt( max( 1.0f - z * z, 0.0f ) );
		const float phi = goldenAngle * float( idx );
		const float3 dir = float3( r * cos( phi ), r * sin( phi ), z );

		const float3 rad = skyViewLut.sample( sLin, skyViewUvFromDir( dir ) ).rgb * radScale;

		// Real orthonormal L2 SH basis functions (Ramamoorthi & Hanrahan 2001)
		const float y00 = 0.28209479f;
		const float y1m1 = 0.48860251f * dir.y;
		const float y10 = 0.48860251f * dir.z;
		const float y11 = 0.48860251f * dir.x;
		const float y2m2 = 1.09254843f * dir.x * dir.y;
		const float y2m1 = 1.09254843f * dir.y * dir.z;
		const float y20 = 0.31539157f * ( 3.0f * dir.z * dir.z - 1.0f );
		const float y21 = 1.09254843f * dir.x * dir.z;
		const float y22 = 0.54627422f * ( dir.x * dir.x - dir.y * dir.y );

		const float3 wRad = rad * dOmega;
		localSh[0] += wRad * y00;
		localSh[1] += wRad * y1m1;
		localSh[2] += wRad * y10;
		localSh[3] += wRad * y11;
		localSh[4] += wRad * y2m2;
		localSh[5] += wRad * y2m1;
		localSh[6] += wRad * y20;
		localSh[7] += wRad * y21;
		localSh[8] += wRad * y22;

		if ( dir.z > 0.0f ) {
			localSkyLux += skyLuminance( rad ) * dir.z * dOmega;
		}
	}

	float3 sumSh[9];
	for ( uint32_t k = 0u; k < 9u; ++k ) {
		sumSh[k] = simd_sum( localSh[k] );
	}
	const float diffuseSkyLux = simd_sum( localSkyLux );

	if ( tid == 0u ) {
		// Direct ground horizontal illuminance from Sun + Moon (attenuated by exact TransmittanceLUT &
		// overcast!)
		const float overcastDirect = 1.0f - 0.92f * u.groundAlbedoOvercast.w;
		float directSunLux = 0.0f;
		if ( u.sunDirAndLux.z > 0.0f ) {
			const float3 tSun =
				sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, u.sunDirAndLux.z );
			directSunLux = skyLuminance( u.sunColorAndEclipse.rgb * tSun ) * u.sunDirAndLux.w *
						   u.sunDirAndLux.z * overcastDirect;
		}
		float directMoonLux = 0.0f;
		if ( u.moonDirAndLux.z > 0.0f && u.moonDirAndLux.w > 1e-6f ) {
			const float3 tMoon =
				sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, u.moonDirAndLux.z );
			directMoonLux = skyLuminance( u.moonColorAndPhase.rgb * tMoon ) * u.moonDirAndLux.w *
							u.moonDirAndLux.z * overcastDirect;
		}

		for ( uint32_t k = 0u; k < 9u; ++k ) {
			outSh[0].sh[k] = float4( sumSh[k], 0.0f );
		}
		outSh[0].groundLuxSummary =
			float4( directSunLux, diffuseSkyLux, directMoonLux, directSunLux + diffuseSkyLux + directMoonLux );
	}
}

// ============================================================================
// Kernel 7: Batch Sky Direction & Aerial Perspective Query Evaluator (cd/m^2)
// ============================================================================
kernel void skyEvalQueryBatchKernel( constant SkyAtmosphereUniforms& u [[buffer( 0 )]],
									 constant uint32_t& count [[buffer( 1 )]],
									 device const SkySampleQuery* queries [[buffer( 2 )]],
									 device SkySampleResult* results [[buffer( 3 )]],
									 texture2d<float, access::sample> transLut [[texture( 0 )]],
									 texture2d<float, access::sample> skyViewLut [[texture( 1 )]],
									 texture3d<float, access::sample> aerialLut [[texture( 2 )]],
									 texture2d<float, access::sample> msLut [[texture( 3 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const SkySampleQuery q = queries[gid];
	const float3 rd = normalize( q.dirAndDistKm.xyz );
	const float distKm = q.dirAndDistKm.w;

	if ( distKm > 0.0f ) {
		// Finite distance query: evaluate Aerial Perspective in-scattering + transmittance.
		const float maxDistKm = max( u.cameraPosAndAerial.w, 1.0f );
		const uint32_t dim = max( u.lutDimsB.y, 1u );
		const float3 fwd = normalize( u.cameraForwardAndFov.xyz );
		const float3 right = normalize( u.cameraRightAndAspect.xyz );
		const float3 camUp = normalize( cross( right, fwd ) );
		const float tanHalf = max( u.cameraForwardAndFov.w, 1e-4f );
		const float aspect = max( u.cameraRightAndAspect.w, 1e-4f );
		const float dFwd = dot( rd, fwd );

		if ( dFwd > 1e-3f ) {
			const float ndcX = dot( rd, right ) / ( dFwd * tanHalf * aspect );
			const float ndcY = dot( rd, camUp ) / ( dFwd * tanHalf );
			if ( ndcX >= -1.0f && ndcX <= 1.0f && ndcY >= -1.0f && ndcY <= 1.0f ) {
				const float2 uv = 0.5f * float2( ndcX, ndcY ) + 0.5f;
				const float firstSliceDistKm = maxDistKm / float( dim * dim );
				const float uDist = sqrt( clamp( distKm / maxDistKm, 0.0f, 1.0f ) );
				const float zSlice = max( uDist * float( dim ) - 1.0f, 0.0f );
				const float wCoord = ( zSlice + 0.5f ) / float( dim );
				const float4 aerialSample = aerialLut.sample( sLin, float3( uv.x, uv.y, wCoord ) );
				float3 inscatter = aerialSample.rgb * u.auroraAndNight.w;
				float avgTrans = clamp( aerialSample.a, 0.0f, 1.0f );
				if ( distKm < firstSliceDistKm ) {
					const float blend = clamp( distKm / max( firstSliceDistKm, 1e-5f ), 0.0f, 1.0f );
					inscatter *= blend;
					avgTrans = mix( 1.0f, avgTrans, blend );
				}
				SkySampleResult res;
				res.radianceAndTrans = float4( inscatter, avgTrans );
				results[gid] = res;
				return;
			}
		}

		// Out-of-frustum fallback: integrate aerial path directly along rd for [0, min(distKm, maxDistKm)].
		const float clampedDistKm = min( distKm, maxDistKm );
		const float obsAltKm = max( u.cameraPosAndAerial.z, 0.002f );
		const float3 ro = float3( 0.0f, 0.0f, kSkyPlanetRadiusKm + obsAltKm );
		const float3 sunDir = u.sunDirAndLux.xyz;
		const float3 sunE = u.sunColorAndEclipse.rgb * u.sunDirAndLux.w;
		const float3 moonDir = u.moonDirAndLux.xyz;
		const float3 moonE = u.moonColorAndPhase.rgb * u.moonDirAndLux.w;
		const bool hasMoon = u.moonDirAndLux.w > 1e-6f;
		const bool useMs = ( u.lutDimsB.z & kSkyFlagMultiScattering ) != 0u;
		const float mieG = u.mieScatterExtG.z;
		const float pSunR = skyRayleighPhase( dot( rd, sunDir ) );
		const float pSunM = skyMiePhaseCS( dot( rd, sunDir ), mieG );
		const float pMoonR = skyRayleighPhase( dot( rd, moonDir ) );
		const float pMoonM = skyMiePhaseCS( dot( rd, moonDir ), mieG );

		constexpr uint32_t kFallbackSteps = 8u;
		const float dt = clampedDistKm / float( kFallbackSteps );
		float3 L = float3( 0.0f );
		float3 throughput = float3( 1.0f );
		for ( uint32_t s = 0u; s < kFallbackSteps; ++s ) {
			const float tMid = ( float( s ) + 0.5f ) * dt;
			const float3 pos = ro + rd * tMid;
			const float r = length( pos );
			const float h = r - kSkyPlanetRadiusKm;
			const float3 up = pos / max( r, 1.0f );
			float3 sR, sM, ext;
			skySampleMedium( h, u, sR, sM, ext );
			const float3 stepT = exp( -ext * dt );

			const float muS = dot( up, sunDir );
			const float hitP = skyRaySphereIntersectNearest( pos, sunDir, kSkyPlanetRadiusKm - 0.02f );
			const float visS = ( hitP < 0.0f ) ? 1.0f : 0.0f;
			const float3 tSun = sky_detail::sampleTransmittance( transLut, r, muS );
			float3 sTotal = sunE * ( tSun * ( sR * pSunR + sM * pSunM ) * visS +
									 ( useMs ? ( ( sR + sM ) * sky_detail::sampleMultiScatter( msLut, r, muS ) )
											 : float3( 0.0f ) ) );
			if ( hasMoon ) {
				const float muM = dot( up, moonDir );
				const float hitM = skyRaySphereIntersectNearest( pos, moonDir, kSkyPlanetRadiusKm - 0.02f );
				const float visM = ( hitM < 0.0f ) ? 1.0f : 0.0f;
				const float3 tMoon = sky_detail::sampleTransmittance( transLut, r, muM );
				sTotal += moonE * ( tMoon * ( sR * pMoonR + sM * pMoonM ) * visM );
			}
			const float3 sInt = ( sTotal - sTotal * stepT ) / max( ext, float3( 1e-6f ) );
			L += throughput * sInt;
			throughput *= stepT;
		}
		const float avgT = ( throughput.x + throughput.y + throughput.z ) * ( 1.0f / 3.0f );
		SkySampleResult res;
		res.radianceAndTrans = float4( L, clamp( avgT, 0.0f, 1.0f ) );
		results[gid] = res;
		return;
	}

	const float4 texVal = skyViewLut.sample( sLin, skyViewUvFromDir( rd ) );
	float3 rad = texVal.rgb * u.auroraAndNight.w;

	if ( q.meta.x > 0.5f && rd.z > 0.0f && dot( rd, u.sunDirAndLux.xyz ) >= kSkySolarDiskCosHalfAngle ) {
		const float3 tSun = sky_detail::sampleTransmittance( transLut, kSkyPlanetRadiusKm, rd.z );
		const float diskSolidAngle = 6.8e-5f;
		rad += u.sunColorAndEclipse.rgb * tSun * ( u.sunDirAndLux.w / diskSolidAngle ) *
			   ( 1.0f - u.groundAlbedoOvercast.w );
	}

	SkySampleResult res;
	res.radianceAndTrans = float4( rad, texVal.a );
	results[gid] = res;
}
