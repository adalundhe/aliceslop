#include <metal_stdlib>
#include "SparseFluidVdb.h"

using namespace metal;
using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;

// ===========================================================================
// Sparse Brick-Allocated 3D VDB Gas, BFECC Advection & Combustion/Steam Solver
// Apple M5 Max 40-Core Metal Compute Implementation
//
// Threadgroup mapping:
//   - 1 threadgroup per active 8x8x8 brick (indirect dispatch via VdbIndirectDispatch).
//   - Threadgroup size: (8, 8, 4) = 256 threads (8 SIMD groups):
//       * Full-brick passes process z0 = tid.z and z1 = tid.z + 4 (2 voxels/thread).
//       * Red-Black SOR pressure projection maps each thread directly to 1 Red or
//         1 Black voxel (lz = tid.z * 2 + ((tid.x + tid.y + parity) & 1)) -> 100%
//         SIMD lane utilization with zero branch divergence!
// ===========================================================================

inline uint32_t vdbLookupSlot( const device uint32_t* brickTable, int3 bCoord, constant VdbSimParams& p ) {
	if ( bCoord.x < 0 || bCoord.y < 0 || bCoord.z < 0 || bCoord.x >= int( p.brickDimX ) ||
		 bCoord.y >= int( p.brickDimY ) || bCoord.z >= int( p.brickDimZ ) ) {
		return kVdbEmptyBrick;
	}
	return brickTable[vdbCoarseIndex( uint32_t( bCoord.x ), uint32_t( bCoord.y ), uint32_t( bCoord.z ),
									  p.brickDimX, p.brickDimY )];
}

inline float4 vdbLoadVoxel( const device uint32_t* brickTable, const device half4* pool, int3 vCoord,
							constant VdbSimParams& p ) {
	const int3 dim = int3( int( p.brickDimX * kVdbBrickDim ), int( p.brickDimY * kVdbBrickDim ),
						   int( p.brickDimZ * kVdbBrickDim ) );
	if ( vCoord.x < 0 || vCoord.y < 0 || vCoord.z < 0 || vCoord.x >= dim.x || vCoord.y >= dim.y ||
		 vCoord.z >= dim.z ) {
		return float4( 0.f );
	}
	const uint32_t bx = uint32_t( vCoord.x ) >> kVdbBrickShift;
	const uint32_t by = uint32_t( vCoord.y ) >> kVdbBrickShift;
	const uint32_t bz = uint32_t( vCoord.z ) >> kVdbBrickShift;
	const uint32_t slot = brickTable[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	if ( slot == kVdbEmptyBrick )
		return float4( 0.f );
	const uint32_t off =
		vdbPoolVoxelOffset( slot, uint32_t( vCoord.x ) & kVdbBrickMask, uint32_t( vCoord.y ) & kVdbBrickMask,
							uint32_t( vCoord.z ) & kVdbBrickMask );
	return float4( pool[off] );
}

inline float vdbLoadPressure( const device uint32_t* brickTable, const device float2* scratch, int3 vCoord,
							  constant VdbSimParams& p ) {
	const int3 dim = int3( int( p.brickDimX * kVdbBrickDim ), int( p.brickDimY * kVdbBrickDim ),
						   int( p.brickDimZ * kVdbBrickDim ) );
	if ( vCoord.x < 0 || vCoord.y < 0 || vCoord.z < 0 || vCoord.x >= dim.x || vCoord.y >= dim.y ||
		 vCoord.z >= dim.z ) {
		return 0.f;
	}
	const uint32_t bx = uint32_t( vCoord.x ) >> kVdbBrickShift;
	const uint32_t by = uint32_t( vCoord.y ) >> kVdbBrickShift;
	const uint32_t bz = uint32_t( vCoord.z ) >> kVdbBrickShift;
	const uint32_t slot = brickTable[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	if ( slot == kVdbEmptyBrick )
		return 0.f; // Open-atmosphere Dirichlet p = 0 outside active bricks
	const uint32_t off =
		vdbPoolVoxelOffset( slot, uint32_t( vCoord.x ) & kVdbBrickMask, uint32_t( vCoord.y ) & kVdbBrickMask,
							uint32_t( vCoord.z ) & kVdbBrickMask );
	return scratch[off].x;
}

// Trilinear sample in virtual voxel coordinates with simultaneous 8-corner min/max bounds for BFECC clamping.
inline float4 vdbSampleTrilinearWithBounds( const device uint32_t* brickTable, const device half4* pool,
											float3 vPos, constant VdbSimParams& p, thread float4& outMin,
											thread float4& outMax ) {
	const float3 dimMax =
		float3( float( p.brickDimX * kVdbBrickDim ) - 1.001f, float( p.brickDimY * kVdbBrickDim ) - 1.001f,
				float( p.brickDimZ * kVdbBrickDim ) - 1.001f );
	const float3 clamped = clamp( vPos, float3( 0.f ), dimMax );
	const int3 b0 = int3( floor( clamped ) );
	const float3 f = clamped - float3( b0 );

	const float4 c000 = vdbLoadVoxel( brickTable, pool, b0 + int3( 0, 0, 0 ), p );
	const float4 c100 = vdbLoadVoxel( brickTable, pool, b0 + int3( 1, 0, 0 ), p );
	const float4 c010 = vdbLoadVoxel( brickTable, pool, b0 + int3( 0, 1, 0 ), p );
	const float4 c110 = vdbLoadVoxel( brickTable, pool, b0 + int3( 1, 1, 0 ), p );
	const float4 c001 = vdbLoadVoxel( brickTable, pool, b0 + int3( 0, 0, 1 ), p );
	const float4 c101 = vdbLoadVoxel( brickTable, pool, b0 + int3( 1, 0, 1 ), p );
	const float4 c011 = vdbLoadVoxel( brickTable, pool, b0 + int3( 0, 1, 1 ), p );
	const float4 c111 = vdbLoadVoxel( brickTable, pool, b0 + int3( 1, 1, 1 ), p );

	outMin = min( min( min( c000, c100 ), min( c010, c110 ) ), min( min( c001, c101 ), min( c011, c111 ) ) );
	outMax = max( max( max( c000, c100 ), max( c010, c110 ) ), max( max( c001, c101 ), max( c011, c111 ) ) );

	const float4 c00 = mix( c000, c100, f.x );
	const float4 c10 = mix( c010, c110, f.x );
	const float4 c01 = mix( c001, c101, f.x );
	const float4 c11 = mix( c011, c111, f.x );
	const float4 c0 = mix( c00, c10, f.y );
	const float4 c1 = mix( c01, c11, f.y );
	return mix( c0, c1, f.z );
}

inline float4 vdbSampleTrilinear( const device uint32_t* brickTable, const device half4* pool, float3 vPos,
								  constant VdbSimParams& p ) {
	float4 mn, mx;
	return vdbSampleTrilinearWithBounds( brickTable, pool, vPos, p, mn, mx );
}

// Lock-free atomic coarse brick allocation.
// All pool slots are pre-zeroed on reset so newly allocated slots are immediately zero-initialized.
inline void vdbTryAllocateBrick( device atomic_uint* brickTable, device VdbActiveBrickInfo* activeBricks,
								 device atomic_uint* indirectAtomic, uint32_t bx, uint32_t by, uint32_t bz,
								 uint16_t brickFlags, constant VdbSimParams& p ) {
	if ( bx >= p.brickDimX || by >= p.brickDimY || bz >= p.brickDimZ )
		return;
	const uint32_t cIdx = vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY );
	const uint32_t cur = atomic_load_explicit( &brickTable[cIdx], memory_order_relaxed );
	if ( cur != kVdbEmptyBrick )
		return;

	// Reserve coarse entry with sentinel 0xFFFFFFFEu so only one thread allocates a slot.
	uint32_t expected = kVdbEmptyBrick;
	const uint32_t kPending = 0xFFFFFFFEu;
	while ( !atomic_compare_exchange_weak_explicit( &brickTable[cIdx], &expected, kPending,
													memory_order_relaxed, memory_order_relaxed ) ) {
		if ( expected != kVdbEmptyBrick )
			return;
	}

	// Atomically claim a slot from indirectAtomic[3] (activeBrickCount) via CAS so
	// activeBrickCount never transiently exceeds maxActiveBricks and every overflow is counted.
	uint32_t slot = atomic_load_explicit( &indirectAtomic[3], memory_order_relaxed );
	for ( ;; ) {
		if ( slot >= p.maxActiveBricks ) {
			// Pool exhausted: restore empty sentinel & record explicit brickPoolOverflowCount (never silent).
			atomic_fetch_add_explicit( &indirectAtomic[5], 1u, memory_order_relaxed );
			atomic_store_explicit( &brickTable[cIdx], kVdbEmptyBrick, memory_order_relaxed );
			return;
		}
		if ( atomic_compare_exchange_weak_explicit( &indirectAtomic[3], &slot, slot + 1u, memory_order_relaxed,
													memory_order_relaxed ) ) {
			break;
		}
	}

	VdbActiveBrickInfo info;
	info.bx = uint16_t( bx );
	info.by = uint16_t( by );
	info.bz = uint16_t( bz );
	info.flags = uint16_t( VdbBrickActive | brickFlags );
	info.brickSlot = slot;
	info.idleFrames = 0u;
	activeBricks[slot] = info;

	atomic_store_explicit( &brickTable[cIdx], slot, memory_order_relaxed );

	// Keep indirectAtomic[0] (threadgroupsPerGridX) and indirectAtomic[4] (peakBrickCount) synced.
	const uint32_t newCount = slot + 1u;
	atomic_fetch_max_explicit( &indirectAtomic[0], newCount, memory_order_relaxed );
	atomic_fetch_max_explicit( &indirectAtomic[4], newCount, memory_order_relaxed );
	if ( ( brickFlags & VdbBrickHasHotFlame ) != 0u )
		atomic_fetch_add_explicit( &indirectAtomic[6], 1u, memory_order_relaxed );
}

// ===========================================================================
// Pass 0: Reset page table, indirect args, and zero brick pools
// ===========================================================================
kernel void vdbResetPageTable( device uint32_t* brickTable [[buffer( 0 )]],
							   device VdbIndirectDispatch* indirect [[buffer( 1 )]],
							   constant VdbSimParams& p [[buffer( 2 )]],
							   uint gid [[thread_position_in_grid]] ) {
	const uint totalCoarse = p.brickDimX * p.brickDimY * p.brickDimZ;
	if ( gid < totalCoarse )
		brickTable[gid] = kVdbEmptyBrick;
	if ( gid == 0u ) {
		indirect->threadgroupsPerGridX = 0u;
		indirect->threadgroupsPerGridY = 1u;
		indirect->threadgroupsPerGridZ = 1u;
		indirect->activeBrickCount = 0u;
		indirect->peakBrickCount = 0u;
		indirect->overflowCount = 0u;
		indirect->activeHotBrickCount = 0u;
		indirect->evictedBrickCount = 0u;
	}
}

kernel void vdbZeroBrickPools( device half4* velDivA [[buffer( 0 )]], device half4* chemA [[buffer( 1 )]],
							   device half4* velDivB [[buffer( 2 )]], device half4* chemB [[buffer( 3 )]],
							   device float2* scratchA [[buffer( 4 )]], device half4* scratchB [[buffer( 5 )]],
							   constant VdbSimParams& p [[buffer( 6 )]],
							   uint gid [[thread_position_in_grid]] ) {
	const uint totalPoolVoxels = p.maxActiveBricks * kVdbBrickVoxelCount;
	if ( gid >= totalPoolVoxels )
		return;
	const half4 z = half4( 0.0h );
	velDivA[gid] = z;
	chemA[gid] = z;
	velDivB[gid] = z;
	chemB[gid] = z;
	scratchA[gid] = float2( 0.f );
	scratchB[gid] = z;
}

// ===========================================================================
// Pass 1: On-Demand Coarse Brick Allocation for Active Emitters
// ===========================================================================
kernel void vdbAllocateEmitterBricks( device atomic_uint* brickTable [[buffer( 0 )]],
									  device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
									  device atomic_uint* indirectAtomic [[buffer( 2 )]],
									  const device VdbEmitterGpu* emitters [[buffer( 3 )]],
									  constant VdbSimParams& p [[buffer( 4 )]],
									  uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.brickDimX || tid.y >= p.brickDimY || tid.z >= p.brickDimZ )
		return;
	const float brickSizeM = float( kVdbBrickDim ) * p.voxelDxM;
	const float3 bMin =
		float3( p.originX + float( tid.x ) * brickSizeM, p.originY + float( tid.y ) * brickSizeM,
				p.originZ + float( tid.z ) * brickSizeM );
	const float3 bMax = bMin + float3( brickSizeM );
	// Expand test box by 1 full brick margin so advection/pressure stencil has active neighbors.
	const float margin = brickSizeM;

	for ( uint32_t i = 0u; i < p.emitterCount; ++i ) {
		const VdbEmitterGpu em = emitters[i];
		if ( em.typeAndFlags.y == 0u )
			continue;
		const float3 pos = em.posAndRadiusM.xyz;
		const float r = em.posAndRadiusM.w + margin;
		const float3 closest = clamp( pos, bMin, bMax );
		const float3 d = pos - closest;
		if ( dot( d, d ) <= r * r ) {
			const uint16_t flag =
				( em.typeAndFlags.x == VdbEmitterFuelFire ) ? uint16_t( VdbBrickHasHotFlame ) : 0u;
			vdbTryAllocateBrick( brickTable, activeBricks, indirectAtomic, tid.x, tid.y, tid.z, flag, p );
			return;
		}
	}
}

// ===========================================================================
// Pass 2: Inject Emitters into Active Bricks Only
// ===========================================================================
kernel void vdbInjectEmitters( const device VdbActiveBrickInfo* activeBricks [[buffer( 0 )]],
							   const device VdbIndirectDispatch* indirect [[buffer( 1 )]],
							   const device VdbEmitterGpu* emitters [[buffer( 2 )]],
							   device half4* velDivA [[buffer( 3 )]], device half4* chemA [[buffer( 4 )]],
							   constant VdbSimParams& p [[buffer( 5 )]],
							   uint3 tgId [[threadgroup_position_in_grid]],
							   uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float3 worldPos =
			float3( p.originX + ( float( baseVoxel.x + int( lTid.x ) ) + 0.5f ) * p.voxelDxM,
					p.originY + ( float( baseVoxel.y + int( lTid.y ) ) + 0.5f ) * p.voxelDxM,
					p.originZ + ( float( baseVoxel.z + int( lz ) ) + 0.5f ) * p.voxelDxM );

		float4 velDiv = float4( velDivA[off] );
		float4 chem = float4( chemA[off] );
		bool touched = false;

		for ( uint32_t eIdx = 0u; eIdx < p.emitterCount; ++eIdx ) {
			const VdbEmitterGpu em = emitters[eIdx];
			if ( em.typeAndFlags.y == 0u || em.typeAndFlags.x == VdbEmitterWaterQuench )
				continue;
			const float r = max( 1.e-4f, em.posAndRadiusM.w );
			const float dist = length( worldPos - em.posAndRadiusM.xyz );
			if ( dist >= r )
				continue;
			const float falloff = 1.f - ( dist / r );
			const float smoothW = falloff * falloff * ( 3.f - 2.f * falloff );
			touched = true;

			if ( em.typeAndFlags.x == VdbEmitterScalarPulse ) {
				// Sharp Gaussian/compact pulse for advection validation
				const float sharpW = exp( -4.5f * ( dist / r ) * ( dist / r ) );
				chem.x = max( chem.x, em.chemRates.x * sharpW );
				chem.z = max( chem.z, em.chemRates.z * sharpW );
				if ( em.typeAndFlags.z > 0u )
					velDiv.xyz = em.velAndWaterRate.xyz;
			} else {
				const float dt = p.dtS;
				chem.x = min( 10.f, chem.x + em.chemRates.x * smoothW * dt );
				if ( em.chemRates.y > 0.f )
					chem.y = max( chem.y, em.chemRates.y * smoothW );
				chem.z = min( 10.f, chem.z + em.chemRates.z * smoothW * dt );
				chem.w = min( 10.f, chem.w + em.chemRates.w * smoothW * dt );
				if ( em.typeAndFlags.z > 0u )
					velDiv.xyz = mix( velDiv.xyz, em.velAndWaterRate.xyz, smoothW );
				else
					velDiv.xyz += em.velAndWaterRate.xyz * smoothW * min( 1.f, dt * 6.f );
			}
		}

		if ( touched ) {
			velDivA[off] = half4( velDiv );
			chemA[off] = half4( chem );
		}
	}
}

