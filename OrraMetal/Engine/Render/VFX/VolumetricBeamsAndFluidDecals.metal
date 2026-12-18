// Metal 3.1 compute kernels for VolumetricBeamsAndFluidDecals:
//   1. vfxEvalBeamsAndLightningKernel   : Analytical volumetric capsule/cone scattering + fractal lightning
//   glow
//   2. vfxEvalForcefieldsKernel         : Hex-lattice Fresnel shield + expanding damped ripples + crack flicker
//   3. vfxProjectFluidDecalsKernel      : OBB-projected persistent decals with normal cutoff & LiquidSpecies
//   aging
//   4. vfxEvalShockwaveAndHeatHazeKernel: Friedlander blast UV refraction + buoyant convective thermal heat
//   haze

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

#ifndef ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED
#include "Engine/Core/PhysicalFieldBus.h"
#endif

#ifndef ORRA_RENDER_VFX_VOLUMETRIC_BEAMS_AND_FLUID_DECALS_H
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.h"
#endif

using namespace metal;
using namespace engine::render::vfx;

namespace vbfd_metal {

inline float sanitizeFinite( float x ) {
	return isfinite( x ) ? x : 0.0f;
}

inline float2 sanitizeFinite2( float2 v ) {
	return float2( sanitizeFinite( v.x ), sanitizeFinite( v.y ) );
}

inline float3 sanitizeFinite3( float3 v ) {
	return float3( sanitizeFinite( v.x ), sanitizeFinite( v.y ), sanitizeFinite( v.z ) );
}

inline float3 makeCameraRayDir( uint2 gid, constant VfxFrameUniforms& u ) {
	const float w = max( float( u.dimsAndFlags.x ), 1.0f );
	const float h = max( float( u.dimsAndFlags.y ), 1.0f );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( w, h );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float tanHalfFov = u.camPosAndTanFov.w;
	const float aspect = u.camForwardAsp.w;
	return normalize( u.camForwardAsp.xyz + u.camRightTime.xyz * ( ndc.x * aspect * tanHalfFov ) +
					  u.camUpMaxDist.xyz * ( ndc.y * tanHalfFov ) );
}

inline float hash21( float2 p, uint32_t seed ) {
	const float2 q = fract( p * float2( 123.34f, 456.21f ) + float( seed & 0xFFFFu ) * 0.0137f );
	const float d = dot( q, q + 45.32f );
	return fract( ( q.x + d ) * ( q.y + d ) );
}

inline float valueNoise2D( float2 p, uint32_t seed ) {
	const float2 i = floor( p );
	const float2 f = p - i;
	const float2 u = f * f * ( 3.0f - 2.0f * f );
	const float a = hash21( i + float2( 0.0f, 0.0f ), seed );
	const float b = hash21( i + float2( 1.0f, 0.0f ), seed );
	const float c = hash21( i + float2( 0.0f, 1.0f ), seed );
	const float d = hash21( i + float2( 1.0f, 1.0f ), seed );
	return mix( mix( a, b, u.x ), mix( c, d, u.x ), u.y );
}

inline float fbm2D( float2 p, uint32_t seed ) {
	float sum = 0.0f;
	float amp = 0.5f;
	float2 q = p;
	for ( uint32_t octave = 0u; octave < 3u; ++octave ) {
		sum += amp * valueNoise2D( q, seed + octave * 31u );
		q = q * 2.03f + float2( 13.7f, 7.3f );
		amp *= 0.5f;
	}
	return sum;
}

inline float hash31( float3 p, uint32_t seed ) {
	const float3 q = fract( p * float3( 0.1031f, 0.1030f, 0.0973f ) + float( seed & 0xFFFFu ) * 0.0073f );
	const float d = dot( q, q.yzx + 33.33f );
	return fract( ( q.x + q.y + d ) * ( q.z + d ) );
}

inline float valueNoise3D( float3 p, uint32_t seed ) {
	const float3 i = floor( p );
	const float3 f = p - i;
	const float3 u = f * f * ( 3.0f - 2.0f * f );
	const float n000 = hash31( i + float3( 0.0f, 0.0f, 0.0f ), seed );
	const float n100 = hash31( i + float3( 1.0f, 0.0f, 0.0f ), seed );
	const float n010 = hash31( i + float3( 0.0f, 1.0f, 0.0f ), seed );
	const float n110 = hash31( i + float3( 1.0f, 1.0f, 0.0f ), seed );
	const float n001 = hash31( i + float3( 0.0f, 0.0f, 1.0f ), seed );
	const float n101 = hash31( i + float3( 1.0f, 0.0f, 1.0f ), seed );
	const float n011 = hash31( i + float3( 0.0f, 1.0f, 1.0f ), seed );
	const float n111 = hash31( i + float3( 1.0f, 1.0f, 1.0f ), seed );
	const float nx00 = mix( n000, n100, u.x );
	const float nx10 = mix( n010, n110, u.x );
	const float nx01 = mix( n001, n101, u.x );
	const float nx11 = mix( n011, n111, u.x );
	const float nxy0 = mix( nx00, nx10, u.y );
	const float nxy1 = mix( nx01, nx11, u.y );
	return mix( nxy0, nxy1, u.z );
}

// Analytical closest squared distance between camera ray (O, D) on [0, maxRayT] and line segment (A, B).
inline float raySegmentMinDistSq( float3 rayOrigin, float3 rayDir, float maxRayT, float3 segA, float3 segB ) {
	const float3 ab = segB - segA;
	const float segLenSq = dot( ab, ab );
	if ( segLenSq <= 1e-10f ) {
		const float t = clamp( dot( segA - rayOrigin, rayDir ), 0.0f, maxRayT );
		const float3 diff = ( rayOrigin + rayDir * t ) - segA;
		return dot( diff, diff );
	}
	const float segLen = sqrt( segLenSq );
	const float3 axis = ab / segLen;
	const float3 w0 = rayOrigin - segA;
	const float bDot = dot( rayDir, axis );
	const float dDot = dot( rayDir, w0 );
	const float eDot = dot( axis, w0 );
	const float denom = 1.0f - bDot * bDot;
	float u = ( denom > 1e-5f ) ? ( ( eDot - bDot * dDot ) / denom ) : eDot;
	u = clamp( u, 0.0f, segLen );
	const float3 segPt0 = segA + axis * u;
	const float tRay = clamp( dot( segPt0 - rayOrigin, rayDir ), 0.0f, maxRayT );
	const float3 rayPt = rayOrigin + rayDir * tRay;
	const float uRefined = clamp( dot( rayPt - segA, axis ), 0.0f, segLen );
	const float3 segPt = segA + axis * uRefined;
	const float3 diff = rayPt - segPt;
	return dot( diff, diff );
}

// Pinch-free dominant-axis cube-face UV projection on unit sphere.
inline float2 sphereCubeFaceUv( float3 n ) {
	const float3 an = abs( n );
	if ( an.x >= an.y && an.x >= an.z ) {
		return float2( n.y, n.z ) / max( an.x, 1e-4f );
	}
	if ( an.y >= an.x && an.y >= an.z ) {
		return float2( n.x, n.z ) / max( an.y, 1e-4f );
	}
	return float2( n.x, n.y ) / max( an.z, 1e-4f );
}

// Exact pointy-top hexagonal lattice distance field: returns (edgeDist [0..0.5], cellIdX, cellIdY).
inline float3 evalHexLattice( float2 p ) {
	const float2 s = float2( 1.0f, 1.7320508f );
	const float2 h = 0.5f * s;
	const float2 a = p - s * floor( p / s ) - h;
	const float2 pShift = p - h;
	const float2 b = pShift - s * floor( pShift / s ) - h;
	const float2 gv = ( dot( a, a ) < dot( b, b ) ) ? a : b;
	const float2 cid = p - gv;
	const float2 ag = abs( gv );
	const float dCenter = max( dot( ag, normalize( s ) ), ag.x );
	const float edgeDist = max( 0.5f - dCenter, 0.0f );
	return float3( edgeDist, cid.x, cid.y );
}

// Procedural footprint silhouette mask in decal local XY [-1, 1]^2 (heel + arch + forefoot + tread).
inline float evalFootprintMask( float2 localXy, float edgeSoftness ) {
	const float2 heelP = ( localXy - float2( 0.0f, -0.46f ) ) / float2( 0.34f, 0.30f );
	const float dHeel = length( heelP );
	const float2 ballP = ( localXy - float2( 0.03f, 0.28f ) ) / float2( 0.42f, 0.44f );
	const float dBall = length( ballP );
	const float2 archP = ( localXy - float2( -0.04f, -0.10f ) ) / float2( 0.24f, 0.30f );
	const float dArch = length( archP );
	const float dMin = min( min( dHeel, dBall ), dArch );
	const float outerEdge = clamp( 1.0f - edgeSoftness, 0.1f, 0.995f );
	const float silhouette = 1.0f - smoothstep( outerEdge, 1.0f, dMin );
	const float tread = 0.78f + 0.22f * sin( localXy.y * 28.0f );
	return clamp( silhouette * tread, 0.0f, 1.0f );
}

// Bilinear sampler for linear sceneColorIn buffer with clamped UV boundaries.
inline float4 sampleSceneColorBilinear( device const float4* sceneColorIn, float2 uv, uint32_t width,
										uint32_t height ) {
	const float2 clampedUv = clamp( uv, float2( 0.0f ), float2( 1.0f ) );
	const float fx = clampedUv.x * float( width ) - 0.5f;
	const float fy = clampedUv.y * float( height ) - 0.5f;
	const int x0 = clamp( int( floor( fx ) ), 0, int( width ) - 1 );
	const int y0 = clamp( int( floor( fy ) ), 0, int( height ) - 1 );
	const int x1 = min( x0 + 1, int( width ) - 1 );
	const int y1 = min( y0 + 1, int( height ) - 1 );
	const float tx = clamp( fx - float( x0 ), 0.0f, 1.0f );
	const float ty = clamp( fy - float( y0 ), 0.0f, 1.0f );

	const float4 c00 = sceneColorIn[uint32_t( y0 ) * width + uint32_t( x0 )];
	const float4 c10 = sceneColorIn[uint32_t( y0 ) * width + uint32_t( x1 )];
	const float4 c01 = sceneColorIn[uint32_t( y1 ) * width + uint32_t( x0 )];
	const float4 c11 = sceneColorIn[uint32_t( y1 ) * width + uint32_t( x1 )];
	return mix( mix( c00, c10, tx ), mix( c01, c11, tx ), ty );
}

// ============================================================================
// Conservative 16x16 Screen-Tile Frustum & World-AABB Culling Helpers
// ============================================================================
struct TileFrustum {
	float3 nLeft;
	float3 nRight;
	float3 nBottom;
	float3 nTop;
	float3 nNear;
	float tileMaxT;
	bool hasNear;
};

inline float3 makeInwardPlaneNormal( float3 edgeA, float3 edgeB, float3 interiorDir ) {
	float3 n = cross( edgeA, edgeB );
	const float lenSq = dot( n, n );
	if ( lenSq <= 1e-12f || !isfinite( lenSq ) ) {
		return float3( 0.0f );
	}
	n *= rsqrt( lenSq );
	if ( dot( n, interiorDir ) < 0.0f ) {
		n = -n;
	}
	return n;
}

inline TileFrustum buildTileFrustum( uint2 tgid, constant VfxFrameUniforms& u, float tileMaxT ) {
	const uint32_t width = max( u.dimsAndFlags.x, 1u );
	const uint32_t height = max( u.dimsAndFlags.y, 1u );
	const float w = float( width );
	const float h = float( height );

	const uint32_t xMin = min( tgid.x * kVfxTileSize, width - 1u );
	const uint32_t xMax = min( xMin + kVfxTileSize - 1u, width - 1u );
	const uint32_t yMin = min( tgid.y * kVfxTileSize, height - 1u );
	const uint32_t yMax = min( yMin + kVfxTileSize - 1u, height - 1u );

	const float tanY = u.camPosAndTanFov.w;
	const float tanX = u.camForwardAsp.w * tanY;
	const float u0 = ( ( float( xMin ) / w ) * 2.0f - 1.0f ) * tanX;
	const float u1 = ( ( float( xMax + 1u ) / w ) * 2.0f - 1.0f ) * tanX;
	const float v1 = ( 1.0f - ( float( yMin ) / h ) * 2.0f ) * tanY;
	const float v0 = ( 1.0f - ( float( yMax + 1u ) / h ) * 2.0f ) * tanY;

	const float3 F = u.camForwardAsp.xyz;
	const float3 R = u.camRightTime.xyz;
	const float3 U = u.camUpMaxDist.xyz;

	const float3 cBL = F + R * u0 + U * v0;
	const float3 cBR = F + R * u1 + U * v0;
	const float3 cTL = F + R * u0 + U * v1;
	const float3 cTR = F + R * u1 + U * v1;
	const float3 cMid = F + R * ( 0.5f * ( u0 + u1 ) ) + U * ( 0.5f * ( v0 + v1 ) );

	TileFrustum fr;
	fr.nLeft = makeInwardPlaneNormal( cTL, cBL, cMid );
	fr.nRight = makeInwardPlaneNormal( cBR, cTR, cMid );
	fr.nBottom = makeInwardPlaneNormal( cBL, cBR, cMid );
	fr.nTop = makeInwardPlaneNormal( cTR, cTL, cMid );
	fr.tileMaxT = max( tileMaxT, 0.0f );

	const float midLenSq = dot( cMid, cMid );
	if ( midLenSq > 1e-12f && isfinite( midLenSq ) ) {
		fr.nNear = cMid * rsqrt( midLenSq );
		const float minCos =
			min( min( dot( normalize( cBL ), fr.nNear ), dot( normalize( cBR ), fr.nNear ) ),
				 min( dot( normalize( cTL ), fr.nNear ), dot( normalize( cTR ), fr.nNear ) ) );
		fr.hasNear = isfinite( minCos ) && ( minCos > 1e-3f );
	} else {
		fr.nNear = float3( 0.0f );
		fr.hasNear = false;
	}
	return fr;
}

inline bool frustumIntersectsSphere( TileFrustum fr, float3 relCenter, float rad, bool checkFar ) {
	const float r = max( rad, 0.0f ) * 1.002f + 1e-3f;
	if ( dot( relCenter, fr.nLeft ) < -r ) {
		return false;
	}
	if ( dot( relCenter, fr.nRight ) < -r ) {
		return false;
	}
	if ( dot( relCenter, fr.nBottom ) < -r ) {
		return false;
	}
	if ( dot( relCenter, fr.nTop ) < -r ) {
		return false;
	}
	if ( fr.hasNear ) {
		const float dNear = dot( relCenter, fr.nNear );
		if ( dNear < -r ) {
			return false;
		}
		if ( checkFar && dNear > fr.tileMaxT + r ) {
			return false;
		}
	}
	return true;
}

inline bool frustumIntersectsTaperedCapsule( TileFrustum fr, float3 relA, float radA, float3 relB, float radB,
											 bool checkFar ) {
	const float rA = max( radA, 0.0f ) * 1.002f + 1e-3f;
	const float rB = max( radB, 0.0f ) * 1.002f + 1e-3f;
	if ( dot( relA, fr.nLeft ) < -rA && dot( relB, fr.nLeft ) < -rB ) {
		return false;
	}
	if ( dot( relA, fr.nRight ) < -rA && dot( relB, fr.nRight ) < -rB ) {
		return false;
	}
	if ( dot( relA, fr.nBottom ) < -rA && dot( relB, fr.nBottom ) < -rB ) {
		return false;
	}
	if ( dot( relA, fr.nTop ) < -rA && dot( relB, fr.nTop ) < -rB ) {
		return false;
	}
	if ( fr.hasNear ) {
		const float dA = dot( relA, fr.nNear );
		const float dB = dot( relB, fr.nNear );
		if ( dA < -rA && dB < -rB ) {
			return false;
		}
		if ( checkFar && dA > fr.tileMaxT + rA && dB > fr.tileMaxT + rB ) {
			return false;
		}
	}
	return true;
}

inline bool decalIntersectsTileAabb( ProjectedDecalGpu d, float3 tileCenter, float3 tileHalf, float3 tMin,
									 float3 tMax ) {
	if ( ( d.flags & kDecalFlagActive ) == 0u || d.baseColorAndOpacity.w <= 0.0f ) {
		return false;
	}
	const float invX = abs( d.rightAndInvHalfX.w );
	const float invY = abs( d.forwardAndInvHalfY.w );
	const float invZ = abs( d.projNormalAndInvHalfZ.w );
	if ( !isfinite( invX ) || !isfinite( invY ) || !isfinite( invZ ) || invX <= 1e-6f || invY <= 1e-6f ||
		 invZ <= 1e-6f || !all( isfinite( d.centerAndAgeSec.xyz ) ) ) {
		return true;
	}
	const float3 axR = d.rightAndInvHalfX.xyz;
	const float3 axF = d.forwardAndInvHalfY.xyz;
	const float3 axN = d.projNormalAndInvHalfZ.xyz;
	if ( !all( isfinite( axR ) ) || !all( isfinite( axF ) ) || !all( isfinite( axN ) ) ) {
		return true;
	}
	// Exact OBB local-axis SAT checks against tile world AABB (zero false negatives).
	const float3 relC = tileCenter - d.centerAndAgeSec.xyz;
	if ( ( abs( dot( relC, axR ) ) - dot( tileHalf, abs( axR ) ) ) * invX > 1.001f ) {
		return false;
	}
	if ( ( abs( dot( relC, axF ) ) - dot( tileHalf, abs( axF ) ) ) * invY > 1.001f ) {
		return false;
	}
	if ( ( abs( dot( relC, axN ) ) - dot( tileHalf, abs( axN ) ) ) * invZ > 1.001f ) {
		return false;
	}
	// Tight world-axis AABB overlap test.
	const float hx = 1.0f / invX;
	const float hy = 1.0f / invY;
	const float hz = 1.0f / invZ;
	const float3 ext = ( abs( axR ) * hx + abs( axF ) * hy + abs( axN ) * hz ) * 1.001f;
	const float3 dMin = d.centerAndAgeSec.xyz - ext;
	const float3 dMax = d.centerAndAgeSec.xyz + ext;
	if ( any( dMax < tMin ) || any( dMin > tMax ) ) {
		return false;
	}
	return true;
}

} // namespace vbfd_metal

