#include <metal_stdlib>
#include "ApicFlipLiquid.h"

using namespace metal;
using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;

// ===========================================================================
// GPU 3D APIC/FLIP Free-Surface Liquid Solver + Physical Surface Tension +
// Screen-Space Narrow-Band Bilateral Curvature-Flow Liquid Surface Smoother
// Apple M5 Max 40-Core Metal Compute Implementation
// ===========================================================================

inline uint32_t apicGridIdx( uint32_t x, uint32_t y, uint32_t z, constant ApicSimParams& g ) {
	return ( z * g.dimY + y ) * g.dimX + x;
}

inline void apicEvalColliderSdf( ApicColliderGpu c, float3 pos, thread float& outPhi,
								 thread float3& outNormal ) {
	const uint32_t type = as_type<uint32_t>( c.p1AndType.w );
	if ( type == ApicColliderBox ) {
		const float3 local = pos - c.p0AndRadiusM.xyz;
		const float3 ext = c.p1AndType.xyz;
		const float3 q = abs( local ) - ext;
		const float3 qPos = max( q, float3( 0.f ) );
		const float outsideDist = length( qPos );
		const float insideDist = min( max( q.x, max( q.y, q.z ) ), 0.f );
		outPhi = outsideDist + insideDist;
		if ( outsideDist > 1.e-6f ) {
			const float3 rawN = sign( local ) * qPos;
			const float rawLen = length( rawN );
			outNormal = rawLen > 1.e-6f ? ( rawN / rawLen ) : float3( 0.f, 0.f, 1.f );
		} else {
			if ( q.x >= q.y && q.x >= q.z )
				outNormal = float3( local.x >= 0.f ? 1.f : -1.f, 0.f, 0.f );
			else if ( q.y >= q.z )
				outNormal = float3( 0.f, local.y >= 0.f ? 1.f : -1.f, 0.f );
			else
				outNormal = float3( 0.f, 0.f, local.z >= 0.f ? 1.f : -1.f );
		}
		return;
	}
	if ( type == ApicColliderSphere ) {
		const float3 d = pos - c.p0AndRadiusM.xyz;
		const float len = length( d );
		outNormal = len > 1.e-6f ? ( d / len ) : float3( 0.f, 0.f, 1.f );
		outPhi = len - c.p0AndRadiusM.w;
		return;
	}
	if ( type == ApicColliderCapsule ) {
		const float3 a = c.p0AndRadiusM.xyz;
		const float3 b = c.p1AndType.xyz;
		const float3 ab = b - a;
		const float ab2 = max( 1.e-10f, dot( ab, ab ) );
		const float t = clamp( dot( pos - a, ab ) / ab2, 0.f, 1.f );
		const float3 d = pos - ( a + ab * t );
		const float len = length( d );
		outNormal = len > 1.e-6f ? ( d / len ) : float3( 0.f, 0.f, 1.f );
		outPhi = len - c.p0AndRadiusM.w;
		return;
	}
	// Plane: dot(n, pos) - d
	const float3 rawN = c.p1AndType.xyz;
	const float nLen = length( rawN );
	const float3 n = nLen > 1.e-6f ? ( rawN / nLen ) : float3( 0.f, 0.f, 1.f );
	outNormal = n;
	outPhi = dot( n, pos ) - c.extra.y;
}

inline float apicEvalColliderPhiOnly( ApicColliderGpu c, float3 pos ) {
	const uint32_t type = as_type<uint32_t>( c.p1AndType.w );
	if ( type == ApicColliderBox ) {
		const float3 q = abs( pos - c.p0AndRadiusM.xyz ) - c.p1AndType.xyz;
		return length( max( q, float3( 0.f ) ) ) + min( max( q.x, max( q.y, q.z ) ), 0.f );
	}
	if ( type == ApicColliderSphere ) {
		return length( pos - c.p0AndRadiusM.xyz ) - c.p0AndRadiusM.w;
	}
	if ( type == ApicColliderCapsule ) {
		const float3 a = c.p0AndRadiusM.xyz;
		const float3 b = c.p1AndType.xyz;
		const float3 ab = b - a;
		const float ab2 = max( 1.e-10f, dot( ab, ab ) );
		const float t = clamp( dot( pos - a, ab ) / ab2, 0.f, 1.f );
		return length( pos - ( a + ab * t ) ) - c.p0AndRadiusM.w;
	}
	const float3 rawN = c.p1AndType.xyz;
	const float nLen = length( rawN );
	const float3 n = nLen > 1.e-6f ? ( rawN / nLen ) : float3( 0.f, 0.f, 1.f );
	return dot( n, pos ) - c.extra.y;
}

inline float apicEvalMinColliderPhiOnly( float3 pos, const device ApicColliderGpu* colliders,
										 constant ApicSimParams& g ) {
	float minPhi = 1.e9f;
	for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
		const ApicColliderGpu col = colliders[cIdx];
		if ( col.extra.z <= 0.f )
			continue;
		const float phi = apicEvalColliderPhiOnly( col, pos );
		if ( phi < minPhi )
			minPhi = phi;
	}
	return minPhi;
}

inline bool apicColliderOverlapsAabb( ApicColliderGpu col, float3 boxMin, float3 boxMax, float pad ) {
	const uint32_t type = as_type<uint32_t>( col.p1AndType.w );
	if ( type == ApicColliderBox ) {
		const float3 c = col.p0AndRadiusM.xyz;
		const float3 e = col.p1AndType.xyz + float3( pad );
		return !( c.x + e.x < boxMin.x || c.x - e.x > boxMax.x || c.y + e.y < boxMin.y || c.y - e.y > boxMax.y ||
				  c.z + e.z < boxMin.z || c.z - e.z > boxMax.z );
	}
	if ( type == ApicColliderSphere ) {
		const float3 c = col.p0AndRadiusM.xyz;
		const float r = max( 0.f, col.p0AndRadiusM.w ) + pad;
		return !( c.x + r < boxMin.x || c.x - r > boxMax.x || c.y + r < boxMin.y || c.y - r > boxMax.y ||
				  c.z + r < boxMin.z || c.z - r > boxMax.z );
	}
	if ( type == ApicColliderCapsule ) {
		const float r = max( 0.f, col.p0AndRadiusM.w ) + pad;
		const float3 cMin = min( col.p0AndRadiusM.xyz, col.p1AndType.xyz ) - float3( r );
		const float3 cMax = max( col.p0AndRadiusM.xyz, col.p1AndType.xyz ) + float3( r );
		return !( cMax.x < boxMin.x || cMin.x > boxMax.x || cMax.y < boxMin.y || cMin.y > boxMax.y ||
				  cMax.z < boxMin.z || cMin.z > boxMax.z );
	}
	return true; // Plane
}

inline bool apicIsNodeSolid( float3 nodePos, uint3 tid, const device ApicColliderGpu* colliders,
							 constant ApicSimParams& g ) {
	const uint32_t m = g.boundaryMargin;
	if ( tid.x < m || tid.x + m >= g.dimX || tid.y < m || tid.y + m >= g.dimY || tid.z < m ||
		 tid.z + m >= g.dimZ ) {
		return true;
	}
	if ( g.colliderCount == 0u )
		return false;
	return apicEvalMinColliderPhiOnly( nodePos, colliders, g ) <= 0.f;
}

// ===========================================================================
// Pass 0: Clear Grid & Rigid Body Feedback
// ===========================================================================
kernel void
apicClearGrid( device int4* gridMassMom [[buffer( 0 )]], device half4* gridVelPrevColor [[buffer( 1 )]],
			   device int2* gridPressureProps [[buffer( 2 )]], device half* gridColorSmooth [[buffer( 3 )]],
			   device ApicRigidFeedbackGpu* feedback [[buffer( 4 )]], constant ApicSimParams& g [[buffer( 5 )]],
			   device uint2* volume [[buffer( 6 )]], device uint2* adhesion [[buffer( 7 )]],
			   device uint2* drag [[buffer( 8 )]], uint gid [[thread_position_in_grid]] ) {
	const uint total = g.dimX * g.dimY * g.dimZ;
	if ( gid < total ) {
		gridMassMom[gid] = int4( 0 );
		gridVelPrevColor[gid] = half4( 0.0h );
		gridPressureProps[gid] = int2( 0 );
		gridColorSmooth[gid] = 0.0h;
		volume[gid] = uint2( 0 );
		adhesion[gid] = uint2( 0 );
		drag[gid] = uint2( 0 );
		if ( gid + 1u == total && ( total & 1u ) != 0u )
			gridColorSmooth[total] = 0.0h;
	}
	if ( gid < g.colliderCount ) {
		feedback[gid].buoyancyForceMilliNX = 0;
		feedback[gid].buoyancyForceMilliNY = 0;
		feedback[gid].buoyancyForceMilliNZ = 0;
		feedback[gid].submergedCellCount = 0;
		feedback[gid].dragImpulseMicroNsX = 0;
		feedback[gid].dragImpulseMicroNsY = 0;
		feedback[gid].dragImpulseMicroNsZ = 0;
		feedback[gid].contactCellCount = 0;
	}
}

// ===========================================================================
// Pass 1: APIC Particle-to-Grid (P2G) with 32B Particles & TG-SRAM Coalesced
//         Bit-Exact Associative Atomics (15.0 KiB SRAM, 0 extra VRAM)
// ===========================================================================
// Exact Q32.32 quantization & associative two-word carry addition.
inline void apicQuantizeQ32( float contribution, thread uint32_t& outLo, thread uint32_t& outHi ) {
	if ( contribution == 0.f ) {
		outLo = 0u;
		outHi = 0u;
		return;
	}
	const float mag = abs( contribution );
	const float whole = floor( mag );
	uint32_t hi = uint32_t( whole );
	uint32_t lo = uint32_t( ( mag - whole ) * 0x1p32f );
	if ( contribution < 0.f ) {
		hi = 0u - hi - uint32_t( lo != 0u );
		lo = 0u - lo;
	}
	outLo = lo;
	outHi = hi;
}

inline void apicAddQ32Global( device atomic_uint* cell, uint32_t lo, uint32_t hi ) {
	if ( lo != 0u ) {
		const uint32_t old = atomic_fetch_add_explicit( cell, lo, memory_order_relaxed );
		hi += uint32_t( ( old + lo ) < old );
	}
	if ( hi != 0u )
		atomic_fetch_add_explicit( cell + 1, hi, memory_order_relaxed );
}

inline void apicAddQ32Tg( threadgroup atomic_uint* loPtr, threadgroup atomic_uint* hiPtr, uint32_t lo,
						  uint32_t hi ) {
	if ( lo != 0u ) {
		const uint32_t old = atomic_fetch_add_explicit( loPtr, lo, memory_order_relaxed );
		hi += uint32_t( ( old + lo ) < old );
	}
	if ( hi != 0u )
		atomic_fetch_add_explicit( hiPtr, hi, memory_order_relaxed );
}

inline float apicMoment( uint2 pair, float scale, float invMass ) {
	// Recenter the fraction around zero to preserve small negative values.
	const int whole = as_type<int>( pair.y + ( pair.x >> 31u ) );
	const float value = float( whole ) + float( as_type<int>( pair.x ) ) * 0x1p-32f;
	return ( value * invMass ) * scale;
}
inline float apicRelative( float value, float scale ) {
	return scale > 0.f ? clamp( value / scale, -1.f, 1.f ) : 0.f;
}

// Exact overflow-free 32-lane SIMD sum of int32 values into int64 via 16-bit split reduction.
inline int64_t apicSimdSumExactI64( int32_t v ) {
	const uint32_t loSum = simd_sum( uint32_t( v ) & 0xFFFFu );
	const int32_t hiSum = simd_sum( v >> 16 );
	return ( int64_t( hiSum ) << 16 ) + int64_t( loSum );
}

inline int32_t apicClampI64ToI32( int64_t v ) {
	const int64_t kMax = int64_t( 2147483647 );
	const int64_t kMin = int64_t( -2147483647 );
	return ( v > kMax ) ? 2147483647 : ( ( v < kMin ) ? -2147483647 : int32_t( v ) );
}

// Accumulate a signed carry delta into a 5-bit two's-complement counter packed in
// gridColorSmooth (16 bits/node: bits [0..4]=px, [5..9]=py, [10..14]=pz).
// Invoked only on 2^32 wrap (0 times in normal frames), preserving 0 extra VRAM
// and exact order-independent 37-bit associative momentum sums ([-6.87e10, +6.44e10]).
inline void apicAddMomCarry5( device atomic_uint* carryWords, uint32_t cellIdx, uint32_t axis, int32_t delta ) {
	if ( delta == 0 )
		return;
	const uint32_t wordIdx = cellIdx >> 1u;
	const uint32_t shift = ( ( cellIdx & 1u ) * 16u ) + ( axis * 5u );
	const uint32_t mask = 0x1Fu << shift;
	uint32_t cur = atomic_load_explicit( &carryWords[wordIdx], memory_order_relaxed );
	for ( ;; ) {
		const uint32_t oldField = ( cur >> shift ) & 0x1Fu;
		const uint32_t newField = ( oldField + uint32_t( delta ) ) & 0x1Fu;
		const uint32_t next = ( cur & ~mask ) | ( newField << shift );
		if ( atomic_compare_exchange_weak_explicit( &carryWords[wordIdx], &cur, next, memory_order_relaxed,
													memory_order_relaxed ) ) {
			break;
		}
	}
}

inline void apicAddSignedMom37( device atomic_uint* momSlot, device atomic_uint* carryWords, uint32_t cellIdx,
								uint32_t axis, int32_t d ) {
	if ( d == 0 )
		return;
	const uint32_t loDelta = uint32_t( d );
	const uint32_t old = atomic_fetch_add_explicit( momSlot, loDelta, memory_order_relaxed );
	const int32_t hiDelta = ( d < 0 ? -1 : 0 ) + int32_t( ( old + loDelta ) < old );
	if ( hiDelta != 0 )
		apicAddMomCarry5( carryWords, cellIdx, axis, hiDelta );
}

inline void apicFlushP2GNodeGlobal( device atomic_uint* gridMassMomAtomic, device atomic_uint* gridPropsAtomic,
									device atomic_uint* tension, device atomic_uint* volume,
									device atomic_uint* adhesion, device atomic_uint* drag,
									device atomic_uint* momCarryWords, uint32_t cellIdx, uint32_t um,
									int32_t ipx, int32_t ipy, int32_t ipz, uint32_t nuLo, uint32_t nuHi,
									uint32_t sigLo, uint32_t sigHi, uint32_t volLo, uint32_t volHi,
									uint32_t wetLo, uint32_t wetHi, uint32_t dragLo, uint32_t dragHi ) {
	const uint32_t nodeIdx = cellIdx * 4u;
	atomic_fetch_add_explicit( &gridMassMomAtomic[nodeIdx + 0u], um, memory_order_relaxed );
	apicAddSignedMom37( &gridMassMomAtomic[nodeIdx + 1u], momCarryWords, cellIdx, 0u, ipx );
	apicAddSignedMom37( &gridMassMomAtomic[nodeIdx + 2u], momCarryWords, cellIdx, 1u, ipy );
	apicAddSignedMom37( &gridMassMomAtomic[nodeIdx + 3u], momCarryWords, cellIdx, 2u, ipz );

	const uint32_t at = cellIdx * 2u;
	apicAddQ32Global( gridPropsAtomic + at, nuLo, nuHi );
	apicAddQ32Global( tension + at, sigLo, sigHi );
	apicAddQ32Global( volume + at, volLo, volHi );
	apicAddQ32Global( adhesion + at, wetLo, wetHi );
	apicAddQ32Global( drag + at, dragLo, dragHi );
}

inline float apicDecodeMom37( uint32_t lo, uint32_t carryWord, uint32_t baseShift, uint32_t axis ) {
	const uint32_t u5 = ( carryWord >> ( baseShift + axis * 5u ) ) & 0x1Fu;
	const int32_t hi = int32_t( u5 << 27u ) >> 27;
	const int32_t hiAdj = hi + int32_t( lo >> 31u );
	return float( hiAdj ) * 4294967296.f + float( as_type<int32_t>( lo ) );
}

// Clipped quadratic B-spline weights normalized over in-bounds [0, dim-1] nodes so partition of unity
// holds identically in the interior (sum == 1) AND at domain walls when boundaryMargin == 0.
inline void apicClippedBSpline1D( float xp, uint32_t dim, thread int& outBase, thread float outW[3] ) {
	const float xc = clamp( xp, 0.f, max( 0.f, float( dim ) - 1.f ) );
	const int b = int( floor( xc - 0.5f ) );
	const float f = xc - float( b );
	float w[3];
	w[0] = 0.5f * ( 1.5f - f ) * ( 1.5f - f );
	w[1] = 0.75f - ( f - 1.0f ) * ( f - 1.0f );
	w[2] = 0.5f * ( f - 0.5f ) * ( f - 0.5f );
	float sum = 0.f;
	for ( int i = 0; i < 3; ++i ) {
		const int g = b + i;
		if ( g < 0 || g >= int( dim ) )
			w[i] = 0.f;
		else
			sum += w[i];
	}
	const float invSum = sum > 1.e-6f ? ( 1.f / sum ) : 0.f;
	outBase = b;
	outW[0] = w[0] * invSum;
	outW[1] = w[1] * invSum;
	outW[2] = w[2] * invSum;
}