// ===========================================================================
// Pass 3A & 3B: Fused Dual-Field 2nd-Order BFECC / MacCormack Advection
// Collaboratively caches 27 neighbor brick slots + 10x10x10 TG-SRAM tile
// (16.1 KiB < 32 KiB) so departure/reverse stencils hit on-chip SRAM with zero
// per-voxel brickTable lookups and zero redundant BFECC min/max re-fetches!
// ===========================================================================
inline void vdbCacheNeighborBrickSlots( const device uint32_t* brickTable, VdbActiveBrickInfo info,
										constant VdbSimParams& p, uint32_t flatTid,
										threadgroup uint32_t* sNbrSlot ) {
	if ( flatTid < 27u ) {
		const int dz = int( flatTid / 9u ) - 1;
		const int rem = int( flatTid % 9u );
		const int dy = ( rem / 3 ) - 1;
		const int dx = ( rem % 3 ) - 1;
		sNbrSlot[flatTid] = vdbLookupSlot(
			brickTable, int3( int( info.bx ) + dx, int( info.by ) + dy, int( info.bz ) + dz ), p );
	}
}

inline half4 vdbLoadHalf4FromNbrSlots( const threadgroup uint32_t* sNbrSlot, const device half4* pool, int ox,
									   int oy, int oz ) {
	const uint32_t dbx = ( ox < 0 ) ? 0u : ( ( ox >= 8 ) ? 2u : 1u );
	const uint32_t dby = ( oy < 0 ) ? 0u : ( ( oy >= 8 ) ? 2u : 1u );
	const uint32_t dbz = ( oz < 0 ) ? 0u : ( ( oz >= 8 ) ? 2u : 1u );
	const uint32_t slot = sNbrSlot[dbz * 9u + dby * 3u + dbx];
	if ( slot == kVdbEmptyBrick )
		return half4( 0.0h );
	const uint32_t off =
		vdbPoolVoxelOffset( slot, uint32_t( ox & 7 ), uint32_t( oy & 7 ), uint32_t( oz & 7 ) );
	return pool[off];
}

inline void vdbLoadDualVoxelFast( const device uint32_t* brickTable, const threadgroup uint32_t* sNbrSlot,
								  const device half4* velPool, const device half4* chemPool, int3 baseVoxel,
								  int3 c, int3 dim, constant VdbSimParams& p, thread float4& outVel,
								  thread float4& outChem ) {
	if ( c.x < 0 || c.y < 0 || c.z < 0 || c.x >= dim.x || c.y >= dim.y || c.z >= dim.z ) {
		outVel = float4( 0.f );
		outChem = float4( 0.f );
		return;
	}
	const int3 rel = c - baseVoxel;
	uint32_t slot;
	if ( rel.x >= -8 && rel.x <= 15 && rel.y >= -8 && rel.y <= 15 && rel.z >= -8 && rel.z <= 15 ) {
		const uint32_t dbx = ( rel.x < 0 ) ? 0u : ( ( rel.x >= 8 ) ? 2u : 1u );
		const uint32_t dby = ( rel.y < 0 ) ? 0u : ( ( rel.y >= 8 ) ? 2u : 1u );
		const uint32_t dbz = ( rel.z < 0 ) ? 0u : ( ( rel.z >= 8 ) ? 2u : 1u );
		slot = sNbrSlot[dbz * 9u + dby * 3u + dbx];
	} else {
		slot = brickTable[vdbCoarseIndex( uint32_t( c.x ) >> kVdbBrickShift, uint32_t( c.y ) >> kVdbBrickShift,
										  uint32_t( c.z ) >> kVdbBrickShift, p.brickDimX, p.brickDimY )];
	}
	if ( slot == kVdbEmptyBrick ) {
		outVel = float4( 0.f );
		outChem = float4( 0.f );
		return;
	}
	const uint32_t off = vdbPoolVoxelOffset( slot, uint32_t( c.x ) & kVdbBrickMask,
											 uint32_t( c.y ) & kVdbBrickMask, uint32_t( c.z ) & kVdbBrickMask );
	outVel = float4( velPool[off] );
	outChem = float4( chemPool[off] );
}

inline void vdbSampleDualTrilinearTiled( const device uint32_t* brickTable, const threadgroup uint32_t* sNbrSlot,
										 const threadgroup half4* sVel, const threadgroup half4* sChem,
										 const device half4* velPool, const device half4* chemPool,
										 int3 baseVoxel, float3 vPos, constant VdbSimParams& p,
										 thread float4& outVel, thread float4& outChem ) {
	const int3 dim = int3( int( p.brickDimX * kVdbBrickDim ), int( p.brickDimY * kVdbBrickDim ),
						   int( p.brickDimZ * kVdbBrickDim ) );
	const float3 dimMax = float3( float( dim.x ) - 1.001f, float( dim.y ) - 1.001f, float( dim.z ) - 1.001f );
	const float3 clamped = clamp( vPos, float3( 0.f ), dimMax );
	const int3 b0 = int3( floor( clamped ) );
	const float3 f = clamped - float3( b0 );
	const int3 rel = b0 - baseVoxel;

	float4 vC[8];
	float4 qC[8];
	if ( rel.x >= -1 && rel.x <= 7 && rel.y >= -1 && rel.y <= 7 && rel.z >= -1 && rel.z <= 7 ) {
		const uint32_t sBase =
			uint32_t( rel.z + 1 ) * 100u + uint32_t( rel.y + 1 ) * 10u + uint32_t( rel.x + 1 );
		vC[0] = float4( sVel[sBase] );
		vC[1] = float4( sVel[sBase + 1u] );
		vC[2] = float4( sVel[sBase + 10u] );
		vC[3] = float4( sVel[sBase + 11u] );
		vC[4] = float4( sVel[sBase + 100u] );
		vC[5] = float4( sVel[sBase + 101u] );
		vC[6] = float4( sVel[sBase + 110u] );
		vC[7] = float4( sVel[sBase + 111u] );

		qC[0] = float4( sChem[sBase] );
		qC[1] = float4( sChem[sBase + 1u] );
		qC[2] = float4( sChem[sBase + 10u] );
		qC[3] = float4( sChem[sBase + 11u] );
		qC[4] = float4( sChem[sBase + 100u] );
		qC[5] = float4( sChem[sBase + 101u] );
		qC[6] = float4( sChem[sBase + 110u] );
		qC[7] = float4( sChem[sBase + 111u] );
	} else {
		for ( int i = 0; i < 8; ++i ) {
			const int3 c = b0 + int3( i & 1, ( i >> 1 ) & 1, ( i >> 2 ) & 1 );
			vdbLoadDualVoxelFast( brickTable, sNbrSlot, velPool, chemPool, baseVoxel, c, dim, p, vC[i], qC[i] );
		}
	}

	outVel = mix( mix( mix( vC[0], vC[1], f.x ), mix( vC[2], vC[3], f.x ), f.y ),
				  mix( mix( vC[4], vC[5], f.x ), mix( vC[6], vC[7], f.x ), f.y ), f.z );
	outChem = mix( mix( mix( qC[0], qC[1], f.x ), mix( qC[2], qC[3], f.x ), f.y ),
				   mix( mix( qC[4], qC[5], f.x ), mix( qC[6], qC[7], f.x ), f.y ), f.z );
}

inline void vdbSampleDualBoundsTiled( const device uint32_t* brickTable, const threadgroup uint32_t* sNbrSlot,
									  const threadgroup half4* sVel, const threadgroup half4* sChem,
									  const device half4* velPool, const device half4* chemPool, int3 baseVoxel,
									  float3 vPos, constant VdbSimParams& p, thread half4& outVelMin,
									  thread half4& outVelMax, thread half4& outChemMin,
									  thread half4& outChemMax ) {
	const int3 dim = int3( int( p.brickDimX * kVdbBrickDim ), int( p.brickDimY * kVdbBrickDim ),
						   int( p.brickDimZ * kVdbBrickDim ) );
	const float3 dimMax = float3( float( dim.x ) - 1.001f, float( dim.y ) - 1.001f, float( dim.z ) - 1.001f );
	const float3 clamped = clamp( vPos, float3( 0.f ), dimMax );
	const int3 b0 = int3( floor( clamped ) );
	const int3 rel = b0 - baseVoxel;

	half4 vC[8];
	half4 qC[8];
	if ( rel.x >= -1 && rel.x <= 7 && rel.y >= -1 && rel.y <= 7 && rel.z >= -1 && rel.z <= 7 ) {
		const uint32_t sBase =
			uint32_t( rel.z + 1 ) * 100u + uint32_t( rel.y + 1 ) * 10u + uint32_t( rel.x + 1 );
		vC[0] = sVel[sBase];
		vC[1] = sVel[sBase + 1u];
		vC[2] = sVel[sBase + 10u];
		vC[3] = sVel[sBase + 11u];
		vC[4] = sVel[sBase + 100u];
		vC[5] = sVel[sBase + 101u];
		vC[6] = sVel[sBase + 110u];
		vC[7] = sVel[sBase + 111u];

		qC[0] = sChem[sBase];
		qC[1] = sChem[sBase + 1u];
		qC[2] = sChem[sBase + 10u];
		qC[3] = sChem[sBase + 11u];
		qC[4] = sChem[sBase + 100u];
		qC[5] = sChem[sBase + 101u];
		qC[6] = sChem[sBase + 110u];
		qC[7] = sChem[sBase + 111u];
	} else {
		for ( int i = 0; i < 8; ++i ) {
			const int3 c = b0 + int3( i & 1, ( i >> 1 ) & 1, ( i >> 2 ) & 1 );
			float4 vf, qf;
			vdbLoadDualVoxelFast( brickTable, sNbrSlot, velPool, chemPool, baseVoxel, c, dim, p, vf, qf );
			vC[i] = half4( vf );
			qC[i] = half4( qf );
		}
	}

	outVelMin =
		min( min( min( vC[0], vC[1] ), min( vC[2], vC[3] ) ), min( min( vC[4], vC[5] ), min( vC[6], vC[7] ) ) );
	outVelMax =
		max( max( max( vC[0], vC[1] ), max( vC[2], vC[3] ) ), max( max( vC[4], vC[5] ), max( vC[6], vC[7] ) ) );
	outChemMin =
		min( min( min( qC[0], qC[1] ), min( qC[2], qC[3] ) ), min( min( qC[4], qC[5] ), min( qC[6], qC[7] ) ) );
	outChemMax =
		max( max( max( qC[0], qC[1] ), max( qC[2], qC[3] ) ), max( max( qC[4], qC[5] ), max( qC[6], qC[7] ) ) );
}

kernel void vdbAdvectDualForward( const device uint32_t* brickTable [[buffer( 0 )]],
								  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
								  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
								  const device half4* velSrc [[buffer( 3 )]],
								  const device half4* chemSrc [[buffer( 4 )]],
								  device half4* velDst [[buffer( 5 )]], device half4* chemDst [[buffer( 6 )]],
								  constant VdbSimParams& p [[buffer( 7 )]],
								  uint3 tgId [[threadgroup_position_in_grid]],
								  uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;

	threadgroup uint32_t sNbrSlot[27];
	threadgroup half4 sVel[1000];
	threadgroup half4 sChem[1000];

	vdbCacheNeighborBrickSlots( brickTable, info, p, flatTid, sNbrSlot );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t k = flatTid; k < 1000u; k += 256u ) {
		const uint32_t sz = k / 100u;
		const uint32_t rem = k - sz * 100u;
		const uint32_t sy = rem / 10u;
		const uint32_t sx = rem - sy * 10u;
		const int ox = int( sx ) - 1;
		const int oy = int( sy ) - 1;
		const int oz = int( sz ) - 1;
		sVel[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, velSrc, ox, oy, oz );
		sChem[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, chemSrc, ox, oy, oz );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		const float3 vPos = float3( float( baseVoxel.x + int( lTid.x ) ), float( baseVoxel.y + int( lTid.y ) ),
									float( baseVoxel.z + int( lz ) ) );
		const float3 vel = float4( sVel[sIdx] ).xyz;
		const float3 backPos = vPos - vel * ( p.dtS * p.invVoxelDxM );
		float4 vHat, qHat;
		vdbSampleDualTrilinearTiled( brickTable, sNbrSlot, sVel, sChem, velSrc, chemSrc, baseVoxel, backPos, p,
									 vHat, qHat );
		velDst[off] = half4( vHat );
		chemDst[off] = half4( qHat );
	}
}

