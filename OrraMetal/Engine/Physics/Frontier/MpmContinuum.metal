#include <metal_stdlib>
#include "MpmContinuum.h"

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::detail;

// ===========================================================================
// GPU MLS-MPM Multi-Material Continuum Solver (Apple M5 Max 40-Core Metal)
//
// Pass 0: mpmClearGrid    — Zero fixed-point grid nodes + collider feedback
// Pass 1: mpmP2G          — Unpack 48B particle, evaluate unified 4-law stress
//                           (Elastic / Snow & Drucker-Prager Mud / Brittle / Liquid),
//                           scatter mass & fused stress+APIC momentum to 3x3x3 nodes
//                           via associative int32 fixed-point atomics!
// Pass 2: mpmGridUpdate   — Convert grid momentum -> velocity IN-PLACE (zero double
//                           grid buffer!), apply gravity, boundary walls, and two-way
//                           capsule/sphere/plane collider impulse + Newton's-3rd-law
//                           reaction impulse feedback!
// Pass 3: mpmG2P          — Gather B-spline velocity + APIC affine gradient C,
//                           advance position + deformation gradient F / liquid J,
//                           repack compact 48B SoA particle state!
// ===========================================================================

inline uint32_t mpmGridLinearIdx( uint32_t x, uint32_t y, uint32_t z, constant MpmGridParams& g ) {
	return ( z * g.dimY + y ) * g.dimX + x;
}

// Wraparound-proof saturating 32-bit unsigned atomic add for non-negative grid mass.
inline void mpmAtomicAddSatU32( device atomic_uint* addr, uint32_t delta ) {
	if ( delta == 0u )
		return;
	uint32_t cur = atomic_load_explicit( addr, memory_order_relaxed );
	for ( ;; ) {
		const uint32_t next = ( cur > ( 0xFFFFFFFFu - delta ) ) ? 0xFFFFFFFFu : ( cur + delta );
		if ( next == cur )
			return;
		if ( atomic_compare_exchange_weak_explicit( addr, &cur, next, memory_order_relaxed,
													memory_order_relaxed ) ) {
			return;
		}
	}
}

// Wraparound-proof saturating 32-bit signed atomic add (stored in uint32 bits) for grid momentum.
inline void mpmAtomicAddSatI32( device atomic_uint* addr, int32_t delta ) {
	if ( delta == 0 )
		return;
	uint32_t curBits = atomic_load_explicit( addr, memory_order_relaxed );
	for ( ;; ) {
		const int32_t cur = as_type<int32_t>( curBits );
		int32_t next;
		if ( delta > 0 ) {
			next = ( cur > ( 2147483647 - delta ) ) ? 2147483647 : ( cur + delta );
		} else {
			next = ( cur < ( -2147483647 - delta ) ) ? -2147483647 : ( cur + delta );
		}
		const uint32_t nextBits = as_type<uint32_t>( next );
		if ( nextBits == curBits )
			return;
		if ( atomic_compare_exchange_weak_explicit( addr, &curBits, nextBits, memory_order_relaxed,
													memory_order_relaxed ) ) {
			return;
		}
	}
}

// Wraparound-proof saturating 32-bit signed atomic add on device atomic_int* for collider feedback.
inline void mpmAtomicAddSatSigned( device atomic_int* addr, int32_t delta ) {
	if ( delta == 0 )
		return;
	int32_t cur = atomic_load_explicit( addr, memory_order_relaxed );
	for ( ;; ) {
		int32_t next;
		if ( delta > 0 ) {
			next = ( cur > ( 2147483647 - delta ) ) ? 2147483647 : ( cur + delta );
		} else {
			next = ( cur < ( -2147483647 - delta ) ) ? -2147483647 : ( cur + delta );
		}
		if ( next == cur )
			return;
		if ( atomic_compare_exchange_weak_explicit( addr, &cur, next, memory_order_relaxed,
													memory_order_relaxed ) ) {
			return;
		}
	}
}

// Exact overflow-free 32-lane SIMD sum of int32 values into int64 via 16-bit split reduction.
inline int64_t mpmSimdSumExactI64( int32_t v ) {
	const uint32_t loSum = simd_sum( uint32_t( v ) & 0xFFFFu );
	const int32_t hiSum = simd_sum( v >> 16 );
	return ( int64_t( hiSum ) << 16 ) + int64_t( loSum );
}