kernel void apicP2G( const device ApicLiquidParticle* particles [[buffer( 0 )]],
					 device atomic_uint* gridMassMomAtomic [[buffer( 1 )]],
					 device atomic_uint* gridPropsAtomic [[buffer( 2 )]],
					 const device ApicLiquidPhaseGpu* phases [[buffer( 3 )]],
					 constant ApicSimParams& g [[buffer( 4 )]], device atomic_uint* tension [[buffer( 5 )]],
					 device atomic_uint* volume [[buffer( 6 )]], device atomic_uint* adhesion [[buffer( 7 )]],
					 device atomic_uint* drag [[buffer( 8 )]],
					 constant ApicTransferScale& scale [[buffer( 9 )]],
					 device atomic_uint* momCarryWords [[buffer( 10 )]],
					 uint pid [[thread_position_in_grid]], uint lTid [[thread_index_in_threadgroup]],
					 uint tpg [[threads_per_threadgroup]] ) {
	// 256-slot 4-way associative spatial TG-SRAM coalescing cache (15.0 KiB < 16 KiB) flushed per
	// dz-slice (3 passes of 9 nodes). Quantizes per-particle first and sums exact integer/Q32.32
	// deltas in on-chip SRAM -> 100% bit-exact & particle-order-independent with 6x-16x fewer L2 atomics!
	constexpr uint32_t kApicCacheSlots = 256u;
	threadgroup atomic_uint sTag[kApicCacheSlots];
	threadgroup atomic_uint sMass[kApicCacheSlots];
	threadgroup atomic_int sPx[kApicCacheSlots];
	threadgroup atomic_int sPy[kApicCacheSlots];
	threadgroup atomic_int sPz[kApicCacheSlots];
	threadgroup atomic_uint sNuLo[kApicCacheSlots];
	threadgroup atomic_uint sNuHi[kApicCacheSlots];
	threadgroup atomic_uint sSigLo[kApicCacheSlots];
	threadgroup atomic_uint sSigHi[kApicCacheSlots];
	threadgroup atomic_uint sVolLo[kApicCacheSlots];
	threadgroup atomic_uint sVolHi[kApicCacheSlots];
	threadgroup atomic_uint sWetLo[kApicCacheSlots];
	threadgroup atomic_uint sWetHi[kApicCacheSlots];
	threadgroup atomic_uint sDragLo[kApicCacheSlots];
	threadgroup atomic_uint sDragHi[kApicCacheSlots];

	const uint32_t safeTpg = max( tpg, 1u );
	const uint32_t maxSafeU32 = 0xFFFFFFFFu / safeTpg;
	const int32_t maxSafeI32 = int32_t( 2147483647u / safeTpg );

	for ( uint32_t s = lTid; s < kApicCacheSlots; s += safeTpg ) {
		atomic_store_explicit( &sTag[s], 0xFFFFFFFFu, memory_order_relaxed );
		atomic_store_explicit( &sMass[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sPx[s], 0, memory_order_relaxed );
		atomic_store_explicit( &sPy[s], 0, memory_order_relaxed );
		atomic_store_explicit( &sPz[s], 0, memory_order_relaxed );
		atomic_store_explicit( &sNuLo[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sNuHi[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sSigLo[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sSigHi[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sVolLo[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sVolHi[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sWetLo[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sWetHi[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sDragLo[s], 0u, memory_order_relaxed );
		atomic_store_explicit( &sDragHi[s], 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	bool activeParticle = false;
	ApicParticleUnpacked p{};
	float mass = 0.f;
	float3 xp = float3( 0.f );
	int baseX = 0, baseY = 0, baseZ = 0;
	float wx[3] = { 0.f, 0.f, 0.f };
	float wy[3] = { 0.f, 0.f, 0.f };
	float wz[3] = { 0.f, 0.f, 0.f };
	float volumeUnit = 0.f, nuUnit = 0.f, sigmaUnit = 0.f, wetUnit = 0.f, dragUnit = 0.f;

	if ( pid < g.particleCount ) {
		p = unpackApicParticle32( particles[pid] );
		if ( ( p.flags & ApicParticleActive ) != 0u && p.phaseId < g.phaseCount ) {
			activeParticle = true;
			const ApicLiquidPhaseGpu ph = phases[p.phaseId];
			mass = ph.densityKgM3 * g.particleVol0;
			xp = ( p.pos - float3( g.originX, g.originY, g.originZ ) ) * g.invDxM;
			apicClippedBSpline1D( xp.x, g.dimX, baseX, wx );
			apicClippedBSpline1D( xp.y, g.dimY, baseY, wy );
			apicClippedBSpline1D( xp.z, g.dimZ, baseZ, wz );
			volumeUnit = apicRelative( 1.f / ph.densityKgM3, scale.volumePerKg );
			nuUnit = apicRelative( ph.kinematicViscosityM2S, scale.viscosity );
			sigmaUnit = apicRelative( ph.surfaceTensionNpm, scale.tension );
			wetUnit = apicRelative( ph.adhesionStrength * ph.contactAngleCos, scale.adhesion );
			dragUnit = apicRelative( ph.dragCoeff, scale.drag );
		}
	}

	for ( int dz = 0; dz < 3; ++dz ) {
		if ( activeParticle ) {
			const int gz = baseZ + dz;
			const float wzv = wz[dz];
			if ( gz >= 0 && gz < int( g.dimZ ) && wzv > 1.e-8f ) {
				const float dposZ = ( float( gz ) - xp.z ) * g.dxM;
				const uint32_t gzU = uint32_t( gz );
				const uint32_t hZ = ( gzU & 3u ) << 3u;
				for ( int dy = 0; dy < 3; ++dy ) {
					const int gy = baseY + dy;
					const float wyz = wy[dy] * wzv;
					if ( gy < 0 || gy >= int( g.dimY ) || wyz <= 1.e-8f )
						continue;
					const float dposY = ( float( gy ) - xp.y ) * g.dxM;
					const uint32_t gyU = uint32_t( gy );
					const uint32_t rowPrefix = ( gzU * g.dimY + gyU ) * g.dimX;
					const uint32_t hYZ = ( ( gyU & 3u ) << 6u ) ^ ( ( ( gyU >> 2u ) & 3u ) << 4u ) ^ hZ;
					for ( int dx = 0; dx < 3; ++dx ) {
						const int gx = baseX + dx;
						const float w = wx[dx] * wyz;
						if ( gx < 0 || gx >= int( g.dimX ) || w <= 1.e-8f )
							continue;
						const float3 dpos = float3( ( float( gx ) - xp.x ) * g.dxM, dposY, dposZ );
						const float wm = w * mass;
						// Exact APIC affine velocity transfer: v_p + C_p * (x_i - x_p).
						const float3 vAff = p.vel + apicMat3MulVec( p.C, dpos );
						const float3 mom = wm * vAff;

						const uint32_t um = uint32_t( rint( clamp( wm * g.massFixedScale, 0.f, 4.0e9f ) ) );
						if ( um == 0u )
							continue;

						const int32_t ipx = int32_t( rint( clamp( mom.x * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
						const int32_t ipy = int32_t( rint( clamp( mom.y * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );
						const int32_t ipz = int32_t( rint( clamp( mom.z * g.momFixedScale, -2.0e9f, 2.0e9f ) ) );

						const float units = float( um );
						uint32_t nuLo, nuHi, sigLo, sigHi, volLo, volHi, wetLo, wetHi, dragLo, dragHi;
						apicQuantizeQ32( units * nuUnit, nuLo, nuHi );
						apicQuantizeQ32( units * sigmaUnit, sigLo, sigHi );
						apicQuantizeQ32( units * volumeUnit, volLo, volHi );
						apicQuantizeQ32( units * wetUnit, wetLo, wetHi );
						apicQuantizeQ32( units * dragUnit, dragLo, dragHi );

						const uint32_t gxU = uint32_t( gx );
						const uint32_t cellIdx = rowPrefix + gxU;
						const bool safeForTg = ( um <= maxSafeU32 ) &&
											   ( ipx >= -maxSafeI32 && ipx <= maxSafeI32 ) &&
											   ( ipy >= -maxSafeI32 && ipy <= maxSafeI32 ) &&
											   ( ipz >= -maxSafeI32 && ipz <= maxSafeI32 );
						bool cached = false;
						if ( safeForTg ) {
							const uint32_t h0 = ( hYZ ^ ( gxU & 63u ) ) & 255u;
							for ( uint32_t probe = 0u; probe < 4u; ++probe ) {
								const uint32_t slot = ( h0 + probe ) & 255u;
								uint32_t curTag = atomic_load_explicit( &sTag[slot], memory_order_relaxed );
								while ( curTag == 0xFFFFFFFFu ) {
									if ( atomic_compare_exchange_weak_explicit(
											 &sTag[slot], &curTag, cellIdx, memory_order_relaxed,
											 memory_order_relaxed ) ) {
										curTag = cellIdx;
										break;
									}
								}
								if ( curTag == cellIdx ) {
									atomic_fetch_add_explicit( &sMass[slot], um, memory_order_relaxed );
									if ( ipx != 0 )
										atomic_fetch_add_explicit( &sPx[slot], ipx, memory_order_relaxed );
									if ( ipy != 0 )
										atomic_fetch_add_explicit( &sPy[slot], ipy, memory_order_relaxed );
									if ( ipz != 0 )
										atomic_fetch_add_explicit( &sPz[slot], ipz, memory_order_relaxed );
									apicAddQ32Tg( &sNuLo[slot], &sNuHi[slot], nuLo, nuHi );
									apicAddQ32Tg( &sSigLo[slot], &sSigHi[slot], sigLo, sigHi );
									apicAddQ32Tg( &sVolLo[slot], &sVolHi[slot], volLo, volHi );
									apicAddQ32Tg( &sWetLo[slot], &sWetHi[slot], wetLo, wetHi );
									apicAddQ32Tg( &sDragLo[slot], &sDragHi[slot], dragLo, dragHi );
									cached = true;
									break;
								}
							}
						}
						if ( !cached ) {
							apicFlushP2GNodeGlobal( gridMassMomAtomic, gridPropsAtomic, tension, volume, adhesion,
													drag, momCarryWords, cellIdx, um, ipx, ipy, ipz, nuLo, nuHi,
													sigLo, sigHi, volLo, volHi, wetLo, wetHi, dragLo, dragHi );
						}
					}
				}
			}
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );

		for ( uint32_t s = lTid; s < kApicCacheSlots; s += safeTpg ) {
			const uint32_t cellIdx = atomic_load_explicit( &sTag[s], memory_order_relaxed );
			if ( cellIdx == 0xFFFFFFFFu )
				continue;
			const uint32_t um = atomic_load_explicit( &sMass[s], memory_order_relaxed );
			const int32_t ipx = atomic_load_explicit( &sPx[s], memory_order_relaxed );
			const int32_t ipy = atomic_load_explicit( &sPy[s], memory_order_relaxed );
			const int32_t ipz = atomic_load_explicit( &sPz[s], memory_order_relaxed );
			const uint32_t nuLo = atomic_load_explicit( &sNuLo[s], memory_order_relaxed );
			const uint32_t nuHi = atomic_load_explicit( &sNuHi[s], memory_order_relaxed );
			const uint32_t sigLo = atomic_load_explicit( &sSigLo[s], memory_order_relaxed );
			const uint32_t sigHi = atomic_load_explicit( &sSigHi[s], memory_order_relaxed );
			const uint32_t volLo = atomic_load_explicit( &sVolLo[s], memory_order_relaxed );
			const uint32_t volHi = atomic_load_explicit( &sVolHi[s], memory_order_relaxed );
			const uint32_t wetLo = atomic_load_explicit( &sWetLo[s], memory_order_relaxed );
			const uint32_t wetHi = atomic_load_explicit( &sWetHi[s], memory_order_relaxed );
			const uint32_t dragLo = atomic_load_explicit( &sDragLo[s], memory_order_relaxed );
			const uint32_t dragHi = atomic_load_explicit( &sDragHi[s], memory_order_relaxed );

			if ( dz < 2 ) {
				atomic_store_explicit( &sTag[s], 0xFFFFFFFFu, memory_order_relaxed );
				atomic_store_explicit( &sMass[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sPx[s], 0, memory_order_relaxed );
				atomic_store_explicit( &sPy[s], 0, memory_order_relaxed );
				atomic_store_explicit( &sPz[s], 0, memory_order_relaxed );
				atomic_store_explicit( &sNuLo[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sNuHi[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sSigLo[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sSigHi[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sVolLo[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sVolHi[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sWetLo[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sWetHi[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sDragLo[s], 0u, memory_order_relaxed );
				atomic_store_explicit( &sDragHi[s], 0u, memory_order_relaxed );
			}

			if ( um > 0u ) {
				apicFlushP2GNodeGlobal( gridMassMomAtomic, gridPropsAtomic, tension, volume, adhesion, drag,
										momCarryWords, cellIdx, um, ipx, ipy, ipz, nuLo, nuHi, sigLo, sigHi,
										volLo, volHi, wetLo, wetHi, dragLo, dragHi );
			}
		}
		if ( dz < 2 )
			threadgroup_barrier( mem_flags::mem_threadgroup );
	}
}

// ===========================================================================
// Pass 2: Normalize Momentum -> Velocity IN-PLACE + Store FLIP v_old & Color Field
// ===========================================================================
kernel void
apicGridNormalize( device uint4* gridMassMom [[buffer( 0 )]], device uint2* gridVelPrevColor [[buffer( 1 )]],
				   device uint2* gridPressureProps [[buffer( 2 )]], constant ApicSimParams& g [[buffer( 3 )]],
				   constant ApicTransferScale& scale [[buffer( 4 )]], device uint2* volume [[buffer( 5 )]],
				   device uint2* adhesion [[buffer( 6 )]], const device uint2* drag [[buffer( 7 )]],
				   const device uint32_t* momCarryWords [[buffer( 8 )]],
				   uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	const uint4 raw = gridMassMom[idx];
	if ( raw.x == 0u ) {
		gridMassMom[idx] = as_type<uint4>( float4( 0.f ) );
		gridVelPrevColor[idx] = uint2( 0 );
		volume[idx] = uint2( 0 );
		adhesion[idx] = uint2( 0 );
		gridPressureProps[idx] = uint2( 0 );
		return;
	}

	const float mass = float( raw.x ) * g.invMassFixedScale;
	const uint32_t carryWord = momCarryWords[idx >> 1u];
	const uint32_t baseShift = ( idx & 1u ) * 16u;
	const float3 mom = float3( apicDecodeMom37( raw.y, carryWord, baseShift, 0u ),
							   apicDecodeMom37( raw.z, carryWord, baseShift, 1u ),
							   apicDecodeMom37( raw.w, carryWord, baseShift, 2u ) ) *
					   g.invMomFixedScale;
	const float3 vel = mom / mass;
	const float inverse = 1.f / float( raw.x );
	const float volumeM3 = apicMoment( volume[idx], scale.volumePerKg, g.invMassFixedScale );
	// Compression is excess occupied volume, independent of the density
	// of the carrier. Keep the unclipped value through the divergence solve.
	const float fill = volumeM3 / ( g.dxM * g.dxM * g.dxM );
	const float colorRaw = clamp( fill, 0.f, 1.f );
	const float safeVol = max( 1.e-12f, volumeM3 );
	volume[idx] = as_type<uint2>( float2( fill, mass / safeVol ) );
	const float nu = apicMoment( gridPressureProps[idx], scale.viscosity, inverse );
	const float sigma = apicMoment( gridVelPrevColor[idx], scale.tension, inverse );
	const float wet = apicMoment( adhesion[idx], scale.adhesion, inverse );
	const float coefficient = apicMoment( drag[idx], scale.drag, inverse );
	gridMassMom[idx] = as_type<uint4>( float4( mass, vel ) );
	gridVelPrevColor[idx] = as_type<uint2>( half4( vel.x, vel.y, vel.z, colorRaw ) );
	gridPressureProps[idx] = as_type<uint2>( float2( nu, sigma ) );
	adhesion[idx] = as_type<uint2>( float2( wet, coefficient ) );
}

// ===========================================================================
// Pass 3: Smooth 3D Liquid Color Field for Noise-Free Continuum Surface Curvature
// ===========================================================================
kernel void apicSmoothColorField( const device half4* gridVelPrevColor [[buffer( 0 )]],
								  device half* gridColorSmooth [[buffer( 1 )]],
								  constant ApicSimParams& g [[buffer( 2 )]],
								  uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );

	// 3x3x3 separable [1, 2, 1]/4 binomial Gaussian kernel (64 total weight) -> smooth C^2 color field.
	const float bw[3] = { 0.25f, 0.5f, 0.25f };
	float acc = 0.f;
	for ( int dz = -1; dz <= 1; ++dz ) {
		const int nz = clamp( int( tid.z ) + dz, 0, int( g.dimZ ) - 1 );
		const float wz = bw[dz + 1];
		for ( int dy = -1; dy <= 1; ++dy ) {
			const int ny = clamp( int( tid.y ) + dy, 0, int( g.dimY ) - 1 );
			const float wyz = bw[dy + 1] * wz;
			const uint32_t row = ( uint32_t( nz ) * g.dimY + uint32_t( ny ) ) * g.dimX;
			for ( int dx = -1; dx <= 1; ++dx ) {
				const int nx = clamp( int( tid.x ) + dx, 0, int( g.dimX ) - 1 );
				acc += float( gridVelPrevColor[row + uint32_t( nx )].w ) * ( bw[dx + 1] * wyz );
			}
		}
	}
	gridColorSmooth[idx] = half( acc );
}

// ===========================================================================
// Pass 4: Gravity, Unconditionally Stable Viscosity, Brackbill CSF Surface Tension
//         (Cohesion + Solid Wetting Adhesion), & Two-Way Rigid Body Coupling
// ===========================================================================
inline float apicSampleSmoothColor( const device half* colorField, int x, int y, int z,
									constant ApicSimParams& g ) {
	const int cx = clamp( x, 0, int( g.dimX ) - 1 );
	const int cy = clamp( y, 0, int( g.dimY ) - 1 );
	const int cz = clamp( z, 0, int( g.dimZ ) - 1 );
	return float( colorField[apicGridIdx( uint32_t( cx ), uint32_t( cy ), uint32_t( cz ), g )] );
}

static inline void apicApplyBoundaryWall( thread float3& vel, float vn, float3 n, float muB ) {
	if ( vn < 0.f ) {
		const float3 vT = vel - vn * n;
		const float vTLen = length( vT );
		vel -= vn * n;
		if ( vTLen > 1.e-6f && muB > 0.f ) {
			const float fric = min( vTLen, muB * ( -vn ) );
			vel -= fric * ( vT / vTLen );
		}
	}
}

kernel void apicGridForcesAndColliders(
	device float4* gridMassVel [[buffer( 0 )]], const device half4* gridVelPrevColor [[buffer( 1 )]],
	const device float2* gridProps [[buffer( 2 )]], const device half* gridColorSmooth [[buffer( 3 )]],
	const device float2* contact [[buffer( 4 )]], const device ApicColliderGpu* colliders [[buffer( 5 )]],
	device atomic_int* feedbackAtomic [[buffer( 6 )]], constant ApicSimParams& g [[buffer( 7 )]],
	const device float2* occupied [[buffer( 8 )]], uint3 tid [[thread_position_in_grid]],
	uint3 lTid3 [[thread_position_in_threadgroup]], uint3 tgDims [[threads_per_threadgroup]],
	uint lTid [[thread_index_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
	uint laneId [[thread_index_in_simdgroup]], uint sgCount [[simdgroups_per_threadgroup]] ) {
	threadgroup int64_t sBuoyX[32];
	threadgroup int64_t sBuoyY[32];
	threadgroup int64_t sBuoyZ[32];
	threadgroup int32_t sSubCnt[32];
	threadgroup int64_t sDragX[32];
	threadgroup int64_t sDragY[32];
	threadgroup int64_t sDragZ[32];
	threadgroup int32_t sConCnt[32];

	const bool inBounds = ( tid.x < g.dimX && tid.y < g.dimY && tid.z < g.dimZ );
	const uint32_t idx = inBounds ? apicGridIdx( tid.x, tid.y, tid.z, g ) : 0u;
	float4 mv = inBounds ? gridMassVel[idx] : float4( 0.f );
	const float mass = mv.x;
	const bool activeNode = inBounds && ( mass > 0.f );

	if ( g.colliderCount == 0u && !activeNode )
		return;

	float3 vel = float3( 0.f );
	float3 nodePos = float3( 0.f );
	if ( activeNode ) {
		vel = mv.yzw;
		const float2 prop = gridProps[idx]; // x = kinematic viscosity nu, y = surface tension sigma
		const float nu = prop.x;
		const float sigma = prop.y;
		const float localRho = occupied[idx].y;

		// 1. Gravity
		if ( g.enableGravity > 0u )
			vel += float3( g.gravityX, g.gravityY, g.gravityZ ) * g.dtS;

		// 2. Unconditionally stable exponential viscosity diffusion across active liquid neighbors.
		if ( nu > 0.f ) {
			float3 vAvg = float3( 0.f );
			float wNeighbors = 0.f;
			const int3 offs[6] = {
				int3( 1, 0, 0 ),  int3( -1, 0, 0 ), int3( 0, 1, 0 ),
				int3( 0, -1, 0 ), int3( 0, 0, 1 ),	int3( 0, 0, -1 ),
			};
			for ( int k = 0; k < 6; ++k ) {
				const int3 nc = int3( tid ) + offs[k];
				if ( nc.x < 0 || nc.y < 0 || nc.z < 0 || nc.x >= int( g.dimX ) || nc.y >= int( g.dimY ) ||
					 nc.z >= int( g.dimZ ) ) {
					continue;
				}
				const uint32_t nIdx = apicGridIdx( uint32_t( nc.x ), uint32_t( nc.y ), uint32_t( nc.z ), g );
				const float4 nColorVel = float4( gridVelPrevColor[nIdx] );
				if ( nColorVel.w > 1.e-4f ) {
					vAvg += nColorVel.xyz;
					wNeighbors += 1.f;
				}
			}
			if ( wNeighbors > 0.f ) {
				vAvg /= wNeighbors;
				const float d = wNeighbors * nu * g.dtS * g.invDxM * g.invDxM;
				// Avoid losing very small updates to 1-exp(-d) cancellation.
				const float alphaVisc = d < 1.e-3f ? d * ( 1.f - 0.5f * d ) : 1.f - exp( -d );
				vel = mix( vel, vAvg, alphaVisc );
			}
		}

		// 3. Brackbill Continuum Surface Force (CSF) Cohesion + Solid Wetting Adhesion.
		nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
						  g.originZ + float( tid.z ) * g.dxM );
		if ( g.enableSurfaceTension > 0u && sigma * g.surfaceTensionScale > 0.f ) {
			const int x = int( tid.x );
			const int y = int( tid.y );
			const int z = int( tid.z );
			const float invDx = g.invDxM;
			const float inv2Dx = 0.5f * invDx;
			const float invDx2 = invDx * invDx;

			const float cC = apicSampleSmoothColor( gridColorSmooth, x, y, z, g );
			const float cXp = apicSampleSmoothColor( gridColorSmooth, x + 1, y, z, g );
			const float cXm = apicSampleSmoothColor( gridColorSmooth, x - 1, y, z, g );
			const float cYp = apicSampleSmoothColor( gridColorSmooth, x, y + 1, z, g );
			const float cYm = apicSampleSmoothColor( gridColorSmooth, x, y - 1, z, g );
			const float cZp = apicSampleSmoothColor( gridColorSmooth, x, y, z + 1, g );
			const float cZm = apicSampleSmoothColor( gridColorSmooth, x, y, z - 1, g );

			const float cx = ( cXp - cXm ) * inv2Dx;
			const float cy = ( cYp - cYm ) * inv2Dx;
			const float cz = ( cZp - cZm ) * inv2Dx;
			const float3 gradC = float3( cx, cy, cz );
			const float gradLen = length( gradC );

			if ( gradLen > g.colorGradThreshold ) {
				const float cxx = ( cXp - 2.f * cC + cXm ) * invDx2;
				const float cyy = ( cYp - 2.f * cC + cYm ) * invDx2;
				const float czz = ( cZp - 2.f * cC + cZm ) * invDx2;

				const float cXYpp = apicSampleSmoothColor( gridColorSmooth, x + 1, y + 1, z, g );
				const float cXYpm = apicSampleSmoothColor( gridColorSmooth, x + 1, y - 1, z, g );
				const float cXYmp = apicSampleSmoothColor( gridColorSmooth, x - 1, y + 1, z, g );
				const float cXYmm = apicSampleSmoothColor( gridColorSmooth, x - 1, y - 1, z, g );
				const float cxy = ( cXYpp - cXYpm - cXYmp + cXYmm ) * ( 0.25f * invDx2 );

				const float cXZpp = apicSampleSmoothColor( gridColorSmooth, x + 1, y, z + 1, g );
				const float cXZpm = apicSampleSmoothColor( gridColorSmooth, x + 1, y, z - 1, g );
				const float cXZmp = apicSampleSmoothColor( gridColorSmooth, x - 1, y, z + 1, g );
				const float cXZmm = apicSampleSmoothColor( gridColorSmooth, x - 1, y, z - 1, g );
				const float cxz = ( cXZpp - cXZpm - cXZmp + cXZmm ) * ( 0.25f * invDx2 );

				const float cYZpp = apicSampleSmoothColor( gridColorSmooth, x, y + 1, z + 1, g );
				const float cYZpm = apicSampleSmoothColor( gridColorSmooth, x, y + 1, z - 1, g );
				const float cYZmp = apicSampleSmoothColor( gridColorSmooth, x, y - 1, z + 1, g );
				const float cYZmm = apicSampleSmoothColor( gridColorSmooth, x, y - 1, z - 1, g );
				const float cyz = ( cYZpp - cYZpm - cYZmp + cYZmm ) * ( 0.25f * invDx2 );

				const float g2 = gradLen * gradLen;
				const float lapC = cxx + cyy + czz;
				const float quadH = cx * cx * cxx + cy * cy * cyy + cz * cz * czz +
									2.f * ( cx * cy * cxy + cx * cz * cxz + cy * cz * cyz );
				// Exact analytical level-set mean curvature kappa = -div(gradC / |gradC|).
				const float kappaRaw = -( lapC * g2 - quadH ) / max( 1.e-8f, g2 * gradLen );
				const float kappa = clamp( kappaRaw, -2.f * invDx, 2.f * invDx );
				const float3 accel = ( 2.f * sigma * g.surfaceTensionScale * kappa / localRho ) * gradC;
				vel += accel * g.dtS;
			}

			// Solid-surface wetting adhesion near domain floor / colliders (beading on glass/stone).
			const float floorDist = ( float( tid.z ) - float( g.boundaryMargin ) ) * g.dxM;
			const float adhBand = g.adhesionRangeDx * g.dxM;
			if ( floorDist >= 0.f && floorDist < adhBand && gradLen > g.colorGradThreshold ) {
				const float wAdh = 1.f - ( floorDist / adhBand );
				const float wetting = contact[idx].x;
				vel.z -= ( wetting * wAdh * g.surfaceTensionScale ) * g.dtS;
			}
		}

		vel *= g.velocityDamping;
	}

	// 4. Static Ledges / Obstacles & Two-Way Dynamic Rigid Body Buoyancy + Hydrodynamic Drag
	//    with uniform TG-AABB early reject + TG-coalesced feedback atomics!
	if ( g.colliderCount > 0u ) {
		if ( lTid < 32u ) {
			sBuoyX[lTid] = int64_t( 0 );
			sBuoyY[lTid] = int64_t( 0 );
			sBuoyZ[lTid] = int64_t( 0 );
			sSubCnt[lTid] = 0;
			sDragX[lTid] = int64_t( 0 );
			sDragY[lTid] = int64_t( 0 );
			sDragZ[lTid] = int64_t( 0 );
			sConCnt[lTid] = 0;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		const uint3 tgBase = tid - lTid3;
		const float3 tgMin = float3( g.originX + float( tgBase.x ) * g.dxM, g.originY + float( tgBase.y ) * g.dxM,
									 g.originZ + float( tgBase.z ) * g.dxM );
		const float3 tgMax = tgMin + float3( float( tgDims.x ), float( tgDims.y ), float( tgDims.z ) ) * g.dxM;
		const uint32_t nSg = min( sgCount, 32u );

		for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
			const ApicColliderGpu col = colliders[cIdx];
			if ( col.extra.z <= 0.f )
				continue;
			const bool isDynamic = col.extra.w > 0.5f;
			const float aabbPad = isDynamic ? ( g.dxM * 1.5f ) : 0.f;
			if ( !apicColliderOverlapsAabb( col, tgMin, tgMax, aabbPad ) )
				continue;

			int32_t localBuoyX = 0, localBuoyY = 0, localBuoyZ = 0, localSub = 0;
			int32_t localDragX = 0, localDragY = 0, localDragZ = 0, localCon = 0;

			if ( activeNode ) {
				float phi = 1.f;
				float3 normal = float3( 0.f, 0.f, 1.f );
				apicEvalColliderSdf( col, nodePos, phi, normal );

				// Submerged / boundary shell within 1.5*dx accumulates exact buoyancy & drag on dynamic rigid bodies.
				if ( isDynamic && phi <= g.dxM * 1.5f ) {
					const float subWeight = clamp( 1.f - max( phi, 0.f ) / ( g.dxM * 1.5f ), 0.f, 1.f );
					const float3 buoyForceN =
						g.enableGravity
							? ( -mass * subWeight ) * float3( g.gravityX, g.gravityY, g.gravityZ )
							: float3( 0.f );
					localBuoyX = int32_t( rint( clamp( buoyForceN.x * 1.e3f, -1.e8f, 1.e8f ) ) );
					localBuoyY = int32_t( rint( clamp( buoyForceN.y * 1.e3f, -1.e8f, 1.e8f ) ) );
					localBuoyZ = int32_t( rint( clamp( buoyForceN.z * 1.e3f, -1.e8f, 1.e8f ) ) );
					localSub = 1;
				}

				if ( phi <= 0.f ) {
					const float3 vCol = col.velAndFric.xyz;
					const float3 vRel = vel - vCol;
					const float vn = dot( vRel, normal );
					float3 dv = float3( 0.f );
					if ( vn < 0.f ) {
						const float rest = clamp( col.extra.x, 0.f, 0.85f );
						const float3 dvN = ( -( 1.f + rest ) * vn ) * normal;
						const float3 vT = vRel - vn * normal;
						const float vTLen = length( vT );
						const float maxFric = col.velAndFric.w * abs( ( 1.f + rest ) * vn );
						const float3 dvT =
							vTLen > 1.e-6f ? ( -min( vTLen, maxFric ) * ( vT / vTLen ) ) : float3( 0.f );
						dv = dvN + dvT;
					}
					const float3 tangent = vRel + dv - dot( vRel + dv, normal ) * normal;
					const float dragStep = 0.5f * contact[idx].y * g.dtS * g.invDxM * length( tangent );
					dv -= tangent * ( dragStep / ( 1.f + dragStep ) );
					const float penPush = min( -phi * ( 0.3f / max( 1.e-5f, g.dtS ) ), 3.f );
					if ( vn < penPush )
						dv += ( penPush - max( vn, 0.f ) ) * normal * 0.2f;

					if ( dot( dv, dv ) > 0.f ) {
						vel += dv;
						if ( isDynamic ) {
							const float3 reactionMicroNs = ( -mass * dv ) * 1.e6f;
							localDragX = int32_t( rint( clamp( reactionMicroNs.x, -1.e8f, 1.e8f ) ) );
							localDragY = int32_t( rint( clamp( reactionMicroNs.y, -1.e8f, 1.e8f ) ) );
							localDragZ = int32_t( rint( clamp( reactionMicroNs.z, -1.e8f, 1.e8f ) ) );
							localCon = 1;
						}
					}
				}
			}

			if ( isDynamic ) {
				const bool sgAnySub = simd_any( localSub != 0 );
				const bool sgAnyCon = simd_any( localCon != 0 );
				const int64_t bX = sgAnySub ? apicSimdSumExactI64( localBuoyX ) : int64_t( 0 );
				const int64_t bY = sgAnySub ? apicSimdSumExactI64( localBuoyY ) : int64_t( 0 );
				const int64_t bZ = sgAnySub ? apicSimdSumExactI64( localBuoyZ ) : int64_t( 0 );
				const int32_t bC = sgAnySub ? simd_sum( localSub ) : 0;
				const int64_t dX = sgAnyCon ? apicSimdSumExactI64( localDragX ) : int64_t( 0 );
				const int64_t dY = sgAnyCon ? apicSimdSumExactI64( localDragY ) : int64_t( 0 );
				const int64_t dZ = sgAnyCon ? apicSimdSumExactI64( localDragZ ) : int64_t( 0 );
				const int32_t dC = sgAnyCon ? simd_sum( localCon ) : 0;

				if ( laneId == 0u && sgId < 32u ) {
					sBuoyX[sgId] = bX;
					sBuoyY[sgId] = bY;
					sBuoyZ[sgId] = bZ;
					sSubCnt[sgId] = bC;
					sDragX[sgId] = dX;
					sDragY[sgId] = dY;
					sDragZ[sgId] = dZ;
					sConCnt[sgId] = dC;
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );

				if ( lTid == 0u ) {
					int64_t tbX = int64_t( 0 ), tbY = int64_t( 0 ), tbZ = int64_t( 0 );
					int64_t tdX = int64_t( 0 ), tdY = int64_t( 0 ), tdZ = int64_t( 0 );
					int32_t tbC = 0, tdC = 0;
					for ( uint32_t s = 0u; s < nSg; ++s ) {
						tbX += sBuoyX[s];
						tbY += sBuoyY[s];
						tbZ += sBuoyZ[s];
						tbC += sSubCnt[s];
						tdX += sDragX[s];
						tdY += sDragY[s];
						tdZ += sDragZ[s];
						tdC += sConCnt[s];
					}
					const uint32_t fbBase = cIdx * 8u;
					if ( tbC > 0 ) {
						const int32_t bxI = apicClampI64ToI32( tbX );
						const int32_t byI = apicClampI64ToI32( tbY );
						const int32_t bzI = apicClampI64ToI32( tbZ );
						if ( bxI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 0u], bxI, memory_order_relaxed );
						if ( byI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 1u], byI, memory_order_relaxed );
						if ( bzI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 2u], bzI, memory_order_relaxed );
						atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 3u], tbC, memory_order_relaxed );
					}
					if ( tdC > 0 ) {
						const int32_t dxI = apicClampI64ToI32( tdX );
						const int32_t dyI = apicClampI64ToI32( tdY );
						const int32_t dzI = apicClampI64ToI32( tdZ );
						if ( dxI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 4u], dxI, memory_order_relaxed );
						if ( dyI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 5u], dyI, memory_order_relaxed );
						if ( dzI != 0 )
							atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 6u], dzI, memory_order_relaxed );
						atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 7u], tdC, memory_order_relaxed );
					}
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	if ( !activeNode )
		return;

	// 5. Domain Boundary Walls
	const uint32_t m = g.boundaryMargin;
	const float muB = g.boundaryFriction;
	if ( tid.x < m )
		apicApplyBoundaryWall( vel, vel.x, float3( 1.f, 0.f, 0.f ), muB );
	if ( tid.x + m >= g.dimX )
		apicApplyBoundaryWall( vel, -vel.x, float3( -1.f, 0.f, 0.f ), muB );
	if ( tid.y < m )
		apicApplyBoundaryWall( vel, vel.y, float3( 0.f, 1.f, 0.f ), muB );
	if ( tid.y + m >= g.dimY )
		apicApplyBoundaryWall( vel, -vel.y, float3( 0.f, -1.f, 0.f ), muB );
	if ( tid.z < m )
		apicApplyBoundaryWall( vel, vel.z, float3( 0.f, 0.f, 1.f ), muB );
	if ( tid.z + m >= g.dimZ )
		apicApplyBoundaryWall( vel, -vel.z, float3( 0.f, 0.f, -1.f ), muB );

	gridMassVel[idx] = float4( mass, vel.x, vel.y, vel.z );
}

// ===========================================================================
// Pass 5: Free-Surface Divergence + Volume-Conserving Density Correction
// ===========================================================================
static inline float apicSampleVelComp( const device float4* gridMassVel, constant ApicSimParams& g, float4 mv,
									   int x, int y, int z, uint comp ) {
	if ( x < 0 || y < 0 || z < 0 || x >= int( g.dimX ) || y >= int( g.dimY ) || z >= int( g.dimZ ) )
		return 0.f;
	const float4 n = gridMassVel[apicGridIdx( uint32_t( x ), uint32_t( y ), uint32_t( z ), g )];
	if ( n.x <= 0.f )
		return ( comp == 0u ) ? mv.y : ( comp == 1u ? mv.z : mv.w );
	return ( comp == 0u ) ? n.y : ( comp == 1u ? n.z : n.w );
}

kernel void apicComputeDivergence( const device float4* gridMassVel [[buffer( 0 )]],
								   const device ApicColliderGpu* colliders [[buffer( 1 )]],
								   const device float2* occupied [[buffer( 4 )]],
								   device float2* gridPressureDiv [[buffer( 2 )]],
								   constant ApicSimParams& g [[buffer( 3 )]],
								   device float2* bakedColliderSdf [[buffer( 5 )]],
								   uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	const float3 nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
								   g.originZ + float( tid.z ) * g.dxM );
	// Bake collider SDF + solid classification ONCE per substep into recycled bufAdhesion
	// so all SOR pressure sweeps, velocity projection, and G2P broad-phase skip O(N * colliderCount) SDF evals!
	const uint32_t m = g.boundaryMargin;
	const bool inMargin = ( tid.x < m || tid.x + m >= g.dimX || tid.y < m || tid.y + m >= g.dimY || tid.z < m ||
							tid.z + m >= g.dimZ );
	const float minColPhi =
		( g.colliderCount > 0u ) ? apicEvalMinColliderPhiOnly( nodePos, colliders, g ) : 1.e9f;
	const bool isSolid = inMargin || ( minColPhi <= 0.f );
	bakedColliderSdf[idx] = float2( minColPhi, isSolid ? 1.f : 0.f );

	const float4 mv = gridMassVel[idx];
	if ( mv.x <= 0.f || isSolid ) {
		gridPressureDiv[idx] = float2( 0.f, 0.f );
		return;
	}

	const int x = int( tid.x );
	const int y = int( tid.y );
	const int z = int( tid.z );
	const float inv2dx = 0.5f * g.invDxM;
	const float div = ( ( apicSampleVelComp( gridMassVel, g, mv, x + 1, y, z, 0u ) -
						  apicSampleVelComp( gridMassVel, g, mv, x - 1, y, z, 0u ) ) +
						( apicSampleVelComp( gridMassVel, g, mv, x, y + 1, z, 1u ) -
						  apicSampleVelComp( gridMassVel, g, mv, x, y - 1, z, 1u ) ) +
						( apicSampleVelComp( gridMassVel, g, mv, x, y, z + 1, 2u ) -
						  apicSampleVelComp( gridMassVel, g, mv, x, y, z - 1, 2u ) ) ) *
					  inv2dx;

	// Volume-preserving density-error correction prevents free-surface collapse under compression.
	const float overCompression = max( 0.f, occupied[idx].x - 1.f );
	const float volRestoreDiv = ( g.densityCorrectionK / max( 1.e-5f, g.dtS ) ) * overCompression;
	const float rhs = ( div - volRestoreDiv ) * ( g.dxM * g.dxM );
	gridPressureDiv[idx] = float2( 0.f, rhs );
}

// ===========================================================================
// Pass 6: Threadgroup-SRAM Tiled Multi-Sweep Red-Black SOR Pressure Projection!
// Covers 8x8x8 grid tiles with (8, 8, 4) = 256 threads. Reads pre-baked solid
// mask once per tile load into 7 KiB SRAM (sP[1000], sRhs[512], sType[1000])
// (ZERO collider SDF evaluations!) and runs 4 full Red+Black SOR sweeps!
// ===========================================================================
static inline uint8_t apicClassifyAndFetchPressure( const device float4* gridMassVel,
													const device float2* bakedColliderSdf,
													const device float2* gridPressureDiv,
													constant ApicSimParams& g, int3 gc, thread float& outP ) {
	if ( gc.x < 0 || gc.y < 0 || gc.z < 0 || gc.x >= int( g.dimX ) || gc.y >= int( g.dimY ) ||
		 gc.z >= int( g.dimZ ) ) {
		outP = 0.f;
		return 2u;
	}
	const uint32_t gIdx = apicGridIdx( uint32_t( gc.x ), uint32_t( gc.y ), uint32_t( gc.z ), g );
	if ( bakedColliderSdf[gIdx].y > 0.5f ) {
		outP = 0.f;
		return 2u;
	}
	if ( gridMassVel[gIdx].x <= 0.f ) {
		outP = 0.f;
		return 0u;
	}
	outP = gridPressureDiv[gIdx].x;
	return 1u;
}

kernel void apicRedBlackPressureTiled( const device float4* gridMassVel [[buffer( 0 )]],
									   const device ApicColliderGpu* colliders [[buffer( 1 )]],
									   const device float2* gridPressureDiv [[buffer( 2 )]],
									   device float2* nextPressure [[buffer( 4 )]],
									   constant ApicSimParams& g [[buffer( 3 )]],
									   const device float2* bakedColliderSdf [[buffer( 5 )]],
									   uint3 tgId [[threadgroup_position_in_grid]],
									   uint3 lTid [[thread_position_in_threadgroup]] ) {
	(void)colliders;
	const int3 base = int3( int( tgId.x ) * 8, int( tgId.y ) * 8, int( tgId.z ) * 8 );
	if ( base.x >= int( g.dimX ) || base.y >= int( g.dimY ) || base.z >= int( g.dimZ ) )
		return;

	threadgroup float sP[1000];
	threadgroup float sRhs[512];
	threadgroup uint8_t sType[1000]; // 0 = air (Dirichlet p=0), 1 = liquid, 2 = solid (Neumann)

	// 1. Load 8x8x8 interior (2 voxels/thread).
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const int3 gc = base + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		float pVal = 0.f;
		const uint8_t ty =
			apicClassifyAndFetchPressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, gc, pVal );
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		sP[sIdx] = pVal;
		sType[sIdx] = ty;
		sRhs[( lz << 6u ) | ( lTid.y << 3u ) | lTid.x] =
			( ty == 1u )
				? gridPressureDiv[apicGridIdx( uint32_t( gc.x ), uint32_t( gc.y ), uint32_t( gc.z ), g )].y
				: 0.f;
	}

	// 2. Load 6x (8x8) halo faces into SRAM.
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	for ( uint32_t k = flatTid; k < 384u; k += 256u ) {
		const uint32_t face = k >> 6u;
		const uint32_t u = k & 7u;
		const uint32_t v = ( k >> 3u ) & 7u;
		int3 gc = base;
		uint32_t sIdx = 0u;
		if ( face == 0u ) {
			gc += int3( -1, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 0u;
		} else if ( face == 1u ) {
			gc += int3( 8, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 9u;
		} else if ( face == 2u ) {
			gc += int3( int( u ), -1, int( v ) );
			sIdx = ( v + 1u ) * 100u + 0u * 10u + ( u + 1u );
		} else if ( face == 3u ) {
			gc += int3( int( u ), 8, int( v ) );
			sIdx = ( v + 1u ) * 100u + 9u * 10u + ( u + 1u );
		} else if ( face == 4u ) {
			gc += int3( int( u ), int( v ), -1 );
			sIdx = 0u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		} else {
			gc += int3( int( u ), int( v ), 8 );
			sIdx = 9u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		}
		float pVal = 0.f;
		const uint8_t ty =
			apicClassifyAndFetchPressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, gc, pVal );
		sP[sIdx] = pVal;
		sType[sIdx] = ty;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// 3. Inner Red-Black SOR sweeps purely in 7 KiB threadgroup SRAM!
	const uint32_t innerSweeps = max( 1u, g.parity );
	const uint32_t lx = lTid.x;
	const uint32_t ly = lTid.y;
	for ( uint32_t sw = 0u; sw < innerSweeps; ++sw ) {
		for ( uint32_t col = 0u; col < 2u; ++col ) {
			const uint32_t lz = ( lTid.z << 1u ) | ( ( lx + ly + col ) & 1u );
			const uint32_t sIdx = ( lz + 1u ) * 100u + ( ly + 1u ) * 10u + ( lx + 1u );
			if ( sType[sIdx] == 1u ) {
				const uint32_t nIdx[6] = {
					sIdx + 1u, sIdx - 1u, sIdx + 10u, sIdx - 10u, sIdx + 100u, sIdx - 100u,
				};
				float sumP = 0.f;
				float diag = 0.f;
				for ( int k = 0; k < 6; ++k ) {
					const uint8_t nt = sType[nIdx[k]];
					if ( nt != 2u ) {
						diag += 1.f;
						if ( nt == 1u )
							sumP += sP[nIdx[k]];
					}
				}
				if ( diag > 0.f ) {
					const float pGs = ( sumP - sRhs[( lz << 6u ) | ( ly << 3u ) | lx] ) / diag;
					sP[sIdx] = mix( sP[sIdx], pGs, g.sorOmega );
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// All threadgroups read the previous boundary at one instant.
	// A barrier within a tile cannot synchronize a neighbouring tile.
	for ( uint slice = 0; slice < 2; ++slice ) {
		const uint lz = lTid.z + 4 * slice;
		const uint3 gc = uint3( base ) + uint3( lTid.xy, lz );
		if ( gc.x >= g.dimX || gc.y >= g.dimY || gc.z >= g.dimZ )
			continue;
		const uint sIdx = ( lz + 1 ) * 100 + ( lTid.y + 1 ) * 10 + lTid.x + 1;
		const uint rhsIndex = ( lz << 6u ) | ( lTid.y << 3u ) | lTid.x;
		nextPressure[apicGridIdx( gc.x, gc.y, gc.z, g )] = float2( sP[sIdx], sRhs[rhsIndex] );
	}
}

// ===========================================================================
// Pass 7: Subtract Pressure Gradient from Liquid Velocity (Zero Collider SDF Evals!)
// ===========================================================================
static inline float apicSamplePressure( const device float4* gridMassVel,
										const device float2* bakedColliderSdf,
										const device float2* gridPressureDiv, constant ApicSimParams& g,
										float pSelf, int x, int y, int z ) {
	if ( x < 0 || y < 0 || z < 0 || x >= int( g.dimX ) || y >= int( g.dimY ) || z >= int( g.dimZ ) )
		return pSelf;
	const uint32_t nIdx = apicGridIdx( uint32_t( x ), uint32_t( y ), uint32_t( z ), g );
	if ( bakedColliderSdf[nIdx].y > 0.5f )
		return pSelf;
	return ( gridMassVel[nIdx].x > 0.f ) ? gridPressureDiv[nIdx].x : 0.f;
}

kernel void apicProjectVelocity( device float4* gridMassVel [[buffer( 0 )]],
								 const device ApicColliderGpu* colliders [[buffer( 1 )]],
								 const device float2* gridPressureDiv [[buffer( 2 )]],
								 constant ApicSimParams& g [[buffer( 3 )]],
								 const device float2* bakedColliderSdf [[buffer( 4 )]],
								 uint3 tid [[thread_position_in_grid]] ) {
	(void)colliders;
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	float4 mv = gridMassVel[idx];
	if ( mv.x <= 0.f || bakedColliderSdf[idx].y > 0.5f )
		return;

	const float pSelf = gridPressureDiv[idx].x;
	const int x = int( tid.x );
	const int y = int( tid.y );
	const int z = int( tid.z );
	const float inv2dx = 0.5f * g.invDxM;
	mv.y -= ( apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x + 1, y, z ) -
			  apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x - 1, y, z ) ) *
			inv2dx;
	mv.z -= ( apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x, y + 1, z ) -
			  apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x, y - 1, z ) ) *
			inv2dx;
	mv.w -= ( apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x, y, z + 1 ) -
			  apicSamplePressure( gridMassVel, bakedColliderSdf, gridPressureDiv, g, pSelf, x, y, z - 1 ) ) *
			inv2dx;
	gridMassVel[idx] = mv;
}

// ===========================================================================
// Pass 8: APIC/FLIP Hybrid Grid-to-Particle (G2P) + Advection + 32B Repack
// ===========================================================================
kernel void apicG2P( device ApicLiquidParticle* particles [[buffer( 0 )]],
					 const device float4* gridMassVel [[buffer( 1 )]],
					 const device half4* gridVelPrevColor [[buffer( 2 )]],
					 const device ApicColliderGpu* colliders [[buffer( 3 )]],
					 constant ApicSimParams& g [[buffer( 4 )]],
					 const device float2* bakedColliderSdf [[buffer( 5 )]],
					 uint pid [[thread_position_in_grid]] ) {
	if ( pid >= g.particleCount )
		return;
	ApicParticleUnpacked p = unpackApicParticle32( particles[pid] );
	if ( ( p.flags & ApicParticleActive ) == 0u )
		return;

	const float3 xp = ( p.pos - float3( g.originX, g.originY, g.originZ ) ) * g.invDxM;
	int baseX = 0, baseY = 0, baseZ = 0;
	float wx[3], wy[3], wz[3];
	apicClippedBSpline1D( xp.x, g.dimX, baseX, wx );
	apicClippedBSpline1D( xp.y, g.dimY, baseY, wy );
	apicClippedBSpline1D( xp.z, g.dimZ, baseZ, wz );

	float3 vApic = float3( 0.f );
	float3 dvFlip = float3( 0.f );
	ApicMat3 C;
	C.r0 = float3( 0.f );
	C.r1 = float3( 0.f );
	C.r2 = float3( 0.f );
	const float invDp = 4.f * g.invDxM * g.invDxM;

	for ( int dz = 0; dz < 3; ++dz ) {
		const int gz = baseZ + dz;
		const float wzv = wz[dz];
		if ( gz < 0 || gz >= int( g.dimZ ) || wzv <= 1.e-8f )
			continue;
		const float dposZ = ( float( gz ) - xp.z ) * g.dxM;
		for ( int dy = 0; dy < 3; ++dy ) {
			const int gy = baseY + dy;
			const float wyz = wy[dy] * wzv;
			if ( gy < 0 || gy >= int( g.dimY ) || wyz <= 1.e-8f )
				continue;
			const float dposY = ( float( gy ) - xp.y ) * g.dxM;
			const uint32_t rowPrefix = ( uint32_t( gz ) * g.dimY + uint32_t( gy ) ) * g.dimX;
			for ( int dx = 0; dx < 3; ++dx ) {
				const int gx = baseX + dx;
				const float w = wx[dx] * wyz;
				if ( gx < 0 || gx >= int( g.dimX ) || w <= 1.e-8f )
					continue;
				const uint32_t nIdx = rowPrefix + uint32_t( gx );
				const float3 vNew = gridMassVel[nIdx].yzw;
				const float3 vOld = float4( gridVelPrevColor[nIdx] ).xyz;
				const float3 dpos = float3( ( float( gx ) - xp.x ) * g.dxM, dposY, dposZ );
				vApic += w * vNew;
				dvFlip += w * ( vNew - vOld );
				const float3 wd = ( w * invDp ) * dpos;
				C.r0 += vNew.x * wd;
				C.r1 += vNew.y * wd;
				C.r2 += vNew.z * wd;
			}
		}
	}

	// Configurable APIC / FLIP blend: flipBlend == 0 -> pure angular-momentum-conserving APIC!
	const float3 vFlip = p.vel + dvFlip;
	float3 vNext = mix( vApic, vFlip, g.flipBlend );
	const float speed = length( vNext );
	if ( speed > g.maxSubstepSpeedMps )
		vNext *= ( g.maxSubstepSpeedMps / speed );

	float3 posNext = p.pos + vNext * g.dtS;

	// Conservative swept SDF sphere-tracing with exact 1-Lipschitz baked-grid broad-phase early-out.
	if ( g.colliderCount > 0u ) {
		const float3 segDelta = posNext - p.pos;
		const float segLen = length( segDelta );
		bool needExactTrace = true;
		if ( g.parity != 0u ) {
			const int3 gc = clamp( int3( rint( xp ) ), int3( 0 ),
								   int3( int( g.dimX ) - 1, int( g.dimY ) - 1, int( g.dimZ ) - 1 ) );
			const float3 nodePosGc =
				float3( g.originX + float( gc.x ) * g.dxM, g.originY + float( gc.y ) * g.dxM,
						g.originZ + float( gc.z ) * g.dxM );
			const float nodePhi =
				bakedColliderSdf[apicGridIdx( uint32_t( gc.x ), uint32_t( gc.y ), uint32_t( gc.z ), g )].x;
			if ( nodePhi > length( p.pos - nodePosGc ) + segLen + 1.e-4f ) {
				needExactTrace = false;
			}
		}

		if ( needExactTrace ) {
			float firstMinPhi = -1.f;
			int hitIdx = -1;
			if ( segLen > 1.e-6f ) {
				const float3 dir = segDelta / segLen;
				float traveled = 0.f;
				float3 hitN = float3( 0.f, 0.f, 1.f );
				float3 hitPos = p.pos;
				for ( uint step = 0u; step < 32u && traveled < segLen; ++step ) {
					const float3 probe = p.pos + dir * traveled;
					float minPhi = 1.e9f;
					int minIdx = -1;
					float3 minN = float3( 0.f, 0.f, 1.f );
					for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
						const ApicColliderGpu col = colliders[cIdx];
						if ( col.extra.z <= 0.f )
							continue;
						float phi = 1.f;
						float3 n = float3( 0.f, 0.f, 1.f );
						apicEvalColliderSdf( col, probe, phi, n );
						if ( phi < minPhi ) {
							minPhi = phi;
							minIdx = int( cIdx );
							minN = n;
						}
					}
					if ( step == 0u )
						firstMinPhi = minPhi;
					if ( minIdx < 0 )
						break;
					if ( minPhi <= 1.e-5f ) {
						hitIdx = minIdx;
						hitN = minN;
						hitPos = probe - min( 0.f, minPhi ) * minN;
						break;
					}
					traveled += min( minPhi, segLen - traveled );
				}
				if ( hitIdx >= 0 ) {
					const ApicColliderGpu col = colliders[uint32_t( hitIdx )];
					const float vn = dot( vNext - col.velAndFric.xyz, hitN );
					if ( vn < 0.f )
						vNext -= ( 1.f + clamp( col.extra.x, 0.f, 0.6f ) ) * vn * hitN;
					const float remDt = g.dtS * max( 0.f, 1.f - traveled / segLen );
					posNext = hitPos + vNext * remDt;
				}
			}

			// 1-Lipschitz guarantee: if no hit and initial SDF > segLen, posNext is strictly outside all colliders.
			if ( hitIdx >= 0 || firstMinPhi <= segLen + 1.e-4f ) {
				for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
					const ApicColliderGpu col = colliders[cIdx];
					if ( col.extra.z <= 0.f )
						continue;
					if ( !apicColliderOverlapsAabb( col, posNext, posNext, 1.e-4f ) )
						continue;
					float phi = 1.f;
					float3 n = float3( 0.f, 0.f, 1.f );
					apicEvalColliderSdf( col, posNext, phi, n );
					if ( phi < 0.f ) {
						posNext -= phi * n;
						const float vn = dot( vNext - col.velAndFric.xyz, n );
						if ( vn < 0.f )
							vNext -= ( 1.f + clamp( col.extra.x, 0.f, 0.6f ) ) * vn * n;
					}
				}
			}
		}
	}

	// Keep particle strictly inside domain interior margin.
	const float mMin = float( g.boundaryMargin ) * g.dxM;
	const float3 domMin = float3( g.originX, g.originY, g.originZ ) + float3( mMin );
	const float3 domMax = float3( g.originX + float( g.dimX - g.boundaryMargin ) * g.dxM - g.dxM * 0.5f,
								  g.originY + float( g.dimY - g.boundaryMargin ) * g.dxM - g.dxM * 0.5f,
								  g.originZ + float( g.dimZ - g.boundaryMargin ) * g.dxM - g.dxM * 0.5f );
	posNext = clamp( posNext, domMin, domMax );

	p.pos = posNext;
	p.vel = vNext;
	p.C = C;
	particles[pid] = packApicParticle32( p );
}

// ===========================================================================
// Pass 9..11: Screen-Space Narrow-Band Bilateral Curvature-Flow Surface Smoother
//   - liquidClearScreenBuffers
//   - liquidSplatDepthThickness
//   - liquidCurvatureSmoothKernel (van der Laan et al. 2009 / Truong & Yuksel 2018)
//   - liquidResolveOptics (refractive normals + Beer-Lambert transmittance)
// ===========================================================================
inline uint32_t floatToOrderedUint( float f ) {
	const uint32_t u = as_type<uint32_t>( f );
	const uint32_t mask = ( ( u >> 31u ) != 0u ) ? 0xFFFFFFFFu : 0x80000000u;
	return u ^ mask;
}

inline float orderedUintToFloat( uint32_t u ) {
	const uint32_t mask = ( ( u >> 31u ) != 0u ) ? 0x80000000u : 0xFFFFFFFFu;
	return as_type<float>( u ^ mask );
}

kernel void liquidClearScreenBuffers( device uint32_t* depthAtomicBuf [[buffer( 0 )]],
									  device uint32_t* thickAtomicBuf [[buffer( 1 )]],
									  constant LiquidSmoothParams& sp [[buffer( 2 )]],
									  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= sp.width || tid.y >= sp.height )
		return;
	const uint32_t idx = tid.y * sp.width + tid.x;
	depthAtomicBuf[idx] = floatToOrderedUint( sp.farPlaneM );
	thickAtomicBuf[idx] = 0u;
}

kernel void liquidSplatDepthThickness( const device ApicLiquidParticle* particles [[buffer( 0 )]],
									   device atomic_uint* depthAtomicBuf [[buffer( 1 )]],
									   device atomic_uint* thickAtomicBuf [[buffer( 2 )]],
									   constant LiquidSmoothParams& sp [[buffer( 3 )]],
									   uint pid [[thread_position_in_grid]],
									   uint lTid [[thread_index_in_threadgroup]],
									   uint tpg [[threads_per_threadgroup]] ) {
	// 1024-slot (32x32 screen-tile) TG-SRAM coalescing cache (12.0 KiB < 32 KiB) collapses
	// overlapping particle depth/thickness writes on-chip + read-before-atomic_min skips occluded pixels!
	constexpr uint32_t kSplatCacheSlots = 1024u;
	threadgroup atomic_uint sPixTag[kSplatCacheSlots];
	threadgroup atomic_uint sPixDepth[kSplatCacheSlots];
	threadgroup atomic_uint sPixThick[kSplatCacheSlots];

	const uint32_t safeTpg = max( tpg, 1u );
	for ( uint32_t s = lTid; s < kSplatCacheSlots; s += safeTpg ) {
		atomic_store_explicit( &sPixTag[s], 0xFFFFFFFFu, memory_order_relaxed );
		atomic_store_explicit( &sPixDepth[s], 0xFFFFFFFFu, memory_order_relaxed );
		atomic_store_explicit( &sPixThick[s], 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( pid < sp.particleCount ) {
		const ApicLiquidParticle p = particles[pid];
		if ( ( p.flagsPhaseScale & ApicParticleActive ) != 0u ) {
			const float4 worldPos = float4( p.posX, p.posY, p.posZ, 1.f );
			const float4 viewPos = sp.viewMat * worldPos;
			const float zView = abs( viewPos.z );
			const float4 clipPos = sp.viewProj * worldPos;
			if ( zView > sp.nearPlaneM && zView < sp.farPlaneM && clipPos.w > 1.e-5f ) {
				const float2 ndc = clipPos.xy / clipPos.w;
				if ( ndc.x >= -1.15f && ndc.x <= 1.15f && ndc.y >= -1.15f && ndc.y <= 1.15f ) {
					const float cx = ( ndc.x * 0.5f + 0.5f ) * float( sp.width );
					const float cy = ( 0.5f - ndc.y * 0.5f ) * float( sp.height );
					// Clamp extreme near-plane screen-space splat radius to bound worst-case atomics.
					const float rPx = clamp( sp.particleRadiusM * sp.focalLengthPxY / zView, 1.f, 14.f );
					const int xMin = max( 0, int( floor( cx - rPx ) ) );
					const int xMax = min( int( sp.width ) - 1, int( ceil( cx + rPx ) ) );
					const int yMin = max( 0, int( floor( cy - rPx ) ) );
					const int yMax = min( int( sp.height ) - 1, int( ceil( cy + rPx ) ) );

					const float invR2 = 1.f / ( rPx * rPx );
					const float thickScaleFixed = 2.f * sp.thicknessScaleM * 65536.f;
					for ( int py = yMin; py <= yMax; ++py ) {
						const float dy = ( float( py ) + 0.5f ) - cy;
						const uint32_t row = uint32_t( py ) * sp.width;
						const uint32_t tileRow = ( uint32_t( py ) & 31u ) << 5u;
						for ( int px = xMin; px <= xMax; ++px ) {
							const float dx = ( float( px ) + 0.5f ) - cx;
							const float r2 = ( dx * dx + dy * dy ) * invR2;
							if ( r2 >= 1.f )
								continue;
							const float hemi = sqrt( 1.f - r2 );
							const float zSurf = max( sp.nearPlaneM, zView - sp.particleRadiusM * hemi );
							const uint32_t zOrd = floatToOrderedUint( zSurf );
							const uint32_t thickFixed = uint32_t( rint( thickScaleFixed * hemi ) );
							const uint32_t idx = row + uint32_t( px );
							const uint32_t slot = tileRow | ( uint32_t( px ) & 31u );

							uint32_t curTag = atomic_load_explicit( &sPixTag[slot], memory_order_relaxed );
							while ( curTag == 0xFFFFFFFFu ) {
								if ( atomic_compare_exchange_weak_explicit(
										 &sPixTag[slot], &curTag, idx, memory_order_relaxed,
										 memory_order_relaxed ) ) {
									curTag = idx;
									break;
								}
							}
							if ( curTag == idx ) {
								if ( zOrd < atomic_load_explicit( &sPixDepth[slot], memory_order_relaxed ) ) {
									atomic_fetch_min_explicit( &sPixDepth[slot], zOrd, memory_order_relaxed );
								}
								if ( thickFixed > 0u ) {
									atomic_fetch_add_explicit( &sPixThick[slot], thickFixed,
															   memory_order_relaxed );
								}
							} else {
								if ( zOrd <
									 atomic_load_explicit( &depthAtomicBuf[idx], memory_order_relaxed ) ) {
									atomic_fetch_min_explicit( &depthAtomicBuf[idx], zOrd,
															   memory_order_relaxed );
								}
								if ( thickFixed > 0u ) {
									atomic_fetch_add_explicit( &thickAtomicBuf[idx], thickFixed,
															   memory_order_relaxed );
								}
							}
						}
					}
				}
			}
		}
	}

	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t s = lTid; s < kSplatCacheSlots; s += safeTpg ) {
		const uint32_t idx = atomic_load_explicit( &sPixTag[s], memory_order_relaxed );
		if ( idx == 0xFFFFFFFFu )
			continue;
		const uint32_t zOrd = atomic_load_explicit( &sPixDepth[s], memory_order_relaxed );
		if ( zOrd < atomic_load_explicit( &depthAtomicBuf[idx], memory_order_relaxed ) ) {
			atomic_fetch_min_explicit( &depthAtomicBuf[idx], zOrd, memory_order_relaxed );
		}
		const uint32_t thick = atomic_load_explicit( &sPixThick[s], memory_order_relaxed );
		if ( thick > 0u ) {
			atomic_fetch_add_explicit( &thickAtomicBuf[idx], thick, memory_order_relaxed );
		}
	}
}

kernel void liquidFinalizeSplatDepth( device uint32_t* depth [[buffer( 0 )]],
									  constant LiquidSmoothParams& sp [[buffer( 1 )]],
									  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= sp.width || tid.y >= sp.height )
		return;
	const uint32_t idx = tid.y * sp.width + tid.x;
	depth[idx] = as_type<uint32_t>( orderedUintToFloat( depth[idx] ) );
}

static inline float liquidEvalNarrowBandSram( const threadgroup float* tile, uint32_t tileDim, uint32_t sx,
											  uint32_t sy, float z, float bgCutoff, float maxDz,
											  float invSigma2, thread float& outW, thread float& outZn ) {
	const float zn = tile[sy * tileDim + sx];
	if ( zn >= bgCutoff ) {
		outW = 0.f;
		outZn = z;
		return z;
	}
	const float dz = zn - z;
	if ( abs( dz ) > maxDz ) {
		outW = 0.f;
		outZn = z;
		return z;
	}
	outW = exp( -dz * dz * invSigma2 );
	outZn = zn;
	return mix( z, zn, outW );
}

static inline float liquidCurvatureStepFromTile( const threadgroup float* tile, uint32_t tileDim, uint32_t tx,
												 uint32_t ty, int gx, int gy, int w, int h, float bgCutoff,
												 float maxDz, float invSigma2, float cx, float cy, float cx2,
												 float cy2, float sqrtCxCy, float curvDt ) {
	const float z = tile[ty * tileDim + tx];
	if ( z >= bgCutoff )
		return z;

	const uint32_t txL = ( gx > 0 ) ? ( tx - 1u ) : tx;
	const uint32_t txR = ( gx + 1 < w ) ? ( tx + 1u ) : tx;
	const uint32_t tyD = ( gy > 0 ) ? ( ty - 1u ) : ty;
	const uint32_t tyU = ( gy + 1 < h ) ? ( ty + 1u ) : ty;

	float wXp, wXm, wYp, wYm, wPP, wPM, wMP, wMM;
	float znXp, znXm, znYp, znYm, znPP, znPM, znMP, znMM;
	const float zXp =
		liquidEvalNarrowBandSram( tile, tileDim, txR, ty, z, bgCutoff, maxDz, invSigma2, wXp, znXp );
	const float zXm =
		liquidEvalNarrowBandSram( tile, tileDim, txL, ty, z, bgCutoff, maxDz, invSigma2, wXm, znXm );
	const float zYp =
		liquidEvalNarrowBandSram( tile, tileDim, tx, tyU, z, bgCutoff, maxDz, invSigma2, wYp, znYp );
	const float zYm =
		liquidEvalNarrowBandSram( tile, tileDim, tx, tyD, z, bgCutoff, maxDz, invSigma2, wYm, znYm );
	const float zPP =
		liquidEvalNarrowBandSram( tile, tileDim, txR, tyU, z, bgCutoff, maxDz, invSigma2, wPP, znPP );
	const float zPM =
		liquidEvalNarrowBandSram( tile, tileDim, txR, tyD, z, bgCutoff, maxDz, invSigma2, wPM, znPM );
	const float zMP =
		liquidEvalNarrowBandSram( tile, tileDim, txL, tyU, z, bgCutoff, maxDz, invSigma2, wMP, znMP );
	const float zMM =
		liquidEvalNarrowBandSram( tile, tileDim, txL, tyD, z, bgCutoff, maxDz, invSigma2, wMM, znMM );

	const float dzdx = 0.5f * ( zXp - zXm );
	const float dzdy = 0.5f * ( zYp - zYm );
	const float d2zdx2 = zXp - 2.f * z + zXm;
	const float d2zdy2 = zYp - 2.f * z + zYm;
	const float d2zdxdy = 0.25f * ( zPP - zPM - zMP + zMM );

	// Projective screen-space mean curvature H (van der Laan et al. 2009) using exact D * sqrt(D) (4x faster than pow(D, 1.5f)).
	const float D = cy2 * dzdx * dzdx + cx2 * dzdy * dzdy + cx2 * cy2 * z * z;
	const float dDdx = 2.f * cy2 * dzdx * d2zdx2 + 2.f * cx2 * dzdy * d2zdxdy + 2.f * cx2 * cy2 * z * dzdx;
	const float dDdy = 2.f * cy2 * dzdx * d2zdxdy + 2.f * cx2 * dzdy * d2zdy2 + 2.f * cx2 * cy2 * z * dzdy;
	const float Ex = 0.5f * dzdx * dDdx - d2zdx2 * D;
	const float Ey = 0.5f * dzdy * dDdy - d2zdy2 * D;
	const float d32 = D * sqrt( max( 0.f, D ) );
	const float H = ( cy * Ex + cx * Ey ) / max( 1.e-10f, 2.f * d32 );

	const float zCurv = z - curvDt * H * ( sqrtCxCy * z );
	const float wSum = 1.f + wXp + wXm + wYp + wYm + 0.5f * ( wPP + wPM + wMP + wMM );
	// True single-weighted bilateral mean (accumulates w * zn, not w * mix(z, zn, w)).
	const float zMean = ( z + wXp * znXp + wXm * znXm + wYp * znYp + wYm * znYm +
						  0.5f * ( wPP * znPP + wPM * znPM + wMP * znMP + wMM * znMM ) ) /
						wSum;
	const float zMin = min( z, min( min( znXp, znXm ), min( znYp, znYm ) ) );
	const float zMax = max( z, max( max( znXp, znXm ), max( znYp, znYm ) ) );
	return clamp( mix( zCurv, zMean, 0.35f ), zMin, zMax );
}

// Tiled 16x16 Narrow-Band Bilateral Mean Curvature-Flow Smoother with 24x24 TG-SRAM Halo (4.5 KiB)!
// Fuses 1..4 exact iterations per launch (encoded in sp.iterationIndex[19:16], defaulting to 1 for
// backwards compatibility), cutting 20 global DRAM passes down to 5 SRAM passes with zero tile seams!
kernel void liquidCurvatureSmoothKernel( const device float* depthIn [[buffer( 0 )]],
										 device float* depthOut [[buffer( 1 )]],
										 constant LiquidSmoothParams& sp [[buffer( 2 )]],
										 uint2 tgId [[threadgroup_position_in_grid]],
										 uint2 lTid [[thread_position_in_threadgroup]],
										 uint2 tgDims [[threads_per_threadgroup]],
										 uint laneId [[thread_index_in_simdgroup]] ) {
	const uint32_t fusedRaw = ( sp.iterationIndex >> 16u ) & 0xFu;
	const uint32_t fusedSteps = clamp( fusedRaw == 0u ? 1u : fusedRaw, 1u, 4u );
	const uint32_t tileDim = 16u + 2u * fusedSteps; // 18..24
	const uint32_t tileArea = tileDim * tileDim;	// 324..576

	threadgroup float sTile0[576];
	threadgroup float sTile1[576];
	threadgroup atomic_uint tgHasFluid;

	const uint32_t flatTid = lTid.y * tgDims.x + lTid.x;
	const uint32_t safeTpg = max( tgDims.x * tgDims.y, 1u );
	if ( flatTid == 0u )
		atomic_store_explicit( &tgHasFluid, 0u, memory_order_relaxed );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const int w = int( sp.width );
	const int h = int( sp.height );
	const int tgBaseX = int( tgId.x * 16u );
	const int tgBaseY = int( tgId.y * 16u );
	const int tileOriginX = tgBaseX - int( fusedSteps );
	const int tileOriginY = tgBaseY - int( fusedSteps );
	const float bgCutoff = sp.farPlaneM * 0.98f;

	// Collaboratively load (16 + 2*fusedSteps)^2 depth tile into on-chip SRAM once.
	bool localFluid = false;
	for ( uint32_t k = flatTid; k < tileArea; k += safeTpg ) {
		const uint32_t ty = k / tileDim;
		const uint32_t tx = k - ty * tileDim;
		const int sx = clamp( tileOriginX + int( tx ), 0, w - 1 );
		const int sy = clamp( tileOriginY + int( ty ), 0, h - 1 );
		const float zv = depthIn[uint32_t( sy ) * sp.width + uint32_t( sx )];
		sTile0[k] = zv;
		if ( zv < bgCutoff )
			localFluid = true;
	}
	if ( simd_any( localFluid ) && laneId == 0u )
		atomic_store_explicit( &tgHasFluid, 1u, memory_order_relaxed );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t outX = uint32_t( tgBaseX ) + lTid.x;
	const uint32_t outY = uint32_t( tgBaseY ) + lTid.y;
	if ( atomic_load_explicit( &tgHasFluid, memory_order_relaxed ) == 0u ) {
		if ( outX < sp.width && outY < sp.height ) {
			depthOut[outY * sp.width + outX] =
				sTile0[( lTid.y + fusedSteps ) * tileDim + ( lTid.x + fusedSteps )];
		}
		return;
	}

	const float maxDz = sp.bilateralDepthSigmaM * 2.5f;
	const float invSigma2 = 1.f / max( 1.e-6f, sp.bilateralDepthSigmaM * sp.bilateralDepthSigmaM );
	const float cx = 1.f / max( 1.f, sp.focalLengthPxX );
	const float cy = 1.f / max( 1.f, sp.focalLengthPxY );
	const float cx2 = cx * cx;
	const float cy2 = cy * cy;
	const float sqrtCxCy = sqrt( cx * cy );
	const float curvDt = sp.curvatureFlowDt;

	// Execute fusedSteps - 1 intermediate ping-pong iterations purely in TG-SRAM.
	for ( uint32_t step = 0u; step + 1u < fusedSteps; ++step ) {
		const uint32_t margin = step + 1u;
		const uint32_t curDim = tileDim - 2u * margin;
		const uint32_t curArea = curDim * curDim;
		const threadgroup float* srcTile = ( ( step & 1u ) == 0u ) ? sTile0 : sTile1;
		threadgroup float* dstTile = ( ( step & 1u ) == 0u ) ? sTile1 : sTile0;

		for ( uint32_t k = flatTid; k < curArea; k += safeTpg ) {
			const uint32_t cyL = k / curDim;
			const uint32_t cxL = k - cyL * curDim;
			const uint32_t tx = margin + cxL;
			const uint32_t ty = margin + cyL;
			const int gx = clamp( tileOriginX + int( tx ), 0, w - 1 );
			const int gy = clamp( tileOriginY + int( ty ), 0, h - 1 );
			dstTile[ty * tileDim + tx] = liquidCurvatureStepFromTile(
				srcTile, tileDim, tx, ty, gx, gy, w, h, bgCutoff, maxDz, invSigma2, cx, cy, cx2, cy2, sqrtCxCy,
				curvDt );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	// Final iteration writes the exact 16x16 output tile directly to depthOut.
	if ( outX < sp.width && outY < sp.height ) {
		const threadgroup float* srcTile = ( ( ( fusedSteps - 1u ) & 1u ) == 0u ) ? sTile0 : sTile1;
		const uint32_t tx = lTid.x + fusedSteps;
		const uint32_t ty = lTid.y + fusedSteps;
		depthOut[outY * sp.width + outX] = liquidCurvatureStepFromTile(
			srcTile, tileDim, tx, ty, int( outX ), int( outY ), w, h, bgCutoff, maxDz, invSigma2, cx, cy, cx2,
			cy2, sqrtCxCy, curvDt );
	}
}

// Reconstruct smooth refractive normals (with exact one-sided silhouette differences, never 50% halved)
// + TG-SRAM separable 7x7 depth-guided bilateral Gaussian thickness smoothing (zero polka-dots in Beer-Lambert!)
// for SpectralCaustics & HybridReflections with zero extra VRAM allocations.
kernel void liquidResolveOptics( const device float* depthSmoothed [[buffer( 0 )]],
								 const device uint32_t* thickAtomicBuf [[buffer( 1 )]],
								 device half4* outNormalThickness [[buffer( 2 )]],
								 device half4* outTransmittanceDepth [[buffer( 3 )]],
								 constant LiquidSmoothParams& sp [[buffer( 4 )]],
								 uint2 tid [[thread_position_in_grid]],
								 uint2 lTid [[thread_position_in_threadgroup]],
								 uint2 tgDims [[threads_per_threadgroup]] ) {
	constexpr uint32_t kHalo = 3u;
	constexpr uint32_t kMaxTile = 16u;
	constexpr uint32_t kMaxSramDim = kMaxTile + 2u * kHalo; // 22
	constexpr uint32_t kMaxSramArea = kMaxSramDim * kMaxSramDim; // 484

	threadgroup float sDepth[kMaxSramArea];
	threadgroup float sThick0[kMaxSramArea];
	threadgroup float sThickH[kMaxSramDim * kMaxTile]; // 22 x 16 = 352

	const int w = int( sp.width );
	const int h = int( sp.height );
	const uint32_t tileW = min( tgDims.x, kMaxTile );
	const uint32_t tileH = min( tgDims.y, kMaxTile );
	const uint32_t sDimX = tileW + 2u * kHalo;
	const uint32_t sDimY = tileH + 2u * kHalo;
	const uint32_t sArea = sDimX * sDimY;
	const uint32_t flatTid = lTid.y * tgDims.x + lTid.x;
	const uint32_t safeTpg = max( tgDims.x * tgDims.y, 1u );

	const int tgBaseX = int( tid.x ) - int( lTid.x );
	const int tgBaseY = int( tid.y ) - int( lTid.y );
	const int tileOriginX = tgBaseX - int( kHalo );
	const int tileOriginY = tgBaseY - int( kHalo );
	const float bgCutoff = sp.farPlaneM * 0.98f;
	const float maxDz = sp.bilateralDepthSigmaM * 2.5f;
	const float invDepthSigma2 = 1.f / max( 1.e-6f, sp.bilateralDepthSigmaM * sp.bilateralDepthSigmaM );
	const float invSpatial2 = 1.f / ( 2.f * 2.0f * 2.0f ); // sigma_s = 2.0 px

	// 1. Collaboratively load depthSmoothed & raw thickness into TG-SRAM (22x22 = 484 texels).
	for ( uint32_t k = flatTid; k < sArea; k += safeTpg ) {
		const uint32_t sy = k / sDimX;
		const uint32_t sx = k - sy * sDimX;
		const int gx = tileOriginX + int( sx );
		const int gy = tileOriginY + int( sy );
		if ( gx >= 0 && gx < w && gy >= 0 && gy < h ) {
			const uint32_t gIdx = uint32_t( gy ) * sp.width + uint32_t( gx );
			sDepth[k] = depthSmoothed[gIdx];
			sThick0[k] = float( thickAtomicBuf[gIdx] ) * ( 1.f / 65536.f );
		} else {
			sDepth[k] = sp.farPlaneM;
			sThick0[k] = 0.f;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// 2. Separable horizontal 7-tap depth-guided bilateral Gaussian thickness pass (sDimY x tileW).
	const uint32_t hCount = sDimY * tileW;
	for ( uint32_t k = flatTid; k < hCount; k += safeTpg ) {
		const uint32_t sy = k / tileW;
		const uint32_t lx = k - sy * tileW;
		const uint32_t cx = lx + kHalo;
		const uint32_t rowBase = sy * sDimX;
		const float zc = sDepth[rowBase + cx];
		if ( zc >= bgCutoff ) {
			sThickH[k] = 0.f;
			continue;
		}
		float sumT = sThick0[rowBase + cx];
		float sumW = 1.f;
		for ( int dx = -int( kHalo ); dx <= int( kHalo ); ++dx ) {
			if ( dx == 0 )
				continue;
			const uint32_t nx = uint32_t( int( cx ) + dx );
			const float zn = sDepth[rowBase + nx];
			if ( zn >= bgCutoff )
				continue;
			const float dz = zn - zc;
			if ( abs( dz ) > maxDz )
				continue;
			const float wTap = exp( -float( dx * dx ) * invSpatial2 - dz * dz * invDepthSigma2 );
			sumT += wTap * sThick0[rowBase + nx];
			sumW += wTap;
		}
		sThickH[k] = sumT / sumW;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid.x >= sp.width || tid.y >= sp.height || lTid.x >= tileW || lTid.y >= tileH )
		return;

	const uint32_t idx = tid.y * sp.width + tid.x;
	const uint32_t cx = lTid.x + kHalo;
	const uint32_t cy = lTid.y + kHalo;
	const float z = sDepth[cy * sDimX + cx];
	if ( z >= bgCutoff ) {
		outNormalThickness[idx] = half4( 0.0h, 0.0h, 1.0h, 0.0h );
		outTransmittanceDepth[idx] = half4( 1.0h, 1.0h, 1.0h, half( sp.farPlaneM ) );
		return;
	}

	// 3. Exact normal reconstruction: central difference in interior, exact 1-sided difference at silhouettes.
	const float zR = sDepth[cy * sDimX + ( cx + 1u )];
	const float zL = sDepth[cy * sDimX + ( cx - 1u )];
	const float zU = sDepth[( cy + 1u ) * sDimX + cx];
	const float zD = sDepth[( cy - 1u ) * sDimX + cx];
	const bool okR = ( zR < bgCutoff && abs( zR - z ) <= maxDz );
	const bool okL = ( zL < bgCutoff && abs( zL - z ) <= maxDz );
	const bool okU = ( zU < bgCutoff && abs( zU - z ) <= maxDz );
	const bool okD = ( zD < bgCutoff && abs( zD - z ) <= maxDz );

	float dzdx = 0.f;
	if ( okR && okL )
		dzdx = 0.5f * ( zR - zL );
	else if ( okR )
		dzdx = zR - z;
	else if ( okL )
		dzdx = z - zL;

	float dzdy = 0.f;
	if ( okU && okD )
		dzdy = 0.5f * ( zU - zD );
	else if ( okU )
		dzdy = zU - z;
	else if ( okD )
		dzdy = z - zD;

	const float3 tx = float3( z / max( 1.f, sp.focalLengthPxX ), 0.f, dzdx );
	const float3 ty = float3( 0.f, -z / max( 1.f, sp.focalLengthPxY ), dzdy );
	const float3 rawNormal = cross( tx, ty );
	const float normalLen = length( rawNormal );
	float3 normal = normalLen > 1.e-6f ? ( rawNormal / normalLen ) : float3( 0.f, 0.f, 1.f );
	if ( normal.z < 0.f )
		normal = -normal;

	// 4. Vertical 7-tap depth-guided bilateral Gaussian thickness pass -> smooth Beer-Lambert absorption.
	float thickSum = sThickH[cy * tileW + lTid.x];
	float thickW = 1.f;
	for ( int dy = -int( kHalo ); dy <= int( kHalo ); ++dy ) {
		if ( dy == 0 )
			continue;
		const uint32_t ny = uint32_t( int( cy ) + dy );
		const float zn = sDepth[ny * sDimX + cx];
		if ( zn >= bgCutoff )
			continue;
		const float dz = zn - z;
		if ( abs( dz ) > maxDz )
			continue;
		const float wTap = exp( -float( dy * dy ) * invSpatial2 - dz * dz * invDepthSigma2 );
		thickSum += wTap * sThickH[ny * tileW + lTid.x];
		thickW += wTap;
	}
	const float thicknessM = thickSum / thickW;
	const float3 transRgb = exp( -sp.beerLambertSigmaRgb.xyz * thicknessM );

	outNormalThickness[idx] = half4( normal.x, normal.y, normal.z, thicknessM );
	outTransmittanceDepth[idx] = half4( transRgb.x, transRgb.y, transRgb.z, z );
}

// ===========================================================================
// Frontier Pressure & Multiphase Extensions (Upgrades 1, 3, & Secondary)
//   - Batty-Bridson Cut-Cell (theta_solid) + Ghost-Fluid Free-Surface (theta_air)
//   - Matrix-Free 3-4 Level Galerkin Threadgroup-SRAM MGPCG + Reference Jacobi
//   - Vapor-Pressure Cavitation Nucleation + Rayleigh-Plesset Collapse Impulses
//   - 3-Class Ihmsen Secondary (Spray / Foam / Entrained Bubbles) +
//     PhysicalFieldBus SurfaceDepositEventGpu / PressureImpulseEventGpu Emission
// ===========================================================================

inline uint32_t apicLevelIdx( uint32_t x, uint32_t y, uint32_t z, uint32_t dimX, uint32_t dimY ) {
	return ( z * dimY + y ) * dimX + x;
}

inline void apicEvalMinSolidSdf( float3 pos, const device ApicColliderGpu* colliders, constant ApicSimParams& g,
								 thread float& outPhi, thread float3& outNormal, thread float3& outSolidVel,
								 thread int& outColIdx ) {
	const float mMin = float( g.boundaryMargin ) * g.dxM;
	const float3 bMin = float3( g.originX, g.originY, g.originZ ) + float3( mMin );
	const float3 bMax = float3( g.originX + float( g.dimX - g.boundaryMargin ) * g.dxM,
								g.originY + float( g.dimY - g.boundaryMargin ) * g.dxM,
								g.originZ + float( g.dimZ - g.boundaryMargin ) * g.dxM );

	// Distance to domain interior walls (positive inside fluid domain, negative inside wall margin).
	const float dXMin = pos.x - bMin.x;
	const float dXMax = bMax.x - pos.x;
	const float dYMin = pos.y - bMin.y;
	const float dYMax = bMax.y - pos.y;
	const float dZMin = pos.z - bMin.z;
	const float dZMax = bMax.z - pos.z;

	float minPhi = dXMin;
	float3 bestN = float3( 1.f, 0.f, 0.f );
	if ( dXMax < minPhi ) {
		minPhi = dXMax;
		bestN = float3( -1.f, 0.f, 0.f );
	}
	if ( dYMin < minPhi ) {
		minPhi = dYMin;
		bestN = float3( 0.f, 1.f, 0.f );
	}
	if ( dYMax < minPhi ) {
		minPhi = dYMax;
		bestN = float3( 0.f, -1.f, 0.f );
	}
	if ( dZMin < minPhi ) {
		minPhi = dZMin;
		bestN = float3( 0.f, 0.f, 1.f );
	}
	if ( dZMax < minPhi ) {
		minPhi = dZMax;
		bestN = float3( 0.f, 0.f, -1.f );
	}

	float3 bestVel = float3( 0.f );
	int bestIdx = -1;
	for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
		const ApicColliderGpu col = colliders[cIdx];
		if ( col.extra.z <= 0.f )
			continue;
		float phi = 1.e9f;
		float3 n = float3( 0.f, 0.f, 1.f );
		apicEvalColliderSdf( col, pos, phi, n );
		if ( phi < minPhi ) {
			minPhi = phi;
			bestN = n;
			bestVel = col.velAndFric.xyz;
			bestIdx = int( cIdx );
		}
	}
	outPhi = minPhi;
	outNormal = bestN;
	outSolidVel = bestVel;
	outColIdx = bestIdx;
}

// Symmetric Batty-Bridson 2D face open-area fraction theta_solid in [0, 1].
// Evaluated strictly at the shared face center (and 4 face sub-quadrants near curved walls)
// so cell i's +axis face fraction is bit-identical to cell (i + e_axis)'s -axis face fraction.
inline float apicComputeCutCellFaceFraction( float3 faceCenter, uint32_t axis,
											 const device ApicColliderGpu* colliders, constant ApicSimParams& g,
											 thread float& outSolidVelComp ) {
	float centerPhi = 1.e9f;
	float3 centerN = float3( 0.f, 0.f, 1.f );
	float3 centerVel = float3( 0.f );
	int colIdx = -1;
	apicEvalMinSolidSdf( faceCenter, colliders, g, centerPhi, centerN, centerVel, colIdx );
	outSolidVelComp = ( axis == 0u ) ? centerVel.x : ( ( axis == 1u ) ? centerVel.y : centerVel.z );

	const float band = 0.75f * g.dxM;
	if ( centerPhi >= band )
		return 1.f;
	if ( centerPhi <= -band )
		return 0.f;

	const float3 t1 = ( axis == 0u ) ? float3( 0.f, 1.f, 0.f ) : float3( 1.f, 0.f, 0.f );
	const float3 t2 = ( axis == 2u ) ? float3( 0.f, 1.f, 0.f ) : float3( 0.f, 0.f, 1.f );
	const float qOff = 0.25f * g.dxM;
	const float invHalfDx = 2.f * g.invDxM;

	float openSum = 0.f;
	const float signs[2] = { -1.f, 1.f };
	for ( int a = 0; a < 2; ++a ) {
		for ( int b = 0; b < 2; ++b ) {
			const float3 qp = faceCenter + t1 * ( signs[a] * qOff ) + t2 * ( signs[b] * qOff );
			float qPhi = 1.e9f;
			float3 qN = float3( 0.f, 0.f, 1.f );
			float3 qVel = float3( 0.f );
			int qIdx = -1;
			apicEvalMinSolidSdf( qp, colliders, g, qPhi, qN, qVel, qIdx );
			openSum += clamp( 0.5f + qPhi * invHalfDx, 0.f, 1.f );
		}
	}
	return 0.25f * openSum;
}

inline bool apicIsCellActiveFluid( int3 c, const device float4* gridMassVel,
								   const device ApicColliderGpu* colliders, constant ApicSimParams& g,
								   thread bool& outIsSolid ) {
	const int m = int( g.boundaryMargin );
	if ( c.x < m || c.y < m || c.z < m || c.x + m >= int( g.dimX ) || c.y + m >= int( g.dimY ) ||
		 c.z + m >= int( g.dimZ ) ) {
		outIsSolid = true;
		return false;
	}
	const float3 pos = float3( g.originX + float( c.x ) * g.dxM, g.originY + float( c.y ) * g.dxM,
							   g.originZ + float( c.z ) * g.dxM );
	float phi = 1.e9f;
	float3 n = float3( 0.f, 0.f, 1.f );
	float3 sv = float3( 0.f );
	int colIdx = -1;
	apicEvalMinSolidSdf( pos, colliders, g, phi, n, sv, colIdx );
	if ( phi <= 0.f ) {
		outIsSolid = true;
		return false;
	}
	outIsSolid = false;
	const uint32_t idx = apicGridIdx( uint32_t( c.x ), uint32_t( c.y ), uint32_t( c.z ), g );
	return gridMassVel[idx].x > 0.f;
}

inline float apicEvalGhostAirTheta( float cSelf, float cNbr, float minTheta ) {
	if ( minTheta <= 0.f )
		return 1.f;
	const float psiSelf = 0.5f - cSelf;
	const float psiNbr = 0.5f - cNbr;
	if ( psiSelf < 0.f && psiNbr > 0.f ) {
		const float denom = max( -psiSelf + psiNbr, 1.e-5f );
		return clamp( ( -psiSelf ) / denom, minTheta, 1.f );
	}
	return clamp( max( cSelf, 0.25f ), minTheta, 1.f );
}

// ===========================================================================
// Frontier Pass 1: Build Batty-Bridson Cut-Cell + Ghost-Fluid SPD System (L0)
// ===========================================================================
kernel void apicBuildCutCellGhostFluidSystem(
	const device float4* gridMassVel [[buffer( 0 )]], const device half* gridColorSmooth [[buffer( 1 )]],
	const device float2* gridProps [[buffer( 2 )]], const device float2* occupied [[buffer( 3 )]],
	const device ApicColliderGpu* colliders [[buffer( 4 )]], device float4* stencilL0 [[buffer( 5 )]],
	device float* rhsL0 [[buffer( 6 )]], device float* xL0 [[buffer( 7 )]],
	device float* surfJumpL0 [[buffer( 8 )]], constant ApicSimParams& g [[buffer( 9 )]],
	constant ApicMgpcgParams& mp [[buffer( 10 )]], device float2* bakedColliderSdf [[buffer( 11 )]],
	uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	const float3 nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
								   g.originZ + float( tid.z ) * g.dxM );
	const float mMin = float( g.boundaryMargin ) * g.dxM;
	const float3 bMin = float3( g.originX, g.originY, g.originZ ) + float3( mMin );
	const float3 bMax = float3( g.originX + float( g.dimX - g.boundaryMargin ) * g.dxM,
								g.originY + float( g.dimY - g.boundaryMargin ) * g.dxM,
								g.originZ + float( g.dimZ - g.boundaryMargin ) * g.dxM );
	const float wallDist = min( min( nodePos.x - bMin.x, bMax.x - nodePos.x ),
								min( min( nodePos.y - bMin.y, bMax.y - nodePos.y ),
									 min( nodePos.z - bMin.z, bMax.z - nodePos.z ) ) );
	const uint32_t m = g.boundaryMargin;
	const bool inMargin = ( tid.x < m || tid.x + m >= g.dimX || tid.y < m || tid.y + m >= g.dimY || tid.z < m ||
							tid.z + m >= g.dimZ );
	const float minColPhi =
		( g.colliderCount > 0u ) ? apicEvalMinColliderPhiOnly( nodePos, colliders, g ) : 1.e9f;
	const bool selfSolid = inMargin || ( wallDist <= 0.f ) || ( minColPhi <= 0.f );
	bakedColliderSdf[idx] = float2( minColPhi, selfSolid ? 1.f : 0.f );

	if ( selfSolid || gridMassVel[idx].x <= 0.f ) {
		stencilL0[idx] = float4( 0.f );
		rhsL0[idx] = 0.f;
		xL0[idx] = 0.f;
		surfJumpL0[idx] = 0.f;
		return;
	}
	const float minSolidPhi = min( wallDist, minColPhi );
	const bool farFromAllSolids = ( minSolidPhi > 1.76f * g.dxM );

	const float4 mvSelf = gridMassVel[idx];
	const float3 vSelf = mvSelf.yzw;
	const float localRho = max( occupied[idx].y, 1.f );
	const float sigma = gridProps[idx].y;
	const int x = int( tid.x );
	const int y = int( tid.y );
	const int z = int( tid.z );

	// Evaluate Ghost-Fluid Young-Laplace capillary pressure jump p_surf = (dt / rho) * sigma * kappa.
	float pSurf = 0.f;
	const float cSelf = apicSampleSmoothColor( gridColorSmooth, x, y, z, g );
	if ( g.enableSurfaceTension > 0u && sigma * g.surfaceTensionScale > 0.f ) {
		const float invDx = g.invDxM;
		const float inv2Dx = 0.5f * invDx;
		const float invDx2 = invDx * invDx;
		const float cXp = apicSampleSmoothColor( gridColorSmooth, x + 1, y, z, g );
		const float cXm = apicSampleSmoothColor( gridColorSmooth, x - 1, y, z, g );
		const float cYp = apicSampleSmoothColor( gridColorSmooth, x, y + 1, z, g );
		const float cYm = apicSampleSmoothColor( gridColorSmooth, x, y - 1, z, g );
		const float cZp = apicSampleSmoothColor( gridColorSmooth, x, y, z + 1, g );
		const float cZm = apicSampleSmoothColor( gridColorSmooth, x, y, z - 1, g );
		const float cx = ( cXp - cXm ) * inv2Dx;
		const float cy = ( cYp - cYm ) * inv2Dx;
		const float cz = ( cZp - cZm ) * inv2Dx;
		const float gradLen = length( float3( cx, cy, cz ) );
		if ( gradLen > g.colorGradThreshold ) {
			const float cxx = ( cXp - 2.f * cSelf + cXm ) * invDx2;
			const float cyy = ( cYp - 2.f * cSelf + cYm ) * invDx2;
			const float czz = ( cZp - 2.f * cSelf + cZm ) * invDx2;
			const float cxy = ( apicSampleSmoothColor( gridColorSmooth, x + 1, y + 1, z, g ) -
								apicSampleSmoothColor( gridColorSmooth, x + 1, y - 1, z, g ) -
								apicSampleSmoothColor( gridColorSmooth, x - 1, y + 1, z, g ) +
								apicSampleSmoothColor( gridColorSmooth, x - 1, y - 1, z, g ) ) *
							  ( 0.25f * invDx2 );
			const float cxz = ( apicSampleSmoothColor( gridColorSmooth, x + 1, y, z + 1, g ) -
								apicSampleSmoothColor( gridColorSmooth, x + 1, y, z - 1, g ) -
								apicSampleSmoothColor( gridColorSmooth, x - 1, y, z + 1, g ) +
								apicSampleSmoothColor( gridColorSmooth, x - 1, y, z - 1, g ) ) *
							  ( 0.25f * invDx2 );
			const float cyz = ( apicSampleSmoothColor( gridColorSmooth, x, y + 1, z + 1, g ) -
								apicSampleSmoothColor( gridColorSmooth, x, y + 1, z - 1, g ) -
								apicSampleSmoothColor( gridColorSmooth, x, y - 1, z + 1, g ) +
								apicSampleSmoothColor( gridColorSmooth, x, y - 1, z - 1, g ) ) *
							  ( 0.25f * invDx2 );
			const float g2 = gradLen * gradLen;
			const float lapC = cxx + cyy + czz;
			const float quadH = cx * cx * cxx + cy * cy * cyy + cz * cz * czz +
								2.f * ( cx * cy * cxy + cx * cz * cxz + cy * cz * cyz );
			const float kappaRaw = -( lapC * g2 - quadH ) / max( 1.e-8f, g2 * gradLen );
			const float kappa = clamp( kappaRaw, -2.f * invDx, 2.f * invDx );
			const float pJumpMax = 0.25f * g.dxM * g.maxSubstepSpeedMps;
			pSurf = clamp( ( g.dtS / localRho ) * sigma * g.surfaceTensionScale * kappa, -pJumpMax, pJumpMax );
		}
	}
	surfJumpL0[idx] = pSurf;

	const int3 offs[6] = {
		int3( 1, 0, 0 ), int3( -1, 0, 0 ), int3( 0, 1, 0 ), int3( 0, -1, 0 ), int3( 0, 0, 1 ), int3( 0, 0, -1 ),
	};

	float wPlus[3] = { 0.f, 0.f, 0.f };
	float diag = 0.f;
	float divSum = 0.f;
	float surfRhs = 0.f;

	for ( uint32_t k = 0u; k < 6u; ++k ) {
		const uint32_t axis = k >> 1u;
		const bool isPlus = ( k & 1u ) == 0u;
		const float sgn = isPlus ? 1.f : -1.f;
		const int3 nc = int3( tid ) + offs[k];

		bool nSolid = false;
		bool nFluid = false;
		float uSolid = 0.f;
		float aFace = 1.f;
		if ( farFromAllSolids ) {
			nFluid = gridMassVel[apicGridIdx( uint32_t( nc.x ), uint32_t( nc.y ), uint32_t( nc.z ), g )].x > 0.f;
		} else {
			float3 faceCenter = nodePos;
			if ( axis == 0u )
				faceCenter.x += sgn * 0.5f * g.dxM;
			else if ( axis == 1u )
				faceCenter.y += sgn * 0.5f * g.dxM;
			else
				faceCenter.z += sgn * 0.5f * g.dxM;

			nFluid = apicIsCellActiveFluid( nc, gridMassVel, colliders, g, nSolid );
			aFace = nSolid ? 0.f : 1.f;
			if ( mp.cutCellMinTheta > 0.f ) {
				aFace = apicComputeCutCellFaceFraction( faceCenter, axis, colliders, g, uSolid );
				if ( aFace < mp.cutCellMinTheta )
					aFace = 0.f;
			} else if ( nSolid ) {
				float cPhi = 1.e9f;
				float3 cN = float3( 0.f, 0.f, 1.f );
				float3 cVel = float3( 0.f );
				int cIdx = -1;
				apicEvalMinSolidSdf( faceCenter, colliders, g, cPhi, cN, cVel, cIdx );
				uSolid = ( axis == 0u ) ? cVel.x : ( ( axis == 1u ) ? cVel.y : cVel.z );
			}
		}
		const float vSelfComp = ( axis == 0u ) ? vSelf.x : ( ( axis == 1u ) ? vSelf.y : vSelf.z );

		if ( nSolid ) {
			divSum += sgn * uSolid;
			continue;
		}

		float uFluidFace = vSelfComp;
		if ( nFluid ) {
			const float4 nMv =
				gridMassVel[apicGridIdx( uint32_t( nc.x ), uint32_t( nc.y ), uint32_t( nc.z ), g )];
			const float vNbrComp = ( axis == 0u ) ? nMv.y : ( ( axis == 1u ) ? nMv.z : nMv.w );
			uFluidFace = 0.5f * ( vSelfComp + vNbrComp );
		}
		divSum += sgn * ( aFace * uFluidFace + ( 1.f - aFace ) * uSolid );

		if ( aFace <= 0.f )
			continue;

		if ( nFluid ) {
			diag += aFace;
			if ( isPlus )
				wPlus[axis] = aFace;
		} else {
			// Free-surface air neighbor: Ghost-Fluid Dirichlet sub-cell fraction theta_air + capillary jump.
			const float cNbr = apicSampleSmoothColor( gridColorSmooth, nc.x, nc.y, nc.z, g );
			const float thetaAir = apicEvalGhostAirTheta( cSelf, cNbr, mp.ghostAirMinTheta );
			const float gfWeight = aFace / thetaAir;
			diag += gfWeight;
			surfRhs += gfWeight * pSurf;
		}
	}

	if ( diag <= 1.e-7f ) {
		stencilL0[idx] = float4( 0.f );
		rhsL0[idx] = 0.f;
		xL0[idx] = 0.f;
		return;
	}

	const float overCompression = max( 0.f, occupied[idx].x - 1.f );
	const float volRestore = ( g.densityCorrectionK / max( 1.e-5f, g.dtS ) ) * overCompression * g.dxM;
	stencilL0[idx] = float4( wPlus[0], wPlus[1], wPlus[2], diag );
	rhsL0[idx] = -( divSum - volRestore ) * g.dxM + surfRhs;
	xL0[idx] = 0.f;
}

// ===========================================================================
// Frontier Pass 2: Exact Galerkin Coarsening A_{l+1} = P^T A_l P (Levels 1..3)
// ===========================================================================
static inline float4 apicMgpcgLoadFineStencil( const device float4* fineStencil, constant ApicMgpcgParams& mp,
											   uint32_t fx, uint32_t fy, uint32_t fz ) {
	if ( fx >= mp.fineDimX || fy >= mp.fineDimY || fz >= mp.fineDimZ )
		return float4( 0.f );
	return fineStencil[apicLevelIdx( fx, fy, fz, mp.fineDimX, mp.fineDimY )];
}

kernel void apicMgpcgCoarsenFaces( const device float4* fineStencil [[buffer( 0 )]],
								   device float4* coarseStencil [[buffer( 1 )]],
								   constant ApicMgpcgParams& mp [[buffer( 2 )]],
								   uint3 cid [[thread_position_in_grid]] ) {
	if ( cid.x >= mp.dimX || cid.y >= mp.dimY || cid.z >= mp.dimZ )
		return;
	const uint32_t bx = cid.x * 2u;
	const uint32_t by = cid.y * 2u;
	const uint32_t bz = cid.z * 2u;

	float wPx = 0.f;
	float wPy = 0.f;
	float wPz = 0.f;
	float dAirSum = 0.f;

	for ( uint32_t oz = 0u; oz < 2u; ++oz ) {
		for ( uint32_t oy = 0u; oy < 2u; ++oy ) {
			if ( cid.x + 1u < mp.dimX && bx + 1u < mp.fineDimX )
				wPx += apicMgpcgLoadFineStencil( fineStencil, mp, bx + 1u, by + oy, bz + oz ).x;
			for ( uint32_t ox = 0u; ox < 2u; ++ox ) {
				const uint32_t fx = bx + ox;
				const uint32_t fy = by + oy;
				const uint32_t fz = bz + oz;
				const float4 sf = apicMgpcgLoadFineStencil( fineStencil, mp, fx, fy, fz );
				if ( sf.w > 1.e-7f ) {
					const float wMx =
						( fx > 0u ) ? apicMgpcgLoadFineStencil( fineStencil, mp, fx - 1u, fy, fz ).x : 0.f;
					const float wMy =
						( fy > 0u ) ? apicMgpcgLoadFineStencil( fineStencil, mp, fx, fy - 1u, fz ).y : 0.f;
					const float wMz =
						( fz > 0u ) ? apicMgpcgLoadFineStencil( fineStencil, mp, fx, fy, fz - 1u ).z : 0.f;
					const float dAir = max( 0.f, sf.w - ( sf.x + wMx + sf.y + wMy + sf.z + wMz ) );
					dAirSum += dAir;
				}
			}
		}
	}
	for ( uint32_t oz = 0u; oz < 2u; ++oz ) {
		for ( uint32_t ox = 0u; ox < 2u; ++ox ) {
			if ( cid.y + 1u < mp.dimY && by + 1u < mp.fineDimY )
				wPy += apicMgpcgLoadFineStencil( fineStencil, mp, bx + ox, by + 1u, bz + oz ).y;
		}
	}
	for ( uint32_t oy = 0u; oy < 2u; ++oy ) {
		for ( uint32_t ox = 0u; ox < 2u; ++ox ) {
			if ( cid.z + 1u < mp.dimZ && bz + 1u < mp.fineDimZ )
				wPz += apicMgpcgLoadFineStencil( fineStencil, mp, bx + ox, by + oy, bz + 1u ).z;
		}
	}

	coarseStencil[apicLevelIdx( cid.x, cid.y, cid.z, mp.dimX, mp.dimY )] = float4( wPx, wPy, wPz, dAirSum );
}

kernel void apicMgpcgCoarsenDiag( device float4* coarseStencil [[buffer( 0 )]],
								  constant ApicMgpcgParams& mp [[buffer( 1 )]],
								  uint3 cid [[thread_position_in_grid]] ) {
	if ( cid.x >= mp.dimX || cid.y >= mp.dimY || cid.z >= mp.dimZ )
		return;
	const uint32_t idx = apicLevelIdx( cid.x, cid.y, cid.z, mp.dimX, mp.dimY );
	const float4 c = coarseStencil[idx];
	const float wMx =
		( cid.x > 0u ) ? coarseStencil[apicLevelIdx( cid.x - 1u, cid.y, cid.z, mp.dimX, mp.dimY )].x : 0.f;
	const float wMy =
		( cid.y > 0u ) ? coarseStencil[apicLevelIdx( cid.x, cid.y - 1u, cid.z, mp.dimX, mp.dimY )].y : 0.f;
	const float wMz =
		( cid.z > 0u ) ? coarseStencil[apicLevelIdx( cid.x, cid.y, cid.z - 1u, mp.dimX, mp.dimY )].z : 0.f;
	const float diag = c.x + wMx + c.y + wMy + c.z + wMz + c.w;
	coarseStencil[idx] = float4( c.x, c.y, c.z, diag );
}

// ===========================================================================
// Frontier Pass 3: Matrix-Free Threadgroup-SRAM Red-Black GS Smoother (21.5 KiB)
// ===========================================================================
static inline void apicMgpcgFetchNode( const device float4* stencil, const device float* xIn,
									   constant ApicMgpcgParams& mp, int3 gc, thread float& outX,
									   thread float4& outS ) {
	if ( gc.x < 0 || gc.y < 0 || gc.z < 0 || gc.x >= int( mp.dimX ) || gc.y >= int( mp.dimY ) ||
		 gc.z >= int( mp.dimZ ) ) {
		outX = 0.f;
		outS = float4( 0.f );
		return;
	}
	const uint32_t gIdx =
		apicLevelIdx( uint32_t( gc.x ), uint32_t( gc.y ), uint32_t( gc.z ), mp.dimX, mp.dimY );
	outX = xIn[gIdx];
	outS = stencil[gIdx];
}

kernel void apicMgpcgSmoothRbSram( const device float4* stencil [[buffer( 0 )]],
								   const device float* b [[buffer( 1 )]],
								   const device float* xIn [[buffer( 2 )]], device float* xOut [[buffer( 3 )]],
								   constant ApicMgpcgParams& mp [[buffer( 4 )]],
								   uint3 tgId [[threadgroup_position_in_grid]],
								   uint3 lTid [[thread_position_in_threadgroup]] ) {
	const int3 base = int3( int( tgId.x ) * 8, int( tgId.y ) * 8, int( tgId.z ) * 8 );
	if ( base.x >= int( mp.dimX ) || base.y >= int( mp.dimY ) || base.z >= int( mp.dimZ ) )
		return;

	threadgroup float sX[1000];
	threadgroup float sB[512];
	threadgroup float4 sS[1000];

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const int3 gc = base + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		float xv = 0.f;
		float4 sv = float4( 0.f );
		apicMgpcgFetchNode( stencil, xIn, mp, gc, xv, sv );
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		sX[sIdx] = xv;
		sS[sIdx] = sv;
		const bool inB = gc.x >= 0 && gc.y >= 0 && gc.z >= 0 && gc.x < int( mp.dimX ) &&
						 gc.y < int( mp.dimY ) && gc.z < int( mp.dimZ );
		sB[( lz << 6u ) | ( lTid.y << 3u ) | lTid.x] =
			inB ? b[apicLevelIdx( uint32_t( gc.x ), uint32_t( gc.y ), uint32_t( gc.z ), mp.dimX, mp.dimY )]
				: 0.f;
	}

	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	for ( uint32_t k = flatTid; k < 384u; k += 256u ) {
		const uint32_t face = k >> 6u;
		const uint32_t u = k & 7u;
		const uint32_t v = ( k >> 3u ) & 7u;
		int3 gc = base;
		uint32_t sIdx = 0u;
		if ( face == 0u ) {
			gc += int3( -1, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 0u;
		} else if ( face == 1u ) {
			gc += int3( 8, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 9u;
		} else if ( face == 2u ) {
			gc += int3( int( u ), -1, int( v ) );
			sIdx = ( v + 1u ) * 100u + 0u * 10u + ( u + 1u );
		} else if ( face == 3u ) {
			gc += int3( int( u ), 8, int( v ) );
			sIdx = ( v + 1u ) * 100u + 9u * 10u + ( u + 1u );
		} else if ( face == 4u ) {
			gc += int3( int( u ), int( v ), -1 );
			sIdx = 0u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		} else {
			gc += int3( int( u ), int( v ), 8 );
			sIdx = 9u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		}
		float xv = 0.f;
		float4 sv = float4( 0.f );
		apicMgpcgFetchNode( stencil, xIn, mp, gc, xv, sv );
		sX[sIdx] = xv;
		sS[sIdx] = sv;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t sweeps = max( 1u, mp.smootherSweeps );
	const uint32_t lx = lTid.x;
	const uint32_t ly = lTid.y;
	for ( uint32_t sw = 0u; sw < sweeps; ++sw ) {
		for ( uint32_t stepCol = 0u; stepCol < 2u; ++stepCol ) {
			const uint32_t parity = ( mp.reverseParity != 0u ) ? ( 1u - stepCol ) : stepCol;
			const uint32_t lz = ( lTid.z << 1u ) | ( ( lx + ly + parity ) & 1u );
			const uint32_t sIdx = ( lz + 1u ) * 100u + ( ly + 1u ) * 10u + ( lx + 1u );
			const float4 sC = sS[sIdx];
			if ( sC.w > 1.e-7f ) {
				const float sumN = sC.x * sX[sIdx + 1u] + sS[sIdx - 1u].x * sX[sIdx - 1u] +
								   sC.y * sX[sIdx + 10u] + sS[sIdx - 10u].y * sX[sIdx - 10u] +
								   sC.z * sX[sIdx + 100u] + sS[sIdx - 100u].z * sX[sIdx - 100u];
				const float xGs = ( sB[( lz << 6u ) | ( ly << 3u ) | lx] + sumN ) / sC.w;
				sX[sIdx] = mix( sX[sIdx], xGs, mp.omega );
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint3 gc = uint3( base ) + uint3( lTid.xy, lz );
		if ( gc.x >= mp.dimX || gc.y >= mp.dimY || gc.z >= mp.dimZ )
			continue;
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		xOut[apicLevelIdx( gc.x, gc.y, gc.z, mp.dimX, mp.dimY )] = sX[sIdx];
	}
}

// Globally synchronized in-place Red or Black Gauss-Seidel half-step for multi-tile levels.
// Guarantees exact SPD preconditioner symmetry (M = M^T > 0) across all 8x8x8 tile interfaces!
kernel void apicMgpcgSmoothRbColor( const device float4* stencil [[buffer( 0 )]],
									const device float* b [[buffer( 1 )]], device float* x [[buffer( 2 )]],
									constant ApicMgpcgParams& mp [[buffer( 3 )]],
									uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= mp.dimX || tid.y >= mp.dimY || tid.z >= mp.dimZ )
		return;
	if ( ( ( tid.x + tid.y + tid.z ) & 1u ) != ( mp.reverseParity & 1u ) )
		return;
	const uint32_t idx = apicLevelIdx( tid.x, tid.y, tid.z, mp.dimX, mp.dimY );
	const float4 sC = stencil[idx];
	if ( sC.w <= 1.e-7f ) {
		x[idx] = 0.f;
		return;
	}
	float sumN = 0.f;
	if ( tid.x + 1u < mp.dimX )
		sumN += sC.x * x[idx + 1u];
	if ( tid.x > 0u )
		sumN += stencil[idx - 1u].x * x[idx - 1u];
	if ( tid.y + 1u < mp.dimY )
		sumN += sC.y * x[idx + mp.dimX];
	if ( tid.y > 0u )
		sumN += stencil[idx - mp.dimX].y * x[idx - mp.dimX];
	const uint32_t xy = mp.dimX * mp.dimY;
	if ( tid.z + 1u < mp.dimZ )
		sumN += sC.z * x[idx + xy];
	if ( tid.z > 0u )
		sumN += stencil[idx - xy].z * x[idx - xy];
	const float xGs = ( b[idx] + sumN ) / sC.w;
	x[idx] = mix( x[idx], xGs, mp.omega );
}

// ===========================================================================
// Frontier Pass 4: Exact Adjoint Restriction (R = P^T) & Prolongation (P)
// ===========================================================================
kernel void apicMgpcgRestrict( const device float4* fineStencil [[buffer( 0 )]],
							   const device float* fineB [[buffer( 1 )]],
							   const device float* fineX [[buffer( 2 )]], device float* coarseB [[buffer( 3 )]],
							   device float* coarseX [[buffer( 4 )]],
							   constant ApicMgpcgParams& mp [[buffer( 5 )]],
							   uint3 cid [[thread_position_in_grid]] ) {
	if ( cid.x >= mp.dimX || cid.y >= mp.dimY || cid.z >= mp.dimZ )
		return;
	const uint32_t bx = cid.x * 2u;
	const uint32_t by = cid.y * 2u;
	const uint32_t bz = cid.z * 2u;

	float rSum = 0.f;
	for ( uint32_t oz = 0u; oz < 2u; ++oz ) {
		const uint32_t fz = bz + oz;
		if ( fz >= mp.fineDimZ )
			continue;
		for ( uint32_t oy = 0u; oy < 2u; ++oy ) {
			const uint32_t fy = by + oy;
			if ( fy >= mp.fineDimY )
				continue;
			for ( uint32_t ox = 0u; ox < 2u; ++ox ) {
				const uint32_t fx = bx + ox;
				if ( fx >= mp.fineDimX )
					continue;
				const uint32_t fIdx = apicLevelIdx( fx, fy, fz, mp.fineDimX, mp.fineDimY );
				const float4 sf = fineStencil[fIdx];
				if ( sf.w <= 1.e-7f )
					continue;
				float ax = sf.w * fineX[fIdx];
				if ( fx + 1u < mp.fineDimX )
					ax -= sf.x * fineX[apicLevelIdx( fx + 1u, fy, fz, mp.fineDimX, mp.fineDimY )];
				if ( fx > 0u ) {
					const uint32_t nIdx = apicLevelIdx( fx - 1u, fy, fz, mp.fineDimX, mp.fineDimY );
					ax -= fineStencil[nIdx].x * fineX[nIdx];
				}
				if ( fy + 1u < mp.fineDimY )
					ax -= sf.y * fineX[apicLevelIdx( fx, fy + 1u, fz, mp.fineDimX, mp.fineDimY )];
				if ( fy > 0u ) {
					const uint32_t nIdx = apicLevelIdx( fx, fy - 1u, fz, mp.fineDimX, mp.fineDimY );
					ax -= fineStencil[nIdx].y * fineX[nIdx];
				}
				if ( fz + 1u < mp.fineDimZ )
					ax -= sf.z * fineX[apicLevelIdx( fx, fy, fz + 1u, mp.fineDimX, mp.fineDimY )];
				if ( fz > 0u ) {
					const uint32_t nIdx = apicLevelIdx( fx, fy, fz - 1u, mp.fineDimX, mp.fineDimY );
					ax -= fineStencil[nIdx].z * fineX[nIdx];
				}
				rSum += fineB[fIdx] - ax;
			}
		}
	}
	const uint32_t cIdx = apicLevelIdx( cid.x, cid.y, cid.z, mp.dimX, mp.dimY );
	coarseB[cIdx] = rSum;
	coarseX[cIdx] = 0.f;
}

kernel void apicMgpcgProlongate( const device float4* fineStencil [[buffer( 0 )]],
								 const device float* coarseX [[buffer( 1 )]],
								 device float* fineX [[buffer( 2 )]],
								 constant ApicMgpcgParams& mp [[buffer( 3 )]],
								 uint3 fid [[thread_position_in_grid]] ) {
	if ( fid.x >= mp.fineDimX || fid.y >= mp.fineDimY || fid.z >= mp.fineDimZ )
		return;
	const uint32_t fIdx = apicLevelIdx( fid.x, fid.y, fid.z, mp.fineDimX, mp.fineDimY );
	if ( fineStencil[fIdx].w <= 1.e-7f )
		return;
	const uint32_t cIdx = apicLevelIdx( fid.x >> 1u, fid.y >> 1u, fid.z >> 1u, mp.dimX, mp.dimY );
	fineX[fIdx] += coarseX[cIdx];
}

// ===========================================================================
// Frontier Pass 5: Deterministic GPU-Resident PCG Kernels + Reference Jacobi
// ===========================================================================
kernel void apicMgpcgApplyAAndDot( const device float4* stencil [[buffer( 0 )]],
								   const device float* dVec [[buffer( 1 )]], device float* qVec [[buffer( 2 )]],
								   device float* partialDq [[buffer( 3 )]],
								   constant ApicMgpcgParams& mp [[buffer( 4 )]],
								   uint gid [[thread_position_in_grid]],
								   uint lTid [[thread_position_in_threadgroup]],
								   uint tgIdx [[threadgroup_position_in_grid]] ) {
	threadgroup float sDot[256];
	const uint32_t total = mp.dimX * mp.dimY * mp.dimZ;
	float localDq = 0.f;
	if ( gid < total ) {
		const float4 sf = stencil[gid];
		if ( sf.w > 1.e-7f ) {
			const uint32_t xy = mp.dimX * mp.dimY;
			const uint32_t z = gid / xy;
			const uint32_t rem = gid - z * xy;
			const uint32_t y = rem / mp.dimX;
			const uint32_t x = rem - y * mp.dimX;
			const float dc = dVec[gid];
			float qv = sf.w * dc;
			if ( x + 1u < mp.dimX )
				qv -= sf.x * dVec[gid + 1u];
			if ( x > 0u )
				qv -= stencil[gid - 1u].x * dVec[gid - 1u];
			if ( y + 1u < mp.dimY )
				qv -= sf.y * dVec[gid + mp.dimX];
			if ( y > 0u )
				qv -= stencil[gid - mp.dimX].y * dVec[gid - mp.dimX];
			if ( z + 1u < mp.dimZ )
				qv -= sf.z * dVec[gid + xy];
			if ( z > 0u )
				qv -= stencil[gid - xy].z * dVec[gid - xy];
			qVec[gid] = qv;
			localDq = dc * qv;
		} else {
			qVec[gid] = 0.f;
		}
	}
	sDot[lTid] = localDq;
	threadgroup_barrier( mem_flags::mem_threadgroup );
	for ( uint stride = 128u; stride > 0u; stride >>= 1u ) {
		if ( lTid < stride )
			sDot[lTid] += sDot[lTid + stride];
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	if ( lTid == 0u )
		partialDq[tgIdx] = sDot[0];
}

kernel void
apicMgpcgDotPairs( const device float4* stencil [[buffer( 0 )]], const device float* rVec [[buffer( 1 )]],
				   const device float* zVec [[buffer( 2 )]], device float2* partialPairs [[buffer( 3 )]],
				   constant ApicMgpcgParams& mp [[buffer( 4 )]], uint gid [[thread_position_in_grid]],
				   uint lTid [[thread_position_in_threadgroup]], uint tgIdx [[threadgroup_position_in_grid]] ) {
	threadgroup float2 sPair[256];
	const uint32_t total = mp.dimX * mp.dimY * mp.dimZ;
	float2 acc = float2( 0.f );
	if ( gid < total && stencil[gid].w > 1.e-7f ) {
		const float rv = rVec[gid];
		const float zv = zVec[gid];
		acc = float2( rv * zv, rv * rv );
	}
	sPair[lTid] = acc;
	threadgroup_barrier( mem_flags::mem_threadgroup );
	for ( uint stride = 128u; stride > 0u; stride >>= 1u ) {
		if ( lTid < stride )
			sPair[lTid] += sPair[lTid + stride];
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	if ( lTid == 0u )
		partialPairs[tgIdx] = sPair[0];
}

kernel void apicMgpcgReduceScalars( const device float* partialDq [[buffer( 0 )]],
									const device float2* partialPairs [[buffer( 1 )]],
									device ApicPcgScalarsGpu* scalars [[buffer( 2 )]],
									constant ApicMgpcgParams& mp [[buffer( 3 )]],
									uint lTid [[thread_position_in_threadgroup]] ) {
	threadgroup float2 sPair[256];
	float2 acc = float2( 0.f );
	if ( mp.pcgMode == 2u ) {
		for ( uint i = lTid; i < mp.totalBlocks; i += 256u )
			acc.x += partialDq[i];
	} else {
		for ( uint i = lTid; i < mp.totalBlocks; i += 256u )
			acc += partialPairs[i];
	}
	sPair[lTid] = acc;
	threadgroup_barrier( mem_flags::mem_threadgroup );
	for ( uint stride = 128u; stride > 0u; stride >>= 1u ) {
		if ( lTid < stride )
			sPair[lTid] += sPair[lTid + stride];
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}
	if ( lTid == 0u ) {
		if ( mp.pcgMode == 0u ) {
			scalars->rzCurrent = 0.f;
			scalars->rzPrev = 0.f;
			scalars->dqDot = 0.f;
			scalars->alpha = 0.f;
			scalars->beta = 0.f;
			scalars->residualNormSq = sPair[0].y;
			scalars->rhsNormSq = sPair[0].y;
			scalars->iterIndex = 0u;
		} else if ( mp.pcgMode == 1u ) {
			const float rzNew = sPair[0].x;
			const float rNormSq = sPair[0].y;
			scalars->residualNormSq = rNormSq;
			const float tol = ( mp.omega < 0.f ) ? -mp.omega : 0.f;
			const bool converged =
				( rNormSq <= 1.e-30f ) || ( tol > 0.f && rNormSq <= ( tol * tol ) * scalars->rhsNormSq );
			if ( converged ) {
				scalars->beta = 0.f;
				scalars->rzCurrent = 0.f;
				scalars->rzPrev = 0.f;
			} else {
				if ( scalars->iterIndex == 0u || scalars->rzPrev <= 1.e-30f )
					scalars->beta = 0.f;
				else
					scalars->beta = clamp( rzNew / scalars->rzPrev, 0.f, 1.e6f );
				scalars->rzCurrent = rzNew;
				scalars->rzPrev = rzNew;
			}
		} else if ( mp.pcgMode == 2u ) {
			const float dq = sPair[0].x;
			scalars->dqDot = dq;
			if ( dq > 1.e-30f && scalars->rzCurrent > 0.f ) {
				scalars->alpha = scalars->rzCurrent / dq;
				scalars->iterIndex += 1u;
			} else {
				scalars->alpha = 0.f;
			}
		}
	}
}

kernel void apicMgpcgPcgVectors( const device float4* stencil [[buffer( 0 )]],
								 const device float* bVec [[buffer( 1 )]], device float* xVec [[buffer( 2 )]],
								 device float* rVec [[buffer( 3 )]], device float* zVec [[buffer( 4 )]],
								 device float* dVec [[buffer( 5 )]], const device float* qVec [[buffer( 6 )]],
								 const device ApicPcgScalarsGpu* scalars [[buffer( 7 )]],
								 constant ApicMgpcgParams& mp [[buffer( 8 )]],
								 uint gid [[thread_position_in_grid]] ) {
	const uint32_t total = mp.dimX * mp.dimY * mp.dimZ;
	if ( gid >= total )
		return;
	const bool active = stencil[gid].w > 1.e-7f;
	if ( mp.pcgMode == 0u ) {
		xVec[gid] = 0.f;
		rVec[gid] = active ? bVec[gid] : 0.f;
		zVec[gid] = 0.f;
		dVec[gid] = 0.f;
	} else if ( mp.pcgMode == 1u ) {
		if ( !active ) {
			dVec[gid] = 0.f;
			return;
		}
		dVec[gid] = ( scalars->iterIndex == 0u ) ? zVec[gid] : ( zVec[gid] + scalars->beta * dVec[gid] );
	} else if ( mp.pcgMode == 2u ) {
		if ( !active )
			return;
		const float alpha = scalars->alpha;
		xVec[gid] += alpha * dVec[gid];
		rVec[gid] -= alpha * qVec[gid];
	} else if ( mp.pcgMode == 3u ) {
		zVec[gid] = 0.f;
	}
}

kernel void
apicJacobiStepReference( const device float4* stencil [[buffer( 0 )]], const device float* bVec [[buffer( 1 )]],
						 const device float* xIn [[buffer( 2 )]], device float* xOut [[buffer( 3 )]],
						 constant ApicMgpcgParams& mp [[buffer( 4 )]], uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= mp.dimX || tid.y >= mp.dimY || tid.z >= mp.dimZ )
		return;
	const uint32_t idx = apicLevelIdx( tid.x, tid.y, tid.z, mp.dimX, mp.dimY );
	const float4 sf = stencil[idx];
	if ( sf.w <= 1.e-7f ) {
		xOut[idx] = 0.f;
		return;
	}
	float sumN = 0.f;
	if ( tid.x + 1u < mp.dimX )
		sumN += sf.x * xIn[apicLevelIdx( tid.x + 1u, tid.y, tid.z, mp.dimX, mp.dimY )];
	if ( tid.x > 0u ) {
		const uint32_t nIdx = apicLevelIdx( tid.x - 1u, tid.y, tid.z, mp.dimX, mp.dimY );
		sumN += stencil[nIdx].x * xIn[nIdx];
	}
	if ( tid.y + 1u < mp.dimY )
		sumN += sf.y * xIn[apicLevelIdx( tid.x, tid.y + 1u, tid.z, mp.dimX, mp.dimY )];
	if ( tid.y > 0u ) {
		const uint32_t nIdx = apicLevelIdx( tid.x, tid.y - 1u, tid.z, mp.dimX, mp.dimY );
		sumN += stencil[nIdx].y * xIn[nIdx];
	}
	if ( tid.z + 1u < mp.dimZ )
		sumN += sf.z * xIn[apicLevelIdx( tid.x, tid.y, tid.z + 1u, mp.dimX, mp.dimY )];
	if ( tid.z > 0u ) {
		const uint32_t nIdx = apicLevelIdx( tid.x, tid.y, tid.z - 1u, mp.dimX, mp.dimY );
		sumN += stencil[nIdx].z * xIn[nIdx];
	}
	const float xJac = ( bVec[idx] + sumN ) / sf.w;
	xOut[idx] = mix( xIn[idx], xJac, mp.omega );
}

// ===========================================================================
// Frontier Pass 6: Cut-Cell / Ghost-Fluid Projection + Vapor Cavitation Clamp
//                  & Bubble Nucleation + Exact Curved-Wall Pressure Force
// ===========================================================================
static inline float apicClampPressurePotential( const device float* xL0, const device float2* occupied,
												constant ApicMgpcgParams& mp, float safeDt, uint32_t cIdx ) {
	float pPot = xL0[cIdx];
	if ( mp.enableCavitation > 0u ) {
		const float cRho = max( occupied[cIdx].y, 1.f );
		const float pMinPot = ( mp.vaporPressurePa - mp.ambientPressurePa ) * ( safeDt / cRho );
		pPot = max( pPot, pMinPot );
	}
	return pPot;
}

kernel void apicProjectCutCellCavitation(
	device float4* gridMassVel [[buffer( 0 )]], const device float* xL0 [[buffer( 1 )]],
	const device float4* stencilL0 [[buffer( 2 )]], const device float* surfJumpL0 [[buffer( 3 )]],
	const device half* gridColorSmooth [[buffer( 4 )]], const device float2* occupied [[buffer( 5 )]],
	const device ApicColliderGpu* colliders [[buffer( 6 )]], device atomic_int* feedbackAtomic [[buffer( 7 )]],
	device ApicSecondaryParticle* secondaryBuf [[buffer( 8 )]],
	device atomic_uint* secondaryCounters [[buffer( 9 )]], constant ApicSimParams& g [[buffer( 10 )]],
	constant ApicMgpcgParams& mp [[buffer( 11 )]], constant ApicSecondaryParams& sp [[buffer( 12 )]],
	device float* xClampedOut [[buffer( 13 )]], const device float2* bakedColliderSdf [[buffer( 14 )]],
	uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= g.dimX || tid.y >= g.dimY || tid.z >= g.dimZ )
		return;
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	const float4 sf = stencilL0[idx];
	if ( sf.w <= 1.e-7f ) {
		xClampedOut[idx] = 0.f;
		return;
	}
	float4 mv = gridMassVel[idx];
	if ( mv.x <= 0.f ) {
		xClampedOut[idx] = 0.f;
		return;
	}

	const float localRho = max( occupied[idx].y, 1.f );
	const float safeDt = max( g.dtS, 1.e-5f );
	const float3 nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
								   g.originZ + float( tid.z ) * g.dxM );

	const float rawPot = xL0[idx];
	const float pGaugeRawPa = ( localRho / safeDt ) * rawPot;
	const float pAbsRawPa = mp.ambientPressurePa + pGaugeRawPa;
	const float pSelf = apicClampPressurePotential( xL0, occupied, mp, safeDt, idx );
	xClampedOut[idx] = pSelf;

	// Upgrade 3: Vapor-pressure cavitation nucleation when p_abs < p_vapor(T, species).
	if ( mp.enableCavitation > 0u && pAbsRawPa < mp.vaporPressurePa && sp.maxSecondary > 0u ) {
		const uint32_t rawSlot = atomic_fetch_add_explicit( &secondaryCounters[0], 1u, memory_order_relaxed );
		const uint32_t slot = rawSlot % sp.maxSecondary;
		const bool reusedLiveBubble =
			( rawSlot >= sp.maxSecondary ) && ( secondaryBuf[slot].lifeRemainingS > 0.f ) &&
			( apicSecondaryClass( secondaryBuf[slot].metaAndRadiusFp16 ) == ApicSecondaryBubble );
		const float deficitFrac = ( mp.vaporPressurePa - pAbsRawPa ) / max( mp.ambientPressurePa, 1.f );
		const float radiusMm = clamp( 0.45f + 3.0f * deficitFrac, 0.35f, 4.5f );
		ApicSecondaryParticle b{};
		b.posX = nodePos.x;
		b.posY = nodePos.y;
		b.posZ = nodePos.z;
		b.metaAndRadiusFp16 =
			apicPackSecondaryMeta( ApicSecondaryBubble, ApicSecondaryFlagCavitation, sp.speciesId, radiusMm );
		b.velX = mv.y;
		b.velY = mv.z;
		b.velZ = mv.w;
		b.lifeRemainingS = 1.5f;
		secondaryBuf[slot] = b;
		if ( !reusedLiveBubble )
			atomic_fetch_add_explicit( &secondaryCounters[3], 1u, memory_order_relaxed );
		atomic_fetch_add_explicit( &secondaryCounters[4], 1u, memory_order_relaxed );
	}

	const float cSelf = apicSampleSmoothColor( gridColorSmooth, int( tid.x ), int( tid.y ), int( tid.z ), g );
	const float pSurf = surfJumpL0[idx];
	const int3 offs[6] = {
		int3( 1, 0, 0 ), int3( -1, 0, 0 ), int3( 0, 1, 0 ), int3( 0, -1, 0 ), int3( 0, 0, 1 ), int3( 0, 0, -1 ),
	};

	const float mMin = float( g.boundaryMargin ) * g.dxM;
	const float3 bMin = float3( g.originX, g.originY, g.originZ ) + float3( mMin );
	const float3 bMax = float3( g.originX + float( g.dimX - g.boundaryMargin ) * g.dxM,
								g.originY + float( g.dimY - g.boundaryMargin ) * g.dxM,
								g.originZ + float( g.dimZ - g.boundaryMargin ) * g.dxM );
	const float wallDist = min( min( nodePos.x - bMin.x, bMax.x - nodePos.x ),
								min( min( nodePos.y - bMin.y, bMax.y - nodePos.y ),
									 min( nodePos.z - bMin.z, bMax.z - nodePos.z ) ) );
	const bool farFromAllSolids = ( min( wallDist, bakedColliderSdf[idx].x ) > 1.76f * g.dxM );

	float3 gradP = float3( 0.f );
	float openFaces[6] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };

	for ( uint32_t axis = 0u; axis < 3u; ++axis ) {
		float axisGradSum = 0.f;
		float axisWeight = 0.f;
		for ( uint32_t dir = 0u; dir < 2u; ++dir ) {
			const uint32_t k = axis * 2u + dir;
			const float sgn = ( dir == 0u ) ? 1.f : -1.f;
			const int3 nc = int3( tid ) + offs[k];

			bool nSolid = false;
			bool nFluid = false;
			float aFace = 1.f;
			if ( farFromAllSolids ) {
				nFluid =
					gridMassVel[apicGridIdx( uint32_t( nc.x ), uint32_t( nc.y ), uint32_t( nc.z ), g )].x > 0.f;
			} else {
				float3 faceCenter = nodePos;
				if ( axis == 0u )
					faceCenter.x += sgn * 0.5f * g.dxM;
				else if ( axis == 1u )
					faceCenter.y += sgn * 0.5f * g.dxM;
				else
					faceCenter.z += sgn * 0.5f * g.dxM;

				nFluid = apicIsCellActiveFluid( nc, gridMassVel, colliders, g, nSolid );
				float uSolid = 0.f;
				aFace = nSolid ? 0.f : 1.f;
				if ( mp.cutCellMinTheta > 0.f ) {
					aFace = apicComputeCutCellFaceFraction( faceCenter, axis, colliders, g, uSolid );
					if ( aFace < mp.cutCellMinTheta )
						aFace = 0.f;
				}
			}
			if ( nSolid || aFace <= 0.f ) {
				openFaces[k] = 0.f;
				continue;
			}
			openFaces[k] = aFace;

			if ( nFluid ) {
				const uint32_t nIdx = apicGridIdx( uint32_t( nc.x ), uint32_t( nc.y ), uint32_t( nc.z ), g );
				const float pNbr = apicClampPressurePotential( xL0, occupied, mp, safeDt, nIdx );
				axisGradSum += aFace * sgn * ( pNbr - pSelf ) * g.invDxM;
				axisWeight += aFace;
			} else {
				const float cNbr = apicSampleSmoothColor( gridColorSmooth, nc.x, nc.y, nc.z, g );
				const float thetaAir = apicEvalGhostAirTheta( cSelf, cNbr, mp.ghostAirMinTheta );
				axisGradSum += aFace * sgn * ( pSurf - pSelf ) / ( thetaAir * g.dxM );
				axisWeight += aFace;
			}
		}
		if ( axisWeight > 1.e-6f ) {
			const float gd = axisGradSum / axisWeight;
			if ( axis == 0u )
				gradP.x = gd;
			else if ( axis == 1u )
				gradP.y = gd;
			else
				gradP.z = gd;
		}
	}

	mv.y -= gradP.x;
	mv.z -= gradP.y;
	mv.w -= gradP.z;
	gridMassVel[idx] = mv;

	// Exact Batty-Bridson Gauss-theorem curved-wall pressure force integration on dynamic rigid colliders:
	//   F_solid = p_gauge * (a_- - a_+) * dx^2.
	const float3 solidAreaVec =
		float3( openFaces[1] - openFaces[0], openFaces[3] - openFaces[2], openFaces[5] - openFaces[4] ) *
		( g.dxM * g.dxM );
	if ( dot( solidAreaVec, solidAreaVec ) > 1.e-12f && g.colliderCount > 0u ) {
		float minPhi = 1.e9f;
		int nearestDyn = -1;
		for ( uint32_t cIdx = 0u; cIdx < g.colliderCount; ++cIdx ) {
			const ApicColliderGpu col = colliders[cIdx];
			if ( col.extra.z <= 0.f || col.extra.w <= 0.5f )
				continue;
			float phi = 1.e9f;
			float3 n = float3( 0.f, 0.f, 1.f );
			apicEvalColliderSdf( col, nodePos, phi, n );
			if ( phi < minPhi && phi <= 1.6f * g.dxM ) {
				minPhi = phi;
				nearestDyn = int( cIdx );
			}
		}
		if ( nearestDyn >= 0 ) {
			const float pGaugeClampedPa = ( localRho / safeDt ) * pSelf;
			const float3 forceN = pGaugeClampedPa * solidAreaVec;
			const uint32_t fbBase = uint32_t( nearestDyn ) * 8u;
			atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 0u],
									   int32_t( rint( clamp( forceN.x * 1.e3f, -1.e8f, 1.e8f ) ) ),
									   memory_order_relaxed );
			atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 1u],
									   int32_t( rint( clamp( forceN.y * 1.e3f, -1.e8f, 1.e8f ) ) ),
									   memory_order_relaxed );
			atomic_fetch_add_explicit( &feedbackAtomic[fbBase + 2u],
									   int32_t( rint( clamp( forceN.z * 1.e3f, -1.e8f, 1.e8f ) ) ),
									   memory_order_relaxed );
		}
	}
}

// ===========================================================================
// Frontier Pass 7: 3-Class Ihmsen Secondary (Spray / Foam / Bubbles) +
//                  Rayleigh-Plesset Collapse Impulses + Surface Deposit Events
// ===========================================================================
kernel void apicSpawnIhmsenSecondary(
	const device float4* gridMassVel [[buffer( 0 )]], const device half* gridColorSmooth [[buffer( 1 )]],
	const device float2* occupied [[buffer( 2 )]], device ApicSecondaryParticle* secondaryBuf [[buffer( 3 )]],
	device atomic_uint* secondaryCounters [[buffer( 4 )]], constant ApicSimParams& g [[buffer( 5 )]],
	constant ApicSecondaryParams& sp [[buffer( 6 )]], uint3 tid [[thread_position_in_grid]] ) {
	if ( sp.maxSecondary == 0u )
		return;
	if ( tid.x < g.boundaryMargin + 1u || tid.y < g.boundaryMargin + 1u || tid.z < g.boundaryMargin + 1u ||
		 tid.x + g.boundaryMargin + 1u >= g.dimX || tid.y + g.boundaryMargin + 1u >= g.dimY ||
		 tid.z + g.boundaryMargin + 1u >= g.dimZ ) {
		return;
	}
	const uint32_t idx = apicGridIdx( tid.x, tid.y, tid.z, g );
	const float4 mv = gridMassVel[idx];
	if ( mv.x <= 0.f )
		return;

	const float3 vel = mv.yzw;
	const float speed = length( vel );
	if ( speed < 0.25f )
		return;

	const int x = int( tid.x );
	const int y = int( tid.y );
	const int z = int( tid.z );
	const float inv2dx = 0.5f * g.invDxM;

	const float3 vXp = gridMassVel[apicGridIdx( tid.x + 1u, tid.y, tid.z, g )].yzw;
	const float3 vXm = gridMassVel[apicGridIdx( tid.x - 1u, tid.y, tid.z, g )].yzw;
	const float3 vYp = gridMassVel[apicGridIdx( tid.x, tid.y + 1u, tid.z, g )].yzw;
	const float3 vYm = gridMassVel[apicGridIdx( tid.x, tid.y - 1u, tid.z, g )].yzw;
	const float3 vZp = gridMassVel[apicGridIdx( tid.x, tid.y, tid.z + 1u, g )].yzw;
	const float3 vZm = gridMassVel[apicGridIdx( tid.x, tid.y, tid.z - 1u, g )].yzw;

	const float3 curlV = float3( ( vYp.z - vYm.z ) - ( vZp.y - vZm.y ), ( vZp.x - vZm.x ) - ( vXp.z - vXm.z ),
								 ( vXp.y - vXm.y ) - ( vYp.x - vYm.x ) ) *
						 inv2dx;
	const float vortMag = length( curlV );
	const float divV = ( ( vXp.x - vXm.x ) + ( vYp.y - vYm.y ) + ( vZp.z - vZm.z ) ) * inv2dx;

	const float cSelf = apicSampleSmoothColor( gridColorSmooth, x, y, z, g );
	const float3 gradC = float3( apicSampleSmoothColor( gridColorSmooth, x + 1, y, z, g ) -
									 apicSampleSmoothColor( gridColorSmooth, x - 1, y, z, g ),
								 apicSampleSmoothColor( gridColorSmooth, x, y + 1, z, g ) -
									 apicSampleSmoothColor( gridColorSmooth, x, y - 1, z, g ),
								 apicSampleSmoothColor( gridColorSmooth, x, y, z + 1, g ) -
									 apicSampleSmoothColor( gridColorSmooth, x, y, z - 1, g ) ) *
						 inv2dx;
	const float gradLen = length( gradC );
	const bool nearSurface = ( cSelf > 0.12f && cSelf < 0.88f ) || ( gradLen > g.colorGradThreshold );

	const float localRho = max( occupied[idx].y, sp.fluidDensityKgM3 );
	const float weber = localRho * speed * speed * g.dxM / max( sp.surfaceTensionNpm, 1.e-4f );
	const float3 outwardN = gradLen > 1.e-5f ? ( -gradC / gradLen ) : float3( 0.f, 0.f, 1.f );
	const float outwardSpeed = dot( vel, outwardN );

	const float3 nodePos = float3( g.originX + float( tid.x ) * g.dxM, g.originY + float( tid.y ) * g.dxM,
								   g.originZ + float( tid.z ) * g.dxM );

	// 1. Spray: high-Weber outward-moving wave crests / jets.
	if ( nearSurface && weber >= sp.ihmsenWeberThresh && outwardSpeed > 0.25f ) {
		const uint32_t rawSlot = atomic_fetch_add_explicit( &secondaryCounters[0], 1u, memory_order_relaxed );
		const uint32_t slot = rawSlot % sp.maxSecondary;
		ApicSecondaryParticle p{};
		p.posX = nodePos.x + outwardN.x * ( 0.35f * g.dxM );
		p.posY = nodePos.y + outwardN.y * ( 0.35f * g.dxM );
		p.posZ = nodePos.z + outwardN.z * ( 0.35f * g.dxM );
		p.metaAndRadiusFp16 =
			apicPackSecondaryMeta( ApicSecondarySpray, ApicSecondaryFlagWaveCrest, sp.speciesId, 1.2f );
		p.velX = vel.x + outwardN.x * 0.45f;
		p.velY = vel.y + outwardN.y * 0.45f;
		p.velZ = vel.z + outwardN.z * 0.45f;
		p.lifeRemainingS = 2.0f;
		secondaryBuf[slot] = p;
	}

	// 2. Foam: turbulent free surface (high vorticity or moderate Weber crest).
	if ( nearSurface && ( vortMag >= sp.ihmsenVortThresh || weber >= sp.ihmsenWeberThresh * 0.65f ) ) {
		const uint32_t rawSlot = atomic_fetch_add_explicit( &secondaryCounters[0], 1u, memory_order_relaxed );
		const uint32_t slot = rawSlot % sp.maxSecondary;
		ApicSecondaryParticle p{};
		p.posX = nodePos.x;
		p.posY = nodePos.y;
		p.posZ = nodePos.z;
		p.metaAndRadiusFp16 =
			apicPackSecondaryMeta( ApicSecondaryFoam, ApicSecondaryFlagNone, sp.speciesId, 2.0f );
		p.velX = vel.x;
		p.velY = vel.y;
		p.velZ = vel.z;
		p.lifeRemainingS = sp.foamLifetimeS;
		secondaryBuf[slot] = p;
	}

	// 3. Entrained Bubbles: plunging / converging liquid below or near turbulent surface.
	if ( cSelf >= 0.45f && ( divV < -2.0f || vortMag >= sp.ihmsenVortThresh * 1.15f ) ) {
		const uint32_t rawSlot = atomic_fetch_add_explicit( &secondaryCounters[0], 1u, memory_order_relaxed );
		const uint32_t slot = rawSlot % sp.maxSecondary;
		ApicSecondaryParticle p{};
		p.posX = nodePos.x;
		p.posY = nodePos.y;
		p.posZ = nodePos.z;
		p.metaAndRadiusFp16 =
			apicPackSecondaryMeta( ApicSecondaryBubble, ApicSecondaryFlagTrappedAir, sp.speciesId, 1.5f );
		p.velX = vel.x * 0.6f;
		p.velY = vel.y * 0.6f;
		p.velZ = vel.z * 0.6f;
		p.lifeRemainingS = sp.foamLifetimeS * 1.25f;
		secondaryBuf[slot] = p;
	}
}

kernel void apicStepSecondaryParticles(
	device ApicSecondaryParticle* secondaryBuf [[buffer( 0 )]],
	const device float4* gridMassVel [[buffer( 1 )]], const device half* gridColorSmooth [[buffer( 2 )]],
	const device float* xL0 [[buffer( 3 )]], const device float2* occupied [[buffer( 4 )]],
	const device ApicColliderGpu* colliders [[buffer( 5 )]],
	device ApicSurfaceDepositEventGpu* depositEvents [[buffer( 6 )]],
	device ApicPressureImpulseEventGpu* collapseImpulses [[buffer( 7 )]],
	device atomic_uint* secondaryCounters [[buffer( 8 )]], constant ApicSimParams& g [[buffer( 9 )]],
	constant ApicSecondaryParams& sp [[buffer( 10 )]], uint sid [[thread_position_in_grid]] ) {
	const uint32_t allocCount =
		min( atomic_load_explicit( &secondaryCounters[0], memory_order_relaxed ), sp.maxSecondary );
	if ( sid >= allocCount )
		return;

	ApicSecondaryParticle p = secondaryBuf[sid];
	uint32_t cls = apicSecondaryClass( p.metaAndRadiusFp16 );
	uint32_t flags = apicSecondaryFlags( p.metaAndRadiusFp16 );
	const uint32_t speciesId = apicSecondarySpeciesId( p.metaAndRadiusFp16 );
	float radiusMm = apicSecondaryRadiusMm( p.metaAndRadiusFp16 );

	if ( cls == ApicSecondaryInactive || p.lifeRemainingS <= 0.f ) {
		p.metaAndRadiusFp16 = apicPackSecondaryMeta( ApicSecondaryInactive, 0u, speciesId, radiusMm );
		p.lifeRemainingS = 0.f;
		secondaryBuf[sid] = p;
		return;
	}

	const float dt = sp.dtS;
	p.lifeRemainingS -= dt;
	float3 pos = float3( p.posX, p.posY, p.posZ );
	float3 vel = float3( p.velX, p.velY, p.velZ );
	const float3 grav = ( g.enableGravity > 0u ) ? float3( g.gravityX, g.gravityY, g.gravityZ ) : float3( 0.f );

	// Trilinear interpolation on the APIC grid (mass-weighted velocity over occupied corners + smooth
	// color/pressure/density fields) instead of nearest-neighbor floor(x + 0.5) lookups.
	const float3 xp = ( pos - float3( g.originX, g.originY, g.originZ ) ) * g.invDxM;
	const int3 maxC = int3( int( g.dimX ) - 1, int( g.dimY ) - 1, int( g.dimZ ) - 1 );
	const bool inGrid = ( g.dimX > 0u && g.dimY > 0u && g.dimZ > 0u && xp.x >= 0.f && xp.y >= 0.f &&
						  xp.z >= 0.f && xp.x <= float( maxC.x ) && xp.y <= float( maxC.y ) &&
						  xp.z <= float( maxC.z ) );
	float4 gridMv = float4( 0.f );
	float smoothC = 0.f;
	float interpRho = sp.fluidDensityKgM3;
	float interpPPot = 0.f;
	if ( inGrid ) {
		const int3 b0 = clamp( int3( floor( xp ) ), int3( 0 ), maxC );
		const int3 b1 = min( b0 + 1, maxC );
		const float3 f = saturate( xp - float3( b0 ) );
		const float wx[2] = { 1.f - f.x, f.x };
		const float wy[2] = { 1.f - f.y, f.y };
		const float wz[2] = { 1.f - f.z, f.z };
		const uint32_t xs[2] = { uint32_t( b0.x ), uint32_t( b1.x ) };
		const uint32_t ys[2] = { uint32_t( b0.y ), uint32_t( b1.y ) };
		const uint32_t zs[2] = { uint32_t( b0.z ), uint32_t( b1.z ) };

		float massSum = 0.f;
		float3 velSum = float3( 0.f );
		float velWSum = 0.f;
		float rhoSum = 0.f;
		float rhoWSum = 0.f;
		float pSum = 0.f;
		const bool readP = ( cls == ApicSecondaryBubble && ( flags & ApicSecondaryFlagCavitation ) != 0u &&
							 g.enablePressure > 0u );
		for ( uint32_t iz = 0u; iz < 2u; ++iz ) {
			for ( uint32_t iy = 0u; iy < 2u; ++iy ) {
				const float wyz = wy[iy] * wz[iz];
				for ( uint32_t ix = 0u; ix < 2u; ++ix ) {
					const float w = wx[ix] * wyz;
					const uint32_t nIdx = apicGridIdx( xs[ix], ys[iy], zs[iz], g );
					const float4 mv = gridMassVel[nIdx];
					massSum += w * mv.x;
					smoothC += w * float( gridColorSmooth[nIdx] );
					if ( mv.x > 0.f ) {
						velSum += w * mv.yzw;
						velWSum += w;
					}
					if ( readP ) {
						const float rCell = occupied[nIdx].y;
						if ( rCell > 1.f ) {
							rhoSum += w * rCell;
							rhoWSum += w;
						}
						pSum += w * xL0[nIdx];
					}
				}
			}
		}
		gridMv.x = massSum;
		if ( velWSum > 1.e-6f )
			gridMv.yzw = velSum / velWSum;
		if ( readP ) {
			interpRho = ( rhoWSum > 1.e-6f ) ? ( rhoSum / rhoWSum ) : sp.fluidDensityKgM3;
			interpPPot = pSum;
		}
	}

	if ( cls == ApicSecondarySpray ) {
		// Ballistic air droplet with aerodynamic drag.
		vel += grav * dt;
		vel *= exp( -sp.sprayDragPerS * dt );
		pos += vel * dt;

		float phi = 1.e9f;
		float3 hitN = float3( 0.f, 0.f, 1.f );
		float3 solidVel = float3( 0.f );
		int colIdx = -1;
		apicEvalMinSolidSdf( pos, colliders, g, phi, hitN, solidVel, colIdx );
		if ( phi <= 0.01f * g.dxM ) {
			// Impact floor or solid collider -> emit 32-byte PhysicalFieldBus SurfaceDepositEventGpu!
			if ( sp.maxDepositEvents > 0u ) {
				const uint32_t dSlot =
					atomic_fetch_add_explicit( &secondaryCounters[6], 1u, memory_order_relaxed );
				if ( dSlot < sp.maxDepositEvents ) {
					const float rMm = clamp( radiusMm, 0.2f, 10.f );
					const float volMl = ( 4.1887902f * rMm * rMm * rMm ) * 1.e-3f;
					ApicSurfaceDepositEventGpu ev{};
					ev.worldX = pos.x;
					ev.worldY = pos.y;
					ev.worldZ = pos.z;
					ev.volumeMl = max( volMl, 1.e-4f );
					ev.speciesAndFlags =
						apicPackDepositMeta( speciesId, kApicDepositSourceSplash, kApicDepositFlagAtomized );
					ev.impactSpeedMps = length( vel - solidVel );
					ev.tempC = sp.fluidTempC;
					ev.soluteConcentration01 = 0.05f;
					depositEvents[dSlot] = ev;
				}
			}
			cls = ApicSecondaryInactive;
			p.lifeRemainingS = 0.f;
		}
	} else if ( cls == ApicSecondaryFoam ) {
		if ( gridMv.x > 0.f )
			vel = mix( vel, gridMv.yzw, 0.45f );
		else
			vel += grav * ( 0.35f * dt );
		pos += vel * dt;
	} else if ( cls == ApicSecondaryBubble ) {
		// Upward buoyancy acceleration opposite gravity!
		const float3 buoyAccel = -sp.bubbleBuoyancyScale * grav;
		const float3 targetVel = ( gridMv.x > 0.f ? gridMv.yzw : vel ) + buoyAccel * dt;
		vel = mix( vel + buoyAccel * dt, targetVel, 0.35f );
		pos += vel * dt;

		// Upgrade 3: Rayleigh-Plesset collapse of cavitation bubbles upon re-entering positive pressure.
		// Guard on g.enablePressure > 0u so skipped pressure projection never reads stale/uninitialized VRAM.
		if ( ( flags & ApicSecondaryFlagCavitation ) != 0u ) {
			if ( g.enablePressure > 0u ) {
				const float localRho = interpRho;
				const float pPot = interpPPot;
				const float pAbsPa = sp.ambientPressurePa + ( localRho / max( g.dtS, 1.e-5f ) ) * pPot;
				if ( pAbsPa > sp.vaporPressurePa + 250.f ) {
					const ApicVec2 rp = apicEvalRayleighPlessetCollapse(
						radiusMm * 1.e-3f, pAbsPa, sp.vaporPressurePa, localRho, sp.cavitationCollapseGain );
					const float shrinkFrac = clamp( dt / max( rp.y, 1.e-5f ), 0.15f, 1.f );
					radiusMm *= ( 1.f - 0.65f * shrinkFrac );
					if ( rp.y <= dt * 4.f || radiusMm <= 0.35f ) {
						atomic_fetch_add_explicit( &secondaryCounters[5], 1u, memory_order_relaxed );
						if ( sp.maxCollapseImpulses > 0u ) {
							const uint32_t iSlot =
								atomic_fetch_add_explicit( &secondaryCounters[7], 1u, memory_order_relaxed );
							if ( iSlot < sp.maxCollapseImpulses ) {
								ApicPressureImpulseEventGpu imp{};
								imp.worldX = pos.x;
								imp.worldY = pos.y;
								imp.worldZ = pos.z;
								imp.overpressurePa = max( rp.x, 100.f );
								imp.impulseDirX = 0.f;
								imp.impulseDirY = 0.f;
								imp.impulseDirZ = 1.f;
								imp.sourceAndFlags = apicPackPressureMeta( kApicPressureSourceCavitation,
																		   kApicPressureFlagHazard );
								collapseImpulses[iSlot] = imp;
							}
						}
						cls = ApicSecondaryInactive;
						p.lifeRemainingS = 0.f;
					}
				}
			}
		} else if ( inGrid && ( gridMv.x <= 0.f || smoothC < 0.35f ) ) {
			// Rising entrained bubble breaks the free surface -> transitions smoothly into surface Foam!
			cls = ApicSecondaryFoam;
			flags = ApicSecondaryFlagNone;
			p.lifeRemainingS = min( p.lifeRemainingS, sp.foamLifetimeS );
		}
	}

	if ( p.lifeRemainingS <= 0.f ) {
		cls = ApicSecondaryInactive;
		p.lifeRemainingS = 0.f;
	}

	p.posX = pos.x;
	p.posY = pos.y;
	p.posZ = pos.z;
	p.velX = vel.x;
	p.velY = vel.y;
	p.velZ = vel.z;
	p.metaAndRadiusFp16 = apicPackSecondaryMeta( cls, flags, speciesId, radiusMm );
	secondaryBuf[sid] = p;

	if ( cls == ApicSecondarySpray )
		atomic_fetch_add_explicit( &secondaryCounters[1], 1u, memory_order_relaxed );
	else if ( cls == ApicSecondaryFoam )
		atomic_fetch_add_explicit( &secondaryCounters[2], 1u, memory_order_relaxed );
	else if ( cls == ApicSecondaryBubble )
		atomic_fetch_add_explicit( &secondaryCounters[3], 1u, memory_order_relaxed );
}

// Primary APIC droplet impact -> SurfaceDepositEventGpu ring emitter (feeds SurfaceLiquidField!).
kernel void apicEmitDropletDeposits( const device ApicLiquidParticle* particles [[buffer( 0 )]],
									 const device ApicColliderGpu* colliders [[buffer( 1 )]],
									 const device ApicLiquidSpeciesGpu* speciesTable [[buffer( 2 )]],
									 device ApicSurfaceDepositEventGpu* depositEvents [[buffer( 3 )]],
									 device atomic_uint* secondaryCounters [[buffer( 4 )]],
									 constant ApicSimParams& g [[buffer( 5 )]],
									 constant ApicSecondaryParams& sp [[buffer( 6 )]],
									 uint pid [[thread_position_in_grid]] ) {
	if ( sp.maxDepositEvents == 0u || pid >= g.particleCount )
		return;
	const ApicParticleUnpacked p = unpackApicParticle32( particles[pid] );
	if ( ( p.flags & ApicParticleActive ) == 0u )
		return;

	float phi = 1.e9f;
	float3 n = float3( 0.f, 0.f, 1.f );
	float3 solidVel = float3( 0.f );
	int colIdx = -1;
	apicEvalMinSolidSdf( p.pos, colliders, g, phi, n, solidVel, colIdx );
	const float vn = dot( p.vel - solidVel, n );
	if ( phi > 0.35f * g.dxM || vn > -0.25f )
		return;

	const uint32_t slot = atomic_fetch_add_explicit( &secondaryCounters[6], 1u, memory_order_relaxed );
	if ( slot >= sp.maxDepositEvents )
		return;

	const uint32_t specIdx = ( g.phaseCount > 0u ) ? min( p.phaseId, g.phaseCount - 1u ) : 0u;
	const ApicLiquidSpeciesGpu spec = speciesTable[specIdx];
	const float speed = length( p.vel - solidVel );
	const float weber = spec.densityKgM3 * speed * speed * g.dxM / max( spec.surfaceTensionNm, 1.e-4f );
	const uint32_t dFlags = ( weber >= sp.ihmsenWeberThresh ) ? kApicDepositFlagAtomized : 0u;

	ApicSurfaceDepositEventGpu ev{};
	ev.worldX = p.pos.x;
	ev.worldY = p.pos.y;
	ev.worldZ = p.pos.z;
	ev.volumeMl = max( g.particleVol0 * 1.e6f, 1.e-4f );
	ev.speciesAndFlags = apicPackDepositMeta( sp.speciesId, kApicDepositSourceSplash, dFlags );
	ev.impactSpeedMps = speed;
	ev.tempC = sp.fluidTempC;
	ev.soluteConcentration01 = clamp( spec.efflorescenceSoluteFrac, 0.f, 1.f );
	depositEvents[slot] = ev;
}

kernel void apicResetSecondaryLiveCounts( device uint32_t* secondaryCounters [[buffer( 0 )]],
										  uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u )
		return;
	secondaryCounters[1] = 0u;
	secondaryCounters[2] = 0u;
	secondaryCounters[3] = 0u;
}