kernel void vdbAdvectDualBfeccCorrect(
	const device uint32_t* brickTable [[buffer( 0 )]],
	const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
	const device VdbIndirectDispatch* indirect [[buffer( 2 )]], const device half4* velSrc [[buffer( 3 )]],
	const device half4* chemSrc [[buffer( 4 )]], const device half4* velHatField [[buffer( 5 )]],
	const device half4* chemHatField [[buffer( 6 )]], device half4* velDst [[buffer( 7 )]],
	device half4* chemDst [[buffer( 8 )]], constant VdbSimParams& p [[buffer( 9 )]],
	uint3 tgId [[threadgroup_position_in_grid]], uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;

	// Reuse ONE 16.1 KiB TG-SRAM tile across Phase 1 (velSrc/chemSrc bounds) & Phase 2 (velHat/chemHat reverse).
	threadgroup uint32_t sNbrSlot[27];
	threadgroup half4 sFieldA[1000];
	threadgroup half4 sFieldB[1000];

	vdbCacheNeighborBrickSlots( brickTable, info, p, flatTid, sNbrSlot );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Phase 1: Load 10x10x10 (velSrc, chemSrc) tile once into SRAM and extract departure min/max bounds
	// directly from on-chip SRAM (reusing velHatField/chemHatField for vHatS/qHatS with zero re-interpolation).
	for ( uint32_t k = flatTid; k < 1000u; k += 256u ) {
		const uint32_t sz = k / 100u;
		const uint32_t rem = k - sz * 100u;
		const uint32_t sy = rem / 10u;
		const uint32_t sx = rem - sy * 10u;
		const int ox = int( sx ) - 1;
		const int oy = int( sy ) - 1;
		const int oz = int( sz ) - 1;
		sFieldA[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, velSrc, ox, oy, oz );
		sFieldB[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, chemSrc, ox, oy, oz );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	half4 vNSlice[2];
	half4 qNSlice[2];
	half4 vMnSlice[2];
	half4 vMxSlice[2];
	half4 qMnSlice[2];
	half4 qMxSlice[2];
	float3 stepVoxSlice[2];
	const float dtInvDx = p.dtS * p.invVoxelDxM;

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		const float3 vPos = float3( float( baseVoxel.x + int( lTid.x ) ), float( baseVoxel.y + int( lTid.y ) ),
									float( baseVoxel.z + int( lz ) ) );
		const half4 vNH = sFieldA[sIdx];
		const half4 qNH = sFieldB[sIdx];
		vNSlice[slice] = vNH;
		qNSlice[slice] = qNH;
		const float3 stepVox = float4( vNH ).xyz * dtInvDx;
		stepVoxSlice[slice] = stepVox;
		vdbSampleDualBoundsTiled( brickTable, sNbrSlot, sFieldA, sFieldB, velSrc, chemSrc, baseVoxel,
								  vPos - stepVox, p, vMnSlice[slice], vMxSlice[slice], qMnSlice[slice],
								  qMxSlice[slice] );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Phase 2: Load 10x10x10 (velHatField, chemHatField) tile into the same SRAM for reverse trace (vPos + stepVox).
	for ( uint32_t k = flatTid; k < 1000u; k += 256u ) {
		const uint32_t sz = k / 100u;
		const uint32_t rem = k - sz * 100u;
		const uint32_t sy = rem / 10u;
		const uint32_t sx = rem - sy * 10u;
		const int ox = int( sx ) - 1;
		const int oy = int( sy ) - 1;
		const int oz = int( sz ) - 1;
		sFieldA[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, velHatField, ox, oy, oz );
		sFieldB[k] = vdbLoadHalf4FromNbrSlots( sNbrSlot, chemHatField, ox, oy, oz );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		const float3 vPos = float3( float( baseVoxel.x + int( lTid.x ) ), float( baseVoxel.y + int( lTid.y ) ),
									float( baseVoxel.z + int( lz ) ) );

		float4 vTilde, qTilde;
		vdbSampleDualTrilinearTiled( brickTable, sNbrSlot, sFieldA, sFieldB, velHatField, chemHatField,
									 baseVoxel, vPos + stepVoxSlice[slice], p, vTilde, qTilde );

		const float4 vHat = float4( sFieldA[sIdx] );
		const float4 qHat = float4( sFieldB[sIdx] );
		const float4 vCorr =
			clamp( vHat + 0.5f * ( float4( vNSlice[slice] ) - vTilde ), float4( vMnSlice[slice] ),
				   float4( vMxSlice[slice] ) );
		const float4 qCorr =
			clamp( qHat + 0.5f * ( float4( qNSlice[slice] ) - qTilde ), float4( qMnSlice[slice] ),
				   float4( qMxSlice[slice] ) );
		velDst[off] = half4( mix( vHat, vCorr, p.bfeccClampStrength ) );
		chemDst[off] = half4( mix( qHat, qCorr, p.bfeccClampStrength ) );
	}
}

// ===========================================================================
// Pass 4: Coupled Arrhenius Reactive Combustion + Water-to-Steam Quenching
//         + Thermal/Steam Buoyancy + Radiative Cooling + 3D Vorticity Confinement
// Collaboratively loads 10x10x10 velocity tile + 27 neighbor slots once per
// brick (9.9 KiB SRAM < 32 KiB), cutting 42 sparse brick lookups/voxel down to
// 0.05 brickTable lookups/voxel and ~1.68 extra velocity reads/voxel!
// ===========================================================================
kernel void vdbCombustionBuoyancyVorticity(
	const device uint32_t* brickTable [[buffer( 0 )]],
	const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
	const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
	const device VdbEmitterGpu* emitters [[buffer( 3 )]], const device half4* velDivB [[buffer( 4 )]],
	const device half4* chemB [[buffer( 5 )]], device half4* velDivA [[buffer( 6 )]],
	device half4* chemA [[buffer( 7 )]], device float2* scratch [[buffer( 8 )]],
	constant VdbSimParams& p [[buffer( 9 )]], uint3 tgId [[threadgroup_position_in_grid]],
	uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	const bool doVort = ( p.enableVorticity > 0u && p.vorticityEps > 1.e-6f );

	// 9.9 KiB TG-SRAM tile: 27 neighbor slots + 10^3 scalar half velocity + 10^3 vorticity magnitude.
	threadgroup uint32_t sNbrSlot[27];
	threadgroup half sVx[1000];
	threadgroup half sVy[1000];
	threadgroup half sVz[1000];
	threadgroup float sVortMag[1000];

	float3 omegaSlice[2];
	omegaSlice[0] = float3( 0.f );
	omegaSlice[1] = float3( 0.f );

	if ( doVort ) {
		const float inv2dx = 0.5f * p.invVoxelDxM;
		vdbCacheNeighborBrickSlots( brickTable, info, p, flatTid, sNbrSlot );
		threadgroup_barrier( mem_flags::mem_threadgroup );

		// 1. Collaboratively load 8x8x8 interior + 1-voxel halo (10x10x10 = 1000 velocities) once.
		for ( uint32_t k = flatTid; k < 1000u; k += 256u ) {
			const uint32_t sz = k / 100u;
			const uint32_t rem = k - sz * 100u;
			const uint32_t sy = rem / 10u;
			const uint32_t sx = rem - sy * 10u;
			const half3 v =
				vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, int( sx ) - 1, int( sy ) - 1, int( sz ) - 1 ).xyz;
			sVx[k] = v.x;
			sVy[k] = v.y;
			sVz[k] = v.z;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		// 2. Compute interior 8x8x8 curl & |omega| purely from on-chip SRAM.
		for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
			const uint32_t lz = lTid.z + slice * 4u;
			const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
			const float dwdy = ( float( sVz[sIdx + 10u] ) - float( sVz[sIdx - 10u] ) ) * inv2dx;
			const float dvdz = ( float( sVy[sIdx + 100u] ) - float( sVy[sIdx - 100u] ) ) * inv2dx;
			const float dudz = ( float( sVx[sIdx + 100u] ) - float( sVx[sIdx - 100u] ) ) * inv2dx;
			const float dwdx = ( float( sVz[sIdx + 1u] ) - float( sVz[sIdx - 1u] ) ) * inv2dx;
			const float dvdx = ( float( sVy[sIdx + 1u] ) - float( sVy[sIdx - 1u] ) ) * inv2dx;
			const float dudy = ( float( sVx[sIdx + 10u] ) - float( sVx[sIdx - 10u] ) ) * inv2dx;
			const float3 om = float3( dwdy - dvdz, dudz - dwdx, dvdx - dudy );
			omegaSlice[slice] = om;
			sVortMag[sIdx] = length( om );
		}

		// 3. Collaboratively compute |omega| on the 6 halo faces (384 voxels): 5/6 curl neighbors hit
		//    on-chip SRAM and the 1 outward ±2 neighbor reads directly via cached sNbrSlot (0 brickTable loads).
		for ( uint32_t k = flatTid; k < 384u; k += 256u ) {
			const uint32_t face = k >> 6u;
			const uint32_t u = k & 7u;
			const uint32_t v = ( k >> 3u ) & 7u;
			uint32_t sIdx = 0u;
			float3 vxP, vxM, vyP, vyM, vzP, vzM;
			if ( face == 0u ) {
				sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 0u;
				vxP = float3( float( sVx[sIdx + 1u] ), float( sVy[sIdx + 1u] ), float( sVz[sIdx + 1u] ) );
				vxM = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, -2, int( u ), int( v ) ).xyz );
				vyP = float3( float( sVx[sIdx + 10u] ), float( sVy[sIdx + 10u] ), float( sVz[sIdx + 10u] ) );
				vyM = float3( float( sVx[sIdx - 10u] ), float( sVy[sIdx - 10u] ), float( sVz[sIdx - 10u] ) );
				vzP = float3( float( sVx[sIdx + 100u] ), float( sVy[sIdx + 100u] ), float( sVz[sIdx + 100u] ) );
				vzM = float3( float( sVx[sIdx - 100u] ), float( sVy[sIdx - 100u] ), float( sVz[sIdx - 100u] ) );
			} else if ( face == 1u ) {
				sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 9u;
				vxP = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, 9, int( u ), int( v ) ).xyz );
				vxM = float3( float( sVx[sIdx - 1u] ), float( sVy[sIdx - 1u] ), float( sVz[sIdx - 1u] ) );
				vyP = float3( float( sVx[sIdx + 10u] ), float( sVy[sIdx + 10u] ), float( sVz[sIdx + 10u] ) );
				vyM = float3( float( sVx[sIdx - 10u] ), float( sVy[sIdx - 10u] ), float( sVz[sIdx - 10u] ) );
				vzP = float3( float( sVx[sIdx + 100u] ), float( sVy[sIdx + 100u] ), float( sVz[sIdx + 100u] ) );
				vzM = float3( float( sVx[sIdx - 100u] ), float( sVy[sIdx - 100u] ), float( sVz[sIdx - 100u] ) );
			} else if ( face == 2u ) {
				sIdx = ( v + 1u ) * 100u + 0u * 10u + ( u + 1u );
				vxP = float3( float( sVx[sIdx + 1u] ), float( sVy[sIdx + 1u] ), float( sVz[sIdx + 1u] ) );
				vxM = float3( float( sVx[sIdx - 1u] ), float( sVy[sIdx - 1u] ), float( sVz[sIdx - 1u] ) );
				vyP = float3( float( sVx[sIdx + 10u] ), float( sVy[sIdx + 10u] ), float( sVz[sIdx + 10u] ) );
				vyM = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, int( u ), -2, int( v ) ).xyz );
				vzP = float3( float( sVx[sIdx + 100u] ), float( sVy[sIdx + 100u] ), float( sVz[sIdx + 100u] ) );
				vzM = float3( float( sVx[sIdx - 100u] ), float( sVy[sIdx - 100u] ), float( sVz[sIdx - 100u] ) );
			} else if ( face == 3u ) {
				sIdx = ( v + 1u ) * 100u + 9u * 10u + ( u + 1u );
				vxP = float3( float( sVx[sIdx + 1u] ), float( sVy[sIdx + 1u] ), float( sVz[sIdx + 1u] ) );
				vxM = float3( float( sVx[sIdx - 1u] ), float( sVy[sIdx - 1u] ), float( sVz[sIdx - 1u] ) );
				vyP = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, int( u ), 9, int( v ) ).xyz );
				vyM = float3( float( sVx[sIdx - 10u] ), float( sVy[sIdx - 10u] ), float( sVz[sIdx - 10u] ) );
				vzP = float3( float( sVx[sIdx + 100u] ), float( sVy[sIdx + 100u] ), float( sVz[sIdx + 100u] ) );
				vzM = float3( float( sVx[sIdx - 100u] ), float( sVy[sIdx - 100u] ), float( sVz[sIdx - 100u] ) );
			} else if ( face == 4u ) {
				sIdx = 0u * 100u + ( v + 1u ) * 10u + ( u + 1u );
				vxP = float3( float( sVx[sIdx + 1u] ), float( sVy[sIdx + 1u] ), float( sVz[sIdx + 1u] ) );
				vxM = float3( float( sVx[sIdx - 1u] ), float( sVy[sIdx - 1u] ), float( sVz[sIdx - 1u] ) );
				vyP = float3( float( sVx[sIdx + 10u] ), float( sVy[sIdx + 10u] ), float( sVz[sIdx + 10u] ) );
				vyM = float3( float( sVx[sIdx - 10u] ), float( sVy[sIdx - 10u] ), float( sVz[sIdx - 10u] ) );
				vzP = float3( float( sVx[sIdx + 100u] ), float( sVy[sIdx + 100u] ), float( sVz[sIdx + 100u] ) );
				vzM = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, int( u ), int( v ), -2 ).xyz );
			} else {
				sIdx = 9u * 100u + ( v + 1u ) * 10u + ( u + 1u );
				vxP = float3( float( sVx[sIdx + 1u] ), float( sVy[sIdx + 1u] ), float( sVz[sIdx + 1u] ) );
				vxM = float3( float( sVx[sIdx - 1u] ), float( sVy[sIdx - 1u] ), float( sVz[sIdx - 1u] ) );
				vyP = float3( float( sVx[sIdx + 10u] ), float( sVy[sIdx + 10u] ), float( sVz[sIdx + 10u] ) );
				vyM = float3( float( sVx[sIdx - 10u] ), float( sVy[sIdx - 10u] ), float( sVz[sIdx - 10u] ) );
				vzP = float3( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivB, int( u ), int( v ), 9 ).xyz );
				vzM = float3( float( sVx[sIdx - 100u] ), float( sVy[sIdx - 100u] ), float( sVz[sIdx - 100u] ) );
			}
			const float3 om = float3( ( vyP.z - vyM.z ) - ( vzP.y - vzM.y ),
									  ( vzP.x - vzM.x ) - ( vxP.z - vxM.z ),
									  ( vxP.y - vxM.y ) - ( vyP.x - vyM.x ) ) *
							  inv2dx;
			sVortMag[sIdx] = length( om );
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const uint32_t sIdx = ( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u );
		const int3 vCoord = baseVoxel + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		const float3 worldPos = float3( p.originX + ( float( vCoord.x ) + 0.5f ) * p.voxelDxM,
										p.originY + ( float( vCoord.y ) + 0.5f ) * p.voxelDxM,
										p.originZ + ( float( vCoord.z ) + 0.5f ) * p.voxelDxM );

		float4 velDiv = doVort ? float4( float( sVx[sIdx] ), float( sVy[sIdx] ), float( sVz[sIdx] ), 0.f )
							   : float4( velDivB[off] );
		float4 chem = float4( chemB[off] ); // x=fuel, y=tempExcessK, z=soot, w=steam
		chem = max( chem, float4( 0.f ) );

		float fuel = chem.x;
		float tempEx = chem.y;
		float soot = chem.z;
		float steam = chem.w;
		float expansionDiv = 0.f;
		const float dt = p.dtS;

		if ( p.enableCombustion > 0u ) {
			// 1. Arrhenius Reactive Combustion: Fuel + O2 + (T > T_ignite) -> Heat + Soot + Expansion.
			const float absTempK = p.ambientTempK + tempEx;
			const float o2Frac =
				clamp( 1.f - p.sootO2Depletion * soot - p.steamO2Depletion * steam, 0.05f, 1.f );
			const float ignLo = p.ignitionTempK - p.ignitionSoftBandK;
			const float ignHi = p.ignitionTempK + p.ignitionSoftBandK;
			const float ignGate = smoothstep( ignLo, ignHi, absTempK );

			if ( fuel > 1.e-5f && ignGate > 1.e-5f ) {
				const float kArrh =
					p.arrheniusPreExpPerS * exp( -p.arrheniusActivationK / max( 250.f, absTempK ) ) * ignGate;
				const float dFuel = min( fuel, fuel * o2Frac * kArrh * dt );
				fuel -= dFuel;
				tempEx = min( p.maxTempExcessK, tempEx + p.combustionHeatReleaseK * dFuel );
				soot = min( 10.f, soot + p.sootYieldPerFuel * dFuel );
				expansionDiv += p.combustionExpansionScale * ( dFuel / max( 1.e-5f, dt ) );
			}

			// 2. Liquid Water-to-Steam Phase Change & Fire Quenching.
			float waterIn = 0.f;
			float3 waterVelPush = float3( 0.f );
			for ( uint32_t eIdx = 0u; eIdx < p.emitterCount; ++eIdx ) {
				const VdbEmitterGpu em = emitters[eIdx];
				if ( em.typeAndFlags.y == 0u || em.typeAndFlags.x != VdbEmitterWaterQuench )
					continue;
				const float r = max( 1.e-4f, em.posAndRadiusM.w );
				const float dist = length( worldPos - em.posAndRadiusM.xyz );
				if ( dist >= r )
					continue;
				const float f = 1.f - ( dist / r );
				const float sw = f * f * ( 3.f - 2.f * f );
				waterIn += em.velAndWaterRate.w * sw * dt;
				waterVelPush += em.velAndWaterRate.xyz * sw * min( 1.f, dt * 4.f );
			}

			if ( waterIn > 1.e-6f ) {
				const float curAbsTempK = p.ambientTempK + tempEx;
				const float excessAboveBoil = max( 0.f, curAbsTempK - kVdbBoilTempK );
				// Max water flash-vaporized by available sensible heat above 373.15 K.
				const float maxVap = excessAboveBoil / max( 1.f, p.quenchLatentCoolingK );
				const float waterVap = min( waterIn, maxVap );
				const float waterRem = max( 0.f, waterIn - waterVap );

				// Endothermic latent cooling + sensible quench cooling.
				tempEx =
					max( 0.f, tempEx - waterVap * p.quenchLatentCoolingK - waterRem * p.quenchDirectCoolingK );
				// Wetting suppresses combustible fuel vapor.
				fuel *= exp( -p.quenchFuelSuppression * waterIn );
				// Vaporized liquid flashes into expanding high-buoyancy steam plume!
				steam = min( 10.f, steam + p.steamYieldPerWater * waterVap );
				expansionDiv += p.steamExpansionScale * ( waterVap / max( 1.e-5f, dt ) );
				velDiv.xyz += waterVelPush;
			}

			// 3. Stefan-Boltzmann radiative cooling (normalized to reference flame temp 1000 K).
			const float tNow = p.ambientTempK + tempEx;
			const float tNorm = tNow * 0.001f;
			const float tAmbNorm = p.ambientTempK * 0.001f;
			const float t4Diff = max( 0.f, ( tNorm * tNorm ) * ( tNorm * tNorm ) -
											   ( tAmbNorm * tAmbNorm ) * ( tAmbNorm * tAmbNorm ) );
			tempEx = max( 0.f, tempEx - p.radiativeCoolingRatePerS * 1000.f * t4Diff * dt );

			// 4. Thermal + Steam upward buoyancy and heavy soot settling (Z-up).
			const float accelZ =
				p.thermalBuoyancyMps2PerK * tempEx + p.steamBuoyancyMps2 * steam - p.sootGravityMps2 * soot;
			velDiv.z += accelZ * dt;
		}

		// 5. 3D Vorticity Confinement (Fedkiw et al. 2001) purely from cached TG-SRAM sVortMag!
		float vortMag = 0.f;
		if ( doVort ) {
			const float3 omega = omegaSlice[slice];
			vortMag = sVortMag[sIdx];
			if ( vortMag > 1.e-4f ) {
				const float inv2dx = 0.5f * p.invVoxelDxM;
				const float3 eta = float3( sVortMag[sIdx + 1u] - sVortMag[sIdx - 1u],
										   sVortMag[sIdx + 10u] - sVortMag[sIdx - 10u],
										   sVortMag[sIdx + 100u] - sVortMag[sIdx - 100u] ) *
								   inv2dx;
				const float etaLen = length( eta );
				if ( etaLen > 1.e-5f ) {
					const float3 N = eta / etaLen;
					velDiv.xyz += cross( N, omega ) * ( p.vorticityEps * p.voxelDxM * dt );
				}
			}
		}

		// Gentle physical damping & solid floor boundary (z == 0).
		velDiv.xyz *= p.velocityDamping;
		if ( vCoord.z == 0 && velDiv.z < 0.f )
			velDiv.z = 0.f;

		fuel *= p.scalarDamping;
		soot *= p.scalarDamping;
		steam *= p.scalarDamping;

		velDivA[off] = half4( velDiv.x, velDiv.y, velDiv.z, vortMag );
		chemA[off] = half4( fuel, tempEx, soot, steam );
		scratch[off] = float2( 0.f, expansionDiv );
	}
}

