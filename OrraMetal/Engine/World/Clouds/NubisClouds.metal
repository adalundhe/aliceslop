#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_WORLD_NUBIS_CLOUDS_H
#include "NubisClouds.h"
#endif

namespace engine {
namespace world {
namespace clouds {

// ----------------------------------------------------------------------------
// Constant LUTs (File Scope for Metal Constant Address Space Compliance)
// ----------------------------------------------------------------------------

constant float kNubisFarConeSteps[6] = { 0.5f, 1.4f, 2.8f, 5.0f, 8.5f, 14.0f };
constant float kNubisFarConeMips[6] = { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f };
constant float2 kNubisFarConeOffsets[6] = { float2( 0.18f, -0.12f ), float2( -0.35f, 0.28f ),
											float2( 0.52f, 0.41f ),	 float2( -0.64f, -0.36f ),
											float2( 0.22f, 0.78f ),	 float2( -0.15f, -0.85f ) };

constant float kNubisNearConeSteps[6] = { 3.0f, 8.0f, 16.0f, 28.0f, 46.0f, 72.0f };
constant float2 kNubisNearConeOffsets[6] = { float2( 0.15f, 0.10f ),  float2( -0.28f, 0.22f ),
											 float2( 0.42f, -0.35f ), float2( -0.55f, -0.32f ),
											 float2( 0.30f, 0.68f ),  float2( -0.20f, -0.74f ) };

constant float4 kNubisSdfLobes[8] = {
	float4( 0.00f, 0.00f, 0.05f, 0.42f ),	 float4( -0.34f, 0.16f, -0.08f, 0.34f ),
	float4( 0.36f, -0.14f, -0.05f, 0.35f ),	 float4( 0.12f, 0.34f, 0.14f, 0.30f ),
	float4( -0.18f, -0.32f, 0.02f, 0.31f ),	 float4( 0.04f, 0.06f, 0.34f, 0.28f ),
	float4( -0.45f, -0.12f, -0.18f, 0.25f ), float4( 0.44f, 0.22f, -0.16f, 0.26f ) };

constant int2 kNubisCrossOffsets[5] = { int2( 0, 0 ), int2( -1, 0 ), int2( 1, 0 ), int2( 0, -1 ),
										int2( 0, 1 ) };

// ----------------------------------------------------------------------------
// Deterministic 3D/2D Integer Hashing & Tileable Procedural Noise Primitives
// ----------------------------------------------------------------------------

inline uint3 nubisPcg3d( uint3 v ) {
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return v;
}

inline float3 nubisHash33( uint3 p, uint32_t seed ) {
	uint3 h = nubisPcg3d( p + uint3( seed, seed * 37u + 17u, seed * 91u + 53u ) );
	return float3( h & 0x00ffffffu ) * ( 1.0f / 16777216.0f );
}

inline float2 nubisHash22( uint2 p, uint32_t seed ) {
	uint3 h = nubisPcg3d( uint3( p.x, p.y, seed ) );
	return float2( h.xy & 0x00ffffffu ) * ( 1.0f / 16777216.0f );
}

inline float nubisHash21( uint2 p, uint32_t seed ) {
	uint3 h = nubisPcg3d( uint3( p.x, p.y, seed ) );
	return float( h.x & 0x00ffffffu ) * ( 1.0f / 16777216.0f );
}

inline uint3 nubisWrapCell3( int3 cell, int period ) {
	if ( ( period & ( period - 1 ) ) == 0 )
		return uint3( cell ) & uint3( uint32_t( period - 1 ) );
	int3 r = cell % period;
	r = select( r, r + period, r < 0 );
	return uint3( r );
}

inline uint2 nubisWrapCell2( int2 cell, int period ) {
	if ( ( period & ( period - 1 ) ) == 0 )
		return uint2( cell ) & uint2( uint32_t( period - 1 ) );
	int2 r = cell % period;
	r = select( r, r + period, r < 0 );
	return uint2( r );
}

inline float3 nubisQuintic( float3 t ) {
	return t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
}

inline float2 nubisQuintic2( float2 t ) {
	return t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
}

inline float3 nubisGradient3( uint3 cell, uint32_t seed ) {
	float3 h = nubisHash33( cell, seed ) * 2.0f - 1.0f;
	float len2 = dot( h, h );
	return ( len2 > 1e-5f ) ? ( h * rsqrt( len2 ) ) : float3( 0.0f, 0.0f, 1.0f );
}

// Tileable 3D Gradient Perlin Noise mapped to [0, 1].
inline float nubisPerlin3DTileable( float3 uvw, int period, uint32_t seed ) {
	float3 p = uvw * float( period );
	int3 i0 = int3( floor( p ) );
	float3 f = p - float3( i0 );
	float3 u = nubisQuintic( f );

	float n000 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 0, 0, 0 ), period ), seed ), f - float3( 0, 0, 0 ) );
	float n100 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 1, 0, 0 ), period ), seed ), f - float3( 1, 0, 0 ) );
	float n010 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 0, 1, 0 ), period ), seed ), f - float3( 0, 1, 0 ) );
	float n110 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 1, 1, 0 ), period ), seed ), f - float3( 1, 1, 0 ) );
	float n001 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 0, 0, 1 ), period ), seed ), f - float3( 0, 0, 1 ) );
	float n101 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 1, 0, 1 ), period ), seed ), f - float3( 1, 0, 1 ) );
	float n011 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 0, 1, 1 ), period ), seed ), f - float3( 0, 1, 1 ) );
	float n111 =
		dot( nubisGradient3( nubisWrapCell3( i0 + int3( 1, 1, 1 ), period ), seed ), f - float3( 1, 1, 1 ) );

	float nx00 = mix( n000, n100, u.x );
	float nx10 = mix( n010, n110, u.x );
	float nx01 = mix( n001, n101, u.x );
	float nx11 = mix( n011, n111, u.x );
	float nxy0 = mix( nx00, nx10, u.y );
	float nxy1 = mix( nx01, nx11, u.y );
	return saturate( mix( nxy0, nxy1, u.z ) * 0.7f + 0.5f );
}

// Tileable 3D Inverted Worley (cellular billow) Noise in [0, 1].
inline float nubisWorley3DTileable( float3 uvw, int period, uint32_t seed ) {
	float3 p = uvw * float( period );
	int3 baseCell = int3( floor( p ) );
	float3 localF = p - float3( baseCell );
	float minDist2 = 1e6f;

	for ( int dz = -1; dz <= 1; ++dz ) {
		for ( int dy = -1; dy <= 1; ++dy ) {
			for ( int dx = -1; dx <= 1; ++dx ) {
				int3 offset = int3( dx, dy, dz );
				uint3 wrapped = nubisWrapCell3( baseCell + offset, period );
				float3 jitter = nubisHash33( wrapped, seed );
				float3 delta = float3( offset ) + jitter - localF;
				minDist2 = min( minDist2, dot( delta, delta ) );
			}
		}
	}
	return 1.0f - saturate( sqrt( minDist2 ) );
}

// Tileable 2D Value FBM for Weather Map synthesis.
inline float nubisValue2DTileable( float2 uv, int period, uint32_t seed ) {
	float2 p = uv * float( period );
	int2 i0 = int2( floor( p ) );
	float2 f = p - float2( i0 );
	float2 u = nubisQuintic2( f );
	const uint32_t mask = uint32_t( period - 1 );
	const uint2 c0 = uint2( i0 ) & mask;
	const uint2 c1 = ( c0 + 1u ) & mask;

	float v00 = nubisHash21( uint2( c0.x, c0.y ), seed );
	float v10 = nubisHash21( uint2( c1.x, c0.y ), seed );
	float v01 = nubisHash21( uint2( c0.x, c1.y ), seed );
	float v11 = nubisHash21( uint2( c1.x, c1.y ), seed );
	return mix( mix( v00, v10, u.x ), mix( v01, v11, u.x ), u.y );
}

inline float nubisFbm2DTileable( float2 uv, int basePeriod, uint32_t seed ) {
	float acc = 0.0f;
	float amp = 0.5f;
	int period = basePeriod;
	for ( int oct = 0; oct < 5; ++oct ) {
		acc += amp * nubisValue2DTileable( uv, period, seed + uint32_t( oct ) * 197u );
		amp *= 0.5f;
		period <<= 1;
	}
	return acc * ( 1.0f / 0.96875f );
}

inline float nubisSmin( float a, float b, float k ) {
	float h = saturate( 0.5f + 0.5f * ( b - a ) / max( k, 1e-4f ) );
	return mix( b, a, h ) - k * h * ( 1.0f - h );
}

// Conservative SDF of an ellipsoid with precomputed inverse radii (0 divides per lobe).
inline float nubisEllipsoidSdfInv( float3 p, float3 c, float3 invR, float3 invR2, float minR ) {
	const float3 q = p - c;
	const float3 qr = q * invR;
	const float k0Sq = dot( qr, qr );
	if ( k0Sq < 1e-10f )
		return -minR;
	const float k0 = sqrt( k0Sq );
	const float3 qr2 = q * invR2;
	const float k1Sq = max( dot( qr2, qr2 ), 1e-10f );
	return k0 * ( k0 - 1.0f ) * rsqrt( k1Sq );
}

// ----------------------------------------------------------------------------
// Ray Reconstruction, Intersections & Cloud Sampling Helpers
// ----------------------------------------------------------------------------

// Reconstructs camera-to-world unit ray from pixel UV in [0,1] under reversed-Z (single 4x4 matmul!).
inline float3 nubisRayDirection( float2 uv, constant NubisParams& params ) {
	float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	float4 pMid = params.invViewProj * float4( ndc, 0.5f, 1.0f );
	float wM = ( abs( pMid.w ) > 1e-6f ) ? pMid.w : 1.0f;
	float3 wMid = pMid.xyz / wM;
	return normalize( wMid - params.cameraPosCm.xyz );
}

// Reconstructs distance from camera in metres from reversed-Z depth (0 = far sky).
inline float nubisSceneDistM( float2 uv, float revZDepth, constant NubisParams& params ) {
	if ( revZDepth <= 1e-6f )
		return 1.0e7f;
	float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	float4 hWorld = params.invViewProj * float4( ndc, revZDepth, 1.0f );
	float wSafe = ( abs( hWorld.w ) > 1e-6f ) ? hWorld.w : 1.0f;
	float3 worldCm = hWorld.xyz / wSafe;
	return length( worldCm - params.cameraPosCm.xyz ) * kNubisCmToM;
}

inline float2 nubisIntersectBox( float3 origin, float3 dir, float3 boxMin, float3 boxMax ) {
	float3 safeDir = select( dir, float3( 1e-6f ), abs( dir ) < float3( 1e-6f ) );
	float3 invDir = 1.0f / safeDir;
	float3 t0 = ( boxMin - origin ) * invDir;
	float3 t1 = ( boxMax - origin ) * invDir;
	float3 tNear = min( t0, t1 );
	float3 tFar = max( t0, t1 );
	float enterT = max( max( tNear.x, tNear.y ), tNear.z );
	float exitT = min( min( tFar.x, tFar.y ), tFar.z );
	return float2( max( enterT, 0.0f ), exitT );
}

// Exact cancellation-free sphere shell intersection for large planetary radius (6.36e6 m) in float32.
inline float2 nubisIntersectPlanetLayer( float camAltM, float3 dir, float rPlanet, float layerAltM ) {
	const float r0 = rPlanet + camAltM;
	const float b = r0 * dir.z;
	// -(r0^2 - R^2) = (layerAlt - camAlt) * (2*rPlanet + camAlt + layerAlt) -> zero catastrophic cancellation!
	const float negC = ( layerAltM - camAltM ) * ( 2.0f * rPlanet + camAltM + layerAltM );
	const float disc = b * b + negC;
	if ( disc < 0.0f )
		return float2( -1.0f, -1.0f );
	const float s = sqrt( disc );
	if ( negC >= 0.0f ) {
		// Camera strictly below layer: single positive exit root via exact rationalized form.
		const float tPos = ( b >= 0.0f ) ? ( negC / max( b + s, 1e-4f ) ) : ( s - b );
		return float2( -1.0f, tPos );
	}
	// Camera above layer: both roots share sign with -b; use cancellation-free Citardauq rationalization.
	if ( b < 0.0f ) {
		const float tFar = -b + s;
		const float tNear = ( -negC ) / max( tFar, 1e-4f );
		return float2( tNear, tFar );
	}
	const float tNear = -b - s;
	const float tFar = ( -negC ) / min( tNear, -1e-4f );
	return float2( tNear, tFar );
}