inline void mpmScatterNodeGlobal( device atomic_uint* gridAtomic, uint32_t linearNode, uint32_t totalNodes,
								  bool useFlip, uint32_t im, int32_t ipx, int32_t ipy, int32_t ipz,
								  int32_t ikx, int32_t iky, int32_t ikz ) {
	const uint32_t nodeIdx = linearNode * 4u;
	if ( im != 0u )
		mpmAtomicAddSatU32( &gridAtomic[nodeIdx + 0u], im );
	if ( ipx != 0 )
		mpmAtomicAddSatI32( &gridAtomic[nodeIdx + 1u], ipx );
	if ( ipy != 0 )
		mpmAtomicAddSatI32( &gridAtomic[nodeIdx + 2u], ipy );
	if ( ipz != 0 )
		mpmAtomicAddSatI32( &gridAtomic[nodeIdx + 3u], ipz );
	if ( useFlip ) {
		const uint32_t kinIdx = ( totalNodes + linearNode ) * 4u;
		if ( ikx != 0 )
			mpmAtomicAddSatI32( &gridAtomic[kinIdx + 1u], ikx );
		if ( iky != 0 )
			mpmAtomicAddSatI32( &gridAtomic[kinIdx + 2u], iky );
		if ( ikz != 0 )
			mpmAtomicAddSatI32( &gridAtomic[kinIdx + 3u], ikz );
	}
}

kernel void mpmClearGrid( device uint4* grid [[buffer( 0 )]], device MpmColliderFeedbackGpu* feedback [[buffer( 1 )]],
						  constant MpmGridParams& g [[buffer( 2 )]], uint gid [[thread_position_in_grid]] ) {
	const uint totalNodes = g.dimX * g.dimY * g.dimZ;
	if ( gid < totalNodes ) {
		grid[gid] = uint4( 0u );
		if ( g.picFlipBlend > 1.e-6f )
			grid[totalNodes + gid] = uint4( 0u );
	}
	if ( g.stepIndex == 0u && gid < g.colliderCount ) {
		feedback[gid].impulseMicroNsX = 0;
		feedback[gid].impulseMicroNsY = 0;
		feedback[gid].impulseMicroNsZ = 0;
		feedback[gid].contactNodeCount = 0;
	}
}