// ===========================================================================
// Pass 5: Sparse Divergence Computation (Active Bricks Only, Cached Neighbor Slots)
// ===========================================================================
kernel void vdbComputeDivergence( const device uint32_t* brickTable [[buffer( 0 )]],
								  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
								  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
								  const device half4* velDivA [[buffer( 3 )]],
								  device float2* scratch [[buffer( 4 )]],
								  constant VdbSimParams& p [[buffer( 5 )]],
								  uint3 tgId [[threadgroup_position_in_grid]],
								  uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	const float inv2dx = 0.5f * p.invVoxelDxM;

	threadgroup uint32_t sNbrSlot[27];
	vdbCacheNeighborBrickSlots( brickTable, info, p, flatTid, sNbrSlot );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const int lx = int( lTid.x );
		const int ly = int( lTid.y );
		const int lzi = int( lz );
		const int cz = baseVoxel.z + lzi;

		const float vxP = float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx + 1, ly, lzi ).x );
		const float vxM = float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx - 1, ly, lzi ).x );
		const float vyP = float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx, ly + 1, lzi ).y );
		const float vyM = float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx, ly - 1, lzi ).y );
		const float vzP = float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx, ly, lzi + 1 ).z );
		const float vzM =
			( cz == 0 ) ? 0.f : float( vdbLoadHalf4FromNbrSlots( sNbrSlot, velDivA, lx, ly, lzi - 1 ).z );

		const float div = ( ( vxP - vxM ) + ( vyP - vyM ) + ( vzP - vzM ) ) * inv2dx;
		const float expansionDiv = scratch[off].y;
		// Store rhs = (div - expansionDiv) * dx^2 in scratch.y, zero pressure in scratch.x.
		scratch[off] = float2( 0.f, ( div - expansionDiv ) * ( p.voxelDxM * p.voxelDxM ) );
	}
}

// ===========================================================================
// Pass 6: Threadgroup-SRAM Tiled Multi-Sweep Red-Black SOR Pressure Projection!
// Loads 8^3 interior + 6x 8^2 boundary faces ONCE into 6 KiB threadgroup SRAM,
// executes 4 full Red+Black SOR sweeps (8 half-sweeps) with zero global memory
// trips and 100% SIMD lane utilization -> 8x fewer global GPU barriers!
// ===========================================================================
kernel void vdbRedBlackPressureTiled( const device uint32_t* brickTable [[buffer( 0 )]],
									  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
									  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
									  const device float2* scratchIn [[buffer( 3 )]],
									  constant VdbSimParams& p [[buffer( 4 )]],
									  device float2* scratchOut [[buffer( 5 )]],
									  uint3 tgId [[threadgroup_position_in_grid]],
									  uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );

	threadgroup float sP[1000];
	threadgroup float sRhs[512];

	// 1. Load 8x8x8 interior pressure & rhs (2 voxels/thread).
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float2 pr = scratchIn[off];
		sP[( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u )] = pr.x;
		sRhs[( lz << 6u ) | ( lTid.y << 3u ) | lTid.x] = pr.y;
	}

	// 2. Load 6x (8x8) neighbor halo faces (384 entries across 256 threads).
	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	for ( uint32_t k = flatTid; k < 384u; k += 256u ) {
		const uint32_t face = k >> 6u;
		const uint32_t u = k & 7u;
		const uint32_t v = ( k >> 3u ) & 7u;
		int3 vc = baseVoxel;
		uint32_t sIdx = 0u;
		if ( face == 0u ) {
			vc += int3( -1, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 0u;
		} else if ( face == 1u ) {
			vc += int3( 8, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 9u;
		} else if ( face == 2u ) {
			vc += int3( int( u ), -1, int( v ) );
			sIdx = ( v + 1u ) * 100u + 0u * 10u + ( u + 1u );
		} else if ( face == 3u ) {
			vc += int3( int( u ), 8, int( v ) );
			sIdx = ( v + 1u ) * 100u + 9u * 10u + ( u + 1u );
		} else if ( face == 4u ) {
			vc += int3( int( u ), int( v ), -1 );
			sIdx = 0u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		} else {
			vc += int3( int( u ), int( v ), 8 );
			sIdx = 9u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		}
		sP[sIdx] = vdbLoadPressure( brickTable, scratchIn, vc, p );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// 3. Execute 4 full Red+Black SOR sweeps inside ultra-fast 6 KiB SRAM!
	const uint32_t innerSweeps = max( 1u, p.parity );
	const uint32_t lx = lTid.x;
	const uint32_t ly = lTid.y;
	for ( uint32_t sw = 0u; sw < innerSweeps; ++sw ) {
		for ( uint32_t col = 0u; col < 2u; ++col ) {
			const uint32_t lz = ( lTid.z << 1u ) | ( ( lx + ly + col ) & 1u );
			const uint32_t sIdx = ( lz + 1u ) * 100u + ( ly + 1u ) * 10u + ( lx + 1u );
			const float pSelf = sP[sIdx];
			const bool isFloor = ( baseVoxel.z == 0 && lz == 0u );
			const float sumN = sP[sIdx + 1u] + sP[sIdx - 1u] + sP[sIdx + 10u] + sP[sIdx - 10u] +
							   sP[sIdx + 100u] + ( isFloor ? 0.f : sP[sIdx - 100u] );
			const float denom = isFloor ? 5.f : 6.f;
			const float pGs = ( sumN - sRhs[( lz << 6u ) | ( ly << 3u ) | lx] ) / denom;
			sP[sIdx] = mix( pSelf, pGs, p.sorOmega );
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// 4. Write converged 8x8x8 brick pressure and preserved rhs to ping-pong output scratch.
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float pOutVal = sP[( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u )];
		const float rhsVal = sRhs[( lz << 6u ) | ( lTid.y << 3u ) | lTid.x];
		scratchOut[off] = float2( pOutVal, rhsVal );
	}
}

// ===========================================================================
// Pass 7: Fused Velocity Projection + Dynamic Open-World Active Halo Expansion!
// Eliminates an entire full-pool read & GPU barrier per frame!
// ===========================================================================
inline float vdbLoadPressureAtomic( device atomic_uint* brickTableAtomic, const device float2* scratch,
									int3 vCoord, constant VdbSimParams& p ) {
	const int3 dim = int3( int( p.brickDimX * kVdbBrickDim ), int( p.brickDimY * kVdbBrickDim ),
						   int( p.brickDimZ * kVdbBrickDim ) );
	if ( vCoord.x < 0 || vCoord.y < 0 || vCoord.z < 0 || vCoord.x >= dim.x || vCoord.y >= dim.y ||
		 vCoord.z >= dim.z ) {
		return 0.f;
	}
	const uint32_t bx = uint32_t( vCoord.x ) >> kVdbBrickShift;
	const uint32_t by = uint32_t( vCoord.y ) >> kVdbBrickShift;
	const uint32_t bz = uint32_t( vCoord.z ) >> kVdbBrickShift;
	const uint32_t slot = atomic_load_explicit(
		&brickTableAtomic[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )], memory_order_relaxed );
	if ( slot >= p.maxActiveBricks )
		return 0.f;
	const uint32_t off =
		vdbPoolVoxelOffset( slot, uint32_t( vCoord.x ) & kVdbBrickMask, uint32_t( vCoord.y ) & kVdbBrickMask,
							uint32_t( vCoord.z ) & kVdbBrickMask );
	return scratch[off].x;
}

kernel void vdbProjectAndExpandHalo(
	device atomic_uint* brickTableAtomic [[buffer( 0 )]],
	device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]], device atomic_uint* indirectAtomic [[buffer( 2 )]],
	const device float2* scratch [[buffer( 3 )]], device half4* velDivA [[buffer( 4 )]],
	const device half4* chemA [[buffer( 5 )]], constant VdbSimParams& p [[buffer( 6 )]],
	uint3 tgId [[threadgroup_position_in_grid]], uint3 lTid [[thread_position_in_threadgroup]] ) {
	const uint32_t currentCount =
		min( atomic_load_explicit( &indirectAtomic[3], memory_order_relaxed ), p.maxActiveBricks );
	if ( tgId.x >= currentCount )
		return;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const float inv2dx = 0.5f * p.invVoxelDxM;

	threadgroup atomic_uint faceMask;
	if ( lTid.x == 0u && lTid.y == 0u && lTid.z == 0u )
		atomic_store_explicit( &faceMask, 0u, memory_order_relaxed );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint32_t localMask = 0u;
	const float eps = p.haloActivationEps;
	const float hotThreshK = max( 50.f, ( p.ignitionTempK - p.ambientTempK ) * 0.5f );
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const int32_t cX = baseVoxel.x + int32_t( lTid.x );
		const int32_t cY = baseVoxel.y + int32_t( lTid.y );
		const int32_t cZ = baseVoxel.z + int32_t( lz );
		const int3 c = int3( cX, cY, cZ );

		float4 velDiv = float4( velDivA[off] );
		if ( p.pressureIters > 0u ) {
			const float pSelf = scratch[off].x;
			const float pXp = vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( 1, 0, 0 ), p );
			const float pXm = vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( -1, 0, 0 ), p );
			const float pYp = vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( 0, 1, 0 ), p );
			const float pYm = vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( 0, -1, 0 ), p );
			const float pZp = vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( 0, 0, 1 ), p );
			const float pZm = ( c.z == 0 )
								  ? pSelf
								  : vdbLoadPressureAtomic( brickTableAtomic, scratch, c + int3( 0, 0, -1 ), p );

			velDiv.x -= ( pXp - pXm ) * inv2dx;
			velDiv.y -= ( pYp - pYm ) * inv2dx;
			velDiv.z -= ( pZp - pZm ) * inv2dx;
			if ( c.z == 0 && velDiv.z < 0.f )
				velDiv.z = 0.f;
			velDivA[off] = half4( velDiv );
		}

		const float4 ch = float4( chemA[off] );
		const float energy = ch.x + ch.y * 0.005f + ch.z + ch.w + length( velDiv.xyz ) * 0.05f;
		if ( energy > eps ) {
			localMask |= ( 1u << 6u ); // Brick has active non-idle energy
			if ( lTid.x == 0u )
				localMask |= ( 1u << 0u );
			if ( lTid.x == 7u )
				localMask |= ( 1u << 1u );
			if ( lTid.y == 0u )
				localMask |= ( 1u << 2u );
			if ( lTid.y == 7u )
				localMask |= ( 1u << 3u );
			if ( lz == 0u )
				localMask |= ( 1u << 4u );
			if ( lz == 7u )
				localMask |= ( 1u << 5u );
		}
		if ( ch.y >= hotThreshK )
			localMask |= ( 1u << 7u ); // Brick contains hot flame / burning gas
	}

	if ( localMask != 0u )
		atomic_fetch_or_explicit( &faceMask, localMask, memory_order_relaxed );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lTid.x == 0u && lTid.y == 0u && lTid.z == 0u ) {
		const uint32_t m = atomic_load_explicit( &faceMask, memory_order_relaxed );
		const bool hasEnergy = ( m & ( 1u << 6u ) ) != 0u;
		const bool isHot = ( m & ( 1u << 7u ) ) != 0u;
		const bool wasHot = ( info.flags & uint16_t( VdbBrickHasHotFlame ) ) != 0u;
		uint16_t newFlags = uint16_t( ( info.flags & ~uint16_t( VdbBrickHasHotFlame ) ) | VdbBrickActive );
		if ( isHot )
			newFlags |= uint16_t( VdbBrickHasHotFlame );
		activeBricks[tgId.x].flags = newFlags;
		activeBricks[tgId.x].idleFrames = hasEnergy ? 0u : ( info.idleFrames + 1u );
		if ( isHot && !wasHot )
			atomic_fetch_add_explicit( &indirectAtomic[6], 1u, memory_order_relaxed );
		else if ( !isHot && wasHot )
			atomic_fetch_sub_explicit( &indirectAtomic[6], 1u, memory_order_relaxed );

		const int bx = int( info.bx );
		const int by = int( info.by );
		const int bz = int( info.bz );
		if ( ( m & ( 1u << 0u ) ) != 0u && bx > 0 )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx - 1 ),
								 uint32_t( by ), uint32_t( bz ), VdbBrickHaloAllocated, p );
		if ( ( m & ( 1u << 1u ) ) != 0u )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx + 1 ),
								 uint32_t( by ), uint32_t( bz ), VdbBrickHaloAllocated, p );
		if ( ( m & ( 1u << 2u ) ) != 0u && by > 0 )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx ),
								 uint32_t( by - 1 ), uint32_t( bz ), VdbBrickHaloAllocated, p );
		if ( ( m & ( 1u << 3u ) ) != 0u )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx ),
								 uint32_t( by + 1 ), uint32_t( bz ), VdbBrickHaloAllocated, p );
		if ( ( m & ( 1u << 4u ) ) != 0u && bz > 0 )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx ), uint32_t( by ),
								 uint32_t( bz - 1 ), VdbBrickHaloAllocated, p );
		if ( ( m & ( 1u << 5u ) ) != 0u )
			vdbTryAllocateBrick( brickTableAtomic, activeBricks, indirectAtomic, uint32_t( bx ), uint32_t( by ),
								 uint32_t( bz + 1 ), VdbBrickHaloAllocated, p );
	}
}