// Computes far-layer shell entry/exit distances (metres) for a Z-up local planet.
inline float2 nubisCloudShellRange( float3 camM, float3 rayDir, constant NubisParams& params ) {
	const float rPlanet = params.layerAltitudeM.z;
	const float camAlt = camM.z;

	float2 hitBottom = nubisIntersectPlanetLayer( camAlt, rayDir, rPlanet, params.layerAltitudeM.x );
	float2 hitTop = nubisIntersectPlanetLayer( camAlt, rayDir, rPlanet, params.layerAltitudeM.y );

	float tStart = 0.0f;
	float tEnd = 0.0f;
	if ( camAlt < params.layerAltitudeM.x ) {
		if ( hitBottom.y < 0.0f || hitTop.y < 0.0f )
			return float2( 0.0f, 0.0f );
		tStart = max( hitBottom.y, 0.0f );
		tEnd = max( hitTop.y, tStart );
	} else if ( camAlt <= params.layerAltitudeM.y ) {
		tStart = 0.0f;
		tEnd = ( hitBottom.x > 0.0f ) ? hitBottom.x : max( hitTop.y, 0.0f );
	} else {
		if ( hitTop.y < 0.0f )
			return float2( 0.0f, 0.0f );
		tStart = max( hitTop.x, 0.0f );
		tEnd = ( hitBottom.x > 0.0f ) ? hitBottom.x : hitTop.y;
	}
	return float2( tStart, min( tEnd, 45000.0f ) );
}

inline float nubisHeightFractionFast( float3 posM, float2 camXYM, float botM, float invTwoRPlanet,
									  float invLayerThick ) {
	const float2 hxy = posM.xy - camXYM;
	// Cancellation-free & division-free planetary altitude: z + h^2 / (2 * (R + midAlt))
	const float altM = fma( dot( hxy, hxy ), invTwoRPlanet, posM.z );
	return saturate( ( altM - botM ) * invLayerThick );
}

// Applies upper-altitude wind shear + animated superstorm cyclonic swirl to sample pos.
inline float3 nubisApplyWindAndVortex( float3 posM, float heightFrac, float2 windDriftXY, float2 windShearXY,
									   bool hasStorm, constant NubisParams& params,
									   thread float& outVortexMask ) {
	float3 p = posM;
	p.xy += fma( windShearXY, float2( heightFrac ), windDriftXY );

	outVortexMask = 0.0f;
	if ( hasStorm ) {
		const float stormStrength = saturate( params.windShearVortex.w );
		const float2 delta = posM.xy - params.vortexCenterM.xy;
		const float radiusM = max( params.windShearVortex.z, 100.0f );
		const float maxR = radiusM * 1.6f;
		const float dist2 = dot( delta, delta );
		if ( dist2 < maxR * maxR ) {
			const float distM = sqrt( dist2 );
			const float normR = distM / radiusM;
			// C1 boundary-zeroed radial envelope eliminates the hard normR = 1.6 seam and
			// smoothly blends windDriftXY back in as normR -> 1.6 or stormStrength -> 0.
			const float edgeFade = 1.0f - smoothstep( 1.1f, 1.6f, normR );
			const float radialEnv = exp( -normR * 2.1f );
			const float angle = ( params.windShearVortex.y * params.windAndTime.w + 2.4f * normR ) * radialEnv *
								edgeFade * stormStrength;
			const float c = cos( angle );
			const float s = sin( angle );
			const float2 rotated = float2( c * delta.x - s * delta.y, s * delta.x + c * delta.y );
			const float2 blendedDriftXY = windDriftXY * ( 1.0f - edgeFade * stormStrength );
			p.xy = params.vortexCenterM.xy + rotated + fma( windShearXY, float2( heightFrac ), blendedDriftXY );
			// Eyewall ring intensification + inner eye opening.
			const float eyeCarve = smoothstep( 0.06f, 0.22f, normR );
			const float wallFalloff = 1.0f - smoothstep( 0.55f, 1.35f, normR );
			outVortexMask = eyeCarve * wallFalloff * stormStrength;
		}
	}
	return p;
}

// Native fp16 height gradient (exact match to nubisHeightGradient with 2x Apple GPU throughput).
inline half nubisHeightGradientH( half h, half t ) {
	const half stratocumulus =
		saturate( ( h - 0.03h ) * half( 1.0f / 0.15f ) ) * saturate( ( 0.68h - h ) * half( 1.0f / 0.23f ) );
	if ( t <= 0.5h ) {
		const half stratus =
			saturate( ( h - 0.01h ) * half( 1.0f / 0.07f ) ) * saturate( ( 0.34h - h ) * half( 1.0f / 0.14f ) );
		return mix( stratus, stratocumulus, t * 2.0h );
	}
	const half cumulonimbus =
		saturate( ( h - 0.02h ) * half( 1.0f / 0.12f ) ) * saturate( ( 0.99h - h ) * half( 1.0f / 0.19f ) );
	return mix( stratocumulus, cumulonimbus, ( t - 0.5h ) * 2.0h );
}

// Frame-invariant sun/cone precomputation shared across all rays in a threadgroup.
struct NubisConePrecomp {
	float3 sunDir;
	float3 farConeUvwOff[6];
	float farConeHfOff[6];
	float farConeSegM[6];
	float3 nearConeUvwOff[6];
	float nearConeSegM[6];
	float2 windDriftXY;
	float2 windShearXY;
	float pixelAngleRad;
};

inline void nubisBuildConePrecomp( constant NubisParams& params, threadgroup NubisConePrecomp& outP ) {
	const float3 sunDir = normalize( params.sunDirIntensity.xyz );
	const float3 sunUpAxis =
		( abs( sunDir.z ) < 0.95f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
	const float3 tX = normalize( cross( sunUpAxis, sunDir ) );
	const float3 tY = cross( sunDir, tX );
	outP.sunDir = sunDir;

	const float lightStepM = max( ( params.layerAltitudeM.y - params.layerAltitudeM.x ) * 0.032f, 40.0f );
	const float invLayerThick = params.precompParams.z;
	const float3 invBaseSpan = float3( 1.0f / 3200.0f, 1.0f / 3200.0f, 1.0f / 2600.0f );
	const float3 invNearBox = 1.0f / max( params.nearFieldHalfExtM.xyz * 2.0f, float3( 1.0f ) );
	float prevFar = 0.0f;
	float prevNear = 0.0f;
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		const float fDist = kNubisFarConeSteps[i] * lightStepM;
		const float3 fOff =
			sunDir * fDist +
			( tX * kNubisFarConeOffsets[i].x + tY * kNubisFarConeOffsets[i].y ) * ( fDist * 0.22f );
		outP.farConeUvwOff[i] = fOff * invBaseSpan;
		outP.farConeHfOff[i] = fOff.z * invLayerThick;
		outP.farConeSegM[i] = fDist - prevFar;
		prevFar = fDist;

		const float nDist = kNubisNearConeSteps[i];
		const float3 nOff =
			sunDir * nDist +
			( tX * kNubisNearConeOffsets[i].x + tY * kNubisNearConeOffsets[i].y ) * ( nDist * 0.18f );
		outP.nearConeUvwOff[i] = nOff * invNearBox;
		outP.nearConeSegM[i] = nDist - prevNear;
		prevNear = nDist;
	}
	const float2 windDir = params.windAndTime.xy;
	outP.windDriftXY = windDir * ( params.windAndTime.z * params.windAndTime.w );
	outP.windShearXY = windDir * params.windShearVortex.x;
	const float2 invRes = 1.0f / max( params.renderConfig.xy, float2( 1.0f ) );
	const float3 dCenter = nubisRayDirection( float2( 0.5f, 0.5f ), params );
	const float3 dStepY = nubisRayDirection( float2( 0.5f, 0.5f + invRes.y ), params );
	outP.pixelAngleRad = clamp( length( dStepY - dCenter ), 1.0e-5f, 0.05f );
}

// Cheap base density probe (weather + 3D Perlin-Worley base mip). Used for empty-space
// skipping and 6-tap widening cone light marches without touching detailNoise32.
inline float nubisSampleFarBaseDensity( float3 posM, float heightFrac, float baseMip, float weatherMip,
										float2 windDriftXY, float2 windShearXY, float invWeatherSpan,
										bool hasStorm, constant NubisParams& params,
										texture3d<half, access::sample> baseNoise128,
										texture2d<half, access::sample> weatherMap, thread half4& outWeather,
										thread float3& outWarpedM ) {
	if ( heightFrac <= 0.001f || heightFrac >= 0.999f ) {
		outWeather = half4( 0.0h );
		outWarpedM = posM;
		return 0.0f;
	}
	constexpr sampler repeatLin( coord::normalized, address::repeat, filter::linear, mip_filter::linear );

	float vortexMask = 0.0f;
	const float3 warpedM =
		hasStorm
			? nubisApplyWindAndVortex( posM, heightFrac, windDriftXY, windShearXY, true, params, vortexMask )
			: float3( fma( windShearXY, float2( heightFrac ), posM.xy + windDriftXY ), posM.z );
	outWarpedM = warpedM;

	const float2 weatherUv = fma( warpedM.xy, float2( invWeatherSpan ), float2( 0.5f ) );
	half4 weather = weatherMap.sample( repeatLin, weatherUv, level( weatherMip ) );
	if ( hasStorm && vortexMask > 0.0f ) {
		const half vm = half( vortexMask );
		weather.r = saturate( weather.r + vm * 0.42h );
		weather.g = saturate( weather.g + vm * 0.35h );
		weather.b = saturate( max( weather.b, vm * 0.95h ) );
	}
	outWeather = weather;

	const half coverage = weather.r;
	if ( coverage <= 0.002h )
		return 0.0f;
	const half heightGrad = nubisHeightGradientH( half( heightFrac ), weather.b );
	// Exact empty-sky 3D-texture early-out: baseShape <= heightGrad, so if heightGrad + coverage <= 1.002
	// then clamp(baseShape - (1 - coverage), 0, coverage) <= 0.002 -> guaranteed below density threshold!
	if ( heightGrad + coverage <= 1.002h )
		return 0.0f;

	const float3 baseUvw = warpedM * float3( 1.0f / 3200.0f, 1.0f / 3200.0f, 1.0f / 2600.0f );
	const half4 baseN = baseNoise128.sample( repeatLin, baseUvw, level( baseMip ) );
	const half lowFreqFbm = baseN.g * 0.625h + baseN.b * 0.25h + baseN.a * 0.125h;
	const half baseShape = saturate( ( baseN.r + ( 1.0h - lowFreqFbm ) ) / ( 2.0h - lowFreqFbm ) ) * heightGrad;

	return float( clamp( baseShape - ( 1.0h - coverage ), 0.0h, coverage ) );
}

// Applies high-frequency 32^3 Worley tendril erosion on top of positive base density with smooth LOD & fade.
inline float nubisApplyDetailErosion( float baseDensity, float3 warpedM, float heightFrac, float detailInvScale,
									  float detailMip, float detailWeight,
									  texture3d<half, access::sample> detailNoise32 ) {
	constexpr sampler repeatLin( coord::normalized, address::repeat, filter::linear, mip_filter::linear );
	const float3 detailUvw = warpedM * detailInvScale;
	const half4 detN = detailNoise32.sample( repeatLin, detailUvw, level( detailMip ) );
	const half highFreqFbm = detN.r * 0.625h + detN.g * 0.25h + detN.b * 0.125h;
	const half detailModifier = mix( highFreqFbm, 1.0h - highFreqFbm, half( saturate( heightFrac * 8.0f ) ) );
	const half erode = detailModifier * half( 0.28f * saturate( detailWeight ) );
	return float( saturate( ( half( baseDensity ) - erode ) / max( 1.0h - erode, 1e-3h ) ) );
}

