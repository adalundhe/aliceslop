// ============================================================================
// GPU-Driven Indirect Particles, Catmull-Rom Ribbon Trails & Deferred OBB
// Projected Decals (Metal)
//
// Kernels:
//  1. vfxPrepStepKernel    : Prepares indirect dispatch args & resets step counters
//  2. vfxEmitKernel        : Deterministic PCG stratified GPU particle spawner
//  3. vfxStepCompactKernel : Curl-noise + gravity/wind + depth-buffer collision +
//                            256-wide SIMD-group compaction (simd_prefix_exclusive_sum)
//  4. vfxBuildRibbonKernel : Ring-buffered Catmull-Rom view-aligned ribbon builder
//  5. decalProjectKernel   : OBB deferred decal projection with angle fade, RNM
//                            normal blend, roughness/wetness override & material mask
// ============================================================================

#ifndef ORRA_VFX_GPU_VFX_H_INCLUDED
#include "GpuVfx.h"
#endif

using namespace metal;
using namespace engine::vfx;

namespace vfx_detail {

struct VfxDrawIndirectArgsAtomic {
	uint32_t vertexCount;
	atomic_uint instanceCount;
	uint32_t vertexStart;
	uint32_t baseInstance;
};
static_assert( sizeof( VfxDrawIndirectArgsAtomic ) == sizeof( VfxDrawIndirectArgs ),
			   "Atomic draw args mismatch" );

struct VfxSimStatsAtomic {
	atomic_uint aliveCount;
	atomic_uint spawnedCount;
	atomic_uint collidedCount;
	atomic_uint overflowCount;
};
static_assert( sizeof( VfxSimStatsAtomic ) == sizeof( VfxSimStats ), "Atomic stats mismatch" );

inline uint32_t pcgHash( uint32_t v ) {
	uint32_t state = v * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline float rand01( thread uint32_t& rng ) {
	rng = pcgHash( rng );
	return float( rng & 0x00ffffffu ) * ( 1.0f / 16777216.0f );
}

inline float3 randUnitSphere( thread uint32_t& rng ) {
	const float z = rand01( rng ) * 2.0f - 1.0f;
	const float phi = rand01( rng ) * 6.28318530718f;
	const float r = sqrt( max( 1.0f - z * z, 0.0f ) );
	return float3( r * cos( phi ), r * sin( phi ), z );
}

// Smooth 3D value noise for divergence-free curl turbulence.
inline float hash3f( float3 p ) {
	const float3 q = fract( p * 0.1031f );
	const float d = dot( q, q.yzx + 33.33f );
	return fract( ( q.x + q.y + d ) * ( q.z + d ) );
}

inline float valueNoise3( float3 p ) {
	const float3 i = floor( p );
	const float3 f = fract( p );
	const float3 u = f * f * ( 3.0f - 2.0f * f );

	const float n000 = hash3f( i + float3( 0.0f, 0.0f, 0.0f ) );
	const float n100 = hash3f( i + float3( 1.0f, 0.0f, 0.0f ) );
	const float n010 = hash3f( i + float3( 0.0f, 1.0f, 0.0f ) );
	const float n110 = hash3f( i + float3( 1.0f, 1.0f, 0.0f ) );
	const float n001 = hash3f( i + float3( 0.0f, 0.0f, 1.0f ) );
	const float n101 = hash3f( i + float3( 1.0f, 0.0f, 1.0f ) );
	const float n011 = hash3f( i + float3( 0.0f, 1.0f, 1.0f ) );
	const float n111 = hash3f( i + float3( 1.0f, 1.0f, 1.0f ) );

	const float nx00 = mix( n000, n100, u.x );
	const float nx10 = mix( n010, n110, u.x );
	const float nx01 = mix( n001, n101, u.x );
	const float nx11 = mix( n011, n111, u.x );
	const float nxy0 = mix( nx00, nx10, u.y );
	const float nxy1 = mix( nx01, nx11, u.y );
	return mix( nxy0, nxy1, u.z ) * 2.0f - 1.0f;
}

inline float3 potentialField( float3 p ) {
	return float3( valueNoise3( p ), valueNoise3( p + float3( 31.416f, -17.32f, 11.71f ) ),
				   valueNoise3( p + float3( -23.17f, 47.89f, -19.53f ) ) );
}

// Analytical finite-difference 3D Curl Noise (strictly divergence-free!).
inline float3 sampleCurlNoise( float3 worldPosCm, float freq, float timeOffset ) {
	const float3 p = worldPosCm * freq + float3( 0.0f, 0.0f, timeOffset );
	const float eps = 0.05f;
	const float inv2Eps = 0.5f / eps;

	const float3 dx =
		( potentialField( p + float3( eps, 0.0f, 0.0f ) ) - potentialField( p - float3( eps, 0.0f, 0.0f ) ) ) *
		inv2Eps;
	const float3 dy =
		( potentialField( p + float3( 0.0f, eps, 0.0f ) ) - potentialField( p - float3( 0.0f, eps, 0.0f ) ) ) *
		inv2Eps;
	const float3 dz =
		( potentialField( p + float3( 0.0f, 0.0f, eps ) ) - potentialField( p - float3( 0.0f, 0.0f, eps ) ) ) *
		inv2Eps;

	// curl(psi) = (dPsiZ/dy - dPsiY/dz, dPsiX/dz - dPsiZ/dx, dPsiY/dx - dPsiX/dy)
	return float3( dy.z - dz.y, dz.x - dx.z, dx.y - dy.x );
}

inline float reversedZToLinearDepthCm( float revZ, float nearCm, float farCm ) {
	const float z = clamp( revZ, 0.0f, 1.0f );
	return ( nearCm * farCm ) / max( nearCm + z * ( farCm - nearCm ), 1e-4f );
}

// World-space oriented normal blending using decal tangent frame (singularity-free on walls/ceilings).
inline float3 blendWorldDetailNormal( float3 baseN, float3 decalTangentX, float3 localDetailN,
									  float strength ) {
	const float str = saturate( strength );
	float3 t = decalTangentX - baseN * dot( decalTangentX, baseN );
	const float tLen = length( t );
	if ( tLen < 1e-4f ) {
		const float3 upAlt =
			( abs( baseN.z ) > 0.9f ) ? float3( 1.0f, 0.0f, 0.0f ) : float3( 0.0f, 0.0f, 1.0f );
		t = normalize( cross( upAlt, baseN ) );
	} else {
		t /= tLen;
	}
	const float3 b = cross( baseN, t );
	const float3 d = normalize( mix( float3( 0.0f, 0.0f, 1.0f ), localDetailN, str ) );
	return normalize( t * d.x + b * d.y + baseN * d.z );
}

} // namespace vfx_detail

// ============================================================================
// Kernel 1: Prepare Indirect Dispatch Args & Reset Next-Frame Counters
// ============================================================================
kernel void vfxPrepStepKernel( uint gid [[thread_position_in_grid]], constant VfxSimUniforms& u [[buffer( 0 )]],
							   device const VfxDrawIndirectArgs* prevDrawArgs [[buffer( 1 )]],
							   device VfxDrawIndirectArgs* nextDrawArgs [[buffer( 2 )]],
							   device VfxDispatchIndirectArgs* stepDispatchArgs [[buffer( 3 )]],
							   device VfxSimStats* stats [[buffer( 4 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	const uint prevAlive = min( prevDrawArgs->instanceCount, u.maxParticles );
	const uint availSpace = ( prevAlive < u.maxParticles ) ? ( u.maxParticles - prevAlive ) : 0u;
	const uint willSpawn = min( u.emitTotalCount, availSpace );
	const uint overflow = ( u.emitTotalCount > availSpace ) ? ( u.emitTotalCount - availSpace ) : 0u;
	const uint totalToStep = prevAlive + willSpawn;

	nextDrawArgs->vertexCount = 6u;
	nextDrawArgs->instanceCount = 0u;
	nextDrawArgs->vertexStart = 0u;
	nextDrawArgs->baseInstance = 0u;

	stepDispatchArgs->threadgroupsPerGridX = ( totalToStep + 255u ) / 256u;
	stepDispatchArgs->threadgroupsPerGridY = 1u;
	stepDispatchArgs->threadgroupsPerGridZ = 1u;
	stepDispatchArgs->activeCount = totalToStep;

	stats->aliveCount = 0u;
	stats->spawnedCount = willSpawn;
	stats->collidedCount = 0u;
	stats->overflowCount = overflow;
}

// ============================================================================
// Kernel 2: GPU Particle Emitter Spawner (Appends into Free Tail Slots)
// ============================================================================
kernel void vfxEmitKernel( uint gid [[thread_position_in_grid]], constant VfxSimUniforms& u [[buffer( 0 )]],
						   device const GpuParticleEmitter* emitters [[buffer( 1 )]],
						   device const VfxDrawIndirectArgs* prevDrawArgs [[buffer( 2 )]],
						   device GpuParticle* particlesIn [[buffer( 3 )]] ) {
	if ( gid >= u.emitTotalCount ) {
		return;
	}
	const uint prevAlive = min( prevDrawArgs->instanceCount, u.maxParticles );
	const uint dstSlot = prevAlive + gid;
	if ( dstSlot >= u.maxParticles ) {
		return;
	}

	// Locate owning emitter via binary/linear scan over small emitter list (<= 64)
	uint eIdx = 0u;
	for ( uint i = 0u; i < u.emitterCount; ++i ) {
		const uint start = emitters[i].baseOffset;
		if ( gid >= start && gid < start + emitters[i].spawnCount ) {
			eIdx = i;
			break;
		}
	}
	const GpuParticleEmitter em = emitters[eIdx];
	const uint localIdx = gid - em.baseOffset;
	uint32_t rng = vfx_detail::pcgHash( em.seed ^ ( localIdx * 1664525u + u.frameIndex * 1013904223u ) );

	const float3 offsetDir = vfx_detail::randUnitSphere( rng );
	const float radFrac = pow( max( vfx_detail::rand01( rng ), 1e-4f ), 1.0f / 3.0f );
	const float3 spawnPos = em.originRadiusCm.xyz + offsetDir * ( em.originRadiusCm.w * radFrac );

	const float3 velJitter = vfx_detail::randUnitSphere( rng ) * em.baseVelSpread.w;
	const float3 spawnVel = em.baseVelSpread.xyz + velJitter;
	const float lifeJitter = 0.85f + 0.30f * vfx_detail::rand01( rng );

	GpuParticle p;
	p.posAge = float4( spawnPos, 0.0f );
	p.velLife = float4( spawnVel, max( em.lifeDragCurlRest.x * lifeJitter, 0.05f ) );
	p.colorSize = em.colorSize;
	p.auxFlags =
		float4( em.lifeDragCurlRest.y, em.lifeDragCurlRest.w, em.lifeDragCurlRest.z, float( em.flags ) );
	particlesIn[dstSlot] = p;
}

// ============================================================================
// Kernel 3: Indirect Step + Curl Noise + Depth Collision + SIMD Compaction
// 256-thread TG (8 x 32-lane SIMD-groups) -> 1 global atomic per 256 particles!
// ============================================================================
kernel void vfxStepCompactKernel( uint gid [[thread_position_in_grid]],
								  uint tid [[thread_index_in_threadgroup]],
								  uint simdLane [[thread_index_in_simdgroup]],
								  uint simdGroup [[simdgroup_index_in_threadgroup]],
								  constant VfxSimUniforms& u [[buffer( 0 )]],
								  device const VfxDispatchIndirectArgs* dispatchArgs [[buffer( 1 )]],
								  device const GpuParticle* particlesIn [[buffer( 2 )]],
								  device GpuParticle* particlesOut [[buffer( 3 )]],
								  device vfx_detail::VfxDrawIndirectArgsAtomic* nextDrawArgs [[buffer( 4 )]],
								  device vfx_detail::VfxSimStatsAtomic* stats [[buffer( 5 )]],
								  texture2d<float, access::read> texDepth [[texture( 0 )]] ) {
	threadgroup uint tgSimdCounts[8];
	threadgroup uint tgGlobalBase[1];

	const uint totalActive = min( dispatchArgs->activeCount, u.maxParticles );
	const float dt = clamp( u.gravityWindDt.w, 0.0f, 0.1f );

	bool alive = false;
	bool collided = false;
	GpuParticle p;

	if ( gid < totalActive ) {
		p = particlesIn[gid];
		const float nextAge = p.posAge.w + dt;
		const float maxLife = p.velLife.w;
		if ( nextAge < maxLife && all( isfinite( p.posAge ) ) && all( isfinite( p.velLife ) ) ) {
			float3 pos = p.posAge.xyz;
			float3 vel = p.velLife.xyz;
			const float drag = max( p.auxFlags.x, 0.0f );
			const float restitution = saturate( p.auxFlags.y );
			const float curlStrength = p.auxFlags.z;
			const uint pFlags = uint( p.auxFlags.w + 0.5f );

			// 1. Divergence-free 3D curl noise turbulence + gravity/wind
			float3 accel = u.gravityWindDt.xyz;
			if ( abs( curlStrength ) > 1e-4f ) {
				const float3 curl =
					vfx_detail::sampleCurlNoise( pos, u.curlParams.x, u.curlParams.z * u.curlParams.y );
				accel += curl * curlStrength;
			}
			vel = ( vel + accel * dt ) * exp( -drag * dt );
			float3 nextPos = pos + vel * dt;

			// 2. Optional Reversed-Z Depth Buffer Surface Collision
			if ( u.depthCollideEnable != 0u && ( ( pFlags & kVfxParticleDepthCollide ) != 0u ) ) {
				const float4 clip = u.viewProj * float4( nextPos, 1.0f );
				if ( clip.w > u.curlParams.w ) {
					const float3 ndc = clip.xyz / clip.w;
					const float2 uv = float2( ndc.x * 0.5f + 0.5f, 0.5f - ndc.y * 0.5f );
					if ( uv.x >= 0.0f && uv.x <= 1.0f && uv.y >= 0.0f && uv.y <= 1.0f ) {
						const uint dw = max( uint( u.viewportDepth.x ), 1u );
						const uint dh = max( uint( u.viewportDepth.y ), 1u );
						const uint2 px = uint2( clamp( uv * float2( float( dw ), float( dh ) ), float2( 0.0f ),
													   float2( float( dw - 1u ), float( dh - 1u ) ) ) );
						const float sceneRevZ = texDepth.read( px ).r;
						if ( sceneRevZ > 1e-6f ) {
							const float sceneDepth = vfx_detail::reversedZToLinearDepthCm(
								sceneRevZ, u.curlParams.w, u.viewportDepth.z );
							const float partDepth = vfx_detail::reversedZToLinearDepthCm( ndc.z, u.curlParams.w,
																						  u.viewportDepth.z );
							const float pen = partDepth - sceneDepth;
							if ( pen > 0.0f && pen < max( u.viewportDepth.w, 10.0f ) ) {
								// Reconstruct surface normal from neighbor depth taps
								const uint2 pxR = uint2( min( px.x + 1u, dw - 1u ), px.y );
								const uint2 pxD = uint2( px.x, min( px.y + 1u, dh - 1u ) );
								const float zR = texDepth.read( pxR ).r;
								const float zD = texDepth.read( pxD ).r;
								const float2 uvR =
									( float2( pxR ) + 0.5f ) / float2( float( dw ), float( dh ) );
								const float2 uvD =
									( float2( pxD ) + 0.5f ) / float2( float( dw ), float( dh ) );
								const float4 wC = u.invViewProj * float4( ndc.xy, sceneRevZ, 1.0f );
								const float4 wR = u.invViewProj *
												  float4( uvR.x * 2.0f - 1.0f, 1.0f - uvR.y * 2.0f, zR, 1.0f );
								const float4 wD = u.invViewProj *
												  float4( uvD.x * 2.0f - 1.0f, 1.0f - uvD.y * 2.0f, zD, 1.0f );
								const float3 pC = wC.xyz / max( abs( wC.w ), 1e-6f );
								const float3 pR = wR.xyz / max( abs( wR.w ), 1e-6f );
								const float3 pD = wD.xyz / max( abs( wD.w ), 1e-6f );
								float3 surfN = cross( pD - pC, pR - pC );
								const float nLen = length( surfN );
								surfN = ( nLen > 1e-5f ) ? ( surfN / nLen ) : float3( 0.0f, 0.0f, 1.0f );
								if ( dot( surfN, u.cameraPosPad.xyz - pC ) < 0.0f ) {
									surfN = -surfN;
								}
								if ( dot( vel, surfN ) < 0.0f ) {
									vel = reflect( vel, surfN ) * restitution;
								}
								nextPos = pos;
								collided = true;
							}
						}
					}
				}
			}

			if ( all( isfinite( nextPos ) ) && all( isfinite( vel ) ) ) {
				p.posAge = float4( nextPos, nextAge );
				p.velLife = float4( vel, maxLife );
				alive = true;
			}
		}
	}

	// Lock-free 256-thread SIMD-group stream compaction (1 global atomic per TG!)
	const uint laneAlive = alive ? 1u : 0u;
	const uint laneOff = simd_prefix_exclusive_sum( laneAlive );
	const uint simdTotal = simd_sum( laneAlive );
	const uint simdCollided = simd_sum( collided ? 1u : 0u );

	if ( simdLane == 0u ) {
		tgSimdCounts[simdGroup] = simdTotal;
		if ( simdCollided > 0u ) {
			atomic_fetch_add_explicit( &stats->collidedCount, simdCollided, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint groupBase = 0u;
	for ( uint s = 0u; s < simdGroup; ++s ) {
		groupBase += tgSimdCounts[s];
	}
	if ( tid == 0u ) {
		uint tgTotal = 0u;
		for ( uint s = 0u; s < 8u; ++s ) {
			tgTotal += tgSimdCounts[s];
		}
		if ( tgTotal > 0u ) {
			const uint base =
				atomic_fetch_add_explicit( &nextDrawArgs->instanceCount, tgTotal, memory_order_relaxed );
			atomic_fetch_add_explicit( &stats->aliveCount, tgTotal, memory_order_relaxed );
			tgGlobalBase[0] = base;
		} else {
			tgGlobalBase[0] = u.maxParticles;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( alive ) {
		const uint dst = tgGlobalBase[0] + groupBase + laneOff;
		if ( dst < u.maxParticles ) {
			particlesOut[dst] = p;
		}
	}
}

inline RibbonSpinePoint loadRibbonPoint( device const RibbonSpinePoint* ringPoints, uint ringHead,
										 uint pointCount, uint cap, uint logicalIdx ) {
	const uint clamped = min( logicalIdx, pointCount - 1u );
	return ringPoints[( ringHead + clamped ) % cap];
}

// ============================================================================
// Kernel 4: Catmull-Rom View-Aligned Ribbon / Sword-Arc Trail Builder
// Expands N ring-buffered spine points into (N - 1) * 6 camera-facing vertices
// ============================================================================
kernel void vfxBuildRibbonKernel( uint gid [[thread_position_in_grid]],
								  constant RibbonUniforms& u [[buffer( 0 )]],
								  device const RibbonSpinePoint* ringPoints [[buffer( 1 )]],
								  device RibbonVertex* outVertices [[buffer( 2 )]] ) {
	if ( u.pointCount < 2u || gid >= ( u.pointCount - 1u ) ) {
		return;
	}
	const uint cap = max( u.ringCapacity, 2u );

	const uint i0 = ( gid > 0u ) ? ( gid - 1u ) : 0u;
	const uint i1 = gid;
	const uint i2 = gid + 1u;
	const uint i3 = min( gid + 2u, u.pointCount - 1u );

	const RibbonSpinePoint p0 = loadRibbonPoint( ringPoints, u.ringHead, u.pointCount, cap, i0 );
	const RibbonSpinePoint p1 = loadRibbonPoint( ringPoints, u.ringHead, u.pointCount, cap, i1 );
	const RibbonSpinePoint p2 = loadRibbonPoint( ringPoints, u.ringHead, u.pointCount, cap, i2 );
	const RibbonSpinePoint p3 = loadRibbonPoint( ringPoints, u.ringHead, u.pointCount, cap, i3 );

	// Smooth Catmull-Rom tangents at endpoints i1 and i2
	float3 t1 = 0.5f * ( p2.posWidth.xyz - p0.posWidth.xyz );
	if ( length( t1 ) < 1e-4f ) {
		t1 = p2.posWidth.xyz - p1.posWidth.xyz;
	}
	t1 = ( length( t1 ) > 1e-5f ) ? normalize( t1 ) : float3( 1.0f, 0.0f, 0.0f );

	float3 t2 = 0.5f * ( p3.posWidth.xyz - p1.posWidth.xyz );
	if ( length( t2 ) < 1e-4f ) {
		t2 = p2.posWidth.xyz - p1.posWidth.xyz;
	}
	t2 = ( length( t2 ) > 1e-5f ) ? normalize( t2 ) : t1;

	// Camera-facing side vectors perpendicular to tangent & view direction
	const float3 camDelta1 = u.cameraPosStretch.xyz - p1.posWidth.xyz;
	const float3 camDelta2 = u.cameraPosStretch.xyz - p2.posWidth.xyz;
	const float3 toCam1 = ( length( camDelta1 ) > 1e-5f ) ? normalize( camDelta1 ) : float3( 0.0f, 0.0f, 1.0f );
	const float3 toCam2 = ( length( camDelta2 ) > 1e-5f ) ? normalize( camDelta2 ) : toCam1;

	float3 side1 = cross( t1, toCam1 );
	side1 = ( length( side1 ) > 1e-5f ) ? normalize( side1 ) : float3( 0.0f, 0.0f, 1.0f );
	float3 side2 = cross( t2, toCam2 );
	side2 = ( length( side2 ) > 1e-5f ) ? normalize( side2 ) : side1;

	// Velocity-stretched U coordinates along the ribbon trail
	const float segRatio = 1.0f / float( u.pointCount - 1u );
	const float speedStretch1 = 1.0f + length( p1.velAge.xyz ) * u.cameraPosStretch.w;
	const float speedStretch2 = 1.0f + length( p2.velAge.xyz ) * u.cameraPosStretch.w;
	const float u1 = float( i1 ) * segRatio * speedStretch1;
	const float u2 = float( i2 ) * segRatio * speedStretch2;

	// Smooth width taper at trail tail
	const float hw1 = p1.posWidth.w * ( 1.0f - saturate( p1.velAge.w ) * 0.85f );
	const float hw2 = p2.posWidth.w * ( 1.0f - saturate( p2.velAge.w ) * 0.85f );

	RibbonVertex v1L{ float4( p1.posWidth.xyz - side1 * hw1, u1 ), p1.colorAlpha, float4( t1, 0.0f ) };
	RibbonVertex v1R{ float4( p1.posWidth.xyz + side1 * hw1, u1 ), p1.colorAlpha, float4( t1, 1.0f ) };
	RibbonVertex v2L{ float4( p2.posWidth.xyz - side2 * hw2, u2 ), p2.colorAlpha, float4( t2, 0.0f ) };
	RibbonVertex v2R{ float4( p2.posWidth.xyz + side2 * hw2, u2 ), p2.colorAlpha, float4( t2, 1.0f ) };

	const uint baseV = gid * 6u;
	outVertices[baseV + 0u] = v1L;
	outVertices[baseV + 1u] = v1R;
	outVertices[baseV + 2u] = v2R;
	outVertices[baseV + 3u] = v1L;
	outVertices[baseV + 4u] = v2R;
	outVertices[baseV + 5u] = v2L;
}

// ============================================================================
// Kernel 5: Clustered Deferred OBB Projected Decals
// Strict OBB containment (pixels outside OBB are 100% untouched), angle fade,
// RNM normal blend, roughness/wetness override & receiver material-ID masking
// ============================================================================
kernel void decalProjectKernel( uint2 gid [[thread_position_in_grid]],
								constant DecalUniforms& u [[buffer( 0 )]],
								device const ProjectedDecal* decals [[buffer( 1 )]],
								texture2d<float, access::read> texDepth [[texture( 0 )]],
								texture2d<half, access::read> inAlbedoMat [[texture( 1 )]],
								texture2d<half, access::read> inNormalRough [[texture( 2 )]],
								texture2d<half, access::read> inWetness [[texture( 3 )]],
								texture2d<half, access::write> outAlbedoMat [[texture( 4 )]],
								texture2d<half, access::write> outNormalRough [[texture( 5 )]],
								texture2d<half, access::write> outWetness [[texture( 6 )]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) {
		return;
	}

	const half4 srcAlbedoMat = inAlbedoMat.read( gid );
	const half4 srcNormalRough = inNormalRough.read( gid );
	const half4 srcWet = inWetness.read( gid );

	const float revZ = texDepth.read( gid ).r;
	if ( revZ <= 1e-6f || u.decalCount == 0u ) {
		outAlbedoMat.write( srcAlbedoMat, gid );
		outNormalRough.write( srcNormalRough, gid );
		outWetness.write( srcWet, gid );
		return;
	}

	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.width ), float( u.height ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, revZ, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );

	float3 albedo = float3( srcAlbedoMat.rgb );
	const uint receiverMatId = min( uint( float( srcAlbedoMat.a ) * 31.0f + 0.5f ), 31u );
	float3 normal = normalize( float3( srcNormalRough.xyz ) );
	float roughness = float( srcNormalRough.w );
	float wetness = float( srcWet.x );

	const uint count = u.decalCount;
	for ( uint i = 0u; i < count; ++i ) {
		const ProjectedDecal d = decals[i];

		// Material-aware bitmask gate
		if ( ( d.materialMask & ( 1u << receiverMatId ) ) == 0u ) {
			continue;
		}

		// Strict OBB containment test in unit decal space [-0.5, +0.5]^3
		const float3 local = ( d.worldToDecal * float4( worldPos, 1.0f ) ).xyz;
		if ( abs( local.x ) > 0.5f || abs( local.y ) > 0.5f || abs( local.z ) > 0.5f ) {
			continue;
		}

		// Angle fade against decal projection normal (local +Z axis in world space)
		const float3 decalAxis = normalize( ( d.decalToWorld * float4( 0.0f, 0.0f, 1.0f, 0.0f ) ).xyz );
		const float angleCos = abs( dot( normal, decalAxis ) );
		const float angleFade = smoothstep( d.fadeStyleParams.x,
											max( d.fadeStyleParams.y, d.fadeStyleParams.x + 1e-4f ), angleCos );
		if ( angleFade <= 1e-4f ) {
			continue;
		}

		// Procedural decal pattern + soft OBB radial/depth falloff
		const float2 duv = local.xy + 0.5f;
		const float2 centered = local.xy * 2.0f; // [-1..1]
		const float radial = length( centered );
		const float zFade = 1.0f - smoothstep( 0.35f, 0.5f, abs( local.z ) );
		const float softness = max( d.fadeStyleParams.z, 0.02f );
		const uint style = uint( d.fadeStyleParams.w + 0.5f );

		float shapeMask = 1.0f - smoothstep( 1.0f - softness, 1.0f, radial );
		float3 localDetailN = float3( 0.0f, 0.0f, 1.0f );

		if ( style == kDecalStyleBladeGouge ) {
			// Crisp directional slash groove along local X with raised beveled lips
			const float slash = 1.0f - smoothstep( 0.04f, 0.16f, abs( centered.y ) );
			const float endTaper = 1.0f - smoothstep( 0.65f, 0.98f, abs( centered.x ) );
			shapeMask = slash * endTaper;
			localDetailN = normalize( float3( 0.0f, clamp( centered.y * 4.0f, -0.8f, 0.8f ), 0.6f ) );
		} else if ( style == kDecalStyleWetStreak ) {
			// Elongated rain/liquid drip streak along local Y
			const float streak = 1.0f - smoothstep( 0.12f, 0.35f, abs( centered.x ) );
			const float tail = 1.0f - smoothstep( 0.5f, 1.0f, abs( centered.y ) );
			shapeMask = streak * tail;
		} else if ( style == kDecalStyleSplatter ) {
			// Organic blood/mud splatter with high-frequency angular lobes
			const float ang = atan2( centered.y, centered.x );
			const float lobe = 0.72f + 0.22f * sin( ang * 5.0f + duv.x * 3.0f ) * cos( ang * 3.0f );
			shapeMask = 1.0f - smoothstep( lobe - softness, lobe, radial );
		}

		const float alpha = saturate( d.albedoAlpha.a * shapeMask * angleFade * zFade );
		if ( alpha <= 1e-4f ) {
			continue;
		}

		if ( ( d.flags & kDecalFlagAffectAlbedo ) != 0u ) {
			albedo = mix( albedo, d.albedoAlpha.rgb, alpha );
		}
		if ( ( d.flags & kDecalFlagAffectNormal ) != 0u && d.surfaceOverrides.w > 1e-4f ) {
			const float3 decalTangentX = normalize( ( d.decalToWorld * float4( 1.0f, 0.0f, 0.0f, 0.0f ) ).xyz );
			normal = vfx_detail::blendWorldDetailNormal( normal, decalTangentX, localDetailN,
														 d.surfaceOverrides.w * alpha );
		}
		if ( ( d.flags & kDecalFlagAffectRoughWet ) != 0u ) {
			roughness = mix( roughness, d.surfaceOverrides.x, saturate( d.surfaceOverrides.y * alpha ) );
			wetness = saturate( wetness + d.surfaceOverrides.z * alpha );
		}
	}

	outAlbedoMat.write( half4( half3( albedo ), srcAlbedoMat.a ), gid );
	outNormalRough.write( half4( half3( normal ), half( roughness ) ), gid );
	outWetness.write( half4( half( wetness ), srcWet.y, srcWet.z, srcWet.w ), gid );
}