// ===========================================================================
// Pass 8: GPU Idle-Brick Eviction, Slot Compaction & Exact Hot-Brick Accounting
// Dispatch with 1 threadgroup of up to 256 threads. Preserves the contiguous
// brickSlot == arrayIndex invariant, clears reclaimed pool slots to zero so
// future allocations start clean, and updates activeBrickCount,
// threadgroupsPerGridX, activeHotBrickCount, and evictedBrickCount.
// ===========================================================================
kernel void
vdbEvictIdleBricks( device uint32_t* brickTable [[buffer( 0 )]],
					device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
					device VdbIndirectDispatch* indirect [[buffer( 2 )]], device half4* velDivA [[buffer( 3 )]],
					device half4* chemA [[buffer( 4 )]], device half4* velDivB [[buffer( 5 )]],
					device half4* chemB [[buffer( 6 )]], device float2* scratchA [[buffer( 7 )]],
					device half4* scratchB [[buffer( 8 )]], constant VdbSimParams& p [[buffer( 9 )]],
					constant VdbEvictParams& evict [[buffer( 10 )]],
					uint lid [[thread_position_in_threadgroup]], uint tpg [[threads_per_threadgroup]],
					uint sgId [[simdgroup_index_in_threadgroup]], uint laneId [[thread_index_in_simdgroup]] ) {
	threadgroup int tgCurCount;
	threadgroup uint32_t tgSrcSlot;
	threadgroup uint32_t tgDstSlot;
	threadgroup uint32_t tgAction; // 0 = done, 1 = zero dstSlot, 2 = move srcSlot -> dstSlot & zero srcSlot
	threadgroup uint32_t tgEvicted;
	threadgroup uint32_t sgHotTotals[8];

	if ( lid == 0u ) {
		tgCurCount = int( min( indirect->activeBrickCount, p.maxActiveBricks ) );
		tgEvicted = 0u;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	int scanIdx = 0; // Owned exclusively by lid == 0u
	const uint32_t maxIdle = evict.maxIdleFrames;
	while ( true ) {
		if ( lid == 0u ) {
			tgAction = 0u;
			if ( maxIdle > 0u ) {
				while ( scanIdx < tgCurCount && activeBricks[scanIdx].idleFrames < maxIdle )
					++scanIdx;
				if ( scanIdx < tgCurCount ) {
					const int last = tgCurCount - 1;
					const VdbActiveBrickInfo tail = activeBricks[last];
					if ( scanIdx < last && tail.idleFrames >= maxIdle ) {
						// Evict trailing idle brick directly with zero relocation copy.
						brickTable[vdbCoarseIndex( tail.bx, tail.by, tail.bz, p.brickDimX, p.brickDimY )] =
							kVdbEmptyBrick;
						tgDstSlot = tail.brickSlot;
						tgCurCount = last;
						tgEvicted += 1u;
						tgAction = 1u;
					} else if ( scanIdx == last ) {
						brickTable[vdbCoarseIndex( tail.bx, tail.by, tail.bz, p.brickDimX, p.brickDimY )] =
							kVdbEmptyBrick;
						tgDstSlot = tail.brickSlot;
						tgCurCount = last;
						tgEvicted += 1u;
						tgAction = 1u;
					} else {
						// Evict idle slot `scanIdx` and swap live `tail` into its slot.
						const VdbActiveBrickInfo ev = activeBricks[scanIdx];
						brickTable[vdbCoarseIndex( ev.bx, ev.by, ev.bz, p.brickDimX, p.brickDimY )] =
							kVdbEmptyBrick;
						VdbActiveBrickInfo moved = tail;
						moved.brickSlot = ev.brickSlot;
						activeBricks[scanIdx] = moved;
						brickTable[vdbCoarseIndex( moved.bx, moved.by, moved.bz, p.brickDimX, p.brickDimY )] =
							moved.brickSlot;
						tgSrcSlot = tail.brickSlot;
						tgDstSlot = ev.brickSlot;
						tgCurCount = last;
						tgEvicted += 1u;
						tgAction = 2u;
						++scanIdx;
					}
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		const uint32_t act = tgAction;
		if ( act == 0u )
			break;

		const half4 zH = half4( 0.0h );
		const float2 zF = float2( 0.f );
		if ( act == 1u ) {
			const uint32_t base = tgDstSlot * kVdbBrickVoxelCount;
			for ( uint32_t v = lid; v < kVdbBrickVoxelCount; v += tpg ) {
				const uint32_t idx = base + v;
				velDivA[idx] = zH;
				chemA[idx] = zH;
				velDivB[idx] = zH;
				chemB[idx] = zH;
				scratchA[idx] = zF;
				scratchB[idx] = zH;
			}
		} else {
			const uint32_t srcBase = tgSrcSlot * kVdbBrickVoxelCount;
			const uint32_t dstBase = tgDstSlot * kVdbBrickVoxelCount;
			for ( uint32_t v = lid; v < kVdbBrickVoxelCount; v += tpg ) {
				const uint32_t sIdx = srcBase + v;
				const uint32_t dIdx = dstBase + v;
				velDivA[dIdx] = velDivA[sIdx];
				chemA[dIdx] = chemA[sIdx];
				velDivB[dIdx] = velDivB[sIdx];
				chemB[dIdx] = chemB[sIdx];
				scratchA[dIdx] = scratchA[sIdx];
				scratchB[dIdx] = scratchB[sIdx];
				velDivA[sIdx] = zH;
				chemA[sIdx] = zH;
				velDivB[sIdx] = zH;
				chemB[sIdx] = zH;
				scratchA[sIdx] = zF;
				scratchB[sIdx] = zH;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup | mem_flags::mem_device );
	}

	// Recompute exact live hot-brick count across surviving bricks.
	const uint32_t finalCount = uint32_t( max( 0, tgCurCount ) );
	uint32_t localHot = 0u;
	for ( uint32_t k = lid; k < finalCount; k += tpg ) {
		if ( ( activeBricks[k].flags & uint16_t( VdbBrickHasHotFlame ) ) != 0u )
			++localHot;
	}
	const uint32_t sgSum = simd_sum( localHot );
	if ( lid < 8u )
		sgHotTotals[lid] = 0u;
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( laneId == 0u && sgId < 8u )
		sgHotTotals[sgId] = sgSum;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		uint32_t hotTotal = 0u;
		for ( uint32_t s = 0u; s < 8u; ++s )
			hotTotal += sgHotTotals[s];
		indirect->activeBrickCount = finalCount;
		indirect->threadgroupsPerGridX = finalCount;
		indirect->activeHotBrickCount = hotTotal;
		indirect->evictedBrickCount += tgEvicted;
	}
}

inline float vdbStefanBoltzmannFluxWm2( float4 chem, float tAmb, float t4Amb, float receiverEmissivity ) {
	const float tempEx = max( 0.f, chem.y );
	const float tGas = tAmb + tempEx;
	const float t4Gas = ( tGas * tGas ) * ( tGas * tGas );
	const float flameEmissivity =
		clamp( receiverEmissivity * ( 0.25f + 0.75f * min( 1.f, chem.z + chem.x ) ), 0.05f, 0.98f );
	return flameEmissivity * kVdbStefanBoltzmann * max( 0.f, t4Gas - t4Amb );
}

// ===========================================================================
// Pass 9: Radiant & Convective Heat Flux Export (ThermomechanicalPhase Bridge)
// Evaluates physical hemisphere-weighted Stefan-Boltzmann (with receiver normal
// max(0, dot(N, L)) & integration-radius attenuation) + convective flux (W/m^2).
// ===========================================================================
kernel void vdbSampleRadiantHeat( const device uint32_t* brickTable [[buffer( 0 )]],
								  const device half4* velDivA [[buffer( 1 )]],
								  const device half4* chemA [[buffer( 2 )]],
								  const device VdbRadiantProbeGpu* probes [[buffer( 3 )]],
								  device VdbRadiantHeatSample* outSamples [[buffer( 4 )]],
								  constant VdbSimParams& p [[buffer( 5 )]],
								  uint pid [[thread_position_in_grid]] ) {
	if ( pid >= p.probeCount )
		return;
	const VdbRadiantProbeGpu pr = probes[pid];
	const float3 dimF = float3( float( p.brickDimX * kVdbBrickDim ), float( p.brickDimY * kVdbBrickDim ),
								float( p.brickDimZ * kVdbBrickDim ) );
	const float3 vRaw = ( pr.posAndRadiusM.xyz - float3( p.originX, p.originY, p.originZ ) ) * p.invVoxelDxM;
	if ( !( vRaw.x >= 0.f && vRaw.y >= 0.f && vRaw.z >= 0.f && vRaw.x < dimF.x && vRaw.y < dimF.y &&
			vRaw.z < dimF.z ) ) {
		VdbRadiantHeatSample s;
		s.heatFluxAndGasState = float4( 0.f, 0.f, p.ambientTempK, 0.f );
		s.sootFuelSpeedMask = float4( 0.f, 0.f, 0.f, 0.f );
		outSamples[pid] = s;
		return;
	}
	const float3 vPos = vRaw - 0.5f;
	const float4 vel = vdbSampleTrilinear( brickTable, velDivA, vPos, p );
	const float4 chem = vdbSampleTrilinear( brickTable, chemA, vPos, p );

	const float tempEx = max( 0.f, chem.y );
	const float tGas = p.ambientTempK + tempEx;
	const float tAmb = p.ambientTempK;
	const float t4Amb = ( tAmb * tAmb ) * ( tAmb * tAmb );
	const float recvEps = pr.normalAndEmissivity.w;

	const float nLen = length( pr.normalAndEmissivity.xyz );
	const bool hasNormal = ( nLen > 1.e-5f );
	const float3 N = hasNormal ? ( pr.normalAndEmissivity.xyz / nLen ) : float3( 0.f, 0.f, 1.f );
	// Continuous Duff ONB around receiver normal N for hemisphere irradiance quadrature.
	const float sgnN = ( N.z >= 0.f ) ? 1.f : -1.f;
	const float aN = -1.f / ( sgnN + N.z );
	const float bN = N.x * N.y * aN;
	const float3 T = float3( 1.f + sgnN * N.x * N.x * aN, sgnN * bN, -sgnN * N.x );
	const float3 B = float3( bN, sgnN + N.y * N.y * aN, -N.y );

	// Local immersed gas thermal gradient yields directional view factor max(0, dot(N, L_grad)).
	const float tXp = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos + float3( 1.f, 0.f, 0.f ), p ).y );
	const float tXm = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos - float3( 1.f, 0.f, 0.f ), p ).y );
	const float tYp = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos + float3( 0.f, 1.f, 0.f ), p ).y );
	const float tYm = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos - float3( 0.f, 1.f, 0.f ), p ).y );
	const float tZp = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos + float3( 0.f, 0.f, 1.f ), p ).y );
	const float tZm = max( 0.f, vdbSampleTrilinear( brickTable, chemA, vPos - float3( 0.f, 0.f, 1.f ), p ).y );
	const float3 gradT = float3( tXp - tXm, tYp - tYm, tZp - tZm );
	const float gradTLen = length( gradT );
	float localCos = 0.5f;
	if ( hasNormal && gradTLen > 1.e-3f ) {
		const float dirCos = max( 0.f, dot( N, gradT / gradTLen ) );
		const float gradConf = saturate( gradTLen / max( tempEx * 0.5f, 1.f ) );
		localCos = mix( 0.5f, dirCos, gradConf );
	}
	const float localRadFlux = vdbStefanBoltzmannFluxWm2( chem, tAmb, t4Amb, recvEps ) * localCos;

	// Hemispherical radiant quadrature over probe integration radius (folding cos(N, L) & 1/(1+(r/r0)^2)).
	const float probeR = max( pr.posAndRadiusM.w, 0.f );
	float radFluxWm2 = localRadFlux;
	bool anyHotTap = ( tempEx > 1.e-3f );
	if ( probeR > 1.e-3f ) {
		const float r0 = max( p.voxelDxM, 0.25f );
		const float r0Sq = r0 * r0;
		const float3 dirs[5] = {
			N,
			normalize( N + T ),
			normalize( N - T ),
			normalize( N + B ),
			normalize( N - B ),
		};
		const float radii[2] = { 0.5f * probeR, probeR };
		float hemiFluxSum = 0.f;
		float hemiWSum = 0.f;
		for ( uint32_t s = 0u; s < 2u; ++s ) {
			const float rM = radii[s];
			const float rVox = rM * p.invVoxelDxM;
			const float radAtten = r0Sq / ( r0Sq + rM * rM );
			for ( uint32_t k = 0u; k < 5u; ++k ) {
				const float cosNL = hasNormal ? max( 0.f, dot( N, dirs[k] ) ) : 1.f;
				if ( cosNL <= 1.e-4f )
					continue;
				const float3 tapPos = vPos + dirs[k] * rVox;
				const float4 tapChem = vdbSampleTrilinear( brickTable, chemA, tapPos, p );
				if ( tapChem.y > 1.e-3f )
					anyHotTap = true;
				const float tapFlux = vdbStefanBoltzmannFluxWm2( tapChem, tAmb, t4Amb, recvEps );
				hemiFluxSum += tapFlux * cosNL * radAtten;
				hemiWSum += cosNL;
			}
		}
		if ( hemiWSum > 1.e-5f ) {
			radFluxWm2 = max( localRadFlux, hemiFluxSum / hemiWSum );
		}
	}

	const float speed = length( vel.xyz );
	const float hConv = 12.f + 8.f * sqrt( speed );
	const float convFluxWm2 = hConv * tempEx;

	VdbRadiantHeatSample s;
	s.heatFluxAndGasState = float4( radFluxWm2, convFluxWm2, tGas, chem.w );
	s.sootFuelSpeedMask =
		float4( chem.z, chem.x, speed, ( anyHotTap || chem.z > 1.e-3f || chem.w > 1.e-3f ) ? 1.f : 0.f );
	outSamples[pid] = s;
}