// 6-sample widening cone light march toward sun/moon using TG-precomputed UVW & height offsets
// and smooth outer-tap distance/transmittance weighting (zero discrete tap-count popping!).
inline float nubisLightConeFarFast( float baseHf, float3 warpedM, half4 localWeather,
									const threadgroup NubisConePrecomp& pre, float tap3Weight,
									float tap45Weight, float sigmaBase,
									texture3d<half, access::sample> baseNoise128 ) {
	const half coverage = localWeather.r;
	if ( coverage <= 0.002h )
		return 0.0f;

	constexpr sampler repeatLin( coord::normalized, address::repeat, filter::linear, mip_filter::linear );

	float opticalDepth = 0.0f;
	const float sigmaMul = sigmaBase * float( mix( 1.0h, 2.5h, localWeather.g ) );
	const half cloudType = localWeather.b;
	const half oneMinusCov = 1.0h - coverage;
	const half minHeightGrad = 1.002h - coverage;
	const float3 baseUvw0 = warpedM * float3( 1.0f / 3200.0f, 1.0f / 3200.0f, 1.0f / 2600.0f );

	for ( uint32_t i = 0u; i < 6u; ++i ) {
		const float tapW = ( i < 3u ) ? 1.0f : ( ( i == 3u ) ? tap3Weight : tap45Weight );
		if ( tapW <= 1e-4f )
			break;
		const float hf = baseHf + pre.farConeHfOff[i];
		if ( hf <= 0.001f || hf >= 0.999f )
			continue;
		const half heightGrad = nubisHeightGradientH( half( hf ), cloudType );
		if ( heightGrad <= minHeightGrad )
			continue;
		const half4 baseN =
			baseNoise128.sample( repeatLin, baseUvw0 + pre.farConeUvwOff[i], level( kNubisFarConeMips[i] ) );
		const half lowFreqFbm = baseN.g * 0.625h + baseN.b * 0.25h + baseN.a * 0.125h;
		const half baseShape =
			saturate( ( baseN.r + ( 1.0h - lowFreqFbm ) ) / ( 2.0h - lowFreqFbm ) ) * heightGrad;
		const half dCov = clamp( baseShape - oneMinusCov, 0.0h, coverage );
		opticalDepth += float( dCov ) * pre.farConeSegM[i] * sigmaMul * tapW;
		if ( opticalDepth > 7.5f )
			break;
	}
	return opticalDepth;
}

// Widening cone light march inside near-field Nubis^3 SDF cloudscape with smooth outer-tap weighting.
inline float nubisLightConeNearFast( float3 baseUvw, const threadgroup NubisConePrecomp& pre,
									 float tap45Weight, float nearSigmaScale,
									 texture3d<half, access::sample> sdfCloud ) {
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );

	float opticalDepth = 0.0f;
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		const float tapW = ( i < 4u ) ? 1.0f : tap45Weight;
		if ( tapW <= 1e-4f )
			break;
		const float3 uvw = baseUvw + pre.nearConeUvwOff[i];
		if ( any( uvw < float3( 0.0f ) ) || any( uvw > float3( 1.0f ) ) )
			break;
		const float dens = float( sdfCloud.sample( clampLin, uvw, level( 0.0f ) ).r );
		opticalDepth += dens * pre.nearConeSegM[i] * nearSigmaScale * tapW;
		if ( opticalDepth > 8.5f )
			break;
	}
	return opticalDepth;
}

// Evaluates localized internal superstorm lightning injection illuminating thunderheads from within.
inline half3 nubisEvaluateLightning( float3 posM, float localDensity, constant NubisParams& params ) {
	const uint32_t boltCount = min( params.frameAndFlags.y, kNubisMaxLightningBolts );
	float3 lighting = float3( 0.0f );
	for ( uint32_t i = 0u; i < boltCount; ++i ) {
		const NubisLightningBolt bolt = params.bolts[i];
		const float flash = bolt.colorIntensity.w;
		if ( flash <= 1e-4f )
			continue;
		const float radiusM = max( bolt.posRadiusM.w, 10.0f );
		const float3 delta = bolt.posRadiusM.xyz - posM;
		const float dist2 = dot( delta, delta );
		const float maxReach = radiusM * 2.5f;
		if ( dist2 >= maxReach * maxReach )
			continue;
		const float distM = sqrt( dist2 );
		const float normD = distM / ( radiusM * 0.35f );
		const float invSq = 1.0f / ( 1.0f + normD * normD );
		const float edgeFade = 1.0f - smoothstep( radiusM * 0.3f, maxReach, distM );
		const float internalAtten = exp( -localDensity * distM * 0.0045f );
		lighting += bolt.colorIntensity.rgb * ( flash * invSq * edgeFade * internalAtten );
	}
	return half3( lighting );
}

// Spatiotemporal Blue-Noise / R2-IGN ray-start jitter combining golden-ratio R2
// temporal progression with Interleaved Gradient Noise to eliminate banding over 16 frames.
inline float nubisSpatiotemporalJitter( uint2 pixel, uint32_t frameIndex ) {
	constexpr float kPlasticR2X = 0.7548776662466927f;
	constexpr float kPlasticR2Y = 0.5698402909980532f;
	const float fIdx = float( frameIndex & 255u );
	float2 p = float2( pixel ) + float2( fract( fIdx * kPlasticR2X ), fract( fIdx * kPlasticR2Y ) ) * 64.0f;
	float ign = fract( 52.9829189f * fract( dot( p, float2( 0.06711056f, 0.00583715f ) ) ) );
	return fract( ign + fIdx * 0.61803398875f );
}