// ============================================================================
// 1A. 16x16 Screen-Tile Culling: Volumetric Beams & Branched Fractal Lightning
// ============================================================================
kernel void vfxCullBeamsAndLightningTilesKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const VolumetricBeamGpu* beams [[buffer( 1 )]],
	device const LightningSegmentGpu* lightning [[buffer( 2 )]], device const float* sceneDepthM [[buffer( 3 )]],
	device uint2* tileCounts [[buffer( 4 )]], device uint16_t* tileIndicesA [[buffer( 5 )]],
	device uint16_t* tileIndicesB [[buffer( 6 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], uint simdSize [[threads_per_simdgroup]] ) {
	threadgroup float tgMaxDepthSg[16];
	threadgroup uint32_t tgSimdCnt[16];
	threadgroup uint32_t tgSimdOver[16];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const uint32_t numSg = min( simdGroupCount, 16u );
	const uint32_t batchStride = max( simdGroupCount * simdSize, 1u );
	const uint32_t linearLane = simdGroup * simdSize + simdLane;
	const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
	const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
	const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;

	float tileMaxT = u.camUpMaxDist.w;
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagUseDepthOcclusion ) != 0u ) {
		float pxMaxT = 0.0f;
		if ( gid.x < width && gid.y < height ) {
			pxMaxT = u.camUpMaxDist.w;
			const float zScene = sceneDepthM[gid.y * width + gid.x];
			if ( isfinite( zScene ) && zScene > 0.0f ) {
				pxMaxT = min( pxMaxT, zScene );
			}
		}
		const float sgMax = simd_max( pxMaxT );
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgMaxDepthSg[simdGroup] = sgMax;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		tileMaxT = 0.0f;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			tileMaxT = max( tileMaxT, tgMaxDepthSg[s] );
		}
	}

	const vbfd_metal::TileFrustum fr = vbfd_metal::buildTileFrustum( tgid, u, tileMaxT );
	const float3 camPos = u.camPosAndTanFov.xyz;

	// Cull Volumetric Beams (List A) in strictly ascending index order.
	const uint32_t beamCount = u.countsA.x;
	uint32_t beamOutCnt = 0u;
	bool beamOverflow = false;
	for ( uint32_t base = 0u; base < beamCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < beamCount ) {
			const VolumetricBeamGpu b = beams[idx];
			if ( b.colorAndIntensity.w > 0.0f ) {
				const float haloScale = max( b.scatterParams.x, 1.0f );
				const float rA = 4.0f * max( b.startPosAndStartRadius.w, 1e-4f ) * haloScale;
				const float rB = 4.0f * max( b.endPosAndEndRadius.w, 1e-4f ) * haloScale;
				hit = vbfd_metal::frustumIntersectsTaperedCapsule( fr, b.startPosAndStartRadius.xyz - camPos, rA,
																   b.endPosAndEndRadius.xyz - camPos, rB, true );
			}
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( beamOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			beamOverflow = true;
			break;
		}
		if ( hit ) {
			tileIndicesA[tileBase + beamOutCnt + sgBase + laneOff] = uint16_t( idx );
		}
		beamOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Cull Branched Fractal Lightning Segments (List B) in strictly ascending index order.
	const uint32_t lightCount = u.countsA.y;
	uint32_t lightOutCnt = 0u;
	bool lightOverflow = false;
	for ( uint32_t base = 0u; base < lightCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < lightCount ) {
			const LightningSegmentGpu seg = lightning[idx];
			if ( ( seg.flags & kLightningFlagActive ) != 0u && seg.endPosAndIntensity.w > 0.0f ) {
				const float rSeg = 24.0f * max( seg.startPosAndRadius.w, 1e-4f );
				hit = vbfd_metal::frustumIntersectsTaperedCapsule(
					fr, seg.startPosAndRadius.xyz - camPos, rSeg, seg.endPosAndIntensity.xyz - camPos, rSeg,
					true );
			}
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( lightOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			lightOverflow = true;
			break;
		}
		if ( hit ) {
			tileIndicesB[tileBase + lightOutCnt + sgBase + laneOff] = uint16_t( idx );
		}
		lightOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( tid == 0u ) {
		tileCounts[tileIdx] = uint2( beamOutCnt | ( beamOverflow ? kVfxTileOverflowBit : 0u ),
									 lightOutCnt | ( lightOverflow ? kVfxTileOverflowBit : 0u ) );
	}
}

// ============================================================================
// 1B. Analytical Volumetric Capsule/Cone Beams & Branched Fractal Lightning
// ============================================================================
kernel void vfxEvalBeamsAndLightningKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const VolumetricBeamGpu* beams [[buffer( 1 )]],
	device const LightningSegmentGpu* lightning [[buffer( 2 )]], device const float* sceneDepthM [[buffer( 3 )]],
	device float4* outHdrBuffer [[buffer( 4 )]], device const uint2* tileCounts [[buffer( 5 )]],
	device const uint16_t* tileIndicesA [[buffer( 6 )]], device const uint16_t* tileIndicesB [[buffer( 7 )]],
	texture2d<float, access::write> outHdrTex [[texture( 0 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint16_t tgBeamIdx[kVfxTileMaxIndices];
	threadgroup uint16_t tgLightIdx[kVfxTileMaxIndices];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const bool inBounds = ( gid.x < width && gid.y < height );
	const uint32_t beamCount = u.countsA.x;
	const uint32_t lightCount = u.countsA.y;

	uint32_t tileBeamCnt = 0u;
	bool tileBeamOverflow = false;
	uint32_t tileLightCnt = 0u;
	bool tileLightOverflow = false;

	if ( beamCount > 0u || lightCount > 0u ) {
		const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
		const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
		const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;
		const uint2 rawCnt = tileCounts[tileIdx];
		tileBeamOverflow = ( ( rawCnt.x & kVfxTileOverflowBit ) != 0u );
		tileBeamCnt = min( rawCnt.x & kVfxTileCountMask, kVfxTileMaxIndices );
		tileLightOverflow = ( ( rawCnt.y & kVfxTileOverflowBit ) != 0u );
		tileLightCnt = min( rawCnt.y & kVfxTileCountMask, kVfxTileMaxIndices );

		if ( !tileBeamOverflow && tid < tileBeamCnt ) {
			tgBeamIdx[tid] = tileIndicesA[tileBase + tid];
		}
		if ( !tileLightOverflow && tid < tileLightCnt ) {
			tgLightIdx[tid] = tileIndicesB[tileBase + tid];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}

	const uint32_t pxIdx = gid.y * width + gid.x;
	const float3 rayOrigin = u.camPosAndTanFov.xyz;
	const float3 rayDir = vbfd_metal::makeCameraRayDir( gid, u );

	float maxRayT = u.camUpMaxDist.w;
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagUseDepthOcclusion ) != 0u ) {
		const float zScene = sceneDepthM[pxIdx];
		if ( isfinite( zScene ) && zScene > 0.0f ) {
			maxRayT = min( maxRayT, zScene );
		}
	}

	float3 accumHdr = float3( 0.0f );
	float peakScalar = 0.0f;

	const uint32_t bLoopCnt = tileBeamOverflow ? beamCount : tileBeamCnt;
	for ( uint32_t k = 0u; k < bLoopCnt; ++k ) {
		const uint32_t i = tileBeamOverflow ? k : uint32_t( tgBeamIdx[k] );
		const VolumetricBeamGpu b = beams[i];
		const float s = vfx_math::evalVolumetricBeamScalar( rayOrigin, rayDir, maxRayT, b );
		if ( s > 0.0f ) {
			accumHdr += b.colorAndIntensity.xyz * s;
			peakScalar = max( peakScalar, s );
		}
	}

	const uint32_t lLoopCnt = tileLightOverflow ? lightCount : tileLightCnt;
	for ( uint32_t k = 0u; k < lLoopCnt; ++k ) {
		const uint32_t i = tileLightOverflow ? k : uint32_t( tgLightIdx[k] );
		const LightningSegmentGpu seg = lightning[i];
		if ( ( seg.flags & kLightningFlagActive ) == 0u || seg.endPosAndIntensity.w <= 0.0f ) {
			continue;
		}
		const float rCore = max( seg.startPosAndRadius.w, 1e-4f );
		const float dSq = vbfd_metal::raySegmentMinDistSq(
			rayOrigin, rayDir, maxRayT, seg.startPosAndRadius.xyz, seg.endPosAndIntensity.xyz );
		const float rCoreSq = rCore * rCore;
		const float haloRadius = rCore * 6.0f;
		if ( dSq > haloRadius * haloRadius * 16.0f ) {
			continue;
		}
		const float coreGlow = rCoreSq / ( rCoreSq + dSq );
		const float coreSharp = coreGlow * coreGlow;
		const float plasmaHalo = 0.35f * exp( -sqrt( dSq ) / max( haloRadius, 1e-4f ) );
		const float s = seg.endPosAndIntensity.w * ( coreSharp + plasmaHalo );
		// Hot white-core desaturation at intense plasma centerline.
		const float3 hotCoreColor =
			mix( seg.colorAndAgeNorm.xyz, float3( 1.0f ), clamp( coreSharp * 0.75f, 0.0f, 1.0f ) );
		accumHdr += hotCoreColor * s;
		peakScalar = max( peakScalar, s );
	}

	const float4 outVal = float4( max( vbfd_metal::sanitizeFinite3( accumHdr ), float3( 0.0f ) ),
								  clamp( vbfd_metal::sanitizeFinite( peakScalar ), 0.0f, 65504.0f ) );
	outHdrTex.write( outVal, gid );
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagWriteLinearReadback ) != 0u ) {
		outHdrBuffer[pxIdx] = outVal;
	}
}

