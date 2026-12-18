#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_WORLD_VOXEL_IRRADIANCE_H
#include "VoxelIrradiance.h"
#endif

namespace engine {
namespace world {
namespace gi {

// Precomputed 64-direction Fibonacci sphere LUT (Z-up: [0..31] upper hemisphere, [32..63] lower).
// Eliminates 1M+ cos/sin/sqrt trig evaluations across relighting and multi-scattering LUT kernels!
constant half3 kFibDirs[64] = {
	half3( +0.176085h, +0.000000h, +0.984375h ), half3( -0.223111h, +0.204388h, +0.953125h ),
	half3( +0.033876h, -0.386004h, +0.921875h ), half3( +0.276681h, +0.360881h, +0.890625h ),
	half3( -0.503529h, -0.089067h, +0.859375h ), half3( +0.472962h, -0.300859h, +0.828125h ),
	half3( -0.156838h, +0.583431h, +0.796875h ), half3( -0.296496h, -0.570884h, +0.765625h ),
	half3( +0.637559h, +0.232835h, +0.734375h ), half3( -0.657271h, +0.271312h, +0.703125h ),
	half3( +0.313928h, -0.670845h, +0.671875h ), half3( +0.229806h, +0.732659h, +0.640625h ),
	half3( -0.686011h, -0.397557h, +0.609375h ), half3( +0.796917h, -0.175200h, +0.578125h ),
	half3( -0.481507h, +0.684894h, +0.546875h ), half3( -0.110110h, -0.849710h, +0.515625h ),
	half3( +0.668961h, +0.563801h, +0.484375h ), half3( -0.890686h, +0.036833h, +0.453125h ),
	half3( +0.642663h, -0.639536h, +0.421875h ), half3( -0.042522h, +0.919567h, +0.390625h ),
	half3( -0.597905h, -0.716491h, +0.359375h ), half3( +0.936198h, +0.125964h, +0.328125h ),
	half3( -0.783851h, +0.545383h, +0.296875h ), half3( +0.211597h, -0.940569h, +0.265625h ),
	half3( +0.483333h, +0.843480h, +0.234375h ), half3( -0.932832h, -0.297599h, +0.203125h ),
	half3( +0.894282h, -0.413181h, +0.171875h ), half3( -0.382225h, +0.913307h, +0.140625h ),
	half3( -0.336422h, -0.935338h, +0.109375h ), half3( +0.882484h, +0.463809h, +0.078125h ),
	half3( -0.965907h, +0.254610h, +0.046875h ), half3( +0.540772h, -0.841024h, +0.015625h ),
	half3( +0.169355h, +0.985431h, -0.015625h ), half3( -0.789754h, -0.611630h, -0.046875h ),
	half3( +0.993540h, -0.082313h, -0.078125h ), half3( -0.675005h, +0.729661h, -0.109375h ),
	half3( +0.004830h, -0.990051h, -0.140625h ), half3( +0.661887h, +0.729633h, -0.171875h ),
	half3( -0.974974h, -0.090360h, -0.203125h ), half3( +0.774372h, -0.587721h, -0.234375h ),
	half3( -0.172554h, +0.948509h, -0.265625h ), half3( -0.508594h, -0.808206h, -0.296875h ),
	half3( +0.911040h, +0.249678h, -0.328125h ), half3( -0.830249h, +0.426070h, -0.359375h ),
	half3( +0.319999h, -0.863141h, -0.390625h ), half3( +0.341847h, +0.839739h, -0.421875h ),
	half3( -0.805561h, -0.381771h, -0.453125h ), half3( +0.836028h, -0.257756h, -0.484375h ),
	half3( -0.433224h, +0.739221h, -0.515625h ), half3( -0.175775h, -0.818554h, -0.546875h ),
	half3( +0.665199h, +0.472526h, -0.578125h ), half3( -0.786795h, +0.098057h, -0.609375h ),
	half3( +0.497699h, -0.584718h, -0.640625h ), half3( +0.026992h, +0.740173h, -0.671875h ),
	half3( -0.499107h, -0.506465h, -0.703125h ), half3( +0.677858h, +0.034659h, -0.734375h ),
	half3( -0.495910h, +0.409746h, -0.765625h ), half3( +0.083481h, -0.598349h, -0.796875h ),
	half3( +0.317896h, +0.461683h, -0.828125h ), half3( -0.498324h, -0.114663h, -0.859375h ),
	half3( +0.395651h, -0.224160h, -0.890625h ), half3( -0.119570h, +0.368578h, -0.921875h ),
	half3( -0.125566h, -0.275292h, -0.953125h ), half3( +0.162100h, +0.068771h, -0.984375h ) };

// Deterministic per-voxel Cranley-Patterson azimuthal rotation angle in [0, 2*pi).
// Preserves Z-up hemisphere stratification of kFibDirs while decorrelating directional aliasing.
inline float voxelCranleyPattersonPhi( uint3 coord ) {
	uint32_t h = coord.x * 374761393u + coord.y * 668265263u + coord.z * 2147483647u;
	h = ( h ^ ( h >> 13u ) ) * 1274126177u;
	h ^= ( h >> 16u );
	return float( h & 0x00FFFFFFu ) * ( kVoxTwoPi / 16777216.0f );
}

// ============================================================================
// Hillaire 2020 Physical Rayleigh / Mie / Ozone Atmospheric Scattering Helpers
// (Z-up planetary frame, internal units in kilometres)
// ============================================================================

struct AtmoPrecomp {
	float rBot;
	float rTop;
	float rBot2;
	float rTop2;
	float rBotShadow2;
	float H;
	float invH;
	float invAtmoSpan;
	float invRayleighH;
	float invMieH;
	float ozonePeak;
	float invOzoneHalfW;
	float mieTurbidity;
	float3 rayleighScatter;
	float mieScatter;
	float mieExt;
	float3 ozoneAbsorb;
};

inline AtmoPrecomp makeAtmoPrecomp( constant AtmosphereLutParams& params ) {
	AtmoPrecomp a;
	a.rBot = params.planetRadiiKm.x;
	a.rTop = params.planetRadiiKm.y;
	a.rBot2 = a.rBot * a.rBot;
	a.rTop2 = a.rTop * a.rTop;
	const float rShad = a.rBot - 0.05f;
	a.rBotShadow2 = rShad * rShad;
	a.H = sqrt( max( a.rTop2 - a.rBot2, 1.0f ) );
	a.invH = 1.0f / max( a.H, 1e-4f );
	a.invAtmoSpan = 1.0f / max( a.rTop - a.rBot, 1.0f );
	a.invRayleighH = 1.0f / max( params.planetRadiiKm.z, 0.1f );
	a.invMieH = 1.0f / max( params.planetRadiiKm.w, 0.1f );
	a.ozonePeak = params.rayleighScatterKm.w;
	a.invOzoneHalfW = 1.0f / max( params.mieScatterExtG.w, 1.0f );
	a.mieTurbidity = max( params.ozoneAbsorbWeather.w, 0.25f );
	a.rayleighScatter = params.rayleighScatterKm.rgb;
	a.mieScatter = params.mieScatterExtG.x;
	a.mieExt = params.mieScatterExtG.y;
	a.ozoneAbsorb = params.ozoneAbsorbWeather.rgb;
	return a;
}

inline float2 atmoIntersectSphere( float3 origin, float3 dir, float radius ) {
	float b = dot( origin, dir );
	float c = dot( origin, origin ) - radius * radius;
	float disc = b * b - c;
	if ( disc < 0.0f )
		return float2( -1.0f, -1.0f );
	float s = sqrt( disc );
	return float2( -b - s, -b + s );
}

inline float atmoRayleighPhase( float cosTheta ) {
	return ( 3.0f / ( 16.0f * kVoxPi ) ) * ( 1.0f + cosTheta * cosTheta );
}

inline float atmoMiePhase( float cosTheta, float g ) {
	float g2 = g * g;
	float denom = max( 1.0f + g2 - 2.0f * g * cosTheta, 1e-4f );
	return ( 3.0f / ( 8.0f * kVoxPi ) ) * ( ( 1.0f - g2 ) * ( 1.0f + cosTheta * cosTheta ) ) *
		   ( rsqrt( denom ) / ( ( 2.0f + g2 ) * denom ) );
}

struct AtmoMediumSample {
	float3 scatterRayleigh;
	float3 scatterMie;
	float3 extinction;
};

inline AtmoMediumSample atmoSampleMediumFast( float altKm, thread const AtmoPrecomp& a ) {
	const float h = max( altKm, 0.0f );
	const float dRayleigh = fast::exp( -h * a.invRayleighH );
	const float dMie = fast::exp( -h * a.invMieH ) * a.mieTurbidity;
	const float dOzone = max( 0.0f, 1.0f - abs( h - a.ozonePeak ) * a.invOzoneHalfW );

	AtmoMediumSample m;
	m.scatterRayleigh = a.rayleighScatter * dRayleigh;
	m.scatterMie = float3( a.mieScatter * dMie );
	m.extinction = m.scatterRayleigh + float3( a.mieExt * dMie ) + a.ozoneAbsorb * dOzone;
	return m;
}

// Hillaire 2020 / Bruneton 2017 horizon-concentrated Transmittance LUT UV mapping (hoisted precomp).
inline float2 atmoTransmittanceUvFast( float rKm, float r2, float cosZenith, thread const AtmoPrecomp& a ) {
	const float rho = sqrt( max( r2 - a.rBot2, 0.0f ) );
	const float disc = r2 * ( cosZenith * cosZenith - 1.0f ) + a.rTop2;
	const float d = max( 0.0f, -rKm * cosZenith + sqrt( max( disc, 0.0f ) ) );
	const float dMin = a.rTop - rKm;
	const float dMax = rho + a.H;
	const float xMu = ( d - dMin ) / max( dMax - dMin, 1e-4f );
	const float xR = rho * a.invH;
	return saturate( float2( xMu, xR ) );
}

inline float3 atmoSampleTransmittanceFast( float rKm, float r2, float cosZenith, thread const AtmoPrecomp& a,
										   texture2d<float, access::sample> transmittanceLut ) {
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
	return transmittanceLut.sample( clampLin, atmoTransmittanceUvFast( rKm, r2, cosZenith, a ), level( 0.0f ) )
		.rgb;
}

inline float3 atmoSampleMultiScatterFast( float rKm, float sunCosZenith, thread const AtmoPrecomp& a,
										  texture2d<float, access::sample> multiScatterLut ) {
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv =
		float2( saturate( sunCosZenith * 0.5f + 0.5f ), saturate( ( rKm - a.rBot ) * a.invAtmoSpan ) );
	return multiScatterLut.sample( clampLin, uv, level( 0.0f ) ).rgb;
}

// Zero-length-safe vector normalization preventing NaN propagation on degenerate queries.
inline float3 voxelSafeNormalize3( float3 v, float3 fallback = float3( 0.0f, 0.0f, 1.0f ) ) {
	const float d2 = dot( v, v );
	return ( d2 > 1e-12f ) ? ( v * rsqrt( d2 ) ) : fallback;
}

// Non-linear horizon-concentrated SkyView LUT sampling (world Z-up unit direction).
inline float3 sampleSkyViewLUT( float3 dirZUp, texture2d<half, access::sample> skyViewLut ) {
	constexpr sampler skySamp( coord::normalized, s_address::repeat, t_address::clamp_to_edge, filter::linear );
	const float3 d = voxelSafeNormalize3( dirZUp );
	const float phi = atan2( d.y, d.x );
	const float u = phi * ( 1.0f / kVoxTwoPi ) + 0.5f;
	const float elev = asin( clamp( d.z, -1.0f, 1.0f ) );
	const float normE = abs( elev ) * ( 2.0f / kVoxPi );
	const float v = ( elev >= 0.0f ) ? ( 0.5f + 0.5f * sqrt( normE ) ) : ( 0.5f - 0.5f * sqrt( normE ) );
	return float3( skyViewLut.sample( skySamp, float2( u, clamp( v, 0.001f, 0.999f ) ), level( 0.0f ) ).rgb );
}

// Integrates single + multi-scattered atmospheric radiance along a ray segment [0, distKm].
inline float4 atmoIntegrateSegment( float3 originPlanetKm, float3 rayDir, float distKm, uint32_t steps,
									constant AtmosphereLutParams& params, thread const AtmoPrecomp& a,
									texture2d<float, access::sample> transmittanceLut,
									texture2d<float, access::sample> multiScatterLut ) {
	const float3 sunDir = normalize( params.sunDirIntensity.xyz );
	const float cosTheta = dot( rayDir, sunDir );
	const float phaseR = atmoRayleighPhase( cosTheta );
	const float phaseM = atmoMiePhase( cosTheta, params.mieScatterExtG.z );
	const float3 sunIlluminance = params.sunColor.rgb * params.sunDirIntensity.w;
	const float msScale = params.groundAlbedoMulti.w;

	const float origLen2 = dot( originPlanetKm, originPlanetKm );
	const float origDotDir = dot( originPlanetKm, rayDir );
	const float origDotSun = dot( originPlanetKm, sunDir );

	float3 accumL = float3( 0.0f );
	float3 throughput = float3( 1.0f );
	const float stepKm = distKm / float( max( steps, 1u ) );

	for ( uint32_t i = 0u; i < steps; ++i ) {
		const float t = ( float( i ) + 0.5f ) * stepKm;
		const float r2 = max( origLen2 + t * ( 2.0f * origDotDir + t ), 1.0f );
		const float invR = rsqrt( r2 );
		const float r = r2 * invR;
		const float altKm = r - a.rBot;

		const AtmoMediumSample med = atmoSampleMediumFast( altKm, a );
		const float3 stepTrans = fast::exp( -med.extinction * stepKm );

		const float pDotSun = origDotSun + t * cosTheta;
		const float sunCos = pDotSun * invR;
		// Analytic sqrt-free planetary shadow test: groundShadow.x > 0 iff pDotSun < 0 && disc >= 0 && c > 0.
		const float cShad = r2 - a.rBotShadow2;
		const bool shadowed = ( pDotSun < 0.0f ) && ( cShad > 0.0f ) && ( pDotSun * pDotSun >= cShad );

		const float3 transSun =
			shadowed ? float3( 0.0f ) : atmoSampleTransmittanceFast( r, r2, sunCos, a, transmittanceLut );
		const float3 psiMs = atmoSampleMultiScatterFast( r, sunCos, a, multiScatterLut ) * msScale;

		const float3 singleScatter = transSun * ( med.scatterRayleigh * phaseR + med.scatterMie * phaseM );
		const float3 multiScatter = psiMs * ( med.scatterRayleigh + med.scatterMie );
		const float3 inScatter = sunIlluminance * ( singleScatter + multiScatter );

		// Energy-conserving analytical step integral (Hillaire 2020 eq. 10).
		const float3 safeExt = max( med.extinction, float3( 1e-6f ) );
		const float3 intStep = ( inScatter - inScatter * stepTrans ) / safeExt;
		accumL += throughput * intStep;
		throughput *= stepTrans;
	}
	const float meanT = dot( throughput, float3( 0.3333333f ) );
	return float4( accumL, saturate( meanT ) );
}

// ============================================================================
// Cascaded Multi-Ring Sparse 3D Voxel Cache DDA & Shadow Raytracing
// ============================================================================

inline float2 voxelIntersectBoxInv( float3 origin, float3 invD, float3 bMin, float3 bMax ) {
	const float3 t0 = ( bMin - origin ) * invD;
	const float3 t1 = ( bMax - origin ) * invD;
	const float3 tMin = min( t0, t1 );
	const float3 tMax = max( t0, t1 );
	return float2( max( max( tMin.x, tMin.y ), tMin.z ), min( min( tMax.x, tMax.y ), tMax.z ) );
}

inline uint32_t voxelBrickLookup( uint3 brickCoord, constant VoxelCascadeDesc& cascade,
								  const device uint32_t* brickTable ) {
	const uint3 bDims = cascade.brickDimsOffset.xyz;
	if ( any( brickCoord >= bDims ) )
		return kVoxelEmptyBrick;
	const uint32_t idx =
		cascade.brickDimsOffset.w + brickCoord.x + bDims.x * ( brickCoord.y + bDims.y * brickCoord.z );
	return brickTable[idx];
}

// Threadgroup SRAM cache capacities for zero-global-read brick/sub-block traversal (1.2 KiB total!).
constant uint32_t kTgBrickTableCap = 128u;
constant uint32_t kTgOccMaskCap = 64u;

inline uint32_t voxelLookupBrickCached( uint32_t flatIdx, const device uint32_t* brickTable,
										const threadgroup uint32_t* tgBrickTable ) {
	return ( flatIdx < kTgBrickTableCap ) ? tgBrickTable[flatIdx] : brickTable[flatIdx];
}

inline uint2 voxelLookupOccCached( uint32_t poolBrickIdx, const device VoxelBrickSummary* brickSummaries,
								   const threadgroup uint2* tgOccMasks ) {
	if ( poolBrickIdx < kTgOccMaskCap )
		return tgOccMasks[poolBrickIdx];
	const VoxelBrickSummary s = brickSummaries[poolBrickIdx];
	return uint2( s.occMaskLo, s.occMaskHi );
}

// Compact primary hit record (minimizes live VGPRs across DDA to prevent register spilling).
struct VoxelCompactHit {
	uint32_t cellIdx;
	float distCm;
};

// Deterministically steps a DDA voxel coordinate across an empty brick or 2x2x2 sub-block
// along the winning exit axis so grazing negative near-axis rays can never stall on a boundary.
inline bool voxelAdvanceAcrossRegion( int3 regionMin, int3 regionMax, uint3 vDims, float3 origV, float3 dir,
									  float3 invDir, bool3 activeAxis, int3 posStepMask, float tEnd,
									  thread float& t, thread int3& vc, thread float3& tMax ) {
	const float3 nextEdge = float3( select( regionMin, regionMax + int3( 1 ), posStepMask != int3( 0 ) ) );
	const float3 tExit3 = select( float3( 1e30f ), ( nextEdge - origV ) * invDir, activeAxis );
	const bool exitX = ( tExit3.x <= tExit3.y ) && ( tExit3.x <= tExit3.z );
	const bool exitY = !exitX && ( tExit3.y <= tExit3.z );
	const float tExit = exitX ? tExit3.x : ( exitY ? tExit3.y : tExit3.z );
	if ( tExit >= tEnd ) {
		return false;
	}
	t = max( tExit, t );
	const float3 exitPos = fma( dir, float3( t ), origV );
	int3 nextVc = clamp( int3( floor( exitPos ) ), regionMin, regionMax );
	if ( exitX ) {
		nextVc.x = ( posStepMask.x != 0 ) ? ( regionMax.x + 1 ) : ( regionMin.x - 1 );
	} else if ( exitY ) {
		nextVc.y = ( posStepMask.y != 0 ) ? ( regionMax.y + 1 ) : ( regionMin.y - 1 );
	} else {
		nextVc.z = ( posStepMask.z != 0 ) ? ( regionMax.z + 1 ) : ( regionMin.z - 1 );
	}
	vc = nextVc;
	if ( any( vc < int3( 0 ) ) || any( vc >= int3( vDims ) ) ) {
		return false;
	}
	tMax = select( float3( 1e30f ), max( ( float3( vc + posStepMask ) - origV ) * invDir, float3( t ) ),
				   activeAxis );
	return true;
}

// Register-lean voxel-space DDA:
// - All traversal runs in unit-voxel coordinates (zero *voxSize / *invVox inside loop!)
// - Analytical 8x8x8 empty-brick skip + 1-bit 2x2x2 occMask guard before global voxelPool reads
// - Eliminates 3-way sub-block tMax recomputation divergence & VGPR spilling!
inline VoxelCompactHit voxelTraceSingleCascadeFast(
	float3 originCm, float3 dir, float3 invDir, bool3 activeAxis, int3 step, int3 posStepMask, float tMinCm,
	float tMaxCm, constant VoxelCascadeDesc& cascade, const device uint32_t* brickTable,
	const device VoxelCell* voxelPool, const device VoxelBrickSummary* brickSummaries,
	const threadgroup uint32_t* tgBrickTable, const threadgroup uint2* tgOccMasks, thread float& outExitT ) {
	VoxelCompactHit outHit{ 0xFFFFFFFFu, tMaxCm };

	const uint3 bDims = cascade.brickDimsOffset.xyz;
	const float voxSize = cascade.originVoxelSizeCm.w;
	if ( any( bDims == uint3( 0u ) ) || voxSize <= 0.0f || cascade.poolMeta.y == 0u ) {
		outExitT = tMinCm;
		return outHit;
	}

	const uint3 vDims = bDims << 3u;
	const float invVox = 1.0f / voxSize;
	const float3 origV = ( originCm - cascade.originVoxelSizeCm.xyz ) * invVox;
	const float tMinV = tMinCm * invVox;
	const float tMaxV = tMaxCm * invVox;

	const float2 boxHit = voxelIntersectBoxInv( origV, invDir, float3( 0.0f ), float3( vDims ) );
	const float tStart = max( boxHit.x, tMinV );
	const float tEnd = min( boxHit.y, tMaxV );
	outExitT = max( tEnd * voxSize, tMinCm );
	if ( tStart >= tEnd )
		return outHit;

	const float3 tDelta = abs( invDir );
	float t = tStart + 0.01f;
	if ( t >= tEnd )
		return outHit;
	const float3 startV = fma( dir, float3( t ), origV );
	int3 vc = clamp( int3( floor( startV ) ), int3( 0 ), int3( vDims ) - int3( 1 ) );
	float3 tMax =
		select( float3( 1e30f ), fma( float3( vc + posStepMask ) - startV, invDir, float3( t ) ), activeAxis );

	uint3 prevBc = uint3( 0xFFFFFFFFu );
	uint32_t cachedBrickId = kVoxelEmptyBrick;
	uint2 cachedMask = uint2( 0u );

	const uint32_t tableOff = cascade.brickDimsOffset.w;
	const uint32_t poolBase = cascade.poolMeta.x;
	const uint32_t bDimsX = bDims.x;
	const uint32_t bDimsY = bDims.y;

	for ( uint32_t iter = 0u; iter < 128u && t < tEnd; ++iter ) {
		const uint3 uvc = uint3( vc );
		const uint3 bc = uvc >> 3u;
		if ( any( bc != prevBc ) ) {
			prevBc = bc;
			cachedBrickId = voxelLookupBrickCached( tableOff + bc.x + bDimsX * ( bc.y + bDimsY * bc.z ),
													brickTable, tgBrickTable );
			if ( cachedBrickId != kVoxelEmptyBrick ) {
				cachedMask = voxelLookupOccCached( poolBase + cachedBrickId, brickSummaries, tgOccMasks );
				if ( ( cachedMask.x | cachedMask.y ) == 0u )
					cachedBrickId = kVoxelEmptyBrick;
			}
		}

		if ( cachedBrickId == kVoxelEmptyBrick ) {
			const int3 brickMin = int3( bc << 3u );
			if ( !voxelAdvanceAcrossRegion( brickMin, brickMin + int3( 7 ), vDims, origV, dir, invDir,
											activeAxis, posStepMask, tEnd, t, vc, tMax ) )
				break;
			continue;
		}

		const uint3 lc = uvc & 7u;
		const uint32_t subBit = ( lc.x >> 1u ) | ( ( lc.y >> 1u ) << 2u ) | ( ( lc.z >> 1u ) << 4u );
		const uint32_t maskWord = ( subBit < 32u ) ? cachedMask.x : cachedMask.y;
		if ( ( ( maskWord >> ( subBit & 31u ) ) & 1u ) == 0u ) {
			const int3 subMin = int3( ( uvc >> 1u ) << 1u );
			if ( !voxelAdvanceAcrossRegion( subMin, subMin + int3( 1 ), vDims, origV, dir, invDir, activeAxis,
											posStepMask, tEnd, t, vc, tMax ) )
				break;
			continue;
		}
		const uint32_t cellIdx =
			( poolBase + cachedBrickId ) * kVoxelBrickVolume + lc.x + ( lc.y << 3u ) + ( lc.z << 6u );
		if ( ( voxelPool[cellIdx].albedoOpacity >> 24u ) > 30u ) {
			outHit.cellIdx = cellIdx;
			outHit.distCm = t * voxSize;
			return outHit;
		}

		if ( tMax.x <= tMax.y && tMax.x <= tMax.z ) {
			t = tMax.x;
			tMax.x += tDelta.x;
			vc.x += step.x;
			if ( vc.x < 0 || vc.x >= int( vDims.x ) )
				break;
		} else if ( tMax.y <= tMax.z ) {
			t = tMax.y;
			tMax.y += tDelta.y;
			vc.y += step.y;
			if ( vc.y < 0 || vc.y >= int( vDims.y ) )
				break;
		} else {
			t = tMax.z;
			tMax.z += tDelta.z;
			vc.z += step.z;
			if ( vc.z < 0 || vc.z >= int( vDims.z ) )
				break;
		}
	}
	return outHit;
}

// Register-lean voxel-space cascaded shadow tracer with continuous foliage transmission.
inline half3 voxelTraceShadowFast( float3 originCm, float3 sunDir, float3 sunInvDir, bool3 sunActiveAxis,
								   int3 sunStep, int3 sunPosStepMask, float maxDistCm,
								   constant VoxelCascadeDesc* cascades, const device uint32_t* brickTable,
								   const device VoxelCell* voxelPool,
								   const device VoxelBrickSummary* brickSummaries,
								   const threadgroup uint32_t* tgBrickTable,
								   const threadgroup uint2* tgOccMasks ) {
	half3 transmittance = half3( 1.0h );
	const float advanceCm = max( cascades[0].originVoxelSizeCm.w * 1.25f, 30.0f );
	float tCursorCm = 0.0f;
	uint32_t foliageHits = 0u;

	for ( uint32_t c = 0u; c < kVoxelCascades && tCursorCm < maxDistCm; ++c ) {
		constant VoxelCascadeDesc& cascade = cascades[c];
		const uint3 bDims = cascade.brickDimsOffset.xyz;
		const float voxSize = cascade.originVoxelSizeCm.w;
		if ( any( bDims == uint3( 0u ) ) || voxSize <= 0.0f || cascade.poolMeta.y == 0u )
			continue;

		const uint3 vDims = bDims << 3u;
		const float invVox = 1.0f / voxSize;
		const float3 origV = ( originCm - cascade.originVoxelSizeCm.xyz ) * invVox;
		const float2 boxHit = voxelIntersectBoxInv( origV, sunInvDir, float3( 0.0f ), float3( vDims ) );
		const float tStart = max( boxHit.x, tCursorCm * invVox );
		const float tEnd = min( boxHit.y, maxDistCm * invVox );
		tCursorCm = max( tCursorCm, tEnd * voxSize );
		if ( tStart >= tEnd )
			continue;

		const float3 tDelta = abs( sunInvDir );
		const float advanceV = advanceCm * invVox;
		float t = tStart + 0.01f;
		if ( t >= tEnd )
			continue;
		const float3 startV = fma( sunDir, float3( t ), origV );
		int3 vc = clamp( int3( floor( startV ) ), int3( 0 ), int3( vDims ) - int3( 1 ) );
		float3 tMax =
			select( float3( 1e30f ), fma( float3( vc + sunPosStepMask ) - startV, sunInvDir, float3( t ) ),
					sunActiveAxis );

		uint3 prevBc = uint3( 0xFFFFFFFFu );
		uint32_t cachedBrickId = kVoxelEmptyBrick;
		uint2 cachedMask = uint2( 0u );
		const uint32_t tableOff = cascade.brickDimsOffset.w;
		const uint32_t poolBase = cascade.poolMeta.x;
		const uint32_t bDimsX = bDims.x;
		const uint32_t bDimsY = bDims.y;

		for ( uint32_t iter = 0u; iter < 128u && t < tEnd; ++iter ) {
			const uint3 uvc = uint3( vc );
			const uint3 bc = uvc >> 3u;
			if ( any( bc != prevBc ) ) {
				prevBc = bc;
				cachedBrickId = voxelLookupBrickCached( tableOff + bc.x + bDimsX * ( bc.y + bDimsY * bc.z ),
														brickTable, tgBrickTable );
				if ( cachedBrickId != kVoxelEmptyBrick ) {
					cachedMask = voxelLookupOccCached( poolBase + cachedBrickId, brickSummaries, tgOccMasks );
					if ( ( cachedMask.x | cachedMask.y ) == 0u )
						cachedBrickId = kVoxelEmptyBrick;
				}
			}

			if ( cachedBrickId == kVoxelEmptyBrick ) {
				const int3 brickMin = int3( bc << 3u );
				if ( !voxelAdvanceAcrossRegion( brickMin, brickMin + int3( 7 ), vDims, origV, sunDir, sunInvDir,
												sunActiveAxis, sunPosStepMask, tEnd, t, vc, tMax ) )
					break;
				continue;
			}

			const uint3 lc = uvc & 7u;
			const uint32_t subBit = ( lc.x >> 1u ) | ( ( lc.y >> 1u ) << 2u ) | ( ( lc.z >> 1u ) << 4u );
			const uint32_t maskWord = ( subBit < 32u ) ? cachedMask.x : cachedMask.y;
			if ( ( ( maskWord >> ( subBit & 31u ) ) & 1u ) == 0u ) {
				const int3 subMin = int3( ( uvc >> 1u ) << 1u );
				if ( !voxelAdvanceAcrossRegion( subMin, subMin + int3( 1 ), vDims, origV, sunDir, sunInvDir,
												sunActiveAxis, sunPosStepMask, tEnd, t, vc, tMax ) )
					break;
				continue;
			}
			const uint32_t cellIdx =
				( poolBase + cachedBrickId ) * kVoxelBrickVolume + lc.x + ( lc.y << 3u ) + ( lc.z << 6u );
			const uint32_t packedAO = voxelPool[cellIdx].albedoOpacity;
			const uint32_t opByte = packedAO >> 24u;
			if ( opByte > 30u ) {
				const VoxelCell cell = voxelPool[cellIdx];
				const uint32_t trStrByte = cell.translucencyStrength >> 24u;
				const bool isFoliage = ( ( cell.flags & kVoxelFlagFoliage ) != 0u ) && ( trStrByte > 12u );
				if ( !isFoliage && opByte >= 166u )
					return half3( 0.0h );

				const half op = half( opByte ) * ( 1.0h / 255.0h );
				const half4 trStr = half4( unpackVoxelRgba8( cell.translucencyStrength ) );
				const half3 filterColor = mix( half3( 1.0h - op ), trStr.rgb * trStr.a, saturate( trStr.a ) );
				transmittance *= saturate( filterColor );
				if ( max( transmittance.r, max( transmittance.g, transmittance.b ) ) < 0.02h )
					return half3( 0.0h );
				if ( ++foliageHits >= 4u )
					return transmittance;

				t += advanceV;
				if ( t >= tEnd ) {
					tCursorCm = max( tCursorCm, t * voxSize );
					break;
				}
				const float3 jumpV = fma( sunDir, float3( t ), origV );
				vc = int3( floor( jumpV ) );
				if ( any( vc < int3( 0 ) ) || any( vc >= int3( vDims ) ) ) {
					tCursorCm = max( tCursorCm, t * voxSize );
					break;
				}
				tMax = select( float3( 1e30f ),
							   fma( float3( vc + sunPosStepMask ) - jumpV, sunInvDir, float3( t ) ),
							   sunActiveAxis );
				continue;
			}

			if ( tMax.x <= tMax.y && tMax.x <= tMax.z ) {
				t = tMax.x;
				tMax.x += tDelta.x;
				vc.x += sunStep.x;
				if ( vc.x < 0 || vc.x >= int( vDims.x ) )
					break;
			} else if ( tMax.y <= tMax.z ) {
				t = tMax.y;
				tMax.y += tDelta.y;
				vc.y += sunStep.y;
				if ( vc.y < 0 || vc.y >= int( vDims.y ) )
					break;
			} else {
				t = tMax.z;
				tMax.z += tDelta.z;
				vc.z += sunStep.z;
				if ( vc.z < 0 || vc.z >= int( vDims.z ) )
					break;
			}
		}
	}
	return transmittance;
}

// ============================================================================
// Runtime Continuous ToD L1-SH + Bent-Normal + Dynamic Weather/Lightning Sampler
// (ZERO GI rays traced per frame at runtime! Native half4 SH + zero-weight skip!)
// ============================================================================

struct SampledShIrradiance {
	float3 diffuseIrradiance;
	float skyVisibility;
	float3 bentNormal;
	float blendWeight;
};

// Normal-weighted 8-corner trilinear SH volume reconstruction preventing thin-wall light leaks.
inline void sampleShVolumeNormalWeighted( float3 shiftedCm, float3 worldPosCm, float3 n, float3 originCm,
										  float pitchCm, uint3 dimsU, texture3d<half, access::sample> sh0Tex,
										  texture3d<half, access::sample> shXTex,
										  texture3d<half, access::sample> shYTex,
										  texture3d<half, access::sample> shZTex, thread half4& outC0,
										  thread half4& outCX, thread half4& outCY, thread half4& outCZ ) {
	const int3 maxIdx = int3( max( dimsU, uint3( 1u ) ) - uint3( 1u ) );
	const float3 gridCoord = ( shiftedCm - originCm ) / pitchCm - float3( 0.5f );
	const float3 clampedCoord = clamp( gridCoord, float3( 0.0f ), float3( maxIdx ) );
	const int3 baseI = int3( floor( clampedCoord ) );
	const float3 frac = saturate( clampedCoord - float3( baseI ) );

	float4 acc0 = float4( 0.0f );
	float4 accX = float4( 0.0f );
	float4 accY = float4( 0.0f );
	float4 accZ = float4( 0.0f );
	float wSum = 0.0f;

	for ( uint32_t corner = 0u; corner < 8u; ++corner ) {
		const int3 off =
			int3( int32_t( corner & 1u ), int32_t( ( corner >> 1u ) & 1u ), int32_t( ( corner >> 2u ) & 1u ) );
		const int3 pI = clamp( baseI + off, int3( 0 ), maxIdx );
		const float3 triVec = select( float3( 1.0f ) - frac, frac, off != int3( 0 ) );
		const float triW = triVec.x * triVec.y * triVec.z;
		const float3 probePos = originCm + ( float3( pI ) + 0.5f ) * pitchCm;
		const float3 toProbe = probePos - worldPosCm;
		const float dist2 = dot( toProbe, toProbe );
		float normalW = 1.0f;
		if ( dist2 > 1e-4f ) {
			const float cosA = dot( toProbe * rsqrt( dist2 ), n );
			const float smoothFront = max( 0.001f, 0.5f * ( cosA + 1.0f ) );
			normalW = smoothFront * smoothFront;
		}
		const float w = triW * normalW;
		if ( w > 1e-6f ) {
			const uint3 uCoord = uint3( pI );
			acc0 += float4( sh0Tex.read( uCoord, 0u ) ) * w;
			accX += float4( shXTex.read( uCoord, 0u ) ) * w;
			accY += float4( shYTex.read( uCoord, 0u ) ) * w;
			accZ += float4( shZTex.read( uCoord, 0u ) ) * w;
			wSum += w;
		}
	}

	if ( wSum > 1e-6f ) {
		const float invW = 1.0f / wSum;
		outC0 = half4( acc0 * invW );
		outCX = half4( accX * invW );
		outCY = half4( accY * invW );
		outCZ = half4( accZ * invW );
	} else {
		const uint3 fallbackC = uint3( clamp( baseI, int3( 0 ), maxIdx ) );
		outC0 = sh0Tex.read( fallbackC, 0u );
		outCX = shXTex.read( fallbackC, 0u );
		outCY = shYTex.read( fallbackC, 0u );
		outCZ = shZTex.read( fallbackC, 0u );
	}
}

inline SampledShIrradiance
sampleIrradiancePair( float3 worldPosCm, float3 normalZUp, float blendT,
					  constant IrradianceSampleParams& params, texture3d<half, access::sample> sh0A,
					  texture3d<half, access::sample> shXA, texture3d<half, access::sample> shYA,
					  texture3d<half, access::sample> shZA, texture3d<half, access::sample> sh0B,
					  texture3d<half, access::sample> shXB, texture3d<half, access::sample> shYB,
					  texture3d<half, access::sample> shZB ) {
	const float pitchCm = max( params.probeOriginPitchCm.w, 1.0f );
	const uint3 dimsU = max( params.probeDimsFlags.xyz, uint3( 1u ) );
	const float3 originCm = params.probeOriginPitchCm.xyz;
	const float3 n = voxelSafeNormalize3( normalZUp );

	// Small normal offset + normal-weighted trilinear probe rejection eliminates light-leaking behind thin walls.
	const float3 shiftedCm = worldPosCm + n * ( pitchCm * params.timeWeather.w );

	const float tF = saturate( blendT );
	const half t = half( tF );
	half4 c0, cX, cY, cZ;
	// Zero-weight key-time skip: halves 3D SH texture fetches at anchor key-times (0h/6h/12h/18h/24h)!
	if ( t <= 1e-4h ) {
		sampleShVolumeNormalWeighted( shiftedCm, worldPosCm, n, originCm, pitchCm, dimsU, sh0A, shXA, shYA,
									  shZA, c0, cX, cY, cZ );
	} else if ( t >= 1.0h - 1e-4h ) {
		sampleShVolumeNormalWeighted( shiftedCm, worldPosCm, n, originCm, pitchCm, dimsU, sh0B, shXB, shYB,
									  shZB, c0, cX, cY, cZ );
	} else {
		half4 c0A, cXA, cYA, cZA;
		half4 c0B, cXB, cYB, cZB;
		sampleShVolumeNormalWeighted( shiftedCm, worldPosCm, n, originCm, pitchCm, dimsU, sh0A, shXA, shYA,
									  shZA, c0A, cXA, cYA, cZA );
		sampleShVolumeNormalWeighted( shiftedCm, worldPosCm, n, originCm, pitchCm, dimsU, sh0B, shXB, shYB,
									  shZB, c0B, cXB, cYB, cZB );
		c0 = mix( c0A, c0B, t );
		cX = mix( cXA, cXB, t );
		cY = mix( cYA, cYB, t );
		cZ = mix( cZA, cZB, t );
	}

	// Reconstruct directional L1-SH RGB irradiance in native fp16.
	const half3 nH = half3( n );
	half3 irradH = max( half3( 0.0h ), c0.rgb + cX.rgb * nH.x + cY.rgb * nH.y + cZ.rgb * nH.z );
	const half skyVisH = saturate( c0.a );
	const half3 rawBent = half3( cX.a, cY.a, cZ.a );
	const half bentLen2 = dot( rawBent, rawBent );
	const half3 bentNormalH =
		( bentLen2 > 1e-4h ) ? ( rawBent * rsqrt( bentLen2 ) ) : half3( 0.0h, 0.0h, 1.0h );

	// Dynamic weather modulation (overcast ambient tint + wetness bounce darkening).
	const half overcast = half( saturate( params.timeWeather.y ) );
	const half wetness = half( saturate( params.timeWeather.z ) );
	if ( overcast > 1e-4h ) {
		const half luma = dot( irradH, half3( 0.2126h, 0.7152h, 0.0722h ) );
		const half3 overcastIrrad = half3( params.overcastTint.rgb ) * ( luma * ( 0.65h + 0.35h * skyVisH ) );
		irradH = mix( irradH, overcastIrrad, overcast * 0.72h );
	}
	irradH *= mix( 1.0h, 0.78h, wetness ) * half( max( params.overcastTint.w, 0.0f ) );

	// Dynamic storm lightning injection modulated by stored directional skyVisibility & bentNormal!
	const half boltActive = half( saturate( params.dynamicLightningRgb.w ) );
	if ( boltActive > 1e-4h ) {
		const half3 boltDir = half3( voxelSafeNormalize3( params.lightningDirBias.xyz ) );
		const half dirWeight = half( saturate( params.lightningDirBias.w ) );
		const half receiverAlign = saturate( dot( nH, bentNormalH ) * 0.5h + 0.5h );
		const half skyAlign = mix( 1.0h, saturate( dot( bentNormalH, boltDir ) * 0.5h + 0.5h ), dirWeight );
		irradH += half3( params.dynamicLightningRgb.rgb ) * ( boltActive * skyVisH * receiverAlign * skyAlign );
	}

	SampledShIrradiance outS;
	outS.diffuseIrradiance = float3( irradH );
	outS.skyVisibility = float( skyVisH );
	outS.bentNormal = float3( bentNormalH );
	outS.blendWeight = tF;
	return outS;
}

// Unified continuous Time-of-Day [0..24h] L1-SH sampler across all 4 key-time volume sets.
// Exact same function serves both static architecture/terrain AND dynamic characters/machines!
inline SampledShIrradiance
sampleIrradianceToD( float3 worldPosCm, float3 normalZUp, float timeOfDayHours,
					 constant IrradianceSampleParams& params, texture3d<half, access::sample> dawnSh0,
					 texture3d<half, access::sample> dawnShX, texture3d<half, access::sample> dawnShY,
					 texture3d<half, access::sample> dawnShZ, texture3d<half, access::sample> noonSh0,
					 texture3d<half, access::sample> noonShX, texture3d<half, access::sample> noonShY,
					 texture3d<half, access::sample> noonShZ, texture3d<half, access::sample> duskSh0,
					 texture3d<half, access::sample> duskShX, texture3d<half, access::sample> duskShY,
					 texture3d<half, access::sample> duskShZ, texture3d<half, access::sample> nightSh0,
					 texture3d<half, access::sample> nightShX, texture3d<half, access::sample> nightShY,
					 texture3d<half, access::sample> nightShZ ) {
	const TimeOfDayBlend tod = computeTimeOfDayBlend( timeOfDayHours );
	if ( tod.keyA == kKeyTimeNight ) {
		return sampleIrradiancePair( worldPosCm, normalZUp, tod.weightB, params, nightSh0, nightShX, nightShY,
									 nightShZ, dawnSh0, dawnShX, dawnShY, dawnShZ );
	} else if ( tod.keyA == kKeyTimeDawn ) {
		return sampleIrradiancePair( worldPosCm, normalZUp, tod.weightB, params, dawnSh0, dawnShX, dawnShY,
									 dawnShZ, noonSh0, noonShX, noonShY, noonShZ );
	} else if ( tod.keyA == kKeyTimeNoon ) {
		return sampleIrradiancePair( worldPosCm, normalZUp, tod.weightB, params, noonSh0, noonShX, noonShY,
									 noonShZ, duskSh0, duskShX, duskShY, duskShZ );
	}
	return sampleIrradiancePair( worldPosCm, normalZUp, tod.weightB, params, duskSh0, duskShX, duskShY, duskShZ,
								 nightSh0, nightShX, nightShY, nightShZ );
}

// ============================================================================
// Glossy Voxel Cone Tracing Fallback (Wet Cobbles / Puddles / Metal Reflections)
// ============================================================================

// Continuous fine-voxel <-> 8^3 brick-summary tap for glossy cone tracing (zero hard 1^3 -> 8^3 snap).
inline float4 sampleVoxelCascadeContinuous( float3 posCm, float coneDiamCm, float3 rayDir,
											constant VoxelCascadeDesc& casc, const device uint32_t* brickTable,
											const device VoxelCell* voxelPool,
											const device VoxelBrickSummary* brickSummaries,
											thread float3& outNormal ) {
	outNormal = -rayDir;
	const float voxSize = casc.originVoxelSizeCm.w;
	const uint3 bDims = casc.brickDimsOffset.xyz;
	if ( voxSize <= 0.0f || any( bDims == uint3( 0u ) ) || casc.poolMeta.y == 0u )
		return float4( 0.0f );

	const int3 maxV = int3( bDims * kVoxelBrickDim );
	const int3 vc = int3( floor( ( posCm - casc.originVoxelSizeCm.xyz ) / voxSize ) );
	if ( any( vc < int3( 0 ) ) || any( vc >= maxV ) )
		return float4( 0.0f );

	const uint3 bc = uint3( vc ) >> 3u;
	const uint32_t brickId = voxelBrickLookup( bc, casc, brickTable );
	if ( brickId == kVoxelEmptyBrick )
		return float4( 0.0f );

	const VoxelBrickSummary sum = brickSummaries[casc.poolMeta.x + brickId];
	const float lodT = saturate( log2( max( coneDiamCm / voxSize, 1.0f ) ) * ( 1.0f / 3.0f ) );

	float4 fineAlbOp = float4( 0.0f );
	float3 fineN = -rayDir;
	if ( lodT < 0.999f ) {
		const uint3 lc = uint3( vc ) & 7u;
		const uint32_t subBit = ( lc.x >> 1u ) | ( ( lc.y >> 1u ) << 2u ) | ( ( lc.z >> 1u ) << 4u );
		const uint32_t maskWord = ( subBit < 32u ) ? sum.occMaskLo : sum.occMaskHi;
		if ( ( ( maskWord >> ( subBit & 31u ) ) & 1u ) != 0u ) {
			const uint32_t cellIdx =
				( casc.poolMeta.x + brickId ) * kVoxelBrickVolume + lc.x + 8u * ( lc.y + 8u * lc.z );
			const VoxelCell cell = voxelPool[cellIdx];
			if ( ( cell.albedoOpacity >> 24u ) > 12u ) {
				fineAlbOp = unpackVoxelRgba8( cell.albedoOpacity );
				const float3 rawN = unpackVoxelNormal( cell.nx, cell.ny, cell.nz );
				fineN = ( dot( rawN, rawN ) > 1e-4f ) ? voxelSafeNormalize3( rawN ) : -rayDir;
				if ( dot( fineN, -rayDir ) < 0.0f )
					fineN = -fineN;
			}
		}
	}

	float4 coarseAlbOp = float4( 0.0f );
	if ( lodT > 0.001f && ( sum.avgAlbedoOpacity >> 24u ) > 12u ) {
		coarseAlbOp = unpackVoxelRgba8( sum.avgAlbedoOpacity );
	}

	const float op = mix( fineAlbOp.a, coarseAlbOp.a, lodT );
	const float3 premulAlb = mix( fineAlbOp.rgb * fineAlbOp.a, coarseAlbOp.rgb * coarseAlbOp.a, lodT );
	const float3 coarseN = voxelSafeNormalize3( float3( -rayDir.x, -rayDir.y, max( -rayDir.z, 0.35f ) ) );
	outNormal = voxelSafeNormalize3(
		mix( fineN * max( fineAlbOp.a, 1e-3f ), coarseN * max( coarseAlbOp.a, 1e-3f ), lodT ) );
	return float4( premulAlb, op );
}

inline float4 traceGlossyVoxelCone( float3 originCm, float3 reflectDir, float roughness, float3 fallbackIrrad,
									constant IrradianceSampleParams& params, const device uint32_t* brickTable,
									const device VoxelCell* voxelPool,
									const device VoxelBrickSummary* brickSummaries,
									texture2d<half, access::sample> skyViewLut ) {
	const float3 dir = voxelSafeNormalize3( reflectDir );
	const float twoTanHalf = 2.0f * max( roughness * roughness * 0.65f, 0.035f );
	const float maxDistCm = max( params.glossyConfig.x, 400.0f );
	const float stepScale = max( params.glossyConfig.y, 0.1f );
	const float skyGain = max( params.glossyConfig.z, 0.0f );
	const float baseVoxCm = max( params.cascades[0].originVoxelSizeCm.w, 10.0f );

	// Hoist both cascades' bounds and smooth crossfade border band outside the cone loop.
	const float3 gridMin0 = params.cascades[0].originVoxelSizeCm.xyz;
	const float vox0 = max( params.cascades[0].originVoxelSizeCm.w, 1.0f );
	const float3 span0 = max( float3( params.cascades[0].brickDimsOffset.xyz * kVoxelBrickDim ) * vox0,
							  float3( 1.0f ) );
	const float3 gridMax0 = gridMin0 + span0;
	const float fadeBand0 =
		max( min( max( vox0 * 4.0f, 100.0f ), 0.25f * min( span0.x, min( span0.y, span0.z ) ) ), 1.0f );

	const float vox1 = max( params.cascades[1].originVoxelSizeCm.w, vox0 );

	// Deterministic spatial IGN start jitter eliminates concentric step-ring banding.
	const float2 ignSeed =
		originCm.xy * 0.137f + float2( originCm.z * 0.073f, dot( dir, float3( 13.1f, 7.7f, 19.3f ) ) );
	const float startJitter = fract( 52.9829189f * fract( dot( ignSeed, float2( 0.06711056f, 0.00583715f ) ) ) );

	float3 accumRgb = float3( 0.0f );
	float alpha = 0.0f;
	float distCm = baseVoxCm * ( 1.0f + startJitter );

	for ( uint32_t stepIdx = 0u; stepIdx < 24u && distCm < maxDistCm && alpha < 0.96f; ++stepIdx ) {
		const float coneDiamCm = distCm * twoTanHalf;
		const float3 posCm = originCm + dir * distCm;

		const float3 distToEdge0 = min( posCm - gridMin0, gridMax0 - posCm );
		const float minEdge0 = min( distToEdge0.x, min( distToEdge0.y, distToEdge0.z ) );
		const float c0Weight = smoothstep( 0.0f, fadeBand0, minEdge0 );

		float4 s0 = float4( 0.0f );
		float3 n0 = -dir;
		if ( c0Weight > 0.001f ) {
			s0 = sampleVoxelCascadeContinuous( posCm, coneDiamCm, dir, params.cascades[0], brickTable,
											   voxelPool, brickSummaries, n0 );
		}
		float4 s1 = float4( 0.0f );
		float3 n1 = -dir;
		if ( c0Weight < 0.999f ) {
			s1 = sampleVoxelCascadeContinuous( posCm, coneDiamCm, dir, params.cascades[1], brickTable,
											   voxelPool, brickSummaries, n1 );
		}

		const float4 blended = mix( s1, s0, c0Weight );
		const float op = blended.a;
		if ( op > 0.047f ) {
			const float3 alb = blended.rgb / max( op, 1e-4f );
			const float3 hitN = voxelSafeNormalize3( mix( n1, n0, c0Weight ) );
			// Illuminate hit voxel with directional sky ambient from skyViewLut (never origin pixel fallbackIrrad!).
			const float3 skyAmbDir = voxelSafeNormalize3( float3( hitN.x, hitN.y, max( hitN.z, 0.25f ) ) );
			const float3 skyAmb = sampleSkyViewLUT( skyAmbDir, skyViewLut ) * skyGain;
			const float3 localIrradDivPi =
				( dot( skyAmb, skyAmb ) > 1e-6f ) ? skyAmb : ( fallbackIrrad * kVoxInvPi );
			const float sampleAlpha = saturate( op * ( 1.0f - alpha ) );
			accumRgb += ( alb * localIrradDivPi ) * sampleAlpha;
			alpha += sampleAlpha;
		}
		const float effVox = mix( vox1, vox0, c0Weight );
		distCm += max( coneDiamCm * stepScale, effVox );
	}

	// Remaining unoccluded cone fraction reflects live precomputed SkyView LUT.
	if ( alpha < 0.99f ) {
		const float3 skyRefl = sampleSkyViewLUT( dir, skyViewLut ) * skyGain;
		accumRgb += skyRefl * ( 1.0f - alpha );
	}
	return float4( accumRgb, saturate( alpha ) );
}

} // namespace gi
} // namespace world
} // namespace engine