// Full two-pass volumetric cloud evaluation for one pixel using TG-precomputed cone offsets:
//   Pass 1 (<200 m): Nubis^3 SDF-accelerated near-field voxel cloudscape
//   Pass 2 (>200 m): Far tropospheric procedural cloud layer with adaptive step skip
//   Uses 4-octave energy-conserving multi-scattering + analytical aerial perspective.
inline half4 nubisEvaluateRay( uint2 fullPixel, float revZDepth, constant NubisParams& params,
							   const threadgroup NubisConePrecomp& pre,
							   texture3d<half, access::sample> baseNoise128,
							   texture3d<half, access::sample> detailNoise32,
							   texture2d<half, access::sample> weatherMap,
							   texture3d<half, access::sample> sdfCloud ) {
	const float2 invRes = 1.0f / max( params.renderConfig.xy, float2( 1.0f ) );
	const float2 uv = ( float2( fullPixel ) + 0.5f ) * invRes;
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float3 camM = params.cameraPosCm.xyz * kNubisCmToM;

	// Reconstruct rayDir and sceneDistM from a single invViewProj matmul!
	float3 rayDir;
	float sceneDistM;
	if ( revZDepth <= 1e-6f ) {
		const float4 pMid = params.invViewProj * float4( ndc, 0.5f, 1.0f );
		const float wM = ( abs( pMid.w ) > 1e-6f ) ? pMid.w : 1.0f;
		rayDir = normalize( pMid.xyz / wM - params.cameraPosCm.xyz );
		sceneDistM = 1.0e7f;
	} else {
		const float4 hWorld = params.invViewProj * float4( ndc, revZDepth, 1.0f );
		const float wSafe = ( abs( hWorld.w ) > 1e-6f ) ? hWorld.w : 1.0f;
		const float3 deltaCm = hWorld.xyz / wSafe - params.cameraPosCm.xyz;
		const float distCm = length( deltaCm );
		rayDir = ( distCm > 1e-4f ) ? ( deltaCm / distCm ) : nubisRayDirection( uv, params );
		sceneDistM = distCm * kNubisCmToM;
	}

	const uint32_t flags = params.frameAndFlags.w;
	const float nearRadiusM = max( params.nearFieldAnchorM.w, 0.0f );
	const bool hasSdf = ( ( flags & kNubisFlagNearFieldSdf ) != 0u ) && ( nearRadiusM > 1.0f ) &&
						( params.nearFieldHalfExtM.w > 0.0f );

	// Compute cloud shell & SDF box intersections BEFORE phase/tangent setup so fully occluded
	// foreground pixels or downward rays early-out with zero phase math or texture fetches!
	const float2 shell = nubisCloudShellRange( camM, rayDir, params );
	const float farStart = max( shell.x, nearRadiusM );
	const float farEnd = min( shell.y, sceneDistM );
	const bool hasFar = ( farStart < farEnd );

	float3 sdfBoxMin = float3( 0.0f );
	float3 sdfInvBoxSize = float3( 1.0f );
	float2 sdfBoxHit = float2( 0.0f, -1.0f );
	float nearEnd = -1.0f;
	bool hasNear = false;
	if ( hasSdf && sceneDistM > 1e-3f ) {
		sdfBoxMin = params.nearFieldAnchorM.xyz - params.nearFieldHalfExtM.xyz;
		const float3 sdfBoxMax = params.nearFieldAnchorM.xyz + params.nearFieldHalfExtM.xyz;
		sdfInvBoxSize = 1.0f / max( sdfBoxMax - sdfBoxMin, float3( 1.0f ) );
		sdfBoxHit = nubisIntersectBox( camM, rayDir, sdfBoxMin, sdfBoxMax );
		nearEnd = min( sdfBoxHit.y, min( sceneDistM, nearRadiusM ) );
		hasNear = ( sdfBoxHit.x < nearEnd );
	}
	if ( !hasNear && !hasFar )
		return half4( 0.0h, 0.0h, 0.0h, 1.0h );

	const bool hasLightning = ( params.frameAndFlags.y > 0u );
	const bool hasStorm = ( params.windShearVortex.w > 0.001f ) && ( ( flags & kNubisFlagSuperstorm ) != 0u );

	const float3 sunDir = pre.sunDir;
	const float cosTheta = dot( rayDir, sunDir );
	const float silverBoost = max( params.sunColor.w, 0.0f );
	const half3 directSunRgb = half3( params.sunColor.rgb * params.sunDirIntensity.w );
	const half3 ambientBotH = half3( params.ambientBottom.rgb );
	const half3 ambientTopH = half3( params.ambientTop.rgb );
	const half powderStrength = half( nubisSaturate( params.ambientBottom.w ) );
	const float sigmaBase = max( params.ambientTop.w, 0.005f );
	const float jitter = nubisSpatiotemporalJitter( fullPixel, params.frameAndFlags.x );

	// Precompute ray-invariant 4-octave Dual-Lobe HG phase weights ONCE per ray.
	const float silverGain = 1.0f + silverBoost * nubisSmoothstep( 0.75f, 0.995f, cosTheta );
	const float phaseScale = ( 4.0f * kNubisPi / 1.875f ) * silverGain;
	const half4 rayPhaseOct = half4(
		float4( 1.0f * nubisDualLobePhase( cosTheta, kNubisForwardG, kNubisBackwardG, kNubisDualLobeWeight ),
				0.5f * nubisDualLobePhase( cosTheta, kNubisForwardG * 0.5f, kNubisBackwardG * 0.5f,
										   kNubisDualLobeWeight ),
				0.25f * nubisDualLobePhase( cosTheta, kNubisForwardG * 0.25f, kNubisBackwardG * 0.25f,
											kNubisDualLobeWeight ),
				0.125f * nubisDualLobePhase( cosTheta, kNubisForwardG * 0.125f, kNubisBackwardG * 0.125f,
											 kNubisDualLobeWeight ) ) *
		phaseScale );
	const half fwdRel = half( 0.28f * nubisSmoothstep( 0.78f, 0.99f, cosTheta ) );

	half3 accumRadiance = half3( 0.0h );
	half transmittance = 1.0h;
	float weightedDistSum = 0.0f;
	float distWeightSum = 0.0f;

	// ---- PASS 1: Near-field Nubis^3 SDF-accelerated voxel cloudscape (<200 m) ----
	if ( hasNear ) {
		constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
		float t = sdfBoxHit.x + jitter * 1.5f;
		const float nearSigmaScale = sigmaBase * 5.0f * params.nearFieldHalfExtM.w;
		for ( uint32_t stepIdx = 0u; stepIdx < 32u && t < nearEnd && transmittance > 0.02h; ++stepIdx ) {
			const float3 posM = camM + rayDir * t;
			const float3 uvw = ( posM - sdfBoxMin ) * sdfInvBoxSize;
			const half2 voxel = sdfCloud.sample( clampLin, uvw, level( 0.0f ) ).rg;
			const float density = float( voxel.r );
			const float sdfM = float( voxel.g );
			if ( sdfM > 0.5f ) {
				t += max( sdfM * 0.98f, 3.0f );
				continue;
			}
			const float dt = min( 6.0f, nearEnd - t );
			if ( density > 0.002f ) {
				const float nearTap45Weight = nubisSmoothstep( 0.22f, 0.45f, float( transmittance ) );
				const float tau =
					max( nubisLightConeNearFast( uvw, pre, nearTap45Weight, nearSigmaScale, sdfCloud ), 0.0f );
				const half e3 = exp( half( -tau * 0.125f ) );
				const half e2 = e3 * e3;
				const half e1 = e2 * e2;
				const half e0 = e1 * e1;
				const half pTerm = 1.0h - e0 * e0;
				const half multiEnergy = dot( half4( e0, e1, e2, e3 ), rayPhaseOct ) *
										 mix( 1.0h, mix( pTerm, 1.0h, fwdRel ), powderStrength );
				const half3 internalBolt =
					hasLightning ? nubisEvaluateLightning( posM, density, params ) : half3( 0.0h );
				const half uvwZ = half( saturate( uvw.z ) );
				const half3 ambientRgb = mix( ambientBotH, ambientTopH, uvwZ );
				const half3 scatterRgb =
					directSunRgb * multiEnergy + ambientRgb * ( 0.45h + 0.55h * uvwZ ) + internalBolt;
				const float sigmaE = max( density * nearSigmaScale, 1e-5f );
				const half stepT = exp( half( -sigmaE * dt ) );
				const half stepOpacity = transmittance * ( 1.0h - stepT );
				weightedDistSum += t * float( stepOpacity );
				distWeightSum += float( stepOpacity );
				accumRadiance += scatterRgb * stepOpacity;
				transmittance *= stepT;
			}
			t += dt;
		}
	}

	// ---- PASS 2: Far-field tropospheric procedural cloud layer (>200 m) ----
	if ( hasFar && transmittance > 0.025h ) {
		const uint32_t maxSteps = max( params.frameAndFlags.z, 16u );
		const float spanM = farEnd - farStart;
		const float fineStepM = max( spanM / float( maxSteps ), 28.0f );
		const float coarseStepM = fineStepM * 4.0f;

		const float botM = params.layerAltitudeM.x;
		const float invTwoRPlanet = params.precompParams.y;
		const float invLayerThick = params.precompParams.z;
		const float invWeatherSpan = params.precompParams.w;
		const float2 windDriftXY = pre.windDriftXY;
		const float2 windShearXY = pre.windShearXY;
		const float detailInvScale = max( params.layerAltitudeM.w, 0.25f ) * ( 1.0f / 420.0f );
		const float weatherMaxMip = float( max( weatherMap.get_num_mip_levels(), 1u ) - 1u );
		const float weatherTexelM =
			1.0f / max( invWeatherSpan * float( max( weatherMap.get_width(), 1u ) ), 1e-6f );
		const float baseMaxMip = float( max( baseNoise128.get_num_mip_levels(), 1u ) - 1u );
		const float baseTexelM = 3200.0f / float( max( baseNoise128.get_width(), 1u ) );
		const float detailMaxMip = float( max( detailNoise32.get_num_mip_levels(), 1u ) - 1u );
		const float detailTexelM =
			1.0f / max( detailInvScale * float( max( detailNoise32.get_width(), 1u ) ), 1e-6f );
		// Scalar planetary height fraction along ray: alt(t) = camM.z + t*(rayDir.z + t*rayCurv)
		const float rayCurv = dot( rayDir.xy, rayDir.xy ) * invTwoRPlanet;
		const float camAltSubBot = camM.z - botM;

		bool coarseMode = true;
		uint32_t zeroStreak = 0u;
		float t = farStart + jitter * fineStepM;

		for ( uint32_t s = 0u; s < maxSteps && t < farEnd && transmittance > 0.025h; ++s ) {
			const float stepGrow = fma( 0.06f, float( s ), 1.0f );
			const float dt = ( coarseMode ? coarseStepM : fineStepM ) * stepGrow;
			const float hf = saturate( fma( t, fma( t, rayCurv, rayDir.z ), camAltSubBot ) * invLayerThick );
			const float3 posM = fma( rayDir, float3( t ), camM );
			half4 weather = half4( 0.0h );
			float3 warpedM = posM;
			const float coneFootprintM = max( t * pre.pixelAngleRad, 1.0f );
			const float weatherMip =
				clamp( log2( max( coneFootprintM / weatherTexelM, 1.0f ) ), 0.0f, weatherMaxMip );
			const float fineBaseMip =
				clamp( log2( max( coneFootprintM / baseTexelM, 1.0f ) ), 0.0f, baseMaxMip );
			const float baseMip = coarseMode ? min( max( fineBaseMip, 2.0f ), baseMaxMip ) : fineBaseMip;
			const float baseDensity =
				nubisSampleFarBaseDensity( posM, hf, baseMip, weatherMip, windDriftXY, windShearXY,
										   invWeatherSpan, hasStorm, params, baseNoise128, weatherMap, weather,
										   warpedM );

			if ( baseDensity > 0.002f ) {
				if ( coarseMode ) {
					t = max( farStart, t - dt * 0.5f );
					coarseMode = false;
					zeroStreak = 0u;
					continue;
				}
				zeroStreak = 0u;
				const float detailMip =
					clamp( log2( max( coneFootprintM / detailTexelM, 1.0f ) ), 0.0f, detailMaxMip );
				const float detDistFade = 1.0f - nubisSmoothstep( 9000.0f, 13000.0f, t );
				const float detTransFade = nubisSmoothstep( 0.08f, 0.22f, float( transmittance ) );
				const float detDensFade = nubisSmoothstep( 0.004f, 0.020f, baseDensity );
				const float detailWeight = detDistFade * detTransFade * detDensFade;
				const float density =
					( detailWeight > 1e-4f )
						? nubisApplyDetailErosion( baseDensity, warpedM, hf, detailInvScale, detailMip,
												   detailWeight, detailNoise32 )
						: baseDensity;
				if ( density > 0.001f ) {
					const float farTransFade = nubisSmoothstep( 0.14f, 0.36f, float( transmittance ) );
					const float tap3Weight = ( 1.0f - nubisSmoothstep( 12000.0f, 16500.0f, t ) ) * farTransFade;
					const float tap45Weight = ( 1.0f - nubisSmoothstep( 5200.0f, 8200.0f, t ) ) * farTransFade;
					const float lightDepth =
						max( nubisLightConeFarFast( hf, warpedM, weather, pre, tap3Weight, tap45Weight,
													sigmaBase, baseNoise128 ),
							 0.0f );
					const float sigmaE =
						max( density * sigmaBase * float( mix( 1.0h, 1.85h, weather.g ) ), 1e-5f );
					const float edgeTau = min( lightDepth, sigmaE * dt * 2.5f );
					const half e3 = exp( half( -lightDepth * 0.125f ) );
					const half e2 = e3 * e3;
					const half e1 = e2 * e2;
					const half e0 = e1 * e1;
					half multiEnergy = dot( half4( e0, e1, e2, e3 ), rayPhaseOct );
					const half pTerm = 1.0h - exp( half( -edgeTau * 2.0f ) );
					multiEnergy *= mix( 1.0h, mix( pTerm, 1.0h, fwdRel ), powderStrength );
					const half3 internalBolt =
						hasLightning ? nubisEvaluateLightning( posM, density, params ) : half3( 0.0h );
					const half hfH = half( hf );
					const half3 ambientRgb = mix( ambientBotH, ambientTopH, hfH );
					const half precipDarken = mix( 1.0h, 0.52h, weather.g );
					const half3 scatterRgb = directSunRgb * multiEnergy +
											 ambientRgb * ( ( 0.35h + 0.65h * hfH ) * precipDarken ) +
											 internalBolt;

					const half stepT = exp( half( -sigmaE * dt ) );
					const half stepOpacity = transmittance * ( 1.0h - stepT );
					weightedDistSum += t * float( stepOpacity );
					distWeightSum += float( stepOpacity );
					accumRadiance += scatterRgb * stepOpacity;
					transmittance *= stepT;
				}
			} else {
				++zeroStreak;
				if ( !coarseMode && zeroStreak >= 3u )
					coarseMode = true;
			}
			t += dt;
		}
	}

	// ---- Analytical Atmospheric Aerial-Perspective Blending ----
	const half finalTrans = saturate( transmittance );
	if ( ( flags & kNubisFlagAerialPerspective ) != 0u && distWeightSum > 1e-5f &&
		 params.aerialPerspective.w > 1e-7f ) {
		const float meanDistM = weightedDistSum / distWeightSum;
		const half aerialT = exp( half( -meanDistM * params.aerialPerspective.w ) );
		const half cloudOpacity = 1.0h - finalTrans;
		const half3 aerialInscatter =
			half3( params.aerialPerspective.rgb ) * ( ( 1.0h - aerialT ) * cloudOpacity );
		accumRadiance = accumRadiance * aerialT + aerialInscatter;
	}

	return half4( accumRadiance, finalTrans );
}

} // namespace clouds
} // namespace world
} // namespace engine

using namespace engine::world::clouds;

// ============================================================================
// Startup GPU Volume Synthesis Kernels (Zero Heavy 3D Disk Assets!)
// Threadgroup-Cooperative Lattice Caching: 64x fewer PCG3D hashes, exact output!
// ============================================================================

inline float nubisEvalPerlinCached( float3 f, const threadgroup half4* grad8 ) {
	const float3 u = nubisQuintic( f );
	const float n000 = dot( float3( grad8[0].xyz ), f );
	const float n100 = dot( float3( grad8[1].xyz ), f - float3( 1.0f, 0.0f, 0.0f ) );
	const float n010 = dot( float3( grad8[2].xyz ), f - float3( 0.0f, 1.0f, 0.0f ) );
	const float n110 = dot( float3( grad8[3].xyz ), f - float3( 1.0f, 1.0f, 0.0f ) );
	const float n001 = dot( float3( grad8[4].xyz ), f - float3( 0.0f, 0.0f, 1.0f ) );
	const float n101 = dot( float3( grad8[5].xyz ), f - float3( 1.0f, 0.0f, 1.0f ) );
	const float n011 = dot( float3( grad8[6].xyz ), f - float3( 0.0f, 1.0f, 1.0f ) );
	const float n111 = dot( float3( grad8[7].xyz ), f - float3( 1.0f, 1.0f, 1.0f ) );
	const float nx00 = mix( n000, n100, u.x );
	const float nx10 = mix( n010, n110, u.x );
	const float nx01 = mix( n001, n101, u.x );
	const float nx11 = mix( n011, n111, u.x );
	return saturate( mix( mix( nx00, nx10, u.y ), mix( nx01, nx11, u.y ), u.z ) * 0.7f + 0.5f );
}

inline float nubisEvalWorleyCached( half3 localF, const threadgroup half4* pts27 ) {
	half m0 = half( 100.0h );
	half m1 = half( 100.0h );
	half m2 = half( 100.0h );
	for ( uint32_t i = 0u; i < 27u; i += 3u ) {
		const half3 d0 = pts27[i + 0u].xyz - localF;
		const half3 d1 = pts27[i + 1u].xyz - localF;
		const half3 d2 = pts27[i + 2u].xyz - localF;
		m0 = min( m0, dot( d0, d0 ) );
		m1 = min( m1, dot( d1, d1 ) );
		m2 = min( m2, dot( d2, d2 ) );
	}
	const half minDist2 = min( m0, min( m1, m2 ) );
	return 1.0f - saturate( sqrt( float( minDist2 ) ) );
}