kernel void mpmP2G( device uint4* pStream0 [[buffer( 0 )]], device uint4* pStream1 [[buffer( 1 )]],
					device uint4* pStream2 [[buffer( 2 )]], device atomic_uint* gridAtomic [[buffer( 3 )]],
					const device MpmMaterialGpu* materials [[buffer( 4 )]],
					constant MpmGridParams& g [[buffer( 5 )]], uint pid [[thread_position_in_grid]],
					uint lTid [[thread_index_in_threadgroup]], uint tpg [[threads_per_threadgroup]] ) {
	// 512-slot 2-way associative spatial TG-SRAM cache (16.0 KiB < 32 KiB) coalesces particle
	// contributions on-chip before flushing via wraparound-proof saturating global atomics.
	constexpr uint32_t kMpmCacheSlots = 512u;
	threadgroup atomic_uint sTag[kMpmCacheSlots];
	threadgroup atomic_uint sMass[kMpmCacheSlots];
	threadgroup atomic_int sPx[kMpmCacheSlots];
	threadgroup atomic_int sPy[kMpmCacheSlots];
	threadgroup atomic_int sPz[kMpmCacheSlots];
	threadgroup atomic_int sKx[kMpmCacheSlots];
	threadgroup atomic_int sKy[kMpmCacheSlots];
	threadgroup atomic_int sKz[kMpmCacheSlots];

	const bool useFlip = ( g.picFlipBlend > 1.e-6f );
	const uint32_t safeTpg = max( tpg, 1u );
	const uint32_t maxSafeU32 = 0xFFFFFFFFu / safeTpg;
	const int32_t maxSafeI32 = int32_t( 2147483647u / safeTpg );
	const uint32_t totalNodes = g.dimX * g.dimY * g.dimZ;

	for ( uint32_t s = lTid; s < kMpmCacheSlots; s += safeTpg ) {
		atomic_store_explicit( &sTag[s], 0xFFFFFFFFu, memory_order_relaxed );
		atomic_store_explicit( &sMass[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sPx[s], 0, memory_order_relaxed );
		atomic_store_explicit( &sPy[s], 0, memory_order_relaxed );
		atomic_store_explicit( &sPz[s], 0, memory_order_relaxed );
		if ( useFlip ) {
			atomic_store_explicit( &sKx[s], 0, memory_order_relaxed );
			atomic_store_explicit( &sKy[s], 0, memory_order_relaxed );
			atomic_store_explicit( &sKz[s], 0, memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( pid < g.particleCount ) {
		MpmParticleUnpacked p = unpackParticle48( pStream0[pid], pStream1[pid], pStream2[pid], g );
		if ( ( p.flags & MpmParticleActive ) != 0u ) {
			const uint32_t matIdx = p.materialId < g.materialCount ? p.materialId : 0u;
			const MpmMaterialGpu mat = materials[matIdx];

			// Unified multi-material stress + plasticity/damage update.
			MpmMat3 F = p.F;
			float jpOrDamage = p.jpOrDamage;
			const MpmMat3 tau =
				mpmApplyPlasticityAndStress( F, jpOrDamage, p.C, mat, p.flags, g.dtS, g.stylizeFractureGain );

			// Persist plasticity / damage modification on F and jpOrDamage back to particle streams.
			if ( mat.constitutiveModel == MpmModelSnowGranular || mat.constitutiveModel == MpmModelBrittle ) {
				p.F = F;
				p.jpOrDamage = jpOrDamage;
				uint4 s0, s1, s2;
				packParticle48( p, g, s0, s1, s2 );
				pStream0[pid] = s0;
				pStream1[pid] = s1;
				pStream2[pid] = s2;
			}

			const float mass = mat.densityKgM3 * g.particleVol0;
			const float stressFactor = -g.dtS * g.particleVol0 * 4.f * g.invDxM * g.invDxM;
			// Liquid splash stylization cleanly modulates pressure-driven momentum transfer when > 1.
			const float gain = ( mat.constitutiveModel == MpmModelLiquid ) ? g.stylizeSplashGain : 1.f;
			const MpmMat3 Q = mpmAdd( mpmScale( tau, stressFactor * gain ), mpmScale( p.C, mass ) );

			const float3 xp = ( p.pos - float3( g.originX, g.originY, g.originZ ) ) * g.invDxM;
			const int3 maxBase = int3( int( g.dimX ) - 3, int( g.dimY ) - 3, int( g.dimZ ) - 3 );
			const int3 base = clamp( int3( floor( xp - 0.5f ) ), int3( 0 ), max( int3( 0 ), maxBase ) );
			const float3 fx = xp - float3( base );

			const float3 w0 = 0.5f * ( 1.5f - fx ) * ( 1.5f - fx );
			const float3 w1 = 0.75f - ( fx - 1.0f ) * ( fx - 1.0f );
			const float3 w2 = 0.5f * ( fx - 0.5f ) * ( fx - 0.5f );
			const float wx[3] = { w0.x, w1.x, w2.x };
			const float wy[3] = { w0.y, w1.y, w2.y };
			const float wz[3] = { w0.z, w1.z, w2.z };

			const float3 mv = p.vel * mass;
			const MpmMat3 massC = mpmScale( p.C, mass );
			for ( int dz = 0; dz < 3; ++dz ) {
				const float wzv = wz[dz];
				const float dposZ = ( float( dz ) - fx.z ) * g.dxM;
				const uint32_t gz = uint32_t( base.z + dz );
				for ( int dy = 0; dy < 3; ++dy ) {
					const float wyz = wy[dy] * wzv;
					const float dposY = ( float( dy ) - fx.y ) * g.dxM;
					const uint32_t gy = uint32_t( base.y + dy );
					const uint32_t rowBase = ( gz * g.dimY + gy ) * g.dimX + uint32_t( base.x );
					const uint32_t hZY = ( ( ( gz ^ ( gy >> 3u ) ^ ( gy >> 4u ) ) & 3u ) << 7u );
					for ( int dx = 0; dx < 3; ++dx ) {
						const float weight = wx[dx] * wyz;
						if ( weight <= 1.e-8f )
							continue;
						const float3 dpos = float3( ( float( dx ) - fx.x ) * g.dxM, dposY, dposZ );
						const float3 mom = weight * ( mv + mpmMulVec( Q, dpos ) );
						const float wm = weight * mass;

						const float wmSafe = isfinite( wm ) ? wm : 0.f;
						const float mxSafe = isfinite( mom.x ) ? mom.x : 0.f;
						const float mySafe = isfinite( mom.y ) ? mom.y : 0.f;
						const float mzSafe = isfinite( mom.z ) ? mom.z : 0.f;
						const uint32_t im = uint32_t( rint( clamp( wmSafe * g.massFixedScale, 0.f, 4.0e9f ) ) );
						const int32_t ipx = int32_t( rint( clamp( mxSafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
						const int32_t ipy = int32_t( rint( clamp( mySafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
						const int32_t ipz = int32_t( rint( clamp( mzSafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );

						int32_t ikx = 0, iky = 0, ikz = 0;
						if ( useFlip ) {
							const float3 kinMom = weight * ( mv + mpmMulVec( massC, dpos ) );
							const float kxSafe = isfinite( kinMom.x ) ? kinMom.x : 0.f;
							const float kySafe = isfinite( kinMom.y ) ? kinMom.y : 0.f;
							const float kzSafe = isfinite( kinMom.z ) ? kinMom.z : 0.f;
							ikx = int32_t( rint( clamp( kxSafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
							iky = int32_t( rint( clamp( kySafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
							ikz = int32_t( rint( clamp( kzSafe * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
						}

						if ( im == 0u && ipx == 0 && ipy == 0 && ipz == 0 && ikx == 0 && iky == 0 && ikz == 0 )
							continue;

						const uint32_t gx = uint32_t( base.x + dx );
						const uint32_t linearNode = rowBase + uint32_t( dx );
						const bool safeForTg =
							( im <= maxSafeU32 ) && ( ipx >= -maxSafeI32 && ipx <= maxSafeI32 ) &&
							( ipy >= -maxSafeI32 && ipy <= maxSafeI32 ) &&
							( ipz >= -maxSafeI32 && ipz <= maxSafeI32 ) &&
							( !useFlip || ( ikx >= -maxSafeI32 && ikx <= maxSafeI32 &&
											iky >= -maxSafeI32 && iky <= maxSafeI32 &&
											ikz >= -maxSafeI32 && ikz <= maxSafeI32 ) );

						bool cached = false;
						if ( safeForTg ) {
							const uint32_t h0 =
								hZY | ( ( ( gy ^ ( gx >> 4u ) ) & 7u ) << 4u ) | ( ( gx ^ ( gz >> 2u ) ) & 15u );
							for ( uint32_t probe = 0u; probe < 2u; ++probe ) {
								const uint32_t slot = h0 ^ probe;
								uint32_t curTag = atomic_load_explicit( &sTag[slot], memory_order_relaxed );
								while ( curTag == 0xFFFFFFFFu ) {
									if ( atomic_compare_exchange_weak_explicit(
											 &sTag[slot], &curTag, linearNode, memory_order_relaxed,
											 memory_order_relaxed ) ) {
										curTag = linearNode;
										break;
									}
								}
								if ( curTag == linearNode ) {
									if ( im != 0u )
										atomic_fetch_add_explicit( &sMass[slot], im, memory_order_relaxed );
									if ( ipx != 0 )
										atomic_fetch_add_explicit( &sPx[slot], ipx, memory_order_relaxed );
									if ( ipy != 0 )
										atomic_fetch_add_explicit( &sPy[slot], ipy, memory_order_relaxed );
									if ( ipz != 0 )
										atomic_fetch_add_explicit( &sPz[slot], ipz, memory_order_relaxed );
									if ( useFlip ) {
										if ( ikx != 0 )
											atomic_fetch_add_explicit( &sKx[slot], ikx, memory_order_relaxed );
										if ( iky != 0 )
											atomic_fetch_add_explicit( &sKy[slot], iky, memory_order_relaxed );
										if ( ikz != 0 )
											atomic_fetch_add_explicit( &sKz[slot], ikz, memory_order_relaxed );
									}
									cached = true;
									break;
								}
							}
						}
						if ( !cached ) {
							mpmScatterNodeGlobal( gridAtomic, linearNode, totalNodes, useFlip, im, ipx, ipy, ipz,
												  ikx, iky, ikz );
						}
					}
				}
			}
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );
	for ( uint32_t s = lTid; s < kMpmCacheSlots; s += safeTpg ) {
		const uint32_t node = atomic_load_explicit( &sTag[s], memory_order_relaxed );
		if ( node == 0xFFFFFFFFu )
			continue;
		const uint32_t im = atomic_load_explicit( &sMass[s], memory_order_relaxed );
		const int32_t ipx = atomic_load_explicit( &sPx[s], memory_order_relaxed );
		const int32_t ipy = atomic_load_explicit( &sPy[s], memory_order_relaxed );
		const int32_t ipz = atomic_load_explicit( &sPz[s], memory_order_relaxed );
		const int32_t ikx = useFlip ? atomic_load_explicit( &sKx[s], memory_order_relaxed ) : 0;
		const int32_t iky = useFlip ? atomic_load_explicit( &sKy[s], memory_order_relaxed ) : 0;
		const int32_t ikz = useFlip ? atomic_load_explicit( &sKz[s], memory_order_relaxed ) : 0;
		mpmScatterNodeGlobal( gridAtomic, node, totalNodes, useFlip, im, ipx, ipy, ipz, ikx, iky, ikz );
	}
}

inline void evaluateColliderSdf( MpmColliderGpu c, float3 pos, thread float& outPhi, thread float3& outNormal ) {
	const uint32_t type = as_type<uint32_t>( c.p1AndType.w );
	if ( type == MpmColliderSphere ) {
		const float3 d = pos - c.p0AndRadiusM.xyz;
		const float len = length( d );
		outNormal = len > 1.e-6f ? ( d / len ) : float3( 0.f, 0.f, 1.f );
		outPhi = len - c.p0AndRadiusM.w;
		return;
	}
	if ( type == MpmColliderCapsule ) {
		const float3 a = c.p0AndRadiusM.xyz;
		const float3 b = c.p1AndType.xyz;
		const float3 ab = b - a;
		const float ab2 = max( 1.e-10f, dot( ab, ab ) );
		const float t = clamp( dot( pos - a, ab ) / ab2, 0.f, 1.f );
		const float3 closest = a + ab * t;
		const float3 d = pos - closest;
		const float len = length( d );
		outNormal = len > 1.e-6f ? ( d / len ) : float3( 0.f, 0.f, 1.f );
		outPhi = len - c.p0AndRadiusM.w;
		return;
	}
	// Plane: dot(n, pos) - d
	const float3 rawN = c.p1AndType.xyz;
	const float nLen = length( rawN );
	const float3 n = ( nLen > 1.e-6f ) ? ( rawN / nLen ) : float3( 0.f, 0.f, 1.f );
	outNormal = n;
	outPhi = dot( n, pos ) - c.extra.y;
}

kernel void mpmGridUpdate( device uint4* gridRaw [[buffer( 0 )]], const device MpmColliderGpu* colliders [[buffer( 1 )]],
						   device atomic_int* feedbackAtomic [[buffer( 2 )]],
						   constant MpmGridParams& g [[buffer( 3 )]], uint3 tid [[thread_position_in_grid]],
						   uint3 lTid3 [[thread_position_in_threadgroup]], uint3 tgDims [[threads_per_threadgroup]],
						   uint lTid [[thread_index_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
						   uint laneId [[thread_index_in_simdgroup]], uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup int64_t sFbX[32];
	threadgroup int64_t sFbY[32];
	threadgroup int64_t sFbZ[32];
	threadgroup int32_t sFbC[32];

	const bool inBounds = ( tid.x < g.dimX && tid.y < g.dimY && tid.z < g.dimZ );
	const uint32_t totalNodes = g.dimX * g.dimY * g.dimZ;
	const bool useFlip = ( g.picFlipBlend > 1.e-6f );
	const uint32_t idx = inBounds ? mpmGridLinearIdx( tid.x, tid.y, tid.z, g ) : 0u;

	uint4 raw = uint4( 0u );
	bool activeNode = false;
	if ( inBounds ) {
		raw = gridRaw[idx];
		if ( raw.x == 0u ) {
			gridRaw[idx] = as_type<uint4>( float4( 0.f ) );
			if ( useFlip )
				gridRaw[totalNodes + idx] = as_type<uint4>( float4( 0.f ) );
		} else {
			activeNode = true;
		}
	}

	// Fast exit when no colliders exist (no barriers needed below).
	if ( g.colliderCount == 0u && !activeNode )
		return;

	float mass = 0.f;
	float3 vOld = float3( 0.f );
	float3 vel = float3( 0.f );
	float3 nodePos = float3( 0.f );
	if ( activeNode ) {
		mass = float( raw.x ) * g.invMassFixedScale;
		const float3 mom =
			float3( float( as_type<int32_t>( raw.y ) ), float( as_type<int32_t>( raw.z ) ),
					float( as_type<int32_t>( raw.w ) ) ) *
			g.invMomFixedScale;
		if ( useFlip ) {
			const uint4 rawKin = gridRaw[totalNodes + idx];
			vOld = ( float3( float( as_type<int32_t>( rawKin.y ) ), float( as_type<int32_t>( rawKin.z ) ),
							 float( as_type<int32_t>( rawKin.w ) ) ) *
					 g.invMomFixedScale ) /
				   mass;
		}
		vel = ( mom / mass ) + float3( g.gravityX, g.gravityY, g.gravityZ ) * g.dtS;
		vel *= g.velocityDamping;
		nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
						  g.originZ + float( tid.z ) * g.dxM );
	}

	// Two-way rigid-body / character-foot collider coupling with TG-AABB early reject and
	// TG-coalesced reaction impulse feedback (at most 1 global atomic per component per TG!).
	if ( g.colliderCount > 0u ) {
		if ( lTid < 32u ) {
			sFbX[lTid] = int64_t( 0 );
			sFbY[lTid] = int64_t( 0 );
			sFbZ[lTid] = int64_t( 0 );
			sFbC[lTid] = 0;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		const uint3 tgBase = tid - lTid3;
		const float3 tgMin = float3( g.originX + float( tgBase.x ) * g.dxM, g.originY + float( tgBase.y ) * g.dxM,
									 g.originZ + float( tgBase.z ) * g.dxM );
		const float3 tgMax = tgMin + float3( float( tgDims.x ), float( tgDims.y ), float( tgDims.z ) ) * g.dxM;
		const uint32_t nSg = min( sgCount, 32u );

		for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
			const MpmColliderGpu col = colliders[cIdx];
			if ( col.extra.z <= 0.f )
				continue;

			// Uniform threadgroup-level AABB reject skips non-overlapping tiles with zero SDF evals/barriers.
			const uint32_t cType = as_type<uint32_t>( col.p1AndType.w );
			if ( cType == MpmColliderSphere ) {
				const float3 cPos = col.p0AndRadiusM.xyz;
				const float r = max( 0.f, col.p0AndRadiusM.w );
				if ( cPos.x + r < tgMin.x || cPos.x - r > tgMax.x || cPos.y + r < tgMin.y ||
					 cPos.y - r > tgMax.y || cPos.z + r < tgMin.z || cPos.z - r > tgMax.z ) {
					continue;
				}
			} else if ( cType == MpmColliderCapsule ) {
				const float r = max( 0.f, col.p0AndRadiusM.w );
				const float3 cMin = min( col.p0AndRadiusM.xyz, col.p1AndType.xyz ) - float3( r );
				const float3 cMax = max( col.p0AndRadiusM.xyz, col.p1AndType.xyz ) + float3( r );
				if ( cMax.x < tgMin.x || cMin.x > tgMax.x || cMax.y < tgMin.y || cMin.y > tgMax.y ||
					 cMax.z < tgMin.z || cMin.z > tgMax.z ) {
					continue;
				}
			}

			int32_t localImpX = 0;
			int32_t localImpY = 0;
			int32_t localImpZ = 0;
			int32_t localHit = 0;
			if ( activeNode ) {
				float phi = 1.f;
				float3 normal = float3( 0.f, 0.f, 1.f );
				evaluateColliderSdf( col, nodePos, phi, normal );
				if ( phi <= 0.f ) {
					const float3 vCol = col.velAndFric.xyz;
					const float3 vRel = vel - vCol;
					const float vn = dot( vRel, normal );
					float3 dv = float3( 0.f );
					if ( col.extra.w > 0.5f ) {
						// Sticky no-slip contact
						dv = -vRel;
					} else if ( vn < 0.f ) {
						const float rest = clamp( col.extra.x, 0.f, 0.95f );
						const float3 dvN = ( -( 1.f + rest ) * vn ) * normal;
						const float3 vT = vRel - vn * normal;
						const float vTLen = length( vT );
						const float maxFricDv = col.velAndFric.w * abs( ( 1.f + rest ) * vn );
						const float3 dvT =
							( vTLen > 1.e-6f ) ? ( -min( vTLen, maxFricDv ) * ( vT / vTLen ) ) : float3( 0.f );
						dv = dvN + dvT;
					}
					// Add gentle outward depenetration push if deep inside collider to carve crisp 3D footprints.
					const float penPush = min( -phi * ( 0.25f / max( 1.e-5f, g.dtS ) ), 2.5f );
					if ( vn < penPush )
						dv += ( penPush - max( vn, 0.f ) ) * normal * 0.15f;

					if ( dot( dv, dv ) > 0.f ) {
						vel += dv;
						// Newton's 3rd law: impulse on collider = -mass * dv (stored in micro-N*s).
						const float3 reactionMicroNs = ( -mass * dv ) * 1.e6f;
						localImpX = int32_t( rint( clamp( reactionMicroNs.x, -1.e8f, 1.e8f ) ) );
						localImpY = int32_t( rint( clamp( reactionMicroNs.y, -1.e8f, 1.e8f ) ) );
						localImpZ = int32_t( rint( clamp( reactionMicroNs.z, -1.e8f, 1.e8f ) ) );
						localHit = 1;
					}
				}
			}

			const bool sgHit = simd_any( localHit != 0 );
			const int64_t sgX = sgHit ? mpmSimdSumExactI64( localImpX ) : int64_t( 0 );
			const int64_t sgY = sgHit ? mpmSimdSumExactI64( localImpY ) : int64_t( 0 );
			const int64_t sgZ = sgHit ? mpmSimdSumExactI64( localImpZ ) : int64_t( 0 );
			const int32_t sgC = sgHit ? simd_sum( localHit ) : 0;
			if ( laneId == 0u && sgId < 32u ) {
				sFbX[sgId] = sgX;
				sFbY[sgId] = sgY;
				sFbZ[sgId] = sgZ;
				sFbC[sgId] = sgC;
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );

			if ( lTid == 0u ) {
				int64_t totX = int64_t( 0 );
				int64_t totY = int64_t( 0 );
				int64_t totZ = int64_t( 0 );
				int32_t totC = 0;
				for ( uint32_t s = 0u; s < nSg; ++s ) {
					totX += sFbX[s];
					totY += sFbY[s];
					totZ += sFbZ[s];
					totC += sFbC[s];
				}
				if ( totC > 0 ) {
					const uint32_t fBase = cIdx * 4u;
					const int64_t kMaxI32 = int64_t( 2147483647 );
					const int64_t kMinI32 = int64_t( -2147483647 );
					const int32_t cx = ( totX > kMaxI32 ) ? 2147483647 : ( ( totX < kMinI32 ) ? -2147483647 : int32_t( totX ) );
					const int32_t cy = ( totY > kMaxI32 ) ? 2147483647 : ( ( totY < kMinI32 ) ? -2147483647 : int32_t( totY ) );
					const int32_t cz = ( totZ > kMaxI32 ) ? 2147483647 : ( ( totZ < kMinI32 ) ? -2147483647 : int32_t( totZ ) );
					if ( cx != 0 )
						mpmAtomicAddSatSigned( &feedbackAtomic[fBase + 0u], cx );
					if ( cy != 0 )
						mpmAtomicAddSatSigned( &feedbackAtomic[fBase + 1u], cy );
					if ( cz != 0 )
						mpmAtomicAddSatSigned( &feedbackAtomic[fBase + 2u], cz );
					mpmAtomicAddSatSigned( &feedbackAtomic[fBase + 3u], totC );
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	if ( !activeNode )
		return;

	// Domain boundary walls with Coulomb floor/wall friction (slip + friction).
	const uint32_t m = g.boundaryMargin;
	const float muB = g.boundaryFriction;
	auto applyWall = [&]( float vn, float3 n ) {
		if ( vn < 0.f ) {
			const float3 vT = vel - vn * n;
			const float vTLen = length( vT );
			vel -= vn * n;
			if ( vTLen > 1.e-6f && muB > 0.f ) {
				const float fric = min( vTLen, muB * ( -vn ) );
				vel -= fric * ( vT / vTLen );
			}
		}
	};
	if ( tid.x < m )
		applyWall( vel.x, float3( 1.f, 0.f, 0.f ) );
	if ( tid.x + m >= g.dimX )
		applyWall( -vel.x, float3( -1.f, 0.f, 0.f ) );
	if ( tid.y < m )
		applyWall( vel.y, float3( 0.f, 1.f, 0.f ) );
	if ( tid.y + m >= g.dimY )
		applyWall( -vel.y, float3( 0.f, -1.f, 0.f ) );
	if ( tid.z < m )
		applyWall( vel.z, float3( 0.f, 0.f, 1.f ) );
	if ( tid.z + m >= g.dimZ )
		applyWall( -vel.z, float3( 0.f, 0.f, -1.f ) );

	// Write velocity in-place over the fixed-point grid slot (zero double-buffering VRAM when picFlipBlend == 0!).
	gridRaw[idx] = as_type<uint4>( float4( vel, mass ) );
	if ( useFlip )
		gridRaw[totalNodes + idx] = as_type<uint4>( float4( vel - vOld, 0.f ) );
}

kernel void mpmG2P( device uint4* pStream0 [[buffer( 0 )]], device uint4* pStream1 [[buffer( 1 )]],
					device uint4* pStream2 [[buffer( 2 )]], const device float4* gridVel [[buffer( 3 )]],
					const device MpmMaterialGpu* materials [[buffer( 4 )]],
					constant MpmGridParams& g [[buffer( 5 )]], uint pid [[thread_position_in_grid]] ) {
	if ( pid >= g.particleCount )
		return;

	MpmParticleUnpacked p = unpackParticle48( pStream0[pid], pStream1[pid], pStream2[pid], g );
	if ( ( p.flags & MpmParticleActive ) == 0u )
		return;

	const float3 xp = ( p.pos - float3( g.originX, g.originY, g.originZ ) ) * g.invDxM;
	const int3 maxBase = int3( int( g.dimX ) - 3, int( g.dimY ) - 3, int( g.dimZ ) - 3 );
	const int3 base = clamp( int3( floor( xp - 0.5f ) ), int3( 0 ), max( int3( 0 ), maxBase ) );
	const float3 fx = xp - float3( base );

	const float3 w0 = 0.5f * ( 1.5f - fx ) * ( 1.5f - fx );
	const float3 w1 = 0.75f - ( fx - 1.0f ) * ( fx - 1.0f );
	const float3 w2 = 0.5f * ( fx - 0.5f ) * ( fx - 0.5f );
	const float wx[3] = { w0.x, w1.x, w2.x };
	const float wy[3] = { w0.y, w1.y, w2.y };
	const float wz[3] = { w0.z, w1.z, w2.z };

	float3 newVel = float3( 0.f );
	float3 flipDv = float3( 0.f );
	MpmMat3 newC = mpmZero();
	const float cScale = 4.f * g.invDxM * g.invDxM;
	const bool useFlip = ( g.picFlipBlend > 1.e-6f );
	const uint32_t totalNodes = g.dimX * g.dimY * g.dimZ;

	for ( int dz = 0; dz < 3; ++dz ) {
		const float wzv = wz[dz];
		const float dposZ = ( float( dz ) - fx.z ) * g.dxM;
		const uint32_t gz = uint32_t( base.z + dz );
		for ( int dy = 0; dy < 3; ++dy ) {
			const float wyz = wy[dy] * wzv;
			const float dposY = ( float( dy ) - fx.y ) * g.dxM;
			const uint32_t gy = uint32_t( base.y + dy );
			const uint32_t rowBase = ( gz * g.dimY + gy ) * g.dimX + uint32_t( base.x );
			for ( int dx = 0; dx < 3; ++dx ) {
				const float weight = wx[dx] * wyz;
				const uint32_t nIdx = rowBase + uint32_t( dx );
				const float3 gv = gridVel[nIdx].xyz;
				const float3 dpos = float3( ( float( dx ) - fx.x ) * g.dxM, dposY, dposZ );
				newVel += weight * gv;
				if ( useFlip )
					flipDv += weight * gridVel[totalNodes + nIdx].xyz;
				newC = mpmAdd( newC, mpmOuter( gv * ( weight * cScale ), dpos ) );
			}
		}
	}

	// Advect particle position inside safe grid margin.
	const float pad = float( g.boundaryMargin ) * g.dxM;
	const float3 minPos = float3( g.originX + pad, g.originY + pad, g.originZ + pad );
	const float3 maxPos = float3( g.originX + g.extentX - pad - g.dxM, g.originY + g.extentY - pad - g.dxM,
								  g.originZ + g.extentZ - pad - g.dxM );
	const float flipAlpha = clamp( g.picFlipBlend, 0.f, 1.f );
	const float3 finalVel = useFlip ? mix( newVel, p.vel + flipDv, flipAlpha ) : newVel;
	p.vel = finalVel;
	p.pos = clamp( p.pos + finalVel * g.dtS, minPos, maxPos );
	p.C = newC;

	const uint32_t matIdx = p.materialId < g.materialCount ? p.materialId : 0u;
	const uint32_t model = materials[matIdx].constitutiveModel;
	if ( model == MpmModelLiquid ) {
		// Track scalar volume ratio J directly (zero shear memory for fluid).
		const float jPrev = p.jpOrDamage > 0.1f ? p.jpOrDamage : 1.f;
		p.jpOrDamage = clamp( jPrev * ( 1.f + g.dtS * mpmTrace( newC ) ), 0.45f, 2.2f );
		p.F = mpmIdentity();
	} else {
		// Standard MLS-MPM deformation gradient update: F_{n+1} = (I + dt * C_{n+1}) * F_n.
		const MpmMat3 stepF = mpmAdd( mpmIdentity(), mpmScale( newC, g.dtS ) );
		p.F = mpmMul( stepF, p.F );
	}

	uint4 s0, s1, s2;
	packParticle48( p, g, s0, s1, s2 );
	pStream0[pid] = s0;
	pStream1[pid] = s1;
	pStream2[pid] = s2;
}