// ===========================================================================
// Pass 10..17: Matrix-Free Threadgroup-SRAM 4-Level Sparse VDB MGPCG +
//              Batty-Bridson Variational Cut-Cell Solid Fraction Pressure Solver
// ===========================================================================

inline float vdbEvalObstacleSdf( VdbSolidObstacleGpu ob, float3 pos ) {
	const uint32_t type = as_type<uint32_t>( ob.p0AndType.w );
	if ( type == VdbObstacleBox ) {
		const float3 q = abs( pos - ob.p0AndType.xyz ) - ob.p1AndRadius.xyz;
		return length( max( q, float3( 0.f ) ) ) + min( max( q.x, max( q.y, q.z ) ), 0.f );
	}
	if ( type == VdbObstacleSphere ) {
		return length( pos - ob.p0AndType.xyz ) - ob.p1AndRadius.w;
	}
	if ( type == VdbObstacleCylinderZ ) {
		const float2 dxy = pos.xy - ob.p0AndType.xy;
		const float radial = length( dxy ) - ob.p1AndRadius.w;
		const float axial = abs( pos.z - ob.p0AndType.z ) - ob.p1AndRadius.z;
		return length( max( float2( radial, axial ), float2( 0.f ) ) ) + min( max( radial, axial ), 0.f );
	}
	const float3 rawN = ob.p1AndRadius.xyz;
	const float nLen = length( rawN );
	const float3 n = ( nLen > 1.e-6f ) ? ( rawN / nLen ) : float3( 0.f, 0.f, 1.f );
	return dot( n, pos ) - ob.p1AndRadius.w;
}

inline float vdbMinObstacleSdf( float3 pos, const device VdbSolidObstacleGpu* obstacles, uint32_t obstacleCount,
								thread float3& outSolidVel ) {
	float minPhi = 1.e9f;
	outSolidVel = float3( 0.f );
	for ( uint32_t i = 0u; i < obstacleCount; ++i ) {
		const VdbSolidObstacleGpu ob = obstacles[i];
		if ( ob.velAndActive.w <= 0.f ) {
			continue;
		}
		const float phi = vdbEvalObstacleSdf( ob, pos );
		if ( phi < minPhi ) {
			minPhi = phi;
			outSolidVel = ob.velAndActive.xyz;
		}
	}
	return minPhi;
}

inline uint32_t vdbLevelOffset( uint32_t slot, uint32_t lx, uint32_t ly, uint32_t lz, uint32_t shift ) {
	const uint32_t stride3 = 1u << ( 3u * shift );
	return slot * stride3 + ( lz << ( 2u * shift ) ) + ( ly << shift ) + lx;
}

inline float vdbLoadLevelFloat( const device uint32_t* brickTable, const device float* field, int3 gCoord,
								constant VdbSimParams& p, constant VdbMgpcgParams& mg ) {
	const int3 dim = int3( int( p.brickDimX * mg.cellDimPerBrick ), int( p.brickDimY * mg.cellDimPerBrick ),
						   int( p.brickDimZ * mg.cellDimPerBrick ) );
	if ( gCoord.x < 0 || gCoord.y < 0 || gCoord.z < 0 || gCoord.x >= dim.x || gCoord.y >= dim.y ||
		 gCoord.z >= dim.z ) {
		return 0.f;
	}
	const uint32_t bx = uint32_t( gCoord.x ) >> mg.cellShift;
	const uint32_t by = uint32_t( gCoord.y ) >> mg.cellShift;
	const uint32_t bz = uint32_t( gCoord.z ) >> mg.cellShift;
	const uint32_t slot = brickTable[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	if ( slot == kVdbEmptyBrick || slot >= p.maxActiveBricks ) {
		return 0.f;
	}
	return field[vdbLevelOffset( slot, uint32_t( gCoord.x ) & mg.cellMask, uint32_t( gCoord.y ) & mg.cellMask,
								 uint32_t( gCoord.z ) & mg.cellMask, mg.cellShift )];
}

inline float4 vdbLoadLevelStencil( const device uint32_t* brickTable, const device float4* stencil, int3 gCoord,
								   constant VdbSimParams& p, constant VdbMgpcgParams& mg ) {
	const int3 dim = int3( int( p.brickDimX * mg.cellDimPerBrick ), int( p.brickDimY * mg.cellDimPerBrick ),
						   int( p.brickDimZ * mg.cellDimPerBrick ) );
	if ( gCoord.x < 0 || gCoord.y < 0 || gCoord.z < 0 || gCoord.x >= dim.x || gCoord.y >= dim.y ||
		 gCoord.z >= dim.z ) {
		return float4( 0.f );
	}
	const uint32_t bx = uint32_t( gCoord.x ) >> mg.cellShift;
	const uint32_t by = uint32_t( gCoord.y ) >> mg.cellShift;
	const uint32_t bz = uint32_t( gCoord.z ) >> mg.cellShift;
	const uint32_t slot = brickTable[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	if ( slot == kVdbEmptyBrick || slot >= p.maxActiveBricks ) {
		return float4( 0.f );
	}
	return stencil[vdbLevelOffset( slot, uint32_t( gCoord.x ) & mg.cellMask, uint32_t( gCoord.y ) & mg.cellMask,
								   uint32_t( gCoord.z ) & mg.cellMask, mg.cellShift )];
}

inline bool vdbHasActiveCell( const device uint32_t* brickTable, int3 gCoord, constant VdbSimParams& p,
							  constant VdbMgpcgParams& mg ) {
	const int3 dim = int3( int( p.brickDimX * mg.cellDimPerBrick ), int( p.brickDimY * mg.cellDimPerBrick ),
						   int( p.brickDimZ * mg.cellDimPerBrick ) );
	if ( gCoord.x < 0 || gCoord.y < 0 || gCoord.z < 0 || gCoord.x >= dim.x || gCoord.y >= dim.y ||
		 gCoord.z >= dim.z ) {
		return false;
	}
	const uint32_t bx = uint32_t( gCoord.x ) >> mg.cellShift;
	const uint32_t by = uint32_t( gCoord.y ) >> mg.cellShift;
	const uint32_t bz = uint32_t( gCoord.z ) >> mg.cellShift;
	const uint32_t slot = brickTable[vdbCoarseIndex( bx, by, bz, p.brickDimX, p.brickDimY )];
	return slot != kVdbEmptyBrick && slot < p.maxActiveBricks;
}

static inline bool vdbEvalCutCellFace( const device uint32_t* brickTable, const device half4* velDivA,
									   const device VdbSolidObstacleGpu* obstacles, constant VdbSimParams& p,
									   constant VdbMgpcgParams& mg, int3 c, float3 posC, float3 velC, float dx,
									   float invDx, float halfDx, float minTh, int3 dir, thread float& outTheta,
									   thread float& outOpenVel ) {
	const int3 n = c + dir;
	if ( dir.z == -1 && c.z == 0 ) {
		outTheta = 0.f;
		outOpenVel = 0.f;
		return false;
	}
	const float3 posN = posC + float3( dir ) * dx;
	float3 solidVelN = float3( 0.f );
	const float phiN = vdbMinObstacleSdf( posN, obstacles, mg.obstacleCount, solidVelN );
	if ( phiN <= -halfDx ) {
		outTheta = 0.f;
		outOpenVel = 0.f;
		return false;
	}
	const float3 facePos = posC + float3( dir ) * halfDx;
	float3 solidVelF = float3( 0.f );
	const float phiF = vdbMinObstacleSdf( facePos, obstacles, mg.obstacleCount, solidVelF );
	float theta = clamp( phiF * invDx + 0.5f, 0.f, 1.f );
	if ( theta < minTh ) {
		theta = 0.f;
	}
	outTheta = theta;
	const bool hasNbr = vdbHasActiveCell( brickTable, n, p, mg );
	const float3 velN = hasNbr ? vdbLoadVoxel( brickTable, velDivA, n, p ).xyz : float3( 0.f );
	const float3 avgV = 0.5f * ( velC + velN );
	const float vFluidN = dot( avgV, float3( dir ) );
	const float vSolidN = dot( solidVelF, float3( dir ) );
	outOpenVel = theta * vFluidN + ( 1.f - theta ) * vSolidN;
	return hasNbr;
}

// Build Level-0 SPD Batty-Bridson Cut-Cell Stencil (wPx, wPy, wPz, diag) & Face-Weighted Divergence RHS.
kernel void vdbBuildCutCellStencilL0(
	const device uint32_t* brickTable [[buffer( 0 )]],
	const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
	const device VdbIndirectDispatch* indirect [[buffer( 2 )]], const device half4* velDivA [[buffer( 3 )]],
	const device float2* expansionScratch [[buffer( 4 )]],
	const device VdbSolidObstacleGpu* obstacles [[buffer( 5 )]], device float4* stencilL0 [[buffer( 6 )]],
	device float* rhsL0 [[buffer( 7 )]], constant VdbSimParams& p [[buffer( 8 )]],
	constant VdbMgpcgParams& mg [[buffer( 9 )]], uint3 tgId [[threadgroup_position_in_grid]],
	uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const float dx = p.voxelDxM;
	const float invDx = p.invVoxelDxM;
	const float halfDx = 0.5f * dx;
	const float minTh = mg.cutCellMinTheta;

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const int3 c = baseVoxel + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		const float3 posC =
			float3( p.originX + ( float( c.x ) + 0.5f ) * dx, p.originY + ( float( c.y ) + 0.5f ) * dx,
					p.originZ + ( float( c.z ) + 0.5f ) * dx );
		float3 solidVelC = float3( 0.f );
		const float phiC = vdbMinObstacleSdf( posC, obstacles, mg.obstacleCount, solidVelC );
		if ( phiC <= -halfDx ) {
			stencilL0[off] = float4( 0.f );
			rhsL0[off] = 0.f;
			continue;
		}

		const float3 velC = float4( velDivA[off] ).xyz;
		float thPx, thMx, thPy, thMy, thPz, thMz;
		float flPx, flMx, flPy, flMy, flPz, flMz;
		const bool actPx = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( 1, 0, 0 ), thPx, flPx );
		const bool actMx = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( -1, 0, 0 ), thMx, flMx );
		const bool actPy = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( 0, 1, 0 ), thPy, flPy );
		const bool actMy = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( 0, -1, 0 ), thMy, flMy );
		const bool actPz = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( 0, 0, 1 ), thPz, flPz );
		const bool actMz = vdbEvalCutCellFace( brickTable, velDivA, obstacles, p, mg, c, posC, velC, dx, invDx,
											   halfDx, minTh, int3( 0, 0, -1 ), thMz, flMz );
		(void)actMx;
		(void)actMy;
		(void)actMz;

		const float wPx = actPx ? thPx : 0.f;
		const float wPy = actPy ? thPy : 0.f;
		const float wPz = actPz ? thPz : 0.f;
		const float diag = thPx + thMx + thPy + thMy + thPz + thMz;
		stencilL0[off] = float4( wPx, wPy, wPz, diag );

		// flMx, flMy, flMz are outward along -x/-y/-z, so net outward flux sum is sum of all 6.
		const float divFlux = ( flPx + flMx + flPy + flMy + flPz + flMz ) * invDx;
		const float expDiv = expansionScratch[off].y;
		rhsL0[off] = ( diag > 1.e-6f ) ? ( ( expDiv - divFlux ) * ( dx * dx ) ) : 0.f;
	}
}

// Exact Galerkin coarsening Pass A: aggregate coarse forward face weights (wPx, wPy, wPz) and dAir.
kernel void vdbMgpcgCoarsenFaces( const device uint32_t* brickTable [[buffer( 0 )]],
								  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
								  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
								  const device float4* fineStencil [[buffer( 3 )]],
								  device float4* coarseStencil [[buffer( 4 )]],
								  constant VdbSimParams& p [[buffer( 5 )]],
								  constant VdbMgpcgParams& fineMg [[buffer( 6 )]],
								  uint3 tgId [[threadgroup_position_in_grid]],
								  uint lid [[thread_index_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t coarseShift = fineMg.cellShift - 1u;
	const uint32_t coarseDim = 1u << coarseShift;
	const uint32_t coarseCells = coarseDim * coarseDim * coarseDim;
	if ( lid >= coarseCells ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const uint32_t cx = lid & ( coarseDim - 1u );
	const uint32_t cy = ( lid >> coarseShift ) & ( coarseDim - 1u );
	const uint32_t cz = lid >> ( 2u * coarseShift );

	const int3 fineBase =
		int3( int( info.bx * fineMg.cellDimPerBrick ), int( info.by * fineMg.cellDimPerBrick ),
			  int( info.bz * fineMg.cellDimPerBrick ) );
	float wPx = 0.f;
	float wPy = 0.f;
	float wPz = 0.f;
	float dAir = 0.f;

	for ( uint32_t dz = 0u; dz < 2u; ++dz ) {
		const uint32_t fz = cz * 2u + dz;
		for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
			const uint32_t fy = cy * 2u + dy;
			for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
				const uint32_t fx = cx * 2u + dx;
				const float4 st = fineStencil[vdbLevelOffset( slot, fx, fy, fz, fineMg.cellShift )];
				if ( dx == 1u ) {
					wPx += st.x;
				}
				if ( dy == 1u ) {
					wPy += st.y;
				}
				if ( dz == 1u ) {
					wPz += st.z;
				}
				const int3 gc = fineBase + int3( int( fx ), int( fy ), int( fz ) );
				const float wMx =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( -1, 0, 0 ), p, fineMg ).x;
				const float wMy =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( 0, -1, 0 ), p, fineMg ).y;
				const float wMz =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( 0, 0, -1 ), p, fineMg ).z;
				dAir += max( 0.f, st.w - ( st.x + wMx + st.y + wMy + st.z + wMz ) );
			}
		}
	}
	coarseStencil[vdbLevelOffset( slot, cx, cy, cz, coarseShift )] = float4( wPx, wPy, wPz, dAir );
}