kernel void nubisBuildBaseNoise128( texture3d<float, access::write> outNoise [[texture( 0 )]],
									constant NubisSynthParams& params [[buffer( 0 )]],
									uint3 gid [[thread_position_in_grid]],
									uint lid [[thread_index_in_threadgroup]],
									uint3 tgId [[threadgroup_position_in_grid]],
									uint3 tgDims [[threads_per_threadgroup]] ) {
	const uint3 dims = uint3( outNoise.get_width(), outNoise.get_height(), outNoise.get_depth() );
	const uint32_t seed = uint32_t( max( params.coverageParams.w, 0.0f ) ) * 997u + 13u;

	// Fast cooperative path for 128^3 with 4x4x4 threadgroups:
	// All 64 threads in a TG share the exact same baseCell across all 4 Perlin & 4 Worley octaves!
	if ( all( dims == uint3( 128u ) ) && all( tgDims == uint3( 4u ) ) ) {
		threadgroup half4 tgPerlinGrad[32];
		threadgroup half4 tgWorleyPts[108];

		constexpr uint32_t kPSeeds[4] = { 1u, 17u, 43u, 89u };
		constexpr uint32_t kWSeeds[4] = { 131u, 257u, 521u, 1031u };

		// 32 Perlin gradients (4 octaves x 8 corners) computed once by lanes 0..31.
		if ( lid < 32u ) {
			const uint32_t oct = lid >> 3u;
			const uint32_t cIdx = lid & 7u;
			const uint32_t shift = 3u - oct; // tgId >> {3,2,1,0} == baseCell for period {4,8,16,32}
			const uint32_t mask = ( 4u << oct ) - 1u;
			const uint3 baseCell = tgId >> shift;
			const uint3 corner = ( baseCell + uint3( cIdx & 1u, ( cIdx >> 1u ) & 1u, cIdx >> 2u ) ) & mask;
			tgPerlinGrad[lid] = half4( half3( nubisGradient3( corner, seed + kPSeeds[oct] ) ), 0.0h );
		}

		// 108 Worley neighbor points (4 octaves x 27 offsets) computed cooperatively by 64 threads
		// (<2/thread!).
		for ( uint32_t idx = lid; idx < 108u; idx += 64u ) {
			const uint32_t oct = idx / 27u;
			const uint32_t k = idx - oct * 27u;
			const int32_t dx = int32_t( k % 3u ) - 1;
			const int32_t dy = int32_t( ( k / 3u ) % 3u ) - 1;
			const int32_t dz = int32_t( k / 9u ) - 1;
			const uint32_t shift = 3u - oct;
			const uint32_t mask = ( 4u << oct ) - 1u;
			const int3 baseCell = int3( tgId >> shift );
			const uint3 wrapped = uint3( baseCell + int3( dx, dy, dz ) ) & mask;
			const float3 jitter = nubisHash33( wrapped, seed + kWSeeds[oct] );
			tgWorleyPts[idx] = half4( half3( float3( dx, dy, dz ) + jitter ), 0.0h );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( any( gid >= dims ) )
			return;

		const float3 uvw = ( float3( gid ) + 0.5f ) * ( 1.0f / 128.0f );
		const float3 f0 = fract( uvw * 4.0f );
		const float3 f1 = fract( uvw * 8.0f );
		const float3 f2 = fract( uvw * 16.0f );
		const float3 f3 = fract( uvw * 32.0f );

		const float p0 = nubisEvalPerlinCached( f0, &tgPerlinGrad[0] );
		const float p1 = nubisEvalPerlinCached( f1, &tgPerlinGrad[8] );
		const float p2 = nubisEvalPerlinCached( f2, &tgPerlinGrad[16] );
		const float p3 = nubisEvalPerlinCached( f3, &tgPerlinGrad[24] );
		const float perlinFbm = p0 * 0.5333f + p1 * 0.2667f + p2 * 0.1333f + p3 * 0.0667f;

		const float w0 = nubisEvalWorleyCached( half3( f0 ), &tgWorleyPts[0] );
		const float w1 = nubisEvalWorleyCached( half3( f1 ), &tgWorleyPts[27] );
		const float w2 = nubisEvalWorleyCached( half3( f2 ), &tgWorleyPts[54] );
		const float w3 = nubisEvalWorleyCached( half3( f3 ), &tgWorleyPts[81] );

		const float worleyG = w0 * 0.625f + w1 * 0.25f + w2 * 0.125f;
		const float worleyB = w1 * 0.625f + w2 * 0.25f + w3 * 0.125f;
		const float worleyA = w2 * 0.625f + w3 * 0.375f;
		const float perlinWorley = saturate( nubisRemap( perlinFbm, 0.0f, 1.0f, worleyG, 1.0f ) );

		outNoise.write( float4( perlinWorley, worleyG, worleyB, worleyA ), gid );
		return;
	}

	if ( any( gid >= dims ) )
		return;
	const float3 uvw = ( float3( gid ) + 0.5f ) / float3( dims );
	constexpr int kPeriods[4] = { 4, 8, 16, 32 };
	constexpr uint32_t kPSeeds[4] = { 1u, 17u, 43u, 89u };
	constexpr uint32_t kWSeeds[4] = { 131u, 257u, 521u, 1031u };
	constexpr float kPWeights[4] = { 0.5333f, 0.2667f, 0.1333f, 0.0667f };
	float perlinFbm = 0.0f;
	float wOct[4];
	for ( uint32_t oct = 0u; oct < 4u; ++oct ) {
		perlinFbm += kPWeights[oct] * nubisPerlin3DTileable( uvw, kPeriods[oct], seed + kPSeeds[oct] );
		wOct[oct] = nubisWorley3DTileable( uvw, kPeriods[oct], seed + kWSeeds[oct] );
	}
	const float worleyG = wOct[0] * 0.625f + wOct[1] * 0.25f + wOct[2] * 0.125f;
	const float worleyB = wOct[1] * 0.625f + wOct[2] * 0.25f + wOct[3] * 0.125f;
	const float worleyA = wOct[2] * 0.625f + wOct[3] * 0.375f;
	const float perlinWorley = saturate( nubisRemap( perlinFbm, 0.0f, 1.0f, worleyG, 1.0f ) );

	outNoise.write( float4( perlinWorley, worleyG, worleyB, worleyA ), gid );
}

kernel void nubisBuildDetailNoise32( texture3d<float, access::write> outDetail [[texture( 0 )]],
									 constant NubisSynthParams& params [[buffer( 0 )]],
									 uint3 gid [[thread_position_in_grid]],
									 uint lid [[thread_index_in_threadgroup]],
									 uint3 tgId [[threadgroup_position_in_grid]],
									 uint3 tgDims [[threads_per_threadgroup]] ) {
	const uint3 dims = uint3( outDetail.get_width(), outDetail.get_height(), outDetail.get_depth() );
	const uint32_t seed = uint32_t( max( params.coverageParams.w, 0.0f ) ) * 1223u + 71u;

	if ( all( dims == uint3( 32u ) ) && all( tgDims == uint3( 4u ) ) ) {
		threadgroup half4 tgPerlinGrad[8];
		threadgroup half4 tgW4[27];
		threadgroup half4 tgW8[27];
		threadgroup half4 tgW16[64]; // 4x4x4 lattice halo around the 2x2x2 cells in this TG!

		if ( lid < 8u ) {
			const uint3 corner = ( tgId + uint3( lid & 1u, ( lid >> 1u ) & 1u, lid >> 2u ) ) & 7u;
			tgPerlinGrad[lid] = half4( half3( nubisGradient3( corner, seed + 149u ) ), 0.0h );
		}
		if ( lid < 27u ) {
			const int32_t dx = int32_t( lid % 3u ) - 1;
			const int32_t dy = int32_t( ( lid / 3u ) % 3u ) - 1;
			const int32_t dz = int32_t( lid / 9u ) - 1;
			const int3 off = int3( dx, dy, dz );
			const uint3 w4Cell = uint3( int3( tgId >> 1u ) + off ) & 3u;
			const uint3 w8Cell = uint3( int3( tgId ) + off ) & 7u;
			tgW4[lid] = half4( half3( float3( off ) + nubisHash33( w4Cell, seed + 11u ) ), 0.0h );
			tgW8[lid] = half4( half3( float3( off ) + nubisHash33( w8Cell, seed + 29u ) ), 0.0h );
		}
		{
			// 64 threads fill 4x4x4 = 64 cells for period=16 (1 hash per thread!).
			const int3 haloOff =
				int3( int32_t( lid & 3u ) - 1, int32_t( ( lid >> 2u ) & 3u ) - 1, int32_t( lid >> 4u ) - 1 );
			const uint3 w16Cell = uint3( int3( tgId << 1u ) + haloOff ) & 15u;
			tgW16[lid] = half4( half3( nubisHash33( w16Cell, seed + 67u ) ), 0.0h );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		if ( any( gid >= dims ) )
			return;

		const float3 uvw = ( float3( gid ) + 0.5f ) * ( 1.0f / 32.0f );
		const float3 f4 = fract( uvw * 4.0f );
		const float3 f8 = fract( uvw * 8.0f );
		const float3 p16 = uvw * 16.0f;
		const uint3 cell16 = ( gid >> 1u ) & 1u; // 0 or 1 within this TG's 2x2x2 cells
		const half3 f16 = half3( p16 - floor( p16 ) );

		const float w4 = nubisEvalWorleyCached( half3( f4 ), tgW4 );
		const float w8 = nubisEvalWorleyCached( half3( f8 ), tgW8 );
		half minD2 = half( 100.0h );
		for ( int32_t dz = -1; dz <= 1; ++dz ) {
			const uint32_t hz = uint32_t( int32_t( cell16.z ) + 1 + dz ) << 4u;
			for ( int32_t dy = -1; dy <= 1; ++dy ) {
				const uint32_t hyz = hz | ( uint32_t( int32_t( cell16.y ) + 1 + dy ) << 2u );
				for ( int32_t dx = -1; dx <= 1; ++dx ) {
					const uint32_t hIdx = hyz | uint32_t( int32_t( cell16.x ) + 1 + dx );
					const half3 delta = half3( float( dx ), float( dy ), float( dz ) ) + tgW16[hIdx].xyz - f16;
					minD2 = min( minD2, dot( delta, delta ) );
				}
			}
		}
		const float w16 = 1.0f - saturate( sqrt( float( minD2 ) ) );
		const float curl = nubisEvalPerlinCached( f8, tgPerlinGrad );

		const float r = w4 * 0.625f + w8 * 0.25f + w16 * 0.125f;
		const float g = w8 * 0.625f + w16 * 0.375f;
		outDetail.write( float4( r, g, w16, curl ), gid );
		return;
	}

	if ( any( gid >= dims ) )
		return;
	const float3 uvw = ( float3( gid ) + 0.5f ) / float3( dims );
	float w4 = nubisWorley3DTileable( uvw, 4, seed + 11u );
	float w8 = nubisWorley3DTileable( uvw, 8, seed + 29u );
	float w16 = nubisWorley3DTileable( uvw, 16, seed + 67u );
	float curl = nubisPerlin3DTileable( uvw, 8, seed + 149u );

	float r = w4 * 0.625f + w8 * 0.25f + w16 * 0.125f;
	float g = w8 * 0.625f + w16 * 0.375f;
	float b = w16;
	outDetail.write( float4( r, g, b, curl ), gid );
}

kernel void nubisBuildWeatherMap( texture2d<float, access::write> outWeather [[texture( 0 )]],
								  constant NubisSynthParams& params [[buffer( 0 )]],
								  uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( outWeather.get_width(), outWeather.get_height() );
	if ( any( gid >= dims ) )
		return;
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( dims );
	const uint32_t seed = uint32_t( max( params.coverageParams.w, 0.0f ) ) * 613u + 5u;
	const float timeDrift = params.weatherOriginScale.w * 0.002f;

	float covField = nubisFbm2DTileable( uv + float2( timeDrift, 0.0f ), 4, seed + 3u );
	float covDetail = nubisFbm2DTileable( uv * 2.0f - float2( 0.0f, timeDrift * 0.5f ), 8, seed + 41u );
	float shapedCov = smoothstep( 0.28f, 0.72f, mix( covField, covDetail, 0.32f ) );
	float regionalCov = saturate( shapedCov * 0.90f + ( params.coverageParams.x - 0.45f ) * 0.85f );

	float precipNoise = nubisFbm2DTileable( uv + float2( 0.37f, -0.19f ), 4, seed + 97u );
	float precip = saturate( smoothstep( 0.35f, 0.85f, regionalCov * 0.7f + precipNoise * 0.45f ) * 0.75f +
							 params.coverageParams.y * 0.5f );

	float typeNoise = nubisFbm2DTileable( uv + float2( -0.23f, 0.61f ), 4, seed + 173u );
	float cloudType = saturate( mix( typeNoise, params.coverageParams.z, 0.60f ) );

	// Superstorm cyclonic vortex spiral intensity in alpha channel (skip atan2/sin when inactive or outside).
	float vortexVal = 0.0f;
	const float stormIntensity = saturate( params.vortexParams.w );
	if ( stormIntensity > 1e-5f ) {
		float2 delta = uv - params.vortexParams.xy;
		delta -= round( delta );
		const float vRad = max( params.vortexParams.z, 0.05f );
		const float maxDist = 1.15f * vRad;
		const float dist2 = dot( delta, delta );
		if ( dist2 < maxDist * maxDist ) {
			const float dist = sqrt( dist2 );
			const float angle = atan2( delta.y, delta.x );
			const float spiral = 0.5f + 0.5f * fast::sin( angle * 3.0f + ( dist / vRad ) * 9.0f -
														  params.weatherOriginScale.w * 0.8f );
			const float eyeMask = smoothstep( 0.08f * vRad, 0.25f * vRad, dist );
			const float outerMask = 1.0f - smoothstep( 0.45f * vRad, maxDist, dist );
			vortexVal = saturate( eyeMask * outerMask * ( 0.65f + 0.35f * spiral ) * stormIntensity );
			regionalCov = saturate( max( regionalCov, vortexVal * 0.92f ) );
			precip = saturate( max( precip, vortexVal * 0.85f ) );
			cloudType = saturate( max( cloudType, vortexVal * 0.96f ) );
		}
	}

	outWeather.write( float4( regionalCov, precip, cloudType, vortexVal ), gid );
}

// Nubis^3 Near-Field Voxel Frankencloudscape (128x128x64 RG16Float):
//   R = fluid-billow cloud density [0..1]
//   G = conservative Signed Distance Field (SDF) in metres (>0 outside, <=0 inside)
kernel void nubisBuildSdfCloudscape( texture3d<float, access::write> outSdf [[texture( 0 )]],
									 constant NubisSynthParams& params [[buffer( 0 )]],
									 uint3 gid [[thread_position_in_grid]] ) {
	const uint3 dims = uint3( outSdf.get_width(), outSdf.get_height(), outSdf.get_depth() );
	if ( any( gid >= dims ) )
		return;
	const float3 halfExt = max( params.sdfBoxHalfExtM.xyz, float3( 10.0f ) );
	const float minExt = min( halfExt.x, min( halfExt.y, halfExt.z ) );
	const float3 uvw = ( float3( gid ) + 0.5f ) / float3( dims );
	const float3 pM = ( uvw * 2.0f - 1.0f ) * halfExt;

	// Barrier-free register-only ellipsoid SDF union (zero TG SRAM / barrier overhead!).
	const float3 invAxisScale = float3( 1.0f / 1.35f, 1.0f / 1.25f, 1.0f / 0.95f );
	float d = 1e6f;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		const float4 lobe = kNubisSdfLobes[i];
		const float baseR = lobe.w * minExt;
		const float invBaseR = 1.0f / baseR;
		const float3 invR = invAxisScale * invBaseR;
		const float lobeD = nubisEllipsoidSdfInv( pM, lobe.xyz * halfExt, invR, invR * invR, baseR * 0.95f );
		d = ( i == 0u ) ? lobeD : nubisSmin( d, lobeD, 14.0f );
	}

	float density = 0.0f;
	if ( d < 0.0f ) {
		const uint32_t seed = uint32_t( max( params.coverageParams.w, 0.0f ) ) * 419u + 23u;
		const float pBillow = nubisPerlin3DTileable( uvw, 6, seed + 7u );
		const float wBillow = nubisWorley3DTileable( uvw, 6, seed + 59u );
		const float wFine = nubisWorley3DTileable( uvw, 12, seed + 113u );
		const float billowShape =
			saturate( nubisRemap( pBillow, 0.0f, 1.0f, wBillow * 0.65f + wFine * 0.35f, 1.0f ) );
		const float depthInside = saturate( -d / max( minExt * 0.28f, 1.0f ) );
		density = saturate( smoothstep( 0.0f, 0.55f, depthInside ) * ( 0.45f + 0.55f * billowShape ) *
							max( params.sdfBoxHalfExtM.w, 0.1f ) );
	}
	outSdf.write( float4( density, d, 0.0f, 0.0f ), gid );
}

// ============================================================================
// 1/16th-Res (4x4 Bayer) Raymarch + Full-Res Temporal Resolve Kernels
// ============================================================================

struct NubisEdgeIndirectArgs {
	atomic_uint threadgroupsX;
	uint32_t threadgroupsY;
	uint32_t threadgroupsZ;
	atomic_uint pixelCount;
};

kernel void nubisRaymarchQuarter4x4( texture2d<float, access::sample> depthTex [[texture( 0 )]],
									 texture3d<half, access::sample> baseNoise128 [[texture( 1 )]],
									 texture3d<half, access::sample> detailNoise32 [[texture( 2 )]],
									 texture2d<half, access::sample> weatherMap [[texture( 3 )]],
									 texture3d<half, access::sample> sdfCloud [[texture( 4 )]],
									 texture2d<half, access::write> outQuarterCloud [[texture( 5 )]],
									 texture2d<float, access::write> outQuarterDepth [[texture( 6 )]],
									 constant NubisParams& params [[buffer( 0 )]],
									 device NubisEdgeIndirectArgs& edgeArgs [[buffer( 1 )]],
									 uint2 gid [[thread_position_in_grid]],
									 uint lid [[thread_index_in_threadgroup]] ) {
	threadgroup NubisConePrecomp tgPre;
	if ( lid == 0u ) {
		nubisBuildConePrecomp( params, tgPre );
	}
	// Reset indirect edge dispatch arguments in thread (0,0) before the existing texture/buffer barrier,
	// eliminating the standalone nubisResetEdgeIndirect dispatch!
	if ( gid.x == 0u && gid.y == 0u ) {
		atomic_store_explicit( &edgeArgs.threadgroupsX, 0u, memory_order_relaxed );
		edgeArgs.threadgroupsY = 1u;
		edgeArgs.threadgroupsZ = 1u;
		atomic_store_explicit( &edgeArgs.pixelCount, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint2 qDims = uint2( outQuarterCloud.get_width(), outQuarterCloud.get_height() );
	if ( any( gid >= qDims ) )
		return;
	const uint2 fullDims = uint2( params.renderConfig.xy );
	const uint2 subOffset = nubisBayerOffset( params.frameAndFlags.x );
	const uint2 fullPixel = min( gid * kNubisTemporalBlock + subOffset, fullDims - uint2( 1u ) );

	const float revZDepth = depthTex.read( fullPixel ).r;
	const half4 cloud = nubisEvaluateRay( fullPixel, revZDepth, params, tgPre, baseNoise128, detailNoise32,
										  weatherMap, sdfCloud );
	outQuarterCloud.write( cloud, gid );
	outQuarterDepth.write( float4( revZDepth, 0.0f, 0.0f, 0.0f ), gid );
}

// Depth-weighted bilateral 4-tap bilinear history reconstruction over the exact prevUv footprint.
// Eliminates 1-pixel point-depth vs bilinear-history mismatch across foreground/sky silhouettes.
inline half4 nubisSampleHistoryBilateral( float2 prevUv, uint2 currPx, bool isStatic, float currDepth,
										  bool currIsSky, float relThresh, float2 velocityPx, float2 uv,
										  uint2 fullDims, texture2d<float, access::sample> prevDepthTex,
										  texture2d<half, access::sample> historyCloud, thread bool& outValid ) {
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
	if ( isStatic ) {
		const float prevDepth = prevDepthTex.read( currPx ).r;
		const bool prevIsSky = ( prevDepth <= 1e-6f );
		bool ok = ( prevIsSky == currIsSky );
		if ( ok && !currIsSky ) {
			const float relDiff = abs( currDepth - prevDepth ) / max( max( currDepth, prevDepth ), 1e-4f );
			ok = ( relDiff <= relThresh );
		}
		outValid = ok;
		return ok ? historyCloud.read( currPx ) : half4( 0.0h, 0.0h, 0.0h, 1.0h );
	}

	const float4 gDepth = prevDepthTex.gather( clampLin, prevUv );
	if ( currIsSky && all( gDepth <= float4( 1e-6f ) ) ) {
		if ( dot( velocityPx, velocityPx ) > 0.5625f ) {
			const float2 trailUv = clamp( prevUv + ( prevUv - uv ) * 0.25f, float2( 0.0f ), float2( 1.0f ) );
			if ( any( prevDepthTex.gather( clampLin, trailUv ) > float4( 1e-6f ) ) ) {
				outValid = false;
				return half4( 0.0h, 0.0h, 0.0h, 1.0h );
			}
		}
		outValid = true;
		return historyCloud.sample( clampLin, prevUv, level( 0.0f ) );
	}

	const float2 fullDimsF = float2( fullDims );
	const int2 maxPxI = int2( fullDims ) - int2( 1 );
	const float2 texelPos = prevUv * fullDimsF - float2( 0.5f );
	const int2 baseI = int2( floor( texelPos ) );
	const float2 frac = saturate( texelPos - float2( baseI ) );
	const float bw[4] = { ( 1.0f - frac.x ) * ( 1.0f - frac.y ), frac.x * ( 1.0f - frac.y ),
						  ( 1.0f - frac.x ) * frac.y, frac.x * frac.y };
	const int2 offs[4] = { int2( 0, 0 ), int2( 1, 0 ), int2( 0, 1 ), int2( 1, 1 ) };

	float4 acc = float4( 0.0f );
	float wSum = 0.0f;
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		const uint2 pI = uint2( clamp( baseI + offs[i], int2( 0 ), maxPxI ) );
		const float pd = prevDepthTex.read( pI ).r;
		const bool pSky = ( pd <= 1e-6f );
		if ( pSky != currIsSky )
			continue;
		float dw = 1.0f;
		if ( !currIsSky ) {
			const float relDiff = abs( currDepth - pd ) / max( max( currDepth, pd ), 1e-4f );
			if ( relDiff > relThresh )
				continue;
			const float r = relDiff / max( relThresh, 1e-4f );
			dw = exp( -3.0f * r * r );
		}
		const float w = bw[i] * dw;
		if ( w > 1e-6f ) {
			acc += float4( historyCloud.read( pI ) ) * w;
			wSum += w;
		}
	}
	if ( wSum <= 1e-4f ) {
		outValid = false;
		return half4( 0.0h, 0.0h, 0.0h, 1.0h );
	}
	if ( dot( velocityPx, velocityPx ) > 0.5625f ) {
		const uint2 trailPx = uint2( clamp( ( prevUv + ( prevUv - uv ) * 0.25f ) * fullDimsF, float2( 0.0f ),
											float2( maxPxI ) ) );
		const float trailD = prevDepthTex.read( trailPx ).r;
		if ( ( trailD <= 1e-6f ) != currIsSky ) {
			outValid = false;
			return half4( 0.0h, 0.0h, 0.0h, 1.0h );
		}
	}
	outValid = true;
	return half4( acc / wSum );
}

kernel void nubisTemporalResolve( texture2d<float, access::sample> currDepthTex [[texture( 0 )]],
								  texture2d<float, access::sample> prevDepthTex [[texture( 1 )]],
								  texture2d<half, access::sample> quarterCloud [[texture( 2 )]],
								  texture2d<float, access::sample> quarterDepth [[texture( 3 )]],
								  texture2d<half, access::sample> historyCloud [[texture( 4 )]],
								  texture3d<half, access::sample> baseNoise128 [[texture( 5 )]],
								  texture3d<half, access::sample> detailNoise32 [[texture( 6 )]],
								  texture2d<half, access::sample> weatherMap [[texture( 7 )]],
								  texture3d<half, access::sample> sdfCloud [[texture( 8 )]],
								  texture2d<half, access::write> outResolved [[texture( 9 )]],
								  constant NubisParams& params [[buffer( 0 )]],
								  uint2 gid [[thread_position_in_grid]],
								  uint lid [[thread_index_in_threadgroup]] ) {
	threadgroup NubisConePrecomp tgPre;
	if ( lid == 0u ) {
		nubisBuildConePrecomp( params, tgPre );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint2 fullDims = uint2( outResolved.get_width(), outResolved.get_height() );
	if ( any( gid >= fullDims ) )
		return;

	const float currDepth = currDepthTex.read( gid ).r;
	const uint32_t frameIdx = params.frameAndFlags.x;
	const bool forceFull = ( params.frameAndFlags.w & kNubisFlagForceFullEval ) != 0u;
	const bool enableTemporal = ( params.frameAndFlags.w & kNubisFlagTemporal ) != 0u;

	if ( forceFull || !enableTemporal ) {
		const half4 exact = nubisEvaluateRay( gid, currDepth, params, tgPre, baseNoise128, detailNoise32,
											  weatherMap, sdfCloud );
		outResolved.write( exact, gid );
		return;
	}

	const uint2 qDims = uint2( quarterCloud.get_width(), quarterCloud.get_height() );
	const uint2 block = min( gid >> 2u, qDims - uint2( 1u ) );
	const uint2 sub = gid & 3u;
	const uint2 activeSub = nubisBayerOffset( frameIdx );
	const bool isFreshPixel = all( sub == activeSub );

	// Combined 1-matmul clip-to-prev-clip reprojection.
	const float2 fullDimsF = float2( fullDims );
	const float2 uv = ( float2( gid ) + 0.5f ) / fullDimsF;
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const bool currIsSky = ( currDepth <= 1e-6f );
	const float zReproj = currIsSky ? params.precompParams.x : currDepth;
	const float4 prevClip = params.currClipToPrevClip * float4( ndc, zReproj, 1.0f );

	bool validHistory = ( frameIdx > 0u ) && ( prevClip.w > 1e-6f );
	float2 prevUv = float2( -1.0f );
	if ( validHistory ) {
		const float2 prevNdc = prevClip.xy / prevClip.w;
		prevUv = float2( prevNdc.x * 0.5f + 0.5f, 0.5f - prevNdc.y * 0.5f );
		if ( any( prevUv < float2( 0.0f ) ) || any( prevUv > float2( 1.0f ) ) )
			validHistory = false;
	}

	const float relThresh = max( params.renderConfig.z, 0.02f );
	const float2 velocityPx = ( prevUv - uv ) * fullDimsF;
	const bool isStatic = validHistory && all( abs( velocityPx ) < float2( 1e-3f ) );

	half4 hist = half4( 0.0h, 0.0h, 0.0h, 1.0h );
	bool histValid = false;
	if ( validHistory ) {
		hist = nubisSampleHistoryBilateral( prevUv, gid, isStatic, currDepth, currIsSky, relThresh, velocityPx,
											uv, fullDims, prevDepthTex, historyCloud, histValid );
	}
	const bool depthDiscontinuity = !histValid;

	const float blockDepth = quarterDepth.read( block ).r;
	const bool blockIsSky = ( blockDepth <= 1e-6f );
	bool blockDepthMismatch = ( currIsSky != blockIsSky );
	if ( !blockDepthMismatch && !currIsSky ) {
		const float relBlockDiff = abs( currDepth - blockDepth ) / max( max( currDepth, blockDepth ), 1e-4f );
		blockDepthMismatch = ( relBlockDiff > relThresh );
	}

	if ( isFreshPixel ) {
		const half4 fresh = quarterCloud.read( block );
		if ( validHistory && !depthDiscontinuity ) {
			const half alpha = half( clamp( params.renderConfig.w, 0.05f, 1.0f ) );
			outResolved.write( mix( hist, fresh, alpha ), gid );
		} else {
			outResolved.write( fresh, gid );
		}
		return;
	}

	// Permanent silhouette edge disocclusion rejection (runs on EVERY frame, never disabled after frame 16!).
	if ( !validHistory || depthDiscontinuity || blockDepthMismatch ) {
		const half4 exact = nubisEvaluateRay( gid, currDepth, params, tgPre, baseNoise128, detailNoise32,
											  weatherMap, sdfCloud );
		outResolved.write( exact, gid );
		return;
	}

	// Depth-aware 5-tap cross neighborhood clamp from fresh quarter-res samples.
	half4 nMin = half4( 65000.0h );
	half4 nMax = half4( -65000.0h );
	uint32_t validTaps = 0u;
	for ( uint32_t k = 0u; k < 5u; ++k ) {
		const int2 nb = clamp( int2( block ) + kNubisCrossOffsets[k], int2( 0 ), int2( qDims ) - int2( 1 ) );
		const float nbDepth = quarterDepth.read( uint2( nb ) ).r;
		const bool nbSky = ( nbDepth <= 1e-6f );
		const bool match =
			( nbSky == currIsSky ) &&
			( currIsSky || abs( nbDepth - currDepth ) <= relThresh * max( max( nbDepth, currDepth ), 1e-4f ) );
		if ( match ) {
			const half4 tap = quarterCloud.read( uint2( nb ) );
			nMin = min( nMin, tap );
			nMax = max( nMax, tap );
			++validTaps;
		}
	}
	if ( validTaps > 0u ) {
		const half4 pad = max( ( nMax - nMin ) * 0.25h, half4( 0.02h ) );
		hist = clamp( hist, nMin - pad, nMax + pad );
		outResolved.write( hist, gid );
	} else {
		// Full disocclusion: bilateral 3x3 spatial filter of current frame (alpha = 1.0),
		// never passing unclamped stale history!
		float4 spAcc = float4( 0.0f );
		float spW = 0.0f;
		for ( int32_t oy = -1; oy <= 1; ++oy ) {
			for ( int32_t ox = -1; ox <= 1; ++ox ) {
				const int2 nb = clamp( int2( block ) + int2( ox, oy ), int2( 0 ), int2( qDims ) - int2( 1 ) );
				const float nbDepth = quarterDepth.read( uint2( nb ) ).r;
				const bool nbSky = ( nbDepth <= 1e-6f );
				if ( nbSky != currIsSky )
					continue;
				float dw = 1.0f;
				if ( !currIsSky ) {
					const float relDiff = abs( nbDepth - currDepth ) / max( max( nbDepth, currDepth ), 1e-4f );
					if ( relDiff > relThresh * 1.5f )
						continue;
					const float r = relDiff / max( relThresh * 1.5f, 1e-4f );
					dw = exp( -2.5f * r * r );
				}
				const float gw = ( ox == 0 && oy == 0 ) ? 1.0f : ( ( ox == 0 || oy == 0 ) ? 0.5f : 0.25f );
				const float w = gw * dw;
				spAcc += float4( quarterCloud.read( uint2( nb ) ) ) * w;
				spW += w;
			}
		}
		if ( spW > 1e-4f ) {
			outResolved.write( half4( spAcc / spW ), gid );
		} else {
			const half4 exact = nubisEvaluateRay( gid, currDepth, params, tgPre, baseNoise128, detailNoise32,
												  weatherMap, sdfCloud );
			outResolved.write( exact, gid );
		}
	}
}

// ============================================================================
// High-Occupancy 4K Split Temporal Resolve (2x2 Pixels/Thread, 8x8 TG -> 16x16 px)
//   - Precomputes tgSkyMin[16]/tgSkyMax[16] ONCE per 4x4 block in SRAM (16x less work!)
//   - 1 combined currClipToPrevClip matrix incremental across 2x2 quad (2.25 FMAs/pixel!)
//   - Native half4 history/output + exact static 1-tap historyCloud.read(px) fast-path
//   - Guarded simd_any + simd_ballot/popcount edge compaction + atomic_fetch_max indirect args
//     (eliminates nubisFinalizeEdgeIndirect dispatch and barrier!)
// ============================================================================

kernel void nubisTemporalResolveFast(
	texture2d<float, access::sample> currDepthTex [[texture( 0 )]],
	texture2d<float, access::sample> prevDepthTex [[texture( 1 )]],
	texture2d<half, access::sample> quarterCloud [[texture( 2 )]],
	texture2d<float, access::sample> quarterDepth [[texture( 3 )]],
	texture2d<half, access::sample> historyCloud [[texture( 4 )]],
	texture2d<half, access::write> outResolved [[texture( 5 )]], constant NubisParams& params [[buffer( 0 )]],
	device uint32_t* outEdgePixels [[buffer( 1 )]], device NubisEdgeIndirectArgs& edgeArgs [[buffer( 2 )]],
	constant uint32_t& maxEdgePixels [[buffer( 3 )]], uint2 lid [[thread_position_in_threadgroup]],
	uint2 tgId [[threadgroup_position_in_grid]], uint simdLaneId [[thread_index_in_simdgroup]] ) {
	const uint2 fullDims = uint2( outResolved.get_width(), outResolved.get_height() );
	const uint2 qDims = uint2( quarterCloud.get_width(), quarterCloud.get_height() );

	// 8x8 threads cover 16x16 full-res pixels = 4x4 quarter-res blocks + 1-block cross halo (6x6 = 36).
	threadgroup half4 tgCloud[36];
	threadgroup float tgDepth[36];
	threadgroup half4 tgSkyMin[16];
	threadgroup half4 tgSkyMax[16];

	const int2 baseBlock = int2( tgId * 4u ) - int2( 1, 1 );
	const uint32_t flatLid = lid.y * 8u + lid.x;
	if ( flatLid < 36u ) {
		const int2 qCoord = clamp( baseBlock + int2( int32_t( flatLid % 6u ), int32_t( flatLid / 6u ) ),
								   int2( 0 ), int2( qDims ) - int2( 1 ) );
		tgCloud[flatLid] = quarterCloud.read( uint2( qCoord ) );
		tgDepth[flatLid] = quarterDepth.read( uint2( qCoord ) ).r;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Precompute padded 5-tap sky neighborhood clamp bounds ONCE per 4x4 block (only 16 threads run!).
	if ( flatLid < 16u ) {
		const uint32_t bx = flatLid & 3u;
		const uint32_t by = flatLid >> 2u;
		const uint32_t cSlot = ( by + 1u ) * 6u + ( bx + 1u );
		const uint32_t crossSlots[5] = { cSlot, cSlot - 1u, cSlot + 1u, cSlot - 6u, cSlot + 6u };
		half4 nMin = half4( 65000.0h );
		half4 nMax = half4( -65000.0h );
		uint32_t validTaps = 0u;
		for ( uint32_t k = 0u; k < 5u; ++k ) {
			const uint32_t sIdx = crossSlots[k];
			if ( tgDepth[sIdx] <= 1e-6f ) {
				const half4 tap = tgCloud[sIdx];
				nMin = min( nMin, tap );
				nMax = max( nMax, tap );
				++validTaps;
			}
		}
		if ( validTaps > 0u ) {
			const half4 pad = max( ( nMax - nMin ) * 0.25h, half4( 0.02h ) );
			tgSkyMin[flatLid] = nMin - pad;
			tgSkyMax[flatLid] = nMax + pad;
		} else {
			tgSkyMin[flatLid] = half4( 65000.0h );
			tgSkyMax[flatLid] = half4( -65000.0h );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Every 2x2 pixel quad belongs to a SINGLE 4x4 quarter-res block -> share SRAM loads in registers!
	const uint2 basePx = ( tgId * 8u + lid ) * 2u;
	const uint2 localBlock = lid >> 1u;
	const uint32_t blockIdx = localBlock.y * 4u + localBlock.x;
	const uint32_t centerSlot = ( localBlock.y + 1u ) * 6u + ( localBlock.x + 1u );

	const half4 skyMin = tgSkyMin[blockIdx];
	const half4 skyMax = tgSkyMax[blockIdx];
	const bool hasSkyClamp = ( skyMin.x <= skyMax.x );
	const half4 freshCloud = tgCloud[centerSlot];
	const float blockDepth = tgDepth[centerSlot];
	const bool blockIsSky = ( blockDepth <= 1e-6f );

	const uint32_t frameIdx = params.frameAndFlags.x;
	const bool forceFull = ( params.frameAndFlags.w & kNubisFlagForceFullEval ) != 0u;
	const bool enableTemporal = ( params.frameAndFlags.w & kNubisFlagTemporal ) != 0u;
	const bool bypassTemporal = forceFull || !enableTemporal;
	const uint2 activeSub = nubisBayerOffset( frameIdx );
	const half alphaH = half( clamp( params.renderConfig.w, 0.05f, 1.0f ) );
	const float relThresh = max( params.renderConfig.z, 0.02f );
	const float skyReprojDepth = params.precompParams.x;

	const float2 fullDimsF = float2( fullDims );
	const float2 invFull = 1.0f / fullDimsF;
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );

	// 2x2 Sky-Quad Ultra-Fast Path (STRICTLY static camera + sky block only; moving cameras always use
	// exact per-pixel projective reprojection below so roll/perspective turns never shear sky clouds!).
	const bool isStaticCam = ( params.frameAndFlags.w & kNubisFlagStaticCamera ) != 0u;
	const bool quadInBounds = ( basePx.x + 1u < fullDims.x ) && ( basePx.y + 1u < fullDims.y );
	if ( !bypassTemporal && frameIdx > 0u && quadInBounds && blockIsSky && isStaticCam ) {
		const float2 quadUv = float2( basePx + uint2( 1u ) ) * invFull;
		const float4 currD4 = currDepthTex.gather( clampLin, quadUv );
		if ( all( currD4 <= float4( 1e-6f ) ) ) {
			const float4 prevD4 = prevDepthTex.gather( clampLin, quadUv );
			if ( all( prevD4 <= float4( 1e-6f ) ) ) {
				const uint2 qSub = basePx & 3u;
				const bool hasFresh = ( ( activeSub.x & 2u ) == qSub.x ) && ( ( activeSub.y & 2u ) == qSub.y );
				const uint2 freshLocal = activeSub & 1u;
				for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
					for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
						const uint2 px = basePx + uint2( dx, dy );
						half4 hist = historyCloud.read( px );
						if ( hasFresh && dx == freshLocal.x && dy == freshLocal.y ) {
							outResolved.write( mix( hist, freshCloud, alphaH ), px );
						} else {
							if ( hasSkyClamp )
								hist = clamp( hist, skyMin, skyMax );
							outResolved.write( hist, px );
						}
					}
				}
				return;
			}
		}
	}

	const float2 baseUv = ( float2( basePx ) + 0.5f ) * invFull;
	const float2 baseNdc = float2( baseUv.x * 2.0f - 1.0f, 1.0f - baseUv.y * 2.0f );

	// Incremental combined reprojection across the 2x2 quad: exact per-pixel projective reprojection!
	const float4 c0 = params.currClipToPrevClip[0];
	const float4 c1 = params.currClipToPrevClip[1];
	const float4 c2 = params.currClipToPrevClip[2];
	const float4 c3 = params.currClipToPrevClip[3];
	const float4 stepX = c0 * ( 2.0f * invFull.x );
	const float4 stepY = c1 * ( -2.0f * invFull.y );
	const float4 baseClip00 = c0 * baseNdc.x + c1 * baseNdc.y + c3;

	const uint32_t crossSlots[5] = { centerSlot, centerSlot - 1u, centerSlot + 1u, centerSlot - 6u,
									 centerSlot + 6u };

	uint32_t localEdges[4];
	uint32_t localCount = 0u;

	for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
		const float4 rowClip = ( dy == 0u ) ? baseClip00 : ( baseClip00 + stepY );
		const float uvY = baseUv.y + float( dy ) * invFull.y;
		for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
			const uint2 px = basePx + uint2( dx, dy );
			if ( px.x >= fullDims.x || px.y >= fullDims.y )
				continue;

			if ( bypassTemporal ) {
				localEdges[localCount++] = ( px.x & 0xFFFFu ) | ( ( px.y & 0xFFFFu ) << 16u );
				continue;
			}

			const float currDepth = currDepthTex.read( px ).r;
			const bool currIsSky = ( currDepth <= 1e-6f );
			const bool isFreshPixel = all( ( px & 3u ) == activeSub );

			const float2 uv = float2( baseUv.x + float( dx ) * invFull.x, uvY );
			const float zReproj = currIsSky ? skyReprojDepth : currDepth;
			const float4 clipNoZ = ( dx == 0u ) ? rowClip : ( rowClip + stepX );
			const float4 prevClip = clipNoZ + c2 * zReproj;

			bool validHistory = ( frameIdx > 0u ) && ( prevClip.w > 1e-6f );
			float2 prevUv = float2( -1.0f );
			if ( validHistory ) {
				const float invW = 1.0f / prevClip.w;
				prevUv = float2( fma( prevClip.x * invW, 0.5f, 0.5f ), fma( prevClip.y * invW, -0.5f, 0.5f ) );
				if ( any( prevUv < float2( 0.0f ) ) || any( prevUv > float2( 1.0f ) ) )
					validHistory = false;
			}

			const float2 velocityPx = ( prevUv - uv ) * fullDimsF;
			const bool isStatic = validHistory && all( abs( velocityPx ) < float2( 1e-3f ) );

			half4 hist = half4( 0.0h, 0.0h, 0.0h, 1.0h );
			bool histValid = false;
			if ( validHistory ) {
				hist = nubisSampleHistoryBilateral( prevUv, px, isStatic, currDepth, currIsSky, relThresh,
													velocityPx, uv, fullDims, prevDepthTex, historyCloud,
													histValid );
			}
			const bool depthDiscontinuity = !histValid;

			bool blockDepthMismatch = ( currIsSky != blockIsSky );
			if ( !blockDepthMismatch && !currIsSky ) {
				const float relBlockDiff =
					abs( currDepth - blockDepth ) / max( max( currDepth, blockDepth ), 1e-4f );
				blockDepthMismatch = ( relBlockDiff > relThresh );
			}

			if ( isFreshPixel ) {
				if ( validHistory && !depthDiscontinuity ) {
					outResolved.write( mix( hist, freshCloud, alphaH ), px );
				} else {
					outResolved.write( freshCloud, px );
				}
			} else if ( !validHistory || depthDiscontinuity || blockDepthMismatch ) {
				localEdges[localCount++] = ( px.x & 0xFFFFu ) | ( ( px.y & 0xFFFFu ) << 16u );
			} else {
				bool clamped = false;
				if ( currIsSky ) {
					// O(1) clamp from precomputed SRAM block bounds (0 loop iterations!).
					if ( hasSkyClamp ) {
						hist = clamp( hist, skyMin, skyMax );
						clamped = true;
					}
				} else {
					half4 nMin = half4( 65000.0h );
					half4 nMax = half4( -65000.0h );
					uint32_t validTaps = 0u;
					for ( uint32_t k = 0u; k < 5u; ++k ) {
						const uint32_t sIdx = crossSlots[k];
						const float nbDepth = tgDepth[sIdx];
						if ( nbDepth > 1e-6f && abs( nbDepth - currDepth ) <=
													relThresh * max( max( nbDepth, currDepth ), 1e-4f ) ) {
							const half4 tap = tgCloud[sIdx];
							nMin = min( nMin, tap );
							nMax = max( nMax, tap );
							++validTaps;
						}
					}
					if ( validTaps > 0u ) {
						const half4 pad = max( ( nMax - nMin ) * 0.25h, half4( 0.02h ) );
						hist = clamp( hist, nMin - pad, nMax + pad );
						clamped = true;
					}
				}
				if ( clamped ) {
					outResolved.write( hist, px );
				} else {
					// Full disocclusion: bilateral 3x3 spatial filter from current-frame SRAM halo (alpha = 1.0),
					// or exact edge evaluation if no depth-compatible neighbor exists (never stale unclamped history!).
					float4 spAcc = float4( 0.0f );
					float spW = 0.0f;
					for ( int32_t oy = -1; oy <= 1; ++oy ) {
						for ( int32_t ox = -1; ox <= 1; ++ox ) {
							const uint32_t sIdx = uint32_t( int32_t( centerSlot ) + oy * 6 + ox );
							const float nbDepth = tgDepth[sIdx];
							const bool nbSky = ( nbDepth <= 1e-6f );
							if ( nbSky != currIsSky )
								continue;
							float dw = 1.0f;
							if ( !currIsSky ) {
								const float relDiff =
									abs( nbDepth - currDepth ) / max( max( nbDepth, currDepth ), 1e-4f );
								if ( relDiff > relThresh * 1.5f )
									continue;
								const float r = relDiff / max( relThresh * 1.5f, 1e-4f );
								dw = exp( -2.5f * r * r );
							}
							const float gw =
								( ox == 0 && oy == 0 ) ? 1.0f : ( ( ox == 0 || oy == 0 ) ? 0.5f : 0.25f );
							const float w = gw * dw;
							spAcc += float4( tgCloud[sIdx] ) * w;
							spW += w;
						}
					}
					if ( spW > 1e-4f ) {
						outResolved.write( half4( spAcc / spW ), px );
					} else {
						localEdges[localCount++] = ( px.x & 0xFFFFu ) | ( ( px.y & 0xFFFFu ) << 16u );
					}
				}
			}
		}
	}

	// Guarded SIMD edge compaction: 99%+ of steady-state SIMD-groups skip atomics & prefix sums completely!
	if ( simd_any( localCount != 0u ) ) {
		const uint32_t maxLaneCnt = simd_max( localCount );
		uint32_t laneOff;
		uint32_t groupTotal;
		if ( maxLaneCnt <= 1u ) {
			const simd_vote::vote_t mask = static_cast<simd_vote::vote_t>( simd_ballot( localCount != 0u ) );
			const simd_vote::vote_t lowerMask =
				( simd_vote::vote_t( 1u ) << simd_vote::vote_t( simdLaneId ) ) - simd_vote::vote_t( 1u );
			laneOff = uint32_t( popcount( mask & lowerMask ) );
			groupTotal = uint32_t( popcount( mask ) );
		} else {
			laneOff = simd_prefix_exclusive_sum( localCount );
			groupTotal = simd_sum( localCount );
		}
		uint32_t groupBase = 0u;
		if ( simd_is_first() && groupTotal > 0u ) {
			groupBase = atomic_fetch_add_explicit( &edgeArgs.pixelCount, groupTotal, memory_order_relaxed );
			const uint32_t clampedEnd = min( groupBase + groupTotal, maxEdgePixels );
			const uint32_t neededTgs = ( clampedEnd + 63u ) >> 6u;
			atomic_fetch_max_explicit( &edgeArgs.threadgroupsX, neededTgs, memory_order_relaxed );
		}
		groupBase = simd_broadcast_first( groupBase );
		for ( uint32_t i = 0u; i < localCount; ++i ) {
			const uint32_t slot = groupBase + laneOff + i;
			if ( slot < maxEdgePixels ) {
				outEdgePixels[slot] = localEdges[i];
			}
		}
	}
}

kernel void nubisEvalDiscontinuityEdges( texture2d<float, access::sample> currDepthTex [[texture( 0 )]],
										 texture3d<half, access::sample> baseNoise128 [[texture( 1 )]],
										 texture3d<half, access::sample> detailNoise32 [[texture( 2 )]],
										 texture2d<half, access::sample> weatherMap [[texture( 3 )]],
										 texture3d<half, access::sample> sdfCloud [[texture( 4 )]],
										 texture2d<half, access::write> outResolved [[texture( 5 )]],
										 constant NubisParams& params [[buffer( 0 )]],
										 const device uint32_t* edgePixels [[buffer( 1 )]],
										 const device uint32_t* edgeArgsRaw [[buffer( 2 )]],
										 constant uint32_t& maxEdgePixels [[buffer( 3 )]],
										 uint tid [[thread_position_in_grid]],
										 uint lid [[thread_index_in_threadgroup]] ) {
	threadgroup NubisConePrecomp tgPre;
	if ( lid == 0u ) {
		nubisBuildConePrecomp( params, tgPre );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t count = min( edgeArgsRaw[3], maxEdgePixels );
	if ( tid >= count )
		return;
	const uint32_t packed = edgePixels[tid];
	const uint2 px = uint2( packed & 0xFFFFu, packed >> 16u );
	const float currDepth = currDepthTex.read( px ).r;
	const half4 exact =
		nubisEvaluateRay( px, currDepth, params, tgPre, baseNoise128, detailNoise32, weatherMap, sdfCloud );
	outResolved.write( exact, px );
}