using namespace engine::world::gi;

// ============================================================================
// Hillaire 2020 Atmospheric Scattering LUT Compute Kernels
// ============================================================================

kernel void buildTransmittanceLUT( texture2d<float, access::write> outTransmittance [[texture( 0 )]],
								   constant AtmosphereLutParams& params [[buffer( 0 )]],
								   uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( outTransmittance.get_width(), outTransmittance.get_height() );
	if ( any( gid >= dims ) )
		return;

	const AtmoPrecomp a = makeAtmoPrecomp( params );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( dims );
	const float rho = a.H * uv.y;
	const float r2 = rho * rho + a.rBot2;
	const float r = sqrt( r2 );
	const float dMin = a.rTop - r;
	const float dMax = rho + a.H;
	const float d = dMin + uv.x * ( dMax - dMin );
	const float cosZenith =
		( d <= 1e-4f ) ? 1.0f
					   : clamp( ( a.H * a.H - rho * rho - d * d ) / max( 2.0f * r * d, 1e-4f ), -1.0f, 1.0f );
	const float twoRCos = 2.0f * r * cosZenith;

	constexpr uint32_t kSteps = 40u;
	const float stepKm = d * ( 1.0f / float( kSteps ) );
	float3 opticalDepth = float3( 0.0f );
	for ( uint32_t i = 0u; i < kSteps; ++i ) {
		const float t = ( float( i ) + 0.5f ) * stepKm;
		const float altKm = sqrt( max( r2 + t * ( twoRCos + t ), a.rBot2 ) ) - a.rBot;
		opticalDepth += atmoSampleMediumFast( altKm, a ).extinction;
	}
	const float3 trans = fast::exp( -opticalDepth * stepKm );
	outTransmittance.write( float4( trans, 1.0f ), gid );
}