// Exact Galerkin coarsening Pass B: assemble full coarse diagonal from face weights + dAir.
kernel void vdbMgpcgCoarsenDiag( const device uint32_t* brickTable [[buffer( 0 )]],
								 const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
								 const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
								 const device float4* coarseIn [[buffer( 3 )]],
								 device float4* coarseOut [[buffer( 4 )]],
								 constant VdbSimParams& p [[buffer( 5 )]],
								 constant VdbMgpcgParams& coarseMg [[buffer( 6 )]],
								 uint3 tgId [[threadgroup_position_in_grid]],
								 uint lid [[thread_index_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t dim = coarseMg.cellDimPerBrick;
	const uint32_t total = dim * dim * dim;
	if ( lid >= total ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const uint32_t cx = lid & coarseMg.cellMask;
	const uint32_t cy = ( lid >> coarseMg.cellShift ) & coarseMg.cellMask;
	const uint32_t cz = lid >> ( 2u * coarseMg.cellShift );
	const uint32_t off = vdbLevelOffset( slot, cx, cy, cz, coarseMg.cellShift );

	const float4 st = coarseIn[off];
	const int3 gc = int3( int( info.bx * dim + cx ), int( info.by * dim + cy ), int( info.bz * dim + cz ) );
	const float wMx = vdbLoadLevelStencil( brickTable, coarseIn, gc + int3( -1, 0, 0 ), p, coarseMg ).x;
	const float wMy = vdbLoadLevelStencil( brickTable, coarseIn, gc + int3( 0, -1, 0 ), p, coarseMg ).y;
	const float wMz = vdbLoadLevelStencil( brickTable, coarseIn, gc + int3( 0, 0, -1 ), p, coarseMg ).z;
	const float diag = st.x + wMx + st.y + wMy + st.z + wMz + st.w;
	coarseOut[off] = float4( st.x, st.y, st.z, diag );
}

// Level-0 Threadgroup-SRAM Red-Black Gauss-Seidel Smoother (8x8x8 tile + halo in 15.4 KiB SRAM!).
kernel void vdbMgpcgSmoothRbSramL0( const device uint32_t* brickTable [[buffer( 0 )]],
									const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
									const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
									const device float4* stencil [[buffer( 3 )]],
									const device float* rhs [[buffer( 4 )]],
									const device float* xIn [[buffer( 5 )]], device float* xOut [[buffer( 6 )]],
									constant VdbSimParams& p [[buffer( 7 )]],
									constant VdbMgpcgParams& mg [[buffer( 8 )]],
									uint3 tgId [[threadgroup_position_in_grid]],
									uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );

	threadgroup float sX[1000];
	threadgroup float sDiag[512];
	threadgroup float sRhs[512];
	threadgroup float sWpx[512];
	threadgroup float sWpy[512];
	threadgroup float sWpz[512];
	threadgroup float sWmxFace[64]; // -x halo weights at lx == 0
	threadgroup float sWmyFace[64]; // -y halo weights at ly == 0
	threadgroup float sWmzFace[64]; // -z halo weights at lz == 0

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t lIdx = ( lz << 6u ) | ( lTid.y << 3u ) | lTid.x;
		const uint32_t off = ( slot << 9u ) | lIdx;
		const float4 st = stencil[off];
		sX[( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u )] = xIn[off];
		sRhs[lIdx] = rhs[off];
		sWpx[lIdx] = st.x;
		sWpy[lIdx] = st.y;
		sWpz[lIdx] = st.z;
		sDiag[lIdx] = st.w;
	}

	const uint32_t flatTid = ( lTid.z << 6u ) | ( lTid.y << 3u ) | lTid.x;
	for ( uint32_t k = flatTid; k < 384u; k += 256u ) {
		const uint32_t face = k >> 6u;
		const uint32_t u = k & 7u;
		const uint32_t v = ( k >> 3u ) & 7u;
		int3 vc = baseVoxel;
		uint32_t sIdx = 0u;
		if ( face == 0u ) {
			vc += int3( -1, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 0u;
			sWmxFace[( v << 3u ) | u] = vdbLoadLevelStencil( brickTable, stencil, vc, p, mg ).x;
		} else if ( face == 1u ) {
			vc += int3( 8, int( u ), int( v ) );
			sIdx = ( v + 1u ) * 100u + ( u + 1u ) * 10u + 9u;
		} else if ( face == 2u ) {
			vc += int3( int( u ), -1, int( v ) );
			sIdx = ( v + 1u ) * 100u + 0u * 10u + ( u + 1u );
			sWmyFace[( v << 3u ) | u] = vdbLoadLevelStencil( brickTable, stencil, vc, p, mg ).y;
		} else if ( face == 3u ) {
			vc += int3( int( u ), 8, int( v ) );
			sIdx = ( v + 1u ) * 100u + 9u * 10u + ( u + 1u );
		} else if ( face == 4u ) {
			vc += int3( int( u ), int( v ), -1 );
			sIdx = 0u * 100u + ( v + 1u ) * 10u + ( u + 1u );
			sWmzFace[( v << 3u ) | u] = vdbLoadLevelStencil( brickTable, stencil, vc, p, mg ).z;
		} else {
			vc += int3( int( u ), int( v ), 8 );
			sIdx = 9u * 100u + ( v + 1u ) * 10u + ( u + 1u );
		}
		sX[sIdx] = vdbLoadLevelFloat( brickTable, xIn, vc, p, mg );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t sweeps = max( 1u, mg.smootherSweeps );
	const uint32_t lx = lTid.x;
	const uint32_t ly = lTid.y;
	for ( uint32_t sw = 0u; sw < sweeps; ++sw ) {
		for ( uint32_t step = 0u; step < 2u; ++step ) {
			const uint32_t col = ( mg.reverseParity > 0u ) ? ( 1u - step ) : step;
			const uint32_t lz = ( lTid.z << 1u ) | ( ( lx + ly + col ) & 1u );
			const uint32_t lIdx = ( lz << 6u ) | ( ly << 3u ) | lx;
			const float diag = sDiag[lIdx];
			if ( diag > 1.e-6f ) {
				const uint32_t sIdx = ( lz + 1u ) * 100u + ( ly + 1u ) * 10u + ( lx + 1u );
				const float wPx = sWpx[lIdx];
				const float wPy = sWpy[lIdx];
				const float wPz = sWpz[lIdx];
				const float wMx = ( lx > 0u ) ? sWpx[lIdx - 1u] : sWmxFace[( lz << 3u ) | ly];
				const float wMy = ( ly > 0u ) ? sWpy[lIdx - 8u] : sWmyFace[( lz << 3u ) | lx];
				const float wMz = ( lz > 0u ) ? sWpz[lIdx - 64u] : sWmzFace[( ly << 3u ) | lx];
				const float sumN = wPx * sX[sIdx + 1u] + wMx * sX[sIdx - 1u] + wPy * sX[sIdx + 10u] +
								   wMy * sX[sIdx - 10u] + wPz * sX[sIdx + 100u] + wMz * sX[sIdx - 100u];
				const float xGs = ( sRhs[lIdx] + sumN ) / diag;
				sX[sIdx] = mix( sX[sIdx], xGs, mg.omega );
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		xOut[off] = sX[( lz + 1u ) * 100u + ( lTid.y + 1u ) * 10u + ( lTid.x + 1u )];
	}
}

// Coarse-Level (L1=4^3, L2=2^3, L3=1^3) Red-Black / Damped-Jacobi Sparse Brick Smoother.
kernel void
vdbMgpcgSmoothCoarse( const device uint32_t* brickTable [[buffer( 0 )]],
					  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
					  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
					  const device float4* stencil [[buffer( 3 )]], const device float* rhs [[buffer( 4 )]],
					  const device float* xIn [[buffer( 5 )]], device float* xOut [[buffer( 6 )]],
					  constant VdbSimParams& p [[buffer( 7 )]], constant VdbMgpcgParams& mg [[buffer( 8 )]],
					  uint3 tgId [[threadgroup_position_in_grid]], uint lid [[thread_index_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t dim = mg.cellDimPerBrick;
	const uint32_t total = dim * dim * dim;
	if ( lid >= total ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const uint32_t lx = lid & mg.cellMask;
	const uint32_t ly = ( lid >> mg.cellShift ) & mg.cellMask;
	const uint32_t lz = lid >> ( 2u * mg.cellShift );
	const uint32_t off = vdbLevelOffset( slot, lx, ly, lz, mg.cellShift );

	const float xSelf = xIn[off];
	const int3 gc = int3( int( info.bx * dim + lx ), int( info.by * dim + ly ), int( info.bz * dim + lz ) );
	const uint32_t parity = uint32_t( ( gc.x + gc.y + gc.z ) & 1 );
	if ( mg.smootherSweeps < 2u && parity != ( mg.reverseParity & 1u ) ) {
		xOut[off] = xSelf;
		return;
	}
	const float4 st = stencil[off];
	if ( st.w <= 1.e-6f ) {
		xOut[off] = 0.f;
		return;
	}
	const float wMx = vdbLoadLevelStencil( brickTable, stencil, gc + int3( -1, 0, 0 ), p, mg ).x;
	const float wMy = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, -1, 0 ), p, mg ).y;
	const float wMz = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, 0, -1 ), p, mg ).z;
	const float sumN = st.x * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 1, 0, 0 ), p, mg ) +
					   wMx * vdbLoadLevelFloat( brickTable, xIn, gc + int3( -1, 0, 0 ), p, mg ) +
					   st.y * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 1, 0 ), p, mg ) +
					   wMy * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, -1, 0 ), p, mg ) +
					   st.z * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 0, 1 ), p, mg ) +
					   wMz * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 0, -1 ), p, mg );
	const float xGs = ( rhs[off] + sumN ) / st.w;
	xOut[off] = mix( xSelf, xGs, mg.omega );
}

// Restrict residual r_f = b_f - A_f * x_f onto coarse level (exact adjoint P^T) and zero coarse x_c.
kernel void
vdbMgpcgRestrict( const device uint32_t* brickTable [[buffer( 0 )]],
				  const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
				  const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
				  const device float4* fineStencil [[buffer( 3 )]], const device float* fineRhs [[buffer( 4 )]],
				  const device float* fineX [[buffer( 5 )]], device float* coarseRhs [[buffer( 6 )]],
				  device float* coarseX [[buffer( 7 )]], constant VdbSimParams& p [[buffer( 8 )]],
				  constant VdbMgpcgParams& fineMg [[buffer( 9 )]], uint3 tgId [[threadgroup_position_in_grid]],
				  uint lid [[thread_index_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t coarseShift = fineMg.cellShift - 1u;
	const uint32_t coarseDim = 1u << coarseShift;
	const uint32_t coarseCells = coarseDim * coarseDim * coarseDim;
	if ( lid >= coarseCells ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const uint32_t cx = lid & ( coarseDim - 1u );
	const uint32_t cy = ( lid >> coarseShift ) & ( coarseDim - 1u );
	const uint32_t cz = lid >> ( 2u * coarseShift );
	const int3 fineBase =
		int3( int( info.bx * fineMg.cellDimPerBrick ), int( info.by * fineMg.cellDimPerBrick ),
			  int( info.bz * fineMg.cellDimPerBrick ) );

	float rSum = 0.f;
	for ( uint32_t dz = 0u; dz < 2u; ++dz ) {
		const uint32_t fz = cz * 2u + dz;
		for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
			const uint32_t fy = cy * 2u + dy;
			for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
				const uint32_t fx = cx * 2u + dx;
				const uint32_t fOff = vdbLevelOffset( slot, fx, fy, fz, fineMg.cellShift );
				const float4 st = fineStencil[fOff];
				if ( st.w <= 1.e-6f ) {
					continue;
				}
				const int3 gc = fineBase + int3( int( fx ), int( fy ), int( fz ) );
				const float wMx =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( -1, 0, 0 ), p, fineMg ).x;
				const float wMy =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( 0, -1, 0 ), p, fineMg ).y;
				const float wMz =
					vdbLoadLevelStencil( brickTable, fineStencil, gc + int3( 0, 0, -1 ), p, fineMg ).z;
				const float ax =
					st.w * fineX[fOff] -
					st.x * vdbLoadLevelFloat( brickTable, fineX, gc + int3( 1, 0, 0 ), p, fineMg ) -
					wMx * vdbLoadLevelFloat( brickTable, fineX, gc + int3( -1, 0, 0 ), p, fineMg ) -
					st.y * vdbLoadLevelFloat( brickTable, fineX, gc + int3( 0, 1, 0 ), p, fineMg ) -
					wMy * vdbLoadLevelFloat( brickTable, fineX, gc + int3( 0, -1, 0 ), p, fineMg ) -
					st.z * vdbLoadLevelFloat( brickTable, fineX, gc + int3( 0, 0, 1 ), p, fineMg ) -
					wMz * vdbLoadLevelFloat( brickTable, fineX, gc + int3( 0, 0, -1 ), p, fineMg );
				rSum += ( fineRhs[fOff] - ax );
			}
		}
	}
	const uint32_t cOff = vdbLevelOffset( slot, cx, cy, cz, coarseShift );
	coarseRhs[cOff] = rSum;
	coarseX[cOff] = 0.f;
}