// ============================================================================
// 2A. 16x16 Screen-Tile Culling: Hex-Lattice Forcefields & Active Ripples
// ============================================================================
kernel void vfxCullForcefieldsTilesKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const ForcefieldDomeGpu* domes [[buffer( 1 )]],
	device const ForcefieldRippleGpu* ripples [[buffer( 2 )]], device const float* sceneDepthM [[buffer( 3 )]],
	device uint2* tileCounts [[buffer( 4 )]], device uint16_t* tileIndicesA [[buffer( 5 )]],
	device uint16_t* tileIndicesB [[buffer( 6 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], uint simdSize [[threads_per_simdgroup]] ) {
	threadgroup float tgMaxDepthSg[16];
	threadgroup uint32_t tgSimdCnt[16];
	threadgroup uint32_t tgSimdOver[16];
	threadgroup uint16_t tgDomeList[kVfxTileMaxIndices];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const uint32_t numSg = min( simdGroupCount, 16u );
	const uint32_t batchStride = max( simdGroupCount * simdSize, 1u );
	const uint32_t linearLane = simdGroup * simdSize + simdLane;
	const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
	const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
	const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;

	float tileMaxT = u.camUpMaxDist.w;
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagUseDepthOcclusion ) != 0u ) {
		float pxMaxT = 0.0f;
		if ( gid.x < width && gid.y < height ) {
			pxMaxT = u.camUpMaxDist.w;
			const float zScene = sceneDepthM[gid.y * width + gid.x];
			if ( isfinite( zScene ) && zScene > 0.0f ) {
				pxMaxT = min( pxMaxT, zScene );
			}
		}
		const float sgMax = simd_max( pxMaxT );
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgMaxDepthSg[simdGroup] = sgMax;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		tileMaxT = 0.0f;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			tileMaxT = max( tileMaxT, tgMaxDepthSg[s] );
		}
	}

	const vbfd_metal::TileFrustum fr = vbfd_metal::buildTileFrustum( tgid, u, tileMaxT );
	const float3 camPos = u.camPosAndTanFov.xyz;

	// Cull Forcefield Domes (List A) in strictly ascending index order.
	const uint32_t domeCount = u.countsA.z;
	uint32_t domeOutCnt = 0u;
	bool domeOverflow = false;
	for ( uint32_t base = 0u; base < domeCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < domeCount ) {
			const ForcefieldDomeGpu dome = domes[idx];
			if ( ( dome.flags & kForcefieldDomeFlagActive ) != 0u ) {
				const float rad = max( dome.centerAndRadius.w, 0.05f );
				hit = vbfd_metal::frustumIntersectsSphere( fr, dome.centerAndRadius.xyz - camPos, rad, true );
			}
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( domeOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			domeOverflow = true;
			break;
		}
		if ( hit ) {
			const uint32_t outPos = domeOutCnt + sgBase + laneOff;
			tileIndicesA[tileBase + outPos] = uint16_t( idx );
			tgDomeList[outPos] = uint16_t( idx );
		}
		domeOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Filter active Forcefield Ripples (List B) belonging to domes intersecting this tile.
	const uint32_t rippleCount = u.countsA.w;
	uint32_t rippleOutCnt = 0u;
	bool rippleOverflow = false;
	if ( domeOutCnt > 0u || domeOverflow ) {
		for ( uint32_t base = 0u; base < rippleCount; base += batchStride ) {
			const uint32_t idx = base + linearLane;
			bool hit = false;
			if ( idx < rippleCount ) {
				const ForcefieldRippleGpu rip = ripples[idx];
				if ( ( rip.flags & kForcefieldRippleFlagActive ) != 0u && rip.waveParams.w >= 0.0f &&
					 rip.colorAndAmplitude.w > 0.0f ) {
					if ( domeOverflow ) {
						hit = ( rip.domeIndex < domeCount );
					} else {
						for ( uint32_t d = 0u; d < domeOutCnt; ++d ) {
							if ( uint32_t( tgDomeList[d] ) == rip.domeIndex ) {
								hit = true;
								break;
							}
						}
					}
				}
			}
			const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
			const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
			const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
			if ( simdLane == 0u && simdGroup < 16u ) {
				tgSimdCnt[simdGroup] = sgSum;
				tgSimdOver[simdGroup] = sgOver;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			uint32_t sgBase = 0u;
			uint32_t batchTot = 0u;
			uint32_t anyOver16 = 0u;
			for ( uint32_t s = 0u; s < numSg; ++s ) {
				if ( s < simdGroup ) {
					sgBase += tgSimdCnt[s];
				}
				batchTot += tgSimdCnt[s];
				anyOver16 |= tgSimdOver[s];
			}
			if ( anyOver16 != 0u || ( rippleOutCnt + batchTot ) > kVfxTileMaxIndices ) {
				rippleOverflow = true;
				break;
			}
			if ( hit ) {
				tileIndicesB[tileBase + rippleOutCnt + sgBase + laneOff] = uint16_t( idx );
			}
			rippleOutCnt += batchTot;
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	if ( tid == 0u ) {
		tileCounts[tileIdx] = uint2( domeOutCnt | ( domeOverflow ? kVfxTileOverflowBit : 0u ),
									 rippleOutCnt | ( rippleOverflow ? kVfxTileOverflowBit : 0u ) );
	}
}

// ============================================================================
// 2B. Hex-Lattice Fresnel Forcefields, Expanding Impact Ripples & Crack Flicker
// ============================================================================
kernel void vfxEvalForcefieldsKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const ForcefieldDomeGpu* domes [[buffer( 1 )]],
	device const ForcefieldRippleGpu* ripples [[buffer( 2 )]], device const float* sceneDepthM [[buffer( 3 )]],
	device float4* outShieldHdr [[buffer( 4 )]], device float2* outShieldUvRefract [[buffer( 5 )]],
	device const uint2* tileCounts [[buffer( 6 )]], device const uint16_t* tileIndicesA [[buffer( 7 )]],
	device const uint16_t* tileIndicesB [[buffer( 8 )]],
	texture2d<float, access::write> outShieldTex [[texture( 0 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint16_t tgDomeIdx[kVfxTileMaxIndices];
	threadgroup uint16_t tgRippleIdx[kVfxTileMaxIndices];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const bool inBounds = ( gid.x < width && gid.y < height );
	const uint32_t domeCount = u.countsA.z;
	const uint32_t rippleCount = u.countsA.w;

	uint32_t tileDomeCnt = 0u;
	bool tileDomeOverflow = false;
	uint32_t tileRippleCnt = 0u;
	bool tileRippleOverflow = false;

	if ( domeCount > 0u ) {
		const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
		const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
		const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;
		const uint2 rawCnt = tileCounts[tileIdx];
		tileDomeOverflow = ( ( rawCnt.x & kVfxTileOverflowBit ) != 0u );
		tileDomeCnt = min( rawCnt.x & kVfxTileCountMask, kVfxTileMaxIndices );
		tileRippleOverflow = ( ( rawCnt.y & kVfxTileOverflowBit ) != 0u );
		tileRippleCnt = min( rawCnt.y & kVfxTileCountMask, kVfxTileMaxIndices );

		if ( !tileDomeOverflow && tid < tileDomeCnt ) {
			tgDomeIdx[tid] = tileIndicesA[tileBase + tid];
		}
		if ( !tileRippleOverflow && tid < tileRippleCnt ) {
			tgRippleIdx[tid] = tileIndicesB[tileBase + tid];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}

	const uint32_t pxIdx = gid.y * width + gid.x;
	const float3 rayOrigin = u.camPosAndTanFov.xyz;
	const float3 rayDir = vbfd_metal::makeCameraRayDir( gid, u );

	float maxRayT = u.camUpMaxDist.w;
	bool hasSceneDepth = false;
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagUseDepthOcclusion ) != 0u ) {
		const float zScene = sceneDepthM[pxIdx];
		if ( isfinite( zScene ) && zScene > 0.0f ) {
			maxRayT = min( maxRayT, zScene );
			hasSceneDepth = true;
		}
	}

	float3 totalHdr = float3( 0.0f );
	float totalAlpha = 0.0f;
	float2 totalRefractUv = float2( 0.0f );

	const uint32_t dLoopCnt = tileDomeOverflow ? domeCount : tileDomeCnt;
	const uint32_t rLoopCnt = tileRippleOverflow ? rippleCount : tileRippleCnt;

	for ( uint32_t dK = 0u; dK < dLoopCnt; ++dK ) {
		const uint32_t dIdx = tileDomeOverflow ? dK : uint32_t( tgDomeIdx[dK] );
		const ForcefieldDomeGpu dome = domes[dIdx];
		if ( ( dome.flags & kForcefieldDomeFlagActive ) == 0u ) {
			continue;
		}
		const float3 center = dome.centerAndRadius.xyz;
		const float radius = max( dome.centerAndRadius.w, 0.05f );
		const float3 oc = rayOrigin - center;
		const float b = dot( oc, rayDir );
		const float c = dot( oc, oc ) - radius * radius;
		const float disc = b * b - c;
		if ( disc < 0.0f ) {
			continue;
		}
		const float sqrtDisc = sqrt( disc );
		float hitT = -b - sqrtDisc;
		if ( hitT < 0.0f ) {
			hitT = -b + sqrtDisc;
		}
		if ( hitT < 0.0f || hitT > maxRayT ) {
			continue;
		}

		const float3 hitPos = rayOrigin + rayDir * hitT;
		const float3 normal = normalize( hitPos - center );
		const float ndotv = clamp( abs( dot( normal, -rayDir ) ), 0.0f, 1.0f );
		const float fresnelPow = clamp( dome.hexAndFresnelParams.z, 0.5f, 12.0f );
		const float oneMinusNdotV = max( 1.0f - ndotv, 0.0f );
		const float fresnel = ( oneMinusNdotV <= 1e-6f ) ? 0.0f : pow( oneMinusNdotV, fresnelPow );

		// Hexagonal procedural lattice on sphere cube-face tangent coordinates.
		const float2 faceUv = vbfd_metal::sphereCubeFaceUv( normal );
		const float3 hex = vbfd_metal::evalHexLattice( faceUv * dome.hexAndFresnelParams.x );
		const float edgeWidth = clamp( dome.hexAndFresnelParams.y, 0.01f, 0.45f );
		const float hexEdge = 1.0f - smoothstep( 0.0f, edgeWidth, hex.x );
		const float cellHash = vbfd_metal::hash21( hex.yz, dome.seed );

		// Integrity crack veins + high-frequency flicker when damaged (integrity < 1).
		const float integrity = clamp( dome.colorAndIntegrity.w, 0.0f, 1.0f );
		const float damage = 1.0f - integrity;
		float crackGlow = 0.0f;
		float flicker = 1.0f;
		if ( damage > 1e-3f ) {
			const float crackNoise = abs( vbfd_metal::fbm2D( faceUv * 9.0f, dome.seed + 17u ) - 0.5f );
			const float crackWidth = 0.015f + 0.08f * damage;
			const float crackVein = 1.0f - smoothstep( 0.0f, crackWidth, crackNoise );
			const float pulse =
				0.5f + 0.5f * sin( kVfxTwoPi * dome.animParams.y * dome.animParams.x + cellHash * kVfxTwoPi );
			flicker = 1.0f - damage * 0.40f * pulse;
			crackGlow = crackVein * damage * ( 1.2f + 1.8f * pulse );
		}

		// Depth-intersection seam glow where barrier meets opaque world geometry.
		float seamGlow = 0.0f;
		if ( hasSceneDepth ) {
			const float seamWidth = max( dome.animParams.w, 0.05f );
			const float dz = abs( maxRayT - hitT );
			seamGlow = ( 1.0f - smoothstep( 0.0f, seamWidth, dz ) ) * 0.85f;
		}

		// Expanding damped sinusoidal impact ripple propagation across sphere geodesic arc.
		float3 rippleHdr = float3( 0.0f );
		float rippleEnergy = 0.0f;
		float2 rippleUvShift = float2( 0.0f );

		for ( uint32_t rK = 0u; rK < rLoopCnt; ++rK ) {
			const uint32_t rIdx = tileRippleOverflow ? rK : uint32_t( tgRippleIdx[rK] );
			const ForcefieldRippleGpu rip = ripples[rIdx];
			if ( ( rip.flags & kForcefieldRippleFlagActive ) == 0u || rip.domeIndex != dIdx ) {
				continue;
			}
			const float3 impDelta = rip.impactPosAndRadius.xyz - center;
			const float impLenSq = length_squared( impDelta );
			const float3 impDir =
				( isfinite( impLenSq ) && impLenSq > 1e-10f ) ? normalize( impDelta ) : normal;
			const float cosArc = clamp( dot( normal, impDir ), -1.0f, 1.0f );
			const float geodesicDistM = radius * acos( cosArc );
			const float signedWave = vfx_math::evalForcefieldRippleWave(
				geodesicDistM, rip.impactPosAndRadius.w, rip.waveParams.x, rip.waveParams.y, rip.waveParams.z,
				rip.waveParams.w, rip.bandWidthM, rip.colorAndAmplitude.w );
			const float magWave = abs( signedWave );
			if ( magWave > 1e-5f ) {
				const float hexBoost = 0.45f + 1.15f * hexEdge;
				rippleHdr += rip.colorAndAmplitude.xyz * ( magWave * hexBoost );
				rippleEnergy += magWave;

				// Tangent direction away from impact projected onto screen UV plane.
				float3 tangent = normal - impDir * cosArc;
				const float tLen = length( tangent );
				if ( tLen > 1e-5f ) {
					tangent /= tLen;
					const float2 uvDir =
						float2( dot( tangent, u.camRightTime.xyz ), -dot( tangent, u.camUpMaxDist.xyz ) );
					rippleUvShift += uvDir * ( signedWave * dome.animParams.z );
				}
			}
		}

		const float baseAlpha = dome.hexAndFresnelParams.w;
		const float latticeLum = baseAlpha * ( 0.25f + 0.75f * hexEdge );
		const float fresnelLum = fresnel * ( 0.90f + 1.10f * hexEdge );
		const float3 barrierColor =
			dome.colorAndIntegrity.xyz * ( ( latticeLum + fresnelLum + seamGlow ) * flicker );
		const float3 crackColor =
			mix( dome.colorAndIntegrity.xyz, float3( 1.0f, 0.55f, 0.25f ), 0.65f ) * crackGlow;

		totalHdr += barrierColor + crackColor + rippleHdr;
		totalAlpha = clamp( totalAlpha + baseAlpha + fresnel * 0.65f + rippleEnergy * 0.35f + crackGlow * 0.3f,
							0.0f, 1.0f );
		const float2 baseRefract =
			float2( dot( normal, u.camRightTime.xyz ), -dot( normal, u.camUpMaxDist.xyz ) ) *
			( dome.animParams.z * ( 0.25f + 0.75f * hexEdge ) );
		totalRefractUv += baseRefract + rippleUvShift;
	}

	const float4 outVal = float4( max( vbfd_metal::sanitizeFinite3( totalHdr ), float3( 0.0f ) ),
								  clamp( vbfd_metal::sanitizeFinite( totalAlpha ), 0.0f, 1.0f ) );
	outShieldTex.write( outVal, gid );
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagWriteLinearReadback ) != 0u ) {
		outShieldHdr[pxIdx] = outVal;
		outShieldUvRefract[pxIdx] = vbfd_metal::sanitizeFinite2( totalRefractUv );
	}
}

// ============================================================================
// 3A. 16x16 Screen-Tile Culling: OBB-Projected Persistent Fluid/Impact Decals
//     Uses exact per-tile surface world-space AABB -> works identically for
//     perspective G-buffers and arbitrary/planar/UV surface grids with zero drops.
// ============================================================================
kernel void vfxCullFluidDecalsTilesKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const VfxSurfaceSampleGpu* gbufSurface [[buffer( 1 )]],
	device const ProjectedDecalGpu* decals [[buffer( 2 )]], device uint2* tileCounts [[buffer( 3 )]],
	device uint16_t* tileIndicesA [[buffer( 4 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], uint simdSize [[threads_per_simdgroup]] ) {
	threadgroup float3 tgMinSg[16];
	threadgroup float3 tgMaxSg[16];
	threadgroup uint32_t tgValidSg[16];
	threadgroup uint32_t tgBadSg[16];
	threadgroup uint32_t tgSimdCnt[16];
	threadgroup uint32_t tgSimdOver[16];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const uint32_t numSg = min( simdGroupCount, 16u );
	const uint32_t batchStride = max( simdGroupCount * simdSize, 1u );
	const uint32_t linearLane = simdGroup * simdSize + simdLane;
	const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
	const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
	const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;

	bool validPx = false;
	bool badFinite = false;
	float3 pxPos = float3( 0.0f );
	if ( gid.x < width && gid.y < height ) {
		const float4 wp = gbufSurface[gid.y * width + gid.x].worldPosAndMask;
		if ( wp.w > 0.0f ) {
			validPx = true;
			if ( all( isfinite( wp.xyz ) ) ) {
				pxPos = wp.xyz;
			} else {
				badFinite = true;
			}
		}
	}

	const bool contrib = validPx && !badFinite;
	const float3 pMinLane = contrib ? pxPos : float3( 1e30f );
	const float3 pMaxLane = contrib ? pxPos : float3( -1e30f );
	const float3 sgMin = float3( simd_min( pMinLane.x ), simd_min( pMinLane.y ), simd_min( pMinLane.z ) );
	const float3 sgMax = float3( simd_max( pMaxLane.x ), simd_max( pMaxLane.y ), simd_max( pMaxLane.z ) );
	const uint32_t sgValid = simd_any( validPx ) ? 1u : 0u;
	const uint32_t sgBad = simd_any( badFinite ) ? 1u : 0u;

	if ( simdLane == 0u && simdGroup < 16u ) {
		tgMinSg[simdGroup] = sgMin;
		tgMaxSg[simdGroup] = sgMax;
		tgValidSg[simdGroup] = sgValid;
		tgBadSg[simdGroup] = sgBad;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint32_t anyValid = 0u;
	uint32_t anyBad = 0u;
	float3 tileMin = float3( 1e30f );
	float3 tileMax = float3( -1e30f );
	for ( uint32_t s = 0u; s < numSg; ++s ) {
		anyValid |= tgValidSg[s];
		anyBad |= tgBadSg[s];
		if ( tgValidSg[s] != 0u ) {
			tileMin = min( tileMin, tgMinSg[s] );
			tileMax = max( tileMax, tgMaxSg[s] );
		}
	}

	if ( anyValid == 0u ) {
		if ( tid == 0u ) {
			tileCounts[tileIdx] = uint2( 0u, 0u );
		}
		return;
	}
	if ( anyBad != 0u ) {
		if ( tid == 0u ) {
			tileCounts[tileIdx] = uint2( kVfxTileOverflowBit, 0u );
		}
		return;
	}

	const float3 tileCenter = 0.5f * ( tileMin + tileMax );
	const float3 tileHalf = 0.5f * ( tileMax - tileMin ) + float3( 1e-3f );
	const float3 tMin = tileCenter - tileHalf;
	const float3 tMax = tileCenter + tileHalf;

	// Cull Decals (List A) in strictly ascending index order to preserve non-commutative blending!
	const uint32_t decalCount = u.countsB.x;
	uint32_t decalOutCnt = 0u;
	bool decalOverflow = false;
	for ( uint32_t base = 0u; base < decalCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < decalCount ) {
			hit = vbfd_metal::decalIntersectsTileAabb( decals[idx], tileCenter, tileHalf, tMin, tMax );
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( decalOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			decalOverflow = true;
			break;
		}
		if ( hit ) {
			tileIndicesA[tileBase + decalOutCnt + sgBase + laneOff] = uint16_t( idx );
		}
		decalOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( tid == 0u ) {
		tileCounts[tileIdx] = uint2( decalOutCnt | ( decalOverflow ? kVfxTileOverflowBit : 0u ), 0u );
	}
}

// ============================================================================
// 3B. OBB-Projected Persistent Fluid, Blood, Scorch, Crater & Footprint Decals
// ============================================================================
kernel void vfxProjectFluidDecalsKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const VfxSurfaceSampleGpu* gbufSurface [[buffer( 1 )]],
	device const ProjectedDecalGpu* decals [[buffer( 2 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* speciesTable [[buffer( 3 )]],
	device VfxDecalOutputGpu* outSurface [[buffer( 4 )]], device const uint2* tileCounts [[buffer( 5 )]],
	device const uint16_t* tileIndicesA [[buffer( 6 )]],
	texture2d<float, access::write> outAlbedoRoughTex [[texture( 0 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint16_t tgDecalIdx[kVfxTileMaxIndices];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const bool inBounds = ( gid.x < width && gid.y < height );
	const uint32_t decalCount = u.countsB.x;

	uint32_t tileDecalCnt = 0u;
	bool tileDecalOverflow = false;

	if ( decalCount > 0u ) {
		const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
		const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
		const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;
		const uint32_t rawCnt = tileCounts[tileIdx].x;
		tileDecalOverflow = ( ( rawCnt & kVfxTileOverflowBit ) != 0u );
		tileDecalCnt = min( rawCnt & kVfxTileCountMask, kVfxTileMaxIndices );

		if ( !tileDecalOverflow && tid < tileDecalCnt ) {
			tgDecalIdx[tid] = tileIndicesA[tileBase + tid];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}

	const uint32_t pxIdx = gid.y * width + gid.x;
	const VfxSurfaceSampleGpu surf = gbufSurface[pxIdx];

	float3 curAlbedo =
		clamp( vbfd_metal::sanitizeFinite3( surf.baseAlbedoAndWetness.xyz ), float3( 0.0f ), float3( 1.0f ) );
	float curRough = clamp( vbfd_metal::sanitizeFinite( surf.worldNormalAndRough.w ), 0.02f, 0.99f );
	float3 curNormal = surf.worldNormalAndRough.xyz;
	const float nLen = length( curNormal );
	curNormal = ( isfinite( nLen ) && nLen > 1e-5f ) ? ( curNormal / nLen ) : float3( 0.0f, 0.0f, 1.0f );
	float curWetness = clamp( vbfd_metal::sanitizeFinite( surf.baseAlbedoAndWetness.w ), 0.0f, 1.0f );
	float totalCoverage = 0.0f;
	float maxOxidation = 0.0f;
	float hitCount = 0.0f;

	if ( surf.worldPosAndMask.w > 0.0f ) {
		const float3 worldPos = surf.worldPosAndMask.xyz;
		const uint32_t speciesCount = max( u.dimsAndFlags.w, 1u );
		const uint32_t dLoopCnt = tileDecalOverflow ? decalCount : tileDecalCnt;

		for ( uint32_t k = 0u; k < dLoopCnt; ++k ) {
			const uint32_t i = tileDecalOverflow ? k : uint32_t( tgDecalIdx[k] );
			const ProjectedDecalGpu d = decals[i];
			if ( ( d.flags & kDecalFlagActive ) == 0u || d.baseColorAndOpacity.w <= 0.0f ) {
				continue;
			}

			// Transform world point into decal OBB local [-1, 1]^3 coordinates and strictly clip.
			const float3 rel = worldPos - d.centerAndAgeSec.xyz;
			const float3 local = float3( dot( rel, d.rightAndInvHalfX.xyz ) * d.rightAndInvHalfX.w,
										 dot( rel, d.forwardAndInvHalfY.xyz ) * d.forwardAndInvHalfY.w,
										 dot( rel, d.projNormalAndInvHalfZ.xyz ) * d.projNormalAndInvHalfZ.w );
			if ( abs( local.x ) > 1.0f || abs( local.y ) > 1.0f || abs( local.z ) > 1.0f ) {
				continue;
			}

			// Grazing normal-angle rejection and smooth fade.
			const float nDot = dot( curNormal, d.projNormalAndInvHalfZ.xyz );
			const float normalCosMin = d.surfaceParams.y;
			if ( nDot <= normalCosMin ) {
				continue;
			}
			const float angleFade =
				clamp( ( nDot - normalCosMin ) / max( 1.0f - normalCosMin, 1e-4f ), 0.0f, 1.0f );

			const float edgeSoft = clamp( d.surfaceParams.z, 0.001f, 0.5f );
			const float zFade = 1.0f - smoothstep( max( 1.0f - edgeSoft, 0.01f ), 1.0f, abs( local.z ) );
			const float r = length( local.xy );
			const uint32_t seed = d.seedAndGeneration & 0xFFFFu;

			float shapeMask = 0.0f;
			float3 normalPerturb = float3( 0.0f );

			if ( d.style == kDecalStyleFootprint ) {
				shapeMask = vbfd_metal::evalFootprintMask( local.xy, edgeSoft );
			} else if ( d.style == kDecalStyleBulletHole || d.style == kDecalStyleCrater ) {
				const float crack = vbfd_metal::fbm2D( local.xy * 6.5f, seed + 5u );
				const float outer =
					1.0f - smoothstep( max( 0.78f - edgeSoft, 0.1f ), 0.96f, r + ( crack - 0.5f ) * 0.16f );
				shapeMask = outer;
				if ( r > 1e-4f && r < 0.85f ) {
					const float dr = ( r - 0.42f ) / 0.16f;
					const float rim = exp( -dr * dr );
					const float2 dir2 = local.xy / r;
					normalPerturb = ( d.rightAndInvHalfX.xyz * dir2.x + d.forwardAndInvHalfY.xyz * dir2.y ) *
									( 0.45f * rim );
				}
			} else if ( d.style == kDecalStyleScorch ) {
				const float streak = vbfd_metal::fbm2D( local.xy * 4.5f, seed + 11u );
				const float rMod = r + ( streak - 0.5f ) * 0.20f * smoothstep( 0.15f, 0.75f, r );
				shapeMask = 1.0f - smoothstep( max( 0.82f - edgeSoft, 0.05f ), 0.98f, rMod );
			} else {
				// Fluid puddle, blood splatter, oil slick: guaranteed solid core with organic soft edge
				// erosion.
				const float organic = vbfd_metal::fbm2D( local.xy * 3.8f, seed );
				const float rMod = r + ( organic - 0.5f ) * 0.22f * smoothstep( 0.12f, 0.75f, r );
				shapeMask = 1.0f - smoothstep( max( 0.84f - edgeSoft, 0.05f ), 0.98f, rMod );
			}

			const float baseAlpha =
				clamp( shapeMask * angleFade * zFade * d.baseColorAndOpacity.w, 0.0f, 1.0f );
			if ( baseAlpha <= 1e-5f ) {
				continue;
			}

			float3 targetAlbedo = curAlbedo * d.baseColorAndOpacity.xyz;
			float targetRough = d.surfaceParams.x;
			float targetWet = curWetness;
			float effAlpha = baseAlpha;

			if ( ( d.flags & kDecalFlagUseLiquidSpecies ) != 0u ) {
				const uint32_t spIdx = min( d.liquidSpeciesKind, speciesCount - 1u );
				const engine::physics::thermo::LiquidSpeciesGpu sp = speciesTable[spIdx];
				const bool noEvap = ( d.flags & kDecalFlagPersistentNoEvap ) != 0u;
				const float ageSec = max( d.centerAndAgeSec.w, 0.0f );
				const float remWet = vfx_math::evalDecalRemainingWetness(
					d.surfaceParams.w, ageSec, d.agingParams.x, sp.volatilityScale, d.agingParams.y,
					d.agingParams.z, noEvap );

				const engine::physics::thermo::SpeciesAgeOptics ageOpt =
					engine::physics::thermo::evalSpeciesAgeOptics( sp, ageSec, d.agingParams.y, d.agingParams.z,
																   remWet );
				maxOxidation = max( maxOxidation, ageOpt.oxidationFrac01 );

				const float sorption = engine::physics::thermo::speciesSorptionAffinity( sp );
				const float rimPin = smoothstep( 0.45f, 0.88f, r ) * sp.coffeeRingAffinity01;
				const float permanentMask = smoothstep( 0.0f, 0.15f, sorption );
				const float presence = max( remWet, permanentMask );
				effAlpha = baseAlpha * presence;
				if ( effAlpha <= 1e-5f ) {
					continue;
				}

				const float stainConc =
					clamp( sorption * ( 0.55f + 0.45f * shapeMask + 0.40f * rimPin ), 0.0f, 2.5f );
				const float3 stained = engine::color::optics::evalPorousStainAlbedo(
					curAlbedo, ageOpt.stainK, ageOpt.stainS, stainConc, remWet, ageOpt.effectiveIor, 0.35f );

				// Two-way Beer-Lambert optical film coloration while liquid layer is present.
				const float filmM = max( d.agingParams.w, 0.01f ) * 0.001f * remWet;
				const float3 filmT = engine::color::optics::evalTwoWayFilmTransmittance(
					ageOpt.sigmaAMPerM, filmM, nDot, nDot, ageOpt.effectiveIor );

				// Turbid bulk scattering (e.g. whole blood RBCs, mud slurry) vs translucent film stain.
				const float chromLoad = engine::physics::thermo::speciesChromophoreLoad( sp );
				const float turbidFrac =
					clamp( sp.turbidityScatterM / ( sp.turbidityScatterM + 200.0f ), 0.0f, 0.90f );
				const float3 turbidS = ageOpt.stainS + float3( 0.35f * turbidFrac );
				const float3 turbidRgb =
					engine::color::optics::kubelkaMunkReflectance( ageOpt.stainK, turbidS );
				float3 filmColor =
					stained * mix( float3( 1.0f ), filmT, clamp( chromLoad * 0.85f, 0.0f, 0.85f ) );
				filmColor = mix( filmColor, turbidRgb, turbidFrac );

				const float dryCrustWeight = clamp(
					( 1.0f - remWet ) * ( 0.45f + 0.50f * max( ageOpt.oxidationFrac01, ageOpt.gelFrac01 ) ) *
						clamp( chromLoad * 2.0f, 0.15f, 1.0f ),
					0.0f, 0.92f );

				// Subtle thin-film iridescence for hydrophobic oils/surfactants.
				if ( ( sp.flags & engine::physics::thermo::kLiquidFlagThinFilmIridescent ) != 0u &&
					 sp.thinFilmMaxNm > 1.0f && remWet > 0.05f ) {
					const float thinNm = sp.thinFilmMaxNm * clamp( 0.35f + 0.65f * shapeMask, 0.1f, 1.0f );
					const float3 irid = engine::color::optics::evalBelcourBarlaThinFilmRgb(
						nDot, thinNm, ageOpt.effectiveIor, float3( 0.04f ) );
					filmColor = clamp( filmColor + irid * ( 0.18f * remWet ), float3( 0.0f ), float3( 1.0f ) );
				}

				targetAlbedo =
					mix( filmColor, ageOpt.crustTintRgb, dryCrustWeight ) * d.baseColorAndOpacity.xyz;
				targetRough = ageOpt.crustRoughness;
				targetWet = max( curWetness, remWet * effAlpha );
			} else {
				// Non-species decals (scorch, bullet hole, crater, dry footprint).
				if ( d.style == kDecalStyleScorch ) {
					const float coreChar = 1.0f - smoothstep( 0.0f, 0.65f, r );
					targetAlbedo =
						mix( float3( 0.07f, 0.065f, 0.06f ), float3( 0.02f, 0.02f, 0.02f ), coreChar ) *
						d.baseColorAndOpacity.xyz;
					targetRough = max( d.surfaceParams.x, 0.88f );
				} else if ( d.style == kDecalStyleBulletHole || d.style == kDecalStyleCrater ) {
					const float bore = 1.0f - smoothstep( 0.15f, 0.42f, r );
					targetAlbedo = mix( curAlbedo * 0.45f, float3( 0.025f, 0.023f, 0.022f ), bore ) *
								   d.baseColorAndOpacity.xyz;
					targetRough = max( d.surfaceParams.x, 0.82f );
				} else {
					targetAlbedo = curAlbedo * d.baseColorAndOpacity.xyz;
				}
			}

			curAlbedo = clamp( mix( curAlbedo, targetAlbedo, effAlpha ), float3( 0.0f ), float3( 1.0f ) );
			if ( ( d.flags & kDecalFlagAffectRoughness ) != 0u ) {
				curRough = clamp( mix( curRough, targetRough, effAlpha ), 0.02f, 0.99f );
			}
			if ( ( d.flags & kDecalFlagAffectNormal ) != 0u && dot( normalPerturb, normalPerturb ) > 1e-8f ) {
				curNormal = normalize( curNormal + normalPerturb * effAlpha );
			}
			curWetness = clamp( targetWet, 0.0f, 1.0f );
			totalCoverage = clamp( 1.0f - ( 1.0f - totalCoverage ) * ( 1.0f - effAlpha ), 0.0f, 1.0f );
			hitCount += 1.0f;
		}
	}

	const float4 outAlbedoRough = float4( vbfd_metal::sanitizeFinite3( curAlbedo ),
										  clamp( vbfd_metal::sanitizeFinite( curRough ), 0.02f, 0.99f ) );
	outAlbedoRoughTex.write( outAlbedoRough, gid );
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagWriteLinearReadback ) != 0u ) {
		VfxDecalOutputGpu res;
		res.albedoAndRoughness = outAlbedoRough;
		res.normalAndWetness = float4( vbfd_metal::sanitizeFinite3( curNormal ),
									   clamp( vbfd_metal::sanitizeFinite( curWetness ), 0.0f, 1.0f ) );
		res.coverageAndMeta =
			float4( clamp( vbfd_metal::sanitizeFinite( totalCoverage ), 0.0f, 1.0f ),
					clamp( vbfd_metal::sanitizeFinite( maxOxidation ), 0.0f, 1.0f ), hitCount, 0.0f );
		outSurface[pxIdx] = res;
	}
}

// ============================================================================
// 4A. 16x16 Screen-Tile Culling: Friedlander Shockwaves & Convective Heat Haze
// ============================================================================
kernel void vfxCullShockwaveAndHeatHazeTilesKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const ShockwaveRingGpu* shockwaves [[buffer( 1 )]],
	device const ThermalHazeVolumeGpu* heatHaze [[buffer( 2 )]], device uint2* tileCounts [[buffer( 3 )]],
	device uint16_t* tileIndicesA [[buffer( 4 )]], device uint16_t* tileIndicesB [[buffer( 5 )]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	uint simdGroupCount [[simdgroups_per_threadgroup]], uint simdSize [[threads_per_simdgroup]] ) {
	threadgroup uint32_t tgSimdCnt[16];
	threadgroup uint32_t tgSimdOver[16];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t numSg = min( simdGroupCount, 16u );
	const uint32_t batchStride = max( simdGroupCount * simdSize, 1u );
	const uint32_t linearLane = simdGroup * simdSize + simdLane;
	const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
	const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
	const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;

	const vbfd_metal::TileFrustum fr = vbfd_metal::buildTileFrustum( tgid, u, u.camUpMaxDist.w );
	const float3 camPos = u.camPosAndTanFov.xyz;

	// Cull Friedlander Shockwaves (List A): no far-plane clip so distant shocks stay bit-exact.
	const uint32_t shockCount = u.countsB.y;
	uint32_t shockOutCnt = 0u;
	bool shockOverflow = false;
	for ( uint32_t base = 0u; base < shockCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < shockCount ) {
			const ShockwaveRingGpu sw = shockwaves[idx];
			if ( ( sw.flags & kShockwaveFlagActive ) != 0u && sw.refractionAndSpeed.x > 0.0f ) {
				const float outerR = sw.centerAndRadius.w + 0.15f * max( sw.shellParams.x, 0.05f );
				if ( outerR > 0.0f ) {
					hit = vbfd_metal::frustumIntersectsSphere( fr, sw.centerAndRadius.xyz - camPos, outerR,
															   false );
				}
			}
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( shockOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			shockOverflow = true;
			break;
		}
		if ( hit ) {
			tileIndicesA[tileBase + shockOutCnt + sgBase + laneOff] = uint16_t( idx );
		}
		shockOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Cull Convective Heat-Haze Volumes (List B): conservative advected capsule + vertical cylinder guard.
	const uint32_t hazeCount = u.countsB.z;
	uint32_t hazeOutCnt = 0u;
	bool hazeOverflow = false;
	for ( uint32_t base = 0u; base < hazeCount; base += batchStride ) {
		const uint32_t idx = base + linearLane;
		bool hit = false;
		if ( idx < hazeCount ) {
			const ThermalHazeVolumeGpu hz = heatHaze[idx];
			if ( ( hz.flags & kThermalHazeFlagActive ) != 0u && hz.windAndStrength.w > 0.0f ) {
				const float baseR = max( hz.originAndRadius.w, 0.05f );
				const float plumeH = max( hz.plumeAndTemp.x, 0.1f );
				const float topRiseT = plumeH / max( hz.plumeAndTemp.z, 0.25f );
				const float3 windShiftTop = hz.windAndStrength.xyz * ( topRiseT * 0.25f );
				const float maxWindShift = length( windShiftTop );
				const float3 p0 = hz.originAndRadius.xyz;
				const float3 p1 = p0 + float3( 0.0f, 0.0f, plumeH ) + windShiftTop;
				const float rHaze = 1.35f * baseR + 2.0f * maxWindShift;
				const float cylR = 1.35f * baseR + maxWindShift + 1e-3f;
				const float2 camRelXy = camPos.xy - p0.xy;
				const bool camInCyl = ( dot( camRelXy, camRelXy ) <= cylR * cylR );
				hit = camInCyl || vbfd_metal::frustumIntersectsTaperedCapsule( fr, p0 - camPos, rHaze,
																			   p1 - camPos, rHaze, false );
			}
		}
		const uint32_t laneOff = simd_prefix_exclusive_sum( hit ? 1u : 0u );
		const uint32_t sgSum = simd_sum( hit ? 1u : 0u );
		const uint32_t sgOver = simd_any( hit && idx >= 65536u ) ? 1u : 0u;
		if ( simdLane == 0u && simdGroup < 16u ) {
			tgSimdCnt[simdGroup] = sgSum;
			tgSimdOver[simdGroup] = sgOver;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint32_t sgBase = 0u;
		uint32_t batchTot = 0u;
		uint32_t anyOver16 = 0u;
		for ( uint32_t s = 0u; s < numSg; ++s ) {
			if ( s < simdGroup ) {
				sgBase += tgSimdCnt[s];
			}
			batchTot += tgSimdCnt[s];
			anyOver16 |= tgSimdOver[s];
		}
		if ( anyOver16 != 0u || ( hazeOutCnt + batchTot ) > kVfxTileMaxIndices ) {
			hazeOverflow = true;
			break;
		}
		if ( hit ) {
			tileIndicesB[tileBase + hazeOutCnt + sgBase + laneOff] = uint16_t( idx );
		}
		hazeOutCnt += batchTot;
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( tid == 0u ) {
		tileCounts[tileIdx] = uint2( shockOutCnt | ( shockOverflow ? kVfxTileOverflowBit : 0u ),
									 hazeOutCnt | ( hazeOverflow ? kVfxTileOverflowBit : 0u ) );
	}
}

// ============================================================================
// 4B. Friedlander Shockwave Refraction Rings & Buoyant Convective Heat Haze
// ============================================================================
kernel void vfxEvalShockwaveAndHeatHazeKernel(
	constant VfxFrameUniforms& u [[buffer( 0 )]], device const ShockwaveRingGpu* shockwaves [[buffer( 1 )]],
	device const ThermalHazeVolumeGpu* heatHaze [[buffer( 2 )]],
	device const float4* sceneColorIn [[buffer( 3 )]], device float2* outUvOffset [[buffer( 4 )]],
	device float4* outDistortedColor [[buffer( 5 )]], device const uint2* tileCounts [[buffer( 6 )]],
	device const uint16_t* tileIndicesA [[buffer( 7 )]], device const uint16_t* tileIndicesB [[buffer( 8 )]],
	device const float* sceneDepthM [[buffer( 9 )]],
	texture2d<float, access::write> outDistortedTex [[texture( 0 )]], uint2 gid [[thread_position_in_grid]],
	uint2 tgid [[threadgroup_position_in_grid]], uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint16_t tgShockIdx[kVfxTileMaxIndices];
	threadgroup uint16_t tgHazeIdx[kVfxTileMaxIndices];

	const uint32_t width = u.dimsAndFlags.x;
	const uint32_t height = u.dimsAndFlags.y;
	const bool inBounds = ( gid.x < width && gid.y < height );
	const uint32_t shockCount = u.countsB.y;
	const uint32_t hazeCount = u.countsB.z;

	uint32_t tileShockCnt = 0u;
	bool tileShockOverflow = false;
	uint32_t tileHazeCnt = 0u;
	bool tileHazeOverflow = false;

	if ( shockCount > 0u || hazeCount > 0u ) {
		const uint32_t tilesX = ( width + kVfxTileSize - 1u ) / kVfxTileSize;
		const uint32_t tileIdx = tgid.y * tilesX + tgid.x;
		const uint32_t tileBase = tileIdx * kVfxTileMaxIndices;
		const uint2 rawCnt = tileCounts[tileIdx];
		tileShockOverflow = ( ( rawCnt.x & kVfxTileOverflowBit ) != 0u );
		tileShockCnt = min( rawCnt.x & kVfxTileCountMask, kVfxTileMaxIndices );
		tileHazeOverflow = ( ( rawCnt.y & kVfxTileOverflowBit ) != 0u );
		tileHazeCnt = min( rawCnt.y & kVfxTileCountMask, kVfxTileMaxIndices );

		if ( !tileShockOverflow && tid < tileShockCnt ) {
			tgShockIdx[tid] = tileIndicesA[tileBase + tid];
		}
		if ( !tileHazeOverflow && tid < tileHazeCnt ) {
			tgHazeIdx[tid] = tileIndicesB[tileBase + tid];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}

	const uint32_t pxIdx = gid.y * width + gid.x;
	const float2 baseUv = ( float2( gid ) + 0.5f ) / float2( float( width ), float( height ) );
	const float3 rayOrigin = u.camPosAndTanFov.xyz;
	const float3 rayDir = vbfd_metal::makeCameraRayDir( gid, u );

	// Optional scene-depth occlusion gate: foreground surfaces (depth < emitterDepth) occlude
	// behind-them shockwaves/heat-haze AND are rejected when sampling refracted background taps.
	const bool useDepthOcclusion = ( u.dimsAndFlags.z & kVfxFrameFlagUseDepthOcclusion ) != 0u;
	const float rawCenterDepthM = useDepthOcclusion ? sceneDepthM[pxIdx] : 0.0f;
	const bool hasCenterDepth = useDepthOcclusion && isfinite( rawCenterDepthM ) && ( rawCenterDepthM > 0.0f );
	const float centerDepthM = hasCenterDepth ? rawCenterDepthM : u.camUpMaxDist.w;
	float minEmitterDepthM = u.camUpMaxDist.w;
	bool hasActiveEmitter = false;

	float2 totalUvOffset = float2( 0.0f );
	float condensationAdd = 0.0f;

	// A. Expanding Friedlander blast shockwave shells (exact radial symmetry around blast center).
	const uint32_t sLoopCnt = tileShockOverflow ? shockCount : tileShockCnt;
	for ( uint32_t k = 0u; k < sLoopCnt; ++k ) {
		const uint32_t i = tileShockOverflow ? k : uint32_t( tgShockIdx[k] );
		const ShockwaveRingGpu sw = shockwaves[i];
		if ( ( sw.flags & kShockwaveFlagActive ) == 0u || sw.refractionAndSpeed.x <= 0.0f ) {
			continue;
		}
		const float3 toCenter = sw.centerAndRadius.xyz - rayOrigin;
		const float tClosest = dot( toCenter, rayDir );
		if ( tClosest <= 0.0f ) {
			continue;
		}
		if ( hasCenterDepth && centerDepthM < tClosest ) {
			continue;
		}
		const float3 vPerp = ( rayOrigin + rayDir * tClosest ) - sw.centerAndRadius.xyz;
		const float rDistM = length( vPerp );
		const float frontR = sw.centerAndRadius.w;
		const float thickM = max( sw.shellParams.x, 0.05f );
		const float tau = ( frontR - rDistM ) / thickM;
		const float friedlander = vfx_math::evalFriedlanderWave( tau, sw.shellParams.z );
		if ( abs( friedlander ) <= 1e-6f || rDistM <= 1e-5f ) {
			continue;
		}

		const float radiusRatio = clamp( frontR / max( sw.refractionAndSpeed.z, 0.25f ), 0.0f, 1.0f );
		const float oneMinusRatio = max( 1.0f - radiusRatio, 0.0f );
		const float lifeAtten =
			( oneMinusRatio <= 1e-6f ) ? 0.0f : pow( oneMinusRatio, max( sw.radialFalloffPower, 0.25f ) );
		const float2 screenRadial =
			float2( dot( vPerp, u.camRightTime.xyz ), -dot( vPerp, u.camUpMaxDist.xyz ) );
		const float srLen = length( screenRadial );
		if ( srLen > 1e-6f ) {
			const float2 radialDir2 = screenRadial / srLen;
			totalUvOffset += radialDir2 * ( sw.refractionAndSpeed.x * friedlander * lifeAtten );
			minEmitterDepthM = min( minEmitterDepthM, tClosest );
			hasActiveEmitter = true;
		}
		if ( friedlander > 0.0f ) {
			condensationAdd += sw.condensationTint * friedlander * lifeAtten;
		}
	}

	// B. Buoyant turbulent convective heat-haze shimmer above fires/muzzles/engines.
	const uint32_t hLoopCnt = tileHazeOverflow ? hazeCount : tileHazeCnt;
	for ( uint32_t k = 0u; k < hLoopCnt; ++k ) {
		const uint32_t i = tileHazeOverflow ? k : uint32_t( tgHazeIdx[k] );
		const ThermalHazeVolumeGpu hz = heatHaze[i];
		if ( ( hz.flags & kThermalHazeFlagActive ) == 0u || hz.windAndStrength.w <= 0.0f ) {
			continue;
		}
		const float3 origin = hz.originAndRadius.xyz;
		const float baseR = max( hz.originAndRadius.w, 0.05f );
		const float plumeH = max( hz.plumeAndTemp.x, 0.1f );
		const float3 plumeMid = origin + float3( 0.0f, 0.0f, 0.5f * plumeH );
		const float tClosest = dot( plumeMid - rayOrigin, rayDir );
		if ( tClosest <= 0.0f ) {
			continue;
		}

		// Evaluate closest approach along the vertical plume axis segment [origin, origin + plumeH*Z].
		const float3 pTop = origin + float3( 0.0f, 0.0f, plumeH );
		const float3 ab = pTop - origin;
		const float3 axis = float3( 0.0f, 0.0f, 1.0f );
		const float3 w0 = rayOrigin - origin;
		const float bDot = dot( rayDir, axis );
		const float dDot = dot( rayDir, w0 );
		const float eDot = dot( axis, w0 );
		const float denom = 1.0f - bDot * bDot;
		float hAlong = ( denom > 1e-5f ) ? ( ( eDot - bDot * dDot ) / denom ) : eDot;
		hAlong = clamp( hAlong, 0.0f, plumeH );
		const float hNorm = hAlong / plumeH;

		// Advect plume centerline gently downwind with height.
		const float riseTime = hAlong / max( hz.plumeAndTemp.z, 0.25f );
		const float3 plumeCenter = origin + ab * hNorm + hz.windAndStrength.xyz * ( riseTime * 0.25f );
		const float tRay = clamp( dot( plumeCenter - rayOrigin, rayDir ), 0.0f, u.camUpMaxDist.w );
		if ( hasCenterDepth && centerDepthM < tRay ) {
			continue;
		}
		const float3 samplePos = rayOrigin + rayDir * tRay;

		const float localR = baseR * ( 1.0f + 0.35f * hNorm );
		const float radialDist = length( samplePos.xy - plumeCenter.xy );
		const float radialMask = 1.0f - smoothstep( 0.25f * localR, localR, radialDist );
		const float heightMask = smoothstep( 0.0f, 0.15f, hNorm ) * ( 1.0f - smoothstep( 0.72f, 1.0f, hNorm ) );
		const float plumeMask = radialMask * heightMask;
		if ( plumeMask <= 1e-5f ) {
			continue;
		}

		// Gladstone-Dale air refractivity contrast scales with deltaT / (T0 + deltaT).
		const float deltaT = max( hz.plumeAndTemp.y, 0.0f );
		const float thermalGain = deltaT / ( 293.15f + deltaT );
		const float freq = hz.plumeAndTemp.w;
		const float3 flowPos =
			( samplePos - origin ) * freq -
			float3( hz.windAndStrength.x, hz.windAndStrength.y, hz.plumeAndTemp.z ) * hz.timeSec;

		// Finite-difference gradient of smooth 3D convective turbulence field.
		const float eps = 0.08f;
		const float n0 = vbfd_metal::valueNoise3D( flowPos, hz.seed );
		const float nx = vbfd_metal::valueNoise3D( flowPos + float3( eps, 0.0f, 0.0f ), hz.seed );
		const float ny = vbfd_metal::valueNoise3D( flowPos + float3( 0.0f, eps, 0.0f ), hz.seed );
		const float nz = vbfd_metal::valueNoise3D( flowPos + float3( 0.0f, 0.0f, eps ), hz.seed );
		const float3 grad = float3( nx - n0, ny - n0, nz - n0 ) / eps;
		const float2 screenGrad = float2( dot( grad, u.camRightTime.xyz ), -dot( grad, u.camUpMaxDist.xyz ) );
		totalUvOffset += screenGrad * ( hz.windAndStrength.w * hz.curlAmplitude * thermalGain * plumeMask );
		minEmitterDepthM = min( minEmitterDepthM, tRay );
		hasActiveEmitter = true;
	}

	float2 safeUvOff =
		clamp( vbfd_metal::sanitizeFinite2( totalUvOffset ), float2( -0.25f ), float2( 0.25f ) );
	float4 refracted;
	if ( useDepthOcclusion && hasActiveEmitter && ( abs( safeUvOff.x ) > 1e-7f || abs( safeUvOff.y ) > 1e-7f ) ) {
		// Depth-tested 2x2 bilinear sample: reject any refracted tap lying on a foreground object
		// strictly closer than the emitting blast/heat-haze plane (tapDepth < emitterDepth).
		const float2 sampleUv = clamp( baseUv + safeUvOff, float2( 0.0f ), float2( 1.0f ) );
		const float fx = sampleUv.x * float( width ) - 0.5f;
		const float fy = sampleUv.y * float( height ) - 0.5f;
		const int32_t x0 = int32_t( floor( fx ) );
		const int32_t y0 = int32_t( floor( fy ) );
		const float tx = clamp( fx - float( x0 ), 0.0f, 1.0f );
		const float ty = clamp( fy - float( y0 ), 0.0f, 1.0f );
		const float bw[4] = { ( 1.0f - tx ) * ( 1.0f - ty ), tx * ( 1.0f - ty ), ( 1.0f - tx ) * ty, tx * ty };
		const int32_t ox[4] = { 0, 1, 0, 1 };
		const int32_t oy[4] = { 0, 0, 1, 1 };
		float4 colAcc = float4( 0.0f );
		float wAcc = 0.0f;
		for ( uint32_t t = 0u; t < 4u; ++t ) {
			const uint32_t sx = uint32_t( clamp( x0 + ox[t], 0, int32_t( width ) - 1 ) );
			const uint32_t sy = uint32_t( clamp( y0 + oy[t], 0, int32_t( height ) - 1 ) );
			const uint32_t sIdx = sy * width + sx;
			const float tapDepth = sceneDepthM[sIdx];
			const bool tapInForeground = isfinite( tapDepth ) && ( tapDepth > 0.0f ) && ( tapDepth < minEmitterDepthM );
			if ( !tapInForeground ) {
				colAcc += sceneColorIn[sIdx] * bw[t];
				wAcc += bw[t];
			}
		}
		if ( wAcc > 1e-4f ) {
			refracted = colAcc / wAcc;
		} else {
			refracted = sceneColorIn[pxIdx];
			safeUvOff = float2( 0.0f );
		}
	} else {
		refracted = vbfd_metal::sampleSceneColorBilinear( sceneColorIn, baseUv + safeUvOff, width, height );
	}
	const float3 outRgb =
		max( vbfd_metal::sanitizeFinite3( refracted.xyz + float3( clamp( condensationAdd, 0.0f, 0.5f ) ) ),
			 float3( 0.0f ) );
	const float4 outCol = float4( outRgb, clamp( length( safeUvOff ), 0.0f, 1.0f ) );

	outDistortedTex.write( outCol, gid );
	if ( ( u.dimsAndFlags.z & kVfxFrameFlagWriteLinearReadback ) != 0u ) {
		outUvOffset[pxIdx] = safeUvOff;
		outDistortedColor[pxIdx] = outCol;
	}
}