// Parallel Multi-Scatter LUT: 64 threads (1 TG = 2 SIMD-groups) per (x,y) texel,
// 1 precomputed Fibonacci direction per lane reduced via simd_sum (16x+ faster!).
kernel void buildMultiScatterLUT( texture2d<float, access::sample> transmittanceLut [[texture( 0 )]],
								  texture2d<float, access::write> outMultiScatter [[texture( 1 )]],
								  constant AtmosphereLutParams& params [[buffer( 0 )]],
								  uint lid [[thread_index_in_threadgroup]],
								  uint2 tgId [[threadgroup_position_in_grid]],
								  uint simdLaneId [[thread_index_in_simdgroup]],
								  uint simdGroupId [[simdgroup_index_in_threadgroup]] ) {
	const uint2 dims = uint2( outMultiScatter.get_width(), outMultiScatter.get_height() );
	if ( any( tgId >= dims ) )
		return;

	const AtmoPrecomp a = makeAtmoPrecomp( params );
	const float2 uv = ( float2( tgId ) + 0.5f ) / float2( dims );
	const float sunCos = uv.x * 2.0f - 1.0f;
	const float sunSin = sqrt( max( 0.0f, 1.0f - sunCos * sunCos ) );
	const float3 sunDir = float3( sunSin, 0.0f, sunCos );
	const float r = a.rBot + clamp( uv.y, 0.002f, 0.998f ) * ( a.rTop - a.rBot );
	const float r02 = r * r;
	const float origDotSun = r * sunCos;
	const float3 origin = float3( 0.0f, 0.0f, r );

	constexpr uint32_t kSteps = 16u;
	constexpr float kIsoPhase = 1.0f / ( 4.0f * kVoxPi );

	float3 L = float3( 0.0f );
	float3 fMs = float3( 0.0f );

	if ( lid < 64u ) {
		const float3 rayDir = float3( kFibDirs[lid] );
		const float2 hitAtmo = atmoIntersectSphere( origin, rayDir, a.rTop );
		const float2 hitGround = atmoIntersectSphere( origin, rayDir, a.rBot );
		const float maxT = ( hitGround.x > 0.0f ) ? hitGround.x : hitAtmo.y;
		if ( maxT > 0.0f ) {
			const float stepKm = maxT * ( 1.0f / float( kSteps ) );
			const float twoOrigDotDir = 2.0f * r * rayDir.z;
			const float dirDotSun = dot( rayDir, sunDir );
			float3 throughput = float3( 1.0f );

			for ( uint32_t s = 0u; s < kSteps; ++s ) {
				const float t = ( float( s ) + 0.5f ) * stepKm;
				const float rp2 = max( r02 + t * ( twoOrigDotDir + t ), 1.0f );
				const float invRp = rsqrt( rp2 );
				const float rp = rp2 * invRp;
				const AtmoMediumSample med = atmoSampleMediumFast( rp - a.rBot, a );
				const float3 sigmaS = med.scatterRayleigh + med.scatterMie;
				const float3 stepT = fast::exp( -med.extinction * stepKm );
				const float3 safeExt = max( med.extinction, float3( 1e-6f ) );
				const float3 invExtOneMinusT = ( float3( 1.0f ) - stepT ) / safeExt;

				// Isotropic multiple-scattering transfer factor.
				fMs += throughput * ( sigmaS * invExtOneMinusT );

				// 2nd-order scattered solar radiance (sqrt-free ground shadow test).
				const float pDotSun = origDotSun + t * dirDotSun;
				const float cShad = rp2 - a.rBotShadow2;
				const bool shadowed = ( pDotSun < 0.0f ) && ( cShad > 0.0f ) && ( pDotSun * pDotSun >= cShad );
				if ( !shadowed ) {
					const float3 transSun =
						atmoSampleTransmittanceFast( rp, rp2, pDotSun * invRp, a, transmittanceLut );
					L += throughput * ( transSun * ( sigmaS * kIsoPhase ) * invExtOneMinusT );
				}
				throughput *= stepT;
			}
			if ( hitGround.x > 0.0f ) {
				const float3 gp = origin + rayDir * hitGround.x;
				const float3 gUp = normalize( gp );
				const float sunDot = dot( gUp, sunDir );
				const float ndotl = max( sunDot, 0.0f );
				if ( ndotl > 0.0f ) {
					const float3 transG =
						atmoSampleTransmittanceFast( a.rBot, a.rBot2, sunDot, a, transmittanceLut );
					L += throughput * transG * ( params.groundAlbedoMulti.rgb * kVoxInvPi ) * ndotl;
				}
			}
		}
	}

	threadgroup float3 tgLum[2];
	threadgroup float3 tgFms[2];
	if ( lid < 2u ) {
		tgLum[lid] = float3( 0.0f );
		tgFms[lid] = float3( 0.0f );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const float3 sLum = float3( simd_sum( L.x ), simd_sum( L.y ), simd_sum( L.z ) );
	const float3 sFms = float3( simd_sum( fMs.x ), simd_sum( fMs.y ), simd_sum( fMs.z ) );
	if ( simdLaneId == 0u && simdGroupId < 2u ) {
		tgLum[simdGroupId] = sLum;
		tgFms[simdGroupId] = sFms;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		// dOmega * isoPhase = (4*pi / 64) * (1 / (4*pi)) = 1/64 exactly!
		constexpr float kWeight = 1.0f / 64.0f;
		const float3 lumTotal = ( tgLum[0] + tgLum[1] ) * kWeight;
		const float3 fMsTotal = ( tgFms[0] + tgFms[1] ) * kWeight;
		const float3 psiMs = lumTotal / max( float3( 1.0f ) - fMsTotal, float3( 0.05f ) );
		outMultiScatter.write( float4( psiMs, 1.0f ), tgId );
	}
}

kernel void buildSkyViewLUT( texture2d<float, access::sample> transmittanceLut [[texture( 0 )]],
							 texture2d<float, access::sample> multiScatterLut [[texture( 1 )]],
							 texture2d<float, access::write> outSkyView [[texture( 2 )]],
							 constant AtmosphereLutParams& params [[buffer( 0 )]],
							 uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( outSkyView.get_width(), outSkyView.get_height() );
	if ( any( gid >= dims ) )
		return;

	const AtmoPrecomp a = makeAtmoPrecomp( params );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( dims );
	const float phi = ( uv.x - 0.5f ) * kVoxTwoPi;
	float elev = 0.0f;
	if ( uv.y < 0.5f ) {
		float t = 1.0f - 2.0f * uv.y;
		elev = -( t * t ) * ( kVoxPi * 0.5f );
	} else {
		float t = 2.0f * uv.y - 1.0f;
		elev = ( t * t ) * ( kVoxPi * 0.5f );
	}
	const float cosE = fast::cos( elev );
	const float3 rayDir = float3( cosE * fast::cos( phi ), cosE * fast::sin( phi ), fast::sin( elev ) );

	const float camAlt = max( params.skyLutMeta.w, 0.002f );
	const float3 origin = float3( 0.0f, 0.0f, a.rBot + camAlt );

	const float2 hitAtmo = atmoIntersectSphere( origin, rayDir, a.rTop );
	const float2 hitGround = atmoIntersectSphere( origin, rayDir, a.rBot );
	const float maxT = ( hitGround.x > 0.0f ) ? hitGround.x : hitAtmo.y;

	float3 skyRgb = float3( params.sunColor.w );
	if ( maxT > 0.0f ) {
		const float4 integrated =
			atmoIntegrateSegment( origin, rayDir, maxT, 32u, params, a, transmittanceLut, multiScatterLut );
		skyRgb += integrated.rgb;
		if ( hitGround.x > 0.0f ) {
			const float3 gp = origin + rayDir * hitGround.x;
			const float3 gUp = normalize( gp );
			const float3 sunDir = normalize( params.sunDirIntensity.xyz );
			const float sunDot = dot( gUp, sunDir );
			const float ndotl = max( sunDot, 0.0f );
			if ( ndotl > 0.0f ) {
				const float3 transG =
					atmoSampleTransmittanceFast( a.rBot, a.rBot2, sunDot, a, transmittanceLut );
				skyRgb += integrated.a * transG * params.sunColor.rgb * params.sunDirIntensity.w *
						  ( params.groundAlbedoMulti.rgb * kVoxInvPi ) * ndotl;
			}
		}
	}
	outSkyView.write( float4( skyRgb, 1.0f ), gid );
}

// O(D) forward-marching Aerial Perspective LUT: 1 thread per (x,y) column marches z = 0..D-1
// incrementally instead of O(D^2) redundant re-marching per froxel (16x faster!).
kernel void buildAerialPerspectiveLUT( texture2d<float, access::sample> transmittanceLut [[texture( 0 )]],
									   texture2d<float, access::sample> multiScatterLut [[texture( 1 )]],
									   texture3d<float, access::write> outAerial [[texture( 2 )]],
									   constant AtmosphereLutParams& params [[buffer( 0 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	const uint3 dims = uint3( outAerial.get_width(), outAerial.get_height(), outAerial.get_depth() );
	if ( any( gid >= dims.xy ) )
		return;

	const AtmoPrecomp a = makeAtmoPrecomp( params );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( dims.xy );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 pNear = params.invViewProj * float4( ndc, 1.0f, 1.0f );
	const float4 pMid = params.invViewProj * float4( ndc, 0.5f, 1.0f );
	const float3 wNear = pNear.xyz / ( ( abs( pNear.w ) > 1e-6f ) ? pNear.w : 1.0f );
	const float3 wMid = pMid.xyz / ( ( abs( pMid.w ) > 1e-6f ) ? pMid.w : 1.0f );
	const float3 rayDir = normalize( wMid - wNear );

	const float camAlt = max( params.cameraPosKm.z, 0.002f );
	const float r0 = a.rBot + camAlt;
	const float r02 = r0 * r0;
	const float3 origin = float3( 0.0f, 0.0f, r0 );
	const float aerialMaxDistKm = max( params.cameraPosKm.w, 1.0f );

	const float2 hitAtmo = atmoIntersectSphere( origin, rayDir, a.rTop );
	const float2 hitGround = atmoIntersectSphere( origin, rayDir, a.rBot );
	const float maxRay = max( ( hitGround.x > 0.0f ) ? hitGround.x : hitAtmo.y, 0.001f );

	const float3 sunDir = normalize( params.sunDirIntensity.xyz );
	const float cosTheta = dot( rayDir, sunDir );
	const float phaseR = atmoRayleighPhase( cosTheta );
	const float phaseM = atmoMiePhase( cosTheta, params.mieScatterExtG.z );
	const float3 sunIlluminance = params.sunColor.rgb * params.sunDirIntensity.w;
	const float msScale = params.groundAlbedoMulti.w;
	const float invDepth = 1.0f / float( max( dims.z, 1u ) );
	const float twoOrigDotDir = 2.0f * r0 * rayDir.z;
	const float origDotSun = r0 * sunDir.z;

	float3 accumL = float3( 0.0f );
	float3 throughput = float3( 1.0f );
	float prevDist = 0.0f;

	for ( uint32_t z = 0u; z < dims.z; ++z ) {
		const float sliceFrac = ( float( z ) + 0.5f ) * invDepth;
		const float targetDist = min( ( sliceFrac * sliceFrac ) * aerialMaxDistKm, maxRay );
		const float segKm = max( targetDist - prevDist, 0.0f );
		if ( segKm > 1e-6f ) {
			// 4-tap sub-slice integration preserves exponential scale-height density accuracy across far slices.
			constexpr uint32_t kSubSteps = 4u;
			const float subSegKm = segKm * ( 1.0f / float( kSubSteps ) );
			for ( uint32_t sub = 0u; sub < kSubSteps; ++sub ) {
				const float tMid = prevDist + ( float( sub ) + 0.5f ) * subSegKm;
				const float r2 = max( r02 + tMid * ( twoOrigDotDir + tMid ), 1.0f );
				const float invR = rsqrt( r2 );
				const float r = r2 * invR;
				const AtmoMediumSample med = atmoSampleMediumFast( r - a.rBot, a );
				const float3 stepTrans = fast::exp( -med.extinction * subSegKm );

				const float pDotSun = origDotSun + tMid * cosTheta;
				const float sunCos = pDotSun * invR;
				const float cShad = r2 - a.rBotShadow2;
				const bool shadowed = ( pDotSun < 0.0f ) && ( cShad > 0.0f ) && ( pDotSun * pDotSun >= cShad );

				const float3 transSun =
					shadowed ? float3( 0.0f ) : atmoSampleTransmittanceFast( r, r2, sunCos, a, transmittanceLut );
				const float3 psiMs = atmoSampleMultiScatterFast( r, sunCos, a, multiScatterLut ) * msScale;

				const float3 singleScatter =
					transSun * ( med.scatterRayleigh * phaseR + med.scatterMie * phaseM );
				const float3 multiScatter = psiMs * ( med.scatterRayleigh + med.scatterMie );
				const float3 inScatter = sunIlluminance * ( singleScatter + multiScatter );

				const float3 safeExt = max( med.extinction, float3( 1e-6f ) );
				const float3 intStep = ( inScatter - inScatter * stepTrans ) / safeExt;
				accumL += throughput * intStep;
				throughput *= stepTrans;
			}
			prevDist = targetDist;
		}
		const float meanT = dot( throughput, float3( 0.3333333f ) );
		outAerial.write( float4( accumL, saturate( meanT ) ), uint3( gid, z ) );
	}
}

// ============================================================================
// GPU Incremental Voxelization & Pre-Filtered Brick Summary Builder
// ============================================================================

kernel void voxelizeBoxesGpu( constant VoxelCascadeDesc& cascade [[buffer( 0 )]],
							  const device uint32_t* brickTable [[buffer( 1 )]],
							  device VoxelCell* voxelPool [[buffer( 2 )]],
							  const device VoxelBoxPrimitive* boxes [[buffer( 3 )]],
							  constant uint32_t& boxCount [[buffer( 4 )]],
							  uint3 gid [[thread_position_in_grid]] ) {
	const uint3 vDims = cascade.brickDimsOffset.xyz * kVoxelBrickDim;
	if ( any( gid >= vDims ) )
		return;
	uint3 bc = gid >> 3u;
	uint32_t brickId = voxelBrickLookup( bc, cascade, brickTable );
	if ( brickId == kVoxelEmptyBrick )
		return;

	const float voxSize = cascade.originVoxelSizeCm.w;
	const float3 centerCm = cascade.originVoxelSizeCm.xyz + ( float3( gid ) + 0.5f ) * voxSize;
	const float halfVox = voxSize * 0.5f;
	const float3 vMin = centerCm - halfVox;
	const float3 vMax = centerCm + halfVox;
	const float eps = voxSize * 1e-5f;

	for ( uint32_t i = 0u; i < boxCount; ++i ) {
		const VoxelBoxPrimitive b = boxes[i];
		const float3 bMin = b.minCmOpacity.xyz;
		const float3 bMax = b.maxCmTrans.xyz;
		const float3 span = bMax - bMin;
		if ( any( span < float3( 0.0f ) ) )
			continue;
		// Strict interior overlap for positive-extent axes; half-open [vMin, vMax) for 0-thickness sheets.
		const bool missX = ( span.x > 2.0f * eps )
							   ? ( vMax.x <= bMin.x + eps || vMin.x >= bMax.x - eps )
							   : ( vMax.x <= bMin.x || vMin.x > bMax.x );
		const bool missY = ( span.y > 2.0f * eps )
							   ? ( vMax.y <= bMin.y + eps || vMin.y >= bMax.y - eps )
							   : ( vMax.y <= bMin.y || vMin.y > bMax.y );
		const bool missZ = ( span.z > 2.0f * eps )
							   ? ( vMax.z <= bMin.z + eps || vMin.z >= bMax.z - eps )
							   : ( vMax.z <= bMin.z || vMin.z > bMax.z );
		if ( missX || missY || missZ )
			continue;

		float3 boxCenter = 0.5f * ( bMin + bMax );
		float3 boxHalf = max( 0.5f * ( bMax - bMin ), float3( 1.0f ) );
		float3 rel = ( centerCm - boxCenter ) / boxHalf;
		float3 normal = float3( 0.0f, 0.0f, 1.0f );
		if ( b.translucencyMode.w > 0.5f ) {
			// Radial canopy normal for foliage volumes.
			float l = length( rel );
			normal = ( l > 1e-4f ) ? ( rel / l ) : float3( 0.0f, 0.0f, 1.0f );
		} else {
			float3 aRel = abs( rel );
			if ( aRel.x >= aRel.y && aRel.x >= aRel.z )
				normal = float3( rel.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f );
			else if ( aRel.y >= aRel.z )
				normal = float3( 0.0f, rel.y >= 0.0f ? 1.0f : -1.0f, 0.0f );
			else
				normal = float3( 0.0f, 0.0f, rel.z >= 0.0f ? 1.0f : -1.0f );
		}

		VoxelCell cell;
		cell.albedoOpacity =
			packVoxelRgba8( b.albedoFlags.r, b.albedoFlags.g, b.albedoFlags.b, b.minCmOpacity.w );
		cell.translucencyStrength =
			packVoxelRgba8( b.translucencyMode.r, b.translucencyMode.g, b.translucencyMode.b, b.maxCmTrans.w );
		cell.nx = packSnorm16( normal.x );
		cell.ny = packSnorm16( normal.y );
		cell.nz = packSnorm16( normal.z );
		cell.flags = uint16_t( max( b.albedoFlags.w, 0.0f ) + 0.5f );

		uint3 lc = gid & 7u;
		uint32_t cellIdx =
			( cascade.poolMeta.x + brickId ) * kVoxelBrickVolume + lc.x + 8u * ( lc.y + 8u * lc.z );
		voxelPool[cellIdx] = cell;
	}
}

// 32-lane SIMD-group per brick summary builder: 100% coalesced stride-32 loads,
// zero threadgroup SRAM, zero barriers, and builds the 64-bit 2x2x2 occupancy mask via simd_or!
kernel void voxelRebuildBrickSummaries( constant uint32_t& totalBricks [[buffer( 0 )]],
										const device VoxelCell* voxelPool [[buffer( 1 )]],
										device VoxelBrickSummary* outSummaries [[buffer( 2 )]],
										uint gid [[thread_position_in_grid]],
										uint simdLaneId [[thread_index_in_simdgroup]] ) {
	const uint32_t brickIdx = gid >> 5u;
	if ( brickIdx >= totalBricks )
		return;
	const uint32_t baseIdx = brickIdx * kVoxelBrickVolume;
	float3 albSum = float3( 0.0f );
	float3 transSum = float3( 0.0f );
	float transStrSum = 0.0f;
	float3 normSum = float3( 0.0f );
	float opSum = 0.0f;
	uint32_t occupied = 0u;
	uint32_t occMaskLo = 0u;
	uint32_t occMaskHi = 0u;

	for ( uint32_t i = simdLaneId; i < kVoxelBrickVolume; i += 32u ) {
		const VoxelCell c = voxelPool[baseIdx + i];
		const uint32_t packedAO = c.albedoOpacity;
		if ( ( packedAO >> 24u ) > 12u ) {
			const float4 ao = unpackVoxelRgba8( packedAO );
			const float4 ts = unpackVoxelRgba8( c.translucencyStrength );
			albSum += ao.rgb * ao.a;
			opSum += ao.a;
			transSum += ts.rgb * ts.a;
			transStrSum += ts.a;
			normSum += unpackVoxelNormal( c.nx, c.ny, c.nz ) * ao.a;
			++occupied;
			const uint32_t subBit = ( ( i & 7u ) >> 1u ) | ( ( ( ( i >> 3u ) & 7u ) >> 1u ) << 2u ) |
									( ( ( i >> 6u ) >> 1u ) << 4u );
			if ( subBit < 32u )
				occMaskLo |= ( 1u << subBit );
			else
				occMaskHi |= ( 1u << ( subBit - 32u ) );
		}
	}

	albSum = float3( simd_sum( albSum.x ), simd_sum( albSum.y ), simd_sum( albSum.z ) );
	transSum = float3( simd_sum( transSum.x ), simd_sum( transSum.y ), simd_sum( transSum.z ) );
	normSum = float3( simd_sum( normSum.x ), simd_sum( normSum.y ), simd_sum( normSum.z ) );
	opSum = simd_sum( opSum );
	transStrSum = simd_sum( transStrSum );
	occupied = simd_sum( occupied );
	occMaskLo = simd_or( occMaskLo );
	occMaskHi = simd_or( occMaskHi );

	if ( simdLaneId == 0u ) {
		VoxelBrickSummary s;
		if ( occupied > 0u && opSum > 1e-4f ) {
			const float3 avgAlb = albSum / opSum;
			const float occFrac = saturate( opSum * ( 1.0f / float( kVoxelBrickVolume ) ) );
			const float3 avgTr = ( transStrSum > 1e-4f ) ? ( transSum / transStrSum ) : float3( 0.0f );
			const float avgTrStr = saturate( transStrSum / float( occupied ) );
			const float nLen = length( normSum );
			const float3 avgN = ( nLen > 1e-4f ) ? ( normSum / nLen ) : float3( 0.0f, 0.0f, 1.0f );
			s.avgAlbedoOpacity = packVoxelRgba8( avgAlb.r, avgAlb.g, avgAlb.b, occFrac );
			s.avgTranslucency = packVoxelRgba8( avgTr.r, avgTr.g, avgTr.b, avgTrStr );
			s.avgNx = packSnorm16( avgN.x );
			s.avgNy = packSnorm16( avgN.y );
			s.avgNz = packSnorm16( avgN.z );
			s.occupiedCount = uint16_t( occupied );
			s.occMaskLo = occMaskLo;
			s.occMaskHi = occMaskHi;
		} else {
			s.avgAlbedoOpacity = 0u;
			s.avgTranslucency = 0u;
			s.avgNx = 0;
			s.avgNy = 0;
			s.avgNz = 32767;
			s.occupiedCount = 0u;
			s.occMaskLo = 0u;
			s.occMaskHi = 0u;
		}
		outSummaries[brickIdx] = s;
	}
}

// ============================================================================
// 4-Key-Time Multi-Bounce L1-SH + Directional Visibility / Bent-Normal Solver
// ============================================================================

kernel void relightVoxelIrradiance(
	texture2d<half, access::sample> skyViewLut [[texture( 0 )]],
	texture3d<half, access::sample> prevSh0 [[texture( 1 )]],
	texture3d<half, access::sample> prevShX [[texture( 2 )]],
	texture3d<half, access::sample> prevShY [[texture( 3 )]],
	texture3d<half, access::sample> prevShZ [[texture( 4 )]],
	texture3d<half, access::write> outSh0 [[texture( 5 )]],
	texture3d<half, access::write> outShX [[texture( 6 )]],
	texture3d<half, access::write> outShY [[texture( 7 )]],
	texture3d<half, access::write> outShZ [[texture( 8 )]], constant VoxelRelightParams& params [[buffer( 0 )]],
	const device uint32_t* brickTable [[buffer( 1 )]], const device VoxelCell* voxelPool [[buffer( 2 )]],
	const device VoxelBrickSummary* brickSummaries [[buffer( 3 )]], uint3 gid [[thread_position_in_grid]],
	uint lid [[thread_index_in_threadgroup]], uint3 tgDims [[threads_per_threadgroup]] ) {
	// Cooperative threadgroup SRAM preload:
	//  - tgBrickTable: full 2-cascade brick indirection table (0 global reads for brick lookup!)
	//  - tgOccMasks: 64-bit 2x2x2 sub-block masks per brick (0 global reads for empty sub-blocks!)
	threadgroup uint32_t tgBrickTable[kTgBrickTableCap];
	threadgroup uint2 tgOccMasks[kTgOccMaskCap];

	const uint32_t tgSize = tgDims.x * tgDims.y * tgDims.z;
	const bool useSkyLut = ( params.rayConfig.w > 0.5f );
	const float skyScale = max( params.sunColor.w, 0.0f );

	const uint3 b0 = params.cascades[0].brickDimsOffset.xyz;
	const uint3 b1 = params.cascades[1].brickDimsOffset.xyz;
	const uint32_t tableEnd0 = params.cascades[0].brickDimsOffset.w + b0.x * b0.y * b0.z;
	const uint32_t tableEnd1 = params.cascades[1].brickDimsOffset.w + b1.x * b1.y * b1.z;
	const uint32_t totalTableEntries = min( max( tableEnd0, tableEnd1 ), kTgBrickTableCap );
	for ( uint32_t i = lid; i < totalTableEntries; i += tgSize ) {
		tgBrickTable[i] = brickTable[i];
	}

	const uint32_t poolEnd0 = params.cascades[0].poolMeta.x + params.cascades[0].poolMeta.y;
	const uint32_t poolEnd1 = params.cascades[1].poolMeta.x + params.cascades[1].poolMeta.y;
	const uint32_t totalBricks = min( max( poolEnd0, poolEnd1 ), kTgOccMaskCap );
	for ( uint32_t i = lid; i < totalBricks; i += tgSize ) {
		const VoxelBrickSummary s = brickSummaries[i];
		tgOccMasks[i] = uint2( s.occMaskLo, s.occMaskHi );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint3 dims = params.probeDimsBounce.xyz;
	if ( any( gid >= dims ) )
		return;

	const float pitchCm = max( params.probeOriginPitchCm.w, 1.0f );
	const float3 probePosCm = params.probeOriginPitchCm.xyz + ( float3( gid ) + 0.5f ) * pitchCm;
	const float rotPhi = voxelCranleyPattersonPhi( gid );
	const float cosPhi = fast::cos( rotPhi );
	const float sinPhi = fast::sin( rotPhi );
	const float3 sunDir = normalize( params.sunDirIntensity.xyz );
	const bool3 sunActiveAxis = ( abs( sunDir ) >= float3( 1e-6f ) );
	const float3 sunSafeDir = select( float3( 1e-6f ), sunDir, sunActiveAxis );
	const float3 sunInvDir = float3( 1.0f ) / sunSafeDir;
	const int3 sunStep = int3( select( float3( -1.0f ), float3( 1.0f ), sunDir >= float3( 0.0f ) ) );
	const int3 sunPosStepMask = max( sunStep, int3( 0 ) );

	const half3 sunRadianceH = half3( params.sunColor.rgb * params.sunDirIntensity.w );
	const float maxTraceCm = max( params.rayConfig.x, pitchCm * 4.0f );
	const float shadowMaxCm = max( params.rayConfig.y, maxTraceCm );
	const float biasCm = max( params.rayConfig.z, 1.0f ) * max( params.cascades[0].originVoxelSizeCm.w, 10.0f );
	const bool isMultiBounce = ( params.probeDimsBounce.w > 0u );
	const bool sunAboveHorizon = ( sunDir.z > -0.05f );

	half3 sh0 = half3( 0.0h );
	half3 shX = half3( 0.0h );
	half3 shY = half3( 0.0h );
	half3 shZ = half3( 0.0h );
	half skyVisibleHits = 0.0h;
	half3 bentNormalSum = half3( 0.0h );

	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float3 invProbeSpan = 1.0f / max( float3( dims ) * pitchCm, float3( 1.0f ) );
	const half3 lowerGroundFallback =
		half3( params.groundColorTime.rgb *
			   ( 0.5f * ( params.skyHorizonColor.rgb + params.skyZenithColor.rgb ) * skyScale +
				 ( params.sunColor.rgb * params.sunDirIntensity.w ) * ( max( sunDir.z, 0.0f ) * kVoxInvPi ) ) );
	const half multiBounceGainH = half( max( params.skyHorizonColor.w, 0.5f ) * kVoxInvPi );
	const half softSkyGainH = half( kVoxInvPi * skyScale * 0.25f );
	constexpr half kSh0Scale = half( kVoxPi / float( kRelightRayCount ) );
	constexpr half kSh1Scale = half( kVoxTwoPi / float( kRelightRayCount ) );

	for ( uint32_t r = 0u; r < kRelightRayCount; ++r ) {
		const float3 baseDir = float3( kFibDirs[r] );
		const float3 omega = float3( baseDir.x * cosPhi - baseDir.y * sinPhi,
									 baseDir.x * sinPhi + baseDir.y * cosPhi, baseDir.z );
		const half3 omegaH = half3( omega );
		const bool3 activeAxis = ( abs( omega ) >= float3( 1e-6f ) );
		const float3 safeDir = select( float3( 1e-6f ), omega, activeAxis );
		const float3 invDir = float3( 1.0f ) / safeDir;
		const int3 step = int3( select( float3( -1.0f ), float3( 1.0f ), omega >= float3( 0.0f ) ) );
		const int3 posStepMask = max( step, int3( 0 ) );

		// Primary 2-cascade hierarchical DDA trace.
		VoxelCompactHit hit{ 0xFFFFFFFFu, maxTraceCm };
		float tCursor = 0.0f;
		for ( uint32_t c = 0u; c < kVoxelCascades; ++c ) {
			float exitT = tCursor;
			const VoxelCompactHit ch = voxelTraceSingleCascadeFast(
				probePosCm, omega, invDir, activeAxis, step, posStepMask, tCursor, maxTraceCm,
				params.cascades[c], brickTable, voxelPool, brickSummaries, tgBrickTable, tgOccMasks, exitT );
			if ( ch.cellIdx != 0xFFFFFFFFu ) {
				hit = ch;
				break;
			}
			tCursor = max( tCursor, exitT );
			if ( tCursor >= maxTraceCm )
				break;
		}

		half3 rayL;
		if ( hit.cellIdx == 0xFFFFFFFFu ) {
			if ( r < 32u ) {
				skyVisibleHits += 1.0h;
				bentNormalSum += omegaH;
				const float3 skyRgb =
					useSkyLut ? sampleSkyViewLUT( omega, skyViewLut )
							  : mix( params.skyHorizonColor.rgb, params.skyZenithColor.rgb,
									 sqrt( max( omega.z, 0.0f ) ) );
				rayL = half3( skyRgb * skyScale );
			} else {
				rayL = lowerGroundFallback;
			}
		} else {
			const VoxelCell cell = voxelPool[hit.cellIdx];
			const half3 albedo = half3( unpackVoxelRgba8( cell.albedoOpacity ).rgb );
			const float3 rawN = unpackVoxelNormal( cell.nx, cell.ny, cell.nz );
			const float nLen2 = dot( rawN, rawN );
			float3 surfN = ( nLen2 > 1e-4f ) ? ( rawN * rsqrt( nLen2 ) ) : -omega;
			if ( dot( surfN, -omega ) < 0.0f )
				surfN = -surfN;

			const float3 hitPosCm = probePosCm + omega * hit.distCm;
			const half ndotl = half( max( dot( surfN, sunDir ), 0.0f ) );
			half3 bounced = half3( 0.0h );

			if ( ndotl > 1e-4h && sunAboveHorizon ) {
				const half3 sunVis =
					voxelTraceShadowFast( hitPosCm + surfN * biasCm, sunDir, sunInvDir, sunActiveAxis, sunStep,
										  sunPosStepMask, shadowMaxCm, params.cascades, brickTable, voxelPool,
										  brickSummaries, tgBrickTable, tgOccMasks );
				bounced = ( albedo * half( kVoxInvPi ) ) * sunRadianceH * ( ndotl * sunVis );
			}

			if ( ( cell.translucencyStrength >> 24u ) > 5u && sunAboveHorizon ) {
				const half4 trStr = half4( unpackVoxelRgba8( cell.translucencyStrength ) );
				const half3 canopyVis =
					voxelTraceShadowFast( hitPosCm + sunDir * biasCm, sunDir, sunInvDir, sunActiveAxis, sunStep,
										  sunPosStepMask, shadowMaxCm, params.cascades, brickTable, voxelPool,
										  brickSummaries, tgBrickTable, tgOccMasks );
				const half transTerm = half( max( dot( -surfN, sunDir ), 0.0f ) * 0.65f + 0.35f );
				bounced +=
					trStr.rgb * ( trStr.a * half( kVoxInvPi ) ) * sunRadianceH * ( transTerm * canopyVis );
			}

			if ( isMultiBounce ) {
				const float3 hitUvw = saturate(
					( hitPosCm + surfN * ( pitchCm * 0.25f ) - params.probeOriginPitchCm.xyz ) * invProbeSpan );
				const half3 p0 = prevSh0.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pX = prevShX.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pY = prevShY.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pZ = prevShZ.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 nH = half3( surfN );
				const half3 prevIrrad = max( half3( 0.0h ), p0 + pX * nH.x + pY * nH.y + pZ * nH.z );
				bounced += albedo * multiBounceGainH * prevIrrad;
			} else {
				const half3 softSky = mix( half3( params.skyHorizonColor.rgb ),
										   half3( params.skyZenithColor.rgb ), saturate( half( surfN.z ) ) );
				bounced += albedo * softSky * softSkyGainH;
			}
			rayL = bounced;
		}

		sh0 += rayL * kSh0Scale;
		const half3 rayL1 = rayL * kSh1Scale;
		shX += rayL1 * omegaH.x;
		shY += rayL1 * omegaH.y;
		shZ += rayL1 * omegaH.z;
	}

	const half skyVis = saturate( skyVisibleHits * ( 1.0h / 32.0h ) );
	const float3 bentF = float3( bentNormalSum );
	const float bentLen2 = dot( bentF, bentF );
	const half3 bentNormal =
		( bentLen2 > 1e-8f ) ? half3( bentF * rsqrt( bentLen2 ) ) : half3( 0.0h, 0.0h, 1.0h );

	outSh0.write( half4( sh0, skyVis ), gid );
	outShX.write( half4( shX, bentNormal.x ), gid );
	outShY.write( half4( shY, bentNormal.y ), gid );
	outShZ.write( half4( shZ, bentNormal.z ), gid );
}

// ============================================================================
// High-Occupancy SIMD-Group Cooperative Relighting Kernel (1 SIMD-Group = 32
// threads per probe, 4 probes per 128-thread TG -> 512 TGs saturating all 40
// Apple M5 Max GPU cores! 2 rays/lane + 5-cycle hardware simd_sum reduction!)
// Dispatch: threadgroups = ((probeCount + 3) / 4, 1, 1), threadsPerTG = (128, 1, 1)
// ============================================================================
kernel void relightVoxelIrradianceCoop(
	texture2d<half, access::sample> skyViewLut [[texture( 0 )]],
	texture3d<half, access::sample> prevSh0 [[texture( 1 )]],
	texture3d<half, access::sample> prevShX [[texture( 2 )]],
	texture3d<half, access::sample> prevShY [[texture( 3 )]],
	texture3d<half, access::sample> prevShZ [[texture( 4 )]],
	texture3d<half, access::write> outSh0 [[texture( 5 )]],
	texture3d<half, access::write> outShX [[texture( 6 )]],
	texture3d<half, access::write> outShY [[texture( 7 )]],
	texture3d<half, access::write> outShZ [[texture( 8 )]], constant VoxelRelightParams& params [[buffer( 0 )]],
	const device uint32_t* brickTable [[buffer( 1 )]], const device VoxelCell* voxelPool [[buffer( 2 )]],
	const device VoxelBrickSummary* brickSummaries [[buffer( 3 )]], uint tgId [[threadgroup_position_in_grid]],
	uint lid [[thread_index_in_threadgroup]], uint simdLane [[thread_index_in_simdgroup]],
	uint simdGroup [[simdgroup_index_in_threadgroup]], uint tgSize [[threads_per_threadgroup]] ) {
	threadgroup uint32_t tgBrickTable[kTgBrickTableCap];
	threadgroup uint2 tgOccMasks[kTgOccMaskCap];

	const bool useSkyLut = ( params.rayConfig.w > 0.5f );
	const float skyScale = max( params.sunColor.w, 0.0f );
	const uint3 b0 = params.cascades[0].brickDimsOffset.xyz;
	const uint3 b1 = params.cascades[1].brickDimsOffset.xyz;
	const uint32_t totalTableEntries = min( max( params.cascades[0].brickDimsOffset.w + b0.x * b0.y * b0.z,
												 params.cascades[1].brickDimsOffset.w + b1.x * b1.y * b1.z ),
											kTgBrickTableCap );
	for ( uint32_t i = lid; i < totalTableEntries; i += tgSize ) {
		tgBrickTable[i] = brickTable[i];
	}
	const uint32_t totalBricks = min( max( params.cascades[0].poolMeta.x + params.cascades[0].poolMeta.y,
										   params.cascades[1].poolMeta.x + params.cascades[1].poolMeta.y ),
									  kTgOccMaskCap );
	for ( uint32_t i = lid; i < totalBricks; i += tgSize ) {
		const VoxelBrickSummary s = brickSummaries[i];
		tgOccMasks[i] = uint2( s.occMaskLo, s.occMaskHi );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint3 dims = params.probeDimsBounce.xyz;
	const uint32_t totalProbes = dims.x * dims.y * dims.z;
	const uint32_t probesPerTg = max( tgSize >> 5u, 1u );
	const uint32_t probeFlat = tgId * probesPerTg + simdGroup;
	if ( probeFlat >= totalProbes )
		return;

	const uint32_t px = probeFlat % dims.x;
	const uint32_t pyz = probeFlat / dims.x;
	const uint32_t py = pyz % dims.y;
	const uint32_t pz = pyz / dims.y;
	const uint3 probeCoord = uint3( px, py, pz );

	const float pitchCm = max( params.probeOriginPitchCm.w, 1.0f );
	const float3 probePosCm = params.probeOriginPitchCm.xyz + ( float3( probeCoord ) + 0.5f ) * pitchCm;
	const float rotPhi = voxelCranleyPattersonPhi( probeCoord );
	const float cosPhi = fast::cos( rotPhi );
	const float sinPhi = fast::sin( rotPhi );
	const float3 sunDir = normalize( params.sunDirIntensity.xyz );
	const bool3 sunActiveAxis = ( abs( sunDir ) >= float3( 1e-6f ) );
	const float3 sunSafeDir = select( float3( 1e-6f ), sunDir, sunActiveAxis );
	const float3 sunInvDir = float3( 1.0f ) / sunSafeDir;
	const int3 sunStep = int3( select( float3( -1.0f ), float3( 1.0f ), sunDir >= float3( 0.0f ) ) );
	const int3 sunPosStepMask = max( sunStep, int3( 0 ) );

	const half3 sunRadianceH = half3( params.sunColor.rgb * params.sunDirIntensity.w );
	const float maxTraceCm = max( params.rayConfig.x, pitchCm * 4.0f );
	const float shadowMaxCm = max( params.rayConfig.y, maxTraceCm );
	const float biasCm = max( params.rayConfig.z, 1.0f ) * max( params.cascades[0].originVoxelSizeCm.w, 10.0f );
	const bool isMultiBounce = ( params.probeDimsBounce.w > 0u );
	const bool sunAboveHorizon = ( sunDir.z > -0.05f );

	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float3 invProbeSpan = 1.0f / max( float3( dims ) * pitchCm, float3( 1.0f ) );
	const half3 lowerGroundFallback =
		half3( params.groundColorTime.rgb *
			   ( 0.5f * ( params.skyHorizonColor.rgb + params.skyZenithColor.rgb ) * skyScale +
				 ( params.sunColor.rgb * params.sunDirIntensity.w ) * ( max( sunDir.z, 0.0f ) * kVoxInvPi ) ) );
	const half multiBounceGainH = half( max( params.skyHorizonColor.w, 0.5f ) * kVoxInvPi );
	const half softSkyGainH = half( kVoxInvPi * skyScale * 0.25f );
	constexpr half kSh0Scale = half( kVoxPi / float( kRelightRayCount ) );
	constexpr half kSh1Scale = half( kVoxTwoPi / float( kRelightRayCount ) );

	float3 sh0Acc = float3( 0.0f );
	float3 shXAcc = float3( 0.0f );
	float3 shYAcc = float3( 0.0f );
	float3 shZAcc = float3( 0.0f );
	float skyHitAcc = 0.0f;
	float3 bentAcc = float3( 0.0f );

	// Each SIMD lane traces exactly 2 rays: upper hemisphere (simdLane) + lower hemisphere (simdLane + 32)!
	for ( uint32_t halfPass = 0u; halfPass < 2u; ++halfPass ) {
		const uint32_t r = simdLane + ( halfPass << 5u );
		const float3 baseDir = float3( kFibDirs[r] );
		const float3 omega = float3( baseDir.x * cosPhi - baseDir.y * sinPhi,
									 baseDir.x * sinPhi + baseDir.y * cosPhi, baseDir.z );
		const bool3 activeAxis = ( abs( omega ) >= float3( 1e-6f ) );
		const float3 safeDir = select( float3( 1e-6f ), omega, activeAxis );
		const float3 invDir = float3( 1.0f ) / safeDir;
		const int3 step = int3( select( float3( -1.0f ), float3( 1.0f ), omega >= float3( 0.0f ) ) );
		const int3 posStepMask = max( step, int3( 0 ) );

		VoxelCompactHit hit{ 0xFFFFFFFFu, maxTraceCm };
		float tCursor = 0.0f;
		for ( uint32_t c = 0u; c < kVoxelCascades; ++c ) {
			float exitT = tCursor;
			const VoxelCompactHit ch = voxelTraceSingleCascadeFast(
				probePosCm, omega, invDir, activeAxis, step, posStepMask, tCursor, maxTraceCm,
				params.cascades[c], brickTable, voxelPool, brickSummaries, tgBrickTable, tgOccMasks, exitT );
			if ( ch.cellIdx != 0xFFFFFFFFu ) {
				hit = ch;
				break;
			}
			tCursor = max( tCursor, exitT );
			if ( tCursor >= maxTraceCm )
				break;
		}

		half3 rayL;
		if ( hit.cellIdx == 0xFFFFFFFFu ) {
			if ( halfPass == 0u ) {
				skyHitAcc += 1.0f;
				bentAcc += omega;
				const float3 skyRgb =
					useSkyLut ? sampleSkyViewLUT( omega, skyViewLut )
							  : mix( params.skyHorizonColor.rgb, params.skyZenithColor.rgb,
									 sqrt( max( omega.z, 0.0f ) ) );
				rayL = half3( skyRgb * skyScale );
			} else {
				rayL = lowerGroundFallback;
			}
		} else {
			const VoxelCell cell = voxelPool[hit.cellIdx];
			const half3 albedo = half3( unpackVoxelRgba8( cell.albedoOpacity ).rgb );
			const float3 rawN = unpackVoxelNormal( cell.nx, cell.ny, cell.nz );
			const float nLen2 = dot( rawN, rawN );
			float3 surfN = ( nLen2 > 1e-4f ) ? ( rawN * rsqrt( nLen2 ) ) : -omega;
			if ( dot( surfN, -omega ) < 0.0f )
				surfN = -surfN;

			const float3 hitPosCm = probePosCm + omega * hit.distCm;
			const half ndotl = half( max( dot( surfN, sunDir ), 0.0f ) );
			half3 bounced = half3( 0.0h );

			if ( ndotl > 1e-4h && sunAboveHorizon ) {
				const half3 sunVis =
					voxelTraceShadowFast( hitPosCm + surfN * biasCm, sunDir, sunInvDir, sunActiveAxis, sunStep,
										  sunPosStepMask, shadowMaxCm, params.cascades, brickTable, voxelPool,
										  brickSummaries, tgBrickTable, tgOccMasks );
				bounced = ( albedo * half( kVoxInvPi ) ) * sunRadianceH * ( ndotl * sunVis );
			}
			if ( ( cell.translucencyStrength >> 24u ) > 5u && sunAboveHorizon ) {
				const half4 trStr = half4( unpackVoxelRgba8( cell.translucencyStrength ) );
				const half3 canopyVis =
					voxelTraceShadowFast( hitPosCm + sunDir * biasCm, sunDir, sunInvDir, sunActiveAxis, sunStep,
										  sunPosStepMask, shadowMaxCm, params.cascades, brickTable, voxelPool,
										  brickSummaries, tgBrickTable, tgOccMasks );
				const half transTerm = half( max( dot( -surfN, sunDir ), 0.0f ) * 0.65f + 0.35f );
				bounced +=
					trStr.rgb * ( trStr.a * half( kVoxInvPi ) ) * sunRadianceH * ( transTerm * canopyVis );
			}
			if ( isMultiBounce ) {
				const float3 hitUvw = saturate(
					( hitPosCm + surfN * ( pitchCm * 0.25f ) - params.probeOriginPitchCm.xyz ) * invProbeSpan );
				const half3 p0 = prevSh0.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pX = prevShX.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pY = prevShY.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 pZ = prevShZ.sample( clampLin, hitUvw, level( 0.0f ) ).rgb;
				const half3 nH = half3( surfN );
				const half3 prevIrrad = max( half3( 0.0h ), p0 + pX * nH.x + pY * nH.y + pZ * nH.z );
				bounced += albedo * multiBounceGainH * prevIrrad;
			} else {
				const half3 softSky = mix( half3( params.skyHorizonColor.rgb ),
										   half3( params.skyZenithColor.rgb ), saturate( half( surfN.z ) ) );
				bounced += albedo * softSky * softSkyGainH;
			}
			rayL = bounced;
		}

		const float3 rayF = float3( rayL );
		sh0Acc += rayF * float( kSh0Scale );
		const float3 rayF1 = rayF * float( kSh1Scale );
		shXAcc += rayF1 * omega.x;
		shYAcc += rayF1 * omega.y;
		shZAcc += rayF1 * omega.z;
	}

	// Lock-free 5-cycle hardware SIMD-group reduction across all 32 lanes (64 rays)!
	sh0Acc = float3( simd_sum( sh0Acc.x ), simd_sum( sh0Acc.y ), simd_sum( sh0Acc.z ) );
	shXAcc = float3( simd_sum( shXAcc.x ), simd_sum( shXAcc.y ), simd_sum( shXAcc.z ) );
	shYAcc = float3( simd_sum( shYAcc.x ), simd_sum( shYAcc.y ), simd_sum( shYAcc.z ) );
	shZAcc = float3( simd_sum( shZAcc.x ), simd_sum( shZAcc.y ), simd_sum( shZAcc.z ) );
	skyHitAcc = simd_sum( skyHitAcc );
	bentAcc = float3( simd_sum( bentAcc.x ), simd_sum( bentAcc.y ), simd_sum( bentAcc.z ) );

	if ( simdLane == 0u ) {
		const half skyVis = saturate( half( skyHitAcc * ( 1.0f / 32.0f ) ) );
		const float bentLen2 = dot( bentAcc, bentAcc );
		const half3 bentNormal =
			( bentLen2 > 1e-8f ) ? half3( bentAcc * rsqrt( bentLen2 ) ) : half3( 0.0h, 0.0h, 1.0h );
		outSh0.write( half4( half3( sh0Acc ), skyVis ), probeCoord );
		outShX.write( half4( half3( shXAcc ), bentNormal.x ), probeCoord );
		outShY.write( half4( half3( shYAcc ), bentNormal.y ), probeCoord );
		outShZ.write( half4( half3( shZAcc ), bentNormal.z ), probeCoord );
	}
}

// ============================================================================
// Runtime Unified Time-of-Day Sampling & Glossy Voxel Cone Fallback Kernel
// ============================================================================

kernel void evaluateIrradianceToDBatch( texture3d<half, access::sample> dawnSh0 [[texture( 0 )]],
										texture3d<half, access::sample> dawnShX [[texture( 1 )]],
										texture3d<half, access::sample> dawnShY [[texture( 2 )]],
										texture3d<half, access::sample> dawnShZ [[texture( 3 )]],
										texture3d<half, access::sample> noonSh0 [[texture( 4 )]],
										texture3d<half, access::sample> noonShX [[texture( 5 )]],
										texture3d<half, access::sample> noonShY [[texture( 6 )]],
										texture3d<half, access::sample> noonShZ [[texture( 7 )]],
										texture3d<half, access::sample> duskSh0 [[texture( 8 )]],
										texture3d<half, access::sample> duskShX [[texture( 9 )]],
										texture3d<half, access::sample> duskShY [[texture( 10 )]],
										texture3d<half, access::sample> duskShZ [[texture( 11 )]],
										texture3d<half, access::sample> nightSh0 [[texture( 12 )]],
										texture3d<half, access::sample> nightShX [[texture( 13 )]],
										texture3d<half, access::sample> nightShY [[texture( 14 )]],
										texture3d<half, access::sample> nightShZ [[texture( 15 )]],
										texture2d<half, access::sample> skyViewLut [[texture( 16 )]],
										constant IrradianceSampleParams& params [[buffer( 0 )]],
										const device IrradianceQuery* queries [[buffer( 1 )]],
										device IrradianceSampleOut* outSamples [[buffer( 2 )]],
										constant uint32_t& queryCount [[buffer( 3 )]],
										const device uint32_t* brickTable [[buffer( 4 )]],
										const device VoxelCell* voxelPool [[buffer( 5 )]],
										const device VoxelBrickSummary* brickSummaries [[buffer( 6 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const IrradianceQuery q = queries[gid];
	const float todHours = ( q.worldPosTime.w >= 0.0f ) ? q.worldPosTime.w : params.timeWeather.x;
	const float3 n = voxelSafeNormalize3( q.normalRough.xyz );

	const SampledShIrradiance diff = sampleIrradianceToD(
		q.worldPosTime.xyz, n, todHours, params, dawnSh0, dawnShX, dawnShY, dawnShZ, noonSh0, noonShX, noonShY,
		noonShZ, duskSh0, duskShX, duskShY, duskShZ, nightSh0, nightShX, nightShY, nightShZ );

	float4 glossy = float4( 0.0f );
	if ( q.viewDirFlags.w > 0.5f ) {
		const float3 vDir = voxelSafeNormalize3( q.viewDirFlags.xyz, float3( 1.0f, 0.0f, 0.0f ) );
		const float3 reflDir = reflect( -vDir, n );
		glossy = traceGlossyVoxelCone( q.worldPosTime.xyz + n * 15.0f, reflDir, saturate( q.normalRough.w ),
									   diff.diffuseIrradiance, params, brickTable, voxelPool, brickSummaries,
									   skyViewLut );
	}

	IrradianceSampleOut outR;
	outR.diffuseIrradVis = float4( diff.diffuseIrradiance, diff.skyVisibility );
	outR.bentNormalBlend = float4( diff.bentNormal, diff.blendWeight );
	outR.glossyRadianceAlpha = glossy;
	outSamples[gid] = outR;
}