// Piecewise-constant prolongation x_f += P * x_c (exact adjoint of vdbMgpcgRestrict).
kernel void vdbMgpcgProlongate( const device VdbActiveBrickInfo* activeBricks [[buffer( 0 )]],
								const device VdbIndirectDispatch* indirect [[buffer( 1 )]],
								const device float4* fineStencil [[buffer( 2 )]],
								const device float* coarseX [[buffer( 3 )]],
								device float* fineX [[buffer( 4 )]],
								constant VdbMgpcgParams& fineMg [[buffer( 5 )]],
								uint3 tgId [[threadgroup_position_in_grid]],
								uint lid [[thread_index_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t dim = fineMg.cellDimPerBrick;
	const uint32_t total = dim * dim * dim;
	const uint32_t coarseShift = fineMg.cellShift - 1u;
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	for ( uint32_t idx = lid; idx < total; idx += 256u ) {
		const uint32_t fx = idx & fineMg.cellMask;
		const uint32_t fy = ( idx >> fineMg.cellShift ) & fineMg.cellMask;
		const uint32_t fz = idx >> ( 2u * fineMg.cellShift );
		const uint32_t fOff = vdbLevelOffset( slot, fx, fy, fz, fineMg.cellShift );
		if ( fineStencil[fOff].w > 1.e-6f ) {
			const uint32_t cOff = vdbLevelOffset( slot, fx >> 1u, fy >> 1u, fz >> 1u, coarseShift );
			fineX[fOff] += coarseX[cOff];
		}
	}
}

// Apply fine operator q = A * d and compute per-brick dot products (d . q) and (r . r) deterministically.
kernel void vdbMgpcgApplyAAndDot(
	const device uint32_t* brickTable [[buffer( 0 )]],
	const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
	const device VdbIndirectDispatch* indirect [[buffer( 2 )]], const device float4* stencil [[buffer( 3 )]],
	const device float* dVec [[buffer( 4 )]], device float* qVec [[buffer( 5 )]],
	device float2* brickPartials [[buffer( 6 )]], constant VdbSimParams& p [[buffer( 7 )]],
	constant VdbMgpcgParams& mg [[buffer( 8 )]], uint3 tgId [[threadgroup_position_in_grid]],
	uint3 lTid [[thread_position_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
	uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );

	float localDq = 0.f;
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float4 st = stencil[off];
		float qVal = 0.f;
		if ( st.w > 1.e-6f ) {
			const int3 gc = baseVoxel + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
			const float wMx = vdbLoadLevelStencil( brickTable, stencil, gc + int3( -1, 0, 0 ), p, mg ).x;
			const float wMy = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, -1, 0 ), p, mg ).y;
			const float wMz = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, 0, -1 ), p, mg ).z;
			qVal = st.w * dVec[off] -
				   st.x * vdbLoadLevelFloat( brickTable, dVec, gc + int3( 1, 0, 0 ), p, mg ) -
				   wMx * vdbLoadLevelFloat( brickTable, dVec, gc + int3( -1, 0, 0 ), p, mg ) -
				   st.y * vdbLoadLevelFloat( brickTable, dVec, gc + int3( 0, 1, 0 ), p, mg ) -
				   wMy * vdbLoadLevelFloat( brickTable, dVec, gc + int3( 0, -1, 0 ), p, mg ) -
				   st.z * vdbLoadLevelFloat( brickTable, dVec, gc + int3( 0, 0, 1 ), p, mg ) -
				   wMz * vdbLoadLevelFloat( brickTable, dVec, gc + int3( 0, 0, -1 ), p, mg );
			localDq += dVec[off] * qVal;
		}
		qVec[off] = qVal;
	}

	threadgroup float sgSums[8];
	if ( lTid.z == 0u && lTid.y == 0u && lTid.x < 8u ) {
		sgSums[lTid.x] = 0.f;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	const float s = simd_sum( localDq );
	if ( laneId == 0u && sgId < 8u ) {
		sgSums[sgId] = s;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( lTid.x == 0u && lTid.y == 0u && lTid.z == 0u ) {
		float total = 0.f;
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			total += sgSums[i];
		}
		brickPartials[tgId.x] = float2( total, 0.f );
	}
}

// Compute per-brick dot products (vecA . vecB, vecA . vecA) for PCG scalars & residual norms.
kernel void
vdbMgpcgDotPairs( const device VdbActiveBrickInfo* activeBricks [[buffer( 0 )]],
				  const device VdbIndirectDispatch* indirect [[buffer( 1 )]],
				  const device float* vecA [[buffer( 2 )]], const device float* vecB [[buffer( 3 )]],
				  device float2* brickPartials [[buffer( 4 )]], uint3 tgId [[threadgroup_position_in_grid]],
				  uint3 lTid [[thread_position_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
				  uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t slot = activeBricks[tgId.x].brickSlot;
	float ab = 0.f;
	float aa = 0.f;
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float a = vecA[off];
		const float b = vecB[off];
		ab += a * b;
		aa += a * a;
	}
	threadgroup float2 sgSums[8];
	if ( lTid.z == 0u && lTid.y == 0u && lTid.x < 8u ) {
		sgSums[lTid.x] = float2( 0.f );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	const float sab = simd_sum( ab );
	const float saa = simd_sum( aa );
	if ( laneId == 0u && sgId < 8u ) {
		sgSums[sgId] = float2( sab, saa );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );
	if ( lTid.x == 0u && lTid.y == 0u && lTid.z == 0u ) {
		float2 total = float2( 0.f );
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			total += sgSums[i];
		}
		brickPartials[tgId.x] = total;
	}
}

// Parallel single-threadgroup scalar reduction updating VdbPcgScalarsGpu directly on GPU.
kernel void vdbMgpcgReduceScalars( const device VdbIndirectDispatch* indirect [[buffer( 0 )]],
								   const device float2* brickPartials [[buffer( 1 )]],
								   device VdbPcgScalarsGpu* scalars [[buffer( 2 )]],
								   constant VdbMgpcgParams& mg [[buffer( 3 )]],
								   uint lid [[thread_index_in_threadgroup]],
								   uint tpg [[threads_per_threadgroup]],
								   uint sgId [[simdgroup_index_in_threadgroup]],
								   uint laneId [[thread_index_in_simdgroup]],
								   uint sgCount [[simdgroups_per_threadgroup]] ) {
	const uint32_t n = min( indirect->activeBrickCount, mg.activeBrickLimit );
	const uint32_t safeTpg = max( tpg, 1u );
	float local0 = 0.f;
	float local1 = 0.f;
	for ( uint32_t i = lid; i < n; i += safeTpg ) {
		const float2 bp = brickPartials[i];
		local0 += bp.x;
		local1 += bp.y;
	}
	const float sg0 = simd_sum( local0 );
	const float sg1 = simd_sum( local1 );

	threadgroup float2 sgSums[32];
	if ( laneId == 0u && sgId < 32u ) {
		sgSums[sgId] = float2( sg0, sg1 );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid != 0u ) {
		return;
	}
	float sum0 = 0.f;
	float sum1 = 0.f;
	const uint32_t nSg = min( sgCount, 32u );
	for ( uint32_t s = 0u; s < nSg; ++s ) {
		sum0 += sgSums[s].x;
		sum1 += sgSums[s].y;
	}
	const float tol = ( mg.omega < 0.f ) ? -mg.omega : 0.f;
	const float tolSq = tol * tol;
	if ( mg.pcgMode == 0u ) {
		const bool alreadyConverged = ( sum1 <= 1.e-30f ) || ( tol >= 1.f );
		scalars->rzCurrent = alreadyConverged ? 0.f : sum0;
		scalars->rzPrev = scalars->rzCurrent;
		scalars->rhsNormSq = sum1;
		scalars->residualNormSq = sum1;
		scalars->alpha = 0.f;
		scalars->beta = 0.f;
		scalars->dqDot = 0.f;
		scalars->iterIndex = 0u;
	} else if ( mg.pcgMode == 1u ) {
		scalars->dqDot = sum0;
		const bool converged = ( scalars->residualNormSq <= 1.e-30f ) ||
							   ( tol > 0.f && scalars->residualNormSq <= tolSq * scalars->rhsNormSq );
		scalars->alpha = ( !converged && scalars->rzCurrent > 1.e-30f && sum0 > 1.e-20f )
							 ? ( scalars->rzCurrent / sum0 )
							 : 0.f;
	} else {
		const float rzPrev = scalars->rzCurrent;
		scalars->rzPrev = rzPrev;
		scalars->residualNormSq = sum1;
		const bool wasConverged = ( rzPrev <= 1.e-30f );
		const bool converged =
			wasConverged || ( sum1 <= 1.e-30f ) || ( tol > 0.f && sum1 <= tolSq * scalars->rhsNormSq );
		if ( !wasConverged ) {
			scalars->iterIndex += 1u;
		}
		if ( converged ) {
			scalars->rzCurrent = 0.f;
			scalars->beta = 0.f;
		} else {
			scalars->rzCurrent = sum0;
			scalars->beta = ( rzPrev > 1.e-20f ) ? ( sum0 / rzPrev ) : 0.f;
		}
	}
}

// PCG vector updates: mode 0 (init x=0, r=b, z=0), mode 1 (x += alpha*d; r -= alpha*q; z=0),
// mode 2 (d = z + beta*d; or copy d = z when iterIndex == 0).
kernel void vdbMgpcgPcgVectors( const device VdbActiveBrickInfo* activeBricks [[buffer( 0 )]],
								const device VdbIndirectDispatch* indirect [[buffer( 1 )]],
								const device VdbPcgScalarsGpu* scalars [[buffer( 2 )]],
								const device float* rhs [[buffer( 3 )]], device float* xVec [[buffer( 4 )]],
								device float* rVec [[buffer( 5 )]], device float* zVec [[buffer( 6 )]],
								device float* dVec [[buffer( 7 )]], const device float* qVec [[buffer( 8 )]],
								constant VdbMgpcgParams& mg [[buffer( 9 )]],
								uint3 tgId [[threadgroup_position_in_grid]],
								uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const uint32_t slot = activeBricks[tgId.x].brickSlot;
	const float alpha = scalars->alpha;
	const float beta = scalars->beta;
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		if ( mg.pcgMode == 0u ) {
			xVec[off] = 0.f;
			rVec[off] = rhs[off];
			zVec[off] = 0.f;
			dVec[off] = 0.f;
		} else if ( mg.pcgMode == 1u ) {
			xVec[off] += alpha * dVec[off];
			rVec[off] -= alpha * qVec[off];
			zVec[off] = 0.f;
		} else if ( mg.pcgMode == 2u ) {
			dVec[off] = zVec[off];
		} else {
			dVec[off] = zVec[off] + beta * dVec[off];
		}
	}
}

// Reference weighted-Jacobi step on the exact same Level-0 cut-cell stencil (for MGPCG vs Jacobi benchmarks).
kernel void vdbJacobiStepReference( const device uint32_t* brickTable [[buffer( 0 )]],
									const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
									const device VdbIndirectDispatch* indirect [[buffer( 2 )]],
									const device float4* stencil [[buffer( 3 )]],
									const device float* rhs [[buffer( 4 )]],
									const device float* xIn [[buffer( 5 )]], device float* xOut [[buffer( 6 )]],
									constant VdbSimParams& p [[buffer( 7 )]],
									constant VdbMgpcgParams& mg [[buffer( 8 )]],
									uint3 tgId [[threadgroup_position_in_grid]],
									uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float4 st = stencil[off];
		if ( st.w <= 1.e-6f ) {
			xOut[off] = 0.f;
			continue;
		}
		const int3 gc = baseVoxel + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		const float wMx = vdbLoadLevelStencil( brickTable, stencil, gc + int3( -1, 0, 0 ), p, mg ).x;
		const float wMy = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, -1, 0 ), p, mg ).y;
		const float wMz = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, 0, -1 ), p, mg ).z;
		const float sumN = st.x * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 1, 0, 0 ), p, mg ) +
						   wMx * vdbLoadLevelFloat( brickTable, xIn, gc + int3( -1, 0, 0 ), p, mg ) +
						   st.y * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 1, 0 ), p, mg ) +
						   wMy * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, -1, 0 ), p, mg ) +
						   st.z * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 0, 1 ), p, mg ) +
						   wMz * vdbLoadLevelFloat( brickTable, xIn, gc + int3( 0, 0, -1 ), p, mg );
		const float xJ = ( rhs[off] + sumN ) / st.w;
		xOut[off] = mix( xIn[off], xJ, mg.omega );
	}
}

inline float vdbCutCellAxisPressureGrad( float pC, float pP, bool blockedP, float pM, bool blockedM,
										 float invDx ) {
	if ( blockedP && blockedM )
		return 0.f;
	if ( blockedP )
		return ( pC - pM ) * invDx;
	if ( blockedM )
		return ( pP - pC ) * invDx;
	return ( pP - pM ) * ( 0.5f * invDx );
}

// Project Sparse VDB velocity field using converged Batty-Bridson cut-cell MGPCG pressure xL0.
kernel void vdbProjectCutCellVelocity(
	const device uint32_t* brickTable [[buffer( 0 )]],
	const device VdbActiveBrickInfo* activeBricks [[buffer( 1 )]],
	const device VdbIndirectDispatch* indirect [[buffer( 2 )]], const device float4* stencil [[buffer( 3 )]],
	const device float* xPressure [[buffer( 4 )]], device half4* velDivA [[buffer( 5 )]],
	constant VdbSimParams& p [[buffer( 6 )]], constant VdbMgpcgParams& mg [[buffer( 7 )]],
	uint3 tgId [[threadgroup_position_in_grid]], uint3 lTid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= indirect->activeBrickCount ) {
		return;
	}
	const VdbActiveBrickInfo info = activeBricks[tgId.x];
	const uint32_t slot = info.brickSlot;
	const int3 baseVoxel = int3( int( info.bx ) * 8, int( info.by ) * 8, int( info.bz ) * 8 );
	const float invDx = p.invVoxelDxM;
	for ( uint32_t slice = 0u; slice < 2u; ++slice ) {
		const uint32_t lz = lTid.z + slice * 4u;
		const uint32_t off = vdbPoolVoxelOffset( slot, lTid.x, lTid.y, lz );
		const float4 st = stencil[off];
		float4 vel = float4( velDivA[off] );
		if ( st.w <= 1.e-6f ) {
			vel.xyz = float3( 0.f );
			velDivA[off] = half4( vel );
			continue;
		}
		const int3 gc = baseVoxel + int3( int( lTid.x ), int( lTid.y ), int( lz ) );
		const float pC = xPressure[off];
		const float wMx = vdbLoadLevelStencil( brickTable, stencil, gc + int3( -1, 0, 0 ), p, mg ).x;
		const float wMy = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, -1, 0 ), p, mg ).y;
		const float wMz = vdbLoadLevelStencil( brickTable, stencil, gc + int3( 0, 0, -1 ), p, mg ).z;

		const bool blockedXp = ( st.x <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( 1, 0, 0 ), p, mg );
		const bool blockedXm = ( wMx <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( -1, 0, 0 ), p, mg );
		const bool blockedYp = ( st.y <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( 0, 1, 0 ), p, mg );
		const bool blockedYm = ( wMy <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( 0, -1, 0 ), p, mg );
		const bool blockedZp = ( st.z <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( 0, 0, 1 ), p, mg );
		const bool blockedZm =
			( gc.z == 0 ) || ( ( wMz <= 0.f ) && vdbHasActiveCell( brickTable, gc + int3( 0, 0, -1 ), p, mg ) );

		const float pXp =
			( st.x > 0.f ) ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( 1, 0, 0 ), p, mg ) : 0.f;
		const float pXm =
			( wMx > 0.f ) ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( -1, 0, 0 ), p, mg ) : 0.f;
		const float pYp =
			( st.y > 0.f ) ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( 0, 1, 0 ), p, mg ) : 0.f;
		const float pYm =
			( wMy > 0.f ) ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( 0, -1, 0 ), p, mg ) : 0.f;
		const float pZp =
			( st.z > 0.f ) ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( 0, 0, 1 ), p, mg ) : 0.f;
		const float pZm = ( !blockedZm && wMz > 0.f )
							  ? vdbLoadLevelFloat( brickTable, xPressure, gc + int3( 0, 0, -1 ), p, mg )
							  : 0.f;

		vel.x -= vdbCutCellAxisPressureGrad( pC, pXp, blockedXp, pXm, blockedXm, invDx );
		vel.y -= vdbCutCellAxisPressureGrad( pC, pYp, blockedYp, pYm, blockedYm, invDx );
		vel.z -= vdbCutCellAxisPressureGrad( pC, pZp, blockedZp, pZm, blockedZm, invDx );
		if ( gc.z == 0 && vel.z < 0.f ) {
			vel.z = 0.f;
		}
		velDivA[off] = half4( vel );
	}
}
